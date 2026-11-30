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
    void Stop();

    cAINode *GetNodeAtPos(    const cVector3f &avPos, float afMinDistance, float afMaxDistance, bool abGetClosest,
                              bool abPosToNodeFreePathCheck, bool abEnemyToNodeFreePathCheck,
                              cAINode *apSkipNode, int alFreePathRayNum = -1,
                              tAIFreePathFlag alFreePathFlags = eAIFreePathFlag_SkipDynamic,
                              bool abSkipUsedNodes = true);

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

    cVector3f GetFreePathStartPos();
    bool NodeIsConnectedToEnemy(cAINode *apNode, tIntVec &avEnemyListIDs, bool &abListIDsSetup);
    void ResetProgress();
    void TrySkipToNextGoal();
    void EndPath(bool abReachedGoal);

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

    //> 0 when MoveTo() found no way to the goal: EndOfPath (value 1) is sent when it runs out.
    //Any new MoveTo() or Stop() cancels it.
    float mfNoPathMessageCount;
};

//----------------------------------------------


#endif // LUX_ENEMY_PATHFINDER_H
