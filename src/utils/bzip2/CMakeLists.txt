# SPDX-License-Identifier: MIT
# Copyright (c) 2026 oknyshuk

# Vendored: a plain archive, not ks_library, so images link it lazily and the
# CLI's main() in bzip2.c never enters them.
add_library(bzip2 STATIC)
ks_sources(bzip2)
