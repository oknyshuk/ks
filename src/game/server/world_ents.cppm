// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

module;
#include "declare_class.h"
#include "eiface.h"
#include "gametypes.h"
#include "igameevents.h"
#include "model_types.h"
#include "networkvar.h"
#include "reflect.h"
#include "responserules/response_types.h"
#include "server_class.h"
#include "studio.h"
#include "vphysics_interface.h"
#include "baseentity.h"
#include "reflect_datamap.h"
#include "reflect_sendtable.h"
#include "util.h"
module ks.server:world_ents;

import std;
import ks.tier1.closed_set;
import ks.core.dbg;
import ks.core.platform;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.transform;
import ks.math.vector;
import ks.platform;
import ks.tier1.convar;
import ks.tier1.icvar;
import ks.tier1.interfaces;
import ks.tier1.reflect_wirevar;
import ks.game.shareddefs;
import ks.game.gamemovement;
import ks.game.mapentities_shared;
import :animating;
import :breakable;
import :brush;
import :combat_character;
import :cstrike15.bot.bot;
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

// The entity classes of world.cpp (their members are defined there), visible to :entity_kinds.

class CInfoGameEventProxy : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CInfoGameEventProxy > m_kindStamp{ this };
public:
	~CInfoGameEventProxy();
private:
private:
	[[= ks::reflect::Key{ .name = "event_name" } ]] string_t	m_iszEventName;
	[[= ks::reflect::Key{ .name = "range" } ]] float		m_flRange;
	[[= ks::reflect::Key{ .name = "StartDisabled" } ]] bool		m_bDisabled;

public:
	DECLARE_CLASS( CInfoGameEventProxy, CPointEntity );

	void Spawn_Impl();
	int UpdateTransmitState_Impl();
	[[= ks::reflect::Input{ .name = "GenerateGameEvent", .type = FIELD_VOID } ]] void InputGenerateGameEvent( inputdata_t &inputdata );

	[[= ks::reflect::Input{ .name = "Enable", .type = FIELD_VOID } ]] void InputEnable( inputdata_t &inputdata ) { m_bDisabled = false; }
	[[= ks::reflect::Input{ .name = "Disable", .type = FIELD_VOID } ]] void InputDisable( inputdata_t &inputdata ) { m_bDisabled = true; }

	static bool GameEventProxyCallback( CBaseEntity *pProxy, CBasePlayer *pViewingPlayer );
	static bool GameEventProxyEvaluator( CBaseEntity *pProxy, CBasePlayer *pViewingPlayer );

	DECLARE_DATADESC();
};

class CDecal : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CDecal > m_kindStamp{ this };
public:
	~CDecal();
private:
public:
	DECLARE_CLASS( CDecal, CPointEntity );

	void	Spawn_Impl( void );
	using BaseClass::KeyValue_Impl;
	bool	KeyValue_Impl( const char *szKeyName, const char *szValue );

	// Need to apply static decals here to get them into the signon buffer for the server appropriately
	void Activate_Impl();

	void	TriggerDecal( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );

	// Input handlers.
	[[= ks::reflect::Input{ .name = "Activate", .type = FIELD_VOID } ]] void	InputActivate( inputdata_t &inputdata );

	CBaseEntity *GetDecalEntityAndPosition( Vector *pPosition, bool bStatic );

	DECLARE_DATADESC();

public:
	int		m_nTexture;
	[[= ks::reflect::Key{ .name = "LowPriority" } ]] bool	m_bLowPriority;
	[[= ks::reflect::Key{ .name = "ApplyEntity" } ]] string_t m_entityName;

private:

	void	StaticDecal( void );
};

class CProjectedDecal : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CProjectedDecal > m_kindStamp{ this };
public:
	~CProjectedDecal();
private:
public:
	DECLARE_CLASS( CProjectedDecal, CPointEntity );

	void	Spawn_Impl( void );
	using BaseClass::KeyValue_Impl;
	bool	KeyValue_Impl( const char *szKeyName, const char *szValue );

	// Need to apply static decals here to get them into the signon buffer for the server appropriately
	void Activate_Impl();

	void	TriggerDecal( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );

	// Input handlers.
	[[= ks::reflect::Input{ .name = "Activate", .type = FIELD_VOID } ]] void	InputActivate( inputdata_t &inputdata );

	DECLARE_DATADESC();

public:
	int		m_nTexture;
	[[= ks::reflect::Key{ .name = "Distance" } ]] float	m_flDistance;

private:
	void	ProjectDecal( CRecipientFilter& filter );

	void	StaticDecal( void );
};

class CTraceFilterValidForDecal : public CTraceFilterSimple
{
public:
	~CTraceFilterValidForDecal();
private:
public:
	CTraceFilterValidForDecal(const IHandleEntity *passentity, int collisionGroup );

	bool ShouldHitEntity( IHandleEntity *pServerEntity, int contentsMask )
	{
		static const char *ppszIgnoredClasses[] = 
		{
			"weapon_*",
			"item_*",
			"prop_ragdoll",
			"prop_dynamic",
			"prop_dynamic_glow",
			"prop_static",
			"prop_physics",
			"npc_bullseye",  // Tracker 15335
		};

		CBaseEntity *pEntity = EntityFromEntityHandle( pServerEntity );

		// Tracker 15335:  Never impact decals against entities which are not rendering, either.
		if ( pEntity->IsEffectActive( EF_NODRAW ) )
			return false;

		for ( int i = 0; i < std::size( ppszIgnoredClasses ); i++ )
		{
			if ( pEntity->ClassMatches( ppszIgnoredClasses[i] ) )
				return false;
		}

		if ( modelinfo->GetModelType( pEntity->GetModel() ) != mod_brush )
			return false;

		return CTraceFilterSimple::ShouldHitEntity( pServerEntity, contentsMask );
	}
};
