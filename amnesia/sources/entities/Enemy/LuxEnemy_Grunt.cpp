#include "LuxEnemy_Grunt.h"

#include "LuxEnemyMover.h"
#include "LuxEnemyPathfinder.h"

#include "LuxMap.h"
#include "LuxMapHelper.h"
#include "LuxMusicHandler.h"
#include "LuxDebugHandler.h"
#include "LuxGlobalDataHandler.h"

#include "LuxPlayer.h"
#include "LuxPlayerHelpers.h"

//////////////////////////////////////////////////////////////////////////
// LOADER
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

cLuxEnemyLoader_Grunt::cLuxEnemyLoader_Grunt(const tString& asName) : iLuxEnemyLoader(asName)
{
}

//-----------------------------------------------------------------------

iLuxEnemy *cLuxEnemyLoader_Grunt::CreateEnemy(const tString& asName, int alID, cLuxMap *apMap)
{
    return hplNew(cLuxEnemy_Grunt, (asName, alID, apMap) );
}

//-----------------------------------------------------------------------

void cLuxEnemyLoader_Grunt::LoadVariables(iLuxEnemy *apEnemy, cXmlElement *apRootElem)
{
    cLuxEnemy_Grunt *pGrunt = static_cast<cLuxEnemy_Grunt *>(apEnemy);

    pGrunt->msNoticeSound = GetVarString("NoticeSound");
    pGrunt->msGiveUpNoticeSound = GetVarString("GiveUpNoticeSound");
    pGrunt->msEnabledSound = GetVarString("EnabledSound");
    gpBase->PreloadSound(pGrunt->msNoticeSound);
    gpBase->PreloadSound(pGrunt->msEnabledSound);

    pGrunt->mfGroggyDamageCount = GetVarFloat("GroggyDamageCount", 0);
    pGrunt->mfAlertToHuntDistance = GetVarFloat("AlertToHuntDistance", 0);
    pGrunt->mfAlertToInstantHuntDistance = GetVarFloat("AlertToInstantHuntDistance", 0);
    pGrunt->mfHuntPauseMinTime = GetVarFloat("HuntPauseMinTime", 0);
    pGrunt->mfHuntPauseMaxTime = GetVarFloat("HuntPauseMaxTime", 0);
    pGrunt->mfIncreaseAlertSpeedDistance = GetVarFloat("IncreaseAlertSpeedDistance", 0);
    pGrunt->mfIncreasedAlertSpeedMul = GetVarFloat("IncreasedAlertSpeedMul", 0);

    pGrunt->mfAlertRunTowardsToHuntLimit = GetVarFloat("AlertRunTowardsToHuntLimit", 0);
    pGrunt->mfAlertRunTowardsCheckDistance = GetVarFloat("AlertRunTowardsCheckDistance", 0);

    pGrunt->mfIdleExtraTimeMin = GetVarFloat("IdleExtraTimeMin", 2);
    pGrunt->mfIdleExtraTimeMax = GetVarFloat("IdleExtraTimeMax", 6);
    pGrunt->mlIdleExtraNum = GetVarInt("IdleExtraNum", 3);
}

//-----------------------------------------------------------------------

void cLuxEnemyLoader_Grunt::LoadInstanceVariables(iLuxEnemy *apEnemy, cResourceVarsObject *apInstanceVars)
{

}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// CONSTRUCTORS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

cLuxEnemy_Grunt::cLuxEnemy_Grunt(const tString &asName, int alID, cLuxMap *apMap) : iLuxEnemy(asName, alID, apMap, eLuxEnemyType_Grunt)
{
    mfWaitTime = 0;
    mfAlertRunTowardsCount = 0;

    mbAlignEntityWithGroundRay = true;
}

//-----------------------------------------------------------------------

cLuxEnemy_Grunt::~cLuxEnemy_Grunt()
{

}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PUBLIC METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

void cLuxEnemy_Grunt::OnSetupAfterLoad(cWorld *apWorld)
{
}


//-----------------------------------------------------------------------

void cLuxEnemy_Grunt::OnAfterWorldLoad()
{

}

//-----------------------------------------------------------------------

void cLuxEnemy_Grunt::UpdateEnemySpecific(double adFixedDelta)
{

}

//-----------------------------------------------------------------------

bool cLuxEnemy_Grunt::StateEventImplement(int alState, eLuxEnemyStateEvent aEvent, cLuxStateMessage *apMessage)
{
    kLuxBeginStateMachine

    ////////////////////////////////
    // Default
    kLuxOnMessage(eLuxEnemyMessage_Reset)

    gpBase->mpMusicHandler->RemoveEnemy(eLuxEnemyMusic_Attack, this);
    gpBase->mpPlayer->RemoveTerrorEnemy(this);

    //Only break off if engaged with the player. Idle enemies must stay idle (Wait would make
    //them start patrolling) and patrolling ones should keep going to their current node
    //instead of pausing and re-pathing (which can pick another route).
    if(IsInPassiveState() == false)
    {
        ChangeState(eLuxEnemyState_Wait);
    }

    kLuxOnMessage(eLuxEnemyMessage_PlayerDetected)
    ChangeState(eLuxEnemyState_Alert);

    kLuxOnMessage(eLuxEnemyMessage_TakeHit)
    mfDamageCount += apMessage->mfCustomValue;
    if(mfDamageCount > mfGroggyDamageCount)
    {
        ChangeState(eLuxEnemyState_Hurt);
        mfDamageCount = 0;
    }

    //If enemy is out of range (having been in, then turn him off)
    kLuxOnMessage(eLuxEnemyMessage_PlayerOutOfRange)
    SetActive(false);

    kLuxOnMessage(eLuxEnemyMessage_PlayerDead)
    ChangeState(eLuxEnemyState_Idle);

    kLuxOnMessage(eLuxEnemyMessage_HelpMe)
    ShowPlayerPosition();
    ChangeState(eLuxEnemyState_Hunt);

    ////////////////////////////////
    // Idle
    kLuxState(eLuxEnemyState_Idle)
    kLuxOnEnter
    mbPlayerInRange = false; //Reset so new checks are made in case player is near.
    SetMoveSpeed(eLuxEnemyMoveSpeed_Walk);

    kLuxOnMessage(eLuxEnemyMessage_PlayerInRange)
    gpBase->mpDebugHandler->AddMessage(_W("Enemy ") + cString::To16Char(msName) + _W(" enabled!"), false );

    if(gpBase->mpGlobalDataHandler->GetEnemyActivateSoundAllowed())
    {
        gpBase->mpGlobalDataHandler->SetEnemyActivateSoundMade();
        PlaySound(msEnabledSound);
    }

    if(mvPatrolNodes.empty())
    {
        ChangeState(eLuxEnemyState_Wait);
    }
    else
    {
        ChangeState(eLuxEnemyState_Patrol);
    }

    kLuxOnMessage(eLuxEnemyMessage_PlayerDetected)
    //Nothing

    ////////////////////////////////
    // Go Home
    kLuxState(eLuxEnemyState_GoHome)
    kLuxOnEnter
    mpPathfinder->MoveTo(mvStartPosition);
    SetMoveSpeed(eLuxEnemyMoveSpeed_Walk);

    kLuxOnMessage(eLuxEnemyMessage_EndOfPath)
    ChangeState(eLuxEnemyState_Idle);

    kLuxOnMessage(eLuxEnemyMessage_SoundHeard)
    if(apMessage->mfCustomValue > mfHearVolume)
    {
        ChangeState(eLuxEnemyState_Investigate);
        mvTempPos = apMessage->mvCustomValue;
        mfTempVal = apMessage->mfCustomValue;
    }

    ////////////////////////////////
    // Wait
    kLuxState(eLuxEnemyState_Wait)
    kLuxOnEnter
    if(mfWaitTime <= 0)
    {
        SendMessage(eLuxEnemyMessage_TimeOut, cMath::RandRectf(1, 3), true);
    }
    else
    {
        SendMessage(eLuxEnemyMessage_TimeOut, mfWaitTime, true);
    }
    mfWaitTime = 0;

    SendMessage(eLuxEnemyMessage_TimeOut_2, cMath::RandRectf(mfIdleExtraTimeMin, mfIdleExtraTimeMax), true);

    SetMoveSpeed(eLuxEnemyMoveSpeed_Walk);
    mpPathfinder->Stop();

    kLuxOnLeave
    mpMover->SetOverideMoveState(false);

    kLuxOnMessage(eLuxEnemyMessage_TimeOut)

    if(mPreviousState == eLuxEnemyState_Search)
    {
        FadeOutCurrentAnim(0.2f);
        ChangeState(eLuxEnemyState_Search);
    }
    else
    {
        //Patrol, or roam around when there are no patrol nodes (see ShouldRoam())
        if(GetPatrolNodeNum() > 0 || ShouldRoam())
        {
            FadeOutCurrentAnim(0.2f);
            ChangeState(eLuxEnemyState_Patrol);
        }
        else
        {
            SendMessage(eLuxEnemyMessage_TimeOut, cMath::RandRectf(3, 5), true);
        }
    }

    kLuxOnMessage(eLuxEnemyMessage_TimeOut_2)
    PlayAnim("IdleExtra" + cString::ToString(cMath::RandRectl(1, mlIdleExtraNum)), false, 0.3f);

    kLuxOnMessage(eLuxEnemyMessage_AnimationOver)
    SendMessage(eLuxEnemyMessage_TimeOut_2, cMath::RandRectf(2, 6), true);

    kLuxOnMessage(eLuxEnemyMessage_SoundHeard)
    if(apMessage->mfCustomValue > mfHearVolume)
    {
        ChangeState(eLuxEnemyState_Investigate);
        mvTempPos = apMessage->mvCustomValue;
        mfTempVal = apMessage->mfCustomValue;
    }


    ////////////////////////////////
    // Patrol
    kLuxState(eLuxEnemyState_Patrol)
    kLuxOnEnter

    gpBase->mpMusicHandler->RemoveEnemy(eLuxEnemyMusic_Search, this);
    gpBase->mpMusicHandler->RemoveEnemy(eLuxEnemyMusic_Attack, this);
    gpBase->mpPlayer->RemoveTerrorEnemy(this);

    ChangeSoundState(eLuxEnemySoundState_Idle);
    SetMoveSpeed(eLuxEnemyMoveSpeed_Walk);

    //Back to patrolling after chasing, searching or investigating: continue the route from the
    //closest patrol node instead of walking all the way back to the one it was going to before.
    if(    mPreviousState != eLuxEnemyState_Idle && mPreviousState != eLuxEnemyState_Wait &&
            mPreviousState != eLuxEnemyState_Patrol && mPreviousState != eLuxEnemyState_BreakDoor &&
            mPreviousState != eLuxEnemyState_GoHome && mPreviousState != eLuxEnemyState_LastEnum)
    {
        SetCurrentPatrolNodeToClosest();
    }

    PatrolUpdateGoal();


    kLuxOnUpdate
    if(mbStuckAtDoor)// && mpMap->DoorIsClosed(mlStuckDoorID))
    {
        iLuxEntity *pDoorEnt = mpMap->GetEntityByID(mlStuckDoorID);
        //The door can have been removed since the stuck check, do not crash on it.
        if(pDoorEnt && pDoorEnt->GetAttachEntity())
        {
            mvTempPos = pDoorEnt->GetAttachEntity()->GetWorldPosition();
            ChangeState(eLuxEnemyState_BreakDoor);
        }
        else
        {
            mbStuckAtDoor = false;
        }
    }

    kLuxOnMessage(eLuxEnemyMessage_EndOfPath)
    PatrolEndOfPath();

    kLuxOnMessage(eLuxEnemyMessage_SoundHeard)
    if(apMessage->mfCustomValue > mfHearVolume)
    {
        ChangeState(eLuxEnemyState_Investigate);
        mvTempPos = apMessage->mvCustomValue;
        mfTempVal = apMessage->mfCustomValue;
    }

    ////////////////////////////////
    // Investigate
    kLuxState(eLuxEnemyState_Investigate)
    kLuxOnEnter
    ChangeSoundState(eLuxEnemySoundState_Alert);
    SetMoveSpeed(eLuxEnemyMoveSpeed_Walk);

    mpPathfinder->Stop();
    PlayAnim("Notice" + cString::ToString(cMath::RandRectl(1, 2)), false, 0.3f);

    //mfForwardSpeed *= 1.5f;
    PlaySound(msNoticeSound);

    mfFOVMul = 4.0f; //When hearing a sound, enemy gets extra alert.

    gpBase->mpDebugHandler->AddMessage(_W("Sound Heard! Vol: ") + cString::ToStringW(mfTempVal), false);

    kLuxOnMessage(eLuxEnemyMessage_AnimationOver)
    SetMoveSpeed(eLuxEnemyMoveSpeed_Walk);

    //Walk to the sound, or the closest spot to it that can be reached. If there is none, give up.
    //(Before, with no node near the sound, the enemy walked straight at the sound itself, which
    //for a sound up on a ledge or behind a wall meant walking into the wall and hugging it.)
    if(InvestigateMoveToSound(false) == false)
    {
        gpBase->mpDebugHandler->AddMessage(_W("Could not find a way to the sound, giving up."), false);
        SendMessage(eLuxEnemyMessage_EndOfPath, 0, true, 0, 0, 2);
    }


    kLuxOnMessage(eLuxEnemyMessage_EndOfPath)

    //Got to the spot near the sound, but the sound is further in (a cell behind a door): go on to it.
    if(apMessage->mlCustomValue == 0 && InvestigateGoOnToSound())
    {
        return true;
    }

    //Value 1 = could not get there (stuck). Try another spot near the sound, a few times at most.
    if(apMessage->mlCustomValue == 1 && InvestigateMoveToSound(true))
    {
        return true;
    }

    PlaySound(msGiveUpNoticeSound);

    if(mPreviousState == eLuxEnemyState_Search)
    {
        ChangeState(eLuxEnemyState_Search);
    }
    else
    {
        ChangeState(eLuxEnemyState_Patrol);
    }

    kLuxOnUpdate
    if(mbStuckAtDoor)// && mpMap->DoorIsClosed(mlStuckDoorID))
    {
        iLuxEntity *pDoorEnt = mpMap->GetEntityByID(mlStuckDoorID);
        //The door can have been removed since the stuck check, do not crash on it.
        if(pDoorEnt && pDoorEnt->GetAttachEntity())
        {
            mvTempPos = pDoorEnt->GetAttachEntity()->GetWorldPosition();
            ChangeState(eLuxEnemyState_BreakDoor);
        }
        else
        {
            mbStuckAtDoor = false;
        }
    }

    kLuxOnLeave
    mfFOVMul = 1.0f;
    FadeOutCurrentAnim(0.2f);
    SetMoveSpeed(eLuxEnemyMoveSpeed_Walk);

    kLuxOnMessage(eLuxEnemyMessage_SoundHeard)
    //If a new sound is loader than the previous go for that instead!
    if(mpPathfinder->IsMoving() && apMessage->mfCustomValue > mfTempVal)
    {
        //Look near the new sound. (The position was never updated, so this went for the old spot again.)
        //If it can't be reached, keep going to the old one.
        cVector3f vOldPos = mvTempPos;
        mvTempPos = apMessage->mvCustomValue;
        if(InvestigateMoveToSound(false) == false)
        {
            mvTempPos = vOldPos;
        }

        mfTempVal = apMessage->mfCustomValue;
    }

    ////////////////////////////////
    // Alert
    kLuxState(eLuxEnemyState_Alert)
    kLuxOnEnter
    ChangeSoundState(eLuxEnemySoundState_Alert);

    SendMessage(eLuxEnemyMessage_TimeOut, 0.3f, true);
    HuntResetDirect();
    HuntMoveToPlayer(0);

    gpBase->mpPlayer->AddTerrorEnemy(this);
    //gpBase->mpMusicHandler->AddEnemy(eLuxEnemyMusic_Search,this);

    SetMoveSpeed(eLuxEnemyMoveSpeed_Walk);
    mfForwardSpeed *= 1.2f;
    mfFOVMul = 4.0f;

    mfAlertRunTowardsCount = 0;

    kLuxOnLeave
    mfFOVMul = 1.0f;
    HuntResetDirect();
    if(mNextState != eLuxEnemyState_BreakDoor)
    {
        SetMoveSpeed(eLuxEnemyMoveSpeed_Walk);
        gpBase->mpPlayer->RemoveTerrorEnemy(this);
    }

    kLuxOnUpdate
    float fDistToPlayer = DistToPlayer();

    HuntUpdateFacePlayer();

    //Check if player is moving towards enemy
    if(fDistToPlayer < mfAlertRunTowardsCheckDistance)
    {
        float fPlayerDirAmount = GetPlayerMovementTowardEnemyAmount();
        mfAlertRunTowardsCount += fPlayerDirAmount;
    }
    else
    {
        mfAlertRunTowardsCount -= 1;
    }
    if(mfAlertRunTowardsCount < 0)
    {
        mfAlertRunTowardsCount = 0;
    }

    //Update the speed of movement.
    if(fDistToPlayer > mfIncreaseAlertSpeedDistance)
    {
        SetMoveSpeed(eLuxEnemyMoveSpeed_Walk);
        mfForwardSpeed *= 1.2f * mfIncreasedAlertSpeedMul;
    }
    else
    {
        SetMoveSpeed(eLuxEnemyMoveSpeed_Walk);
        mfForwardSpeed *= 1.2f;
    }


    //Stuck at door, break it
    if(gpBase->mpPlayer->GetTerror() >= 1 && mbStuckAtDoor)// && mpMap->DoorIsClosed(mlStuckDoorID))
    {
        iLuxEntity *pDoorEnt = mpMap->GetEntityByID(mlStuckDoorID);
        //The door can have been removed since the stuck check, do not crash on it.
        if(pDoorEnt && pDoorEnt->GetAttachEntity())
        {
            mvTempPos = pDoorEnt->GetAttachEntity()->GetWorldPosition();
            ChangeState(eLuxEnemyState_BreakDoor);
        }
        else
        {
            mbStuckAtDoor = false;
        }
    }
    //Player is no longer seen, see if time to search
    else if(PlayerIsDetected() == false)
    {
        if(gpBase->mpPlayer->GetTerror() < 1)
        {
            ChangeState(eLuxEnemyState_Search);
        }
    }
    //Player is seen, see if close enough for hunt. Also hunt when the player is in sight but the
    //enemy can't get any closer to them (they are off the nodes, on a closet, etc.), else it would
    //stand there alert for as long as the player stays put.
    else
    {
        if(    (gpBase->mpPlayer->GetTerror() >= 1 && (fDistToPlayer > mfAlertToHuntDistance || mfAlertRunTowardsCount > mfAlertRunTowardsToHuntLimit) ) ||
                fDistToPlayer < mfAlertToInstantHuntDistance ||
                (IsHuntingDirectly() && mpPathfinder->IsMoving() == false && CanSeePlayer()))
        {
            gpBase->mpPlayer->SetTerror(1.0f);
            ChangeState(eLuxEnemyState_Hunt);
        }
    }

    //Reach end of path
    kLuxOnMessage(eLuxEnemyMessage_EndOfPath)
    float fDistToPlayer = DistToPlayer();

    //No way to the player along the nodes (or the straight walk was blocked), but they can be
    //seen: go right at them. Before, a far one gave up and searched, and the search found the
    //player again and went back to alert, over and over.
    if(apMessage->mlCustomValue == 1 && PlayerIsDetected() && CanSeePlayer())
    {
        HuntStartDirect();
    }
    //Path ended and player is not seen or enemy is stuck (this should only happen when at a distance!
    else if(PlayerIsDetected() == false || (apMessage->mlCustomValue == 1 && fDistToPlayer > 5))
    {
        ChangeState(eLuxEnemyState_Search);
    }
    else if(apMessage->mlCustomValue == 1 && PlayerIsDetected())
    {
        //This is when the enemy should just stnad still but I think nothing is really needed
    }


    //Update move to
    kLuxOnMessage(eLuxEnemyMessage_TimeOut)
    if(PlayerIsDetected())
    {
        HuntMoveToPlayer(0.3f);
    }

    SendMessage(eLuxEnemyMessage_TimeOut, 0.3f, true);

    kLuxOnMessage(eLuxEnemyMessage_TakeHit)
    //ChangeState(eLuxEnemyState_Hunt);
    ChangeState(eLuxEnemyState_Hurt);
    gpBase->mpMusicHandler->RemoveEnemy(eLuxEnemyMusic_Search, this);

    ////////////////////////////////
    // Search
    kLuxState(eLuxEnemyState_Search)
    kLuxOnEnter
    ChangeSoundState(eLuxEnemySoundState_Alert);

    SendMessage(eLuxEnemyMessage_TimeOut, mfPlayerSearchTime, true);

    SendMessage(eLuxEnemyMessage_TimeOut_2, cMath::RandRectf(0, 1), true);

    gpBase->mpMusicHandler->RemoveEnemy(eLuxEnemyMusic_Attack, this);
    gpBase->mpMusicHandler->AddEnemy(eLuxEnemyMusic_Search, this);

    SetMoveSpeed(eLuxEnemyMoveSpeed_Walk);
    mfForwardSpeed *= 1.0f;

    kLuxOnLeave
    SetMoveSpeed(eLuxEnemyMoveSpeed_Walk);

    kLuxOnUpdate
    if(mbStuckAtDoor)// && mpMap->DoorIsClosed(mlStuckDoorID))
    {
        iLuxEntity *pDoorEnt = mpMap->GetEntityByID(mlStuckDoorID);
        //The door can have been removed since the stuck check, do not crash on it.
        if(pDoorEnt && pDoorEnt->GetAttachEntity())
        {
            mvTempPos = pDoorEnt->GetAttachEntity()->GetWorldPosition();
            ChangeState(eLuxEnemyState_BreakDoor);
        }
        else
        {
            mbStuckAtDoor = false;
        }
    }

    //At node
    kLuxOnMessage(eLuxEnemyMessage_EndOfPath)
    mpPathfinder->Stop();
    SendMessage(eLuxEnemyMessage_TimeOut_2, cMath::RandRectf(1, 3), true);

    //Wait a few secs
    kLuxOnMessage(eLuxEnemyMessage_TimeOut_2)
    //Node near the player that can be walked to along the nodes without crossing the whole map,
    //preferring spots not searched yet. (The old pick could be any node in range, also ones
    //the enemy could not get to at all.)
    cAINode * pNode = GetSearchNodeNearPlayer(4, 12);
    if(pNode)
    {
        mpPathfinder->MoveTo(pNode->GetPosition());
    }
    else
    {
        mbHasLostPlayer = true;
        ChangeState(eLuxEnemyState_Patrol);
    }

    //End of searching
    kLuxOnMessage(eLuxEnemyMessage_TimeOut)
    mbHasLostPlayer = true;
    ChangeState(eLuxEnemyState_Patrol);
    gpBase->mpMusicHandler->RemoveEnemy(eLuxEnemyMusic_Search, this);

    //Hear sound
    kLuxOnMessage(eLuxEnemyMessage_SoundHeard)
    if(apMessage->mfCustomValue > mfHearVolume)
    {
        ChangeState(eLuxEnemyState_Investigate);
        mvTempPos = apMessage->mvCustomValue;
        mfTempVal = apMessage->mfCustomValue;
    }


    ////////////////////////////////
    // Hunt
    kLuxState(eLuxEnemyState_Hunt)
    ///////////////////////
    // Enter
    kLuxOnEnter
    if(mlAttackHitCounter >= 1)
    {
        mlAttackHitCounter = 0;

        gpBase->mpMusicHandler->RemoveEnemy(eLuxEnemyMusic_Search, this);

        ChangeState(eLuxEnemyState_HuntPause);
    }
    else
    {
        ChangeSoundState(eLuxEnemySoundState_Hunt);
        SetMoveSpeed(eLuxEnemyMoveSpeed_Run);
        SendMessage(eLuxEnemyMessage_TimeOut, 0.1f, true);
        mfFOVMul = 4.0f;

        gpBase->mpMusicHandler->RemoveEnemy(eLuxEnemyMusic_Search, this);
        gpBase->mpMusicHandler->AddEnemy(eLuxEnemyMusic_Attack, this);
        gpBase->mpPlayer->AddTerrorEnemy(this);

        HuntResetDirect();
        HuntMoveToPlayer(0);

        SendMessage(eLuxEnemyMessage_TimeOut_2, 0.6f, true);
    }


    ///////////////////////
    // Leave
    kLuxOnLeave
    SetMoveSpeed(eLuxEnemyMoveSpeed_Walk);
    mfFOVMul = 1.0f;
    HuntResetDirect();

    ///////////////////////
    // Update
    kLuxOnUpdate
    //////////////////////////
    //Short attack
    float fDistToPlayer = DistToPlayer();
    if((CanSeePlayer() || PlayerIsInAttackContact()) && fDistToPlayer < mfNormalAttackDistance)
    {
        ChangeState(eLuxEnemyState_AttackMeleeShort);
    }
    else if(mbStuckAtDoor)// && mpMap->DoorIsClosed(mlStuckDoorID))
    {
        iLuxEntity *pDoorEnt = mpMap->GetEntityByID(mlStuckDoorID);
        //The door can have been removed since the stuck check, do not crash on it.
        if(pDoorEnt && pDoorEnt->GetAttachEntity())
        {
            mvTempPos = pDoorEnt->GetAttachEntity()->GetWorldPosition();
            ChangeState(eLuxEnemyState_BreakDoor);
        }
        else
        {
            mbStuckAtDoor = false;
        }
    }
    else
    {
        HuntUpdateFacePlayer();
    }

    /////////////////////////////
    // Check if close enough for launch attack
    kLuxOnMessage(eLuxEnemyMessage_TimeOut_2)
    //////////////////////////
    //Launch attack
    float fDist = DistToPlayer();
    if(CanSeePlayer() && fDist > mfNormalAttackDistance && fDist < mfNormalAttackDistance * 2 && mpMover->GetStuckCounter() < 0.5f)
    {
        ChangeState(eLuxEnemyState_AttackMeleeLong);
    }
    SendMessage(eLuxEnemyMessage_TimeOut_2, 0.6f, true);

    ////////////////////////
    // End of current path
    kLuxOnMessage(eLuxEnemyMessage_EndOfPath)
    float fDistToPlayer = DistToPlayer();

    //Check if was end of path because of stuck.,
    if(apMessage->mlCustomValue == 1 && fDistToPlayer >= mfNormalAttackDistance)
    {
        if(PlayerIsDetected() == false)
        {
            //Give some extra time to find player!
            SendMessage(eLuxEnemyMessage_TimeOut_3, 1.5f, true);
        }
        //Can't get to the player but can see them (on a closet, a ledge): go right at them and
        //wait there, instead of wandering off.
        else if(CanSeePlayer())
        {
            HuntStartDirect();
        }
        else
        {
            ChangeState(eLuxEnemyState_HuntWander);
        }
    }
    //Get new path (or wait where the straight walk to the player ended)
    else
    {
        HuntMoveToPlayer(0);

        if(PlayerIsDetected() == false)
        {
            //When lost player give some extra time to catch up
            SendMessage(eLuxEnemyMessage_TimeOut_3, 1.5f, true);
        }
    }


    //////////////////
    // Update path and call for help!
    kLuxOnMessage(eLuxEnemyMessage_TimeOut)

    mpMap->BroadcastEnemyMessage(eLuxEnemyMessage_HelpMe, true, mpCharBody->GetPosition(), mfActivationDistance * 0.5f,
                                 0, false, mpCharBody->GetFeetPosition());

    HuntMoveToPlayer(0.2f);

    SendMessage(eLuxEnemyMessage_TimeOut, 0.2f, true);

    //////////////////
    //When lost player give some extra time to catch up
    kLuxOnMessage(eLuxEnemyMessage_TimeOut_3)
    if(PlayerIsDetected() == false)
    {
        gpBase->mpPlayer->RemoveTerrorEnemy(this);
        gpBase->mpMusicHandler->RemoveEnemy(eLuxEnemyMusic_Attack, this);
        ChangeState(eLuxEnemyState_Search);
    }
    else
    {
        SendMessage(eLuxEnemyMessage_TimeOut, 0.2f, true);
    }

    ////////////////////////
    // Overload global
    kLuxOnMessage(eLuxEnemyMessage_PlayerDetected)
    kLuxOnMessage(eLuxEnemyMessage_HelpMe)

    ////////////////////////////////
    // Hunt Wander (Remain in hunt mode but go to nearby reachable node)
    kLuxState(eLuxEnemyState_HuntWander)
    ///////////////////////
    // Enter
    kLuxOnEnter
    mpMover->ResetStuckCounter();

    SetMoveSpeed(eLuxEnemyMoveSpeed_Walk);
    mfForwardSpeed *= 1.2f;

    mfFOVMul = 4.0f;

    cAINode * pNode = mpPathfinder->GetNodeAtPos(mpCharBody->GetFeetPosition(), 2, 5, false, true, true, NULL);
    if(pNode)
    {
        mpPathfinder->MoveTo(pNode->GetPosition());
    }
    else
    {
        ChangeState(eLuxEnemyState_Hunt);
    }

    ///////////////////////
    // Enter
    kLuxOnLeave
    mfFOVMul = 1.0f;

    kLuxOnMessage(eLuxEnemyMessage_EndOfPath)
    ChangeState(eLuxEnemyState_Hunt);

    ////////////////////////
    // Overload global
    kLuxOnMessage(eLuxEnemyMessage_PlayerDetected)
    kLuxOnMessage(eLuxEnemyMessage_HelpMe)


    ////////////////////////////////
    // Hunt Pause (Walk slowly towards the player)
    kLuxState(eLuxEnemyState_HuntPause)
    ///////////////////////
    // Enter
    kLuxOnEnter
    SendMessage(eLuxEnemyMessage_TimeOut_2, cMath::RandRectf(mfHuntPauseMinTime, mfHuntPauseMaxTime), true);
    mpPathfinder->Stop();

    SetMoveSpeed(eLuxEnemyMoveSpeed_Walk);
    mfForwardSpeed *= 0.6f;

    mfFOVMul = 4.0f;

    SendMessage(eLuxEnemyMessage_TimeOut, 0.2f, true);

    ///////////////////////
    // Enter
    kLuxOnLeave
    mfFOVMul = 1.0f;

    ///////////////////////
    // Update
    kLuxOnMessage(eLuxEnemyMessage_TimeOut)

    if(DistToPlayer2D() > 2.0f)
    {
        mpPathfinder->MoveTo(gpBase->mpPlayer->GetCharacterBody()->GetFeetPosition());
    }

    if(CanSeePlayer())
    {
        SendMessage(eLuxEnemyMessage_TimeOut, 0.2f, true);
    }

    ///////////////////////
    // Time out
    kLuxOnMessage(eLuxEnemyMessage_TimeOut_2)
    ChangeState(eLuxEnemyState_Alert);

    ////////////////////////
    // Overload global
    kLuxOnMessage(eLuxEnemyMessage_PlayerDetected)
    kLuxOnMessage(eLuxEnemyMessage_HelpMe)

    ////////////////////////////////
    // Break door
    kLuxState(eLuxEnemyState_BreakDoor)
    kLuxOnEnter
    mpPathfinder->Stop();
    PlayAnim("BreakDoor", false, 0.3f);
    mfFOVMul = 4.0f;

    kLuxOnLeave
    mlAttackHitCounter = 0; //When returning from door breakage there should be no pause!
    mfFOVMul = 1.0f;

    kLuxOnUpdate
    //Turn towards the door!
    mpMover->TurnToPos(mvTempPos);

    kLuxOnMessage(eLuxEnemyMessage_AnimationOver)
    if(PlayerIsDetected())
    {
        ChangeState(eLuxEnemyState_Alert);
    }
    else if(StuckDoorIsCleared())
    {
        OnStuckDoorCleared();
        if(mPreviousState == eLuxEnemyState_Hurt)
        {
            ChangeState(eLuxEnemyState_Hunt);
        }
        else
        {
            ChangeState(mPreviousState);
        }
    }
    else
    {
        PlayAnim("BreakDoor", false, 0.3f);
    }



    kLuxOnMessage(eLuxEnemyMessage_AnimationSpecialEvent)
    Attack(mNormalAttackSize, mBreakDoorAttackDamage, 1.0f);
    OnBreakDoorHit();


    ////////////////////////
    // Overload global
    kLuxOnMessage(eLuxEnemyMessage_PlayerDetected)
    kLuxOnMessage(eLuxEnemyMessage_HelpMe)

    ////////////////////////////////
    // Attack Short
    kLuxState(eLuxEnemyState_AttackMeleeShort)
    kLuxOnEnter
    mpPathfinder->Stop();
    int lNum = cMath::RandRectl(1, 2);
    PlayAnim("SwingClaws0" + cString::ToString(lNum), false, 0.3f);
    mfFOVMul = 4.0f;

    kLuxOnLeave
    mfFOVMul = 1.0f;

    kLuxOnUpdate
    TurnToPlayerBeforeAttackHit();

    kLuxOnMessage(eLuxEnemyMessage_AnimationOver)
    if(mPreviousState == eLuxEnemyState_Hurt)
    {
        ChangeState(eLuxEnemyState_Hunt);
    }
    else
    {
        ChangeState(mPreviousState);
    }

    kLuxOnMessage(eLuxEnemyMessage_AnimationSpecialEvent)
    Attack(mNormalAttackSize, mNormalAttackDamage, 1.0f);

    ////////////////////////
    // Overload global
    kLuxOnMessage(eLuxEnemyMessage_PlayerDetected)
    kLuxOnMessage(eLuxEnemyMessage_HelpMe)

    ////////////////////////////////
    // Attack Launch
    kLuxState(eLuxEnemyState_AttackMeleeLong)
    kLuxOnEnter
    mpPathfinder->Stop();
    SetMoveSpeed(eLuxEnemyMoveSpeed_Run);
    mfForwardSpeed *= 1.5f;
    PlayAnim("SwingLaunch", false, 0.3f);
    mlTempVal = 0;
    mfFOVMul = 4.0f;

    kLuxOnLeave
    mfFOVMul = 1.0f;
    SetMoveSpeed(eLuxEnemyMoveSpeed_Run);

    kLuxOnUpdate
    if(mlTempVal == 0)
    {
        mpMover->MoveToPos(gpBase->mpPlayer->GetCharacterBody()->GetFeetPosition());
    }



    kLuxOnMessage(eLuxEnemyMessage_AnimationSpecialEvent)
    mlTempVal = 1;
    Attack(mNormalAttackSize, mNormalAttackDamage, 1.0f);

    kLuxOnMessage(eLuxEnemyMessage_AnimationOver)
    ChangeState(mPreviousState);

    ////////////////////////
    // Overload global
    kLuxOnMessage(eLuxEnemyMessage_PlayerDetected)
    kLuxOnMessage(eLuxEnemyMessage_HelpMe)

    ////////////////////////////////
    // Hurt
    kLuxState(eLuxEnemyState_Hurt)
    kLuxOnEnter
    mpPathfinder->Stop();
    PlayAnim("Flinch", false, 0.5f);
    SendMessage(eLuxEnemyMessage_TimeOut, 0.2f, true);
    mfFOVMul = 4.0f;

    kLuxOnLeave
    mfFOVMul = 1.0f;

    kLuxOnMessage(eLuxEnemyMessage_AnimationOver)
    if(PlayerIsDetected())
    {
        ChangeState(eLuxEnemyState_Hunt);
    }
    else
    {
        ChangeState(eLuxEnemyState_Alert);
    }

    kLuxOnMessage(eLuxEnemyMessage_TimeOut)
    if(cMath::RandRectl(0, 1) == 0 && DistToPlayer() < mfNormalAttackDistance * 1.3f)
    {
        ChangeState(eLuxEnemyState_AttackMeleeShort);
    }

    ////////////////////////
    // Overload global
    kLuxOnMessage(eLuxEnemyMessage_PlayerDetected)
    kLuxOnMessage(eLuxEnemyMessage_HelpMe)

    ////////////////////////////////
    // Dead (TEMP! USE RAGDOLL)
    kLuxState(eLuxEnemyState_Dead)
    kLuxOnEnter
    mpPathfinder->Stop();
    //PlayAnim("Dead",false, 0.4f);
    PlayAnim("Dead", false, 0.3f, false, 1.0f, false, true, false);
    gpBase->mpPlayer->RemoveTerrorEnemy(this);
    gpBase->mpMusicHandler->RemoveEnemy(eLuxEnemyMusic_Attack, this);
    mpCharBody->SetActive(false);


    kLuxOnMessage(eLuxEnemyMessage_AnimationOver)
    //PlayAnim("Dead",false, 0.3f,false,1.0f,false,true,false);

    ////////////////////////
    // Overload global
    kLuxOnMessage(eLuxEnemyMessage_PlayerDetected)
    kLuxOnMessage(eLuxEnemyMessage_HelpMe)

    kLuxEndStateMachine
}


//-----------------------------------------------------------------------

void cLuxEnemy_Grunt::OnRenderSolidImplemented(cRendererCallbackFunctions* apFunctions)
{
    iPhysicsWorld *pPhysicsWorld = mpMap->GetPhysicsWorld();

    if(mCurrentState == eLuxEnemyState_AttackMeleeShort)
    {
        pPhysicsWorld->RenderShapeDebugGeometry(GetAttackShape(0), GetDamageShapeMatrix(cVector3f(0, 0, 1)), apFunctions->GetLowLevelGfx(),
                                                cColor(1, 0, 0, 1));
    }
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PRIVATE METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

bool cLuxEnemy_Grunt::PlayerIsDetected()
{
    if(CanSeePlayer())
    {
        return true;
    }
    else
    {
        return (DistToPlayer() < mpCharBody->GetSize().x && PlayerInFOV());
    }
}

//-----------------------------------------------------------------------

void cLuxEnemy_Grunt::OnDisableTriggers()
{
    if(mCurrentState == eLuxEnemyState_Idle)
    {
        return;
    }

    ChangeState(eLuxEnemyState_Patrol);
}

//-----------------------------------------------------------------------

float cLuxEnemy_Grunt::GetDamageMul(float afAmount, int alStrength)
{
    if(    mCurrentState == eLuxEnemyState_Idle ||
            mCurrentState == eLuxEnemyState_Wait ||
            mCurrentState == eLuxEnemyState_Patrol ||
            mCurrentState == eLuxEnemyState_Investigate)
    {
        return 1.0f;
    }
    if( mCurrentState == eLuxEnemyState_Hurt)
    {
        return 0.5f;
    }

    return 0.2f;
}

//-----------------------------------------------------------------------

void cLuxEnemy_Grunt::PatrolUpdateGoal()
{
    if(mvPatrolNodes.empty())
    {
        ////////////////////////
        //Roam: walk to a place it has not been to lately, then wait a bit (see PatrolEndOfPath).
        if(ShouldRoam())
        {
            cAINode *pRoamNode = GetRoamNode();
            if(pRoamNode)
            {
                mpPathfinder->MoveTo(pRoamNode->GetPosition());
                return;
            }
        }

        ChangeState(eLuxEnemyState_Wait);
        return;
    }

    cLuxEnemyPatrolNode* pPatrolNode = GetCurrentPatrolNode();
    const cVector3f vGoalPos = pPatrolNode->mpNode->GetPosition();

    if(mpPathfinder->MoveTo(vGoalPos) == false)
    {
        //No path was found. The pathfinder then walks in a straight line towards the goal,
        //which for a far away node means walking into walls across the map and getting stuck.
        //Only allow that when the node is close, otherwise skip to the next node.
        float fMaxDirectDist = 10.0f;
        cAINodeContainer *pContainer = mpPathfinder->GetNodeContainer();
        if(pContainer)
        {
            fMaxDirectDist = pContainer->GetMaxEdgeDistance() * 2;
        }

        if(cMath::Vector3Dist(mpCharBody->GetFeetPosition(), vGoalPos) > fMaxDirectDist)
        {
            gpBase->mpDebugHandler->AddMessage(_W("Enemy ") + cString::To16Char(msName) +
                                               _W(" found no path to patrol node ") + cString::To16Char(pPatrolNode->mpNode->GetName()) +
                                               _W(", skipping it."), false);
            mpPathfinder->Stop();
            SendMessage(eLuxEnemyMessage_EndOfPath, 0, true);
        }
    }

    /*if(OutsideStartRadius() && DistToPlayer() > mfActivationDistance * 0.5f)
    {
        ChangeState(eLuxEnemyState_GoHome);
    }
    else
    {
        cAINode * pNode = GetPatrolAroundPlayerNode();
        if(pNode)
            mpPathfinder->MoveTo(pNode->GetPosition());
        else
            ChangeState(eLuxEnemyState_Wait);
    }*/
}

//-----------------------------------------------------------------------

void cLuxEnemy_Grunt::PatrolEndOfPath()
{
    ////////////////////////
    //Roaming (no patrol nodes): short look around, then on to the next place.
    //Must not reach the auto remove below, IsAtLastPatrolNode() is true without nodes.
    if(mvPatrolNodes.empty())
    {
        mfWaitTime = cMath::RandRectf(0.5f, 2.5f);
        ChangeState(eLuxEnemyState_Wait);
        return;
    }

    if(IsAtLastPatrolNode())
    {
        if(mbIsSeenByPlayer == false && DistToPlayer() > 10 && mbAutoRemoveAtPathEnd)
        {
            SetActive(false);

            RunCallbackFunc("OnAutoDisabled");

            return;
        }
    }

    //Log("Current node: %d/%d\n", mlCurrentPatrolNode, mvPatrolNodes.size());

    cLuxEnemyPatrolNode *pNode = GetCurrentPatrolNode();
    if(pNode)
    {
        mfWaitTime = pNode->mfWaitTime;
    }
    else
    {
        mfWaitTime = 0;
    }

    ChangeState(eLuxEnemyState_Wait);

    IncCurrentPatrolNode(true);
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// SAVE DATA STUFF
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

kBeginSerialize(cLuxEnemy_Grunt_SaveData, iLuxEnemy_SaveData)

kEndSerialize()

//-----------------------------------------------------------------------

iLuxEntity_SaveData *cLuxEnemy_Grunt::CreateSaveData()
{
    return hplNew(cLuxEnemy_Grunt_SaveData, ());
}

//-----------------------------------------------------------------------

void cLuxEnemy_Grunt::SaveToSaveData(iLuxEntity_SaveData* apSaveData)
{
    //////////////////
    //Init
    super_class::SaveToSaveData(apSaveData);
    cLuxEnemy_Grunt_SaveData *pData = static_cast<cLuxEnemy_Grunt_SaveData *>(apSaveData);

    //////////////////
    //Set variables
    //kCopyToVar(pData,mbLit);
}

//-----------------------------------------------------------------------

void cLuxEnemy_Grunt::LoadFromSaveData(iLuxEntity_SaveData* apSaveData)
{
    //////////////////
    //Init
    super_class::LoadFromSaveData(apSaveData);
    cLuxEnemy_Grunt_SaveData *pData = static_cast<cLuxEnemy_Grunt_SaveData *>(apSaveData);

    //////////////////
    //Set variables

    ////////////////////////
    // Handle changed enums
    if (mCurrentState >= eLuxEnemyState_PigEnumStart)
    {
        mCurrentState = eLuxEnemyState_LastEnum;
    }
    if (mNextState >= eLuxEnemyState_PigEnumStart)
    {
        mNextState = eLuxEnemyState_LastEnum;
    }
    if (mPreviousState >= eLuxEnemyState_PigEnumStart)
    {
        mPreviousState = eLuxEnemyState_LastEnum;
    }
}

//-----------------------------------------------------------------------

void cLuxEnemy_Grunt::SetupSaveData(iLuxEntity_SaveData *apSaveData)
{
    super_class::SetupSaveData(apSaveData);
}


//-----------------------------------------------------------------------

