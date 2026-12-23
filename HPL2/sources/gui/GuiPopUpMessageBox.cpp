#include "gui/GuiPopUpMessageBox.h"

#include "system/LowLevelSystem.h"
#include "system/String.h"

#include "math/Math.h"

#include "graphics/FontData.h"

#include "gui/Gui.h"
#include "gui/GuiSkin.h"
#include "gui/GuiSet.h"

#include "gui/WidgetButton.h"
#include "gui/WidgetLabel.h"
#include "gui/WidgetWindow.h"

namespace hpl
{

//////////////////////////////////////////////////////////////////////////
// CONSTRUCTORS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

static tWString ReplaceLineBreakTags(const tWString& asText)
{
    const tWString sTag = _W("[br]");
    tWString sRet;
    size_t lStart = 0;
    while(true)
    {
        size_t lPos = asText.find(sTag, lStart);
        if(lPos == tWString::npos)
        {
            sRet += asText.substr(lStart);
            break;
        }
        sRet += asText.substr(lStart, lPos - lStart);
        sRet += _W("\n");
        lStart = lPos + sTag.size();
    }
    return sRet;
}

//-----------------------------------------------------------------------

cGuiPopUpMessageBox::cGuiPopUpMessageBox(cGuiSet *apSet,
        const tWString& asLabel, const tWString& asText,
        const tWString& asButton1, const tWString& asButton2,
        void *apCallbackObject, tGuiCallbackFunc apCallback,
        const tWString& asButton3)
    : iGuiPopUp(apSet, false, 0)
{
    //////////////////////////
    // Set up variables
    mpCallback = apCallback;
    mpCallbackObject = apCallbackObject;

    cGuiSkinFont *pFont = mpSkin->GetFont(eGuiSkinFont_Default);

    tWString sText = ReplaceLineBreakTags(asText);

    cVector2f vVirtSize = mpSet->GetVirtualSize();
    float fMaxTextWidth = cMath::Min(560.0f, vVirtSize.x - 80.0f);
    if(fMaxTextWidth < 160.0f)
    {
        fMaxTextWidth = 160.0f;
    }

    //Widest line (lines that need wrapping get the max width)
    float fTextWidth = 0;
    {
        tWStringVec vLines;
        tWString sSep = _W("\n");
        cString::GetStringVecW(sText, vLines, &sSep);
        for(size_t i = 0; i < vLines.size(); ++i)
        {
            float fLength = pFont->mpFont->GetLength(pFont->mvSize, vLines[i].c_str());
            if(fLength > fTextWidth)
            {
                fTextWidth = fLength;
            }
        }
    }
    if(fTextWidth > fMaxTextWidth)
    {
        fTextWidth = fMaxTextWidth;
    }

    float fRowHeight = pFont->mvSize.y + 2; //same as cWidgetLabel
    tWStringVec vRows;
    pFont->mpFont->GetWordWrapRows(fTextWidth + 1, fRowHeight, pFont->mvSize, sText, &vRows);
    int lRows = cMath::Max((int)vRows.size(), 1);
    float fExtraHeight = fRowHeight * (float)(lRows - 1);

    float fWindowMinLength = pFont->mpFont->GetLength(pFont->mvSize, asLabel.c_str());
    if(fTextWidth > fWindowMinLength)
    {
        fWindowMinLength = fTextWidth;
    }

    //Buttons are 80 wide with 20 between them
    int lButtonNum = asButton2 == _W("") ? 1 : (asButton3 == _W("") ? 2 : 3);
    float fButtonsWidth = (float)(lButtonNum * 80 + (lButtonNum - 1) * 20);

    float fWindowWidth = cMath::Max(fWindowMinLength + 40, 200.0f);
    if(fButtonsWidth + 20 > fWindowWidth)
    {
        fWindowWidth = fButtonsWidth + 20;
    }

    float fWindowHeight = 90 + pFont->mvSize.y + fExtraHeight;

    cVector3f vPos = cVector3f(vVirtSize.x / 2 - fWindowWidth / 2, vVirtSize.y / 2 - fWindowHeight / 2, 100);

    //////////////////////////
    // Window
    mpWindow->SetText(asLabel);
    mpWindow->SetPosition(vPos);
    mpWindow->SetSize(cVector2f(fWindowWidth, fWindowHeight));

    //////////////////////////
    // Buttons
    const tWString vButtonTexts[kMaxButtons] = { asButton1, asButton2, asButton3 };
    vPos = cVector3f(fWindowWidth / 2 - fButtonsWidth / 2, 50 + pFont->mvSize.y + fExtraHeight, 1);
    for(int i = 0; i < kMaxButtons; ++i)
    {
        mvButtons[i] = NULL;
        if(i >= lButtonNum)
        {
            continue;
        }

        mvButtons[i] = mpSet->CreateWidgetButton(vPos, cVector2f(80, 30), vButtonTexts[i], mpWindow);
        mvButtons[i]->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(ButtonPress));
#if USE_GAMEPAD
        mvButtons[i]->AddCallback(eGuiMessage_UIButtonPress, this, kGuiCallback(GamepadButtonPress));
#endif
        mvButtons[i]->SetGlobalUIInputListener(true);

        if(i > 0)
        {
            mvButtons[i - 1]->SetFocusNavigation(eUIArrow_Right, mvButtons[i]);
            mvButtons[i]->SetFocusNavigation(eUIArrow_Left, mvButtons[i - 1]);
        }

        vPos.x += 80 + 20;
    }

    SetUpDefaultFocus(mvButtons[0]);

    //////////////////////////
    // Label
    vPos = cVector3f(20, 30, 1);
    mpLabel = mpSet->CreateWidgetLabel(vPos, cVector2f(fTextWidth + 1, fRowHeight * (float)lRows),
                                       sText, mpWindow);
    mpLabel->SetWordWrap(true);
    mpLabel->SetAutoScroll(false);

    SetUpDefaultFocus(mvButtons[0]);
}

//-----------------------------------------------------------------------

cGuiPopUpMessageBox::~cGuiPopUpMessageBox()
{
    for(int i = 0; i < kMaxButtons; ++i)
    {
        if(mvButtons[i])
        {
            mpSet->DestroyWidget(mvButtons[i]);
        }
    }
    if(mpLabel)
    {
        mpSet->DestroyWidget(mpLabel);
    }
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PUBLIC METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------


//-----------------------------------------------------------------------


//////////////////////////////////////////////////////////////////////////
// PROTECTED METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

bool cGuiPopUpMessageBox::ButtonPress(iWidget* apWidget, const cGuiMessageData& aData)
{
    int lButton = 0;
    for(int i = 1; i < kMaxButtons; ++i)
    {
        if(mvButtons[i] && apWidget == mvButtons[i])
        {
            lButton = i;
        }
    }

    RunCallback(mpCallbackObject, mpCallback, apWidget, cGuiMessageData(lButton), true);

    SelfDestruct();

    return true;
}
kGuiCallbackDeclaredFuncEnd(cGuiPopUpMessageBox, ButtonPress)


//-----------------------------------------------------------------------

#if USE_GAMEPAD
bool cGuiPopUpMessageBox::GamepadButtonPress(iWidget* apWidget, const cGuiMessageData& aData)
{
    if(!(aData.mlVal == eUIButton_Primary || aData.mlVal == eUIButton_Secondary))
    {
        return false;
    }

    // A focused button handles primary itself: it plays the sound and calls ButtonPress on release
    if(aData.mlVal == eUIButton_Primary && apWidget->HasFocus())
    {
        return false;
    }

    // Secondary is the last button (No, or Cancel when there are three)
    if(aData.mlVal == eUIButton_Secondary)
    {
        for(int i = 1; i < kMaxButtons; ++i)
        {
            if(mvButtons[i])
            {
                apWidget = mvButtons[i];
            }
        }
    }

    // The button widget is not involved here, so its sound has to be played too
    mpSet->PlayUISound(eGuiSound_Button);

    return ButtonPress(apWidget, aData);
}
kGuiCallbackDeclaredFuncEnd(cGuiPopUpMessageBox, GamepadButtonPress)
#endif

//-----------------------------------------------------------------------


}
