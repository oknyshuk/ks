// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

module;
#include "eiface.h"
#include "engine/IEngineTrace.h"
#include "gametypes.h"
#include "igameevents.h"
#include "input_device.h"
#include "networkvar.h"
#include "reflect.h"
#include "responserules/response_types.h"
#include "server_class.h"
#include "shake.h"
#include "studio.h"
#include "tier2/resourceprecacher.h"
#include "usermessages_schema.h"
#include "vphysics_interface.h"
#include "vscript/ivscript.h"
#include "../ai_criteria.h"
#include "../baseentity.h"
#include "cs_gamerules.h"
#include "../predictable_entity.h"
#include "../reflect_datamap.h"
#include "../reflect_sendtable.h"
#include "../shareddefs.h"
#include "../util.h"
module ks.server:cstrike15.cs_gamerules_ents;

import std;
import ks.tier1.closed_set;
import std.compat;
import ks.core.basetypes;
import ks.core.cmdline;
import ks.core.dbg;
import ks.core.numeric;
import ks.core.platform;
import ks.core.random;
import ks.core.types;
import ks.core.vprof;
import ks.game.cstrike15.cs_achievement_constants;
import ks.game.cstrike15.cs_achievementdefs;
import ks.game.cstrike15.cstrike15_gcconstants;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.ssemath;
import ks.math.vector;
import ks.math.vector2d;
import ks.platform;
import ks.tier1.convar;
import ks.tier1.exprevaluator;
import ks.tier1.fmtstr;
import ks.tier1.iconvar;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import ks.tier1.keyvalues;
import ks.tier1.map_ops;
import ks.tier1.playerid;
import ks.tier1.reflect_wirevar;
import ks.tier1.registry;
import ks.tier1.small_vector;
import ks.tier1.strtools;
import ks.tier1.vector_ops;
import ks.vstdlib.jobthread;
import ks.vstdlib.vstrtools;
import ks.game.shareddefs;
import ks.game.gamemovement;
import ks.game.mapentities_shared;
import :animating;
import :breakable;
import :brush;
import :combat_character;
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

// The entity classes of cs_gamerules.cpp (their members are defined there), visible to :entity_kinds.

class CPointGiveAmmo : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CPointGiveAmmo > m_kindStamp{ this };
public:
	~CPointGiveAmmo();
private:
	DECLARE_CLASS( CPointGiveAmmo, CPointEntity );

	public:
	void	Spawn_Impl( void );
	void	Precache_Impl( void );

	// Input handlers
	[[= ks::reflect::Input{ .name = "GiveAmmo", .type = FIELD_VOID } ]] void InputGiveAmmo( inputdata_t &inputdata );

	DECLARE_DATADESC();

	// 		int			m_nDamage;
	// 		int			m_bitsDamageType;
	// 		float		m_flRadius;
	// 		float		m_flDelay;
	// 		string_t	m_strTarget;
	EHANDLE		m_pActivator;
};

class CCoopBonusCoin : public CDynamicProp
{
	[[no_unique_address]] ks::kind_stamp< CCoopBonusCoin > m_kindStamp{ this };
public:
	~CCoopBonusCoin();
private:
	public:
	DECLARE_CLASS( CCoopBonusCoin, CDynamicProp );

	void CoinTouch( CBaseEntity *pOther );
	void CoinFadeOut( void );
	//void CoinThink( void );
	void Precache_Impl( void );
	void Spawn_Impl( void ) ; 
	void StartFadeOut( float delay );
};
