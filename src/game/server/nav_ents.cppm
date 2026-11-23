// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

module;
#include "engine/ivdebugoverlay.h"
#include "collisionutils.h"
#include "eiface.h"
#include "networkvar.h"
#include "tier2/resourceprecacher.h"
#include "declare_class.h"
#include "reflect.h"
#include "responserules/response_types.h"
#include "studio.h"
#include "vphysics_interface.h"
#include "ai_criteria.h"
#include "reflect_datamap.h"
#include "util.h"
module ks.server:nav_ents;

import std;
import ks.tier1.closed_set;
import std.compat;
import ks.core.color;
import ks.math.compressed_vector;
import ks.math.vector;
import ks.platform;
import ks.tier1.reflect_wirevar;
import ks.core.basetypes;
import ks.core.dbg;
import ks.core.vprof;
import ks.math.mathlib;
import ks.math.vector2d;
import ks.tier1.convar;
import ks.tier1.exprevaluator;
import ks.tier1.iconvar;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import ks.tier1.registry;
import ks.tier1.strtools;
import ks.tier1.vector_ops;
import ks.game.shareddefs;
import ks.game.gamemovement;
import ks.game.mapentities_shared;
import ks.tier1.fmtstr;
import :animating;
import :breakable;
import :brush;
import :combat_character;
import :cstrike15.bot.bot;
import :cstrike15.bot.cs_bot;
import :cstrike15.gamerules;
import :cstrike15.nav;
import :cstrike15.player;
import :cstrike15.stats;
import :cstrike15.weapons;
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

// The entity classes of nav.cpp (their members are defined there), visible to :entity_kinds.

class CFuncNavObstruction : public CBaseEntity, public INavAvoidanceObstacle
{
	[[no_unique_address]] ks::kind_stamp< CFuncNavObstruction > m_kindStamp{ this };
public:
	~CFuncNavObstruction();
private:
	DECLARE_DATADESC();
	DECLARE_CLASS( CFuncNavObstruction, CBaseEntity );

public:
	CFuncNavObstruction( void );

	void Spawn_Impl();
	void UpdateOnRemove_Impl( void );

	void InputEnable( inputdata_t &inputdata );
	void InputDisable( inputdata_t &inputdata );

	bool IsPotentiallyAbleToObstructNavAreas_Impl( void ) const { return true; }		// could we at some future time obstruct nav?
	float GetNavObstructionHeight_Impl( void ) const { return JumpCrouchHeight; }	// height at which to obstruct nav areas
	bool CanObstructNavAreas_Impl( void ) const { return !m_bDisabled; }				// can we obstruct nav right this instant?
	CBaseEntity *GetObstructingEntity_Impl( void ) { return this; }
	void OnNavMeshLoaded_Impl( void )
	{
		if ( !m_bDisabled )
		{
			ObstructNavAreas();
		}
	}

	int DrawDebugTextOverlays_Impl( void );

	bool operator()( CNavArea *area );	// functor that obstructs areas in our extent

private:

	void ObstructNavAreas( void );
	[[= ks::reflect::Key{ .name = "StartDisabled" } ]] bool m_bDisabled;
};
