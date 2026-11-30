LOCAL_PATH := $(call my-dir)

include $(CLEAR_VARS)

LOCAL_MODULE := ZyZGfxRWProbe

LOCAL_SRC_FILES := \
    src/main.cpp \
    src/rw_camera_probe.cpp

LOCAL_C_INCLUDES := \
    $(LOCAL_PATH)/third_party/aml-core/template_of_mod \
    $(LOCAL_PATH)/third_party/aml-psdk

LOCAL_CPPFLAGS := \
    -std=c++17 \
    -fexceptions \
    -frtti \
    -DGTASA

LOCAL_CFLAGS := \
    -Wall \
    -Wextra \
    -fvisibility=hidden

LOCAL_LDLIBS := \
    -llog \
    -landroid \
    -ldl

include $(BUILD_SHARED_LIBRARY)
