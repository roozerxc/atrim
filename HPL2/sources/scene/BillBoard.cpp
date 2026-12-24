#include "scene/BillBoard.h"


#include "resources/Resources.h"
#include "resources/MaterialManager.h"
#include "resources/FileSearcher.h"

#include "graphics/VertexBuffer.h"
#include "graphics/Material.h"
#include "graphics/Graphics.h"
#include "graphics/LowLevelGraphics.h"
#include "graphics/Renderer.h"

#include "scene/Camera.h"
#include "scene/World.h"
#include "scene/Scene.h"
#include "math/Math.h"
#include "system/String.h"

#include "engine/Engine.h"


namespace hpl
{

//////////////////////////////////////////////////////////////////////////
// CONSTRUCTORS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

cBillboard::cBillboard(const tString asName, const cVector2f& avSize, eBillboardType aType, cResources *apResources, cGraphics *apGraphics) :
    iRenderable(asName)
{
    mpMaterialManager = apResources->GetMaterialManager();
    mpLowLevelGraphics = apGraphics->GetLowLevel();

    mvSize = avSize;
    mvAxis = cVector3f(0, 1, 0);

    mColor = cColor(1, 1, 1, 1);
    mfForwardOffset = 0;
    mfHaloAlpha = 1.0f;

    mType = aType;

    mpMaterial = NULL;

    mlLastRenderCount = -1;

    mpVtxBuffer = mpLowLevelGraphics->CreateVertexBuffer(eVertexBufferType_Hardware, eVertexBufferDrawType_Tri, eVertexBufferUsageType_Dynamic, 4, 6);

    mpVtxBuffer->CreateElementArray(eVertexBufferElement_Position, eVertexBufferElementFormat_Float, 4);
    mpVtxBuffer->CreateElementArray(eVertexBufferElement_Normal, eVertexBufferElementFormat_Float, 3);
    mpVtxBuffer->CreateElementArray(eVertexBufferElement_Color0, eVertexBufferElementFormat_Float, 4);
    mpVtxBuffer->CreateElementArray(eVertexBufferElement_Texture0, eVertexBufferElementFormat_Float, 3);

    cVector3f vCoords[4] = {cVector3f((mvSize.x / 2), -(mvSize.y / 2), 0),
                            cVector3f(-(mvSize.x / 2), -(mvSize.y / 2), 0),
                            cVector3f(-(mvSize.x / 2), (mvSize.y / 2), 0),
                            cVector3f((mvSize.x / 2), (mvSize.y / 2), 0)
                           };

    cVector3f vTexCoords[4] = {cVector3f(1, -1, 0),
                               cVector3f(-1, -1, 0),
                               cVector3f(-1, 1, 0),
                               cVector3f(1, 1, 0)
                              };
    for(int i = 0; i < 4; i++)
    {
        mpVtxBuffer->AddVertexVec3f(eVertexBufferElement_Position, vCoords[i]);
        mpVtxBuffer->AddVertexColor(eVertexBufferElement_Color0, cColor(1, 1, 1, 1));
        mpVtxBuffer->AddVertexVec3f(eVertexBufferElement_Texture0, (vTexCoords[i] + cVector2f(1, 1)) / 2 );
        mpVtxBuffer->AddVertexVec3f(eVertexBufferElement_Normal, cVector3f(0, 0, 1));
    }

    for(int i = 0; i < 3; i++)
    {
        mpVtxBuffer->AddIndex(i);
    }
    for(int i = 2; i < 5; i++)
    {
        mpVtxBuffer->AddIndex(i == 4 ? 0 : i);
    }

    //If the type is fixed, then we need a backside too
    //To do this, just all all the same indices in reversed order.
    if(mType == eBillboardType_FixedAxis)
    {
        for(int i = 2; i >= 0; i--)
        {
            mpVtxBuffer->AddIndex(i);
        }
        for(int i = 4; i >= 2; i--)
        {
            mpVtxBuffer->AddIndex(i == 4 ? 0 : i);
        }
    }

    mpVtxBuffer->Compile(eVertexCompileFlag_CreateTangents);

    mbIsHalo = false;
    mvHaloSourceSize = 1;
    mpHaloSourceBV = NULL;
    mlHaloBVMatrixCount = -1;
    mbHaloSizeUpdated = true;

    mbHaloHasSamples = false;
    mlHaloSamples = 0;
    mlHaloMaxSamples = 0;
    mlHaloSamplesFrame = 0;

    UpdateBoundingVolumeSize();
}

//-----------------------------------------------------------------------

cBillboard::~cBillboard()
{
    if(mpMaterial)
    {
        mpMaterialManager->Destroy(mpMaterial);
    }
    if(mpVtxBuffer)
    {
        hplDelete(mpVtxBuffer);
    }
    if(mpHaloSourceBV)
    {
        hplDelete(mpHaloSourceBV);
    }
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PUBLIC METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

void cBillboard::SetSize(const cVector2f& avSize)
{
    mvSize = avSize;
    UpdateBoundingVolumeSize();

    float *pPos = mpVtxBuffer->GetFloatArray(eVertexBufferElement_Position);

    cVector3f vCoords[4] = {cVector3f((mvSize.x / 2), -(mvSize.y / 2), 0),
                            cVector3f(-(mvSize.x / 2), -(mvSize.y / 2), 0),
                            cVector3f(-(mvSize.x / 2), (mvSize.y / 2), 0),
                            cVector3f((mvSize.x / 2), (mvSize.y / 2), 0)
                           };

    for(int i = 0; i < 4; ++i)
    {
        pPos[0] = vCoords[i].x;
        pPos[1] = vCoords[i].y;
        pPos[2] = vCoords[i].z;
        pPos += 4;
    }

    mpVtxBuffer->UpdateData(eVertexElementFlag_Position, false);

    SetTransformUpdated();
}

//-----------------------------------------------------------------------

void cBillboard::SetAxis(const cVector3f& avAxis)
{
    mvAxis = avAxis;
    mvAxis.Normalize();

    if(mType == eBillboardType_Axis)
    {
        UpdateBoundingVolumeSize();
        SetTransformUpdated();
    }
}

//-----------------------------------------------------------------------

void cBillboard::SetColor(const cColor &aColor)
{
    if(mColor == aColor)
    {
        return;
    }

    mColor = aColor;

    float *pColors = mpVtxBuffer->GetFloatArray(eVertexBufferElement_Color0);

    for(int i = 0; i < 4; ++i)
    {
        pColors[0] = mColor.r * mfHaloAlpha;
        pColors[1] = mColor.g * mfHaloAlpha;
        pColors[2] = mColor.b * mfHaloAlpha;
        pColors[3] = mColor.a * mfHaloAlpha;
        pColors += 4;
    }

    mpVtxBuffer->UpdateData(eVertexElementFlag_Color0, false);
}

//-----------------------------------------------------------------------

void cBillboard::SetHaloAlpha(float afX)
{
    if(mfHaloAlpha == afX)
    {
        return;
    }

    mfHaloAlpha = afX;

    float *pColors = mpVtxBuffer->GetFloatArray(eVertexBufferElement_Color0);

    for(int i = 0; i < 4; ++i)
    {
        pColors[0] = mColor.r * mfHaloAlpha;
        pColors[1] = mColor.g * mfHaloAlpha;
        pColors[2] = mColor.b * mfHaloAlpha;
        pColors[3] = mColor.a * mfHaloAlpha;
        pColors += 4;
    }

    mpVtxBuffer->UpdateData(eVertexElementFlag_Color0, false);
}

//-----------------------------------------------------------------------

void cBillboard::SetForwardOffset(float afOffset)
{
    if(mfForwardOffset == afOffset)
    {
        return;
    }

    mfForwardOffset = afOffset;

    UpdateBoundingVolumeSize();
    SetTransformUpdated();
}

//-----------------------------------------------------------------------

void cBillboard::SetMaterial(cMaterial * apMaterial)
{
    mpMaterial = apMaterial;
}

//-----------------------------------------------------------------------

cMatrixf *cBillboard::GetModelMatrix(cFrustum *apFrustum)
{
    if(apFrustum == NULL)
    {
        return &GetWorldMatrix();
    }

    //////////////////////
    // Fixed Axis
    if(mType == eBillboardType_FixedAxis)
    {
        return &GetWorldMatrix();
    }

    //////////////////////
    // Set up for all rotating billboards
    m_mtxTempTransform = GetWorldMatrix();
    cVector3f vForward, vRight, vUp;

    cVector3f vCameraForward = apFrustum->GetOrigin() - GetWorldPosition();
    vCameraForward.Normalize();

    //////////////////////
    // Point
    if(mType == eBillboardType_Point)
    {
        vForward = vCameraForward;
        vRight = cMath::Vector3Cross(apFrustum->GetViewMatrix().GetUp(), vForward);
        vUp = cMath::Vector3Cross(vForward, vRight);
    }
    //////////////////////
    // Axis
    else if(mType == eBillboardType_Axis)
    {
        vUp = cMath::MatrixMul(GetWorldMatrix().GetRotation(), mvAxis);
        vUp.Normalize();

        if(vUp == vCameraForward)
        {
            vRight = cMath::Vector3Cross(vUp, vCameraForward);
            Warning("Billboard Right vector is not correct! Contact programmer!\n");
        }
        else
        {
            vRight = cMath::Vector3Cross(vUp, vCameraForward);
        }

        vRight.Normalize();
        vForward = cMath::Vector3Cross(vRight, vUp);

        //vForward.Normalize();
        //vUp.Normalize();
    }

    if(mfForwardOffset != 0)
    {
        cVector3f vPos = m_mtxTempTransform.GetTranslation();
        vPos +=  vCameraForward * mfForwardOffset;
        m_mtxTempTransform.SetTranslation(vPos);
    }

    //Set right vector
    m_mtxTempTransform.m[0][0] = vRight.x;
    m_mtxTempTransform.m[1][0] = vRight.y;
    m_mtxTempTransform.m[2][0] = vRight.z;

    //Set up vector
    m_mtxTempTransform.m[0][1] = vUp.x;
    m_mtxTempTransform.m[1][1] = vUp.y;
    m_mtxTempTransform.m[2][1] = vUp.z;

    //Set forward vector
    m_mtxTempTransform.m[0][2] = vForward.x;
    m_mtxTempTransform.m[1][2] = vForward.y;
    m_mtxTempTransform.m[2][2] = vForward.z;

    return &m_mtxTempTransform;
}

//-----------------------------------------------------------------------

int cBillboard::GetMatrixUpdateCount()
{
    return GetTransformUpdateCount();
}

//-----------------------------------------------------------------------


bool cBillboard::IsVisible()
{
    if(mColor.r <= 0 && mColor.g <= 0 && mColor.b <= 0)
    {
        return false;
    }

    return mbIsVisible;
}

bool cBillboard::IsFullyTranslucent()
{
    if(mbIsHalo && mfHaloAlpha <= 0.0f || mColor.a <= 0)
    {
        return true;
    }
    else
    {
        return false;
    }
}

//-----------------------------------------------------------------------

void cBillboard::SetIsHalo(bool abX)
{
    mbIsHalo = abX;

    //Never reuse results from before the halo was (re)enabled
    mbHaloHasSamples = false;

    if(mbIsHalo)
    {
        mfHaloAlpha = 1; //THis is to make sure that the new alpha is set to the mesh.
        SetHaloAlpha(0);

        //Create source bv
        if(mpHaloSourceBV == NULL)
        {
            mpHaloSourceBV = hplNew(cBoundingVolume, ());
        }
    }
    else
    {
        //Delete source bv
        if(mpHaloSourceBV)
        {
            hplDelete(mpHaloSourceBV);
            mpHaloSourceBV = NULL;
        }
    }
}

//-----------------------------------------------------------------------

void cBillboard::SetHaloSourceSize(const cVector3f &avSize)
{
    mvHaloSourceSize = avSize;

    mbHaloSizeUpdated = true;
}

//-----------------------------------------------------------------------

bool cBillboard::UsesOcclusionQuery()
{
    return mbIsHalo;
}

//-----------------------------------------------------------------------

void cBillboard::AssignOcclusionQuery(iRenderer *apRenderer)
{
    if(mbIsHalo == false)
    {
        return;
    }

    m_mtxHaloOcclusionMatrix = cMath::MatrixScale(mvHaloSourceSize);
    m_mtxHaloOcclusionMatrix = cMath::MatrixMul(GetWorldMatrix(), m_mtxHaloOcclusionMatrix);

    iVertexBuffer *pShapeVtx = apRenderer->GetShapeBoxVertexBuffer();

    //The view model (e.g. the lantern in the player's hand) is drawn in front of the world,
    //so the world must not hide its halo either.
    bool bDepthTest = FindRenderInterpCamera() == NULL;
    apRenderer->AssignOcclusionObject(this, 0, pShapeVtx, &m_mtxHaloOcclusionMatrix, bDepthTest);
    apRenderer->AssignOcclusionObject(this, 1, pShapeVtx, &m_mtxHaloOcclusionMatrix, false);
}

//-----------------------------------------------------------------------

bool cBillboard::RetrieveOcculsionQuery(iRenderer *apRenderer)
{
    if(mbIsHalo == false)
    {
        return  true;
    }

    int lSamples = 0;
    int lMaxSamples = 0;

    ////////////////////////////
    // Reflections have their own queries and are rare, just wait like vanilla does.
    // Their results must not end up in the main view's cached pair.
    if(apRenderer->IsRenderingReflection())
    {
        lSamples = apRenderer->RetrieveOcclusionObjectSamples(this, 0);
        lMaxSamples = apRenderer->RetrieveOcclusionObjectSamples(this, 1);
    }
    ////////////////////////////
    // Main view: never wait for the GPU, that made the game hitch on slow cards. Use this
    // frame's results if both are in, otherwise keep the queries and use the newest pair of an
    // earlier frame. Both values must always come from the same frame, mixing them makes the
    // halo flicker or shine through walls.
    else
    {
        const int lFrame = iRenderer::GetRenderFrameCount();

        int lNewSamples = 0;
        int lNewMaxSamples = 0;
        int lNewFrame = lFrame;
        bool bGotSamples = apRenderer->TryRetrieveOcclusionObjectSamples(this, 0, lNewSamples);
        bool bGotMaxSamples = apRenderer->TryRetrieveOcclusionObjectSamples(this, 1, lNewMaxSamples);
        bool bGotBoth = bGotSamples && bGotMaxSamples;
        if(bGotBoth == false)
        {
            apRenderer->KeepLateOcclusionObjects(this);
            bGotBoth = apRenderer->RetrieveLateOcclusionPair(this, lNewSamples, lNewMaxSamples, lNewFrame);
        }

        if(bGotBoth && (mbHaloHasSamples == false || lNewFrame > mlHaloSamplesFrame || lFrame < mlHaloSamplesFrame))
        {
            mlHaloSamples = lNewSamples;
            mlHaloMaxSamples = lNewMaxSamples;
            mlHaloSamplesFrame = lNewFrame;
            mbHaloHasSamples = true;
        }

        //No usable pair: first frames of the halo, or it was not rendered for a while (went out
        //of view, room change, map load, menu...). The old view says nothing about the current
        //one, so leave the halo out until the first result is in, usually one or two frames.
        const int kMaxStaleFrames = 6;
        if(mbHaloHasSamples == false || lFrame - mlHaloSamplesFrame > kMaxStaleFrames || lFrame < mlHaloSamplesFrame)
        {
            SetHaloAlpha(0);
            return false;
        }

        lSamples = mlHaloSamples;
        lMaxSamples = mlHaloMaxSamples;
    }

    ////////////////////////////
    // Samples are visible
    if(lMaxSamples > 0)
    {
        ///////////////////////
        //Calculate the alpha
        float fAlpha = (float)lSamples / (float)lMaxSamples;

        ///////////////////////
        //Check if inside screen
        cFrustum *pFrustum = apRenderer->GetCurrentFrustum();

        //Update bv size
        if(mbHaloSizeUpdated)
        {
            mpHaloSourceBV->SetSize(mvHaloSourceSize);
            mbHaloSizeUpdated = false;
        }

        //Update bv transform
        if(mlHaloBVMatrixCount != GetTransformUpdateCount())
        {
            mpHaloSourceBV->SetTransform(GetWorldMatrix());
            mlHaloBVMatrixCount = GetTransformUpdateCount();
        }


        //Get the screen clip rect and see how much is inside screen.
        cVector3f vMin, vMax;
        if(cMath::GetNormalizedClipRectFromBV(vMin, vMax, *mpHaloSourceBV, pFrustum, 0))
        {
            cVector3f vTotalSize = vMax - vMin;

            if(vMin.x < -1)
            {
                vMin.x = -1;
            }
            if(vMin.y < -1)
            {
                vMin.y = -1;
            }
            if(vMax.x > 1)
            {
                vMax.x = 1;
            }
            if(vMax.y > 1)
            {
                vMax.y = 1;
            }

            cVector3f vInsideSize = vMax - vMin;

            float fInsideArea = vInsideSize.x * vInsideSize.y;
            float fTotalArea = vTotalSize.x * vTotalSize.y;

            if(fTotalArea > 0)
            {
                fAlpha *= fInsideArea / fTotalArea;
            }
            else
            {
                fAlpha = 0;
            }


            SetHaloAlpha(cMath::Clamp(fAlpha, 0.0f, 1.0f));
            return fAlpha > 0.0f;
        }
        else
        {
            SetHaloAlpha(0);
            return false;
        }
    }
    ////////////////////////////
    // No Samples are visible
    else
    {
        SetHaloAlpha(0);
        return false;
    }
}

//-----------------------------------------------------------------------


//////////////////////////////////////////////////////////////////////////
// PRIVATE METHODS
//////////////////////////////////////////////////////////////////////////


//-----------------------------------------------------------------------

/**
 * The bounding volume is used for frustum and occlusion culling, so it must hold the quad
 * however it is turned when drawn (see GetModelMatrix), or the billboard pops in and out.
 */
void cBillboard::UpdateBoundingVolumeSize()
{
    //Fixed axis: drawn exactly with the world matrix, no offset.
    if(mType == eBillboardType_FixedAxis)
    {
        mBoundingVolume.SetSize(cVector3f(mvSize.x, mvSize.y, mvSize.x));
        return;
    }

    //The quad is moved towards the camera, which can be any direction.
    float fOffset = 2 * cMath::Abs(mfForwardOffset);

    //Axis around the local up: only turns around it, the width covers every turn.
    if(mType == eBillboardType_Axis && mvAxis == cVector3f(0, 1, 0))
    {
        mBoundingVolume.SetSize(cVector3f(mvSize.x + fOffset, mvSize.y + fOffset, mvSize.x + fOffset));
        return;
    }

    //Point (faces the camera, so also tilts when looking up or down) or any other axis:
    //every corner is half the diagonal away from the center, whatever the rotation.
    float fDiagonal = sqrt(mvSize.x * mvSize.x + mvSize.y * mvSize.y);
    mBoundingVolume.SetSize(fDiagonal + fOffset);
}

//-----------------------------------------------------------------------



//-----------------------------------------------------------------------

}
