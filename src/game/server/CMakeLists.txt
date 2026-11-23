# SPDX-License-Identifier: MIT
# Copyright (c) 2026 oknyshuk

ks_library(server)
ks_sources(server)
ks_glob(server
    cstrike15/*.cpp
    cstrike15/Effects/*.cpp
    cstrike15/bot/*.cpp
    cstrike15/bot/states/*.cpp
    cstrike15/hostage/*.cpp
    econ/*.cpp)
ks_modules(server)
ks_modules(server
    cstrike15/*.cppm
    cstrike15/Effects/*.cppm
    cstrike15/bot/*.cppm
    cstrike15/hostage/*.cppm
    econ/*.cppm)
target_link_libraries(server PRIVATE game ks_shared public_common game_public responserules_runtime bonesetup particles choreoobjects bitmap dmxloader tier1 tier2 tier3 interfaces mathlib)
target_include_directories(server PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/."
    "${CMAKE_CURRENT_SOURCE_DIR}/cstrike15"
    "${CMAKE_CURRENT_SOURCE_DIR}/cstrike15/bot"
    "${CMAKE_CURRENT_SOURCE_DIR}/cstrike15/bot/states"
    "${CMAKE_CURRENT_SOURCE_DIR}/cstrike15/control"
    "${CMAKE_CURRENT_SOURCE_DIR}/cstrike15/hostage"
    "${CMAKE_CURRENT_SOURCE_DIR}/../../utils/common")
