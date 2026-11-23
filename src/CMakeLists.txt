# SPDX-License-Identifier: MIT
# Copyright (c) 2026 oknyshuk

cmake_minimum_required(VERSION 4.5)

project(ks LANGUAGES C CXX)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_SOURCE_DIR}/cmake")
include(ks-options)
include(ks-targets)
include(ks-rust)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
string(APPEND CMAKE_CXX_FLAGS " -freflection -fcontracts -fno-rtti")
set(CMAKE_CXX_MODULE_STD ON)
set(CMAKE_CXX_STANDARD 26)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(CMAKE_INSTALL_PREFIX_INITIALIZED_TO_DEFAULT)
    set(CMAKE_INSTALL_PREFIX "${CMAKE_SOURCE_DIR}/../game" CACHE PATH "" FORCE)
endif()
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

add_compile_options("$<$<COMPILE_LANGUAGE:C,CXX>:${KS_CODEGEN}>")

find_package(PkgConfig REQUIRED)
set(PKG_CONFIG_ARGN "--silence-errors")
pkg_check_modules(SDL3 REQUIRED IMPORTED_TARGET sdl3)

add_library(ks_common_base INTERFACE)
target_include_directories(ks_common_base INTERFACE
    "${CMAKE_SOURCE_DIR}"
    "${CMAKE_SOURCE_DIR}/public"
    "${CMAKE_SOURCE_DIR}/common")
target_compile_definitions(ks_common_base INTERFACE
    POSIX=1 _LINUX=1 LINUX=1 CSTRIKE15=1
    $<$<CONFIG:Release>:NDEBUG>)
target_compile_options(ks_common_base INTERFACE
    $<$<COMPILE_LANGUAGE:C,CXX>:-fdiagnostics-color=always>
    $<$<COMPILE_LANGUAGE:CXX>:-freflection;-fcontracts;-Wno-invalid-offsetof>)
target_link_options(ks_common_base INTERFACE -fuse-ld=mold LINKER:-z,pack-relative-relocs)
ks_apply_build_type(ks_common_base)

add_library(ks_common INTERFACE)
target_link_libraries(ks_common INTERFACE
    ks_common_base ks_core ks_platform ks_simd ks_math ks_tier1
    ks_vstdlib ks_vscript_squirrel ks_vphysics_jolt ks_filesystem)

add_subdirectory(thirdparty)
link_libraries(ks_common_base)
foreach(_dir IN ITEMS
    platform adapters tier0 tier1 mathlib vstdlib vscript vphysics filesystem)
    add_subdirectory(${_dir})
endforeach()

link_libraries(ks_common)
foreach(_dir IN ITEMS
    public appframework bitmap bonesetup choreoobjects d3dx datacache dmxloader
    interfaces materialsystem/shaderlib particles raytrace resourcefile
    responserules/runtime soundsystem/lowlevel tier2 tier3 utils/bzip2
    videocfg vpklib vtf dedicated engine/voice_codecs/celt inputsystem launcher
    localize matchmaking materialsystem materialsystem/shaderapidx9
    materialsystem/shaderapiempty materialsystem/stdshaders rocketui
    scenefilecache soundemittersystem studiorender engine game/shared
    game/client game/server launcher_main dedicated_main)
    add_subdirectory(${_dir})
endforeach()

target_link_libraries(srcds PRIVATE engine server dedicated shaderapiempty
    RmlCore d3d9 PkgConfig::SDL3)
target_link_libraries(srceng PRIVATE engine server client shaderapidx9
    RmlCore d3d9 PkgConfig::SDL3)
ks_image(srcds)
ks_image(srceng)

install(TARGETS srceng srcds RUNTIME DESTINATION .)
