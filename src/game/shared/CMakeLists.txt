# SPDX-License-Identifier: MIT
# Copyright (c) 2026 oknyshuk

# ks.game: the side-free game code, compiled once and imported by ks.server and ks.client.
ks_library(game)
ks_sources(game)
ks_modules(game)
ks_modules(game cstrike15/*.cppm)
target_link_libraries(game PRIVATE public_common tier1 tier2 tier3 interfaces mathlib)
target_include_directories(game PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/cstrike15")
