#ifndef HPL_A_STAR_H
#define HPL_A_STAR_H

#include "system/SystemTypes.h"
#include "engine/EngineTypes.h"
#include "math/MathTypes.h"

namespace hpl
{

class cAINodeContainer;
class cAINode;

//--------------------------------------

typedef std::set<cAINode *> tAINodeSet;
typedef tAINodeSet::iterator tAINodeSetIt;

//--------------------------------------

typedef std::list<cAINode *> tAINodeList;
typedef tAINodeList::iterator tAINodeListIt;

//--------------------------------------

#define eAStarNodeFlag_Open			 (0x01)
#define eAStarNodeFlag_CastRay		 (0x02)

class cAStarNode;

/**
 * Orders the open list by total estimated cost (lowest first).
 */
class cAStarNodeCostCompare
{
public:
    bool operator()(cAStarNode* apNodeA, cAStarNode* apNodeB) const;
};

typedef std::multiset<cAStarNode *, cAStarNodeCostCompare> tAStarOpenSet;
typedef tAStarOpenSet::iterator tAStarOpenSetIt;

class cAStarNode
{
public:
    cAStarNode(cAINode *apAINode);

    float mfCost;       //Distance so far + heuristic
    float mfDistance;   //Distance so far (cost from start)

    unsigned int mlAStarCount;
    unsigned char mFlags;

    cAStarNode *mpParent;
    cAINode *mpAINode;

    bool mbOpen;
    bool mbClosed;
    tAStarOpenSetIt mOpenIt; //Only valid when mbOpen is true
};

class cAStarNodeCompare
{
public:
    bool operator()(cAStarNode* apNodeA, cAStarNode* apNodeB) const;
};

class cAStarNodePresort
{
public:
    bool operator()(cAStarNode* apNodeA, cAStarNode* apNodeB) const;
};

typedef std::list<cAStarNode *> tAStarNodeList;
typedef std::set<cAStarNode *, cAStarNodeCompare> tAStarNodeSet;
typedef tAStarNodeSet::iterator tAStarNodeSetIt;

typedef std::vector<cAStarNode> tAStarNodeVec;
typedef tAStarNodeVec::iterator tAStarNodeVecIt;

//--------------------------------------
class cAStarHandler;

class iAStarCallback
{
public:
    virtual ~iAStarCallback() {}

    virtual bool CanAddNode(cAINode *apParentNode, cAINode *apChildNode) = 0;
};

//--------------------------------------

class cAStarHandler
{
public:
    cAStarHandler(cAINodeContainer *apContainer);
    ~cAStarHandler();

    /**
     * Finds a path of nodes from start to goal.
     * The list is filled goal first, so the first node to walk to is apNodeList->back().
     * An empty list with true returned means there is a free path straight to the goal.
     * \param abAllowPartialPath If no full path is found, fill the list with a path to the reachable node that is
     *                           closest to the goal. false is still returned, check GetLastPathIsPartial().
     */
    bool GetPath(const cVector3f& avStart, const cVector3f& avGoal, tAINodeList *apNodeList, bool abAllowPartialPath = false);

    /**
     * True if the last GetPath() call could not reach the goal and returned a path to the closest reachable node.
     */
    bool GetLastPathIsPartial() const
    {
        return mbLastPathIsPartial;
    }

    /**
     * Set max number of times the algorithm is iterated.
     * \param alX -1 = until OpenList is empty
     */
    void SetMaxIterations(int alX)
    {
        mlMaxIterations = alX;
    }

    void SetCallback(iAStarCallback *apCallback)
    {
        mpCallback = apCallback;
    }

private:
    void Reset();

    int AddStartNodes(const cVector3f& avStart, float afMaxDist, float afMaxHeight, int alRayNum, bool abOnlyCloserToGoal = false);
    int AddGoalNodes(const cVector3f& avGoal, float afMaxDist, float afMaxHeight, int alRayNum);

    void IterateAlgorithm();

    void AddOpenNode(cAINode *apAINode, cAStarNode *apParent, float afDistance);

    float EdgeCost(cAINode *apFrom, cAINode *apTo, float afEdgeDistance);
    float Heuristic(const cVector3f& avStart, const cVector3f& avGoal);

    bool IsGoalNode(cAINode *apAINode);

    void BuildPath(cAStarNode *apEndNode, tAINodeList *apNodeList);

    cVector3f mvGoal;
    cVector3f mvStart;

    cAStarNode *mpGoalNode;

    cAStarNode *mpClosestNode;  //Reached node closest to goal, for partial paths.
    float mfClosestNodeDist;
    bool mbLastPathIsPartial;

    cAINodeContainer *mpContainer;

    int mlMaxIterations;

    iAStarCallback *mpCallback;

    tAStarOpenSet m_setOpenList;

    tAStarNodeVec mvNodes;                  //Pool, reserved to the node count so pointers stay valid.
    std::vector<cAStarNode *> mvNodeLookup; //AI node index -> A* node (NULL = not reached).
    std::vector<char> mvGoalFlags;          //AI node index -> can reach goal.
    tIntVec mvGoalListIDs;
};

};
#endif // HPL_A_STAR_H
