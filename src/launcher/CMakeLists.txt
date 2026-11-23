# SPDX-License-Identifier: MIT
# Copyright (c) 2026 oknyshuk

ks_library(launcher)
ks_sources(launcher)
target_link_libraries(launcher PRIVATE ks_desktop tier0 memoverride appframework tier1 tier2 tier3 interfaces vstdlib)
target_compile_definitions(launcher PRIVATE LAUNCHERONLY=1)
