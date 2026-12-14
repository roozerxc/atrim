#include "graphics/MaterialType_Water.h"

#include "system/LowLevelSystem.h"
#include "system/PreprocessParser.h"

#include "resources/Resources.h"

#include "math/Math.h"
#include "math/Frustum.h"

#include "scene/World.h"

#include "graphics/Graphics.h"
#include "graphics/Material.h"
#include "graphics/GPUShader.h"
#include "graphics/GPUProgram.h"
#include "graphics/LowLevelGraphics.h"
#include "graphics/ProgramComboManager.h"
#include "graphics/Renderable.h"
#include "graphics/Renderer.h"



namespace hpl
{

//////////////////////////////////////////////////////////////////////////
// DEFINES
//////////////////////////////////////////////////////////////////////////

//------------------------------
// Variables
//------------------------------
#define kVar_avTimePhases                        0
#define kVar_afRefractionScale                    1
#define kVar_a_mtxInvViewRotation                2
#define kVar_avReflectionMapSizeMul                3
#define kVar_avFresnelBiasPow                    4
#define kVar_avReflectionFadeStartAndLength        5
#define kVar_afWaveAmplitude                    6
#define kVar_afWaveFreq                            7
#define kVar_avFogStartAndLength                8
#define kVar_avFogColor                            9
#define kVar_afFalloffExp                        10
#define kVar_afFogExpActive                     11
#define kVar_avFogExpParams                     12
#define kVar_avViewSpaceUp                      13

//------------------------------
//Diffuse Features and data
//------------------------------
#define eFeature_Diffuse_Reflection                eFlagBit_0
#define eFeature_Diffuse_CubeMapReflection        eFlagBit_1
#define eFeature_Diffuse_ReflectionFading        eFlagBit_2
#define eFeature_Diffuse_Fog                    eFlagBit_3

#define kDiffuseFeatureNum 4

static cProgramComboFeature vDiffuseFeatureVec[] =
{
    cProgramComboFeature("UseReflection", kPC_FragmentBit),
    cProgramComboFeature("UseCubeMapReflection", kPC_FragmentBit, eFeature_Diffuse_Reflection),
    cProgramComboFeature("UseReflectionFading", kPC_FragmentBit, eFeature_Diffuse_Reflection),
    cProgramComboFeature("UseFog", kPC_FragmentBit | kPC_VertexBit),
};

//////////////////////////////////////////////////////////////////////////
// TRANSLUCENT
//////////////////////////////////////////////////////////////////////////

//--------------------------------------------------------------------------

cMaterialType_Water::cMaterialType_Water(cGraphics *apGraphics, cResources *apResources) : iMaterialType(apGraphics, apResources)
{
    mbIsTranslucent = true;

    AddUsedTexture(eMaterialTexture_Diffuse);
    AddUsedTexture(eMaterialTexture_NMap);
    AddUsedTexture(eMaterialTexture_CubeMap);


    AddVarFloat("RefractionScale", 0.1f, "The amount reflection and refraction is offset by ripples in water.");
    AddVarFloat("FresnelBias", 0.2f, "Bias for Fresnel term. values: 0-1. Higher means that more of reflection is seen when looking straight at water.");
    AddVarFloat("FresnelPow", 8.0f, "The higher the 'sharper' the reflection is, meaning that it is only clearly seen at sharp angles.");
    AddVarFloat("WaveSpeed", 1.0f, "The speed of the waves.");
    AddVarFloat("WaveAmplitude", 1.0f, "The size of the waves.");
    AddVarFloat("WaveFreq", 1.0f, "The frequency of the waves.");
    AddVarFloat("ReflectionFadeStart", 0, "Where the reflection starts fading.");
    AddVarFloat("ReflectionFadeEnd", 0, "Where the reflection stops fading. 0 or less means no fading.");

    AddVarBool("HasReflection", true, "If a reflection should be shown or not.");
    AddVarBool("OcclusionCullWorldReflection", true, "If occlusion culling should be used on reflection.");
    AddVarBool("LargeSurface", true, "If the water will cover a large surface and will need special sorting when rendering other transperant objects.");

    mbHasTypeSpecifics[eMaterialRenderMode_Diffuse] = true;
    mbHasTypeSpecifics[eMaterialRenderMode_DiffuseFog] = true;
}

cMaterialType_Water::~cMaterialType_Water()
{
}

//--------------------------------------------------------------------------

void cMaterialType_Water::DestroyProgram(cMaterial *apMaterial, eMaterialRenderMode aRenderMode, iGpuProgram* apProgram, char alSkeleton)
{
    mpProgramManager->DestroyGeneratedProgram(eMaterialRenderMode_Diffuse, apProgram);
}

//--------------------------------------------------------------------------

void cMaterialType_Water::LoadData()
{
    /////////////////////////////
    // Load Diffuse programs
    cParserVarContainer defaultVars;
    defaultVars.Add("UseUv");
    defaultVars.Add("UseNormals");
    defaultVars.Add("UseVertexPosition");
    defaultVars.Add("UseRefractionEdgeCheck");
    defaultVars.Add("UseNormals");
    defaultVars.Add("UseNormalMapping");
    if(iRenderer::GetRefractionEnabled())
    {
        defaultVars.Add("UseRefraction");
    }

    mpProgramManager->SetupGenerateProgramData(    eMaterialRenderMode_Diffuse, "Diffuse", "deferred_base_vtx.glsl", "water_surface_frag.glsl",
            vDiffuseFeatureVec, kDiffuseFeatureNum, defaultVars);


    ////////////////////////////////
    //Set up variable ids
    mpProgramManager->AddGenerateProgramVariableId("avTimePhases", kVar_avTimePhases, eMaterialRenderMode_Diffuse);
    mpProgramManager->AddGenerateProgramVariableId("afRefractionScale", kVar_afRefractionScale, eMaterialRenderMode_Diffuse);
    mpProgramManager->AddGenerateProgramVariableId("a_mtxInvViewRotation", kVar_a_mtxInvViewRotation, eMaterialRenderMode_Diffuse);
    mpProgramManager->AddGenerateProgramVariableId("avReflectionMapSizeMul", kVar_avReflectionMapSizeMul, eMaterialRenderMode_Diffuse);
    mpProgramManager->AddGenerateProgramVariableId("avFresnelBiasPow", kVar_avFresnelBiasPow, eMaterialRenderMode_Diffuse);
    mpProgramManager->AddGenerateProgramVariableId("avReflectionFadeStartAndLength", kVar_avReflectionFadeStartAndLength, eMaterialRenderMode_Diffuse);
    mpProgramManager->AddGenerateProgramVariableId("afWaveAmplitude", kVar_afWaveAmplitude, eMaterialRenderMode_Diffuse);
    mpProgramManager->AddGenerateProgramVariableId("afWaveFreq", kVar_afWaveFreq, eMaterialRenderMode_Diffuse);

    mpProgramManager->AddGenerateProgramVariableId("avFogStartAndLength", kVar_avFogStartAndLength, eMaterialRenderMode_Diffuse);
    mpProgramManager->AddGenerateProgramVariableId("avFogColor", kVar_avFogColor, eMaterialRenderMode_Diffuse);
    mpProgramManager->AddGenerateProgramVariableId("afFalloffExp", kVar_afFalloffExp, eMaterialRenderMode_Diffuse);
    mpProgramManager->AddGenerateProgramVariableId("afFogExpActive", kVar_afFogExpActive, eMaterialRenderMode_Diffuse);
    mpProgramManager->AddGenerateProgramVariableId("avFogExpParams", kVar_avFogExpParams, eMaterialRenderMode_Diffuse);
    mpProgramManager->AddGenerateProgramVariableId("avViewSpaceUp", kVar_avViewSpaceUp, eMaterialRenderMode_Diffuse);

}
void cMaterialType_Water::DestroyData()
{
    mpProgramManager->DestroyShadersAndPrograms();
}

//--------------------------------------------------------------------------

iTexture *cMaterialType_Water::GetTextureForUnit(cMaterial *apMaterial, eMaterialRenderMode aRenderMode, int alUnit)
{
    ////////////////////////////
    //Z
    if(aRenderMode == eMaterialRenderMode_Z)
    {
        switch(alUnit)
        {
        case 0:
            return apMaterial->GetTexture(eMaterialTexture_Diffuse);
        }
    }
    ////////////////////////////
    //Diffuse
    else if(aRenderMode == eMaterialRenderMode_Diffuse || aRenderMode == eMaterialRenderMode_DiffuseFog)
    {
        cMaterialType_Water_Vars *pVars = static_cast<cMaterialType_Water_Vars *>(apMaterial->GetVars());

        switch(alUnit)
        {
        case 0:
            return apMaterial->GetTexture(eMaterialTexture_Diffuse);
        case 1:
            return apMaterial->GetTexture(eMaterialTexture_NMap);
        case 2:
            if(iRenderer::GetRefractionEnabled())
            {
                return mpGraphics->GetRenderer(eRenderer_Main)->GetRefractionTexture();
            }
            else
            {
                return NULL;
            }
        case 3:
            if(iRenderer::GetRefractionEnabled())
            {
                if(apMaterial->GetTexture(eMaterialTexture_CubeMap))
                {
                    return apMaterial->GetTexture(eMaterialTexture_CubeMap);
                }
                else
                {
                    return mpGraphics->GetRenderer(eRenderer_Main)->GetReflectionTexture();
                }
            }
            else
            {
                return NULL;
            }
        }
    }

    return NULL;
}

//--------------------------------------------------------------------------

iTexture *cMaterialType_Water::GetSpecialTexture(cMaterial *apMaterial, eMaterialRenderMode aRenderMode, iRenderer *apRenderer, int alUnit)
{
    return NULL;
}

//--------------------------------------------------------------------------

iGpuProgram *cMaterialType_Water::GetGpuProgram(cMaterial *apMaterial, eMaterialRenderMode aRenderMode, char alSkeleton)
{
    ////////////////////////////
    //Z
    if(aRenderMode == eMaterialRenderMode_Z)
    {
        return NULL;
    }
    ////////////////////////////
    //Diffuse
    else if(aRenderMode == eMaterialRenderMode_Diffuse || aRenderMode == eMaterialRenderMode_DiffuseFog)
    {
        cMaterialType_Water_Vars *pVars = static_cast<cMaterialType_Water_Vars *>(apMaterial->GetVars());

        tFlag lFlags = 0;

        if(iRenderer::GetRefractionEnabled())
        {
            if(pVars->mbHasReflection)
            {
                lFlags |= eFeature_Diffuse_Reflection;
            }
            if(apMaterial->GetTexture(eMaterialTexture_CubeMap))
            {
                lFlags |= eFeature_Diffuse_CubeMapReflection;
            }
        }

        if(pVars->mfReflectionFadeEnd > 0)
        {
            lFlags |= eFeature_Diffuse_ReflectionFading;
        }
        if(aRenderMode == eMaterialRenderMode_DiffuseFog)
        {
            lFlags |= eFeature_Diffuse_Fog;
        }

        return mpProgramManager->GenerateProgram(eMaterialRenderMode_Diffuse, lFlags);
    }

    return NULL;
}

//--------------------------------------------------------------------------

void cMaterialType_Water::SetupTypeSpecificData(eMaterialRenderMode aRenderMode, iGpuProgram* apProgram, iRenderer *apRenderer)
{
    ////////////////////////////
    //Diffuse
    if(aRenderMode == eMaterialRenderMode_Diffuse)
    {

    }
}

//--------------------------------------------------------------------------

void cMaterialType_Water::SetupMaterialSpecificData(eMaterialRenderMode aRenderMode, iGpuProgram* apProgram, cMaterial *apMaterial, iRenderer *apRenderer)
{
    ////////////////////////////
    //Diffuse
    if(aRenderMode == eMaterialRenderMode_Diffuse || aRenderMode == eMaterialRenderMode_DiffuseFog)
    {
        cMaterialType_Water_Vars *pVars = static_cast<cMaterialType_Water_Vars *>(apMaterial->GetVars());

        ////////////////////////////
        // General
        // Time is wrapped here in double precision, so the shader only ever gets small values
        // and the waves stay smooth no matter how long the game has been running.
        // The shader used to compute these from a raw float time (afT):
        //   layer 1: scroll = t*0.01,   phase = t*0.8  + scroll*freq
        //   layer 2: scroll = t*-0.012, phase = t*-2.6 + scroll*freq*1.2
        // Phases repeat every 2*pi and scrolls every 1.0 (repeating texture), so the result is identical.
        const double k2Pi = 6.283185307179586;
        const float fWaveFreq = pVars->mfWaveFreq * 10.0f;
        const double dT = apRenderer->GetTimeCount() * (double)pVars->mfWaveSpeed;
        const double dScroll1 = dT * 0.01;
        const double dScroll2 = dT * -0.012;
        const double dPhase1 = dT * 0.8 + dScroll1 * (double)fWaveFreq;
        const double dPhase2 = dT * -2.6 + dScroll2 * (double)fWaveFreq * 1.2;

        apProgram->SetVec4f(kVar_avTimePhases,
                            (float)fmod(dPhase1, k2Pi), (float)fmod(dPhase2, k2Pi),
                            (float)fmod(dScroll1, 1.0), (float)fmod(dScroll2, 1.0));
        apProgram->SetFloat(kVar_afRefractionScale, pVars->mfRefractionScale * (float)apRenderer->GetRenderTargetSize().x);
        apProgram->SetFloat(kVar_afWaveAmplitude, pVars->mfWaveAmplitude * 0.04f);
        apProgram->SetFloat(kVar_afWaveFreq, fWaveFreq);

        ////////////////////////////
        // Fog
        cWorld *pWorld = apRenderer->GetCurrentWorld();

        apProgram->SetVec2f(kVar_avFogStartAndLength, cVector2f(pWorld->GetFogStart(), pWorld->GetFogEnd() - pWorld->GetFogStart()));
        apProgram->SetColor4f(kVar_avFogColor, pWorld->GetFogColor());
        apProgram->SetFloat(kVar_afFalloffExp, pWorld->GetFogFalloffExp());

        //Exponential and height fog (used by Shader Model 3 programs)
        if(pWorld->GetExpFogActive())
        {
            cFrustum *pFrustum = apRenderer->GetCurrentFrustum();
            cVector3f vUp = cMath::MatrixMul3x3(pFrustum->GetViewMatrix(), cVector3f(0, 1, 0));
            vUp.Normalize();

            apProgram->SetFloat(kVar_afFogExpActive, 1.0f);
            apProgram->SetVec2f(kVar_avFogExpParams, pWorld->GetExpFogShaderParams(pFrustum->GetOrigin()));
            apProgram->SetVec3f(kVar_avViewSpaceUp, vUp);
        }
        else
        {
            apProgram->SetFloat(kVar_afFogExpActive, 0.0f);
        }

        //////////////////////////////
        //Reflection
        if(pVars->mbHasReflection && iRenderer::GetRefractionEnabled())
        {
            apProgram->SetVec2f(kVar_avFresnelBiasPow, cVector2f(pVars->mfFresnelBias, pVars->mfFresnelPow));

            //////////////////////////////
            //Cube map reflection
            if(apMaterial->GetTexture(eMaterialTexture_CubeMap))
            {
                cMatrixf mtxInvView = apRenderer->GetCurrentFrustum()->GetViewMatrix().GetTranspose();
                apProgram->SetMatrixf(kVar_a_mtxInvViewRotation, mtxInvView.GetRotation());
            }
            //////////////////////////////
            //World reflection
            else
            {
                apProgram->SetVec2f(kVar_avReflectionMapSizeMul, cVector2f(1.0f / (float)iRenderer::GetReflectionSizeDiv()) );
            }

            //////////////////////////////
            //Reflection fading
            if(pVars->mfReflectionFadeEnd > 0)
            {
                float fLength = pVars->mfReflectionFadeEnd - pVars->mfReflectionFadeStart;
                apProgram->SetVec2f(kVar_avReflectionFadeStartAndLength, cVector2f(-pVars->mfReflectionFadeStart, -fLength) );
            }
        }
    }
}

//--------------------------------------------------------------------------

void cMaterialType_Water::SetupObjectSpecificData(eMaterialRenderMode aRenderMode, iGpuProgram* apProgram, iRenderable *apObject, iRenderer *apRenderer)
{
}


//--------------------------------------------------------------------------

iMaterialVars *cMaterialType_Water::CreateSpecificVariables()
{
    cMaterialType_Water_Vars* pVars = hplNew(cMaterialType_Water_Vars, ());

    pVars->mbHasReflection = true;
    pVars->mfRefractionScale = 0.1f;
    pVars->mfFresnelBias = 0.2f;
    pVars->mfFresnelPow = 8.0f;

    return pVars;
}

//--------------------------------------------------------------------------

void cMaterialType_Water::LoadVariables(cMaterial *apMaterial, cResourceVarsObject *apVars)
{
    cMaterialType_Water_Vars *pVars = (cMaterialType_Water_Vars*)apMaterial->GetVars();
    if(pVars == NULL)
    {
        pVars = (cMaterialType_Water_Vars*)CreateSpecificVariables();
        apMaterial->SetVars(pVars);
    }

    pVars->mbHasReflection = apVars->GetVarBool("HasReflection", true);
    pVars->mfRefractionScale = apVars->GetVarFloat("RefractionScale", 0.1f);
    pVars->mfFresnelBias = apVars->GetVarFloat("FresnelBias", apVars->GetVarFloat("FrenselBias", 0.2f));
    pVars->mfFresnelPow = apVars->GetVarFloat("FresnelPow", apVars->GetVarFloat("FrenselPow", 8.0f));
    pVars->mfReflectionFadeStart = apVars->GetVarFloat("ReflectionFadeStart", 0);
    pVars->mfReflectionFadeEnd = apVars->GetVarFloat("ReflectionFadeEnd", 0);
    pVars->mfWaveSpeed = apVars->GetVarFloat("WaveSpeed", 1.0f);
    pVars->mfWaveAmplitude = apVars->GetVarFloat("WaveAmplitude", 1.0f);
    pVars->mfWaveFreq = apVars->GetVarFloat("WaveFreq", 1.0f);

    apMaterial->SetWorldReflectionOcclusionTest( apVars->GetVarBool("OcclusionCullWorldReflection", true));
    apMaterial->SetMaxReflectionDistance( apVars->GetVarFloat("ReflectionFadeEnd", 0.0f));
    apMaterial->SetLargeTransperantSurface( apVars->GetVarBool("LargeSurface", false));
}

//--------------------------------------------------------------------------

void cMaterialType_Water::GetVariableValues(cMaterial* apMaterial, cResourceVarsObject* apVars)
{
    cMaterialType_Water_Vars* pVars = (cMaterialType_Water_Vars*)apMaterial->GetVars();

    apVars->AddVarBool("HasReflection", pVars->mbHasReflection);
    apVars->AddVarFloat("RefractionScale", pVars->mfRefractionScale);
    apVars->AddVarFloat("FresnelBias", pVars->mfFresnelBias);
    apVars->AddVarFloat("FresnelPow", pVars->mfFresnelPow);
    apVars->AddVarFloat("ReflectionFadeStart", pVars->mfReflectionFadeStart);
    apVars->AddVarFloat("ReflectionFadeEnd", pVars->mfReflectionFadeEnd);
    apVars->AddVarFloat("WaveSpeed", pVars->mfWaveSpeed);
    apVars->AddVarFloat("WaveAmplitude", pVars->mfWaveAmplitude);
    apVars->AddVarFloat("WaveFreq", pVars->mfWaveFreq);

    apVars->AddVarBool("OcclusionCullWorldReflection", apMaterial->GetWorldReflectionOcclusionTest());
    apVars->AddVarBool("LargeSurface", apMaterial->GetLargeTransperantSurface());
}

//--------------------------------------------------------------------------

void cMaterialType_Water::CompileMaterialSpecifics(cMaterial *apMaterial)
{
    cMaterialType_Water_Vars *pVars = static_cast<cMaterialType_Water_Vars *>(apMaterial->GetVars());

    /////////////////////////////////////
    //Set if has specific variables
    apMaterial->SetHasSpecificSettings(eMaterialRenderMode_Diffuse, true);
    apMaterial->SetHasSpecificSettings(eMaterialRenderMode_DiffuseFog, true);


    /////////////////////////////////////
    //Set up the blend mode
    if(iRenderer::GetRefractionEnabled())
    {
        apMaterial->SetBlendMode(eMaterialBlendMode_None);
    }
    else
    {
        apMaterial->SetBlendMode(eMaterialBlendMode_Mul);
    }

    /////////////////////////////////////
    //Set up the refraction
    if(iRenderer::GetRefractionEnabled())
    {
        apMaterial->SetHasRefraction(true);
        apMaterial->SetUseRefractionEdgeCheck(true);
    }

    ///////////////////////////
    //Set up reflection
    if(pVars->mbHasReflection && iRenderer::GetRefractionEnabled())
    {
        if(apMaterial->GetTexture(eMaterialTexture_CubeMap) == NULL)
        {
            apMaterial->SetHasWorldReflection(true);
        }
    }
}

//--------------------------------------------------------------------------


}
