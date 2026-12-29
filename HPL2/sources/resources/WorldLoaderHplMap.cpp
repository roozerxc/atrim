#include "resources/WorldLoaderHplMap.h"

#include "system/String.h"
#include "system/LowLevelSystem.h"
#include "system/LoadTimer.h"
#include "system/Platform.h"
#include "system/SHA1.h"

#include "resources/Resources.h"
#include "resources/MeshManager.h"
#include "resources/MaterialManager.h"
#include "resources/TextureManager.h"
#include "resources/LowLevelResources.h"
#include "resources/XmlDocument.h"
#include "resources/EngineFileLoading.h"
#include "resources/BinaryBuffer.h"

#include "scene/Scene.h"
#include "scene/World.h"
#include "scene/MeshEntity.h"
#include "scene/SubMeshEntity.h"
#include "scene/LightPoint.h"
#include "scene/LightSpot.h"
#include "scene/LightBox.h"
#include "scene/BillBoard.h"
#include "scene/SoundEntity.h"
#include "scene/ParticleSystem.h"
#include "scene/RenderableContainer_BoxTree.h"

#include "graphics/Graphics.h"
#include "graphics/Mesh.h"
#include "graphics/SubMesh.h"
#include "graphics/LowLevelGraphics.h"
#include "graphics/VertexBuffer.h"
#include "graphics/MeshCreator.h"
#include "graphics/ProgramComboManager.h"

#include "physics/Physics.h"
#include "physics/PhysicsWorld.h"
#include "physics/CollideShape.h"
#include "physics/PhysicsBody.h"

#include "math/Math.h"
#include "math/CRC.h"

#include <algorithm>
#include <cstring>
#include <cstdio>
#include <cstdlib>

namespace hpl
{

//////////////////////////////////////////////////////////////////////////
// PUBLIC DATA
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

bool gbLogCacheLoad = false;

static bool gbLog = false;
static bool gbLogTiming = true;

#define kEncryptKey 0x4E5F16F0

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// CONSTRUCTORS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

cHplMapShapeBody::cHplMapShapeBody()
{

}

cHplMapShapeBody::~cHplMapShapeBody()
{
    STLDeleteAll(mvColliders);
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// CONSTRUCTORS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

cWorldLoaderHplMap::cWorldLoaderHplMap()
{
    AddSupportedExtension("map");
    AddSupportedExtension("cmap");

    mpCurrentWorld = NULL;
    mpCurrentPhysicsWorld = NULL;

    ///////////////////////////////////
    // Generate some tables used by map loading
    mpShortNegPosFloatTable = hplNewArray(float, 0xFFFF + 2);
    mpByteNegPosFloatTable = hplNewArray(float, 257);
    mpBytePosFloatTable = hplNewArray(float, 257);

    ///////////////////////////////////
    // Short to float conversion
    for(int i = 0; i <= 0xFFFF; ++i)
    {
        short lX = *((short*)&i);
        float fX = ((float)lX);
        mpShortNegPosFloatTable[i] = fX / 32767.0f;
    }

    ///////////////////////////////////
    // Signed char to float
    for(int i = 0; i <= 255; ++i)
    {
        char lX = *((char*)&i);
        float fX = ((float)lX);
        mpByteNegPosFloatTable[i] = fX / 127.0f;
    }

    ///////////////////////////////////
    // Unsigned char to float
    for(int i = 0; i <= 255; ++i)
    {
        float fX = (float)i;
        mpBytePosFloatTable[i] = fX / 255.0f;
    }
}

//-----------------------------------------------------------------------

cWorldLoaderHplMap::~cWorldLoaderHplMap()
{
    hplDeleteArray(mpShortNegPosFloatTable);
    hplDeleteArray(mpByteNegPosFloatTable);
    hplDeleteArray(mpBytePosFloatTable);
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PUBLIC METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

static tWorldLoadProgressCallback gpWorldLoadProgressFunc = NULL;
static void *gpWorldLoadProgressUserData = NULL;

//-----------------------------------------------------------------------

void cWorldLoaderHplMap::SetProgressCallback(tWorldLoadProgressCallback apFunc, void *apUserData)
{
    gpWorldLoadProgressFunc = apFunc;
    gpWorldLoadProgressUserData = apUserData;
}

//-----------------------------------------------------------------------

//Map caches are signed (HMAC-SHA1) with a random key made by this install, and only caches with
//a good signature are loaded. A cache can then not come with a map (custom stories and full
//conversions can ship one), it must be one that this install wrote itself.
static const size_t kMapCacheKeySize = 32;
static const size_t kMapCacheSignatureSize = 20;

static unsigned char gvMapCacheKey[kMapCacheKeySize];
static bool gbMapCacheKeySet = false;

void cWorldLoaderHplMap::SetCacheKeyFile(const tWString& asFile)
{
    gbMapCacheKeySet = false;

    ////////////////////////////
    // Use the saved key
    FILE *pFile = cPlatform::OpenFile(asFile, _W("rb"));
    if(pFile)
    {
        size_t lRead = fread(gvMapCacheKey, 1, kMapCacheKeySize, pFile);
        fclose(pFile);
        if(lRead == kMapCacheKeySize)
        {
            gbMapCacheKeySet = true;
            return;
        }
    }

    ////////////////////////////
    // Or make a new one (caches signed with any earlier key are then rebuilt)
    if(cPlatform::GetSecureRandomBytes(gvMapCacheKey, kMapCacheKeySize) == false)
    {
        Warning("Could not create a map cache key, map caches are not used\n");
        return;
    }
    gbMapCacheKeySet = true;

    bool bSaved = false;
    pFile = cPlatform::OpenFile(asFile, _W("wb"));
    if(pFile)
    {
        bSaved = fwrite(gvMapCacheKey, 1, kMapCacheKeySize, pFile) == kMapCacheKeySize;
        if(fclose(pFile) != 0)
        {
            bSaved = false;
        }
    }
    if(bSaved == false)
    {
        Warning("Couldn't save map cache key to '%s', map caches will be rebuilt next start\n", cString::To8Char(asFile).c_str());
    }
}

void cWorldLoaderHplMap::ReportProgress(float afProgress)
{
    if(gpWorldLoadProgressFunc)
    {
        cLoadTimerScope loadTimer(eLoadTimer_LoadScreen);
        gpWorldLoadProgressFunc(afProgress, gpWorldLoadProgressUserData);
    }
}

void cWorldLoaderHplMap::ReportProgressRange(float afStart, float afEnd, int alIndex, int alCount)
{
    if(gpWorldLoadProgressFunc == NULL || alCount <= 0)
    {
        return;
    }
    cLoadTimerScope loadTimer(eLoadTimer_LoadScreen);
    gpWorldLoadProgressFunc(afStart + (afEnd - afStart) * ((float)alIndex / (float)alCount), gpWorldLoadProgressUserData);
}

int cWorldLoaderHplMap::CountChildren(cXmlElement *apElement)
{
    int lCount = 0;
    if(apElement == NULL)
    {
        return 0;
    }
    cXmlNodeListIterator it = apElement->GetChildIterator();
    while(it.HasNext())
    {
        it.Next();
        ++lCount;
    }
    return lCount;
}

//-----------------------------------------------------------------------

//Marks a map load for the shader compile log, on every way out of LoadWorld.
class cMapLoadShaderScope
{
public:
    cMapLoadShaderScope()
    {
        cProgramComboManager::BeginMapLoad();
    }
    ~cMapLoadShaderScope()
    {
        cProgramComboManager::EndMapLoad();
    }
};

cWorld *cWorldLoaderHplMap::LoadWorld(const tWString& asFile, tWorldLoadFlag aFlags)
{
    cMapLoadShaderScope mapLoadShaderScope;
    unsigned long lLoadStartTime = cPlatform::GetApplicationTime();
    cLoadTimerSession loadTimerSession("Setup");
    iXmlDocument::ResetLoadTimes();
    ReportProgress(0.0f);
    mlCurrentFlags = aFlags;
    bool bLoadedFromNormalFile = false;

    ///////////////////////
    //Load the map file
    iXmlDocument* pDoc = mpResources->GetLowLevel()->CreateXmlDocument();
    tWString sExt = cString::ToLowerCaseW(cString::GetFileExtW(asFile));
    if(sExt != _W("cmap"))
    {
        if(pDoc->CreateFromFile(asFile) == false)
        {
            hplDelete(pDoc);

            return false;
        }
        bLoadedFromNormalFile = true;
    }
    ///////////////////////
    //Load compressed
    else if(cResources::GetCreateAndLoadCompressedMaps())
    {
        cBinaryBuffer compBuffer;
        if(compBuffer.Load(asFile) == false)
        {
            //Log("Could not load compressed map!\n");
            return false;
        }

        int lKey = kEncryptKey;
        compBuffer.XorTransform((char*)&lKey, sizeof(lKey));

        cBinaryBuffer textBuff;
        if(textBuff.DecompressAndAddFromBuffer(&compBuffer, false) == false)
        {
            //Log("Could not decompress map!\n");
            return false;
        }

        if(pDoc->CreateFromString(textBuff.GetDataPointerAtCurrentPos()) == false)
        {
            hplDelete(pDoc);
            //Log("Could not parse map!\n");
            return false;
        }
    }

    ///////////////////////
    //Save to compressed
    if(cResources::GetCreateAndLoadCompressedMaps() && bLoadedFromNormalFile)
    {
        tWString sCompFile = cString::SetFileExtW(asFile, _W("cmap"));

        //Only recreate if file does not exist or if out of date.
        if(    cPlatform::FileExists(sCompFile) == false ||
                cPlatform::FileModifiedDate(sCompFile) < cPlatform::FileModifiedDate(asFile))
        {
            tString sData;
            pDoc->SaveToString(&sData);

            cBinaryBuffer textBuff;
            textBuff.AddCharArray(sData.c_str(), sData.size() + 1);

            cBinaryBuffer compBuff;
            compBuff.CompressAndAdd(textBuff.GetDataPointerAtCurrentPos(), textBuff.GetSize());

            int lKey = kEncryptKey;
            compBuff.XorTransform((char*)&lKey, sizeof(lKey));

            compBuff.Save(sCompFile);
        }
    }

    //Copied, the totals logged at the end include the entity, material, particle and sound files too
    const cXmlLoadTimes mapXmlTimes = iXmlDocument::GetLoadTimes();

    ReportProgress(0.03f);

    ////////////////////////////////
    // Init general vars
    mbLoadedCache = false;
    mlstStaticMeshBodies.clear();
    mlstStaticMeshEntities.clear();
    mlStaticMeshBodiesCreated = 0;
    mlStaticMeshEntitiesCreated = 0;

    msCacheFileExt = _W("map_cache");
    if( (mlCurrentFlags & eWorldLoadFlag_FastPhysicsLoad) || (mlCurrentFlags & eWorldLoadFlag_FastStaticLoad) )
    {
        msCacheFileExt = _W("map_cache_fastload");
    }


    ////////////////////////////////
    // Init some timing variables
    unsigned long lStartTime;
    unsigned long lDeltaTime;

    mlSortingTimeTotal = 0;
    mlCombineMeshTimeTotal = 0;
    mlCombineBodyTimeTotal = 0;


    if(gbLogTiming)
    {
        Log(" -------- Loading map '%s' ---------\n", cString::To8Char(cString::GetFileNameW(asFile)).c_str());
    }

    //Collect files the map needs that can't be found, so an incomplete mod
    //install shows up as one clear warning instead of scattered errors.
    cResources::BeginMissingFileTracking();

    ///////////////////////
    //Create world and set up physics world with default values
    mpCurrentWorld = mpScene->CreateWorld(cString::To8Char(cString::GetFileNameW(asFile)));
    mpCurrentWorld->SetFilePath(asFile);

    {
        cLoadTimerScope loadTimer(eLoadTimer_Physics);
        mpCurrentPhysicsWorld = mpPhysics->CreateWorld(true);
    }

    //Set up some default values.
    mpCurrentPhysicsWorld->SetAccuracyLevel(ePhysicsAccuracy_Medium);
    mpCurrentPhysicsWorld->SetWorldSize(-300, 300);
    mpCurrentPhysicsWorld->SetMaxTimeStep(1.0f / 60.0f);

    mpCurrentWorld->SetPhysicsWorld(mpCurrentPhysicsWorld);

    ////////////////////////////////////
    // Try loading cache
    cLoadTimer::SetPhase("Map cache");
    LoadCacheFile(asFile);
    cLoadTimer::SetPhase("Map settings");
    ReportProgress(0.10f);


    ////////////////////////////////////
    // Read map data (name for now)
    cXmlElement* pXmlMapData = (cXmlElement*) pDoc->GetFirstElement("MapData");

    ////////////////////////////////////
    // Load fog
    mpCurrentWorld->SetFogActive(pXmlMapData->GetAttributeBool("FogActive", false));
    mpCurrentWorld->SetFogColor(pXmlMapData->GetAttributeColor("FogColor", cColor(1, 1) ));
    mpCurrentWorld->SetFogFalloffExp(pXmlMapData->GetAttributeFloat("FogFalloffExp", 1.0f ));
    mpCurrentWorld->SetFogStart(pXmlMapData->GetAttributeFloat("FogStart", 0.0f ) );
    mpCurrentWorld->SetFogEnd(pXmlMapData->GetAttributeFloat("FogEnd", 0.0f ) );
    mpCurrentWorld->SetFogCulling(pXmlMapData->GetAttributeBool("FogCulling", true ) );

    ////////////////////////////////////
    // Load skybox
    mpCurrentWorld->SetSkyBoxActive(pXmlMapData->GetAttributeBool("SkyBoxActive", false) );
    mpCurrentWorld->SetSkyBoxColor(pXmlMapData->GetAttributeColor("SkyBoxColor", cColor(1, 1)) );

    tString sSkyBoxTexture = pXmlMapData->GetAttributeString("SkyBoxTexture", "");
    if(sSkyBoxTexture != "")
    {
        iTexture *pSkyBoxTexture = mpResources->GetTextureManager()->CreateCubeMap(sSkyBoxTexture, false);
        if(pSkyBoxTexture)
        {
            mpCurrentWorld->SetSkyBox(pSkyBoxTexture, true);
        }
    }


    //////////////////////////////////////////////
    // Load map contents
    cXmlElement* pXmlContents = pXmlMapData->GetFirstElement("MapContents");
    if(pXmlContents == NULL)
    {
        cResources::EndMissingFileTracking(cString::To8Char(cString::GetFileNameW(asFile)));
        hplDelete(pDoc);
        return false;
    }

    ///////////////////////////////////
    // Load File Indices
    LoadFileIndicies(pXmlContents);

    ///////////////////////////////////
    // Load Static objects
    if(mbLoadedCache == false)
    {
        lStartTime = cPlatform::GetApplicationTime();
        cLoadTimer::SetPhase("Static objects");
        LoadStaticObjects(pXmlContents);
        lDeltaTime = cPlatform::GetApplicationTime() - lStartTime;
        if(gbLogTiming)
        {
            Log("  Static Objects: %d ms\n", lDeltaTime);
        }
    }


    //////////////////////////////
    // Load rest of entities
    if( (mlCurrentFlags & eWorldLoadFlag_NoEntities) == 0)
    {
        lStartTime = cPlatform::GetApplicationTime();
        cLoadTimer::SetPhase("Entities");
        LoadEntities(pXmlContents);
        lDeltaTime = cPlatform::GetApplicationTime() - lStartTime;
        if(gbLogTiming)
        {
            Log("  Entities: %d ms\n", lDeltaTime);
        }
    }

    //////////////////////////////
    // Compile
    lStartTime = cPlatform::GetApplicationTime();
    cLoadTimer::SetPhase("Finish");
    ReportProgress(0.86f);
    mpCurrentWorld->Compile(true);
    lDeltaTime = cPlatform::GetApplicationTime() - lStartTime;
    if(gbLogTiming)
    {
        Log("  Compilation: %d ms\n", lDeltaTime);
    }
    ReportProgress(0.95f);

    //////////////////////////////
    // Save cache
    //Not when files are missing: objects that failed to load would be left out of
    //the cache, and it would keep being used after the custom story is reinstalled,
    //since the reinstalled .map can be older than the cache. Sounds and particles are never
    //in the cache, and a complete A Machine for Pigs lacks some, so those do not count.
    if(cResources::GetMissingWorldFileCount() > 0)
    {
        if(mbLoadedCache == false)
        {
            Log("  Not saving map cache, files are missing\n");
        }
    }
    else
    {
        cLoadTimerScope loadTimer(eLoadTimer_CacheSave);
        SaveCacheFile(asFile);
    }
    ReportProgress(0.99f);

    //////////////////////////////
    // Free the geometry of the static objects in system memory, only the cache above needed it.
    // The graphics card has its own copy and physics has separate shapes. Can be over 100 MB.
    size_t lFreedBytes = 0;
    for(tMeshEntityListIt it = mlstStaticMeshEntities.begin(); it != mlstStaticMeshEntities.end(); ++it)
    {
        cMesh *pMesh = (*it)->GetMesh();
        for(int i = 0; i < pMesh->GetSubMeshNum(); ++i)
        {
            iVertexBuffer *pVtxBuffer = pMesh->GetSubMesh(i)->GetVertexBuffer();
            if(pVtxBuffer)
            {
                lFreedBytes += pVtxBuffer->ReleaseSystemData();
            }
        }
    }
    //Not used after loading, and the world can delete the entities
    mlstStaticMeshEntities.clear();

    //////////////////////////////
    // Final clean up
    STLDeleteAll(mlstStaticShapeBodies);

    double dMapXmlFreeStart = cPlatform::GetApplicationTimeX();
    hplDelete(pDoc);
    double dMapXmlFreeTime = cPlatform::GetApplicationTimeX() - dMapXmlFreeStart;

    cLoadTimer::Stop();
    lDeltaTime = cPlatform::GetApplicationTime() - lLoadStartTime;
    if(gbLogTiming)
    {
        Log("  Total: %d ms\n", lDeltaTime);

        const cXmlLoadTimes& allXmlTimes = iXmlDocument::GetLoadTimes();
        Log("  XML map file: %.1f ms read and parse, %.1f ms copy, %.1f ms free\n",
            mapXmlTimes.mdParse * 1000.0, mapXmlTimes.mdCopy * 1000.0, (mapXmlTimes.mdFree + dMapXmlFreeTime) * 1000.0);
        Log("  XML all %d files: %.1f ms read and parse, %.1f ms copy, %.1f ms free\n", allXmlTimes.mlDocuments,
            allXmlTimes.mdParse * 1000.0, allXmlTimes.mdCopy * 1000.0, allXmlTimes.mdFree * 1000.0);
        cLoadTimer::LogResults();
    }

    if(gbLogTiming)
    {
        Log("  Meshes created: %d\n", mlStaticMeshEntitiesCreated);
    }
    if(gbLogTiming)
    {
        Log("  Bodies created: %d\n", mlStaticMeshBodiesCreated);
    }
    if(gbLogTiming)
    {
        Log("  Map geometry freed from system memory: %d MB\n", (int)(lFreedBytes / (1024 * 1024)));

        int lUsedMB, lPeakMB, lLargestFreeMB;
        if(cPlatform::GetMemoryUse(lUsedMB, lPeakMB, lLargestFreeMB))
        {
            Log("  Memory: %d MB used, %d MB at most so far, largest free block %d MB, textures %d MB\n", lUsedMB, lPeakMB,
                lLargestFreeMB, mpResources->GetTextureManager()->GetMemoryUsage() / (1024 * 1024));
        }
    }

    cResources::EndMissingFileTracking(cString::To8Char(cString::GetFileNameW(asFile)));

    if(gbLogTiming)
    {
        Log(" -------- Loading complete ---------\n");
    }

    ReportProgress(1.0f);

    return mpCurrentWorld;
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PRIVATE METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

static void *GetVertexBufferWithFormat(iVertexBuffer *apVtxBuffer, eVertexBufferElement aElement, eVertexBufferElementFormat aFormat)
{
    switch(aFormat)
    {
    case eVertexBufferElementFormat_Int:
        return (void*)apVtxBuffer->GetIntArray(aElement);
    case eVertexBufferElementFormat_Float:
        return (void*)apVtxBuffer->GetFloatArray(aElement);
    case eVertexBufferElementFormat_Byte:
        return (void*)apVtxBuffer->GetByteArray(aElement);
    }

    Error("Vertex buffer has incorrect format when getting vertexbuffer data during loading of MSH file!\n");
    return NULL;
}

//-----------------------------------------------------------------------

static void AddBinaryBufferDataWithFormat(cBinaryBuffer* apBuffer, void *apSrcData, size_t alSize, eVertexBufferElementFormat aFormat)
{
    switch(aFormat)
    {
    case eVertexBufferElementFormat_Int:
        apBuffer->AddInt32Array((int*)apSrcData, alSize);
        break;
    case eVertexBufferElementFormat_Float:
        apBuffer->AddFloat32Array((float*)apSrcData, alSize);
        break;
    case eVertexBufferElementFormat_Byte:
        apBuffer->AddCharArray((char*)apSrcData, alSize);
        break;
    default:
        Error("Vertex buffer has incorrect format when adding binary data during loading of MSH file!\n");
        break;
    }
}

//-----------------------------------------------------------------------

static void GetBinaryBufferDataWithFormat(cBinaryBuffer* apBuffer, void *apDestData, size_t alSize, eVertexBufferElementFormat aFormat)
{
    switch(aFormat)
    {
    case eVertexBufferElementFormat_Int:
        apBuffer->GetInt32Array((int*)apDestData, alSize);
        break;
    case eVertexBufferElementFormat_Float:
        apBuffer->GetFloat32Array((float*)apDestData, alSize);
        break;
    case eVertexBufferElementFormat_Byte:
        apBuffer->GetCharArray((char*)apDestData, alSize);
        break;
    default:
        Error("Vertex buffer has incorrect format when getting binary data during loading of MSH file!\n");
        break;
    }
}

//-----------------------------------------------------------------------

static void GetMapCacheHashResult(SHA1 &aHash, unsigned char *apDest)
{
    unsigned vDigest[5] = { 0, 0, 0, 0, 0 };
    aHash.Result(vDigest);
    for(int i = 0; i < 5; ++i)
    {
        apDest[i * 4 + 0] = (unsigned char)(vDigest[i] >> 24);
        apDest[i * 4 + 1] = (unsigned char)(vDigest[i] >> 16);
        apDest[i * 4 + 2] = (unsigned char)(vDigest[i] >> 8);
        apDest[i * 4 + 3] = (unsigned char)(vDigest[i]);
    }
}

/**
 * HMAC-SHA1 with the install's key of the whole cache, except the signature itself at alSignaturePos.
 * Reads the cache in small parts, as it can be over 100 MB. The CRC after the signature is checked on
 * the way, abCRCIsOk is false if it does not match the data.
 * Returns false if the cache could not be read. The position is at the start of the CRC afterwards.
 */
static bool GetMapCacheSignature(cBinaryBuffer *apBuffer, size_t alSignaturePos, unsigned char *apDest, bool &abCRCIsOk)
{
    abCRCIsOk = false;

    const size_t lCRCPos = alSignaturePos + kMapCacheSignatureSize;
    const size_t lDataPos = lCRCPos + 4;
    if(apBuffer->GetSize() <= lDataPos)
    {
        return false;
    }

    unsigned char vInnerPad[64];
    unsigned char vOuterPad[64];
    for(size_t i = 0; i < 64; ++i)
    {
        unsigned char lKeyByte = i < kMapCacheKeySize ? gvMapCacheKey[i] : (unsigned char)0;
        vInnerPad[i] = (unsigned char)(lKeyByte ^ 0x36);
        vOuterPad[i] = (unsigned char)(lKeyByte ^ 0x5C);
    }

    std::vector<char> vPart(64 * 1024);

    unsigned char vInnerHash[kMapCacheSignatureSize];
    SHA1 innerHash;
    innerHash.Input(vInnerPad, 64);

    //Header
    apBuffer->SetPos(0);
    apBuffer->GetCharArray(&vPart[0], alSignaturePos);
    innerHash.Input((const unsigned char*)&vPart[0], (unsigned)alSignaturePos);

    //CRC
    apBuffer->SetPos(lCRCPos);
    apBuffer->GetCharArray(&vPart[0], 4);
    innerHash.Input((const unsigned char*)&vPart[0], 4);
    apBuffer->SetPos(lCRCPos);
    unsigned int lSavedCRC = (unsigned int)apBuffer->GetInt32();

    //Data
    cCRC crcData(MAP_CACHE_ATRIM_CRC_KEY);
    size_t lBytesLeft = apBuffer->GetSize() - lDataPos;
    while(lBytesLeft > 0)
    {
        size_t lPartSize = lBytesLeft < vPart.size() ? lBytesLeft : vPart.size();
        apBuffer->GetCharArray(&vPart[0], lPartSize);
        innerHash.Input((const unsigned char*)&vPart[0], (unsigned)lPartSize);
        crcData.PutData(&vPart[0], lPartSize);
        lBytesLeft -= lPartSize;
    }
    GetMapCacheHashResult(innerHash, vInnerHash);
    abCRCIsOk = crcData.Done() == lSavedCRC;

    SHA1 outerHash;
    outerHash.Input(vOuterPad, 64);
    outerHash.Input(vInnerHash, kMapCacheSignatureSize);
    GetMapCacheHashResult(outerHash, apDest);

    apBuffer->SetPos(lCRCPos);
    return apBuffer->GetReadPastEnd() == false;
}

/**
 * Reads the signature at the current position and checks it against the rest of the cache.
 * The position is at the start of the CRC afterwards.
 */
static bool CheckMapCacheSignature(cBinaryBuffer *apBuffer, bool &abCRCIsOk)
{
    abCRCIsOk = false;
    size_t lSignaturePos = apBuffer->GetPos();
    if(gbMapCacheKeySet == false || apBuffer->GetSize() - lSignaturePos < kMapCacheSignatureSize)
    {
        return false;
    }

    unsigned char vSavedSignature[kMapCacheSignatureSize];
    apBuffer->GetCharArray((char*)vSavedSignature, kMapCacheSignatureSize);

    unsigned char vSignature[kMapCacheSignatureSize];
    if(GetMapCacheSignature(apBuffer, lSignaturePos, vSignature, abCRCIsOk) == false)
    {
        return false;
    }

    //Compare all bytes, so the time taken does not tell how many of them matched
    unsigned char lDiff = 0;
    for(size_t i = 0; i < kMapCacheSignatureSize; ++i)
    {
        lDiff |= (unsigned char)(vSavedSignature[i] ^ vSignature[i]);
    }
    return lDiff == 0;
}

//-----------------------------------------------------------------------

void cWorldLoaderHplMap::LoadCacheFile(const tWString& asFile)
{
#if (defined(__PPC__) || defined(__ppc__))
    return;
#endif
    //Without the install's key no cache can be trusted (see SetCacheKeyFile)
    if(gbMapCacheKeySet == false)
    {
        return;
    }

    tWString sCacheFile = cString::SetFileExtW(asFile, msCacheFileExt);

    ////////////////////////////////////////
    // Check if there is an up to date cache file (atrim writes its own caches, so always check the date)
    if(cPlatform::FileExists(sCacheFile) == false)
    {
        return;
    }
    cDate currentDate = cPlatform::FileModifiedDate(asFile);
    cDate cacheDate = cPlatform::FileModifiedDate(sCacheFile);
    if(cacheDate < currentDate)
    {
        Log("Map cache '%s' is older than the map, rebuilding it\n", cString::To8Char(cString::GetFileNameW(sCacheFile)).c_str());
        return;
    }

    ////////////////////////////////////////
    // Open file, it is read in small parts as it can be over 100 MB
    cBinaryBuffer binBuff(sCacheFile);
    if(binBuff.LoadStream() == false)
    {
        Error("Could not map cache file '%s'!\n", cString::To8Char(asFile).c_str());
        return;
    }

    /////////////////////////////////////////////////
    // Header
    int lMagicNum = binBuff.GetInt32();
    int lVersion = binBuff.GetInt32();
    int lNewtonVersion = binBuff.GetInt32();

    if(lMagicNum != (int)MAP_CACHE_FORMAT_MAGIC_NUMBER || lVersion != MAP_CACHE_FORMAT_VERSION_ATRIM ||
       lNewtonVersion != mpCurrentPhysicsWorld->GetMeshShapeBufferVersion())
    {
        if(lVersion == MAP_CACHE_FORMAT_VERSION_TDD)
        {
            Log("Map cache '%s' is from the original game, replacing it with an atrim one\n", cString::To8Char(cString::GetFileNameW(sCacheFile)).c_str());
        }
        else
        {
            Log("Map cache '%s' is from another version, rebuilding it\n", cString::To8Char(cString::GetFileNameW(sCacheFile)).c_str());
        }
        return;
    }

    //Only load a cache this install wrote itself. One that came with the map (a custom story or
    //full conversion can ship it) is untrusted, and its data goes as it is to Newton's deserializer
    //and into the vertex buffers. The CRC below has a public key, so it only catches damage.
    bool bCRCIsOk = false;
    bool bSignatureIsOk = false;
    {
        cLoadTimerScope loadTimer(eLoadTimer_CacheCheck);
        bSignatureIsOk = CheckMapCacheSignature(&binBuff, bCRCIsOk);
    }
    if(bSignatureIsOk == false)
    {
        Log("Map cache '%s' was not written by this install (or is damaged), rebuilding it\n", cString::To8Char(cString::GetFileNameW(sCacheFile)).c_str());
        return;
    }

    //A cache cut short (crash or full disk while saving) must not reach the Newton loader
    binBuff.GetInt32(); //The CRC, checked together with the signature
    if(bCRCIsOk == false)
    {
        Warning("Map cache '%s' is damaged, rebuilding it\n", cString::To8Char(cString::GetFileNameW(sCacheFile)).c_str());
        return;
    }

    ////////////////////////////////////////
    // General Data
    unsigned long lStartTime = cPlatform::GetApplicationTime();
    mbLoadedCache = true; //Cache is now loaded!

    int lStaticMeshBodyNum = binBuff.GetInt32();
    int lStaticShapeBodyNum = binBuff.GetInt32();
    int lStaticMeshEntities = binBuff.GetInt32();
    mlStaticMeshBodiesCreated = lStaticMeshBodyNum;
    mlStaticMeshEntitiesCreated = lStaticMeshEntities;

    ////////////////////////////////////////
    // Iterate Mesh Bodies
    for(int i = 0; i < lStaticMeshBodyNum; ++i)
    {
        //////////////////////////////////////
        // General properties
        tString sName, sMaterial;
        binBuff.GetString(&sName);
        binBuff.GetString(&sMaterial);
        bool bBlocksLight = binBuff.GetBool();
        bool bColliderCharacer = binBuff.GetBool();

        //int iNewtonSize = binBuff.GetInt32();

        cLoadTimerScope loadTimer(eLoadTimer_Physics);

        //////////////////////////////////////
        // Load Shape
        iCollideShape *pShape = mpCurrentPhysicsWorld->LoadMeshShapeFromBuffer(&binBuff);

        //////////////////////////////////////
        // Create Body
        iPhysicsBody *pBody = mpCurrentPhysicsWorld->CreateBody(sName, pShape);
        pBody->SetMass(0);

        pBody->SetMaterial(mpCurrentPhysicsWorld->GetMaterialFromName(sMaterial));
        pBody->SetBlocksLight(bBlocksLight);
        pBody->SetCollide(!bColliderCharacer); //A character collider only collides with characters
    }

    ////////////////////////////////////////
    // Iterate Shape Bodies
    for(int i = 0; i < lStaticShapeBodyNum; ++i)
    {
        cHplMapShapeBody shapeBody;

        binBuff.GetString(&shapeBody.msMaterial);
        binBuff.GetMatrixf(&shapeBody.m_mtxTransform);
        shapeBody.mbCharCollider = binBuff.GetBool();
        shapeBody.mbBlocksLight = binBuff.GetBool();

        int lColliderNum = binBuff.GetInt32();
        shapeBody.mvColliders.resize(lColliderNum);

        for(size_t i = 0; i < shapeBody.mvColliders.size(); ++i)
        {
            cHplMapShape *pShape = hplNew(cHplMapShape, ());
            shapeBody.mvColliders[i] = pShape;

            pShape->mType = (eCollideShapeType)binBuff.GetInt32();
            binBuff.GetVector3f(&pShape->mvSize);
            binBuff.GetMatrixf(&pShape->m_mtxOffset);
        }

        cLoadTimerScope loadTimer(eLoadTimer_Physics);
        CreateShapeBody(&shapeBody);
    }

    ////////////////////////////////////////
    // Iterate Meshes
    for(int mesh = 0; mesh < lStaticMeshEntities; ++mesh)
    {
        /////////////////////////
        // General Data
        tString sName, sMaterial;
        binBuff.GetString(&sName);
        binBuff.GetString(&sMaterial);
        bool bCastShadows = binBuff.GetBool();
        bool bIOccluder = binBuff.GetBool();

        if(gbLogCacheLoad)
        {
            Log("Mesh %d: '%s' '%s'\n", mesh, sName.c_str(), sMaterial.c_str());
        }

        //////////////////////////////
        // Create mesh and submesh
        cMesh* pMesh = hplNew( cMesh, (sName, asFile, mpResources->GetMaterialManager(), mpResources->GetAnimationManager()) );
        cSubMesh *pSubMesh = pMesh->CreateSubMesh("SubMesh");

        //////////////////
        //Set material
        pSubMesh->SetMaterialName(sMaterial);
        if(sMaterial != "")
        {
            if((mlCurrentFlags & eWorldLoadFlag_FastStaticLoad))
            {
                sMaterial = mpResources->GetMeshManager()->GetFastloadMaterial();
            }

            cMaterial *pMaterial = mpResources->GetMaterialManager()->CreateMaterial(sMaterial);
            pSubMesh->SetMaterial(pMaterial);
        }

        ////////////////////
        // Vertex data
        iVertexBuffer* pVtxBuff = mpGraphics->GetLowLevel()->CreateVertexBuffer(eVertexBufferType_Hardware, eVertexBufferDrawType_Tri,
                                  eVertexBufferUsageType_Static, 0, 0);
        {
            int lVtxNum = binBuff.GetInt32();
            int lVtxTypeNum = binBuff.GetInt32();

            if(gbLogCacheLoad)
            {
                Log(" VertexBuffers num: %d typenum: %d\n", lVtxNum, lVtxTypeNum);
            }

            ////////////////////
            // Get vertex arrays
            for(int i = 0; i < lVtxTypeNum; ++i)
            {
                //Get the settings
                eVertexBufferElement arrayType = (eVertexBufferElement)binBuff.GetShort16();
                eVertexBufferElementFormat elementFormat = (eVertexBufferElementFormat)binBuff.GetShort16();
                int lProgramVarIndex = binBuff.GetInt32();
                int lElementNum = binBuff.GetInt32();
                int lCompressionType = binBuff.GetInt32();

                if(gbLogCacheLoad)
                {
                    Log("   Vtx %d: %d %d %d\n", i, arrayType, lProgramVarIndex, lElementNum);
                }

                //The type indexes fixed size tables in the vertex buffer and the format sets the size
                //of the data that follows, so with an unknown value the rest of the cache can not be read.
                if((int)arrayType < 0 || (int)arrayType >= eVertexBufferElement_LastEnum ||
                   (int)elementFormat < 0 || (int)elementFormat >= eVertexBufferElementFormat_LastEnum)
                {
                    Error("Vertex array %d in '%s' has unknown type %d or format %d! Invalid map cache, stopping cache load\n",
                          i, cString::To8Char(asFile).c_str(), (int)arrayType, (int)elementFormat);
                    hplDelete(pVtxBuff);
                    hplDelete(pMesh);
                    return;
                }

                //Create the array
                pVtxBuff->CreateElementArray(arrayType, elementFormat, lElementNum, lProgramVarIndex);
                pVtxBuff->ResizeArray(arrayType, lVtxNum * lElementNum);

                /////////////////////////
                //Uncompressed: Get and fill the array data
                if(lCompressionType == 0)
                {
                    void *pData = GetVertexBufferWithFormat(pVtxBuff, arrayType, elementFormat);
                    size_t lDataCount = (size_t)(lVtxNum * lElementNum);
                    if(pData == NULL)
                    {
                        Error("Vertex array for element %d is empty or invalid in '%s' - skipping data\n",
                            arrayType, cString::To8Char(asFile).c_str());
                        //Skip the bytes so the rest of the cache stays in sync
                        //('continue' alone left the read position at this array's data)
                        size_t lElementSize = elementFormat == eVertexBufferElementFormat_Byte ? 1 : 4;
                        binBuff.AddPos(lDataCount * lElementSize);
                        continue;
                    }
                    GetBinaryBufferDataWithFormat(&binBuff, pData, lDataCount, elementFormat);
                }
                /////////////////////////
                // Compressed Get Data
                else
                {
                    float *pDestData = pVtxBuff->GetFloatArray(arrayType);
                    int lElemCount = lVtxNum * lElementNum;

                    //////////////////////
                    // Byte Array
                    if(lCompressionType <= 2)
                    {
                        ///////////////
                        //0 - 255 -> 0-1
                        if(lCompressionType == 1)
                        {
                            while(lElemCount > 0)
                            {
                                *pDestData = mpBytePosFloatTable[binBuff.GetUnsignedChar()];

                                ++pDestData;
                                --lElemCount;
                            }
                        }
                        ///////////////
                        //-127 - 127 -> -1 - 1
                        else
                        {
                            while(lElemCount > 0)
                            {
                                *pDestData = mpByteNegPosFloatTable[binBuff.GetUnsignedChar()];

                                ++pDestData;
                                --lElemCount;
                            }
                        }
                    }
                    //////////////////////
                    // Short Array
                    else
                    {
                        while(lElemCount > 0)
                        {
                            *pDestData = mpShortNegPosFloatTable[binBuff.GetUnsignedShort16()];

                            ++pDestData;
                            --lElemCount;
                        }
                    }
                }
            }
        }

        ////////////////////
        //Get Indices
        {
            int lIdxNum =  binBuff.GetInt32();

            if(gbLogCacheLoad)
            {
                Log("Indices: %d\n", lIdxNum);
            }

            pVtxBuff->ResizeIndices(lIdxNum);
            binBuff.GetInt32Array((int*)pVtxBuff->GetIndices(), lIdxNum);
        }

        ///////////////////
        //Compile vertex buffer and set to sub mesh
        pVtxBuff->Compile(0);

        pSubMesh->SetVertexBuffer(pVtxBuff);
        pSubMesh->Compile();

        ///////////////////
        //Create mesh entity
        cMeshEntity *pMeshEntity = mpCurrentWorld->CreateMeshEntity(sName, pMesh, true);
        pMeshEntity->SetRenderFlagBit(eRenderableFlag_ShadowCaster, bCastShadows);
        pMeshEntity->SetIsOccluder(bIOccluder);

        mlstStaticMeshEntities.push_back(pMeshEntity);
    }


    ////////////////////////////////////////
    // Done loading
    Log("  Static objects from cache '%s': %d ms (%d meshes, %d bodies)\n", cString::To8Char(cString::GetFileNameW(sCacheFile)).c_str(),
        cPlatform::GetApplicationTime() - lStartTime, lStaticMeshEntities, lStaticMeshBodyNum);
}

//-----------------------------------------------------------------------

void cWorldLoaderHplMap::SaveCacheFile(const tWString& asFile)
{
#if (defined(__PPC__) || defined(__ppc__))
    return;
#endif
    if(mbLoadedCache)
    {
        return;    //No need to save if cache was loaded!
    }
    //Without the install's key the cache could not be signed, and it would never be loaded
    if(gbMapCacheKeySet == false)
    {
        return;
    }
    //Static objects were not loaded, nothing to cache
    if(mlstStaticMeshEntities.empty() && mlstStaticMeshBodies.empty() && mlstStaticShapeBodies.empty())
    {
        return;
    }

    unsigned long lSaveStartTime = cPlatform::GetApplicationTime();

    size_t iNewtonTotal = 0;
    tWString sCacheFile = cString::SetFileExtW(asFile, msCacheFileExt);

    //Written in small parts. In memory the cache of a large map needs one block of over 100 MB,
    //and with the map loaded a 32 bit program often has no free block of that size.
    cBinaryBuffer binBuff(sCacheFile);
    if(binBuff.BeginSaveStream(MAP_CACHE_ATRIM_CRC_KEY) == false)
    {
        Warning("Couldn't save map cache to '%s' (is the folder read only?)\n", cString::To8Char(sCacheFile).c_str());
        return;
    }

    ////////////////////////////////////////
    // Header
    binBuff.AddInt32(MAP_CACHE_FORMAT_MAGIC_NUMBER);
    binBuff.AddInt32(MAP_CACHE_FORMAT_VERSION_ATRIM);
    binBuff.AddInt32(mpCurrentPhysicsWorld->GetMeshShapeBufferVersion());

    //Space for the signature, set when all data is added. Without it the cache is never loaded, so a
    //file that is cut short by a crash does no harm.
    size_t lSignaturePos = binBuff.GetPos();
    char vNoSignature[kMapCacheSignatureSize];
    memset(vNoSignature, 0, sizeof(vNoSignature));
    binBuff.AddCharArray(vNoSignature, kMapCacheSignatureSize);

    binBuff.AddCRC_Begin();

    ////////////////////////////////////////
    // General Data
    binBuff.AddInt32((int)mlstStaticMeshBodies.size());
    binBuff.AddInt32((int)mlstStaticShapeBodies.size());
    binBuff.AddInt32((int)mlstStaticMeshEntities.size());

    ////////////////////////////////////////
    // Iterate Mesh Bodies
    for(tPhysicsBodyListIt it = mlstStaticMeshBodies.begin(); it != mlstStaticMeshBodies.end(); ++it)
    {
        size_t iNewtonStart;
        iPhysicsBody *pBody = *it;

        binBuff.AddString(pBody->GetName());
        binBuff.AddString(pBody->GetMaterial() ? pBody->GetMaterial()->GetName() : "");
        binBuff.AddBool(pBody->GetBlocksLight());
        binBuff.AddBool(pBody->GetCollide() == false); //If it is a character collider

        // Marker for size of newton blob
        //binBuff.AddInt32(0);
        iNewtonStart = binBuff.GetPos();
        mpCurrentPhysicsWorld->SaveMeshShapeToBuffer(pBody->GetShape(), &binBuff);
        //binBuff.SetInt32(binBuff.GetPos()-iNewtonStart, iNewtonStart-4);
        iNewtonTotal += binBuff.GetPos() - iNewtonStart;
        if (gbLog)
        {
            Log("Newton: %d, %d\n", iNewtonStart, binBuff.GetPos() - iNewtonStart);
        }
    }
    if (gbLog)
    {
        Log("Newton Total: %d\n", iNewtonTotal);
    }

    ////////////////////////////////////////
    // Iterate Mesh Bodies
    for(tHplMapShapeBodyListIt it = mlstStaticShapeBodies.begin(); it != mlstStaticShapeBodies.end(); ++it)
    {
        cHplMapShapeBody *pShapeBody = *it;

        binBuff.AddString(pShapeBody->msMaterial);
        binBuff.AddMatrixf(pShapeBody->m_mtxTransform);
        binBuff.AddBool(pShapeBody->mbCharCollider);
        binBuff.AddBool(pShapeBody->mbBlocksLight);

        binBuff.AddInt32((int)pShapeBody->mvColliders.size());

        for(size_t i = 0; i < pShapeBody->mvColliders.size(); ++i)
        {
            cHplMapShape *pShape = pShapeBody->mvColliders[i];

            binBuff.AddInt32(pShape->mType);
            binBuff.AddVector3f(pShape->mvSize);
            binBuff.AddMatrixf(pShape->m_mtxOffset);
        }
    }

    ////////////////////////////////////////
    // Iterate Meshes
    for(tMeshEntityListIt it = mlstStaticMeshEntities.begin(); it != mlstStaticMeshEntities.end(); ++it)
    {
        //////////////////////////////
        // Get Data
        cMeshEntity *pEntity = *it;
        cSubMeshEntity *pSubEnt = pEntity->GetSubMeshEntity(0);
        cSubMesh *pSubMesh = pSubEnt->GetSubMesh();
        iVertexBuffer *pVtxBuff = pSubMesh->GetVertexBuffer();

        ////////////////////////////
        //Add variables
        binBuff.AddString(pEntity->GetName());
        binBuff.AddString(pSubMesh->GetMaterialName());
        binBuff.AddBool(pSubEnt->GetRenderFlagBit(eRenderableFlag_ShadowCaster));
        binBuff.AddBool(pSubEnt->IsOccluder());

        ////////////////////////////
        //Add Vertices
        {
            int lVtxNum =  pVtxBuff->GetVertexNum();
            binBuff.AddInt32(lVtxNum);

            //////////////////////////////
            // Calculate the number of vertex buffer types
            int lVtxTypeNum =  0;
            for(int i = 0; i < eVertexBufferElement_LastEnum; i++)
            {
                eVertexBufferElement arrayType = (eVertexBufferElement)i;

                if(pVtxBuff->GetElementNum((eVertexBufferElement)i) > 0)
                {
                    ++lVtxTypeNum;
                }
            }
            binBuff.AddInt32(lVtxTypeNum);

            //////////////////////////////
            // Iterate the Vertices
            for(int i = 0; i < eVertexBufferElement_LastEnum; i++)
            {
                eVertexBufferElement arrayType = (eVertexBufferElement)i;

                if(pVtxBuff->GetElementNum(arrayType) <= 0)
                {
                    continue;
                }

                int lElementNum = pVtxBuff->GetElementNum(arrayType);
                eVertexBufferElementFormat elementFormat = pVtxBuff->GetElementFormat(arrayType);

                binBuff.AddShort16(arrayType);
                binBuff.AddShort16(elementFormat);
                binBuff.AddInt32(pVtxBuff->GetElementProgramVarIndex(arrayType));
                binBuff.AddInt32(lElementNum);

                ////////////////////////////////////
                //Determine compression type
                //0=none, 1= 0-1->byte, 2= -1-1->byte 3=-1-1->short
                int lCompressionType = 0;
                if(arrayType == eVertexBufferElement_Color0)
                {
                    lCompressionType = 1;
                }
                //16 bit, so cached normals light the same as freshly built ones
                if(arrayType == eVertexBufferElement_Normal || arrayType == eVertexBufferElement_Texture1Tangent)
                {
                    lCompressionType = 3;
                }

                binBuff.AddInt32(lCompressionType);

                ////////////////////////////////////
                //Add Uncompressed data
                if(lCompressionType == 0)
                {
                    void *pData = GetVertexBufferWithFormat(pVtxBuff, arrayType, elementFormat);
                    size_t lDataCount = (size_t)(lVtxNum * lElementNum);
                    if(pData == NULL)
                    {
                        Error("Vertex array for element %d is empty or invalid in '%s' - writing zeros\n",
                            arrayType, cString::To8Char(asFile).c_str());
                        //The array header is already written above, so write placeholder data of the
                        //same size, otherwise the loader reads the next array's header as data.
                        size_t lElementSize = elementFormat == eVertexBufferElementFormat_Byte ? 1 : 4;
                        size_t lZeroBytes = lDataCount * lElementSize;
                        if(lZeroBytes > 0)
                        {
                            std::vector<char> vZeros(lZeroBytes, 0);
                            binBuff.AddCharArray(&vZeros[0], lZeroBytes);
                        }
                        continue;
                    }
                    AddBinaryBufferDataWithFormat(&binBuff, pData, lDataCount, elementFormat);
                }
                ////////////////////////////////////
                //Add Compressed data
                else
                {
                    float *pData = pVtxBuff->GetFloatArray(arrayType);
                    int lElementCount = lElementNum * lVtxNum;

                    while(lElementCount > 0)
                    {
                        switch(lCompressionType)
                        {
                        case 1:
                        {
                            unsigned char lChar = (unsigned char)cMath::FastPositiveFloatToInt(*pData * 255.0f);
                            binBuff.AddUnsignedChar(lChar);
                            break;
                        }
                        case 2:
                        {
                            char lChar = (char)cMath::FastPosAndNegFloatToInt(*pData * 127.0f);
                            binBuff.AddChar(lChar);
                            break;
                        }
                        case 3:
                        {
                            short lX = (short)cMath::FastPosAndNegFloatToInt(*pData * 32767.0f);
                            binBuff.AddShort16(lX);
                            break;
                        }
                        }

                        ++pData;
                        --lElementCount;
                    }
                }
            }
        }

        ////////////////////////////
        //Add Indices
        {
            int lIdxNum =  pVtxBuff->GetIndexNum();

            binBuff.AddInt32(lIdxNum);
            binBuff.AddInt32Array((int*)pVtxBuff->GetIndices(), lIdxNum);
        }
    }

    ////////////////////////////////////////
    // Save
    binBuff.AddCRC_End(MAP_CACHE_ATRIM_CRC_KEY);

    size_t lCacheSize = binBuff.GetSize();
    bool bRet = binBuff.EndSaveStream();

    //Read it back for the signature, this also makes sure that it was written correctly
    unsigned char vSignature[kMapCacheSignatureSize];
    if(bRet)
    {
        bool bCRCIsOk = false;
        bRet = binBuff.LoadStream() && binBuff.GetSize() == lCacheSize &&
               GetMapCacheSignature(&binBuff, lSignaturePos, vSignature, bCRCIsOk) && bCRCIsOk;
        binBuff.CloseStream();
    }
    if(bRet)
    {
        FILE *pFile = cPlatform::OpenFile(sCacheFile, _W("r+b"));
        bRet = pFile != NULL;
        if(pFile)
        {
            bRet = fseek(pFile, (long)lSignaturePos, SEEK_SET) == 0 &&
                   fwrite(vSignature, 1, kMapCacheSignatureSize, pFile) == kMapCacheSignatureSize;
            bRet = fclose(pFile) == 0 && bRet;
        }
    }

    if(bRet == false)
    {
        cPlatform::RemoveFile(sCacheFile);
        Warning("Couldn't save map cache to '%s' (is the disk full?)\n", cString::To8Char(sCacheFile).c_str());
    }
    else
    {
        Log("Saved map cache '%s' (%d KB) in %d ms\n", cString::To8Char(cString::GetFileNameW(sCacheFile)).c_str(),
            (int)(lCacheSize / 1024), cPlatform::GetApplicationTime() - lSaveStartTime);
    }
}

//-----------------------------------------------------------------------

//The count and the ids come from the map file, which can be broken or untrusted (custom stories).
static void LoadFileIndex(cXmlElement* apXmlContents, const tString& asElementName, tStringVec& avFiles)
{
    const int lMaxFiles = 65536;

    //Do not keep the files of the previous map
    avFiles.clear();

    cXmlElement* pXmlFileIndex = apXmlContents->GetFirstElement(asElementName);
    if(pXmlFileIndex == NULL)
    {
        return;
    }

    int lFileCount = pXmlFileIndex->GetAttributeInt("NumOfFiles", 0);
    if(lFileCount < 0 || lFileCount > lMaxFiles)
    {
        Error("Invalid number of files (%d) in '%s'!\n", lFileCount, asElementName.c_str());
        return;
    }
    avFiles.resize(lFileCount);

    cXmlNodeListIterator it = pXmlFileIndex->GetChildIterator();
    while(it.HasNext())
    {
        cXmlElement* pXmlFileIdx = it.Next()->ToElement();

        int lIdx = pXmlFileIdx->GetAttributeInt("Id", 0);
        if(lIdx < 0 || lIdx >= lFileCount)
        {
            Error("File id %d in '%s' is out of bounds, skipping it!\n", lIdx, asElementName.c_str());
            continue;
        }

        avFiles[lIdx] = pXmlFileIdx->GetAttributeString("Path", "");
    }
}

void cWorldLoaderHplMap::LoadFileIndicies(cXmlElement* apXmlContents)
{
    LoadFileIndex(apXmlContents, "FileIndex_Decals", mvFileIndices_Decals);
    LoadFileIndex(apXmlContents, "FileIndex_Entities", mvFileIndices_Entities);
    LoadFileIndex(apXmlContents, "FileIndex_StaticObjects", mvFileIndices_StaticObjects);
}

//-----------------------------------------------------------------------

void cWorldLoaderHplMap::LoadStaticObjects(cXmlElement* apXmlContents)
{
    unsigned long lStartTime;
    unsigned long lDeltaTime;

    /////////////////////////////////
    //Create and setup mesh data
    cRenderableContainer_BoxTree* pTempContainer = hplNew( cRenderableContainer_BoxTree, () );

    //TODO: These vars need to be tweaked!
    pTempContainer->SetMinLeafObjects(200);//12);
    pTempContainer->SetMinSideLength(3);//3.0f);
    pTempContainer->SetMaxSideLength(30);//3.0f);
    pTempContainer->SetMaxIntersectionAmount(0.03f);
    pTempContainer->SetMaxVolumeCalcObjects(400);
    pTempContainer->SetMinForceIntersectionRelativeSize(0.8f);

    tMeshEntityList lstMeshEntities;

    mlCombinedMeshNameCount = 0;
    mlCombinedBodyNameCount = 0;

    /////////////////////////////////
    //Create and setup

    if(mlCurrentFlags & eWorldLoadFlag_FastStaticLoad)
    {
        mpResources->GetMeshManager()->SetUseFastloadMaterial(true);
    }

    /////////////////////////////////
    //Iterate and load static objects to a container
    lStartTime = cPlatform::GetApplicationTime();
    cXmlElement* pXmlStaticObjects = apXmlContents->GetFirstElement("StaticObjects");
    cXmlNodeListIterator it = pXmlStaticObjects->GetChildIterator();
    int lStaticCount = CountChildren(pXmlStaticObjects);
    int lStaticIdx = 0;
    while(it.HasNext())
    {
        cXmlElement* pXmlEntity = it.Next()->ToElement();

        ReportProgressRange(0.10f, 0.30f, lStaticIdx++, lStaticCount);
        CreateStaticObjectEntity(pXmlEntity, lstMeshEntities, pTempContainer);
    }
    ReportProgress(0.30f);
    lDeltaTime = cPlatform::GetApplicationTime() - lStartTime;
    if(gbLogTiming)
    {
        Log("    MeshEntity Loading: %d ms\n", lDeltaTime);
    }

    ///////////////////////////////////////
    //Iterate and load primitives
    cXmlElement* pXmlPrimitives = apXmlContents->GetFirstElement("Primitives");
    if(pXmlPrimitives)
    {
        lStartTime = cPlatform::GetApplicationTime();
        cXmlNodeListIterator primIt = pXmlPrimitives->GetChildIterator();
        int lPrimCount = CountChildren(pXmlPrimitives);
        int lPrimIdx = 0;
        while(primIt.HasNext())
        {
            cXmlElement* pXmlEntity = primIt.Next()->ToElement();

            ReportProgressRange(0.30f, 0.33f, lPrimIdx++, lPrimCount);
            CreatePrimitive(pXmlEntity, lstMeshEntities, pTempContainer);
        }
        lDeltaTime = cPlatform::GetApplicationTime() - lStartTime;
        if(gbLogTiming)
        {
            Log("    Primitive Loading: %d ms\n", lDeltaTime);
        }
    }

    ///////////////////////////////////////
    //Iterate and load decals (skip when fast loading!)
    cXmlElement* pXmlDecals = apXmlContents->GetFirstElement("Decals");
    if(pXmlDecals && !(mlCurrentFlags & eWorldLoadFlag_FastStaticLoad))
    {
        lStartTime = cPlatform::GetApplicationTime();
        cXmlNodeListIterator decalIt = pXmlDecals->GetChildIterator();
        int lDecalCount = CountChildren(pXmlDecals);
        int lDecalIdx = 0;
        while(decalIt.HasNext())
        {
            cXmlElement* pXmlEntity = decalIt.Next()->ToElement();

            ReportProgressRange(0.33f, 0.36f, lDecalIdx++, lDecalCount);
            CreateDecal(pXmlEntity, lstMeshEntities, pTempContainer);
        }
        lDeltaTime = cPlatform::GetApplicationTime() - lStartTime;
        if(gbLogTiming)
        {
            Log("    Decal Loading: %d ms\n", lDeltaTime);
        }
    }


    if(mlCurrentFlags & eWorldLoadFlag_FastStaticLoad)
    {
        mpResources->GetMeshManager()->SetUseFastloadMaterial(false);
    }

    ///////////////////////////////////////
    //Iterate and combine groups
    cXmlElement* pXmlObjectCombos = apXmlContents->GetFirstElement("StaticObjectCombos");
    if(pXmlObjectCombos)
    {
        lStartTime = cPlatform::GetApplicationTime();
        cXmlNodeListIterator comboIt = pXmlObjectCombos->GetChildIterator();
        int lComboCount = CountChildren(pXmlObjectCombos);
        int lComboIdx = 0;
        while(comboIt.HasNext())
        {
            cXmlElement* pXmlCombo = comboIt.Next()->ToElement();

            ReportProgressRange(0.36f, 0.40f, lComboIdx++, lComboCount);
            CreateStaticObjectCombo(pXmlCombo, lstMeshEntities, pTempContainer);
        }
        lDeltaTime = cPlatform::GetApplicationTime() - lStartTime;
        if(gbLogTiming)
        {
            Log("    Object Combining: %d ms\n", lDeltaTime);
        }
    }

    ///////////////////////////////////////
    //Compile the container
    //Log(" ==================== COMPILING BEGIN ===========================\n");
    ReportProgress(0.40f);
    lStartTime = cPlatform::GetApplicationTime();
    pTempContainer->Compile();
    lDeltaTime = cPlatform::GetApplicationTime() - lStartTime;
    if(gbLogTiming)
    {
        Log("    Compilation: %d ms\n", lDeltaTime);
    }
    //Log(" ==================== COMPILING END ===========================\n");

    /////////////////////////////////
    //Go through all leaves of the container, and combine objects found there.
    ReportProgress(0.42f);
    lStartTime = cPlatform::GetApplicationTime();
    IterateLeafNodesAndBuildMeshes(pTempContainer->GetRoot());
    ReportProgress(0.50f);
    lDeltaTime = cPlatform::GetApplicationTime() - lStartTime;
    if(gbLogTiming)
    {
        Log("    Combining: %d ms\n", lDeltaTime);
        Log("     Sorting: %d ms\n", mlSortingTimeTotal);
        Log("     Meshes: %d ms\n", mlCombineMeshTimeTotal);
        Log("     Bodies: %d ms\n", mlCombineBodyTimeTotal);
    }

    /////////////////////////////////
    //Clean up
    STLDeleteAll(lstMeshEntities);
    STLDeleteAll(mlstTempStaticUserData);
    hplDelete(pTempContainer);
}

//-----------------------------------------------------------------------

static bool SortStaticSubMeshesForMeshes(iRenderable* apObjectDataA, iRenderable* apObjectDataB)
{
    //Is shadow caster check
    if(    apObjectDataA->GetRenderFlagBit(eRenderableFlag_ShadowCaster) !=
            apObjectDataB->GetRenderFlagBit(eRenderableFlag_ShadowCaster))
    {
        return    apObjectDataA->GetRenderFlagBit(eRenderableFlag_ShadowCaster) <
                  apObjectDataB->GetRenderFlagBit(eRenderableFlag_ShadowCaster);
    }
    //Occluder check
    if(	apObjectDataA->IsOccluder() != apObjectDataB->IsOccluder())
    {
        return	apObjectDataA->IsOccluder() < apObjectDataB->IsOccluder();
    }
    //Material check
    if( apObjectDataA->GetMaterial() != apObjectDataB->GetMaterial())
    {
        return apObjectDataA->GetMaterial() < apObjectDataB->GetMaterial();
    }

    return apObjectDataA->GetVertexBuffer() < apObjectDataB->GetVertexBuffer();
}

//-----------------------------------------------------------------------

static bool SortStaticSubMeshesForBodies(const cHplMapPhysicsObject& aObjectDataA, const cHplMapPhysicsObject& aObjectDataB)
{
    //Is shadow caster check
    if(    aObjectDataA.mpObject->GetRenderFlagBit(eRenderableFlag_ShadowCaster) !=
            aObjectDataB.mpObject->GetRenderFlagBit(eRenderableFlag_ShadowCaster))
    {
        return    aObjectDataA.mpObject->GetRenderFlagBit(eRenderableFlag_ShadowCaster) <
                  aObjectDataB.mpObject->GetRenderFlagBit(eRenderableFlag_ShadowCaster);
    }
    //Material check
    //Check if next object is not part of sequence, if so combine current sequence.
    if( aObjectDataA.mpPhysicsMaterial != aObjectDataB.mpPhysicsMaterial)
    {
        return aObjectDataA.mpPhysicsMaterial < aObjectDataB.mpPhysicsMaterial;
    }

    //Char collider or not
    if( aObjectDataA.mbCharCollider  != aObjectDataB.mbCharCollider)
    {
        return aObjectDataA.mbCharCollider < aObjectDataB.mbCharCollider;
    }

    return aObjectDataA.mpObject->GetVertexBuffer() < aObjectDataB.mpObject->GetVertexBuffer();
}

//-----------------------------------------------------------------------

void cWorldLoaderHplMap::IterateLeafNodesAndBuildMeshes(iRenderableContainerNode *apNode)
{
    ////////////////////////
    //Iterate children
    if(apNode->HasChildNodes())
    {
        tRenderableContainerNodeListIt childIt = apNode->GetChildNodeList()->begin();
        for(; childIt != apNode->GetChildNodeList()->end(); ++childIt)
        {
            iRenderableContainerNode *pChildNode = *childIt;
            IterateLeafNodesAndBuildMeshes(pChildNode);
        }
    }

    /////////////////////////////
    //Iterate objects
    if(apNode->HasObjects())
    {
        CombineAndCreateMeshesAndPhysics(apNode->GetObjectList());
    }
}

//-----------------------------------------------------------------------

void cWorldLoaderHplMap::CombineAndCreateMeshesAndPhysics(tRenderableList *apObjectList)
{
    unsigned long lStartTime;
    lStartTime = cPlatform::GetApplicationTime();

    bool bCreateBodies = !mbLoadedCache;

    ////////////////////
    //Set up vectors
    tRenderableVec vMeshObjects;
    std::vector<cHplMapPhysicsObject> vPhysicsObjects;

    vMeshObjects.resize(apObjectList->size());
    if(bCreateBodies)
    {
        vPhysicsObjects.resize(apObjectList->size());
    }

    if(gbLog)
    {
        Log("Trying to combine %d objects for list %d\n", vMeshObjects.size(), apObjectList);
    }

    ////////////////////
    //Iterate the objects and add to vector
    tRenderableListIt it = apObjectList->begin();
    for(int i = 0; it != apObjectList->end(); ++it, ++i)
    {
        iRenderable *pObject = *it;

        if(gbLog)
        {
            Log("  Adding '%s'\n", pObject->GetName().c_str());
        }

        /////////////////////
        //Preload and save physics material
        iPhysicsMaterial *pPhysicsMat = NULL;
        if(pObject->GetMaterial())
        {
            const tString& sMat = pObject->GetMaterial()->GetPhysicsMaterial();
            if(sMat != "")
            {
                pPhysicsMat = mpCurrentPhysicsWorld->GetMaterialFromName(sMat);
            }
        }

        /////////////////////
        //Set object to arrays
        vMeshObjects[i] = pObject;

        if(bCreateBodies)
        {
            cSubMeshEntity *pSubEnt = static_cast<cSubMeshEntity *>(pObject);
            cHplMapStaticUserData* pUserData = (cHplMapStaticUserData*)pSubEnt->GetUserData();

            vPhysicsObjects[i].mpObject = pSubEnt;
            vPhysicsObjects[i].mpPhysicsMaterial = pPhysicsMat;
            vPhysicsObjects[i].mpUserData = pUserData;
            vPhysicsObjects[i].mbCharCollider = pUserData->mbCharCollider;

            //Log("'%s': charcollider: %d\n", vPhysicsObjects[i].mpObject->GetName().c_str(), vPhysicsObjects[i].mbCharCollider);
        }
    }

    ////////////////////
    //Sort the objects
    if(gbLog)
    {
        Log(" Sorting objects!\n");
    }
    std::sort(vMeshObjects.begin(), vMeshObjects.end(), SortStaticSubMeshesForMeshes);
    std::sort(vPhysicsObjects.begin(), vPhysicsObjects.end(), SortStaticSubMeshesForBodies);

    mlSortingTimeTotal += cPlatform::GetApplicationTime() - lStartTime;

    ////////////////////
    // Create Meshes
    //  Iterate and combine when a found of combinable objects are found
    lStartTime = cPlatform::GetApplicationTime();
    if(gbLog)
    {
        Log(" Check for mesh combination sequences!\n");
    }

    int lFirstInSequence = 0; //Index of first object to be combined.
    for(size_t i = 0; i < vMeshObjects.size(); ++i)
    {
        iRenderable *pMeshObject = vMeshObjects[i];


        if(gbLog) Log("  %d Checking '%s', material: %d, cast shadows: %d\n", i, pMeshObject->GetName().c_str(),
                          pMeshObject->GetMaterial(),
                          pMeshObject->GetRenderFlagBit(eRenderableFlag_ShadowCaster));

        ////////////////////////
        //Check so this is not the last element in array
        if(i < vMeshObjects.size() - 1)
        {
            ////////////////////////////////////
            //Get the next object
            iRenderable *pNextObject = vMeshObjects[i + 1];
            cSubMeshEntity *pNextSubEnt = static_cast<cSubMeshEntity *>(pNextObject);
            cHplMapStaticUserData *pNextObjectUserData = (cHplMapStaticUserData*)pNextSubEnt->GetUserData();

            ////////////////////////////////////////
            //Check if next object is not part of sequence, if so combine current sequence.
            if(    pNextObject->GetMaterial() != pMeshObject->GetMaterial() ||
                    pNextObject->GetRenderFlagBit(eRenderableFlag_ShadowCaster) != pMeshObject->GetRenderFlagBit(eRenderableFlag_ShadowCaster) ||
                    pNextObject->IsOccluder() != pMeshObject->IsOccluder() ||
                    pNextObjectUserData->mbCombine == false)
            {
                CombineObjectsAndCreateMeshEntity(vMeshObjects, lFirstInSequence, (int) i);
                lFirstInSequence = (int)i + 1;
            }
        }
        ////////////////////////
        //If last just combine all left.
        else
        {
            CombineObjectsAndCreateMeshEntity(vMeshObjects, lFirstInSequence, (int)i);
        }
    }
    mlCombineMeshTimeTotal += cPlatform::GetApplicationTime() - lStartTime;

    ////////////////////
    // Create Physics Bodies
    //  Iterate physics, combine and create!
    if(bCreateBodies == false)
    {
        return;
    }

    const int lIndexCountLimit = 50000;
    int lIndexCount = 0;
    lStartTime = cPlatform::GetApplicationTime();
    if(gbLog)
    {
        Log(" Check for body combination sequences!\n");
    }
    lFirstInSequence = 0;
    for(size_t i = 0; i < vPhysicsObjects.size(); ++i)
    {
        cHplMapPhysicsObject& physicsObject = vPhysicsObjects[i];

        if(physicsObject.mpUserData->mbCollides)
        {
            lIndexCount += physicsObject.mpObject->GetVertexBuffer()->GetIndexNum();
        }

        if(gbLog) Log("  %d Checking '%s', physics material: %d\n", i, physicsObject.mpObject->GetName().c_str(),
                          physicsObject.mpPhysicsMaterial);

        ////////////////////////
        //Check so this is not the last element in array
        if(i < vMeshObjects.size() - 1)
        {
            cHplMapPhysicsObject& nextObject = vPhysicsObjects[i + 1];

            ///////////////////////////////
            //Check if next object is not part of sequence, if so combine current sequence.
            //Also check if max number of polys are now reached, if so compile too!
            if(    lIndexCount > lIndexCountLimit ||
                    nextObject.mbCharCollider != physicsObject.mbCharCollider ||
                    nextObject.mpPhysicsMaterial != physicsObject.mpPhysicsMaterial ||
                    nextObject.mpObject->GetRenderFlagBit(eRenderableFlag_ShadowCaster) != physicsObject.mpObject->GetRenderFlagBit(eRenderableFlag_ShadowCaster))
            {
                CombineObjectsAndCreatePhysics(vPhysicsObjects, lFirstInSequence, (int) i);
                lFirstInSequence = (int)i + 1;
                lIndexCount = 0;
            }
        }
        ////////////////////////
        //If last just combine all left.
        else
        {
            CombineObjectsAndCreatePhysics(vPhysicsObjects, lFirstInSequence, (int)i);
        }
    }
    mlCombineBodyTimeTotal += cPlatform::GetApplicationTime() - lStartTime;
}

//-----------------------------------------------------------------------

struct cVertexDataArray
{
    eVertexBufferElement mType;
    int mlElementNum;
};

void cWorldLoaderHplMap::CombineObjectsAndCreateMeshEntity(tRenderableVec &avObjects, int alFirstIdx, int alLastIdx)
{
    if(gbLog)
    {
        Log("  Combining objects %d -> %d\n", alFirstIdx, alLastIdx);
    }

    ///////////////////////////////////////////
    //Iterate objects to get the total amount of vertex data
    int lTotalVtxAmount = 0;
    int lTotalIdxAmount = 0;
    tString sName = "CombinedObjects" + cString::ToString(mlCombinedMeshNameCount);
    for(int i = alFirstIdx; i <= alLastIdx; ++i)
    {
        //Check if the sub mesh is visible, else skip
        cHplMapStaticUserData*pUserData = (cHplMapStaticUserData*)static_cast<cSubMeshEntity*>(avObjects[i])->GetUserData();
        if(pUserData->mbVisible == false)
        {
            continue;
        }

        //Check add the vertex num and index num from vertex buffer
        iVertexBuffer *pVtxBuffer = avObjects[i]->GetVertexBuffer();

        lTotalVtxAmount += pVtxBuffer->GetVertexNum();
        lTotalIdxAmount += pVtxBuffer->GetIndexNum();

        if(gbLog)
        {
            Log("   '%s' has %d vtx and %d idx\n", avObjects[i]->GetName().c_str(), pVtxBuffer->GetVertexNum(), pVtxBuffer->GetIndexNum());
        }
    }
    if(gbLog)
    {
        Log("   Total amount %d vtx and %d idx\n", lTotalVtxAmount, lTotalIdxAmount);
    }

    ///////////////////////////////////////////
    //If no vertices, return and skip creation
    if(lTotalVtxAmount <= 0 || lTotalIdxAmount <= 0)
    {
        return;
    }

    //Increase the name count
    mlCombinedMeshNameCount++;

    ///////////////////////////////////////////
    //Create the vertex buffer (skipping color!)
    iVertexBuffer *pVtxBuffer = mpGraphics->GetLowLevel()->CreateVertexBuffer(eVertexBufferType_Hardware, eVertexBufferDrawType_Tri,
                                eVertexBufferUsageType_Static, lTotalVtxAmount, lTotalIdxAmount);

    //Set up what data arrays to use
    const int lDataArrayNum = 5;
    cVertexDataArray lDataArrayTypes[lDataArrayNum] =
    {
        {eVertexBufferElement_Position, 4},
        {eVertexBufferElement_Normal, 3},
        {eVertexBufferElement_Color0, 4},
        {eVertexBufferElement_Texture0, 3},
        {eVertexBufferElement_Texture1Tangent, 4}
    };
    float *pDataArray[lDataArrayNum];

    //Set up the data arrays
    for(int i = 0; i < lDataArrayNum; ++i)
    {
        pVtxBuffer->CreateElementArray(lDataArrayTypes[i].mType, eVertexBufferElementFormat_Float, lDataArrayTypes[i].mlElementNum);
        pVtxBuffer->ResizeArray(lDataArrayTypes[i].mType, lTotalVtxAmount * lDataArrayTypes[i].mlElementNum);
        pDataArray[i] = pVtxBuffer->GetFloatArray(lDataArrayTypes[i].mType);
    }

    //Set up and get indices
    pVtxBuffer->ResizeIndices(lTotalIdxAmount);
    unsigned int *pIndexArray = pVtxBuffer->GetIndices();

    ///////////////////////////////////////////
    //Fill vertex buffer with data
    int lIdxOffset = 0;
    for(int vtxbuffer = alFirstIdx; vtxbuffer <= alLastIdx; ++vtxbuffer)
    {
        //Check if the sub mesh is visible, else skip
        cHplMapStaticUserData*pUserData = (cHplMapStaticUserData*)static_cast<cSubMeshEntity*>(avObjects[vtxbuffer])->GetUserData();
        if(pUserData->mbVisible == false)
        {
            continue;
        }

        iRenderable *pObject = avObjects[vtxbuffer];

        if(gbLog)
        {
            Log("   Copying data from '%s'\n", pObject->GetName().c_str());
        }

        /////////////////////////////////////
        // Create a copy of the vertex buffer and transform it according to object
        iVertexBuffer *pSubVtxBuffer = pObject->GetVertexBuffer();
        iVertexBuffer *pTransformedVtxBuffer = pSubVtxBuffer->CreateCopy(    eVertexBufferType_Software, eVertexBufferUsageType_Static,
                                               pSubVtxBuffer->GetVertexElementFlags());
        pTransformedVtxBuffer->Transform(pObject->GetWorldMatrix());

        //////////////////////////////////////////////////
        //Copy to each data array and increase the data pointer
        for(int i = 0; i < lDataArrayNum; ++i)
        {
            int lAmount = lDataArrayTypes[i].mlElementNum * pTransformedVtxBuffer->GetVertexNum();
            if(gbLog)
            {
                Log("    copy from data %d: %d elements\n", i, lAmount);
            }

            //A mesh can lack an array or have it in another layout (from a broken or crafted file).
            //Fill in a default then (white for color, else zero) instead of reading through it.
            float *pSrcData = pTransformedVtxBuffer->GetFloatArray(lDataArrayTypes[i].mType);
            if(pSrcData && pTransformedVtxBuffer->GetElementNum(lDataArrayTypes[i].mType) == lDataArrayTypes[i].mlElementNum)
            {
                memcpy(pDataArray[i], pSrcData, lAmount * sizeof(float));
            }
            else
            {
                float fDefault = lDataArrayTypes[i].mType == eVertexBufferElement_Color0 ? 1.0f : 0.0f;
                for(int j = 0; j < lAmount; ++j)
                {
                    pDataArray[i][j] = fDefault;
                }
            }

            pDataArray[i] += lAmount;
        }

        //////////////////////////////////////////////
        //Copy to index array (using offset from previous max) and increase index pointer and offset
        unsigned int *pTransIdxArray = pTransformedVtxBuffer->GetIndices();
        for(int i = 0; i < pTransformedVtxBuffer->GetIndexNum(); ++i)
        {
            pIndexArray[i] = pTransIdxArray[i] + lIdxOffset;
        }

        lIdxOffset += pTransformedVtxBuffer->GetVertexNum();
        pIndexArray += pTransformedVtxBuffer->GetIndexNum();

        hplDelete(pTransformedVtxBuffer);
    }

    ///////////////////////
    // All meshes batched into one buffer, compile it.
    pVtxBuffer->Compile(0);

    ///////////////////////////////////////////
    //Create the mesh
    iRenderable *pFirstObject = avObjects[alFirstIdx];
    cSubMeshEntity *pFirstSubEnt = static_cast<cSubMeshEntity *>(pFirstObject);
    cMesh *pMesh = hplNew( cMesh, (sName, _W(""), mpResources->GetMaterialManager(), mpResources->GetAnimationManager()) );

    cSubMesh *pSubMesh = pMesh->CreateSubMesh("SubMesh");

    //Set the vertex buffer
    pSubMesh->SetVertexBuffer(pVtxBuffer);

    //Set material
    cMaterial *pMaterial = pFirstObject->GetMaterial();
    if(pMaterial)
    {
        pMaterial->IncUserCount();
        pSubMesh->SetMaterial(pMaterial);
    }
    pSubMesh->SetMaterialName(pFirstSubEnt->GetSubMesh()->GetMaterialName());

    //Compile
    pSubMesh->Compile();

    ///////////////////////////////////////////
    //Create the mesh entity
    cMeshEntity *pMeshEntity = mpCurrentWorld->CreateMeshEntity(sName, pMesh, true);

    //Set up variables
    pMeshEntity->SetRenderFlagBit(eRenderableFlag_ShadowCaster, pFirstObject->GetRenderFlagBit(eRenderableFlag_ShadowCaster));
    pMeshEntity->SetIsOccluder(pFirstObject->IsOccluder());

    //Add to list
    mlstStaticMeshEntities.push_back(pMeshEntity);
    mlStaticMeshEntitiesCreated++;
}

//-----------------------------------------------------------------------

void cWorldLoaderHplMap::CombineObjectsAndCreatePhysics(std::vector<cHplMapPhysicsObject> &avObjects, int alFirstIdx, int alLastIdx)
{
    if(gbLog)
    {
        Log("  Combining objects %d -> %d\n", alFirstIdx, alLastIdx);
    }
    const int lMaxIndices = 30;

    ///////////////////////////////////////////
    //Iterate objects to get the total amount of vertex data
    int lTotalVtxAmount = 0;
    int lTotalIdxAmount = 0;
    tString sName = "CombinedObjects" + cString::ToString(mlCombinedBodyNameCount);
    for(int i = alFirstIdx; i <= alLastIdx; ++i)
    {
        if(avObjects[i].mpUserData->mbCollides == false)
        {
            continue;
        }

        iVertexBuffer *pVtxBuffer = avObjects[i].mpObject->GetVertexBuffer();

        //Do a special debug test and skip highpoly entities, loading the map faster.
        if((mlCurrentFlags & eWorldLoadFlag_FastPhysicsLoad) && pVtxBuffer->GetIndexNum() > lMaxIndices)
        {
            continue;
        }


        lTotalVtxAmount += pVtxBuffer->GetVertexNum();
        lTotalIdxAmount += pVtxBuffer->GetIndexNum();

        if(gbLog)
        {
            Log("   '%s' has %d vtx and %d idx\n", avObjects[i].mpObject->GetName().c_str(), pVtxBuffer->GetVertexNum(), pVtxBuffer->GetIndexNum());
        }
    }
    if(gbLog)
    {
        Log("   Total amount %d vtx and %d idx\n", lTotalVtxAmount, lTotalIdxAmount);
    }

    ///////////////////////////////////////////
    //If no vertex buffers, then just exit
    if(lTotalVtxAmount <= 0 || lTotalIdxAmount <= 0)
    {
        return;
    }
    mlCombinedBodyNameCount++;


    ///////////////////////////////////////////
    //Create the vertex buffer (skipping color!)
    iVertexBuffer *pVtxBuffer = mpGraphics->GetLowLevel()->CreateVertexBuffer(    eVertexBufferType_Software, eVertexBufferDrawType_Tri,
                                eVertexBufferUsageType_Dynamic, lTotalVtxAmount, lTotalIdxAmount);

    pVtxBuffer->CreateElementArray(eVertexBufferElement_Position, eVertexBufferElementFormat_Float, 4);
    pVtxBuffer->ResizeArray(eVertexBufferElement_Position, lTotalVtxAmount * 4);
    float *pDataArray = pVtxBuffer->GetFloatArray(eVertexBufferElement_Position);

    //Set up and get indices
    pVtxBuffer->ResizeIndices(lTotalIdxAmount);
    unsigned int *pIndexArray = pVtxBuffer->GetIndices();

    ///////////////////////////////////////////
    //Fill vertex buffer with data
    int lIdxOffset = 0;
    for(int vtxbuffer = alFirstIdx; vtxbuffer <= alLastIdx; ++vtxbuffer)
    {
        if(avObjects[vtxbuffer].mpUserData->mbCollides == false)
        {
            continue;
        }

        cSubMeshEntity *pObject = avObjects[vtxbuffer].mpObject;

        ////////////////////////////
        //Add colliders if any
        cSubMesh *pSubMesh =  avObjects[vtxbuffer].mpObject->GetSubMesh();

        //Do a special debug test and skip highpoly entities, loading the map faster.
        if((mlCurrentFlags & eWorldLoadFlag_FastPhysicsLoad) && pSubMesh->GetVertexBuffer()->GetIndexNum() > lMaxIndices)
        {
            continue;
        }

        if(gbLog)
        {
            Log("   Copying position data from '%s'\n", pObject->GetName().c_str());
        }

        ////////////////////////
        //Get vertex copy and transform
        iVertexBuffer *pSubVtxBuffer = pObject->GetVertexBuffer();
        iVertexBuffer *pTransformedVtxBuffer = pSubVtxBuffer->CreateCopy(    eVertexBufferType_Software, eVertexBufferUsageType_Static,
                                               eVertexElementFlag_Position);
        pTransformedVtxBuffer->Transform(pObject->GetWorldMatrix());

        ////////////////////////
        //Copy the data
        int lAmount = pTransformedVtxBuffer->GetVertexNum() * 4;

        if(gbLog)
        {
            Log("    Amount: %d\n", lAmount);
        }

        //Positions in another layout (from a broken or crafted file) are not copied, the shape gets zeros
        float *pSrcPositions = pTransformedVtxBuffer->GetFloatArray(eVertexBufferElement_Position);
        if(pSrcPositions && pTransformedVtxBuffer->GetElementNum(eVertexBufferElement_Position) == 4)
        {
            memcpy(pDataArray, pSrcPositions, lAmount * sizeof(float));
        }
        else
        {
            memset(pDataArray, 0, lAmount * sizeof(float));
        }
        pDataArray += lAmount;

        //Copy to index array and increase index pointer
        unsigned int *pTransIdxArray = pTransformedVtxBuffer->GetIndices();
        for(int i = 0; i < pTransformedVtxBuffer->GetIndexNum(); ++i)
        {
            pIndexArray[i] = pTransIdxArray[i] + lIdxOffset;
        }

        lIdxOffset += pTransformedVtxBuffer->GetVertexNum();
        pIndexArray += pTransformedVtxBuffer->GetIndexNum();

        hplDelete(pTransformedVtxBuffer);
    }

    pVtxBuffer->Compile(0);


    ///////////////////////////////////////////
    //Create the mesh physics body
    iRenderable *pFirstObject = avObjects[alFirstIdx].mpObject;

    iCollideShape *pShape = mpCurrentPhysicsWorld->CreateMeshShape(pVtxBuffer);
    hplDelete(pVtxBuffer);

    iPhysicsBody *pBody = mpCurrentPhysicsWorld->CreateBody(sName, pShape);
    pBody->SetMass(0);

    bool bCastShadows = pFirstObject->GetRenderFlagBit(eRenderableFlag_ShadowCaster);
    pBody->SetBlocksLight(bCastShadows);

    pBody->SetCollide(!avObjects[alFirstIdx].mbCharCollider);

    mlstStaticMeshBodies.push_back(pBody);
    mlStaticMeshBodiesCreated++;

    if(avObjects[alFirstIdx].mpPhysicsMaterial)
    {
        pBody->SetMaterial(avObjects[alFirstIdx].mpPhysicsMaterial);
    }
}


//-----------------------------------------------------------------------

void cWorldLoaderHplMap::CreateStaticObjectEntity(cXmlElement* apElement, tMeshEntityList& alstMeshEntities,
        cRenderableContainer_BoxTree *apContainer)
{
    ////////////////////////////////
    //Load properties
    tString sName = apElement->GetAttributeString("Name");
    tString sFileName;

    //File name
    int lFileNameIdx = apElement->GetAttributeInt("FileIndex", -1);
    if(lFileNameIdx < 0)
    {
        apElement->GetAttributeString("MeshFilename");
        if(sFileName == "")
        {
            sFileName = apElement->GetAttributeString("Filename");
        }
    }
    else
    {
        if(lFileNameIdx < (int)mvFileIndices_StaticObjects.size())
        {
            sFileName = mvFileIndices_StaticObjects[lFileNameIdx];
        }
        else
        {
            Error("Could not load static object '%s', File index: %d does is out of bounds!\n", sName.c_str(), lFileNameIdx);
            return;
        }
    }

    cVector3f vPosition = apElement->GetAttributeVector3f("WorldPos", 0);
    cVector3f vScale = apElement->GetAttributeVector3f("Scale", 1);
    cVector3f vRotation = apElement->GetAttributeVector3f("Rotation", 0);

    bool bCollides = apElement->GetAttributeBool("Collides", true);
    bool bCastsShadows = apElement->GetAttributeBool("CastShadows", true);
    bool bIsOccluder = apElement->GetAttributeBool("IsOccluder", true);

    int lID = apElement->GetAttributeInt("ID", -1);

    //Make sure the transform is valid
    if(CheckTransformValidity(sName, vPosition, vRotation, vScale) == false)
    {
        return;
    }

    ////////////////////////////////
    //Create mesh entity
    cMesh* pMesh = mpResources->GetMeshManager()->CreateMesh(sFileName);
    if(pMesh == NULL)
    {
        Error("Could not load mesh '%s'\n", sFileName.c_str());
        return;
    }

    //////////////////////
    //RENDER_DEBUG
    /*cMeshEntity* pDebugMeshEntity = mpCurrentWorld->CreateMeshEntity(sName, pMesh);
    pDebugMeshEntity->SetWorldMatrix(cMath::MatrixMul(cMath::MatrixRotate(vRotation, eEulerRotationOrder_XYZ),cMath::MatrixScale(vScale)));
    pDebugMeshEntity->SetPosition(vPosition);
    return;*/


    cMeshEntity* pMeshEntity = hplNew( cMeshEntity, (sName, pMesh,
                                       mpResources->GetMaterialManager(),
                                       mpResources->GetMeshManager(),
                                       mpResources->GetAnimationManager()) );
    pMeshEntity->SetRenderFlagBit(eRenderableFlag_ShadowCaster, bCastsShadows);
    pMeshEntity->SetUniqueID(lID);
    pMeshEntity->SetIsOccluder(bIsOccluder);

    alstMeshEntities.push_back(pMeshEntity);


    ///////////////////////
    // Check if there is a collider (non character collider!)
    // NOTE: Even though cache is loaded, we still want to add all of these to keep the tree the same!
    bool bHasNormalColliderShapeMesh = false;
    if(bCollides)
    {
        for(int i = 0; i < pMeshEntity->GetSubMeshEntityNum(); ++i)
        {
            cSubMeshEntity *pSubEnt = pMeshEntity->GetSubMeshEntity(i);
            cSubMesh *pSubMesh = pSubEnt->GetSubMesh();
            if( cString::Sub(pSubMesh->GetName(), 0, 1) == "_")
            {
                if( cString::Sub(pSubMesh->GetName(), 0, 9) == "_collider")
                {
                    bHasNormalColliderShapeMesh = true;
                    break;
                }
            }
        }
    }

    ///////////////////////
    // Add all sub meshes to a new vector
    for(int i = 0; i < pMeshEntity->GetSubMeshEntityNum(); ++i)
    {
        cSubMeshEntity *pSubEnt = pMeshEntity->GetSubMeshEntity(i);
        cSubMesh *pSubMesh = pSubEnt->GetSubMesh();
        cMaterial *pMaterial = pSubEnt->GetMaterial();

        ////////////////////////////////
        //If there are (non-char) collide shapes, do not create body from mesh!
        bool bCreateMeshCollider = bCollides;
        if(bCreateMeshCollider)
        {
            for(int j = 0; j < pSubMesh->GetColliderNum(); ++j)
            {
                if(pSubMesh->GetCollider(j)->mbCharCollider == false)
                {
                    bCreateMeshCollider = false;
                }
            }
        }

        ////////////////////////////////
        //Is this a collider shape mesh?
        bool bIsColliderMeshShape = false;
        bool bIsCharCollider = false;
        {
            //All non mesh shapes shall skip creating a collider if there is a normal collider shape.
            if(bHasNormalColliderShapeMesh)
            {
                bCreateMeshCollider = false;
            }

            if( cString::Sub(pSubMesh->GetName(), 0, 1) == "_")
            {
                if(cString::Sub(pSubMesh->GetName(), 0, 9) == "_collider")
                {
                    bCreateMeshCollider = true;
                    bIsColliderMeshShape = true;
                }
                else if(cString::Sub(pSubMesh->GetName(), 0, 13) == "_charcollider")
                {
                    bCreateMeshCollider = true;
                    bIsColliderMeshShape = true;
                    bIsCharCollider = true;
                }
            }
        }

        //No need to create mesh since it would be non-colliding and invisible!
        if(bCollides == false && bIsColliderMeshShape)
        {
            continue;
        }

        ////////////////////////////////
        //Create user data
        cHplMapStaticUserData *pUserData = hplNew(cHplMapStaticUserData, ());
        pUserData->mvScale = vScale;
        pUserData->mbCollides = bCreateMeshCollider;
        pUserData->mbVisible = !bIsColliderMeshShape;
        pUserData->mbCharCollider = bIsCharCollider;

        //If one sided and world reflector, do not combine!
        if(pSubMesh->GetIsOneSided() && pMaterial && pMaterial->HasWorldReflection())
        {
            pUserData->mbCombine = false;
        }
        else
        {
            pUserData->mbCombine = true;
        }


        pSubEnt->SetUserData(pUserData);
        mlstTempStaticUserData.push_back(pUserData);

        apContainer->Add(pSubEnt);
    }

    ////////////////////////////////
    //Create shape bodies
    if(bCollides)
    {
        cMatrixf mtxBodyTransform = cMath::MatrixRotate(vRotation, eEulerRotationOrder_XYZ);
        mtxBodyTransform.SetTranslation(vPosition);

        for(int i = 0; i < pMeshEntity->GetSubMeshEntityNum(); ++i)
        {
            cSubMeshEntity *pSubEnt = pMeshEntity->GetSubMeshEntity(i);
            CreateSubMeshShapeBodies(pSubEnt, mtxBodyTransform, vScale);
        }
    }

    ////////////////////////////////
    //Setup mesh entity
    pMeshEntity->SetWorldMatrix(cMath::MatrixMul(cMath::MatrixRotate(vRotation, eEulerRotationOrder_XYZ), cMath::MatrixScale(vScale)));
    pMeshEntity->SetPosition(vPosition);

    // if a static object has an animation, play it.
    if(pMesh->GetAnimationNum() > 0)
    {
        pMeshEntity->SetStatic(false);
        pMeshEntity->Play(0, true, true);
    }
}

//-----------------------------------------------------------------------

void cWorldLoaderHplMap::CreateSubMeshShapeBodies(cSubMeshEntity *apSubEnt, const cMatrixf &a_mtxTransform, const cVector3f& avScale)
{
    cSubMesh *pSubMesh = apSubEnt->GetSubMesh();
    if(pSubMesh->GetColliderNum() <= 0)
    {
        return;
    }

    std::vector<cHplMapShape *> vCharColliders;
    std::vector<cHplMapShape *> vNormalColliders;

    vCharColliders.reserve(pSubMesh->GetColliderNum());
    vNormalColliders.reserve(pSubMesh->GetColliderNum());

    //////////////////////////////////
    //Iterate colliders and create shapes
    for(int i = 0; i < pSubMesh->GetColliderNum(); ++i)
    {
        cMeshCollider *pMeshCollider = pSubMesh->GetCollider(i);

        cHplMapShape *pMapShape = hplNew(cHplMapShape, ());

        pMapShape->m_mtxOffset = pMeshCollider->m_mtxOffset;
        pMapShape->m_mtxOffset.SetTranslation(pMeshCollider->m_mtxOffset.GetTranslation() * avScale);
        pMapShape->mType = pMeshCollider->mType;
        pMapShape->mvSize = pMeshCollider->mvSize * avScale;

        if(pMeshCollider->mbCharCollider)
        {
            vCharColliders.push_back(pMapShape);
        }
        else
        {
            vNormalColliders.push_back(pMapShape);
        }
    }

    //////////////////////////////////
    //Iterate shapes and create bodies
    for(int i = 0; i < 2; ++i)
    {
        if(i == 0 && vNormalColliders.empty())
        {
            continue;
        }
        if(i == 1 && vCharColliders.empty())
        {
            continue;
        }

        std::vector<cHplMapShape *> *pColliderVec = i == 0 ? &vNormalColliders : &vCharColliders;

        /////////////////////////////////////
        // Create the saved data (to save in cache(
        cHplMapShapeBody *pShapeBody = hplNew(cHplMapShapeBody, () );
        pShapeBody->mbCharCollider = (i == 1);
        pShapeBody->m_mtxTransform = a_mtxTransform;
        pShapeBody->mvColliders = *pColliderVec;
        pShapeBody->mbBlocksLight = apSubEnt->GetRenderFlagBit(eRenderableFlag_ShadowCaster);
        pShapeBody->msMaterial = apSubEnt->GetMaterial()->GetPhysicsMaterial();

        mlstStaticShapeBodies.push_back(pShapeBody);

        /////////////////////////////////////
        // Create Shapes Body
        CreateShapeBody(pShapeBody);
    }
}

//-----------------------------------------------------------------------

void cWorldLoaderHplMap::CreateShapeBody(cHplMapShapeBody* apShapeBody)
{
    ////////////////////////////////////
    // Create sub shapes
    std::vector<iCollideShape *> vShapes;
    vShapes.resize(apShapeBody->mvColliders.size());

    for(size_t i = 0; i < vShapes.size(); ++i)
    {
        cHplMapShape* pMapShape = apShapeBody->mvColliders[i];
        cMatrixf *pOffset = &pMapShape->m_mtxOffset;

        switch(pMapShape->mType)
        {
        case eCollideShapeType_Box:
            vShapes[i] = mpCurrentPhysicsWorld->CreateBoxShape(pMapShape->mvSize, pOffset);
            break;
        case eCollideShapeType_Sphere:
            vShapes[i] = mpCurrentPhysicsWorld->CreateSphereShape(pMapShape->mvSize, pOffset);
            break;
        case eCollideShapeType_Cylinder:
            vShapes[i] = mpCurrentPhysicsWorld->CreateCylinderShape(pMapShape->mvSize.x, pMapShape->mvSize.y, pOffset);
            break;
        case eCollideShapeType_Capsule:
            vShapes[i] = mpCurrentPhysicsWorld->CreateCapsuleShape(pMapShape->mvSize.x, pMapShape->mvSize.y, pOffset);
            break;
        }
    }

    /////////////////////////////////////
    // Create final shape
    iCollideShape *pShape = NULL;
    if(vShapes.size() > 1)
    {
        pShape = mpCurrentPhysicsWorld->CreateCompundShape(vShapes);
    }
    else
    {
        pShape = vShapes[0];
    }

    /////////////////////////////////////
    // Create Body
    iPhysicsBody *pBody = mpCurrentPhysicsWorld->CreateBody("ShapeBody", pShape);
    pBody->SetCollide(!apShapeBody->mbCharCollider);

    pBody->SetBlocksLight(apShapeBody->mbBlocksLight);

    iPhysicsMaterial *pPhysicsMat = mpCurrentPhysicsWorld->GetMaterialFromName(apShapeBody->msMaterial);
    pBody->SetMaterial(pPhysicsMat);
    pBody->SetMatrix(apShapeBody->m_mtxTransform);
}

//-----------------------------------------------------------------------

void cWorldLoaderHplMap::CreatePrimitive(    cXmlElement* apElement, tMeshEntityList& alstMeshEntities,
        cRenderableContainer_BoxTree *apContainer)
{
    ////////////////////////////////
    //Load Main Properties
    cMeshEntity *pMeshEntity = NULL;

    tString sType = apElement->GetValue();
    tString sName = apElement->GetAttributeString("Name");
    tString sMaterial = apElement->GetAttributeString("Material");
    tString sMaterialName = sMaterial;
    bool bCastsShadows = apElement->GetAttributeBool("CastShadows", true);
    bool bCollides = apElement->GetAttributeBool("Collides", true);
    bool bIsOccluder = apElement->GetAttributeBool("IsOccluder", true);
    int lID = apElement->GetAttributeInt("ID", -1);

    if((mlCurrentFlags & eWorldLoadFlag_FastStaticLoad))
    {
        sMaterial = mpResources->GetMeshManager()->GetFastloadMaterial();
    }

    cVector3f vPosition = apElement->GetAttributeVector3f("WorldPos", 0);
    cVector3f vScale = apElement->GetAttributeVector3f("Scale", 1);
    cVector3f vRotation = apElement->GetAttributeVector3f("Rotation", 0);

    //Make sure the transform is valid
    if(CheckTransformValidity(sName, vPosition, vRotation, vScale) == false)
    {
        return;
    }

    //////////////////////////////////
    // Plane
    if(sType == "Plane")
    {
        cVector3f vStartCorner = apElement->GetAttributeVector3f("StartCorner", 0);
        cVector3f vEndCorner = apElement->GetAttributeVector3f("EndCorner", 0);
        tVector2fVec vUVCorners;
        for(int i = 0; i < 4; ++i)
        {
            vUVCorners.push_back(apElement->GetAttributeVector2f("Corner" + cString::ToString(i + 1) + "UV"));
        }

        //Create the mesh
        cMesh *pMesh = mpGraphics->GetMeshCreator()->CreatePlane(sName, vStartCorner, vEndCorner,
                       vUVCorners[0], vUVCorners[1], vUVCorners[2], vUVCorners[3],
                       sMaterial);


        //////////////////////
        //RENDER_DEBUG
        /*cMeshEntity* pDebugMeshEntity = mpCurrentWorld->CreateMeshEntity(sName, pMesh);
        pDebugMeshEntity->SetWorldMatrix(cMath::MatrixMul(cMath::MatrixRotate(vRotation, eEulerRotationOrder_XYZ),cMath::MatrixScale(vScale)));
        pDebugMeshEntity->SetPosition(vPosition);
        return;*/

        //Create mesh entity
        pMeshEntity = hplNew( cMeshEntity, (sName, pMesh,
                                            mpResources->GetMaterialManager(),
                                            mpResources->GetMeshManager(),
                                            mpResources->GetAnimationManager()) );
        pMeshEntity->SetRenderFlagBit(eRenderableFlag_ShadowCaster, bCastsShadows);
        pMeshEntity->GetSubMeshEntity(0)->GetSubMesh()->SetMaterialName(sMaterialName);
        pMeshEntity->SetIsOccluder(bIsOccluder);
    }

    //////////////////////////////////
    // General Final Stuff
    if(pMeshEntity)
    {
        //Set the transform
        pMeshEntity->SetWorldMatrix(cMath::MatrixMul(cMath::MatrixRotate(vRotation, eEulerRotationOrder_XYZ), cMath::MatrixScale(vScale)));
        pMeshEntity->SetPosition(vPosition);

        //Id
        pMeshEntity->SetUniqueID(lID);

        //Add the mesh entity.
        alstMeshEntities.push_back(pMeshEntity);

        // Add all sub meshes to a new vector
        for(int i = 0; i < pMeshEntity->GetSubMeshEntityNum(); ++i)
        {
            cSubMeshEntity *pSubEnt = pMeshEntity->GetSubMeshEntity(i);
            cSubMesh *pSubMesh = pSubEnt->GetSubMesh();
            cMaterial *pMaterial = pSubEnt->GetMaterial();

            cHplMapStaticUserData *pUserData = hplNew(cHplMapStaticUserData, ());
            pUserData->mvScale = 1;
            pUserData->mbCollides = bCollides;
            pUserData->mbVisible = true;
            pUserData->mbCharCollider = false;

            //If one sided and world reflector, do not combine!
            if(pSubMesh->GetIsOneSided() && pMaterial->HasWorldReflection())
            {
                pUserData->mbCombine = false;
            }
            else
            {
                pUserData->mbCombine = true;
            }


            pSubEnt->SetUserData(pUserData);
            mlstTempStaticUserData.push_back(pUserData);

            apContainer->Add(pSubEnt);
        }
    }

}

//-----------------------------------------------------------------------

void cWorldLoaderHplMap::CreateDecal(    cXmlElement* apElement, tMeshEntityList& alstMeshEntities,
        cRenderableContainer_BoxTree *apDecalContainer)
{
    ////////////////////////////////
    //Load Main Properties
    cMeshEntity *pMeshEntity = NULL;

    ///Properties
    tString sName = apElement->GetAttributeString("Name");
    cColor decalColor = apElement->GetAttributeColor("Color", cColor(1, 1));
    int lID = apElement->GetAttributeInt("ID", -1);

    ///Material
    tString sMaterial = "";
    int lFileNameIdx = apElement->GetAttributeInt("MaterialIndex", -1);
    if(lFileNameIdx < 0)
    {
        sMaterial = apElement->GetAttributeString("Material");
    }
    else
    {
        if(lFileNameIdx < (int)mvFileIndices_Decals.size())
        {
            sMaterial = mvFileIndices_Decals[lFileNameIdx];
        }
        else
        {
            Error("Could not load decal '%s'! File index %d is out of bounds!\n", sName.c_str(), lFileNameIdx);
            return;
        }

    }

    ////////////////////////////////
    //Load Vertex data
    cXmlElement* pDecalMeshElem = apElement->GetFirstElement("DecalMesh");
    cMesh* pMesh = cEngineFileLoading::LoadDecalMeshHelper(pDecalMeshElem, mpGraphics, mpResources, sName, sMaterial, decalColor,
                   apElement->GetAttributeFloat("Offset", 0));
    if(pMesh == NULL)
    {
        return;
    }

    //////////////////////
    //RENDER_DEBUG:
    /*cMeshEntity* pDebugMeshEntity = mpCurrentWorld->CreateMeshEntity(sName, pMesh);
    return;*/

    //////////////////////////
    // Create mesh entity
    pMeshEntity = hplNew( cMeshEntity, (sName, pMesh,
                                        mpResources->GetMaterialManager(),
                                        mpResources->GetMeshManager(),
                                        mpResources->GetAnimationManager()) );
    pMeshEntity->SetIsOccluder(false);

    //////////////////////////////////
    // General Final Stuff
    if(pMeshEntity)
    {
        //Add the mesh entity.
        alstMeshEntities.push_back(pMeshEntity);

        //Id
        pMeshEntity->SetUniqueID(lID);

        // Add all sub meshes to a new vector
        for(int i = 0; i < pMeshEntity->GetSubMeshEntityNum(); ++i)
        {
            cSubMeshEntity *pSubEnt = pMeshEntity->GetSubMeshEntity(i);

            cHplMapStaticUserData *pUserData = hplNew(cHplMapStaticUserData, ());
            pUserData->mvScale = 1;
            pUserData->mbCollides = false;
            pUserData->mbVisible = true;
            pUserData->mbCharCollider = false;

            pSubEnt->SetUserData(pUserData);
            mlstTempStaticUserData.push_back(pUserData);

            apDecalContainer->Add(pSubEnt);
        }
    }

}

//-----------------------------------------------------------------------

static cMeshEntity *GetAndRemoveMeshEntity(tMeshEntityList& alstMeshEntities, int alID)
{
    for(tMeshEntityListIt it = alstMeshEntities.begin(); it != alstMeshEntities.end(); ++it)
    {
        cMeshEntity *pEntity = *it;
        if(pEntity->GetUniqueID() == alID)
        {
            alstMeshEntities.erase(it);
            return pEntity;
        }
    }
    return NULL;
}

void cWorldLoaderHplMap::CreateStaticObjectCombo(    cXmlElement* apElement, tMeshEntityList& alstMeshEntities,
        cRenderableContainer_BoxTree *apContainer)
{
    tMeshEntityList lstCombineMeshes;
    tRenderableList lstCombineSubMeshes;

    ////////////////////////////
    // Get the list of Ids
    int lGroupID =  apElement->GetAttributeInt("ID", -1);
    tString sObjIds = apElement->GetAttributeString("ObjIds", "");
    tIntVec vObjIds;
    cString::GetIntVec(sObjIds, vObjIds);

    ////////////////////////////
    // Iterate object ids
    for(size_t i = 0; i < vObjIds.size(); ++i)
    {
        int lID = vObjIds[i];

        ///////////////////////////
        //Get the mesh entity
        cMeshEntity *pMeshEnt = GetAndRemoveMeshEntity(alstMeshEntities, lID);
        if(pMeshEnt == NULL)
        {
            Warning(" Object id %d in group %d does not exist!\n", lID, lGroupID);
            continue;
        }

        lstCombineMeshes.push_back(pMeshEnt);
        for(int i = 0; i < pMeshEnt->GetSubMeshEntityNum(); ++i)
        {
            lstCombineSubMeshes.push_back(pMeshEnt->GetSubMeshEntity(i));
        }
    }

    if(lstCombineMeshes.empty())
    {
        return;
    }

    ////////////////////////////
    // Combine the sub meshes and create meshes and bodies
    CombineAndCreateMeshesAndPhysics(&lstCombineSubMeshes);

    ////////////////////////////
    // Destroy all the mesh entities
    for(tMeshEntityListIt it = lstCombineMeshes.begin(); it != lstCombineMeshes.end(); ++it)
    {
        cMeshEntity *pMeshEnt = *it;

        for(int i = 0; i < pMeshEnt->GetSubMeshEntityNum(); ++i)
        {
            apContainer->Remove(pMeshEnt->GetSubMeshEntity(i));
        }
        hplDelete(pMeshEnt);
    }
}

//-----------------------------------------------------------------------

void cWorldLoaderHplMap::LoadEntities(cXmlElement* apXmlContents)
{
    if(mlCurrentFlags & eWorldLoadFlag_FastEntityLoad)
    {
        mpResources->GetMeshManager()->SetUseFastloadMaterial(true);
    }

    //List that contain light and billboard connections
    tEFL_LightBillboardConnectionList lstLightBillboardListConnections;

    /////////////////////////////////////
    //Iterate all entities in contents
    cXmlElement* pXmlEntities = apXmlContents->GetFirstElement("Entities");
    cXmlNodeListIterator it = pXmlEntities->GetChildIterator();

    //Skip reporting static objects since they already loaded from cache
    float fEntityProgStart = mbLoadedCache ? 0.10f : 0.50f;
    int lEntityCount = CountChildren(pXmlEntities);
    int lEntityIdx = 0;
    while(it.HasNext())
    {
        cXmlElement* pXmlEntity = it.Next()->ToElement();

        ReportProgressRange(fEntityProgStart, 0.85f, lEntityIdx++, lEntityCount);
        CreateLoadedEntity(pXmlEntity, &lstLightBillboardListConnections);
    }
    ReportProgress(0.85f);

    /////////////////////////////////////
    //Set up light and billboard connections
    tEFL_LightBillboardConnectionListIt connIt = lstLightBillboardListConnections.begin();
    for(; connIt != lstLightBillboardListConnections.end(); ++connIt)
    {
        cEFL_LightBillboardConnection& lightConnect = *connIt;

        cBillboard *pBB = mpCurrentWorld->GetBillboardFromUniqueID(lightConnect.msBillboardID);
        iLight *pLight = mpCurrentWorld->GetLight(lightConnect.msLightName);

        if(pLight == NULL)
        {
            Warning("Light with name '%s' does not exist!\n", lightConnect.msLightName.c_str());
            continue;
        }
        if(pBB == NULL)
        {
            Warning("Billboard with id '%d' does not exist!\n", lightConnect.msBillboardID);
            continue;
        }

        pLight->AttachBillboard(pBB, pBB->GetColor());
    }


    //Set fast entity load
    if(mlCurrentFlags & eWorldLoadFlag_FastEntityLoad)
    {
        mpResources->GetMeshManager()->SetUseFastloadMaterial(false);
    }
}

//-----------------------------------------------------------------------

void cWorldLoaderHplMap::CreateLoadedEntity(cXmlElement* apElement, tEFL_LightBillboardConnectionList *apLightBillboardList)
{
    tString sObjectType = apElement->GetValue();

    //////////////////////////
    //Entity or Area
    if(sObjectType == "Entity" || sObjectType == "Area")
    {
        tString sName = apElement->GetAttributeString("Name");
        int lID = apElement->GetAttributeInt("ID");
        bool bActive = apElement->GetAttributeBool("Active", true);
        cVector3f vPosition = apElement->GetAttributeVector3f("WorldPos", 0);
        cVector3f vScale = apElement->GetAttributeVector3f("Scale", 1);
        cVector3f vRotation = apElement->GetAttributeVector3f("Rotation", 0);

        //Make sure the transform is valid
        if(CheckTransformValidity(sName, vPosition, vRotation, vScale) == false)
        {
            return;
        }

        //////////////////////////
        //Entity or Area
        if(sObjectType == "Entity")
        {
            if(mlCurrentFlags & eWorldLoadFlag_NoGameEntities)
            {
                return;
            }

            LoadEntity(sName, lID, bActive, vPosition, vRotation, vScale, apElement);
        }
        //////////////////////////
        //Area
        else
        {
            if(mlCurrentFlags & eWorldLoadFlag_NoGameEntities)
            {
                return;
            }

            LoadArea(sName, lID, bActive, vPosition, vRotation, vScale, apElement);
        }
    }
    //////////////////////////
    //Fog Area
    else if(sObjectType == "FogArea")
    {
        cEngineFileLoading::LoadFogArea(apElement, "", mpCurrentWorld, true);
    }
    //////////////////////////
    //Particle System
    else if(sObjectType == "ParticleSystem")
    {
        cEngineFileLoading::LoadParticleSystem(apElement, "", mpCurrentWorld);
    }
    //////////////////////////
    //Sound
    else if(sObjectType == "Sound")
    {
        cEngineFileLoading::LoadSound(apElement, "", mpCurrentWorld);
    }
    //////////////////////////
    //Billboard
    else if(sObjectType == "Billboard")
    {
        cEngineFileLoading::LoadBillboard(apElement, "", mpCurrentWorld, mpResources, true, apLightBillboardList);
    }
    //////////////////////////
    //Light
    else if(cString::GetLastStringPos(sObjectType, "Light") > 0)
    {
        if(mlCurrentFlags & eWorldLoadFlag_NoLights)
        {
            return;
        }

        cEngineFileLoading::LoadLight(apElement, "", mpCurrentWorld, mpResources, true);
    }
    //////////////////////////
    // Unknown
    else
    {
        Error("Unknown entity type '%s'\n", sObjectType.c_str());
        return;
    }
}

//-----------------------------------------------------------------------


void cWorldLoaderHplMap::LoadEntity(const tString& asName, int alID, bool abActive, const cVector3f& avPos, const cVector3f& avRot, const cVector3f& avScale, cXmlElement* apElement)
{
    cMatrixf mtxTransform = cMath::MatrixRotate(avRot, eEulerRotationOrder_XYZ);
    mtxTransform.SetTranslation(avPos);

    //File name
    tString sFilename;
    int lFileNameIdx = apElement->GetAttributeInt("FileIndex", -1);
    if(lFileNameIdx < 0)
    {
        sFilename = apElement->GetAttributeString("Filename");
    }
    else
    {
        if(lFileNameIdx < (int)mvFileIndices_Entities.size())
        {
            sFilename = mvFileIndices_Entities[lFileNameIdx];
        }
        else
        {
            Error("Could not load entity '%s'!\n File index %d is out of bounds!\n", asName.c_str(), lFileNameIdx);
            return;
        }

    }

    //User variables
    cResourceVarsObject userVars;
    cXmlElement *pUserVarsElem = apElement->GetFirstElement("UserVariables");
    if(pUserVarsElem)
    {
        userVars.LoadVariables(pUserVarsElem);
    }

    //Create in world
    bool bSkipNonStatic = (mlCurrentFlags & eWorldLoadFlag_NoDynamicGameEntities) != 0;
    double dStartTime = cPlatform::GetApplicationTimeX();
    mpCurrentWorld->CreateEntity(asName, mtxTransform, sFilename, alID, abActive, avScale, &userVars, bSkipNonStatic);
    cLoadTimer::AddEntity(cString::GetFileName(sFilename), cPlatform::GetApplicationTimeX() - dStartTime);
}

//-----------------------------------------------------------------------

void cWorldLoaderHplMap::LoadArea(const tString& asName, int alID, bool abActive, const cVector3f& avPos, const cVector3f& avRot, const cVector3f& avScale, cXmlElement* apElement)
{
    cMatrixf mtxTransform = cMath::MatrixRotate(avRot, eEulerRotationOrder_XYZ);
    mtxTransform.SetTranslation(avPos);

    tString sType = apElement->GetAttributeString("AreaType", "");

    iAreaLoader *pLoader  = mpResources->GetAreaLoader(sType);
    if(pLoader == NULL)
    {
        return;
    }

    //Skip any dynamic area if a flag is set.
    if( (mlCurrentFlags & eWorldLoadFlag_NoDynamicGameEntities) != 0 && pLoader->GetCreatesStaticArea() == false)
    {
        return;
    }

    //Load variables
    cXmlElement *pVarRootElem = apElement->GetFirstElement("UserVariables");
    if(pVarRootElem)
    {
        pLoader->LoadVariables(pVarRootElem);
    }

    //Create the area
    cLoadTimerScope loadTimer(eLoadTimer_GameObject);
    pLoader->Load(asName, alID, abActive, avScale, mtxTransform, mpCurrentWorld);
}

//-----------------------------------------------------------------------

bool cWorldLoaderHplMap::CheckTransformValidity(const tString& asName, const cVector3f& avPos, const cVector3f& avRot, const cVector3f& avScale)
{
    //NaN or infinity (a broken map entry) would also slip past the range check below
    if(cMath::IsFinite(avPos) == false || cMath::IsFinite(avRot) == false || cMath::IsFinite(avScale) == false)
    {
        Warning("The object %s has an invalid transform (position (%s), rotation (%s), scale (%s)), skipping it!\n",
                asName.c_str(), avPos.ToString().c_str(), avRot.ToString().c_str(), avScale.ToString().c_str());
        return false;
    }
    if(cMath::Abs(avPos.x) > 10000.0f || cMath::Abs(avPos.y) > 10000.0f || cMath::Abs(avPos.z) > 10000.0f)
    {
        Warning("The object %s has an invalid position: (%s)!\n", asName.c_str(), avPos.ToString().c_str());
        return false;
    }
    return true;
}

//-----------------------------------------------------------------------
}
