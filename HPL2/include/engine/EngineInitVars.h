#ifndef HPL_ENGINE_INIT_VARS_H
#define HPL_ENGINE_INIT_VARS_H

#include "system/SystemTypes.h"
#include "math/MathTypes.h"
#include "graphics/GraphicsTypes.h"

namespace hpl
{

//---------------------------------------

class cEngineInitVars
{
public:
    ////////////////////////////////
    // Graphics
    class cGraphicsVars
    {
    public:
        cGraphicsVars() :
            mvScreenSize(800, 600),
            mlScreenBpp(32),
            mbFullscreen(false),
            msWindowCaption(""),
            mvWindowPosition(-1),
            mGpuProgramFormat(eGpuProgramFormat_LastEnum)
        {}

        cVector2l mvScreenSize;
        int mlScreenBpp;
        bool mbFullscreen;
        tString msWindowCaption;
        cVector2l mvWindowPosition;
        eGpuProgramFormat mGpuProgramFormat;
    };
    cGraphicsVars mGraphics;

    ////////////////////////////////
    // Sound
    class cSoundVars
    {
    public:
        cSoundVars() :
            msSoundDeviceName(""),
            mbSoundHardwareAcceleration(false),
            mbNoSound(false),
            mbUseEnvironmentalAudio(false),
            mbUseThreading(true),
            mbUseVoiceManagement(true),
            mbLowLevelLogging(false),
            mlStreamUpdateFreq(10),
            mlMaxChannels(128),
            mlMaxMonoChannelsHint(0),
            mlMaxStereoChannelsHint(0),
            mlStreamBufferSize(32768),
            mlStreamBufferCount(8)
        {}

        tString msSoundDeviceName;            // iSoundDeviceIdentifier::GetName(), empty = default device
        bool mbSoundHardwareAcceleration;    // use the device's hardware acceleration when it has one
        bool mbNoSound;                        // open no sound device, sounds play silently (-nosound)
        bool mbUseEnvironmentalAudio;
        bool mbUseThreading;
        bool mbUseVoiceManagement;
        bool mbLowLevelLogging;
        int mlStreamUpdateFreq;
        int mlMaxChannels;
        int mlMaxMonoChannelsHint;
        int mlMaxStereoChannelsHint;
        int mlStreamBufferSize;
        int mlStreamBufferCount;
    };
    cSoundVars mSound;

};

//---------------------------------------

};

#endif // HPL_ENGINE_INIT_VARS_H
