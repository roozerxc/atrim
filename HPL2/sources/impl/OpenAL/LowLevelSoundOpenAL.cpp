
#include "impl/OpenAL/LowLevelSoundOpenAL.h"
#include "system/String.h"
#include "impl/OpenAL/OpenALSoundData.h"
#include "impl/OpenAL/OpenALSoundEnvironment.h"
#include "impl/OpenAL/SilentSound.h"

#include "math/Math.h"

#include "system/LowLevelSystem.h"

#include "OpenAL/OAL_Funcs.h"
#include "OpenAL/OAL_Effect_Reverb.h"
#include "OpenAL/OAL_Dispatch.h"

namespace hpl
{

//-----------------------------------------------------------------------

cSoundDeviceIdentifierOpenAL::cSoundDeviceIdentifierOpenAL(int alID, const tString& asName, const tString& asDisplayName,
        bool abDefault, bool abSystemDefault)
{
    mlID = alID;
    msName = asName;
    msDisplayName = asDisplayName;
    mbDefault = abDefault;
    mbSystemDefault = abSystemDefault;
}

//-----------------------------------------------------------------------

static const char* gsBuiltInSoftware = "Generic Software";
static const char* gsBuiltInHardware = "Generic Hardware";
static const char* gsBuiltInOn = " on ";

void iLowLevelSound::PopulateAvailableSoundDevices(tSoundDeviceVec& avSoundDeviceVec)
{
    STLDeleteAll(avSoundDeviceVec);

    tStringVec vDeviceNames = OAL_Info_GetOutputDevices();
    tString sDefaultName = OAL_Info_GetDefaultOutputDevice();

    ////////////////////////////
    // Built-in OpenAL: one entry per sound card, "Generic Software[ on <card>]", shown by the card's name.
    // "Generic Hardware[ on <card>]" is not an entry of its own but the hardware acceleration of the
    // matching software entry (it is only listed for cards that have it).
    if(OAL_Dispatch_IsBuiltIn())
    {
        const tString sSoftware = gsBuiltInSoftware;
        const tString sHardware = gsBuiltInHardware;
        const tString sSoftwareOn = sSoftware + gsBuiltInOn;

        for(int i = 0; i < (int)vDeviceNames.size(); ++i)
        {
            const tString& sDev = vDeviceNames[i];
            bool bSystemDefault = (sDev == sSoftware);
            if(bSystemDefault == false && sDev.compare(0, sSoftwareOn.size(), sSoftwareOn) != 0)
            {
                continue;
            }

            tString sDisplayName = bSystemDefault ? tString("Default Device") : sDev.substr(sSoftwareOn.size());
            cSoundDeviceIdentifierOpenAL* pSndDev = hplNew(cSoundDeviceIdentifierOpenAL, ((int)avSoundDeviceVec.size(), sDev, sDisplayName,
                                                    sDev == sDefaultName, bSystemDefault));
            avSoundDeviceVec.push_back(pSndDev);
        }

        for(int i = 0; i < (int)vDeviceNames.size(); ++i)
        {
            const tString& sDev = vDeviceNames[i];
            if(sDev.compare(0, sHardware.size(), sHardware) != 0)
            {
                continue;
            }

            // "Generic Hardware" pairs with "Generic Software", "Generic Hardware on X" with "Generic Software on X"
            tString sSoftwareName = sSoftware + sDev.substr(sHardware.size());
            for(int j = 0; j < (int)avSoundDeviceVec.size(); ++j)
            {
                cSoundDeviceIdentifierOpenAL* pSndDev = static_cast<cSoundDeviceIdentifierOpenAL*>(avSoundDeviceVec[j]);
                if(pSndDev->GetName() == sSoftwareName)
                {
                    pSndDev->SetHardwareName(sDev);
                    break;
                }
            }
        }

        if(avSoundDeviceVec.empty() == false)
        {
            return;
        }
        // Nothing recognised (should not happen): list the names as they are
    }

    ////////////////////////////
    // OpenAL from a DLL (OpenAL Soft, Creative's router): every device as it is
    bool bDefaultFound = false;
    for(int i = 0; i < (int)vDeviceNames.size(); ++i)
    {
        const tString& sDev = vDeviceNames[i];
        bool bIsDefault = false;

        if(bDefaultFound == false && cString::GetFirstStringPos(sDev, sDefaultName) != -1)
        {
            bDefaultFound = true;
            bIsDefault = true;
        }

        iSoundDeviceIdentifier* pSndDev = hplNew(cSoundDeviceIdentifierOpenAL, ((int)avSoundDeviceVec.size(), sDev, sDev, bIsDefault, false));
        avSoundDeviceVec.push_back(pSndDev);
    }
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// CONSTRUCTORS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

cLowLevelSoundOpenAL::cLowLevelSoundOpenAL()
{
    //Order sounds named without an extension are looked for in: lossless first
    mvFormats[0] = "WAV";
    mvFormats[1] = "FLAC";
    mvFormats[2] = "OGG";
    mvFormats[3] = "";
    mbInitialized = false;
    mbEnvAudioEnabled = false;
    mbNullEffectAttached = false;
    mlCurrentSoundDevID = -1;
    mpEffect = NULL;
    mpNoSoundDevice = hplNew(cSoundDeviceIdentifierOpenAL, (-1, "", "No Sound", false, false));
}

//-----------------------------------------------------------------------

cLowLevelSoundOpenAL::~cLowLevelSoundOpenAL()
{
    if(mbInitialized)
    {
        OAL_Close();
    }
    hplDelete(mpNoSoundDevice);
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PUBLIC METHOD
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

iSoundData *cLowLevelSoundOpenAL::LoadSoundData(const tString& asName, const tWString& asFilePath,
        const tString& asType, bool abStream, bool abLoopStream)
{
    if(mbSilent)
    {
        cSilentSoundData* pSilentData = hplNew( cSilentSoundData, (asName, abStream) );
        pSilentData->SetLoopStream(abLoopStream);
        if(pSilentData->CreateFromFile(asFilePath) == false)
        {
            hplDelete(pSilentData);
            return NULL;
        }
        return pSilentData;
    }

    cOpenALSoundData* pSoundData = hplNew( cOpenALSoundData, (asName, abStream) );
    pSoundData->SetLoopStream(abLoopStream);

    if(pSoundData->CreateFromFile(asFilePath) == false)
    {
        hplDelete(pSoundData);
        return NULL;
    }

    return pSoundData;
}

//-----------------------------------------------------------------------

void cLowLevelSoundOpenAL::GetSupportedFormats(tStringList &alstFormats)
{
    int lPos = 0;

    while(mvFormats[lPos] != "")
    {
        alstFormats.push_back(mvFormats[lPos]);
        lPos++;
    }
}
//-----------------------------------------------------------------------

void cLowLevelSoundOpenAL::UpdateSound(double adFixedDelta)
{
    if(mbSilent)
    {
        cSilentSoundChannel::AdvanceClock(adFixedDelta);
        return;
    }

    OAL_Update();

    ////////////////////////////
    // Report stalls caused by the stream thread (decoding while the game needed the source).
    // Only waits long enough to notice, slow cards and CPUs have short ones all the time.
    float fLockWaitMs, fRefillMs;
    int lLockWaits;
    char sFile[96];
    OAL_Info_GetStreamStalls(&fLockWaitMs, &lLockWaits, &fRefillMs, sFile, sizeof(sFile));
    if(fLockWaitMs >= 10.0f)
    {
        Log("Sound stream stall: game waited %.1f ms (%d waits), slowest refill %.1f ms '%s'\n",
            fLockWaitMs, lLockWaits, fRefillMs, sFile);
    }

    ////////////////////////////
    // Refills slow enough to make a stream skip, with what they spent the time on
    char sSlowRefill[256];
    if(OAL_Info_GetSlowStreamRefill(sSlowRefill, sizeof(sSlowRefill)))
    {
        Log("Slow stream refill: %s\n", sSlowRefill);
    }
}

//-----------------------------------------------------------------------

void cLowLevelSoundOpenAL::SetListenerAttributes(const cVector3f &avPos, const cVector3f &avVel,
        const cVector3f &avForward, const cVector3f &avUp)
{
    mvListenerPosition = avPos;
    mvListenerVelocity = avVel;
    mvListenerForward = avForward;
    mvListenerUp = avUp;

    mvListenerRight = cMath::Vector3Cross(mvListenerForward, mvListenerUp);

//        m_mtxListener = cMatrixf(
//                -mvListenerRight.x, -mvListenerRight.y,-mvListenerRight.z, avPos.x,
//                -mvListenerUp.x, -mvListenerUp.y,-mvListenerUp.z, avPos.y,
//                -mvListenerForward.x, -mvListenerForward.y,-mvListenerForward.z, avPos.z,
//                0, 0,0, 1
//            );
    m_mtxListener = cMatrixf::Identity;
    m_mtxListener.SetRight(mvListenerRight);
    m_mtxListener.SetUp(mvListenerUp);
    m_mtxListener.SetForward(mvListenerForward * -1);
    m_mtxListener = cMath::MatrixInverse(m_mtxListener);
    m_mtxListener.SetTranslation(mvListenerPosition);

    if(mbSilent)
    {
        return;
    }
    OAL_Listener_SetAttributes ( avPos.v, avVel.v, (avForward * (-1)).v, avUp.v );
}

//-----------------------------------------------------------------------

void cLowLevelSoundOpenAL::SetListenerPosition(const cVector3f &avPos)
{
    mvListenerPosition = avPos;

    if(mbSilent)
    {
        return;
    }
    OAL_Listener_SetAttributes ( avPos.v, mvListenerVelocity.v, (mvListenerForward * (-1)).v, mvListenerUp.v );
}

//-----------------------------------------------------------------------

void cLowLevelSoundOpenAL::SetListenerAttenuation (bool abEnabled)
{
    mbListenerAttenuation = abEnabled;
}

//-----------------------------------------------------------------------

void cLowLevelSoundOpenAL::SetSetRolloffFactor(float afFactor)
{
    if(mbSilent)
    {
        return;
    }
    OAL_SetRollOffFactor ( afFactor );
}

//-----------------------------------------------------------------------

void cLowLevelSoundOpenAL::SetVolume(float afVolume)
{
    mfVolume = afVolume;

    if(mbSilent)
    {
        return;
    }
    OAL_Listener_SetMasterVolume ( mbMuted ? 0.0f : afVolume );
}

void cLowLevelSoundOpenAL::SetMuted(bool abX)
{
    if(mbMuted == abX)
    {
        return;
    }
    mbMuted = abX;

    if(mbSilent)
    {
        return;
    }
    OAL_Listener_SetMasterVolume ( mbMuted ? 0.0f : mfVolume );
}

//-----------------------------------------------------------------------

/*void cLowLevelSoundOpenAL::LogSoundStatus()
{
    //mbLogSounds = !mbLogSounds;
    //OAL_SetLoggingEnabled ( mbLogSounds );
}
*/
//-----------------------------------------------------------------------

void cLowLevelSoundOpenAL::Init(const tString& asSoundDeviceName, bool abHardwareAcceleration, bool abNoSound, bool abUseEnvAudio, int alMaxChannels,
                                int alStreamUpdateFreq, bool abUseThreading, bool abUseVoiceManagement,
                                int alMaxMonoSourceHint, int alMaxStereoSourceHint,
                                int alStreamingBufferSize, int alStreamingBufferCount, bool abEnableLowLevelLog)
{

    // Any need to create this??
    //cOpenALSoundEnvironment* pEnv = hplNew(cOpenALSoundEnvironment,());

    mbLogSounds = abEnableLowLevelLog;

    if(abNoSound)
    {
        Log(" Sound disabled (-nosound): no sound device is opened, sounds play silently\n");
        StartSilent();
        return;
    }

    Log(" Initializing OpenAL\n");

    cOAL_Init_Params initParams;
    initParams.mbVoiceManagement = abUseVoiceManagement;
    initParams.mlNumSourcesHint = alMaxChannels;
    initParams.mlUpdateFreq = alStreamUpdateFreq;
    initParams.mlStreamingBufferCount = alStreamingBufferCount;
    initParams.mlStreamingBufferSize = alStreamingBufferSize;
    initParams.mlMinMonoSourcesHint = alMaxMonoSourceHint;
    initParams.mlMinStereoSourcesHint = alMaxStereoSourceHint;
    initParams.mbUseThread = abUseThreading;
    initParams.mlOutputFreq = 44100;
    initParams.msDeviceName = "";
    initParams.mbUseEFX = abUseEnvAudio;

    if(mbLogSounds)
    {
        Log("  Sound logging enabled\n");
    }

    /////////////////////////////////////////////////////////
    // List all available devices
    Log("  Available OpenAL devices:\n");
    const tSoundDeviceVec& vSndDevices = GetAvailableSoundDevices();
    if(vSndDevices.empty())
    {
        Warning("   No sound devices available! The game runs without sound\n");
        StartSilent();
        return;
    }

    for(int i = 0; i < (int)vSndDevices.size(); ++i)
    {
        iSoundDeviceIdentifier* pSndDev = vSndDevices[i];
        Log("   %i. %s", pSndDev->GetID(), pSndDev->GetName().c_str());
        if(pSndDev->HasHardwareAcceleration())
        {
            Log(" (hardware: %s)", pSndDev->GetHardwareName().c_str());
        }
        Log("%s\n", pSndDev->IsDefault() ? " (OpenAL default)" : "");
    }

    const tSoundDeviceVec& vValidSndDevices = GetFilteredSoundDevices();
    if(vValidSndDevices.empty())
    {
        Warning("  No valid sound devices available! Using implementation default\n");
    }

    /////////////////////////////////////////////////////////
    // The configured device (saved by its OpenAL name), else the default one
    iSoundDeviceIdentifier* pWantedDev = NULL;
    if(asSoundDeviceName.empty() == false)
    {
        for(int i = 0; i < (int)vSndDevices.size(); ++i)
        {
            if(vSndDevices[i]->GetName() == asSoundDeviceName)
            {
                pWantedDev = vSndDevices[i];
                break;
            }
        }

        if(pWantedDev == NULL)
        {
            Warning("  Sound device '%s' from the settings is not available (unplugged, or another OpenAL is used), using the default device\n",
                    asSoundDeviceName.c_str());
        }
    }
    if(pWantedDev == NULL)
    {
        pWantedDev = GetFirstDefaultDevice();
    }

    int lCurrentDevID = -1;
    bool bHardware = abHardwareAcceleration && pWantedDev->HasHardwareAcceleration();
    initParams.msDeviceName = bHardware ? pWantedDev->GetHardwareName() : pWantedDev->GetName();

    Log("  Trying to open device \'%s\'...\n", initParams.msDeviceName.c_str());
    tString sLogFileName = cString::ReplaceCharTo(initParams.msDeviceName, " ", "_");
    OAL_SetupLogging(mbLogSounds, eOAL_LogOutput_File, eOAL_LogVerbose_High, "HPL_OpenAL_" + sLogFileName);

    mbInitialized = OAL_Init(initParams);

    //////////////////////////////////////////////////////////////////////
    // Hardware acceleration failed: same device without it
    if(mbInitialized == false && bHardware)
    {
        Log("  Failed\n  Trying without hardware acceleration...\n");
        bHardware = false;
        initParams.msDeviceName = pWantedDev->GetName();
        mbInitialized = OAL_Init(initParams);
    }

    if(mbInitialized)
    {
        lCurrentDevID = pWantedDev->GetID();
    }

    //////////////////////////////////////////////////////////////////////
    // If the above failed, try the other valid devices until one works
    if(mbInitialized == false)
    {
        Log("  Failed\n  Finding first device matching filter that works...\n");

        for(int i = 0; i < (int)vValidSndDevices.size(); ++i)
        {
            iSoundDeviceIdentifier* pDev = vValidSndDevices[i];
            if(pDev == pWantedDev)
            {
                continue;
            }

            initParams.msDeviceName = pDev->GetName();

            mbInitialized = OAL_Init(initParams);
            if(mbInitialized)
            {
                lCurrentDevID = pDev->GetID();
                Log("  Device name: %s\n", pDev->GetName().c_str() );

                break;
            }
        }
    }

    /////////////////////////////////////////////////
    // If the above fails, let OpenAL choose
    if(mbInitialized == false)
    {
        Log("  Failed\n  Trying to let your OpenAL driver pick the device...\n");

        initParams.msDeviceName = "";
        mbInitialized = OAL_Init(initParams);
        if (mbInitialized)
        {
            tString sDeviceName = tString(OAL_Info_GetDeviceName());
            for(int i = 0; i < (int)vSndDevices.size(); ++i)
            {
                /////////////////////////////////////////////////////////////////////////////////////
                // There is chance the picked device name doesn't match any of the enumerated ones
                // but should be the first that has it as substring (not 100% sure about this though)
                if(cString::GetFirstStringPos(vSndDevices[i]->GetName(), sDeviceName) != -1)
                {
                    lCurrentDevID = vSndDevices[i]->GetID();
                    break;
                }
            }
            Log("  Device name: %s\n", sDeviceName.c_str());
        }
    }

    //////////////////////////////////////////////////////////////////////
    // If none of the above worked, then we are pretty much screwed
    if(mbInitialized == false)
    {
        Warning("Failed! No sound device could be opened, the game runs without sound\n");
        StartSilent();
        return;
    }

    mlCurrentSoundDevID = lCurrentDevID;
    mbHardwareAcc = bHardware;
    Log("  Success!%s\n", mbHardwareAcc ? " (hardware acceleration)" : "");

    OAL_SetDistanceModel(eOAL_DistanceModel_None);


    //Log("  Device name: %s\n", OAL_Info_GetDeviceName() );
    Log("  Number of mono sources: %d\n", OAL_Info_GetNumSources());
    Log("  Streaming setup: %d Buffers x %d bytes each\n", OAL_Info_GetStreamBufferCount(), OAL_Info_GetStreamBufferSize());

    //Log(" Vendor name: %s\n", pDeviceInfo->sVendorName );
    //Log(" Renderer: %s\n", pDeviceInfo->sRenderer );
    //Log("  OpenAL Version Supported: %d.%d\n", OAL_Info_GetMajorVersion(), OAL_Info_GetMinorVersion() );
    //Log("  Available extensions:\n");
    //for ( int i = 0; i < OAL_ pDeviceInfo->vsExtensions->size(); ++i )
    //Log(" \t%s\n", (*pDeviceInfo->vsExtensions)[i].c_str());

#ifdef _WIN32
    if(abUseEnvAudio)
    {
        mbEnvAudioEnabled = OAL_Info_IsEFXActive();
        mpEffect = OAL_Effect_Reverb_Create();
        if (mbEnvAudioEnabled && (mpEffect != NULL))
        {
            //SetSoundEnvironment(NULL);
            OAL_EffectSlot_AttachEffect(0, (cOAL_Effect*)mpEffect);
            OAL_EffectSlot_SetAutoAdjust(0, false);

            SetEnvVolume(1.0f);

            Log("  Setting up Environmental Audio...Success.\n");
        }
        else
        {
            Log("  Setting up Environmental Audio...Failed.\n");
        }
    }
#endif


    //Default listener settings.
    float Pos[3] = {0, 0, 0};
    float Vel[3] = {0, 0, 0};

    mvListenerForward = cVector3f(0, 0, 1);
    mvListenerUp = cVector3f(0, 1, 0);

    OAL_Listener_SetAttributes ( Pos, Vel, mvListenerForward.v, mvListenerUp.v );

    //Default volume:
    SetVolume(1.0f);
}

//-----------------------------------------------------------------------


void cLowLevelSoundOpenAL::SetEnvVolume( float afEnvVolume )
{
    if (!mbEnvAudioEnabled)
    {
        return;
    }

    if (afEnvVolume < 0)
    {
        afEnvVolume = 0;
    }
    if (afEnvVolume > 1)
    {
        afEnvVolume = 1;
    }
    mfEnvVolume = afEnvVolume;
    OAL_EffectSlot_SetGain(0, mfEnvVolume);
}

//-----------------------------------------------------------------------

iSoundDeviceIdentifier *cLowLevelSoundOpenAL::GetCurrentSoundDevice()
{
    if(mbSilent)
    {
        return mpNoSoundDevice;
    }

    if(mlCurrentSoundDevID < 0 || mlCurrentSoundDevID >= (int)mvSoundDevices.size())
    {
        return GetFirstDefaultDevice();
    }

    return mvSoundDevices[mlCurrentSoundDevID];
}

//-----------------------------------------------------------------------

iSoundEnvironment *cLowLevelSoundOpenAL::LoadSoundEnvironment(const tString &asFilePath)
{
    if (!mbEnvAudioEnabled)
    {
        return NULL;
    }

    /////////////////////////////////////////////
    ///Check if sound already exist
    iSoundEnvironment *pSE = GetSoundEnvironmentFromFileName(asFilePath);
    if(pSE)
    {
        return pSE;
    }

    /////////////////////////////////////////////
    ///Create new and load from file
    cOpenALSoundEnvironment* pSoundEnv = hplNew(cOpenALSoundEnvironment, ());

    if (pSoundEnv->CreateFromFile(asFilePath) == false)
    {
        hplDelete(pSoundEnv);
        return NULL;
    }

    pSoundEnv->SetFileName(cString::ToLowerCase(asFilePath));

    mlstSoundEnv.push_back(pSoundEnv);

    //Log(" Created %d '%s'\n",pSoundEnv, pSoundEnv->GetName().c_str());

    return pSoundEnv;

}

//-----------------------------------------------------------------------

void cLowLevelSoundOpenAL::SetSoundEnvironment ( iSoundEnvironment* apSoundEnv )
{
    if (!mbEnvAudioEnabled)
    {
        return;
    }

    if (apSoundEnv == NULL)
    {
        //Log(" Setting null env\n");
        //if (mbNullEffectAttached == false)
        //{
        //    mbNullEffectAttached = true;

        OAL_Effect_Reverb_SetDensity(mpEffect, 0);
        OAL_Effect_Reverb_SetDiffusion(mpEffect, 0);
        OAL_Effect_Reverb_SetEchoTime (mpEffect, 0);
        OAL_Effect_Reverb_SetEchoDepth (mpEffect, 0);
        OAL_Effect_Reverb_SetModulationTime(mpEffect, 0);
        OAL_Effect_Reverb_SetModulationDepth(mpEffect, 0);
        OAL_Effect_Reverb_SetGain(mpEffect, 0);
        OAL_Effect_Reverb_SetGainHF(mpEffect, 0);
        OAL_Effect_Reverb_SetGainLF(mpEffect, 0);
        OAL_Effect_Reverb_SetReflectionsDelay(mpEffect, 0);
        OAL_Effect_Reverb_SetReflectionsGain(mpEffect, 0);
        OAL_Effect_Reverb_SetLateReverbGain(mpEffect, 0);
        OAL_Effect_Reverb_SetLateReverbDelay( mpEffect, 0);
        OAL_Effect_Reverb_SetHFReference(mpEffect, 0);
        OAL_Effect_Reverb_SetLFReference(mpEffect, 0);
        OAL_Effect_Reverb_SetAirAbsorptionGainHF(mpEffect, 0);
        OAL_Effect_Reverb_SetDecayTime( mpEffect, 0);
        OAL_Effect_Reverb_SetDecayHFRatio (mpEffect, 0);
        OAL_Effect_Reverb_SetDecayLFRatio (mpEffect, 0);
        OAL_Effect_Reverb_SetDecayHFLimit(mpEffect, 0);
        OAL_Effect_Reverb_SetRoomRolloffFactor(mpEffect, 0);
        //}
        return;
    }
    //Log(" Setting non-null env\n");

    cOpenALSoundEnvironment* pEnv = (cOpenALSoundEnvironment*) apSoundEnv;

    OAL_Effect_Reverb_SetDensity(mpEffect, pEnv->GetDensity());
    OAL_Effect_Reverb_SetDiffusion(mpEffect, pEnv->GetDiffusion());
    OAL_Effect_Reverb_SetEchoTime (mpEffect, pEnv->GetEchoTime());
    OAL_Effect_Reverb_SetEchoDepth (mpEffect, pEnv->GetEchoDepth());
    OAL_Effect_Reverb_SetModulationTime(mpEffect, pEnv->GetModulationTime());
    OAL_Effect_Reverb_SetModulationDepth(mpEffect, pEnv->GetModulationDepth());
    OAL_Effect_Reverb_SetGain(mpEffect, pEnv->GetGain());
    OAL_Effect_Reverb_SetGainHF(mpEffect, pEnv->GetGainHF());
    OAL_Effect_Reverb_SetGainLF(mpEffect, pEnv->GetGainLF());
    OAL_Effect_Reverb_SetReflectionsDelay(mpEffect, pEnv->GetReflectionsDelay());
    OAL_Effect_Reverb_SetReflectionsGain(mpEffect, pEnv->GetReflectionsGain());
    OAL_Effect_Reverb_SetLateReverbGain(mpEffect, pEnv->GetLateReverbGain());
    OAL_Effect_Reverb_SetLateReverbDelay( mpEffect, pEnv->GetLateReverbDelay());
    OAL_Effect_Reverb_SetHFReference(mpEffect, pEnv->GetHFReference());
    OAL_Effect_Reverb_SetLFReference(mpEffect, pEnv->GetLFReference());
    OAL_Effect_Reverb_SetAirAbsorptionGainHF(mpEffect, pEnv->GetAirAbsorptionGainHF());
    OAL_Effect_Reverb_SetDecayTime( mpEffect, pEnv->GetDecayTime());
    OAL_Effect_Reverb_SetDecayHFRatio (mpEffect, pEnv->GetDecayHFRatio());
    OAL_Effect_Reverb_SetDecayLFRatio (mpEffect, pEnv->GetDecayLFRatio());
    OAL_Effect_Reverb_SetDecayHFLimit(mpEffect, pEnv->GetDecayHFLimit());
    OAL_Effect_Reverb_SetRoomRolloffFactor(mpEffect, pEnv->GetRoomRolloffFactor());

    /*Log(" %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f\n",
        mpEffect->GetDensity(),
        mpEffect->GetDiffusion(),
        mpEffect->GetEchoTime(),
        mpEffect->GetEchoDepth(),
        mpEffect->GetModulationTime(),
        mpEffect->GetModulationDepth(),
        mpEffect->GetGain(),
        mpEffect->GetGainHF(),
        mpEffect->GetGainLF(),
        mpEffect->GetReflectionsDelay(),
        mpEffect->GetReflectionsGain(),
        mpEffect->GetLateReverbGain(),
        mpEffect->GetLateReverbDelay(),
        mpEffect->GetHFReference(),
        mpEffect->GetLFReference(),
        mpEffect->GetAirAbsorptionGainHF(),
        mpEffect->GetDecayTime(),
        mpEffect->GetDecayHFRatio(),
        mpEffect->GetDecayLFRatio(),
        mpEffect->GetRoomRolloffFactor());*/

//        if (mbNullEffectAttached)
//            mbNullEffectAttached = false;

    //OAL_UpdateEffectSlots();
    OAL_EffectSlot_AttachEffect(0, (cOAL_Effect*)mpEffect);

}

//-----------------------------------------------------------------------

void cLowLevelSoundOpenAL::FadeSoundEnvironment( iSoundEnvironment* apSourceSoundEnv, iSoundEnvironment* apDestSoundEnv, float afT )
{
    if (!mbEnvAudioEnabled)
    {
        return;
    }

    if (afT < 0)
    {
        afT = 0;
    }
    if (afT > 1)
    {
        afT = 1;
    }

    float fOneMinusT = 1 - afT;

    if ((apSourceSoundEnv == NULL) && (apDestSoundEnv == NULL))
    {
        return;
    }

    cOpenALSoundEnvironment pEnv;

    cOpenALSoundEnvironment* pSrcEnv = (cOpenALSoundEnvironment*) apSourceSoundEnv;
    cOpenALSoundEnvironment* pDstEnv = (cOpenALSoundEnvironment*) apDestSoundEnv;

    if (pSrcEnv == NULL)
    {
        /*
        SetSoundEnvironment(apDestSoundEnv);
        OAL_EffectSlot_SetGain(0, afT * mfEnvVolume);
        return;
        */
        pEnv.SetDensity(    pDstEnv->GetDensity()*afT    );
        pEnv.SetDiffusion(    pDstEnv->GetDiffusion()*afT    );
        pEnv.SetGain(        pDstEnv->GetGain()*afT);
        pEnv.SetGainHF(        pDstEnv->GetGainHF()*afT);
        pEnv.SetGainLF(        pDstEnv->GetGainLF()*afT);
        pEnv.SetDecayTime(    pDstEnv->GetDecayTime()*afT);
        pEnv.SetDecayLFRatio(    pDstEnv->GetDecayLFRatio()*afT);
        pEnv.SetReflectionsGain(    pDstEnv->GetReflectionsGain()*afT);
        pEnv.SetReflectionsDelay(    pDstEnv->GetReflectionsDelay()*afT);
        pEnv.SetLateReverbGain(pDstEnv->GetLateReverbGain()*afT);
        pEnv.SetLateReverbDelay(pDstEnv->GetLateReverbDelay()*afT);
        pEnv.SetEchoTime(pDstEnv->GetEchoTime()*afT);
        pEnv.SetEchoDepth(pDstEnv->GetEchoDepth()*afT);
        pEnv.SetModulationTime(pDstEnv->GetModulationTime()*afT);
        pEnv.SetModulationDepth(pDstEnv->GetModulationDepth()*afT);
        pEnv.SetAirAbsorptionGainHF(pDstEnv->GetAirAbsorptionGainHF()*afT);
        pEnv.SetHFReference(pDstEnv->GetHFReference()*afT);
        pEnv.SetLFReference(pDstEnv->GetLFReference()*afT);
        pEnv.SetRoomRolloffFactor(pDstEnv->GetRoomRolloffFactor()*afT);
        pEnv.SetDecayHFLimit(pDstEnv->GetDecayHFLimit());

    }
    else if (pDstEnv == NULL)
    {
        /*SetSoundEnvironment( apDestSoundEnv);//((*apSourceSoundEnv)*afT));
        OAL_EffectSlot_SetGain(0, fOneMinusT * mfEnvVolume);
        return;*/
        pEnv.SetDensity(    pSrcEnv->GetDensity()*fOneMinusT    );
        pEnv.SetDiffusion(    pSrcEnv->GetDiffusion()*fOneMinusT        );
        pEnv.SetGain(        pSrcEnv->GetGain()*fOneMinusT);
        pEnv.SetGainHF(        pSrcEnv->GetGainHF()*fOneMinusT);
        pEnv.SetGainLF(        pSrcEnv->GetGainLF()*fOneMinusT    );
        pEnv.SetDecayTime(    pSrcEnv->GetDecayTime()*fOneMinusT);
        pEnv.SetDecayLFRatio(pSrcEnv->GetDecayLFRatio()*fOneMinusT );
        pEnv.SetReflectionsGain(pSrcEnv->GetReflectionsGain()*fOneMinusT);
        pEnv.SetReflectionsDelay(pSrcEnv->GetReflectionsDelay()*fOneMinusT);
        pEnv.SetLateReverbGain(pSrcEnv->GetLateReverbGain()*fOneMinusT);
        pEnv.SetLateReverbDelay(pSrcEnv->GetLateReverbDelay()*fOneMinusT);
        pEnv.SetEchoTime(pSrcEnv->GetEchoTime()*fOneMinusT);
        pEnv.SetEchoDepth(pSrcEnv->GetEchoDepth()*fOneMinusT );
        pEnv.SetModulationTime(pSrcEnv->GetModulationTime()*fOneMinusT);
        pEnv.SetModulationDepth(pSrcEnv->GetModulationDepth()*fOneMinusT );
        pEnv.SetAirAbsorptionGainHF(pSrcEnv->GetAirAbsorptionGainHF()*fOneMinusT);
        pEnv.SetHFReference(pSrcEnv->GetHFReference()*fOneMinusT);
        pEnv.SetLFReference(pSrcEnv->GetLFReference()*fOneMinusT);
        pEnv.SetRoomRolloffFactor(pSrcEnv->GetRoomRolloffFactor()*fOneMinusT);
        pEnv.SetDecayHFLimit(pSrcEnv->GetDecayHFLimit());

    }
    else
    {
        pEnv.SetDensity(    pSrcEnv->GetDensity()*fOneMinusT    +    pDstEnv->GetDensity()*afT    );
        pEnv.SetDiffusion(    pSrcEnv->GetDiffusion()*fOneMinusT    +    pDstEnv->GetDiffusion()*afT    );
        pEnv.SetGain(        pSrcEnv->GetGain()*fOneMinusT        +    pDstEnv->GetGain()*afT);
        pEnv.SetGainHF(        pSrcEnv->GetGainHF()*fOneMinusT        +     pDstEnv->GetGainHF()*afT);
        pEnv.SetGainLF(        pSrcEnv->GetGainLF()*fOneMinusT        +     pDstEnv->GetGainLF()*afT);
        pEnv.SetDecayTime(    pSrcEnv->GetDecayTime()*fOneMinusT + pDstEnv->GetDecayTime()*afT);
        pEnv.SetDecayLFRatio(pSrcEnv->GetDecayLFRatio()*fOneMinusT + pDstEnv->GetDecayLFRatio()*afT);
        pEnv.SetReflectionsGain(pSrcEnv->GetReflectionsGain()*fOneMinusT + pDstEnv->GetReflectionsGain()*afT);
        pEnv.SetReflectionsDelay(pSrcEnv->GetReflectionsDelay()*fOneMinusT + pDstEnv->GetReflectionsDelay()*afT);
        pEnv.SetLateReverbGain(pSrcEnv->GetLateReverbGain()*fOneMinusT + pDstEnv->GetLateReverbGain()*afT);
        pEnv.SetLateReverbDelay(pSrcEnv->GetLateReverbDelay()*fOneMinusT + pDstEnv->GetLateReverbDelay()*afT);
        pEnv.SetEchoTime(pSrcEnv->GetEchoTime()*fOneMinusT + pDstEnv->GetEchoTime()*afT);
        pEnv.SetEchoDepth(pSrcEnv->GetEchoDepth()*fOneMinusT + pDstEnv->GetEchoDepth()*afT);
        pEnv.SetModulationTime(pSrcEnv->GetModulationTime()*fOneMinusT + pDstEnv->GetModulationTime()*afT);
        pEnv.SetModulationDepth(pSrcEnv->GetModulationDepth()*fOneMinusT + pDstEnv->GetModulationDepth()*afT);
        pEnv.SetAirAbsorptionGainHF(pSrcEnv->GetAirAbsorptionGainHF()*fOneMinusT + pDstEnv->GetAirAbsorptionGainHF()*afT);
        pEnv.SetHFReference(pSrcEnv->GetHFReference()*fOneMinusT + pDstEnv->GetHFReference()*afT);
        pEnv.SetLFReference(pSrcEnv->GetLFReference()*fOneMinusT + pDstEnv->GetLFReference()*afT);
        pEnv.SetRoomRolloffFactor(pSrcEnv->GetRoomRolloffFactor()*fOneMinusT + pDstEnv->GetRoomRolloffFactor()*afT);
        pEnv.SetDecayHFLimit(pDstEnv->GetDecayHFLimit());
    }

    SetSoundEnvironment(&pEnv);

}

//-----------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////
// PRIVATE METHODS
///////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

void cLowLevelSoundOpenAL::StartSilent()
{
    mbSilent = true;
    mbInitialized = false;
    mbHardwareAcc = false;
    mbEnvAudioEnabled = false;
    mlCurrentSoundDevID = -1;

    mvListenerForward = cVector3f(0, 0, 1);
    mvListenerUp = cVector3f(0, 1, 0);

    SetVolume(1.0f);
}

//-----------------------------------------------------------------------

iSoundDeviceIdentifier *cLowLevelSoundOpenAL::GetFirstValidDefaultDevice()
{
    const tSoundDeviceVec& vValidSndDevices = GetFilteredSoundDevices();

    /////////////////////////////////
    // Return first default device
    for(int i = 0; i < (int)vValidSndDevices.size(); ++i)
    {
        iSoundDeviceIdentifier* pSndDev = vValidSndDevices[i];
        if(pSndDev->IsDefault())
        {
            return pSndDev;
        }
    }
    /////////////////////////////////
    // If no default device found in valid list, return 1st
    if(vValidSndDevices.empty() == false)
    {
        return vValidSndDevices[0];
    }

    return NULL;
}


//-----------------------------------------------------------------------

iSoundDeviceIdentifier *cLowLevelSoundOpenAL::GetFirstDefaultDevice()
{
    iSoundDeviceIdentifier* pSndDev = GetFirstValidDefaultDevice();

    if(pSndDev)
    {
        return pSndDev;
    }

    ///////////////////////////////////////////////////////////////
    // This will be run if there are no filtered sound devices at all
    const tSoundDeviceVec& vSndDevices = GetAvailableSoundDevices();

    /////////////////////////////////
    // Return first default device in all devices
    for(int i = 0; i < (int)vSndDevices.size(); ++i)
    {
        iSoundDeviceIdentifier* pSndDev = vSndDevices[i];
        if(pSndDev->IsDefault())
        {
            return pSndDev;
        }
    }

    ////////////////////////////////
    // Unlikely to reach, but for completeness
    return vSndDevices[0];
}

}
