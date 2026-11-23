// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2006 Valve Corporation

module;
#include "edict.h"
#include "filesystem.h"
#include "igameevents.h"
#include "networkvar.h"
#include "tier2/tier2_logging.h"
#include "usermessages_schema.h"
#include "../util.h"
#include "bspfile.h"
#include "declare_class.h"
#include "ihltv.h"
#include "ihltvdirector.h"
#include "../shareddefs.h"
#include "eiface.h"
#include "responserules/response_types.h"
#include "studio.h"
#include "vphysics_interface.h"
#include "../ai_criteria.h"
#include "reflect.h"
module ks.server:cstrike15.cs_gamestats_ents;

import std;
import ks.tier1.closed_set;
import std.compat;
import ks.core.basetypes;
import ks.core.dbg;
import ks.core.platform;
import ks.core.types;
import ks.core.wchartypes;
import ks.game.cstrike15.cs_achievement_constants;
import ks.game.cstrike15.cs_achievementdefs;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.ssemath;
import ks.math.vector;
import ks.platform;
import ks.tier1.checksum_crc;
import ks.tier1.convar;
import ks.tier1.iconvar;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import ks.tier1.keyvalues;
import ks.tier1.map_ops;
import ks.tier1.playerid;
import ks.tier1.reflect_wirevar;
import ks.tier1.registry;
import ks.tier1.strtools;
import ks.game.shareddefs;
import ks.game.gamemovement;
import ks.game.mapentities_shared;
import ks.core.vprof;
import ks.tier1.byte_reader;
import ks.tier1.byte_writer;
import ks.tier1.kvpacker;
import ks.tier1.timeutils;
import ks.tier1.uniqueid;
import ks.core.random;
import ks.core.time;
import ks.math.vector2d;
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

extern ConVar showtriggers;

// The entity classes of cs_gamestats.cpp (their members are defined there), visible to :entity_kinds.

class CFuncBlockDMSpawns : public CFuncBrush
{
	[[no_unique_address]] ks::kind_stamp< CFuncBlockDMSpawns > m_kindStamp{ this };
public:
	~CFuncBlockDMSpawns();
private:
	DECLARE_CLASS( CFuncBlockDMSpawns, CFuncBrush );

	public: void Spawn_Impl( void )
	{
		SetSolid( SOLID_BSP );
		AddSolidFlags( FSOLID_NOT_SOLID );

		SetModel( STRING( GetModelName() ) );    // set size and link into world

		if ( !showtriggers.GetInt() )
		{
			AddEffects( EF_NODRAW );
		}
	}
	private:
};

class CCSHLTVDirector : public CHLTVDirector
{
public:
	CCSHLTVDirector();
private:
public:
	~CCSHLTVDirector();
private:
public:
	DECLARE_CLASS( CCSHLTVDirector, CHLTVDirector );

	const char** GetModEvents_Impl();
	void AddHLTVServer_Impl( IHLTVServer *hltv );
	void CreateShotFromEvent_Impl( const CHLTVGameEvent *event );

};
