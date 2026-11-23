#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2009 Valve Corporation

import ks.core.threadtools;
import ks.core.types;
import ks.platform;
import ks.tier1.keyvalues;
#include "matchmaking/imatchframework.h"
#include "matchmaking/imatchevents.h"

#include "protocol.h"



void MatchSession_BroadcastSessionSettingsUpdate( KeyValues *pUpdateDeletePackage );
void MatchSession_PrepareClientForConnect( KeyValues *pSettings, uint64 uiReservationCookieOverride = 0ull );

uint64 MatchSession_GetMachineFlags();
char const * MatchSession_GetTuInstalledString();

enum MatchSessionMachineFlags_t
{
	MACHINE_PLATFORM_PS3	=	( 1 << 0 ),			// Machine is PS3
};

