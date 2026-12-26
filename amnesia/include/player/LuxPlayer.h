#ifndef LUX_PLAYER_H
#define LUX_PLAYER_H

//----------------------------------------------

#include "LuxBase.h"

//----------------------------------------------

class iLuxMoveState;
class iLuxPlayerState;

class cLuxPlayerLightLevel;
class cLuxPlayerInDarkness;
class cLuxPlayerHudEffect;
class cLuxPlayerLean;
class cLuxPlayerDeath;
class cLuxPlayerLantern;
class cLuxPlayerSanity;
class cLuxPlayerInfection;
class cLuxPlayerLookAt;
class cLuxPlayerFlashback;
class cLuxPlayerHurt;
class cLuxPlayerSpawnPS;
class cLuxPlayerCamDirEffects;
class cLuxPlayerInsanityCollapse;
class cLuxPlayerVoiceFlashback;
class cLuxNode_PlayerStart;

class cLuxPlayerHands;

//----------------------------------------------

enum eLuxFocusIconStyle
{
    eLuxFocusIconStyle_Default,
    eLuxFocusIconStyle_Simple,

    eFocusIconStyle_LastEnum
};

//----------------------------------------------

enum eLuxHandOrientation
{
    eLuxHandOrientation_Left,
    eLuxHandOrientation_Right,

    eLuxHandOrientation_LastEnum
};

//----------------------------------------------

// How the player's movement looks: head bob, landing, leaning and drawing or
// holstering hand objects. Purely visual, it never changes speeds or game logic.
enum eLuxMovementStyle
{
    eLuxMovementStyle_Amnesia,
    eLuxMovementStyle_Penumbra,

    eLuxMovementStyle_LastEnum
};

//----------------------------------------------

class cLuxPlayer : public iLuxUpdateable, public iLuxCollideCallbackContainer
{
    friend class cLuxPlayer_SaveData;
    friend class cLuxHelpFuncs;
public:
    cLuxPlayer();
    ~cLuxPlayer();

    ///////////////////
    //Main callbacks
    void LoadFonts();
    void OnStart();
    void Update(double adFixedDelta);
    void PostUpdate(double adFixedDelta);
    void Reset();
    void OnDraw(double adFrameTime);

    void LoadUserConfig();
    void SaveUserConfig();

    void OnMapEnter(cLuxMap *apMap);
    void OnMapLeave(cLuxMap *apMap);

    void CreateWorldEntities(cLuxMap *apMap);
    void DestroyWorldEntities(cLuxMap *apMap);

    void OnEnterContainer(const tString& asOldContainer);
    void OnLeaveContainer(const tString& asNewContainer);

    void RenderSolid(cRendererCallbackFunctions* apFunctions);
    void RenderTrans(cRendererCallbackFunctions* apFunctions);

    ////////////////////
    // Actions
    void GiveDamage(float afAmount, int alStrength, eLuxDamageType aType, bool abSpinHead, bool abLethal);

    void GiveSanityDamage(float afAmount);
    void LowerSanity(float afAmount, bool abUseEffect);

    //Infection, only used by A Machine for Pigs (see cLuxBase::IsMFP). Always 0 in other games.
    void GiveInfectionDamage(float afAmount);
    void IncreaseInfection(float afAmount, bool abUseEffect);

    void Move(eCharDir aDir, float afMul);
    void AddYaw(float afAmount, bool abFrameInput = false);
    void AddPitch(float afAmount, bool abFrameInput = false);
    void SetLean(float afMul);
    void AddLean(float afAdd);

    void Scroll(float afAmount);

    void DoAction(eLuxPlayerAction aAction, bool abPressed);

    void Run(bool abPressed);
    void Jump(bool abPressed);
    void Crouch(bool abPressed);

    void ChangeState(eLuxPlayerState aState);
    eLuxPlayerState GetCurrentState()
    {
        return mState;
    }
    iLuxPlayerState *GetStateData(eLuxPlayerState aState)
    {
        return mvStates[aState];
    }
    iLuxPlayerState *GetCurrentStateData()
    {
        return mvStates[mState];
    }

    void ChangeMoveState(eLuxMoveState aState);
    eLuxMoveState GetCurrentMoveState()
    {
        return mMoveState;
    }
    iLuxMoveState *GetMoveStateData(eLuxMoveState aState)
    {
        return mvMoveStates[aState];
    }
    iLuxMoveState *GetCurrentMoveStateData()
    {
        return mvMoveStates[mMoveState];
    }

    void MoveHeadPosAdd(eLuxHeadPosAdd aType, const cVector3f& avGoal, float afSpeed, float afSlowdownDist);

    void PlaceAtStartNode(cLuxNode_PlayerStart *apNode);

    ////////////////////
    // Data
    cCamera *GetCamera()
    {
        return mpCamera;
    }
    iCharacterBody *GetCharacterBody()
    {
        return mpCharBody;
    }

    ////////////////////
    // Variables Properties
    void SetHeadPosAdd(eLuxHeadPosAdd aType, const cVector3f& avVector);
    // Cancels a MoveHeadPosAdd, so SetHeadPosAdd values are kept.
    void StopHeadPosAddMove(eLuxHeadPosAdd aType);
    const cVector3f &GetHeadPosAdd(eLuxHeadPosAdd aType);
    const cVector3f &GetHeadPosAddSum()
    {
        return mvHeadPosAddSum;
    }

    ////////////////////
    // Properties
    void SetActive(bool abX);
    bool IsActive()
    {
        return mbActive;
    }

    void SetUsePermaDeath(bool abX)
    {
        mbUsePermaDeath = abX;
    }
    bool UsePermaDeath()
    {
        return mbUsePermaDeath;
    }

    void SetCurrentPermaDeathSound(const tString& asSound)
    {
        msCurrentPermaDeathSound = asSound;
    }
    const tString &GetCurrentPermaDeathSound()
    {
        return msCurrentPermaDeathSound;
    }

    void SetHealth(float afX);
    void SetSanity(float afX);
    void SetInfection(float afX, bool abShowEffect = true);
    void SetInfectionLevel(int alLevel);
    void SetLampOil(float afX);

    void AddHealth(float afX);
    void AddSanity(float afX, bool abShowEffect = true);
    void AddInfection(float afX);
    void AddLampOil(float afX);

    float GetHealth()
    {
        return mfHealth;
    }
    float GetSanity()
    {
        return mfSanity;
    }
    float GetInfection()
    {
        return mfInfection;
    }
    int GetInfectionLevel();
    bool IsAtMaxInfectionLevel();
    /**
     * The sanity of the player, or how healthy the mind is (100 - infection) in A Machine for
     * Pigs. For effects that both games have, but that depend on infection there.
     */
    float GetSanityOrInfection();

    bool CanRun();

    void SetUsesDragFootsteps(bool abX)
    {
        mbUsesDragFootsteps = abX;
    }
    bool UsesDragFootsteps()
    {
        return mbUsesDragFootsteps;
    }
    float GetLampOil()
    {
        return mfLampOil;
    }

    float GetTerror()
    {
        return mfTerror;
    }

    void SetTerror(float afX)
    {
        mfTerror = afX;
    }
    void AddTerrorEnemy(iLuxEnemy *apEnemy);
    void RemoveTerrorEnemy(iLuxEnemy *apEnemy);
    void ClearTerrorEnemies();
    void StopTerrorSound();

    int GetBodyNum()
    {
        return 1;
    }
    iPhysicsBody *GetBody(int alIdx)
    {
        return mpCharBody->GetCurrentBody();
    };

    bool IsInWater()
    {
        return mbIsInWater;
    }
    void SetIsInWater(bool abX)
    {
        mbIsInWater = abX;
    }
    void SetWaterStepSound(const tString& asStepSound)
    {
        msWaterStepSound = asStepSound;
    }
    const tString &GetWaterStepSound()
    {
        return msWaterStepSound;
    }
    void SetWaterSpeedMul(float afX)
    {
        mfWaterSpeedMul = afX;
    }
    float GetWaterSpeedMul()
    {
        return mfWaterSpeedMul;
    }

    void SetLookSpeedMul(float afX)
    {
        mfLookSpeedMul = afX;
    }
    float GetLookSpeedMul()
    {
        return mfLookSpeedMul;
    }

    void SetFocusText(const tWString &asText);

    int GetCoins()
    {
        return mlCoins;
    }
    void SetCoins(int alX)
    {
        mlCoins = alX;
    }
    void AddCoins(int alX);

    int GetTinderboxes()
    {
        return mlTinderboxes;
    }
    void SetTinderboxes(int alX)
    {
        mlTinderboxes = alX;
    }
    void AddTinderboxes(int alX)
    {
        mlTinderboxes += alX;
    }

    bool IsDead()
    {
        return mfHealth <= 0;
    }

    float GetDefaultMass()
    {
        return mfDefaultMass;
    }

    const cVector3f &GetCameraPosAdd()
    {
        return mvCameraPosAdd;
    }

    const cVector3f &GetBodySize()
    {
        return mvBodySize;
    }
    const cVector3f &GetBodyCrouchSize()
    {
        return mvBodyCrouchSize;
    }

    bool GetPressedMove()
    {
        return mbPressedMove;
    }
    bool IsPressingRun()
    {
        return mbPressingRun;
    }
    bool IsPressingJump()
    {
        return mbPressingJump;
    }

    void SetJumpDisabled(bool abX)
    {
        mbJumpDisabled = abX;
    }
    bool GetJumpDisabled()
    {
        return mbJumpDisabled;
    }

    void SetCrouchDisabled(bool abX)
    {
        mbCrouchDisabled = abX;
    }
    bool GetCrouchDisabled()
    {
        return mbCrouchDisabled;
    }

    void SetGlobalSanityDrainDisabled(bool abX)
    {
        mbGlobalSanityDrainDisabled = abX;
    }

    void SetTerrorSoundMuted(bool abX)
    {
        mbTerrorSoundMuted = abX;
    }
    bool GetTerrorSoundMuted()
    {
        return mbTerrorSoundMuted;
    }
    bool GetGlobalSanityDrainDisabled()
    {
        return mbGlobalSanityDrainDisabled;
    }

    void SetSanityDrainDisabled(bool abX)
    {
        mbSanityDrainDisabled = abX;
    }
    bool GetSanityDrainDisabled()
    {
        return mbSanityDrainDisabled;
    }

    float GetInteractionMoveSpeedMul()
    {
        return mfInteractionMoveSpeedMul;
    }
    void SetInteractionMoveSpeedMul(float afX)
    {
        mfInteractionMoveSpeedMul = afX;
    }

    void SetEventMoveSpeedMul(float afX)
    {
        mfEventMoveSpeedMul = afX;
    }
    void SetEventRunSpeedMul(float afX)
    {
        mfEventRunSpeedMul = afX;
    }
    float GetEventMoveSpeedMul()
    {
        return mfEventMoveSpeedMul;
    }
    float GetEventRunSpeedMul()
    {
        return mfEventRunSpeedMul;
    }

    void SetScriptMoveSpeedMul(float afX)
    {
        mfScriptMoveSpeedMul = afX;
    }
    void SetScriptRunSpeedMul(float afX)
    {
        mfScriptRunSpeedMul = afX;
    }
    float GetScriptMoveSpeedMul()
    {
        return mfScriptMoveSpeedMul;
    }
    float GetScriptRunSpeedMul()
    {
        return mfScriptRunSpeedMul;
    }

    void SetHurtMoveSpeedMul(float afX)
    {
        mfHurtMoveSpeedMul = afX;
    }
    float GetHurtMoveSpeedMul()
    {
        return mfHurtMoveSpeedMul;
    }

    void SetInsanityCollapseSpeedMul(float afX)
    {
        mfInsanityCollapseSpeedMul = afX;
    }
    float GetInsanityCollapseSpeedMul()
    {
        return mfInsanityCollapseSpeedMul;
    }

    void SetScriptJumpForceMul(float afX)
    {
        mfScriptJumpForceMul = afX;
    }
    float GetScriptJumpForceMul()
    {
        return mfScriptJumpForceMul;
    }

    void SetCurrentFocusDistance(float afX)
    {
        mfCurrentFocusDistance = afX;
    }

    void SetEntityInFocus(iLuxEntity *apEntity)
    {
        mpEntityInFocus = apEntity;
    }
    iLuxEntity *GetEntityInFocus()
    {
        return mpEntityInFocus;
    }


    void SetBodyInFocus(iPhysicsBody *apBody)
    {
        mpBodyInFocus = apBody;
    }
    iPhysicsBody *GetBodyInFocus()
    {
        return mpBodyInFocus;
    }

    void SetScriptShowFocusIconAndCrossHair(bool abX)
    {
        mbScriptShowFocusIconAndCrossHair = abX;
    }

    void SetCurrentHandObjectDrawn(bool abX);

    float GetAvgSpeed()
    {
        return mfAvgSpeed;
    }

    const cVector3f& GetAvgMoveDir2D()
    {
        return mvAvgMoveDir2D;
    }

    void FadeFOVMulTo(float afX, float afSpeed);
    void FadeAspectMulTo(float afX, float afSpeed);
    void FadeRollTo(float afX, float afSpeedMul, float afMaxSpeed);
    void FadePitchTo(float afX, float afSpeedMul, float afMaxSpeed);
    void FadeLeanRollTo(float afX, float afSpeedMul, float afMaxSpeed);
    // Sets the lean roll right away, without fading (Penumbra movement style).
    void SetLeanRoll(float afX);
    void SetRoll(float afX);

    bool GetNoFallDamage()
    {
        return mbNoFallDamage;
    }
    void SetNoFallDamage(bool abX)
    {
        mbNoFallDamage = abX;
    }

    bool GetShowCrosshair()
    {
        return mbShowCrossHair;
    }
    void SetShowCrosshair(bool abX)
    {
        mbShowCrossHair = abX;
    }

    eLuxFocusIconStyle GetFocusIconStyle()
    {
        return mFocusIconStyle;
    }
    void SetFocusIconStyle(eLuxFocusIconStyle aX)
    {
        mFocusIconStyle = aX;
    }

    eLuxHandOrientation GetHandOrientation()
    {
        return mHandOrientation;
    }
    void SetHandOrientation(eLuxHandOrientation aX)
    {
        mHandOrientation = aX;
    }

    eLuxMovementStyle GetMovementStyle()
    {
        return mMovementStyle;
    }
    void SetMovementStyle(eLuxMovementStyle aX);

    void SetFOVDegrees(float afDegrees);
    float GetFOVDegrees();

    static const float kfDefaultFOVDegrees;
    static const float kfMinFOVDegrees;
    static const float kfMaxFOVDegrees;

    static eLuxFocusIconStyle StringToFocusIconStyle(const tString& asX);
    static tString FocusIconStyleToString(eLuxFocusIconStyle aX);

    static eLuxHandOrientation StringToHandOrientation(const tString& asX);
    static tString HandOrientationToString(eLuxHandOrientation aX);

    static eLuxMovementStyle StringToMovementStyle(const tString& asX);
    static tString MovementStyleToString(eLuxMovementStyle aX);

    ////////////////////
    // Free cam
    void SetFreeCamActive(bool abX);
    void SetFreeCamSpeed(float afSpeed);

    ////////////////////
    // Camera attached to an entity (Amnesia: Remodded 2.0)
    // The camera takes the position and rotation of the entity's main body
    // (or mesh) every update. The player can't look around meanwhile;
    // detaching gives back the view the player had.
    void AttachCameraToEntity(const tString& asEntity);
    void DetachCamera();
    const tString& GetCameraAttachedEntity()
    {
        return msCameraAttachedEntity;
    }
    // Camera pitch, yaw and roll from before attaching
    const cVector3f& GetCameraDetachedAngles()
    {
        return mvCameraDetachedAngles;
    }

    ////////////////////
    // Helpers
    cLuxPlayerLightLevel *GetHelperLightLevel()
    {
        return mpHelperLightLevel;
    }
    cLuxPlayerInDarkness *GetHelperInDarkness()
    {
        return mpHelperInDarkness;
    }
    cLuxPlayerHudEffect *GetHelperHudEffect()
    {
        return mpHudEffect;
    }
    cLuxPlayerLantern *GetHelperLantern()
    {
        return mpLantern;
    }
    cLuxPlayerSanity *GetHelperSanity()
    {
        return mpSanity;
    }
    cLuxPlayerInfection *GetHelperInfection()
    {
        return mpInfection;
    }
    cLuxPlayerLookAt *GetHelperLookAt()
    {
        return mpLookAt;
    }
    cLuxPlayerDeath *GetHelperDeath()
    {
        return mpDeath;
    }
    cLuxPlayerFlashback *GetHelperFlashback()
    {
        return mpFlashback;
    }
    cLuxPlayerSpawnPS *GetHelperSpawnPS()
    {
        return mpSpawnPS;
    }
    cLuxPlayerCamDirEffects *GetCamDirEffects()
    {
        return mpCamDirEffects;
    }
    cLuxPlayerInsanityCollapse *GetInsanityCollapse()
    {
        return mpInsanityCollapse;
    }
    cLuxPlayerVoiceFlashback* GetHelperVoiceFlashback()
    {
        return mpVoiceFlashback;
    }

    cLuxPlayerHands *GetHands()
    {
        return mpHands;
    }

    void RunHelperMessage(eUpdateableMessage aMessage, double adX);
    void RunHelperLuxMessage(eLuxUpdateableMessage aMessage, void *apData);

    void ReleasePlayerFromLimbo();

    float GetRoll()
    {
        return mfRoll;
    }
    float GetLeanRoll()
    {
        return mfLeanRoll;
    }

private:
    bool CanDrawCrossHair();
    void DrawHud(double adFrameTime);

    void UpdateHeadPosAdd(double adFixedDelta);
    void UpdateCamera(double adFixedDelta);
    void UpdateTerror(double adFixedDelta);
    void UpdateLean(double adFixedDelta);
    void UpdateFocusText(double adFixedDelta);
    void UpdateAvgSpeed(double adFixedDelta);
    void UpdateAvgMoveDir(double adFixedDelta);

    void SpinHead(float afSpeed);
    void UpdateHeadSpin(double adFixedDelta);

    void CreateCharacterBody(iPhysicsWorld *apPhysicsWorld);

    cCamera *mpCamera;
    iCharacterBody *mpCharBody;

    ///////////////////////////////
    // Variables
    bool mbActive;

    bool mbUsePermaDeath;
    tString msCurrentPermaDeathSound;

    bool mbNoFallDamage;

    eLuxPlayerState mState;
    eLuxMoveState mMoveState;

    float mfHealth;
    float mfSanity;
    float mfInfection;
    float mfLampOil;
    float mfTerror;
    int mlCoins;
    int mlTinderboxes;

    bool mbPressedMove;
    bool mbPressingRun;
    bool mbPressingJump;

    bool mbIsInWater;
    tString msWaterStepSound;
    float mfWaterSpeedMul;

    float mfInteractionMoveSpeedMul;

    float mfLookSpeedMul;

    bool mbJumpDisabled;
    bool mbCrouchDisabled;

    bool mbSanityDrainDisabled;
    bool mbGlobalSanityDrainDisabled;

    bool mbTerrorSoundMuted;

    bool mbUsesDragFootsteps;

    float mfEventMoveSpeedMul;
    float mfEventRunSpeedMul;

    float mfScriptMoveSpeedMul;
    float mfScriptRunSpeedMul;

    float mfHurtMoveSpeedMul;

    float mfInsanityCollapseSpeedMul;

    float mfScriptJumpForceMul;

    cVector2f mvHeadSpinSpeed;

    cVector3f mvHeadPosAddSum;

    float mfCurrentFocusDistance;
    iLuxEntity *mpEntityInFocus;
    iPhysicsBody *mpBodyInFocus;

    tLuxEnemySet m_setTerrorEnemies;

    cSoundEntry *mpTerrorSound;
    int mlTerrorSoundID;
    float mfTerrorSoundLevel;

    float mfAspectMul;
    float mfFOVMul;
    float mfAspectMulGoal;
    float mfFOVMulGoal;
    float mfAspectMulSpeed;
    float mfFOVMulSpeed;

    float mfRoll;
    float mfRollGoal;
    float mfRollSpeedMul;
    float mfRollMaxSpeed;

    bool mbFadingPitch;
    float mfPitchGoal;
    float mfPitchSpeedMul;
    float mfPitchMaxSpeed;

    float mfLeanRoll;
    float mfLeanRollGoal;
    float mfLeanRollSpeedMul;
    float mfLeanRollMaxSpeed;

    cVector3f mvCamAnimPos;
    cVector3f mvCamAnimPosGoal;
    float mfCamAnimPosSpeedMul;
    float mfCamAnimPosMaxSpeed;

    tWString msFocusText;
    tWString msLastFocusText;
    cInterpolatedFloat mfFocusTextAlpha;

    bool mbShowCrossHair;
    bool mbScriptShowFocusIconAndCrossHair;

    eLuxFocusIconStyle mFocusIconStyle;
    eLuxHandOrientation mHandOrientation;
    eLuxMovementStyle mMovementStyle;

    std::list<float> mlstPrevSpeeds;
    int mlMaxPrevSpeeds;
    float mfAvgSpeed;

    std::list<cVector3f> mlstPrevMoveDirs;
    cVector3f mvAvgMoveDir2D;
    float mfAddMoveDirCount;

    ///////////////////////////////
    // Data
    cVector3f mvBodySize;
    cVector3f mvBodyCrouchSize;
    cVector3f mvCameraPosAdd;

    float mfHeadSpinDamageSpeed;
    float mfHeadSpinDeacc;

    tString msHeadSpinHitSound;

    float mfDefaultMass;

    float mfAspect;
    float mfFOV;

    float mfTerrorIncSpeed;
    float mfTerrorDecSpeed;

    float mfAutoKillYPos;

    cVector2f mvHeadSpeed;

    tString msTerrorSound;

    iFontData *mpFocusFont;

    std::vector<cLuxHeadPosAdd> mvHeadPosAdds;

    cLuxPlayerLightLevel *mpHelperLightLevel;
    cLuxPlayerInDarkness *mpHelperInDarkness;
    cLuxPlayerLantern *mpLantern;
    cLuxPlayerHudEffect *mpHudEffect;
    cLuxPlayerLean *mpLean;
    cLuxPlayerDeath *mpDeath;
    cLuxPlayerSanity *mpSanity;
    cLuxPlayerInfection *mpInfection;
    cLuxPlayerLookAt *mpLookAt;
    cLuxPlayerFlashback *mpFlashback;
    cLuxPlayerHurt *mpHurt;
    cLuxPlayerSpawnPS *mpSpawnPS;
    cLuxPlayerCamDirEffects *mpCamDirEffects;
    cLuxPlayerInsanityCollapse *mpInsanityCollapse;
    cLuxPlayerVoiceFlashback * mpVoiceFlashback;

    cLuxPlayerHands *mpHands;

    std::vector<iLuxPlayerHelper *> mvHelpers;
    std::vector<iLuxMoveState *> mvMoveStates;
    std::vector<iLuxPlayerState *> mvStates;


    //////////////////////
    // Free camera
    tString msCameraAttachedEntity;
    cVector3f mvCameraDetachedAngles;
    void UpdateCameraAttached();

    bool mbFreeCameraActive;
    float mfFreeCameraSpeed;
};

//----------------------------------------------


#endif // LUX_PLAYER_H
