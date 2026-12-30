#include <cmath>
#include <algorithm>
#include <numeric>
#include <queue>
#include <vector>

#include "engine/Engine.h"
#include "scene/RenderInterpolation.h"

#include "system/System.h"
#include "physics/Physics.h"
#include "ai/AI.h"
#include "resources/Resources.h"
#include "graphics/Graphics.h"
#include "gui/Gui.h"
#include "scene/Scene.h"

#include "system/String.h"
#include "system/Platform.h"
#include "system/FrameProfiler.h"
#include "system/Timer.h"
#include "system/Mutex.h"

#include "input/Input.h"
#include "input/Mouse.h"

#include "sound/LowLevelSound.h"
#include "sound/Sound.h"

#include "graphics/LowLevelGraphics.h"
#include "graphics/Renderer.h"

#include "engine/Updater.h"
#include "engine/EngineInitVars.h"

#include "system/LowLevelSystem.h"
#include "engine/LowLevelEngineSetup.h"

#include "impl/SDL/SDLEngineSetup.h"

namespace hpl
{

//////////////////////////////////////////////////////////////////////////
// FPS COUNTER
//////////////////////////////////////////////////////////////////////////

cFPSCounter::cFPSCounter(iLowLevelSystem* apLowLevelSystem)
{
    mfFPS = 60;

    mlFramecounter = 0;
    mdFrametimestart = 0;
    mdFrametime = 0;

    mfUpdateRate = 1;

    mpLowLevelSystem = apLowLevelSystem;

    //Kept in double: a float clock loses sub ms precision after an hour or so of play
    mdFrametimestart = cPlatform::GetApplicationTimeX();
}

void cFPSCounter::AddFrame()
{
    mlFramecounter++;

    mdFrametime = cPlatform::GetApplicationTimeX() - mdFrametimestart;

    // update the timer
    if(mdFrametime >= (double)mfUpdateRate)
    {
        mfFPS = (float)((double)mlFramecounter / mdFrametime);
        mlFramecounter = 0;

        mdFrametimestart += mdFrametime;
    }
}

//////////////////////////////////////////////////////////////////////////
// TIME COUNTER
//////////////////////////////////////////////////////////////////////////

cTimeCounter::cTimeCounter()
{
    mdTempSum = 0.0;
    mdTempMax = 0.0;
    mlTempCount = 0;

    mfAverageMS = 0;
    mfMaxMS = 0;
    mlCount = 0;
}

void cTimeCounter::Add(double adSeconds)
{
    mdTempSum += adSeconds;
    mdTempMax = std::max(mdTempMax, adSeconds);
    ++mlTempCount;
}

void cTimeCounter::EndPeriod()
{
    mfAverageMS = mlTempCount > 0 ? (float)(mdTempSum * 1000.0 / (double)mlTempCount) : 0.0f;
    mfMaxMS = (float)(mdTempMax * 1000.0);
    mlCount = mlTempCount;

    mdTempSum = 0.0;
    mdTempMax = 0.0;
    mlTempCount = 0;
}

//////////////////////////////////////////////////////////////////////////
// FRAME STATS
//////////////////////////////////////////////////////////////////////////

//Histogram in 10 us steps up to 100 ms, longer frames are kept exactly
static const int kFrameStatsBuckets = 10000;
static const double kFrameStatsBucketsPerSec = 100000.0;

//-----------------------------------------------------------------------

cFrameStats::cFrameStats()
{
    Reset();
}

//-----------------------------------------------------------------------

void cFrameStats::Reset()
{
    mvHistogram.assign((size_t)kFrameStatsBuckets, 0u);
    mvLongFrames.clear();
    mlFrameCount = 0;
    mdTotalTime = 0.0;
}

//-----------------------------------------------------------------------

void cFrameStats::AddFrame(double adSeconds)
{
    if(adSeconds <= 0.0)
    {
        return;
    }

    ++mlFrameCount;
    mdTotalTime += adSeconds;

    //Compare before the cast so a huge time can not overflow the int
    double dBucket = adSeconds * kFrameStatsBucketsPerSec;
    if(dBucket < (double)kFrameStatsBuckets)
    {
        mvHistogram[(int)dBucket]++;
    }
    else
    {
        mvLongFrames.push_back(adSeconds);
    }
}

//-----------------------------------------------------------------------

double cFrameStats::GetAverageFrameTime() const
{
    return mlFrameCount > 0 ? mdTotalTime / (double)mlFrameCount : 0.0;
}

double cFrameStats::GetAverageFPS() const
{
    //Frames over time, not the mean of per frame rates
    return mdTotalTime > 0.0 ? (double)mlFrameCount / mdTotalTime : 0.0;
}

//-----------------------------------------------------------------------

double cFrameStats::GetLowFPS(double adFraction) const
{
    if(mlFrameCount == 0)
    {
        return 0.0;
    }

    size_t lWorstCount = (size_t)((double)mlFrameCount * adFraction);
    if(lWorstCount < 1)
    {
        lWorstCount = 1;
    }

    double dWorstSum = 0.0;
    size_t lCounted = 0;

    //Long frames first (they are the slowest), slowest first
    std::vector<double> vLongFrames(mvLongFrames);
    std::sort(vLongFrames.begin(), vLongFrames.end());
    for(size_t i = vLongFrames.size(); i > 0 && lCounted < lWorstCount; --i)
    {
        dWorstSum += vLongFrames[i - 1];
        ++lCounted;
    }

    //Then the histogram from the slow end, using the middle of each bucket
    for(int i = kFrameStatsBuckets - 1; i >= 0 && lCounted < lWorstCount; --i)
    {
        size_t lInBucket = mvHistogram[i];
        if(lInBucket == 0)
        {
            continue;
        }

        size_t lTake = lWorstCount - lCounted;
        if(lTake > lInBucket)
        {
            lTake = lInBucket;
        }

        dWorstSum += (double)lTake * (((double)i + 0.5) / kFrameStatsBucketsPerSec);
        lCounted += lTake;
    }

    return dWorstSum > 0.0 ? (double)lWorstCount / dWorstSum : 0.0;
}

//////////////////////////////////////////////////////////////////////////
// SETUP VAR CONTAINER
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

cSetupVarContainer::cSetupVarContainer()
{
    msBlank = "";
}

//-----------------------------------------------------------------------


void cSetupVarContainer::AddString(const tString& asName, const tString& asValue)
{
    std::map<tString, tString>::value_type val(asName, asValue);
    m_mapVars.insert(val);
}

void cSetupVarContainer::AddInt(const tString& asName, int alValue)
{
    AddString(asName, cString::ToString(alValue));
}
void cSetupVarContainer::AddFloat(const tString& asName, float afValue)
{
    AddString(asName, cString::ToString(afValue));
}
void cSetupVarContainer::AddBool(const tString& asName, bool abValue)
{
    AddString(asName, abValue ? "true" : "false");
}

//-----------------------------------------------------------------------


const tString &cSetupVarContainer::GetString(const tString& asName)
{
    std::map<tString, tString>::iterator it = m_mapVars.find(asName);
    if(it == m_mapVars.end())
    {
        return msBlank;
    }
    else
    {
        return it->second;
    }
}

float cSetupVarContainer::GetFloat(const tString& asName, float afDefault)
{
    const tString& sVal = GetString(asName);
    if(sVal == "")
    {
        return afDefault;
    }
    else
    {
        return cString::ToFloat(sVal.c_str(), afDefault);
    }
}
int cSetupVarContainer::GetInt(const tString& asName, int alDefault)
{
    const tString& sVal = GetString(asName);
    if(sVal == "")
    {
        return alDefault;
    }
    else
    {
        return cString::ToInt(sVal.c_str(), alDefault);
    }
}
bool cSetupVarContainer::GetBool(const tString& asName, bool abDefault)
{
    const tString& sVal = GetString(asName);
    if(sVal == "")
    {
        return abDefault;
    }
    else
    {
        return cString::ToBool(sVal.c_str(), abDefault);
    }
}

//////////////////////////////////////////////////////////////////////////
// GLOBAL FUCNTIONS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

cEngine *CreateHPLEngine(eHplAPI aApi, tFlag alHplModuleFlags, cEngineInitVars *apVars)
{
    iLowLevelEngineSetup *pGameSetup = NULL;

    switch(aApi)
    {
    case eHplAPI_OpenGL:
        pGameSetup = hplNew(cSDLEngineSetup, (alHplModuleFlags) );
        break;
    }

    return hplNew( cEngine,  (pGameSetup, alHplModuleFlags, apVars) );
}

//-----------------------------------------------------------------------

void DestroyHPLEngine(cEngine* apGame)
{
    hplDelete( apGame );
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// CONSTRUCTORS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

bool cEngine::mbDevicePlugged = false;
int cEngine::mlLogicUpdatesPerSec = 60;
bool cEngine::mbDeviceRemoved = false;

//-----------------------------------------------------------------------

cEngine::cEngine(iLowLevelEngineSetup *apGameSetup, tFlag alHplSetupFlags, cEngineInitVars *apVars)
    : mbGameIsDone(false)
    , mbPaused(false)
    , iMaxGameUpdates(std::max(2, (mlLogicUpdatesPerSec + 19) / 20))
    , mbNonGameplayFrame(false)
    , kMaxFrameTime(0.25)
    , kFixedDelta(1.0 / (double)mlLogicUpdatesPerSec)
    , iUpdatesOnCurrentFrame(0)
    , mlTicksThisFrame(0)
    , dAccumulator(0.0)
    , dLogicTime(0.0)
    , dSpeedMul(1.0)
    , dFrameTime(0.0)
    , dCurrentTime(0.0)
    , dInputFrameTime(0.0)
    , dLastInputTime(0.0)
    , dRenderAlpha(0.0)
    , mlFrameRateLimit(0)
    , mdFrameLimitPeriod(0.0)
    , mdNextFrameDeadline(0.0)
{
    //Set up variables
    mdTimeCounterStart = 0.0;

    mbApplicationHasInputFocus = false;
    mbApplicationHasMouseFocus = false;
    mbApplicationIsVisible = false;

    mvEngineTypeStrings.resize(eVariableType_LastEnum);
    mvEngineTypeStrings[eVariableType_Int] =    "Int";
    mvEngineTypeStrings[eVariableType_Float] =    "Float";
    mvEngineTypeStrings[eVariableType_Vec2] =    "Vector2";
    mvEngineTypeStrings[eVariableType_Vec3] =    "Vector3";
    mvEngineTypeStrings[eVariableType_Color] =    "Color";
    mvEngineTypeStrings[eVariableType_String] =    "String";
    mvEngineTypeStrings[eVariableType_Enum] =    "Enum";
    mvEngineTypeStrings[eVariableType_Bool] =    "Bool";

    GameInit(apGameSetup, alHplSetupFlags, apVars);
}

//-----------------------------------------------------------------------

void cEngine::GameInit(iLowLevelEngineSetup *apGameSetup, tFlag alHplSetupFlags, cEngineInitVars *apVars)
{
    mpGameSetup = apGameSetup;

    Log("Creating Engine Modules\n");
    Log("--------------------------------------------------------\n");

    //Create the modules that game connects to and init them!
    Log(" Creating graphics module\n");
    mpGraphics = mpGameSetup->CreateGraphics();

    Log(" Creating system module\n");
    mpSystem = mpGameSetup->CreateSystem();

    Log(" Creating resource module\n");
    mpResources = mpGameSetup->CreateResources(mpGraphics);

    Log(" Creating input module\n");
    mpInput = mpGameSetup->CreateInput(mpGraphics);

    Log(" Creating sound module\n");
    mpSound = mpGameSetup->CreateSound();

    Log(" Creating physics module\n");
    mpPhysics = mpGameSetup->CreatePhysics();

    Log(" Creating ai module\n");
    mpAI = mpGameSetup->CreateAI();

    Log(" Creating gui module\n");
    mpGui = hplNew(cGui, ());

    Log(" Creating scene module\n");
    mpScene = mpGameSetup->CreateScene(mpGraphics, mpResources, mpSound, mpPhysics, mpSystem, mpAI, mpGui);

    Log("--------------------------------------------------------\n\n");


    //Init the resources
    mpResources->Init(mpGraphics, mpSystem, mpSound, mpScene, mpGui, mpPhysics);
    cPlatform::LogMemoryUse("engine modules");

    //Init the graphics
    mpGraphics->Init(    apVars->mGraphics.mvScreenSize.x,
                         apVars->mGraphics.mvScreenSize.y,
                         apVars->mGraphics.mlScreenBpp,
                         apVars->mGraphics.mbFullscreen,
                         apVars->mGraphics.mGpuProgramFormat,
                         apVars->mGraphics.msWindowCaption,
                         apVars->mGraphics.mvWindowPosition,
                         mpResources, alHplSetupFlags);
    cPlatform::LogMemoryUse("renderer");

    //Init Sound
    mpSound->Init(mpResources, apVars->mSound.msSoundDeviceName, apVars->mSound.mbSoundHardwareAcceleration, apVars->mSound.mbNoSound,
                  apVars->mSound.mbUseEnvironmentalAudio,
                  apVars->mSound.mlMaxChannels,
                  apVars->mSound.mlStreamUpdateFreq,
                  apVars->mSound.mbUseThreading,
                  apVars->mSound.mbUseVoiceManagement,
                  apVars->mSound.mlMaxMonoChannelsHint,
                  apVars->mSound.mlMaxStereoChannelsHint,
                  apVars->mSound.mlStreamBufferSize,
                  apVars->mSound.mlStreamBufferCount,
                  apVars->mSound.mbLowLevelLogging);

    cPlatform::LogMemoryUse("sound");

    //Init physics
    mpPhysics->Init(mpResources);

    //Init AI
    mpAI->Init();

    //Init Gui
    mpGui->Init(mpResources, mpGraphics, mpSound, mpScene, mpInput);

    Log("Initializing Game Module\n");
    Log("--------------------------------------------------------\n");
    //Create the updatehandler
    Log(" Adding engine updates\n");
    mpUpdater = hplNew( cUpdater, (mpSystem->GetLowLevel()));

    //Add some loaded modules to the updater
    mpUpdater->AddGlobalUpdate(mpInput);
    mpUpdater->AddGlobalUpdate(mpPhysics);
    mpUpdater->AddGlobalUpdate(mpScene);
    mpUpdater->AddGlobalUpdate(mpGraphics);
    mpUpdater->AddGlobalUpdate(mpSound);
    mpUpdater->AddGlobalUpdate(mpAI);
    mpUpdater->AddGlobalUpdate(mpGui);
    mpUpdater->AddGlobalUpdate(mpResources);

    //Setup the "default" updater container
    mpUpdater->AddContainer("Default");
    mpUpdater->SetContainer("Default");

    mpMutex = cPlatform::CreateMutEx();

    //Since game is not done:
    mbGameIsDone = false;

    mbPaused = false;

    mpFPSCounter = hplNew( cFPSCounter, (mpSystem->GetLowLevel()) );
    mpFrameTimer = cPlatform::CreateTimer();
    Log("--------------------------------------------------------\n\n");

    Log("User Initialization\n");
    Log("--------------------------------------------------------\n");
}

//-----------------------------------------------------------------------

cEngine::~cEngine()
{
    Log("--------------------------------------------------------\n\n");

    hplDelete(mpFPSCounter);
    hplDelete(mpFrameTimer);
    hplDelete(mpMutex);

    hplDelete(mpUpdater);

    hplDelete(mpGui);
    hplDelete(mpScene);
    hplDelete(mpInput);
    hplDelete(mpSound);
    hplDelete(mpGraphics);
    hplDelete(mpResources);
    hplDelete(mpPhysics);
    hplDelete(mpAI);
    hplDelete(mpSystem);

    Log(" Deleting game setup provided by user\n");
    hplDelete(mpGameSetup);

    Log("HPL Exit was successful!\n");
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PUBLIC METHOD
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

void cEngine::Run()
{
    bool bGameWasFocused = true;

    double dLastLogClearedTime = 0.0;
    const double kLogClearedInterval = 1.0;

    //Frame statistics only count gameplay frames (see MarkFrameAsNonGameplay). After a
    //non-gameplay frame (load, menu, alt-tab) the first frames back in the game are left out
    //too, so the hitch of drawing the world again does not count as a gameplay frame.
    const double kStatsSettleTime = 0.5;
    double dStatsSettleLeft = kStatsSettleTime;
    bool bLastFrameWasGameplay = false;
    bool bLastFrameWasSynced = false;
    mSessionFrameStats.Reset();

    //Log line that ends user init.
    Log("--------------------------------------------------------\n\n");

    mpUpdater->BroadcastMessageToAll(eUpdateableMessage_OnStart);

    Log("Engine Initialized!\n");
    Log("--------------------------------------------------------\n");

    mpFrameTimer->Start();

    // Reset mutable variables since engine init!
    dLogicTime = 0.0;
    dAccumulator = 0.0;
    dSpeedMul = 1.0;

    // Should return seconds natively instead of SDL_GetTicks divided by 1000.
    dCurrentTime = cPlatform::GetApplicationTimeX();
    dInputFrameTime = 0.0;
    dLastInputTime = dCurrentTime;
    mdTimeCounterStart = dCurrentTime;

    // Render interpolation works in fixed ticks
    cRenderInterpolation::SetFixedDelta(kFixedDelta);

    while(!GetGameIsDone())
    {
        ///////////////////////////////////////
        // Get the time from the last frame.
        const double dNewTime = cPlatform::GetApplicationTimeX();
        double dRawFrameTime = dNewTime - dCurrentTime;

        //The time measured here is the duration of the last frame
        if(bLastFrameWasGameplay == false)
        {
            dStatsSettleLeft = kStatsSettleTime;
        }
        else if(dRawFrameTime > 0.0)
        {
            if(dStatsSettleLeft > 0.0)
            {
                dStatsSettleLeft -= dRawFrameTime;
            }
            else if(bLastFrameWasSynced == false)
            {
                //Frame profiler synced frames wait for the GPU after every section, their time
                //says nothing about the real frame rate.
                mSessionFrameStats.AddFrame(dRawFrameTime);
            }
        }
        mbNonGameplayFrame = false;
        const bool bFrameStartedInGameplay = IsGameplayContainer();

        dFrameTime = std::max(0.0, dRawFrameTime);

        // Clamp the game frame time and prevent huge single wallclock jump
        if(dFrameTime > kMaxFrameTime)
        {
            dFrameTime = kMaxFrameTime;
        }
        dCurrentTime = dNewTime;

        cFrameProfiler::BeginFrame();

        // Do we actually have window focus?
        bool bGameHasFocus = mpGraphics->GetLowLevel()->GetWindowInputFocus();

        // Detect whether game was in focus at the time
        if(bGameHasFocus != bGameWasFocused)
        {
            mpSound->GetLowLevel()->SetMuted(!bGameHasFocus);

            // State tracker update
            bGameWasFocused = bGameHasFocus;
        }

        if(!bGameHasFocus && !mbPaused)
        {
            cPlatform::Sleep(33);
        }

        // Check if quit message was actually posted.
        if(mpInput->isQuitMessagePosted())
        {
            mpUpdater->RunMessage(eUpdateableMessage_OnQuit);
            mpInput->resetQuitMessagePosted();
            break;
        }

        // Reset update on current frame, then Accumulate the time since last one
        // and multiply the accumulated time with the game logic speed mul
        iUpdatesOnCurrentFrame = 0;
        dAccumulator += dFrameTime * dSpeedMul;

        int iDynamicMaxUpdates = iMaxGameUpdates;
        if(dSpeedMul > 1.0)
        {
            iDynamicMaxUpdates = (int)(iMaxGameUpdates * dSpeedMul);
        }

        //Count the ticks that will run this frame (same arithmetic as the loop below), so
        //render interpolation knows which ticks are the last two (the only ones it uses).
        int iTicksThisFrame = 0;
        mlTicksThisFrame = 0;
        {
            double dTempAccumulator = dAccumulator;
            while(dTempAccumulator >= kFixedDelta && iTicksThisFrame < iDynamicMaxUpdates)
            {
                dTempAccumulator -= kFixedDelta;
                ++iTicksThisFrame;
            }
        }
        mlTicksThisFrame = iTicksThisFrame;

        while(dAccumulator >= kFixedDelta && iUpdatesOnCurrentFrame < iDynamicMaxUpdates)
        {
            if(GetGameIsDone())
            {
                break;
            }

            // Run Update callback in updater
            const double dTickStartTime = cPlatform::GetApplicationTimeX();
            START_TIMING(FixedUpdate)
            {
                //One call per logic tick, "calls" in the profile is ticks per frame
                HPL_PROFILE_SCOPE("LogicTick");
                cRenderInterpolation::BeginTick(iUpdatesOnCurrentFrame >= iTicksThisFrame - 2);
                {
                    HPL_PROFILE_SCOPE("PreUpdate");
                    mpUpdater->RunMessage(eUpdateableMessage_PreUpdate, kFixedDelta);
                }
                {
                    HPL_PROFILE_SCOPE("Update");
                    mpUpdater->RunMessage(eUpdateableMessage_Update, kFixedDelta);
                }
                {
                    HPL_PROFILE_SCOPE("PostUpdate");
                    mpUpdater->RunMessage(eUpdateableMessage_PostUpdate, kFixedDelta);
                }
                {
                    HPL_PROFILE_SCOPE("InterpSnapshot");
                    cRenderInterpolation::EndTick();
                }
            }
            STOP_TIMING(FixedUpdate)
            mLogicTimeCounter.Add(cPlatform::GetApplicationTimeX() - dTickStartTime);

            // If log update is active, clear it regularly.
            if(GetUpdateLogActive() && mpUpdater->GetCurrentContainerName() == "Default" &&
                    dLogicTime - dLastLogClearedTime >= kLogClearedInterval)
            {
                ClearUpdateLogFile();
                dLastLogClearedTime = dLogicTime;
            }

            // Increase simulated logic then subtract
            dLogicTime += kFixedDelta;
            dAccumulator -= kFixedDelta;

            // Increment updates based on current frame
            ++iUpdatesOnCurrentFrame;
        }

        // Hit the update cap (use the same cap as the loop above, it is raised with the speed mul)
        if(dAccumulator >= kFixedDelta && iUpdatesOnCurrentFrame >= iDynamicMaxUpdates)
        {
            dAccumulator = std::fmod(dAccumulator, kFixedDelta);
        }

        // Make alpha dividing the accumulated time by the fixed delta timestep.
        // Rendering shows the world this far between the last two ticks.
        //
        // The time spent running the ticks of this frame is added too. The clock was read
        // before the ticks ran, so without it frames that ran a tick showed the world
        // "older" than frames that did not (by the tick's CPU time), which is felt as
        // micro stutter at high frame rates. The time is not removed from the
        // accumulator, the next frame's delta includes it as usual.
        double dTimeSpentInTicks = 0.0;
        if(iUpdatesOnCurrentFrame > 0)
        {
            dTimeSpentInTicks = (cPlatform::GetApplicationTimeX() - dCurrentTime) * dSpeedMul;
            if(dTimeSpentInTicks < 0.0)
            {
                dTimeSpentInTicks = 0.0;
            }
        }
        dRenderAlpha = (dAccumulator + dTimeSpentInTicks) / kFixedDelta;
        if(dRenderAlpha > 1.0)
        {
            dRenderAlpha = 1.0;
        }
        cRenderInterpolation::SetFrameAlpha(dRenderAlpha);

        // Read the very latest mouse/input state right before drawing, so things
        // driven every frame (mouse look, GUI cursor) use input that is as fresh as possible.
        //
        // The time between two reads is measured here and not taken from dFrameTime, since frames
        // that ran a tick read the mouse later (by the tick's CPU time) than frames that did not.
        const double dInputTime = cPlatform::GetApplicationTimeX();
        dInputFrameTime = std::min(std::max(0.0, dInputTime - dLastInputTime), kMaxFrameTime);
        dLastInputTime = dInputTime;

        mpInput->FrameUpdate();
        {
            HPL_PROFILE_SCOPE("FrameInput");
            mpUpdater->RunMessage(eUpdateableMessage_OnFrameInput, dInputFrameTime);
        }

        const double dDrawStartTime = cPlatform::GetApplicationTimeX();

        START_TIMING(OnDraw)
        {
            HPL_PROFILE_SCOPE("OnDraw");
            mpUpdater->RunMessage(eUpdateableMessage_OnDraw, dFrameTime);
        }
        STOP_TIMING(OnDraw)

        START_TIMING(RenderAll)
        {
            HPL_PROFILE_SCOPE_GPU("Render");
            mpScene->Render(dFrameTime, tSceneRenderFlag_All);
        }
        STOP_TIMING(RenderAll)

        const double dDrawEndTime = cPlatform::GetApplicationTimeX();
        mRenderTimeCounter.Add(dDrawEndTime - dDrawStartTime);
        if(dDrawEndTime - mdTimeCounterStart >= 1.0)
        {
            mLogicTimeCounter.EndPeriod();
            mRenderTimeCounter.EndPeriod();
            mdTimeCounterStart = dDrawEndTime;
        }

        {
            HPL_PROFILE_SCOPE_GPU("SwapBuffers");

            //No glFlush first, the buffer swap flushes by itself
            START_TIMING(SwapBuffers)
            mpGraphics->GetLowLevel()->SwapBuffers();
            STOP_TIMING(SwapBuffers)
        }

        {
            HPL_PROFILE_SCOPE("PostBufferSwap");
            mpUpdater->RunMessage(eUpdateableMessage_OnPostBufferSwap);
        }

        //Gameplay frame: all of it ran in the game (not a menu, journal, inventory or load
        //screen, checked at both ends since the container can change mid frame), with
        //focus, and nothing marked it. Loading screens and such are left out of the profile.
        bLastFrameWasGameplay = mbNonGameplayFrame == false && bGameHasFocus &&
                                bFrameStartedInGameplay && IsGameplayContainer();
        //Read before EndFrame, which switches between the plain and synced windows
        bLastFrameWasSynced = cFrameProfiler::InSyncedWindow();
        cFrameProfiler::EndFrame(bLastFrameWasGameplay == false);

        mpFPSCounter->AddFrame();

        WaitForFrameLimit();
    }

    Log("--------------------------------------------------------\n\n");

    Log("Statistics\n");
    Log("--------------------------------------------------------\n");

    //Gameplay frames only, menus, loading and frames without focus are not in here
    const cFrameStats &stats = mSessionFrameStats;
    if(stats.GetFrameCount() > 0)
    {
#ifdef _DEBUG
        Log("   Gameplay Frames: %u (%.1f s)\n", (unsigned int)stats.GetFrameCount(), stats.GetTotalTime());
#endif
        Log(" Average FrameTime: %.2f ms\n", stats.GetAverageFrameTime() * 1000.0);
        Log(" Average Framerate: %.1f FPS\n", stats.GetAverageFPS());
        Log("  1%% Low Framerate: %.1f FPS\n", stats.GetLowFPS(0.01));
        Log("0.1%% Low Framerate: %.1f FPS\n", stats.GetLowFPS(0.001));
    }
    else
    {
        Log(" No gameplay frames\n");
    }

    Log("--------------------------------------------------------\n\n");

    Log("User Exit\n");
    Log("--------------------------------------------------------\n");

    mpUpdater->BroadcastMessageToAll(eUpdateableMessage_OnExit);
}

//-----------------------------------------------------------------------

void cEngine::SetLogicUpdatesPerSec(int alX)
{
    //Jumping, grabbing and other physics are tuned for 60 updates a second (at 30 the
    //player jumps twice as high and held objects shake), so other rates are not allowed.
    if(alX != 60)
    {
        Warning("LogicUpdatesPerSec %d is not supported, using 60\n", alX);
        alX = 60;
    }
    mlLogicUpdatesPerSec = alX;
}

//-----------------------------------------------------------------------

void cEngine::SetFrameRateLimit(int alFPS)
{
    if(alFPS < 0)
    {
        alFPS = 0;
    }
    //Anything below the logic rate makes no sense (and breaks pacing), clamp it.
    if(alFPS > 0 && alFPS < 30)
    {
        alFPS = 30;
    }

    mlFrameRateLimit = alFPS;
    mdFrameLimitPeriod = alFPS > 0 ? 1.0 / (double)alFPS : 0.0;
    mdNextFrameDeadline = 0.0;
}

//-----------------------------------------------------------------------

void cEngine::WaitForFrameLimit()
{
    if(mdFrameLimitPeriod <= 0.0)
    {
        return;
    }

    double dNow = cPlatform::GetApplicationTimeX();

    // Keep a fixed cadence (deadline += period) so the presented frames are evenly spaced.
    // If we fell behind by more than a frame (load, hitch), start over from now instead
    // of trying to catch up with a burst of frames.
    mdNextFrameDeadline += mdFrameLimitPeriod;
    if(mdNextFrameDeadline < dNow - mdFrameLimitPeriod || mdNextFrameDeadline > dNow + mdFrameLimitPeriod)
    {
        mdNextFrameDeadline = dNow + mdFrameLimitPeriod;
    }

    // Sleep while there is plenty of time left (Sleep has ~1 ms granularity at best)...
    while(mdNextFrameDeadline - dNow > 0.002)
    {
        cPlatform::Sleep(1);
        dNow = cPlatform::GetApplicationTimeX();
    }

    // ...and spin the last bit for accuracy.
    while(dNow < mdNextFrameDeadline)
    {
        dNow = cPlatform::GetApplicationTimeX();
    }
}

//-----------------------------------------------------------------------

bool cEngine::IsGameplayContainer()
{
    //"Default" is the engine's own container (the game world), menus and screens use others
    return mpUpdater->GetCurrentContainerName() == "Default";
}

//-----------------------------------------------------------------------

void cEngine::Exit()
{
    mbGameIsDone = true;
}

bool cEngine::GetGameIsDone()
{
    return mbGameIsDone;
}

//-----------------------------------------------------------------------

float cEngine::GetFPS()
{
    return mpFPSCounter->mfFPS;
}

//-----------------------------------------------------------------------

float cEngine::GetAvgFrameTimeInMS()
{
    return (1.0f / mpFPSCounter->mfFPS) * 1000.0f;
}

//-----------------------------------------------------------------------

void cEngine::SetFPSUpdateRate(float afSec)
{
    mpFPSCounter->mfUpdateRate = afSec;
}
float cEngine::GetFPSUpdateRate()
{
    return mpFPSCounter->mfUpdateRate;
}

//-----------------------------------------------------------------------

cScriptVar *cEngine::CreateLocalVar(const tString& asName)
{
    cScriptVar* pVar;
    pVar = GetLocalVar(asName);
    if(pVar == NULL)
    {
        cScriptVar Var;
        Var.msName = asName;
        m_mapLocalVars.insert(tScriptVarMap::value_type(cString::ToLowerCase(asName), Var));
        pVar = GetLocalVar(asName);
        if(pVar == NULL)
        {
            FatalError("Very strange error when creating script var!\n");
        }
    }
    return pVar;
}

//-----------------------------------------------------------------------

cScriptVar *cEngine::GetLocalVar(const tString& asName)
{
    tScriptVarMapIt it = m_mapLocalVars.find(cString::ToLowerCase(asName));
    if(it == m_mapLocalVars.end())
    {
        return NULL;
    }

    return &it->second;
}

//-----------------------------------------------------------------------

tScriptVarMap *cEngine::GetLocalVarMap()
{
    return &m_mapLocalVars;
}

//-----------------------------------------------------------------------

cScriptVar *cEngine::CreateGlobalVar(const tString& asName)
{
    cScriptVar* pVar;
    pVar = GetGlobalVar(asName);
    if(pVar == NULL)
    {
        cScriptVar Var;
        Var.msName = asName;
        m_mapGlobalVars.insert(tScriptVarMap::value_type(cString::ToLowerCase(asName), Var));
        pVar = GetGlobalVar(asName);
        if(pVar == NULL)
        {
            FatalError("Very strange error when creating script var!\n");
        }
    }
    return pVar;
}

//-----------------------------------------------------------------------

cScriptVar *cEngine::GetGlobalVar(const tString& asName)
{
    tScriptVarMapIt it = m_mapGlobalVars.find(cString::ToLowerCase(asName));
    if(it == m_mapGlobalVars.end())
    {
        return NULL;
    }

    return &it->second;
}

//-----------------------------------------------------------------------

tScriptVarMap *cEngine::GetGlobalVarMap()
{
    return &m_mapGlobalVars;
}

//-----------------------------------------------------------------------

void cEngine::ClearAllVariables()
{
    m_mapGlobalVars.clear();
    m_mapLocalVars.clear();
}

//-----------------------------------------------------------------------

eVariableType cEngine::GetEngineTypeFromString(const tString& asType)
{
    for(int i = 0; i < (int)mvEngineTypeStrings.size(); ++i)
    {
        if(asType == mvEngineTypeStrings[i])
        {
            return (eVariableType)i;
        }
    }

    return eVariableType_LastEnum;
}

eVariableType cEngine::GetEngineTypeFromStringW(const tWString& asType)
{
    return GetEngineTypeFromString(cString::To8Char(asType));
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PRIVATE METHOD
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------
}
