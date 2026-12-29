#ifndef HPL_BITMAP_LOADER_MISC_H
#define HPL_BITMAP_LOADER_MISC_H

#include "resources/BitmapLoader.h"

namespace hpl
{

/**
 * Loads and saves jpg, png, tga and bmp files.
 */
class cBitmapLoaderMisc : public iBitmapLoader
{
public:
    cBitmapLoaderMisc();
    ~cBitmapLoaderMisc();

    cBitmap *LoadBitmap(const tWString& asFile, tBitmapLoadFlag aFlags, int alMipMapsToSkip);
    bool SaveBitmap(cBitmap* apBitmap, const tWString& asFile, tBitmapSaveFlag aFlags);
};

};
#endif // HPL_BITMAP_LOADER_MISC_H
