#include "LuxBase.h"

#include "graphics/ProgramComboManager.h"
#include "resources/WorldLoaderHplMap.h"

#include "LuxInputHandler.h"

#include "LuxMapHandler.h"
#include "LuxMapHelper.h"
#include "LuxMap.h"

#include "LuxDebugHandler.h"
#include "LuxSaveHandler.h"
#include "LuxScriptHandler.h"
#include "LuxHelpFuncs.h"
#include "LuxEffectRenderer.h"
#include "LuxMusicHandler.h"
#include "LuxMessageHandler.h"
#include "LuxEffectHandler.h"
#include "LuxJournal.h"
#include "LuxCompletionCountHandler.h"
#include "LuxGlobalDataHandler.h"
#include "LuxHintHandler.h"
#include "LuxConfigHandler.h"
#include "LuxPostEffects.h"
#include "LuxInsanityHandler.h"
#include "LuxProgressLogHandler.h"
#include "LuxLoadScreenHandler.h"

#include "LuxInventory.h"

#include "LuxCredits.h"

#include "LuxPreMenu.h"

#include "LuxMainMenu.h"

#include "LuxPlayer.h"
#include "LuxMoveState_Normal.h"

#include "LuxStaticProp.h"

#include "LuxProp_Object.h"
#include "LuxProp_SwingDoor.h"
#include "LuxProp_Lever.h"
#include "LuxProp_Wheel.h"
#include "LuxProp_Lamp.h"
#include "LuxProp_Photocell.h"
#include "LuxProp_Script.h"
#include "LuxProp_MoveObject.h"
#include "LuxProp_Item.h"
#include "LuxProp_Chest.h"
#include "LuxProp_LevelDoor.h"
#include "LuxProp_Button.h"
#include "LuxProp_OilBarrel.h"
#include "LuxProp_EmotionStone.h"
#include "LuxProp_NPC.h"
#include "LuxProp_MultiSlider.h"
#include "LuxProp_PhoneBox.h"
#include "LuxProp_VoiceFlashbackTrigger.h"
#include "LuxAnimatedProp.h"

#include "LuxCritter_Bug.h"
#include "LuxCritter_Spider.h"

#include "LuxAreaNodes.h"
#include "LuxArea_Script.h"
#include "LuxArea_Flashback.h"
#include "LuxArea_Ladder.h"
#include "LuxArea_Liquid.h"
#include "LuxArea_Sticky.h"
#include "LuxArea_Insanity.h"
#include "LuxArea_ColorGrading.h"
#include "LuxArea_Infection.h"
#include "LuxArea_Examine.h"
#include "LuxArea_Sign.h"
#include "LuxArea_Rope.h"
#include "LuxArea_SlimeDamage.h"

#include "LuxEnemy_Grunt.h"
#include "LuxEnemy_WaterLurker.h"
#include "LuxEnemy_ManPig.h"
#include "LuxEnemy_Child.h"

#include "LuxCommentaryIcon.h"

#include "impl/PlatformBuildID.h"

#ifdef _WIN32
#include "impl/Win32/PlatformWin32.h"
#endif

//////////////////////////////////////////////////////////////////////////
// GLOBAL FUNCTIONS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

// The current branch that is on svn/git. Must change!
#define kCurrentVersion_Branch "v1.4.666"

#define kCurrentVersion_Major 1
#define kCurrentVersion_Minor 4
#define kCurrentVersion_Patch 666

//-----------------------------------------------------------------------

//////////////////////////////////////
// Version watermark layout.
// Everything is relative to the screen so it scales with resolution and aspect ratio.

static const float kVersionWatermark_FontHeightRel   = 0.026f;  //Font size as fraction of screen height (~28px @ 1080p)
static const float kVersionWatermark_MinFontSize     = 12.0f;
static const float kVersionWatermark_MarginRightRel  = 0.072f;  //Distance from right edge, fraction of screen width
static const float kVersionWatermark_MarginBottomRel = 0.050f;  //Distance from bottom edge, fraction of screen height
static const float kVersionWatermark_ShadowOffsetRel = 0.07f;   //Shadow offset (right and down), fraction of font size

static void LuxBase_PreSwapCallback(void *apUserData)
{
    static_cast<cLuxBase*>(apUserData)->RunPreSwapBuffers();
}

//-----------------------------------------------------------------------

eLuxAxis StringToAxis(const tString &asAxis)
{
    tString sLowAxis = cString::ToLowerCase(asAxis);

    if(sLowAxis == "x")
    {
        return eLuxAxis_X;
    }
    if(sLowAxis == "y")
    {
        return eLuxAxis_Y;
    }
    if(sLowAxis == "z")
    {
        return eLuxAxis_Z;
    }

    Error("Axis '%s' does not exist!\n", asAxis.c_str());

    return eLuxAxis_X;
}

//-----------------------------------------------------------------------

void LuxCalcGuiSetOffset(const cVector2f &avVirtualSizeIn, const cVector2f& avScreenSize, cVector2f& avOutSize, cVector2f & avOutOffset)
{
    float fWantedRatio = avVirtualSizeIn.x / avVirtualSizeIn.y;
    float fScreenRatio = avScreenSize.x / avScreenSize.y;

    if(fScreenRatio >= (4.0f / 3.0f) - 0.001f)
    {
        float fAddX = avVirtualSizeIn.y * (fScreenRatio - fWantedRatio);

        avOutSize.x = avVirtualSizeIn.x + fAddX;
        avOutSize.y = avVirtualSizeIn.y;

        avOutOffset.x = fAddX * 0.5f;
        avOutOffset.y = 0.0f;
    }
    else
    {
        avOutOffset = 0.0f;
        avOutSize.x = avVirtualSizeIn.x;
        avOutSize.y = avVirtualSizeIn.y;
    }
}

void LuxCalcGuiSetScreenOffset(const cVector2f &avVirtualSizeIn, cVector2f& avOutSize, cVector2f & avOutOffset)
{
    LuxCalcGuiSetOffset(avVirtualSizeIn, gpBase->mpEngine->GetGraphics()->GetLowLevel()->GetScreenSizeFloat(), avOutSize, avOutOffset);
}

//-----------------------------------------------------------------------

void ProgLog(eLuxProgressLogLevel aLevel, const tString& asMessage)
{
    gpBase->mpProgressLogHandler->AddLog(aLevel, asMessage);
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// CUSTOM STORY SETTINGS CONSTRUCTORS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

cLuxCustomStorySettings::cLuxCustomStorySettings()
{
    mbHardModeSupported = false;
    mbForceHardMode = false;
    mbDisableSaveButton = false;
}

cLuxCustomStorySettings::cLuxCustomStorySettings(cLuxCustomStorySettings* apStory)
{
    msStoryRootFolder = apStory->msStoryRootFolder;

    msName = apStory->msName;
    msAuthor = apStory->msAuthor;

    msDefaultExtraLanguage = apStory->msDefaultExtraLanguage;
    msExtraLangFilePrefix = apStory->msExtraLangFilePrefix;

    msMapsFolder = apStory->msMapsFolder;
    msStartMap = apStory->msStartMap;
    msStartPos = apStory->msStartPos;

    msInitCfgFile = apStory->msInitCfgFile;

    mbHardModeSupported = apStory->mbHardModeSupported;
    mbForceHardMode = apStory->mbForceHardMode;
    mbDisableSaveButton = apStory->mbDisableSaveButton;
}

cLuxCustomStorySettings::~cLuxCustomStorySettings()
{
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// CUSTOM STORY SETTINGS PUBLIC METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

bool cLuxCustomStorySettings::CreateFromPath(const tWString& asPath)
{
    /////////////////////////////////////////////////////////////////
    // We must make sure this is a valid custom story:
    //    - first checking if its a valid path,
    //    - then checking the custom_story_settings.cfg file
    //    - then checking if the data in the cfg file at least exists
    if(cPlatform::FolderExists(asPath) == false)
    {
        return false;
    }

    tString sErrorMsg;

    tWString sFile = cString::AddSlashAtEndW(asPath) + _W("custom_story_settings.cfg");
    bool bValid = false;

    cConfigFile* pCustomStoryCfg = hplNew(cConfigFile, (sFile));
    bValid = pCustomStoryCfg->Load();

    if(bValid == false)
    {
        hplDelete(pCustomStoryCfg);

        sFile = cString::AddSlashAtEndW(asPath) + _W("csinfo.cfg");
        pCustomStoryCfg = hplNew(cConfigFile, (sFile));

        bValid = pCustomStoryCfg->Load();
    }

    if(bValid)
    {
        msStoryRootFolder = cString::AddSlashAtEndW(asPath);

        msMapsFolder = cString::To8Char(msStoryRootFolder) + pCustomStoryCfg->GetString("Main", "MapsFolder", "maps");
        msMapsFolder = cString::AddSlashAtEnd(msMapsFolder);

        msStartMap = pCustomStoryCfg->GetString("Main", "StartMap", "");
        msStartPos = pCustomStoryCfg->GetString("Main", "StartPos", "");

        // Stories made for Amnesia: Remodded 1.2 can name another start map
        // for Remodded (StartMap may then lead to a "this needs Remodded"
        // map). atrim supports Remodded stories, so use it. Remodded refused
        // stories without RemoddedVersion or made for a newer version; the
        // version is only logged here.
        tString sRemoddedStartMap = pCustomStoryCfg->GetString("Main", "RemoddedStartMap", "");
        if(sRemoddedStartMap != "")
        {
            msStartMap = sRemoddedStartMap;
            Log("Custom story made for Amnesia: Remodded %s, starting at RemoddedStartMap '%s'\n",
                pCustomStoryCfg->GetString("Main", "RemoddedVersion", "?").c_str(), msStartMap.c_str());
        }

        ///////////////////////////
        // Full conversion (1.5 style): has its own main init file, start map comes from there.
        msInitCfgFile = pCustomStoryCfg->GetString("Main", "InitCfgFile", "");
        if(msInitCfgFile != "")
        {
            if(msInitCfgFile[0] == '/' || msInitCfgFile[0] == '\\')
            {
                msInitCfgFile = cString::Sub(msInitCfgFile, 1);
            }

            if(cPlatform::FileExists(msStoryRootFolder + cString::To16Char(msInitCfgFile)) == false)
            {
                Log("InitCfgFile '%s' not found in '%ls', treating it as a normal custom story\n",
                    msInitCfgFile.c_str(), msStoryRootFolder.c_str());
                msInitCfgFile = "";
            }
        }

        if(msInitCfgFile == "")
        {
            tWString sStartMapPath = cString::To16Char(msMapsFolder) + cString::To16Char(msStartMap);

            if(msStartMap == "" ||
                    cPlatform::FileExists(sStartMapPath) == false)
            {
                sErrorMsg = "could not find start map";
                bValid = false;
            }
        }

        msName = cString::To16Char(pCustomStoryCfg->GetString("Main", "Name", ""));
        if(msName == _W(""))
        {
            msName = kTranslate("CustomStory", "NoName");
        }
        msAuthor = cString::To16Char(pCustomStoryCfg->GetString("Main", "Author", ""));
        if(msAuthor == _W(""))
        {
            msAuthor = kTranslate("CustomStory", "NoAuthor");
        }
        this->msImgFile = pCustomStoryCfg->GetString("Main", "ImgFile", "");

        msExtraLangFilePrefix = pCustomStoryCfg->GetString("Main", "ExtraLangFilePrefix", "extra_");
        msDefaultExtraLanguage = pCustomStoryCfg->GetString("Main", "DefaultExtraLangFile", gpBase->msDefaultGameLanguage);

        ///////////////////////////
        // Hard mode: most stories are not made for it, so the player is warned
        // unless the story says it supports it. A story that forces it always
        // starts in hard mode.
        mbHardModeSupported = pCustomStoryCfg->GetBool("Main", "HardModeSupported", false);
        mbForceHardMode = pCustomStoryCfg->GetBool("Main", "ForceHardMode", false);

        // A full conversion can also force it in its own main_init.cfg, which
        // decides it once it runs. Read it here too, so the custom story window
        // already hides the check box and does not warn.
        if(mbForceHardMode == false && IsFullConversion())
        {
            cConfigFile* pInitCfg = hplNew(cConfigFile, (msStoryRootFolder + cString::To16Char(msInitCfgFile)));
            if(pInitCfg->Load())
            {
                mbForceHardMode = pInitCfg->GetBool("Variables", "ForceHardMode", false);
            }
            hplDelete(pInitCfg);
        }

        if(mbForceHardMode)
        {
            mbHardModeSupported = true;
        }

        // The story has its own way of saving (a save book, autosaves...)
        mbDisableSaveButton = pCustomStoryCfg->GetBool("Main", "DisableSaveButton", false);
    }
    else
    {
        sErrorMsg = "could not find custom_story_settings.cfg file or it was invalid";
    }

    if(bValid == false)
    {
        Log("Error creating custom story from path \"%ls\" : %s.\n", asPath.c_str(), sErrorMsg.c_str());
    }

    hplDelete(pCustomStoryCfg);

    return bValid;
}

//-----------------------------------------------------------------------

void cLuxCustomStorySettings::SetActive()
{
    cLuxCustomStorySettings* pStory = hplNew(cLuxCustomStorySettings, (this));

    gpBase->SetCustomStory(pStory);
}

//-----------------------------------------------------------------------

bool cLuxCustomStorySettings::StartGame(bool abHardMode)
{
    if(IsFullConversion())
    {
        gpBase->LaunchFullConversion(msStoryRootFolder, abHardMode);
        return true;
    }

    gpBase->mbHardMode = abHardMode;

    gpBase->mpMainMenu->SetWindowActive(eLuxMainMenuWindow_LastEnum);

    gpBase->mpInputHandler->ChangeState(eLuxInputState_Game);

    gpBase->mpEngine->GetUpdater()->SetContainer("Default");
    gpBase->mpEngine->GetUpdater()->BroadcastMessageToAll(eUpdateableMessage_Reset);

    gpBase->mpProgressLogHandler->CreateAndResetLogFile();

    return gpBase->StartGame(msStartMap, msMapsFolder, msStartPos);
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// CONSTRUCTORS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

cLuxBase::cLuxBase()
{
    ///////////////////////////////
    // Init pointers
    mpEngine = NULL;

    mbFilePreloadChanged = false;
    mbSoundPreloadLoaded = false;
    mbSoundPreloadChanged = false;

    mpMainConfig = NULL;
    mpUserConfig = NULL;
    mpUserKeyConfig = NULL;

    mpCustomStory = NULL;

    mbFullConversionMode = false;
    mbRelaunchAtExit = false;
    mbNoSound = false;

    mpMenuCfg = NULL;
    mpGameCfg = NULL;

    mpCurrentMapLoading = NULL;

    mbShowVersionInfo = false;
    mpVersionWatermarkSet = NULL;
    mpScreenGamma = NULL;

    ///////////////////////////////
    // Init string
    msGameName = "";

    msCurrentLanguage = "";

    ///////////////////////////////
    // Init variables
    mbPTestActivated = false;
    mbMFP = false;
    mbPTestAvailable = false;
    mbPTestReturnToBase = false;

    ///////////////////////////////
    // HARDMODE
    mbHardMode = false;
    mbAllowHardMode = false;
    mbForceHardMode = false;

    mbInitCfgDisableSaveButton = false;
    mbFullConversionDisableSaveButton = false;
}

//-----------------------------------------------------------------------

cLuxBase::~cLuxBase()
{
    ExitEngine();

    if(mpCustomStory)
    {
        hplDelete(mpCustomStory);
    }
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PUBLIC METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

bool cLuxBase::Init(const tString &asCommandline)
{
    /////////////////////////////
    // Parse the command line
    if(ParseCommandLine(asCommandline) == false)
    {
        return false;
    }

    /////////////////////////////
    // Init basic app and engine stuff
    if(InitApp() == false)
    {
        return false;
    }

    /////////////////////////////
    // Load the config files
    if(InitMainConfig() == false)
    {
        return false;
    }

    //Platform and build type too, so logs from different builds can be told apart
#ifdef _DEBUG
    const char *pBuildType = "Debug";
#elif NDEBUG
    const char *pBuildType = "Release";
#else
    const char *pBuildType = "Unknown";
#endif
    Log("Version %d.%d.%d build %s (%s) %s %s\n\n",
        kCurrentVersion_Major, kCurrentVersion_Minor, kCurrentVersion_Patch, GetBuildID(),
        kCurrentVersion_Branch, cPlatform::GetPlatformName().c_str(), pBuildType);
    cPlatform::LogMemoryUse("reading the settings");

    /////////////////////////////
    // Init the engine
    if(InitEngine() == false)
    {
        return false;
    }
    cPlatform::LogMemoryUse("shader warming, file index and language");

    /////////////////////////////
    // Check so all needed features are supported
    if(CheckFeatureSupport() == false)
    {
        return false;
    }

    /////////////////////////////
    // Init the game data and structures
    if(InitGame() == false)
    {
        return false;
    }
    cPlatform::LogMemoryUse("game modules and fonts");


    //////////////////////////
    // Start premenu
    if(mbShowPreMenu && mbShowMenu)
    {
        mpEngine->GetUpdater()->SetContainer("PreMenu");
    }
    //////////////////////////
    // Start menu
    else if( mbShowMenu)
    {
        ///////////////////////////////////////
        // Draw loading screen
        mpLoadScreenHandler->DrawMenuScreen(true);

        mpEngine->GetUpdater()->SetContainer("MainMenu");
    }
    //////////////////////////
    // Start game directly and create default profile
    else
    {
        //Create (if not existing) and set profile.
        CreateProfile(msDefaultProfileName);
        SetProfile(msDefaultProfileName);

        //Load user config
        if(InitUserConfig() == false)
        {
            return false;
        }

        //Unlock input if not in window
        if(mpDebugHandler->GetDebugWindowActive() == false)
        {
            mpEngine->GetInput()->GetLowLevel()->LockInput(true);
            mpEngine->GetInput()->GetLowLevel()->RelativeMouse(true);
        }

        //Load map and start game.
        //By using "" user config values are used.
        StartGame("", "", "");
    }


    //////////////////////////
    //The init is over
    InitOver();

    return true;
}

//-----------------------------------------------------------------------

void cLuxBase::Exit()
{
    if(mbSaveConfigAtExit)
    {
        SaveConfig();
    }
    ExitGame();
    ExitConfig();
}

//-----------------------------------------------------------------------

void cLuxBase::Run()
{
    mpEngine->Run();
}

void cLuxBase::Reset()
{
    mpEngine->GetUpdater()->BroadcastMessageToAll(eUpdateableMessage_Reset);
}

//-----------------------------------------------------------------------

void cLuxBase::RunModuleMessage(eLuxUpdateableMessage aMessage, void * apData)
{
    for(size_t i = 0; i < mvModules.size(); ++i)
    {
        iLuxUpdateable *pModule = mvModules[i];

        pModule->LuxRunMessage(aMessage, apData);
    }
}

bool cLuxBase::StartGame(const tString& asFile, const tString& asFolder, const tString& asStartPos)
{
    ///////////////////////////////////////
    // Draw loading screen
    mpLoadScreenHandler->DrawMenuScreen(true);

    ///////////////////
    //Reset everything
    mpEngine->GetUpdater()->BroadcastMessageToAll(eUpdateableMessage_Reset);
    mpProgressLogHandler->CreateAndResetLogFile();

    ///////////////////
    //Get map file
    tString sMapFile = asFile;
    if(sMapFile == "")
    {
        if(mpCustomStory)
        {
            sMapFile = mpCustomStory->msStartMap;
        }
        else
        {
            sMapFile = mpUserConfig->GetString("Map", "File", "");
        }

        if(sMapFile == "")
        {
            sMapFile = msStartMapFile;
        }
    }

    ///////////////////
    //Get map folder
    tString sMapFolder = asFolder;
    if(sMapFolder == "")
    {
        if(mpCustomStory)
        {
            sMapFolder = mpCustomStory->msMapsFolder;
        }
        else
        {
            sMapFolder = mpUserConfig->GetString("Map", "Folder", "");
        }

        if(sMapFolder == "")
        {
            sMapFolder = msStartMapFolder;
        }
    }
    mpMapHandler->SetMapFolder(sMapFolder);

    ///////////////////
    //Get start pos
    tString sStartPos = asStartPos;
    if(sStartPos == "")
    {
        if(mpCustomStory)
        {
            sStartPos = mpCustomStory->msStartPos;
        }
        else
        {
            sStartPos = mpUserConfig->GetString("Map", "StartPos", "");
        }

        if(sStartPos == "")
        {
            sStartPos = msStartMapPos;
        }

    }

    //////////////////
    //Global script
    mpGlobalDataHandler->LoadAndInitGlobalScript();

    //////////////////
    //Load map
    cLuxMap *pMap = mpMapHandler->LoadMap(sMapFile, true);
    mpMapHandler->SetCurrentMap(pMap, true, true, sStartPos);
    PreloadStepAndJointSounds(pMap);

    ///////////////////
    //Send message that game has been started.
    RunModuleMessage(eLuxUpdateableMessage_OnGameStart, NULL);

    return true;
}

//-----------------------------------------------------------------------

bool cLuxBase::StartCustomStory(bool abHardMode)
{
    if(mpCustomStory)
    {
        return mpCustomStory->StartGame(abHardMode);
    }

    return false;
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PRIVATE METHODS
//////////////////////////////////////////////////////////////////////////

//#define LOG_CRC 0

//-----------------------------------------------------------------------

//Justine (ptest) init file, and the start map of the base game it ships with
static const wchar_t *gsPTestInitConfigFile = _W("config/ptest_main_init.cfg");
static const char *gsBaseGameStartMap = "maps/main/00_rainy_hall.map";
//Command line for Justine started from the Select Game window: back to the base game when left
static const char *gsPTestReturnToBaseCommandLine = "ptest -returntobase";

bool cLuxBase::ParseCommandLine(const tString &asCommandline)
{
    msDefaultInitConfigFile = _W("config/main_init.cfg");

    //////////////////////////////////
    // Full conversion started from the custom story menu: -fc "<story root folder>"
    if(asCommandline.size() >= 3 && cString::ToLowerCase(asCommandline.substr(0, 3)) == "-fc")
    {
        return ParseFullConversionCommandLine(asCommandline.substr(3));
    }

    if(asCommandline == "ptest" || cString::ToLowerCase(asCommandline) == gsPTestReturnToBaseCommandLine)
    {
        mbPTestActivated = true;
        mbPTestReturnToBase = asCommandline != "ptest";
        msInitConfigFile = gsPTestInitConfigFile;

        return true;
    }

    //////////////////////////////////
    // HARDMODE
    if(asCommandline == "hardmode")
    {
        msInitConfigFile = msDefaultInitConfigFile;
        mbHardMode = true;
        return true;
    }

    //////////////////////////////////
    //Main Init config file
    // TODO: Parse the command line better?
    msInitConfigFile = cString::To16Char(asCommandline);
    if(msInitConfigFile == _W(""))
    {
        msInitConfigFile = msDefaultInitConfigFile;
    }

    return true;
}

//-----------------------------------------------------------------------

#include "LuxBasePersonal.h"

//-----------------------------------------------------------------------

bool cLuxBase::InitApp()
{
    // We load this HERE so the "userdir" magic can work
    tWString sPersonalDir = cString::AddSlashAtEndW(cPlatform::GetWorkingDir());

    /////////////////////////
    //Paths that game content names (script includes, the resource folders in resources.cfg and
    //language files) must stay inside the game folder, which relative paths are loaded from.
    cPlatform::SetContentRootDir(cPlatform::GetWorkingDir());

    /////////////////////////
    // Load the Init file
    cConfigFile *pInitCfg = hplNew(cConfigFile, (msInitConfigFile ));

    if(pInitCfg->Load() == false)
    {
        msErrorMessage = _W("Could not load main init file: ") + msInitConfigFile;
        return false;
    }


    //Set the name of the folder (in Lux) that all save stuff will be put.
    msMainSaveFolder = pInitCfg->GetStringW("Directories", "MainSaveFolder", _W(""));


    //Get the config file paths
    msDefaultUserConfigPath = pInitCfg->GetStringW("ConfigFiles", "DefaultUserSettings", _W(""));
    msDefaultUserKeyConfigPath = pInitCfg->GetStringW("ConfigFiles", "DefaultUserKeys", _W(""));
    msDefaultMainConfigPath = pInitCfg->GetStringW("ConfigFiles", "DefaultMainSettings", _W(""));

    msGameConfigPath = pInitCfg->GetStringW("ConfigFiles", "Game", _W(""));
    msMenuConfigPath = pInitCfg->GetStringW("ConfigFiles", "Menu", _W(""));
    msPreMenuConfigPath = pInitCfg->GetStringW("ConfigFiles", "PreMenu", _W(""));

    msResourceConfigPath = pInitCfg->GetString("ConfigFiles", "Resources", "");
    msMaterialConfigPath = pInitCfg->GetString("ConfigFiles", "Materials", "");

    msDefaultBaseLanguage = pInitCfg->GetString("ConfigFiles", "DefaultBaseLanguage", "");
    msDefaultGameLanguage = pInitCfg->GetString("ConfigFiles", "DefaultGameLanguage", "");
    msDefaultPatchLanguage = pInitCfg->GetString("ConfigFiles", "DefaultPatchLanguage", "");

    msDefaultBaseLanguage = cString::GetFileName(msDefaultBaseLanguage);
    msDefaultGameLanguage = cString::GetFileName(msDefaultGameLanguage);
    msDefaultPatchLanguage = cString::GetFileName(msDefaultPatchLanguage);

    //Directories
    msBaseLanguageFolder = pInitCfg->GetString("Directories", "BaseLanguageFolder", "");
    msGameLanguageFolder = pInitCfg->GetString("Directories", "GameLanguageFolder", "");
    msPatchLanguageFolder = pInitCfg->GetString("Directories", "PatchLanguageFolder", "");

    msCustomStoryPath = pInitCfg->GetString("Directories", "CustomStoryPath", "");

    //Various variables
    msGameName = pInitCfg->GetString("Variables", "GameName", "");
    mbAllowHardMode = pInitCfg->GetBool("Variables", "AllowHardMode", false);
    mbForceHardMode = pInitCfg->GetBool("Variables", "ForceHardMode", false);
    mbInitCfgDisableSaveButton = pInitCfg->GetBool("Variables", "DisableSaveButton", false);

    //Start map
    msStartMapFile = pInitCfg->GetString("StartMap", "File", "");
    msStartMapFolder = pInitCfg->GetString("StartMap", "Folder", "");
    msStartMapPos = pInitCfg->GetString("StartMap", "Pos", "");

    //Full conversions made for Amnesia: Remodded 1.2 can have a start map
    //for Remodded. As in Remodded, it is only used when all three are set.
    tString sRemoddedFile = pInitCfg->GetString("RemoddedStartMap", "File", "");
    tString sRemoddedFolder = pInitCfg->GetString("RemoddedStartMap", "Folder", "");
    tString sRemoddedPos = pInitCfg->GetString("RemoddedStartMap", "Pos", "");
    if(sRemoddedFile != "" && sRemoddedFolder != "" && sRemoddedPos != "")
    {
        msStartMapFile = sRemoddedFile;
        msStartMapFolder = sRemoddedFolder;
        msStartMapPos = sRemoddedPos;
        Log("Made for Amnesia: Remodded %s, starting at [RemoddedStartMap] '%s'\n",
            pInitCfg->GetString("Remodded", "Version", "?").c_str(), msStartMapFile.c_str());
    }

    //Delete the config file
    hplDelete(pInitCfg);

    //////////////////////////////
    // Full conversion: paths in its main_init.cfg can be relative to the full conversion
    // root (1.5 style) or to the game folder (old batch file style). Use the full conversion
    // one if it exists.
    if(mbFullConversionMode)
    {
        msDefaultUserConfigPath = ResolveFullConversionPathW(msDefaultUserConfigPath);
        msDefaultUserKeyConfigPath = ResolveFullConversionPathW(msDefaultUserKeyConfigPath);
        msDefaultMainConfigPath = ResolveFullConversionPathW(msDefaultMainConfigPath);

        msGameConfigPath = ResolveFullConversionPathW(msGameConfigPath);
        msMenuConfigPath = ResolveFullConversionPathW(msMenuConfigPath);
        msPreMenuConfigPath = ResolveFullConversionPathW(msPreMenuConfigPath);

        msResourceConfigPath = ResolveFullConversionPath(msResourceConfigPath);
        msMaterialConfigPath = ResolveFullConversionPath(msMaterialConfigPath);

        msBaseLanguageFolder = ResolveFullConversionPath(msBaseLanguageFolder);
        msGameLanguageFolder = ResolveFullConversionPath(msGameLanguageFolder);
        msPatchLanguageFolder = ResolveFullConversionPath(msPatchLanguageFolder);

        msStartMapFolder = ResolveFullConversionPath(msStartMapFolder);

        //Keep the normal custom story list available inside the full conversion if it does
        //not have its own (the running full conversion is hidden from the list).
        msCustomStoryPath = ResolveFullConversionPath(msCustomStoryPath);
        if(msCustomStoryPath == "")
        {
            msCustomStoryPath = "custom_stories";
        }

        //A full conversion without its own save folder (or with the same one as the base game)
        //must not mix its saves, profiles and settings with the base game.
        tWString sBaseSaveFolder = _W("");
        {
            cConfigFile *pBaseInitCfg = hplNew(cConfigFile, (msDefaultInitConfigFile));
            if(pBaseInitCfg->Load())
            {
                sBaseSaveFolder = pBaseInitCfg->GetStringW("Directories", "MainSaveFolder", _W(""));
                msBaseResourceConfigPath = pBaseInitCfg->GetString("ConfigFiles", "Resources", "");
            }
            hplDelete(pBaseInitCfg);
        }
        if(msMainSaveFolder == _W("") || cString::ToLowerCaseW(msMainSaveFolder) == cString::ToLowerCaseW(sBaseSaveFolder))
        {
            tWStringVec vParts;
            tWString sSep = _W("/\\");
            cString::GetStringVecW(msFullConversionRoot, vParts, &sSep);
            msMainSaveFolder = vParts.empty() ? tWString(_W("FullConversion")) : vParts.back();
        }
    }

    //////////////////////////////
    //Set up the directories to be created
    tWStringVec vDirs;
    hpl::SetupBaseDirs(vDirs, PERSONAL_RELATIVEGAME_PARENT, msMainSaveFolder);

    //Create directories
    hpl::CreateBaseDirs(vDirs, sPersonalDir);

    //Set the base directory from which all saving will take place.
    msBaseSavePath = sPersonalDir + PERSONAL_RELATIVEROOT PERSONAL_RELATIVEGAME_PARENT + msMainSaveFolder + _W("/");

    //Set Crash flag file path
    msCrashFlagPath = msBaseSavePath + _W("crash_flag");
    msFirstStartFlagPath = msBaseSavePath + _W("first_start_flag");

    /////////////////////////
    //Set up log file locations
    SetLogFile(msBaseSavePath + _W("hpl.log"));
    SetUpdateLogFile(msBaseSavePath + _W("hpl_update.log"));

    /////////////////////////
    //Key that map caches are signed with, so only caches written by this install are loaded.
    //Not in the save folder: a full conversion picks that one and could ship a key there.
    cWorldLoaderHplMap::SetCacheKeyFile(sPersonalDir + PERSONAL_RELATIVEROOT PERSONAL_RELATIVEGAME_PARENT + _W("map_cache.key"));
    msXmlPackPath = sPersonalDir + PERSONAL_RELATIVEROOT PERSONAL_RELATIVEGAME_PARENT + _W("xml_packs/");

    //////////////////////////////
    // Can the Start Game window offer Justine?
    mbPTestAvailable = CheckPTestAvailable();

    return true;
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// FULL CONVERSION SWITCHING
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

bool cLuxBase::ParseFullConversionCommandLine(const tString& asArgs)
{
    //////////////////////////
    // Optional "-hardmode" after the (quoted) folder
    tString sArgs = asArgs;
    bool bHardMode = false;
    {
        tString sFlag = "-hardmode";
        size_t lFlagPos = cString::ToLowerCase(sArgs).rfind(sFlag);
        size_t lQuotePos = sArgs.rfind('"');
        if(lFlagPos != tString::npos && (lQuotePos == tString::npos || lFlagPos > lQuotePos) &&
                (lFlagPos == 0 || sArgs[lFlagPos - 1] == ' '))
        {
            bHardMode = true;
            sArgs = sArgs.substr(0, lFlagPos) + sArgs.substr(lFlagPos + sFlag.size());
        }
    }

    //////////////////////////
    // Get the root folder (trim spaces and quotes)
    tString sRoot = sArgs;
    while(sRoot.empty() == false && (sRoot[0] == ' ' || sRoot[0] == '"'))
    {
        sRoot = cString::Sub(sRoot, 1);
    }
    while(sRoot.empty() == false && (sRoot[sRoot.size() - 1] == ' ' || sRoot[sRoot.size() - 1] == '"'))
    {
        sRoot = sRoot.substr(0, sRoot.size() - 1);
    }

    msInitConfigFile = msDefaultInitConfigFile;
    if(sRoot.empty())
    {
        msErrorMessage = _W("No full conversion folder given after -fc!");
        return false;
    }

    tWString sRootW = cString::AddSlashAtEndW(cString::To16Char(sRoot));

    //////////////////////////
    // Read the init file from the custom story settings.
    // (Not with cLuxCustomStorySettings::CreateFromPath, the engine does not exist yet and it
    // uses translations.)
    tString sInitCfgFile = "";
    const wchar_t *vCfgNames[2] = { _W("custom_story_settings.cfg"), _W("csinfo.cfg") };
    for(int i = 0; i < 2 && sInitCfgFile == ""; ++i)
    {
        cConfigFile *pStoryCfg = hplNew(cConfigFile, (sRootW + vCfgNames[i]));
        if(pStoryCfg->Load())
        {
            sInitCfgFile = pStoryCfg->GetString("Main", "InitCfgFile", "");
            mbFullConversionDisableSaveButton = pStoryCfg->GetBool("Main", "DisableSaveButton", false);
        }
        hplDelete(pStoryCfg);
    }

    if(sInitCfgFile != "" && (sInitCfgFile[0] == '/' || sInitCfgFile[0] == '\\'))
    {
        sInitCfgFile = cString::Sub(sInitCfgFile, 1);
    }

    if(sInitCfgFile == "" || cPlatform::FileExists(sRootW + cString::To16Char(sInitCfgFile)) == false)
    {
        msErrorMessage = _W("Not a valid full conversion (InitCfgFile missing or not found): ") + sRootW;
        return false;
    }

    mbFullConversionMode = true;
    msFullConversionRoot = sRootW;
    if(bHardMode)
    {
        mbHardMode = true;
        Log("Full conversion started in hard mode\n");
    }
    msInitConfigFile = msFullConversionRoot + cString::To16Char(sInitCfgFile);

    return true;
}

//-----------------------------------------------------------------------

tString cLuxBase::ResolveFullConversionPath(const tString& asPath)
{
    if(mbFullConversionMode == false || asPath.empty())
    {
        return asPath;
    }

    tString sRelative = asPath;
    if(sRelative[0] == '/' || sRelative[0] == '\\')
    {
        sRelative = cString::Sub(sRelative, 1);
    }

    tWString sCandidate = msFullConversionRoot + cString::To16Char(sRelative);
    if(cPlatform::FileExists(sCandidate) || cPlatform::FolderExists(sCandidate))
    {
        return cString::To8Char(sCandidate);
    }

    return asPath;
}

tWString cLuxBase::ResolveFullConversionPathW(const tWString& asPath)
{
    if(mbFullConversionMode == false || asPath.empty())
    {
        return asPath;
    }

    tWString sRelative = asPath;
    if(sRelative[0] == _W('/') || sRelative[0] == _W('\\'))
    {
        sRelative = cString::SubW(sRelative, 1);
    }

    tWString sCandidate = msFullConversionRoot + sRelative;
    if(cPlatform::FileExists(sCandidate) || cPlatform::FolderExists(sCandidate))
    {
        return sCandidate;
    }

    return asPath;
}

//-----------------------------------------------------------------------

void cLuxBase::CopyBaseMainSettingsToFullConversion()
{
    //////////////////////////
    // Find the base game's main_settings.cfg (save folder from the default main init file)
    cConfigFile *pBaseInitCfg = hplNew(cConfigFile, (msDefaultInitConfigFile));
    if(pBaseInitCfg->Load() == false)
    {
        hplDelete(pBaseInitCfg);
        return;
    }
    tWString sBaseSaveFolder = pBaseInitCfg->GetStringW("Directories", "MainSaveFolder", _W(""));
    hplDelete(pBaseInitCfg);

    tWString sPersonalDir = cString::AddSlashAtEndW(cPlatform::GetWorkingDir());
    tWString sBaseSettings = sPersonalDir + PERSONAL_RELATIVEROOT PERSONAL_RELATIVEGAME_PARENT + sBaseSaveFolder + _W("/main_settings.cfg");

    if(sBaseSaveFolder == msMainSaveFolder || cPlatform::FileExists(sBaseSettings) == false)
    {
        return;
    }

    cConfigFile *pBaseSettings = hplNew(cConfigFile, (sBaseSettings));
    if(pBaseSettings->Load() == false)
    {
        hplDelete(pBaseSettings);
        return;
    }

    //////////////////////////
    // Everything but "Main" (that one holds the full conversion's own flow: pre menu, menu,
    // profile name, ...). From "Main" only the language, if the full conversion has it.
    mpMainConfig->CopyLevelsFrom(pBaseSettings, "Main");

    tString sLanguage = pBaseSettings->GetString("Main", "StartLanguage", "");
    if(sLanguage != "" && cPlatform::FileExists(cString::To16Char(msGameLanguageFolder + cString::SetFileExt(sLanguage, "lang"))))
    {
        mpMainConfig->SetString("Main", "StartLanguage", sLanguage);
    }

    hplDelete(pBaseSettings);

    Log("Full conversion first start: copied main settings from '%ls'\n", sBaseSettings.c_str());
}

//-----------------------------------------------------------------------

void cLuxBase::LoadResourceDirs()
{
    cResources *pResources = mpEngine->GetResources();

    pResources->LoadResourceDirsFile(msResourceConfigPath, GetResourceAltPath());

    if(mbFullConversionMode && msBaseResourceConfigPath != "" && msBaseResourceConfigPath != msResourceConfigPath)
    {
        pResources->LoadResourceDirsFile(msBaseResourceConfigPath);
    }

    //Custom stories may replace base game files (see SetCustomStory), but never the shaders,
    //core models and core textures: atrim's shaders differ from vanilla, and old copies shipped
    //with a story would break rendering.
    pResources->GetFileSearcher()->AddProtectedDirectory(_W("core"));
}

//-----------------------------------------------------------------------

bool cLuxBase::SaveButtonDisabled()
{
    if(mbInitCfgDisableSaveButton || mbFullConversionDisableSaveButton)
    {
        return true;
    }

    return mpCustomStory && mpCustomStory->mbDisableSaveButton;
}

//-----------------------------------------------------------------------

void cLuxBase::LaunchFullConversion(const tWString& asStoryRootFolder, bool abHardMode)
{
    mbRelaunchAtExit = true;
    msRelaunchCommandLine = "-fc \"" + cString::To8Char(asStoryRootFolder) + "\"";
    if(abHardMode)
    {
        msRelaunchCommandLine += " -hardmode";
    }

    Log("Restarting as full conversion: %s\n", msRelaunchCommandLine.c_str());

    mpEngine->Exit();
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// JUSTINE (PTEST) SWITCHING
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

/** Lower case, forward slashes, no leading "./" or "/", so paths from config files compare. */
static tString NormalizeGamePath(const tString& asPath)
{
    tString sPath = cString::ToLowerCase(cString::ReplaceCharTo(asPath, "\\", "/"));
    while(sPath.size() >= 2 && sPath[0] == '.' && sPath[1] == '/')
    {
        sPath = sPath.substr(2);
    }
    while(sPath.empty() == false && sPath[0] == '/')
    {
        sPath = sPath.substr(1);
    }
    return sPath;
}

//-----------------------------------------------------------------------

/** For CheckPTestAvailable: true (and logs why) if a file named in ptest_main_init.cfg is not there. */
static bool PTestFileMissing(const tString& asFile, const char *asWhat)
{
    if(asFile == "" || asFile == "/" || cString::GetFileName(asFile) == "" ||
            cPlatform::FileExists(cString::To16Char(asFile)) == false)
    {
        Log("Justine not offered: %s '%s' not found\n", asWhat, asFile.c_str());
        return true;
    }
    return false;
}

/** For CheckPTestAvailable: like PTestFileMissing, but the config file must also load. */
static bool PTestConfigMissing(const tString& asFile, const char *asWhat)
{
    if(PTestFileMissing(asFile, asWhat))
    {
        return true;
    }

    cConfigFile *pCfg = hplNew(cConfigFile, (cString::To16Char(asFile)));
    bool bLoaded = pCfg->Load();
    hplDelete(pCfg);
    if(bLoaded == false)
    {
        Log("Justine not offered: %s '%s' could not be loaded\n", asWhat, asFile.c_str());
        return true;
    }
    return false;
}

//-----------------------------------------------------------------------

bool cLuxBase::CheckPTestAvailable()
{
    //////////////////////////
    // Already Justine, or a full conversion (the -fc launcher or any other init file given on
    // the command line, e.g. an old batch file mod): those are their own games.
    if(mbPTestActivated || mbFullConversionMode)
    {
        return false;
    }
    if(NormalizeGamePath(cString::To8Char(msInitConfigFile)) != NormalizeGamePath(cString::To8Char(msDefaultInitConfigFile)))
    {
        return false;
    }

    //////////////////////////
    // A mod installed over the game folder may have replaced config/main_init.cfg itself.
    // Only the real campaign gets the choice: the full start map path (folder + file, not just
    // the file name) must be the base game's.
    tString sStartMap = NormalizeGamePath(cString::AddSlashAtEnd(msStartMapFolder) + msStartMapFile);
    if(sStartMap != gsBaseGameStartMap)
    {
        Log("Justine not offered: start map '%s' is not the base game's\n", sStartMap.c_str());
        return false;
    }

    //////////////////////////
    // Justine must be installed (1.2 "Justine" update or later) ...
    if(cPlatform::FileExists(gsPTestInitConfigFile) == false)
    {
        Log("Justine not offered: '%ls' not found\n", gsPTestInitConfigFile);
        return false;
    }

    cConfigFile *pPTestCfg = hplNew(cConfigFile, (gsPTestInitConfigFile));
    if(pPTestCfg->Load() == false)
    {
        hplDelete(pPTestCfg);
        Log("Justine not offered: could not load '%ls'\n", gsPTestInitConfigFile);
        return false;
    }
    tWString sPTestSaveFolder = pPTestCfg->GetStringW("Directories", "MainSaveFolder", _W(""));
    tString sPTestStartMap = cString::AddSlashAtEnd(pPTestCfg->GetString("StartMap", "Folder", "")) +
                             pPTestCfg->GetString("StartMap", "File", "");
    tString sPTestGameCfg = pPTestCfg->GetString("ConfigFiles", "Game", "");
    tString sPTestMenuCfg = pPTestCfg->GetString("ConfigFiles", "Menu", "");
    tString sPTestPreMenuCfg = pPTestCfg->GetString("ConfigFiles", "PreMenu", "");
    tString sPTestMaterials = pPTestCfg->GetString("ConfigFiles", "Materials", "");
    tString sPTestLanguage = cString::AddSlashAtEnd(pPTestCfg->GetString("Directories", "GameLanguageFolder", "")) +
                             cString::GetFileName(pPTestCfg->GetString("ConfigFiles", "DefaultGameLanguage", ""));
    hplDelete(pPTestCfg);

    // ... next to this game: both ship with the same save folder ("Main") ...
    if(cString::ToLowerCaseW(sPTestSaveFolder) != cString::ToLowerCaseW(msMainSaveFolder))
    {
        Log("Justine not offered: save folder '%ls' does not match '%ls'\n", sPTestSaveFolder.c_str(), msMainSaveFolder.c_str());
        return false;
    }

    // ... and everything its init file names must actually be there: the start map, its own
    // game / menu / pre menu settings and materials, and its texts (lang_ptest). Game and Menu
    // settings must also load, the game can not run without them. (The menu background scene
    // and logo are found through the resource folders, which are not loaded yet here.)
    if(PTestFileMissing(sPTestStartMap, "start map") ||
            PTestConfigMissing(sPTestGameCfg, "game settings") ||
            PTestConfigMissing(sPTestMenuCfg, "menu settings") ||
            PTestFileMissing(sPTestPreMenuCfg, "pre menu settings") ||
            PTestFileMissing(sPTestMaterials, "materials") ||
            PTestFileMissing(sPTestLanguage, "language file"))
    {
        return false;
    }

    return true;
}

//-----------------------------------------------------------------------

void cLuxBase::LaunchPTest()
{
    mbHardMode = false; //Justine has permadeath and no saves already
    mbRelaunchAtExit = true;
    msRelaunchCommandLine = gsPTestReturnToBaseCommandLine;

    Log("Restarting as Amnesia: Justine\n");

    mpEngine->Exit();
}

//-----------------------------------------------------------------------

void cLuxBase::ExitFromMenu()
{
    if(ReturnsToBaseGameOnExit())
    {
        //Back to the base game (no command line = default main init file)
        mbRelaunchAtExit = true;
        msRelaunchCommandLine = "";

        Log("Leaving %s, restarting base game\n", mbFullConversionMode ? "full conversion" : "Justine");
    }

    mpEngine->Exit();
}

//-----------------------------------------------------------------------

bool cLuxBase::CheckFeatureSupport()
{
    iLowLevelGraphics *pLowLevelGfx = mpEngine->GetGraphics()->GetLowLevel();

    ///////////////////////////////
    // Features
    {
        if(pLowLevelGfx->GetCaps(eGraphicCaps_ShaderModel_2) == 0)
        {
            msErrorMessage = _W("Shader model 2 not supported! Make sure your graphic card drivers are up to date!\n");
            return false;
        }

        if(pLowLevelGfx->GetCaps(eGraphicCaps_MaxDrawBuffers) < 4)
        {
            msErrorMessage = _W("Not enough drawbuffers supported! Make sure your graphic card drivers are up to date!\n");
            return false;
        }
    }

    return true;
}

//-----------------------------------------------------------------------

cConfigFile *cLuxBase::LoadConfigFile(const tWString& asDefaultPath, const tWString& asWantedPath, bool abForceLoadDefault, bool *abDidLoadDefault)
{
    cConfigFile *pConfig;
    bool bLoadedWantedPath = false;

    //////////////////////
    //Check if wanted exist and created config using existing file
    if(abForceLoadDefault == false && cPlatform::FileExists(asWantedPath))
    {
        pConfig = hplNew( cConfigFile, (asWantedPath) );
        bLoadedWantedPath = true;
    }
    else
    {
        pConfig = hplNew( cConfigFile, (asDefaultPath) );
    }

    ////////////////////////////////////
    // Load the settings config file
    if(pConfig->Load() == false)
    {
        msErrorMessage = _W("Failed to load config file!");
        return NULL;
    }

    //Set correct path for saving.
    if(bLoadedWantedPath == false)
    {
        pConfig->SetFileLocation(asWantedPath);
    }
    if (abDidLoadDefault)
    {
        *abDidLoadDefault = !bLoadedWantedPath;
    }

    return pConfig;
}

//-----------------------------------------------------------------------

//Internal and debug graphics settings, kept in "GraphicsAdvanced" instead of "Graphics" so the
//menu settings stay readable. Older configs have them in "Graphics": they are moved on load.
static const char *gvGraphicsAdvancedKeys[] = {
    "DebugRenderFrameBuffers",
    "DisablePostEffects",
    "ForceGLSL110",
    "ForceNoStencil",
    "ForceRectAs2D",
    "ForceShaderModel3And4Off",
    "ForceVertexArrays",
    "GBufferMode",
    "GBufferModeBeforePotato",
    "GBufferType",
    "GPUSkinning",
    "LightColorGradeFile",
    "LightShaderFile",
    "LightShaderMode",
    "LightSpecular",
    "LiteGBuffer",
    "LiteLightShaderFile",
    "LogGLErrors",
    "MergeInsideLights",
    "NumOfGBufferTextures",
    "OcclusionCulling",
    "OcclusionCullingLatency",
    "OcclusionTestLights",
    "RenderTrace",
    "RenderTraceSync",
    "SmallObjectCullPixels",
    NULL
};

static void MoveAdvancedGraphicsSettings(cConfigFile *apConfig)
{
    int lMoved = 0;
    for(int i = 0; gvGraphicsAdvancedKeys[i] != NULL; ++i)
    {
        if(apConfig->MoveAttr("Graphics", "GraphicsAdvanced", gvGraphicsAdvancedKeys[i]))
        {
            ++lMoved;
        }
    }

    if(lMoved > 0)
    {
        Log("Moved %d settings from Graphics to GraphicsAdvanced in the main config\n", lMoved);
    }
}

//-----------------------------------------------------------------------

bool cLuxBase::InitMainConfig()
{
    ///////////////////////////////////////////////////////////////
    //Check if last init crashed, load default main config if so
    // Skip this for now since there is a launcher
    //bool bLastInitCrashed = false; //CheckCrashFlag();

    /////////////////////////////////////////////////
    // Load the main settings
    bool bFirstFullConversionStart = mbFullConversionMode && cPlatform::FileExists(msBaseSavePath + _W("main_settings.cfg")) == false;

    mpMainConfig = LoadConfigFile(msDefaultMainConfigPath, msBaseSavePath + _W("main_settings.cfg"), false);
    if(mpMainConfig == NULL)
    {
        return false;
    }

    //First time this full conversion runs: take over the player's settings (screen, graphics,
    //sound, ...) from the base game instead of the full conversion's defaults.
    if(bFirstFullConversionStart)
    {
        CopyBaseMainSettingsToFullConversion();
    }

    //After the full conversion copy, since the base game's config may have the old layout
    MoveAdvancedGraphicsSettings(mpMainConfig);

    //Load some basic variables
    mbSaveConfigAtExit = mpMainConfig->GetBool("Main", "SaveConfig", true);
    mbExitMenuDirectly  = mpMainConfig->GetBool("Main", "ExitMenuDirectly", false);

    msDefaultProfileName = mpMainConfig->GetStringW("Main", "DefaultProfileName", _W(""));

    mbShowPreMenu = mpMainConfig->GetBool("Main", "ShowPreMenu", true);
    mbShowMenu = mpMainConfig->GetBool("Main", "ShowMenu", true);

    mbShowVersionInfo = mpMainConfig->GetBool("Main", "ShowVersionInfo", false);

    SetUpdateLogActive(mpMainConfig->GetBool("Main", "UpdateLogActive", false));

    ////////////////////////////////////
    // Load the game config file
    mpGameCfg = hplNew( cConfigFile, (msGameConfigPath) );

    if(mpGameCfg->Load() == false)
    {
        msErrorMessage = _W("Failed to load game config file!");
        return false;
    }

    mbMFP = mpGameCfg->GetInt("Player_Infection", "NumberOfInfectionLevels", 0) > 0;
    if(mbMFP)
    {
        Log("Game config is for A Machine for Pigs: using infection instead of sanity\n");
    }

    ////////////////////////////////////
    // Load the menu config file
    mpMenuCfg = hplNew( cConfigFile, (msMenuConfigPath) );

    if(mpMenuCfg->Load() == false)
    {
        msErrorMessage = _W("Failed to load menu config file!");
        return false;
    }

    ///////////////////////////////////
    // Create and init config handler
    mpConfigHandler = hplNew(cLuxConfigHandler, ());
    mpConfigHandler->LoadMainConfig();
    cXmlPack::SetFolder(mpConfigHandler->mbXmlPacks ? msXmlPackPath : tWString());

    return true;
}

bool cLuxBase::InitUserConfig()
{
    ////////////////////////////////////////////////
    // Clear previous config
    if(mpUserConfig)
    {
        hplDelete(mpUserConfig);
    }
    if(mpUserKeyConfig)
    {
        hplDelete(mpUserKeyConfig);
    }
    mpUserConfig = NULL;
    mpUserKeyConfig = NULL;

    ////////////////////////////////////////////////
    // Check if a valid profile is set
    if(msProfileName.empty())
    {
        return false;
    }

    /////////////////////////////////////////////////
    // Load the user settings
    mpUserConfig = LoadConfigFile(msDefaultUserConfigPath, msMainProfileSavePath + _W("user_settings.cfg") );
    if(mpUserConfig == NULL)
    {
        return false;
    }

    /////////////////////////
    //Load user key config
    bool bDidLoadDefault;
    mpUserKeyConfig = LoadConfigFile(msDefaultUserKeyConfigPath, msMainProfileSavePath + _W("user_keys.cfg"), false, &bDidLoadDefault);
    if(mpUserKeyConfig == NULL)
    {
        return false;
    }

    /////////////////////////
    //Load the profile language --- REMOVED - Language is now loaded only at startup
    //LoadLanguage(mpUserConfig->GetString("Game", "Language", msDefaultGameLanguage));

    /////////////////////////
    //Let all modules load user config.
    RunModuleMessage(eLuxUpdateableMessage_LoadUserConfig);
    mpEffectHandler->LoadUserConfig();

    return true;
}

void cLuxBase::ExitConfig()
{
    hplDelete(mpConfigHandler);
    Log(" Deleting config files.\n");
    hplDelete(mpMainConfig);
    if(mpUserConfig)
    {
        hplDelete(mpUserConfig);
    }
    if(mpUserKeyConfig)
    {
        hplDelete(mpUserKeyConfig);
    }
    hplDelete(mpGameCfg);
    hplDelete(mpMenuCfg);
}

//-----------------------------------------------------------------------

void cLuxBase::SaveConfig()
{
    /////////////////////////////////////
    //Save all stuff
    mpConfigHandler->SaveMainConfig();

    //////////////////////////////////
    //Make other modules save too!
    RunModuleMessage(eLuxUpdateableMessage_SaveMainConfig);
    if(mpUserConfig)
    {
        RunModuleMessage(eLuxUpdateableMessage_SaveUserConfig);
        mpEffectHandler->SaveUserConfig();
    }

    /////////////////////
    // Main variables
    mpMainConfig->SetBool("Main", "ShowMenu", mbShowMenu);
    mpMainConfig->SetBool("Main", "ShowPreMenu", mbShowPreMenu);

    mpMainConfig->SetBool("Main", "UpdateLogActive", GetUpdateLogActive());

    /////////////////////
    // User variables
    //if(mpUserConfig)
    //{
    //mpUserConfig->SetString("Game", "Language",msCurrentLanguage);
    //}


    ///////////////////////
    //Save the config files
    Log(" Saving main config.\n");
    mpMainConfig->Save();
    if(mpUserConfig)
    {
        Log(" Saving user config.\n");
        mpUserConfig->Save();
        if(mpUserKeyConfig)
        {
            mpUserKeyConfig->Save();
        }
    }
}

//-----------------------------------------------------------------------

bool cLuxBase::InitEngine()
{
    //////////////////////////////////////////////////////////////////
    //Prepare to init, create crash_flag just in case it actually crashes :)
    // Skip this now that we have a launcher.
    //RaiseCrashFlag();

    cEngineInitVars vars;
    vars.mGraphics.mvScreenSize =  mpConfigHandler->mvScreenSize;
    vars.mGraphics.mbFullscreen =  mpConfigHandler->mbFullscreen;
    vars.mGraphics.msWindowCaption = msGameName + " Loading...";

    vars.mSound.msSoundDeviceName = mpConfigHandler->msSoundDevice;
    vars.mSound.mbSoundHardwareAcceleration = mpConfigHandler->mbSoundHardwareAcceleration;
    vars.mSound.mbNoSound = mbNoSound;
    vars.mSound.mlMaxChannels = mpConfigHandler->mlMaxSoundChannels;
    vars.mSound.mlStreamBufferCount = mpConfigHandler->mlSoundStreamBuffers;
    vars.mSound.mlStreamBufferSize = mpConfigHandler->mlSoundStreamBufferSize;

    //renderer variables
    iRenderer::SetShadowMapQuality((eShadowMapQuality)mpConfigHandler->mlShadowQuality);
    iRenderer::SetShadowMapResolution((eShadowMapResolution)mpConfigHandler->mlShadowRes);

    iRenderer::SetParallaxQuality((eParallaxQuality)mpConfigHandler->mlParallaxQuality);
    iRenderer::SetParallaxEnabled(mpConfigHandler->mbParallaxEnabled);

    iRenderer::SetRefractionEnabled(mpConfigHandler->mbRefraction);

    cRendererDeferred::SetSSAOBufferSizeDiv(mpConfigHandler->mlSSAOResolution == 0 ? 2 : 1);
    cRendererDeferred::SetSSAONumOfSamples(mpConfigHandler->mlSSAOSamples);
    cRendererDeferred::SetSSAOLoaded(mpConfigHandler->mbSSAOActive);
    cRendererDeferred::SetGBufferType((eDeferredGBuffer)mpMainConfig->GetInt("GraphicsAdvanced", "GBufferType", eDeferredGBuffer_32Bit));
    int lNumOfGBufferTextures = mpMainConfig->GetInt("GraphicsAdvanced", "NumOfGBufferTextures", 3);
    if(lNumOfGBufferTextures != 3 && lNumOfGBufferTextures != 4)
    {
        Warning("NumOfGBufferTextures=%d is not supported (must be 3 or 4), using 3.\n", lNumOfGBufferTextures);
        lNumOfGBufferTextures = 3;
    }
    cRendererDeferred::SetNumOfGBufferTextures(lNumOfGBufferTextures);

    // G-buffer mode: 0 = normal, 1 = fullbright (albedo only, no lights, fog or SSAO; for very weak cards),
    // 2 = hardware depth (color target only, lights read the depth buffer; lite light shader, no stencil)
    int lGBufferMode = mpMainConfig->GetInt("GraphicsAdvanced", "GBufferMode", eDeferredGBufferMode_Normal);
    if(lGBufferMode < 0 || lGBufferMode >= eDeferredGBufferMode_LastEnum)
    {
        Warning("GBufferMode=%d is not supported, using 0 (normal).\n", lGBufferMode);
        lGBufferMode = eDeferredGBufferMode_Normal;
    }
    cRendererDeferred::SetGBufferMode((eDeferredGBufferMode)lGBufferMode);

    // Deferred light shader: 0 = auto (start-up self-test picks full or lite), 1 = always full, 2 = always lite
    int lLightShaderMode = mpMainConfig->GetInt("GraphicsAdvanced", "LightShaderMode", eDeferredLightShaderMode_Auto);
    if(lLightShaderMode < 0 || lLightShaderMode >= eDeferredLightShaderMode_LastEnum)
    {
        lLightShaderMode = eDeferredLightShaderMode_Auto;
    }
    cRendererDeferred::SetLightShaderMode((eDeferredLightShaderMode)lLightShaderMode);

    cRendererDeferred::SetLightFragShader(mpMainConfig->GetString("GraphicsAdvanced", "LightShaderFile", "deferred_light_frag.glsl"));
    cRendererDeferred::SetLiteLightFragShader(mpMainConfig->GetString("GraphicsAdvanced", "LiteLightShaderFile", "deferred_light_frag_lite.glsl"));

    cRendererDeferred::SetLightSpecularEnabled(mpMainConfig->GetBool("GraphicsAdvanced", "LightSpecular", true));
    cRendererDeferred::SetDebugRenderFrameBuffers(mpMainConfig->GetBool("GraphicsAdvanced", "DebugRenderFrameBuffers", false));
    cRendererDeferred::SetLightColorGrade(mpConfigHandler->mlLightColorGradeMode == 2);
    cRendererDeferred::SetDithering(mpMainConfig->GetBool("Graphics", "Dithering", true));
    cRendererDeferred::SetAmbientShading(mpMainConfig->GetBool("Graphics", "AmbientShading", false));
    //0 = vanilla, 1 = energy conserving Blinn-Phong with Fresnel
    cRendererDeferred::SetImprovedSpecular(mpMainConfig->GetInt("Graphics", "SpecularModel", 0) == 1);
    int lShadowFilter = mpMainConfig->GetInt("Graphics", "ShadowFilter", eDeferredShadowFilter_Jitter);
    if(lShadowFilter < 0 || lShadowFilter >= eDeferredShadowFilter_LastEnum)
    {
        Warning("ShadowFilter=%d is not supported, using 0 (soft).\n", lShadowFilter);
        lShadowFilter = eDeferredShadowFilter_Jitter;
    }
    cRendererDeferred::SetShadowFilter((eDeferredShadowFilter)lShadowFilter);
    cLuxProp_MoveObject::mbLogMoveObjects = mpConfigHandler->mbLogMoveObjects;
    iRenderer::SetSmallObjectCullPixels(mpMainConfig->GetFloat("GraphicsAdvanced", "SmallObjectCullPixels", 0.0f));
    iRenderer::SetDebugDisableCulling(mpMainConfig->GetBool("GraphicsAdvanced", "DebugDisableCulling", false));
    iRenderer::SetDebugDisableShadowMapCache(mpMainConfig->GetBool("GraphicsAdvanced", "DebugDisableShadowMapCache", false));
    iVertexBuffer::DebugVerifyState() = mpMainConfig->GetBool("GraphicsAdvanced", "DebugVerifyVertexState", false);
    iRenderer::SetDebugVanishDetector(mpMainConfig->GetBool("GraphicsAdvanced", "DebugVanishDetector", false));
    if(mpMainConfig->GetBool("GraphicsAdvanced", "DebugVanishDetector", false))
    {
        Log("DebugVanishDetector is on: frames where objects drop out of view while standing still are logged\n");
    }
    if(iVertexBuffer::DebugVerifyState())
    {
        Log("DebugVerifyVertexState is on: vertex and index buffer bindings are checked before each draw\n");
    }
    iRenderer::SetDebugGBufferDepthLessEqual(mpMainConfig->GetBool("GraphicsAdvanced", "DebugGBufferDepthLessEqual", false));
    if(iRenderer::GetDebugDisableCulling())
    {
        Log("DebugDisableCulling is on: no frustum or small object culling (with OcclusionCulling off)\n");
    }
    if(iRenderer::GetDebugGBufferDepthLessEqual())
    {
        Log("DebugGBufferDepthLessEqual is on: the G-buffer pass does not need an exact depth match\n");
    }
    cEngine::SetLogicUpdatesPerSec(mpMainConfig->GetInt("Main", "LogicUpdatesPerSec", 60));

#if USE_GAMEPAD
    // Button layout overrides for DirectInput pads, read by cGamepadSDL when the pads are opened
    iGamepad::SetUserMappings(mpMainConfig->GetString("Input", "GamepadMappings", ""));
    iGamepad::SetLogRawInput(mpMainConfig->GetBool("Input", "GamepadLogRawInput", false));

    // Gamepad layouts (SDL_GameControllerDB format). The player's own file is
    // read first so its lines win over the ones atrim ships.
    iGamepad::LoadControllerDBFile(msBaseSavePath + _W("gamecontrollerdb.txt"));
    iGamepad::LoadControllerDBFile(_W("config/gamecontrollerdb.txt"));
#endif

    cRendererDeferred::SetOcclusionTestLargeLights(mpConfigHandler->mbOcclusionTestLights);

    iLowLevelGraphics::SetForceShaderModel3And4Off(mpConfigHandler->mbForceShaderModel3And4Off);
    iLowLevelGraphics::SetForceGLSL110(mpConfigHandler->mbForceGLSL110);
    cSubMesh::SetGpuSkinningEnabled(mpConfigHandler->msGpuSkinning != "false");
    cSubMesh::SetGpuSkinningAuto(mpConfigHandler->msGpuSkinning != "true" && mpConfigHandler->msGpuSkinning != "false");
    iRenderer::SetOcclusionCullingLatency(mpConfigHandler->mbOcclusionCullingLatency);
    cRendererDeferred::SetLiteGBufferAllowed(mpConfigHandler->mbLiteGBuffer);
    cRendererDeferred::SetLiteNormalsAllowed(mpConfigHandler->mbLiteNormals);
    cRendererDeferred::SetMergeInsideLights(mpConfigHandler->mbMergeInsideLights);
    iLowLevelGraphics::SetForceNoStencil(mpConfigHandler->mbForceNoStencil);
    iLowLevelGraphics::SetForceRectAs2D(mpConfigHandler->mbForceRectAs2D);
    iLowLevelGraphics::SetNonPow2TexturesMode(mpConfigHandler->mlNonPow2Textures);
    iLowLevelGraphics::SetLogGLErrors(mpConfigHandler->mbLogGLErrors);
    iLowLevelGraphics::SetForceVertexArrays(mpConfigHandler->mbForceVertexArrays);
    iLowLevelGraphics::SetCompactVertices(mpConfigHandler->mlCompactVertices);
    iLowLevelGraphics::SetPostEffectsDisabled(mpConfigHandler->mbDisablePostEffects);
    iLowLevelGraphics::SetMaxFramesAhead(mpConfigHandler->mlMaxFramesAhead);
    iLowLevelGraphics::SetFullscreenMode(mpConfigHandler->mlFullscreenMode);
    iLowLevelGraphics::SetBorderlessScreenCapture(mpConfigHandler->mbBorderlessScreenCapture);
    cSoundManager::SetAutoStreamMinBytes(mpConfigHandler->mlSoundAutoStreamKB > 0 ? (unsigned long)mpConfigHandler->mlSoundAutoStreamKB * 1024 : 0);
    if(mpConfigHandler->mlMaxFramesAhead >= 0)
    {
        Log("MaxFramesAhead is %d: the CPU waits for the GPU to limit input lag.\n", mpConfigHandler->mlMaxFramesAhead);
    }
    cFrameProfiler::SetTraceFile(mpConfigHandler->mbRenderTrace ? msBaseSavePath + _W("render_trace.txt") : tWString());
    cFrameProfiler::SetTraceSync(mpConfigHandler->mbRenderTraceSync);
    if(mpConfigHandler->mbOcclusionCulling == false)
    {
        Log("OcclusionCulling is off: objects are culled without occlusion queries.\n");
    }

    cFrameProfiler::SetFramesPerWindow(mpConfigHandler->mlFrameProfilerFrames);
    cFrameProfiler::SetSpikeThreshold(mpConfigHandler->mfFrameProfilerSpikeMs);
    cFrameProfiler::SetSpikesOnly(mpConfigHandler->mbFrameProfilerSpikesOnly);
    cFrameProfiler::SetCpuUsage(mpConfigHandler->mbFrameProfilerCpuUsage);
    cFrameProfiler::SetActive(mpConfigHandler->mbFrameProfiler);

    //Other vars
    cResources::SetForceCacheLoadingAndSkipSaving(mpConfigHandler->mbForceCacheLoadingAndSkipSaving);
    cResources::SetCreateAndLoadCompressedMaps(false);

#ifdef _WIN32
    cPlatformWin32::LogTimerInfo();
    cPlatformWin32::EnableLowFragmentationHeap();

    if(mpConfigHandler->mbFullscreen)
    {
        cPlatformWin32::EnableDpiAwareness();
    }
#endif

    /////////////////////////
    // Create the engine
    mpEngine = CreateHPLEngine(eHplAPI_OpenGL, eHplSetup_All, &vars);

    /////////////////////////
    // Shader model 2 only (or ForceShaderModel3And4Off)
    // Options menu should hide these settings when SM3 isn't supported
    if(mpEngine->GetGraphics()->GetLowLevel()->GetCaps(eGraphicCaps_ShaderModel_3) == 0)
    {
        if(mpConfigHandler->mbSSAOActive || mpConfigHandler->mlParallaxQuality != eParallaxQuality_Simple)
        {
            Log("No shader model 3: SSAO off, parallax quality simple.\n");
        }

        // Turn off SSAO completely
        mpConfigHandler->mbSSAOActive = false;
        cRendererDeferred::SetSSAOLoaded(false);

        // Lower parallax quality to Simple
        mpConfigHandler->mlParallaxQuality = eParallaxQuality_Simple;
        iRenderer::SetParallaxQuality(eParallaxQuality_Simple);
    }

    /////////////////////////
    // Fullbright G-buffer mode (GBufferMode=1): only the albedo is drawn, so anything more is
    // turned off. The options menu hides these settings in this mode. Only the renderer is told,
    // the config handler keeps the user's values so they are saved and come back in normal mode.
    // Shadows and world reflection are left out in UpdateViewportRenderProperties, post effects by
    // the map and post effect handlers when they load their config.
    if(cRendererDeferred::GetFullbrightActive())
    {
        Log("Fullbright G-buffer mode: parallax, shadows, SSAO, refraction, world reflection and post effects off.\n");

        iRenderer::SetParallaxEnabled(false);
        cRendererDeferred::SetSSAOLoaded(false);
        iRenderer::SetRefractionEnabled(false);
    }

    /////////////////////////
    // Set up more properties
    mpEngine->GetGraphics()->GetLowLevel()->SetVsyncActive(mpConfigHandler->mbVSync);
    mpEngine->SetFrameRateLimit(mpConfigHandler->mlFrameRateLimit);
    cRenderInterpolation::SetEnabled(mpConfigHandler->mbRenderInterpolation);

    float fGamma = mpMainConfig->GetFloat("Graphics", "Gamma", 1.0f);
    mpEngine->GetGraphics()->GetLowLevel()->SetGammaCorrection(fGamma);

    /////////////////////////
    // Shader warming: compile the programs used in earlier sessions now instead of mid game
    if(mpConfigHandler->mbShaderWarming)
    {
        unsigned long lStart = cPlatform::GetApplicationTime();
        int lCount = cProgramComboManager::WarmFromFile(msBaseSavePath + _W("shader_warm_list.txt"));
        if(lCount < 0)
        {
            Log("Shader warming: no list yet, it is written while playing.\n");
        }
        else
        {
            Log("Shader warming took %lu ms\n", cPlatform::GetApplicationTime() - lStart);
        }
    }

    cMaterialManager* pMatMgr = mpEngine->GetResources()->GetMaterialManager();
    pMatMgr->SetTextureSizeDownScaleLevel(mpConfigHandler->mlTextureQuality);
    pMatMgr->SetTextureFilter((eTextureFilter)mpConfigHandler->mlTextureFilter);
    pMatMgr->SetTextureAnisotropy(mpConfigHandler->mfTextureAnisotropy);

    cSound *pSound = mpEngine->GetSound();
    pSound->GetLowLevel()->SetVolume(mpMainConfig->GetFloat("Sound", "Volume", 1.0f));
    pSound->GetSoundHandler()->SetUserVolume(mpMainConfig->GetFloat("Sound", "SoundVolume", 1.0f));
    pSound->GetMusicHandler()->SetUserVolume(mpMainConfig->GetFloat("Sound", "MusicVolume", 1.0f));

    /////////////////////////
    //Load configurations
    LoadResourceDirs();

    mpEngine->GetPhysics()->LoadSurfaceData(msMaterialConfigPath);

    /////////////////////////
    //Load the start language
    LoadLanguage(mpMainConfig->GetString("Main", "StartLanguage", msDefaultGameLanguage));

    /////////////////////////
    //Add extra paths
    //TO add...?

    /////////////////////////
    // Misc set up
    mpEngine->GetResources()->GetMeshManager()->SetFastloadMaterial("fastload_material.mat");

    ////////////////////////////////////////////////
    // Seems there was no crash, set flag to false
    // Skip crash flag for now, as there is a launcher
    //LowerCrashFlag();

    return true;
}

void cLuxBase::SaveShaderWarmList()
{
    //Always written, so the list is ready when ShaderWarming is turned on.
    if(cProgramComboManager::GetWarmListChanged())
    {
        cProgramComboManager::SaveWarmList(msBaseSavePath + _W("shader_warm_list.txt"));
    }
}

//-----------------------------------------------------------------------

typedef std::map<tString, std::set<tString> > tPreloadMap;

//"map<TAB>file" per line
static void LoadPreloadList(const tWString &asFile, tPreloadMap &a_mapFiles)
{
    FILE *pFile = cPlatform::OpenFile(asFile, _W("rb"));
    if(pFile == NULL)
    {
        return;
    }

    tString sData;
    char vBuffer[4096];
    size_t lRead;
    while((lRead = fread(vBuffer, 1, sizeof(vBuffer), pFile)) > 0)
    {
        sData.append(vBuffer, lRead);
    }
    fclose(pFile);

    size_t lStart = 0;
    while(lStart < sData.size())
    {
        size_t lEnd = sData.find('\n', lStart);
        if(lEnd == tString::npos)
        {
            lEnd = sData.size();
        }
        tString sLine = sData.substr(lStart, lEnd - lStart);
        lStart = lEnd + 1;

        if(sLine.size() > 0 && sLine[sLine.size() - 1] == '\r')
        {
            sLine.resize(sLine.size() - 1);
        }
        size_t lTab = sLine.find('\t');
        if(lTab == tString::npos || lTab == 0 || lTab + 1 >= sLine.size())
        {
            continue;
        }
        a_mapFiles[sLine.substr(0, lTab)].insert(sLine.substr(lTab + 1));
    }
}

static void SavePreloadList(const tWString &asFile, const tPreloadMap &a_mapFiles)
{
    FILE *pFile = cPlatform::OpenFile(asFile, _W("wb"));
    if(pFile == NULL)
    {
        return;
    }
    for(tPreloadMap::const_iterator mapIt = a_mapFiles.begin(); mapIt != a_mapFiles.end(); ++mapIt)
    {
        for(std::set<tString>::const_iterator it = mapIt->second.begin(); it != mapIt->second.end(); ++it)
        {
            fprintf(pFile, "%s\t%s\n", mapIt->first.c_str(), it->c_str());
        }
    }
    fclose(pFile);
}

//With the extension, scripts can leave it out
static std::set<tString> GetFilesWithExt(const std::set<tString> &a_setFiles, const tString &asExt)
{
    std::set<tString> setFiles;
    for(std::set<tString>::const_iterator it = a_setFiles.begin(); it != a_setFiles.end(); ++it)
    {
        setFiles.insert(cString::SetFileExt(*it, asExt));
    }
    return setFiles;
}

//True if any of the files is new in the list
static bool AddToPreloadList(std::set<tString> &a_setList, const std::set<tString> &a_setFiles)
{
    size_t lSize = a_setList.size();
    a_setList.insert(a_setFiles.begin(), a_setFiles.end());
    return a_setList.size() != lSize;
}

//-----------------------------------------------------------------------

void cLuxBase::LoadSoundPreloadList()
{
    mbSoundPreloadLoaded = true;
    mbSoundPreloadChanged = false;
    mbFilePreloadChanged = false;

    LoadPreloadList(msBaseSavePath + _W("sound_preload_list.txt"), m_mapSoundPreload);
    LoadPreloadList(msBaseSavePath + _W("file_preload_list.txt"), m_mapFilePreload);
}

//-----------------------------------------------------------------------

void cLuxBase::CollectPlayedSounds()
{
    if(mpEngine == NULL)
    {
        return;
    }
    if(mbSoundPreloadLoaded == false)
    {
        LoadSoundPreloadList();
    }

    cResources *pResources = mpEngine->GetResources();
    if(msSoundPreloadMap != "")
    {
        if(AddToPreloadList(m_mapSoundPreload[msSoundPreloadMap], pResources->GetSoundManager()->GetPlayedSamples()))
        {
            mbSoundPreloadChanged = true;
        }

        std::set<tString> &setFiles = m_mapFilePreload[msSoundPreloadMap];
        bool bNewSounds = AddToPreloadList(setFiles, GetFilesWithExt(pResources->GetSoundEntityManager()->GetUsedFiles(), "snt"));
        bool bNewParticles = AddToPreloadList(setFiles, GetFilesWithExt(pResources->GetParticleManager()->GetUsedFiles(), "ps"));
        if(bNewSounds || bNewParticles)
        {
            mbFilePreloadChanged = true;
        }
    }
    pResources->GetSoundManager()->ClearPlayedSamples();
    pResources->GetSoundEntityManager()->ClearUsedFiles();
    pResources->GetParticleManager()->ClearUsedFiles();
}

//-----------------------------------------------------------------------

void cLuxBase::ReleasePreloadedFiles()
{
    for(size_t i = 0; i < mvPreloadedResources.size(); ++i)
    {
        mvPreloadedResources[i]->DecUserCount();
    }
    mvPreloadedResources.clear();
    msetPreloadedSounds.clear();
}

//-----------------------------------------------------------------------

void cLuxBase::PreloadMapFiles(const tString& asMapName)
{
    tPreloadMap::iterator mapIt = m_mapFilePreload.find(asMapName);
    if(mapIt == m_mapFilePreload.end())
    {
        return;
    }

    double fStart = cPlatform::GetApplicationTimeX();
    cResources *pResources = mpEngine->GetResources();
    int lCount = 0;
    for(std::set<tString>::iterator it = mapIt->second.begin(); it != mapIt->second.end(); ++it)
    {
        if(cString::GetFileExt(*it) == "snt")
        {
            //These are never freed
            if(pResources->GetSoundEntityManager()->PreloadFile(*it))
            {
                ++lCount;
            }
        }
        //Not an error if missing, the file can belong to another mod
        else if(pResources->GetFileSearcher()->GetFilePath(*it) != _W(""))
        {
            iResourceBase *pData = pResources->GetParticleManager()->Preload(*it);
            if(pData)
            {
                pData->IncUserCount();
                mvPreloadedResources.push_back(pData);
                ++lCount;
            }
        }
    }

    Log("Preloaded %d sound entity and particle files for map '%s' in %.0f ms\n", lCount, asMapName.c_str(), (cPlatform::GetApplicationTimeX() - fStart) * 1000.0);
}

//-----------------------------------------------------------------------

//Limit for the sounds PinCommonSounds keeps. Late in the game over 700 sounds are used in two or
//more maps, and they take about 140 MB decoded.
static const size_t glMaxPinnedSoundBytes = 32 * 1024 * 1024;

void cLuxBase::PinCommonSounds()
{
    ////////////////////////////
    // Sounds played in two or more maps (doors, sanity, breathing, steps...) are loaded once and
    // kept: map changes free all but 20 unused sounds, so they were loaded again in every map.
    std::map<tString, int> mapCount;
    for(std::map<tString, std::set<tString> >::iterator mapIt = m_mapSoundPreload.begin(); mapIt != m_mapSoundPreload.end(); ++mapIt)
    {
        for(std::set<tString>::iterator it = mapIt->second.begin(); it != mapIt->second.end(); ++it)
        {
            mapCount[*it]++;
        }
    }

    //Sounds by the number of maps they are used in
    std::map<int, std::set<tString> > mapNames;
    for(std::map<tString, int>::iterator it = mapCount.begin(); it != mapCount.end(); ++it)
    {
        if(it->second >= 2)
        {
            mapNames[it->second].insert(it->first);
        }
    }

    ////////////////////////////
    // Choose the sounds used in the most maps, until the limit is reached
    cSoundManager *pSoundManager = mpEngine->GetResources()->GetSoundManager();
    std::set<iSoundData *> setSounds;
    size_t lBytes = 0;
    bool bFull = false;
    for(std::map<int, std::set<tString> >::reverse_iterator groupIt = mapNames.rbegin(); groupIt != mapNames.rend() && bFull == false; ++groupIt)
    {
        tStringVec vNames;
        pSoundManager->GetSamplesInDiskOrder(groupIt->second, vNames);

        for(size_t i = 0; i < vNames.size(); ++i)
        {
            iSoundData *pData = pSoundManager->CreateSoundData(vNames[i], false);
            //Two names can be the same sound, with and without the file extension
            if(pData == NULL || setSounds.find(pData) != setSounds.end())
            {
                continue;
            }

            size_t lSoundBytes = pData->GetMemorySize();
            if(lBytes + lSoundBytes > glMaxPinnedSoundBytes)
            {
                bFull = true;
                break;
            }

            lBytes += lSoundBytes;
            setSounds.insert(pData);
        }
    }

    ////////////////////////////
    // The extra user keeps a sound from being freed. Sounds that are no longer chosen lose it,
    // the number of maps they are used in changes as more maps are visited.
    int lAdded = 0;
    int lDropped = 0;
    for(std::set<iSoundData *>::iterator it = setSounds.begin(); it != setSounds.end(); ++it)
    {
        if(msetPinnedSounds.find(*it) == msetPinnedSounds.end())
        {
            (*it)->IncUserCount();
            ++lAdded;
        }
    }
    for(std::set<iSoundData *>::iterator it = msetPinnedSounds.begin(); it != msetPinnedSounds.end(); ++it)
    {
        if(setSounds.find(*it) == setSounds.end())
        {
            (*it)->DecUserCount();
            ++lDropped;
        }
    }
    msetPinnedSounds.swap(setSounds);

    if(lAdded > 0 || lDropped > 0)
    {
        Log("Kept %d sounds used in several maps loaded: %.1f MB%s (%d added, %d dropped)\n", (int)msetPinnedSounds.size(),
            (float)lBytes / (1024.0f * 1024.0f), bFull ? ", limit reached" : "", lAdded, lDropped);
    }
}

//-----------------------------------------------------------------------

//Loads the sounds that are not streamed, they stay loaded until ReleasePreloadedFiles
int cLuxBase::KeepSoundsLoaded(const std::set<tString>& a_setNames)
{
    cSoundManager *pSoundManager = mpEngine->GetResources()->GetSoundManager();
    tStringVec vNames;
    pSoundManager->GetSamplesInDiskOrder(a_setNames, vNames);

    int lCount = 0;
    for(size_t i = 0; i < vNames.size(); ++i)
    {
        if(msetPreloadedSounds.find(vNames[i]) != msetPreloadedSounds.end())
        {
            continue;
        }

        iSoundData *pData = pSoundManager->CreateSoundData(vNames[i], false);
        if(pData)
        {
            //The extra user keeps it from being freed by the clean up after loading a save
            pData->IncUserCount();
            mvPreloadedResources.push_back(pData);
            msetPreloadedSounds.insert(vNames[i]);
            ++lCount;
        }
    }
    return lCount;
}

//-----------------------------------------------------------------------

void cLuxBase::PreloadStepAndJointSounds(cLuxMap *apMap)
{
    if(apMap == NULL || mpConfigHandler->mbSoundPreload == false)
    {
        return;
    }
    iPhysicsWorld *pPhysicsWorld = apMap->GetPhysicsWorld();
    if(pPhysicsWorld == NULL)
    {
        return;
    }

    double fStart = cPlatform::GetApplicationTimeX();

    ////////////////////////////
    // Surfaces the player can walk on: the static bodies and the liquids
    std::set<tString> setStepTypes;
    std::set<tString> setFiles;
    cPhysicsBodyIterator bodyIt = pPhysicsWorld->GetBodyIterator();
    while(bodyIt.HasNext())
    {
        iPhysicsBody *pBody = bodyIt.Next();
        if(pBody->GetMass() != 0 || pBody->GetCollideCharacter() == false)
        {
            continue;
        }

        iPhysicsMaterial *pMaterial = pBody->GetMaterial();
        if(pMaterial && pMaterial->GetSurfaceData())
        {
            setStepTypes.insert(pMaterial->GetSurfaceData()->GetStepType());
        }
    }

    cLuxEntityIterator entityIt = apMap->GetEntityIterator();
    while(entityIt.HasNext())
    {
        iLuxEntity *pEntity = entityIt.Next();
        if(pEntity->GetEntityType() != eLuxEntityType_Area)
        {
            continue;
        }

        eLuxAreaType areaType = static_cast<iLuxArea *>(pEntity)->GetAreaType();
        if(areaType == eLuxAreaType_Ladder)
        {
            //See cLuxPlayerState_Ladder::PlaySound
            tString sLadder = "player_ladder_" + static_cast<cLuxArea_Ladder *>(pEntity)->GetMaterial();
            setFiles.insert(sLadder + "_attach");
            setFiles.insert(sLadder + "_dettach");
            setFiles.insert(sLadder + "_up");
            setFiles.insert(sLadder + "_down");
            continue;
        }
        if(areaType != eLuxAreaType_Liquid)
        {
            continue;
        }

        iPhysicsMaterial *pMaterial = static_cast<cLuxArea_Liquid *>(pEntity)->GetPhysicsMaterial();
        if(pMaterial && pMaterial->GetSurfaceData())
        {
            setStepTypes.insert(pMaterial->GetSurfaceData()->GetStepType());
        }
    }

    cLuxMoveState_Normal *pMoveState = static_cast<cLuxMoveState_Normal *>(mpPlayer->GetMoveStateData(eLuxMoveState_Normal));
    for(std::set<tString>::iterator it = setStepTypes.begin(); it != setStepTypes.end(); ++it)
    {
        pMoveState->AddStepSounds(*it, setFiles);
    }
    pMoveState->AddFallDamageSounds(setFiles);

    ////////////////////////////
    // Joints: a limit sound starts in the middle of a physics step, which then waits for the disk
    cPhysicsJointIterator jointIt = pPhysicsWorld->GetJointIterator();
    while(jointIt.HasNext())
    {
        iPhysicsJoint *pJoint = jointIt.Next();
        setFiles.insert(pJoint->GetMoveSound());
        setFiles.insert(pJoint->GetBreakSound());
        setFiles.insert(pJoint->GetMinLimit()->msSound);
        setFiles.insert(pJoint->GetMaxLimit()->msSound);
    }
    setFiles.erase("");

    ////////////////////////////
    // Load the sounds in the files
    cSoundEntityManager *pSoundEntityManager = mpEngine->GetResources()->GetSoundEntityManager();
    std::set<tString> setSounds;
    for(std::set<tString>::iterator it = setFiles.begin(); it != setFiles.end(); ++it)
    {
        pSoundEntityManager->AddSampleNames(*it, setSounds);
    }
    int lCount = KeepSoundsLoaded(setSounds);

    tString sStepTypes;
    for(std::set<tString>::iterator it = setStepTypes.begin(); it != setStepTypes.end(); ++it)
    {
        sStepTypes += (sStepTypes == "" ? "" : ", ") + (*it == "" ? tString("rock") : *it);
    }
    Log("Preloaded %d step, ladder and joint sounds for map '%s' in %.0f ms (surfaces: %s)\n", lCount, apMap->GetName().c_str(),
        (cPlatform::GetApplicationTimeX() - fStart) * 1000.0, sStepTypes.c_str());
}

//-----------------------------------------------------------------------

void cLuxBase::PreloadMapSounds(const tString& asMapName)
{
    if(mbSoundPreloadLoaded == false)
    {
        LoadSoundPreloadList();
    }

    //Files used while loading the map are loaded with it anyway
    mpEngine->GetResources()->GetSoundEntityManager()->ClearUsedFiles();
    mpEngine->GetResources()->GetParticleManager()->ClearUsedFiles();

    //Sounds played so far belong to the map before
    CollectPlayedSounds();
    msSoundPreloadMap = asMapName;

    ReleasePreloadedFiles();

    if(mpConfigHandler->mbSoundPreload == false)
    {
        return;
    }

    PinCommonSounds();
    PreloadMapFiles(asMapName);

    std::map<tString, std::set<tString> >::iterator mapIt = m_mapSoundPreload.find(asMapName);
    if(mapIt == m_mapSoundPreload.end())
    {
        return;
    }

    //Long ones are streamed when played, loading them whole here would undo that
    double fStart = cPlatform::GetApplicationTimeX();
    int lCount = KeepSoundsLoaded(mapIt->second);

    //Loading counts as playing for the list, these are already in it
    mpEngine->GetResources()->GetSoundManager()->ClearPlayedSamples();

    Log("Preloaded %d sounds for map '%s' in %.0f ms\n", lCount, asMapName.c_str(), (cPlatform::GetApplicationTimeX() - fStart) * 1000.0);
}

//-----------------------------------------------------------------------

void cLuxBase::SaveSoundPreloadList()
{
    if(mbSoundPreloadLoaded == false)
    {
        LoadSoundPreloadList();
    }

    CollectPlayedSounds();
    if(mbSoundPreloadChanged)
    {
        SavePreloadList(msBaseSavePath + _W("sound_preload_list.txt"), m_mapSoundPreload);
        mbSoundPreloadChanged = false;
    }
    if(mbFilePreloadChanged)
    {
        SavePreloadList(msBaseSavePath + _W("file_preload_list.txt"), m_mapFilePreload);
        mbFilePreloadChanged = false;
    }
}

//-----------------------------------------------------------------------

void cLuxBase::ExitEngine()
{
    if(mpEngine)
    {
        SaveShaderWarmList();
        SaveSoundPreloadList();

        mpEngine->GetGraphics()->GetLowLevel()->SetPreSwapBuffersCallback(NULL, NULL);
        mpVersionWatermarkSet = NULL;

        if(mpScreenGamma)
        {
            hplDelete(mpScreenGamma);
            mpScreenGamma = NULL;
        }

        DestroyHPLEngine(mpEngine);
    }
}

//-----------------------------------------------------------------------

//Helper functions to more easily create modules.

#define CreateModule( aClassType, asContainer ) (aClassType*)AddModule(hplNew(aClassType, () ), asContainer);
#define CreateGlobalModule( aClassType) (aClassType*)AddGlobalModule(hplNew(aClassType, () ));

//-----------------------------------------------------------------------

bool cLuxBase::InitGame()
{
    ///////////////////////////////////////
    // Create game data
    mvHudVirtualCenterSize = cVector2f(800, 600);
    LuxCalcGuiSetScreenOffset(mvHudVirtualCenterSize, mvHudVirtualSize, mvHudVirtualOffset);
    mvHudVirtualStartPos = cVector3f(-mvHudVirtualOffset.x, -mvHudVirtualOffset.y, 0);

    mpGameHudSet = mpEngine->GetGui()->CreateSet("GameHud", NULL);
    mpGameHudSet->SetVirtualSize(mvHudVirtualSize, -1000, 1000, mvHudVirtualOffset);
    mpGameDebugSet = mpEngine->GetGui()->CreateSet("GameDebug", NULL);
    mpGameDebugSet->SetDrawPriority(1);
    mpGameHudSet->SetDrawPriority(0);

    /////////////////////////////
    // Load another font if game is in chinese,
    // might want to fix this later since some debug text is tiny now

    if (msCurrentLanguage == "chinese.lang")
    {
        mpDefaultFont = mpEngine->GetResources()->GetFontManager()->CreateFontData("game_default.fnt");
    }
    else
    {
        mpDefaultFont = mpEngine->GetResources()->GetFontManager()->CreateFontData("font_default.fnt");
    }

    ///////////////////////////////////////
    // Version watermark
    {
        tString sVersion = msGameName + " atrim " +
                           cString::ToString(kCurrentVersion_Major) + "." +
                           cString::ToString(kCurrentVersion_Minor) + "." +
                           cString::ToString(kCurrentVersion_Patch) +
                           " build " + GetBuildID() +
                           " (" + kCurrentVersion_Branch + ") " +
                           cPlatform::GetPlatformName()
#if _DEBUG
                           + " Debug";
#elif NDEBUG
                           + " Release";
#else
                           + " Unknown";
#endif

        msVersionWatermarkText = cString::To16Char(sVersion);

        mpVersionWatermarkSet = mpEngine->GetGui()->CreateSet("VersionWatermark", NULL);
        mpVersionWatermarkSet->SetActive(false);
        mpVersionWatermarkSet->SetDrawMouse(false);

    }

    ///////////////////////////////////////
    // Gamma correction for the whole window (3D view, menus, pre-menu, loading screens...)
    mpScreenGamma = hplNew(cLuxScreenGamma, (mpEngine->GetGraphics()) );

    //Gamma and the watermark are drawn by preswap, after everything else in the frame.
    mpEngine->GetGraphics()->GetLowLevel()->SetPreSwapBuffersCallback(LuxBase_PreSwapCallback, this);

    ///////////////////////////////////////
    // Create updater containers
    mpEngine->GetUpdater()->AddContainer("PreMenu");
    mpEngine->GetUpdater()->AddContainer("MainMenu");
    mpEngine->GetUpdater()->AddContainer("Inventory");
    mpEngine->GetUpdater()->AddContainer("Journal");
    mpEngine->GetUpdater()->AddContainer("Credits");
    mpEngine->GetUpdater()->AddContainer("LoadScreen");

    ///////////////////////////////////////
    // Create Modules

    //Global
    mpInputHandler = CreateGlobalModule( cLuxInputHandler);
    mpHelpFuncs = CreateGlobalModule( cLuxHelpFuncs);
    mpSaveHandler = CreateGlobalModule( cLuxSaveHandler);
    mpScriptHandler = CreateGlobalModule( cLuxScriptHandler);
    mpProgressLogHandler = CreateGlobalModule( cLuxProgressLogHandler);

    //Default
    mpMapHandler = CreateModule( cLuxMapHandler, "Default");
    mpMapHelper = CreateModule( cLuxMapHelper, "Default");
    mpPlayer = CreateModule( cLuxPlayer, "Default");
    mpInsanityHandler = CreateModule( cLuxInsanityHandler, "Default");
    mpDebugHandler = CreateModule( cLuxDebugHandler, "Default");
    mpEffectRenderer = CreateModule( cLuxEffectRenderer, "Default");
    mpMusicHandler = CreateModule( cLuxMusicHandler, "Default");
    mpMessageHandler = CreateModule( cLuxMessageHandler, "Default");
    mpEffectHandler = CreateModule( cLuxEffectHandler, "Default");
    mpCompletionCountHandler = CreateModule( cLuxCompletionCountHandler, "Default");
    mpGlobalDataHandler = CreateModule( cLuxGlobalDataHandler, "Default");
    mpHintHandler = CreateModule( cLuxHintHandler, "Default");
    mpPostEffectHandler = CreateModule( cLuxPostEffectHandler, "Default");

    //PreMenu
    mpPreMenu = CreateModule( cLuxPreMenu, "PreMenu");

    //Main Menu
    mpMainMenu = CreateModule( cLuxMainMenu, "MainMenu");

    //Inventory
    mpInventory = CreateModule( cLuxInventory, "Inventory");

    //Journal
    mpJournal = CreateModule( cLuxJournal, "Journal");

    //Credits
    mpCredits = CreateModule( cLuxCredits, "Credits");

    //Load screen
    mpLoadScreenHandler = CreateModule( cLuxLoadScreenHandler, "LoadScreen");

    //Make sure all of the modules are reset!
    mpEngine->GetUpdater()->BroadcastMessageToAll(eUpdateableMessage_Reset);

    ///////////////////////////////////////
    // Create and Add Loaders
    mpEngine->GetResources()->AddEntityLoader(hplNew(cLuxStaticPropLoader, ("StaticProp")));

    mpEngine->GetResources()->AddEntityLoader(hplNew(cLuxPropLoader_Object, ("Object")));
    mpEngine->GetResources()->AddEntityLoader(hplNew(cLuxPropLoader_SwingDoor, ("SwingDoor")));
    mpEngine->GetResources()->AddEntityLoader(hplNew(cLuxPropLoader_Lever, ("Lever")));
    mpEngine->GetResources()->AddEntityLoader(hplNew(cLuxPropLoader_Wheel, ("Wheel")));
    mpEngine->GetResources()->AddEntityLoader(hplNew(cLuxPropLoader_Lamp, ("Lamp")));
    mpEngine->GetResources()->AddEntityLoader(hplNew(cLuxPropLoader_Photocell, ("Photocell")));
    mpEngine->GetResources()->AddEntityLoader(hplNew(cLuxPropLoader_MoveObject, ("MoveObject")));
    mpEngine->GetResources()->AddEntityLoader(hplNew(cLuxPropLoader_Item, ("Item")));
    mpEngine->GetResources()->AddEntityLoader(hplNew(cLuxPropLoader_Chest, ("Chest")));
    mpEngine->GetResources()->AddEntityLoader(hplNew(cLuxPropLoader_LevelDoor, ("LevelDoor")));
    mpEngine->GetResources()->AddEntityLoader(hplNew(cLuxPropLoader_Button, ("Button")));
    mpEngine->GetResources()->AddEntityLoader(hplNew(cLuxPropLoader_OilBarrel, ("OilBarrel")));
    mpEngine->GetResources()->AddEntityLoader(hplNew(cLuxPropLoader_EmotionStone, ("EmotionStone")));
    mpEngine->GetResources()->AddEntityLoader(hplNew(cLuxPropLoader_NPC, ("NPC")));
    mpEngine->GetResources()->AddEntityLoader(hplNew(cLuxPropLoader_MultiSlider, ("MultiSlider")));
    mpEngine->GetResources()->AddEntityLoader(hplNew(cLuxPropLoader_Critter_Bug, ("CritterBug")));
    mpEngine->GetResources()->AddEntityLoader(hplNew(cLuxPropLoader_Critter_Spider, ("CritterSpider")));
    //MFP types. Names must match the Type attribute in the .ent files.
    mpEngine->GetResources()->AddEntityLoader(hplNew(cLuxPropLoader_PhoneBox, ("PhoneBox")));
    mpEngine->GetResources()->AddEntityLoader(hplNew(cLuxPropLoader_VoiceFlashbackTrigger, ("VoiceFlashbackTrigger")));
    mpEngine->GetResources()->AddEntityLoader(hplNew(cLuxPropLoader_Script, ("ScriptProp")));
    mpEngine->GetResources()->AddEntityLoader(hplNew(cLuxAnimatedPropLoader, ("AnimatedProp")));

    mpEngine->GetResources()->AddEntityLoader(hplNew(cLuxEnemyLoader_Grunt, ("Enemy_Grunt")));
    mpEngine->GetResources()->AddEntityLoader(hplNew(cLuxEnemyLoader_WaterLurker, ("Enemy_WaterLurker")));
    mpEngine->GetResources()->AddEntityLoader(hplNew(cLuxEnemyLoader_ManPig, ("Enemy_ManPig")));
    mpEngine->GetResources()->AddEntityLoader(hplNew(cLuxEnemyLoader_Child, ("Enemy_Child")));

    mpEngine->GetResources()->AddEntityLoader(hplNew(cLuxCommentaryIconLoader, ("CommentaryIcon")));

    mpEngine->GetResources()->AddAreaLoader(hplNew(cLuxAreaNodeLoader_PlayerStart, ("PlayerStart")));
    mpEngine->GetResources()->AddAreaLoader(hplNew(cLuxAreaNodeLoader_PathNode, ("PathNode")));
    mpEngine->GetResources()->AddAreaLoader(hplNew(cLuxAreaNodeLoader_PosNode, ("PosNode")));

    mpEngine->GetResources()->AddAreaLoader(hplNew(cLuxAreaLoader_Script, ("Script")));
    mpEngine->GetResources()->AddAreaLoader(hplNew(cLuxAreaLoader_Flashback, ("Flashback")));
    mpEngine->GetResources()->AddAreaLoader(hplNew(cLuxAreaLoader_Ladder, ("Ladder")));
    mpEngine->GetResources()->AddAreaLoader(hplNew(cLuxAreaLoader_Liquid, ("Liquid")));
    mpEngine->GetResources()->AddAreaLoader(hplNew(cLuxAreaLoader_Sticky, ("Sticky")));
    mpEngine->GetResources()->AddAreaLoader(hplNew(cLuxAreaLoader_Insanity, ("Insanity")));
    mpEngine->GetResources()->AddAreaLoader(hplNew(cLuxAreaLoader_ColorGrading, ("ColorGrading")));
    mpEngine->GetResources()->AddAreaLoader(hplNew(cLuxAreaLoader_Infection, ("Infection")));
    mpEngine->GetResources()->AddAreaLoader(hplNew(cLuxAreaLoader_Examine, ("Examine")));
    mpEngine->GetResources()->AddAreaLoader(hplNew(cLuxAreaLoader_Sign, ("Sign")));
    mpEngine->GetResources()->AddAreaLoader(hplNew(cLuxAreaLoader_SlimeDamage, ("SlimeDamage")));
    mpEngine->GetResources()->AddAreaLoader(hplNew(cLuxAreaRopeLoader, ("Rope")));


    RunModuleMessage(eLuxUpdateableMessage_LoadFonts);
    ///////////////////////////////////////////////////////
    // Run the LoadMainConfig message for game modules, couldn't be run before
    RunModuleMessage(eLuxUpdateableMessage_LoadMainConfig);

    return true;
}


//-----------------------------------------------------------------------

void cLuxBase::ExitGame()
{
    //Before the modules it needs are deleted
    if(mvModules.empty() == false && mpSaveHandler && mpMapHandler)
    {
        mpSaveHandler->GetThreadClass()->ProcessPendingSaves();
    }

    Log(" Deleting game modules.\n");
    for(size_t i = 0; i < mvModules.size(); ++i)
    {
        Log("   '%s'\n", mvModules[i]->GetName().c_str());
        hplDelete( mvModules[i]);
    }
}

//-----------------------------------------------------------------------

void cLuxBase::InitOver()
{
    //Set proper caption when loading is done.
    gpBase->mpEngine->GetGraphics()->GetLowLevel()->SetWindowCaption(msGameName);
}

//-----------------------------------------------------------------------

void cLuxBase::RunPreSwapBuffers()
{
    //Gamma first so the watermark keeps its exact colors
    if(mpScreenGamma)
    {
        mpScreenGamma->Render();
    }

    DrawVersionWatermark();
}

//-----------------------------------------------------------------------

void cLuxBase::DrawVersionWatermark()
{
    if(mbShowVersionInfo == false || mpVersionWatermarkSet == NULL || mpDefaultFont == NULL)
    {
        return;
    }

    iLowLevelGraphics *pLowGfx = mpEngine->GetGraphics()->GetLowLevel();
    const cVector2f vScreenSize = pLowGfx->GetScreenSizeFloat();

    ///////////////////////////////
    // Size and position (right aligned, relative to screen)
    float fFontSize = vScreenSize.y * kVersionWatermark_FontHeightRel;
    if(fFontSize < kVersionWatermark_MinFontSize)
    {
        fFontSize = kVersionWatermark_MinFontSize;
    }
    const cVector2f vFontSize(fFontSize, fFontSize);

    const float fTextWidth = mpDefaultFont->GetLength(vFontSize, msVersionWatermarkText.c_str());

    cVector3f vPos;
    vPos.x = vScreenSize.x - vScreenSize.x * kVersionWatermark_MarginRightRel - fTextWidth;
    vPos.y = vScreenSize.y - vScreenSize.y * kVersionWatermark_MarginBottomRel - fFontSize;
    vPos.z = 10;

    ///////////////////////////////
    // Draw straight to the screen. Virtual size must be refreshed every time!
    mpVersionWatermarkSet->SetVirtualSize(vScreenSize, -1000, 1000, cVector2f(0, 0));

    //Make sure it draws to the back buffer
    pLowGfx->SetCurrentFrameBuffer(NULL);

    // Shadow color. DO NOT CHANGE!
    const cColor watermarkShadowColor(0.0f / 255.0f, 0.0f / 255.0f, 0.0f / 255.0f, 1.0f);

    // Changable by dev. Color is Sarven Red  (hex : E82B46)
    const cColor watermarkColor(232.0f / 255.0f, 43.0f / 255.0f, 70.0f / 255.0f, 1.0f);

    //Shadow is offset right/down by whole pixels (at least 1) so it stays crisp and scales with font size
    float fShadowOffset = (float)(int)(fFontSize * kVersionWatermark_ShadowOffsetRel + 0.5f);
    if(fShadowOffset < 1.0f)
    {
        fShadowOffset = 1.0f;
    }

    //The gui sorts render objects by Z first (equal Z = undefined order),
    //so the shadow gets a lower Z to be guaranteed to end up underneath the text
    const cVector3f vShadowPos(vPos.x + fShadowOffset, vPos.y + fShadowOffset, vPos.z - 1.0f);

    mpVersionWatermarkSet->DrawFont(msVersionWatermarkText, mpDefaultFont, vShadowPos, vFontSize, watermarkShadowColor);
    mpVersionWatermarkSet->DrawFont(msVersionWatermarkText, mpDefaultFont, vPos, vFontSize, watermarkColor);

    mpVersionWatermarkSet->Render(NULL);
    mpVersionWatermarkSet->ClearRenderObjects();

    pLowGfx->FlushRendering();
}

//-----------------------------------------------------------------------

bool cLuxBase::CreateProfile(const tWString& asName)
{
    tWString sPath = msBaseSavePath + asName + _W("/");

    if(cPlatform::FolderExists(sPath))
    {
        return false;
    }

    cPlatform::CreateFolder(sPath);

    return true;
}

void cLuxBase::SetProfile(const tWString& asName)
{
    //If a profile is already set, save it.
    if(msProfileName != _W("") && mpUserConfig)
    {
        // User variables

        // Commented out cos there's no language setting in user config now
        //mpUserConfig->SetString("Game", "Language",msCurrentLanguage);

        //Save the config files
        Log(" Saving user config.\n");
        mpUserConfig->Save();
        if(mpUserKeyConfig)
        {
            mpUserKeyConfig->Save();
        }
    }

    msProfileName = asName;
    if(msProfileName != _W(""))
    {
        msMainProfileSavePath = cString::AddSlashAtEndW(msBaseSavePath + asName, _W('/'));
        msProfileSavePath = msMainProfileSavePath;
        Log(" Setting profile: '%s' Path: '%s'\n", cString::To8Char(asName).c_str(), cString::To8Char(msMainProfileSavePath).c_str());
    }
    else
    {
        msMainProfileSavePath = _W("");
        msProfileSavePath = _W("");
    }
}

//-----------------------------------------------------------------------

void cLuxBase::PreloadSound(const tString &asFile)
{
    if(asFile == "")
    {
        return;
    }
    gpBase->mpEngine->GetResources()->GetSoundEntityManager()->Preload(asFile);
}

void cLuxBase::PreloadParticleSystem(const tString &asFile)
{
    if(asFile == "")
    {
        return;
    }
    gpBase->mpEngine->GetResources()->GetParticleManager()->Preload(asFile);
}

//-----------------------------------------------------------------------

void cLuxBase::SetCustomStory(cLuxCustomStorySettings* apCustomStory)
{
    //Debug
    //Log("Trying to set custom story 0x%x\n", apCustomStory);

    if(mpCustomStory == apCustomStory)
    {
        return;
    }

    //Debug
    //Log(" Not current one, setting up\n", apCustomStory);

    if(mpCustomStory)
    {
        hplDelete(mpCustomStory);
        mpCustomStory = NULL;
    }

    mpEngine->GetResources()->GetFileSearcher()->RemoveFiles(mvCustomStoryFiles);
    mvCustomStoryFiles.clear();

    mpCustomStory = apCustomStory;

    if(mpCustomStory)
    {
        tWStringVec vStoryFolders;
        tWString sSep = _W("/");
        cString::GetStringVecW(mpCustomStory->msStoryRootFolder, vStoryFolders, &sSep);
        tWString sStoryFolder = vStoryFolders[vStoryFolders.size() - 1];

        msProfileSavePath = cString::AddSlashAtEndW(msMainProfileSavePath + _W("custom")) +
                            cString::AddSlashAtEndW(sStoryFolder);

        mpEngine->GetResources()->GetFileSearcher()->AddDirectory(mpCustomStory->msStoryRootFolder, "*.*", true, &mvCustomStoryFiles);

        //The story's files replace base game files with the same name (sounds, models, textures,
        //etc.), like putting the story folder first in resources.cfg did. The core folder is
        //protected (see LoadResourceDirs).
        mpEngine->GetResources()->GetFileSearcher()->SetPreferredDirectory(mpCustomStory->msStoryRootFolder);
    }
    else
    {
        msProfileSavePath = msMainProfileSavePath;
        mpEngine->GetResources()->GetFileSearcher()->SetPreferredDirectory(_W(""));
    }

    LoadLanguage(msCurrentLanguage, true);
}

//-----------------------------------------------------------------------

bool cLuxBase::LoadLanguage(const tString& asName, bool abForceReload)
{
    cResources *pResources = mpEngine->GetResources();

    ////////////////////////////////////////////
    //Check if the language is already loaded.
    tString sLowName = cString::ToLowerCase(asName);
    if(msCurrentLanguage == sLowName && abForceReload == false)
    {
        return false;
    }

    if(msCurrentLanguage != "")
    {
        pResources->ClearTranslations();
    }

    msCurrentLanguage = sLowName;

    //Debug
    //Log("Loading language %s\n", asName.c_str());

    tString sGameFileName = cString::SetFileExt(asName, "lang");
    tString sPatchFileName = "patch_" + sGameFileName;
    tString sBaseFileName = "base_" + sGameFileName;

    ////////////////////////////////////////////////////
    //Clear the resources so we can load other fonts
    // NOTE: This made sense when the lang was changed on the fly
    // Stays here commented out just in case
    /*RunModuleMessage(eLuxUpdateableMessage_ClearFonts);

    pResources->ClearResourceDirs();
    pResources->AddResourceDir(_W("core/shaders"),false);
    pResources->AddResourceDir(_W("core/textures"),false);
    pResources->AddResourceDir(_W("core/models"),false);
    LoadResourceDirs();

    if(mpCustomStory)
        mpEngine->GetResources()->AddResourceDir(mpCustomStory->msStoryRootFolder, true);
    */

    ////////////////////////////////////////////
    //Load the language files

    // Custom story
    if(mpCustomStory)
    {
        tString sExtraLangFileName;
#ifdef _WIN32
        // A custom story installed on the root of floppy disk.
        if(mpCustomStory->msStoryRootFolder == _W("A:\\") || mpCustomStory->msStoryRootFolder == _W("a:\\"))
        {
            tString sExtraLangShortExt = asName.substr(0, 3);
            sExtraLangFileName = "A:\\cstexts." + sExtraLangShortExt;
        }

        // Normal custom story installed on the hard disk
        else
#endif
        if(mpCustomStory->msExtraLangFilePrefix != "")
        {
            sExtraLangFileName = cString::To8Char(mpCustomStory->msStoryRootFolder) + mpCustomStory->msExtraLangFilePrefix + sGameFileName;
        }

        // File path string built, load it!
        if(sExtraLangFileName != "")
        {
            if(gpBase->mpEngine->GetResources()->GetFileSearcher()->GetFilePath(sExtraLangFileName) != _W(""))
            {
                pResources->AddLanguageFile(sExtraLangFileName, true, GetResourceAltPath());
            }
        }
    }

    ////////////////////////////////////////////
    // Client Patch lang
    // Add English (enUS) fallback for unsupported languages
    tString sPatchLangFallback = "patch_english.lang";
    if(msDefaultPatchLanguage != "")
    {
        sPatchLangFallback = msDefaultPatchLanguage;
    }

    tString sPatchFolder = msPatchLanguageFolder != "" ? msPatchLanguageFolder : tString("config/");
    tString sPatchLangFallbackPath = sPatchFolder + sPatchLangFallback;

    const bool bIsFallbackPatchLang = cString::ToLowerCase(sPatchFileName) == cString::ToLowerCase(sPatchLangFallback);

    // NOTE: The first file that defines an entry wins (cLanguageFile skips entries that
    // already exist). So ALL files of the selected language must be added before ANY
    // English fallback file. The old order added patch_english.lang before the selected
    // language's main/base files, which replaced every translated entry that the patch
    // file also defines (ButtonNames, Actions, OptionsMenu, ...) with English text.

    ////////////////////////////////////////////
    // Selected language: client patch lang (only if the language has one)
    if(bIsFallbackPatchLang)
    {
        //English: the patch file must override the base files, so it goes first.
        pResources->AddLanguageFile(sPatchLangFallbackPath, true, GetResourceAltPath());
    }
    else
    {
        tString sPatchLangPath = sPatchFolder + sPatchFileName;
        if(cPlatform::FileExists(cString::To16Char(sPatchLangPath)))
        {
            pResources->AddLanguageFile(sPatchLangPath, true, GetResourceAltPath());
        }
    }

    ////////////////////////////////////////////
    // Selected language: main game lang
    pResources->AddLanguageFile(msGameLanguageFolder + sGameFileName, true, GetResourceAltPath());
    pResources->AddLanguageFile(msBaseLanguageFolder + sBaseFileName, true, GetResourceAltPath());

    ////////////////////////////////////////////
    // Fallbacks: only fill in entries that are still missing.

    //Custom story default extra lang
    if(mpCustomStory && cString::ToLowerCase(sGameFileName) != cString::ToLowerCase(mpCustomStory->msDefaultExtraLanguage))
    {
        pResources->AddLanguageFile(cString::To8Char(mpCustomStory->msStoryRootFolder) +
                                    mpCustomStory->msExtraLangFilePrefix +
                                    mpCustomStory->msDefaultExtraLanguage, false, GetResourceAltPath());
    }

    // English (enUS) client patch fallback. Loading must succeed!
    // (Already loaded above when English is the selected language.)
    if(bIsFallbackPatchLang == false)
    {
        pResources->AddLanguageFile(sPatchLangFallbackPath, false, GetResourceAltPath());
    }

    if(cString::ToLowerCase(sGameFileName) != cString::ToLowerCase(msDefaultGameLanguage))
    {
        pResources->AddLanguageFile(msGameLanguageFolder + msDefaultGameLanguage, false, GetResourceAltPath());
    }

    if(cString::ToLowerCase(sBaseFileName) != cString::ToLowerCase(msDefaultBaseLanguage))
    {
        pResources->AddLanguageFile(msBaseLanguageFolder + msDefaultBaseLanguage, false, GetResourceAltPath());
    }

    // Refresh all modules with new translation
    //RunModuleMessage(eLuxUpdateableMessage_LoadFonts, NULL);

    return true;
}


//-----------------------------------------------------------------------


iLuxUpdateable *cLuxBase::AddModule(iLuxUpdateable *apModule, const tString& asContainer)
{
    mpEngine->GetUpdater()->AddUpdate(asContainer, apModule);
    mvModules.push_back(apModule);
    return apModule;
}

iLuxUpdateable *cLuxBase::AddGlobalModule(iLuxUpdateable *apModule)
{
    mpEngine->GetUpdater()->AddGlobalUpdate(apModule);
    mvModules.push_back(apModule);
    return apModule;
}
//-----------------------------------------------------------------------

void cLuxBase::RaiseCrashFlag()
{
    FILE* pCrashFlagFile = cPlatform::OpenFile(msCrashFlagPath.c_str(), _W("w"));
    fclose(pCrashFlagFile);
}

void cLuxBase::LowerCrashFlag()
{
    cPlatform::RemoveFile(msCrashFlagPath);
}

bool cLuxBase::CheckCrashFlag()
{
    return cPlatform::FileExists(msCrashFlagPath);
}

//-----------------------------------------------------------------------

void cLuxBase::RaiseFirstStartFlag()
{
    if(CheckFirstStartFlag())
    {
        return;
    }

    FILE* pFirstStartFlagFile = cPlatform::OpenFile(msFirstStartFlagPath.c_str(), _W("w"));
    fclose(pFirstStartFlagFile);
}

void cLuxBase::LowerFirstStartFlag()
{
    cPlatform::RemoveFile(msFirstStartFlagPath);
}

bool cLuxBase::CheckFirstStartFlag()
{
    return cPlatform::FileExists(msFirstStartFlagPath);
}
