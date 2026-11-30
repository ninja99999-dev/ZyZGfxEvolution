#include <jni.h>

#include <mod/amlmod.h>
#include <mod/iaml.h>
#include <mod/logger.h>

#include <aml-psdk/game_sa/plugin.h>

#include <string>

#include "config.h"
#include "egl_hook.h"

#if !defined(__aarch64__)
#error "ZyZGfx Evolution Stage 1 requires ARM64."
#endif

MYMOD(
    net.zyzgfx.evolution,
    ZyZGfx Evolution,
    0.2,
    ZyZGfx
)

NEEDGAME(com.rockstargames.gtasa)

namespace
{
    zyzgfx::Config g_config;

    void LoadZyZGfxConfig()
    {
        const char* configRoot = aml->GetConfigPath();

        if (!configRoot || !configRoot[0])
        {
            logger->Error(
                "AML config path unavailable; using built-in defaults."
            );
            return;
        }

        std::string path(configRoot);

        if (path.back() != '/')
            path += '/';

        path += "zyzgfx.ini";

        bool loaded = false;

        g_config = zyzgfx::LoadConfigFromFile(
            path,
            &loaded
        );

        if (loaded)
        {
            logger->Info(
                "Config loaded: %s",
                path.c_str()
            );
        }
        else
        {
            logger->Info(
                "Config not found; built-in defaults will be used."
            );
        }

        logger->Info(
            "Enabled=%d Exposure=%.3f Saturation=%.3f Contrast=%.3f",
            g_config.enabled,
            g_config.exposure,
            g_config.saturation,
            g_config.contrast
        );
    }
}

ON_MOD_LOAD()
{
    logger->SetTag("ZyZGfx");

    logger->Info("ZyZGfx Evolution Stage 1 starting.");

    if (!aml)
    {
        logger->Error("AML interface is unavailable.");
        return;
    }

    const uintptr_t gameLibrary =
        aml->GetLib("libGTASA.so");

    if (!gameLibrary)
    {
        logger->Error("libGTASA.so is not loaded.");
        return;
    }

    LoadZyZGfxConfig();

    if (!g_config.enabled)
    {
        logger->Info("ZyZGfx is disabled in config.");
        return;
    }

    if (!zyzgfx::EglHook_Install(g_config))
    {
        logger->Error(
            "Could not install eglSwapBuffers hook. "
            "Original game rendering remains active."
        );
        return;
    }

    logger->Info(
        "Stage 1 initialized. Waiting for the first GLES frame."
    );
}
