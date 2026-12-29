#include "resources/TextureManager.h"
#include "system/String.h"
#include "graphics/Graphics.h"
#include "resources/Resources.h"
#include "graphics/Texture.h"
#include "graphics/LowLevelGraphics.h"
#include "resources/LowLevelResources.h"
#include "system/LowLevelSystem.h"
#include "system/LoadTimer.h"
#include "system/FrameProfiler.h"
#include "resources/FileSearcher.h"
#include "graphics/Bitmap.h"
#include "resources/BitmapLoaderHandler.h"
#include "resources/MissingTextureData.h"
#include "resources/UnevenTextureData.h"
#include <assert.h>
#include <vector>

namespace hpl
{

//-----------------------------------------------------------------------

//Highest alpha in the top loaded mip level of the first image, 0-1. Used by relief parallax (see
//iTexture::GetMaxAlpha). Returns 1 for formats it can't read, which keeps the old behaviour.
static float GetBitmapMaxAlpha(cBitmap *apBmp)
{
    if(apBmp == NULL || apBmp->GetNumOfImages() <= 0 || apBmp->GetNumOfMipMaps() <= 0)
    {
        return 1.0f;
    }

    //The largest mip levels are empty if the texture size level skips them
    cBitmapData *pData = apBmp->GetData(0, 0);
    for(int i = 1; i < apBmp->GetNumOfMipMaps() && pData->mpData == NULL; ++i)
    {
        pData = apBmp->GetData(0, i);
    }
    if(pData == NULL || pData->mpData == NULL || pData->mlSize <= 0)
    {
        return 1.0f;
    }

    const unsigned char *pBytes = pData->mpData;
    const int lSize = pData->mlSize;
    int lMax = 0;

    switch(apBmp->GetPixelFormat())
    {
    case ePixelFormat_Alpha: //Also greyscale images (DevIL luminance loads as alpha)
        for(int i = 0; i < lSize && lMax < 255; ++i)
        {
            if(pBytes[i] > lMax)
            {
                lMax = pBytes[i];
            }
        }
        break;

    case ePixelFormat_LuminanceAlpha:
        for(int i = 1; i < lSize && lMax < 255; i += 2)
        {
            if(pBytes[i] > lMax)
            {
                lMax = pBytes[i];
            }
        }
        break;

    case ePixelFormat_RGBA:
    case ePixelFormat_BGRA:
        for(int i = 3; i < lSize && lMax < 255; i += 4)
        {
            if(pBytes[i] > lMax)
            {
                lMax = pBytes[i];
            }
        }
        break;

    case ePixelFormat_DXT2:
    case ePixelFormat_DXT3:
        //16 byte blocks, alpha first: 16 explicit 4 bit values
        for(int lBlock = 0; lBlock + 16 <= lSize && lMax < 255; lBlock += 16)
        {
            for(int i = 0; i < 8; ++i)
            {
                int lLo = pBytes[lBlock + i] & 0x0F;
                int lHi = pBytes[lBlock + i] >> 4;
                int lA = (lLo > lHi ? lLo : lHi) * 17;
                if(lA > lMax)
                {
                    lMax = lA;
                }
            }
        }
        break;

    case ePixelFormat_DXT4:
    case ePixelFormat_DXT5:
        //16 byte blocks, alpha first: two 8 bit endpoints, then 16 3 bit indices
        for(int lBlock = 0; lBlock + 16 <= lSize && lMax < 255; lBlock += 16)
        {
            int lA0 = pBytes[lBlock + 0];
            int lA1 = pBytes[lBlock + 1];
            int lBlockMax = lA0 > lA1 ? lA0 : lA1;

            //With a0 <= a1 the block uses 6 interpolated values plus 0 and 255 (index 7).
            if(lA0 <= lA1)
            {
                unsigned int lBitsLo =  (unsigned int)pBytes[lBlock + 2]        | ((unsigned int)pBytes[lBlock + 3] << 8) |
                                       ((unsigned int)pBytes[lBlock + 4] << 16);
                unsigned int lBitsHi =  (unsigned int)pBytes[lBlock + 5]        | ((unsigned int)pBytes[lBlock + 6] << 8) |
                                       ((unsigned int)pBytes[lBlock + 7] << 16);
                for(int i = 0; i < 8; ++i)
                {
                    if(((lBitsLo >> (i * 3)) & 7) == 7 || ((lBitsHi >> (i * 3)) & 7) == 7)
                    {
                        lBlockMax = 255;
                        break;
                    }
                }
            }

            if(lBlockMax > lMax)
            {
                lMax = lBlockMax;
            }
        }
        break;

    default:
        return 1.0f;
    }

    return (float)lMax / 255.0f;
}


//////////////////////////////////////////////////////////////////////////
// CONSTRUCTORS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

cTextureManager::cTextureManager(cGraphics* apGraphics, cResources *apResources)
    : iResourceManager(apResources->GetFileSearcher(), apResources->GetLowLevel(),
                       apResources->GetLowLevelSystem())
{
    mpGraphics = apGraphics;
    mpResources = apResources;

    mpBitmapLoaderHandler = mpResources->GetBitmapLoaderHandler();

    mlMemoryUsage = 0;

    mvCubeSideSuffixes.push_back("_pos_x");
    mvCubeSideSuffixes.push_back("_neg_x");
    mvCubeSideSuffixes.push_back("_pos_y");
    mvCubeSideSuffixes.push_back("_neg_y");
    mvCubeSideSuffixes.push_back("_pos_z");
    mvCubeSideSuffixes.push_back("_neg_z");
}

cTextureManager::~cTextureManager()
{
    STLMapDeleteAll(m_mapAttenuationTextures);
    DestroyAll();
    Log(" Destroyed all textures\n");
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PUBLIC METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

iTexture *cTextureManager::Create1D(const tString& asName, bool abUseMipMaps,
                                    eTextureUsage aUsage, unsigned int alTextureSizeLevel)
{
    return CreateSimpleTexture(asName, abUseMipMaps, aUsage, eTextureType_1D, alTextureSizeLevel);
}

//-----------------------------------------------------------------------

iTexture *cTextureManager::Create2D(const tString& asName, bool abUseMipMaps, eTextureType aType,
                                    eTextureUsage aUsage, unsigned int alTextureSizeLevel)
{
    return CreateSimpleTexture(asName, abUseMipMaps, aUsage, aType, alTextureSizeLevel);
}

//-----------------------------------------------------------------------

iTexture *cTextureManager::Create3D(const tString& asName, bool abUseMipMaps, eTextureUsage aUsage,
                                    unsigned int alTextureSizeLevel)
{
    return CreateSimpleTexture(asName, abUseMipMaps, aUsage, eTextureType_3D, alTextureSizeLevel);
}

//-----------------------------------------------------------------------

iTexture *cTextureManager::CreateFlattened3D(const tString& asName, bool abUseMipMaps, eTextureUsage aUsage,
        unsigned int alTextureSizeLevel)
{
    return CreateSimpleTexture(asName, abUseMipMaps, aUsage, eTextureType_3D, alTextureSizeLevel, true);
}

//-----------------------------------------------------------------------

iTexture *cTextureManager::CreateAnim(const tString& asFirstFrameName, bool abUseMipMaps, eTextureType aType,
                                      eTextureUsage aUsage, unsigned int alTextureSizeLevel)
{
    cLoadTimerScope loadTimer(eLoadTimer_Texture);

    BeginLoad(asFirstFrameName);

    ///////////////////////////
    //Check the base name
    int lPos = cString::GetFirstStringPos(asFirstFrameName, "01");
    if(lPos < 0)
    {
        Error("First frame of animation '%s' must contain '01'!\n", asFirstFrameName.c_str());
        return NULL;
    }

    //Remove 01 in the string
    tString sSub1 = cString::Sub(asFirstFrameName, 0, lPos);
    tString sSub2 = cString::Sub(asFirstFrameName, lPos + 2);
    tString sBaseName = sSub1 + sSub2;

    if(sSub2.size() == 0 || sSub2[0] != '.')
    {
        Error("First frame of animation '%s' must contain '01' before extension!\n", asFirstFrameName.c_str());
        return NULL;
    }

    ///////////////////////////
    //Check if texture exists

    //Create a fake full path.
    tWString sFirstFramePath = mpFileSearcher->GetFilePath(asFirstFrameName);
    if(sFirstFramePath == _W(""))
    {
        Error("First frame of animation '%s' could not be found!\n", asFirstFrameName.c_str());
        cResources::ReportMissingFile("texture", asFirstFrameName);
        if(aType == eTextureType_2D)
        {
            return CreateMissingTexture();
        }
        return NULL;
    }
    tWString sFakeFullPath = cString::GetFilePathW(sFirstFramePath) + cString::To16Char(cString::GetFileName(sBaseName));

    iTexture* pTexture = static_cast<iTexture *>(GetResource(sFakeFullPath));

    ///////////////////////////
    //Check if texture exists
    if(pTexture == NULL)
    {
        tString sFileExt = cString::GetFileExt(sBaseName);
        tString sFileName = cString::SetFileExt(cString::GetFileName(sBaseName), "");

        tStringVec mvFileNames;

        tString sTest = sFileName + "01." + sFileExt;
        int lNum = 2;
        tWStringVec vPaths;

        while(true)
        {
            tWString sPath = mpFileSearcher->GetFilePath(sTest);

            if(sPath == _W(""))
            {
                break;
            }
            else
            {
                vPaths.push_back(sPath);
                if(lNum < 10)
                {
                    sTest = sFileName + "0" + cString::ToString(lNum) + "." + sFileExt;
                }
                else
                {
                    sTest = sFileName + cString::ToString(lNum) + "." + sFileExt;
                }

                ++lNum;
            }
        }

        if(vPaths.empty())
        {
            Error("No textures found for animation %s\n", sBaseName.c_str());
            EndLoad();
            return NULL;
        }

        std::vector<cBitmap *> vBitmaps;
        for(size_t i = 0; i < vPaths.size(); ++i)
        {
            cBitmap* pBmp = mpBitmapLoaderHandler->LoadBitmap(vPaths[i], 0, (int)alTextureSizeLevel);
            if(pBmp == NULL)
            {
                Error("Couldn't load bitmap '%s'!\n", cString::To8Char(vPaths[i]).c_str());

                for(int j = 0; j < (int)vBitmaps.size(); j++)
                {
                    hplDelete(vBitmaps[j]);
                }

                EndLoad();
                return NULL;
            }

            vBitmaps.push_back(pBmp);
        }

        //Frames that the card would draw in software are replaced by the uneven placeholder.
        for(size_t i = 0; i < vBitmaps.size() && NonPow2IsSlow(abUseMipMaps, aType); ++i)
        {
            if(IsPow2Size(vBitmaps[i]->GetSize()) == false)
            {
                WarnUnevenTexture(vPaths[i], vBitmaps[i]->GetSize());
                for(int j = 0; j < (int)vBitmaps.size(); j++)
                {
                    hplDelete(vBitmaps[j]);
                }
                pTexture = CreateUnevenTexture();
                EndLoad();
                return pTexture;
            }
        }

        //Create the animated texture
        pTexture = mpGraphics->GetLowLevel()->CreateTexture(sBaseName, aType, aUsage);
        pTexture->SetFullPath(sFakeFullPath);

        pTexture->SetSizeDownScaleLevel(alTextureSizeLevel);

        if(pTexture->CreateAnimFromBitmapVec(&vBitmaps) == false)
        {
            Error("Couldn't create animated texture '%s'!\n", sBaseName.c_str());
            hplDelete(pTexture);
            for(int j = 0; j < (int)vBitmaps.size(); j++)
            {
                hplDelete(vBitmaps[j]);
            }
            EndLoad();
            return NULL;
        }

        //Bitmaps no longer needed.
        for(int j = 0; j < (int)vBitmaps.size(); j++)
        {
            hplDelete(vBitmaps[j]);
        }

        mlMemoryUsage += pTexture->GetMemorySize();
        AddResource(pTexture);
    }

    if(pTexture)
    {
        pTexture->IncUserCount();
    }
    else
    {
        Error("Couldn't texture '%s'\n", asFirstFrameName.c_str());
    }

    EndLoad();
    return pTexture;
}

//-----------------------------------------------------------------------

iTexture *cTextureManager::CreateCubeMap(const tString& asPathName, bool abUseMipMaps,
        eTextureUsage aUsage,
        unsigned int alTextureSizeLevel)
{
    tString sExt = cString::ToLowerCase(cString::GetFileExt(asPathName));

    /////////////////////////////////////////////////////////
    // Load Cubemap from single file
    if(sExt == "dds")
    {
        return CreateSimpleTexture(asPathName, abUseMipMaps, aUsage, eTextureType_CubeMap, alTextureSizeLevel);
    }
    /////////////////////////////////////////////////////////
    // Load Cubemap from multiple files
    else
    {
        cLoadTimerScope loadTimer(eLoadTimer_Texture);

        tString sName = cString::SetFileExt(asPathName, "");

        tWString sFakeFullPath = cString::To16Char(sName);
        iTexture* pTexture = static_cast<iTexture *>(GetResource(sFakeFullPath));

        BeginLoad(asPathName);

        if(pTexture == NULL)
        {
            //See if files for all faces exist
            tWStringVec vPaths;
            tWString sPath = _W("");
            for(int i = 0; i < 6 ; i++)
            {
                tStringVec *apFileFormatsVec = mpBitmapLoaderHandler->GetSupportedTypes();
                for(tStringVecIt it = apFileFormatsVec->begin(); it != apFileFormatsVec->end(); ++it)
                {
                    tString sNewName = sName + mvCubeSideSuffixes[i] + "." + *it;
                    sPath = mpFileSearcher->GetFilePath(sNewName);

                    if(sPath != _W(""))
                    {
                        break;
                    }
                }

                if(sPath == _W(""))
                {
                    tString sNewName = sName + mvCubeSideSuffixes[i];
                    Error("Couldn't find %d-face '%s', for cubemap '%s' in path: '%s'\n", i, sNewName.c_str(), sName.c_str(), asPathName.c_str());
                    cResources::ReportMissingFile("cubemap", sName);
                    return NULL;
                }

                vPaths.push_back(sPath);
            }

            //Load bitmaps for all faces
            std::vector<cBitmap *> vBitmaps;
            for(int i = 0; i < 6; i++)
            {
                cBitmap* pBmp = mpBitmapLoaderHandler->LoadBitmap(vPaths[i], 0, (int)alTextureSizeLevel);
                if(pBmp == NULL)
                {
                    Error("Couldn't load bitmap '%s'!\n", cString::To8Char(vPaths[i]).c_str());
                    for(int j = 0; j < (int)vBitmaps.size(); j++)
                    {
                        hplDelete(vBitmaps[j]);
                    }
                    EndLoad();
                    return NULL;
                }

                vBitmaps.push_back(pBmp);
            }

            //Create the cubemap
            pTexture = mpGraphics->GetLowLevel()->CreateTexture(sName, eTextureType_CubeMap, aUsage);
            pTexture->SetFullPath(sFakeFullPath);

            pTexture->SetUseMipMaps(abUseMipMaps);
            pTexture->SetSizeDownScaleLevel(alTextureSizeLevel);

            if(pTexture->CreateCubeFromBitmapVec(&vBitmaps) == false)
            {
                Error("Couldn't create cubemap '%s'!\n", sName.c_str());
                hplDelete(pTexture);
                for(int j = 0; j < (int)vBitmaps.size(); j++)
                {
                    hplDelete(vBitmaps[j]);
                }
                EndLoad();
                return NULL;
            }

            //Bitmaps no longer needed.
            for(int j = 0; j < (int)vBitmaps.size(); j++)
            {
                hplDelete(vBitmaps[j]);
            }

            mlMemoryUsage += pTexture->GetMemorySize();
            AddResource(pTexture);
        }

        if(pTexture)
        {
            pTexture->IncUserCount();
        }
        else
        {
            Error("Couldn't texture '%s'\n", sName.c_str());
        }

        EndLoad();
        return pTexture;
    }
}

//-----------------------------------------------------------------------

void cTextureManager::Unload(iResourceBase* apResource)
{

}
//-----------------------------------------------------------------------

void cTextureManager::Destroy(iResourceBase* apResource)
{
    apResource->DecUserCount();

    if(apResource->HasUsers() == false)
    {
        mlMemoryUsage -= static_cast<iTexture *>(apResource)->GetMemorySize();

        RemoveResource(apResource);
        hplDelete(apResource);
    }
}

//-----------------------------------------------------------------------

void cTextureManager::Update(double adFixedDelta)
{
    tResourceBaseMapIt it = m_mapResources.begin();
    for(; it != m_mapResources.end(); ++it)
    {
        iResourceBase *pBase = it->second;
        iTexture *pTexture = static_cast<iTexture *>(pBase);

        pTexture->Update(adFixedDelta);
    }
}

//-----------------------------------------------------------------------


//////////////////////////////////////////////////////////////////////////
// PRIVATE METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

iTexture *cTextureManager::CreateSimpleTexture(const tString& asName, bool abUseMipMaps,
        eTextureUsage aUsage, eTextureType aType, unsigned int alTextureSizeLevel, bool isFlattened3D)
{
    cLoadTimerScope loadTimer(eLoadTimer_Texture);

    tWString sPath;
    iTexture* pTexture;

    BeginLoad(asName);

    pTexture = FindTexture2D(asName, sPath);

    //Not power of two sized and the card would draw it in software (makes the game crawl):
    //show the uneven placeholder instead, so the modder sees it needs to be resized.
    bool bCheckNonPow2 = isFlattened3D == false && NonPow2IsSlow(abUseMipMaps, aType);
    if(bCheckNonPow2)
    {
        //Already found to be uneven, don't load the file again.
        if(pTexture == NULL && sPath != _W("") && m_setUnevenTexturePaths.find(sPath) != m_setUnevenTexturePaths.end())
        {
            pTexture = CreateUnevenTexture();
            EndLoad();
            return pTexture;
        }
        //Loaded before without mipmaps (eg by the GUI), now wanted with them.
        if(pTexture != NULL && IsPow2Size(pTexture->GetSize()) == false)
        {
            WarnUnevenTexture(pTexture->GetFullPath(), pTexture->GetSize());
            pTexture = CreateUnevenTexture();
            EndLoad();
            return pTexture;
        }
    }

    if(pTexture == NULL && sPath != _W(""))
    {
        HPL_PROFILE_NAMED("texture", asName);

        //Load the bitmap
        cBitmap *pBmp;
        pBmp = mpBitmapLoaderHandler->LoadBitmap(sPath, 0, (int)alTextureSizeLevel);
        if(pBmp == NULL)
        {
            Error("Texture manager Couldn't load bitmap '%s'\n", cString::To8Char(sPath).c_str());
            EndLoad();
            return NULL;
        }

        if(bCheckNonPow2 && IsPow2Size(pBmp->GetSize()) == false)
        {
            WarnUnevenTexture(sPath, pBmp->GetSize());
            m_setUnevenTexturePaths.insert(sPath);
            hplDelete(pBmp);
            pTexture = CreateUnevenTexture();
            EndLoad();
            return pTexture;
        }

        //Create the texture and load from bitmap
        pTexture = mpGraphics->GetLowLevel()->CreateTexture(asName, aType, aUsage);
        pTexture->SetFullPath(sPath);

        pTexture->SetUseMipMaps(abUseMipMaps);
        pTexture->SetSizeDownScaleLevel(alTextureSizeLevel);

        if(isFlattened3D)
        {
            cVector3l size = pBmp->GetSize();

            if(size.x < 1 || size.z != 1 || size.y != (size.x * size.x))
            {
                Error("Texture '%s' is not a valid Flattened 3D volume (got %dx%dx%d, expected height == width*width and depth==1)\n",
                      asName.c_str(), size.x, size.y, size.z);
                hplDelete(pBmp);
                hplDelete(pTexture);
                EndLoad();
                return NULL;
            }

            size.y = size.x;
            size.z = size.x;
            pBmp->SetSize(size);

            if(size.x < 2)
            {
                Error("Texture '%s' Flattened 3D volume is too small (%d^3)\n", asName.c_str(), size.x);
                hplDelete(pBmp);
                hplDelete(pTexture);
                EndLoad();
                return NULL;
            }
        }

        if(pTexture->CreateFromBitmap(pBmp) == false)
        {
            hplDelete(pTexture);
            hplDelete(pBmp);
            EndLoad();
            return NULL;
        }

        if(aType == eTextureType_2D)
        {
            pTexture->SetMaxAlpha(GetBitmapMaxAlpha(pBmp));
        }

        //Bitmap is no longer needed so delete it.
        hplDelete(pBmp);

        mlMemoryUsage += pTexture->GetMemorySize();
        AddResource(pTexture);
    }

    if(pTexture)
    {
        pTexture->IncUserCount();
    }
    else
    {
        Error("Couldn't texture '%s'\n", asName.c_str());
        cResources::ReportMissingFile("texture", asName);

        //Show the missing texture placeholder instead, only for 2D textures...
        if(aType == eTextureType_2D && isFlattened3D == false && cString::GetFileName(asName) != "")
        {
            pTexture = CreateMissingTexture();
        }
    }

    EndLoad();
    return pTexture;
}

//-----------------------------------------------------------------------

static const wchar_t* kMissingTextureFakePath = _W("atrim://missing_texture");
static const wchar_t* kMissingPlaceholderTextureFakePath = _W("atrim://missing_texture_placeholder");
static const wchar_t* kUnevenTextureFakePath = _W("atrim://uneven_texture");
static const wchar_t* kUnevenPlaceholderTextureFakePath = _W("atrim://uneven_texture_placeholder");

iTexture *cTextureManager::CreateMissingTexture()
{
    return CreateEmbeddedTextureInstance(kMissingTextureFakePath, "MISSINGTEXTURE",
                                         kMissingTextureDDS, kMissingTextureDDSSize,
                                         "A texture is missing!! You may be screwed\n");
}

iTexture *cTextureManager::CreateMissingPlaceholderTexture()
{
    return CreateEmbeddedTextureInstance(kMissingPlaceholderTextureFakePath, "MISSINGTEXTURE_PLACEHOLDER",
                                         kMissingTextureDDS, kMissingTextureDDSSize, NULL);
}

iTexture *cTextureManager::CreateUnevenTexture()
{
    return CreateEmbeddedTextureInstance(kUnevenTextureFakePath, "UNEVENTEXTURE",
                                         kUnevenTextureDDS, kUnevenTextureDDSSize, NULL);
}

iTexture *cTextureManager::CreateUnevenPlaceholderTexture()
{
    return CreateEmbeddedTextureInstance(kUnevenPlaceholderTextureFakePath, "UNEVENTEXTURE_PLACEHOLDER",
                                         kUnevenTextureDDS, kUnevenTextureDDSSize, NULL);
}

iTexture *cTextureManager::CreateEmbeddedTextureInstance(const wchar_t* asFakePath, const tString& asName,
        const unsigned char *apDDS, unsigned int alDDSSize,
        const char *asFirstUseWarning)
{
    iTexture *pTexture = static_cast<iTexture *>(GetResource(asFakePath));

    if(pTexture == NULL)
    {
        cBitmap *pBmp = CreateEmbeddedTextureBitmap(apDDS, alDDSSize, asName);

        pTexture = mpGraphics->GetLowLevel()->CreateTexture(asName, eTextureType_2D, eTextureUsage_Normal);
        pTexture->SetFullPath(asFakePath);
        pTexture->SetUseMipMaps(true);
        pTexture->SetSizeDownScaleLevel(0);

        bool bCreated = pTexture->CreateFromBitmap(pBmp);
        hplDelete(pBmp);

        if(bCreated == false)
        {
            Error("Couldn't create the built-in %s texture!\n", asName.c_str());
            hplDelete(pTexture);
            return NULL;
        }

        mlMemoryUsage += pTexture->GetMemorySize();
        AddResource(pTexture, false);

        if(asFirstUseWarning)
        {
            Warning("%s", asFirstUseWarning);
        }
    }

    pTexture->IncUserCount();
    return pTexture;
}

//-----------------------------------------------------------------------

static const wchar_t* kMissingTextureBlackFakePath = _W("atrim://missing_texture_black");

iTexture *cTextureManager::CreateMissingTextureBlack()
{
    iTexture *pTexture = static_cast<iTexture *>(GetResource(kMissingTextureBlackFakePath));

    if(pTexture == NULL)
    {
        const int lSize = 4;
        unsigned char vPixels[lSize * lSize * 4];
        for(int i = 0; i < lSize * lSize; ++i)
        {
            vPixels[i * 4 + 0] = 0;
            vPixels[i * 4 + 1] = 0;
            vPixels[i * 4 + 2] = 0;
            vPixels[i * 4 + 3] = 255;
        }

        cBitmap *pBmp = hplNew(cBitmap, ());
        pBmp->SetSize(cVector3l(lSize, lSize, 1));
        pBmp->SetPixelFormat(ePixelFormat_RGBA);
        pBmp->SetBytesPerPixel(4);
        pBmp->SetIsCompressed(false);
        pBmp->GetData(0, 0)->SetData(vPixels, sizeof(vPixels));

        pTexture = mpGraphics->GetLowLevel()->CreateTexture("MISSINGTEXTURE_BLACK", eTextureType_2D, eTextureUsage_Normal);
        pTexture->SetFullPath(kMissingTextureBlackFakePath);
        pTexture->SetUseMipMaps(false);
        pTexture->SetSizeDownScaleLevel(0);

        bool bCreated = pTexture->CreateFromBitmap(pBmp);
        hplDelete(pBmp);

        if(bCreated == false)
        {
            Error("Couldn't create the black missing texture!\n");
            hplDelete(pTexture);
            return NULL;
        }

        mlMemoryUsage += pTexture->GetMemorySize();
        AddResource(pTexture, false);
    }

    pTexture->IncUserCount();
    return pTexture;
}

bool cTextureManager::IsMissingTexture(iTexture *apTexture)
{
    return apTexture != NULL && apTexture->GetFullPath() == kMissingTextureFakePath;
}

bool cTextureManager::IsUnevenTexture(iTexture *apTexture)
{
    return apTexture != NULL && apTexture->GetFullPath() == kUnevenTextureFakePath;
}

//-----------------------------------------------------------------------

//Only mipmapped 2D textures (materials, gobos...). Cards without real non power of two
//support can still draw unmipmapped, clamped ones (GUI images), and screen sized
//images are rect textures anyway.
bool cTextureManager::NonPow2IsSlow(bool abUseMipMaps, eTextureType aType)
{
    return aType == eTextureType_2D && abUseMipMaps && iLowLevelGraphics::GetFastNonPow2Textures() == false;
}

bool cTextureManager::IsPow2Size(const cVector3l& avSize)
{
    return avSize.x > 0 && (avSize.x & (avSize.x - 1)) == 0 &&
           avSize.y > 0 && (avSize.y & (avSize.y - 1)) == 0;
}

void cTextureManager::WarnUnevenTexture(const tWString& asPath, const cVector3l& avSize)
{
    Warning("Texture '%s' is %dx%d, which is not a power of two size! This graphics card can't draw "
            "those, showing UNEVENTEXTURE instead. Resize it to sizes like 256x256, 512x256 or 1024x1024.\n",
            cString::To8Char(asPath).c_str(), avSize.x, avSize.y);
}

//-----------------------------------------------------------------------

static void ExpandColor565(unsigned int alColor, unsigned char *apDest)
{
    unsigned int r = (alColor >> 11) & 31;
    unsigned int g = (alColor >> 5) & 63;
    unsigned int b = alColor & 31;
    apDest[0] = (unsigned char)((r << 3) | (r >> 2));
    apDest[1] = (unsigned char)((g << 2) | (g >> 4));
    apDest[2] = (unsigned char)((b << 3) | (b >> 2));
    apDest[3] = 255;
}

static unsigned int ReadLE32(const unsigned char *apData)
{
    return (unsigned int)apData[0] | ((unsigned int)apData[1] << 8) |
           ((unsigned int)apData[2] << 16) | ((unsigned int)apData[3] << 24);
}

//This decodes a built-in DXT1 dds texture to plain RGBA
cBitmap *cTextureManager::CreateEmbeddedTextureBitmap(const unsigned char *apDDS, unsigned int alDDSSize, const tString& asName)
{
    const unsigned char *pDDS = apDDS;
    int lWidth = 0;
    int lHeight = 0;

    bool bValid = alDDSSize >= 128 &&
                  pDDS[0] == 'D' && pDDS[1] == 'D' && pDDS[2] == 'S' && pDDS[3] == ' ' &&
                  pDDS[84] == 'D' && pDDS[85] == 'X' && pDDS[86] == 'T' && pDDS[87] == '1';
    if(bValid)
    {
        lHeight = (int)ReadLE32(pDDS + 12);
        lWidth = (int)ReadLE32(pDDS + 16);
        bValid = lWidth > 0 && lHeight > 0 && (lWidth % 4) == 0 && (lHeight % 4) == 0 &&
                 128 + (unsigned int)(lWidth / 4) * (unsigned int)(lHeight / 4) * 8 <= alDDSSize;
    }

    std::vector<unsigned char> vPixels;

    if(bValid)
    {
        vPixels.resize(lWidth * lHeight * 4);
        const unsigned char *pBlock = pDDS + 128;

        for(int by = 0; by < lHeight / 4; ++by)
        {
            for(int bx = 0; bx < lWidth / 4; ++bx, pBlock += 8)
            {
                unsigned int lC0 = pBlock[0] | (pBlock[1] << 8);
                unsigned int lC1 = pBlock[2] | (pBlock[3] << 8);
                unsigned int lBits = ReadLE32(pBlock + 4);

                unsigned char vColors[4][4];
                ExpandColor565(lC0, vColors[0]);
                ExpandColor565(lC1, vColors[1]);
                for(int c = 0; c < 3; ++c)
                {
                    if(lC0 > lC1)
                    {
                        vColors[2][c] = (unsigned char)((2 * vColors[0][c] + vColors[1][c]) / 3);
                        vColors[3][c] = (unsigned char)((vColors[0][c] + 2 * vColors[1][c]) / 3);
                    }
                    else
                    {
                        vColors[2][c] = (unsigned char)((vColors[0][c] + vColors[1][c]) / 2);
                        vColors[3][c] = 0; //Punch-through black, kept opaque
                    }
                }
                vColors[2][3] = 255;
                vColors[3][3] = 255;

                for(int y = 0; y < 4; ++y)
                {
                    for(int x = 0; x < 4; ++x)
                    {
                        const unsigned char *pColor = vColors[(lBits >> (2 * (4 * y + x))) & 3];
                        unsigned char *pDest = &vPixels[(((by * 4 + y) * lWidth) + bx * 4 + x) * 4];
                        pDest[0] = pColor[0];
                        pDest[1] = pColor[1];
                        pDest[2] = pColor[2];
                        pDest[3] = pColor[3];
                    }
                }
            }
        }
    }
    else
    {
        //Embedded data is broken, use a magenta/black checkerboard so something still shows up.
        Error("Embedded %s data is not a valid DXT1 .dds, using a checkerboard instead!\n", asName.c_str());
        lWidth = 64;
        lHeight = 64;
        vPixels.resize(lWidth * lHeight * 4);
        for(int y = 0; y < lHeight; ++y)
        {
            for(int x = 0; x < lWidth; ++x)
            {
                bool bMagenta = ((x / 8) + (y / 8)) % 2 == 0;
                unsigned char *pDest = &vPixels[(y * lWidth + x) * 4];
                pDest[0] = bMagenta ? 255 : 0;
                pDest[1] = 0;
                pDest[2] = bMagenta ? 255 : 0;
                pDest[3] = 255;
            }
        }
    }

    cBitmap *pBmp = hplNew(cBitmap, ());
    pBmp->SetSize(cVector3l(lWidth, lHeight, 1));
    pBmp->SetPixelFormat(ePixelFormat_RGBA);
    pBmp->SetBytesPerPixel(4);
    pBmp->SetIsCompressed(false);
    pBmp->GetData(0, 0)->SetData(&vPixels[0], (int)vPixels.size());

    return pBmp;
}

//-----------------------------------------------------------------------

iTexture *cTextureManager::FindTexture2D(const tString &asName, tWString &asFilePath)
{
    iTexture *pTexture = NULL;

    if(cString::GetFileExt(asName) == "")
    {
        int lMaxCount = -1;

        ///////////////////////
        //Iterate the different formats
        tStringVec *apFileFormatsVec = mpBitmapLoaderHandler->GetSupportedTypes();
        for(tStringVecIt it = apFileFormatsVec->begin(); it != apFileFormatsVec->end(); ++it)
        {
            tWString sTempPath = _W("");
            iTexture *pTempTex = NULL;
            int lCount = 0;

            tString sNewName = cString::SetFileExt(asName, *it);
            pTempTex = static_cast<iTexture *> (FindLoadedResource(sNewName, sTempPath, &lCount));

            ///////////////////////
            //Check if the image exists and then check if it has the hightest equal count.
            if((pTempTex == NULL && sTempPath != _W("")) || pTempTex != NULL)
            {
                if(lCount > lMaxCount)
                {
                    lMaxCount = lCount;
                    asFilePath = sTempPath;
                    pTexture = pTempTex;
                }
            }
        }
    }
    else
    {
        pTexture = static_cast<iTexture *> (FindLoadedResource(asName, asFilePath));
    }

    return pTexture;
}


//-----------------------------------------------------------------------
}
