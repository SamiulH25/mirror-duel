cmake_minimum_required(VERSION 3.16)
project(mirror_duel C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

# Prefer vendored raylib; fall back to a system install.
set(MD_RAYLIB_DIR "${CMAKE_SOURCE_DIR}/third_party/raylib")
if(EXISTS "${MD_RAYLIB_DIR}/CMakeLists.txt")
    set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    set(BUILD_GAMES OFF CACHE BOOL "" FORCE)
    add_subdirectory("${MD_RAYLIB_DIR}" EXCLUDE_FROM_ALL)
else()
    find_package(raylib REQUIRED)
endif()

add_executable(mirror_duel
    src/main.c
    src/core/game.c
    src/core/profile.c
    src/audio/audio.c
    src/fight/fight.c
    src/fight/combat.c
    src/fight/input.c
    src/fight/aim.c
    src/weapons/weapons.c
    src/nn/mlp.c
    src/rival/obs.c
    src/rival/rival.c
    src/render/render.c
    src/render/arena.c
    src/render/vfx.c
    src/render/weapon_select.c
    src/render/present.c
    src/render/controls.c
    src/render/menu.c
    src/render/pause.c
)

target_include_directories(mirror_duel PRIVATE
    "${CMAKE_SOURCE_DIR}/src"
)

# Match Makefile workaround: some TUs use NULL without including <stddef.h>
target_compile_options(mirror_duel PRIVATE -include stddef.h)

target_link_libraries(mirror_duel PRIVATE raylib)

if(UNIX AND NOT APPLE)
    target_link_libraries(mirror_duel PRIVATE m pthread dl)
endif()
