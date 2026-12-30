#ifndef LUX_BASE_H
#define LUX_BASE_H

//----------------------------------------------

#include "StdAfx.h"

#include "LuxTypes.h"

#include <map>
#include <set>

//----------------------------------------------

class cLuxMapHandler;
class cLuxMapHelper;
class cLuxInputHandler;

class cLuxEffectHandler;

class cLuxDebugHandler;
class cLuxSaveHandler;
class cLuxScriptHandler;
class cLuxHelpFuncs;
class cLuxEffectRenderer;
class cLuxMusicHandler;
class cLuxMessageHandler;
class cLuxJournal;
class cLuxCompletionCountHandler;
class cLuxGlobalDataHandler;
class cLuxHintHandler;
class cLuxConfigHandler;
class cLuxPostEffectHandler;
class cLuxScreenGamma;
class cLuxInsanityHandler;
class cLuxProgressLogHandler;
class cLuxLoadScreenHandler;

class cLuxInventory;

class cLuxCredits;

class cLuxPreMenu;

class cLuxMainMenu;

class cLuxPlayer;


//----------------------------------------------

extern eLuxAxis StringToAxis(const tString &asAxis);

/**
* Calculates an offset and size based on virtual size that keeps the ratio of the size. Note that the outsize is the size of the ENTIRE screen!
*/
extern void LuxCalcGuiSetOffset(const cVector2f &avVirtualSizeIn, const cVector2f& avScreenSize, cVector2f& avOutSize, cVector2f & avOutOffset);

/**
* Same as CalcGuiSetOffset, but assumes avScreenSize is fromm screen.
*/
extern void LuxCalcGuiSetScreenOffset(const cVector2f &avVirtualSizeIn, cVector2f& avOutSize, cVector2f & avOutOffset);


extern void ProgLog(eLuxProgressLogLevel aLevel, const tString& asMessage);

//----------------------------------------------

/**
 * LuxCustomStorySettings - class used to store custom made story data
 *
 */
class cLuxCustomStorySettings
{
public:
    cLuxCustomStorySettings();
    cLuxCustomStorySettings(cLuxCustomStorySettings* apStory);
    ~cLuxCustomStorySettings();

    bool CreateFromPath(const tWString& asPath);

    /**
     * Creates a copy of the current object and "feeds" it to cLuxBase
     * (this because these objects are created and destroyed in the Custom Story List window)
     */
    void SetActive();

    /**
     * Starts a new game using the custom settings.
     * NOTE: Should be called from a copied object, NEVER from one in the Custom Story List window!!
     * \param abHardMode When the player asked for it in the custom story window, or the story forces it (ForceHardMode).
     */
    bool StartGame(bool abHardMode = false);

    tWString msName;
    tWString msAuthor;
    tString msImgFile;

    tWString msStoryRootFolder;
    tString msStartMap;
    tString msStartPos;
    tString msMapsFolder;

    tString msExtraLangFilePrefix;
    tString msDefaultExtraLanguage;

    //Full conversion (1.5 style): InitCfgFile in custom_story_settings.cfg, relative to the
    //story root. Empty for normal custom stories.
    tString msInitCfgFile;
    bool IsFullConversion()
    {
        return msInitCfgFile != "";
    }

    //HardModeSupported in custom_story_settings.cfg: the story was made with hard mode
    //in mind, so starting it in hard mode does not warn.
    bool mbHardModeSupported;
    //ForceHardMode in custom_story_settings.cfg: the story always starts in hard mode,
    //without the check box or a warning.
    bool mbForceHardMode;
    //DisableSaveButton in custom_story_settings.cfg: the story saves on its own, so the
    //in-game menu has no Save (hard mode) or Save and exit button.
    bool mbDisableSaveButton;
};

typedef std::vector<cLuxCustomStorySettings *> tCustomStorySettingsVec;

//----------------------------------------------

class cLuxBase
{
public:
    cLuxBase();
    ~cLuxBase();

    bool Init(const tString &asCommandline);
    void Exit();

    void SaveShaderWarmList();

    //Sounds each map played (sound_preload_list.txt), and the .snt and particle files it
    //used (file_preload_list.txt), loaded with the map next time.
    void PreloadMapSounds(const tString& asMapName);
    //Step sounds of the surfaces in the map and sounds of its joints, needed on the first visit
    //too. Call it when the entities and the player are loaded.
    void PreloadStepAndJointSounds(cLuxMap *apMap);
    //Before a map is loaded: what was used so far belongs to the map before.
    void CollectPlayedSounds();
    //Lets the files preloaded for the map be freed.
    void ReleasePreloadedFiles();
    void SaveSoundPreloadList();

    void Run();

    void Reset();

    void RunModuleMessage(eLuxUpdateableMessage aMessage, void * apData = NULL);

    bool StartGame(const tString& asFile, const tString& asFolder, const tString& asStartPos);
    bool StartCustomStory(bool abHardMode = false);

    /////////////////////////
    // Full conversion switching
    // A full conversion started from the custom story menu runs in its own process: atrim
    // exits and starts itself again with "-fc <story root>". Leaving the full conversion
    // (quit from its menus) starts the base game again.

    /** Loads resources.cfg (+ the base game's one as fallback inside a full conversion). */
    void LoadResourceDirs();

    /** Exits and restarts atrim as the full conversion in asStoryRootFolder. */
    void LaunchFullConversion(const tWString& asStoryRootFolder, bool abHardMode = false);
    /** Quit from a menu: inside a full conversion, go back to the base game instead. */
    void ExitFromMenu();

    /////////////////////////
    // Amnesia: Justine (ptest) switching
    // Justine uses its own init file (config/ptest_main_init.cfg), so like a full conversion
    // it runs in its own process: atrim exits and starts itself again with "ptest -returntobase".
    // Leaving Justine started like that (quit from its menus) starts the base game again. A plain
    // "ptest" (Steam launch option, shortcut) just quits as before.

    /** Exits and restarts atrim as Amnesia: Justine, returning to the base game when it is left. */
    void LaunchPTest();

    /**
     * True when leaving the game from its menus starts the base game again instead of quitting:
     * inside a full conversion, or Justine started from the Select Game window.
     */
    bool ReturnsToBaseGameOnExit()
    {
        return mbFullConversionMode || mbPTestReturnToBase;
    }

    /**
     * True only when the unmodified base game is running and Justine is installed, i.e. the
     * Start Game window should offer the choice between The Dark Descent and Justine.
     * False in full conversions, custom init files, Justine itself or old games without it.
     */
    bool IsPTestAvailable()
    {
        return mbPTestAvailable;
    }

    /**
     * True when the game that is running is A Machine for Pigs, or a mod made for it. Its
     * game.cfg has infection levels, which The Dark Descent does not know. In this mode the
     * player has infection instead of sanity, no inventory and a lantern without oil.
     */
    bool IsMFP()
    {
        return mbMFP;
    }

    //World gravity of a new map. A Machine for Pigs has 25% more, its props and puzzles are made for it.
    cVector3f GetDefaultWorldGravity()
    {
        return cVector3f(0, mbMFP ? -9.81f * 1.25f : -9.81f, 0);
    }

    bool IsFullConversionMode()
    {
        return mbFullConversionMode;
    }
    /**
     * True when the in-game menu has no Save (hard mode) or Save and exit button:
     * DisableSaveButton in main_init.cfg, or in the custom_story_settings.cfg of the
     * running custom story or full conversion.
     */
    bool SaveButtonDisabled();
    /** Root folder of the running full conversion (with trailing slash), empty if none. */
    const tWString &GetFullConversionRoot()
    {
        return msFullConversionRoot;
    }
    /** Alt path for resource / language dirs (the full conversion root or empty). */
    tWString GetResourceAltPath()
    {
        return mbFullConversionMode ? msFullConversionRoot : tWString(_W(""));
    }

    bool mbRelaunchAtExit;
    tString msRelaunchCommandLine;

    //-nosound: no sound device is opened, sounds play silently (set by hplMain before Init)
    bool mbNoSound;

    void SaveConfig();

    bool InitUserConfig();

    bool CreateProfile(const tWString& asName);
    void SetProfile(const tWString& asName);

    void PreloadSound(const tString &asFile);
    void PreloadParticleSystem(const tString &asFile);

    void SetCustomStory(cLuxCustomStorySettings* apCustomStory);

//private:
    bool ParseCommandLine(const tString &asCommandline);

    bool InitApp();
    bool CheckFeatureSupport();

    bool InitMainConfig();
    void ExitConfig();

    cConfigFile *LoadConfigFile(const tWString& asDefaultPath, const tWString& asWantedPath, bool abForceLoadDefault = false, bool *abDidLoadDefault = NULL);

    bool InitEngine();
    void ExitEngine();

    bool InitGame();
    void ExitGame();

    void InitOver();

    void RunPreSwapBuffers();
    void DrawVersionWatermark();


    bool LoadLanguage(const tString& asName, bool abForceReload = false);

    iLuxUpdateable *AddModule(iLuxUpdateable *apModule, const tString& asContainer);
    iLuxUpdateable *AddGlobalModule(iLuxUpdateable *apModule);


    void RaiseCrashFlag();
    void LowerCrashFlag();
    bool CheckCrashFlag();

    void RaiseFirstStartFlag();
    void LowerFirstStartFlag();
    bool CheckFirstStartFlag();

    /////////////////////////
    // Public variables
public:
    cEngine *mpEngine;

    cConfigFile *mpMainConfig;
    cConfigFile *mpUserConfig;
    cConfigFile *mpUserKeyConfig;

    cConfigFile *mpGameCfg;
    cConfigFile *mpMenuCfg;
    cGuiSet *mpGameDebugSet;
    cGuiSet *mpGameHudSet;
    iFontData *mpDefaultFont;
    cVector2f mvHudVirtualCenterSize;//This is size of what is inside a 4:3 ratio!
    cVector2f mvHudVirtualSize;
    cVector2f mvHudVirtualOffset;
    cVector3f mvHudVirtualStartPos;

    cLuxCustomStorySettings *mpCustomStory;
    tFileSearcherAddedFileVec mvCustomStoryFiles;

    cLuxConfigHandler *mpConfigHandler;
    cLuxInputHandler *mpInputHandler;
    cLuxEffectHandler *mpEffectHandler;
    cLuxMapHandler *mpMapHandler;
    cLuxMapHelper *mpMapHelper;
    cLuxDebugHandler *mpDebugHandler;
    cLuxSaveHandler *mpSaveHandler;
    cLuxScriptHandler *mpScriptHandler;
    cLuxHelpFuncs *mpHelpFuncs;
    cLuxEffectRenderer *mpEffectRenderer;
    cLuxInventory *mpInventory;
    cLuxPreMenu *mpPreMenu;
    cLuxMainMenu *mpMainMenu;
    cLuxPlayer *mpPlayer;
    cLuxMusicHandler *mpMusicHandler;
    cLuxMessageHandler *mpMessageHandler;
    cLuxJournal *mpJournal;
    cLuxCompletionCountHandler *mpCompletionCountHandler;
    cLuxGlobalDataHandler *mpGlobalDataHandler;
    cLuxHintHandler *mpHintHandler;
    cLuxPostEffectHandler *mpPostEffectHandler;
    cLuxInsanityHandler *mpInsanityHandler;
    cLuxProgressLogHandler *mpProgressLogHandler;
    cLuxLoadScreenHandler *mpLoadScreenHandler;
    cLuxCredits *mpCredits;

    tString msGameName;
    tWString msErrorMessage;

    bool mbShowPreMenu;
    bool mbShowMenu;

    bool mbShowVersionInfo;
    cGuiSet *mpVersionWatermarkSet;
    cLuxScreenGamma *mpScreenGamma;
    tWString msVersionWatermarkText;

    tString msCommandLineMapFile;

    tString msStartMapFile;
    tString msStartMapFolder;
    tString msStartMapPos;

    tWString msDefaultProfileName;

    tWString msBaseSavePath;
    tWString msXmlPackPath; //Not in msBaseSavePath, all folders in there are listed as profiles

    std::map<tString, std::set<tString> > m_mapSoundPreload;
    tString msSoundPreloadMap;
    bool mbSoundPreloadLoaded;
    bool mbSoundPreloadChanged;
    std::set<iSoundData *> msetPinnedSounds;
    void PinCommonSounds();
    void LoadSoundPreloadList();
    void PreloadMapFiles(const tString& asMapName);
    std::map<tString, std::set<tString> > m_mapFilePreload;
    bool mbFilePreloadChanged;
    std::vector<iResourceBase *> mvPreloadedResources;
    std::set<tString> msetPreloadedSounds;    //Names of the sounds in mvPreloadedResources
    int KeepSoundsLoaded(const std::set<tString>& a_setNames);
    tWString msProfileSavePath;
    tWString msMainProfileSavePath;
    tWString msProfileName;

    bool mbExitMenuDirectly;

    bool mbPTestActivated;

    bool mbMFP; //See IsMFP

    cLuxMap *mpCurrentMapLoading;

    /////////////////////////
    // HARDMODE
    bool mbHardMode;
    bool mbAllowHardMode;
    //ForceHardMode in main_init.cfg: Start Game always starts in hard mode, without the
    //Normal / Hard choice (even when AllowHardMode is set).
    bool mbForceHardMode;

    /////////////////////////
    // Save button (see SaveButtonDisabled)
    bool mbInitCfgDisableSaveButton;
    bool mbFullConversionDisableSaveButton;

    /////////////////////////
    // Kinda private variables
    tWString msDefaultInitConfigFile;
    tWString msInitConfigFile;

    tWString msDefaultMainConfigPath;
    tWString msDefaultUserConfigPath;
    tWString msDefaultUserKeyConfigPath;
    tString msResourceConfigPath;
    tString msMaterialConfigPath;

    tString msDefaultPatchLanguage;
    tString msDefaultBaseLanguage;
    tString msDefaultGameLanguage;

    tString msPatchLanguageFolder;
    tString msBaseLanguageFolder;
    tString msGameLanguageFolder;

    tString msCustomStoryPath;

    tString msCurrentLanguage;

    tWString msMainSaveFolder;
    tWString msGameConfigPath;
    tWString msMenuConfigPath;
    tWString msPreMenuConfigPath;

    tWString msCrashFlagPath;
    tWString msFirstStartFlagPath;

    bool mbSaveConfigAtExit;

    bool mbFullConversionMode;
    tWString msFullConversionRoot;
    tString msBaseResourceConfigPath;

private:
    bool ParseFullConversionCommandLine(const tString& asArgs);
    tString ResolveFullConversionPath(const tString& asPath);
    tWString ResolveFullConversionPathW(const tWString& asPath);
    void CopyBaseMainSettingsToFullConversion();

    bool CheckPTestAvailable();
    bool mbPTestAvailable;
    bool mbPTestReturnToBase;
public:

    std::vector<iLuxUpdateable *> mvModules;

};

//----------------------------------------------

extern cLuxBase *gpBase;

//----------------------------------------------


#endif // LUX_BASE_H
