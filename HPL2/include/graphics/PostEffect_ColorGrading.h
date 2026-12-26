#ifndef HPL_POSTEFFECT_COLOR_GRADING_H
#define HPL_POSTEFFECT_COLOR_GRADING_H

#include "graphics/PostEffect.h"

namespace hpl
{

//------------------------------------------

//Changes all colors with a 3D lookup table, used by the maps of A Machine for Pigs.
//A table is an image where height = width * width, colorgrading_base.png is the one that changes nothing.

class cPostEffectParams_ColorGrading : public iPostEffectParams
{
public:
    cPostEffectParams_ColorGrading() : iPostEffectParams("ColorGrading"),
        msTextureFile1(""),
        msTextureFile2(""),
        mfCrossFadeAlpha(0),
        mbIsReinitialisation(false)
    {}

    kPostEffectParamsClassInit(cPostEffectParams_ColorGrading)

    tString msTextureFile1;
    tString msTextureFile2;
    float mfCrossFadeAlpha;        //0 = only texture 1, 1 = only texture 2
    bool mbIsReinitialisation;    //true = also unload the tables loaded so far
};

//------------------------------------------

class cPostEffectType_ColorGrading : public iPostEffectType
{
    friend class cPostEffect_ColorGrading;
public:
    cPostEffectType_ColorGrading(cGraphics *apGraphics, cResources *apResources);
    virtual ~cPostEffectType_ColorGrading();

    iPostEffect *CreatePostEffect(iPostEffectParams *apParams);

private:
    iGpuProgram *mpProgram[2]; //0=one table, 1=cross fade between two
};

//------------------------------------------

class cPostEffect_ColorGrading : public iPostEffect
{
public:
    cPostEffect_ColorGrading(cGraphics *apGraphics, cResources *apResources, iPostEffectType *apType);
    ~cPostEffect_ColorGrading();

    void SetCrossFadeAlpha(float afAlpha)
    {
        mParams.mfCrossFadeAlpha = afAlpha;
    }
    bool HasLookUpTable()
    {
        return mpLookUpTable[0] != NULL || mpLookUpTable[1] != NULL;
    }

private:
    typedef std::map<tString, iTexture *> tLookUpTableMap;
    typedef tLookUpTableMap::iterator tLookUpTableMapIt;

    void OnSetParams();
    iPostEffectParams *GetTypeSpecificParams()
    {
        return &mParams;
    }

    iTexture *RenderEffect(iTexture *apInputTexture, iFrameBuffer *apFinalTempBuffer);

    iTexture *GetLookUpTable(const tString& asFile);
    iTexture *LoadLookUpTable(const tString& asName);
    void DestroyLookUpTables();

    iTexture *mpLookUpTable[2];
    tLookUpTableMap m_mapLookUpTables; //NULL for a file that is missing

    cPostEffectType_ColorGrading *mpSpecificType;

    cPostEffectParams_ColorGrading mParams;
};

//------------------------------------------

};
#endif // HPL_POSTEFFECT_COLOR_GRADING_H
