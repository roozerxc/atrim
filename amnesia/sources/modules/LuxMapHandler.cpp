#include "LuxMapHandler.h"

#include "LuxMap.h"
#include "LuxPlayer.h"
#include "LuxEffectRenderer.h"
#include "LuxEffectHandler.h"
#include "LuxDebugHandler.h"
#include "LuxHelpFuncs.h"
#include "LuxSavedGame.h"
#include "LuxSaveHandler.h"
#include "LuxConfigHandler.h"
#include "LuxLoadScreenHandler.h"
#include "LuxMainMenu.h"

#include "LuxEnemy.h"

//////////////////////////////////////////////////////////////////////////
// SOUND ENTITY CALLBACK
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

cMapHandlerSoundCallback::cMapHandlerSoundCallback()
{
    ///////////////////////
    //Load document
    tString sFile = "sounds/EnemySounds.dat";
    iXmlDocument* pXmlDoc = gpBase->mpEngine->GetResources()->LoadXmlDocument(sFile);
    if(pXmlDoc == NULL)
    {
        Error("Couldn't load XML file '%s'!\n", sFile.c_str());
        return;
    }

    //////////////////////
    // Load data
    cXmlNodeListIterator it = pXmlDoc->GetChildIterator();
    while(it.HasNext())
    {
        cXmlElement *pChildElem = it.Next()->ToElement();

        tString sName = pChildElem->GetAttributeString("name");
        mvEnemyHearableSounds.push_back(sName);
    }

    gpBase->mpEngine->GetResources()->DestroyXmlDocument( pXmlDoc );
}

//-----------------------------------------------------------------------

void cMapHandlerSoundCallback::OnStart(cSoundEntity *apSoundEntity)
{
    cLuxMap *pMap = gpBase->mpMapHandler->GetCurrentMap();
    if(pMap == NULL)
    {
        return;
    }

    ///////////////////////////
    //Check if the sound is something to worry bout
    tString sTypeName = apSoundEntity->GetData()->GetName();

    bool bUsed = false;
    for(size_t i = 0; i < mvEnemyHearableSounds.size(); ++i)
    {
        tString &sName = mvEnemyHearableSounds[i];
        if(sTypeName.size() >= sName.size() && sName == sTypeName.substr(0, sName.size()))
        {
            bUsed = true;
            break;
        }
    }
    if(bUsed == false)
    {
        return;
    }

    ///////////////////////////
    //Iterate enemies and send sound message to those close enough
    float fMaxDist = apSoundEntity->GetMaxDistance();
    float fMinDist = apSoundEntity->GetMaxDistance();
    float fVolume =  apSoundEntity->GetData()->GetAIVolume();
    cVector3f vPos = apSoundEntity->GetWorldPosition();

    pMap->BroadcastEnemySoundMessage(vPos, fVolume, fMinDist, fMaxDist, sTypeName);
}

//-----------------------------------------------------------------------


//////////////////////////////////////////////////////////////////////////
// RENDER CALLBACK
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

cLuxDebugRenderCallback::cLuxDebugRenderCallback()
{
}

//-----------------------------------------------------------------------

void cLuxDebugRenderCallback::OnPostSolidDraw(cRendererCallbackFunctions* apFunctions)
{
    if(mpPhysicsWorld)
    {
        apFunctions->SetMatrix(NULL);
        apFunctions->SetBlendMode(eMaterialBlendMode_Alpha);
        apFunctions->SetTextureRange(NULL, 0);
        apFunctions->SetProgram(NULL);

        apFunctions->SetDepthTest(true);
        apFunctions->SetDepthWrite(false);

        //mpPhysicsWorld->RenderDebugGeometry(apFunctions->GetLowLevelGfx(), cColor(1,1,1,1));
    }

    gpBase->mpDebugHandler->RenderSolid(apFunctions);
    gpBase->mpMapHandler->RenderSolid(apFunctions);
    gpBase->mpPlayer->RenderSolid(apFunctions);
    gpBase->mpEffectRenderer->RenderSolid(apFunctions);
}

//-----------------------------------------------------------------------

void cLuxDebugRenderCallback::OnPostTranslucentDraw(cRendererCallbackFunctions* apFunctions)
{
    gpBase->mpPlayer->RenderTrans(apFunctions);
    gpBase->mpEffectRenderer->RenderTrans(apFunctions);
}

//-----------------------------------------------------------------------


//////////////////////////////////////////////////////////////////////////
// CONSTRUCTORS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

cLuxMapHandler::cLuxMapHandler() : iLuxUpdateable("LuxMapHandler")
{
    //////////////////////////
    //Create and setup view port
    mpViewport = gpBase->mpEngine->GetScene()->CreateViewport();
    gpBase->mpEngine->GetScene()->SetCurrentListener(mpViewport);

    //////////////////////////
    //Set up post effects
    cGraphics *pGraphics = gpBase->mpEngine->GetGraphics();
    cPostEffectComposite *pPostEffectComp = pGraphics->CreatePostEffectComposite();
    mpViewport->SetPostEffectComposite(pPostEffectComp);

    cPostEffectParams_ColorConvTex lightGradeParams;
    lightGradeParams.msTextureFile = gpBase->mpMainConfig->GetString("GraphicsAdvanced", "LightColorGradeFile", "core_light_colorgrade.tga");
    lightGradeParams.mfFadeAlpha = 1.0f;
    mpPostEffect_LightColorGrade = pGraphics->CreatePostEffect(&lightGradeParams);
    pPostEffectComp->AddPostEffect(mpPostEffect_LightColorGrade, 1);
    mpPostEffect_LightColorGrade->SetActive(true);

    //Bloom
    cPostEffectParams_Bloom bloomParams;
    bloomParams.mfBlurSize = 1.0f;
    bloomParams.mvRgbToIntensity = bloomParams.mvRgbToIntensity * 1.0f;
    mpPostEffect_Bloom = pGraphics->CreatePostEffect(&bloomParams);
    pPostEffectComp->AddPostEffect(mpPostEffect_Bloom, 100);

    //Motion blur (replaces the image trail, which scripts can no longer turn on).
    //Always active, the options menu setting disables it. It must be the very first effect:
    //it reads the view model mask from the alpha of the renderer output.
    cPostEffectParams_MotionBlur motionBlurParams;
    mpPostEffect_MotionBlur = pGraphics->CreatePostEffect(&motionBlurParams);
    pPostEffectComp->AddPostEffect(mpPostEffect_MotionBlur, 2000);
    mpPostEffect_MotionBlur->SetDisabled(true);
    mpPostEffect_MotionBlur->SetActive(true);

    //Radial
    cPostEffectParams_RadialBlur radialBlurParams;
    radialBlurParams.mfSize = 0.0f;
    mpPostEffect_RadialBlur = pGraphics->CreatePostEffect(&radialBlurParams);
    pPostEffectComp->AddPostEffect(mpPostEffect_RadialBlur, 9);
    mpPostEffect_RadialBlur->SetActive(false);

    //Sepia
    cPostEffectParams_ColorConvTex sepiaParams;
    sepiaParams.msTextureFile = "colorconv_sepia.tga";
    sepiaParams.mfFadeAlpha = 0.0f;
    mpPostEffect_Sepia = pGraphics->CreatePostEffect(&sepiaParams);
    pPostEffectComp->AddPostEffect(mpPostEffect_Sepia, 4);
    mpPostEffect_Sepia->SetActive(false);

    //Color grading, turned on by cLuxEffect_ColorGrading when a map has a lookup table
    cPostEffectParams_ColorGrading colorGradingParams;
    mpPostEffect_ColorGrading = static_cast<cPostEffect_ColorGrading *>(pGraphics->CreatePostEffect(&colorGradingParams));
    pPostEffectComp->AddPostEffect(mpPostEffect_ColorGrading, 3);
    mpPostEffect_ColorGrading->SetActive(false);

    //////////////////////////
    //Saving
    mpSavedGame = hplNew( cLuxSavedGameMapCollection, () );


    //////////////////////////
    //Callbacks
    mpSoundCallback = hplNew( cMapHandlerSoundCallback, () );
    cSoundEntity::AddGlobalCallback(mpSoundCallback);

    //////////////////////////
    //Threading
    mpSavedGameMutex = cPlatform::CreateMutEx();

    //////////////////////////
    //Variables
    mbPausedSoundsAndMusic = false;
    mpDataCache = NULL;

    Reset();
}

//-----------------------------------------------------------------------

cLuxMapHandler::~cLuxMapHandler()
{
    hplDelete(mpSavedGame);
    hplDelete(mpSavedGameMutex);
    hplDelete(mpSoundCallback);
    STLDeleteAll(mlstMaps);
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PUBLIC METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

void cLuxMapHandler::OnStart()
{
    //////////////////////
    //Set up viewport
    mpViewport->SetCamera(gpBase->mpPlayer->GetCamera());

    mpViewport->AddGuiSet(gpBase->mpGameDebugSet);
    mpViewport->AddGuiSet(gpBase->mpGameHudSet);


    mpViewport->AddRendererCallback(&mRenderCallback);
    UpdateViewportRenderProperties();
}

//-----------------------------------------------------------------------

void cLuxMapHandler::UpdateViewportRenderProperties()
{
    cRenderSettings *pRenderSettings = mpViewport->GetRenderSettings();
    //Fullbright G-buffer mode: no reflections or shadows (the config keeps the user's setting)
    bool bFullbright = cRendererDeferred::GetFullbrightActive();
    pRenderSettings->mbRenderWorldReflection = gpBase->mpConfigHandler->mbWorldReflection && bFullbright == false;
    pRenderSettings->mbRenderShadows = gpBase->mpConfigHandler->mbShadowsActive && bFullbright == false;
    //Off: no occlusion queries for objects (they can hang some old drivers), frustum culling only.
    pRenderSettings->mbUseOcclusionCulling = gpBase->mpConfigHandler->mbOcclusionCulling;
}

//-----------------------------------------------------------------------

void cLuxMapHandler::Update(double adFixedDelta)
{
    //TODO: Bad placement! Moooove!
    gpBase->mpEffectRenderer->ClearRenderLists();

    CheckMapChange(adFixedDelta);

    if(mpCurrentMap && mMapChangeData.mbActive == false)
    {
        mpCurrentMap->Update(adFixedDelta);
    }
}

//-----------------------------------------------------------------------

void cLuxMapHandler::Reset()
{
    // Stop all sounds (deleting maps will stop world entries, but will let GUI ones live)
    cSound *pSound = gpBase->mpEngine->GetSound();
    pSound->GetSoundHandler()->StopAll(eSoundEntryType_All);

    STLDeleteAll(mlstMaps);
    mpCurrentMap = NULL;

    ResumeSoundsAndMusic(); //Make sure that all sounds and music are resumed!

    msMapFolder = "";

    mbUpdateActive = true;

    mMapChangeData.mbActive = false;

    //A save still being written needs the saved maps
    gpBase->mpSaveHandler->GetThreadClass()->ProcessPendingSaves();
    mpSavedGame->Reset();

    gpBase->ReleasePreloadedFiles();
    gpBase->mpHelpFuncs->CleanupData();

    DestroyDataCache();
}

//-----------------------------------------------------------------------

void cLuxMapHandler::OnQuit()
{
    gpBase->mpEngine->GetUpdater()->SetContainer("MainMenu");

    gpBase->mpLoadScreenHandler->DrawMenuScreen(true);

    //Destroy map
    cLuxMapHandler *mpMapHandler = gpBase->mpMapHandler;
    if(mpMapHandler->GetCurrentMap())
    {
        //Save
        gpBase->mpSaveHandler->AutoSave();

        mpMapHandler->DestroyMap(mpMapHandler->GetCurrentMap(), false);

        //Reset game
        gpBase->mpEngine->GetUpdater()->BroadcastMessageToAll(eUpdateableMessage_Reset);
        gpBase->SetCustomStory(NULL);
    }

    //Start up menu again
    gpBase->mpMainMenu->OnLeaveContainer("");
    gpBase->mpMainMenu->OnEnterContainer("");
}


//-----------------------------------------------------------------------

void cLuxMapHandler::LoadUserConfig()
{
    mbShowCommentary = gpBase->mpUserConfig->GetBool("Game", "ShowCommentary", false);
}

void cLuxMapHandler::SaveUserConfig()
{
    gpBase->mpUserConfig->SetBool("Game", "ShowCommentary", mbShowCommentary);
}

//-----------------------------------------------------------------------

void cLuxMapHandler::CreateDataCache()
{
    if(mpDataCache)
    {
        DestroyDataCache();
    }

    mpDataCache = hplNew(cLuxModelCache, () );
    mpDataCache->Create();
}

void cLuxMapHandler::DestroyDataCache()
{
    if(mpDataCache == NULL)
    {
        return;
    }
    hplDelete(mpDataCache);
    mpDataCache = NULL;
}

//-----------------------------------------------------------------------

void cLuxMapHandler::SetUpdateActive(bool abX)
{
    mbUpdateActive = abX;

    if(mpCurrentMap)
    {
        mpCurrentMap->GetWorld()->SetActive(mbUpdateActive);
    }
}

//-----------------------------------------------------------------------

void cLuxMapHandler::RenderSolid(cRendererCallbackFunctions* apFunctions)
{
    //mpViewport->GetRenderSettings()->mbLog = false;
    if(mpCurrentMap)
    {
        mpCurrentMap->OnRenderSolid(apFunctions);
    }
}

//-----------------------------------------------------------------------

void cLuxMapHandler::OnEnterContainer(const tString& asOldContainer)
{
    mpViewport->SetActive(true);
    mpViewport->SetVisible(true);

    if(mpCurrentMap)
    {
        mpCurrentMap->GetWorld()->SetActive(true);
    }

    ResumeSoundsAndMusic();
}

void cLuxMapHandler::OnLeaveContainer(const tString& asNewContainer)
{
    mpViewport->SetActive(false);
    mpViewport->SetVisible(false);

    if(mpCurrentMap)
    {
        mpCurrentMap->GetWorld()->SetActive(false);
    }
}


//-----------------------------------------------------------------------

void cLuxMapHandler::ChangeMap(const tString& asMapName, const tString& asStartPos, const tString& asStartSound, const tString& asEndSound)
{
    mMapChangeData.mbActive = true;
    mMapChangeData.msMapFile = cString::SetFileExt(asMapName, "map");
    mMapChangeData.msStartPos = asStartPos;
    mMapChangeData.msSound = asEndSound;

    gpBase->mpHelpFuncs->PlayGuiSoundData(asStartSound, eSoundEntryType_Gui);

    gpBase->mpEffectHandler->GetFade()->FadeOut(1.5f);

    gpBase->mpPlayer->SetActive(false);
}

//-----------------------------------------------------------------------

cLuxMap *cLuxMapHandler::LoadMap(const tString& asFileName, bool abLoadEntities)
{
    gpBase->CollectPlayedSounds();

    gpBase->mpEffectHandler->GetColorGrading()->InitializeLUT(FileToMapName(asFileName) + "_colorgrading.png");

    //Also for the files loaded after the map, in PreloadMapSounds
    cXmlPackScope xmlPackScope(gpBase->mpEngine->GetResources()->GetFileSearcher(), msMapFolder + asFileName);

    cLuxMap *pMap = hplNew( cLuxMap, ( FileToMapName(asFileName)) );

    pMap->LoadFromFile(msMapFolder + asFileName, abLoadEntities);

    gpBase->PreloadMapSounds(FileToMapName(asFileName));

    gpBase->mpLoadScreenHandler->OnMapFileLoaded();

    mlstMaps.push_back(pMap);

    return pMap;
}
//-----------------------------------------------------------------------

void cLuxMapHandler::DestroyMap(cLuxMap* apMap, bool abLoadingSaveGame)
{
    ////////////////////////////////
    //If the map do me destroyed is current, make sure it is not current
    if(mpCurrentMap == apMap)
    {
        SetCurrentMap(NULL, abLoadingSaveGame, false, "");
    }

    STLFindAndDelete(mlstMaps, apMap);
}

//-----------------------------------------------------------------------

bool cLuxMapHandler::GetFreeOldMapFirst()
{
    int lMode = gpBase->mpConfigHandler->mlFreeOldMapFirst;
    if(lMode >= 0)
    {
        return lMode != 0;
    }

    //Two large maps together need about 1 GB
    int lMemoryMB = cPlatform::GetPhysicalMemory();
    return lMemoryMB > 0 && lMemoryMB <= 1536;
}

//-----------------------------------------------------------------------

void cLuxMapHandler::FreeCurrentMap()
{
    if(mpCurrentMap == NULL)
    {
        return;
    }

    tString sName = mpCurrentMap->GetName();
    int lBeforeMB, lAfterMB, lPeakMB, lLargestFreeMB;
    bool bMemoryKnown = cPlatform::GetMemoryUse(lBeforeMB, lPeakMB, lLargestFreeMB);

    DestroyMap(mpCurrentMap, false);
    gpBase->ReleasePreloadedFiles();
    gpBase->mpHelpFuncs->CleanupData();

    if(bMemoryKnown && cPlatform::GetMemoryUse(lAfterMB, lPeakMB, lLargestFreeMB))
    {
        Log("Freed map '%s' before loading the next one: %d MB used, %d MB before\n", sName.c_str(), lAfterMB, lBeforeMB);
    }
}

//-----------------------------------------------------------------------

void cLuxMapHandler::SetCurrentMap(cLuxMap* apMap, bool abRunScript, bool abFirstTime, const tString& asPlayerPos)
{
    if(mpCurrentMap == apMap)
    {
        return;
    }

    //////////////////////////////////
    //Unload stuff from previous map
    if(mpCurrentMap)
    {
        gpBase->SaveShaderWarmList();
        gpBase->SaveSoundPreloadList();

        mpCurrentMap->OnLeave(abRunScript);

        //Leave callback for modules
        gpBase->RunModuleMessage(eLuxUpdateableMessage_DestroyWorldEntities, mpCurrentMap);
        gpBase->RunModuleMessage(eLuxUpdateableMessage_OnMapLeave, mpCurrentMap);
    }

    mpCurrentMap = apMap;

    cRenderInterpolation::SnapAll();

    //////////////////////////////////
    //Setup stuff for previous map
    if(mpCurrentMap)
    {
        //Enter callback for modules
        gpBase->RunModuleMessage(eLuxUpdateableMessage_CreateWorldEntities, mpCurrentMap);
        gpBase->RunModuleMessage(eLuxUpdateableMessage_OnMapEnter, mpCurrentMap);

        //Set the player position
        mpCurrentMap->PlacePlayerAtStartPos(asPlayerPos);

        //Create an automatic checkpoint
        mpCurrentMap->SetCheckPoint("_auto", asPlayerPos, "", false);

        //Map enter callback
        mpCurrentMap->OnEnter(abRunScript, abFirstTime);

        //Set this as world in viewport
        mpViewport->SetWorld(mpCurrentMap->GetWorld());

        mRenderCallback.mpPhysicsWorld = mpCurrentMap->GetPhysicsWorld();
        mRenderCallback.mpLowLevelGfx = gpBase->mpEngine->GetGraphics()->GetLowLevel();

        if(abRunScript)
        {
            PreSettlePhysics();
        }
    }
    else
    {
        //If no map, set NULL as world
        mpViewport->SetWorld(NULL);
    }
}

//-----------------------------------------------------------------------

void cLuxMapHandler::PreSettlePhysics()
{
    ////////////////////////////
    // The first physics steps after a map is loaded are slow (every body is awake, contacts and
    // caches are new): 15-50 ms ticks while the screen fades in. Run them behind the load screen.
    int lSteps = gpBase->mpConfigHandler->mlPhysicsPreSettleSteps;
    if(lSteps <= 0 || mpCurrentMap == NULL || mpCurrentMap->GetPhysicsWorld() == NULL)
    {
        return;
    }

    //Impact sounds from objects settling would play all at once, drop them.
    cSoundHandler *pSoundHandler = gpBase->mpEngine->GetSound()->GetSoundHandler();
    bool bWasSilent = pSoundHandler->GetSilent();
    pSoundHandler->SetSilent(true);

    double fStepSize = 1.0 / (double)cMath::Max(cEngine::GetLogicUpdatesPerSec(), 1);
    double fStart = cPlatform::GetApplicationTimeX();

    iPhysicsWorld *pPhysicsWorld = mpCurrentMap->GetPhysicsWorld();
    for(int i = 0; i < lSteps; ++i)
    {
        pPhysicsWorld->Update(fStepSize);
        mpCurrentMap->UpdateEntityCollideCallbacks(fStepSize);
    }

    pSoundHandler->SetSilent(bWasSilent);

    Log("Physics pre-settle: %d steps in %.0f ms\n", lSteps, (cPlatform::GetApplicationTimeX() - fStart) * 1000.0);
}

//-----------------------------------------------------------------------

void cLuxMapHandler::PauseSoundsAndMusic()
{
    if(mbPausedSoundsAndMusic)
    {
        return;
    }

    cSound *pSound = gpBase->mpEngine->GetSound();
    pSound->GetSoundHandler()->PauseAll(eSoundEntryType_All);
    pSound->GetMusicHandler()->Pause();
    mbPausedSoundsAndMusic = true;
}

void cLuxMapHandler::ResumeSoundsAndMusic()
{
    if(mbPausedSoundsAndMusic)
    {
        cSound *pSound = gpBase->mpEngine->GetSound();
        pSound->GetSoundHandler()->ResumeAll(eSoundEntryType_All);
        pSound->GetMusicHandler()->Resume();
        mbPausedSoundsAndMusic = false;
    }
}

//-----------------------------------------------------------------------

void cLuxMapHandler::ClearSaveMapCollection()
{
    gpBase->mpSaveHandler->GetThreadClass()->ProcessPendingSaves();
    mpSavedGameMutex->Lock();
    mpSavedGame->Reset();
    mpSavedGameMutex->Unlock();
}

//-----------------------------------------------------------------------

void cLuxMapHandler::SetSavedMapCollection(cLuxSavedGameMapCollection *apMaps)
{
    gpBase->mpSaveHandler->GetThreadClass()->ProcessPendingSaves();
    mpSavedGameMutex->Lock();
    {
        hplDelete(mpSavedGame);

        mpSavedGame = apMaps;
    }
    mpSavedGameMutex->Unlock();
}

//-----------------------------------------------------------------------

void cLuxMapHandler::AppLostInputFocus()
{
    PauseSoundsAndMusic();
}

//-----------------------------------------------------------------------

void cLuxMapHandler::AppGotInputFocus()
{
    ResumeSoundsAndMusic();
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PRIVATE METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

void cLuxMapHandler::LoadMainConfig()
{
    mpPostEffect_Bloom->SetDisabled(gpBase->mpMainConfig->GetBool("Graphics", "PostEffectBloom", true) == false);
    {
        cPostEffectParams_MotionBlur motionBlurParams;
        //Longest exposure in 1/60ths of a second: 0.5 = 1/120 s (180 degree shutter at 60 fps). Never more than one frame.
        motionBlurParams.mfShutter = cMath::Clamp(gpBase->mpMainConfig->GetFloat("Graphics", "MotionBlurAmount", 0.5f), 0.0f, 2.0f) / 60.0f;
        motionBlurParams.mfMaxLength = cMath::Clamp(gpBase->mpMainConfig->GetFloat("Graphics", "MotionBlurMaxLength", 0.04f), 0.0f, 0.25f);
        motionBlurParams.mbHighQuality = gpBase->mpMainConfig->GetInt("Graphics", "MotionBlurQuality", 1) != 0;
        mpPostEffect_MotionBlur->SetParams(&motionBlurParams);
    }
    mpPostEffect_MotionBlur->SetDisabled(gpBase->mpMainConfig->GetBool("Graphics", "PostEffectMotionBlur", false) == false);
    mpPostEffect_Sepia->SetDisabled(gpBase->mpMainConfig->GetBool("Graphics", "PostEffectSepia", true) == false);
    mpPostEffect_RadialBlur->SetDisabled(gpBase->mpMainConfig->GetBool("Graphics", "PostEffectRadialBlur", true) == false);
    //The LUT is only used in LightColorGradeMode 1 (2 does the grade in the light shader)
    mpPostEffect_LightColorGrade->SetDisabled(gpBase->mpConfigHandler->mlLightColorGradeMode != 1);

    //Fullbright G-buffer mode: albedo only, no post effects (the options menu hides them).
    //SaveMainConfig does not write them in this mode, so the user's settings stay in the config.
    if(cRendererDeferred::GetFullbrightActive())
    {
        mpPostEffect_Bloom->SetDisabled(true);
        mpPostEffect_MotionBlur->SetDisabled(true);
        mpPostEffect_Sepia->SetDisabled(true);
        mpPostEffect_RadialBlur->SetDisabled(true);
        mpPostEffect_LightColorGrade->SetDisabled(true);
    }

    cRenderSettings *pRenderSettings = mpViewport->GetRenderSettings();
}

void cLuxMapHandler::SaveMainConfig()
{
    //Fullbright forces them off, keep the user's settings from the config file instead
    bool bSavePostEffects = cRendererDeferred::GetFullbrightActive() == false;
    if(bSavePostEffects)
    {
        gpBase->mpMainConfig->SetBool("Graphics", "PostEffectBloom", mpPostEffect_Bloom->IsDisabled() == false);
        gpBase->mpMainConfig->SetBool("Graphics", "PostEffectMotionBlur", mpPostEffect_MotionBlur->IsDisabled() == false);
    }
    {
        cPostEffectParams_MotionBlur motionBlurParams;
        mpPostEffect_MotionBlur->GetParams(&motionBlurParams);
        gpBase->mpMainConfig->SetFloat("Graphics", "MotionBlurAmount", motionBlurParams.mfShutter * 60.0f);
        gpBase->mpMainConfig->SetFloat("Graphics", "MotionBlurMaxLength", motionBlurParams.mfMaxLength);
        gpBase->mpMainConfig->SetInt("Graphics", "MotionBlurQuality", motionBlurParams.mbHighQuality ? 1 : 0);
    }
    if(bSavePostEffects)
    {
        gpBase->mpMainConfig->SetBool("Graphics", "PostEffectSepia", mpPostEffect_Sepia->IsDisabled() == false);
        gpBase->mpMainConfig->SetBool("Graphics", "PostEffectRadialBlur", mpPostEffect_RadialBlur->IsDisabled() == false);
    }
}

//-----------------------------------------------------------------------

tString cLuxMapHandler::FileToMapName(const tString& asFile)
{
    return cString::ToLowerCase(cString::GetFileName(cString::SetFileExt(asFile, "")));
}

//-----------------------------------------------------------------------

void cLuxMapHandler::SetShowCommentary(bool abX)
{
    mbShowCommentary = abX;

    if(mbShowCommentary == false)
    {
        gpBase->mpEffectHandler->GetPlayCommentary()->Stop();
    }
}

//-----------------------------------------------------------------------

void cLuxMapHandler::CheckMapChange(double adFixedDelta)
{
    if(mMapChangeData.mbActive == false)
    {
        return;
    }
    if(gpBase->mpEffectHandler->GetFade()->IsFading())
    {
        return;
    }

    ///////////////////////////////////////
    // Setup variables
    float fTimeTaken = 0;

    ///////////////////////////////////////
    // Fade out and disable player
    mMapChangeData.mbActive = false;
    gpBase->mpEffectHandler->GetFade()->FadeIn(2.0f);
    gpBase->mpPlayer->SetActive(true);

    ///////////////////////////////////////
    // Write pending savegame queries
    cLuxSaveHandlerThreadClass* pThreadClass = gpBase->mpSaveHandler->GetThreadClass();
    if(pThreadClass->IsRunning())
    {
        pThreadClass->ProcessPendingSaves();
    }

    //////////////////////////////////
    //Clean up
    // Must do this before OnEnter!
    tString sNewMapName = FileToMapName(mMapChangeData.msMapFile);
    if(mpCurrentMap->GetName() != sNewMapName)
    {
        gpBase->ReleasePreloadedFiles();
    }
    gpBase->mpHelpFuncs->CleanupData();

    ///////////////////////
    // Load map
    if(mpCurrentMap->GetName() != sNewMapName)
    {
        mpSavedGameMutex->Lock();

        //////////////////////
        // Run onleave before saving!
        mpCurrentMap->RunCallback("OnLeave", cScriptArgs(), false);//since script is not run in SetCurrenMap

        ///////////////////////////////////////
        // Draw loading screen
        unsigned long lLoadStartTime = cPlatform::GetApplicationTime();
        gpBase->mpLoadScreenHandler->DrawGameScreen();

        //////////////////////
        // Save old map
        // (after a save made by OnLeave, it needs the saved maps as they are now)
        pThreadClass->ProcessPendingSaves();
        mpSavedGame->SaveMap(mpCurrentMap);
        gpBase->mpLoadScreenHandler->SetLoadProgress(0.05f, true);

        //////////////////////
        // Fadeout sounds and disable stop (meaning they will fade even when sound entities are destroyed)
        gpBase->mpEngine->GetSound()->GetSoundHandler()->FadeOutAll(eSoundEntryType_World, 0.5f, true);

        //////////////////////
        // Load new map
        cLuxMap *pLastMap = mpCurrentMap;
        tString sLastMapName = mpCurrentMap->GetName();
        if(GetFreeOldMapFirst())
        {
            FreeCurrentMap();
            pLastMap = NULL;
        }

        cLuxMap *pMap = LoadMap(mMapChangeData.msMapFile, true);
        if(pMap == NULL)
        {
            Error("Could not load map '%s'!\n", mMapChangeData.msMapFile.c_str());
            mpSavedGameMutex->Unlock();
            return;
        }

        //////////////
        // HARDMODE
        if (gpBase->mbHardMode &&
                sLastMapName == "27_torture_chancel_redux" && pMap->GetName() == "28_inner_sanctum")
        {
            gpBase->mpPlayer->AddSanity(100.f, true);
        }

        //////////////////////
        // Set new and destroy old
        bool bFirstTime = mpSavedGame->MapExists(sNewMapName) == false;

        SetCurrentMap(pMap, false, bFirstTime, mMapChangeData.msStartPos);
        if(pLastMap)
        {
            DestroyMap(pLastMap, false);
        }
        gpBase->mpLoadScreenHandler->SetLoadProgress(0.95f);

        //////////////////////
        // Load new map data
        mpSavedGame->LoadMap(mpCurrentMap);
        gpBase->mpLoadScreenHandler->SetLoadProgress(0.98f);

        //////////////////////
        // Run enter script! (otherwise a save in oneter will not be correct!)
        if(bFirstTime)
        {
            mpCurrentMap->RunCallback("OnStart", cScriptArgs(), false);
        }
        mpCurrentMap->RunCallback("OnEnter", cScriptArgs(), false);

        PreSettlePhysics();
        gpBase->PreloadStepAndJointSounds(mpCurrentMap);

        mpSavedGameMutex->Unlock();

        //////////////////////////////////
        //Check if any more load time needed
        fTimeTaken = (float)(cPlatform::GetApplicationTime() - lLoadStartTime) / 1000.0f;

        ProgLog(eLuxProgressLogLevel_High, "Entering map " + mpCurrentMap->GetName());
    }
    ///////////////////////
    // Map already loaded.
    else
    {
        mpCurrentMap->PlacePlayerAtStartPos(mMapChangeData.msStartPos);
    }

    //////////////////////////////////
    // Check if text should be left on a bit longer
    if(fTimeTaken > 0)
    {
        gpBase->mpLoadScreenHandler->GameScreenLoadDone(mMapChangeData.msSound, fTimeTaken);
    }
    else
    {
        gpBase->mpLoadScreenHandler->EndLoadProgress();

        //Play finished sound
        gpBase->mpHelpFuncs->PlayGuiSoundData(mMapChangeData.msSound, eSoundEntryType_Gui);

    }
}

//-----------------------------------------------------------------------



