# SPDX-License-Identifier: MIT
# Copyright (c) 2026 oknyshuk

ks_library(mathlib)
ks_sources(mathlib)
target_link_libraries(mathlib PRIVATE ks_common)
target_include_directories(mathlib PRIVATE "${CMAKE_SOURCE_DIR}/public/mathlib")

ks_library(ks_math)
ks_modules(ks_math)
target_link_libraries(ks_math PUBLIC ks_core ks_simd)
