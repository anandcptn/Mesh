cmake_minimum_required(VERSION 3.22.1)
project(StreetDash CXX C)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -O2 -ffast-math -fno-exceptions -fno-rtti")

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

target_include_directories(streetdash PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(streetdash
    android
    log
    EGL
    GLESv3
    OpenSLES
    m
)
