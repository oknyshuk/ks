// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 2005 Valve Corporation

// Purpose: Global pointers that no linked system owns. Every other global system pointer
// is defined next to its object and points at it from static initialization.

import std;
import ks.platform;
import ks.tier1.interfaces;

// No implementation is linked: these stay null.
IResourceSystem *g_pResourceSystem = nullptr;
IP4 *p4 = nullptr;
