#ifndef HPL_SCENE_TYPES_H
#define HPL_SCENE_TYPES_H

#include <list>
#include <vector>

namespace hpl
{

//-----------------------------------------

enum eWorldContainerType
{
    eWorldContainerType_Static,
    eWorldContainerType_Dynamic,
    eWorldContainerType_LastEnum
};

//-----------------------------------------

typedef tFlag tObjectVariabilityFlag;

#define eObjectVariabilityFlag_Static    (0x00000001)
#define eObjectVariabilityFlag_Dynamic    (0x00000002)

#define eObjectVariabilityFlag_All        (eObjectVariabilityFlag_Static | eObjectVariabilityFlag_Dynamic)


typedef tFlag tWorldDestroyAllFlag;

#define eWorldDestroyAllFlag_SkipStaticEntities    (0x00000001)
#define eWorldDestroyAllFlag_SkipPhysics        (0x00000002)


//-----------------------------------------

enum eLightBoxBlendFunc
{
    eLightBoxBlendFunc_Replace,
    eLightBoxBlendFunc_Add,
    eLightBoxBlendFunc_LastEnum
};

//-----------------------------------------

enum eViewportMessage
{
    eViewportMessage_OnPreWorldDraw,
    eViewportMessage_OnPostWorldDraw,
    eViewportMessage_LastEnum
};

enum eRendererMessage
{
    eRendererMessage_PostSolid,
    eRendererMessage_PostTranslucent,
    eRendererMessage_PostGBuffer,
    eRendererMessage_LastEnum
};

//-----------------------------------------

enum eBillboardType
{
    eBillboardType_Point,
    eBillboardType_Axis,
    eBillboardType_FixedAxis,
    eBillboardType_LastEnum
};

//-----------------------------------------

class iViewportCallback
{
public:
    virtual ~iViewportCallback() {}
    virtual void OnPreWorldDraw() = 0;
    virtual void OnPostWorldDraw() = 0;

    void RunMessage(eViewportMessage aMessage)
    {
        switch(aMessage)
        {
        case eViewportMessage_OnPreWorldDraw:
            OnPreWorldDraw();
            break;
        case eViewportMessage_OnPostWorldDraw:
            OnPostWorldDraw();
            break;
        }
    }
};

//------------------------------------------

class iEntity3D;

class iEntityCallback
{
public:
    virtual ~iEntityCallback() {}
    virtual void OnTransformUpdate(iEntity3D * apEntity) = 0;
};

typedef std::vector<iEntityCallback *> tEntityCallbackList;
typedef tEntityCallbackList::iterator tEntityCallbackListIt;

//------------------------------------------

class cRendererCallbackFunctions;

class iRendererCallback
{
public:
    virtual ~iRendererCallback() {}

    virtual void OnPostSolidDraw(cRendererCallbackFunctions *apFunctions) = 0;
    virtual void OnPostTranslucentDraw(cRendererCallbackFunctions *apFunctions) = 0;
    virtual void OnPostPostGBufferDraw(cRendererCallbackFunctions *apFunctions) {}

    void RunMessage(eRendererMessage aMessage, cRendererCallbackFunctions *apFunctions)
    {
        switch(aMessage)
        {
        case eRendererMessage_PostSolid:
            OnPostSolidDraw(apFunctions);
            break;
        case eRendererMessage_PostTranslucent:
            OnPostTranslucentDraw(apFunctions);
            break;
        case eRendererMessage_PostGBuffer:
            OnPostPostGBufferDraw(apFunctions);
            break;
        }
    }
};

//------------------------------------------

typedef std::vector<iViewportCallback *> tViewportCallbackList;
typedef tViewportCallbackList::iterator tViewportCallbackListIt;

typedef std::vector<iRendererCallback *> tRendererCallbackList;
typedef tRendererCallbackList::iterator tRendererCallbackListIt;

//------------------------------------------

class iRenderableContainerNode;

typedef std::set<iRenderableContainerNode *> tRenderableContainerNodeSet;
typedef tRenderableContainerNodeSet::iterator tRenderableContainerNodeSetIt;

typedef std::vector<iRenderableContainerNode *> tRenderableContainerNodeList;
typedef tRenderableContainerNodeList::iterator tRenderableContainerNodeListIt;

//------------------------------------------

class iEntity3D;

typedef std::vector<iEntity3D *> tEntity3DList;
typedef tEntity3DList::iterator tEntity3DListIt;

typedef cSTLIterator<iEntity3D *, tEntity3DList, tEntity3DListIt> cEntity3DIterator;

//------------------------------------------

class cNode3D;

typedef std::vector<cNode3D *> tNode3DList;
typedef tNode3DList::iterator tNode3DListIt;

typedef cSTLIterator<cNode3D *, tNode3DList, tNode3DListIt> cNode3DIterator;


//------------------------------------------

class iLight;
class cMeshEntity;
class cSubMeshEntity;
class cBillboard;
class cBeam;
class cParticleSystem;
class cSoundEntity;
class cGuiSetEntity;
class cAINodeContainer;
class cAStarHandler;
class cRopeEntity;
class cFogArea;
class cAnimationState;
class cDummyRenderable;

//------------------------------------------

typedef std::vector<iLight *> tLightList;
typedef std::vector<iLight *>::iterator tLightListIt;

typedef std::vector<cMeshEntity *> tMeshEntityList;
typedef std::vector<cMeshEntity *>::iterator tMeshEntityListIt;

typedef std::vector<cSubMeshEntity *> tSubMeshEntityList;
typedef std::vector<cSubMeshEntity *>::iterator tSubMeshEntityListIt;

typedef std::vector<cBillboard *> tBillboardList;
typedef std::vector<cBillboard *>::iterator tBillboardListIt;

typedef std::vector<cBeam *> tBeamList;
typedef std::vector<cBeam *>::iterator tBeamListIt;

typedef std::vector<cParticleSystem *> tParticleSystemList;
typedef tParticleSystemList::iterator tParticleSystemListIt;

typedef std::vector<cSoundEntity *> tSoundEntityList;
typedef std::vector<cSoundEntity *>::iterator tSoundEntityListIt;

typedef std::vector<cGuiSetEntity *> tGuiSetEntityList;
typedef std::vector<cGuiSetEntity *>::iterator tGuiSetEntityListIt;

typedef std::vector<cRopeEntity *> tRopeEntityList;
typedef std::vector<cRopeEntity *>::iterator tRopeEntityListIt;

typedef std::vector<cFogArea *> tFogAreaList;
typedef std::vector<cFogArea *>::iterator tFogAreaListIt;

typedef std::vector<cDummyRenderable *> tDummyRenderableList;
typedef tDummyRenderableList::iterator tDummyRenderableListIt;

typedef std::vector<cAINodeContainer *> tAINodeContainerList;
typedef std::vector<cAINodeContainer *>::iterator tAINodeContainerListIt;

typedef std::vector<cAStarHandler *> tAStarHandlerList;
typedef std::vector<cAStarHandler *>::iterator tAStarHandlerIt;

typedef std::vector<cAnimationState *> tAnimationStateVec;
typedef tAnimationStateVec::iterator tAnimationStateVecIt;

typedef std::map<tString, int> tAnimationStateIndexMap;
typedef tAnimationStateIndexMap::iterator tAnimationStateIndexMapIt;

//-------------------------------------------------------------------

typedef cSTLIterator<cMeshEntity *, tMeshEntityList, tMeshEntityListIt> cMeshEntityIterator;
typedef cSTLIterator<cBillboard *, tBillboardList, tBillboardListIt> cBillboardIterator;
typedef cSTLIterator<iLight *, tLightList, tLightListIt> cLightListIterator;
typedef cSTLIterator<cParticleSystem *, tParticleSystemList, tParticleSystemListIt> cParticleSystemIterator;
typedef cSTLIterator<cSoundEntity *, tSoundEntityList, tSoundEntityListIt> cSoundEntityIterator;
typedef cSTLIterator<cBeam *, tBeamList, tBeamListIt> cBeamIterator;
typedef cSTLIterator<cGuiSetEntity *, tGuiSetEntityList, tGuiSetEntityListIt> cGuiSetEntityIterator;
typedef cSTLIterator<cRopeEntity *, tRopeEntityList, tRopeEntityListIt> cRopeEntityIterator;
typedef cSTLIterator<cFogArea *, tFogAreaList, tFogAreaListIt> cFogAreaIterator;
typedef cSTLIterator<cDummyRenderable *, tDummyRenderableList, tDummyRenderableListIt> cDummyRenderableIterator;

//------------------------------------------

class iLight;

typedef std::set<iLight *> tLightSet;
typedef tLightSet::iterator tLightSetIt;

typedef std::vector<iLight *> tLightVec;
typedef tLightVec::iterator tLightVecIt;


//------------------------------------------


}

#endif // HPL_SCENE_TYPES_H
