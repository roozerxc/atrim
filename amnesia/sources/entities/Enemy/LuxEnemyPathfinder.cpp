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

    mlstPathNodes.clear();
    mbMoving = true;
    mbPathIsPartial = false;
    mlStuckSkipCount = 0;
    mfSkipCheckCount = 0.25f;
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
    //Goal could not be reached: walk to the reachable node closest to it instead.
    //(Before, the enemy walked in a straight line to the goal, which in a maze means into a wall.)
    if(mlstPathNodes.empty() == false)
    {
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
    //that a state that calls MoveTo() again on end of path does not search every frame.
    mbMoving = false;
    mfNoPathMessageCount = 0.5f;

    return false;
}

//-----------------------------------------------------------------------

void cLuxEnemyPathfinder::Stop()
{
    mfNoPathMessageCount = 0;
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
    bool bCloseWithoutProgress = fGoalDist2D < fOrbitRadius && mfNoProgressCount > 0.75f;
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

    if(mpNodeContainer->FreePath(vStart, vNextPos, -1, eAIFreePathFlag_SkipDynamic))
    {
        mlstPathNodes.pop_back();
        ResetProgress();
    }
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
