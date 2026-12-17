#include "impl/OpenGL/FrameBufferGL.h"

#include "system/LowLevelSystem.h"

#include "impl/SDL/SDLTexture.h"
#include "impl/SDL/LowLevelGraphicsSDL.h"



namespace hpl
{


//////////////////////////////////////////////////////////////////////////
// DEPTH AND STENCIL BUFFER
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

//Creates a depth renderbuffer, falls back to fewer bits if the driver refuses the format.
static GLuint CreateDepthRenderBuffer(const cVector2l& avSize, int &alDepthBits)
{
    static const int vBits[] = {32, 24, 16};
    static const GLenum vFormats[] = {GL_DEPTH_COMPONENT32, GL_DEPTH_COMPONENT24, GL_DEPTH_COMPONENT16};

    for(int i = 0; i < 3; ++i)
    {
        if(vBits[i] > alDepthBits)
        {
            continue;
        }

        while(glGetError() != GL_NO_ERROR);

        GLuint lHandle = 0;
        glGenRenderbuffersEXT(1, &lHandle);
        glBindRenderbufferEXT(GL_RENDERBUFFER_EXT, lHandle);
        glRenderbufferStorageEXT(GL_RENDERBUFFER_EXT, vFormats[i], avSize.x, avSize.y);

        if(glGetError() == GL_NO_ERROR)
        {
            if(vBits[i] != alDepthBits)
            {
                Warning("Depth buffer with %d bits not supported, using %d bits.\n", alDepthBits, vBits[i]);
                alDepthBits = vBits[i];
            }
            return lHandle;
        }

        glDeleteRenderbuffersEXT(1, &lHandle);
    }

    return 0;
}

//-----------------------------------------------------------------------

//Checks (once) if a frame buffer with separate depth and stencil render buffers is accepted by the driver.
static bool SeparateDepthStencilSupported()
{
    static int lSupported = -1;
    if(lSupported >= 0)
    {
        return lSupported == 1;
    }
    lSupported = 0;

    const int lSize = 64;
    const GLenum lColorTarget = TextureTypeToGLTarget(eTextureType_Rect);
    const GLenum lColorBinding = lColorTarget == GL_TEXTURE_2D ? GL_TEXTURE_BINDING_2D : GL_TEXTURE_BINDING_RECTANGLE_ARB;
    GLint lPrevTexture = 0, lPrevFrameBuffer = 0, lPrevRenderBuffer = 0;
    glGetIntegerv(lColorBinding, &lPrevTexture);
    glGetIntegerv(GL_FRAMEBUFFER_BINDING_EXT, &lPrevFrameBuffer);
    glGetIntegerv(GL_RENDERBUFFER_BINDING_EXT, &lPrevRenderBuffer);

    while(glGetError() != GL_NO_ERROR);

    GLuint lColor = 0, lDepth = 0, lStencil = 0, lFrameBuffer = 0;

    glGenTextures(1, &lColor);
    glBindTexture(lColorTarget, lColor);
    glTexImage2D(lColorTarget, 0, GL_RGBA8, lSize, lSize, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    glTexParameteri(lColorTarget, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(lColorTarget, GL_TEXTURE_MAG_FILTER, GL_NEAREST);

    glGenRenderbuffersEXT(1, &lDepth);
    glBindRenderbufferEXT(GL_RENDERBUFFER_EXT, lDepth);
    glRenderbufferStorageEXT(GL_RENDERBUFFER_EXT, GL_DEPTH_COMPONENT24, lSize, lSize);

    glGenRenderbuffersEXT(1, &lStencil);
    glBindRenderbufferEXT(GL_RENDERBUFFER_EXT, lStencil);
    glRenderbufferStorageEXT(GL_RENDERBUFFER_EXT, GL_STENCIL_INDEX8_EXT, lSize, lSize);

    glGenFramebuffersEXT(1, &lFrameBuffer);
    glBindFramebufferEXT(GL_FRAMEBUFFER_EXT, lFrameBuffer);
    glFramebufferTexture2DEXT(GL_FRAMEBUFFER_EXT, GL_COLOR_ATTACHMENT0_EXT, lColorTarget, lColor, 0);
    glFramebufferRenderbufferEXT(GL_FRAMEBUFFER_EXT, GL_DEPTH_ATTACHMENT_EXT, GL_RENDERBUFFER_EXT, lDepth);
    glFramebufferRenderbufferEXT(GL_FRAMEBUFFER_EXT, GL_STENCIL_ATTACHMENT_EXT, GL_RENDERBUFFER_EXT, lStencil);

    if(glCheckFramebufferStatusEXT(GL_FRAMEBUFFER_EXT) == GL_FRAMEBUFFER_COMPLETE_EXT && glGetError() == GL_NO_ERROR)
    {
        lSupported = 1;
    }

    glBindFramebufferEXT(GL_FRAMEBUFFER_EXT, lPrevFrameBuffer);
    glBindRenderbufferEXT(GL_RENDERBUFFER_EXT, lPrevRenderBuffer);
    glDeleteFramebuffersEXT(1, &lFrameBuffer);
    glDeleteRenderbuffersEXT(1, &lDepth);
    glDeleteRenderbuffersEXT(1, &lStencil);
    glBindTexture(lColorTarget, lPrevTexture);
    glDeleteTextures(1, &lColor);
    while(glGetError() != GL_NO_ERROR);

    Log(" Frame buffer with separate depth and stencil: %d\n", lSupported);

    return lSupported == 1;
}

//-----------------------------------------------------------------------

cDepthStencilBufferGL::cDepthStencilBufferGL(const cVector2l& avSize, int alDepthBits, int alStencilBits)
    : iDepthStencilBuffer(avSize, alDepthBits, alStencilBits)
{
    mlHandle = 0;
    mlStencilHandle = 0;

    ///////////////////////////////////
    // Create depth and stencil
    if(alDepthBits > 0 && alStencilBits > 0)
    {
        ///////
        //Check so bit sizes are correct
        if(alDepthBits != 24 || alStencilBits != 8)
        {
            Error("Depth-stencil has %d depth bits and %d stencil bits! Only a combination of 24 depth bits and 8 stencil bits is supported!\n",
                  mlDepthBits, mlStencilBits);
            return;
        }

        bool bForceNoStencil = iLowLevelGraphics::GetForceNoStencil();

        ///////
        //Packed
        if(GLEW_EXT_packed_depth_stencil && bForceNoStencil == false)
        {
            glGenRenderbuffersEXT(1, &mlHandle);
            glBindRenderbufferEXT(GL_RENDERBUFFER_EXT, mlHandle);
            glRenderbufferStorageEXT(GL_RENDERBUFFER_EXT, GL_DEPTH24_STENCIL8_EXT, avSize.x, avSize.y);
            mlStencilHandle = mlHandle;
        }
        ///////
        //Two render buffers
        else if(bForceNoStencil == false && SeparateDepthStencilSupported())
        {
            mlHandle = CreateDepthRenderBuffer(avSize, mlDepthBits);

            glGenRenderbuffersEXT(1, &mlStencilHandle);
            glBindRenderbufferEXT(GL_RENDERBUFFER_EXT, mlStencilHandle);
            glRenderbufferStorageEXT(GL_RENDERBUFFER_EXT, GL_STENCIL_INDEX8_EXT, avSize.x, avSize.y);
        }
        ///////
        //Depth only. Users must check GetStencilBits() and not rely on stencil.
        else
        {
            static bool bWarned = false;
            if(bWarned == false)
            {
                Warning("%s, using depth only!\n", bForceNoStencil ? "ForceNoStencil is on" :
                        "Drivers do not support stencil in frame buffers (no packed depth-stencil)");
                bWarned = true;
            }
            mlStencilBits = 0;
            mlHandle = CreateDepthRenderBuffer(avSize, mlDepthBits);
        }
    }
    ///////////////////////////////////
    // Create depth buffer
    else if(alDepthBits > 0)
    {
        mlHandle = CreateDepthRenderBuffer(avSize, mlDepthBits);
        if(mlHandle == 0)
        {
            Error("Invalid depth format: %d bits! Could not create depth buffer\n", alDepthBits);
        }
    }
    ///////////////////////////////////
    // Create stencil buffer
    else if(alStencilBits > 0)
    {
        GLenum stencilType = 0;
        switch(alStencilBits)
        {
        case 1:
            stencilType = GL_STENCIL_INDEX1_EXT;
            break;
        case 4:
            stencilType = GL_STENCIL_INDEX4_EXT;
            break;
        case 8:
            stencilType = GL_STENCIL_INDEX8_EXT;
            break;
        case 16:
            stencilType = GL_STENCIL_INDEX16_EXT;
            break;
        };

        if(stencilType == 0)
        {
            Error("Invalid stencil format: %d bits! Could not create stencil buffer\n", alStencilBits);
        }
        else
        {
            glGenRenderbuffersEXT(1, &mlHandle);
            glBindRenderbufferEXT(GL_RENDERBUFFER_EXT, mlHandle);
            glRenderbufferStorageEXT(GL_RENDERBUFFER_EXT, stencilType, avSize.x, avSize.y);
            mlStencilHandle = mlHandle;
        }
    }

}

//-----------------------------------------------------------------------

cDepthStencilBufferGL::~cDepthStencilBufferGL()
{
    if(mlStencilHandle != 0 && mlStencilHandle != mlHandle)
    {
        glDeleteRenderbuffersEXT(1, &mlStencilHandle);
    }
    if(mlHandle != 0)
    {
        glDeleteRenderbuffersEXT(1, &mlHandle);
    }
}

//-----------------------------------------------------------------------


//////////////////////////////////////////////////////////////////////////
// CONSTRUCTORS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

cFrameBufferGL::cFrameBufferGL(const tString& asName, iLowLevelGraphics* apLowLevelGraphics) : iFrameBuffer(asName, apLowLevelGraphics)
{
    glGenFramebuffersEXT(1, &mlHandle);

    mbIsUpdated = true;

}

//-----------------------------------------------------------------------

cFrameBufferGL::~cFrameBufferGL()
{
    glDeleteFramebuffersEXT(1, &mlHandle);
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PUBLIC METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

void cFrameBufferGL::SetTexture2D(int alColorIdx, iTexture *apTexture, int alMipmapLevel)
{
    if(CheckIfNullTexture(GL_COLOR_ATTACHMENT0_EXT, alColorIdx, apTexture))
    {
        return;
    }

    if(apTexture->GetType() != eTextureType_2D && apTexture->GetType() != eTextureType_Rect)
    {
        return;
    }

    AttachTexture(GL_COLOR_ATTACHMENT0_EXT, alColorIdx, apTexture, alMipmapLevel, 0);
}

//-----------------------------------------------------------------------

void cFrameBufferGL::SetTexture3D(int alColorIdx, iTexture *apTexture, int alZ, int alMipmapLevel)
{
    if(CheckIfNullTexture(GL_COLOR_ATTACHMENT0_EXT, alColorIdx, apTexture))
    {
        return;
    }

    if(apTexture->GetType() != eTextureType_3D)
    {
        return;
    }

    AttachTexture(GL_COLOR_ATTACHMENT0_EXT, alColorIdx, apTexture, alMipmapLevel, alZ);
}

//-----------------------------------------------------------------------

void cFrameBufferGL::SetTextureCubeMap(int alColorIdx, iTexture *apTexture, int alFace, int alMipmapLevel)
{
    if(CheckIfNullTexture(GL_COLOR_ATTACHMENT0_EXT, alColorIdx, apTexture))
    {
        return;
    }

    if(apTexture->GetType() != eTextureType_CubeMap)
    {
        return;
    }

    AttachTexture(GL_COLOR_ATTACHMENT0_EXT, alColorIdx, apTexture, alMipmapLevel, alFace);
}

//-----------------------------------------------------------------------

void cFrameBufferGL::SetDepthTexture2D(iTexture *apTexture, int alMipmapLevel)
{
    if(CheckIfNullTexture(GL_DEPTH_ATTACHMENT_EXT, 0, apTexture))
    {
        return;
    }

    if(apTexture->GetType() != eTextureType_2D && apTexture->GetType() != eTextureType_Rect)
    {
        return;
    }
    //TODO: Check so it is a depth texture.

    AttachTexture(GL_DEPTH_ATTACHMENT_EXT, 0, apTexture, alMipmapLevel, 0);
}

void cFrameBufferGL::SetDepthTextureCubeMap(iTexture *apTexture, int alFace, int alMipmapLevel)
{
    if(CheckIfNullTexture(GL_DEPTH_ATTACHMENT_EXT, 0, apTexture))
    {
        return;
    }

    if(apTexture->GetType() != eTextureType_CubeMap)
    {
        return;
    }
    //TODO: Check so it is a depth texture.

    AttachTexture(GL_DEPTH_ATTACHMENT_EXT, 0, apTexture, alMipmapLevel, alFace);
}

//-----------------------------------------------------------------------

void cFrameBufferGL::SetDepthStencilBuffer(iDepthStencilBuffer* apBuffer)
{
    glBindFramebufferEXT(GL_FRAMEBUFFER_EXT, mlHandle);

    ////////////////////////////
    //Check if a NULL value was passed, if so remove attachments
    if(apBuffer == NULL)
    {
        glFramebufferRenderbufferEXT(GL_FRAMEBUFFER_EXT, GL_DEPTH_ATTACHMENT_EXT, GL_RENDERBUFFER_EXT, 0);
        glFramebufferRenderbufferEXT(GL_FRAMEBUFFER_EXT, GL_STENCIL_ATTACHMENT_EXT, GL_RENDERBUFFER_EXT, 0);
        return;
    }

    cDepthStencilBufferGL *pBufferSDL = static_cast<cDepthStencilBufferGL *>(apBuffer);

    //////////////////////////////////
    //Attach depth buffer
    if(pBufferSDL->GetDepthBits() > 0)
    {
        glFramebufferRenderbufferEXT(    GL_FRAMEBUFFER_EXT, GL_DEPTH_ATTACHMENT_EXT,
                                         GL_RENDERBUFFER_EXT, pBufferSDL->GetHandle());

        mpDepthBuffer = apBuffer;
    }

    //////////////////////////////////
    //Attach stencil buffer
    if(pBufferSDL->GetStencilBits() > 0)
    {
        glFramebufferRenderbufferEXT(    GL_FRAMEBUFFER_EXT, GL_STENCIL_ATTACHMENT_EXT,
                                         GL_RENDERBUFFER_EXT, pBufferSDL->GetStencilHandle());
        mpStencilBuffer = apBuffer;
    }
    else
    {
        glFramebufferRenderbufferEXT(GL_FRAMEBUFFER_EXT, GL_STENCIL_ATTACHMENT_EXT, GL_RENDERBUFFER_EXT, 0);
        mpStencilBuffer = NULL;
    }

    glBindFramebufferEXT(GL_FRAMEBUFFER_EXT, 0);

    mbIsUpdated = true;

    //If this is the first thing set to the frame buffer, use that size.
    SetFirstSize(apBuffer->GetSize());
}

//-----------------------------------------------------------------------

bool cFrameBufferGL::CompileAndValidate()
{
    mbIsUpdated = true;
    bool bRet = false;

    glBindFramebufferEXT(GL_FRAMEBUFFER_EXT, mlHandle);

    /////////////////////////////////////////
    //Check color buffers
    //Empty slots below the last attachment become GL_NONE, so fragment output i always goes to attachment i.
    std::vector<GLenum> vColorBuffers;
    int lNumOfColorBuffers = 0;
    int lLastBuffer = -1;
    for(int i = 0; i < kMaxDrawColorBuffers; ++i)
    {
        if(mpColorBuffer[i] != NULL)
        {
            lLastBuffer = i;
            ++lNumOfColorBuffers;
        }
    }
    for(int i = 0; i <= lLastBuffer; ++i)
    {
        vColorBuffers.push_back(mpColorBuffer[i] != NULL ? (GLenum)(GL_COLOR_ATTACHMENT0_EXT + i) : (GLenum)GL_NONE);
    }
    //If no color buffers, turn of read and draw buffers.
    if(lNumOfColorBuffers == 0)
    {
        glDrawBuffer(GL_NONE);
        glReadBuffer(GL_NONE);
    }
    //One color buffer is active
    else if(lNumOfColorBuffers == 1)
    {
        glDrawBuffer(vColorBuffers[lLastBuffer]);
        glReadBuffer(vColorBuffers[lLastBuffer]);
    }
    //Multiple color buffers
    else
    {
        glDrawBuffers((GLsizei)vColorBuffers.size(), &vColorBuffers[0]);
    }

    /////////////////////////////////////////
    //Check for errors in fram buffer
    GLenum GLStatus = glCheckFramebufferStatusEXT(GL_FRAMEBUFFER_EXT);
    if(GLStatus == GL_FRAMEBUFFER_COMPLETE_EXT)
    {
        bRet = true;
    }
    //The configuration of the frame buffer is good, but unsupported
    else if(GLStatus == GL_FRAMEBUFFER_UNSUPPORTED_EXT)
    {
        Error("Frame buffer '%s' is not complete! Format is unsupported!\n", msName.c_str());
    }
    //The configuration of the frame buffer is bad
    else
    {
        switch(GLStatus)
        {
        case GL_FRAMEBUFFER_INCOMPLETE_ATTACHMENT_EXT:
            Error("Frame buffer '%s' is not complete! Incomplete attachments!\n", msName.c_str());
            break;
        case GL_FRAMEBUFFER_INCOMPLETE_MISSING_ATTACHMENT_EXT:
            Error("Frame buffer '%s' is not complete! Missing attachments!\n", msName.c_str());
            break;
        case GL_FRAMEBUFFER_INCOMPLETE_DIMENSIONS_EXT:
            Error("Frame buffer '%s' is not complete! Incomplete dimensions!\n", msName.c_str());
            break;
        case GL_FRAMEBUFFER_INCOMPLETE_FORMATS_EXT:
            Error("Frame buffer '%s' is not complete! Incomplete formats!\n", msName.c_str());
            break;
        case GL_FRAMEBUFFER_INCOMPLETE_DRAW_BUFFER_EXT:
            Error("Frame buffer '%s' is not complete! Incomplete draw buffer!\n", msName.c_str());
            break;
        case GL_FRAMEBUFFER_INCOMPLETE_READ_BUFFER_EXT:
            Error("Frame buffer '%s' is not complete! Incomplete read buffer!\n", msName.c_str());
            break;
        default:
            Error("Frame buffer '%s' is not complete! Unknown error!\n");
            break;
        };

    }
    glBindFramebufferEXT(GL_FRAMEBUFFER_EXT, 0);

    return bRet;
}

//-----------------------------------------------------------------------

void cFrameBufferGL::PostBindUpdate()
{
    for(int i = 0; i < kMaxDrawColorBuffers; ++i)
    {
        if(mpColorBuffer[i])
        {
            PostBindUpdateAttachment(mpColorBuffer[i]);
        }
    }
    if(mpDepthBuffer)
    {
        PostBindUpdateAttachment(mpDepthBuffer);
    }
    if(mpStencilBuffer)
    {
        PostBindUpdateAttachment(mpStencilBuffer);
    }
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PRIVATE METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

void cFrameBufferGL::PostBindUpdateAttachment(iFrameBufferAttachment *apAttachment)
{
    if(apAttachment->GetFrameBufferAttachmentType() == eFrameBufferAttachment_RenderBuffer)
    {
        return;
    }

    iTexture *pTexture = static_cast<iTexture *>(apAttachment);
    if(pTexture->UsesMipMaps())
    {
        pTexture->AutoGenerateMipmaps();
    }
}

//-----------------------------------------------------------------------

bool cFrameBufferGL::CheckIfNullTexture(int alAttachmentType, int alAttachmentIdx, iTexture *apTexture)
{
    if(apTexture)
    {
        return false;
    }

    glBindFramebufferEXT(GL_FRAMEBUFFER_EXT, mlHandle);
    glFramebufferTexture2DEXT(GL_FRAMEBUFFER_EXT, alAttachmentType + alAttachmentIdx, GL_TEXTURE_2D, 0, 0);
    glBindFramebufferEXT(GL_FRAMEBUFFER_EXT, 0);

    //Forget the detached texture, so CompileAndValidate does not count it
    if(alAttachmentType == GL_COLOR_ATTACHMENT0_EXT && alAttachmentIdx >= 0 && alAttachmentIdx < kMaxDrawColorBuffers)
    {
        mpColorBuffer[alAttachmentIdx] = NULL;
    }

    return true;
}

//-----------------------------------------------------------------------
void cFrameBufferGL::AttachTexture(int alAttachmentType, int alAttachmentIdx, iTexture *apTexture, int alMipmapLevel, int alExtra)
{
    eTextureType texType = apTexture->GetType();
    GLenum GLTarget = TextureTypeToGLTarget(texType);

    cSDLTexture *pTextureSDL = static_cast<cSDLTexture *>(apTexture);

    glBindFramebufferEXT(GL_FRAMEBUFFER_EXT, mlHandle);


    /////////////////////////////////////////////////
    //2D, Rect or Cube Texture
    if(    texType == eTextureType_2D ||
            texType == eTextureType_Rect ||
            texType == eTextureType_CubeMap)
    {
        glFramebufferTexture2DEXT(    GL_FRAMEBUFFER_EXT, alAttachmentType + alAttachmentIdx,
                                      texType == eTextureType_CubeMap ?
                                      GL_TEXTURE_CUBE_MAP_POSITIVE_X_ARB + alExtra : GLTarget,
                                      pTextureSDL->GetTextureHandle(), alMipmapLevel);

    }
    /////////////////////////////////////////////////
    //3D Texture
    else if(texType == eTextureType_3D)
    {
        glFramebufferTexture3DEXT(    GL_FRAMEBUFFER_EXT, alAttachmentType + alAttachmentIdx,
                                      GLTarget,
                                      pTextureSDL->GetTextureHandle(), alMipmapLevel,
                                      alExtra);
    }
    glBindFramebufferEXT(GL_FRAMEBUFFER_EXT, 0);

    //////////////////////////////
    //Set the correct buffer pointer
    switch(alAttachmentType)
    {
    case GL_COLOR_ATTACHMENT0_EXT:
        mpColorBuffer[alAttachmentIdx] = apTexture;
        break;
    case GL_DEPTH_ATTACHMENT_EXT:
        mpDepthBuffer = apTexture;
        break;
    case GL_STENCIL_ATTACHMENT_EXT:
        mpStencilBuffer = apTexture;
        break;
    }

    //////////////////////////////////////
    //If this is the first thing set to the frame buffer, use that size.
    SetFirstSize(cVector2l(apTexture->GetSize().x, apTexture->GetSize().y));

    mbIsUpdated = true;
}

//-----------------------------------------------------------------------

void cFrameBufferGL::SetFirstSize(const cVector2l &avSize)
{
    if(mvSize.x > -1)
    {
        return;
    }

    mvSize = avSize;
}

//-----------------------------------------------------------------------
}
