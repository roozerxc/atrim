//Before all other headers, png.h includes setjmp.h
#include <png.h>

#include "impl/Bitmap/BitmapFormats.h"

#include "graphics/Bitmap.h"
#include "system/LowLevelSystem.h"

#include <cstring>

//The functions that call setjmp have no objects with destructors, and everything that is needed
//after an error is in a struct that the caller owns.

namespace hpl
{

//////////////////////////////////////////////////////////////////////////
// ERRORS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

static void OnPNGError(png_structp apPng, png_const_charp asMessage)
{
    longjmp(png_jmpbuf(apPng), 1);
}

static void OnPNGWarning(png_structp apPng, png_const_charp asMessage)
{
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// LOADING
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

struct cPNGReader
{
    png_structp mpPng;
    png_infop mpInfo;
    const unsigned char *mpData;
    size_t mlSize;
    size_t mlPos;
    cBitmap *mpBitmap;
    png_bytep *mpRows;
};

//-----------------------------------------------------------------------

static void ReadPNGData(png_structp apPng, png_bytep apDest, png_size_t alSize)
{
    cPNGReader *pReader = (cPNGReader *)png_get_io_ptr(apPng);
    if(alSize > pReader->mlSize - pReader->mlPos)
    {
        png_error(apPng, "The file is too short");
    }
    memcpy(apDest, pReader->mpData + pReader->mlPos, alSize);
    pReader->mlPos += alSize;
}

//-----------------------------------------------------------------------

static bool ReadPNG(cPNGReader *apReader)
{
    png_structp pPng = apReader->mpPng;
    png_infop pInfo = apReader->mpInfo;

    if(setjmp(png_jmpbuf(pPng)))
    {
        return false;
    }

    png_set_read_fn(pPng, apReader, ReadPNGData);
    png_read_info(pPng, pInfo);

    int lWidth = (int)png_get_image_width(pPng, pInfo);
    int lHeight = (int)png_get_image_height(pPng, pInfo);
    int lColorType = png_get_color_type(pPng, pInfo);
    if(lWidth < 1 || lWidth > kBitmapMaxSize || lHeight < 1 || lHeight > kBitmapMaxSize)
    {
        return false;
    }

    ////////////////////////////////////////
    //Convert everything to 8 bit greyscale, RGB or RGBA
    if(png_get_bit_depth(pPng, pInfo) == 16)
    {
        png_set_strip_16(pPng);
    }
    if(lColorType == PNG_COLOR_TYPE_PALETTE)
    {
        png_set_palette_to_rgb(pPng);
    }
    if(lColorType == PNG_COLOR_TYPE_GRAY)
    {
        png_set_expand_gray_1_2_4_to_8(pPng);
    }

    bool bTransparentColor = png_get_valid(pPng, pInfo, PNG_INFO_tRNS) != 0;
    if(bTransparentColor)
    {
        png_set_tRNS_to_alpha(pPng);
    }
    if(lColorType == PNG_COLOR_TYPE_GRAY_ALPHA || (lColorType == PNG_COLOR_TYPE_GRAY && bTransparentColor))
    {
        png_set_gray_to_rgb(pPng);
    }

    double fFileGamma = 0;
    if(png_get_gAMA(pPng, pInfo, &fFileGamma))
    {
        png_set_gamma(pPng, 2.2, fFileGamma);
    }

    png_set_interlace_handling(pPng);
    png_read_update_info(pPng, pInfo);

    ////////////////////////////////////////
    //Create the bitmap
    int lChannels = png_get_channels(pPng, pInfo);
    ePixelFormat pixelFormat = ePixelFormat_Unknown;
    switch(lChannels)
    {
    case 1:
        pixelFormat = ePixelFormat_Alpha;
        break;
    case 3:
        pixelFormat = ePixelFormat_RGB;
        break;
    case 4:
        pixelFormat = ePixelFormat_RGBA;
        break;
    default:
        return false;
    }
    if(png_get_rowbytes(pPng, pInfo) != (size_t)lWidth * lChannels)
    {
        return false;
    }

    apReader->mpBitmap = hplNew(cBitmap, () );
    apReader->mpBitmap->CreateData(cVector3l(lWidth, lHeight, 1), pixelFormat, 0, 0);

    ////////////////////////////////////////
    //Read all rows, interlaced files need all of them at once
    apReader->mpRows = hplNewArray(png_bytep, lHeight);
    for(int y = 0; y < lHeight; ++y)
    {
        apReader->mpRows[y] = apReader->mpBitmap->GetData(0, 0)->mpData + (size_t)y * lWidth * lChannels;
    }
    png_read_image(pPng, apReader->mpRows);

    return true;
}

//-----------------------------------------------------------------------

cBitmap *LoadBitmapPNG(const unsigned char *apData, int alSize)
{
    cPNGReader reader;
    memset(&reader, 0, sizeof(reader));
    reader.mpData = apData;
    reader.mlSize = (size_t)alSize;

    reader.mpPng = png_create_read_struct(PNG_LIBPNG_VER_STRING, NULL, OnPNGError, OnPNGWarning);
    if(reader.mpPng == NULL)
    {
        return NULL;
    }
    reader.mpInfo = png_create_info_struct(reader.mpPng);

    bool bOk = reader.mpInfo != NULL && ReadPNG(&reader);
    png_destroy_read_struct(&reader.mpPng, &reader.mpInfo, NULL);

    if(reader.mpRows)
    {
        hplDeleteArray(reader.mpRows);
    }
    if(bOk == false && reader.mpBitmap)
    {
        hplDelete(reader.mpBitmap);
        reader.mpBitmap = NULL;
    }
    return reader.mpBitmap;
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// SAVING
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

static void WritePNGData(png_structp apPng, png_bytep apSrc, png_size_t alSize)
{
    if(fwrite(apSrc, 1, alSize, (FILE *)png_get_io_ptr(apPng)) != alSize)
    {
        png_error(apPng, "Could not write to the file");
    }
}

static void FlushPNGData(png_structp apPng)
{
}

//-----------------------------------------------------------------------

static bool WritePNG(png_structp apPng, png_infop apInfo, cBitmap *apBitmap, FILE *apFile, unsigned char *apRow)
{
    if(setjmp(png_jmpbuf(apPng)))
    {
        return false;
    }

    png_set_write_fn(apPng, apFile, WritePNGData, FlushPNGData);
    png_set_IHDR(    apPng, apInfo, (png_uint_32)apBitmap->GetWidth(), (png_uint_32)apBitmap->GetHeight(), 8,
                    PNG_COLOR_TYPE_RGB, PNG_INTERLACE_NONE, PNG_COMPRESSION_TYPE_BASE, PNG_FILTER_TYPE_BASE);
    png_write_info(apPng, apInfo);

    //The bottom row is first in the bitmap
    for(int y = apBitmap->GetHeight() - 1; y >= 0; --y)
    {
        GetBitmapRow(apBitmap, y, apRow, false);
        png_write_row(apPng, apRow);
    }

    png_write_end(apPng, apInfo);
    return true;
}

//-----------------------------------------------------------------------

bool SaveBitmapPNG(cBitmap *apBitmap, FILE *apFile)
{
    std::vector<unsigned char> vRow((size_t)apBitmap->GetWidth() * 3);

    png_structp pPng = png_create_write_struct(PNG_LIBPNG_VER_STRING, NULL, OnPNGError, OnPNGWarning);
    if(pPng == NULL)
    {
        return false;
    }
    png_infop pInfo = png_create_info_struct(pPng);

    bool bOk = pInfo != NULL && WritePNG(pPng, pInfo, apBitmap, apFile, &vRow[0]);
    png_destroy_write_struct(&pPng, &pInfo);
    return bOk;
}

//-----------------------------------------------------------------------
}
