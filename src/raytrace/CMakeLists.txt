# SPDX-License-Identifier: MIT
# Copyright (c) 2026 oknyshuk

ks_library(raytrace)
ks_sources(raytrace)
target_include_directories(raytrace PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../utils/common")
