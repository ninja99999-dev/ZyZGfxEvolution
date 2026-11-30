// =============================================================================
// ZyZGfx Evolution — Test 0.1
// Standalone INI reader for config/zyzgfx.ini (see config.h).
//
// Standard library only (C++17): no AML SDK, no Android, no OpenGL.
// This file compiles independently of the AML Plugin SDK so the config
// logic can be verified on a host compiler before the SDK is integrated.
//
// TEST 0.1: values are only read/logged by the plugin — no effect is
// applied from them in Test 0.1.
// =============================================================================

#include "config.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <fstream>
#include <sstream>

namespace zyzgfx {
namespace {

std::string Trim(const std::string& s) {
    std::size_t begin = 0;
    while (begin < s.size() &&
           std::isspace(static_cast<unsigned char>(s[begin]))) {
        ++begin;
    }
    std::size_t end = s.size();
    while (end > begin &&
           std::isspace(static_cast<unsigned char>(s[end - 1]))) {
        --end;
    }
    return s.substr(begin, end - begin);
}

std::string ToLower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return s;
}

// Returns true and sets `out` on success; returns false (leaving `out`
// untouched) for anything that is not a recognised boolean spelling.
bool ParseBool(const std::string& raw, bool& out) {
    const std::string v = ToLower(Trim(raw));
    if (v == "1" || v == "true" || v == "on" || v == "yes") {
        out = true;
        return true;
    }
    if (v == "0" || v == "false" || v == "off" || v == "no") {
        out = false;
        return true;
    }
    return false;
}

bool ParseFloat(const std::string& raw, float& out) {
    try {
        const std::string v = Trim(raw);
        std::size_t used = 0;
        const float parsed = std::stof(v, &used);
        if (used == 0 || !std::isfinite(parsed)) return false;
        out = parsed;
        return true;
    } catch (...) {
        return false;
    }
}

bool ParseInt(const std::string& raw, int& out) {
    try {
        const std::string v = Trim(raw);
        std::size_t used = 0;
        const int parsed = std::stoi(v, &used);
        if (used == 0) return false;
        out = parsed;
        return true;
    } catch (...) {
        return false;
    }
}

template <typename T>
T Clamp(T value, T lo, T hi) {
    return std::max(lo, std::min(value, hi));
}

// Applies one Key=Value pair to `cfg`, in the context of `section`
// (already lower-cased). Unknown section/key pairs are ignored on
// purpose, for forward compatibility with later roadmap stages.
void ApplyValue(Config& cfg, const std::string& section,
                const std::string& key, const std::string& value) {
    bool b = false;
    float f = 0.0f;
    int i = 0;

    if (section == "general") {
        if (key == "Enabled" && ParseBool(value, b)) cfg.enabled = b;
        else if (key == "DebugLog" && ParseBool(value, b)) cfg.debugLog = b;
    } else if (section == "performance") {
        if (key == "TargetFPS" && ParseInt(value, i))
            cfg.targetFPS = Clamp(i, 30, 120);
        else if (key == "RenderScale" && ParseFloat(value, f))
            cfg.renderScale = Clamp(f, 0.50f, 1.0f);
    } else if (section == "post") {
        if (key == "Exposure" && ParseFloat(value, f)) cfg.exposure = f;
        else if (key == "Saturation" && ParseFloat(value, f)) cfg.saturation = f;
        else if (key == "Contrast" && ParseFloat(value, f)) cfg.contrast = f;
        else if (key == "Sharpen" && ParseFloat(value, f)) cfg.sharpen = f;
    } else if (section == "bloom") {
        if (key == "Enabled" && ParseBool(value, b)) cfg.bloomEnabled = b;
        else if (key == "Intensity" && ParseFloat(value, f)) cfg.bloomIntensity = f;
        else if (key == "Threshold" && ParseFloat(value, f)) cfg.bloomThreshold = f;
    } else if (section == "ao") {
        if (key == "Enabled" && ParseBool(value, b)) cfg.aoEnabled = b;
        else if (key == "Strength" && ParseFloat(value, f)) cfg.aoStrength = f;
        else if (key == "Radius" && ParseFloat(value, f)) cfg.aoRadius = f;
    } else if (section == "lighting") {
        if (key == "Strength" && ParseFloat(value, f)) cfg.lightingStrength = f;
    } else if (section == "reflections") {
        if (key == "Enabled" && ParseBool(value, b)) cfg.reflectionsEnabled = b;
        else if (key == "Strength" && ParseFloat(value, f)) cfg.reflectionsStrength = f;
    }
}

}  // namespace

Config LoadConfigFromFile(const std::string& path, bool* outLoaded) {
    Config cfg;  // safe defaults from config.h
    if (outLoaded) *outLoaded = false;

    std::ifstream file(path);
    if (!file) {
        // Missing file is not an error for Test 0.1: defaults apply.
        return cfg;
    }
    if (outLoaded) *outLoaded = true;

    std::string section;  // lower-cased current [Section], "" before any
    std::string line;
    while (std::getline(file, line)) {
        const std::string s = Trim(line);
        if (s.empty() || s[0] == ';' || s[0] == '#') continue;

        if (s.front() == '[' && s.back() == ']') {
            section = ToLower(Trim(s.substr(1, s.size() - 2)));
            continue;
        }

        const std::size_t eq = s.find('=');
        if (eq == std::string::npos) continue;
        ApplyValue(cfg, section, Trim(s.substr(0, eq)), Trim(s.substr(eq + 1)));
    }
    return cfg;
}

}  // namespace zyzgfx
