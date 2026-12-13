LOCAL_PATH := $(call my-dir)

include $(CLEAR_VARS)

LOCAL_MODULE := main
LOCAL_SRC_FILES := main.cpp
LOCAL_CPPFLAGS := -std=c++17
LOCAL_C_INCLUDES := $(LOCAL_PATH)/../SDL/include
LOCAL_SHARED_LIBRARIES := SDL2
LOCAL_LDLIBS := -lGLESv3 -llog -landroid

include $(BUILD_SHARED_LIBRARY)
