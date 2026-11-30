# =============================================================================
# ZyZGfx Evolution — Test 0.1
# Application.mk — ndk-build application settings (chosen build path).
#
# Target: GTA San Andreas Android 2.10 (64-bit) + AML -> arm64-v8a only.
# STATUS: not yet built — see Android.mk / README honesty notes.
# =============================================================================

APP_ABI := arm64-v8a
APP_PLATFORM := android-21
APP_STL := c++_static

APP_CPPFLAGS := -std=c++17 -fexceptions -frtti
APP_CFLAGS := -Wall -Wextra

# Release build for the distributable test plugin.
APP_OPTIM := release

# Strip unneeded symbols/sections from the release .so.
APP_STRIP_MODE := --strip-unneeded
