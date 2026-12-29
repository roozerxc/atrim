#ifndef HPL_BITMAP_LOADER_DDS_H
#define HPL_BITMAP_LOADER_DDS_H

#include "resources/BitmapLoader.h"

namespace hpl
{

class cBitmapLoaderDDS : public iBitmapLoader
{
public:
    cBitmapLoaderDDS();
    ~cBitmapLoaderDDS();

    cBitmap *LoadBitmap(const tWString& asFile, tBitmapLoadFlag aFlags, int alMipMapsToSkip);
    bool SaveBitmap(cBitmap* apBitmap, const tWString& asFile, tBitmapSaveFlag aFlags);
};

};
#endif // HPL_BITMAP_LOADER_DDS_H
