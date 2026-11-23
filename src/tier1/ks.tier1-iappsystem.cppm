// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation
// Copyright (c) 2026 oknyshuk

export module ks.tier1.iappsystem;

import std;
import ks.platform;
export import ks.tier1.createinterface;
export import ks.tier1.interfaces;

export extern "C++" {

//-----------------------------------------------------------------------------
// Return value of a system's Init()
//-----------------------------------------------------------------------------
enum InitReturnVal_t
{
	INIT_FAILED = 0,
	INIT_OK,

	INIT_LAST_VAL,
};


}
