#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

import ks.core.basetypes;
import ks.core.types;
import ks.core.wchartypes;
import ks.platform;
import ks.tier1.convar;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import ks.tier1.keyvalues;
#include "edict.h"
import std;

class CCommand;
class IServerPluginCallbacks;

//
// you will also want to listen for game events via IGameEventManager::AddListener()
//

typedef enum 
{
	PLUGIN_CONTINUE = 0, // keep going
	PLUGIN_OVERRIDE, // run the game dll function but use our return value instead
	PLUGIN_STOP, // don't run the game dll function at all
} PLUGIN_RESULT;


typedef enum
{
	eQueryCvarValueStatus_ValueIntact=0,	// It got the value fine.
	eQueryCvarValueStatus_CvarNotFound=1,
	eQueryCvarValueStatus_NotACvar=2,		// There's a ConCommand, but it's not a ConVar.
	eQueryCvarValueStatus_CvarProtected=3	// The cvar was marked with FCVAR_SERVER_CAN_NOT_QUERY, so the server is not allowed to have its value.
} EQueryCvarValueStatus;


typedef int QueryCvarCookie_t;
inline constexpr auto InvalidQueryCvarCookie = -1;


inline constexpr const char *INTERFACEVERSION_ISERVERPLUGINCALLBACKS_VERSION_1 = "ISERVERPLUGINCALLBACKS001";
inline constexpr const char *INTERFACEVERSION_ISERVERPLUGINCALLBACKS_VERSION_2 = "ISERVERPLUGINCALLBACKS002";
inline constexpr const char *INTERFACEVERSION_ISERVERPLUGINCALLBACKS_VERSION_3 = "ISERVERPLUGINCALLBACKS003";
inline constexpr const char *INTERFACEVERSION_ISERVERPLUGINCALLBACKS = "ISERVERPLUGINCALLBACKS004";

//-----------------------------------------------------------------------------
// Purpose: callbacks the engine exposes to the 3rd party plugins (ala MetaMod)
//-----------------------------------------------------------------------------


inline constexpr const char *INTERFACEVERSION_ISERVERPLUGINHELPERS = "ISERVERPLUGINHELPERS001";


typedef enum
{
	DIALOG_MSG = 0,		// just an on screen message
	DIALOG_MENU,		// an options menu
	DIALOG_TEXT,		// a richtext dialog
	DIALOG_ENTRY,		// an entry box
	DIALOG_ASKCONNECT	// Ask the client to connect to a specified IP address. Only the "time" and "title" keys are used.
} DIALOG_TYPE;

//-----------------------------------------------------------------------------
// Purpose: functions that only 3rd party plugins need
//-----------------------------------------------------------------------------

