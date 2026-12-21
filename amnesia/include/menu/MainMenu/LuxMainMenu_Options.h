#ifndef LUX_MAIN_MENU_OPTIONS_H
#define LUX_MAIN_MENU_OPTIONS_H

//----------------------------------------------

#include "LuxMainMenu.h"

//----------------------------------------------

class cLuxOption_ExtData
{
public:
    cLuxOption_ExtData(bool abNeedsRestart, const tWString& asMessage)
    {
        mbNeedsRestart = abNeedsRestart;
        msMessage = asMessage;
    }

    bool mbNeedsRestart;
    tWString msMessage;
};

typedef std::vector<cLuxOption_ExtData *> tOptionDataVec;
typedef tOptionDataVec::iterator         tOptionDataVecIt;

//----------------------------------------------

class cLuxMainMenu_Options : public iLuxMainMenuWindow
{
public:
    cLuxMainMenu_Options(cGuiSet *apGuiSet, cGuiSkin *apGuiSkin);
    ~cLuxMainMenu_Options();

    void CreateGui();

    void ExitPressed();

private:
    void OnSetActive(bool abX);

    void CreateMainGui();

    void AddGameOptions(cWidgetTab* apTab);
    void AddGraphicsOptions(cWidgetTab* apTab);
    void AddInputOptions(cWidgetTab* apTab);
    void AddSoundOptions(cWidgetTab* apTab);

    void AddBasicGfxOptions(cWidgetDummy* apDummy);
    void AddAdvancedGfxOptions(cWidgetDummy* apDummy);
    void SetUpGridNavigation(iWidget** apGrid, int alNumRows, int alNumCols);

    void SetInputValues(cResourceVarsObject& pObj);

    void SetUpInput(cWidgetLabel* apLabel, iWidget* apInput, bool abNeedsRestart, const tWString& asMessage);
    cLuxOption_ExtData *AddOptionData(bool abNeedsRestart, const tWString& asMessage);
    void SetCurrentTipWidget(iWidget* apWidget);

    void ApplyChanges();

    float GetFlash()
    {
        return GetSliderValue(mpSFlash, mfFlashMin, mfFlashMax);
    }
    float GetFOV()
    {
        return (float)cMath::RoundToInt(GetSliderValue(mpSFOV, mfFOVMin, mfFOVMax));
    }
    float GetGamma()
    {
        return GetSliderValue(mpSGamma, mfGammaMin, mfGammaMax);
    }
    float GetSensitivity()
    {
        return GetSliderValue(mpSMouseSensitivity, mfMouseSensitivityMin, mfMouseSensitivityMax);
    }
#if USE_GAMEPAD
    float GetGamepadLookSensitivity()
    {
        return GetSliderValue(mpSGamepadLookSensitivity, mfGamepadLookSensitivityMin, mfGamepadLookSensitivityMax);
    }
#endif
    float GetVolume()
    {
        return GetSliderValue(mpSVolume, mfVolumeMin, mfVolumeMax);
    }
    float GetSoundVolume()
    {
        return GetSliderValue(mpSSoundVolume, mfVolumeMin, mfVolumeMax);
    }
    float GetMusicVolume()
    {
        return GetSliderValue(mpSMusicVolume, mfVolumeMin, mfVolumeMax);
    }

    void SetFlashLabelString(float afX);
    void SetFOVLabelString(float afX);
    void SetGammaLabelString(float afX);
    void SetSensitivityLabelString(float afX);
#if USE_GAMEPAD
    void SetGamepadLookSensitivityLabelString(float afX);

    void SetGamepadLayout(int alLayout);
#endif
    void SetVolumeLabelString(float afX);
    void SetVolumeLabelString(cWidgetLabel *apLabel, float afX);

    bool ChangeLanguage(iWidget* apWidget, const cGuiMessageData& aData);
    kGuiCallbackDeclarationEnd(ChangeLanguage);

    void PopulateLanguageList();

    void PopulateSoundDevices();

    bool SndDevice_OnChange(iWidget* apWidget, const cGuiMessageData& aData);
    kGuiCallbackDeclarationEnd(SndDevice_OnChange);

    iSoundDeviceIdentifier* GetSelectedSoundDevice();
    void UpdateSndHardwareCheckBox();

    ////////////////////////
    // Slider value helpers
    void SetUpSlider(cWidgetSlider* apSlider, float afMinValue, float afMaxValue, float afStepValue,
                     tGuiCallbackFunc apCallback = NULL, cWidgetLabel **apValueDisplay = NULL);
    void SetSliderValue(cWidgetSlider* apSlider, float afValue, bool abGenCallback, float afMinValue, float afMaxValue);
    float GetSliderValue(cWidgetSlider* apSlider, float afMinValue, float afMaxValue);

    void SetSliderLabelString(cWidgetLabel* apLabel, float afValue,
                              float afMinValue, float afMaxValue,
                              const tWString& asMin = _W(""), const tWString& asMax = _W(""));

    ////////////////////////
    // Persistence of vars
    void DumpInitialValues(cResourceVarsObject& aObj);
    void DumpCurrentValues(cResourceVarsObject& aObj);
    void DumpSoundSettings(cResourceVarsObject& aObj);

    ////////////////////////
    // Callbacks
    bool TabFrame_OnPageChange(iWidget* apWidget, const cGuiMessageData& aData);
    kGuiCallbackDeclarationEnd(TabFrame_OnPageChange);


    void SetTabNavigation(cWidgetTab* apTab, bool abSetFocus);

    ////////////////////////
    // Properties
    cVector2f mvWindowSize;
    bool mbShowCommentary;
    bool mbShaderModel3;
    bool mbFullbright; //Fullbright G-buffer mode: parallax, shadows, post effects, SSAO and misc are hidden

    ///////////////////////
    // Data and variables
    cWidgetImage *mpShoulderHint[2];

    tWStringVec mvLangFiles;

    cWidgetTab *mpTabGame;
    cWidgetTab *mpTabGraphics;
    cWidgetTab *mpTabInput;
    cWidgetTab *mpTabSound;

    cWidgetButton *mpBOK;
    cWidgetButton *mpBCancel;

    // Tip Label
    cWidgetLabel *mpLTip;

    // Game
    cWidgetCheckBox *mpChBShowSubtitles;
    cWidgetCheckBox *mpChBShowEffectSubtitles;
    cWidgetComboBox *mpCBLanguage;
    cWidgetCheckBox *mpChBShowHints;
    cWidgetCheckBox *mpChBShowDeathHints;
    cWidgetCheckBox *mpChBShowCrosshair;
    cWidgetComboBox *mpCBFocusIconStyle;
    cWidgetComboBox *mpCBHandOrientation;
    cWidgetComboBox *mpCBMovementStyle;
    cWidgetCheckBox *mpChBShowCommentary;

    cWidgetLabel    *mpLFlash;
    cWidgetSlider   *mpSFlash;

    float mfFlashMin;
    float mfFlashMax;
    float mfFlashStep;

    cWidgetLabel    *mpLFOV;
    cWidgetSlider   *mpSFOV;

    float mfFOVMin;
    float mfFOVMax;
    float mfFOVStep;

    // Graphics;
    cWidgetDummy    *mpDBasicGfxOptions;
    cWidgetComboBox *mpCBResolution;
    cWidgetCheckBox *mpChBFullScreen;
    cWidgetCheckBox *mpChBVSync;
    cWidgetCheckBox *mpChBPotatoMode;

    cWidgetComboBox *mpCBTextureSizeLevel;

    cWidgetButton    *mpBToggleShowGfxOptions;
    cWidgetDummy    *mpDAdvancedGfxOptions;
    cWidgetComboBox *mpCBTextureFilter;

    cWidgetCheckBox *mpChBShadows;
    cWidgetComboBox *mpCBShadowQuality;
    cWidgetComboBox *mpCBShadowRes;

    cWidgetCheckBox *mpChBWorldReflection;
    cWidgetCheckBox *mpChBRefraction;
    cWidgetCheckBox *mpChBShaderWarming;
    cWidgetComboBox *mpCBMaxFramesAhead;
    cWidgetComboBox *mpCBLightColorGrade;

    cWidgetComboBox *mpCBAnisotropy;
    cWidgetCheckBox *mpChBParallax;
    cWidgetComboBox *mpCBParallaxQuality;

    cWidgetCheckBox    *mpChBBloom;
    cWidgetCheckBox *mpChBMotionBlur;
    cWidgetCheckBox *mpChBSepia;
    cWidgetCheckBox *mpChBRadialBlur;
    cWidgetCheckBox *mpChBInsanity;

    cWidgetCheckBox *mpChBSSAO;
    cWidgetComboBox *mpCBSSAOSamples;
    cWidgetComboBox *mpCBSSAOResolution;

    cWidgetLabel    *mpLGamma;
    cWidgetSlider    *mpSGamma;

    iWidget *mpLastFocusedWidget;
    bool mbHideWindow;

    // Input
    cWidgetCheckBox *mpChBInvertMouse;
    cWidgetCheckBox *mpChBSmoothMouse;

    cWidgetLabel    *mpLMouseSensitivity;
    cWidgetSlider    *mpSMouseSensitivity;

#if USE_GAMEPAD
    cWidgetComboBox *mpCBGamepadLayout;
    cWidgetCheckBox *mpChBGamepadInvertLook;
    cWidgetLabel    *mpLGamepadLookSensitivity;
    cWidgetSlider    *mpSGamepadLookSensitivity;
#endif

    cWidgetButton    *mpBKeyConfig;

    // Sound
    cWidgetLabel  *mpLVolume;
    cWidgetSlider *mpSVolume;
    cWidgetLabel  *mpLSoundVolume;
    cWidgetSlider *mpSSoundVolume;
    cWidgetLabel  *mpLMusicVolume;
    cWidgetSlider *mpSMusicVolume;

    cWidgetCheckBox *mpChBEnemyActivateSound;
    cWidgetCheckBox *mpChBInsanityRingSound;
    cWidgetCheckBox *mpChBTerrorSound;

    cWidgetLabel  *mpLSndDevice;
    cWidgetComboBox *mpCBSndDevice;
    cWidgetCheckBox *mpChBSndHardware;    // NULL when no device has hardware acceleration

    float mfGammaMin;
    float mfGammaMax;
    float mfGammaStep;

    float mfMouseSensitivityMin;
    float mfMouseSensitivityMax;
    float mfMouseSensitivityStep;

#if USE_GAMEPAD
    float mfGamepadLookSensitivityMin;
    float mfGamepadLookSensitivityMax;
    float mfGamepadLookSensitivityStep;
#endif

    float mfVolumeMin;
    float mfVolumeMax;
    float mfVolumeStep;

    // Old values
    tString msOldLanguage;
    float mfOldGamma;
    float mfOldSensitivity;
    float mfOldVolume;

    bool mbTipFadeRestart;
    bool mbTipWidgetUpdated;
    bool mbTipTextReset;
    iWidget *mpCurrentTipWidget;
    tOptionDataVec mvOptionData;

    bool mbSettingInitialValues;

    bool mbKeyConfigOpen;

    tVideoModeVec mvScreenSizes;

    tSoundDeviceVec mvSoundDevices;

    // Initial config
    static cResourceVarsObject mInitialValues;
    static cResourceVarsObject mCurrentValues;

    ///////////////////////
    // Widget callbacks
    bool Window_OnUpdate(iWidget* apWidget, const cGuiMessageData& aData);
    kGuiCallbackDeclarationEnd(Window_OnUpdate);

    bool Option_OnMouseOver(iWidget* apWidget, const cGuiMessageData& aData);
    kGuiCallbackDeclarationEnd(Option_OnMouseOver);

    bool Option_OnChangeValue(iWidget* apWidget, const cGuiMessageData& aData);
    kGuiCallbackDeclarationEnd(Option_OnChangeValue);

    bool FlashSlider_OnMove(iWidget* apWidget, const cGuiMessageData& aData);
    kGuiCallbackDeclarationEnd(FlashSlider_OnMove);

    bool FOVSlider_OnMove(iWidget* apWidget, const cGuiMessageData& aData);
    kGuiCallbackDeclarationEnd(FOVSlider_OnMove);

    bool GammaSlider_OnMove(iWidget* apWidget, const cGuiMessageData& aData);
    kGuiCallbackDeclarationEnd(GammaSlider_OnMove);

    bool MouseSensitivitySlider_OnMove(iWidget* apWidget, const cGuiMessageData& aData);
    kGuiCallbackDeclarationEnd(MouseSensitivitySlider_OnMove);

#if USE_GAMEPAD
    bool GamepadLayout_OnChange(iWidget* apWidget, const cGuiMessageData& aData);
    kGuiCallbackDeclarationEnd(GamepadLayout_OnChange);

    bool GamepadLookSensitivitySlider_OnMove(iWidget* apWidget, const cGuiMessageData& aData);
    kGuiCallbackDeclarationEnd(GamepadLookSensitivitySlider_OnMove);
#endif

    bool SoundSlider_OnMove(iWidget* apWidget, const cGuiMessageData& aData);
    kGuiCallbackDeclarationEnd(SoundSlider_OnMove);

    bool SoundVolumeSlider_OnMove(iWidget* apWidget, const cGuiMessageData& aData);
    kGuiCallbackDeclarationEnd(SoundVolumeSlider_OnMove);

    bool MusicVolumeSlider_OnMove(iWidget* apWidget, const cGuiMessageData& aData);
    kGuiCallbackDeclarationEnd(MusicVolumeSlider_OnMove);

    bool PressToggleShowGfxOptions(iWidget* apWidget, const cGuiMessageData& aData);
    kGuiCallbackDeclarationEnd(PressToggleShowGfxOptions);

    bool PressKeyConfig(iWidget* apWidget, const cGuiMessageData& aData);
    kGuiCallbackDeclarationEnd(PressKeyConfig);

    bool PressOK(iWidget* apWidget, const cGuiMessageData& aData);
    kGuiCallbackDeclarationEnd(PressOK);

    bool PressCancel(iWidget* apWidget, const cGuiMessageData& aData);
    kGuiCallbackDeclarationEnd(PressCancel);

    bool UIPressCancel(iWidget* apWidget, const cGuiMessageData& aData);
    kGuiCallbackDeclarationEnd(UIPressCancel);

    bool MessageBoxCallback(iWidget* apWidget, const cGuiMessageData& aData);
    kGuiCallbackDeclarationEnd(MessageBoxCallback);
};

//----------------------------------------------


#endif // LUX_MAIN_MENU_OPTIONS_H
