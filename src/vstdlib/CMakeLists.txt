# SPDX-License-Identifier: MIT
# Copyright (c) 2026 oknyshuk

ks_library(vstdlib)
ks_sources(vstdlib)
target_link_libraries(vstdlib PRIVATE ks_common)
target_link_libraries(vstdlib PUBLIC tier0 memoverride tier1 interfaces)

ks_library(ks_vstdlib)
ks_modules(ks_vstdlib)
target_link_libraries(ks_vstdlib PUBLIC ks_tier1)
