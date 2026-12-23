#include "resources/EngineFileLoading.h"

#include "resources/XmlDocument.h"
#include "resources/Resources.h"
#include "resources/TextureManager.h"
#include "resources/MaterialManager.h"

#include "math/Math.h"

#include "system/String.h"

#include "scene/World.h"
#include "scene/LightPoint.h"
#include "scene/LightSpot.h"
#include "scene/LightBox.h"
#include "scene/MeshEntity.h"
#include "scene/SoundEntity.h"
#include "scene/ParticleEmitter.h"
#include "scene/ParticleSystem.h"
#include "scene/BillBoard.h"
#include "scene/Beam.h"
#include "scene/GuiSetEntity.h"
#include "scene/RopeEntity.h"
#include "scene/FogArea.h"

#include "graphics/Graphics.h"
#include "graphics/LowLevelGraphics.h"
#include "graphics/VertexBuffer.h"
#include "graphics/Mesh.h"
#include "graphics/SubMesh.h"


namespace hpl
{

//////////////////////////////////////////////////////////////////////////
// DEFINES
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

#define kBeginWorldEntityLoad()        \
        tString sName = apElement->GetAttributeString("Name");

#define kEndWorldEntityLoad(pEntity)        \
        SetupWorldEntity(pEntity, apElement);    \
        return pEntity;

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// CREATE ENTITIES
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

cFogArea *cEngineFileLoading::LoadFogArea(cXmlElement* apElement, const tString& asNamePrefix, cWorld *apWorld, bool abStatic)
{
    kBeginWorldEntityLoad();

    cFogArea *pFog = apWorld->CreateFogArea(asNamePrefix + sName, abStatic);

    if(pFog)
    {
        pFog->SetColor(apElement->GetAttributeColor("Color", cColor(1, 1)));
        pFog->SetStart(apElement->GetAttributeFloat("Start", 0));
        pFog->SetEnd(apElement->GetAttributeFloat("End", 0));
        pFog->SetFalloffExp(apElement->GetAttributeFloat("FalloffExp", 0));
        pFog->SetShowBacksideWhenInside(apElement->GetAttributeBool("ShownBacksideWhenInside", true));
        pFog->SetShowBacksideWhenOutside(apElement->GetAttributeBool("ShownBacksideWhenOutside", true));
    }

    kEndWorldEntityLoad(pFog);
}

//-----------------------------------------------------------------------

cParticleSystem *cEngineFileLoading::LoadParticleSystem(cXmlElement* apElement, const tString& asNamePrefix, cWorld *apWorld)
{
    kBeginWorldEntityLoad();

    tString sFile = apElement->GetAttributeString("File");

    cParticleSystem *pPS = apWorld->CreateParticleSystem(asNamePrefix + sName, sFile, 1);

    if(pPS)
    {
        pPS->SetColor(apElement->GetAttributeColor("Color", cColor(1, 1)));
        pPS->SetFadeAtDistance(apElement->GetAttributeBool("FadeAtDistance", false));
        pPS->SetMinFadeDistanceStart(apElement->GetAttributeFloat("MinFadeDistanceStart"));
        pPS->SetMinFadeDistanceEnd(apElement->GetAttributeFloat("MinFadeDistanceEnd"));
        pPS->SetMaxFadeDistanceStart(apElement->GetAttributeFloat("MaxFadeDistanceStart"));
        pPS->SetMaxFadeDistanceEnd(apElement->GetAttributeFloat("MaxFadeDistanceEnd"));
        pPS->SetActive(apElement->GetAttributeBool("Active", true));
    }

    kEndWorldEntityLoad(pPS);
}

//-----------------------------------------------------------------------

cSoundEntity *cEngineFileLoading::LoadSound(cXmlElement* apElement, const tString& asNamePrefix, cWorld *apWorld)
{
    kBeginWorldEntityLoad();

    tString sSoundFile = apElement->GetAttributeString("SoundEntityFile");
    bool bUseDefault = apElement->GetAttributeBool("UseDefault");

    cSoundEntity *pSound = apWorld->CreateSoundEntity(asNamePrefix + sName, sSoundFile, false);
    if(pSound == NULL)
    {
        return NULL;
    }

    if(bUseDefault == false)
    {
        pSound->SetMinDistance(apElement->GetAttributeFloat("MinDistance"));
        pSound->SetMaxDistance(apElement->GetAttributeFloat("MaxDistance"));
        pSound->SetVolume(apElement->GetAttributeFloat("Volume"));
    }


    kEndWorldEntityLoad(pSound);
}


//-----------------------------------------------------------------------

static eBillboardType ToBillboardType(const tString& asType)
{
    if(asType == "Axis")
    {
        return eBillboardType_Axis;
    }
    if(asType == "Point")
    {
        return eBillboardType_Point;
    }
    if(asType == "FixedAxis")
    {
        return eBillboardType_FixedAxis;
    }

    return eBillboardType_Point;
}

cBillboard *cEngineFileLoading::LoadBillboard(cXmlElement* apElement, const tString& asNamePrefix, cWorld *apWorld, cResources *apResources, bool abStatic,
        tEFL_LightBillboardConnectionList *apLightBillboardList)
{
    kBeginWorldEntityLoad();

    cVector2f vSize = apElement->GetAttributeVector2f("BillboardSize");
    tString sMat = apElement->GetAttributeString("MaterialFile");
    eBillboardType bbType = ToBillboardType(apElement->GetAttributeString("BillboardType"));

    cBillboard *pBillboard = apWorld->CreateBillboard(asNamePrefix + sName, vSize, bbType, sMat, abStatic);
    if(pBillboard == NULL)
    {
        return NULL;
    }

    pBillboard->SetForwardOffset(apElement->GetAttributeFloat("BillboardOffset"));
    pBillboard->SetColor(apElement->GetAttributeColor("BillboardColor", cColor(1, 1)));

    pBillboard->SetIsHalo(apElement->GetAttributeBool("IsHalo", false));
    pBillboard->SetHaloSourceSize(apElement->GetAttributeVector3f("HaloSourceSize", 1));

    tString sConnectLight = apElement->GetAttributeString("ConnectLight");
    if(apLightBillboardList && sConnectLight != "")
    {
        cEFL_LightBillboardConnection lightBBConnection;

        lightBBConnection.msBillboardID = apElement->GetAttributeInt("ID");
        lightBBConnection.msLightName = asNamePrefix + apElement->GetAttributeString("ConnectLight");

        apLightBillboardList->push_back(lightBBConnection);
    }

    kEndWorldEntityLoad(pBillboard);
}

//-----------------------------------------------------------------------

static eShadowMapResolution ToShadowMapResolution(const tString& asType)
{
    tString sLowType = cString::ToLowerCase(asType);

    if(sLowType == "high")
    {
        return eShadowMapResolution_High;
    }
    if(sLowType == "medium")
    {
        return eShadowMapResolution_Medium;
    }
    if(sLowType == "low")
    {
        return eShadowMapResolution_Low;
    }
    return eShadowMapResolution_High;
}

static eTextureAnimMode ToTextureAnimMode(const tString& asType)
{
    if(cString::ToLowerCase(asType) == "none")
    {
        return eTextureAnimMode_None;
    }
    else if(cString::ToLowerCase(asType) == "loop")
    {
        return eTextureAnimMode_Loop;
    }
    else if(cString::ToLowerCase(asType) == "oscillate")
    {
        return eTextureAnimMode_Oscillate;
    }

    return eTextureAnimMode_None;
}

iLight *cEngineFileLoading::LoadLight(    cXmlElement* apElement, const tString& asNamePrefix, cWorld *apWorld, cResources *apResources, bool abStatic)
{
    kBeginWorldEntityLoad();

    iLight *pLight = NULL;

    bool bStatic = abStatic;

    //////////////////////////
    // Box Light
    if(apElement->GetValue() == "BoxLight")
    {
        cLightBox *pLightBox = apWorld->CreateLightBox(asNamePrefix + sName, bStatic);
        pLight = pLightBox;

        pLightBox->SetSize(apElement->GetAttributeVector3f("Size", 1));
        pLightBox->SetBlendFunc((eLightBoxBlendFunc) apElement->GetAttributeInt("BlendFunc", 1));
        pLightBox->SetBoxLightPrio(apElement->GetAttributeInt("Priority", 0));
    }
    //////////////////////////
    // Spotlightt
    else if(apElement->GetValue() == "SpotLight")
    {
        cLightSpot *pLightSpot = apWorld->CreateLightSpot(asNamePrefix + sName, "", bStatic);
        pLight = pLightSpot;

        //Frustum related
        pLightSpot->SetFOV(apElement->GetAttributeFloat("FOV", 1.0f));
        pLightSpot->SetAspect(apElement->GetAttributeFloat("Aspect", 1.0f));
        pLightSpot->SetNearClipPlane(apElement->GetAttributeFloat("NearClipPlane", 0.1f));

        //Spot fall off
        tString sSpotFalloffMap = apElement->GetAttributeString("SpotFalloffMap");
        if(sSpotFalloffMap != "")
        {
            iTexture *pFalloff = apResources->GetTextureManager()->Create1D(sSpotFalloffMap, false);
            if(pFalloff)
            {
                pLightSpot->SetSpotFalloffMap(pFalloff);
            }
        }
    }
    //////////////////////////
    // Point Light
    else if(apElement->GetValue() == "PointLight")
    {
        cLightPoint *pLightPoint  = apWorld->CreateLightPoint(asNamePrefix + sName, "", bStatic);
        pLight = pLightPoint;
    }
    else
    {
        Error("Unknown light type '%s'\n", apElement->GetValue().c_str());
        return NULL;
    }

    //////////////////////////
    // General properties
    eLightType lightType = pLight->GetLightType();

    //Spot and point
    if(lightType == eLightType_Point || lightType == eLightType_Spot)
    {
        //Falloff
        tString sFalloffMap = apElement->GetAttributeString("FalloffMap");
        if(sFalloffMap != "")
        {
            iTexture *pFalloff = apResources->GetTextureManager()->Create1D(sFalloffMap, false);
            if(pFalloff)
            {
                pLight->SetFalloffMap(pFalloff);
            }
        }

        //Gobo
        tString sGobo = apElement->GetAttributeString("Gobo", "");
        if(sGobo  != "")
        {
            eTextureAnimMode animMode = ToTextureAnimMode(apElement->GetAttributeString("GoboAnimMode", ""));
            float fAnimFrameTime = apElement->GetAttributeFloat("GoboAnimFrameTime", 1);

            iTexture *pGoboTex = NULL;
            if(lightType  == eLightType_Spot)
            {
                if(animMode == eTextureAnimMode_None)
                {
                    pGoboTex = apResources->GetTextureManager()->Create2D(sGobo, true);
                }
                else
                {
                    pGoboTex = apResources->GetTextureManager()->CreateAnim(sGobo, true, eTextureType_2D);
                }
            }
            else
            {
                if(animMode == eTextureAnimMode_None)
                {
                    pGoboTex = apResources->GetTextureManager()->CreateCubeMap(sGobo, true);
                }
                else
                {
                    pGoboTex = apResources->GetTextureManager()->CreateAnim(sGobo, true, eTextureType_CubeMap);
                }
            }

            if(pGoboTex)
            {
                pLight->SetGoboTexture(pGoboTex);
                pGoboTex->SetFrameTime(fAnimFrameTime);
            }
        }
    }

    //All types
    pLight->SetCastShadows(apElement->GetAttributeBool("CastShadows", false));
    pLight->SetDiffuseColor(apElement->GetAttributeColor("DiffuseColor", cColor(1)));
    pLight->SetDefaultDiffuseColor(pLight->GetDiffuseColor());
    pLight->SetRadius(apElement->GetAttributeFloat("Radius", 1));

    pLight->SetBrightness(apElement->GetAttributeFloat("Brightness", 1));
    pLight->SetFalloff(apElement->GetAttributeFloat("Falloff", 1));

    pLight->SetShadowMapResolution( ToShadowMapResolution(apElement->GetAttributeString("ShadowResolution", "High")) );

    bool bShadowsAffectDynamic = apElement->GetAttributeBool("ShadowsAffectDynamic", true);
    bool bShadowsAffectStatic = apElement->GetAttributeBool("ShadowsAffectStatic", true);
    tObjectVariabilityFlag lFlags = 0;
    if(bShadowsAffectDynamic)
    {
        lFlags |= eObjectVariabilityFlag_Dynamic;
    }
    if(bShadowsAffectStatic)
    {
        lFlags |= eObjectVariabilityFlag_Static;
    }
    pLight->SetShadowCastersAffected(lFlags);

    pLight->SetActive(apElement->GetAttributeBool("Active", true));

    //////////////////////
    // Backwards compitabilty:
    float fDefaultFadeOn = apElement->GetAttributeFloat("FlickerOnFadeLength", 0);
    float fDefaultFadeOff = apElement->GetAttributeFloat("FlickerOffFadeLength", 0);

    pLight->SetFlickerActive(apElement->GetAttributeBool("FlickerActive", false));
    pLight->SetFlicker(
        apElement->GetAttributeColor("FlickerOffColor"),
        apElement->GetAttributeFloat("FlickerOffRadius"),

        apElement->GetAttributeFloat("FlickerOnMinLength"),
        apElement->GetAttributeFloat("FlickerOnMaxLength"),
        apElement->GetAttributeString("FlickerOnSound"),
        apElement->GetAttributeString("FlickerOnPS"),

        apElement->GetAttributeFloat("FlickerOffMaxLength"),
        apElement->GetAttributeFloat("FlickerOffMinLength"),
        apElement->GetAttributeString("FlickerOffSound"),
        apElement->GetAttributeString("FlickerOffPS"),

        apElement->GetAttributeBool("FlickerFade"),
        apElement->GetAttributeFloat("FlickerOnFadeMinLength", fDefaultFadeOn),
        apElement->GetAttributeFloat("FlickerOnFadeMaxLength", fDefaultFadeOn),

        apElement->GetAttributeFloat("FlickerOffFadeMinLength", fDefaultFadeOff),
        apElement->GetAttributeFloat("FlickerOffFadeMaxLength", fDefaultFadeOff)
    );


    kEndWorldEntityLoad(pLight);
}


//-----------------------------------------------------------------------

int glDecalNumOfElements[4] = {4, 3, 3, 4};
eVertexBufferElement glDecalElementType[4] = {    eVertexBufferElement_Position,
                                                  eVertexBufferElement_Normal,
                                                  eVertexBufferElement_Texture0,
                                                  eVertexBufferElement_Texture1Tangent
                                             };

//-----------------------------------------------------------------------

//Position, normal, uv and tangent, in the same order as glDecalElementType
#define kDecalVtxFloatNum 14

struct cDecalClipVtx
{
    float mvData[kDecalVtxFloatNum];

    cVector3f GetPos() const
    {
        return cVector3f(mvData[0], mvData[1], mvData[2]);
    }
};

typedef std::vector<cDecalClipVtx> tDecalClipPoly;

struct cDecalClipTri
{
    bool mbValid;
    cVector3f mvPos[3];
    cVector3f mvNormal;
    //Planes through the sides, along the normal and pointing outwards
    cVector3f mvSideNormal[3];
    float mfSideDist[3];
};

static float GetDecalPolyArea(const tDecalClipPoly &avPoly)
{
    cVector3f vSum(0);
    for(size_t i = 2; i < avPoly.size(); ++i)
    {
        vSum += cMath::Vector3Cross(avPoly[i - 1].GetPos() - avPoly[0].GetPos(), avPoly[i].GetPos() - avPoly[0].GetPos());
    }
    return vSum.Length() * 0.5f;
}

static void SplitDecalPoly(const tDecalClipPoly &avPoly, const cVector3f &avNormal, float afDist,
                           tDecalClipPoly &avOutside, tDecalClipPoly &avInside)
{
    avOutside.clear();
    avInside.clear();
    for(size_t i = 0; i < avPoly.size(); ++i)
    {
        const cDecalClipVtx &vtxA = avPoly[i];
        const cDecalClipVtx &vtxB = avPoly[(i + 1) % avPoly.size()];
        const float fA = cMath::Vector3Dot(vtxA.GetPos(), avNormal) - afDist;
        const float fB = cMath::Vector3Dot(vtxB.GetPos(), avNormal) - afDist;

        (fA > 0 ? avOutside : avInside).push_back(vtxA);

        if((fA > 0) != (fB > 0))
        {
            const float fT = fA / (fA - fB);
            cDecalClipVtx vtxNew;
            for(int j = 0; j < kDecalVtxFloatNum; ++j)
            {
                vtxNew.mvData[j] = vtxA.mvData[j] + (vtxB.mvData[j] - vtxA.mvData[j]) * fT;
            }
            avOutside.push_back(vtxNew);
            avInside.push_back(vtxNew);
        }
    }
}

//The editor puts a decal on every surface inside its box. A stain on a carpet also gets a copy on the
//floor below it, just a few mm under the top of the carpet. Decals are pulled towards the camera when
//drawn (see deferred_base_vtx.glsl), so the hidden copy flickers through and makes the stain twice as dark.
//This removes all parts that are below the surface that a higher part of the same decal lies on.
static void RemoveCoveredDecalParts(tFloatVec *apArrays, tIntVec &avIndices, int &alVtxNum, float afSurfaceOffset)
{
    const float kMaxDepth = 0.02f;      //Deeper than this never shows through
    const float kSideMargin = 0.001f;   //Positions in the map files are rounded to 1 mm
    const float kMinArea = 0.000001f;

    if(afSurfaceOffset <= 0)
    {
        return;
    }

    ////////////////////////////////
    //Check that the data is complete
    for(int i = 0; i < 4; ++i)
    {
        if(apArrays[i].size() != (size_t)alVtxNum * glDecalNumOfElements[i])
        {
            return;
        }
    }
    for(size_t i = 0; i < avIndices.size(); ++i)
    {
        if(avIndices[i] < 0 || avIndices[i] >= alVtxNum)
        {
            return;
        }
    }

    ////////////////////////////////
    //Set up triangles
    const size_t lTriNum = avIndices.size() / 3;
    std::vector<cDecalClipTri> vTris(lTriNum);
    for(size_t i = 0; i < lTriNum; ++i)
    {
        cDecalClipTri &tri = vTris[i];
        for(int j = 0; j < 3; ++j)
        {
            const float *pPos = &apArrays[0][avIndices[i * 3 + j] * 4];
            tri.mvPos[j] = cVector3f(pPos[0], pPos[1], pPos[2]);
        }

        cVector3f vCross = cMath::Vector3Cross(tri.mvPos[1] - tri.mvPos[0], tri.mvPos[2] - tri.mvPos[0]);
        const float fLength = vCross.Length();
        tri.mbValid = fLength > kMinArea * 2;
        if(tri.mbValid == false)
        {
            continue;
        }

        const float *pNormal = &apArrays[1][avIndices[i * 3] * 3];
        const float fSign = cMath::Vector3Dot(vCross, cVector3f(pNormal[0], pNormal[1], pNormal[2])) < 0 ? -1.0f : 1.0f;
        tri.mvNormal = vCross * (fSign / fLength);

        for(int j = 0; j < 3; ++j)
        {
            const cVector3f &vStart = tri.mvPos[j];
            cVector3f vSide = cMath::Vector3Cross(tri.mvPos[(j + 1) % 3] - vStart, tri.mvNormal);
            vSide = vSide * (1.0f / vSide.Length());
            if(cMath::Vector3Dot(tri.mvPos[(j + 2) % 3] - vStart, vSide) > 0)
            {
                vSide = vSide * -1.0f;
            }
            tri.mvSideNormal[j] = vSide;
            tri.mfSideDist[j] = cMath::Vector3Dot(vStart, vSide) + kSideMargin;
        }
    }

    ////////////////////////////////
    //Cut away the covered parts
    tIntVec vNewIndices;
    vNewIndices.reserve(avIndices.size());
    std::vector<tDecalClipPoly> vPieces, vNewPieces, vOutside;
    tDecalClipPoly vRest, vInside, vOut;

    for(size_t i = 0; i < lTriNum; ++i)
    {
        const cDecalClipTri &tri = vTris[i];
        bool bCut = false;

        for(size_t j = 0; j < lTriNum && tri.mbValid; ++j)
        {
            const cDecalClipTri &upper = vTris[j];
            if(j == i || upper.mbValid == false || cMath::Vector3Dot(tri.mvNormal, upper.mvNormal) < 0.99f)
            {
                continue;
            }

            //Must be below the surface that the upper triangle lies on, but not by much
            bool bBelow = true;
            for(int k = 0; k < 3; ++k)
            {
                const float fDepth = cMath::Vector3Dot(upper.mvPos[0] - tri.mvPos[k], upper.mvNormal) - afSurfaceOffset;
                if(fDepth <= 0 || fDepth > kMaxDepth)
                {
                    bBelow = false;
                    break;
                }
            }
            if(bBelow == false)
            {
                continue;
            }

            if(bCut == false)
            {
                vPieces.resize(1);
                vPieces[0].resize(3);
                for(int k = 0; k < 3; ++k)
                {
                    float *pDest = vPieces[0][k].mvData;
                    for(int lArray = 0; lArray < 4; ++lArray)
                    {
                        const int lNum = glDecalNumOfElements[lArray];
                        const float *pSrc = &apArrays[lArray][avIndices[i * 3 + k] * lNum];
                        for(int l = 0; l < lNum; ++l)
                        {
                            *(pDest++) = pSrc[l];
                        }
                    }
                }
            }

            vNewPieces.clear();
            bool bAnyCovered = false;
            for(size_t lPiece = 0; lPiece < vPieces.size(); ++lPiece)
            {
                vOutside.clear();
                vRest = vPieces[lPiece];
                for(int k = 0; k < 3 && vRest.empty() == false; ++k)
                {
                    SplitDecalPoly(vRest, upper.mvSideNormal[k], upper.mfSideDist[k], vOut, vInside);
                    if(GetDecalPolyArea(vOut) > kMinArea)
                    {
                        vOutside.push_back(vOut);
                    }
                    vRest = vInside;
                }

                if(GetDecalPolyArea(vRest) > kMinArea)
                {
                    bAnyCovered = true;
                    vNewPieces.insert(vNewPieces.end(), vOutside.begin(), vOutside.end());
                }
                else
                {
                    vNewPieces.push_back(vPieces[lPiece]); //Not covered, keep it in one piece
                }
            }

            if(bAnyCovered)
            {
                vPieces = vNewPieces;
                bCut = true;
                if(vPieces.empty())
                {
                    break;
                }
            }
        }

        ////////////////////////////////
        //Add what is left
        if(bCut == false)
        {
            for(int k = 0; k < 3; ++k)
            {
                vNewIndices.push_back(avIndices[i * 3 + k]);
            }
            continue;
        }

        for(size_t lPiece = 0; lPiece < vPieces.size(); ++lPiece)
        {
            const tDecalClipPoly &vPoly = vPieces[lPiece];
            const int lFirstVtx = alVtxNum;
            for(size_t k = 0; k < vPoly.size(); ++k)
            {
                const float *pSrc = vPoly[k].mvData;
                for(int lArray = 0; lArray < 4; ++lArray)
                {
                    apArrays[lArray].insert(apArrays[lArray].end(), pSrc, pSrc + glDecalNumOfElements[lArray]);
                    pSrc += glDecalNumOfElements[lArray];
                }
                ++alVtxNum;
            }
            for(int k = 2; k < (int)vPoly.size(); ++k)
            {
                vNewIndices.push_back(lFirstVtx);
                vNewIndices.push_back(lFirstVtx + k - 1);
                vNewIndices.push_back(lFirstVtx + k);
            }
        }
    }

    avIndices.swap(vNewIndices);
}

//-----------------------------------------------------------------------

cMesh *cEngineFileLoading::LoadDecalMeshHelper(cXmlElement* apElement, cGraphics* apGraphics, cResources* apResources, const tString& asName, const tString& asMaterial, const cColor& aColor, float afSurfaceOffset)
{
    ////////////////////////////////
    //Load Vertex data
    if(apElement == NULL)
    {
        return NULL;
    }

    int lNumOfVtx = apElement->GetAttributeInt("NumVerts", 0);
    int lNumOfIdx = apElement->GetAttributeInt("NumInds", 0);

    if(lNumOfIdx <= 0 || lNumOfVtx <= 0)
    {
        Warning("Decal %s is missing geometry, skipping!\n", asName.c_str());
        return NULL;
    }

    cXmlElement *pDataArrayElem[4];
    pDataArrayElem[0] = apElement->GetFirstElement("Positions");
    pDataArrayElem[1] = apElement->GetFirstElement("Normals");
    pDataArrayElem[2] = apElement->GetFirstElement("TexCoords");
    pDataArrayElem[3] = apElement->GetFirstElement("Tangents");
    cXmlElement *pIndicesElem = apElement->GetFirstElement("Indices");

    tFloatVec vDataArrays[4];
    tIntVec vIdxArray;
    tString sSepp = " ";
    for(int i = 0; i < 4; ++i)
    {
        vDataArrays->reserve(lNumOfVtx * glDecalNumOfElements[i]);
        cString::GetFloatVec(pDataArrayElem[i]->GetAttributeString("Array"), vDataArrays[i], &sSepp);
    }
    vIdxArray.reserve(lNumOfIdx);
    cString::GetIntVec(pIndicesElem->GetAttributeString("Array"), vIdxArray, &sSepp);

    if((int)vIdxArray.size() == lNumOfIdx)
    {
        RemoveCoveredDecalParts(vDataArrays, vIdxArray, lNumOfVtx, afSurfaceOffset);
        lNumOfIdx = (int)vIdxArray.size();
    }

    //////////////////////////////////
    // Create vertex buffer
    iVertexBuffer *pVtxBuffer = apGraphics->GetLowLevel()->CreateVertexBuffer(eVertexBufferType_Software, eVertexBufferDrawType_Tri,
                                eVertexBufferUsageType_Static, lNumOfVtx, lNumOfIdx);

    //Create arrays
    for(int i = 0; i < 4; ++i)
    {
        pVtxBuffer->CreateElementArray(glDecalElementType[i], eVertexBufferElementFormat_Float, glDecalNumOfElements[i]);
    }
    pVtxBuffer->CreateElementArray(eVertexBufferElement_Color0, eVertexBufferElementFormat_Float, 4);

    //Copy the data!
    // TODO: This needs to be made faster so that data is loaded directly into mesh!
    for(int vtx = 0; vtx < lNumOfVtx; ++vtx)
    {
        for(int i = 0; i < 4; ++i)
        {
            float *pData = &vDataArrays[i][vtx * glDecalNumOfElements[i]];

            if(glDecalNumOfElements[i] == 2)
            {
                pVtxBuffer->AddVertexVec3f(glDecalElementType[i], cVector3f(pData[0], pData[1], 0) );
            }
            else if(glDecalNumOfElements[i] == 3)
            {
                pVtxBuffer->AddVertexVec3f(glDecalElementType[i], cVector3f(pData[0], pData[1], pData[2]) );
            }
            else if(glDecalNumOfElements[i] == 4)
            {
                pVtxBuffer->AddVertexVec4f(glDecalElementType[i], cVector3f(pData[0], pData[1], pData[2]), pData[3]);
            }
        }

        pVtxBuffer->AddVertexColor(eVertexBufferElement_Color0, aColor);
    }

    for(int i = 0; i < lNumOfIdx; ++i)
    {
        pVtxBuffer->AddIndex(vIdxArray[i]);
    }

    //Compile
    pVtxBuffer->Compile(0);

    /////////////////////////
    // Create the mesh
    cMesh *pMesh = hplNew( cMesh, (asName, _W(""), apResources->GetMaterialManager(), apResources->GetAnimationManager()) );

    cSubMesh *pSubMesh = pMesh->CreateSubMesh("Main");

    cMaterial *pMat = apResources->GetMaterialManager()->CreateMaterial(asMaterial, false);
    pSubMesh->SetMaterial(pMat);
    pSubMesh->SetVertexBuffer(pVtxBuffer);
    pSubMesh->SetMaterialName(asMaterial);


    return pMesh;
}

//////////////////////////////////////////////////////////////////////////
// PRIVATE METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

void cEngineFileLoading::SetupWorldEntity(iEntity3D *apEntity, cXmlElement* apElement)
{
    if(apEntity == NULL)
    {
        return;
    }

    int lID = apElement->GetAttributeInt("ID");
    cVector3f vPosition = apElement->GetAttributeVector3f("WorldPos", 0);
    cVector3f vScale = apElement->GetAttributeVector3f("Scale", 1);
    cVector3f vRotation = apElement->GetAttributeVector3f("Rotation", 0);

    cMatrixf mtxTransform = cMath::MatrixMul(cMath::MatrixRotate(vRotation, eEulerRotationOrder_XYZ), cMath::MatrixScale(vScale));
    mtxTransform.SetTranslation(vPosition);

    apEntity->SetMatrix(mtxTransform);
    apEntity->SetUniqueID(lID);
}

//-----------------------------------------------------------------------
}
