# SPDX-License-Identifier: MIT
# Copyright (c) 2026 oknyshuk

ks_library(materialsystem)
ks_sources(materialsystem)
target_link_libraries(materialsystem PRIVATE ks_desktop tier0 memoverride public_common bitmap tier1 tier2 tier3 interfaces vstdlib mathlib shaderlib vtf videocfg)
