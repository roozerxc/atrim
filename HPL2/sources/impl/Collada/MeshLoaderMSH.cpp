#include "impl/Collada/MeshLoaderMSH.h"

#include "system/LowLevelSystem.h"
#include "graphics/LowLevelGraphics.h"
#include "graphics/VertexBuffer.h"
#include "system/String.h"
#include "system/Platform.h"
#include "resources/BinaryBuffer.h"

#include "graphics/Mesh.h"
#include "graphics/Animation.h"
#include "graphics/AnimationTrack.h"
#include "graphics/Skeleton.h"
#include "graphics/Bone.h"
#include "graphics/SubMesh.h"
#include "resources/MaterialManager.h"
#include "resources/MeshManager.h"
#include "graphics/Material.h"

#include "scene/Node3D.h"

#include "math/Math.h"

#include <stdio.h>

namespace hpl
{

//////////////////////////////////////////////////////////////////////////
// PUBLIC DATA
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

bool gbLogMSHLoad = false;

//Counts in the file are checked against the bytes left, using the smallest size one item can
//have, so a huge count can not make the loader allocate or loop far beyond the file.
static bool CountFitsInBuffer(cBinaryBuffer* apBuffer, int alCount, size_t alMinItemSize)
{
    if(alCount < 0)
    {
        return false;
    }
    size_t lBytesLeft = apBuffer->GetPos() < apBuffer->GetSize() ? apBuffer->GetSize() - apBuffer->GetPos() : 0;
    return (size_t)alCount <= lBytesLeft / alMinItemSize;
}

//Smallest sizes in the file: a string is at least its 0 byte, a matrix 16 floats.
static const size_t kMinVtxBonePairSize = 4 + 4 + 4;
static const size_t kMinColliderSize = 2 + 16 * 4 + 3 * 4 + 1;
static const size_t kMinAnimationSize = 1 + 4 + 4;
static const size_t kMinTrackSize = 1 + 2 + 4;
static const size_t kMinKeyFrameSize = 4 + 3 * 4 + 4 * 4;
static const size_t kMinNodeSize = 1 + 16 * 4 + 4 + 4;
static const size_t kMinBoneSize = 1 + 1 + 16 * 4 + 4;

//Bones and nodes are read recursively. Real skeletons are a few dozen levels deep; a deeper
//chain would only come from a crafted file and could run out of stack.
static const int kMaxHierarchyDepth = 256;

//Longest animation accepted, in seconds (an hour).
static const float kMaxAnimationLength = 3600.0f;

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// CONSTRUCTORS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

cMeshLoaderMSH::cMeshLoaderMSH(iLowLevelGraphics *apLowLevelGraphics) : iMeshLoader(apLowLevelGraphics)
{
    AddSupportedExtension("msh");
    AddSupportedExtension("anm");
}

//-----------------------------------------------------------------------

cMeshLoaderMSH::~cMeshLoaderMSH()
{
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PUBLIC METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

cWorld *cMeshLoaderMSH::LoadWorld(const tWString& asFile, cScene* apScene, tWorldLoadFlag aFlags)
{
    return NULL;    //Not used!
}

//-----------------------------------------------------------------------

cMesh *cMeshLoaderMSH::LoadMesh(const tWString& asFile, tMeshLoadFlag aFlags)
{
    if(gbLogMSHLoad)
    {
        Log("------ Loading ---------\n");
    }
    /////////////////////////////////////////////////
    // Load file
    cBinaryBuffer binBuff(asFile);
    if(binBuff.Load() == false)
    {
        Error("Could not load file '%s' in MSH loader.\n", cString::To8Char(asFile).c_str());
        return NULL;
    }

    /////////////////////////////////////////////////
    // Header
    int lMagicNum = binBuff.GetInt32();
    int lVersion = binBuff.GetInt32();

    //Check magic number
    if(lMagicNum != MSH_FORMAT_MAGIC_NUMBER)
    {
        Error("File '%s' does not have right MSH magic number! Invalid header!\n", cString::To8Char(asFile).c_str());
        return NULL;
    }

    //Check so file has he right version
    if(lVersion != MSH_FORMAT_VERSION)
    {
        Error("File '%s' does not have right MSH version!\n", cString::To8Char(asFile).c_str());
        return NULL;
    }

    /////////////////////////////////////////////////
    // General properties
    int lSubMeshNum = binBuff.GetInt32();
    int lAnimationNum = binBuff.GetInt32();
    bool bSkeleton = binBuff.GetBool();
    if(binBuff.GetReadPastEnd())
    {
        Error("File '%s' is truncated! Invalid MSH file!\n", cString::To8Char(asFile).c_str());
        return NULL;
    }

    if(gbLogMSHLoad)
    {
        Log("General: %d %d %d\n", lSubMeshNum, lAnimationNum, bSkeleton);
    }

    // Create the mesh
    tString sMeshName = cString::GetFileName(cString::To8Char(asFile));
    cMesh* pMesh = hplNew( cMesh, (sMeshName, asFile, mpMaterialManager, mpAnimationManager) );

    ////////////////////////////
    // Skeleton
    if(bSkeleton)
    {
        cSkeleton* pSkeleton = hplNew( cSkeleton, () );

        int lRootChildNum = binBuff.GetInt32();
        bool bBonesOk = CountFitsInBuffer(&binBuff, lRootChildNum, kMinBoneSize);
        for(int i = 0; bBonesOk && i < lRootChildNum; ++i)
        {
            bBonesOk = GetBoneFromBuffer(pSkeleton->GetRootBone(), &binBuff, 0);
        }
        if(bBonesOk == false)
        {
            Error("File '%s' has an invalid skeleton! Invalid MSH file!\n", cString::To8Char(asFile).c_str());
            hplDelete(pSkeleton);
            hplDelete(pMesh);
            return NULL;
        }

        pMesh->SetSkeleton(pSkeleton);
    }

    ////////////////////////////
    // Nodes
    {
        cNode3D *pRootNode = pMesh->GetRootNode();

        int lRootChildNum = binBuff.GetInt32();
        if(gbLogMSHLoad)
        {
            Log("Nodes num: %d\n", lRootChildNum);
        }

        bool bNodesOk = CountFitsInBuffer(&binBuff, lRootChildNum, kMinNodeSize);
        for(int i = 0; bNodesOk && i < lRootChildNum; ++i)
        {
            bNodesOk = GetNodeFromBuffer(pRootNode, pMesh, &binBuff, 0);
        }
        if(bNodesOk == false)
        {
            Error("File '%s' has an invalid node tree! Invalid MSH file!\n", cString::To8Char(asFile).c_str());
            hplDelete(pMesh);
            return NULL;
        }
    }

    /////////////////////////////////////////////////
    // Sub Meshes
    for(int sub = 0; sub < lSubMeshNum; ++sub)
    {

        /////////////////////////
        // General Data
        tString sName, sMaterial;
        binBuff.GetString(&sName);
        binBuff.GetString(&sMaterial);

        cMatrixf mtxTransform;
        cVector3f vModelScale;
        binBuff.GetMatrixf(&mtxTransform);
        binBuff.GetVector3f(&vModelScale);
        bool bCollideShape = binBuff.GetBool();

        //Create sub mesh and set up data
        cSubMesh *pSubMesh = pMesh->CreateSubMesh(sName);

        pSubMesh->SetLocalTransform(mtxTransform);
        pSubMesh->SetModelScale(vModelScale);
        pSubMesh->SetIsCollideShape(bCollideShape);

        //////////////////
        //Set material
        pSubMesh->SetMaterialName(sMaterial);
        if(sMaterial != "")
        {
            //Use fast load material if set.
            if(    mpMeshManager->GetUseFastloadMaterial() &&    mpMeshManager->GetFastloadMaterial() != "")
            {
                sMaterial = mpMeshManager->GetFastloadMaterial();
            }

            cMaterial *pMaterial = mpMaterialManager->CreateMaterial(sMaterial);
            pSubMesh->SetMaterial(pMaterial);
        }

        if(gbLogMSHLoad)
        {
            Log("Submesh %d: '%s' '%s'\n", sub, sName.c_str(), sMaterial.c_str());
        }

        ////////////////////
        // Colliders
        {
            int lColliderNum = binBuff.GetInt32();
            if(CountFitsInBuffer(&binBuff, lColliderNum, kMinColliderSize) == false)
            {
                Error("Sub mesh '%s' in '%s' has an invalid collider count %d! Invalid MSH file!\n",
                      sName.c_str(), cString::To8Char(asFile).c_str(), lColliderNum);
                hplDelete(pMesh);
                return NULL;
            }

            if(gbLogMSHLoad)
            {
                Log(" Colliders: %d\n", lColliderNum);
            }

            for(int i = 0; i < lColliderNum; ++i)
            {
                eCollideShapeType type = (eCollideShapeType)binBuff.GetShort16();

                //Only these shapes can be made from a mesh collider; any other type gives no shape
                //and the physics body is then created from NULL.
                if(type != eCollideShapeType_Box && type != eCollideShapeType_Sphere &&
                   type != eCollideShapeType_Cylinder && type != eCollideShapeType_Capsule)
                {
                    Error("Collider %d of sub mesh '%s' in '%s' has unknown shape type %d! Invalid MSH file!\n",
                          i, sName.c_str(), cString::To8Char(asFile).c_str(), (int)type);
                    hplDelete(pMesh);
                    return NULL;
                }

                cMeshCollider *pCollider = pSubMesh->CreateCollider(type);
                binBuff.GetMatrixf(&pCollider->m_mtxOffset);
                binBuff.GetVector3f(&pCollider->mvSize);
                pCollider->mbCharCollider = binBuff.GetBool();

                if(gbLogMSHLoad) Log("  Collider%d: %d %s %s %d\n", i,    type, pCollider->m_mtxOffset.ToString().c_str(),
                                         pCollider->mvSize.ToString().c_str(), pCollider->mbCharCollider);
            }
        }

        ////////////////////
        // Vertex Bone Pairs
        {
            int lVtxBonePairNum = binBuff.GetInt32();
            if(CountFitsInBuffer(&binBuff, lVtxBonePairNum, kMinVtxBonePairSize) == false)
            {
                Error("Sub mesh '%s' in '%s' has an invalid vertex bone pair count %d! Invalid MSH file!\n",
                      sName.c_str(), cString::To8Char(asFile).c_str(), lVtxBonePairNum);
                hplDelete(pMesh);
                return NULL;
            }
            pSubMesh->ResizeVertexBonePairs(lVtxBonePairNum);

            if(gbLogMSHLoad)
            {
                Log(" VertexBonePairs: %d\n", pSubMesh->GetVertexBonePairNum(), lVtxBonePairNum);
            }

            for(int i = 0; i < pSubMesh->GetVertexBonePairNum(); ++i)
            {
                cVertexBonePair& vtxBonePair = pSubMesh->GetVertexBonePair(i);
                vtxBonePair.vtxIdx = binBuff.GetInt32();
                vtxBonePair.boneIdx = binBuff.GetInt32();
                vtxBonePair.weight = binBuff.GetFloat32();
            }
        }


        ////////////////////
        // Vertex data
        iVertexBuffer* pVtxBuff = mpLowLevelGraphics->CreateVertexBuffer(    eVertexBufferType_Hardware, eVertexBufferDrawType_Tri,
                                  eVertexBufferUsageType_Static, 0, 0);
        int lVtxNum = 0;
        {
            lVtxNum = binBuff.GetInt32();
            int lVtxTypeNum = binBuff.GetInt32();

            if(gbLogMSHLoad)
            {
                Log(" VertexBuffers num: %d typenum: %d\n", lVtxNum, lVtxTypeNum);
            }

            //A negative count would be a huge size once the arrays are resized
            if(lVtxNum < 0)
            {
                Error("Sub mesh '%s' in '%s' has a negative vertex count %d! Invalid MSH file!\n",
                      sName.c_str(), cString::To8Char(asFile).c_str(), lVtxNum);
                hplDelete(pVtxBuff);
                hplDelete(pMesh);
                return NULL;
            }

            //Some exporters write sub meshes without geometry (empty nodes). Vanilla loads
            //them the same way and they draw nothing, so this is a note, not an error.
            if(lVtxNum == 0)
            {
                Log("  Sub mesh '%s' in '%s' has no vertices, it draws nothing\n",
                    sName.c_str(), cString::GetFileName(cString::To8Char(asFile)).c_str());
            }

            ////////////////////
            // Get vertex arrays
            for(int i = 0; i < lVtxTypeNum; ++i)
            {
                //Get the settings
                eVertexBufferElement arrayType = (eVertexBufferElement)binBuff.GetShort16();
                eVertexBufferElementFormat elementFormat = (eVertexBufferElementFormat)binBuff.GetShort16();
                int lProgramVarIndex = binBuff.GetInt32();
                int lElementNum = binBuff.GetInt32();

                if(gbLogMSHLoad)
                {
                    Log("   Vtx %d: %d %d %d\n", i, arrayType, lProgramVarIndex, lElementNum);
                }

                //The type indexes fixed size tables in the vertex buffer and the format sets the size
                //of the data that follows, so with an unknown value the rest of the file can not be read.
                if((int)arrayType < 0 || (int)arrayType >= eVertexBufferElement_LastEnum ||
                   (int)elementFormat < 0 || (int)elementFormat >= eVertexBufferElementFormat_LastEnum)
                {
                    Error("Vertex array %d in '%s' has unknown type %d or format %d! Invalid MSH file!\n",
                          i, cString::To8Char(asFile).c_str(), (int)arrayType, (int)elementFormat);
                    hplDelete(pVtxBuff);
                    hplDelete(pMesh);
                    return NULL;
                }

                //A repeated type is not created again, so its data would go into the first array,
                //which can have another format or element count than this entry says (heap overflow).
                if(pVtxBuff->GetElementFormat(arrayType) != eVertexBufferElementFormat_LastEnum)
                {
                    Error("Vertex array %d in '%s' repeats type %d! Invalid MSH file!\n",
                          i, cString::To8Char(asFile).c_str(), (int)arrayType);
                    hplDelete(pVtxBuff);
                    hplDelete(pMesh);
                    return NULL;
                }

                //A vertex attribute has 1 to 4 components (an empty sub mesh may say 0). A larger count
                //wraps the array sizes and the vertex stride, so the buffers end up smaller than the data.
                if(lElementNum < 0 || lElementNum > 4 || (lVtxNum > 0 && lElementNum == 0))
                {
                    Error("Vertex array %d in '%s' has %d components per vertex! Invalid MSH file!\n",
                          i, cString::To8Char(asFile).c_str(), lElementNum);
                    hplDelete(pVtxBuff);
                    hplDelete(pMesh);
                    return NULL;
                }

                //These arrays are read with a fixed layout elsewhere (static object combining, decals,
                //glNormalPointer), so they must have the layout the engine itself writes.
                if(lVtxNum > 0)
                {
                    int lExpectedNum = 0;
                    switch(arrayType)
                    {
                    case eVertexBufferElement_Position:         lExpectedNum = 4; break;
                    case eVertexBufferElement_Normal:           lExpectedNum = 3; break;
                    case eVertexBufferElement_Color0:           lExpectedNum = 4; break;
                    case eVertexBufferElement_Color1:           lExpectedNum = 3; break;
                    case eVertexBufferElement_Texture0:         lExpectedNum = 3; break;
                    case eVertexBufferElement_Texture1Tangent:  lExpectedNum = 4; break;
                    default: break;
                    }
                    if(lExpectedNum > 0 && (elementFormat != eVertexBufferElementFormat_Float || lElementNum != lExpectedNum))
                    {
                        Error("Vertex array %d in '%s' (type %d) must be %d floats per vertex, not %d of format %d! Invalid MSH file!\n",
                              i, cString::To8Char(asFile).c_str(), (int)arrayType, lExpectedNum, lElementNum, (int)elementFormat);
                        hplDelete(pVtxBuff);
                        hplDelete(pMesh);
                        return NULL;
                    }
                }

                //The data must be in the file. Checked by division so that nothing can wrap.
                {
                    size_t lFormatSize = elementFormat == eVertexBufferElementFormat_Byte ? 1 : 4;
                    size_t lBytesLeft = binBuff.GetPos() < binBuff.GetSize() ? binBuff.GetSize() - binBuff.GetPos() : 0;
                    if(lElementNum > 0 && (size_t)lVtxNum > lBytesLeft / lFormatSize / (size_t)lElementNum)
                    {
                        Error("Vertex array %d in '%s' needs more data than the file has! Invalid MSH file!\n",
                              i, cString::To8Char(asFile).c_str());
                        hplDelete(pVtxBuff);
                        hplDelete(pMesh);
                        return NULL;
                    }
                }

                //Create the array
                pVtxBuff->CreateElementArray(arrayType, elementFormat, lElementNum, lProgramVarIndex);
                pVtxBuff->ResizeArray(arrayType, lVtxNum * lElementNum);

                //Get and fill the array data
                void *pData = GetVertexBufferWithFormat(pVtxBuff, arrayType, elementFormat);
                size_t lDataCount = (size_t)(lVtxNum * lElementNum);
                if(lDataCount == 0)
                {
                    //Empty sub mesh (no vertices): nothing to read, noted once above
                }
                else if(pData == NULL)
                {
                    Error("Vertex array for element %d is empty or invalid while loading '%s' - skipping data read\n",
                          arrayType, cString::To8Char(asFile).c_str());

                    if(lDataCount > 0)
                    {
                        switch(elementFormat)
                        {
                        case eVertexBufferElementFormat_Float:
                        {
                            tFloatVec vTmp(lDataCount);
                            binBuff.GetFloat32Array(&vTmp[0], (int)lDataCount);
                            break;
                        }
                        case eVertexBufferElementFormat_Int:
                        {
                            tIntVec vTmp(lDataCount);
                            binBuff.GetInt32Array(&vTmp[0], (int)lDataCount);
                            break;
                        }
                        case eVertexBufferElementFormat_Byte:
                        {
                            tByteVec vTmp(lDataCount);
                            binBuff.GetCharArray((char*)&vTmp[0], (int)lDataCount);
                            break;
                        }
                        default:
                            break;
                        }
                    }
                }
                else
                {
                    GetBinaryBufferDataWithFormat(&binBuff, pData, lDataCount, elementFormat);
                }
            }

            //Code that uses the mesh (one sided check, collision, decals, combining) reads the positions
            //without checking, so a sub mesh with vertices must have them (4 floats, checked above).
            if(lVtxNum > 0 && pVtxBuff->GetFloatArray(eVertexBufferElement_Position) == NULL)
            {
                Error("Sub mesh '%s' in '%s' has vertices but no position array! Invalid MSH file!\n",
                      sName.c_str(), cString::To8Char(asFile).c_str());
                hplDelete(pVtxBuff);
                hplDelete(pMesh);
                return NULL;
            }
        }

        ////////////////////
        //Get Indices
        {
            int lIdxNum =  binBuff.GetInt32();

            if(gbLogMSHLoad)
            {
                Log("Indices: %d\n", lIdxNum);
            }

            //The count must fit in the file. Checked by division so that nothing can wrap.
            size_t lBytesLeft = binBuff.GetPos() < binBuff.GetSize() ? binBuff.GetSize() - binBuff.GetPos() : 0;
            //The loader builds triangle lists, and the code that reads them takes 3 indices at a time.
            if(lIdxNum < 0 || lIdxNum % 3 != 0 || (size_t)lIdxNum > lBytesLeft / 4)
            {
                Error("Sub mesh '%s' in '%s' has an invalid index count %d! Invalid MSH file!\n",
                      sName.c_str(), cString::To8Char(asFile).c_str(), lIdxNum);
                hplDelete(pVtxBuff);
                hplDelete(pMesh);
                return NULL;
            }

            pVtxBuff->ResizeIndices(lIdxNum);
            if(lIdxNum > 0)
            {
                unsigned int *pIndices = pVtxBuff->GetIndices();
                if(pIndices)
                {
                    binBuff.GetInt32Array((int*)pIndices, lIdxNum);

                    //Every index must name a vertex of this sub mesh: collision, shadows, decals and
                    //the one sided check read the vertex arrays through the indices.
                    for(int lIdx = 0; lIdx < lIdxNum; ++lIdx)
                    {
                        if(pIndices[lIdx] >= (unsigned int)lVtxNum)
                        {
                            Error("Index %d of sub mesh '%s' in '%s' is %u, but there are %d vertices! Invalid MSH file!\n",
                                  lIdx, sName.c_str(), cString::To8Char(asFile).c_str(), pIndices[lIdx], lVtxNum);
                            hplDelete(pVtxBuff);
                            hplDelete(pMesh);
                            return NULL;
                        }
                    }
                }
            }
        }


        ///////////////////
        //A truncated file gives zeros from here on, do not build buffers from them
        if(binBuff.GetReadPastEnd())
        {
            Error("File '%s' is truncated! Invalid MSH file!\n", cString::To8Char(asFile).c_str());
            hplDelete(pVtxBuff);
            hplDelete(pMesh);
            return NULL;
        }

        ///////////////////
        //Compile vertex buffer and set to submesh
        pVtxBuff->Compile(0);

        pSubMesh->SetVertexBuffer(pVtxBuff);
        pSubMesh->Compile();
    }

    ////////////////////////////
    // Compile Mesh
    pMesh->CompileBonesAndSubMeshes();


    ////////////////////////////
    // Animations
    {
        int lAnimationNum = binBuff.GetInt32();
        if(gbLogMSHLoad)
        {
            Log(" Animation num: %d\n", lAnimationNum);
        }

        if(CountFitsInBuffer(&binBuff, lAnimationNum, kMinAnimationSize) == false)
        {
            Error("File '%s' has an invalid animation count %d! Invalid MSH file!\n", cString::To8Char(asFile).c_str(), lAnimationNum);
            hplDelete(pMesh);
            return NULL;
        }

        for(int i = 0; i < lAnimationNum; ++i)
        {
            cAnimation *pAnim = GetAnimation(&binBuff, asFile);
            if(pAnim == NULL)
            {
                Error("Could not load animation %d in '%s'! Invalid MSH file!\n", i, cString::To8Char(asFile).c_str());
                hplDelete(pMesh);
                return NULL;
            }
            pMesh->AddAnimation(pAnim);
        }
    }

    if(binBuff.GetReadPastEnd())
    {
        Error("File '%s' is truncated! Invalid MSH file!\n", cString::To8Char(asFile).c_str());
        hplDelete(pMesh);
        return NULL;
    }

    return pMesh;
}

//-----------------------------------------------------------------------

//Writes to a temporary file first and swaps it in, so a crash or a full disk while
//saving leaves the old file or no file, never half of one (which would load as a
//broken mesh until the .dae changes).
static bool SaveBufferSafely(cBinaryBuffer &aBuffer, const tWString& asFile)
{
    tWString sTempFile = asFile + _W(".tmp");
    if(aBuffer.Save(sTempFile) == false)
    {
        cPlatform::RemoveFile(sTempFile);
        return false;
    }

    cPlatform::RemoveFile(asFile);
#ifdef _WIN32
    bool bMoved = _wrename(sTempFile.c_str(), asFile.c_str()) == 0;
#else
    bool bMoved = rename(cString::To8Char(sTempFile).c_str(), cString::To8Char(asFile).c_str()) == 0;
#endif
    if(bMoved == false)
    {
        cPlatform::RemoveFile(sTempFile);
    }
    return bMoved;
}

//-----------------------------------------------------------------------

bool cMeshLoaderMSH::SaveMesh(cMesh* apMesh, const tWString& asFile)
{
    cBinaryBuffer binBuff(asFile);

    if(gbLogMSHLoad)
    {
        Log("------ Saving ---------\n");
    }

    ////////////////////////////////////////
    // Header
    binBuff.AddInt32(MSH_FORMAT_MAGIC_NUMBER);
    binBuff.AddInt32(MSH_FORMAT_VERSION);

    ////////////////////////////////////////
    // General Data
    binBuff.AddInt32(apMesh->GetSubMeshNum());
    binBuff.AddInt32(apMesh->GetAnimationNum());
    binBuff.AddBool(apMesh->GetSkeleton() != NULL); //TODO: Check for skeleton!

    ////////////////////////////
    // Skeleton
    if(apMesh->GetSkeleton() != NULL)
    {
        cBone *pRootBone = apMesh->GetSkeleton()->GetRootBone();
        binBuff.AddInt32((int)pRootBone->GetChildList()->size());

        //Iterate bones
        cBoneIterator boneIt = pRootBone->GetChildIterator();
        while(boneIt.HasNext())
        {
            AddBoneToBuffer(boneIt.Next(), &binBuff, 0);
        }
    }

    ////////////////////////////
    // Nodes
    {
        cNode3D *pRootNode = apMesh->GetRootNode();
        binBuff.AddInt32((int)pRootNode->GetChildList()->size());

        if(gbLogMSHLoad)
        {
            Log("Nodes num: %d\n", pRootNode->GetChildList()->size());
        }

        //Iterate child nodes
        cNode3DIterator nodeIt = pRootNode->GetChildIterator();
        while(nodeIt.HasNext())
        {
            AddNodeToBuffer(nodeIt.Next(), &binBuff, 0);
        }
    }

    ////////////////////////////////////////
    // Sub Meshes
    for(int sub = 0; sub < apMesh->GetSubMeshNum(); sub++)
    {
        cSubMesh* pSubMesh = apMesh->GetSubMesh(sub);
        iVertexBuffer *pVtxBuff = pSubMesh->GetVertexBuffer();

        ////////////////////////////
        //Add variables
        binBuff.AddString(pSubMesh->GetName());

        binBuff.AddString(pSubMesh->GetMaterialName());
        binBuff.AddMatrixf(pSubMesh->GetLocalTransform());
        binBuff.AddVector3f(pSubMesh->GetModelScale());
        binBuff.AddBool(pSubMesh->IsCollideShape());


        if(gbLogMSHLoad)
        {
            Log("Submesh %d: '%s' '%s'\n", sub, pSubMesh->GetName().c_str(), pSubMesh->GetMaterialName().c_str());
        }

        ////////////////////
        // Colliders
        {
            binBuff.AddInt32(pSubMesh->GetColliderNum());

            if(gbLogMSHLoad)
            {
                Log(" Colliders: %d\n", pSubMesh->GetColliderNum());
            }

            for(int i = 0; i < pSubMesh->GetColliderNum(); ++i)
            {
                cMeshCollider *pCollider = pSubMesh->GetCollider(i);

                binBuff.AddShort16(pCollider->mType);
                binBuff.AddMatrixf(pCollider->m_mtxOffset);
                binBuff.AddVector3f(pCollider->mvSize);
                binBuff.AddBool(pCollider->mbCharCollider);

                if(gbLogMSHLoad) Log("  Collider%d: %d %s %s %d\n", i, pCollider->mType, pCollider->m_mtxOffset.ToString().c_str(),
                                         pCollider->mvSize.ToString().c_str(), pCollider->mbCharCollider);
            }
        }

        ////////////////////
        // Vertex Bone Pairs
        {
            if(gbLogMSHLoad)
            {
                Log(" VertexBonePairs: %d\n", pSubMesh->GetVertexBonePairNum());
            }

            binBuff.AddInt32(pSubMesh->GetVertexBonePairNum());

            for(int i = 0; i < pSubMesh->GetVertexBonePairNum(); ++i)
            {
                cVertexBonePair& vtxBonePair = pSubMesh->GetVertexBonePair(i);
                binBuff.AddInt32(vtxBonePair.vtxIdx);
                binBuff.AddInt32(vtxBonePair.boneIdx);
                binBuff.AddFloat32(vtxBonePair.weight);
            }
        }

        ////////////////////////////
        //Add Vertices
        {
            int lVtxNum =  pVtxBuff->GetVertexNum();
            binBuff.AddInt32(lVtxNum);

            //////////////////////////////
            // Calculate the number of vertex buffer types
            int lVtxTypeNum =  0;
            for(int i = 0; i < eVertexBufferElement_LastEnum; i++)
            {
                if(pVtxBuff->GetElementNum((eVertexBufferElement)i) > 0)
                {
                    ++lVtxTypeNum;
                }
            }
            binBuff.AddInt32(lVtxTypeNum);

            if(gbLogMSHLoad)
            {
                Log(" VertexBuffers num: %d typenum: %d\n", lVtxNum, lVtxTypeNum);
            }

            //////////////////////////////
            // Iterate the Vertices
            for(int i = 0; i < eVertexBufferElement_LastEnum; i++)
            {
                eVertexBufferElement arrayType = (eVertexBufferElement)i;

                if(pVtxBuff->GetElementNum(arrayType) <= 0)
                {
                    continue;
                }

                int lElementNum = pVtxBuff->GetElementNum(arrayType);
                eVertexBufferElementFormat elementFormat = pVtxBuff->GetElementFormat(arrayType);

                binBuff.AddShort16(arrayType);
                binBuff.AddShort16(elementFormat);
                binBuff.AddInt32(pVtxBuff->GetElementProgramVarIndex(arrayType));
                binBuff.AddInt32(lElementNum);

                if(gbLogMSHLoad)
                {
                    Log("  Vtx %d: %d %d %d\n", i, arrayType, pVtxBuff->GetElementProgramVarIndex(arrayType), lElementNum);
                }

                void *pData = GetVertexBufferWithFormat(pVtxBuff, arrayType, elementFormat);
                AddBinaryBufferDataWithFormat(&binBuff, pData, (size_t)(lVtxNum * lElementNum), elementFormat);
            }
        }

        ////////////////////////////
        //Add Indices
        {
            int lIdxNum =  pVtxBuff->GetIndexNum();

            if(gbLogMSHLoad)
            {
                Log("Indices: %d\n", lIdxNum);
            }

            binBuff.AddInt32(lIdxNum);
            binBuff.AddInt32Array((int*)pVtxBuff->GetIndices(), lIdxNum);
        }
    }


    ////////////////////////////
    // Animations
    {
        binBuff.AddInt32(apMesh->GetAnimationNum());
        if(gbLogMSHLoad)
        {
            Log(" Animation num: %d\n", apMesh->GetAnimationNum());
        }

        for(int i = 0; i < apMesh->GetAnimationNum(); ++i)
        {
            AddAnimation(apMesh->GetAnimation(i), &binBuff);
        }
    }

    ////////////////////////////
    // Save data
    bool bRet = SaveBufferSafely(binBuff, asFile);
    if(bRet == false)
    {
        Error("Couldn't save mesh to '%s'\n", cString::To8Char(asFile).c_str());
    }

    return bRet;
}

//-----------------------------------------------------------------------

cAnimation *cMeshLoaderMSH::LoadAnimation(const tWString& asFile)
{
    if(gbLogMSHLoad)
    {
        Log("------ Loading Anim ---------\n");
    }
    /////////////////////////////////////////////////
    // Load file
    cBinaryBuffer binBuff(asFile);
    if(binBuff.Load() == false)
    {
        Error("Could not load file '%s' in MSH loader.\n", cString::To8Char(asFile).c_str());
        return NULL;
    }

    /////////////////////////////////////////////////
    // Header
    int lMagicNum = binBuff.GetInt32();
    int lVersion = binBuff.GetInt32();

    //Check magic number
    if(lMagicNum != MSH_FORMAT_MAGIC_NUMBER)
    {
        Error("File '%s' does not have right MSH magic number! Invalid header!\n", cString::To8Char(asFile).c_str());
        return NULL;
    }

    //Check so file has he right version
    if(lVersion != MSH_FORMAT_VERSION)
    {
        Warning("File '%s' does not have right MSH version!\n", cString::To8Char(asFile).c_str());
        return NULL;
    }

    /////////////////////////////////////////////////
    // Animation
    cAnimation *pAnimation = GetAnimation(&binBuff, asFile);

    if(binBuff.GetReadPastEnd())
    {
        Error("File '%s' is truncated! Invalid animation file!\n", cString::To8Char(asFile).c_str());
        if(pAnimation)
        {
            hplDelete(pAnimation);
        }
        return NULL;
    }

    return pAnimation;
}

//-----------------------------------------------------------------------

bool cMeshLoaderMSH::SaveAnimation(cAnimation* apAnimation, const tWString& asFile)
{
    cBinaryBuffer binBuff(asFile);

    if(gbLogMSHLoad)
    {
        Log("------ Saving ---------\n");
    }

    ////////////////////////////////////////
    // Header
    binBuff.AddInt32(MSH_FORMAT_MAGIC_NUMBER);
    binBuff.AddInt32(MSH_FORMAT_VERSION);

    ////////////////////////////////////////
    // Animation
    AddAnimation(apAnimation, &binBuff);

    ////////////////////////////
    // Save data
    bool bRet = SaveBufferSafely(binBuff, asFile);
    if(bRet == false)
    {
        Error("Couldn't save animation to '%s'\n", cString::To8Char(asFile).c_str());
    }

    return bRet;
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PRIVATE METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

void cMeshLoaderMSH::AddAnimation(cAnimation *apAnimation, cBinaryBuffer* apBuffer)
{
    ////////////////////////
    // General properties
    apBuffer->AddString(apAnimation->GetName());
    apBuffer->AddFloat32(apAnimation->GetLength());
    apBuffer->AddInt32(apAnimation->GetTrackNum());

    if(gbLogMSHLoad)
    {
        Log(" Animation %s: %f %d\n", apAnimation->GetName().c_str(), apAnimation->GetLength(), apAnimation->GetTrackNum());
    }

    ////////////////////////
    // Tracks
    for(int track = 0; track < apAnimation->GetTrackNum(); ++track)
    {
        cAnimationTrack *pTrack = apAnimation->GetTrack(track);

        /////////////////////////
        // General Properties
        apBuffer->AddString(pTrack->GetName());
        apBuffer->AddShort16(pTrack->GetTransformFlags());
        apBuffer->AddInt32(pTrack->GetKeyFrameNum());

        if(gbLogMSHLoad)
        {
            Log("  Track %d %s: %d %d\n", track, pTrack->GetName().c_str(), pTrack->GetTransformFlags(), pTrack->GetKeyFrameNum());
        }

        /////////////////////////
        // Key Frames
        for(int frame = 0; frame < pTrack->GetKeyFrameNum(); ++frame)
        {
            cKeyFrame *pFrame = pTrack->GetKeyFrame(frame);

            //if(gbLogMSHLoad) Log("   Frame%d (%s) (%s, %f) %f\n",    frame, pFrame->trans.ToString().c_str(),
            //                                                        pFrame->rotation.v.ToString().c_str(), pFrame->rotation.w, pFrame->time);

            apBuffer->AddFloat32(pFrame->time);
            apBuffer->AddVector3f(pFrame->trans);
            apBuffer->AddQuaternion(pFrame->rotation);
        }
    }
}

//-----------------------------------------------------------------------

cAnimation *cMeshLoaderMSH::GetAnimation(cBinaryBuffer* apBuffer, const tWString &asFullPath)
{
    /////////////////////////
    // General Properties
    tString sAnimName;
    apBuffer->GetString(&sAnimName);
    float fLength = apBuffer->GetFloat32();
    int lTrackNum = apBuffer->GetInt32();

    //Skeleton bounds are sampled every 0.01 s or more over the whole length, so an endless or
    //huge length would hang the game. Real animations are seconds long.
    if((fLength >= 0 && fLength <= kMaxAnimationLength) == false)
    {
        Error("Animation '%s' in '%s' has an invalid length %f!\n", sAnimName.c_str(), cString::To8Char(asFullPath).c_str(), fLength);
        return NULL;
    }

    if(CountFitsInBuffer(apBuffer, lTrackNum, kMinTrackSize) == false)
    {
        Error("Animation '%s' in '%s' has an invalid track count %d!\n", sAnimName.c_str(), cString::To8Char(asFullPath).c_str(), lTrackNum);
        return NULL;
    }

    cAnimation *pAnimation = hplNew(cAnimation, (cString::To8Char(asFullPath), asFullPath, cString::GetFileName(cString::To8Char(asFullPath))));
    pAnimation->SetLength(fLength);

    if(gbLogMSHLoad)
    {
        Log(" Animation %s: %f %d\n", pAnimation->GetName().c_str(), pAnimation->GetLength(), lTrackNum);
    }

    ////////////////////////
    // Tracks
    pAnimation->ReserveTrackNum(lTrackNum);
    for(int track = 0; track < lTrackNum; ++track)
    {
        /////////////////////////
        // General Properties
        tString sTrackName;
        apBuffer->GetString(&sTrackName);
        tAnimTransformFlag transFlag = apBuffer->GetShort16();
        int lFrameNum = apBuffer->GetInt32();

        if(CountFitsInBuffer(apBuffer, lFrameNum, kMinKeyFrameSize) == false)
        {
            Error("Track '%s' in '%s' has an invalid key frame count %d!\n", sTrackName.c_str(), cString::To8Char(asFullPath).c_str(), lFrameNum);
            hplDelete(pAnimation);
            return NULL;
        }

        cAnimationTrack *pTrack = pAnimation->CreateTrack(sTrackName, transFlag);

        if(gbLogMSHLoad)
        {
            Log("  Track %d %s: %d %d\n", track, pTrack->GetName().c_str(), pTrack->GetTransformFlags(), lFrameNum);
        }

        /////////////////////////
        // Key Frames
        float fPrevTime = 0;
        for(int frame = 0; frame < lFrameNum; ++frame)
        {
            //The engine saves key frames in time order. Out of order (or NaN) times would make every
            //insert search the whole track, which a crafted file could use to hang the game.
            float fTime = apBuffer->GetFloat32();
            if(frame > 0 && (fTime >= fPrevTime) == false)
            {
                Error("Track '%s' in '%s' has key frames out of time order!\n", sTrackName.c_str(), cString::To8Char(asFullPath).c_str());
                hplDelete(pAnimation);
                return NULL;
            }
            fPrevTime = fTime;

            cKeyFrame *pFrame = pTrack->CreateKeyFrame(fTime);

            apBuffer->GetVector3f(&pFrame->trans);
            apBuffer->GetQuaternion(&pFrame->rotation);

            //if(gbLogMSHLoad) Log("   Frame%d (%s) (%s, %f) %f\n",    frame, pFrame->trans.ToString().c_str(),
            //                                                        pFrame->rotation.v.ToString().c_str(), pFrame->rotation.w, pFrame->time);

        }
    }

    return pAnimation;
}

//-----------------------------------------------------------------------

static tString gsLevelTemp = "";
const char *GetLevelSpaces(int alLevel)
{
    gsLevelTemp = "";
    for(int i = 0; i < alLevel; ++i)
    {
        gsLevelTemp += " ";
    }
    return gsLevelTemp.c_str();
}

//-----------------------------------------------------------------------

void cMeshLoaderMSH::AddNodeToBuffer(cNode3D *apNode, cBinaryBuffer* apBuffer, int alLevel)
{
    apBuffer->AddString(apNode->GetName());
    apBuffer->AddMatrixf(apNode->GetLocalMatrix());
    apBuffer->AddInt32(apNode->GetCustomFlags());

    apBuffer->AddInt32((int)apNode->GetChildList()->size());

    if(gbLogMSHLoad) Log("%s Node '%s' %d %d (%s)\n",    GetLevelSpaces(alLevel), apNode->GetName().c_str(), apNode->GetCustomFlags(),
                             apNode->GetChildList()->size(), apNode->GetLocalMatrix().ToString().c_str());

    cNode3DIterator nodeIt = apNode->GetChildIterator();
    while(nodeIt.HasNext())
    {
        AddNodeToBuffer(nodeIt.Next(), apBuffer, alLevel + 1);
    }
}

//-----------------------------------------------------------------------

bool cMeshLoaderMSH::GetNodeFromBuffer(cNode3D *apParentNode, cMesh *apMesh, cBinaryBuffer* apBuffer, int alLevel)
{
    if(alLevel >= kMaxHierarchyDepth)
    {
        return false;
    }

    ///////////////////////////////
    // Get properties
    tString sName;
    cMatrixf mtxTransform;

    apBuffer->GetString(&sName);
    apBuffer->GetMatrixf(&mtxTransform);
    int lCustomFlags = apBuffer->GetInt32();
    int lChildNum = apBuffer->GetInt32();
    if(apBuffer->GetReadPastEnd() || CountFitsInBuffer(apBuffer, lChildNum, kMinNodeSize) == false)
    {
        return false;
    }

    ///////////////////////////////
    // Create node
    cNode3D *pNode = apParentNode->CreateChild(sName);
    apMesh->AddNode(pNode);
    pNode->SetMatrix(mtxTransform);
    pNode->SetCustomFlags(lCustomFlags);

    if(gbLogMSHLoad) Log("%s Node '%s' %d %d (%s)\n",    GetLevelSpaces(alLevel), pNode->GetName().c_str(), pNode->GetCustomFlags(),
                             lChildNum, pNode->GetLocalMatrix().ToString().c_str());

    ///////////////////////////////
    // Iterate children
    for(int i = 0; i < lChildNum; ++i)
    {
        if(GetNodeFromBuffer(pNode, apMesh, apBuffer, alLevel + 1) == false)
        {
            return false;
        }
    }
    return true;
}
//-----------------------------------------------------------------------

void cMeshLoaderMSH::AddBoneToBuffer(cBone *apBone, cBinaryBuffer* apBuffer, int alLevel)
{
    apBuffer->AddString(apBone->GetName());
    apBuffer->AddString(apBone->GetSid());
    apBuffer->AddMatrixf(apBone->GetLocalTransform());
    apBuffer->AddInt32((int)apBone->GetChildList()->size());

    if(gbLogMSHLoad) Log("%s Bone '%s' '%s' %d (%s)\n",    GetLevelSpaces(alLevel), apBone->GetName().c_str(), apBone->GetSid().c_str(),
                             apBone->GetChildList()->size(), apBone->GetLocalTransform().ToString().c_str());

    cBoneIterator boneIt = apBone->GetChildIterator();
    while(boneIt.HasNext())
    {
        AddBoneToBuffer(boneIt.Next(), apBuffer, alLevel + 1);
    }
}

//-----------------------------------------------------------------------

bool cMeshLoaderMSH::GetBoneFromBuffer(cBone *apParentBone, cBinaryBuffer* apBuffer, int alLevel)
{
    if(alLevel >= kMaxHierarchyDepth)
    {
        return false;
    }

    tString sName, sSid;
    cMatrixf mtxTransform;

    apBuffer->GetString(&sName);
    apBuffer->GetString(&sSid);
    apBuffer->GetMatrixf(&mtxTransform);
    int lChildNum = apBuffer->GetInt32();
    if(apBuffer->GetReadPastEnd() || CountFitsInBuffer(apBuffer, lChildNum, kMinBoneSize) == false)
    {
        return false;
    }

    cBone *pBone = apParentBone->CreateChildBone(sName, sSid);
    pBone->SetTransform(mtxTransform);

    if(gbLogMSHLoad) Log("%s Bone '%s' '%s' %d (%s)\n",    GetLevelSpaces(alLevel), pBone->GetName().c_str(), pBone->GetSid().c_str(),
                             lChildNum, pBone->GetLocalTransform().ToString().c_str());

    for(int i = 0; i < lChildNum; ++i)
    {
        if(GetBoneFromBuffer(pBone, apBuffer, alLevel + 1) == false)
        {
            return false;
        }
    }
    return true;
}

//-----------------------------------------------------------------------

void *cMeshLoaderMSH::GetVertexBufferWithFormat(iVertexBuffer *apVtxBuffer, eVertexBufferElement aElement, eVertexBufferElementFormat aFormat)
{
    switch(aFormat)
    {
    case eVertexBufferElementFormat_Int:
        return (void*)apVtxBuffer->GetIntArray(aElement);
    case eVertexBufferElementFormat_Float:
        return (void*)apVtxBuffer->GetFloatArray(aElement);
    case eVertexBufferElementFormat_Byte:
        return (void*)apVtxBuffer->GetByteArray(aElement);
    }

    Error("Vertex buffer has incorrect format when getting vertexbuffer data during loading of MSH file!\n");
    return NULL;
}

//-----------------------------------------------------------------------

void cMeshLoaderMSH::AddBinaryBufferDataWithFormat(cBinaryBuffer* apBuffer, void *apSrcData, size_t alSize, eVertexBufferElementFormat aFormat)
{
    switch(aFormat)
    {
    case eVertexBufferElementFormat_Int:
        apBuffer->AddInt32Array((int*)apSrcData, alSize);
        break;
    case eVertexBufferElementFormat_Float:
        apBuffer->AddFloat32Array((float*)apSrcData, alSize);
        break;
    case eVertexBufferElementFormat_Byte:
        apBuffer->AddCharArray((char*)apSrcData, alSize);
        break;
    default:
        Error("Vertex buffer has incorrect format when adding binary data during loading of MSH file!\n");
        break;
    }
}

//-----------------------------------------------------------------------

void cMeshLoaderMSH::GetBinaryBufferDataWithFormat(cBinaryBuffer* apBuffer, void *apDestData, size_t alSize, eVertexBufferElementFormat aFormat)
{
    switch(aFormat)
    {
    case eVertexBufferElementFormat_Int:
        apBuffer->GetInt32Array((int*)apDestData, alSize);
        break;
    case eVertexBufferElementFormat_Float:
        apBuffer->GetFloat32Array((float*)apDestData, alSize);
        break;
    case eVertexBufferElementFormat_Byte:
        apBuffer->GetCharArray((char*)apDestData, alSize);
        break;
    default:
        Error("Vertex buffer has incorrect format when getting binary data during loading of MSH file!\n");
        break;
    }
}

//-----------------------------------------------------------------------


}
