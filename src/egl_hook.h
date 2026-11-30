#pragma once

#include "config.h"

namespace zyzgfx
{
    bool EglHook_Install(const Config& config);

    // Disables the effect and releases GL resources if the
    // owning EGL context is currently active.
    // This does NOT uninstall AML's inline hook.
    void EglHook_Shutdown();
}
