#include "graphics/LowLevelGraphics.h"

namespace hpl
{

//////////////////////////////////////////////////////////////////////////
// STATIC DATA
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

bool iLowLevelGraphics::mbForceShaderModel3And4Off = false;
bool iLowLevelGraphics::mbForceGLSL110 = false;
bool iLowLevelGraphics::mbForceNoStencil = false;
bool iLowLevelGraphics::mbForceRectAs2D = false;
bool iLowLevelGraphics::mbLogGLErrors = false;
int iLowLevelGraphics::mlMaxFramesAhead = -1;
int iLowLevelGraphics::mlFullscreenMode = 0;
bool iLowLevelGraphics::mbBorderlessScreenCapture = true;
bool iLowLevelGraphics::mbForceVertexArrays = false;
int iLowLevelGraphics::mlCompactVertices = 0;
bool iLowLevelGraphics::mbPostEffectsDisabled = false;
bool iLowLevelGraphics::mbRectAs2D = false;
int iLowLevelGraphics::mlNonPow2TexturesMode = -1;
bool iLowLevelGraphics::mbFastNonPow2Textures = true;

//-----------------------------------------------------------------------
}
