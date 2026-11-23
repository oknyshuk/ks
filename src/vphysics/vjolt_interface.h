// SPDX-License-Identifier: MIT
// Copyright 2022 Joshua Ashton and Josh Dowell (Slartibarty)

//=================================================================================================
//
// The base physics DLL interface
//
//=================================================================================================

#pragma once

#include <Jolt/Jolt.h>
import std;
import ks.core.logging;
import ks.core.platform;
import ks.core.types;
import ks.platform;
import ks.tier1.iappsystem;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
#include "vphysics_interface.h"
#include "vphysics/collision_set.h"
import ks.tier1.convar;

//-------------------------------------------------------------------------------------------------

// Call this in stubbed functions to spew when they're hit

// So we can toggle assertions in this module at our discretion

extern LoggingChannelID_t LOG_VJolt;;			// For our vphysics_jolt code
extern LoggingChannelID_t LOG_JoltInternal;;	// For Jolt's traces/assertions. Do NOT use for our code.

//-------------------------------------------------------------------------------------------------
