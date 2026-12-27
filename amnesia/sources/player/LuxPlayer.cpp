#include "LuxPlayer.h"

#include "LuxMap.h"
#include "LuxInventory.h"
#include "LuxMessageHandler.h"
#include "LuxMapHandler.h"
#include "LuxHelpFuncs.h"
#include "LuxGlobalDataHandler.h"

#include "LuxPlayerState_Normal.h"
#include "LuxPlayerState_HandObject.h"
#include "LuxPlayerState_UseItem.h"
#include "LuxPlayerState_InteractGrab.h"
#include "LuxPlayerState_InteractPush.h"
#include "LuxPlayerState_InteractSlide.h"
#include "LuxPlayerState_InteractSwingDoor.h"
#include "LuxPlayerState_InteractLever.h"
#include "LuxPlayerState_InteractWheel.h"
#include "LuxPlayerState_Ladder.h"
#include "LuxHintHandler.h"
#include "LuxEffectHandler.h"

#include "LuxEntity.h"
#include "LuxEnemy.h"

#include "LuxMoveState_Normal.h"
#include "LuxMoveState_ClimbLedge.h"

#include "LuxPlayerHelpers.h"
#include "LuxPlayerHands.h"

#include "LuxAreaNodes.h"


//////////////////////////////////////////////////////////////////////////
// CONSTRUCTORS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

cLuxPlayer::cLuxPlayer() : iLuxUpdateable("LuxPlayer"), iLuxCollideCallbackContainer()
{
    //////////////////////////////////
    // Init data pointers
    mpCharBody = NULL;
    mpTerrorSound = NULL;
    mfTerrorSoundLevel = 0;

    //////////////////////////////////
    // Create and setup camera
    mpCamera = gpBase->mpEngine->GetScene()->CreateCamera(eCameraMoveMode_Walk);

    mbFreeCameraActive = false;
    mfFreeCameraSpeed = 0.1f;

    //TODO: More setup?
    cVector2f vScreenSize = gpBase->mpEngine->GetGraphics()->GetLowLevel()->GetScreenSizeFloat();
    mfAspect = vScreenSize.x / vScreenSize.y;
    //The FOV is a per profile setting now (LoadUserConfig). game.cfg's FOV is not used, so a
    //full conversion with its own FOV in game.cfg also starts at the default.
    mfFOV = cMath::ToRad(kfDefaultFOVDegrees);
    mfFOVMul = 1.0f; //Reset() sets it again, but LoadUserConfig() may run first

    mMovementStyle = eLuxMovementStyle_Amnesia; //Per profile, set by LoadUserConfig()

    mpCamera->SetFOV(mfFOV);
    mpCamera->SetAspect(mfAspect);
    mpCamera->SetFarClipPlane(gpBase->mpGameCfg->GetFloat("Player_General", "FarClipPlane", 0));
    mpCamera->SetNearClipPlane(gpBase->mpGameCfg->GetFloat("Player_General", "NearClipPlane", 0));
    mpCamera->SetPitchLimits(-cMath::ToRad(90), cMath::ToRad(90) );

    //////////////////////////////////
    // Init General properties
    mfHeadSpinDamageSpeed = gpBase->mpGameCfg->GetFloat("Player_General", "HeadSpinDamageSpeed", 0);
    mfHeadSpinDeacc = gpBase->mpGameCfg->GetFloat("Player_General", "HeadSpinDeacc", 0);

    msTerrorSound = gpBase->mpGameCfg->GetString("Player_General", "TerrorSound", "");

    mfTerrorIncSpeed = gpBase->mpGameCfg->GetFloat("Player_General", "TerrorIncSpeed", 0);
    mfTerrorDecSpeed = gpBase->mpGameCfg->GetFloat("Player_General", "TerrorDecSpeed", 0);

    mlMaxPrevSpeeds = gpBase->mpGameCfg->GetInt("Player_General", "MaxPrevSpeedsSaved", 0);

    mfAutoKillYPos = gpBase->mpGameCfg->GetFloat("Player_General", "AutoKillYPos", 0);

    msHeadSpinHitSound = gpBase->mpGameCfg->GetString("Player_General","HeadSpinHitSound","");

    //////////////////////////////////
    // Init body properties
    mvBodySize = gpBase->mpGameCfg->GetVector3f("Player_Body", "Size", 0);
    mvBodyCrouchSize = gpBase->mpGameCfg->GetVector3f("Player_Body", "CrouchSize", 0);

    mvCameraPosAdd = gpBase->mpGameCfg->GetVector3f("Player_Body", "CameraPosAdd", 0);

    mfDefaultMass = gpBase->mpGameCfg->GetFloat("Player_Body", "Mass", 0);


    //////////////////////////////////
    // Init some other variables
    mbUsePermaDeath = gpBase->mbPTestActivated;

    //////////////////////////////////
    // Create states
    mvStates.resize(eLuxPlayerState_LastEnum);

    mvStates[eLuxPlayerState_Normal] = hplNew( cLuxPlayerState_Normal, (this) );
    mvStates[eLuxPlayerState_HandObject] = hplNew( cLuxPlayerState_HandObject, (this) );
    mvStates[eLuxPlayerState_UseItem] = hplNew( cLuxPlayerState_UseItem, (this) );
    mvStates[eLuxPlayerState_InteractGrab] = hplNew( cLuxPlayerState_InteractGrab, (this) );
    mvStates[eLuxPlayerState_InteractPush] = hplNew( cLuxPlayerState_InteractPush, (this) );
    mvStates[eLuxPlayerState_InteractSlide] = hplNew( cLuxPlayerState_InteractSlide, (this) );
    mvStates[eLuxPlayerState_InteractSwingDoor] = hplNew( cLuxPlayerState_InteractSwingDoor, (this) );
    mvStates[eLuxPlayerState_InteractLever] = hplNew( cLuxPlayerState_InteractLever, (this) );
    mvStates[eLuxPlayerState_InteractWheel] = hplNew( cLuxPlayerState_InteractWheel, (this) );
    mvStates[eLuxPlayerState_Ladder] = hplNew( cLuxPlayerState_Ladder, (this) );

    //////////////////////////////////
    // Create move states
    mvMoveStates.resize(eLuxMoveState_LastEnum);

    mvMoveStates[eLuxMoveState_Normal] = hplNew( cLuxMoveState_Normal, (this) );
    mvMoveStates[eLuxMoveState_ClimbLedge] = hplNew( cLuxMoveState_ClimbLedge, (this) );

    //////////////////////////////////
    // Create head pos adds
    mvHeadPosAdds.resize(eLuxHeadPosAdd_LastEnum);


    //////////////////////////////////
    // Create graphics
    mpFocusFont = NULL;

    //////////////////////////////////
    // Create helpers
    mpHudEffect = hplNew( cLuxPlayerHudEffect, (this) );
    mvHelpers.push_back(mpHudEffect);

    mpHelperLightLevel = hplNew( cLuxPlayerLightLevel, (this) );
    mvHelpers.push_back(mpHelperLightLevel);

    mpHelperInDarkness = hplNew( cLuxPlayerInDarkness, (this) );
    mvHelpers.push_back(mpHelperInDarkness);

    mpLean = hplNew( cLuxPlayerLean, (this) );
    mvHelpers.push_back(mpLean);

    mpDeath = hplNew( cLuxPlayerDeath, (this) );
    mvHelpers.push_back(mpDeath);

    mpHands = hplNew( cLuxPlayerHands, (this) );
    mvHelpers.push_back(mpHands);

    mpLantern = hplNew( cLuxPlayerLantern, (this) );
    mvHelpers.push_back(mpLantern);

    mpSanity = hplNew( cLuxPlayerSanity, (this) );
    mvHelpers.push_back(mpSanity);

    mpInfection = hplNew( cLuxPlayerInfection, (this) );
    mvHelpers.push_back(mpInfection);

    mpLookAt = hplNew( cLuxPlayerLookAt, (this) );
    mvHelpers.push_back(mpLookAt);

    mpFlashback = hplNew( cLuxPlayerFlashback, (this) );
    mvHelpers.push_back(mpFlashback);

    mpHurt = hplNew( cLuxPlayerHurt, (this) );
    mvHelpers.push_back(mpHurt);

    mpSpawnPS = hplNew( cLuxPlayerSpawnPS, (this) );
    mvHelpers.push_back(mpSpawnPS);

    mpCamDirEffects = hplNew( cLuxPlayerCamDirEffects, (this));
    mvHelpers.push_back(mpCamDirEffects);

    mpInsanityCollapse = hplNew( cLuxPlayerInsanityCollapse, (this));
    mvHelpers.push_back(mpInsanityCollapse);

    mpVoiceFlashback = hplNew( cLuxPlayerVoiceFlashback, (this));
    mvHelpers.push_back(mpVoiceFlashback);
}

//-----------------------------------------------------------------------

cLuxPlayer::~cLuxPlayer()
{
    DestroyCollideCallbacks();

    STLDeleteAll(mvHelpers);
    STLDeleteAll(mvStates);
    STLDeleteAll(mvMoveStates);
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PUBLIC METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

void cLuxPlayer::LoadFonts()
{
    tString sFontFile = gpBase->mpGameCfg->GetString("Player_General", "FocusTextFont", "");
    mpFocusFont = LoadFont(sFontFile);

    RunHelperLuxMessage(eLuxUpdateableMessage_LoadFonts, NULL);
}

//-----------------------------------------------------------------------

void cLuxPlayer::Reset()
{
    ////////////////////////
    // Reset variables
    mbActive = true;

    mMoveState = eLuxMoveState_Normal;
    mvMoveStates[mMoveState]->OnEnterState(eLuxMoveState_LastEnum);

    mState = eLuxPlayerState_Normal;
    mvStates[mState]->OnEnterState(eLuxPlayerState_LastEnum);

    mbPressedMove = false;
    mbPressingRun = false;
    mbPressingJump = false;

    mbJumpDisabled = false;
    mbCrouchDisabled = false;

    mbSanityDrainDisabled = false;
    mbGlobalSanityDrainDisabled = false;

    mbTerrorSoundMuted = false;

    mbUsesDragFootsteps = false;

    mbIsInWater = false;
    msWaterStepSound = "";
    mfWaterSpeedMul = 1.0f;

    mvHeadSpeed = 0;
    mvHeadSpinSpeed = 0;

    mfInteractionMoveSpeedMul = 1.0f;

    mfLookSpeedMul = 1.0f;

    mfEventMoveSpeedMul = 1.0f;
    mfEventRunSpeedMul = 1.0f;

    mfScriptMoveSpeedMul = 1.0f;
    mfScriptRunSpeedMul = 1.0f;

    mfHurtMoveSpeedMul = 1.0f;

    mfInsanityCollapseSpeedMul = 1.0f;

    mfScriptJumpForceMul = 1.0f;

    mfCurrentFocusDistance = 0;
    mpEntityInFocus = NULL;
    mpBodyInFocus = NULL;

    mpCharBody = NULL;

    msCurrentPermaDeathSound = "";

    mfHealth = 100;
    mfSanity = 100;
    mfLampOil = 100;
    mfInfection = 0;
    mlTinderboxes = 0;

    mvHeadPosAddSum = 0;

    mfTerror = 0;
    mfTerrorSoundLevel = 0;

    mlCoins = 0;

    mfAvgSpeed = 0;
    mlstPrevSpeeds.clear();

    mlstPrevMoveDirs.clear();
    mvAvgMoveDir2D = cVector3f(0,0,1);
    mfAddMoveDirCount=100;

    msFocusText = _W("");
    msLastFocusText = _W("");
    mfFocusTextAlpha = 0;

    cSoundHandler *pSoundHandler = gpBase->mpEngine->GetSound()->GetSoundHandler();
    if(mpTerrorSound && pSoundHandler->IsValid(mpTerrorSound, mlTerrorSoundID))
    {
        mpTerrorSound->Stop();
    }
    mpTerrorSound = NULL;
    mlTerrorSoundID = -1;

    mfAspectMul = 1.0f;
    mfFOVMul = 1.0f;
    mfAspectMulGoal = 1.0f;
    mfFOVMulGoal = 1.0f;
    mfAspectMulSpeed = 0.0f;
    mfFOVMulSpeed = 0.0f;
    mfRoll = 0;
    mfRollGoal = 0;
    mfRollSpeedMul = 0;
    mfRollMaxSpeed = 0;

    mbFadingPitch = false;
    mfPitchGoal=0;
    mfPitchSpeedMul=0;
    mfPitchMaxSpeed=0;

    mfLeanRoll = 0;
    mfLeanRollGoal = 0;
    mfLeanRollSpeedMul = 0;
    mfLeanRollMaxSpeed = 0;

    mvCamAnimPos = 0;
    mvCamAnimPosGoal = 0;

    mbNoFallDamage = false;

    mbScriptShowFocusIconAndCrossHair = true;

    for(size_t i = 0; i < mvHeadPosAdds.size(); ++i)
    {
        mvHeadPosAdds[i].mbMoving = false;
        mvHeadPosAdds[i].mvAdd = 0;
    }

    DestroyCollideCallbacks();

    m_setTerrorEnemies.clear();

    ////////////////////////
    //Reset camera
    mpCamera->SetRoll(0.0f);
    mpCamera->SetPitch(0.0f);
    mpCamera->SetYaw(0.0f);
    mpCamera->SetFOV(mfFOV * mfFOVMul);
    mpCamera->SetAspect(mfAspect * mfAspectMul);

    ///////////////
    // Free camera
    mbFreeCameraActive = false;
    mfFreeCameraSpeed = 0.1f;

    msCameraAttachedEntity = "";
    mvCameraDetachedAngles = 0;

    ////////////////////////
    // Reset Helpers
    RunHelperMessage(eUpdateableMessage_Reset, 0);
}

//-----------------------------------------------------------------------

void cLuxPlayer::OnStart()
{

}

//-----------------------------------------------------------------------

void cLuxPlayer::Update(double adFixedDelta)
{
    ////////////////////////
    // Update current move state
    mvMoveStates[mMoveState]->Update(adFixedDelta);

    ////////////////////////
    // Update current state
    mvStates[mState]->Update(adFixedDelta);

    ////////////////////////
    // Update head
    UpdateHeadPosAdd(adFixedDelta);
    UpdateHeadSpin(adFixedDelta);

    //mpCamera->AddYaw(adFixedDelta * kPif);
    //mpCharBody->AddYaw(adFixedDelta * kPif * 0.5f);

    ////////////////////////
    // Run Helper message
    RunHelperMessage(eUpdateableMessage_Update, (float)adFixedDelta);

    ////////////////////////
    //Clear some variables
    mbPressedMove = false;

    ////////////////////////
    //Check if too far down
    if(mpCharBody->GetPosition().y < mfAutoKillYPos)
    {
        SetHealth(0);
    }

    ////////////////////////
    // Update misc
    CheckCollisionCallback("Player", gpBase->mpMapHandler->GetCurrentMap());
    UpdateCamera(adFixedDelta);
    UpdateTerror(adFixedDelta);
    UpdateFocusText(adFixedDelta);
    UpdateAvgSpeed(adFixedDelta);
    UpdateAvgMoveDir(adFixedDelta);
}

//-----------------------------------------------------------------------

void cLuxPlayer::PostUpdate(double adFixedDelta)
{
    ////////////////////////
    // Run Helper message
    RunHelperMessage(eUpdateableMessage_PostUpdate, (float)adFixedDelta);

    ////////////////////////
    // Post Update current state
    mvStates[mState]->PostUpdate(adFixedDelta);
}

//-----------------------------------------------------------------------

void cLuxPlayer::OnDraw(double adFrameTime)
{
    ////////////////////////
    // Draw with current move state
    mvMoveStates[mMoveState]->OnDraw(adFrameTime);

    ////////////////////////
    // Draw with current state
    mvStates[mState]->OnDraw(gpBase->mpGameHudSet, adFrameTime);

    ////////////////////////
    // Run Helper message
    RunHelperMessage(eUpdateableMessage_OnDraw, (float)adFrameTime);

    ////////////////////////
    // Draw player HUD
    DrawHud(adFrameTime);
}

//-----------------------------------------------------------------------

void cLuxPlayer::LoadUserConfig()
{
    mbShowCrossHair = gpBase->mpUserConfig->GetBool("Game", "ShowCrossHair", true);
    mFocusIconStyle = StringToFocusIconStyle(gpBase->mpUserConfig->GetString("Game", "FocusIconStyle", "Default"));
    mHandOrientation = StringToHandOrientation(gpBase->mpUserConfig->GetString("Game", "HandOrientation", "Default"));
    SetMovementStyle(StringToMovementStyle(gpBase->mpUserConfig->GetString("Game", "MovementStyle", "Amnesia")));
    SetFOVDegrees(gpBase->mpUserConfig->GetFloat("Game", "FOV", kfDefaultFOVDegrees));

    RunHelperLuxMessage(eLuxUpdateableMessage_LoadUserConfig, 0);
}

void cLuxPlayer::SaveUserConfig()
{
    gpBase->mpUserConfig->SetBool("Game", "ShowCrossHair", mbShowCrossHair);
    gpBase->mpUserConfig->SetString("Game", "FocusIconStyle", FocusIconStyleToString(mFocusIconStyle));
    gpBase->mpUserConfig->SetString("Game", "HandOrientation", HandOrientationToString(mHandOrientation));
    gpBase->mpUserConfig->SetString("Game", "MovementStyle", MovementStyleToString(mMovementStyle));
    gpBase->mpUserConfig->SetInt("Game", "FOV", cMath::RoundToInt(GetFOVDegrees()));

    RunHelperLuxMessage(eLuxUpdateableMessage_SaveUserConfig, 0);
}

//-----------------------------------------------------------------------

const float cLuxPlayer::kfDefaultFOVDegrees = 70.0f;
const float cLuxPlayer::kfMinFOVDegrees = 40.0f;
const float cLuxPlayer::kfMaxFOVDegrees = 100.0f;

void cLuxPlayer::SetFOVDegrees(float afDegrees)
{
    afDegrees = cMath::Clamp(afDegrees, kfMinFOVDegrees, kfMaxFOVDegrees);
    mfFOV = cMath::ToRad(afDegrees);

    //Keep the current multiplier (zoom effects, flashbacks, ...)
    if(mpCamera)
    {
        mpCamera->SetFOV(mfFOV * mfFOVMul);
    }
}

float cLuxPlayer::GetFOVDegrees()
{
    return cMath::ToDeg(mfFOV);
}

//-----------------------------------------------------------------------

void cLuxPlayer::OnMapEnter(cLuxMap *apMap)
{
    ////////////////////////////////
    //Init all move states
    for(int i = 0; i < eLuxMoveState_LastEnum; ++i)
    {
        mvMoveStates[i]->OnMapEnter();
    }


    ////////////////////////////////
    //Init current move state
    mvMoveStates[mMoveState]->OnEnterState(mMoveState);

    ////////////////////////////////
    //Call current state
    mvStates[mState]->OnMapEnter(apMap);

    ////////////////////////
    // Run Helper message
    RunHelperLuxMessage(eLuxUpdateableMessage_OnMapEnter, apMap);

    ////////////////////////////////
    //Reset focus text
    msFocusText = _W("");
    msLastFocusText = _W("");
    mfFocusTextAlpha = 0;

    ////////////////////////////////
    //Reset variables
    mbIsInWater = false;
    mpEntityInFocus = NULL;
    mpBodyInFocus = NULL;
    mlstPrevMoveDirs.clear();
    mvAvgMoveDir2D = cVector3f(0,0,1);
    mfAddMoveDirCount=100;
}

//-----------------------------------------------------------------------

void cLuxPlayer::OnMapLeave(cLuxMap *apMap)
{
    ////////////////////////
    // The attached entity stays behind with the map
    DetachCamera();

    ////////////////////////
    // Set default state
    ChangeState(eLuxPlayerState_Normal);

    ////////////////////////////////
    //Call current state
    mvStates[mState]->OnMapLeave(apMap);

    ////////////////////////
    // Clear collide callbacks
    DestroyCollideCallbacks();

    ////////////////////////
    // Run Helper message
    RunHelperLuxMessage(eLuxUpdateableMessage_OnMapLeave, apMap);

    /////////////////////
    // Reset stuff
    m_setTerrorEnemies.clear();

    mfAspectMulGoal = 1.0f;
    mfAspectMul = 1.0f;
    mfFOVMulGoal = 1.0f;
    mfFOVMul = 1.0f;
    mfRollGoal = 0;
    mfRoll = 0;

    mbFadingPitch = false;
    mfPitchGoal=0;
    mfPitchSpeedMul=0;
    mfPitchMaxSpeed=0;

    mfLeanRoll = 0;
    mfLeanRollGoal = 0;
    mfLeanRollSpeedMul = 0;
    mfLeanRollMaxSpeed = 0;

    mpCamera->SetRoll(0.0f);
    mpCamera->SetFOV(mfFOV * mfFOVMul);
    mpCamera->SetAspect(mfAspect * mfAspectMul);
}

//-----------------------------------------------------------------------

void cLuxPlayer::CreateWorldEntities(cLuxMap *apMap)
{
    ////////////////////////////////
    //Create and Init character body
    CreateCharacterBody(apMap->GetPhysicsWorld());

    ////////////////////////
    // Run Helper message
    for(size_t i = 0; i < mvHelpers.size(); ++i)
    {
        mvHelpers[i]->CreateWorldEntities(apMap);
    }
}

void cLuxPlayer::DestroyWorldEntities(cLuxMap *apMap)
{
    ////////////////////////////////
    //Destroy character body
    if(mpCharBody)
    {
        apMap->GetPhysicsWorld()->DestroyCharacterBody(mpCharBody);
        mpCharBody = NULL;
    }

    ////////////////////////
    // Run Helper message
    for(size_t i = 0; i < mvHelpers.size(); ++i)
    {
        mvHelpers[i]->DestroyWorldEntities(apMap);
    }
}
//-----------------------------------------------------------------------

void cLuxPlayer::OnEnterContainer(const tString& asOldContainer)
{

}

void cLuxPlayer::OnLeaveContainer(const tString& asNewContainer)
{
    //Reset some variables
    mbPressingRun = false;
    mbPressingJump = false;

    //Do not be in an interaction mode
    if(    mState == eLuxPlayerState_InteractGrab ||
            mState == eLuxPlayerState_InteractSlide ||
            mState == eLuxPlayerState_InteractPush ||
            mState == eLuxPlayerState_InteractWheel ||
            mState == eLuxPlayerState_InteractLever)
    {
        ChangeState(eLuxPlayerState_Normal);
    }
}

//-----------------------------------------------------------------------

void cLuxPlayer::RenderSolid(cRendererCallbackFunctions* apFunctions)
{
    mvStates[mState]->RenderSolid(apFunctions);

    for(size_t i = 0; i < mvHelpers.size(); ++i)
    {
        mvHelpers[i]->RenderSolid(apFunctions);
    }
}

void cLuxPlayer::RenderTrans(cRendererCallbackFunctions* apFunctions)
{
    mvStates[mState]->RenderTrans(apFunctions);
}


//-----------------------------------------------------------------------

void cLuxPlayer::GiveDamage(float afAmount, int alStrength, eLuxDamageType aType, bool abSpinHead, bool abLethal)
{
    if(mfHealth <= 0)
    {
        return;
    }

    mfHealth -= afAmount;

    if(mState==eLuxPlayerState_Ladder)
    {
        ChangeState(eLuxPlayerState_Normal);
    }

    mpHudEffect->AddDamageSplash(aType);
    mpHudEffect->Flash(cColor(0.6f, 0, 0, 0.5f), eGuiMaterial_Alpha, 0, 0.25f);
    if(abSpinHead)
    {
        SpinHead(mfHeadSpinDamageSpeed);
    }

    if(abSpinHead)
    {
        gpBase->mpHelpFuncs->PlayGuiSoundData(msHeadSpinHitSound, eSoundEntryType_Gui);
    }

    if(abLethal == false && mfHealth < 10)
    {
        mfHealth = 10;
    }

    if(mfHealth <= 0)
    {
        mpDeath->Start();
    }
}

//-----------------------------------------------------------------------

void cLuxPlayer::GiveInfectionDamage(float afAmount)
{
    if(gpBase->IsMFP() == false)
    {
        return;
    }

    IncreaseInfection(afAmount, true);

    mpInfection->StartHit();
}

void cLuxPlayer::IncreaseInfection(float afAmount, bool abUseEffect)
{
    if(mfHealth <= 0)
    {
        return;
    }

    SetInfection(mfInfection + afAmount, abUseEffect);
}

//-----------------------------------------------------------------------

void cLuxPlayer::GiveSanityDamage(float afAmount)
{
    if(gpBase->IsMFP())
    {
        return;
    }

    if(gpBase->mpPlayer->GetGlobalSanityDrainDisabled() == false)
    {
        gpBase->mpHintHandler->Add("SanityHit", "Hints", "SanityHit", 0);

        LowerSanity(afAmount, true);

        mpSanity->StartHit();
    }
}


void cLuxPlayer::LowerSanity(float afAmount, bool abUseEffect)
{
    //There is no sanity in A Machine for Pigs, it stays at 100
    if(gpBase->IsMFP())
    {
        return;
    }

    if(gpBase->mpPlayer->GetGlobalSanityDrainDisabled() == false)
    {
        if(mfHealth <= 0)
        {
            return;
        }

        mfSanity -= afAmount;
        if(mfSanity < 0)
        {
            mfSanity = 0;


            mpInsanityCollapse->Start();

            //////////////////
            // HARDMODE
            if (gpBase->mbHardMode)
            {
                SetHealth(0.f);
            }
        }

        if(abUseEffect)
        {
            mpSanity->SetSanityLost();
        }
    }
}

//-----------------------------------------------------------------------

void cLuxPlayer::Move(eCharDir aDir, float afMul)
{
    if (mbFreeCameraActive)
    {
        if (aDir == eCharDir_Forward)
        {
            mpCamera->MoveForward(mfFreeCameraSpeed * afMul);
        }
        else if (aDir == eCharDir_Right)
        {
            mpCamera->MoveRight(mfFreeCameraSpeed * afMul);
        }

        return;
    }

    mbPressedMove = true;
    if(mvStates[mState]->OnMove(aDir, afMul))
    {
        if(mvMoveStates[mMoveState]->OnMove(aDir, afMul))
        {
            mpCharBody->Move(aDir, afMul);
        }
    }
}

//-----------------------------------------------------------------------

void cLuxPlayer::AddYaw(float afAmount, bool abFrameInput)
{
    if(msCameraAttachedEntity != "")
    {
        return;    //Camera follows an entity, see AttachCameraToEntity
    }

    if(mbFreeCameraActive)
    {
        mpCamera->AddYaw(mpCamDirEffects->AddAndGetYawAdd(afAmount * 2.0f, abFrameInput));
        return;
    }

    afAmount = afAmount * mfLookSpeedMul;

    if(mvStates[mState]->OnAddYaw(afAmount))
    {
        if(mvMoveStates[mMoveState]->OnAddYaw(afAmount))
        {
            //must do like this or else limits will fail!
            mpCamera->AddYaw(mpCamDirEffects->AddAndGetYawAdd(afAmount * 2.0f, abFrameInput));
            mpCharBody->SetYaw(mpCamera->GetYaw());
        }
    }
}

void cLuxPlayer::AddPitch(float afAmount, bool abFrameInput)
{
    if(msCameraAttachedEntity != "")
    {
        return;
    }

    if (mbFreeCameraActive)
    {
        mpCamera->AddPitch(mpCamDirEffects->AddAndGetPitchAdd(afAmount * 2.0f, abFrameInput));
        return;
    }

    afAmount = afAmount * mfLookSpeedMul;

    if(mvStates[mState]->OnAddPitch(afAmount))
    {
        if(mvMoveStates[mMoveState]->OnAddPitch(afAmount))
        {
            mpCamera->AddPitch(mpCamDirEffects->AddAndGetPitchAdd(afAmount * 2.0f, abFrameInput));
        }
    }
}

//-----------------------------------------------------------------------

void cLuxPlayer::SetLean(float afMul)
{
    mpLean->SetLean(afMul);
}

void cLuxPlayer::AddLean(float afAdd)
{
    mpLean->AddLean(afAdd);
}

//-----------------------------------------------------------------------

void cLuxPlayer::Scroll(float afAmount)
{
    mvStates[mState]->OnScroll(afAmount);
}

//-----------------------------------------------------------------------


void cLuxPlayer::DoAction(eLuxPlayerAction aAction, bool abPressed)
{
    if(mvStates[mState]->OnDoAction(aAction, abPressed))
    {
        if(aAction == eLuxPlayerAction_Lantern && abPressed)
        {
            mpLantern->SetActive(!mpLantern->IsActive(), true);
        }

    }
}

//-----------------------------------------------------------------------


void cLuxPlayer::Run(bool abPressed)
{
    mbPressingRun = abPressed;
    if(mvStates[mState]->OnRun(abPressed))
    {
        mvMoveStates[mMoveState]->OnRun(abPressed);
    }
}

void cLuxPlayer::Jump(bool abPressed)
{
    if(abPressed && (mbJumpDisabled || mpInsanityCollapse->IsActive()) )
    {
        return;
    }

    mbPressingJump = abPressed;
    if(mvStates[mState]->OnJump(abPressed))
    {
        mvMoveStates[mMoveState]->OnJump(abPressed);
    }
}

void cLuxPlayer::Crouch(bool abPressed)
{
    if(abPressed && (mbCrouchDisabled || mpInsanityCollapse->IsActive()) )
    {
        return;
    }

    if(mvStates[mState]->OnCrouch(abPressed))
    {
        mvMoveStates[mMoveState]->OnCrouch(abPressed);
    }
}

//-----------------------------------------------------------------------

void cLuxPlayer::ChangeState(eLuxPlayerState aState)
{
    if(mState == aState)
    {
        return;
    }

    mvStates[mState]->OnLeaveState(aState);

    eLuxPlayerState prevState = mState;
    mState = aState;

    mvStates[mState]->SetPreviousState(prevState);
    mvStates[mState]->OnEnterState(prevState);
}

//-----------------------------------------------------------------------

void cLuxPlayer::ChangeMoveState(eLuxMoveState aState)
{
    if(mMoveState == aState)
    {
        return;
    }

    mvMoveStates[mMoveState]->OnLeaveState(aState);

    eLuxMoveState prevState = mMoveState;
    mMoveState = aState;

    mvMoveStates[mMoveState]->OnEnterState(prevState);
}

//-----------------------------------------------------------------------

void cLuxPlayer::MoveHeadPosAdd(eLuxHeadPosAdd aType, const cVector3f& avGoal, float afSpeed, float afSlowdownDist)
{
    mvHeadPosAdds[aType].mbMoving = true;
    mvHeadPosAdds[aType].mvMoveGoal = avGoal;
    mvHeadPosAdds[aType].mfMoveSpeed = afSpeed;
    mvHeadPosAdds[aType].mfMoveSlowDownDist = afSlowdownDist;
}

//-----------------------------------------------------------------------

void cLuxPlayer::PlaceAtStartNode(cLuxNode_PlayerStart *apNode)
{
    ChangeState(eLuxPlayerState_Normal);

    SetIsInWater(false);//Needs to rest this or else player will spalsh when walking on the ground.
    if(mpSpawnPS->IsActive())
    {
        mpSpawnPS->RespawnAll();    //Needs to respawn all!
    }

    mpCharBody->SetFeetPosition(apNode->GetPosition());
    mpCharBody->SetYaw(apNode->GetAngle());
    mpCamera->SetYaw(apNode->GetAngle());
    mpCamera->SetPitch(0);
    mpCharBody->Update(0.001f);

    cRenderInterpolation::SnapAll();
}

//-----------------------------------------------------------------------

void cLuxPlayer::SetHeadPosAdd(eLuxHeadPosAdd aType, const cVector3f& avVector)
{
    mvHeadPosAdds[aType].mvAdd = avVector;
}

void cLuxPlayer::StopHeadPosAddMove(eLuxHeadPosAdd aType)
{
    mvHeadPosAdds[aType].mbMoving = false;
}

const cVector3f &cLuxPlayer::GetHeadPosAdd(eLuxHeadPosAdd aType)
{
    return mvHeadPosAdds[aType].mvAdd;
}

//-----------------------------------------------------------------------

void cLuxPlayer::SetActive(bool abX)
{
    mbActive = abX;
}

//-----------------------------------------------------------------------

void cLuxPlayer::SetHealth(float afX)
{
    if(mfHealth <= 0 && afX <= 0)
    {
        return;
    }

    mfHealth = afX;

    if(mfHealth <= 0)
    {
        mpDeath->Start();
    }
}

void cLuxPlayer::SetSanity(float afX)
{
    if(gpBase->IsMFP())
    {
        return;
    }

    mfSanity = afX;

    //////////////////
    // HARDMODE
    if (gpBase->mbHardMode)
    {
        if (mfSanity <= 0)
        {
            SetHealth(0.f);
        }
    }

}

void cLuxPlayer::SetLampOil(float afX)
{
    mfLampOil = afX;
}

//-----------------------------------------------------------------------

void cLuxPlayer::AddHealth(float afX)
{
    if( (mfHealth >= 100 && afX > 0) || mfHealth < 0)
    {
        return;
    }

    mfHealth += afX;
    if(mfHealth > 100)
    {
        mfHealth = 100;
    }

    if(mfHealth <= 0)
    {
        mpDeath->Start();
    }
}

void cLuxPlayer::SetInfection(float afX, bool abShowEffect)
{
    if(gpBase->IsMFP() == false)
    {
        return;
    }

    mfInfection = cMath::Clamp(afX, 0.0f, 100.0f);

    if(abShowEffect && afX > 0)
    {
        mpInfection->StartInfectionIncreaseEffects();
    }
}

void cLuxPlayer::SetInfectionLevel(int alLevel)
{
    SetInfection(mpInfection->GetInfectionForLevel(alLevel));
}

void cLuxPlayer::AddInfection(float afX)
{
    SetInfection(mfInfection + afX, false);
}

int cLuxPlayer::GetInfectionLevel()
{
    return mpInfection->GetLevelForInfection(mfInfection);
}

bool cLuxPlayer::IsAtMaxInfectionLevel()
{
    return gpBase->IsMFP() && GetInfectionLevel() >= mpInfection->GetNumberOfLevels();
}

float cLuxPlayer::GetSanityOrInfection()
{
    return gpBase->IsMFP() ? 100.0f - mfInfection : mfSanity;
}

bool cLuxPlayer::CanRun()
{
    return gpBase->IsMFP() == false || GetInfectionLevel() <= mpInfection->GetMaxLevelForRunning();
}

//-----------------------------------------------------------------------

void cLuxPlayer::AddSanity(float afX, bool abShowEffect)
{
    if(mfSanity >= 100 && afX > 0)
    {
        return;
    }

    mfSanity += afX;
    if(mfSanity > 100)
    {
        mfSanity = 100;
    }
    if(mfSanity < 0)
    {
        mfSanity = 0;
        mpInsanityCollapse->Start();

        //////////////////
        // HARDMODE
        if (gpBase->mbHardMode)
        {
            SetHealth(0.f);
        }
    }

    if(afX > 0 && abShowEffect)
    {
        gpBase->mpEffectHandler->GetSanityGainFlash()->Start();
    }
}

void cLuxPlayer::AddLampOil(float afX)
{
    if(mfLampOil >= 100 && afX > 0)
    {
        return;
    }

    mfLampOil += afX;
    if(mfLampOil > 100)
    {
        mfLampOil = 100;
    }
    if(mfLampOil < 0)
    {
        mfLampOil = 0;
    }
}

//-----------------------------------------------------------------------

void cLuxPlayer::AddTerrorEnemy(iLuxEnemy *apEnemy)
{
    m_setTerrorEnemies.insert(apEnemy);
}

void cLuxPlayer::RemoveTerrorEnemy(iLuxEnemy *apEnemy)
{
    m_setTerrorEnemies.erase(apEnemy);
}

void cLuxPlayer::ClearTerrorEnemies()
{
    m_setTerrorEnemies.clear();
}

void cLuxPlayer::StopTerrorSound()
{
    if(mpTerrorSound && gpBase->mpEngine->GetSound()->GetSoundHandler()->IsValid(mpTerrorSound, mlTerrorSoundID))
    {
        mpTerrorSound->Stop();
        mpTerrorSound = NULL;
        mlTerrorSoundID = -1;
    }
}

//-----------------------------------------------------------------------

void cLuxPlayer::SetFocusText(const tWString &asText)
{
    if(msFocusText == asText)
    {
        return;
    }

    msLastFocusText = msFocusText;
    msFocusText = asText;
}

//-----------------------------------------------------------------------

void cLuxPlayer::AddCoins(int alX)
{
    mlCoins += alX;
}

//-----------------------------------------------------------------------

void cLuxPlayer::SetCurrentHandObjectDrawn(bool abX)
{
    cLuxInventory_Item *pItem = gpBase->mpInventory->GetEquippedHandItem();
    if(pItem == NULL)
    {
        return;
    }

    ////////////////
    // Draw
    if(abX)
    {
        mpHands->SetActiveHandObject(pItem->GetSubType());
    }
    ////////////////
    // Holster
    else
    {
        mpHands->SetActiveHandObject("");
    }
}

//-----------------------------------------------------------------------

void cLuxPlayer::FadeFOVMulTo(float afX, float afSpeed)
{
    mfFOVMulGoal = afX;
    mfFOVMulSpeed = afSpeed;
}

void cLuxPlayer::FadeAspectMulTo(float afX, float afSpeed)
{
    mfAspectMulGoal = afX;
    mfAspectMulSpeed = afSpeed;
}

void cLuxPlayer::FadeRollTo(float afX, float afSpeedMul, float afMaxSpeed)
{
    mfRollGoal = afX;
    mfRollSpeedMul = afSpeedMul;
    mfRollMaxSpeed = afMaxSpeed;
}

void cLuxPlayer::FadePitchTo(float afX, float afSpeedMul, float afMaxSpeed)
{
    float fPitchLimitMin = mpCamera->GetPitchMinLimit();
    float fPitchLimitMax = mpCamera->GetPitchMaxLimit();

    if(fPitchLimitMin!=0 || fPitchLimitMax!=0)
    {
        if(afX > fPitchLimitMax)
        {
            afX = fPitchLimitMax;
        }
        if(afX < fPitchLimitMin)
        {
            afX = fPitchLimitMin;
        }
    }

    mfPitchGoal = afX;
    mfPitchSpeedMul = afSpeedMul;
    mfPitchMaxSpeed = afMaxSpeed;
    mbFadingPitch = true;
}

void cLuxPlayer::FadeLeanRollTo(float afX, float afSpeedMul, float afMaxSpeed)
{
    mfLeanRollGoal = afX;
    mfLeanRollSpeedMul = afSpeedMul;
    mfLeanRollMaxSpeed = afMaxSpeed;
}

void cLuxPlayer::SetLeanRoll(float afX)
{
    mfLeanRoll = afX;
    mfLeanRollGoal = afX;
    mpCamera->SetRoll(mfRoll + mfLeanRoll);
}

void cLuxPlayer::SetRoll(float afX)
{
    mfRoll = afX;
    mfRollGoal = afX;

}

//-----------------------------------------------------------------------

eLuxFocusIconStyle cLuxPlayer::StringToFocusIconStyle(const tString& asX)
{
    tString sLowCase = cString::ToLowerCase(asX);

    if(sLowCase == "default")
    {
        return eLuxFocusIconStyle_Default;
    }
    else if(sLowCase == "simple")
    {
        return eLuxFocusIconStyle_Simple;
    }
    else
    {
        Log("Error converting string to FocusIconStyle : '%s'\n", asX.c_str());
    }

    return eLuxFocusIconStyle_Default;
}

tString cLuxPlayer::FocusIconStyleToString(eLuxFocusIconStyle aX)
{
    if(aX == eLuxFocusIconStyle_Default)
    {
        return "Default";
    }
    else if(aX == eLuxFocusIconStyle_Simple)
    {
        return "Simple";
    }

    return "Default";
}

//-----------------------------------------------------------------------

eLuxHandOrientation cLuxPlayer::StringToHandOrientation(const tString& asX)
{
    tString sLowCase = cString::ToLowerCase(asX);

    if(sLowCase == "left")
    {
        return eLuxHandOrientation_Left;
    }
    else if(sLowCase == "right")
    {
        return eLuxHandOrientation_Right;
    }
    else
    {
        Log("Error converting string to HandOrientation : '%s'\n", asX.c_str());
    }

    return eLuxHandOrientation_Left;
}

tString cLuxPlayer::HandOrientationToString(eLuxHandOrientation aX)
{
    if(aX == eLuxHandOrientation_Left)
    {
        return "Left";
    }
    else if(aX == eLuxHandOrientation_Right)
    {
        return "Right";
    }

    return "Left";
}

//-----------------------------------------------------------------------

void cLuxPlayer::SetMovementStyle(eLuxMovementStyle aX)
{
    if(aX < 0 || aX >= eLuxMovementStyle_LastEnum)
    {
        aX = eLuxMovementStyle_Amnesia;
    }

    mMovementStyle = aX;

    if(mpHands)
    {
        mpHands->OnMovementStyleChanged();
    }
}

eLuxMovementStyle cLuxPlayer::StringToMovementStyle(const tString& asX)
{
    tString sLowCase = cString::ToLowerCase(asX);

    if(sLowCase == "amnesia")
    {
        return eLuxMovementStyle_Amnesia;
    }
    else if(sLowCase == "penumbra")
    {
        return eLuxMovementStyle_Penumbra;
    }
    else
    {
        Log("Error converting string to MovementStyle : '%s'\n", asX.c_str());
    }

    return eLuxMovementStyle_Amnesia;
}

tString cLuxPlayer::MovementStyleToString(eLuxMovementStyle aX)
{
    if(aX == eLuxMovementStyle_Penumbra)
    {
        return "Penumbra";
    }

    return "Amnesia";
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// Free cam
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

void cLuxPlayer::SetFreeCamActive(bool abX)
{
    mbFreeCameraActive = abX;

    if (abX)
    {
        mpCharBody->SetCamera(NULL);
    }
    else
    {
        mpCharBody->SetCamera(mpCamera);
    }
}

//-----------------------------------------------------------------------

void cLuxPlayer::SetFreeCamSpeed(float afSpeed)
{
    mfFreeCameraSpeed = afSpeed;
}

//-----------------------------------------------------------------------

void cLuxPlayer::AttachCameraToEntity(const tString& asEntity)
{
    if(asEntity == "")
    {
        DetachCamera();
        return;
    }

    cLuxMap *pMap = gpBase->mpMapHandler->GetCurrentMap();
    if(pMap == NULL || pMap->GetEntityByName(asEntity) == NULL)
    {
        Error("Can't attach the camera to entity '%s', it does not exist!\n", asEntity.c_str());
        return;
    }

    //Remember the player's view the first time only (attaching to another
    //entity while attached keeps the original view to go back to)
    if(msCameraAttachedEntity == "")
    {
        mvCameraDetachedAngles = cVector3f(mpCamera->GetPitch(), mpCamera->GetYaw(), mpCamera->GetRoll());
    }

    msCameraAttachedEntity = asEntity;

    //Stop the character body from moving the camera, like the free camera
    if(mpCharBody)
    {
        mpCharBody->SetCamera(NULL);
    }

    UpdateCameraAttached();
}

void cLuxPlayer::DetachCamera()
{
    if(msCameraAttachedEntity == "")
    {
        return;
    }
    msCameraAttachedEntity = "";

    mpCamera->SetPitch(mvCameraDetachedAngles.x);
    mpCamera->SetYaw(mvCameraDetachedAngles.y);
    mpCamera->SetRoll(mvCameraDetachedAngles.z);

    if(mpCharBody && mbFreeCameraActive == false)
    {
        mpCharBody->SetCamera(mpCamera);
        mpCharBody->SetYaw(mvCameraDetachedAngles.y);
    }
}

//-----------------------------------------------------------------------

void cLuxPlayer::UpdateCameraAttached()
{
    cLuxMap *pMap = gpBase->mpMapHandler->GetCurrentMap();
    iLuxEntity *pEntity = pMap ? pMap->GetEntityByName(msCameraAttachedEntity) : NULL;

    /////////////////////////
    // Get the entity's transform: main body, else its mesh
    cMatrixf mtxEntity;
    if(pEntity && pEntity->GetBodyNum() > 0 && pEntity->GetBody(0))
    {
        mtxEntity = pEntity->GetBody(0)->GetWorldMatrix();
    }
    else if(pEntity && pEntity->GetMeshEntity())
    {
        mtxEntity = pEntity->GetMeshEntity()->GetWorldMatrix();
    }
    else
    {
        //Remodded warned every update and kept the camera where it was
        Warning("Camera attached to entity '%s', which is gone or has no body or mesh. Detaching it.\n", msCameraAttachedEntity.c_str());
        DetachCamera();
        return;
    }

    /////////////////////////
    // Camera angles that give the entity's rotation. The camera looks down
    // its -Z axis with +Y up, its rotation being RotY(yaw)*RotX(pitch)*RotZ(roll).
    // (Remodded swapped pitch and roll; for entities only turned around Y
    // the result is the same.)
    cVector3f vZ(mtxEntity.m[0][2], mtxEntity.m[1][2], mtxEntity.m[2][2]);
    vZ.Normalize();

    float fPitch = asin(cMath::Clamp(-vZ.y, -1.0f, 1.0f));
    float fYaw = atan2(vZ.x, vZ.z);
    float fRoll = atan2(mtxEntity.m[1][0], mtxEntity.m[1][1]);

    mpCamera->SetPosition(mtxEntity.GetTranslation());
    mpCamera->SetPitch(fPitch);
    mpCamera->SetYaw(fYaw);
    mpCamera->SetRoll(fRoll);
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PRIVATE METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

bool cLuxPlayer::CanDrawCrossHair()
{
    if(gpBase->mpMessageHandler->IsPauseMessageActive())
    {
        return false;
    }
    if(mbScriptShowFocusIconAndCrossHair == false)
    {
        return false;
    }
    if(mbShowCrossHair == false && mState != eLuxPlayerState_UseItem)
    {
        if(mpEntityInFocus)
        {
            if(mpEntityInFocus->CanInteract(mpBodyInFocus) &&
                    mpEntityInFocus->GetInteractionDisabled() == false &&
                    mfCurrentFocusDistance <= mpEntityInFocus->GetMaxFocusDistance())
            {
                return true;
            }
            else
            {
                return false;
            }
        }
        else
        {
            return false;
        }
    }
    return true;
}

//-----------------------------------------------------------------------

void cLuxPlayer::DrawHud(double adFrameTime)
{
    cVector2f vSetSize = gpBase->mvHudVirtualCenterSize;

    /////////////////////////////////////////
    // Cross hair
    if(CanDrawCrossHair())
    {
        cGuiGfxElement *pCrossGfx = mvStates[mState]->GetCrosshair();
        if(pCrossGfx)
        {
            cVector2f vGfxSize = pCrossGfx->GetImageSize();
            cVector2f vPos = (vSetSize - vGfxSize) / 2.0f;
            cVector3f vFinalPos = cVector3f(vPos.x, vPos.y, 1);

            if(mvStates[mState]->OnDrawCrossHair(pCrossGfx, vFinalPos, vGfxSize))
            {
                //Log("Drawcrosshair: %p\n", pCrossGfx);
                gpBase->mpGameHudSet->DrawGfx(pCrossGfx, vFinalPos, vGfxSize, cColor(1, 1));
            }
        }
    }

    /////////////////////////////////////////
    // Focus text
    float fFocusTextY = 450;
    if(msFocusText != _W(""))
    {
        tWStringVec vRows;
        mpFocusFont->GetWordWrapRows(500, 22, 22, msFocusText, &vRows);

        for(size_t i = 0; i < vRows.size(); ++i)
        {
            gpBase->mpGameHudSet->DrawFont(vRows[i], mpFocusFont, cVector3f(400, fFocusTextY + i * 24, 1), 22, cColor(1, mfFocusTextAlpha.Get()), eFontAlign_Center);
        }
    }
    else if(mfFocusTextAlpha.Get() > 0)
    {
        tWStringVec vRows;
        mpFocusFont->GetWordWrapRows(500, 22, 22, msLastFocusText, &vRows);

        for(size_t i = 0; i < vRows.size(); ++i)
        {
            gpBase->mpGameHudSet->DrawFont(vRows[i], mpFocusFont, cVector3f(400, fFocusTextY + i * 24, 1), 22, cColor(1, mfFocusTextAlpha.Get()), eFontAlign_Center);
        }
    }
}

//-----------------------------------------------------------------------

void cLuxPlayer::RunHelperMessage(eUpdateableMessage aMessage, double adX)
{
    for(size_t i = 0; i < mvHelpers.size(); ++i)
    {
        iLuxPlayerHelper *pHelper = mvHelpers[i];
        pHelper->RunMessage(aMessage, adX);
    }
}

//-----------------------------------------------------------------------

void cLuxPlayer::RunHelperLuxMessage(eLuxUpdateableMessage aMessage, void *apData)
{
    for(size_t i = 0; i < mvHelpers.size(); ++i)
    {
        iLuxPlayerHelper *pHelper = mvHelpers[i];
        pHelper->LuxRunMessage(aMessage, apData);
    }
}

//-----------------------------------------------------------------------

void cLuxPlayer::UpdateHeadPosAdd(double adFixedDelta)
{
    cVector3f vAdd = mvCameraPosAdd;

    /////////////////////////
    // Iterate different head offsets and add
    for(size_t i = 0; i < mvHeadPosAdds.size(); ++i)
    {
        cLuxHeadPosAdd *pPosAdd = &mvHeadPosAdds[i];

        /////////////////////
        // Movement
        if(pPosAdd->mbMoving)
        {
            cVector3f vDir = pPosAdd->mvMoveGoal - pPosAdd->mvAdd;
            float fDist = vDir.Length();

            //If close enough to goal, slow down.
            float fSpeed = pPosAdd->mfMoveSpeed;
            if(fDist < pPosAdd->mfMoveSlowDownDist)
            {
                fSpeed *= fDist / pPosAdd->mfMoveSlowDownDist;
            }

            //Snap to the goal instead of going past it. Moves without a slow down
            //distance (Penumbra movement style) would otherwise shake around the goal.
            float fStep = fSpeed * (float)adFixedDelta;
            if(fDist < 0.001f || fStep >= fDist)
            {
                pPosAdd->mbMoving = false;
                pPosAdd->mvAdd = pPosAdd->mvMoveGoal;
            }
            else
            {
                pPosAdd->mvAdd += (vDir / fDist) * fStep;
            }
        }

        vAdd += pPosAdd->mvAdd;
    }
    mvHeadPosAddSum = vAdd - mvCameraPosAdd;


    mpCharBody->SetCameraPosAdd(vAdd);
}

//-----------------------------------------------------------------------

void cLuxPlayer::UpdateCamera(double adFixedDelta)
{
    if(msCameraAttachedEntity != "")
    {
        UpdateCameraAttached();
        return;
    }

    if (mbFreeCameraActive)
    {
        return;
    }


    ////////////////
    // FOV
    if(mfFOVMul != mfFOVMulGoal)
    {
        float fSpeed = (mfFOVMulGoal - mfFOVMul) * mfFOVMulSpeed;
        mfFOVMul += (float)adFixedDelta * fSpeed;

        if(cMath::Abs(mfFOVMulGoal - mfFOVMul) < 0.0f)
        {
            mfFOVMul = mfFOVMulGoal;
        }

        mpCamera->SetFOV(mfFOV * mfFOVMul);
    }

    ////////////////
    // Aspect
    if(mfAspectMul != mfAspectMulGoal)
    {
        float fSpeed = (mfAspectMulGoal - mfAspectMul) * mfAspectMulSpeed;
        mfAspectMul += (float)adFixedDelta * fSpeed;

        if(cMath::Abs(mfAspectMulGoal - mfAspectMul) < 0.0f)
        {
            mfAspectMul = mfAspectMulGoal;
        }

        mpCamera->SetAspect(mfAspect * mfAspectMul);
    }

    bool bUpdatedRoll = false;
    ////////////////
    // Roll
    if(mfRoll != mfRollGoal)
    {
        float fSpeed = (mfRollGoal - mfRoll) * mfRollSpeedMul;
        if(fSpeed > mfRollMaxSpeed)
        {
            fSpeed = mfRollMaxSpeed;
        }
        if(fSpeed < -mfRollMaxSpeed)
        {
            fSpeed = -mfRollMaxSpeed;
        }

        mfRoll += (float)adFixedDelta * fSpeed;

        if(cMath::Abs(mfRollGoal - mfRoll) < 0.0f)
        {
            mfRoll = mfRollGoal;
        }

        bUpdatedRoll = true;
    }

    ////////////////
    // Pitch
    if(mbFadingPitch)
    {
        //Must end once it is close enough, or it keeps pulling the view back to the goal forever.
        float fSpeed = (mfPitchGoal - mpCamera->GetPitch()) * mfPitchSpeedMul;
        if(fSpeed > mfPitchMaxSpeed)
        {
            fSpeed = mfPitchMaxSpeed;
        }
        if(fSpeed < -mfPitchMaxSpeed)
        {
            fSpeed = -mfPitchMaxSpeed;
        }

        mpCamera->SetPitch(mpCamera->GetPitch() + (float)adFixedDelta * fSpeed );

        if(cMath::Abs(mfPitchGoal - mpCamera->GetPitch()) < 0.004f)
        {
            mpCamera->SetPitch(mfPitchGoal);
            mbFadingPitch = false;
        }
    }

    ////////////////
    // Lean Roll
    if(mfLeanRoll != mfLeanRollGoal)
    {
        float fSpeed = (mfLeanRollGoal - mfLeanRoll) * mfLeanRollSpeedMul;
        if(fSpeed > mfLeanRollMaxSpeed)
        {
            fSpeed = mfLeanRollMaxSpeed;
        }
        if(fSpeed < -mfLeanRollMaxSpeed)
        {
            fSpeed = -mfLeanRollMaxSpeed;
        }

        mfLeanRoll += (float)adFixedDelta * fSpeed;

        if(cMath::Abs(mfLeanRollGoal - mfLeanRoll) < 0.0f)
        {
            mfLeanRoll = mfLeanRollGoal;
        }

        bUpdatedRoll = true;
    }

    if(bUpdatedRoll)
    {
        mpCamera->SetRoll(mfRoll + mfLeanRoll);
    }

    ////////////////
    // Cam pos
    if(mvCamAnimPos != mvCamAnimPosGoal)
    {
        cVector3f vDir = mvCamAnimPosGoal - mvCamAnimPos;
        float fSpeed = vDir.Length() * mfCamAnimPosSpeedMul;
        if(fSpeed > mfCamAnimPosMaxSpeed)
        {
            fSpeed = mfCamAnimPosMaxSpeed;
        }
        vDir.Normalize();

        mvCamAnimPos += vDir * fSpeed;
    }

}

//-----------------------------------------------------------------------

void cLuxPlayer::UpdateTerror(double adFixedDelta)
{
    if(m_setTerrorEnemies.empty() || IsDead())
    {
        mfTerror -= mfTerrorDecSpeed * (float)adFixedDelta;
        if(mfTerror < 0)
        {
            mfTerror = 0;
        }
    }
    else
    {
        float fSpeed = mpCharBody->GetVelocity(adFixedDelta).Length();

        mfTerror += mfTerrorIncSpeed * (float)adFixedDelta;
        if(mfTerror > 1)
        {
            mfTerror = 1;
        }
    }

    ////////////////////////////
    // Audible terror level
    // mfTerror is also read by the enemy AI (Alert -> Hunt), so muting must
    // never change it. The sound follows its own level instead: it tracks
    // mfTerror while at least one non-muted enemy is after the player, and
    // fades out otherwise. With nothing muted it is always equal to mfTerror.
    bool bAudibleEnemy = false;
    if(IsDead() == false)
    {
        for(tLuxEnemySetIt it = m_setTerrorEnemies.begin(); it != m_setTerrorEnemies.end(); ++it)
        {
            iLuxEnemy *pEnemy = *it;
            if(pEnemy->GetTerrorSoundMuted() == false)
            {
                bAudibleEnemy = true;
                break;
            }
        }
    }

    if(bAudibleEnemy)
    {
        mfTerrorSoundLevel = mfTerror;
    }
    else
    {
        mfTerrorSoundLevel -= mfTerrorDecSpeed * (float)adFixedDelta;
        if(mfTerrorSoundLevel > mfTerror)
        {
            mfTerrorSoundLevel = mfTerror;
        }
        if(mfTerrorSoundLevel < 0)
        {
            mfTerrorSoundLevel = 0;
        }
    }

    cSoundHandler *pSoundHandler = gpBase->mpEngine->GetSound()->GetSoundHandler();

    if(gpBase->mpGlobalDataHandler->GetTerrorSoundEnabled() == false || mbTerrorSoundMuted)
    {
        if(mpTerrorSound && pSoundHandler->IsValid(mpTerrorSound, mlTerrorSoundID))
        {
            mpTerrorSound->GetChannel()->Stop();
        }
        mpTerrorSound = NULL;
        mlTerrorSoundID = -1;
        return;
    }

    if(mfTerrorSoundLevel > 0)
    {
        if(mpTerrorSound == NULL)
        {
            mpTerrorSound = pSoundHandler->PlayGui(msTerrorSound, true, 1.0f);
            if(mpTerrorSound)
            {
                mpTerrorSound->SetVolumeMul(0.0f);
                mlTerrorSoundID = mpTerrorSound->GetId();
            }
        }
    }
    if(mpTerrorSound && pSoundHandler->IsValid(mpTerrorSound, mlTerrorSoundID))
    {
        mpTerrorSound->SetVolumeMul(mfTerrorSoundLevel);
        if(mfTerrorSoundLevel <= 0)
        {
            mpTerrorSound->GetChannel()->Stop();
            mpTerrorSound = NULL;
            mlTerrorSoundID = -1;
        }
    }
}

//-----------------------------------------------------------------------

void cLuxPlayer::SpinHead(float afSpeed)
{
    mvHeadSpinSpeed = cVector2f(cMath::RandRectf(-1, 1), cMath::RandRectf(0, 0.5f));
    if(mvHeadSpinSpeed.x == 0 && mvHeadSpinSpeed.y == 0)
    {
        mvHeadSpinSpeed.x = 1;
    }
    else
    {
        mvHeadSpinSpeed.Normalize();
    }

    mvHeadSpinSpeed *= afSpeed;

}

//-----------------------------------------------------------------------

void cLuxPlayer::UpdateHeadSpin(double adFixedDelta)
{
    if(mvHeadSpinSpeed == 0)
    {
        return;
    }

    mpCamera->AddPitch(mvHeadSpinSpeed.y * (float)adFixedDelta);
    mpCamera->AddYaw(mvHeadSpinSpeed.x * (float)adFixedDelta);
    mpCharBody->SetYaw(mpCamera->GetYaw());

    float fLength = mvHeadSpinSpeed.Length();
    cVector2f vDir = mvHeadSpinSpeed;
    vDir.Normalize();

    fLength -= (float)adFixedDelta * mfHeadSpinDeacc;
    if(fLength < 0)
    {
        fLength = 0;
    }
    mvHeadSpinSpeed = vDir * fLength;
}

//-----------------------------------------------------------------------

void cLuxPlayer::UpdateFocusText(double adFixedDelta)
{
    if(    gpBase->mpMessageHandler->IsPauseMessageActive() ||
            //gpBase->mpMessageHandler->IsMessageActive() || <- this interfeere with signs and stuff so not a good thing to have!
            msFocusText == _W(""))
    {
        mfFocusTextAlpha -= (float)adFixedDelta * 2.0f;
        if(mfFocusTextAlpha < 0.0f)
        {
            mfFocusTextAlpha = 0;
        }
    }
    else
    {
        mfFocusTextAlpha += (float)adFixedDelta * 2.0f;
        if(mfFocusTextAlpha > 1.0f)
        {
            mfFocusTextAlpha = 1;
        }
    }
}

//-----------------------------------------------------------------------

void cLuxPlayer::UpdateAvgSpeed(double adFixedDelta)
{
    float fSpeed = mpCharBody->GetVelocity(adFixedDelta).Length();
    mlstPrevSpeeds.push_back(fSpeed);
    int lMaxPrevSpeeds = mlMaxPrevSpeeds > 0 ? mlMaxPrevSpeeds : 1;
    while((int)mlstPrevSpeeds.size() > lMaxPrevSpeeds)
    {
        mlstPrevSpeeds.pop_front();
    }

    mfAvgSpeed = 0;
    std::list<float>::iterator it = mlstPrevSpeeds.begin();
    for(; it != mlstPrevSpeeds.end(); ++it)
    {
        mfAvgSpeed += *it;
    }
    mfAvgSpeed /= (float)mlstPrevSpeeds.size();
}

//-----------------------------------------------------------------------

void cLuxPlayer::UpdateAvgMoveDir(double adFixedDelta)
{
    mfAddMoveDirCount += (float)adFixedDelta;
    if(mfAddMoveDirCount<0.25f)
    {
        return;
    }
    mfAddMoveDirCount =0;

    ///////////////////////////////
    // Add new dir
    mlstPrevMoveDirs.push_back(mpCharBody->GetForward());
    if(mlstPrevMoveDirs.size()>12)
    {
        mlstPrevMoveDirs.pop_front();
    }

    ////////////////////////////////////
    //Calculate the average walking direction
    tVector3fListIt firstIt = mlstPrevMoveDirs.begin();

    mvAvgMoveDir2D =0;
    float fTotalCount=0;
    for(; firstIt != mlstPrevMoveDirs.end(); ++firstIt)
    {
        cVector3f vDir = *firstIt;
        vDir.y=0;
        vDir.Normalize();

        mvAvgMoveDir2D += vDir;
        fTotalCount++;
    }
    mvAvgMoveDir2D = mvAvgMoveDir2D / fTotalCount;
    mvAvgMoveDir2D.Normalize();
}

//-----------------------------------------------------------------------

void cLuxPlayer::CreateCharacterBody(iPhysicsWorld *apPhysicsWorld)
{
    mpCharBody = apPhysicsWorld->CreateCharacterBody("Player", mvBodySize);

    //TODO: Use config here.
    mpCharBody->SetCustomGravity(    gpBase->mpGameCfg->GetVector3f("Player_Body", "GravityForce", 0) );
    mpCharBody->SetCustomGravityActive(true);
    mpCharBody->SetMass(mfDefaultMass);

    mpCharBody->SetAccurateClimbing(    gpBase->mpGameCfg->GetBool("Player_Body", "AccurateClimbing", false) );
    mpCharBody->SetMaxNoSlideSlopeAngle(cMath::ToRad(gpBase->mpGameCfg->GetFloat("Player_Body", "MaxNoSlideSlopeAngle", 0) ) );
    mpCharBody->SetMaxPushMass(            gpBase->mpGameCfg->GetFloat("Player_Body", "MaxPushMass", 0) );
    mpCharBody->SetPushForce(            gpBase->mpGameCfg->GetFloat("Player_Body", "PushForce", 0) );
    mpCharBody->SetCharacterMaxPushMass(gpBase->mpGameCfg->GetFloat("Player_Body", "CharacterMaxPushMass", 0) );
    mpCharBody->SetCharacterPushForce(    gpBase->mpGameCfg->GetFloat("Player_Body", "CharacterPushForce", 0) );
    mpCharBody->SetMaxStepSize(            gpBase->mpGameCfg->GetFloat("Player_Body", "MaxStepSize", 0) );
    mpCharBody->SetMaxStepSizeInAir(    gpBase->mpGameCfg->GetFloat("Player_Body", "MaxStepSizeInAir", 0) );
    mpCharBody->SetStepClimbSpeed(        gpBase->mpGameCfg->GetFloat("Player_Body", "StepClimbSpeed", 0) );

    mpCharBody->SetCamera(mpCamera);
    mpCharBody->SetCameraPosAdd(mvCameraPosAdd);
    mpCharBody->SetCameraSmoothPosNum(    gpBase->mpGameCfg->GetInt("Player_Body", "CameraSmoothPosNum", 0) );

    //Create crouch extra
    mpCharBody->AddExtraSize(mvBodyCrouchSize);

    //temp placement!
    mpCharBody->SetFeetPosition(cVector3f(8.5f, 5.2f, 9.25f));
    mpCharBody->Update(0.001f);

    //mpCharBody->SetActive(false);
}

//-----------------------------------------------------------------------

void cLuxPlayer::ReleasePlayerFromLimbo()
{
    GetHelperDeath()->ReleasePlayerFromLimbo();
}

//-----------------------------------------------------------------------
