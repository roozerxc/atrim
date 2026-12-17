#include "LuxProp_Script.h"

#include "LuxMap.h"
#include "LuxMapHandler.h"
#include "LuxScriptTypes.h"

#include "impl/AngelScript/scriptstring.h"
#include <stdio.h>
#include <stdlib.h>

//////////////////////////////////////////////////////////////////////////
// LOADER
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

cLuxPropLoader_Script::cLuxPropLoader_Script(const tString& asName) : iLuxPropLoader(asName)
{
}

//-----------------------------------------------------------------------

iLuxProp *cLuxPropLoader_Script::CreateProp(const tString& asName, int alID, cLuxMap *apMap)
{
    return hplNew(cLuxProp_Script, (asName, alID, apMap) );
}

//-----------------------------------------------------------------------

static eLuxFocusCrosshair ToCrosshair(const tString &asName)
{
    tString sName = cString::ToLowerCase(asName);
    if(sName == "grab")
    {
        return eLuxFocusCrosshair_Grab;
    }
    if(sName == "push")
    {
        return eLuxFocusCrosshair_Push;
    }
    if(sName == "ignite")
    {
        return eLuxFocusCrosshair_Ignite;
    }
    if(sName == "pick")
    {
        return eLuxFocusCrosshair_Pick;
    }
    if(sName == "leveldoor")
    {
        return eLuxFocusCrosshair_LevelDoor;
    }
    if(sName == "note")
    {
        return eLuxFocusCrosshair_Note;
    }
    return eLuxFocusCrosshair_Default;
}

//-----------------------------------------------------------------------

void cLuxPropLoader_Script::LoadVariables(iLuxProp *apProp, cXmlElement *apRootElem)
{
    cLuxProp_Script *pProp = static_cast<cLuxProp_Script *>(apProp);

    pProp->msScriptFile = GetVarString("ScriptFile", "");
    pProp->msScriptClass = GetVarString("ScriptClass", "");
    pProp->mCrosshair = ToCrosshair(GetVarString("InteractCrosshair", "Default"));

    pProp->LoadScript();
}

//-----------------------------------------------------------------------

void cLuxPropLoader_Script::LoadInstanceVariables(iLuxProp *apProp, cResourceVarsObject *apInstanceVars)
{
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// CONSTRUCTORS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

cLuxProp_Script::cLuxProp_Script(const tString &asName, int alID, cLuxMap *apMap) : iLuxProp(asName, alID, apMap, eLuxPropType_Script)
{
    mCrosshair = eLuxFocusCrosshair_Default;

    mpScript = NULL;
    mpScriptObject = NULL;

    mlUpdateHandle = -1;
    mlCanInteractHandle = -1;
    mbHasInteract = false;

    mbScriptInitDone = false;
    mbLoadedFromSave = false;
}

//-----------------------------------------------------------------------

cLuxProp_Script::~cLuxProp_Script()
{
    //The object must go before the script it was created from
    if(mpScriptObject)
    {
        hplDelete(mpScriptObject);
    }
    if(mpScript)
    {
        gpBase->mpEngine->GetResources()->GetScriptManager()->Destroy(mpScript);
    }
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PUBLIC METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

bool cLuxProp_Script::CanInteract(iPhysicsBody *apBody)
{
    if(CanRunScript() == false)
    {
        return false;
    }
    InitScript();

    //Asked every frame while the player looks at the prop
    if(mlCanInteractHandle >= 0)
    {
        cLuxScriptEntityRef self = cLuxScriptEntityRef::FromEntity(this);
        bool bRet = false;
        if(mpScriptObject->RunMethodHandle(mlCanInteractHandle, cScriptArgs().AddObject("cEntity", &self), &bRet))
        {
            return bRet;
        }
    }

    return mbHasInteract;
}

//-----------------------------------------------------------------------

bool cLuxProp_Script::OnInteract(iPhysicsBody *apBody, const cVector3f &avPos)
{
    if(CanRunScript() == false)
    {
        return false;
    }
    InitScript();

    cLuxScriptEntityRef self = cLuxScriptEntityRef::FromEntity(this);
    mpScriptObject->RunMethod("OnInteract", cScriptArgs().AddObject("cEntity", &self));

    return true;
}

//-----------------------------------------------------------------------

void cLuxProp_Script::OnSetupAfterLoad(cWorld *apWorld)
{
}

//-----------------------------------------------------------------------

void cLuxProp_Script::OnResetProperties()
{
}

//-----------------------------------------------------------------------

void cLuxProp_Script::UpdatePropSpecific(double adFixedDelta)
{
    if(CanRunScript() == false)
    {
        return;
    }
    InitScript();

    if(mlUpdateHandle >= 0)
    {
        cLuxScriptEntityRef self = cLuxScriptEntityRef::FromEntity(this);
        mpScriptObject->RunMethodHandle(mlUpdateHandle,
                                        cScriptArgs().AddObject("cEntity", &self).AddFloat((float)adFixedDelta));
    }
}

//-----------------------------------------------------------------------

void cLuxProp_Script::ImplementedOnSetActive(bool abX)
{
    //Also called while the map loads, before the script may run
    if(CanRunScript() == false)
    {
        return;
    }
    InitScript();

    cLuxScriptEntityRef self = cLuxScriptEntityRef::FromEntity(this);
    mpScriptObject->RunMethod("OnSetActive", cScriptArgs().AddObject("cEntity", &self).AddBool(abX));
}

//-----------------------------------------------------------------------

void cLuxProp_Script::BeforePropDestruction()
{
    //Only when destroyed in game, not when the map is unloaded
    if(CanRunScript() == false || mbScriptInitDone == false)
    {
        return;
    }

    cLuxScriptEntityRef self = cLuxScriptEntityRef::FromEntity(this);
    mpScriptObject->RunMethod("OnDestroy", cScriptArgs().AddObject("cEntity", &self));
}

//-----------------------------------------------------------------------

void cLuxProp_Script::OnDamage(float afAmount, int alStrength)
{
    if(CanRunScript() == false)
    {
        return;
    }
    InitScript();

    cLuxScriptEntityRef self = cLuxScriptEntityRef::FromEntity(this);
    mpScriptObject->RunMethod("OnDamage", cScriptArgs().AddObject("cEntity", &self).AddFloat(afAmount).AddInt(alStrength));
}

//-----------------------------------------------------------------------

eLuxFocusCrosshair cLuxProp_Script::GetFocusCrosshair(iPhysicsBody *apBody, const cVector3f &avPos)
{
    return mCrosshair;
}

//-----------------------------------------------------------------------

float cLuxProp_Script::DrawDebug(cGuiSet *apSet, iFontData *apFont, float afStartY)
{
    apSet->DrawFont(apFont, cVector3f(5, afStartY, 10), 13, cColor(1, 1), _W("ScriptProp '%ls': %ls in '%ls' Init: %d"),
                    cString::To16Char(msName).c_str(), cString::To16Char(msScriptClass).c_str(),
                    cString::To16Char(msScriptFile).c_str(), mbScriptInitDone);
    afStartY += 14;

    return afStartY;
}

//-----------------------------------------------------------------------

void cLuxProp_Script::OnConnectionStateChange(iLuxEntity *apEntity, int alState)
{
    if(CanRunScript() == false)
    {
        return;
    }
    InitScript();

    cLuxScriptEntityRef self = cLuxScriptEntityRef::FromEntity(this);
    cLuxScriptEntityRef sender = cLuxScriptEntityRef::FromEntity(apEntity);
    mpScriptObject->RunMethod("OnConnectionStateChange",
                              cScriptArgs().AddObject("cEntity", &self).AddObject("cEntity", &sender).AddInt(alState));
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PRIVATE METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

void cLuxProp_Script::LoadScript()
{
    if(msScriptFile == "" || msScriptClass == "")
    {
        Error("ScriptProp '%s' needs both ScriptFile and ScriptClass set in its entity file!\n", msName.c_str());
        return;
    }

    mpScript = gpBase->mpEngine->GetResources()->GetScriptManager()->CreateScript(msScriptFile);
    if(mpScript == NULL)
    {
        Error("ScriptProp '%s' couldn't load script '%s'!\n", msName.c_str(), msScriptFile.c_str());
        return;
    }

    mpScriptObject = mpScript->CreateObject(msScriptClass);
    if(mpScriptObject == NULL)
    {
        return;
    }

    //Look up the hooks once. The values given here only set the argument types.
    cLuxScriptEntityRef self;
    mlUpdateHandle = mpScriptObject->GetMethodHandle("OnUpdate", cScriptArgs().AddObject("cEntity", &self).AddFloat(0));
    mlCanInteractHandle = mpScriptObject->GetMethodHandle("CanInteract", cScriptArgs().AddObject("cEntity", &self));
    mbHasInteract = mpScriptObject->HasMethod("OnInteract");
}

//-----------------------------------------------------------------------

bool cLuxProp_Script::CanRunScript()
{
    //cEntity references only work in the current map, so the script only runs there
    return mpScriptObject && mpMap && mpMap == gpBase->mpMapHandler->GetCurrentMap();
}

//-----------------------------------------------------------------------

void cLuxProp_Script::InitScript()
{
    if(mbScriptInitDone)
    {
        return;
    }

    //Set first, so a hook run from OnInit does not run it again
    mbScriptInitDone = true;

    cLuxScriptEntityRef self = cLuxScriptEntityRef::FromEntity(this);
    if(mbLoadedFromSave)
    {
        mpScriptObject->RunMethod("OnLoad", cScriptArgs().AddObject("cEntity", &self));
    }
    else
    {
        mpScriptObject->RunMethod("OnInit", cScriptArgs().AddObject("cEntity", &self));
    }
}

//-----------------------------------------------------------------------

//Saved values carry their type, so a variable that changed type in the script is skipped
static tString EncodeScriptVar(const tString &asType, void *apAddress)
{
    char sBuff[128];

    if(asType == "int")
    {
        snprintf(sBuff, sizeof(sBuff), "%d", *static_cast<int*>(apAddress));
    }
    else if(asType == "uint")
    {
        snprintf(sBuff, sizeof(sBuff), "%u", *static_cast<unsigned int*>(apAddress));
    }
    else if(asType == "float")
    {
        snprintf(sBuff, sizeof(sBuff), "%.9g", *static_cast<float*>(apAddress));
    }
    else if(asType == "double")
    {
        snprintf(sBuff, sizeof(sBuff), "%.17g", *static_cast<double*>(apAddress));
    }
    else if(asType == "bool")
    {
        snprintf(sBuff, sizeof(sBuff), "%d", *static_cast<bool*>(apAddress) ? 1 : 0);
    }
    else if(asType == "string")
    {
        return asType + ":" + static_cast<CScriptString*>(apAddress)->buffer;
    }
    else if(asType == "cVector3f")
    {
        const cVector3f *pVec = static_cast<cVector3f*>(apAddress);
        snprintf(sBuff, sizeof(sBuff), "%.9g %.9g %.9g", pVec->x, pVec->y, pVec->z);
    }
    else if(asType == "cEntity")
    {
        snprintf(sBuff, sizeof(sBuff), "%d", static_cast<cLuxScriptEntityRef*>(apAddress)->mlID);
    }
    else
    {
        return "";
    }

    return asType + ":" + sBuff;
}

//-----------------------------------------------------------------------

static void DecodeScriptVar(const tString &asType, const tString &asValue, void *apAddress, cLuxMap *apMap)
{
    const char *pVal = asValue.c_str();

    if(asType == "int")
    {
        *static_cast<int*>(apAddress) = (int)strtol(pVal, NULL, 10);
    }
    else if(asType == "uint")
    {
        *static_cast<unsigned int*>(apAddress) = (unsigned int)strtoul(pVal, NULL, 10);
    }
    else if(asType == "float")
    {
        *static_cast<float*>(apAddress) = (float)strtod(pVal, NULL);
    }
    else if(asType == "double")
    {
        *static_cast<double*>(apAddress) = strtod(pVal, NULL);
    }
    else if(asType == "bool")
    {
        *static_cast<bool*>(apAddress) = strtol(pVal, NULL, 10) != 0;
    }
    else if(asType == "string")
    {
        static_cast<CScriptString*>(apAddress)->buffer = asValue;
    }
    else if(asType == "cVector3f")
    {
        cVector3f vVec(0);
        sscanf(pVal, "%f %f %f", &vVec.x, &vVec.y, &vVec.z);
        *static_cast<cVector3f*>(apAddress) = vVec;
    }
    else if(asType == "cEntity")
    {
        cLuxScriptEntityRef *pRef = static_cast<cLuxScriptEntityRef*>(apAddress);
        pRef->mlID = (int)strtol(pVal, NULL, 10);
        pRef->mlMapInstance = pRef->mlID >= 0 ? apMap->GetInstanceNum() : -1;
    }
}

//-----------------------------------------------------------------------

void cLuxProp_Script::SaveScriptVars(cContainerVec<cLuxScriptVar> &avVars)
{
    if(mpScriptObject == NULL)
    {
        return;
    }

    for(int i = 0; i < mpScriptObject->GetVarNum(); ++i)
    {
        void *pAddress = mpScriptObject->GetVarAddress(i);
        if(pAddress == NULL)
        {
            continue;
        }

        tString sVal = EncodeScriptVar(mpScriptObject->GetVarTypeName(i), pAddress);
        if(sVal == "")
        {
            continue;
        }

        cLuxScriptVar var(mpScriptObject->GetVarName(i));
        var.msVal = sVal;
        avVars.Add(var);
    }
}

//-----------------------------------------------------------------------

void cLuxProp_Script::LoadScriptVars(cContainerVec<cLuxScriptVar> &avVars)
{
    if(mpScriptObject == NULL)
    {
        return;
    }

    cContainerVecIterator<cLuxScriptVar> it = avVars.GetIterator();
    while(it.HasNext())
    {
        cLuxScriptVar &var = it.Next();

        size_t lSep = var.msVal.find(':');
        if(lSep == tString::npos)
        {
            continue;
        }
        tString sType = var.msVal.substr(0, lSep);
        tString sValue = var.msVal.substr(lSep + 1);

        for(int i = 0; i < mpScriptObject->GetVarNum(); ++i)
        {
            if(mpScriptObject->GetVarName(i) != var.msName || mpScriptObject->GetVarTypeName(i) != sType)
            {
                continue;
            }

            void *pAddress = mpScriptObject->GetVarAddress(i);
            if(pAddress)
            {
                DecodeScriptVar(sType, sValue, pAddress, mpMap);
            }
            break;
        }
    }
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// SAVE DATA STUFF
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

kBeginSerialize(cLuxProp_Script_SaveData, iLuxProp_SaveData)
kSerializeVar(mbScriptInitDone, eSerializeType_Bool)
kSerializeClassContainer(mvScriptVars, cLuxScriptVar, eSerializeType_Class)
kEndSerialize()

//-----------------------------------------------------------------------

iLuxEntity_SaveData *cLuxProp_Script::CreateSaveData()
{
    return hplNew(cLuxProp_Script_SaveData, ());
}

//-----------------------------------------------------------------------

void cLuxProp_Script::SaveToSaveData(iLuxEntity_SaveData* apSaveData)
{
    //////////////////
    //Init
    super_class::SaveToSaveData(apSaveData);
    cLuxProp_Script_SaveData *pData = static_cast<cLuxProp_Script_SaveData *>(apSaveData);

    //////////////////
    //Set variables
    kCopyToVar(pData, mbScriptInitDone);
    SaveScriptVars(pData->mvScriptVars);
}

//-----------------------------------------------------------------------

void cLuxProp_Script::LoadFromSaveData(iLuxEntity_SaveData* apSaveData)
{
    //////////////////
    //Init
    super_class::LoadFromSaveData(apSaveData);
    cLuxProp_Script_SaveData *pData = static_cast<cLuxProp_Script_SaveData *>(apSaveData);

    //////////////////
    //Set variables
    LoadScriptVars(pData->mvScriptVars);

    //A prop saved before its script started gets OnInit, the others OnLoad
    mbLoadedFromSave = pData->mbScriptInitDone;
    mbScriptInitDone = false;
}

//-----------------------------------------------------------------------

void cLuxProp_Script::SetupSaveData(iLuxEntity_SaveData *apSaveData)
{
    super_class::SetupSaveData(apSaveData);
}

//-----------------------------------------------------------------------
