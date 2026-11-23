# SPDX-License-Identifier: MIT
# Copyright (c) 2026 oknyshuk

ks_library(dedicated)
ks_sources(dedicated)
ks_glob(dedicated console/*.cpp)
target_link_libraries(dedicated PRIVATE tier0 memoverride tier1 tier2 tier3 interfaces appframework vstdlib mathlib)
target_include_directories(dedicated PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/.")
