# =============================================================================
# ZyZGfx Evolution — Test 0.1
# CMake skeleton: ARM64 Android shared library for GTA SA Android 2.10 / AML
#
# STATUS: skeleton only — NOT yet verified to build.
#   * NOT THE CHOSEN BUILD PATH: the Test 0.1 AML build uses ndk-build
#     (Android.mk + Application.mk). This file is kept as an alternative
#     skeleton only — see README.md "Build notes".
#   * The official AML Plugin SDK is not included (see sdk/README.md).
#   * Build-tool compatibility with the SDK + ARM64 target must be checked
#     before expecting a working .so (see README.md "Build notes").
#   * AndroidIDE has no official NDK support; a working Android NDK
#     toolchain (from Termux or elsewhere) still has to be confirmed.
#
# Expected usage once the SDK/toolchain are verified (example only):
#   cmake -S . -B build \
#     -DCMAKE_TOOLCHAIN_FILE=<path-to-ndk>/build/cmake/android.toolchain.cmake \
#     -DANDROID_ABI=arm64-v8a \
#     -DANDROID_PLATFORM=<platform matching GTA SA 2.10 requirements> \
#     -DCMAKE_BUILD_TYPE=Release
#   cmake --build build
# =============================================================================

cmake_minimum_required(VERSION 3.18)
project(ZyZGfxEvolution LANGUAGES CXX)

# GTA SA Android 2.10 (64-bit) / AML target is ARM64 only.
if(NOT ANDROID_ABI STREQUAL "arm64-v8a")
    message(WARNING
        "ZyZGfxEvolution targets arm64-v8a only (GTA SA 2.10 64-bit). "
        "Current ANDROID_ABI='${ANDROID_ABI}'.")
endif()

# Shared library (.so) — this is the plugin binary form AML loads.
# NOTE: the output name is deliberately "ZyZGfxEvolution", NOT "ZyZGfx":
# Test 0.1 must never overwrite or impersonate the original libZyZGfx64.so.
add_library(ZyZGfxEvolution SHARED
    src/main.cpp
)

target_compile_features(ZyZGfxEvolution PRIVATE cxx_std_17)
target_compile_options(ZyZGfxEvolution PRIVATE
    -Wall -Wextra
    -fvisibility=hidden   # Export only what the SDK entry point requires
)

# -----------------------------------------------------------------------------
# TODO(AML SDK): AML Plugin SDK integration points
# -----------------------------------------------------------------------------
# Once the official AML Plugin SDK is placed under sdk/:
#   [ ] Add its include directory, e.g.:
#         target_include_directories(ZyZGfxEvolution PRIVATE
#             ${CMAKE_CURRENT_SOURCE_DIR}/sdk/<aml-sdk-include-dir>)
#   [ ] Add any SDK source files / libraries the SDK requires, e.g.:
#         target_sources(...) / target_link_libraries(...)
#   [ ] Confirm the SDK's required exported symbols / entry point and
#       adjust symbol visibility accordingly.
# Nothing below invents SDK paths or library names — they must come from
# the real SDK's own documentation.
# -----------------------------------------------------------------------------

# Android logcat (used by src/main.cpp, tag "ZyZGfx")
find_library(ANDROID_LOG_LIB log)
if(ANDROID_LOG_LIB)
    target_link_libraries(ZyZGfxEvolution PRIVATE ${ANDROID_LOG_LIB})
else()
    message(WARNING "Android 'log' library not found — are you configuring "
                    "with an Android NDK toolchain?")
endif()
