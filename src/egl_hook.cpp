#include "egl_hook.h"
#include "color_grade_gl.h"

#include <EGL/egl.h>
#include <GLES3/gl3.h>

#include <mod/iaml.h>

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

        GLboolean colorMask[4]{};

        GLboolean blend = GL_FALSE;
        GLboolean depth = GL_FALSE;
        GLboolean stencil = GL_FALSE;
        GLboolean scissor = GL_FALSE;
        GLboolean cull = GL_FALSE;
        GLboolean rasterDiscard = GL_FALSE;

        GLStateGuard()
        {
            glGetIntegerv(
                GL_DRAW_FRAMEBUFFER_BINDING,
                &drawFbo
            );

            glGetIntegerv(
                GL_READ_FRAMEBUFFER_BINDING,
                &readFbo
            );

            glGetIntegerv(GL_VIEWPORT, viewport);
            glGetIntegerv(GL_CURRENT_PROGRAM, &program);
            glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &vao);
            glGetIntegerv(GL_ACTIVE_TEXTURE, &activeTexture);
            glGetIntegerv(GL_READ_BUFFER, &readBuffer);
            glGetBooleanv(GL_COLOR_WRITEMASK, colorMask);

            blend = glIsEnabled(GL_BLEND);
            depth = glIsEnabled(GL_DEPTH_TEST);
            stencil = glIsEnabled(GL_STENCIL_TEST);
            scissor = glIsEnabled(GL_SCISSOR_TEST);
            cull = glIsEnabled(GL_CULL_FACE);
            rasterDiscard = glIsEnabled(GL_RASTERIZER_DISCARD);

            glActiveTexture(GL_TEXTURE0);
            glGetIntegerv(GL_TEXTURE_BINDING_2D, &texture0);
            glGetIntegerv(GL_SAMPLER_BINDING, &sampler0);

            glActiveTexture(GL_TEXTURE1);
            glGetIntegerv(GL_TEXTURE_BINDING_2D, &texture1);
            glGetIntegerv(GL_SAMPLER_BINDING, &sampler1);

            glActiveTexture(activeTexture);
        }

        static void RestoreEnable(GLenum capability, GLboolean enabled)
        {
            if (enabled)
                glEnable(capability);
            else
                glDisable(capability);
        }

        ~GLStateGuard()
        {
            glBindFramebuffer(GL_DRAW_FRAMEBUFFER, drawFbo);
            glBindFramebuffer(GL_READ_FRAMEBUFFER, readFbo);

            glReadBuffer(static_cast<GLenum>(readBuffer));

            glViewport(
                viewport[0],
                viewport[1],
                viewport[2],
                viewport[3]
            );

            glUseProgram(static_cast<GLuint>(program));
            glBindVertexArray(static_cast<GLuint>(vao));

            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(texture0));
            glBindSampler(0, static_cast<GLuint>(sampler0));

            glActiveTexture(GL_TEXTURE1);
            glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(texture1));
            glBindSampler(1, static_cast<GLuint>(sampler1));

            glActiveTexture(static_cast<GLenum>(activeTexture));

            glColorMask(
                colorMask[0],
                colorMask[1],
                colorMask[2],
                colorMask[3]
            );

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
        // The old context may already be destroyed.
        // Do not issue GL deletes against the new context.
        g_captureTexture = 0;
        g_captureFbo = 0;
        g_captureWidth = 0;
        g_captureHeight = 0;

        zyzgfx::PostProcess_ForgetContext();
    }

    bool EnsureCaptureTarget(int width, int height)
    {
        if (width <= 0 || height <= 0)
            return false;

        if (!g_captureTexture)
            glGenTextures(1, &g_captureTexture);

        if (!g_captureFbo)
            glGenFramebuffers(1, &g_captureFbo);

        if (!g_captureTexture || !g_captureFbo)
            return false;

        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, g_captureTexture);

        glTexParameteri(
            GL_TEXTURE_2D,
            GL_TEXTURE_MIN_FILTER,
            GL_LINEAR
        );

        glTexParameteri(
            GL_TEXTURE_2D,
            GL_TEXTURE_MAG_FILTER,
            GL_LINEAR
        );

        glTexParameteri(
            GL_TEXTURE_2D,
            GL_TEXTURE_WRAP_S,
            GL_CLAMP_TO_EDGE
        );

        glTexParameteri(
            GL_TEXTURE_2D,
            GL_TEXTURE_WRAP_T,
            GL_CLAMP_TO_EDGE
        );

        if (width != g_captureWidth || height != g_captureHeight)
        {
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

            g_captureWidth = width;
            g_captureHeight = height;
        }

        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, g_captureFbo);

        glFramebufferTexture2D(
            GL_DRAW_FRAMEBUFFER,
            GL_COLOR_ATTACHMENT0,
            GL_TEXTURE_2D,
            g_captureTexture,
            0
        );

        return glCheckFramebufferStatus(GL_DRAW_FRAMEBUFFER) ==
               GL_FRAMEBUFFER_COMPLETE;
    }

    bool CaptureOriginalFrame(int width, int height)
    {
        if (!EnsureCaptureTarget(width, height))
            return false;

        // Read the completed back buffer.
        glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
        glReadBuffer(GL_BACK);

        // Copy/resolve into our independent single-sample texture FBO.
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, g_captureFbo);

        glBlitFramebuffer(
            0, 0, width, height,
            0, 0, width, height,
            GL_COLOR_BUFFER_BIT,
            GL_NEAREST
        );

        return true;
    }

    bool RestoreOriginalFrame(int width, int height)
    {
        if (!g_captureFbo || !g_captureTexture)
            return false;

        glBindFramebuffer(GL_READ_FRAMEBUFFER, g_captureFbo);
        glReadBuffer(GL_COLOR_ATTACHMENT0);

        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);

        glBlitFramebuffer(
            0, 0, width, height,
            0, 0, width, height,
            GL_COLOR_BUFFER_BIT,
            GL_NEAREST
        );

        return true;
    }

    bool ProcessFrame(EGLDisplay display, EGLSurface surface)
    {
        EGLContext currentContext = eglGetCurrentContext();

        if (currentContext == EGL_NO_CONTEXT)
            return false;

        if (eglGetCurrentDisplay() != display)
            return false;

        if (eglGetCurrentSurface(EGL_DRAW) != surface)
            return false;

        EGLint width = 0;
        EGLint height = 0;

        if (!eglQuerySurface(display, surface, EGL_WIDTH, &width))
            return false;

        if (!eglQuerySurface(display, surface, EGL_HEIGHT, &height))
            return false;

        if (width <= 0 || height <= 0)
            return false;

        const GLubyte* version = glGetString(GL_VERSION);

        if (!version ||
            std::strstr(
                reinterpret_cast<const char*>(version),
                "OpenGL ES 3"
            ) == nullptr)
        {
            return false;
        }

        if (g_context != currentContext)
        {
            ResetCaptureHandles();
            g_context = currentContext;
        }

        GLStateGuard state;

        if (!CaptureOriginalFrame(width, height))
            return false;

        if (!zyzgfx::PostProcess_IsReady() &&
            !zyzgfx::PostProcess_Init())
        {
            return false;
        }

        // Draw the grade into the EGL default framebuffer.
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
        glViewport(0, 0, width, height);

        glDisable(GL_BLEND);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_STENCIL_TEST);
        glDisable(GL_SCISSOR_TEST);
        glDisable(GL_CULL_FACE);
        glDisable(GL_RASTERIZER_DISCARD);

        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);

        const bool rendered = zyzgfx::PostProcess_Render(
            g_captureTexture,
            width,
            height,
            g_settings
        );

        if (!rendered)
        {
            // The backup texture still contains the untouched frame.
            RestoreOriginalFrame(width, height);
            return false;
        }

        return true;
    }
}

// AML hook declaration.
// The original function pointer is EglSwapBuffers.
// AML calls HookOf_EglSwapBuffers after HOOKSYM succeeds.
DECL_HOOK(
    EGLBoolean,
    EglSwapBuffers,
    EGLDisplay display,
    EGLSurface surface
)
{
    if (g_enabled)
    {
        ProcessFrame(display, surface);
    }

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
            return false;

        // Check the symbol before invoking HOOKSYM.
        if (!aml->GetSym(eglHandle, "eglSwapBuffers"))
            return false;

        const bool installed =
            HOOKSYM(EglSwapBuffers, eglHandle, "eglSwapBuffers");

        if (!installed || !EglSwapBuffers)
        {
            g_enabled = false;
            return false;
        }

        g_hookInstalled = true;
        return true;
    }

    void EglHook_Shutdown()
    {
        g_enabled = false;

        if (eglGetCurrentContext() == g_context)
        {
            if (g_captureFbo)
                glDeleteFramebuffers(1, &g_captureFbo);

            if (g_captureTexture)
                glDeleteTextures(1, &g_captureTexture);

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

        // Important:
        // AML's documented Hook() API does not provide a matching
        // unhook call here. The inline hook remains installed.
    }
}
