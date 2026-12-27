#include "resources/Resources.h"

#include "resources/LowLevelResources.h"
#include "resources/FileSearcher.h"
#include "resources/ImageManager.h"
#include "resources/GpuShaderManager.h"
#include "resources/ParticleManager.h"
#include "resources/SoundManager.h"
#include "resources/FontManager.h"
#include "resources/ScriptManager.h"
#include "resources/TextureManager.h"
#include "resources/MaterialManager.h"
#include "resources/MeshManager.h"
#include "resources/MeshLoaderHandler.h"
#include "resources/SoundEntityManager.h"
#include "resources/AnimationManager.h"
#include "resources/EntFileManager.h"
#include "resources/ConfigFile.h"
#include "resources/LanguageFile.h"
#include "resources/XmlDocument.h"
#include "resources/BitmapLoaderHandler.h"
#include "resources/WorldLoaderHandler.h"
#include "resources/BinaryBuffer.h"

#include "resources/WorldLoaderHplMap.h"

#include "system/System.h"
#include "system/LowLevelSystem.h"
#include "system/String.h"
#include "system/Platform.h"

#include <set>
#include <vector>


namespace hpl
{

//////////////////////////////////////////////////////////////////////////
// CONSTRUCTORS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

bool cResources::mbForceCacheLoadingAndSkipSaving = false;
bool cResources::mbCreateAndLoadCompressedMaps = false;

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// MISSING FILE TRACKING
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

static bool gbMissingFileTrackingActive = false;
static std::set<tString> gsetMissingFileKeys;     //lowercase "type:file", for dupe checks
static std::vector<tString> gvMissingFiles;      //"type 'file'", in order of appearance
static int glMissingWorldFiles = 0;              //All but sound entities and particle systems

static const size_t kMaxMissingFilesListed = 20;

void cResources::BeginMissingFileTracking()
{
    gbMissingFileTrackingActive = true;
    gsetMissingFileKeys.clear();
    gvMissingFiles.clear();
    glMissingWorldFiles = 0;
}

void cResources::ReportMissingFile(const char* asType, const tString& asName)
{
    if(gbMissingFileTrackingActive == false)
    {
        return;
    }

    //Only the file name, maps made on other machines often contain absolute
    //or very long relative paths that the file searcher ignores anyway.
    tString sFile = cString::GetFileName(asName);

    //Empty names (eg '', '.ps' or a cubemap path with no name) are bugs in
    //the map/ent itself, they happen on complete installs too, so skip them.
    if(sFile == "" || cString::SetFileExt(sFile, "") == "")
    {
        return;
    }

    tString sKey = tString(asType) + ":" + cString::ToLowerCase(sFile);
    if(gsetMissingFileKeys.insert(sKey).second == false)
    {
        return;
    }

    gvMissingFiles.push_back(tString(asType) + " '" + sFile + "'");

    tString sType = asType;
    if(sType != "sound entity" && sType != "particle system")
    {
        ++glMissingWorldFiles;
    }
}

int cResources::GetMissingWorldFileCount()
{
    return glMissingWorldFiles;
}

int cResources::EndMissingFileTracking(const tString& asContext)
{
    gbMissingFileTrackingActive = false;

    int lCount = (int)gvMissingFiles.size();
    if(lCount > 0)
    {
        Warning("%d file(s) used by '%s' could not be found:\n", lCount, asContext.c_str());

        for(size_t i = 0; i < gvMissingFiles.size() && i < kMaxMissingFilesListed; ++i)
        {
            Warning("  missing %s\n", gvMissingFiles[i].c_str());
        }
        if(gvMissingFiles.size() > kMaxMissingFilesListed)
        {
            Warning("  ...and %d more\n", (int)(gvMissingFiles.size() - kMaxMissingFilesListed));
        }

        Warning("The game or mod appears to be incomplete or installed incorrectly. This can result in missing textures, broken collision, and invisible objects.\n");
    }

    gsetMissingFileKeys.clear();
    gvMissingFiles.clear();

    return lCount;
}

//-----------------------------------------------------------------------

cResources::cResources(iLowLevelResources *apLowLevelResources, iLowLevelGraphics *apLowLevelGraphics)
    : iUpdateable("Resources")
{
    mpLowLevelResources = apLowLevelResources;
    mpLowLevelGraphics = apLowLevelGraphics;

    mpFileSearcher = hplNew( cFileSearcher, () );

    mpDefaultEntityLoader = NULL;
    mpDefaultAreaLoader = NULL;

    mpLanguageFile = NULL;
}

//-----------------------------------------------------------------------

cResources::~cResources()
{
    Log("Exiting Resources Module\n");
    Log("--------------------------------------------------------\n");

    STLMapDeleteAll(m_mEntityLoaders);
    STLMapDeleteAll(m_mAreaLoaders);

    STLDeleteAll(mlstXmlDocuments);
    STLDeleteAll(mlstBinBuffers);

    hplDelete(mpFontManager);
    hplDelete(mpScriptManager);
    hplDelete(mpParticleManager);
    hplDelete(mpSoundManager);
    hplDelete(mpMeshManager);
    hplDelete(mpMaterialManager);
    hplDelete(mpGpuShaderManager);
    hplDelete(mpImageManager);
    hplDelete(mpTextureManager);
    hplDelete(mpSoundEntityManager);
    hplDelete(mpAnimationManager);
    hplDelete(mpEntFileManager);

    Log(" All resources deleted\n");

    hplDelete(mpFileSearcher);

    hplDelete(mpMeshLoaderHandler);
    hplDelete(mpBitmapLoaderHandler);
    hplDelete(mpWorldLoaderHandler);

    if(mpLanguageFile)
    {
        hplDelete(mpLanguageFile);
    }

    mlstManagers.clear();
    Log("--------------------------------------------------------\n\n");
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// MAP DATA VARS OBJECT
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------


void cResourceVarsObject::LoadVariables(cXmlElement *apRootElem)
{
    //////////////////////
    //Clear any existing variables
    m_mapVars.clear();

    ////////////////////
    //Iterate variables and add them to map.
    cXmlNodeListIterator varIt = apRootElem->GetChildIterator();
    while(varIt.HasNext())
    {
        cXmlElement *pVarElem = varIt.Next()->ToElement();

        tString sName = pVarElem->GetAttributeString("Name");
        tString sValue = pVarElem->GetAttributeString("Value");

        m_mapVars.insert(tResourceVarMap::value_type(sName, sValue));
    }
}

//-----------------------------------------------------------------------

void cResourceVarsObject::SetUserVariable(const tString& asName, const tString& asValue)
{
    m_mapVars[asName] = asValue;
}

//-----------------------------------------------------------------------

tString *cResourceVarsObject::GetUserVariable(const tString& asName)
{
    tResourceVarMapIt it = m_mapVars.find(asName);
    if(it == m_mapVars.end())
    {
        //Warning("Did not find user variable '%s'\n", asName.c_str());
        return NULL;
    }

    return &(it->second);
}
//-----------------------------------------------------------------------

void cResourceVarsObject::AddVarBool(const tString& asName, bool abDefault)
{
    SetUserVariable(asName, abDefault ? "true" : "false");
}

void cResourceVarsObject::AddVarInt(const tString& asName, int alDefault)
{
    SetUserVariable(asName, cString::ToString(alDefault));
}

void cResourceVarsObject::AddVarFloat(const tString& asName, float afDefault)
{
    SetUserVariable(asName, cString::ToString(afDefault, -1, true));
}

void cResourceVarsObject::AddVarVector2f(const tString& asName, const cVector2f& avDefault)
{
    tString sVector = avDefault.ToString();
    sVector = cString::ReplaceCharTo(sVector, ":", " ");
    SetUserVariable(asName, sVector);
}

void cResourceVarsObject::AddVarVector3f(const tString& asName, const cVector3f& avDefault)
{
    tString sVector = avDefault.ToString();
    sVector = cString::ReplaceCharTo(sVector, ":", " ");
    SetUserVariable(asName, sVector);
}

void cResourceVarsObject::AddVarColor(const tString& asName, const cColor& aDefault)
{
    tString sColor = aDefault.ToString();
    sColor = cString::ReplaceCharTo(sColor, ":", " ");
    SetUserVariable(asName, sColor);
}

void cResourceVarsObject::AddVarString(const tString& asName, const tString& asDefault)
{
    SetUserVariable(asName, asDefault);
}

//-----------------------------------------------------------------------

bool cResourceVarsObject::GetVarBool(const tString& asName, bool abDefault)
{
    tString *pVal = GetUserVariable(asName);
    return cString::ToBool(pVal ? pVal->c_str() : NULL, abDefault);
}

int cResourceVarsObject::GetVarInt(const tString& asName, int alDefault)
{
    tString *pVal = GetUserVariable(asName);
    return cString::ToInt(pVal ? pVal->c_str() : NULL, alDefault);
}

float cResourceVarsObject::GetVarFloat(const tString& asName, float afDefault)
{
    tString *pVal = GetUserVariable(asName);
    return cString::ToFloat(pVal ? pVal->c_str() : NULL, afDefault);
}

cVector2f cResourceVarsObject::GetVarVector2f(const tString& asName, const cVector2f& avDefault)
{
    tString *pVal = GetUserVariable(asName);
    return cString::ToVector2f(pVal ? pVal->c_str() : NULL, avDefault);
}

cVector3f cResourceVarsObject::GetVarVector3f(const tString& asName, const cVector3f& avDefault)
{
    tString *pVal = GetUserVariable(asName);
    return cString::ToVector3f(pVal ? pVal->c_str() : NULL, avDefault);
}

cColor cResourceVarsObject::GetVarColor(const tString& asName, const cColor& aDefault)
{
    tString *pVal = GetUserVariable(asName);
    return cString::ToColor(pVal ? pVal->c_str() : NULL, aDefault);
}

tString cResourceVarsObject::GetVarString(const tString& asName, const tString& asDefault)
{
    tString *pVal = GetUserVariable(asName);
    return cString::ToString(pVal ? pVal->c_str() : NULL, asDefault);
}

//-----------------------------------------------------------------------


//////////////////////////////////////////////////////////////////////////
// PUBLIC METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

void cResources::Init(    cGraphics* apGraphics, cSystem *apSystem, cSound* apSound, cScene *apScene,
                          cGui *apGui, cPhysics *apPhysics)
{
    Log("Initializing Resources Module\n");
    Log("--------------------------------------------------------\n");

    mpLowLevelSystem = apSystem->GetLowLevel();

    Log(" Creating loader handlers \n");

    mpMeshLoaderHandler = hplNew( cMeshLoaderHandler, (this, apScene) );
    mpBitmapLoaderHandler = hplNew( cBitmapLoaderHandler, (this, apGraphics) );
    mpWorldLoaderHandler = hplNew( cWorldLoaderHandler, (this, apGraphics, apScene, apPhysics) );

    Log(" Creating resource managers\n");

    mpImageManager = hplNew( cImageManager, (this, mpLowLevelGraphics, mpLowLevelSystem) );
    mlstManagers.push_back(mpImageManager);
    mpGpuShaderManager = hplNew( cGpuShaderManager, (mpFileSearcher, mpLowLevelGraphics, mpLowLevelResources, mpLowLevelSystem) );
    mlstManagers.push_back(mpGpuShaderManager);
    mpParticleManager = hplNew( cParticleManager, (apGraphics, this) );
    mlstManagers.push_back(mpParticleManager);
    mpSoundManager = hplNew( cSoundManager, (apSound, this) );
    mlstManagers.push_back(mpParticleManager);
    mpFontManager = hplNew( cFontManager, (apGraphics, apGui, this) );
    mlstManagers.push_back(mpFontManager);
    mpScriptManager = hplNew( cScriptManager, (apSystem, this) );
    mlstManagers.push_back(mpScriptManager);
    mpTextureManager = hplNew( cTextureManager, (apGraphics, this) );
    mlstManagers.push_back(mpTextureManager);
    mpMaterialManager = hplNew( cMaterialManager, (apGraphics, this) );
    mlstManagers.push_back(mpMaterialManager);
    mpMeshManager = hplNew( cMeshManager, (apGraphics, this) );
    mlstManagers.push_back(mpMeshManager);
    mpSoundEntityManager = hplNew( cSoundEntityManager, (apSound, this) );
    mlstManagers.push_back(mpSoundEntityManager);
    mpAnimationManager = hplNew( cAnimationManager, (apGraphics, this) );
    mlstManagers.push_back(mpAnimationManager);
    mpEntFileManager = hplNew( cEntFileManager, (this) );
    mlstManagers.push_back(mpEntFileManager);

    Log(" Adding loaders to handlers \n");

    //Low level resources will load ASCII-based formats.
    mpLowLevelResources->AddBitmapLoaders(mpBitmapLoaderHandler);
    mpLowLevelResources->AddMeshLoaders(mpMeshLoaderHandler);

    //Add raw binary formats directly
    mpWorldLoaderHandler->AddLoader(hplNew(cWorldLoaderHplMap, () ));

    Log("--------------------------------------------------------\n\n");
}

//-----------------------------------------------------------------------

void cResources::Update(double adFixedDelta)
{
    tResourceManagerListIt it = mlstManagers.begin();
    for(; it != mlstManagers.end(); ++it)
    {
        iResourceManager *pManager = *it;

        pManager->Update(adFixedDelta);
    }
}

//-----------------------------------------------------------------------

cFileSearcher *cResources::GetFileSearcher()
{
    return mpFileSearcher;
}

//-----------------------------------------------------------------------

/**
 * \todo File searcher should check so if the dir is allready added and if so return false and not add
 * \param &asDir
 * \param &asMask
 * \return
 */
bool cResources::AddResourceDir(const tWString &asDir, bool abAddSubDirectories, const tString &asMask)
{
    mpFileSearcher->AddDirectory(asDir, asMask, abAddSubDirectories);
    if(iResourceBase::GetLogCreateAndDelete())
    {
        Log(" Added resource directory '%s'\n", cString::To8Char(asDir).c_str());
    }
    return true;
}

void cResources::ClearResourceDirs()
{
    mpFileSearcher->ClearDirectories();
}

//-----------------------------------------------------------------------

bool cResources::AddLanguageFile(const tString &asFilePath, bool abAddResourceDirs, const tWString &asAltPath)
{
    if(mpLanguageFile == NULL)
    {
        mpLanguageFile = hplNew( cLanguageFile, (this) );
    }

    return mpLanguageFile->AddFromFile(cString::To16Char(asFilePath), abAddResourceDirs, asAltPath);
}

void cResources::ClearTranslations()
{
    if(mpLanguageFile)
    {
        hplDelete(mpLanguageFile);
        mpLanguageFile = NULL;
    }
}

const tWString &cResources::Translate(const tString& asCat, const tString& asName)
{
    if(mpLanguageFile)
    {
        return mpLanguageFile->Translate(asCat, asName);
    }
    else
    {
        return mwsEmptyString;
    }
}

const tWString &cResources::TranslateVariant(const tString& asCat, const tString& asName, const tString& asVariantName)
{
    if(mpLanguageFile)
    {
        return mpLanguageFile->TranslateVariant(asCat, asName, asVariantName);
    }
    else
    {
        return mwsEmptyString;
    }
}

//-----------------------------------------------------------------------

void cResources::AddEntityLoader(iEntityLoader* apLoader, bool abSetAsDefault)
{
    m_mEntityLoaders.insert(tEntityLoaderMap::value_type(apLoader->GetName(), apLoader));

    if(abSetAsDefault)
    {
        mpDefaultEntityLoader = apLoader;
    }
}

iEntityLoader *cResources::GetEntityLoader(const tString& asName)
{
    tEntityLoaderMapIt it = m_mEntityLoaders.find(asName);
    if(it == m_mEntityLoaders.end())
    {
        Warning("No loader for type '%s' found!\n", asName.c_str());

        if(mpDefaultEntityLoader)
        {
            Log("Using default loader!\n");
            return mpDefaultEntityLoader;
        }
        else
        {
            return NULL;
        }
    }

    return it->second;
}

//-----------------------------------------------------------------------


void cResources::AddAreaLoader(iAreaLoader* apLoader, bool abSetAsDefault)
{
    m_mAreaLoaders.insert(tAreaLoaderMap::value_type(apLoader->GetName(), apLoader));

    if(abSetAsDefault)
    {
        mpDefaultAreaLoader = apLoader;
    }
}

iAreaLoader *cResources::GetAreaLoader(const tString& asName)
{
    tAreaLoaderMapIt it = m_mAreaLoaders.find(asName);
    if(it == m_mAreaLoaders.end())
    {
        Warning("No loader for area type '%s' found!\n", asName.c_str());

        if(mpDefaultAreaLoader)
        {
            Log("Using default loader!\n");
            return mpDefaultAreaLoader;
        }
        else
        {
            return NULL;
        }
    }

    return it->second;
}

//-----------------------------------------------------------------------

bool cResources::LoadResourceDirsFile(const tString &asFile, const tWString &asAltPath)
{
    iXmlDocument* pDoc = mpLowLevelResources->CreateXmlDocument();
    if(pDoc->CreateFromFile(cString::To16Char(asFile)) == false)
    {
        Error("Couldn't load XML file '%s'!\n", asFile.c_str());
        hplDelete( pDoc);
        return false;
    }

    //Get the root.
    cXmlNodeListIterator it = pDoc->GetChildIterator();
    while(it.HasNext())
    {
        cXmlElement *pChildElem = it.Next()->ToElement();

        tString sPath = pChildElem->GetAttributeString("Path");
        if(sPath == "")
        {
            continue;
        }

        bool bAddSubDirs = pChildElem->GetAttributeBool("AddSubDirs", false);

        if(sPath[0] == '/' || sPath[0] == '\\')
        {
            sPath = cString::Sub(sPath, 1);
        }

        tWString tsPath = cString::To16Char(sPath);
        //The folder must be inside the game folder (no network share, other drive or '..' out of it)
        if((sPath.empty() == false && tsPath.empty()) || cPlatform::IsContentPathAllowed(_W(""), tsPath) == false)
        {
            Warning("Resource folder '%s' in '%s' is not inside the game folder, skipping it\n",
                    pChildElem->GetAttributeString("Path").c_str(), asFile.c_str());
            continue;
        }
        if (asAltPath.length() > 0)
        {
            //(folders are listed through a 256 character buffer, so the whole path must fit in it)
            if(asAltPath.size() + tsPath.size() <= 240 && cPlatform::IsContentPathAllowed(asAltPath, tsPath))
            {
                AddResourceDir(asAltPath + tsPath, bAddSubDirs);
            }
            else
            {
                Warning("Resource folder '%ls%ls' is not inside the game folder, skipping it\n", asAltPath.c_str(), tsPath.c_str());
            }
        }
        AddResourceDir(tsPath, bAddSubDirs);
    }

    hplDelete( pDoc);
    return true;
}

//-----------------------------------------------------------------------

iXmlDocument *cResources::LoadXmlDocument(const tString& asFile)
{
    tWString sPath = mpFileSearcher->GetFilePath(asFile);
    if(sPath == _W(""))
    {
        Error("Could not load XML document '%s'\n", asFile.c_str());
        return NULL;
    }

    iXmlDocument *pDoc = mpLowLevelResources->CreateXmlDocument();
    if(pDoc->CreateFromFile(sPath) == false)
    {
        Error("Could not parse/load XML from %s\n", cString::To8Char(sPath).c_str());
        hplDelete( pDoc );
        return NULL;
    }

    mlstXmlDocuments.push_back(pDoc);

    return pDoc;
}

void cResources::DestroyXmlDocument(iXmlDocument* apDoc)
{
    STLFindAndDelete(mlstXmlDocuments, apDoc);
}

//-----------------------------------------------------------------------

cBinaryBuffer *cResources::LoadBinaryBuffer(const tString& asFile)
{
    tWString sPath = mpFileSearcher->GetFilePath(asFile);
    if(sPath == _W(""))
    {
        Error("Could not find filepath for binary buffer '%s'\n", asFile.c_str());
        return NULL;
    }

    cBinaryBuffer *pFile = hplNew(cBinaryBuffer, (sPath) );
    if(pFile->Load() == false)
    {
        Error("Could not load binary file from %s\n", cString::To8Char(sPath).c_str());
        hplDelete( pFile );
        return NULL;
    }

    mlstBinBuffers.push_back(pFile);

    return pFile;
}

void cResources::DestroyBinaryBuffer(cBinaryBuffer* apFile)
{
    STLFindAndDelete(mlstBinBuffers, apFile);
}

//-----------------------------------------------------------------------

iLowLevelResources *cResources::GetLowLevel()
{
    return mpLowLevelResources;
}

//-----------------------------------------------------------------------

}
