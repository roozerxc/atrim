#include "scene/LightSpot.h"

#include "impl/pugixml/XmlPugi.h"
#include "math/Math.h"
#include "math/Frustum.h"
#include "resources/TextureManager.h"
#include "resources/Resources.h"
#include "graphics/LowLevelGraphics.h"
#include "scene/Camera.h"

#include "scene/World.h"
#include "scene/Scene.h"
#include "engine/Engine.h"

#include "system/String.h"

namespace hpl
{

static const cMatrixf g_mtxTextureUnitFix(    0.5f, 0,   0,   0.5f,
        0,   0.5f, 0,   0.5f,
        0,   0,   0.5f, 0.5f,
        0,   0,   0,   1.0f
                                         );

//////////////////////////////////////////////////////////////////////////
// CONSTRUCTORS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

cLightSpot::cLightSpot(tString asName, cResources *apResources) : iLight(asName, apResources)
{
    mbProjectionUpdated = true;
    mbViewProjUpdated = true;
    mbFrustumUpdated = true;

    mLightType = eLightType_Spot;

    mpFrustum = hplNew( cFrustum, () );

    mlViewProjMatrixCount = -1;
    mlViewMatrixCount = -1;
    mlFrustumMatrixCount = -1;

    mfFOV = cMath::ToRad(60.0f);
    mfAspect = 1.0f;
    mfNearClipPlane = 0.1f;
    mfRadius = 100.0f;
    mfProjectionRadius = -1.0f;

    mfTanHalfFOV = tan(mfFOV * 0.5f);
    mfCosHalfFOV = cos(mfFOV * 0.5f);

    mbFovUpdated = true;

    m_mtxView = cMatrixf::Identity;
    m_mtxViewProj = cMatrixf::Identity;
    m_mtxProjection = cMatrixf::Identity;

    mpSpotFalloffMap = mpTextureManager->Create1D("core_falloff_linear", false);
    mpSpotFalloffMap->SetWrapS(eTextureWrap_ClampToEdge);
    mpSpotFalloffMap->SetWrapT(eTextureWrap_ClampToEdge);

    UpdateBoundingVolume();
}

cLightSpot::~cLightSpot()
{
    if(mpSpotFalloffMap)
    {
        mpTextureManager->Destroy(mpSpotFalloffMap);
    }

    hplDelete(mpFrustum);
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PUBLIC METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

void cLightSpot::SetRadius(float afX)
{
    mfRadius = afX;

    UpdateBoundingVolume();

    //This is so that the render container is updated.
    SetTransformUpdated();
    mbProjectionUpdated = true;
}

void cLightSpot::SetFOV(float afAngle)
{
    mfFOV = afAngle;
    mbProjectionUpdated = true;

    mfTanHalfFOV = tan(mfFOV * 0.5f);
    mfCosHalfFOV = cos(mfFOV * 0.5f);
}

//-----------------------------------------------------------------------

const cMatrixf &cLightSpot::GetViewMatrix()
{
    if(mlViewMatrixCount != GetTransformUpdateCount())
    {
        mlViewMatrixCount = GetTransformUpdateCount();
        m_mtxView = cMath::MatrixInverse(GetWorldMatrix());
    }

    return m_mtxView;
}

//-----------------------------------------------------------------------


const cMatrixf &cLightSpot::GetProjectionMatrix()
{
    //The radius can also be changed without SetRadius (fades and render interpolation),
    //so check it here too or the far plane lags behind the light volume.
    if(mbProjectionUpdated || mfProjectionRadius != mfRadius)
    {
        float fFar, fNear, fFOV, fAspect;
        GetSafeProjectionParams(fFar, fNear, fFOV, fAspect);

        float fTop = tan(fFOV * 0.5f) * fNear;
        float fBottom = -fTop;
        float fRight = fAspect * fTop;
        float fLeft = fAspect * fBottom;

        float A = (2.0f * fNear) / (fRight - fLeft);
        float B = (2.0f * fNear) / (fTop - fBottom);
        float D = -1.0f;
        float C = -(2.0f * fFar * fNear) / (fFar - fNear);
        float Z = -(fFar + fNear) / (fFar - fNear);

        float X = 0;
        float Y = 0;

        m_mtxProjection = cMatrixf(
                              A, 0, X, 0,
                              0, B, Y, 0,
                              0, 0, Z, C,
                              0, 0, D, 0);

        mbProjectionUpdated = false;
        mbViewProjUpdated = true;
        mbFrustumUpdated = true;
        mfProjectionRadius = mfRadius;
    }

    return m_mtxProjection;
}

//-----------------------------------------------------------------------

void cLightSpot::GetSafeProjectionParams(float &afFar, float &afNear, float &afFOV, float &afAspect)
{
    //A radius at or below the near plane (a light faded or set to radius 0) makes the
    //projection divide by zero. The near plane then comes out as NaN, and so do the
    //frustum corners and the bounding volume built from them. Keep the values usable.
    //The comparisons are written so that NaN fails them.
    afNear = mfNearClipPlane;
    if(cMath::IsFinite(afNear) == false || !(afNear > 0.0001f))
    {
        afNear = 0.0001f;
    }

    float fMinFar = afNear + cMath::Max(afNear * 0.01f, 0.001f);
    afFar = mfRadius;
    if(cMath::IsFinite(afFar) == false || !(afFar >= fMinFar))
    {
        afFar = fMinFar;
    }

    afFOV = mfFOV;
    if(cMath::IsFinite(afFOV) == false || !(afFOV > cMath::ToRad(0.01f)))
    {
        afFOV = cMath::ToRad(0.01f);
    }
    else
    {
        float fHalfFOV = afFOV * 0.5f;
        if(cMath::Abs(cosf(fHalfFOV)) < cosf(cMath::ToRad(89.5f)))
        {
            afFOV = cMath::ToRad(179.0f);
        }
        else if(cMath::Abs(sinf(fHalfFOV)) < sinf(cMath::ToRad(0.005f)))
        {
            afFOV = cMath::ToRad(0.01f);
        }
    }

    afAspect = mfAspect;
    if(cMath::IsFinite(afAspect) == false || !(afAspect > 0.001f))
    {
        afAspect = 0.001f;
    }
}

//-----------------------------------------------------------------------

const cMatrixf &cLightSpot::GetViewProjMatrix()
{
    if(mlViewProjMatrixCount != GetTransformUpdateCount() || mbViewProjUpdated || mbProjectionUpdated)
    {
        m_mtxViewProj = cMath::MatrixMul(GetProjectionMatrix(), GetViewMatrix());
        m_mtxViewProj = cMath::MatrixMul(g_mtxTextureUnitFix, m_mtxViewProj);

        mlViewProjMatrixCount = GetTransformUpdateCount();
        mbViewProjUpdated = false;
    }

    return m_mtxViewProj;
}

//-----------------------------------------------------------------------

cFrustum *cLightSpot::GetFrustum()
{
    if(mlFrustumMatrixCount != GetTransformUpdateCount() || mbFrustumUpdated || mbProjectionUpdated ||
            mfProjectionRadius != mfRadius)
    {
        const cMatrixf &mtxProj = GetProjectionMatrix();

        float fFar, fNear, fFOV, fAspect;
        GetSafeProjectionParams(fFar, fNear, fFOV, fAspect);

        mpFrustum->SetupPerspectiveProj(mtxProj,
                                        GetViewMatrix(),
                                        fFar, fNear,
                                        fFOV, fAspect, GetWorldPosition(), false);
        mbFrustumUpdated = false;
        mlFrustumMatrixCount = GetTransformUpdateCount();
    }

    return mpFrustum;
}

//-----------------------------------------------------------------------

iTexture *cLightSpot::GetSpotFalloffMap()
{
    return mpSpotFalloffMap;
}

void cLightSpot::SetSpotFalloffMap(iTexture* apTexture)
{
    if(mpSpotFalloffMap)
    {
        mpTextureManager->Destroy(mpSpotFalloffMap);
    }

    mpSpotFalloffMap = apTexture;
    if(mpSpotFalloffMap)
    {
        mpSpotFalloffMap->SetWrapS(eTextureWrap_ClampToEdge);
        mpSpotFalloffMap->SetWrapT(eTextureWrap_ClampToEdge);
    }
}

//-----------------------------------------------------------------------


bool cLightSpot::CollidesWithBV(cBoundingVolume *apBV)
{
    if(cMath::CheckBVIntersection(*GetBoundingVolume(), *apBV) == false)
    {
        return false;
    }

    return GetFrustum()->CollideBoundingVolume(apBV) != eCollision_Outside;
}

//-----------------------------------------------------------------------

bool cLightSpot::CollidesWithFrustum(cFrustum *apFrustum)
{
    return apFrustum->CollideFrustum(GetFrustum()) != eCollision_Outside;
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PRIVATE METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------


static eTextureAnimMode GetAnimMode(const tString& asType)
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

void cLightSpot::ExtraXMLProperties(const pugi::xml_node &apMainElem)
{
    tString sTexture = cString::ToString(Xml::Attr(apMainElem, "ProjectionImage"), "");

    eTextureAnimMode animMode = GetAnimMode(cString::ToString(Xml::Attr(apMainElem, "ProjectionAnimMode"), "None"));
    float fFrameTime = cString::ToFloat(Xml::Attr(apMainElem, "ProjectionFrameTime"), 1.0f);
    iTexture *pTex = NULL;

    if(animMode != eTextureAnimMode_None)
    {
        pTex = mpTextureManager->CreateAnim(sTexture, true, eTextureType_2D);
        if(pTex)
        {
            pTex->SetAnimMode(animMode);
            pTex->SetFrameTime(fFrameTime);
        }
    }
    else
    {
        pTex = mpTextureManager->Create2D(sTexture, true);
    }


    if(pTex)
    {
        SetGoboTexture(pTex);
    }

    mfAspect = cString::ToFloat(Xml::Attr(apMainElem, "Aspect"), mfAspect);

    mfNearClipPlane = cString::ToFloat(Xml::Attr(apMainElem, "NearClipPlane"), mfNearClipPlane);
}

//-----------------------------------------------------------------------

void cLightSpot::UpdateBoundingVolume()
{
    mBoundingVolume = GetFrustum()->GetBoundingVolume();

    //Last line of defence: a NaN here ends up in the render container node bounds and
    //everything sharing the node gets culled. Use a box around the light instead.
    if(cMath::IsFinite(mBoundingVolume.GetMin()) && cMath::IsFinite(mBoundingVolume.GetMax()))
    {
        return;
    }

    static int lReportCount = 0;
    if(lReportCount < 20)
    {
        ++lReportCount;
        Warning("Spot light '%s' got a non-finite bounding volume (radius %f, fov %f, aspect %f, near %f, world matrix %s), using a box around the light\n",
                msName.c_str(), mfRadius, cMath::ToDeg(mfFOV), mfAspect, mfNearClipPlane,
                cMath::IsFinite(GetWorldMatrix()) ? "finite" : "NOT finite");
    }

    cVector3f vPos = GetWorldPosition();
    if(cMath::IsFinite(vPos) == false)
    {
        vPos = cVector3f(0);
    }
    float fSize = cMath::IsFinite(mfRadius) ? cMath::Max(mfRadius, 0.01f) : 0.01f;
    mBoundingVolume.SetTransform(cMatrixf::Identity);
    mBoundingVolume.SetLocalMinMax(vPos - fSize, vPos + fSize);
}

//-----------------------------------------------------------------------

}
