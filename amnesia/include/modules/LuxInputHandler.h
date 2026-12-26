#ifndef LUX_INPUT_HANDLER_H
#define LUX_INPUT_HANDLER_H

//----------------------------------------------

#include "LuxBase.h"
#include "LuxTypes.h"

//----------------------------------------------

class cLuxAction
{
public:
    cLuxAction() : msName("") {}
    cLuxAction(const tString& asName,
               int alId,
               bool abConfigurable,
               eLuxActionCategory aCat) : msName(asName), mlId(alId), mbConfigurable(abConfigurable), mCat(aCat) {}

    tString msName;
    int mlId;
    bool mbConfigurable;
    eLuxActionCategory mCat;
};

typedef std::vector<cLuxAction *> tLuxActionVec;
typedef tLuxActionVec::iterator tLuxActionVecIt;

//----------------------------------------------

class cLuxInput
{
public:
    cLuxInput() : msInputType("") {}
    cLuxInput(const tString& asInputType, int alValue, int alActionId) :
        msInputType(asInputType), mlValue(alValue), mlActionId(alActionId) {}


    tString msInputType;
    int mlValue;
    int mlActionId;
};

typedef std::vector<cLuxInput *> tLuxInputVec;
typedef tLuxInputVec::iterator    tLuxInputVecIt;

//----------------------------------------------

class cLuxPlayer;

//----------------------------------------------

#if USE_GAMEPAD
// Which gamepad the button icons are for, the values are saved in the user settings
enum eLuxGamepadLayout
{
    eLuxGamepadLayout_Xenon,        // Xbox 360
    eLuxGamepadLayout_DualShock,    // PlayStation

    eLuxGamepadLayout_LastEnum
};

const int klLuxGamepadIconNum = 16;
#endif

//----------------------------------------------

class cLuxInputHandler : public iLuxUpdateable
{
public:
    cLuxInputHandler();
    ~cLuxInputHandler();

    void LoadUserConfig();
    void SaveUserConfig();

    void OnStart();
    void Update(double adFixedDelta);
    void OnFrameInput(double adFrameTime);
    void Reset();

    /**
     * Text with the inputs of an action on the device in use (see IsGamepadInUse), such as "W / Up". Gamepad inputs are
     * shown as icons. If the action has no input on that device, the inputs on the other one are used.
     */
    tWString GetActionInputText(const tString& asActionName);

    /**
     * If the last input came from the gamepad, and not from the keyboard or mouse
     */
    bool IsGamepadInUse()
    {
        return mbGamepadInUse;
    }

    void ChangeState(eLuxInputState aState);
    eLuxInputState GetState()
    {
        return mState;
    }

    bool GetInvertMouse()
    {
        return mbInvertMouse;
    }
    void SetInvertMouse(bool abX)
    {
        mbInvertMouse = abX;
    }

    bool GetSmoothMouse()
    {
        return mbSmoothMouse;
    }
    void SetSmoothMouse(bool abX)
    {
        mbSmoothMouse = abX;
    }

    float GetMouseSensitivity()
    {
        return mfMouseSensitivity;
    }
    void SetMouseSensitivity(float afX);

#if USE_GAMEPAD
    bool GetInvertGamepadLook()
    {
        return mbGamepadLookInvert;
    }
    void SetInvertGamepadLook(bool abX)
    {
        mbGamepadLookInvert = abX;
    }

    float GetGamepadLookSensitivity()
    {
        return mfGamepadLookSensitivity;
    }
    void SetGamepadLookSensitivity(float afX);

    eLuxGamepadLayout GetGamepadLayout()
    {
        return mGamepadLayout;
    }
    /**
     * Changes the button icons, also in texts that are already shown
     */
    void SetGamepadLayout(eLuxGamepadLayout aLayout);

    /**
     * Icon for a gamepad input name ("Button 0", "Hat 0.Up", "Axis 2.Positive"), NULL if it has none
     */
    cGuiGfxElement *GetGamepadIcon(const tString& asInputName);
    /**
     * Text for a gamepad input name: the icon as a text character, or the translated name if it has no icon
     */
    tWString GetGamepadInputText(const tString& asInputName);

    iGamepad *GetGamepad()
    {
        return mpPad;
    }
#endif

    cLuxAction   *GetActionByName(const tString& asName);
    cLuxAction      *GetActionById(int alId);
    tLuxActionVec GetActionsByCategory(eLuxActionCategory aCat);

    tLuxInputVec GetDefaultInputsByActionId(int alId);

    void ResetSmoothMousePos();
    cVector2f GetSmoothMousePos(const cVector2f& avRelPosMouse);

    bool FrameMouseLookActive();

#if USE_GAMEPAD
    bool IsGamepadPresent();

    void AppDeviceWasPlugged();
    void AppDeviceWasRemoved();
#endif

private:
    void UpdateGlobalInput();
    void UpdateDeviceInUse();
#if USE_GAMEPAD
    bool UpdateGamepadUIInput();
#endif

    void UpdateGameInput();
    void UpdateGamePlayerInput();
    void UpdateGameMessageInput();
    void UpdateGameEffectInput();

    void UpdatePreMenuInput();
    void UpdateMainMenuInput();
    void UpdateInventoryInput();
    void UpdateJournalInput();
    void UpdateDebugInput();
    void UpdateCreditsInput();
    void UpdateLoadScreenInput();

    bool CurrentStateSendsInputToGui();

    cVector2f GetFrameSmoothMouseDelta(const cVector2f& avDelta, float afFrameTime);
    void ResetFrameSmoothMouse();

    void CreateActions();

    void CreateSubAction(cAction *apAction, const tStringVec& avType, int alValue);

    tStringVec GetInputValueStrings(const tString& asX);

    bool CreateSubActionFromInputString(cAction* apAction, const tString& asInputString);

    bool ShowMouseOnMouseInput();

#if USE_GAMEPAD
    void SetUpGamepad();
    void LoadGamepadIcons();
    int GetGamepadIconIndex(const tString& asInputName);
#endif

    cGraphics *mpGraphics;
    cInput *mpInput;

    cLuxPlayer *mpPlayer;

    eLuxInputState mState;

    bool mbGamepadInUse;

    bool mbSmoothMouse;
    bool mbInvertMouse;

    bool mbRunToggled;
    bool mbRunToggleMoved;

    double mfMouseActiveAt;

    float mfMouseSensitivity;

    int mlMaxSmoothMousePos;

    //A Machine for Pigs: the mouse is sluggish at the highest infection level
    bool MouseIsSluggish();
    int mlMaxSluggishMousePos;
    float mfPrevSluggishMousePosMul;
    float mfSluggishSensitivityMul;

    float mfPrevSmoothMousePosMul;
    tVector2fList mlstSmoothMousePos;

    cVector2l mvLastAbsMousePos;

    class cFrameMouseSample
    {
    public:
        cVector2f mvVelocity;
        float mfDuration;
    };
    std::list<cFrameMouseSample> mlstFrameMouseSamples;
    bool mbFrameLookWasActive;

    bool MouseDrivesInteraction();
    cVector2f mvInteractMousePending;

    cVector2l mvLastFrameGuiMousePos;

#if USE_GAMEPAD
    float mfGamepadWalkSensitivity;
    float mfGamepadLookSensitivity;
    bool mbGamepadLookInvert;
    iGamepad *mpPad;
    bool mbGamepadUIInput;

    eLuxGamepadLayout mGamepadLayout;
    cGuiGfxElement *mvGamepadIcons[eLuxGamepadLayout_LastEnum][klLuxGamepadIconNum];

    // Auto-repeat of a held D-pad/stick direction in menus
    int mlUIArrowRepeatIdx;
    float mfUIArrowRepeatTime;
    float mfUIArrowTimeStep;
#endif
};

//----------------------------------------------


#endif // LUX_INPUT_HANDLER_H
