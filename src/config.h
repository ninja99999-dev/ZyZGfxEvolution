// =============================================================================
// ZyZGfx Evolution — Test 0.1
// Configuration types + loader declaration (see config.cpp for the parser).
//
// This header and config.cpp are STANDALONE: they use only the C++17
// standard library and do NOT depend on the AML Plugin SDK, Android, or
// OpenGL. They can be compiled and unit-checked on any host compiler.
//
// TEST 0.1 HONESTY NOTE:
//   Test 0.1 only READS and LOGS these values. It applies NO effects —
//   there is no renderer in Test 0.1. Bloom / AO / lighting / reflection
//   values below are intended settings for later roadmap stages.
//   Reflections are disabled by default because there is no renderer yet.
// =============================================================================
#pragma once

#include <string>

namespace zyzgfx {

// All fields carry safe defaults: if the INI file is missing or a value
// is absent / unparseable, the default below is used unchanged.
struct Config {
    // [General]
    bool enabled = true;
    bool debugLog = true;

    // [Performance]
    int targetFPS = 60;          // clamped to 30..120 when parsed
    float renderScale = 0.80f;   // clamped to 0.50..1.0 when parsed

    // [Post]
    float exposure = 0.58f;
    float saturation = 1.03f;
    float contrast = 1.02f;
    float sharpen = 0.08f;

    // [Bloom]  (read/logged only in Test 0.1 — not applied)
    bool bloomEnabled = true;
    float bloomIntensity = 0.07f;
    float bloomThreshold = 0.65f;

    // [AO]  (read/logged only in Test 0.1 — not applied)
    bool aoEnabled = true;
    float aoStrength = 0.90f;
    float aoRadius = 1.30f;

    // [Lighting]  (read/logged only in Test 0.1 — not applied)
    float lightingStrength = 0.85f;

    // [Reflections]  (disabled: no renderer yet)
    bool reflectionsEnabled = false;
    float reflectionsStrength = 0.50f;
};

// Loads configuration from an INI file at `path`.
// - Missing/unreadable file: returns a Config with all defaults.
// - If `outLoaded` is non-null, it is set to true only when the file
//   could be opened and read.
// Parsing rules: blank lines and lines starting with ';' or '#' are
// skipped, [Section] headers select the section, Key=Value pairs are
// trimmed, booleans accept 1/0, true/false, on/off, yes/no
// (case-insensitive), and numeric values that fail to parse keep their
// default. Unknown sections/keys are ignored.
Config LoadConfigFromFile(const std::string& path, bool* outLoaded = nullptr);

}  // namespace zyzgfx
