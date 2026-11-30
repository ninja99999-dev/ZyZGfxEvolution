#pragma once

#include <GLES3/gl3.h>

namespace zyzgfx
{
    struct PostProcessSettings
    {
        float exposure = 0.58f;
        float saturation = 1.03f;
        float contrast = 1.02f;
        float bloomThreshold = 0.65f;
        float bloomIntensity = 0.07f;
        float sharpen = 0.08f;
        bool bloomEnabled = true;
    };

    // Call only with the game's GLES 3 context current.
    bool PostProcess_Init();
    bool PostProcess_IsReady();

    // Reads sceneTexture and writes the final result to the currently bound
    // draw framebuffer. On a reported failure the caller must restore its
    // original-frame backup.
    bool PostProcess_Render(
        GLuint sceneTexture,
        int width,
        int height,
        const PostProcessSettings& settings
    );

    void PostProcess_Shutdown();
    void PostProcess_ForgetContext();
}
