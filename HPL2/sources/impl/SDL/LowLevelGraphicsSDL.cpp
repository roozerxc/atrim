#ifdef _WIN32
#include "impl/Win32/PlatformWin32.h"
#pragma comment(lib, "OpenGL32.lib")
#pragma comment(lib, "GLu32.lib")
#endif

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <vector>

#include "system/LowLevelSystem.h"
#include "system/Platform.h"
#include "system/Mutex.h"

#include "impl/SDL/LowLevelGraphicsIcon.h"
#include "impl/SDL/LowLevelGraphicsSDL.h"
#include "impl/SDL/SDLFontData.h"
#include "impl/SDL/SDLTexture.h"
#include "impl/OpenGL/GLSLShader.h"
#include "impl/OpenGL/GLSLProgram.h"
#include "impl/OpenGL/VertexBufferOGL_Array.h"
#include "impl/OpenGL/VertexBufferOGL_VBO.h"
#include "impl/OpenGL/FrameBufferGL.h"
#include "impl/OpenGL/OcclusionQueryOGL.h"

#include "graphics/Bitmap.h"

#ifdef __APPLE__
#include <OpenGL/OpenGL.h>
#endif

#include "SDL/SDL_syswm.h"

#ifndef _WIN32
#if defined __ppc__ || defined(__LP64__)
#define CALLBACK
#else
#define CALLBACK __attribute__ ((__stdcall__))
#endif
#endif

#include "system/FrameProfiler.h"

namespace hpl
{

//Makes the GPU finish all it has been given, so the frame profiler can time it.
static void FrameProfilerGpuSync()
{
    glFinish();
}


//Fixed function texture units that have a texture matrix (rect textures backed by 2D textures).
static const int kRectMatrixUnits = 8;
static bool gvRectMatrixSet[kRectMatrixUnits] = {false, false, false, false, false, false, false, false};
static float gvRectMatrixScale[kRectMatrixUnits][2];

//Checks if the GLSL compiler knows sampler2DRect. Old ATI drivers (before Catalyst 7.x)
//have rect textures, but only for fixed function.
static bool TestRectSamplerSupport()
{
    const char *pSource =
        "#extension GL_ARB_texture_rectangle : enable\n"
        "uniform sampler2DRect aMap;\n"
        "void main()\n"
        "{\n"
        "    gl_FragColor = texture2DRect(aMap, gl_FragCoord.xy);\n"
        "}\n";

    GLuint lShader = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(lShader, 1, &pSource, NULL);
    glCompileShader(lShader);

    GLint lStatus = GL_FALSE;
    glGetShaderiv(lShader, GL_COMPILE_STATUS, &lStatus);
    glDeleteShader(lShader);

    return lStatus != GL_FALSE;
}

//Draws a mipmapped, repeating texture (like a material texture) of the given size on a few
//quads and returns the fastest of some rounds in ms.
static double TimeTexturedQuads(int alTexSize)
{
    std::vector<unsigned char> vPixels(alTexSize * alTexSize * 4);
    for(size_t i = 0; i < vPixels.size(); ++i)
    {
        vPixels[i] = (unsigned char)((i * 37) & 0xFF);
    }

    GLuint lTex = 0;
    glGenTextures(1, &lTex);
    glBindTexture(GL_TEXTURE_2D, lTex);

    //Full mip chain, each level is the previous one halved and rounded down.
    int lSize = alTexSize;
    for(int lLevel = 0; ; ++lLevel)
    {
        glTexImage2D(GL_TEXTURE_2D, lLevel, GL_RGBA8, lSize, lSize, 0, GL_RGBA, GL_UNSIGNED_BYTE, &vPixels[0]);
        if(lSize == 1)
        {
            break;
        }
        lSize = lSize / 2 > 1 ? lSize / 2 : 1;
    }

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glEnable(GL_TEXTURE_2D);

    //The first round also uploads the texture, the fastest round is what counts.
    double fBestMs = -1.0;
    for(int lRound = 0; lRound < 4; ++lRound)
    {
        glFinish();
        double fStart = cPlatform::GetApplicationTimeX();
        for(int i = 0; i < 8; ++i)
        {
            glBegin(GL_QUADS);
            glTexCoord2f(0.0f, 0.0f);
            glVertex2f(-1.0f, -1.0f);
            glTexCoord2f(3.0f, 0.0f);
            glVertex2f(1.0f, -1.0f);
            glTexCoord2f(3.0f, 3.0f);
            glVertex2f(1.0f, 1.0f);
            glTexCoord2f(0.0f, 3.0f);
            glVertex2f(-1.0f, 1.0f);
            glEnd();
        }
        glFinish();
        double fMs = (cPlatform::GetApplicationTimeX() - fStart) * 1000.0;
        if(fBestMs < 0 || fMs < fBestMs)
        {
            fBestMs = fMs;
        }
    }

    glDisable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, 0);
    glDeleteTextures(1, &lTex);

    return fBestMs;
}

//Checks if the card draws non power of two textures itself.
static bool TestFastNonPow2Textures(const cVector2l& avScreenSize, double *apPow2Ms, double *apNonPow2Ms)
{
    *apPow2Ms = -1.0;
    *apNonPow2Ms = -1.0;

    if(!GLEW_ARB_texture_non_power_of_two)
    {
        return false;
    }

    while(glGetError() != GL_NO_ERROR);

    int lViewW = avScreenSize.x < 256 ? avScreenSize.x : 256;
    int lViewH = avScreenSize.y < 256 ? avScreenSize.y : 256;
    glViewport(0, 0, lViewW, lViewH);

    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    glActiveTextureARB(GL_TEXTURE0_ARB);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);
    glDisable(GL_ALPHA_TEST);
    glDisable(GL_LIGHTING);
    glColor4f(1.0f, 1.0f, 1.0f, 1.0f);

    *apPow2Ms = TimeTexturedQuads(256);
    *apNonPow2Ms = TimeTexturedQuads(250);

    glClear(GL_COLOR_BUFFER_BIT);
    glViewport(0, 0, avScreenSize.x, avScreenSize.y);
    bool bError = glGetError() != GL_NO_ERROR;
    while(glGetError() != GL_NO_ERROR);

    if(bError)
    {
        return false;
    }

    //In hardware both take about the same time, in software it is many times slower.
    return *apNonPow2Ms <= *apPow2Ms * 4.0 + 2.0;
}

static int glCurrentActiveTextureUnit = -1;
static inline void SetGLActiveTextureUnit(unsigned int alUnit)
{
    if(glCurrentActiveTextureUnit == (int)alUnit)
    {
        return;
    }
    glCurrentActiveTextureUnit = (int)alUnit;
    glActiveTextureARB(GL_TEXTURE0_ARB + alUnit);
}

//////////////////////////////////////////////////////////////////////////
// CONSTRUCTORS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

cLowLevelGraphicsSDL::cLowLevelGraphicsSDL()
{
    mlBatchArraySize = 65536;
    mlVertexCount = 0;
    mlIndexCount = 0;
    mpScreen = 0;
    mbGrab = false;

    mbDoubleSidedStencilIsSet = false;

    mpFrameBuffer = NULL;

    for(int i = 0; i < kMaxTextureUnits; i++)
    {
        mvCurrentTextureTarget[i] = 0;
        mvCurrentTextureHandle[i] = 0;
    }

    //Create the batch arrays:
    mlBatchStride = 13;
    //3 Pos floats, 4 color floats, 3 Tex coord floats .
    mpVertexArray = (float*)hplMalloc(sizeof(float) * mlBatchStride * mlBatchArraySize);
    mpIndexArray = (unsigned int*)hplMalloc(sizeof(unsigned int) * mlBatchArraySize); //Index is one int.

    for(int i = 0; i < kMaxTextureUnits; i++)
    {
        mpTexCoordArray[i] = (float*)hplMalloc(sizeof(float) * 3 * mlBatchArraySize);
        mbTexCoordArrayActive[i] = false;
        mlTexCoordArrayCount[i] = 0;
    }

    mbInitHasBeenRun = false;

    mbPolygonOffsetActive = false;
    mfPolygonOffsetBias = 0.0f;
    mfPolygonOffsetSlope = 0.0f;

    mlStencilWriteMask = 0xFFFFFFFF; // default for GL !
}

//-----------------------------------------------------------------------

cLowLevelGraphicsSDL::~cLowLevelGraphicsSDL()
{
    hplFree(mpVertexArray);
    hplFree(mpIndexArray);
    for(int i = 0; i < kMaxTextureUnits; i++)
    {
        hplFree(mpTexCoordArray[i]);
    }
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// GENERAL SETUP
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

void CALLBACK OGLDebugOutputCallback(GLenum alSource, GLenum alType, GLuint alID, GLenum alSeverity, GLsizei alLength, const GLchar* apMessage, GLvoid* apUserParam)
{
    Log("Source: %d Type: %d Id: %d Severity: %d '%s'\n", alSource, alType, alID, alSeverity, apMessage);
}

//-----------------------------------------------------------------------

bool cLowLevelGraphicsSDL::Init(int alWidth, int alHeight, int alBpp, bool abFullscreen,
                                eGpuProgramFormat aGpuProgramFormat, const tString& asWindowCaption,
                                const cVector2l &avWindowPos)
{
    mvScreenSize.x = alWidth;
    mvScreenSize.y = alHeight;
    mlBpp = alBpp;
    mbFullscreen = abFullscreen;

    mGpuProgramFormat = aGpuProgramFormat;
    if(mGpuProgramFormat == eGpuProgramFormat_LastEnum)
    {
        mGpuProgramFormat = eGpuProgramFormat_GLSL;
    }

    //Set some GL Attributes
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);

    SDL_GL_SetAttribute(SDL_GL_RED_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_GREEN_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_BLUE_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE, 8);

    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);

    unsigned int mlFlags = SDL_OPENGL;

#ifdef _WIN32
    bool abBorderless = false;
    int lBorderlessX = 0;
    int lBorderlessY = 0;

    bool bUseBorderless = false;
    if(abFullscreen)
    {
        switch(GetFullscreenMode())
        {
        case 1:
            bUseBorderless = false;
            Log(" FullscreenMode 1: exclusive fullscreen\n");
            break;
        case 2:
            bUseBorderless = true;
            Log(" FullscreenMode 2: borderless window\n");
            break;
        default:
            bUseBorderless = cPlatformWin32::DWMCompositorActive();
            Log(" FullscreenMode 0 (auto): %s\n", bUseBorderless ? "borderless window, DWM is on" : "exclusive fullscreen");
            break;
        }
    }

    if(bUseBorderless)
    {
        abBorderless = true;
        abFullscreen = false;

        mlFlags |= SDL_NOFRAME;

        //The monitor's size in window units. SDL_GetVideoInfo gives the display mode in real pixels,
        //which is too big for the window when the process is not DPI aware on a scaled display.
        if(cPlatformWin32::GetFullscreenMonitorRect(lBorderlessX, lBorderlessY, alWidth, alHeight) == false)
        {
            const SDL_VideoInfo* iVideoInfo = SDL_GetVideoInfo();
            if(iVideoInfo)
            {
                alWidth = iVideoInfo->current_w;
                alHeight = iVideoInfo->current_h;
            }
        }

        //Have SDL create the window right on the monitor, instead of moving it there afterwards.
        //It is then never seen at another place, and OBS and Windows see a fullscreen window from
        //its first frame. Static, since some putenv implementations keep the pointer.
        static char sWindowPosEnv[64];
        sprintf(sWindowPosEnv, "SDL_VIDEO_WINDOW_POS=%d,%d", lBorderlessX, lBorderlessY);
        SDL_putenv(sWindowPosEnv);
    }
#endif

    if(abFullscreen)
    {
        mlFlags |= SDL_FULLSCREEN;
    }

    // If caption set before engine creation, no chance for the "SDL_App" to appear for even a msec
    SetWindowCaption(asWindowCaption);
    SetWindowIcon();

    Log(" Setting video mode: %d x %d - %d bpp\n", alWidth, alHeight, alBpp);
    mpScreen = SDL_SetVideoMode( alWidth, alHeight, alBpp, mlFlags);
    if(mpScreen == NULL)
    {
        Error("Could not set display mode setting a lower one!\n");
        mvScreenSize = cVector2l(640, 480);

        mpScreen = SDL_SetVideoMode( mvScreenSize.x, mvScreenSize.y, alBpp, mlFlags);
        if(mpScreen == NULL)
        {
            FatalError("Unable to initialize display!\n");
            return false;
        }
        else
        {
            cPlatform::CreateMessageBox(_W("Warning!"), _W("Could not set displaymode and 640x480 is used instead!\n"));
        }
    }

    // update with the screen size ACTUALLY obtained
    mvScreenSize = cVector2l(mpScreen->w, mpScreen->h);
#ifdef _WIN32
    if(abBorderless)
    {
        //Only for this window, an "=" alone removes it.
        SDL_putenv("SDL_VIDEO_WINDOW_POS=");
    }

    //////////////////////////////
    // Set up window position
    if(abFullscreen == false)
    {
        SDL_SysWMinfo pInfo;
        SDL_VERSION(&pInfo.version);

        if(SDL_GetWMInfo(&pInfo) > 0)
        {
            if(abBorderless)
            {
                //One pixel wider for screen capture, see SetBorderlessScreenCapture. The extra column is
                //on the right, since the picture is drawn from the left (glViewport at 0,0): nothing moves,
                //and mouse positions stay the same.
                int lWindowWidth = alWidth;
                if(GetBorderlessScreenCapture())
                {
                    lWindowWidth += 1;
                    Log(" Borderless window is 1 pixel wider than the monitor, for screen capture\n");
                }

                //The window is there already, this makes sure of it (and of its style).
                SetWindowPos(pInfo.window, HWND_TOP, lBorderlessX, lBorderlessY, lWindowWidth, alHeight, SWP_FRAMECHANGED | SWP_SHOWWINDOW);
            }
            else if(avWindowPos.x >= 0 && avWindowPos.y >= 0)
            {
                SetWindowPos(pInfo.window, HWND_TOP, avWindowPos.x, avWindowPos.y, 0, 0, SWP_NOSIZE);
            }
        }
    }
#endif
    if (mbGrab)
    {
        SetWindowGrab(true);
    }

    Log(" Init Glew...");
    if(glewInit() == GLEW_OK)
    {
        Log("OK\n");
    }
    else
    {
        Log("Failed\n");
        Error("Couldn't init glew!\n");
    }

    //Must be known before any texture or shader is created.
    mbRectAs2D = false;
    if(GLEW_VERSION_2_0 || GLEW_ARB_fragment_shader)
    {
        bool bRectSamplers = TestRectSamplerSupport();
        if(bRectSamplers == false || mbForceRectAs2D)
        {
            if(GLEW_VERSION_2_0 || GLEW_ARB_texture_non_power_of_two)
            {
                mbRectAs2D = true;
            }
            else
            {
                Error("GLSL has no rect samplers and there are no non power of two textures, shaders using screen textures will fail!\n");
            }
        }
        while(glGetError() != GL_NO_ERROR);
    }

    //Must be known before any texture is loaded.
    mdNonPow2TestPow2Ms = -1.0;
    mdNonPow2TestNonPow2Ms = -1.0;
    if(mlNonPow2TexturesMode == 1)
    {
        mbFastNonPow2Textures = true;
    }
    else if(mlNonPow2TexturesMode == 0)
    {
        mbFastNonPow2Textures = false;
    }
    else
    {
        mbFastNonPow2Textures = TestFastNonPow2Textures(mvScreenSize, &mdNonPow2TestPow2Ms, &mdNonPow2TestNonPow2Ms);
    }

    ///Setup up windows specifc context:
#if defined(_WIN32)
    mGLContext = wglGetCurrentContext();
    mDeviceContext = wglGetCurrentDC();
#endif

    //Turn off cursor as default
    ShowCursor(false);

    //Gamma
    mfGammaCorrection = 1.0f;

    //GL
    Log(" Setting up OpenGL\n");
    SetupGL();

    //Set the clear color
    SDL_GL_SwapBuffers();

    mbInitHasBeenRun = true;

    /*if(GLEW_ARB_debug_output)
    {
        glDebugMessageCallbackARB(&OGLDebugOutputCallback, NULL);
        glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS_ARB);
    }
    else
    {
        Warning("OGL debug output not supported!\n");
    }*/


    return true;
}

//-----------------------------------------------------------------------

void cLowLevelGraphicsSDL::SetupGL()
{
    ///////////////////////////////
    // Setup variables
    mColorWrite.r = true;
    mColorWrite.g = true;
    mColorWrite.b = true;
    mColorWrite.a = true;
    mbDepthWrite = true;

    mbCullActive = true;
    mCullMode = eCullMode_CounterClockwise;

    mbDepthTestActive = true;
    mDepthTestFunc = eDepthTestFunc_LessOrEqual;

    mfDepthRangeNear = 0.0f;
    mfDepthRangeFar = 1.0f;

    mbAlphaTestActive = false;
    mAlphaTestFunc = eAlphaTestFunc_GreaterOrEqual;
    mfAlphaTestFuncRef = 0.6f;

    mbScissorActive = false;
    mvScissorPos = 0;
    mvScissorSize = mvScreenSize;
    mlScissorFrameBufferHeight = -1;

    mbBlendActive = false;

    mpFrameBuffer = NULL;
    mvFrameBufferPos = 0;
    mvFrameBufferSize = mvScreenSize;
    mvFrameBufferTotalSize = mvScreenSize;

    /////  BEGIN BATCH ARRAY STUFF ///////////////

    //Enable all the vertex arrays that are used:
    glEnableClientState(GL_VERTEX_ARRAY ); //The positions
    glEnableClientState(GL_COLOR_ARRAY ); //The color
    glEnableClientState(GL_TEXTURE_COORD_ARRAY); //Tex coords
    glDisableClientState(GL_NORMAL_ARRAY);

    //Disable the once not used.
    glDisableClientState(GL_INDEX_ARRAY); //color index
    glDisableClientState(GL_EDGE_FLAG_ARRAY);
    cVertexBufferOGL_VBO::InvalidateClientStateCache();

    ///// END BATCH ARRAY STUFF ///////////////

    ///////////////////////////////
    //Inits GL stuff
    //Set Shade model and clear color.
    glShadeModel(GL_SMOOTH);
    glClearColor(0.0f, 0.0f, 0.0f, 0.0f);

    ///////////////////////////////
    //Depth Test setup
    glClearDepth(1.0f);//VAlues buffer is cleared with

    glEnable(GL_DEPTH_TEST); //enable depth testing
    glDepthFunc(GL_LEQUAL); //function to do depth test with

    glDisable(GL_ALPHA_TEST);
    glAlphaFunc(GL_GREATER, 0.6f);

    glDepthMask(true);

    ///////////////////////////////
    //Render Settings
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glFrontFace(GL_CW);
    glCurrentActiveTextureUnit = -1;

    glDisable(GL_SCISSOR_TEST);
    glScissor(mvScissorPos.x, (mvScissorSize.y - mvScissorPos.y - 1) - mvScissorSize.y, mvScissorSize.x, mvScissorSize.y);
    glDisable(GL_BLEND);

    ///////////////////////////////
    //Set best perspective correction
    glHint(GL_PERSPECTIVE_CORRECTION_HINT, GL_NICEST);

    ///////////////////////////////
    //Stencil setup
    glClearStencil(0);

    ///////////////////////////////
    //Clear the screen
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);

    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();

    cFrameProfiler::SetGpuSyncFunc(FrameProfilerGpuSync);

    //Show some info
    Log("  Vendor: %s\n", glGetString(GL_VENDOR));
    Log("  Renderer: %s\n", glGetString(GL_RENDERER));
    Log("  Version: %s\n", glGetString(GL_VERSION));
    GLint lMaxTextureSize = 0;
    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &lMaxTextureSize);
    Log("  Max texture size: %d\n", (int)lMaxTextureSize);
    Log("  Max texture image units: %d\n", GetCaps(eGraphicCaps_MaxTextureImageUnits));
    Log("  Max texture coord units: %d\n", GetCaps(eGraphicCaps_MaxTextureCoordUnits));
    Log("  Max user clip planes: %d\n", GetCaps(eGraphicCaps_MaxUserClipPlanes));
    Log("  Two sided stencil: %d\n", GetCaps(eGraphicCaps_TwoSideStencil));
    Log("  Vertex Buffer Object: %d\n", GetCaps(eGraphicCaps_VertexBufferObject));

    Log("  Anisotropic filtering: %d\n", GetCaps(eGraphicCaps_AnisotropicFiltering));
    if(GetCaps(eGraphicCaps_AnisotropicFiltering))
    {
        Log("  Max Anisotropic degree: %d\n", GetCaps(eGraphicCaps_MaxAnisotropicFiltering));
    }

    Log("  Texture compression: %d\n", GetCaps(eGraphicCaps_TextureCompression));

    Log("  Auto generate MipMaps: %d\n", GetCaps(eGraphicCaps_AutoGenerateMipMaps));

    Log("  Render to texture: %d\n", GetCaps(eGraphicCaps_RenderToTexture));
    Log("  Max draw buffers: %d\n", GetCaps(eGraphicCaps_MaxDrawBuffers));
    Log("  Max color render targets: %d\n", GetCaps(eGraphicCaps_MaxColorRenderTargets));

    Log("  Packed depth-stencil: %d\n", GetCaps(eGraphicCaps_PackedDepthStencil));

    Log("  Texture float: %d\n", GetCaps(eGraphicCaps_TextureFloat));

    Log("  GLSL Version: %s\n", glGetString(GL_SHADING_LANGUAGE_VERSION));
    if(GetCaps(eGraphicCaps_GLSLVersion) < 120)
    {
        Log("  GLSL 1.20 not available%s, shaders will be compiled as GLSL 1.10\n", mbForceGLSL110 ? " (ForceGLSL110 is on)" : "");
    }
    {
        GLint lVtxUniforms = 0, lVtxAttribs = 0;
        glGetIntegerv(GL_MAX_VERTEX_UNIFORM_COMPONENTS_ARB, &lVtxUniforms);
        glGetIntegerv(GL_MAX_VERTEX_ATTRIBS_ARB, &lVtxAttribs);
        Log("  Max vertex uniform components: %d\n", lVtxUniforms);
        Log("  Max vertex attribs: %d\n", lVtxAttribs);
    }
    Log("  ShaderModel 2: %d\n", GetCaps(eGraphicCaps_ShaderModel_2));
    Log("  ShaderModel 3: %d\n", GetCaps(eGraphicCaps_ShaderModel_3));
    Log("  ShaderModel 4: %d\n", GetCaps(eGraphicCaps_ShaderModel_4));
    Log("  Shader texture LOD: %d\n", GetCaps(eGraphicCaps_ShaderTextureLod));

    Log("  OGL ATIFragmentShader: %d\n", GetCaps(eGraphicCaps_OGL_ATIFragmentShader));
    Log("  ATI shadow map workaround: %d\n", GetCaps(eGraphicCaps_ATIShadowMapWorkaround));
    {
        GLint lRed = 0, lGreen = 0, lBlue = 0, lAlpha = 0, lDepth = 0, lStencil = 0;
        glGetIntegerv(GL_RED_BITS, &lRed);
        glGetIntegerv(GL_GREEN_BITS, &lGreen);
        glGetIntegerv(GL_BLUE_BITS, &lBlue);
        glGetIntegerv(GL_ALPHA_BITS, &lAlpha);
        glGetIntegerv(GL_DEPTH_BITS, &lDepth);
        glGetIntegerv(GL_STENCIL_BITS, &lStencil);
        Log("  Window bits: R%d G%d B%d A%d depth %d stencil %d\n", lRed, lGreen, lBlue, lAlpha, lDepth, lStencil);
        if(lRed < 8)
        {
            Warning("The window has %d bit color! The desktop is probably set to 16 bit, set it to 32 bit (or run fullscreen) for correct colors.\n",
                    lRed + lGreen + lBlue);
        }

        //What an RGBA8 texture really gets. The deferred renderer packs depth into 8 bit channels.
        GLuint lTex = 0;
        GLint lTexRed = 0, lTexAlpha = 0;
        glGenTextures(1, &lTex);
        glBindTexture(GL_TEXTURE_2D, lTex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 16, 16, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
        glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_RED_SIZE, &lTexRed);
        glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_ALPHA_SIZE, &lTexAlpha);
        glBindTexture(GL_TEXTURE_2D, 0);
        glDeleteTextures(1, &lTex);
        while(glGetError() != GL_NO_ERROR);

        Log("  RGBA8 texture bits: R%d A%d\n", lTexRed, lTexAlpha);
        if(lTexRed < 8)
        {
            Warning("The driver gives %d bit channels for RGBA8 textures! Lighting will have bands and stripes. "
                    "Set the texture quality / texture preference in the driver control panel to the highest and the desktop to 32 bit.\n", lTexRed);
        }
    }
    Log("  Compact vertices: %d\n", mlCompactVertices);
    if(mbForceVertexArrays)
    {
        Log("  ForceVertexArrays is on, no vertex buffer objects are used\n");
    }
    if(mbPostEffectsDisabled)
    {
        Log("  DisablePostEffects is on\n");
    }
    if(mbLogGLErrors)
    {
        Log("  LogGLErrors is on\n");
    }
    Log("  Rect textures: %s\n", mbRectAs2D ? (mbForceRectAs2D ? "as 2D textures (ForceRectAs2D is on)" :
            "as 2D textures (GLSL has no sampler2DRect)") : "native");
    if(mlNonPow2TexturesMode == 1)
    {
        Log("  Non power of two textures: on (NonPow2Textures is 1)\n");
    }
    else if(mlNonPow2TexturesMode == 0)
    {
        Log("  Non power of two textures: off (NonPow2Textures is 0)\n");
    }
    else if(mdNonPow2TestNonPow2Ms < 0)
    {
        Log("  Non power of two textures: off (no GL_ARB_texture_non_power_of_two)\n");
    }
    else
    {
        Log("  Non power of two textures: %s (pow2 %.2f ms, non pow2 %.2f ms)\n",
            mbFastNonPow2Textures ? "fast" : "off (drawn in software)", mdNonPow2TestPow2Ms, mdNonPow2TestNonPow2Ms);
    }
    if(mbFastNonPow2Textures == false)
    {
        Log("  Mipmapped textures that are not power of two sized are shown as UNEVENTEXTURE\n");
    }

}
//-----------------------------------------------------------------------

int cLowLevelGraphicsSDL::GetCaps(eGraphicCaps aType)
{
    switch(aType)
    {
    case eGraphicCaps_TextureTargetRectangle:
        return 1;//GLEW_ARB_texture_rectangle?1:0;

    case eGraphicCaps_VertexBufferObject:
        return GLEW_ARB_vertex_buffer_object ? 1 : 0;
    case eGraphicCaps_TwoSideStencil:
    {
        if(GLEW_EXT_stencil_two_side)
        {
            return 1;
        }
        else if(GLEW_ATI_separate_stencil)
        {
            return 1;
        }
        else
        {
            return 0;
        }
    }

    case eGraphicCaps_MaxTextureImageUnits:
    {
        int lUnits;
        glGetIntegerv(GL_MAX_TEXTURE_IMAGE_UNITS_ARB, (GLint *)&lUnits);
        return lUnits;
    }

    case eGraphicCaps_MaxTextureCoordUnits:
    {
        int lUnits;
        glGetIntegerv(GL_MAX_TEXTURE_COORDS_ARB, (GLint *)&lUnits);
        return lUnits;
    }
    case eGraphicCaps_MaxUserClipPlanes:
    {
        int lClipPlanes;
        glGetIntegerv( GL_MAX_CLIP_PLANES, (GLint *)&lClipPlanes);
        return lClipPlanes;
    }

    case eGraphicCaps_AnisotropicFiltering:
        return GLEW_EXT_texture_filter_anisotropic ? 1 : 0;

    case eGraphicCaps_MaxAnisotropicFiltering:
    {
        if(!GLEW_EXT_texture_filter_anisotropic)
        {
            return 0;
        }

        float fMax;
        glGetFloatv(GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT, &fMax);
        return (int)fMax;
    }

    case eGraphicCaps_TextureCompression:
        return GLEW_ARB_texture_compression  ? 1 : 0;

    case eGraphicCaps_AutoGenerateMipMaps:
        return GLEW_SGIS_generate_mipmap ? 1 : 0;

    case eGraphicCaps_RenderToTexture:
        return GLEW_EXT_framebuffer_object ? 1 : 0;

    case eGraphicCaps_MaxDrawBuffers:
    {
        GLint lMaxbuffers;
        glGetIntegerv(GL_MAX_DRAW_BUFFERS, &lMaxbuffers);
        return lMaxbuffers;
    }
    case eGraphicCaps_PackedDepthStencil:
        return GLEW_EXT_packed_depth_stencil ? 1 : 0;
    case eGraphicCaps_TextureFloat:
        return GLEW_ARB_texture_float ? 1 : 0;

    case eGraphicCaps_PolygonOffset:
        return 1;    //OpenGL always support it!

    case eGraphicCaps_ShaderModel_2:
        return (GLEW_ARB_fragment_program || GLEW_ARB_fragment_shader) ? 1 : 0;
#ifdef __APPLE__
    // Force return false for OS X as dynamic branching doesn't work well (it's slow)
    case eGraphicCaps_ShaderModel_3:
        return 0;
    case eGraphicCaps_ShaderModel_4:
        return 0;
#endif
    case eGraphicCaps_ShaderModel_3:
    {
        if(mbForceShaderModel3And4Off)
        {
            return 0;
        }
        else
        {
            return  (GLEW_NV_vertex_program3 || GLEW_ATI_shader_texture_lod ||
                     GLEW_ARB_shader_texture_lod || GLEW_EXT_gpu_shader4 || GLEW_VERSION_3_0) ? 1 : 0;
        }
    }
    case eGraphicCaps_ShaderModel_4:
    {
        if(mbForceShaderModel3And4Off)
        {
            return 0;
        }
        else
        {
            return  GLEW_EXT_gpu_shader4 ? 1 : 0;
        }
    }

    case eGraphicCaps_OGL_ATIFragmentShader:
        return  GLEW_ATI_fragment_shader ? 1 : 0;

    case eGraphicCaps_ATIShadowMapWorkaround:
        //AMD drivers still have GL_ATI_fragment_shader today, so that alone also matches new cards.
        //Cards and drivers with OpenGL 4 do not need the workaround.
        return (GLEW_ATI_fragment_shader && !GLEW_VERSION_4_0) ? 1 : 0;

    case eGraphicCaps_MaxColorRenderTargets:
    {
        GLint lMax;
        glGetIntegerv(GL_MAX_COLOR_ATTACHMENTS_EXT, &lMax);
        return lMax;
    }

    case eGraphicCaps_MaxVertexUniformComponents:
    {
        GLint lComponents = 0;
        glGetIntegerv(GL_MAX_VERTEX_UNIFORM_COMPONENTS_ARB, &lComponents);
        return lComponents;
    }
    case eGraphicCaps_ShaderTextureLod:
    {
        if(mbForceShaderModel3And4Off)
        {
            return 0;
        }
        return GLEW_ARB_shader_texture_lod ? 1 : 0;
    }

    case eGraphicCaps_GLSLVersion:
    {
        //Should only be parsed once
        static int lDriverVersion = -1;
        if(lDriverVersion < 0)
        {
            lDriverVersion = 100; //no string at all, this is an ARB_shading_language_100 era driver
            const char *pVersion = (const char *)glGetString(GL_SHADING_LANGUAGE_VERSION);
            if(pVersion)
            {
                int lMajor = 0, lMinor = 0, lMinorDigits = 0;
                const char *pC = pVersion;
                while(*pC >= '0' && *pC <= '9')
                {
                    lMajor = lMajor * 10 + (*pC - '0');
                    ++pC;
                }
                if(*pC == '.')
                {
                    ++pC;
                }
                while(*pC >= '0' && *pC <= '9' && lMinorDigits < 2)
                {
                    lMinor = lMinor * 10 + (*pC - '0');
                    ++lMinorDigits;
                    ++pC;
                }
                if(lMinorDigits == 1)
                {
                    lMinor *= 10;    //"1.2" -> 120
                }
                if(lMajor > 0)
                {
                    lDriverVersion = lMajor * 100 + lMinor;
                }
            }
        }

        if(mbForceGLSL110 && lDriverVersion > 110)
        {
            return 110;
        }
        return lDriverVersion;
    }
    }
    return 0;
}

//-----------------------------------------------------------------------

void cLowLevelGraphicsSDL::ShowCursor(bool abX)
{
    if(abX)
    {
        SDL_ShowCursor(SDL_ENABLE);
    }
    else
    {
        SDL_ShowCursor(SDL_DISABLE);
    }
}

//-----------------------------------------------------------------------

void cLowLevelGraphicsSDL::SetWindowGrab(bool abX)
{
    mbGrab = abX;
    SDL_WM_GrabInput(abX ? SDL_GRAB_ON : SDL_GRAB_OFF);
}

void cLowLevelGraphicsSDL::SetRelativeMouse(bool abX)
{
}

void cLowLevelGraphicsSDL::SetWindowIcon()
{
    SDL_RWops * mpWindowIconData = SDL_RWFromMem(
                                       HPL_CLIENT_ICON, CLIENT_ICON_SIZE);

    SDL_Surface * mpWindowIcon = SDL_LoadBMP_RW(
                                     mpWindowIconData, 1);

    if(mpWindowIcon)
    {
        SDL_WM_SetIcon(mpWindowIcon, NULL);
        SDL_FreeSurface(mpWindowIcon);
    }
}

void cLowLevelGraphicsSDL::SetWindowCaption(const tString &asName)
{
    SDL_WM_SetCaption(asName.c_str(), "");
}

bool cLowLevelGraphicsSDL::GetWindowMouseFocus()
{
    return (SDL_GetAppState() & SDL_APPMOUSEFOCUS) != 0;
}

bool cLowLevelGraphicsSDL::GetWindowInputFocus()
{
    return (SDL_GetAppState() & SDL_APPINPUTFOCUS) != 0;
}

bool cLowLevelGraphicsSDL::GetWindowIsVisible()
{
    return (SDL_GetAppState() & SDL_APPACTIVE) != 0;
}

//-----------------------------------------------------------------------

void cLowLevelGraphicsSDL::SetVsyncActive(bool abX)
{
#if defined(_WIN32)
    if(WGLEW_EXT_swap_control)
    {
        wglSwapIntervalEXT(abX ? 1 : 0);
    }
#elif defined(__linux__)
    if (GLX_SGI_swap_control)
    {
        GLXSWAPINTERVALPROC glXSwapInterval = (GLXSWAPINTERVALPROC)glXGetProcAddress((GLubyte*)"glXSwapIntervalSGI");
        glXSwapInterval(abX ? 1 : 0);
    }
    else if (GLX_MESA_swap_control)
    {
        GLXSWAPINTERVALPROC glXSwapInterval = (GLXSWAPINTERVALPROC)glXGetProcAddress((GLubyte*)"glXSwapIntervalMESA");
        glXSwapInterval(abX ? 1 : 0);
    }
#elif defined(__APPLE__)
    CGLContextObj ctx = CGLGetCurrentContext();
    GLint swap = abX ? 1 : 0;
    CGLSetParameter(ctx, kCGLCPSwapInterval, &swap);
#endif
}

//-----------------------------------------------------------------------

void cLowLevelGraphicsSDL::SetGammaCorrection(float afX)
{
    mfGammaCorrection = afX;
}

float cLowLevelGraphicsSDL::GetGammaCorrection()
{
    return mfGammaCorrection;
}

//-----------------------------------------------------------------------

cVector2f cLowLevelGraphicsSDL::GetScreenSizeFloat()
{
    return cVector2f((float)mvScreenSize.x, (float)mvScreenSize.y);
}

const cVector2l &cLowLevelGraphicsSDL::GetScreenSizeInt()
{
    return mvScreenSize;
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// DATA CREATION
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

iFontData *cLowLevelGraphicsSDL::CreateFontData(const tString &asName)
{
    return hplNew( cSDLFontData, (asName, this) );
}

//-----------------------------------------------------------------------

iGpuProgram *cLowLevelGraphicsSDL::CreateGpuProgram(const tString& asName)
{
    return hplNew( cGLSLProgram, (asName) );
}

iGpuShader *cLowLevelGraphicsSDL::CreateGpuShader(const tString& asName, eGpuShaderType aType)
{
    return hplNew( cGLSLShader, (asName, aType, this) );
}

//-----------------------------------------------------------------------

iTexture *cLowLevelGraphicsSDL::CreateTexture(const tString &asName, eTextureType aType,   eTextureUsage aUsage)
{
    cSDLTexture *pTexture = hplNew( cSDLTexture, (asName, aType, aUsage, this) );

    return pTexture;
}

//-----------------------------------------------------------------------

iVertexBuffer *cLowLevelGraphicsSDL::CreateVertexBuffer(
    eVertexBufferType aType,
    eVertexBufferDrawType aDrawType,
    eVertexBufferUsageType aUsageType,
    int alReserveVtxSize,
    int alReserveIdxSize)
{
    if(GetCaps(eGraphicCaps_VertexBufferObject) != 0 && mbForceVertexArrays == false &&
            (aType == eVertexBufferType_Hardware))
    {
#ifdef _DEBUG
        Log(" Creating ogl hardware VBO\n");
#endif
        return hplNew(cVertexBufferOGL_VBO, (this,
                                             aDrawType, aUsageType, alReserveVtxSize, alReserveIdxSize));
    }

#ifdef _DEBUG
    Log(" Creating ogl software vtx array\n");
#endif
    return hplNew( cVertexBufferOGL_Array, (this,
                                            aDrawType, aUsageType, alReserveVtxSize, alReserveIdxSize));
}

//-----------------------------------------------------------------------

iFrameBuffer *cLowLevelGraphicsSDL::CreateFrameBuffer(const tString& asName)
{
    if(GetCaps(eGraphicCaps_RenderToTexture) == 0)
    {
        return NULL;
    }

    return hplNew(cFrameBufferGL, (asName, this));
}

//-----------------------------------------------------------------------

iDepthStencilBuffer *cLowLevelGraphicsSDL::CreateDepthStencilBuffer(const cVector2l& avSize, int alDepthBits, int alStencilBits)
{
    if(GetCaps(eGraphicCaps_RenderToTexture) == 0)
    {
        return NULL;
    }

    return hplNew(cDepthStencilBufferGL, (avSize, alDepthBits, alStencilBits));
}

//-----------------------------------------------------------------------

iOcclusionQuery *cLowLevelGraphicsSDL::CreateOcclusionQuery()
{
    return hplNew(cOcclusionQueryOGL, () );
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// FRAME BUFFER OPERATIONS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

void cLowLevelGraphicsSDL::ClearFrameBuffer(tClearFrameBufferFlag aFlags)
{
    GLbitfield bitmask = 0;

    if(aFlags & eClearFrameBufferFlag_Color)
    {
        bitmask |= GL_COLOR_BUFFER_BIT;
    }
    if(aFlags & eClearFrameBufferFlag_Depth)
    {
        bitmask |= GL_DEPTH_BUFFER_BIT;
    }
    if(aFlags & eClearFrameBufferFlag_Stencil)
    {
        bitmask |= GL_STENCIL_BUFFER_BIT;
    }

    glClear(bitmask);
}

//-----------------------------------------------------------------------

void cLowLevelGraphicsSDL::SetClearColor(const cColor& aCol)
{
    glClearColor(aCol.r, aCol.g, aCol.b, aCol.a);
}
void cLowLevelGraphicsSDL::SetClearDepth(float afDepth)
{
    glClearDepth(afDepth);
}
void cLowLevelGraphicsSDL::SetClearStencil(int alVal)
{
    glClearStencil(alVal);
}

//-----------------------------------------------------------------------

void cLowLevelGraphicsSDL::CopyFrameBufferToTexture(iTexture* apTex, const cVector2l &avPos,
        const cVector2l &avSize, const cVector2l &avTexOffset)
{
    if(apTex == NULL)
    {
        return;
    }

    cVector2l vSize = avSize;
    if(vSize.x <= 0)
    {
        vSize.x = mvFrameBufferSize.x;
    }
    if(vSize.y <= 0)
    {
        vSize.y = mvFrameBufferSize.y;
    }

    cVector2l vPos = mvFrameBufferPos + avPos;
    vPos.y = (mvFrameBufferTotalSize.y - vSize.y) - vPos.y;

    cVector2l vTexPos = avTexOffset;
    vTexPos.y = (apTex->GetHeight() - vSize.y) - vTexPos.y;

    //Log(" Copying current to texture Pos: %d:%d Size: %dx%d TextureOffset: %d:%d\n",
    //    vPos.x, vPos.y, vSize.x, vSize.y, vTexPos.x, vTexPos.y);

    SetTexture(0, apTex);
    glCopyTexSubImage2D(GetGLTextureTargetEnum(apTex->GetType()), 0,    vTexPos.x, vTexPos.y,
                        vPos.x, vPos.y, vSize.x, vSize.y);
}

//-----------------------------------------------------------------------

cBitmap *cLowLevelGraphicsSDL::CopyFrameBufferToBitmap(    const cVector2l &avScreenPos, const cVector2l &avScreenSize)
{
    cVector2l vSize = avScreenSize;
    if(vSize.x <= 0)
    {
        vSize.x = mvFrameBufferSize.x;
    }
    if(vSize.y <= 0)
    {
        vSize.y = mvFrameBufferSize.y;
    }

    cVector2l vPos = mvFrameBufferPos + avScreenPos;
    vPos.y = (mvFrameBufferTotalSize.y - vSize.y) - vPos.y;

    cBitmap *pBitmap = hplNew(cBitmap, () );

    ///////////////////////////////////
    //Get the correct pixel format
    ePixelFormat pixelFormat = ePixelFormat_RGB;
    if(mpFrameBuffer)
    {
        iFrameBufferAttachment *pColorBuffer = mpFrameBuffer->GetColorBuffer(0);
        if(pColorBuffer && pColorBuffer->GetFrameBufferAttachmentType() == eFrameBufferAttachment_Texture)
        {
            iTexture *pTexture = static_cast<iTexture *>(pColorBuffer);
            pixelFormat = pTexture->GetPixelFormat();
        }
    }

    //////////////////////////////
    //We always read back GL_UNSIGNED_BYTE, so map 16/32 bit (float) color
    //formats to their 8 bit counterpart. The bitmap buffer is one byte per
    //channel anyway, and the image savers do not know the wide formats.
    switch(pixelFormat)
    {
    case ePixelFormat_Alpha16:
    case ePixelFormat_Alpha32:                pixelFormat = ePixelFormat_Alpha; break;
    case ePixelFormat_Luminance16:
    case ePixelFormat_Luminance32:            pixelFormat = ePixelFormat_Luminance; break;
    case ePixelFormat_LuminanceAlpha16:
    case ePixelFormat_LuminanceAlpha32:        pixelFormat = ePixelFormat_LuminanceAlpha; break;
    case ePixelFormat_RGB16:
    case ePixelFormat_RGB32:                pixelFormat = ePixelFormat_RGB; break;
    case ePixelFormat_RGBA16:
    case ePixelFormat_RGBA32:                pixelFormat = ePixelFormat_RGBA; break;
    case ePixelFormat_Alpha:
    case ePixelFormat_Luminance:
    case ePixelFormat_LuminanceAlpha:
    case ePixelFormat_RGB:
    case ePixelFormat_RGBA:
    case ePixelFormat_BGR:
    case ePixelFormat_BGRA:
        break;
    default:
        //Depth, compressed or unknown: not something we can read back as color.
        pixelFormat = ePixelFormat_RGB; break;
    }

    //////////////////////////////
    //Get create the bitmap data
    pBitmap->CreateData(cVector3l(vSize.x, vSize.y, 1), pixelFormat, 0, 0);

    //////////////////////////////
    //Copy pixels
    //The bitmap rows are tightly packed, but GL_PACK_ALIGNMENT defaults to 4.
    //With 3 byte pixels and a width that is not a multiple of 4 (1366x768,
    //odd window sizes, ...) GL would pad every row and write past the end
    //of the buffer, corrupting the heap. Read with alignment 1 instead.
    GLint lOldPackAlignment = 4;
    glGetIntegerv(GL_PACK_ALIGNMENT, &lOldPackAlignment);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);

    glReadPixels(vPos.x, vPos.y, vSize.x, vSize.y, PixelFormatToGLFormat(pixelFormat), GL_UNSIGNED_BYTE, pBitmap->GetData(0, 0)->mpData);

    glPixelStorei(GL_PACK_ALIGNMENT, lOldPackAlignment);

    //TODO: Flip, not needed?

    return pBitmap;
}

//-----------------------------------------------------------------------

void cLowLevelGraphicsSDL::SetCurrentFrameBuffer(iFrameBuffer* apFrameBuffer, const cVector2l &avPos, const cVector2l& avSize)
{
    ///////////////////////////////////////////////////////
    //Set frame buffer
    if(true)//mpFrameBuffer != apFrameBuffer)
    {
        iFrameBuffer *pPrevFameBuffer = mpFrameBuffer;
        mpFrameBuffer = apFrameBuffer;

        if(mpFrameBuffer)
        {
            cFrameBufferGL *pFrameBufferGL = static_cast<cFrameBufferGL *>(mpFrameBuffer);

            glBindFramebufferEXT(GL_FRAMEBUFFER_EXT, pFrameBufferGL->GetHandle());
        }
        else
        {
            glBindFramebufferEXT(GL_FRAMEBUFFER_EXT, 0);
        }

        // Post tasks like generating mipmaps
        if(pPrevFameBuffer)
        {
            pPrevFameBuffer->PostBindUpdate();
        }
    }

    /////////////////////////////////////
    //Get framebuffer size
    if(mpFrameBuffer)
    {
        mvFrameBufferTotalSize = mpFrameBuffer->GetSize();
    }
    else
    {
        mvFrameBufferTotalSize = mvScreenSize;
    }

    cVector2l vFrameBufferSize = avSize;
    if(vFrameBufferSize.x < 0 || vFrameBufferSize.y < 0)
    {
        vFrameBufferSize = mvFrameBufferTotalSize;
    }
    cVector2l vFrameBufferPos = avPos;

    ///////////////////////////////////////////////////////
    //Set Viewport
    if(true)//mvFrameBufferPos != vFrameBufferPos || mvFrameBufferSize != vFrameBufferSize)
    {
        mvFrameBufferSize = vFrameBufferSize;
        mvFrameBufferPos = vFrameBufferPos;

        if(mpFrameBuffer)
        {
            vFrameBufferPos.y = (mpFrameBuffer->GetSize().y - vFrameBufferSize.y) - vFrameBufferPos.y;
        }
        else
        {
            vFrameBufferPos.y = (mvScreenSize.y - vFrameBufferSize.y) - vFrameBufferPos.y;
        }
        glViewport(vFrameBufferPos.x, vFrameBufferPos.y, vFrameBufferSize.x, vFrameBufferSize.y);
    }
}

//-----------------------------------------------------------------------

void cLowLevelGraphicsSDL::SetFrameBufferDrawTargets(int *apTargets, int alNumOfTargets)
{
    std::vector<GLenum> vAttachmentVec;
    for(int i = 0; i < alNumOfTargets; ++i)
    {
        vAttachmentVec.push_back(GL_COLOR_ATTACHMENT0_EXT + apTargets[i]);
    }
    glDrawBuffers(alNumOfTargets, &vAttachmentVec[0]);
}

//-----------------------------------------------------------------------

void cLowLevelGraphicsSDL::FlushRendering()
{
    glFlush();
}

//-----------------------------------------------------------------------

void cLowLevelGraphicsSDL::SwapBuffers()
{
    RunPreSwapBuffersCallback();

    if(mbLogGLErrors)
    {
        static int lFrame = 0;
        static int lLogged = 0;
        ++lFrame;

        GLenum lError = glGetError();
        for(int i = 0; lError != GL_NO_ERROR && i < 16; ++i)
        {
            if(lLogged < 200)
            {
                ++lLogged;
                const char *pName = "unknown";
                switch(lError)
                {
                case GL_INVALID_ENUM:       pName = "GL_INVALID_ENUM"; break;
                case GL_INVALID_VALUE:      pName = "GL_INVALID_VALUE"; break;
                case GL_INVALID_OPERATION:  pName = "GL_INVALID_OPERATION"; break;
                case GL_STACK_OVERFLOW:     pName = "GL_STACK_OVERFLOW"; break;
                case GL_STACK_UNDERFLOW:    pName = "GL_STACK_UNDERFLOW"; break;
                case GL_OUT_OF_MEMORY:      pName = "GL_OUT_OF_MEMORY"; break;
                case GL_INVALID_FRAMEBUFFER_OPERATION_EXT: pName = "GL_INVALID_FRAMEBUFFER_OPERATION"; break;
                }
                Error("OpenGL error in frame %d: %s (0x%04x)\n", lFrame, pName, (unsigned int)lError);
            }
            lError = glGetError();
        }
    }

    SDL_GL_SwapBuffers();

    LimitFramesAhead();
}

//-----------------------------------------------------------------------

void cLowLevelGraphicsSDL::LimitFramesAhead()
{
    int lMax = GetMaxFramesAhead();
    if(lMax < 0)
    {
        return;
    }

    //0, or no queries: wait until the GPU has finished everything, the swap included.
    if(lMax == 0 || GLEW_ARB_occlusion_query == false)
    {
        glFinish();
        return;
    }

    ////////////////////////////
    // A query is put in the command stream after every swap and used as a fence:
    // waiting for the one from lMax frames ago lets at most lMax frames be queued.
    const int kMaxFences = 4;
    static GLuint vFences[kMaxFences];
    static bool vFenceUsed[kMaxFences];
    static bool bCreated = false;
    static int lCurrent = 0;

    if(lMax > kMaxFences - 1)
    {
        lMax = kMaxFences - 1;
    }

    if(bCreated == false)
    {
        glGenQueriesARB(kMaxFences, vFences);
        for(int i = 0; i < kMaxFences; ++i)
        {
            vFenceUsed[i] = false;
        }
        bCreated = true;
    }

    //An empty query: the samples passed do not matter, only when the result is ready.
    glBeginQueryARB(GL_SAMPLES_PASSED_ARB, vFences[lCurrent]);
    glEndQueryARB(GL_SAMPLES_PASSED_ARB);
    vFenceUsed[lCurrent] = true;

    int lWait = (lCurrent - lMax + kMaxFences) % kMaxFences;
    if(vFenceUsed[lWait])
    {
        GLuint lResult = 0;
        glGetQueryObjectuivARB(vFences[lWait], GL_QUERY_RESULT_ARB, &lResult);
        vFenceUsed[lWait] = false;
    }

    lCurrent = (lCurrent + 1) % kMaxFences;
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// RENDER STATE
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

void cLowLevelGraphicsSDL::SetColorWriteActive(bool abR, bool abG, bool abB, bool abA)
{
    if( mColorWrite.r == abR &&
            mColorWrite.g == abG &&
            mColorWrite.b == abB &&
            mColorWrite.a == abA)
    {
        return;
    }

    mColorWrite.r = abR;
    mColorWrite.g = abG;
    mColorWrite.b = abB;
    mColorWrite.a = abA;

    glColorMask(abR, abG, abB, abA);
}

//-----------------------------------------------------------------------

void cLowLevelGraphicsSDL::SetDepthWriteActive(bool abX)
{
    if(mbDepthWrite == abX)
    {
        return;
    }

    mbDepthWrite = abX;

    glDepthMask(abX);
}

//-----------------------------------------------------------------------

void cLowLevelGraphicsSDL::SetDepthTestActive(bool abX)
{
    if(mbDepthTestActive == abX)
    {
        return;
    }

    mbDepthTestActive = abX;

    if(abX)
    {
        glEnable(GL_DEPTH_TEST);
    }
    else
    {
        glDisable(GL_DEPTH_TEST);
    }
}

//-----------------------------------------------------------------------

void cLowLevelGraphicsSDL::SetDepthRange(float afNear, float afFar)
{
    if(mfDepthRangeNear == afNear && mfDepthRangeFar == afFar)
    {
        return;
    }
    mfDepthRangeNear = afNear;
    mfDepthRangeFar = afFar;

    glDepthRange(afNear, afFar);
}

//-----------------------------------------------------------------------

void cLowLevelGraphicsSDL::SetDepthTestFunc(eDepthTestFunc aFunc)
{
    if(mDepthTestFunc == aFunc)
    {
        return;
    }
    mDepthTestFunc = aFunc;

    glDepthFunc(GetGLDepthTestFuncEnum(aFunc));
}

//-----------------------------------------------------------------------

void cLowLevelGraphicsSDL::SetAlphaTestActive(bool abX)
{
    if(mbAlphaTestActive == abX)
    {
        return;
    }

    mbAlphaTestActive = abX;

    if(abX)
    {
        glEnable(GL_ALPHA_TEST);
    }
    else
    {
        glDisable(GL_ALPHA_TEST);
    }
}

//-----------------------------------------------------------------------

void cLowLevelGraphicsSDL::SetAlphaTestFunc(eAlphaTestFunc aFunc, float afRef)
{
    if(mAlphaTestFunc == aFunc && mfAlphaTestFuncRef == afRef)
    {
        return;
    }

    mAlphaTestFunc = aFunc;
    mfAlphaTestFuncRef = afRef;

    glAlphaFunc(GetGLAlphaTestFuncEnum(aFunc), afRef);
}

//-----------------------------------------------------------------------

void cLowLevelGraphicsSDL::SetStencilActive(bool abX)
{
    if(abX)
    {
        //DO this check, so you can setup stencil and then turn on / off afterwards
        //and separate will still remain.
        if(mbDoubleSidedStencilIsSet && GLEW_EXT_stencil_two_side)
        {
            glEnable(GL_STENCIL_TEST_TWO_SIDE_EXT);
        }
        glEnable(GL_STENCIL_TEST);
    }
    else
    {
        //Only exists with EXT_stencil_two_side (not on ATI/AMD, Radeon 9x00/X-series would
        //raise GL_INVALID_ENUM on every call).
        if(GLEW_EXT_stencil_two_side)
        {
            glDisable(GL_STENCIL_TEST_TWO_SIDE_EXT);
        }
        glDisable(GL_STENCIL_TEST);
    }
}

//-----------------------------------------------------------------------

void cLowLevelGraphicsSDL::SetStencilWriteMask(unsigned int alMask)
{
    if(mlStencilWriteMask == alMask)
    {
        return;
    }
    mlStencilWriteMask = alMask;

    glStencilMask(alMask);
}

//-----------------------------------------------------------------------

void cLowLevelGraphicsSDL::SetStencil(eStencilFunc aFunc, int alRef, unsigned int aMask,
                                      eStencilOp aFailOp, eStencilOp aZFailOp, eStencilOp aZPassOp)
{
    mbDoubleSidedStencilIsSet = false;
    if(GLEW_EXT_stencil_two_side)
    {
        glDisable(GL_STENCIL_TEST_TWO_SIDE_EXT);
        glActiveStencilFaceEXT(GL_FRONT);
    }
    glStencilFunc(GetGLStencilFuncEnum(aFunc), alRef, aMask);

    glStencilOp(GetGLStencilOpEnum(aFailOp), GetGLStencilOpEnum(aZFailOp),
                GetGLStencilOpEnum(aZPassOp));
}

//-----------------------------------------------------------------------

void cLowLevelGraphicsSDL::SetStencilTwoSide(eStencilFunc aFrontFunc, eStencilFunc aBackFunc,
        int alRef, unsigned int aMask,
        eStencilOp aFrontFailOp, eStencilOp aFrontZFailOp, eStencilOp aFrontZPassOp,
        eStencilOp aBackFailOp, eStencilOp aBackZFailOp, eStencilOp aBackZPassOp)
{
    mbDoubleSidedStencilIsSet = true;

    static bool bTwoSideStencilChecked = false;
    static bool bTwoSideStencilIsSafe = false;

    if(bTwoSideStencilChecked == false)
    {
        bTwoSideStencilChecked = true;

        // On nvidia prefer the two side stencil
        // On ati just tell it to use separate stencils.

        if(GLEW_EXT_stencil_two_side)
        {
            bTwoSideStencilIsSafe = true;
        }
        else if(GLEW_ATI_separate_stencil)
        {
            bTwoSideStencilIsSafe = true;
        }
        else
        {
            bTwoSideStencilIsSafe = false;
        }

        if(bTwoSideStencilIsSafe == false)
        {
            Warning("Two-Sided Stencils requested but no supported extensions were available!\n");
        }
    }

    // Fallback to one single sided stencil if no exts found.
    if(bTwoSideStencilIsSafe == false)
    {
        SetStencil(aFrontFunc, alRef, aMask, aFrontFailOp, aFrontZFailOp, aFrontZPassOp);
        return;
    }

    //Nvidia implementation
    if(GLEW_EXT_stencil_two_side)
    {
        glEnable(GL_STENCIL_TEST_TWO_SIDE_EXT);

        //Front
        glActiveStencilFaceEXT(GL_FRONT);
        glStencilFunc(GetGLStencilFuncEnum(aFrontFunc), alRef, aMask);

        glStencilOp(GetGLStencilOpEnum(aFrontFailOp), GetGLStencilOpEnum(aFrontZFailOp),
                    GetGLStencilOpEnum(aFrontZPassOp));
        //Back
        glActiveStencilFaceEXT(GL_BACK);
        glStencilFunc(GetGLStencilFuncEnum(aBackFunc), alRef, aMask);

        glStencilOp(GetGLStencilOpEnum(aBackFailOp), GetGLStencilOpEnum(aBackZFailOp),
                    GetGLStencilOpEnum(aBackZPassOp));
    }
    //Ati implementation
    else if(GLEW_ATI_separate_stencil)
    {
        //Front
        glStencilOpSeparateATI( GL_FRONT, GetGLStencilOpEnum(aFrontFailOp),
                                GetGLStencilOpEnum(aFrontZFailOp),
                                GetGLStencilOpEnum(aFrontZPassOp));
        //Back
        glStencilOpSeparateATI( GL_BACK, GetGLStencilOpEnum(aBackFailOp),
                                GetGLStencilOpEnum(aBackZFailOp),
                                GetGLStencilOpEnum(aBackZPassOp));

        //Front and Back function
        glStencilFuncSeparateATI(GetGLStencilFuncEnum(aFrontFunc),
                                 GetGLStencilFuncEnum(aBackFunc),
                                 alRef, aMask);
    }
    else
    {
        FatalError("Only single sided stencil supported!\n");
    }
}

//-----------------------------------------------------------------------

void cLowLevelGraphicsSDL::SetCullActive(bool abX)
{
    if(mbCullActive == abX)
    {
        return;
    }

    mbCullActive = abX;

    if(abX)
    {
        glEnable(GL_CULL_FACE);
    }
    else
    {
        glDisable(GL_CULL_FACE);
    }
}

void cLowLevelGraphicsSDL::SetCullMode(eCullMode aMode)
{
    if(mCullMode == aMode)
    {
        return;
    }

    mCullMode = aMode;

    if(aMode == eCullMode_Clockwise)
    {
        glFrontFace(GL_CCW);
    }
    else
    {
        glFrontFace(GL_CW);
    }
}

//-----------------------------------------------------------------------

void cLowLevelGraphicsSDL::SetScissorActive(bool abX)
{
    if(mbScissorActive == abX)
    {
        return;
    }

    mbScissorActive = abX;

    if(abX)
    {
        glEnable(GL_SCISSOR_TEST);
    }
    else
    {
        glDisable(GL_SCISSOR_TEST);
    }
}

//-----------------------------------------------------------------------

void cLowLevelGraphicsSDL::SetScissorRect(const cVector2l& avPos, const cVector2l& avSize)
{
    cVector2l vFrameBufferSize;

    if(mpFrameBuffer)
    {
        vFrameBufferSize = mpFrameBuffer->GetSize();
    }
    else
    {
        vFrameBufferSize = mvScreenSize;
    }

    //The GL rect is flipped using the height of the current frame buffer, so the cache must
    //include it. Comparing only pos and size skipped the call after switching between frame
    //buffers of different height (screen, reflection, half size buffers) with the same rect.
    if( mvScissorPos == avPos && mvScissorSize == avSize &&
            mlScissorFrameBufferHeight == vFrameBufferSize.y)
    {
        return;
    }

    mvScissorPos = avPos;
    mvScissorSize = avSize;
    mlScissorFrameBufferHeight = vFrameBufferSize.y;

    glScissor(avPos.x, (vFrameBufferSize.y - avPos.y) - avSize.y, avSize.x, avSize.y);
}

//-----------------------------------------------------------------------


void cLowLevelGraphicsSDL::SetClipPlane(int alIdx, const cPlanef& aPlane)
{
    mvClipPlanes[alIdx] = aPlane;

    double vPlane[4];
    vPlane[0] = aPlane.a;
    vPlane[1] = aPlane.b;
    vPlane[2] = aPlane.c;
    vPlane[3] = aPlane.d;
    glClipPlane(GL_CLIP_PLANE0 + alIdx, vPlane);
}
cPlanef cLowLevelGraphicsSDL::GetClipPlane(int alIdx)
{
    return mvClipPlanes[alIdx];
}
void cLowLevelGraphicsSDL::SetClipPlaneActive(int alIdx, bool abX)
{
    if(abX)
    {
        glEnable(GL_CLIP_PLANE0 + alIdx);
    }
    else
    {
        glDisable(GL_CLIP_PLANE0 + alIdx);
    }
}


//-----------------------------------------------------------------------

void cLowLevelGraphicsSDL::SetBlendActive(bool abX)
{
    if(mbBlendActive == abX)
    {
        return;
    }

    mbBlendActive = abX;

    if(abX)
    {
        glEnable(GL_BLEND);
    }
    else
    {
        glDisable(GL_BLEND);
    }
}

//-----------------------------------------------------------------------

void cLowLevelGraphicsSDL::SetBlendFunc(eBlendFunc aSrcFactor, eBlendFunc aDestFactor)
{
    if(mBlendSrcFactor == aSrcFactor &&
            mBlendDestFactor == aDestFactor &&
            mbBlendFuncSeparate == false)
    {
        return;
    }

    mBlendSrcFactor = aSrcFactor;
    mBlendDestFactor = aDestFactor;
    mbBlendFuncSeparate = false;

    glBlendFunc(GetGLBlendEnum(aSrcFactor), GetGLBlendEnum(aDestFactor));
}

//-----------------------------------------------------------------------


void cLowLevelGraphicsSDL::SetBlendFuncSeparate(eBlendFunc aSrcFactorColor, eBlendFunc aDestFactorColor,
        eBlendFunc aSrcFactorAlpha, eBlendFunc aDestFactorAlpha)
{
    if(mBlendSrcFactor == aSrcFactorColor &&
            mBlendDestFactor == aDestFactorColor &&
            mBlendSrcFactorAlpha == aSrcFactorAlpha &&
            mBlendDestFactorAlpha == aDestFactorAlpha &&
            mbBlendFuncSeparate == true)
    {
        return;
    }

    //Keep the cache in sync! (It was never updated here, so a later SetBlendFunc() with the
    //same color factors as before was skipped and the separate alpha factors stayed active.)
    mBlendSrcFactor = aSrcFactorColor;
    mBlendDestFactor = aDestFactorColor;
    mBlendSrcFactorAlpha = aSrcFactorAlpha;
    mBlendDestFactorAlpha = aDestFactorAlpha;
    mbBlendFuncSeparate = true;

    if(GLEW_EXT_blend_func_separate)
    {
        glBlendFuncSeparateEXT(GetGLBlendEnum(aSrcFactorColor),
                               GetGLBlendEnum(aDestFactorColor),
                               GetGLBlendEnum(aSrcFactorAlpha),
                               GetGLBlendEnum(aDestFactorAlpha));
    }
    else
    {
        glBlendFunc(GetGLBlendEnum(aSrcFactorColor), GetGLBlendEnum(aDestFactorColor));
    }
}

//-----------------------------------------------------------------------

void cLowLevelGraphicsSDL::SetPolygonOffsetActive(bool abX)
{
    if(mbPolygonOffsetActive == abX)
    {
        return;
    }

    mbPolygonOffsetActive = abX;

    if(abX)
    {
        glEnable(GL_POLYGON_OFFSET_FILL);
    }
    else
    {
        glDisable(GL_POLYGON_OFFSET_FILL);
    }

}

void cLowLevelGraphicsSDL::SetPolygonOffset(float afBias, float afSlopeScaleBias)
{
    if(mfPolygonOffsetBias == afBias && mfPolygonOffsetSlope == afSlopeScaleBias)
    {
        return;
    }

    mfPolygonOffsetBias = afBias;
    mfPolygonOffsetSlope = afSlopeScaleBias;

    glPolygonOffset(afSlopeScaleBias, afBias);
}

//-----------------------------------------------------------------------


//////////////////////////////////////////////////////////////////////////
// MATRIX
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------


void cLowLevelGraphicsSDL::PushMatrix(eMatrix aMtxType)
{
    SetMatrixMode(aMtxType);
    glPushMatrix();
}

//-----------------------------------------------------------------------


void cLowLevelGraphicsSDL::PopMatrix(eMatrix aMtxType)
{
    SetMatrixMode(aMtxType);
    glPopMatrix();
}
//-----------------------------------------------------------------------

void cLowLevelGraphicsSDL::SetMatrix(eMatrix aMtxType, const cMatrixf& a_mtxA)
{
    SetMatrixMode(aMtxType);
    cMatrixf mtxTranpose = a_mtxA.GetTranspose();
    glLoadMatrixf(mtxTranpose.v);
}

//-----------------------------------------------------------------------


void cLowLevelGraphicsSDL::SetIdentityMatrix(eMatrix aMtxType)
{
    SetMatrixMode(aMtxType);
    glLoadIdentity();
}

//-----------------------------------------------------------------------

void cLowLevelGraphicsSDL::SetOrthoProjection(const cVector2f& avSize, float afMin, float afMax)
{
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(0, avSize.x, avSize.y, 0, afMin, afMax);
}

void cLowLevelGraphicsSDL::SetOrthoProjection(const cVector3f& avMin, const cVector3f& avMax)
{
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(avMin.x, avMax.x, avMax.y, avMin.y, avMin.z, avMax.z);
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// TEXTURE OPERATIONS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------


void cLowLevelGraphicsSDL::SetTexture(unsigned int alUnit, iTexture* apTex)
{
    GLenum NewTarget = 0;
    GLenum NewHandle = 0;

    if(apTex)
    {
        NewTarget = GetGLTextureTargetEnum(apTex->GetType());

        cSDLTexture *pSDLTex = static_cast<cSDLTexture *>(apTex);
        NewHandle = pSDLTex->GetTextureHandle();
    }

    // Nothing was changed yet! Get out EARLY !
    if(NewTarget == mvCurrentTextureTarget[alUnit] &&
            NewHandle == mvCurrentTextureHandle[alUnit])
    {
        return;
    }

    // Check if multi texturing is supported.
    if(GLEW_ARB_multitexture)
    {
        SetGLActiveTextureUnit(alUnit);
    }

    // Disable the old target if its different
    if(mvCurrentTextureTarget[alUnit] != 0 &&
            mvCurrentTextureTarget[alUnit] != NewTarget)
    {
        glDisable(mvCurrentTextureTarget[alUnit]);
    }

    if(apTex == NULL)
    {
        // Disable this unit if the target is already bound
        if(mvCurrentTextureTarget[alUnit] != 0)
        {
            glDisable(mvCurrentTextureTarget[alUnit]);
        }
    }
    else
    {
        glBindTexture(NewTarget, NewHandle);
        glEnable(NewTarget);

        ////////////////////////////////////
        // Rect textures backed by 2D textures still get coordinates in pixels:
        //  - shaders scale them with a uniform, set through cGLSLProgram.
        //  - fixed function scales them with the texture matrix.
        if(mbRectAs2D)
        {
            bool bRect = apTex->GetType() == eTextureType_Rect;
            float fScaleX = 1.0f, fScaleY = 1.0f;
            if(bRect)
            {
                fScaleX = 1.0f / (float)(apTex->GetWidth() > 0 ? apTex->GetWidth() : 1);
                fScaleY = 1.0f / (float)(apTex->GetHeight() > 0 ? apTex->GetHeight() : 1);

                cGLSLProgram::SetRectScale((int)alUnit, fScaleX, fScaleY);
            }

            if(alUnit < (unsigned int)kRectMatrixUnits)
            {
                bool bChange = bRect ?  (gvRectMatrixSet[alUnit] == false ||
                                         gvRectMatrixScale[alUnit][0] != fScaleX ||
                                         gvRectMatrixScale[alUnit][1] != fScaleY)
                                     :  gvRectMatrixSet[alUnit];
                if(bChange)
                {
                    //All matrix functions in here set the matrix mode they need, no need to restore.
                    glMatrixMode(GL_TEXTURE);
                    glLoadIdentity();
                    if(bRect)
                    {
                        glScalef(fScaleX, fScaleY, 1.0f);
                    }
                    glMatrixMode(GL_MODELVIEW);

                    gvRectMatrixSet[alUnit] = bRect;
                    gvRectMatrixScale[alUnit][0] = fScaleX;
                    gvRectMatrixScale[alUnit][1] = fScaleY;
                }
            }
        }
    }

    mvCurrentTextureTarget[alUnit] = NewTarget;
    mvCurrentTextureHandle[alUnit] = NewHandle;
}

//-----------------------------------------------------------------------

void cLowLevelGraphicsSDL::ClearTextureHandle(GLuint aHandle)
{
    if(aHandle == 0)
    {
        return;
    }

    for(int i = 0; i < kMaxTextureUnits; ++i)
    {
        if(mvCurrentTextureHandle[i] == aHandle)
        {
            mvCurrentTextureHandle[i] = 0;

            // Just leave target alone ... settexture will handle this
        }
    }
}

//-----------------------------------------------------------------------

void cLowLevelGraphicsSDL::InvalidateActiveTextureUnit()
{
    int lUnit = glCurrentActiveTextureUnit < 0 ? 0 : glCurrentActiveTextureUnit;
    if(lUnit >= kMaxTextureUnits)
    {
        return;
    }

    //Not a valid handle, so the next SetTexture() on this unit always binds (and enables).
    mvCurrentTextureHandle[lUnit] = (GLuint)~0u;
}

//-----------------------------------------------------------------------

void cLowLevelGraphicsSDL::SetActiveTextureUnit(unsigned int alUnit)
{
    SetGLActiveTextureUnit(alUnit);
}

//-----------------------------------------------------------------------

void cLowLevelGraphicsSDL::SetTextureEnv(eTextureParam aParam, int alVal)
{
    GLenum lParam = GetGLTextureParamEnum(aParam);

    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_COMBINE_ARB);

    if(aParam == eTextureParam_ColorFunc || aParam == eTextureParam_AlphaFunc)
    {
        glTexEnvi(GL_TEXTURE_ENV, lParam, GetGLTextureFuncEnum((eTextureFunc)alVal));
    }
    else if(aParam >= eTextureParam_ColorSource0 && aParam <= eTextureParam_AlphaSource2)
    {
        glTexEnvi(GL_TEXTURE_ENV, lParam, GetGLTextureSourceEnum((eTextureSource)alVal));
    }
    else if(aParam >= eTextureParam_ColorOp0 && aParam <= eTextureParam_AlphaOp2)
    {
        glTexEnvi(GL_TEXTURE_ENV, lParam, GetGLTextureOpEnum((eTextureOp)alVal));
    }
    else
    {
        glTexEnvi(GL_TEXTURE_ENV, lParam, alVal);
    }
}

//-----------------------------------------------------------------------

void cLowLevelGraphicsSDL::SetTextureConstantColor(const cColor &aColor)
{
    float vColor[4] = {    aColor.r, aColor.g, aColor.b, aColor.a    };

    glTexEnvfv(GL_TEXTURE_ENV, GL_TEXTURE_ENV_COLOR, &vColor[0]);
}

//-----------------------------------------------------------------------

void cLowLevelGraphicsSDL::SetColor(const cColor &aColor)
{
    glColor4f(aColor.r, aColor.g, aColor.b, aColor.a);
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// DRAWING
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

void cLowLevelGraphicsSDL::DrawTriangle(tVertexVec& avVtx)
{
    assert(avVtx.size() == 3);

    for(int i = 0; i < 3; i++)
    {
        AddVertexToBatch_Raw(avVtx[i].pos, avVtx[i].col, avVtx[i].tex);
    }

    AddIndexToBatch(0);
    AddIndexToBatch(1);
    AddIndexToBatch(2);

    FlushTriBatch(eVtxBatchFlag_Position | eVtxBatchFlag_Color0 |
                  eVtxBatchFlag_Texture0, true);
}

//-----------------------------------------------------------------------

void cLowLevelGraphicsSDL::DrawQuad(const cVector3f &avPos,
                                    const cVector2f &avSize,
                                    const cColor& aColor)
{
    AddVertexToBatch_Raw(cVector3f(avPos.x, avPos.y, avPos.z),
                         aColor, cVector3f(0.0f, 0.0f, 0.0f));

    AddVertexToBatch_Raw(cVector3f(avPos.x + avSize.x, avPos.y, avPos.z),
                         aColor, cVector3f(1.0f, 0.0f, 0.0f));

    AddVertexToBatch_Raw(cVector3f(avPos.x + avSize.x, avPos.y + avSize.y, avPos.z),
                         aColor, cVector3f(1.0f, 1.0f, 0.0f));

    AddVertexToBatch_Raw(cVector3f(avPos.x, avPos.y + avSize.y, avPos.z),
                         aColor, cVector3f(0.0f, 1.0f, 0.0f));

    AddIndexToBatch(0);
    AddIndexToBatch(1);
    AddIndexToBatch(2);
    AddIndexToBatch(3);

    FlushQuadBatch(eVtxBatchFlag_Position | eVtxBatchFlag_Color0 |
                   eVtxBatchFlag_Texture0, true);
}

void cLowLevelGraphicsSDL::DrawQuad(const cVector3f &avPos,
                                    const cVector2f &avSize,
                                    const cVector2f &avMinTexCoord,
                                    const cVector2f &avMaxTexCoord,
                                    const cColor& aColor)
{
    AddVertexToBatch_Raw(cVector3f(avPos.x, avPos.y, avPos.z),
                         aColor, cVector3f(avMinTexCoord.x, avMinTexCoord.y, 0.0f));

    AddVertexToBatch_Raw(cVector3f(avPos.x + avSize.x, avPos.y, avPos.z),
                         aColor, cVector3f(avMaxTexCoord.x, avMinTexCoord.y, 0.0f));

    AddVertexToBatch_Raw(cVector3f(avPos.x + avSize.x, avPos.y + avSize.y, avPos.z),
                         aColor, cVector3f(avMaxTexCoord.x, avMaxTexCoord.y, 0.0f));

    AddVertexToBatch_Raw(cVector3f(avPos.x, avPos.y + avSize.y, avPos.z),
                         aColor, cVector3f(avMinTexCoord.x, avMaxTexCoord.y, 0.0f));

    AddIndexToBatch(0);
    AddIndexToBatch(1);
    AddIndexToBatch(2);
    AddIndexToBatch(3);

    FlushQuadBatch(eVtxBatchFlag_Position | eVtxBatchFlag_Color0 |
                   eVtxBatchFlag_Texture0, true);
}

void cLowLevelGraphicsSDL::DrawQuad(const cVector3f &avPos,
                                    const cVector2f &avSize,
                                    const cVector2f &avMinTexCoord0,
                                    const cVector2f &avMaxTexCoord0,
                                    const cVector2f &avMinTexCoord1,
                                    const cVector2f &avMaxTexCoord1,
                                    const cColor& aColor)
{
    AddVertexToBatch_Raw(cVector3f(avPos.x, avPos.y, avPos.z),
                         aColor, cVector3f(avMinTexCoord0.x, avMinTexCoord0.y, 0.0f));
    AddTexCoordToBatch(1, &cVector3f(avMinTexCoord1.x, avMinTexCoord1.y, 0.0f));

    AddVertexToBatch_Raw(cVector3f(avPos.x + avSize.x, avPos.y, avPos.z),
                         aColor, cVector3f(avMaxTexCoord0.x, avMinTexCoord0.y, 0.0f));
    AddTexCoordToBatch(1, &cVector3f(avMaxTexCoord1.x, avMinTexCoord1.y, 0.0f));

    AddVertexToBatch_Raw(cVector3f(avPos.x + avSize.x, avPos.y + avSize.y, avPos.z),
                         aColor, cVector3f(avMaxTexCoord0.x, avMaxTexCoord0.y, 0.0f));
    AddTexCoordToBatch(1, &cVector3f(avMaxTexCoord1.x, avMaxTexCoord1.y, 0.0f));

    AddVertexToBatch_Raw(cVector3f(avPos.x, avPos.y + avSize.y, avPos.z),
                         aColor, cVector3f(avMinTexCoord0.x, avMaxTexCoord0.y, 0.0f));
    AddTexCoordToBatch(1, &cVector3f(avMinTexCoord1.x, avMaxTexCoord1.y, 0.0f));

    AddIndexToBatch(0);
    AddIndexToBatch(1);
    AddIndexToBatch(2);
    AddIndexToBatch(3);

    SetBatchTextureUnitActive(1, true);

    FlushQuadBatch(eVtxBatchFlag_Position | eVtxBatchFlag_Color0 |
                   eVtxBatchFlag_Texture0 | eVtxBatchFlag_Texture1, true);

    SetBatchTextureUnitActive(1, false);
}

//-----------------------------------------------------------------------

void cLowLevelGraphicsSDL::DrawQuad(const tVertexVec &avVtx)
{
    assert(avVtx.size() == 4);

    for(int i = 0; i < 4; ++i)
    {
        AddVertexToBatch_Raw(avVtx[i].pos, avVtx[i].col, avVtx[i].tex);
    }

    AddIndexToBatch(0);
    AddIndexToBatch(1);
    AddIndexToBatch(2);
    AddIndexToBatch(3);

    FlushQuadBatch(eVtxBatchFlag_Position | eVtxBatchFlag_Color0 |
                   eVtxBatchFlag_Texture0, true);
}

//-----------------------------------------------------------------------

void cLowLevelGraphicsSDL::DrawQuad(const tVertexVec &avVtx,
                                    const cColor aCol)
{
    assert(avVtx.size() == 4);

    for(int i = 0; i < 4; ++i)
    {
        AddVertexToBatch_Raw(avVtx[i].pos, aCol, avVtx[i].tex);
    }

    AddIndexToBatch(0);
    AddIndexToBatch(1);
    AddIndexToBatch(2);
    AddIndexToBatch(3);

    FlushQuadBatch(eVtxBatchFlag_Position | eVtxBatchFlag_Color0 |
                   eVtxBatchFlag_Texture0, true);
}

//-----------------------------------------------------------------------

void cLowLevelGraphicsSDL::DrawQuad(const tVertexVec &avVtx,
                                    const float afZ)
{
    assert(avVtx.size() == 4);

    for(int i = 0; i < 4; ++i)
    {
        cVector3f vVtxTex = avVtx[i].tex;
        vVtxTex.z = afZ;

        AddVertexToBatch_Raw(avVtx[i].pos, avVtx[i].col, vVtxTex);
    }

    AddIndexToBatch(0);
    AddIndexToBatch(1);
    AddIndexToBatch(2);
    AddIndexToBatch(3);

    FlushQuadBatch(eVtxBatchFlag_Position | eVtxBatchFlag_Color0 |
                   eVtxBatchFlag_Texture0, true);
}

//-----------------------------------------------------------------------

void cLowLevelGraphicsSDL::DrawQuad(const tVertexVec &avVtx,
                                    const float afZ,
                                    const cColor &aCol)
{
    assert(avVtx.size() == 4);

    for(int i = 0; i < 4; ++i)
    {
        cVector3f vVtxTex = avVtx[i].tex;
        vVtxTex.z = afZ;

        AddVertexToBatch_Raw(avVtx[i].pos, aCol, vVtxTex);
    }

    AddIndexToBatch(0);
    AddIndexToBatch(1);
    AddIndexToBatch(2);
    AddIndexToBatch(3);

    FlushQuadBatch(eVtxBatchFlag_Position | eVtxBatchFlag_Color0 |
                   eVtxBatchFlag_Texture0, true);
}

//-----------------------------------------------------------------------

void cLowLevelGraphicsSDL::DrawQuadMultiTex(const tVertexVec &avVtx,
        const tVector3fVec &avExtraUvs)
{
    assert(avVtx.size() == 4);

    int lExtraUnits = (int)avExtraUvs.size() / 4;

    for(int i = 0; i < 4; i++)
    {
        AddVertexToBatch_Raw(avVtx[i].pos, avVtx[i].col, avVtx[i].tex);

        for(int unit = 0; unit < lExtraUnits; ++unit)
        {
            AddTexCoordToBatch(unit + 1, &avExtraUvs[unit * 4 + i]);
        }
    }

    AddIndexToBatch(0);
    AddIndexToBatch(1);
    AddIndexToBatch(2);
    AddIndexToBatch(3);

    for(int unit = 0; unit < lExtraUnits; ++unit)
    {
        SetBatchTextureUnitActive(unit + 1, true);
    }

    tVtxBatchFlag flags = eVtxBatchFlag_Position | eVtxBatchFlag_Color0 | eVtxBatchFlag_Texture0;

    if(lExtraUnits >= 1)
    {
        flags |= eVtxBatchFlag_Texture1;
    }
    if(lExtraUnits >= 2)
    {
        flags |= eVtxBatchFlag_Texture2;
    }

    FlushQuadBatch(flags, true);

    for(int unit = 0; unit < lExtraUnits; ++unit)
    {
        SetBatchTextureUnitActive(unit + 1, false);
    }
}

//-----------------------------------------------------------------------

void cLowLevelGraphicsSDL::DrawLine(const cVector3f& avBegin,
                                    const cVector3f& avEnd,
                                    cColor aCol)
{
    glBegin(GL_LINES);
    {
        glColor4f(aCol.r, aCol.g, aCol.b, aCol.a);
        glVertex3f(avBegin.x, avBegin.y, avBegin.z);
        glVertex3f(avEnd.x, avEnd.y, avEnd.z);
    }
    glEnd();
}

void cLowLevelGraphicsSDL::DrawLine(const cVector3f& avBegin,
                                    const cColor& aBeginCol,
                                    const cVector3f& avEnd,
                                    const cColor& aEndCol)
{
    glBegin(GL_LINES);
    {
        glColor4f(aBeginCol.r, aBeginCol.g, aBeginCol.b, aBeginCol.a);
        glVertex3f(avBegin.x, avBegin.y, avBegin.z);

        glColor4f(aEndCol.r, aEndCol.g, aEndCol.b, aEndCol.a);
        glVertex3f(avEnd.x, avEnd.y, avEnd.z);
    }
    glEnd();
}

void cLowLevelGraphicsSDL::DrawBoxMinMax(const cVector3f& avMin,
        const cVector3f& avMax,
        cColor aCol)
{
    // Pos Z Quad
    DrawLine(cVector3f(avMin.x, avMin.y, avMin.z),
             cVector3f(avMax.x, avMin.y, avMin.z), aCol);
    DrawLine(cVector3f(avMax.x, avMin.y, avMin.z),
             cVector3f(avMax.x, avMin.y, avMax.z), aCol);
    DrawLine(cVector3f(avMax.x, avMin.y, avMax.z),
             cVector3f(avMin.x, avMin.y, avMax.z), aCol);
    DrawLine(cVector3f(avMin.x, avMin.y, avMax.z),
             cVector3f(avMin.x, avMin.y, avMin.z), aCol);

    // Neg Z Quad
    DrawLine(cVector3f(avMin.x, avMax.y, avMin.z),
             cVector3f(avMax.x, avMax.y, avMin.z), aCol);
    DrawLine(cVector3f(avMax.x, avMax.y, avMin.z),
             cVector3f(avMax.x, avMax.y, avMax.z), aCol);
    DrawLine(cVector3f(avMax.x, avMax.y, avMax.z),
             cVector3f(avMin.x, avMax.y, avMax.z), aCol);
    DrawLine(cVector3f(avMin.x, avMax.y, avMax.z),
             cVector3f(avMin.x, avMax.y, avMin.z), aCol);

    // Lines between
    DrawLine(cVector3f(avMin.x, avMin.y, avMin.z),
             cVector3f(avMin.x, avMax.y, avMin.z), aCol);
    DrawLine(cVector3f(avMax.x, avMin.y, avMin.z),
             cVector3f(avMax.x, avMax.y, avMin.z), aCol);
    DrawLine(cVector3f(avMax.x, avMin.y, avMax.z),
             cVector3f(avMax.x, avMax.y, avMax.z), aCol);
    DrawLine(cVector3f(avMin.x, avMin.y, avMax.z),
             cVector3f(avMin.x, avMax.y, avMax.z), aCol);
}

//-----------------------------------------------------------------------

void cLowLevelGraphicsSDL::DrawSphere(const cVector3f& avPos, float afRadius, cColor aCol)
{
    int alSegments = 32;
    float afAngleStep = k2Pif / (float)alSegments;

    glColor4f(aCol.r, aCol.g, aCol.b, aCol.a);
    glBegin(GL_LINES);
    {
        //X Circle:
        for(float a = 0; a < k2Pif; a += afAngleStep)
        {
            glVertex3f(avPos.x, avPos.y + sin(a)*afRadius,
                       avPos.z + cos(a)*afRadius);

            glVertex3f(avPos.x, avPos.y + sin(a + afAngleStep)*afRadius,
                       avPos.z + cos(a + afAngleStep)*afRadius);
        }

        //Y Circle:
        for(float a = 0; a < k2Pif; a += afAngleStep)
        {
            glVertex3f(avPos.x + cos(a)*afRadius, avPos.y,
                       avPos.z + sin(a)*afRadius);

            glVertex3f(avPos.x + cos(a + afAngleStep)*afRadius, avPos.y,
                       avPos.z + sin(a + afAngleStep)*afRadius);
        }

        //Z Circle:
        for(float a = 0; a < k2Pif; a += afAngleStep)
        {
            glVertex3f(avPos.x + cos(a)*afRadius, avPos.y + sin(a)*afRadius, avPos.z);

            glVertex3f(avPos.x + cos(a + afAngleStep)*afRadius,
                       avPos.y + sin(a + afAngleStep)*afRadius,
                       avPos.z);
        }

    }
    glEnd();
}

//-----------------------------------------------------------------------

void cLowLevelGraphicsSDL::DrawSphere(const cVector3f& avPos, float afRadius, cColor aColX, cColor aColY, cColor aColZ)
{
    int alSegments = 32;
    float afAngleStep = k2Pif / (float)alSegments;

    SetTexture(0, NULL);
    SetBlendActive(false);
    glBegin(GL_LINES);
    {
        //X Circle:
        glColor4f(aColX.r, aColX.g, aColX.b, aColX.a);
        for(float a = 0; a < k2Pif; a += afAngleStep)
        {
            glVertex3f(avPos.x, avPos.y + sin(a)*afRadius,
                       avPos.z + cos(a)*afRadius);

            glVertex3f(avPos.x, avPos.y + sin(a + afAngleStep)*afRadius,
                       avPos.z + cos(a + afAngleStep)*afRadius);
        }

        //Y Circle:
        glColor4f(aColY.r, aColY.g, aColY.b, aColY.a);
        for(float a = 0; a < k2Pif; a += afAngleStep)
        {
            glVertex3f(avPos.x + cos(a)*afRadius, avPos.y,
                       avPos.z + sin(a)*afRadius);

            glVertex3f(avPos.x + cos(a + afAngleStep)*afRadius, avPos.y,
                       avPos.z + sin(a + afAngleStep)*afRadius);
        }

        //Z Circle:
        glColor4f(aColZ.r, aColZ.g, aColZ.b, aColZ.a);
        for(float a = 0; a < k2Pif; a += afAngleStep)
        {
            glVertex3f(avPos.x + cos(a)*afRadius, avPos.y + sin(a)*afRadius, avPos.z);

            glVertex3f(avPos.x + cos(a + afAngleStep)*afRadius,
                       avPos.y + sin(a + afAngleStep)*afRadius,
                       avPos.z);
        }

    }
    glEnd();
}

//-----------------------------------------------------------------------

void cLowLevelGraphicsSDL::DrawLineQuad(const cRect2f& aRect, float afZ, cColor aCol)
{
    DrawLine(cVector3f(aRect.x, aRect.y, afZ),
             cVector3f(aRect.x + aRect.w, aRect.y, afZ), aCol);

    DrawLine(cVector3f(aRect.x + aRect.w, aRect.y, afZ),
             cVector3f(aRect.x + aRect.w, aRect.y + aRect.h, afZ), aCol);

    DrawLine(cVector3f(aRect.x + aRect.w, aRect.y + aRect.h, afZ),
             cVector3f(aRect.x, aRect.y + aRect.h, afZ), aCol);

    DrawLine(cVector3f(aRect.x, aRect.y + aRect.h, afZ),
             cVector3f(aRect.x, aRect.y, afZ), aCol);
}

void cLowLevelGraphicsSDL::DrawLineQuad(const cVector3f &avPos, const cVector2f &avSize, cColor aCol)
{
    DrawLine(avPos, cVector3f(avPos.x + avSize.x, avPos.y, avPos.z), aCol);

    DrawLine(cVector3f(avPos.x + avSize.x, avPos.y, avPos.z),
             cVector3f(avPos.x + avSize.x, avPos.y + avSize.y, avPos.z), aCol);

    DrawLine(cVector3f(avPos.x + avSize.x, avPos.y + avSize.y, avPos.z),
             cVector3f(avPos.x, avPos.y + avSize.y, avPos.z), aCol);

    DrawLine(cVector3f(avPos.x, avPos.y + avSize.y, avPos.z), avPos, aCol);
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// VERTEX BATCHING
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

void cLowLevelGraphicsSDL::AddVertexToBatch(const cVertex *apVtx)
{
    if(mlVertexCount / mlBatchStride >= mlBatchArraySize)
    {
        Error("Vertex batch has overflown! Flushing early!\n");

        // Zero counter so the current vtx is lost
        FlushTriBatch(eVtxBatchFlag_Position | eVtxBatchFlag_Color0 |
                      eVtxBatchFlag_Texture0, true);
    }

    //Coord
    mpVertexArray[mlVertexCount + 0] =    apVtx->pos.x;
    mpVertexArray[mlVertexCount + 1] =    apVtx->pos.y;
    mpVertexArray[mlVertexCount + 2] =    apVtx->pos.z;
    //Color
    mpVertexArray[mlVertexCount + 3] =    apVtx->col.r;
    mpVertexArray[mlVertexCount + 4] =    apVtx->col.g;
    mpVertexArray[mlVertexCount + 5] =    apVtx->col.b;
    mpVertexArray[mlVertexCount + 6] =    apVtx->col.a;
    //Texture coord
    mpVertexArray[mlVertexCount + 7] =    apVtx->tex.x;
    mpVertexArray[mlVertexCount + 8] =    apVtx->tex.y;
    mpVertexArray[mlVertexCount + 9] =    apVtx->tex.z;
    //Normal coord
    mpVertexArray[mlVertexCount + 10] =    apVtx->norm.x;
    mpVertexArray[mlVertexCount + 11] =    apVtx->norm.y;
    mpVertexArray[mlVertexCount + 12] =    apVtx->norm.z;

    mlVertexCount += mlBatchStride;
}

//-----------------------------------------------------------------------

void cLowLevelGraphicsSDL::AddVertexToBatch(const cVertex *apVtx, const cVector3f* avTransform)
{
    if(mlVertexCount / mlBatchStride >= mlBatchArraySize)
    {
        Error("Vertex batch has overflown! Flushing early!\n");

        // Zero counter so the current vtx is lost
        FlushTriBatch(eVtxBatchFlag_Position | eVtxBatchFlag_Color0 |
                      eVtxBatchFlag_Texture0, true);
    }

    //Coord
    mpVertexArray[mlVertexCount + 0] =    apVtx->pos.x + avTransform->x;
    mpVertexArray[mlVertexCount + 1] =    apVtx->pos.y + avTransform->y;
    mpVertexArray[mlVertexCount + 2] =    apVtx->pos.z + avTransform->z;

    //Color
    mpVertexArray[mlVertexCount + 3] =    apVtx->col.r;
    mpVertexArray[mlVertexCount + 4] =    apVtx->col.g;
    mpVertexArray[mlVertexCount + 5] =    apVtx->col.b;
    mpVertexArray[mlVertexCount + 6] =    apVtx->col.a;
    //Texture coord
    mpVertexArray[mlVertexCount + 7] =    apVtx->tex.x;
    mpVertexArray[mlVertexCount + 8] =    apVtx->tex.y;
    mpVertexArray[mlVertexCount + 9] =    apVtx->tex.z;

    //Normal coord
    mpVertexArray[mlVertexCount + 10] =    apVtx->norm.x;
    mpVertexArray[mlVertexCount + 11] =    apVtx->norm.y;
    mpVertexArray[mlVertexCount + 12] =    apVtx->norm.z;

    mlVertexCount += mlBatchStride;
}

//-----------------------------------------------------------------------

void cLowLevelGraphicsSDL::AddVertexToBatch(const cVertex *apVtx, const cMatrixf* aMtx)
{
    Error("Vertex to batch matrix func not implemented\n");
}

//-----------------------------------------------------------------------

void cLowLevelGraphicsSDL::AddVertexToBatch_Size2D(const cVertex *apVtx, const cVector3f* avTransform,
        const cColor* apCol, const float &mfW, const float &mfH)
{
    if(mlVertexCount / mlBatchStride >= mlBatchArraySize)
    {
        Error("Vertex batch has overflown! Flushing early!\n");

        // Zero counter so the current vtx is lost
        FlushTriBatch(eVtxBatchFlag_Position | eVtxBatchFlag_Color0 |
                      eVtxBatchFlag_Texture0, true);
    }

    //Coord
    mpVertexArray[mlVertexCount + 0] =    avTransform->x + mfW;
    mpVertexArray[mlVertexCount + 1] =    avTransform->y + mfH;
    mpVertexArray[mlVertexCount + 2] =    avTransform->z;

    //Color
    mpVertexArray[mlVertexCount + 3] =    apCol->r;
    mpVertexArray[mlVertexCount + 4] =    apCol->g;
    mpVertexArray[mlVertexCount + 5] =    apCol->b;
    mpVertexArray[mlVertexCount + 6] =    apCol->a;

    //Texture coord
    mpVertexArray[mlVertexCount + 7] =    apVtx->tex.x;
    mpVertexArray[mlVertexCount + 8] =    apVtx->tex.y;
    mpVertexArray[mlVertexCount + 9] =    apVtx->tex.z;

    mlVertexCount += mlBatchStride;
}

//-----------------------------------------------------------------------

void cLowLevelGraphicsSDL::AddVertexToBatch_Raw(    const cVector3f& avPos, const cColor &aColor,
        const cVector3f& avTex)
{
    if(mlVertexCount / mlBatchStride >= mlBatchArraySize)
    {
        Error("Vertex batch has overflown! Flushing early!\n");

        // Zero counter so the current vtx is lost
        FlushTriBatch(eVtxBatchFlag_Position | eVtxBatchFlag_Color0 |
                      eVtxBatchFlag_Texture0, true);
    }

    //Coord
    mpVertexArray[mlVertexCount + 0] =    avPos.x;
    mpVertexArray[mlVertexCount + 1] =    avPos.y;
    mpVertexArray[mlVertexCount + 2] =    avPos.z;

    //Color
    mpVertexArray[mlVertexCount + 3] =    aColor.r;
    mpVertexArray[mlVertexCount + 4] =    aColor.g;
    mpVertexArray[mlVertexCount + 5] =    aColor.b;
    mpVertexArray[mlVertexCount + 6] =    aColor.a;

    //Texture coord
    mpVertexArray[mlVertexCount + 7] =    avTex.x;
    mpVertexArray[mlVertexCount + 8] =    avTex.y;
    mpVertexArray[mlVertexCount + 9] =    avTex.z;

    mlVertexCount += mlBatchStride;
}


//-----------------------------------------------------------------------

void cLowLevelGraphicsSDL::AddIndexToBatch(int alIndex)
{
    if(mlIndexCount >= mlBatchArraySize)
    {
        Error("Index batch has overflown! Flushing early!\n");

        // Zero counter so the current vtx batch is lost
        FlushTriBatch(eVtxBatchFlag_Position | eVtxBatchFlag_Color0 |
                      eVtxBatchFlag_Texture0, true);
    }

    mpIndexArray[mlIndexCount] = alIndex;
    mlIndexCount++;
}

//-----------------------------------------------------------------------

void cLowLevelGraphicsSDL::AddTexCoordToBatch(unsigned int alUnit, const cVector3f *apCoord)
{
    unsigned int lCount = mlTexCoordArrayCount[alUnit];

    mpTexCoordArray[alUnit][lCount + 0] = apCoord->x;
    mpTexCoordArray[alUnit][lCount + 1] = apCoord->y;
    mpTexCoordArray[alUnit][lCount + 2] = apCoord->z;

    mlTexCoordArrayCount[alUnit] += 3;
}

//-----------------------------------------------------------------------

void cLowLevelGraphicsSDL::SetBatchTextureUnitActive(unsigned int alUnit, bool abActive)
{
    glClientActiveTextureARB(GL_TEXTURE0_ARB + alUnit);

    if(abActive == false)
    {
        glTexCoordPointer(3, GL_FLOAT, sizeof(float)*mlBatchStride, &mpVertexArray[7]);
    }
    else
    {
        glTexCoordPointer(3, GL_FLOAT, 0, &mpTexCoordArray[alUnit][0]);
    }
}

//-----------------------------------------------------------------------

void cLowLevelGraphicsSDL::FlushTriBatch(tVtxBatchFlag aTypeFlags, bool abAutoClear)
{
    SetVtxBatchStates(aTypeFlags);
    SetUpBatchArrays();

    glDrawElements(GL_TRIANGLES, mlIndexCount, GL_UNSIGNED_INT, mpIndexArray);

    if(abAutoClear)
    {
        mlIndexCount = 0;
        mlVertexCount = 0;
        for(int i = 0; i < kMaxTextureUnits; i++)
        {
            mlTexCoordArrayCount[i] = 0;
        }
    }
}

//-----------------------------------------------------------------------

void cLowLevelGraphicsSDL::FlushQuadBatch(tVtxBatchFlag aTypeFlags, bool abAutoClear)
{
    SetVtxBatchStates(aTypeFlags);
    SetUpBatchArrays();

    glDrawElements(GL_QUADS, mlIndexCount, GL_UNSIGNED_INT, mpIndexArray);

    if(abAutoClear)
    {
        mlIndexCount = 0;
        mlVertexCount = 0;
        for(int i = 0; i < kMaxTextureUnits; i++)
        {
            mlTexCoordArrayCount[i] = 0;
        }
    }
}

//-----------------------------------------------------------------------

void cLowLevelGraphicsSDL::ClearBatch()
{
    mlIndexCount = 0;
    mlVertexCount = 0;
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// IMPLEMENTAION SPECIFICS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PRIVATE METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

void cLowLevelGraphicsSDL::SetUpBatchArrays()
{
    //Set the arrays
    glVertexPointer(3, GL_FLOAT, sizeof(float)*mlBatchStride, mpVertexArray);
    glColorPointer(4, GL_FLOAT, sizeof(float)*mlBatchStride, &mpVertexArray[3]);
    glNormalPointer(GL_FLOAT, sizeof(float)*mlBatchStride, &mpVertexArray[10]);

    glClientActiveTextureARB(GL_TEXTURE0_ARB);
    glTexCoordPointer(3, GL_FLOAT, sizeof(float)*mlBatchStride, &mpVertexArray[7]);
}

//-----------------------------------------------------------------------

void cLowLevelGraphicsSDL::SetVtxBatchStates(tVtxBatchFlag aFlags)
{
    cVertexBufferOGL_VBO::InvalidateClientStateCache();

    if(aFlags & eVtxBatchFlag_Position)
    {
        glEnableClientState(GL_VERTEX_ARRAY );
    }
    else
    {
        glDisableClientState(GL_VERTEX_ARRAY );
    }

    if(aFlags & eVtxBatchFlag_Color0)
    {
        glEnableClientState(GL_COLOR_ARRAY );
    }
    else
    {
        glDisableClientState(GL_COLOR_ARRAY );
    }

    if(aFlags & eVtxBatchFlag_Normal)
    {
        glEnableClientState(GL_NORMAL_ARRAY );
    }
    else
    {
        glDisableClientState(GL_NORMAL_ARRAY );
    }


    if(aFlags & eVtxBatchFlag_Texture0)
    {
        glClientActiveTextureARB(GL_TEXTURE0_ARB);
        glEnableClientState(GL_TEXTURE_COORD_ARRAY );
    }
    else
    {
        glClientActiveTextureARB(GL_TEXTURE0_ARB);
        glDisableClientState(GL_TEXTURE_COORD_ARRAY );
    }

    if(aFlags & eVtxBatchFlag_Texture1)
    {
        glClientActiveTextureARB(GL_TEXTURE1_ARB);
        glEnableClientState(GL_TEXTURE_COORD_ARRAY );
    }
    else
    {
        glClientActiveTextureARB(GL_TEXTURE1_ARB);
        glDisableClientState(GL_TEXTURE_COORD_ARRAY );
    }

    if(aFlags & eVtxBatchFlag_Texture2)
    {
        glClientActiveTextureARB(GL_TEXTURE2_ARB);
        glEnableClientState(GL_TEXTURE_COORD_ARRAY );
    }
    else
    {
        glClientActiveTextureARB(GL_TEXTURE2_ARB);
        glDisableClientState(GL_TEXTURE_COORD_ARRAY );
    }


}

//-----------------------------------------------------------------------

void cLowLevelGraphicsSDL::SetMatrixMode(eMatrix mType)
{
    switch(mType)
    {
    case eMatrix_ModelView:
        glMatrixMode(GL_MODELVIEW);
        break;
    case eMatrix_Projection:
        glMatrixMode(GL_PROJECTION);
        break;
    case eMatrix_Texture:
        glMatrixMode(GL_TEXTURE);
        break;
    }
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// GLOBAL FUNCTIONS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

GLenum GetGLWrapEnum(eTextureWrap aMode)
{
    switch(aMode)
    {
    case eTextureWrap_Clamp:
        return GL_CLAMP;
    case eTextureWrap_Repeat:
        return GL_REPEAT;
    case eTextureWrap_ClampToEdge:
        return GL_CLAMP_TO_EDGE;
    case eTextureWrap_ClampToBorder:
        return GL_CLAMP_TO_BORDER;
    }

    return GL_REPEAT;
}


//-----------------------------------------------------------------------

GLenum PixelFormatToGLFormat(ePixelFormat aFormat)
{
    switch(aFormat)
    {
    case ePixelFormat_Alpha:
        return GL_ALPHA;
    case ePixelFormat_Luminance:
        return GL_LUMINANCE;
    case ePixelFormat_LuminanceAlpha:
        return GL_LUMINANCE_ALPHA;
    case ePixelFormat_RGB:
        return GL_RGB;
    case ePixelFormat_RGBA:
        return GL_RGBA;
    case ePixelFormat_BGR:
        return GL_BGR_EXT;
    case ePixelFormat_BGRA:
        return GL_BGRA_EXT;
    case ePixelFormat_Depth16:
        return GL_DEPTH_COMPONENT;
    case ePixelFormat_Depth24:
        return GL_DEPTH_COMPONENT;
    case ePixelFormat_Depth32:
        return GL_DEPTH_COMPONENT;
    case ePixelFormat_Alpha16:
        return GL_ALPHA;
    case ePixelFormat_Luminance16:
        return GL_LUMINANCE;
    case ePixelFormat_LuminanceAlpha16:
        return GL_LUMINANCE_ALPHA;
    case ePixelFormat_RGB16:
        return GL_RGB;
    case ePixelFormat_RGBA16:
        return GL_RGBA;
    case ePixelFormat_Alpha32:
        return GL_ALPHA;
    case ePixelFormat_Luminance32:
        return GL_LUMINANCE;
    case ePixelFormat_LuminanceAlpha32:
        return GL_LUMINANCE_ALPHA;
    case ePixelFormat_RGB32:
        return GL_RGB;
    case ePixelFormat_RGBA32:
        return GL_RGBA;
    };

    return 0;
}

//-------------------------------------------------

GLenum PixelFormatToGLInternalFormat(ePixelFormat aFormat)
{
    switch(aFormat)
    {
    case ePixelFormat_Alpha:
        return GL_ALPHA8;
    case ePixelFormat_Luminance:
        return GL_LUMINANCE8;
    case ePixelFormat_LuminanceAlpha:
        return GL_LUMINANCE8_ALPHA8;
    case ePixelFormat_RGB:
        return GL_RGB8;
    case ePixelFormat_RGBA:
        return GL_RGBA8;
    case ePixelFormat_BGR:
        return GL_RGB8;
    case ePixelFormat_BGRA:
        return GL_RGBA8;
    case ePixelFormat_Depth16:
        return GL_DEPTH_COMPONENT16;
    case ePixelFormat_Depth24:
        return GL_DEPTH_COMPONENT24;
    case ePixelFormat_Depth32:
        return GL_DEPTH_COMPONENT32;
    case ePixelFormat_Alpha16:
        return GL_ALPHA16F_ARB;
    case ePixelFormat_Luminance16:
        return GL_LUMINANCE16F_ARB;
    case ePixelFormat_LuminanceAlpha16:
        return GL_LUMINANCE_ALPHA16F_ARB;
    case ePixelFormat_RGB16:
        return GL_RGB16F_ARB;
    case ePixelFormat_RGBA16:
        return GL_RGBA16F_ARB;
    case ePixelFormat_Alpha32:
        return GL_ALPHA32F_ARB;
    case ePixelFormat_Luminance32:
        return GL_LUMINANCE32F_ARB;
    case ePixelFormat_LuminanceAlpha32:
        return GL_LUMINANCE_ALPHA32F_ARB;
    case ePixelFormat_RGB32:
        return GL_RGB32F_ARB;
    case ePixelFormat_RGBA32:
        return GL_RGBA32F_ARB;
    };

    return 0;
}

//-------------------------------------------------

GLenum GetGLCompressionFormatFromPixelFormat(ePixelFormat aFormat)
{
    switch(aFormat)
    {
    case ePixelFormat_DXT1:
        return GL_COMPRESSED_RGBA_S3TC_DXT1_EXT;
    case ePixelFormat_DXT3:
        return GL_COMPRESSED_RGBA_S3TC_DXT3_EXT;
    case ePixelFormat_DXT5:
        return GL_COMPRESSED_RGBA_S3TC_DXT5_EXT;
    }
    return 0;
}

//-------------------------------------------------

GLenum TextureTypeToGLTarget(eTextureType aType)
{
    switch(aType)
    {
    case eTextureType_1D:
        return GL_TEXTURE_1D;
    case eTextureType_2D:
        return GL_TEXTURE_2D;
    case eTextureType_Rect:
        return iLowLevelGraphics::GetRectAs2D() ? GL_TEXTURE_2D : GL_TEXTURE_RECTANGLE;
    case eTextureType_CubeMap:
        return GL_TEXTURE_CUBE_MAP;
    case eTextureType_3D:
        return GL_TEXTURE_3D;
    }
    return 0;
}

//-----------------------------------------------------------------------

GLenum GetGLBlendEnum(eBlendFunc aType)
{
    switch(aType)
    {
    case eBlendFunc_Zero:
        return GL_ZERO;
    case eBlendFunc_One:
        return GL_ONE;
    case eBlendFunc_SrcColor:
        return GL_SRC_COLOR;
    case eBlendFunc_OneMinusSrcColor:
        return GL_ONE_MINUS_SRC_COLOR;
    case eBlendFunc_DestColor:
        return GL_DST_COLOR;
    case eBlendFunc_OneMinusDestColor:
        return GL_ONE_MINUS_DST_COLOR;
    case eBlendFunc_SrcAlpha:
        return GL_SRC_ALPHA;
    case eBlendFunc_OneMinusSrcAlpha:
        return GL_ONE_MINUS_SRC_ALPHA;
    case eBlendFunc_DestAlpha:
        return GL_DST_ALPHA;
    case eBlendFunc_OneMinusDestAlpha:
        return GL_ONE_MINUS_DST_ALPHA;
    case eBlendFunc_SrcAlphaSaturate:
        return GL_SRC_ALPHA_SATURATE;
    }
    return 0;
}

//-----------------------------------------------------------------------

GLenum GetGLTextureParamEnum(eTextureParam aType)
{
    switch(aType)
    {
    case eTextureParam_ColorFunc:
        return GL_COMBINE_RGB_ARB;
    case eTextureParam_AlphaFunc:
        return GL_COMBINE_ALPHA_ARB;
    case eTextureParam_ColorSource0:
        return GL_SOURCE0_RGB_ARB;
    case eTextureParam_ColorSource1:
        return GL_SOURCE1_RGB_ARB;
    case eTextureParam_ColorSource2:
        return GL_SOURCE2_RGB_ARB;
    case eTextureParam_AlphaSource0:
        return GL_SOURCE0_ALPHA_ARB;
    case eTextureParam_AlphaSource1:
        return GL_SOURCE1_ALPHA_ARB;
    case eTextureParam_AlphaSource2:
        return GL_SOURCE2_ALPHA_ARB;
    case eTextureParam_ColorOp0:
        return GL_OPERAND0_RGB_ARB;
    case eTextureParam_ColorOp1:
        return GL_OPERAND1_RGB_ARB;
    case eTextureParam_ColorOp2:
        return GL_OPERAND2_RGB_ARB;
    case eTextureParam_AlphaOp0:
        return GL_OPERAND0_ALPHA_ARB;
    case eTextureParam_AlphaOp1:
        return GL_OPERAND1_ALPHA_ARB;
    case eTextureParam_AlphaOp2:
        return GL_OPERAND2_ALPHA_ARB;
    case eTextureParam_ColorScale:
        return GL_RGB_SCALE_ARB;
    case eTextureParam_AlphaScale:
        return GL_ALPHA_SCALE;
    }
    return 0;
}

//-----------------------------------------------------------------------

GLenum GetGLTextureOpEnum(eTextureOp aType)
{
    switch(aType)
    {
    case eTextureOp_Color:
        return GL_SRC_COLOR;
    case eTextureOp_OneMinusColor:
        return GL_ONE_MINUS_SRC_COLOR;
    case eTextureOp_Alpha:
        return GL_SRC_ALPHA;
    case eTextureOp_OneMinusAlpha:
        return GL_ONE_MINUS_SRC_ALPHA;
    }
    return 0;
}

//-----------------------------------------------------------------------

GLenum GetGLTextureSourceEnum(eTextureSource aType)
{
    switch(aType)
    {
    case eTextureSource_Texture:
        return GL_TEXTURE;
    case eTextureSource_Constant:
        return GL_CONSTANT_ARB;
    case eTextureSource_Primary:
        return GL_PRIMARY_COLOR_ARB;
    case eTextureSource_Previous:
        return GL_PREVIOUS_ARB;
    }
    return 0;
}
//-----------------------------------------------------------------------

GLenum GetGLTextureTargetEnum(eTextureType aType)
{
    switch(aType)
    {
    case eTextureType_1D:
        return GL_TEXTURE_1D;
    case eTextureType_2D:
        return GL_TEXTURE_2D;
    case eTextureType_Rect:
        return iLowLevelGraphics::GetRectAs2D() ? GL_TEXTURE_2D : GL_TEXTURE_RECTANGLE;
    case eTextureType_CubeMap:
        return GL_TEXTURE_CUBE_MAP;
    case eTextureType_3D:
        return GL_TEXTURE_3D;
    }
    return 0;
}

//-----------------------------------------------------------------------

GLenum GetGLTextureCompareMode(eTextureCompareMode aMode)
{
    switch(aMode)
    {
    case eTextureCompareMode_None:
        return GL_NONE;
    case eTextureCompareMode_RToTexture:
        return GL_COMPARE_R_TO_TEXTURE;
    }
    return 0;
}

GLenum GetGLTextureCompareFunc(eTextureCompareFunc aFunc)
{
    switch(aFunc)
    {
    case eTextureCompareFunc_LessOrEqual:
        return GL_LEQUAL;
    case eTextureCompareFunc_GreaterOrEqual:
        return GL_GEQUAL;
    }
    return 0;
}

//-----------------------------------------------------------------------

GLenum GetGLTextureFuncEnum(eTextureFunc aType)
{
    switch(aType)
    {
    case eTextureFunc_Modulate:
        return GL_MODULATE;
    case eTextureFunc_Replace:
        return GL_REPLACE;
    case eTextureFunc_Add:
        return GL_ADD;
    case eTextureFunc_Substract:
        return GL_SUBTRACT_ARB;
    case eTextureFunc_AddSigned:
        return GL_ADD_SIGNED_ARB;
    case eTextureFunc_Interpolate:
        return GL_INTERPOLATE_ARB;
    case eTextureFunc_Dot3RGB:
        return GL_DOT3_RGB_ARB;
    case eTextureFunc_Dot3RGBA:
        return GL_DOT3_RGBA_ARB;
    }
    return 0;
}

//-----------------------------------------------------------------------
GLenum GetGLDepthTestFuncEnum(eDepthTestFunc aType)
{
    switch(aType)
    {
    case eDepthTestFunc_Never:
        return GL_NEVER;
    case eDepthTestFunc_Less:
        return GL_LESS;
    case eDepthTestFunc_LessOrEqual:
        return GL_LEQUAL;
    case eDepthTestFunc_Greater:
        return GL_GREATER;
    case eDepthTestFunc_GreaterOrEqual:
        return GL_GEQUAL;
    case eDepthTestFunc_Equal:
        return GL_EQUAL;
    case eDepthTestFunc_NotEqual:
        return GL_NOTEQUAL;
    case eDepthTestFunc_Always:
        return GL_ALWAYS;
    }
    return 0;
}

//-----------------------------------------------------------------------

GLenum GetGLAlphaTestFuncEnum(eAlphaTestFunc aType)
{
    switch(aType)
    {
    case eAlphaTestFunc_Never:
        return GL_NEVER;
    case eAlphaTestFunc_Less:
        return GL_LESS;
    case eAlphaTestFunc_LessOrEqual:
        return GL_LEQUAL;
    case eAlphaTestFunc_Greater:
        return GL_GREATER;
    case eAlphaTestFunc_GreaterOrEqual:
        return GL_GEQUAL;
    case eAlphaTestFunc_Equal:
        return GL_EQUAL;
    case eAlphaTestFunc_NotEqual:
        return GL_NOTEQUAL;
    case eAlphaTestFunc_Always:
        return GL_ALWAYS;
    }
    return 0;
}

//-----------------------------------------------------------------------

GLenum GetGLStencilFuncEnum(eStencilFunc aType)
{
    switch(aType)
    {
    case eStencilFunc_Never:
        return GL_NEVER;
    case eStencilFunc_Less:
        return GL_LESS;
    case eStencilFunc_LessOrEqual:
        return GL_LEQUAL;
    case eStencilFunc_Greater:
        return GL_GREATER;
    case eStencilFunc_GreaterOrEqual:
        return GL_GEQUAL;
    case eStencilFunc_Equal:
        return GL_EQUAL;
    case eStencilFunc_NotEqual:
        return GL_NOTEQUAL;
    case eStencilFunc_Always:
        return GL_ALWAYS;
    }
    return 0;
}

//-----------------------------------------------------------------------

GLenum GetGLStencilOpEnum(eStencilOp aType)
{
    switch(aType)
    {
    case eStencilOp_Keep:
        return GL_KEEP;
    case eStencilOp_Zero:
        return GL_ZERO;
    case eStencilOp_Replace:
        return GL_REPLACE;
    case eStencilOp_Increment:
        return GL_INCR;
    case eStencilOp_Decrement:
        return GL_DECR;
    case eStencilOp_Invert:
        return GL_INVERT;
    case eStencilOp_IncrementWrap:
        return GL_INCR_WRAP_EXT;
    case eStencilOp_DecrementWrap:
        return GL_DECR_WRAP_EXT;
    }
    return 0;
}

//-----------------------------------------------------------------------



}
