#include "LuxEnemyPathfinder.h"

#include "LuxEnemy.h"
#include "LuxEnemyMover.h"
#include "LuxMap.h"
#include "LuxPlayer.h"

#include <queue>
#include <functional>
#include <algorithm>

//-----------------------------------------------------------------------

//How long (seconds) until a visited node counts as fully unexplored again.
static const float gfNodeVisitForgetTime = 300.0f;

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// CONSTRUCTORS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

cLuxEnemyPathfinder::cLuxEnemyPathfinder(iLuxEnemy *apEnemy, cLuxEnemyMover *apMover)
{
    mpEnemy = apEnemy;
    mpMover = apMover;

    mbMoving = false;

    mpAStar = NULL;
    mpNodeContainer = NULL;

    mvMoveGoalPos = 0;
    mvPathEndPos = 0;
    mbPathIsPartial = false;

    mfClosestGoalDist = 0;
    mfNoProgressCount = 0;
    mfSkipCheckCount = 0;
    mlStuckSkipCount = 0;
    mfNoPathMessageCount = 0;

    mvDetourPos = 0;
    mbDetourActive = false;
    mbDetourIsGiveWay = false;
    mfDetourCount = 0;
    mfCrowdCheckCount = 0;
    mfCrowdWaitCount = 0;
    mlCrowdWaitTries = 0;

    mfTime = 0;
    mfVisitCheckCount = 0;
}

//-----------------------------------------------------------------------

cLuxEnemyPathfinder::~cLuxEnemyPathfinder()
{
    cWorld *pWorld = mpEnemy->mpMap->GetWorld();
    if(mpAStar)
    {
        pWorld->DestroyAStarHandler(mpAStar);
    }
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PUBLIC METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

void cLuxEnemyPathfinder::SetupAfterLoad(cWorld *apWorld)
{

}

//-----------------------------------------------------------------------

void cLuxEnemyPathfinder::AfterWorldLoad()
{
    cWorld *pWorld = mpEnemy->mpMap->GetWorld();

    tString sType = cString::SetFileExt(cString::GetFileName(mpEnemy->msFileName), "");
    mpNodeContainer = pWorld->CreateAINodeContainer( sType, "Default", mpEnemy->mpCharBody->GetSize(), false, 2, 6, 5.0f, 0.41f);
    if(mpNodeContainer == NULL)
    {
        Error("No node container found for enemy '%s'\n", mpEnemy->GetName().c_str());
    }

    if(mpNodeContainer)
    {
        mpAStar = pWorld->CreateAStarHandler(mpNodeContainer);
        mvNodeVisitTime.assign(mpNodeContainer->GetNodeNum(), -gfNodeVisitForgetTime);
    }
    else
    {
        mpAStar = NULL;
    }
}

//-----------------------------------------------------------------------

bool cLuxEnemyPathfinder::MoveTo(const cVector3f& avPos)
{
    ///////////////////////
    // Set up data
    iCharacterBody *pCharBody = mpEnemy->mpCharBody;

    //If another enemy is standing at the goal or already going there, go to a free spot next to it.
    cVector3f vGoal = GetUncrowdedGoal(avPos);

    //States like hunting ask for a new path to the same (moving) goal several times a second. Keep
    //going around or waiting for another enemy then, only start over when the goal really changed.
    if(mbMoving == false || cMath::Vector3Dist(vGoal, mvMoveGoalPos) > 2.0f)
    {
        ResetCrowdAvoidance();
    }

    mlstPathNodes.clear();
    mbMoving = true;
    mbPathIsPartial = false;
    mlStuckSkipCount = 0;
    mfSkipCheckCount = 0.25f;
    float fOldNoPathMessageCount = mfNoPathMessageCount;
    mfNoPathMessageCount = 0;
    ResetProgress();

    /////////////////////////////////////
    //Get the start and goal position
    cVector3f vStartPos = pCharBody->GetPosition();
    mvMoveGoalPos = vGoal;
    mvPathEndPos = mvMoveGoalPos;

    /////////////////////////////////////
    //No path finding just go straight to goal.
    if(mpAStar == NULL)
    {
        return false;
    }


    //If node is not at center, the nodes are assumed to be at feet, adjust for this!
    if(mpNodeContainer == NULL || mpNodeContainer->GetNodeIsAtCenter() == false)
    {
        vStartPos -= cVector3f(0, pCharBody->GetSize().y / 2.0f, 0);
    }

    vStartPos.y += 0.1f;

    /////////////////////////////////
    //Get the nodes of the path
    bool bRet = mpAStar->GetPath(vStartPos, mvMoveGoalPos, &mlstPathNodes, true);
    if(bRet)
    {
        return true;
    }

    /////////////////////////////////
    //Scripted route and no full path: walk straight to the node, like the original game. Stopping at
    //the closest reachable node instead ends the route early and the triggers after it are never hit
    //(Child3 in the attic of 01_mansion_01).
    if(IsOnScriptedRoute())
    {
        if(mlstPathNodes.empty() || TryBridgeNodeGap(mvMoveGoalPos) == false || mbPathIsPartial)
        {
            mlstPathNodes.clear();
            mbPathIsPartial = false;
            mvPathEndPos = mvMoveGoalPos;
            return false;
        }
        return true;
    }

    /////////////////////////////////
    //Goal could not be reached: walk to the reachable node closest to it instead.
    //(Before, the enemy walked in a straight line to the goal, which in a maze means into a wall.)
    if(mlstPathNodes.empty() == false)
    {
        //The map may only have a gap in its path nodes (a long empty corridor), go across it.
        if(TryBridgeNodeGap(mvMoveGoalPos))
        {
            return mbPathIsPartial == false;
        }

        mbPathIsPartial = true;
        mvPathEndPos = mlstPathNodes.front()->GetPosition();
        return false;
    }

    /////////////////////////////////
    //No nodes around at all. Walking straight to the goal is only ok when it is close.
    float fMaxDirectDist = mpNodeContainer ? mpNodeContainer->GetMaxEdgeDistance() * 2 : 10.0f;
    if(cMath::Vector3Dist(vStartPos, mvMoveGoalPos) <= fMaxDirectDist)
    {
        return false;
    }

    //Stay put and tell the enemy it cannot get there (same as being stuck), a little later so
    //that a state that calls MoveTo() again on end of path does not search every frame. Keep a count
    //that is already running, hunting asks for a new path more often than this and it would never end.
    mbMoving = false;
    mfNoPathMessageCount = fOldNoPathMessageCount > 0 ? fOldNoPathMessageCount : 0.5f;

    return false;
}

//-----------------------------------------------------------------------

bool cLuxEnemyPathfinder::MoveStraightTo(const cVector3f& avPos, tAIFreePathFlag alFreePathFlags)
{
    if(mpNodeContainer)
    {
        cVector3f vStart = GetFreePathStartPos();
        if(mpNodeContainer->FreePath(vStart, avPos + cVector3f(0, 0.1f, 0), -1, alFreePathFlags) == false)
        {
            return false;
        }
    }

    if(mbMoving == false || cMath::Vector3Dist(avPos, mvMoveGoalPos) > 2.0f)
    {
        ResetCrowdAvoidance();
    }

    mlstPathNodes.clear();
    mbMoving = true;
    mbPathIsPartial = false;
    mlStuckSkipCount = 0;
    mfSkipCheckCount = 0.25f;
    mfNoPathMessageCount = 0;
    ResetProgress();

    mvMoveGoalPos = avPos;
    mvPathEndPos = avPos;

    return true;
}

//-----------------------------------------------------------------------

void cLuxEnemyPathfinder::Stop()
{
    mfNoPathMessageCount = 0;
    ResetCrowdAvoidance();
    mbMoving = false;
    mbPathIsPartial = false;
    mlstPathNodes.clear();
    ResetProgress();
}

cAINode *cLuxEnemyPathfinder::GetNodeAtPos(const cVector3f &avPos, float afMinDistance, float afMaxDistance, bool abGetClosest,
        bool abPosToNodeFreePathCheck, bool abEnemyToNodeFreePathCheck,
        cAINode *apSkipNode,
        int alFreePathRayNum, tAIFreePathFlag alFreePathFlags,
        bool abSkipUsedNodes)
{
    if(mpNodeContainer == NULL)
    {
        return NULL;
    }

    float fMaxDistSqr = afMaxDistance * afMaxDistance;
    float fMinDistSqr = afMinDistance * afMinDistance;

    int i = cMath::RandRectl(0, mpNodeContainer->GetNodeNum() - 1);
    int lCount = 0;

    float fClosestDistSqr = fMaxDistSqr * 10;
    cAINode *pRetNode = NULL;

    std::vector<cAINode *> vNodesInDistance;

    tIntVec vEnemyListIDs;
    bool bEnemyListIDsSetup = false;

    //Log("-------------\nIterating nodes.Pos: (%s)\n-------------\n", avPos.ToString().c_str());
    cAINodeIterator startNodeIt =  mpNodeContainer->GetNodeIterator(avPos, afMaxDistance);
    while(startNodeIt.HasNext())
    {
        cAINode *pNode = startNodeIt.Next();

        if(pNode == apSkipNode)
        {
            continue;
        }
        if(abSkipUsedNodes && mpEnemy->mpMap->AINodeIsUsedAsGoal(pNode))
        {
            continue;
        }


        float fDistSqr = cMath::Vector3DistSqr(pNode->GetPosition(), avPos);

        //Log(" %s dist: %f. pos: (%s)\n", pNode->GetName().c_str(), sqrtf(fDistSqr), pNode->GetPosition().ToString().c_str());


        ////////////////////
        // Check if within distance
        if(fDistSqr > fMaxDistSqr || fDistSqr < fMinDistSqr)
        {
            //Log("Not inside min and max dist!\n");
            continue;
        }

        ////////////////////////////////
        // Check if closest
        if(abGetClosest)
        {
            if(fDistSqr > fClosestDistSqr)
            {
                //Log("Not closest!\n");
                continue;
            }
        }

        ///////////////////////////////////
        //Check if there is a free path from pos to node
        //(The ray count used to be passed as the flags too. With the default -1 every flag was set,
        //static and dynamic bodies were skipped, and the check never saw any walls.)
        if(    abPosToNodeFreePathCheck &&
                mpNodeContainer->FreePath(avPos, pNode->GetPosition(), alFreePathRayNum, alFreePathFlags) == false)
        {
            //Log("Not free path from pps!\n");
            continue;
        }

        ///////////////////////////////////
        //Check if the enemy can get to the node. A straight free path is fine, but in a maze nodes are
        //rarely in sight, so also accept nodes connected to the enemy's nodes (the path finder takes care
        //of the way there). Without this, searching for the player in a maze found no nodes at all.
        if(    abEnemyToNodeFreePathCheck &&
                mpNodeContainer->FreePath(GetFreePathStartPos(), pNode->GetPosition(), alFreePathRayNum, alFreePathFlags) == false &&
                NodeIsConnectedToEnemy(pNode, vEnemyListIDs, bEnemyListIDsSetup) == false)
        {
            //Log("Not free path from enemy!\n");
            continue;
        }

        //If not getting closest, to an array to do a random
        if(abGetClosest == false)
        {
            vNodesInDistance.push_back(pNode);
        }

        pRetNode = pNode;
        fClosestDistSqr = fDistSqr;
    }

    if(abGetClosest == false && vNodesInDistance.empty() == false)
    {
        int lIdx = cMath::RandRectl(0, (int)vNodesInDistance.size() - 1);
        return vNodesInDistance[lIdx];
    }


    return pRetNode;
}

//-----------------------------------------------------------------------

bool cLuxEnemyPathfinder::CalcPathDistances(std::vector<float> &avDistances, float afMaxDist)
{
    if(mpNodeContainer == NULL)
    {
        avDistances.clear();
        return false;
    }

    int lNodeNum = mpNodeContainer->GetNodeNum();
    avDistances.assign(lNodeNum, -1.0f);

    typedef std::pair<float, int> tDistIdxPair;
    std::priority_queue<tDistIdxPair, std::vector<tDistIdxPair>, std::greater<tDistIdxPair> > queueOpen;

    ///////////////////////////
    //Start nodes: the ones the enemy can walk straight to. Like A*, use one ray if none with the full body.
    cVector3f vStart = GetFreePathStartPos();
    float fMaxStartDist = mpNodeContainer->GetMaxEdgeDistance() * 2;
    float fMaxHeight = mpNodeContainer->GetMaxHeight() * 1.5f;

    for(int lPass = 0; lPass < 2 && queueOpen.empty(); ++lPass)
    {
        int lRayNum = lPass == 0 ? -1 : 1;
        float fRadius = lPass == 0 ? fMaxStartDist : fMaxStartDist * 1.5f;

        cAINodeIterator nodeIt = mpNodeContainer->GetNodeIterator(vStart, fRadius);
        while(nodeIt.HasNext())
        {
            cAINode *pNode = nodeIt.Next();
            float fDist = cMath::Vector3Dist(vStart, pNode->GetPosition());
            if(fDist > fRadius || std::fabs(vStart.y - pNode->GetPosition().y) > fMaxHeight)
            {
                continue;
            }
            if(mpNodeContainer->FreePath(vStart, pNode->GetPosition(), lRayNum, eAIFreePathFlag_SkipDynamic) == false)
            {
                continue;
            }

            int lIdx = pNode->GetIndex();
            if(lIdx < 0 || lIdx >= lNodeNum)
            {
                continue;
            }
            if(avDistances[lIdx] < 0 || fDist < avDistances[lIdx])
            {
                avDistances[lIdx] = fDist;
                queueOpen.push(tDistIdxPair(fDist, lIdx));
            }
        }
    }

    if(queueOpen.empty())
    {
        return false;
    }

    ///////////////////////////
    //Dijkstra over the node graph
    std::vector<char> vDone(lNodeNum, 0);
    while(queueOpen.empty() == false)
    {
        tDistIdxPair current = queueOpen.top();
        queueOpen.pop();

        int lIdx = current.second;
        if(vDone[lIdx])
        {
            continue;
        }
        vDone[lIdx] = 1;

        cAINode *pNode = mpNodeContainer->GetNode(lIdx);
        for(int i = 0; i < pNode->GetEdgeNum(); ++i)
        {
            cAINodeEdge *pEdge = pNode->GetEdge(i);
            int lChildIdx = pEdge->mpNode->GetIndex();
            if(lChildIdx < 0 || lChildIdx >= lNodeNum || vDone[lChildIdx])
            {
                continue;
            }

            float fHeight = 1 + std::fabs(pEdge->mpNode->GetPosition().y - pNode->GetPosition().y);
            float fDist = current.first + pEdge->mfDistance * fHeight;
            if(fDist > afMaxDist)
            {
                continue;
            }

            if(avDistances[lChildIdx] < 0 || fDist < avDistances[lChildIdx])
            {
                avDistances[lChildIdx] = fDist;
                queueOpen.push(tDistIdxPair(fDist, lChildIdx));
            }
        }
    }

    //Start nodes further than the max were added anyway, remove those.
    for(int i = 0; i < lNodeNum; ++i)
    {
        if(avDistances[i] > afMaxDist)
        {
            avDistances[i] = -1;
        }
    }

    return true;
}

//-----------------------------------------------------------------------

cAINode *cLuxEnemyPathfinder::GetRoamNode(float afMinPathDist, float afMaxPathDist, const cVector3f *apBiasPos, float afBiasAmount)
{
    std::vector<float> vDistances;
    if(CalcPathDistances(vDistances, afMaxPathDist) == false)
    {
        return NULL;
    }

    cAINode *pBestNode = NULL;
    float fBestScore = -99999.0f;

    for(size_t i = 0; i < vDistances.size(); ++i)
    {
        float fDist = vDistances[i];
        if(fDist < afMinPathDist)
        {
            continue; //Also skips the unreachable (-1)
        }

        cAINode *pNode = mpNodeContainer->GetNode((int)i);
        if(mpEnemy->mpMap->AINodeIsUsedAsGoal(pNode))
        {
            continue;
        }

        float fFreshness = GetNodeVisitFreshness(pNode);

        //Mostly unexplored nodes, with some randomness so the enemy is not predictable.
        float fScore = fFreshness * 2.0f + cMath::RandRectf(0, 1);

        //A dead end the enemy has already looked into is not worth going back to soon.
        if(GetNeighbourCount(pNode) <= 1)
        {
            fScore -= (1.0f - fFreshness) * 1.5f;
        }

        if(apBiasPos)
        {
            float fBiasDist = cMath::Vector3Dist(pNode->GetPosition(), *apBiasPos);
            fScore += afBiasAmount * (1.0f - cMath::Min(fBiasDist / 40.0f, 1.0f));
        }

        if(fScore > fBestScore)
        {
            fBestScore = fScore;
            pBestNode = pNode;
        }
    }

    return pBestNode;
}

//-----------------------------------------------------------------------

cAINode *cLuxEnemyPathfinder::GetReachableNodeNearPos(const cVector3f &avPos, float afMinDist, float afMaxDist, float afMaxPathDist)
{
    std::vector<float> vDistances;
    if(CalcPathDistances(vDistances, afMaxPathDist) == false)
    {
        return NULL;
    }

    cAINode *pBestNode = NULL;
    float fBestScore = -99999.0f;

    cAINodeIterator nodeIt = mpNodeContainer->GetNodeIterator(avPos, afMaxDist);
    while(nodeIt.HasNext())
    {
        cAINode *pNode = nodeIt.Next();

        float fDist = cMath::Vector3Dist(pNode->GetPosition(), avPos);
        if(fDist < afMinDist || fDist > afMaxDist)
        {
            continue;
        }

        int lIdx = pNode->GetIndex();
        if(lIdx < 0 || lIdx >= (int)vDistances.size() || vDistances[lIdx] < 0)
        {
            continue;
        }

        if(mpEnemy->mpMap->AINodeIsUsedAsGoal(pNode))
        {
            continue;
        }

        float fScore = GetNodeVisitFreshness(pNode) * 1.5f + cMath::RandRectf(0, 1) - 0.5f * (vDistances[lIdx] / afMaxPathDist);
        if(fScore > fBestScore)
        {
            fBestScore = fScore;
            pBestNode = pNode;
        }
    }

    return pBestNode;
}

//-----------------------------------------------------------------------

cAINode *cLuxEnemyPathfinder::GetClosestReachableNode(const cVector3f &avPos, float afMaxDist, float afMaxPathDist, cAINode *apSkipNode)
{
    std::vector<float> vDistances;
    if(CalcPathDistances(vDistances, afMaxPathDist) == false)
    {
        return NULL;
    }

    cAINode *pBestNode = NULL;
    float fBestDist = 0;

    for(size_t i = 0; i < vDistances.size(); ++i)
    {
        if(vDistances[i] < 0)
        {
            continue;
        }

        cAINode *pNode = mpNodeContainer->GetNode((int)i);
        if(pNode == apSkipNode)
        {
            continue;
        }

        const cVector3f &vNodePos = pNode->GetPosition();
        float fDist = cMath::Vector2Dist(cVector2f(vNodePos.x, vNodePos.z), cVector2f(avPos.x, avPos.z)) +
                      std::fabs(vNodePos.y - avPos.y) * 2.0f;

        if(pBestNode == NULL || fDist < fBestDist)
        {
            pBestNode = pNode;
            fBestDist = fDist;
        }
    }

    if(pBestNode == NULL || fBestDist > afMaxDist)
    {
        return NULL;
    }

    return pBestNode;
}

//-----------------------------------------------------------------------

float cLuxEnemyPathfinder::GetNodeVisitFreshness(cAINode *apNode)
{
    int lIdx = apNode->GetIndex();
    if(lIdx < 0 || lIdx >= (int)mvNodeVisitTime.size())
    {
        return 1;
    }

    float fAge = mfTime - mvNodeVisitTime[lIdx];
    return cMath::Clamp(fAge / gfNodeVisitForgetTime, 0.0f, 1.0f);
}

//-----------------------------------------------------------------------

void cLuxEnemyPathfinder::OnUpdate(double adFixedDelta)
{
    mfTime += (float)adFixedDelta;
    UpdateVisitedNodes(adFixedDelta);

    if(mfNoPathMessageCount > 0)
    {
        mfNoPathMessageCount -= (float)adFixedDelta;
        if(mfNoPathMessageCount <= 0)
        {
            mfNoPathMessageCount = 0;
            mpEnemy->SendMessage(eLuxEnemyMessage_EndOfPath, 0, false, 0, 0, 1);
        }
    }

    UpdateMoving(adFixedDelta);
}


//-----------------------------------------------------------------------

void cLuxEnemyPathfinder::OnRenderSolid(cRendererCallbackFunctions* apFunctions)
{
    if(mpNodeContainer == NULL)
    {
        return;
    }

    ///////////////////////
    //Render all nodes
    for(int i = 0; i < mpNodeContainer->GetNodeNum(); ++i)
    {
        cAINode *pNode = mpNodeContainer->GetNode(i);

        apFunctions->GetLowLevelGfx()->DrawSphere(pNode->GetPosition(), 0.3f, cColor(0.4f, 1));

        for(int j = 0; j < pNode->GetEdgeNum(); ++j)
        {
            cAINodeEdge *pEdge = pNode->GetEdge(j);

            apFunctions->GetLowLevelGfx()->DrawLine(pNode->GetPosition(), pEdge->mpNode->GetPosition(), cColor(0.4f, 0.4f, 0.4f, 1));
        }
    }

    ///////////////////////
    //Render current goal position
    if(mbMoving == false)
    {
        return;
    }

    //////////////////////////////
    //GoalPos
    cVector3f vGoalPos = mvPathEndPos;
    if(mpNodeContainer->GetNodeIsAtCenter() == false)
    {
        vGoalPos += cVector3f(0, mpNodeContainer->GetCollideSize().y / 2, 0);
    }

    //Partial paths (goal could not be reached) are drawn in orange.
    cColor pathColor = mbPathIsPartial ? cColor(1, 0.5f, 0) : cColor(1, 0, 1);

    apFunctions->GetLowLevelGfx()->DrawSphere(vGoalPos, 0.2f, pathColor);
    cVector3f vLastVec = vGoalPos;

    //////////////////////////////
    //Nodes
    tAINodeListIt it = mlstPathNodes.begin();
    for(; it != mlstPathNodes.end(); ++it)
    {
        cAINode *pNode = *it;

        cVector3f vNodePos = pNode->GetPosition();
        if(mpNodeContainer->GetNodeIsAtCenter() == false)
        {
            vNodePos += cVector3f(0, mpNodeContainer->GetCollideSize().y / 2, 0);
        }

        apFunctions->GetLowLevelGfx()->DrawSphere(vNodePos, 0.2f, pathColor);
        apFunctions->GetLowLevelGfx()->DrawLine(vLastVec, vNodePos, pathColor);

        vLastVec = vNodePos;
    }

    //////////////////////////////
    //Start pos
    cVector3f vStartPos = mpEnemy->mpCharBody->GetPosition();
    //if(mpContainer->GetNodeIsAtCenter()==false){
    //vStartPos += cVector3f(0,mpContainer->GetCollideSize().y/2, 0);
    //}
    apFunctions->GetLowLevelGfx()->DrawSphere(vStartPos, 0.2f, pathColor);
    apFunctions->GetLowLevelGfx()->DrawLine(vLastVec, vStartPos, pathColor);


}

cVector3f cLuxEnemyPathfinder::GetNextGoalPos()
{
    if(mlstPathNodes.empty())
    {
        return mvPathEndPos;
    }
    else
    {
        cAINode *pCurrentNode = mlstPathNodes.back();
        return pCurrentNode->GetPosition();
    }
}

const cVector3f &cLuxEnemyPathfinder::GetFinalGoalPos()
{
    return mvMoveGoalPos;
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PRIVATE METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

void cLuxEnemyPathfinder::UpdateMoving(double adFixedDelta)
{
    if(mbMoving == false)
    {
        return;
    }

    iCharacterBody *pCharBody = mpEnemy->mpCharBody;

    cBoundingVolume tempBV; //= *pCharBody->GetCurrentBody()->GetBoundingVolume();
    cVector3f vBodySize = pCharBody->GetSize();
    float pathNodeReachedCheckVolumeXZScaleFactor = mpEnemy->GetPathNodeReachedCheckVolumeScaleFactor();
    tempBV.SetSize(cVector3f(vBodySize.x*pathNodeReachedCheckVolumeXZScaleFactor, vBodySize.y*1.2f+0.45f, vBodySize.z*pathNodeReachedCheckVolumeXZScaleFactor));
    tempBV.SetPosition(pCharBody->GetPosition() - cVector3f(0, vBodySize.y * 0.1f, 0));

    /////////////////////////////////////////
    //Cut corners: if the node after the current one can be walked to directly, skip the current one.
    mfSkipCheckCount -= (float)adFixedDelta;
    if(mfSkipCheckCount <= 0)
    {
        mfSkipCheckCount = 0.25f;
        TrySkipToNextGoal();
    }

    /////////////////////////////////////////
    //Other enemies in the way
    mfCrowdCheckCount -= (float)adFixedDelta;
    if(mfCrowdCheckCount <= 0)
    {
        mfCrowdCheckCount = 0.2f;
        UpdateCrowdAvoidance();
        if(mbMoving == false)
        {
            return; //Stopped next to another enemy that was standing at the goal.
        }
    }

    //Waiting for another enemy to pass or move on: stand still.
    if(mfCrowdWaitCount > 0)
    {
        mfCrowdWaitCount -= (float)adFixedDelta;
        ResetProgress();
        return;
    }

    //Going around another enemy (or stepping aside for one): walk to that point first, then go on
    //with the path. The node checks below are skipped meanwhile.
    if(mbDetourActive)
    {
        mfDetourCount -= (float)adFixedDelta;

        cVector3f vFeet = pCharBody->GetFeetPosition();
        float fDetourDist2D = cMath::Vector2Dist(cVector2f(mvDetourPos.x, mvDetourPos.z), cVector2f(vFeet.x, vFeet.z));
        bool bStuck = mpMover->GetStuckCounterIsAtMax();

        if(fDetourDist2D < 0.5f || mfDetourCount <= 0 || bStuck)
        {
            if(bStuck)
            {
                mpMover->ResetStuckCounter();
            }
            if(mbDetourIsGiveWay && fDetourDist2D < 0.5f)
            {
                mfCrowdWaitCount = 1.5f;
            }
            mbDetourActive = false;
            mbDetourIsGiveWay = false;
        }
        else
        {
            mpMover->MoveToPos(mvDetourPos);
            ResetProgress();
            return;
        }
    }

    /////////////////////////////////////////
    //Get the position to move towards.
    cVector3f vGoal = GetNextGoalPos();

    ////////////////////////////////
    // Move to the position
    mpMover->MoveToPos(vGoal);

    ////////////////////////////////
    //Check if the enemy is circling around the node without getting closer. This happens when the
    //node is inside its turning circle (fast enemies, slow turning), and it would spin around it
    //for a long time. If it has been close for a while without getting any closer, count it as reached.
    cVector3f vFeetPos = pCharBody->GetFeetPosition();
    float fGoalDist2D = cMath::Vector2Dist(cVector2f(vGoal.x, vGoal.z), cVector2f(vFeetPos.x, vFeetPos.z));
    if(fGoalDist2D < mfClosestGoalDist - 0.05f)
    {
        mfClosestGoalDist = fGoalDist2D;
        mfNoProgressCount = 0;
    }
    else
    {
        mfNoProgressCount += (float)adFixedDelta;
    }

    float fOrbitRadius = cMath::Max(1.25f, vBodySize.x * 2.5f);
    float fNoProgressTime = 0.75f;
    if(mlstPathNodes.empty() && IsOnScriptedRoute())
    {
        //The end of a scripted route often has a trigger area. Don't count it as reached from meters
        //away because the enemy slides along something, use the distance and time of the original game.
        fOrbitRadius = sqrtf(vBodySize.x * 1.5f);
        fNoProgressTime = 2.5f;
    }
    bool bCloseWithoutProgress = fGoalDist2D < fOrbitRadius && mfNoProgressCount > fNoProgressTime;
    bool bGoalOnSameLevel = std::fabs(vGoal.y - vFeetPos.y) < vBodySize.y;
    bool bCirclingNode = bCloseWithoutProgress && bGoalOnSameLevel;

    //The goal is right above or below (on another floor, e.g. a sound from the floor below). The
    //reached check never fires and the direction to the goal flips around every update, so the enemy
    //would spin on the spot forever. It can't get there by walking around here, so give it up.
    bool bGoalAboveOrBelow = bCloseWithoutProgress && bGoalOnSameLevel == false && mfNoProgressCount > 1.5f;

    ////////////////////////////////
    //Check if node is reached
    if(bCirclingNode || cMath::CheckPointInBVIntersection(vGoal, tempBV))
    {
        if(mlstPathNodes.empty())
        {
            EndPath(true);
        }
        else
        {
            mlstPathNodes.pop_back(); //Go to next node next update.
            ResetProgress();
        }
    }
    ////////////////////////////////
    //Goal on another floor: try the next node, else end the path as not reachable.
    else if(bGoalAboveOrBelow)
    {
        if(mlstPathNodes.size() >= 2)
        {
            mlstPathNodes.pop_back();
            ResetProgress();
        }
        else
        {
            EndPath(false);
        }
    }
    ////////////////////////////////
    //Check if stuck
    else if(mpMover->GetStuckCounterIsAtMax())
    {
        mpMover->ResetStuckCounter();

        //Something is in the way of the current node (a prop, a corner of a wall). Try going for
        //the next one a couple of times before giving up.
        if(mlstPathNodes.size() >= 2 && mlStuckSkipCount < 2)
        {
            ++mlStuckSkipCount;
            mlstPathNodes.pop_back();
            ResetProgress();
        }
        else
        {
            EndPath(false);
        }
    }
}

//-----------------------------------------------------------------------

void cLuxEnemyPathfinder::EndPath(bool abReachedGoal)
{
    bool bPartial = mbPathIsPartial;

    //Stop moving. Before, a stuck enemy kept walking straight towards the goal with an empty path,
    //which in a maze meant pushing into a wall until it was stuck again.
    mbMoving = false;
    mbPathIsPartial = false;
    mlstPathNodes.clear();
    ResetProgress();
    ResetCrowdAvoidance();

    //Value 1 = could not get to the goal (stuck, or the end of a partial path).
    if(abReachedGoal && bPartial == false)
    {
        mpEnemy->SendMessage(eLuxEnemyMessage_EndOfPath);
    }
    else
    {
        mpEnemy->SendMessage(eLuxEnemyMessage_EndOfPath, 0, false, 0, 0, 1);
    }
}

//-----------------------------------------------------------------------

static float DistToSegment2D(const cVector3f &avPos, const cVector3f &avStart, const cVector3f &avEnd)
{
    cVector2f vPos(avPos.x, avPos.z);
    cVector2f vStart(avStart.x, avStart.z);
    cVector2f vSeg(avEnd.x - avStart.x, avEnd.z - avStart.z);

    float fSegLengthSqr = vSeg.x * vSeg.x + vSeg.y * vSeg.y;
    float fT = 0;
    if(fSegLengthSqr > 0.0001f)
    {
        fT = ((vPos.x - vStart.x) * vSeg.x + (vPos.y - vStart.y) * vSeg.y) / fSegLengthSqr;
        fT = cMath::Clamp(fT, 0.0f, 1.0f);
    }

    return cMath::Vector2Dist(vPos, vStart + vSeg * fT);
}

//-----------------------------------------------------------------------

void cLuxEnemyPathfinder::ResetCrowdAvoidance()
{
    mbDetourActive = false;
    mbDetourIsGiveWay = false;
    mfDetourCount = 0;
    mfCrowdCheckCount = 0.2f;
    mfCrowdWaitCount = 0;
    mlCrowdWaitTries = 0;
}

//-----------------------------------------------------------------------

bool cLuxEnemyPathfinder::OtherEnemyCanBeAvoided(iLuxEnemy *apOther)
{
    return  apOther != mpEnemy && apOther->IsActive() && apOther->mbDisabled == false &&
            apOther->mfHealth > 0 && apOther->mpCharBody && apOther->mpPathfinder;
}

//-----------------------------------------------------------------------

bool cLuxEnemyPathfinder::SpotIsTakenByOtherEnemy(const cVector3f &avPos)
{
    float fMyRadius = mpEnemy->mpCharBody->GetSize().x * 0.5f;

    cLuxEnemyIterator it = mpEnemy->mpMap->GetEnemyIterator();
    while(it.HasNext())
    {
        iLuxEnemy *pOther = it.Next();
        if(OtherEnemyCanBeAvoided(pOther) == false)
        {
            continue;
        }

        float fSpace = fMyRadius + pOther->mpCharBody->GetSize().x * 0.5f + 0.3f;

        //Standing there
        cVector3f vFeet = pOther->mpCharBody->GetFeetPosition();
        if(    std::fabs(vFeet.y - avPos.y) < 1.5f &&
                cMath::Vector2Dist(cVector2f(vFeet.x, vFeet.z), cVector2f(avPos.x, avPos.z)) < fSpace)
        {
            return true;
        }

        //Going there
        cLuxEnemyPathfinder *pOtherPathfinder = pOther->mpPathfinder;
        if(pOtherPathfinder->mbMoving)
        {
            const cVector3f &vEnd = pOtherPathfinder->mvPathEndPos;
            if(    std::fabs(vEnd.y - avPos.y) < 1.5f &&
                    cMath::Vector2Dist(cVector2f(vEnd.x, vEnd.z), cVector2f(avPos.x, avPos.z)) < fSpace)
            {
                return true;
            }
        }
    }

    return false;
}

//-----------------------------------------------------------------------

cVector3f cLuxEnemyPathfinder::GetUncrowdedGoal(const cVector3f &avGoal)
{
    if(mpNodeContainer == NULL)
    {
        return avGoal;
    }

    //Scripts often send several enemies to the same node, with a small trigger area at the end of the
    //route. They must go to the exact node or they never touch it.
    if(IsOnScriptedRoute())
    {
        return avGoal;
    }

    //Chasing the player: everyone wants to get to the player, that is how it should be.
    cVector3f vPlayerPos = gpBase->mpPlayer->GetCharacterBody()->GetFeetPosition();
    if(cMath::Vector3Dist(avGoal, vPlayerPos) < 3.0f)
    {
        return avGoal;
    }

    if(SpotIsTakenByOtherEnemy(avGoal) == false)
    {
        return avGoal;
    }

    ////////////////////////////
    //The closest free node next to the goal, in sight of it and on the same level.
    const float fMaxDist = 6.0f;
    float fMaxHeight = mpNodeContainer->GetMaxHeight() * 1.5f + 0.1f;

    cAINode *pBestNode = NULL;
    float fBestDist = 0;

    cAINodeIterator nodeIt = mpNodeContainer->GetNodeIterator(avGoal, fMaxDist);
    while(nodeIt.HasNext())
    {
        cAINode *pNode = nodeIt.Next();

        float fDist = cMath::Vector3Dist(pNode->GetPosition(), avGoal);
        if(fDist > fMaxDist || std::fabs(pNode->GetPosition().y - avGoal.y) > fMaxHeight)
        {
            continue;
        }
        if(pBestNode && fDist >= fBestDist)
        {
            continue;
        }
        if(SpotIsTakenByOtherEnemy(pNode->GetPosition()))
        {
            continue;
        }
        if(mpNodeContainer->FreePath(avGoal + cVector3f(0, 0.1f, 0), pNode->GetPosition(), 1, eAIFreePathFlag_SkipDynamic) == false)
        {
            continue;
        }

        pBestNode = pNode;
        fBestDist = fDist;
    }

    return pBestNode ? pBestNode->GetPosition() : avGoal;
}

//-----------------------------------------------------------------------

void cLuxEnemyPathfinder::UpdateCrowdAvoidance()
{
    if(mbDetourActive || mfCrowdWaitCount > 0)
    {
        return;
    }

    //Must get all the way to the nodes, see GetUncrowdedGoal.
    if(IsOnScriptedRoute())
    {
        return;
    }

    iCharacterBody *pCharBody = mpEnemy->mpCharBody;
    cVector3f vFeet = pCharBody->GetFeetPosition();
    cVector3f vTarget = GetNextGoalPos();

    cVector3f vDir(vTarget.x - vFeet.x, 0, vTarget.z - vFeet.z);
    float fTargetDist = vDir.Length();
    if(fTargetDist < 0.3f)
    {
        return;
    }
    vDir = vDir / fTargetDist;
    cVector3f vRight(-vDir.z, 0, vDir.x);

    float fMyRadius = pCharBody->GetSize().x * 0.5f;

    ////////////////////////////
    //Find the closest other enemy in the way to the next node
    iLuxEnemy *pBlocker = NULL;
    float fBlockerAlong = 0;
    float fBlockerSide = 0;

    cLuxEnemyIterator it = mpEnemy->mpMap->GetEnemyIterator();
    while(it.HasNext())
    {
        iLuxEnemy *pOther = it.Next();
        if(OtherEnemyCanBeAvoided(pOther) == false)
        {
            continue;
        }

        cVector3f vOtherFeet = pOther->mpCharBody->GetFeetPosition();
        if(std::fabs(vOtherFeet.y - vFeet.y) > 1.5f)
        {
            continue;
        }

        float fOtherRadius = pOther->mpCharBody->GetSize().x * 0.5f;
        cVector3f vToOther(vOtherFeet.x - vFeet.x, 0, vOtherFeet.z - vFeet.z);

        float fAlong = cMath::Vector3Dot(vToOther, vDir);
        float fReach = cMath::Min(fTargetDist + fOtherRadius, 1.5f + fMyRadius + fOtherRadius);
        if(fAlong <= 0 || fAlong > fReach)
        {
            continue;
        }

        cVector3f vLateral = vToOther - vDir * fAlong;
        if(vLateral.Length() >= fMyRadius + fOtherRadius + 0.15f)
        {
            continue;
        }

        if(pBlocker == NULL || fAlong < fBlockerAlong)
        {
            pBlocker = pOther;
            fBlockerAlong = fAlong;
            fBlockerSide = cMath::Vector3Dot(vLateral, vRight);
        }
    }

    if(pBlocker == NULL)
    {
        mlCrowdWaitTries = 0;
        return;
    }

    iCharacterBody *pOtherBody = pBlocker->mpCharBody;
    float fOtherRadius = pOtherBody->GetSize().x * 0.5f;
    cVector3f vOtherFeet = pOtherBody->GetFeetPosition();

    bool bOtherMoving = pBlocker->mpPathfinder->mbMoving && pBlocker->mpPathfinder->mfCrowdWaitCount <= 0 &&
                        std::fabs(pOtherBody->GetMoveSpeed(eCharDir_Forward)) > 0.2f;

    cVector3f vOtherDir = pOtherBody->GetForward();
    vOtherDir.y = 0;
    if(vOtherDir.SqrLength() > 0.0001f)
    {
        vOtherDir.Normalize();
    }

    ////////////////////////////
    //Going the same way: follow it, wait a moment if too close.
    if(bOtherMoving && cMath::Vector3Dot(vOtherDir, vDir) > 0.5f)
    {
        if(fBlockerAlong < fMyRadius + fOtherRadius + 0.5f)
        {
            mfCrowdWaitCount = 0.25f;
        }
        return;
    }

    ////////////////////////////
    //Standing still or coming this way: walk around it if there is room.
    //Oncoming enemies both pass on their right, so they don't step into each other. A standing one is
    //passed on the side it is not leaning to.
    float fOffset = fMyRadius + fOtherRadius + 0.4f;
    float fFirstSide = bOtherMoving ? 1.0f : (fBlockerSide > 0 ? -1.0f : 1.0f);
    cVector3f vStart = GetFreePathStartPos();

    for(int i = 0; i < 2; ++i)
    {
        float fSide = i == 0 ? fFirstSide : -fFirstSide;
        cVector3f vPos = vOtherFeet + vRight * (fSide * fOffset);
        vPos.y = vFeet.y;

        cVector3f vCheckPos = vPos + cVector3f(0, 0.1f, 0);
        if(    mpNodeContainer &&
                mpNodeContainer->FreePath(vStart, vCheckPos, -1, eAIFreePathFlag_SkipCharacters) &&
                mpNodeContainer->FreePath(vCheckPos, vTarget, -1, eAIFreePathFlag_SkipCharacters))
        {
            mvDetourPos = vPos;
            mbDetourActive = true;
            mbDetourIsGiveWay = false;
            mfDetourCount = 3.0f;
            return;
        }
    }

    ////////////////////////////
    //No room to pass.

    //It is standing where this enemy is going: that is close enough, stop here.
    if(    bOtherMoving == false && mlstPathNodes.size() <= 1 &&
            cMath::Vector2Dist(cVector2f(vOtherFeet.x, vOtherFeet.z), cVector2f(mvPathEndPos.x, mvPathEndPos.z)) < fMyRadius + fOtherRadius + 1.5f)
    {
        EndPath(true);
        return;
    }

    //Tight spot, like a corridor. Wait a little for it to move on, and when two enemies meet head on,
    //the one with the higher id steps aside to the closest node out of the other's way. After waiting
    //a few times, just go on (they will push past each other).
    if(mlCrowdWaitTries >= 6)
    {
        return;
    }
    ++mlCrowdWaitTries;

    if(bOtherMoving && mpEnemy->GetID() > pBlocker->GetID() && TryToGiveWay(pBlocker))
    {
        return;
    }

    mfCrowdWaitCount = 0.5f;
}

//-----------------------------------------------------------------------

bool cLuxEnemyPathfinder::TryToGiveWay(iLuxEnemy *apOther)
{
    if(mpNodeContainer == NULL)
    {
        return false;
    }

    ////////////////////////////
    //The way the other enemy is going: from where it is, along its nodes, to where its path ends.
    cLuxEnemyPathfinder *pOtherPathfinder = apOther->mpPathfinder;
    std::vector<cVector3f> vOtherWay;
    vOtherWay.push_back(apOther->mpCharBody->GetFeetPosition());
    for(tAINodeList::reverse_iterator it = pOtherPathfinder->mlstPathNodes.rbegin(); it != pOtherPathfinder->mlstPathNodes.rend(); ++it)
    {
        vOtherWay.push_back((*it)->GetPosition());
    }
    vOtherWay.push_back(pOtherPathfinder->mvPathEndPos);

    float fClearance = mpEnemy->mpCharBody->GetSize().x * 0.5f + apOther->mpCharBody->GetSize().x * 0.5f + 0.4f;

    ////////////////////////////
    //The closest node that is out of that way, can be walked to directly and is free.
    cVector3f vFeet = mpEnemy->mpCharBody->GetFeetPosition();
    cVector3f vStart = GetFreePathStartPos();
    const float fMaxDist = 5.0f;
    float fMaxHeight = mpNodeContainer->GetMaxHeight() * 1.5f + 0.1f;

    cAINode *pBestNode = NULL;
    float fBestDist = 0;

    cAINodeIterator nodeIt = mpNodeContainer->GetNodeIterator(vFeet, fMaxDist);
    while(nodeIt.HasNext())
    {
        cAINode *pNode = nodeIt.Next();
        const cVector3f &vNodePos = pNode->GetPosition();

        float fDist = cMath::Vector3Dist(vNodePos, vFeet);
        if(fDist < 0.5f || fDist > fMaxDist || std::fabs(vNodePos.y - vFeet.y) > fMaxHeight)
        {
            continue;
        }
        if(pBestNode && fDist >= fBestDist)
        {
            continue;
        }

        bool bInTheWay = false;
        for(size_t i = 0; i + 1 < vOtherWay.size(); ++i)
        {
            if(DistToSegment2D(vNodePos, vOtherWay[i], vOtherWay[i + 1]) < fClearance)
            {
                bInTheWay = true;
                break;
            }
        }
        if(bInTheWay || SpotIsTakenByOtherEnemy(vNodePos))
        {
            continue;
        }
        if(mpNodeContainer->FreePath(vStart, vNodePos, -1, eAIFreePathFlag_SkipCharacters) == false)
        {
            continue;
        }

        pBestNode = pNode;
        fBestDist = fDist;
    }

    if(pBestNode == NULL)
    {
        return false;
    }

    mvDetourPos = pBestNode->GetPosition();
    mbDetourActive = true;
    mbDetourIsGiveWay = true;
    mfDetourCount = 4.0f;

    return true;
}

//-----------------------------------------------------------------------

void cLuxEnemyPathfinder::ResetProgress()
{
    mfClosestGoalDist = 99999.0f;
    mfNoProgressCount = 0;
}

//-----------------------------------------------------------------------

void cLuxEnemyPathfinder::UpdateVisitedNodes(double adFixedDelta)
{
    if(mpNodeContainer == NULL || mvNodeVisitTime.empty())
    {
        return;
    }

    mfVisitCheckCount -= (float)adFixedDelta;
    if(mfVisitCheckCount > 0)
    {
        return;
    }
    mfVisitCheckCount = 0.5f;

    //Nodes within a couple of meters count as visited. No free path check, nodes behind a thin wall
    //get marked too, which is ok for "have I been around here".
    const float fRadius = 2.5f;
    cVector3f vPos = mpEnemy->mpCharBody->GetFeetPosition();

    cAINodeIterator nodeIt = mpNodeContainer->GetNodeIterator(vPos, fRadius);
    while(nodeIt.HasNext())
    {
        cAINode *pNode = nodeIt.Next();
        int lIdx = pNode->GetIndex();
        if(lIdx < 0 || lIdx >= (int)mvNodeVisitTime.size())
        {
            continue;
        }
        if(cMath::Vector3DistSqr(pNode->GetPosition(), vPos) <= fRadius * fRadius)
        {
            mvNodeVisitTime[lIdx] = mfTime;
        }
    }
}

//-----------------------------------------------------------------------

int cLuxEnemyPathfinder::GetNeighbourCount(cAINode *apNode)
{
    //Edges to nodes at the same spot (patrol nodes on top of general nodes) do not lead anywhere.
    int lCount = 0;
    for(int i = 0; i < apNode->GetEdgeNum(); ++i)
    {
        if(apNode->GetEdge(i)->mfDistance > 0.01f)
        {
            ++lCount;
        }
    }
    return lCount;
}

//-----------------------------------------------------------------------

bool cLuxEnemyPathfinder::NodeIsConnectedToEnemy(cAINode *apNode, tIntVec &avEnemyListIDs, bool &abListIDsSetup)
{
    if(mpNodeContainer == NULL)
    {
        return false;
    }

    ////////////////////////////
    //List ids (connected groups of nodes) of the nodes the enemy can walk straight to. Only done once per search.
    if(abListIDsSetup == false)
    {
        abListIDsSetup = true;

        cVector3f vStart = GetFreePathStartPos();
        float fRadius = mpNodeContainer->GetMaxEdgeDistance() * 2;
        float fMaxHeight = mpNodeContainer->GetMaxHeight() * 1.5f;

        cAINodeIterator nodeIt = mpNodeContainer->GetNodeIterator(vStart, fRadius);
        while(nodeIt.HasNext())
        {
            cAINode *pNode = nodeIt.Next();
            if( cMath::Vector3Dist(vStart, pNode->GetPosition()) > fRadius ||
                    std::fabs(vStart.y - pNode->GetPosition().y) > fMaxHeight)
            {
                continue;
            }

            int lListID = pNode->GetListID();
            if(std::find(avEnemyListIDs.begin(), avEnemyListIDs.end(), lListID) != avEnemyListIDs.end())
            {
                continue;
            }

            if(mpNodeContainer->FreePath(vStart, pNode->GetPosition(), 1, eAIFreePathFlag_SkipDynamic))
            {
                avEnemyListIDs.push_back(lListID);
            }
        }
    }

    return std::find(avEnemyListIDs.begin(), avEnemyListIDs.end(), apNode->GetListID()) != avEnemyListIDs.end();
}

//-----------------------------------------------------------------------

bool cLuxEnemyPathfinder::IsOnScriptedRoute()
{
    if(gpBase->IsMFP() == false && mpEnemy->GetEnemyType() != eLuxEnemyType_Child)
    {
        return false;
    }

    return mpEnemy->GetCurrentEnemyState() == eLuxEnemyState_Patrol && mpEnemy->GetPatrolNodeNum() > 0;
}

//-----------------------------------------------------------------------

cVector3f cLuxEnemyPathfinder::GetFreePathStartPos()
{
    iCharacterBody *pCharBody = mpEnemy->mpCharBody;
    cVector3f vPos = pCharBody->GetPosition();

    //Same as MoveTo(): free path checks add half the body height when nodes are at the feet.
    if(mpNodeContainer == NULL || mpNodeContainer->GetNodeIsAtCenter() == false)
    {
        vPos -= cVector3f(0, pCharBody->GetSize().y / 2.0f, 0);
    }
    vPos.y += 0.1f;

    return vPos;
}

//-----------------------------------------------------------------------

void cLuxEnemyPathfinder::TrySkipToNextGoal()
{
    if(mpNodeContainer == NULL || mlstPathNodes.empty())
    {
        return;
    }

    ////////////////////////////
    //Get the position after the current node
    cVector3f vNextPos;
    if(mlstPathNodes.size() >= 2)
    {
        tAINodeListIt it = mlstPathNodes.end();
        --it;
        --it;
        vNextPos = (*it)->GetPosition();
    }
    else if(mbPathIsPartial == false)
    {
        vNextPos = mvMoveGoalPos;
    }
    else
    {
        return; //Last node of a partial path is where the path ends.
    }

    ////////////////////////////
    //Only skip on level ground and over short distances, stairs and slopes need the nodes.
    cVector3f vStart = GetFreePathStartPos();
    if(std::fabs(vNextPos.y - vStart.y) > mpNodeContainer->GetMaxHeight() * 1.5f + 0.1f)
    {
        return;
    }
    if(cMath::Vector3Dist(vStart, vNextPos) > mpNodeContainer->GetMaxEdgeDistance() * 2.5f)
    {
        return;
    }

    //Doors and props block the shortcut. Skipping the node in a doorway would make the enemy hit
    //a closed door at an angle and slide along it instead of breaking it.
    if(mpNodeContainer->FreePath(vStart, vNextPos, -1, eAIFreePathFlag_SkipCharacters))
    {
        mlstPathNodes.pop_back();
        ResetProgress();
    }
}

//-----------------------------------------------------------------------

namespace
{
    typedef std::pair<float, cAINode *> tDistNodePair;

    bool SortDistNodePair(const tDistNodePair &aA, const tDistNodePair &aB)
    {
        return aA.first < aB.first;
    }
}

bool cLuxEnemyPathfinder::TryBridgeNodeGap(const cVector3f &avGoal)
{
    if(mpNodeContainer == NULL || mpAStar == NULL || mlstPathNodes.empty())
    {
        return false;
    }

    const float fMaxBridgeDist = 50.0f;
    const int lMaxBridgeTries = 4;

    cAINode *pEndNode = mlstPathNodes.front();
    const cVector3f vEndPos = pEndNode->GetPosition();
    const float fEndToGoalDist = cMath::Vector3Dist(vEndPos, avGoal);
    const float fMaxHeight = mpNodeContainer->GetMaxHeight() * 1.5f;

    ////////////////////////////
    //Node groups around the goal. Only a rough pick, the path search below checks it properly.
    tIntVec vGoalListIDs;
    cAINodeIterator goalIt = mpNodeContainer->GetNodeIterator(avGoal, mpNodeContainer->GetMaxEdgeDistance() * 2);
    while(goalIt.HasNext())
    {
        int lListID = goalIt.Next()->GetListID();
        if(lListID != pEndNode->GetListID() &&
                std::find(vGoalListIDs.begin(), vGoalListIDs.end(), lListID) == vGoalListIDs.end())
        {
            vGoalListIDs.push_back(lListID);
        }
    }
    if(vGoalListIDs.empty())
    {
        return false; //No nodes at the goal, or the goal is in the same group (blocked some other way).
    }

    ////////////////////////////
    //Nodes of those groups that are closer to the goal, on about the same height, closest first.
    std::vector<tDistNodePair> vCandidates;
    cAINodeIterator nodeIt = mpNodeContainer->GetNodeIterator(vEndPos, fMaxBridgeDist);
    while(nodeIt.HasNext())
    {
        cAINode *pNode = nodeIt.Next();
        if(std::find(vGoalListIDs.begin(), vGoalListIDs.end(), pNode->GetListID()) == vGoalListIDs.end())
        {
            continue;
        }

        const cVector3f &vPos = pNode->GetPosition();
        float fDist = cMath::Vector3Dist(vEndPos, vPos);
        if( fDist > fMaxBridgeDist || std::fabs(vPos.y - vEndPos.y) > fMaxHeight ||
                cMath::Vector3Dist(vPos, avGoal) >= fEndToGoalDist)
        {
            continue;
        }

        vCandidates.push_back(tDistNodePair(fDist, pNode));
    }
    if(vCandidates.empty())
    {
        return false;
    }
    std::sort(vCandidates.begin(), vCandidates.end(), SortDistNodePair);

    ////////////////////////////
    //First one with a clear straight walk that also has a full path to the goal. If none has (the goal
    //is up a ladder or on a ledge), the first one that gets as close as the nodes on that side allow.
    cAINode *pBestBridgeNode = NULL;
    tAINodeList lstBestGoalSide;
    bool bBestIsPartial = false;

    int lTries = (int)cMath::Min((int)vCandidates.size(), lMaxBridgeTries);
    for(int i = 0; i < lTries; ++i)
    {
        cAINode *pBridgeNode = vCandidates[i].second;

        tAIFreePathFlag flags = eAIFreePathFlag_SkipDynamic | eAIFreePathFlag_SkipVolatile;
        if(mpNodeContainer->FreePath(vEndPos + cVector3f(0, 0.1f, 0), pBridgeNode->GetPosition() + cVector3f(0, 0.1f, 0), -1, flags) == false)
        {
            continue;
        }

        tAINodeList lstGoalSide;
        bool bFullPath = mpAStar->GetPath(pBridgeNode->GetPosition() + cVector3f(0, 0.1f, 0), avGoal, &lstGoalSide, true);
        if(bFullPath == false && (lstGoalSide.empty() || pBestBridgeNode))
        {
            continue;
        }

        pBestBridgeNode = pBridgeNode;
        lstBestGoalSide.swap(lstGoalSide);
        bBestIsPartial = bFullPath == false;

        if(bFullPath)
        {
            break;
        }
    }
    if(pBestBridgeNode == NULL)
    {
        return false;
    }

    ////////////////////////////
    //Paths run from the back (next node) to the front (last node), so the goal side goes in front.
    if(lstBestGoalSide.empty() || lstBestGoalSide.back() != pBestBridgeNode)
    {
        lstBestGoalSide.push_back(pBestBridgeNode);
    }

    //Already out on the stretch without nodes: go on to the other side. Going by the nodes on this side
    //would make an enemy that gets a new path several times a second (hunting) turn back every time.
    const cVector3f vFeetPos = GetFreePathStartPos();
    const cVector3f vBridgePos = pBestBridgeNode->GetPosition() + cVector3f(0, 0.1f, 0);
    if( std::fabs(vBridgePos.y - vFeetPos.y) <= fMaxHeight &&
            mpNodeContainer->FreePath(vFeetPos, vBridgePos, -1, eAIFreePathFlag_SkipDynamic | eAIFreePathFlag_SkipVolatile))
    {
        mlstPathNodes.clear();
    }
    mlstPathNodes.splice(mlstPathNodes.begin(), lstBestGoalSide);

    mbPathIsPartial = bBestIsPartial;
    mvPathEndPos = bBestIsPartial ? mlstPathNodes.front()->GetPosition() : mvMoveGoalPos;

    return true;
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// SAVE DATA STUFF
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

kBeginSerializeBase(cLuxEnemyPathfinder_SaveData)

kSerializeVar(mbMoving, eSerializeType_Bool)
kSerializeVar(mvMoveGoalPos, eSerializeType_Vector3f)

kSerializeVarContainer(mvPathNodeIds, eSerializeType_Int32)

kEndSerialize()

//-----------------------------------------------------------------------

void cLuxEnemyPathfinder_SaveData::FromPathfinder(cLuxEnemyPathfinder *apPathfinder)
{
    mbMoving = apPathfinder->mbMoving;
    mvMoveGoalPos = apPathfinder->mvMoveGoalPos;

    for(tAINodeListIt it = apPathfinder->mlstPathNodes.begin(); it != apPathfinder->mlstPathNodes.end(); ++it)
    {
        cAINode *pNode = *it;

        mvPathNodeIds.Add(pNode->GetID());
    }
}

//-----------------------------------------------------------------------

void cLuxEnemyPathfinder_SaveData::ToPathfinder(cLuxEnemyPathfinder *apPathfinder)
{
    apPathfinder->mbMoving = mbMoving;
    apPathfinder->mvMoveGoalPos = mvMoveGoalPos;

    //Not saved: a loaded path counts as a full one. If it was partial, the enemy walks the last
    //bit straight to the goal and the stuck check ends the path if a wall is in the way.
    apPathfinder->mvPathEndPos = mvMoveGoalPos;
    apPathfinder->mbPathIsPartial = false;
    apPathfinder->ResetProgress();
}

//-----------------------------------------------------------------------

void cLuxEnemyPathfinder_SaveData::SetupPathfinder(cLuxEnemyPathfinder *apPathfinder)
{
    if(apPathfinder->mpNodeContainer == NULL)
    {
        return;
    }

    for(size_t i = 0; i < mvPathNodeIds.Size(); ++i)
    {
        cAINode *pNode = apPathfinder->mpNodeContainer->GetNodeFromID(mvPathNodeIds[i]);
        if(pNode)
        {
            apPathfinder->mlstPathNodes.push_back(pNode);
        }
    }
}


//-----------------------------------------------------------------------
