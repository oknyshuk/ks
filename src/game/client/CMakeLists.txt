# SPDX-License-Identifier: MIT
# Copyright (c) 2026 oknyshuk

ks_library(client)
ks_sources(client)
ks_glob(client
    NextBot/*.cpp
    cstrike15/*.cpp
    cstrike15/Effects/*.cpp
    cstrike15/RocketUI/*.cpp
    cstrike15/VGUI/*.cpp
    cstrike15/bot/*.cpp
    cstrike15/buy_presets/*.cpp
    cstrike15/gameui/*.cpp
    econ/*.cpp
    game_controls/*.cpp)
ks_modules(client)
ks_modules(client
    NextBot/*.cppm
    cstrike15/*.cppm
    cstrike15/Effects/*.cppm
    cstrike15/RocketUI/*.cppm
    cstrike15/VGUI/*.cppm
    cstrike15/bot/*.cppm
    cstrike15/buy_presets/*.cppm
    cstrike15/gameui/*.cppm
    econ/*.cppm
    game_controls/*.cppm)
target_link_libraries(client PRIVATE game rmlui public_common bonesetup particles raytrace resourcefile choreoobjects bitmap dmxloader game_public tier1 tier2 tier3 interfaces mathlib vtf videocfg bzip2 RmlCore)
target_include_directories(client PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/."
    "${CMAKE_CURRENT_SOURCE_DIR}/cstrike15"
    "${CMAKE_CURRENT_SOURCE_DIR}/cstrike15/gameui"
    "${CMAKE_CURRENT_SOURCE_DIR}/cstrike15/VGUI"
    "${CMAKE_CURRENT_SOURCE_DIR}/cstrike15/RocketUI"
    "${CMAKE_CURRENT_SOURCE_DIR}/game_controls"
    "${CMAKE_CURRENT_SOURCE_DIR}/../../public/rocketui")

# Client-only code of common/, public/ and utils/ that defines what their headers
# declare. These are ordinary (non-module) translation units, so those headers
# stay shared.
target_sources(client PRIVATE
    ../../common/GameUI/ObjectList.cpp
    ../../tier1/fileio.cpp
    ../../public/interpolatedvar.cpp
    ../../public/render_bounds.cpp)
