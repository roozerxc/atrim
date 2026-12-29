#include "impl/Bitmap/BitmapFormats.h"

#include "graphics/Bitmap.h"
#include "system/LowLevelSystem.h"

#include <csetjmp>
#include <cstring>

#include <jpeglib.h>

//The functions that call setjmp have no objects with destructors, and everything that is needed
//after an error is in a struct that the caller owns.

namespace hpl
{

//////////////////////////////////////////////////////////////////////////
// ERRORS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

struct cJPGError
{
    jpeg_error_mgr mManager; //Must be first, libjpeg only knows about this
    jmp_buf mJump;
};

//-----------------------------------------------------------------------

//libjpeg would exit the program here
static void OnJPGError(j_common_ptr apInfo)
{
    cJPGError *pError = (cJPGError *)apInfo->err;
    longjmp(pError->mJump, 1);
}

static void OnJPGMessage(j_common_ptr apInfo)
{
}

//-----------------------------------------------------------------------

static jpeg_error_mgr *SetUpJPGError(cJPGError *apError)
{
    jpeg_error_mgr *pManager = jpeg_std_error(&apError->mManager);
    pManager->error_exit = OnJPGError;
    pManager->output_message = OnJPGMessage;
    return pManager;
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// LOADING
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

struct cJPGReader
{
    jpeg_decompress_struct mInfo;
    cJPGError mError;
    cBitmap *mpBitmap;
};

//-----------------------------------------------------------------------

static bool ReadJPG(cJPGReader *apReader, const unsigned char *apData, int alSize)
{
    if(setjmp(apReader->mError.mJump) != 0)
    {
        return false;
    }

    jpeg_decompress_struct *pInfo = &apReader->mInfo;

    jpeg_create_decompress(pInfo);
    jpeg_mem_src(pInfo, (unsigned char *)apData, (size_t)alSize);
    jpeg_read_header(pInfo, TRUE);

    if(pInfo->image_width > (JDIMENSION)kBitmapMaxSize || pInfo->image_height > (JDIMENSION)kBitmapMaxSize)
    {
        return false;
    }

    jpeg_start_decompress(pInfo);

    ePixelFormat pixelFormat = ePixelFormat_Unknown;
    switch(pInfo->output_components)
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

    apReader->mpBitmap = hplNew(cBitmap, () );
    apReader->mpBitmap->CreateData(cVector3l((int)pInfo->output_width, (int)pInfo->output_height, 1), pixelFormat, 0, 0);

    unsigned char *pPixels = apReader->mpBitmap->GetData(0, 0)->mpData;
    size_t lRowSize = (size_t)pInfo->output_width * pInfo->output_components;
    while(pInfo->output_scanline < pInfo->output_height)
    {
        JSAMPROW pRow = pPixels + lRowSize * pInfo->output_scanline;
        jpeg_read_scanlines(pInfo, &pRow, 1);
    }

    jpeg_finish_decompress(pInfo);
    return true;
}

//-----------------------------------------------------------------------

cBitmap *LoadBitmapJPG(const unsigned char *apData, int alSize)
{
    cJPGReader reader;
    memset(&reader, 0, sizeof(reader));
    reader.mInfo.err = SetUpJPGError(&reader.mError);

    bool bOk = ReadJPG(&reader, apData, alSize);
    jpeg_destroy_decompress(&reader.mInfo);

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

static const int kJPGQuality = 99;
static const int kJPGWriteBufferSize = 4096;

struct cJPGWriter
{
    jpeg_destination_mgr mDestination; //Must be first, libjpeg only knows about this
    jpeg_compress_struct mInfo;
    cJPGError mError;
    FILE *mpFile;
    bool mbWriteOk;
    unsigned char mvBuffer[kJPGWriteBufferSize];
};

//-----------------------------------------------------------------------

static void InitJPGDestination(j_compress_ptr apInfo)
{
    cJPGWriter *pWriter = (cJPGWriter *)apInfo->dest;
    pWriter->mDestination.next_output_byte = pWriter->mvBuffer;
    pWriter->mDestination.free_in_buffer = kJPGWriteBufferSize;
}

//Called when all of the buffer is used, free_in_buffer is not up to date then
static boolean EmptyJPGBuffer(j_compress_ptr apInfo)
{
    cJPGWriter *pWriter = (cJPGWriter *)apInfo->dest;
    if(fwrite(pWriter->mvBuffer, 1, kJPGWriteBufferSize, pWriter->mpFile) != (size_t)kJPGWriteBufferSize)
    {
        pWriter->mbWriteOk = false;
    }
    InitJPGDestination(apInfo);
    return TRUE;
}

static void FinishJPGDestination(j_compress_ptr apInfo)
{
    cJPGWriter *pWriter = (cJPGWriter *)apInfo->dest;
    size_t lSize = kJPGWriteBufferSize - pWriter->mDestination.free_in_buffer;
    if(fwrite(pWriter->mvBuffer, 1, lSize, pWriter->mpFile) != lSize)
    {
        pWriter->mbWriteOk = false;
    }
}

//-----------------------------------------------------------------------

static bool WriteJPG(cJPGWriter *apWriter, cBitmap *apBitmap, unsigned char *apRow)
{
    if(setjmp(apWriter->mError.mJump) != 0)
    {
        return false;
    }

    jpeg_compress_struct *pInfo = &apWriter->mInfo;

    jpeg_create_compress(pInfo);
    pInfo->dest = &apWriter->mDestination;
    pInfo->image_width = (JDIMENSION)apBitmap->GetWidth();
    pInfo->image_height = (JDIMENSION)apBitmap->GetHeight();
    pInfo->input_components = 3;
    pInfo->in_color_space = JCS_RGB;
    jpeg_set_defaults(pInfo);
    jpeg_set_quality(pInfo, kJPGQuality, TRUE);

    jpeg_start_compress(pInfo, TRUE);
    while(pInfo->next_scanline < pInfo->image_height)
    {
        //The bottom row is first in the bitmap
        GetBitmapRow(apBitmap, apBitmap->GetHeight() - 1 - (int)pInfo->next_scanline, apRow, false);

        JSAMPROW pRow = apRow;
        jpeg_write_scanlines(pInfo, &pRow, 1);
    }
    jpeg_finish_compress(pInfo);

    return apWriter->mbWriteOk;
}

//-----------------------------------------------------------------------

bool SaveBitmapJPG(cBitmap *apBitmap, FILE *apFile)
{
    std::vector<unsigned char> vRow((size_t)apBitmap->GetWidth() * 3);

    cJPGWriter writer;
    memset(&writer, 0, sizeof(writer));
    writer.mInfo.err = SetUpJPGError(&writer.mError);
    writer.mDestination.init_destination = InitJPGDestination;
    writer.mDestination.empty_output_buffer = EmptyJPGBuffer;
    writer.mDestination.term_destination = FinishJPGDestination;
    writer.mpFile = apFile;
    writer.mbWriteOk = true;

    bool bOk = WriteJPG(&writer, apBitmap, &vRow[0]);
    jpeg_destroy_compress(&writer.mInfo);
    return bOk;
}

//-----------------------------------------------------------------------
}
