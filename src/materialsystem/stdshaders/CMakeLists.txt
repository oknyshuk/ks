# SPDX-License-Identifier: MIT
# Copyright (c) 2026 oknyshuk

ks_library(stdshader_dx9)
ks_sources(stdshader_dx9)
target_link_libraries(stdshader_dx9 PRIVATE tier0 memoverride shaderlib bitmap tier1 tier2 interfaces vstdlib videocfg mathlib vtf bzip2)
target_include_directories(stdshader_dx9 PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/.."
    "${CMAKE_CURRENT_SOURCE_DIR}/fxctmp9"
    "${CMAKE_CURRENT_SOURCE_DIR}/vshtmp9")
target_compile_definitions(stdshader_dx9 PRIVATE STDSHADER_DX9_DLL_EXPORT=1 FAST_MATERIALVAR_ACCESS=1)
