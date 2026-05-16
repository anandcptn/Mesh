cmake_minimum_required(VERSION 3.22.1)
project(StreetDash CXX C)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -O2 -ffast-math")

set(NATIVE_APP_GLUE_DIR "${CMAKE_ANDROID_NDK}/sources/android/native_app_glue")

add_library(android_native_app_glue STATIC
    ${NATIVE_APP_GLUE_DIR}/android_native_app_glue.c
)
target_include_directories(android_native_app_glue PUBLIC ${NATIVE_APP_GLUE_DIR})

add_library(streetdash SHARED
    main.cpp
    renderer.cpp
    game.cpp
    player.cpp
    world.cpp
    obstacle.cpp
    mesh.cpp
    texture.cpp
    shader.cpp
    font.cpp
    particle.cpp
    audio.cpp
    input.cpp
    ui.cpp
    savedata.cpp
)

find_library(log-lib     log)
find_library(android-lib android)
find_library(egl-lib     EGL)
find_library(gles3-lib   GLESv3)
find_library(opensles-lib OpenSLES)

target_include_directories(streetdash PRIVATE
    ${NATIVE_APP_GLUE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(streetdash
    android_native_app_glue
    android
    log
    EGL
    GLESv3
    OpenSLES
    m
)

set_target_properties(streetdash PROPERTIES
    LINK_FLAGS "-u ANativeActivity_onCreate"
)
