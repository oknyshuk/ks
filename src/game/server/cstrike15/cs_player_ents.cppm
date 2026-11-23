// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

module;
#include "eiface.h"
#include "engine/IEngineTrace.h"
#include "game/client/viewport_panel_names.h"
#include "igameevents.h"
#include "irecipientfilter.h"
#include "networkvar.h"
#include "reflect.h"
#include "responserules/response_types.h"
#include "server_class.h"
#include "shake.h"
#include "studio.h"
#include "tier2/resourceprecacher.h"
#include "usermessages_schema.h"
#include "vphysics/player_controller.h"
#include "vphysics_interface.h"
#include "../ai_activity.h"
#include "../ai_criteria.h"
#include "../baseentity.h"
#include "cs_gamerules.h"
#include "../reflect_datamap.h"
#include "../reflect_sendtable.h"
#include "../shareddefs.h"
#include "../util.h"
#include "csgo_limits.h"
#include "reflect_annotations.h"
#include "../predictable_entity.h"
module ks.server:cstrike15.cs_player_ents;

import std;
import std.compat;
import ks.core.basetypes;
import ks.core.cmdline;
import ks.core.dbg;
import ks.core.platform;
import ks.core.random;
import ks.core.threadtools;
import ks.core.types;
import ks.core.vprof;
import ks.core.wchartypes;
import ks.game.cstrike15.cs_achievement_constants;
import ks.game.cstrike15.cs_achievementdefs;
import ks.game.cstrike15.cs_player_rank_shared;
import ks.game.cstrike15.cstrike15_gcconstants;
import ks.game.cstrike15.playerdecals_signature;
import ks.game.in_buttons;
import ks.game.iplayeranimstate;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.ssemath;
import ks.math.transform;
import ks.math.vector;
import ks.math.vector2d;
import ks.math.vmatrix;
import ks.platform;
import ks.tier1.bit_ops;
import ks.tier1.convar;
import ks.tier1.cvar;
import ks.tier1.exprevaluator;
import ks.tier1.fmtstr;
import ks.tier1.iconvar;
import ks.tier1.icvar;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import ks.tier1.keyvalues;
import ks.tier1.playerid;
import ks.tier1.reflect_wirevar;
import ks.tier1.registry;
import ks.tier1.strtools;
import ks.tier1.vector_ops;
import ks.game.ai_activity;
import ks.game.shareddefs;
import ks.game.gamemovement;
import ks.game.mapentities_shared;
import ks.tier1.map_ops;
import :animating;
import :breakable;
import :brush;
import :combat_character;
import :cs_player_state;
import :cstrike15.Effects.chicken;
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

// The entity classes of cs_player.cpp (their members are defined there), visible to the kind sets.

class CTEPlayerAnimEvent : public CBaseTempEntity
{
public:
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	~CTEPlayerAnimEvent();
private:
	[[= ks::reflect::NetTable{ .name = "DT_TEPlayerAnimEvent", .base = false } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTEPlayerAnimEvent, CBaseTempEntity );
	DECLARE_SERVERCLASS_NONVIRTUAL();

					CTEPlayerAnimEvent( const char *name );

	[[= ks::reflect::Net{} ]] ks::net::handle< CBasePlayer > m_hPlayer{ this };
	// bits: Q_log2( PLAYERANIMEVENT_COUNT ) + 1, spelled out because Q_log2 is a runtime call.
	[[= ks::reflect::Net{ .bits = 5, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_iEvent{ this };
	[[= ks::reflect::Net{ .bits = 32 } ]] ks::net::var< int > m_nData{ this };
};
