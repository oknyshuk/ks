// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

module;
#include "eiface.h"
#include "networkvar.h"
#include "vphysics_interface.h"
#include "shareddefs.h"
#include "bone_accessor.h"
#include "bone_setup.h"
#include "reflect.h"
#include "responserules/response_types.h"
#include "server_class.h"
#include "vphysics/constraints.h"
#include "ai_criteria.h"
#include "baseentity.h"
#include "reflect_datamap.h"
#include "reflect_sendtable.h"
#include "util.h"
#include "studio.h"
#include "model_types.h"
#include "tier2/resourceprecacher.h"
#include "tier2/tier2_logging.h"
#include "vcollide_parse.h"
#include "vphysics/friction.h"
#include "vphysics/object_hash.h"
module ks.server:physics_2_ents;

import std;
import ks.tier1.closed_set;
import std.compat;
import ks.core.basetypes;
import ks.core.dbg;
import ks.core.vprof;
import ks.game.vphysicsupdateai;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.ssemath;
import ks.math.vector;
import ks.platform;
import ks.tier1.convar;
import ks.tier1.fixed_pool;
import ks.tier1.iconvar;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import ks.tier1.reflect_wirevar;
import ks.tier1.registry;
import ks.tier1.strtools;
import ks.vstdlib.callqueue;
import ks.game.shareddefs;
import ks.game.gamemovement;
import ks.game.mapentities_shared;
import ks.core.platform;
import ks.core.threadtools;
import ks.math.aabb;
import ks.math.transform;
import ks.math.vmatrix;
import ks.tier1.fmtstr;
import ks.tier1.keyvalues;
import ks.game.ai_activity;
import ks.core.scratcharena;
import :animating;
import :breakable;
import :brush;
import :combat_character;
import :core_types;
import :cstrike15.bot.bot;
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

struct watcher_t
{
	EHANDLE				hWatcher;
	IWatcherCallback	*pWatcherCallback;
};

class CWatcherList
{
public:
	void NotifyPositionChanged( CBaseEntity *pEntity );
	void NotifyVPhysicsStateChanged( IPhysicsObject *pPhysics, CBaseEntity *pEntity, bool bAwake );

	void AddToList( CBaseEntity *pWatcher );
	void RemoveWatcher( CBaseEntity *pWatcher );

private:
	int GetCallbackObjects( IWatcherCallback **pList, int listMax );

	std::vector<watcher_t>::iterator Find( CBaseEntity *pEntity );
	std::vector<watcher_t> m_list;
};


// The entity classes of physics_2.cpp (their members are defined there), visible to :entity_kinds.

class CRagdollPropAttached : public CRagdollProp
{
	[[no_unique_address]] ks::kind_stamp< CRagdollPropAttached > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_Ragdoll_Attached" } ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CRagdollPropAttached, CRagdollProp );
public:

	CRagdollPropAttached()
	{
		m_bShouldDetach = false;
	}

	~CRagdollPropAttached()
	{
		physenv->DestroyConstraint( m_pAttachConstraint );
		m_pAttachConstraint = nullptr;
	}

	void InitRagdollAttached( IPhysicsObject *pAttached, const Vector &forceVector, int forceBone, matrix3x4_t *pPrevBones, matrix3x4_t *pBoneToWorld, float dt, int collisionGroup, CBaseAnimating *pFollow, int boneIndexRoot, const Vector &boneLocalOrigin, int parentBoneAttach, const Vector &worldAttachOrigin );
	void DetachOnNextUpdate();
	void VPhysicsUpdate_Impl( IPhysicsObject *pPhysics );

	DECLARE_SERVERCLASS();

private:
	void Detach();
	[[= ks::reflect::Net{ .bits = MAXSTUDIOBONEBITS, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_boneIndexAttached{ this };
	[[= ks::reflect::Net{ .bits = RAGDOLL_INDEX_BITS, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_ragdollAttachedObjectIndex{ this };
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_attachmentPointBoneSpace{ this };
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_attachmentPointRagdollSpace{ this };
	bool		m_bShouldDetach;
	IPhysicsConstraint	*m_pAttachConstraint;
};

class CDataObjectAccessSystem : public CAutoGameSystem
{
public:
	~CDataObjectAccessSystem();
private:
public:

	enum
	{
		MAX_ACCESSORS = 32,
	};

	CDataObjectAccessSystem();

	bool Init_Impl()
	{
		AddDataAccessor( TOUCHLINK, CEntityDataInstantiator::Make< touchlink_t >() );
		AddDataAccessor( GROUNDLINK, CEntityDataInstantiator::Make< groundlink_t >() );
		AddDataAccessor( STEPSIMULATION, CEntityDataInstantiator::Make< StepSimulationData >() );
		AddDataAccessor( MODELSCALE, CEntityDataInstantiator::Make< ModelScale >() );
		AddDataAccessor( POSITIONWATCHER, CEntityDataInstantiator::Make< CWatcherList >() );
		AddDataAccessor( PHYSICSPUSHLIST, CEntityDataInstantiator::Make< physicspushlist_t >() );
		AddDataAccessor( VPHYSICSUPDATEAI, CEntityDataInstantiator::Make< vphysicsupdateai_t >() );
		AddDataAccessor( VPHYSICSWATCHER, CEntityDataInstantiator::Make< CWatcherList >() );
		
		return true;
	}

	void Shutdown_Impl()
	{
		for ( int i = 0; i < MAX_ACCESSORS; i++ )
		{
			delete m_Accessors[ i ];
			m_Accessors[ i ]  = 0;
		}
	}

	void *GetDataObject( int type, const CBaseEntity *instance )
	{
		if ( !IsValidType( type ) )
		{
			contract_assert( !"Bogus type" );
			return nullptr;
		}
		return m_Accessors[ type ]->GetDataObject( instance );
	}

	void *CreateDataObject( int type, CBaseEntity *instance )
	{
		if ( !IsValidType( type ) )
		{
			contract_assert( !"Bogus type" );
			return nullptr;
		}

		return m_Accessors[ type ]->CreateDataObject( instance );
	}

	void DestroyDataObject( int type, CBaseEntity *instance )
	{
		if ( !IsValidType( type ) )
		{
			contract_assert( !"Bogus type" );
			return;
		}

		m_Accessors[ type ]->DestroyDataObject( instance );
	}

private:

	bool IsValidType( int type ) const
	{
		if ( type < 0 || type >= MAX_ACCESSORS )
			return false;

		if ( m_Accessors[ type ] == nullptr )
			return false;
		return true;
	}

	void AddDataAccessor( int type, CEntityDataInstantiator *instantiator )
	{
		if ( type < 0 || type >= MAX_ACCESSORS )
		{
			contract_assert( !"AddDataAccessor with out of range type!!!\n" );
			return;
		}

		contract_assert( instantiator );

		if ( m_Accessors[ type ] != nullptr )
		{
			contract_assert( !"AddDataAccessor, duplicate adds!!!\n" );
			return;
		}

		m_Accessors[ type ] = instantiator;
	}

	CEntityDataInstantiator *m_Accessors[ MAX_ACCESSORS ];
};
