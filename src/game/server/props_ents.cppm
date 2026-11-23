// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

module;
#include "eiface.h"
#include "engine/IEngineTrace.h"
#include "engine/ivdebugoverlay.h"
#include "igameevents.h"
#include "networkvar.h"
#include "reflect.h"
#include "responserules/response_types.h"
#include "server_class.h"
#include "studio.h"
#include "usermessages_schema.h"
#include "vcollide_parse.h"
#include "vphysics/friction.h"
#include "worldsize.h"
#include "activitylist.h"
#include "ai_activity.h"
#include "baseentity.h"
#include "reflect_datamap.h"
#include "reflect_sendtable.h"
#include "shareddefs.h"
#include "util.h"
#include "reflect_annotations.h"
#include "vphysics_interface.h"
module ks.server:props_ents;

import std;
import ks.tier1.closed_set;
import std.compat;
import ks.core.basetypes;
import ks.core.cmdline;
import ks.core.dbg;
import ks.core.numeric;
import ks.core.random;
import ks.core.threadtools;
import ks.core.types;
import ks.core.vprof;
import ks.math.aabb;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.ssemath;
import ks.math.vector;
import ks.math.vmatrix;
import ks.platform;
import ks.tier1.convar;
import ks.tier1.fmtstr;
import ks.tier1.iconvar;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import ks.tier1.keyvalues;
import ks.tier1.reflect_wirevar;
import ks.tier1.registry;
import ks.tier1.strtools;
import ks.vstdlib.ikeyvaluessystem;
import ks.vstdlib.jobthread;
import ks.game.ai_activity;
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

extern ConVar sv_turbophysics;

// The entity classes of props.cpp (their members are defined there), visible to :entity_kinds.

class CEnableMotionFixup : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CEnableMotionFixup > m_kindStamp{ this };
public:
	~CEnableMotionFixup();
private:
	DECLARE_CLASS( CEnableMotionFixup, CBaseEntity );
};

class COrnamentProp : public CDynamicProp
{
	[[no_unique_address]] ks::kind_stamp< COrnamentProp > m_kindStamp{ this };
public:
	~COrnamentProp();
private:
	DECLARE_CLASS( COrnamentProp, CDynamicProp );
public:
	DECLARE_DATADESC();

	void Spawn_Impl();
	void Activate_Impl();
	void AttachTo( const char *pAttachEntity, CBaseEntity *pActivator = nullptr, CBaseEntity *pCaller = nullptr );
	void DetachFromOwner();

	// Input handlers
	[[= ks::reflect::Input{ .name = "SetAttached", .type = FIELD_STRING } ]] void InputSetAttached( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Detach", .type = FIELD_VOID } ]] void InputDetach( inputdata_t &inputdata );

private:
	[[= ks::reflect::Key{ .name = "InitialOwner" } ]] string_t	m_initialOwner;
};

class CPhysSphere : public CPhysicsProp
{
	[[no_unique_address]] ks::kind_stamp< CPhysSphere > m_kindStamp{ this };
public:
	~CPhysSphere();
private:
	DECLARE_CLASS( CPhysSphere, CPhysicsProp );
public:
	bool OverridePropdata_Impl() { return true; }
	bool CreateVPhysics_Impl()
	{
		SetSolid( SOLID_BBOX );
		SetCollisionBounds( -Vector(12,12,12), Vector(12,12,12) );
		objectparams_t params = g_PhysDefaultObjectParams;
		params.pGameData = static_cast<void *>(this);
		IPhysicsObject *pPhysicsObject = physenv->CreateSphereObject( 12, 0, GetAbsOrigin(), GetAbsAngles(), &params, false );
		if ( pPhysicsObject )
		{
			VPhysicsSetObject( pPhysicsObject );
			SetMoveType( MOVETYPE_VPHYSICS );
			pPhysicsObject->Wake();
		}
	
		return true;
	}
};

class CPhysBoxMultiplayer : public CPhysBox, public IMultiplayerPhysics
{
	[[no_unique_address]] ks::kind_stamp< CPhysBoxMultiplayer > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	CPhysBoxMultiplayer();
private:
public:
	~CPhysBoxMultiplayer();
private:
	[[= ks::reflect::NetTable{ .name = "DT_PhysBoxMultiplayer" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CPhysBoxMultiplayer, CPhysBox );

	int GetMultiplayerPhysicsMode_Impl() {
		return m_iPhysicsMode;
	}

	float GetMass_Impl() {
		return m_fMass;
	}

	bool IsAsleep_Impl() {
		return VPhysicsGetObject()->IsAsleep();
	}

	[[= ks::reflect::Net{ .bits = 1, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_iPhysicsMode{ this };	// One of the PHYSICS_MULTIPLAYER_ defines.	
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_fMass{ this };

	DECLARE_SERVERCLASS();

	void Activate_Impl()
	{
		BaseClass::Activate_Impl();
		SetCollisionGroup( COLLISION_GROUP_PUSHAWAY );
		m_fMass = VPhysicsGetObject()->GetMass();
	}
};

class CPhysicsPropMultiplayer : public CPhysicsProp, public IMultiplayerPhysics
{
	[[no_unique_address]] ks::kind_stamp< CPhysicsPropMultiplayer > m_kindStamp{ this };
public:
	~CPhysicsPropMultiplayer();
private:
	[[= ks::reflect::NetTable{ .name = "DT_PhysicsPropMultiplayer" } ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CPhysicsPropMultiplayer, CPhysicsProp );

	[[= ks::reflect::Net{ .bits = 2, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Key{ .name = "physicsmode" } ]] ks::net::var< int > m_iPhysicsMode{ this };	// One of the PHYSICS_MULTIPLAYER_ defines.	
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_fMass{ this };

	DECLARE_SERVERCLASS();
	DECLARE_DATADESC();

   	CPhysicsPropMultiplayer()
	{
		m_iPhysicsMode = PHYSICS_MULTIPLAYER_AUTODETECT;
		m_usingCustomCollisionBounds = false;
	}public:
	

// IBreakableWithPropData:
	void SetPhysicsMode_Impl(int iMode)
	{
		m_iPhysicsMode = iMode;
	}
private:public:
	

	int		GetPhysicsMode_Impl() { return m_iPhysicsMode; }
public: // the entity dispatch calls the _Impl members

// IMultiplayerPhysics:
	int		GetMultiplayerPhysicsMode_Impl() { return m_iPhysicsMode; }
	float	GetMass_Impl() { return m_fMass; }
	bool	IsAsleep_Impl() { return !m_bAwake; }

	bool	IsDebris( void )			{ return ( ( m_spawnflags & SF_PHYSPROP_DEBRIS ) != 0 ); }

	void VPhysicsUpdate_Impl( IPhysicsObject *pPhysics )
	{
		BaseClass::VPhysicsUpdate_Impl( pPhysics );

		if ( sv_turbophysics.GetBool() )
		{
			// If the object is set to debris, don't let turbo physics change it.
			if ( IsDebris() )
				return;

			if ( m_bAwake )
			{
				SetCollisionGroup( COLLISION_GROUP_PUSHAWAY );
			}
			else if ( m_iPhysicsMode == PHYSICS_MULTIPLAYER_NON_SOLID )
			{
				SetCollisionGroup( COLLISION_GROUP_DEBRIS );
			}
			else
			{
				SetCollisionGroup( COLLISION_GROUP_NONE );
			}
		}
	}

	void Spawn_Impl( void )
	{
		BaseClass::Spawn_Impl();

		if ( IsMarkedForDeletion() )
			return;

		// if no physicsmode was defined by .QC or propdata.txt, 
		// use auto detect based on size & mass
		if ( m_iPhysicsMode == PHYSICS_MULTIPLAYER_AUTODETECT )
		{
			if ( VPhysicsGetObject() )
			{
				m_iPhysicsMode = GetAutoMultiplayerPhysicsMode( 
					CollisionProp()->OBBSize(), VPhysicsGetObject()->GetMass() );
			}
			else
			{
				UTIL_Remove( this );
				return;
			}
		}

		// check if map maker overrides physics mode to force a server-side entity
		if ( GetSpawnFlags() & SF_PHYSPROP_FORCE_SERVER_SIDE )
		{
			SetPhysicsMode( PHYSICS_MULTIPLAYER_NON_SOLID );
		}

		if ( m_iPhysicsMode == PHYSICS_MULTIPLAYER_CLIENTSIDE )
		{
			if ( engine->IsInEditMode() )
			{
				// in map edit mode always spawn as server phys prop
				SetPhysicsMode( PHYSICS_MULTIPLAYER_NON_SOLID );
			}
			else
			{
				// don't spawn clientside props on server
				UTIL_Remove( this );
				return;
			}
			
		}

		if ( GetCollisionGroup() == COLLISION_GROUP_NONE )
			SetCollisionGroup( COLLISION_GROUP_PUSHAWAY );

		// Items marked as debris should be set as such.
		if ( IsDebris() )
		{
			SetCollisionGroup( COLLISION_GROUP_DEBRIS );
		}

		m_fMass = VPhysicsGetObject()->GetMass();

		// VPhysicsGetObject() is NULL on the client, which prevents the client from finding a decent
		// AABB surrounding the collision bounds.  If we've got a VPhysicsGetObject()->GetCollide(), we'll
		// grab it's unrotated bounds and use it to calculate our collision surrounding bounds.  This
		// can end up larger than the CollisionProp() would have calculated on its own, but it'll be
		// identical on the client and the server.
		m_usingCustomCollisionBounds = false;
		if ( ( GetSolid() == SOLID_VPHYSICS ) && ( GetMoveType() == MOVETYPE_VPHYSICS ) )
		{
			IPhysicsObject *pPhysics = VPhysicsGetObject();
			if ( pPhysics && pPhysics->GetCollide() )
			{
				physcollision->CollideGetAABB( &m_collisionMins.GetForModify(), &m_collisionMaxs.GetForModify(), pPhysics->GetCollide(), vec3_origin, vec3_angle );
				CollisionProp()->SetSurroundingBoundsType( USE_GAME_CODE );
				m_usingCustomCollisionBounds = true;
			}
		}
	}

	void ComputeWorldSpaceSurroundingBox_Impl( Vector *mins, Vector *maxs )
	{
		contract_assert( m_usingCustomCollisionBounds );
		contract_assert( mins != nullptr && maxs != nullptr );
		if ( !mins || !maxs )
			return;

		// Take our saved collision bounds, and transform into world space
		TransformAABB( EntityToWorldTransform(), m_collisionMins, m_collisionMaxs, *mins, *maxs );
	}

private:
	bool m_usingCustomCollisionBounds;
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_collisionMins{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_collisionMaxs{ this };
};

class CPhysicsPropRespawnable : public CPhysicsProp
{
	[[no_unique_address]] ks::kind_stamp< CPhysicsPropRespawnable > m_kindStamp{ this };
public:
	~CPhysicsPropRespawnable();
private:
	DECLARE_CLASS( CPhysicsPropRespawnable, CPhysicsProp );
	DECLARE_DATADESC();

public:

	CPhysicsPropRespawnable();

	void Spawn_Impl( void );
	void Event_Killed_Impl( const CTakeDamageInfo &info );

	void	Materialize( void );

private:

	Vector m_vOriginalSpawnOrigin;
	QAngle m_vOriginalSpawnAngles;

	Vector m_vOriginalMins;
	Vector m_vOriginalMaxs;

	[[= ks::reflect::Key{ .name = "RespawnTime" } ]] float m_flRespawnTime;
};

class CBreakModelsPrecached : public CAutoGameSystem
{
public:
	~CBreakModelsPrecached();
private:
public:
	CBreakModelsPrecached();

	bool IsInList( string_t modelName, int *iBreakableCount )
	{
		auto iEntry = m_modelList.find( modelName.ToCStr() );
		if ( iEntry != m_modelList.end() )
		{
			*iBreakableCount = iEntry->second;
			return true;
		}

		return false;
	}

	void AddToList( string_t modelName, int iBreakableCount )
	{
		m_modelList.emplace( modelName.ToCStr(), iBreakableCount );
	}

	void LevelShutdownPostEntity_Impl()
	{
		m_modelList.clear();
	}

private:
	// Pooled model name -> breakable count; pooled strings compare by address.
	std::map<const char *, int>	m_modelList;
};
