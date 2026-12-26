#ifndef LUX_AREA_INFECTION_H
#define LUX_AREA_INFECTION_H

//----------------------------------------------

#include "LuxArea.h"

//----------------------------------------------

class cLuxArea_Infection_SaveData : public iLuxArea_SaveData
{
    kSerializableClassInit(cLuxArea_Infection_SaveData)
public:
    iLuxArea *CreateArea(cLuxMap *apMap);

    float mfIncrementSpeed;
    float mfTotalIncrementApplied;
    float mfTotalIncrementBound;
    float mfInfectionLowerBound;
    float mfInfectionUpperBound;
    bool mbDisableOnLevelBoundHit;
};

//----------------------------------------------

//Raises or lowers the infection while the player is inside. From A Machine for Pigs.
class cLuxArea_Infection : public iLuxArea
{
    typedef iLuxArea super_class;
    friend class cLuxAreaLoader_Infection;
public:
    cLuxArea_Infection(const tString &asName, int alID, cLuxMap *apMap);
    virtual ~cLuxArea_Infection();

    //////////////////////
    //General
    void OnUpdate(double adFixedDelta);

    //////////////////////
    //Connection callbacks
    void OnConnectionStateChange(iLuxEntity *apEntity, int alState) {}

    //////////////////////
    //Save data stuff
    iLuxEntity_SaveData *CreateSaveData();
    virtual void SaveToSaveData(iLuxEntity_SaveData* apSaveData);
    virtual void LoadFromSaveData(iLuxEntity_SaveData* apSaveData);
    virtual void SetupSaveData(iLuxEntity_SaveData *apSaveData);
private:

    /////////////////////////
    // Data
    float mfCheckTimeMin;
    float mfCheckTimeMax;

    float mfIncrementSpeed;
    float mfTotalIncrementBound;    //0 = no bound
    float mfInfectionLowerBound;
    float mfInfectionUpperBound;
    bool mbDisableOnLevelBoundHit;

    /////////////////////////
    // Variables
    float mfTotalIncrementApplied;
    float mfCheckCollisionCount;
    bool mbCollidesWithPlayer;
};

//----------------------------------------------

class cLuxAreaLoader_Infection : public iLuxAreaLoader
{
public:
    cLuxAreaLoader_Infection(const tString& asName);
    ~cLuxAreaLoader_Infection();

    iLuxArea *CreateArea(const tString& asName, int alID, cLuxMap *apMap);

    void LoadVariables(iLuxArea *apArea, cWorld *apWorld);
    void SetupArea(iLuxArea *apArea, cWorld *apWorld);

private:
    float GetInfectionLevelMiddle(int alLevel);
};

//----------------------------------------------


#endif // LUX_AREA_INFECTION_H
