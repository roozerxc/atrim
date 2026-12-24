#include "LuxHandObject.h"

#include "LuxMap.h"

//////////////////////////////////////////////////////////////////////////
// CONSTRUCTORS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

iLuxHandObject::iLuxHandObject(const tString& asName, cLuxPlayerHands *apHands)
{
    msName = asName;
    mType = eLuxHandObjectType_LastEnum; // set by cLuxPlayerHands::LoadHandObject

    mpHands = apHands;

    m_mtxOffset = cMatrixf::Identity;
    mpMeshEntity = NULL;
    mpMesh = NULL;

    mfPenumbraDrawTime = -1;
    mfPenumbraHolsterTime = -1;
    mbHasPenumbraHolsterOffset = false;
    mvPenumbraHolsterOffset = 0;
    mbHasPenumbraHolsterRotation = false;
    mvPenumbraHolsterRotation = 0;
    mbPenumbraPivotValid = false;
    mvPenumbraPivot = 0;
}

iLuxHandObject::~iLuxHandObject()
{
    if(mpMesh)
    {
        gpBase->mpEngine->GetResources()->GetMeshManager()->Destroy(mpMesh);
    }
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// LOADER
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

cLuxHandObjectLoader::cLuxHandObjectLoader(const tString& asName) : cEntityLoader_Object(asName)
{
    mpHandObject = NULL;
}

//-----------------------------------------------------------------------

void cLuxHandObjectLoader::BeforeLoad(cXmlElement *apRootElem, const cMatrixf &a_mtxTransform, cWorld *apWorld, cResourceVarsObject *apInstanceVars)
{

}

void cLuxHandObjectLoader::AfterLoad(cXmlElement *apRootElem, const cMatrixf &a_mtxTransform, cWorld *apWorld, cResourceVarsObject *apInstanceVars)
{
    ///////////////////////////////
    // Load mesh

    //If hand object has not saved mesh, save it and increase user count!
    if(mpHandObject->mpMesh == NULL)
    {
        mpMesh->IncUserCount();
        mpHandObject->mpMesh = mpMesh;
    }

    mpHandObject->mpMeshEntity = mpEntity;


    ///////////////////////////////
    // Load light, billboard and particles
    mpHandObject->mvBillboards = mvBillboards;
    mpHandObject->mvParticleSystems = mvParticleSystems;
    mpHandObject->mvLights = mvLights;

    if(mpEntity)
    {
        cMatrixf mtxInvModel = cMath::MatrixInverse(mpEntity->GetLocalMatrix());

        for(size_t i = 0; i < mvBillboards.size(); ++i)
        {
            cBillboard *pBB = mvBillboards[i];
            cMatrixf mtxLocal = cMath::MatrixMul(mtxInvModel, pBB->GetLocalMatrix());
            pBB->SetMatrix(mtxLocal);

            mpEntity->AddChild(pBB);
        }

        for(size_t i = 0; i < mvLights.size(); ++i)
        {
            iLight *pLight = mvLights[i];
            cMatrixf mtxLocal = cMath::MatrixMul(mtxInvModel, pLight->GetLocalMatrix());
            pLight->SetMatrix(mtxLocal);

            mpEntity->AddChild(pLight);
        }
    }
}

//-----------------------------------------------------------------------


//////////////////////////////////////////////////////////////////////////
// PUBLIC METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

bool iLuxHandObject::LoadMainData(cXmlElement *apMainElem)
{
    msModelFile = apMainElem->GetAttributeString("Model");

    return true;
}

//-----------------------------------------------------------------------

void iLuxHandObject::LoadSettings(cXmlElement *apVarsElem)
{
    /////////////////////////////
    //Load base settings

    //Offset matrix
    cVector3f vOffsetScale = apVarsElem->GetAttributeVector3f("OffsetScale", 1);
    cVector3f vOffsetRotation = cMath::Vector3ToRad(apVarsElem->GetAttributeVector3f("OffsetRotation", 0));
    cVector3f vOffsetPos = apVarsElem->GetAttributeVector3f("OffsetPosition", 0);

    m_mtxOffset = cMath::MatrixMul(cMath::MatrixRotate(vOffsetRotation, eEulerRotationOrder_XYZ), cMath::MatrixScale(vOffsetScale));
    m_mtxOffset.SetTranslation(vOffsetPos);

    //Animations
    msHandsAnim_Idle =        apVarsElem->GetAttributeString("HandsAnim_Idle", "");
    msHandsAnim_Draw =        apVarsElem->GetAttributeString("HandsAnim_Draw", "");
    msHandsAnim_Holster =    apVarsElem->GetAttributeString("HandsAnim_Holster", "");

    //Bone that object attaches to
    msAttachBoneName =    apVarsElem->GetAttributeString("AttachBoneName", "attachpoint");

    //Penumbra movement style draw/holster (like EquipTime, UnequipTime and the
    //Equip/UnequipPose of Penumbra's .hud files)
    mfPenumbraDrawTime = apVarsElem->GetAttributeFloat("PenumbraDrawTime", -1);
    mfPenumbraHolsterTime = apVarsElem->GetAttributeFloat("PenumbraHolsterTime", -1);
    mbHasPenumbraHolsterOffset = apVarsElem->GetAttributeString("PenumbraHolsterOffset", "") != "";
    mvPenumbraHolsterOffset = apVarsElem->GetAttributeVector3f("PenumbraHolsterOffset", 0);
    mbHasPenumbraHolsterRotation = apVarsElem->GetAttributeString("PenumbraHolsterRotation", "") != "";
    mvPenumbraHolsterRotation = cMath::Vector3ToRad(apVarsElem->GetAttributeVector3f("PenumbraHolsterRotation", 0));
    mbPenumbraPivotValid = false;
    mvPenumbraPivot = 0;


    /////////////////////////////
    //Load implemented vars
    LoadImplementedVars(apVarsElem);
}

//-----------------------------------------------------------------------

void iLuxHandObject::CreateEntity(cLuxMap *apMap)
{
    if(mpMeshEntity)
    {
        return;
    }

    ///////////////////////
    // Load the entity
    tString sFile = "models/player/" + msName + "/" + msModelFile;
    apMap->GetWorld()->CreateEntity("PlayerHands", cMatrixf::Identity, sFile);

    ///////////////////////
    // Set up the mesh
    if(mpMeshEntity)
    {
        mpMeshEntity->SetMatrix(m_mtxOffset);
        mpMeshEntity->SetRenderFlagBit(eRenderableFlag_ShadowCaster, false);
        mpMeshEntity->SetRenderFlagBit(eRenderableFlag_VisibleInReflection, false);

        ImplementedCreateEntity(apMap);
    }
}

//-----------------------------------------------------------------------

void iLuxHandObject::DestroyEntity(cLuxMap *apMap)
{
    cWorld *pWorld = apMap->GetWorld();
    if(mpMeshEntity)
    {
        pWorld->DestroyMeshEntity(mpMeshEntity);
        mpMeshEntity = NULL;
    }

    for(size_t i = 0; i < mvBillboards.size(); ++i)
    {
        pWorld->DestroyBillboard(mvBillboards[i]);
    }
    mvBillboards.clear();

    for(size_t i = 0; i < mvParticleSystems.size(); ++i)
    {
        pWorld->DestroyParticleSystem(mvParticleSystems[i]);
    }
    mvParticleSystems.clear();

    for(size_t i = 0; i < mvLights.size(); ++i)
    {
        pWorld->DestroyLight(mvLights[i]);
    }
    mvLights.clear();

    ImplementedDestroyEntity(apMap);
}

//-----------------------------------------------------------------------

void iLuxHandObject::Reset()
{
    ResetEntityContainers();

    if(mpMesh)
    {
        gpBase->mpEngine->GetResources()->GetMeshManager()->Destroy(mpMesh);
        mpMesh = NULL;
    }

    ImplementedReset();
}

//-----------------------------------------------------------------------

void iLuxHandObject::ResetEntityContainers()
{
    mpMeshEntity = NULL;
    mvBillboards.clear();
    mvParticleSystems.clear();
    mvLights.clear();
}

void iLuxHandObject::SetSetEntitiesVisible(bool abVisible)
{
    if(mpMeshEntity)
    {
        mpMeshEntity->SetVisible(abVisible);
        mpMeshEntity->SetActive(abVisible);
    }

    for(size_t i = 0; i < mvBillboards.size(); ++i)
    {
        mvBillboards[i]->SetVisible(abVisible);
    }

    for(size_t i = 0; i < mvParticleSystems.size(); ++i)
    {
        mvParticleSystems[i]->SetVisible(abVisible);
        mvParticleSystems[i]->SetActive(abVisible);
    }

    for(size_t i = 0; i < mvLights.size(); ++i)
    {
        mvLights[i]->SetVisible(abVisible);
        mvLights[i]->SetActive(abVisible);
    }
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PRIVATE METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------


//-----------------------------------------------------------------------

