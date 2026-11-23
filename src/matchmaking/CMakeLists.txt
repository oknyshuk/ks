# SPDX-License-Identifier: MIT
# Copyright (c) 2026 oknyshuk

ks_library(matchmaking)
ks_glob(matchmaking cstrike15/*.cpp)
target_sources(matchmaking PRIVATE gametypes.cpp)
target_link_libraries(matchmaking PRIVATE tier0 memoverride public_common matchmaking_base tier1 tier2 tier3 interfaces vstdlib mathlib)
target_include_directories(matchmaking PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../common/xlast_csgo")

ks_library(matchmaking_base)
ks_sources(matchmaking_base gametypes.cpp)
target_link_libraries(matchmaking_base PRIVATE tier0 memoverride public_common tier1 tier2 tier3 interfaces vstdlib mathlib)
target_include_directories(matchmaking_base PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../common/xlast_csgo")
