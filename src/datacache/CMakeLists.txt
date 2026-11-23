# SPDX-License-Identifier: MIT
# Copyright (c) 2026 oknyshuk

ks_library(datacache)
ks_sources(datacache)
target_sources(datacache PRIVATE
    ../public/studio_virtualmodel.cpp
    ../utils/common/datalinker.cpp)
target_link_libraries(datacache PRIVATE tier0 memoverride tier1 tier2 tier3 interfaces vstdlib mathlib)
