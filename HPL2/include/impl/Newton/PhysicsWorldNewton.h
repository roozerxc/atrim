#ifndef HPL_PHYSICS_WORLD_NEWTON_H
#define HPL_PHYSICS_WORLD_NEWTON_H

#include "physics/PhysicsWorld.h"

#if defined(__linux__) || defined(__APPLE__)
#include <unistd.h>
#endif

#include <Newton.h>

namespace hpl
{
class cPhysicsWorldNewton : public iPhysicsWorld
{
public:
    cPhysicsWorldNewton();
    ~cPhysicsWorldNewton();

    void Simulate(double adFixedDelta);

    void  SetMaxTimeStep(double adFixedDelta);
    double GetMaxTimeStep();

    void SetWorldSize(const cVector3f &avMin, const cVector3f &avMax);
    cVector3f GetWorldSizeMin();
    cVector3f GetWorldSizeMax();

    void SetGravity(const cVector3f& avGravity);
    cVector3f GetGravity();

    void SetAccuracyLevel(ePhysicsAccuracy aAccuracy);
    ePhysicsAccuracy GetAccuracyLevel();

    void SetNumberOfThreads(int alThreads);
    int GetNumberOfThreads();

    iCollideShape *CreateNullShape();
    iCollideShape *CreateBoxShape(const cVector3f &avSize, cMatrixf* apOffsetMtx);
    iCollideShape *CreateSphereShape(const cVector3f &avRadii, cMatrixf* apOffsetMtx);
    iCollideShape *CreateCylinderShape(float afRadius, float afHeight, cMatrixf* apOffsetMtx);
    iCollideShape *CreateCapsuleShape(float afRadius, float afHeight, cMatrixf* apOffsetMtx);

    iCollideShape *CreateMeshShape(iVertexBuffer *apVtxBuffer);
    iCollideShape *LoadMeshShapeFromBuffer(cBinaryBuffer *apBuffer);
    void SaveMeshShapeToBuffer(iCollideShape* apMeshShape, cBinaryBuffer *apBuffer);
    int GetMeshShapeBufferVersion();

    iCollideShape *CreateCompundShape(tCollideShapeVec &avShapes);
    iCollideShape *CreateStaticSceneShape(tCollideShapeVec &avShapes, tMatrixfVec *apMatrices);

    iPhysicsJointBall *CreateJointBall(const tString &asName, const cVector3f& avPivotPoint,
                                       const cVector3f& avPinDir,
                                       iPhysicsBody* apParentBody, iPhysicsBody *apChildBody);
    iPhysicsJointHinge *CreateJointHinge(const tString &asName, const cVector3f& avPivotPoint,
                                         const cVector3f& avPinDir,
                                         iPhysicsBody* apParentBody, iPhysicsBody *apChildBody);
    iPhysicsJointSlider *CreateJointSlider(const tString &asName, const cVector3f& avPivotPoint,
                                           const cVector3f& avPinDir,
                                           iPhysicsBody* apParentBody, iPhysicsBody *apChildBody);
    iPhysicsJointScrew *CreateJointScrew(const tString &asName, const cVector3f& avPivotPoint,
                                         const cVector3f& avPinDir,
                                         iPhysicsBody* apParentBody, iPhysicsBody *apChildBody);

    iPhysicsBody *CreateBody(const tString &asName, iCollideShape *apShape);

    void GetBodiesInBV(cBoundingVolume *apBV, std::vector<iPhysicsBody*> *apBodyVec);

    iCharacterBody *CreateCharacterBody(const tString &asName, const cVector3f &avSize);

    iPhysicsMaterial *CreateMaterial(const tString &asName);

    iPhysicsController *CreateController(const tString &asName);

    iPhysicsRope *CreateRope(const tString &asName, const cVector3f &avStartPos, const cVector3f &avEndPos);

    void CastRay(iPhysicsRayCallback *apCallback,
                 const cVector3f &avOrigin, const cVector3f& avEnd,
                 bool abCalcDist, bool abCalcNormal, bool abCalcPoint,
                 bool abUsePrefilter = false);

    bool CheckShapeCollision(    iCollideShape* apShapeA, const cMatrixf& a_mtxA,
                                 iCollideShape* apShapeB, const cMatrixf& a_mtxB,
                                 cCollideData & aCollideData, int alMaxPoints,
                                 bool abCorrectNormalDirection);

    void RenderShapeDebugGeometry(    iCollideShape *apShape, const cMatrixf& a_mtxTransform,
                                      iLowLevelGraphics *apLowLevel, const cColor& aColor);
    void RenderDebugGeometry(iLowLevelGraphics *apLowLevel, const cColor& aColor);

    NewtonWorld *GetNewtonWorld()
    {
        return mpNewtonWorld;
    }

    //Two bodies that are close enough to be checked for contacts, for the frame profiler.
    static void ProfileCheckedPair(iPhysicsBody *apBodyA, iPhysicsBody *apBodyB);
private:
    void UpdateNewton(float afTimeStep);
    void ProfileSlowUpdate(double adTime);

    NewtonWorld *mpNewtonWorld;

    float *mpTempPoints;
    float *mpTempNormals;
    float *mpTempDepths;

    cVector3f mvWorldSizeMin;
    cVector3f mvWorldSizeMax;
    cVector3f mvGravity;
    double dMaxTimeStep;

    ePhysicsAccuracy mAccuracy;
};
};
#endif // HPL_PHYSICS_WORLD_NEWTON_H
