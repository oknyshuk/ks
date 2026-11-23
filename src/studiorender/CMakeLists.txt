# SPDX-License-Identifier: MIT
# Copyright (c) 2026 oknyshuk

ks_library(studiorender)
ks_sources(studiorender)
target_link_libraries(studiorender PRIVATE tier0 memoverride bitmap tier1 tier2 tier3 interfaces vstdlib mathlib)
