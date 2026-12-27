#include "impl/OpenGL/VertexBufferOGL_VBO.h"

#include "system/LowLevelSystem.h"
#include "math/Math.h"

#include "impl/SDL/LowLevelGraphicsSDL.h"

#include <memory.h>

#include <GL/glew.h>


namespace hpl
{

#define BUFFER_OFFSET(i) ((void*)(i*sizeof(float)))

static GLuint gBoundElementBuffer = 0;

static inline void BindElementBuffer(GLuint alHandle)
{
    if(gBoundElementBuffer == alHandle)
    {
        return;
    }
    gBoundElementBuffer = alHandle;
    glBindBufferARB(GL_ELEMENT_ARRAY_BUFFER_ARB, alHandle);
}

static inline void ReleaseElementBuffer()
{
    if(gBoundElementBuffer != 0)
    {
        gBoundElementBuffer = 0;
        glBindBufferARB(GL_ELEMENT_ARRAY_BUFFER_ARB, 0);
    }
}

#ifndef HPL_VBO_MASKED_REPACK
#define HPL_VBO_MASKED_REPACK 1
#endif

static inline void PackElementStrided(char *apDst, size_t alDstStride, const char *apSrc,
                                      size_t alElementBytes, int alCount)
{
    switch(alElementBytes)
    {
    case 4:
        for(int v = 0; v < alCount; ++v) { memcpy(apDst, apSrc, 4); apDst += alDstStride; apSrc += 4; }
        break;
    case 8:
        for(int v = 0; v < alCount; ++v) { memcpy(apDst, apSrc, 8); apDst += alDstStride; apSrc += 8; }
        break;
    case 12:
        for(int v = 0; v < alCount; ++v) { memcpy(apDst, apSrc, 12); apDst += alDstStride; apSrc += 12; }
        break;
    case 16:
        for(int v = 0; v < alCount; ++v) { memcpy(apDst, apSrc, 16); apDst += alDstStride; apSrc += 16; }
        break;
    default:
        for(int v = 0; v < alCount; ++v) { memcpy(apDst, apSrc, alElementBytes); apDst += alDstStride; apSrc += alElementBytes; }
        break;
    }
}

//////////////////////////////////////////////////////////////////////////
// COMPACT VERTICES
//////////////////////////////////////////////////////////////////////////

//The arrays on the CPU are always floats, only the copy in the buffer object is made smaller:
//72 bytes for a normal mesh vertex becomes 52 (CompactVertices=1) or 40 (2).
enum eVertexPack
{
    eVertexPack_None,           //Stored as is
    eVertexPack_Float4To3,      //Positions with w = 1, OpenGL adds the 1
    eVertexPack_Float3To2,      //Uvs with z = 0, OpenGL adds the 0
    eVertexPack_MeshUvTo2,      //Uvs where z is not used, many .msh files have garbage in it
    eVertexPack_ColorToByte,    //Colors in the 0 - 1 range
    eVertexPack_NormalToShort,  //Three shorts and two bytes of padding
    eVertexPack_TangentToShort, //Not scaled back by OpenGL (texture coordinate), the vertex shader normalizes it
};

//The buffer that the vertex pointers are set up for. Needs new ones if its layout changes.
static cVertexBufferOGL_VBO *gpPointerBuffer = NULL;

static size_t GetVertexPackBytes(int alPack, size_t alNormalBytes)
{
    switch(alPack)
    {
    case eVertexPack_Float4To3:
        return 12;
    case eVertexPack_Float3To2:
    case eVertexPack_MeshUvTo2:
    case eVertexPack_NormalToShort:
    case eVertexPack_TangentToShort:
        return 8;
    case eVertexPack_ColorToByte:
        return 4;
    }
    return alNormalBytes;
}

//Only the direction matters, so a vector that is too long for the format is made shorter.
static inline void PackDirection(const float *apSrc, short *apDst)
{
    float fMax = 1.0f;
    for(int i = 0; i < 3; ++i)
    {
        float fAbs = apSrc[i] < 0 ? -apSrc[i] : apSrc[i];
        if((fAbs <= 3.4e38f) == false)
        {
            //NaN or infinite
            apDst[0] = apDst[1] = apDst[2] = 0;
            return;
        }
        if(fAbs > fMax)
        {
            fMax = fAbs;
        }
    }
    const float fMul = 32767.0f / fMax;
    for(int i = 0; i < 3; ++i)
    {
        float fX = apSrc[i] * fMul;
        apDst[i] = (short)(fX < 0 ? fX - 0.5f : fX + 0.5f);
    }
}

//Returns false if the data does not fit the format
static bool PackElementCompact(char *apDst, size_t alDstStride, const float *apSrc, int alPack, int alCount)
{
    switch(alPack)
    {
    case eVertexPack_Float4To3:
        for(int v = 0; v < alCount; ++v)
        {
            if(apSrc[3] != 1.0f)
            {
                return false;
            }
            memcpy(apDst, apSrc, 12);
            apDst += alDstStride;
            apSrc += 4;
        }
        return true;

    case eVertexPack_Float3To2:
    case eVertexPack_MeshUvTo2:
        for(int v = 0; v < alCount; ++v)
        {
            if(alPack == eVertexPack_Float3To2 && apSrc[2] != 0.0f)
            {
                return false;
            }
            memcpy(apDst, apSrc, 8);
            apDst += alDstStride;
            apSrc += 3;
        }
        return true;

    case eVertexPack_ColorToByte:
        for(int v = 0; v < alCount; ++v)
        {
            unsigned char vCol[4];
            for(int i = 0; i < 4; ++i)
            {
                if((apSrc[i] >= 0.0f && apSrc[i] <= 1.0f) == false)
                {
                    return false;
                }
                vCol[i] = (unsigned char)(apSrc[i] * 255.0f + 0.5f);
            }
            memcpy(apDst, vCol, 4);
            apDst += alDstStride;
            apSrc += 4;
        }
        return true;

    case eVertexPack_NormalToShort:
        for(int v = 0; v < alCount; ++v)
        {
            short vDir[4];
            PackDirection(apSrc, vDir);
            vDir[3] = 0;
            memcpy(apDst, vDir, 8);
            apDst += alDstStride;
            apSrc += 3;
        }
        return true;

    case eVertexPack_TangentToShort:
        for(int v = 0; v < alCount; ++v)
        {
            short vDir[4];
            PackDirection(apSrc, vDir);
            //Only the sign is used, it is the side that the binormal is on
            vDir[3] = apSrc[3] < 0 ? -32767 : (apSrc[3] > 0 ? 32767 : 0);
            memcpy(apDst, vDir, 8);
            apDst += alDstStride;
            apSrc += 4;
        }
        return true;
    }
    return false;
}

//////////////////////////////////////////////////////////////////////////
// CONSTRUCTORS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

cVertexBufferOGL_VBO::cVertexBufferOGL_VBO(iLowLevelGraphics* apLowLevelGraphics,
        eVertexBufferDrawType aDrawType, eVertexBufferUsageType aUsageType,
        int alReserveVtxSize, int alReserveIdxSize) :
    iVertexBufferOpenGL(apLowLevelGraphics, eVertexBufferType_Hardware,  aDrawType, aUsageType, alReserveVtxSize, alReserveIdxSize)
{
    mlElementHandle = 0;

    mlInterleavedHandle = 0;
    mlInterleavedStride = 0;

    mbUse16BitIndices = false;
    mlIndexBufferSize = 0;
}

//-----------------------------------------------------------------------

cVertexBufferOGL_VBO::~cVertexBufferOGL_VBO()
{
    if(gpPointerBuffer == this)
    {
        gpPointerBuffer = NULL;
    }

    if(mlInterleavedHandle)
    {
        glDeleteBuffersARB(1, &mlInterleavedHandle);
    }

    if(mlElementHandle)
    {
        if(gBoundElementBuffer == (GLuint)mlElementHandle)
        {
            gBoundElementBuffer = 0;
        }
        glDeleteBuffersARB(1, (GLuint*)&mlElementHandle);
    }
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PUBLIC METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

void cVertexBufferOGL_VBO::UpdateData(tVertexElementFlag aTypes, bool abIndices)
{
    //There is nothing to upload anymore, keep what the graphics card has
    if(mlReleasedVtxNum >= 0)
    {
        return;
    }

    GLenum usageType = GL_STATIC_DRAW_ARB;

    if(mUsageType == eVertexBufferUsageType_Dynamic)
    {
        usageType = GL_DYNAMIC_DRAW_ARB;
    }
    else if(mUsageType == eVertexBufferUsageType_Stream)
    {
        usageType = GL_STREAM_DRAW_ARB;
    }

    if(aTypes != 0 && mlInterleavedStride > 0)
    {
        const int lVertexCount = GetVertexNum();
        size_t lTotalBytes = (size_t)lVertexCount * (size_t)mlInterleavedStride;

        if(lTotalBytes > 0 && mlInterleavedHandle != 0)
        {
            bool bFullRepack = false;
            if(mvInterleavedShadow.size() != lTotalBytes)
            {
                mvInterleavedShadow.resize(lTotalBytes);
                bFullRepack = true;
            }

#if HPL_VBO_MASKED_REPACK
            const tVertexElementFlag lPackMask = bFullRepack ? (tVertexElementFlag)~0 : aTypes;
#else
            const tVertexElementFlag lPackMask = (tVertexElementFlag)~0;
#endif

            bool bNewLayout = false;
            if(PackElements(&mvInterleavedShadow[0], lPackMask) == false)
            {
                //The new data does not fit the compact format, so the whole layout changes
                PackAllElements(mvInterleavedShadow);
                lTotalBytes = mvInterleavedShadow.size();
                bNewLayout = true;
            }

            glBindBufferARB(GL_ARRAY_BUFFER_ARB, mlInterleavedHandle);
            glBufferDataARB(GL_ARRAY_BUFFER_ARB, (GLsizeiptr)lTotalBytes, &mvInterleavedShadow[0], usageType);
            glBindBufferARB(GL_ARRAY_BUFFER_ARB, 0);

            if(bNewLayout && gpPointerBuffer == this)
            {
                SetVertexStates();
            }
        }
    }

    //Create the VBO index array
    if(abIndices && mlElementHandle != 0)
    {
        BindElementBuffer(mlElementHandle);

        const int lIndexCount = GetIndexNum();
        if(lIndexCount <= 0 || mvIndexArray.empty())
        {
            mlIndexBufferSize = 0;
            glBufferDataARB(GL_ELEMENT_ARRAY_BUFFER_ARB, 0, NULL, usageType);
        }
        else if(mbUse16BitIndices)
        {
            //16bit conversion
            std::vector<unsigned short> shortIndices(lIndexCount);

            for(int i = 0; i < lIndexCount; ++i)
            {
#ifdef _DEBUG
                if(mvIndexArray[i] > 65535)
                {
                    Error("Index %u exceeds range in 16-bit marked buffer!\n", mvIndexArray[i]);
                }
#endif
                shortIndices[i] = (unsigned short)mvIndexArray[i];
            }

            mlIndexBufferSize = lIndexCount * (int)sizeof(unsigned short);

            glBufferDataARB(GL_ELEMENT_ARRAY_BUFFER_ARB,
                            mlIndexBufferSize, &shortIndices[0], usageType);
        }
        else
        {
            //Use 32bit
            mlIndexBufferSize = lIndexCount * (int)sizeof(unsigned int);

            glBufferDataARB(GL_ELEMENT_ARRAY_BUFFER_ARB,
                            mlIndexBufferSize, &mvIndexArray[0], usageType);
        }

        BindElementBuffer(0);
    }
}

//-----------------------------------------------------------------------

size_t cVertexBufferOGL_VBO::ReleaseSystemData()
{
    const int lVtxNum = GetVertexNum();
    const int lIdxNum = GetIndexNum();
    if(mUsageType != eVertexBufferUsageType_Static || mlReleasedVtxNum >= 0 || mbHasShadowDouble ||
       mlInterleavedHandle == 0 || mlElementHandle == 0 || lVtxNum <= 0 || lIdxNum <= 0)
    {
        return 0;
    }

    size_t lBytes = mvIndexArray.size() * sizeof(unsigned int) + mvInterleavedShadow.size();
    for(size_t i = 0; i < mvElementArrays.size(); ++i)
    {
        cVtxBufferGLElementArray *pElement = mvElementArrays[i];
        lBytes += pElement->Size() * GetVertexFormatByteSize(pElement->mFormat);
        pElement->Free();
    }
    tUIntVec().swap(mvIndexArray);
    std::vector<char>().swap(mvInterleavedShadow);

    mlReleasedVtxNum = lVtxNum;
    mlReleasedIdxNum = lIdxNum;

    return lBytes;
}

//-----------------------------------------------------------------------

bool cVertexBufferOGL_VBO::RestoreSystemPositions()
{
    if(mlReleasedVtxNum < 0 || mvIndexArray.empty() == false)
    {
        return true;
    }

    const int lElement = mvElementArrayIndex[eVertexBufferElement_Position];
    if(lElement < 0 || mvElementArrays[lElement]->mFormat != eVertexBufferElementFormat_Float)
    {
        return false;
    }

    //////////////////////////////////
    //Positions
    cVtxBufferGLElementArray *pElement = mvElementArrays[lElement];
    const bool bNoW = mvElementPack[lElement] == eVertexPack_Float4To3;
    const size_t lSrcBytes = GetVertexPackBytes(mvElementPack[lElement], pElement->mlElementNum * sizeof(float));

    std::vector<char> vData((size_t)mlReleasedVtxNum * mlInterleavedStride);
    glBindBufferARB(GL_ARRAY_BUFFER_ARB, mlInterleavedHandle);
    glGetBufferSubDataARB(GL_ARRAY_BUFFER_ARB, 0, (GLsizeiptr)vData.size(), &vData[0]);
    glBindBufferARB(GL_ARRAY_BUFFER_ARB, 0);

    pElement->Resize((size_t)mlReleasedVtxNum * pElement->mlElementNum);
    const char *pSrc = &vData[0] + mvElementOffsets[lElement];
    float *pDst = (float*)pElement->GetArrayPtr();
    for(int i = 0; i < mlReleasedVtxNum; ++i)
    {
        memcpy(pDst, pSrc, lSrcBytes);
        if(bNoW)
        {
            pDst[3] = 1.0f;
        }
        pSrc += mlInterleavedStride;
        pDst += pElement->mlElementNum;
    }

    //////////////////////////////////
    //Indices
    mvIndexArray.resize(mlReleasedIdxNum);
    BindElementBuffer(mlElementHandle);
    if(mbUse16BitIndices)
    {
        std::vector<unsigned short> vShortIndices(mlReleasedIdxNum);
        glGetBufferSubDataARB(GL_ELEMENT_ARRAY_BUFFER_ARB, 0, (GLsizeiptr)(vShortIndices.size() * sizeof(unsigned short)), &vShortIndices[0]);
        for(size_t i = 0; i < vShortIndices.size(); ++i)
        {
            mvIndexArray[i] = vShortIndices[i];
        }
    }
    else
    {
        glGetBufferSubDataARB(GL_ELEMENT_ARRAY_BUFFER_ARB, 0, (GLsizeiptr)(mvIndexArray.size() * sizeof(unsigned int)), &mvIndexArray[0]);
    }
    BindElementBuffer(0);

    return true;
}

//-----------------------------------------------------------------------

void cVertexBufferOGL_VBO::Draw(eVertexBufferDrawType aDrawType)
{
    eVertexBufferDrawType drawType = aDrawType == eVertexBufferDrawType_LastEnum ? mDrawType : aDrawType;

    ///////////////////////////////
    //Get the draw type
    GLenum mode = GetDrawModeFromDrawType(drawType);

    //////////////////////////////////
    //Bind and draw the buffer

    int lSize = mlElementNum;
    if(mlElementNum < 0)
    {
        lSize = GetIndexNum();
    }

    if(lSize <= 0 || mlElementHandle == 0)
    {
        return; // nothing to draw (empty/broken mesh)
    }

    BindElementBuffer(mlElementHandle);

    if(DebugVerifyState())
    {
        VerifyState();
    }

    GLenum indexType = mbUse16BitIndices ? GL_UNSIGNED_SHORT : GL_UNSIGNED_INT;

    glDrawElements(mode, lSize, indexType, (char*)NULL);
}

//-----------------------------------------------------------------------

void cVertexBufferOGL_VBO::DrawIndices(unsigned int *apIndices, int alCount, eVertexBufferDrawType aDrawType)
{
    eVertexBufferDrawType drawType = aDrawType == eVertexBufferDrawType_LastEnum ? mDrawType : aDrawType;

    ///////////////////////////////
    //Get the draw type
    GLenum mode = GetDrawModeFromDrawType(drawType);

    //////////////////////////////////
    //Client side indices can not be used while an index buffer is bound
    ReleaseElementBuffer();
    glDrawElements(mode, alCount, GL_UNSIGNED_INT, apIndices);
}


//-----------------------------------------------------------------------

enum { kClientArrayKeyNum = 9 }; //Position, Normal, Color0, Color1, Texture 0-4

static const eVertexBufferElement gvClientArrayElements[kClientArrayKeyNum] = {
    eVertexBufferElement_Position, eVertexBufferElement_Normal,
    eVertexBufferElement_Color0, eVertexBufferElement_Color1,
    eVertexBufferElement_Texture0, eVertexBufferElement_Texture1, eVertexBufferElement_Texture2,
    eVertexBufferElement_Texture3, eVertexBufferElement_Texture4 };

static unsigned int gClientArrayMask = 0;
static bool gClientArrayMaskKnown = false;

static int GetClientArrayKey(eVertexBufferElement aType)
{
    switch(aType)
    {
    case eVertexBufferElement_Position:          return 0;
    case eVertexBufferElement_Normal:            return 1;
    case eVertexBufferElement_Color0:            return 2;
    case eVertexBufferElement_Color1:            return 3;
    case eVertexBufferElement_Texture0:          return 4;
    case eVertexBufferElement_Texture1:
    case eVertexBufferElement_Texture1Tangent:   return 5;
    case eVertexBufferElement_Texture2:          return 6;
    case eVertexBufferElement_Texture3:          return 7;
    case eVertexBufferElement_Texture4:          return 8;
    }
    return -1;
}

static void SetClientArrayEnabled(int alKey, bool abEnabled)
{
    if(alKey >= 4)
    {
        glClientActiveTextureARB(GL_TEXTURE0_ARB + (alKey - 4));
    }

    GLenum glArray = GetGLArrayFromVertexElement(gvClientArrayElements[alKey]);
    if(abEnabled)
    {
        glEnableClientState(glArray);
    }
    else
    {
        glDisableClientState(glArray);
    }
}

//Debug: the renderer skips binding a buffer that it thinks is already bound, and this file
//caches the bound index buffer and enabled arrays. If anything changed the real GL state behind
//their back, a draw would use another mesh's data and the object would vanish or be garbled.
void cVertexBufferOGL_VBO::VerifyState()
{
    GLint lElementBinding = 0;
    glGetIntegerv(GL_ELEMENT_ARRAY_BUFFER_BINDING_ARB, &lElementBinding);

    GLint lVertexBinding = 0;
    glGetIntegerv(GL_VERTEX_ARRAY_BUFFER_BINDING_ARB, &lVertexBinding);

    bool bVertexArrayOn = glIsEnabled(GL_VERTEX_ARRAY) == GL_TRUE;

    bool bElementOk = (GLuint)lElementBinding == (GLuint)mlElementHandle;
    bool bVertexOk = (GLuint)lVertexBinding == mlInterleavedHandle && bVertexArrayOn;
    if(bElementOk && bVertexOk)
    {
        return;
    }

    static int lMismatchCount = 0;
    ++lMismatchCount;
    bool bReport = lMismatchCount <= 30 || (lMismatchCount % 1000) == 0;
    if(bReport && lMismatchCount > 30)
    {
        Error("Vertex state: %d mismatches so far\n", lMismatchCount);
    }

    if(bReport && bElementOk == false)
    {
        Error("Vertex state: index buffer %d bound instead of %d (cached %d)\n",
              (int)lElementBinding, (int)mlElementHandle, (int)gBoundElementBuffer);
    }
    if(bReport && bVertexOk == false)
    {
        Error("Vertex state: positions read from buffer %d (array %s) instead of %d\n",
              (int)lVertexBinding, bVertexArrayOn ? "on" : "off", (int)mlInterleavedHandle);
    }

    //Repair, so the result shows whether this is what makes objects vanish
    gClientArrayMaskKnown = false;
    SetVertexStates();
    gBoundElementBuffer = (GLuint)lElementBinding;
    BindElementBuffer(mlElementHandle);
}

//-----------------------------------------------------------------------

void cVertexBufferOGL_VBO::InvalidateClientStateCache()
{
    gpPointerBuffer = NULL;
    gClientArrayMaskKnown = false;
    ReleaseElementBuffer();
}

//-----------------------------------------------------------------------

void cVertexBufferOGL_VBO::Bind()
{
    SetVertexStates();
}

//-----------------------------------------------------------------------

void cVertexBufferOGL_VBO::UnBind()
{
    gpPointerBuffer = NULL;
    glBindBufferARB(GL_ARRAY_BUFFER_ARB, 0);
    ReleaseElementBuffer();

    const unsigned int lAllMask = (1u << kClientArrayKeyNum) - 1;
    const unsigned int lToDisable = gClientArrayMaskKnown ? gClientArrayMask : lAllMask;

    for(int k = 0; k < kClientArrayKeyNum; ++k)
    {
        if(lToDisable & (1u << k))
        {
            SetClientArrayEnabled(k, false);
        }
    }
    glClientActiveTextureARB(GL_TEXTURE0_ARB);

    gClientArrayMask = 0;
    gClientArrayMaskKnown = true;
}

//-----------------------------------------------------------------------

/////////////////////////////////////////////////////////////////////////
// PRIVATE METHODS
/////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

int cVertexBufferOGL_VBO::ChooseElementPack(size_t alElement)
{
    cVtxBufferGLElementArray *pElement = mvElementArrays[alElement];
    const int lLevel = iLowLevelGraphics::GetCompactVertices();

    //Stream buffers (particles) change every frame, converting them costs more than it saves
    if(lLevel <= 0 || mUsageType == eVertexBufferUsageType_Stream || mvElementPackFailed[alElement] ||
            pElement->mFormat != eVertexBufferElementFormat_Float)
    {
        return eVertexPack_None;
    }

    switch(pElement->mType)
    {
    case eVertexBufferElement_Position:
        return pElement->mlElementNum == 4 ? eVertexPack_Float4To3 : eVertexPack_None;

    case eVertexBufferElement_Texture0:
        if(pElement->mlElementNum != 3)
        {
            return eVertexPack_None;
        }
        //The skybox shader uses all three as a direction, and the skybox is made of quads
        return mDrawType == eVertexBufferDrawType_Tri ? eVertexPack_MeshUvTo2 : eVertexPack_Float3To2;

    case eVertexBufferElement_Color0:
        return pElement->mlElementNum == 4 ? eVertexPack_ColorToByte : eVertexPack_None;

    //Not in dynamic buffers, skinning on the CPU writes new ones every frame
    case eVertexBufferElement_Normal:
        return lLevel >= 2 && mUsageType == eVertexBufferUsageType_Static && pElement->mlElementNum == 3 ?
               eVertexPack_NormalToShort : eVertexPack_None;

    case eVertexBufferElement_Texture1Tangent:
        return lLevel >= 2 && mUsageType == eVertexBufferUsageType_Static && pElement->mlElementNum == 4 ?
               eVertexPack_TangentToShort : eVertexPack_None;

    default:
        return eVertexPack_None;
    }
}

//-----------------------------------------------------------------------

void cVertexBufferOGL_VBO::SetupLayout()
{
    mlInterleavedStride = 0;
    mvElementOffsets.resize(mvElementArrays.size());
    mvElementPack.resize(mvElementArrays.size());
    mvElementPackFailed.resize(mvElementArrays.size(), 0);

    for(size_t i = 0; i < mvElementArrays.size(); ++i)
    {
        cVtxBufferGLElementArray *pElement = mvElementArrays[i];
        mvElementOffsets[i] = mlInterleavedStride;
        mvElementPack[i] = ChooseElementPack(i);

        mlInterleavedStride += GetVertexPackBytes(mvElementPack[i], pElement->mlElementNum * GetVertexFormatByteSize(pElement->mFormat));
    }
}

//-----------------------------------------------------------------------

//Returns false if an element did not fit its compact format. It is then marked, and the layout must be set up again.
bool cVertexBufferOGL_VBO::PackElements(char *apDst, tVertexElementFlag aTypes)
{
    const int lVertexCount = GetVertexNum();

    for(size_t i = 0; i < mvElementArrays.size(); ++i)
    {
        cVtxBufferGLElementArray *pElement = mvElementArrays[i];
        if((pElement->mFlag & aTypes) == 0)
        {
            continue; // not changed
        }

        const char *src = (const char*)pElement->GetArrayPtr();
        if(src == NULL)
        {
            continue; // empty element
        }

        if(mvElementPack[i] == eVertexPack_None)
        {
            const size_t lElementBytes = pElement->mlElementNum * GetVertexFormatByteSize(pElement->mFormat);
            PackElementStrided(apDst + mvElementOffsets[i], mlInterleavedStride, src, lElementBytes, lVertexCount);
        }
        else if(PackElementCompact(apDst + mvElementOffsets[i], mlInterleavedStride, (const float*)src, mvElementPack[i], lVertexCount) == false)
        {
            mvElementPackFailed[i] = 1;
            return false;
        }
    }
    return true;
}

//-----------------------------------------------------------------------

void cVertexBufferOGL_VBO::PackAllElements(std::vector<char> &avDst)
{
    //Every failed try leaves one element less to compact, so this always ends
    do
    {
        SetupLayout();
        avDst.assign((size_t)GetVertexNum() * mlInterleavedStride, 0);
    }
    while(PackElements(&avDst[0], (tVertexElementFlag)~0) == false);
}

//-----------------------------------------------------------------------

void cVertexBufferOGL_VBO::CompileSpecific()
{
    if(mlReleasedVtxNum >= 0)
    {
        return;
    }

    GLenum usageType = GL_STATIC_DRAW_ARB;

    if(mUsageType == eVertexBufferUsageType_Dynamic)
    {
        usageType = GL_DYNAMIC_DRAW_ARB;
    }
    else if(mUsageType == eVertexBufferUsageType_Stream)
    {
        usageType = GL_STREAM_DRAW_ARB;
    }

    //Create the VBO vertex arrays
    SetupLayout();

    if(mlInterleavedHandle == 0)
    {
        glGenBuffersARB(1, &mlInterleavedHandle);
    }

    // Pack into temp buffer (skip when there is no vertex data)
    if(GetVertexNum() > 0 && mlInterleavedStride > 0)
    {
        std::vector<char> localTemp;
        const bool bKeepShadow = (mUsageType != eVertexBufferUsageType_Static);
        std::vector<char> &temp = bKeepShadow ? mvInterleavedShadow : localTemp;
        PackAllElements(temp);
        if(bKeepShadow == false)
        {
            mvInterleavedShadow.clear();
        }

        glBindBufferARB(GL_ARRAY_BUFFER_ARB, mlInterleavedHandle);
        glBufferDataARB(GL_ARRAY_BUFFER_ARB, (GLsizeiptr)temp.size(), &temp[0], usageType);
        glBindBufferARB(GL_ARRAY_BUFFER_ARB, 0);
    }
    else
    {
        // No usable vertex data, allocate empty VBOs so later binds stay valid
        glBindBufferARB(GL_ARRAY_BUFFER_ARB, mlInterleavedHandle);
        glBufferDataARB(GL_ARRAY_BUFFER_ARB, 0, NULL, usageType);
        glBindBufferARB(GL_ARRAY_BUFFER_ARB, 0);
    }

    //Create the VBO index array
    const int lIndexCount = GetIndexNum();
    mbUse16BitIndices = (GetVertexNum() <= 65535);

    if(mlElementHandle == 0)
    {
        glGenBuffersARB(1, (GLuint*)&mlElementHandle);
    }

    BindElementBuffer(mlElementHandle);

    if(lIndexCount <= 0 || mvIndexArray.empty())
    {
        mlIndexBufferSize = 0;
        glBufferDataARB(GL_ELEMENT_ARRAY_BUFFER_ARB, 0, NULL, usageType);
    }
    else if(mbUse16BitIndices)
    {
        //16bit conversion
        std::vector<unsigned short> shortIndices(lIndexCount);

        for(int i = 0; i < lIndexCount; ++i)
        {
#ifdef _DEBUG
            if(mvIndexArray[i] > 65535)
            {
                Error("Index %u exceeds range in 16-bit marked buffer!\n", mvIndexArray[i]);
            }
#endif
            shortIndices[i] = (unsigned short)mvIndexArray[i];
        }

        mlIndexBufferSize = lIndexCount * (int)sizeof(unsigned short);

        glBufferDataARB(GL_ELEMENT_ARRAY_BUFFER_ARB, mlIndexBufferSize,
                        &shortIndices[0], usageType);
    }
    else
    {
        //Use 32bit
        mlIndexBufferSize = lIndexCount * (int)sizeof(unsigned int);

        glBufferDataARB(GL_ELEMENT_ARRAY_BUFFER_ARB, mlIndexBufferSize,
                        &mvIndexArray[0], usageType);
    }

    BindElementBuffer(0);
}

//-----------------------------------------------------------------------

iVertexBufferOpenGL *cVertexBufferOGL_VBO::CreateDataCopy(tVertexElementFlag aFlags, eVertexBufferDrawType aDrawType,
        eVertexBufferUsageType aUsageType,
        int alReserveVtxSize, int alReserveIdxSize)
{
    return hplNew(cVertexBufferOGL_VBO, (mpLowLevelGraphics, aDrawType, aUsageType, alReserveVtxSize, alReserveIdxSize));
}

//-----------------------------------------------------------------------

void cVertexBufferOGL_VBO::SetVertexStates()
{
    ////////////////////////////////////////
    // Work out which arrays this buffer needs and disable the stale ones
    unsigned int lNeeded = 0;
    for(size_t i = 0; i < mvElementArrays.size(); ++i)
    {
        int lKey = GetClientArrayKey(mvElementArrays[i]->mType);
        if(lKey >= 0)
        {
            lNeeded |= (1u << lKey);
        }
    }

    const unsigned int lAllMask = (1u << kClientArrayKeyNum) - 1;
    const unsigned int lEnabled = gClientArrayMaskKnown ? gClientArrayMask : 0;
    const unsigned int lToDisable = gClientArrayMaskKnown ? (gClientArrayMask & ~lNeeded) : (lAllMask & ~lNeeded);

    bool bTouchedTextureUnit = false;
    for(int k = 0; k < kClientArrayKeyNum; ++k)
    {
        if(lToDisable & (1u << k))
        {
            SetClientArrayEnabled(k, false);
            if(k >= 4)
            {
                bTouchedTextureUnit = true;
            }
        }
    }

    ////////////////////////////////////////
    // Bind the interleaved buffer designated for drawing
    glBindBufferARB(GL_ARRAY_BUFFER_ARB, mlInterleavedHandle);

    ////////////////////////////////////////
    // Set all vertices except position
    for(size_t i = 0; i < mvElementArrays.size(); ++i)
    {
        cVtxBufferGLElementArray *pElement = mvElementArrays[i];
        if(pElement->mType == eVertexBufferElement_Position)
        {
            continue;    //Make sure position is called last...
        }

        GLenum GLType = GetGLTypeFromVertexFormat(pElement->mFormat);
        int lSize = pElement->mlElementNum;
        switch(mvElementPack[i])
        {
        case eVertexPack_Float3To2:
        case eVertexPack_MeshUvTo2:
            lSize = 2;
            break;
        case eVertexPack_ColorToByte:
            GLType = GL_UNSIGNED_BYTE;
            break;
        case eVertexPack_NormalToShort:
        case eVertexPack_TangentToShort:
            GLType = GL_SHORT;
            break;
        }

        int lKey = GetClientArrayKey(pElement->mType);
        if(lKey < 0)
        {
            continue;
        }

        if(lKey >= 4)
        {
            glClientActiveTextureARB(GL_TEXTURE0_ARB + (lKey - 4));
            bTouchedTextureUnit = true;
        }
        if((lEnabled & (1u << lKey)) == 0)
        {
            glEnableClientState( GetGLArrayFromVertexElement(pElement->mType) );
        }

        const char *offset = (const char*)NULL + mvElementOffsets[i];

        switch(pElement->mType)
        {
        case eVertexBufferElement_Normal:
            glNormalPointer(GLType, (GLsizei)mlInterleavedStride, offset);
            break;

        case eVertexBufferElement_Color0:
            glColorPointer(lSize, GLType, (GLsizei)mlInterleavedStride, offset);
            break;

        case eVertexBufferElement_Color1:
            glSecondaryColorPointerEXT(lSize, GLType, (GLsizei)mlInterleavedStride, offset);
            break;

        case eVertexBufferElement_Texture1Tangent:
        case eVertexBufferElement_Texture0:
        case eVertexBufferElement_Texture1:
        case eVertexBufferElement_Texture2:
        case eVertexBufferElement_Texture3:
        case eVertexBufferElement_Texture4:
            glTexCoordPointer(lSize, GLType, (GLsizei)mlInterleavedStride, offset);
            break;
        }
    }
    if(bTouchedTextureUnit)
    {
        glClientActiveTextureARB(GL_TEXTURE0_ARB);
    }

    ////////////////////////////////////////
    // Set position vertex, so it is set last.
    for(size_t i = 0; i < mvElementArrays.size(); ++i)
    {
        cVtxBufferGLElementArray *pElement = mvElementArrays[i];
        if(pElement->mType != eVertexBufferElement_Position)
        {
            continue;    //Only set position
        }

        GLenum GLType = GetGLTypeFromVertexFormat(pElement->mFormat);
        int lSize = mvElementPack[i] == eVertexPack_Float4To3 ? 3 : pElement->mlElementNum;

        if((lEnabled & 1u) == 0)
        {
            glEnableClientState( GetGLArrayFromVertexElement(pElement->mType) );
        }

        const char *offset = (const char*)NULL + mvElementOffsets[i];
        glVertexPointer(lSize, GLType, (GLsizei)mlInterleavedStride, offset);
    }

    glBindBufferARB(GL_ARRAY_BUFFER_ARB, 0);

    gClientArrayMask = lNeeded;
    gClientArrayMaskKnown = true;
    gpPointerBuffer = this;
}

//-----------------------------------------------------------------------

}
