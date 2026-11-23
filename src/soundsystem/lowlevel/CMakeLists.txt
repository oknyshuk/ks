# SPDX-License-Identifier: MIT
# Copyright (c) 2026 oknyshuk

ks_library(soundsystem_lowlevel)
ks_sources(soundsystem_lowlevel)
target_link_libraries(soundsystem_lowlevel PRIVATE PkgConfig::SDL3)
