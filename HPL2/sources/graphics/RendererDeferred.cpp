#include "graphics/RendererDeferred.h"

#include "math/Math.h"

#include "system/LowLevelSystem.h"
#include "system/String.h"
#include "system/PreprocessParser.h"

#include "graphics/Graphics.h"
#include "graphics/Texture.h"
#include "graphics/LowLevelGraphics.h"
#include "graphics/VertexBuffer.h"
#include "graphics/Renderable.h"
#include "graphics/RenderList.h"
#include "graphics/Material.h"
#include "graphics/MaterialType.h"
#include "graphics/FrameBuffer.h"
#include "graphics/Mesh.h"
#include "graphics/SubMesh.h"
#include "graphics/ProgramComboManager.h"
#include "graphics/OcclusionQuery.h"
#include "graphics/TextureCreator.h"
#include "graphics/Bitmap.h"

#include "resources/Resources.h"
#include "resources/TextureManager.h"
#include "resources/GpuShaderManager.h"
#include "resources/MeshManager.h"
#include "resources/FileSearcher.h"
#include "system/Platform.h"
#include "graphics/GPUShader.h"
#include "graphics/GPUProgram.h"

#include "scene/Camera.h"
#include "scene/World.h"
#include "scene/RenderableContainer.h"
#include "scene/Light.h"
#include "scene/LightSpot.h"
#include "scene/LightBox.h"
#include "scene/FogArea.h"
#include "scene/MeshEntity.h"

#include <algorithm>
#include <math.h>
#include <string.h>

namespace hpl
{

//////////////////////////////////////////////////////////////////////////
// STATIC VARIABLES
//////////////////////////////////////////////////////////////////////////

eDeferredLightShaderMode cRendererDeferred::mLightShaderMode = eDeferredLightShaderMode_Auto;
tString cRendererDeferred::msLightFragShader = "deferred_light_frag.glsl";
tString cRendererDeferred::msLiteLightFragShader = "deferred_light_frag_lite.glsl";

eDeferredGBuffer cRendererDeferred::mGBufferType = eDeferredGBuffer_32Bit;
eDeferredGBufferMode cRendererDeferred::mGBufferMode = eDeferredGBufferMode_Normal;
bool cRendererDeferred::mbFullbrightActive = false;
bool cRendererDeferred::mbHardwareDepthActive = false;
int cRendererDeferred::mlNumOfGBufferTextures = 4;
bool cRendererDeferred::mbDepthCullLights = true;
bool cRendererDeferred::mbLightSpecularEnabled = true;
bool cRendererDeferred::mbLightColorGrade = false;
bool cRendererDeferred::mbDithering = true;
bool cRendererDeferred::mbImprovedSpecular = false;
bool cRendererDeferred::mbAmbientShading = false;
eDeferredShadowFilter cRendererDeferred::mShadowFilter = eDeferredShadowFilter_Jitter;
bool cRendererDeferred::mbLiteLightShaderActive = false;
bool cRendererDeferred::mbLiteGBufferActive = false;
bool cRendererDeferred::mbLiteGBufferSparse = false;
bool cRendererDeferred::mbLiteGBufferAllowed = true;
bool cRendererDeferred::mbLiteNormalsActive = false;
bool cRendererDeferred::mbLiteNormalsAllowed = true;
bool cRendererDeferred::mbMotionBlurActive = false;
bool cRendererDeferred::mbMergeInsideLights = true;

bool cRendererDeferred::mbSSAOLoaded = false;
int cRendererDeferred::mlSSAONumOfSamples = 8;
int cRendererDeferred::mlSSAOBufferSizeDiv = 2;
float cRendererDeferred::mfSSAOScatterLengthMul = 0.2f;
float cRendererDeferred::mfSSAOScatterLengthMin = 0.015f;
float cRendererDeferred::mfSSAOScatterLengthMax = 0.13f;
float cRendererDeferred::mfSSAODepthDiffMul = 1.0f;
float cRendererDeferred::mfSSAOSkipEdgeLimit = 1.0f;
eDeferredSSAO cRendererDeferred::mSSAOType = eDeferredSSAO_OnColorBuffer;
bool cRendererDeferred::mbDebugPrevFrameOcclusion = false;
bool cRendererDeferred::mbDebugRenderLightComplexity = false;
bool cRendererDeferred::mbDebugRenderOverdraw = false;

//debug
bool cRendererDeferred::mbOcclusionTestLargeLights = true;
bool cRendererDeferred::mbDebugRenderFrameBuffers = false;


//////////////////////////////////////////////////////////////////////////
// DEBUG DEFINES
//////////////////////////////////////////////////////////////////////////

//#define kDebug_RenderLightData

//////////////////////////////////////////////////////////////////////////
// LIGHT PROGRAM COMBOS
//////////////////////////////////////////////////////////////////////////

enum eDefferredProgramMode
{
    eDefferredProgramMode_Lights,
    eDefferredProgramMode_Misc,
    eDefferredProgramMode_LastEnum
};

#define eFeature_Light_LightShapes        eFlagBit_0
#define eFeature_Light_Batching            eFlagBit_1
#define eFeature_Light_Specular            eFlagBit_2
#define eFeature_Light_SpotLight        eFlagBit_3
#define eFeature_Light_Gobo                eFlagBit_4
#define eFeature_Light_DivideInFrag        eFlagBit_5
#define eFeature_Light_ShadowMap        eFlagBit_6
#define eFeature_Light_DebugComplexity	eFlagBit_7
#define eFeature_Light_SecondLight		eFlagBit_8
#define eFeature_Light_SecondLightUnit5		eFlagBit_9
#define eFeature_Light_SecondLightDepthFirst	eFlagBit_10
#define eFeature_Light_SecondLightSharedFalloff	eFlagBit_11

#define kLightFeatureNum 12

cProgramComboFeature gvLightFeatureVec[] =
{
    cProgramComboFeature("UseDeferredLightShapes", kPC_VertexBit),
    cProgramComboFeature("UseBatching", kPC_FragmentBit | kPC_VertexBit),
    cProgramComboFeature("UseSpecular", kPC_FragmentBit),
    cProgramComboFeature("LightType_Spot", kPC_FragmentBit | kPC_VertexBit),
    cProgramComboFeature("UseGobo", kPC_FragmentBit),
    cProgramComboFeature("DivideInFrag", kPC_FragmentBit | kPC_VertexBit),
    cProgramComboFeature("UseShadowMap", kPC_FragmentBit, eFeature_Light_SpotLight),
    cProgramComboFeature("DebugComplexity", kPC_FragmentBit),
    cProgramComboFeature("UseSecondLight", kPC_FragmentBit),
    cProgramComboFeature("SecondLightUnit5", kPC_FragmentBit, eFeature_Light_SecondLight),
    cProgramComboFeature("SecondLightDepthFirst", kPC_FragmentBit, eFeature_Light_SecondLight),
    cProgramComboFeature("SecondLightSharedFalloff", kPC_FragmentBit, eFeature_Light_SecondLight),
};

//Versions of the shader that does two lights in one pass. They all give the same result, but some
//drivers compile some of them wrong, so the self-test picks the first one that works.
//Shared falloff is last, it can only merge lights with the same falloff map.
#define kMergedLightVersionNum 4

static const tFlag gvMergedLightVersionFlags[kMergedLightVersionNum] =
{
    eFeature_Light_SecondLight,
    eFeature_Light_SecondLight | eFeature_Light_SecondLightUnit5,
    eFeature_Light_SecondLight | eFeature_Light_SecondLightDepthFirst,
    eFeature_Light_SecondLight | eFeature_Light_SecondLightSharedFalloff,
};

static const char *gvMergedLightVersionNames[kMergedLightVersionNum] =
{
    "normal",
    "unit 5",
    "depth first",
    "shared falloff",
};

//////////////////////////////////////////////////////////////////////////
// FOG PROGRAM COMBOS
//////////////////////////////////////////////////////////////////////////

#define eFeature_FogArea_OutsideBox        eFlagBit_0
#define eFeature_FogArea_Backside        eFlagBit_1
#define eFeature_FogArea_ExpFog            eFlagBit_2

#define kFogAreaFeatureNum 3

cProgramComboFeature gvFogAreaFeatureVec[] =
{
    cProgramComboFeature("OutsideBox", kPC_FragmentBit | kPC_VertexBit),
    cProgramComboFeature("UseBackside", kPC_FragmentBit | kPC_VertexBit),
    cProgramComboFeature("UseExpFog", kPC_FragmentBit),
};

//////////////////////////////////////////////////////////////////////////
// PROGRAM VARAIBLES
//////////////////////////////////////////////////////////////////////////

#define kVar_avLightPos                            0
#define kVar_avLightColor                        1
#define kVar_afInvLightRadius                    2
#define kVar_afNegFarPlane                        3
#define kVar_afOneMinusCosHalfSpotFOV            4
#define kVar_avLightForward                        5
#define kVar_a_mtxSpotViewProj                    6
#define kVar_a_mtxInvViewRotation                7
#define kVar_avShadowMapOffsetMul                8
#define kVar_afNegInvFarPlane                    9
#define kVar_afFarPlane                            10
#define kVar_afScatterLengthMul                    11
#define kVar_avScreenSize                        12
#define kVar_avScatterLengthLimits                13
#define kVar_avFogStartAndLength                14
#define kVar_avFogColor                            15
#define kVar_avRayCastStart                        16
#define kVar_a_mtxBoxInvViewModelRotation        17
#define kVar_avNegPlaneDistNeg                    18
#define kVar_avNegPlaneDistPos                    19
#define kVar_afFalloffExp                        20
#define kVar_afDepthDiffMul                        21
#define kVar_afSkipEdgeLimit                    22
#define kVar_afFalloff							23
#define kVar_afComplexity						24
#define kVar_a_mtxInvBoxViewSpace                25
#define kVar_avLightPos2                        26
#define kVar_avLightColor2                      27
#define kVar_afInvLightRadius2                  28
#define kVar_avDepthUnproject                   29
#define kVar_avFarPlaneRect                     30
#define kVar_avNormalCoordMul                   31
#define kVar_afSizeDiv                          32
#define kVar_avShadowMapSize                    33
#define kVar_avGroundColor                      34
#define kVar_avViewSpaceUp                      35
#define kVar_avFogExpParams                     36
#define kVar_avViewRayRect                      37
#define kVar_avInvScreenSize                    38


//////////////////////////////////////////////////////////////////////////
// CONSTRUCTORS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

cRendererDeferred::cRendererDeferred(cGraphics *apGraphics, cResources* apResources)
    : iRenderer("Deferred", apGraphics, apResources, eDefferredProgramMode_LastEnum)
{
    ////////////////////////////////////
    // Set up render specific things
    mbSetFrameBufferAtBeginRendering = false;        //Not using the input frame buffer for any rendering. Only doing copy at the end!
    mbClearFrameBufferAtBeginRendering = false;
    mbSetupOcclusionPlaneForFog = true;

    ////////////////////////////////////
    // Set up variables
    mfLastFrustumFOV = -1;
    mfLastFrustumFarPlane = -1;

    mfMinLargeLightNormalizedArea = 0.2f * 0.2f;
    mfMinRenderReflectionNormilzedLength = 0.15f;

    mfShadowDistanceHigh = 5.0f;
    mfShadowDistanceMedium = 10.0f;
    mfShadowDistanceLow = 20.0f;
    mfShadowDistanceNone = 40.0f;

    mlMaxBatchLights = 100;

    mbReflectionTextureCleared = false;

    mbStencilAvailable = true;

    for(int type = 0; type < 2; ++type)
    {
        for(int i = 0; i < 4; ++i)
        {
            mpGBufferTexture[type][i] = NULL;
        }
        for(int i = 0; i < eGBufferComponents_LastEnum; ++i)
        {
            mpGBuffer[type][i] = NULL;
        }
    }

    mpLightBoxClipProgram[0] = NULL;
    mpLightBoxClipProgram[1] = NULL;
    for(int i = 0; i < 2; ++i)
    {
        mpLightBoxHemiProgram[i] = NULL;
        mpLightBoxHemiClipProgram[i] = NULL;
    }

    mpDepthStencil[0] = NULL;
    mpDepthStencil[1] = NULL;
    for(int i = 0; i < 4; ++i)
    {
        mvDepthUnproject[i] = 0;
    }

    msActiveLightFragShader = msLightFragShader;
    mbLiteLightShader = false;
    mbLiteLightGobo = false;
    mlMergedLightVersion = 0;
    mbLightShadowsDisabled = false;
}

//-----------------------------------------------------------------------

cRendererDeferred::~cRendererDeferred()
{
    STLDeleteAll(mvTempDeferredLights);
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PUBLIC METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

bool cRendererDeferred::LoadData()
{
    cVector2l vRelfectionSize = cVector2l(mvScreenSize.x / mlReflectionSizeDiv, mvScreenSize.y / mlReflectionSizeDiv);

    Log("Setting up G-Buffer: type: %d texturenum: %d mode: %d\n", mGBufferType, mlNumOfGBufferTextures, mGBufferMode);

    //Fullbright: the G-buffer is only the albedo, drawn straight into the accumulation (and
    //reflection) texture. No lights, so nothing needs normals or depth, and SSAO and fog are off.
    mbFullbrightActive = mGBufferMode == eDeferredGBufferMode_Fullbright;
    if(mbFullbrightActive)
    {
        Log(" G-Buffer mode: fullbright (albedo only, no lights, fog or SSAO)\n");
        mbSSAOLoaded = false;
    }

    //Hardware depth: only the color target, lights read the depth buffer. Tested first, falls back to normal.
    mbHardwareDepthActive = false;
    if(mGBufferMode == eDeferredGBufferMode_HardwareDepth)
    {
        mbHardwareDepthActive = CanUseHardwareDepth();
        if(mbHardwareDepthActive)
        {
            Log(" G-Buffer mode: hardware depth (color target only, no stencil, SSAO and motion blur off)\n");
            mbSSAOLoaded = false;
        }
    }
    bool bColorTargetOnly = mbFullbrightActive || mbHardwareDepthActive;
    int lNumOfGBufferTargets = bColorTargetOnly ? 1 : mlNumOfGBufferTextures;

    ////////////////////////////////////
    //Create G-Buffer textures
    for(int i = 0; i < lNumOfGBufferTargets && mbFullbrightActive == false; ++i)
    {
        ePixelFormat pixelFormat = mGBufferType == eDeferredGBuffer_32Bit ? ePixelFormat_RGBA : ePixelFormat_RGBA16;
        //ePixelFormat pixelFormat = ePixelFormat_RGBA16;

        tString sName = "GBufferTexture" + cString::ToString(i);
        mpGBufferTexture[0][i] = CreateRenderTexture(sName, mvScreenSize, pixelFormat, eTextureFilter_Nearest);
        mpGBufferTexture[1][i] = CreateRenderTexture(sName + "_Reflection", vRelfectionSize, pixelFormat, eTextureFilter_Nearest);
    }

    ////////////////////////////////////
    //Create Depth and stencil
    if(mbHardwareDepthActive)
    {
        //Depth textures in the depth slot of the G-buffer, so everything that binds GetBufferTexture(2) gets it.
        mpDepthStencil[0] = NULL;
        mpDepthStencil[1] = NULL;
        mpGBufferTexture[0][2] = CreateRenderTexture("GBufferDepth", mvScreenSize, ePixelFormat_Depth24, eTextureFilter_Nearest);
        mpGBufferTexture[1][2] = CreateRenderTexture("GBufferDepth_Reflection", vRelfectionSize, ePixelFormat_Depth24, eTextureFilter_Nearest);
        mbStencilAvailable = false;
    }
    else
    {
        mpDepthStencil[0] = mpGraphics->CreateDepthStencilBuffer(mvScreenSize, 24, 8, false);
        mpDepthStencil[1] = mpGraphics->CreateDepthStencilBuffer(vRelfectionSize, 24, 8, false);

        mbStencilAvailable = mpDepthStencil[0]->GetStencilBits() > 0 && mpDepthStencil[1]->GetStencilBits() > 0;
    }
    if(mbStencilAvailable == false)
    {
        Log(" No stencil in frame buffers, light volumes are rendered without stencil\n");
    }

    if(mbFullbrightActive)
    {
        CreateAccumAndReflectionTextures(vRelfectionSize);
        mpGBufferTexture[0][0] = mpAccumBufferTexture;
        mpGBufferTexture[1][0] = mpReflectionTexture;
    }

    ////////////////////////////////////
    //Create Frame buffers
    for(int type = 0; type < 2; ++type)
    {
        mpGBuffer[type][eGBufferComponents_Full] = mpGraphics->CreateFrameBuffer("Deferred_GBuffer_Main");
        for(int i = 0; i < lNumOfGBufferTargets; ++i)
        {
            mpGBuffer[type][eGBufferComponents_Full]->SetTexture2D(i, mpGBufferTexture[type][i]);
        }
        AttachGBufferDepth(mpGBuffer[type][eGBufferComponents_Full], type);
        if(mpGBuffer[type][eGBufferComponents_Full]->CompileAndValidate() == false)
        {
            Error("Could not create frame buffer for Deferred renderer type: %d!\n", type);
            return false;
        }

        /////////////////////////
        //Frame buffer with only color
        mpGBuffer[type][eGBufferComponents_Color] = mpGraphics->CreateFrameBuffer("Deferred_GBuffer_ColorDepth");
        mpGBuffer[type][eGBufferComponents_Color]->SetTexture2D(0, mpGBufferTexture[type][0]);
        if(mpGBuffer[type][eGBufferComponents_Color]->CompileAndValidate() == false)
        {
            Error("Could not create frame buffer with only color Deferred renderer type: %d!\n", type);
            return false;
        }

        /////////////////////////
        //Frame buffer with only depth
        mpGBuffer[type][eGBufferComponents_Depth] = mpGraphics->CreateFrameBuffer("Deferred_GBuffer_Depth");
        AttachGBufferDepth(mpGBuffer[type][eGBufferComponents_Depth], type);
        if(mpGBuffer[type][eGBufferComponents_Depth]->CompileAndValidate() == false)
        {
            //Not fatal, this buffer is never rendered to and some old drivers need a color attachment.
            Warning("Could not create frame buffer with only depth for Deferred renderer type: %d!\n", type);
        }

        /////////////////////////
        //Frame buffer with only depth and color
        mpGBuffer[type][eGBufferComponents_ColorAndDepth] = mpGraphics->CreateFrameBuffer("Deferred_GBuffer_ColorDepth");
        mpGBuffer[type][eGBufferComponents_ColorAndDepth]->SetTexture2D(0, mpGBufferTexture[type][0]);
        AttachGBufferDepth(mpGBuffer[type][eGBufferComponents_ColorAndDepth], type);
        if(mpGBuffer[type][eGBufferComponents_ColorAndDepth]->CompileAndValidate() == false)
        {
            Error("Could not create frame buffer with only color and depth for Deferred renderer type: %d!\n", type);
            return false;
        }

        //Fullbright and hardware depth have no normals or linear depth targets
        if(bColorTargetOnly)
        {
            mpGBuffer[type][eGBufferComponents_Normals] = NULL;
            mpGBuffer[type][eGBufferComponents_LinearDepth] = NULL;
            continue;
        }

        /////////////////////////
        //Frame buffer with only normals
        mpGBuffer[type][eGBufferComponents_Normals] = mpGraphics->CreateFrameBuffer("Deferred_GBuffer_Normals");
        mpGBuffer[type][eGBufferComponents_Normals]->SetTexture2D(0, mpGBufferTexture[type][1]);
        if(mpGBuffer[type][eGBufferComponents_Normals]->CompileAndValidate() == false)
        {
            Error("Could not create frame buffer with only normals for Deferred renderer type: %d!\n", type);
            return false;
        }

        /////////////////////////
        //Frame buffer with only linear depth
        mpGBuffer[type][eGBufferComponents_LinearDepth] = mpGraphics->CreateFrameBuffer("Deferred_GBuffer_LinearDepth");
        mpGBuffer[type][eGBufferComponents_LinearDepth]->SetTexture2D(0, mpGBufferTexture[type][2]);
        if(mpGBuffer[type][eGBufferComponents_LinearDepth]->CompileAndValidate() == false)
        {
            Error("Could not create frame buffer with only linear depth for Deferred renderer type: %d!\n", type);
            return false;
        }
    }

    ////////////////////////////////////
    //Create Accumulation and Reflection textures (fullbright made them above)
    if(mbFullbrightActive == false)
    {
        CreateAccumAndReflectionTextures(vRelfectionSize);
    }

    ////////////////////////////////////
    //Create Accumulation buffer
    mpAccumBuffer = mpGraphics->CreateFrameBuffer("Deferred_Accumulation");
    mpAccumBuffer->SetTexture2D(0, mpAccumBufferTexture);
    AttachGBufferDepth(mpAccumBuffer, 0);

    mpAccumBuffer->CompileAndValidate();

    ////////////////////////////////////
    //Create Refraction texture
    mpRefractionTexture = mpGraphics->GetTempFrameBuffer(mvScreenSize, ePixelFormat_RGBA, 0)->GetColorBuffer(0)->ToTexture();
    mpRefractionTexture->SetWrapSTR(eTextureWrap_ClampToEdge);

    ////////////////////////////////////
    //Create Reflection buffer
    mpReflectionBuffer = mpGraphics->CreateFrameBuffer("Deferred_Reflection");
    mpReflectionBuffer->SetTexture2D(0, mpReflectionTexture);
    AttachGBufferDepth(mpReflectionBuffer, 1);
    mpReflectionBuffer->CompileAndValidate();


    ////////////////////////////////////
    //Create Shadow Textures
    cVector3l vShadowSize[] =
    {
        cVector3l(64, 64, 1),    // 0
        cVector3l(128, 128, 1),  // 1
        cVector3l(256, 256, 1),  // 2
        cVector3l(512, 512, 1),  // 3
        cVector3l(1024, 1024, 1), // 4
        cVector3l(2048, 2048, 1), // 5
        cVector3l(4096, 4096, 1) // 6
    };

    int lStartSizeHigh = 4;
    int lStartSizeMedium = 3;
    int lStartSizeLow = 2;
    int lStartSizeUltra = 5;

    if(mShadowMapResolution == eShadowMapResolution_Ultra)
    {
        lStartSizeUltra = 6;
        lStartSizeHigh = 5;
        lStartSizeMedium = 4;
        lStartSizeLow = 3;
    }
    else if(mShadowMapResolution == eShadowMapResolution_High)
    {
        lStartSizeUltra = 5;
        lStartSizeHigh = 4;
        lStartSizeMedium = 3;
        lStartSizeLow = 2;
    }
    else if(mShadowMapResolution == eShadowMapResolution_Medium)
    {
        lStartSizeUltra = 4;
        lStartSizeHigh = 3;
        lStartSizeMedium = 2;
        lStartSizeLow = 1;
    }

    // ONLY if user has enabled ultra shadows...
    if(mShadowMapResolution == eShadowMapResolution_Ultra)
    {
        for(int i = 0; i < 1; ++i)
        {
            CreateAndAddShadowMap(eShadowMapResolution_Ultra, vShadowSize[lStartSizeUltra], ePixelFormat_Depth24);
        }
    }

    // Standard 1-4-6. Haha, version 1.4.6 ;)
    for(int i = 0; i < 1; ++i)
    {
        CreateAndAddShadowMap(eShadowMapResolution_High, vShadowSize[lStartSizeHigh], ePixelFormat_Depth16);
    }
    for(int i = 0; i < 4; ++i)
    {
        CreateAndAddShadowMap(eShadowMapResolution_Medium, vShadowSize[lStartSizeMedium], ePixelFormat_Depth16);
    }
    for(int i = 0; i < 6; ++i)
    {
        CreateAndAddShadowMap(eShadowMapResolution_Low, vShadowSize[lStartSizeLow], ePixelFormat_Depth16);
    }


    // Select samples depending quality and shader model (if dynamic branching is supported)
    if(mpLowLevelGraphics->GetCaps(eGraphicCaps_ShaderModel_4))
    {
        //Ultra
        if(mShadowMapQuality == eShadowMapQuality_Ultra)
        {
            mlShadowJitterSize = 64;
            mlShadowJitterSamples = 64;
        }
        //High
        else if(mShadowMapQuality == eShadowMapQuality_High)
        {
            mlShadowJitterSize = 32;
            mlShadowJitterSamples = 32;
        }
        //Medium
        else if(mShadowMapQuality == eShadowMapQuality_Medium)
        {
            mlShadowJitterSize = 32;
            mlShadowJitterSamples = 16;
        }
        //Low
        else
        {
            mlShadowJitterSize = 0;
            mlShadowJitterSamples = 0;
        }
    }
    //No dynamic branching
    else
    {
        //Ultra
        if(mShadowMapQuality == eShadowMapQuality_Ultra)
        {
            mlShadowJitterSize = 64;
            mlShadowJitterSamples = 32;
        }
        //High
        else if(mShadowMapQuality == eShadowMapQuality_High)
        {
            mlShadowJitterSize = 32;
            mlShadowJitterSamples = 16;
        }
        //Medium
        else if(mShadowMapQuality == eShadowMapQuality_Medium)
        {
            mlShadowJitterSize = 32;
            mlShadowJitterSamples = 4;
        }
        //Low
        else
        {
            mlShadowJitterSize = 0;
            mlShadowJitterSamples = 0;
        }
    }

    //Grid filter box size in texels. Without dynamic branching (SM2 cards) the shader has
    //an instruction limit, so the box stays small: 1 is plain bilinear filtering (4 compares).
    bool bDynamicBranching = mpLowLevelGraphics->GetCaps(eGraphicCaps_ShaderModel_4) != 0;
    if(mShadowMapQuality == eShadowMapQuality_Ultra)
    {
        mlShadowGridSize = bDynamicBranching ? 4 : 2;
    }
    else if(mShadowMapQuality == eShadowMapQuality_High)
    {
        mlShadowGridSize = bDynamicBranching ? 3 : 2;
    }
    else
    {
        mlShadowGridSize = bDynamicBranching ? 2 : 1;
    }

    if(mShadowMapQuality != eShadowMapQuality_Low && mShadowFilter == eDeferredShadowFilter_Grid)
    {
        //The grid filter needs no offset texture
        mpShadowJitterTexture = NULL;
        Log(" Shadow filter: grid, %dx%d texels\n", mlShadowGridSize, mlShadowGridSize);
    }
    else if(mShadowMapQuality != eShadowMapQuality_Low)
    {
        mpShadowJitterTexture = mpGraphics->CreateTexture("ShadowOffset", eTextureType_2D, eTextureUsage_Normal);
        mpGraphics->GetTextureCreator()->GenerateScatterDiskMap2D(mpShadowJitterTexture, mlShadowJitterSize, mlShadowJitterSamples, true);
    }
    else
    {
        mpShadowJitterTexture = NULL;
    }

    ////////////////////////////////////
    //Create Sky box program
    {
        cParserVarContainer vars;
        vars.Add("UseUv");
        iGpuShader *pVtxShader = mpShaderManager->CreateShader("deferred_base_vtx.glsl", eGpuShaderType_Vertex, &vars);
        iGpuShader *pFragShader = mpShaderManager->CreateShader("deferred_gbuffer_skybox_frag.glsl", eGpuShaderType_Fragment, &vars);

        mpSkyBoxProgram = mpGraphics->CreateGpuProgram("DeferredSkyBox");
        mpSkyBoxProgram->SetShader(eGpuShaderType_Vertex, pVtxShader);
        mpSkyBoxProgram->SetShader(eGpuShaderType_Fragment, pFragShader);
        mpSkyBoxProgram->Link();
    }


    ////////////////////////////////////
    //Create Fog program
    {
        cParserVarContainer vars;
        if(GetGBufferType() == eDeferredGBuffer_32Bit)
        {
            vars.Add("PackedDepth");
        }
        if(mbHardwareDepthActive)
        {
            vars.Add("HardwareDepth");
        }
        if(mbDithering)
        {
            vars.Add("UseDither");
        }

        mpFogProgramManager = hplNew(    cProgramComboManager, ("FogArea", mpGraphics, mpResources, 1));

        mpFogProgramManager->SetupGenerateProgramData(0, "Fog", "deferred_fog_vtx.glsl", "deferred_fog_frag.glsl", gvFogAreaFeatureVec, kFogAreaFeatureNum, vars);

        if(GetGBufferType() == eDeferredGBuffer_32Bit)
        {
            mpFogProgramManager->AddGenerateProgramVariableId("afNegFarPlane", kVar_afNegFarPlane, 0);
        }
        mpFogProgramManager->AddGenerateProgramVariableId("avFogStartAndLength", kVar_avFogStartAndLength, 0);
        mpFogProgramManager->AddGenerateProgramVariableId("avFogColor", kVar_avFogColor, 0);
        mpFogProgramManager->AddGenerateProgramVariableId("avRayCastStart", kVar_avRayCastStart, 0);
        mpFogProgramManager->AddGenerateProgramVariableId("a_mtxBoxInvViewModelRotation", kVar_a_mtxBoxInvViewModelRotation, 0);
        mpFogProgramManager->AddGenerateProgramVariableId("avNegPlaneDistNeg", kVar_avNegPlaneDistNeg, 0);
        mpFogProgramManager->AddGenerateProgramVariableId("avNegPlaneDistPos", kVar_avNegPlaneDistPos, 0);
        mpFogProgramManager->AddGenerateProgramVariableId("afFalloffExp", kVar_afFalloffExp, 0);
        mpFogProgramManager->AddGenerateProgramVariableId("avDepthUnproject", kVar_avDepthUnproject, 0);
        mpFogProgramManager->AddGenerateProgramVariableId("avFogExpParams", kVar_avFogExpParams, 0);
        mpFogProgramManager->AddGenerateProgramVariableId("avViewSpaceUp", kVar_avViewSpaceUp, 0);
        mpFogProgramManager->AddGenerateProgramVariableId("avViewRayRect", kVar_avViewRayRect, 0);
        mpFogProgramManager->AddGenerateProgramVariableId("avInvScreenSize", kVar_avInvScreenSize, 0);
    }

    ////////////////////////////////////
    //Create Light programs
    {
        /////////////////////////////
        //Misc
        {
            cParserVarContainer vars;

            //////////////
            //Light Stencil
            mpLightStencilProgram = mpProgramManager->CreateProgramFromShaders("LightStencil",
                                    "deferred_base_vtx.glsl",
                                    "deferred_base_frag.glsl",
                                    &vars, true);

            //////////////
            //Light box
            for(int i = 0; i < 2; ++i)
            {
                if(i == 1)
                {
                    vars.Add("UseSSAO");
                }
                if(mbDithering)
                {
                    vars.Add("UseDither");
                }
                mpLightBoxProgram[i] = mpProgramManager->CreateProgramFromShaders("LightBoxNormal",
                                       "deferred_base_vtx.glsl",
                                       "deferred_light_box_frag.glsl",
                                       &vars, true);

                vars.Clear();
                if(mpLightBoxProgram[i])
                {
                    mpLightBoxProgram[i]->GetVariableAsId("avLightColor", kVar_avLightColor);
                }
            }

            //Hemisphere ambient variants, for box lights with a ground color. They read the
            //G-buffer normals, so they are only used when there are any (see RenderBoxLight).
            if(mbFullbrightActive == false && mbHardwareDepthActive == false)
            {
                for(int i = 0; i < 2; ++i)
                {
                    vars.Clear();
                    if(i == 1)
                    {
                        vars.Add("UseSSAO");
                    }
                    if(mbDithering)
                    {
                        vars.Add("UseDither");
                    }
                    vars.Add("UseHemisphere");
                    vars.Add(mGBufferType == eDeferredGBuffer_32Bit ? "Deferred_32bit" : "Deferred_64bit");

                    mpLightBoxHemiProgram[i] = mpProgramManager->CreateProgramFromShaders("LightBoxHemisphere",
                                               "deferred_base_vtx.glsl",
                                               "deferred_light_box_frag.glsl",
                                               &vars, true);
                    if(mpLightBoxHemiProgram[i])
                    {
                        mpLightBoxHemiProgram[i]->GetVariableAsId("avLightColor", kVar_avLightColor);
                        mpLightBoxHemiProgram[i]->GetVariableAsId("avGroundColor", kVar_avGroundColor);
                        mpLightBoxHemiProgram[i]->GetVariableAsId("avViewSpaceUp", kVar_avViewSpaceUp);
                    }
                }
                vars.Clear();
            }

            //No stencil: variants that discard pixels outside the box, for boxes seen from outside.
            if(mbStencilAvailable == false)
            {
                for(int i = 0; i < 2; ++i)
                {
                    vars.Clear();
                    if(i == 1)
                    {
                        if(mbSSAOLoaded == false)
                        {
                            continue;
                        }
                        vars.Add("UseSSAO");
                    }
                    if(mbDithering)
                    {
                        vars.Add("UseDither");
                    }
                    vars.Add("UseBoxClip");
                    vars.Add("DeferredLight");
                    vars.Add("UseDeferredLightShapes");
                    vars.Add("DivideInFrag");
                    vars.Add(mGBufferType == eDeferredGBuffer_32Bit ? "Deferred_32bit" : "Deferred_64bit");
                    if(mbHardwareDepthActive)
                    {
                        vars.Add("HardwareDepth");
                    }

                    mpLightBoxClipProgram[i] = mpProgramManager->CreateProgramFromShaders("LightBoxClip",
                                               "deferred_base_vtx.glsl",
                                               "deferred_light_box_frag.glsl",
                                               &vars, true);
                    if(mpLightBoxClipProgram[i])
                    {
                        mpLightBoxClipProgram[i]->GetVariableAsId("avLightColor", kVar_avLightColor);
                        mpLightBoxClipProgram[i]->GetVariableAsId("afNegFarPlane", kVar_afNegFarPlane);
                        mpLightBoxClipProgram[i]->GetVariableAsId("a_mtxInvBoxViewSpace", kVar_a_mtxInvBoxViewSpace);
                        mpLightBoxClipProgram[i]->GetVariableAsId("avDepthUnproject", kVar_avDepthUnproject);
                    }
                    else
                    {
                        Warning("Could not create light box clip program, box lights seen from outside may leak.\n");
                    }

                    //Same with hemisphere ambient
                    if(mbFullbrightActive == false && mbHardwareDepthActive == false)
                    {
                        vars.Add("UseHemisphere");
                        mpLightBoxHemiClipProgram[i] = mpProgramManager->CreateProgramFromShaders("LightBoxHemisphereClip",
                                                       "deferred_base_vtx.glsl",
                                                       "deferred_light_box_frag.glsl",
                                                       &vars, true);
                        if(mpLightBoxHemiClipProgram[i])
                        {
                            mpLightBoxHemiClipProgram[i]->GetVariableAsId("avLightColor", kVar_avLightColor);
                            mpLightBoxHemiClipProgram[i]->GetVariableAsId("afNegFarPlane", kVar_afNegFarPlane);
                            mpLightBoxHemiClipProgram[i]->GetVariableAsId("a_mtxInvBoxViewSpace", kVar_a_mtxInvBoxViewSpace);
                            mpLightBoxHemiClipProgram[i]->GetVariableAsId("avDepthUnproject", kVar_avDepthUnproject);
                            mpLightBoxHemiClipProgram[i]->GetVariableAsId("avGroundColor", kVar_avGroundColor);
                            mpLightBoxHemiClipProgram[i]->GetVariableAsId("avViewSpaceUp", kVar_avViewSpaceUp);
                        }
                    }
                }
            }

            vars.Clear();
            vars.Add("DebugComplexity");
            mpLightBoxProgram[2] = mpProgramManager->CreateProgramFromShaders("LightBoxNormal",
                                   "deferred_base_vtx.glsl",
                                   "deferred_light_box_frag.glsl",
                                   &vars, true);

            if(mpLightBoxProgram[2])
            {
                mpLightBoxProgram[2]->GetVariableAsId("afComplexity", kVar_afComplexity);
            }

            vars.Clear();
            vars.Add("UseUv");

            mpOverdrawProgram = mpProgramManager->CreateProgramFromShaders("Debug Light Complexity",
                                "deferred_base_vtx.glsl",
                                "debug_overdraw_frag.glsl",
                                &vars, true);
            mpHeatMapProgram = mpProgramManager->CreateProgramFromShaders("Debug Heat map",
                               "deferred_base_vtx.glsl",
                               "debug_heat_map_frag.glsl",
                               &vars, true);
        }

        /////////////////////////////
        //Lights
        {
            //Pick the light fragment shader. In auto mode this runs a small render
            //self-test and falls back to the lite shader only if the full one
            //gives wrong results on this GPU/driver. May also lower shadow quality.
            //Fullbright renders no lights, so skip the self-test (start-up time on weak cards).
            if(mbFullbrightActive)
            {
                msActiveLightFragShader = msLightFragShader;
            }
            else if(mbHardwareDepthActive)
            {
                //No normals in the G-buffer, so only the lite shader works (CanUseHardwareDepth checked that it exists)
                eDeferredLightShaderMode prevMode = mLightShaderMode;
                mLightShaderMode = eDeferredLightShaderMode_Lite;
                msActiveLightFragShader = SelectLightFragShader();
                mLightShaderMode = prevMode;
            }
            else
            {
                msActiveLightFragShader = SelectLightFragShader();
            }
            mbLiteLightShaderActive = mbLiteLightShader;
            mbLiteGBufferActive = false;
            mbLiteGBufferSparse = false;
            mbLiteNormalsActive = false;
            if(mbFullbrightActive || mbHardwareDepthActive)
            {
                //No G-buffer layout to change (fullbright renders no lights, hardware depth is already color only)
            }
            else if(mbLiteLightShaderActive && mbLiteGBufferAllowed && mlNumOfGBufferTextures == 3 && mGBufferType == eDeferredGBuffer_32Bit)
            {
                if(SetupLiteGBuffer() == false)
                {
                    return false;
                }
                SetupLiteNormals();
            }
            else if(mbLiteLightShaderActive && mbLiteGBufferAllowed == false)
            {
                Log(" Lite G-Buffer: off (LiteGBuffer=\"false\" in config), 3 render targets\n");
            }

            cParserVarContainer defaultVars;
            AddLightProgramDefaultVars(defaultVars);
            //Not in AddLightProgramDefaultVars, the self-test checks plain lighting
            if(mbLightColorGrade)
            {
                defaultVars.Add("UseLightColorGrade");
            }
            if(mbDithering)
            {
                defaultVars.Add("UseDither");
            }
            if(mbImprovedSpecular)
            {
                defaultVars.Add("SpecularModel_Improved");
            }
            if(mbHardwareDepthActive)
            {
                defaultVars.Add("HardwareDepth");
            }
            if(mbLiteNormalsActive)
            {
                defaultVars.Add("LiteNormals");
            }

            mpProgramManager->SetupGenerateProgramData(    eDefferredProgramMode_Lights, "Lights", "deferred_base_vtx.glsl", msActiveLightFragShader, gvLightFeatureVec,
                    kLightFeatureNum, defaultVars);


            mpProgramManager->AddGenerateProgramVariableId("avLightPos",    kVar_avLightPos, eDefferredProgramMode_Lights);
            mpProgramManager->AddGenerateProgramVariableId("avLightColor",    kVar_avLightColor, eDefferredProgramMode_Lights);
            mpProgramManager->AddGenerateProgramVariableId("afInvLightRadius",    kVar_afInvLightRadius, eDefferredProgramMode_Lights);
            mpProgramManager->AddGenerateProgramVariableId("afNegFarPlane",    kVar_afNegFarPlane, eDefferredProgramMode_Lights);
            mpProgramManager->AddGenerateProgramVariableId("afOneMinusCosHalfSpotFOV",    kVar_afOneMinusCosHalfSpotFOV, eDefferredProgramMode_Lights);
            mpProgramManager->AddGenerateProgramVariableId("avLightForward", kVar_avLightForward, eDefferredProgramMode_Lights);
            mpProgramManager->AddGenerateProgramVariableId("a_mtxSpotViewProj", kVar_a_mtxSpotViewProj, eDefferredProgramMode_Lights);
            mpProgramManager->AddGenerateProgramVariableId("a_mtxInvViewRotation", kVar_a_mtxInvViewRotation, eDefferredProgramMode_Lights);
            mpProgramManager->AddGenerateProgramVariableId("avShadowMapOffsetMul", kVar_avShadowMapOffsetMul, eDefferredProgramMode_Lights);
            mpProgramManager->AddGenerateProgramVariableId("avShadowMapSize", kVar_avShadowMapSize, eDefferredProgramMode_Lights);
            mpProgramManager->AddGenerateProgramVariableId("afFalloff",	kVar_afFalloff, eDefferredProgramMode_Lights);
            mpProgramManager->AddGenerateProgramVariableId("afComplexity",	kVar_afComplexity, eDefferredProgramMode_Lights);
            mpProgramManager->AddGenerateProgramVariableId("avLightPos2", kVar_avLightPos2, eDefferredProgramMode_Lights);
            mpProgramManager->AddGenerateProgramVariableId("avLightColor2", kVar_avLightColor2, eDefferredProgramMode_Lights);
            mpProgramManager->AddGenerateProgramVariableId("afInvLightRadius2", kVar_afInvLightRadius2, eDefferredProgramMode_Lights);
            mpProgramManager->AddGenerateProgramVariableId("avDepthUnproject", kVar_avDepthUnproject, eDefferredProgramMode_Lights);
        }
    }

    ////////////////////////////////////
    //Create SSAO programs and textures
    if(mbSSAOLoaded && mpLowLevelGraphics->GetCaps(eGraphicCaps_TextureFloat) == 0)
    {
        mbSSAOLoaded = false;
        Warning("System does not support float textures! SSAO is disabled.\n");
    }
    if(mbSSAOLoaded && mpLowLevelGraphics->GetCaps(eGraphicCaps_ShaderModel_3) == 0)
    {
        mbSSAOLoaded = false;
        Warning("System does not support Shader Model 3! SSAO is disabled.\n");
    }
    if(mbSSAOLoaded)
    {
        cVector2l vSSAOSize = mvScreenSize / mlSSAOBufferSizeDiv;

        /////////////////////////////////////
        // Textures and frame buffers

        // Textures
        //Depth is only used for compares, bilinear filtering costs bandwidth since
        //older cards (Radeon 9500-X850) can not filter float textures at all
        mpLinearDepthTexture = CreateRenderTexture("LinearDepth", vSSAOSize, ePixelFormat_RGB16, eTextureFilter_Nearest);
        mpSSAOTexture = CreateRenderTexture("SSAO", vSSAOSize, ePixelFormat_RGB);
        mpSSAOBlurTexture = CreateRenderTexture("SSAOBlur", vSSAOSize, ePixelFormat_RGB);

        //Frame buffers
        mpLinearDepthBuffer = mpGraphics->CreateFrameBuffer("LinearDepth");
        mpLinearDepthBuffer->SetTexture2D(0, mpLinearDepthTexture);
        mpLinearDepthBuffer->CompileAndValidate();

        mpSSAOBuffer = mpGraphics->CreateFrameBuffer("SSAO");
        mpSSAOBuffer->SetTexture2D(0, mpSSAOTexture);
        mpSSAOBuffer->CompileAndValidate();

        mpSSAOBlurBuffer = mpGraphics->CreateFrameBuffer("SSAOBlur");
        mpSSAOBlurBuffer->SetTexture2D(0, mpSSAOBlurTexture);
        mpSSAOBlurBuffer->CompileAndValidate();

        //Scatter disk
        mpSSAOScatterDisk = mpGraphics->CreateTexture("SSAOScatterDisk", eTextureType_2D, eTextureUsage_Normal);
        mpGraphics->GetTextureCreator()->GenerateScatterDiskMap2D(mpSSAOScatterDisk, 4, mlSSAONumOfSamples, false);


        /////////////////////////////////////
        // Programs
        cParserVarContainer programVars;

        //Program for unpacking depth to a lower resolution texture
        if(mGBufferType == eDeferredGBuffer_32Bit)
        {
            programVars.Add("Deferred_32bit");
        }
        else
        {
            programVars.Add("Deferred_64bit");
        }
        programVars.Add("UseUv");
        mpUnpackDepthProgram = mpGraphics->CreateGpuProgramFromShaders("UnpackDepth", "deferred_base_vtx.glsl", "deferred_unpack_depth_frag.glsl", &programVars);
        if(mpUnpackDepthProgram)
        {
            mpUnpackDepthProgram->GetVariableAsId("afNegInvFarPlane", kVar_afNegInvFarPlane);
        }
        programVars.Clear();

        //SSAO Blur programs (vertical and horizontal)
        programVars.Add("BlurHorisontal");
        mpSSAOBlurProgram[0] = mpGraphics->CreateGpuProgramFromShaders("SSAOBlurHori", "deferred_ssao_blur_vtx.glsl", "deferred_ssao_blur_frag.glsl", &programVars);
        programVars.Clear();
        mpSSAOBlurProgram[1] = mpGraphics->CreateGpuProgramFromShaders("SSAOBlurVert", "deferred_ssao_blur_vtx.glsl", "deferred_ssao_blur_frag.glsl", &programVars);

        for(int i = 0; i < 2; ++i)
        {
            if(mpSSAOBlurProgram[i])
            {
                mpSSAOBlurProgram[i]->GetVariableAsId("afFarPlane", kVar_afFarPlane);
            }
        }

        //SSAO Rendering (uses the G-buffer normals)
        programVars.Add("SampleNumDiv2", mlSSAONumOfSamples / 2);
        programVars.Add(mGBufferType == eDeferredGBuffer_32Bit ? "Deferred_32bit" : "Deferred_64bit");
        mpSSAORenderProgram = mpGraphics->CreateGpuProgramFromShaders(    "SSAORender", "deferred_ssao_render_vtx.glsl",
                              "deferred_ssao_render_frag.glsl", &programVars);
        if(mpSSAORenderProgram)
        {
            mpSSAORenderProgram->GetVariableAsId("afFarPlane", kVar_afFarPlane);
            mpSSAORenderProgram->GetVariableAsId("afScatterLengthMul", kVar_afScatterLengthMul);
            mpSSAORenderProgram->GetVariableAsId("avScatterLengthLimits", kVar_avScatterLengthLimits);
            mpSSAORenderProgram->GetVariableAsId("avScreenSize", kVar_avScreenSize);
            mpSSAORenderProgram->GetVariableAsId("afDepthDiffMul", kVar_afDepthDiffMul);
            mpSSAORenderProgram->GetVariableAsId("afSkipEdgeLimit", kVar_afSkipEdgeLimit);
            mpSSAORenderProgram->GetVariableAsId("avFarPlaneRect", kVar_avFarPlaneRect);
            mpSSAORenderProgram->GetVariableAsId("avNormalCoordMul", kVar_avNormalCoordMul);
        }
        programVars.Clear();

        //Applying SSAO to the color buffer, with depth aware upsampling
        programVars.Add(mGBufferType == eDeferredGBuffer_32Bit ? "Deferred_32bit" : "Deferred_64bit");
        mpSSAOApplyProgram = mpGraphics->CreateGpuProgramFromShaders(    "SSAOApply", "deferred_ssao_render_vtx.glsl",
                             "deferred_ssao_apply_frag.glsl", &programVars);
        if(mpSSAOApplyProgram)
        {
            mpSSAOApplyProgram->GetVariableAsId("afSizeDiv", kVar_afSizeDiv);
            mpSSAOApplyProgram->GetVariableAsId("afNegInvFarPlane", kVar_afNegInvFarPlane);
        }
    }

    ////////////////////////////////////
    //Create light shapes
    tFlag lVtxFlag = eVertexElementFlag_Position | eVertexElementFlag_Color0 | eVertexElementFlag_Texture0;
    mpShapeSphere[eDeferredShapeQuality_High] = LoadVertexBufferFromMesh("core_12_12_sphere.dae", lVtxFlag);
    mpShapeSphere[eDeferredShapeQuality_Medium] = LoadVertexBufferFromMesh("core_7_7_sphere.dae", lVtxFlag);
    mpShapeSphere[eDeferredShapeQuality_Low] = LoadVertexBufferFromMesh("core_5_5_sphere.dae", lVtxFlag);

    mpShapePyramid = LoadVertexBufferFromMesh("core_pyramid.dae", lVtxFlag);

    ////////////////////////////////////
    //Quad used when rendering light.
    mpFullscreenLightQuad = CreateQuadVertexBuffer(eVertexBufferType_Software, 0, 1, 0, mvScreenSizeFloat, true);

    ////////////////////////////////////
    //Batch vertex buffer
    mlMaxBatchVertices = mpShapeSphere[eDeferredShapeQuality_Low]->GetVertexNum() * mlMaxBatchLights;
    mlMaxBatchIndices = mpShapeSphere[eDeferredShapeQuality_Low]->GetIndexNum() * mlMaxBatchLights;
    mpBatchBuffer = mpLowLevelGraphics->CreateVertexBuffer(    eVertexBufferType_Software,
                    eVertexBufferDrawType_Quad, eVertexBufferUsageType_Stream,
                    mlMaxBatchVertices, mlMaxBatchIndices);
    mpBatchBuffer->CreateElementArray(eVertexBufferElement_Position, eVertexBufferElementFormat_Float, 4);
    mpBatchBuffer->CreateElementArray(eVertexBufferElement_Normal, eVertexBufferElementFormat_Float, 3);
    mpBatchBuffer->CreateElementArray(eVertexBufferElement_Color0, eVertexBufferElementFormat_Byte, 4);
    mpBatchBuffer->CreateElementArray(eVertexBufferElement_Texture0, eVertexBufferElementFormat_Float, 3);
    mpBatchBuffer->CreateElementArray(eVertexBufferElement_Texture1, eVertexBufferElementFormat_Float, 3);

    mpBatchBuffer->Compile(0);

    return true;
}

//-----------------------------------------------------------------------


void cRendererDeferred::DestroyData()
{
    /////////////////////////
    //Vertex buffers
    if(mpBatchBuffer)
    {
        hplDelete(mpBatchBuffer);
    }

    if(mpFullscreenLightQuad)
    {
        hplDelete(mpFullscreenLightQuad);
    }

    for(int i = 0; i < eDeferredShapeQuality_LastEnum; ++i)
    {
        if(mpShapeSphere[i])
        {
            hplDelete(mpShapeSphere[i]);
        }
    }
    if(mpShapePyramid)
    {
        hplDelete(mpShapePyramid);
    }


    /////////////////////////
    //G-Buffer and Accum buffer
    for(int type = 0; type < 2; ++type)
    {
        for(int j = 0; j < eGBufferComponents_LastEnum; ++j)
        {
            mpGraphics->DestroyFrameBuffer(mpGBuffer[type][j]);
        }

        //Fullbright: slot 0 is the accumulation/reflection texture, destroyed below
        for(int j = 0; j < mlNumOfGBufferTextures && mbFullbrightActive == false; ++j)
        {
            mpGraphics->DestroyTexture(mpGBufferTexture[type][j]);
        }

        if(mpDepthStencil[type])
        {
            mpGraphics->DestroyDepthStencilBuffer(mpDepthStencil[type]);
            mpDepthStencil[type] = NULL;
        }
    }

    mpGraphics->DestroyFrameBuffer(mpAccumBuffer);
    mpGraphics->DestroyFrameBuffer(mpReflectionBuffer);

    mpGraphics->DestroyTexture(mpAccumBufferTexture);
    mpGraphics->DestroyTexture(mpReflectionTexture);


    /////////////////////////
    //Shadow textures
    DestroyShadowMaps();

    if(mpShadowJitterTexture)
    {
        mpGraphics->DestroyTexture(mpShadowJitterTexture);
    }

    /////////////////////////
    //Fog stuff
    hplDelete(mpFogProgramManager);

    /////////////////////////
    //SSAO textures and programs
    if(mbSSAOLoaded)
    {
        mpGraphics->DestroyTexture(mpLinearDepthTexture);
        mpGraphics->DestroyTexture(mpSSAOTexture);
        mpGraphics->DestroyTexture(mpSSAOBlurTexture);
        mpGraphics->DestroyTexture(mpSSAOScatterDisk);

        mpGraphics->DestroyFrameBuffer(mpLinearDepthBuffer);
        mpGraphics->DestroyFrameBuffer(mpSSAOBuffer);
        mpGraphics->DestroyFrameBuffer(mpSSAOBlurBuffer);

        mpGraphics->DestroyGpuProgram(mpUnpackDepthProgram);
        for(int i = 0; i < 2; ++i)
        {
            mpGraphics->DestroyGpuProgram(mpSSAOBlurProgram[i]);
        }
        mpGraphics->DestroyGpuProgram(mpSSAORenderProgram);
        mpGraphics->DestroyGpuProgram(mpSSAOApplyProgram);
    }

    /////////////////////////
    //Gpu programs
    mpGraphics->DestroyGpuProgram(mpSkyBoxProgram);

    mpProgramManager->DestroyShadersAndPrograms();
}

//-----------------------------------------------------------------------

iTexture *cRendererDeferred::GetPostEffectTexture()
{
    return mpAccumBufferTexture;
}

iTexture *cRendererDeferred::GetGbufferTexture(int alIdx)
{
    int lType = mpCurrentSettings->mbIsReflection ? 1 : 0;
    return mpGBufferTexture[lType][alIdx];
}

cDeferredLight *cRendererDeferred::GetDeferredLight(int alID)
{
    if(alID < (int)mvTempDeferredLights.size())
    {
        return mvTempDeferredLights[alID];
    }
    return NULL;
}

size_t cRendererDeferred::GetDeferredLightNum()
{
    return mvTempDeferredLights.size();
}

//-----------------------------------------------------------------------

bool cRendererDeferred::GetDebugHeatMapAvailable()
{
    return mbFullbrightActive == false && mbLiteLightShader == false &&
           mpGBuffer[0][eGBufferComponents_Normals] != NULL && mpGBufferTexture[0][1] != NULL &&
           mpHeatMapProgram != NULL && mpOverdrawProgram != NULL;
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PRIVATE METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

void cRendererDeferred::CopyToFrameBuffer()
{
    if(mpCurrentSettings->mbIsReflection)
    {
        return;
    }

    START_RENDER_PASS(CopyToFrameBuffer);

    SetDepthTest(false);
    SetDepthWrite(false);
    SetBlendMode(eMaterialBlendMode_None);
    SetAlphaMode(eMaterialAlphaMode_Solid);
    SetChannelMode(eMaterialChannelMode_RGBA);

    SetFrameBuffer(mpCurrentRenderTarget->mpFrameBuffer, true);

    SetFlatProjection();

    SetProgram(NULL);
    SetTexture(0, mpAccumBufferTexture);
    SetTextureRange(NULL, 1);

    ////////////////////////////////////
    //Draw the accumulation buffer to the current frame buffer
    //Since the texture v coordinate is reversed, need to do some math.
    cVector2f vViewportPos((float)mpCurrentRenderTarget->mvPos.x, (float)mpCurrentRenderTarget->mvPos.y);
    cVector2f vViewportSize((float)mvRenderTargetSize.x, (float)mvRenderTargetSize.y);
    DrawQuad(    cVector2f(0, 0), 1,
                 cVector2f(vViewportPos.x, (mvScreenSizeFloat.y - vViewportSize.y) - vViewportPos.y ),
                 cVector2f(vViewportPos.x + vViewportSize.x, mvScreenSizeFloat.y - vViewportPos.y),
                 true);

    END_RENDER_PASS();
}

//-----------------------------------------------------------------------

void cRendererDeferred::SetupRenderList()
{
    mpCurrentRenderList->Setup(dCurrentFrameTime, mpCurrentFrustum);
}

//-----------------------------------------------------------------------

void cRendererDeferred::RenderObjects()
{
    mlDrawCalls = 0;

    //Set up variables used in rendering later on.
    SetupRenderVariables();

    //Set up the frame buffers needed for G-buffer
    SetupGBuffer();

    tRenderableFlag lVisibleFlags = 0;
    if(mpCurrentSettings->mbIsReflection)
    {
        lVisibleFlags |= eRenderableFlag_VisibleInReflection;
    }
    else
    {
        lVisibleFlags |= eRenderableFlag_VisibleInNonReflection;
    }

    ///////////////////////////
    //Occlusion testing
    if(mpCurrentSettings->mbUseOcclusionCulling)
    {
        CheckForVisibleObjectsAddToListAndRenderZ(    mpCurrentSettings->mpVisibleNodeTracker, eObjectVariabilityFlag_All, lVisibleFlags,
                true, NULL);

        mpCurrentRenderList->Compile(	 eRenderListCompileFlag_Z_Dissolve |
                                         eRenderListCompileFlag_Diffuse |
                                         eRenderListCompileFlag_Translucent |
                                         eRenderListCompileFlag_Decal |
                                         eRenderListCompileFlag_Illumination);
        if(mbLog)
        {
            mpCurrentRenderList->PrintAllObjects();
        }
        RenderZDissolve();
    }
    ///////////////////////////
    //Brute force
    else
    {
        CheckForVisibleAndAddToList(mpCurrentWorld->GetRenderableContainer(eWorldContainerType_Static), lVisibleFlags);
        CheckForVisibleAndAddToList(mpCurrentWorld->GetRenderableContainer(eWorldContainerType_Dynamic), lVisibleFlags);

        mpCurrentRenderList->Compile(	 eRenderListCompileFlag_Z_Dissolve |
                                         eRenderListCompileFlag_Z |
                                         eRenderListCompileFlag_Diffuse |
                                         eRenderListCompileFlag_Translucent |
                                         eRenderListCompileFlag_Decal |
                                         eRenderListCompileFlag_Illumination);
        if(mbLog)
        {
            mpCurrentRenderList->PrintAllObjects();
        }
        RenderZ();
        RenderZDissolve();
    }

    RenderGbuffer();
    if(mbDebugRenderFrameBuffers)
    {
        RenderGbufferContent();
        return;
    }

    AssignAndRenderOcclusionQueryObjects(false, NULL, true);
    if(mbFullbrightActive == false)
    {
        SetupLightsAndRenderQueries();
    }

    RenderDecals();

    //The view model (hands, lantern) went into the G-buffer on top of everything (squeezed depth).
    //Lights, fog and illumination test against depth, so put its real depth back.
    RenderViewModelDepth(true);

    RunCallback(eRendererMessage_PostGBuffer);

    //Fullbright: the albedo is already in the accumulation buffer, everything else draws on top of it.
    if(mbFullbrightActive)
    {
        SetAccumulationBuffer();
    }
    else
    {
        RenderLights();
    }

    if(mbDebugRenderLightComplexity && mpCurrentSettings->mbIsReflection == false)
    {
        UpdateDebugLightComplexity();
    }

    if(ShowLightComplexity())
    {
        RenderLightComplexity();

        if(mbOcclusionTestLargeLights)
        {
            RetrieveAllLightOcclusionPair(false);    //false = we do not stop and wait.
        }
        return;
    }

    RenderIllumination();

    RenderFog();
    RenderFullScreenFog();

    //After fog, so the missing texture placeholder is never fogged.
    RenderMissingPlaceholders();

#ifndef kDebug_RenderLightData
    RenderBasicSkyBox();
#endif

    RunCallback(eRendererMessage_PostSolid);

    if(mbDebugRenderOverdraw && GetDebugHeatMapAvailable())
    {
        RenderOverdraw();

        if(mbOcclusionTestLargeLights)
        {
            RetrieveAllLightOcclusionPair(false);    //false = we do not stop and wait.
        }
        return;
    }

    //Squeeze the view model depth again: translucent world objects (water, particles) stay behind it.
    RenderViewModelDepth(false);

    RenderTranslucent();

    RunCallback(eRendererMessage_PostTranslucent);

    //Motion blur: mark the view model in the alpha of the accumulation buffer (must be last, after all blending)
    if(mbMotionBlurActive && mpCurrentSettings->mbIsReflection == false)
    {
        SetAccumulationBuffer();
        RenderViewModelMask();
    }

    if(mbOcclusionTestLargeLights)
    {
        RetrieveAllLightOcclusionPair(false);    //false = we do not stop and wait.
    }
}

//-----------------------------------------------------------------------

void cRendererDeferred::SetupGBuffer()
{
    START_RENDER_PASS(GBufferSetup);
    /////////////////////////////
    // Motion blur reads the linear depth of every pixel, also of those nothing is drawn to (sky).
    // Clear it to "far away": 32 bit = 1 (far plane), 64 bit = 0 (the shader treats it as infinitely far).
    if(mbMotionBlurActive && mpCurrentSettings->mbIsReflection == false && GetGBufferFrameBuffer(eGBufferComponents_LinearDepth))
    {
        SetGBuffer(eGBufferComponents_LinearDepth);
        SetChannelMode(eMaterialChannelMode_RGBA);
        mpLowLevelGraphics->SetClearColor(mGBufferType == eDeferredGBuffer_32Bit ? cColor(1, 1) : cColor(0, 0));
        ClearFrameBuffer(eClearFrameBufferFlag_Color, true);
        mpLowLevelGraphics->SetClearColor(mpCurrentSettings->mClearColor); //the light accumulation clear uses it
    }

    /////////////////////////////
    // Set G-Buffer as frame buffer (need to set something with color else textures will not be used and alpha will not work!)
    SetGBuffer(eGBufferComponents_Full);

    /////////////////////////////
    // Clear depth (no need to clear any of the textures!)
    // Fullbright: the color target is the final buffer, so clear it too (the light pass does that normally).

    mpLowLevelGraphics->SetClearDepth(1);
    ClearFrameBuffer(mbFullbrightActive ? (eClearFrameBufferFlag_Depth | eClearFrameBufferFlag_Color) : eClearFrameBufferFlag_Depth, true);
    END_RENDER_PASS();
}

//-----------------------------------------------------------------------

void cRendererDeferred::SetupRenderVariables()
{
    //////////////////////////////
    //Setup far plane coordinates
    mfFarPlane = mpCurrentFrustum->GetFarPlane();
    mfFarTop = -tan(mpCurrentFrustum->GetFOV() * 0.5f) * mfFarPlane;
    mfFarBottom = -mfFarTop;
    mfFarRight = mfFarBottom * mpCurrentFrustum->GetAspect();
    mfFarLeft = -mfFarRight;

    if(mbHardwareDepthActive)
    {
        UpdateDepthUnproject();
    }
}

//-----------------------------------------------------------------------

void cRendererDeferred::RenderZ()
{
    START_RENDER_PASS(EarlyZ);

    SetDepthTest(true);
    SetDepthWrite(true);
    SetBlendMode(eMaterialBlendMode_None);
    SetAlphaMode(eMaterialAlphaMode_Solid);
    SetChannelMode(eMaterialChannelMode_None);

    SetTextureRange(NULL, 0);

    cRenderableVecIterator zIt = mpCurrentRenderList->GetArrayIterator(eRenderListType_Z);
    while(zIt.HasNext())
    {
        iRenderable *pObject = zIt.Next();
        RenderZObject(pObject, NULL);
    }

    END_RENDER_PASS();
}

void cRendererDeferred::RenderZDissolve()
{
    START_RENDER_PASS(EarlyZDissolveOnly);

    SetDepthTest(true);
    SetDepthWrite(true);
    SetBlendMode(eMaterialBlendMode_None);
    SetAlphaMode(eMaterialAlphaMode_Solid);
    SetChannelMode(eMaterialChannelMode_None);

    SetTextureRange(NULL, 0);

    cRenderableVecIterator zIt = mpCurrentRenderList->GetArrayIterator(eRenderListType_Z_Dissolve);
    while(zIt.HasNext())
    {
        iRenderable *pObject = zIt.Next();
        RenderZObject(pObject, NULL);
    }

    END_RENDER_PASS();
}

//-----------------------------------------------------------------------

void cRendererDeferred::RenderDynamicZTemp()
{
    START_RENDER_PASS(EarlyZ);

    SetDepthTest(true);
    SetDepthWrite(true);
    SetBlendMode(eMaterialBlendMode_None);
    SetAlphaMode(eMaterialAlphaMode_Solid);
    SetChannelMode(eMaterialChannelMode_None);

    SetTextureRange(NULL, 0);

    for(int i = 0; i < mpCurrentRenderList->GetSolidObjectNum(); ++i)
    {
        iRenderable *pObject = mpCurrentRenderList->GetSolidObject(i);
        if(pObject->IsStatic())
        {
            continue;
        }

        cMaterial *pMaterial = pObject->GetMaterial();

        SetMaterialProgram(eMaterialRenderMode_Z, pMaterial);

        if(pMaterial->GetTexture(eMaterialTexture_Alpha))
        {
            SetTexture(0, pMaterial->GetTexture(eMaterialTexture_Alpha));
            SetAlphaMode(eMaterialAlphaMode_Trans);
        }
        else
        {
            SetTexture(0, NULL);
            SetAlphaMode(eMaterialAlphaMode_Solid);
        }

        SetMatrix(pObject->GetModelMatrixPtr());

        SetVertexBuffer(pObject->GetVertexBuffer());

        DrawCurrentMaterial(eMaterialRenderMode_Z, pObject);
    }
    END_RENDER_PASS();
}


//-----------------------------------------------------------------------

void cRendererDeferred::RenderGbuffer()
{
    START_RENDER_PASS(GBuffer);

    SetDepthTestFunc(eDepthTestFunc_Equal);
    SetDepthTest(true);
    SetDepthWrite(false);
    SetBlendMode(eMaterialBlendMode_None);
    SetAlphaMode(eMaterialAlphaMode_Solid);
    SetChannelMode(eMaterialChannelMode_RGBA);

    ////////////////////////////////////
    //Iterate renderable objects and render to G-Buffer
    cRenderableVecIterator diffuseIt = mpCurrentRenderList->GetArrayIterator(eRenderListType_Diffuse);
    while(diffuseIt.HasNext())
    {
        iRenderable *pObject = diffuseIt.Next();
        cMaterial *pMaterial = pObject->GetMaterial();

        if(mbLog)
        {
            Log("  G-buffer object '%s' mat: '%s' vtx: %d matrix: %d viewmodel: %d\n", pObject->GetName().c_str(),
                pMaterial->GetName().c_str(), pObject->GetVertexBuffer(), pObject->GetModelMatrixPtr(),
                IsViewModelObject(pObject) ? 1 : 0);
        }

        if(mbDebugGBufferDepthLessEqual == false &&
                (pObject->GetCoverageAmount() <= 1.0f || pMaterial->GetTexture(eMaterialTexture_Alpha)))
        {
            SetDepthTestFunc(eDepthTestFunc_Equal);
        }
        else
        {
            SetDepthTestFunc(eDepthTestFunc_LessOrEqual);
        }

        SetMaterialProgram(eMaterialRenderMode_Diffuse, pMaterial);

        SetMaterialTextures(eMaterialRenderMode_Diffuse, pMaterial);

        SetMatrix(pObject->GetModelMatrixPtr());

        SetVertexBuffer(pObject->GetVertexBuffer());

        DrawCurrentMaterial(eMaterialRenderMode_Diffuse, pObject);
    }

    SetDepthTestFunc(eDepthTestFunc_LessOrEqual);

    END_RENDER_PASS();
}

//-----------------------------------------------------------------------

void cRendererDeferred::RenderSSAO()
{
    //If not active or loaded, return.
    if(mbSSAOLoaded == false || mpCurrentSettings->mbSSAOActive == false)
    {
        return;
    }

    //If any of the programs fail to compile due to shader limits on older cards then skip instead
    //Otherwise the fixed function pipeline would be used and garbage multiplied onto the color buffer
    if(    mpUnpackDepthProgram == NULL || mpSSAORenderProgram == NULL ||
            mpSSAOBlurProgram[0] == NULL || mpSSAOBlurProgram[1] == NULL)
    {
        return;
    }

    //SSAO reads the G-buffer normals, which the lite G-buffer does not have
    if(mbLiteGBufferActive || GetBufferTexture(1) == NULL)
    {
        static bool bLogged = false;
        if(bLogged == false)
        {
            Log(" SSAO skipped: the lite G-buffer has no normals\n");
            bLogged = true;
        }
        return;
    }

    //Check so any box lights are to be rendered, else return
    if(mSSAOType == eDeferredSSAO_InBoxLight)
    {
        if(    mvSortedLights[eDeferredLightList_Box_StencilFront_RenderBack].empty() &&
                mvSortedLights[eDeferredLightList_Box_RenderBack].empty())
        {
            return;
        }
    }

    START_RENDER_PASS(SSAO);

    //////////////////////////////
    // Set up variables
    cVector3f vQuadPos = cVector3f(mfFarLeft, mfFarBottom, -mfFarPlane);
    cVector2f vQuadSize = cVector2f(mfFarRight * 2, mfFarTop * 2);

    iTexture *pGBufferDepthTexture = GetBufferTexture(2);

    cVector2f vGBufferDepthSize = cVector2f((float)pGBufferDepthTexture->GetWidth(), (float)pGBufferDepthTexture->GetHeight());
    cVector2f vSSAOSize = cVector2f((float)mpSSAOTexture->GetWidth(), (float)mpSSAOTexture->GetHeight());

    //////////////////////////////
    // Set up render states
    SetChannelMode(eMaterialChannelMode_RGBA);
    SetTextureRange(NULL, 1);
    SetAlphaMode(eMaterialAlphaMode_Solid);
    SetBlendMode(eMaterialBlendMode_None);
    SetDepthWrite(false);
    SetDepthTest(false);

    SetVertexBuffer(NULL);

    SetFlatProjectionMinMax(cVector3f(mfFarLeft, mfFarBottom, -mfFarPlane * 1.5f), cVector3f(mfFarRight, mfFarTop, mfFarPlane * 1.5f));


    //////////////////////////////
    // Render linear depth
    SetFrameBuffer(mpLinearDepthBuffer);

    if(mGBufferType == eDeferredGBuffer_64Bit)
    {
        if(mpUnpackDepthProgram)
        {
            mpUnpackDepthProgram->SetFloat(kVar_afNegInvFarPlane, -1.0f / mfFarPlane);
        }
    }
    SetProgram(mpUnpackDepthProgram);
    SetTexture(0, pGBufferDepthTexture);    //Set G-buffer depth texture

    DrawQuad(vQuadPos, vQuadSize, 0, vGBufferDepthSize, true);


    //////////////////////////////
    // Render SSAO
    SetFrameBuffer(mpSSAOBuffer);
    SetTexture(0, mpLinearDepthTexture);
    SetTexture(1, mpSSAOScatterDisk);
    SetTexture(2, GetBufferTexture(1));    //G-buffer normals


    if(mpSSAORenderProgram)
    {
        //mfFarTop is the negative (lower) y and mfFarBottom the positive one. Rows of the
        //textures start at the bottom of the screen, so they start at mfFarTop.
        mpSSAORenderProgram->SetVec4f(kVar_avFarPlaneRect, mfFarLeft, mfFarTop, mfFarRight - mfFarLeft, mfFarBottom - mfFarTop);
        mpSSAORenderProgram->SetVec2f(kVar_avNormalCoordMul, vGBufferDepthSize.x / vSSAOSize.x, vGBufferDepthSize.y / vSSAOSize.y);
        mpSSAORenderProgram->SetFloat(kVar_afFarPlane, mfFarPlane);
        mpSSAORenderProgram->SetFloat(kVar_afScatterLengthMul, mfSSAOScatterLengthMul);
        mpSSAORenderProgram->SetVec2f(kVar_avScatterLengthLimits, mfSSAOScatterLengthMin, mfSSAOScatterLengthMax);
        mpSSAORenderProgram->SetVec2f(kVar_avScreenSize, vSSAOSize);
        mpSSAORenderProgram->SetFloat(kVar_afDepthDiffMul, mfSSAODepthDiffMul);
        mpSSAORenderProgram->SetFloat(kVar_afSkipEdgeLimit, mfSSAOSkipEdgeLimit);
    }

    SetProgram(mpSSAORenderProgram);

    DrawQuad(vQuadPos, vQuadSize, 0, vSSAOSize, true);
    SetTexture(2, NULL);


    //////////////////////////////
    // Blur SSAO
    //if(false)
    {
        //Horizontal
        SetFrameBuffer(mpSSAOBlurBuffer);
        SetTexture(0, mpSSAOTexture);
        SetTexture(1, mpLinearDepthTexture);

        if(mpSSAOBlurProgram[0])
        {
            mpSSAOBlurProgram[0]->SetFloat(kVar_afFarPlane, mfFarPlane);
        }
        SetProgram(mpSSAOBlurProgram[0]);
        DrawQuad(vQuadPos, vQuadSize, 0, vSSAOSize, true);

        //Vertical
        SetFrameBuffer(mpSSAOBuffer);
        SetTexture(0, mpSSAOBlurTexture);
        SetTexture(1, mpLinearDepthTexture);

        if(mpSSAOBlurProgram[1])
        {
            mpSSAOBlurProgram[1]->SetFloat(kVar_afFarPlane, mfFarPlane);
        }
        SetProgram(mpSSAOBlurProgram[1]);
        DrawQuad(vQuadPos, vQuadSize, 0, vSSAOSize, true);
    }


    ///////////////////////////////
    // Debug rendering
    if(false)
    {
        SetAccumulationBuffer();

        SetFlatProjection();
        SetProgram(NULL);

        SetTextureRange(NULL, 1);

        SetTexture(0, mpSSAOTexture);
        DrawQuad(0, 1, 0, vSSAOSize, true);

        SetNormalFrustumProjection();
        END_RENDER_PASS();
        return;
    }

    /////////////////////////////
    // Render SSAO to color if correct mode is set.
    if(mSSAOType == eDeferredSSAO_OnColorBuffer)
    {
        SetChannelMode(eMaterialChannelMode_RGB);
        SetGBuffer(eGBufferComponents_Color);

        SetFlatProjection();

        SetBlendMode(eMaterialBlendMode_Mul);

        //Depth aware upsampling, so objects do not get a dark halo from the background
        if(mpSSAOApplyProgram)
        {
            mpSSAOApplyProgram->SetFloat(kVar_afSizeDiv, vGBufferDepthSize.x / vSSAOSize.x);
            if(mGBufferType == eDeferredGBuffer_64Bit)
            {
                mpSSAOApplyProgram->SetFloat(kVar_afNegInvFarPlane, -1.0f / mfFarPlane);
            }
            SetProgram(mpSSAOApplyProgram);

            SetTexture(0, mpSSAOTexture);
            SetTexture(1, mpLinearDepthTexture);
            SetTexture(2, pGBufferDepthTexture);
        }
        else
        {
            SetProgram(NULL);

            SetTexture(0, mpSSAOTexture);
            SetTexture(1, NULL);
        }

        DrawQuad(0, 1, 0, vSSAOSize, true);
        SetTexture(1, NULL);
        SetTexture(2, NULL);
        SetChannelMode(eMaterialChannelMode_RGBA);
    }

    /////////////////////////////
    // Set render states back to normal
    SetNormalFrustumProjection();

    END_RENDER_PASS();
}

//-----------------------------------------------------------------------

//Ground color of box lights without their own, when ambient shading is on (times the light color)
#define kfAmbientShadingGroundMul    0.6f

//Definitions used when rendering lights
#define kLightRadiusMul_High        1.08f
#define kLightRadiusMul_Medium        1.12f
#define kLightRadiusMul_Low            1.2f
#define kMaxStencilBitsUsed            8
#define kStartStencilBit            0

//-----------------------------------------------------------------------

/**
 * Calculates matrices for both rendering shape and the transformation
 * \param a_mtxDestRender This has a scale based on radius and radius mul. The mul is to make sure that the shape covers the while light.
 * \param a_mtxDestTransform A simple view space transform for the light.
 * \param afRadiusMul
 */
static inline void SetupLightMatrix(cMatrixf& a_mtxDestRender, cMatrixf& a_mtxDestTransform, iLight *apLight, cFrustum *apFrustum, float afRadiusMul)
{
    ////////////////////////////
    // Point Light
    if(apLight->GetLightType() == eLightType_Point)
    {
        a_mtxDestRender = cMath::MatrixScale(apLight->GetRadius() * afRadiusMul); //kLightRadiusMul = make sure it encapsulates the light.
        a_mtxDestTransform = cMath::MatrixMul(apFrustum->GetViewMatrix(), apLight->GetWorldMatrix());
        a_mtxDestRender = cMath::MatrixMul(a_mtxDestTransform, a_mtxDestRender);
    }
    ////////////////////////////
    // Spot Light
    else if(apLight->GetLightType() == eLightType_Spot)
    {
        cLightSpot *pLightSpot = static_cast<cLightSpot *>(apLight);

        float fFarHeight = pLightSpot->GetTanHalfFOV() * pLightSpot->GetRadius() * 2.0f;
        //Note: Aspect might be wonky if there is no gobo.
        float fFarWidth = fFarHeight * pLightSpot->GetAspect();

        a_mtxDestRender = cMath::MatrixScale(cVector3f(fFarWidth, fFarHeight, apLight->GetRadius()) ); //x and y = "far plane", z = radius
        a_mtxDestTransform = cMath::MatrixMul(apFrustum->GetViewMatrix(), apLight->GetWorldMatrix());
        a_mtxDestRender = cMath::MatrixMul(a_mtxDestTransform, a_mtxDestRender);
    }
}

//-----------------------------------------------------------------------

cColor cRendererDeferred::GetLightRenderColor(iLight *apLight)
{
    cColor col = apLight->GetDiffuseColor();
    if(mbLightColorGrade)
    {
        //colour^0.625 (sign kept, Amnesia uses negative lights to darken)
        float *pCh[3] = {&col.r, &col.g, &col.b};
        for(int i = 0; i < 3; ++i)
        {
            float fX = *pCh[i];
            *pCh[i] = fX < 0 ? -powf(-fX, 0.625f) : powf(fX, 0.625f);
        }
    }
    return col;
}

//-----------------------------------------------------------------------

void cRendererDeferred::SetupLightProgramVariables(    iGpuProgram *apProgram, cDeferredLight* apLightData)
{
    iLight *pLight = apLightData->mpLight;

    if(apProgram == NULL)
    {
        return;
    }

    ///////////////////////
    // General variables
    apProgram->SetVec3f(kVar_avLightPos, apLightData->m_mtxViewSpaceRender.GetTranslation());
    apProgram->SetColor4f(kVar_avLightColor, GetLightRenderColor(pLight));
    apProgram->SetFloat(kVar_afFalloff, pLight->GetFalloff());
    apProgram->SetFloat(kVar_afInvLightRadius, 1.0f / pLight->GetRadius());

    ////////////////////////
    // Point light specific
    if(pLight->GetLightType() == eLightType_Point)
    {
        if(pLight->GetGoboTexture())
        {
            cMatrixf mtxFinal = cMath::MatrixMul(pLight->GetWorldMatrix(), m_mtxInvView);
            apProgram->SetMatrixf(kVar_a_mtxInvViewRotation, mtxFinal.GetRotation());
        }
    }
    ////////////////////////
    // Spot light specific
    else if(pLight->GetLightType() == eLightType_Spot)
    {
        cLightSpot *pLightSpot = static_cast<cLightSpot *>(pLight);

        //Calculate and set the forward vector
        cVector3f vForward = cVector3f(0, 0, 1);
        vForward = cMath::MatrixMul3x3(apLightData->m_mtxViewSpaceTransform, vForward);
        apProgram->SetVec3f(kVar_avLightForward, vForward);

        //Get the already calculated cosine of fov
        apProgram->SetFloat(kVar_afOneMinusCosHalfSpotFOV,  1 - pLightSpot->GetCosHalfFOV());

        //If a shadow, set up shadow variables and then clear shadow map
        if(apLightData->mpShadowTexture)
        {
            cVector2f vInvShadowMapSize(1.0f / (float)apLightData->mpShadowTexture->GetWidth(),
                                        1.0f / (float)apLightData->mpShadowTexture->GetHeight());

            if(mpShadowJitterTexture)
            {
                apProgram->SetVec2f(kVar_avShadowMapOffsetMul, vInvShadowMapSize * pLight->GetShadowMapBlurAmount());
            }
            else if(mShadowMapQuality != eShadowMapQuality_Low && mShadowFilter == eDeferredShadowFilter_Grid)
            {
                apProgram->SetVec2f(kVar_avShadowMapSize, (float)apLightData->mpShadowTexture->GetWidth(),
                                    (float)apLightData->mpShadowTexture->GetHeight());
            }

            apLightData->mpShadowTexture = NULL;
        }

        if(pLight->GetGoboTexture() || apLightData->mbCastShadows)
        {
            cMatrixf mtxFinal = cMath::MatrixMul(pLightSpot->GetViewProjMatrix(), m_mtxInvView);
            apProgram->SetMatrixf(kVar_a_mtxSpotViewProj, mtxFinal);
        }
    }

    if(ShowLightComplexity())
    {
        apProgram->SetFloat(kVar_afComplexity, GetLightComplexity(apLightData));
    }
}

float cRendererDeferred::GetLightComplexity(cDeferredLight* apLightData)
{
    float fComplexity = 8.0f;

    if(apLightData->mpQuery)
    {
        fComplexity += 3.0f;
    }
    if(apLightData->mbCastShadows)
    {
        ///////////////
        // Add complexity for every shadow caster
        float fMul = 1.0f;

        switch(apLightData->mShadowResolution)
        {
        case eShadowMapResolution_Low:
            fMul = 0.5f;
            break;
        case eShadowMapResolution_Medium:
            fMul = 1.0f;
            break;
        case eShadowMapResolution_High:
            fMul = 1.5f;
            break;
        case eShadowMapResolution_Ultra:
            fMul = 2.0f;
            break;
        }

        if(apLightData->mpLight->GetShadowCastersAffected() == eObjectVariabilityFlag_Static)
        {
            fMul *= 0.25f;
        }

        fComplexity += (fMul * apLightData->mlShadowCasterNum);
    }

    return fComplexity * 0.4f / 128.0f;
}

//-----------------------------------------------------------------------

#ifdef kDebug_RenderLightData

#define RenderSingleLightDebug() \
            SetStencilActive(false); SetProgram(NULL);SetTextureRange(NULL,0); mpLowLevelGraphics->SetColor(cColor(0.25,0,0,0));\
            DrawCurrent();\
            mpLowLevelGraphics->SetColor(cColor(1,1)); for(int i=0; i<mlNumOfGBufferTextures; ++i) SetTexture(i, mpGBufferTexture[i]); SetStencilActive(true);
#else
#define RenderSingleLightDebug()
#endif

//-----------------------------------------------------------------------

iGpuProgram *cRendererDeferred::SetupProgramAndTextures(cDeferredLight* apLightData, tFlag alExtraFlags)
{
    iLight *pLight = apLightData->mpLight;
    eLightType lightType = pLight->GetLightType();

    /////////////////////////
    //Flag setup
    tFlag lFlags = alExtraFlags;
    if(pLight->GetDiffuseColor().a > 0 && mbLightSpecularEnabled)
    {
        lFlags |= eFeature_Light_Specular;
    }

    //The lite light shader only supports gobos on spotlights (and not at all if it is an old
    //file or failed the self-test). Otherwise pretend there is no gobo.
    iTexture *pGoboTexture = pLight->GetGoboTexture();
    if(mbLiteLightShader && (mbLiteLightGobo == false || lightType != eLightType_Spot))
    {
        pGoboTexture = NULL;
    }
    if(pGoboTexture)
    {
        lFlags |= eFeature_Light_Gobo;
    }

    //Spotlight specifics
    if(lightType == eLightType_Spot)
    {
        lFlags |= eFeature_Light_SpotLight;
        if(lFlags & eFeature_Light_LightShapes)
        {
            lFlags |= eFeature_Light_DivideInFrag;
        }

        //Only spot lights can cast shadows (for now)
        if(apLightData->mbCastShadows && apLightData->mpShadowTexture)
        {
            lFlags |= eFeature_Light_ShadowMap;
        }
    }

    if(ShowLightComplexity())
    {
        lFlags |= eFeature_Light_DebugComplexity;
    }

    /////////////////////////
    //Program
    iGpuProgram *pProgram = mpProgramManager->GenerateProgram(eDefferredProgramMode_Lights, lFlags);
    SetProgram(pProgram);
    if(pProgram)
    {
        pProgram->SetFloat(kVar_afNegFarPlane, -mpCurrentFrustum->GetFarPlane());
        if(mbHardwareDepthActive)
        {
            pProgram->SetVec4f(kVar_avDepthUnproject, mvDepthUnproject[0], mvDepthUnproject[1], mvDepthUnproject[2], mvDepthUnproject[3]);
        }
    }

    /////////////////////////
    //Textures
    SetTexture(4, pLight->GetFalloffMap());

    if(pGoboTexture)
    {
        SetTexture(5, pGoboTexture);
    }

    ////////////////////////
    // Point light specific
    if(lightType == eLightType_Point)
    {

    }
    ////////////////////////
    // Spot light specific
    else if(lightType == eLightType_Spot)
    {
        cLightSpot *pLightSpot = static_cast<cLightSpot *>(pLight);

        //Shadow stuff
        if(apLightData->mpShadowTexture)
        {
            SetTexture(6, apLightData->mpShadowTexture);

            if(mpShadowJitterTexture)
            {
                SetTexture(7, mpShadowJitterTexture);
            }
        }

        //Spot fall off
        if(pGoboTexture == NULL)
        {
            SetTexture(5, pLightSpot->GetSpotFalloffMap());
        }

    }

    return pProgram;
}

//-----------------------------------------------------------------------

void cRendererDeferred::RenderLightShadowMap(cDeferredLight* apLightData)
{
    //Setup render states
    SetDepthTestFunc(eDepthTestFunc_LessOrEqual);

    int lDrawCalls = mlDrawCalls;

    //Render shadow map and set used shadow texture to data.
    iLight *pLight = apLightData->mpLight;
    eShadowMapResolution shadowMapRes = apLightData->mShadowResolution;

    cShadowMapData *pShadowData = GetShadowMapData(shadowMapRes, pLight);
    apLightData->mpShadowTexture = pShadowData->mpTexture;

    if(ShadowMapNeedsUpdate(pLight, pShadowData))
    {
        RenderShadowMap(pLight, pShadowData->mpBuffer);

        //Reset to previous frame buffer
        SetAccumulationBuffer();

        apLightData->mlShadowCasterNum = (mlDrawCalls - lDrawCalls);
        pShadowData->mlShadowCasterNum = (mlDrawCalls - lDrawCalls);
    }
    else
    {
        apLightData->mlShadowCasterNum = pShadowData->mlShadowCasterNum;
    }

    //Set back G-buffer textures
    for(int i = 0; i < mlNumOfGBufferTextures; ++i)
    {
        //Lite G-buffer has no normals texture. Some ATI drivers sample wrong when a unit
        //below a used one is empty, so keep depth bound there too.
        iTexture *pTexture = GetBufferTexture(i);
        SetTexture(i, pTexture ? pTexture : GetBufferTexture(2));
    }

    //Reset render states
    SetDepthTestFunc(eDepthTestFunc_GreaterOrEqual);

    SetDepthWrite(false);
    SetChannelMode(eMaterialChannelMode_RGBA);
    SetBlendMode(eMaterialBlendMode_Add);
    SetAlphaMode(eMaterialAlphaMode_Solid);

}

//-----------------------------------------------------------------------


iVertexBuffer *cRendererDeferred::GetLightShape(iLight *apLight, eDeferredShapeQuality aQuality)
{
    ///////////////////
    //Point Light
    if(apLight->GetLightType() == eLightType_Point)
    {
        return mpShapeSphere[aQuality];
    }
    ///////////////////
    // Spot Light
    else if(apLight->GetLightType() == eLightType_Spot)
    {
        return mpShapePyramid;
    }

    return NULL;
}

//-----------------------------------------------------------------------

static bool SortFunc_Box(const cDeferredLight* apLightDataA, const cDeferredLight* apLightDataB)
{
    iLight *pLightA = apLightDataA->mpLight;
    iLight *pLightB = apLightDataB->mpLight;

    cLightBox *pBoxLightA = static_cast<cLightBox *>(pLightA);
    cLightBox *pBoxLightB = static_cast<cLightBox *>(pLightB);

    if(pBoxLightA->GetBoxLightPrio() != pBoxLightB->GetBoxLightPrio())
    {
        return pBoxLightA->GetBoxLightPrio() < pBoxLightB->GetBoxLightPrio();
    }

    //////////////////////////
    //Pointer
    return pLightA < pLightB;
}

//-----------------------------------------------------------------------

static bool SortFunc_Default(const cDeferredLight* apLightDataA, const cDeferredLight* apLightDataB)
{
    iLight *pLightA = apLightDataA->mpLight;
    iLight *pLightB = apLightDataB->mpLight;

    //////////////////////////
    //Type
    if(pLightA->GetLightType() != pLightB->GetLightType())
    {
        return pLightA->GetLightType() < pLightB->GetLightType();
    }

    //////////////////////////
    //Specular
    int lHasSpecularA = pLightA->GetDiffuseColor().a > 0 ? 1 : 0;
    int lHasSpecularB = pLightB->GetDiffuseColor().a > 0 ? 1 : 0;
    if(lHasSpecularA != lHasSpecularB)
    {
        return lHasSpecularA < lHasSpecularB;
    }

    ////////////////////////////////
    // Point inside near plane
    if(pLightA->GetLightType() == eLightType_Point)
    {
        return apLightDataA->mbInsideNearPlane < apLightDataB->mbInsideNearPlane;
    }

    //////////////////////////
    //Gobo
    if(pLightA->GetGoboTexture() != pLightB->GetGoboTexture())
    {
        return pLightA->GetGoboTexture() < pLightB->GetGoboTexture();
    }

    //////////////////////////
    //Attenuation
    if(pLightA->GetFalloffMap() != pLightB->GetFalloffMap())
    {
        return pLightA->GetFalloffMap() < pLightB->GetFalloffMap();
    }

    //////////////////////////
    //Spot falloff
    if(pLightA->GetLightType() == eLightType_Spot)
    {
        cLightSpot *pLightSpotA = static_cast<cLightSpot *>(pLightA);
        cLightSpot *pLightSpotB = static_cast<cLightSpot *>(pLightB);

        if(pLightSpotA->GetSpotFalloffMap() != pLightSpotB->GetSpotFalloffMap())
        {
            return pLightSpotA->GetSpotFalloffMap() < pLightSpotB->GetSpotFalloffMap();
        }
    }

    //////////////////////////
    //Pointer
    return pLightA < pLightB;
}

//-----------------------------------------------------------------------

typedef bool (*tSortDeferredLightFunc)(const cDeferredLight* apLightDataA, const cDeferredLight* apLightDataB);

static tSortDeferredLightFunc vLightSortFunctions[eDeferredLightList_LastEnum] = {    SortFunc_Default,
                                                                                      SortFunc_Default,
                                                                                      SortFunc_Default,

                                                                                      SortFunc_Default, //<- Batches, not used!

                                                                                      SortFunc_Box,
                                                                                      SortFunc_Box
                                                                                 };

//-----------------------------------------------------------------------

void cRendererDeferred::SetupLightsAndRenderQueries()
{
    //////////////////////////
    // Check query results from last frame and clear list.
    tLightSet setPrevVisibleLights;
    if(mbOcclusionTestLargeLights)
    {
        for(size_t i = 0; i < mpCurrentSettings->mvLightOcclusionPairs.size(); ++i)
        {
            cLightOcclusionPair &loPair = mpCurrentSettings->mvLightOcclusionPairs[i];

            if(loPair.mlSampleResults > mpCurrentSettings->mlSampleVisiblilityLimit)
            {
                setPrevVisibleLights.insert(loPair.mpLight);
            }
        }

        mpCurrentSettings->mvLightOcclusionPairs.resize(0);
    }


    //////////////////////////
    // Clear light list
    STLDeleteAll_NoClear(mvTempDeferredLights);
    mvTempDeferredLights.resize(0);

    ////////////////////////////////
    // Set up variables
    float fScreenArea = (float)(mvRenderTargetSize.x * mvRenderTargetSize.y);

    mlMinLargeLightArea =    (int)(mfMinLargeLightNormalizedArea * fScreenArea);

    ///////////////////////////////
    //Set up render states
    SetDepthTest(true);
    SetDepthWrite(false);
    SetBlendMode(eMaterialBlendMode_None);
    SetAlphaMode(eMaterialAlphaMode_Solid);
    SetChannelMode(eMaterialChannelMode_None);

    SetTextureRange(NULL, 0);
    SetProgram(mpDepthOnlyProgram);

    ///////////////////////////////
    //Iterate all lights in render list
    for(int i = 0; i < mpCurrentRenderList->GetLightNum(); ++i)
    {
        cDeferredLight* pLightData = hplNew( cDeferredLight, () );
        iLight* pLight = mpCurrentRenderList->GetLight(i);
        eLightType lightType = pLight->GetLightType();

        pLightData->mpLight = pLight;
        pLightData->mpQuery = NULL;

        ////////////////////////////////
        //Add to light list used later when rendering.
        mvTempDeferredLights.push_back(pLightData);

        ////////////////////////////
        // Skip box lights
        if(lightType == eLightType_Box)
        {
            continue;
        }

        ////////////////////////
        //Check if near plane is inside light volume

        //Point
        if(lightType == eLightType_Point)
        {
            pLightData->mbInsideNearPlane = mpCurrentFrustum->CheckSphereNearPlaneIntersection(    pLight->GetWorldPosition(),
                                            pLight->GetRadius() * kLightRadiusMul_Low);
        }
        //Spot
        else if(lightType == eLightType_Spot)
        {
            cLightSpot *pLightSpot = static_cast<cLightSpot *>(pLight);
            pLightData->mbInsideNearPlane = mpCurrentFrustum->CheckFrustumNearPlaneIntersection(pLightSpot->GetFrustum());
        }

        ////////////////////////////////////
        // Setup Light matrix
        SetupLightMatrix(    pLightData->m_mtxViewSpaceRender, pLightData->m_mtxViewSpaceTransform,
                             pLight, mpCurrentFrustum, kLightRadiusMul_Medium);


        ////////////////////////
        //Calculate screen clip rect and area

        //Point
        if(lightType == eLightType_Point)
        {
            pLightData->mClipRect = cMath::GetClipRectFromSphere(pLightData->m_mtxViewSpaceRender.GetTranslation(), pLight->GetRadius(),
                                    mpCurrentFrustum, mvRenderTargetSize,
                                    true, mfScissorLastTanHalfFov);
        }
        //Spot
        else if(lightType == eLightType_Spot)
        {
            cMath::GetClipRectFromBV(    pLightData->mClipRect, *pLight->GetBoundingVolume(), mpCurrentFrustum,
                                         mvScreenSize, mfScissorLastTanHalfFov);
        }
        pLightData->mlArea = pLightData->mClipRect.w * pLightData->mClipRect.h;

        ///////////////////////////
        // Setup Shadow casting variables
        if(lightType == eLightType_Spot && pLight->GetCastShadows()  && mpCurrentSettings->mbRenderShadows &&
           mbLightShadowsDisabled == false)
        {
            cLightSpot *pLightSpot = static_cast<cLightSpot *>(pLight);

            ////////////////////////
            //Inside near plane, use max resolution
            if(pLightData->mbInsideNearPlane)
            {
                pLightData->mbCastShadows = true;
                pLightData->mShadowResolution = GetShadowMapResolution(pLight->GetShadowMapResolution(), mpCurrentSettings->mMaxShadowMapResolution);
            }
            ////////////////////////
            //Outside near plane, calculate distance and chose resolution
            else
            {
                cVector3f vIntersection = pLightSpot->GetFrustum()->GetOrigin();
                pLightSpot->GetFrustum()->CheckLineIntersection(mpCurrentFrustum->GetOrigin(), pLight->GetBoundingVolume()->GetWorldCenter(), vIntersection);

                float fDistToLight = cMath::Vector3Dist(mpCurrentFrustum->GetOrigin(), vIntersection);

                pLightData->mbCastShadows = true;
                pLightData->mShadowResolution = GetShadowMapResolution(pLight->GetShadowMapResolution(), mpCurrentSettings->mMaxShadowMapResolution);

                ///////////////////////
                //Skip shadow
                if(fDistToLight > mfShadowDistanceNone)
                {
                    pLightData->mbCastShadows = false;
                }
                ///////////////////////
                //Use Low
                else if(fDistToLight > mfShadowDistanceLow)
                {
                    // Just drop to low here!
                    if(pLightData->mShadowResolution == eShadowMapResolution_Low)
                    {
                        pLightData->mbCastShadows = false;
                    }
                    pLightData->mShadowResolution = eShadowMapResolution_Low;
                }
                ///////////////////////
                //Use Medium
                else if(fDistToLight > mfShadowDistanceMedium)
                {
                    // Both ultra and high should step down to medium...
                    if(pLightData->mShadowResolution == eShadowMapResolution_Ultra || pLightData->mShadowResolution == eShadowMapResolution_High)
                    {
                        pLightData->mShadowResolution = eShadowMapResolution_Medium;
                    }
                    else
                    {
                        pLightData->mShadowResolution = eShadowMapResolution_Low;
                    }
                }
                ///////////////////////
                //Use High
                else if(fDistToLight > mfShadowDistanceHigh)
                {
                    if(pLightData->mShadowResolution == eShadowMapResolution_Ultra)
                    {
                        pLightData->mShadowResolution = eShadowMapResolution_High;
                    }
                    else if(pLightData->mShadowResolution == eShadowMapResolution_High)
                    {
                        pLightData->mShadowResolution = eShadowMapResolution_Medium;
                    }
                    else
                    {
                        pLightData->mShadowResolution = eShadowMapResolution_Low;
                    }
                }
            }

        }


        ///////////////////////////
        // Render Query

        //If not doing occlusion testing on large light, might as well just skip here
        if(mbOcclusionTestLargeLights == false || mpCurrentSettings->mbUseOcclusionCulling == false)
        {
            continue;
        }

        // If inside near plane or too small on screen skip queries
        if(pLightData->mbInsideNearPlane || pLightData->mlArea < mlMinLargeLightArea)
        {
            continue;
        }


        ///////////////////////////
        // Only check if light was invisible last frame
        if(STLObjectExists(setPrevVisibleLights, pLight))
        {
            continue;
        }

        ////////////////////////////////
        //Render light shape and make a query
        pLightData->mpQuery = GetOcclusionQuery();

        //Model matrix
        SetModelViewMatrix( pLightData->m_mtxViewSpaceRender );

        //Vertex buffer
        SetVertexBuffer(GetLightShape(pLight, eDeferredShapeQuality_Medium));

        //Draw and do query
        pLightData->mpQuery->Begin();
        DrawCurrent();
        pLightData->mpQuery->End();
    }

    if(mbOcclusionTestLargeLights)
    {
        mpLowLevelGraphics->FlushRendering();
    }
}


//-----------------------------------------------------------------------

void cRendererDeferred::InitLightRendering()
{
    /////////////////////////////////
    // Get the inverse view matrix
    m_mtxInvView = cMath::MatrixInverse(mpCurrentFrustum->GetViewMatrix());


    //////////////////////////////
    //Setup quad vertex buffers
    if(mfLastFrustumFOV != mpCurrentFrustum->GetFOV() || mfLastFrustumFarPlane != mfFarPlane)
    {
        UpdateqQuadVertexPosition(    mpFullscreenLightQuad,
                                      cVector3f(mfFarLeft, mfFarBottom, -mfFarPlane), cVector2f(mfFarRight * 2, mfFarTop * 2),
                                      true);
    }

    //////////////////////////////
    //Setup misc variables
    mbStencilNeedClearing = false;

    //////////////////////////////
    //Clear lists
    for(int i = 0; i < eDeferredLightList_LastEnum; ++i)
    {
        mvSortedLights[i].resize(0); //No clear, keep array size data, no need to delete, same pointer in temp list
    }


    //////////////////////////////
    //Fill lists
    mpCurrentSettings->mlNumberOfLightsRendered = 0;
    for(size_t i = 0; i < mvTempDeferredLights.size(); ++i)
    {
        cDeferredLight* pLightData =  mvTempDeferredLights[i];
        iLight* pLight = pLightData->mpLight;
        eLightType lightType = pLight->GetLightType();

        ////////////////////////
        //If box, we have special case...
        if(lightType == eLightType_Box)
        {
            cLightBox *pLightBox = static_cast<cLightBox *>(pLight);

            //Set up matrix
            pLightData->m_mtxViewSpaceRender = cMath::MatrixScale(pLightBox->GetSize());
            pLightData->m_mtxViewSpaceRender.SetTranslation(pLightBox->GetWorldPosition());
            pLightData->m_mtxViewSpaceRender = cMath::MatrixMul(mpCurrentFrustum->GetViewMatrix(), pLightData->m_mtxViewSpaceRender);

            mpCurrentSettings->mlNumberOfLightsRendered++;

            //Check if near plane is inside box. If so only render back
            pLightData->mbClipInShader = false;
            if( mpCurrentFrustum->CheckBVNearPlaneIntersection(pLight->GetBoundingVolume()) )
            {
                mvSortedLights[eDeferredLightList_Box_RenderBack].push_back(pLightData);
            }
            else if(mbStencilAvailable)
            {
                mvSortedLights[eDeferredLightList_Box_StencilFront_RenderBack].push_back(pLightData);
            }
            else
            {
                pLightData->mbClipInShader = true;
                mvSortedLights[eDeferredLightList_Box_RenderBack].push_back(pLightData);
            }

            continue;
        }

        ////////////////////////
        // Test if query has any samples.
        //  Only check if the query is done, else skip so we do not have a stop-and-wait.
        iOcclusionQuery *pQuery = pLightData->mpQuery;
        if(pQuery)
        {
            bool bLightInvisible = false;
            if(pQuery->FetchResults())
            {
                int lSampleCount = pQuery->GetSampleCount();
                if(lSampleCount <= mpCurrentSettings->mlSampleVisiblilityLimit)
                {
                    bLightInvisible = true;
                }

                if(mbLog)
                {
                    Log(" Fetching query for light '%s'/%d. Have %d samples. Visible: %d\n", pLight->GetName().c_str(), pLight, lSampleCount, !bLightInvisible);
                }
            }

            ReleaseOcclusionQuery(pQuery);
            pLightData->mpQuery = NULL;

            if(bLightInvisible)
            {
                continue;
            }
        }

        mpCurrentSettings->mlNumberOfLightsRendered++;

        ////////////////////////
        //Check what list to put light in
        pLightData->mbRenderFront = false;
        if(mbStencilAvailable == false)
        {
            //One pass per light, with the depth test as the only limit:
            // - camera inside the volume: back faces, shades what is in front of them.
            // - camera outside: front faces, shades what is behind them, so a light hidden behind
            //   a wall is rejected by the depth test and costs nothing.
            //Pixels shaded outside the volume get no light (attenuation / frustum clip in the shader).
            pLightData->mbRenderFront = pLightData->mbInsideNearPlane == false;
            mvSortedLights[eDeferredLightList_RenderBack].push_back(pLightData);
        }
        else if(pLightData->mbInsideNearPlane)
        {
            if(lightType == eLightType_Point)
            {
                //mvSortedLights[eDeferredLightList_StencilBack_ScreenQuad].push_back(lightData);
                mvSortedLights[eDeferredLightList_RenderBack].push_back(pLightData);
            }
            else
            {
                mvSortedLights[eDeferredLightList_RenderBack].push_back(pLightData);
            }
        }
        else
        {
            if(lightType == eLightType_Point)
            {
                if(pLightData->mlArea >= mlMinLargeLightArea)
                {
                    mvSortedLights[eDeferredLightList_StencilFront_RenderBack].push_back(pLightData);
                }
                else
                {
                    mvSortedLights[eDeferredLightList_RenderBack].push_back(pLightData);
                }
            }
            //Always do double passes for spotlights as they need to will get artefacts otherwise...
            //(At least with gobos)l
            else if(lightType == eLightType_Spot)
            {
                //mvSortedLights[eDeferredLightList_StencilBack_ScreenQuad].push_back(pLightData);
                mvSortedLights[eDeferredLightList_StencilFront_RenderBack].push_back(pLightData);
            }



            //Skip batching for now, only speed boosts when having many small lights
            //Add later when proper test scenes exist.
            //mvSortedLights[eDeferredLightList_Batches].push_back(lightData);
        }
    }

    //Log("Near lights: %d\n",mvSortedLights[eDeferredLightList_StencilBack_ScreenQuad].size());
    //Log("Large lights: %d\n",mvSortedLights[eDeferredLightList_StencilFront_RenderBack].size());
    //Log("Default lights: %d\n",mvSortedLights[eDeferredLightList_RenderBack].size());

    if(mbLiteLightShader && mbMergeInsideLights && mlMergedLightVersion >= 0 && ShowLightComplexity() == false)
    {
        MergeInsideLights();
    }

    //////////////////////////////
    //Sort lists
    for(int i = 0; i < eDeferredLightList_LastEnum; ++i)
    {
        if(mvSortedLights[i].size() > 0)
        {
            std::sort(mvSortedLights[i].begin(), mvSortedLights[i].end(), vLightSortFunctions[i]);
        }
    }

}


//-----------------------------------------------------------------------

static const tString gsProfileEmpty = "";

//Name used for a light in the frame profile, only built when needed.
static tString GetLightProfileName(cDeferredLight *apLightData)
{
    iLight *pLight = apLightData->mpLight;
    tString sName = pLight->GetName();
    switch(pLight->GetLightType())
    {
    case eLightType_Point:
        sName += " [point";
        break;
    case eLightType_Spot:
        sName += " [spot";
        break;
    case eLightType_Box:
        sName += " [box";
        break;
    default:
        sName += " [";
        break;
    }
    if(pLight->GetGoboTexture())
    {
        sName += ",gobo";
    }
    if(apLightData->mbCastShadows)
    {
        sName += ",shadow";
    }
    if(apLightData->mbInsideNearPlane)
    {
        sName += ",inside";
    }
    return sName + "]";
}

#define PROFILE_LIGHT(apLightData) \
    HPL_PROFILE_ITEM(eFrameProfilerItem_Light, (cFrameProfiler::InSyncedWindow() || cFrameProfiler::IsTraceActive()) ? GetLightProfileName(apLightData) : gsProfileEmpty)

//-----------------------------------------------------------------------

void cRendererDeferred::RenderLights_StencilBack_ScreenQuad()
{
    if(mvSortedLights[eDeferredLightList_StencilBack_ScreenQuad].empty())
    {
        return;
    }
    if(mbLog)
    {
        Log("---\nRendering Lights StencilBack_ScreenQuad Begin\n");
    }

    //Check if stencil is dirty
    if(mbStencilNeedClearing)
    {
        ClearFrameBuffer(eClearFrameBufferFlag_Stencil, true);
        mbStencilNeedClearing = false;
    }

    if(mbDepthCullLights)
    {
        SetStencilActive(true);
    }

    ///////////////////////
    // Render Inside Near Plane Lights
    int lNumOfNearPlaneLights = (int)mvSortedLights[eDeferredLightList_StencilBack_ScreenQuad].size();
    int lStartLight = 0;
    while(lNumOfNearPlaneLights > 0)
    {
        //cVector2l vMinClip(10000,10000);
        //cVector2l vMaxClip(-1000,-10000);

        int lIterations;
        if(lNumOfNearPlaneLights > kMaxStencilBitsUsed)
        {
            lIterations = kMaxStencilBitsUsed;
        }
        else
        {
            lIterations = lNumOfNearPlaneLights;
        }

        lNumOfNearPlaneLights -= lIterations;

        /////////////////////////////
        //Render stencil
        if(mbDepthCullLights)
        {
            SetDepthTest(true);
        }
        else
        {
            SetDepthTest(false);
        }
        SetChannelMode(eMaterialChannelMode_None);
        SetStencil(eStencilFunc_Always, 0xFF, 0xFF, eStencilOp_Keep, eStencilOp_Keep, eStencilOp_Replace);
        for(int i = 0; i < lIterations; ++i)
        {
            cDeferredLight* pLightData = mvSortedLights[eDeferredLightList_StencilBack_ScreenQuad][lStartLight + i];
            iLight *pLight = pLightData->mpLight;
            if(mbLog)
            {
                Log(" Stencil light: '%s' / %d\n", pLight->GetName().c_str(), pLight);
            }

            //Stencil
            SetStencilWriteMask(cMath::GetFlagBit(kStartStencilBit + i));

            //Set up textures
            SetTexture(5, NULL);

            //Set up matrix
            //SetupLightMatrix(m_mtxTempLight,pLight, mpCurrentFrustum);
            SetModelViewMatrix(pLightData->m_mtxViewSpaceRender);

            //Set vertex buffer
            SetVertexBuffer(GetLightShape(pLight, eDeferredShapeQuality_Medium));

            //Set program
            SetProgram(mpLightStencilProgram);

            DrawCurrent();
        }

        /////////////////////////////
        //Render lights as quads
        SetDepthTest(false);
        SetChannelMode(eMaterialChannelMode_RGBA);
        SetFlatProjectionMinMax(cVector3f(mfFarLeft, mfFarBottom, -mfFarPlane * 1.5f), cVector3f(mfFarRight, mfFarTop, mfFarPlane * 1.5f));
        SetCullMode(eCullMode_CounterClockwise);

        SetStencilWriteMask(0xFF);

        for(int i = 0; i < lIterations; ++i)
        {
            cDeferredLight* pLightData = mvSortedLights[eDeferredLightList_StencilBack_ScreenQuad][lStartLight + i];
            iLight *pLight = pLightData->mpLight;

            //////////////////
            // Render shadow (if light is caster)
            if(pLightData->mbCastShadows && SetupShadowMapRendering(pLight))
            {
                if(mbDepthCullLights)
                {
                    SetStencilActive(false);
                    SetDepthTest(true);
                }
                else
                {
                    SetDepthTest(false);
                }

                //Render shadow map
                RenderLightShadowMap(pLightData);

                if(mbDepthCullLights)
                {
                    SetDepthTest(false);
                    SetStencilActive(true);
                }
                else
                {
                    SetDepthTest(false);
                }

                SetFlatProjectionMinMax(cVector3f(mfFarLeft, mfFarBottom, -mfFarPlane * 1.5f), cVector3f(mfFarRight, mfFarTop, mfFarPlane * 1.5f));
            }

            //////////////////
            // Render light
            if(mbLog)
            {
                Log(" Rendering light: '%s' / %d\n", pLight->GetName().c_str(), pLight);
            }

            //Stencil
            SetStencil(    eStencilFunc_Equal, 0xFF, cMath::GetFlagBit(kStartStencilBit + i),
                           eStencilOp_Keep, eStencilOp_Keep, eStencilOp_Keep);

            //Set vertex buffer
            SetVertexBuffer(mpFullscreenLightQuad);

            // Set up clip
            SetScissorRect(pLightData->mClipRect, true);

            //Debug data
            RenderSingleLightDebug();

            //Set up program and textures
            iGpuProgram *pProgram = SetupProgramAndTextures(pLightData, 0);

            //Set up Light specific variables
            SetupLightProgramVariables(pProgram, pLightData);

            //Draw the light
            DrawCurrent();

            /////////////////////////////
            // Update min max clip rect occupied by lights
            /*if(vMinClip.x > lightData.mClipRect.x) vMinClip.x = lightData.mClipRect.x;
            if(vMinClip.y > lightData.mClipRect.y) vMinClip.y = lightData.mClipRect.y;
            if(vMaxClip.x < lightData.mClipRect.x+lightData.mClipRect.w) vMaxClip.x = lightData.mClipRect.x+lightData.mClipRect.w;
            if(vMaxClip.y < lightData.mClipRect.y+lightData.mClipRect.h) vMaxClip.y = lightData.mClipRect.y+lightData.mClipRect.h;*/
        }

        /////////////////////////////
        //Go back to normal frustum projection
        SetNormalFrustumProjection();
        SetCullMode(eCullMode_Clockwise);
        SetScissorActive(false);

        /////////////////////////////
        //Prepare for next iteration (if any)
        if(lNumOfNearPlaneLights > 0)
        {
            //According to test there was a slow down using this. Keeping code anyways.
            //cRect2l dirtyRect(vMinClip, vMaxClip - vMinClip);
            //SetupScissorRect(dirtyRect);

            lStartLight += kMaxStencilBitsUsed;
            ClearFrameBuffer(eClearFrameBufferFlag_Stencil, true);
        }
    }

    ////////////////////////////////////////
    // Reset things needed
    mbStencilNeedClearing = true;
    if(mbLog)
    {
        Log("Rendering Lights StencilBack_ScreenQuad End\n---\n");
    }
}

//-----------------------------------------------------------------------

void cRendererDeferred::RenderLights_StencilFront_RenderBack()
{
    if(mvSortedLights[eDeferredLightList_StencilFront_RenderBack].empty())
    {
        return;
    }
    if(mbLog)
    {
        Log("---\nRendering Lights StencilFront_RenderBack Begin\n");
    }

    //Check if stencil is dirty
    if(mbStencilNeedClearing)
    {
        ClearFrameBuffer(eClearFrameBufferFlag_Stencil, true);
        mbStencilNeedClearing = false;
    }

    if(mbDepthCullLights)
    {
        SetStencilActive(true);
        SetDepthTest(true);
    }
    else
    {
        SetDepthTest(false);
    }

    ///////////////////////
    // Render Large Lights
    int lNumOfNearPlaneLights = (int)mvSortedLights[eDeferredLightList_StencilFront_RenderBack].size();
    int lStartLight = 0;
    while(lNumOfNearPlaneLights > 0)
    {


        int lIterations;
        if(lNumOfNearPlaneLights > kMaxStencilBitsUsed)
        {
            lIterations = kMaxStencilBitsUsed;
        }
        else
        {
            lIterations = lNumOfNearPlaneLights;
        }

        lNumOfNearPlaneLights -= lIterations;

        /////////////////////////////
        //Render stencil using the front (back?!), set bit at zfail (since test is inverted)
        SetChannelMode(eMaterialChannelMode_None);
        SetCullMode(eCullMode_CounterClockwise);
        SetStencil(eStencilFunc_Always, 0xFF, 0xFF, eStencilOp_Keep, eStencilOp_Replace, eStencilOp_Keep);
        for(int i = 0; i < lIterations; ++i)
        {
            cDeferredLight* pLightData = mvSortedLights[eDeferredLightList_StencilFront_RenderBack][lStartLight + i];
            iLight *pLight = pLightData->mpLight;
            if(mbLog)
            {
                Log(" Stencil light: '%s' / %d\n", pLight->GetName().c_str(), pLight);
            }

            //Stencil
            SetStencilWriteMask(cMath::GetFlagBit(kStartStencilBit + i));

            //Set up textures
            SetTexture(5, NULL);

            //Set up matrix
            SetModelViewMatrix(pLightData->m_mtxViewSpaceRender);

            //Set vertex buffer
            //SetVertexBuffer(mpShapeSphereMedRes);
            SetVertexBuffer(GetLightShape(pLight, eDeferredShapeQuality_Medium));

            //Set program
            SetProgram(mpLightStencilProgram);

            //Draw the light
            DrawCurrent();
        }

        /////////////////////////////
        //Render back (front?!) of light geometry, checking depth and stencil
        SetChannelMode(eMaterialChannelMode_RGBA);
        SetCullMode(eCullMode_Clockwise);
        SetStencilWriteMask(0xFF);
        for(int i = 0; i < lIterations; ++i)
        {
            cDeferredLight* pLightData = mvSortedLights[eDeferredLightList_StencilFront_RenderBack][lStartLight + i];
            iLight *pLight = pLightData->mpLight;
            PROFILE_LIGHT(pLightData);

            //////////////////
            // Render shadow (if light is caster)
            if(pLightData->mbCastShadows && SetupShadowMapRendering(pLight))
            {
                //Setup render modes for shadow map rendering
                SetCullMode(eCullMode_CounterClockwise);
                SetStencilActive(false);

                //Render shadow map
                RenderLightShadowMap(pLightData);

                //Reset render settings to previous
                SetStencilActive(true);
                SetCullMode(eCullMode_Clockwise);
            }

            //////////////////
            // Render light
            if(mbLog)
            {
                Log(" Rendering light: '%s' / %d\n", pLight->GetName().c_str(), pLight);
            }

            //Stencil
            SetStencil(    eStencilFunc_Equal, 0xFF, cMath::GetFlagBit(kStartStencilBit + i),
                           eStencilOp_Keep, eStencilOp_Keep, eStencilOp_Keep);

            //Set up matrix
            SetModelViewMatrix(pLightData->m_mtxViewSpaceRender);

            //Set vertex buffer
            //SetVertexBuffer(mpShapeSphereHighRes);
            SetVertexBuffer(GetLightShape(pLight, eDeferredShapeQuality_High));

            //Set up program and textures
            iGpuProgram *pProgram = SetupProgramAndTextures(pLightData, eFeature_Light_LightShapes | eFeature_Light_DivideInFrag);

            //Set up Light specific variables
            SetupLightProgramVariables(pProgram, pLightData);

            //Draw the light
            ////////////////////////
            // If lights are occlusion tested, render a query with the front and push back into Light-Occlusion pair vector
            if(mbOcclusionTestLargeLights)
            {
                cLightOcclusionPair loPair;
                loPair.mpLight = pLight;
                loPair.mpQuery = GetOcclusionQuery();

                loPair.mpQuery->Begin();
                DrawCurrent();
                loPair.mpQuery->End();

                mpCurrentSettings->mvLightOcclusionPairs.push_back(loPair);
            }
            ///////////////////////////////
            //Normal rendering of front
            else
            {
                DrawCurrent();
            }
        }

        /////////////////////////////
        //Prepare for next iteration (if any)
        if(lNumOfNearPlaneLights > 0)
        {
            lStartLight += kMaxStencilBitsUsed;
            ClearFrameBuffer(eClearFrameBufferFlag_Stencil, true);
        }
    }

    ////////////////////////////////////////
    // Reset things needed
    mbStencilNeedClearing = true;
    if(mbLog)
    {
        Log("Rendering Lights StencilFront_RenderBack End\n---\n");
    }
}

//-----------------------------------------------------------------------

//Two point lights with the camera inside both are each a full-screen pass.
//The lite shader can do both in one pass, drawn as one sphere around the two.
//Only for non-negative colours, separate passes clamp each light before adding.
static bool CanMergeInsideLight(cDeferredLight *apData)
{
    iLight *pLight = apData->mpLight;
    if(pLight->GetLightType() != eLightType_Point || apData->mbInsideNearPlane == false ||
            apData->mbRenderFront || apData->mbCastShadows)
    {
        return false;
    }
    const cColor& col = pLight->GetDiffuseColor();
    return col.r >= 0 && col.g >= 0 && col.b >= 0;
}

static bool SortMergeLightsBigFirst(cDeferredLight *apA, cDeferredLight *apB)
{
    return apA->mpLight->GetRadius() > apB->mpLight->GetRadius();
}

void cRendererDeferred::MergeInsideLights()
{
    std::vector<cDeferredLight *>& vLights = mvSortedLights[eDeferredLightList_RenderBack];
    if(vLights.size() < 2)
    {
        return;
    }

    const bool bSharedFalloff = (gvMergedLightVersionFlags[mlMergedLightVersion] & eFeature_Light_SecondLightSharedFalloff) != 0;

    //Every pixel of the sphere pays for both lights (about 1.3 times one light on a Radeon 9550).
    //So a small light is cheaper on its own, and so are two that need a much bigger sphere.
    const float fMinRadiusRatio = 0.7f;
    const float fMaxSphereGrowth = 1.3f;

    std::vector<cDeferredLight *> vCandidates;
    for(size_t i = 0; i < vLights.size(); ++i)
    {
        if(CanMergeInsideLight(vLights[i]))
        {
            vCandidates.push_back(vLights[i]);
        }
    }
    std::stable_sort(vCandidates.begin(), vCandidates.end(), SortMergeLightsBigFirst);

    //Biggest lights first, they save the most
    bool bMerged = false;
    for(size_t i = 0; i < vCandidates.size(); ++i)
    {
        cDeferredLight *pBig = vCandidates[i];
        if(pBig->mbMergedAway)
        {
            continue;
        }
        const float fBigRadius = pBig->mpLight->GetRadius();
        const cVector3f vBigPos = pBig->m_mtxViewSpaceRender.GetTranslation();

        for(size_t j = i + 1; j < vCandidates.size(); ++j)
        {
            cDeferredLight *pSmall = vCandidates[j];
            if(pSmall->mbMergedAway)
            {
                continue;
            }
            const float fSmallRadius = pSmall->mpLight->GetRadius();
            if(fSmallRadius < fBigRadius * fMinRadiusRatio)
            {
                break; //The rest are even smaller
            }
            if(bSharedFalloff && pSmall->mpLight->GetFalloffMap() != pBig->mpLight->GetFalloffMap())
            {
                continue;
            }

            //Smallest sphere around both
            const cVector3f vToSmall = pSmall->m_mtxViewSpaceRender.GetTranslation() - vBigPos;
            const float fDist = vToSmall.Length();
            float fRadius = fBigRadius;
            cVector3f vCenter = vBigPos;
            if(fDist + fSmallRadius > fBigRadius)
            {
                fRadius = (fDist + fBigRadius + fSmallRadius) * 0.5f;
                vCenter = vBigPos + vToSmall * ((fRadius - fBigRadius) / fDist);
            }
            if(fRadius > fBigRadius * fMaxSphereGrowth)
            {
                continue;
            }

            //The back of the sphere is what gets drawn, so it must not be cut off by the far plane
            const float fRenderRadius = fRadius * kLightRadiusMul_Medium;
            if(fRadius > fBigRadius && fRenderRadius - vCenter.z >= mpCurrentFrustum->GetFarPlane())
            {
                continue;
            }

            pBig->m_mtxMergedRender = cMath::MatrixScale(fRenderRadius);
            pBig->m_mtxMergedRender.SetTranslation(vCenter);
            pBig->mpSecondLight = pSmall;
            pSmall->mbMergedAway = true;
            bMerged = true;
            break;
        }
    }

    if(bMerged == false)
    {
        return;
    }

    size_t lCount = 0;
    for(size_t i = 0; i < vLights.size(); ++i)
    {
        if(vLights[i]->mbMergedAway == false)
        {
            vLights[lCount++] = vLights[i];
        }
    }
    vLights.resize(lCount);
}

//------------------------------------------------------------------------------

void cRendererDeferred::RenderLights_RenderBack()
{
    if(mvSortedLights[eDeferredLightList_RenderBack].empty())
    {
        return;
    }
    if(mbLog)
    {
        Log("---\nRendering Lights RenderBack Begin\n");
    }

    if(mbDepthCullLights)
    {
        SetStencilActive(false);
        SetDepthTest(true);
    }
    else
    {
        SetDepthTest(false);
    }

    /////////////////////////////
    //Render back of light geometry, checking depth
    SetChannelMode(eMaterialChannelMode_RGBA);
    for(size_t i = 0; i < mvSortedLights[eDeferredLightList_RenderBack].size(); ++i)
    {
        cDeferredLight* pLightData = mvSortedLights[eDeferredLightList_RenderBack][i];
        iLight *pLight = pLightData->mpLight;
        PROFILE_LIGHT(pLightData);

        //////////////////
        // Render shadow (if light is caster)
        if(pLightData->mbCastShadows && SetupShadowMapRendering(pLight))
        {
            //Setup render modes for shadow map rendering
            SetCullMode(eCullMode_CounterClockwise);

            //Render shadow map
            RenderLightShadowMap(pLightData);

            //Reset render settings to previous
            SetCullMode(eCullMode_Clockwise);
        }

        //////////////////
        // Render light
        if(mbLog)
        {
            Log(" Rendering light: '%s' / %d\n", pLight->GetName().c_str(), pLight);
        }

        //Set up matrix
        SetModelViewMatrix(pLightData->mpSecondLight ? pLightData->m_mtxMergedRender : pLightData->m_mtxViewSpaceRender);

        //Set vertex buffer
        //SetVertexBuffer(mpShapeSphereMedRes);
        SetVertexBuffer(GetLightShape(pLight, eDeferredShapeQuality_Medium));

        //Set up program and textures
        tFlag lExtraFlags = eFeature_Light_LightShapes;
        if(pLightData->mbInsideNearPlane)
        {
            lExtraFlags |= eFeature_Light_DivideInFrag;
        }
        cDeferredLight *pSecondData = pLightData->mpSecondLight;
        if(pSecondData)
        {
            lExtraFlags |= gvMergedLightVersionFlags[mlMergedLightVersion];
        }
        iGpuProgram *pProgram = SetupProgramAndTextures(pLightData, lExtraFlags);

        //Set up Light specific variables
        SetupLightProgramVariables(pProgram, pLightData);

        if(pSecondData && pProgram)
        {
            iLight *pSecond = pSecondData->mpLight;
            pProgram->SetVec3f(kVar_avLightPos2, pSecondData->m_mtxViewSpaceRender.GetTranslation());
            pProgram->SetColor4f(kVar_avLightColor2, GetLightRenderColor(pSecond));
            pProgram->SetFloat(kVar_afInvLightRadius2, 1.0f / pSecond->GetRadius());

            const tFlag lVersionFlags = gvMergedLightVersionFlags[mlMergedLightVersion];
            if((lVersionFlags & eFeature_Light_SecondLightSharedFalloff) == 0)
            {
                SetTexture((lVersionFlags & eFeature_Light_SecondLightUnit5) ? 5 : 6, pSecond->GetFalloffMap());
            }
        }

        //Draw the light
        if(pLightData->mbRenderFront)
        {
            SetCullMode(eCullMode_CounterClockwise);
            SetDepthTestFunc(eDepthTestFunc_LessOrEqual);

            DrawCurrent();

            SetCullMode(eCullMode_Clockwise);
            SetDepthTestFunc(eDepthTestFunc_GreaterOrEqual);
        }
        else
        {
            DrawCurrent();
        }
    }
    if(mbLog)
    {
        Log("Rendering Lights RenderBack End\n---\n");
    }
}

//------------------------------------------------------------------------------

void cRendererDeferred::RenderBoxLight(cDeferredLight* apLightData)
{
    iLight *pLight = apLightData->mpLight;
    PROFILE_LIGHT(apLightData);
    if(mbLog)
    {
        Log(" Rendering light: '%s' / %d\n", pLight->GetName().c_str(), pLight);
    }

    cLightBox *pLightBox = static_cast<cLightBox *>(pLight);

    //Get correct program, depending if ssao is used or not.
    int lProgramNum =    (mbSSAOLoaded && mpCurrentSettings->mbSSAOActive && mSSAOType == eDeferredSSAO_InBoxLight) ? 1 : 0;

    if(ShowLightComplexity())
    {
        lProgramNum = 2;
    }

    //Set up texture
    if(lProgramNum == 1)
    {
        SetTexture(5, mpSSAOTexture);
    }

    //Hemisphere ambient: with a ground color of its own, or the default one when ambient
    //shading is on. Needs the G-buffer normals (not in lite, fullbright or color only modes).
    cColor groundColorMul(1, 1);
    bool bHemisphere = false;
    if(lProgramNum < 2 && mbLiteGBufferActive == false && GetBufferTexture(1) != NULL)
    {
        if(pLightBox->GetGroundColorMulSet())
        {
            groundColorMul = pLightBox->GetGroundColorMul();
            bHemisphere = groundColorMul.r != 1 || groundColorMul.g != 1 || groundColorMul.b != 1;
        }
        else if(mbAmbientShading)
        {
            groundColorMul = cColor(kfAmbientShadingGroundMul, 1);
            bHemisphere = true;
        }
    }

    //Set up program
    iGpuProgram *pProgram = mpLightBoxProgram[lProgramNum];
    bool bClip = apLightData->mbClipInShader && lProgramNum < 2 && mpLightBoxClipProgram[lProgramNum] != NULL;
    if(bClip)
    {
        pProgram = mpLightBoxClipProgram[lProgramNum];
    }
    if(bHemisphere)
    {
        iGpuProgram *pHemiProgram = bClip ? mpLightBoxHemiClipProgram[lProgramNum] : mpLightBoxHemiProgram[lProgramNum];
        if(pHemiProgram)
        {
            pProgram = pHemiProgram;
        }
        else
        {
            bHemisphere = false;
        }
    }
    SetProgram(pProgram);

    //Set up Light specific variables
    if(pProgram)
    {
        pProgram->SetColor4f(kVar_avLightColor, pLight->GetDiffuseColor());

        if(bHemisphere)
        {
            const cColor &diffuse = pLight->GetDiffuseColor();
            pProgram->SetVec3f(kVar_avGroundColor, diffuse.r * groundColorMul.r, diffuse.g * groundColorMul.g, diffuse.b * groundColorMul.b);

            cVector3f vUp = cMath::MatrixMul3x3(mpCurrentFrustum->GetViewMatrix(), cVector3f(0, 1, 0));
            vUp.Normalize();
            pProgram->SetVec3f(kVar_avViewSpaceUp, vUp);
        }

        if(bClip)
        {
            pProgram->SetFloat(kVar_afNegFarPlane, -mpCurrentFrustum->GetFarPlane());
            if(mbHardwareDepthActive)
            {
                pProgram->SetVec4f(kVar_avDepthUnproject, mvDepthUnproject[0], mvDepthUnproject[1], mvDepthUnproject[2], mvDepthUnproject[3]);
            }
            pProgram->SetMatrixf(kVar_a_mtxInvBoxViewSpace, cMath::MatrixInverse(apLightData->m_mtxViewSpaceRender));
        }

        if(ShowLightComplexity())
        {
            pProgram->SetFloat(kVar_afComplexity, GetLightComplexity(apLightData));
        }
    }

    //Blend mode
    switch(pLightBox->GetBlendFunc())
    {
    case eLightBoxBlendFunc_Add:
        SetBlendMode(eMaterialBlendMode_Add);
        break;
    case eLightBoxBlendFunc_Replace:
        SetBlendMode(eMaterialBlendMode_None);
        break;
    }

    //Set up matrix
    SetModelViewMatrix(apLightData->m_mtxViewSpaceRender);

    //Draw the light
    DrawCurrent();
}

//------------------------------------------------------------------------------

void cRendererDeferred::RenderLights_Box_StencilFront_RenderBack()
{
    if(mvSortedLights[eDeferredLightList_Box_StencilFront_RenderBack].empty())
    {
        return;
    }
    if(mbLog)
    {
        Log("---\nRendering Lights Box_StencilFront_RenderBack Begin\n");
    }

    //Check if stencil is dirty
    if(mbStencilNeedClearing)
    {
        ClearFrameBuffer(eClearFrameBufferFlag_Stencil, true);
        mbStencilNeedClearing = false;
    }

    if(mbDepthCullLights)
    {
        SetStencilActive(true);
        SetDepthTest(true);
    }
    else
    {
        SetDepthTest(false);
    }
    SetVertexBuffer(mpShapeBox);

    ///////////////////////
    // Render Large Lights
    int lNumOfNearPlaneLights = (int)mvSortedLights[eDeferredLightList_Box_StencilFront_RenderBack].size();
    int lStartLight = 0;
    while(lNumOfNearPlaneLights > 0)
    {
        int lIterations;
        if(lNumOfNearPlaneLights > kMaxStencilBitsUsed)
        {
            lIterations = kMaxStencilBitsUsed;
        }
        else
        {
            lIterations = lNumOfNearPlaneLights;
        }

        lNumOfNearPlaneLights -= lIterations;

        /////////////////////////////
        //Render stencil using the front, set bit at zfail (since test is inverted)
        SetChannelMode(eMaterialChannelMode_None);
        SetCullMode(eCullMode_CounterClockwise);
        SetStencil(eStencilFunc_Always, 0xFF, 0xFF, eStencilOp_Keep, eStencilOp_Replace, eStencilOp_Keep);
        for(int i = 0; i < lIterations; ++i)
        {
            cDeferredLight* pLightData = mvSortedLights[eDeferredLightList_Box_StencilFront_RenderBack][lStartLight + i];
            iLight *pLight = pLightData->mpLight;
            if(mbLog)
            {
                Log(" Stencil light: '%s' / %d\n", pLight->GetName().c_str(), pLight);
            }

            //Stencil
            SetStencilWriteMask(cMath::GetFlagBit(kStartStencilBit + i));

            //Set up matrix
            SetModelViewMatrix(pLightData->m_mtxViewSpaceRender);

            //Set program
            SetProgram(mpLightStencilProgram);

            DrawCurrent();
        }

        /////////////////////////////
        //Render back of light geometry, checking depth and stencil
        SetChannelMode(eMaterialChannelMode_RGBA);
        SetCullMode(eCullMode_Clockwise);
        SetStencilWriteMask(0xFF);
        for(int i = 0; i < lIterations; ++i)
        {
            cDeferredLight* pLightData = mvSortedLights[eDeferredLightList_Box_StencilFront_RenderBack][lStartLight + i];
            iLight *pLight = pLightData->mpLight;
            if(mbLog)
            {
                Log(" Rendering light: '%s' / %d\n", pLight->GetName().c_str(), pLight);
            }

            //Stencil
            SetStencil(    eStencilFunc_Equal, 0xFF, cMath::GetFlagBit(kStartStencilBit + i),
                           eStencilOp_Keep, eStencilOp_Keep, eStencilOp_Keep);
            //SetStencil(    eStencilFunc_Always, 0xFF, cMath::GetFlagBit(kStartStencilBit + i),
            //                                eStencilOp_Keep, eStencilOp_Keep,eStencilOp_Keep);

            RenderBoxLight(pLightData);
        }

        /////////////////////////////
        //Prepare for next iteration (if any)
        if(lNumOfNearPlaneLights > 0)
        {
            lStartLight += kMaxStencilBitsUsed;
            ClearFrameBuffer(eClearFrameBufferFlag_Stencil, true);
        }
    }

    ////////////////////////////////////////
    // Reset things needed
    mbStencilNeedClearing = true;
    SetBlendMode(eMaterialBlendMode_Add);

    if(mbLog)
    {
        Log("Rendering Lights Box_StencilFront_RenderBack End\n---\n");
    }
}

//------------------------------------------------------------------------------

void cRendererDeferred::RenderLights_Box_RenderBack()
{
    if(mvSortedLights[eDeferredLightList_Box_RenderBack].empty())
    {
        return;
    }
    if(mbLog)
    {
        Log("---\nRendering Lights Box_RenderBack Begin\n");
    }

    if(mbDepthCullLights)
    {
        SetStencilActive(false);
        SetDepthTest(true);
    }
    else
    {
        SetDepthTest(false);
    }

    SetChannelMode(eMaterialChannelMode_RGBA);
    SetVertexBuffer(mpShapeBox);

    /////////////////////////////
    //Render back of light geometry, checking depth
    for(size_t i = 0; i < mvSortedLights[eDeferredLightList_Box_RenderBack].size(); ++i)
    {
        cDeferredLight* pLightData = mvSortedLights[eDeferredLightList_Box_RenderBack][i];

        RenderBoxLight(pLightData);
    }

    //Reset what is needed.
    SetBlendMode(eMaterialBlendMode_Add);

    if(mbLog)
    {
        Log("Rendering Lights Box_RenderBack End\n---\n");
    }
}

//------------------------------------------------------------------------------

void cRendererDeferred::RenderLights()
{
    START_RENDER_PASS(Lights);

    /////////////////////////////////////////
    // Sort the Lights and place them in the lists
    {
        HPL_PROFILE_SCOPE_GPU("LightSetup");
        InitLightRendering();
    }


    /////////////////////////////////////////
    // Render SSAO (used by box lights)
    {
        HPL_PROFILE_SCOPE_GPU("LightSSAO");
        RenderSSAO();
    }

    /////////////////////////////////////////
    // Set up general render states.
    SetDepthTest(true);
    SetDepthWrite(false);
    SetBlendMode(eMaterialBlendMode_Add);
    SetAlphaMode(eMaterialAlphaMode_Solid);
    SetChannelMode(eMaterialChannelMode_RGBA);

    for(int i = 0; i < mlNumOfGBufferTextures; ++i)
    {
        //Lite G-buffer has no normals texture. Some ATI drivers sample wrong when a unit
        //below a used one is empty, so keep depth bound there too.
        iTexture *pTexture = GetBufferTexture(i);
        SetTexture(i, pTexture ? pTexture : GetBufferTexture(2));
    }
    SetTextureRange(NULL, mlNumOfGBufferTextures);

    ////////////////////////////////
    //Set up frame buffer
    {
        HPL_PROFILE_SCOPE_GPU("LightClear");
        SetAccumulationBuffer();
        ClearFrameBuffer(mbStencilAvailable ? (eClearFrameBufferFlag_Color | eClearFrameBufferFlag_Stencil) : eClearFrameBufferFlag_Color, true); //Perhaps there is some ambient light that can be added instead?
    }

    ///////////////////////
    // Set up culling and depth mode
    SetCullMode(eCullMode_Clockwise);
    SetDepthTestFunc(eDepthTestFunc_GreaterOrEqual);

    ///////////////////////
    // Render box lights
    {
        HPL_PROFILE_SCOPE_GPU("LightBox");
        RenderLights_Box_StencilFront_RenderBack();
        RenderLights_Box_RenderBack();
    }

    ///////////////////////
    // Render lights that are inside near plane
    {
        HPL_PROFILE_SCOPE_GPU("LightNearQuad");
        RenderLights_StencilBack_ScreenQuad();
    }

    ///////////////////////
    // Render lights with large screen size or with shadows.
    {
        HPL_PROFILE_SCOPE_GPU("LightStencilFront");
        RenderLights_StencilFront_RenderBack();
    }

    ///////////////////////
    // Simple rendering with no stencil
    {
        HPL_PROFILE_SCOPE_GPU("LightBack");
        RenderLights_RenderBack();
    }

    ///////////////////////
    // Batch lights and renderer several at a time.
    // Skip for now...
    //RenderLights_Batches();

    ////////////////////////////
    //Reset settings
    SetStencilActive(false);
    SetDepthTestFunc(eDepthTestFunc_LessOrEqual);
    SetCullMode(eCullMode_CounterClockwise);

    ////////////////////////////
    //Debug: Draw wire frame for all lights!
#ifdef kDebug_RenderLightData
    {
        SetDepthTest(true);
        SetDepthWrite(false);
        SetBlendMode(eMaterialBlendMode_None);

        SetVertexBuffer(NULL);
        SetProgram(NULL);
        SetTextureRange(NULL, 0);
        SetMatrix(NULL);

        for(int i = 0; i < mpRenderList->GetLightNum(); ++i)
        {
            iLight* pLight = mpRenderList->GetLight(i);

            if(pLight->GetLightType() == eLightType_Point)
            {
                mpLowLevelGraphics->DrawSphere(pLight->GetWorldPosition(), pLight->GetRadius(), cColor(1, 1));
                mpLowLevelGraphics->DrawSphere(pLight->GetWorldPosition(), 0.2f, cColor(0.6f, 1));
            }
            else if(pLight->GetLightType() == eLightType_Spot)
            {
                cLightSpot *pLightSpot = static_cast<cLightSpot *>(pLight);

                pLightSpot->GetFrustum()->Draw(mpLowLevelGraphics);
            }
        }
    }
#endif


    END_RENDER_PASS();
}

//-----------------------------------------------------------------------

void cRendererDeferred::RenderIllumination()
{
    if(mpCurrentRenderList->ArrayHasObjects(eRenderListType_Illumination) == false)
    {
        return;
    }

    START_RENDER_PASS(Illumination);

    cRenderableVecIterator illumIt = mpCurrentRenderList->GetArrayIterator(eRenderListType_Illumination);
    if(illumIt.HasNext() == false)
    {
        return;
    }


    SetDepthTest(true);
    SetDepthWrite(false);
    SetDepthTestFunc(eDepthTestFunc_Equal);
    SetBlendMode(eMaterialBlendMode_Add);
    SetAlphaMode(eMaterialAlphaMode_Solid);
    SetChannelMode(eMaterialChannelMode_RGBA);

    SetTextureRange(NULL, 1);

    while(illumIt.HasNext())
    {
        iRenderable *pObject = illumIt.Next();
        cMaterial *pMaterial = pObject->GetMaterial();

        //Drawn after fog in RenderMissingPlaceholders()
        if(pMaterial->IsMissingPlaceholder())
        {
            continue;
        }

        if(pObject->GetCoverageAmount() <= 1.0f || pMaterial->GetTexture(eMaterialTexture_Alpha))
        {
            SetDepthTestFunc(eDepthTestFunc_Equal);
        }
        else
        {
            SetDepthTestFunc(eDepthTestFunc_LessOrEqual);
        }

        eMaterialRenderMode renderMode = pMaterial->GetTexture(eMaterialTexture_IlluminationModulate) ? eMaterialRenderMode_IlluminationModulate : eMaterialRenderMode_Illumination;

        SetMaterialProgram(renderMode, pMaterial);

        SetTexture(0, pMaterial->GetTextureInUnit(renderMode, 0));

        if ( renderMode == eMaterialRenderMode_IlluminationModulate )
        {
            SetTexture(1, pMaterial->GetTextureInUnit(renderMode, 1));
        }

        SetMatrix(pObject->GetModelMatrixPtr());

        SetVertexBuffer(pObject->GetVertexBuffer());

        DrawCurrentMaterial(renderMode, pObject);
    }

    SetDepthTestFunc(eDepthTestFunc_LessOrEqual);

    END_RENDER_PASS();
}

//-----------------------------------------------------------------------

/**
 * Draws the missing texture placeholder (see cMaterialManager::CreateMissingMaterial) on top of
 * whatever is already there, without blending. Runs after the fog passes, so the placeholder is
 * fully opaque and fullbright: lights, fog and the illumination amount set by scripts don't
 * change it. Its diffuse is black, so what is under it in the accumulation buffer is only fog.
 */
void cRendererDeferred::RenderMissingPlaceholders()
{
    if(mpCurrentRenderList->ArrayHasObjects(eRenderListType_Illumination) == false)
    {
        return;
    }

    START_RENDER_PASS(MissingPlaceholders);

    cRenderableVecIterator illumIt = mpCurrentRenderList->GetArrayIterator(eRenderListType_Illumination);
    bool bStarted = false;

    while(illumIt.HasNext())
    {
        iRenderable *pObject = illumIt.Next();
        cMaterial *pMaterial = pObject->GetMaterial();

        if(pMaterial == NULL || pMaterial->IsMissingPlaceholder() == false)
        {
            continue;
        }

        if(bStarted == false)
        {
            bStarted = true;

            SetDepthTest(true);
            SetDepthWrite(false);
            SetBlendMode(eMaterialBlendMode_None);
            SetAlphaMode(eMaterialAlphaMode_Solid);
            SetChannelMode(eMaterialChannelMode_RGBA);

            SetTextureRange(NULL, 1);
        }

        //Same depth test as the illumination pass: only where the object itself is visible.
        if(pObject->GetCoverageAmount() <= 1.0f)
        {
            SetDepthTestFunc(eDepthTestFunc_Equal);
        }
        else
        {
            SetDepthTestFunc(eDepthTestFunc_LessOrEqual);
        }

        SetMaterialProgram(eMaterialRenderMode_Illumination, pMaterial);

        SetTexture(0, pMaterial->GetTextureInUnit(eMaterialRenderMode_Illumination, 0));

        SetMatrix(pObject->GetModelMatrixPtr());

        SetVertexBuffer(pObject->GetVertexBuffer());

        DrawCurrentMaterial(eMaterialRenderMode_Illumination, pObject);
    }

    if(bStarted)
    {
        SetDepthTestFunc(eDepthTestFunc_LessOrEqual);
    }

    END_RENDER_PASS();
}

//-----------------------------------------------------------------------

void cRendererDeferred::RenderDecals()
{
    if(mpCurrentRenderList->ArrayHasObjects(eRenderListType_Decal) == false)
    {
        return;
    }

    START_RENDER_PASS(Decals);

    SetGBuffer(eGBufferComponents_ColorAndDepth);

    SetDepthTest(true);
    SetDepthWrite(false);

    SetAlphaLimit(0.01f);
    SetAlphaMode(eMaterialAlphaMode_Trans);
    //With lite normals the alpha of the color target holds a part of the normal
    SetChannelMode(mbLiteNormalsActive ? eMaterialChannelMode_RGB : eMaterialChannelMode_RGBA);
    SetDepthTestFunc(eDepthTestFunc_LessOrEqual);

    float fHalfFovTan = 0;

    cRenderableVecIterator transIt = mpCurrentRenderList->GetArrayIterator(eRenderListType_Decal);
    while(transIt.HasNext())
    {
        iRenderable *pObject = transIt.Next();
        cMaterial *pMaterial = pObject->GetMaterial();

        SetBlendMode(pMaterial->GetBlendMode());

        SetMaterialProgram(eMaterialRenderMode_Diffuse, pMaterial);

        SetMaterialTextures(eMaterialRenderMode_Diffuse, pMaterial);

        SetMatrix(pObject->GetModelMatrixPtr());

        SetVertexBuffer(pObject->GetVertexBuffer());

        DrawCurrent();
    }

    SetAlphaMode(eMaterialAlphaMode_Solid);
    SetAlphaLimit(mfDefaultAlphaLimit);
    SetChannelMode(eMaterialChannelMode_RGBA);

    END_RENDER_PASS();
}

//-----------------------------------------------------------------------

void cRendererDeferred::RenderFullScreenFog()
{
    //Fullbright has no depth texture to compute fog from
    if(mpCurrentWorld->GetFogActive() == false || mbFullbrightActive)
    {
        return;
    }

    START_RENDER_PASS(FullScreenFog);

    //////////////////////////
    // Set up rendering
    SetDepthTest(false);
    SetDepthWrite(false);
    SetChannelMode(eMaterialChannelMode_RGBA);

    SetAlphaMode(eMaterialAlphaMode_Solid);
    SetBlendMode(eMaterialBlendMode_Alpha);

    SetTexture(0, GetGbufferTexture(2)); //depth!
    SetTextureRange(NULL, 1);

    SetMatrix(NULL);

    //////////////////////////
    // Set up program
    int lFlags = 0;
    bool bExpFog = mpCurrentWorld->GetExpFogActive();
    if(bExpFog)
    {
        lFlags |= eFeature_FogArea_ExpFog;
    }
    iGpuProgram *pProgram = mpFogProgramManager->GenerateProgram(0, lFlags);
    SetProgram(pProgram);

    if(pProgram)
    {
        if(GetGBufferType() == eDeferredGBuffer_32Bit)
        {
            pProgram->SetFloat(kVar_afNegFarPlane, -mpCurrentFrustum->GetFarPlane());
            if(mbHardwareDepthActive)
            {
                pProgram->SetVec4f(kVar_avDepthUnproject, mvDepthUnproject[0], mvDepthUnproject[1], mvDepthUnproject[2], mvDepthUnproject[3]);
            }
        }
        pProgram->SetVec2f(kVar_avFogStartAndLength, cVector2f(mpCurrentWorld->GetFogStart(), mpCurrentWorld->GetFogEnd() - mpCurrentWorld->GetFogStart()));
        pProgram->SetColor4f(kVar_avFogColor, mpCurrentWorld->GetFogColor());
        pProgram->SetFloat(kVar_afFalloffExp, mpCurrentWorld->GetFogFalloffExp());

        if(bExpFog)
        {
            pProgram->SetVec2f(kVar_avFogExpParams, mpCurrentWorld->GetExpFogShaderParams(mpCurrentFrustum->GetOrigin()));

            cVector3f vUp = cMath::MatrixMul3x3(mpCurrentFrustum->GetViewMatrix(), cVector3f(0, 1, 0));
            vUp.Normalize();
            pProgram->SetVec3f(kVar_avViewSpaceUp, vUp);

            //View ray at distance 1. mfFarTop is the lower (negative) y, see RenderSSAO.
            float fInvFar = 1.0f / mfFarPlane;
            pProgram->SetVec4f(kVar_avViewRayRect, mfFarLeft * fInvFar, mfFarTop * fInvFar,
                               (mfFarRight - mfFarLeft) * fInvFar, (mfFarBottom - mfFarTop) * fInvFar);
            //Render target size, not screen size: reflections render smaller
            const cVector2l &vTargetSize = GetRenderTargetSize();
            pProgram->SetVec2f(kVar_avInvScreenSize, 1.0f / (float)vTargetSize.x, 1.0f / (float)vTargetSize.y);
        }
    }

    //////////////////////////
    // Set up flat project
    SetFlatProjection();

    //////////////////////////
    // Render
    DrawQuad(0, 1);

    //////////////////////////
    // Reset
    SetNormalFrustumProjection();
    SetDepthTest(true);

    END_RENDER_PASS();
}

//-----------------------------------------------------------------------


void cRendererDeferred::RenderFog()
{
    if(mpCurrentRenderList->GetFogAreaNum() == 0 || mbFullbrightActive) //Fullbright: no depth texture for fog
    {
        mpCurrentSettings->mvFogRenderData.resize(0); //Make sure render data array is empty!
        return;
    }

    START_RENDER_PASS(Fog);

    SetupFogRenderDataArray(true);

    SetDepthTest(true);
    SetDepthWrite(false);
    SetChannelMode(eMaterialChannelMode_RGBA);

    SetAlphaMode(eMaterialAlphaMode_Solid);
    SetBlendMode(eMaterialBlendMode_Alpha);

    SetTexture(0, GetGbufferTexture(2)); //depth!
    SetTextureRange(NULL, 1);

    for(size_t i = 0; i < mpCurrentSettings->mvFogRenderData.size(); ++i)
    {
        cFogAreaRenderData& fogData = mpCurrentSettings->mvFogRenderData[i];
        cFogArea *pFogArea = fogData.mpFogArea;

        /////////////////////////////////////////////
        // Get program
        int lFlags = 0;
        if(fogData.mbInsideNearFrustum)
        {
            if(pFogArea->GetShowBacksideWhenInside())
            {
                lFlags |= eFeature_FogArea_Backside;
            }
        }
        else
        {
            if(pFogArea->GetShowBacksideWhenOutside())
            {
                lFlags |= eFeature_FogArea_Backside;
            }
            lFlags |= eFeature_FogArea_OutsideBox;
        }

        iGpuProgram *pProgram = mpFogProgramManager->GenerateProgram(0, lFlags);
        if(pProgram == NULL)
        {
            continue;
        }

        /////////////////////////////////////////////
        // Setup program
        SetProgram(pProgram);

        if(GetGBufferType() == eDeferredGBuffer_32Bit)
        {
            pProgram->SetFloat(kVar_afNegFarPlane, -mpCurrentFrustum->GetFarPlane());
            if(mbHardwareDepthActive)
            {
                pProgram->SetVec4f(kVar_avDepthUnproject, mvDepthUnproject[0], mvDepthUnproject[1], mvDepthUnproject[2], mvDepthUnproject[3]);
            }
        }
        pProgram->SetVec2f(kVar_avFogStartAndLength, cVector2f(pFogArea->GetStart(), pFogArea->GetEnd() - pFogArea->GetStart()));
        pProgram->SetColor4f(kVar_avFogColor, pFogArea->GetColor());
        pProgram->SetFloat(kVar_afFalloffExp, pFogArea->GetFalloffExp());

        /////////////////////////////////////////////
        //Outside of box setup
        if(fogData.mbInsideNearFrustum == false)
        {
            cMatrixf mtxInvModelView = cMath::MatrixInverse( cMath::MatrixMul(mpCurrentFrustum->GetViewMatrix(), *pFogArea->GetModelMatrixPtr()) );
            cVector3f vRayCastStart = cMath::MatrixMul(mtxInvModelView, cVector3f(0));


            pProgram->SetVec3f(kVar_avRayCastStart, vRayCastStart);
            pProgram->SetMatrixf(kVar_a_mtxBoxInvViewModelRotation, mtxInvModelView.GetRotation());

            cVector3f vNegPlaneDistNeg( cMath::PlaneToPointDist(cPlanef(-1, 0, 0, 0.5f), vRayCastStart), cMath::PlaneToPointDist(cPlanef(0, -1, 0, 0.5f), vRayCastStart),
                                        cMath::PlaneToPointDist(cPlanef(0, 0, -1, 0.5f), vRayCastStart));
            cVector3f vNegPlaneDistPos( cMath::PlaneToPointDist(cPlanef(1, 0, 0, 0.5f), vRayCastStart), cMath::PlaneToPointDist(cPlanef(0, 1, 0, 0.5f), vRayCastStart),
                                        cMath::PlaneToPointDist(cPlanef(0, 0, 1, 0.5f), vRayCastStart));

            pProgram->SetVec3f(kVar_avNegPlaneDistNeg, vNegPlaneDistNeg * -1);
            pProgram->SetVec3f(kVar_avNegPlaneDistPos, vNegPlaneDistPos * -1);
        }

        /////////////////////////////////////////////
        // Render
        SetCullMode(fogData.mbInsideNearFrustum ? eCullMode_Clockwise : eCullMode_CounterClockwise);
        SetDepthTest(!fogData.mbInsideNearFrustum);

        SetMatrix(pFogArea->GetModelMatrixPtr());

        SetVertexBuffer(mpShapeBox);

        DrawCurrent();
    }

    //////////////////////////////////
    // Reset settings
    SetCullMode(eCullMode_CounterClockwise);
    SetDepthTest(true);

    END_RENDER_PASS();
}

//-----------------------------------------------------------------------


void cRendererDeferred::RenderTranslucent()
{
    if(mpCurrentRenderList->ArrayHasObjects(eRenderListType_Translucent) == false)
    {
        return;
    }

    START_RENDER_PASS(Translucent);

    ///////////////////////////////
    //Set up rendering
    SetDepthTest(true);
    SetDepthWrite(false);

    SetAlphaLimit(0.01f);
    SetAlphaMode(eMaterialAlphaMode_Trans);

    ///////////////////////////////
    //Set up variables
    float fHalfFovTan = 0;

    ///////////////////////////////
    //Iterate transparent objects
    cRenderableVecIterator transIt = mpCurrentRenderList->GetArrayIterator(eRenderListType_Translucent);
    while(transIt.HasNext())
    {
        iRenderable *pObject = transIt.Next();
        cMaterial *pMaterial = pObject->GetMaterial();

        eMaterialRenderMode renderMode = mpCurrentWorld->GetFogActive() ? eMaterialRenderMode_DiffuseFog : eMaterialRenderMode_Diffuse;
        if(pMaterial->GetAffectedByFog() == false)
        {
            renderMode = eMaterialRenderMode_Diffuse;
        }

        //No world reflections in a reflection!
        if(mpCurrentSettings->mbIsReflection && pMaterial->HasWorldReflection())
        {
            continue;
        }

        ////////////////////////////////////////
        // Check the fog area alpha
        mfTempAlpha = 1;
        if(pMaterial->GetAffectedByFog())
        {
            for(size_t i = 0; i < mpCurrentSettings->mvFogRenderData.size(); ++i)
            {
                mfTempAlpha *= GetFogAreaVisibilityForObject(&mpCurrentSettings->mvFogRenderData[i], pObject);
            }
        }


        ////////////////////////////////////////
        // Update object, need to do this here since otherwise the reflection rendering might reset it!

        //Before viewport
        if(pObject->UpdateGraphicsForViewport(mpCurrentFrustum, dCurrentFrameTime) == false)
        {
            continue;
        }

        if(pObject->RetrieveOcculsionQuery(this) == false)
        {
            continue;
        }

        cMatrixf *pMatrix = pObject->GetModelMatrix(mpCurrentFrustum);

        ////////////////////////////////////////
        // World reflection
        if(pMaterial->HasWorldReflection() && pObject->GetRenderType() == eRenderableType_SubMesh)
        {
            if(CheckRenderablePlaneIsVisible(pObject, mpCurrentFrustum) == false)
            {
                continue;
            }

            ///////////////////////////////////
            //Retrieve all occlusion queries before rendering new scene.
            //  Otherwise it will lead to problems on some cards.
            WaitAndRetrieveAllOcclusionQueries();    //Queires for halos and such
            if(mbOcclusionTestLargeLights)
            {
                RetrieveAllLightOcclusionPair(false);    //Queries for light visibility (false = no stop and wait!)
            }

            ///////////////////////////////////
            //Render the reflection
            cSubMeshEntity *pReflectSubMeshEnt = static_cast<cSubMeshEntity *>(pObject);
            RenderReflection(pReflectSubMeshEnt);
        }

        ////////////////////////////////////////
        // Refraction set up
        if(pMaterial->HasRefraction())
        {
            if(CheckRenderablePlaneIsVisible(pObject, mpCurrentFrustum) == false)
            {
                continue;
            }

            ////////////////////////////////////
            // Get the clip rect needed by the refraction
            cBoundingVolume *pBV = pObject->GetBoundingVolume();

            if(fHalfFovTan == 0)
            {
                fHalfFovTan = tan(mpCurrentFrustum->GetFOV() * 0.5f);
            }
            cRect2l clipRect = GetClipRectFromObject(pObject, 0.2f, mpCurrentFrustum, mvRenderTargetSize, fHalfFovTan);

            if(mpCurrentSettings->mbIsReflection)
            {
                clipRect = cRect2l(0, 0, mvRenderTargetSize.x, mvRenderTargetSize.y);
            }

            ////////////////////////////////////
            // Add an extra check to make sure there is no bleeding. Draw outline of mesh to alpha!
            if(pMaterial->UseRefractionEdgeCheck())
            {
                ////////////////////////////////////
                // Clear alpha
                SetFlatProjection(cVector2f((float)mvRenderTargetSize.x, (float)mvRenderTargetSize.y));

                //Set up new settings
                SetDepthTest(false);
                SetProgram(NULL);
                SetBlendMode(eMaterialBlendMode_None);
                SetAlphaMode(eMaterialAlphaMode_Solid);
                SetChannelMode(eMaterialChannelMode_A);
                SetTextureRange(NULL, 0);

                DrawQuad(    cVector2f((float)clipRect.x, (float)clipRect.y),
                             cVector2f((float)clipRect.w, (float)clipRect.h), 0, 1, false, cColor(1, 0));

                //Set Normal projection and depth test
                SetNormalFrustumProjection();
                SetDepthTest(true);

                ////////////////////////////////////
                // Render alpha of object
                SetMatrix(pMatrix);
                SetVertexBuffer(pObject->GetVertexBuffer());

                DrawCurrent();

                //Set backs settings to normal.
                SetChannelMode(eMaterialChannelMode_RGBA);
                SetAlphaMode(eMaterialAlphaMode_Trans);
            }

            ////////////////////////////////////
            // Copy frame buffer to texture
            cVector2l vTexOffset(clipRect.x, clipRect.y);
            if(mvCurrentFrameBufferSize.y > 0 && mpRefractionTexture->GetHeight() != mvCurrentFrameBufferSize.y)
            {
                vTexOffset.y += mpRefractionTexture->GetHeight() - mvCurrentFrameBufferSize.y;
            }

            CopyFrameBufferToTexture(mpRefractionTexture,
                                    cVector2l(clipRect.x, clipRect.y),
                                    cVector2l(clipRect.w, clipRect.h),
                                    vTexOffset,
                                    true);

        }

        ////////////////////////////////////////
        // Set up and render
        if(pMaterial->HasRefraction())
        {
            SetBlendMode(eMaterialBlendMode_None);    //Blending shall take place in shader!
        }
        else
        {
            SetBlendMode(pMaterial->GetBlendMode());
        }
        SetDepthTest(pMaterial->GetDepthTest());

        SetMaterialProgram(renderMode, pMaterial);
        SetMaterialTextures(renderMode, pMaterial);

        SetMatrix(pMatrix);

        SetVertexBuffer(pObject->GetVertexBuffer());

        DrawCurrentMaterial(renderMode, pObject);


        ////////////////////////////////////////
        // Set up and render Illumination
        if(pMaterial->HasTranslucentIllumination())
        {
            renderMode = renderMode == eMaterialRenderMode_Diffuse ? eMaterialRenderMode_Illumination : eMaterialRenderMode_IlluminationFog;

            SetBlendMode(eMaterialBlendMode_Add);
            SetDepthTest(pMaterial->GetDepthTest());

            SetMaterialProgram(renderMode, pMaterial);
            SetMaterialTextures(renderMode, pMaterial);

            SetMatrix(pMatrix);

            SetVertexBuffer(pObject->GetVertexBuffer());

            DrawCurrentMaterial(renderMode, pObject);
        }
    }

    SetAlphaMode(eMaterialAlphaMode_Solid);
    SetAlphaLimit(mfDefaultAlphaLimit);



    END_RENDER_PASS();
}

//-----------------------------------------------------------------------

void cRendererDeferred::RenderReflection(iRenderable *apObject)
{
    ////////////////////////////////////
    //Set up variables
    cSubMeshEntity *pReflectionObject = static_cast<cSubMeshEntity *>(apObject);
    cMaterial *pRelfMaterial = pReflectionObject->GetMaterial();


    ///////////////////////////
    //Check if surface is close enough for reflection!
    bool bReflectionIsInRange = true;
    if(pRelfMaterial->GetMaxReflectionDistance() > 0)
    {
        cVector3f vPoint = mpCurrentFrustum->GetOrigin() + mpCurrentFrustum->GetForward() * -1 * pRelfMaterial->GetMaxReflectionDistance();
        cVector3f vNormal = mpCurrentFrustum->GetForward();

        cPlanef maxRelfctionDistPlane;
        maxRelfctionDistPlane.FromNormalPoint(vNormal, vPoint);

        if(cMath::CheckPlaneBVCollision(maxRelfctionDistPlane, *pReflectionObject->GetBoundingVolume()) == eCollision_Outside)
        {
            bReflectionIsInRange = false;
        }
    }

    //////////////////////////////////////////////
    // Render the reflection!
    if(mpCurrentSettings->mbRenderWorldReflection && bReflectionIsInRange && pReflectionObject->GetIsOneSided())
    {
        RenderSubMeshEntityReflection(pReflectionObject);
    }
    //////////////////////////////////////////////
    // No reflection, just clear!
    else
    {
        if(mbReflectionTextureCleared == false)
        {
            if(mpCurrentSettings->mbLog)
            {
                Log("- Clear reflection Begin!\n");
            }

            cRenderTarget renderTarget;
            renderTarget.mpFrameBuffer = mpReflectionBuffer;

            SetFrameBuffer(mpReflectionBuffer, false, false);

            ClearFrameBuffer(eClearFrameBufferFlag_Color, false);

            SetAccumulationBuffer();

            mbReflectionTextureCleared = true;

            if(mpCurrentSettings->mbLog)
            {
                Log("- Clear reflection End!\n");
            }
        }
    }
}

//-----------------------------------------------------------------------

void cRendererDeferred::RenderSubMeshEntityReflection(cSubMeshEntity *pReflectionObject)
{
    cMaterial *pRelfMaterial = pReflectionObject->GetMaterial();

    if(mbLog)
    {
        Log("------------- Setting up Reflection rendering -----------\n");
    }

    ////////////////////////
    //Reset settings from normal rendering
    cFrustum *pSaved_Frustum = mpCurrentFrustum;
    cRenderSettings *pSaved_Settings = mpCurrentSettings;
    cRenderTarget *pSaved_RenderTarget = mpCurrentRenderTarget;
    bool bSaved_SendFrameBufferToPostEffects = mbSendFrameBufferToPostEffects;

    EndRendering(false);

    SetAlphaLimit(mfDefaultAlphaLimit);//Need to have the normal alpha limit!

    ////////////////////////
    //Setup settings
    mpCurrentSettings->SetupReflectionSettings();

    mpCurrentSettings->mpReflectionSettings->mbUseOcclusionCulling = pRelfMaterial->GetWorldReflectionOcclusionTest();

    ///////////////////////////////////
    //Reflection texture is not cleared!
    mbReflectionTextureCleared = false;

    ///////////////////////////////////
    //Make render target
    cRenderTarget renderTarget;
    cVector2l vCurrentFrameBufferSize = mpCurrentRenderTarget->mpFrameBuffer ? mpCurrentRenderTarget->mpFrameBuffer->GetSize() : mvScreenSize;
    renderTarget.mpFrameBuffer = mpReflectionBuffer;
    renderTarget.mvPos = mpCurrentRenderTarget->mvPos / mlReflectionSizeDiv;
    renderTarget.mvSize.x = mpCurrentRenderTarget->mvSize.x == -1 ? vCurrentFrameBufferSize.x / mlReflectionSizeDiv : mpCurrentRenderTarget->mvSize.x / mlReflectionSizeDiv;
    renderTarget.mvSize.y = mpCurrentRenderTarget->mvSize.y == -1 ? vCurrentFrameBufferSize.y / mlReflectionSizeDiv : mpCurrentRenderTarget->mvSize.y / mlReflectionSizeDiv;

    ///////////////////////////
    //Make a frustum, mirrored along the plane
    cSubMesh *pSubMesh = pReflectionObject->GetSubMesh();
    cVector3f vSurfaceNormal = cMath::Vector3Normalize(cMath::MatrixMul3x3(pReflectionObject->GetWorldMatrix(), pSubMesh->GetOneSidedNormal()));
    cVector3f vSurfacePos = cMath::MatrixMul(pReflectionObject->GetWorldMatrix(), pSubMesh->GetOneSidedPoint());

    cPlanef reflectPlane;
    reflectPlane.FromNormalPoint(vSurfaceNormal, vSurfacePos);

    cMatrixf mtxReflection = cMath::MatrixPlaneMirror(reflectPlane);
    cMatrixf mtxReflView = cMath::MatrixMul(mpCurrentFrustum->GetViewMatrix(), mtxReflection);
    cVector3f vReflOrigin = cMath::MatrixMul(mtxReflection, mpCurrentFrustum->GetOrigin());


    cMatrixf mtxProj = mpCurrentFrustum->GetProjectionMatrix();

    cPlanef cameraSpaceReflPlane = cMath::TransformPlane(mtxReflView, reflectPlane);
    cMatrixf mtxReflProj = cMath::ProjectionMatrixObliqueNearClipPlane(mtxProj, cameraSpaceReflPlane);

    cFrustum reflectFrustum;
    reflectFrustum.SetupPerspectiveProj(mtxReflProj, mtxReflView,
                                        mpCurrentFrustum->GetFarPlane(), mpCurrentFrustum->GetNearPlane(),
                                        mpCurrentFrustum->GetFOV(), mpCurrentFrustum->GetAspect(),
                                        vReflOrigin, false, &mtxProj, true);
    reflectFrustum.SetInvertsCullMode(true);

    ///////////////////////////
    //Reset clip planes
    mpCurrentSettings->mpReflectionSettings->ResetOcclusionPlanes();

    ///////////////////////////
    //End of reflection clip plane
    if(pRelfMaterial->GetMaxReflectionDistance() > 0)
    {
        cVector3f vForward = mpCurrentFrustum->GetForward() * -1;
        float fMaxReflDist = pRelfMaterial->GetMaxReflectionDistance();
        cPlanef maxRelfctionDistPlane;

        ///////////////////////////////
        //Forward and normal is aligned, the normal of plane becomes inverse forward
        float fFDotN = cMath::Vector3Dot(vForward, vSurfaceNormal);
        if(fFDotN < -0.99999f)
        {
            cVector3f vClipNormal, vClipPoint;
            vClipNormal = vForward * -1;
            vClipPoint = mpCurrentFrustum->GetOrigin() + vForward * pRelfMaterial->GetMaxReflectionDistance();

            maxRelfctionDistPlane.FromNormalPoint(vClipNormal, vClipPoint);
        }
        ///////////////////////////////
        //Get the plane into camera space and then get a point where z=max reflection distance.
        //Note: Because of test above a and b in plane cannot be 0!
        else
        {
            cPlanef cameraSpacePlane = cMath::TransformPlane(mpCurrentFrustum->GetViewMatrix(), reflectPlane);

            cVector3f vPoint1 = cVector3f(0, 0, -fMaxReflDist);
            cVector3f vPoint2 = cVector3f(0, 0, -fMaxReflDist);

            //Vertical row (x always same)
            if(fabs(cameraSpacePlane.b) < 0.0001f)
            {
                vPoint1.x = (-cameraSpacePlane.c * -fMaxReflDist - cameraSpacePlane.d) / cameraSpacePlane.a;
                vPoint2 = vPoint1;
                vPoint2.y += 1;
            }
            //Horizontal row (y always same)
            else if(fabs(cameraSpacePlane.a) < 0.0001f)
            {
                vPoint1.y = (-cameraSpacePlane.c * -fMaxReflDist - cameraSpacePlane.d) / cameraSpacePlane.b;
                vPoint2 = vPoint1;
                vPoint2.x += 1;
            }
            //Oblique row (x and y changes)
            else
            {
                vPoint1.x = (-cameraSpacePlane.c * -fMaxReflDist - cameraSpacePlane.d) / cameraSpacePlane.a;
                vPoint2.y = (-cameraSpacePlane.c * -fMaxReflDist - cameraSpacePlane.d) / cameraSpacePlane.b;
            }

            cMatrixf mtxInvCamera = cMath::MatrixInverse(mpCurrentFrustum->GetViewMatrix());
            vPoint1 = cMath::MatrixMul(mtxInvCamera, vPoint1);
            vPoint2 = cMath::MatrixMul(mtxInvCamera, vPoint2);

            cVector3f vNormal = cMath::Vector3Cross(vPoint1 - vReflOrigin, vPoint2 - vReflOrigin);
            vNormal.Normalize();
            //make sure normal has correct sign!
            if(cMath::Vector3Dot(vSurfaceNormal, vNormal) < 0)
            {
                vNormal = vNormal * -1;
            }

            maxRelfctionDistPlane.FromNormalPoint(vNormal, vPoint1);
        }


        mpCurrentSettings->mpReflectionSettings->AddOcclusionPlane(maxRelfctionDistPlane);
    }

    //////////////////////////
    // Add screen rect Occlusion planes!
    if(mpCurrentSettings->mbClipReflectionScreenRect)
    {
        cVector3f vUp = reflectFrustum.GetViewMatrix().GetUp();
        cVector3f vRight = reflectFrustum.GetViewMatrix().GetRight();
        cVector3f vForward = reflectFrustum.GetViewMatrix().GetForward();
        cVector3f vOrigin = reflectFrustum.GetOrigin();

        float fNearPlane = reflectFrustum.GetNearPlane();
        float fHalfFovTan = tan(reflectFrustum.GetFOV() * 0.5f);
        float fNearTop =  fHalfFovTan * fNearPlane;
        float fNearRight = reflectFrustum.GetAspect() * fNearTop;

        cVector3f vMin, vMax;
        bool bNeedsClipRect = false;
        bool bVisible = cMath::GetNormalizedClipRectFromBV(vMin, vMax, *pReflectionObject->GetBoundingVolume(), &reflectFrustum, fHalfFovTan);
        if(bVisible)
        {
            if(mbLog)
            {
                Log("  Normalized Clip limits: (%s) -> (%s)\n", vMin.ToString().c_str(), vMax.ToString().c_str());
            }
            ////////////////////////////
            // Right
            if(vMax.x < 1)
            {
                cVector3f vNearPlanePos = vOrigin + vRight * (vMax.x * fNearRight) + vForward * -fNearPlane;
                cPlanef rightPlane;
                rightPlane.FromPoints(vOrigin, vNearPlanePos, vNearPlanePos + vUp);
                mpCurrentSettings->mpReflectionSettings->AddOcclusionPlane(rightPlane);
                bNeedsClipRect = true;
            }

            ////////////////////////////
            // Left
            if(vMin.x > -1)
            {
                cVector3f vNearPlanePos = vOrigin + vRight * (vMin.x * fNearRight) + vForward * -fNearPlane;
                cPlanef leftPlane;
                leftPlane.FromPoints(vOrigin, vNearPlanePos + vUp, vNearPlanePos);
                mpCurrentSettings->mpReflectionSettings->AddOcclusionPlane(leftPlane);
                bNeedsClipRect = true;
            }

            ////////////////////////////
            // Top
            if(vMax.y < 1)
            {
                cVector3f vNearPlanePos = vOrigin + vUp * (vMax.y * fNearTop) + vForward * -fNearPlane;
                cPlanef topPlane;
                topPlane.FromPoints(vOrigin, vNearPlanePos + vRight, vNearPlanePos);
                mpCurrentSettings->mpReflectionSettings->AddOcclusionPlane(topPlane);
                bNeedsClipRect = true;
            }

            ////////////////////////////
            // Bottom
            if(vMin.y > -1)
            {
                cVector3f vNearPlanePos = vOrigin + vUp * (vMin.y * fNearTop) + vForward * -fNearPlane;
                cPlanef bottomPlane;
                bottomPlane.FromPoints(vOrigin, vNearPlanePos, vNearPlanePos + vRight);
                mpCurrentSettings->mpReflectionSettings->AddOcclusionPlane(bottomPlane);
                bNeedsClipRect = true;
            }

            ////////////////////////////
            // Add a stencil rect!
            if(bNeedsClipRect)
            {
                cVector2l vFrameBufferSize = renderTarget.mpFrameBuffer->GetSize();
                cVector2l vRenderTargetSize;
                vRenderTargetSize.x = renderTarget.mvSize.x < 0 ? vFrameBufferSize.x : renderTarget.mvSize.x;
                vRenderTargetSize.y = renderTarget.mvSize.y < 0 ? vFrameBufferSize.y : renderTarget.mvSize.y;

                cRect2l clipRect;
                cMath::GetClipRectFromBV(clipRect, *pReflectionObject->GetBoundingVolume(), mpCurrentFrustum, vRenderTargetSize, fHalfFovTan);

                if(mbLog)
                {
                    Log("  Setting up scissor rect. pos: (%d, %d)  %d x %d\n", clipRect.x, clipRect.y, clipRect.w, clipRect.h);
                }

                mpCurrentSettings->mpReflectionSettings->mbUseScissorRect = true;
                mpCurrentSettings->mpReflectionSettings->mvScissorRectPos = cVector2l(clipRect.x, clipRect.y);
                mpCurrentSettings->mpReflectionSettings->mvScissorRectSize = cVector2l(clipRect.w, clipRect.h);
            }
        }
    }

    ///////////////////////////
    //Render
    if(mpCurrentSettings->mbLog)
    {
        Log("\n==============================\n= BEGIN RENDER REFLECTION\n==============================\n\n");
    }

    Render(dCurrentFrameTime, &reflectFrustum, mpCurrentWorld, mpCurrentSettings->mpReflectionSettings, &renderTarget, false, mpCallbackList);

    if(mpCurrentSettings->mbLog)
    {
        Log("\n==============================\n= END RENDER REFLECTION\n==============================\n\n");
    }


    ///////////////////////////
    //Set back to order!
    BeginRendering(    dCurrentFrameTime, pSaved_Frustum, mpCurrentWorld, pSaved_Settings, pSaved_RenderTarget,
                       bSaved_SendFrameBufferToPostEffects, mpCallbackList, false);


    SetAccumulationBuffer();

    //Set trans stuff
    SetDepthTest(true);
    SetDepthWrite(false);

    SetAlphaLimit(0.01f);
    SetAlphaMode(eMaterialAlphaMode_Trans);
}

//-----------------------------------------------------------------------

void cRendererDeferred::SetAccumulationBuffer()
{
    if(mpCurrentSettings->mbIsReflection)
    {
        SetFrameBuffer(mpReflectionBuffer, true);
    }
    else
    {
        SetFrameBuffer(mpAccumBuffer, true);
    }
}

//-----------------------------------------------------------------------

void cRendererDeferred::SetGBuffer(eGBufferComponents aComponents)
{
    int lType = mpCurrentSettings->mbIsReflection ? 1 : 0;
    SetFrameBuffer(mpGBuffer[lType][aComponents], true);
}

//-----------------------------------------------------------------------

iFrameBuffer *cRendererDeferred::GetGBufferFrameBuffer(eGBufferComponents aComponents)
{
    int lType = mpCurrentSettings->mbIsReflection ? 1 : 0;

    return mpGBuffer[lType][aComponents];
}

//-----------------------------------------------------------------------

iTexture *cRendererDeferred::GetBufferTexture(int alIdx)
{
    int lType = mpCurrentSettings->mbIsReflection ? 1 : 0;
    return mpGBufferTexture[lType][alIdx];
}

//-----------------------------------------------------------------------


void cRendererDeferred::RenderDeferredSkyBox()
{
    if(mpCurrentWorld == NULL || mpCurrentWorld->GetSkyBoxActive() == false)
    {
        return;
    }
    START_RENDER_PASS(DeferredSkyBox);

    SetGBuffer(eGBufferComponents_ColorAndDepth);


    //Debug, leave in for Luis or someone to test.
    //int lTargets1[] = {0,3};
    //mpLowLevelGraphics->SetFrameBufferDrawTargets(lTargets1,2);

    SetDepthTest(true);
    SetDepthWrite(false);
    SetBlendMode(eMaterialBlendMode_None);
    SetAlphaMode(eMaterialAlphaMode_Solid);
    SetChannelMode(eMaterialChannelMode_RGBA);

    /////////////////////////
    //Calculate and set matrix
    m_mtxSkyBox = cMatrixf::Identity;

    float fFarClip = mpCurrentFrustum->GetFarPlane();

    float fSide = sqrt((fFarClip * fFarClip) / 3) * 0.95f;
    m_mtxSkyBox.m[0][0] = fSide;
    m_mtxSkyBox.m[1][1] = fSide;
    m_mtxSkyBox.m[2][2] = fSide;

    m_mtxSkyBox.SetTranslation(mpCurrentFrustum->GetOrigin());

    SetMatrix(&m_mtxSkyBox);

    /////////////////////////
    //Program
    SetProgram(NULL);//mpSkyBoxProgram);

    /////////////////////////
    //Texture and vertex buffer
    SetTexture(0, mpCurrentWorld->GetSkyBoxTexture());
    SetTextureRange(NULL, 1);

    SetVertexBuffer(mpCurrentWorld->GetSkyBoxVertexBuffer());

    DrawCurrent();

    //Debug, leave in for Luis or someone to test.
    //int lTargets2[] = {0,1,2,3};
    //mpLowLevelGraphics->SetFrameBufferDrawTargets(lTargets2,4);

    END_RENDER_PASS();
}

//-----------------------------------------------------------------------


void cRendererDeferred::RenderGbufferContent()
{
    START_RENDER_PASS(GBufferContent);

    //Pure testing below
    SetDepthTest(false);
    SetDepthWrite(false);
    SetBlendMode(eMaterialBlendMode_None);
    SetAlphaMode(eMaterialAlphaMode_Solid);
    SetChannelMode(eMaterialChannelMode_RGBA);

    SetAccumulationBuffer();

    ClearFrameBuffer(eClearFrameBufferFlag_Depth | eClearFrameBufferFlag_Color, false);

    SetFlatProjection();
    SetProgram(NULL);

    SetTextureRange(NULL, 1);

    SetTexture(0, GetBufferTexture(0));
    DrawQuad(cVector2f(0, 0), cVector2f(0.5f, 0.5f), 0, mvScreenSizeFloat, true);
    SetTexture(0, GetBufferTexture(1));
    DrawQuad(cVector2f(0.5f, 0), cVector2f(0.5f, 0.5f), 0, mvScreenSizeFloat, true);
    SetTexture(0, GetBufferTexture(2));
    DrawQuad(cVector2f(0, 0.5f), cVector2f(0.5f, 0.5f), 0, mvScreenSizeFloat, true);

    if(mlNumOfGBufferTextures > 3)
    {
        SetTexture(0, GetBufferTexture(3));
        DrawQuad(cVector2f(0.5f, 0.5f), cVector2f(0.5f, 0.5f), 0, mvScreenSizeFloat, true);
    }

    SetNormalFrustumProjection();
    END_RENDER_PASS();
}

//-----------------------------------------------------------------------

static bool SortFunc_LightComplexity(const tDebugLightComplexity& aA, const tDebugLightComplexity& aB)
{
    return aA.first > aB.first;
}

void cRendererDeferred::UpdateDebugLightComplexity()
{
    mvDebugLightComplexity.clear();
    //No lights are set up in fullbright, the list is from before it
    if(mbFullbrightActive)
    {
        return;
    }

    for(size_t i = 0; i < mvTempDeferredLights.size(); ++i)
    {
        cDeferredLight *pLightData = mvTempDeferredLights[i];
        mvDebugLightComplexity.push_back(tDebugLightComplexity(GetLightComplexity(pLightData), pLightData->mpLight->GetName()));
    }

    //Most expensive first
    std::sort(mvDebugLightComplexity.begin(), mvDebugLightComplexity.end(), SortFunc_LightComplexity);
}

//-----------------------------------------------------------------------

void cRendererDeferred::RenderLightComplexity()
{
    if(mpGBuffer[0][eGBufferComponents_Normals] == NULL)
    {
        return;
    }
    START_RENDER_PASS(LightComplexity);

    /////////////////
    // Color map the data for better readablitiy
    SetDepthTest(false);
    SetMatrix(NULL);
    SetFrameBuffer(mpGBuffer[0][eGBufferComponents_Normals]);
    SetCullMode(eCullMode_CounterClockwise);

    SetBlendMode(eMaterialBlendMode_None);
    SetFlatProjection();
    SetTexture(0, mpAccumBufferTexture);
    SetTexture(1, GetBufferTexture(0));
    SetVertexBuffer(NULL);
    SetProgram(mpHeatMapProgram);

    DrawQuad(0, 1, 0, 1);

    /////////////
    // Render it back to accum buffer
    SetTextureRange(0, 0);
    SetAccumulationBuffer();
    SetProgram(NULL);
    SetTexture(0, GetBufferTexture(1));

    DrawQuad(0, 1, 0, mvScreenSizeFloat, true);

    /////////////
    // Reset states
    SetNormalFrustumProjection();
    END_RENDER_PASS();
}

//-----------------------------------------------------------------------

void cRendererDeferred::RenderOverdraw()
{
    if(mpGBuffer[0][eGBufferComponents_Normals] == NULL)
    {
        return;
    }
    START_RENDER_PASS(Overdraw);

    /////////////////
    // Render each translucent object with additive blending
    SetAccumulationBuffer();
    mpLowLevelGraphics->SetClearColor(cColor(0, 0));
    ClearFrameBuffer(eClearFrameBufferFlag_Color, true);

    SetDepthWrite(false);
    SetAlphaMode(eMaterialAlphaMode_Solid);
    SetBlendMode(eMaterialBlendMode_Add);
    SetNormalFrustumProjection();
    SetTextureRange(0, 0);
    SetProgram(mpOverdrawProgram);


    cRenderableVecIterator transIt = mpCurrentRenderList->GetArrayIterator(eRenderListType_Translucent);
    while(transIt.HasNext())
    {
        ///////////////
        // Set specific settings
        iRenderable *pObject = transIt.Next();
        cMatrixf *pMatrix = pObject->GetModelMatrix(mpCurrentFrustum);
        cMaterial *pMaterial = pObject->GetMaterial();
        SetDepthTest(pMaterial->GetDepthTest());

        //////////////
        // Update

        if(pObject->UpdateGraphicsForViewport(mpCurrentFrustum, dCurrentFrameTime) == false)
        {
            continue;
        }

        int lRenderCount = 1;

        if(pMaterial->HasTranslucentIllumination())
        {
            lRenderCount++;
        }

        if(pObject->UsesOcclusionQuery())
        {
            lRenderCount += 3;
            SetDepthTest(false);
        }

        pObject->RetrieveOcculsionQuery(this);

        ///////////////
        // Draw
        SetMatrix(pMatrix);
        SetVertexBuffer(pObject->GetVertexBuffer());

        while(lRenderCount-- > 0)
        {
            DrawCurrent();
        }
    }

    /////////////////
    // Color map the data for better readablitiy
    SetDepthTest(false);
    SetMatrix(NULL);
    SetFrameBuffer(mpGBuffer[0][eGBufferComponents_Normals]);
    SetCullMode(eCullMode_CounterClockwise);

    SetBlendMode(eMaterialBlendMode_None);
    SetFlatProjection();
    SetTexture(0, mpAccumBufferTexture);
    SetTexture(1, GetBufferTexture(0));
    SetVertexBuffer(NULL);
    SetProgram(mpHeatMapProgram);

    DrawQuad(0, 1, 0, 1);

    /////////////
    // Render it back to accum buffer
    SetTextureRange(0, 0);
    SetAccumulationBuffer();
    SetProgram(NULL);
    SetTexture(0, GetBufferTexture(1));

    DrawQuad(0, 1, 0, mvScreenSizeFloat, true);

    /////////////
    // Reset states
    SetNormalFrustumProjection();
    END_RENDER_PASS();
}

//-----------------------------------------------------------------------

void cRendererDeferred::RenderReflectionContent()
{
    START_RENDER_PASS(ReflectionContent);

    //Pure testing below
    SetDepthTest(false);
    SetDepthWrite(false);
    SetBlendMode(eMaterialBlendMode_None);
    SetAlphaMode(eMaterialAlphaMode_Solid);
    SetChannelMode(eMaterialChannelMode_RGBA);

    SetAccumulationBuffer();

    SetFlatProjection();
    SetProgram(NULL);

    SetTextureRange(NULL, 1);

    SetTexture(0, mpReflectionTexture);
    DrawQuad(cVector2f(0, 0), cVector2f(1, 1), 0, mvScreenSizeFloat / (float)mlReflectionSizeDiv, true);


    SetNormalFrustumProjection();
    END_RENDER_PASS();
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// LIGHT SHADER SELF-TEST
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

namespace
{
    //Render target is kLT_Size x kLT_Size pixels
    const int kLT_Size = 8;
    const int kLT_CellsPerRow = kLT_Size / 2;
    const int kLT_CellNum = kLT_CellsPerRow * kLT_CellsPerRow;
    const int kLT_FalloffMapSize = 256;
    const int kLT_GoboSize = 8;

    const float kLT_FarPlane = 50.0f;
    const float kLT_LightRadius = 8.0f;
    const float kLT_LightColor = 0.6f;
    const float kLT_SpecIntensity = 0.5f;
    const float kLT_SpecPower = 0.5f; //stored value, shader uses exp2(x*10)+1
    const float kLT_RefDepth = 0.1f;
    const float kLT_OneMinusCosHalfFOV = 0.5f; //60 degree half angle

    //Max allowed difference in 8 bit units
    const int kLT_ZeroTolerance = 3;
    const int kLT_UniformTolerance = 2;
    const int kLT_RepeatTolerance = 1;

    struct cLTCell
    {
        float mvNormal[3];
        float mfDepth;
        float mfDiffuse;
    };

    //Light direction (from surface to light) at the reference depth is (0.48, 0.36, 0.80)
    const cLTCell gvLTCells[kLT_CellNum] =
    {
        {{ 0.48f, 0.36f, 0.80f}, kLT_RefDepth, 1.0f}, // 0: N == L, brightest
        {{ 0.00f, 0.00f, 1.00f}, kLT_RefDepth, 1.0f}, // 1: N.L = 0.80
        {{ 1.00f, 0.00f, 0.00f}, kLT_RefDepth, 1.0f}, // 2: N.L = 0.48
        {{ 0.00f, 1.00f, 0.00f}, kLT_RefDepth, 1.0f}, // 3: N.L = 0.36
        {{-0.48f,-0.36f,-0.80f}, kLT_RefDepth, 1.0f}, // 4: facing away -> black
        {{-1.00f, 0.00f, 0.00f}, kLT_RefDepth, 1.0f}, // 5: facing away -> black
        {{ 0.00f,-1.00f, 0.00f}, kLT_RefDepth, 1.0f}, // 6: facing away -> black
        {{ 0.48f, 0.36f, 0.80f}, 0.50f,        1.0f}, // 7: outside light radius -> black
        {{ 0.48f, 0.36f, 0.80f}, 0.16f,        1.0f}, // 8: further away -> attenuated
        {{ 0.00f, 0.00f,-1.00f}, kLT_RefDepth, 1.0f}, // 9: facing away -> black
        {{ 0.80f, 0.00f, 0.60f}, kLT_RefDepth, 1.0f}, //10: N.L = 0.864
        {{ 0.00f, 0.60f, 0.80f}, kLT_RefDepth, 1.0f}, //11: N.L = 0.856
        {{ 0.48f, 0.36f, 0.80f}, kLT_RefDepth, 0.5f}, //12: darker albedo
        {{ 0.60f, 0.80f, 0.00f}, kLT_RefDepth, 1.0f}, //13: N.L = 0.576
        {{ 0.36f,-0.48f, 0.80f}, kLT_RefDepth, 1.0f}, //14: N.L = 0.64
        {{ 0.48f, 0.36f, 0.80f}, kLT_RefDepth, 1.0f}, //15: same as 0 (control)
    };

    //-----------------------------------------------------------------------

    enum eLTExpect
    {
        eLTExpect_Zero,     //must be black
        eLTExpect_Lit,      //must be clearly lit
        eLTExpect_Any,      //no absolute expectation
    };

    struct cLTReference
    {
        eLTExpect mExpect;
        float mfNDotL;
        float mfAtten;      //distance attenuation * spot falloff
        float mfDiffuse;
    };

    struct cLTTest
    {
        const char *msName;
        tFlag mlFlags;
        bool mbSpecular;
        bool mbSpot;
        bool mbShadow;
        bool mbShadowOccluded;
        int mlMergedVersion;    //Two lights only: index in gvMergedLightVersionFlags
        bool mbFirstLightLit;   //Two lights only: which of them is lit, the other one is black
    };

    //-----------------------------------------------------------------------

    unsigned char LTToByte(float afX)
    {
        int lX = (int)floor(afX * 255.0f + 0.5f);
        if(lX < 0)
        {
            lX = 0;
        }
        if(lX > 255)
        {
            lX = 255;
        }
        return (unsigned char)lX;
    }

    float LTFromByte(unsigned char alX)
    {
        return (float)alX / 255.0f;
    }

    void LTPackDepth(float afDepth, unsigned char *apOut)
    {
        float fX = afDepth * 255.0f;
        float fA = floor(fX);
        fX = (fX - fA) * 255.0f;
        float fB = floor(fX);
        float fC = fX - fB;

        apOut[0] = (unsigned char)fA;
        apOut[1] = (unsigned char)fB;
        apOut[2] = LTToByte(fC);
    }

    float LTUnpackDepth(const unsigned char *apIn)
    {
        return LTFromByte(apIn[0]) + LTFromByte(apIn[1]) / 255.0f + LTFromByte(apIn[2]) / (255.0f * 255.0f);
    }

    float LTDot(const float *apA, const float *apB)
    {
        return apA[0] * apB[0] + apA[1] * apB[1] + apA[2] * apB[2];
    }

    void LTNormalize(float *apV)
    {
        float fLen = sqrtf(LTDot(apV, apV));
        if(fLen > 0.00001f)
        {
            apV[0] /= fLen;
            apV[1] /= fLen;
            apV[2] /= fLen;
        }
    }

    void LTGetLightPos(float *apOut)
    {
        //Two units from the reference surface point along (0.48, 0.36, 0.80)
        apOut[0] = 0.48f * 2.0f;
        apOut[1] = 0.36f * 2.0f;
        apOut[2] = -kLT_FarPlane * kLT_RefDepth + 0.80f * 2.0f;
    }

    //-----------------------------------------------------------------------

    /**
     * Fills the G-buffer data (RGBA8, kLT_Size x kLT_Size) the same way as the
     * 32 bit G-buffer shaders would, and computes reference values from the
     * quantized data so the CPU sees exactly what the GPU sees.
     */
    void LTBuildGBuffer(unsigned char *apColor, unsigned char *apNormal, unsigned char *apDepth, unsigned char *apExtra)
    {
        for(int y = 0; y < kLT_Size; ++y)
        {
            for(int x = 0; x < kLT_Size; ++x)
            {
                const cLTCell &cell = gvLTCells[(y / 2) * kLT_CellsPerRow + (x / 2)];
                int lOffset = (y * kLT_Size + x) * 4;

                float vNormal[3] = {cell.mvNormal[0], cell.mvNormal[1], cell.mvNormal[2]};
                LTNormalize(vNormal);

                apColor[lOffset + 0] = LTToByte(cell.mfDiffuse);
                apColor[lOffset + 1] = LTToByte(cell.mfDiffuse);
                apColor[lOffset + 2] = LTToByte(cell.mfDiffuse);
                apColor[lOffset + 3] = 255;

                for(int i = 0; i < 3; ++i)
                {
                    apNormal[lOffset + i] = LTToByte(vNormal[i] * 0.5f + 0.5f);
                }
                apNormal[lOffset + 3] = LTToByte(kLT_SpecIntensity); //3 targets: specular intensity

                LTPackDepth(cell.mfDepth, &apDepth[lOffset]);
                apDepth[lOffset + 3] = LTToByte(kLT_SpecPower);      //3 targets: specular power

                apExtra[lOffset + 0] = LTToByte(kLT_SpecIntensity);  //4 targets
                apExtra[lOffset + 1] = LTToByte(kLT_SpecPower);
                apExtra[lOffset + 2] = 0;
                apExtra[lOffset + 3] = 0;
            }
        }
    }

    //-----------------------------------------------------------------------

    void LTBuildReference(const cLTTest &aTest, const unsigned char *apNormal, const unsigned char *apDepth,
                          cLTReference *apRef)
    {
        float vLightPos[3];
        LTGetLightPos(vLightPos);

        for(int c = 0; c < kLT_CellNum; ++c)
        {
            //First pixel of the cell
            int lX = (c % kLT_CellsPerRow) * 2;
            int lY = (c / kLT_CellsPerRow) * 2;
            int lOffset = (lY * kLT_Size + lX) * 4;

            float fDepth = LTUnpackDepth(&apDepth[lOffset]);
            float vPos[3] = {0, 0, -kLT_FarPlane * fDepth};

            float vNormal[3];
            for(int i = 0; i < 3; ++i)
            {
                vNormal[i] = LTFromByte(apNormal[lOffset + i]) * 2.0f - 1.0f;
            }
            if(aTest.mbSpecular)
            {
                LTNormalize(vNormal);
            }

            //Attenuation (falloff map is 1 - x)
            float vLightDir[3];
            for(int i = 0; i < 3; ++i)
            {
                vLightDir[i] = (vLightPos[i] - vPos[i]) / kLT_LightRadius;
            }
            float fAtten = 1.0f - LTDot(vLightDir, vLightDir);
            if(fAtten < 0)
            {
                fAtten = 0;
            }
            LTNormalize(vLightDir);

            //Spot falloff, the test light points straight at the reference cell
            if(aTest.mbSpot)
            {
                float vForward[3] = {0.48f, 0.36f, 0.80f};
                float fSpot = 1.0f - (1.0f - LTDot(vLightDir, vForward)) / kLT_OneMinusCosHalfFOV;
                fAtten *= fSpot < 0 ? 0 : fSpot;
            }

            float fNDotL = LTDot(vLightDir, vNormal);

            //Half vector (eye is at origin, pos is on the -z axis)
            float vHalf[3] = {vLightDir[0], vLightDir[1], vLightDir[2] + 1.0f};
            LTNormalize(vHalf);
            float fHDotN = LTDot(vHalf, vNormal);

            cLTReference &ref = apRef[c];
            ref.mfNDotL = fNDotL;
            ref.mfAtten = fAtten;
            ref.mfDiffuse = gvLTCells[c].mfDiffuse;

            if(aTest.mbShadowOccluded || fAtten <= 0.0f ||
               (fNDotL < 0.0f && (aTest.mbSpecular == false || fHDotN < 0.0f)))
            {
                ref.mExpect = eLTExpect_Zero;
            }
            else if(fAtten > 0.1f && fNDotL > 0.3f)
            {
                ref.mExpect = eLTExpect_Lit;
            }
            else
            {
                ref.mExpect = eLTExpect_Any;
            }
        }
    }

    //-----------------------------------------------------------------------

    float LTCellValue(const unsigned char *apPixels, int alCell)
    {
        int lX = (alCell % kLT_CellsPerRow) * 2;
        int lY = (alCell / kLT_CellsPerRow) * 2;

        float fSum = 0;
        for(int y = lY; y < lY + 2; ++y)
        {
            for(int x = lX; x < lX + 2; ++x)
            {
                const unsigned char *pPix = &apPixels[(y * kLT_Size + x) * 4];
                fSum += (float)pPix[0] + (float)pPix[1] + (float)pPix[2];
            }
        }
        return fSum / 12.0f;
    }

    int LTCellMaxChannel(const unsigned char *apPixels, int alCell)
    {
        int lX = (alCell % kLT_CellsPerRow) * 2;
        int lY = (alCell / kLT_CellsPerRow) * 2;

        int lMax = 0;
        for(int y = lY; y < lY + 2; ++y)
        {
            for(int x = lX; x < lX + 2; ++x)
            {
                const unsigned char *pPix = &apPixels[(y * kLT_Size + x) * 4];
                for(int i = 0; i < 3; ++i)
                {
                    lMax = pPix[i] > lMax ? pPix[i] : lMax;
                }
            }
        }
        return lMax;
    }

    int LTCellSpread(const unsigned char *apPixels, int alCell)
    {
        int lX = (alCell % kLT_CellsPerRow) * 2;
        int lY = (alCell / kLT_CellsPerRow) * 2;

        int lSpread = 0;
        for(int i = 0; i < 3; ++i)
        {
            int lMin = 255, lMax = 0;
            for(int y = lY; y < lY + 2; ++y)
            {
                for(int x = lX; x < lX + 2; ++x)
                {
                    int lVal = apPixels[(y * kLT_Size + x) * 4 + i];
                    lMin = lVal < lMin ? lVal : lMin;
                    lMax = lVal > lMax ? lVal : lMax;
                }
            }
            lSpread = (lMax - lMin) > lSpread ? (lMax - lMin) : lSpread;
        }
        return lSpread;
    }

    //-----------------------------------------------------------------------

    bool LTCheckResult(const cLTTest &aTest, const cLTReference *apRef, const unsigned char *apPixels,
                       bool abTestNormals, tString &asReason)
    {
        float vValue[kLT_CellNum];
        for(int c = 0; c < kLT_CellNum; ++c)
        {
            vValue[c] = LTCellValue(apPixels, c);
        }

        ////////////////////////
        // Every 2x2 cell has identical input, output must be identical too
        for(int c = 0; c < kLT_CellNum; ++c)
        {
            int lSpread = LTCellSpread(apPixels, c);
            if(lSpread > kLT_UniformTolerance)
            {
                asReason = "cell " + cString::ToString(c) + " is not uniform (spread " + cString::ToString(lSpread) + ")";
                return false;
            }
        }

        ////////////////////////
        // Identical data in different places of the screen
        if(fabs(vValue[0] - vValue[15]) > (float)kLT_UniformTolerance)
        {
            asReason = "identical cells 0 and 15 differ (" + cString::ToString(vValue[0]) + " vs " + cString::ToString(vValue[15]) + ")";
            return false;
        }

        ////////////////////////
        // Absolute expectations
        for(int c = 0; c < kLT_CellNum; ++c)
        {
            if(abTestNormals == false && apRef[c].mfAtten > 0.0f && aTest.mbShadowOccluded == false)
            {
                continue; //Normal independent shader lights everything in range
            }

            if(apRef[c].mExpect == eLTExpect_Zero)
            {
                int lMax = LTCellMaxChannel(apPixels, c);
                if(lMax > kLT_ZeroTolerance)
                {
                    asReason = "cell " + cString::ToString(c) + " must be black but is " + cString::ToString(lMax) +
                               " (N.L " + cString::ToString(apRef[c].mfNDotL) + ")";
                    return false;
                }
            }
            else if(apRef[c].mExpect == eLTExpect_Lit)
            {
                if(vValue[c] < 6.0f)
                {
                    asReason = "cell " + cString::ToString(c) + " must be lit but is " + cString::ToString(vValue[c]) +
                               " (N.L " + cString::ToString(apRef[c].mfNDotL) + ")";
                    return false;
                }
            }
        }

        if(aTest.mbShadowOccluded)
        {
            return true;
        }

        ////////////////////////
        // Darker albedo must be darker
        if(vValue[12] > vValue[0] - 4.0f)
        {
            asReason = "albedo has no effect (cell 12 " + cString::ToString(vValue[12]) + " vs cell 0 " + cString::ToString(vValue[0]) + ")";
            return false;
        }

        ////////////////////////
        // Relative checks against cell 0 (N == L, full albedo).
        // Specular adds a term that does not follow N.L, so only without it.
        if(aTest.mbSpecular == false && vValue[0] > 0.0f)
        {
            for(int c = 1; c < kLT_CellNum; ++c)
            {
                if(apRef[c].mExpect != eLTExpect_Lit || gvLTCells[c].mfDiffuse != gvLTCells[0].mfDiffuse)
                {
                    continue;
                }

                float fAttenRatio = apRef[c].mfAtten / apRef[0].mfAtten;
                float fNDotLRatio = abTestNormals ? apRef[c].mfNDotL / apRef[0].mfNDotL : 1.0f;
                if(fNDotLRatio > 1.0f)
                {
                    fNDotLRatio = 1.0f;
                }

                //Linear lighting gives N.L^1, the atrim shader N.L^0.625
                //Allow a generous exponent range around that
                float fMin = fAttenRatio * powf(fNDotLRatio, 1.3f) - 0.06f;
                float fMax = fAttenRatio * powf(fNDotLRatio, 0.4f) + 0.06f;
                float fActual = vValue[c] / vValue[0];

                if(fActual < fMin || fActual > fMax)
                {
                    asReason = "cell " + cString::ToString(c) + " brightness ratio " + cString::ToString(fActual) +
                               " outside [" + cString::ToString(fMin) + ", " + cString::ToString(fMax) + "]" +
                               " (N.L " + cString::ToString(apRef[c].mfNDotL) + ")";
                    return false;
                }
            }
        }

        return true;
    }
}

//-----------------------------------------------------------------------

void cRendererDeferred::AddLightProgramDefaultVars(cParserVarContainer &aVars)
{
    //Shadow variables
    aVars.Add("ShadowJitterLookupMul", 1.0f / (float)mlShadowJitterSize);
    aVars.Add("ShadowJitterSamplesDiv2", mlShadowJitterSamples / 2);
    aVars.Add("ShadowJitterSamples", mlShadowJitterSamples);
    if(mShadowFilter == eDeferredShadowFilter_Grid)
    {
        aVars.Add("ShadowFilter_Grid");
    }
    aVars.Add("ShadowGridSize", mlShadowGridSize);

    if(mShadowMapQuality == eShadowMapQuality_Ultra)
    {
        aVars.Add("ShadowMapQuality_Ultra");
    }
    if(mShadowMapQuality == eShadowMapQuality_High)
    {
        aVars.Add("ShadowMapQuality_High");
    }
    if(mShadowMapQuality == eShadowMapQuality_Medium)
    {
        aVars.Add("ShadowMapQuality_Medium");
    }
    if(mShadowMapQuality == eShadowMapQuality_Low)
    {
        aVars.Add("ShadowMapQuality_Low");
    }

    //Vertex shader will handles deferred lights
    aVars.Add("DeferredLight");

    //Without stencil, gobo spotlights must clip to their frustum in the shader
    if(mbStencilAvailable == false)
    {
        aVars.Add("NoStencilLightClip");
    }

    //Deferred renderer type
    if(mGBufferType == eDeferredGBuffer_32Bit)
    {
        aVars.Add("Deferred_32bit", "");
    }
    else
    {
        aVars.Add("Deferred_64bit", "");
    }

    if(mlNumOfGBufferTextures == 4)
    {
        aVars.Add("RenderTargets_4", "");
    }
    else
    {
        aVars.Add("RenderTargets_3", "");
    }
}

//-----------------------------------------------------------------------

void cRendererDeferred::CreateAccumAndReflectionTextures(const cVector2l& avReflectionSize)
{
    ////////////////////////////////////
    //Create Accumulation texture
    mpAccumBufferTexture = mpGraphics->CreateTexture("AccumBuffer", eTextureType_Rect, eTextureUsage_RenderTarget);
    mpAccumBufferTexture->CreateFromRawData(cVector3l(mvScreenSize.x, mvScreenSize.y, 0), ePixelFormat_RGBA, NULL);
    mpAccumBufferTexture->SetWrapSTR(eTextureWrap_ClampToEdge);

    ////////////////////////////////////
    //Create Reflection texture
    mpReflectionTexture = CreateRenderTexture("ReflectionTexture", avReflectionSize, ePixelFormat_RGBA);
}

//-----------------------------------------------------------------------

void cRendererDeferred::AttachGBufferDepth(iFrameBuffer *apBuffer, int alType)
{
    if(mbHardwareDepthActive)
    {
        apBuffer->SetDepthTexture2D(mpGBufferTexture[alType][2]);
    }
    else
    {
        apBuffer->SetDepthStencilBuffer(mpDepthStencil[alType]);
    }
}

//-----------------------------------------------------------------------

//Hardware depth: the shaders get the linear depth (distance / far plane, as in the
//packed depth target) as 1 / dot(vec4(depth, gl_FragCoord.xy, 1), avDepthUnproject).
//
//For the pixel ray through the far plane point (x, y, -f):
//  x = f * (ndcX + P02) / P00,  y = f * (ndcY + P12) / P11
//  linear depth = P23 / (f * (ndcZ + P22) - P20 * x - P21 * y),  ndcZ = 2 * depth - 1
//P20 and P21 are only non zero for the oblique near plane of reflections. All of it
//is linear in depth and gl_FragCoord, so it folds into one vec4.
void cRendererDeferred::UpdateDepthUnproject()
{
    const cMatrixf& mtxProj = mpCurrentFrustum->GetProjectionMatrix();
    float fFar = mpCurrentFrustum->GetFarPlane();

    float fP00 = mtxProj.m[0][0], fP02 = mtxProj.m[0][2];
    float fP11 = mtxProj.m[1][1], fP12 = mtxProj.m[1][2];
    float fP20 = mtxProj.m[2][0], fP21 = mtxProj.m[2][1], fP22 = mtxProj.m[2][2], fP23 = mtxProj.m[2][3];

    if(fabsf(fP23) < 1e-12f || fabsf(fP00) < 1e-12f || fabsf(fP11) < 1e-12f || mvRenderTargetSize.x <= 0 || mvRenderTargetSize.y <= 0)
    {
        //Not a perspective projection, everything ends up at the far plane
        mvDepthUnproject[0] = 0;
        mvDepthUnproject[1] = 0;
        mvDepthUnproject[2] = 0;
        mvDepthUnproject[3] = 1;
        return;
    }

    //Viewport, as set in cLowLevelGraphicsSDL::SetCurrentFrameBuffer (GL y goes up from the bottom)
    iFrameBuffer *pBuffer = GetGBufferFrameBuffer(eGBufferComponents_Full);
    cVector2l vBufferSize = pBuffer ? pBuffer->GetSize() : mvScreenSize;
    float fViewW = (float)mvRenderTargetSize.x;
    float fViewH = (float)mvRenderTargetSize.y;
    float fViewX = (float)mpCurrentRenderTarget->mvPos.x;
    float fViewY = (float)(vBufferSize.y - mvRenderTargetSize.y - mpCurrentRenderTarget->mvPos.y);

    //ndc = gl_FragCoord * mul + add
    float fMulX = 2.0f / fViewW;
    float fAddX = -2.0f * fViewX / fViewW - 1.0f;
    float fMulY = 2.0f / fViewH;
    float fAddY = -2.0f * fViewY / fViewH - 1.0f;

    float fRayX = fP20 * fFar / fP00;
    float fRayY = fP21 * fFar / fP11;

    float fDepth = 2.0f * fFar;
    float fFragX = -fRayX * fMulX;
    float fFragY = -fRayY * fMulY;
    float fConst = fFar * (fP22 - 1.0f) - fRayX * (fAddX + fP02) - fRayY * (fAddY + fP12);

    mvDepthUnproject[0] = fDepth / fP23;
    mvDepthUnproject[1] = fFragX / fP23;
    mvDepthUnproject[2] = fFragY / fP23;
    mvDepthUnproject[3] = fConst / fP23;
}

//-----------------------------------------------------------------------

bool cRendererDeferred::ShaderFileHasText(const tString& asFile, const tString& asText)
{
    const tWString& sPath = mpResources->GetFileSearcher()->GetFilePath(asFile);
    if(sPath == _W(""))
    {
        return false;
    }
    FILE *pFile = cPlatform::OpenFile(sPath, _W("rb"));
    if(pFile == NULL)
    {
        return false;
    }
    tString sData;
    char vBuffer[4096];
    size_t lRead;
    while((lRead = fread(vBuffer, 1, sizeof(vBuffer), pFile)) > 0)
    {
        sData.append(vBuffer, lRead);
    }
    fclose(pFile);

    return sData.find(asText) != tString::npos;
}

//-----------------------------------------------------------------------

bool cRendererDeferred::CanUseHardwareDepth()
{
    tString sReason = "";
    const char *vShaders[] = { msLiteLightFragShader.c_str(), "deferred_fog_frag.glsl", "deferred_light_box_frag.glsl" };

    if(mGBufferType != eDeferredGBuffer_32Bit)
    {
        sReason = "only works with the 32 bit G-buffer (GBufferType=0)";
    }
    else if(mpResources->GetFileSearcher()->GetFilePath(msLiteLightFragShader) == _W(""))
    {
        sReason = "lite light shader '" + msLiteLightFragShader + "' is missing";
    }
    else if(mpResources->GetFileSearcher()->GetFilePath("_test_hardware_depth_vtx.glsl") == _W("") ||
            mpResources->GetFileSearcher()->GetFilePath("_test_hardware_depth_frag.glsl") == _W(""))
    {
        sReason = "self-test shaders '_test_hardware_depth_vtx/frag.glsl' are missing";
    }
    else
    {
        for(int i = 0; i < 3; ++i)
        {
            if(ShaderFileHasText(vShaders[i], "HardwareDepth") == false)
            {
                sReason = tString("'") + vShaders[i] + "' has no HardwareDepth support (old shader file?)";
                break;
            }
        }
    }

    if(sReason == "")
    {
        if(TestHardwareDepth(sReason))
        {
            Log(" Hardware depth: self-test passed\n");
            return true;
        }
        sReason = "self-test failed: " + sReason;
    }

    Warning("Hardware depth G-buffer mode is not used (%s), using the normal G-buffer\n", sReason.c_str());
    return false;
}

//-----------------------------------------------------------------------

//Like a frame: write depth into a depth texture, then (as the light pass does) draw with
//that texture attached, depth test on and depth write off, sampling it in the shader.
//Reading a texture that is attached to the bound frame buffer is not defined by GL 2.0,
//so this checks that the driver gives the right depth and still does the depth test.
bool cRendererDeferred::TestHardwareDepth(tString &asReason)
{
    const int lTestWidth = 64;
    const int lTestHeight = 4;
    cVector2l vSize(lTestWidth, lTestHeight);

    iTexture *pColorTexture = CreateRenderTexture("HardwareDepthTest_Color", vSize, ePixelFormat_RGBA, eTextureFilter_Nearest);
    iTexture *pDepthTexture = CreateRenderTexture("HardwareDepthTest_Depth", vSize, ePixelFormat_Depth24, eTextureFilter_Nearest);
    iFrameBuffer *pBuffer = mpGraphics->CreateFrameBuffer("HardwareDepthTest");
    pBuffer->SetTexture2D(0, pColorTexture);
    pBuffer->SetDepthTexture2D(pDepthTexture);

    cParserVarContainer vars;
    iGpuProgram *pWriteProgram = mpGraphics->CreateGpuProgramFromShaders("HardwareDepthTestWrite", "_test_hardware_depth_vtx.glsl",
                                 "_test_hardware_depth_frag.glsl", &vars);
    vars.Add("ReadDepth");
    iGpuProgram *pReadProgram = mpGraphics->CreateGpuProgramFromShaders("HardwareDepthTestRead", "_test_hardware_depth_vtx.glsl",
                                "_test_hardware_depth_frag.glsl", &vars);

    bool bPassed = true;
    if(pBuffer->CompileAndValidate() == false)
    {
        asReason = "frame buffer with a depth texture is not complete";
        bPassed = false;
    }
    else if(pWriteProgram == NULL || pReadProgram == NULL)
    {
        asReason = "test program does not compile/link";
        bPassed = false;
    }

    if(bPassed)
    {
        mpLowLevelGraphics->SetDepthTestActive(false);
        mpLowLevelGraphics->SetDepthWriteActive(false);
        mpLowLevelGraphics->SetCullActive(false);
        mpLowLevelGraphics->SetBlendActive(false);
        mpLowLevelGraphics->SetAlphaTestActive(false);
        mpLowLevelGraphics->SetStencilActive(false);
        mpLowLevelGraphics->SetScissorActive(false);
        mpLowLevelGraphics->SetColorWriteActive(true, true, true, true);
        for(int i = 0; i < 8; ++i)
        {
            mpLowLevelGraphics->SetTexture(i, NULL);
        }

        //Pixels that fail the depth test stay magenta
        mpLowLevelGraphics->SetCurrentFrameBuffer(pBuffer);
        mpLowLevelGraphics->SetClearColor(cColor(1, 0, 1, 1));
        mpLowLevelGraphics->SetClearDepth(1.0f);
        mpLowLevelGraphics->SetDepthWriteActive(true);
        mpLowLevelGraphics->ClearFrameBuffer(eClearFrameBufferFlag_Color | eClearFrameBufferFlag_Depth);

        //Pass 1: depth only, a slope from window depth 0.25 (left) to 0.75 (right)
        tVertexVec vSlope;
        vSlope.push_back(cVertex(cVector3f(-1, -1, -0.5f), 0, cColor(1, 1)));
        vSlope.push_back(cVertex(cVector3f( 1, -1,  0.5f), 0, cColor(1, 1)));
        vSlope.push_back(cVertex(cVector3f( 1,  1,  0.5f), 0, cColor(1, 1)));
        vSlope.push_back(cVertex(cVector3f(-1,  1, -0.5f), 0, cColor(1, 1)));

        pWriteProgram->Bind();
        mpLowLevelGraphics->SetDepthTestActive(true);
        mpLowLevelGraphics->SetDepthTestFunc(eDepthTestFunc_Always);
        mpLowLevelGraphics->SetColorWriteActive(false, false, false, false);
        mpLowLevelGraphics->DrawQuad(vSlope);
        pWriteProgram->UnBind();

        //Pass 2: like a light, a flat quad at depth 0.5 with "greater or equal" passes on the left half only.
        tVertexVec vFlat;
        vFlat.push_back(cVertex(cVector3f(-1, -1, 0), 0, cColor(1, 1)));
        vFlat.push_back(cVertex(cVector3f( 1, -1, 0), 0, cColor(1, 1)));
        vFlat.push_back(cVertex(cVector3f( 1,  1, 0), 0, cColor(1, 1)));
        vFlat.push_back(cVertex(cVector3f(-1,  1, 0), 0, cColor(1, 1)));

        mpLowLevelGraphics->SetDepthWriteActive(false);
        mpLowLevelGraphics->SetDepthTestFunc(eDepthTestFunc_GreaterOrEqual);
        mpLowLevelGraphics->SetColorWriteActive(true, true, true, true);
        mpLowLevelGraphics->SetTexture(0, pDepthTexture);
        pReadProgram->Bind();
        mpLowLevelGraphics->DrawQuad(vFlat);
        pReadProgram->UnBind();
        mpLowLevelGraphics->SetTexture(0, NULL);

        mpLowLevelGraphics->SetDepthTestActive(false);
        mpLowLevelGraphics->SetDepthTestFunc(eDepthTestFunc_LessOrEqual);

        ////////////////////
        //Read back one row
        cBitmap *pBitmap = mpLowLevelGraphics->CopyFrameBufferToBitmap(0, cVector2l(lTestWidth, 1));
        if(pBitmap == NULL || pBitmap->GetData(0, 0) == NULL || pBitmap->GetData(0, 0)->mlSize < lTestWidth * 4)
        {
            asReason = "could not read back the result";
            bPassed = false;
        }
        else
        {
            unsigned char *pData = pBitmap->GetData(0, 0)->mpData;
            for(int x = 0; x < lTestWidth; ++x)
            {
                float fT = ((float)x + 0.5f) / (float)lTestWidth;
                //Skip the pixels where the slope crosses 0.5, both results are fine there.
                if(fabsf(fT - 0.5f) < 3.0f / (float)lTestWidth)
                {
                    continue;
                }

                unsigned char *pPixel = &pData[x * 4];
                bool bMagenta = pPixel[0] == 255 && pPixel[1] == 0 && pPixel[2] == 255;
                if(fT > 0.5f)
                {
                    if(bMagenta == false)
                    {
                        asReason = "depth test does not work while the depth texture is read (pixel " + cString::ToString(x) + ")";
                        bPassed = false;
                        break;
                    }
                    continue;
                }

                float fExpected = 0.25f + 0.5f * fT;
                float fGot = (float)pPixel[0] / 255.0f + (float)pPixel[1] / (255.0f * 255.0f);
                if(bMagenta || fabsf(fGot - fExpected) > 0.002f)
                {
                    asReason = "wrong depth read (pixel " + cString::ToString(x) + ": " + cString::ToString(fGot) +
                               " instead of " + cString::ToString(fExpected) + ")";
                    bPassed = false;
                    break;
                }
            }
        }
        if(pBitmap)
        {
            hplDelete(pBitmap);
        }

        mpLowLevelGraphics->SetCurrentFrameBuffer(NULL);
        mpLowLevelGraphics->SetClearColor(cColor(0, 0));
        mpLowLevelGraphics->SetDepthTestActive(true);
        mpLowLevelGraphics->SetDepthWriteActive(true);
        mpLowLevelGraphics->SetCullActive(true);
    }

    if(pWriteProgram)
    {
        mpGraphics->DestroyGpuProgram(pWriteProgram);
    }
    if(pReadProgram)
    {
        mpGraphics->DestroyGpuProgram(pReadProgram);
    }
    mpGraphics->DestroyFrameBuffer(pBuffer);
    mpGraphics->DestroyTexture(pColorTexture);
    mpGraphics->DestroyTexture(pDepthTexture);

    return bPassed;
}

//-----------------------------------------------------------------------

//Lite light shader never reads normals, so the normals target is dropped.
//Two layouts, both checked on start-up by writing and reading back depth (some
//drivers do not write a moved target): compact (depth on attachment 1) and
//sparse (depth stays on attachment 2, nothing on 1). If both fail, 3 targets are kept.
//Texture indices are unchanged, so GetBufferTexture(2) is still depth.
bool cRendererDeferred::SetupLiteGBuffer()
{
    //An older G-buffer shader (from before the lite layout) writes normals where depth is expected.
    if(GBufferShaderSupportsLite() == false)
    {
        Warning("Lite G-Buffer: 'deferred_gbuffer_solid_frag.glsl' has no GBufferLite support (old shader file?), keeping 3 render targets\n");
        return true;
    }

    //The existing frame buffers are changed in place (not recreated), so the
    //driver sees the same objects, created in the same order, as with 3 targets.
    const char *vLayoutNames[2] = {"compact", "sparse"};
    for(int lLayout = 0; lLayout < 2; ++lLayout)
    {
        bool bSparse = lLayout == 1;
        int lDepthSlot = bSparse ? 2 : 1;

        bool bOk = true;
        for(int type = 0; type < 2; ++type)
        {
            iFrameBuffer *pBuffer = mpGBuffer[type][eGBufferComponents_Full];
            pBuffer->SetTexture2D(1, NULL);
            pBuffer->SetTexture2D(2, NULL);
            pBuffer->SetTexture2D(lDepthSlot, mpGBufferTexture[type][2]);
            if(pBuffer->CompileAndValidate() == false)
            {
                bOk = false;
            }
        }

        tString sReason = bOk ? "" : "frame buffer is not complete";
        if(bOk)
        {
            bOk = TestLiteGBufferLayout(mpGBuffer[0][eGBufferComponents_Full], bSparse, sReason);
        }

        if(bOk == false)
        {
            Log(" Lite G-Buffer %s layout: FAILED - %s\n", vLayoutNames[lLayout], sReason.c_str());
            continue;
        }

        for(int type = 0; type < 2; ++type)
        {
            mpGraphics->DestroyFrameBuffer(mpGBuffer[type][eGBufferComponents_Normals]);
            mpGBuffer[type][eGBufferComponents_Normals] = NULL;
            mpGraphics->DestroyTexture(mpGBufferTexture[type][1]);
            mpGBufferTexture[type][1] = NULL;
        }

        mbLiteGBufferActive = true;
        mbLiteGBufferSparse = bSparse;
        Log(" Lite G-Buffer: color and depth only (2 render targets, %s layout)\n", vLayoutNames[lLayout]);
        return true;
    }

    //Back to the 3 target layout
    for(int type = 0; type < 2; ++type)
    {
        iFrameBuffer *pBuffer = mpGBuffer[type][eGBufferComponents_Full];
        pBuffer->SetTexture2D(1, NULL);
        pBuffer->SetTexture2D(2, NULL);
        pBuffer->SetTexture2D(1, mpGBufferTexture[type][1]);
        pBuffer->SetTexture2D(2, mpGBufferTexture[type][2]);
        if(pBuffer->CompileAndValidate() == false)
        {
            Error("Could not restore G-Buffer frame buffer type: %d!\n", type);
            return false;
        }
    }
    Warning("Lite G-Buffer: no layout works on this driver, keeping 3 render targets\n");
    return true;
}

//-----------------------------------------------------------------------

//The lite G-buffer has no normal target, but the alpha of the two targets that the lite light
//shader reads anyway is unused: the normal goes there, packed in two 8 bit values.
//Without it, lights behind a wall light up the front of it (N.L is what keeps it dark).
void cRendererDeferred::SetupLiteNormals()
{
    if(mbLiteGBufferActive == false)
    {
        return;
    }
    if(mbLiteNormalsAllowed == false)
    {
        Log(" Lite normals: off (LiteNormals=\"false\" in config)\n");
        return;
    }
    if(ShaderFileHasText("deferred_gbuffer_solid_frag.glsl", "GBufferLiteNormals") == false ||
            ShaderFileHasText(msActiveLightFragShader, "LiteNormals") == false ||
            mpResources->GetFileSearcher()->GetFilePath("_test_deferred_light_vtx.glsl") == _W(""))
    {
        Warning("Lite normals: off, not supported by the shader files (old files?)\n");
        return;
    }

    //Some drivers (Radeon 9550) get certain light shaders wrong, so check this one too
    const int lPrevMergedLightVersion = mlMergedLightVersion;
    if(RunLightShaderSelfTest(msActiveLightFragShader, true, false, NULL, NULL, true))
    {
        mbLiteNormalsActive = true;
        Log(" Lite normals: on (packed in the alpha of the color and depth targets)\n");
    }
    else
    {
        Warning("Lite normals: off (failed the self-test), lights ignore which way surfaces face\n");
        mlMergedLightVersion = lPrevMergedLightVersion; //That test was for the shader with normals
    }
}

//-----------------------------------------------------------------------

bool cRendererDeferred::GBufferShaderSupportsLite()
{
    const tWString& sPath = mpResources->GetFileSearcher()->GetFilePath("deferred_gbuffer_solid_frag.glsl");
    if(sPath == _W(""))
    {
        return false;
    }
    FILE *pFile = cPlatform::OpenFile(sPath, _W("rb"));
    if(pFile == NULL)
    {
        return false;
    }
    tString sData;
    char vBuffer[4096];
    size_t lRead;
    while((lRead = fread(vBuffer, 1, sizeof(vBuffer), pFile)) > 0)
    {
        sData.append(vBuffer, lRead);
    }
    fclose(pFile);

    Log(" Lite G-Buffer: using G-buffer shader '%s'\n", cString::To8Char(sPath).c_str());
    return sData.find("GBufferLiteSparse") != tString::npos;
}

//-----------------------------------------------------------------------

bool cRendererDeferred::TestLiteGBufferLayout(iFrameBuffer *apBuffer, bool abSparse, tString &asReason)
{
    const int lTestWidth = 64;

    cProgramComboFeature vFeatures[] = { cProgramComboFeature("DepthTarget_2", kPC_FragmentBit) };
    cProgramComboManager *pComboManager = hplNew(cProgramComboManager, ("GBufferLiteTest", mpGraphics, mpResources, 1));
    {
        cParserVarContainer defaultVars;
        pComboManager->SetupGenerateProgramData(0, "GBufferLiteTest", "_test_deferred_light_vtx.glsl", "_test_gbuffer_lite_frag.glsl",
                                                vFeatures, 1, defaultVars);
    }
    iGpuProgram *pProgram = pComboManager->GenerateProgram(0, abSparse ? eFlagBit_0 : 0);

    bool bPassed = true;
    if(pProgram == NULL)
    {
        asReason = "test program does not compile/link";
        bPassed = false;
    }

    iFrameBuffer *pDepthRead = mpGBuffer[0][eGBufferComponents_LinearDepth];
    iFrameBuffer *pColorRead = mpGBuffer[0][eGBufferComponents_Color];

    if(bPassed)
    {
        mpLowLevelGraphics->SetDepthTestActive(false);
        mpLowLevelGraphics->SetDepthWriteActive(false);
        mpLowLevelGraphics->SetCullActive(false);
        mpLowLevelGraphics->SetBlendActive(false);
        mpLowLevelGraphics->SetAlphaTestActive(false);
        mpLowLevelGraphics->SetStencilActive(false);
        mpLowLevelGraphics->SetScissorActive(false);
        mpLowLevelGraphics->SetColorWriteActive(true, true, true, true);
        for(int i = 0; i < 8; ++i)
        {
            mpLowLevelGraphics->SetTexture(i, NULL);
        }

        //Anything not written stays magenta and fails
        mpLowLevelGraphics->SetClearColor(cColor(1, 0, 1, 1));
        mpLowLevelGraphics->SetCurrentFrameBuffer(pDepthRead);
        mpLowLevelGraphics->ClearFrameBuffer(eClearFrameBufferFlag_Color);
        mpLowLevelGraphics->SetCurrentFrameBuffer(pColorRead);
        mpLowLevelGraphics->ClearFrameBuffer(eClearFrameBufferFlag_Color);

        tVertexVec vQuad;
        vQuad.push_back(cVertex(cVector3f(-1, -1, 0), 0, cColor(1, 1)));
        vQuad.push_back(cVertex(cVector3f( 1, -1, 0), 0, cColor(1, 1)));
        vQuad.push_back(cVertex(cVector3f( 1,  1, 0), 0, cColor(1, 1)));
        vQuad.push_back(cVertex(cVector3f(-1,  1, 0), 0, cColor(1, 1)));

        //Like a frame: depth only pass, then the G-buffer pass with an equal depth test
        mpLowLevelGraphics->SetCurrentFrameBuffer(apBuffer);
        mpLowLevelGraphics->SetClearDepth(1.0f);
        mpLowLevelGraphics->SetDepthWriteActive(true);
        mpLowLevelGraphics->ClearFrameBuffer(eClearFrameBufferFlag_Depth);
        pProgram->Bind();

        mpLowLevelGraphics->SetDepthTestActive(true);
        mpLowLevelGraphics->SetDepthTestFunc(eDepthTestFunc_LessOrEqual);
        mpLowLevelGraphics->SetColorWriteActive(false, false, false, false);
        mpLowLevelGraphics->DrawQuad(vQuad);

        mpLowLevelGraphics->SetDepthWriteActive(false);
        mpLowLevelGraphics->SetDepthTestFunc(eDepthTestFunc_Equal);
        mpLowLevelGraphics->SetColorWriteActive(true, true, true, true);
        mpLowLevelGraphics->DrawQuad(vQuad);

        pProgram->UnBind();
        mpLowLevelGraphics->SetDepthTestActive(false);
        mpLowLevelGraphics->SetDepthTestFunc(eDepthTestFunc_LessOrEqual);

        ////////////////////
        //Depth: one row, the value only depends on x
        mpLowLevelGraphics->SetCurrentFrameBuffer(pDepthRead);
        cBitmap *pBitmap = mpLowLevelGraphics->CopyFrameBufferToBitmap(0, cVector2l(lTestWidth, 1));
        if(pBitmap == NULL || pBitmap->GetData(0, 0) == NULL || pBitmap->GetData(0, 0)->mlSize < lTestWidth * 4)
        {
            asReason = "could not read back depth";
            bPassed = false;
        }
        else
        {
            unsigned char *pData = pBitmap->GetData(0, 0)->mpData;
            for(int x = 0; x < lTestWidth; ++x)
            {
                float fExpected = ((float)x + 0.5f) * 0.0137f;
                fExpected -= floorf(fExpected);
                float fGot = (float)pData[x * 4 + 0] / 255.0f + (float)pData[x * 4 + 1] / (255.0f * 255.0f);
                if(fabsf(fGot - fExpected) > 0.0015f)
                {
                    asReason = "depth is not written (pixel " + cString::ToString(x) + ": " + cString::ToString(fGot) +
                               " instead of " + cString::ToString(fExpected) + ")";
                    bPassed = false;
                    break;
                }
            }
        }
        if(pBitmap)
        {
            hplDelete(pBitmap);
        }

        ////////////////////
        //Colour
        if(bPassed)
        {
            mpLowLevelGraphics->SetCurrentFrameBuffer(pColorRead);
            pBitmap = mpLowLevelGraphics->CopyFrameBufferToBitmap(0, cVector2l(lTestWidth, 1));
            if(pBitmap && pBitmap->GetData(0, 0) && pBitmap->GetData(0, 0)->mlSize >= lTestWidth * 4)
            {
                unsigned char *pData = pBitmap->GetData(0, 0)->mpData;
                int vExpected[3] = {64, 128, 191};
                for(int x = 0; x < lTestWidth && bPassed; ++x)
                {
                    for(int c = 0; c < 3; ++c)
                    {
                        int lDiff = (int)pData[x * 4 + c] - vExpected[c];
                        if(lDiff > 2 || lDiff < -2)
                        {
                            asReason = "colour target is wrong (pixel " + cString::ToString(x) + ")";
                            bPassed = false;
                            break;
                        }
                    }
                }
            }
            else
            {
                asReason = "could not read back colour";
                bPassed = false;
            }
            if(pBitmap)
            {
                hplDelete(pBitmap);
            }
        }

        mpLowLevelGraphics->SetCurrentFrameBuffer(NULL);
        mpLowLevelGraphics->SetClearColor(cColor(0, 0));
        mpLowLevelGraphics->SetDepthTestActive(true);
        mpLowLevelGraphics->SetDepthWriteActive(true);
        mpLowLevelGraphics->SetCullActive(true);
    }

    hplDelete(pComboManager);
    return bPassed;
}

//-----------------------------------------------------------------------

tString cRendererDeferred::SelectLightFragShader()
{
    mbLiteLightShader = false;
    mbLightShadowsDisabled = false;
    mlMergedLightVersion = 0;

    bool bLiteExists = mpResources->GetFileSearcher()->GetFilePath(msLiteLightFragShader) != _W("");

    //The self-test turns this off if it does not work
    mbLiteLightGobo = ShaderFileHasText(msLiteLightFragShader, "UseGobo");

    ///////////////////////////
    // Forced by config
    if(mLightShaderMode == eDeferredLightShaderMode_Full)
    {
        Log("Deferred light shader: '%s' (forced in config, self-test skipped)\n", msLightFragShader.c_str());
        return msLightFragShader;
    }
    if(mLightShaderMode == eDeferredLightShaderMode_Lite)
    {
        if(bLiteExists == false)
        {
            Error("Deferred light shader: lite shader '%s' is missing! Using '%s'.\n", msLiteLightFragShader.c_str(), msLightFragShader.c_str());
            return msLightFragShader;
        }
        Log("Deferred light shader: '%s' (forced in config, self-test skipped)\n", msLiteLightFragShader.c_str());
        mbLiteLightShader = true;
        mbLightShadowsDisabled = true; //lite shader ignores shadow maps, do not waste time rendering them
        return msLiteLightFragShader;
    }

    ///////////////////////////
    // Auto
    if(mGBufferType != eDeferredGBuffer_32Bit)
    {
        Log("Deferred light shader: '%s' (self-test only supports the 32 bit G-buffer, skipped)\n", msLightFragShader.c_str());
        return msLightFragShader;
    }

    if(mpResources->GetFileSearcher()->GetFilePath("_test_deferred_light_vtx.glsl") == _W(""))
    {
        Warning("Deferred light shader: '%s' (self-test shader '_test_deferred_light_vtx.glsl' is missing, test skipped)\n",
                msLightFragShader.c_str());
        return msLightFragShader;
    }

    Log("Running deferred light shader self-test...\n");

    bool bCompiled = false;
    bool bBasePassed = false;
    if(RunLightShaderSelfTest(msLightFragShader, true, true, &bCompiled, &bBasePassed))
    {
        Log("Deferred light shader: '%s' (self-test passed)\n", msLightFragShader.c_str());
        return msLightFragShader;
    }

    ///////////////////////////
    // Only the shadow mapped variants fail, try lighter shadows before giving up normals
    if(bBasePassed)
    {
        if(mShadowMapQuality != eShadowMapQuality_Low)
        {
            Warning("Light shader fails with shadow quality %d, retrying with low shadow quality.\n", (int)mShadowMapQuality);

            SetShadowMapQuality(eShadowMapQuality_Low);
            mlShadowJitterSize = 0;
            mlShadowJitterSamples = 0;

            if(RunLightShaderSelfTest(msLightFragShader, true, true, &bCompiled, NULL))
            {
                Warning("Deferred light shader: '%s' (self-test passed with low shadow quality)\n", msLightFragShader.c_str());
                return msLightFragShader;
            }
        }

        Warning("Deferred light shader: '%s' (self-test passed only without shadow maps, light shadows disabled)\n", msLightFragShader.c_str());
        mbLightShadowsDisabled = true;
        return msLightFragShader;
    }

    ///////////////////////////
    // Full shader is broken, use lite instead
    if(bLiteExists == false)
    {
        Error("Deferred light shader '%s' failed the self-test and the lite shader '%s' is missing! Lighting may be wrong.\n",
              msLightFragShader.c_str(), msLiteLightFragShader.c_str());
        return msLightFragShader;
    }

    bool bLiteCompiled = false;
    bool bLitePassed = RunLightShaderSelfTest(msLiteLightFragShader, false, false, &bLiteCompiled, NULL);
    if(bLiteCompiled == false && bCompiled)
    {
        Error("Lite light shader '%s' does not compile, keeping '%s'. Lighting may be wrong.\n",
              msLiteLightFragShader.c_str(), msLightFragShader.c_str());
        return msLightFragShader;
    }
    if(bLitePassed == false)
    {
        Error("Lite light shader '%s' also failed the self-test, using it anyway. Lighting may be wrong.\n",
              msLiteLightFragShader.c_str());
    }

    Warning("Deferred light shader: '%s' (full shader failed the self-test, using lite shader without normals/specular/shadows)\n",
            msLiteLightFragShader.c_str());
    mbLiteLightShader = true;
    mbLightShadowsDisabled = true;
    return msLiteLightFragShader;
}

//-----------------------------------------------------------------------

bool cRendererDeferred::RunLightShaderSelfTest(const tString& asFragShader, bool abTestNormals, bool abTestShadows,
        bool *apCompiled, bool *apBaseCombosPassed, bool abLiteNormals)
{
    if(apCompiled)
    {
        *apCompiled = true;
    }
    if(apBaseCombosPassed)
    {
        *apBaseCombosPassed = false;
    }

    ///////////////////////////
    // Shadow tests are last, base combos are the ones before
    const cLTTest vTests[] =
    {
        {"point",                     0,                                                                                   false, false, false, false},
        {"point+specular",            eFeature_Light_Specular,                                                             true,  false, false, false},
        {"point+inside",              eFeature_Light_DivideInFrag,                                                         false, false, false, false},
        {"spot",                      eFeature_Light_SpotLight,                                                            false, true,  false, false},
        {"spot+specular",             eFeature_Light_SpotLight | eFeature_Light_Specular,                                  true,  true,  false, false},
        {"two lights, second lit",               gvMergedLightVersionFlags[0],                                             false, false, false, false, 0, false},
        {"two lights, first lit",                gvMergedLightVersionFlags[0],                                             false, false, false, false, 0, true },
        {"two lights (unit 5), second lit",      gvMergedLightVersionFlags[1],                                             false, false, false, false, 1, false},
        {"two lights (unit 5), first lit",       gvMergedLightVersionFlags[1],                                             false, false, false, false, 1, true },
        {"two lights (depth first), second lit", gvMergedLightVersionFlags[2],                                             false, false, false, false, 2, false},
        {"two lights (depth first), first lit",  gvMergedLightVersionFlags[2],                                             false, false, false, false, 2, true },
        {"two lights (shared falloff), second lit", gvMergedLightVersionFlags[3],                                          false, false, false, false, 3, false},
        {"two lights (shared falloff), first lit",  gvMergedLightVersionFlags[3],                                          false, false, false, false, 3, true },
        {"spot+gobo",                 eFeature_Light_SpotLight | eFeature_Light_Gobo,                                     false, false, false, false},
        {"spot+shadow",               eFeature_Light_SpotLight | eFeature_Light_ShadowMap,                                 false, true,  true,  false},
        {"spot+shadow (occluded)",    eFeature_Light_SpotLight | eFeature_Light_ShadowMap,                                 false, true,  true,  true },
        {"spot+specular+shadow",      eFeature_Light_SpotLight | eFeature_Light_Specular | eFeature_Light_ShadowMap,       true,  true,  true,  false},
    };
    const int lTestNum = sizeof(vTests) / sizeof(vTests[0]);

    cShadowMapData *pShadowData = mvShadowMapData[eShadowMapResolution_Low].empty() ? NULL : mvShadowMapData[eShadowMapResolution_Low][0];
    if(pShadowData == NULL || pShadowData->mpTexture == NULL || pShadowData->mpBuffer == NULL)
    {
        abTestShadows = false;
    }

    ///////////////////////////
    // G-buffer data
    std::vector<unsigned char> vColor(kLT_Size * kLT_Size * 4);
    std::vector<unsigned char> vNormal(kLT_Size * kLT_Size * 4);
    std::vector<unsigned char> vDepth(kLT_Size * kLT_Size * 4);
    std::vector<unsigned char> vExtra(kLT_Size * kLT_Size * 4);
    LTBuildGBuffer(&vColor[0], &vNormal[0], &vDepth[0], &vExtra[0]);
    if(abLiteNormals)
    {
        //Same packing as GBufferLiteNormals in deferred_gbuffer_solid_frag.glsl
        for(int i = 0; i < kLT_Size * kLT_Size * 4; i += 4)
        {
            float vN[3];
            for(int j = 0; j < 3; ++j)
            {
                vN[j] = LTFromByte(vNormal[i + j]) * 2.0f - 1.0f;
            }
            LTNormalize(vN);

            //Straight away from the viewer can not be packed (and is never visible), so use
            //the closest thing that can: a corner of the range
            float fMul = 0.5f / 1.7777f / (vN[2] + 1.0f);
            bool bAway = vN[2] < -0.95f;
            vDepth[i + 3] = bAway ? 0 : LTToByte(vN[0] * fMul + 0.5f);
            vColor[i + 3] = bAway ? 0 : LTToByte(vN[1] * fMul + 0.5f);
        }
    }

    unsigned char *pGBufferData[4] = {&vColor[0], &vNormal[0], &vDepth[0], &vExtra[0]};
    iTexture *pGBufferTex[4] = {NULL, NULL, NULL, NULL};
    for(int i = 0; i < mlNumOfGBufferTextures && i < 4; ++i)
    {
        pGBufferTex[i] = mpGraphics->CreateTexture("LightSelfTest_GBuffer" + cString::ToString(i), eTextureType_Rect, eTextureUsage_Normal);
        pGBufferTex[i]->CreateFromRawData(cVector3l(kLT_Size, kLT_Size, 0), ePixelFormat_RGBA, pGBufferData[i]);
        pGBufferTex[i]->SetWrapSTR(eTextureWrap_ClampToEdge);
        pGBufferTex[i]->SetFilter(eTextureFilter_Nearest);
    }

    //Linear falloff (1 - x), used for both attenuation and spot falloff
    std::vector<unsigned char> vFalloff(kLT_FalloffMapSize * 4);
    for(int i = 0; i < kLT_FalloffMapSize; ++i)
    {
        float fT = ((float)i + 0.5f) / (float)kLT_FalloffMapSize;
        unsigned char lVal = i == kLT_FalloffMapSize - 1 ? 0 : LTToByte(1.0f - fT);
        vFalloff[i * 4 + 0] = vFalloff[i * 4 + 1] = vFalloff[i * 4 + 2] = vFalloff[i * 4 + 3] = lVal;
    }
    iTexture *pFalloffTex = mpGraphics->CreateTexture("LightSelfTest_Falloff", eTextureType_1D, eTextureUsage_Normal);
    pFalloffTex->CreateFromRawData(cVector3l(kLT_FalloffMapSize, 1, 0), ePixelFormat_RGBA, &vFalloff[0]);
    pFalloffTex->SetWrapSTR(eTextureWrap_ClampToEdge);
    pFalloffTex->SetFilter(eTextureFilter_Bilinear);

    //Gobo, white in one quarter and black in the rest
    std::vector<unsigned char> vGobo(kLT_GoboSize * kLT_GoboSize * 4);
    for(int y = 0; y < kLT_GoboSize; ++y)
    {
        for(int x = 0; x < kLT_GoboSize; ++x)
        {
            bool bWhite = x >= kLT_GoboSize / 2 && y < kLT_GoboSize / 2;
            memset(&vGobo[(y * kLT_GoboSize + x) * 4], bWhite ? 255 : 0, 4);
        }
    }
    iTexture *pGoboTex = mpGraphics->CreateTexture("LightSelfTest_Gobo", eTextureType_2D, eTextureUsage_Normal);
    pGoboTex->CreateFromRawData(cVector3l(kLT_GoboSize, kLT_GoboSize, 0), ePixelFormat_RGBA, &vGobo[0]);
    pGoboTex->SetWrapSTR(eTextureWrap_ClampToEdge);
    pGoboTex->SetFilter(eTextureFilter_Nearest);

    //Output
    iTexture *pOutputTex = CreateRenderTexture("LightSelfTest_Output", cVector2l(kLT_Size, kLT_Size), ePixelFormat_RGBA, eTextureFilter_Nearest);
    iFrameBuffer *pOutputBuffer = mpGraphics->CreateFrameBuffer("LightSelfTest_Output");
    pOutputBuffer->SetTexture2D(0, pOutputTex);
    bool bBufferOk = pOutputBuffer->CompileAndValidate();

    ///////////////////////////
    // Programs (generated lazily per combo, with the same defines as the real ones)
    cProgramComboManager *pComboManager = hplNew(cProgramComboManager, ("LightSelfTest", mpGraphics, mpResources, 1));
    {
        cParserVarContainer defaultVars;
        AddLightProgramDefaultVars(defaultVars);
        if(abLiteNormals)
        {
            defaultVars.Add("LiteNormals");
            if(mbDithering)
            {
                defaultVars.Add("UseDither");
            }
        }
        pComboManager->SetupGenerateProgramData(0, "LightSelfTest", "_test_deferred_light_vtx.glsl", asFragShader,
                                                gvLightFeatureVec, kLightFeatureNum, defaultVars);

        pComboManager->AddGenerateProgramVariableId("avLightPos",    kVar_avLightPos, 0);
        pComboManager->AddGenerateProgramVariableId("avLightColor",    kVar_avLightColor, 0);
        pComboManager->AddGenerateProgramVariableId("afInvLightRadius",    kVar_afInvLightRadius, 0);
        pComboManager->AddGenerateProgramVariableId("afNegFarPlane",    kVar_afNegFarPlane, 0);
        pComboManager->AddGenerateProgramVariableId("afOneMinusCosHalfSpotFOV",    kVar_afOneMinusCosHalfSpotFOV, 0);
        pComboManager->AddGenerateProgramVariableId("avLightForward", kVar_avLightForward, 0);
        pComboManager->AddGenerateProgramVariableId("a_mtxSpotViewProj", kVar_a_mtxSpotViewProj, 0);
        pComboManager->AddGenerateProgramVariableId("avShadowMapOffsetMul", kVar_avShadowMapOffsetMul, 0);
        pComboManager->AddGenerateProgramVariableId("afFalloff",	kVar_afFalloff, 0);
        pComboManager->AddGenerateProgramVariableId("avLightPos2", kVar_avLightPos2, 0);
        pComboManager->AddGenerateProgramVariableId("avLightColor2", kVar_avLightColor2, 0);
        pComboManager->AddGenerateProgramVariableId("afInvLightRadius2", kVar_afInvLightRadius2, 0);
    }

    ///////////////////////////
    // Render states
    mpLowLevelGraphics->SetDepthTestActive(false);
    mpLowLevelGraphics->SetDepthWriteActive(false);
    mpLowLevelGraphics->SetCullActive(false);
    mpLowLevelGraphics->SetBlendActive(false);
    mpLowLevelGraphics->SetAlphaTestActive(false);
    mpLowLevelGraphics->SetStencilActive(false);
    mpLowLevelGraphics->SetScissorActive(false);
    mpLowLevelGraphics->SetColorWriteActive(true, true, true, true);

    for(int i = 0; i < 4; ++i)
    {
        mpLowLevelGraphics->SetTexture(i, pGBufferTex[i]);
    }
    mpLowLevelGraphics->SetTexture(4, pFalloffTex);
    mpLowLevelGraphics->SetTexture(5, pFalloffTex);
    if(abTestShadows)
    {
        mpLowLevelGraphics->SetTexture(6, pShadowData->mpTexture);
        mpLowLevelGraphics->SetTexture(7, mpShadowJitterTexture);
    }

    //Quad in clip space, far plane position sent in texcoord 0 (see _test_deferred_light_vtx.glsl)
    cVector3f vFarPlanePos(0, 0, -kLT_FarPlane);
    tVertexVec vQuad;
    vQuad.push_back(cVertex(cVector3f(-1, -1, 0), vFarPlanePos, cColor(1, 1)));
    vQuad.push_back(cVertex(cVector3f( 1, -1, 0), vFarPlanePos, cColor(1, 1)));
    vQuad.push_back(cVertex(cVector3f( 1,  1, 0), vFarPlanePos, cColor(1, 1)));
    vQuad.push_back(cVertex(cVector3f(-1,  1, 0), vFarPlanePos, cColor(1, 1)));

    float vLightPos[3];
    LTGetLightPos(vLightPos);

    //Shadow projection: every position lands in the middle of the shadow map at depth 0.5
    cMatrixf mtxShadow = cMatrixf::Zero;
    mtxShadow.m[0][3] = 0.5f;
    mtxShadow.m[1][3] = 0.5f;
    mtxShadow.m[2][3] = 0.5f;
    mtxShadow.m[3][3] = 1.0f;

    //Gobo projection: every position lands in the middle of the white quarter, but only after
    //the division by w. The result must then match the plain point light.
    cMatrixf mtxGobo = cMatrixf::Zero;
    mtxGobo.m[0][3] = 1.5f;
    mtxGobo.m[1][3] = 0.5f;
    mtxGobo.m[2][3] = 1.0f;
    mtxGobo.m[3][3] = 2.0f;

    ///////////////////////////
    // Run the tests
    bool bAllPassed = bBufferOk;
    bool bBasePassed = bBufferOk;
    bool bMergedTested = false;
    bool vMergedPassed[kMergedLightVersionNum];
    for(int i = 0; i < kMergedLightVersionNum; ++i)
    {
        vMergedPassed[i] = true;
    }
    if(bBufferOk == false)
    {
        Warning("  Light self-test: could not create test frame buffer, test is inconclusive.\n");
    }

    std::vector<unsigned char> vResult[2];
    vResult[0].resize(kLT_Size * kLT_Size * 4);
    vResult[1].resize(kLT_Size * kLT_Size * 4);

    for(int t = 0; t < lTestNum && bBufferOk; ++t)
    {
        const cLTTest &test = vTests[t];
        if(test.mbShadow && abTestShadows == false)
        {
            continue;
        }
        if((test.mlFlags & eFeature_Light_DivideInFrag) && abLiteNormals == false)
        {
            continue;
        }
        //Only the lite shader merges lights
        bool bSecondLight = (test.mlFlags & eFeature_Light_SecondLight) != 0;
        if(bSecondLight && abTestNormals && abLiteNormals == false)
        {
            continue;
        }
        //The full shader falls back as a whole, gobos are only optional in the lite one
        bool bGobo = (test.mlFlags & eFeature_Light_Gobo) != 0;
        if(bGobo && (mbLiteLightGobo == false || (abTestNormals && abLiteNormals == false)))
        {
            continue;
        }

        tString sReason = "";
        bool bPassed = true;
        bool bRendered = false;

        //Lite normals: test the variants used in game. Spotlights and lights the camera is
        //inside of divide in the fragment shader.
        tFlag lTestFlags = test.mlFlags;
        if(abLiteNormals && (test.mbSpot || bSecondLight || bGobo))
        {
            lTestFlags |= eFeature_Light_DivideInFrag;
        }
        iGpuProgram *pProgram = pComboManager->GenerateProgram(0, lTestFlags);
        if(pProgram == NULL)
        {
            sReason = "program does not compile/link";
            bPassed = false;
            if(apCompiled && bGobo == false && bSecondLight == false)
            {
                *apCompiled = false;
            }
        }
        else if(pProgram->GetRunsInSoftware())
        {
            sReason = "driver runs the program in software";
            bPassed = false;
        }
        else
        {
            ////////////////////
            // Shadow map content: cleared to far (lit) or near (occluded)
            if(test.mbShadow)
            {
                mpLowLevelGraphics->SetCurrentFrameBuffer(pShadowData->mpBuffer);
                mpLowLevelGraphics->SetDepthWriteActive(true);
                mpLowLevelGraphics->SetClearDepth(test.mbShadowOccluded ? 0.0f : 1.0f);
                mpLowLevelGraphics->ClearFrameBuffer(eClearFrameBufferFlag_Depth);
                mpLowLevelGraphics->SetDepthWriteActive(false);
                pShadowData->mlFrameCount = -1;
            }

            cLTReference vRef[kLT_CellNum];
            LTBuildReference(test, &vNormal[0], &vDepth[0], vRef);

            ////////////////////
            // Render: first pass, a pass with other uniforms (to stir up
            // registers/caches), then the first pass again. Results must match.
            for(int lPass = 0; lPass < 3; ++lPass)
            {
                bool bPerturb = (lPass == 1);

                pProgram->Bind();
                pProgram->SetVec3f(kVar_avLightPos, vLightPos[0], vLightPos[1], vLightPos[2]);
                if(bPerturb)
                {
                    pProgram->SetVec4f(kVar_avLightColor, 1.0f, 0.2f, 0.1f, 0.0f);
                }
                else
                {
                    pProgram->SetVec4f(kVar_avLightColor, kLT_LightColor, kLT_LightColor, kLT_LightColor, 1.0f);
                }
                pProgram->SetFloat(kVar_afInvLightRadius, 1.0f / kLT_LightRadius);
                pProgram->SetFloat(kVar_afNegFarPlane, -kLT_FarPlane);
                pProgram->SetFloat(kVar_afFalloff, 1.0f);
                //Second light: one light is black and the other one is the normal test light,
                //so the result must match the plain point light.
                if(bSecondLight)
                {
                    float fColor2 = test.mbFirstLightLit ? 0.0f : kLT_LightColor;
                    if(bPerturb == false && test.mbFirstLightLit == false)
                    {
                        pProgram->SetVec4f(kVar_avLightColor, 0.0f, 0.0f, 0.0f, 0.0f);
                    }
                    pProgram->SetVec3f(kVar_avLightPos2, vLightPos[0], vLightPos[1], vLightPos[2]);
                    pProgram->SetVec4f(kVar_avLightColor2, fColor2, fColor2, fColor2, 1.0f);
                    pProgram->SetFloat(kVar_afInvLightRadius2, 1.0f / kLT_LightRadius);
                    mpLowLevelGraphics->SetTexture(6, pFalloffTex);
                }
                mpLowLevelGraphics->SetTexture(5, bGobo ? pGoboTex : pFalloffTex);
                if(bGobo)
                {
                    pProgram->SetMatrixf(kVar_a_mtxSpotViewProj, mtxGobo);
                }
                if(test.mbSpot)
                {
                    pProgram->SetFloat(kVar_afOneMinusCosHalfSpotFOV, kLT_OneMinusCosHalfFOV);
                    pProgram->SetVec3f(kVar_avLightForward, 0.48f, 0.36f, 0.80f);
                }
                if(test.mbShadow)
                {
                    float fInvSize = 1.0f / (float)pShadowData->mpTexture->GetWidth();
                    pProgram->SetMatrixf(kVar_a_mtxSpotViewProj, mtxShadow);
                    pProgram->SetVec2f(kVar_avShadowMapOffsetMul, fInvSize, fInvSize);
                }

                mpLowLevelGraphics->SetCurrentFrameBuffer(pOutputBuffer);
                mpLowLevelGraphics->SetClearColor(cColor(1, 0, 1, 1)); //Anything not written stays magenta and fails
                mpLowLevelGraphics->ClearFrameBuffer(eClearFrameBufferFlag_Color);
                mpLowLevelGraphics->DrawQuad(vQuad);

                if(bPerturb)
                {
                    continue;
                }

                cBitmap *pBitmap = mpLowLevelGraphics->CopyFrameBufferToBitmap(0, cVector2l(kLT_Size, kLT_Size));
                unsigned char *pDst = &vResult[lPass == 0 ? 0 : 1][0];
                if(pBitmap && pBitmap->GetData(0, 0) && pBitmap->GetData(0, 0)->mlSize >= kLT_Size * kLT_Size * 4)
                {
                    memcpy(pDst, pBitmap->GetData(0, 0)->mpData, kLT_Size * kLT_Size * 4);
                }
                else
                {
                    memset(pDst, 0, kLT_Size * kLT_Size * 4);
                    sReason = "could not read back result";
                    bPassed = false;
                }
                if(pBitmap)
                {
                    hplDelete(pBitmap);
                }
            }
            pProgram->UnBind();
            bRendered = bPassed;

            ////////////////////
            // Check
            if(bPassed)
            {
                for(int i = 0; i < kLT_Size * kLT_Size * 4; ++i)
                {
                    if((i % 4) == 3)
                    {
                        continue;    //alpha is not written by the shader
                    }
                    int lDiff = (int)vResult[0][i] - (int)vResult[1][i];
                    if(lDiff > kLT_RepeatTolerance || lDiff < -kLT_RepeatTolerance)
                    {
                        sReason = "result changes between identical draws (pixel " + cString::ToString(i / 4) + ")";
                        bPassed = false;
                        break;
                    }
                }
            }
            if(bPassed)
            {
                bPassed = LTCheckResult(test, vRef, &vResult[0][0], abTestNormals, sReason);
            }
        }

        if(bSecondLight)
        {
            bMergedTested = true;
        }

        if(bPassed)
        {
            Log("  Light self-test '%s' [%s]: passed\n", asFragShader.c_str(), test.msName);
        }
        else
        {
            Warning("  Light self-test '%s' [%s]: FAILED - %s\n", asFragShader.c_str(), test.msName, sReason.c_str());
            if(bRendered)
            {
                //All values, they show what the driver got wrong (e.g. a texture stuck on one pixel)
                tString sCells = "";
                for(int c = 0; c < kLT_CellNum; ++c)
                {
                    sCells += " " + cString::ToString((int)(LTCellValue(&vResult[0][0], c) + 0.5f));
                }
                Log("   cells:%s\n", sCells.c_str());
            }
            if(bSecondLight)
            {
                //Not a reason to drop the shader, only this version of the light merging
                vMergedPassed[test.mlMergedVersion] = false;
                continue;
            }
            if(bGobo)
            {
                //Not a reason to drop the shader either
                Warning("  Spotlight gobos are off (failed the self-test)\n");
                mbLiteLightGobo = false;
                continue;
            }
            bAllPassed = false;
            if(test.mbShadow == false)
            {
                bBasePassed = false;
            }
        }
    }

    ///////////////////////////
    // Use the first version of the two light shader that works
    if(bMergedTested)
    {
        mlMergedLightVersion = -1;
        for(int i = 0; i < kMergedLightVersionNum; ++i)
        {
            if(vMergedPassed[i])
            {
                mlMergedLightVersion = i;
                break;
            }
        }

        if(mlMergedLightVersion >= 0)
        {
            Log("  Merging inside lights: using the '%s' shader version\n", gvMergedLightVersionNames[mlMergedLightVersion]);
        }
        else
        {
            Warning("  Merging inside lights is off (no shader version passed the self-test)\n");
        }
    }

    if(apBaseCombosPassed)
    {
        *apBaseCombosPassed = bBasePassed;
    }

    ///////////////////////////
    // Restore state to what the renderer expects at the start of a frame
    mpLowLevelGraphics->SetCurrentFrameBuffer(NULL);
    for(int i = 0; i < 8; ++i)
    {
        mpLowLevelGraphics->SetTexture(i, NULL);
    }
    mpLowLevelGraphics->SetClearColor(cColor(0, 0));
    mpLowLevelGraphics->SetClearDepth(1.0f);
    mpLowLevelGraphics->SetDepthTestActive(true);
    mpLowLevelGraphics->SetDepthTestFunc(eDepthTestFunc_LessOrEqual);
    mpLowLevelGraphics->SetDepthWriteActive(true);
    mpLowLevelGraphics->SetCullActive(true);
    mpLowLevelGraphics->SetCullMode(eCullMode_CounterClockwise);

    ///////////////////////////
    // Clean up (programs are unbound above, safe to delete)
    hplDelete(pComboManager);

    mpGraphics->DestroyFrameBuffer(pOutputBuffer);
    mpGraphics->DestroyTexture(pOutputTex);
    mpGraphics->DestroyTexture(pFalloffTex);
    mpGraphics->DestroyTexture(pGoboTex);
    for(int i = 0; i < 4; ++i)
    {
        if(pGBufferTex[i])
        {
            mpGraphics->DestroyTexture(pGBufferTex[i]);
        }
    }

    //A test that could not run at all should not force a fallback
    if(bBufferOk == false)
    {
        if(apBaseCombosPassed)
        {
            *apBaseCombosPassed = true;
        }
        return true;
    }

    return bAllPassed;
}

//-----------------------------------------------------------------------

}
