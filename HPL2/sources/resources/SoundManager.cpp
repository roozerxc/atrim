#include "resources/SoundManager.h"
#include "system/String.h"
#include "system/LowLevelSystem.h"
#include "system/LoadTimer.h"
#include "resources/Resources.h"
#include "sound/Sound.h"
#include "sound/SoundData.h"
#include "sound/LowLevelSound.h"
#include "resources/FileSearcher.h"
#include "system/Platform.h"

namespace hpl
{

//////////////////////////////////////////////////////////////////////////
// CONSTRUCTORS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

cSoundManager::cSoundManager(cSound* apSound, cResources *apResources)
    : iResourceManager(apResources->GetFileSearcher(), apResources->GetLowLevel(),
                       apResources->GetLowLevelSystem())
{
    mpSound = apSound;
    mpResources = apResources;

    mpSound->GetLowLevel()->GetSupportedFormats(mlstFileFormats);
}

cSoundManager::~cSoundManager()
{
    DestroyAll();
    Log(" Done with sounds\n");
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PUBLIC METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

iSoundData *cSoundManager::CreateSoundData(const tString& asName, bool abStream, bool abLoopStream)
{
    cLoadTimerScope loadTimer(eLoadTimer_Sound);

    tWString sPath;
    iSoundData* pSound = NULL;

    BeginLoad(asName);

    ///////////////////////////
    // Load Stream
    if(abStream)
    {
        FindStreamPath(asName, sPath);
        if(sPath != _W(""))
        {
            pSound = mpSound->GetLowLevel()->LoadSoundData(    asName, sPath, "", abStream, abLoopStream);
            if(pSound)
            {
                AddResource(pSound, true, false);
                mlstStreamData.push_back(pSound);
                pSound->SetSoundManager(mpResources->GetSoundManager());
            }
        }
    }
    ///////////////////////////
    // Load Normal Sample
    else
    {
        pSound = FindSampleData(asName, sPath);

        if(pSound == NULL && sPath != _W(""))
        {
            pSound = mpSound->GetLowLevel()->LoadSoundData(    asName, sPath, "", abStream, abLoopStream);
            if(pSound)
            {
                AddResource(pSound);
                pSound->SetSoundManager(mpResources->GetSoundManager());
            }
        }
    }

    //Do _not_ increase user count here since that is used when creating channel

    //if(!pSound) Error("Couldn't load sound data '%s'\n",asName.c_str());
    EndLoad();
    return pSound;
}

//-----------------------------------------------------------------------

unsigned long cSoundManager::mlAutoStreamMinBytes = 0;

bool cSoundManager::ShouldAutoStream(const tString& asName)
{
    if(mlAutoStreamMinBytes == 0)
    {
        return false;
    }

    std::map<tString, bool>::iterator it = m_mapAutoStream.find(asName);
    if(it != m_mapAutoStream.end())
    {
        return it->second;
    }

    //Already loaded (preloaded, or played before streaming was decided): use it.
    tWString sPath;
    iSoundData *pData = FindSampleData(asName, sPath);

    bool bStream = false;
    if(pData == NULL && sPath != _W(""))
    {
        unsigned long lSize = cPlatform::GetFileSize(sPath);

        //The limit is meant for Ogg files. Lossless files are much larger for the same
        //length, so they get a higher limit: about the same length of sound, and about the
        //same memory once decoded (a WAV is close to its decoded size, FLAC about half).
        unsigned long lMinBytes = mlAutoStreamMinBytes;
        tWString sExt = cString::ToLowerCaseW(cString::GetFileExtW(sPath));
        if(sExt == _W("wav"))
            lMinBytes *= 10;
        else if(sExt == _W("flac"))
            lMinBytes *= 5;

        if(lSize >= lMinBytes)
        {
            bStream = true;
            Log("Auto streaming sound '%s' (%lu KB)\n", asName.c_str(), lSize / 1024);
        }
    }

    m_mapAutoStream[asName] = bStream;
    return bStream;
}

//-----------------------------------------------------------------------

void cSoundManager::GetSamplesInDiskOrder(const std::set<tString>& a_setNames, tStringVec& avNames)
{
    std::multimap<tWString, tString> mapPaths;
    for(std::set<tString>::const_iterator it = a_setNames.begin(); it != a_setNames.end(); ++it)
    {
        if(*it == "" || ShouldAutoStream(*it))
        {
            continue;
        }

        //The path is empty if the sound is already loaded or missing
        tWString sPath;
        FindSampleData(*it, sPath);
        mapPaths.insert(std::pair<const tWString, tString>(sPath, *it));
    }

    avNames.clear();
    avNames.reserve(mapPaths.size());
    for(std::multimap<tWString, tString>::iterator it = mapPaths.begin(); it != mapPaths.end(); ++it)
    {
        avNames.push_back(it->second);
    }
}

//-----------------------------------------------------------------------

void cSoundManager::Unload(iResourceBase* apResource)
{

}
//-----------------------------------------------------------------------

void cSoundManager::Destroy(iResourceBase* apResource)
{
    apResource->DecUserCount();

    iSoundData *pData = static_cast<iSoundData *>(apResource);
    if(pData->IsStream() && pData->HasUsers() == false)
    {
        STLFindAndDelete(mlstStreamData, pData);
    }
}

//-----------------------------------------------------------------------

void cSoundManager::DestroyAll()
{
    /////////////////////
    // Streams
    for(tSoundDataListIt streamIt = mlstStreamData.begin(); streamIt != mlstStreamData.end(); ++streamIt)
    {
        iSoundData *pStream = *streamIt;

        Log("  destroying %p\n", pStream);
        Log("   file '%s'\n", cString::To8Char(pStream->GetFullPath()).c_str());

        hplDelete(pStream);
    }
    mlstStreamData.clear();

    /////////////////////
    // Normal samples
    tResourceBaseMapIt it = m_mapResources.begin();
    while(it != m_mapResources.end())
    {
        iResourceBase* pData = it->second;
        RemoveResource(pData);
        hplDelete(pData);
        it = m_mapResources.begin();
    }
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PRIVATE METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

iSoundData *cSoundManager::FindSampleData(const tString &asName, tWString &asFilePath)
{
    iSoundData *pData = NULL;

    if(cString::GetFileExt(asName) == "")
    {
        for(tStringListIt it = mlstFileFormats.begin(); it != mlstFileFormats.end(); ++it)
        {
            tString sNewName = cString::SetFileExt(asName, *it);

            pData = static_cast<iSoundData *> (FindLoadedResource(sNewName, asFilePath));
            if((pData == NULL && asFilePath != _W("")) || pData != NULL)
            {
                break;
            }
        }
    }
    else
    {
        pData = static_cast<iSoundData *> (FindLoadedResource(asName, asFilePath));

        //Named file missing: the same name in another sound format, so a mod can swap
        //"music.ogg" for "music.flac" without changing the scripts and .snt files naming it
        if(pData == NULL && asFilePath == _W("") && IsSoundFormat(cString::GetFileExt(asName)))
        {
            for(tStringListIt it = mlstFileFormats.begin(); it != mlstFileFormats.end(); ++it)
            {
                if(cString::ToLowerCase(*it) == cString::ToLowerCase(cString::GetFileExt(asName)))
                {
                    continue;
                }
                tString sNewName = cString::SetFileExt(asName, *it);

                pData = static_cast<iSoundData *> (FindLoadedResource(sNewName, asFilePath));
                if((pData == NULL && asFilePath != _W("")) || pData != NULL)
                {
                    break;
                }
            }
        }
    }

    return pData;
}

//-----------------------------------------------------------------------

void cSoundManager::FindStreamPath(const tString &asName, tWString &asFilePath)
{
    iSoundData *pData = NULL;

    if(cString::GetFileExt(asName) == "")
    {
        for(tStringListIt it = mlstFileFormats.begin(); it != mlstFileFormats.end(); ++it)
        {
            tString sNewName = cString::SetFileExt(asName, *it);

            asFilePath = mpFileSearcher->GetFilePath(sNewName);
            if(asFilePath != _W(""))
            {
                break;
            }
        }
    }
    else
    {
        asFilePath = mpFileSearcher->GetFilePath(asName);

        //Named file missing: the same name in another sound format (see FindSampleData)
        if(asFilePath == _W("") && IsSoundFormat(cString::GetFileExt(asName)))
        {
            for(tStringListIt it = mlstFileFormats.begin(); it != mlstFileFormats.end(); ++it)
            {
                if(cString::ToLowerCase(*it) == cString::ToLowerCase(cString::GetFileExt(asName)))
                {
                    continue;
                }
                tString sNewName = cString::SetFileExt(asName, *it);

                asFilePath = mpFileSearcher->GetFilePath(sNewName);
                if(asFilePath != _W(""))
                {
                    break;
                }
            }
        }
    }
}

//-----------------------------------------------------------------------

bool cSoundManager::IsSoundFormat(const tString &asExt)
{
    tString sExt = cString::ToLowerCase(asExt);
    for(tStringListIt it = mlstFileFormats.begin(); it != mlstFileFormats.end(); ++it)
    {
        if(cString::ToLowerCase(*it) == sExt)
        {
            return true;
        }
    }
    return false;
}

//-----------------------------------------------------------------------
}
