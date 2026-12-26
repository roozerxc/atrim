#ifndef HPL_ENGINE_H
#define HPL_ENGINE_H

#include "system/SystemTypes.h"
#include "engine/EngineTypes.h"

namespace hpl
{

class cUpdater;
class iLowLevelEngineSetup;
class iLowLevelSystem;

class cSystem;
class cInput;
class cResources;
class cGraphics;
class cScene;
class cSound;
class cPhysics;
class cAI;
class cGui;
class cEngine;
class cEngineInitVars;
class iTimer;
class iMutex;

//------------------------------------------------------

/**
 * Frame time statistics: average and the 1% / 0.1% lows of the frames added since Reset.
 * Lows are the average frame rate of the slowest 1% / 0.1% of the frames (not a percentile).
 * Frame times are kept in a 10 us histogram up to 100 ms, longer frames are kept exactly.
 */
class cFrameStats
{
public:
    cFrameStats();

    void Reset();
    void AddFrame(double adSeconds);

    size_t GetFrameCount() const
    {
        return mlFrameCount;
    }
    double GetTotalTime() const
    {
        return mdTotalTime;
    }

    double GetAverageFrameTime() const;
    double GetAverageFPS() const;
    double GetLowFPS(double adFraction) const;

private:
    std::vector<unsigned int> mvHistogram;
    std::vector<double> mvLongFrames;
    size_t mlFrameCount;
    double mdTotalTime;
};

//---------------------------------------------------

/**
 * Average and longest time of something that runs over and over, for showing on screen.
 * The values are of the last period, so they can be read.
 */
class cTimeCounter
{
public:
    cTimeCounter();

    void Add(double adSeconds);
    void EndPeriod();

    float GetAverageMS() const
    {
        return mfAverageMS;
    }
    float GetMaxMS() const
    {
        return mfMaxMS;
    }
    //How many times it ran in the last period
    int GetCount() const
    {
        return mlCount;
    }

private:
    double mdTempSum;
    double mdTempMax;
    int mlTempCount;

    float mfAverageMS;
    float mfMaxMS;
    int mlCount;
};

//---------------------------------------------------

class cFPSCounter
{
public:
    cFPSCounter(iLowLevelSystem* apLowLevelSystem);

    void AddFrame();

    float mfFPS;
    float mfUpdateRate;
private:
    iLowLevelSystem *mpLowLevelSystem;
    int mlFramecounter;
    double mdFrametimestart;
    double mdFrametime;
};

//---------------------------------------------------

class cSetupVarContainer
{
public:
    cSetupVarContainer();

    void AddString(const tString& asName, const tString& asValue);

    void AddInt(const tString& asName, int alValue);
    void AddFloat(const tString& asName, float afValue);
    void AddBool(const tString& asName, bool abValue);

    const tString &GetString(const tString& asName);

    float GetFloat(const tString& asName, float afDefault);
    int GetInt(const tString& asName, int alDefault);
    bool GetBool(const tString& asName, bool abDefault);
private:
    std::map<tString, tString>  m_mapVars;
    tString msBlank;
};

//---------------------------------------------------

extern cEngine *CreateHPLEngine(eHplAPI aApi, tFlag alHplModuleFlags, cEngineInitVars *apVars);
extern void DestroyHPLEngine(cEngine* apGame);

//---------------------------------------------------

class cEngine
{
public:
    cEngine(iLowLevelEngineSetup *apGameSetup, tFlag alHplSetupFlags, cEngineInitVars *apVars);
    ~cEngine();
private:
    void GameInit(iLowLevelEngineSetup *apGameSetup, tFlag alHplSetupFlags, cEngineInitVars *apVars);

public:

    /**
     * Starts the game loop. To make stuff run they must be added as updatables..
     */
    void Run();
    /**
     * Exists the game.
     * \todo is this a good way to do it? Should game be global. If so, make a singleton.
     */
    void Exit();
    bool GetGameIsDone();

    /**
     * Call when current frame is not a real gameplay frame (loading screens etc).
     * Frame is left out of the frame statistics and the frame profiler.
     * Frames outside the "Default" updater container (menus, journal, inventory, load screen)
     * and frames without window focus are left out without this call.
     */
    void MarkFrameAsNonGameplay()
    {
        mbNonGameplayFrame = true;
    }

    /**
     * Statistics of the gameplay frames of this session.
     */
    const cFrameStats& GetSessionFrameStats() const
    {
        return mSessionFrameStats;
    }

    cScene *GetScene()
    {
        return mpScene;
    }
    cResources *GetResources()
    {
        return mpResources;
    }
    cUpdater *GetUpdater()
    {
        return mpUpdater;
    }
    cSystem *GetSystem()
    {
        return mpSystem;
    }
    cInput *GetInput()
    {
        return mpInput;
    }
    cGraphics *GetGraphics()
    {
        return mpGraphics;
    }
    cSound *GetSound()
    {
        return mpSound;
    }
    cPhysics *GetPhysics()
    {
        return mpPhysics;
    }
    cAI *GetAI()
    {
        return mpAI;
    }
    cGui *GetGui()
    {
        return mpGui;
    }

    void SetSpeedMul(double adX)
    {
        dSpeedMul = adX;
    }
    double GetSpeedMul()
    {
        return dSpeedMul;
    }

    float GetFPS();
    float GetAvgFrameTimeInMS();

    void SetFPSUpdateRate(float afSec);
    float GetFPSUpdateRate();

    /**
     * CPU time of a logic tick and of drawing a frame (without the buffer swap), updated once a second.
     */
    const cTimeCounter& GetLogicTimeCounter() const
    {
        return mLogicTimeCounter;
    }
    const cTimeCounter& GetRenderTimeCounter() const
    {
        return mRenderTimeCounter;
    }

    double GetFrameTime()
    {
        return dFrameTime;
    }

    /**
     * Time between the last two per frame mouse reads. Not the same as GetFrameTime, which is
     * measured before the logic ticks run: the mouse is read after them. Use this for things that
     * depend on how fast the mouse moved.
     */
    double GetInputFrameTime()
    {
        return dInputFrameTime;
    }

    double GetLogicTime()
    {
        return dLogicTime;
    }

    double GetRenderAlpha()
    {
        return dRenderAlpha;
    }

    double GetFixedDelta()
    {
        return kFixedDelta;
    }

    /**
     * Logic ticks still to run this frame, counting the one running now (1 outside of ticks).
     * With a low frame rate several ticks run back to back per frame, input that is read once
     * per frame can be spread over them with this.
     */
    int GetLogicTicksLeftThisFrame()
    {
        int lLeft = mlTicksThisFrame - iUpdatesOnCurrentFrame;
        return lLeft > 0 ? lLeft : 1;
    }

    /**
     * Logic ticks per second (30 - 60, default 60). Must be set before the engine is created.
     * Fewer ticks means less CPU time spent on logic, rendering is interpolated between ticks either way.
     */
    static void SetLogicUpdatesPerSec(int alX);
    static int GetLogicUpdatesPerSec()
    {
        return mlLogicUpdatesPerSec;
    }

    /**
     * Optional frame rate cap (0 = off). Helps frame pacing when running far above the
     * refresh rate without vsync (frames are presented at a steady rate instead of as fast
     * as possible).
     */
    void SetFrameRateLimit(int alFPS);
    int GetFrameRateLimit()
    {
        return mlFrameRateLimit;
    }

    static void SetDeviceWasPlugged()
    {
        mbDevicePlugged = true;
    }
    static void SetDeviceWasRemoved()
    {
        mbDeviceRemoved = true;
    }

    ///// SCRIPT VAR METHODS ////////////////////

    cScriptVar *CreateLocalVar(const tString& asName);
    cScriptVar *GetLocalVar(const tString& asName);
    tScriptVarMap *GetLocalVarMap();
    cScriptVar *CreateGlobalVar(const tString& asName);
    cScriptVar *GetGlobalVar(const tString& asName);
    tScriptVarMap *GetGlobalVarMap();

    void ClearAllVariables();

    ////// ENGINE VARIABLES /////////////////////

    eVariableType GetEngineTypeFromString(const tString& asType);
    eVariableType GetEngineTypeFromStringW(const tWString& asType);
    const tString &GetEngineTypeString(eVariableType aType)
    {
        return mvEngineTypeStrings[aType];
    }
private:
    volatile bool mbGameIsDone;
    bool mbNonGameplayFrame;
    bool mbPaused;

    const int iMaxGameUpdates;
    const double kMaxFrameTime;
    const double kFixedDelta;
    static int mlLogicUpdatesPerSec;

    int iUpdatesOnCurrentFrame;
    int mlTicksThisFrame;

    double dAccumulator;
    double dLogicTime;
    double dSpeedMul;

    double dFrameTime;
    double dCurrentTime;

    double dInputFrameTime;
    double dLastInputTime;

    double dRenderAlpha;

    int mlFrameRateLimit;
    double mdFrameLimitPeriod;
    double mdNextFrameDeadline;

    cFrameStats mSessionFrameStats;

    cTimeCounter mLogicTimeCounter;
    cTimeCounter mRenderTimeCounter;
    double mdTimeCounterStart;

    void WaitForFrameLimit();
    bool IsGameplayContainer();

    iLowLevelEngineSetup *mpGameSetup;
    cUpdater *mpUpdater;

    iMutex *mpMutex;

    cFPSCounter *mpFPSCounter;

    iTimer *mpFrameTimer;

    tScriptVarMap m_mapLocalVars;
    tScriptVarMap m_mapGlobalVars;

    bool mbApplicationHasInputFocus;
    bool mbApplicationHasMouseFocus;
    bool mbApplicationIsVisible;

    static bool mbDevicePlugged;
    static bool mbDeviceRemoved;

    tStringVec mvEngineTypeStrings;

    //Modules that Game connnect to:
    cResources *mpResources;
    cSystem *mpSystem;
    cInput *mpInput;
    cGraphics *mpGraphics;
    cScene *mpScene;
    cSound *mpSound;
    cPhysics *mpPhysics;
    cAI *mpAI;
    cGui *mpGui;
};

};
#endif // HPL_ENGINE_H
