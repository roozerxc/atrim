#include "ai/AStar.h"

#include "ai/AINodeContainer.h"

#include "math/Math.h"

#include "system/LowLevelSystem.h"


namespace hpl
{

//////////////////////////////////////////////////////////////////////////
// NODE
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

cAStarNode::cAStarNode(cAINode *apAINode)
{
    mpParent = NULL;
    mpAINode = apAINode;

    mfCost = 0;
    mfDistance = 0;
    mlAStarCount = 0;
    mFlags = 0;

    mbOpen = false;
    mbClosed = false;
}

//-----------------------------------------------------------------------

bool cAStarNodeCompare::operator()(cAStarNode* apNodeA, cAStarNode* apNodeB) const
{
    return apNodeA->mpAINode < apNodeB->mpAINode;
}

//-----------------------------------------------------------------------

bool cAStarNodeCostCompare::operator()(cAStarNode* apNodeA, cAStarNode* apNodeB) const
{
    return apNodeA->mfCost < apNodeB->mfCost;
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// CONSTRUCTORS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

cAStarHandler::cAStarHandler(cAINodeContainer *apContainer)
{
    mlMaxIterations = -1;

    mpContainer = apContainer;

    mpCallback = NULL;

    mpGoalNode = NULL;
    mpClosestNode = NULL;
    mfClosestNodeDist = 0;
    mbLastPathIsPartial = false;
}

//-----------------------------------------------------------------------

cAStarHandler::~cAStarHandler()
{
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PUBLIC METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

bool cAStarHandler::GetPath(const cVector3f& avStart, const cVector3f& avGoal, tAINodeList *apNodeList, bool abAllowPartialPath)
{
    mbLastPathIsPartial = false;

    float fMaxHeight = mpContainer->GetMaxHeight() * 1.5f;

    /////////////////////////////////////////////////
    // check if there is free path from start to goal
    float fHeight = fabs(avStart.y - avGoal.y);
    if(fHeight <= fMaxHeight && mpContainer->FreePath(avStart, avGoal, -1, eAIFreePathFlag_SkipDynamic))
    {
        mpGoalNode = NULL;
        return true;
    }

    ////////////////////////////////////////////////
    //Reset all variables
    Reset();

    //Set goal position
    mvGoal = avGoal;
    mvStart = avStart;

    ////////////////////////////////////////////////
    //Find nodes reachable from the start and goal position (use double distance)
    float fMaxDist = mpContainer->GetMaxEdgeDistance() * 2;

    //First try with the full body width
    int lStartNum = AddStartNodes(avStart, fMaxDist, fMaxHeight, -1);
    if(lStartNum == 0)
    {
        lStartNum = AddStartNodes(avStart, fMaxDist * 1.5f, fMaxHeight, 1);
    }

    //In the middle of a long stretch without nodes: use far away nodes that can be walked straight to.
    //Only nodes closer to the goal, so that nothing turns around, and only when the goal is far too.
    if(lStartNum == 0 && cMath::Vector3Dist(avStart, avGoal) > fMaxDist)
    {
        lStartNum = AddStartNodes(avStart, 50.0f, fMaxHeight, -1, true);
    }

    //Goal: Same as start, the goal is often the player standing in a corner.
    int lGoalNum = AddGoalNodes(avGoal, fMaxDist, fMaxHeight, -1);
    if(lGoalNum == 0)
    {
        lGoalNum = AddGoalNodes(avGoal, fMaxDist * 1.5f, fMaxHeight, 1);
    }

    if(lStartNum == 0)
    {
        return false;
    }

    ////////////////////////////////////////////////
    //If no goal node is connected to a start node in any way, there is no full path.
    //Skip the search (it would go through every connected node) unless a partial path is wanted.
    if(abAllowPartialPath == false)
    {
        if(lGoalNum == 0)
        {
            return false;
        }

        bool bConnected = false;
        for(tAStarOpenSetIt it = m_setOpenList.begin(); it != m_setOpenList.end() && bConnected == false; ++it)
        {
            int lListID = (*it)->mpAINode->GetListID();
            for(size_t i = 0; i < mvGoalListIDs.size(); ++i)
            {
                if(mvGoalListIDs[i] == lListID)
                {
                    bConnected = true;
                    break;
                }
            }
        }
        if(bConnected == false)
        {
            return false;
        }
    }

    ////////////////////////////////////////////////
    //Iterate the algorithm
    IterateAlgorithm();

    ////////////////////////////////////////////////
    //Check if goal was found, if so build path.
    if(mpGoalNode)
    {
        if(apNodeList)
        {
            BuildPath(mpGoalNode, apNodeList);
        }

        return true;
    }

    ////////////////////////////////////////////////
    //Partial path: go to the reached node that is closest to the goal.
    if(abAllowPartialPath && mpClosestNode)
    {
        if(apNodeList)
        {
            BuildPath(mpClosestNode, apNodeList);
        }
        mbLastPathIsPartial = true;
    }

    return false;
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PRIVATE METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

void cAStarHandler::Reset()
{
    int lNodeNum = mpContainer->GetNodeNum();

    m_setOpenList.clear();

    //Every AI node gets at most one A* node, so with this reserved the pool never reallocates
    //and the pointers into it stay valid.
    mvNodes.clear();
    mvNodes.reserve(lNodeNum);

    mvNodeLookup.assign(lNodeNum, (cAStarNode *)NULL);
    mvGoalFlags.assign(lNodeNum, 0);
    mvGoalListIDs.clear();

    mpGoalNode = NULL;
    mpClosestNode = NULL;
    mfClosestNodeDist = 0;
}

//-----------------------------------------------------------------------

int cAStarHandler::AddStartNodes(const cVector3f& avStart, float afMaxDist, float afMaxHeight, int alRayNum, bool abOnlyCloserToGoal)
{
    int lCount = 0;
    float fStartToGoalDist = cMath::Vector3Dist(avStart, mvGoal);

    cAINodeIterator startNodeIt =  mpContainer->GetNodeIterator(avStart, afMaxDist);
    while(startNodeIt.HasNext())
    {
        cAINode *pAINode = startNodeIt.Next();

        if(abOnlyCloserToGoal && cMath::Vector3Dist(pAINode->GetPosition(), mvGoal) >= fStartToGoalDist)
        {
            continue;
        }

        float fHeight = fabs(avStart.y - pAINode->GetPosition().y);
        float fDist = cMath::Vector3Dist(avStart, pAINode->GetPosition());
        if(fDist < afMaxDist && fHeight <= afMaxHeight)
        {
            //Check if path is clear
            if(mpContainer->FreePath(avStart, pAINode->GetPosition(), alRayNum, eAIFreePathFlag_SkipDynamic))
            {
                AddOpenNode(pAINode, NULL, fDist);
                ++lCount;
            }
        }
    }

    return lCount;
}

//-----------------------------------------------------------------------

int cAStarHandler::AddGoalNodes(const cVector3f& avGoal, float afMaxDist, float afMaxHeight, int alRayNum)
{
    int lCount = 0;

    cAINodeIterator goalNodeIt =  mpContainer->GetNodeIterator(avGoal, afMaxDist);
    while(goalNodeIt.HasNext())
    {
        cAINode *pAINode = goalNodeIt.Next();

        float fHeight = fabs(avGoal.y - pAINode->GetPosition().y);
        float fDist = cMath::Vector3Dist(avGoal, pAINode->GetPosition());
        if(fDist < afMaxDist && fHeight <= afMaxHeight)
        {
            //Check if path is clear
            if(mpContainer->FreePath(avGoal, pAINode->GetPosition(), alRayNum, eAIFreePathFlag_SkipDynamic))
            {
                int lIdx = pAINode->GetIndex();
                if(lIdx >= 0 && lIdx < (int)mvGoalFlags.size())
                {
                    mvGoalFlags[lIdx] = 1;
                }
                mvGoalListIDs.push_back(pAINode->GetListID());
                ++lCount;
            }
        }
    }

    return lCount;
}

//-----------------------------------------------------------------------

void cAStarHandler::IterateAlgorithm()
{
    int lIterationCount = 0;
    while(m_setOpenList.empty() == false && (mlMaxIterations < 0 || lIterationCount < mlMaxIterations))
    {
        //Get the best node (lowest cost) and close it.
        tAStarOpenSetIt bestIt = m_setOpenList.begin();
        cAStarNode *pNode = *bestIt;
        m_setOpenList.erase(bestIt);
        pNode->mbOpen = false;
        pNode->mbClosed = true;

        cAINode *pAINode = pNode->mpAINode;

        //////////////////////
        // Check if current node can reach goal
        if(IsGoalNode(pAINode))
        {
            mpGoalNode = pNode;
            break;
        }

        /////////////////////
        //Add nodes connected to current
        int lEdgeCount = pAINode->GetEdgeNum();
        for(int i = 0; i < lEdgeCount; ++i)
        {
            cAINodeEdge *pEdge = pAINode->GetEdge(i);

            if(mpCallback == NULL || mpCallback->CanAddNode(pAINode, pEdge->mpNode))
            {
                AddOpenNode(pEdge->mpNode, pNode, pNode->mfDistance + EdgeCost(pAINode, pEdge->mpNode, pEdge->mfDistance));
            }
        }

        ++lIterationCount;
    }
}


//-----------------------------------------------------------------------

void cAStarHandler::AddOpenNode(cAINode *apAINode, cAStarNode *apParent, float afDistance)
{
    int lIdx = apAINode->GetIndex();
    if(lIdx < 0 || lIdx >= (int)mvNodeLookup.size())
    {
        return;
    }

    cAStarNode *pNode = mvNodeLookup[lIdx];
    if(pNode == NULL)
    {
        if(mvNodes.size() >= mvNodes.capacity())
        {
            return;
        }

        mvNodes.push_back(cAStarNode(apAINode));
        pNode = &mvNodes.back();
        mvNodeLookup[lIdx] = pNode;
    }
    else
    {
        if(pNode->mbClosed)
        {
            return;
        }

        if(pNode->mbOpen && afDistance >= pNode->mfDistance)
        {
            return;
        }

        if(pNode->mbOpen)
        {
            m_setOpenList.erase(pNode->mOpenIt);
            pNode->mbOpen = false;
        }
    }

    float fHeuristic = Heuristic(apAINode->GetPosition(), mvGoal);

    pNode->mfDistance = afDistance;
    pNode->mfCost = afDistance + fHeuristic;
    pNode->mpParent = apParent;

    pNode->mOpenIt = m_setOpenList.insert(pNode);
    pNode->mbOpen = true;

    //Keep track of the reached node closest to the goal, for partial paths.
    if(mpClosestNode == NULL || fHeuristic < mfClosestNodeDist)
    {
        mpClosestNode = pNode;
        mfClosestNodeDist = fHeuristic;
    }
}

//-----------------------------------------------------------------------

float cAStarHandler::EdgeCost(cAINode *apFrom, cAINode *apTo, float afEdgeDistance)
{
    //Going up or down is more costly. Only the height change of this edge counts
    float fHeight = 1 + fabs(apTo->GetPosition().y - apFrom->GetPosition().y);
    return afEdgeDistance * fHeight;
}

//-----------------------------------------------------------------------

float cAStarHandler::Heuristic(const cVector3f& avStart, const cVector3f& avGoal)
{
    return cMath::Vector3Dist(avStart, avGoal);
}

//-----------------------------------------------------------------------

bool cAStarHandler::IsGoalNode(cAINode *apAINode)
{
    int lIdx = apAINode->GetIndex();
    if(lIdx < 0 || lIdx >= (int)mvGoalFlags.size())
    {
        return false;
    }

    return mvGoalFlags[lIdx] != 0;
}

//-----------------------------------------------------------------------

void cAStarHandler::BuildPath(cAStarNode *apEndNode, tAINodeList *apNodeList)
{
    cAStarNode *pParentNode = apEndNode;
    while(pParentNode != NULL)
    {
        apNodeList->push_back(pParentNode->mpAINode);
        pParentNode = pParentNode->mpParent;
    }
}

//-----------------------------------------------------------------------
}
