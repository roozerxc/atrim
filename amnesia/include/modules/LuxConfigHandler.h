#ifndef LUX_CONFIG_HANDLER_H
#define LUX_CONFIG_HANDLER_H

//----------------------------------------------

#include "LuxBase.h"

//----------------------------------------------

class cLuxConfigHandler
{
public:
    cLuxConfigHandler();
    ~cLuxConfigHandler();

    void LoadMainConfig();
    void SaveMainConfig();

    bool ShowRestartWarning(cGuiSet* apSet, void* apObject, tGuiCallbackFunc apCallback);

    void SetGameNeedsRestart()
    {
        mbGameNeedsRestart = true;
        mbRestartDialogShown = false;
    }

    // Variables
    bool mbLoadDebugMenu;
    bool mbFirstStart;
    tString msScreenShotExt;

    bool mbCreateAndLoadCompressedMaps;
    bool mbForceCacheLoadingAndSkipSaving;

    tString msLangFile;

    cVector2l mvScreenSize;
    bool mbFullscreen;
    bool mbVSync;
    bool mbRenderInterpolation;
    bool mbFrameRateMouseLook;
    int mlFrameRateLimit; //0 = no limit
    int mlTextureQuality;
    int mlTextureFilter;
    float mfTextureAnisotropy;
    int mlShadowQuality;
    int mlShadowRes;

    bool mbSSAOActive;
    int mlSSAOSamples;
    int mlSSAOResolution; //0= medium(div2), 1=high (same as screen resolution)

    int mlParallaxQuality;
    bool mbParallaxEnabled;

    bool mbOcclusionTestLights;

    bool mbWorldReflection;
    bool mbRefraction;
    bool mbShadowsActive;

    bool mbForceShaderModel3And4Off;
    bool mbForceGLSL110;
    tString msGpuSkinning; //"auto", "true" or "false"
    bool mbOcclusionCullingLatency;
    bool mbLiteGBuffer;
    bool mbLiteNormals;
    bool mbMergeInsideLights;
    bool mbForceNoStencil;
    bool mbForceRectAs2D;
    int mlNonPow2Textures;
    bool mbLogGLErrors;
    bool mbForceVertexArrays;
    int mlCompactVertices;
    bool mbDisablePostEffects;
    bool mbRenderTrace;
    bool mbRenderTraceSync;
    bool mbOcclusionCulling;
    bool mbShaderWarming;
    int mlMaxFramesAhead;
    int mlFullscreenMode;
    bool mbBorderlessScreenCapture;
    int mlLightColorGradeMode;
    int mlPhysicsPreSettleSteps;
    int mlFreeOldMapFirst;    //-1 = only with little memory, 0 = never, 1 = always
    bool mbLogMoveObjects;

    bool mbFrameProfiler;
    int mlFrameProfilerFrames;
    float mfFrameProfilerSpikeMs;
    bool mbFrameProfilerSpikesOnly;
    bool mbFrameProfilerCpuUsage;
    bool mbXmlPacks; //Keep the entity, material, particle and sound files of each map in one file (see cXmlPack)
    bool mbBackgroundSaving;

    bool mbFastPhysicsLoad;
    bool mbFastStaticLoad;
    bool mbFastEntityLoad;

    tString msSoundDevice;                // iSoundDeviceIdentifier::GetName(), empty = default device
    bool mbSoundHardwareAcceleration;    // only used by devices that have hardware acceleration (built-in OpenAL)
    int mlMaxSoundChannels;
    int mlSoundStreamBuffers;
    int mlSoundStreamBufferSize;
    int mlSoundAutoStreamKB;
    bool mbSoundPreload;


private:
    bool mbGameNeedsRestart;
    bool mbRestartDialogShown;
};

//----------------------------------------------


#endif // LUX_DEBUG_HANDLER_H
