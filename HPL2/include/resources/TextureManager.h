#ifndef HPL_TEXTURE_MANAGER_H
#define HPL_TEXTURE_MANAGER_H

#include "resources/ResourceManager.h"
#include "graphics/Texture.h"

namespace hpl
{

class cGraphics;
class cResources;
class iTexture;
class cBitmapLoaderHandler;
class cBitmap;

//------------------------------------------------------

typedef std::map<tString, iTexture *> tTextureAttenuationMap;
typedef std::map<tString, iTexture *>::iterator tTextureAttenuationMapIt;

//------------------------------------------------------

class cTextureManager : public iResourceManager
{
public:
    cTextureManager(cGraphics* apGraphics, cResources *apResources);
    ~cTextureManager();

    iTexture *Create1D(    const tString& asName, bool abUseMipMaps, eTextureUsage aUsage = eTextureUsage_Normal,
                           unsigned int alTextureSizeLevel = 0);

    iTexture *Create2D(    const tString& asName, bool abUseMipMaps, eTextureType aType = eTextureType_2D,
                           eTextureUsage aUsage = eTextureUsage_Normal, unsigned int alTextureSizeLevel = 0);

    iTexture *Create3D(    const tString& asName, bool abUseMipMaps, eTextureUsage aUsage = eTextureUsage_Normal,
                           unsigned int alTextureSizeLevel = 0);

    iTexture *CreateFlattened3D(	const tString& asName, bool abUseMipMaps, eTextureUsage aUsage = eTextureUsage_Normal,
                                    unsigned int alTextureSizeLevel = 0);

    /**
     * Creates an animated texture. The name must be [name]01.[ext]. And then the textures in the animation must
     * be named [name]01.[ext], [name]02.[ext], etc
     */
    iTexture *CreateAnim(    const tString& asFirstFrameName, bool abUseMipMaps, eTextureType aType,
                             eTextureUsage aUsage = eTextureUsage_Normal,
                             unsigned int alTextureSizeLevel = 0);

    iTexture *CreateCubeMap(const tString& asName, bool abUseMipMaps, eTextureUsage aUsage = eTextureUsage_Normal,
                            unsigned int alTextureSizeLevel = 0);


    /**
     * Returns the placeholder texture shown in place of 2D textures that can't be found,
     * so a missing file shows up in-game instead of the object silently disappearing.
     * The image is built into the engine, so it can never be missing itself.
     * Increases the user count like the Create functions, release it with Destroy().
     */
    iTexture *CreateMissingTexture();
    /**
     * Small black texture used as diffuse by the missing material placeholder, so lights add
     * nothing and only its illumination (the missing texture) shows: solid and fullbright.
     * Increases the user count, release it with Destroy().
     */
    iTexture *CreateMissingTextureBlack();
    /**
     * Separate instance of the missing texture, only used by the missing material placeholder.
     * It is never returned by Create2D() and friends, so nothing else (gobos, GUI, scripts)
     * can change its settings. Increases the user count, release it with Destroy().
     */
    iTexture *CreateMissingPlaceholderTexture();
    bool IsMissingTexture(iTexture *apTexture);

    void Destroy(iResourceBase* apResource);
    void Unload(iResourceBase* apResource);

    void Update(double adFixedDelta);

    int GetMemoryUsage()
    {
        return mlMemoryUsage;
    }

private:
    iTexture *CreateSimpleTexture(const tString& asName, bool abUseMipMaps,
                                  eTextureUsage aUsage, eTextureType aType,
                                  unsigned int alTextureSizeLevel,
                                  bool isFlattened3D = false);

    iTexture *FindTexture2D(const tString &asName, tWString &asFilePath);

    cBitmap *CreateMissingTextureBitmap();
    iTexture *CreateMissingTextureInstance(const wchar_t* asFakePath, const tString& asName, bool abWarn);

    tTextureAttenuationMap m_mapAttenuationTextures;

    tStringVec mvCubeSideSuffixes;

    int mlMemoryUsage;

    cGraphics *mpGraphics;
    cResources *mpResources;
    cBitmapLoaderHandler *mpBitmapLoaderHandler;
};

};
#endif // HPL_TEXTURE_MANAGER_H
