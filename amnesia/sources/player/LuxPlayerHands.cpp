#include "LuxPlayerHands.h"

#include "LuxPlayer.h"
#include "LuxMapHandler.h"
#include "LuxMap.h"
#include "LuxPlayerHelpers.h"

#include "LuxHandObject_Melee.h"
#include "LuxHandObject_LightSource.h"

//-----------------------------------------------------------------------

namespace
{
    /**
     * While alive, files from the current custom story win over base game files with the same
     * name even when the base game file matches the wanted path better (see
     * cFileSearcher::SetPreferredDirectoryBeatsBetterMatch). Story files already win ties all the
     * time (cLuxBase::SetCustomStory); this lets a story keep its own hands and hand objects
     * (lantern, etc.: .ent, .ho, meshes, materials, textures) in any folder.
     */
    class cLuxCustomStoryHandFilesScope
    {
    public:
        cLuxCustomStoryHandFilesScope()
        {
            mpFileSearcher = gpBase->mpEngine->GetResources()->GetFileSearcher();
            mbOldValue = mpFileSearcher->GetPreferredDirectoryBeatsBetterMatch();
            mpFileSearcher->SetPreferredDirectoryBeatsBetterMatch(true);
        }

        ~cLuxCustomStoryHandFilesScope()
        {
            mpFileSearcher->SetPreferredDirectoryBeatsBetterMatch(mbOldValue);
        }

    private:
        cFileSearcher *mpFileSearcher;
        bool mbOldValue;
    };

    tWString GetCurrentStoryRoot()
    {
        return gpBase->mpCustomStory ? gpBase->mpCustomStory->msStoryRootFolder : tWString(_W(""));
    }
}


/////////////////////////////////////////////////////////////////////////
// CONSTRUCTORS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

cLuxPlayerHands::cLuxPlayerHands(cLuxPlayer *apPlayer) : iLuxPlayerHelper(apPlayer, "LuxPlayerHands")
{
    ////////////////////
    //Init data

    //Add special entity type for loading the hands.
    gpBase->mpEngine->GetResources()->AddEntityLoader( hplNew( cLuxPlayerHandsLoader, ("PlayerHands", this) ) );

    //Add entity loader for hand objects
    mpHandObjectLoader = hplNew( cLuxHandObjectLoader, ("HandObject") );
    gpBase->mpEngine->GetResources()->AddEntityLoader(mpHandObjectLoader);

    mlMaxCamRotations = gpBase->mpGameCfg->GetInt("Player_General", "HandsRotationSmoothNum", 0);
    mfPosAddMul = gpBase->mpGameCfg->GetFloat("Player_General", "HandsPosAddMul", 0);

    mfSwayTimeConst = 0;
    if(mlMaxCamRotations > 1)
    {
        float fN = (float)mlMaxCamRotations;
        float fWeightSum = 0;
        float fAgeSum = 0;
        for(size_t i = 1; i <= mlMaxCamRotations; ++i)
        {
            float fWeight = (float)i / fN;
            fWeight *= fWeight;
            fWeightSum += fWeight;
            fAgeSum += fWeight * (fN - (float)i);
        }
        mfSwayTimeConst = (fAgeSum / fWeightSum) / 60.0f;
    }
    mvSwayRotation = 0;
    mbSwayValid = false;

    mpHandsMesh = NULL;

    msCurrentHands = "hands";
    mpRedrawHandObject = NULL;
}

cLuxPlayerHands::~cLuxPlayerHands()
{
    if(mpHandsMesh)
    {
        gpBase->mpEngine->GetResources()->GetMeshManager()->Destroy(mpHandsMesh);
    }

    for(size_t i = 0; i < mvHandAnimations.size(); ++i)
    {
        gpBase->mpEngine->GetResources()->GetAnimationManager()->Destroy(mvHandAnimations[i]);
    }

    STLDeleteAll(mvHandObjects);

    //Resources delete hand object loader by itself!
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// ENTITY LOADER
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

cLuxPlayerHandsLoader::cLuxPlayerHandsLoader(const tString& asName, cLuxPlayerHands *apPlayerHands) : cEntityLoader_Object(asName)
{
    mpPlayerHands = apPlayerHands;
}

//-----------------------------------------------------------------------

void cLuxPlayerHandsLoader::BeforeLoad(cXmlElement *apRootElem, const cMatrixf &a_mtxTransform, cWorld *apWorld, cResourceVarsObject *apInstanceVars)
{

}

//-----------------------------------------------------------------------

void cLuxPlayerHandsLoader::AfterLoad(cXmlElement *apRootElem, const cMatrixf &a_mtxTransform, cWorld *apWorld, cResourceVarsObject *apInstanceVars)
{
    mpPlayerHands->mpHandsEntity = mpEntity;
    if(mpEntity)
    {
        mpEntity->SetRenderFlagBit(eRenderableFlag_ShadowCaster, false);
    }

    if(mpMesh && mpPlayerHands->mpHandsMesh == NULL)
    {
        mpMesh->IncUserCount();
        mpPlayerHands->mpHandsMesh = mpMesh;
    }

    if(mpPlayerHands->mvHandAnimations.empty() && mpEntity)
    {
        for(int i = 0; i < mpEntity->GetAnimationStateNum(); ++i)
        {
            cAnimationState *pAnimState = mpEntity->GetAnimationState(i);
            cAnimation *pAnim = pAnimState->GetAnimation();
            pAnim->IncUserCount();
            mpPlayerHands->mvHandAnimations.push_back(pAnim);
        }

    }
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PUBLIC METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

void cLuxPlayerHands::OnStart()
{

}

void cLuxPlayerHands::Reset()
{
    ////////////////////
    //Init variables
    mpCurrentHandObject = NULL;
    mpHandsEntity = NULL;
    mpRedrawHandObject = NULL;
    msCurrentHands = "hands";
    msLoadedHands = "";

    mHandState = eLuxHandsState_Disabled;
    mfHandObjectAlpha = 0;

    msCurrentAnim = "";

    mlstCamRotations.clear();

    for(size_t i = 0; i < mvHandObjects.size(); ++i)
    {
        iLuxHandObject *pHandObject = mvHandObjects[i];
        pHandObject->Reset();
    }

    ////////////////////
    //Another custom story (or none) is starting: forget the hand objects (their .ho settings)
    //and the kept hands mesh/animations, so they load again from the new story's files.
    if(GetCurrentStoryRoot() != msHandFilesStoryRoot)
    {
        ReleaseLoadedHandFiles();
        msHandFilesStoryRoot = GetCurrentStoryRoot();
    }

    ////////////////////
    //Init hand object variables
    ResetHandObjectVars();
}

//-----------------------------------------------------------------------

void cLuxPlayerHands::ReleaseLoadedHandFiles()
{
    ReleaseKeptHandsMesh();

    //Reset() above already let go of their entities and meshes
    STLDeleteAll(mvHandObjects);
    mpCurrentHandObject = NULL;
    mpRedrawHandObject = NULL;
}

//-----------------------------------------------------------------------

//The hands mesh and animations are kept loaded between maps. Let go of them
//so the next hands entity keeps its own.
void cLuxPlayerHands::ReleaseKeptHandsMesh()
{
    if(mpHandsMesh)
    {
        gpBase->mpEngine->GetResources()->GetMeshManager()->Destroy(mpHandsMesh);
        mpHandsMesh = NULL;
    }

    for(size_t i = 0; i < mvHandAnimations.size(); ++i)
    {
        gpBase->mpEngine->GetResources()->GetAnimationManager()->Destroy(mvHandAnimations[i]);
    }
    mvHandAnimations.clear();
}

//-----------------------------------------------------------------------

void cLuxPlayerHands::Update(double adFixedDelta)
{
    for(int i = 0; i < mpHandsEntity->GetAnimationStateNum(); ++i)
    {
        cAnimationState *pAnim = mpHandsEntity->GetAnimationState(i);
    }

    ////////////////////////////
    // Disabled
    if(mHandState == eLuxHandsState_Disabled)
    {
        //SetCurrentHands put the hand object away, swap the hands now
        if(msLoadedHands != msCurrentHands)
        {
            SwapHandsEntity();
        }
        return;
    }
    ////////////////////////////
    // Holster
    else if(mHandState == eLuxHandsState_Holster)
    {
        if(AnimOver())
        {
            ////////////////////
            //Draw up new object
            if(mpCurrentHandObject)
            {
                cLuxMap *pMap = gpBase->mpMapHandler->GetCurrentMap();

                CreateAndAttachHandObject(pMap, mpCurrentHandObject);
                PlayAnim(mpCurrentHandObject->GetAnimDraw(), false);

                mHandState = eLuxHandsState_Draw;
            }
            ////////////////////
            //Disable hands
            else
            {
                HideAllHandObjects();
                mpHandsEntity->SetVisible(false);
                mHandState = eLuxHandsState_Disabled;

                mpPlayer->GetHelperLantern()->OnHandsAnimationOver(false);
            }
        }
    }
    ////////////////////////////
    // Draw
    else if(mHandState == eLuxHandsState_Draw)
    {
        if(AnimOver())
        {
            PlayAnim(mpCurrentHandObject->GetAnimIdle(), true);
            mHandState = eLuxHandsState_Idle;

            mpPlayer->GetHelperLantern()->OnHandsAnimationOver(true);
        }

    }
    ////////////////////////////
    // Idle
    else if(mHandState == eLuxHandsState_Idle)
    {

    }
    ////////////////////////////
    // Hand Object Specific
    else if(mHandState == eLuxHandsState_HandObject)
    {
        if(mpCurrentHandObject)
        {
            //////////////////////////////
            //Animation is over check
            if(AnimOver())
            {
                if(mpCurrentHandObject->AnimationIsOver())
                {
                    PlayAnim(mpCurrentHandObject->GetAnimIdle(), true);
                    mHandState = eLuxHandsState_Idle;
                    return;
                }
            }
        }
    }

    ////////////////////
    // Update Hand Object (need to do like this, since current might not be drawn yet!)
    for(size_t i = 0; i < mvHandObjects.size(); ++i)
    {
        iLuxHandObject *pHandObject = mvHandObjects[i];
        if(pHandObject->GetMeshEntity() && pHandObject->GetMeshEntity()->IsActive())
        {
            pHandObject->Update(adFixedDelta);
        }
    }
}


//-----------------------------------------------------------------------

void cLuxPlayerHands::PostUpdate(double adFixedDelta)
{
    UpdatePlayerHandsPos(adFixedDelta);
}

//-----------------------------------------------------------------------

static float WrapAngleDelta(float afX)
{
    while(afX > kPif)
    {
        afX -= k2Pif;
    }
    while(afX < -kPif)
    {
        afX += k2Pif;
    }
    return afX;
}

void cLuxPlayerHands::OnDraw(double adFrameTime)
{
    if(mpHandsEntity == NULL || cRenderInterpolation::IsEnabled() == false)
    {
        return;
    }

    cCamera *pCam = mpPlayer->GetCamera();
    cVector3f vTarget = pCam->GetRenderPitchYawRoll();

    float fDelta = (float)adFrameTime;
    if(fDelta < 0)
    {
        fDelta = 0;
    }
    if(fDelta > 0.25f)
    {
        fDelta = 0.25f;
    }

    if(mbSwayValid == false || mfSwayTimeConst <= 0)
    {
        mvSwayRotation = vTarget;
        mbSwayValid = true;
    }
    else
    {
        float fFollow = 1.0f - expf(-fDelta / mfSwayTimeConst);
        cVector3f vDiff(WrapAngleDelta(vTarget.x - mvSwayRotation.x),
                        WrapAngleDelta(vTarget.y - mvSwayRotation.y),
                        WrapAngleDelta(vTarget.z - mvSwayRotation.z));

        if(cMath::Abs(vDiff.x) > kPi2f || cMath::Abs(vDiff.y) > kPi2f || cMath::Abs(vDiff.z) > kPi2f)
        {
            mvSwayRotation = vTarget;
        }
        else
        {
            mvSwayRotation = vTarget - vDiff * (1.0f - fFollow);
        }
    }

    cMatrixf mtxCam = cMath::MatrixRotate(vTarget, eEulerRotationOrder_ZXY);
    cMatrixf mtxSway = cMath::MatrixRotate(mvSwayRotation, eEulerRotationOrder_ZXY);
    pCam->SetViewModelOffset(cMath::MatrixMul(mtxSway, mtxCam.GetTranspose()));
}

//-----------------------------------------------------------------------

void cLuxPlayerHands::OnMapEnter(cLuxMap *apMap)
{
    //////////////////////////
    // If a hand object is loaded, create it.
    if(mpCurrentHandObject)
    {
        CreateAndAttachHandObject(apMap, mpCurrentHandObject);

        mpHandsEntity->SetVisible(true);
        mpHandsEntity->PlayName(mpCurrentHandObject->GetAnimIdle(), true, true);
    }

    mlstCamRotations.clear();
    mbSwayValid = false;
}

//-----------------------------------------------------------------------

void cLuxPlayerHands::OnMapLeave(cLuxMap *apMap)
{
    mpHandsEntity = NULL;
    for(size_t i = 0; i < mvHandObjects.size(); ++i)
    {
        iLuxHandObject *pHandObject = mvHandObjects[i];
        pHandObject->ResetEntityContainers();
    }
}

//-----------------------------------------------------------------------

void cLuxPlayerHands::CreateWorldEntities(cLuxMap *apMap)
{
    //////////////////////////
    // Create the hand entity
    CreateHandEntity(apMap);
}

void cLuxPlayerHands::DestroyWorldEntities(cLuxMap *apMap)
{
    /////////////////////////
    // Destroy the hand entity
    DestroyHandEntity(apMap);

    ///////////////////////////////////
    // Destroy all hand object entities
    for(size_t i = 0; i < mvHandObjects.size(); ++i)
    {
        iLuxHandObject *pHandObject = mvHandObjects[i];
        pHandObject->DestroyEntity(apMap);
    }
}

//-----------------------------------------------------------------------

void cLuxPlayerHands::RenderSolid(cRendererCallbackFunctions* apFunctions)
{
    if(mpCurrentHandObject)
    {
        mpCurrentHandObject->RenderSolid(apFunctions);
    }
}

void cLuxPlayerHands::RenderTrans(cRendererCallbackFunctions* apFunctions)
{
    if(mpCurrentHandObject)
    {
        mpCurrentHandObject->RenderTrans(apFunctions);
    }
}

//-----------------------------------------------------------------------

void cLuxPlayerHands::PlayAnim(const tString& asAnim, bool abLoop)
{
    mpHandsEntity->PlayFadeToName(asAnim, abLoop, 0.2f);
    msCurrentAnim = asAnim;
}

bool cLuxPlayerHands::AnimOver()
{
    return mpHandsEntity->AnimationIsOver(msCurrentAnim);
}

//-----------------------------------------------------------------------

bool cLuxPlayerHands::CheckAnimationEvent(float afRelTime)
{
    cAnimationState *pAnim = mpHandsEntity->GetAnimationStateFromName(msCurrentAnim);
    if(pAnim == NULL)
    {
        return false;
    }

    float fPrevPos = pAnim->GetPreviousTimePosition() / pAnim->GetLength();
    float fPos = pAnim->GetRelativeTimePosition();

    return afRelTime > fPrevPos && afRelTime <= fPos;
}

//-----------------------------------------------------------------------

void cLuxPlayerHands::DoAction(eLuxPlayerAction aAction, bool abPressed)
{
    if(mpCurrentHandObject == NULL)
    {
        return;
    }
    if(mHandState != eLuxHandsState_Idle && mHandState != eLuxHandsState_HandObject)
    {
        return;
    }

    if(mpCurrentHandObject->DoAction(aAction, abPressed))
    {
        mHandState = eLuxHandsState_HandObject;
    }
}

//-----------------------------------------------------------------------

void cLuxPlayerHands::SetActiveHandObject(const tString& asName)
{
    if(mpHandsEntity == NULL)
    {
        return;    //Make sure the
    }

    if(asName != "")
    {
        iLuxHandObject* pObject = GetHandObject(asName);
        if(pObject)
        {
            SetCurrentHandObject(pObject);
        }
    }
    else
    {
        SetCurrentHandObject(NULL);
    }
}

//-----------------------------------------------------------------------

iLuxHandObject *cLuxPlayerHands::GetHandObject(const tString& asName)
{
    //////////////////////////////////////
    // Search in already loaded objects
    for(size_t i = 0; i < mvHandObjects.size(); ++i)
    {
        iLuxHandObject *apObject = mvHandObjects[i];
        if(asName == apObject->GetName())
        {
            return apObject;
        }
    }

    //////////////////////////////////////
    // If not found try loading
    return LoadHandObject(asName);
}


//-----------------------------------------------------------------------

void cLuxPlayerHands::SetCurrentHandObject(iLuxHandObject *apObject)
{
    //Any change of hand object cancels drawing one again after a hands swap
    mpRedrawHandObject = NULL;

    if(mpCurrentHandObject == apObject)
    {
        return;
    }

    cLuxMap *pMap = gpBase->mpMapHandler->GetCurrentMap();

    ResetHandObjectVars();

    ////////////////////////
    // Previous hand set
    if(mpCurrentHandObject)
    {
        PlayAnim(mpCurrentHandObject->GetAnimHolster(), false);

        mHandState = eLuxHandsState_Holster;
    }
    ////////////////////////
    // Draw directly
    else if(apObject)
    {
        CreateAndAttachHandObject(pMap, apObject);

        mpHandsEntity->PlayName(apObject->GetAnimDraw(), false, true);
        msCurrentAnim = apObject->GetAnimDraw();
        mpHandsEntity->SetVisible(true);
        mpHandsEntity->UpdateLogic(0);
        mpHandsEntity->SnapRenderInterpolation();

        mHandState = eLuxHandsState_Draw;
    }
    mpCurrentHandObject = apObject;
}


//-----------------------------------------------------------------------

void cLuxPlayerHands::SetState(eLuxHandsState aState)
{
    mHandState = aState;
}


//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PRIVATE METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

void cLuxPlayerHands::ResetHandObjectVars()
{
    mfHandObjectChargeCount = 0;
    mlHandObjectState = 0;
    mbHandObjectAttackDown = false;
    mbHandObjectInteractDown = false;

    //NOTE: Do note reset the alpha here!
}

//-----------------------------------------------------------------------

void cLuxPlayerHands::CreateHandEntity(cLuxMap *apMap)
{
    if(mpHandsEntity)
    {
        return;
    }

    {
        cLuxCustomStoryHandFilesScope storyFilesFirst;
        apMap->GetWorld()->CreateEntity("PlayerHands", cMatrixf::Identity, "models/player/hands/" + msCurrentHands + ".ent");
        if(mpHandsEntity == NULL && msCurrentHands != "hands")
        {
            Error("Could not load player hands 'models/player/hands/%s.ent', using the normal hands!\n", msCurrentHands.c_str());
            msCurrentHands = "hands";
            apMap->GetWorld()->CreateEntity("PlayerHands", cMatrixf::Identity, "models/player/hands/hands.ent");
        }
    }
    if(mpHandsEntity == NULL)
    {
        //The loader sets mpHandsEntity in AfterLoad. If the file is missing or broken it stays NULL
        //and the hands code dereferences it everywhere, so stop with a readable message instead.
        FatalError("Could not load player hands entity 'models/player/hands/hands.ent'!\nCheck the log for the XML error.\n");
    }
    msLoadedHands = msCurrentHands;
    mpHandsEntity->SetVisible(false);
    mpHandsEntity->Stop();
    mpHandsEntity->SetRenderFlagBit(eRenderableFlag_ShadowCaster, false);
    mpHandsEntity->SetRenderFlagBit(eRenderableFlag_VisibleInReflection, false);

    //View model: the hands (and the lantern and lights attached to them) are drawn glued to the
    //camera as it is rendered, so they follow per frame mouse look without lagging behind.
    mpHandsEntity->SetRenderInterpCamera(mpPlayer->GetCamera());
}

//Makes the hands entity again from msCurrentHands. Only done while the hands
//are disabled (nothing held), then draws mpRedrawHandObject if it is set.
void cLuxPlayerHands::SwapHandsEntity()
{
    cLuxMap *pMap = gpBase->mpMapHandler->GetCurrentMap();
    if(pMap == NULL || mpHandsEntity == NULL)
    {
        return;
    }

    iLuxHandObject *pRedraw = mpRedrawHandObject;

    DestroyWorldEntities(pMap); //hands and all hand object entities
    ReleaseKeptHandsMesh();
    CreateHandEntity(pMap);

    mlstCamRotations.clear();
    mbSwayValid = false;

    if(pRedraw)
    {
        SetCurrentHandObject(pRedraw);
    }
}

//-----------------------------------------------------------------------

bool cLuxPlayerHands::SetCurrentHands(const tString& asName)
{
    tString sName = asName == "" ? "hands" : asName;
    if(sName == msCurrentHands)
    {
        return true;
    }

    ///////////////////////
    //Check that the file exists
    {
        cLuxCustomStoryHandFilesScope storyFilesFirst;
        tString sFile = "models/player/hands/" + sName + ".ent";
        if(gpBase->mpEngine->GetResources()->GetFileSearcher()->GetFilePath(sFile) == _W(""))
        {
            Error("Can't find player hands '%s', keeping '%s'!\n", sFile.c_str(), msCurrentHands.c_str());
            return false;
        }
    }

    msCurrentHands = sName;

    //Not in a map yet: CreateHandEntity uses msCurrentHands
    if(mpHandsEntity == NULL)
    {
        return true;
    }

    ///////////////////////
    //Swap now, or put away what is held and swap in Update
    if(mHandState == eLuxHandsState_Disabled)
    {
        SwapHandsEntity();
    }
    else
    {
        iLuxHandObject *pHeld = mpCurrentHandObject;
        SetCurrentHandObject(NULL);
        mpRedrawHandObject = pHeld;
    }
    return true;
}

//-----------------------------------------------------------------------

bool cLuxPlayerHands::SetHandsIndex(int alIndex)
{
    return SetCurrentHands(alIndex == 0 ? tString("hands") : "hands" + cString::ToString(alIndex));
}

int cLuxPlayerHands::GetHandsIndex()
{
    if(msCurrentHands == "hands")
    {
        return 0;
    }

    tString sNumber = cString::Sub(msCurrentHands, 5, -1);
    if(cString::Sub(msCurrentHands, 0, 5) != "hands" || sNumber == "" ||
       sNumber.find_first_not_of("0123456789") != tString::npos)
    {
        return -1;
    }
    return cString::ToInt(sNumber.c_str(), -1);
}

//-----------------------------------------------------------------------

void cLuxPlayerHands::DestroyHandEntity(cLuxMap *apMap)
{
    if(mpHandsEntity)
    {
        apMap->GetWorld()->DestroyMeshEntity(mpHandsEntity);
        mpHandsEntity = NULL;
    }
}

//-----------------------------------------------------------------------

void cLuxPlayerHands::CreateAndAttachHandObject(cLuxMap *apMap, iLuxHandObject *apHandObject)
{
    HideAllHandObjects();

    ///////////////////////
    //Load object
    mpHandObjectLoader->SetHandObject(apHandObject);
    {
        cLuxCustomStoryHandFilesScope storyFilesFirst;
        apHandObject->CreateEntity(apMap);
    }

    ///////////////////////
    //Attach object
    cMeshEntity *pMeshEntity = apHandObject->GetMeshEntity();
    if(pMeshEntity)
    {
        cBoneState *pBone = mpHandsEntity->GetBoneStateFromName(apHandObject->GetAttachBoneName());
        if(pBone == NULL)
        {
            Error("Could not find bone '%s' in player hands model!\n", apHandObject->GetAttachBoneName().c_str());
            return;
        }

        pBone->AddEntity(pMeshEntity);
    }
    apHandObject->SetSetEntitiesVisible(true);

    mfHandObjectAlpha = 0;
}

//-----------------------------------------------------------------------

void cLuxPlayerHands::HideAllHandObjects()
{
    for(size_t i = 0; i < mvHandObjects.size(); ++i)
    {
        iLuxHandObject *pHandObject = mvHandObjects[i];
        pHandObject->SetSetEntitiesVisible(false);
    }
}

//-----------------------------------------------------------------------

void cLuxPlayerHands::UpdatePlayerHandsPos(double adFixedDelta)
{
    if(mpHandsEntity == NULL)
    {
        return;
    }

    cCamera *pCam = mpPlayer->GetCamera();

    cVector3f vRotation(pCam->GetPitch(), pCam->GetYaw(), pCam->GetRoll());
    cVector3f vFinalRot = vRotation;

    if(cRenderInterpolation::IsEnabled())
    {
        ////////////////////////////////////////
        // Sway is added every frame (OnDraw), the hands follow the camera exactly here.
        mlstCamRotations.clear();
    }
    else
    {
        pCam->SetViewModelOffset(cMatrixf::Identity);
        mbSwayValid = false;

        mlstCamRotations.push_back(vRotation);
        if(mlstCamRotations.size() > mlMaxCamRotations)
        {
            mlstCamRotations.pop_front();
        }

        ////////////////////////////////////////
        // Iterate all of the saved rotations and calculate a new
        vFinalRot = 0;
        float fWeightTotal = 0;
        float fCount = 1.0f;

        tVector3fListIt it = mlstCamRotations.begin();
        for(; it != mlstCamRotations.end(); ++it)
        {
            float fWeight = fCount / ((float)mlstCamRotations.size());
            fWeight *= fWeight; //Exp increase...
            ++fCount;

            vFinalRot += *it * fWeight;
            fWeightTotal += fWeight;
        }

        if(fWeightTotal > 0)
        {
            vFinalRot = vFinalRot / fWeightTotal;
        }
        else
        {
            vFinalRot = vRotation;
        }
    }

    ////////////////////////////////////////
    // Set hand matrix
    cMatrixf mtxHands = cMath::MatrixRotate(vFinalRot, eEulerRotationOrder_ZXY);

    cVector3f vHandPosAdd = 0;
    vHandPosAdd -= mpPlayer->GetHeadPosAdd(eLuxHeadPosAdd_Bob);
    vHandPosAdd -= mpPlayer->GetHeadPosAdd(eLuxHeadPosAdd_ScreenShake);
    vHandPosAdd -= mpPlayer->GetHeadPosAdd(eLuxHeadPosAdd_Hurt);

    if(mpPlayer->GetHandOrientation() == eLuxHandOrientation_Right)
    {
        vHandPosAdd += mpPlayer->GetHeadPosAdd(eLuxHeadPosAdd_Lean);

        mtxHands = cMath::MatrixMul(mtxHands, cMath::MatrixScale(cVector3f(-1.0f, 1.0f, 1.0f)));

        vHandPosAdd.x = -vHandPosAdd.x;
    }
    else
    {
        vHandPosAdd -= mpPlayer->GetHeadPosAdd(eLuxHeadPosAdd_Lean);
    }

    cVector3f vRight = pCam->GetRight();
    cVector3f vUp = pCam->GetUp();
    cVector3f vFwd = pCam->GetForward();

    vHandPosAdd = vRight * vHandPosAdd.x + vUp * vHandPosAdd.y + vFwd * vHandPosAdd.z;

    mtxHands.SetTranslation(pCam->GetPosition() - vHandPosAdd * mfPosAddMul);

    mpHandsEntity->SetMatrix(mtxHands);
}

//-----------------------------------------------------------------------

iLuxHandObject *cLuxPlayerHands::LoadHandObject(const tString& asName)
{
    /////////////////////
    // Init variables
    cResources *pResources = gpBase->mpEngine->GetResources();

    //The .ho file of the current custom story wins over the base game one
    cLuxCustomStoryHandFilesScope storyFilesFirst;

    /////////////////////
    // Get file name
    tString sFileName = cString::SetFileExt(asName, "ho");
    tString sFile = "/models/hand_objects/" + asName + "/" + sFileName;

    {
        tString sAltFile = "/models/hand_object/" + asName + "/" + sFileName;
        const tWString& sAltPath = pResources->GetFileSearcher()->GetFilePath(sAltFile);
        if(sAltPath != _W(""))
        {
            tString sLowAltPath = cString::ToLowerCase(cString::To8Char(cString::ReplaceCharToW(sAltPath, _W("\\"), _W("/"))));
            tString sLowWanted = cString::ToLowerCase(sAltFile);
            if(sLowAltPath.size() >= sLowWanted.size() &&
               sLowAltPath.compare(sLowAltPath.size() - sLowWanted.size(), sLowWanted.size(), sLowWanted) == 0)
            {
                Log("Hand object '%s' found in 'models/hand_object' instead of 'models/hand_objects', using that one.\n", asName.c_str());
                sFile = sAltFile;
            }
        }
    }

    /////////////////////
    // Load XML document
    iXmlDocument *pDoc = pResources->LoadXmlDocument(sFile);
    if(pDoc == NULL)
    {
        Error("Could not load hand object file: '%s'\n", sFile.c_str());
        return NULL;
    }

    // Main element
    cXmlElement *pMainElem = pDoc->GetFirstElement("Main");
    if(pMainElem == NULL)
    {
        Error("No main element found in hand object file '%s'\n", sFile.c_str());
        pResources->DestroyXmlDocument(pDoc);
        return NULL;
    }

    // Settings element
    cXmlElement *pSettingsElem = pDoc->GetFirstElement("Settings");
    if(pSettingsElem == NULL)
    {
        Error("No settings element found in hand object file '%s'\n", sFile.c_str());
        pResources->DestroyXmlDocument(pDoc);
        return NULL;
    }


    /////////////////////
    // Create the object

    //Get the type
    eLuxHandObjectType aType = ToHandObjectType(pMainElem->GetAttributeString("Type", ""));
    if(aType == eLuxHandObjectType_LastEnum)
    {
        pResources->DestroyXmlDocument(pDoc);
        return NULL;
    }

    //Create object and load data
    iLuxHandObject *pObject = CreateObjectFromType(asName, aType);
    if(pObject == NULL) //e.g. "Ranged" is parsed but not implemented and returns NULL
    {
        pResources->DestroyXmlDocument(pDoc);
        return NULL;
    }
    pObject->mType = aType;

    //Load the main data (model file name, etc)
    if(pObject->LoadMainData(pMainElem) == false)
    {
        hplDelete(pObject);
        pResources->DestroyXmlDocument(pDoc);
        return NULL;
    }

    //Load the settings
    pObject->LoadSettings(pSettingsElem);


    /////////////////////
    // Add object

    mvHandObjects.push_back(pObject);

    return pObject;
}

//-----------------------------------------------------------------------

iLuxHandObject *cLuxPlayerHands::CreateObjectFromType(const tString& asName, eLuxHandObjectType aType)
{
    switch(aType)
    {
    case eLuxHandObjectType_Melee:
        return hplNew(cLuxHandObject_Melee, (asName, this));
    /*
    case eLuxHandObjectType_Ranged:
        return hplNew(cLuxHandObject_Ranged, (asName, this));
    */
    case eLuxHandObjectType_Ranged:
        return NULL;
    case eLuxHandObjectType_LightSource:
        return hplNew(cLuxHandObject_LightSource, (asName, this));
    }

    Error("HandObject '%s' of type %d could not be created! Type is not implemented in code!", asName.c_str(), aType);

    return NULL;
}

//-----------------------------------------------------------------------

eLuxHandObjectType cLuxPlayerHands::ToHandObjectType(const tString& asType)
{
    tString sLowType = cString::ToLowerCase(asType);

    if(sLowType == "melee")
    {
        return eLuxHandObjectType_Melee;
    }
    if(sLowType == "ranged")
    {
        return eLuxHandObjectType_Ranged;
    }
    if(sLowType == "lightsource")
    {
        return eLuxHandObjectType_LightSource;
    }

    Error("Hand object of type '%s' does not exist!", asType.c_str());
    return eLuxHandObjectType_LastEnum;
}

//-----------------------------------------------------------------------

