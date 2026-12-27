#ifndef HPL_COLLIDE_SHAPE_NEWTON_H
#define HPL_COLLIDE_SHAPE_NEWTON_H

#if defined(__linux__) || defined(__APPLE__)
#include <unistd.h>
#endif

#include <Newton.h>
#include "physics/CollideShape.h"

#include "math/MathTypes.h"

namespace hpl
{

class iVertexBuffer;
class iCollideShape;
class cBinaryBuffer;

typedef std::vector<iCollideShape *> tCollideShapeVec;
typedef tCollideShapeVec::iterator tCollideShapeVecIt;

class cCollideShapeNewton : public iCollideShape
{
public:
    cCollideShapeNewton(eCollideShapeType aType, const cVector3f &avSize,
                        cMatrixf* apOffsetMtx, NewtonWorld* apNewtonWorld,
                        iPhysicsWorld *apWorld);
    ~cCollideShapeNewton();

    iCollideShape *GetSubShape(int alIdx);
    int GetSubShapeNum();

    cVector3f GetInertia(float afMass);

    void CreateStaticSceneFromShapeVec(tCollideShapeVec &avShapes, tMatrixfVec *apMatrices);
    void CreateCompoundFromShapeVec(tCollideShapeVec &avShapes);
    void CreateFromVertices(const unsigned int* apIndexArray, int alIndexNum,
                            const float *apVertexArray, int alVtxStride, int alVtxNum);

    void SaveToSerializedData(cBinaryBuffer* apBinBuffer);
    void CreateFromSerializedData(cBinaryBuffer* apBinBuffer);

    //Triangles of a mesh shape, 0 for all other shapes. Slow the first time.
    int GetTriangleNum();

    NewtonCollision *GetNewtonCollision()
    {
        return mpNewtonCollision;
    }

private:
    NewtonCollision *mpNewtonCollision;
    NewtonWorld *mpNewtonWorld;
    int mlTriangleNum;

    tCollideShapeVec mvSubShapes;
};
};
#endif // HPL_COLLIDE_SHAPE_NEWTON_H
