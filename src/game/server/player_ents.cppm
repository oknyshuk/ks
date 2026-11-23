// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

module;
#include "declare_class.h"
#include "eiface.h"
#include "game/server/iplayerinfo.h"
#include "igameevents.h"
#include "networkvar.h"
#include "platforminputdevice.h"
#include "reflect.h"
#include "responserules/response_types.h"
#include "server_class.h"
#include "shake.h"
#include "studio.h"
#include "usermessages_schema.h"
#include "vcollide_parse.h"
#include "vscript/ivscript.h"
#include "worldsize.h"
#include "ai_criteria.h"
#include "baseentity.h"
#include "baseplayer_shared.h"
#include "env_debughistory.h"
#include "reflect_datamap.h"
#include "reflect_sendtable.h"
#include "shareddefs.h"
#include "util.h"
#include "vote_controller.h"
#include "vscript_game.h"
#include "input_device.h"
#include "reflect_annotations.h"
#include "vphysics/player_controller.h"
#include "vphysics_interface.h"
module ks.server:player_ents;

import std;
import ks.tier1.closed_set;
import std.compat;
import ks.core.basetypes;
import ks.core.dbg;
import ks.core.platform;
import ks.core.random;
import ks.core.scratcharena;
import ks.core.threadtools;
import ks.core.types;
import ks.core.vprof;
import ks.core.wchartypes;
import ks.game.cstrike15.playerdecals_signature;
import ks.game.in_buttons;
import ks.game.rumble_shared;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.ssemath;
import ks.math.vector;
import ks.math.vector2d;
import ks.platform;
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
import ks.tier1.vector_ops;
import ks.vstdlib.vstrtools;
import ks.game.ai_activity;
import ks.game.shareddefs;
import ks.game.gamemovement;
import ks.game.mapentities_shared;
import ks.tier1.icvar;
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

// The entity classes of player.cpp (their members are defined there), visible to :entity_kinds.

class	CBloodSplat : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CBloodSplat > m_kindStamp{ this };
public:
	~CBloodSplat();
private:
public:
	DECLARE_CLASS( CBloodSplat, CPointEntity );

	void	Spawn ( CBaseEntity *pOwner );
	void	Think_Impl ( void );
};

class CStripWeapons : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CStripWeapons > m_kindStamp{ this };
public:
	~CStripWeapons();
private:
	DECLARE_CLASS( CStripWeapons, CPointEntity );
public:
	[[= ks::reflect::Input{ .name = "Strip", .type = FIELD_VOID } ]] void InputStripWeapons(inputdata_t &data);
	[[= ks::reflect::Input{ .name = "StripWeaponsAndSuit", .type = FIELD_VOID } ]] void InputStripWeaponsAndSuit(inputdata_t &data);

	void StripWeapons(inputdata_t &data, bool stripSuit);
	DECLARE_DATADESC();
};

class CRevertSaved : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CRevertSaved > m_kindStamp{ this };
public:
	~CRevertSaved();
private:
	DECLARE_CLASS( CRevertSaved, CPointEntity );
public:
	void	Use_Impl( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );
	void	LoadThink( void );

	DECLARE_DATADESC();

	inline	float	Duration( void ) { return m_Duration; }
	inline	float	HoldTime( void ) { return m_HoldTime; }
	inline	float	LoadTime( void ) { return m_loadTime; }

	inline	void	SetDuration( float duration ) { m_Duration = duration; }
	inline	void	SetHoldTime( float hold ) { m_HoldTime = hold; }
	inline	void	SetLoadTime( float time ) { m_loadTime = time; }

	//Inputs
	[[= ks::reflect::Input{ .name = "Reload", .type = FIELD_VOID } ]] void InputReload(inputdata_t &data);

private:

	[[= ks::reflect::Key{ .name = "loadtime" } ]] float	m_loadTime;
	[[= ks::reflect::Key{ .name = "duration" } ]] float	m_Duration;
	[[= ks::reflect::Key{ .name = "holdtime" } ]] float	m_HoldTime;

};

class CMovementSpeedMod : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CMovementSpeedMod > m_kindStamp{ this };
public:
	~CMovementSpeedMod();
private:
	DECLARE_CLASS( CMovementSpeedMod, CPointEntity );
public:
	[[= ks::reflect::Input{ .name = "ModifySpeed", .type = FIELD_FLOAT } ]] void InputSpeedMod(inputdata_t &data);

private:
	int GetDisabledButtonMask( void );

	DECLARE_DATADESC();
};

class CTraceFilterSkipTwoEntitiesAndTeammates : public CTraceFilterSkipTwoEntities
{
public:
	~CTraceFilterSkipTwoEntitiesAndTeammates();
private:
public:
	CTraceFilterSkipTwoEntitiesAndTeammates( const IHandleEntity *passentity = nullptr, const IHandleEntity *passentity2 = nullptr, int collisionGroup = COLLISION_GROUP_NONE );

	bool ShouldHitEntity( IHandleEntity *pHandleEntity, int contentsMask )
	{
		CBaseEntity *pEntity = EntityFromEntityHandle( pHandleEntity );
		if ( !pEntity )
			return false;

		const CBaseEntity *pSelf = EntityFromEntityHandle( GetPassEntity() );
		if ( !pSelf )
			return false;

		if ( pSelf->GetTeamNumber() == pEntity->GetTeamNumber() )
		{
			return false;
		}

		return CTraceFilterSkipTwoEntities::ShouldHitEntity( pHandleEntity, contentsMask );
	}
};
