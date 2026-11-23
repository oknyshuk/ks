# SPDX-License-Identifier: MIT
# Copyright (c) 2026 oknyshuk

ks_library(tier0)
ks_sources(tier0 memoverride.cpp)
target_sources(tier0 PRIVATE "${CMAKE_SOURCE_DIR}/platform/posix/platform_posix.cpp")
target_link_libraries(tier0 PRIVATE ks_common)

# Its own target so tier0's glob skips it; the operator new/delete overrides
# reach every image through vstdlib's PUBLIC edge.
ks_library(memoverride memoverride.cpp)
target_link_libraries(memoverride PRIVATE ks_common)

ks_library(ks_core)
ks_modules(ks_core)
target_link_libraries(ks_core PUBLIC ks_platform)
