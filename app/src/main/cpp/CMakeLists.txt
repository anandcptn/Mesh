cmake_minimum_required(VERSION 3.22.1)
project(StreetDash)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_library(streetdash SHARED main.cpp)

find_library(log-lib       log)
find_library(android-lib   android)
find_library(egl-lib       EGL)
find_library(gles2-lib     GLESv2)

target_link_libraries(streetdash
    android
    log
    EGL
    GLESv2
    android_native_app_glue
)

# Include the native app glue source
set(NATIVE_APP_GLUE_DIR "${CMAKE_ANDROID_NDK}/sources/android/native_app_glue")
add_library(android_native_app_glue STATIC
    ${NATIVE_APP_GLUE_DIR}/android_native_app_glue.c
)
target_include_directories(android_native_app_glue PUBLIC ${NATIVE_APP_GLUE_DIR})

# Linker flags to export ANativeActivity_onCreate
set_target_properties(streetdash PROPERTIES
    LINK_FLAGS "-u ANativeActivity_onCreate"
)

target_include_directories(streetdash PRIVATE ${NATIVE_APP_GLUE_DIR})
