# SPDX-License-Identifier: MIT
# Copyright (c) 2026 oknyshuk

ks_library(vphysics)
ks_sources(vphysics)
target_link_libraries(vphysics PRIVATE ks_common tier0 memoverride public_common tier1 tier2 interfaces vstdlib mathlib joltphysics)
# The only TU with vtables for Jolt's virtual callback interfaces.
target_sources(vphysics PRIVATE ../adapters/jolt/jolt_adapter.cpp)
target_compile_definitions(vphysics PRIVATE GAME_PORTAL2=1)

# Jolt sees ks_common, so this cannot link joltphysics; it takes its include path and defines.
ks_library(ks_vphysics_jolt)
ks_modules(ks_vphysics_jolt)
target_link_libraries(ks_vphysics_jolt PRIVATE ks_core ks_platform ks_simd ks_math)
target_include_directories(ks_vphysics_jolt PRIVATE $<TARGET_PROPERTY:joltphysics,INTERFACE_INCLUDE_DIRECTORIES>)
target_compile_definitions(ks_vphysics_jolt PRIVATE $<TARGET_PROPERTY:joltphysics,INTERFACE_COMPILE_DEFINITIONS>)
