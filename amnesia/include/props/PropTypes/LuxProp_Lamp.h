#ifndef LUX_PROP_LAMP_H
#define LUX_PROP_LAMP_H

//----------------------------------------------

#include "LuxProp.h"

//----------------------------------------------

class cLuxProp_Lamp_SaveData : public iLuxProp_SaveData
{
    kSerializableClassInit(cLuxProp_Lamp_SaveData)
public:
    cLuxProp_Lamp_SaveData() : mbConnectionLightMultiply(false) {} //Saves from before ConnectionType

    bool mbLit;
    bool mbLightConnectionSetup;

    tString msConnectionLight;
    float mfConnectionLightAmount;
    bool mbConnectionLightUseOnColor;
    bool mbConnectionLightUseSpec;
    bool mbConnectionLightMultiply;
    tString msConnectionLight2;
    float mfConnectionLight2Amount;
    bool mbConnectionLight2UseOnColor;
    bool mbConnectionLight2UseSpec;
    bool mbCanBeLitByPlayer;
    bool mbCanBeGrabbed;
    bool mbCanBeTurnedOff;
    bool mbNeedsTinderbox;
    bool mbSynchronizeFlickering;
    bool mbFlickerActive;
};


//----------------------------------------------

class cLuxProp_Lamp;

class cLuxLampLightConnection_Lamp
{
public:
    cLuxProp_Lamp *mpLamp;
    float mfAmount;
    bool mbUseLightOnColor;
    bool mbUseLightSpec;
    bool mbMultiply; //ConnectionType "Mul" (Amnesia: Remodded 2.0)
};

typedef std::list<cLuxLampLightConnection_Lamp *> tLuxLampLightConnection_LampList;
typedef tLuxLampLightConnection_LampList::iterator tLuxLampLightConnection_LampListIt;

class cLuxLampLightConnection
{
public:
    cLuxLampLightConnection(iLight *apLight);
    ~cLuxLampLightConnection();

    void Update(double adFixedDelta);

    iLight *GetLight()
    {
        return mpLight;
    }
    void AddLamp(cLuxProp_Lamp *apLamp, float afAmount, bool abUseOnColor, bool abUseSpec, bool abMultiply = false);
    void RemoveLamp(cLuxProp_Lamp *apLamp);

private:
    iLight *mpLight;
    tLuxLampLightConnection_LampList mlstLamps;
};

//----------------------------------------------

class cLuxProp_Lamp : public iLuxProp
{
    typedef iLuxProp super_class;
    friend class cLuxPropLoader_Lamp;
    friend class cLuxLampLightConnection;
public:
    cLuxProp_Lamp(const tString &asName, int alID, cLuxMap *apMap);
    virtual ~cLuxProp_Lamp();

    //////////////////////
    //General
    bool CanInteract(iPhysicsBody *apBody);
    bool OnInteract(iPhysicsBody *apBody, const cVector3f &avPos);

    void OnSetupAfterLoad(cWorld *apWorld);

    void OnResetProperties();

    void UpdatePropSpecific(double adFixedDelta);

    void FadeTo(float afR, float afG, float afB, float afA, float afRadius, float afTime);

    void BeforePropDestruction();

    eLuxFocusCrosshair GetFocusCrosshair(iPhysicsBody *apBody, const cVector3f &avPos);
    tWString GetFocusText();

    void SetFlickerActive(bool abFlickerActive);

    //////////////////////
    //Properties
    cLuxInteractData_Grab *GetGrabData()
    {
        return &mGrabData;
    }

    void SetLit(bool abX, bool abUseEffects);
    bool GetLit()
    {
        return mbLit;
    }

    void SetCanBeLitByPlayer(bool abX)
    {
        mbCanBeLitByPlayer = abX;
    }
    bool GetCanBeLitByPlayer()
    {
        return mbCanBeLitByPlayer;
    }

    bool CanBeIgnitByPlayer();

    //////////////////////
    //Connection callbacks
    void OnConnectionStateChange(iLuxEntity *apEntity, int alState);

    //////////////////////
    //Save data stuff
    iLuxEntity_SaveData *CreateSaveData();
    void SaveToSaveData(iLuxEntity_SaveData* apSaveData);
    void LoadFromSaveData(iLuxEntity_SaveData* apSaveData);
    void SetupSaveData(iLuxEntity_SaveData *apSaveData);

private:
    void SynchronizeFlickering();
    void SetBillboardsVisible(bool abX);
    void SetupLampLightConnection();

    //Vars
    bool mbLit;

    bool mbLightConnectionSetup;

    cLuxLampLightConnection *mpLightConnection1;
    cLuxLampLightConnection *mpLightConnection2;
    tString msConnectionLight;
    float mfConnectionLightAmount;
    bool mbConnectionLightUseOnColor;
    bool mbConnectionLightUseSpec;
    bool mbConnectionLightMultiply;
    tString msConnectionLight2;
    float mfConnectionLight2Amount;
    bool mbConnectionLight2UseOnColor;
    bool mbConnectionLight2UseSpec;
    bool mbSynchronizeFlickering;

    bool mbFlickerActive;

    //Data
    bool mbCanBeLitByPlayer;
    bool mbCanBeGrabbed;

    bool mbCanBeTurnedOff;
    bool mbNeedsTinderbox;

    cLuxInteractData_Grab mGrabData;
};

//----------------------------------------------

class cLuxPropLoader_Lamp : public iLuxPropLoader
{
public:
    cLuxPropLoader_Lamp(const tString& asName);
    virtual ~cLuxPropLoader_Lamp() {}

    iLuxProp *CreateProp(const tString& asName, int alID, cLuxMap *apMap);
    void LoadVariables(iLuxProp *apProp, cXmlElement *apRootElem);
    void LoadInstanceVariables(iLuxProp *apProp, cResourceVarsObject *apInstanceVars);

private:
};

//----------------------------------------------


#endif // LUX_PROP_H
