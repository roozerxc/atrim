#include "LuxHintHandler.h"

#include "LuxHelpFuncs.h"
#if USE_GAMEPAD
#include "input/Gamepad.h"
#endif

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

    cGuiSet* pGuiSet = gpBase->mpGameHudSet;
    cGui* pGui = pGuiSet->GetGui();
#if USE_GAMEPAD
    //////////////
    // Set up icons for each gamepad button
    for(int i = 0; i < eGamepadButton_LastEnum; ++i)
    {
        //////////
        // Reset all the buttons
        mpGamepadButtonIcon[i] = NULL;
    }

    //////////////
    // Set up the buttons
    mpGamepadButtonIcon[eGamepadButton_0] = pGui->CreateGfxTexture("gamepad_a.tga", eGuiMaterial_Alpha, eTextureType_2D, cColor(1, 1), false);
    mpGamepadButtonIcon[eGamepadButton_1] = pGui->CreateGfxTexture("gamepad_b.tga", eGuiMaterial_Alpha, eTextureType_2D, cColor(1, 1), false);
    mpGamepadButtonIcon[eGamepadButton_2] = pGui->CreateGfxTexture("gamepad_x.tga", eGuiMaterial_Alpha, eTextureType_2D, cColor(1, 1), false);
    mpGamepadButtonIcon[eGamepadButton_3] = pGui->CreateGfxTexture("gamepad_y.tga", eGuiMaterial_Alpha, eTextureType_2D, cColor(1, 1), false);
    mpGamepadButtonIcon[eGamepadButton_4] = pGui->CreateGfxTexture("gamepad_lb.tga", eGuiMaterial_Alpha, eTextureType_2D, cColor(1, 1), false);
    mpGamepadButtonIcon[eGamepadButton_5] = pGui->CreateGfxTexture("gamepad_rb.tga", eGuiMaterial_Alpha, eTextureType_2D, cColor(1, 1), false);
    mpGamepadButtonIcon[eGamepadButton_6] = pGui->CreateGfxTexture("gamepad_select.tga", eGuiMaterial_Alpha, eTextureType_2D, cColor(1, 1), false);
    mpGamepadButtonIcon[eGamepadButton_7] = pGui->CreateGfxTexture("gamepad_start.tga", eGuiMaterial_Alpha, eTextureType_2D, cColor(1, 1), false);
    mpGamepadButtonIcon[eGamepadButton_8] = pGui->CreateGfxTexture("gamepad_ls.tga", eGuiMaterial_Alpha, eTextureType_2D, cColor(1, 1), false);
    mpGamepadButtonIcon[eGamepadButton_9] = pGui->CreateGfxTexture("gamepad_rs.tga", eGuiMaterial_Alpha, eTextureType_2D, cColor(1, 1), false);

    //////////
    // Dpad
    mpGamepadHatIcon[cMath::Log2ToInt(eGamepadHatState_Up)]    = pGui->CreateGfxTexture("gamepad_dpad_u.tga", eGuiMaterial_Alpha, eTextureType_2D, cColor(1, 1), false);
    mpGamepadHatIcon[cMath::Log2ToInt(eGamepadHatState_Right)] = pGui->CreateGfxTexture("gamepad_dpad_r.tga", eGuiMaterial_Alpha, eTextureType_2D, cColor(1, 1), false);
    mpGamepadHatIcon[cMath::Log2ToInt(eGamepadHatState_Left)]  = pGui->CreateGfxTexture("gamepad_dpad_l.tga", eGuiMaterial_Alpha, eTextureType_2D, cColor(1, 1), false);
    mpGamepadHatIcon[cMath::Log2ToInt(eGamepadHatState_Down)]  = pGui->CreateGfxTexture("gamepad_dpad_d.tga", eGuiMaterial_Alpha, eTextureType_2D, cColor(1, 1), false);

    ////////
    // Triggers
    for(int i = 0; i < eGamepadAxis_LastEnum; i++)
    {
        //////////
        // Reset all the sticks
        mpGampadAxisIcon[i * 2 + 0] = NULL;
        mpGampadAxisIcon[i * 2 + 1] = NULL;
    }

    mpGampadAxisIcon[eGamepadAxis_2 * 2 + eGamepadAxisRange_Positive - 1] = pGui->CreateGfxTexture("gamepad_lt.tga", eGuiMaterial_Alpha, eTextureType_2D, cColor(1, 1), false);
    mpGampadAxisIcon[eGamepadAxis_2 * 2 + eGamepadAxisRange_Negative - 1] = pGui->CreateGfxTexture("gamepad_rt.tga", eGuiMaterial_Alpha, eTextureType_2D, cColor(1, 1), false);
#endif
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

#if USE_GAMEPAD
    /////////////
    // Draw all the icons
    for(size_t i = 0; i < mvHintIcons.size(); ++i)
    {
        apGuiSet->DrawGfx(mvHintIcons[i].mpGuiIcon, mvHintIcons[i].mvPosition, mvHintIcons[i].mvSize, cColor(1, mfAlpha.Get()), eGuiMaterial_Alpha);
    }
#endif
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

#if USE_GAMEPAD
    ParseStringForGamepadIcons();
#endif

    return true;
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

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PRIVATE METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

#if USE_GAMEPAD
void cLuxHintHandler::ParseStringForGamepadIcons()
{
    mvHintIcons.clear();

    tWString sOutput = _W("");
    tWString sCommand = _W("");
    bool bParseVar = false;

    int lPosition = 0;

    /////////////////
    // Find all the icons
    for(size_t i = 0; i < msCurrentText.size(); ++i)
    {
        wchar_t lChar = msCurrentText[i];

        ////////////////////////
        // Parse variable
        if(bParseVar)
        {
            // Add character to command
            if( lChar != '$' )
            {
                sCommand += lChar;
            }
            //Parse command
            else
            {
                ///////////
                // Create the icon and get the replacement text for buttons that have no icon
                tWString sReplace = AddGamepadIconAtPosition(sCommand, lPosition);

                /////////
                // Make room for the icon
                sOutput += sReplace;
                lPosition += (int)sReplace.size();

                bParseVar = false;
            }

        }
        ////////////////////////
        // Normal parsing
        else
        {
            if(lChar == '$')
            {
                bParseVar = true;
                sCommand = _W("");
            }
            else
            {
                lPosition++;
                sOutput += lChar;
            }
        }
    }

    msCurrentText = sOutput;

    if(mvHintIcons.size() > 0)
    {
        size_t lIconIdx = 0;
        lPosition = 0;

        ///////////////////
        // Get the correct size and position for each icon
        tWStringVec vRows;
        float fMaxWidth = 680;
        float fStartY = mfYPos + mvFontSize.y + 3.0f;
        mpFont->GetWordWrapRows(fMaxWidth, 15, mvFontSize, msCurrentText, &vRows);
        wchar_t sRowText[1024];

        for(size_t i = 0; i < vRows.size(); ++i)
        {
            ///////////////
            // Convert the string
            swprintf(sRowText, 1023, _W(" %ls"), vRows[i].c_str());

            int lCount = 0;
            cVector3f vPos;

            if(vRows.size() == 1)
            {
                vPos = cVector3f(400, fStartY, 20);
                vPos.x -= mpFont->GetLength(mvFontSize, sRowText) / 2;
            }
            else
            {
                vPos = cVector3f(400 - fMaxWidth * 0.5f, fStartY + (float)i * (mvFontSize.y + 2.0f), 20);
            }

            //////////////////////////////////////////////////////
            // Iterate the characters in string until NULL is found
            while(sRowText[lCount] != 0)
            {
                wchar_t lGlyphNum = ((wchar_t)sRowText[lCount]);

                //Check if the glyph is valid (in range)
                if(    lGlyphNum < mpFont->GetFirstChar() ||
                        lGlyphNum > mpFont->GetLastChar())
                {
                    lCount++;
                    continue;
                }
                //Get actual number of the glyph in the font.
                lGlyphNum -= mpFont->GetFirstChar();

                //Get glyph data and draw.
                cGlyph *pGlyph = mpFont->GetGlyph(lGlyphNum);

                if(pGlyph)
                {
                    cVector2f vSize(pGlyph->mvSize * mvFontSize);
                    vPos.x += pGlyph->mfAdvance * mvFontSize.x;
                }

                if(lPosition == mvHintIcons[lIconIdx].mlCharacterPosition)
                {
                    ///////////////
                    // Place the icon here
                    mvHintIcons[lIconIdx].mvPosition = vPos;
                    ////////////
                    // Set the size and aspect ratio
                    mvHintIcons[lIconIdx].mvSize = mvHintIcons[lIconIdx].mpGuiIcon->GetImageSize();
                    mvHintIcons[lIconIdx].mvSize /= mvHintIcons[lIconIdx].mvSize.y;
                    mvHintIcons[lIconIdx].mvSize *= mvFontSize;

                    if(++lIconIdx == mvHintIcons.size())
                    {
                        return;
                    }
                }

                lPosition++;
                lCount++;
            }
        }
    }
}

//-----------------------------------------------------------------------

tWString cLuxHintHandler::AddGamepadIconAtPosition(const tWString& asCommand, int alPosition)
{
    ////////////
    // Convert the command from wString to tString
    tString sCommand;
    sCommand.reserve(asCommand.size());

    for(tWString::const_iterator si = asCommand.begin(); si != asCommand.end(); ++si)
    {
        sCommand += static_cast<char>(*si);
    }

    ////////////////
    // Get icon from command string
    tString sSep = ".";
    tStringVec vInputParts;
    cString::GetStringVec(sCommand, vInputParts, &sSep);

    cLuxHintIcon hintIcon;
    hintIcon.mlCharacterPosition = alPosition;

    if(vInputParts[0] == "GamepadButton")
    {
        //////////
        // See if we have a icon for this button
        eGamepadButton button = iGamepad::StringToButton(vInputParts[1]);

        if(button < eGamepadButton_LastEnum)
        {
            if(mpGamepadButtonIcon[button])
            {
                hintIcon.mpGuiIcon = mpGamepadButtonIcon[button];
                mvHintIcons.push_back(hintIcon);

                if (gpBase->msCurrentLanguage == "chinese.lang")
                {
                    return _W("                ");
                }
                return _W("    ");
            }
            else
            {
                /////////////
                // Return the translated command for buttons with no icon
                return kTranslate("ButtonNames", vInputParts[1]);
            }
        }
        else
        {
            return _W(" ");
        }
    }
    else
    {
        eGamepadHat hat = iGamepad::StringToHat(vInputParts[1]);
        eGamepadAxis axis = iGamepad::StringToAxis(vInputParts[1]);

        if(hat != eGamepadHat_LastEnum)
        {
            eGamepadHatState state = iGamepad::StringToHatState(vInputParts[2]);

            if(mpGamepadHatIcon[cMath::Log2ToInt(state)])
            {
                hintIcon.mpGuiIcon = mpGamepadHatIcon[cMath::Log2ToInt(state)];
                mvHintIcons.push_back(hintIcon);
                return _W("    ");
            }
            else
            {
                /////////////
                // Return the translated command for hats with no icon
                return kTranslate("ButtonNames", vInputParts[1] + "." + vInputParts[2]);
            }
        }
        else if(axis != eGamepadAxis_LastEnum)
        {
            eGamepadAxisRange range = iGamepad::StringToAxisRange(vInputParts[2]);

            if(mpGampadAxisIcon[axis * 2 + range - 1])
            {
                hintIcon.mpGuiIcon = mpGampadAxisIcon[axis * 2 + range - 1];
                mvHintIcons.push_back(hintIcon);
                return _W("      ");
            }
            else
            {
                /////////////
                // Return the translated command for hats with no icon
                return kTranslate("ButtonNames", vInputParts[1] + "." + vInputParts[2]);
            }
        }
        else
        {
            return _W(" ");
        }
    }

    return _W(" ");
}
#endif

//-----------------------------------------------------------------------
