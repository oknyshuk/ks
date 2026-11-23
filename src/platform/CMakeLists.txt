# SPDX-License-Identifier: MIT
# Copyright (c) 2026 oknyshuk

ks_library(ks_platform)
target_sources(ks_platform PRIVATE
    posix/ks.platform-posix.cpp)
ks_modules(ks_platform)
