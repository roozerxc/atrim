#include "impl/OpenGL/VertexBufferOpenGL.h"

#include "system/LowLevelSystem.h"
#include "system/LoadTimer.h"

#include "graphics/LowLevelGraphics.h"

#include "math/Math.h"

#include "impl/OpenGL/VertexBufferOGL_Array.h"
#include "impl/OpenGL/VertexBufferOGL_VBO.h"

#include <memory.h>

#include <GL/glew.h>

namespace hpl
{

//////////////////////////////////////////////////////////////////////////
// GLOBAL FUNCTIONS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

unsigned int GetGLArrayFromVertexElement(eVertexBufferElement aType)
{
    switch(aType)
    {
    case eVertexBufferElement_Normal:
        return GL_NORMAL_ARRAY;
    case eVertexBufferElement_Position:
        return GL_VERTEX_ARRAY;
    case eVertexBufferElement_Color0:
        return GL_COLOR_ARRAY;
    case eVertexBufferElement_Color1:
        return GL_SECONDARY_COLOR_ARRAY;
    case eVertexBufferElement_Texture1Tangent:
        return GL_TEXTURE_COORD_ARRAY;
    case eVertexBufferElement_Texture0:
        return GL_TEXTURE_COORD_ARRAY;
    case eVertexBufferElement_Texture1:
        return GL_TEXTURE_COORD_ARRAY;
    case eVertexBufferElement_Texture2:
        return GL_TEXTURE_COORD_ARRAY;
    case eVertexBufferElement_Texture3:
        return GL_TEXTURE_COORD_ARRAY;
    case eVertexBufferElement_Texture4:
        return GL_TEXTURE_COORD_ARRAY;
    case eVertexBufferElement_User0:
        return 0;
    case eVertexBufferElement_User1:
        return 0;
    case eVertexBufferElement_User2:
        return 0;
    case eVertexBufferElement_User3:
        return 0;
    }

    return 0;
}

unsigned int  GetGLTypeFromVertexFormat(eVertexBufferElementFormat aFormat)
{
    switch(aFormat)
    {
    case eVertexBufferElementFormat_Float:
        return GL_FLOAT;
    case eVertexBufferElementFormat_Int:
        return GL_INT;
    case eVertexBufferElementFormat_Byte:
        return GL_UNSIGNED_BYTE;
    }

    return 0;
}

//-----------------------------------------------------------------------

unsigned int GetDrawModeFromDrawType(eVertexBufferDrawType aDrawType)
{
    switch(aDrawType)
    {
    case eVertexBufferDrawType_Tri:
        return GL_TRIANGLES;
    case eVertexBufferDrawType_TriStrip:
        return GL_TRIANGLE_STRIP;
    case eVertexBufferDrawType_TriFan:
        return GL_TRIANGLE_FAN;

    case eVertexBufferDrawType_Quad:
        return GL_QUADS;
    case eVertexBufferDrawType_QuadStrip:
        return GL_QUAD_STRIP;

    case eVertexBufferDrawType_Line:
        return GL_LINES;
    case eVertexBufferDrawType_LineStrip:
        return GL_LINE_STRIP;
    case eVertexBufferDrawType_LineLoop:
        return GL_LINE_LOOP;
    }

    return 0;
}

//-----------------------------------------------------------------------


//////////////////////////////////////////////////////////////////////////
// ELEMENT
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

cVtxBufferGLElementArray::cVtxBufferGLElementArray(eVertexBufferElementFormat aFormat)
{
    mlGLHandle = 0;

    mpByteArray = NULL;
    mpIntArray = NULL;
    mpFloatArray = NULL;

    switch(aFormat)
    {
    case eVertexBufferElementFormat_Float:
        mpFloatArray = hplNew(tFloatVec, ());
        break;
    case eVertexBufferElementFormat_Int:
        mpIntArray = hplNew(tIntVec, ());
        break;
    case eVertexBufferElementFormat_Byte:
        mpByteArray = hplNew(tByteVec, ());
        break;
    }
}

cVtxBufferGLElementArray::~cVtxBufferGLElementArray()
{
    if(mpByteArray)
    {
        hplDelete(mpByteArray);
    }
    if(mpIntArray)
    {
        hplDelete(mpIntArray);
    }
    if(mpFloatArray)
    {
        hplDelete(mpFloatArray);
    }
}

//-----------------------------------------------------------------------

void cVtxBufferGLElementArray::Reserve(size_t alSize)
{
    switch(mFormat)
    {
    case eVertexBufferElementFormat_Float:
        mpFloatArray->reserve(alSize);
        break;
    case eVertexBufferElementFormat_Int:
        mpIntArray->reserve(alSize);
        break;
    case eVertexBufferElementFormat_Byte:
        mpByteArray->reserve(alSize);
        break;
    }
}
void cVtxBufferGLElementArray::Resize(size_t alSize)
{
    switch(mFormat)
    {
    case eVertexBufferElementFormat_Float:
        mpFloatArray->resize(alSize);
        break;
    case eVertexBufferElementFormat_Int:
        mpIntArray->resize(alSize);
        break;
    case eVertexBufferElementFormat_Byte:
        mpByteArray->resize(alSize);
        break;
    }
}
void cVtxBufferGLElementArray::Free()
{
    //clear() keeps the memory, swapping with an empty vector does not
    switch(mFormat)
    {
    case eVertexBufferElementFormat_Float:
        tFloatVec().swap(*mpFloatArray);
        break;
    case eVertexBufferElementFormat_Int:
        tIntVec().swap(*mpIntArray);
        break;
    case eVertexBufferElementFormat_Byte:
        tByteVec().swap(*mpByteArray);
        break;
    }
}
void cVtxBufferGLElementArray::PushBack(const void *apData)
{
    switch(mFormat)
    {
    case eVertexBufferElementFormat_Float:
        mpFloatArray->push_back( *((const float*)apData) );
        break;
    case eVertexBufferElementFormat_Int:
        mpIntArray->push_back( *((const int*)apData) );
        break;
    case eVertexBufferElementFormat_Byte:
        mpByteArray->push_back( *((const unsigned char*)apData) );
        break;
    }
}

void *cVtxBufferGLElementArray::GetArrayPtr()
{
    switch(mFormat)
    {
    case eVertexBufferElementFormat_Float:
        return (mpFloatArray && !mpFloatArray->empty()) ? &(*mpFloatArray)[0] : NULL;
    case eVertexBufferElementFormat_Int:
        return (mpIntArray && !mpIntArray->empty()) ? &(*mpIntArray)[0] : NULL;
    case eVertexBufferElementFormat_Byte:
        return (mpByteArray && !mpByteArray->empty()) ? &(*mpByteArray)[0] : NULL;
    }
    return NULL;
}

size_t cVtxBufferGLElementArray::Size()
{
    switch(mFormat)
    {
    case eVertexBufferElementFormat_Float:
        return mpFloatArray->size();
    case eVertexBufferElementFormat_Int:
        return mpIntArray->size();
    case eVertexBufferElementFormat_Byte:
        return mpByteArray->size();
    }
    return 0;
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// CONSTRUCTORS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

iVertexBufferOpenGL::iVertexBufferOpenGL(    iLowLevelGraphics* apLowLevelGraphics,
        eVertexBufferType aType,
        eVertexBufferDrawType aDrawType, eVertexBufferUsageType aUsageType,
        int alReserveVtxSize, int alReserveIdxSize) :
    iVertexBuffer(apLowLevelGraphics, aType, aDrawType, aUsageType, alReserveVtxSize, alReserveIdxSize)
{
    if(alReserveIdxSize > 0)
    {
        mvIndexArray.reserve(alReserveIdxSize);
    }

    mbHasShadowDouble = false;
    mlReleasedVtxNum = -1;
    mlReleasedIdxNum = -1;

    mpLowLevelGraphics = apLowLevelGraphics;

    for(int i = 0; i < eVertexBufferElement_LastEnum; ++i)
    {
        mvElementArrayIndex[i] = -1;
    }
}

//----------------------------------------------------------------------

iVertexBufferOpenGL::~iVertexBufferOpenGL()
{
    STLDeleteAll(mvElementArrays);
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PUBLIC METHODS
//////////////////////////////////////////////////////////////////////////

void iVertexBufferOpenGL::CreateElementArray(    eVertexBufferElement aType, eVertexBufferElementFormat aFormat,
        int alElementNum, int alProgramVarIndex)
{
    //Type and format can come from files (.msh, map cache). The type indexes mvElementArrayIndex,
    //so a value outside the enum would write outside the buffer object.
    if((int)aType < 0 || (int)aType >= eVertexBufferElement_LastEnum)
    {
        Error("Invalid vertex element type %d, element array not created!\n", (int)aType);
        return;
    }
    if((int)aFormat < 0 || (int)aFormat >= eVertexBufferElementFormat_LastEnum)
    {
        Error("Invalid vertex element format %d for element type %d, element array not created!\n", (int)aFormat, (int)aType);
        return;
    }

    tVertexElementFlag elementFlag = GetVertexElementFlagFromEnum(aType);
    if(elementFlag & mVertexFlags)
    {
        Error("Vertex element of type %d already present in buffer %d!\n", aType, this);
        return;
    }
    mVertexFlags |= elementFlag;

    cVtxBufferGLElementArray *pElement = hplNew(cVtxBufferGLElementArray, (aFormat) );
    pElement->mType = aType;
    pElement->mFlag = elementFlag;
    pElement->mFormat = aFormat;
    pElement->mlElementNum = alElementNum;
    pElement->mlProgramVarIndex = alProgramVarIndex;

    if(mlReservedVtxSize > 0)
    {
        pElement->Reserve(alElementNum * mlReservedVtxSize);
    }

    mvElementArrayIndex[aType] = (char)mvElementArrays.size();

    mvElementArrays.push_back(pElement);
}
//-----------------------------------------------------------------------

void iVertexBufferOpenGL::AddVertexVec3f(eVertexBufferElement aType, const cVector3f& avVtx)
{
    cVtxBufferGLElementArray *pElement = GetElementArray(aType);

    pElement->PushBack(&avVtx.x);
    pElement->PushBack(&avVtx.y);

    if(pElement->mlElementNum > 2)
    {
        pElement->PushBack(&avVtx.z);
    }
    if(pElement->mlElementNum > 3)
    {
        float lX = 1;
        pElement->PushBack(&lX);
    }
}

//-----------------------------------------------------------------------

void iVertexBufferOpenGL::AddVertexVec4f(eVertexBufferElement aType, const cVector3f& avVtx, float afW)
{
    cVtxBufferGLElementArray *pElement = GetElementArray(aType);

    pElement->PushBack(&avVtx.x);
    pElement->PushBack(&avVtx.y);
    pElement->PushBack(&avVtx.z);
    pElement->PushBack(&afW);
}

//-----------------------------------------------------------------------

void iVertexBufferOpenGL::AddVertexColor(eVertexBufferElement aType, const cColor& aColor)
{
    cVtxBufferGLElementArray *pElement = GetElementArray(aType);

    if(pElement->mFormat == eVertexBufferElementFormat_Float)
    {
        pElement->PushBack(&aColor.r);
        pElement->PushBack(&aColor.g);
        pElement->PushBack(&aColor.b);
        pElement->PushBack(&aColor.a);
    }
}

//-----------------------------------------------------------------------

void iVertexBufferOpenGL::AddIndex(unsigned int alIndex)
{
    mvIndexArray.push_back(alIndex);
}

//-----------------------------------------------------------------------

cBoundingVolume iVertexBufferOpenGL::CreateBoundingVolume()
{
    cBoundingVolume bv;

    if( (mVertexFlags & eVertexElementFlag_Position) == 0)
    {
        Warning("Could not create bounding volume from buffer %d  because no position element was present!\n", this);
        return bv;
    }

    cVtxBufferGLElementArray *pElement = GetElementArray(eVertexBufferElement_Position);
    if(pElement == NULL || pElement->mFormat != eVertexBufferElementFormat_Float)
    {
        Warning("Could not create bounding volume since position was missing or not float format in buffer %d!\n", this);
        return bv;
    }

    float *pData = (float*)pElement->GetArrayPtr();
    if(pData == NULL)
    {
        Warning("Could not create bounding volume from buffer %d because position array is empty!\n", this);
        return bv;
    }

    bv.AddArrayPoints(pData, GetVertexNum());
    bv.CreateFromPoints(pElement->mlElementNum);

    return bv;
}

//-----------------------------------------------------------------------

bool iVertexBufferOpenGL::Compile(tVertexCompileFlag aFlags)
{
    cLoadTimerScope loadTimer(eLoadTimer_VertexBuffer);

    //////////////////////////////////////////
    //Create tangents
    if(aFlags & eVertexCompileFlag_CreateTangents)
    {
        cVtxBufferGLElementArray *pPosElement = GetElementArray(eVertexBufferElement_Position);
        cVtxBufferGLElementArray *pNormalElement = GetElementArray(eVertexBufferElement_Normal);
        cVtxBufferGLElementArray *pTextureElement = GetElementArray(eVertexBufferElement_Texture0);

        if(pPosElement == NULL || pNormalElement == NULL || pTextureElement == NULL ||
           pPosElement->GetArrayPtr() == NULL || pNormalElement->GetArrayPtr() == NULL ||
           pTextureElement->GetArrayPtr() == NULL || mvIndexArray.empty())
        {
            Warning("Cannot create tangents for buffer %d - missing or empty position/normal/texture/index data!\n", this);
        }
        else
        {
            CreateElementArray(eVertexBufferElement_Texture1Tangent, eVertexBufferElementFormat_Float, 4);

            cVtxBufferGLElementArray *pTangentElement = GetElementArray(eVertexBufferElement_Texture1Tangent);
            pTangentElement->Resize(GetVertexNum() * 4);

            float *pTangentData = (float*)pTangentElement->GetArrayPtr();
            if(pTangentData)
            {
                cMath::CreateTriTangentVectors(pTangentData,
                                               &mvIndexArray[0], GetIndexNum(),
                                               (float*)pPosElement->GetArrayPtr(),
                                               pPosElement->mlElementNum,
                                               (float*)pTextureElement->GetArrayPtr(),
                                               (float*)pNormalElement->GetArrayPtr(),
                                               GetVertexNum());
            }
        }
    }

    //////////////////////////////////////////
    //Compile implementation specific
    CompileSpecific();

    return true;
}

//-----------------------------------------------------------------------

void iVertexBufferOpenGL::CreateShadowDouble(bool abUpdateData)
{
    cVtxBufferGLElementArray *pPosElement = GetElementArray(eVertexBufferElement_Position);
    if(pPosElement == NULL)
    {
        Warning("CreateShadowDouble called on buffer %d with no position element!\n", this);
        return;
    }

    int lSize = (int)pPosElement->Size();
    if(lSize == 0)
    {
        Warning("CreateShadowDouble called on buffer %d with empty position array!\n", this);
        return;
    }

    pPosElement->Reserve(lSize * 2);

    float *pPosArray = (float*)pPosElement->GetArrayPtr();
    if(pPosArray == NULL)
    {
        return;
    }

    int lCount = lSize / 4;
    int lZero = 0;
    for(int i = 0; i < lCount; i++)
    {
        pPosElement->PushBack(&pPosArray[i * 4 + 0]);
        pPosElement->PushBack(&pPosArray[i * 4 + 1]);
        pPosElement->PushBack(&pPosArray[i * 4 + 2]);
        pPosElement->PushBack(&lZero);
    }

    mbHasShadowDouble = true;

    if(abUpdateData)
    {
        UpdateData(eVertexElementFlag_Position, false);
    }
}

//-----------------------------------------------------------------------

void iVertexBufferOpenGL::Transform(const cMatrixf &a_mtxTransform)
{
    ///////////////
    //Get position
    cVtxBufferGLElementArray *pPosElement = GetElementArray(eVertexBufferElement_Position);
    float *pPosArray = pPosElement ? (float*)pPosElement->GetArrayPtr() : NULL;
    if(pPosArray == NULL)
    {
        Warning("Transform called on buffer %d with no/empty position data!\n", this);
        return;
    }
    //The data is written as floats, 3 per position
    if(pPosElement->mFormat != eVertexBufferElementFormat_Float || pPosElement->mlElementNum < 3)
    {
        Warning("Transform called on buffer %d with position data that is not float or has less than 3 components!\n", this);
        return;
    }

    int lVtxNum = GetVertexNum();

    ///////////////
    //Get normal
    float *pNormalArray = NULL;
    cVtxBufferGLElementArray *pNormalElement = GetElementArray(eVertexBufferElement_Normal);
    if(pNormalElement && pNormalElement->GetArrayPtr())
    {
        //Written as 3 floats per vertex
        if(pNormalElement->mFormat == eVertexBufferElementFormat_Float && pNormalElement->mlElementNum >= 3 &&
           pNormalElement->Size() >= (size_t)lVtxNum * 3)
        {
            pNormalArray = (float*)pNormalElement->GetArrayPtr();
        }
        else
        {
            Warning("Transform called on buffer %d with normal data that is not float with 3 components per vertex, normals are not transformed!\n", this);
        }
    }

    ///////////////
    //Get tangent
    float *pTangentArray = NULL;
    cVtxBufferGLElementArray *pTangentElement = GetElementArray(eVertexBufferElement_Texture1Tangent);
    if(pTangentElement && pTangentElement->GetArrayPtr())
    {
        //Written as 4 floats per vertex
        if(pTangentElement->mFormat == eVertexBufferElementFormat_Float && pTangentElement->mlElementNum >= 4 &&
           pTangentElement->Size() >= (size_t)lVtxNum * 4)
        {
            pTangentArray = (float*)pTangentElement->GetArrayPtr();
        }
        else
        {
            Warning("Transform called on buffer %d with tangent data that is not float with 4 components per vertex, tangents are not transformed!\n", this);
        }
    }

    //////////////////////
    // Get variables
    cMatrixf mtxRot = a_mtxTransform.GetRotation();
    cMatrixf mtxNormalRot = cMath::MatrixInverse(mtxRot).GetTranspose();

    int lVtxStride = pPosElement->mlElementNum;
    int lShadowDoubleOffset = GetVertexNum() * 4;

    //////////////////////
    // Iterate and transform data
    for(int i = 0; i < lVtxNum; i++)
    {
        //////////////////
        // Position
        if(pPosArray)
        {
            float *pPos = &pPosArray[i * lVtxStride];

            cVector3f vPos = cMath::MatrixMul(a_mtxTransform, cVector3f(pPos[0], pPos[1], pPos[2]));
            pPos[0] = vPos.x;
            pPos[1] = vPos.y;
            pPos[2] = vPos.z;

            if(mbHasShadowDouble && (size_t)(i * lVtxStride + lShadowDoubleOffset) + 3 <= pPosElement->Size())
            {
                float *pExtraPos = &pPosArray[i * lVtxStride + lShadowDoubleOffset];
                pExtraPos[0] = vPos.x;
                pExtraPos[1] = vPos.y;
                pExtraPos[2] = vPos.z;
            }
        }

        //////////////////
        // Normals
        if(pNormalArray)
        {
            float *pNorm = &pNormalArray[i * 3];

            cVector3f vNorm = cMath::MatrixMul3x3(mtxNormalRot, cVector3f(pNorm[0], pNorm[1], pNorm[2]));
            vNorm.Normalize();
            pNorm[0] = vNorm.x;
            pNorm[1] = vNorm.y;
            pNorm[2] = vNorm.z;
        }

        //////////////////
        // Tangents
        if(pTangentArray)
        {
            float *pTan = &pTangentArray[i * 4];

            cVector3f vTan = cMath::MatrixMul3x3(mtxRot, cVector3f(pTan[0], pTan[1], pTan[2]));
            vTan.Normalize();
            pTan[0] = vTan.x;
            pTan[1] = vTan.y;
            pTan[2] = vTan.z;
        }
    }

    ////////////////////////////
    //Update the data
    tVertexElementFlag vtxFlag = eVertexElementFlag_Position;
    if(pNormalArray)
    {
        vtxFlag |= eVertexElementFlag_Normal;
    }
    if(pTangentArray)
    {
        vtxFlag |= eVertexElementFlag_Texture1;
    }

    UpdateData(vtxFlag, false);
}

//-----------------------------------------------------------------------

int iVertexBufferOpenGL::GetElementNum(eVertexBufferElement aElement)
{
    cVtxBufferGLElementArray *pElement = GetElementArray(aElement);
    if(pElement == NULL)
    {
        return 0;
    }

    return pElement->mlElementNum;
}

//-----------------------------------------------------------------------

eVertexBufferElementFormat iVertexBufferOpenGL::GetElementFormat(eVertexBufferElement aElement)
{
    cVtxBufferGLElementArray *pElement = GetElementArray(aElement);
    if(pElement == NULL)
    {
        return eVertexBufferElementFormat_LastEnum;
    }

    return pElement->mFormat;
}

//-----------------------------------------------------------------------

int iVertexBufferOpenGL::GetElementProgramVarIndex(eVertexBufferElement aElement)
{
    cVtxBufferGLElementArray *pElement = GetElementArray(aElement);
    if(pElement == NULL)
    {
        return 0;
    }

    return pElement->mlProgramVarIndex;
}

//-----------------------------------------------------------------------

//The format can come from a file (.msh, map cache). An array is only handed out as the type
//it holds: a byte array returned as float would be read and written 4 bytes per element.
float *iVertexBufferOpenGL::GetFloatArray(eVertexBufferElement aElement)
{
    cVtxBufferGLElementArray *pElement = GetElementArray(aElement);
    if(pElement == NULL || pElement->mFormat != eVertexBufferElementFormat_Float)
    {
        return NULL;
    }

    return (float*)pElement->GetArrayPtr();
}

int *iVertexBufferOpenGL::GetIntArray(eVertexBufferElement aElement)
{
    cVtxBufferGLElementArray *pElement = GetElementArray(aElement);
    if(pElement == NULL || pElement->mFormat != eVertexBufferElementFormat_Int)
    {
        return NULL;
    }

    return (int*)pElement->GetArrayPtr();
}

unsigned char *iVertexBufferOpenGL::GetByteArray(eVertexBufferElement aElement)
{
    cVtxBufferGLElementArray *pElement = GetElementArray(aElement);
    if(pElement == NULL || pElement->mFormat != eVertexBufferElementFormat_Byte)
    {
        return NULL;
    }

    return (unsigned char*)pElement->GetArrayPtr();
}

//-----------------------------------------------------------------------

unsigned int *iVertexBufferOpenGL::GetIndices()
{
    return mvIndexArray.empty() ? NULL : &mvIndexArray[0];
}

//-----------------------------------------------------------------------

void iVertexBufferOpenGL::ResizeArray(eVertexBufferElement aElement, int alSize)
{
    cVtxBufferGLElementArray *pElement = GetElementArray(aElement);
    if(pElement == NULL)
    {
        return;
    }

    pElement->Resize(alSize);
}

//-----------------------------------------------------------------------

void iVertexBufferOpenGL::ResizeIndices(int alSize)
{
    mvIndexArray.resize(alSize);
}

//-----------------------------------------------------------------------

int iVertexBufferOpenGL::GetArraySize(eVertexBufferElement aElement)
{
    cVtxBufferGLElementArray *pElement = GetElementArray(aElement);
    if(pElement == NULL)
    {
        return 0;
    }

    return (int)pElement->Size();
}

//-----------------------------------------------------------------------

iVertexBuffer *iVertexBufferOpenGL::CreateCopy(    eVertexBufferType aType, eVertexBufferUsageType aUsageType,
        tVertexElementFlag alVtxToCopy)
{
    if(alVtxToCopy == eFlagBit_All)
    {
        alVtxToCopy = mVertexFlags;
    }
    if(mlReleasedVtxNum >= 0)
    {
        Error("Vertex buffer %d is copied after its data in system memory was released, the copy is empty!\n", this);
    }

    iVertexBufferOpenGL *pVtxBuff;
    if(mpLowLevelGraphics->GetCaps(eGraphicCaps_VertexBufferObject) && aType == eVertexBufferType_Hardware)
    {
        pVtxBuff = hplNew( cVertexBufferOGL_VBO, (mpLowLevelGraphics, mDrawType, aUsageType, GetVertexNum(), GetIndexNum()) );
    }
    else
    {
        pVtxBuff = hplNew( cVertexBufferOGL_Array, (mpLowLevelGraphics, mDrawType, aUsageType, GetVertexNum(), GetIndexNum()) );
    }

    //Copy the vertices to the new buffer.
    for(size_t i = 0; i < mvElementArrays.size(); ++i)
    {
        cVtxBufferGLElementArray *pSrcElement = mvElementArrays[i];
        if( (pSrcElement->mFlag & alVtxToCopy) == 0)
        {
            continue;
        }

        pVtxBuff->CreateElementArray(pSrcElement->mType, pSrcElement->mFormat, pSrcElement->mlElementNum, pSrcElement->mlProgramVarIndex);
        cVtxBufferGLElementArray *pDestElement = pVtxBuff->GetElementArray(pSrcElement->mType);

        pDestElement->Resize(pSrcElement->Size());

        void *pSrcData = pSrcElement->GetArrayPtr();
        void *pDstData = pDestElement->GetArrayPtr();
        if(pSrcData && pDstData && pSrcElement->Size() > 0)
        {
            memcpy(pDstData, pSrcData,
                   pSrcElement->Size() * GetVertexFormatByteSize(pSrcElement->mFormat));
        }
    }

    //Copy indices to the new buffer
    pVtxBuff->ResizeIndices((int)mvIndexArray.size());
    if(mvIndexArray.empty() == false)
    {
        unsigned int *pSrcIdx = GetIndices();
        unsigned int *pDstIdx = pVtxBuff->GetIndices();
        if(pSrcIdx && pDstIdx)
        {
            memcpy(pDstIdx, pSrcIdx, mvIndexArray.size() * sizeof(unsigned int));
        }
    }

    pVtxBuff->mbTangents = mbTangents;
    pVtxBuff->mbHasShadowDouble = mbHasShadowDouble;

    pVtxBuff->Compile(0);

    return pVtxBuff;
}

//-----------------------------------------------------------------------

int iVertexBufferOpenGL::GetVertexNum()
{
    if(mlReleasedVtxNum >= 0)
    {
        return mlReleasedVtxNum;
    }

    cVtxBufferGLElementArray *pPosElement = GetElementArray(eVertexBufferElement_Position);
    if(pPosElement == NULL || pPosElement->mlElementNum <= 0)
    {
        return 0;
    }

    int lSize = (int)pPosElement->Size() / pPosElement->mlElementNum;

    //If there is a shadow double, just return the length of the first half.
    if(mbHasShadowDouble)
    {
        return lSize / 2;
    }
    else
    {
        return lSize;
    }
}

//-----------------------------------------------------------------------

int iVertexBufferOpenGL::GetIndexNum()
{
    if(mlReleasedIdxNum >= 0)
    {
        return mlReleasedIdxNum;
    }

    return (int)mvIndexArray.size();
}

//-----------------------------------------------------------------------

/////////////////////////////////////////////////////////////////////////
// PRIVATE METHODS
/////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------


//-----------------------------------------------------------------------

}


