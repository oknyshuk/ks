# SPDX-License-Identifier: MIT
# Copyright (c) 2026 oknyshuk

ks_library(ks_desktop)
ks_sources(ks_desktop)
ks_modules(ks_desktop)
target_link_libraries(ks_desktop PRIVATE PkgConfig::SDL3)
