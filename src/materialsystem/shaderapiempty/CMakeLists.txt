# SPDX-License-Identifier: MIT
# Copyright (c) 2026 oknyshuk

ks_library(shaderapiempty)
ks_sources(shaderapiempty)
target_link_libraries(shaderapiempty PRIVATE tier0 memoverride tier1 tier2 interfaces vstdlib mathlib shaderlib)
target_include_directories(shaderapiempty PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/..")
