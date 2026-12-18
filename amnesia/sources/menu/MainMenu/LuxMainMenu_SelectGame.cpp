#include "LuxMainMenu_SelectGame.h"
#include "LuxBase.h"
#include "LuxInputHandler.h"

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// CONSTRUCTORS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

cLuxMainMenu_SelectGame::cLuxMainMenu_SelectGame(cGuiSet *apGuiSet, cGuiSkin *apGuiSkin) : iLuxMainMenuWindow(apGuiSet, apGuiSkin)
{
    mvWindowSize = cVector2f(280, 190);

    mpMainGameButton = NULL;
    mpPTestButton = NULL;
    mpCancelButton = NULL;
}

//-----------------------------------------------------------------------

cLuxMainMenu_SelectGame::~cLuxMainMenu_SelectGame()
{
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PUBLIC METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

void cLuxMainMenu_SelectGame::CreateGui()
{
    //////////////////////////
    //Window
    mpWindow = mpGuiSet->CreateWidgetWindow(eWidgetWindowButtonFlag_None, cVector3f(0, 0, 5), mvWindowSize, kTranslate("MainMenu", "SelectGame"));

    float fBorderSize = 15;
    float fGameButtonWidth = mvWindowSize.x - 60;
    float fCancelButtonWidth = 120;
    float fButtonHeight = 30;
    float fButtonSepp = 3;

    //////////////////////////
    // Game buttons, stacked under the title
    cVector3f vPos((mvWindowSize.x - fGameButtonWidth) / 2.0f, 30 + fBorderSize, 0.1f);

    // The Dark Descent
    mpMainGameButton = mpGuiSet->CreateWidgetButton(vPos, cVector2f(fGameButtonWidth, fButtonHeight), kTranslate("MainMenu", "GameTheDarkDescent"), mpWindow);
    mpMainGameButton->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(PressMainGame));
    mpMainGameButton->AddCallback(eGuiMessage_UIButtonPress, this, kGuiCallback(UIPressMainGame));

    vPos.y += fButtonHeight + 5 + fButtonSepp;

    // Justine
    mpPTestButton = mpGuiSet->CreateWidgetButton(vPos, cVector2f(fGameButtonWidth, fButtonHeight), kTranslate("MainMenu", "GameJustine"), mpWindow);
    mpPTestButton->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(PressPTest));
    mpPTestButton->AddCallback(eGuiMessage_UIButtonPress, this, kGuiCallback(UIPressPTest));

    //////////////////////////
    // Cancel, centered at the bottom
    vPos.x = (mvWindowSize.x - fCancelButtonWidth) / 2.0f;
    vPos.y = mvWindowSize.y - 35;

    mpCancelButton = mpGuiSet->CreateWidgetButton(vPos, cVector2f(fCancelButtonWidth, fButtonHeight), kTranslate("Global", "Cancel"), mpWindow);
    mpCancelButton->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(PressCancel));
    mpCancelButton->AddCallback(eGuiMessage_UIButtonPress, this, kGuiCallback(UIPressCancel));

    ////////////////////////////////////////
    // Focus navigation: top to bottom
    mpMainGameButton->SetFocusNavigation(eUIArrow_Down, mpPTestButton);

    mpPTestButton->SetFocusNavigation(eUIArrow_Up, mpMainGameButton);
    mpPTestButton->SetFocusNavigation(eUIArrow_Down, mpCancelButton);

    mpCancelButton->SetFocusNavigation(eUIArrow_Up, mpPTestButton);
}

//-----------------------------------------------------------------------

void cLuxMainMenu_SelectGame::ExitPressed()
{
    if (mpGuiSet->PopUpIsActive())
    {
        return;
    }

    gpBase->mpMainMenu->SetWindowActive(eLuxMainMenuWindow_LastEnum);
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PRIVATE METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

void cLuxMainMenu_SelectGame::OnSetActive(bool abX)
{
    if (abX)
    {
        gpBase->mbHardMode = false;

        mpGuiSet->SetDefaultFocusNavWidget(mpMainGameButton);
        mpGuiSet->SetFocusedWidget(mpMainGameButton);
    }
}

//-----------------------------------------------------------------------

void cLuxMainMenu_SelectGame::ShowPopUp(const tWString& asText, bool abPTest)
{
#if USE_GAMEPAD
    mpGuiSet->SetDrawFocus(gpBase->mpInputHandler->IsGamepadPresent());
#endif

    cGuiPopUpMessageBox *pPopUp = NULL;
    if(abPTest)
    {
        pPopUp = mpGuiSet->CreatePopUpMessageBox(_W(""), asText,
                 kTranslate("MainMenu", "Yes"), kTranslate("MainMenu", "No"),
                 this, kGuiCallback(ClickedPTestPopup));
    }
    else
    {
        pPopUp = mpGuiSet->CreatePopUpMessageBox(_W(""), asText,
                 kTranslate("MainMenu", "Yes"), kTranslate("MainMenu", "No"),
                 this, kGuiCallback(ClickedMainGamePopup));
    }

    pPopUp->GetGuiSet()->SetDrawFocus(mpGuiSet->GetDrawFocus());
    pPopUp->SetKillOnEscapeKey(false);
}

//-----------------------------------------------------------------------

bool cLuxMainMenu_SelectGame::PressMainGame(iWidget* apWidget, const cGuiMessageData& aData)
{
    gpBase->mbHardMode = false;

    //Difficulty choice next (none with ForceHardMode, like the top menu)
    if(gpBase->mbAllowHardMode && gpBase->mbForceHardMode == false)
    {
        gpBase->mpMainMenu->SetWindowActive(eLuxMainMenuWindow_StartGame);
        return true;
    }

    //No difficulty choice: just confirm like the top menu does
    ShowPopUp(kTranslate("MainMenu", "Start a new game?"), false);
    return true;
}
kGuiCallbackDeclaredFuncEnd(cLuxMainMenu_SelectGame, PressMainGame);

//-----------------------------------------------------------------------

bool cLuxMainMenu_SelectGame::ClickedMainGamePopup(iWidget* apWidget, const cGuiMessageData& aData)
{
    bool bStartGame = aData.mlVal == 0 ? true : false;
    mpGuiSet->SetDrawFocus(false);

    if(bStartGame)
    {
        gpBase->SetCustomStory(NULL);

        // ForceHardMode in main_init.cfg, whatever AllowHardMode says
        if(gpBase->mbForceHardMode)
        {
            gpBase->mbHardMode = true;
        }

        gpBase->mpMainMenu->ExitMenu(eLuxMainMenuExit_StartGame);
        gpBase->mpMainMenu->SetWindowActive(eLuxMainMenuWindow_LastEnum);
    }

    return true;
}
kGuiCallbackDeclaredFuncEnd(cLuxMainMenu_SelectGame, ClickedMainGamePopup);

//-----------------------------------------------------------------------

bool cLuxMainMenu_SelectGame::PressPTest(iWidget* apWidget, const cGuiMessageData& aData)
{
    //Justine has its own init file, so the game restarts. Warn about it.
    ShowPopUp(kTranslate("MainMenu", "PTestStartNewGame"), true);
    return true;
}
kGuiCallbackDeclaredFuncEnd(cLuxMainMenu_SelectGame, PressPTest);

//-----------------------------------------------------------------------

bool cLuxMainMenu_SelectGame::ClickedPTestPopup(iWidget* apWidget, const cGuiMessageData& aData)
{
    bool bStartGame = aData.mlVal == 0 ? true : false;
    mpGuiSet->SetDrawFocus(false);

    if(bStartGame)
    {
        gpBase->SetCustomStory(NULL);
        gpBase->mpMainMenu->SetWindowActive(eLuxMainMenuWindow_LastEnum);
        gpBase->LaunchPTest();
    }

    return true;
}
kGuiCallbackDeclaredFuncEnd(cLuxMainMenu_SelectGame, ClickedPTestPopup);

//-----------------------------------------------------------------------

bool cLuxMainMenu_SelectGame::PressCancel(iWidget* apWidget, const cGuiMessageData& aData)
{
    gpBase->mbHardMode = false;
    gpBase->mpMainMenu->SetWindowActive(eLuxMainMenuWindow_LastEnum);
    return true;
}
kGuiCallbackDeclaredFuncEnd(cLuxMainMenu_SelectGame, PressCancel);

//-----------------------------------------------------------------------

bool cLuxMainMenu_SelectGame::UIPressMainGame(iWidget* apWidget, const cGuiMessageData& aData)
{
    switch(aData.mlVal)
    {
    case eUIButton_Primary:
        return PressMainGame(apWidget, aData);
    case eUIButton_Secondary:
        return PressCancel(apWidget, aData);
    }

    return false;
}
kGuiCallbackDeclaredFuncEnd(cLuxMainMenu_SelectGame, UIPressMainGame);

bool cLuxMainMenu_SelectGame::UIPressPTest(iWidget* apWidget, const cGuiMessageData& aData)
{
    switch(aData.mlVal)
    {
    case eUIButton_Primary:
        return PressPTest(apWidget, aData);
    case eUIButton_Secondary:
        return PressCancel(apWidget, aData);
    }

    return false;
}
kGuiCallbackDeclaredFuncEnd(cLuxMainMenu_SelectGame, UIPressPTest);

bool cLuxMainMenu_SelectGame::UIPressCancel(iWidget* apWidget, const cGuiMessageData& aData)
{
    switch(aData.mlVal)
    {
    case eUIButton_Primary:
    case eUIButton_Secondary:
        return PressCancel(apWidget, aData);
    }

    return false;
}
kGuiCallbackDeclaredFuncEnd(cLuxMainMenu_SelectGame, UIPressCancel);

//-----------------------------------------------------------------------
