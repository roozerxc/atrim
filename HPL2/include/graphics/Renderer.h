#ifndef HPL_RENDERER_H
#define HPL_RENDERER_H

#include <deque>

#include "graphics/GraphicsTypes.h"
#include "system/FrameProfiler.h"
#include "math/MathTypes.h"
#include "scene/SceneTypes.h"

#include "graphics/RenderFunctions.h"

namespace hpl
{

//---------------------------------------------

class cGraphics;
class cResources;
class cEngine;
class iLowLevelResources;
class cMeshCreator;
class cGpuShaderManager;
class iRenderable;
class cWorld;
class cRenderSettings;
class cRenderList;
class cProgramComboManager;
class iLight;
class iOcclusionQuery;
class cBoundingVolume;
class iRenderableContainer;
class iRenderableContainerNode;
class cVisibleRCNodeTracker;

//---------------------------------------------

class cNodeOcclusionPair
{
public:
    cNodeOcclusionPair() : mlFramesCarried(0) {}

    iRenderableContainerNode *mpNode;
    iOcclusionQuery *mpQuery;
    bool mbObjectsRendered;
    int mlFramesCarried;
};

typedef std::list<cNodeOcclusionPair> tNodeOcclusionPairList;
typedef tNodeOcclusionPairList::iterator tNodeOcclusionPairListIt;

//---------------------------------------------

typedef std::multimap<void *, cOcclusionQueryObject *> tOcclusionQueryObjectMap;
typedef tOcclusionQueryObjectMap::iterator tOcclusionQueryObjectMapIt;

//---------------------------------------------

//Two queries (custom ID 0 and 1) of a source that were not done when their frame ended
class cLateOcclusionPair
{
public:
    void *mpSource;
    iOcclusionQuery *mvQuery[2];    //NULL when the result is in mvSamples
    int mvSamples[2];
    int mlFrame;                    //Render frame that they belong to
};

typedef std::list<cLateOcclusionPair> tLateOcclusionPairList;
typedef tLateOcclusionPairList::iterator tLateOcclusionPairListIt;

//---------------------------------------------

class cLightOcclusionPair
{
public:
    cLightOcclusionPair() : mlSampleResults(0) {}

    iLight *mpLight;
    iOcclusionQuery *mpQuery;
    int mlSampleResults;
};

//---------------------------------------------

class cFogAreaRenderData
{
public:
    cFogArea *mpFogArea;
    bool mbInsideNearFrustum;
    cVector3f mvBoxSpaceFrustumOrigin;
    cMatrixf m_mtxInvBoxSpace;
};

//---------------------------------------------

class iRenderer;

typedef bool (*tRenderCHCObjectCallbackFunc)(iRenderer *, iRenderable *apObject);

//---------------------------------------------

//The profile section ends when leaving the scope the pass was started in.
#define START_RENDER_PASS(asName) \
            cFrameProfilerScope profileScope_##asName(#asName, true); \
            if(mbLog){ \
                Log("----------\n -- Start Rendering %s:\n----------\n",#asName);\
            }

#define END_RENDER_PASS() \
            if(mbLog){ \
            Log("----------\n"); \
            }

//---------------------------------------------

class cRenderSettings
{
public:
    cRenderSettings(bool abIsReflection = false);
    ~cRenderSettings();

    ////////////////////////////
    //Helper methods
    void ResetVariables();

    void SetupReflectionSettings();

    void AddOcclusionPlane(const cPlanef &aPlane);
    void ResetOcclusionPlanes();

    void AssignOcclusionObject(iRenderer *apRenderer, void *apSource, int alCustomIndex, iVertexBuffer *apVtxBuffer, cMatrixf *apMatrix, bool abDepthTest);
    int RetrieveOcclusionObjectSamples(iRenderer *apRenderer, void *apSource, int alCustomIndex);
    bool TryRetrieveOcclusionObjectSamples(iRenderer *apRenderer, void *apSource, int alCustomIndex, int &alSamples);
    void KeepLateOcclusionObjects(void *apSource);
    bool RetrieveLateOcclusionPair(iRenderer *apRenderer, void *apSource, int &alSamples0, int &alSamples1, int &alFrame);
    void ClearOcclusionObjects(iRenderer *apRenderer);
    void WaitAndRetrieveAllOcclusionQueries(iRenderer *apRenderer);

    ////////////////////////////
    //Data
    cRenderList *mpRenderList;

    cVisibleRCNodeTracker *mpVisibleNodeTracker;
    std::vector<cLightOcclusionPair> mvLightOcclusionPairs;

    cRenderSettings *mpReflectionSettings;

    int mlCurrentOcclusionObject;
    std::vector<cOcclusionQueryObject *> mvOcclusionObjectPool;
    tOcclusionQueryObjectMap m_setOcclusionObjects;
    tLateOcclusionPairList mlstLateOcclusionPairs;  //Oldest first

    std::vector<cFogAreaRenderData> mvFogRenderData;

    ////////////////////////////
    //General settings
    bool mbLog;

    cColor mClearColor;

    ////////////////////////////
    //Render settings
    int mlMinimumObjectsBeforeOcclusionTesting;
    int mlSampleVisiblilityLimit;
    bool mbIsReflection;
    bool mbClipReflectionScreenRect;

    bool mbUseOcclusionCulling;

    tPlanefVec mvOcclusionPlanes;

    bool mbUseCallbacks;

    eShadowMapResolution mMaxShadowMapResolution;

    bool mbUseScissorRect;
    cVector2l mvScissorRectPos;
    cVector2l mvScissorRectSize;

    bool mbRenderWorldReflection;

    ////////////////////////////
    //Shadow settings
    bool mbRenderShadows;
    float mfShadowMapBias;
    float mfShadowMapSlopeScaleBias;

    ////////////////////////////
    //Light settings
    bool mbSSAOActive;

    ////////////////////////////
    //Output
    int mlNumberOfLightsRendered;
    int mlNumberOfOcclusionQueries;

    ////////////////////////////
    //Debug
    //tRenderableContainerNodeList mlstRenderedNodes;

private:

};

//---------------------------------------------

class cRendererNodeSortFunc
{
public:
    bool operator()(iRenderableContainerNode* apNodeA, iRenderableContainerNode* apNodeB) const;
};


typedef std::multiset<iRenderableContainerNode *, cRendererNodeSortFunc> tRendererSortedNodeSet;
typedef tRendererSortedNodeSet::iterator tRendererSortedNodeSetIt;

//---------------------------------------------

class cShadowMapLightCache
{
public:
    cShadowMapLightCache() : mpLight(NULL), mlTransformCount(-1), mlStaticChangeCount(-1), mlCasterCacheCount(-1), mfRadius(0), mfFOV(0), mfAspect(0) {}

    void SetFromLight(iLight* apLight);

    iLight *mpLight;
    int mlTransformCount;
    int mlStaticChangeCount;
    int mlCasterCacheCount;
    float mfRadius;
    float mfFOV;
    float mfAspect;
};

//---------------------------------------------

class cShadowMapData
{
public:
    iTexture *mpTempDiffTexture;
    iTexture *mpTexture;
    iFrameBuffer *mpBuffer;
    int mlFrameCount;
    int mlShadowCasterNum;

    cShadowMapLightCache mCache;
};

//---------------------------------------------


class iRenderer : public iRenderFunctions
{
    friend class cRendererCallbackFunctions;
    friend class cRenderSettings;
public:
    iRenderer(const tString& asName, cGraphics *apGraphics, cResources* apResources, int alNumOfProgramComboModes);
    virtual ~iRenderer();

    void Render(double adFrameTime, cFrustum *apFrustum, cWorld *apWorld, cRenderSettings *apSettings, cRenderTarget *apRenderTarget,
                bool abSendFrameBufferToPostEffects, tRendererCallbackList *apCallbackList);

    void Update(double adFixedDelta);

    inline static int GetRenderFrameCount()
    {
        return mlRenderFrameCount;
    }
    inline static void IncRenderFrameCount()
    {
        ++mlRenderFrameCount;
    }

    /**
     * Simulated time in seconds (follows the game speed), at the point in time the
     * current (interpolated) frame represents, so shader animation is smooth at any frame rate.
     * Returned as double: wrap it to a period before sending it to a shader, a float of the
     * raw value loses precision as the session gets longer (1 ms steps after ~4.5 hours).
     */
    double GetTimeCount();

    virtual bool LoadData() = 0;
    virtual void DestroyData() = 0;

    virtual iTexture *GetPostEffectTexture();

    virtual iTexture *GetRefractionTexture()
    {
        return NULL;
    }
    virtual iTexture *GetReflectionTexture()
    {
        return NULL;
    }

    cWorld *GetCurrentWorld()
    {
        return mpCurrentWorld;
    }
    cFrustum *GetCurrentFrustum()
    {
        return mpCurrentFrustum;
    }
    /**
     * True while a reflection (e.g. water) is rendered with its own settings and queries.
     */
    bool IsRenderingReflection();
    cRenderList *GetCurrentRenderList()
    {
        return mpCurrentRenderList;
    }

    double GetCurrentFrameTime()
    {
        return dCurrentFrameTime;
    }

    iVertexBuffer *GetShapeBoxVertexBuffer()
    {
        return mpShapeBox;
    }

    void AssignOcclusionObject(void *apSource, int alCustomIndex, iVertexBuffer *apVtxBuffer, cMatrixf *apMatrix, bool abDepthTest);
    int RetrieveOcclusionObjectSamples(void *apSource, int alCustomIndex);
    /**
     * Like RetrieveOcclusionObjectSamples but never waits for the GPU.
     * \return false if the query result is not ready yet (alSamples is then not set).
     */
    bool TryRetrieveOcclusionObjectSamples(void *apSource, int alCustomIndex, int &alSamples);
    /**
     * The occlusion objects of this source (custom ID 0 and 1) are not thrown away if they are not
     * done when the frame ends. Get them in a later frame with RetrieveLateOcclusionPair.
     */
    void KeepLateOcclusionObjects(void *apSource);
    /**
     * Gets the newest finished pair of an earlier frame, never waits for the GPU.
     * \param alFrame The render frame that the results belong to.
     * \return false if there is none.
     */
    bool RetrieveLateOcclusionPair(void *apSource, int &alSamples0, int &alSamples1, int &alFrame);
    /**
    * Retrieves number of samples for all active occlusion queries. It does not release the queries, but the values are gotten and stored in query.
    */
    void WaitAndRetrieveAllOcclusionQueries();


    //Temp variables used by material.
    float GetTempAlpha()
    {
        return mfTempAlpha;
    }

    //Static settings. Must be set before renderer data load.
    static void SetShadowMapQuality(eShadowMapQuality aQuality)
    {
        mShadowMapQuality = aQuality;
    }
    static eShadowMapQuality GetShadowMapQuality()
    {
        return mShadowMapQuality;
    }

    static void SetShadowMapResolution(eShadowMapResolution aResolution)
    {
        mShadowMapResolution = aResolution;
    }
    static eShadowMapResolution GetShadowMapResolution()
    {
        return mShadowMapResolution;
    }

    static void SetParallaxQuality(eParallaxQuality aQuality)
    {
        mParallaxQuality = aQuality;
    }
    static eParallaxQuality GetParallaxQuality()
    {
        return mParallaxQuality;
    }

    static void SetParallaxEnabled(bool abX)
    {
        mbParallaxEnabled = abX;
    }
    static bool GetParallaxEnabled()
    {
        return mbParallaxEnabled;
    }

    //Occlusion culling does not wait for the queries of nodes hidden last frame: they stay
    //hidden until the result is in (a frame later at most, so things can show up late).
    static void SetOcclusionCullingLatency(bool abX)
    {
        mbOcclusionCullingLatency = abX;
    }
    static bool GetOcclusionCullingLatency()
    {
        return mbOcclusionCullingLatency;
    }

    static void SetReflectionSizeDiv(int alX)
    {
        mlReflectionSizeDiv = alX;
    }
    static int GetReflectionSizeDiv()
    {
        return mlReflectionSizeDiv;
    }

    static void SetRefractionEnabled(bool abX)
    {
        mbRefractionEnabled = abX;
    }
    static bool GetRefractionEnabled()
    {
        return mbRefractionEnabled;
    }

    //Debug: draw every object in the view without frustum or small object culling
    //(brute force path, OcclusionCulling off). If something still disappears, it is
    //not culled away but lost later in rendering.
    static void SetDebugDisableCulling(bool abX)
    {
        mbDebugDisableCulling = abX;
    }
    static bool GetDebugDisableCulling()
    {
        return mbDebugDisableCulling;
    }

    //Debug: redraw every shadow map every frame, to tell a stale cached shadow map from a real shadow
    static void SetDebugDisableShadowMapCache(bool abX)
    {
        mbDebugDisableShadowMapCache = abX;
    }

    //Debug: the G-buffer pass tests depth with less-or-equal instead of equal. If
    //something that disappears comes back, its depth differs from the early Z pass.
    static void SetDebugGBufferDepthLessEqual(bool abX)
    {
        mbDebugGBufferDepthLessEqual = abX;
    }
    static bool GetDebugGBufferDepthLessEqual()
    {
        return mbDebugGBufferDepthLessEqual;
    }

    //Debug: log every step of the next rendered frame (render list contents, each object
    //drawn, state changes). Used with the screenshot key to catch a frame where objects vanish.
    static void RequestFrameLog()
    {
        mbFrameLogRequested = true;
    }

    //Debug: when the camera barely moved but a container yields far fewer objects than in
    //the frame before, log a second walk of it (culled nodes, skipped objects).
    static void SetDebugVanishDetector(bool abX)
    {
        mbDebugVanishDetector = abX;
    }

    //Frame log: a container node that was culled, with the objects in it
    void LogSkippedNode(iRenderableContainerNode *apNode, const char *asReason, int alMaxNames = 12);

    static void SetSmallObjectCullPixels(float afX)
    {
        mfSmallObjectCullPixels = afX;
    }
    static float GetSmallObjectCullPixels()
    {
        return mfSmallObjectCullPixels;
    }

    static void IncDrawCalls()
    {
        mlDrawCalls++;
    }
    static int GetDrawCalls()
    {
        return mlDrawCalls;
    }

    //Debug
    tRenderableVec *GetShadowCasterVec()
    {
        return &mvShadowCasters;
    }

protected:
    /**
    * In case some intermediate format is used then make sure it is at the correct buffer before ending rendering.
    * When sending to a frame buffer at the end, then this method is never called and the intermediate can be returned with GetPostEffectFrameBuffer
    */
    virtual void CopyToFrameBuffer() = 0;
    virtual void SetupRenderList() = 0;
    virtual void RenderObjects() = 0;

    void BeginRendering(double adFrameTime, cFrustum *apFrustum, cWorld *apWorld, cRenderSettings *apSettings, cRenderTarget *apRenderTarget,
                        bool abSendFrameBufferToPostEffects, tRendererCallbackList *apCallbackList, bool abAtStartOfRendering = true);
    void EndRendering(bool abAtEndOfRendering = true);

    void CreateAndAddShadowMap(eShadowMapResolution aResolution, const cVector3l &avSize, ePixelFormat aFormat);
    cShadowMapData *GetShadowMapData(eShadowMapResolution aResolution, iLight *apLight);
    bool ShadowMapNeedsUpdate(iLight *apLight, cShadowMapData *apShadowData);
    void DestroyShadowMaps();


    void RenderZObject(iRenderable *apObject, cFrustum *apCustomFrustum);

    /**
     * Brute force adding of visible objects. Nothing is rendered.
     */
    void CheckForVisibleAndAddToList(iRenderableContainer *apContainer, tRenderableFlag alNeededFlags);

    void CheckNodesAndAddToListIterative(iRenderableContainerNode *apNode, tRenderableFlag alNeededFlags);


    /**
     * Uses a Coherent occlusion culling to get visible objects. No early Z needed after calling this
     */
    void CheckForVisibleObjectsAddToListAndRenderZ(    cVisibleRCNodeTracker *apVisibleNodeTracker,
            tObjectVariabilityFlag alObjectTypes, tRenderableFlag alNeededFlags,
            bool abSetupRenderStates,
            tRenderCHCObjectCallbackFunc apRenderObjectCallback);

    static bool RenderObjectZAndAddToRenderListStaticCallback(iRenderer *apRenderer, iRenderable *apObject);
    bool RenderObjectZAndAddToRenderList(iRenderable *apObject);

    void PushUpVisibility(iRenderableContainerNode *apNode);
    void RenderNodeBoundingBox(iRenderableContainerNode *apNode, iOcclusionQuery *apQuery);
    int RenderAndAddNodeObjects(iRenderableContainerNode *apNode, tRenderCHCObjectCallbackFunc apRenderCallback, tRenderableFlag alNeededFlags);

    void PushNodeChildrenToStack(tRendererSortedNodeSet& a_setNodeStack, iRenderableContainerNode *apNode, int alNeededFlags);
    void AddAndRenderNodeOcclusionQuery(tNodeOcclusionPairList *apList, iRenderableContainerNode *apNode, bool abObjectsRendered);

    bool CheckShadowCasterContributesToView(iRenderable *apObject);
    void GetShadowCastersIterative(iRenderableContainerNode *apNode, eCollision aPrevCollision);
    void GetShadowCasters(iRenderableContainer *apContainer, tRenderableVec& avObjectVec, cFrustum *apLightFrustum);
    bool SetupShadowMapRendering(iLight *apLight);

    static bool RenderShadowCasterCHCStaticCallback(iRenderer *apRenderer, iRenderable *apObject);
    bool RenderShadowCasterCHC(iRenderable *apObject);
    void RenderShadowCaster(iRenderable *apObject, cFrustum *apLightFrustum);
    void RenderShadowCastersNormal(cFrustum *apLightFrustum);
    void RenderShadowMap(iLight *apLight, iFrameBuffer *apShadowBuffer);

    /**
     * Only depth is needed for framebuffer. All objects needs to be added to renderlist!
     */
    void AssignAndRenderOcclusionQueryObjects(bool abSetFrameBuffer, iFrameBuffer *apFrameBuffer, bool abUsePosAndSize);

    /**
     * This retrieves all occlusion information for light pair queries and release occlusion queries. If specified, this is a waiting operation.
     */
    void RetrieveAllLightOcclusionPair(bool abWaitForResult);


    void RenderBasicSkyBox();

    bool SetupLightScissorRect(iLight *apLight, cMatrixf *apViewSpaceMatrix);

    void SetMaterialProgram(eMaterialRenderMode aRenderMode, cMaterial *apMaterial);
    void SetMaterialProgram(eMaterialRenderMode aRenderMode, cMaterial *apMaterial, iGpuProgram *apProgram);
    void SetupGpuSkinning(eMaterialRenderMode aRenderMode, iRenderable *apObject);
    void SetMaterialTextures(eMaterialRenderMode aRenderMode, cMaterial *apMaterial);

    void DrawCurrentMaterial(eMaterialRenderMode aRenderMode, iRenderable *apObject);

    /**
     * True if the object is part of the first person view model (player hands and what they hold)
     * of the camera that is being rendered. Such objects are drawn with their window depth squeezed
     * into [0, kfViewModelDepthRange] so they are always in front of the world (never clip into
     * walls or grabbed objects). Lighting is not affected: it uses the linear depth in the G-buffer.
     */
    bool IsViewModelObject(iRenderable *apObject);
    /**
     * Draws the depth of all view model objects in the render list (no color).
     * abRealDepth = true: replaces the squeezed depth with the real one (for lights, fog, illumination).
     * abRealDepth = false: squeezed again (so translucent world objects stay behind the hands).
     */
    void RenderViewModelDepth(bool abRealDepth);
    /**
     * Clears the alpha of the current frame buffer to 0 and writes 1 where the view model is visible
     * (needs the squeezed view model depth in the depth buffer). Used by motion blur.
     */
    void RenderViewModelMask();


    /**
     * Checks if the renderable object is 1) submeshentity 2) is onesided plane 3)is away from camera. If all are true, FALSE is returned.
     */
    bool CheckRenderablePlaneIsVisible(iRenderable *apObject, cFrustum *apFrustum);
    /**
     * afHalfFovTan == 0 means that the function calculates tan.
     */
    cRect2l GetClipRectFromObject(iRenderable *apObject, float afPaddingPercent, cFrustum *apFrustum, const cVector2l &avScreenSize, float afHalfFovTan);


    /**
    * Checks the IsVisible and also clip planes (in setttings), if visible in reflection and other stuff . No frustum check!
    */
    bool CheckObjectIsVisible(iRenderable *apObject, tRenderableFlag alNeededFlags);
    bool CheckObjectIsTooSmall(iRenderable *apObject);

    /**
     * Checks custom clip planes (in setttings) and more to determine if a node is viisible. No frustum check!
     */
    bool CheckNodeIsVisible(iRenderableContainerNode *apNode);

    bool CheckFogAreaInsideNearPlane(cMatrixf &a_mtxInvBoxModelMatrix);
    void SetupFogRenderDataArray(bool abSort);
    bool CheckFogAreaRayIntersection(    cMatrixf &a_mtxInvBoxModelMatrix, const cVector3f &avBoxSpaceRayStart, const cVector3f& avRayDir,
                                         float &afEntryDist, float &afExitDist);
    float GetFogAreaVisibilityForObject(cFogAreaRenderData *apFogData, iRenderable *apObject);

    void SetOcclusionPlanesActive(bool abX);


    iVertexBuffer *CreateQuadVertexBuffer(    eVertexBufferType aType,
            const cVector3f& avPos, const cVector2f& avSize,
            const cVector2f& avMinUV = 0, const cVector2f& avMaxUV = 1,
            bool abInvertY = false);
    iVertexBuffer *LoadVertexBufferFromMesh(const tString& asMeshName, tVertexElementFlag alVtxToCopy);
    void UpdateqQuadVertexPosition(iVertexBuffer *apVtxBuffer, const cVector3f& avPos, const cVector2f& avSize, bool abCallUpdate);

    void RunCallback(eRendererMessage aMessage);

    eShadowMapResolution GetShadowMapResolution(eShadowMapResolution aWanted, eShadowMapResolution aMax);

    iOcclusionQuery *GetOcclusionQuery();
    void ReleaseOcclusionQuery(iOcclusionQuery * apQuery);

    cResources *mpResources;
    cGpuShaderManager *mpShaderManager;

    cProgramComboManager *mpProgramManager;

    tString msName;

    float mfDefaultAlphaLimit;

    bool mbSetFrameBufferAtBeginRendering;
    bool mbClearFrameBufferAtBeginRendering;
    bool mbSetupOcclusionPlaneForFog;

    bool mbOnlyRenderPrevVisibleOcclusionObjects;
    int mlOnlyRenderPrevVisibleOcclusionObjectsFrameCount;

    double dCurrentFrameTime;
    cWorld *mpCurrentWorld;
    cRenderSettings *mpCurrentSettings;
    cRenderList *mpCurrentRenderList;

    bool mbSendFrameBufferToPostEffects;
    tRendererCallbackList *mpCallbackList;

    float mfCurrentNearPlaneTop;
    float mfCurrentNearPlaneRight;

    iVertexBuffer *mpShapeBox;

    iGpuProgram *mpDepthOnlyProgram;

    cMatrixf m_mtxSkyBox;

    cRect2l mTempClipRect;
    float mfScissorLastFov;
    float mfScissorLastTanHalfFov;

    tRenderableVec mvShadowCasters;

    static int mlRenderFrameCount;
    double mdTimeCount;

    bool mbOcclusionPlanesActive;

    bool mbViewModelRealDepthPass;
    tPlanefVec mvCurrentOcclusionPlanes;

    cRendererCallbackFunctions *mpCallbackFunctions;

    int mlActiveOcclusionQueryNum;
    //Released queries, oldest first. A query can be released before its result is in,
    //so it is only handed out again once FetchResults says it is done.
    std::deque<iOcclusionQuery *> mvOcclusionQueryPool;

    //CHC queries whose results came in too late, checked the next frame (per visibility tracker)
    std::map<cVisibleRCNodeTracker *, tNodeOcclusionPairList> m_mapCarriedNodeQueries;
    std::set<iRenderableContainerNode *> m_setForceVisibleNodes;
    std::set<iRenderableContainerNode *> m_setForceInvisibleNodes;
    void ResolveCarriedNodeQueries(cVisibleRCNodeTracker *apTracker);
    std::vector<cOcclusionQueryObject *> mvSortedOcclusionObjects;

    std::vector<cShadowMapData *> mvShadowMapData[eShadowMapResolution_LastEnum];

    float mfTempAlpha;

    //Static variables
    static eShadowMapQuality mShadowMapQuality;
    static eShadowMapResolution mShadowMapResolution;
    static eParallaxQuality mParallaxQuality;
    static bool mbParallaxEnabled;
    static bool mbOcclusionCullingLatency;
    static bool mbDebugDisableCulling;
    static bool mbDebugDisableShadowMapCache;
    static bool mbFrameLogRequested;
    static bool mbDebugVanishDetector;
    bool mbTraversalDryRun;
    int mlTraversalAdded;
    static bool mbDebugGBufferDepthLessEqual;
    static int mlReflectionSizeDiv;
    static bool mbRefractionEnabled;
    static int mlDrawCalls;

    static float mfSmallObjectCullPixels;
    float mfSmallObjectCullMul;
};

//---------------------------------------------

class cRendererCallbackFunctions
{
public:
    cRendererCallbackFunctions(iRenderer *apRenderer) : mpRenderer(apRenderer) {}

    cRenderSettings *GetSettings()
    {
        return mpRenderer->mpCurrentSettings;
    }
    cFrustum *GetFrustum()
    {
        return mpRenderer->mpCurrentFrustum;
    }

    inline void SetFlatProjection(const cVector2f &avSize = 1, float afMin = -100, float afMax = 100)
    {
        mpRenderer->SetFlatProjection(avSize, afMin, afMax);
    }
    inline void SetFlatProjectionMinMax(const cVector3f &avMin, const cVector3f &avMax)
    {
        mpRenderer->SetFlatProjectionMinMax(avMin, avMax);
    }
    inline void SetNormalFrustumProjection()
    {
        mpRenderer->SetNormalFrustumProjection();
    }

    inline void SetFrameBuffer(iFrameBuffer *apFrameBuffer, bool abUsePosAndSize = false)
    {
        mpRenderer->SetFrameBuffer(apFrameBuffer, abUsePosAndSize);
    }
    inline void ClearFrameBuffer(tClearFrameBufferFlag aFlags, bool abUsePosAndSize)
    {
        mpRenderer->ClearFrameBuffer(aFlags, abUsePosAndSize);
    }

    inline void DrawQuad(    const cVector3f& aPos, const cVector2f& avSize, const cVector2f& avMinUV = 0, const cVector2f& avMaxUV = 1,
                             bool abInvertY = false, const cColor& aColor = cColor(1, 1) )
    {
        mpRenderer->DrawQuad(aPos, avSize, avMinUV, avMaxUV, abInvertY, aColor);
    }

    inline bool SetDepthTest(bool abX)
    {
        return mpRenderer->SetDepthTest(abX);
    }
    inline bool SetDepthWrite(bool abX)
    {
        return mpRenderer->SetDepthWrite(abX);
    }
    inline bool SetDepthTestFunc(eDepthTestFunc aFunc)
    {
        return mpRenderer->SetDepthTestFunc(aFunc);
    }
    inline bool SetCullActive(bool abX)
    {
        return mpRenderer->SetCullActive(abX);
    }
    inline bool SetCullMode(eCullMode aMode)
    {
        return mpRenderer->SetCullMode(aMode);
    }
    inline bool SetStencilActive(bool abX)
    {
        return mpRenderer->SetStencilActive(abX);
    }
    inline bool SetScissorActive(bool abX)
    {
        return mpRenderer->SetScissorActive(abX);
    }
    inline bool SetScissorRect(const cVector2l& avPos, const cVector2l& avSize, bool abAutoEnabling)
    {
        return mpRenderer->SetScissorRect(avPos, avSize, abAutoEnabling);
    }
    inline bool SetScissorRect(const cRect2l& aClipRect, bool abAutoEnabling)
    {
        return mpRenderer->SetScissorRect(aClipRect, abAutoEnabling);
    }
    inline bool SetChannelMode(eMaterialChannelMode aMode)
    {
        return mpRenderer->SetChannelMode(aMode);
    }
    inline bool SetAlphaMode(eMaterialAlphaMode aMode)
    {
        return mpRenderer->SetAlphaMode(aMode);
    }
    inline bool SetBlendMode(eMaterialBlendMode aMode)
    {
        return mpRenderer->SetBlendMode(aMode);
    }
    inline bool SetProgram(iGpuProgram *apProgram)
    {
        return mpRenderer->SetProgram(apProgram);
    }
    inline void SetTexture(int alUnit, iTexture *apTexture)
    {
        mpRenderer->SetTexture(alUnit, apTexture);
    }
    inline void SetTextureRange(iTexture *apTexture, int alFirstUnit, int alLastUnit = kMaxTextureUnits - 1)
    {
        mpRenderer->SetTextureRange(apTexture, alFirstUnit, alLastUnit);
    }
    inline void SetVertexBuffer(iVertexBuffer *apVtxBuffer)
    {
        mpRenderer->SetVertexBuffer(apVtxBuffer);
    }
    inline void SetMatrix(cMatrixf *apMatrix)
    {
        mpRenderer->SetMatrix(apMatrix);
    }
    inline void SetModelViewMatrix(const cMatrixf& a_mtxModelView)
    {
        mpRenderer->SetModelViewMatrix(a_mtxModelView);
    }

    inline void DrawCurrent(eVertexBufferDrawType aDrawType = eVertexBufferDrawType_LastEnum)
    {
        mpRenderer->DrawCurrent(aDrawType);
    }

    void DrawWireFrame(iVertexBuffer *apVtxBuffer, const cColor &aColor)
    {
        mpRenderer->DrawWireFrame(apVtxBuffer, aColor);
    }

    iLowLevelGraphics *GetLowLevelGfx()
    {
        return mpRenderer->mpLowLevelGraphics;
    }

private:
    iRenderer *mpRenderer;
};

//---------------------------------------------

};
#endif // HPL_RENDERER_H
