#ifndef LUX_AREA_COLORGRADING_H
#define LUX_AREA_COLORGRADING_H

//----------------------------------------------

#include "LuxArea.h"

//----------------------------------------------

class cLuxArea_ColorGrading_SaveData : public iLuxArea_SaveData
{
    kSerializableClassInit(cLuxArea_ColorGrading_SaveData)
public:
    iLuxArea *CreateArea(cLuxMap *apMap);

    tString msLookupTable;
    float mfFadeTime;
};

//----------------------------------------------

//Fades to other colors while the player is inside. From A Machine for Pigs.
class cLuxArea_ColorGrading : public iLuxArea
{
    typedef iLuxArea super_class;
    friend class cLuxAreaLoader_ColorGrading;
public:
    cLuxArea_ColorGrading(const tString &asName, int alID, cLuxMap *apMap);
    virtual ~cLuxArea_ColorGrading();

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
    float mfCollisionCheckInterval;

    tString msLookupTable;
    float mfFadeTime;

    /////////////////////////
    // Variables
    float mfCollisionCheckTimer;
    bool mbCollidesWithPlayer;
};

//----------------------------------------------

class cLuxAreaLoader_ColorGrading : public iLuxAreaLoader
{
public:
    cLuxAreaLoader_ColorGrading(const tString& asName);
    ~cLuxAreaLoader_ColorGrading();

    iLuxArea *CreateArea(const tString& asName, int alID, cLuxMap *apMap);

    void LoadVariables(iLuxArea *apArea, cWorld *apWorld);
    void SetupArea(iLuxArea *apArea, cWorld *apWorld);
};

//----------------------------------------------


#endif // LUX_AREA_COLORGRADING_H
