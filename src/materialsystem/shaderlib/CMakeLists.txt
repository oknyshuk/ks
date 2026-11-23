# SPDX-License-Identifier: MIT
# Copyright (c) 2026 oknyshuk

ks_library(shaderlib)
ks_sources(shaderlib)
target_include_directories(shaderlib PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/..")
target_compile_definitions(shaderlib PRIVATE FAST_MATERIALVAR_ACCESS=1)
