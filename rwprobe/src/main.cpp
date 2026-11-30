#include <mod/amlmod.h>
#include <android/log.h>

#include "rw_camera_probe.h"

#define ZYZ_TAG "ZyZGfx"

#define ZYZ_LOGI(...) \
    __android_log_print(ANDROID_LOG_INFO, ZYZ_TAG, __VA_ARGS__)

#define ZYZ_LOGE(...) \
    __android_log_print(ANDROID_LOG_ERROR, ZYZ_TAG, __VA_ARGS__)

MYMOD(net.zyzgfx.rwprobe, ZyZGfx RW Probe, 0.2, ZyZGfx)

ON_MOD_LOAD()
{
    ZYZ_LOGI("ZyZGfx RW Probe loading");

    if (!aml)
    {
        ZYZ_LOGE("AML interface unavailable");
        return;
    }

    const uintptr_t gameBase = aml->GetLib("libGTASA.so");

    if (!gameBase)
    {
        ZYZ_LOGE("libGTASA.so not loaded");
        return;
    }

    const bool installed =
        zyzgfx::RwCameraProbe_Install(gameBase);

    ZYZ_LOGI(
        "ZyZGfx RW Probe installation finished: %s",
        installed ? "at least one hook installed" : "no hook installed"
    );
}
