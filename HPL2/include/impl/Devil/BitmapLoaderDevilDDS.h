#ifndef HPL_BITMAP_LOADER_DEVIL_DDS_H
#define HPL_BITMAP_LOADER_DEVIL_DDS_H

#include "impl/Devil/BitmapLoaderDevil.h"

namespace hpl
{

class cBitmapLoaderDevilDDS : public iBitmapLoaderDevil
{
public:
    cBitmapLoaderDevilDDS();
    ~cBitmapLoaderDevilDDS();

    cBitmap *LoadBitmap(const tWString& asFile, tBitmapLoadFlag aFlags, int alMipMapsToSkip);


protected:
    cBitmap *LoadCompressedDirect(const tWString& asFile, int alMipMapsToSkip);
    ePixelFormat GetPixelFormatFromILDXT(int alDxtFormat);
};

};
#endif // HPL_BITMAP_LOADER_DEVIL_DDS_H
