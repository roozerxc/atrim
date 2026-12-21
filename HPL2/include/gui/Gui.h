#ifndef HPL_GUI_H
#define HPL_GUI_H

#include <map>

#include "engine/Updateable.h"

#include "gui/GuiTypes.h"
#include "system/SystemTypes.h"

namespace hpl
{

class cResources;
class cGraphics;
class cSound;
class cScene;
class cInput;

class cGuiSet;
class cGuiSkin;
class cGuiGfxElement;

class iGuiMaterial;
class iTexture;

//------------------------------------------------

typedef std::map<tString, cGuiSkin *> tGuiSkinMap;
typedef tGuiSkinMap::iterator tGuiSkinMapIt;

//-------------------------------------

typedef std::map<tString, eGuiSkinGfx> tGuiSkinGfxMap;
typedef tGuiSkinGfxMap::iterator tGuiSkinGfxMapIt;

typedef std::map<tString, eGuiSkinFont> tGuiSkinFontMap;
typedef tGuiSkinFontMap::iterator tGuiSkinFontMapIt;

typedef std::map<tString, eGuiSkinAttribute> tGuiSkinAttributeMap;
typedef tGuiSkinAttributeMap::iterator tGuiSkinAttributeMapIt;


//------------------------------------------------

class cGui : public iUpdateable
{
public:
    cGui();
    ~cGui();

    ///////////////////////////////
    // General

    void Init(    cResources *apResources, cGraphics* apGraphics,
                  cSound *apSound, cScene *apScene, cInput *apInput);

    void Update(double adFixedDelta);
    void OnDraw(double adFrameTime);
    void OnPostBufferSwap();

    iGuiMaterial *GetMaterial(eGuiMaterial aType);

    ///////////////////////////////
    // Skins
    cGuiSkin *CreateSkin(const tString& asFile);

    eGuiSkinGfx GetSkinGfxFromString(const tString& asType);
    eGuiSkinFont GetSkinFontFromString(const tString& asType);
    eGuiSkinAttribute GetSkinAttributeFromString(const tString& asType);

    tString GetSkinGfxString(eGuiSkinGfx aType);
    tString GetSkinFontString(eGuiSkinFont aType);
    tString GetSkinAttributeString(eGuiSkinAttribute aType);

    ///////////////////////////////
    // Sets
    cGuiSet *CreateSet(const tString& asName, cGuiSkin *apSkin);
    cGuiSet *GetSetFromName(const tString& asName);
    void SetFocus(cGuiSet* apSet);
    void SetFocusByName(const tString& asSetName);
    cGuiSet *GetFocusedSet()
    {
        return mpSetInFocus;
    }
    void DestroySet(cGuiSet *apSet);

    ///////////////////////////////
    // Graphics creation
    cGuiGfxElement *CreateGfxFilledRect(const cColor& aColor, eGuiMaterial aMaterial, bool abAddToList = true);

    cGuiGfxElement *CreateGfxImage(    const tString &asFile, eGuiMaterial aMaterial,
                                       const cColor& aColor = cColor(1, 1), bool abAddToList = true);

    cGuiGfxElement *CreateGfxTexture(    const tString &asFile, eGuiMaterial aMaterial,
                                         eTextureType aTextureType = eTextureType_2D,
                                         const cColor& aColor = cColor(1, 1),
                                         bool abMipMaps = false,
                                         bool abAddToList = true);

    cGuiGfxElement *CreateGfxTexture(    iTexture *apTexture, bool abAutoDestroyTexture,
                                         eGuiMaterial aMaterial,
                                         const cColor& aColor = cColor(1, 1), bool abAddToList = true,
                                         const cVector2f& avStartUV = 0, const cVector2f& avEndUV = 1);


    /**
     * Loads several images asFile+00, etc. Used for animations.Must have extension!
     */
    cGuiGfxElement *CreateGfxImageBuffer(    const tString &asFile, eGuiMaterial aMaterial,
            bool abCreateAnimation = true,
            const cColor& aColor = cColor(1, 1), bool abAddToList = true);

    void DestroyGfx(cGuiGfxElement* apGfx);

    ///////////////////////////////
    // Text icons

    /**
     * Images that can be used as characters in any text. The character is klTextIconFirstChar + index, in the
     * Unicode private use area. They are measured, word wrapped and aligned like any other character, and scale with
     * the font size. They keep their own colors and only use the alpha of the text color.
     */
    static const int klTextIconFirstChar = 0xF700;
    static const int klTextIconNum = 32;

    void SetTextIcon(int alIndex, cGuiGfxElement* apGfx);
    /**
     * Get the icon a character stands for, NULL if it is a normal character
     */
    cGuiGfxElement *GetTextIcon(wchar_t aChar)
    {
        int lIndex = (int)aChar - klTextIconFirstChar;
        return lIndex >= 0 && lIndex < klTextIconNum ? mvTextIcons[lIndex] : NULL;
    }
    /**
     * Size of an icon in a text, the width is also how far it moves the text
     */
    cVector2f GetTextIconSize(cGuiGfxElement* apGfx, const cVector2f& avFontSize);

    ///////////////////////////////
    // Input sending TODO (need some other way to pass key modifiers, but this will do now)
    bool SendMousePos(const cVector2l &avPos, const cVector2l &avRel);
    bool SendMouseClickDown(eGuiMouseButton aButton, int alKeyModifiers = 0);
    bool SendMouseClickUp(eGuiMouseButton aButton, int alKeyModifiers = 0);
    bool SendMouseDoubleClick(eGuiMouseButton aButton, int alKeyModifiers = 0);

    bool SendKeyPress(const cKeyPress& keyPress);
    bool SendKeyRelease(const cKeyPress& keyPress);
#if USE_GAMEPAD
    bool SendGamepadInput(const cGamepadInputData& aInput);
#endif
    bool SendUIArrowPress(eUIArrow aX);
    bool SendUIArrowRelease(eUIArrow aX);

    bool SendUIButtonPress(eUIButton aX);
    bool SendUIButtonRelease(eUIButton aX);
    bool SendUIButtonDoublePress(eUIButton aX);

    eMouseButton TranslateGuiMouseToMouse(eGuiMouseButton aButton);
    eGuiMouseButton TranslateMouseToGuiMouse(eMouseButton aButton);

    ///////////////////////////////
    // Properties
    cResources *GetResources()
    {
        return mpResources;
    }
    cInput    *GetInput()
    {
        return mpInput;
    }



    static cGuiGfxElement *mpGfxRect;

private:
    void GenerateSkinTypeStrings();

    cResources *mpResources;
    cGraphics *mpGraphics;
    cSound *mpSound;
    cScene *mpScene;
    cInput *mpInput;

    cGuiSet *mpSetInFocus;

    tGuiSetMap m_mapSets;
    tGuiSkinMap m_mapSkins;

    iGuiMaterial *mvMaterials[eGuiMaterial_LastEnum];

    cGuiGfxElement *mvTextIcons[klTextIconNum];

    tGuiGfxElementList mlstGfxElements;
    tGuiGfxElementList mlstToBeDestroyedGfxElements;

    tGuiSkinGfxMap m_mapSkinGfxStrings;
    tGuiSkinFontMap m_mapSkinFontStrings;
    tGuiSkinAttributeMap m_mapSkinAttributeStrings;

    unsigned long mlLastRenderTime;
};

};
#endif // HPL_GUI_H
