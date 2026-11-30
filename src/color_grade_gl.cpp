#include "color_grade_gl.h"

namespace zyzgfx
{
namespace
{
    GLuint g_program = 0;
    GLuint g_vao = 0;

    GLint g_sceneLocation = -1;
    GLint g_exposureLocation = -1;
    GLint g_saturationLocation = -1;
    GLint g_contrastLocation = -1;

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

    const char* kFragmentShader = R"(
        #version 300 es
        precision highp float;

        uniform sampler2D uScene;
        uniform float uExposure;
        uniform float uSaturation;
        uniform float uContrast;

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
                (x * (a * x + b)) /
                (x * (c * x + d) + e),
                0.0,
                1.0
            );
        }

        void main()
        {
            vec4 source = texture(uScene, vUV);

            vec3 color = max(source.rgb * uExposure, vec3(0.0));

            float luminance = dot(
                color,
                vec3(0.2126, 0.7152, 0.0722)
            );

            color = mix(
                vec3(luminance),
                color,
                uSaturation
            );

            color = (color - 0.5) * uContrast + 0.5;
            color = ACESFilm(max(color, vec3(0.0)));

            FragColor = vec4(color, source.a);
        }
    )";

    GLuint CompileShader(GLenum type, const char* source)
    {
        GLuint shader = glCreateShader(type);
        if (!shader)
            return 0;

        glShaderSource(shader, 1, &source, nullptr);
        glCompileShader(shader);

        GLint compiled = GL_FALSE;
        glGetShaderiv(shader, GL_COMPILE_STATUS, &compiled);

        if (compiled != GL_TRUE)
        {
            glDeleteShader(shader);
            return 0;
        }

        return shader;
    }

    GLuint BuildProgram()
    {
        GLuint vs = CompileShader(GL_VERTEX_SHADER, kVertexShader);
        if (!vs)
            return 0;

        GLuint fs = CompileShader(GL_FRAGMENT_SHADER, kFragmentShader);
        if (!fs)
        {
            glDeleteShader(vs);
            return 0;
        }

        GLuint program = glCreateProgram();

        if (!program)
        {
            glDeleteShader(vs);
            glDeleteShader(fs);
            return 0;
        }

        glAttachShader(program, vs);
        glAttachShader(program, fs);
        glLinkProgram(program);

        glDeleteShader(vs);
        glDeleteShader(fs);

        GLint linked = GL_FALSE;
        glGetProgramiv(program, GL_LINK_STATUS, &linked);

        if (linked != GL_TRUE)
        {
            glDeleteProgram(program);
            return 0;
        }

        return program;
    }
}

bool ColorGrade_Init()
{
    if (g_program && g_vao)
        return true;

    g_program = BuildProgram();
    if (!g_program)
        return false;

    glGenVertexArrays(1, &g_vao);

    if (!g_vao)
    {
        glDeleteProgram(g_program);
        g_program = 0;
        return false;
    }

    g_sceneLocation =
        glGetUniformLocation(g_program, "uScene");

    g_exposureLocation =
        glGetUniformLocation(g_program, "uExposure");

    g_saturationLocation =
        glGetUniformLocation(g_program, "uSaturation");

    g_contrastLocation =
        glGetUniformLocation(g_program, "uContrast");

    if (g_sceneLocation < 0 ||
        g_exposureLocation < 0 ||
        g_saturationLocation < 0 ||
        g_contrastLocation < 0)
    {
        ColorGrade_Shutdown();
        return false;
    }

    return true;
}

bool ColorGrade_Render(
    GLuint sourceTexture,
    int width,
    int height,
    const ColorGradeSettings& settings)
{
    if (!ColorGrade_IsReady() ||
        sourceTexture == 0 ||
        width <= 0 ||
        height <= 0)
    {
        return false;
    }

    glUseProgram(g_program);
    glBindVertexArray(g_vao);

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, sourceTexture);

    glUniform1i(g_sceneLocation, 0);
    glUniform1f(g_exposureLocation, settings.exposure);
    glUniform1f(g_saturationLocation, settings.saturation);
    glUniform1f(g_contrastLocation, settings.contrast);

    glDrawArrays(GL_TRIANGLES, 0, 3);

    // The EGL hook owns the GL state guard and fallback copy.
    return glGetError() == GL_NO_ERROR;
}

bool ColorGrade_IsReady()
{
    return g_program != 0 && g_vao != 0;
}

void ColorGrade_Shutdown()
{
    if (g_vao)
        glDeleteVertexArrays(1, &g_vao);

    if (g_program)
        glDeleteProgram(g_program);

    g_vao = 0;
    g_program = 0;

    g_sceneLocation = -1;
    g_exposureLocation = -1;
    g_saturationLocation = -1;
    g_contrastLocation = -1;
}

void ColorGrade_ForgetContext()
{
    // Do not delete handles here: this is used after the old
    // context is gone, so GL calls would target the wrong context.
    g_vao = 0;
    g_program = 0;

    g_sceneLocation = -1;
    g_exposureLocation = -1;
    g_saturationLocation = -1;
    g_contrastLocation = -1;
}

}
