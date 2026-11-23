# SPDX-License-Identifier: MIT
# Copyright (c) 2026 oknyshuk

ks_library(scenefilecache)
ks_sources(scenefilecache)
target_link_libraries(scenefilecache PRIVATE tier0 memoverride tier1 interfaces vstdlib)
