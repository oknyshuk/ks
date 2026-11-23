// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

module;
#include "bone_setup.h"
#include "declare_class.h"
#include "eiface.h"
#include "model_types.h"
#include "networkvar.h"
#include "reflect.h"
#include "responserules/response_types.h"
#include "server_class.h"
#include "vcollide_parse.h"
#include "vphysics/constraints.h"
#include "worldsize.h"
#include "baseentity.h"
#include "reflect_datamap.h"
#include "reflect_sendtable.h"
#include "util.h"
#include "studio.h"
#include "vphysics_interface.h"
module ks.server:physobj_ents;

import std;
import ks.tier1.closed_set;
import ks.core.basetypes;
import ks.core.dbg;
import ks.core.threadtools;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.vector;
import ks.platform;
import ks.tier1.convar;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import ks.tier1.reflect_wirevar;
import ks.tier1.registry;
import ks.tier1.strtools;
import ks.game.shareddefs;
import ks.game.gamemovement;
import ks.game.mapentities_shared;
import :animating;
import :breakable;
import :brush;
import :combat_character;
import :core_types;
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

// The entity classes of physobj.cpp (their members are defined there), visible to :entity_kinds.

class CPhysicsSpring : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CPhysicsSpring > m_kindStamp{ this };
	DECLARE_CLASS( CPhysicsSpring, CBaseEntity );
public:
	CPhysicsSpring();
	~CPhysicsSpring();

	void	Spawn_Impl( void );
	void	Activate_Impl( void );

	// Inputs
	[[= ks::reflect::Input{ .name = "SetSpringConstant", .type = FIELD_FLOAT } ]] void InputSetSpringConstant( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetSpringDamping", .type = FIELD_FLOAT } ]] void InputSetSpringDamping( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetSpringLength", .type = FIELD_FLOAT } ]] void InputSetSpringLength( inputdata_t &inputdata );

	// Debug
	int		DrawDebugTextOverlays_Impl(void);
	void	DrawDebugGeometryOverlays_Impl(void);

	void GetSpringObjectConnections( string_t nameStart, string_t nameEnd, IPhysicsObject **pStart, IPhysicsObject **pEnd );
	void NotifySystemEvent_Impl( CBaseEntity *pNotify, notify_system_event_t eventType, const notify_system_event_params_t &params );
	IPhysicsObject *GetStartObject() { return m_pSpring ? m_pSpring->GetStartObject() : nullptr; }
	IPhysicsObject *GetEndObject() { return m_pSpring ? m_pSpring->GetEndObject() : nullptr; }

	DECLARE_DATADESC();

private:	
	IPhysicsSpring		*m_pSpring;
	bool			m_isLocal;

	// These are "template" values used to construct the spring.  After creation, they are not needed
	[[= ks::reflect::Key{ .name = "constant" } ]] float			m_tempConstant;
	[[= ks::reflect::Key{ .name = "length" } ]] float			m_tempLength;	// This is the "ideal" length of the spring, not the length it is currently stretched to.
	[[= ks::reflect::Key{ .name = "damping" } ]] float			m_tempDamping;
	[[= ks::reflect::Key{ .name = "relativedamping" } ]] float			m_tempRelativeDamping;

	[[= ks::reflect::Key{ .name = "attach1" } ]] string_t		m_nameAttachStart;
	[[= ks::reflect::Key{ .name = "attach2" } ]] string_t		m_nameAttachEnd;
	Vector			m_start;
	[[= ks::reflect::As{ FIELD_POSITION_VECTOR } ]] [[= ks::reflect::Key{ .name = "springaxis" } ]] Vector			m_end;
	unsigned int 	m_teleportTick;
};

class CSimplePhysicsBrush : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CSimplePhysicsBrush > m_kindStamp{ this };
public:
	~CSimplePhysicsBrush();
private:
	DECLARE_CLASS( CSimplePhysicsBrush, CBaseEntity );
public:
	void Spawn_Impl()
	{
		SetModel( STRING( GetModelName() ) );
		SetMoveType( MOVETYPE_VPHYSICS );
		SetSolid( SOLID_VPHYSICS );
		m_takedamage = DAMAGE_EVENTS_ONLY;
	}
};

class CSimplePhysicsProp : public CBaseProp
{
	[[no_unique_address]] ks::kind_stamp< CSimplePhysicsProp > m_kindStamp{ this };
public:
	~CSimplePhysicsProp();
private:
	DECLARE_CLASS( CSimplePhysicsProp, CBaseProp );

public:
	void Spawn_Impl()
	{
		BaseClass::Spawn_Impl();
		SetMoveType( MOVETYPE_VPHYSICS );
		SetSolid( SOLID_VPHYSICS );
		m_takedamage = DAMAGE_EVENTS_ONLY;
	}

	int ObjectCaps_Impl()
	{ 
		int caps = BaseClass::ObjectCaps_Impl() | FCAP_WCEDIT_POSITION;

		if ( CBasePlayer::CanPickupObject( this, 35, 128 ) )
		{
			caps |= FCAP_IMPULSE_USE;
		}

		return caps;
	}

	void Use_Impl( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value )
	{
		CBasePlayer *pPlayer = ToBasePlayer( pActivator );
		if ( pPlayer )
		{
			pPlayer->PickupObject( this );
		}
	}
};

class CPhysConvert : public CLogicalEntity
{
	[[no_unique_address]] ks::kind_stamp< CPhysConvert > m_kindStamp{ this };
public:
	~CPhysConvert();
private:
	DECLARE_CLASS( CPhysConvert, CLogicalEntity );

public:
	CPhysConvert( void ) : m_flMassOverride( 0.0f ) {};
	[[= ks::reflect::Key{ .name = "OnConvert" } ]] COutputEvent m_OnConvert;	

	// Input handlers
	[[= ks::reflect::Input{ .name = "ConvertTarget", .type = FIELD_VOID } ]] void InputConvertTarget( inputdata_t &inputdata );

	DECLARE_DATADESC();

private:
	[[= ks::reflect::Key{ .name = "swapmodel" } ]] string_t		m_swapModel;
	[[= ks::reflect::Key{ .name = "massoverride" } ]] float			m_flMassOverride;
};

class CInfoMassCenter : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CInfoMassCenter > m_kindStamp{ this };
public:
	~CInfoMassCenter();
private:
	DECLARE_CLASS( CInfoMassCenter, CPointEntity );
public:
	void Spawn_Impl( void )
	{
		if ( m_target != NULL_STRING )
		{
			masscenteroverride_t params;
			params.SnapToPoint( m_target, GetAbsOrigin() );
			PhysSetMassCenterOverride( params );
			UTIL_Remove( this );
		}
	}
};
