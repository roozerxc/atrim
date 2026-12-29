#include "impl/SDL/SDLTexture.h"

#include "system/LowLevelSystem.h"
#include "system/LoadTimer.h"
#include "math/Math.h"
#include "graphics/Bitmap.h"

#include "impl/SDL/LowLevelGraphicsSDL.h"

#include <cmath>
#include <cstring>

namespace hpl
{

//////////////////////////////////////////////////////////////////////////
// CONSTRUCTORS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

cSDLTexture::cSDLTexture(const tString& asName, eTextureType aType, eTextureUsage aUsage, iLowLevelGraphics* apLowLevelGraphics)
    : iTexture(asName, _W(""), aType, aUsage, apLowLevelGraphics)
{
    mbContainsData = false;

    mpGfxSDL = static_cast<cLowLevelGraphicsSDL *>(mpLowLevelGraphics);

    mlTextureIndex = 0;
    mfTimeCount = 0;

    mfTimeDir = 1;
}

cSDLTexture::~cSDLTexture()
{
    for(size_t i = 0; i < mvTextureHandles.size(); ++i)
    {
        mpGfxSDL->ClearTextureHandle(mvTextureHandles[i]);
    }

    for(size_t i = 0; i < mvTextureHandles.size(); ++i)
    {
        glDeleteTextures(1, (GLuint *)&mvTextureHandles[i]);
    }
}


//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PUBLIC METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

bool cSDLTexture::CreateFromBitmap(cBitmap* apBmp)
{
    cLoadTimerScope loadTimer(eLoadTimer_TextureUpload);

    if(apBmp == NULL)
    {
        Error("CreateFromBitmap called with NULL bitmap for '%s'\n", msName.c_str());
        return false;
    }
    GenerateHandles(1);
    return CreateFromBitmapToIndex(apBmp, 0);
}

//-----------------------------------------------------------------------

bool cSDLTexture::CreateAnimFromBitmapVec(std::vector<cBitmap*> *avBitmaps)
{
    cLoadTimerScope loadTimer(eLoadTimer_TextureUpload);

    GenerateHandles((int)avBitmaps->size());

    //////////////////////////////////
    //Create textures
    for(size_t i = 0; i < mvTextureHandles.size(); ++i)
    {
        if(CreateFromBitmapToIndex( (*avBitmaps)[i], (int)i) == false)
        {
            return false;
        }
    }

    return true;
}

//-----------------------------------------------------------------------

bool cSDLTexture::CreateCubeFromBitmapVec(std::vector<cBitmap*> *avBitmaps)
{
    cLoadTimerScope loadTimer(eLoadTimer_TextureUpload);

    /////////////////////////////
    //Check so everything is correct
    if(mUsage == eTextureUsage_RenderTarget || mType != eTextureType_CubeMap)
    {
        return false;
    }

    if(avBitmaps->size() < 6)
    {
        Error("Only %d bitmaps supplied for creation of cube map, 6 needed.\n", avBitmaps->size());
        return false;
    }

    GenerateHandles(1);

    /////////////////////////////
    //Create the faces on the cube
    for(int i = 0; i < 6; i++)
    {
        cBitmap *pBmp = (*avBitmaps)[i];

        bool bRet = CreateTexture(    mvTextureHandles[0],
                                      pBmp->GetData(0, 0), pBmp->GetNumOfMipMaps(),
                                      pBmp->GetSize(), pBmp->GetPixelFormat(), i,
                                      mbUseMipMaps, true);
        if(bRet == false)
        {
            return false;
        }
    }

    SetupProperties(mvTextureHandles[0]);

    return true;
}


//-----------------------------------------------------------------------

bool cSDLTexture::CreateFromRawData(const cVector3l &avSize, ePixelFormat aPixelFormat, unsigned char *apData)
{
    GenerateHandles(1);

    mvSize = avSize;
    mPixelFormat = aPixelFormat;

    //Make sure size is now below 0
    if(mvSize.x < 1)
    {
        mvSize.x = 1;
    }
    if(mvSize.y < 1)
    {
        mvSize.y = 1;
    }
    if(mvSize.z < 1)
    {
        mvSize.z = 1;
    }

    //////////////////////////////
    //Get gl properties
    GLenum GLTarget = TextureTypeToGLTarget(mType);

    //////////////////////////////////
    //Create the texture data
    glEnable(GLTarget);
    glBindTexture(GLTarget, mvTextureHandles[0]);
    mpGfxSDL->InvalidateActiveTextureUnit();

    int lDataSize = mvSize.x * mvSize.y * mvSize.z * GetBytesPerPixel(aPixelFormat);
    bool bRet = CopyTextureDataToGL(mvTextureHandles[0], 0, apData, lDataSize, mvSize, aPixelFormat, 0);
    if(bRet == false)
    {
        glDisable(GLTarget);
        return false;
    }

    mbContainsData = true;

    if(mbUseMipMaps)
    {
        GenerateMipMaps(GLTarget, aPixelFormat, mvSize, apData, lDataSize, 0);
    }


    SetupProperties(mvTextureHandles[0]);

    glDisable(GLTarget);

    return true;
}

//-----------------------------------------------------------------------

void cSDLTexture::SetRawData(    int alLevel, const cVector3l& avOffset, const cVector3l& avSize,
                                 ePixelFormat aPixelFormat, void *apData)
{
    if(mbContainsData == false)
    {
        return;
    }
    if(apData == NULL)
    {
        return;
    }

    GLenum GLTarget = TextureTypeToGLTarget(mType);
    GLenum GLFormat = PixelFormatToGLFormat(aPixelFormat);

    glEnable(GLTarget);
    glBindTexture(GLTarget, mvTextureHandles[0]);
    mpGfxSDL->InvalidateActiveTextureUnit();

    if(mType == eTextureType_1D)
    {
        glTexSubImage1D(GLTarget, alLevel, avOffset.x, avSize.x,
                        GLFormat, GL_UNSIGNED_BYTE, apData);
    }
    else if(mType == eTextureType_2D || mType == eTextureType_Rect)
    {
        glTexSubImage2D(GLTarget, alLevel, avOffset.x, avOffset.y, avSize.x, avSize.y,
                        GLFormat, GL_UNSIGNED_BYTE, apData);
    }
    else if(mType == eTextureType_3D)
    {
        glTexSubImage3D(GLTarget, alLevel, avOffset.x, avOffset.y, avOffset.z,
                        avSize.x, avSize.y, avSize.z,
                        GLFormat, GL_UNSIGNED_BYTE, apData);
    }

    glDisable(GLTarget);
}

//-----------------------------------------------------------------------

void cSDLTexture::Update(double adFixedDelta)
{
    if(mvTextureHandles.size() > 1)
    {
        float fMax = (float)(mvTextureHandles.size());
        mfTimeCount += (float)adFixedDelta * (1.0f / (float)dFrameTime) * mfTimeDir;

        if(mfTimeDir > 0)
        {
            if(mfTimeCount >= fMax)
            {
                if(mAnimMode == eTextureAnimMode_Loop)
                {
                    mfTimeCount = 0;
                }
                else
                {
                    mfTimeCount = fMax - 1.0f;
                    mfTimeDir = -1.0f;
                }
            }
        }
        else
        {
            if(mfTimeCount < 0)
            {
                mfTimeCount = 1;
                mfTimeDir = 1.0f;
            }
        }
    }
}

//-----------------------------------------------------------------------

bool cSDLTexture::HasAnimation()
{
    return mvTextureHandles.size() > 1;
}

void cSDLTexture::NextFrame()
{
    mfTimeCount += mfTimeDir;

    if(mfTimeDir > 0)
    {
        float fMax = (float)(mvTextureHandles.size());
        if(mfTimeCount >= fMax)
        {
            if(mAnimMode == eTextureAnimMode_Loop)
            {
                mfTimeCount = 0;
            }
            else
            {
                mfTimeCount = fMax - 1.0f;
                mfTimeDir = -1.0f;
            }
        }
    }
    else
    {
        if(mfTimeCount < 0)
        {
            mfTimeCount = 1;
            mfTimeDir = 1.0f;
        }
    }
}

void cSDLTexture::PrevFrame()
{
    mfTimeCount -= mfTimeDir;

    if(mfTimeDir < 0)
    {
        float fMax = (float)(mvTextureHandles.size());
        if(mfTimeCount >= fMax)
        {
            if(mAnimMode == eTextureAnimMode_Loop)
            {
                mfTimeCount = 0;
            }
            else
            {
                mfTimeCount = fMax - 1.0f;
                mfTimeDir = -1.0f;
            }
        }
    }
    else
    {
        if(mfTimeCount < 0)
        {
            mfTimeCount = 1;
            mfTimeDir = 1.0f;
        }
    }
}

float cSDLTexture::GetT()
{
    return cMath::Modulus(mfTimeCount, 1.0f);
}

float cSDLTexture::GetTimeCount()
{
    return mfTimeCount;
}
void cSDLTexture::SetTimeCount(float afX)
{
    mfTimeCount = afX;
}
int cSDLTexture::GetCurrentLowlevelHandle()
{
    return GetTextureHandle();
}

//-----------------------------------------------------------------------

void cSDLTexture::SetFilter(eTextureFilter aFilter)
{
    if(mFilter == aFilter)
    {
        return;
    }

    mFilter = aFilter;
    if(mbContainsData)
    {
        GLenum GLTarget = GetGLTextureTargetEnum(mType);

        glEnable(GLTarget);
        for(size_t i = 0; i < mvTextureHandles.size(); ++i)
        {
            glBindTexture(GLTarget, mvTextureHandles[i]);
            mpGfxSDL->InvalidateActiveTextureUnit();

            if(mbUseMipMaps && mType != eTextureType_Rect)
            {
                if(mFilter == eTextureFilter_Nearest)
                {
                    glTexParameteri(GLTarget, GL_TEXTURE_MIN_FILTER, GL_NEAREST_MIPMAP_NEAREST);
                    glTexParameteri(GLTarget, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
                }
                if(mFilter == eTextureFilter_Bilinear)
                {
                    glTexParameteri(GLTarget, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_NEAREST);
                    glTexParameteri(GLTarget, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                }
                if(mFilter == eTextureFilter_Trilinear)
                {
                    glTexParameteri(GLTarget, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
                    glTexParameteri(GLTarget, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                }
            }
            else
            {
                if(mFilter == eTextureFilter_Nearest)
                {
                    glTexParameteri(GLTarget, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
                    glTexParameteri(GLTarget, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
                }
                if(mFilter == eTextureFilter_Bilinear || mFilter == eTextureFilter_Trilinear)
                {
                    glTexParameteri(GLTarget, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
                    glTexParameteri(GLTarget, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                }
            }
        }

        glDisable(GLTarget);
    }
}

//-----------------------------------------------------------------------

void cSDLTexture::SetAnisotropyDegree(float afX)
{
    if(mbContainsData == false)
    {
        return;
    }
    if(!mpLowLevelGraphics->GetCaps(eGraphicCaps_AnisotropicFiltering))
    {
        return;
    }
    if(afX < 1.0f)
    {
        return;
    }
    if(afX > (float) mpLowLevelGraphics->GetCaps(eGraphicCaps_MaxAnisotropicFiltering))
    {
        return;
    }

    if(mfAnisotropyDegree == afX)
    {
        return;
    }

    mfAnisotropyDegree = afX;

    GLenum GLTarget = GetGLTextureTargetEnum(mType);

    glEnable(GLTarget);
    for(size_t i = 0; i < mvTextureHandles.size(); ++i)
    {
        glBindTexture(GLTarget, mvTextureHandles[i]);
        mpGfxSDL->InvalidateActiveTextureUnit();

        glTexParameterf(GLTarget, GL_TEXTURE_MAX_ANISOTROPY_EXT, mfAnisotropyDegree);
    }

    glDisable(GLTarget);
}

//-----------------------------------------------------------------------

void cSDLTexture::SetWrapS(eTextureWrap aMode)
{
    if(mType == eTextureType_Rect)
    {
        return;    //Rect only has one mode! (clamp to edge)
    }

    mWrapS = aMode;

    if(mbContainsData == false)
    {
        return;
    }

    GLenum GLTarget = GetGLTextureTargetEnum(mType);

    glEnable(GLTarget);
    for(size_t i = 0; i < mvTextureHandles.size(); ++i)
    {
        glBindTexture(GLTarget, mvTextureHandles[i]);
        mpGfxSDL->InvalidateActiveTextureUnit();

        glTexParameteri(GLTarget, GL_TEXTURE_WRAP_S, GetGLWrapEnum(aMode));
    }

    glDisable(GLTarget);
}

//-----------------------------------------------------------------------

void cSDLTexture::SetWrapT(eTextureWrap aMode)
{
    if(mType == eTextureType_Rect)
    {
        return;    //Rect only has one mode! (clamp to edge)
    }

    mWrapT = aMode;

    if(mbContainsData == false)
    {
        return;
    }

    GLenum GLTarget = GetGLTextureTargetEnum(mType);

    glEnable(GLTarget);
    for(size_t i = 0; i < mvTextureHandles.size(); ++i)
    {
        glBindTexture(GLTarget, mvTextureHandles[i]);
        mpGfxSDL->InvalidateActiveTextureUnit();

        glTexParameteri(GLTarget, GL_TEXTURE_WRAP_T, GetGLWrapEnum(aMode));
    }

    glDisable(GLTarget);
}

//-----------------------------------------------------------------------

void cSDLTexture::SetWrapR(eTextureWrap aMode)
{
    if(mType == eTextureType_Rect)
    {
        return;    //Rect only has one mode! (clamp to edge)
    }

    mWrapR = aMode;

    if(mbContainsData == false)
    {
        return;
    }

    GLenum GLTarget = GetGLTextureTargetEnum(mType);

    glEnable(GLTarget);
    for(size_t i = 0; i < mvTextureHandles.size(); ++i)
    {
        glBindTexture(GLTarget, mvTextureHandles[i]);
        mpGfxSDL->InvalidateActiveTextureUnit();

        glTexParameteri(GLTarget, GL_TEXTURE_WRAP_R, GetGLWrapEnum(aMode));
    }

    glDisable(GLTarget);
}

//-----------------------------------------------------------------------

void cSDLTexture::SetWrapSTR(eTextureWrap aMode)
{
    if(mType == eTextureType_Rect)
    {
        return;    //Rect only has one mode! (clamp to edge)
    }

    mWrapS = aMode;
    mWrapT = aMode;
    mWrapR = aMode;

    if(mbContainsData == false)
    {
        return;
    }

    GLenum GLTarget = GetGLTextureTargetEnum(mType);

    glEnable(GLTarget);
    for(size_t i = 0; i < mvTextureHandles.size(); ++i)
    {
        glBindTexture(GLTarget, mvTextureHandles[i]);
        mpGfxSDL->InvalidateActiveTextureUnit();

        glTexParameteri(GLTarget, GL_TEXTURE_WRAP_S, GetGLWrapEnum(aMode));
        glTexParameteri(GLTarget, GL_TEXTURE_WRAP_T, GetGLWrapEnum(aMode));
        glTexParameteri(GLTarget, GL_TEXTURE_WRAP_R, GetGLWrapEnum(aMode));
    }

    glDisable(GLTarget);
}

//-----------------------------------------------------------------------

void cSDLTexture::SetCompareMode(eTextureCompareMode aMode)
{
    mCompareMode = aMode;

    if(mbContainsData == false)
    {
        return;
    }

    GLenum GLTarget = GetGLTextureTargetEnum(mType);
    GLenum GLCompareMode = GetGLTextureCompareMode(mCompareMode);

    glEnable(GLTarget);
    for(size_t i = 0; i < mvTextureHandles.size(); ++i)
    {
        glBindTexture(GLTarget, mvTextureHandles[i]);
        mpGfxSDL->InvalidateActiveTextureUnit();

        glTexParameteri(GLTarget, GL_TEXTURE_COMPARE_MODE, GLCompareMode);
    }
    glDisable(GLTarget);
}


void cSDLTexture::SetCompareFunc(eTextureCompareFunc aFunc)
{
    mCompareFunc = aFunc;

    if(mbContainsData == false)
    {
        return;
    }

    GLenum GLTarget = GetGLTextureTargetEnum(mType);
    GLenum GLCompareFunc = GetGLTextureCompareFunc(mCompareFunc);

    glEnable(GLTarget);
    for(size_t i = 0; i < mvTextureHandles.size(); ++i)
    {
        glBindTexture(GLTarget, mvTextureHandles[i]);
        mpGfxSDL->InvalidateActiveTextureUnit();

        glTexParameteri(GLTarget, GL_TEXTURE_COMPARE_FUNC, GLCompareFunc);
    }
    glDisable(GLTarget);
}

//-----------------------------------------------------------------------

void cSDLTexture::AutoGenerateMipmaps()
{
    if(mbUseMipMaps == false)
    {
        return;
    }

    if(mbUseMipMaps == true && mpLowLevelGraphics->GetCaps(eGraphicCaps_AutoGenerateMipMaps))
    {
        GLenum GLTarget = GetGLTextureTargetEnum(mType);

        glEnable(GLTarget);
        for(size_t i = 0; i < mvTextureHandles.size(); ++i)
        {
            glBindTexture(GLTarget, mvTextureHandles[i]);
            mpGfxSDL->InvalidateActiveTextureUnit();
            glTexParameteri(GLTarget, GL_GENERATE_MIPMAP_SGIS, GL_TRUE);
        }

        glDisable(GLTarget);
    }
}

//-----------------------------------------------------------------------

unsigned int cSDLTexture::GetTextureHandle()
{
    if(mbContainsData == false)
    {
        return 0;
    }

    size_t lTexHandleNum = mvTextureHandles.size();

    if(lTexHandleNum > 1)
    {
        int lFrame = (int) mfTimeCount;
        return mvTextureHandles[lFrame];
    }
    else if(lTexHandleNum == 0)
    {
        return 0;
    }
    else
    {
        return mvTextureHandles[0];
    }
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PRIVATE METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

void cSDLTexture::GenerateHandles(int alNumOfHandles)
{
    if( (int)mvTextureHandles.size() < alNumOfHandles)
    {
        int lNewHandles = alNumOfHandles - (int)mvTextureHandles.size();
        mvTextureHandles.resize(alNumOfHandles);
        glGenTextures(lNewHandles, (GLuint *)&mvTextureHandles[alNumOfHandles - lNewHandles]);
    }
}

//-----------------------------------------------------------------------

bool cSDLTexture::CreateFromBitmapToIndex(cBitmap* apBmp, int alIdx)
{
    if(apBmp == NULL)
    {
        Error("CreateFromBitmapToIndex called with NULL bitmap for '%s'\n", msName.c_str());
        return false;
    }
    ////////////////////////////
    //Create Cubemap texture
    if(mType == eTextureType_CubeMap)
    {
        //Check so there are at least 6 images.
        if(apBmp->GetNumOfImages() < 6)
        {
            Error("Bitmap has to few images (%d) to create cubmap texture '%s'\n", apBmp->GetNumOfImages(), msName.c_str());
            return false;
        }

        for(int i = 0; i < 6; ++i)
        {
            bool bRet = CreateTexture(    mvTextureHandles[alIdx],
                                          apBmp->GetData(i, 0), apBmp->GetNumOfMipMaps(),
                                          apBmp->GetSize(), apBmp->GetPixelFormat(),
                                          i, mbUseMipMaps,    true);
            if(bRet == false)
            {
                return false;
            }
        }


    }
    ////////////////////////////
    //Create 1d, 2d or 3d texture
    else
    {
        bool bRet = CreateTexture(    mvTextureHandles[alIdx],
                                      apBmp->GetData(0, 0), apBmp->GetNumOfMipMaps(),
                                      apBmp->GetSize(), apBmp->GetPixelFormat(),
                                      0, mbUseMipMaps, true);
        if(bRet == false)
        {
            return false;
        }

    }

    SetupProperties(mvTextureHandles[alIdx]);

    return true;
}

//-----------------------------------------------------------------------

//Averages each block of source pixels into one destination pixel. Works for any size
//(the source rectangle of a destination pixel is never empty since dest <= source).
static void BoxDownscale(const unsigned char *apSrc, int alSrcW, int alSrcH,
                         unsigned char *apDest, int alDestW, int alDestH, int alChannels)
{
    for(int y = 0; y < alDestH; ++y)
    {
        int lY0 = (y * alSrcH) / alDestH;
        int lY1 = ((y + 1) * alSrcH) / alDestH;
        if(lY1 <= lY0)
        {
            lY1 = lY0 + 1;
        }

        for(int x = 0; x < alDestW; ++x)
        {
            int lX0 = (x * alSrcW) / alDestW;
            int lX1 = ((x + 1) * alSrcW) / alDestW;
            if(lX1 <= lX0)
            {
                lX1 = lX0 + 1;
            }

            int lCount = (lY1 - lY0) * (lX1 - lX0);
            unsigned char *pDest = apDest + (y * alDestW + x) * alChannels;

            for(int c = 0; c < alChannels; ++c)
            {
                unsigned int lSum = 0;
                for(int sy = lY0; sy < lY1; ++sy)
                {
                    const unsigned char *pRow = apSrc + (sy * alSrcW) * alChannels + c;
                    for(int sx = lX0; sx < lX1; ++sx)
                    {
                        lSum += pRow[sx * alChannels];
                    }
                }
                pDest[c] = (unsigned char)((lSum + lCount / 2) / lCount);
            }
        }
    }
}

//-----------------------------------------------------------------------

bool cSDLTexture::CreateTexture(    int alTextureHandle,
                                    cBitmapData* apBitmapImage, int alNumOfMipMaps,
                                    const cVector3l avSize, ePixelFormat aPixelFormat,
                                    int alFaceNum, bool abGenerateMipMaps,
                                    bool abCheckForResize)
{
    /////////////////////////////
    //Early out to reject invalid input
    if(apBitmapImage == NULL)
    {
        Error("CreateTexture called with NULL bitmap data for '%s'\n", msName.c_str());
        return false;
    }
    if(avSize.x < 1 ||
            (mType != eTextureType_1D && avSize.y < 1) ||
            (mType == eTextureType_3D && avSize.z < 1))
    {
        Error("CreateTexture called with invalid size %dx%dx%d for '%s'\n",
              avSize.x, avSize.y, avSize.z, msName.c_str());
        return false;
    }

    //Check so size is power of 2
    if((!cMath::IsPow2(avSize.x) || !cMath::IsPow2(avSize.y)) && mType != eTextureType_Rect)
    {
        Warning("Texture '%s' does not have a pow2 size!\n", msName.c_str());
    }

    //////////////////////////////
    //Setup properties
    mvSize = avSize;
    mPixelFormat = aPixelFormat;
    mbIsCompressed = PixelFormatIsCompressed(aPixelFormat);

    //////////////////////////////
    //Get gl properties
    GLenum GLTarget = TextureTypeToGLTarget(mType);
    GLenum GLFormat = PixelFormatToGLFormat(aPixelFormat);

    //The mipmap level in the BitmapImage array that is top level in hierarchy
    int lStartMipMapLevel = 0;

    /////////////////////////////
    //Check if resize is needed,
    // cannot do with compressed textures unless they have custom mipmaps
    unsigned char *pResizeData = NULL;
    int lResizeDataSize = 0;
    int lDownScaleLevel = (int)mlSizeDownScaleLevel;

    //Older cards can not load the largest textures (over 2048 on a Radeon 9550), use a smaller size then
    GLint lMaxSize = 0;
    if(mType == eTextureType_2D)
    {
        glGetIntegerv(GL_MAX_TEXTURE_SIZE, &lMaxSize);
    }
    else if(mType == eTextureType_CubeMap)
    {
        glGetIntegerv(GL_MAX_CUBE_MAP_TEXTURE_SIZE_ARB, &lMaxSize);
    }
    if(lMaxSize > 0)
    {
        while((avSize.x >> lDownScaleLevel) > lMaxSize || (avSize.y >> lDownScaleLevel) > lMaxSize)
        {
            ++lDownScaleLevel;
        }
    }

    if(    lDownScaleLevel > 0 && abCheckForResize &&
            (mbIsCompressed == false || alNumOfMipMaps > 1) &&
            PixelFormatIsDepth(aPixelFormat) == false)
    {
        //////////////////////
        //Resize by using a higher level mipmap as start
        if(alNumOfMipMaps > 1)
        {
            if(alNumOfMipMaps - 1 < lDownScaleLevel)
            {
                lStartMipMapLevel = alNumOfMipMaps - 1;
            }
            else
            {
                lStartMipMapLevel = lDownScaleLevel;
            }

            //Change the size
            mvSize.x >>= lStartMipMapLevel;
            mvSize.y >>= lStartMipMapLevel;
            mvSize.z >>= lStartMipMapLevel;

            if(mvSize.x == 0)
            {
                mvSize.x = 1;
            }
            if(mvSize.y == 0)
            {
                mvSize.y = 1;
            }
            if(mvSize.z == 0)
            {
                mvSize.z = 1;
            }
        }
        //////////////////////
        //Resize by changing data (do only for 2D textures)
        else if((mType == eTextureType_2D || mType == eTextureType_CubeMap) &&
                mvSize.x > mvMinDownScaleSize.x &&    mvSize.y > mvMinDownScaleSize.y )
        {
            //Shrink the size as much as possible until minimum is reached
            cVector3l vNewSize = mvSize;
            for(int i = 0; i < lDownScaleLevel; ++i)
            {
                vNewSize.x >>= 1;
                vNewSize.y >>= 1;

                if(vNewSize.x <= mvMinDownScaleSize.x || vNewSize.y <= mvMinDownScaleSize.y)
                {
                    break;
                }
            }

            if(vNewSize.x < 1)
            {
                vNewSize.x = 1;
            }
            if(vNewSize.y < 1)
            {
                vNewSize.y = 1;
            }
            if(vNewSize.z < 1)
            {
                vNewSize.z = 1;
            }

            //Create new data and resize current data to it.
            int lChannels = GetBytesPerPixel(aPixelFormat);
            lResizeDataSize = vNewSize.x * vNewSize.y * lChannels;
            if(lResizeDataSize <= 0)
            {
                Error("Texture '%s' resize produced invalid data size %d (new size %dx%d)\n",
                      msName.c_str(), lResizeDataSize, vNewSize.x, vNewSize.y);
                return false;
            }

            pResizeData = hplNewArray(unsigned char, lResizeDataSize);
            if(pResizeData == NULL)
            {
                Error("Texture '%s' failed to allocate resize buffer of %d bytes\n",
                      msName.c_str(), lResizeDataSize);
                return false;
            }

            BoxDownscale(apBitmapImage->mpData, mvSize.x, mvSize.y, pResizeData, vNewSize.x, vNewSize.y, lChannels);

            mvSize = vNewSize;
        }
    }

    //////////////////////////////////
    //Bind texture
    glEnable(GLTarget);
    glBindTexture(GLTarget, alTextureHandle);
    mpGfxSDL->InvalidateActiveTextureUnit();

    //Log("Texture: '%s' StartLevel: %d Mipmap num: %d GenerateMipmaps: %d\n", msName.c_str(), lStartMipMapLevel,alNumOfMipMaps, abGenerateMipMaps);

    /////////////////////////////
    //Create texture, including mipmaps if generating.
    bool bRet = true;
    int lMipMapCount = abGenerateMipMaps ? alNumOfMipMaps : lStartMipMapLevel + 1;
    cVector3l vSize = mvSize;
    for(int i = lStartMipMapLevel; i < lMipMapCount; ++i)
    {
        if(vSize.x == 0)
        {
            vSize.x = 1;
        }
        if(vSize.y == 0)
        {
            vSize.y = 1;
        }
        if(vSize.z == 0)
        {
            vSize.z = 1;
        }

        int lImageMipMap = i;
        int lCount = i - lStartMipMapLevel;

        //Log(" %d, %d\n", lCount, lImageMipMap);


        unsigned char *pData = apBitmapImage[lImageMipMap].mpData;
        int lSize = apBitmapImage[lImageMipMap].mlSize;

        //Use resized data if available
        if(lCount == 0 && pResizeData)
        {
            //Log("Using new data! Size: %dx%d data: %d\n",vSize.x, vSize.y,pResizeData);
            pData = pResizeData;
            lSize = lResizeDataSize;
        }

        if(CopyTextureDataToGL(    alTextureHandle, lCount, pData, lSize, vSize, aPixelFormat, alFaceNum) == false)
        {
            bRet = false;
            break;
        }

        vSize.x >>= 1;
        vSize.y >>= 1;
        vSize.z >>= 1;
    }

    //Check for errors
    if(bRet == false)
    {
        glDisable(GLTarget);
        if(pResizeData)
        {
            hplDeleteArray(pResizeData);
        }
        Error("Could not create GL texture %s (size %dx%d, the graphics card allows up to %d)\n",
              msName.c_str(), mvSize.x, mvSize.y, (int)lMaxSize);
        return false;
    }

    //Mark that the texture got some data now.
    mbContainsData = true;

    //////////////////////////////////
    //Generate mipmaps
    if(abGenerateMipMaps && alNumOfMipMaps <= 1)
    {
        if(pResizeData)
        {
            GenerateMipMaps(GLTarget, aPixelFormat, mvSize, pResizeData, lResizeDataSize, alFaceNum);
        }
        else
        {
            GenerateMipMaps(GLTarget, aPixelFormat, mvSize, apBitmapImage->mpData, apBitmapImage->mlSize, alFaceNum);
        }
    }

    //Destroy resized data if available
    if(pResizeData)
    {
        hplDeleteArray(pResizeData);
    }


    glDisable(GLTarget);

    return true;
}

//-----------------------------------------------------------------------

void cSDLTexture::GenerateMipMaps(    GLenum aGLTarget, ePixelFormat aPixelFormat, const cVector3l avSize,
                                      unsigned char *apData, int alDataSize, int alFaceNum)
{
    GLenum GLFormat = PixelFormatToGLFormat(aPixelFormat);
    GLenum GLInternalFormat = PixelFormatToGLInternalFormat(aPixelFormat);
    int lBytesPerPixel = GetBytesPerPixel(aPixelFormat);

    ////////////////////////////////
    // Generate mipmaps if the format is not compressed.
    if(mUsage == eTextureUsage_RenderTarget)
    {
        if(mbUseMipMaps == true && mpLowLevelGraphics->GetCaps(eGraphicCaps_AutoGenerateMipMaps))
        {
            glTexParameteri(aGLTarget, GL_GENERATE_MIPMAP_SGIS, GL_TRUE);
        }
        else
        {
            mbUseMipMaps = false;
        }
    }
    else if(PixelFormatIsCompressed(aPixelFormat) == false)
    {
        const bool bHwMipMaps = (GLEW_VERSION_1_4 || GLEW_SGIS_generate_mipmap) &&
                                (mType == eTextureType_2D || mType == eTextureType_CubeMap) &&
                                apData != NULL;
        if(bHwMipMaps)
        {
            glTexParameteri(aGLTarget, GL_GENERATE_MIPMAP_SGIS, GL_TRUE);
            glTexImage2D(    mType == eTextureType_CubeMap ?
                             GL_TEXTURE_CUBE_MAP_POSITIVE_X_ARB + alFaceNum : aGLTarget,
                             0, GLInternalFormat, avSize.x, avSize.y, 0,
                             GLFormat, GL_UNSIGNED_BYTE, apData);
            glTexParameteri(aGLTarget, GL_GENERATE_MIPMAP_SGIS, GL_FALSE);
        }
        else if(apData == NULL)
        {
            mbUseMipMaps = false;
            return;
        }
        else if(mType == eTextureType_1D)
        {
            gluBuild1DMipmaps(    aGLTarget, GLInternalFormat, avSize.x,
                                  GLFormat, GL_UNSIGNED_BYTE,
                                  apData);
        }
        else if(mType == eTextureType_2D ||    mType == eTextureType_CubeMap)
        {
            gluBuild2DMipmaps(    mType == eTextureType_CubeMap ?
                                  GL_TEXTURE_CUBE_MAP_POSITIVE_X_ARB + alFaceNum : aGLTarget,
                                  GLInternalFormat, avSize.x, avSize.y,
                                  GLFormat, GL_UNSIGNED_BYTE,
                                  apData);
        }


        //Calculate memory taken by mipmaps
        cVector3l vTempSize = avSize;
        while(vTempSize.x > 1 || vTempSize.y > 1 || vTempSize.z > 1)
        {
            vTempSize.x >>= 1;
            vTempSize.y >>= 1;
            vTempSize.z >>= 1;
            if(vTempSize.x == 0)
            {
                vTempSize.x = 1;
            }
            if(vTempSize.y == 0)
            {
                vTempSize.y = 1;
            }
            if(vTempSize.z == 0)
            {
                vTempSize.z = 1;
            }

            mlMemorySize += vTempSize.x * vTempSize.y * vTempSize.z * lBytesPerPixel;
        }
    }
    ////////////////////////////////
    // Mipmaps could not be generated, turn off their usage.
    else
    {
        mbUseMipMaps = false;
    }
}

//-----------------------------------------------------------------------

bool cSDLTexture::CopyTextureDataToGL(    int alTextureHandle, int alLevel, unsigned char *apData, int alDataSize,
        const cVector3l avSize, ePixelFormat aPixelFormat, int alFaceNum)
{
    if(avSize.x < 1 ||
            (mType != eTextureType_1D && avSize.y < 1) ||
            (mType == eTextureType_3D && avSize.z < 1))
    {
        Error("CopyTextureDataToGL called with invalid size %dx%dx%d for '%s'\n",
              avSize.x, avSize.y, avSize.z, msName.c_str());
        return false;
    }

    GLenum GLTarget = TextureTypeToGLTarget(mType);
    GLenum GLFormat = PixelFormatToGLFormat(aPixelFormat);
    GLenum GLInternalFormat = PixelFormatToGLInternalFormat(aPixelFormat);


    //Clear gl errors.
    while(glGetError() != GL_NO_ERROR);

    //Update memory size
    mlMemorySize += alDataSize;

    /////////////////////////////////////////
    // Load compressed data
    if(PixelFormatIsCompressed(aPixelFormat))
    {
        GLenum GLCompressionFormat = GetGLCompressionFormatFromPixelFormat(aPixelFormat);

        if(mType == eTextureType_1D)
        {
            glCompressedTexImage1DARB(    GLTarget, alLevel,
                                          GLCompressionFormat,
                                          avSize.x,
                                          0, alDataSize, apData);
        }
        else if(mType == eTextureType_2D || mType == eTextureType_CubeMap)
        {
            glCompressedTexImage2DARB(    mType == eTextureType_CubeMap ?
                                          GL_TEXTURE_CUBE_MAP_POSITIVE_X_ARB + alFaceNum : GLTarget,
                                          alLevel,
                                          GLCompressionFormat,
                                          avSize.x, avSize.y,
                                          0, alDataSize, apData);
        }
        else if(mType == eTextureType_3D)
        {
            glCompressedTexImage3DARB(    GLTarget, alLevel,
                                          GLCompressionFormat,
                                          avSize.x, avSize.y, avSize.z,
                                          0, alDataSize, apData);
        }
    }
    /////////////////////////////////////////
    // Load uncompressed data
    else
    {
        GLenum glType = PixelFormatIsFloatingPoint(aPixelFormat) ? GL_FLOAT : GL_UNSIGNED_BYTE;

        if(mType == eTextureType_1D)
        {
            glTexImage1D(    GLTarget, alLevel, GLInternalFormat,
                             avSize.x, 0, GLFormat,
                             glType, apData);
        }
        else if(mType == eTextureType_2D || mType == eTextureType_Rect ||
                mType == eTextureType_CubeMap)
        {
            glTexImage2D(    mType == eTextureType_CubeMap ?
                             GL_TEXTURE_CUBE_MAP_POSITIVE_X_ARB + alFaceNum : GLTarget,
                             alLevel, GLInternalFormat,
                             avSize.x, avSize.y,
                             0, GLFormat, glType, apData);
        }
        else if(mType == eTextureType_3D)
        {
            glTexImage3D(    GLTarget, alLevel,
                             GLInternalFormat, avSize.x, avSize.y, avSize.z,
                             0, GLFormat, glType, apData);
        }
    }

    //Check if something went wrong
    if(glGetError() != GL_NO_ERROR)
    {
        return false;
    }

    return true;
}

//-----------------------------------------------------------------------

void cSDLTexture::SetupProperties(int alTextureHandle)
{
    if(mbContainsData == false)
    {
        return;
    }

    GLenum GLTarget = TextureTypeToGLTarget(mType);

    glEnable(GLTarget);
    glBindTexture(GLTarget, alTextureHandle);
    mpGfxSDL->InvalidateActiveTextureUnit();

    /////////////////////////////////////////
    //Minimum Filtering
    if(mbUseMipMaps && mType != eTextureType_Rect)
    {
        if(mFilter == eTextureFilter_Nearest)
        {
            glTexParameteri(GLTarget, GL_TEXTURE_MIN_FILTER, GL_NEAREST_MIPMAP_NEAREST);
        }
        else if(mFilter == eTextureFilter_Bilinear)
        {
            glTexParameteri(GLTarget, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_NEAREST);
        }
        else
        {
            glTexParameteri(GLTarget, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        }
    }
    else
    {
        if(mFilter == eTextureFilter_Nearest)
        {
            glTexParameteri(GLTarget, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        }
        else
        {
            glTexParameteri(GLTarget, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        }
    }

    // Magnified/Maximum filtering
    if(mFilter == eTextureFilter_Nearest)
    {
        glTexParameteri(GLTarget, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    }
    else
    {
        glTexParameteri(GLTarget, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    }

    //////////////////////
    // Rect (force clamp to edge skip anisotropy)
    if(mType == eTextureType_Rect)
    {
        mWrapS = eTextureWrap_ClampToEdge;
        mWrapT = eTextureWrap_ClampToEdge;
        mWrapR = eTextureWrap_ClampToEdge;

        glTexParameteri(GLTarget, GL_TEXTURE_WRAP_S, GetGLWrapEnum(mWrapS));
        glTexParameteri(GLTarget, GL_TEXTURE_WRAP_T, GetGLWrapEnum(mWrapT));
        glTexParameteri(GLTarget, GL_TEXTURE_WRAP_R, GetGLWrapEnum(mWrapR));
    }
    /////////////////////
    // Normal
    else
    {
        /////////////////////////////////////////
        //Wrapping
        glTexParameteri(GLTarget, GL_TEXTURE_WRAP_S, GetGLWrapEnum(mWrapS));
        glTexParameteri(GLTarget, GL_TEXTURE_WRAP_T, GetGLWrapEnum(mWrapT));
        glTexParameteri(GLTarget, GL_TEXTURE_WRAP_R, GetGLWrapEnum(mWrapR));

        /////////////////////////////////////////
        //Anisotropic filtering
        if(    mpLowLevelGraphics->GetCaps(eGraphicCaps_AnisotropicFiltering) &&
                (float) mpLowLevelGraphics->GetCaps(eGraphicCaps_MaxAnisotropicFiltering) >= mfAnisotropyDegree)
        {
            glTexParameterf(GLTarget, GL_TEXTURE_MAX_ANISOTROPY_EXT, mfAnisotropyDegree);
        }
    }

    glDisable(GLTarget);
}

//-----------------------------------------------------------------------

unsigned char *cSDLTexture::ResizePixelData(unsigned char *apData, int alBytesPerPixel)
{
    if(mlSizeDownScaleLevel <= 0 || mvSize.x <= mvMinDownScaleSize.x)
    {
        return NULL;
    }

    unsigned char *pNewSrc = NULL;

    int lOldW = mvSize.x;
    int lOldH = mvSize.y;

    int lSizeDiv = (int)(powf(2, (float)mlSizeDownScaleLevel) + 0.5f);

    mvSize.x /= lSizeDiv;
    mvSize.y /= lSizeDiv;

    while(mvSize.x < mvMinDownScaleSize.x)
    {
        mvSize.x *= 2;
        mvSize.y *= 2;
        lSizeDiv /= 2;
    }

    pNewSrc = hplNewArray( unsigned char, alBytesPerPixel * mvSize.x * mvSize.y);

    int lWidthCount = mvSize.x;
    int lHeightCount = mvSize.y;
    int lOldAdd = alBytesPerPixel * lSizeDiv;
    int lOldHeightAdd = alBytesPerPixel * lOldW * (lSizeDiv - 1);

    unsigned char *pOldPixel = apData;
    unsigned char *pNewPixel = pNewSrc;

    while(lHeightCount)
    {
        memcpy(pNewPixel, pOldPixel, alBytesPerPixel);

        pOldPixel += lOldAdd;
        pNewPixel += alBytesPerPixel;

        lWidthCount--;
        if(!lWidthCount)
        {
            lWidthCount = mvSize.x;
            lHeightCount--;
            pOldPixel += lOldHeightAdd;
        }
    }

    return pNewSrc;
}

//-----------------------------------------------------------------------
}
