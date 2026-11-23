# SPDX-License-Identifier: MIT
# Copyright (c) 2026 oknyshuk

ks_library(engine)
ks_sources(engine)
ks_cxxbridge(engine net/ffi.rs)
ks_cxxbridge(engine audio/mp3/ffi.rs)
ks_glob(engine
    audio/private/*.cpp
    audio/private/snd_op_sys/*.cpp)
# Files shared with public/, common/ and utils/ stay explicit: public/ is a
# shared header tree, so globbing it would pull in unrelated translation units.
target_sources(engine PRIVATE
    ../adapters/bsppack/bsppack_adapter.cpp
    ../adapters/vtex/vtex_adapter.cpp
    ../adapters/serverplugin/serverplugin_adapter.cpp
    ../public/blockingudpsocket.cpp
    ../public/builddisp.cpp
    ../public/crtmemdebug.cpp
    ../public/disp_common.cpp
    ../public/disp_powerinfo.cpp
    ../public/dispcoll_common.cpp
    ../public/dt_recv.cpp
    ../public/dt_utlvector_recv.cpp
    ../public/lumpfiles.cpp
    ../public/sentence.cpp
    ../public/studio.cpp
    ../public/vallocator.cpp
    ../public/phonemeconverter.cpp
    ../common/language.cpp
    ../common/netmessages.cpp
    ../common/netmessages_codec.cpp)
target_link_libraries(engine PRIVATE
    ks_shared ks_desktop tier0 memoverride public_common appframework
    bitmap dmxloader soundsystem_lowlevel tier1 tier2 tier3 interfaces vstdlib
    mathlib vtf videocfg scenefilecache localize vscript studiorender
    soundemittersystem datacache vphysics inputsystem materialsystem
    rocketui_client vaudio_celt stdshader_dx9 launcher filesystem_stdio
    matchmaking RmlDebugger bzip2 mojoAL)
target_include_directories(engine PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/."
    "${CMAKE_CURRENT_SOURCE_DIR}/audio"
    "${CMAKE_CURRENT_SOURCE_DIR}/audio/private"
    "${CMAKE_CURRENT_SOURCE_DIR}/audio/private/snd_op_sys"
    "${CMAKE_CURRENT_SOURCE_DIR}/audio/public"
    "${CMAKE_CURRENT_SOURCE_DIR}/../adapters/serverplugin")
target_compile_definitions(engine PRIVATE USE_CONVARS=1 VOICE_OVER_IP=1 ENGINE_DLL=1)
