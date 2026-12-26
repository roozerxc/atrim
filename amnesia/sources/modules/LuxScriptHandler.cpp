#include "LuxScriptHandler.h"
#include "LuxScriptTypes.h"

#include "LuxMap.h"
#include "LuxMapHelper.h"
#include "LuxArea_Rope.h"
#include "LuxPlayer.h"
#include "LuxPlayerHelpers.h"
#include "LuxMapHandler.h"
#include "LuxInputHandler.h"
#include "LuxInventory.h"
#include "LuxMoveState_Normal.h"
#include "LuxSaveHandler.h"
#include "LuxSavedGameTypes.h"
#include "LuxPlayerState.h"
#include "LuxMusicHandler.h"
#include "LuxDebugHandler.h"
#include "LuxJournal.h"
#include "LuxEffectHandler.h"
#include "LuxHelpFuncs.h"
#include "LuxMessageHandler.h"
#include "LuxCompletionCountHandler.h"
#include "LuxGlobalDataHandler.h"
#include "LuxHintHandler.h"
#include "LuxProgressLogHandler.h"
#include "LuxLoadScreenHandler.h"
#include "LuxInsanityHandler.h"
#include "LuxCredits.h"
#include "LuxProp_PhoneBox.h"
#include "LuxPlayerHands.h"
#include "LuxHandObject_LightSource.h"

#include "LuxProp_Object.h"
#include "LuxProp_SwingDoor.h"
#include "LuxProp_Lamp.h"
#include "LuxProp_Lever.h"
#include "LuxProp_Wheel.h"
#include "LuxProp_MoveObject.h"
#include "LuxProp_Item.h"
#include "LuxProp_LevelDoor.h"
#include "LuxProp_Button.h"
#include "LuxProp_NPC.h"
#include "LuxProp_MultiSlider.h"
#include "LuxEnemy_ManPig.h"

#include "LuxArea_Sticky.h"
#include "LuxArea.h"

#include "LuxEnemy.h"
#include "LuxEnemyPathfinder.h"
#include "LuxItemType.h"

#include "LuxInteractConnections.h"

//////////////////////////////////////////////////////////////////////////
// CONSTRUCTORS
//////////////////////////////////////////////////////////////////////////

int cLuxScriptHandler::mlRopeIdCount = 0;


string gsScriptNull = "";

//-----------------------------------------------------------------------

cLuxScriptHandler::cLuxScriptHandler() : iLuxUpdateable("LuxScriptHandler")
{
    mpLowLevelSystem = gpBase->mpEngine->GetSystem()->GetLowLevel();


    InitScriptFunctions();
}

//-----------------------------------------------------------------------

cLuxScriptHandler::~cLuxScriptHandler()
{
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PUBLIC METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

void cLuxScriptHandler::OnStart()
{

}

//-----------------------------------------------------------------------

void cLuxScriptHandler::Reset()
{

}

//-----------------------------------------------------------------------

void cLuxScriptHandler::Update(double adFixedDelta)
{
    //The map's OnUpdate callback is run from cLuxMap::Update. This is a global module, so it
    //is updated in every container (main menu, inventory, journal, load screen) and would run
    //OnUpdate while the game is paused, and a second time per step during play.
}

//-----------------------------------------------------------------------


void cLuxScriptHandler::OnDraw(double adFrameTime)
{

}


//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PRIVATE METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------



//-----------------------------------------------------------------------


//////////////////////////////////////////////////////////////////////////
// SCRIPT FUNCTION HELPERS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

void cLuxScriptHandler::AddFunc(const tString& asFunc, void *apFuncPtr)
{
    mpLowLevelSystem->AddScriptFunc(asFunc, apFuncPtr);
}

//-----------------------------------------------------------------------

static iLuxArea *ToArea(iLuxEntity *apEntity)
{
    return static_cast<iLuxArea *>(apEntity);
}

static cLuxArea_Sticky *ToStickyArea(iLuxEntity *apEntity)
{
    return static_cast<cLuxArea_Sticky *>(apEntity);
}

static iLuxProp *ToProp(iLuxEntity *apEntity)
{
    return static_cast<iLuxProp *>(apEntity);
}

static cLuxProp_Object *ToObject(iLuxEntity *apEntity)
{
    return static_cast<cLuxProp_Object *>(apEntity);
}

static cLuxProp_Lamp *ToLamp(iLuxEntity *apEntity)
{
    return static_cast<cLuxProp_Lamp *>(apEntity);
}
static cLuxProp_SwingDoor *ToSwingDoor(iLuxEntity *apEntity)
{
    return static_cast<cLuxProp_SwingDoor *>(apEntity);
}
static cLuxProp_Lever *ToLever(iLuxEntity *apEntity)
{
    return static_cast<cLuxProp_Lever *>(apEntity);
}
static cLuxProp_Wheel *ToWheel(iLuxEntity *apEntity)
{
    return static_cast<cLuxProp_Wheel *>(apEntity);
}
static cLuxProp_MoveObject *ToMoveObject(iLuxEntity *apEntity)
{
    return static_cast<cLuxProp_MoveObject *>(apEntity);
}
static iLuxEnemy *ToEnemy(iLuxEntity *apEntity)
{
    return static_cast<iLuxEnemy *>(apEntity);
}
static cLuxEnemy_ManPig *ToManPig(iLuxEntity *apEntity)
{
    return static_cast<cLuxEnemy_ManPig *>(apEntity);
}
static cLuxProp_LevelDoor *ToLevelDoor(iLuxEntity *apEntity)
{
    return static_cast<cLuxProp_LevelDoor *>(apEntity);
}
static cLuxProp_Button *ToButton(iLuxEntity *apEntity)
{
    return static_cast<cLuxProp_Button *>(apEntity);
}

static cLuxProp_NPC *ToNPC(iLuxEntity *apEntity)
{
    return static_cast<cLuxProp_NPC *>(apEntity);
}

static cLuxProp_MultiSlider *ToMultiSlider(iLuxEntity *apEntity)
{
    return static_cast<cLuxProp_MultiSlider *>(apEntity);
}


//-----------------------------------------------------------------------

bool cLuxScriptHandler::GetEntities(const tString& asName, tLuxEntityList &alstEntities, eLuxEntityType aType, int alSubType)
{
    cLuxMap *pMap = gpBase->mpMapHandler->GetCurrentMap();
    if(pMap == NULL)
    {
        Error("GetEntities(..) failed! No map was set!\n");
        return false;
    }

    ///////////////////
    // Exact match
    if(cString::CountCharsInString(asName, "*") == 0)
    {
        iLuxEntity *pEntity = pMap->GetEntityByName(asName, aType, alSubType);
        if(pEntity == NULL)
        {
            Warning("Entity '%s' with type %d and subtype %d does not exist!\n", asName.c_str(), aType, alSubType);
            return false;
        }

        alstEntities.push_back(pEntity);
    }
    ///////////////////
    // Wild card
    else
    {
        tStringVec vWantedStrings;
        tString sSepp = "*";
        cString::GetStringVec(asName, vWantedStrings, &sSepp);

        cLuxEntityIterator it = pMap->GetEntityIterator();
        while(it.HasNext())
        {
            iLuxEntity *pEntity = it.Next();
            if(LuxIsCorrectType(pEntity, aType, alSubType))
            {
                bool bContainsStrings = true;
                int lLastPos = -1;

                //Iterate wanted strings and name make sure they exist and show up in correct order.
                for(size_t i = 0; i < vWantedStrings.size(); ++i)
                {
                    int lPos = cString::GetFirstStringPos(pEntity->GetName(), vWantedStrings[i]);
                    if(lPos <= lLastPos)
                    {
                        bContainsStrings = false;
                        break;
                    }
                }

                if(bContainsStrings)
                {
                    alstEntities.push_back(pEntity);
                }
            }
        }

        if(alstEntities.empty())
        {
            Warning("Could not find any entities with string '%s'\n", asName.c_str());
            return false;
        }
    }

    return true;
}

//-----------------------------------------------------------------------

bool cLuxScriptHandler::GetParticleSystems(const tString& asName,std::list<cParticleSystem*> &alstParticleSystems)
{
    cLuxMap *pMap = gpBase->mpMapHandler->GetCurrentMap();
    if(pMap==NULL)
    {
        Error("GetParticleSystems(..) failed! No map was set!\n");
        return false;
    }

    ///////////////////
    // Exact match
    if(cString::CountCharsInString(asName,"*")==0)
    {
        cParticleSystem *pPS = pMap->GetWorld()->GetParticleSystem(asName);
        if(pPS==NULL)
        {
            Warning("Particle system '%s' does not exist!\n", asName.c_str());
            return false;
        }

        alstParticleSystems.push_back(pPS);
    }
    ///////////////////
    // Wild card
    else
    {
        tStringVec vWantedStrings;
        tString sSepp = "*";
        cString::GetStringVec(asName,vWantedStrings,&sSepp);

        cParticleSystemIterator it = pMap->GetWorld()->GetParticleSystemIterator();
        while(it.HasNext())
        {
            cParticleSystem *pPS = it.Next();
            bool bContainsStrings = true;
            int lLastPos = -1;

            //Iterate wanted strings and name make sure they exist and show up in correct order.
            for(size_t i=0; i<vWantedStrings.size(); ++i)
            {
                int lPos = cString::GetFirstStringPos(pPS->GetName(), vWantedStrings[i]);
                if(lPos <= lLastPos)
                {
                    bContainsStrings = false;
                    break;
                }
            }

            if(bContainsStrings)
            {
                alstParticleSystems.push_back(pPS);
            }
        }

        if(alstParticleSystems.empty())
        {
            Warning("Could not find any particle systems with string '%s'\n", asName.c_str());
            return false;
        }
    }

    return true;
}

//-----------------------------------------------------------------------

iLuxEntity *cLuxScriptHandler::GetEntity(const tString& asName, eLuxEntityType aType, int alSubType)
{
    cLuxMap *pMap = gpBase->mpMapHandler->GetCurrentMap();
    if(pMap == NULL)
    {
        Error("GetEntity(..) failed! No map was set!\n");
        return NULL;
    }


    iLuxEntity *pEntity = pMap->GetEntityByName(asName);
    if(pEntity == NULL)
    {
        Warning("Entity '%s' does not exist!\n", asName.c_str());
        return NULL;
    }

    if(LuxIsCorrectType(pEntity, aType, alSubType) == false)
    {
        Warning("Entity '%s' is not correct type! (%d %d)\n", asName.c_str(), aType, alSubType);
        return NULL;
    }

    return pEntity;
}

//-----------------------------------------------------------------------

iPhysicsBody *cLuxScriptHandler::GetBodyInEntity(iLuxEntity* apEntity, const tString& asName)
{
    if(apEntity == NULL)
    {
        return NULL;
    }
    if(apEntity->GetBodyNum() == 0)
    {
        Error("Entity '%s' contains no bodies!\n", apEntity->GetName().c_str());
        return NULL;
    }

    iPhysicsBody *pBody = NULL;

    if(asName != "" && apEntity->GetBodyNum() > 1)
    {
        for(int i = 0; i < apEntity->GetBodyNum(); ++i)
        {
            tString sBodyName = cString::Sub(apEntity->GetBody(i)->GetName(), (int)apEntity->GetName().size() + 1);
            if(sBodyName == asName)
            {
                pBody = apEntity->GetBody(i);
                break;
            }
        }
    }
    else
    {
        pBody = apEntity->GetBody(0);
    }

    if(pBody == NULL)
    {
        Error("Body '%s' could not be found in entity '%s'!\n", asName.c_str(), apEntity->GetName().c_str());
    }

    return pBody;
}

//-----------------------------------------------------------------------

#define BEGIN_SET_PROPERTY(aType, aSubType)\
    tLuxEntityList lstEntities;\
    if(GetEntities(asName, lstEntities,aType, aSubType)==false) return;\
    for(tLuxEntityListIt it = lstEntities.begin(); it != lstEntities.end(); ++it)\
    {\
    iLuxEntity *pEntity = *it;

#define END_SET_PROPERTY }

#define BEGIN_ITERATE_PARTICLESYSTEM()\
	std::list<cParticleSystem *> lstParticleSystems;\
	if(GetParticleSystems(asName, lstParticleSystems)==false) return;\
	for(std::list<cParticleSystem *>::iterator it = lstParticleSystems.begin(); it != lstParticleSystems.end(); ++it)\
	{\
	cParticleSystem * pParticleSystem = *it;

#define END_ITERATE_PARTICLESYSTEM }

//-----------------------------------------------------------------------

void cLuxScriptHandler::InitScriptFunctions()
{
    //Object types (cEntity...), before any function that could use them
    LuxRegisterScriptTypes(mpLowLevelSystem);

    AddFunc("void Print(string &in asString)", (void *)Print);
    AddFunc("void AddDebugMessage(string &in asString, bool abCheckForDuplicates)", (void *)AddDebugMessage);
    AddFunc("void ProgLog(string &in asLevel, string &in asMessage)", (void *)ProgLog);
    AddFunc("bool ScriptDebugOn()", (void *)ScriptDebugOn);

    AddFunc("float RandFloat(float afMin, float afMax)", (void *)RandFloat);
    AddFunc("int RandInt(int alMin, int alMax)", (void *)RandInt);
    AddFunc("bool StringContains(string &in asString, string &in asSubString)", (void *)StringContains);
    AddFunc("string& StringSub(string &in asString, int alStart, int alCount)", (void *)StringSub);

    AddFunc("void AddTimer(string &in asName, float afTime, string &in asFunction)", (void *)AddTimer);
    AddFunc("void RemoveTimer(string &in asName)", (void *)RemoveTimer);
    AddFunc("float GetTimerTimeLeft(string &in asName)", (void *)GetTimerTimeLeft);

    AddFunc("void SetLocalVarInt(string &in asName, int alVal)", (void *)SetLocalVarInt);
    AddFunc("void SetLocalVarFloat(string &in asName, float afVal)", (void *)SetLocalVarFloat);
    AddFunc("void SetLocalVarString(string &in asName, string &in asVal)", (void *)SetLocalVarString);

    AddFunc("void AddLocalVarInt(string &in asName, int alVal)", (void *)AddLocalVarInt);
    AddFunc("void AddLocalVarFloat(string &in asName, float afVal)", (void *)AddLocalVarFloat);
    AddFunc("void AddLocalVarString(string &in asName, string &in asVal)", (void *)AddLocalVarString);

    AddFunc("int GetLocalVarInt(string &in asName)", (void *)GetLocalVarInt);
    AddFunc("float GetLocalVarFloat(string &in asName)", (void *)GetLocalVarFloat);
    AddFunc("string& GetLocalVarString(string &in asName)", (void *)GetLocalVarString);

    AddFunc("void SetGlobalVarInt(string &in asName, int alVal)", (void *)SetGlobalVarInt);
    AddFunc("void SetGlobalVarFloat(string &in asName, float afVal)", (void *)SetGlobalVarFloat);
    AddFunc("void SetGlobalVarString(string &in asName, string &in asVal)", (void *)SetGlobalVarString);

    AddFunc("void AddGlobalVarInt(string &in asName, int alVal)", (void *)AddGlobalVarInt);
    AddFunc("void AddGlobalVarFloat(string &in asName, float afVal)", (void *)AddGlobalVarFloat);
    AddFunc("void AddGlobalVarString(string &in asName, string &in asVal)", (void *)AddGlobalVarString);

    AddFunc("int GetGlobalVarInt(string &in asName)", (void *)GetGlobalVarInt);
    AddFunc("float GetGlobalVarFloat(string &in asName)", (void *)GetGlobalVarFloat);
    AddFunc("string& GetGlobalVarString(string &in asName)", (void *)GetGlobalVarString);

    AddFunc("void StartCredits(string &in asMusic, bool abLoopMusic, string &in asTextCat, string &in asTextEntry, int alEndNum)", (void *)StartCredits);
    AddFunc("void AddKeyPart(int alKeyPart)", (void *)AddKeyPart);

    AddFunc("void AutoSave()", (void *)AutoSave);
    AddFunc("void CheckPoint(string &in asName,string &in asStartPos ,string &in asCallback, string &in asDeathHintCat, string &in asDeathHintEntry, bool abPlayerDark)", (void *)CheckPoint);
    AddFunc("void CheckPoint(string &in asName,string &in asStartPos ,string &in asCallback, string &in asDeathHintCat, string &in asDeathHintEntry)", (void *)CheckPointLegacy);
    AddFunc("void ReleasePlayerFromLimbo()", (void *)ReleasePlayerFromLimbo);

    AddFunc("void ChangeMap(string &in asMapName, string &in asStartPos, string &in asStartSound, string &in asEndSound)", (void *)ChangeMap);
    AddFunc("void ClearSavedMaps()", (void *)ClearSavedMaps);
    AddFunc("void CreateDataCache()", (void *)CreateDataCache);
    AddFunc("void DestroyDataCache()", (void *)DestroyDataCache);
    AddFunc("void SetMapDisplayNameEntry(string &in asNameEntry)", (void *)SetMapDisplayNameEntry);
    AddFunc("void SetSkyBoxActive(bool abActive)", (void *)SetSkyBoxActive);
    AddFunc("void SetSkyBoxTexture(string &in asTexture)", (void *)SetSkyBoxTexture);
    AddFunc("void SetSkyBoxColor(float afR, float afG, float afB, float afA)", (void *)SetSkyBoxColor);

    AddFunc("void UnlockAchievement(string &in asName)", (void *)UnlockAchievement);

    AddFunc("void SetFogActive(bool abActive)", (void *)SetFogActive);
    AddFunc("void SetFogColor(float afR, float afG, float afB, float afA)", (void *)SetFogColor);
    AddFunc("void SetFogProperties(float afStart, float afEnd, float afFalloffExp, bool abCulling)", (void *)SetFogProperties);
    AddFunc("void SetFogType(int alType)", (void *)SetFogType);
    AddFunc("void SetFogDensity(float afDensity)", (void *)SetFogDensity);
    AddFunc("void SetFogHeight(float afHeight, float afFalloff)", (void *)SetFogHeight);

    AddFunc("void SetupLoadScreen(string &in asTextCat, string &in asTextEntry, int alRandomNum, string &in asImageFile)", (void *)SetupLoadScreen);

    AddFunc("void FadeIn(float afTime)", (void *)FadeIn);
    AddFunc("void FadeOut(float afTime)", (void *)FadeOut);
    AddFunc("void FadeImageTrailTo(float afAmount, float afSpeed)", (void *)FadeImageTrailTo);
    AddFunc("void FadeSepiaColorTo(float afAmount, float afSpeed)", (void *)FadeSepiaColorTo);
    AddFunc("void FadeRadialBlurTo(float afSize, float afSpeed)", (void *)FadeRadialBlurTo);
    AddFunc("void SetRadialBlurStartDist(float afStartDist)", (void *)SetRadialBlurStartDist);

    AddFunc("void StartEffectFlash(float afFadeIn, float afWhite, float afFadeOut)", (void *)StartEffectFlash);
    AddFunc("void StartEffectEmotionFlash(string &in asTextCat, string &in asTextEntry, string &in asSound)", (void *)StartEffectEmotionFlash);

    AddFunc("void SetInDarknessEffectsActive(bool abX)", (void *)SetInDarknessEffectsActive);

    AddFunc("void AddEffectVoice(string &in asVoiceFile, string &in asEffectFile, string &in asTextCat, string &in asTextEntry, bool abUsePosition, string &in asPosEntity, float afMinDistance, float afMaxDistance)", (void *)AddEffectVoice);
    AddFunc("void AddEffectVoice(string &in asVoiceFile, string &in asEffectFile, string &in asTextCat, string &in asTextEntry, bool abUsePosition,  string &in asPosEntity, float afMinDistance, float afMaxDistance, int alPriority, bool abStopInterrupted)",(void *)AddEffectVoiceExt);

    AddFunc("void AddEffectVoice2(string &in asVoiceFile, string &in asEffectFile, string &in asTextCat, string &in asTextEntry, float afTextDelay, string &in asText2Entry, float afText2Delay, bool abUsePosition,  string &in asPosEntity, float afMinDistance, float afMaxDistance)",(void *)AddEffectVoice2);
    AddFunc("void AddEffectVoice3(string &in asVoiceFile, string &in asEffectFile, string &in asTextCat, string &in asTextEntry, float afTextDelay, string &in asText2Entry, float afText2Delay, string &in asText3Entry, float afText3Delay, bool abUsePosition,  string &in asPosEntity, float afMinDistance, float afMaxDistance)",(void *)AddEffectVoice3);
    AddFunc("void AddEffectVoice4(string &in asVoiceFile, string &in asEffectFile, string &in asTextCat, string &in asTextEntry, float afTextDelay, string &in asText2Entry, float afText2Delay, string &in asText3Entry, float afText3Delay, string &in asText4Entry, float afText4Delay, bool abUsePosition, string &in asPosEntity, float afMinDistance, float afMaxDistance)",(void *)AddEffectVoice4);
    AddFunc("void AddEffectVoice5(string &in asVoiceFile, string &in asEffectFile, string &in asTextCat, string &in asTextEntry, float afTextDelay, string &in asText2Entry, float afText2Delay, string &in asText3Entry, float afText3Delay, string &in asText4Entry, float afText4Delay, string &in asText5Entry, float afText5Delay, bool abUsePosition, string &in asPosEntity, float afMinDistance, float afMaxDistance)",(void *)AddEffectVoice5);
    AddFunc("void AddEffectVoice6(string &in asVoiceFile, string &in asEffectFile, string &in asTextCat, string &in asTextEntry, float afTextDelay, string &in asText2Entry, float afText2Delay, string &in asText3Entry, float afText3Delay, string &in asText4Entry, float afText4Delay, string &in asText5Entry, float afText5Delay, string &in asText6Entry, float afText6Delay, bool abUsePosition, string &in asPosEntity, float afMinDistance, float afMaxDistance)",(void *)AddEffectVoice6);
    AddFunc("void AddEffectVoice7(string &in asVoiceFile, string &in asEffectFile, string &in asTextCat, string &in asTextEntry, float afTextDelay, string &in asText2Entry, float afText2Delay, string &in asText3Entry, float afText3Delay, string &in asText4Entry, float afText4Delay, string &in asText5Entry, float afText5Delay, string &in asText6Entry, float afText6Delay, string &in asText7Entry, float afText7Delay, bool abUsePosition, string &in asPosEntity, float afMinDistance, float afMaxDistance)",(void *)AddEffectVoice7);
    AddFunc("void StopAllEffectVoices(float afFadeOutTime)", (void *)StopAllEffectVoices);
    AddFunc("bool GetEffectVoiceActive()", (void *)GetEffectVoiceActive);
    AddFunc("void SetEffectVoiceOverCallback(string &in asFunc)", (void *)SetEffectVoiceOverCallback);
    AddFunc("void StartScreenShake(float afAmount, float afTime, float afFadeInTime,float afFadeOutTime)", (void *)StartScreenShake);
    AddFunc("bool GetFlashbackIsActive()", (void *)GetFlashbackIsActive);

    AddFunc("void ShowScreenImage(string &in asImageName, float afX, float afY, float afScale, bool abUseRelativeCoordinates, float afDuration, float afFadeIn, float afFadeOut)", (void *)ShowScreenImage);
    AddFunc("void HideScreenImageImmediately()", (void *)HideScreenImageImmediately);
    AddFunc("void HideScreenImageWithFade(float afFadeOut)", (void *)HideScreenImageWithFade);

    AddFunc("void SetInsanitySetEnabled(string &in asSet, bool abX)", (void *)SetInsanitySetEnabled);
    AddFunc("void StartRandomInsanityEvent()", (void *)StartRandomInsanityEvent);
    AddFunc("void StartInsanityEvent(string &in asEventName)", (void *)StartInsanityEvent);
    AddFunc("void StopCurrentInsanityEvent()", (void *)StopCurrentInsanityEvent);
    AddFunc("bool InsanityEventIsActive()", (void *)InsanityEventIsActive);

    AddFunc("void StartPlayerSpawnPS(string &in asSPSFile)", (void *)StartPlayerSpawnPS);
    AddFunc("void StopPlayerSpawnPS()", (void *)StopPlayerSpawnPS);

    AddFunc("void PlayGuiSound(string &in asSoundFile, float afVolume)", (void *)PlayGuiSound);

    AddFunc("void SetPlayerActive(bool abActive)", (void *)SetPlayerActive);
    AddFunc("void ChangePlayerStateToNormal()", (void *)ChangePlayerStateToNormal);
    AddFunc("void SetPlayerCrouching(bool abCrouch)", (void *)SetPlayerCrouching);
    AddFunc("void AddPlayerBodyForce(float afX, float afY, float afZ, bool abUseLocalCoords)", (void *)AddPlayerBodyForce);
    AddFunc("void ShowPlayerCrossHairIcons(bool abX)", (void *)ShowPlayerCrossHairIcons);

    AddFunc("void SetPlayerPos(float afX, float afY, float afZ)", (void *)SetPlayerPos);
    AddFunc("float GetPlayerPosX()", (void *)GetPlayerPosX);
    AddFunc("float GetPlayerPosY()", (void *)GetPlayerPosY);
    AddFunc("float GetPlayerPosZ()", (void *)GetPlayerPosZ);

    AddFunc("void SetPlayerSanity(float afSanity)", (void *)SetPlayerSanity);
    AddFunc("void AddPlayerSanity(float afSanity)", (void *)AddPlayerSanity);
    AddFunc("float GetPlayerSanity()", (void *)GetPlayerSanity);

    // A Machine for Pigs
    AddFunc("void SetPlayerInfection(float afInfection)", (void *)SetPlayerInfection);
    AddFunc("void AddPlayerInfection(float afInfection)", (void *)AddPlayerInfection);
    AddFunc("float GetPlayerInfection()", (void *)GetPlayerInfection);
    AddFunc("void SetInfectionFauxMode(bool abFauxMode)", (void *)SetInfectionFauxMode);
    AddFunc("void GiveInfectionDamage(float afAmount, bool abUseEffect)", (void *)GiveInfectionDamage);
    AddFunc("void SetPlayerUsesDragFootsteps(bool abX)", (void *)SetPlayerUsesDragFootsteps);

    AddFunc("void SetPlayerHealth(float afHealth)", (void *)SetPlayerHealth);
    AddFunc("void AddPlayerHealth(float afHealth)", (void *)AddPlayerHealth);
    AddFunc("float GetPlayerHealth()", (void *)GetPlayerHealth);
    AddFunc("void SetPlayerLampOil(float afOil)", (void *)SetPlayerLampOil);
    AddFunc("void AddPlayerLampOil(float afOil)", (void *)AddPlayerLampOil);
    AddFunc("float GetPlayerLampOil()", (void *)GetPlayerLampOil);

    AddFunc("float GetPlayerSpeed()", (void *)GetPlayerSpeed);
    AddFunc("float GetPlayerXSpeed()", (void *)GetPlayerXSpeed);
    AddFunc("float GetPlayerYSpeed()", (void *)GetPlayerYSpeed);
    AddFunc("float GetPlayerZSpeed()", (void *)GetPlayerZSpeed);

    AddFunc("float GetPlayerBodyPitch()", (void *)GetPlayerBodyPitch);
    AddFunc("float GetPlayerBodyYaw()", (void *)GetPlayerBodyYaw);

    AddFunc("float GetPlayerCameraPitch()", (void *)GetPlayerCameraPitch);
    AddFunc("float GetPlayerCameraYaw()", (void *)GetPlayerCameraYaw);

    AddFunc("void MovePlayerForward(float afAmount)", (void *)MovePlayerForward);
    AddFunc("void SetPlayerPermaDeathSound(string &in asSound)", (void *)SetPlayerPermaDeathSound);

    // this should prevent EVERYTHING from draining player sanity, including enemies, darkness, etc.
    AddFunc("void SetGlobalSanityDrainDisabled(bool abX)", (void *)SetGlobalSanityDrainDisabled);

    // this should just fall back to the regular SetSanityDrainDisabled script function.
    AddFunc("void SetPlayerSanityDrainDisabled(bool abX)", (void *)SetSanityDrainDisabled);

    // terror meter sound. Only mutes the sound, the terror value used by the enemy AI is untouched.
    AddFunc("void SetGlobalMuteTerrorSound(bool abX)", (void *)SetGlobalMuteTerrorSound);
    AddFunc("void SetPlayerMuteTerrorSound(bool abX)", (void *)SetGlobalMuteTerrorSound);
    AddFunc("void SetEnemyMuteTerrorSound(string &in asName, bool abX)", (void *)SetEnemyMuteTerrorSound);

    // old behaviors
    AddFunc("void SetEnemySanityDecreaseActive(string &in asName, bool abX)", (void *)SetEnemySanityDecreaseActive);
    AddFunc("void SetSanityDrainDisabled(bool abX)", (void *)SetSanityDrainDisabled);

    AddFunc("void GiveSanityBoost()", (void *)GiveSanityBoost);
    AddFunc("void GiveSanityBoostSmall()", (void *)GiveSanityBoostSmall);
    AddFunc("void GiveSanityDamage(float afAmount, bool abUseEffect)", (void *)GiveSanityDamage);

    AddFunc("void GivePlayerDamage(float afAmount, string &in asType, bool abSpinHead, bool abLethal)", (void *)GivePlayerDamage);
    AddFunc("void FadePlayerFOVMulTo(float afX, float afSpeed)", (void *)FadePlayerFOVMulTo);
    AddFunc("void FadePlayerAspectMulTo(float afX, float afSpeed)", (void *)FadePlayerAspectMulTo);
    AddFunc("void FadePlayerRollTo(float afX, float afSpeedMul, float afMaxSpeed)", (void *)FadePlayerRollTo);
    AddFunc("void FadePlayerPitchTo(float afX, float afSpeedMul, float afMaxSpeed)",(void *)FadePlayerPitchTo);
    AddFunc("void MovePlayerHeadPos(float afX, float afY, float afZ, float afSpeed, float afSlowDownDist)", (void *)MovePlayerHeadPos);

    AddFunc("void StartPlayerLookAt(string &in asEntityName, float afSpeedMul, float afMaxSpeed,string &in asAtTargetCallback)", (void *)StartPlayerLookAt);
    AddFunc("void StopPlayerLookAt()", (void *)StopPlayerLookAt);

    AddFunc("void SetPlayerMoveSpeedMul(float afMul)", (void *)SetPlayerMoveSpeedMul);
    AddFunc("void SetPlayerRunSpeedMul(float afMul)", (void *)SetPlayerRunSpeedMul);
    AddFunc("void SetPlayerLookSpeedMul(float afMul)", (void *)SetPlayerLookSpeedMul);
    AddFunc("void SetPlayerJumpForceMul(float afMul)", (void *)SetPlayerJumpForceMul);
    AddFunc("void SetPlayerJumpDisabled(bool abX)", (void *)SetPlayerJumpDisabled);
    AddFunc("void SetPlayerCrouchDisabled(bool abX)", (void *)SetPlayerCrouchDisabled);
    AddFunc("void SetPlayerFallDamageDisabled(bool abX)", (void *)SetPlayerFallDamageDisabled);

    AddFunc("void TeleportPlayer(string &in asStartPosName)", (void *)TeleportPlayer);
    AddFunc("void SetLanternActive(bool abX, bool abUseEffects)", (void *)SetLanternActive);
    AddFunc("bool GetLanternActive()", (void *)GetLanternActive);
    AddFunc("void SetLanternDisabled(bool abX)", (void *)SetLanternDisabled);
    AddFunc("void SetLanternLitCallback(string &in asCallback)", (void *)SetLanternLitCallback);

    AddFunc("bool GetJournalDisabled()",(void *)GetJournalDisabled);
    AddFunc("void SetJournalDisabled(bool abX)",(void *)SetJournalDisabled);

    AddFunc("void SetLanternFlickerActive(bool abX)",(void *)SetLanternFlickerActive);

    AddFunc("void SetMessage(string &in asTextCategory, string &in asTextEntry, float afTime)", (void *)SetMessage);
    AddFunc("void SetDeathHint(string &in asTextCategory, string &in asTextEntry)", (void *)SetDeathHint);
    AddFunc("void DisableDeathStartSound()", (void *)DisableDeathStartSound);

    AddFunc("void AddNote(string &in asNameAndTextEntry, string &in asImage)", (void *)AddNote);
    AddFunc("int AddDiary(string &in asNameAndTextEntry, string &in asImage)", (void *)AddDiary);
    AddFunc("void AddHint(string &in asNameAndTextEntry, string &in asImage)", (void *)AddHint);
    AddFunc("void RemoveAllHints()", (void *)RemoveAllHints);
    AddFunc("void ReturnOpenJournal(bool abOpenJournal)", (void *)ReturnOpenJournal);

    AddFunc("void StartPhoneRinging(string &in asName)",(void *)StartPhoneRinging);
    AddFunc("void StopPhoneRinging(string &in asName)",(void *)StopPhoneRinging);
    AddFunc("void HangUpPhone(string &in asName)",(void *)HangUpPhone);

    AddFunc("void AddQuest(string &in asName, string &in asNameAndTextEntry)", (void *)AddQuest);
    AddFunc("void CompleteQuest(string &in asName, string &in asNameAndTextEntry)", (void *)CompleteQuest);
    AddFunc("bool QuestIsCompleted(string &in asName)", (void *)QuestIsCompleted);
    AddFunc("bool QuestIsAdded(string &in asName)", (void *)QuestIsAdded);
    AddFunc("void SetNumberOfQuestsInMap(int alNumberOfQuests)", (void *)SetNumberOfQuestsInMap);

    AddFunc("void GiveHint(string &in asName, string &in asMessageCat, string &in asMessageEntry, float afTimeShown)", (void *)GiveHint);
    AddFunc("void RemoveHint(string &in asName)", (void *)RemoveHint);
    AddFunc("void BlockHint(string &in asName)", (void *)BlockHint);
    AddFunc("void UnBlockHint(string &in asName)", (void *)UnBlockHint);

    AddFunc("void ExitInventory()", (void *)ExitInventory);
    AddFunc("void SetInventoryDisabled(bool abX)", (void *)SetInventoryDisabled);
    AddFunc("void SetInventoryMessage(string &in asTextCategory, string &in asTextEntry, float afTime)", (void *)SetInventoryMessage);

    AddFunc("void GiveItem(string &in asName, string &in asType, string &in asSubTypeName, string &in asImageName, float afAmount)", (void *)GiveItem);
    AddFunc("void GiveItemFromFile(string &in asName, string &in asFileName)",(void *)GiveItemFromFile);
    AddFunc("void RemoveItem(string &in asName)", (void *)RemoveItem);
    AddFunc("bool HasItem(string &in asName)", (void *)HasItem);

    AddFunc("void AddCombineCallback(string &in asName, string &in asItemA, string &in asItemB, string &in asFunction, bool abAutoDestroy)", (void *)AddCombineCallback);
    AddFunc("void RemoveCombineCallback(string &in asName)", (void *)RemoveCombineCallback);

    AddFunc("void AddUseItemCallback(string &in asName, string &in asItem, string &in asEntity, string &in asFunction, bool abAutoDestroy)", (void *)AddUseItemCallback);
    AddFunc("void RemoveUseItemCallback(string &in asName)", (void *)RemoveUseItemCallback);

    AddFunc("void PreloadParticleSystem(string &in asPSFile)",(void *)PreloadParticleSystem);
    AddFunc("void PreloadSound(string &in asSoundFile)",(void *)PreloadSound);

    AddFunc("void CreateParticleSystemAtEntity(string &in asPSName, string &in asPSFile, string &in asEntity, bool abSavePS)", (void *)CreateParticleSystemAtEntity);
    AddFunc("void CreateParticleSystemAtEntityExt(    string &in asPSName, string &in asPSFile, string &in asEntity, bool abSavePS, float afR, float afG, float afB, float afA, bool abFadeAtDistance, float afFadeMinEnd, float afFadeMinStart, float afFadeMaxStart, float afFadeMaxEnd)", (void *)CreateParticleSystemAtEntityExt);
    AddFunc("void DestroyParticleSystem(string &in asName)", (void *)DestroyParticleSystem);
    AddFunc("void DestroyParticleSystemInstantly(string &in asName)",(void *)DestroyParticleSystemInstantly);

    AddFunc("void PlaySoundAtEntity(string &in asSoundName, string &in asSoundFile, string &in asEntity, float afFadeSpeed, bool abSaveSound)", (void *)PlaySoundAtEntity);
    AddFunc("void PlaySoundAtPosition(string &in asSoundName, string &in asSoundFile, float afX, float afY, float afZ, float afFadeSpeed, bool abSaveSound)",(void *)PlaySoundAtPosition);

    AddFunc("void FadeInSound(string &in asSoundName, float afFadeTime, bool abPlayStart)",(void *)FadeInSound);
    AddFunc("void StopSound(string &in asSoundName, float afFadeTime)", (void *)StopSound);
    AddFunc("void PlayMusic(string &in asMusicFile, bool abLoop, float afVolume, float afFadeTime, int alPrio, bool abResume)", (void *)PlayMusic);
    AddFunc("void StopMusic(float afFadeTime, int alPrio)", (void *)StopMusic);
    AddFunc("void FadeGlobalSoundVolume(float afDestVolume, float afTime)", (void *)FadeGlobalSoundVolume);
    AddFunc("void FadeGlobalSoundSpeed(float afDestSpeed, float afTime)", (void *)FadeGlobalSoundSpeed);

    AddFunc("void SetLightVisible(string &in asLightName, bool abVisible)", (void *)SetLightVisible);
    AddFunc("void FadeLightTo(string &in asLightName, float afR, float afG, float afB, float afA, float afRadius, float afTime)", (void *)FadeLightTo);
    AddFunc("void SetBoxLightGroundColor(string &in asLightName, float afR, float afG, float afB)", (void *)SetBoxLightGroundColor);
    AddFunc("void SetLightFlickerActive(string &in asLightName, bool abActive)", (void *)SetLightFlickerActive);

    AddFunc("void FadeLampTo(string &in asName, float afR, float afG, float afB, float afA, float afRadius, float afTime)",(void *)FadeLampTo);
    AddFunc("void SetLampFlickerActive(string &in asName, bool abActive)", (void *)SetLampFlickerActive);

    AddFunc("void SetPhysicsAutoDisable(string &in asName, bool abAutoDisable)", (void *)SetPhysicsAutoDisable);

    AddFunc("void SetParticleSystemActive(string &in asName, bool abActive)", (void *)SetParticleSystemActive);

    AddFunc("void SetEntityActive(string &in asName, bool abActive)", (void *)SetEntityActive);
    AddFunc("void SetEntityVisible(string &in asName, bool abVisible)", (void *)SetEntityVisible);
    AddFunc("bool GetEntityExists(string &in asName)", (void *)GetEntityExists);
    AddFunc("bool GetEntityActive(string &in asName)",(void *)GetEntityActive);
    AddFunc("void SetEntityPos(string &in asName, float afX, float afY, float afZ)", (void *)SetEntityPos);
    AddFunc("float GetEntityPosX(string &in asName)", (void *)GetEntityPosX);
    AddFunc("float GetEntityPosY(string &in asName)", (void *)GetEntityPosY);
    AddFunc("float GetEntityPosZ(string &in asName)", (void *)GetEntityPosZ);
    AddFunc("void SetEntityCustomFocusCrossHair(string &in asName, string &in asCrossHair)", (void *)SetEntityCustomFocusCrossHair);
    AddFunc("void CreateEntityAtArea(string &in asEntityName, string &in asEntityFile, string &in asAreaName, bool abFullGameSave, float afPosX, float afPosY, float afPosZ, float afRotX, float afRotY, float afRotZ)",(void *)CreateEntityAtArea);
    AddFunc("void CreateEntityAtArea(string &in asEntityName, string &in asEntityFile, string &in asAreaName, bool abFullGameSave)", (void *)CreateEntityAtAreaLegacy);
    AddFunc("void ReplaceEntity(string &in asName, string &in asBodyName, string &in asNewEntityName, string &in asNewEntityFile, bool abFullGameSave)", (void *)ReplaceEntity);
    AddFunc("void PlaceEntityAtEntity(string &in asName, string &in asTargetEntity, string &in asTargetBodyName, bool abUseRotation)", (void *)PlaceEntityAtEntity);
    AddFunc("void SetEntityPlayerLookAtCallback(string &in asName, string &in asCallback, bool abRemoveWhenLookedAt)", (void *)SetEntityPlayerLookAtCallback);
    AddFunc("void SetEntityPlayerInteractCallback(string &in asName, string &in asCallback, bool abRemoveOnInteraction)", (void *)SetEntityPlayerInteractCallback);
    AddFunc("void SetEntityCallbackFunc(string &in asName, string &in asCallback)", (void *)SetEntityCallbackFunc);
    AddFunc("void SetEntityConnectionStateChangeCallback(string &in asName, string &in asCallback)", (void *)SetEntityConnectionStateChangeCallback);
    AddFunc("void SetEntityInteractionDisabled(string &in asName, bool abDisabled)", (void *)SetEntityInteractionDisabled);
    AddFunc("bool GetEntitiesCollide(string &in asEntityA, string &in asEntityB)", (void *)GetEntitiesCollide);

    AddFunc("void SetPropEffectActive(string &in asName, bool abActive, bool abFadeAndPlaySounds)", (void *)SetPropEffectActive);
    AddFunc("void SetPropActiveAndFade(string &in asName, bool abActive, float afFadeTime)", (void *)SetPropActiveAndFade);
    AddFunc("void SetPropStaticPhysics(string &in asName, bool abX)", (void *)SetPropStaticPhysics);
    AddFunc("bool GetPropIsInteractedWith(string &in asName)", (void *)GetPropIsInteractedWith);
    AddFunc("void RotatePropToSpeed(string &in asName, float afAcc, float afGoalSpeed, float afAxisX, float afAxisY, float afAxisZ, bool abResetSpeed, string &in asOffsetArea)", (void *)RotatePropToSpeed);
    AddFunc("void StopPropMovement(string &in asName)", (void *)StopPropMovement);

    AddFunc("void AttachPropToBone(string &in asChildEntityName, string &in asParentEntityName, string &in asParentBoneName, float fPosX, float fPosY, float fPosZ, float fRotX, float fRotY, float fRotZ)",(void *)AttachPropToBone);
    AddFunc("void DetachPropFromBone(string &in asChildEntityName)",(void *)DetachPropFromBone);

    AddFunc("void AddAttachedPropToProp(string &in asPropName, string &in asAttachName, string &in asAttachFile, float fPosX, float fPosY, float fPosZ, float fRotX, float fRotY, float fRotZ)",(void *)AddAttachedPropToProp);
    AddFunc("void RemoveAttachedPropFromProp(string &in asPropName, string &in asAttachName)",(void *)RemoveAttachedPropFromProp);

    AddFunc("void AttachPropToProp(string &in asPropName, string &in asAttachName, string &in asAttachFile, float fPosX, float fPosY, float fPosZ, float fRotX, float fRotY, float fRotZ)", (void *)AttachPropToProp);

    AddFunc("void SetLampCanBeLitByPlayer(string &in asName, bool abLit)",(void *)SetLampCanBeLitByPlayer);

    AddFunc("void SetLampLit(string &in asName, bool abLit, bool abEffects)", (void *)SetLampLit);
    AddFunc("void SetSwingDoorLocked(string &in asName, bool abLocked, bool abEffects)", (void *)SetSwingDoorLocked);
    AddFunc("void SetSwingDoorClosed(string &in asName, bool abClosed, bool abEffects)", (void *)SetSwingDoorClosed);
    AddFunc("void SetSwingDoorDisableAutoClose(string &in asName, bool abDisableAutoClose)", (void *)SetSwingDoorDisableAutoClose);
    AddFunc("void SetSwingDoorOpenAmount(string &in asName, float afOpenAmount, float afDuration, bool abOpenTowardsMaxAngle)",(void *)SetSwingDoorOpenAmount);
    AddFunc("void SetLevelDoorLocked(string &in asName, bool abLocked)", (void *)SetLevelDoorLocked);
    AddFunc("void SetLevelDoorLockedSound(string &in asName, string &in asSound)", (void *)SetLevelDoorLockedSound);
    AddFunc("void SetLevelDoorLockedText(string &in asName, string &in asTextCat, string &in asTextEntry)", (void *)SetLevelDoorLockedText);
    AddFunc("bool GetSwingDoorLocked(string &in asName)", (void *)GetSwingDoorLocked);
    AddFunc("bool GetSwingDoorClosed(string &in asName)", (void *)GetSwingDoorClosed);
    AddFunc("int GetSwingDoorState(string &in asName)", (void *)GetSwingDoorState);
    AddFunc("void SetPropObjectStuckState(string &in asName, int alState)", (void *)SetPropObjectStuckState);
    AddFunc("void SetWheelAngle(string &in asName, float afAngle, bool abAutoMove)", (void *)SetWheelAngle);
    AddFunc("void SetWheelStuckState(string &in asName, int alState, bool abEffects)", (void *)SetWheelStuckState);
    AddFunc("void SetLeverStuckState(string &in asName, int alState, bool abEffects)", (void *)SetLeverStuckState);
    AddFunc("void SetWheelInteractionDisablesStuck(string &in asName, bool abX)", (void *)SetWheelInteractionDisablesStuck);
    AddFunc("void SetLeverInteractionDisablesStuck(string &in asName, bool abX)", (void *)SetLeverInteractionDisablesStuck);
    AddFunc("int GetLeverState(string &in asName)", (void *)GetLeverState);

    AddFunc("void SetMultiSliderStuckState(string &in asName, int alStuckState, bool abEffects)", (void *)SetMultiSliderStuckState);
    AddFunc("void SetMultiSliderCallback(string &in asName, string &in asCallback)", (void *)SetMultiSliderCallback);

    AddFunc("void SetButtonSwitchedOn(string &in asName, bool abSwitchedOn, bool abEffects)", (void *)SetButtonSwitchedOn);
    AddFunc("void SetButtonCanBeSwitchedOn(string &in asName, bool abCanBeSwitchedOn)",(void *)SetButtonCanBeSwitchedOn);
    AddFunc("void SetButtonCanBeSwitchedOff(string &in asName, bool abCanBeSwitchedOff)",(void *)SetButtonCanBeSwitchedOff);

    AddFunc("void SetAllowStickyAreaAttachment(bool abX)", (void *)SetAllowStickyAreaAttachment);
    AddFunc("void AttachPropToStickyArea(string &in asAreaName, string &in asProp)", (void *)AttachPropToStickyArea);
    AddFunc("void AttachBodyToStickyArea(string &in asAreaName, string &in asBody)", (void *)AttachBodyToStickyArea);
    AddFunc("void DetachFromStickyArea(string &in asAreaName)", (void *)DetachFromStickyArea);
    AddFunc("void SetNPCAwake(string &in asName, bool abAwake, bool abEffects)", (void *)SetNPCAwake);
    AddFunc("void SetNPCFollowPlayer(string &in asName, bool abX)", (void *)SetNPCFollowPlayer);

    AddFunc("void AttachAreaToProp(string &in asAreaName, string &in asProp, int alBody)", (void*)AttachAreaToProp);

    AddFunc("void SetEnemyDisabled(string &in asName, bool abDisabled)", (void *)SetEnemyDisabled);
    AddFunc("void SetEnemyActivationDistance(string &in asName, float afX)",(void *)SetEnemyActivationDistance);
    AddFunc("void SetEnemyIsHallucination(string &in asName, bool abX)", (void *)SetEnemyIsHallucination);
    AddFunc("void FadeEnemyToSmoke(string &in asName, bool abPlaySound)", (void *)FadeEnemyToSmoke);
    AddFunc("void SetEnemyDisableTriggers(string &in asName, bool abX)", (void *)SetEnemyDisableTriggers);
    AddFunc("void SetEnemyRoaming(string &in asName, bool abX)", (void *)SetEnemyRoaming);
    AddFunc("void ShowEnemyPlayerPosition(string &in asName)", (void *)ShowEnemyPlayerPosition);
    AddFunc("void ForceEnemyWaitState(string &in asName)",(void *)ForceEnemyWaitState);
    AddFunc("void AlertEnemyOfPlayerPresence(string &in asName)", (void *)AlertEnemyOfPlayerPresence);
    AddFunc("void AddEnemyPatrolNode(string &in asEnemyName, string &in asNodeName, float afWaitTime, string &in asAnimation, bool abLoopAnimation)",(void *)AddEnemyPatrolNode);
    AddFunc("void AddEnemyPatrolNode(string &in asEnemyName, string &in asNodeName, float afWaitTime, string &in asAnimation)", (void *)AddEnemyPatrolNodeLegacy);
    AddFunc("void ClearEnemyPatrolNodes(string &in asEnemyName)", (void *)ClearEnemyPatrolNodes);
    AddFunc("void PlayEnemyAnimation(string &in asEnemyName, string &in asAnimName, bool abLoop, float afFadeTime)",(void *)PlayEnemyAnimation);
    AddFunc("void TeleportEnemyToNode(string &in asEnemyName, string &in asNodeName, bool abChangeY)", (void *)TeleportEnemyToNode);
    AddFunc("void TeleportEnemyToEntity(string &in asEnemyName, string &in asTargetEntity, string &in asTargetBody, bool abChangeY)", (void *)TeleportEnemyToEntity);
    AddFunc("float GetEnemyPlayerDistance(string &in asEnemyName)",(void *)GetEnemyPlayerDistance);
    AddFunc("bool GetPlayerCanSeeEnemy(string &in asEnemyName)",(void *)GetPlayerCanSeeEnemy);

    AddFunc("void ChangeManPigPose(string&in asName, string&in asPoseType)", (void *)ChangeManPigPose);
    AddFunc("void ChangeEnemyPose(string&in asName, string&in asPoseType)",(void *)ChangeEnemyPose);
    AddFunc("void SetEnemyMoveType(string &in asEnemyName, string &in asMoveType)",(void *)SetEnemyMoveType);
    AddFunc("void SetManPigType(string &in asManPigName, string &in asManPigType)",(void *)SetManPigType);
    AddFunc("void SendEnemyTimeOut(string &in asEnemyName, float afTimeOut)",(void *)SendEnemyTimeOut);
    AddFunc("void StopAnimationAndContinue(string &in asEnemyName, float afTimeOut)",(void *)StopAnimationAndContinue);
    AddFunc("void PlayScriptedAnimation(string &in asEnemyName, string &in asAnimationName, bool abLoopAnimation)",(void *)PlayScriptedAnimation);
    AddFunc("void SetEnemyBlind(string&in asName, bool abX)",(void *)SetEnemyBlind);
    AddFunc("void SetEnemyDeaf(string&in asName, bool abX)",(void *)SetEnemyDeaf);
    AddFunc("void SetEnemyRunning(string &in asName, bool abX)",(void *)SetEnemyRunning);
    AddFunc("void SetTeslaPigFadeDisabled(string&in asName, bool abX)", (void *)SetTeslaPigFadeDisabled);
    AddFunc("void SetTeslaPigSoundDisabled(string&in asName, bool abX)", (void *)SetTeslaPigSoundDisabled);
    AddFunc("void SetTeslaPigEasyEscapeDisabled(string&in asName, bool abX)", (void *)SetTeslaPigEasyEscapeDisabled);
    AddFunc("void ForceTeslaPigSighting(string&in asName)", (void *)ForceTeslaPigSighting);
    AddFunc("int GetEnemyState(string &in asName)",(void *)GetEnemyState);
    AddFunc("string& GetEnemyStateName(string &in asName)", (void *)GetEnemyStateName);

    AddFunc("void SetPropHealth(string &in asName, float afHealth)", (void *)SetPropHealth);
    AddFunc("void AddPropHealth(string &in asName, float afHealth)", (void *)AddPropHealth);
    AddFunc("float GetPropHealth(string &in asName)", (void *)GetPropHealth);
    AddFunc("void ResetProp(string &in asName)", (void *)ResetProp);
    AddFunc("void PlayPropAnimation(string &in asProp, string &in asAnimation, float afFadeTime, bool abLoop, string &in asCallback)", (void *)PlayPropAnimation);
    AddFunc("void StopPropAnimation(string &in asProp)",(void *)StopPropAnimation);
    AddFunc("void PlayCurrentPropAnimation(string &in asProp, float afFadeTime, bool abLoop)",(void *)PlayCurrentAnimation);
    AddFunc("void PauseCurrentPropAnimation(string &in asProp, float afFadeTime)",(void *)PauseCurrentAnimation);
    AddFunc("void SetPropAnimationSpeed(string &in asProp, float afSpeed)",(void *)SetPropAnimationSpeed);
    AddFunc("void SetPropAnimationPosition(string &in asProp, float afPos)",(void *)SetPropAnimationPosition);

    AddFunc("void SetMoveObjectState(string &in asName, float afState)", (void *)SetMoveObjectState);
    AddFunc("void SetMoveObjectStateExt(string &in asName, float afState, float afAcc, float afMaxSpeed, float afSlowdownDist, bool abResetSpeed)", (void *)SetMoveObjectStateExt);

    AddFunc("void AddPropForce(string &in asName, float afX, float afY, float afZ, string &in asCoordSystem)", (void *)AddPropForce);
    AddFunc("void AddPropImpulse(string &in asName, float afX, float afY, float afZ, string &in asCoordSystem)", (void *)AddPropImpulse);
    AddFunc("void AddBodyForce(string &in asName, float afX, float afY, float afZ, string &in asCoordSystem)", (void *)AddBodyForce);
    AddFunc("void AddBodyImpulse(string &in asName, float afX, float afY, float afZ, string &in asCoordSystem)", (void *)AddBodyImpulse);
    AddFunc("void BreakJoint(string &in asName)", (void *)BreakJoint);
    AddFunc("void SetBodyMass(string &in asName, float afMass)", (void *)SetBodyMass);
    AddFunc("float GetBodyMass(string &in asName)", (void *)GetBodyMass);

    AddFunc("void AddEntityCollideCallback(string &in asParentName, string &in asChildName, string &in asFunction, bool abDeleteOnCollide, int alStates)", (void *)AddEntityCollideCallback);
    AddFunc("void RemoveEntityCollideCallback(string &in asParentName, string &in asChildName)", (void *)RemoveEntityCollideCallback);

    AddFunc("void InteractConnectPropWithRope(string &in asName, string &in asLeverName, string &in asPropName, bool abInteractOnly, float afSpeedMul,float afMinSpeed, float afMaxSpeed, bool abInvert, int alStatesUsed)",(void *)InteractConnectPropWithRope);
    AddFunc("void InteractConnectPropWithMoveObject(string &in asName, string &in asPropName, string &in asMoveObjectName, bool abInteractOnly,bool abInvert, int alStatesUsed)", (void *)InteractConnectPropWithMoveObject);
    AddFunc("void ConnectEntities(string &in asName, string &in asMainEntity, string &in asConnectEntity, bool abInvertStateSent, int alStatesUsed, string &in asCallbackFunc)", (void *)ConnectEntities);

    AddFunc("float MathSin(float afX)", (void *)ScriptSin);
    AddFunc("float MathCos(float afX)", (void *)ScriptCos);
    AddFunc("float MathTan(float afX)", (void *)ScriptTan);
    AddFunc("float MathAsin(float afX)", (void *)ScriptAsin);
    AddFunc("float MathAcos(float afX)", (void *)ScriptAcos);
    AddFunc("float MathAtan(float afX)", (void *)ScriptAtan);
    AddFunc("float MathAtan2(float afX, float afY)", (void *)ScriptAtan2);
    AddFunc("float MathSqrt(float afX)", (void *)ScriptSqrt);
    AddFunc("float MathPow(float afBase, float afExp)", (void *)ScriptPow);
    AddFunc("float MathMin(float afA, float afB)", (void *)ScriptMin);
    AddFunc("float MathMax(float afA, float afB)", (void *)ScriptMax);
    AddFunc("float MathClamp(float afX, float afMin, float afMax)", (void *)ScriptClamp);
    AddFunc("float MathAbs(float afX)", (void *)ScriptAbs);

    AddFunc("int StringToInt(string&in asString)", (void *)ScriptStringToInt);
    AddFunc("float StringToFloat(string&in asString)", (void *)ScriptStringToFloat);
    AddFunc("bool StringToBool(string&in asString)", (void *)ScriptStringToBool);

    // Amnesia: Remodded compatibility
    AddFunc("float GetEntityRotationX(string &in asName, int alBody)", (void *)GetEntityRotationX);
    AddFunc("float GetEntityRotationY(string &in asName, int alBody)", (void *)GetEntityRotationY);
    AddFunc("float GetEntityRotationZ(string &in asName, int alBody)", (void *)GetEntityRotationZ);
    AddFunc("void SetEntityRotation(string &in asName, float afRotX, float afRotY, float afRotZ, int alBody)", (void *)SetEntityRotation);
    AddFunc("void SetEntityRotationAndPosition(string &in asName, float afRotX, float afRotY, float afRotZ, float afPosX, float afPosY, float afPosZ, int alBody)", (void *)SetEntityRotationAndPosition);
    AddFunc("float GetBonePosX(string &in asEntity, string &in asBone)", (void *)GetBonePosX);
    AddFunc("float GetBonePosY(string &in asEntity, string &in asBone)", (void *)GetBonePosY);
    AddFunc("float GetBonePosZ(string &in asEntity, string &in asBone)", (void *)GetBonePosZ);
    AddFunc("float GetBoneRotX(string &in asEntity, string &in asBone)", (void *)GetBoneRotX);
    AddFunc("float GetBoneRotY(string &in asEntity, string &in asBone)", (void *)GetBoneRotY);
    AddFunc("float GetBoneRotZ(string &in asEntity, string &in asBone)", (void *)GetBoneRotZ);
    AddFunc("float GetCameraRotationX()", (void *)GetCameraRotationX);
    AddFunc("float GetCameraRotationY()", (void *)GetCameraRotationY);
    AddFunc("float GetCameraRotationZ()", (void *)GetCameraRotationZ);
    AddFunc("float fLerp(float a, float b, float t)", (void *)ScriptLerp);
    AddFunc("bool CheckEntityLineOfSight(string &in asEntity1, string &in asEntity2)", (void *)CheckEntityLineOfSight);
    AddFunc("bool CheckEntityLineOfSight(string &in asEntity1, string &in asEntity2, bool abCheckShadows)", (void *)CheckEntityLineOfSightExt);
    AddFunc("bool CheckIfEnemyDetectsPlayer(string &in asEnemy)", (void *)CheckIfEnemyDetectsPlayer);
    AddFunc("float GetLightLevelAtPos(float afX, float afY, float afZ, float afRadius)", (void *)GetLightLevelAtPos);
    AddFunc("bool GetLampLit(string &in asName)", (void *)GetLampLit);
    AddFunc("bool GetPropAwake(string &in asName)", (void *)GetPropAwake);
    AddFunc("void SetPropAwake(string &in asName, bool abAwake)", (void *)SetPropAwake);
    AddFunc("void DeleteEntity(string &in asName)", (void *)DeleteEntity);
    AddFunc("bool IsHardMode()", (void *)GetHardModeEnabled);
    AddFunc("bool GetHardmodeEnabled()", (void *)GetHardModeEnabled);
    AddFunc("void SetPlayerGravity(float afX, float afY, float afZ)", (void *)SetPlayerGravity);
    AddFunc("void ResetPlayerGravity()", (void *)ResetPlayerGravity);
    AddFunc("void SetWorldGravity(float afX, float afY, float afZ)", (void *)SetWorldGravity);
    AddFunc("void ResetWorldGravity()", (void *)ResetWorldGravity);
    AddFunc("void StartDemoEnd()", (void *)StartDemoEnd);
    AddFunc("void RemoveNote(string &in asNameAndTextEntry)", (void *)RemoveNote);
    AddFunc("void RemoveAllNotes()", (void *)RemoveAllNotes);
    AddFunc("void RemoveDiary(string &in asNameAndTextEntry, int alEntryIdx)", (void *)RemoveDiary);
    AddFunc("void RemoveDiaries(string &in asNameAndTextEntry)", (void *)RemoveDiaries);
    AddFunc("void RemoveAllDiaries()", (void *)RemoveAllDiaries);
    AddFunc("int GetTinderboxes()", (void *)GetTinderboxes);
    AddFunc("void SetTinderboxes(int alAmount)", (void *)SetTinderboxes);
    AddFunc("void AddTinderboxes(int alAmount)", (void *)AddTinderboxes);
    AddFunc("void RemoveTinderboxes(int alAmount)", (void *)RemoveTinderboxes);
    AddFunc("void SetCurrentLantern(string &in asLantern)", (void *)SetCurrentLantern);
    AddFunc("string& GetCurrentLantern()", (void *)GetCurrentLantern);
    AddFunc("void SetLantern(int alLantern)", (void *)SetLantern);
    AddFunc("int GetLantern()", (void *)GetLantern);
    AddFunc("void ForceSave(string &in asName)", (void *)ForceSave);
    AddFunc("void CreateRope(string &in asName, string &in asStartArea, string &in asEndArea, string &in asStartBody, string &in asEndBody, float afMinTotalLength, float afMaxTotalLength, float afSegmentLength, float afDamping, float afStrength, float afStiffness, string &in asMaterial, float afRadius, float afLengthTileAmount, float afLengthTileSize, string &in asSound, float afSoundStartSpeed, float afSoundStopSpeed, bool abAutoMove, float afAutoMoveAcc, float afAutoMoveMaxSpeed)", (void *)CreateRope);
    AddFunc("void SetCurrentHands(string &in asHands)", (void *)SetCurrentHands);
    AddFunc("string& GetCurrentHands()", (void *)GetCurrentHands);
    AddFunc("void SetArm(int alArm)", (void *)SetArm);
    AddFunc("int GetArm()", (void *)GetArm);
    AddFunc("void AttachPlayerCameraToEntity(string &in asEntity)", (void *)AttachPlayerCameraToEntity);
    AddFunc("void DetachPlayerCamera()", (void *)DetachPlayerCamera);
    AddFunc("void GiveItemStack(string &in asName, string &in asType, string &in asSubTypeName, string &in asImageName, float afAmount, int alCount)", (void *)GiveItemStack);
    AddFunc("void RemoveItemStack(string &in asName, int alCount)", (void *)RemoveItemStack);
    AddFunc("void SetLanternDisabledEx(bool abX, bool abForceInactive)", (void *)SetLanternDisabledEx);
    AddFunc("void SetLanternActiveWithCallback(bool abX, bool abUseEffects, string &in asCallback)", (void *)SetLanternActiveWithCallback);
}
//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// SCRIPT FUNCTION ENTITY PROPERTIES
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::Print(string& asString)
{
    //Scripts often leave out the line break, each Print is a line of its own.
    bool bHasLineBreak = asString.empty() == false && asString[asString.size() - 1] == '\n';
    Log(bHasLineBreak ? "%s" : "%s\n", asString.c_str());
}

void __stdcall cLuxScriptHandler::AddDebugMessage(string& asString, bool abCheckForDuplicates)
{
    gpBase->mpDebugHandler->AddMessage(cString::To16Char(asString), abCheckForDuplicates);
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::ProgLog(string& asLevel, string& asMessage)
{
    tString sLowType = cString::ToLowerCase(asLevel);
    eLuxProgressLogLevel level = eLuxProgressLogLevel_Low;
    if(sLowType == "medium")
    {
        level = eLuxProgressLogLevel_Medium;
    }
    if(sLowType == "high")
    {
        level = eLuxProgressLogLevel_High;
    }

    gpBase->mpProgressLogHandler->AddLog(level, asMessage);
}

//-----------------------------------------------------------------------

bool __stdcall cLuxScriptHandler::ScriptDebugOn()
{
    return gpBase->mpDebugHandler->GetScriptDebugOn();
}

//-----------------------------------------------------------------------

float __stdcall cLuxScriptHandler::RandFloat(float afMin, float afMax)
{
    return cMath::RandRectf(afMin, afMax);
}

int __stdcall cLuxScriptHandler::RandInt(int alMin, int alMax)
{
    return cMath::RandRectl(alMin, alMax);
}

//-----------------------------------------------------------------------

bool __stdcall cLuxScriptHandler::StringContains(string& asString, string& asSubString)
{
    return cString::GetFirstStringPos(asString, asSubString) >= 0;
}

//-----------------------------------------------------------------------

string gsGlobalTemp = "";

string &__stdcall cLuxScriptHandler::StringSub(string& asString, int alStart, int alCount)
{
    gsGlobalTemp = cString::Sub(asString, alStart, alCount);
    return gsGlobalTemp;
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::AddTimer(string& asName, float afTime, string& asFunction)
{
    cLuxMap *pMap = gpBase->mpMapHandler->GetCurrentMap();
    if(pMap == NULL)
    {
        return;
    }

    pMap->AddTimer(asName, afTime, asFunction);
}
//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::RemoveTimer(string& asName)
{
    cLuxMap *pMap = gpBase->mpMapHandler->GetCurrentMap();
    if(pMap == NULL)
    {
        return;
    }

    pMap->RemoveTimer(asName);
}

//-----------------------------------------------------------------------

float __stdcall cLuxScriptHandler::GetTimerTimeLeft(string& asName)
{
    cLuxMap *pMap = gpBase->mpMapHandler->GetCurrentMap();
    if(pMap == NULL)
    {
        return 0;
    }

    cLuxEventTimer *pTimer = pMap->GetTimer(asName);
    if(pTimer)
    {
        return pTimer->mfCount;
    }
    else
    {
        return 0;
    }
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetLocalVarInt(string& asName, int alVal)
{
    SetLocalVarString(asName, cString::ToString(alVal));
}

void __stdcall cLuxScriptHandler::SetLocalVarFloat(string& asName, float afVal)
{
    SetLocalVarString(asName, cString::ToString(afVal));
}

void __stdcall cLuxScriptHandler::SetLocalVarString(string& asName, const string& asVal)
{
    cLuxMap *pMap = gpBase->mpMapHandler->GetCurrentMap();
    if(pMap == NULL)
    {
        return;
    }

    cLuxScriptVar* pVar = pMap->GetVar(asName);
    if(pVar == NULL)
    {
        Error("Couldn't find local var '%s'\n", asName.c_str());
        return;
    }
    pVar->msVal = asVal;
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::AddLocalVarInt(string& asName, int alVal)
{
    cLuxMap *pMap = gpBase->mpMapHandler->GetCurrentMap();
    if(pMap == NULL)
    {
        return;
    }

    cLuxScriptVar* pVar = pMap->GetVar(asName);
    if(pVar == NULL)
    {
        Error("Couldn't find local var '%s'\n", asName.c_str());
        return;
    }

    pVar->msVal = cString::ToString(cString::ToInt(pVar->msVal.c_str(), 0) + alVal);
}

void __stdcall cLuxScriptHandler::AddLocalVarFloat(string& asName, float afVal)
{
    cLuxMap *pMap = gpBase->mpMapHandler->GetCurrentMap();
    if(pMap == NULL)
    {
        return;
    }

    cLuxScriptVar* pVar = pMap->GetVar(asName);
    if(pVar == NULL)
    {
        Error("Couldn't find local var '%s'\n", asName.c_str());
        return;
    }

    pVar->msVal = cString::ToString(cString::ToFloat(pVar->msVal.c_str(), 0) + afVal);
}

void __stdcall cLuxScriptHandler::AddLocalVarString(string& asName, string& asVal)
{
    cLuxMap *pMap = gpBase->mpMapHandler->GetCurrentMap();
    if(pMap == NULL)
    {
        return;
    }

    cLuxScriptVar* pVar = pMap->GetVar(asName);
    if(pVar == NULL)
    {
        Error("Couldn't find local var '%s'\n", asName.c_str());
        return;
    }
    pVar->msVal += asVal;
}

//-----------------------------------------------------------------------

int __stdcall cLuxScriptHandler::GetLocalVarInt(string& asName)
{
    string sVal = GetLocalVarString(asName);
    if(sVal == "")
    {
        return 0;
    }

    return cString::ToInt(sVal.c_str(), 0);
}

float __stdcall cLuxScriptHandler::GetLocalVarFloat(string& asName)
{
    string sVal = GetLocalVarString(asName);
    if(sVal == "")
    {
        return 0;
    }

    return cString::ToFloat(sVal.c_str(), 0);
}

string gsGetLocalVarNullString = "";
string &__stdcall cLuxScriptHandler::GetLocalVarString(string& asName)
{
    cLuxMap *pMap = gpBase->mpMapHandler->GetCurrentMap();
    if(pMap == NULL)
    {
        return gsGetLocalVarNullString;
    }

    cLuxScriptVar* pVar = pMap->GetVar(asName);
    if(pVar == NULL)
    {
        Error("Couldn't find local var '%s'\n", asName.c_str());
        return gsScriptNull;
    }
    return pVar->msVal;
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetGlobalVarInt(string& asName, int alVal)
{
    SetGlobalVarString(asName, cString::ToString(alVal));
}

void __stdcall cLuxScriptHandler::SetGlobalVarFloat(string& asName, float afVal)
{
    string t =  cString::ToString(afVal);
    SetGlobalVarString(asName, t);
}

void __stdcall cLuxScriptHandler::SetGlobalVarString(string& asName, const string& asVal)
{
    cLuxScriptVar* pVar = gpBase->mpGlobalDataHandler->GetVar(asName);
    if(pVar == NULL)
    {
        Error("Couldn't find Global var '%s'\n", asName.c_str());
        return;
    }
    pVar->msVal = asVal;
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::AddGlobalVarInt(string& asName, int alVal)
{
    cLuxScriptVar* pVar = gpBase->mpGlobalDataHandler->GetVar(asName);
    if(pVar == NULL)
    {
        Error("Couldn't find Global var '%s'\n", asName.c_str());
        return;
    }

    pVar->msVal = cString::ToString(cString::ToInt(pVar->msVal.c_str(), 0) + alVal);
}

void __stdcall cLuxScriptHandler::AddGlobalVarFloat(string& asName, float afVal)
{
    cLuxScriptVar* pVar = gpBase->mpGlobalDataHandler->GetVar(asName);
    if(pVar == NULL)
    {
        Error("Couldn't find Global var '%s'\n", asName.c_str());
        return;
    }

    pVar->msVal = cString::ToString(cString::ToFloat(pVar->msVal.c_str(), 0) + afVal);
}

void __stdcall cLuxScriptHandler::AddGlobalVarString(string& asName, string& asVal)
{
    cLuxScriptVar* pVar = gpBase->mpGlobalDataHandler->GetVar(asName);
    if(pVar == NULL)
    {
        Error("Couldn't find global var '%s'\n", asName.c_str());
        return;
    }
    pVar->msVal += asVal;
}

//-----------------------------------------------------------------------

int __stdcall cLuxScriptHandler::GetGlobalVarInt(string& asName)
{
    string sVal = GetGlobalVarString(asName);
    if(sVal == "")
    {
        return 0;
    }

    return cString::ToInt(sVal.c_str(), 0);
}

float __stdcall cLuxScriptHandler::GetGlobalVarFloat(string& asName)
{
    string sVal = GetGlobalVarString(asName);
    if(sVal == "")
    {
        return 0;
    }

    return cString::ToFloat(sVal.c_str(), 0);
}

string &__stdcall cLuxScriptHandler::GetGlobalVarString(string& asName)
{
    cLuxScriptVar* pVar = gpBase->mpGlobalDataHandler->GetVar(asName);
    if(pVar == NULL)
    {
        Error("Couldn't find global var '%s'\n", asName.c_str());
        return gsScriptNull;
    }
    return pVar->msVal;
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::StartCredits(string& asMusic, bool abLoopMusic, string& asTextCat, string& asTextEntry, int alEndNum)
{
    gpBase->mpCredits->Setup(asMusic, abLoopMusic, asTextCat, asTextEntry, alEndNum);
    gpBase->mpEngine->GetUpdater()->SetContainer("Credits");
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::AddKeyPart(int alKeyPart)
{
    gpBase->mpCredits->AddKeyPart(alKeyPart);
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::AutoSave()
{
    gpBase->mpSaveHandler->AutoSave();
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::CheckPoint(string& asName,string& asStartPos,string& asCallback, string &asDeathHintCat, string &asDeathHintEntry, bool abKeepPlayerInLimbo)
{
    gpBase->mpMapHandler->GetCurrentMap()->SetCheckPoint(asName, asStartPos, asCallback, abKeepPlayerInLimbo);
    gpBase->mpPlayer->GetHelperDeath()->SetHint(asDeathHintCat, asDeathHintEntry);
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::CheckPointLegacy(string& asName, string& asStartPos, string& asCallback, string &asDeathHintCat, string &asDeathHintEntry)
{
    CheckPoint(asName, asStartPos, asCallback, asDeathHintCat, asDeathHintEntry, false);
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::ReleasePlayerFromLimbo()
{
    gpBase->mpPlayer->ReleasePlayerFromLimbo();
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::ChangeMap(string& asMapName, string& asStartPos, string& asStartSound, string& asEndSound)
{
    gpBase->mpMapHandler->ChangeMap(asMapName, asStartPos, asStartSound, asEndSound);
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::ClearSavedMaps()
{
    gpBase->mpMapHandler->ClearSaveMapCollection();
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::CreateDataCache()
{
    gpBase->mpMapHandler->CreateDataCache();
}

void __stdcall cLuxScriptHandler::DestroyDataCache()
{
    gpBase->mpMapHandler->DestroyDataCache();
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetMapDisplayNameEntry(string& asNameEntry)
{
    cLuxMap *pMap = gpBase->mpMapHandler->GetCurrentMap();
    if(pMap)
    {
        pMap->SetDisplayNameEntry(asNameEntry);
    }
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetSkyBoxActive(bool abActive)
{
    cWorld *pWorld = gpBase->mpMapHandler->GetCurrentMap()->GetWorld();

    pWorld->SetSkyBoxActive(abActive);
}

void __stdcall cLuxScriptHandler::SetSkyBoxTexture(string& asTexture)
{
    cWorld *pWorld = gpBase->mpMapHandler->GetCurrentMap()->GetWorld();

    iTexture *pTexture;
    if(asTexture != "")
    {
        pTexture = gpBase->mpEngine->GetResources()->GetTextureManager()->CreateCubeMap(asTexture, true);
    }
    else
    {
        pTexture = NULL;
    }

    pWorld->SetSkyBox(pTexture, true);
}

void __stdcall cLuxScriptHandler::SetSkyBoxColor(float afR, float afG, float afB, float afA)
{
    cWorld *pWorld = gpBase->mpMapHandler->GetCurrentMap()->GetWorld();

    pWorld->SetSkyBoxColor(cColor(afR, afG, afB, afA));
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetFogActive(bool abActive)
{
    cWorld *pWorld = gpBase->mpMapHandler->GetCurrentMap()->GetWorld();

    pWorld->SetFogActive(abActive);
}

void __stdcall cLuxScriptHandler::SetFogColor(float afR, float afG, float afB, float afA)
{
    cWorld *pWorld = gpBase->mpMapHandler->GetCurrentMap()->GetWorld();

    pWorld->SetFogColor(cColor(afR, afG, afB, afA));
}

void __stdcall cLuxScriptHandler::SetFogProperties(float afStart, float afEnd, float afFalloffExp, bool abCulling)
{
    cWorld *pWorld = gpBase->mpMapHandler->GetCurrentMap()->GetWorld();

    pWorld->SetFogStart(afStart);
    pWorld->SetFogEnd(afEnd);
    pWorld->SetFogFalloffExp(afFalloffExp);
    pWorld->SetFogCulling(abCulling);
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetFogType(int alType)
{
    cLuxMap *pMap = gpBase->mpMapHandler->GetCurrentMap();
    if(pMap == NULL)
    {
        return;
    }
    if(alType < 0 || alType >= eWorldFogType_LastEnum)
    {
        Error("SetFogType: %d is not a fog type (0 = linear, 1 = exponential, 2 = height)\n", alType);
        return;
    }

    pMap->GetWorld()->SetFogType((eWorldFogType)alType);
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetFogDensity(float afDensity)
{
    cLuxMap *pMap = gpBase->mpMapHandler->GetCurrentMap();
    if(pMap == NULL)
    {
        return;
    }

    pMap->GetWorld()->SetFogDensity(cMath::Max(afDensity, 0.0f));
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetFogHeight(float afHeight, float afFalloff)
{
    cLuxMap *pMap = gpBase->mpMapHandler->GetCurrentMap();
    if(pMap == NULL)
    {
        return;
    }

    pMap->GetWorld()->SetFogHeight(afHeight, cMath::Max(afFalloff, 0.0f));
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetupLoadScreen(string &asTextCat, string &asTextEntry, int alRandomNum, string &asImageFile)
{
    gpBase->mpLoadScreenHandler->SetupLoadText(asTextCat, asTextEntry, alRandomNum, asImageFile);
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::FadeIn(float afTime)
{
    gpBase->mpEffectHandler->GetFade()->FadeIn(afTime);
}

void __stdcall cLuxScriptHandler::FadeOut(float afTime)
{
    gpBase->mpEffectHandler->GetFade()->FadeOut(afTime);
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::FadeImageTrailTo(float afAmount, float afSpeed)
{
    //Does nothing. Kept so maps and mods that call it still load. The image trail
    //is gone, motion blur (options menu) is used for the whole game instead.
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::FadeSepiaColorTo(float afAmount, float afSpeed)
{
    gpBase->mpEffectHandler->GetSepiaColor()->FadeTo(afAmount, afSpeed);
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::FadeRadialBlurTo(float afSize, float afSpeed)
{
    gpBase->mpEffectHandler->GetRadialBlur()->FadeTo(afSize, afSpeed);
}

void __stdcall cLuxScriptHandler::SetRadialBlurStartDist(float afStartDist)
{
    gpBase->mpEffectHandler->GetRadialBlur()->SetBlurStartDist(afStartDist);
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::StartEffectFlash(float afFadeIn, float afWhite, float afFadeOut)
{
    gpBase->mpEffectHandler->GetFlash()->Start(afFadeOut, afWhite, afFadeOut);
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::StartEffectEmotionFlash(string &asTextCat, string &asTextEntry, string &asSound)
{
    gpBase->mpEffectHandler->GetEmotionFlash()->Start(asTextCat, asTextEntry, asSound);
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::ShowScreenImage(string & asImageName, float afX, float afY, float afScale, bool abUseRelativeCoordinates, float afDuration, float afFadeIn, float afFadeOut)
{
    gpBase->mpEffectHandler->GetScreenImage()->ShowImage(asImageName, afX, afY, afScale, abUseRelativeCoordinates, afDuration, afFadeIn, afFadeOut);
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::HideScreenImageImmediately()
{
    gpBase->mpEffectHandler->GetScreenImage()->HideImmediately();
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::HideScreenImageWithFade(float afFadeOut)
{
    gpBase->mpEffectHandler->GetScreenImage()->HideWithFade(afFadeOut);
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetInDarknessEffectsActive(bool abX)
{
    gpBase->mpPlayer->GetHelperInDarkness()->SetActive(abX);
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::AddEffectVoice(string& asVoiceFile, string& asEffectFile,
        string& asTextCat, string& asTextEntry, bool abUsePosition,
        string& asPosEntity, float afMinDistance, float afMaxDistance)
{
    cVector3f vPos(0);
    if(abUsePosition)
    {
        iLuxEntity *pEntity = GetEntity(asPosEntity, eLuxEntityType_LastEnum, -1);
        if(pEntity && pEntity->GetBodyNum() > 0)
        {
            vPos = pEntity->GetBody(0)->GetLocalPosition();
        }
    }

    gpBase->mpEffectHandler->GetPlayVoice()->AddVoice(asVoiceFile, asEffectFile, asTextCat, asTextEntry, abUsePosition, vPos, afMinDistance, afMaxDistance);
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::AddEffectVoice2(	string& asVoiceFile, string& asEffectFile,
        string& asTextCat,
        string& asTextEntry, float afTextDelay,
        string& asText2Entry, float afText2Delay,
        bool abUsePosition, string& asPosEntity, float afMinDistance, float afMaxDistance)
{
    cVector3f vPos(0);
    if(abUsePosition)
    {
        iLuxEntity *pEntity = GetEntity(asPosEntity,eLuxEntityType_LastEnum,-1);
        if(pEntity && pEntity->GetBodyNum()>0)
        {
            vPos = pEntity->GetBody(0)->GetLocalPosition();
        }
    }

    gpBase->mpEffectHandler->GetPlayVoice()->AddMultiSubbedVoice(
        asVoiceFile,
        asEffectFile,
        asTextCat,
        asTextEntry, afTextDelay,
        asText2Entry, afText2Delay,
        "", 0,
        "", 0,
        "", 0,
        "", 0,
        "", 0,
        abUsePosition,
        vPos,
        afMinDistance,
        afMaxDistance);
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::AddEffectVoice3(	string& asVoiceFile, string& asEffectFile,
        string& asTextCat,
        string& asTextEntry, float afTextDelay,
        string& asText2Entry, float afText2Delay,
        string& asText3Entry, float afText3Delay,
        bool abUsePosition, string& asPosEntity, float afMinDistance, float afMaxDistance)
{
    cVector3f vPos(0);
    if(abUsePosition)
    {
        iLuxEntity *pEntity = GetEntity(asPosEntity,eLuxEntityType_LastEnum,-1);
        if(pEntity && pEntity->GetBodyNum()>0)
        {
            vPos = pEntity->GetBody(0)->GetLocalPosition();
        }
    }

    gpBase->mpEffectHandler->GetPlayVoice()->AddMultiSubbedVoice(
        asVoiceFile,
        asEffectFile,
        asTextCat,
        asTextEntry, afTextDelay,
        asText2Entry, afText2Delay,
        asText3Entry, afText3Delay,
        "", 0,
        "", 0,
        "", 0,
        "", 0,
        abUsePosition,
        vPos,
        afMinDistance,
        afMaxDistance);
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::AddEffectVoice4(	string& asVoiceFile, string& asEffectFile,
        string& asTextCat,
        string& asTextEntry, float afTextDelay,
        string& asText2Entry, float afText2Delay,
        string& asText3Entry, float afText3Delay,
        string& asText4Entry, float afText4Delay,
        bool abUsePosition, string& asPosEntity, float afMinDistance, float afMaxDistance)
{
    cVector3f vPos(0);
    if(abUsePosition)
    {
        iLuxEntity *pEntity = GetEntity(asPosEntity,eLuxEntityType_LastEnum,-1);
        if(pEntity && pEntity->GetBodyNum()>0)
        {
            vPos = pEntity->GetBody(0)->GetLocalPosition();
        }
    }

    gpBase->mpEffectHandler->GetPlayVoice()->AddMultiSubbedVoice(
        asVoiceFile,
        asEffectFile,
        asTextCat,
        asTextEntry, afTextDelay,
        asText2Entry, afText2Delay,
        asText3Entry, afText3Delay,
        asText4Entry, afText4Delay,
        "", 0,
        "", 0,
        "", 0,
        abUsePosition,
        vPos,
        afMinDistance,
        afMaxDistance);
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::AddEffectVoice5(	string& asVoiceFile, string& asEffectFile,
        string& asTextCat,
        string& asTextEntry, float afTextDelay,
        string& asText2Entry, float afText2Delay,
        string& asText3Entry, float afText3Delay,
        string& asText4Entry, float afText4Delay,
        string& asText5Entry, float afText5Delay,
        bool abUsePosition, string& asPosEntity, float afMinDistance, float afMaxDistance)
{
    cVector3f vPos(0);
    if(abUsePosition)
    {
        iLuxEntity *pEntity = GetEntity(asPosEntity,eLuxEntityType_LastEnum,-1);
        if(pEntity && pEntity->GetBodyNum()>0)
        {
            vPos = pEntity->GetBody(0)->GetLocalPosition();
        }
    }

    gpBase->mpEffectHandler->GetPlayVoice()->AddMultiSubbedVoice(
        asVoiceFile,
        asEffectFile,
        asTextCat,
        asTextEntry, afTextDelay,
        asText2Entry, afText2Delay,
        asText3Entry, afText3Delay,
        asText4Entry, afText4Delay,
        asText5Entry, afText5Delay,
        "", 0,
        "", 0,
        abUsePosition,
        vPos,
        afMinDistance,
        afMaxDistance);
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::AddEffectVoice6(	string& asVoiceFile, string& asEffectFile,
        string& asTextCat,
        string& asTextEntry, float afTextDelay,
        string& asText2Entry, float afText2Delay,
        string& asText3Entry, float afText3Delay,
        string& asText4Entry, float afText4Delay,
        string& asText5Entry, float afText5Delay,
        string& asText6Entry, float afText6Delay,
        bool abUsePosition, string& asPosEntity, float afMinDistance, float afMaxDistance)
{
    cVector3f vPos(0);
    if(abUsePosition)
    {
        iLuxEntity *pEntity = GetEntity(asPosEntity,eLuxEntityType_LastEnum,-1);
        if(pEntity && pEntity->GetBodyNum()>0)
        {
            vPos = pEntity->GetBody(0)->GetLocalPosition();
        }
    }

    gpBase->mpEffectHandler->GetPlayVoice()->AddMultiSubbedVoice(
        asVoiceFile,
        asEffectFile,
        asTextCat,
        asTextEntry, afTextDelay,
        asText2Entry, afText2Delay,
        asText3Entry, afText3Delay,
        asText4Entry, afText4Delay,
        asText5Entry, afText5Delay,
        asText6Entry, afText6Delay,
        "", 0,
        abUsePosition,
        vPos,
        afMinDistance,
        afMaxDistance);
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::AddEffectVoice7(	string& asVoiceFile, string& asEffectFile,
        string& asTextCat,
        string& asTextEntry, float afTextDelay,
        string& asText2Entry, float afText2Delay,
        string& asText3Entry, float afText3Delay,
        string& asText4Entry, float afText4Delay,
        string& asText5Entry, float afText5Delay,
        string& asText6Entry, float afText6Delay,
        string& asText7Entry, float afText7Delay,
        bool abUsePosition, string& asPosEntity, float afMinDistance, float afMaxDistance)
{
    cVector3f vPos(0);
    if(abUsePosition)
    {
        iLuxEntity *pEntity = GetEntity(asPosEntity,eLuxEntityType_LastEnum,-1);
        if(pEntity && pEntity->GetBodyNum()>0)
        {
            vPos = pEntity->GetBody(0)->GetLocalPosition();
        }
    }

    gpBase->mpEffectHandler->GetPlayVoice()->AddMultiSubbedVoice(
        asVoiceFile,
        asEffectFile,
        asTextCat,
        asTextEntry, afTextDelay,
        asText2Entry, afText2Delay,
        asText3Entry, afText3Delay,
        asText4Entry, afText4Delay,
        asText5Entry, afText5Delay,
        asText6Entry, afText6Delay,
        asText7Entry, afText7Delay,
        abUsePosition,
        vPos,
        afMinDistance,
        afMaxDistance);
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::AddEffectVoiceExt(string& asVoiceFile, string& asEffectFile,
        string& asTextCat, string& asTextEntry, bool abUsePosition,
        string& asPosEntity, float afMinDistance, float afMaxDistance, int alPriority, bool abStopInterrupt)
{
    cVector3f vPos(0);
    if(abUsePosition)
    {
        iLuxEntity *pEntity = GetEntity(asPosEntity,eLuxEntityType_LastEnum,-1);
        if(pEntity && pEntity->GetBodyNum()>0)
        {
            vPos = pEntity->GetBody(0)->GetLocalPosition();
        }
    }

    gpBase->mpEffectHandler->GetPlayVoice()->AddVoice(asVoiceFile, asEffectFile, asTextCat, asTextEntry, abUsePosition, vPos, afMinDistance, afMaxDistance, alPriority, abStopInterrupt);
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::StopAllEffectVoices(float afFadeOutTime)
{
    gpBase->mpEffectHandler->GetPlayVoice()->StopVoices(1.0f / afFadeOutTime);
}

//-----------------------------------------------------------------------

bool __stdcall cLuxScriptHandler::GetEffectVoiceActive()
{
    return gpBase->mpEffectHandler->GetPlayVoice()->IsActive();
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::StartPlayerSpawnPS(string& asSPSFile)
{
    gpBase->mpPlayer->GetHelperSpawnPS()->Start(asSPSFile);
}

void __stdcall cLuxScriptHandler::StopPlayerSpawnPS()
{
    gpBase->mpPlayer->GetHelperSpawnPS()->Reset();
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetEffectVoiceOverCallback(string& asFunc)
{
    gpBase->mpEffectHandler->GetPlayVoice()->SetOverCallback(asFunc);
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::StartScreenShake(float afAmount, float afTime, float afFadeInTime, float afFadeOutTime)
{
    gpBase->mpEffectHandler->GetScreenShake()->Start(afAmount, afTime, afFadeInTime, afFadeOutTime);
}

//-----------------------------------------------------------------------

bool __stdcall cLuxScriptHandler::GetFlashbackIsActive()
{
    return gpBase->mpPlayer->GetHelperFlashback()->IsActive();
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetInsanitySetEnabled(string& asSet, bool abX)
{
    if(abX)
    {
        gpBase->mpInsanityHandler->EnableSet(asSet);
    }
    else
    {
        gpBase->mpInsanityHandler->DisableSet(asSet);
    }

}

void __stdcall cLuxScriptHandler::StartRandomInsanityEvent()
{
    gpBase->mpInsanityHandler->StartEvent();
}

void __stdcall cLuxScriptHandler::StartInsanityEvent(string& asEventName)
{
    gpBase->mpInsanityHandler->StartEvent(asEventName);
}

void __stdcall cLuxScriptHandler::StopCurrentInsanityEvent()
{
    gpBase->mpInsanityHandler->StopCurrentEvent();
}

bool __stdcall cLuxScriptHandler::InsanityEventIsActive()
{
    return gpBase->mpInsanityHandler->GetCurrentEvent() >= 0;
}

#pragma optimize("", off)
void __stdcall cLuxScriptHandler::UnlockAchievement(string& asName)
{
    // 0x48, 0x90 - XCHG EAX,EAX
}
#pragma optimize("",on)

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::PlayGuiSound(string& asSoundEntFile, float afVolume)
{
    tString sExt = cString::GetFileExt(asSoundEntFile);

    //Sound entity!
    if(sExt == "" || sExt == "snt")
    {
        gpBase->mpHelpFuncs->PlayGuiSoundData(asSoundEntFile, eSoundEntryType_Gui, afVolume);
    }
    //Normal sound
    else
    {
        cSoundHandler *pSoundHandler = gpBase->mpEngine->GetSound()->GetSoundHandler();
        pSoundHandler->PlayGui(asSoundEntFile, false, afVolume);

    }

}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetPlayerActive(bool abActive)
{
    gpBase->mpPlayer->SetActive(abActive);
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::ChangePlayerStateToNormal()
{
    gpBase->mpPlayer->ChangeState(eLuxPlayerState_Normal);
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetPlayerCrouching(bool abCrouch)
{
    gpBase->mpPlayer->ChangeMoveState(eLuxMoveState_Normal);

    cLuxMoveState_Normal *pState = static_cast<cLuxMoveState_Normal *>(gpBase->mpPlayer->GetMoveStateData(eLuxMoveState_Normal));
    pState->SetCrouch(abCrouch);
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::AddPlayerBodyForce(float afX, float afY, float afZ, bool abUseLocalCoords)
{
    iCharacterBody *pBody = gpBase->mpPlayer->GetCharacterBody();

    cVector3f vForce;
    if(abUseLocalCoords)
    {
        vForce = pBody->GetForward() * afZ + pBody->GetRight() * afY + pBody->GetUp() * afY;
    }
    else
    {
        vForce = cVector3f(afX, afY, afZ);
    }

    pBody->AddForce(vForce);
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::ShowPlayerCrossHairIcons(bool abX)
{
    gpBase->mpPlayer->SetScriptShowFocusIconAndCrossHair(abX);
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetPlayerPos(float afX, float afY, float afZ)
{
    return gpBase->mpPlayer->GetCharacterBody()->SetFeetPosition(cVector3f(afX, afY, afZ));
}

//-----------------------------------------------------------------------

float __stdcall cLuxScriptHandler::GetPlayerPosX()
{
    return gpBase->mpPlayer->GetCharacterBody()->GetFeetPosition().x;
}

//-----------------------------------------------------------------------

float __stdcall cLuxScriptHandler::GetPlayerPosY()
{
    return gpBase->mpPlayer->GetCharacterBody()->GetFeetPosition().y;
}

//-----------------------------------------------------------------------

float __stdcall cLuxScriptHandler::GetPlayerPosZ()
{
    return gpBase->mpPlayer->GetCharacterBody()->GetFeetPosition().z;
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetPlayerSanity(float afSanity)
{
    gpBase->mpPlayer->SetSanity(afSanity);
}

void __stdcall cLuxScriptHandler::AddPlayerSanity(float afSanity)
{
    gpBase->mpPlayer->AddSanity(afSanity);
}

float __stdcall cLuxScriptHandler::GetPlayerSanity()
{
    return gpBase->mpPlayer->GetSanity();
}

void __stdcall cLuxScriptHandler::SetPlayerInfection(float afInfection)
{
    gpBase->mpPlayer->SetInfection(afInfection);
}

void __stdcall cLuxScriptHandler::AddPlayerInfection(float afInfection)
{
    gpBase->mpPlayer->AddInfection(afInfection);
}

float __stdcall cLuxScriptHandler::GetPlayerInfection()
{
    return gpBase->mpPlayer->GetInfection();
}

void __stdcall cLuxScriptHandler::SetInfectionFauxMode(bool abFauxMode)
{
    gpBase->mpPlayer->GetHelperInfection()->SetFauxMode(abFauxMode);
}

void __stdcall cLuxScriptHandler::GiveInfectionDamage(float afAmount, bool abUseEffect)
{
    if(abUseEffect)
    {
        gpBase->mpPlayer->GiveInfectionDamage(afAmount);
    }
    else
    {
        gpBase->mpPlayer->IncreaseInfection(afAmount, false);
    }
}

void __stdcall cLuxScriptHandler::SetPlayerUsesDragFootsteps(bool abX)
{
    gpBase->mpPlayer->SetUsesDragFootsteps(abX);
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetPlayerHealth(float afHealth)
{
    gpBase->mpPlayer->SetHealth(afHealth);
}

void __stdcall cLuxScriptHandler::AddPlayerHealth(float afHealth)
{
    gpBase->mpPlayer->AddHealth(afHealth);
}

float __stdcall cLuxScriptHandler::GetPlayerHealth()
{
    return gpBase->mpPlayer->GetHealth();
}

void __stdcall cLuxScriptHandler::SetPlayerLampOil(float afOil)
{
    gpBase->mpPlayer->SetLampOil(afOil);
}

void __stdcall cLuxScriptHandler::AddPlayerLampOil(float afOil)
{
    gpBase->mpPlayer->AddLampOil(afOil);
}

float __stdcall cLuxScriptHandler::GetPlayerLampOil()
{
    return gpBase->mpPlayer->GetLampOil();
}

//-----------------------------------------------------------------------

float __stdcall cLuxScriptHandler::GetPlayerSpeed()
{
    return gpBase->mpPlayer->GetCharacterBody()->GetVelocity((float)gpBase->mpEngine->GetFixedDelta()).Length();
}

//-----------------------------------------------------------------------

float __stdcall cLuxScriptHandler::GetPlayerXSpeed()
{
    return gpBase->mpPlayer->GetCharacterBody()->GetVelocity((float)gpBase->mpEngine->GetFixedDelta()).x;
}

//-----------------------------------------------------------------------

float __stdcall cLuxScriptHandler::GetPlayerYSpeed()
{
    return gpBase->mpPlayer->GetCharacterBody()->GetVelocity((float)gpBase->mpEngine->GetFixedDelta()).y;
}

//-----------------------------------------------------------------------

float __stdcall cLuxScriptHandler::GetPlayerZSpeed()
{
    return gpBase->mpPlayer->GetCharacterBody()->GetVelocity((float)gpBase->mpEngine->GetFixedDelta()).z;
}

//-----------------------------------------------------------------------

float __stdcall cLuxScriptHandler::GetPlayerBodyPitch()
{
    return gpBase->mpPlayer->GetCharacterBody()->GetPitch();
}

//-----------------------------------------------------------------------

float __stdcall cLuxScriptHandler::GetPlayerBodyYaw()
{
    return gpBase->mpPlayer->GetCharacterBody()->GetYaw();
}

//-----------------------------------------------------------------------

float __stdcall cLuxScriptHandler::GetPlayerCameraPitch()
{
    return gpBase->mpPlayer->GetCamera()->GetPitch();
}

//-----------------------------------------------------------------------

float __stdcall cLuxScriptHandler::GetPlayerCameraYaw()
{
    return gpBase->mpPlayer->GetCamera()->GetYaw();
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::MovePlayerForward(float afAmount)
{
    gpBase->mpPlayer->GetCharacterBody()->Move(eCharDir_Forward, afAmount);
}

void __stdcall cLuxScriptHandler::SetPlayerPermaDeathSound(string& asSound)
{
    gpBase->mpPlayer->SetCurrentPermaDeathSound(asSound);
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetGlobalSanityDrainDisabled(bool abX)
{
    gpBase->mpPlayer->SetGlobalSanityDrainDisabled(abX);
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetGlobalMuteTerrorSound(bool abX)
{
    gpBase->mpPlayer->SetTerrorSoundMuted(abX);
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetEnemyMuteTerrorSound(string& asName, bool abX)
{
    BEGIN_SET_PROPERTY(eLuxEntityType_Enemy, -1)

    iLuxEnemy *pEnemy = ToEnemy(pEntity);
    pEnemy->SetTerrorSoundMuted(abX);

    END_SET_PROPERTY
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetEnemySanityDecreaseActive(string& asName, bool abX)
{
    BEGIN_SET_PROPERTY(eLuxEntityType_Enemy, -1)

    iLuxEnemy *pEnemy = ToEnemy(pEntity);
    pEnemy->SetSanityDecreaseActive(abX);

    END_SET_PROPERTY
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetSanityDrainDisabled(bool abX)
{
    gpBase->mpPlayer->SetSanityDrainDisabled(abX);
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::GiveSanityBoost()
{
    if(gpBase->mpPlayer->GetSanity() < 25.0f)
    {
        gpBase->mpPlayer->AddSanity(100.0f - gpBase->mpPlayer->GetSanity());
    }
    else if(gpBase->mpPlayer->GetSanity() < 50.0f)
    {
        gpBase->mpPlayer->AddSanity(90.0f - gpBase->mpPlayer->GetSanity());
    }
    else if(gpBase->mpPlayer->GetSanity() < 75.0f)
    {
        gpBase->mpPlayer->AddSanity(80.0f - gpBase->mpPlayer->GetSanity());
    }
    else
    {
        gpBase->mpPlayer->AddSanity(5.0f);
    }

}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::GiveSanityBoostSmall()
{
    cLuxPlayer* pPlayer = gpBase->mpPlayer;

    if(pPlayer->GetSanity() < 25.0f)
    {
        pPlayer->AddSanity(20.0f);
    }
    else if(pPlayer->GetSanity() < 50.0f)
    {
        pPlayer->AddSanity(15.0f);
    }
    else if(pPlayer->GetSanity() < 75.0f)
    {
        pPlayer->AddSanity(10.0f);
    }
    else
    {
        pPlayer->AddSanity(5.0f);
    }
}


//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::GiveSanityDamage(float afAmount, bool abUseEffect)
{
    if(gpBase->mpPlayer->GetGlobalSanityDrainDisabled() == false)
    {
        if(abUseEffect)
        {
            gpBase->mpPlayer->GiveSanityDamage(afAmount);
        }
        else
        {
            gpBase->mpPlayer->LowerSanity(afAmount, false);
        }
    }
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::GivePlayerDamage(float afAmount, string& asType, bool abSpinHead, bool abLethal)
{
    tString sLowType = cString::ToLowerCase(asType);
    eLuxDamageType type = eLuxDamageType_BloodSplat;
    if(sLowType == "claws")
    {
        type = eLuxDamageType_Claws;
    }
    if(sLowType == "slash")
    {
        type = eLuxDamageType_Slash;
    }

    gpBase->mpPlayer->GiveDamage(afAmount, 1, type, abSpinHead, abLethal);
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::FadePlayerFOVMulTo(float afX, float afSpeed)
{
    gpBase->mpPlayer->FadeFOVMulTo(afX, afSpeed);
}

void __stdcall cLuxScriptHandler::FadePlayerAspectMulTo(float afX, float afSpeed)
{
    gpBase->mpPlayer->FadeAspectMulTo(afX, afSpeed);
}

void __stdcall cLuxScriptHandler::FadePlayerRollTo(float afX, float afSpeedMul, float afMaxSpeed)
{
    gpBase->mpPlayer->FadeRollTo(cMath::ToRad(afX), afSpeedMul, cMath::ToRad(afMaxSpeed));
}

void __stdcall cLuxScriptHandler::FadePlayerPitchTo(float afX, float afSpeedMul, float afMaxSpeed)
{
    gpBase->mpPlayer->FadePitchTo(cMath::ToRad(afX), afSpeedMul, cMath::ToRad(afMaxSpeed));
}

void __stdcall cLuxScriptHandler::MovePlayerHeadPos(float afX, float afY, float afZ, float afSpeed, float afSlowDownDist)
{
    gpBase->mpPlayer->MoveHeadPosAdd(eLuxHeadPosAdd_Script, cVector3f(afX, afY, afZ), afSpeed, afSlowDownDist);
}


//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::StartPlayerLookAt(string& asEntityName, float afSpeedMul, float afMaxSpeed, string & asAtTargetCallback)
{
    iLuxEntity *pEntity = GetEntity(asEntityName, eLuxEntityType_LastEnum, -1);
    if(pEntity == NULL)
    {
        return;
    }

    cVector3f vPos = 0;
    if(pEntity->GetBodyNum() > 0)
    {
        vPos = pEntity->GetBody(0)->GetLocalPosition();
    }
    else if(pEntity->GetMeshEntity())
    {
        vPos = pEntity->GetMeshEntity()->GetBoundingVolume()->GetWorldCenter();
    }
    else
    {
        Error("Entity %s does not have body or mesh entity! Cannot make player look at it!\n", asEntityName.c_str());
        return;
    }

    gpBase->mpPlayer->GetHelperLookAt()->SetTarget(vPos, afSpeedMul, afMaxSpeed, asAtTargetCallback);
    gpBase->mpPlayer->GetHelperLookAt()->SetActive(true);
}

void __stdcall cLuxScriptHandler::StopPlayerLookAt()
{
    gpBase->mpPlayer->GetHelperLookAt()->SetActive(false);
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetPlayerMoveSpeedMul(float afMul)
{
    gpBase->mpPlayer->SetScriptMoveSpeedMul(afMul);
}

void __stdcall cLuxScriptHandler::SetPlayerRunSpeedMul(float afMul)
{
    gpBase->mpPlayer->SetScriptRunSpeedMul(afMul);
}

void __stdcall cLuxScriptHandler::SetPlayerLookSpeedMul(float afMul)
{
    gpBase->mpPlayer->SetLookSpeedMul(afMul);
}

void __stdcall cLuxScriptHandler::SetPlayerJumpForceMul(float afMul)
{
    gpBase->mpPlayer->SetScriptJumpForceMul(afMul);
}

void __stdcall cLuxScriptHandler::SetPlayerJumpDisabled(bool abX)
{
    gpBase->mpPlayer->SetJumpDisabled(abX);
}

void __stdcall cLuxScriptHandler::SetPlayerCrouchDisabled(bool abX)
{
    gpBase->mpPlayer->SetCrouchDisabled(abX);
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetPlayerFallDamageDisabled(bool abX)
{
    gpBase->mpPlayer->SetNoFallDamage(abX);
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::TeleportPlayer(string &asStartPosName)
{
    cLuxNode_PlayerStart *pNode = gpBase->mpMapHandler->GetCurrentMap()->GetPlayerStart(asStartPosName);
    if(pNode == NULL)
    {
        Error("Start pos '%s' could not be found!\n", asStartPosName.c_str());
        return;
    }

    gpBase->mpPlayer->PlaceAtStartNode(pNode);
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetLanternActive(bool abX, bool abUseEffects)
{
    gpBase->mpPlayer->GetHelperLantern()->SetActive(abX, abUseEffects);
}

//-----------------------------------------------------------------------

bool __stdcall cLuxScriptHandler::GetLanternActive()
{
    return gpBase->mpPlayer->GetHelperLantern()->IsActive();
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetLanternDisabled(bool abX)
{
    gpBase->mpPlayer->GetHelperLantern()->SetDisabled(abX);
}

//-----------------------------------------------------------------------

bool __stdcall cLuxScriptHandler::GetJournalDisabled()
{
    return gpBase->mpJournal->GetDisabled();
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetJournalDisabled(bool abX)
{
    gpBase->mpJournal->SetDisabled(abX);
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetLanternLitCallback(string &asCallback)
{
    cLuxMap *pMap = gpBase->mpMapHandler->GetCurrentMap();

    pMap->SetLanternLitCallback(asCallback);
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetLanternFlickerActive(bool abX)
{
    cLuxHandObject_LightSource *lantern = gpBase->mpPlayer->GetHelperLantern()->GetLanternHandObject();
    if(lantern)
    {
        lantern->SetFlickering(abX);
    }
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetMessage(string &asTextCategory, string &asTextEntry, float afTime)
{
    gpBase->mpMessageHandler->SetMessage(kTranslate(asTextCategory, asTextEntry), afTime);
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetDeathHint(string &asTextCategory, string &asTextEntry)
{
    gpBase->mpPlayer->GetHelperDeath()->SetHint(asTextCategory, asTextEntry);
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::DisableDeathStartSound()
{
    gpBase->mpPlayer->GetHelperDeath()->DisableStartSound();
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::AddNote(string& asNameAndTextEntry, string& asImage)
{
    gpBase->mpJournal->AddNote(asNameAndTextEntry, asImage);
}

//-----------------------------------------------------------------------

int __stdcall cLuxScriptHandler::AddDiary(string& asNameAndTextEntry, string& asImage)
{
    // Returns the entry number, as in Amnesia: Remodded 2.0 (scripts that
    // ignore it still compile)
    int lReturnNum = 0;
    gpBase->mpJournal->AddDiary(asNameAndTextEntry, asImage, lReturnNum);
    return lReturnNum;
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::ReturnOpenJournal(bool abOpenJournal)
{
    cLuxItemType_Diary::mbShowJournalOnPickup = abOpenJournal;
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::AddHint(string& asNameAndTextEntry, string& asImage)
{
    //The journal of The Dark Descent has no page for these, so don't say that one was added
    if(gpBase->IsMFP() == false)
    {
        return;
    }

    //The image is not used, the original game never shows it either
    if(gpBase->mpJournal->AddHint(asNameAndTextEntry))
    {
        gpBase->mpHintHandler->Add("QuestAdded", "Hints", "QuestAdded", 0);

        gpBase->mpMessageHandler->StarQuestAddedMessage();
    }
}

void __stdcall cLuxScriptHandler::RemoveAllHints()
{
    gpBase->mpJournal->RemoveAllHints();
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::AddQuest(string& asName, string& asNameAndTextEntry)
{
    tString sTextEntry = "Quest_" + asNameAndTextEntry + "_Text";

    if(gpBase->mpJournal->AddQuestNote(asName, asNameAndTextEntry))
    {
        gpBase->mpProgressLogHandler->AddLog(eLuxProgressLogLevel_High, "Added Memento " + asName);

        gpBase->mpHintHandler->Add("QuestAdded", "Hints", "QuestAdded", 0);

        gpBase->mpMessageHandler->StarQuestAddedMessage();

        //tWString sMess = kTranslate("Quest", "QuestAdded") + _W("\n") + kTranslate("Journal", sTextEntry);
        //gpBase->mpMessageHandler->SetMessage(sMess, 0);
        //gpBase->mpHelpFuncs->PlayGuiSoundData("quest_added", eSoundEntryType_Gui);
    }
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::CompleteQuest(string& asName, string& asNameAndTextEntry)
{
    tString sTextEntry = "Quest_" + asNameAndTextEntry + "_Text";

    gpBase->mpJournal->AddQuestNote(asName, asNameAndTextEntry);
    if(gpBase->mpJournal->DisableQuestNote(asName))
    {
        gpBase->mpProgressLogHandler->AddLog(eLuxProgressLogLevel_High, "Completed Quest " + asName);

        //tWString sMess = kTranslate("Quest", "QuestCompleted") + _W("\n") + kTranslate("Journal", sTextEntry);
        //gpBase->mpMessageHandler->SetMessage(sMess, 0);
        //gpBase->mpHelpFuncs->PlayGuiSoundData("quest_completed", eSoundEntryType_Gui);

        cLuxMap *pMap = gpBase->mpMapHandler->GetCurrentMap();
        if(pMap)
        {
            pMap->AddCompletionAmount(gpBase->mpCompletionCountHandler->mlQuestCompletionValue, 6.0f);
        }
    }
}

//-----------------------------------------------------------------------

bool __stdcall cLuxScriptHandler::QuestIsCompleted(string& asName)
{
    cLuxQuestNote *pQuest = gpBase->mpJournal->GetQuestNote(asName);
    if(pQuest == NULL)
    {
        return false;
    }

    return pQuest->mbActive == false;
}

bool __stdcall cLuxScriptHandler::QuestIsAdded(string& asName)
{
    cLuxQuestNote *pQuest = gpBase->mpJournal->GetQuestNote(asName);
    if(pQuest == NULL)
    {
        return false;
    }
    return true;
}

void __stdcall cLuxScriptHandler::SetNumberOfQuestsInMap(int alNumberOfQuests)
{
    cLuxMap *pMap = gpBase->mpMapHandler->GetCurrentMap();
    if(pMap == NULL)
    {
        return;
    }

    pMap->SetNumberOfQuests(alNumberOfQuests);
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::GiveHint(string& asName, string& asMessageCat, string& asMessageEntry, float afTimeShown)
{
    gpBase->mpHintHandler->Add(asName, asMessageCat, asMessageEntry, afTimeShown);
}

void __stdcall cLuxScriptHandler::RemoveHint(string &asName)
{
    //Same name and parameters in both games, so the game decides which one the script means
    if(gpBase->IsMFP())
    {
        gpBase->mpJournal->RemoveHint(asName);
    }
    else
    {
        gpBase->mpHintHandler->Remove(asName);
    }
}

void __stdcall cLuxScriptHandler::BlockHint(string& asName)
{
    gpBase->mpHintHandler->Block(asName);
}

void __stdcall cLuxScriptHandler::UnBlockHint(string& asName)
{
    gpBase->mpHintHandler->UnBlock(asName);
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::ExitInventory()
{
    if(gpBase->mpInputHandler->GetState() != eLuxInputState_Inventory)
    {
        return;
    }

    gpBase->mpInventory->ExitPressed();
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetInventoryDisabled(bool abX)
{
    gpBase->mpInventory->SetDisabled(abX);
}

void __stdcall cLuxScriptHandler::SetInventoryMessage(string &asTextCategory, string &asTextEntry, float afTime)
{
    gpBase->mpInventory->SetMessageText(kTranslate(asTextCategory, asTextEntry), afTime);
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::GiveItem(string& asName, string& asType, string& asSubTypeName, string& asImageName, float afAmount)
{
    eLuxItemType type = gpBase->mpInventory->GetItemTypeFromString(asType);
    gpBase->mpInventory->AddItem(asName, type, asSubTypeName, asImageName, afAmount, "", "");
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::GiveItemFromFile(string& asName, string& asFileName)
{
    cLuxMap *pMap = gpBase->mpMapHandler->GetCurrentMap();
    if(pMap == NULL)
    {
        return;
    }

    pMap->ResetLatestEntity();
    pMap->CreateEntity(asName, asFileName, cMatrixf::Identity, 1);
    iLuxEntity *pEntity = pMap->GetLatestEntity();
    if(pEntity)
    {
        if(pEntity->GetEntityType() == eLuxEntityType_Prop)
        {
            iLuxProp *pProp = static_cast<iLuxProp *>(pEntity);
            if(pProp->GetPropType() == eLuxPropType_Item)
            {
                cLuxProp_Item *pItem = static_cast<cLuxProp_Item *>(pProp);
                gpBase->mpInventory->AddItem(    asName, pItem->GetItemType(), pItem->GetSubItemTypeName(), pItem->GetImageFile(), pItem->GetAmount(), "", "");
            }
        }

        pMap->DestroyEntity(pEntity);
    }
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::RemoveItem(string& asName)
{
    gpBase->mpInventory->RemoveItem(asName);
}

bool __stdcall cLuxScriptHandler::HasItem(string& asName)
{
    return gpBase->mpInventory->GetItem(asName) != NULL;
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::AddCombineCallback(string& asName, string& asItemA, string& asItemB, string& asFunction, bool abAutoDestroy)
{
    gpBase->mpInventory->AddCombineCallback(asName, asItemA, asItemB, asFunction, abAutoDestroy);
}

void __stdcall cLuxScriptHandler::RemoveCombineCallback(string& asName)
{
    gpBase->mpInventory->RemoveCombineCallback(asName);
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::AddUseItemCallback(string& asName, string& asItem, string& asEntity, string& asFunction, bool abAutoDestroy)
{
    cLuxMap *pMap = gpBase->mpMapHandler->GetCurrentMap();
    if(pMap == NULL)
    {
        return;
    }

    pMap->AddUseItemCallback(asName, asItem, asEntity, asFunction, abAutoDestroy);
}

void __stdcall cLuxScriptHandler::RemoveUseItemCallback(string& asName)
{
    cLuxMap *pMap = gpBase->mpMapHandler->GetCurrentMap();
    if(pMap == NULL)
    {
        return;
    }

    pMap->RemoveUseItemCallback(asName);
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::PreloadParticleSystem(string& asPSFile)
{
    cResources *pResources = gpBase->mpEngine->GetResources();
    pResources->GetParticleManager()->Preload(asPSFile);
}

void __stdcall cLuxScriptHandler::PreloadSound(string& asSoundFile)
{
    cResources *pResources = gpBase->mpEngine->GetResources();
    pResources->GetSoundEntityManager()->Preload(asSoundFile);
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::CreateParticleSystemAtEntity(string& asPSName, string& asPSFile, string& asEntity, bool abSavePS)
{
    CreateParticleSystemAtEntityExt(asPSName, asPSFile, asEntity, abSavePS, 1, 1, 1, 1, false, 1, 2, 100, 110);
}

void __stdcall cLuxScriptHandler::CreateParticleSystemAtEntityExt(    string& asPSName, string& asPSFile, string& asEntity, bool abSavePS,
        float afR, float afG, float afB, float afA,
        bool abFadeAtDistance, float afFadeMinEnd, float afFadeMinStart,
        float afFadeMaxStart, float afFadeMaxEnd)
{
    cLuxMap *pMap = gpBase->mpMapHandler->GetCurrentMap();
    if(pMap == NULL)
    {
        return;
    }

    cParticleSystem *pPS = NULL;

    //////////////////////////
    // Player
    if(asEntity == "Player")
    {
        pPS = pMap->GetWorld()->CreateParticleSystem(asPSName, asPSFile, 1.0f);
        if(pPS)
        {
            pPS->SetPosition(gpBase->mpPlayer->GetCharacterBody()->GetPosition());
            pPS->SetIsSaved(abSavePS);
            //gpBase->mpPlayer->GetCharacterBody()->
        }
    }
    //////////////////////////
    // Normal entity
    else
    {
        iLuxEntity* pEntity = GetEntity(asEntity, eLuxEntityType_LastEnum, -1);
        if(pEntity == NULL)
        {
            return;
        }

        pPS = pMap->GetWorld()->CreateParticleSystem(asPSName, asPSFile, 1.0f);
        if(pPS)
        {
            if(abSavePS == false)
            {
                pEntity->GetAttachEntity()->AddChild(pPS);
            }
            else
            {
                pPS->SetMatrix(pEntity->GetAttachEntity()->GetWorldMatrix());
            }
            pPS->SetIsSaved(abSavePS);
        }
    }

    //////////////////////////
    // Settings
    if(pPS)
    {
        pPS->SetColor(cColor(afR, afG, afB, afA));
        pPS->SetFadeAtDistance(abFadeAtDistance);
        pPS->SetMinFadeDistanceEnd(afFadeMinEnd);
        pPS->SetMinFadeDistanceStart(afFadeMinStart);
        pPS->SetMaxFadeDistanceStart(afFadeMaxStart);
        pPS->SetMaxFadeDistanceEnd(afFadeMaxEnd);
    }
}

void __stdcall cLuxScriptHandler::DestroyParticleSystem(string& asName)
{
    cLuxMap *pMap = gpBase->mpMapHandler->GetCurrentMap();
    if(pMap == NULL)
    {
        return;
    }

    bool bFound = false;

    cParticleSystemIterator it = pMap->GetWorld()->GetParticleSystemIterator();
    while(it.HasNext())
    {
        cParticleSystem *pPS = it.Next();
        if(pPS->GetName() == asName)
        {
            pPS->Kill();

            bFound = true;
        }
    }
    if(bFound == false)
    {
        Error("Could not find particle system '%s'\n", asName.c_str());
    }
}

void __stdcall cLuxScriptHandler::DestroyParticleSystemInstantly(string& asName)
{
    cLuxMap *pMap = gpBase->mpMapHandler->GetCurrentMap();
    if(pMap==NULL)
    {
        return;
    }

    bool bFound = false;

    cParticleSystemIterator it = pMap->GetWorld()->GetParticleSystemIterator();
    while(it.HasNext())
    {
        cParticleSystem *pPS = it.Next();
        if(pPS->GetName() == asName)
        {
            pPS->KillInstantly();

            bFound = true;
        }
    }
    if(bFound==false)
    {
        Error("Could not find particle system '%s'\n", asName.c_str());
    }
}

void __stdcall cLuxScriptHandler::SetParticleSystemActive(string& asName, bool bActive)
{
    BEGIN_ITERATE_PARTICLESYSTEM()
    pParticleSystem->SetActive(bActive);
    END_ITERATE_PARTICLESYSTEM
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::PlaySoundAtPosition(string& asSoundName, string& asSoundFile, float afX, float afY, float afZ, float afFadeTime, bool abSaveSound)
{
    float fFadeSpeed = afFadeTime ==0 ? 0 : 1.0f/afFadeTime;
    bool bRemoveWhenOver = true;

    cLuxMap *pMap = gpBase->mpMapHandler->GetCurrentMap();
    if(pMap==NULL)
    {
        return;
    }
    cSoundEntity *pSound= pMap->GetWorld()->CreateSoundEntity(asSoundName, asSoundFile,bRemoveWhenOver);

    if(pSound)
    {
        cVector3f position = cVector3f(afX, afY, afZ);
        pSound->SetPosition(position);
        pSound->SetIsSaved(abSaveSound);
        if(afFadeTime >0)
        {
            pSound->FadeIn(fFadeSpeed);
        }
    }
}

void __stdcall cLuxScriptHandler::PlaySoundAtEntity(string& asSoundName, string& asSoundFile, string& asEntity, float afFadeTime, bool abSaveSound)
{
    float fFadeSpeed = afFadeTime == 0 ? 0 : 1.0f / afFadeTime;

    bool bRemoveWhenOver = true;//abSaveSound ? false : true;

    //////////////////////////
    // Player
    if(asEntity == "Player")
    {
        cLuxMap *pMap = gpBase->mpMapHandler->GetCurrentMap();
        if(pMap == NULL)
        {
            return;
        }

        cSoundEntity *pSound = pMap->GetWorld()->CreateSoundEntity(asSoundName, asSoundFile, bRemoveWhenOver);
        if(pSound)
        {
            pSound->SetForcePlayAsGUISound(true);

            pSound->SetIsSaved(abSaveSound);
            if(afFadeTime > 0)
            {
                pSound->FadeIn(fFadeSpeed);
            }
        }
    }
    //////////////////////////
    // Normal entity
    else
    {
        iLuxEntity* pEntity = GetEntity(asEntity, eLuxEntityType_LastEnum, -1);
        if(pEntity == NULL)
        {
            return;
        }

        cLuxMap *pMap = gpBase->mpMapHandler->GetCurrentMap();
        if(pMap == NULL)
        {
            return;
        }

        cSoundEntity *pSound = pMap->GetWorld()->CreateSoundEntity(asSoundName, asSoundFile, bRemoveWhenOver);
        if(pSound)
        {
            if(abSaveSound == false)
            {
                pEntity->GetAttachEntity()->AddChild(pSound);
            }
            else
            {
                pSound->SetPosition(pEntity->GetAttachEntity()->GetWorldPosition());
            }

            pSound->SetIsSaved(abSaveSound);
            if(afFadeTime > 0)
            {
                pSound->FadeIn(fFadeSpeed);
            }
        }
    }
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::FadeInSound(string& asSoundName, float afFadeTime, bool abPlayStart)
{
    cLuxMap *pMap = gpBase->mpMapHandler->GetCurrentMap();
    if(pMap == NULL)
    {
        return;
    }

    float fFadeSpeed = afFadeTime == 0 ? 0 : 1.0f / afFadeTime;

    cSoundEntity *pSound = pMap->GetWorld()->GetSoundEntity(asSoundName);
    if(pSound)
    {
        if(fFadeSpeed <= 0)
        {
            pSound->Play(abPlayStart);
        }
        else
        {
            pSound->FadeIn(fFadeSpeed);
        }
    }
    else
    {
        Error("Could not find sound entity '%s'\n", asSoundName.c_str());
    }
}

//-----------------------------------------------------------------------


void __stdcall cLuxScriptHandler::StopSound(string& asSoundName, float afFadeTime)
{
    cLuxMap *pMap = gpBase->mpMapHandler->GetCurrentMap();
    if(pMap == NULL)
    {
        return;
    }

    float fFadeSpeed = afFadeTime == 0 ? 0 : 1.0f / afFadeTime;
    bool bFound = false;

    cSoundEntityIterator it = pMap->GetWorld()->GetSoundEntityIterator();
    while(it.HasNext())
    {
        cSoundEntity *pSound = it.Next();
        if(pSound->GetName() == asSoundName)
        {
            if(fFadeSpeed <= 0)
            {
                pSound->Stop(true);
            }
            else
            {
                pSound->FadeOut(fFadeSpeed);
            }

            bFound = true;
        }
    }
    if(bFound == false)
    {
        Error("Could not find sound entity '%s'\n", asSoundName.c_str());
    }
}


//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetLightVisible(string& asLightName, bool abVisible)
{
    cLuxMap *pMap = gpBase->mpMapHandler->GetCurrentMap();
    if(pMap == NULL)
    {
        return;
    }

    iLight *pLight = pMap->GetWorld()->GetLight(asLightName);
    if(pLight == NULL)
    {
        Error("Could not find light '%s'\n", asLightName.c_str());
        return;
    }

    pLight->SetVisible(abVisible);
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetBoxLightGroundColor(string& asLightName, float afR, float afG, float afB)
{
    cLuxMap *pMap = gpBase->mpMapHandler->GetCurrentMap();
    if(pMap == NULL)
    {
        return;
    }

    iLight *pLight = pMap->GetWorld()->GetLight(asLightName);
    if(pLight == NULL)
    {
        Error("Could not find light '%s'\n", asLightName.c_str());
        return;
    }
    if(pLight->GetLightType() != eLightType_Box)
    {
        Error("SetBoxLightGroundColor: light '%s' is not a box light\n", asLightName.c_str());
        return;
    }

    //Multipliers of the light color for surfaces facing down. Negative goes back to the
    //default (flat, or the AmbientShading setting).
    cLightBox *pLightBox = static_cast<cLightBox*>(pLight);
    if(afR < 0 || afG < 0 || afB < 0)
    {
        pLightBox->ClearGroundColorMul();
    }
    else
    {
        pLightBox->SetGroundColorMul(cColor(afR, afG, afB, 1));
    }
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::FadeLightTo(string& asLightName, float afR, float afG, float afB, float afA, float afRadius, float afTime)
{
    cLuxMap *pMap = gpBase->mpMapHandler->GetCurrentMap();
    if(pMap == NULL)
    {
        return;
    }

    iLight *pLight = pMap->GetWorld()->GetLight(asLightName);
    if(pLight == NULL)
    {
        Error("Could not find light '%s'\n", asLightName.c_str());
        return;
    }

    pLight->SetFlickerActive(false);

    cColor newColor(
        afR >= 0 ? afR : pLight->GetDiffuseColor().r,
        afG >= 0 ? afG : pLight->GetDiffuseColor().g,
        afB >= 0 ? afB : pLight->GetDiffuseColor().b,
        afA >= 0 ? afA : pLight->GetDiffuseColor().a);

    float fNewRadius = afRadius >= 0 ? afRadius : pLight->GetRadius();

    pLight->SetVisible(true);
    pLight->FadeTo(newColor, fNewRadius, afTime);
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetLightFlickerActive(string& asLightName, bool abActive)
{
    cLuxMap *pMap = gpBase->mpMapHandler->GetCurrentMap();
    if(pMap == NULL)
    {
        return;
    }

    iLight *pLight = pMap->GetWorld()->GetLight(asLightName);
    if(pLight == NULL)
    {
        Error("Could not find light '%s'\n", asLightName.c_str());
        return;
    }

    pLight->SetFlickerActive(abActive);
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetLampFlickerActive(string& asName, bool abActive)
{
    cLuxMap *pMap = gpBase->mpMapHandler->GetCurrentMap();
    if(pMap==NULL)
    {
        return;
    }

    BEGIN_SET_PROPERTY(eLuxEntityType_Prop,eLuxPropType_Lamp)

    cLuxProp_Lamp *pLamp = ToLamp(pEntity);
    pLamp->SetFlickerActive(abActive);

    END_SET_PROPERTY
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetPhysicsAutoDisable(string& asName, bool abAutoDisable)
{
    cLuxMap *pMap = gpBase->mpMapHandler->GetCurrentMap();
    if(pMap==NULL)
    {
        return;
    }

    BEGIN_SET_PROPERTY(eLuxEntityType_Prop,-1)

    iLuxProp *pProp = ToProp(pEntity);

    pProp->GetMainBody()->SetAutoDisable( abAutoDisable );

    END_SET_PROPERTY
}

//-----------------------------------------------------------------------


void __stdcall cLuxScriptHandler::PlayMusic(string& asMusicFile, bool abLoop, float afVolume, float afFadeTime, int alPrio, bool abResume)
{
    gpBase->mpMusicHandler->Play(asMusicFile, abLoop, afVolume, afFadeTime, alPrio, abResume, false);
}

void __stdcall cLuxScriptHandler::StopMusic(float afFadeTime, int alPrio)
{
    gpBase->mpMusicHandler->Stop(afFadeTime, alPrio);
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::FadeGlobalSoundVolume(float afDestVolume, float afTime)
{
    bool abDestroy = afDestVolume == 1;
    cSoundHandler *pSoundHandler = gpBase->mpEngine->GetSound()->GetSoundHandler();

    cMultipleSettingsHandler* pHandler = pSoundHandler->GetGlobalVolumeSettingsHandler();
    cMultipleSettingsHandler::cGSEntry* pEntry = pHandler->GetEntry(eLuxGlobalVolumeType_Script, true);

    float fSpeed = 1000.0f;
    if(afTime > 0)
    {
        fSpeed = fabs(afDestVolume - pEntry->GetVal()) / afTime;
    }

    pSoundHandler->FadeGlobalVolume(afDestVolume, fSpeed, eSoundEntryType_World, eLuxGlobalVolumeType_Script, abDestroy);
}

void __stdcall cLuxScriptHandler::FadeGlobalSoundSpeed(float afDestSpeed, float afTime)
{
    bool abDestroy = afDestSpeed == 1;
    cSoundHandler *pSoundHandler = gpBase->mpEngine->GetSound()->GetSoundHandler();

    cMultipleSettingsHandler* pHandler = pSoundHandler->GetGlobalSpeedSettingsHandler();
    cMultipleSettingsHandler::cGSEntry* pEntry = pHandler->GetEntry(eLuxGlobalVolumeType_Script, true);

    float fSpeed = 1000.0f;
    if(afTime > 0)
    {
        fSpeed = fabs(afDestSpeed - pEntry->GetVal()) / afTime;
    }
    pSoundHandler->FadeGlobalSpeed(afDestSpeed, fSpeed, eSoundEntryType_World, eLuxGlobalVolumeType_Script, abDestroy);
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetEntityActive(string& asName, bool abActive)
{
    BEGIN_SET_PROPERTY(eLuxEntityType_LastEnum, -1)

    pEntity->SetActive(abActive);

    END_SET_PROPERTY
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetEntityVisible(string& asName, bool abVisible)
{
    BEGIN_SET_PROPERTY(eLuxEntityType_LastEnum, -1)
    if (pEntity->GetMeshEntity() == NULL)
    {
        continue;
    }

    pEntity->GetMeshEntity()->SetVisible(abVisible);

    END_SET_PROPERTY
}

//-----------------------------------------------------------------------

bool __stdcall cLuxScriptHandler::GetEntityExists(string& asName)
{
    return gpBase->mpMapHandler->GetCurrentMap()->GetEntityByName(asName) != NULL;
}

//-----------------------------------------------------------------------

bool __stdcall cLuxScriptHandler::GetEntityActive(string& asName)
{
    iLuxEntity * entity = gpBase->mpMapHandler->GetCurrentMap()->GetEntityByName(asName);

    if ( entity == NULL )
    {
        return false;
    }
    return entity->IsActive();
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetEntityPos(string& asName, float afX, float afY, float afZ)
{
    BEGIN_SET_PROPERTY(eLuxEntityType_LastEnum, -1)

    if (pEntity->GetEntityType() == eLuxEntityType_Enemy)
    {
        iLuxEnemy *pEnemy = ToEnemy(pEntity);
        pEnemy->GetCharacterBody()->SetFeetPosition(cVector3f(afX, afY, afZ));
    }
    else
    {
        if(pEntity->GetBodyNum() == 0)
        {
            continue;
        }

        pEntity->GetBody(0)->SetWorldPosition(cVector3f(afX, afY, afZ));
    }

    END_SET_PROPERTY
}

//-----------------------------------------------------------------------

float __stdcall cLuxScriptHandler::GetEntityPosX(string& asName)
{
    iLuxEntity* pEntity = GetEntity(asName, eLuxEntityType_LastEnum, -1);
    if (pEntity == NULL)
    {
        return 0;
    }

    if (pEntity->GetEntityType() == eLuxEntityType_Enemy)
    {
        iLuxEnemy *pEnemy = ToEnemy(pEntity);
        return pEnemy->GetCharacterBody()->GetFeetPosition().x;
    }
    else
    {
        if (pEntity->GetBodyNum() == 0)
        {
            Error("Could not get position of entity '%s' because it has no physics body!\n", asName.c_str());
            return 0;
        }
        return pEntity->GetBody(0)->GetWorldPosition().x;
    }
}

//-----------------------------------------------------------------------

float __stdcall cLuxScriptHandler::GetEntityPosY(string& asName)
{
    iLuxEntity* pEntity = GetEntity(asName, eLuxEntityType_LastEnum, -1);
    if (pEntity == NULL)
    {
        return 0;
    }

    if (pEntity->GetEntityType() == eLuxEntityType_Enemy)
    {
        iLuxEnemy *pEnemy = ToEnemy(pEntity);
        return pEnemy->GetCharacterBody()->GetFeetPosition().y;
    }
    else
    {
        if (pEntity->GetBodyNum() == 0)
        {
            Error("Could not get position of entity '%s' because it has no physics body!\n", asName.c_str());
            return 0;
        }
        return pEntity->GetBody(0)->GetWorldPosition().y;
    }
}

//-----------------------------------------------------------------------

float __stdcall cLuxScriptHandler::GetEntityPosZ(string& asName)
{
    iLuxEntity* pEntity = GetEntity(asName, eLuxEntityType_LastEnum, -1);
    if (pEntity == NULL)
    {
        return 0;
    }

    if (pEntity->GetEntityType() == eLuxEntityType_Enemy)
    {
        iLuxEnemy *pEnemy = ToEnemy(pEntity);
        return pEnemy->GetCharacterBody()->GetFeetPosition().z;
    }
    else
    {
        if (pEntity->GetBodyNum() == 0)
        {
            Error("Could not get position of entity '%s' because it has no physics body!\n", asName.c_str());
            return 0;
        }
        return pEntity->GetBody(0)->GetWorldPosition().z;
    }
}

//-----------------------------------------------------------------------

static eLuxFocusCrosshair StringToCrossHair(const tString &asCrossHair)
{
    tString sLowCross = cString::ToLowerCase(asCrossHair);

    if(sLowCross == "default")
    {
        return eLuxFocusCrosshair_Default;
    }
    if(sLowCross == "grab")
    {
        return eLuxFocusCrosshair_Grab;
    }
    if(sLowCross == "push")
    {
        return eLuxFocusCrosshair_Push;
    }
    if(sLowCross == "ignite")
    {
        return eLuxFocusCrosshair_Ignite;
    }
    if(sLowCross == "pick")
    {
        return eLuxFocusCrosshair_Pick;
    }
    if(sLowCross == "leveldoor")
    {
        return eLuxFocusCrosshair_LevelDoor;
    }
    if(sLowCross == "ladder")
    {
        return eLuxFocusCrosshair_Ladder;
    }
    if(sLowCross=="voiceover")
    {
        return eLuxFocusCrosshair_VoiceOver;
    }
    if(sLowCross=="phonebox")
    {
        return eLuxFocusCrosshair_PhoneBox;
    }
    if(sLowCross=="note")
    {
        return eLuxFocusCrosshair_Note;
    }

    Error("CrossHair type '%s' does not exist!\n", asCrossHair.c_str());
    return eLuxFocusCrosshair_Default;
}

void __stdcall cLuxScriptHandler::SetEntityCustomFocusCrossHair(string& asName, string &asCrossHair)
{
    BEGIN_SET_PROPERTY(eLuxEntityType_LastEnum, -1)

    pEntity->SetCustomFocusCrossHair(StringToCrossHair(asCrossHair));

    END_SET_PROPERTY
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::CreateEntityAtArea(string& asEntityName, string& asEntityFile, string& asAreaName, bool abFullGameSave, float afPosX, float afPosY, float afPosZ, float afRotX, float afRotY, float afRotZ)
{
    cLuxMap *pMap = gpBase->mpMapHandler->GetCurrentMap();

    iLuxArea *pArea = ToArea(GetEntity(asAreaName, eLuxEntityType_Area, -1));
    if(pArea == NULL)
    {
        return;
    }

    cMatrixf mtxTransform = cMath::MatrixRotate(cMath::Vector3ToRad(cVector3f(afRotX, afRotY, afRotZ)), eEulerRotationOrder_XYZ);
    mtxTransform.SetTranslation(cVector3f(afPosX, afPosY, afPosZ));

    pMap->ResetLatestEntity();
    pMap->CreateEntity(asEntityName, asEntityFile, cMath::MatrixMul( pArea->GetBody()->GetWorldMatrix(), mtxTransform ),1);

    iLuxEntity *pEntity = pMap->GetLatestEntity();
    if(pEntity && pEntity->GetName() == asEntityName)
    {
        pEntity->SetFullGameSave(abFullGameSave);
    }
    else
    {
        Error("Could not create entity '%s' from file '%s'!\n", asEntityName.c_str(), asEntityFile.c_str());
    }
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::CreateEntityAtAreaLegacy(string& asEntityName, string& asEntityFile, string& asAreaName, bool abFullGameSave)
{
    CreateEntityAtArea(asEntityName, asEntityFile, asAreaName, abFullGameSave, 0, 0, 0, 0, 0, 0);
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::ReplaceEntity(string& asName, string& asBodyName, string& asNewEntityName, string& asNewEntityFile, bool abFullGameSave)
{
    cLuxMap *pMap = gpBase->mpMapHandler->GetCurrentMap();

    iLuxEntity *pEntity = GetEntity(asName, eLuxEntityType_LastEnum, -1);
    if(pEntity == NULL)
    {
        return;
    }

    iPhysicsBody *pBody = GetBodyInEntity(pEntity, asBodyName);
    if(pBody == NULL)
    {
        return;
    }

    cMatrixf mtxTransform = pBody->GetWorldMatrix();

    pMap->DestroyEntity(pEntity);

    pMap->ResetLatestEntity();
    pMap->CreateEntity(asNewEntityName, asNewEntityFile, mtxTransform, 1);

    iLuxEntity *pNewEntity = pMap->GetLatestEntity();
    if(pNewEntity && pNewEntity->GetName() == asNewEntityName)
    {
        pNewEntity->SetFullGameSave(abFullGameSave);
    }
    else
    {
        Error("Could not create entity '%s' from file '%s'!\n", asNewEntityName.c_str(), asNewEntityFile.c_str());
    }
}

void __stdcall cLuxScriptHandler::PlaceEntityAtEntity(string& asName, string& asTargetEntity, string& asTargetBodyName, bool abUseRotation)
{
    cLuxMap *pMap = gpBase->mpMapHandler->GetCurrentMap();

    iLuxEntity *pEntity = GetEntity(asName, eLuxEntityType_LastEnum, -1);
    if(pEntity == NULL)
    {
        return;
    }
    if(pEntity->GetBodyNum() == 0)
    {
        Error("Entity '%s' has no body that can be placed at '%s'!\n", asName.c_str(), asTargetEntity.c_str());
        return;
    }

    iPhysicsBody *pBody = GetBodyInEntity(pEntity, "");
    if(pBody == NULL)
    {
        return;
    }

    iLuxEntity *pTargetEntity = GetEntity(asTargetEntity, eLuxEntityType_LastEnum, -1);
    if(pTargetEntity == NULL)
    {
        return;
    }

    iPhysicsBody *pTargetBody = GetBodyInEntity(pTargetEntity, asTargetBodyName);
    if(pTargetBody == NULL)
    {
        return;
    }

    cMatrixf mtxTransform;
    if (abUseRotation)
    {
        mtxTransform = pTargetBody->GetWorldMatrix();
    }
    else
    {
        mtxTransform = pBody->GetWorldMatrix();
        mtxTransform.SetTranslation(pTargetBody->GetWorldPosition());
    }

    pBody->SetWorldMatrix(mtxTransform);
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetEntityPlayerLookAtCallback(string& asName, string& asCallback, bool abRemoveWhenLookedAt)
{
    BEGIN_SET_PROPERTY(eLuxEntityType_LastEnum, -1)

    pEntity->SetPlayerLookAtCallback(asCallback, abRemoveWhenLookedAt);

    END_SET_PROPERTY
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetEntityPlayerInteractCallback(string& asName, string& asCallback, bool abRemoveOnInteraction)
{
    BEGIN_SET_PROPERTY(eLuxEntityType_LastEnum, -1)

    pEntity->SetPlayerInteractCallback(asCallback, abRemoveOnInteraction);

    END_SET_PROPERTY
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetEntityCallbackFunc(string& asName, string& asCallback)
{
    BEGIN_SET_PROPERTY(eLuxEntityType_LastEnum, -1)

    pEntity->SetCallbackFunc(asCallback);

    END_SET_PROPERTY
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetEntityConnectionStateChangeCallback(string& asName, string& asCallback)
{
    BEGIN_SET_PROPERTY(eLuxEntityType_LastEnum, -1)

    pEntity->SetConnectionStateChangeCallback(asCallback);

    END_SET_PROPERTY
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetEntityInteractionDisabled(string& asName, bool abDisabled)
{
    BEGIN_SET_PROPERTY(eLuxEntityType_Prop, -1)

    iLuxProp *pProp = ToProp(pEntity);
    pProp->SetInteractionDisabled(abDisabled);

    END_SET_PROPERTY

}

//-----------------------------------------------------------------------

bool __stdcall cLuxScriptHandler::GetEntitiesCollide(string& asEntityA, string& asEntityB)
{
    iLuxEntity *pEntityA = GetEntity(asEntityA, eLuxEntityType_LastEnum, -1);
    if(pEntityA == NULL)
    {
        return false;
    }

    iLuxEntity *pEntityB = GetEntity(asEntityB, eLuxEntityType_LastEnum, -1);
    if(pEntityB == NULL)
    {
        return false;
    }

    return pEntityA->CheckEntityCollision(pEntityB, gpBase->mpMapHandler->GetCurrentMap());
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetPropEffectActive(string& asName, bool abActive, bool abFadeAndPlaySounds)
{
    BEGIN_SET_PROPERTY(eLuxEntityType_Prop, -1)

    iLuxProp *pProp = ToProp(pEntity);
    pProp->SetEffectsActive(abActive, abFadeAndPlaySounds);

    END_SET_PROPERTY
}

//-----------------------------------------------------------------------


void __stdcall cLuxScriptHandler::SetPropActiveAndFade(string& asName, bool abActive, float afFadeTime)
{
    BEGIN_SET_PROPERTY(eLuxEntityType_Prop, -1)

    iLuxProp *pProp = ToProp(pEntity);
    pProp->SetActive(abActive);
    if(abActive)
    {
        pProp->FadeInMeshEntity(afFadeTime);
    }
    else if(pProp->GetMeshEntity())
    {
        gpBase->mpMapHandler->GetCurrentMap()->AddDissolveEntity(pProp->GetMeshEntity(), afFadeTime);
    }


    END_SET_PROPERTY
}

void __stdcall cLuxScriptHandler::SetPropStaticPhysics(string& asName, bool abX)
{
    BEGIN_SET_PROPERTY(eLuxEntityType_Prop, -1)

    iLuxProp *pProp = ToProp(pEntity);
    pProp->SetStaticPhysics(abX);

    END_SET_PROPERTY
}

//-----------------------------------------------------------------------

bool __stdcall cLuxScriptHandler::GetPropIsInteractedWith(string& asName)
{
    iLuxProp *pProp = ToProp(GetEntity(asName, eLuxEntityType_Prop, -1));
    if(pProp == NULL)
    {
        return false;
    }

    return pProp->IsInteractedWith();
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::RotatePropToSpeed(string& asName, float afAcc, float afGoalSpeed, float afAxisX, float afAxisY, float afAxisZ, bool abResetSpeed, string& asOffsetArea)
{
    iLuxArea *pArea = NULL;
    if(asOffsetArea != "")
    {
        pArea = ToArea(GetEntity(asOffsetArea, eLuxEntityType_Area, -1));
    }


    BEGIN_SET_PROPERTY(eLuxEntityType_Prop, -1)

    iLuxProp *pProp = ToProp(pEntity);
    pProp->SetFullGameSave(true);
    if(pArea)
    {
        cMatrixf mtxInvLoad = cMath::MatrixInverse(pProp->GetMainBody()->GetWorldMatrix());
        cVector3f vLocalOffset = cMath::MatrixMul(mtxInvLoad, pArea->GetPosition());

        pProp->RotateAtSpeed(afAcc, afGoalSpeed, cVector3f(afAxisX, afAxisY, afAxisZ), abResetSpeed, true,
                             pArea->GetPosition(), vLocalOffset);
    }
    else
    {
        pProp->RotateAtSpeed(afAcc, afGoalSpeed, cVector3f(afAxisX, afAxisY, afAxisZ), abResetSpeed, false, 0, 0);
    }

    END_SET_PROPERTY
}

//-----------------------------------------------------------------------

void __stdcall  cLuxScriptHandler::StopPropMovement(string& asName)
{
    BEGIN_SET_PROPERTY(eLuxEntityType_Prop, -1)

    iLuxProp *pProp = ToProp(pEntity);
    pProp->StopMove();


    END_SET_PROPERTY
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::DetachPropFromBone(string& asChildEntityName)
{
    iLuxProp *pChildProp = ToProp(GetEntity(asChildEntityName,eLuxEntityType_Prop,-1));
    if ( pChildProp == NULL )
    {
        Error("Could not find child prop '%s'\n", asChildEntityName.c_str());
        return;
    }

    pChildProp->DetachFromParentBone();
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::AttachPropToBone(string& asChildEntityName, string& asParentEntityName, string& asParentBoneName, float fPosX, float fPosY, float fPosZ, float fRotX, float fRotY, float fRotZ)
{
    iLuxProp *pChildProp = ToProp(GetEntity(asChildEntityName,eLuxEntityType_Prop,-1));
    if ( pChildProp == NULL )
    {
        Error("Could not find child prop '%s'\n", asChildEntityName.c_str());
        return;
    }

    iLuxEntity * pParentEntity = GetEntity(asParentEntityName, eLuxEntityType_LastEnum, -1);

    if ( pParentEntity == NULL )
    {
        Error("Could not find parent entity '%s'\n", asParentEntityName.c_str());
        return;
    }

    cMeshEntity * pChildMeshEntity = pChildProp->GetMeshEntity();

    if ( pChildMeshEntity == NULL )
    {
        Error("Child entity '%s' does not have a mesh entity\n", asChildEntityName.c_str());
        return;
    }

    cMeshEntity * pParentMeshEntity = pParentEntity->GetMeshEntity();

    if ( pParentMeshEntity == NULL )
    {
        Error("Parent entity '%s' does not have a mesh entity\n", asParentEntityName.c_str());
        return;
    }

    cBoneState * pParentBone = pParentMeshEntity->GetBoneStateFromName( asParentBoneName );

    if ( pParentBone == NULL )
    {
        Error("Did not find bone '%s' in parent entity '%s'\n", asParentBoneName.c_str(), asParentEntityName.c_str());
        return;
    }

    cMatrixf mtxTransform = cMath::MatrixRotate(cMath::Vector3ToRad(cVector3f(fRotX, fRotY, fRotZ)), eEulerRotationOrder_XYZ);
    mtxTransform.SetTranslation(cVector3f(fPosX, fPosY,fPosZ));

    pChildProp->SetParentBone(pParentBone, mtxTransform, asParentEntityName, asParentBoneName);
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::AttachPropToProp(string& asPropName, string& asAttachName, string& asAttachFile, float afPosX, float afPosY, float afPosZ, float afRotX, float afRotY, float afRotZ)
{
    tString asName = asPropName;

    cMatrixf mtxTransform = cMath::MatrixRotate(cMath::Vector3ToRad(cVector3f(afRotX, afRotY, afRotZ)), eEulerRotationOrder_XYZ);
    mtxTransform.SetTranslation(cVector3f(afPosX, afPosY, afPosZ));

    BEGIN_SET_PROPERTY(eLuxEntityType_Prop, -1)

    iLuxProp *pProp = ToProp(pEntity);
    pProp->AddAndAttachProp(asAttachName, asAttachFile, mtxTransform);

    END_SET_PROPERTY
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::AddAttachedPropToProp(string& asPropName, string& asAttachName, string& asAttachFile, float afPosX, float afPosY, float afPosZ, float afRotX, float afRotY, float afRotZ)
{
    Warning("AddAttachedPropToProp is deprecated, use AttachPropToProp instead!\n");

    //The Dark Descent uses the Z rotation as the Z position. There are mods that make up for it, so it
    //has to stay that way there. A Machine for Pigs has it fixed.
    float fPosZ = gpBase->IsMFP() ? afPosZ : afRotZ;
    AttachPropToProp(asPropName, asAttachName, asAttachFile, afPosX, afPosY, fPosZ, afRotX, afRotY, afRotZ);
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::RemoveAttachedPropFromProp(string& asPropName, string& asAttachName)
{
    tString asName = asPropName;

    BEGIN_SET_PROPERTY(eLuxEntityType_Prop, -1)

    iLuxProp *pProp = ToProp(pEntity);
    if(pProp->DestroyAttachedProp(asAttachName) == false)
    {
        Error("Could not find attached prop '%s' in '%s'\n", asPropName.c_str(), asAttachName.c_str());
    }

    END_SET_PROPERTY
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetLampCanBeLitByPlayer(string& asName, bool abLit)
{
    BEGIN_SET_PROPERTY(eLuxEntityType_Prop,eLuxPropType_Lamp)

    cLuxProp_Lamp *pLamp = ToLamp(pEntity);
    pLamp->SetCanBeLitByPlayer(abLit);

    END_SET_PROPERTY
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::FadeLampTo(string& asName, float afR, float afG, float afB, float afA, float afRadius, float afTime)
{
    BEGIN_SET_PROPERTY(eLuxEntityType_Prop,eLuxPropType_Lamp)

    cLuxProp_Lamp *pLamp = ToLamp(pEntity);

    pLamp->FadeTo(afR, afG, afB, afA, afRadius, afTime);

    END_SET_PROPERTY
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetLampLit(string& asName, bool abLit, bool abEffects)
{
    BEGIN_SET_PROPERTY(eLuxEntityType_Prop, eLuxPropType_Lamp)

    cLuxProp_Lamp *pLamp = ToLamp(pEntity);
    pLamp->SetLit(abLit, abEffects);

    END_SET_PROPERTY
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetSwingDoorLocked(string& asName, bool abLocked, bool abEffects)
{
    BEGIN_SET_PROPERTY(eLuxEntityType_Prop, eLuxPropType_SwingDoor)

    cLuxProp_SwingDoor *pSwingDoor = ToSwingDoor(pEntity);
    pSwingDoor->SetLocked(abLocked, abEffects);

    END_SET_PROPERTY
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetSwingDoorClosed(string& asName, bool abClosed, bool abEffects)
{
    BEGIN_SET_PROPERTY(eLuxEntityType_Prop, eLuxPropType_SwingDoor)

    cLuxProp_SwingDoor *pSwingDoor = ToSwingDoor(pEntity);
    pSwingDoor->SetClosed(abClosed, abEffects);

    END_SET_PROPERTY
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetSwingDoorDisableAutoClose(string& asName, bool abDisableAutoClose)
{
    BEGIN_SET_PROPERTY(eLuxEntityType_Prop, eLuxPropType_SwingDoor)

    cLuxProp_SwingDoor *pSwingDoor = ToSwingDoor(pEntity);
    pSwingDoor->SetDisableAutoClose(abDisableAutoClose);

    END_SET_PROPERTY
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetSwingDoorOpenAmount(string& asName, float afOpenAmount, float afDuration, bool abOpenTowardsMaxAngle)
{
    BEGIN_SET_PROPERTY(eLuxEntityType_Prop,eLuxPropType_SwingDoor)

    cLuxProp_SwingDoor *pSwingDoor = ToSwingDoor(pEntity);
    pSwingDoor->SetOpenAmount(afOpenAmount, afDuration, abOpenTowardsMaxAngle);

    END_SET_PROPERTY
}

//-----------------------------------------------------------------------

bool __stdcall cLuxScriptHandler::GetSwingDoorLocked(string &asName)
{
    cLuxProp_SwingDoor *pSwingDoor = ToSwingDoor(GetEntity(asName, eLuxEntityType_Prop, eLuxPropType_SwingDoor));
    if(pSwingDoor == NULL)
    {
        return false;
    }

    return pSwingDoor->GetLocked();
}

bool __stdcall cLuxScriptHandler::GetSwingDoorClosed(string &asName)
{
    cLuxProp_SwingDoor *pSwingDoor = ToSwingDoor(GetEntity(asName, eLuxEntityType_Prop, eLuxPropType_SwingDoor));
    if(pSwingDoor == NULL)
    {
        return false;
    }

    return pSwingDoor->GetClosed();
}

int __stdcall cLuxScriptHandler::GetSwingDoorState(string &asName)
{
    cLuxProp_SwingDoor *pSwingDoor = ToSwingDoor(GetEntity(asName, eLuxEntityType_Prop, eLuxPropType_SwingDoor));
    if(pSwingDoor == NULL)
    {
        return 0;
    }

    return pSwingDoor->GetDoorState();
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetLevelDoorLocked(string& asName, bool abLocked)
{
    BEGIN_SET_PROPERTY(eLuxEntityType_Prop, eLuxPropType_LevelDoor)

    cLuxProp_LevelDoor *pLevelDoor = ToLevelDoor(pEntity);
    pLevelDoor->SetLocked(abLocked);

    END_SET_PROPERTY
}

void __stdcall cLuxScriptHandler::SetLevelDoorLockedSound(string& asName, string& asSound)
{
    BEGIN_SET_PROPERTY(eLuxEntityType_Prop, eLuxPropType_LevelDoor)

    cLuxProp_LevelDoor *pLevelDoor = ToLevelDoor(pEntity);
    pLevelDoor->SetLockedSound(asSound);

    END_SET_PROPERTY
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetLevelDoorLockedText(string& asName, string& asTextCat, string& asTextEntry)
{
    BEGIN_SET_PROPERTY(eLuxEntityType_Prop, eLuxPropType_LevelDoor)

    cLuxProp_LevelDoor *pLevelDoor = ToLevelDoor(pEntity);
    pLevelDoor->SetLockedText(asTextCat, asTextEntry);

    END_SET_PROPERTY
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetPropObjectStuckState(string& asName, int alState)
{
    BEGIN_SET_PROPERTY(eLuxEntityType_Prop, eLuxPropType_Object)

    cLuxProp_Object *pObject = ToObject(pEntity);
    pObject->SetStuckState(alState);

    END_SET_PROPERTY
}

void __stdcall cLuxScriptHandler::SetWheelAngle(string& asName, float afAngle, bool abAutoMove)
{
    BEGIN_SET_PROPERTY(eLuxEntityType_Prop, eLuxPropType_Wheel)

    cLuxProp_Wheel *pWheel = ToWheel(pEntity);
    pWheel->SetAngle(afAngle, abAutoMove);

    END_SET_PROPERTY
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetWheelStuckState(string& asName, int alState, bool afEffects)
{
    BEGIN_SET_PROPERTY(eLuxEntityType_Prop, eLuxPropType_Wheel)

    cLuxProp_Wheel *pWheel = ToWheel(pEntity);
    pWheel->SetStuckState(alState, afEffects);

    END_SET_PROPERTY
}

//-----------------------------------------------------------------------


void __stdcall cLuxScriptHandler::SetLeverStuckState(string& asName, int alState, bool afEffects)
{
    BEGIN_SET_PROPERTY(eLuxEntityType_Prop, eLuxPropType_Lever)

    cLuxProp_Lever *pLever = ToLever(pEntity);
    pLever->SetStuckState(alState, afEffects);

    END_SET_PROPERTY
}
//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetWheelInteractionDisablesStuck(string& asName, bool abX)
{
    BEGIN_SET_PROPERTY(eLuxEntityType_Prop, eLuxPropType_Wheel)

    cLuxProp_Wheel *pWheel = ToWheel(pEntity);
    pWheel->SetInteractionDisablesStuck(abX);

    END_SET_PROPERTY
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetLeverInteractionDisablesStuck(string& asName, bool abX)
{
    BEGIN_SET_PROPERTY(eLuxEntityType_Prop, eLuxPropType_Lever)

    cLuxProp_Lever *pLever = ToLever(pEntity);
    pLever->SetInteractionDisablesStuck(abX);

    END_SET_PROPERTY
}

//-----------------------------------------------------------------------

int __stdcall cLuxScriptHandler::GetLeverState(string& asName)
{
    cLuxProp_Lever *pLever = ToLever(GetEntity(asName, eLuxEntityType_Prop, eLuxPropType_Lever));
    if(pLever == NULL)
    {
        return 0;
    }

    return pLever->GetLeverState();
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetMultiSliderStuckState(string& asName, int alStuckState, bool abEffects)
{
    BEGIN_SET_PROPERTY(eLuxEntityType_Prop, eLuxPropType_MultiSlider)

    cLuxProp_MultiSlider *pSlider = ToMultiSlider(pEntity);
    pSlider->SetStuckState(alStuckState, abEffects);

    END_SET_PROPERTY
}

void __stdcall cLuxScriptHandler::SetMultiSliderCallback(string& asName, string& asCallback)
{
    BEGIN_SET_PROPERTY(eLuxEntityType_Prop, eLuxPropType_MultiSlider)

    cLuxProp_MultiSlider *pSlider = ToMultiSlider(pEntity);
    pSlider->SetChangeStateCallback(asCallback);

    END_SET_PROPERTY
}


//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetButtonSwitchedOn(string& asName, bool abSwitchedOn, bool abEffects)
{
    BEGIN_SET_PROPERTY(eLuxEntityType_Prop, eLuxPropType_Button)

    cLuxProp_Button *pButton = ToButton(pEntity);
    pButton->SetSwitchedOn(abSwitchedOn, abEffects);

    END_SET_PROPERTY
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetButtonCanBeSwitchedOn(string& asName, bool abCanBeSwitchedOn)
{
    BEGIN_SET_PROPERTY(eLuxEntityType_Prop,eLuxPropType_Button)

    cLuxProp_Button *pButton = ToButton(pEntity);
    pButton->SetCanBeSwitchedOn(abCanBeSwitchedOn);

    END_SET_PROPERTY
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetButtonCanBeSwitchedOff(string& asName, bool abCanBeSwitchedOff)
{
    BEGIN_SET_PROPERTY(eLuxEntityType_Prop,eLuxPropType_Button)

    cLuxProp_Button *pButton = ToButton(pEntity);
    pButton->SetCanBeSwitchedOff(abCanBeSwitchedOff);

    END_SET_PROPERTY
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetAllowStickyAreaAttachment(bool abX)
{
    cLuxArea_Sticky::SetAllowAttachment(abX);
}

void __stdcall cLuxScriptHandler::AttachPropToStickyArea(string& asAreaName, string& asProp)
{
    cLuxArea_Sticky *pStickyArea = ToStickyArea(GetEntity(asAreaName, eLuxEntityType_Area, eLuxAreaType_Sticky));
    iLuxProp *pProp = ToProp(GetEntity(asProp, eLuxEntityType_Prop, -1));

    if(pProp == NULL || pStickyArea == NULL)
    {
        return;
    }

    pStickyArea->AttachBody(pProp->GetMainBody() ? pProp->GetMainBody() : pProp->GetBody(0));
}

void __stdcall cLuxScriptHandler::AttachAreaToProp(string& asAreaName, string& asProp, int alBody)
{
    iLuxArea *pArea = ToArea(GetEntity(asAreaName,eLuxEntityType_Area,-1));

    if(pArea==NULL)
    {
#if 1
        Error("AttachAreaToProp: could not find area '%s'\n", asAreaName.c_str());
#endif
        return;
    }

    pArea->AttachToBody(asProp, alBody);
}

void __stdcall cLuxScriptHandler::AttachBodyToStickyArea(string& asAreaName, string& asBody)
{
    cLuxArea_Sticky *pStickyArea = ToStickyArea(GetEntity(asAreaName, eLuxEntityType_Area, eLuxAreaType_Sticky));
    if(pStickyArea == NULL)
    {
        return;
    }

    cLuxMap *pMap = gpBase->mpMapHandler->GetCurrentMap();
    iPhysicsBody *pBody = pMap->GetPhysicsWorld()->GetBody(asBody);
    if(pBody == NULL)
    {
        Error("Could not find body '%s'\n", asBody.c_str());
        return;
    }

    pStickyArea->AttachBody(pBody);
}

void __stdcall cLuxScriptHandler::DetachFromStickyArea(string& asAreaName)
{
    cLuxArea_Sticky *pStickyArea = ToStickyArea(GetEntity(asAreaName, eLuxEntityType_Area, eLuxAreaType_Sticky));

    if(pStickyArea)
    {
        pStickyArea->DetachBody();
    }
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetNPCAwake(string& asName, bool abAwake, bool abEffects)
{
    BEGIN_SET_PROPERTY(eLuxEntityType_Prop, eLuxPropType_NPC)

    cLuxProp_NPC *pNPC = ToNPC(pEntity);
    pNPC->SetAwake(abAwake, abEffects);

    END_SET_PROPERTY
}

void __stdcall cLuxScriptHandler::SetNPCFollowPlayer(string& asName, bool abX)
{
    BEGIN_SET_PROPERTY(eLuxEntityType_Prop, eLuxPropType_NPC)

    cLuxProp_NPC *pNPC = ToNPC(pEntity);
    pNPC->SetFollowPlayer(abX);

    END_SET_PROPERTY
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::ChangeEnemyPose(string& asName, string& asPoseType)
{
    eLuxEnemyPoseType pose = eLuxEnemyPoseType_LastEnum;
    if(asPoseType == "Biped")
    {
        pose =eLuxEnemyPoseType_Biped;
    }
    else if(asPoseType == "Quadruped")
    {
        pose =eLuxEnemyPoseType_Quadruped;
    }

    if(pose == eLuxEnemyPoseType_LastEnum)
    {
        Error("Could not set pose '%s' for enemy '%s'. Pose does not exist!\n", asPoseType.c_str(), asName.c_str());
        return;
    }

    BEGIN_SET_PROPERTY(eLuxEntityType_Enemy,-1)

    iLuxEnemy *pEnemy = ToEnemy(pEntity);
    pEnemy->ChangePose(pose);

    END_SET_PROPERTY
}

void __stdcall cLuxScriptHandler::SetEnemyMoveType(string& asName, string& asMoveType)
{
    /*eLuxEnemyMoveType moveType = eLuxEnemyMoveType_WalkBiped;

    if ( asMoveType == "WalkBiped" )
    {
    	moveType = eLuxEnemyMoveType_WalkBiped;
    }
    else if ( asMoveType == "RunBiped" )
    {
    	moveType = eLuxEnemyMoveType_RunBiped;
    }
    else if ( asMoveType == "WalkQuadruped" )
    {
    	moveType = eLuxEnemyMoveType_WalkQuadruped;
    }
    else if ( asMoveType == "RunQuadruped" )
    {
    	moveType = eLuxEnemyMoveType_RunQuadruped;
    }
    else if ( asMoveType == "JogQuadruped" )
    {
    	moveType = eLuxEnemyMoveType_JogQuadruped;
    }
    else if ( asMoveType == "ChargeBiped" )
    {
    	moveType = eLuxEnemyMoveType_ChargeBiped;
    }
    else if ( asMoveType == "FleeBiped" )
    {
    	moveType = eLuxEnemyMoveType_FleeBiped;
    }

    BEGIN_SET_PROPERTY(eLuxEntityType_Enemy,-1)

    	iLuxEnemy *pEnemy = ToEnemy(pEntity);
    	pEnemy->SetNativeMoveType(moveType);

    END_SET_PROPERTY*/
}

//-----------------------------------------------------------------------

int __stdcall cLuxScriptHandler::GetEnemyState(string& asName)
{
    iLuxEnemy *pEnemy = ToEnemy(GetEntity(asName, eLuxEntityType_Enemy, -1));
    if( pEnemy==NULL )
    {
        Error("Can't find enemy '%s'!\n", asName.c_str());
        return 0;
    }

    return pEnemy->GetCurrentEnemyState();
}

//-----------------------------------------------------------------------

string& __stdcall cLuxScriptHandler::GetEnemyStateName(string& asName)
{
    iLuxEnemy *pEnemy = ToEnemy(GetEntity(asName, eLuxEntityType_Enemy, -1));
    if( pEnemy==NULL )
    {
        Error("Can't find enemy '%s'!\n", asName.c_str());
        return gsScriptNull;
    }

    return pEnemy->GetCurrentEnemyStateName();
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetManPigType(string& asName, string& asManPigType)
{
    /*eLuxEnemyPigType manPigType = eLuxEnemyPigType_Rod;

    if ( asManPigType == "Rod" )
    {
    	manPigType = eLuxEnemyPigType_Rod;
    }
    else if ( asManPigType == "Jane" )
    {
    	manPigType = eLuxEnemyPigType_Jane;
    }
    else if ( asManPigType == "Freddy" )
    {
    	manPigType = eLuxEnemyPigType_Freddy;
    }

    BEGIN_SET_PROPERTY(eLuxEntityType_Enemy,-1)

    	cLuxEnemy_ManPig *pEnemy = ToManPig(pEntity);
    	pEnemy->SetManPigType( manPigType );

    END_SET_PROPERTY*/
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SendEnemyTimeOut(string& asName, float afTimeOut )
{
    BEGIN_SET_PROPERTY(eLuxEntityType_Enemy,-1)

    iLuxEnemy *pEnemy = ToEnemy(pEntity);
    pEnemy->SendMessage(eLuxEnemyMessage_TimeOut, afTimeOut);

    END_SET_PROPERTY
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::StopAnimationAndContinue(string& asName, float afTimeOut )
{
    BEGIN_SET_PROPERTY(eLuxEntityType_Enemy,-1)

    iLuxEnemy *pEnemy = ToEnemy(pEntity);
    pEnemy->SendMessage(eLuxEnemyMessage_StopPatrolAnimation, afTimeOut);

    END_SET_PROPERTY
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::PlayScriptedAnimation(string& asName, string& asAnimationName, bool abLoopAnimation)
{
    BEGIN_SET_PROPERTY(eLuxEntityType_Enemy,-1)

    iLuxEnemy *pEnemy = ToEnemy(pEntity);
    pEnemy->PlayScriptedAnimation(asAnimationName, abLoopAnimation);

    END_SET_PROPERTY
}

void __stdcall cLuxScriptHandler::SetEnemyBlind(string& asName, bool abX)
{
    BEGIN_SET_PROPERTY(eLuxEntityType_Enemy,-1)

    iLuxEnemy *pEnemy = ToEnemy(pEntity);
    pEnemy->SetBlind(abX);

    END_SET_PROPERTY
}

void __stdcall cLuxScriptHandler::SetEnemyDeaf(string& asName, bool abX)
{
    BEGIN_SET_PROPERTY(eLuxEntityType_Enemy,-1)

    iLuxEnemy *pEnemy = ToEnemy(pEntity);
    pEnemy->SetDeaf(abX);

    END_SET_PROPERTY
}

void __stdcall cLuxScriptHandler::SetEnemyRunning(string& asName, bool abX)
{
    BEGIN_SET_PROPERTY(eLuxEntityType_Enemy,-1)

    iLuxEnemy *pEnemy = ToEnemy(pEntity);
    pEnemy->SetForceRunning(abX);

    END_SET_PROPERTY
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetTeslaPigFadeDisabled(string& asName, bool abX)
{
    BEGIN_SET_PROPERTY(eLuxEntityType_Enemy,-1)

    cLuxEnemy_ManPig *pEnemy = ToManPig(pEntity);
    if (!pEnemy)
    {
        continue;
    }
    pEnemy->SetTeslaFadeDisabled(abX);

    END_SET_PROPERTY
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetTeslaPigSoundDisabled(string& asName, bool abX)
{
    BEGIN_SET_PROPERTY(eLuxEntityType_Enemy,-1)

    cLuxEnemy_ManPig *pEnemy = ToManPig(pEntity);
    if (!pEnemy)
    {
        continue;
    }
    pEnemy->SetTeslaSoundDisabled(abX);

    END_SET_PROPERTY
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetTeslaPigEasyEscapeDisabled(string& asName, bool abX)
{
    BEGIN_SET_PROPERTY(eLuxEntityType_Enemy,-1)

    cLuxEnemy_ManPig *pEnemy = ToManPig(pEntity);
    if (!pEnemy)
    {
        continue;
    }
    pEnemy->SetTeslaEasyEscapeDisabled(abX);

    END_SET_PROPERTY
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::ForceTeslaPigSighting(string& asName)
{
    BEGIN_SET_PROPERTY(eLuxEntityType_Enemy,-1)

    cLuxEnemy_ManPig *pEnemy = ToManPig(pEntity);
    if (!pEnemy)
    {
        continue;
    }
    pEnemy->ForceTeslaSighting();

    END_SET_PROPERTY
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetEnemyDisabled(string& asName, bool abDisabled)
{
    BEGIN_SET_PROPERTY(eLuxEntityType_Enemy, -1)

    iLuxEnemy *pEnemy = ToEnemy(pEntity);
    pEnemy->SetDisabled(abDisabled);

    END_SET_PROPERTY
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetEnemyActivationDistance(string& asName, float afX)
{
    BEGIN_SET_PROPERTY(eLuxEntityType_Enemy,-1)

    iLuxEnemy *pEnemy = ToEnemy(pEntity);
    pEnemy->SetActivationDistance(afX);

    END_SET_PROPERTY
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetEnemyIsHallucination(string& asName, bool abX)
{
    BEGIN_SET_PROPERTY(eLuxEntityType_Enemy, -1)

    iLuxEnemy *pEnemy = ToEnemy(pEntity);
    pEnemy->SetHallucination(abX);

    END_SET_PROPERTY
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::FadeEnemyToSmoke(string& asName, bool abPlaySound)
{
    BEGIN_SET_PROPERTY(eLuxEntityType_Enemy, -1)

    iLuxEnemy *pEnemy = ToEnemy(pEntity);
    pEnemy->FadeToSmoke(abPlaySound);

    END_SET_PROPERTY
}

void __stdcall cLuxScriptHandler::ShowEnemyPlayerPosition(string& asName)
{
    BEGIN_SET_PROPERTY(eLuxEntityType_Enemy, -1)

    iLuxEnemy *pEnemy = ToEnemy(pEntity);
    pEnemy->ShowPlayerPosition();

    eLuxEnemyState state = pEnemy->GetCurrentEnemyState();
    if(    state != eLuxEnemyState_Hunt &&
            state != eLuxEnemyState_HuntPause &&
            state != eLuxEnemyState_AttackMeleeLong &&
            state != eLuxEnemyState_AttackMeleeShort &&
            state != eLuxEnemyState_BreakDoor)
    {
        pEnemy->ChangeState(eLuxEnemyState_Hunt);
    }

    END_SET_PROPERTY
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::ForceEnemyWaitState(string& asName)
{
    BEGIN_SET_PROPERTY(eLuxEntityType_Enemy,-1)

    iLuxEnemy *pEnemy = ToEnemy(pEntity);
    pEnemy->ChangeState(eLuxEnemyState_Wait);

    END_SET_PROPERTY
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::AlertEnemyOfPlayerPresence(string& asName)
{
    BEGIN_SET_PROPERTY(eLuxEntityType_Enemy, -1)

    iLuxEnemy *pEnemy = ToEnemy(pEntity);
    pEnemy->ShowPlayerPosition();

    eLuxEnemyState state = pEnemy->GetCurrentEnemyState();
    if(    state != eLuxEnemyState_Hunt &&
            state != eLuxEnemyState_AttackMeleeLong &&
            state != eLuxEnemyState_AttackMeleeShort &&
            state != eLuxEnemyState_BreakDoor)
    {
        pEnemy->ChangeState(eLuxEnemyState_Search);
    }

    END_SET_PROPERTY
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetEnemyDisableTriggers(string& asName, bool abX)
{
    BEGIN_SET_PROPERTY(eLuxEntityType_Enemy, -1)

    iLuxEnemy *pEnemy = ToEnemy(pEntity);
    pEnemy->SetDisableTriggers(abX);

    END_SET_PROPERTY
}

//-----------------------------------------------------------------------

/**
 * atrim: An enemy without patrol nodes roams around the path nodes (exploring places it has not been to
 * lately) instead of standing still. Patrol nodes still come first. Can also be set with a "Roaming"
 * variable in the enemy's .ent file or on the entity in the map.
 */
void __stdcall cLuxScriptHandler::SetEnemyRoaming(string& asName, bool abX)
{
    BEGIN_SET_PROPERTY(eLuxEntityType_Enemy, -1)

    iLuxEnemy *pEnemy = ToEnemy(pEntity);
    pEnemy->SetRoaming(abX);

    END_SET_PROPERTY
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::AddEnemyPatrolNode(string& asName, string& asNodeName, float afWaitTime, string& asAnimation, bool abLoopAnimation)
{
    BEGIN_SET_PROPERTY(eLuxEntityType_Enemy, -1)

    iLuxEnemy *pEnemy = ToEnemy(pEntity);
    cAINodeContainer *pAINodeCont = pEnemy->GetPathFinder()->GetNodeContainer();
    if(pAINodeCont == NULL)
    {
        Error("There is no node container in enemy '%s'! (probably no nodes in map!)\n", pEnemy->GetName().c_str());
        continue;
    }

    cAINode *pNode = pAINodeCont->GetNodeFromName(asNodeName);

    if(pNode == NULL)
    {
        Error("Could not find node '%s' for enemy '%s'\n", asNodeName.c_str(), pEntity->GetName().c_str());
        continue;
    }

    pEnemy->AddPatrolNode(pNode, afWaitTime, asAnimation, abLoopAnimation);

    END_SET_PROPERTY
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::AddEnemyPatrolNodeLegacy(string& asName, string& asNodeName, float afWaitTime, string& asAnimation)
{
    AddEnemyPatrolNode(asName, asNodeName, afWaitTime, asAnimation, true);
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::ClearEnemyPatrolNodes(string& asName)
{
    BEGIN_SET_PROPERTY(eLuxEntityType_Enemy, -1)

    iLuxEnemy *pEnemy = ToEnemy(pEntity);
    pEnemy->ClearPatrolNodes();

    END_SET_PROPERTY
}

void __stdcall cLuxScriptHandler::PlayEnemyAnimation(string & asName, string & asAnimName, bool abLoop, float afFadeTime)
{
    BEGIN_SET_PROPERTY(eLuxEntityType_Enemy,-1)

    iLuxEnemy *pEnemy = ToEnemy(pEntity);
    pEnemy->ClearPatrolNodes();
    pEnemy->PlayAnim(asAnimName, abLoop, afFadeTime);

    END_SET_PROPERTY
}

void __stdcall cLuxScriptHandler::TeleportEnemyToNode(string & asName, string & asNodeName, bool abChangeY)
{
    BEGIN_SET_PROPERTY(eLuxEntityType_Enemy, -1)

    iLuxEnemy *pEnemy = ToEnemy(pEntity);
    cAINode *pNode = pEnemy->GetPathFinder()->GetNodeContainer()->GetNodeFromName(asNodeName);
    if(pNode == NULL)
    {
        Error("Could not find node '%s' for enemy '%s'\n", asNodeName.c_str(), pEnemy->GetName().c_str());
        continue;
    }

    cVector3f vNodePos = pNode->GetPosition();
    if(abChangeY == false)
    {
        vNodePos.y = pEnemy->GetCharacterBody()->GetFeetPosition().y;
    }

    pEnemy->GetCharacterBody()->SetFeetPosition(vNodePos);

    END_SET_PROPERTY
}

//-----------------------------------------------------------------------

float __stdcall cLuxScriptHandler::GetEnemyPlayerDistance(string & asEnemyName)
{
    iLuxEnemy *pEnemy = ToEnemy(GetEntity(asEnemyName, eLuxEntityType_Enemy, -1));
    if( pEnemy==NULL )
    {
        Error("Can't find enemy '%s'!\n", asEnemyName.c_str());
        return 0;
    }

    return pEnemy->DistToPlayer();
}


bool __stdcall cLuxScriptHandler::GetPlayerCanSeeEnemy(string & asEnemyName)
{
    iLuxEnemy *pEnemy = ToEnemy(GetEntity(asEnemyName, eLuxEntityType_Enemy, -1));
    if( pEnemy==NULL )
    {
        Error("Can't find enemy '%s'!\n", asEnemyName.c_str());
        return false;
    }

    return pEnemy->GetIsSeenByPlayer();
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetMoveObjectState(string& asName, float afState)
{
    BEGIN_SET_PROPERTY(eLuxEntityType_Prop, eLuxPropType_MoveObject)

    cLuxProp_MoveObject *pMoveObj = ToMoveObject(pEntity);
    pMoveObj->MoveToState(afState);

    END_SET_PROPERTY
}

void __stdcall cLuxScriptHandler::SetMoveObjectStateExt(string& asName, float afState, float afAcc, float afMaxSpeed, float afSlowdownDist, bool abResetSpeed)
{
    BEGIN_SET_PROPERTY(eLuxEntityType_Prop, eLuxPropType_MoveObject)

    cLuxProp_MoveObject *pMoveObj = ToMoveObject(pEntity);
    pMoveObj->MoveToState(afState, afAcc, afMaxSpeed, afSlowdownDist, abResetSpeed);

    END_SET_PROPERTY
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::TeleportEnemyToEntity(string & asName, string & asTargetEntity, string & asTargetBody, bool abChangeY)
{
    BEGIN_SET_PROPERTY(eLuxEntityType_Enemy, -1)

    iLuxEnemy *pEnemy = ToEnemy(pEntity);
    iLuxEntity *pTargetEntity = GetEntity(asTargetEntity, eLuxEntityType_LastEnum, -1);
    if(pTargetEntity == NULL)
    {
        Error("Could not find entity '%s' for enemy '%s' to be teleported to.\n", asTargetEntity.c_str(), pEnemy->GetName().c_str());
        continue;
    }

    cVector3f vTargetPos;
    if (pTargetEntity->GetEntityType() == eLuxEntityType_Enemy)
    {
        vTargetPos = ToEnemy(pTargetEntity)->GetCharacterBody()->GetFeetPosition();
    }
    else
    {
        iPhysicsBody* pTargetBody = GetBodyInEntity(pTargetEntity, asTargetBody);
        if (pTargetBody == NULL)
        {
            return;
        }

        vTargetPos = pTargetBody->GetWorldPosition();
    }
    if(abChangeY == false)
    {
        vTargetPos.y = pEnemy->GetCharacterBody()->GetFeetPosition().y;
    }

    pEnemy->GetCharacterBody()->SetFeetPosition(vTargetPos);

    END_SET_PROPERTY
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::ChangeManPigPose(string& asName, string& asPoseType)
{
    eLuxEnemyPoseType pose = eLuxEnemyPoseType_LastEnum;
    if(asPoseType == "Biped")
    {
        pose = eLuxEnemyPoseType_Biped;
    }
    else if(asPoseType == "Quadruped")
    {
        pose = eLuxEnemyPoseType_Quadruped;
    }

    if(pose == eLuxEnemyPoseType_LastEnum)
    {
        Error("Could not set pose '%s' for enemy '%s'. Pose does not exist!\n", asPoseType.c_str(), asName.c_str());
        return;
    }

    BEGIN_SET_PROPERTY(eLuxEntityType_Enemy, -1)

    cLuxEnemy_ManPig *pEnemy = ToManPig(pEntity);
    if (!pEnemy)
    {
        continue;
    }
    pEnemy->ChangePose(pose);

    END_SET_PROPERTY
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetPropHealth(string& asName, float afHealth)
{
    BEGIN_SET_PROPERTY(eLuxEntityType_Prop, -1)

    iLuxProp *pProp = ToProp(pEntity);
    pProp->SetHealth(afHealth);

    END_SET_PROPERTY
}

void __stdcall cLuxScriptHandler::AddPropHealth(string& asName, float afHealth)
{
    BEGIN_SET_PROPERTY(eLuxEntityType_Prop, -1)

    iLuxProp *pProp = ToProp(pEntity);
    pProp->SetHealth(pProp->GetHealth() + afHealth);

    END_SET_PROPERTY
}

float __stdcall cLuxScriptHandler::GetPropHealth(string& asName)
{
    iLuxProp *pProp = ToProp(GetEntity(asName, eLuxEntityType_Prop, -1));
    if(pProp == NULL)
    {
        return 0;
    }

    return pProp->GetHealth();
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::ResetProp(string& asName)
{
    BEGIN_SET_PROPERTY(eLuxEntityType_Prop, -1)

    iLuxProp *pProp = ToProp(pEntity);
    pProp->ResetProperties();

    END_SET_PROPERTY
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::PlayPropAnimation(string& asProp, string& asAnimation, float afFadeTime, bool abLoop, string &asCallback)
{
    tString asName = asProp;
    BEGIN_SET_PROPERTY(eLuxEntityType_Prop, -1)

    iLuxProp *pProp = ToProp(pEntity);
    pProp->PlayAnimation(asAnimation, afFadeTime, abLoop, asCallback);

    END_SET_PROPERTY
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::StopPropAnimation(string& asProp)
{
    tString asName = asProp;
    BEGIN_SET_PROPERTY(eLuxEntityType_Prop, -1)

    iLuxProp *pProp = ToProp(pEntity);
    pProp->StopAnimation();

    END_SET_PROPERTY
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::PlayCurrentAnimation(string& asProp, float afFadeTime, bool abLoop)
{
    tString asName = asProp;
    BEGIN_SET_PROPERTY(eLuxEntityType_Prop, -1)

    iLuxProp *pProp = ToProp(pEntity);
    pProp->PlayCurrentAnimation(afFadeTime, abLoop);

    END_SET_PROPERTY
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::PauseCurrentAnimation(string& asProp, float afFadeTime)
{
    tString asName = asProp;
    BEGIN_SET_PROPERTY(eLuxEntityType_Prop, -1)

    iLuxProp *pProp = ToProp(pEntity);
    pProp->PauseCurrentAnimation(afFadeTime);

    END_SET_PROPERTY
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetPropAnimationSpeed(string& asProp, float afSpeed)
{
    tString asName = asProp;
    BEGIN_SET_PROPERTY(eLuxEntityType_Prop, -1)

    iLuxProp *pProp = ToProp(pEntity);
    pProp->SetAnimationSpeed(afSpeed);

    END_SET_PROPERTY
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetPropAnimationPosition(string& asProp, float afPos)
{
    tString asName = asProp;
    BEGIN_SET_PROPERTY(eLuxEntityType_Prop, -1)

    iLuxProp *pProp = ToProp(pEntity);
    pProp->SetAnimationPosition(afPos);

    END_SET_PROPERTY
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::AddEntityCollideCallback(string& asName, string& asChildName, string& asFunction, bool abDeleteOnCollide, int alStates)
{
    iLuxEntity* pChild = GetEntity(asChildName, eLuxEntityType_LastEnum, -1);
    if(pChild == NULL)
    {
        return;
    }
    if(asName == "Player")
    {
        gpBase->mpPlayer->AddCollideCallback(pChild, asFunction, abDeleteOnCollide, alStates);
    }
    else
    {
        BEGIN_SET_PROPERTY(eLuxEntityType_LastEnum, -1)

        pEntity->AddCollideCallback(pChild, asFunction, abDeleteOnCollide, alStates);

        END_SET_PROPERTY
    }
}

void __stdcall cLuxScriptHandler::RemoveEntityCollideCallback(string& asName, string& asChildName)
{
    //Just to check so entity exist!
    GetEntity(asChildName, eLuxEntityType_LastEnum, -1);

    if(asName == "Player")
    {
        gpBase->mpPlayer->RemoveCollideCallback(asChildName);
    }
    else
    {
        BEGIN_SET_PROPERTY(eLuxEntityType_LastEnum, -1)

        pEntity->RemoveCollideCallback(asChildName);

        END_SET_PROPERTY
    }
}

//-----------------------------------------------------------------------

cVector3f VecToCoordSystem(iPhysicsBody *apBody, const cVector3f& avVec, const tString& asCoordSystem)
{
    if(cString::ToLowerCase(asCoordSystem) == "local")
    {
        return cMath::MatrixMul(apBody->GetLocalMatrix().GetRotation(), avVec);
    }
    else
    {
        return avVec;
    }
}

void __stdcall cLuxScriptHandler::AddPropForce(string& asName, float afX, float afY, float afZ, string& asCoordSystem)
{
    BEGIN_SET_PROPERTY(eLuxEntityType_Prop,-1)

    iLuxProp* pProp = ToProp(pEntity);
    if(pProp == NULL)
    {
        return;
    }
    cVector3f vVec(afX, afY, afZ);

    for(int i = 0; i < pProp->GetBodyNum(); ++i)
    {
        iPhysicsBody *pBody = pProp->GetBody(i);
        pBody->AddForce(VecToCoordSystem(pBody, vVec, asCoordSystem));
    }

    END_SET_PROPERTY
}

void __stdcall cLuxScriptHandler::AddPropImpulse(string& asName, float afX, float afY, float afZ, string& asCoordSystem)
{
    BEGIN_SET_PROPERTY(eLuxEntityType_Prop,-1)

    iLuxProp* pProp = ToProp(pEntity);
    if(pProp==NULL)
    {
        return;
    }
    cVector3f vVec(afX, afY, afZ);

    for(int i=0; i<pProp->GetBodyNum(); ++i)
    {
        iPhysicsBody *pBody = pProp->GetBody(i);
        pBody->AddImpulse(VecToCoordSystem(pBody, vVec, asCoordSystem));
    }
    END_SET_PROPERTY
}

void __stdcall cLuxScriptHandler::StartPhoneRinging(string & asName)
{
    // Only match PhoneBox props, so other prop types are never cast to a phone
    BEGIN_SET_PROPERTY(eLuxEntityType_Prop, eLuxPropType_PhoneBox)

    cLuxProp_PhoneBox *pPhone = static_cast<cLuxProp_PhoneBox*>(pEntity);
    pPhone->StartRinging();

    END_SET_PROPERTY
}

void __stdcall cLuxScriptHandler::StopPhoneRinging(string & asName)
{
    // Only match PhoneBox props, so other prop types are never cast to a phone
    BEGIN_SET_PROPERTY(eLuxEntityType_Prop, eLuxPropType_PhoneBox)

    cLuxProp_PhoneBox *pPhone = static_cast<cLuxProp_PhoneBox*>(pEntity);
    pPhone->StopRinging();

    END_SET_PROPERTY
}

void __stdcall cLuxScriptHandler::HangUpPhone(string & asName)
{
    // Only match PhoneBox props, so other prop types are never cast to a phone
    BEGIN_SET_PROPERTY(eLuxEntityType_Prop, eLuxPropType_PhoneBox)

    cLuxProp_PhoneBox *pPhone = static_cast<cLuxProp_PhoneBox*>(pEntity);
    pPhone->HangUp();

    END_SET_PROPERTY
}

void __stdcall cLuxScriptHandler::AddBodyForce(string& asName, float afX, float afY, float afZ, string& asCoordSystem)
{
    cLuxMap *pMap = gpBase->mpMapHandler->GetCurrentMap();
    iPhysicsBody *pBody = pMap->GetPhysicsWorld()->GetBody(asName);
    if(pBody == NULL)
    {
        Error("Could not find body '%s'!\n", asName.c_str());
        return;
    }
    cVector3f vVec(afX, afY, afZ);

    pBody->AddForce(VecToCoordSystem(pBody, vVec, asCoordSystem));

}

void __stdcall cLuxScriptHandler::AddBodyImpulse(string& asName, float afX, float afY, float afZ, string& asCoordSystem)
{
    cLuxMap *pMap = gpBase->mpMapHandler->GetCurrentMap();
    iPhysicsBody *pBody = pMap->GetPhysicsWorld()->GetBody(asName);
    if(pBody == NULL)
    {
        Error("Could not find body '%s'!\n", asName.c_str());
        return;
    }
    cVector3f vVec(afX, afY, afZ);

    pBody->AddImpulse(VecToCoordSystem(pBody, vVec, asCoordSystem));
}

void __stdcall cLuxScriptHandler::BreakJoint(string& asName)
{
    cLuxMap *pMap = gpBase->mpMapHandler->GetCurrentMap();
    iPhysicsJoint *pJoint = pMap->GetPhysicsWorld()->GetJoint(asName);
    if(pJoint == NULL)
    {
        Error("Could not find joint '%s'!\n", asName.c_str());
        return;
    }

    pJoint->Break();
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetBodyMass(string& asName, float afMass)
{
    cLuxMap *pMap = gpBase->mpMapHandler->GetCurrentMap();
    iPhysicsBody *pBody = pMap->GetPhysicsWorld()->GetBody(asName);
    if(pBody == NULL)
    {
        Error("Could not find body '%s'!\n", asName.c_str());
        return;
    }

    pBody->SetMass(afMass);
}

//-----------------------------------------------------------------------

float __stdcall cLuxScriptHandler::GetBodyMass(string& asName)
{
    cLuxMap *pMap = gpBase->mpMapHandler->GetCurrentMap();
    iPhysicsBody *pBody = pMap->GetPhysicsWorld()->GetBody(asName);
    if(pBody == NULL)
    {
        Error("Could not find body '%s'!\n", asName.c_str());
        return 0;
    }

    return pBody->GetMass();
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::InteractConnectPropWithRope(    string& asName, string& asPropName, string& asRopeName, bool abInteractOnly,
        float afSpeedMul, float afMinSpeed, float afMaxSpeed,
        bool abInvert, int alStatesUsed)
{
    cLuxMap *pMap = gpBase->mpMapHandler->GetCurrentMap();
    iPhysicsWorld *pPhysicsWorld = pMap->GetPhysicsWorld();

    iLuxProp *pProp = ToProp(GetEntity(asPropName, eLuxEntityType_Prop, -1));
    if(pProp == NULL)
    {
        return;
    }

    iPhysicsRope *pRope = pPhysicsWorld->GetRope(asRopeName);
    if(pRope == NULL)
    {
        Error("Could not find rope '%s'!\n", asRopeName.c_str());
        return;
    }

    cLuxInteractConnection_Rope *pConnection = hplNew(cLuxInteractConnection_Rope, (asName, pProp, pRope, afSpeedMul,
        -cMath::Abs(afMinSpeed), cMath::Abs(afMaxSpeed),
        abInvert, alStatesUsed));
    pConnection->SetInteractionOnly(abInteractOnly);

    pProp->AddInteractConnection(pConnection);
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::InteractConnectPropWithMoveObject(    string& asName, string& asPropName, string& asMoveObjectName, bool abInteractOnly,
        bool abInvert, int alStatesUsed)
{
    iLuxProp *pProp = ToProp(GetEntity(asPropName, eLuxEntityType_Prop, -1));
    if(pProp == NULL)
    {
        return;
    }

    cLuxProp_MoveObject *pSwingDoor = ToMoveObject(GetEntity(asMoveObjectName, eLuxEntityType_Prop, eLuxPropType_MoveObject));
    if(pSwingDoor == NULL)
    {
        return;
    }

    cLuxInteractConnection_MoveObject *pConnection = hplNew(cLuxInteractConnection_MoveObject, (asName, pProp, pSwingDoor, abInvert, alStatesUsed));
    pConnection->SetInteractionOnly(abInteractOnly);

    pProp->AddInteractConnection(pConnection);
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::ConnectEntities(string& asName, string& asMainEntity, string& asConnectEntity, bool abInvertStateSent, int alStatesUsed, string& asCallbackFunc)
{
    iLuxEntity *pMainEntity = GetEntity(asMainEntity, eLuxEntityType_LastEnum, -1);
    if(pMainEntity == NULL)
    {
        return;
    }

    iLuxEntity *pConnectEntity = GetEntity(asConnectEntity, eLuxEntityType_LastEnum, -1);
    if(pConnectEntity == NULL)
    {
        return;
    }

    pMainEntity->AddConnection(asName, pConnectEntity, abInvertStateSent, alStatesUsed, asCallbackFunc);
}

//-----------------------------------------------------------------------

float __stdcall cLuxScriptHandler::ScriptSin(float afX)
{
    return sinf(afX);
}

float __stdcall cLuxScriptHandler::ScriptCos(float afX)
{
    return cosf(afX);
}

float __stdcall cLuxScriptHandler::ScriptTan(float afX)
{
    return tanf(afX);
}

float __stdcall cLuxScriptHandler::ScriptAsin(float afX)
{
    return asinf(afX);
}

float __stdcall cLuxScriptHandler::ScriptAcos(float afX)
{
    return acosf(afX);
}

float __stdcall cLuxScriptHandler::ScriptAtan(float afX)
{
    return atanf(afX);
}

float __stdcall cLuxScriptHandler::ScriptAtan2(float afX, float afY)
{
    return atan2f(afX, afY);
}

float __stdcall cLuxScriptHandler::ScriptSqrt(float afX)
{
    return sqrtf(afX);
}

float __stdcall cLuxScriptHandler::ScriptPow(float afBase, float afExp)
{
    return powf(afBase, afExp);
}

float __stdcall cLuxScriptHandler::ScriptMin(float afA, float afB)
{
    return cMath::Min(afA, afB);
}

float __stdcall cLuxScriptHandler::ScriptMax(float afA, float afB)
{
    return cMath::Max(afA, afB);
}

float __stdcall cLuxScriptHandler::ScriptClamp(float afX, float afMin, float afMax)
{
    return cMath::Clamp(afX, afMin, afMax);
}

float __stdcall cLuxScriptHandler::ScriptAbs(float afX)
{
    return cMath::Abs(afX);
}

//-----------------------------------------------------------------------

int __stdcall cLuxScriptHandler::ScriptStringToInt(string& asString)
{
    return cString::ToInt(asString.c_str(), 0);
}

float __stdcall cLuxScriptHandler::ScriptStringToFloat(string& asString)
{
    return cString::ToFloat(asString.c_str(), 0);
}

bool __stdcall cLuxScriptHandler::ScriptStringToBool(string& asString)
{
    return cString::ToBool(asString.c_str(), false);
}


//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// SCRIPT FUNCTIONS FOR AMNESIA: REMODDED COMPATIBILITY
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

// Finds an entity in the current map by name, or returns NULL if there is no map or entity.
static iLuxEntity* FindEntityForScript(const tString& asName)
{
    cLuxMap *pMap = gpBase->mpMapHandler->GetCurrentMap();
    return pMap ? pMap->GetEntityByName(asName) : NULL;
}

// Returns body alBody of entity asName, or NULL (with an error) if the entity
// does not exist or has no such body. asAction is used in the error message.
static iPhysicsBody* GetEntityBodyForScript(const tString& asName, int alBody, const char* asAction)
{
    iLuxEntity *pEntity = FindEntityForScript(asName);
    if(pEntity == NULL)
    {
        Error("Could not %s entity '%s' because it does not exist!\n", asAction, asName.c_str());
        return NULL;
    }
    if(alBody < 0 || alBody >= pEntity->GetBodyNum() || pEntity->GetBody(alBody) == NULL)
    {
        Error("Could not %s entity '%s' because it has no body %d (it has %d)!\n", asAction, asName.c_str(), alBody, pEntity->GetBodyNum());
        return NULL;
    }
    return pEntity->GetBody(alBody);
}

static cVector3f GetEntityRotationForScript(const tString& asName, int alBody)
{
    iPhysicsBody *pBody = GetEntityBodyForScript(asName, alBody, "get rotation of");
    if(pBody == NULL) return cVector3f(0);

    // Same as Remodded: euler angles (radians, XYZ order) of the body's local matrix
    return cMath::MatrixToEulerAngles(pBody->GetLocalMatrix(), eEulerRotationOrder_XYZ);
}

float __stdcall cLuxScriptHandler::GetEntityRotationX(string& asName, int alBody)
{
    return GetEntityRotationForScript(asName, alBody).x;
}

float __stdcall cLuxScriptHandler::GetEntityRotationY(string& asName, int alBody)
{
    return GetEntityRotationForScript(asName, alBody).y;
}

float __stdcall cLuxScriptHandler::GetEntityRotationZ(string& asName, int alBody)
{
    return GetEntityRotationForScript(asName, alBody).z;
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetEntityRotation(string& asName, float afRotX, float afRotY, float afRotZ, int alBody)
{
    iPhysicsBody *pBody = GetEntityBodyForScript(asName, alBody, "set rotation of");
    if(pBody == NULL) return;

    cMatrixf mtxTransform = cMath::MatrixRotate(cVector3f(afRotX, afRotY, afRotZ), eEulerRotationOrder_XYZ);
    mtxTransform.SetTranslation(pBody->GetWorldPosition());
    pBody->SetMatrix(mtxTransform);
}

void __stdcall cLuxScriptHandler::SetEntityRotationAndPosition(string& asName, float afRotX, float afRotY, float afRotZ, float afPosX, float afPosY, float afPosZ, int alBody)
{
    iPhysicsBody *pBody = GetEntityBodyForScript(asName, alBody, "set rotation and position of");
    if(pBody == NULL) return;

    // Remodded passes afRotZ as the Z position by mistake; atrim uses afPosZ.
    cMatrixf mtxTransform = cMath::MatrixRotate(cVector3f(afRotX, afRotY, afRotZ), eEulerRotationOrder_XYZ);
    mtxTransform.SetTranslation(cVector3f(afPosX, afPosY, afPosZ));
    pBody->SetMatrix(mtxTransform);
}

//-----------------------------------------------------------------------

static cBoneState* GetEntityBoneForScript(const tString& asEntity, const tString& asBone)
{
    iLuxEntity *pEntity = FindEntityForScript(asEntity);
    if(pEntity == NULL)
    {
        Error("Could not get bone '%s' because entity '%s' does not exist!\n", asBone.c_str(), asEntity.c_str());
        return NULL;
    }
    cMeshEntity *pMeshEntity = pEntity->GetMeshEntity();
    cBoneState *pBone = pMeshEntity ? pMeshEntity->GetBoneStateFromName(asBone) : NULL;
    if(pBone == NULL)
    {
        Error("Could not find bone '%s' in entity '%s'!\n", asBone.c_str(), asEntity.c_str());
        return NULL;
    }
    return pBone;
}

static cVector3f GetBoneRotationForScript(const tString& asEntity, const tString& asBone)
{
    cBoneState *pBone = GetEntityBoneForScript(asEntity, asBone);
    if(pBone == NULL) return cVector3f(0);
    return cMath::MatrixToEulerAngles(pBone->GetWorldMatrix().GetRotation(), eEulerRotationOrder_XYZ);
}

float __stdcall cLuxScriptHandler::GetBonePosX(string& asEntity, string& asBone)
{
    cBoneState *pBone = GetEntityBoneForScript(asEntity, asBone);
    return pBone ? pBone->GetWorldPosition().x : 0;
}

float __stdcall cLuxScriptHandler::GetBonePosY(string& asEntity, string& asBone)
{
    cBoneState *pBone = GetEntityBoneForScript(asEntity, asBone);
    return pBone ? pBone->GetWorldPosition().y : 0;
}

float __stdcall cLuxScriptHandler::GetBonePosZ(string& asEntity, string& asBone)
{
    cBoneState *pBone = GetEntityBoneForScript(asEntity, asBone);
    return pBone ? pBone->GetWorldPosition().z : 0;
}

float __stdcall cLuxScriptHandler::GetBoneRotX(string& asEntity, string& asBone)
{
    return GetBoneRotationForScript(asEntity, asBone).x;
}

float __stdcall cLuxScriptHandler::GetBoneRotY(string& asEntity, string& asBone)
{
    return GetBoneRotationForScript(asEntity, asBone).y;
}

float __stdcall cLuxScriptHandler::GetBoneRotZ(string& asEntity, string& asBone)
{
    return GetBoneRotationForScript(asEntity, asBone).z;
}

//-----------------------------------------------------------------------

float __stdcall cLuxScriptHandler::GetCameraRotationX()
{
    return gpBase->mpPlayer->GetCamera()->GetPitch();
}

float __stdcall cLuxScriptHandler::GetCameraRotationY()
{
    return gpBase->mpPlayer->GetCamera()->GetYaw();
}

float __stdcall cLuxScriptHandler::GetCameraRotationZ()
{
    return gpBase->mpPlayer->GetCamera()->GetRoll();
}

//-----------------------------------------------------------------------

float __stdcall cLuxScriptHandler::ScriptLerp(float afA, float afB, float afT)
{
    return afA * (1.0f - afT) + afB * afT;
}

//-----------------------------------------------------------------------

// Position used for line of sight checks: the player's body for "Player",
// otherwise the entity's main body.
static bool GetLineOfSightPosForScript(const tString& asName, cVector3f& avPos)
{
    if(asName == "Player")
    {
        avPos = gpBase->mpPlayer->GetCharacterBody()->GetPosition();
        return true;
    }

    iLuxEntity *pEntity = FindEntityForScript(asName);
    if(pEntity == NULL || pEntity->GetBodyNum() <= 0 || pEntity->GetBody(0) == NULL)
    {
        Error("Could not check line of sight because '%s' does not exist or has no body!\n", asName.c_str());
        return false;
    }
    avPos = pEntity->GetBody(0)->GetWorldPosition();
    return true;
}

bool __stdcall cLuxScriptHandler::CheckEntityLineOfSight(string& asEntity1, string& asEntity2)
{
    return CheckEntityLineOfSightExt(asEntity1, asEntity2, false);
}

bool __stdcall cLuxScriptHandler::CheckEntityLineOfSightExt(string& asEntity1, string& asEntity2, bool abCheckShadows)
{
    if(asEntity1 == asEntity2) return true;

    cVector3f vPos1, vPos2;
    if(GetLineOfSightPosForScript(asEntity1, vPos1) == false) return false;
    if(GetLineOfSightPosForScript(asEntity2, vPos2) == false) return false;

    return gpBase->mpMapHelper->CheckLineOfSight(vPos1, vPos2, abCheckShadows);
}

//-----------------------------------------------------------------------

bool __stdcall cLuxScriptHandler::CheckIfEnemyDetectsPlayer(string& asEnemy)
{
    iLuxEnemy *pEnemy = ToEnemy(GetEntity(asEnemy, eLuxEntityType_Enemy, -1));
    if(pEnemy == NULL) return false;

    return pEnemy->GetPlayerDetected();
}

//-----------------------------------------------------------------------

float __stdcall cLuxScriptHandler::GetLightLevelAtPos(float afX, float afY, float afZ, float afRadius)
{
    if(gpBase->mpMapHandler->GetCurrentMap() == NULL) return 0;

    return gpBase->mpMapHelper->GetLightLevelAtPos(cVector3f(afX, afY, afZ), NULL, afRadius);
}

//-----------------------------------------------------------------------

bool __stdcall cLuxScriptHandler::GetLampLit(string& asName)
{
    cLuxProp_Lamp *pLamp = ToLamp(GetEntity(asName, eLuxEntityType_Prop, eLuxPropType_Lamp));
    if(pLamp == NULL) return false;

    return pLamp->GetLit();
}

//-----------------------------------------------------------------------

bool __stdcall cLuxScriptHandler::GetPropAwake(string& asName)
{
    iLuxProp *pProp = ToProp(GetEntity(asName, eLuxEntityType_Prop, -1));
    if(pProp == NULL || pProp->GetMainBody() == NULL) return false;

    return pProp->GetMainBody()->GetEnabled();
}

void __stdcall cLuxScriptHandler::SetPropAwake(string& asName, bool abAwake)
{
    // As in Remodded, this can only wake bodies up; the physics engine puts
    // them back to sleep on its own once they stop moving.
    if(abAwake == false) return;

    BEGIN_SET_PROPERTY(eLuxEntityType_Prop, -1)

    iLuxProp *pProp = ToProp(pEntity);
    for(int i = 0; i < pProp->GetBodyNum(); ++i)
    {
        iPhysicsBody *pBody = pProp->GetBody(i);
        if(pBody) pBody->Enable();
    }

    END_SET_PROPERTY
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::DeleteEntity(string& asName)
{
    cLuxMap *pMap = gpBase->mpMapHandler->GetCurrentMap();

    BEGIN_SET_PROPERTY(eLuxEntityType_LastEnum, -1)

    // DestroyEntity only queues the entity; it is removed after the script
    // returns, so deleting the entity that is running a callback is safe.
    if(pMap->GetLatestEntity() == pEntity) pMap->ResetLatestEntity();
    pMap->DestroyEntity(pEntity);

    END_SET_PROPERTY
}

//-----------------------------------------------------------------------

bool __stdcall cLuxScriptHandler::GetHardModeEnabled()
{
    return gpBase->mbHardMode;
}

//-----------------------------------------------------------------------

// Gravity set by scripts belongs to the current map: it is kept in save
// games and when the player comes back to the map (see cLuxSavedGameMap),
// and the player gets the normal gravity in other maps.
void __stdcall cLuxScriptHandler::SetPlayerGravity(float afX, float afY, float afZ)
{
    cVector3f vGravity(afX, afY, afZ);
    gpBase->mpPlayer->GetCharacterBody()->SetCustomGravity(vGravity);

    cLuxMap *pMap = gpBase->mpMapHandler->GetCurrentMap();
    if(pMap) pMap->SetPlayerGravity(vGravity);
}

void __stdcall cLuxScriptHandler::ResetPlayerGravity()
{
    gpBase->mpPlayer->GetCharacterBody()->SetCustomGravity(gpBase->mpGameCfg->GetVector3f("Player_Body", "GravityForce", 0));

    cLuxMap *pMap = gpBase->mpMapHandler->GetCurrentMap();
    if(pMap) pMap->ResetPlayerGravity();
}

void __stdcall cLuxScriptHandler::SetWorldGravity(float afX, float afY, float afZ)
{
    cLuxMap *pMap = gpBase->mpMapHandler->GetCurrentMap();
    if(pMap) pMap->GetPhysicsWorld()->SetGravity(cVector3f(afX, afY, afZ));
}

void __stdcall cLuxScriptHandler::ResetWorldGravity()
{
    cLuxMap *pMap = gpBase->mpMapHandler->GetCurrentMap();
    if(pMap) pMap->GetPhysicsWorld()->SetGravity(gpBase->GetDefaultWorldGravity());
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::StartDemoEnd()
{
    // The demo end screen is gone in atrim. Registered so scripts that call
    // it (Remodded mods, old demo maps) still compile.
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::RemoveNote(string& asNameAndTextEntry)
{
    gpBase->mpJournal->RemoveNote(asNameAndTextEntry);
}

void __stdcall cLuxScriptHandler::RemoveAllNotes()
{
    gpBase->mpJournal->RemoveAllNotes();
}

void __stdcall cLuxScriptHandler::RemoveDiary(string& asNameAndTextEntry, int alEntryIdx)
{
    gpBase->mpJournal->RemoveDiary(asNameAndTextEntry, alEntryIdx);
}

void __stdcall cLuxScriptHandler::RemoveDiaries(string& asNameAndTextEntry)
{
    gpBase->mpJournal->RemoveDiaries(asNameAndTextEntry);
}

void __stdcall cLuxScriptHandler::RemoveAllDiaries()
{
    gpBase->mpJournal->RemoveAllDiaries();
}

//-----------------------------------------------------------------------

int __stdcall cLuxScriptHandler::GetTinderboxes()
{
    return gpBase->mpPlayer->GetTinderboxes();
}

// The count never goes below 0, as in Remodded 1.2's RemoveTinderboxes.
void __stdcall cLuxScriptHandler::SetTinderboxes(int alAmount)
{
    gpBase->mpPlayer->SetTinderboxes(cMath::Max(alAmount, 0));
}

void __stdcall cLuxScriptHandler::AddTinderboxes(int alAmount)
{
    SetTinderboxes(gpBase->mpPlayer->GetTinderboxes() + alAmount);
}

void __stdcall cLuxScriptHandler::RemoveTinderboxes(int alAmount)
{
    SetTinderboxes(gpBase->mpPlayer->GetTinderboxes() - alAmount);
}

//-----------------------------------------------------------------------

// Remodded 2.0 picks lanterns by hand object name, 1.x by number
// (0 = "lantern", N = "lantern<N>"). Both use the same current lantern.
void __stdcall cLuxScriptHandler::SetCurrentLantern(string& asLantern)
{
    gpBase->mpPlayer->GetHelperLantern()->SetCurrentLantern(asLantern);
}

string& __stdcall cLuxScriptHandler::GetCurrentLantern()
{
    gsGlobalTemp = gpBase->mpPlayer->GetHelperLantern()->GetCurrentLantern();
    return gsGlobalTemp;
}

void __stdcall cLuxScriptHandler::SetLantern(int alLantern)
{
    gpBase->mpPlayer->GetHelperLantern()->SetLanternIndex(alLantern);
}

int __stdcall cLuxScriptHandler::GetLantern()
{
    return gpBase->mpPlayer->GetHelperLantern()->GetLanternIndex();
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::ForceSave(string& asName)
{
    gpBase->mpSaveHandler->ForceSave(asName);
}

//-----------------------------------------------------------------------

// Remodded 1.2 made the physics and graphical rope directly, which left
// them without an entity: they were lost or mixed up with map ropes after
// loading a save (their IDs started at 0, like map entity IDs). Here the
// rope is a normal rope entity with a free entity ID, kept in saves and
// when coming back to the map.
void __stdcall cLuxScriptHandler::CreateRope(string& asName,
                                             string& asStartArea, string& asEndArea,
                                             string& asStartBody, string& asEndBody,
                                             float afMinTotalLength, float afMaxTotalLength,
                                             float afSegmentLength, float afDamping,
                                             float afStrength, float afStiffness,
                                             string& asMaterial, float afRadius,
                                             float afLengthTileAmount, float afLengthTileSize,
                                             string& asSound, float afSoundStartSpeed, float afSoundStopSpeed,
                                             bool abAutoMove, float afAutoMoveAcc, float afAutoMoveMaxSpeed)
{
    iLuxArea *pStartArea = ToArea(GetEntity(asStartArea, eLuxEntityType_Area, -1));
    iLuxArea *pEndArea = ToArea(GetEntity(asEndArea, eLuxEntityType_Area, -1));
    if(pStartArea == NULL || pEndArea == NULL)
    {
        return;
    }

    cLuxMap *pMap = gpBase->mpMapHandler->GetCurrentMap();
    cLuxRope *pRope = hplNew(cLuxRope, (asName, pMap->GetFreeEntityID(), pMap));

    pRope->mvStartPos = pStartArea->GetPosition();
    pRope->mvEndPos = pEndArea->GetPosition();
    pRope->msStartBody = asStartBody; // body or prop name
    pRope->msEndBody = asEndBody;

    pRope->mfMinTotalLength = afMinTotalLength;
    pRope->mfMaxTotalLength = afMaxTotalLength;
    pRope->mfSegmentLength = afSegmentLength;
    pRope->mfDamping = afDamping;
    pRope->mfStrength = afStrength;
    pRope->mfStiffness = afStiffness;
    pRope->msMaterial = asMaterial;
    pRope->mfRadius = afRadius;
    pRope->mfLengthTileAmount = afLengthTileAmount;
    pRope->mfLengthTileSize = afLengthTileSize;
    pRope->msSound = asSound;
    pRope->mfSoundStartSpeed = afSoundStartSpeed;
    pRope->mfSoundStopSpeed = afSoundStopSpeed;
    pRope->mbAutoMove = abAutoMove;
    pRope->mfAutoMoveAcc = afAutoMoveAcc;
    pRope->mfAutoMoveMaxSpeed = afAutoMoveMaxSpeed;

    pMap->AddEntity(pRope);
    pRope->SetFullGameSave(true);
    pRope->CreateFromScript();
}

//-----------------------------------------------------------------------

// Remodded 2.0 picks hands by name, 1.x by number (0 = "hands",
// N = "hands<N>"). Both use the same current hands.
void __stdcall cLuxScriptHandler::SetCurrentHands(string& asHands)
{
    gpBase->mpPlayer->GetHands()->SetCurrentHands(asHands);
}

string& __stdcall cLuxScriptHandler::GetCurrentHands()
{
    gsGlobalTemp = gpBase->mpPlayer->GetHands()->GetCurrentHands();
    return gsGlobalTemp;
}

void __stdcall cLuxScriptHandler::SetArm(int alArm)
{
    gpBase->mpPlayer->GetHands()->SetHandsIndex(alArm);
}

int __stdcall cLuxScriptHandler::GetArm()
{
    return gpBase->mpPlayer->GetHands()->GetHandsIndex();
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::AttachPlayerCameraToEntity(string& asEntity)
{
    gpBase->mpPlayer->AttachCameraToEntity(asEntity);
}

void __stdcall cLuxScriptHandler::DetachPlayerCamera()
{
    gpBase->mpPlayer->DetachCamera();
}

//-----------------------------------------------------------------------

// Remodded 1.2 set the stack to alCount (dropping what the player had),
// crashed for tinderboxes and could go over the item's max count. Here
// alCount items are added to the stack, up to the max.
void __stdcall cLuxScriptHandler::GiveItemStack(string& asName, string& asType, string& asSubTypeName, string& asImageName, float afAmount, int alCount)
{
    eLuxItemType type = gpBase->mpInventory->GetItemTypeFromString(asType);
    gpBase->mpInventory->AddItemStack(asName, type, asSubTypeName, asImageName, afAmount, alCount);
}

void __stdcall cLuxScriptHandler::RemoveItemStack(string& asName, int alCount)
{
    gpBase->mpInventory->RemoveItemStack(asName, alCount);
}

//-----------------------------------------------------------------------

void __stdcall cLuxScriptHandler::SetLanternDisabledEx(bool abX, bool abForceInactive)
{
    gpBase->mpPlayer->GetHelperLantern()->SetDisabled(abX, abForceInactive);
}

void __stdcall cLuxScriptHandler::SetLanternActiveWithCallback(bool abX, bool abUseEffects, string& asCallback)
{
    gpBase->mpPlayer->GetHelperLantern()->SetActiveWithCallback(abX, abUseEffects, asCallback);
}
