# SPDX-License-Identifier: MIT
# Copyright (c) 2026 oknyshuk

ks_library(shaderapidx9)
ks_sources(shaderapidx9)
target_link_libraries(shaderapidx9 PRIVATE ks_desktop tier0 memoverride public_common bitmap tier1 tier2 interfaces vstdlib videocfg mathlib d3d9 d3dx shaderlib vtf appframework bzip2)
target_include_directories(shaderapidx9 PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/..")
target_compile_definitions(shaderapidx9 PRIVATE SHADERAPIDX9=1)
