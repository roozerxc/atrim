//Based on the ufbx mesh loader for A Machine for Pigs by Saito720.

#include "impl/FBX/MeshLoaderFBX.h"

#include "impl/Collada/MeshLoaderMSH.h"

#include "system/LowLevelSystem.h"
#include "system/String.h"
#include "system/Platform.h"

#include "resources/MaterialManager.h"
#include "resources/MeshManager.h"
#include "resources/Resources.h"

#include "graphics/LowLevelGraphics.h"
#include "graphics/VertexBuffer.h"
#include "graphics/Mesh.h"
#include "graphics/SubMesh.h"
#include "graphics/Material.h"
#include "graphics/Skeleton.h"
#include "graphics/Bone.h"
#include "graphics/Animation.h"
#include "graphics/AnimationTrack.h"

#include "math/Math.h"

#include "ufbx/ufbx.h"

#include <float.h>
#include <limits.h>
#include <math.h>
#include <string.h>

#include <map>
#include <set>
#include <vector>

namespace hpl
{

//The bone indices of a vertex are stored as bytes
static const int kMaxFBXBones = 256;

//Same limit as for the .msh cache
static const int kMaxFBXNodeDepth = 256;

//Longest key time accepted, in seconds. Keeps the conversion to milliseconds in range.
static const double kMaxFBXTime = 1.0e7;

static const size_t kMaxFBXKeyFrames = 1000000;

//////////////////////////////////////////////////////////////////////////
// HELPERS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

//Frees the scene when leaving the function that loaded it
class cFBXScene
{
public:
    cFBXScene() : mpScene(NULL) {}
    ~cFBXScene()
    {
        if(mpScene)
        {
            ufbx_free_scene(mpScene);
        }
    }

    ufbx_scene *mpScene;

private:
    cFBXScene(const cFBXScene&);
    cFBXScene &operator=(const cFBXScene&);
};

//-----------------------------------------------------------------------

//Not a comparison, as those can not be trusted with NaN in release builds (/fp:fast)
static bool FBXIsFinite(double afX)
{
#ifdef _MSC_VER
    return _finite(afX) != 0;
#else
    return finite(afX) != 0;
#endif
}

static bool FBXIsFinite(const cVector3f& avX)
{
    return FBXIsFinite((double)avX.x) && FBXIsFinite((double)avX.y) && FBXIsFinite((double)avX.z);
}

static bool FBXIsFinite(const ufbx_matrix& a_mtxX)
{
    for(int i = 0; i < 12; ++i)
    {
        if(FBXIsFinite(a_mtxX.v[i]) == false)
        {
            return false;
        }
    }
    return true;
}

//-----------------------------------------------------------------------

static tString FBXToString(const ufbx_string& asString)
{
    return asString.length > 0 ? tString(asString.data, asString.length) : tString();
}

static cVector3f FBXToVector(const ufbx_vec3& avVec)
{
    return cVector3f((float)avVec.x, (float)avVec.y, (float)avVec.z);
}

static cQuaternion FBXToQuaternion(const ufbx_quat& aqRot)
{
    cQuaternion qRot((float)aqRot.w, (float)aqRot.x, (float)aqRot.y, (float)aqRot.z);
    qRot.Normalize();
    return qRot;
}

static cMatrixf FBXToMatrix(const ufbx_matrix& a_mtxA)
{
    cMatrixf mtxOut = cMatrixf::Identity;
    for(int row = 0; row < 3; ++row)
    {
        for(int col = 0; col < 4; ++col)
        {
            mtxOut.m[row][col] = (float)a_mtxA.v[col * 3 + row];
        }
    }
    return mtxOut;
}

//-----------------------------------------------------------------------

static bool FBXIsInvertible(const ufbx_matrix& a_mtxA)
{
    return FBXIsFinite(a_mtxA) && fabs(ufbx_matrix_determinant(&a_mtxA)) > 1.0e-15;
}

static bool FBXIsEqual(const ufbx_matrix& a_mtxA, const ufbx_matrix& a_mtxB)
{
    if(FBXIsFinite(a_mtxA) == false || FBXIsFinite(a_mtxB) == false)
    {
        return false;
    }

    for(int i = 0; i < 12; ++i)
    {
        double fMax = 1.0;
        if(fabs(a_mtxA.v[i]) > fMax)
        {
            fMax = fabs(a_mtxA.v[i]);
        }
        if(fabs(a_mtxB.v[i]) > fMax)
        {
            fMax = fabs(a_mtxB.v[i]);
        }

        if(fabs(a_mtxA.v[i] - a_mtxB.v[i]) > 1.0e-4 * fMax)
        {
            return false;
        }
    }
    return true;
}

//-----------------------------------------------------------------------

//Cuts off a time to whole milliseconds, as the FBX SDK did
static float FBXTimeToMilliSeconds(double afTime)
{
    return (float)(int64_t)(afTime * 1000.0) / 1000.0f;
}

//The time to evaluate a key at, made from its float time like in the original loader. The volatile makes
//the product get rounded to a float: 0.033f * 1000 is just below 33 on the x87 FPU, which would give 32 ms.
static double FBXGetEvaluateTime(float afTime)
{
    volatile float fMilliSeconds = afTime * 1000.0f;
    return (double)(int64_t)fMilliSeconds / 1000.0;
}

//-----------------------------------------------------------------------

//Same rules as for .dae files, see CacheIsUsable in MeshLoaderCollada.cpp
static bool FBXCacheIsUsable(const tWString& asFbxFile, const tWString& asCacheFile)
{
    //Not with FileExists, which opens the files. For the source file that is a disk access for nothing.
    cFileListInfo cacheInfo;
    if(cPlatform::GetFileListInfo(asCacheFile, cacheInfo) == false)
    {
        return false;
    }
    cFileListInfo sourceInfo;
    if(cResources::GetForceCacheLoadingAndSkipSaving() || cPlatform::GetFileListInfo(asFbxFile, sourceInfo) == false)
    {
        return true;
    }
    return cacheInfo.mlDate > sourceInfo.mlDate;
}

//-----------------------------------------------------------------------

static bool FBXLoadScene(const tWString& asFile, cFBXScene& aScene)
{
    FILE *pFile = cPlatform::OpenFile(asFile, _W("rb"));
    if(pFile == NULL)
    {
        Error("Could not open FBX file '%s'!\n", cString::To8Char(asFile).c_str());
        return false;
    }

    //The original loader did not convert the axes or units of the file, and the entities
    //of the game are made for that. So no target axes or units are set here.
    ufbx_load_opts opts;
    memset(&opts, 0, sizeof(opts));
    opts.file_format = UFBX_FILE_FORMAT_FBX;
    opts.generate_missing_normals = true;
    opts.node_depth_limit = kMaxFBXNodeDepth;

    ufbx_error error;
    memset(&error, 0, sizeof(error));

    aScene.mpScene = ufbx_load_stdio(pFile, &opts, &error);
    fclose(pFile);

    if(aScene.mpScene == NULL)
    {
        Error("Could not load FBX file '%s': %s %s\n", cString::To8Char(asFile).c_str(),
              FBXToString(error.description).c_str(), error.info);
        return false;
    }
    return true;
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// SKELETON
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

class cFBXSkeletonData
{
public:
    cFBXSkeletonData() : mpSkeleton(NULL) {}
    ~cFBXSkeletonData()
    {
        if(mpSkeleton)
        {
            hplDelete(mpSkeleton);
        }
    }

    cSkeleton *ReleaseSkeleton()
    {
        cSkeleton *pSkeleton = mpSkeleton;
        mpSkeleton = NULL;
        return pSkeleton;
    }

    cSkeleton *mpSkeleton;

    //One for each node in the scene
    std::vector<bool> mvIsBone;
    std::vector<bool> mvHasBindPose;
    std::vector<bool> mvDeformsGeometry; //The node, or something below it, moves geometry
    std::vector<int> mvBoneIndices;
    std::vector<ufbx_matrix> mvBindWorld;
    std::vector<ufbx_matrix> mvBindLocal;

    //One for each bone, same order as in the skeleton
    std::vector<const ufbx_node *> mvBoneNodes;
    std::set<tString> m_setBoneNames;

private:
    cFBXSkeletonData(const cFBXSkeletonData&);
    cFBXSkeletonData &operator=(const cFBXSkeletonData&);
};

//-----------------------------------------------------------------------

//Collision meshes, not drawn
static bool FBXIsCollisionNode(const ufbx_node *apNode)
{
    return FBXToString(apNode->name).compare(0, 4, "CON_") == 0;
}

//-----------------------------------------------------------------------

static bool FBXCreateBones(const ufbx_node *apNode, cBone *apParentBone, int alParentNode,
                           cFBXSkeletonData& aData, const tWString& asFile)
{
    const size_t lNode = apNode->typed_id;

    if(aData.mvIsBone[lNode])
    {
        const tString sName = FBXToString(apNode->name);
        if(sName == "" || aData.m_setBoneNames.insert(sName).second == false)
        {
            Error("FBX file '%s' has an empty or duplicate bone name '%s'!\n", cString::To8Char(asFile).c_str(), sName.c_str());
            return false;
        }
        if(aData.mpSkeleton->GetBoneNum() >= kMaxFBXBones)
        {
            Error("FBX file '%s' has more than %d bones!\n", cString::To8Char(asFile).c_str(), kMaxFBXBones);
            return false;
        }

        //A bone without vertices has no bind pose. The original loader gives it the one of its parent,
        //and the .anm caches of the game need that: their tracks have the full motion for these bones.
        if(aData.mvHasBindPose[lNode] == false)
        {
            aData.mvBindWorld[lNode] = alParentNode >= 0 ? aData.mvBindWorld[alParentNode] : ufbx_identity_matrix;
        }
        if(FBXIsInvertible(aData.mvBindWorld[lNode]) == false)
        {
            Error("Bone '%s' in FBX file '%s' has an invalid bind pose!\n", sName.c_str(), cString::To8Char(asFile).c_str());
            return false;
        }

        ufbx_matrix mtxLocal = aData.mvBindWorld[lNode];
        if(alParentNode >= 0)
        {
            const ufbx_matrix mtxInvParent = ufbx_matrix_invert(&aData.mvBindWorld[alParentNode]);
            mtxLocal = ufbx_matrix_mul(&mtxInvParent, &aData.mvBindWorld[lNode]);
        }
        const ufbx_transform localTransform = ufbx_matrix_to_transform(&mtxLocal);

        cBone *pBone = apParentBone->CreateChildBone(sName, sName);
        pBone->SetTransform(FBXToMatrix(mtxLocal));
        pBone->SetTransformUnscaled(cMath::MatrixQuaternion(FBXToQuaternion(localTransform.rotation)));

        aData.mvBoneIndices[lNode] = aData.mpSkeleton->GetBoneNum() - 1;
        aData.mvBindLocal[lNode] = mtxLocal;
        aData.mvBoneNodes.push_back(apNode);

        apParentBone = pBone;
        alParentNode = (int)lNode;
    }

    for(size_t i = 0; i < apNode->children.count; ++i)
    {
        if(FBXCreateBones(apNode->children.data[i], apParentBone, alParentNode, aData, asFile) == false)
        {
            return false;
        }
    }
    return true;
}

//-----------------------------------------------------------------------

//Goes through the nodes in the same order as the original loader. Some animations of the children have
//several meshes with different bind poses for the head, and their .anm caches use the last one found.
static void FBXCollectBindPoses(const ufbx_node *apNode, cFBXSkeletonData& aData, const tWString& asFile, bool& abWarned)
{
    if(apNode->mesh)
    {
        const ufbx_skin_deformer_list& lstSkins = apNode->mesh->skin_deformers;
        for(size_t i = 0; i < lstSkins.count; ++i)
        {
            const ufbx_skin_cluster_list& lstClusters = lstSkins.data[i]->clusters;
            for(size_t j = 0; j < lstClusters.count; ++j)
            {
                const ufbx_skin_cluster *pCluster = lstClusters.data[j];
                if(pCluster->bone_node == NULL)
                {
                    continue;
                }

                const size_t lNode = pCluster->bone_node->typed_id;
                if(aData.mvHasBindPose[lNode] && abWarned == false &&
                   FBXIsEqual(aData.mvBindWorld[lNode], pCluster->bind_to_world) == false)
                {
                    Warning("FBX file '%s' has different bind poses for bone '%s', using the last one\n",
                            cString::To8Char(asFile).c_str(), FBXToString(pCluster->bone_node->name).c_str());
                    abWarned = true;
                }

                aData.mvIsBone[lNode] = true;
                aData.mvHasBindPose[lNode] = true;
                aData.mvBindWorld[lNode] = pCluster->bind_to_world;
            }
        }
    }

    for(size_t i = 0; i < apNode->children.count; ++i)
    {
        FBXCollectBindPoses(apNode->children.data[i], aData, asFile, abWarned);
    }
}

//-----------------------------------------------------------------------

//Returns true with no skeleton if the scene has no bones
static bool FBXLoadSkeleton(const ufbx_scene *apScene, cFBXSkeletonData& aData, const tWString& asFile)
{
    const size_t lNodeNum = apScene->nodes.count;
    if(lNodeNum > (size_t)INT_MAX)
    {
        Error("FBX file '%s' has too many nodes!\n", cString::To8Char(asFile).c_str());
        return false;
    }

    aData.mvIsBone.resize(lNodeNum, false);
    aData.mvHasBindPose.resize(lNodeNum, false);
    aData.mvDeformsGeometry.resize(lNodeNum, false);
    aData.mvBoneIndices.resize(lNodeNum, -1);
    aData.mvBindWorld.resize(lNodeNum, ufbx_identity_matrix);
    aData.mvBindLocal.resize(lNodeNum, ufbx_identity_matrix);

    for(size_t i = 0; i < lNodeNum; ++i)
    {
        const ufbx_node *pNode = apScene->nodes.data[i];
        aData.mvBindWorld[i] = pNode->node_to_world;
        aData.mvIsBone[i] = pNode->bone != NULL && pNode->is_root == false;
    }

    bool bWarned = false;
    FBXCollectBindPoses(apScene->root_node, aData, asFile, bWarned);

    bool bHasBones = false;
    for(size_t i = 0; i < lNodeNum; ++i)
    {
        const ufbx_node *pNode = apScene->nodes.data[i];

        if(aData.mvIsBone[i])
        {
            bHasBones = true;
        }

        const bool bHasGeometry = pNode->mesh != NULL && pNode->mesh->num_triangles > 0 && FBXIsCollisionNode(pNode) == false;
        if(aData.mvHasBindPose[i] || bHasGeometry)
        {
            for(const ufbx_node *pParent = pNode; pParent != NULL; pParent = pParent->parent)
            {
                aData.mvDeformsGeometry[pParent->typed_id] = true;
            }
        }
    }
    if(bHasBones == false)
    {
        return true;
    }

    aData.mpSkeleton = hplNew( cSkeleton, () );
    return FBXCreateBones(apScene->root_node, aData.mpSkeleton->GetRootBone(), -1, aData, asFile);
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// MESH
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

class cFBXVertex
{
public:
    cVector3f mvPos;
    cVector3f mvNormal;
    cVector3f mvUV;
    cVector3f mvTangent;
    cVector3f mvBitangent;
    cColor mColor;
    float mfTangentSign;
    uint32_t mlControlPoint;
};

//-----------------------------------------------------------------------

//Triangle corners with the same indices are the same vertex
class cFBXVertexKey
{
public:
    enum { eIndexNum = 6 };

    uint32_t mvIndices[eIndexNum];

    bool operator<(const cFBXVertexKey& aKey) const
    {
        for(int i = 0; i < eIndexNum; ++i)
        {
            if(mvIndices[i] != aKey.mvIndices[i])
            {
                return mvIndices[i] < aKey.mvIndices[i];
            }
        }
        return false;
    }
};

typedef std::map<cFBXVertexKey, unsigned int> tFBXVertexMap;
typedef tFBXVertexMap::iterator tFBXVertexMapIt;

//-----------------------------------------------------------------------

//The FBX materials are named after the .mat files. The texture is only used for materials without a
//name, as it can be an old path from the artist (the one of the gent is wretch.dds).
static tString FBXGetMaterialName(const ufbx_material *apMaterial)
{
    if(apMaterial == NULL)
    {
        return "";
    }

    tString sName = FBXToString(apMaterial->name);
    const ufbx_texture *pTexture = apMaterial->fbx.diffuse_color.texture;
    if(sName == "" && pTexture)
    {
        tString sTexture = FBXToString(pTexture->relative_filename);
        if(sTexture == "")
        {
            sTexture = FBXToString(pTexture->filename);
        }
        if(sTexture == "")
        {
            sTexture = FBXToString(pTexture->name);
        }
        if(sTexture != "")
        {
            sName = cString::GetFileName(sTexture);
        }
    }

    return sName == "" ? sName : cString::SetFileExt(sName, "mat");
}

//-----------------------------------------------------------------------

static void FBXBuildTangents(std::vector<cFBXVertex>& avVertices, const tUIntVec& avIndices, bool abInFile)
{
    if(abInFile == false)
    {
        for(size_t i = 0; i + 2 < avIndices.size(); i += 3)
        {
            cFBXVertex& vtxA = avVertices[avIndices[i + 0]];
            cFBXVertex& vtxB = avVertices[avIndices[i + 1]];
            cFBXVertex& vtxC = avVertices[avIndices[i + 2]];

            const cVector3f vEdge1 = vtxB.mvPos - vtxA.mvPos;
            const cVector3f vEdge2 = vtxC.mvPos - vtxA.mvPos;
            const cVector3f vUV1 = vtxB.mvUV - vtxA.mvUV;
            const cVector3f vUV2 = vtxC.mvUV - vtxA.mvUV;

            const float fDet = vUV1.x * vUV2.y - vUV1.y * vUV2.x;
            if(fabsf(fDet) < 1.0e-12f)
            {
                continue;
            }

            const cVector3f vTangent = (vEdge1 * vUV2.y - vEdge2 * vUV1.y) / fDet;
            const cVector3f vBitangent = (vEdge2 * vUV1.x - vEdge1 * vUV2.x) / fDet;

            vtxA.mvTangent += vTangent;
            vtxB.mvTangent += vTangent;
            vtxC.mvTangent += vTangent;
            vtxA.mvBitangent += vBitangent;
            vtxB.mvBitangent += vBitangent;
            vtxC.mvBitangent += vBitangent;
        }
    }

    for(size_t i = 0; i < avVertices.size(); ++i)
    {
        cFBXVertex& vtx = avVertices[i];

        vtx.mvTangent -= vtx.mvNormal * cMath::Vector3Dot(vtx.mvNormal, vtx.mvTangent);
        if(vtx.mvTangent.Normalize() <= 1.0e-8f)
        {
            //No usable texture coordinates, any direction along the surface will do
            const cVector3f vAxis = fabsf(vtx.mvNormal.x) < 0.9f ? cVector3f(1, 0, 0) : cVector3f(0, 1, 0);
            vtx.mvTangent = cMath::Vector3Cross(vAxis, vtx.mvNormal);
            vtx.mvTangent.Normalize();
        }

        const cVector3f vCross = cMath::Vector3Cross(vtx.mvNormal, vtx.mvTangent);
        vtx.mfTangentSign = cMath::Vector3Dot(vCross, vtx.mvBitangent) < 0 ? -1.0f : 1.0f;
    }
}

//-----------------------------------------------------------------------

//Adds up to 4 bones for a vertex. Returns false if it has none.
static bool FBXAddSkinPairs(cSubMesh *apSubMesh, unsigned int alVtx, uint32_t alControlPoint,
                            const ufbx_skin_deformer *apSkin, const cFBXSkeletonData& aSkeleton)
{
    if(alControlPoint >= apSkin->vertices.count)
    {
        return false;
    }

    const ufbx_skin_vertex& skinVtx = apSkin->vertices.data[alControlPoint];
    const int lMaxBones = apSkin->skinning_method == UFBX_SKINNING_METHOD_RIGID ? 1 : 4;

    //The weights are sorted, biggest first
    int lNum = 0;
    int vBones[4];
    double vWeights[4];
    double fTotal = 0;
    for(uint32_t i = 0; i < skinVtx.num_weights && lNum < lMaxBones; ++i)
    {
        const ufbx_skin_weight& weight = apSkin->weights.data[skinVtx.weight_begin + i];
        const ufbx_node *pBoneNode = apSkin->clusters.data[weight.cluster_index]->bone_node;
        const int lBone = pBoneNode ? aSkeleton.mvBoneIndices[pBoneNode->typed_id] : -1;
        if(lBone < 0 || FBXIsFinite(weight.weight) == false || weight.weight <= 0)
        {
            continue;
        }

        vBones[lNum] = lBone;
        vWeights[lNum] = weight.weight;
        fTotal += weight.weight;
        ++lNum;
    }
    if(lNum == 0 || FBXIsFinite(fTotal) == false)
    {
        return false;
    }

    for(int i = 0; i < lNum; ++i)
    {
        apSubMesh->AddVertexBonePair(cVertexBonePair(alVtx, (unsigned int)vBones[i], (float)(vWeights[i] / fTotal)));
    }
    return true;
}

//-----------------------------------------------------------------------

//Creates a sub mesh for each material of the mesh in the node. A mesh that can not be used is skipped with
//a warning, so the rest of the model still shows. Returns false if loading can not go on.
static bool FBXLoadMeshNode(const ufbx_node *apNode, cMesh *apMesh, const cFBXSkeletonData& aSkeleton,
                            iLowLevelGraphics *apLowLevelGraphics, cMaterialManager *apMaterialManager,
                            cMeshManager *apMeshManager, const tWString& asFile, tMeshLoadFlag aFlags)
{
    const ufbx_mesh *pFbxMesh = apNode->mesh;
    if(pFbxMesh == NULL || pFbxMesh->num_triangles == 0 || FBXIsCollisionNode(apNode))
    {
        return true;
    }

    const tString sFile = cString::To8Char(asFile);
    const tString sNodeName = FBXToString(apNode->name);

    if(pFbxMesh->num_indices > (size_t)INT_MAX || pFbxMesh->num_triangles > (size_t)INT_MAX / 3)
    {
        Error("Mesh '%s' in FBX file '%s' is too big!\n", sNodeName.c_str(), sFile.c_str());
        return false;
    }

    /////////////////////////////////
    // Things the engine does not have
    if(pFbxMesh->skin_deformers.count > 1)
    {
        Warning("Mesh '%s' in FBX file '%s' has several skins, only the first is used\n", sNodeName.c_str(), sFile.c_str());
    }
    if(pFbxMesh->blend_deformers.count > 0 || pFbxMesh->cache_deformers.count > 0)
    {
        Warning("Mesh '%s' in FBX file '%s' has blend shapes or a vertex cache, these are not supported and not used\n",
                sNodeName.c_str(), sFile.c_str());
    }

    /////////////////////////////////
    // Bones
    const ufbx_skin_deformer *pSkin = NULL;
    const ufbx_node *pAttachNode = NULL; //The bone a mesh without a skin follows
    int lDefaultBone = -1; //For vertices without a bone of their own
    if(aSkeleton.mvBoneNodes.empty() == false)
    {
        if(pFbxMesh->skin_deformers.count > 0)
        {
            pSkin = pFbxMesh->skin_deformers.data[0];
            for(size_t i = 0; i < pSkin->clusters.count && lDefaultBone < 0; ++i)
            {
                const ufbx_node *pBoneNode = pSkin->clusters.data[i]->bone_node;
                if(pBoneNode)
                {
                    lDefaultBone = aSkeleton.mvBoneIndices[pBoneNode->typed_id];
                }
            }

            if(pSkin->skinning_method != UFBX_SKINNING_METHOD_LINEAR && pSkin->skinning_method != UFBX_SKINNING_METHOD_RIGID)
            {
                Warning("Mesh '%s' in FBX file '%s' uses dual quaternion skinning, using linear skinning instead\n",
                        sNodeName.c_str(), sFile.c_str());
            }
        }
        else
        {
            for(const ufbx_node *pParent = apNode; pParent != NULL && pAttachNode == NULL; pParent = pParent->parent)
            {
                if(aSkeleton.mvBoneIndices[pParent->typed_id] >= 0)
                {
                    pAttachNode = pParent;
                    lDefaultBone = aSkeleton.mvBoneIndices[pParent->typed_id];
                }
            }
        }

        if(lDefaultBone < 0)
        {
            Warning("Mesh '%s' in FBX file '%s' is not connected to a bone of the skeleton, skipping it\n",
                    sNodeName.c_str(), sFile.c_str());
            return true;
        }
    }

    /////////////////////////////////
    // Transform
    //The original loader does not use the geometric transform of the node here (the meshes of the children
    //have one), and the .msh caches of the game are the same. Using it moves body parts out of place.
    ufbx_matrix mtxTransform = apNode->node_to_world;
    if(pAttachNode)
    {
        if(FBXIsInvertible(pAttachNode->node_to_world) == false)
        {
            Warning("Mesh '%s' in FBX file '%s' has a parent with an invalid transform, skipping it\n", sNodeName.c_str(), sFile.c_str());
            return true;
        }
        const ufbx_matrix mtxInvParent = ufbx_matrix_invert(&pAttachNode->node_to_world);
        const ufbx_matrix mtxLocal = ufbx_matrix_mul(&mtxInvParent, &apNode->node_to_world);
        mtxTransform = ufbx_matrix_mul(&aSkeleton.mvBindWorld[pAttachNode->typed_id], &mtxLocal);
    }
    if(FBXIsInvertible(mtxTransform) == false)
    {
        Warning("Mesh '%s' in FBX file '%s' has an invalid transform, skipping it\n", sNodeName.c_str(), sFile.c_str());
        return true;
    }
    const ufbx_matrix mtxNormalTransform = ufbx_matrix_for_normals(&mtxTransform);

    //Front faces are clockwise in the engine but not in FBX. A mirrored transform already turns them.
    const bool bFlipTriangles = ufbx_matrix_determinant(&mtxTransform) >= 0;

    const bool bHasUV = pFbxMesh->vertex_uv.exists;
    const bool bHasColor = pFbxMesh->vertex_color.exists;
    const bool bHasTangents = pFbxMesh->vertex_tangent.exists && pFbxMesh->vertex_bitangent.exists;

    std::vector<uint32_t> vCorners(pFbxMesh->max_face_triangles * 3);
    int lUnconnectedNum = 0;

    for(size_t part = 0; part < pFbxMesh->material_parts.count; ++part)
    {
        const ufbx_mesh_part& meshPart = pFbxMesh->material_parts.data[part];
        if(meshPart.num_triangles == 0)
        {
            continue;
        }

        const ufbx_material *pFbxMaterial = part < apNode->materials.count ? apNode->materials.data[part] : NULL;
        cColor materialColor(1, 1);
        if(pFbxMaterial && pFbxMaterial->fbx.diffuse_color.has_value)
        {
            const ufbx_vec3& vColor = pFbxMaterial->fbx.diffuse_color.value_vec3;
            materialColor = cColor((float)vColor.x, (float)vColor.y, (float)vColor.z,
                                   (float)pFbxMaterial->fbx.diffuse_factor.value_real);
        }

        /////////////////////////////////
        // Get vertices and indices
        std::vector<cFBXVertex> vVertices;
        tUIntVec vIndices;
        tFBXVertexMap mapVertices;
        vIndices.reserve(meshPart.num_triangles * 3);

        for(size_t i = 0; i < meshPart.face_indices.count; ++i)
        {
            const ufbx_face face = pFbxMesh->faces.data[meshPart.face_indices.data[i]];
            if(face.num_indices < 3)
            {
                continue;
            }

            const size_t lCornerNum = (size_t)ufbx_triangulate_face(&vCorners[0], vCorners.size(), pFbxMesh, face) * 3;
            for(size_t j = 0; j < lCornerNum; ++j)
            {
                const uint32_t lCorner = vCorners[j];

                cFBXVertexKey key;
                key.mvIndices[0] = pFbxMesh->vertex_indices.data[lCorner];
                key.mvIndices[1] = pFbxMesh->vertex_normal.indices.data[lCorner];
                key.mvIndices[2] = bHasUV ? pFbxMesh->vertex_uv.indices.data[lCorner] : UFBX_NO_INDEX;
                key.mvIndices[3] = bHasColor ? pFbxMesh->vertex_color.indices.data[lCorner] : UFBX_NO_INDEX;
                key.mvIndices[4] = bHasTangents ? pFbxMesh->vertex_tangent.indices.data[lCorner] : UFBX_NO_INDEX;
                key.mvIndices[5] = bHasTangents ? pFbxMesh->vertex_bitangent.indices.data[lCorner] : UFBX_NO_INDEX;

                tFBXVertexMapIt it = mapVertices.find(key);
                if(it != mapVertices.end())
                {
                    vIndices.push_back(it->second);
                    continue;
                }

                cFBXVertex vtx;
                vtx.mvPos = FBXToVector(ufbx_transform_position(&mtxTransform, ufbx_get_vertex_vec3(&pFbxMesh->vertex_position, lCorner)));
                vtx.mvNormal = FBXToVector(ufbx_transform_direction(&mtxNormalTransform, ufbx_get_vertex_vec3(&pFbxMesh->vertex_normal, lCorner)));
                vtx.mvNormal.Normalize();
                vtx.mvUV = cVector3f(0, 0, 0);
                vtx.mvTangent = cVector3f(0, 0, 0);
                vtx.mvBitangent = cVector3f(0, 0, 0);
                vtx.mColor = materialColor;
                vtx.mfTangentSign = 1.0f;
                vtx.mlControlPoint = key.mvIndices[0];
                if(bHasUV)
                {
                    const ufbx_vec2 vUV = ufbx_get_vertex_vec2(&pFbxMesh->vertex_uv, lCorner);
                    vtx.mvUV = cVector3f((float)vUV.x, 1.0f - (float)vUV.y, 0);
                }
                if(bHasColor)
                {
                    const ufbx_vec4 vColor = ufbx_get_vertex_vec4(&pFbxMesh->vertex_color, lCorner);
                    vtx.mColor = cColor((float)vColor.x, (float)vColor.y, (float)vColor.z, (float)vColor.w);
                }
                if(bHasTangents)
                {
                    vtx.mvTangent = FBXToVector(ufbx_transform_direction(&mtxTransform, ufbx_get_vertex_vec3(&pFbxMesh->vertex_tangent, lCorner)));
                    //Flipped, as the V coordinate is too
                    vtx.mvBitangent = FBXToVector(ufbx_transform_direction(&mtxTransform, ufbx_get_vertex_vec3(&pFbxMesh->vertex_bitangent, lCorner))) * -1.0f;
                }

                if(FBXIsFinite(vtx.mvPos) == false || FBXIsFinite(vtx.mvNormal) == false || FBXIsFinite(vtx.mvUV) == false ||
                   FBXIsFinite(vtx.mvTangent) == false || FBXIsFinite(vtx.mvBitangent) == false)
                {
                    Error("Mesh '%s' in FBX file '%s' has invalid vertices!\n", sNodeName.c_str(), sFile.c_str());
                    return false;
                }

                const unsigned int lIndex = (unsigned int)vVertices.size();
                vVertices.push_back(vtx);
                mapVertices.insert(tFBXVertexMap::value_type(key, lIndex));
                vIndices.push_back(lIndex);
            }
        }
        if(vIndices.empty())
        {
            continue;
        }

        if(bFlipTriangles)
        {
            for(size_t i = 0; i + 2 < vIndices.size(); i += 3)
            {
                const unsigned int lTemp = vIndices[i];
                vIndices[i] = vIndices[i + 2];
                vIndices[i + 2] = lTemp;
            }
        }

        FBXBuildTangents(vVertices, vIndices, bHasTangents);

        /////////////////////////////////
        // Create sub mesh and vertex buffer
        tString sSubMeshName = sNodeName;
        if(pFbxMesh->material_parts.count > 1)
        {
            sSubMeshName += "_" + cString::ToString((int)part);
        }

        cSubMesh *pSubMesh = apMesh->CreateSubMesh(sSubMeshName);
        pSubMesh->SetModelScale(cVector3f(1, 1, 1)); //Already in the vertices

        iVertexBuffer *pVtxBuffer = apLowLevelGraphics->CreateVertexBuffer(eVertexBufferType_Hardware, eVertexBufferDrawType_Tri,
                                    eVertexBufferUsageType_Static, (int)vVertices.size(), (int)vIndices.size());
        if(pVtxBuffer == NULL)
        {
            Error("Could not create the vertex buffer of mesh '%s' in FBX file '%s'!\n", sNodeName.c_str(), sFile.c_str());
            return false;
        }
        pSubMesh->SetVertexBuffer(pVtxBuffer);

        pVtxBuffer->CreateElementArray(eVertexBufferElement_Position, eVertexBufferElementFormat_Float, 4);
        pVtxBuffer->CreateElementArray(eVertexBufferElement_Normal, eVertexBufferElementFormat_Float, 3);
        pVtxBuffer->CreateElementArray(eVertexBufferElement_Texture0, eVertexBufferElementFormat_Float, 3);
        pVtxBuffer->CreateElementArray(eVertexBufferElement_Color0, eVertexBufferElementFormat_Float, 4);
        pVtxBuffer->CreateElementArray(eVertexBufferElement_Texture1Tangent, eVertexBufferElementFormat_Float, 4);

        for(size_t i = 0; i < vVertices.size(); ++i)
        {
            const cFBXVertex& vtx = vVertices[i];

            pVtxBuffer->AddVertexVec4f(eVertexBufferElement_Position, vtx.mvPos, 1.0f);
            pVtxBuffer->AddVertexVec3f(eVertexBufferElement_Normal, vtx.mvNormal);
            pVtxBuffer->AddVertexVec3f(eVertexBufferElement_Texture0, vtx.mvUV);
            pVtxBuffer->AddVertexColor(eVertexBufferElement_Color0, vtx.mColor);
            pVtxBuffer->AddVertexVec4f(eVertexBufferElement_Texture1Tangent, vtx.mvTangent, vtx.mfTangentSign);

            if(lDefaultBone < 0)
            {
                continue; //No skeleton
            }
            if(pSkin && FBXAddSkinPairs(pSubMesh, (unsigned int)i, vtx.mlControlPoint, pSkin, aSkeleton))
            {
                continue;
            }
            if(pSkin)
            {
                ++lUnconnectedNum;
            }
            pSubMesh->AddVertexBonePair(cVertexBonePair((unsigned int)i, (unsigned int)lDefaultBone, 1.0f));
        }

        for(size_t i = 0; i < vIndices.size(); ++i)
        {
            pVtxBuffer->AddIndex(vIndices[i]);
        }

        if(pVtxBuffer->Compile(0) == false)
        {
            Error("Could not compile the vertex buffer of mesh '%s' in FBX file '%s'!\n", sNodeName.c_str(), sFile.c_str());
            return false;
        }

        /////////////////////////////////
        // Material
        tString sMaterial = FBXGetMaterialName(pFbxMaterial);
        pSubMesh->SetMaterialName(sMaterial);
        if(sMaterial != "" && (aFlags & eMeshLoadFlag_NoMaterial) == 0)
        {
            //Use fast load material if set.
            if(apMeshManager->GetUseFastloadMaterial() && apMeshManager->GetFastloadMaterial() != "")
            {
                sMaterial = apMeshManager->GetFastloadMaterial();
            }
            pSubMesh->SetMaterial(apMaterialManager->CreateMaterial(sMaterial));
        }

        pSubMesh->Compile();
    }

    if(lUnconnectedNum > 0)
    {
        Warning("Mesh '%s' in FBX file '%s' has %d vertices without a bone, connecting them to '%s'\n", sNodeName.c_str(), sFile.c_str(),
                lUnconnectedNum, FBXToString(aSkeleton.mvBoneNodes[lDefaultBone]->name).c_str());
    }
    return true;
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// ANIMATION
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

//Gets the key frame that takes a bone from its bind pose to the animated transform. The engine only
//animates rotation and translation, abExact is false if there was scale or shear that is lost.
static bool FBXGetKeyFrame(const ufbx_matrix& a_mtxBind, const ufbx_matrix& a_mtxAnimated, bool abDeformsGeometry,
                           cKeyFrame& aKeyFrame, bool& abExact)
{
    if(FBXIsFinite(a_mtxAnimated) == false)
    {
        return false;
    }

    aKeyFrame.rotation = cQuaternion::Identity;
    aKeyFrame.trans = FBXToVector(a_mtxAnimated.cols[3]) - FBXToVector(a_mtxBind.cols[3]);
    abExact = false;

    //Scaled to nothing, there is no rotation to get
    if(FBXIsInvertible(a_mtxAnimated) == false)
    {
        return FBXIsFinite(aKeyFrame.trans);
    }

    const ufbx_matrix mtxInvBind = ufbx_matrix_invert(&a_mtxBind);
    ufbx_matrix mtxDelta = ufbx_matrix_mul(&mtxInvBind, &a_mtxAnimated);
    mtxDelta.cols[3] = ufbx_zero_vec3;

    //Compare with only the rotation of it
    ufbx_transform rotation = ufbx_matrix_to_transform(&mtxDelta);
    rotation.translation = ufbx_zero_vec3;
    rotation.scale.x = 1;
    rotation.scale.y = 1;
    rotation.scale.z = 1;
    const ufbx_matrix mtxRotation = ufbx_transform_to_matrix(&rotation);
    abExact = FBXIsEqual(mtxDelta, mtxRotation);

    //Bones at the end of a chain (eg. the toes of a 3ds Max biped) can be mirrored. The FBX SDK mirrors all
    //three axes for these and ufbx only one, which gives another rotation. Do it like the SDK.
    if(abExact == false && abDeformsGeometry == false)
    {
        ufbx_matrix mtxMarker = a_mtxAnimated;
        if(ufbx_matrix_determinant(&mtxMarker) < 0)
        {
            for(int i = 0; i < 9; ++i)
            {
                mtxMarker.v[i] = -mtxMarker.v[i];
            }
        }
        rotation = ufbx_matrix_to_transform(&mtxMarker);
    }

    aKeyFrame.rotation = FBXToQuaternion(rotation.rotation);
    return FBXIsFinite(aKeyFrame.trans);
}

//-----------------------------------------------------------------------

//Gets the times where a bone has a key. Like in the original loader these are the keys in the file, not a
//fixed frame rate, and only the first layer is looked at.
static bool FBXGetKeyTimes(const ufbx_anim_layer *apLayer, const ufbx_node *apNode, std::set<float>& a_setTimes)
{
    static const char *vProperties[3] = { UFBX_Lcl_Translation, UFBX_Lcl_Rotation, UFBX_Lcl_Scaling };

    for(int prop = 0; prop < 3; ++prop)
    {
        const ufbx_anim_prop *pProp = ufbx_find_anim_prop(apLayer, &apNode->element, vProperties[prop]);
        if(pProp == NULL || pProp->anim_value == NULL)
        {
            continue;
        }

        for(int axis = 0; axis < 3; ++axis)
        {
            const ufbx_anim_curve *pCurve = pProp->anim_value->curves[axis];
            if(pCurve == NULL)
            {
                continue;
            }

            for(size_t i = 0; i < pCurve->keyframes.count; ++i)
            {
                const double fTime = pCurve->keyframes.data[i].time;
                if(FBXIsFinite(fTime) == false || fabs(fTime) > kMaxFBXTime)
                {
                    return false;
                }
                a_setTimes.insert(FBXTimeToMilliSeconds(fTime));
            }
        }
    }
    return true;
}

//-----------------------------------------------------------------------

static cAnimation *FBXCreateAnimation(const ufbx_scene *apScene, const cFBXSkeletonData& aSkeleton, const tWString& asFile)
{
    const tString sFile = cString::To8Char(asFile);

    //Use the first take with a length
    const ufbx_anim_stack *pStack = NULL;
    for(size_t i = 0; i < apScene->anim_stacks.count && pStack == NULL; ++i)
    {
        const ufbx_anim_stack *pTest = apScene->anim_stacks.data[i];
        if(pTest->layers.count > 0 && pTest->time_end > pTest->time_begin)
        {
            pStack = pTest;
        }
    }
    if(pStack == NULL || aSkeleton.mvBoneNodes.empty())
    {
        Error("FBX file '%s' has no animation for a skeleton!\n", sFile.c_str());
        return NULL;
    }
    if(FBXIsFinite(pStack->time_end) == false || fabs(pStack->time_end) > kMaxFBXTime)
    {
        Error("The animation in FBX file '%s' has an invalid length!\n", sFile.c_str());
        return NULL;
    }

    cAnimation *pAnimation = hplNew( cAnimation, (FBXToString(pStack->name), asFile, cString::GetFileName(sFile)) );
    pAnimation->SetLength(FBXTimeToMilliSeconds(pStack->time_end));
    pAnimation->ReserveTrackNum((int)aSkeleton.mvBoneNodes.size());

    bool bWarned = false;
    size_t lKeyFrameNum = 0;
    for(size_t bone = 0; bone < aSkeleton.mvBoneNodes.size(); ++bone)
    {
        const ufbx_node *pNode = aSkeleton.mvBoneNodes[bone];
        const size_t lNode = pNode->typed_id;
        const tString sBone = FBXToString(pNode->name);

        std::set<float> setTimes;
        const bool bTimesOk = FBXGetKeyTimes(pStack->layers.data[0], pNode, setTimes);
        lKeyFrameNum += setTimes.size();
        if(bTimesOk == false || lKeyFrameNum > kMaxFBXKeyFrames)
        {
            Error("The animation in FBX file '%s' has invalid or too many keys!\n", sFile.c_str());
            hplDelete(pAnimation);
            return NULL;
        }

        //Bones without keys get a track too, as in the .anm caches of the game
        cAnimationTrack *pTrack = pAnimation->CreateTrack(sBone, eAnimTransformFlag_Translate | eAnimTransformFlag_Rotate);

        for(std::set<float>::const_iterator it = setTimes.begin(); it != setTimes.end(); ++it)
        {
            //Only this bone is evaluated, as evaluating the whole scene for each time is very slow.
            //Unlike for meshes, the original loader does use the geometric transform here.
            const ufbx_transform transform = ufbx_evaluate_transform(pStack->anim, pNode, FBXGetEvaluateTime(*it));
            const ufbx_matrix mtxNode = ufbx_transform_to_matrix(&transform);
            const ufbx_matrix mtxAnimated = ufbx_matrix_mul(&mtxNode, &pNode->geometry_to_node);

            cKeyFrame keyFrame;
            bool bExact = true;
            if(FBXGetKeyFrame(aSkeleton.mvBindLocal[lNode], mtxAnimated, aSkeleton.mvDeformsGeometry[lNode], keyFrame, bExact) == false)
            {
                Error("Bone '%s' in FBX file '%s' has an invalid transform at %f seconds!\n", sBone.c_str(), sFile.c_str(), *it);
                hplDelete(pAnimation);
                return NULL;
            }
            if(bExact == false && aSkeleton.mvDeformsGeometry[lNode] && bWarned == false)
            {
                Warning("Bone '%s' in FBX file '%s' has animated scale, only rotation and translation are supported\n", sBone.c_str(), sFile.c_str());
                bWarned = true;
            }

            cKeyFrame *pKeyFrame = pTrack->CreateKeyFrame(*it);
            pKeyFrame->trans = keyFrame.trans;
            pKeyFrame->rotation = keyFrame.rotation;
        }
    }

    return pAnimation;
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// CONSTRUCTORS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

cMeshLoaderFBX::cMeshLoaderFBX(iLowLevelGraphics *apLowLevelGraphics, cMeshLoaderMSH *apMeshLoaderMSH, bool abLoadAndSaveMSHFormat)
    : iMeshLoader(apLowLevelGraphics)
{
    mpMeshLoaderMSH = apMeshLoaderMSH;
    mbLoadAndSaveMSHFormat = abLoadAndSaveMSHFormat;

    AddSupportedExtension("fbx");
}

//-----------------------------------------------------------------------

cMeshLoaderFBX::~cMeshLoaderFBX()
{
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PUBLIC METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

cMesh *cMeshLoaderFBX::LoadMesh(const tWString& asFile, tMeshLoadFlag aFlags)
{
    const tWString sCacheFile = cString::SetFileExtW(asFile, _W("msh"));

    /////////////////////////////////////////////////
    // Try using the cache
    if(mbLoadAndSaveMSHFormat && FBXCacheIsUsable(asFile, sCacheFile))
    {
        cMesh *pMesh = mpMeshLoaderMSH->LoadMesh(sCacheFile, aFlags);
        if(pMesh)
        {
            pMesh->SetFullPath(asFile);//Use fbx as full path! (otherwise file will be loaded several times!)
            return pMesh;
        }
        Log("Mesh cache '%s' could not be loaded, making it again from the .fbx\n", cString::To8Char(sCacheFile).c_str());
    }

    /////////////////////////////////////////////////
    // Load the file
    cFBXScene scene;
    if(FBXLoadScene(asFile, scene) == false)
    {
        return NULL;
    }

    cFBXSkeletonData skeletonData;
    if(FBXLoadSkeleton(scene.mpScene, skeletonData, asFile) == false)
    {
        return NULL;
    }

    cMesh *pMesh = hplNew( cMesh, (cString::To8Char(asFile), asFile, mpMaterialManager, mpAnimationManager) );
    if(skeletonData.mpSkeleton)
    {
        pMesh->SetSkeleton(skeletonData.ReleaseSkeleton());
    }

    if(aFlags & eMeshLoadFlag_NoGeometry)
    {
        return pMesh;
    }

    /////////////////////////////////////////////////
    // Create sub meshes
    for(size_t i = 0; i < scene.mpScene->nodes.count; ++i)
    {
        if(FBXLoadMeshNode(scene.mpScene->nodes.data[i], pMesh, skeletonData, mpLowLevelGraphics,
                           mpMaterialManager, mpMeshManager, asFile, aFlags) == false)
        {
            hplDelete(pMesh);
            return NULL;
        }
    }
    if(pMesh->GetSubMeshNum() == 0)
    {
        Error("FBX file '%s' has no mesh that can be used!\n", cString::To8Char(asFile).c_str());
        hplDelete(pMesh);
        return NULL;
    }

    pMesh->CompileBonesAndSubMeshes();

    /////////////////////////////////////////////////
    // Save the cache. A mesh loaded without materials is not complete, so it must not become the cache.
    if(mbLoadAndSaveMSHFormat && (aFlags & eMeshLoadFlag_NoMaterial) == 0)
    {
        mpMeshLoaderMSH->SaveMesh(pMesh, sCacheFile);
    }

    return pMesh;
}

//-----------------------------------------------------------------------

cAnimation *cMeshLoaderFBX::LoadAnimation(const tWString& asFile)
{
    const tWString sCacheFile = cString::SetFileExtW(asFile, _W("anm"));

    /////////////////////////////////////////////////
    // Try using the cache
    if(mbLoadAndSaveMSHFormat && FBXCacheIsUsable(asFile, sCacheFile))
    {
        cAnimation *pAnimation = mpMeshLoaderMSH->LoadAnimation(sCacheFile);
        if(pAnimation)
        {
            pAnimation->SetFullPath(asFile);//Use fbx as full path! (otherwise file will be loaded several times!)
            return pAnimation;
        }
        Log("Animation cache '%s' could not be loaded, making it again from the .fbx\n", cString::To8Char(sCacheFile).c_str());
    }

    /////////////////////////////////////////////////
    // Load the file
    cFBXScene scene;
    if(FBXLoadScene(asFile, scene) == false)
    {
        return NULL;
    }

    cFBXSkeletonData skeletonData;
    if(FBXLoadSkeleton(scene.mpScene, skeletonData, asFile) == false)
    {
        return NULL;
    }

    cAnimation *pAnimation = FBXCreateAnimation(scene.mpScene, skeletonData, asFile);
    if(pAnimation && mbLoadAndSaveMSHFormat)
    {
        mpMeshLoaderMSH->SaveAnimation(pAnimation, sCacheFile);
    }

    return pAnimation;
}

//-----------------------------------------------------------------------
}
