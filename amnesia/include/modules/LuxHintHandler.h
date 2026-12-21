#ifndef LUX_HINT_HANDLER_H
#define LUX_HINT_HANDLER_H

//----------------------------------------------

#include "LuxBase.h"

//---------------------------------------

class cLuxHintHandler : public iLuxUpdateable
{
    friend class cLuxHintHandler_SaveData;
public:
    cLuxHintHandler();
    ~cLuxHintHandler();

    void LoadFonts();
    void OnStart();
    void Update(double adFixedDelta);
    void LoadUserConfig();
    void SaveUserConfig();
    void Reset();
    void OnDraw(double adFrameTime);

    void DrawHintText(double adFrameTime, cGuiSet *apGuiSet);
    void UpdateHintText(double adFixedDelta);

    void SetActive(bool abX);
    bool IsActive()
    {
        return mbActive;
    }

    /**
    * if time shown is <=0 then the life time is calculated based on string length.
    */
    bool Add(const tString &asName, const tWString &asMessage, float afTimeShown);
    /**
    * Adds a hint from a language file entry. If the gamepad is in use and there is an entry with the same name
    * and "_Gamepad" at the end, then that one is shown instead.
    */
    bool Add(const tString &asName, const tString &asCat, const tString &asEntry, float afTimeShown);
    bool Remove(const tString &asName);

    void Block(const tString &asName);
    void UnBlock(const tString &asName);
    bool IsBlocked(const tString &asName);

private:
    //////////////////
    // Data
    iFontData *mpFont;

    float mfYPos;
    cVector2f mvFontSize;

    float mfTextDurationMul;

    cColor mHeaderColor;
    cColor mHeaderOscillateColor;
    cColor mTextColor;

    //////////////////
    // Variables
    bool mbActive;

    tStringSet m_setHintsGiven;
    tStringSet m_setHintsBlocked;

    cLinearOscillation mHintOscill;

    cInterpolatedFloat mfAlpha;
    float mfShowTextCount;
    tWString msCurrentText;
};

//----------------------------------------------


#endif // LUX_HINT_HANDLER_H
