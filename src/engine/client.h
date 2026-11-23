#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

#include <qlimits.h>
#include <protocol.h>
#include <cdll_int.h>
#include <globalvars_base.h>
#include <soundflags.h>
import std;
import ks.core.basetypes;
import ks.core.platform;
import ks.core.wchartypes;
import ks.math.vector;
import ks.platform;
import ks.tier1.checksum_crc;
import ks.tier1.keyvalues;
import ks.tier1.ns_address;
#include "host.h"
#include "event_system.h"
#include "precache.h"
#include "baseclientstate.h"
#include "clientframe.h"
#include "netmessages.h"

  //CClientState

#ifndef DEDICATED
extern	CClientState	&GetLocalClient( int nSlot = -1 );
extern CClientState		&GetBaseLocalClient(); // The player in the first slot (all split users depend on this one)
#endif


#ifndef DEDICATED
extern CGlobalVarsBase g_ClientGlobalVariables;
#endif

extern bool g_bClientGameDLLGreaterThanV13;
