#include "graphics/PostEffect_ColorGrading.h"

#include "graphics/Graphics.h"
#include "resources/Resources.h"

#include "graphics/LowLevelGraphics.h"
#include "graphics/PostEffectComposite.h"
#include "graphics/FrameBuffer.h"
#include "graphics/Texture.h"
#include "graphics/GPUProgram.h"
#include "graphics/GPUShader.h"

#include "resources/TextureManager.h"
#include "resources/FileSearcher.h"

#include "system/PreprocessParser.h"
#include "system/String.h"

#include "math/Math.h"

namespace hpl
{

//////////////////////////////////////////////////////////////////////////
// PROGRAM VARS
//////////////////////////////////////////////////////////////////////////

#define kVar_afCrossFadeAlpha    0

//////////////////////////////////////////////////////////////////////////
// POST EFFECT BASE
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

cPostEffectType_ColorGrading::cPostEffectType_ColorGrading(cGraphics *apGraphics, cResources *apResources) : iPostEffectType("ColorGrading", apGraphics, apResources)
{
    ///////////////////////////
    // Load programs
    for(int i = 0; i < 2; ++i)
    {
        cParserVarContainer vars;
        vars.Add("UseUv");
        if(i == 1)
        {
            vars.Add("IsCrossFading");
        }

        mpProgram[i] = mpGraphics->CreateGpuProgramFromShaders("ColorGrading" + cString::ToString(i), "deferred_base_vtx.glsl",
                       "posteffect_color_grading_frag.glsl", &vars);
        if(i == 1 && mpProgram[i])
        {
            mpProgram[i]->GetVariableAsId("afCrossFadeAlpha", kVar_afCrossFadeAlpha);
        }
    }
}

//-----------------------------------------------------------------------

cPostEffectType_ColorGrading::~cPostEffectType_ColorGrading()
{

}

//-----------------------------------------------------------------------

iPostEffect *cPostEffectType_ColorGrading::CreatePostEffect(iPostEffectParams *apParams)
{
    return hplNew(cPostEffect_ColorGrading, (mpGraphics, mpResources, this));
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// POST EFFECT
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

cPostEffect_ColorGrading::cPostEffect_ColorGrading(cGraphics *apGraphics, cResources *apResources, iPostEffectType *apType) : iPostEffect(apGraphics, apResources, apType)
{
    mpSpecificType = static_cast<cPostEffectType_ColorGrading *>(mpType);

    mpLookUpTable[0] = NULL;
    mpLookUpTable[1] = NULL;
}

//-----------------------------------------------------------------------

cPostEffect_ColorGrading::~cPostEffect_ColorGrading()
{
    DestroyLookUpTables();
}

//-----------------------------------------------------------------------

void cPostEffect_ColorGrading::DestroyLookUpTables()
{
    for(tLookUpTableMapIt it = m_mapLookUpTables.begin(); it != m_mapLookUpTables.end(); ++it)
    {
        if(it->second)
        {
            mpResources->GetTextureManager()->Destroy(it->second);
        }
    }
    m_mapLookUpTables.clear();

    mpLookUpTable[0] = NULL;
    mpLookUpTable[1] = NULL;
}

//-----------------------------------------------------------------------

void cPostEffect_ColorGrading::OnSetParams()
{
    if(mParams.mbIsReinitialisation)
    {
        DestroyLookUpTables();
    }

    mpLookUpTable[0] = GetLookUpTable(mParams.msTextureFile1);
    mpLookUpTable[1] = GetLookUpTable(mParams.msTextureFile2);
}

//-----------------------------------------------------------------------

iTexture *cPostEffect_ColorGrading::GetLookUpTable(const tString& asFile)
{
    if(asFile == "")
    {
        return NULL;
    }

    //A missing table changes nothing, so that fading to and from it works.
    //The base table is missing too in games other than A Machine for Pigs, and gives NULL then.
    iTexture *pTexture = LoadLookUpTable(cString::GetFileName(asFile));
    if(pTexture == NULL)
    {
        pTexture = LoadLookUpTable("colorgrading_base.png");
    }
    return pTexture;
}

//-----------------------------------------------------------------------

iTexture *cPostEffect_ColorGrading::LoadLookUpTable(const tString& asName)
{
    tLookUpTableMapIt it = m_mapLookUpTables.find(asName);
    if(it != m_mapLookUpTables.end())
    {
        return it->second;
    }

    //Most maps outside of A Machine for Pigs have no table, that is not an error
    iTexture *pTexture = NULL;
    if(mpResources->GetFileSearcher()->GetFilePath(asName) != _W(""))
    {
        pTexture = mpResources->GetTextureManager()->CreateFlattened3D(asName, false);
        if(pTexture)
        {
            pTexture->SetWrapSTR(eTextureWrap_ClampToEdge);
            pTexture->SetFilter(eTextureFilter_Bilinear);
        }
    }

    m_mapLookUpTables.insert(tLookUpTableMap::value_type(asName, pTexture));
    return pTexture;
}

//-----------------------------------------------------------------------

iTexture *cPostEffect_ColorGrading::RenderEffect(iTexture *apInputTexture, iFrameBuffer *apFinalTempBuffer)
{
    /////////////////////////
    // Get what to draw with
    float fAlpha = cMath::Clamp(mParams.mfCrossFadeAlpha, 0.0f, 1.0f);
    iTexture *pTable = fAlpha >= 1.0f ? mpLookUpTable[1] : mpLookUpTable[0];
    bool bCrossFade = fAlpha > 0 && fAlpha < 1.0f && mpLookUpTable[0] != mpLookUpTable[1];

    if(bCrossFade && (mpLookUpTable[0] == NULL || mpLookUpTable[1] == NULL))
    {
        //No base table to fade with
        bCrossFade = false;
        pTable = fAlpha >= 0.5f ? mpLookUpTable[1] : mpLookUpTable[0];
    }

    iGpuProgram *pProgram = mpSpecificType->mpProgram[bCrossFade ? 1 : 0];
    if(pTable == NULL || pProgram == NULL)
    {
        return apInputTexture;
    }

    /////////////////////////
    // Init render states
    mpCurrentComposite->SetFlatProjection();
    mpCurrentComposite->SetBlendMode(eMaterialBlendMode_None);
    mpCurrentComposite->SetChannelMode(eMaterialChannelMode_RGBA);

    /////////////////////////
    // Render the to final buffer
    // This function sets to frame buffer is post effect is last!
    SetFinalFrameBuffer(apFinalTempBuffer);

    mpCurrentComposite->SetTexture(0, apInputTexture);
    mpCurrentComposite->SetTexture(1, pTable);
    mpCurrentComposite->SetTexture(2, bCrossFade ? mpLookUpTable[1] : NULL);

    mpCurrentComposite->SetProgram(pProgram);
    if(bCrossFade)
    {
        pProgram->SetFloat(kVar_afCrossFadeAlpha, fAlpha);
    }

    DrawQuad(0, 1, apInputTexture, true);

    mpCurrentComposite->SetTexture(1, NULL);
    mpCurrentComposite->SetTexture(2, NULL);

    return apFinalTempBuffer->GetColorBuffer(0)->ToTexture();
}

//-----------------------------------------------------------------------

}
