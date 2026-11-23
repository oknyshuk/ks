// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2009 Valve Corporation

#include "mm_framework.h"

#include "matchsystem.h"
#include "playermanager.h"

static IMatchSystem s_MatchSystem;
IMatchSystem *g_pMatchSystem = &s_MatchSystem;

bool IsValidXNKID( XNKID xnkid )
{
	for(int i = 0; i < 8; ++i)
	{
		if(xnkid.ab[i])
			return true;
	}
	return false;
}

IMatchSystem::IMatchSystem()
{
}

IMatchSystem::~IMatchSystem()
{
}

IPlayerManager * IMatchSystem::GetPlayerManager()
{
	return g_pPlayerManager;
}

IMatchVoice * IMatchSystem::GetMatchVoice()
{
	return g_pMatchVoice;
}

//-----------------------------------------------------------------------------
import ks.core.platform;
