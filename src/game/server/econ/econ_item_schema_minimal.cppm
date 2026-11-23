// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) Valve Corporation
// Copyright (c) 2026 oknyshuk

module ks.server:econ.econ_item_schema_minimal;

import std;
import ks.core.types;
import ks.platform;
import ks.tier1.keyvalues;
import ks.tier1.map_ops;


// Helper to get the loadout slot from a string
int LoadoutSlotFromString( const char *pszSlot );

// Helper to get team index from string
int TeamFromString( const char *pszTeam );
