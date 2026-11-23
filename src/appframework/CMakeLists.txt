# SPDX-License-Identifier: MIT
# Copyright (c) 2026 oknyshuk

ks_library(appframework)
ks_sources(appframework)
target_link_libraries(appframework PRIVATE PkgConfig::SDL3 ks_desktop public_common)
