#ifndef LUX_PROP_SCRIPT_H
#define LUX_PROP_SCRIPT_H

//----------------------------------------------

#include "LuxProp.h"

//----------------------------------------------

class cLuxProp_Script_SaveData : public iLuxProp_SaveData
{
    kSerializableClassInit(cLuxProp_Script_SaveData)
public:
    bool mbScriptInitDone;
    cContainerVec<cLuxScriptVar> mvScriptVars;
};

//----------------------------------------------

/**
 * A prop whose behaviour is a class in an hps file, named by the ScriptFile and ScriptClass
 * variables of the entity. The class gets these methods called when it has them, all optional:
 *
 *   void OnInit(const cEntity &in aEntity)                 first update or event after the map loads
 *   void OnLoad(const cEntity &in aEntity)                 instead of OnInit after loading a save
 *   void OnUpdate(const cEntity &in aEntity, float afTimeStep)   every logic step while active
 *   bool CanInteract(const cEntity &in aEntity)            default: true if OnInteract exists
 *   void OnInteract(const cEntity &in aEntity)
 *   void OnSetActive(const cEntity &in aEntity, bool abActive)
 *   void OnConnectionStateChange(const cEntity &in aEntity, const cEntity &in aSender, int alState)
 *   void OnDamage(const cEntity &in aEntity, float afAmount, int alStrength)
 *   void OnDestroy(const cEntity &in aEntity)
 *
 * Members of type int, uint, float, double, bool, string, cVector3f and cEntity are saved.
 */
class cLuxProp_Script : public iLuxProp
{
    typedef iLuxProp super_class;
    friend class cLuxPropLoader_Script;
public:
    cLuxProp_Script(const tString &asName, int alID, cLuxMap *apMap);
    virtual ~cLuxProp_Script();

    //////////////////////
    //General
    bool CanInteract(iPhysicsBody *apBody);
    bool OnInteract(iPhysicsBody *apBody, const cVector3f &avPos);

    void OnSetupAfterLoad(cWorld *apWorld);

    void OnResetProperties();

    void UpdatePropSpecific(double adFixedDelta);

    void ImplementedOnSetActive(bool abX);

    void BeforePropDestruction();

    void OnDamage(float afAmount, int alStrength);

    eLuxFocusCrosshair GetFocusCrosshair(iPhysicsBody *apBody, const cVector3f &avPos);

    float DrawDebug(cGuiSet *apSet, iFontData *apFont, float afStartY);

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
    void LoadScript();
    bool CanRunScript();
    void InitScript();

    void SaveScriptVars(cContainerVec<cLuxScriptVar> &avVars);
    void LoadScriptVars(cContainerVec<cLuxScriptVar> &avVars);

    //Vars
    tString msScriptFile;
    tString msScriptClass;
    eLuxFocusCrosshair mCrosshair;

    iScript *mpScript;
    iScriptObject *mpScriptObject;

    int mlUpdateHandle;
    int mlCanInteractHandle;
    bool mbHasInteract;

    bool mbScriptInitDone;
    bool mbLoadedFromSave;
};

//----------------------------------------------

class cLuxPropLoader_Script : public iLuxPropLoader
{
public:
    cLuxPropLoader_Script(const tString& asName);
    virtual ~cLuxPropLoader_Script() {}

    iLuxProp *CreateProp(const tString& asName, int alID, cLuxMap *apMap);
    void LoadVariables(iLuxProp *apProp, cXmlElement *apRootElem);
    void LoadInstanceVariables(iLuxProp *apProp, cResourceVarsObject *apInstanceVars);

private:
};

//----------------------------------------------


#endif // LUX_PROP_SCRIPT_H
