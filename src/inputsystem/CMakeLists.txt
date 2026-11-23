# SPDX-License-Identifier: MIT
# Copyright (c) 2026 oknyshuk

ks_library(inputsystem)
ks_sources(inputsystem)
target_link_libraries(inputsystem PRIVATE PkgConfig::SDL3 ks_desktop tier0 memoverride public_common tier1 tier2 interfaces vstdlib mathlib)
