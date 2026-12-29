#ifndef HPL_BITMAP_LOADER_H
#define HPL_BITMAP_LOADER_H

#include "resources/ResourceLoader.h"

#include "math/MathTypes.h"
#include "graphics/GraphicsTypes.h"
#include "resources/ResourcesTypes.h"

namespace hpl
{

class iLowLevelGraphics;
class cBitmap;

class iBitmapLoader : public iResourceLoader
{
    friend class cBitmapLoaderHandler;
public:
    virtual ~iBitmapLoader() {}

    /**
     * alMipMapsToSkip: number of the largest mipmaps that will not be used (the texture size level).
     * A loader may leave these empty (NULL data) to save time and memory. The size and number of
     * mipmaps are still those of the whole image, and the smallest mipmap is always loaded.
     */
    virtual cBitmap *LoadBitmap(const tWString& asFile, tBitmapLoadFlag aFlags, int alMipMapsToSkip) = 0;
    virtual bool SaveBitmap(cBitmap* apBitmap, const tWString& asFile, tBitmapLoadFlag aFlags) = 0;

protected:
    iLowLevelGraphics *mpLowLevelGraphics;
};

};
#endif // HPL_BITMAP_LOADER_H
