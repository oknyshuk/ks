// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

module;
#include "eiface.h"
#include "networkvar.h"
#include "responserules/response_types.h"
#include "server_class.h"
#include "studio.h"
#include "vphysics_interface.h"
#include "../ai_criteria.h"
#include "../baseentity.h"
#include "../reflect_sendtable.h"
#include "../util.h"
#include "igameevents.h"
#include "platforminputdevice.h"
#include "reflect.h"
#include "usermessages_schema.h"
#include "../reflect_datamap.h"
module ks.server:cstrike15.cs_player_2_ents;

import std;
import ks.tier1.closed_set;
import std.compat;
import ks.core.basetypes;
import ks.core.random;
import ks.game.cstrike15.cs_player_rank_shared;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.vector;
import ks.platform;
import ks.tier1.convar;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import ks.tier1.reflect_wirevar;
import ks.tier1.registry;
import ks.tier1.vector_ops;
import ks.game.shareddefs;
import ks.game.gamemovement;
import ks.game.mapentities_shared;
import ks.core.types;
import ks.core.vprof;
import ks.game.cstrike15.cs_achievementdefs;
import ks.math.ssemath;
import ks.math.vector2d;
import ks.math.vmatrix;
import ks.tier1.cvar;
import ks.tier1.exprevaluator;
import ks.tier1.iconvar;
import ks.tier1.icvar;
import ks.tier1.small_vector;
import ks.tier1.strtools;
import ks.game.ai_activity;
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

// The entity classes of cs_player_2.cpp (their members are defined there), visible to :entity_kinds.

class CFootstepControl : public CBaseTrigger
{
	[[no_unique_address]] ks::kind_stamp< CFootstepControl > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	CFootstepControl();
private:
public:
	~CFootstepControl();
private:
	[[= ks::reflect::NetTable{ .name = "DT_FootstepControl" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CFootstepControl, CBaseTrigger );
	DECLARE_DATADESC();
	DECLARE_SERVERCLASS();

	 int UpdateTransmitState_Impl( void );
	 void Spawn_Impl( void );

	[[= ks::reflect::Net{} ]] [[= ks::reflect::Key{ .name = "Source" } ]] ks::net::var< string_t > m_source{ this };
	[[= ks::reflect::Net{} ]] [[= ks::reflect::Key{ .name = "Destination" } ]] ks::net::var< string_t > m_destination{ this };
};
