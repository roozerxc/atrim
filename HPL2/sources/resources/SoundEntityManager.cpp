#include "resources/SoundEntityManager.h"

#include "system/String.h"
#include "sound/Sound.h"
#include "resources/Resources.h"
#include "sound/SoundEntityData.h"
#include "system/LowLevelSystem.h"
#include "system/LoadTimer.h"
#include "sound/SoundHandler.h"
#include "sound/SoundChannel.h"
#include "resources/FileSearcher.h"
#include "system/FrameProfiler.h"

namespace hpl
{

//////////////////////////////////////////////////////////////////////////
// CONSTRUCTORS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

cSoundEntityManager::cSoundEntityManager(cSound* apSound, cResources *apResources)
    : iResourceManager(apResources->GetFileSearcher(), apResources->GetLowLevel(),
                       apResources->GetLowLevelSystem())
{
    mpSound = apSound;
    mpResources = apResources;
}

cSoundEntityManager::~cSoundEntityManager()
{
    DestroyAll();

    Log(" Done with sound entities\n");
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PUBLIC METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

void cSoundEntityManager::Preload(const tString& asFile)
{
    cSoundEntityData *pData = LoadSoundEntity(asFile);
    if(pData == NULL)
    {
        Warning("Couldn't preload sound entity '%s'\n", asFile.c_str());
        return;
    }

    pData->PreloadSounds();
}

//-----------------------------------------------------------------------

bool cSoundEntityManager::PreloadFile(const tString& asFile)
{
    //Not an error, the file can belong to another mod
    if(mpFileSearcher->GetFilePath(cString::SetFileExt(asFile, "snt")) == _W(""))
    {
        return false;
    }
    return LoadSoundEntity(asFile) != NULL;
}

//-----------------------------------------------------------------------

void cSoundEntityManager::AddSampleNames(const tString& asFile, std::set<tString>& a_setNames)
{
    if(PreloadFile(asFile) == false)
    {
        return;
    }

    cSoundEntityData *pData = LoadSoundEntity(asFile);
    if(pData == NULL || pData->GetStream())
    {
        return;
    }

    for(int lType = 0; lType < eSoundEntityType_LastEnum; ++lType)
    {
        eSoundEntityType type = (eSoundEntityType)lType;
        for(int i = 0; i < pData->GetSoundNum(type); ++i)
        {
            a_setNames.insert(pData->GetSoundName(type, i));
        }
    }
}

//-----------------------------------------------------------------------

cSoundEntityData *cSoundEntityManager::CreateSoundEntity(const tString& asName)
{
    cSoundEntityData *pData = LoadSoundEntity(asName);
    if(pData)
    {
        msetUsedFiles.insert(asName);
    }
    return pData;
}

//-----------------------------------------------------------------------

cSoundEntityData *cSoundEntityManager::LoadSoundEntity(const tString& asName)
{
    cLoadTimerScope loadTimer(eLoadTimer_Sound);

    tWString sPath;
    cSoundEntityData* pSoundEntity;
    tString asNewName;

    BeginLoad(asName);

    asNewName = cString::SetFileExt(asName, "snt");

    pSoundEntity = static_cast<cSoundEntityData *>(this->FindLoadedResource(asNewName, sPath));

    if(pSoundEntity == NULL && sPath != _W(""))
    {
        HPL_PROFILE_NAMED("sound entity", asNewName);
        pSoundEntity = hplNew( cSoundEntityData, (asNewName, mpResources, mpSound) );

        if(pSoundEntity->CreateFromFile(sPath))
        {
            AddResource(pSoundEntity);
        }
        else
        {
            hplDelete(pSoundEntity);
            pSoundEntity = NULL;
        }
    }

    if(pSoundEntity)
    {
        pSoundEntity->IncUserCount();
    }
    else
    {
        Error("Couldn't create SoundEntity '%s'\n", asNewName.c_str());
        if(sPath == _W(""))
        {
            cResources::ReportMissingFile("sound entity", asNewName);
        }
    }

    EndLoad();
    return pSoundEntity;
}

//-----------------------------------------------------------------------

void cSoundEntityManager::Unload(iResourceBase* apResource)
{

}
//-----------------------------------------------------------------------

void cSoundEntityManager::Destroy(iResourceBase* apResource)
{
    apResource->DecUserCount();

    if(apResource->HasUsers() == false)
    {
        RemoveResource(apResource);
        hplDelete(apResource);
    }
}

//-----------------------------------------------------------------------
}
