#include "impl/Newton/PhysicsWorldNewton.h"

#include "impl/Newton/CollideShapeNewton.h"
#include "impl/Newton/PhysicsBodyNewton.h"
#include "impl/Newton/PhysicsMaterialNewton.h"
#include "impl/Newton/CharacterBodyNewton.h"
#include "impl/Newton/PhysicsRopeNewton.h"

#include "impl/Newton/PhysicsJointBallNewton.h"
#include "impl/Newton/PhysicsJointHingeNewton.h"
#include "impl/Newton/PhysicsJointScrewNewton.h"
#include "impl/Newton/PhysicsJointSliderNewton.h"

#include "impl/Newton/PhysicsControllerNewton.h"

#include "scene/World.h"

#include "system/LowLevelSystem.h"
#include "system/FrameProfiler.h"
#include "system/Platform.h"
#include "graphics/VertexBuffer.h"
#include "graphics/LowLevelGraphics.h"
#include "math/Math.h"
#include "resources/BinaryBuffer.h"

#include <algorithm>
#include <cstdio>

namespace hpl
{

//////////////////////////////////////////////////////////////////////////
// PROFILING
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

struct cProfilePair
{
    iPhysicsBody *mpBodyA;
    iPhysicsBody *mpBodyB;
    int mlChecks;
};

struct cProfileBody
{
    iPhysicsBody *mpBody;
    int mlPairs;
    int mlChecks;
};

static bool gbProfilePairs = false;
static std::vector<cProfilePair> gvProfilePairs;
static const size_t kMaxProfilePairs = 512;
static const size_t kMaxProfileNames = 8;
//Updates faster than this are not described in the log
static const double kMinProfileTime = 0.002;

static unsigned int NewtonClock()
{
    return cPlatform::GetMicroSeconds();
}

static int GetProfileTriangles(const cProfilePair &aPair)
{
    return static_cast<cCollideShapeNewton*>(aPair.mpBodyA->GetShape())->GetTriangleNum() +
           static_cast<cCollideShapeNewton*>(aPair.mpBodyB->GetShape())->GetTriangleNum();
}

static bool SortProfilePair(const cProfilePair &aA, const cProfilePair &aB)
{
    if(aA.mlChecks != aB.mlChecks)
    {
        return aA.mlChecks > aB.mlChecks;
    }
    return GetProfileTriangles(aA) > GetProfileTriangles(aB);
}

static bool SortProfileBody(const cProfileBody &aA, const cProfileBody &aB)
{
    return aA.mlChecks > aB.mlChecks;
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// CONSTRUCTORS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

cPhysicsWorldNewton::cPhysicsWorldNewton()
    : iPhysicsWorld()
{
    //mpNewtonWorld = NewtonCreate();
    mpNewtonWorld = NewtonCreate();

    if(mpNewtonWorld == NULL)
    {
        Warning("Couldn't create newton world!\n");
    }
    else
    {
        NewtonSetPerformanceClock(mpNewtonWorld, NewtonClock);
    }

    /////////////////////////////////
    //Set default values to properties
    mvWorldSizeMin = cVector3f(0, 0, 0);
    mvWorldSizeMax = cVector3f(0, 0, 0);

    mvGravity = cVector3f(0, -9.81f, 0);
    dMaxTimeStep = 1.0 / 60.0;

    /////////////////////////////////
    //Create default material.
    int lDefaultMatId = 0;//NewtonMaterialGetDefaultGroupID(mpNewtonWorld);
    cPhysicsMaterialNewton *pMaterial = hplNew( cPhysicsMaterialNewton, ("Default", this, lDefaultMatId) );
    tPhysicsMaterialMap::value_type Val("Default", pMaterial);
    m_mapMaterials.insert(Val);
    pMaterial->UpdateMaterials();

    mpTempDepths = hplNewArray( float, 500);
    mpTempNormals = hplNewArray( float, 500 * 3);
    mpTempPoints = hplNewArray( float, 500 * 3);
}

//-----------------------------------------------------------------------

cPhysicsWorldNewton::~cPhysicsWorldNewton()
{
    DestroyAll();
    NewtonDestroy(mpNewtonWorld);

    hplDeleteArray(mpTempDepths);
    hplDeleteArray(mpTempNormals);
    hplDeleteArray(mpTempPoints);
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PUBLIC METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

void cPhysicsWorldNewton::Simulate(double adFixedDelta)
{
    //cPhysicsBodyNewton::SetUseCallback(false);
    //static lUpdate =0;
    //if(lUpdate % 30==0)
    {

        while(adFixedDelta > dMaxTimeStep)
        {
            UpdateNewton((float)dMaxTimeStep);
            adFixedDelta -= dMaxTimeStep;
        }
        UpdateNewton((float)adFixedDelta);
    }
    //lUpdate++;
    //cPhysicsBodyNewton::SetUseCallback(true);

    tPhysicsBodyListIt it = mlstBodies.begin();
    for(; it != mlstBodies.end(); ++it)
    {
        cPhysicsBodyNewton* pBody = static_cast<cPhysicsBodyNewton *>(*it);
        pBody->ClearForces();
    }
}

//-----------------------------------------------------------------------

void cPhysicsWorldNewton::UpdateNewton(float afTimeStep)
{
    if(cFrameProfiler::IsActive() == false)
    {
        NewtonUpdate(mpNewtonWorld, afTimeStep);
        return;
    }

    gvProfilePairs.clear();
    gbProfilePairs = true;
    double dStart = cFrameProfiler::GetTime();

    NewtonUpdate(mpNewtonWorld, afTimeStep);

    double dTime = cFrameProfiler::GetTime() - dStart;
    gbProfilePairs = false;

    if(dTime >= kMinProfileTime)
    {
        ProfileSlowUpdate(dTime);
    }
}

//-----------------------------------------------------------------------

void cPhysicsWorldNewton::ProfileCheckedPair(iPhysicsBody *apBodyA, iPhysicsBody *apBodyB)
{
    if(gbProfilePairs == false)
    {
        return;
    }

    //A pair is found once per update. It is checked again for every extra step that Newton
    //does for bodies that move far compared to their size (continuous collision).
    for(size_t i = 0; i < gvProfilePairs.size(); ++i)
    {
        cProfilePair &pair = gvProfilePairs[i];
        if((pair.mpBodyA == apBodyA && pair.mpBodyB == apBodyB) || (pair.mpBodyA == apBodyB && pair.mpBodyB == apBodyA))
        {
            ++pair.mlChecks;
            return;
        }
    }

    if(gvProfilePairs.size() < kMaxProfilePairs)
    {
        cProfilePair pair;
        pair.mpBodyA = apBodyA;
        pair.mpBodyB = apBodyB;
        pair.mlChecks = 1;
        gvProfilePairs.push_back(pair);
    }
}

//-----------------------------------------------------------------------

//Describes the update for the spike line of the frame profiler: which part of Newton took the time,
//and the bodies it was spent on.
void cPhysicsWorldNewton::ProfileSlowUpdate(double adTime)
{
    char vBuf[256];

    ////////////////////////////
    //Time of each part, Newton counts in microseconds (NewtonClock)
    int lChecks = 0;
    for(size_t i = 0; i < gvProfilePairs.size(); ++i)
    {
        lChecks += gvProfilePairs[i].mlChecks;
    }

    sprintf(vBuf, "  Slowest physics step: %.1f ms (forces %.1f, finding pairs %.1f, contacts %.1f, grouping %.1f, solving %.1f), %d pairs checked %d times",
            adTime * 1000.0,
            (float)NewtonReadPerformanceTicks(mpNewtonWorld, NEWTON_PROFILER_FORCE_CALLBACK_UPDATE) / 1000.0f,
            (float)NewtonReadPerformanceTicks(mpNewtonWorld, NEWTON_PROFILER_COLLISION_UPDATE_BROAD_PHASE) / 1000.0f,
            (float)NewtonReadPerformanceTicks(mpNewtonWorld, NEWTON_PROFILER_COLLISION_UPDATE_NARROW_PHASE) / 1000.0f,
            (float)NewtonReadPerformanceTicks(mpNewtonWorld, NEWTON_PROFILER_DYNAMICS_CONSTRAINT_GRAPH) / 1000.0f,
            (float)NewtonReadPerformanceTicks(mpNewtonWorld, NEWTON_PROFILER_DYNAMICS_SOLVE_CONSTRAINT_GRAPH) / 1000.0f,
            (int)gvProfilePairs.size(), lChecks);
    tString sText = vBuf;

    ////////////////////////////
    //Bodies that are awake, those with the most checks first
    std::vector<cProfileBody> vBodies;
    for(tPhysicsBodySetIt it = m_setUpdateBodies.begin(); it != m_setUpdateBodies.end(); ++it)
    {
        cProfileBody body;
        body.mpBody = *it;
        body.mlPairs = 0;
        body.mlChecks = 0;
        for(size_t i = 0; i < gvProfilePairs.size(); ++i)
        {
            if(gvProfilePairs[i].mpBodyA == body.mpBody || gvProfilePairs[i].mpBodyB == body.mpBody)
            {
                ++body.mlPairs;
                body.mlChecks += gvProfilePairs[i].mlChecks;
            }
        }
        vBodies.push_back(body);
    }
    std::sort(vBodies.begin(), vBodies.end(), SortProfileBody);

    for(size_t i = 0; i < vBodies.size() && i < kMaxProfileNames; ++i)
    {
        iPhysicsBody *pBody = vBodies[i].mpBody;
        sprintf(vBuf, "' (speed %.3f, spin %.3f, mass %.1f, %d pairs, %d checks)", pBody->GetLinearVelocity().Length(),
                pBody->GetAngularVelocity().Length(), pBody->GetMass(), vBodies[i].mlPairs, vBodies[i].mlChecks);
        sText += (i > 0 ? ", '" : "\n    Moving: '") + pBody->GetName().substr(0, 80) + vBuf;
    }

    ////////////////////////////
    //Most checked pairs, then those with the largest meshes
    std::sort(gvProfilePairs.begin(), gvProfilePairs.end(), SortProfilePair);

    for(size_t i = 0; i < gvProfilePairs.size() && i < kMaxProfileNames; ++i)
    {
        const cProfilePair &pair = gvProfilePairs[i];
        sprintf(vBuf, "' x%d (%d triangles)", pair.mlChecks, GetProfileTriangles(pair));
        sText += (i > 0 ? ", '" : "\n    Pairs: '") + pair.mpBodyA->GetName().substr(0, 80) + "' + '" +
                 pair.mpBodyB->GetName().substr(0, 80) + vBuf;
    }

    cFrameProfiler::SetSpikeText(sText, adTime);
}

//-----------------------------------------------------------------------

void cPhysicsWorldNewton::SetMaxTimeStep(double adFixedDelta)
{
    dMaxTimeStep = adFixedDelta;
}

double cPhysicsWorldNewton::GetMaxTimeStep()
{
    return dMaxTimeStep;
}

//-----------------------------------------------------------------------

void cPhysicsWorldNewton::SetWorldSize(const cVector3f &avMin, const cVector3f &avMax)
{
    mvWorldSizeMin = avMin;
    mvWorldSizeMax = avMax;

    NewtonSetWorldSize(mpNewtonWorld, avMin.v, avMax.v);
}

cVector3f cPhysicsWorldNewton::GetWorldSizeMin()
{
    return mvWorldSizeMin;
}

cVector3f cPhysicsWorldNewton::GetWorldSizeMax()
{
    return mvWorldSizeMax;
}


//-----------------------------------------------------------------------

void cPhysicsWorldNewton::SetGravity(const cVector3f& avGravity)
{
    mvGravity = avGravity;
}

//-----------------------------------------------------------------------

cVector3f cPhysicsWorldNewton::GetGravity()
{
    return mvGravity;
}

//-----------------------------------------------------------------------

void cPhysicsWorldNewton::SetAccuracyLevel(ePhysicsAccuracy aAccuracy)
{
    mAccuracy = aAccuracy;

    switch(mAccuracy)
    {
    case ePhysicsAccuracy_Low:
        NewtonSetSolverModel(mpNewtonWorld, 1);
        NewtonSetFrictionModel(mpNewtonWorld, 1);
        break;
    case ePhysicsAccuracy_Medium:
        NewtonSetSolverModel(mpNewtonWorld, 3);
        NewtonSetFrictionModel(mpNewtonWorld, 1);
        break;
    case ePhysicsAccuracy_High:
        NewtonSetSolverModel(mpNewtonWorld, 0);
        NewtonSetFrictionModel(mpNewtonWorld, 0);
        break;
    }
}

//-----------------------------------------------------------------------

ePhysicsAccuracy cPhysicsWorldNewton::GetAccuracyLevel()
{
    return mAccuracy;
}

//-----------------------------------------------------------------------

void cPhysicsWorldNewton::SetNumberOfThreads(int alThreads)
{
    NewtonSetThreadsCount(mpNewtonWorld, alThreads);
}

int cPhysicsWorldNewton::GetNumberOfThreads()
{
    return NewtonGetThreadsCount(mpNewtonWorld);
}

//-----------------------------------------------------------------------

iCollideShape *cPhysicsWorldNewton::CreateNullShape()
{
    iCollideShape *pShape = hplNew( cCollideShapeNewton, (eCollideShapeType_Null, 0, NULL,
                                    mpNewtonWorld, this) );
    mlstShapes.push_back(pShape);

    return pShape;
}

//-----------------------------------------------------------------------

iCollideShape *cPhysicsWorldNewton::CreateBoxShape(const cVector3f &avSize, cMatrixf* apOffsetMtx)
{
    iCollideShape *pShape = hplNew( cCollideShapeNewton, (eCollideShapeType_Box, avSize, apOffsetMtx,
                                    mpNewtonWorld, this) );
    mlstShapes.push_back(pShape);

    return pShape;
}

//-----------------------------------------------------------------------

iCollideShape *cPhysicsWorldNewton::CreateSphereShape(const cVector3f &avRadii, cMatrixf* apOffsetMtx)
{
    iCollideShape *pShape = hplNew( cCollideShapeNewton, (eCollideShapeType_Sphere, avRadii, apOffsetMtx,
                                    mpNewtonWorld, this) );
    mlstShapes.push_back(pShape);

    return pShape;
}

//-----------------------------------------------------------------------

iCollideShape *cPhysicsWorldNewton::CreateCylinderShape(float afRadius, float afHeight, cMatrixf* apOffsetMtx)
{
    iCollideShape *pShape = hplNew( cCollideShapeNewton, (eCollideShapeType_Cylinder,
                                    cVector3f(afRadius, afHeight, afRadius),
                                    apOffsetMtx,
                                    mpNewtonWorld, this) );
    mlstShapes.push_back(pShape);

    return pShape;
}

//-----------------------------------------------------------------------

iCollideShape *cPhysicsWorldNewton::CreateCapsuleShape(float afRadius, float afHeight, cMatrixf* apOffsetMtx)
{
    iCollideShape *pShape = hplNew( cCollideShapeNewton, (eCollideShapeType_Capsule,
                                    cVector3f(afRadius, afHeight, afRadius),
                                    apOffsetMtx,
                                    mpNewtonWorld, this) );
    mlstShapes.push_back(pShape);

    return pShape;
}

//-----------------------------------------------------------------------

iCollideShape *cPhysicsWorldNewton::CreateMeshShape(iVertexBuffer *apVtxBuffer)
{
    cCollideShapeNewton *pShape = hplNew( cCollideShapeNewton, (eCollideShapeType_Mesh, 0, NULL, mpNewtonWorld, this) );

    pShape->CreateFromVertices(apVtxBuffer->GetIndices(), apVtxBuffer->GetIndexNum(),
                               apVtxBuffer->GetFloatArray(eVertexBufferElement_Position),
                               apVtxBuffer->GetElementNum(eVertexBufferElement_Position),
                               apVtxBuffer->GetVertexNum());
    mlstShapes.push_back(pShape);

    return pShape;
}

//-----------------------------------------------------------------------

iCollideShape *cPhysicsWorldNewton::LoadMeshShapeFromBuffer(cBinaryBuffer *apBuffer)
{
    cCollideShapeNewton *pShape = hplNew( cCollideShapeNewton, (eCollideShapeType_Mesh, 0, NULL, mpNewtonWorld, this) );

    pShape->CreateFromSerializedData(apBuffer);

    mlstShapes.push_back(pShape);

    return pShape;
}

//-----------------------------------------------------------------------


void cPhysicsWorldNewton::SaveMeshShapeToBuffer(iCollideShape* apMeshShape, cBinaryBuffer *apBuffer)
{
    cCollideShapeNewton *pNewtonMeshShape = static_cast<cCollideShapeNewton *>(apMeshShape);
    pNewtonMeshShape->SaveToSerializedData(apBuffer);
}

int cPhysicsWorldNewton::GetMeshShapeBufferVersion()
{
    return NewtonWorldGetVersion() * 10 + NewtonWorldFloatSize();
}

//-----------------------------------------------------------------------

iCollideShape *cPhysicsWorldNewton::CreateCompundShape(tCollideShapeVec &avShapes)
{
    cCollideShapeNewton *pShape = hplNew( cCollideShapeNewton, (eCollideShapeType_Compound, 0, NULL, mpNewtonWorld, this) );
    pShape->CreateCompoundFromShapeVec(avShapes);
    mlstShapes.push_back(pShape);

    return pShape;
}

//-----------------------------------------------------------------------

iCollideShape *cPhysicsWorldNewton::CreateStaticSceneShape(tCollideShapeVec &avShapes, tMatrixfVec *apMatrices)
{
    cCollideShapeNewton *pShape = hplNew(    cCollideShapeNewton, (eCollideShapeType_StaticScene, 0, NULL, mpNewtonWorld, this) );

    pShape->CreateStaticSceneFromShapeVec(avShapes, apMatrices);
    mlstShapes.push_back(pShape);
    return pShape;
}

//-----------------------------------------------------------------------

iPhysicsJointBall *cPhysicsWorldNewton::CreateJointBall(const tString &asName,
        const cVector3f& avPivotPoint, const cVector3f& avPinDir,
        iPhysicsBody* apParentBody, iPhysicsBody *apChildBody)
{
    iPhysicsJointBall *pJoint = hplNew( cPhysicsJointBallNewton, (asName, apParentBody, apChildBody, this,
                                        avPivotPoint, avPinDir) );
    mlstJoints.push_back(pJoint);
    return pJoint;
}

iPhysicsJointHinge *cPhysicsWorldNewton::CreateJointHinge(const tString &asName,
        const cVector3f& avPivotPoint, const cVector3f& avPinDir,
        iPhysicsBody* apParentBody, iPhysicsBody *apChildBody)
{
    iPhysicsJointHinge *pJoint = hplNew( cPhysicsJointHingeNewton, (asName, apParentBody, apChildBody, this,
                                         avPivotPoint, avPinDir) );
    mlstJoints.push_back(pJoint);
    return pJoint;
}

iPhysicsJointSlider *cPhysicsWorldNewton::CreateJointSlider(const tString &asName,
        const cVector3f& avPivotPoint, const cVector3f& avPinDir,
        iPhysicsBody* apParentBody, iPhysicsBody *apChildBody)
{
    iPhysicsJointSlider *pJoint = hplNew( cPhysicsJointSliderNewton, (asName, apParentBody, apChildBody, this,
                                          avPivotPoint, avPinDir) );
    mlstJoints.push_back(pJoint);
    return pJoint;
}

iPhysicsJointScrew *cPhysicsWorldNewton::CreateJointScrew(const tString &asName,
        const cVector3f& avPivotPoint, const cVector3f& avPinDir,
        iPhysicsBody* apParentBody, iPhysicsBody *apChildBody)
{
    iPhysicsJointScrew *pJoint = hplNew( cPhysicsJointScrewNewton, (asName, apParentBody, apChildBody, this,
                                         avPivotPoint, avPinDir) );
    mlstJoints.push_back(pJoint);
    return pJoint;
}

//-----------------------------------------------------------------------

iPhysicsBody *cPhysicsWorldNewton::CreateBody(const tString &asName, iCollideShape *apShape)
{
    cPhysicsBodyNewton *pBody = hplNew( cPhysicsBodyNewton, (asName, this, apShape) );

    mlstBodies.push_back(pBody);

    return pBody;
}

//-----------------------------------------------------------------------

static std::vector<iPhysicsBody *> *gpBodyVec;
static void AddNewtonBodyToVector(const NewtonBody* apNewtonBody, void* userData)
{
    cPhysicsBodyNewton* pBody = (cPhysicsBodyNewton*) NewtonBodyGetUserData(apNewtonBody);
    gpBodyVec->push_back(pBody);
}

void cPhysicsWorldNewton::GetBodiesInBV(cBoundingVolume *apBV, std::vector<iPhysicsBody*> *apBodyVec)
{
    gpBodyVec = apBodyVec;

    //NewtonWorldForEachBodyInAABBDo(mpNewtonWorld,apBV->GetMin().v, apBV->GetMax().v,AddNewtonBodyToVector, NULL);
    NewtonWorldForEachBodyInAABBDo(mpNewtonWorld, apBV->GetMin().v, apBV->GetMax().v, AddNewtonBodyToVector, NULL);
}

//-----------------------------------------------------------------------

iCharacterBody *cPhysicsWorldNewton::CreateCharacterBody(const tString &asName, const cVector3f &avSize)
{
    cCharacterBodyNewton *pChar = hplNew( cCharacterBodyNewton, (asName, this, avSize) );

    mlstCharBodies.push_back(pChar);

    return pChar;
}

//-----------------------------------------------------------------------

iPhysicsMaterial *cPhysicsWorldNewton::CreateMaterial(const tString &asName)
{
    cPhysicsMaterialNewton *pMaterial = hplNew( cPhysicsMaterialNewton, (asName, this) );

    tPhysicsMaterialMap::value_type Val(asName, pMaterial);
    m_mapMaterials.insert(Val);

    pMaterial->UpdateMaterials();

    return pMaterial;
}

//-----------------------------------------------------------------------

iPhysicsController *cPhysicsWorldNewton::CreateController(const tString &asName)
{
    iPhysicsController* pController = hplNew( cPhysicsControllerNewton, (asName, this) );

    mlstControllers.push_back(pController);

    return pController;
}

//-----------------------------------------------------------------------

iPhysicsRope *cPhysicsWorldNewton::CreateRope(const tString &asName, const cVector3f &avStartPos, const cVector3f &avEndPos)
{
    iPhysicsRope *pRope = hplNew( cPhysicsRopeNewton, (asName, this, avStartPos, avEndPos));

    mlstRopes.push_back(pRope);

    return pRope;
}

//-----------------------------------------------------------------------

static bool gbRayCalcDist;
static bool gbRayCalcNormal;
static bool gbRayCalcPoint;
static iPhysicsRayCallback *gpRayCallback;
static cVector3f gvRayOrigin;
static cVector3f gvRayEnd;
static cVector3f gvRayDelta;
static float gfRayLength;
//Temp:
static cVector3f gvRayBoxMin;
static cVector3f gvRayBoxMax;

static cPhysicsRayParams gRayParams;

//////////////////////////////////////

static unsigned RayCastPrefilterFunc (const NewtonBody* apNewtonBody, const NewtonCollision* collision, void* userData)
{
    cPhysicsBodyNewton* pRigidBody = (cPhysicsBodyNewton*) NewtonBodyGetUserData(apNewtonBody);
    if(pRigidBody->IsActive() == false)
    {
        return 0;
    }

    //Temp:
    cBoundingVolume *pBv = pRigidBody->GetBoundingVolume();
    if(cMath::CheckAABBIntersection(gvRayBoxMin, gvRayBoxMax, pBv->GetMin(), pBv->GetMax()) == false)
    {
        return 0;
    }

    bool bRet = gpRayCallback->BeforeIntersect(pRigidBody);

    if(bRet)
    {
        return 1;
    }
    else
    {
        return 0;
    }
}

static float RayCastFilterFunc (const NewtonBody* apNewtonBody, const float* apNormalVec,
                                int alCollisionID, void *apUserData, float afIntersetParam)
{
    cPhysicsBodyNewton* pRigidBody = (cPhysicsBodyNewton*) NewtonBodyGetUserData(apNewtonBody);
    if(pRigidBody->IsActive() == false)
    {
        return 1;
    }

    gRayParams.mfT = afIntersetParam;

    //Calculate stuff needed.
    if(gbRayCalcDist)
    {
        gRayParams.mfDist = gfRayLength * afIntersetParam;
    }
    if(gbRayCalcNormal)
    {
        gRayParams.mvNormal.FromVec(apNormalVec);
    }
    if(gbRayCalcPoint)
    {
        gRayParams.mvPoint = gvRayOrigin + gvRayDelta * afIntersetParam;
    }

    //Call the call back
    bool bRet = gpRayCallback->OnIntersect(pRigidBody, &gRayParams);

    //return correct value.
    if(bRet)
    {
        return 1;    //afIntersetParam;
    }
    else
    {
        return 0;
    }
}

//////////////////////////////////////

void cPhysicsWorldNewton::CastRay(iPhysicsRayCallback *apCallback,
                                  const cVector3f &avOrigin, const cVector3f& avEnd,
                                  bool abCalcDist, bool abCalcNormal, bool abCalcPoint,
                                  bool abUsePrefilter)
{
    gbRayCalcPoint = abCalcPoint;
    gbRayCalcNormal = abCalcNormal;
    gbRayCalcDist = abCalcDist;

    gvRayOrigin = avOrigin;
    gvRayEnd = avEnd;

    gvRayDelta = avEnd - avOrigin;
    gfRayLength = gvRayDelta.Length();

    gpRayCallback = apCallback;

    ////////////
    //Temp:
    for(int i = 0; i < 3; ++i)
    {
        if(gvRayOrigin.v[i] > gvRayEnd.v[i])
        {
            gvRayBoxMin.v[i] = gvRayEnd.v[i];
            gvRayBoxMax.v[i] = gvRayOrigin.v[i];
        }
        else
        {
            gvRayBoxMin.v[i] = gvRayOrigin.v[i];
            gvRayBoxMax.v[i] = gvRayEnd.v[i];
        }
    }


    if(abUsePrefilter)
    {
        NewtonWorldRayCast(mpNewtonWorld, avOrigin.v, avEnd.v, RayCastFilterFunc, NULL, RayCastPrefilterFunc);
    }
    else
    {
        NewtonWorldRayCast(mpNewtonWorld, avOrigin.v, avEnd.v, RayCastFilterFunc, NULL, NULL);
    }
}

//-----------------------------------------------------------------------

static inline void CorrectNormalDirection(cVector3f& avNormal, const cVector3f& avCollidePoint, const cVector3f& avShapeACenter)
{
    cVector3f vCenterToCollidePoint = avCollidePoint - avShapeACenter;
    //A check if the normal points in the wrong direction.
    if(cMath::Vector3Dot(vCenterToCollidePoint, avNormal) > 0)
    {
        avNormal = avNormal * -1;
    }
}

bool cPhysicsWorldNewton::CheckShapeCollision(    iCollideShape* apShapeA, const cMatrixf& a_mtxA,
        iCollideShape* apShapeB, const cMatrixf& a_mtxB,
        cCollideData & aCollideData, int alMaxPoints,
        bool abCorrectNormalDirection)
{
    cCollideShapeNewton *pNewtonShapeA = static_cast<cCollideShapeNewton *>(apShapeA);
    cCollideShapeNewton *pNewtonShapeB = static_cast<cCollideShapeNewton *>(apShapeB);

    cMatrixf mtxTransposeA = a_mtxA.GetTranspose();
    cMatrixf mtxTransposeB = a_mtxB.GetTranspose();

    bool bLog = false;
    //if(alMaxPoints== 1) bLog = true;

    //////////////////////////////
    //Check compound collision
    if(pNewtonShapeA->GetType() == eCollideShapeType_Compound ||
            pNewtonShapeB->GetType() == eCollideShapeType_Compound)
    {
        int lACount = pNewtonShapeA->GetSubShapeNum();
        int lBCount = pNewtonShapeB->GetSubShapeNum();

        bool bCollision = false;
        aCollideData.mlNumOfPoints = 0;
        int lCollideDataStart = 0;

        for(int a = 0; a < lACount; a++)
        {
            for(int b = 0; b < lBCount; b++)
            {
                cCollideShapeNewton *pSubShapeA = static_cast<cCollideShapeNewton *>(pNewtonShapeA->GetSubShape(a));
                cCollideShapeNewton *pSubShapeB = static_cast<cCollideShapeNewton *>(pNewtonShapeB->GetSubShape(b));

                int lNum = NewtonCollisionCollide(mpNewtonWorld, alMaxPoints,
                                                  pSubShapeA->GetNewtonCollision(), &(mtxTransposeA.m[0][0]),
                                                  pSubShapeB->GetNewtonCollision(), &(mtxTransposeB.m[0][0]),
                                                  mpTempPoints, mpTempNormals, mpTempDepths, 0);
                if(lNum < 1)
                {
                    continue;
                }
                if(lNum > alMaxPoints )
                {
                    lNum = alMaxPoints;
                }

                bCollision = true;

                //Log("Collided %d vs %d. Num: %d\n",a,b,lNum);

                //Negate for each iteration.
                alMaxPoints -= lNum;

                for(int i = 0; i < lNum; i++)
                {
                    cCollidePoint &CollPoint = aCollideData.mvContactPoints[lCollideDataStart + i];
                    CollPoint.mfDepth =  mpTempDepths[i];

                    int lVertex = i * 3;

                    CollPoint.mvNormal.x = mpTempNormals[lVertex + 0];
                    CollPoint.mvNormal.y = mpTempNormals[lVertex + 1];
                    CollPoint.mvNormal.z = mpTempNormals[lVertex + 2];

                    CollPoint.mvPoint.x = mpTempPoints[lVertex + 0];
                    CollPoint.mvPoint.y = mpTempPoints[lVertex + 1];
                    CollPoint.mvPoint.z = mpTempPoints[lVertex + 2];

                    /////////
                    //Correct the normal
                    if(abCorrectNormalDirection && apShapeA->GetType() != eCollideShapeType_Mesh)
                    {
                        CorrectNormalDirection(CollPoint.mvNormal, CollPoint.mvPoint, a_mtxA.GetTranslation());
                    }
                }

                lCollideDataStart += lNum;
                aCollideData.mlNumOfPoints += lNum;

                if(alMaxPoints <= 0)
                {
                    break;
                }
            }
            if(alMaxPoints <= 0)
            {
                break;
            }
        }

        return bCollision;
    }
    //////////////////////////////
    //Check NON compound collision
    else
    {
        //Log(" 1\n");
        int lNum = NewtonCollisionCollide(mpNewtonWorld, alMaxPoints,
                                          pNewtonShapeA->GetNewtonCollision(), &(mtxTransposeA.m[0][0]),
                                          pNewtonShapeB->GetNewtonCollision(), &(mtxTransposeB.m[0][0]),
                                          mpTempPoints, mpTempNormals, mpTempDepths, 0);

        if(lNum < 1)
        {
            return false;
        }
        if(lNum > alMaxPoints )
        {
            lNum = alMaxPoints;
        }

        //Log(" 2\n");
        for(int i = 0; i < lNum; i++)
        {
            cCollidePoint &CollPoint = aCollideData.mvContactPoints[i];
            CollPoint.mfDepth =  mpTempDepths[i];

            int lVertex = i * 3;

            CollPoint.mvNormal.x = mpTempNormals[lVertex + 0];
            CollPoint.mvNormal.y = mpTempNormals[lVertex + 1];
            CollPoint.mvNormal.z = mpTempNormals[lVertex + 2];

            CollPoint.mvPoint.x = mpTempPoints[lVertex + 0];
            CollPoint.mvPoint.y = mpTempPoints[lVertex + 1];
            CollPoint.mvPoint.z = mpTempPoints[lVertex + 2];

            /////////
            //Correct the normal
            if(abCorrectNormalDirection && apShapeA->GetType() != eCollideShapeType_Mesh)
            {
                CorrectNormalDirection(CollPoint.mvNormal, CollPoint.mvPoint, a_mtxA.GetTranslation());
            }

        }

        aCollideData.mlNumOfPoints = lNum;
    }

    return true;
}

//-----------------------------------------------------------------------

static iLowLevelGraphics *gpLowLevelGraphics;
static cColor gDebugColor;

static void RenderDebugPolygon(void* apUserData, int alVertexCount, const dFloat* apFaceArray, int alFaceId)
{
    int i;

    i = alVertexCount - 1;
    cVector3f vP0(apFaceArray[i * 3 + 0], apFaceArray[i * 3 + 1], apFaceArray[i * 3 + 2]);
    for (i = 0; i < alVertexCount; ++i)
    {
        cVector3f vP1 (apFaceArray[i * 3 + 0], apFaceArray[i * 3 + 1], apFaceArray[i * 3 + 2]);

        gpLowLevelGraphics->DrawLine(vP0, vP1, gDebugColor);

        vP0 = vP1;
    }

}

//-----------------------------------------------------------------------

void cPhysicsWorldNewton::RenderShapeDebugGeometry(    iCollideShape *apShape, const cMatrixf& a_mtxTransform,
        iLowLevelGraphics *apLowLevel, const cColor& aColor)
{
    gpLowLevelGraphics = apLowLevel;
    gDebugColor = aColor;

    cCollideShapeNewton *pNewtonShape = static_cast<cCollideShapeNewton *>(apShape);
    NewtonCollisionForEachPolygonDo (    pNewtonShape->GetNewtonCollision(),
                                         &(a_mtxTransform.GetTranspose().m[0][0]),
                                         RenderDebugPolygon,
                                         NULL);
}

//-----------------------------------------------------------------------

void cPhysicsWorldNewton::RenderDebugGeometry(iLowLevelGraphics *apLowLevel, const cColor &aColor)
{
    tPhysicsBodyListIt it = mlstBodies.begin();
    for(; it != mlstBodies.end(); ++it)
    {
        iPhysicsBody *pBody = *it;
        pBody->RenderDebugGeometry(apLowLevel, aColor);
    }
}

//-----------------------------------------------------------------------
}
