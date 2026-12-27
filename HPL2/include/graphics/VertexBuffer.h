#ifndef HPL_VERTEXBUFFER_H
#define HPL_VERTEXBUFFER_H

#include "graphics/GraphicsTypes.h"
#include "math/MathTypes.h"
#include "system/SystemTypes.h"
#include "math/BoundingVolume.h"

namespace hpl
{

class cBoundingVolume;
class iLowLevelGraphics;

//-----------------------------------------------------

class iVertexBuffer
{
public:
    iVertexBuffer(iLowLevelGraphics* apLowLevelGraphics,
                  eVertexBufferType aType,
                  eVertexBufferDrawType aDrawType, eVertexBufferUsageType aUsageType,
                  int alReserveVtxSize, int alReserveIdxSize) :
        mType(aType), mVertexFlags(0),
        mpLowLevelGraphics(apLowLevelGraphics),
        mDrawType(aDrawType), mUsageType(aUsageType),
        mlReservedVtxSize(alReserveVtxSize), mlReservedIdxSize(alReserveIdxSize),
        mlElementNum(-1) {}

    virtual ~iVertexBuffer() {}

    /**
     * Debug (GraphicsAdvanced DebugVerifyVertexState): before each draw, check that the graphics
     * API state really is this buffer's (arrays and index buffer). A mismatch is logged and fixed.
     */
    static bool& DebugVerifyState()
    {
        static bool bVerify = false;
        return bVerify;
    }

    inline eVertexBufferType GetType() const
    {
        return mType;
    }

    virtual void CreateElementArray(    eVertexBufferElement aType, eVertexBufferElementFormat aFormat,
                                        int alElementNum, int alProgramVarIndex = 0) = 0;

    virtual void AddVertexVec3f(eVertexBufferElement aElement, const cVector3f& avVtx) = 0;
    virtual void AddVertexVec4f(eVertexBufferElement aElement, const cVector3f& avVtx, float afW) = 0;
    virtual void AddVertexColor(eVertexBufferElement aElement, const cColor& aColor) = 0;
    virtual void AddIndex(unsigned int alIndex) = 0;

    virtual bool Compile(tVertexCompileFlag aFlags) = 0;
    virtual void UpdateData(tVertexElementFlag aTypes, bool abIndices) = 0;

    /**
    * This creates a double of the vertex array with w=0.
    * \param abUpdateData if the hardware buffer should be updated as well.
    */
    virtual void CreateShadowDouble(bool abUpdateData) = 0;

    /**
     * Transform the entire buffer with transform.
    */
    virtual void Transform(const cMatrixf &mtxTransform) = 0;

    virtual void Draw(eVertexBufferDrawType aDrawType = eVertexBufferDrawType_LastEnum) = 0;
    virtual void DrawIndices(    unsigned int *apIndices, int alCount,
                                 eVertexBufferDrawType aDrawType = eVertexBufferDrawType_LastEnum) = 0;

    virtual void Bind() = 0;
    virtual void UnBind() = 0;

    virtual iVertexBuffer *CreateCopy(    eVertexBufferType aType, eVertexBufferUsageType aUsageType,
                                          tVertexElementFlag alVtxToCopy) = 0;

    virtual cBoundingVolume CreateBoundingVolume() = 0;

    virtual int GetElementNum(eVertexBufferElement aElement) = 0;
    virtual eVertexBufferElementFormat GetElementFormat(eVertexBufferElement aElement) = 0;
    virtual int GetElementProgramVarIndex(eVertexBufferElement aElement) = 0;
    virtual float *GetFloatArray(eVertexBufferElement aElement) = 0;
    virtual int *GetIntArray(eVertexBufferElement aElement) = 0;
    virtual unsigned char *GetByteArray(eVertexBufferElement aElement) = 0;

    virtual unsigned int *GetIndices() = 0;

    virtual int GetVertexNum() = 0;
    virtual int GetIndexNum() = 0;

    /**
     * Resizes an array to a custom size, the size is number of elements and NOT number of vertices.
     */
    virtual void ResizeArray(eVertexBufferElement aElement, int alSize) = 0;
    virtual void ResizeIndices(int alSize) = 0;
    /**
     * Size of an array, the size is number of elements and NOT number of vertices. 0 if there is no such array.
     */
    virtual int GetArraySize(eVertexBufferElement aElement) = 0;

    /**
     * Frees the vertices and indices in system memory if the graphics card has its own copy of them.
     * The buffer can be drawn as before and keeps its vertex and index count, but the arrays are gone
     * (NULL) and it can not be changed or copied. Only for static buffers that nothing reads anymore.
     * \return number of bytes that were freed
     */
    virtual size_t ReleaseSystemData()
    {
        return 0;
    }
    /**
     * Gets the positions and indices back from the graphics card after ReleaseSystemData. Slow, for debugging.
     * \return true if positions and indices are in system memory
     */
    virtual bool RestoreSystemPositions()
    {
        return true;
    }

    /**
     * Set the number of of elements to draw.
     * \param alNum If < 0, draw all indices.
     */
    void SetElementNum(int alNum)
    {
        mlElementNum = alNum;
    }
    int GetElementNum()
    {
        return mlElementNum;
    }

    tVertexElementFlag GetVertexElementFlags()
    {
        return mVertexFlags;
    }

protected:
    iLowLevelGraphics *mpLowLevelGraphics;

    eVertexBufferType mType;
    tVertexElementFlag mVertexFlags;
    eVertexBufferDrawType mDrawType;
    eVertexBufferUsageType mUsageType;

    int mlReservedVtxSize;
    int mlReservedIdxSize;

    int mlElementNum;

    bool mbTangents;
};

};
#endif // HPL_RENDERER3D_H
