#include "impl/Bitmap/BitmapLoaderDDS.h"

#include "impl/Bitmap/BitmapFormats.h"
#include "graphics/Bitmap.h"
#include "system/LowLevelSystem.h"
#include "system/String.h"
#include "system/Platform.h"

#include <cmath>
#include <cstring>

namespace hpl
{

//////////////////////////////////////////////////////////////////////////
// DDS FILE FORMAT
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

static const int kDDSHeaderSize = 128; //Including the "DDS " at the start
static const int kDDSMaxDepth = 2048;

//Byte offsets in the header
static const int kDDSOffset_Flags = 8;
static const int kDDSOffset_Height = 12;
static const int kDDSOffset_Width = 16;
static const int kDDSOffset_Depth = 24;
static const int kDDSOffset_MipMapCount = 28;
static const int kDDSOffset_FormatSize = 76;
static const int kDDSOffset_FormatFlags = 80;
static const int kDDSOffset_FourCC = 84;
static const int kDDSOffset_BitCount = 88;
static const int kDDSOffset_Masks = 92; //Red, green, blue and alpha
static const int kDDSOffset_Caps1 = 108;
static const int kDDSOffset_Caps2 = 112;

static const unsigned int kDDSFlag_MipMapCount = 0x00020000;
static const unsigned int kDDSFormatFlag_AlphaPixels = 0x00000001;
static const unsigned int kDDSFormatFlag_FourCC = 0x00000004;
static const unsigned int kDDSFormatFlag_Luminance = 0x00020000;
static const unsigned int kDDSCaps1_Complex = 0x00000008;
static const unsigned int kDDSCaps2_CubeMap = 0x00000200;
static const unsigned int kDDSCaps2_CubeMapFirstFace = 0x00000400; //The next 5 bits are the other faces
static const unsigned int kDDSCaps2_Volume = 0x00200000;

//-----------------------------------------------------------------------

enum eDDSData
{
    eDDSData_DXT1,
    eDDSData_DXT3,
    eDDSData_DXT5,
    eDDSData_RXGB, //DXT5 with red in the alpha channel
    eDDSData_BC4,  //One channel
    eDDSData_ATI2, //Normal map with only y and x, in that order
    eDDSData_BC5,  //Same with x first
    eDDSData_Masks //Uncompressed
};

class cDDSInfo
{
public:
    eDDSData mData;
    int mlWidth;
    int mlHeight;
    int mlDepth;
    int mlNumOfMipMaps;
    int mlNumOfFaces;

    int mlBytesPerSrcPixel; //Only uncompressed
    unsigned int mvMasks[4];

    ePixelFormat mPixelFormat; //When not kept compressed
    int mlChannels;
};

//-----------------------------------------------------------------------

//The file is little endian on all platforms
static unsigned int GetDDSHeaderValue(const unsigned char *apHeader, int alOffset)
{
    const unsigned char *pData = apHeader + alOffset;
    return  (unsigned int)pData[0]        | ((unsigned int)pData[1] << 8) |
           ((unsigned int)pData[2] << 16) | ((unsigned int)pData[3] << 24);
}

//-----------------------------------------------------------------------

static int GetMipMapSide(int alSide, int alMipMap)
{
    return (alSide >> alMipMap) > 0 ? (alSide >> alMipMap) : 1;
}

//-----------------------------------------------------------------------

static bool IsDXT(eDDSData aData)
{
    return aData == eDDSData_DXT1 || aData == eDDSData_DXT3 || aData == eDDSData_DXT5;
}

//-----------------------------------------------------------------------

static int GetBlockSize(eDDSData aData)
{
    return aData == eDDSData_DXT1 || aData == eDDSData_BC4 ? 8 : 16;
}

//-----------------------------------------------------------------------

//Size in the file
static long long GetMipMapDataSize(const cDDSInfo& aInfo, int alMipMap)
{
    long long lWidth = GetMipMapSide(aInfo.mlWidth, alMipMap);
    long long lHeight = GetMipMapSide(aInfo.mlHeight, alMipMap);
    long long lDepth = GetMipMapSide(aInfo.mlDepth, alMipMap);

    if(aInfo.mData == eDDSData_Masks)
    {
        return lWidth * lHeight * lDepth * aInfo.mlBytesPerSrcPixel;
    }
    return ((lWidth + 3) / 4) * ((lHeight + 3) / 4) * lDepth * GetBlockSize(aInfo.mData);
}

//-----------------------------------------------------------------------

/**
 * Returns NULL if the header is okay, else what is wrong with it
 */
static const char *ReadDDSHeader(const unsigned char *apHeader, cDDSInfo& aInfo)
{
    if(GetDDSHeaderValue(apHeader, kDDSOffset_FormatSize) != 32)
    {
        return "the header is broken";
    }

    unsigned int lCaps1 = GetDDSHeaderValue(apHeader, kDDSOffset_Caps1);
    unsigned int lCaps2 = GetDDSHeaderValue(apHeader, kDDSOffset_Caps2);

    ////////////////////////////////////////
    //Size
    unsigned int lWidth = GetDDSHeaderValue(apHeader, kDDSOffset_Width);
    unsigned int lHeight = GetDDSHeaderValue(apHeader, kDDSOffset_Height);
    unsigned int lDepth = 1;
    if((lCaps2 & kDDSCaps2_Volume) != 0 && GetDDSHeaderValue(apHeader, kDDSOffset_Depth) > 1)
    {
        lDepth = GetDDSHeaderValue(apHeader, kDDSOffset_Depth);
    }
    if(    lWidth < 1 || lWidth > (unsigned int)kBitmapMaxSize ||
            lHeight < 1 || lHeight > (unsigned int)kBitmapMaxSize || lDepth > (unsigned int)kDDSMaxDepth)
    {
        return "the size is not valid";
    }
    aInfo.mlWidth = (int)lWidth;
    aInfo.mlHeight = (int)lHeight;
    aInfo.mlDepth = (int)lDepth;

    ////////////////////////////////////////
    //Faces, a cube map has 6
    aInfo.mlNumOfFaces = 1;
    if((lCaps1 & kDDSCaps1_Complex) != 0 && (lCaps2 & kDDSCaps2_CubeMap) != 0)
    {
        aInfo.mlNumOfFaces = 0;
        for(int i = 0; i < 6; ++i)
        {
            if((lCaps2 & (kDDSCaps2_CubeMapFirstFace << i)) != 0)
            {
                ++aInfo.mlNumOfFaces;
            }
        }
        if(aInfo.mlNumOfFaces == 0)
        {
            return "the cube map has no faces";
        }
    }

    ////////////////////////////////////////
    //Mipmaps, a full chain ends with 1x1
    int lMaxMipMaps = 1;
    while((aInfo.mlWidth >> lMaxMipMaps) > 0 || (aInfo.mlHeight >> lMaxMipMaps) > 0 || (aInfo.mlDepth >> lMaxMipMaps) > 0)
    {
        ++lMaxMipMaps;
    }

    aInfo.mlNumOfMipMaps = 1;
    unsigned int lMipMaps = GetDDSHeaderValue(apHeader, kDDSOffset_MipMapCount);
    if((GetDDSHeaderValue(apHeader, kDDSOffset_Flags) & kDDSFlag_MipMapCount) != 0 && lMipMaps > 0)
    {
        //More mipmaps than possible would also move the next face of a cube map
        if(lMipMaps > (unsigned int)lMaxMipMaps && aInfo.mlNumOfFaces > 1)
        {
            return "it has too many mipmaps";
        }
        aInfo.mlNumOfMipMaps = lMipMaps > (unsigned int)lMaxMipMaps ? lMaxMipMaps : (int)lMipMaps;
    }

    ////////////////////////////////////////
    //Format of the data
    aInfo.mlBytesPerSrcPixel = 0;
    memset(aInfo.mvMasks, 0, sizeof(aInfo.mvMasks));

    unsigned int lFormatFlags = GetDDSHeaderValue(apHeader, kDDSOffset_FormatFlags);
    if((lFormatFlags & kDDSFormatFlag_FourCC) != 0)
    {
        const unsigned char *pFourCC = apHeader + kDDSOffset_FourCC;

        aInfo.mPixelFormat = ePixelFormat_RGBA;
        aInfo.mlChannels = 4;
        if(memcmp(pFourCC, "DXT1", 4) == 0)
        {
            aInfo.mData = eDDSData_DXT1;
        }
        else if(memcmp(pFourCC, "DXT3", 4) == 0)
        {
            aInfo.mData = eDDSData_DXT3;
        }
        else if(memcmp(pFourCC, "DXT5", 4) == 0)
        {
            aInfo.mData = eDDSData_DXT5;
        }
        else if(memcmp(pFourCC, "ATI1", 4) == 0 || memcmp(pFourCC, "BC4U", 4) == 0)
        {
            aInfo.mData = eDDSData_BC4;
            aInfo.mPixelFormat = ePixelFormat_Alpha;
            aInfo.mlChannels = 1;
        }
        else
        {
            aInfo.mPixelFormat = ePixelFormat_RGB;
            aInfo.mlChannels = 3;
            if(memcmp(pFourCC, "ATI2", 4) == 0)
            {
                aInfo.mData = eDDSData_ATI2;
            }
            else if(memcmp(pFourCC, "BC5U", 4) == 0)
            {
                aInfo.mData = eDDSData_BC5;
            }
            else if(memcmp(pFourCC, "RXGB", 4) == 0)
            {
                aInfo.mData = eDDSData_RXGB;
            }
            else
            {
                return "the compression format is not supported";
            }
        }
        return NULL;
    }

    unsigned int lBitCount = GetDDSHeaderValue(apHeader, kDDSOffset_BitCount);
    if(lBitCount != 8 && lBitCount != 16 && lBitCount != 24 && lBitCount != 32)
    {
        return "the pixel format is not supported";
    }

    aInfo.mData = eDDSData_Masks;
    aInfo.mlBytesPerSrcPixel = (int)lBitCount / 8;
    for(int i = 0; i < 4; ++i)
    {
        aInfo.mvMasks[i] = GetDDSHeaderValue(apHeader, kDDSOffset_Masks + i * 4);
    }

    bool bAlpha = (lFormatFlags & kDDSFormatFlag_AlphaPixels) != 0;
    if((lFormatFlags & kDDSFormatFlag_Luminance) != 0)
    {
        aInfo.mPixelFormat = bAlpha ? ePixelFormat_LuminanceAlpha : ePixelFormat_Alpha;
        aInfo.mlChannels = bAlpha ? 2 : 1;
    }
    else
    {
        aInfo.mPixelFormat = bAlpha ? ePixelFormat_RGBA : ePixelFormat_RGB;
        aInfo.mlChannels = bAlpha ? 4 : 3;
    }
    return NULL;
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// DECODING
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

//8 bytes to 16 RGBA pixels. Only DXT1 has blocks with 3 colors and transparent pixels.
static void DecodeColorBlock(const unsigned char *apSrc, bool abIsDXT1, unsigned char *apDest)
{
    int vColors[4][4];
    unsigned int vEndPoints[2];
    for(int i = 0; i < 2; ++i)
    {
        unsigned int lColor = apSrc[i * 2] | (apSrc[i * 2 + 1] << 8);
        int lRed = (int)(lColor >> 11);
        int lGreen = (int)((lColor >> 5) & 0x3F);
        int lBlue = (int)(lColor & 0x1F);

        vEndPoints[i] = lColor;
        vColors[i][0] = (lRed << 3) | (lRed >> 2);
        vColors[i][1] = (lGreen << 2) | (lGreen >> 4);
        vColors[i][2] = (lBlue << 3) | (lBlue >> 2);
        vColors[i][3] = 255;
    }

    bool bThreeColors = abIsDXT1 && vEndPoints[0] <= vEndPoints[1];
    for(int c = 0; c < 3; ++c)
    {
        int lA = vColors[0][c];
        int lB = vColors[1][c];
        vColors[2][c] = bThreeColors ? (lA + lB) / 2 : (2 * lA + lB + 1) / 3;
        vColors[3][c] = (lA + 2 * lB + 1) / 3;
    }
    vColors[2][3] = 255;
    vColors[3][3] = bThreeColors ? 0 : 255;

    for(int i = 0; i < 16; ++i)
    {
        const int *pColor = vColors[(apSrc[4 + i / 4] >> ((i % 4) * 2)) & 3];
        for(int c = 0; c < 4; ++c)
        {
            apDest[i * 4 + c] = (unsigned char)pColor[c];
        }
    }
}

//-----------------------------------------------------------------------

//8 bytes to 16 values with alDestStep bytes between them. abRound: the values in between are rounded
//to the nearest in DXT5 alpha, but not in the one and two channel formats.
static void DecodeChannelBlock(const unsigned char *apSrc, bool abRound, unsigned char *apDest, int alDestStep)
{
    int vValues[8];
    int lA = apSrc[0];
    int lB = apSrc[1];
    int lSteps = lA > lB ? 7 : 5;

    vValues[0] = lA;
    vValues[1] = lB;
    vValues[6] = 0;
    vValues[7] = 255;
    for(int i = 1; i < lSteps; ++i)
    {
        vValues[i + 1] = abRound ?    ((lSteps - i) * lA + i * lB + lSteps / 2) / lSteps :
                         lA + ((lB - lA) * i) / lSteps;
    }

    //3 bits for each value, 3 bytes have 8 of them
    for(int lHalf = 0; lHalf < 2; ++lHalf)
    {
        const unsigned char *pBits = apSrc + 2 + lHalf * 3;
        unsigned int lBits = pBits[0] | (pBits[1] << 8) | (pBits[2] << 16);
        for(int i = 0; i < 8; ++i)
        {
            apDest[(lHalf * 8 + i) * alDestStep] = (unsigned char)vValues[lBits & 7];
            lBits >>= 3;
        }
    }
}

//-----------------------------------------------------------------------

static void DecodeBlock(eDDSData aData, const unsigned char *apSrc, unsigned char *apDest)
{
    switch(aData)
    {
    case eDDSData_DXT1:
        DecodeColorBlock(apSrc, true, apDest);
        break;

    case eDDSData_DXT3:
        DecodeColorBlock(apSrc + 8, false, apDest);
        for(int i = 0; i < 16; ++i)
        {
            int lAlpha = (apSrc[i / 2] >> ((i % 2) * 4)) & 0x0F;
            apDest[i * 4 + 3] = (unsigned char)(lAlpha * 17);
        }
        break;

    case eDDSData_DXT5:
        DecodeColorBlock(apSrc + 8, false, apDest);
        DecodeChannelBlock(apSrc, true, apDest + 3, 4);
        break;

    case eDDSData_RXGB:
    {
        unsigned char vPixels[16 * 4];
        DecodeColorBlock(apSrc + 8, false, vPixels);
        DecodeChannelBlock(apSrc, true, vPixels, 4);
        for(int i = 0; i < 16; ++i)
        {
            memcpy(apDest + i * 3, vPixels + i * 4, 3);
        }
        break;
    }

    case eDDSData_BC4:
        DecodeChannelBlock(apSrc, false, apDest, 1);
        break;

    case eDDSData_ATI2:
    case eDDSData_BC5:
    {
        bool bXFirst = aData == eDDSData_BC5;
        DecodeChannelBlock(apSrc + (bXFirst ? 0 : 8), false, apDest, 3);
        DecodeChannelBlock(apSrc + (bXFirst ? 8 : 0), false, apDest + 1, 3);

        //The length of the normal is 1, so z can be calculated
        for(int i = 0; i < 16; ++i)
        {
            int lX = apDest[i * 3];
            int lY = apDest[i * 3 + 1];
            int lZ2 = 127 * 128 - (lX - 127) * (lX - 128) - (lY - 127) * (lY - 128);
            apDest[i * 3 + 2] = lZ2 > 0 ? (unsigned char)(128 + (int)sqrtf((float)lZ2)) : 127;
        }
        break;
    }

    case eDDSData_Masks:
        break;
    }
}

//-----------------------------------------------------------------------

static void DecodeBlocks(const cDDSInfo& aInfo, int alWidth, int alHeight, int alDepth,
                         const unsigned char *apSrc, unsigned char *apDest)
{
    const int lChannels = aInfo.mlChannels;
    const int lBlockSize = GetBlockSize(aInfo.mData);
    unsigned char vPixels[16 * 4];

    for(int z = 0; z < alDepth; ++z)
    {
        for(int y = 0; y < alHeight; y += 4)
        {
            int lRows = alHeight - y < 4 ? alHeight - y : 4;
            for(int x = 0; x < alWidth; x += 4)
            {
                int lCols = alWidth - x < 4 ? alWidth - x : 4;

                DecodeBlock(aInfo.mData, apSrc, vPixels);
                apSrc += lBlockSize;

                for(int lRow = 0; lRow < lRows; ++lRow)
                {
                    memcpy(    apDest + ((size_t)(y + lRow) * alWidth + x) * lChannels,
                            vPixels + lRow * 4 * lChannels, lCols * lChannels);
                }
            }
        }
        apDest += (size_t)alWidth * alHeight * lChannels;
    }
}

//-----------------------------------------------------------------------

static void DecodeMasks(const cDDSInfo& aInfo, size_t alPixels, const unsigned char *apSrc, unsigned char *apDest)
{
    const int lChannels = aInfo.mlChannels;

    ////////////////////////////////////////
    //Get position and size of the channels
    unsigned int vMask[4];
    int vShift[4]; //Down to bit 0
    int vBits[4];
    for(int c = 0; c < lChannels; ++c)
    {
        //The last channel is alpha if there are 2 or 4
        bool bAlpha = (lChannels == 2 || lChannels == 4) && c == lChannels - 1;
        vMask[c] = aInfo.mvMasks[bAlpha ? 3 : c];
        vShift[c] = 0;
        vBits[c] = 0;
        if(vMask[c] == 0)
        {
            continue;
        }

        while(((vMask[c] >> vShift[c]) & 1) == 0)
        {
            ++vShift[c];
        }
        while(vShift[c] + vBits[c] < 32 && ((vMask[c] >> (vShift[c] + vBits[c])) & 1) != 0)
        {
            ++vBits[c];
        }

        //Only the highest 8 bits are used
        if(vBits[c] > 8)
        {
            vShift[c] += vBits[c] - 8;
            vBits[c] = 8;
        }
    }

    ////////////////////////////////////////
    //Convert
    for(size_t i = 0; i < alPixels; ++i)
    {
        unsigned int lPixel = 0;
        for(int lByte = 0; lByte < aInfo.mlBytesPerSrcPixel; ++lByte)
        {
            lPixel |= (unsigned int)apSrc[lByte] << (lByte * 8);
        }
        apSrc += aInfo.mlBytesPerSrcPixel;

        for(int c = 0; c < lChannels; ++c)
        {
            unsigned int lValue = ((lPixel & vMask[c]) >> vShift[c]) << (8 - vBits[c]);

            //Alpha with few bits has to reach 255, or solid pixels become transparent
            if((lChannels == 2 || lChannels == 4) && c == lChannels - 1)
            {
                if(vBits[c] == 1)
                {
                    lValue = lValue != 0 ? 255 : 0;
                }
                else if(vBits[c] <= 4)
                {
                    lValue |= lValue >> 4;
                }
            }
            *apDest = (unsigned char)lValue;
            ++apDest;
        }
    }
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// CONSTRUCTORS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

cBitmapLoaderDDS::cBitmapLoaderDDS()
{
    AddSupportedExtension("dds");
}

cBitmapLoaderDDS::~cBitmapLoaderDDS()
{
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PUBLIC METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

cBitmap *cBitmapLoaderDDS::LoadBitmap(const tWString& asFile, tBitmapLoadFlag aFlags, int alMipMapsToSkip)
{
    FILE *pFile = cPlatform::OpenFile(asFile, _W("rb"));
    if(pFile == NULL)
    {
        Error("Could not open file %s for reading!\n", cString::To8Char(asFile).c_str());
        return NULL;
    }

    ////////////////////////////////////////
    //Read the header
    unsigned char vHeader[kDDSHeaderSize];
    bool bHeaderRead = fread(vHeader, 1, kDDSHeaderSize, pFile) == (size_t)kDDSHeaderSize;
    if(bHeaderRead == false || memcmp(vHeader, "DDS ", 4) != 0)
    {
        //It might be another type of image with the wrong extension
        std::vector<unsigned char> vData;
        cBitmap *pOtherBitmap = NULL;
        if(ReadBitmapFile(pFile, vData))
        {
            pOtherBitmap = LoadBitmapFromMemory(&vData[0], (int)vData.size());
        }
        fclose(pFile);

        if(pOtherBitmap == NULL)
        {
            Error("Could not load '%s', it is not a dds file!\n", cString::To8Char(asFile).c_str());
        }
        return pOtherBitmap;
    }

    cDDSInfo info;
    const char *pProblem = ReadDDSHeader(vHeader, info);
    if(pProblem)
    {
        fclose(pFile);
        Error("Could not load '%s', %s!\n", cString::To8Char(asFile).c_str(), pProblem);
        return NULL;
    }

    ////////////////////////////////////////
    //Skip the same mipmaps as cSDLTexture::CreateTexture does
    int lFirstMipMap = alMipMapsToSkip > 0 ? alMipMapsToSkip : 0;
    if(lFirstMipMap > info.mlNumOfMipMaps - 1)
    {
        lFirstMipMap = info.mlNumOfMipMaps - 1;
    }

    ////////////////////////////////////////
    //Check that everything is there before allocating memory for it
    long long lSkipSize = 0;
    long long lFaceSize = 0;
    for(int mip = 0; mip < info.mlNumOfMipMaps; ++mip)
    {
        if(mip == lFirstMipMap)
        {
            lSkipSize = lFaceSize;
        }
        lFaceSize += GetMipMapDataSize(info, mip);
    }

    if(fseek(pFile, 0, SEEK_END) != 0 || (long long)ftell(pFile) < kDDSHeaderSize + lFaceSize * info.mlNumOfFaces)
    {
        fclose(pFile);
        Error("Could not load '%s', the file is too short!\n", cString::To8Char(asFile).c_str());
        return NULL;
    }

    //The converted data can be larger than what is in the file
    long long lMaxDestSize =    (long long)GetMipMapSide(info.mlWidth, lFirstMipMap) * GetMipMapSide(info.mlHeight, lFirstMipMap) *
                                GetMipMapSide(info.mlDepth, lFirstMipMap) * info.mlChannels;
    if(lMaxDestSize > 0x7FFFFFFF)
    {
        fclose(pFile);
        Error("Could not load '%s', it is too large!\n", cString::To8Char(asFile).c_str());
        return NULL;
    }

    ////////////////////////////////////////
    //Set up the bitmap
    bool bKeepCompressed = IsDXT(info.mData) && (aFlags & eBitmapLoadFlag_ForceNoCompression) == 0;
    ePixelFormat pixelFormat = info.mPixelFormat;
    if(bKeepCompressed)
    {
        pixelFormat = info.mData == eDDSData_DXT1 ? ePixelFormat_DXT1 :
                      (info.mData == eDDSData_DXT3 ? ePixelFormat_DXT3 : ePixelFormat_DXT5);
    }

    cBitmap *pBitmap = hplNew(cBitmap, () );
    pBitmap->SetUpData(info.mlNumOfFaces, info.mlNumOfMipMaps);
    pBitmap->SetSize(cVector3l(info.mlWidth, info.mlHeight, info.mlDepth));
    pBitmap->SetBytesPerPixel((char)info.mlChannels);
    pBitmap->SetIsCompressed(bKeepCompressed);
    pBitmap->SetPixelFormat(pixelFormat);

    ////////////////////////////////////////
    //Read the mipmaps
    std::vector<unsigned char> vSrcData;
    for(int face = 0; face < info.mlNumOfFaces; ++face)
    {
        bool bOk = fseek(pFile, (long)(kDDSHeaderSize + lFaceSize * face + lSkipSize), SEEK_SET) == 0;

        for(int mip = lFirstMipMap; mip < info.mlNumOfMipMaps && bOk; ++mip)
        {
            int lWidth = GetMipMapSide(info.mlWidth, mip);
            int lHeight = GetMipMapSide(info.mlHeight, mip);
            int lDepth = GetMipMapSide(info.mlDepth, mip);
            size_t lSrcSize = (size_t)GetMipMapDataSize(info, mip);
            size_t lPixels = (size_t)lWidth * lHeight * lDepth;

            cBitmapData *pImage = pBitmap->GetData(face, mip);
            pImage->mlSize = bKeepCompressed ? (int)lSrcSize : (int)(lPixels * info.mlChannels);
            pImage->mpData = hplNewArray(unsigned char, pImage->mlSize);

            if(bKeepCompressed)
            {
                bOk = fread(pImage->mpData, 1, lSrcSize, pFile) == lSrcSize;
                continue;
            }

            vSrcData.resize(lSrcSize);
            bOk = fread(&vSrcData[0], 1, lSrcSize, pFile) == lSrcSize;
            if(bOk == false)
            {
                break;
            }

            if(info.mData == eDDSData_Masks)
            {
                DecodeMasks(info, lPixels, &vSrcData[0], pImage->mpData);
            }
            else
            {
                DecodeBlocks(info, lWidth, lHeight, lDepth, &vSrcData[0], pImage->mpData);
            }
        }

        if(bOk == false)
        {
            hplDelete(pBitmap);
            fclose(pFile);
            Error("Could not read '%s'!\n", cString::To8Char(asFile).c_str());
            return NULL;
        }
    }

    fclose(pFile);

    return pBitmap;
}

//-----------------------------------------------------------------------

bool cBitmapLoaderDDS::SaveBitmap(cBitmap* apBitmap, const tWString& asFile, tBitmapSaveFlag aFlags)
{
    Error("Could not save image to '%s', dds files can only be loaded!\n", cString::To8Char(asFile).c_str());
    return false;
}

//-----------------------------------------------------------------------
}
