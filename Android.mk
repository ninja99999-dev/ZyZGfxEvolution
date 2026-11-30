# =============================================================================
# ZyZGfx Evolution — Test 0.1
# Android.mk — CHOSEN build path: ndk-build (see README "Build notes").
#
# STATUS: NOT yet built. No .so has been produced from this file, and
# nothing has been tested on a device. The first build happens in the
# cloud via .github/workflows/build.yml (GitHub Actions + NDK), or with a
# locally installed NDK using the same files.
#
# Output: libZyZGfxEvolution.so
#   Deliberately NOT named libZyZGfx64.so — Test 0.1 must never replace
#   or impersonate the original game file.
# =============================================================================

LOCAL_PATH := $(call my-dir)

include $(CLEAR_VARS)

LOCAL_MODULE := ZyZGfxEvolution

LOCAL_SRC_FILES := \
    src/main.cpp \
    src/config.cpp

# -----------------------------------------------------------------------------
# AML Plugin SDK include paths — EXPECTED layout, TO BE VERIFIED on the
# first build. The cloud workflow clones the official SDK to
# third_party/aml-psdk/ (https://github.com/AndroidModLoader/aml-psdk).
# The subpaths below follow the SDK's expected layout as proposed in the
# Test 0.1 design; if the real SDK tree differs, fix these paths on the
# first build — do not assume they are already correct.
# -----------------------------------------------------------------------------
LOCAL_C_INCLUDES := \
    $(LOCAL_PATH)/src \
    $(LOCAL_PATH)/third_party/aml-psdk \
    $(LOCAL_PATH)/third_party/aml-psdk/include \
    $(LOCAL_PATH)/third_party/aml-psdk/aml-psdk

LOCAL_CPPFLAGS := -std=c++17 -fexceptions -frtti
LOCAL_CFLAGS   := -Wall -Wextra -fvisibility=hidden

# Android system libraries: logcat (main.cpp logging), android, dl.
LOCAL_LDLIBS := -llog -landroid -ldl

include $(BUILD_SHARED_LIBRARY)
