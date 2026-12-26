#include "LuxArea_ColorGrading.h"

#include "LuxPlayer.h"
#include "LuxEffectHandler.h"

//////////////////////////////////////////////////////////////////////////
// LOADER
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

cLuxAreaLoader_ColorGrading::cLuxAreaLoader_ColorGrading(const tString& asName) : iLuxAreaLoader(asName)
{

}

cLuxAreaLoader_ColorGrading::~cLuxAreaLoader_ColorGrading()
{

}

//-----------------------------------------------------------------------

iLuxArea *cLuxAreaLoader_ColorGrading::CreateArea(const tString& asName, int alID, cLuxMap *apMap)
{
    cLuxArea_ColorGrading *pArea = hplNew(cLuxArea_ColorGrading, (asName, alID, apMap));
    return pArea;
}

//-----------------------------------------------------------------------

void cLuxAreaLoader_ColorGrading::LoadVariables(iLuxArea *apArea, cWorld *apWorld)
{
    cLuxArea_ColorGrading *pGradingArea = static_cast<cLuxArea_ColorGrading *>(apArea);

    pGradingArea->msLookupTable = GetVarString("LookUpTable", "");
    pGradingArea->mfFadeTime = GetVarFloat("FadeTime", 1.0f);
}

void cLuxAreaLoader_ColorGrading::SetupArea(iLuxArea *apArea, cWorld *apWorld)
{

}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// CONSTRUCTORS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

cLuxArea_ColorGrading::cLuxArea_ColorGrading(const tString &asName, int alID, cLuxMap *apMap)  : iLuxArea(asName, alID, apMap, eLuxAreaType_ColorGrading)
{
    mfCollisionCheckInterval = gpBase->mpGameCfg->GetFloat("Effects", "GradingAreaCollisionCheckInterval", 0.5f);

    mfFadeTime = 1.0f;

    mfCollisionCheckTimer = 0;
    mbCollidesWithPlayer = false;
}

//-----------------------------------------------------------------------

cLuxArea_ColorGrading::~cLuxArea_ColorGrading()
{
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PUBLIC METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

void cLuxArea_ColorGrading::OnUpdate(double adFixedDelta)
{
    mfCollisionCheckTimer -= (float)adFixedDelta;
    if(mfCollisionCheckTimer > 0)
    {
        return;
    }
    mfCollisionCheckTimer = mfCollisionCheckInterval;

    bool bCollides = CollidesWithPlayer();
    if(bCollides == mbCollidesWithPlayer)
    {
        return;
    }
    mbCollidesWithPlayer = bCollides;

    cLuxEffect_ColorGrading *pColorGrading = gpBase->mpEffectHandler->GetColorGrading();
    if(bCollides)
    {
        pColorGrading->EnterLUTEnvironment(msLookupTable, mfFadeTime);
    }
    else
    {
        pColorGrading->LeaveLUTEnvironment(msLookupTable);
    }
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// SAVE DATA STUFF
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

kBeginSerialize(cLuxArea_ColorGrading_SaveData, iLuxArea_SaveData)

kSerializeVar(msLookupTable, eSerializeType_String)
kSerializeVar(mfFadeTime, eSerializeType_Float32)

kEndSerialize()

//-----------------------------------------------------------------------

iLuxArea *cLuxArea_ColorGrading_SaveData::CreateArea(cLuxMap *apMap)
{
    return hplNew(cLuxArea_ColorGrading, (msName, mlID, apMap));
}

//-----------------------------------------------------------------------

iLuxEntity_SaveData *cLuxArea_ColorGrading::CreateSaveData()
{
    return hplNew(cLuxArea_ColorGrading_SaveData, ());
}

//-----------------------------------------------------------------------

void cLuxArea_ColorGrading::SaveToSaveData(iLuxEntity_SaveData* apSaveData)
{
    super_class::SaveToSaveData(apSaveData);
    cLuxArea_ColorGrading_SaveData *pData = static_cast<cLuxArea_ColorGrading_SaveData *>(apSaveData);

    kCopyToVar(pData, msLookupTable);
    kCopyToVar(pData, mfFadeTime);
}

//-----------------------------------------------------------------------

void cLuxArea_ColorGrading::LoadFromSaveData(iLuxEntity_SaveData* apSaveData)
{
    super_class::LoadFromSaveData(apSaveData);
    cLuxArea_ColorGrading_SaveData *pData = static_cast<cLuxArea_ColorGrading_SaveData *>(apSaveData);

    kCopyFromVar(pData, msLookupTable);
    kCopyFromVar(pData, mfFadeTime);
}

//-----------------------------------------------------------------------

void cLuxArea_ColorGrading::SetupSaveData(iLuxEntity_SaveData *apSaveData)
{
    super_class::SetupSaveData(apSaveData);

}

//-----------------------------------------------------------------------

