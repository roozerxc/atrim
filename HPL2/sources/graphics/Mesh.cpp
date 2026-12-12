#include "graphics/Mesh.h"

#include "graphics/SubMesh.h"
#include "resources/MaterialManager.h"
#include "resources/AnimationManager.h"
#include "graphics/VertexBuffer.h"
#include "graphics/Material.h"
#include "graphics/Skeleton.h"
#include "graphics/Animation.h"
#include "graphics/Bone.h"
#include "graphics/BoneState.h"

#include "math/Math.h"

#include "system/LowLevelSystem.h"

#include "scene/Node3D.h"
#include "scene/MeshEntity.h"
#include "scene/LightSpot.h"
#include "scene/LightPoint.h"
#include "scene/World.h"
#include "scene/SoundEntity.h"
#include "scene/BillBoard.h"
#include "scene/Beam.h"
#include "scene/ParticleSystem.h"


namespace hpl
{

//////////////////////////////////////////////////////////////////////////
// CONSTRUCTORS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

cMesh::cMesh(const tString& asName, const tWString& asFullPath, cMaterialManager* apMaterialManager,    cAnimationManager * apAnimationManager) :
    iResourceBase(asName, asFullPath, 0)
{
    mpMaterialManager = apMaterialManager;
    mpAnimationManager = apAnimationManager;
    mpSkeleton = NULL;

    mpRootNode = hplNew( cNode3D, () );
}

//-----------------------------------------------------------------------

cMesh::~cMesh()
{
    for(int i = 0; i < (int)mvSubMeshes.size(); i++)
    {
        hplDelete(mvSubMeshes[i]);
    }
    if(mpSkeleton)
    {
        hplDelete(mpSkeleton);
    }

    for(int i = 0; i < (int)mvAnimations.size(); i++)
    {
        //mpAnimationManager->Destroy(mvAnimations[i]);
        hplDelete(mvAnimations[i]);
    }

    if(mpRootNode)
    {
        hplDelete(mpRootNode);
    }
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PUBLIC METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

bool cMesh::CreateFromFile(const tString asFile)
{
    return false;
}

//-----------------------------------------------------------------------

cSubMesh *cMesh::CreateSubMesh(const tString &asName)
{
    cSubMesh* pSubMesh = hplNew( cSubMesh, (asName, mpMaterialManager) );

    pSubMesh->mpParent = this;

    mvSubMeshes.push_back(pSubMesh);
    m_mapSubMeshes.insert(tSubMeshMap::value_type(asName, pSubMesh));

    return pSubMesh;
}

//-----------------------------------------------------------------------

cSubMesh *cMesh::GetSubMesh(unsigned int alIdx)
{
    if(alIdx >= mvSubMeshes.size())
    {
        return NULL;
    }

    return mvSubMeshes[alIdx];
}

int cMesh::GetSubMeshIndex(const tString &asName)
{
    for(size_t i = 0; i < mvSubMeshes.size(); ++i)
    {
        if(mvSubMeshes[i]->GetName() == asName)
        {
            return (int)i;
        }
    }

    return -1;
}

cSubMesh *cMesh::GetSubMeshName(const tString &asName)
{
    tSubMeshMapIt it = m_mapSubMeshes.find(asName);
    if(it == m_mapSubMeshes.end())
    {
        return NULL;
    }

    return it->second;
}

int cMesh::GetSubMeshNum()
{
    return (int)mvSubMeshes.size();
}

//-----------------------------------------------------------------------

int cMesh::GetTriangleCount()
{
    tSubMeshVecIt it = mvSubMeshes.begin();

    int lTriangleCount = 0;

    for(; it != mvSubMeshes.end(); ++it)
    {
        iVertexBuffer* pVB = (*it)->GetVertexBuffer();

        if(pVB)
        {
            lTriangleCount += (int)pVB->GetIndexNum() / 3;
        }
    }

    return lTriangleCount;
}

//-----------------------------------------------------------------------

void cMesh::SetSkeleton(cSkeleton* apSkeleton)
{
    mpSkeleton = apSkeleton;
}

cSkeleton *cMesh::GetSkeleton()
{
    return mpSkeleton;
}
//-----------------------------------------------------------------------

void cMesh::AddAnimation(cAnimation *apAnimation)
{
    mvAnimations.push_back(apAnimation);

    tAnimationIndexMap::value_type value(apAnimation->GetName(), (int)mvAnimations.size() - 1);
    m_mapAnimIndices.insert(value);
}

cAnimation *cMesh::GetAnimation(int alIndex)
{
    return mvAnimations[alIndex];
}

cAnimation *cMesh::GetAnimationFromName(const tString& asName)
{
    int lIdx = GetAnimationIndex(asName);
    if(lIdx >= 0)
    {
        return mvAnimations[lIdx];
    }
    else
    {
        return NULL;
    }
}

int cMesh::GetAnimationIndex(const tString& asName)
{
    tAnimationIndexMapIt it = m_mapAnimIndices.find(asName);
    if(it !=  m_mapAnimIndices.end())
    {
        return it->second;
    }
    else
    {
        return -1;
    }
}

void  cMesh::ClearAnimations(bool abDeleteAll)
{
    if(abDeleteAll)
    {
        for(int i = 0; i < (int)mvAnimations.size(); i++)
        {
            //mpAnimationManager->Destroy(mvAnimations[i]);
            hplDelete(mvAnimations[i]);
        }
    }

    mvAnimations.clear();
    m_mapAnimIndices.clear();
}

int cMesh::GetAnimationNum()
{
    return (int)mvAnimations.size();
}

//-----------------------------------------------------------------------

void cMesh::CompileBonesAndSubMeshes()
{
    if(mpSkeleton == NULL)
    {
        return;
    }

    ///////////////////////////////////////
    // Calculate the bounding radius for all bones
    // - this based on the greatest distance to an attached node.
    mvBoneBoundingRadii.resize(mpSkeleton->GetBoneNum(), 0);

    const unsigned int lBoneNum = (unsigned int)mpSkeleton->GetBoneNum();

    for(size_t i = 0; i < mvSubMeshes.size(); ++i)
    {
        ////////////////////////////
        //Get the variables
        cSubMesh *pSubMesh = mvSubMeshes[i];
        iVertexBuffer *pVtxBuffer = pSubMesh->GetVertexBuffer();
        if(pVtxBuffer == NULL || pSubMesh->mvVtxBonePairs.empty())
        {
            continue;
        }

        float *pPosArray = pVtxBuffer->GetFloatArray(eVertexBufferElement_Position);
        const int lVtxStride = pVtxBuffer->GetElementNum(eVertexBufferElement_Position);
        if(pPosArray == NULL || lVtxStride < 3 ||
           pVtxBuffer->GetElementFormat(eVertexBufferElement_Position) != eVertexBufferElementFormat_Float)
        {
            Warning("Mesh '%s': sub mesh '%s' has no usable float position array, its bone pairs are skipped\n",
                    GetName().c_str(), pSubMesh->GetName().c_str());
            continue;
        }
        const unsigned int lVtxNum = (unsigned int)pVtxBuffer->GetVertexNum();

        ////////////////////////////
        //Iterate pairs and update the radii
        int lSkippedPairs = 0;
        for(size_t i = 0; i < pSubMesh->mvVtxBonePairs.size(); i++)
        {
            cVertexBonePair &Pair = pSubMesh->mvVtxBonePairs[i];

            //Indices come from the mesh file, skip pairs outside the vertex buffer or skeleton
            //(unsigned compare, so a -1 bone index is caught too)
            if(Pair.vtxIdx >= lVtxNum || Pair.boneIdx >= lBoneNum)
            {
                ++lSkippedPairs;
                continue;
            }

            float *pPos = &pPosArray[Pair.vtxIdx * lVtxStride];
            cVector3f vPos(pPos[0], pPos[1], pPos[2]);

            cBone *pBone = mpSkeleton->GetBoneByIndex(Pair.boneIdx);

            float fDistSqr = cMath::Vector3DistSqr(vPos, pBone->GetWorldTransform().GetTranslation() );
            float fRadius = mvBoneBoundingRadii[Pair.boneIdx];
            if(fDistSqr > fRadius * fRadius)
            {
                mvBoneBoundingRadii[Pair.boneIdx] = sqrtf(fDistSqr);
            }
        }

        if(lSkippedPairs > 0)
        {
            Warning("Mesh '%s': sub mesh '%s' has %d vertex bone pairs with an out of range vertex or bone index, they are skipped\n",
                    GetName().c_str(), pSubMesh->GetName().c_str(), lSkippedPairs);
        }
    }
}

//-----------------------------------------------------------------------

cNode3D *cMesh::GetRootNode()
{
    return mpRootNode;
}

void cMesh::AddNode(cNode3D* apNode)
{
    mvNodes.push_back(apNode);
}

int cMesh::GetNodeNum()
{
    return (int)mvNodes.size();
}

cNode3D *cMesh::GetNodeByName(const tString &asName)
{
    cNode3D *pNode = (cNode3D*)STLFindByName(mvNodes, asName);

    return pNode;
}

cNode3D *cMesh::GetNode(int alIdx)
{
    return mvNodes[alIdx];
}

//-----------------------------------------------------------------------


//////////////////////////////////////////////////////////////////////////
// PRIAVTE METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

//-----------------------------------------------------------------------
}
