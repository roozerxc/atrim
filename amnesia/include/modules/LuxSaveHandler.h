#ifndef LUX_SAVE_HANDLER_H
#define LUX_SAVE_HANDLER_H

//----------------------------------------------

#include "LuxBase.h"

//----------------------------------------------

class cLuxSaveGame_SaveData;

//----------------------------------------------

class cLuxSaveHandlerThreadClass : public iThreadClass
{
public:
    cLuxSaveHandlerThreadClass();
    ~cLuxSaveHandlerThreadClass();

    bool IsRunning();

    void SetUpThread();
    void Save(cLuxSaveGame_SaveData* apSaveData, const tWString& asFile);

    //Main thread: returns when every save is written. Has to be called before the
    //saved maps are changed, and before save files are listed or loaded.
    void ProcessPendingSaves();

    //Main thread: number of saves written since the last call, and how long the last one took.
    int PopFinishedSaves(float& afSeconds);

    static bool WriteSaveFile(cLuxSaveGame_SaveData* apSaveData, const tWString& asFile);

    void UpdateThread();
    const char *GetThreadName()
    {
        return "save files";
    }

protected:
    void WriteSaves(bool abInBackground);
    static void GiveGameTime();

    static volatile bool mbHurry;
    static double mdWorkStart;

    iMutex *mpSaveMutex;
    iThread *mpThread;
    bool mbPrioritySet;
    int mlFinishedSaves;
    float mfLastSaveTime;
    std::vector<cLuxSaveGame_SaveData *> mvSaveData;
    tWStringVec mvSaveFileNames;
};

//----------------------------------------------

class cLuxSaveHandler : public iLuxUpdateable
{
public:
    cLuxSaveHandler();
    ~cLuxSaveHandler();

    void OnStart();
    void Update(double adFixedDelta);
    void Reset();

    void SaveGameToFile(const tWString& asFile, bool abSaveSnapshot = false);
    bool LoadGameFromFile(const tWString& asFile);

    bool AutoSave();
    bool ForceSave(const tString& asName);
    bool AutoLoad(bool abResetProgressLogger);

    bool SaveFileExists();

    //////////////////////
    // HARDMODE

    bool HardModeSave();

    //////////////////////

    cLuxSaveGame_SaveData *CreateSaveGameData();
    void LoadSaveGameData(cLuxSaveGame_SaveData *apSave);

    tWString GetProperSaveName(const tWString& asFile);

    //Order of save files, a newer file is greater. File dates only have whole seconds and two saves
    //can be written in the same second, then the date and number in the name decide.
    typedef std::pair<cDate, std::vector<int> > tSaveFileAge;
    static tSaveFileAge GetSaveFileAge(const cDate &aDate, const tWString &asFile);

    cLuxSaveHandlerThreadClass *GetThreadClass()
    {
        return &mSaveHandlerThreadClass;
    }
private:
    tWString GetSaveName(const tWString &asPrefix);
    void DeleteOldestSaveFiles(const tWString &asFolder, int alMax);
    tWString GetNewestSaveFile(const tWString &asFolder);


    cDate mLatestSaveDate;
    int mlMaxAutoSaves;
    int mlSaveNameCount;

    cLuxSaveHandlerThreadClass mSaveHandlerThreadClass;
};


//----------------------------------------------


#endif // #ifndef LUX_SAVE_HANDLER_H
