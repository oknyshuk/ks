# SPDX-License-Identifier: MIT
# Copyright (c) 2026 oknyshuk

# public/ is a shared header tree: several targets take individual files from
# it, so these libraries keep explicit lists rather than globbing the directory.

ks_library(ks_shared
    dt_send.cpp
    dt_utlvector_send.cpp
    editor_sendcommand.cpp)

ks_library(public_common
    filesystem_helpers.cpp collisionutils.cpp filesystem_init.cpp
    imagepacker.cpp registry.cpp
    dt_utlvector_common.cpp XZip.cpp XUnzip.cpp
    ../common/playerid.cpp ../common/platforminputdevice.cpp
    ../common/randoverride.cpp)

ks_library(game_public
    closedcaptions.cpp interpolatortypes.cpp keyframe/keyframe.cpp
    rope_physics.cpp server_class.cpp simple_physics.cpp
    stringregistry.cpp tools/bonelist.cpp)
