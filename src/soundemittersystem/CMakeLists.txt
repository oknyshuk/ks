# SPDX-License-Identifier: MIT
# Copyright (c) 2026 oknyshuk

ks_library(soundemittersystem)
ks_sources(soundemittersystem)
target_sources(soundemittersystem PRIVATE ../public/SoundParametersInternal.cpp)
target_link_libraries(soundemittersystem PRIVATE tier0 memoverride public_common tier1 tier2 tier3 interfaces vstdlib)
target_include_directories(soundemittersystem PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/.")
