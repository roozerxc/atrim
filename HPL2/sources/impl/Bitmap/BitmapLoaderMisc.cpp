#include "impl/Bitmap/BitmapLoaderMisc.h"

#include "impl/Bitmap/BitmapFormats.h"
#include "graphics/Bitmap.h"
#include "system/LowLevelSystem.h"
#include "system/String.h"
#include "system/Platform.h"

#include <cstring>

namespace hpl
{

//////////////////////////////////////////////////////////////////////////
// HELPERS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

//The files are little endian on all platforms
static int GetShort(const unsigned char *apData)
{
    return apData[0] | (apData[1] << 8);
}

static unsigned int GetInt(const unsigned char *apData)
{
    return  (unsigned int)apData[0]        | ((unsigned int)apData[1] << 8) |
           ((unsigned int)apData[2] << 16) | ((unsigned int)apData[3] << 24);
}

static void SetShort(unsigned char *apData, int alX)
{
    apData[0] = (unsigned char)(alX & 0xFF);
    apData[1] = (unsigned char)((alX >> 8) & 0xFF);
}

static void SetInt(unsigned char *apData, int alX)
{
    SetShort(apData, alX & 0xFFFF);
    SetShort(apData + 2, (alX >> 16) & 0xFFFF);
}

//-----------------------------------------------------------------------

//5 bits per channel to BGR
static void Convert16BitPixel(int alPixel, unsigned char *apDest)
{
    apDest[0] = (unsigned char)((alPixel & 0x1F) << 3);
    apDest[1] = (unsigned char)(((alPixel >> 5) & 0x1F) << 3);
    apDest[2] = (unsigned char)(((alPixel >> 10) & 0x1F) << 3);
}

//-----------------------------------------------------------------------

static cBitmap *CreateBitmap(int alWidth, int alHeight, ePixelFormat aFormat)
{
    cBitmap *pBitmap = hplNew(cBitmap, () );
    pBitmap->CreateData(cVector3l(alWidth, alHeight, 1), aFormat, 0, 0);
    return pBitmap;
}

//-----------------------------------------------------------------------

bool ReadBitmapFile(FILE *apFile, std::vector<unsigned char>& avData)
{
    if(fseek(apFile, 0, SEEK_END) != 0)
    {
        return false;
    }
    long lSize = ftell(apFile);
    if(lSize <= 0 || fseek(apFile, 0, SEEK_SET) != 0)
    {
        return false;
    }

    avData.resize((size_t)lSize);
    return fread(&avData[0], 1, avData.size(), apFile) == avData.size();
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// TGA
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

static const int kTGAHeaderSize = 18;

//-----------------------------------------------------------------------

//Unpacks the run length encoding, returns false if the data ends too early
static bool UnpackTGA(const unsigned char *apSrc, size_t alSrcSize, int alBytesPerPixel, std::vector<unsigned char>& avDest)
{
    const unsigned char *pSrcEnd = apSrc + alSrcSize;
    size_t lPos = 0;

    while(lPos < avDest.size())
    {
        if(apSrc >= pSrcEnd)
        {
            return false;
        }
        int lHeader = *apSrc;
        ++apSrc;

        size_t lRunSize = (size_t)((lHeader & 0x7F) + 1) * alBytesPerPixel;
        if(lRunSize > avDest.size() - lPos)
        {
            lRunSize = avDest.size() - lPos;
        }

        if((lHeader & 0x80) != 0)
        {
            if((size_t)(pSrcEnd - apSrc) < (size_t)alBytesPerPixel)
            {
                return false;
            }
            for(size_t i = 0; i < lRunSize; ++i)
            {
                avDest[lPos + i] = apSrc[i % alBytesPerPixel];
            }
            apSrc += alBytesPerPixel;
        }
        else
        {
            if((size_t)(pSrcEnd - apSrc) < lRunSize)
            {
                return false;
            }
            memcpy(&avDest[lPos], apSrc, lRunSize);
            apSrc += lRunSize;
        }
        lPos += lRunSize;
    }
    return true;
}

//-----------------------------------------------------------------------

cBitmap *LoadBitmapTGA(const unsigned char *apData, int alSize)
{
    if(alSize < kTGAHeaderSize)
    {
        return NULL;
    }

    ////////////////////////////////////////
    //Read the header
    int lType = apData[2] & 0x07;
    bool bPacked = (apData[2] & 0x08) != 0;
    int lFirstColor = GetShort(apData + 3);
    int lNumOfColors = GetShort(apData + 5);
    int lColorBytes = (apData[7] + 7) / 8;
    int lWidth = GetShort(apData + 12);
    int lHeight = GetShort(apData + 14);
    int lBits = apData[16];
    int lDescriptor = apData[17];

    const bool bPalette = lType == 1;
    const bool bGrey = lType == 3;

    if(    (apData[2] & 0xF0) != 0 || lType < 1 || lType > 3 || apData[1] > 1 ||
            lWidth < 1 || lWidth > kBitmapMaxSize || lHeight < 1 || lHeight > kBitmapMaxSize ||
            (lDescriptor & 0x10) != 0) //Mirrored, not used by any program
    {
        return NULL;
    }
    if(bPalette || bGrey)
    {
        if(lBits != 8)
        {
            return NULL;
        }
    }
    else if(lBits != 15 && lBits != 16 && lBits != 24 && lBits != 32)
    {
        return NULL;
    }
    if(bPalette && (apData[1] != 1 || lNumOfColors < 1 || lColorBytes < 2 || lColorBytes > 4))
    {
        return NULL;
    }

    ////////////////////////////////////////
    //Find the pixels, after the id and the palette
    size_t lPaletteStart = (size_t)kTGAHeaderSize + apData[0];
    size_t lPixelStart = lPaletteStart + (apData[1] == 1 ? (size_t)lNumOfColors * lColorBytes : 0);
    if(lPixelStart >= (size_t)alSize)
    {
        return NULL;
    }

    const int lSrcBytes = (lBits + 7) / 8;
    const size_t lSrcRowSize = (size_t)lWidth * lSrcBytes;
    const unsigned char *pPixels = apData + lPixelStart;
    size_t lPixelsSize = (size_t)alSize - lPixelStart;

    std::vector<unsigned char> vUnpacked;
    if(bPacked)
    {
        vUnpacked.resize(lSrcRowSize * lHeight);
        if(UnpackTGA(pPixels, lPixelsSize, lSrcBytes, vUnpacked) == false)
        {
            return NULL;
        }
        pPixels = &vUnpacked[0];
    }
    else if(lPixelsSize < lSrcRowSize * lHeight)
    {
        return NULL;
    }

    ////////////////////////////////////////
    //Create the bitmap
    ePixelFormat pixelFormat = ePixelFormat_BGR;
    if(bGrey)
    {
        pixelFormat = ePixelFormat_Alpha;
    }
    else if(lBits == 32 || (bPalette && lColorBytes == 4))
    {
        pixelFormat = ePixelFormat_BGRA;
    }

    cBitmap *pBitmap = CreateBitmap(lWidth, lHeight, pixelFormat);
    const int lDestBytes = pBitmap->GetBytesPerPixel();
    const bool bTopFirst = (lDescriptor & 0x20) != 0;

    for(int y = 0; y < lHeight; ++y)
    {
        const unsigned char *pSrc = pPixels + lSrcRowSize * (bTopFirst ? y : lHeight - 1 - y);
        unsigned char *pDest = pBitmap->GetData(0, 0)->mpData + (size_t)y * lWidth * lDestBytes;

        if(bPalette)
        {
            for(int x = 0; x < lWidth; ++x, pDest += lDestBytes)
            {
                int lColor = pSrc[x] - lFirstColor;
                if(lColor < 0 || lColor >= lNumOfColors)
                {
                    memset(pDest, 0, lDestBytes);
                    continue;
                }

                const unsigned char *pColor = apData + lPaletteStart + lColor * lColorBytes;
                if(lColorBytes == 2)
                {
                    Convert16BitPixel(GetShort(pColor), pDest);
                }
                else
                {
                    memcpy(pDest, pColor, lDestBytes);
                }
            }
        }
        else if(lSrcBytes == 2)
        {
            for(int x = 0; x < lWidth; ++x)
            {
                Convert16BitPixel(GetShort(pSrc + x * 2), pDest + x * 3);
            }
        }
        else
        {
            memcpy(pDest, pSrc, lSrcRowSize);
        }
    }

    return pBitmap;
}

//-----------------------------------------------------------------------

bool SaveBitmapTGA(cBitmap *apBitmap, FILE *apFile)
{
    const int lWidth = apBitmap->GetWidth();
    const int lHeight = apBitmap->GetHeight();

    unsigned char vHeader[kTGAHeaderSize];
    memset(vHeader, 0, sizeof(vHeader));
    vHeader[2] = 2;
    SetShort(vHeader + 12, lWidth);
    SetShort(vHeader + 14, lHeight);
    vHeader[16] = 24;

    bool bOk = fwrite(vHeader, 1, sizeof(vHeader), apFile) == sizeof(vHeader);

    //The bottom row is first in the file too
    std::vector<unsigned char> vRow((size_t)lWidth * 3);
    for(int y = 0; y < lHeight && bOk; ++y)
    {
        GetBitmapRow(apBitmap, y, &vRow[0], true);
        bOk = fwrite(&vRow[0], 1, vRow.size(), apFile) == vRow.size();
    }
    return bOk;
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// BMP
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

static const int kBMPHeaderSize = 54;

//-----------------------------------------------------------------------

//Gets a channel as 8 bits
static unsigned char GetMaskedValue(unsigned int alPixel, unsigned int alMask)
{
    if(alMask == 0)
    {
        return 0;
    }

    unsigned int lValue = alPixel & alMask;
    while((alMask & 0x80000000) == 0)
    {
        alMask <<= 1;
        lValue <<= 1;
    }
    return (unsigned char)(lValue >> 24);
}

//-----------------------------------------------------------------------

cBitmap *LoadBitmapBMP(const unsigned char *apData, int alSize)
{
    if(alSize < kBMPHeaderSize || apData[0] != 'B' || apData[1] != 'M')
    {
        return NULL;
    }

    ////////////////////////////////////////
    //Read the header
    unsigned int lPixelStart = GetInt(apData + 10);
    unsigned int lInfoSize = GetInt(apData + 14);
    int lWidth = (int)GetInt(apData + 18);
    int lHeight = (int)GetInt(apData + 22);
    int lBits = GetShort(apData + 28);
    unsigned int lCompression = GetInt(apData + 30);
    unsigned int lNumOfColors = GetInt(apData + 46);

    //The height is negative if the top row is first
    const bool bTopFirst = lHeight < 0;
    if(bTopFirst)
    {
        lHeight = lHeight < -kBitmapMaxSize ? 0 : -lHeight;
    }

    const bool bMasks = lCompression == 3 && (lBits == 16 || lBits == 32);
    if(    lInfoSize < 40 || lInfoSize > (unsigned int)alSize ||
            lWidth < 1 || lWidth > kBitmapMaxSize || lHeight < 1 || lHeight > kBitmapMaxSize ||
            (lBits != 8 && lBits != 16 && lBits != 24 && lBits != 32) ||
            (lCompression != 0 && bMasks == false))
    {
        return NULL;
    }

    //Rows are padded to 4 bytes
    const size_t lRowSize = (((size_t)lWidth * lBits + 31) / 32) * 4;
    if(lPixelStart > (unsigned int)alSize || (size_t)alSize - lPixelStart < lRowSize * lHeight)
    {
        return NULL;
    }

    ////////////////////////////////////////
    //Get the channel masks or the palette
    unsigned int vMasks[3]; //Red, green and blue
    vMasks[0] = lBits == 16 ? 0x7C00 : 0xFF0000;
    vMasks[1] = lBits == 16 ? 0x03E0 : 0x00FF00;
    vMasks[2] = lBits == 16 ? 0x001F : 0x0000FF;
    if(bMasks)
    {
        if(alSize < kBMPHeaderSize + 12)
        {
            return NULL;
        }
        for(int i = 0; i < 3; ++i)
        {
            vMasks[i] = GetInt(apData + kBMPHeaderSize + i * 4);
        }
    }

    const unsigned char *pPalette = apData + 14 + lInfoSize;
    if(lBits == 8)
    {
        if(lNumOfColors == 0 || lNumOfColors > 256)
        {
            lNumOfColors = 256;
        }
        if((size_t)14 + lInfoSize + lNumOfColors * 4 > (size_t)alSize)
        {
            return NULL;
        }
    }

    ////////////////////////////////////////
    //Create the bitmap
    cBitmap *pBitmap = CreateBitmap(lWidth, lHeight, ePixelFormat_BGR);

    for(int y = 0; y < lHeight; ++y)
    {
        const unsigned char *pSrc = apData + lPixelStart + lRowSize * (bTopFirst ? y : lHeight - 1 - y);
        unsigned char *pDest = pBitmap->GetData(0, 0)->mpData + (size_t)y * lWidth * 3;

        if(lBits == 24)
        {
            memcpy(pDest, pSrc, (size_t)lWidth * 3);
            continue;
        }

        for(int x = 0; x < lWidth; ++x, pDest += 3)
        {
            if(lBits == 8)
            {
                unsigned int lColor = pSrc[x];
                if(lColor < lNumOfColors)
                {
                    memcpy(pDest, pPalette + lColor * 4, 3);
                }
                else
                {
                    memset(pDest, 0, 3);
                }
            }
            else
            {
                unsigned int lPixel = lBits == 16 ? (unsigned int)GetShort(pSrc + x * 2) : GetInt(pSrc + x * 4);
                pDest[0] = GetMaskedValue(lPixel, vMasks[2]);
                pDest[1] = GetMaskedValue(lPixel, vMasks[1]);
                pDest[2] = GetMaskedValue(lPixel, vMasks[0]);
            }
        }
    }

    return pBitmap;
}

//-----------------------------------------------------------------------

bool SaveBitmapBMP(cBitmap *apBitmap, FILE *apFile)
{
    const int lWidth = apBitmap->GetWidth();
    const int lHeight = apBitmap->GetHeight();
    const int lRowSize = ((lWidth * 3 + 3) / 4) * 4;

    unsigned char vHeader[kBMPHeaderSize];
    memset(vHeader, 0, sizeof(vHeader));
    vHeader[0] = 'B';
    vHeader[1] = 'M';
    SetInt(vHeader + 2, kBMPHeaderSize + lRowSize * lHeight);
    SetInt(vHeader + 10, kBMPHeaderSize);
    SetInt(vHeader + 14, 40);
    SetInt(vHeader + 18, lWidth);
    SetInt(vHeader + 22, lHeight);
    SetShort(vHeader + 26, 1);
    SetShort(vHeader + 28, 24);
    SetInt(vHeader + 34, lRowSize * lHeight);

    bool bOk = fwrite(vHeader, 1, sizeof(vHeader), apFile) == sizeof(vHeader);

    //The bottom row is first in the file too
    std::vector<unsigned char> vRow((size_t)lRowSize, 0);
    for(int y = 0; y < lHeight && bOk; ++y)
    {
        GetBitmapRow(apBitmap, y, &vRow[0], true);
        bOk = fwrite(&vRow[0], 1, vRow.size(), apFile) == vRow.size();
    }
    return bOk;
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// ALL FORMATS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

cBitmap *LoadBitmapFromMemory(const unsigned char *apData, int alSize)
{
    if(alSize >= 8 && memcmp(apData, "\x89PNG\r\n\x1A\n", 8) == 0)
    {
        return LoadBitmapPNG(apData, alSize);
    }
    if(alSize >= 3 && apData[0] == 0xFF && apData[1] == 0xD8 && apData[2] == 0xFF)
    {
        return LoadBitmapJPG(apData, alSize);
    }

    //A tga file has nothing at the start that tells what it is
    cBitmap *pBitmap = LoadBitmapBMP(apData, alSize);
    if(pBitmap == NULL)
    {
        pBitmap = LoadBitmapTGA(apData, alSize);
    }
    return pBitmap;
}

//-----------------------------------------------------------------------

bool CanGetBitmapRow(cBitmap *apBitmap)
{
    if(apBitmap->IsCompressed() || apBitmap->GetData(0, 0)->mpData == NULL)
    {
        return false;
    }

    switch(apBitmap->GetPixelFormat())
    {
    case ePixelFormat_Alpha:
    case ePixelFormat_Luminance:
    case ePixelFormat_LuminanceAlpha:
    case ePixelFormat_RGB:
    case ePixelFormat_RGBA:
    case ePixelFormat_BGR:
    case ePixelFormat_BGRA:
        return true;
    default:
        return false;
    }
}

//-----------------------------------------------------------------------

void GetBitmapRow(cBitmap *apBitmap, int alRow, unsigned char *apDest, bool abBGR)
{
    const int lWidth = apBitmap->GetWidth();
    const int lChannels = GetChannelsInPixelFormat(apBitmap->GetPixelFormat());
    const bool bSrcBGR = apBitmap->GetPixelFormat() == ePixelFormat_BGR || apBitmap->GetPixelFormat() == ePixelFormat_BGRA;

    //Position of the first and last color, all are the same for greyscale
    int lFirst = 0;
    int lMiddle = 0;
    int lLast = 0;
    if(lChannels >= 3)
    {
        lFirst = bSrcBGR == abBGR ? 0 : 2;
        lMiddle = 1;
        lLast = 2 - lFirst;
    }

    const unsigned char *pSrc = apBitmap->GetData(0, 0)->mpData + (size_t)alRow * lWidth * lChannels;
    for(int x = 0; x < lWidth; ++x)
    {
        apDest[0] = pSrc[lFirst];
        apDest[1] = pSrc[lMiddle];
        apDest[2] = pSrc[lLast];
        apDest += 3;
        pSrc += lChannels;
    }
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// CONSTRUCTORS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

cBitmapLoaderMisc::cBitmapLoaderMisc()
{
    AddSupportedExtension("jpg");
    AddSupportedExtension("png");
    AddSupportedExtension("tif"); //Can not be loaded, but gives a better error message
    AddSupportedExtension("bmp");
    AddSupportedExtension("tga");
}

cBitmapLoaderMisc::~cBitmapLoaderMisc()
{
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PUBLIC METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

cBitmap *cBitmapLoaderMisc::LoadBitmap(const tWString& asFile, tBitmapLoadFlag aFlags, int alMipMapsToSkip)
{
    FILE *pFile = cPlatform::OpenFile(asFile, _W("rb"));
    if(pFile == NULL)
    {
        Error("Could not open file %s for reading!\n", cString::To8Char(asFile).c_str());
        return NULL;
    }

    std::vector<unsigned char> vData;
    bool bRead = ReadBitmapFile(pFile, vData);
    fclose(pFile);

    cBitmap *pBitmap = bRead ? LoadBitmapFromMemory(&vData[0], (int)vData.size()) : NULL;
    if(pBitmap == NULL)
    {
        Error("Could not load '%s', the file is broken or the format is not supported!\n", cString::To8Char(asFile).c_str());
    }
    return pBitmap;
}

//-----------------------------------------------------------------------

bool cBitmapLoaderMisc::SaveBitmap(cBitmap* apBitmap, const tWString& asFile, tBitmapSaveFlag aFlags)
{
    if(CanGetBitmapRow(apBitmap) == false)
    {
        Error("Could not save image to '%s'! Pixel format of bitmap was not valid!\n", cString::To8Char(asFile).c_str());
        return false;
    }

    tWString sExt = cString::ToLowerCaseW(cString::GetFileExtW(asFile));
    if(sExt != _W("jpg") && sExt != _W("png") && sExt != _W("bmp") && sExt != _W("tga"))
    {
        Error("Filename %s has not a valid image extension!\n", cString::To8Char(asFile).c_str());
        return false;
    }

    FILE *pFile = cPlatform::OpenFile(asFile, _W("w+b"));
    if(pFile == NULL)
    {
        Error("Could not open file %s for writing!\n", cString::To8Char(asFile).c_str());
        return false;
    }

    bool bRet = false;
    if(sExt == _W("jpg"))
    {
        bRet = SaveBitmapJPG(apBitmap, pFile);
    }
    else if(sExt == _W("png"))
    {
        bRet = SaveBitmapPNG(apBitmap, pFile);
    }
    else if(sExt == _W("bmp"))
    {
        bRet = SaveBitmapBMP(apBitmap, pFile);
    }
    else
    {
        bRet = SaveBitmapTGA(apBitmap, pFile);
    }

    //The last data is written here
    if(fclose(pFile) != 0)
    {
        bRet = false;
    }

    if(bRet == false)
    {
        Error("Error when saving image '%s' to file!\n", cString::To8Char(asFile).c_str());
    }
    return bRet;
}

//-----------------------------------------------------------------------
}
