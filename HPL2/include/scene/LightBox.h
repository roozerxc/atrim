#ifndef HPL_LIGHT_BOX_H
#define HPL_LIGHT_BOX_H

#include "scene/Light.h"
#include "scene/SceneTypes.h"

namespace hpl
{

//------------------------------------------

class cLightBox : public iLight
{
public:
    cLightBox(tString asName, cResources *apResources);

    void SetSize(const cVector3f& avSize);
    inline const cVector3f &GetSize()
    {
        return mvSize;
    }

    void SetBlendFunc(eLightBoxBlendFunc aFunc)
    {
        mBlendFunc = aFunc;
    }
    eLightBoxBlendFunc GetBlendFunc()
    {
        return mBlendFunc;
    }

    bool IsVisible();

    void SetBoxLightPrio(int alX)
    {
        mlBoxLightPrio = alX;
    }
    inline int GetBoxLightPrio()const
    {
        return mlBoxLightPrio;
    }

    /**
     * Hemisphere ambient: surfaces facing down get the light color times this, surfaces
     * facing up the plain light color, blended by the normal. Relative to the light color,
     * so fades and flicker keep working. (1,1,1) is a flat box light, as in vanilla.
     */
    void SetGroundColorMul(const cColor &aColor)
    {
        mGroundColorMul = aColor;
        mbGroundColorMulSet = true;
    }
    void ClearGroundColorMul()
    {
        mGroundColorMul = cColor(1, 1);
        mbGroundColorMulSet = false;
    }
    const cColor &GetGroundColorMul() const
    {
        return mGroundColorMul;
    }
    /**
     * False if never set, then the renderer's default applies (see AmbientShading).
     */
    bool GetGroundColorMulSet() const
    {
        return mbGroundColorMulSet;
    }

private:
    void UpdateBoundingVolume();

    cVector3f mvSize;
    eLightBoxBlendFunc mBlendFunc;
    int mlBoxLightPrio;
    cColor mGroundColorMul;
    bool mbGroundColorMulSet;
};

};
#endif // HPL_LIGHT_BOX_H
