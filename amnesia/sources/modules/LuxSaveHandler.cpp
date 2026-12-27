#include "LuxSaveHandler.h"

#include "LuxMapHandler.h"
#include "LuxMap.h"
#include "LuxEntity.h"
#include "LuxProp.h"
#include "LuxPlayer.h"
#include "LuxInventory.h"
#include "LuxJournal.h"
#include "LuxMusicHandler.h"
#include "LuxMessageHandler.h"
#include "LuxSavedGameTypes.h"
#include "LuxEffectHandler.h"
#include "LuxGlobalDataHandler.h"
#include "LuxHintHandler.h"
#include "LuxHelpFuncs.h"
#include "LuxInsanityHandler.h"
#include "LuxProgressLogHandler.h"
#include "LuxLoadScreenHandler.h"
#include "LuxSavedGame.h"
#include "LuxConfigHandler.h"

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// CONSTRUCTORS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

volatile bool cLuxSaveHandlerThreadClass::mbHurry = false;
double cLuxSaveHandlerThreadClass::mdWorkStart = 0;

//A save takes over a second on slow CPUs, so it is written in short bursts with pauses.
static const double kSaveWorkTime = 0.002;
static const unsigned int kSavePauseMs = 8;

//-----------------------------------------------------------------------

cLuxSaveHandlerThreadClass::cLuxSaveHandlerThreadClass()
{
    mbPrioritySet = false;
    mlFinishedSaves = 0;
    mfLastSaveTime = 0;
    mpThread = NULL;
    mpSaveMutex = cPlatform::CreateMutEx();
}

cLuxSaveHandlerThreadClass::~cLuxSaveHandlerThreadClass()
{
    if(IsRunning())
    {
        mpThread->Stop();
        hplDelete(mpThread);
    }
    hplDelete(mpSaveMutex);
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PUBLIC METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

bool cLuxSaveHandlerThreadClass::IsRunning()
{
    return mpThread != NULL;
}

//-----------------------------------------------------------------------

void cLuxSaveHandlerThreadClass::SetUpThread()
{
    mpThread = cPlatform::CreateThread(this);
    mpThread->SetSleepTime(50);
    mpThread->Start();
}

//-----------------------------------------------------------------------

void cLuxSaveHandlerThreadClass::Save(cLuxSaveGame_SaveData* apSaveData, const tWString& asFile)
{
    if(apSaveData == NULL)
    {
        return;
    }

    mpSaveMutex->Lock();

    mvSaveData.push_back(apSaveData);
    mvSaveFileNames.push_back(asFile);

    mpSaveMutex->Unlock();
}

//-----------------------------------------------------------------------

void cLuxSaveHandlerThreadClass::ProcessPendingSaves()
{
    if(IsRunning() == false)
    {
        return;
    }

    HPL_PROFILE_SCOPE("SaveFinish");

    //The thread stops pausing, WriteSaves waits for it and writes what is left.
    mbHurry = true;
    WriteSaves(false);
    mbHurry = false;
}

//-----------------------------------------------------------------------

int cLuxSaveHandlerThreadClass::PopFinishedSaves(float& afSeconds)
{
    if(IsRunning() == false)
    {
        return 0;
    }

    mpSaveMutex->Lock();
    int lNum = mlFinishedSaves;
    afSeconds = mfLastSaveTime;
    mlFinishedSaves = 0;
    mpSaveMutex->Unlock();

    return lNum;
}

//-----------------------------------------------------------------------

//Written to another name first, so a crash or power loss while saving
//can't leave a broken file as the newest save.
bool cLuxSaveHandlerThreadClass::WriteSaveFile(cLuxSaveGame_SaveData* apSaveData, const tWString& asFile)
{
    tWString sTempFile = cString::GetFilePathW(asFile) + _W("save_in_progress.tmp");

    if(cSerializeClass::SaveToFile(apSaveData, sTempFile, "SaveGame") == false)
    {
        cPlatform::RemoveFile(sTempFile);
        return false;
    }

    if(cPlatform::RenameFile(sTempFile, asFile) == false)
    {
        //Another program can be holding on to the new file (virus scanners)
        bool bCopied = cPlatform::CloneFile(sTempFile, asFile, false);
        cPlatform::RemoveFile(sTempFile);
        if(bCopied == false)
        {
            Error("Could not write save file '%s'!\n", cString::To8Char(asFile).c_str());
            return false;
        }
    }
    return true;
}

//-----------------------------------------------------------------------

void cLuxSaveHandlerThreadClass::UpdateThread()
{
    //Checked first: the map handler can be gone already when the game exits.
    mpSaveMutex->Lock();
    bool bHasSaves = mvSaveData.empty() == false;
    mpSaveMutex->Unlock();
    if(bHasSaves == false)
    {
        return;
    }

    //High, so the thread gets its short bursts even if the game never sleeps on a single core CPU.
    //Set here because SDL can only change the priority of the calling thread.
    if(mbPrioritySet == false)
    {
        mbPrioritySet = true;
        mpThread->SetPriority(eThreadPrio_High);
    }

    WriteSaves(true);
}

//-----------------------------------------------------------------------

//Do not use the frame profiler in here, it only works on the main thread.
void cLuxSaveHandlerThreadClass::WriteSaves(bool abInBackground)
{
    //Locked before the queue is emptied. Otherwise the main thread could find the queue empty and
    //change the saved maps while the thread has not started on the save it took.
    iMutex* pMutex = gpBase->mpMapHandler->mpSavedGameMutex;
    pMutex->Lock();
    {
        std::vector<cLuxSaveGame_SaveData *> vSaveDataCopy;
        std::vector<tWString> vSaveFileNamesCopy;

        mpSaveMutex->Lock();
        vSaveDataCopy.swap(mvSaveData);
        vSaveFileNamesCopy.swap(mvSaveFileNames);
        mpSaveMutex->Unlock();

        mdWorkStart = cPlatform::GetApplicationTimeX();
        if(abInBackground)
        {
            cSerializeClass::SetSaveProgressFunc(GiveGameTime);
        }

        for(size_t i = 0; i < vSaveDataCopy.size(); ++i)
        {
            cLuxSaveGame_SaveData* pData = vSaveDataCopy[i];
            double dStartTime = cPlatform::GetApplicationTimeX();

            //Need to set saved maps before saving!
            pData->mpSavedMaps = gpBase->mpMapHandler->GetSavedMapCollection();

            bool bSaved = WriteSaveFile(pData, vSaveFileNamesCopy[i]);

            hplDelete(pData);

            if(bSaved)
            {
                mpSaveMutex->Lock();
                ++mlFinishedSaves;
                mfLastSaveTime = (float)(cPlatform::GetApplicationTimeX() - dStartTime);
                mpSaveMutex->Unlock();
            }
        }

        cSerializeClass::SetSaveProgressFunc(NULL);
    }
    pMutex->Unlock();
}

//-----------------------------------------------------------------------

//Called often by the serializer while saving on the thread.
void cLuxSaveHandlerThreadClass::GiveGameTime()
{
    if(mbHurry || cPlatform::GetApplicationTimeX() - mdWorkStart < kSaveWorkTime)
    {
        return;
    }

    cPlatform::Sleep(kSavePauseMs);
    mdWorkStart = cPlatform::GetApplicationTimeX();
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// CONSTRUCTORS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

cLuxSaveHandler::cLuxSaveHandler() : iLuxUpdateable("LuxSaveHandler")
{
    mlMaxAutoSaves =  gpBase->mpGameCfg->GetInt("Saving", "MaxAutoSaves", 20);
    mlSaveNameCount = 0;
}

//-----------------------------------------------------------------------

cLuxSaveHandler::~cLuxSaveHandler()
{
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PUBLIC METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

void cLuxSaveHandler::OnStart()
{

}

//-----------------------------------------------------------------------

void cLuxSaveHandler::Update(double adFixedDelta)
{
    float fSeconds = 0;
    if(mSaveHandlerThreadClass.PopFinishedSaves(fSeconds) > 0)
    {
        Log("Save file written in the background, took %.1f s\n", fSeconds);
    }
}

//-----------------------------------------------------------------------

void cLuxSaveHandler::Reset()
{
    mSaveHandlerThreadClass.ProcessPendingSaves();
}

//-----------------------------------------------------------------------

void cLuxSaveHandler::SaveGameToFile(const tWString& asFile, bool abSaveSnapshot)
{
    Log("-------- BEGIN SAVE TO: %s ---------\n", cString::To8Char(asFile).c_str());

    cLuxSaveGame_SaveData* pData = NULL;
    {
        HPL_PROFILE_SCOPE("SaveCollect");
        pData = CreateSaveGameData();
    }

    //The memory manager is not thread safe
#ifdef MEMORY_MANAGER_ACTIVE
    bool bBackground = false;
#else
    bool bBackground = gpBase->mpConfigHandler->mbBackgroundSaving;
#endif

    if(bBackground)
    {
        if(mSaveHandlerThreadClass.IsRunning() == false)
        {
            mSaveHandlerThreadClass.SetUpThread();
        }
        mSaveHandlerThreadClass.Save(pData, asFile);
    }
    else
    {
        HPL_PROFILE_SCOPE("SaveWrite");
        pData->mpSavedMaps = gpBase->mpMapHandler->GetSavedMapCollection();
        cLuxSaveHandlerThreadClass::WriteSaveFile(pData, asFile);
        hplDelete(pData);
    }


    // Save snapshot?
    if(abSaveSnapshot)
    {
        tWString sFileExt = cString::GetFileExtW(asFile);
        tWString sFileName = cString::SubW(asFile, 0, (int)asFile.size() - ((int)sFileExt.size() + 1)) +  _W(".jpg");

        cEngine *pEngine = gpBase->mpEngine;

        cBitmap *pBmp = pEngine->GetGraphics()->GetLowLevel()->CopyFrameBufferToBitmap();
        pEngine->GetResources()->GetBitmapLoaderHandler()->SaveBitmap(pBmp, sFileName, 0);
        hplDelete(pBmp);
    }

    Log("-------- END SAVE ---------\n");

}

//-----------------------------------------------------------------------

bool cLuxSaveHandler::LoadGameFromFile(const tWString& asFile)
{
    mSaveHandlerThreadClass.ProcessPendingSaves();

    Log("-------- BEGIN LOAD FROM %s ---------\n", cString::To8Char(asFile).c_str());

    cLuxSaveGame_SaveData * pSaveGame = hplNew(cLuxSaveGame_SaveData, ());

    bool bSaveIsLoaded = cSerializeClass::LoadFromFile(pSaveGame, asFile);

    if(bSaveIsLoaded == false)
    {
        hplDelete(pSaveGame);
        Error("Could not load save game from '%s'! Save file is missing or corrupt\n", cString::To8Char(asFile).c_str());
        Log("-------- END LOAD ---------\n");
        return false;
    }

    LoadSaveGameData(pSaveGame);

    hplDelete(pSaveGame);

    Log("-------- END LOAD ---------\n");
    return true;
}

//-----------------------------------------------------------------------

bool cLuxSaveHandler::AutoSave()
{
    //////////////////////
    // HARDMODE
    if (gpBase->mbHardMode)
    {
        return true;
    }


    DeleteOldestSaveFiles(gpBase->msProfileSavePath, mlMaxAutoSaves);

    SaveGameToFile(gpBase->msProfileSavePath + GetSaveName(_W("AutoSave")));

    return true;
}

//-----------------------------------------------------------------------

// ForceSave script function (Amnesia: Remodded 2.0): saves right away,
// with the script's name in front of the save file name.
bool cLuxSaveHandler::ForceSave(const tString& asName)
{
    // In hard mode, Continue only loads files named HardMode, so save it as
    // a hard mode save (Remodded's name would make Continue fail).
    if(gpBase->mbHardMode)
    {
        return HardModeSave();
    }

    // The name is the first of the '_' separated fields in the file name, so
    // keep only letters, digits and dashes, or the save shows as invalid.
    tString sName;
    for(size_t i = 0; i < asName.size(); ++i)
    {
        char c = asName[i];
        if((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-')
        {
            sName += c;
        }
    }
    if(sName == "")
    {
        sName = "Save";
    }

    // Same limit as autosaves, so a script saving often can't fill the folder
    DeleteOldestSaveFiles(gpBase->msProfileSavePath, mlMaxAutoSaves);

    SaveGameToFile(gpBase->msProfileSavePath + GetSaveName(cString::To16Char(sName)));

    return true;
}


//-----------------------------------------------------------------------

bool cLuxSaveHandler::AutoLoad(bool abResetProgressLogger)
{
    // Wait until any pending save is done.
    mSaveHandlerThreadClass.ProcessPendingSaves();

    //Get newest file (if any!)
    tWString sFile = GetNewestSaveFile(gpBase->msProfileSavePath);
    if(sFile == _W(""))
    {
        Error("Could not find a save file in '%s'!\n", cString::To8Char(gpBase->msProfileSavePath).c_str());
        return false;
    }

    ////////////////////////////////
    // HARDMODE
    if (gpBase->mbHardMode)
    {
        if (sFile.find(_W("HardMode")) == tWString::npos)
        {
            Error("Could not find a hard mode save file in '%s'!\n", cString::To8Char(gpBase->msProfileSavePath).c_str());
            return false;
        }
    }


    //Reset the progress logger.
    if(abResetProgressLogger)
    {
        gpBase->mpProgressLogHandler->CreateAndResetLogFile();
    }


    LoadGameFromFile(gpBase->msProfileSavePath + sFile);

    return true;
}

//-----------------------------------------------------------------------

bool cLuxSaveHandler::SaveFileExists()
{
    if(gpBase->msProfileSavePath == _W(""))
    {
        return false;
    }

    mSaveHandlerThreadClass.ProcessPendingSaves();

    return GetNewestSaveFile(gpBase->msProfileSavePath) != _W("");
}

//-----------------------------------------------------------------------

//////////////////////
// HARDMODE
bool cLuxSaveHandler::HardModeSave()
{
    SaveGameToFile(gpBase->msProfileSavePath + GetSaveName(_W("HardMode")));
    return true;
}

//-----------------------------------------------------------------------

cLuxSaveGame_SaveData *cLuxSaveHandler::CreateSaveGameData()
{
    cLuxSaveGame_SaveData *pSave = hplNew(cLuxSaveGame_SaveData, ());

    /////////////////////
    // HARDMODE

    pSave->mbHardmode = gpBase->mbHardMode;

    ////////////////////

    pSave->msMapFolder = gpBase->mpMapHandler->GetMapFolder();

    pSave->mInventory.FromInventory(gpBase->mpInventory);
    pSave->mJournal.FromJournal(gpBase->mpJournal);
    pSave->mPlayer.FromPlayer(gpBase->mpPlayer);
    pSave->mMap.FromMap(gpBase->mpMapHandler->GetCurrentMap());
    pSave->mMusicHandler.FromMusicHandler(gpBase->mpMusicHandler);
    pSave->mEffectHandler.FromEffectHandler(gpBase->mpEffectHandler);
    pSave->mGlobalDataHandler.FromGlobalDataHandler(gpBase->mpGlobalDataHandler);
    pSave->mHintHandler.FromHintHandler(gpBase->mpHintHandler);
    pSave->mInsanityHandler.FromInsanityHandler(gpBase->mpInsanityHandler);
    pSave->mLoadScreenHandler.FromLoadScreenHandler(gpBase->mpLoadScreenHandler);
    pSave->mSoundManager.FromSoundManager(gpBase->mpEngine->GetResources()->GetSoundManager());

    return pSave;
}

//-----------------------------------------------------------------------

void cLuxSaveHandler::LoadSaveGameData(cLuxSaveGame_SaveData *apSave)
{
    Log("LOADING SAVE GAME!\n");

    cLuxMap *pOldMap = NULL;
    cLuxMap *pCurrentMap = gpBase->mpMapHandler->GetCurrentMap();

    //////////////////////////////////////
    // Draw loading screen
    gpBase->mpLoadScreenHandler->DrawMenuScreen(true);

    //////////////////////////////////////
    // Destroy cache data
    gpBase->mpMapHandler->DestroyDataCache();

    ///////////////////
    // Reset stuff (A better way to do this? Some weak reset that can be broadcasted?)
    if(pCurrentMap)
    {
        gpBase->RunModuleMessage(eLuxUpdateableMessage_DestroyWorldEntities, pCurrentMap);

        gpBase->mpPlayer->Reset();
        gpBase->mpInventory->Reset();
        gpBase->mpJournal->Reset();
        gpBase->mpMusicHandler->Reset();
        gpBase->mpMessageHandler->Reset();
        gpBase->mpEffectHandler->Reset();
        gpBase->mpGlobalDataHandler->Reset();
        gpBase->mpHintHandler->Reset();
        gpBase->mpInsanityHandler->Reset();
        gpBase->mpLoadScreenHandler->Reset();
        gpBase->mpMapHandler->GetSavedMapCollection()->Reset();

        gpBase->mpEngine->GetSound()->GetSoundHandler()->StopAll(eSoundEntryType_World | eSoundEntryType_Gui);
        gpBase->mpEngine->GetSound()->GetMusicHandler()->Stop(100.0f);
    }


    ///////////////////
    // Setup variables
    tString msOldMapFolder = gpBase->mpMapHandler->GetMapFolder();
    gpBase->mpMapHandler->SetMapFolder(apSave->msMapFolder);

    bool bLoadNewMap = pCurrentMap == NULL ||
                       msOldMapFolder != gpBase->mpMapHandler->GetMapFolder() ||
                       pCurrentMap->GetFileName() != apSave->mMap.msFileName;
    bool bFreeOldMapFirst = pCurrentMap && bLoadNewMap && gpBase->mpMapHandler->GetFreeOldMapFirst();

    ///////////////////
    // Save cache
    // (it would keep the textures and models of the map that is freed)
    cLuxModelCache cache;
    if(bFreeOldMapFirst == false)
    {
        cache.Create();
    }

    ///////////////////
    // Load script files

    gpBase->mpInventory->LoadScript();
    gpBase->mpGlobalDataHandler->LoadScript();

    ///////////////////
    // Load new map
    if(bLoadNewMap)
    {
        if(bFreeOldMapFirst)
        {
            gpBase->mpMapHandler->FreeCurrentMap();
            pCurrentMap = NULL;
        }

        cLuxMap *pNewMap = gpBase->mpMapHandler->LoadMap(apSave->mMap.msFileName, false);
        if(pNewMap == NULL)
        {
            FatalError("Could not load quicksave map '%s'\n", apSave->mMap.msFileName.c_str());
        }

        // Destroy old and set new
        if(pCurrentMap)
        {
            gpBase->mpMapHandler->DestroyMap(pCurrentMap, false);
        }
        gpBase->mpMapHandler->SetCurrentMap(pNewMap, false, false, "");

        pCurrentMap = pNewMap;

        pCurrentMap->GetWorld()->DestroyAllSoundEntities();
        pCurrentMap->GetWorld()->DestroyAllParticleSystems();
    }
    /////////////////////
    //Clear current
    else
    {
        pCurrentMap->GetWorld()->DestroyAllSoundEntities();
        pCurrentMap->GetWorld()->DestroyAllParticleSystems();

        pCurrentMap->DestroyAllEntities();

        //Destroy all to be destroyed particle systems
        cParticleSystemIterator partIt = pCurrentMap->GetWorld()->GetParticleSystemIterator();
        while(partIt.HasNext())
        {
            cParticleSystem *pPS = partIt.Next();
            if(pPS->IsDying())
            {
                pPS->KillInstantly();
            }
        }

        //TODO: Destroy all special in player (???)

        // Create map data
        gpBase->RunModuleMessage(eLuxUpdateableMessage_CreateWorldEntities, pCurrentMap);
    }

    ///////////////////
    // Load save data
    apSave->mMap.ToMap(pCurrentMap);
    apSave->mHintHandler.ToHintHandler(pCurrentMap, gpBase->mpHintHandler);
    apSave->mPlayer.ToPlayer(pCurrentMap, gpBase->mpPlayer);
    apSave->mInventory.ToInventory(pCurrentMap, gpBase->mpInventory);
    apSave->mJournal.ToJournal(pCurrentMap, gpBase->mpJournal);
    apSave->mMusicHandler.ToMusicHandler(pCurrentMap, gpBase->mpMusicHandler);
    apSave->mEffectHandler.ToEffectHandler(pCurrentMap, gpBase->mpEffectHandler);
    apSave->mGlobalDataHandler.ToGlobalDataHandler(pCurrentMap, gpBase->mpGlobalDataHandler);
    apSave->mInsanityHandler.ToInsanityHandler(pCurrentMap, gpBase->mpInsanityHandler);
    apSave->mLoadScreenHandler.ToLoadScreenHandler(pCurrentMap, gpBase->mpLoadScreenHandler);

    ///////////////////
    // Load saved maps
    gpBase->mpMapHandler->SetSavedMapCollection(apSave->mpSavedMaps);

    ///////////////////
    //Hardmode
    gpBase->mbHardMode = apSave->mbHardmode;

    //////////////////////////////////
    //Clean up
    gpBase->mpHelpFuncs->CleanupData();

    ////////////
    // Preload sound after cleanup
    apSave->mSoundManager.ToSoundManager(gpBase->mpEngine->GetResources()->GetSoundManager());
    gpBase->PreloadStepAndJointSounds(pCurrentMap);

    ///////////////////
    // Destroy cache
    cache.Destroy();

    gpBase->mpLoadScreenHandler->EndLoadProgress();
}

//-----------------------------------------------------------------------

tWString cLuxSaveHandler::GetProperSaveName(const tWString &asFile)
{
    tWString sProperName;

    tWStringVec vSaveNameStrings;
    tWString sSeparator = _W("_");
    cString::GetStringVecW(asFile, vSaveNameStrings, &sSeparator);

    if(vSaveNameStrings.size() != 9)
    {
        return _W("INVALID SAVE FILE SYNTAX");
    }

    // Convert to upper in case of non-case sensitive name
    vSaveNameStrings[0][0] = cString::ToUpperCaseW(vSaveNameStrings[0])[0];
    vSaveNameStrings[1][0] = cString::ToUpperCaseW(vSaveNameStrings[1])[0];

    // Store prefix
    sProperName = vSaveNameStrings[0];
    sProperName += _W(" ");

    // Store map name
    sProperName += _W("- ") + kTranslate("Levels", cString::To8Char(vSaveNameStrings[1])) + _W(" -") ;
    sProperName += _W(" ");

    // Store date
    sProperName += vSaveNameStrings[4] + _W("/") + vSaveNameStrings[3] + _W("-") + vSaveNameStrings[2];
    sProperName += _W(" ");

    // Store time, adding a padding '0' if only one char
    for(int i = 5; i <= 7; ++i)
        if(vSaveNameStrings[i].size() == 1)
        {
            vSaveNameStrings[i] = _W("0") + vSaveNameStrings[i];
        }
    sProperName += vSaveNameStrings[5] + _W(":") + vSaveNameStrings[6] + _W(":") + vSaveNameStrings[7];

    return sProperName;
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PRIVATE METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

tWString cLuxSaveHandler::GetSaveName(const tWString &asPrefix)
{
    cLuxMap *pCurrentMap = gpBase->mpMapHandler->GetCurrentMap();

    tString sMapName = pCurrentMap->GetDisplayNameEntry();
    if(sMapName == "")
    {
        sMapName = "NULL";
    }

    //Number of saves in the same second, so they don't replace each other
    cDate currentDate = cPlatform::GetDate();
    if(currentDate != mLatestSaveDate)
    {
        mlSaveNameCount = 0;
    }
    else
    {
        mlSaveNameCount++;
    }
    mLatestSaveDate = currentDate;

    tWString sFileName =    asPrefix + _W("_") +
                            cString::To16Char(sMapName) + _W("_") +
                            cString::ToStringW(currentDate.year) + _W("_") +
                            cString::ToStringW(currentDate.month + 1) + _W("_") +
                            cString::ToStringW(currentDate.month_day) + _W("_") +
                            cString::ToStringW(currentDate.hours) + _W("_") +
                            cString::ToStringW(currentDate.minutes) + _W("_") +
                            cString::ToStringW(currentDate.seconds) + _W("_") +
                            cString::ToStringW(mlSaveNameCount) +
                            _W(".sav");

    return sFileName;
}

cLuxSaveHandler::tSaveFileAge cLuxSaveHandler::GetSaveFileAge(const cDate &aDate, const tWString &asFile)
{
    tSaveFileAge age;
    age.first = aDate;

    //The last 7 parts: year, month, day, hour, minute, second and number (see GetSaveName)
    tWStringVec vParts;
    tWString sSeparator = _W("_.");
    cString::GetStringVecW(cString::SetFileExtW(asFile, _W("")), vParts, &sSeparator);
    if(vParts.size() >= 7)
    {
        for(size_t i = vParts.size() - 7; i < vParts.size(); ++i)
        {
            age.second.push_back(cString::ToInt(cString::To8Char(vParts[i]).c_str(), 0));
        }
    }
    return age;
}

//-----------------------------------------------------------------------

void cLuxSaveHandler::DeleteOldestSaveFiles(const tWString &asFolder, int alMax)
{
    //////////////////////////
    // Get save files
    tWStringList lstFiles;
    cPlatform::FindFilesInDir(lstFiles, asFolder, _W("*.sav"));

    //////////////////////////
    // If more than max, delete the oldest. Continue until delete failed or size is below max.
    size_t lLastSize = 0;
    while( (int)lstFiles.size() >= alMax && lLastSize != lstFiles.size())
    {
        tSaveFileAge oldestDate;
        tWStringListIt oldestIt = lstFiles.end();
        tWString sOldestPath;

        bool bFirst = true;

        //////////////////////////////////////////
        //Iterate the files and look for oldest
        for(tWStringListIt it = lstFiles.begin(); it != lstFiles.end(); ++it)
        {
            tWString sFile = *it;
            tWString sPath = asFolder + sFile;
            tSaveFileAge fileDate = GetSaveFileAge(cPlatform::FileCreationDate(sPath), sFile);

            //Log(" '%s' date: %s\n", cString::To8Char(sFile).c_str(), fileDate.ToString().c_str());

            if(bFirst || fileDate < oldestDate)
            {
                bFirst = false;
                oldestDate = fileDate;
                sOldestPath = sPath;
                oldestIt = it;
            }
        }

        //////////////////////////////////////////
        //Delete the oldest file and remove from list.
        //Log("Oldest: '%s'\n", cString::To8Char(sOldestPath).c_str());
        lLastSize = lstFiles.size();
        if(oldestIt != lstFiles.end())
        {
            cPlatform::RemoveFile(sOldestPath);
            lstFiles.erase(oldestIt);
        }
    }

}

tWString cLuxSaveHandler::GetNewestSaveFile(const tWString &asFolder)
{
    //////////////////////////
    // Get save files
    tWStringList lstFiles;
    cPlatform::FindFilesInDir(lstFiles, asFolder, _W("*.sav"));

    if(lstFiles.empty())
    {
        return _W("");
    }

    tSaveFileAge newestDate;
    tWString sNewestFile;
    bool bFirst = true;

    //////////////////////////////////////////
    //Iterate the files and look for newest
    for(tWStringListIt it = lstFiles.begin(); it != lstFiles.end(); ++it)
    {
        tWString sFile = *it;
        tWString sPath = asFolder + sFile;
        tSaveFileAge fileDate = GetSaveFileAge(cPlatform::FileModifiedDate(sPath), sFile);

        if(bFirst || fileDate > newestDate)
        {
            bFirst = false;
            newestDate = fileDate;
            sNewestFile = sFile;
        }
    }

    return sNewestFile;
}

