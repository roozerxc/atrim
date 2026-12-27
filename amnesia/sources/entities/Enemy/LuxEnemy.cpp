#include "LuxEnemy.h"

#include "LuxEnemyMover.h"
#include "LuxEnemyPathfinder.h"

#include "LuxMap.h"
#include "LuxMapHelper.h"
#include "LuxMapHandler.h"
#include "LuxPlayer.h"
#include "LuxPlayerHelpers.h"
#include "LuxInteractConnections.h"
#include "LuxMusicHandler.h"
#include "LuxEffectRenderer.h"
#include "LuxMoveState_Normal.h"
#include "LuxDebugHandler.h"
#include "LuxProgressLogHandler.h"
#include "LuxHelpFuncs.h"

#include "LuxProp.h"
#include "LuxProp_Object.h"
#include "LuxProp_SwingDoor.h"

//////////////////////////////////////////////////////////////////////////
// Global Vars
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

tWString gsLuxEnemyStates[] =
{
    _W("Idle"),
    _W("GoHome"),

    _W("Wait"),
    _W("Patrol"),
    _W("Investigate"),
    _W("Alert"),
    _W("Search"),
    _W("Eat"),

    _W("Hurt"),

    _W("Hunt"),
    _W("HuntPause"),
    _W("HuntWander"),

    _W("AttackMeleeShort"),
    _W("AttackMeleeLong"),
    _W("AttackRange"),
    _W("BreakDoor"),

    _W("Dead"),

    _W("NULL"), // End of pre-Pig states

    _W("Flee"),
    _W("Stalk"),
    _W("Track"),

    _W("NULL")
};

static tWString gsPoseStates[] =
{
    _W("Biped"),
    _W("Quadruped"),
    _W("NULL")
};

static tWString gsMoveStates[] =
{
    _W("Backward"),
    _W("Stopped"),
    _W("Walking"),
    _W("Jogging"),
    _W("Running"),

    _W("NULL")
};

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// LOADER
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

iLuxEnemyLoader::iLuxEnemyLoader(const tString& asName) : cEntityLoader_Object(asName)
{
    mfDefaultMaxFocusDistance = gpBase->mpGameCfg->GetFloat("Player_Interaction", "Default_DefaultMaxFocusDist", 0);
}

//-----------------------------------------------------------------------

void iLuxEnemyLoader::BeforeLoad(cXmlElement *apRootElem, const cMatrixf &a_mtxTransform, cWorld *apWorld, cResourceVarsObject *apInstanceVars)
{

}

//-----------------------------------------------------------------------

static eLuxEnemyPoseType ToPoseType(const tString& asPose)
{
    tString sLowStr = cString::ToLowerCase(asPose);

    if(sLowStr == "biped")
    {
        return eLuxEnemyPoseType_Biped;
    }
    if(sLowStr == "quadruped")
    {
        return eLuxEnemyPoseType_Quadruped;
    }

    Error("Pose type '%s' does not exist! Using biped\n", asPose.c_str());
    return eLuxEnemyPoseType_Biped;
}

//-----------------------------------------------------------------------

void iLuxEnemyLoader::AfterLoad(cXmlElement *apRootElem, const cMatrixf &a_mtxTransform, cWorld *apWorld, cResourceVarsObject *apInstanceVars)
{
    cLuxMap *pMap = gpBase->mpCurrentMapLoading;
    if(pMap == NULL)
    {
        return;
    }

    iLuxEnemy *pEnemy = CreateEnemy(mpEntity->GetName(), mlID, pMap);

    //////////////////////////////
    // Setup mesh entity
    mpEntity->Stop();
    //mpEntity->SetNormalizeAnimationWeights(false);

    //////////////////////////////
    // Set data
    pEnemy->mpWorld = apWorld;
    pEnemy->msFileName = msFileName;
    pEnemy->m_mtxOnLoadTransform = a_mtxTransform;
    pEnemy->mvOnLoadScale = mvScale;

    pEnemy->mpMeshEntity = mpEntity;

    pEnemy->mvLights = mvLights;
    pEnemy->mvParticleSystems = mvParticleSystems;
    pEnemy->mvBillboards = mvBillboards;
    pEnemy->mvBeams = mvBeams;

    //////////////////////////////
    // Load base properties
    pEnemy->mfHealth = GetVarFloat("Health", 100);
    pEnemy->mlToughness = GetVarInt("Toughness", 0);

    pEnemy->mfSightRange = GetVarFloat("SightRange", 0);
    pEnemy->mfDarknessSightRange = GetVarFloat("DarknessSightRange", 0);
    //MFP halved the darkness range when the player stands still. Default 1 = TDD behaviour,
    //otherwise standing still in the dark makes enemies unable to see (and attack) you at point blank.
    //Set DarknessStillSightRangeMul to 0.5 in an MFP .ent to get the MFP behaviour back.
    pEnemy->mfDarknessStillSightRangeMul = GetVarFloat("DarknessStillSightRangeMul", 1.0f);
    pEnemy->mfHearVolume = GetVarFloat("HearVolume", 0);

    pEnemy->mfFOV = cMath::ToRad(GetVarFloat("FOV", 0));
    pEnemy->mfFOVXMul = GetVarFloat("FOVXMul", 1);

    pEnemy->mfMaxRegenHealth = GetVarFloat("MaxRegenHealth", 100);
    pEnemy->mfRegenHealthSpeed = GetVarFloat("RegenHealthSpeed", 0);

    pEnemy->mfActivationDistance = GetVarFloat("ActivationDistance", 0);

    pEnemy->msDangerMusic = GetVarString("DangerMusic", "");
    pEnemy->mlDangerMusicPrio = GetVarInt("DangerMusicPrio", 0);

    pEnemy->msMusic[eLuxEnemyMusic_Search] = GetVarString("SearchMusic", "");
    pEnemy->mlMusicPrio[eLuxEnemyMusic_Search] = GetVarInt("SearchMusicPrio", 0);

    pEnemy->msMusic[eLuxEnemyMusic_Attack] = GetVarString("AttackMusic", "");
    pEnemy->mlMusicPrio[eLuxEnemyMusic_Attack] = GetVarInt("AttackMusicPrio", 0);

    pEnemy->mbAutoRemoveAtPathEnd = GetVarBool("AutoRemoveAtPathEnd", true);
    pEnemy->mbRoaming = GetVarBool("Roaming", false);

    //////////////////////////////
    // AI base properties
    pEnemy->mfPlayerSearchMaxAngle = cMath::ToRad(GetVarFloat("PlayerSearchMaxAngle", 0));
    pEnemy->mfPlayerSearchMinDistMul = GetVarFloat("PlayerSearchMinDistMul", 0);
    pEnemy->mfPlayerSearchMaxDistMul = GetVarFloat("PlayerSearchMaxDistMul", 0);
    pEnemy->mfPlayerSearchTime = GetVarFloat("PlayerSearchTime", 0);

    pEnemy->mfPlayerPatrolMaxAngle = cMath::ToRad(GetVarFloat("PlayerPatrolMaxAngle", 0));
    pEnemy->mfPlayerPatrolMinDist = GetVarFloat("PlayerPatrolMinDist", 0);
    pEnemy->mfPlayerPatrolMaxDist = GetVarFloat("PlayerPatrolMaxDist", 0);


    //////////////////////////////
    // Load character body
    iCharacterBody *pCharBody = apWorld->GetPhysicsWorld()->CreateCharacterBody(msName, GetVarVector3f("Body_Size", 1));

    pCharBody->SetMass(                    GetVarFloat("Body_Mass", 1));
    pCharBody->SetAccurateClimbing(        GetVarBool("Body_AccurateClimbing", false) );
    pCharBody->SetMaxNoSlideSlopeAngle(cMath::ToRad(GetVarFloat("Body_MaxNoSlideSlopeAngle", 0) ) );
    pCharBody->SetMaxPushMass(            GetVarFloat("Body_MaxPushMass", 0) );
    pCharBody->SetPushForce(            GetVarFloat("Body_PushForce", 0) );
    pCharBody->SetCharacterMaxPushMass(    GetVarFloat("Body_CharacterMaxPushMass", 0) );
    pCharBody->SetCharacterPushForce(    GetVarFloat("Body_CharacterPushForce", 0) );
    pCharBody->SetMaxStepSize(            GetVarFloat("Body_MaxStepSize", 0) );
    pCharBody->SetMaxStepSizeInAir(        GetVarFloat("Body_MaxStepSize", 0) );
    pCharBody->SetStepClimbSpeed(        GetVarFloat("Body_StepClimbSpeed", 0) );

    pCharBody->SetCollideCharacter(true);

    pEnemy->m_mtxCharMeshOffset = cMath::MatrixRotate(  cMath::Vector3ToRad(GetVarVector3f("Body_OffsetRot", 0)), eEulerRotationOrder_XYZ);
    pEnemy->m_mtxCharMeshOffset.SetTranslation( GetVarVector3f("Body_OffsetTrans", 0) - cVector3f(0, pCharBody->GetSize().y / 2, 0) );

    pCharBody->SetEntity(pEnemy->mpMeshEntity);
    pCharBody->SetEntityOffset(pEnemy->m_mtxCharMeshOffset);
    pCharBody->SetUseEntitySmoothYPos(true);
    pCharBody->SetEntitySmoothYPosNum(20);

    pCharBody->SetFeetPosition(mpEntity->GetWorldPosition());

    cVector3f vForward = cMath::MatrixMul(a_mtxTransform.GetRotation(), cVector3f(0,0,1));
    float fYaw = cMath::GetAngleFromPoints3D(0, vForward).y;
    pCharBody->SetYaw(fYaw);

    pCharBody->SetUserData(pEnemy);
    pEnemy->mpCharBody = pCharBody;

    //////////////////////////////
    // Load default movement speeds
    #define LOAD_SPEED(newName, oldName, default) \
        (GetVarFloat(newName, -1.0f) >= 0.0f ? GetVarFloat(newName, -1.0f) : \
        (GetVarFloat(oldName, -1.0f) >= 0.0f ? GetVarFloat(oldName, -1.0f) : (default)))

    // ------ BIPED -------

    {
        eLuxEnemyPoseType pose = eLuxEnemyPoseType_Biped;

        // Walk
        eLuxEnemyMoveSpeed speed = eLuxEnemyMoveSpeed_Walk;
        pEnemy->mfDefaultForwardSpeed[pose][speed]  = LOAD_SPEED("WalkBiped_ForwardSpeed",  "Walk_ForwardSpeed",  0.0f);
        pEnemy->mfDefaultBackwardSpeed[pose][speed] = LOAD_SPEED("WalkBiped_BackwardSpeed", "Walk_BackwardSpeed", 0.0f);
        pEnemy->mfDefaultForwardAcc[pose][speed]    = LOAD_SPEED("WalkBiped_ForwardAcc",    "Walk_ForwardAcc",    0.0f);
        pEnemy->mfDefaultForwardDeacc[pose][speed]  = LOAD_SPEED("WalkBiped_ForwardDeacc",  "Walk_ForwardDeacc",  0.0f);

        // Run
        speed = eLuxEnemyMoveSpeed_Run;
        pEnemy->mfDefaultForwardSpeed[pose][speed]  = LOAD_SPEED("RunBiped_ForwardSpeed",   "Run_ForwardSpeed",   0.0f);
        pEnemy->mfDefaultBackwardSpeed[pose][speed] = LOAD_SPEED("RunBiped_BackwardSpeed",  "Run_BackwardSpeed",  0.0f);
        pEnemy->mfDefaultForwardAcc[pose][speed]    = LOAD_SPEED("RunBiped_ForwardAcc",     "Run_ForwardAcc",     0.0f);
        pEnemy->mfDefaultForwardDeacc[pose][speed]  = LOAD_SPEED("RunBiped_ForwardDeacc",   "Run_ForwardDeacc",   0.0f);
    }

    // ----- QUADRUPED -----

    {
        eLuxEnemyPoseType pose = eLuxEnemyPoseType_Quadruped;
        eLuxEnemyPoseType biped = eLuxEnemyPoseType_Biped;

        // Walk
        eLuxEnemyMoveSpeed speed = eLuxEnemyMoveSpeed_Walk;
        pEnemy->mfDefaultForwardSpeed[pose][speed]  = LOAD_SPEED("WalkQuadruped_ForwardSpeed",  "Walk_ForwardSpeed", pEnemy->mfDefaultForwardSpeed[biped][speed]);
        pEnemy->mfDefaultBackwardSpeed[pose][speed] = LOAD_SPEED("WalkQuadruped_BackwardSpeed", "Walk_BackwardSpeed", pEnemy->mfDefaultBackwardSpeed[biped][speed]);
        pEnemy->mfDefaultForwardAcc[pose][speed]    = LOAD_SPEED("WalkQuadruped_ForwardAcc",    "Walk_ForwardAcc", pEnemy->mfDefaultForwardAcc[biped][speed]);
        pEnemy->mfDefaultForwardDeacc[pose][speed]  = LOAD_SPEED("WalkQuadruped_ForwardDeacc",  "Walk_ForwardDeacc", pEnemy->mfDefaultForwardDeacc[biped][speed]);

        // Run
        speed = eLuxEnemyMoveSpeed_Run;
        pEnemy->mfDefaultForwardSpeed[pose][speed]  = LOAD_SPEED("RunQuadruped_ForwardSpeed",   "Run_ForwardSpeed", pEnemy->mfDefaultForwardSpeed[biped][speed]);
        pEnemy->mfDefaultBackwardSpeed[pose][speed] = LOAD_SPEED("RunQuadruped_BackwardSpeed",  "Run_BackwardSpeed", pEnemy->mfDefaultBackwardSpeed[biped][speed]);
        pEnemy->mfDefaultForwardAcc[pose][speed]    = LOAD_SPEED("RunQuadruped_ForwardAcc",     "Run_ForwardAcc", pEnemy->mfDefaultForwardAcc[biped][speed]);
        pEnemy->mfDefaultForwardDeacc[pose][speed]  = LOAD_SPEED("RunQuadruped_ForwardDeacc",   "Run_ForwardDeacc", pEnemy->mfDefaultForwardDeacc[biped][speed]);
    }
    #undef LOAD_SPEED

    //////////////////////////////
    // Load movement variables
    pEnemy->mfTurnSpeedMul = GetVarFloat("TurnSpeedMul", 1);
    pEnemy->mfTurnMaxSpeed = GetVarFloat("TurnMaxSpeed", 1);
    pEnemy->mfTurnMinBreakAngle = cMath::ToRad(GetVarFloat("TurnMinBreakAngle", 1));
    pEnemy->mfTurnBreakMul = GetVarFloat("TurnBreakMul", 1);

    pEnemy->mfMoveSpeedAnimMul =    GetVarFloat("MoveSpeedAnimMul", 1);

    #define LOAD_SPEED(newName, oldName, default) \
        (GetVarFloat(newName, -1.0f) >= 0.0f ? GetVarFloat(newName, -1.0f) : \
        (GetVarFloat(oldName, -1.0f) >= 0.0f ? GetVarFloat(oldName, -1.0f) : (default)))

    // ------ BIPED -------

    {
        eLuxEnemyPoseType pose = eLuxEnemyPoseType_Biped;

        pEnemy->mfStoppedToWalkSpeed[pose] =    LOAD_SPEED("StoppedToWalkSpeed_Biped", "StoppedToWalkSpeed", 0.0f);
        pEnemy->mfWalkToStoppedSpeed[pose] =    LOAD_SPEED("WalkToStoppedSpeed_Biped", "WalkToStoppedSpeed", 0.0f);
        pEnemy->mfWalkToRunSpeed[pose] =        LOAD_SPEED("WalkToRunSpeed_Biped", "WalkToRunSpeed", 0.0f);
        pEnemy->mfRunToWalkSpeed[pose] =        LOAD_SPEED("RunToWalkSpeed_Biped", "RunToWalkSpeed", 0.0f);
        pEnemy->mfWalkToJogSpeed[pose] =		LOAD_SPEED("WalkToJogSpeed_Biped", "WalkToJogSpeed", 0.0f);
        pEnemy->mfRunToJogSpeed[pose] =		    LOAD_SPEED("RunToJogSpeed_Biped", "RunToJogSpeed", 0.0f);
    }
    
    // ----- QUADRUPED -----

    {
        eLuxEnemyPoseType pose = eLuxEnemyPoseType_Quadruped;

        pEnemy->mfStoppedToWalkSpeed[pose] =    LOAD_SPEED("StoppedToWalkSpeed_Quadruped", "StoppedToWalkSpeed", pEnemy->mfStoppedToWalkSpeed[eLuxEnemyPoseType_Biped]);
        pEnemy->mfWalkToStoppedSpeed[pose] =    LOAD_SPEED("WalkToStoppedSpeed_Quadruped", "WalkToStoppedSpeed", pEnemy->mfWalkToStoppedSpeed[eLuxEnemyPoseType_Biped]);
        pEnemy->mfWalkToRunSpeed[pose] =        LOAD_SPEED("WalkToRunSpeed_Quadruped", "WalkToRunSpeed", pEnemy->mfWalkToRunSpeed[eLuxEnemyPoseType_Biped]);
        pEnemy->mfRunToWalkSpeed[pose] =        LOAD_SPEED("RunToWalkSpeed_Quadruped", "RunToWalkSpeed", pEnemy->mfRunToWalkSpeed[eLuxEnemyPoseType_Biped]);
        pEnemy->mfWalkToJogSpeed[pose] =		LOAD_SPEED("WalkToJogSpeed_Quadruped", "WalkToJogSpeed", pEnemy->mfWalkToJogSpeed[eLuxEnemyPoseType_Biped]);
        pEnemy->mfRunToJogSpeed[pose] =		    LOAD_SPEED("RunToJogSpeed_Quadruped", "RunToJogSpeed", pEnemy->mfRunToJogSpeed[eLuxEnemyPoseType_Biped]);
    }
    #undef LOAD_SPEED

    pEnemy->mfWaterStepSpeedWalk = GetVarFloat("WaterStepSpeedWalk", 0);
    pEnemy->mfWaterStepSpeedRun = GetVarFloat("WaterStepSpeedRun", 0);
    pEnemy->mfWaterStepSpeedMisc = GetVarFloat("WaterStepSpeedMisc", 0);

    //The Dark Descent used a hard coded 1.3 (its enemies are tuned for that), MFP made it a variable with 1.2 as default.
    float fDefaultNodeReachedScale = pEnemy->GetEnemyType() == eLuxEnemyType_ManPig ? 1.2f : 1.3f;
    pEnemy->mfPathNodeReachedCheckVolumeScaleFactor = GetVarFloat("PathNodeReachedCheckVolumeScaleFactor", fDefaultNodeReachedScale);

    //////////////////////////////
    // Load hit variables
    pEnemy->msHitPS[eLuxWeaponHitType_Sword] = GetVarString("HitPS_Sword");
    pEnemy->msHitSound[eLuxWeaponHitType_Sword] = GetVarString("HitSound_Sword");

    pEnemy->msHitPS[eLuxWeaponHitType_Club] = GetVarString("HitPS_Club");
    pEnemy->msHitSound[eLuxWeaponHitType_Club] = GetVarString("HitSound_Club");

    pEnemy->msHitPS[eLuxWeaponHitType_Bullet] = GetVarString("HitPS_Club");
    pEnemy->msHitSound[eLuxWeaponHitType_Bullet] = GetVarString("HitSound_Club");

    pEnemy->msHitPS[eLuxWeaponHitType_Dud] = GetVarString("HitPS_Dud");
    pEnemy->msHitSound[eLuxWeaponHitType_Dud] = GetVarString("HitSound_Dud");

    //////////////////////////////
    // Load attack variables
    pEnemy->mfNormalAttackDistance = GetVarFloat("NormalAttackDistance", 0);

    //////////////////////////
    // HARDMODE
    if (gpBase->mbHardMode)
    {
        pEnemy->mfSightRange *= 1.15f;
        pEnemy->mfDarknessSightRange *= 1.15f;
        pEnemy->mfHearVolume *= 0.6f;

        pEnemy->mfFOV *= 1.1f;
        pEnemy->mfFOVXMul *= 1.1f;

        pEnemy->mfPlayerSearchMaxAngle *= 1.1f;
        pEnemy->mfPlayerSearchMinDistMul *= 1.25f;
        pEnemy->mfPlayerSearchMaxDistMul *= 1.25f;

        pEnemy->mfPlayerSearchTime *= 2.5f;

        pEnemy->mfPlayerPatrolMaxAngle    *= 1.25f;
        pEnemy->mfPlayerPatrolMinDist    *= 1.5f;
        pEnemy->mfPlayerPatrolMaxDist    *= 1.5f;

        pEnemy->mfDefaultForwardSpeed[eLuxEnemyPoseType_Biped][eLuxEnemyMoveSpeed_Walk]        *= 1.1f;
        pEnemy->mfDefaultBackwardSpeed[eLuxEnemyPoseType_Biped][eLuxEnemyMoveSpeed_Walk]    *= 1.1f;
        pEnemy->mfDefaultForwardAcc[eLuxEnemyPoseType_Biped][eLuxEnemyMoveSpeed_Walk]        *= 1.1f;
        pEnemy->mfDefaultForwardDeacc[eLuxEnemyPoseType_Biped][eLuxEnemyMoveSpeed_Walk]        *= 1.1f;

        pEnemy->mfDefaultForwardSpeed[eLuxEnemyPoseType_Biped][eLuxEnemyMoveSpeed_Run]        *= 1.2f;
        pEnemy->mfDefaultBackwardSpeed[eLuxEnemyPoseType_Biped][eLuxEnemyMoveSpeed_Run]        *= 1.2f;
        pEnemy->mfDefaultForwardAcc[eLuxEnemyPoseType_Biped][eLuxEnemyMoveSpeed_Run]        *= 1.2f;
        pEnemy->mfDefaultForwardDeacc[eLuxEnemyPoseType_Biped][eLuxEnemyMoveSpeed_Run]        *= 1.2f;

        pEnemy->mfTurnSpeedMul        *= 1.35f;
        pEnemy->mfTurnMaxSpeed        *= 1.0f;
        pEnemy->mfTurnMinBreakAngle *= 1.0f;
        pEnemy->mfTurnBreakMul        *= 1.0f;

        pEnemy->mfStoppedToWalkSpeed[eLuxEnemyPoseType_Biped]    *= 1.0f;
        pEnemy->mfWalkToStoppedSpeed[eLuxEnemyPoseType_Biped]    *= 1.0f;
        pEnemy->mfWalkToRunSpeed[eLuxEnemyPoseType_Biped]        *= 1.0f;
        pEnemy->mfRunToWalkSpeed[eLuxEnemyPoseType_Biped]        *= 1.0f;


        pEnemy->mfWaterStepSpeedWalk    *= 1.5f;
        pEnemy->mfWaterStepSpeedRun        *= 1.5f;
        pEnemy->mfWaterStepSpeedMisc    *= 1.0f;
    }


    LoadAttackDamageData("Normal", &pEnemy->mNormalAttackDamage);
    LoadAttackDamageData("BreakDoor", &pEnemy->mBreakDoorAttackDamage);
    LoadAttackSizeData("Normal", &pEnemy->mNormalAttackSize, pEnemy, apWorld);


    //////////////////////////////
    // Load ambient sounds
    pEnemy->msAmbientSound[eLuxEnemySoundState_Idle] = GetVarString("AmbientSound_Idle");
    pEnemy->mfAmbientSoundMinTime[eLuxEnemySoundState_Idle] = GetVarFloat("AmbientMinTime_Idle");
    pEnemy->mfAmbientSoundMaxTime[eLuxEnemySoundState_Idle] = GetVarFloat("AmbientMaxTime_Idle");

    pEnemy->msAmbientSound[eLuxEnemySoundState_Alert] = GetVarString("AmbientSound_Alert");
    pEnemy->mfAmbientSoundMinTime[eLuxEnemySoundState_Alert] = GetVarFloat("AmbientMinTime_Alert");
    pEnemy->mfAmbientSoundMaxTime[eLuxEnemySoundState_Alert] = GetVarFloat("AmbientMaxTime_Alert");

    pEnemy->msAmbientSound[eLuxEnemySoundState_Hunt] = GetVarString("AmbientSound_Hunt");
    pEnemy->mfAmbientSoundMinTime[eLuxEnemySoundState_Hunt] = GetVarFloat("AmbientMinTime_Hunt");
    pEnemy->mfAmbientSoundMaxTime[eLuxEnemySoundState_Hunt] = GetVarFloat("AmbientMaxTime_Hunt");

    for(size_t i = 0; i < eLuxEnemySoundState_LastEnum; ++i)
    {
        gpBase->PreloadSound(pEnemy->msAmbientSound[i]);
    }

    //////////////////////////////
    // Load type specific Properties
    LoadVariables(pEnemy, apRootElem);

    //////////////////////////////
    // Extra setup

    pEnemy->SetupAfterLoad(apWorld);

    //Add to the current map
    pMap->AddEntity(pEnemy);

    pEnemy->SetActive(mbActive);
    pEnemy->SetStartsActive(mbActive);

    ///////////////////////////////
    // Instance vars
    if(apInstanceVars)
    {
        pEnemy->msCallbackFunc = apInstanceVars->GetVarString("CallbackFunc", "");
        pEnemy->mbDisableTriggers = apInstanceVars->GetVarBool("DisableTriggers", false);
        pEnemy->mbRoaming = apInstanceVars->GetVarBool("Roaming", pEnemy->mbRoaming);
        //Set in the maps of A Machine for Pigs, in the entity files of The Dark Descent
        pEnemy->mbAutoRemoveAtPathEnd = apInstanceVars->GetVarBool("AutoRemoveAtPathEnd", pEnemy->mbAutoRemoveAtPathEnd);
        pEnemy->mbHallucination =  apInstanceVars->GetVarBool("Hallucination", false);
        pEnemy->mfHallucinationEndDist = apInstanceVars->GetVarFloat("HallucinationEndDist", false);
        pEnemy->mbBlind = apInstanceVars->GetVarBool("Blind", false);
        pEnemy->mbDeaf = apInstanceVars->GetVarBool("Deaf", false);

        pEnemy->mCurrentPose = ToPoseType(apInstanceVars->GetVarString("Pose", "biped"));

        LoadInstanceVariables(pEnemy, apInstanceVars);
    }
}

//-----------------------------------------------------------------------

eLuxDamageType iLuxEnemyLoader::ToDamageType(const tString& asType)
{
    tString sLowType = cString::ToLowerCase(asType);

    if(sLowType == "bloodsplat")
    {
        return eLuxDamageType_BloodSplat;
    }
    if(sLowType == "claws")
    {
        return eLuxDamageType_Claws;
    }
    if(sLowType == "slash")
    {
        return eLuxDamageType_Slash;
    }

    Error("Damage type '%s' does not exist!\n", asType.c_str());
    return eLuxDamageType_BloodSplat;
}

//-----------------------------------------------------------------------


void iLuxEnemyLoader::LoadAttackDamageData(const tString &asPrefix, cEnemyAttackDamageData *apData)
{
    cVector2f vDamageMinMax = GetVarVector2f(asPrefix + "AttackDamage", 0);
    cVector2f vForceAndMaxImpulse = GetVarVector2f(asPrefix + "AttackForce", 0);
    apData->msHitSound = GetVarString(asPrefix + "AttackHitSound", "");
    apData->mlStrength = GetVarInt(asPrefix + "AttackStrength", 0);
    apData->mfMinDamage = vDamageMinMax.x;
    apData->mfMaxDamage = vDamageMinMax.y;
    apData->mfForce = vForceAndMaxImpulse.x;
    apData->mfMaxImpulse = vForceAndMaxImpulse.y;
    apData->mDamageType =  ToDamageType(GetVarString(asPrefix + "DamageType", "bloodsplat"));
    gpBase->PreloadSound(apData->msHitSound);

    ///////////////////////
    // HARDMODE
    if (gpBase->mbHardMode)
    {
        // Double min & max damage
        apData->mfMinDamage *= 2.0f;
        apData->mfMaxDamage *= 2.0f;
    }
}

//-----------------------------------------------------------------------

void iLuxEnemyLoader::LoadAttackSizeData(const tString &asPrefix, cEnemyAttackSizeData *apData, iLuxEnemy *apEnemy, cWorld *apWorld)
{
    cVector3f vSize = GetVarVector3f(asPrefix + "DamageSize", 0);
    apData->mvOffset = GetVarVector3f(asPrefix + "DamageOffset", 0);
    apData->mlShapeIdx = apEnemy->CreateAttackShape(apWorld, vSize);
}


//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// CONSTRUCTORS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

iLuxEnemy::iLuxEnemy(const tString &asName, int alID, cLuxMap *apMap, eLuxEnemyType aEnemyType) : iLuxEntity(asName, alID, apMap, eLuxEntityType_Enemy)
{
    mEnemyType = aEnemyType;

    mbUseAnimations = true;

    mfInLanternLightCount = 0;

    mbCausesSanityDecrease = true;
    mbCausesSanityDecreaseAsDefault = true;

    mNextState = eLuxEnemyState_Idle;
    mCurrentState = eLuxEnemyState_LastEnum;
    mPreviousState = eLuxEnemyState_LastEnum;

    mSoundState = eLuxEnemySoundState_Silent;

    mpCurrentSound = NULL;
    mfAmbientSoundCount = 0;

    mfLookForPlayerCount = 0;
    mbCanSeePlayer = false;
    mlPlayerInLOSCount = 0;
    mbPlayerDetected = false;
    mbPlayerInRange = false;

    mfCheckAtDoorCount = 0;
    mbStuckAtDoor = false;

    mbHuntDirect = false;
    mvHuntDirectPlayerPos = 0;
    mfHuntDirectCount = 0;

    mfForwardSpeed = 1;
    mfBackwardSpeed = 1;
    mfForwardAcc = 1;
    mfForwardDeacc = 1;

    mfDarknessGlowAlpha = 0;
    mfDarknessGlowUpdateCount = 0;

    mfFOVMul = 1.0f;

    mpCurrentAnimation = NULL;
    mlNextAnimationIndex = -1;

    mbAnimationIsSpeedDependant = false;
    mfAnimationSpeedMul = 1;
    mbUseMoveAnimWhenCurrentIsOver = true;

    mpLastSearchNode = NULL;

    mlInvestigateTries = 0;
    mpInvestigateNode = NULL;
    mbInvestigateWentOnToSound = false;

    mfDamageCount = 0;

    mvLastKnownPlayerPos = 0;
    mfLastPlayerPosCount = 0;

    mlCurrentPatrolNode = 0;

    mlAttackHitCounter = 0;

    mbIsSeenByPlayer = false;

    mbDisabled = false;

    mbDisableTriggers = false;

    mbRoaming = false;
    mbHasLostPlayer = false;
    mbPatrolRouteIsNew = false;

    mbHallucination = false;
    mfHallucinationEndDist = 3.0f;

    mfEnemyDarknessGlowMaxDistance = gpBase->mpGameCfg->GetFloat("Enemy", "EnemyDarknessGlowMaxDistance", 0);

    mbBlind = false;
    mbDeaf = false;

    mbTerrorSoundMuted = false;

    mbForceRunning = false;
    mRequestedMoveSpeed = eLuxEnemyMoveSpeed_Walk;

    mlStuckDoorID = -1;
    mvStuckDoorDir = 0;
    mfDarknessGlowAlphaGoal = 0;
    mvTempPos = 0;
    mfTempVal = 0;
    mlTempVal = 0;
    mbNextAnimationLoop = false;
    mbNextAnimationDependsOnSpeed = false;
    mfNextAnimSpeedMul = 1.0f;
    mbNextAnimUseMoveAnimWhenCurrentIsOver = false;
    mbNextAnimOverideMoveState = false;

    mfPlayerInDarknessLightLevel = 0.35f;
    mfCrouchVisibleRangeMul = 0.5f;
    mfDarknessStillSightRangeMul = 1.0f;

    m_mtxCharMeshOffset = cMatrixf::Identity;

    mfCheckGroundRayCount = 0;
    mlMaxGroundCheckDists = 3;
    mbAlignEntityWithGroundRay = false;

    mbInWater = false;
    mfWaterSurfaceY = 0;
    mpWaterSurfaceData = NULL;

    mbSkipVisibilityRangeHandicaps = false;

    mCurrentPose     = eLuxEnemyPoseType_Biped;
    mCurrentMoveType = eLuxEnemyMoveType_Normal;

    for(int i = 0; i < eLuxEnemyPoseType_LastEnum; ++i)
    {
        for(int j = 0; j < eLuxEnemyMoveType_LastEnum; ++j)
        {
            msBackwardAnimationName[j][i] = "Backward";
            msIdleAnimationName[j][i] = "Idle";
            msWalkAnimationName[j][i] = "Walk";
            msJogAnimationName[j][i] = ""; //Off by default
            msRunAnimationName[j][i] = "Run";
        }
    }
}

//-----------------------------------------------------------------------

iLuxEnemy::~iLuxEnemy()
{
    cWorld *pWorld = mpMap->GetWorld();
    iPhysicsWorld *pPhysicsWorld = pWorld->GetPhysicsWorld();

    ////////////////////
    // Destroy graphics
    {
        //Mesh entity
        if(mpMeshEntity)
        {
            pWorld->DestroyMeshEntity(mpMeshEntity);
        }

        //Lights
        for(size_t i = 0; i < mvLights.size(); ++i)
        {
            pWorld->DestroyLight(mvLights[i]);
        }

        //Particle systems
        for(size_t i = 0; i < mvParticleSystems.size(); ++i)
        {
            cParticleSystem *pPS = mvParticleSystems[i];
            if(pPS && pWorld->ParticleSystemExists(pPS))
            {
                pPS->Kill();
            }
        }

        //Billboards
        for(size_t i = 0; i < mvBillboards.size(); ++i)
        {
            pWorld->DestroyBillboard(mvBillboards[i]);
        }

        //Beams
        for(size_t i = 0; i < mvBeams.size(); ++i)
        {
            pWorld->DestroyBeam(mvBeams[i]);
        }
    }

    ////////////////////
    // Destroy attack shapes
    for(size_t i = 0; i < mvAttackShapes.size(); ++i)
    {
        pPhysicsWorld->DestroyShape(mvAttackShapes[i]);
    }

    ////////////////////
    // Physics
    if(mpCharBody)
    {
        pPhysicsWorld->DestroyCharacterBody(mpCharBody);
    }

    ////////////////////
    // Destroy Helpers
    hplDelete(mpPathfinder);
    hplDelete(mpMover);
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PUBLIC METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

void iLuxEnemy::SetupAfterLoad(cWorld *apWorld)
{
    ///////////////////////
    // Create helpers
    mpMover = hplNew(cLuxEnemyMover, (this, mpCharBody));
    mpPathfinder = hplNew(cLuxEnemyPathfinder, (this, mpMover));

    ///////////////////////
    // Setup implemented
    mpPathfinder->SetupAfterLoad(apWorld);
    mpMover->SetupAfterLoad(apWorld);

    ///////////////////////
    // Setup implemented
    OnSetupAfterLoad(apWorld);

    ///////////////////////
    // Setup default move speeds
    SetMoveSpeed(eLuxEnemyMoveSpeed_Walk);
}

//-----------------------------------------------------------------------

void iLuxEnemy::AfterWorldLoad()
{
    //Before OnMapEnter, so the start position (used when resetting) is the lifted one too.
    LiftFeetOutOfFloor();

    mpPathfinder->AfterWorldLoad();

    OnAfterWorldLoad();
}

//-----------------------------------------------------------------------

void iLuxEnemy::OnMapEnter()
{
    mvStartPosition = mpCharBody->GetFeetPosition() + cVector3f(0, 0.1f, 0);
}

//-----------------------------------------------------------------------

void iLuxEnemy::OnUpdate(double adFixedDelta)
{
    if(mbDisabled)
    {
        return;
    }

    if(IsActive() == false)
    {
        return;
    }

    //In case the update is called in save or anyhting else that just want a quick update, we do not want to be updated.
    //Enemies can be disabled when player is not properly placed and the like.
    if(adFixedDelta < gpBase->mpEngine->GetFixedDelta() * 0.8)
    {
        return;
    }

    //////////////////////
    // Helpers
    mpPathfinder->OnUpdate(adFixedDelta);
    mpMover->OnUpdate(adFixedDelta);

    //////////////////////
    // Senses
    if(mfHealth > 0)
    {
        // Sight
        UpdateCanSeePlayer(adFixedDelta);

        // Detection
        UpdatePlayerDetected(adFixedDelta);

        // In Range
        UpdatePlayerInRange(adFixedDelta);

        // Is stuck at door check
        UpdateCheckStuckAtDoor(adFixedDelta);

        // Check last player position
        UpdateCheckLastPlayerPos(adFixedDelta);
    }
    else
    {
        mbCanSeePlayer = false;
        mbPlayerDetected = false;
        mbPlayerInRange = false;
    }

    //////////////////////
    // State update
    UpdateStateMachine(adFixedDelta);

    //////////////////////
    // Specific
    UpdateEnemySpecific(adFixedDelta);

    //////////////////////
    // Character body
    UpdateCharBody(adFixedDelta);

    //////////////////////
    // Animation
    UpdateAnimation(adFixedDelta);

    //////////////////////
    // Sound
    UpdateSoundState(adFixedDelta);

    //////////////////////
    // Glow
    UpdateDarknessGlow(adFixedDelta);

    //////////////////////
    // Health Regeneration
    UpdateRegenHealth(adFixedDelta);

    //////////////////////
    // Hallucination
    UpdateHallucination(adFixedDelta);

    //////////////////////
    // Align with ground ray
    UpdateAlignEntityWithGroundRay(adFixedDelta);

    //////////////////////
    // Debug
    /*Log("Animations\n------------------\n");
    for(int i=0; i<mpMeshEntity->GetAnimationStateNum(); ++i)
    {
        cAnimationState *pState = mpMeshEntity->GetAnimationState(i);
        if(pState->GetWeight() == 0 || pState->IsActive()==false) continue;
        Log("  %s \tt: %f w:%f\n", pState->GetName().c_str(), pState->GetRelativeTimePosition(), pState->GetWeight());
    }*/
}

//-----------------------------------------------------------------------

void iLuxEnemy::OnRenderSolid(cRendererCallbackFunctions* apFunctions)
{
    //return;
    iPhysicsWorld *pPhysicsWorld = mpMap->GetPhysicsWorld();

    //pPhysicsWorld->RenderShapeDebugGeometry(mpCharBody->GetCurrentShape(), mpCharBody->GetMoveMatrix(), apFunctions->GetLowLevelGfx(),cColor(1,1));

    mpPathfinder->OnRenderSolid(apFunctions);
    mpMover->OnRenderSolid(apFunctions);

    apFunctions->GetLowLevelGfx()->DrawSphere(mvLastKnownPlayerPos, 0.3f, cColor(1, 0, 0));


    ////////////////////////////////////////
    // See max range
    cLuxPlayer *pPlayer = gpBase->mpPlayer;

    // Set up variables
    iCharacterBody *pPlayerBody = gpBase->mpPlayer->GetCharacterBody();
    float fDist = cMath::Vector3Dist(pPlayerBody->GetPosition(), mpCharBody->GetPosition());

    // Check if crouching
    bool bCrouching = false;
    if(pPlayer->GetCurrentMoveState() == eLuxMoveState_Normal)
    {
        cLuxMoveState_Normal *pNormalMove = static_cast<cLuxMoveState_Normal *>(pPlayer->GetCurrentMoveStateData());
        if(pNormalMove->IsCrouching())
        {
            bCrouching = true;
        }
    }

    // Edit Range
    float fMaxRange = mfSightRange;

    if(pPlayer->GetHelperLightLevel()->GetNormalLightLevel() < mfPlayerInDarknessLightLevel && pPlayer->GetAvgSpeed() < 0.05f)
    {
        //Must match UpdateCanSeePlayer, otherwise the debug sphere lies.
        fMaxRange = mfDarknessSightRange * mfDarknessStillSightRangeMul;
    }

    if(bCrouching)
    {
        fMaxRange = fMaxRange * mfCrouchVisibleRangeMul;
    }

    apFunctions->GetLowLevelGfx()->DrawSphere(mpCharBody->GetPosition(), fMaxRange, cColor(0, 1, 1));

    OnRenderSolidImplemented(apFunctions);
}

//-----------------------------------------------------------------------

bool iLuxEnemy::CanInteract(iPhysicsBody *apBody)
{
    return false;
}

bool iLuxEnemy::OnInteract(iPhysicsBody *apBody, const cVector3f &avPos)
{
    return false;
}

//-----------------------------------------------------------------------

void iLuxEnemy::OnConnectionStateChange(iLuxEntity *apEntity, int alState)
{

}

//-----------------------------------------------------------------------

eLuxFocusCrosshair iLuxEnemy::GetFocusCrosshair(iPhysicsBody *apBody, const cVector3f &avPos)
{
    return eLuxFocusCrosshair_LastEnum;
}

//-----------------------------------------------------------------------

iEntity3D *iLuxEnemy::GetAttachEntity()
{
    return mpMeshEntity;
}

//-----------------------------------------------------------------------

void iLuxEnemy::GiveDamage(float afAmount, int alStrength)
{
    if(mfHealth > 0)
    {
        if(alStrength < mlToughness - 1)
        {
            afAmount = 0;
        }
        else if(alStrength == mlToughness - 1)
        {
            afAmount *= 0.5;
        }
    }

    afAmount *= GetDamageMul(afAmount, alStrength);

    mfHealth -= afAmount;

    gpBase->mpDebugHandler->AddMessage(_W("Enemy damage ") + cString::ToStringW(afAmount), false);

    if(mfHealth <= 0)
    {
        ChangeSoundState(eLuxEnemySoundState_Silent);
        ChangeState(eLuxEnemyState_Dead);

        RunCallbackFunc("OnDeath");
    }
    else
    {
        SendMessage(eLuxEnemyMessage_TakeHit, 0, false, 0, afAmount, alStrength);
        OnDamage(afAmount, alStrength);
    }
}

//-----------------------------------------------------------------------

void iLuxEnemy::ShowPlayerPosition()
{
    mvLastKnownPlayerPos = gpBase->mpPlayer->GetCharacterBody()->GetFeetPosition();
}

void iLuxEnemy::AlertOfPlayerPresence()
{
    if(TriggersDisabled())
    {
        return;
    }

    ShowPlayerPosition();
    if(    mCurrentState == eLuxEnemyState_Idle ||    mCurrentState == eLuxEnemyState_Patrol)
    {
        ChangeState(eLuxEnemyState_Search);
    }
}

//-----------------------------------------------------------------------

void iLuxEnemy::ChangeState(eLuxEnemyState aState)
{
    if(aState == eLuxEnemyState_LastEnum)
    {
        return;
    }
    if(mCurrentState == aState)
    {
        return;
    }

    //Log("State %s' -> '%s' LOS: %d\n", cString::To8Char(gsLuxEnemyStates[mCurrentState]).c_str(), cString::To8Char(gsLuxEnemyStates[aState]).c_str(),
    //                                    mbCanSeePlayer);

    mNextState = aState;
}

//-----------------------------------------------------------------------

void iLuxEnemy::ChangePose(eLuxEnemyPoseType aPose, bool abSendMessage)
{
    if(mCurrentPose == aPose)
    {
        return;
    }

    //Make sure the enemy is still and stays so for 0.5 seconds, and animation is updated for that.
    mpCharBody->StopMovement();
    mpCharBody->SetMoveDelay(0.5);
    mpMover->UpdateMoveAnimation(0.001f);

    //Set new pose state
    eLuxEnemyPoseType prevPose = mCurrentPose;
    mCurrentPose = aPose;

    //Make sure that the correct animation is set.
    mpMover->mMoveState = eLuxEnemyMoveState_LastEnum;
    mpMover->UpdateMoveAnimation(0.001f);

    if(abSendMessage)
    {
        SendMessage(eLuxEnemyMessage_ChangePose, 0, false, 0,0, aPose);
    }
}

//-----------------------------------------------------------------------

void iLuxEnemy::ChangeMoveType(eLuxEnemyMoveType aMoveType)
{
    if(mCurrentMoveType == aMoveType)
    {
        return;
    }

    mCurrentMoveType = aMoveType;

    mpMover->mMoveState = eLuxEnemyMoveState_LastEnum;
    mpMover->UpdateMoveAnimation(0.001f);
}

//-----------------------------------------------------------------------

void iLuxEnemy::SendMessage(eLuxEnemyMessage aType, float afTime, bool abLocalScope, const cVector3f& avX, float afX, int alX)
{
    if(mbDisabled)
    {
        return;
    }
    if(    TriggersDisabled() &&
            aType > eLuxEnemyMessage_EndOfPath &&
            aType != eLuxEnemyMessage_PlayerInRange &&
            aType != eLuxEnemyMessage_PlayerOutOfRange &&
            aType != eLuxEnemyMessage_ChangePose
      )
    {
        return;
    }

    if(aType == eLuxEnemyMessage_PlayerInRange)
    {
        gpBase->mpProgressLogHandler->AddLog(eLuxProgressLogLevel_Low, "Enemy '" + msName + "'  is in range");
    }

    cLuxStateMessage message;
    message.mfCount = afTime;
    message.mfTime = afTime;
    message.mState = abLocalScope ? mCurrentState : eLuxEnemyState_LastEnum;
    message.mType = aType;
    message.mvCustomValue = avX;
    message.mfCustomValue = afX;
    message.mlCustomValue = alX;

    mlstMessages.push_back(message);
}

//-----------------------------------------------------------------------

void iLuxEnemy::PlayScriptedAnimation(const tString &asName, bool abLoop)
{
    PlayAnim( asName, abLoop, 0.5f );
}

//-----------------------------------------------------------------------

void iLuxEnemy::PlayAnim(    const tString &asName, bool abLoop, float afFadeTime,
                             bool abDependsOnSpeed, float afSpeedMul,
                             bool abSyncWithPrevFrame,
                             bool abOverideMoveState,
                             bool abUseMoveAnimWhenCurrentIsOver,
                            bool abCanBlend,
                            bool abPlayTransition)
{
    //if not using animations, then return.
    if(mbUseAnimations == false)
    {
        return;
    }

    //Check if the animation is already playing.
    if(    mpCurrentAnimation != NULL &&
            mpCurrentAnimation->GetName() == asName &&
            mpCurrentAnimation->IsActive() &&
            mpCurrentAnimation->IsOver() == false)
    {
        return;
    }

    //////////////////////////
    //Get animation
    cAnimationState *pNewAnim = mpMeshEntity->GetAnimationStateFromName(asName);
    if(pNewAnim == NULL)
    {
        Warning("Animation '%s' does not exist!\n", asName.c_str());

        if(abLoop == false)
        {
            SendMessage(eLuxEnemyMessage_AnimationOver, 0.5f, true);
        }
        return;
    }

    ///////////////////////////////
    // Handle transition
    if(abPlayTransition)
    {
        float fCurrentTimePos = -1;
        if(mpCurrentAnimation!=NULL)
        {
            fCurrentTimePos = mpCurrentAnimation->GetTimePosition();
        }


        int lPrevIndex = mpCurrentAnimation ? mpMeshEntity->GetAnimationStateIndex(mpCurrentAnimation->GetName()) : -1;
        if(mlNextAnimationIndex>=0)
        {
            lPrevIndex = mlNextAnimationIndex;
        }
        cAnimationTransition *pTrans = pNewAnim->GetTransitionFromPrevAnim(lPrevIndex, fCurrentTimePos);
        if(pTrans)
        {
            mlNextAnimationIndex = mpMeshEntity->GetAnimationStateIndex(asName);
            mbNextAnimationLoop = abLoop;
            mbNextAnimationDependsOnSpeed = abDependsOnSpeed;
            mfNextAnimSpeedMul = afSpeedMul;
            mbNextAnimUseMoveAnimWhenCurrentIsOver = abUseMoveAnimWhenCurrentIsOver;
            mbNextAnimOverideMoveState = abOverideMoveState;

            pNewAnim = GetMeshEntity()->GetAnimationState(pTrans->mlAnimId);
            abLoop = false; //transitions never loop!
            abDependsOnSpeed = false;
            afSpeedMul = 1.0f;
            abUseMoveAnimWhenCurrentIsOver = false;

            //Always play at normal speed, the state can still have a speed from an earlier use.
            pNewAnim->SetSpeed(1.0f);
        }
        else
        {
            mlNextAnimationIndex = -1;
        }
    }
    else
    {
        mlNextAnimationIndex = -1;
    }

    //////////////////////////
    //Start animation and fade previous
    bool bNewAnimWasFading = pNewAnim->IsFading();
    bool bNewAnimWasFadingOut = pNewAnim->IsActive() && pNewAnim->IsFadingOut();
    pNewAnim->SetActive(true);

    //The animation can still be fading out from when it was last played (e.g. BreakDoor being
    //replayed right after it ended). SetActive(true) does nothing on an active state, so the fade
    //out would go on, reach zero weight and deactivate the animation. The enemy is then left with no
    //active animation (bind/T-pose), the animation never ends and no AnimationOver is sent, so it
    //stays stuck in its state until something else (like getting hit) changes it.
    if(pNewAnim->IsFadingOut())
    {
        pNewAnim->SetFadeStep(0);
    }

    if(mpCurrentAnimation && mpCurrentAnimation != pNewAnim)
    {
        if ( afFadeTime == 0.0f )
        {
            mpCurrentAnimation->SetActive(false);
            pNewAnim->SetWeight(1.0f);
        }
        else
        {
            mpCurrentAnimation->FadeOut(afFadeTime);
            //An animation that was fading out still holds part of the pose, fade back in from
            //there instead of dropping it to zero weight.
            if(bNewAnimWasFading==false || (abLoop==false && bNewAnimWasFadingOut==false))
            {
                pNewAnim->SetWeight(0);
            }
            pNewAnim->FadeIn(afFadeTime);
        }
    }
    else
    {
        pNewAnim->SetWeight(1.0f);
    }

    //If no other active animation has any weight left (e.g. the move animation was started at zero
    //weight this same frame and is now faded out again), fading in from zero means a total weight of
    //zero. Weights are only normalized when the total is above zero, so the skeleton would show its
    //bind pose (T/A-pose) for a frame. Start at full weight instead, there is nothing to blend from.
    if(pNewAnim->GetWeight() <= 0.0f)
    {
        float fOtherWeight = 0.0f;
        for(int i = 0; i < mpMeshEntity->GetAnimationStateNum(); ++i)
        {
            cAnimationState *pState = mpMeshEntity->GetAnimationState(i);
            if(pState != pNewAnim && pState->IsActive())
            {
                fOtherWeight += pState->GetWeight();
            }
        }
        if(fOtherWeight <= 0.0f)
        {
            pNewAnim->SetWeight(1.0f);
            pNewAnim->SetFadeStep(0);
        }
    }
    pNewAnim->SetLoop(abLoop);

    /////////////////////////////////////////
    //Check if this animation should start at the same place as the previous
    if(abSyncWithPrevFrame && mpCurrentAnimation)
    {
        pNewAnim->SetRelativeTimePosition(mpCurrentAnimation->GetRelativeTimePosition());
    }
    else
    {
        pNewAnim->SetTimePosition(0);
    }

    /////////////////////////////////////////
    //Set up vars according to args
    pNewAnim->SetCanBlend( abCanBlend );
    mpCurrentAnimation  = pNewAnim;

    mbAnimationIsSpeedDependant = abDependsOnSpeed;
    mfAnimationSpeedMul = afSpeedMul;
    mbUseMoveAnimWhenCurrentIsOver = abUseMoveAnimWhenCurrentIsOver;

    mpMover->SetOverideMoveState(abOverideMoveState);
}

//-----------------------------------------------------------------------

void iLuxEnemy::FadeOutCurrentAnim(float afFadeTime)
{
    if(mpCurrentAnimation == NULL)
    {
        return;
    }
    if(mpCurrentAnimation->IsLooping() || (mlNextAnimationIndex>=0 && mbNextAnimationLoop))
    {
        return;
    }

    mpCurrentAnimation->FadeOut(afFadeTime);

    mpCurrentAnimation = NULL;
    mlNextAnimationIndex= -1;

    if(mbUseMoveAnimWhenCurrentIsOver)
    {
        mpMover->UseMoveStateAnimations();
    }
}

//-----------------------------------------------------------------------

float iLuxEnemy::ConvertAnimToAbsoluteTime(float afRelativeTimePosition)
{
    if(mpCurrentAnimation == NULL)
    {
        return 0;
    }

    return mpCurrentAnimation->GetLength() * afRelativeTimePosition;
}

//-----------------------------------------------------------------------

cSoundEntity *iLuxEnemy::PlaySound(const tString &asName)
{
    if(asName == "")
    {
        return NULL;
    }

    cSoundEntity *pSound = mpMap->GetWorld()->CreateSoundEntity("EnemySound", asName, true);
    if(pSound)
    {
        //pSound->SetPosition(mpCharBody->GetPosition());
        if(mpMeshEntity)
        {
            mpMeshEntity->AddChild(pSound);
        }
    }

    return pSound;
}

//-----------------------------------------------------------------------

void iLuxEnemy::SetPositionAtStartPos()
{
    mpCharBody->SetFeetPosition(mvStartPosition);
}

//-----------------------------------------------------------------------

void iLuxEnemy::ResetProperties()
{
    SetPositionAtStartPos();
    ChangeState(eLuxEnemyState_Idle);

    mbCausesSanityDecrease = mbCausesSanityDecreaseAsDefault;

    mbDisabled = false;
    mfLookForPlayerCount = 0;
    mbCanSeePlayer = false;
    mlPlayerInLOSCount = 0;
    mbPlayerDetected = false;
    mbPlayerInRange = false;

    mfCheckAtDoorCount = 0;
    mbStuckAtDoor = false;

    mbHuntDirect = false;
    mvHuntDirectPlayerPos = 0;
    mfHuntDirectCount = 0;

    mfDarknessGlowAlpha = 0;
    mfDarknessGlowUpdateCount = 0;

    mfFOVMul = 1.0f;

    mfDamageCount = 0;

    mvLastKnownPlayerPos = 0;
    mfLastPlayerPosCount = 0;

    mlCurrentPatrolNode = 0;

    mlAttackHitCounter = 0;

    mbIsSeenByPlayer = false;

    mbSkipVisibilityRangeHandicaps = false;

    mCurrentPose     = eLuxEnemyPoseType_Biped;
    mCurrentMoveType = eLuxEnemyMoveType_Normal;

    SetMoveSpeed(eLuxEnemyMoveSpeed_Walk);

    OnResetProperties();
}

//-----------------------------------------------------------------------

void iLuxEnemy::FadeToSmoke(bool abPlaySound)
{
    ///////////////////////////
    //Add particles at skeleton bones
    if(mpMeshEntity->GetMesh()->GetSkeleton())
    {
        cWorld *pWorld = mpMap->GetWorld();
        for(int i = 0; i < mpMeshEntity->GetBoneStateNum(); ++i)
        {
            cBoneState *pBone = mpMeshEntity->GetBoneState(i);

            //Check "size" of bone
            tString sPSFile = "ps_enemy_disappear_per_bone.ps";
            if(pBone->GetParent())
            {
                float fDist = cMath::Vector3Dist(pBone->GetLocalPosition(), pBone->GetParent()->GetLocalPosition());
                if(fDist < 0.1f)
                {
                    sPSFile = "ps_enemy_disappear_per_bone_small.ps";
                }
            }

            cParticleSystem *pPS = pWorld->CreateParticleSystem("Disappear", sPSFile, 0.3f);
            pPS->SetPosition(pBone->GetWorldPosition());
        }
    }

    ///////////////////////////
    //Dissolve mesh
    if(mpMeshEntity->IsVisible())
    {
        gpBase->mpMapHandler->GetCurrentMap()->AddDissolveEntity(mpMeshEntity, 1);
    }
    SetActive(false);

    ///////////////////////////
    //Play sound
    if(abPlaySound)
    {
        gpBase->mpHelpFuncs->PlayGuiSoundData("enemy_hallucination_disappear", eSoundEntryType_Gui);
    }
}

//-----------------------------------------------------------------------

void iLuxEnemy::AddPatrolNode(cAINode *apNode, float afWaitTime, const tString & asAnimation, bool abLoopAnimation)
{
    cLuxEnemyPatrolNode patrolNode;

    patrolNode.mfWaitTime = afWaitTime;
    patrolNode.mpNode = apNode;
    patrolNode.msAnimation = asAnimation;
    patrolNode.mbLoopAnimation = abLoopAnimation;

    //A Machine for Pigs: the first node starts the patrol. The children have no other way out of idle,
    //their scripts only activate them and add nodes. The Dark Descent waits for the player to be in range.
    //Checked before the node is added, there is always at least one afterwards.
    if(mvPatrolNodes.empty() && (gpBase->IsMFP() || mEnemyType == eLuxEnemyType_Child))
    {
        ChangeState(eLuxEnemyState_Patrol);
    }

    mvPatrolNodes.push_back(patrolNode);

    //Nodes added while the enemy is chasing or searching: the script wants it to go there from here,
    //in that order (see SetCurrentPatrolNodeToClosest). This checks the state the enemy is in and not
    //the one it is about to enter, SetEnemyDisableTriggers may just have asked for patrol.
    if( mCurrentState != eLuxEnemyState_Idle && mCurrentState != eLuxEnemyState_Wait &&
            mCurrentState != eLuxEnemyState_Patrol && mCurrentState != eLuxEnemyState_GoHome &&
            mCurrentState != eLuxEnemyState_LastEnum)
    {
        mbPatrolRouteIsNew = true;
    }
}

void iLuxEnemy::ClearPatrolNodes()
{
    mvPatrolNodes.clear();

    mlCurrentPatrolNode = 0;
    mbPatrolRouteIsNew = false;
}

//-----------------------------------------------------------------------

void iLuxEnemy::SetCurrentPatrolNodeToClosest()
{
    if(mvPatrolNodes.size() < 2)
    {
        return;
    }

    //A script sent the enemy on this route during the chase. Follow it from the start, the closest node
    //can be the last one and then the enemy would turn around and leave.
    if(mbPatrolRouteIsNew)
    {
        return;
    }

    std::vector<float> vDistances;
    bool bHasPathDistances = mpPathfinder->CalcPathDistances(vDistances, 99999.0f);

    //Already on the way from the previous node to the current one: go on. The previous one may well be
    //closer, but going back to it would undo what the enemy has walked so far.
    cLuxEnemyPatrolNode *pCurrentNode = GetCurrentPatrolNode();
    cLuxEnemyPatrolNode *pPrevNode = GetPreviousPatrolNode();
    if(pCurrentNode && pPrevNode && pCurrentNode->mpNode && pPrevNode->mpNode)
    {
        const cVector3f &vCurrentPos = pCurrentNode->mpNode->GetPosition();

        int lNodeIdx = pCurrentNode->mpNode->GetIndex();
        bool bByPath = bHasPathDistances && lNodeIdx >= 0 && lNodeIdx < (int)vDistances.size() && vDistances[lNodeIdx] >= 0;
        float fDist = bByPath ? vDistances[lNodeIdx] : cMath::Vector3Dist(mpCharBody->GetFeetPosition(), vCurrentPos);

        if(fDist <= cMath::Vector3Dist(pPrevNode->mpNode->GetPosition(), vCurrentPos))
        {
            return;
        }
    }

    int lBestIdx = -1;
    float fBestDist = 0;
    bool bBestIsByPath = false;

    for(size_t i = 0; i < mvPatrolNodes.size(); ++i)
    {
        cAINode *pNode = mvPatrolNodes[i].mpNode;
        if(pNode == NULL)
        {
            continue;
        }

        //Walking distance if the node can be reached, else straight line (only used if no node can be reached).
        int lNodeIdx = pNode->GetIndex();
        bool bByPath = bHasPathDistances && lNodeIdx >= 0 && lNodeIdx < (int)vDistances.size() && vDistances[lNodeIdx] >= 0;
        float fDist = bByPath ? vDistances[lNodeIdx] : cMath::Vector3Dist(mpCharBody->GetFeetPosition(), pNode->GetPosition());

        if(lBestIdx < 0 || (bByPath && bBestIsByPath == false) || (bByPath == bBestIsByPath && fDist < fBestDist))
        {
            lBestIdx = (int)i;
            fBestDist = fDist;
            bBestIsByPath = bByPath;
        }
    }

    if(lBestIdx >= 0)
    {
        mlCurrentPatrolNode = lBestIdx;
    }
}

//-----------------------------------------------------------------------

bool iLuxEnemy::ShouldRoam()
{
    return mvPatrolNodes.empty() && (mbRoaming || mbHasLostPlayer);
}

//-----------------------------------------------------------------------

cAINode *iLuxEnemy::GetRoamNode()
{
    cVector3f vPlayerPos = gpBase->mpPlayer->GetCharacterBody()->GetFeetPosition();

    //Drift towards the player when far away, enemies far out of range get disabled.
    float fBias = DistToPlayer() > mfActivationDistance * 0.5f ? 2.0f : 0.25f;

    cAINode *pNode = mpPathfinder->GetRoamNode(8.0f, 28.0f, &vPlayerPos, fBias);
    if(pNode == NULL)
    {
        //Small area or not many nodes, take anything that is a bit away.
        pNode = mpPathfinder->GetRoamNode(2.0f, 60.0f, &vPlayerPos, fBias);
    }

    return pNode;
}

//-----------------------------------------------------------------------

cAINode *iLuxEnemy::GetSearchNodeNearPlayer(float afMinDist, float afMaxDist)
{
    cVector3f vPlayerPos = gpBase->mpPlayer->GetCharacterBody()->GetFeetPosition();

    //Do not walk across the whole map for a search spot.
    float fMaxPathDist = cMath::Max(40.0f, DistToPlayer() * 3.0f);

    cAINode *pNode = mpPathfinder->GetReachableNodeNearPos(vPlayerPos, afMinDist, afMaxDist, fMaxPathDist);
    if(pNode == NULL)
    {
        //Old way: any node near the player that the enemy can get to.
        pNode = mpPathfinder->GetNodeAtPos(vPlayerPos, afMinDist, afMaxDist, false, false, true, NULL);
    }

    return pNode;
}

//-----------------------------------------------------------------------

bool iLuxEnemy::InvestigateMoveToSound(bool abRetry)
{
    if(abRetry)
    {
        ++mlInvestigateTries;
        if(mlInvestigateTries >= 3)
        {
            return false;
        }
    }
    else
    {
        mlInvestigateTries = 0;
        mpInvestigateNode = NULL;
        mbInvestigateWentOnToSound = false;
    }

    //A node near the sound that can be seen from it. On a retry, not the one that failed.
    cAINode *pNode = mpPathfinder->GetNodeAtPos(mvTempPos, 0, 10, true, true, true, mpInvestigateNode, 1);

    //Else the closest place the enemy can walk to, e.g. under a ledge when the sound came from up there.
    //If even that is far from the sound (another floor, across a gap), there is no point going.
    if(pNode == NULL)
    {
        pNode = mpPathfinder->GetClosestReachableNode(mvTempPos, 15.0f, 60.0f, mpInvestigateNode);
    }

    if(pNode == NULL)
    {
        return false;
    }

    mpInvestigateNode = pNode;
    mpPathfinder->MoveTo(pNode->GetPosition());

    return true;
}

bool iLuxEnemy::InvestigateGoOnToSound()
{
    if(mbInvestigateWentOnToSound)
    {
        return false;
    }

    cVector3f vFeet = mpCharBody->GetFeetPosition();

    //Only sounds on about the same floor. One from a ledge or the floor above can't be walked to.
    if(std::fabs(mvTempPos.y - vFeet.y) > 1.5f)
    {
        return false;
    }

    cVector3f vGoal(mvTempPos.x, vFeet.y, mvTempPos.z);
    if(cMath::Vector3Dist(vGoal, vFeet) < 1.5f)
    {
        return false;
    }

    //Walls stop it, doors and props don't: it walks into a closed door, gets stuck at it and breaks it.
    //(In vanilla, a closed door made the check for a node near the sound fail, so the enemy walked
    //straight at the sound and broke in. Since that check works, it stopped at a node outside.)
    if(mpPathfinder->MoveStraightTo(vGoal, eAIFreePathFlag_SkipDynamic) == false)
    {
        return false;
    }

    mbInvestigateWentOnToSound = true;
    return true;
}

//-----------------------------------------------------------------------

cLuxEnemyPatrolNode *iLuxEnemy::GetCurrentPatrolNode()
{
    if(mlCurrentPatrolNode >= (int)mvPatrolNodes.size() || mlCurrentPatrolNode < 0)
    {
        return NULL;
    }

    return &mvPatrolNodes[mlCurrentPatrolNode];
}

cLuxEnemyPatrolNode* iLuxEnemy::GetPreviousPatrolNode()
{
    if(mlCurrentPatrolNode>= (int)mvPatrolNodes.size() || mlCurrentPatrolNode<0)
    {
        return NULL;
    }

    if (mlCurrentPatrolNode == 0 )
    {
        return &mvPatrolNodes[mvPatrolNodes.size() - 1];
    }
    else
    {
        return &mvPatrolNodes[mlCurrentPatrolNode - 1];
    }
}

bool iLuxEnemy::IsAtLastPatrolNode()
{
    return mlCurrentPatrolNode >= (int)mvPatrolNodes.size() - 1;
}

bool iLuxEnemy::IsAtFirstPatrolNode()
{
    return mlCurrentPatrolNode <= 0;
}

void iLuxEnemy::IncCurrentPatrolNode(bool abLoopIfAtEnd)
{
    mbPatrolRouteIsNew = false; //Got to a node, the route has been started.

    mlCurrentPatrolNode++;
    if(mlCurrentPatrolNode >= (int)mvPatrolNodes.size())
    {
        if(abLoopIfAtEnd)
        {
            mlCurrentPatrolNode = 0;
        }
        else
        {
            mlCurrentPatrolNode = (int)mvPatrolNodes.size() - 1;
        }
    }
}

void iLuxEnemy::DecCurrentPatrolNode(bool abLoopIfAtStart)
{
    mlCurrentPatrolNode--;

    if(mlCurrentPatrolNode < 0 )
    {
        if(abLoopIfAtStart)
        {
            mlCurrentPatrolNode = (int)mvPatrolNodes.size()-1;
        }
        else
        {
            mlCurrentPatrolNode = 0;
        }
    }
}

//-----------------------------------------------------------------------

void iLuxEnemy::SetDisableTriggers(bool abX)
{
    mbDisableTriggers = abX;

    if(mbDisableTriggers)
    {
        OnDisableTriggers();
    }
}

//-----------------------------------------------------------------------

void iLuxEnemy::SetDisabled(bool abX)
{
    mbDisabled = abX;

    if(mbDisabled)
    {
        mpPathfinder->Stop();
    }
}

//-----------------------------------------------------------------------

bool iLuxEnemy::InRangeOfFood(iPhysicsBody *apFoodBody)
{
    //TODO: Some general check here?
    return false;
}

//-----------------------------------------------------------------------

string &iLuxEnemy::GetCurrentEnemyStateName()
{
    msPolledEnemyStateName = cString::To8Char(gsLuxEnemyStates[mCurrentState]);
    return msPolledEnemyStateName;
}

//-----------------------------------------------------------------------

float iLuxEnemy::DrawDebug(cGuiSet *apSet, iFontData *apFont, float afStartY)
{
    if(mbDisabled)
    {
        return afStartY;
    }

    apSet->DrawFont(apFont, cVector3f(5, afStartY, 10), 13, cColor(1, 1), _W("Name: '%ls'"), cString::To16Char(msName).c_str());
    afStartY += 14;

    tWString sMoveState = mpMover->mbOverideMoveState ? _W("Animation") : gsMoveStates[mpMover->mMoveState];
    apSet->DrawFont(apFont, cVector3f(5,afStartY,10),13,cColor(1,1),
                    _W("  State: '%ls' MoveState: '%ls' Pose: '%ls' PatrolNode: %d"),
                    gsLuxEnemyStates[mCurrentState].c_str(), sMoveState.c_str(), gsPoseStates[mCurrentPose].c_str(), mlCurrentPatrolNode);
    afStartY += 14;

    tWString sAnim = mpCurrentAnimation ? cString::To16Char(mpCurrentAnimation->GetName()): _W("NULL");
    float fMaxPos = mpCurrentAnimation ? mpCurrentAnimation->GetLength() : 0.0f;
    float fPos = mpCurrentAnimation ? mpCurrentAnimation->GetTimePosition() : 0.0f;
    float fSpeed = mpCurrentAnimation ? mpCurrentAnimation->GetSpeed() : 0.0f;
    bool bLoop = mpCurrentAnimation ? mpCurrentAnimation->IsLooping() : false;
    apSet->DrawFont(apFont, cVector3f(5,afStartY,10),13,cColor(1,1),
                    _W("  Anim: '%ls' pos: %0.2f / %0.2f Speed: %0.2f Loop: %d"),
                    sAnim.c_str(), fPos, fMaxPos,fSpeed, bLoop);
    afStartY += 14;

    apSet->DrawFont(apFont, cVector3f(5, afStartY, 10), 13, cColor(1, 1),
                    _W("PlayerSeen: %d PlayerDetected: %d PlayerInRange: %d StuckAtDoor: %d FOVMul: %f"),
                    mbCanSeePlayer ? 1 : 0, mbPlayerDetected ? 1 : 0, mbPlayerInRange ? 1 : 0, mbStuckAtDoor ? 1 : 0,
                    mfFOVMul);
    afStartY += 14;


    apSet->DrawFont(apFont, cVector3f(5, afStartY, 10), 13, cColor(1, 1),
                    _W("  Health: %f FOVMul: %f DistFromStart: %f StuckCounter: %f Speed: %f SpeedPercent: %f Vel: %f"),
                    mfHealth, mfFOVMul, cMath::Vector3Dist(mpCharBody->GetFeetPosition(), mvStartPosition), mpMover->GetStuckCounter(), mpMover->GetMoveSpeed(), mpMover->GetWantedSpeedAmount(),
                    mpCharBody->GetVelocity(gpBase->mpEngine->GetFixedDelta()).Length());
    afStartY += 14;

    apSet->DrawFont(apFont, cVector3f(5, afStartY, 10), 13, cColor(1, 1),
                    _W("  DistToPlayer: %f PlayerDirAmount: %f CurrentPatrolNode: %d MoverSpeedMul: %f"), DistToPlayer(), GetPlayerMovementTowardEnemyAmount(),
                    mlCurrentPatrolNode, mpMover->CalculateSpeedMul(1.0f / 60.0f));
    afStartY += 14;

    cVector3f vFeet = mpCharBody->GetFeetPosition();
    apSet->DrawFont(apFont, cVector3f(5, afStartY, 10), 13, cColor(1, 1),
                    _W("  Feet: %.3f %.3f %.3f OnGround: %d Moving: %d PathNodes: %d"), vFeet.x, vFeet.y, vFeet.z,
                    mpCharBody->IsOnGround() ? 1 : 0, mpPathfinder->IsMoving() ? 1 : 0, (int)mpPathfinder->GetNodeList()->size());
    afStartY += 14;

    //apSet->DrawFont(apFont, cVector3f(5,afStartY,10),13,cColor(1,1),
    //    _W("  Climbing: %d"), mpCharBody->IsClimbing());
    //afStartY += 14;


    return afStartY;
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PRIVATE METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

void iLuxEnemy::AddTransitionAnimation(const tString& asMainAnim, const tString& asTransAnim, const tString& asPrevAnim, float afMinTime, float afMaxTime)
{
    cAnimationState *pMainAnim = mpMeshEntity->GetAnimationStateFromName(asMainAnim);
    if(pMainAnim==NULL)
    {
        Error("Could not find animation '%s' to add a transitional animation to.\n", asMainAnim.c_str());
        return;
    }

    int lTransAnim = mpMeshEntity->GetAnimationStateIndex(asTransAnim);
    if(lTransAnim<0)
    {
        Error("Could not find animation '%s' to be used as a transitional animation\n", asTransAnim.c_str());
        return;
    }

    int lPrevAnim = asPrevAnim!="" ? mpMeshEntity->GetAnimationStateIndex(asPrevAnim) : -1;
    if(lPrevAnim<0 && asPrevAnim!="")
    {
        Error("Could not find animation '%s' to be used as a previous transitional animation\n", asPrevAnim.c_str());
        return;
    }

    pMainAnim->AddTransition(lTransAnim, lPrevAnim, afMinTime, afMaxTime);
}

//-----------------------------------------------------------------------

tString iLuxEnemy::GetCurrentPoseSuffix()
{
    switch(mCurrentPose)
    {
    case eLuxEnemyPoseType_Biped:
        return "Biped";
    case eLuxEnemyPoseType_Quadruped:
        return "Quadruped";

    }

    return "";
}

//-----------------------------------------------------------------------

bool iLuxEnemy::StateEvent(int alState, eLuxEnemyStateEvent aEvent, cLuxStateMessage *apMessage)
{
    bool bRet = StateEventImplement(alState, aEvent, apMessage);
    if(bRet == false)
    {
        bRet = StateEventImplement(-1, aEvent, apMessage);
    }

    return bRet;
}

//-----------------------------------------------------------------------

void iLuxEnemy::UpdateStateMachine(double adFixedDelta)
{
    //////////////////
    // Update
    CheckStateChange();
    StateEvent(mCurrentState, eLuxEnemyStateEvent_Update, NULL);
    CheckStateChange();

    //////////////////
    // Check messages
    for(tLuxStateMessageListIt it = mlstMessages.begin(); it != mlstMessages.end(); )
    {
        cLuxStateMessage& message = *it;

        ////////////////////////////
        //Check if the scope is right else remove
        if(message.mState != eLuxEnemyState_LastEnum && message.mState != mCurrentState)
        {
            it = mlstMessages.erase(it);
            continue;
        }

        ////////////////////////////
        //Check if message is to be sent
        message.mfCount -= (float)adFixedDelta;
        if(message.mfCount <= 0)
        {
            StateEvent(mCurrentState, eLuxEnemyStateEvent_Message, &message);
            it = mlstMessages.erase(it);
            continue;
        }

        ////////////////////////////
        //Inc iterator
        ++it;
    }

    CheckStateChange();
}

//-----------------------------------------------------------------------

void iLuxEnemy::CheckStateChange()
{
    if(mNextState != mCurrentState)
    {
        if(mCurrentState != eLuxEnemyState_LastEnum)
        {
            StateEvent(mCurrentState, eLuxEnemyStateEvent_Leave, NULL);

            gpBase->mpDebugHandler->AddAILogEntry(msName + ": " + cString::To8Char(gsLuxEnemyStates[mCurrentState]) +
                                                  " -> " + cString::To8Char(gsLuxEnemyStates[mNextState]));
        }

        mPreviousState = mCurrentState;
        mCurrentState = mNextState;
        StateEvent(mCurrentState, eLuxEnemyStateEvent_Enter, NULL);
    }

}

//-----------------------------------------------------------------------

void iLuxEnemy::ChangeSoundState(eLuxEnemySoundState aState)
{
    if(mSoundState == aState)
    {
        return;
    }

    mSoundState = aState;

    if(mpCurrentSound && mpMap->GetWorld()->SoundEntityExists(mpCurrentSound, mlCurrentSoundID))
    {
        mpCurrentSound->FadeOut(3.0f);
        mpCurrentSound = NULL;
    }

    mfAmbientSoundCount = cMath::RandRectf(mfAmbientSoundMinTime[mSoundState], mfAmbientSoundMaxTime[mSoundState]);
}

//-----------------------------------------------------------------------

void iLuxEnemy::UpdateSoundState(double adFixedDelta)
{
    if(mSoundState == eLuxEnemySoundState_Silent)
    {
        return;
    }
    if(msAmbientSound[mSoundState] == "")
    {
        return;
    }

    //If sound is playing still do nothing.
    if(mpCurrentSound && mpMap->GetWorld()->SoundEntityExists(mpCurrentSound, mlCurrentSoundID))
    {
        return;
    }

    mpCurrentSound = NULL;


    if(mfAmbientSoundCount <= 0)
    {
        mpCurrentSound = PlaySound(msAmbientSound[mSoundState]);
        if(mpCurrentSound )
        {
            mlCurrentSoundID = mpCurrentSound->GetCreationID();
        }
        mfAmbientSoundCount = cMath::RandRectf(mfAmbientSoundMinTime[mSoundState], mfAmbientSoundMaxTime[mSoundState]);
    }
    else
    {
        mfAmbientSoundCount -= (float)adFixedDelta;
    }
}

//-----------------------------------------------------------------------

void iLuxEnemy::UpdateAnimation(double adFixedDelta)
{
    if(mbUseAnimations == false)
    {
        return;
    }
    if(mpCurrentAnimation == NULL)
    {
        return;
    }

    if(mpMover->GetOverideMoveState() == false)
    {
        //The mover loops its own animations, but a transition to one of them (e.g. WalkStartBiped before
        //WalkBiped) does not loop and must be followed by the main animation when it is over. Otherwise
        //the enemy glides around in the last frame of the transition until the move state changes.
        if(mlNextAnimationIndex >= 0 && mbNextAnimOverideMoveState == false &&
                (mpCurrentAnimation->IsOver() || mpCurrentAnimation->IsActive() == false))
        {
            cAnimationState *pAnim = mpMeshEntity->GetAnimationState(mlNextAnimationIndex);
            mlNextAnimationIndex = -1;

            PlayAnim(pAnim->GetName(), mbNextAnimationLoop, 0.3f, mbNextAnimationDependsOnSpeed,
                     mfNextAnimSpeedMul, false, mbNextAnimOverideMoveState, mbNextAnimUseMoveAnimWhenCurrentIsOver,
                     pAnim->CanBlend(), false);
        }
        return;
    }

    //////////////////
    // Check for special event
    if(    mpCurrentAnimation->GetPreviousTimePosition() <= mpCurrentAnimation->GetSpecialEventTime() &&
            mpCurrentAnimation->GetTimePosition() > mpCurrentAnimation->GetSpecialEventTime())
    {
        SendMessage(eLuxEnemyMessage_AnimationSpecialEvent, 0, false);
    }

    //////////////////
    // Check if over
    //An overriding animation that has been deactivated (faded out to zero weight) will never
    //advance and so never be over. Treat it as over, else the enemy stands in bind/T-pose and
    //waits forever for an AnimationOver message (seen when breaking doors).
    bool bAnimOver = mpCurrentAnimation->IsOver();
    bool bAnimDeactivated = mpCurrentAnimation->IsActive() == false;
    if(bAnimDeactivated)
    {
        Log("Enemy '%s': animation '%s' was deactivated while playing, ending it.\n",
            msName.c_str(), mpCurrentAnimation->GetName().c_str());
        bAnimOver = true;
    }

    if(bAnimOver)
    {
        //Log("Anim over, next anim: %d\n", mlNextAnimationIndex);

        ////////////////////////////////////
        // The transition animation is over, start the main one
        if(mlNextAnimationIndex>=0)
        {
            cAnimationState *pAnim = mpMeshEntity->GetAnimationState(mlNextAnimationIndex);
            mlNextAnimationIndex = -1;

            if(pAnim)
            {
                PlayAnim(pAnim->GetName(), mbNextAnimationLoop, 0.3f, mbNextAnimationDependsOnSpeed,
                         mfNextAnimSpeedMul, false, mbNextAnimOverideMoveState, mbNextAnimUseMoveAnimWhenCurrentIsOver,
                         pAnim->CanBlend(),false);
            }
            else
            {
                if(mpMover->GetOverideMoveState())
                {
                    //A deactivated animation always hands back to the move animations, so the
                    //enemy is not left without animation and this does not fire every frame.
                    if(mbUseMoveAnimWhenCurrentIsOver || bAnimDeactivated)
                    {
                        mpMover->UseMoveStateAnimations();
                    }
                    SendMessage(eLuxEnemyMessage_AnimationOver,0,false);
                }
            }
        }
        ////////////////////////////////////
        // No transition!
        else
        {
            if(mpMover->GetOverideMoveState())
            {
                if(mbUseMoveAnimWhenCurrentIsOver || bAnimDeactivated)
                {
                    mpMover->UseMoveStateAnimations();
                }
                SendMessage(eLuxEnemyMessage_AnimationOver,0,false);
            }
        }
    }

    //////////////////
    // Update speed if needed.
    if(mbAnimationIsSpeedDependant && mpMover->GetOverideMoveState())
    {
        float fSpeed = mpCharBody->GetVelocity(adFixedDelta).Length();
        if(mpCharBody->GetMoveSpeed(eCharDir_Forward) < 0)
        {
            fSpeed = -fSpeed;
        }

        mpCurrentAnimation->SetSpeed(std::fabs(fSpeed) * mfMoveSpeedAnimMul);
    }
}

//-----------------------------------------------------------------------

void iLuxEnemy::UpdateCharBody(double adFixedDelta)
{
    float fMul = mpMover->CalculateSpeedMul(adFixedDelta);

    mpCharBody->SetMaxPositiveMoveSpeed(eCharDir_Forward, mfForwardSpeed * fMul);
    mpCharBody->SetMaxNegativeMoveSpeed(eCharDir_Forward, mfBackwardSpeed * fMul);
    mpCharBody->SetMoveAcc(eCharDir_Forward, mfForwardAcc);
    mpCharBody->SetMoveDeacc(eCharDir_Forward, mfForwardDeacc);
}

//-----------------------------------------------------------------------

void iLuxEnemy::UpdateCanSeePlayer(double adFixedDelta)
{
    cLuxPlayer *pPlayer = gpBase->mpPlayer;

    if(pPlayer->IsDead())
    {
        mbCanSeePlayer = false;
        return;
    }

    if(TriggersDisabled())
    {
        mbCanSeePlayer = false;
        return;
    }

    if(mbBlind)
    {
        mvLastKnownPlayerPos = gpBase->mpPlayer->GetCharacterBody()->GetFeetPosition();
        mbCanSeePlayer = false;
        return;
    }

    ////////////////////////////////
    //Check if it is time to check for player
    mfLookForPlayerCount -= (float)adFixedDelta;
    if(mfLookForPlayerCount > 0)
    {
        return;
    }
    mfLookForPlayerCount = 0.3f;

    /////////////////////////////
    // Set up variables
    iCharacterBody *pPlayerBody = gpBase->mpPlayer->GetCharacterBody();

    float fDist = cMath::Vector3Dist(pPlayerBody->GetPosition(), mpCharBody->GetPosition());

    bool bLanternOn = gpBase->mpPlayer->GetHelperLantern()->IsActive();

    ////////////////////////
    // Check if crouching
    bool bCrouching = false;
    if(pPlayer->GetCurrentMoveState() == eLuxMoveState_Normal)
    {
        cLuxMoveState_Normal *pNormalMove = static_cast<cLuxMoveState_Normal *>(pPlayer->GetCurrentMoveStateData());
        if(pNormalMove->IsCrouching())
        {
            bCrouching = true;
        }
    }

    ////////////////////////
    // Check range
    float fMaxRange = mfSightRange;

    if(bLanternOn)
    {
        fMaxRange *= 1.5f;
    }

    if(bLanternOn == false && pPlayer->GetHelperLightLevel()->GetNormalLightLevel() < mfPlayerInDarknessLightLevel && pPlayer->GetAvgSpeed() < 0.05f &&
            mbSkipVisibilityRangeHandicaps == false)
    {
        //The outer if already requires the player to stand still, so this always applies.
        fMaxRange = mfDarknessSightRange * mfDarknessStillSightRangeMul;
    }

    if(bCrouching && bLanternOn == false && mbSkipVisibilityRangeHandicaps == false)
    {
        fMaxRange = fMaxRange * mfCrouchVisibleRangeMul;
    }

    //A lit lantern can't be outrun: once the enemy is after the player, it is seen from any distance.
    //(The original game got this by accident, the lantern made the sight range grow without end.)
    bool bIgnoreRange = bLanternOn && IsChasingPlayer();

    if(fMaxRange < fDist && bIgnoreRange == false)
    {
        if(mbCanSeePlayer == false)
        {
            SendMessage(eLuxEnemyMessage_PlayerUnseen, 0, false);
        }
        mbCanSeePlayer = false;
        mlPlayerInLOSCount = 0;
        return;
    }

    ////////////////////////
    // Get the min dist (use to check if player is close enough to be seen no matter what)
    float fMinDist =    mpCharBody->GetCurrentBody()->GetBoundingVolume()->GetRadius() +
                        pPlayerBody->GetCurrentBody()->GetBoundingVolume()->GetRadius() + 0.05f;

    //Skip the FOV test if really close to the player.
    bool bUseFOV = (fDist >= fMinDist);

    ////////////////////////////////
    //Player is in LOS
    //TODO: Skipping closer than min dist test! Put back?
    if(LineOfSight(pPlayerBody->GetPosition(), pPlayerBody->GetSize(), bUseFOV))
    {
        if(mlPlayerInLOSCount >= 2)
        {
            if(mbCanSeePlayer == false)
            {
                SendMessage(eLuxEnemyMessage_PlayerSeen, 0, false);
            }
            mbCanSeePlayer = true;
        }
        else
        {
            mlPlayerInLOSCount++;
        }
    }
    ////////////////////////////////
    //Player is NOT in LOS
    else
    {
        if(mlPlayerInLOSCount > 0)
        {
            mlPlayerInLOSCount = 0;

            if(mbCanSeePlayer == false)
            {
                SendMessage(eLuxEnemyMessage_PlayerUnseen, 0, false);
            }
            mbCanSeePlayer = false;
        }
    }

}

//-----------------------------------------------------------------------

void iLuxEnemy::UpdatePlayerDetected(double adFixedDelta)
{
    if(gpBase->mpPlayer->IsDead() || TriggersDisabled())
    {
        return;
    }

    bool bDetected = PlayerIsDetected();

    if(bDetected && mbPlayerDetected == false)
    {
        SendMessage(eLuxEnemyMessage_PlayerDetected, 0, false);
    }
    else if(bDetected == false && mbPlayerDetected)
    {
        SendMessage(eLuxEnemyMessage_PlayerUndetected, 0, false);
    }

    mbPlayerDetected = bDetected;
}

//-----------------------------------------------------------------------

void iLuxEnemy::UpdatePlayerInRange(double adFixedDelta)
{
    if(gpBase->mpPlayer->IsDead())
    {
        return;
    }

    float fDistance = DistToPlayer();

    if(fDistance <= mfActivationDistance && mbPlayerInRange == false)
    {
        mbPlayerInRange = true;
        SendMessage(eLuxEnemyMessage_PlayerInRange);
    }
    else if(fDistance > mfActivationDistance * 1.25f+2.0f && mbPlayerInRange)
    {
        mbPlayerInRange = false;
        SendMessage(eLuxEnemyMessage_PlayerOutOfRange);
    }

}

//-----------------------------------------------------------------------

void iLuxEnemy::UpdateCheckStuckAtDoor(double adFixedDelta)
{
    //Already breaking a door. Checking again could lose the door while the enemy slows down or turns.
    if(mCurrentState == eLuxEnemyState_BreakDoor)
    {
        mbStuckAtDoor = false;
        return;
    }

    if(mpMover->GetStuckCounter() < 0.1f)
    {
        mbStuckAtDoor = false;
        return;
    }

    mfCheckAtDoorCount -= (float)adFixedDelta;
    if(mfCheckAtDoorCount > 0.0f)
    {
        return;
    }
    mfCheckAtDoorCount = 0.1f;

    bool bAtDoor = false;
    mlStuckDoorID = -1;

    cBoundingVolume *pBV = mpCharBody->GetCurrentBody()->GetBoundingVolume();
    iLuxProp *pSwingDoor = NULL;

    ////////////////////////////////
    // Get the diretion of the player
    // If moving with path finder get the dir by getting next goal position.
    //Only the sideways (XZ) direction counts. The goal is at floor height and the body center
    //higher up, and that height difference made the direction point down into the floor.
    cVector3f vPlayerDir;
    if(mpPathfinder->IsMoving())
    {
        vPlayerDir = mpPathfinder->GetNextGoalPos() - mpCharBody->GetPosition();
    }
    else
    {
        vPlayerDir = mpCharBody->GetForward();
    }
    vPlayerDir.y = 0;
    if(vPlayerDir.SqrLength() < 0.0001f)
    {
        vPlayerDir = mpCharBody->GetForward();
        vPlayerDir.y = 0;
    }
    vPlayerDir.Normalize();


    //////////////////////
    // Iterate entities and look for a door overlapping
    cLuxEntityIterator entIt = mpMap->GetEntityIterator();
    while(entIt.HasNext())
    {
        iLuxEntity *pEntity = entIt.Next();
        if(pEntity->GetEntityType() != eLuxEntityType_Prop)
        {
            continue;
        }
        if(pEntity->GetDestroyMe())
        {
            continue;
        }

        iLuxProp *pProp = static_cast<iLuxProp *>(pEntity);
        if(pProp->GetPropType() != eLuxPropType_SwingDoor)
        {
            continue;
        }

        //A broken door keeps its (disabled) bodies, do not get stuck on it again.
        if(static_cast<cLuxProp_SwingDoor *>(pProp)->IsBroken())
        {
            continue;
        }

        for(int i = 0; i < pProp->GetBodyNum(); ++i)
        {
            iPhysicsBody *pBody = pProp->GetBody(i);
            if(pBody->GetMass() == 0 || pBody->IsActive() == false)
            {
                continue;
            }

            //////////////////////
            //Check BV intersection
            if(cMath::CheckBVIntersection(*pBV, *pBody->GetBoundingVolume()) == false)
            {
                continue;
            }

            //Calculate direction to door. Use the middle of the door, not the body's origin, which
            //can be at the hinge or the floor: hitting the door near the handle side made that
            //direction point far off to the side and down, and the enemy did not count as facing it.
            cVector3f vToDoor = pBody->GetBoundingVolume()->GetWorldCenter() - mpCharBody->GetPosition();
            vToDoor.y = 0;
            vToDoor.Normalize();
            float fDot = cMath::Vector3Dot(vPlayerDir, vToDoor);

            /////////////////////////////
            //Check if player faces door
            if(fDot > 0.2f)
            {
                mlStuckDoorID = pProp->GetID();
                pSwingDoor = pProp;
                bAtDoor = true;
                break;
            }
        }

        if(bAtDoor)
        {
            break;
        }
    }

    //////////////////////
    // Change state if needed and send message
    if(bAtDoor && mbStuckAtDoor == false)
    {
        mbStuckAtDoor = true;
        mvStuckDoorDir = vPlayerDir;
        mpMover->ResetStuckCounter();
        SendMessage(eLuxEnemyMessage_StuckAtDoor, 0, false, pSwingDoor->GetMainBody()->GetWorldPosition());
    }
    else if(bAtDoor == false && mbStuckAtDoor)
    {
        mbStuckAtDoor = false;
    }
}

//-----------------------------------------------------------------------

void iLuxEnemy::UpdateCheckLastPlayerPos(double adFixedDelta)
{
    if(CanSeePlayer())
    {
        mfLastPlayerPosCount += (float)adFixedDelta;
        if(mfLastPlayerPosCount > 1.0f)
        {
            mfLastPlayerPosCount = 1.0f;
        }
    }
    else
    {
        mfLastPlayerPosCount -= (float)adFixedDelta;
        if(mfLastPlayerPosCount < 0)
        {
            mfLastPlayerPosCount = 0;
        }
    }

    if(mfLastPlayerPosCount > 0)
    {
        mvLastKnownPlayerPos = gpBase->mpPlayer->GetCharacterBody()->GetFeetPosition();
    }
}

//-----------------------------------------------------------------------

void iLuxEnemy::UpdateDarknessGlow(double adFixedDelta)
{
    ///////////////////////////////
    //Update darkness alpha according to goal
    if(mfDarknessGlowAlpha != mfDarknessGlowAlphaGoal)
    {
        if(mfDarknessGlowAlpha > mfDarknessGlowAlphaGoal)
        {
            mfDarknessGlowAlpha -= (float)adFixedDelta;
            if(mfDarknessGlowAlpha < mfDarknessGlowAlphaGoal)
            {
                mfDarknessGlowAlpha = mfDarknessGlowAlphaGoal;
            }
        }
        else
        {
            mfDarknessGlowAlpha += (float)adFixedDelta;
            if(mfDarknessGlowAlpha > mfDarknessGlowAlphaGoal)
            {
                mfDarknessGlowAlpha = mfDarknessGlowAlphaGoal;
            }
        }
    }

    if(mfDarknessGlowAlpha > 0)
    {
        cCamera *pCam = gpBase->mpPlayer->GetCamera();
        //Check if in frustum
        if(pCam->GetFrustum()->CollideBoundingVolume(mpMeshEntity->GetBoundingVolume()) != eCollision_Outside)
        {
            //Check if in range
            float fDistSqrt = cMath::Vector3DistSqr(pCam->GetPosition(), mpCharBody->GetPosition());
            if(fDistSqrt < mfEnemyDarknessGlowMaxDistance * mfEnemyDarknessGlowMaxDistance)
            {
                float fDist = sqrtf(fDistSqrt);

                float fDistMul = 1.0f;
                if(fDist > mfEnemyDarknessGlowMaxDistance * 0.5f)
                {
                    fDistMul = 1 - ((fDist - mfEnemyDarknessGlowMaxDistance * 0.5f) / (mfEnemyDarknessGlowMaxDistance * 0.5f));
                    if(fDistMul < 0)
                    {
                        fDistMul = 0;
                    }
                }

                float fSanityMul =  gpBase->mpPlayer->GetSanityOrInfection() / 100.0f;
                fSanityMul = sqrtf(fSanityMul);

                float fAlpha = mfDarknessGlowAlpha * mfDarknessGlowAlpha * fDistMul * fSanityMul;

                for(int i=0; i<mpMeshEntity->GetSubMeshEntityNum(); ++i)
                {
                    gpBase->mpEffectRenderer->AddEnemyGlow(mpMeshEntity->GetSubMeshEntity(i),fAlpha, cColor(0));
                }
            }
        }
    }


    ////////////////////////////////
    //Check if darkness level should be updated
    if(mpMeshEntity->IsVisible() == false)
    {
        return;
    }
    if(mfDarknessGlowUpdateCount > 0)
    {
        mfDarknessGlowUpdateCount  -= (float)adFixedDelta;
    }
    mfDarknessGlowUpdateCount = 0.3f;


    ////////////////////////////////
    //Update darkness alpha goal
    mfDarknessGlowAlphaGoal = gpBase->mpMapHelper->GetLightLevelAtPos(mpCharBody->GetPosition());
    mfDarknessGlowAlphaGoal += gpBase->mpMapHelper->GetLightLevelAtPos(mpCharBody->GetFeetPosition() + cVector3f(0, 0.1f, 0));
    mfDarknessGlowAlphaGoal /= 2.0f;

    mfDarknessGlowAlphaGoal *= 2;
    if(mfDarknessGlowAlphaGoal > 1.0f)
    {
        mfDarknessGlowAlphaGoal = 1.0f;
    }

    mfDarknessGlowAlphaGoal = 1.0f - mfDarknessGlowAlphaGoal;
}

//-----------------------------------------------------------------------

void iLuxEnemy::UpdateRegenHealth(double adFixedDelta)
{
    if(mfHealth <= 0)
    {
        return;
    }

    if(mfHealth < mfMaxRegenHealth && mfRegenHealthSpeed > 0)
    {
        mfHealth += (float)adFixedDelta * mfRegenHealthSpeed;
        if(mfHealth > mfMaxRegenHealth)
        {
            mfHealth = mfMaxRegenHealth;
        }
    }
}

void iLuxEnemy::UpdateHallucination(double adFixedDelta)
{
    if(mbHallucination == false || mfHealth <= 0)
    {
        return;
    }

    float fDistSqr = cMath::Vector3DistSqr(mpCharBody->GetPosition(), gpBase->mpPlayer->GetCharacterBody()->GetPosition());
    if(fDistSqr < mfHallucinationEndDist * mfHallucinationEndDist)
    {
        FadeToSmoke(true);
    }
}

//-----------------------------------------------------------------------

void iLuxEnemy::UpdateAlignEntityWithGroundRay(double adFixedDelta)
{
    if(mbAlignEntityWithGroundRay == false)
    {
        return;
    }

    mfCheckGroundRayCount -= (float)adFixedDelta;
    if(mfCheckGroundRayCount > 0)
    {
        return;
    }

    mfCheckGroundRayCount = 0.02f;

    ///////////////////////////////////
    // Get the distance to ground
    float fStartAdd = 0.05f;
    float fDist = 0;
    cVector3f vNormal;

    //Calculate the start position depending the way that the character faces.
    cVector3f vMoveDir = cMath::MatrixMul(cMath::MatrixRotateY(mpCharBody->GetYaw()), cVector3f(0, 0, -1));
    cVector3f vStartPos = mpCharBody->GetFeetPosition() + cVector3f(0, fStartAdd, 0) + vMoveDir * mpCharBody->GetSize().x * 0.5f;

    bool bIntersect = gpBase->mpMapHelper->GetClosestCharCollider(vStartPos, cVector3f(0,-1,0),0.5f, true,&fDist,&vNormal,NULL);
    if(bIntersect == false)
    {
        return;
    }
    fDist -= fStartAdd;

    ///////////////////////////////////
    // Add dist to list, pop oldest element if full
    mlstGroundCheckDists.push_back(fDist);
    if((int)mlstGroundCheckDists.size() > mlMaxGroundCheckDists)
    {
        mlstGroundCheckDists.pop_front();
    }

    ///////////////////////////////////
    // Calculate avg dist.
    float fFinalDist = 0;
    for(tFloatListIt it = mlstGroundCheckDists.begin(); it != mlstGroundCheckDists.end(); ++it)
    {
        fFinalDist += *it;
    }
    fFinalDist /= (float)mlstGroundCheckDists.size();

    ///////////////////////////////////
    // Set the offset matrix
    cMatrixf mtxOffset = m_mtxCharMeshOffset;
    mtxOffset.SetTranslation(mtxOffset.GetTranslation() + cVector3f(0, -fFinalDist, 0));
    mpCharBody->SetEntityOffset(mtxOffset);
}

//-----------------------------------------------------------------------

bool iLuxEnemy::TriggersDisabled()
{
    return mbDisableTriggers || gpBase->mpPlayer->GetHelperFlashback()->IsActive();
}

//-----------------------------------------------------------------------

void iLuxEnemy::LiftFeetOutOfFloor()
{
    if(mpCharBody == NULL || mpMap == NULL || mpMap->GetPhysicsWorld() == NULL)
    {
        return;
    }

    //Look for floor inside the body's height: a floor that cuts through the body means the
    //enemy was placed too low (servant_grunt_4 in 22_torture_chancel: 0.15 m into the bridge,
    //servant_grunt_5: 1.25 m under the floor plane of the room it patrols). Anything below the
    //feet is left alone, as are enemies whose whole body is under the floor.
    cVector3f vFeet = mpCharBody->GetFeetPosition();
    float fBodyHeight = mpCharBody->GetSize().y;

    cVector3f vStart = vFeet + cVector3f(0, fBodyHeight, 0);
    float fLowestFloorY = 0;
    bool bFoundFloor = false;

    //Walk down through the hits, keeping the lowest floor-like surface above the feet, so a
    //static shelf or ledge at head height is not picked over the floor underneath it.
    for(int i = 0; i < 8; ++i)
    {
        if(vStart.y <= vFeet.y + 0.005f)
        {
            break;
        }

        //Static, character colliding bodies only (no props, no characters).
        cLuxClosestCharColliderCallback callback;
        callback.Reset();
        callback.mbCheckDynamic = false;
        mpMap->GetPhysicsWorld()->CastRay(&callback, vStart, vFeet, true, true, false, true);

        if(callback.mpClosestBody == NULL)
        {
            break;
        }

        float fHitY = vStart.y - callback.mfClosestDist;

        //Must be floor-like, so walls, slopes and undersides are skipped.
        if(callback.mvClosestNormal.y >= 0.7f && fHitY > vFeet.y + 0.005f)
        {
            fLowestFloorY = fHitY;
            bFoundFloor = true;
        }

        vStart.y = fHitY - 0.01f;
    }

    if(bFoundFloor == false)
    {
        return;
    }

    Warning("Enemy '%s' was placed %.3f below the floor, lifting it onto the floor.\n", msName.c_str(), fLowestFloorY - vFeet.y);

    vFeet.y = fLowestFloorY + 0.01f;
    mpCharBody->SetFeetPosition(vFeet);
}

//-----------------------------------------------------------------------

bool iLuxEnemy::IsInPassiveState()
{
    //Use the state we are about to enter if a change is pending, since several
    //messages can be handled in the same update before the state actually switches.
    eLuxEnemyState state = (mNextState != mCurrentState) ? mNextState : mCurrentState;

    return    state == eLuxEnemyState_Idle ||
            state == eLuxEnemyState_GoHome ||
            state == eLuxEnemyState_Wait ||
            state == eLuxEnemyState_Patrol;
}

//-----------------------------------------------------------------------

bool iLuxEnemy::IsChasingPlayer()
{
    return    mCurrentState == eLuxEnemyState_Alert ||
            mCurrentState == eLuxEnemyState_Hunt ||
            mCurrentState == eLuxEnemyState_HuntPause ||
            mCurrentState == eLuxEnemyState_HuntWander ||
            mCurrentState == eLuxEnemyState_AttackMeleeShort ||
            mCurrentState == eLuxEnemyState_AttackMeleeLong;
}

//-----------------------------------------------------------------------

bool iLuxEnemy::Attack(const cEnemyAttackSizeData &aSizeData, const cEnemyAttackDamageData &aDamageData, float afDamageMul)
{
    bool bHitPlayer = false;
    bool bHit = gpBase->mpMapHelper->ShapeDamage(GetAttackShape(aSizeData.mlShapeIdx), GetDamageShapeMatrix(aSizeData.mvOffset), mpCharBody->GetPosition(),
                aDamageData.mfMinDamage * afDamageMul, aDamageData.mfMaxDamage * afDamageMul,
                aDamageData.mfForce, aDamageData.mfMaxImpulse,
                aDamageData.mlStrength, aDamageData.mfHitSpeed,
                aDamageData.mDamageType, aDamageData.mWeaponHitType,
                false, aDamageData.mbCheckPlayer, aDamageData.mbCheckProps, true,
                &bHitPlayer);
    if(bHit)
    {
        mlAttackHitCounter++;
        PlaySound(aDamageData.msHitSound);
    }

    return bHitPlayer;
}

//-----------------------------------------------------------------------

void iLuxEnemy::SetMoveSpeed(eLuxEnemyMoveSpeed aType)
{
    // Remember what the AI asked for, so SetForceRunning(false) can go back to it.
    mRequestedMoveSpeed = aType;
    if(mbForceRunning)
    {
        aType = eLuxEnemyMoveSpeed_Run;
    }

    mfForwardSpeed = mfDefaultForwardSpeed[mCurrentPose][aType];
    mfBackwardSpeed = mfDefaultBackwardSpeed[mCurrentPose][aType];
    mfForwardAcc = mfDefaultForwardAcc[mCurrentPose][aType];
    mfForwardDeacc = mfDefaultForwardDeacc[mCurrentPose][aType];

}

//-----------------------------------------------------------------------

void iLuxEnemy::SetForceRunning(bool abX)
{
    if(mbForceRunning == abX)
    {
        return;
    }

    mbForceRunning = abX;

    // Apply right away instead of waiting for the next state change.
    SetMoveSpeed(mRequestedMoveSpeed);
}

//-----------------------------------------------------------------------

cAINode *iLuxEnemy::GetSearchForPlayerNode(int alMaxIterations, float afMaxAngleMul, float afMinDistMul, float afMaxDistMul)
{
    float fMaxAngle = mfPlayerSearchMaxAngle * afMaxAngleMul;

    ////////////////////
    //Iterate until a node is found or max iterations is reached.
    for(int i = 0; i < alMaxIterations; ++i)
    {
        //Get the angle
        float fAngle = cMath::RandRectf(-fMaxAngle, fMaxAngle);

        //Get the distance and direction to player
        cVector3f vToPlayer = gpBase->mpPlayer->GetCharacterBody()->GetFeetPosition() - mpCharBody->GetFeetPosition();
        float fToPlayerDist = vToPlayer.Length();
        vToPlayer.Normalize();

        //Rotate the direction to player
        cVector3f vSearchDir = cMath::MatrixMul(cMath::MatrixRotateY(fAngle), vToPlayer);

        //The length to use
        float fLength = cMath::RandRectf(mfPlayerSearchMinDistMul * afMinDistMul, mfPlayerSearchMaxDistMul * afMaxDistMul) * fToPlayerDist;

        //The wanted positon
        cVector3f vWantedPos = mpCharBody->GetFeetPosition() + vSearchDir * fLength;

        //Find the node closests to the position
        cAINode * pNode = mpPathfinder->GetNodeAtPos(vWantedPos, 0, fLength, true, false, true, mpLastSearchNode);
        if(pNode)
        {
            mpLastSearchNode = pNode;
            return pNode;
        }
    }

    ////////////////////
    //Jut pick a random node around the enemy
    return mpPathfinder->GetNodeAtPos(mpCharBody->GetFeetPosition(), 0, 13.0f, false, false, true, mpLastSearchNode);
}

//-----------------------------------------------------------------------

cAINode *iLuxEnemy::GetPatrolAroundPlayerNode(int alMaxIterations, float afMaxAngleMul, float afMinDistMul, float afMaxDistMul)
{
    float fMaxAngle = mfPlayerPatrolMaxAngle * afMaxAngleMul;

    cVector3f vPlayerFeetPos = gpBase->mpPlayer->GetCharacterBody()->GetFeetPosition();

    ////////////////////
    //Iterate until a node is found or max iterations is reached.
    for(int i = 0; i < alMaxIterations; ++i)
    {
        //Get the angle
        float fAngle = cMath::RandRectf(-fMaxAngle, fMaxAngle);

        //Get the distance direction from player to enemy start position.
        cVector3f vToStart = mvStartPosition - vPlayerFeetPos;
        vToStart.Normalize();

        //Rotate the direction to player
        cVector3f vSearchDir = cMath::MatrixMul(cMath::MatrixRotateY(fAngle), vToStart);

        //The length to use
        float fLength = cMath::RandRectf(mfPlayerPatrolMinDist * afMinDistMul, mfPlayerPatrolMaxDist * afMaxDistMul);

        //The wanted position
        cVector3f vWantedPos = vPlayerFeetPos + vSearchDir * fLength;

        //Find the node closets to the position
        cAINode * pNode = mpPathfinder->GetNodeAtPos(vWantedPos, 0, fLength, true, false, true, mpLastSearchNode);
        if(pNode)
        {
            mpLastSearchNode = pNode;
            return pNode;
        }
    }

    ////////////////////
    //Jut pick a random node around the enemy
    return mpPathfinder->GetNodeAtPos(mpCharBody->GetFeetPosition(), 0, 13.0f, false, false, true, mpLastSearchNode);
}

//-----------------------------------------------------------------------

static const cVector2f gvPosAdds[] = {cVector2f(0, 0),
                                      cVector2f(0.75, 0),
                                      cVector2f(-0.75, 0),
                                      cVector2f(0, 1),
                                      cVector2f(0, -1),
                                      cVector2f(0.5, 0.5),
                                      cVector2f(-0.5, 0.5),
                                      cVector2f(0.25, 0),
                                      cVector2f(-0.25, 0)
                                     };

bool iLuxEnemy::LineOfSight(const cVector3f &avPos, const cVector3f &avSize, bool abCheckFOV)
{
    return LineOfSight(avPos, avSize, abCheckFOV, mpCharBody->GetPosition() + cVector3f(0, mpCharBody->GetSize().y / 2 - 0.1f, 0));
}

bool iLuxEnemy::LineOfSight(const cVector3f &avPos, const cVector3f &avSize, bool abCheckFOV, const cVector3f& avSourcePos)
{
    /////////////////////////////////////////
    //Get the start and end center for the test.
    cVector3f vStartCenter = avSourcePos;
    cVector3f vEndCenter = avPos;

    /////////////////////////////
    //Calculate the right vector
    const cVector3f vForward = cMath::Vector3Normalize(vEndCenter - vStartCenter);
    const cVector3f vUp = cVector3f(0, 1.0f, 0);
    const cVector3f vRight = cMath::Vector3Cross(vForward, vUp);

    ////////////////////////////////////
    //Check if the pos is within FOV
    if(abCheckFOV)
    {
        if(InFOV(avPos) == false)
        {
            return false;
        }
    }

    /////////////////////////////////////
    //Get the half with and height. Make them a little smaller so that player can slide over junk on floor.
    const float fHalfWidth = avSize.x * 0.4f;
    const float fHalfHeight = avSize.y * 0.4f;

    ////////////////////////////
    // Init variables
    //Count of 2 is need for a line of sight success.
    int lCount = 0;
    const int lMaxAdds = 9;

    ///////////////////////////////////
    //Iterate through all the rays.
    for(int i = 0; i < lMaxAdds; ++i)
    {
        cVector3f vAdd = vRight * (gvPosAdds[i].x * fHalfWidth) + vUp * (gvPosAdds[i].y * fHalfHeight);
        cVector3f vStart = vStartCenter + vAdd;
        cVector3f vEnd = vEndCenter + vAdd;

        if(gpBase->mpMapHelper->CheckLineOfSight(vStart, vEnd, false))
        {
            lCount++;
        }

        if(lCount == 2)
        {
            return true;
        }
    }

    return false;
}

//-----------------------------------------------------------------------

int iLuxEnemy::CreateAttackShape(cWorld *apWorld, cVector3f &avSize, eCollideShapeType aType)
{
    iPhysicsWorld *pPhysicsWorld = apWorld->GetPhysicsWorld();
    iCollideShape *pShape = NULL;

    switch(aType)
    {
    case eCollideShapeType_Box:
        pShape = pPhysicsWorld->CreateBoxShape(avSize, NULL);
        break;
    case eCollideShapeType_Sphere:
        pShape = pPhysicsWorld->CreateSphereShape(avSize, NULL);
        break;
    case eCollideShapeType_Cylinder:
        pShape = pPhysicsWorld->CreateCylinderShape(avSize.x, avSize.y, NULL);
        break;
    case eCollideShapeType_Capsule:
        pShape = pPhysicsWorld->CreateCapsuleShape(avSize.x, avSize.y, NULL);
        break;
    }

    if(pShape)
    {
        mvAttackShapes.push_back(pShape);
        return (int)mvAttackShapes.size() - 1;
    }
    return -1;
}

//-----------------------------------------------------------------------

cMatrixf iLuxEnemy::GetDamageShapeMatrix(const cVector3f& avOffset)
{
    cVector3f vPos =    mpCharBody->GetPosition() +
                        mpCharBody->GetRight() * avOffset.x +
                        mpCharBody->GetUp() * avOffset.y +
                        mpCharBody->GetForward() * avOffset.z;


    cVector3f vRot = cVector3f(0, mpCharBody->GetYaw(), 0);
    cMatrixf mtxOffset = cMath::MatrixRotate(vRot, eEulerRotationOrder_XYZ);
    mtxOffset.SetTranslation(vPos);

    return mtxOffset;
}

//-----------------------------------------------------------------------

cLuxProp_Object *iLuxEnemy::GetClosestFood(float afMaxDist, float afMaxHeightDist)
{
    cLuxProp_Object *pOutputFood = NULL;
    float fShortestDist = -1;

    cLuxEntityIterator it = mpMap->GetEntityIterator();
    while(it.HasNext())
    {
        ///////////////////////////////////////////
        // Check so type is correct
        iLuxEntity *pEntity = it.Next();
        if(pEntity->GetEntityType() != eLuxEntityType_Prop)
        {
            continue;
        }

        iLuxProp *pProp = static_cast<iLuxProp *>(pEntity);
        if(pProp->GetPropType() != eLuxPropType_Object)
        {
            continue;
        }

        cLuxProp_Object *pObject = static_cast<cLuxProp_Object *>(pProp);
        if(pObject->IsFood() == false)
        {
            continue;
        }

        ///////////////////////////////////////////
        // Check if height is correct
        float fFoodLowestY = pObject->GetBody(0)->GetBoundingVolume()->GetMin().y;

        if(cMath::Abs(fFoodLowestY - mpCharBody->GetFeetPosition().y) > afMaxHeightDist)
        {
            continue;
        }


        ///////////////////////////////////////////
        // Check distance
        cVector3f vFoodPos = pObject->GetBody(0)->GetLocalPosition();

        float fDistSqr = cMath::Vector3DistSqr(mpCharBody->GetPosition(), vFoodPos);
        if(fDistSqr > afMaxDist * afMaxDist)
        {
            continue;
        }

        if(fShortestDist < 0 || fDistSqr < fShortestDist)
        {
            fShortestDist = fDistSqr;
            pOutputFood = pObject;
        }
    }

    return pOutputFood;
}

//-----------------------------------------------------------------------

cVector3f iLuxEnemy::GetPlayerFeetPos()
{
    return gpBase->mpPlayer->GetCharacterBody()->GetFeetPosition();
}

//-----------------------------------------------------------------------

float iLuxEnemy::Dist2D(const cVector3f &avPos)
{
    cVector3f vStart = mpCharBody->GetFeetPosition();
    cVector3f vEnd = avPos;
    vStart.y = 0;
    vEnd.y = 0;

    return cMath::Vector3Dist(vStart, vEnd);
}

float iLuxEnemy::DistToChar(iCharacterBody *apBody)
{
    return cMath::Vector3Dist(mpCharBody->GetFeetPosition(), apBody->GetFeetPosition());
}

float iLuxEnemy::DistToChar2D(iCharacterBody *apBody)
{
    cVector3f vStart = mpCharBody->GetFeetPosition();
    cVector3f vEnd = apBody->GetFeetPosition();
    vStart.y = 0;
    vEnd.y = 0;

    return cMath::Vector3Dist(vStart, vEnd);
}

float iLuxEnemy::AbsHeightDistToChar(iCharacterBody *apBody)
{
    cVector3f vStart = mpCharBody->GetFeetPosition();
    cVector3f vEnd = apBody->GetFeetPosition();

    return cMath::Abs(vStart.y - vEnd.y);
}

cVector3f iLuxEnemy::GetDirection2D(const cVector3f &avPos)
{
    cVector3f vDiff = avPos - mpCharBody->GetPosition();
    vDiff.y = 0;
    vDiff.Normalize();
    return vDiff;
}

//-----------------------------------------------------------------------

float iLuxEnemy::DistToPlayer()
{
    if(gpBase->mpPlayer->IsDead())
    {
        return 100000.0f;
    }

    return DistToChar(gpBase->mpPlayer->GetCharacterBody());
}

float iLuxEnemy::DistToPlayer2D()
{
    if(gpBase->mpPlayer->IsDead())
    {
        return 100000.0f;
    }

    return DistToChar2D(gpBase->mpPlayer->GetCharacterBody());
}

float iLuxEnemy::DistToPlayer2D(const cVector3f& avPos)
{
    return cMath::Vector2DistXZ(gpBase->mpPlayer->GetCharacterBody()->GetPosition(), avPos);
}

float iLuxEnemy::AbsHeightDistToPlayer()
{
    if(gpBase->mpPlayer->IsDead())
    {
        return 100000.0f;
    }

    return AbsHeightDistToChar(gpBase->mpPlayer->GetCharacterBody());
}

cVector3f iLuxEnemy::GetDirection2DToPlayer()
{
    return GetDirection2D(gpBase->mpPlayer->GetCharacterBody()->GetPosition());
}

//-----------------------------------------------------------------------

bool iLuxEnemy::IsSeenByPlayer()
{
    ///////////////////////////////
    // Check frustum
    cFrustum *pFrustum = gpBase->mpPlayer->GetCamera()->GetFrustum();
    if(pFrustum->CollideBoundingVolume(mpCharBody->GetCurrentBody()->GetBoundingVolume()) == eCollision_Outside)
    {
        return false;
    }

    ///////////////////////////////
    // Line of sight with rays
    cVector3f vPlayerEyePos = gpBase->mpPlayer->GetCamera()->GetPosition();

    return LineOfSight(mpCharBody->GetPosition(), mpCharBody->GetSize(), false, vPlayerEyePos);
}

//-----------------------------------------------------------------------

bool iLuxEnemy::IsInPlayerFovAtFeetPos(const cVector3f& avFeetPos)
{
    cBoundingVolume bv;
    bv = *mpCharBody->GetCurrentBody()->GetBoundingVolume();
    bv.SetPosition(avFeetPos + cVector3f(0, mpCharBody->GetSize().y / 2, 0) );

    cFrustum *pFrustum = gpBase->mpPlayer->GetCamera()->GetFrustum();
    return pFrustum->CollideBoundingVolume(&bv) != eCollision_Outside;
}

//-----------------------------------------------------------------------

bool iLuxEnemy::IsVisibleToPlayerAtFeetPos(const cVector3f& avFeetPos)
{
    cVector3f vPlayerEyePos = gpBase->mpPlayer->GetCamera()->GetPosition();
    cVector3f vCharPos = avFeetPos;
    vCharPos.y += mpCharBody->GetSize().y / 2;

    return LineOfSight(vCharPos, mpCharBody->GetSize(), false, vPlayerEyePos);
}

//-----------------------------------------------------------------------

float iLuxEnemy::GetPlayerMovementTowardEnemyAmount()
{
    iCharacterBody *pPlayerBody = gpBase->mpPlayer->GetCharacterBody();

    cVector3f vPlayerDir = pPlayerBody->GetVelocity(gpBase->mpEngine->GetFixedDelta());
    vPlayerDir.y = 0;

    //If not moving much, return lowest amount
    if(vPlayerDir.SqrLength() < 0.1f * 0.1f)
    {
        return -1;
    }
    vPlayerDir.Normalize();

    cVector3f vPlayerToEnemyDir = mpCharBody->GetPosition() - pPlayerBody->GetPosition();
    vPlayerToEnemyDir.y = 0;
    vPlayerToEnemyDir.Normalize();

    return cMath::Vector3Dot(vPlayerDir, vPlayerToEnemyDir);
}

//-----------------------------------------------------------------------

bool iLuxEnemy::OutsideStartRadius()
{
    float fDist = cMath::Vector3Dist(mpCharBody->GetFeetPosition(), mvStartPosition);

    return fDist > mfActivationDistance * 1.2f + 2.0f;
}

//-----------------------------------------------------------------------

bool iLuxEnemy::InFOV(const cVector3f &avPos)
{
    float fFOV = mfFOV * mfFOVMul;
    if(fFOV < k2Pif)
    {
        cVector3f vStartCenter = mpCharBody->GetPosition() + cVector3f(0, mpCharBody->GetSize().y / 2 - 0.2f, 0); //Use eye pos

        const cVector3f vDirToPos = cMath::Vector3Normalize(avPos - vStartCenter);
        cVector3f vEnemyForward = mpCharBody->GetForward();

        cVector3f vToPlayerAngle = cMath::GetAngleFromPoints3D(0, vDirToPos);
        cVector3f vEnemyAngle = cMath::GetAngleFromPoints3D(0, vEnemyForward);

        float fAngleX = cMath::Abs(cMath::GetAngleDistanceRad(vToPlayerAngle.x, vEnemyAngle.x));
        float fAngleY = cMath::Abs(cMath::GetAngleDistanceRad(vToPlayerAngle.y, vEnemyAngle.y));

        if(fAngleY > fFOV * 0.5f)
        {
            return false;
        }
        if(fAngleX > fFOV * mfFOVXMul * 0.5f)
        {
            return false;
        }
    }
    return true;
}

//-----------------------------------------------------------------------

bool iLuxEnemy::InFOV(const cVector3f &avPos, float fFOV)
{
    if(fFOV < k2Pif)
    {
        cVector3f vStartCenter = mpCharBody->GetPosition() + cVector3f(0,mpCharBody->GetSize().y/2 - 0.2f, 0); //Use eye pos

        const cVector3f vDirToPos = cMath::Vector3Normalize(avPos - vStartCenter);
        cVector3f vEnemyForward = mpCharBody->GetForward();

        cVector3f vToPlayerAngle = cMath::GetAngleFromPoints3D(0,vDirToPos);
        cVector3f vEnemyAngle = cMath::GetAngleFromPoints3D(0,vEnemyForward);

        float fAngleX = cMath::Abs(cMath::GetAngleDistanceRad(vToPlayerAngle.x,vEnemyAngle.x));
        float fAngleY = cMath::Abs(cMath::GetAngleDistanceRad(vToPlayerAngle.y,vEnemyAngle.y));

        if(fAngleY > fFOV*0.5f)
        {
            return false;
        }
        if(fAngleX > fFOV*0.5f)
        {
            return false;
        }
    }
    return true;
}

//-----------------------------------------------------------------------

bool iLuxEnemy::PlayerInFOV(float fFOV)
{
    return InFOV(gpBase->mpPlayer->GetCharacterBody()->GetPosition(), fFOV);
}

//-----------------------------------------------------------------------

bool iLuxEnemy::PlayerInFOV()
{
    return InFOV(gpBase->mpPlayer->GetCharacterBody()->GetPosition());
}

//-----------------------------------------------------------------------

void iLuxEnemy::HuntMoveToPlayer(float afTimeStep)
{
    if(mbHuntDirect)
    {
        //Keep going straight at the player (or waiting below them) while they stay in sight and
        //about where they were. Every couple of seconds see if there is a way to them after all.
        mfHuntDirectCount -= afTimeStep;
        if(    CanSeePlayer() && mfHuntDirectCount > 0 &&
                cMath::Vector3Dist(GetPlayerFeetPos(), mvHuntDirectPlayerPos) < 1.0f)
        {
            return;
        }
        mbHuntDirect = false;
    }

    if(mpPathfinder->MoveTo(mvLastKnownPlayerPos))
    {
        return;
    }

    //No way to the player along the nodes. If they can be seen, go at them directly.
    if(CanSeePlayer())
    {
        HuntStartDirect();
    }
}

void iLuxEnemy::HuntStartDirect()
{
    mbHuntDirect = true;
    mfHuntDirectCount = 2.0f;

    cVector3f vPlayerFeet = GetPlayerFeetPos();
    mvHuntDirectPlayerPos = vPlayerFeet;

    cVector3f vFeet = mpCharBody->GetFeetPosition();
    cVector3f vToPlayer = vPlayerFeet - vFeet;
    vToPlayer.y = 0;
    float fDist2D = vToPlayer.Length();

    ////////////////////////////
    //Walk up to below the player, stopping a bit short so as not to walk into the closet or ledge
    //they are on. If that spot is blocked (the player is in the middle of something big), try
    //spots further back.
    float fStandOff = mpCharBody->GetSize().x * 0.5f + 0.5f;
    for(int i = 0; i < 3; ++i)
    {
        float fStopDist = fStandOff + (float)i * 0.75f;
        if(fDist2D < fStopDist + 0.3f)
        {
            break; //Already this close.
        }

        cVector3f vSpot = vFeet + vToPlayer * ((fDist2D - fStopDist) / fDist2D);
        if(mpPathfinder->MoveStraightTo(vSpot))
        {
            return;
        }
    }

    ////////////////////////////
    //Can't walk straight at them. Keep a path that ends clearly closer to them than the enemy is
    //now (e.g. around a table), else stand here and face them.
    if(mpPathfinder->IsMoving() && mpPathfinder->GetPathIsPartial())
    {
        const cVector3f &vEnd = mpPathfinder->GetPathEndPos();
        float fEndDist2D = cMath::Vector2Dist(cVector2f(vEnd.x, vEnd.z), cVector2f(vPlayerFeet.x, vPlayerFeet.z));
        if(fEndDist2D < fDist2D - 1.0f)
        {
            return;
        }
    }

    mpPathfinder->Stop();
}

void iLuxEnemy::HuntUpdateFacePlayer()
{
    if(mbHuntDirect == false || mpPathfinder->IsMoving())
    {
        return;
    }

    //Right below the player any direction is as good. Turning to a point straight above would
    //make the enemy spin.
    if(DistToPlayer2D() < 0.3f)
    {
        return;
    }

    mpMover->TurnToPos(GetPlayerFeetPos());
}

void iLuxEnemy::HuntResetDirect()
{
    mbHuntDirect = false;
    mfHuntDirectCount = 0;
}

//-----------------------------------------------------------------------

bool iLuxEnemy::PlayerIsInAttackContact()
{
    cLuxPlayer *pPlayer = gpBase->mpPlayer;
    if(pPlayer->IsDead() || TriggersDisabled())
    {
        return false;
    }

    iCharacterBody *pPlayerBody = pPlayer->GetCharacterBody();

    ///////////////////////////
    // Touching (with a little margin, the bodies push each other apart)
    float fContactDist = mpCharBody->GetSize().x * 0.5f + pPlayerBody->GetSize().x * 0.5f + 0.25f;
    if(DistToPlayer2D() > fContactDist)
    {
        return false;
    }

    ///////////////////////////
    // Same floor (not on a ledge above / below)
    if(AbsHeightDistToPlayer() > mpCharBody->GetSize().y * 0.5f)
    {
        return false;
    }

    ///////////////////////////
    // Nothing in between (thin wall, closed door). Characters are skipped by the test.
    return gpBase->mpMapHelper->CheckLineOfSight(mpCharBody->GetPosition(), pPlayerBody->GetPosition(), false);
}

//-----------------------------------------------------------------------

bool iLuxEnemy::StuckDoorIsCleared()
{
    iLuxEntity *pEntity = mpMap->GetEntityByID(mlStuckDoorID);
    if(pEntity == NULL || pEntity->GetEntityType() != eLuxEntityType_Prop)
    {
        return true;
    }

    iLuxProp *pProp = static_cast<iLuxProp *>(pEntity);
    if(pProp->GetPropType() != eLuxPropType_SwingDoor)
    {
        return true;
    }

    cLuxProp_SwingDoor *pDoor = static_cast<cLuxProp_SwingDoor *>(pProp);
    if(pDoor->IsBroken())
    {
        return true;
    }
    if(pDoor->GetClosed())
    {
        return false;
    }

    //Not closed does not mean open. A door with more than one hinge (barred doors with a padlock) is
    //never set to closed again after it has been opened, even when it is shut. The enemy then stopped
    //after every hit, walked into the door and had to get stuck at it again.
    return pDoor->CanBeBroken() == false || DoorIsInTheWay(pDoor) == false;
}

//-----------------------------------------------------------------------

class cEnemyDoorRayCallback : public iAIFreePathCallback
{
public:
    cEnemyDoorRayCallback(iLuxProp *apDoor) : mpDoor(apDoor) {}

    bool Intersects(iPhysicsBody *pBody, cPhysicsRayParams *apParams)
    {
        if(pBody->GetMass() == 0)
        {
            return false;
        }

        for(int i = 0; i < mpDoor->GetBodyNum(); ++i)
        {
            if(mpDoor->GetBody(i) == pBody)
            {
                return true;
            }
        }
        return false;
    }

private:
    iLuxProp *mpDoor;
};

bool iLuxEnemy::DoorIsInTheWay(iLuxProp *apDoor)
{
    cAINodeContainer *pContainer = mpPathfinder->GetNodeContainer();
    if(pContainer == NULL)
    {
        return true;
    }

    cVector3f vDir = mvStuckDoorDir;
    if(vDir.SqrLength() < 0.0001f)
    {
        vDir = mpCharBody->GetForward();
        vDir.y = 0;
        vDir.Normalize();
    }

    cVector3f vStart = mpCharBody->GetFeetPosition();
    cVector3f vEnd = vStart + vDir * (mpCharBody->GetSize().x * 0.5f + 1.25f);

    cEnemyDoorRayCallback callback(apDoor);
    return pContainer->FreePath(vStart, vEnd, 1, 0, &callback) == false;
}

//-----------------------------------------------------------------------

void iLuxEnemy::OnBreakDoorHit()
{
    iLuxEntity *pEntity = mpMap->GetEntityByID(mlStuckDoorID);
    if(pEntity == NULL || pEntity->GetEntityType() != eLuxEntityType_Prop)
    {
        return;
    }

    iLuxProp *pProp = static_cast<iLuxProp *>(pEntity);
    if(pProp->GetPropType() != eLuxPropType_SwingDoor)
    {
        return;
    }

    //Unbreakable door that is unlocked (e.g. the padlock was broken and a script unlocked it)
    //but still closed: the hit swings it open. A closed door is held at 2 degrees by its hinge,
    //so hits can never open it, and it can never break either. Breakable doors are left alone,
    //they still get smashed like in TDD.
    cLuxProp_SwingDoor *pDoor = static_cast<cLuxProp_SwingDoor *>(pProp);
    if( pDoor->IsBroken() == false && pDoor->CanBeBroken() == false &&
            pDoor->GetLocked() == false && pDoor->GetClosed())
    {
        pDoor->SetClosed(false, true);
    }
}

//-----------------------------------------------------------------------

void iLuxEnemy::OnStuckDoorCleared()
{
    mbStuckAtDoor = false;
    mlStuckDoorID = -1;
    mpMover->ResetStuckCounter();
}

//-----------------------------------------------------------------------

void iLuxEnemy::TurnToPlayerBeforeAttackHit()
{
    //When the player is pressed against the enemy he is often to the side of it (the bodies
    //slide along each other), and the attack shape is placed in front of the enemy, so the
    //swing would miss. Keep facing the player until the hit happens.
    if(mpCurrentAnimation == NULL || mpCurrentAnimation->IsBeforeSpecialEvent() == false)
    {
        return;
    }
    if(gpBase->mpPlayer->IsDead())
    {
        return;
    }

    mpMover->TurnToPos(gpBase->mpPlayer->GetCharacterBody()->GetFeetPosition());
}

//-----------------------------------------------------------------------

void iLuxEnemy::OnSetActive(bool abX)
{
    if(mpCharBody)
    {
        mpCharBody->SetActive(abX);
    }

    ///////////////////
    //Mesh entity
    if(mpMeshEntity)
    {
        mpMeshEntity->SetActive(abX);
        mpMeshEntity->SetVisible(abX);
    }

    //Remove from attack and search music
    if(abX == false)
    {
        gpBase->mpMusicHandler->RemoveEnemy(eLuxEnemyMusic_Attack, this);
        gpBase->mpMusicHandler->RemoveEnemy(eLuxEnemyMusic_Search, this);
        gpBase->mpPlayer->RemoveTerrorEnemy(this);

        mbPlayerDetected = false;
        mbPlayerInRange = false;
        mbCanSeePlayer = false;

        ChangeState(eLuxEnemyState_Idle);
    }

    OnSetActiveEnemySpecific(abX);
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// SAVE DATA STUFF
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------
kBeginSerializeBase(cLuxStateMessage_SaveData)

kSerializeVar(mlType, eSerializeType_Int32)
kSerializeVar(mfTime, eSerializeType_Float32)
kSerializeVar(mfCount, eSerializeType_Float32)

kSerializeVar(mvCustomValue, eSerializeType_Vector3f)
kSerializeVar(mfCustomValue, eSerializeType_Float32)
kSerializeVar(mlCustomValue, eSerializeType_Int32)

kSerializeVar(mlState, eSerializeType_Int32)

kEndSerialize()

//-----------------------------------------------------------------------

kBeginSerializeBase(cLuxEnemyPatrolNode_SaveData)

kSerializeVar(mlNodeId, eSerializeType_Int32)
kSerializeVar(mfWaitTime, eSerializeType_Float32)
kSerializeVar(msAnimation, eSerializeType_String)
kSerializeVar(mbLoopAnimation, eSerializeType_Bool)

kEndSerialize()

//-----------------------------------------------------------------------

kBeginSerializeVirtual(iLuxEnemy_SaveData, iLuxEntity_SaveData)

kSerializeVar(msFileName, eSerializeType_String)
kSerializeVar(m_mtxOnLoadTransform, eSerializeType_Matrixf)
kSerializeVar(mvOnLoadScale, eSerializeType_Vector3f)

kSerializeVar(mbDisabled, eSerializeType_Bool)
kSerializeVar(mbDisableTriggers, eSerializeType_Bool)
kSerializeVar(mbRoaming, eSerializeType_Bool)
kSerializeVar(mlAutoRemoveAtPathEnd, eSerializeType_Int32)
kSerializeVar(mbHasLostPlayer, eSerializeType_Bool)
kSerializeVar(mbPatrolRouteIsNew, eSerializeType_Bool)

kSerializeVar(mfHealth, eSerializeType_Float32)
kSerializeVar(mbCausesSanityDecrease, eSerializeType_Bool)

kSerializeVar(mbBlind, eSerializeType_Bool)
kSerializeVar(mbDeaf, eSerializeType_Bool)
kSerializeVar(mbTerrorSoundMuted, eSerializeType_Bool)
kSerializeVar(mbForceRunning, eSerializeType_Bool)
kSerializeVar(mlRequestedMoveSpeed, eSerializeType_Int32)

kSerializeVar(mbHallucination, eSerializeType_Bool)

kSerializeVar(mlCurrentState, eSerializeType_Int32)
kSerializeVar(mlNextState, eSerializeType_Int32)
kSerializeVar(mlPreviousState, eSerializeType_Int32)

kSerializeVar(mCurrentPose, eSerializeType_Int32)
kSerializeVar(mCurrentMoveType, eSerializeType_Int32)

kSerializeVar(mlSoundState, eSerializeType_Int32)

kSerializeVar(mfLookForPlayerCount, eSerializeType_Float32)
kSerializeVar(mlPlayerInLOSCount, eSerializeType_Int32)
kSerializeVar(mbCanSeePlayer, eSerializeType_Bool)
kSerializeVar(mbPlayerDetected, eSerializeType_Bool)
kSerializeVar(mbPlayerInRange, eSerializeType_Bool)

kSerializeVar(mfCheckAtDoorCount, eSerializeType_Float32)
kSerializeVar(mbStuckAtDoor, eSerializeType_Bool)
kSerializeVar(mlStuckDoorID, eSerializeType_Int32)

kSerializeVar(mfForwardSpeed, eSerializeType_Float32)
kSerializeVar(mfBackwardSpeed, eSerializeType_Float32)
kSerializeVar(mfForwardAcc, eSerializeType_Float32)
kSerializeVar(mfForwardDeacc, eSerializeType_Float32)

kSerializeVar(mfDarknessGlowAlpha, eSerializeType_Float32)
kSerializeVar(mfDarknessGlowAlphaGoal, eSerializeType_Float32)

kSerializeVar(mlAttackHitCounter, eSerializeType_Int32)

kSerializeVar(mfFOVMul, eSerializeType_Float32)

kSerializeVar(mbSkipVisibilityRangeHandicaps, eSerializeType_Bool)

kSerializeVar(msCurrentAnimName, eSerializeType_String)
kSerializeVar(mbAnimationIsSpeedDependant, eSerializeType_Bool)
kSerializeVar(mfAnimationSpeedMul, eSerializeType_Float32)
kSerializeVar(mbUseMoveAnimWhenCurrentIsOver, eSerializeType_Bool)

kSerializeVar(mlNextAnimationIndex, eSerializeType_Int32)
kSerializeVar(mbNextAnimationLoop, eSerializeType_Bool)
kSerializeVar(mbNextAnimationDependsOnSpeed, eSerializeType_Bool)
kSerializeVar(mfNextAnimSpeedMul, eSerializeType_Float32)
kSerializeVar(mbNextAnimUseMoveAnimWhenCurrentIsOver, eSerializeType_Bool)
kSerializeVar(mbNextAnimOverideMoveState, eSerializeType_Bool)

kSerializeVar(mvStartPosition, eSerializeType_Vector3f)

kSerializeVar(mvLastKnownPlayerPos, eSerializeType_Vector3f)
kSerializeVar(mfLastPlayerPosCount, eSerializeType_Float32)

kSerializeVar(mvTempPos, eSerializeType_Vector3f)
kSerializeVar(mfTempVal, eSerializeType_Float32)
kSerializeVar(mlTempVal, eSerializeType_Int32)
kSerializeVar(mfDamageCount, eSerializeType_Float32)

kSerializeClassContainer(mvPatrolNodes, cLuxEnemyPatrolNode_SaveData, eSerializeType_Class)
kSerializeVar(mlCurrentPatrolNode, eSerializeType_Int32)

kSerializeVar(mMeshEntity, eSerializeType_Class)
kSerializeClassContainer(mvPS, cEnginePS_SaveData, eSerializeType_Class)
kSerializeClassContainer(mvBeams, cEngineBeam_SaveData, eSerializeType_Class)
kSerializeClassContainer(mvLights, cEngineLight_SaveData, eSerializeType_Class)
kSerializeClassContainer(mvBillboards, cEngineBillboard_SaveData, eSerializeType_Class)

kSerializeClassContainer(mvMessages, cLuxStateMessage_SaveData, eSerializeType_Class)

kSerializeVar(mMover, eSerializeType_Class)
kSerializeVar(mPathfinder, eSerializeType_Class)

kSerializeVar(mCharBody, eSerializeType_Class)

kEndSerialize()

//-----------------------------------------------------------------------

iLuxEnemy_SaveData::iLuxEnemy_SaveData()
{
    mbBlind = false;
    mbDeaf = false;
    mbTerrorSoundMuted = false;
    mbForceRunning = false;
    mlRequestedMoveSpeed = 0;   //eLuxEnemyMoveSpeed_Walk
    mCurrentPose = 0;        //eLuxEnemyPoseType_Biped
    mCurrentMoveType = 0;    //eLuxEnemyMoveType_Normal
    mbSkipVisibilityRangeHandicaps = false;
    mbRoaming = false;          //Saves from before roaming existed
    mlAutoRemoveAtPathEnd = -1;
    mbHasLostPlayer = false;
    mbPatrolRouteIsNew = false;
    mlNextAnimationIndex = -1;
    mbNextAnimationLoop = false;
    mbNextAnimationDependsOnSpeed = false;
    mfNextAnimSpeedMul = 1.0f;
    mbNextAnimUseMoveAnimWhenCurrentIsOver = false;
    mbNextAnimOverideMoveState = false;
    mlStuckDoorID = -1;
}

//-----------------------------------------------------------------------

iLuxEnemy_SaveData::~iLuxEnemy_SaveData()
{
}

//-----------------------------------------------------------------------

cEnginePS_SaveData *iLuxEnemy_SaveData::GetParticleSystem(cParticleSystem* apPS)
{
    for(size_t i = 0; i < mvPS.Size(); ++i)
        if(mvPS[i].msName == apPS->GetName())
        {
            return &mvPS[i];
        }

    return NULL;
}

//-----------------------------------------------------------------------

iLuxEntity *iLuxEnemy_SaveData::CreateEntity(cLuxMap *apMap)
{
    cWorld *pWorld = apMap->GetWorld();
    apMap->ResetLatestEntity();
    pWorld->CreateEntity(msName, m_mtxOnLoadTransform, msFileName, mlID, true, mvOnLoadScale);

    return apMap->GetLatestEntity();
}

//-----------------------------------------------------------------------

void iLuxEnemy::SaveToSaveData(iLuxEntity_SaveData* apSaveData)
{
    ///////////////////////
    // Init
    super_class::SaveToSaveData(apSaveData);
    iLuxEnemy_SaveData *pData = static_cast<iLuxEnemy_SaveData *>(apSaveData);

    cWorld *pWorld = mpMap->GetWorld();
    iPhysicsWorld *pPhysicsWorld = pWorld->GetPhysicsWorld();

    ///////////////////////
    //Properties
    kCopyToVar(pData, msFileName);
    kCopyToVar(pData, m_mtxOnLoadTransform);
    kCopyToVar(pData, mvOnLoadScale);

    kCopyToVar(pData, mbDisabled);
    kCopyToVar(pData, mbDisableTriggers);
    kCopyToVar(pData, mbRoaming);
    pData->mlAutoRemoveAtPathEnd = mbAutoRemoveAtPathEnd ? 1 : 0;
    kCopyToVar(pData, mbHasLostPlayer);
    kCopyToVar(pData, mbPatrolRouteIsNew);

    kCopyToVar(pData, mfHealth);
    kCopyToVar(pData, mbCausesSanityDecrease);

    kCopyToVar(pData, mbBlind);
    kCopyToVar(pData, mbDeaf);
    kCopyToVar(pData, mbTerrorSoundMuted);
    kCopyToVar(pData, mbForceRunning);
    pData->mlRequestedMoveSpeed = (int)mRequestedMoveSpeed;

    kCopyToVar(pData, mbHallucination);

    pData->mlCurrentState = mCurrentState;
    pData->mlNextState = mNextState;
    pData->mlPreviousState = mPreviousState;

    pData->mCurrentPose = mCurrentPose;
    pData->mCurrentMoveType = mCurrentMoveType;

    pData->mlSoundState = mSoundState;

    kCopyToVar(pData, mfLookForPlayerCount);
    kCopyToVar(pData, mlPlayerInLOSCount);
    kCopyToVar(pData, mbCanSeePlayer);
    kCopyToVar(pData, mbPlayerDetected);
    kCopyToVar(pData, mbPlayerInRange);

    kCopyToVar(pData, mfCheckAtDoorCount);
    kCopyToVar(pData, mbStuckAtDoor);
    kCopyToVar(pData, mlStuckDoorID);

    kCopyToVar(pData, mfForwardSpeed);
    kCopyToVar(pData, mfBackwardSpeed);
    kCopyToVar(pData, mfForwardAcc);
    kCopyToVar(pData, mfForwardDeacc);

    kCopyToVar(pData, mfDarknessGlowAlpha);
    kCopyToVar(pData, mfDarknessGlowAlphaGoal);

    kCopyToVar(pData, mlAttackHitCounter);

    kCopyToVar(pData, mfFOVMul);

    kCopyToVar(pData,mbSkipVisibilityRangeHandicaps);

    kCopyToVar(pData, mbAnimationIsSpeedDependant);
    kCopyToVar(pData, mfAnimationSpeedMul);
    kCopyToVar(pData, mbUseMoveAnimWhenCurrentIsOver);

    kCopyToVar(pData,mlNextAnimationIndex);
    kCopyToVar(pData,mbNextAnimationLoop);
    kCopyToVar(pData,mbNextAnimationDependsOnSpeed);
    kCopyToVar(pData,mfNextAnimSpeedMul);
    kCopyToVar(pData,mbNextAnimUseMoveAnimWhenCurrentIsOver);
    kCopyToVar(pData,mbNextAnimOverideMoveState);

    kCopyToVar(pData, mvStartPosition);

    kCopyToVar(pData, mvLastKnownPlayerPos);
    kCopyToVar(pData, mfLastPlayerPosCount);

    kCopyToVar(pData, mvTempPos);
    kCopyToVar(pData, mfTempVal);
    kCopyToVar(pData, mlTempVal);
    kCopyToVar(pData, mfDamageCount);

    kCopyToVar(pData, mlCurrentPatrolNode);

    ///////////////////////
    //Patrol nodes
    pData->mvPatrolNodes.Resize(mvPatrolNodes.size());
    for(size_t i = 0; i < mvPatrolNodes.size(); ++i)
    {
        pData->mvPatrolNodes[i].mlNodeId =     mvPatrolNodes[i].mpNode->GetID();
        pData->mvPatrolNodes[i].mfWaitTime =     mvPatrolNodes[i].mfWaitTime;
        pData->mvPatrolNodes[i].msAnimation =     mvPatrolNodes[i].msAnimation;
        pData->mvPatrolNodes[i].mbLoopAnimation = mvPatrolNodes[i].mbLoopAnimation;
    }

    ///////////////////////
    //Current animation
    if(mpCurrentAnimation)
    {
        pData->msCurrentAnimName = mpCurrentAnimation->GetName();
    }
    else
    {
        pData->msCurrentAnimName = "";
    }

    ///////////////////////
    //Mesh Entity
    if(mpMeshEntity)
    {
        pData->mMeshEntity.FromMeshEntity(mpMeshEntity);
    }


    ///////////////////////
    //Particle Systems
    pData->mvPS.Resize(mvParticleSystems.size());
    for(size_t i = 0; i < mvParticleSystems.size(); ++i)
    {
        if(pWorld->ParticleSystemExists(mvParticleSystems[i]) == false)
        {
            mvParticleSystems[i] = NULL;
            Warning("particle system %d in %s does not exist anymore!\n", i, GetName().c_str());
        }

        pData->mvPS[i].FromPS(mvParticleSystems[i]);
    }

    ///////////////////////
    //Lights
    pData->mvLights.Resize(mvLights.size());
    for(size_t i = 0; i < mvLights.size(); ++i)
    {
        pData->mvLights[i].FromLight(mvLights[i]);
    }

    ///////////////////////
    //Billboards
    pData->mvBillboards.Resize(mvBillboards.size());
    for(size_t i = 0; i < mvBillboards.size(); ++i)
    {
        pData->mvBillboards[i].FromBillboard(mvBillboards[i]);
    }

    ///////////////////////
    //Messages
    for(tLuxStateMessageListIt it = mlstMessages.begin(); it != mlstMessages.end(); ++it)
    {
        cLuxStateMessage& message = *it;
        cLuxStateMessage_SaveData savedMessage;

        savedMessage.mfCount = message.mfCount;
        savedMessage.mfTime = message.mfTime;
        savedMessage.mvCustomValue = message.mvCustomValue;
        savedMessage.mlState = message.mState;
        savedMessage.mlType = message.mType;

        pData->mvMessages.Add(savedMessage);
    }

    ///////////////////////
    //Helpers
    pData->mMover.FromMover(mpMover);
    pData->mPathfinder.FromPathfinder(mpPathfinder);

    ///////////////////////
    //Character body
    if(mpCharBody)
    {
        pData->mCharBody.FromBody(mpCharBody);
    }
}

//-----------------------------------------------------------------------

void iLuxEnemy::LoadFromSaveData(iLuxEntity_SaveData* apSaveData)
{
    ///////////////////////
    // Init
    super_class::LoadFromSaveData(apSaveData);
    iLuxEnemy_SaveData *pData = static_cast<iLuxEnemy_SaveData *>(apSaveData);

    cWorld *pWorld = mpMap->GetWorld();
    iPhysicsWorld *pPhysicsWorld = pWorld->GetPhysicsWorld();

    ///////////////////////
    //Properties
    kCopyFromVar(pData, m_mtxOnLoadTransform);
    kCopyFromVar(pData, mvOnLoadScale);

    kCopyFromVar(pData, mbDisabled);
    kCopyFromVar(pData, mbDisableTriggers);
    kCopyFromVar(pData, mbRoaming);
    if(pData->mlAutoRemoveAtPathEnd >= 0)
    {
        mbAutoRemoveAtPathEnd = pData->mlAutoRemoveAtPathEnd != 0;
    }
    kCopyFromVar(pData, mbHasLostPlayer);
    kCopyFromVar(pData, mbPatrolRouteIsNew);

    kCopyFromVar(pData, mfHealth);
    kCopyFromVar(pData, mbCausesSanityDecrease);

    kCopyFromVar(pData, mbBlind);
    kCopyFromVar(pData, mbDeaf);
    kCopyFromVar(pData, mbTerrorSoundMuted);
    kCopyFromVar(pData, mbForceRunning);
    mRequestedMoveSpeed = (eLuxEnemyMoveSpeed)pData->mlRequestedMoveSpeed;

    kCopyFromVar(pData, mbHallucination);


    mCurrentState = (eLuxEnemyState)pData->mlCurrentState;
    mNextState = (eLuxEnemyState)pData->mlNextState;
    mPreviousState = (eLuxEnemyState)pData->mlPreviousState;

    ChangeSoundState((eLuxEnemySoundState)pData->mlSoundState);

    mCurrentPose = (eLuxEnemyPoseType)pData->mCurrentPose;
    mCurrentMoveType = (eLuxEnemyMoveType)pData->mCurrentMoveType;

    kCopyFromVar(pData, mfLookForPlayerCount);
    kCopyFromVar(pData, mlPlayerInLOSCount);
    kCopyFromVar(pData, mbCanSeePlayer);
    kCopyFromVar(pData, mbPlayerDetected);
    kCopyFromVar(pData, mbPlayerInRange);

    kCopyFromVar(pData, mfCheckAtDoorCount);
    kCopyFromVar(pData, mbStuckAtDoor);
    kCopyFromVar(pData, mlStuckDoorID);

    kCopyFromVar(pData, mfForwardSpeed);
    kCopyFromVar(pData, mfBackwardSpeed);
    kCopyFromVar(pData, mfForwardAcc);
    kCopyFromVar(pData, mfForwardDeacc);

    kCopyFromVar(pData, mfDarknessGlowAlpha);
    kCopyFromVar(pData, mfDarknessGlowAlphaGoal);

    kCopyFromVar(pData, mlAttackHitCounter);

    kCopyFromVar(pData, mfFOVMul);

    kCopyFromVar(pData,mbSkipVisibilityRangeHandicaps);

    kCopyFromVar(pData, mbAnimationIsSpeedDependant);
    kCopyFromVar(pData, mfAnimationSpeedMul);
    kCopyFromVar(pData, mbUseMoveAnimWhenCurrentIsOver);

    kCopyFromVar(pData,mlNextAnimationIndex);
    kCopyFromVar(pData,mbNextAnimationLoop);
    kCopyFromVar(pData,mbNextAnimationDependsOnSpeed);
    kCopyFromVar(pData,mfNextAnimSpeedMul);
    kCopyFromVar(pData,mbNextAnimUseMoveAnimWhenCurrentIsOver);
    kCopyFromVar(pData,mbNextAnimOverideMoveState);

    kCopyFromVar(pData, mvStartPosition);

    kCopyFromVar(pData, mvLastKnownPlayerPos);
    kCopyFromVar(pData, mfLastPlayerPosCount);

    kCopyFromVar(pData, mvTempPos);
    kCopyFromVar(pData, mfTempVal);
    kCopyFromVar(pData, mlTempVal);
    kCopyFromVar(pData, mfDamageCount);

    kCopyFromVar(pData, mlCurrentPatrolNode);

    ///////////////////////
    //Current animation
    if(pData->msCurrentAnimName != "")
    {
        mpCurrentAnimation = mpMeshEntity->GetAnimationStateFromName(pData->msCurrentAnimName);
    }
    else
    {
        mpCurrentAnimation = NULL;
    }

    ///////////////////////
    //Mesh Entity
    if(mpMeshEntity)
    {
        pData->mMeshEntity.ToMeshEntity(mpMeshEntity);
    }

    ///////////////////////
    //Lights
    for(size_t i = 0; i < mvLights.size(); ++i)
    {
        pData->mvLights[i].ToLight(mvLights[i]);
    }

    ///////////////////////
    //Particle Systems
    int lCount = 0;
    for(std::vector<cParticleSystem * >::iterator it = mvParticleSystems.begin(); it != mvParticleSystems.end();)
    {
        cParticleSystem *pPS = *it;

        cEnginePS_SaveData *pSavePS = pData->GetParticleSystem(pPS);
        if(pSavePS)
        {
            pSavePS->ToPS(pPS);
            ++it;
        }
        else
        {
            //check if a null was previously saved
            if(pData->mvPS.Size() == mvParticleSystems.size() && pData->mvPS[lCount].msType == "")
            {
                ++it;
            }
            //a particle system has been removed.
            else
            {
                pWorld->DestroyParticleSystem(pPS);
                it = mvParticleSystems.erase(it);
            }
        }

        ++lCount;
    }

    ///////////////////////
    //Billboards
    for(size_t i = 0; i < mvBillboards.size(); ++i)
    {
        pData->mvBillboards[i].ToBillboard(mvBillboards[i]);
    }

    ///////////////////////
    //Messages
    for(size_t i = 0; i < pData->mvMessages.Size(); ++i)
    {
        cLuxStateMessage message;
        cLuxStateMessage_SaveData& savedMessage = pData->mvMessages[i];

        message.mfCount =        savedMessage.mfCount;
        message.mfTime =        savedMessage.mfTime;
        message.mvCustomValue = savedMessage.mvCustomValue;
        message.mState =        (eLuxEnemyState)savedMessage.mlState;
        message.mType =            (eLuxEnemyMessage)savedMessage.mlType;

        mlstMessages.push_back(message);
    }

    ///////////////////////
    //Helpers
    pData->mMover.ToMover(mpMover);
    pData->mPathfinder.ToPathfinder(mpPathfinder);

    ///////////////////////
    //Character body
    if(mpCharBody)
    {
        pData->mCharBody.ToBody(mpCharBody);
    }
}

//-----------------------------------------------------------------------

void iLuxEnemy::SetupSaveData(iLuxEntity_SaveData *apSaveData)
{
    super_class::SetupSaveData(apSaveData);
    iLuxEnemy_SaveData *pData = static_cast<iLuxEnemy_SaveData *>(apSaveData);

    cAINodeContainer *pNodeContainer =  mpPathfinder->GetNodeContainer();

    ///////////////////////
    //Patrol nodes
    if(pNodeContainer)
    {
        mvPatrolNodes.reserve(pData->mvPatrolNodes.Size());
        for(size_t i = 0; i < pData->mvPatrolNodes.Size(); ++i)
        {
            cLuxEnemyPatrolNode patrolNode;

            patrolNode.mpNode = pNodeContainer->GetNodeFromID(pData->mvPatrolNodes[i].mlNodeId);
            if(patrolNode.mpNode == NULL)
            {
                Error("Could not find patrol node id: %d for '%s'!\n", pData->mvPatrolNodes[i].mlNodeId, msName.c_str());
                continue;
            }

            patrolNode.mfWaitTime = pData->mvPatrolNodes[i].mfWaitTime;
            patrolNode.msAnimation = pData->mvPatrolNodes[i].msAnimation;
            patrolNode.mbLoopAnimation = pData->mvPatrolNodes[i].mbLoopAnimation;

            mvPatrolNodes.push_back(patrolNode);
        }
    }

    ///////////////////////
    //Helpers
    pData->mPathfinder.SetupPathfinder(mpPathfinder);
}

//-----------------------------------------------------------------------

