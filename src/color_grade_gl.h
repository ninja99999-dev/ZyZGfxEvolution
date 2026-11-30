#pragma once

#include <GLES3/gl3.h>

namespace zyzgfx
{
    struct ColorGradeSettings
    {
        float exposure   = 0.58f;
        float saturation = 1.03f;
        float contrast   = 1.02f;
    };

    // Call only while a valid GLES 3 context is current.
    bool ColorGrade_Init();

    // Draws sourceTexture into the currently bound DRAW framebuffer.
    // The caller is responsible for saving/restoring GL state.
    bool ColorGrade_Render(
        GLuint sourceTexture,
        int width,
        int height,
        const ColorGradeSettings& settings
    );

    bool ColorGrade_IsReady();

    // Deletes resources in the currently active context.
    void ColorGrade_Shutdown();

    // Invalidates handles without issuing GL calls.
    // Use when the old EGL context has already disappeared.
    void ColorGrade_ForgetContext();
}
