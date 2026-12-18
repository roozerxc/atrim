#ifndef LUX_MAIN_MENU_SELECT_GAME_H
#define LUX_MAIN_MENU_SELECT_GAME_H

//----------------------------------------------

#include "LuxMainMenu.h"

//----------------------------------------------

/**
 * "Select Game" window, shown before the Start Game (difficulty) window when the base game is
 * running with Amnesia: Justine installed (see cLuxBase::IsPTestAvailable).
 *  - The Dark Descent: goes on to the difficulty window (or straight to the new game popup if
 *    hard mode is not allowed).
 *  - Justine: asks to restart the game as Justine ("ptest"). No difficulty choice, Justine
 *    already has permadeath and no saves, and there is no oil in it.
 */
class cLuxMainMenu_SelectGame : public iLuxMainMenuWindow
{
public:
    cLuxMainMenu_SelectGame(cGuiSet *apGuiSet, cGuiSkin *apGuiSkin);
    ~cLuxMainMenu_SelectGame();

    virtual void CreateGui();

    virtual void ExitPressed();

private:
    virtual void OnSetActive(bool abX);

    void ShowPopUp(const tWString& asText, bool abPTest);

    ////////////////////////
    // Properties
    cVector2f mvWindowSize;

    ////////////////////////
    // Layout
    cWidgetButton *mpMainGameButton;
    cWidgetButton *mpPTestButton;
    cWidgetButton *mpCancelButton;

    ////////////////////////
    // Callbacks
    bool PressMainGame(iWidget* apWidget, const cGuiMessageData& aData);
    kGuiCallbackDeclarationEnd(PressMainGame);

    bool PressPTest(iWidget* apWidget, const cGuiMessageData& aData);
    kGuiCallbackDeclarationEnd(PressPTest);

    bool PressCancel(iWidget* apWidget, const cGuiMessageData& aData);
    kGuiCallbackDeclarationEnd(PressCancel);

    bool UIPressMainGame(iWidget* apWidget, const cGuiMessageData& aData);
    kGuiCallbackDeclarationEnd(UIPressMainGame);

    bool UIPressPTest(iWidget* apWidget, const cGuiMessageData& aData);
    kGuiCallbackDeclarationEnd(UIPressPTest);

    bool UIPressCancel(iWidget* apWidget, const cGuiMessageData& aData);
    kGuiCallbackDeclarationEnd(UIPressCancel);

    bool ClickedMainGamePopup(iWidget* apWidget, const cGuiMessageData& aData);
    kGuiCallbackDeclarationEnd(ClickedMainGamePopup);

    bool ClickedPTestPopup(iWidget* apWidget, const cGuiMessageData& aData);
    kGuiCallbackDeclarationEnd(ClickedPTestPopup);
};

//----------------------------------------------

#endif // LUX_MAIN_MENU_SELECT_GAME_H
