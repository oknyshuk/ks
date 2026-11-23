#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

#include "filesystem.h"
#include "packed_entity.h"
#include "quakedef.h"
#include "engine/IEngineSound.h"
#include "precache.h"
#include "baseclient.h"
#include "baseserver.h"
#include <ihltvdirector.h>
import std;
import ks.core.basetypes;
import ks.core.wchartypes;
import ks.platform;
import ks.tier1.bitbuf;
import ks.tier1.convar;
import ks.tier1.netadr;

// find a server class
ServerClass* SV_FindServerClass( const char *pName );
ServerClass* SV_FindServerClass( int index );


//=============================================================================

// Max # of master servers this server can be associated with



//============================================================================

class IServerGameDLL;
class IServerGameEnts;
class IServerGameClients;
class IServerGameTags;
extern IServerGameDLL	*serverGameDLL;
extern bool g_bServerGameDLLGreaterThanV5;
extern IServerGameEnts *serverGameEnts;

extern IServerGameClients *serverGameClients;
extern int g_iServerGameClientsVersion;	// This matches the number at the end of the interface name (so for "ServerGameClients004", this would be 4).

extern IHLTVDirector *serverGameDirector;

extern IServerGameTags *serverGameTags;

extern	ConVar	skill;
extern	ConVar	deathmatch;
extern	ConVar	coop;

extern	CBaseServer	sv;				// local server
extern	CBaseClient	*host_client;	// current processing client
