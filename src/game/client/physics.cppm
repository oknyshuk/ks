// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

module;
#include <stddef.h>
#include "cdll_int.h"
#include "edict.h"
#include "engine/IEngineSound.h"
#include "vphysics/collision_set.h"
#include "vphysics/constraints.h"
#include "vphysics/friction.h"
#include "vphysics/object_hash.h"
#include "bspflags.h"
#include "const.h"
#include "vphysics_interface.h"
#include "shareddefs.h"
#include "client_class.h"
#include "reflect_recvtable.h"
#include "bone_setup.h"
#include "bspfile.h"
#include "iclientrenderable.h"
#include "model_types.h"
#include "tier2/resourceprecacher.h"
#include "vcollide_parse.h"
#include "mathlib/softbodyenvironment.h"
module ks.client:physics;

import std;
import std.compat;
import ks.core.basetypes;
import ks.core.scratcharena;
import ks.core.threadtools;
import ks.core.vprof;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.ssemath;
import ks.math.vector;
import ks.math.vmatrix;
import ks.platform;
import ks.tier1.convar;
import ks.tier1.convar_serverbounded;
import ks.tier1.iconvar;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import ks.tier1.interpolatedvar;
import ks.tier1.reflect_wirevar;
import ks.tier1.registry;
import ks.tier1.vector_ops;
import ks.game.shareddefs;
import ks.game.gamemovement;
import ks.game.mapentities_shared;
import ks.core.dbg;
import ks.core.platform;
import ks.game.vphysicsupdateai;
import ks.tier1.fixed_pool;
import ks.tier1.strtools;
import ks.vstdlib.callqueue;
import ks.tier1.keyvalues;
import :achievements_and_stats_interface;
import :animating;
import :core_types;
import :econ.econ_item_schema_minimal;
import :entity_core;
import :entity_kinds;
import :entitydatainstantiator;
import :game_system;
import :precache;

// The classes of physics.cpp that a closed set lists (a partition, so the set can see them).

class CPhysicsSystem : public CAutoGameSystemPerFrame
{
public:
	explicit CPhysicsSystem( char const *name );

	// HACKHACK: PhysicsDLLInit() is called explicitly because it requires a parameter
	bool Init_Impl();
	void Shutdown_Impl();

	// Level init, shutdown
	void LevelInitPreEntity_Impl();
	void LevelInitPostEntity_Impl();

	// The level is shutdown in two parts
	void LevelShutdownPreEntity_Impl();
	
	void LevelShutdownPostEntity_Impl();

	void AddImpactSound( void *pGameData, IPhysicsObject *pObject, int surfaceProps, int surfacePropsHit, float volume, float speed );

	void Update_Impl( float frametime );

	void PhysicsSimulate();

private:
	physicssound::soundlist_t m_impactSounds;
};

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

// The data object store of one data type, type-erased: pStore is a CEntityDataInstantiator< T >
// and the functions are its own (bound in physics.cpp, so this partition instantiates no store).
struct EntityDataAccessor
{
	void *pStore = nullptr;
	void *( *pfnGet )( void *pStore, const CBaseEntity *instance ) = nullptr;
	void *( *pfnCreate )( void *pStore, const CBaseEntity *instance ) = nullptr;
	void ( *pfnDestroy )( void *pStore, const CBaseEntity *instance ) = nullptr;
	void ( *pfnDelete )( void *pStore ) = nullptr;
};

class CDataObjectAccessSystem : public CAutoGameSystem
{
public:

	enum
	{
		MAX_ACCESSORS = 32,
	};

	CDataObjectAccessSystem();

	bool Init_Impl();	// physics.cpp
	void Shutdown_Impl();

	void *GetDataObject( int type, const CBaseEntity *instance )
	{
		if ( !IsValidType( type ) )
		{
			contract_assert( !"Bogus type" );
			return nullptr;
		}
		return m_Accessors[ type ].pfnGet( m_Accessors[ type ].pStore, instance );
	}

	void *CreateDataObject( int type, CBaseEntity *instance )
	{
		if ( !IsValidType( type ) )
		{
			contract_assert( !"Bogus type" );
			return nullptr;
		}

		return m_Accessors[ type ].pfnCreate( m_Accessors[ type ].pStore, instance );
	}

	void DestroyDataObject( int type, CBaseEntity *instance )
	{
		if ( !IsValidType( type ) )
		{
			contract_assert( !"Bogus type" );
			return;
		}

		m_Accessors[ type ].pfnDestroy( m_Accessors[ type ].pStore, instance );
	}

	// Installs the store of type T for the data type (physics.cpp).
	void SetAccessor( int type, const EntityDataAccessor &accessor );

private:

	bool IsValidType( int type ) const
	{
		if ( type < 0 || type >= MAX_ACCESSORS )
			return false;

		if ( m_Accessors[ type ].pStore == nullptr )
			return false;
		return true;
	}

	EntityDataAccessor m_Accessors[ MAX_ACCESSORS ];
};
