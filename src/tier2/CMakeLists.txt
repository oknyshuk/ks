# SPDX-License-Identifier: MIT
# Copyright (c) 2026 oknyshuk

ks_library(tier2)
ks_sources(tier2)
target_sources(tier2 PRIVATE
    ../public/map_utils.cpp
    ../public/materialsystem/MaterialSystemUtil.cpp)
target_include_directories(tier2 PRIVATE "${CMAKE_SOURCE_DIR}/public/tier2")
