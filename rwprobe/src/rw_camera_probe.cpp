#include "rw_camera_probe.h"

#include <mod/amlmod.h>

#include <aml-psdk/game_sa/plugin.h>
#include <aml-psdk/renderware/RwCamera.h>
#include <aml-psdk/renderware/RwRaster.h>

#include <android/log.h>

#include <atomic>
#include <chrono>
#include <cstdint>

#define ZYZ_TAG "ZyZGfx-RW"

#define ZYZ_LOGI(...) \
    __android_log_print(ANDROID_LOG_INFO, ZYZ_TAG, __VA_ARGS__)

#define ZYZ_LOGW(...) \
    __android_log_print(ANDROID_LOG_WARN, ZYZ_TAG, __VA_ARGS__)

#define ZYZ_LOGE(...) \
    __android_log_print(ANDROID_LOG_ERROR, ZYZ_TAG, __VA_ARGS__)

namespace zyzgfx
{
namespace
{
    using CameraBeginFn = RwCamera* (*)(RwCamera*);
    using CameraEndFn = RwCamera* (*)(RwCamera*);
    using CameraShowFn = RwCamera* (*)(RwCamera*, void*, RwUInt32);

    CameraBeginFn g_originalBegin = nullptr;
    CameraEndFn   g_originalEnd = nullptr;
    CameraShowFn  g_originalShow = nullptr;

    std::atomic<uint64_t> g_beginCount{0};
    std::atomic<uint64_t> g_endCount{0};
    std::atomic<uint64_t> g_showCount{0};

    struct CameraTiming
    {
        RwCamera* camera = nullptr;
        uint64_t beginNs = 0;
    };

    // RenderWare camera calls are normally performed on the render thread.
    // Thread-local storage avoids locks and heap allocations inside hooks.
    thread_local CameraTiming g_cameraTimings[8];

    uint64_t NowNs()
    {
        using namespace std::chrono;

        return static_cast<uint64_t>(
            duration_cast<nanoseconds>(
                steady_clock::now().time_since_epoch()
            ).count()
        );
    }

    CameraTiming* FindTiming(RwCamera* camera, bool create)
    {
        if (!camera)
            return nullptr;

        CameraTiming* empty = nullptr;

        for (auto& slot : g_cameraTimings)
        {
            if (slot.camera == camera)
                return &slot;

            if (!slot.camera && !empty)
                empty = &slot;
        }

        if (create && empty)
        {
            empty->camera = camera;
            empty->beginNs = 0;
            return empty;
        }

        return nullptr;
    }

    void BeginTiming(RwCamera* camera)
    {
        CameraTiming* slot = FindTiming(camera, true);

        if (slot)
            slot->beginNs = NowNs();
    }

    uint64_t EndTiming(RwCamera* camera)
    {
        CameraTiming* slot = FindTiming(camera, false);

        if (!slot || slot->beginNs == 0)
            return 0;

        const uint64_t now = NowNs();
        const uint64_t elapsed = now - slot->beginNs;

        slot->beginNs = 0;
        slot->camera = nullptr;

        return elapsed;
    }

    void LogRaster(const char* label, const RwRaster* raster)
    {
        if (!raster)
        {
            ZYZ_LOGI("%s: NULL", label);
            return;
        }

        ZYZ_LOGI(
            "%s: ptr=%p size=%dx%d depth=%d stride=%d "
            "type=%u format=%u flags=%u",
            label,
            static_cast<const void*>(raster),
            raster->width,
            raster->height,
            raster->depth,
            raster->stride,
            static_cast<unsigned>(raster->cType),
            static_cast<unsigned>(raster->cFormat),
            static_cast<unsigned>(raster->cFlags)
        );
    }

    void LogCamera(RwCamera* camera)
    {
        if (!camera)
        {
            ZYZ_LOGW("Camera pointer is NULL");
            return;
        }

        ZYZ_LOGI(
            "Camera=%p projection=%d near=%.4f far=%.4f "
            "zScale=%.4f zShift=%.4f sizeof(RwCamera)=%zu",
            static_cast<void*>(camera),
            static_cast<int>(camera->projectionType),
            camera->nearPlane,
            camera->farPlane,
            camera->zScale,
            camera->zShift,
            sizeof(RwCamera)
        );

        LogRaster("FrameBuffer", camera->frameBuffer);
        LogRaster("ZBuffer", camera->zBuffer);
    }

    void LogCounters()
    {
        const uint64_t begin =
            g_beginCount.load(std::memory_order_relaxed);

        const uint64_t end =
            g_endCount.load(std::memory_order_relaxed);

        const uint64_t show =
            g_showCount.load(std::memory_order_relaxed);

        ZYZ_LOGI(
            "Camera counters: Begin=%llu End=%llu ShowRaster=%llu",
            static_cast<unsigned long long>(begin),
            static_cast<unsigned long long>(end),
            static_cast<unsigned long long>(show)
        );
    }

    // ---------------------------------------------------------
    // RwCameraBeginUpdate
    // ---------------------------------------------------------

    RwCamera* HookCameraBegin(RwCamera* camera)
    {
        if (!g_originalBegin)
            return camera;

        RwCamera* result = g_originalBegin(camera);

        if (result)
        {
            BeginTiming(result);

            const uint64_t count =
                g_beginCount.fetch_add(1, std::memory_order_relaxed) + 1;

            if (count == 1 || (count % 120) == 0)
            {
                ZYZ_LOGI(
                    "RwCameraBeginUpdate #%llu camera=%p",
                    static_cast<unsigned long long>(count),
                    static_cast<void*>(result)
                );
            }
        }

        return result;
    }

    // ---------------------------------------------------------
    // RwCameraEndUpdate
    // ---------------------------------------------------------

    RwCamera* HookCameraEnd(RwCamera* camera)
    {
        const uint64_t elapsedNs = EndTiming(camera);

        RwCamera* result = camera;

        if (g_originalEnd)
            result = g_originalEnd(camera);

        const uint64_t count =
            g_endCount.fetch_add(1, std::memory_order_relaxed) + 1;

        if (count == 1 || (count % 120) == 0)
        {
            ZYZ_LOGI(
                "RwCameraEndUpdate #%llu camera=%p duration=%.3f ms",
                static_cast<unsigned long long>(count),
                static_cast<void*>(camera),
                static_cast<double>(elapsedNs) / 1000000.0
            );

            LogCamera(camera);
            LogCounters();
        }

        return result;
    }

    // ---------------------------------------------------------
    // RwCameraShowRaster
    // ---------------------------------------------------------

    RwCamera* HookCameraShow(
        RwCamera* camera,
        void* device,
        RwUInt32 flags)
    {
        const uint64_t startNs = NowNs();

        // Read-only metadata inspection. No Raster locking or modification.
        const uint64_t count =
            g_showCount.fetch_add(1, std::memory_order_relaxed) + 1;

        if (count == 1 || (count % 120) == 0)
        {
            ZYZ_LOGI(
                "RwCameraShowRaster #%llu camera=%p flags=%u",
                static_cast<unsigned long long>(count),
                static_cast<void*>(camera),
                static_cast<unsigned>(flags)
            );

            LogCamera(camera);
        }

        RwCamera* result = camera;

        if (g_originalShow)
            result = g_originalShow(camera, device, flags);

        const uint64_t elapsedNs = NowNs() - startNs;

        if (count == 1 || (count % 120) == 0)
        {
            ZYZ_LOGI(
                "RwCameraShowRaster duration=%.3f ms",
                static_cast<double>(elapsedNs) / 1000000.0
            );
        }

        return result;
    }

    bool InstallSymbolHook(
        void* gameHandle,
        const char* symbol,
        void* replacement,
        void** original)
    {
        if (!gameHandle || !symbol || !replacement || !original)
            return false;

        const uintptr_t address = aml->GetSym(gameHandle, symbol);

        if (!address)
        {
            ZYZ_LOGW("Symbol not found: %s", symbol);
            return false;
        }

        const bool installed = aml->Hook(
            reinterpret_cast<void*>(address),
            replacement,
            original
        );

        if (installed)
        {
            ZYZ_LOGI(
                "Hook installed: %s at %p",
                symbol,
                reinterpret_cast<void*>(address)
            );
        }
        else
        {
            ZYZ_LOGE("Hook installation failed: %s", symbol);
        }

        return installed;
    }
}

bool RwCameraProbe_Install(uintptr_t gameBase)
{
    if (!aml)
    {
        ZYZ_LOGE("AML interface is NULL");
        return false;
    }

    if (!gameBase)
    {
        ZYZ_LOGE("libGTASA.so base address is NULL");
        return false;
    }

    void* gameHandle = aml->GetLibHandle(gameBase);

    if (!gameHandle)
    {
        ZYZ_LOGE("Cannot obtain libGTASA.so handle");
        return false;
    }

    ZYZ_LOGI("======================================");
    ZYZ_LOGI("ZyZGfx RenderWare Camera Probe");
    ZYZ_LOGI("Game base=%p", reinterpret_cast<void*>(gameBase));
    ZYZ_LOGI("sizeof(RwCamera)=%zu", sizeof(RwCamera));
    ZYZ_LOGI("======================================");

    bool beginOK = InstallSymbolHook(
        gameHandle,
        "_Z19RwCameraBeginUpdateP8RwCamera",
        reinterpret_cast<void*>(&HookCameraBegin),
        reinterpret_cast<void**>(&g_originalBegin)
    );

    bool endOK = InstallSymbolHook(
        gameHandle,
        "_Z17RwCameraEndUpdateP8RwCamera",
        reinterpret_cast<void*>(&HookCameraEnd),
        reinterpret_cast<void**>(&g_originalEnd)
    );

    bool showOK = InstallSymbolHook(
        gameHandle,
        "_Z18RwCameraShowRasterP8RwCameraPvj",
        reinterpret_cast<void*>(&HookCameraShow),
        reinterpret_cast<void**>(&g_originalShow)
    );

    ZYZ_LOGI(
        "Probe install result: Begin=%d End=%d ShowRaster=%d",
        beginOK ? 1 : 0,
        endOK ? 1 : 0,
        showOK ? 1 : 0
    );

    return beginOK || endOK || showOK;
}

} // namespace zyzgfx
