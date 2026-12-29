#ifndef HPL_BITMAP_FORMATS_H
#define HPL_BITMAP_FORMATS_H

#include "graphics/GraphicsTypes.h"
#include "system/SystemTypes.h"

#include <cstdio>

namespace hpl
{

class cBitmap;

//Largest width and height that is loaded
static const int kBitmapMaxSize = 16384;

//////////////////////////////////////////////////////
// Loading, from a whole file in memory. Return NULL if the file is broken or not supported.
// Greyscale images get the format ePixelFormat_Alpha, the materials depend on that.

/**
 * Finds out the format from the contents, so a file with the wrong extension works too.
 */
cBitmap *LoadBitmapFromMemory(const unsigned char *apData, int alSize);

cBitmap *LoadBitmapTGA(const unsigned char *apData, int alSize);
cBitmap *LoadBitmapBMP(const unsigned char *apData, int alSize);
cBitmap *LoadBitmapJPG(const unsigned char *apData, int alSize);
cBitmap *LoadBitmapPNG(const unsigned char *apData, int alSize);

/**
 * Reads all of a file. Returns false if it is empty or could not be read.
 */
bool ReadBitmapFile(FILE *apFile, std::vector<unsigned char>& avData);

//////////////////////////////////////////////////////
// Saving. The first row in the bitmap is the bottom one, as in the frame buffer.

bool SaveBitmapTGA(cBitmap *apBitmap, FILE *apFile);
bool SaveBitmapBMP(cBitmap *apBitmap, FILE *apFile);
bool SaveBitmapJPG(cBitmap *apBitmap, FILE *apFile);
bool SaveBitmapPNG(cBitmap *apBitmap, FILE *apFile);

/**
 * True if GetBitmapRow can read the bitmap
 */
bool CanGetBitmapRow(cBitmap *apBitmap);

/**
 * Converts a row to 3 bytes per pixel, RGB or BGR
 */
void GetBitmapRow(cBitmap *apBitmap, int alRow, unsigned char *apDest, bool abBGR);

};
#endif // HPL_BITMAP_FORMATS_H
