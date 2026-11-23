// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2008 Valve Corporation

module;
#include "datamap.h"
#include "networkvar.h"
#include "dt_send.h"
#include "eiface.h"
#include "iclientunknown.h"
#include "reflect.h"
#include "vphysics_interface.h"
#include "worldsize.h"
#include "reflect_datamap.h"
#include "reflect_sendtable.h"
#include "dt_recv.h"
#include "reflect_annotations.h"
#include "predictable_entity.h"
#include "igameevents.h"
#include "responserules/response_types.h"
#include "server_class.h"
#include "studio.h"
#include "baseentity.h"
#include "shareddefs.h"
#include "util.h"
#include "declare_class.h"
module ks.server:coerciblevariant_ents;

import std;
import ks.tier1.closed_set;
import std.compat;
import ks.platform;
import ks.tier1.reflect_wirevar;
import ks.tier1.strtools;
import ks.game.shareddefs;
import ks.game.mapentities_shared;
import ks.core.basetypes;
import ks.core.numeric;
import ks.core.platform;
import ks.core.threadtools;
import ks.core.tslist;
import ks.math.aabb;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.ssemath;
import ks.math.vector;
import ks.math.vmatrix;
import ks.math.transform;
import ks.tier1.interfaces;
import ks.game.gamemovement;
import ks.core.dbg;
import ks.tier1.convar;
import ks.tier1.createinterface;
import ks.tier1.registry;
import ks.tier1.iconvar;
import ks.tier1.vector_ops;
import ks.game.ai_activity;
import ks.core.types;
import ks.math.vector2d;
import ks.tier1.exprevaluator;
import ks.core.vprof;
import ks.tier1.intern_pool;
import ks.tier1.keyvalues;
import ks.tier1.map_ops;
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

struct visibility_target_t
{
	EHANDLE						entity;
	float						minDistSqr;
	int							memory;// A bit vector that remembers which clients have seen this thing already.
	bool						bNotVisibleThroughGlass;
	VisibilityMonitorCallback	pfnCallback;
	VisibilityMonitorEvaluator  pfnEvaluator;
};

// The entity classes of coerciblevariant.cpp (their members are defined there), visible to :entity_kinds.

class CColorCorrectionVolume : public CBaseTrigger
{
	[[no_unique_address]] ks::kind_stamp< CColorCorrectionVolume > m_kindStamp{ this };
public:
	~CColorCorrectionVolume();
private:
	[[= ks::reflect::NetTable{ .name = "DT_ColorCorrectionVolume", .base = false } ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CColorCorrectionVolume, CBaseTrigger );
public:
	DECLARE_SERVERCLASS();
	DECLARE_DATADESC();

	CColorCorrectionVolume();

	void Spawn_Impl( void );
	using BaseClass::KeyValue_Impl;
	bool KeyValue_Impl( const char *szKeyName, const char *szValue );
	int  UpdateTransmitState_Impl();

	void ThinkFunc();

	bool PassesTriggerFilters_Impl(CBaseEntity *pOther);
	void StartTouch_Impl( CBaseEntity *pEntity );
	void EndTouch_Impl( CBaseEntity *pEntity );

	int	ObjectCaps_Impl( void ) { return BaseClass::ObjectCaps_Impl() & ~FCAP_ACROSS_TRANSITION; }
	
	// Inputs
	[[= ks::reflect::Input{ .name = "Enable", .type = FIELD_VOID } ]] void	InputEnable_Impl( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Disable", .type = FIELD_VOID } ]] void	InputDisable_Impl( inputdata_t &inputdata );

private:

	[[= ks::reflect::Key{ .name = "enabled" } ]] bool		m_bEnabled;
	[[= ks::reflect::Key{ .name = "StartDisabled" } ]] bool		m_bStartDisabled;

	[[= ks::reflect::Net{ .bits = 32 } ]] ks::net::var< float > m_Weight{ this };
	[[= ks::reflect::Key{ .name = "maxweight" } ]] ks::net::var< float > m_MaxWeight{ this }; 
	[[= ks::reflect::Net{} ]] ks::net::string< MAX_PATH > m_lookupFilename{ this };

	float		m_LastEnterWeight;
	float		m_LastEnterTime;

	float		m_LastExitWeight;
	float		m_LastExitTime;

	[[= ks::reflect::Key{ .name = "fadeDuration" } ]] float		m_FadeDuration;
};

class CTargetCDAudioRep : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CTargetCDAudioRep > m_kindStamp{ this };
public:
	~CTargetCDAudioRep();
private:
public:
	DECLARE_CLASS( CTargetCDAudioRep, CPointEntity );

	[[= ks::reflect::Input{ .name = "ChangeCDTrack", .type = FIELD_VOID } ]] void InputChangeCDTrack( inputdata_t &inputdata );
	
	DECLARE_DATADESC();

private:
	[[= ks::reflect::Key{ .name = "track" } ]] int m_iTrack;  // CD track to change to when fired
};

class CTargetChangeGravity : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CTargetChangeGravity > m_kindStamp{ this };
public:
	~CTargetChangeGravity();
private:
public:
	DECLARE_CLASS( CTargetChangeGravity, CPointEntity );

	DECLARE_DATADESC();

	[[= ks::reflect::Input{ .name = "ChangeGrav", .type = FIELD_VOID } ]] void InputChangeGrav( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "ResetGrav", .type = FIELD_VOID } ]] void InputResetGrav( inputdata_t &inputdata );

	[[= ks::reflect::Key{ .name = "gravity" } ]] int m_iGravity;

	int m_iOldGrav;
};

class CDirtySpatialPartitionEntityList : public CAutoGameSystem
{
public:
	CDirtySpatialPartitionEntityList( char const *name );

	// Members of IGameSystem
	bool Init_Impl();
	void Shutdown_Impl();
	void LevelShutdownPostEntity_Impl();

	// The partition query callbacks (installed as an IPartitionQueryCallback handle to this)
	void OnPreQuery( SpatialPartitionListMask_t listMask );
	void OnPostQuery( SpatialPartitionListMask_t listMask );

	void AddEntity( CBaseEntity *pEntity );
	
	~CDirtySpatialPartitionEntityList();
	void LockPartitionForRead()
	{
		int nThreadId = g_nThreadID;
		if ( m_nReadLockCount[nThreadId] == 0 )
		{
			m_partitionMutex.lock_shared();
		}
		m_nReadLockCount[nThreadId]++;
	}
	void UnlockPartitionForRead()
	{
		int nThreadId = g_nThreadID;
		m_nReadLockCount[nThreadId]--;
		if ( m_nReadLockCount[nThreadId] == 0 )
		{
			m_partitionMutex.unlock_shared();
		}
	}

private:
	CTSListWithFreeList<CBaseHandle> m_DirtyEntities;
	std::shared_mutex	 m_partitionMutex;
	int			 m_partitionWriteId;
	int m_nReadLockCount[MAX_THREADS_SUPPORTED];
};

class CVisibilityMonitor : public CAutoGameSystemPerFrame
{
public:
	~CVisibilityMonitor();
private:
public:
	CVisibilityMonitor( char const *name );

	// Methods of IGameSystem
	char const *Name_Impl() { return "VisibilityMonitor"; }

	bool Init_Impl();
	void FrameUpdatePostEntityThink_Impl();
	bool EntityIsVisibleToPlayer( const visibility_target_t &target, CBasePlayer *pPlayer, int *numTraces );
	void Shutdown_Impl();

	void LevelInitPreEntity_Impl();
	void LevelInitPostEntity_Impl();
	void LevelShutdownPreEntity_Impl();

	// Visibility Monitor Methods
	void AddEntity( CBaseEntity *pEntity, float flMinDist, VisibilityMonitorCallback pfnCallback, VisibilityMonitorEvaluator pfnEvaluator, bool bNotVisibleThroughGlass = false );
	void RemoveEntity( CBaseEntity *pEntity );

	bool IsTrackingEntity( CBaseEntity *pEntity );

private:
	std::vector< visibility_target_t >	m_Entities;
	float								m_flPollFrequency;
	float								m_flTimeNextPoll;

	int									m_iMaxTracesPerThink;
	int									m_iMaxEntitiesPerThink;

	int									m_iStartElement;
};

class CDecalEmitterSystem : public CAutoGameSystem
{
public:
	~CDecalEmitterSystem();
private:
public:
	CDecalEmitterSystem( char const *name );

	bool		Init_Impl();
	void		Shutdown_Impl();
	void		LevelInitPreEntity_Impl();

	// Public interface
	int			GetDecalIndexForName( char const *decalname );
	char const *TranslateDecalForGameMaterial( char const *decalName, unsigned char gamematerial );

private:
	char const		*ImpactDecalForGameMaterial( int gamematerial );
	void			LoadDecalsFromScript( char const *filename );
	void			Clear();

	struct DecalListEntry
	{
		DecalListEntry()
		{
			precache_index	= -1;
			weight			= 1.0f;
		}

		std::string_view	name;	// view into m_DecalFileNames
		int			precache_index;
		float		weight;
	};

	struct DecalEntry
	{
		DecalEntry()
		{
		}

		DecalEntry( const DecalEntry& src )
		{
			int c = std::ssize( src.indices );
			for ( int i = 0; i < c; i++ )
			{
				indices.push_back( src.indices[ i ] );
			}
		}

		DecalEntry& operator = ( const DecalEntry& src )
		{
			if ( this == &src )
				return *this;

			int c = std::ssize( src.indices );
			for ( int i = 0; i < c; i++ )
			{
				indices.push_back( src.indices[ i ] );
			}

			return *this;
		}

		std::vector< int >	indices;
	};

	std::vector< DecalListEntry >	m_AllDecals;
	ks::idict< DecalEntry >			m_Decals;
	ks::intern_pool					m_DecalFileNames;
	// Game material -> its decal in m_Decals; both are only cleared together.
	ks::idict< ks::idict< DecalEntry >::const_iterator >	m_GameMaterialTranslation;
};

extern CDecalEmitterSystem *decalsystem;
