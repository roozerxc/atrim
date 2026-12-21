#include "LuxHintHandler.h"

#include "LuxHelpFuncs.h"
#include "LuxInputHandler.h"

#include <stdarg.h>
#include <stdlib.h>

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// CONSTRUCTORS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

cLuxHintHandler::cLuxHintHandler() : iLuxUpdateable("LuxHintHandler")
{
    mpFont = NULL;

    mfYPos = gpBase->mpMenuCfg->GetFloat("Hints", "YPos", 0);
    mvFontSize = gpBase->mpMenuCfg->GetVector2f("Hints", "FontSize", 0);

    mfTextDurationMul = gpBase->mpMenuCfg->GetFloat("Hints", "TextDurationMul", 0);

    mTextColor = gpBase->mpMenuCfg->GetColor("Hints", "TextColor", cColor(1, 1));

    //////////////
    // Set up the "HINT:" header color, which by default oscillates halfway to white
    mHeaderColor = gpBase->mpMenuCfg->GetColor("Hints", "HeaderColor", cColor(1, 0, 0, 1));

    cColor defaultOscillateColor((mHeaderColor.r + 1.0f) * 0.5f, (mHeaderColor.g + 1.0f) * 0.5f, (mHeaderColor.b + 1.0f) * 0.5f, mHeaderColor.a);
    mHeaderOscillateColor = gpBase->mpMenuCfg->GetColor("Hints", "HeaderOscillateColor", defaultOscillateColor);

    // Time in seconds to go to the oscillate color and back again, the header is a solid color if the speed is 0
    bool bOscillate = gpBase->mpMenuCfg->GetBool("Hints", "HeaderOscillate", true);
    float fOscillateTime = gpBase->mpMenuCfg->GetFloat("Hints", "HeaderOscillateTime", 2.0f);
    float fOscillateSpeed = bOscillate && fOscillateTime > 0 ? 2.0f / fOscillateTime : 0;

    mHintOscill.SetUp(0, 1, 0, fOscillateSpeed, fOscillateSpeed);
}

//-----------------------------------------------------------------------

cLuxHintHandler::~cLuxHintHandler()
{
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PUBLIC METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

void cLuxHintHandler::LoadFonts()
{
    tString sFontFile = gpBase->mpMenuCfg->GetString("Hints", "DefaultFont", "");
    mpFont = LoadFont(sFontFile);
}

//-----------------------------------------------------------------------

void cLuxHintHandler::OnStart()
{

}

//-----------------------------------------------------------------------

void cLuxHintHandler::Reset()
{
    mfAlpha = 0;
    mfShowTextCount = 0;
    msCurrentText = _W("");
    m_setHintsGiven.clear();
    m_setHintsBlocked.clear();
}

//-----------------------------------------------------------------------

void cLuxHintHandler::LoadUserConfig()
{
    mbActive = gpBase->mpUserConfig->GetBool("Game", "ShowHints", true);
}

//-----------------------------------------------------------------------

void cLuxHintHandler::SaveUserConfig()
{
    gpBase->mpUserConfig->SetBool("Game", "ShowHints", mbActive);
}

//-----------------------------------------------------------------------

void cLuxHintHandler::Update(double adFixedDelta)
{
    UpdateHintText(adFixedDelta);
}

//-----------------------------------------------------------------------

void cLuxHintHandler::OnDraw(double adFrameTime)
{
    DrawHintText(adFrameTime, gpBase->mpGameHudSet);
}

//-----------------------------------------------------------------------

void cLuxHintHandler::DrawHintText(double adFrameTime, cGuiSet *apGuiSet)
{
    if(gpBase->mbPTestActivated)
    {
        return;
    }

    if(mbActive == false || mfAlpha.Get() <= 0)
    {
        return;
    }

    cColor hintCol = mHeaderColor + (mHeaderOscillateColor - mHeaderColor) * mHintOscill.val;
    hintCol.a *= mfAlpha.Get();

    cColor textCol = mTextColor;
    textCol.a *= mfAlpha.Get();

    apGuiSet->DrawFont(mpFont, cVector3f(400, mfYPos, 20), mvFontSize, hintCol, eFontAlign_Center, eGuiMaterial_FontNormal,
                       _W(" %ls"), kTranslate("Hints", "HINT:").c_str());

    tWStringVec vRows;
    float fMaxWidth = 680;
    float fStartY = mfYPos + mvFontSize.y + 3.0f;
    mpFont->GetWordWrapRows(fMaxWidth, 15, mvFontSize, msCurrentText, &vRows);
    if(vRows.size() == 1)
    {
        apGuiSet->DrawFont(mpFont, cVector3f(400, fStartY, 20), mvFontSize, textCol, eFontAlign_Center, eGuiMaterial_FontNormal,
                           _W(" %ls"), msCurrentText.c_str());
    }
    else
    {
        for(size_t i = 0; i < vRows.size(); ++i)
        {
            apGuiSet->DrawFont(mpFont, cVector3f(400 - fMaxWidth * 0.5f, fStartY + (float)i * (mvFontSize.y + 2.0f), 20), mvFontSize, textCol, eFontAlign_Left, eGuiMaterial_FontNormal,
                               _W(" %ls"), vRows[i].c_str());
        }
    }
}

void cLuxHintHandler::UpdateHintText(double adFixedDelta)
{
    if(mbActive == false)
    {
        return;
    }

    if(mfAlpha > 0)
    {
        mHintOscill.Update(adFixedDelta);
    }

    /////////////////////
    //Decrease alpha
    if(mfShowTextCount <= 0 && mfAlpha > 0)
    {
        mfAlpha -= 0.5f * (float)adFixedDelta;
        if(mfAlpha < 0)
        {
            mfAlpha = 0;
        }
        return;
    }
    /////////////////////
    //Increase alpha
    if(mfShowTextCount > 0)
    {
        mfAlpha += 1.2f * (float)adFixedDelta;
        if(mfAlpha > 1)
        {
            mfAlpha = 1;
        }

        mfShowTextCount -= (float)adFixedDelta;
    }
}

//-----------------------------------------------------------------------

void cLuxHintHandler::SetActive(bool abX)
{
    mbActive = abX;

    if(mbActive == false)
    {
        mfAlpha = 0;
        mfShowTextCount = 0;
        msCurrentText = _W("");
    }
}

//-----------------------------------------------------------------------

bool cLuxHintHandler::Add(const tString &asName, const tWString &asMessage, float afTimeShown)
{
    if(mfShowTextCount > 0)
    {
        return false;
    }

    if(m_setHintsBlocked.count(asName) > 0)
    {
        return false;
    }

    tStringSetIt it = m_setHintsGiven.find(asName);
    if(it != m_setHintsGiven.end())
    {
        return false;
    }

    m_setHintsGiven.insert(asName);

    msCurrentText = gpBase->mpHelpFuncs->ParseString(asMessage);
    mfShowTextCount = afTimeShown <= 0 ? gpBase->mpHelpFuncs->GetStringDuration(msCurrentText) * mfTextDurationMul : afTimeShown;
    mfAlpha = 0;

    return true;
}

//-----------------------------------------------------------------------

bool cLuxHintHandler::Add(const tString &asName, const tString &asCat, const tString &asEntry, float afTimeShown)
{
    if(gpBase->mpInputHandler->IsGamepadInUse())
    {
        return Add(asName, gpBase->mpEngine->GetResources()->TranslateVariant(asCat, asEntry, asEntry + "_Gamepad"), afTimeShown);
    }

    return Add(asName, kTranslate(asCat, asEntry), afTimeShown);
}

//-----------------------------------------------------------------------

bool cLuxHintHandler::Remove(const tString &asName)
{
    tStringSetIt it = m_setHintsGiven.find(asName);
    if(it == m_setHintsGiven.end())
    {
        return false;
    }

    m_setHintsGiven.erase(it);
    return true;
}

//-----------------------------------------------------------------------

void cLuxHintHandler::Block(const tString &asName)
{
    m_setHintsBlocked.insert(asName);
}

void cLuxHintHandler::UnBlock(const tString &asName)
{
    m_setHintsBlocked.erase(asName);
}

bool cLuxHintHandler::IsBlocked(const tString &asName)
{
    return m_setHintsBlocked.count(asName) > 0;
}

//-----------------------------------------------------------------------
