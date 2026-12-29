#include "LuxConfigHandler.h"

#include "LuxMap.h"
#include "LuxMapHandler.h"
#include "LuxInputHandler.h"
#include "LuxHintHandler.h"
#include "LuxHelpFuncs.h"

// TODO: there is some cleanup to do here

//////////////////////////////////////////////////////////////////////////
// CONSTRUCTORS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

cLuxConfigHandler::cLuxConfigHandler()
{
    mbGameNeedsRestart = false;
    mbRestartDialogShown = false;
}

//-----------------------------------------------------------------------

cLuxConfigHandler::~cLuxConfigHandler()
{
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PUBLIC METHODS
//////////////////////////////////////////////////////////////////////////


//-----------------------------------------------------------------------

void cLuxConfigHandler::LoadMainConfig()
{
    ////////////////////////////////////////////////////////////////////////////////
    // Purpose of this is loading variables that need to be set on engine creation,
    // or set to restart.

    /////////////////////
    // Main
    mbLoadDebugMenu = gpBase->mpMainConfig->GetBool("Main", "LoadDebugMenu", false);
    mbFirstStart = gpBase->CheckFirstStartFlag() == false;
    //mbFirstStart = gpBase->mpMainConfig->GetBool("Main","FirstStart", true);

    msLangFile = gpBase->mpMainConfig->GetString("Main", "StartLanguage", gpBase->msDefaultGameLanguage);

    msScreenShotExt = gpBase->mpMainConfig->GetString("Main", "ScreenShotExt", "jpg");

    mbForceCacheLoadingAndSkipSaving = gpBase->mpMainConfig->GetBool("Main", "ForceCacheLoadingAndSkipSaving", true);
    //mbCreateAndLoadCompressedMaps = gpBase->mpMainConfig->GetBool("Main","CreateAndLoadCompressedMaps", false);

    /////////////////////
    // Engine init variables
    mvScreenSize.x =    gpBase->mpMainConfig->GetInt("Screen", "Width", 800);
    mvScreenSize.y =    gpBase->mpMainConfig->GetInt("Screen", "Height", 600);
    mbFullscreen =        gpBase->mpMainConfig->GetBool("Screen", "FullScreen", false);
    mbVSync =            gpBase->mpMainConfig->GetBool("Screen", "Vsync", false);
    mbRenderInterpolation = gpBase->mpMainConfig->GetBool("Screen", "RenderInterpolation", true);
    mbFrameRateMouseLook = gpBase->mpMainConfig->GetBool("Screen", "FrameRateMouseLook", true);
    mlFrameRateLimit =    gpBase->mpMainConfig->GetInt("Screen", "FrameRateLimit", 0);

    mbFastPhysicsLoad =    gpBase->mpMainConfig->GetBool("MapLoad", "FastPhysicsLoad", false);
    mlPhysicsPreSettleSteps = gpBase->mpMainConfig->GetInt("MapLoad", "PhysicsPreSettleSteps", 20);
    mlFreeOldMapFirst = gpBase->mpMainConfig->GetInt("MapLoad", "FreeOldMapFirst", -1);
    mbLogMoveObjects = gpBase->mpMainConfig->GetBool("Main", "LogMoveObjects", false);
    mbFastStaticLoad =    gpBase->mpMainConfig->GetBool("MapLoad", "FastStaticLoad", false);
    mbFastEntityLoad =    gpBase->mpMainConfig->GetBool("MapLoad", "FastEntityLoad", false);

    /////////////////////
    // Graphics variables

    // General
    mbOcclusionTestLights = gpBase->mpMainConfig->GetBool("GraphicsAdvanced", "OcclusionTestLights", true);

    // Shadows
    mbShadowsActive =    gpBase->mpMainConfig->GetBool("Graphics", "ShadowsActive", true);
    mlShadowQuality =    gpBase->mpMainConfig->GetInt("Graphics", "ShadowQuality", eShadowMapQuality_Medium);
    mlShadowRes =        gpBase->mpMainConfig->GetInt("Graphics", "ShadowResolution", eShadowMapResolution_High);

    // Misc
    mbWorldReflection = gpBase->mpMainConfig->GetBool("Graphics", "WorldReflection", true);
    mbRefraction =        gpBase->mpMainConfig->GetBool("Graphics", "Refraction", true);

    // SSAO
    mbSSAOActive =        gpBase->mpMainConfig->GetBool("Graphics", "SSAOActive", true);
    mlSSAOSamples =        gpBase->mpMainConfig->GetInt("Graphics", "SSAOSamples", 8);
    mlSSAOResolution =    gpBase->mpMainConfig->GetInt("Graphics", "SSAOResolution", 0);

    // Parallax
    mlParallaxQuality = gpBase->mpMainConfig->GetInt("Graphics", "ParallaxQuality", 0);
    mbParallaxEnabled = gpBase->mpMainConfig->GetBool("Graphics", "ParallaxEnabled", true);

    // Texture
    mlTextureQuality =    gpBase->mpMainConfig->GetInt("Graphics", "TextureQuality", 0);
    mlTextureFilter =    gpBase->mpMainConfig->GetInt("Graphics", "TextureFilter", eTextureFilter_Bilinear);
    mfTextureAnisotropy = gpBase->mpMainConfig->GetFloat("Graphics", "TextureAnisotropy", 1.0f);

    mbForceShaderModel3And4Off = gpBase->mpMainConfig->GetBool("GraphicsAdvanced", "ForceShaderModel3And4Off", false);
    mbForceGLSL110 = gpBase->mpMainConfig->GetBool("GraphicsAdvanced", "ForceGLSL110", false);
    msGpuSkinning = cString::ToLowerCase(gpBase->mpMainConfig->GetString("GraphicsAdvanced", "GPUSkinning", "auto"));
    mbOcclusionCullingLatency = gpBase->mpMainConfig->GetBool("GraphicsAdvanced", "OcclusionCullingLatency", false);
    mbLiteGBuffer = gpBase->mpMainConfig->GetBool("GraphicsAdvanced", "LiteGBuffer", true);
    mbLiteNormals = gpBase->mpMainConfig->GetBool("GraphicsAdvanced", "LiteNormals", true);
    mbMergeInsideLights = gpBase->mpMainConfig->GetBool("GraphicsAdvanced", "MergeInsideLights", true);
    mbForceNoStencil = gpBase->mpMainConfig->GetBool("GraphicsAdvanced", "ForceNoStencil", false);
    mbForceRectAs2D = gpBase->mpMainConfig->GetBool("GraphicsAdvanced", "ForceRectAs2D", false);
    //-1 = auto (test the card), 0 = always show UNEVENTEXTURE for them, 1 = always load them
    mlNonPow2Textures = gpBase->mpMainConfig->GetInt("GraphicsAdvanced", "NonPow2Textures", -1);
    if(mlNonPow2Textures < -1 || mlNonPow2Textures > 1)
    {
        Warning("NonPow2Textures=%d is not supported, using -1 (auto).\n", mlNonPow2Textures);
        mlNonPow2Textures = -1;
    }
    mbLogGLErrors = gpBase->mpMainConfig->GetBool("GraphicsAdvanced", "LogGLErrors", false);
    mbForceVertexArrays = gpBase->mpMainConfig->GetBool("GraphicsAdvanced", "ForceVertexArrays", false);
    mlCompactVertices = gpBase->mpMainConfig->GetInt("GraphicsAdvanced", "CompactVertices", 0);
    mbDisablePostEffects = gpBase->mpMainConfig->GetBool("GraphicsAdvanced", "DisablePostEffects", false);
    mbRenderTrace = gpBase->mpMainConfig->GetBool("GraphicsAdvanced", "RenderTrace", false);
    mbRenderTraceSync = gpBase->mpMainConfig->GetBool("GraphicsAdvanced", "RenderTraceSync", false);
    mbOcclusionCulling = gpBase->mpMainConfig->GetBool("GraphicsAdvanced", "OcclusionCulling", true);
    mbShaderWarming = gpBase->mpMainConfig->GetBool("Graphics", "ShaderWarming", false);
    mlMaxFramesAhead = gpBase->mpMainConfig->GetInt("Graphics", "MaxFramesAhead", -1);
    mlFullscreenMode = gpBase->mpMainConfig->GetInt("Screen", "FullscreenMode", 0);
    //Borderless window seen by screen capture (OBS Display Capture). False: it matches the monitor exactly.
    mbBorderlessScreenCapture = gpBase->mpMainConfig->GetBool("Screen", "BorderlessScreenCapture", true);
    //0 = off (vanilla), 1 = LUT post effect (vibrant), 2 = curve in the light shader (natural)
    mlLightColorGradeMode = gpBase->mpMainConfig->GetInt("Graphics", "LightColorGradeMode", 2);
    if(mlLightColorGradeMode < 0 || mlLightColorGradeMode > 2)
    {
        Warning("LightColorGradeMode=%d is not supported, using 0 (off).\n", mlLightColorGradeMode);
        mlLightColorGradeMode = 0;
    }
    //PostEffectLightColorGrade used to switch the LUT of mode 1 on and off. The mode alone decides
    //now (options menu combo box): a LUT that was switched off becomes mode 0.
    if(gpBase->mpMainConfig->GetBool("Graphics", "PostEffectLightColorGrade", true) == false && mlLightColorGradeMode == 1)
    {
        mlLightColorGradeMode = 0;
    }
    gpBase->mpMainConfig->RemoveAttr("Graphics", "PostEffectLightColorGrade");

    mbFrameProfiler = gpBase->mpMainConfig->GetBool("Main", "FrameProfiler", false);
    mlFrameProfilerFrames = gpBase->mpMainConfig->GetInt("Main", "FrameProfilerFrames", 120);
    mfFrameProfilerSpikeMs = gpBase->mpMainConfig->GetFloat("Main", "FrameProfilerSpikeMs", 0);
    mbFrameProfilerSpikesOnly = gpBase->mpMainConfig->GetBool("Main", "FrameProfilerSpikesOnly", false);
    mbFrameProfilerCpuUsage = gpBase->mpMainConfig->GetBool("Main", "FrameProfilerCpuUsage", false);
    mbXmlPacks = gpBase->mpMainConfig->GetBool("Main", "XmlPacks", true);
    mbBackgroundSaving = gpBase->mpMainConfig->GetBool("Main", "BackgroundSaving", true);

    /////////////////////
    // Sound variables
    // Saved by OpenAL name ("Device" used to be an index into the device list, which shifts when a device is plugged in)
    msSoundDevice = gpBase->mpMainConfig->GetString("Sound", "DeviceName", "");
    mbSoundHardwareAcceleration = gpBase->mpMainConfig->GetBool("Sound", "HardwareAcceleration", false);
    mlMaxSoundChannels = gpBase->mpMainConfig->GetInt("Sound", "MaxChannels", 128);
    mlSoundStreamBuffers = gpBase->mpMainConfig->GetInt("Sound", "StreamBuffers", 8);
    mlSoundStreamBufferSize = gpBase->mpMainConfig->GetInt("Sound", "StreamBufferSize", 32768);
    mlSoundAutoStreamKB = gpBase->mpMainConfig->GetInt("Sound", "AutoStreamKB", 256);
    mbSoundPreload = gpBase->mpMainConfig->GetBool("Sound", "PreloadMapSounds", true);
}

//-----------------------------------------------------------------------

void cLuxConfigHandler::SaveMainConfig()
{
    /////////////////////
    // Main
    gpBase->mpMainConfig->SetBool("Main", "LoadDebugMenu", mbLoadDebugMenu);
    if(mbFirstStart)
    {
        gpBase->RaiseFirstStartFlag();
    }
    //gpBase->mpMainConfig->SetBool("Main","FirstStart", false);


    gpBase->mpMainConfig->SetString("Main", "StartLanguage", msLangFile);

    gpBase->mpMainConfig->SetString("Main", "ScreenShotExt", msScreenShotExt);

    gpBase->mpMainConfig->SetBool("Main", "ForceCacheLoadingAndSkipSaving", mbForceCacheLoadingAndSkipSaving);

    /////////////////////
    // Engine init variables
    gpBase->mpMainConfig->SetInt("Screen", "Width", mvScreenSize.x);
    gpBase->mpMainConfig->SetInt("Screen", "Height", mvScreenSize.y);
    gpBase->mpMainConfig->SetBool("Screen", "FullScreen", mbFullscreen);
    gpBase->mpMainConfig->SetBool("Screen", "Vsync", mbVSync);
    gpBase->mpMainConfig->SetBool("Screen", "RenderInterpolation", mbRenderInterpolation);
    gpBase->mpMainConfig->SetBool("Screen", "FrameRateMouseLook", mbFrameRateMouseLook);
    gpBase->mpMainConfig->SetInt("Screen", "FrameRateLimit", mlFrameRateLimit);

    gpBase->mpMainConfig->SetBool("MapLoad", "FastPhysicsLoad", mbFastPhysicsLoad);
    gpBase->mpMainConfig->SetInt("MapLoad", "PhysicsPreSettleSteps", mlPhysicsPreSettleSteps);
    gpBase->mpMainConfig->SetInt("MapLoad", "FreeOldMapFirst", mlFreeOldMapFirst);
    gpBase->mpMainConfig->SetBool("MapLoad", "FastStaticLoad", mbFastStaticLoad);
    gpBase->mpMainConfig->SetBool("MapLoad", "FastEntityLoad", mbFastEntityLoad);

    /////////////////////
    // Graphics variables
    cMaterialManager* pMatMgr = gpBase->mpEngine->GetResources()->GetMaterialManager();
    cRenderSettings* pRenderSettings = gpBase->mpMapHandler->GetViewport()->GetRenderSettings();

    gpBase->mpMainConfig->SetFloat("Graphics", "Gamma", gpBase->mpEngine->GetGraphics()->GetLowLevel()->GetGammaCorrection());
    gpBase->mpMainConfig->SetInt("GraphicsAdvanced", "GBufferType", cRendererDeferred::GetGBufferType());
    gpBase->mpMainConfig->SetInt("GraphicsAdvanced", "NumOfGBufferTextures", cRendererDeferred::GetNumOfGBufferTextures());
    gpBase->mpMainConfig->SetInt("GraphicsAdvanced", "GBufferMode", cRendererDeferred::GetGBufferMode());
    gpBase->mpMainConfig->SetInt("GraphicsAdvanced", "LightShaderMode", cRendererDeferred::GetLightShaderMode());
    gpBase->mpMainConfig->SetString("GraphicsAdvanced", "LightShaderFile", cRendererDeferred::GetLightFragShader());
    gpBase->mpMainConfig->SetString("GraphicsAdvanced", "LiteLightShaderFile", cRendererDeferred::GetLiteLightFragShader());
    gpBase->mpMainConfig->SetBool("GraphicsAdvanced", "LightSpecular", cRendererDeferred::GetLightSpecularEnabled());
    gpBase->mpMainConfig->SetBool("Graphics", "Dithering", cRendererDeferred::GetDithering());
    gpBase->mpMainConfig->SetInt("Graphics", "ShadowFilter", cRendererDeferred::GetShadowFilter());
    gpBase->mpMainConfig->SetInt("Graphics", "SpecularModel", cRendererDeferred::GetImprovedSpecular() ? 1 : 0);
    gpBase->mpMainConfig->SetBool("Graphics", "AmbientShading", cRendererDeferred::GetAmbientShading());
    gpBase->mpMainConfig->SetFloat("GraphicsAdvanced", "SmallObjectCullPixels", iRenderer::GetSmallObjectCullPixels());
    gpBase->mpMainConfig->SetInt("Main", "LogicUpdatesPerSec", cEngine::GetLogicUpdatesPerSec());

    gpBase->mpMainConfig->SetBool("GraphicsAdvanced", "OcclusionTestLights", mbOcclusionTestLights);

    gpBase->mpMainConfig->SetInt("Graphics", "TextureQuality", mlTextureQuality);
    gpBase->mpMainConfig->SetInt("Graphics", "TextureFilter", mlTextureFilter);
    gpBase->mpMainConfig->SetFloat("Graphics", "TextureAnisotropy", mfTextureAnisotropy);

    gpBase->mpMainConfig->SetBool("Graphics", "SSAOActive", mbSSAOActive);
    gpBase->mpMainConfig->SetInt("Graphics", "SSAOResolution", mlSSAOResolution);
    gpBase->mpMainConfig->SetInt("Graphics", "SSAOSamples", mlSSAOSamples);

    gpBase->mpMainConfig->SetBool("Graphics", "WorldReflection", mbWorldReflection);
    gpBase->mpMainConfig->SetBool("Graphics", "Refraction", mbRefraction);

    gpBase->mpMainConfig->SetBool("Graphics", "ShadowsActive", mbShadowsActive);
    gpBase->mpMainConfig->SetInt("Graphics", "ShadowQuality", mlShadowQuality);
    gpBase->mpMainConfig->SetInt("Graphics", "ShadowResolution", mlShadowRes);

    gpBase->mpMainConfig->SetInt("Graphics", "ParallaxQuality", mlParallaxQuality);
    gpBase->mpMainConfig->SetBool("Graphics", "ParallaxEnabled", mbParallaxEnabled);

    gpBase->mpMainConfig->SetBool("GraphicsAdvanced", "ForceShaderModel3And4Off", mbForceShaderModel3And4Off);
    gpBase->mpMainConfig->SetBool("GraphicsAdvanced", "ForceGLSL110", mbForceGLSL110);
    gpBase->mpMainConfig->SetString("GraphicsAdvanced", "GPUSkinning", msGpuSkinning);
    gpBase->mpMainConfig->SetBool("GraphicsAdvanced", "OcclusionCullingLatency", mbOcclusionCullingLatency);
    gpBase->mpMainConfig->SetBool("GraphicsAdvanced", "LiteGBuffer", mbLiteGBuffer);
    gpBase->mpMainConfig->SetBool("GraphicsAdvanced", "LiteNormals", mbLiteNormals);
    gpBase->mpMainConfig->SetBool("GraphicsAdvanced", "MergeInsideLights", mbMergeInsideLights);
    gpBase->mpMainConfig->SetBool("GraphicsAdvanced", "ForceNoStencil", mbForceNoStencil);
    gpBase->mpMainConfig->SetBool("GraphicsAdvanced", "ForceRectAs2D", mbForceRectAs2D);
    gpBase->mpMainConfig->SetInt("GraphicsAdvanced", "NonPow2Textures", mlNonPow2Textures);
    gpBase->mpMainConfig->SetBool("GraphicsAdvanced", "LogGLErrors", mbLogGLErrors);
    gpBase->mpMainConfig->SetBool("GraphicsAdvanced", "ForceVertexArrays", mbForceVertexArrays);
    gpBase->mpMainConfig->SetInt("GraphicsAdvanced", "CompactVertices", mlCompactVertices);
    gpBase->mpMainConfig->SetBool("GraphicsAdvanced", "DisablePostEffects", mbDisablePostEffects);
    gpBase->mpMainConfig->SetBool("GraphicsAdvanced", "RenderTrace", mbRenderTrace);
    gpBase->mpMainConfig->SetBool("GraphicsAdvanced", "RenderTraceSync", mbRenderTraceSync);
    gpBase->mpMainConfig->SetBool("GraphicsAdvanced", "OcclusionCulling", mbOcclusionCulling);
    gpBase->mpMainConfig->SetBool("Graphics", "ShaderWarming", mbShaderWarming);
    gpBase->mpMainConfig->SetInt("Graphics", "MaxFramesAhead", mlMaxFramesAhead);
    gpBase->mpMainConfig->SetInt("Screen", "FullscreenMode", mlFullscreenMode);
    gpBase->mpMainConfig->SetBool("Screen", "BorderlessScreenCapture", mbBorderlessScreenCapture);
    gpBase->mpMainConfig->SetInt("Graphics", "LightColorGradeMode", mlLightColorGradeMode);

    gpBase->mpMainConfig->SetBool("Main", "FrameProfiler", mbFrameProfiler);
    gpBase->mpMainConfig->SetInt("Main", "FrameProfilerFrames", mlFrameProfilerFrames);
    gpBase->mpMainConfig->SetFloat("Main", "FrameProfilerSpikeMs", mfFrameProfilerSpikeMs);
    gpBase->mpMainConfig->SetBool("Main", "FrameProfilerSpikesOnly", mbFrameProfilerSpikesOnly);
    gpBase->mpMainConfig->SetBool("Main", "FrameProfilerCpuUsage", mbFrameProfilerCpuUsage);
    gpBase->mpMainConfig->SetBool("Main", "XmlPacks", mbXmlPacks);
    gpBase->mpMainConfig->SetBool("Main", "BackgroundSaving", mbBackgroundSaving);

    /////////////////////
    // Sound variables
    cSound *pSound = gpBase->mpEngine->GetSound();
    gpBase->mpMainConfig->SetString("Sound", "DeviceName", msSoundDevice);
    gpBase->mpMainConfig->SetBool("Sound", "HardwareAcceleration", mbSoundHardwareAcceleration);
    gpBase->mpMainConfig->SetFloat("Sound", "Volume", pSound->GetLowLevel()->GetVolume());
    gpBase->mpMainConfig->SetFloat("Sound", "SoundVolume", pSound->GetSoundHandler()->GetUserVolume());
    gpBase->mpMainConfig->SetFloat("Sound", "MusicVolume", pSound->GetMusicHandler()->GetUserVolume());
    gpBase->mpMainConfig->SetInt("Sound", "MaxChannels", mlMaxSoundChannels);
    gpBase->mpMainConfig->SetInt("Sound", "StreamBuffers", mlSoundStreamBuffers);
    gpBase->mpMainConfig->SetInt("Sound", "StreamBufferSize", mlSoundStreamBufferSize);
    gpBase->mpMainConfig->SetInt("Sound", "AutoStreamKB", mlSoundAutoStreamKB);
    gpBase->mpMainConfig->SetBool("Sound", "PreloadMapSounds", mbSoundPreload);
}

//-----------------------------------------------------------------------

bool cLuxConfigHandler::ShowRestartWarning(cGuiSet* apSet, void* apObject, tGuiCallbackFunc apCallback)
{
    ///////////////////////////////////////////////////////////////////////////////////
    // This will show a popup if really needed, once per "restarting" setting changed.
    // Also, will return true if the popup was actually shown.
    if(mbGameNeedsRestart && mbRestartDialogShown == false)
    {
        mbRestartDialogShown = true;
        cGuiPopUpMessageBox* pPopUp = apSet->CreatePopUpMessageBox(kTranslate("OptionsMenu", "ReqRestartLabel"),
                                      kTranslate("OptionsMenu", "ReqRestartMessage"),
                                      kTranslate("MainMenu", "OK"), _W(""),
                                      apObject, apCallback);
#if USE_GAMEPAD
        pPopUp->GetGuiSet()->SetDrawFocus(gpBase->mpInputHandler->IsGamepadPresent());
#endif
        return true;
    }

    return false;
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PRIVATE METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

//-----------------------------------------------------------------------
