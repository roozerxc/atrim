#include "impl/Devil/BitmapLoaderDevilDDS.h"

#include "graphics/Bitmap.h"
#include "system/LowLevelSystem.h"
#include "system/String.h"
#include "system/Platform.h"
#include "graphics/LowLevelGraphics.h"

#include <cstring>

namespace hpl
{

//////////////////////////////////////////////////////////////////////////
// DDS FILE FORMAT
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

static const int kDDSHeaderSize = 128; //Including the "DDS " at the start
static const int kDDSMaxSize = 16384;

//Byte offsets in the header
static const int kDDSOffset_Size = 4;
static const int kDDSOffset_Flags = 8;
static const int kDDSOffset_Height = 12;
static const int kDDSOffset_Width = 16;
static const int kDDSOffset_LinearSize = 20;
static const int kDDSOffset_Depth = 24;
static const int kDDSOffset_MipMapCount = 28;
static const int kDDSOffset_FormatSize = 76;
static const int kDDSOffset_FormatFlags = 80;
static const int kDDSOffset_FourCC = 84;
static const int kDDSOffset_Caps2 = 112;

static const unsigned int kDDSFlag_Pitch = 0x00000008;
static const unsigned int kDDSFlag_MipMapCount = 0x00020000;
static const unsigned int kDDSFlag_LinearSize = 0x00080000;
static const unsigned int kDDSFormatFlag_FourCC = 0x00000004;
static const unsigned int kDDSCaps2_CubeMap = 0x00000200;
static const unsigned int kDDSCaps2_Volume = 0x00200000;

//-----------------------------------------------------------------------

//The file is little endian on all platforms
static unsigned int GetDDSHeaderValue(const unsigned char *apHeader, int alOffset)
{
    const unsigned char *pData = apHeader + alOffset;
    return  (unsigned int)pData[0]        | ((unsigned int)pData[1] << 8) |
           ((unsigned int)pData[2] << 16) | ((unsigned int)pData[3] << 24);
}

//-----------------------------------------------------------------------

static int GetDXTDataSize(int alWidth, int alHeight, int alBlockSize)
{
    return ((alWidth + 3) / 4) * ((alHeight + 3) / 4) * alBlockSize;
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// CONSTRUCTORS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

cBitmapLoaderDevilDDS::cBitmapLoaderDevilDDS() : iBitmapLoaderDevil()
{
    AddSupportedExtension("dds");
}

cBitmapLoaderDevilDDS::~cBitmapLoaderDevilDDS()
{

}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PUBLIC METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

cBitmap *cBitmapLoaderDevilDDS::LoadBitmap(const tWString& asFile, tBitmapLoadFlag aFlags, int alMipMapsToSkip)
{
    //DevIL decompresses all mipmaps even when only the compressed data is wanted, so skip it if possible
    if((aFlags & eBitmapLoadFlag_ForceNoCompression) == 0)
    {
        cBitmap *pDirectBitmap = LoadCompressedDirect(asFile, alMipMapsToSkip);
        if(pDirectBitmap)
        {
            return pDirectBitmap;
        }
    }

    Initialize();

    //create image id
    unsigned int lImageId;
    ilGenImages(1, &lImageId);

    //Bind image
    ilBindImage(lImageId);

    //Make sure compressed data is kept
    ilSetInteger(IL_KEEP_DXTC_DATA, IL_TRUE);

    //Try and load the file.
    if(LoadDevilImageW(asFile) == false)
    {
        ilDeleteImages(1, &lImageId);
        return NULL;
    }

    cBitmap *pBitmap = hplNew(cBitmap, () );

    ////////////////////////////////////////
    //Get main image properties
    int lNumOfImages = ilGetInteger(IL_NUM_IMAGES) + 1; //Returns number of images - 1, so need to add 1
    int lNumOfMipMaps = ilGetInteger(IL_NUM_MIPMAPS) + 1; //We count first image as mimap too, so add 1
    int lCubeFlags = ilGetInteger(IL_IMAGE_CUBEFLAGS);
    bool useFacesInsteadOfImages = false;

    if (lCubeFlags != 0 && lNumOfImages != 6)
    {
        lNumOfImages = ilGetInteger(IL_NUM_FACES) + 1;
        if (lNumOfImages > 1)
        {
            useFacesInsteadOfImages = true;
        }
        else
        {
            lNumOfImages = 6;
        }
    }

    //No need to setup if only one image and mipmap, data is already setup for that.
    if(lNumOfImages > 1 || lNumOfMipMaps > 1)
    {
        pBitmap->SetUpData(lNumOfImages, lNumOfMipMaps);
    }

    //Fet the size of image,
    cVector3l vSize;
    vSize.x = ilGetInteger(IL_IMAGE_WIDTH);
    vSize.y = ilGetInteger(IL_IMAGE_HEIGHT);
    vSize.z = ilGetInteger(IL_IMAGE_DEPTH);
    pBitmap->SetSize(vSize);

    //Det properties on the pixel data
    int lBytesPerPixel = ilGetInteger(IL_IMAGE_BYTES_PER_PIXEL);
    ePixelFormat pixelFormat = DevilPixelFormatToHPL(ilGetInteger(IL_IMAGE_FORMAT));

    //Get the compression format used (if any)
    int lDXTFormat = ilGetInteger( IL_DXTC_DATA_FORMAT );

    /*Log("Image: %s\n",cString::To8Char(asFile).c_str());
    Log(" Number of mipmaps: %d\n",lNumOfMipMaps);
    Log(" Number of image: %d\n",lNumOfImages);
    Log(" Compression: %d\n",lDXTFormat != IL_DXT_NO_COMP);*/

    //////////////////////////////////////////////////
    // Load compressed image
    if(lDXTFormat != IL_DXT_NO_COMP && (aFlags & eBitmapLoadFlag_ForceNoCompression) == 0)
    {
        ePixelFormat compressedPixelFormat = GetPixelFormatFromILDXT(lDXTFormat);
        pBitmap->SetBytesPerPixel(lBytesPerPixel);
        pBitmap->SetIsCompressed(true);
        pBitmap->SetPixelFormat(compressedPixelFormat);

        for(int image = 0; image < lNumOfImages; ++image)
            for(int mip = 0; mip < lNumOfMipMaps; ++mip)
            {
                if(lNumOfImages > 1 || lNumOfMipMaps > 1)
                {
                    ilBindImage(lImageId); // For some reason this is needed....
                    if (lNumOfImages > 1)
                    {
                        if (useFacesInsteadOfImages)
                        {
                            ilActiveFace(image);
                        }
                        else
                        {
                            ilActiveImage(image);
                        }
                    }
                    if(lNumOfMipMaps > 1)
                    {
                        ilActiveMipmap(mip);
                    }
                }

                cBitmapData *pImage = pBitmap->GetData(image, mip);

                int lSize = ilGetDXTCData(NULL, 0, lDXTFormat);
                pImage->mlSize = lSize;
                pImage->mpData = hplNewArray(unsigned char, lSize);

                ilGetDXTCData(pImage->mpData, lSize, lDXTFormat);

                //int format = ilGetInteger( IL_DXTC_DATA_FORMAT );
                //Log("  %d bounds: %dx%d size: %d\n",mip,ilGetInteger(IL_IMAGE_WIDTH),ilGetInteger(IL_IMAGE_HEIGHT),lSize);

            }
    }
    //////////////////////////////////////////////////
    // Load uncompressed image
    else
    {
        pBitmap->SetBytesPerPixel(lBytesPerPixel);
        pBitmap->SetIsCompressed(false);
        pBitmap->SetPixelFormat(pixelFormat);

        for(int image = 0; image < lNumOfImages; ++image)
            for(int mip = 0; mip < lNumOfMipMaps; ++mip)
            {
                if(lNumOfImages > 1 || lNumOfMipMaps > 1)
                {
                    ilBindImage(lImageId); // For some reason this is needed....
                    if (lNumOfImages > 1)
                    {
                        if (useFacesInsteadOfImages)
                        {
                            ilActiveFace(image);
                        }
                        else
                        {
                            ilActiveImage(image);
                        }
                    }
                    if (lNumOfMipMaps > 1)
                    {
                        ilActiveMipmap(mip);
                    }
                }

                cBitmapData *pImage = pBitmap->GetData(image, mip);
                int lSize = ilGetInteger(IL_IMAGE_SIZE_OF_DATA);
                pImage->SetData(ilGetData(), lSize);
            }
    }


    ilDeleteImages(1, &lImageId);

    return pBitmap;
}

//-----------------------------------------------------------------------


//////////////////////////////////////////////////////////////////////////
// PRIVATE METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

/**
 * Reads a normal 2D texture in DXT1, DXT3 or DXT5 format without DevIL.
 * Returns NULL for all other files (and broken ones), these are left to DevIL.
 */
cBitmap *cBitmapLoaderDevilDDS::LoadCompressedDirect(const tWString& asFile, int alMipMapsToSkip)
{
    FILE *pFile = cPlatform::OpenFile(asFile, _W("rb"));
    if(pFile == NULL)
    {
        return NULL;
    }

    ////////////////////////////////////////
    //Read and check the header
    unsigned char vHeader[kDDSHeaderSize];
    if(fread(vHeader, 1, kDDSHeaderSize, pFile) != (size_t)kDDSHeaderSize ||
            memcmp(vHeader, "DDS ", 4) != 0 ||
            GetDDSHeaderValue(vHeader, kDDSOffset_Size) != 124 ||
            GetDDSHeaderValue(vHeader, kDDSOffset_FormatSize) != 32 ||
            (GetDDSHeaderValue(vHeader, kDDSOffset_FormatFlags) & kDDSFormatFlag_FourCC) == 0)
    {
        fclose(pFile);
        return NULL;
    }

    ePixelFormat pixelFormat = ePixelFormat_Unknown;
    int lBlockSize = 16;
    if(memcmp(vHeader + kDDSOffset_FourCC, "DXT1", 4) == 0)
    {
        pixelFormat = ePixelFormat_DXT1;
        lBlockSize = 8;
    }
    else if(memcmp(vHeader + kDDSOffset_FourCC, "DXT3", 4) == 0)
    {
        pixelFormat = ePixelFormat_DXT3;
    }
    else if(memcmp(vHeader + kDDSOffset_FourCC, "DXT5", 4) == 0)
    {
        pixelFormat = ePixelFormat_DXT5;
    }

    unsigned int lFlags = GetDDSHeaderValue(vHeader, kDDSOffset_Flags);
    unsigned int lFileWidth = GetDDSHeaderValue(vHeader, kDDSOffset_Width);
    unsigned int lFileHeight = GetDDSHeaderValue(vHeader, kDDSOffset_Height);
    if(    pixelFormat == ePixelFormat_Unknown ||
            lFileWidth < 1 || lFileWidth > (unsigned int)kDDSMaxSize ||
            lFileHeight < 1 || lFileHeight > (unsigned int)kDDSMaxSize ||
            GetDDSHeaderValue(vHeader, kDDSOffset_Depth) > 1 ||
            (GetDDSHeaderValue(vHeader, kDDSOffset_Caps2) & (kDDSCaps2_CubeMap | kDDSCaps2_Volume)) != 0)
    {
        fclose(pFile);
        return NULL;
    }
    int lWidth = (int)lFileWidth;
    int lHeight = (int)lFileHeight;

    //DevIL trusts the data size in the header, so let it have the files where that is something unusual
    unsigned int lLinearSize = GetDDSHeaderValue(vHeader, kDDSOffset_LinearSize);
    if(    (lFlags & (kDDSFlag_LinearSize | kDDSFlag_Pitch)) != 0 && lLinearSize != 0 &&
            ((lFlags & kDDSFlag_LinearSize) == 0 || lLinearSize != (unsigned int)GetDXTDataSize(lWidth, lHeight, lBlockSize)))
    {
        fclose(pFile);
        return NULL;
    }

    ////////////////////////////////////////
    //Get the number of mipmaps, a full chain ends with 1x1
    int lMaxMipMaps = 1;
    while((lWidth >> lMaxMipMaps) > 0 || (lHeight >> lMaxMipMaps) > 0)
    {
        ++lMaxMipMaps;
    }

    unsigned int lFileMipMaps = 1;
    if((lFlags & kDDSFlag_MipMapCount) != 0 && GetDDSHeaderValue(vHeader, kDDSOffset_MipMapCount) > 0)
    {
        lFileMipMaps = GetDDSHeaderValue(vHeader, kDDSOffset_MipMapCount);
    }
    if(lFileMipMaps > (unsigned int)lMaxMipMaps)
    {
        fclose(pFile);
        return NULL;
    }
    int lNumOfMipMaps = (int)lFileMipMaps;

    ////////////////////////////////////////
    //Skip the same mipmaps as cSDLTexture::CreateTexture does
    int lFirstMipMap = alMipMapsToSkip > 0 ? alMipMapsToSkip : 0;
    if(lFirstMipMap > lNumOfMipMaps - 1)
    {
        lFirstMipMap = lNumOfMipMaps - 1;
    }

    //Fits in 32 bits, as the size is limited above
    int lTotalSize = 0;
    int lSkipSize = 0;
    for(int mip = 0; mip < lNumOfMipMaps; ++mip)
    {
        int lMipWidth = (lWidth >> mip) > 0 ? (lWidth >> mip) : 1;
        int lMipHeight = (lHeight >> mip) > 0 ? (lHeight >> mip) : 1;
        if(mip == lFirstMipMap)
        {
            lSkipSize = lTotalSize;
        }
        lTotalSize += GetDXTDataSize(lMipWidth, lMipHeight, lBlockSize);
    }

    //Check that everything is there before allocating memory for it
    if(    fseek(pFile, 0, SEEK_END) != 0 || ftell(pFile) < (long)(kDDSHeaderSize + lTotalSize) ||
            fseek(pFile, (long)(kDDSHeaderSize + lSkipSize), SEEK_SET) != 0)
    {
        fclose(pFile);
        return NULL;
    }

    ////////////////////////////////////////
    //Read the mipmaps
    cBitmap *pBitmap = hplNew(cBitmap, () );
    pBitmap->SetUpData(1, lNumOfMipMaps);
    pBitmap->SetSize(cVector3l(lWidth, lHeight, 1));
    pBitmap->SetBytesPerPixel(4); //Same as DevIL gives for DXT
    pBitmap->SetIsCompressed(true);
    pBitmap->SetPixelFormat(pixelFormat);

    for(int mip = lFirstMipMap; mip < lNumOfMipMaps; ++mip)
    {
        int lMipWidth = (lWidth >> mip) > 0 ? (lWidth >> mip) : 1;
        int lMipHeight = (lHeight >> mip) > 0 ? (lHeight >> mip) : 1;

        cBitmapData *pImage = pBitmap->GetData(0, mip);
        pImage->mlSize = GetDXTDataSize(lMipWidth, lMipHeight, lBlockSize);
        pImage->mpData = hplNewArray(unsigned char, pImage->mlSize);

        if(fread(pImage->mpData, 1, (size_t)pImage->mlSize, pFile) != (size_t)pImage->mlSize)
        {
            hplDelete(pBitmap);
            fclose(pFile);
            return NULL;
        }
    }

    fclose(pFile);

    return pBitmap;
}

//-----------------------------------------------------------------------

ePixelFormat cBitmapLoaderDevilDDS::GetPixelFormatFromILDXT(int alDxtFormat)
{
    switch(alDxtFormat)
    {
    case IL_DXT1:
        return ePixelFormat_DXT1;
    case IL_DXT3:
        return ePixelFormat_DXT3;
    case IL_DXT5:
        return ePixelFormat_DXT5;
    }

    return ePixelFormat_Unknown;
}

//-----------------------------------------------------------------------
}
