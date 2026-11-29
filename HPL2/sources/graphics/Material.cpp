#include "graphics/Material.h"
#include "scene/RenderInterpolation.h"

#include <cmath>

#include "system/LowLevelSystem.h"
#include "system/String.h"

#include "resources/Resources.h"
#include "resources/TextureManager.h"
#include "resources/ImageManager.h"
#include "resources/GpuShaderManager.h"

#include "graphics/GPUShader.h"
#include "graphics/GPUProgram.h"
#include "graphics/MaterialType.h"

#include "math/Math.h"


namespace hpl
{

bool cMaterial::mbDestroyTypeSpecifics = true;

//////////////////////////////////////////////////////////////////////////
// CONSTRUCTORS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

cMaterial::cMaterial(const tString& asName, const tWString& asFullPath, cGraphics *apGraphics, cResources *apResources, iMaterialType *apType)
    : iResourceBase(asName, asFullPath, 0)
{
    mpGraphics = apGraphics;
    mpResources = apResources;

    mpType = NULL;
    mpVars = NULL;
    SetType(apType);

    mbAutoDestroyTextures = true;

    mlRenderFrameCount = -1;

    mbHasRefraction = false;
    mlRefractionTextureUnit = 0;
    mbUseRefractionEdgeCheck = false;

    mbHasWorldReflection = false;
    mlWorldReflectionTextureUnit = 0;
    mbWorldReflectionOcclusionTest = true;
    mfMaxReflectionDistance = 0;

    mbHasTranslucentIllumination = false; //If the material is translucent and also need an extra additive pass.

    mbLargeTransperantSurface = false;

    mbUseAlphaDissolveFilter = false;

    mbAffectedByFog = true;

    for(int i = 0; i < eMaterialRenderMode_LastEnum; ++i)
    {
        mbHasSpecificSettings[i] = false;
        mbHasObjectSpecificsSettings[i] = false;
    }

    mfAnimTime = 0;
    m_mtxUV = cMatrixf::Identity;
    mbHasUvAnimation = false;

    ////////////////////////
    // Set up variables
    for(int i = 0; i < eMaterialTexture_LastEnum; ++i)
    {
        mvTextures[i] = NULL;
    }
    for(int j = 0; j < 3; ++j)
        for(int i = 0; i < eMaterialRenderMode_LastEnum; ++i)
        {
            mvPrograms[j][i] = NULL;
            mvSkeletonProgramTried[j][i] = false;
        }
    for(int i = 0; i < eMaterialRenderMode_LastEnum; ++i)
        for(int j = 0; j < kMaxTextureUnits; ++j)
        {
            mvTextureInUnit[i][j] = NULL;
        }


    ///////////////////////
    //Set up depending in type
    if(mpType->IsTranslucent())
    {
        mBlendMode = eMaterialBlendMode_Add;
    }
    else
    {
        mBlendMode = eMaterialBlendMode_None;
    }
    mAlphaMode = eMaterialAlphaMode_Solid;
    mbDepthTest = true;
    mbIsMissingPlaceholder = false;

}

//-----------------------------------------------------------------------

cMaterial::~cMaterial()
{
    if(mpVars)
    {
        hplDelete(mpVars);
    }

    if(mbDestroyTypeSpecifics && mpType)
    {
        // Destroy all programs
        for(int i = 0; i < eMaterialRenderMode_LastEnum; ++i)
            for(int j = 0; j < 3; ++j)
            {
                if(mvPrograms[j][i])
                {
                    mpType->DestroyProgram(this, (eMaterialRenderMode)i, mvPrograms[j][i], j);
                }
            }
    }

    ////////////////////////
    // Destroy all textures
    if(mbAutoDestroyTextures)
    {
        for(int i = 0; i < eMaterialTexture_LastEnum; ++i)
        {
            if(mvTextures[i])
            {
                mpResources->GetTextureManager()->Destroy(mvTextures[i]);
            }
        }
    }
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PUBLIC METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

void cMaterial::SetType(iMaterialType* apType)
{
    if(mpType == apType)
    {
        return;
    }

    mpType = apType;

    if(mpVars)
    {
        hplDelete(mpVars);
    }
    if(mpType)
    {
        mpVars = mpType->CreateSpecificVariables();
    }
}

//-----------------------------------------------------------------------

iGpuProgram *cMaterial::GetSkeletonProgram(eMaterialRenderMode aRenderMode, char alSkeleton)
{
    if(alSkeleton < 1 || alSkeleton > 2)
    {
        return NULL;
    }
    if(mvSkeletonProgramTried[alSkeleton][aRenderMode] == false)
    {
        mvSkeletonProgramTried[alSkeleton][aRenderMode] = true;
        if(mpType && mpType->SupportsHWSkinning())
        {
            mvPrograms[alSkeleton][aRenderMode] = mpType->GetGpuProgram(this, aRenderMode, alSkeleton);
        }
    }
    return mvPrograms[alSkeleton][aRenderMode];
}

//-----------------------------------------------------------------------

void cMaterial::Compile()
{
    ////////////////////////
    //Reset some settings before compiling
    for(int i = 0; i < eMaterialRenderMode_LastEnum; ++i)
    {
        mbHasSpecificSettings[i] = false;
        mbHasObjectSpecificsSettings[i] = false;
    }

    ///////////////////
    // Get the programs
    for(int i = 0; i < eMaterialRenderMode_LastEnum; ++i)
        for(int j = 0; j < 3; ++j)
        {
            iGpuProgram *pPrevProg = mvPrograms[j][i];
            //Skinned programs are only made for materials that are used on skinned meshes
            mvPrograms[j][i] = j == 0 ? mpType->GetGpuProgram(this, (eMaterialRenderMode)i, 0) : NULL;
            mvSkeletonProgramTried[j][i] = false;

            //Destroy any previous program (this is so recompilations work with program count!)
            if(pPrevProg)
            {
                mpType->DestroyProgram(this, (eMaterialRenderMode)i, pPrevProg, j);
            }
        }

    ///////////////////
    // Compile texture lookup
    for(int i = 0; i < eMaterialRenderMode_LastEnum; ++i)
        for(int j = 0; j < kMaxTextureUnits; ++j)
        {
            mvTextureInUnit[i][j] = mpType->GetTextureForUnit(this, (eMaterialRenderMode)i, j);
        }

    ///////////////////
    // Type specifics
    mpType->CompileMaterialSpecifics(this);
}

//-----------------------------------------------------------------------

void cMaterial::SetTexture(eMaterialTexture aType, iTexture *apTexture)
{
    mvTextures[aType] = apTexture;
}

//-----------------------------------------------------------------------

iTexture *cMaterial::GetTexture(eMaterialTexture aType)
{
    return mvTextures[aType];
}

//-----------------------------------------------------------------------

cResourceVarsObject *cMaterial::GetVarsObject()
{
    cResourceVarsObject* pVarsObject = hplNew(cResourceVarsObject, ());
    mpType->GetVariableValues(this, pVarsObject);

    return pVarsObject;
}

//-----------------------------------------------------------------------

void cMaterial::LoadVariablesFromVarsObject(cResourceVarsObject* apVarsObject)
{
    mpType->LoadVariables(this, apVarsObject);
}

//-----------------------------------------------------------------------

void cMaterial::SetBlendMode(eMaterialBlendMode aBlendMode)
{
    if(mpType->IsTranslucent() == false)
    {
        return;
    }

    mBlendMode = aBlendMode;
}

void cMaterial::SetAlphaMode(eMaterialAlphaMode aAlphaMode)
{
    //if(mpType->IsTranslucent()) return;

    mAlphaMode = aAlphaMode;
}

void cMaterial::SetDepthTest(bool abDepthTest)
{
    if(mpType->IsTranslucent() == false)
    {
        return;
    }

    mbDepthTest = abDepthTest;
}

//-----------------------------------------------------------------------

void cMaterial::UpdateBeforeRendering(double adFixedDelta)
{
    if(mbHasUvAnimation)
    {
        UpdateAnimations(adFixedDelta);
    }
}

//-----------------------------------------------------------------------

void cMaterial::AddUvAnimation(eMaterialUvAnimation aType, float afSpeed, float afAmp, eMaterialAnimationAxis aAxis)
{
    mvUvAnimations.push_back(cMaterialUvAnimation(aType, afSpeed, afAmp, aAxis));

    mbHasUvAnimation = true;
}

//-----------------------------------------------------------------------

void cMaterial::ClearUvAnimations()
{
    mvUvAnimations.clear();

    mbHasUvAnimation = false;

    m_mtxUV = cMatrixf::Identity;
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PRIVATE METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

static cVector3f GetAxisVector(eMaterialAnimationAxis aAxis)
{
    switch(aAxis)
    {
    case eMaterialAnimationAxis_X:
        return cVector3f(1, 0, 0);
    case eMaterialAnimationAxis_Y:
        return cVector3f(0, 1, 0);
    case eMaterialAnimationAxis_Z:
        return cVector3f(0, 0, 1);
    }
    return 0;
}

//-----------------------------------------------------------------------

void cMaterial::UpdateAnimations(double adFixedDelta)
{
    m_mtxUV = cMatrixf::Identity;

    //Animation time is simulated game time at the moment the frame represents.
    //This is smooth at any frame rate and follows the game speed (fast forward, slow motion),
    //instead of the old real-time accumulation.
    const double dTime = cRenderInterpolation::GetRenderGameTime();
    mfAnimTime = (float)dTime;

    for(size_t i = 0; i < mvUvAnimations.size(); ++i)
    {
        cMaterialUvAnimation *pAnim = &mvUvAnimations[i];

        ///////////////////////////
        // Translate
        if(pAnim->mType == eMaterialUvAnimation_Translate)
        {
            cVector3f vDir = GetAxisVector(pAnim->mAxis);

            //Wrap at whole texture repeats, so precision does not degrade over a long session.
            float fOffset = (float)fmod((double)pAnim->mfSpeed * dTime, 1.0);

            cMatrixf mtxAdd = cMath::MatrixTranslate(vDir * fOffset);
            m_mtxUV = cMath::MatrixMul(m_mtxUV, mtxAdd);
        }
        ///////////////////////////
        // Sin
        else if(pAnim->mType == eMaterialUvAnimation_Sin)
        {
            cVector3f vDir = GetAxisVector(pAnim->mAxis);

            float fSin = (float)sin(dTime * (double)pAnim->mfSpeed);

            cMatrixf mtxAdd = cMath::MatrixTranslate(vDir * fSin * pAnim->mfAmp);
            m_mtxUV = cMath::MatrixMul(m_mtxUV, mtxAdd);
        }
        ///////////////////////////
        // Rotate
        else if(pAnim->mType == eMaterialUvAnimation_Rotate)
        {
            cVector3f vDir = GetAxisVector(pAnim->mAxis);

            float fAngle = (float)fmod((double)pAnim->mfSpeed * dTime, 2.0 * 3.14159265358979323846);

            cMatrixf mtxRot = cMath::MatrixRotate(vDir * fAngle, eEulerRotationOrder_XYZ);
            m_mtxUV = cMath::MatrixMul(m_mtxUV, mtxRot);
        }
    }
}

//-----------------------------------------------------------------------

}
