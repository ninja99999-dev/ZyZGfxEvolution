// =============================================================================
// ZyZGfx Evolution — Test 0.1
// Trial plugin skeleton for GTA San Andreas Android 2.10 + AML (ARM64, C++17)
//
// PURPOSE OF TEST 0.1 (safe load check only):
//   1. Prove that AML can load this plugin in GTA SA 2.10 without a crash.
//   2. Log a startup message to Android logcat (tag: "ZyZGfx").
//   3. Read simple values from zyzgfx.ini and log what was read.
//   4. Log a basic environment / version note.
//
// TEST 0.1 DOES NOT:
//   - Change lighting, shadows, colours, water, or any rendering at all.
//   - Add Bloom, AO, SSR, sharpening, or any other visual effect.
//   - Modify or replace any original game file.
//   - Replace the original libZyZGfx64.so.
//
// HONESTY NOTE ABOUT THE AML PLUGIN SDK:
//   This file does NOT use the real AML Plugin SDK yet, because the SDK is
//   not included in this starter package. Every place where a real SDK
//   header, entry point, or call belongs is marked with a clearly labelled
//   TODO placeholder. Nothing below pretends to be the official SDK API.
//   Do not treat the placeholder names as real — replace them with the
//   actual SDK headers/calls once the official SDK is placed under sdk/.
// =============================================================================

#include <android/log.h>   // Android logcat logging (NDK)
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

// -----------------------------------------------------------------------------
// Logging helpers
// -----------------------------------------------------------------------------
// All Test 0.1 output goes to logcat under the tag "ZyZGfx" so it can be
// checked with:  adb logcat -s ZyZGfx   (or a logcat viewer app on-device)
#define ZYZ_TAG "ZyZGfx"
#define ZYZ_LOGI(...) __android_log_print(ANDROID_LOG_INFO,  ZYZ_TAG, __VA_ARGS__)
#define ZYZ_LOGW(...) __android_log_print(ANDROID_LOG_WARN,  ZYZ_TAG, __VA_ARGS__)
#define ZYZ_LOGE(...) __android_log_print(ANDROID_LOG_ERROR, ZYZ_TAG, __VA_ARGS__)

// -----------------------------------------------------------------------------
// Configuration
// -----------------------------------------------------------------------------
// Minimal, dependency-free representation of config/zyzgfx.ini values.
// For Test 0.1 the effects fields exist only so they can be logged and
// confirmed OFF — none of them are applied to rendering (there is no
// rendering code in Test 0.1 at all).
struct ZyZGfxConfig {
    std::string mode = "UltraRealisticBalanced";  // Intended mode for later stages
    bool colorGrading   = false;  // Roadmap Stage 1 — must stay OFF in Test 0.1
    bool tonemapping    = false;  // Roadmap Stage 1 — must stay OFF in Test 0.1
    bool bloom          = false;  // Roadmap Stage 2 — must stay OFF in Test 0.1
    bool sharpen        = false;  // Roadmap Stage 2 — must stay OFF in Test 0.1
    bool ambientOcclusion = false; // Roadmap Stage 3 — must stay OFF in Test 0.1
    // Later stages (lighting/shadows, water/reflections) get fields here
    // only when their roadmap stage is reached.
};

// -----------------------------------------------------------------------------
// TODO(AML SDK): Config file location
// -----------------------------------------------------------------------------
// The real plugin must resolve the path of zyzgfx.ini relative to wherever
// AML/the game expects plugin data to live. That path convention comes from
// the AML Plugin SDK / AML runtime, which is not wired in yet.
//
// Placeholder behaviour for now: a fixed relative file name. This is ONLY a
// placeholder so the parsing code can be written and reviewed — it is not a
// claim about where the file will actually be found on a device.
// TODO(AML SDK): Replace kConfigFileName resolution with the real
// SDK-provided plugin/data path once the SDK is integrated.
static const char* kConfigFileName = "zyzgfx.ini";

// -----------------------------------------------------------------------------
// Minimal INI reader
// -----------------------------------------------------------------------------
// Deliberately tiny: understands "Key=Value" lines, ';' and '#' comments,
// and [Section] headers (sections are recognised but currently ignored).
// This is enough for the starter config and avoids any external dependency.
// Returns true if the file could be opened and read.
static bool LoadConfig(const char* path, ZyZGfxConfig& out) {
    FILE* file = std::fopen(path, "r");
    if (!file) {
        ZYZ_LOGW("Config not found at '%s' — using built-in defaults.", path);
        return false;
    }

    auto parseBool = [](const std::string& v) {
        return v == "1" || v == "true" || v == "True" || v == "on" || v == "On";
    };

    char line[256];
    while (std::fgets(line, sizeof(line), file)) {
        // Trim trailing newline / whitespace.
        std::string s(line);
        while (!s.empty() && (s.back() == '\n' || s.back() == '\r' ||
                              s.back() == ' '  || s.back() == '\t')) {
            s.pop_back();
        }
        // Skip empty lines and comments.
        if (s.empty() || s[0] == ';' || s[0] == '#') continue;
        // Skip [Section] headers (recognised, not needed yet).
        if (s[0] == '[') continue;

        const std::size_t eq = s.find('=');
        if (eq == std::string::npos) continue;
        const std::string key   = s.substr(0, eq);
        const std::string value = s.substr(eq + 1);

        if      (key == "Mode")             out.mode             = value;
        else if (key == "ColorGrading")     out.colorGrading     = parseBool(value);
        else if (key == "Tonemapping")      out.tonemapping      = parseBool(value);
        else if (key == "Bloom")            out.bloom            = parseBool(value);
        else if (key == "Sharpen")          out.sharpen          = parseBool(value);
        else if (key == "AmbientOcclusion") out.ambientOcclusion = parseBool(value);
        // Unknown keys are ignored on purpose (forward compatibility).
    }

    std::fclose(file);
    ZYZ_LOGI("Config loaded from '%s'.", path);
    return true;
}

// Log the effective configuration. In Test 0.1 this is also a safety check:
// every effect is expected to be OFF, and a warning is logged if one is not.
static void LogConfig(const ZyZGfxConfig& cfg) {
    ZYZ_LOGI("Mode = %s", cfg.mode.c_str());
    ZYZ_LOGI("ColorGrading=%d Tonemapping=%d Bloom=%d Sharpen=%d AO=%d",
             cfg.colorGrading, cfg.tonemapping, cfg.bloom,
             cfg.sharpen, cfg.ambientOcclusion);

    if (cfg.colorGrading || cfg.tonemapping || cfg.bloom ||
        cfg.sharpen || cfg.ambientOcclusion) {
        // Not an error in the file format — but effects must not be applied
        // in Test 0.1, so make the mismatch obvious in the log.
        ZYZ_LOGW("An effect is ON in the config. Test 0.1 ignores all "
                 "effects by design — no rendering changes will be made.");
    }
}

// -----------------------------------------------------------------------------
// Environment / version check (placeholder depth — on purpose)
// -----------------------------------------------------------------------------
// Test 0.1 logs only what it can know honestly without the SDK: the build
// architecture. The real game-version check requires AML / game information
// provided through the SDK, which is not integrated yet.
//
// TODO(AML SDK): Once the SDK is wired in, log here:
//   - the game version reported by AML (expected: GTA SA Android 2.10),
//   - the AML version,
//   - OpenGL ES version / renderer string (queried at the correct time,
//     i.e. only once a GL context exists — NOT at library load time).
static void LogEnvironment() {
#if defined(__aarch64__)
    ZYZ_LOGI("Architecture: ARM64 (aarch64) — as targeted.");
#else
    ZYZ_LOGW("Architecture: NOT ARM64 — this build does not match the "
             "GTA SA 2.10 64-bit target.");
#endif
    ZYZ_LOGI("Game/AML version check: TODO (requires AML Plugin SDK).");
}

// -----------------------------------------------------------------------------
// Plugin entry point
// -----------------------------------------------------------------------------
// TODO(AML SDK): Replace this placeholder with the REAL plugin entry point
// required by the official AML Plugin SDK.
//
// The SDK defines how an AML plugin announces itself and when its
// initialisation code runs (its own exported symbol / registration macro /
// load callback — whatever the official SDK specifies). That convention is
// intentionally NOT guessed or invented here: inventing a plausible-looking
// but fake "official" entry point would make this skeleton misleading and
// would not load in AML.
//
// Until the SDK is integrated, ZyZGfx_Init() below is a plain function that
// contains everything Test 0.1 needs to do at startup, so the logic can be
// reviewed now and called from the real SDK entry point later with no
// changes to its body.
//
// TODO(AML SDK) checklist for wiring this in:
//   [ ] #include the real AML Plugin SDK header(s) here.
//   [ ] Declare the plugin using the SDK's official mechanism.
//   [ ] Call ZyZGfx_Init() from the SDK's official load/init callback.
//   [ ] Resolve the real config path (see kConfigFileName TODO above).
//   [ ] Add the real game/AML version check (see LogEnvironment TODO).
// -----------------------------------------------------------------------------
void ZyZGfx_Init() {
    ZYZ_LOGI("===============================================");
    ZYZ_LOGI("ZyZGfx Evolution — Test 0.1 starting.");
    ZYZ_LOGI("Safe load check only: no rendering changes, no effects.");
    ZYZ_LOGI("===============================================");

    LogEnvironment();

    ZyZGfxConfig config;                 // Starts with safe defaults (all OFF)
    LoadConfig(kConfigFileName, config); // Placeholder path — see TODO above
    LogConfig(config);

    // Test 0.1 ends here by design. Rendering hooks, effect stages, and any
    // game interaction belong to later roadmap stages and must only be
    // added after this load check passes without a crash in GTA SA 2.10.
    ZYZ_LOGI("ZyZGfx Evolution — Test 0.1 init finished OK.");
}

// -----------------------------------------------------------------------------
// Library constructor (temporary stand-in — read the warning)
// -----------------------------------------------------------------------------
// WARNING: This constructor exists ONLY so the skeleton has a visible,
// reviewable "runs when the library is loaded" behaviour before the SDK is
// integrated. It is NOT the AML plugin entry point, and the final plugin
// must initialise through the SDK's official mechanism instead (see the
// TODO block above). Running heavy work from a library constructor is not
// safe in a game process; Test 0.1 only logs and reads a small text file.
//
// TODO(AML SDK): Remove this constructor once ZyZGfx_Init() is called from
// the real SDK entry point.
__attribute__((constructor))
static void ZyZGfx_PlaceholderLoad() {
    ZyZGfx_Init();
}
