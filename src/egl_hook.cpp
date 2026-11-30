#include "egl_hook.h"
#include "color_grade_gl.h"

#include <EGL/egl.h>
#include <GLES3/gl3.h>

#include <mod/iaml.h>
#include <mod/logger.h>

#include <cstring>

namespace
{
    zyzgfx::PostProcessSettings g_settings;

    bool g_enabled = false;
    bool g_hookInstalled = false;
    EGLContext g_context = EGL_NO_CONTEXT;

    GLuint g_captureTexture = 0;
    GLuint g_captureFbo = 0;
    int g_captureWidth = 0;
    int g_captureHeight = 0;

    unsigned int g_eglLogMask = 0;

    void LogEglFailureOnce(unsigned int bit, const char* message)
    {
        if ((g_eglLogMask & bit) == 0)
        {
            g_eglLogMask |= bit;
            logger->Error("[EGL] %s", message);
        }
    }

    bool CheckGlErrors(const char* stage)
    {
        bool ok = true;
        GLenum error = GL_NO_ERROR;
        int count = 0;
        while ((error = glGetError()) != GL_NO_ERROR && count < 16)
        {
            logger->Error(
                "[EGL] GL error 0x%04X after %s",
                static_cast<unsigned int>(error),
                stage
            );
            ok = false;
            ++count;
        }
        if (count == 16)
            logger->Error("[EGL] stopped draining GL errors after 16 errors at %s", stage);
        return ok;
    }

    void DrainPreexistingGlErrors()
    {
        // GL error flags are context-global. Drain and report any error that
        // the game left before the post-process pass so later errors can be
        // attributed to ZyZGfx rather than silently misclassified.
        static GLenum lastReported = GL_NO_ERROR;
        GLenum error = GL_NO_ERROR;
        int count = 0;
        while ((error = glGetError()) != GL_NO_ERROR && count < 16)
        {
            if (error != lastReported)
            {
                logger->Info(
                    "[ZyZGfx] pre-existing game GL error 0x%04X observed before post-process (drained for diagnostics)",
                    static_cast<unsigned int>(error)
                );
                lastReported = error;
            }
            ++count;
        }
    }

    struct GLStateGuard
    {
        GLint drawFbo = 0;
        GLint readFbo = 0;
        GLint viewport[4]{};
        GLint program = 0;
        GLint vao = 0;
        GLint activeTexture = GL_TEXTURE0;
        GLint texture0 = 0;
        GLint texture1 = 0;
        GLint sampler0 = 0;
        GLint sampler1 = 0;
        GLint readBuffer = GL_BACK;
        GLint blendSrcRgb = GL_ONE;
        GLint blendDstRgb = GL_ZERO;
        GLint blendSrcAlpha = GL_ONE;
        GLint blendDstAlpha = GL_ZERO;
        GLint blendEquationRgb = GL_FUNC_ADD;
        GLint blendEquationAlpha = GL_FUNC_ADD;
        GLint depthFunc = GL_LESS;
        GLint scissorBox[4]{};
        GLint cullFaceMode = GL_BACK;
        GLint frontFace = GL_CCW;
        GLboolean colorMask[4]{};
        GLboolean depthMask = GL_TRUE;
        GLboolean blend = GL_FALSE;
        GLboolean depth = GL_FALSE;
        GLboolean stencil = GL_FALSE;
        GLboolean scissor = GL_FALSE;
        GLboolean cull = GL_FALSE;
        GLboolean rasterDiscard = GL_FALSE;

        GLStateGuard()
        {
            glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &drawFbo);
            glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &readFbo);
            glGetIntegerv(GL_VIEWPORT, viewport);
            glGetIntegerv(GL_CURRENT_PROGRAM, &program);
            glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &vao);
            glGetIntegerv(GL_ACTIVE_TEXTURE, &activeTexture);
            glGetIntegerv(GL_READ_BUFFER, &readBuffer);
            glGetBooleanv(GL_COLOR_WRITEMASK, colorMask);
            glGetBooleanv(GL_DEPTH_WRITEMASK, &depthMask);

            blend = glIsEnabled(GL_BLEND);
            depth = glIsEnabled(GL_DEPTH_TEST);
            stencil = glIsEnabled(GL_STENCIL_TEST);
            scissor = glIsEnabled(GL_SCISSOR_TEST);
            cull = glIsEnabled(GL_CULL_FACE);
            rasterDiscard = glIsEnabled(GL_RASTERIZER_DISCARD);

            glGetIntegerv(GL_BLEND_SRC_RGB, &blendSrcRgb);
            glGetIntegerv(GL_BLEND_DST_RGB, &blendDstRgb);
            glGetIntegerv(GL_BLEND_SRC_ALPHA, &blendSrcAlpha);
            glGetIntegerv(GL_BLEND_DST_ALPHA, &blendDstAlpha);
            glGetIntegerv(GL_BLEND_EQUATION_RGB, &blendEquationRgb);
            glGetIntegerv(GL_BLEND_EQUATION_ALPHA, &blendEquationAlpha);
            glGetIntegerv(GL_DEPTH_FUNC, &depthFunc);
            glGetIntegerv(GL_SCISSOR_BOX, scissorBox);
            glGetIntegerv(GL_CULL_FACE_MODE, &cullFaceMode);
            glGetIntegerv(GL_FRONT_FACE, &frontFace);

            glActiveTexture(GL_TEXTURE0);
            glGetIntegerv(GL_TEXTURE_BINDING_2D, &texture0);
            glGetIntegerv(GL_SAMPLER_BINDING, &sampler0);
            glActiveTexture(GL_TEXTURE1);
            glGetIntegerv(GL_TEXTURE_BINDING_2D, &texture1);
            glGetIntegerv(GL_SAMPLER_BINDING, &sampler1);
            glActiveTexture(static_cast<GLenum>(activeTexture));
        }

        static void RestoreEnable(GLenum capability, GLboolean enabled)
        {
            if (enabled) glEnable(capability);
            else glDisable(capability);
        }

        ~GLStateGuard()
        {
            glBindFramebuffer(GL_DRAW_FRAMEBUFFER, static_cast<GLuint>(drawFbo));
            glBindFramebuffer(GL_READ_FRAMEBUFFER, static_cast<GLuint>(readFbo));
            glReadBuffer(static_cast<GLenum>(readBuffer));
            glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);

            glUseProgram(static_cast<GLuint>(program));
            glBindVertexArray(static_cast<GLuint>(vao));

            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(texture0));
            glBindSampler(0, static_cast<GLuint>(sampler0));
            glActiveTexture(GL_TEXTURE1);
            glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(texture1));
            glBindSampler(1, static_cast<GLuint>(sampler1));
            glActiveTexture(static_cast<GLenum>(activeTexture));

            glColorMask(colorMask[0], colorMask[1], colorMask[2], colorMask[3]);
            glDepthMask(depthMask);
            glBlendFuncSeparate(
                static_cast<GLenum>(blendSrcRgb),
                static_cast<GLenum>(blendDstRgb),
                static_cast<GLenum>(blendSrcAlpha),
                static_cast<GLenum>(blendDstAlpha)
            );
            glBlendEquationSeparate(
                static_cast<GLenum>(blendEquationRgb),
                static_cast<GLenum>(blendEquationAlpha)
            );
            glDepthFunc(static_cast<GLenum>(depthFunc));
            glScissor(scissorBox[0], scissorBox[1], scissorBox[2], scissorBox[3]);
            glCullFace(static_cast<GLenum>(cullFaceMode));
            glFrontFace(static_cast<GLenum>(frontFace));
            RestoreEnable(GL_BLEND, blend);
            RestoreEnable(GL_DEPTH_TEST, depth);
            RestoreEnable(GL_STENCIL_TEST, stencil);
            RestoreEnable(GL_SCISSOR_TEST, scissor);
            RestoreEnable(GL_CULL_FACE, cull);
            RestoreEnable(GL_RASTERIZER_DISCARD, rasterDiscard);
        }
    };

    void ResetCaptureHandles()
    {
        // The old context may already be destroyed; do not delete old names
        // in the new context.
        g_captureTexture = 0;
        g_captureFbo = 0;
        g_captureWidth = 0;
        g_captureHeight = 0;
        zyzgfx::PostProcess_ForgetContext();
        g_eglLogMask = 0;
    }

    bool EnsureCaptureTarget(int width, int height)
    {
        if (width <= 0 || height <= 0)
        {
            LogEglFailureOnce(1u << 0, "capture target received invalid surface dimensions");
            return false;
        }

        if (!g_captureTexture)
            glGenTextures(1, &g_captureTexture);
        if (!g_captureFbo)
            glGenFramebuffers(1, &g_captureFbo);

        if (!g_captureTexture || !g_captureFbo)
        {
            LogEglFailureOnce(1u << 1, "could not allocate original-frame texture/FBO");
            return false;
        }

        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, g_captureTexture);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

        if (width != g_captureWidth || height != g_captureHeight)
        {
            // Do not commit dimensions until allocation and FBO validation pass.
            glTexImage2D(
                GL_TEXTURE_2D,
                0,
                GL_RGBA8,
                width,
                height,
                0,
                GL_RGBA,
                GL_UNSIGNED_BYTE,
                nullptr
            );
        }

        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, g_captureFbo);
        glFramebufferTexture2D(
            GL_DRAW_FRAMEBUFFER,
            GL_COLOR_ATTACHMENT0,
            GL_TEXTURE_2D,
            g_captureTexture,
            0
        );
        const GLenum status = glCheckFramebufferStatus(GL_DRAW_FRAMEBUFFER);
        const bool glOk = CheckGlErrors("original-frame target allocation");

        if (status != GL_FRAMEBUFFER_COMPLETE || !glOk)
        {
            logger->Error(
                "[ZyZGfx] original-frame FBO incomplete: status=0x%04X size=%dx%d glOk=%d",
                static_cast<unsigned int>(status),
                width,
                height,
                glOk ? 1 : 0
            );
            return false;
        }

        g_captureWidth = width;
        g_captureHeight = height;
        return true;
    }

    bool CaptureOriginalFrame(int width, int height)
    {
        if (!EnsureCaptureTarget(width, height))
            return false;

        glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
        glReadBuffer(GL_BACK);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, g_captureFbo);
        glBlitFramebuffer(
            0, 0, width, height,
            0, 0, width, height,
            GL_COLOR_BUFFER_BIT,
            GL_NEAREST
        );

        if (!CheckGlErrors("copying EGL back buffer to original-frame texture"))
        {
            LogEglFailureOnce(1u << 2, "original-frame copy failed; post-process skipped");
            return false;
        }
        return true;
    }

    bool RestoreOriginalFrame(int width, int height)
    {
        if (!g_captureFbo || !g_captureTexture)
        {
            LogEglFailureOnce(1u << 3, "cannot restore original frame: backup texture/FBO missing");
            return false;
        }

        glBindFramebuffer(GL_READ_FRAMEBUFFER, g_captureFbo);
        glReadBuffer(GL_COLOR_ATTACHMENT0);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
        glBlitFramebuffer(
            0, 0, width, height,
            0, 0, width, height,
            GL_COLOR_BUFFER_BIT,
            GL_NEAREST
        );

        if (!CheckGlErrors("restoring original frame after failed post-process"))
        {
            LogEglFailureOnce(1u << 4, "original-frame restore blit reported a GL error");
            return false;
        }
        return true;
    }

    bool ProcessFrame(EGLDisplay display, EGLSurface surface)
    {
        const EGLContext currentContext = eglGetCurrentContext();
        if (currentContext == EGL_NO_CONTEXT)
        {
            LogEglFailureOnce(1u << 5, "no current EGL context in eglSwapBuffers hook");
            return false;
        }
        if (eglGetCurrentDisplay() != display ||
            eglGetCurrentSurface(EGL_DRAW) != surface)
        {
            LogEglFailureOnce(1u << 6, "eglSwapBuffers context/display/surface mismatch; frame skipped");
            return false;
        }

        EGLint width = 0;
        EGLint height = 0;
        if (!eglQuerySurface(display, surface, EGL_WIDTH, &width) ||
            !eglQuerySurface(display, surface, EGL_HEIGHT, &height) ||
            width <= 0 || height <= 0)
        {
            LogEglFailureOnce(1u << 7, "eglQuerySurface failed or returned invalid dimensions");
            return false;
        }

        const GLubyte* version = glGetString(GL_VERSION);
        if (!version ||
            std::strstr(reinterpret_cast<const char*>(version), "OpenGL ES 3") == nullptr)
        {
            LogEglFailureOnce(1u << 8, "current context is not OpenGL ES 3; post-process disabled for this frame");
            return false;
        }

        if (g_context != currentContext)
        {
            ResetCaptureHandles();
            g_context = currentContext;
            logger->Info(
                "[ZyZGfx] EGL context selected: GLES=%s surface=%dx%d",
                reinterpret_cast<const char*>(version),
                width,
                height
            );
        }

        DrainPreexistingGlErrors();
        GLStateGuard state;

        if (!CaptureOriginalFrame(width, height))
            return false;

        if (!zyzgfx::PostProcess_IsReady() && !zyzgfx::PostProcess_Init())
        {
            LogEglFailureOnce(1u << 9, "PostProcess_Init failed; original frame restored");
            RestoreOriginalFrame(width, height);
            return false;
        }

        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
        glViewport(0, 0, width, height);
        glDisable(GL_BLEND);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_STENCIL_TEST);
        glDisable(GL_SCISSOR_TEST);
        glDisable(GL_CULL_FACE);
        glDisable(GL_RASTERIZER_DISCARD);
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);

        if (!zyzgfx::PostProcess_Render(
                g_captureTexture,
                width,
                height,
                g_settings))
        {
            LogEglFailureOnce(1u << 10, "PostProcess_Render failed; restoring untouched frame backup");
            RestoreOriginalFrame(width, height);
            return false;
        }

        return true;
    }
}

// Keep the exact AML hook declaration and installation path that worked on
// the user's device. Only the processing performed inside the callback changed.
DECL_HOOK(
    EGLBoolean,
    EglSwapBuffers,
    EGLDisplay display,
    EGLSurface surface
)
{
    if (g_enabled)
        ProcessFrame(display, surface);

    if (!EglSwapBuffers)
        return EGL_FALSE;

    return EglSwapBuffers(display, surface);
}

namespace zyzgfx
{
    bool EglHook_Install(const Config& config)
    {
        g_settings.exposure = config.exposure;
        g_settings.saturation = config.saturation;
        g_settings.contrast = config.contrast;
        g_settings.sharpen = config.sharpen;
        g_settings.bloomEnabled = config.bloomEnabled;
        g_settings.bloomThreshold = config.bloomThreshold;
        g_settings.bloomIntensity = config.bloomIntensity;
        g_enabled = config.enabled;

        if (!aml)
            return false;
        if (g_hookInstalled)
            return true;

        void* eglHandle = aml->GetLibHandle("libEGL.so");
        if (!eglHandle)
        {
            logger->Error("[ZyZGfx] GetLibHandle(libEGL.so) failed");
            return false;
        }

        if (!aml->GetSym(eglHandle, "eglSwapBuffers"))
        {
            logger->Error("[ZyZGfx] eglSwapBuffers symbol lookup failed");
            return false;
        }

        const bool installed = HOOKSYM(EglSwapBuffers, eglHandle, "eglSwapBuffers");
        if (!installed || !EglSwapBuffers)
        {
            g_enabled = false;
            logger->Error("[ZyZGfx] HOOKSYM(eglSwapBuffers) failed");
            return false;
        }

        g_hookInstalled = true;
        logger->Info("[ZyZGfx] eglSwapBuffers hook installed (existing AML path retained)");
        return true;
    }

    void EglHook_Shutdown()
    {
        g_enabled = false;

        if (eglGetCurrentContext() == g_context)
        {
            if (g_captureFbo) glDeleteFramebuffers(1, &g_captureFbo);
            if (g_captureTexture) glDeleteTextures(1, &g_captureTexture);
            PostProcess_Shutdown();
        }
        else
        {
            PostProcess_ForgetContext();
        }

        g_captureFbo = 0;
        g_captureTexture = 0;
        g_captureWidth = 0;
        g_captureHeight = 0;
        g_context = EGL_NO_CONTEXT;
        g_eglLogMask = 0;
        // AML's existing inline hook remains installed; no unhook API is used.
    }
}
