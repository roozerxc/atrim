#ifndef LUX_ENEMY_PATHFINDER_H
#define LUX_ENEMY_PATHFINDER_H

//----------------------------------------------

#include "LuxBase.h"

//----------------------------------------------

class iLuxEnemy;
class cLuxEnemyMover;

//----------------------------------------------

class cLuxEnemyPathfinder
{
    friend class cLuxEnemyPathfinder_SaveData;
public:
    cLuxEnemyPathfinder(iLuxEnemy *apEnemy, cLuxEnemyMover *apMover);
    virtual ~cLuxEnemyPathfinder();

    //////////////////////
    //General
    void SetupAfterLoad(cWorld *apWorld);
    void AfterWorldLoad();

    void OnUpdate(double adFixedDelta);

    //////////////////////
    //Actions
    bool MoveTo(const cVector3f& avPos);
    /**
     * Walks in a straight line to avPos (a spot on the floor), without nodes. Only starts if nothing
     * but characters is in the way, else returns false and leaves the current move as it is.
     * alFreePathFlags says what may be in the way: eAIFreePathFlag_SkipDynamic lets it walk into
     * doors, to break them.
     */
    bool MoveStraightTo(const cVector3f& avPos, tAIFreePathFlag alFreePathFlags = eAIFreePathFlag_SkipCharacters);
    void Stop();

    cAINode *GetNodeAtPos(    const cVector3f &avPos, float afMinDistance, float afMaxDistance, bool abGetClosest,
                              bool abPosToNodeFreePathCheck, bool abEnemyToNodeFreePathCheck,
                              cAINode *apSkipNode, int alFreePathRayNum = -1,
                              tAIFreePathFlag alFreePathFlags = eAIFreePathFlag_SkipDynamic,
                              bool abSkipUsedNodes = true);

    //////////////////////
    //Node graph helpers. These go by the distance walked along the nodes, not straight lines,
    //so they work in mazes where a node right behind a wall can be far away.

    /**
     * Distance along the node graph from the enemy to every node, by node index (cAINode::GetIndex()).
     * -1 = not reachable, or further than afMaxDist. Returns false if there is no node near the enemy.
     */
    bool CalcPathDistances(std::vector<float> &avDistances, float afMaxDist);

    /**
     * Picks a node to roam to, between afMinPathDist and afMaxPathDist away along the nodes. Prefers
     * nodes the enemy has not been near lately, and avoids dead ends it has already seen, so it
     * explores instead of going back and forth. apBiasPos (can be NULL) pulls the pick towards a position.
     */
    cAINode *GetRoamNode(float afMinPathDist, float afMaxPathDist, const cVector3f *apBiasPos, float afBiasAmount);

    /**
     * Picks a node between afMinDist and afMaxDist (straight line) from avPos that the enemy can walk to
     * within afMaxPathDist. Prefers nodes not visited lately and shorter walks. NULL if none.
     */
    cAINode *GetReachableNodeNearPos(const cVector3f &avPos, float afMinDist, float afMaxDist, float afMaxPathDist);

    /**
     * The node the enemy can walk to (within afMaxPathDist) that is closest to avPos, counting height
     * differences double so that a spot on the same level wins over one right under avPos. NULL if
     * the closest one is further than afMaxDist from avPos (that is, avPos can't be reached at all).
     */
    cAINode *GetClosestReachableNode(const cVector3f &avPos, float afMaxDist, float afMaxPathDist, cAINode *apSkipNode);

    /**
     * 0 = the enemy was near the node just now, 1 = not for a long time (or never).
     */
    float GetNodeVisitFreshness(cAINode *apNode);

    //////////////////////
    //Properties
    tAINodeList *GetNodeList()
    {
        return &mlstPathNodes;
    }

    bool IsMoving()
    {
        return mbMoving;
    }

    /**
     * True if the last MoveTo() could not reach the goal and the enemy is walking to the reachable
     * node closest to it instead. EndOfPath is then sent with custom value 1 (same as stuck).
     */
    bool GetPathIsPartial()
    {
        return mbPathIsPartial;
    }
    cVector3f GetNextGoalPos();
    const cVector3f &GetFinalGoalPos();
    /**
     * Where the current path ends: the move goal, or the last node of a partial path.
     */
    const cVector3f &GetPathEndPos()
    {
        return mvPathEndPos;
    }

    cAINodeContainer *GetNodeContainer()
    {
        return mpNodeContainer;
    }

    //////////////////////
    //Data


    //////////////////////
    //Debug
    void OnRenderSolid(cRendererCallbackFunctions* apFunctions);

    //////////////////////
    //Save data stuff

private:
    void UpdateMoving(double adFixedDelta);

    /**
     * True when the enemy follows patrol nodes in A Machine for Pigs (or is a child, in any game).
     * Its maps are full of nodes that are not linked to each other, and the original game walks
     * straight to the next one then. Trigger areas on the way and at the nodes run the events, so
     * the enemy must get to the exact node: no partial paths and no avoiding other enemies.
     */
    bool IsOnScriptedRoute();

    cVector3f GetFreePathStartPos();
    void UpdateVisitedNodes(double adFixedDelta);
    int GetNeighbourCount(cAINode *apNode);
    bool NodeIsConnectedToEnemy(cAINode *apNode, tIntVec &avEnemyListIDs, bool &abListIDsSetup);
    void ResetProgress();
    void TrySkipToNextGoal();
    bool TryBridgeNodeGap(const cVector3f &avGoal);
    void EndPath(bool abReachedGoal);

    //Crowding
    bool OtherEnemyCanBeAvoided(iLuxEnemy *apOther);
    bool SpotIsTakenByOtherEnemy(const cVector3f &avPos);
    cVector3f GetUncrowdedGoal(const cVector3f &avGoal);
    void UpdateCrowdAvoidance();
    bool TryToGiveWay(iLuxEnemy *apOther);
    void ResetCrowdAvoidance();

    iLuxEnemy *mpEnemy;
    cLuxEnemyMover *mpMover;

    cAINodeContainer *mpNodeContainer;
    cAStarHandler *mpAStar;

    bool mbMoving;
    cVector3f mvMoveGoalPos;

    tAINodeList mlstPathNodes;

    //Where the path ends: the move goal, or the last node of a partial path.
    cVector3f mvPathEndPos;
    bool mbPathIsPartial;

    //Progress towards the current node, to catch enemies circling around a node they cannot quite reach.
    float mfClosestGoalDist;
    float mfNoProgressCount;

    float mfSkipCheckCount;
    int mlStuckSkipCount;

    //Getting around other enemies: a temporary point to walk to before going on with the path, and
    //a short wait (standing still) to let another enemy pass.
    cVector3f mvDetourPos;
    bool mbDetourActive;
    bool mbDetourIsGiveWay; //Stepping aside for another enemy: wait a moment on arrival.
    float mfDetourCount;
    float mfCrowdCheckCount;
    float mfCrowdWaitCount;
    int mlCrowdWaitTries;

    //> 0 when MoveTo() found no way to the goal: EndOfPath (value 1) is sent when it runs out.
    //Any new MoveTo() or Stop() cancels it.
    float mfNoPathMessageCount;

    //When the enemy was last near each node (by node index), for roaming and searching.
    //Not saved, after a load the enemy has just not been anywhere yet.
    std::vector<float> mvNodeVisitTime;
    float mfTime;
    float mfVisitCheckCount;
};

//----------------------------------------------


#endif // LUX_ENEMY_PATHFINDER_H
