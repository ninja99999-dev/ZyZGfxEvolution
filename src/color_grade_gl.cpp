#include "color_grade_gl.h"

#include <mod/logger.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace zyzgfx
{
namespace
{
    GLuint g_extractProgram = 0;
    GLuint g_blurProgram = 0;
    GLuint g_finalProgram = 0;
    GLuint g_vao = 0;

    GLuint g_bloomTexture = 0;
    GLuint g_blurTexture = 0;
    GLuint g_bloomFbo = 0;
    GLuint g_blurFbo = 0;
    int g_halfW = 0;
    int g_halfH = 0;

    bool g_initFailureLogged = false;
    bool g_successLogged = false;
    unsigned int g_renderFailureMask = 0;
    unsigned int g_shaderFailureMask = 0;
    unsigned int g_targetFailureMask = 0;

    const char* kVertexShader = R"(
        #version 300 es
        precision highp float;
        out vec2 vUV;
        void main()
        {
            vec2 p = vec2(
                float((gl_VertexID << 1) & 2),
                float(gl_VertexID & 2)
            );
            vUV = p;
            gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);
        }
    )";

    const char* kExtractShader = R"(
        #version 300 es
        precision highp float;
        uniform sampler2D uScene;
        uniform float uThreshold;
        in vec2 vUV;
        out vec4 FragColor;
        void main()
        {
            vec3 c = texture(uScene, vUV).rgb;
            float peak = max(max(c.r, c.g), c.b);
            float contribution = max(peak - uThreshold, 0.0) / max(peak, 0.0001);
            FragColor = vec4(c * contribution, 1.0);
        }
    )";

    const char* kBlurShader = R"(
        #version 300 es
        precision highp float;
        uniform sampler2D uImage;
        uniform vec2 uTexel;
        uniform vec2 uDirection;
        in vec2 vUV;
        out vec4 FragColor;
        void main()
        {
            vec3 c = texture(uImage, vUV).rgb * 0.227027;
            c += texture(uImage, vUV + uDirection * uTexel * 1.384615).rgb * 0.316216;
            c += texture(uImage, vUV - uDirection * uTexel * 1.384615).rgb * 0.316216;
            c += texture(uImage, vUV + uDirection * uTexel * 3.230769).rgb * 0.070270;
            c += texture(uImage, vUV - uDirection * uTexel * 3.230769).rgb * 0.070270;
            FragColor = vec4(c, 1.0);
        }
    )";

    const char* kFinalShader = R"(
        #version 300 es
        precision highp float;
        uniform sampler2D uScene;
        uniform sampler2D uBloom;
        uniform vec2 uTexel;
        uniform float uExposure;
        uniform float uSaturation;
        uniform float uContrast;
        uniform float uBloomIntensity;
        uniform float uSharpen;
        in vec2 vUV;
        out vec4 FragColor;

        vec3 ACESFilm(vec3 x)
        {
            const float a = 2.51;
            const float b = 0.03;
            const float c = 2.43;
            const float d = 0.59;
            const float e = 0.14;
            return clamp(
                (x * (a * x + b)) / (x * (c * x + d) + e),
                0.0,
                1.0
            );
        }

        vec3 combinedAt(vec2 uv)
        {
            vec2 q = clamp(uv, vec2(0.0), vec2(1.0));
            return texture(uScene, q).rgb +
                   texture(uBloom, q).rgb * uBloomIntensity;
        }

        void main()
        {
            vec4 source = texture(uScene, vUV);
            vec3 center = combinedAt(vUV);
            vec3 north = combinedAt(vUV + vec2(0.0, uTexel.y));
            vec3 south = combinedAt(vUV - vec2(0.0, uTexel.y));
            vec3 east  = combinedAt(vUV + vec2(uTexel.x, 0.0));
            vec3 west  = combinedAt(vUV - vec2(uTexel.x, 0.0));

            vec3 color = max(
                center + uSharpen * (4.0 * center - north - south - east - west),
                vec3(0.0)
            );

            color *= uExposure;
            float luminance = dot(color, vec3(0.2126, 0.7152, 0.0722));
            color = mix(vec3(luminance), color, uSaturation);
            color = (color - 0.5) * uContrast + 0.5;
            color = ACESFilm(max(color, vec3(0.0)));
            FragColor = vec4(color, source.a);
        }
    )";

    void LogOnce(unsigned int bit, const char* message)
    {
        if ((g_renderFailureMask & bit) == 0)
        {
            g_renderFailureMask |= bit;
            logger->Error("[PostProcess] %s", message);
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
                "[PostProcess] GL error 0x%04X after %s",
                static_cast<unsigned int>(error),
                stage
            );
            ok = false;
            ++count;
        }
        if (count == 16)
            logger->Error("[PostProcess] too many GL errors; stopped draining after %d", count);
        return ok;
    }

    GLuint CompileShader(GLenum type, const char* source, const char* label)
    {
        const GLuint shader = glCreateShader(type);
        if (!shader)
        {
            logger->Error("[PostProcess] glCreateShader failed for %s", label);
            return 0;
        }

        glShaderSource(shader, 1, &source, nullptr);
        glCompileShader(shader);

        GLint compiled = GL_FALSE;
        glGetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
        if (compiled != GL_TRUE)
        {
            GLint logLength = 0;
            glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &logLength);
            std::vector<GLchar> log(static_cast<std::size_t>(std::max(logLength, 1)), '\0');
            GLsizei written = 0;
            glGetShaderInfoLog(shader, static_cast<GLsizei>(log.size()), &written, log.data());
            const unsigned int bit =
                (std::strcmp(label, "bloom-extract") == 0) ? (1u << 0) :
                (std::strcmp(label, "bloom-blur") == 0) ? (1u << 1) :
                (1u << 2);
            if ((g_shaderFailureMask & bit) == 0)
            {
                g_shaderFailureMask |= bit;
                logger->Error(
                    "[PostProcess] %s shader compile failed: %s",
                    label,
                    log.data()
                );
            }
            glDeleteShader(shader);
            return 0;
        }

        logger->Info("[PostProcess] %s shader compiled", label);
        return shader;
    }

    GLuint BuildProgram(const char* fragmentSource, const char* label)
    {
        const GLuint vertex = CompileShader(GL_VERTEX_SHADER, kVertexShader, "fullscreen-vertex");
        if (!vertex)
            return 0;

        const GLuint fragment = CompileShader(GL_FRAGMENT_SHADER, fragmentSource, label);
        if (!fragment)
        {
            glDeleteShader(vertex);
            return 0;
        }

        const GLuint program = glCreateProgram();
        if (!program)
        {
            logger->Error("[PostProcess] glCreateProgram failed for %s", label);
            glDeleteShader(vertex);
            glDeleteShader(fragment);
            return 0;
        }

        glAttachShader(program, vertex);
        glAttachShader(program, fragment);
        glLinkProgram(program);
        glDeleteShader(vertex);
        glDeleteShader(fragment);

        GLint linked = GL_FALSE;
        glGetProgramiv(program, GL_LINK_STATUS, &linked);
        if (linked != GL_TRUE)
        {
            GLint logLength = 0;
            glGetProgramiv(program, GL_INFO_LOG_LENGTH, &logLength);
            std::vector<GLchar> log(static_cast<std::size_t>(std::max(logLength, 1)), '\0');
            GLsizei written = 0;
            glGetProgramInfoLog(program, static_cast<GLsizei>(log.size()), &written, log.data());
            const unsigned int bit =
                (std::strcmp(label, "bloom-extract") == 0) ? (1u << 3) :
                (std::strcmp(label, "bloom-blur") == 0) ? (1u << 4) :
                (1u << 5);
            if ((g_shaderFailureMask & bit) == 0)
            {
                g_shaderFailureMask |= bit;
                logger->Error(
                    "[PostProcess] %s program link failed: %s",
                    label,
                    log.data()
                );
            }
            glDeleteProgram(program);
            return 0;
        }

        logger->Info("[PostProcess] %s program linked", label);
        return program;
    }

    bool RequireUniform(GLuint program, const char* name, const char* pass)
    {
        if (glGetUniformLocation(program, name) >= 0)
            return true;
        logger->Error(
            "[PostProcess] required uniform '%s' missing in %s program",
            name,
            pass
        );
        return false;
    }

    bool ValidateUniforms()
    {
        bool ok = true;
        ok = RequireUniform(g_extractProgram, "uScene", "extract") && ok;
        ok = RequireUniform(g_extractProgram, "uThreshold", "extract") && ok;
        ok = RequireUniform(g_blurProgram, "uImage", "blur") && ok;
        ok = RequireUniform(g_blurProgram, "uTexel", "blur") && ok;
        ok = RequireUniform(g_blurProgram, "uDirection", "blur") && ok;

        ok = RequireUniform(g_finalProgram, "uScene", "final") && ok;
        ok = RequireUniform(g_finalProgram, "uBloom", "final") && ok;
        ok = RequireUniform(g_finalProgram, "uTexel", "final") && ok;
        ok = RequireUniform(g_finalProgram, "uExposure", "final") && ok;
        ok = RequireUniform(g_finalProgram, "uSaturation", "final") && ok;
        ok = RequireUniform(g_finalProgram, "uContrast", "final") && ok;
        ok = RequireUniform(g_finalProgram, "uBloomIntensity", "final") && ok;
        ok = RequireUniform(g_finalProgram, "uSharpen", "final") && ok;
        return ok;
    }

    bool CreateTarget(
        GLuint* outTexture,
        GLuint* outFbo,
        int width,
        int height,
        const char* label
    )
    {
        *outTexture = 0;
        *outFbo = 0;

        glGenTextures(1, outTexture);
        glGenFramebuffers(1, outFbo);
        if (!*outTexture || !*outFbo)
        {
            logger->Error(
                "[PostProcess] %s target allocation failed (texture=%u fbo=%u)",
                label,
                *outTexture,
                *outFbo
            );
            if (*outTexture) glDeleteTextures(1, outTexture);
            if (*outFbo) glDeleteFramebuffers(1, outFbo);
            *outTexture = 0;
            *outFbo = 0;
            return false;
        }

        glBindTexture(GL_TEXTURE_2D, *outTexture);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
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

        glBindFramebuffer(GL_FRAMEBUFFER, *outFbo);
        glFramebufferTexture2D(
            GL_FRAMEBUFFER,
            GL_COLOR_ATTACHMENT0,
            GL_TEXTURE_2D,
            *outTexture,
            0
        );
        const GLenum drawBuffer = GL_COLOR_ATTACHMENT0;
        glDrawBuffers(1, &drawBuffer);

        const GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
        const bool glOk = CheckGlErrors(label);
        if (status != GL_FRAMEBUFFER_COMPLETE || !glOk)
        {
            const unsigned int bit =
                (std::strcmp(label, "bloom") == 0) ? (1u << 0) : (1u << 1);
            if ((g_targetFailureMask & bit) == 0)
            {
                g_targetFailureMask |= bit;
                logger->Error(
                    "[PostProcess] %s FBO incomplete: status=0x%04X size=%dx%d glOk=%d",
                    label,
                    static_cast<unsigned int>(status),
                    width,
                    height,
                    glOk ? 1 : 0
                );
            }
            glDeleteTextures(1, outTexture);
            glDeleteFramebuffers(1, outFbo);
            *outTexture = 0;
            *outFbo = 0;
            return false;
        }

        logger->Info(
            "[PostProcess] %s FBO ready: %dx%d texture=%u fbo=%u",
            label,
            width,
            height,
            *outTexture,
            *outFbo
        );
        return true;
    }

    bool EnsureBloomTargets(int width, int height)
    {
        const int halfWidth = (width + 1) / 2;
        const int halfHeight = (height + 1) / 2;

        if (halfWidth == g_halfW && halfHeight == g_halfH &&
            g_bloomTexture && g_blurTexture && g_bloomFbo && g_blurFbo)
            return true;

        GLint maxTextureSize = 0;
        glGetIntegerv(GL_MAX_TEXTURE_SIZE, &maxTextureSize);
        if (halfWidth <= 0 || halfHeight <= 0 ||
            halfWidth > maxTextureSize || halfHeight > maxTextureSize)
        {
            logger->Error(
                "[PostProcess] invalid bloom target size %dx%d (GL_MAX_TEXTURE_SIZE=%d)",
                halfWidth,
                halfHeight,
                maxTextureSize
            );
            return false;
        }

        GLuint newBloomTexture = 0;
        GLuint newBloomFbo = 0;
        GLuint newBlurTexture = 0;
        GLuint newBlurFbo = 0;

        if (!CreateTarget(&newBloomTexture, &newBloomFbo, halfWidth, halfHeight, "bloom"))
            return false;

        if (!CreateTarget(&newBlurTexture, &newBlurFbo, halfWidth, halfHeight, "blur"))
        {
            glDeleteTextures(1, &newBloomTexture);
            glDeleteFramebuffers(1, &newBloomFbo);
            return false;
        }

        if (g_bloomTexture) glDeleteTextures(1, &g_bloomTexture);
        if (g_blurTexture) glDeleteTextures(1, &g_blurTexture);
        if (g_bloomFbo) glDeleteFramebuffers(1, &g_bloomFbo);
        if (g_blurFbo) glDeleteFramebuffers(1, &g_blurFbo);

        g_bloomTexture = newBloomTexture;
        g_bloomFbo = newBloomFbo;
        g_blurTexture = newBlurTexture;
        g_blurFbo = newBlurFbo;
        g_halfW = halfWidth;
        g_halfH = halfHeight;

        return true;
    }

    void BindTextureAndUniform(GLuint program, const char* name, GLuint texture, GLint unit)
    {
        glActiveTexture(static_cast<GLenum>(GL_TEXTURE0 + unit));
        glBindTexture(GL_TEXTURE_2D, texture);
        glUniform1i(glGetUniformLocation(program, name), unit);
    }

    void BindFloat(GLuint program, const char* name, float value)
    {
        glUniform1f(glGetUniformLocation(program, name), value);
    }

    bool DrawPass(GLuint program, const char* passName)
    {
        glUseProgram(program);
        glBindVertexArray(g_vao);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        return CheckGlErrors(passName);
    }
}

bool PostProcess_Init()
{
    if (PostProcess_IsReady())
        return true;

    // Remove any partial resources left by an interrupted initialization.
    PostProcess_ForgetContext();

    g_extractProgram = BuildProgram(kExtractShader, "bloom-extract");
    if (!g_extractProgram)
        goto failed;

    g_blurProgram = BuildProgram(kBlurShader, "bloom-blur");
    if (!g_blurProgram)
        goto failed;

    g_finalProgram = BuildProgram(kFinalShader, "final-aces-bloom-sharpen");
    if (!g_finalProgram)
        goto failed;

    glGenVertexArrays(1, &g_vao);
    if (!g_vao)
    {
        logger->Error("[PostProcess] glGenVertexArrays returned 0");
        goto failed;
    }

    if (!ValidateUniforms() || !CheckGlErrors("PostProcess_Init"))
        goto failed;

    g_initFailureLogged = false;
    g_renderFailureMask = 0;
    g_shaderFailureMask = 0;
    g_targetFailureMask = 0;
    logger->Info("[PostProcess] initialization successful; all 3 programs + VAO ready");
    return true;

failed:
    if (!g_initFailureLogged)
    {
        logger->Error("[PostProcess] initialization failed; original frame will be kept");
        g_initFailureLogged = true;
    }
    PostProcess_Shutdown();
    return false;
}

bool PostProcess_IsReady()
{
    return g_extractProgram != 0 && g_blurProgram != 0 &&
           g_finalProgram != 0 && g_vao != 0;
}

bool PostProcess_Render(
    GLuint sceneTexture,
    int width,
    int height,
    const PostProcessSettings& settings
)
{
    if (!PostProcess_IsReady())
    {
        LogOnce(1u << 0, "render called while shader pipeline is not ready");
        return false;
    }

    if (!sceneTexture || width <= 0 || height <= 0)
    {
        LogOnce(1u << 1, "invalid scene texture or surface dimensions");
        return false;
    }

    if (!EnsureBloomTargets(width, height))
    {
        LogOnce(1u << 2, "could not create complete half-resolution Bloom targets");
        return false;
    }

    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_STENCIL_TEST);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_RASTERIZER_DISCARD);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);

    const int halfWidth = g_halfW;
    const int halfHeight = g_halfH;
    glViewport(0, 0, halfWidth, halfHeight);

    if (settings.bloomEnabled)
    {
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, g_bloomFbo);
        glUseProgram(g_extractProgram);
        glBindVertexArray(g_vao);
        BindTextureAndUniform(g_extractProgram, "uScene", sceneTexture, 0);
        BindFloat(g_extractProgram, "uThreshold", settings.bloomThreshold);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        if (!CheckGlErrors("Bloom extraction"))
            return false;

        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, g_blurFbo);
        glUseProgram(g_blurProgram);
        glBindVertexArray(g_vao);
        BindTextureAndUniform(g_blurProgram, "uImage", g_bloomTexture, 0);
        glUniform2f(glGetUniformLocation(g_blurProgram, "uTexel"),
                    1.0f / halfWidth, 1.0f / halfHeight);
        glUniform2f(glGetUniformLocation(g_blurProgram, "uDirection"), 1.0f, 0.0f);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        if (!CheckGlErrors("Bloom horizontal blur"))
            return false;

        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, g_bloomFbo);
        glUseProgram(g_blurProgram);
        glBindVertexArray(g_vao);
        BindTextureAndUniform(g_blurProgram, "uImage", g_blurTexture, 0);
        glUniform2f(glGetUniformLocation(g_blurProgram, "uTexel"),
                    1.0f / halfWidth, 1.0f / halfHeight);
        glUniform2f(glGetUniformLocation(g_blurProgram, "uDirection"), 0.0f, 1.0f);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        if (!CheckGlErrors("Bloom vertical blur"))
            return false;
    }

    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
    glViewport(0, 0, width, height);
    glUseProgram(g_finalProgram);
    glBindVertexArray(g_vao);

    BindTextureAndUniform(g_finalProgram, "uScene", sceneTexture, 0);
    // Always bind a complete texture even if Bloom is disabled. This avoids
    // sampling texture 0 and relying on a zero multiplier to mask undefined data.
    BindTextureAndUniform(
        g_finalProgram,
        "uBloom",
        settings.bloomEnabled ? g_bloomTexture : sceneTexture,
        1
    );

    glUniform2f(glGetUniformLocation(g_finalProgram, "uTexel"),
                1.0f / width, 1.0f / height);
    BindFloat(g_finalProgram, "uExposure", settings.exposure);
    BindFloat(g_finalProgram, "uSaturation", settings.saturation);
    BindFloat(g_finalProgram, "uContrast", settings.contrast);
    BindFloat(g_finalProgram, "uBloomIntensity",
              settings.bloomEnabled ? settings.bloomIntensity : 0.0f);
    BindFloat(g_finalProgram, "uSharpen", settings.sharpen);

    glDrawArrays(GL_TRIANGLES, 0, 3);
    if (!CheckGlErrors("Final ACES + Bloom composite + Sharpen"))
        return false;

    if (!g_successLogged)
    {
        logger->Info(
            "[PostProcess] first final frame rendered: %dx%d exposure=%.3f saturation=%.3f contrast=%.3f bloom=%d threshold=%.3f intensity=%.3f sharpen=%.3f",
            width,
            height,
            settings.exposure,
            settings.saturation,
            settings.contrast,
            settings.bloomEnabled ? 1 : 0,
            settings.bloomThreshold,
            settings.bloomIntensity,
            settings.sharpen
        );
        g_successLogged = true;
    }

    return true;
}

void PostProcess_Shutdown()
{
    if (g_bloomTexture) glDeleteTextures(1, &g_bloomTexture);
    if (g_blurTexture) glDeleteTextures(1, &g_blurTexture);
    if (g_bloomFbo) glDeleteFramebuffers(1, &g_bloomFbo);
    if (g_blurFbo) glDeleteFramebuffers(1, &g_blurFbo);
    if (g_vao) glDeleteVertexArrays(1, &g_vao);
    if (g_extractProgram) glDeleteProgram(g_extractProgram);
    if (g_blurProgram) glDeleteProgram(g_blurProgram);
    if (g_finalProgram) glDeleteProgram(g_finalProgram);
    PostProcess_ForgetContext();
}

void PostProcess_ForgetContext()
{
    g_extractProgram = 0;
    g_blurProgram = 0;
    g_finalProgram = 0;
    g_vao = 0;
    g_bloomTexture = 0;
    g_blurTexture = 0;
    g_bloomFbo = 0;
    g_blurFbo = 0;
    g_halfW = 0;
    g_halfH = 0;
    g_successLogged = false;
}
}
