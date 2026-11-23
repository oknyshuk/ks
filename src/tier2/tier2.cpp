// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 2005 Valve Corporation

// Purpose: A higher level link library for general use in the game and tools.

#include <tier2/tier2.h>
#include "tier2/resourceprecacher.h"
#include "resourcesystem/iresourcesystem.h"
import ks.core.types;
import ks.tier1.interfaces;

//-----------------------------------------------------------------------------
// Tier 2 data
//-----------------------------------------------------------------------------

// Fade data.
FadeData_t g_aFadeData[FADE_MODE_COUNT] = 
{
	//	PixelMin	PixelMax	Width		DistScale		FadeMode_t
	// Ensure fade settings are consistent across CPU levels in CS:GO.
	{	  0.0f,		  0.0f,		1280.0f,	1.0f	}, //	FADE_MODE_NONE 
	{	  0.0f,		  0.0f,		1280.0f,	1.0f	}, //	FADE_MODE_LOW
	{	  0.0f,		  0.0f,		1280.0f,	1.0f	}, //	FADE_MODE_MED
	{	  0.0f,		  0.0f,		1280.0f,	1.0f	}, //	FADE_MODE_HIGH

	{	 0.0f,		0.0f,		1280.0f,	1.0f	}, //	FADE_MODE_360
	{	 0.0f,		0.0f,		1280.0f,	1.0f	}, //	FADE_MODE_PS3
	{	  0.0f,		  0.0f,		1280.0f,	1.0f	}, //	FADE_MODE_LEVEL
};


//-----------------------------------------------------------------------------
// Used by the resource system for fast resource frame counter
//-----------------------------------------------------------------------------
uint32 g_nResourceFrameCount;
static bool s_bPrecachesRegistered;


//-----------------------------------------------------------------------------
// Makes all the PRECACHE_ macros register with the precache system.
// The startup code calls this once, after the precache system exists.
//-----------------------------------------------------------------------------
void Tier2_RegisterPrecachers()
{
	if ( g_pPrecacheSystem && !s_bPrecachesRegistered )
	{
		CBaseResourcePrecacher::RegisterAll();
		s_bPrecachesRegistered = true;
	}
}
