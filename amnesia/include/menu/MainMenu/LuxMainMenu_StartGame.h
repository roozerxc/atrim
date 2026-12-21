#ifndef LUX_MAIN_MENU_START_GAME_H
#define LUX_MAIN_MENU_START_GAME_H

//----------------------------------------------

#include "LuxMainMenu.h"

//----------------------------------------------

class cLuxMainMenu_StartGame : public iLuxMainMenuWindow
{
public:
    cLuxMainMenu_StartGame(cGuiSet *apGuiSet, cGuiSkin *apGuiSkin);
    ~cLuxMainMenu_StartGame();

    virtual void CreateGui();

    virtual void ExitPressed();

private:
    virtual void OnSetActive(bool abX);

    ////////////////////////
    // Properties
    cVector2f mvWindowSize;

    ////////////////////////
    // Layout
    cWidgetButton *mpNormalModeButton;
    cWidgetButton *mpHardModeButton;

    iWidget *mpStartButton;

    //Description
    cWidgetLabel *mpLDescription;

    ////////////////////////
    // Callbacks
    bool WindowOnUpdate(iWidget* apWidget, const cGuiMessageData& aData);
    kGuiCallbackDeclarationEnd(WindowOnUpdate);

    bool PressStartGame(iWidget* apWidget, const cGuiMessageData& aData);
    kGuiCallbackDeclarationEnd(PressStartGame);

    bool PressCancel(iWidget* apWidget, const cGuiMessageData& aData);
    kGuiCallbackDeclarationEnd(PressCancel);

    bool UIPress(iWidget* apWidget, const cGuiMessageData& aData);
    kGuiCallbackDeclarationEnd(UIPress);

    bool ExitCallback(iWidget* apWidget, const cGuiMessageData& aData);
    kGuiCallbackDeclarationEnd(ExitCallback);

    //NORMAL
    bool PressNormalMode(iWidget* apWidget, const cGuiMessageData& aData);
    kGuiCallbackDeclarationEnd(PressNormalMode);

    bool ClickedStartGamePopup(iWidget* apWidget, const cGuiMessageData& aData);
    kGuiCallbackDeclarationEnd(ClickedStartGamePopup);

    //HARDMODE
    bool PressHardMode(iWidget* apWidget, const cGuiMessageData& aData);
    kGuiCallbackDeclarationEnd(PressHardMode);

};

//----------------------------------------------

#endif // LUX_MAIN_MENU_START_GAME_H