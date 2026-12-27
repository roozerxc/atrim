#ifndef LUX_MOVE_STATE_NORMAL_H
#define LUX_MOVE_STATE_NORMAL_H

//----------------------------------------------

#include "LuxMoveState.h"

//----------------------------------------------

class cLuxMoveState_Normal;

class cLuxMoveState_Normal_Callback : public iCharacterBodyCallback
{
public:
    cLuxMoveState_Normal_Callback(cLuxMoveState_Normal *apMoveState);

    void OnGravityCollide(iCharacterBody *apCharBody, iPhysicsBody *apBody, cCollideData *apCollideData);
    void OnHitGround(iCharacterBody *apCharBody, const cVector3f &avVel) {}

private:
    cLuxMoveState_Normal *mpMoveState;
};

//----------------------------------------------

enum eLuxFootSound
{
    eLuxFootSound_Step,
    eLuxFootSound_Landing
};

//----------------------------------------------

// Head move limits for one kind of movement in the Penumbra movement style
// (the Movement_Walk/Run/Crouch head move values of Penumbra Overture).
class cLuxPenumbraHeadMoveData
{
public:
    float mfMax;
    float mfMin;
    float mfSpeed;
};

//----------------------------------------------

class cLuxMoveState_Normal : public iLuxMoveState
{
    friend class cLuxMoveState_Normal_Callback;
    friend class cLuxPlayer_SaveData;
public:
    cLuxMoveState_Normal(cLuxPlayer *apPlayer);
    ~cLuxMoveState_Normal();

    void OnMapEnter();

    void OnEnterState(eLuxMoveState aPrevState);
    void OnLeaveState(eLuxMoveState aNewState);

    void OnUpdate(double adFixedDelta);

    bool GetAllowsInteraction();

    bool OnMove(eCharDir aDir, float afMul);
    bool OnAddYaw(float afAmount);
    bool OnAddPitch(float afAmount);

    void OnRun(bool abActive);
    void OnCrouch(bool abActive);
    void OnJump(bool abActive);

    void Jump();

    void OnDraw(double adFrameTime);

    float GetHeadBobCount()
    {
        return mfHeadBobCount;
    }

    bool IsRunning()
    {
        return mbRunning;
    }
    bool IsCrouching()
    {
        return mbCrouching;
    }

    void SetCrouch(bool abActive);
    void ResetJumping();

    float GetMoveSpeedMul();
    float GetRunSpeedMul();

    //The .snt files played by steps and landings on a surface, to load them with the map
    void AddStepSounds(const tString& asStepType, std::set<tString>& a_setFiles);
    void AddFallDamageSounds(std::set<tString>& a_setFiles);

private:
    bool UpdateLedgeCheck(double adFixedDelta);
    void UpdateMovement(double adFixedDelta);
    void UpdateSpeedMultipliers(double adFixedDelta);
    void UpdateJumpAndGroundCheck(double adFixedDelta);
    void UpdateHeadBob(double adFixedDelta);
    float UpdatePenumbraHeadMove(double adFixedDelta, bool abMoving);
    void ResetPenumbraHeadMove();
    void LoadPenumbraHeadMoveData(cLuxPenumbraHeadMoveData &aData, const tString& asPrefix,
                                  float afDefaultMax, float afDefaultMin, float afDefaultSpeed);

    void FootSound(eLuxFootSound aType);

    void FallDamage(float afYSpeed);

    cLuxMoveState_Normal_Callback *mpCallback;

    tString msJumpSound;
    tString msCrouchSound;
    tString msStandSound;

    bool mbWasMoving;

    float mfRunForwardMul;
    float mfRunBackwardMul;
    float mfRunSidewayMul;

    float mfCrouchForwardMul;
    float mfCrouchBackwardMul;
    float mfCrouchSidewayMul;

    float mfInAirForwardMul;
    float mfInAirBackwardMul;
    float mfInAirSidewayMul;

    float mfDefaultForwardMul;

    float mfMinHitGroundBounceSpeed;

    bool mbRunning;
    bool mbCrouching;

    bool mbJumping;
    float mfJumpStartForce;
    float mfJumpCrouchStartForce;
    float mfMaxJumpCount;
    float mfJumpCount;

    cVector3f mvHeadBob;
    cVector2f mvEnergyBobSize;
    float mfPrevHeadBobCount;
    float mfHeadBobCount;
    float mfHeadBobMul;
    float mfHeadBobMulTarget;
    float mfHeadBobMulSpeed;
    bool mbBobbing;

    bool mbWasOnGround;

    bool mbHeadGroundBounceActive;
    float mfHeadGroundBounce;

    cVector2f mvWalkBobMax;
    cVector2f mvRunBobMax;
    cVector2f mvCrouchBobMax;

    float mfWalkMinBobSpeed;
    float mfWalkMaxBobSpeed;

    float mfRunMinBobSpeed;
    float mfRunMaxBobSpeed;

    float mfCrouchMinBobSpeed;
    float mfCrouchMaxBobSpeed;

    cVector2f mvCurrentBobMax;
    cVector2f mvBobMaxGoal;

    float mfGroundBounceSize;
    float mfGroundBounceSpeed;

    ////////////////////
    // Penumbra movement style (cPlayerHeadMove in Penumbra Overture):
    // a plain vertical bob going linearly between a min and a max, and no
    // bounce when landing.
    cLuxPenumbraHeadMoveData mPenumbraWalkHeadMove;
    cLuxPenumbraHeadMoveData mPenumbraRunHeadMove;
    cLuxPenumbraHeadMoveData mPenumbraCrouchHeadMove;
    float mfPenumbraHeadMoveBackSpeed;
    float mfPenumbraInAirHeadMoveBackSpeed;
    float mfPenumbraCrouchHeightSpeed;
    float mfPenumbraStandHeightSpeed;

    float mfPenumbraHeadMovePos;
    float mfPenumbraHeadMoveAdd;
    float mfPenumbraClimbCount;
    float mfPenumbraClimbPos;

    float mfBounceSizeMul;
    float mfBounceSpeedMul;

    float mfClimbLedgeCount;
    int mlScuffleMinInfectionLevel;

    float mfMaxClimbLedgeCount;

    float mfClimbLedgeCheckDistForward;
    float mfClimbLedgeCheckDistFromTop;
    float mfClimbLedgeCheckDistTopToEnd;
    float mfClimbLedgeMaxPushDist;

    float mfFallDamageBounceSizeMul;
    float mfFallDamageBounceSpeedMul;

    float mfFallDamageSpeed_Min;
    float mfFallDamage_Min;
    tString msFallDamageSound_Min;

    float mfFallDamageSpeed_Med;
    float mfFallDamage_Med;
    tString msFallDamageSound_Med;

    float mfFallDamageSpeed_Max;
    float mfFallDamage_Max;
    tString msFallDamageSound_Max;
};

//----------------------------------------------


#endif // LUX_MOVE_STATE_H
