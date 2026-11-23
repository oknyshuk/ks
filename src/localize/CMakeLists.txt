# SPDX-License-Identifier: MIT
# Copyright (c) 2026 oknyshuk

ks_library(localize)
ks_sources(localize)
target_sources(localize PRIVATE ../public/UnicodeFileHelpers.cpp)
target_link_libraries(localize PRIVATE tier0 memoverride public_common tier1 tier2 interfaces vstdlib)
