# SPDX-License-Identifier: MIT
# Copyright (c) 2026 oknyshuk

ks_library(tier1)
ks_sources(tier1 fileio.cpp)
target_link_libraries(tier1 PRIVATE ks_common)

ks_library(ks_tier1)
ks_modules(ks_tier1)
target_link_libraries(ks_tier1 PUBLIC ks_core ks_math ks_simd)
