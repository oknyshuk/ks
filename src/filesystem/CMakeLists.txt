# SPDX-License-Identifier: MIT
# Copyright (c) 2026 oknyshuk

ks_library(filesystem_stdio)
ks_sources(filesystem_stdio)
target_sources(filesystem_stdio PRIVATE
    "${CMAKE_SOURCE_DIR}/platform/linux/linux_support.cpp"
    ../public/kevvaluescompiler.cpp
    ../public/zip_utils.cpp)
target_link_libraries(filesystem_stdio PRIVATE ks_common tier0 memoverride tier1 tier2 interfaces vstdlib vpk)

ks_library(ks_filesystem)
ks_modules(ks_filesystem)
target_link_libraries(ks_filesystem PRIVATE ks_core ks_platform ks_simd ks_math ks_tier1 ks_vstdlib)
