// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) Valve Corporation
// Copyright (c) 1996-2009 Valve Corporation

module;
#include "eiface.h"
#include "networkvar.h"
#include "reflect.h"
#include "responserules/response_types.h"
#include "server_class.h"
#include "studio.h"
#include "vphysics_interface.h"
#include "baseentity.h"
#include "reflect_datamap.h"
#include "reflect_sendtable.h"
#include "shareddefs.h"
#include "util.h"
#include "declare_class.h"
#include "entitydefs.h"
#include "isaverestore.h"
#include "env_debughistory.h"
#include "igameevents.h"
#include "shake.h"
#include "tier2/resourceprecacher.h"
#include "videocfg/videocfg.h"
#include "worldsize.h"
#include "ai_criteria.h"
module ks.server:buttons_ents;

import std;
import ks.tier1.closed_set;
import std.compat;
import ks.core.basetypes;
import ks.core.dbg;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.ssemath;
import ks.math.vector;
import ks.platform;
import ks.tier1.interfaces;
import ks.tier1.reflect_wirevar;
import ks.tier1.strtools;
import ks.game.shareddefs;
import ks.game.gamemovement;
import ks.game.mapentities_shared;
import ks.core.platform;
import ks.core.vprof;
import ks.tier1.convar;
import ks.tier1.fixed_pool;
import ks.tier1.createinterface;
import ks.tier1.registry;
import ks.tier1.exprevaluator;
import ks.tier1.iconvar;
import :animating;
import :breakable;
import :brush;
import :combat_character;
import :cstrike15.bot.bot;
import :cstrike15.bot.cs_bot;
import :cstrike15.gamerules;
import :cstrike15.hostage.cs_simple_hostage;
import :cstrike15.nav;
import :cstrike15.player;
import :cstrike15.stats;
import :cstrike15.weapons;
import :econ.econ_item_schema_minimal;
import :effects;
import :entity;
import :entity_core;
import :entity_handle;
import :entity_io;
import :entity_list;
import :env;
import :flex;
import :functors;
import :game_system;
import :gamerules;
import :logic;
import :nav;
import :phys_objects;
import :physics;
import :player;
import :props;
import :reflect_fields;
import :shared_defs;
import :sharedvar;
import :sound;
import :tempent;
import :triggers;
import :vscript_glue;
import :weapon_info;

// The entity classes of buttons.cpp (their members are defined there), visible to :entity_kinds.

class CEventQueueSaveLoadProxy : public CLogicalEntity
{
	[[no_unique_address]] ks::kind_stamp< CEventQueueSaveLoadProxy > m_kindStamp{ this };
public:
	~CEventQueueSaveLoadProxy();
private:
	DECLARE_CLASS( CEventQueueSaveLoadProxy, CLogicalEntity );

};

class CPointClientCommand : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CPointClientCommand > m_kindStamp{ this };
public:
	~CPointClientCommand();
private:
public:
	DECLARE_CLASS( CPointClientCommand, CPointEntity );
	DECLARE_DATADESC();

	[[= ks::reflect::Input{ .name = "Command", .type = FIELD_STRING } ]] void InputCommand( inputdata_t& inputdata );
};

class CPointServerCommand : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CPointServerCommand > m_kindStamp{ this };
public:
	~CPointServerCommand();
private:
public:
	DECLARE_CLASS( CPointServerCommand, CPointEntity );
	DECLARE_DATADESC();
	[[= ks::reflect::Input{ .name = "Command", .type = FIELD_STRING } ]] void InputCommand( inputdata_t& inputdata );
};

class CPointBroadcastClientCommand : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CPointBroadcastClientCommand > m_kindStamp{ this };
public:
	~CPointBroadcastClientCommand();
private:
public:
	DECLARE_CLASS( CPointBroadcastClientCommand, CPointEntity );
	DECLARE_DATADESC();
	[[= ks::reflect::Input{ .name = "Command", .type = FIELD_STRING } ]] void InputCommand( inputdata_t& inputdata );
};
