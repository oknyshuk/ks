# SPDX-License-Identifier: MIT
# Copyright (c) 2026 oknyshuk

ks_library(vaudio_celt)
ks_sources(vaudio_celt)
target_sources(vaudio_celt PRIVATE ../frame_encoder/voice_codec_frame.cpp)
target_link_libraries(vaudio_celt PRIVATE tier0 memoverride tier1 interfaces vstdlib celt)
target_include_directories(vaudio_celt PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/../frame_encoder"
    "${CMAKE_CURRENT_SOURCE_DIR}/../.."
    "${CMAKE_CURRENT_SOURCE_DIR}/../../audio/public")
