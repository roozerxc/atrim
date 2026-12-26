#ifndef HPL_RENDERER_DEFERRED_H
#define HPL_RENDERER_DEFERRED_H

#include "graphics/Renderer.h"

namespace hpl
{

//---------------------------------------------

//////////////////////////////////////////////////////////////////////////////
// GENERAL RENDERER INFO - DEFERRRED RENDERER
//
// Important to note is that this renderer does not require depth or stencil buffer
// for the render target, but always use internal stuff for rendering.
//
//
//////////////////////////////////////////////////////////////////////////////

//---------------------------------------------

class iFrameBuffer;
class iDepthStencilBuffer;
class iTexture;
class iLight;
class cSubMeshEntity;
class cParserVarContainer;

//---------------------------------------------

typedef std::pair<float, tString> tDebugLightComplexity;
typedef std::vector<tDebugLightComplexity> tDebugLightComplexityVec;

//---------------------------------------------

enum eDeferredLightList
{
    eDeferredLightList_StencilBack_ScreenQuad,        //First draw back to stencil, then draw light as full screen quad
    eDeferredLightList_StencilFront_RenderBack,        //First draw front to stencil, then draw back facing as light.
    eDeferredLightList_RenderBack,                    //Draw back facing as light.
    eDeferredLightList_Batches,                        //Draw many lights as batch. Spotlights not allowed!

    eDeferredLightList_Box_StencilFront_RenderBack,
    eDeferredLightList_Box_RenderBack,

    eDeferredLightList_LastEnum
};

//---------------------------------------------

enum eDeferredShapeQuality
{
    eDeferredShapeQuality_Low,
    eDeferredShapeQuality_Medium,
    eDeferredShapeQuality_High,
    eDeferredShapeQuality_LastEnum
};

//---------------------------------------------

enum eDeferredGBuffer
{
    eDeferredGBuffer_32Bit,
    eDeferredGBuffer_64Bit,
    eDeferredGBuffer_LastEnum
};

//---------------------------------------------

enum eDeferredShadowFilter
{
    //Random offsets in a disk the size of the light's blur amount (vanilla, soft)
    eDeferredShadowFilter_Jitter,
    //Box of shadow map texels with exact coverage weights (sharper, no noise)
    eDeferredShadowFilter_Grid,

    eDeferredShadowFilter_LastEnum,
};

//---------------------------------------------

enum eDeferredSSAO
{
    eDeferredSSAO_InBoxLight,
    eDeferredSSAO_OnColorBuffer,
    eDeferredSSAO_LastEnum
};

//---------------------------------------------

//How much the G-buffer holds. Fullbright: albedo only, written straight to the
//final buffer, no lights, fog or SSAO (for very weak cards). Hardware depth: color
//only, lights read the depth buffer (a depth texture) instead of a linear depth
//target; needs the lite light shader and has no stencil.
enum eDeferredGBufferMode
{
    eDeferredGBufferMode_Normal,
    eDeferredGBufferMode_Fullbright,
    eDeferredGBufferMode_HardwareDepth,
    eDeferredGBufferMode_LastEnum
};

//---------------------------------------------

enum eDeferredLightShaderMode
{
    eDeferredLightShaderMode_Auto,
    eDeferredLightShaderMode_Full,
    eDeferredLightShaderMode_Lite,
    eDeferredLightShaderMode_LastEnum
};

//---------------------------------------------

enum eGBufferComponents
{
    eGBufferComponents_Full,
    eGBufferComponents_ColorAndDepth,
    eGBufferComponents_Color,
    eGBufferComponents_Depth,
    eGBufferComponents_Normals,
    eGBufferComponents_LinearDepth,
    eGBufferComponents_LastEnum
};

//---------------------------------------------

class cDeferredLight
{
public:
    cDeferredLight() : mbClipInShader(false), mbRenderFront(false), mpShadowTexture(NULL), mbCastShadows(false), mpSecondLight(NULL), mbMergedAway(false) {}

    iLight *mpLight;
    cRect2l mClipRect;
    int mlArea;
    cMatrixf m_mtxViewSpaceRender;
    cMatrixf m_mtxViewSpaceTransform;
    bool mbInsideNearPlane;
    bool mbClipInShader;
    bool mbRenderFront;
    iOcclusionQuery *mpQuery;

    iTexture *mpShadowTexture;
    bool mbCastShadows;
    eShadowMapResolution mShadowResolution;
    int mlShadowCasterNum;

    cDeferredLight *mpSecondLight;
    cMatrixf m_mtxMergedRender;     //Sphere around both lights, only set if there is a second light
    bool mbMergedAway;
};

//---------------------------------------------

class cRendererDeferred : public  iRenderer
{
public:
    cRendererDeferred(cGraphics *apGraphics, cResources* apResources);
    ~cRendererDeferred();

    bool LoadData();
    void DestroyData();

    iTexture *GetPostEffectTexture();

    iTexture *GetGbufferTexture(int alIdx);
    /**
     * Linear depth of the main (non reflection) view, used by post effects after rendering is done.
     */
    iTexture *GetMainLinearDepthTexture()
    {
        //Hardware depth mode holds non-linear depth there, post effects can not use it
        return mbHardwareDepthActive ? NULL : mpGBufferTexture[0][2];
    }

    /**
     * Set by the motion blur post effect. When on, the linear depth is cleared every frame (so empty
     * pixels, like the sky, are far away instead of old data), and the view model (hands, lantern)
     * is written as 1 into the alpha of the accumulation buffer so it is not blurred.
     */
    static void SetMotionBlurActive(bool abX)
    {
        mbMotionBlurActive = abX;
    }
    static bool GetMotionBlurActive()
    {
        return mbMotionBlurActive;
    }
    iFrameBuffer *GetGBufferFrameBuffer(eGBufferComponents aComponents);

    //NULL in hardware depth mode, use GetDepthTexture() then.
    iDepthStencilBuffer *GetDepthStencilBuffer()
    {
        return mpDepthStencil[0];
    }
    //Depth texture of the main view in hardware depth mode, else NULL.
    iTexture *GetDepthTexture()
    {
        return mbHardwareDepthActive ? mpGBufferTexture[0][2] : NULL;
    }
    bool GetStencilAvailable()
    {
        return mbStencilAvailable;
    }

    iFrameBuffer *GetAccumBuffer()
    {
        return mpAccumBuffer;
    }
    iFrameBuffer *GetAccumLightBuffer()
    {
        return mpAccumLightBuffer;
    }

    iTexture *GetRefractionTexture()
    {
        return mpRefractionTexture;
    }
    iTexture *GetReflectionTexture()
    {
        return mpReflectionTexture;
    }

    cDeferredLight *GetDeferredLight(int alID);
    size_t GetDeferredLightNum();
    float GetLightComplexity(cDeferredLight* apLightData);

    /**
     * If light complexity and overdraw can be shown. They need the G-buffer normals (to draw to) and the full
     * light shader. When they can not, the settings below are ignored and the world is drawn as normal.
     */
    bool GetDebugHeatMapAvailable();
    /**
     * Complexity and name of the lights in the last frame, only updated while light complexity is on.
     * The names are copied, since the lights can be gone when this is used.
     */
    const tDebugLightComplexityVec& GetDebugLightComplexity()
    {
        return mvDebugLightComplexity;
    }

    //Static properties. Must be set before renderer data load.
    static void SetLightShaderMode(eDeferredLightShaderMode aMode)
    {
        mLightShaderMode = aMode;
    }
    static eDeferredLightShaderMode GetLightShaderMode()
    {
        return mLightShaderMode;
    }

    static void SetLightFragShader(const tString& asFile)
    {
        msLightFragShader = asFile;
    }
    static void SetLiteLightFragShader(const tString& asFile)
    {
        msLiteLightFragShader = asFile;
    }
    static const tString& GetLightFragShader()
    {
        return msLightFragShader;
    }
    static const tString& GetLiteLightFragShader()
    {
        return msLiteLightFragShader;
    }

    /**
     * The light fragment shader that was actually chosen during LoadData().
     */
    const tString& GetActiveLightFragShader()
    {
        return msActiveLightFragShader;
    }
    /**
     * True if the self-test had to turn off shadow maps for lights.
     */
    bool GetLightShadowsDisabled()
    {
        return mbLightShadowsDisabled;
    }

    static void SetGBufferType(eDeferredGBuffer aType)
    {
        mGBufferType = aType;
    }
    static eDeferredGBuffer GetGBufferType()
    {
        return mGBufferType;
    }

    static void SetGBufferMode(eDeferredGBufferMode aMode)
    {
        mGBufferMode = aMode;
    }
    static eDeferredGBufferMode GetGBufferMode()
    {
        return mGBufferMode;
    }
    //True while the renderer runs in fullbright mode (set when data is loaded).
    static bool GetFullbrightActive()
    {
        return mbFullbrightActive;
    }
    //True while the G-buffer depth is the hardware depth buffer (a depth texture in G-buffer slot 2).
    static bool GetHardwareDepthActive()
    {
        return mbHardwareDepthActive;
    }

    static void SetNumOfGBufferTextures(int alNum)
    {
        mlNumOfGBufferTextures = alNum;
    }
    static int GetNumOfGBufferTextures()
    {
        return mlNumOfGBufferTextures;
    }

    /**
     * Old light colour curve, done cheaply in the light shader: albedo^(1.375, 1.5, 1.19) with
     * (light colour * NdotL * SSAO)^0.625. Matches the earlier pow based light shader closely at a
     * fraction of its cost. The light colour part is done on the CPU (once per light).
     */
    static void SetLiteGBufferAllowed(bool abX)
    {
        mbLiteGBufferAllowed = abX;
    }
    /**
     * Lite light shader with normals, packed in unused channels of the lite G-buffer. Only used
     * if it passes a self-test on this driver.
     */
    static void SetLiteNormalsAllowed(bool abX)
    {
        mbLiteNormalsAllowed = abX;
    }
    static void SetMergeInsideLights(bool abX)
    {
        mbMergeInsideLights = abX;
    }
    static void SetLightColorGrade(bool abX)
    {
        mbLightColorGrade = abX;
    }
    /**
     * Adds less than half an 8 bit step of noise to light and fog output, against banding.
     */
    /**
     * How smooth shadows are filtered (all qualities but low).
     */
    static void SetShadowFilter(eDeferredShadowFilter aFilter)
    {
        mShadowFilter = aFilter;
    }
    static eDeferredShadowFilter GetShadowFilter()
    {
        return mShadowFilter;
    }

    /**
     * Energy conserving Blinn-Phong with Fresnel instead of the vanilla specular.
     */
    static void SetImprovedSpecular(bool abX)
    {
        mbImprovedSpecular = abX;
    }
    static bool GetImprovedSpecular()
    {
        return mbImprovedSpecular;
    }

    /**
     * Hemisphere ambient for box lights without their own ground color: surfaces facing
     * down get kfAmbientShadingGroundMul of the light color.
     */
    static void SetAmbientShading(bool abX)
    {
        mbAmbientShading = abX;
    }
    static bool GetAmbientShading()
    {
        return mbAmbientShading;
    }

    static void SetDithering(bool abX)
    {
        mbDithering = abX;
    }
    static bool GetDithering()
    {
        return mbDithering;
    }
    static bool GetLightColorGrade()
    {
        return mbLightColorGrade;
    }

    //True when the lite light shader is used: it has no normals, or only the ones of the
    //vertices (GetLiteNormalsActive), so the G-buffer does not need to sample normal maps.
    static bool GetLiteLightShaderActive()
    {
        return mbLiteLightShaderActive;
    }
    static bool GetLiteGBufferSparse()
    {
        return mbLiteGBufferSparse;
    }
    static bool GetLiteGBufferActive()
    {
        return mbLiteGBufferActive;
    }
    static bool GetLiteNormalsActive()
    {
        return mbLiteNormalsActive;
    }

    static void SetLightSpecularEnabled(bool abX)
    {
        mbLightSpecularEnabled = abX;
    }
    static bool GetLightSpecularEnabled()
    {
        return mbLightSpecularEnabled;
    }

    static void SetDepthCullLights(bool abX)
    {
        mbDepthCullLights = abX;
    }
    static int GetDepthCullLights()
    {
        return mbDepthCullLights;
    }

    static void SetSSAOLoaded(bool abX)
    {
        mbSSAOLoaded = abX;
    }
    static void SetSSAONumOfSamples(int alX)
    {
        mlSSAONumOfSamples = alX;
    }
    static void SetSSAOBufferSizeDiv(int alX)
    {
        mlSSAOBufferSizeDiv = alX;
    }
    static void SetSSAOScatterLengthMul(float afX)
    {
        mfSSAOScatterLengthMul = afX;
    }
    static void SetSSAOScatterLengthMin(float afX)
    {
        mfSSAOScatterLengthMin = afX;
    }
    static void SetSSAOScatterLengthMax(float afX)
    {
        mfSSAOScatterLengthMax = afX;
    }
    static void SetSSAOType(eDeferredSSAO aType)
    {
        mSSAOType = aType;
    }
    static void SetSSAODepthDiffMul(float afX)
    {
        mfSSAODepthDiffMul = afX;
    }
    static void SetSSAOSkipEdgeLimit(float afX)
    {
        mfSSAOSkipEdgeLimit = afX;
    }

    static bool GetSSAOLoaded()
    {
        return mbSSAOLoaded;
    }
    static int GetSSAONumOfSamples()
    {
        return mlSSAONumOfSamples;
    }
    static int GetSSAOBufferSizeDiv()
    {
        return mlSSAOBufferSizeDiv;
    }
    static float GetSSAOScatterLengthMul()
    {
        return mfSSAOScatterLengthMul;
    }
    static float GetSSAOScatterLengthMin()
    {
        return mfSSAOScatterLengthMin;
    }
    static float GetSSAOScatterLengthMax()
    {
        return mfSSAOScatterLengthMax;
    }
    static eDeferredSSAO GetSSAOType()
    {
        return mSSAOType;
    }
    static float GetSSAODepthDiffMul()
    {
        return mfSSAODepthDiffMul;
    }
    static float GetSSAOSkipEdgeLimit()
    {
        return mfSSAOSkipEdgeLimit;
    }

    static void SetDebugRenderLightComplexity(bool abX)
    {
        mbDebugRenderLightComplexity = abX;
    }
    static bool GetDebugRenderLightComplexity()
    {
        return mbDebugRenderLightComplexity;
    }

    static void SetDebugRenderOverdraw(bool abX)
    {
        mbDebugRenderOverdraw = abX;
    }
    static bool GetDebugRenderOverdraw()
    {
        return mbDebugRenderOverdraw;
    }

    static void SetDebugPrevFrameOcclusion(bool abX)
    {
        mbDebugPrevFrameOcclusion = abX;
    }
    static bool GetDebugPrevFrameOcclusion()
    {
        return mbDebugPrevFrameOcclusion;
    }

    static void SetOcclusionTestLargeLights(bool abX)
    {
        mbOcclusionTestLargeLights = abX;
    }
    static bool GetOcclusionTestLargeLights()
    {
        return mbOcclusionTestLargeLights;
    }

    static void SetDebugRenderFrameBuffers(bool abX)
    {
        mbDebugRenderFrameBuffers = abX;
    }
    static bool GetDebugRenderFrameBuffers()
    {
        return mbDebugRenderFrameBuffers;
    }

    static void SetDebugRenderLightBuffer(bool abX)
    {
        mbDebugRenderLightBuffer = abX;
    }
    static bool GetDebugRenderLightBuffer()
    {
        return mbDebugRenderLightBuffer;
    }

    static void SetModulateFog(bool abX)
    {
        mbModulateFog = abX;
    }
    static bool GetModulateFog()
    {
        return mbModulateFog;
    }

    static void EnableFog(bool abX)
    {
        mbFogEnabled = abX;
    }

private:
    void CopyToFrameBuffer();
    void SetupRenderList();
    void RenderObjects();

    void SetupGBuffer();

    void SetupRenderVariables();

    void RenderZ();
    void RenderZDissolve();
    void RenderDynamicZTemp();
    void RenderGbuffer();
    void RenderSSAO();
    void RenderDeferredSkyBox();

    void SetupLightsAndRenderQueries();
    void InitLightRendering();
    void RenderLights();
    void RenderLights_StencilBack_ScreenQuad();
    void RenderLights_StencilFront_RenderBack();
    void RenderLights_RenderBack();
    void RenderLights_Batches();
    void RenderLights_Box_StencilFront_RenderBack();
    void RenderLights_Box_RenderBack();

    void RenderIllumination();
    void RenderMissingPlaceholders();

    void RenderReflection(iRenderable *apObject);
    void RenderSubMeshEntityReflection(cSubMeshEntity *pReflectionObject);

    void RenderDecals();
    void RenderFullScreenFog();
    void RenderFog();
    void RenderTranslucent();

    void SetAccumulationBuffer();
    void SetAccumulationLightBuffer();
    void SetGBuffer(eGBufferComponents aComponents);
    iTexture *GetBufferTexture(int alIdx);


    void RenderGbufferContent();
    void RenderLightBufferContent();
    void RenderReflectionContent();
    bool ShowLightComplexity()
    {
        return mbDebugRenderLightComplexity && GetDebugHeatMapAvailable();
    }
    void UpdateDebugLightComplexity();
    void RenderLightComplexity();
    void RenderOverdraw();

    ////////////////
    //Draw helpers
    void RenderBoxLight(cDeferredLight* apLightData);

    ////////////////
    //Misc Helpers
    void RenderLightShadowMap(cDeferredLight* apLightData);
    void SetupLightProgramVariables(iGpuProgram *apProgram, cDeferredLight* apLightData);
    iGpuProgram *SetupProgramAndTextures(cDeferredLight* apLightData, tFlag alExtraFlags);
    iVertexBuffer *GetLightShape(iLight *apLight, eDeferredShapeQuality aQuality);

    ////////////////
    //Light shader start-up self-test
    void AddLightProgramDefaultVars(cParserVarContainer &aVars);
    tString SelectLightFragShader();
    bool SetupLiteGBuffer();
    void CreateAccumAndReflectionTextures(const cVector2l& avReflectionSize);
    bool CanUseHardwareDepth();
    bool TestHardwareDepth(tString &asReason);
    bool ShaderFileHasText(const tString& asFile, const tString& asText);
    void AttachGBufferDepth(iFrameBuffer *apBuffer, int alType);
    void UpdateDepthUnproject();
    bool GBufferShaderSupportsLite();
    void SetupLiteNormals();
    bool TestLiteGBufferLayout(iFrameBuffer *apBuffer, bool abSparse, tString &asReason);
    void MergeInsideLights();
    cColor GetLightRenderColor(iLight *apLight);
    bool RunLightShaderSelfTest(const tString& asFragShader, bool abTestNormals, bool abTestShadows,
                                bool *apCompiled, bool *apBaseCombosPassed, bool abLiteNormals = false);

    tString msActiveLightFragShader;
    bool mbLiteLightShader;
    bool mbLiteLightGobo;
    int mlMergedLightVersion;    //Which version of the two light shader to use, -1 = none works
    bool mbLightShadowsDisabled;


    iVertexBuffer *mpShapeSphere[eDeferredShapeQuality_LastEnum];
    iVertexBuffer *mpShapePyramid;

    iVertexBuffer *mpBatchBuffer;
    int mlMaxBatchLights;
    int mlMaxBatchVertices;
    int mlMaxBatchIndices;

    iVertexBuffer *mpFullscreenLightQuad;
    float mfLastFrustumFOV;
    float mfLastFrustumFarPlane;

    float mfFarPlane;
    float mfFarBottom;
    float mfFarTop;
    float mfFarLeft;
    float mfFarRight;

    cMatrixf m_mtxInvView;

    float mfMinLargeLightNormalizedArea;
    int mlMinLargeLightArea;

    float mfMinRenderReflectionNormilzedLength;

    float mfShadowDistanceHigh;
    float mfShadowDistanceMedium;
    float mfShadowDistanceLow;
    float mfShadowDistanceNone;

    bool mbStencilNeedClearing;
    cRect2l mStencilDirtyRect;

    iFrameBuffer *mpGBuffer[2][eGBufferComponents_LastEnum]; //[2] = reflection or not

    iFrameBuffer *mpAccumBuffer;
    iFrameBuffer *mpAccumLightBuffer;
    iFrameBuffer *mpReflectionBuffer;

    iTexture *mpGBufferTexture[2][4];    //[2] = reflection or not
    iTexture *mpAccumBufferTexture;
    iTexture *mpLightBufferTexture;
    iTexture *mpRefractionTexture;
    iTexture *mpReflectionTexture;
    iDepthStencilBuffer *mpDepthStencil[2];    //[2] = reflection or not


    bool mbReflectionTextureCleared;

    /*iTexture *mpShadowTempDiffTexture[eShadowMapResolution_LastEnum];
    iTexture *mpShadowTexture[eShadowMapResolution_LastEnum];
    iFrameBuffer *mpShadowBuffer[eShadowMapResolution_LastEnum];
    cShadowMapLightCache mShadowMapCacheData[eShadowMapResolution_LastEnum];*/
    iTexture *mpShadowJitterTexture;
    int mlShadowJitterSize;
    int mlShadowJitterSamples;
    int mlShadowGridSize;

    iTexture *mpLinearDepthTexture;
    iTexture *mpSSAOTexture;
    iTexture *mpSSAOBlurTexture;
    iTexture *mpSSAOScatterDisk;

    iFrameBuffer *mpLinearDepthBuffer;
    iFrameBuffer *mpSSAOBuffer;
    iFrameBuffer *mpSSAOBlurBuffer;

    iGpuProgram *mpUnpackDepthProgram;
    iGpuProgram *mpSSAOBlurProgram[2];
    iGpuProgram *mpSSAORenderProgram;
    iGpuProgram *mpSSAOApplyProgram;

    iGpuProgram *mpOverdrawProgram;
    iGpuProgram *mpHeatMapProgram;

    std::vector<cDeferredLight *> mvTempDeferredLights;
    std::vector<cDeferredLight *> mvSortedLights[eDeferredLightList_LastEnum];

    iGpuProgram *mpSkyBoxProgram;
    iGpuProgram *mpLightStencilProgram;
    iGpuProgram *mpLightBoxProgram[3];//0=no SSAO, 1=SSAO used, 2=light debug
    iGpuProgram *mpLightBoxClipProgram[2]; //no stencil: 0=normal, 1=ssao
    iGpuProgram *mpLightBoxHemiProgram[2];//hemisphere ambient: 0=no SSAO, 1=SSAO used
    iGpuProgram *mpLightBoxHemiClipProgram[2]; //hemisphere ambient, no stencil: 0=normal, 1=ssao
    bool mbStencilAvailable;

    //Hardware depth mode: linear depth = 1 / dot(vec4(depth, gl_FragCoord.xy, 1), this). Set per frame.
    float mvDepthUnproject[4];

    cProgramComboManager *mpFogProgramManager;

    cMatrixf m_mtxTempLight;

    //Static setting variables
    static eDeferredLightShaderMode mLightShaderMode;
    static tString msLightFragShader;
    static tString msLiteLightFragShader;

    static eDeferredGBuffer mGBufferType;
    static eDeferredGBufferMode mGBufferMode;
    static bool mbFullbrightActive;
    static bool mbHardwareDepthActive;
    static int mlNumOfGBufferTextures;
    static bool mbDepthCullLights;
    static bool mbLightSpecularEnabled;
    static bool mbLightColorGrade;
    static bool mbDithering;
    static bool mbImprovedSpecular;
    static bool mbAmbientShading;
    static eDeferredShadowFilter mShadowFilter;
    static bool mbLiteLightShaderActive;
    static bool mbLiteGBufferActive;
    static bool mbLiteGBufferSparse;
    static bool mbLiteGBufferAllowed;
    static bool mbLiteNormalsActive;
    static bool mbLiteNormalsAllowed;
    static bool mbMergeInsideLights;
    static bool mbMotionBlurActive;

    static bool mbSSAOLoaded;
    static int mlSSAONumOfSamples;
    static float mfSSAOScatterLengthMul;
    static float mfSSAOScatterLengthMin;
    static float mfSSAOScatterLengthMax;
    static float mfSSAODepthDiffMul;
    static float mfSSAOSkipEdgeLimit;
    static eDeferredSSAO mSSAOType;
    static int mlSSAOBufferSizeDiv;

    static bool mbEnableParallax;

    tDebugLightComplexityVec mvDebugLightComplexity;

    static bool mbDebugRenderFrameBuffers;
    static bool mbDebugRenderLightBuffer;

    static bool mbModulateFog;
    static bool mbFogEnabled;

    static bool mbOcclusionTestLargeLights;
    static bool mbDebugPrevFrameOcclusion;
    static bool mbDebugRenderLightComplexity;
    static bool mbDebugRenderOverdraw;

};

//---------------------------------------------

};
#endif // HPL_RENDERER_DEFERRED_H
