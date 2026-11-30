LOCAL_PATH := $(call my-dir)

include $(CLEAR_VARS)

LOCAL_MODULE := ZyZGfxEvolution

LOCAL_SRC_FILES := \
    src/main.cpp \
    src/config.cpp \
    src/color_grade_gl.cpp \
    src/egl_hook.cpp \
    third_party/aml-core/template_of_mod/mod/logger.cpp

LOCAL_C_INCLUDES := \
    $(LOCAL_PATH)/src \
    $(LOCAL_PATH)/third_party/aml-psdk \
    $(LOCAL_PATH)/third_party/aml-core/template_of_mod

LOCAL_CPPFLAGS := \
    -std=c++17 \
    -fexceptions \
    -frtti

LOCAL_CFLAGS := \
    -Wall \
    -Wextra \
    -fvisibility=hidden

LOCAL_LDLIBS := \
    -llog \
    -landroid \
    -ldl \
    -lEGL \
    -lGLESv3

include $(BUILD_SHARED_LIBRARY)
