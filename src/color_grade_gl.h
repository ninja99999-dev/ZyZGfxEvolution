#pragma once
#include <GLES3/gl3.h>

namespace zyzgfx {
struct PostProcessSettings {
    float exposure = 0.58f;
    float saturation = 1.03f;
    float contrast = 1.02f;
    float bloomThreshold = 0.65f;
    float bloomIntensity = 0.07f;
    float sharpen = 0.08f;
    bool bloomEnabled = true;
};
bool PostProcess_Init();
bool PostProcess_IsReady();
bool PostProcess_Render(GLuint sceneTexture, int width, int height,
                        const PostProcessSettings& settings);
void PostProcess_Shutdown();
void PostProcess_ForgetContext();
}
