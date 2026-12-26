#include "LuxArea_Infection.h"

#include "LuxPlayer.h"
#include "LuxPlayerHelpers.h"

//////////////////////////////////////////////////////////////////////////
// LOADER
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

cLuxAreaLoader_Infection::cLuxAreaLoader_Infection(const tString& asName) : iLuxAreaLoader(asName)
{

}

cLuxAreaLoader_Infection::~cLuxAreaLoader_Infection()
{

}

//-----------------------------------------------------------------------

iLuxArea *cLuxAreaLoader_Infection::CreateArea(const tString& asName, int alID, cLuxMap *apMap)
{
    cLuxArea_Infection *pArea = hplNew(cLuxArea_Infection, (asName, alID, apMap));
    return pArea;
}

//-----------------------------------------------------------------------

void cLuxAreaLoader_Infection::LoadVariables(iLuxArea *apArea, cWorld *apWorld)
{
    cLuxArea_Infection *pInfectionArea = static_cast<cLuxArea_Infection *>(apArea);

    pInfectionArea->mfIncrementSpeed = GetVarFloat("IncrementSpeed", 0.0f);
    pInfectionArea->mfTotalIncrementBound = GetVarFloat("TotalIncrementBound", 0.0f);
    pInfectionArea->mfInfectionLowerBound = GetInfectionLevelMiddle(GetVarInt("InfectionLevelLowerBound", -1));
    pInfectionArea->mfInfectionUpperBound = GetInfectionLevelMiddle(GetVarInt("InfectionLevelUpperBound", 5));
    pInfectionArea->mbDisableOnLevelBoundHit = GetVarBool("DisableOnLevelBoundHit", false);
}

//-----------------------------------------------------------------------

float cLuxAreaLoader_Infection::GetInfectionLevelMiddle(int alLevel)
{
    int lLevelNum = gpBase->mpPlayer->GetHelperInfection()->GetNumberOfLevels();
    if(alLevel == 0 || lLevelNum <= 0)
    {
        return 0;
    }
    return 100.0f * ((float)(alLevel - 1) + 0.5f) / (float)lLevelNum;
}

void cLuxAreaLoader_Infection::SetupArea(iLuxArea *apArea, cWorld *apWorld)
{

}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// CONSTRUCTORS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

cLuxArea_Infection::cLuxArea_Infection(const tString &asName, int alID, cLuxMap *apMap)  : iLuxArea(asName, alID, apMap, eLuxAreaType_Infection)
{
    mfCheckTimeMin = gpBase->mpGameCfg->GetFloat("Infection", "InfectionArea_CheckTimeMin", 0);
    mfCheckTimeMax = gpBase->mpGameCfg->GetFloat("Infection", "InfectionArea_CheckTimeMax", 0);

    mfIncrementSpeed = 0;
    mfTotalIncrementBound = 0;
    mfInfectionLowerBound = 0;
    mfInfectionUpperBound = 0;
    mbDisableOnLevelBoundHit = false;

    mfTotalIncrementApplied = 0;
    mfCheckCollisionCount = cMath::RandRectf(mfCheckTimeMin, mfCheckTimeMax);
    mbCollidesWithPlayer = false;
}

//-----------------------------------------------------------------------

cLuxArea_Infection::~cLuxArea_Infection()
{
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PUBLIC METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

void cLuxArea_Infection::OnUpdate(double adFixedDelta)
{
    //////////////////////////
    // Check collision
    mfCheckCollisionCount -= (float)adFixedDelta;
    if(mfCheckCollisionCount <= 0)
    {
        mfCheckCollisionCount = cMath::RandRectf(mfCheckTimeMin, mfCheckTimeMax);
        mbCollidesWithPlayer = CollidesWithPlayer();
    }

    if(mbCollidesWithPlayer == false || mfIncrementSpeed == 0)
    {
        return;
    }

    float fIncrement = mfIncrementSpeed * (float)adFixedDelta;
    bool bDisable = false;

    //////////////////////////
    // Check if all that the area can give has been given
    float fNewTotal = mfTotalIncrementApplied + fIncrement;
    if(    (mfTotalIncrementBound < 0 && fNewTotal <= mfTotalIncrementBound) ||
            (mfTotalIncrementBound > 0 && fNewTotal >= mfTotalIncrementBound))
    {
        fIncrement = mfTotalIncrementBound - mfTotalIncrementApplied;
        bDisable = true;
    }

    //////////////////////////
    // Check if the infection reaches the level that the area goes to.
    // An area that heals must not hurt a player who is below that level, nor the other way around.
    float fInfection = gpBase->mpPlayer->GetInfection();
    if(mfIncrementSpeed < 0 && fInfection + fIncrement <= mfInfectionLowerBound)
    {
        fIncrement = cMath::Min(mfInfectionLowerBound - fInfection, 0.0f);
        bDisable = bDisable || mbDisableOnLevelBoundHit;
    }
    else if(mfIncrementSpeed > 0 && fInfection + fIncrement >= mfInfectionUpperBound)
    {
        fIncrement = cMath::Max(mfInfectionUpperBound - fInfection, 0.0f);
        bDisable = bDisable || mbDisableOnLevelBoundHit;
    }

    //////////////////////////
    // Apply
    mfTotalIncrementApplied += fIncrement;
    gpBase->mpPlayer->AddInfection(fIncrement);

    if(bDisable)
    {
        SetActive(false);
    }
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// SAVE DATA STUFF
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

kBeginSerialize(cLuxArea_Infection_SaveData, iLuxArea_SaveData)

kSerializeVar(mfIncrementSpeed, eSerializeType_Float32)
kSerializeVar(mfTotalIncrementApplied, eSerializeType_Float32)
kSerializeVar(mfTotalIncrementBound, eSerializeType_Float32)
kSerializeVar(mfInfectionLowerBound, eSerializeType_Float32)
kSerializeVar(mfInfectionUpperBound, eSerializeType_Float32)
kSerializeVar(mbDisableOnLevelBoundHit, eSerializeType_Bool)

kEndSerialize()

//-----------------------------------------------------------------------

iLuxArea *cLuxArea_Infection_SaveData::CreateArea(cLuxMap *apMap)
{
    return hplNew(cLuxArea_Infection, (msName, mlID, apMap));
}

//-----------------------------------------------------------------------

iLuxEntity_SaveData *cLuxArea_Infection::CreateSaveData()
{
    return hplNew(cLuxArea_Infection_SaveData, ());
}

//-----------------------------------------------------------------------

void cLuxArea_Infection::SaveToSaveData(iLuxEntity_SaveData* apSaveData)
{
    super_class::SaveToSaveData(apSaveData);
    cLuxArea_Infection_SaveData *pData = static_cast<cLuxArea_Infection_SaveData *>(apSaveData);

    kCopyToVar(pData, mfIncrementSpeed);
    kCopyToVar(pData, mfTotalIncrementApplied);
    kCopyToVar(pData, mfTotalIncrementBound);
    kCopyToVar(pData, mfInfectionLowerBound);
    kCopyToVar(pData, mfInfectionUpperBound);
    kCopyToVar(pData, mbDisableOnLevelBoundHit);
}

//-----------------------------------------------------------------------

void cLuxArea_Infection::LoadFromSaveData(iLuxEntity_SaveData* apSaveData)
{
    super_class::LoadFromSaveData(apSaveData);
    cLuxArea_Infection_SaveData *pData = static_cast<cLuxArea_Infection_SaveData *>(apSaveData);

    kCopyFromVar(pData, mfIncrementSpeed);
    kCopyFromVar(pData, mfTotalIncrementApplied);
    kCopyFromVar(pData, mfTotalIncrementBound);
    kCopyFromVar(pData, mfInfectionLowerBound);
    kCopyFromVar(pData, mfInfectionUpperBound);
    kCopyFromVar(pData, mbDisableOnLevelBoundHit);
}

//-----------------------------------------------------------------------

void cLuxArea_Infection::SetupSaveData(iLuxEntity_SaveData *apSaveData)
{
    super_class::SetupSaveData(apSaveData);

}

//-----------------------------------------------------------------------

