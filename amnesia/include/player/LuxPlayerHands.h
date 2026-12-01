#ifndef LUX_PLAYER_HANDS_H
#define LUX_PLAYER_HANDS_H

//----------------------------------------------

#include "LuxBase.h"

//----------------------------------------------

class cLuxPlayer;
class iLuxHandObject;
class cLuxHandObjectLoader;

//----------------------------------------------

class cLuxPlayerHands;

class cLuxPlayerHandsLoader : public cEntityLoader_Object
{
public:
    cLuxPlayerHandsLoader(const tString& asName, cLuxPlayerHands *apPlayerHands);

    void BeforeLoad(cXmlElement *apRootElem, const cMatrixf &a_mtxTransform, cWorld *apWorld, cResourceVarsObject *apInstanceVars);
    void AfterLoad(cXmlElement *apRootElem, const cMatrixf &a_mtxTransform, cWorld *apWorld, cResourceVarsObject *apInstanceVars);

private:
    cLuxPlayerHands *mpPlayerHands;
};

//----------------------------------------------

enum eLuxHandsState
{
    eLuxHandsState_Disabled,
    eLuxHandsState_Holster,
    eLuxHandsState_Draw,
    eLuxHandsState_Idle,
    eLuxHandsState_HandObject
};

//----------------------------------------------

class cLuxPlayerHands : public iLuxPlayerHelper
{
    friend class cLuxPlayerHands_SaveData;
    friend class cLuxPlayerHandsLoader;
public:
    cLuxPlayerHands(cLuxPlayer *apPlayer);
    ~cLuxPlayerHands();

    ///////////////////////////////
    // General
    void OnStart();
    void Update(double adFixedDelta);
    void PostUpdate(double adFixedDelta);
    void OnDraw(double adFrameTime);
    void Reset();

    void OnMapEnter(cLuxMap *apMap);
    void OnMapLeave(cLuxMap *apMap);

    void CreateWorldEntities(cLuxMap *apMap);
    void DestroyWorldEntities(cLuxMap *apMap);

    void RenderSolid(cRendererCallbackFunctions* apFunctions);
    void RenderTrans(cRendererCallbackFunctions* apFunctions);

    ///////////////////////////////
    // Actions
    void PlayAnim(const tString& asAnim, bool abLoop);
    bool AnimOver();
    bool CheckAnimationEvent(float afRelTime);

    void DoAction(eLuxPlayerAction aAction, bool abPressed);

    ///////////////////////////////
    // Properties
    void SetActiveHandObject(const tString& asName);
    iLuxHandObject *GetHandObject(const tString& asName);

    void SetCurrentHandObject(iLuxHandObject *apObject);
    iLuxHandObject *GetCurrentHandObject()
    {
        return mpCurrentHandObject;
    }

    void SetState(eLuxHandsState aState);
    eLuxHandsState GetState()
    {
        return mHandState;
    }

    const tString &GetCurrentAnimation()
    {
        return msCurrentAnim;
    }
    cMeshEntity *GetHandsEntity()
    {
        return mpHandsEntity;
    }

    // Which hands model the player has (Amnesia: Remodded 2.0):
    // models/player/hands/<name>.ent, "hands" being the vanilla one.
    // Returns false and keeps the current hands if the file doesn't exist.
    // A held hand object is put away, the hands are swapped and it is drawn
    // again.
    bool SetCurrentHands(const tString& asName);
    const tString& GetCurrentHands()
    {
        return msCurrentHands;
    }

    // Remodded 1.x numbering: 0 = "hands", N = "hands<N>".
    // GetHandsIndex returns -1 for hands not named like that.
    bool SetHandsIndex(int alIndex);
    int GetHandsIndex();


public://Only used by hand object
    float mfHandObjectChargeCount;
    int mlHandObjectState;
    bool mbHandObjectAttackDown;
    bool mbHandObjectInteractDown;
    float mfHandObjectAlpha;

private:
    void ResetHandObjectVars();

    void CreateHandEntity(cLuxMap *apMap);
    void DestroyHandEntity(cLuxMap *apMap);
    void CreateAndAttachHandObject(cLuxMap *apMap, iLuxHandObject *apHandObject);
    void HideAllHandObjects();

    void UpdatePlayerHandsPos(double adFixedDelta);

    iLuxHandObject *LoadHandObject(const tString& asName);
    void ReleaseLoadedHandFiles();
    void ReleaseKeptHandsMesh();
    void SwapHandsEntity();
    iLuxHandObject *CreateObjectFromType(const tString& asName, eLuxHandObjectType aType);
    eLuxHandObjectType ToHandObjectType(const tString& asType);

    cMeshEntity *mpHandsEntity;
    cMesh *mpHandsMesh;
    std::vector<cAnimation *> mvHandAnimations;

    iLuxHandObject *mpCurrentHandObject;
    std::vector<iLuxHandObject *> mvHandObjects;

    tString msCurrentHands;    // hands the player should have
    tString msLoadedHands;     // hands mpHandsEntity was made from
    iLuxHandObject *mpRedrawHandObject; // drawn again after swapping hands

    //Root folder of the custom story the hands and hand objects above were loaded for ("" = none).
    //When another story (or none) is started, they are released so the new one's files are used.
    tWString msHandFilesStoryRoot;

    cLuxHandObjectLoader *mpHandObjectLoader;

    float mfPosAddMul;

    size_t mlMaxCamRotations;
    tVector3fList mlstCamRotations;

    float mfSwayTimeConst;
    cVector3f mvSwayRotation;
    bool mbSwayValid;

    eLuxHandsState mHandState;
    tString msCurrentAnim;
};

//----------------------------------------------



#endif // LUX_PLAYER_HANDS_H
