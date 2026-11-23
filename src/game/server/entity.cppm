// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2009 Valve Corporation
// Copyright (c) Valve Corporation

module;
#include "basehandle.h"
#include "string_t.h"
#include "bspfile.h"
#include "filesystem.h"
#include "tier2/tier2_logging.h"
#include "declare_class.h"
#include "edict.h"
#include "entity_mixins.h"
#include "server_class.h"
#include "activitylist.h"
#include "datamap.h"
#include "dt_recv.h"
#include "dt_send.h"
#include "eiface.h"
#include "iclientunknown.h"
#include "networkvar.h"
#include "reflect_annotations.h"
#include "vphysics_interface.h"
#include "predictable_entity.h"
#include "choreoactor.h"
#include "choreoscene.h"
#include "iscenetokenprocessor.h"
#include "studio.h"
#include "SoundEmitterSystem/isoundemittersystembase.h"
#include "bittools.h"
#include "worldsize.h"
#include "shareddefs.h"
#include "engine/IEngineSound.h"
#include "engine/IEngineTrace.h"
#include "engine/IStaticPropMgr.h"
#include "engine/ivdebugoverlay.h"
#include "igameevents.h"
#include "ivoiceserver.h"
#include "proto_types.h"
#include "vscript/ivscript.h"
#include "enginecallback.h"
#include "irecipientfilter.h"
#include "shake.h"
#include "util.h"
#include "vscript_game.h"
#include "responserules/response_types.h"
#include "vcollide_parse.h"
#include "videocfg/videocfg.h"
#include "ai_criteria.h"
#include "baseentity.h"
#include "iservernetworkable.h"
#include "vphysics/constraints.h"
#include "basecombatweapon_shared.h"
#include "env_debughistory.h"
#include "soundflags.h"
#include "eventlist.h"
#include "bspflags.h"
#include "networkstringtabledefs.h"
#include "ispsharedmemory.h"
#include "stringregistry.h"
#include "vphysics/vehicles.h"
#include "tier2/resourceprecacher.h"
#include "trains.h"
#include <ihltv.h>
#include <ihltvdirector.h>
#include "../../public/responserules/response_types.h"
#include "responserules/rr_speechconcept.h"
#include "ai_speech.h"
#include "const.h"
#include "baseentity_shared.h"
#include "shattersurfacetypes.h"
#include "game/server/iplayerinfo.h"
#include "input_device.h"
#include "vphysics/player_controller.h"
#include "isaverestore.h"
#include "reflect.h"
#include "reflect_datamap.h"
#include "dt_utlvector_common.h"
#include "reflect_sendtable.h"
// headers the original (pre-split) context of these declarations included
#include <stddef.h>
#include "animation.h"
#include "bone_setup.h"
#include "gamestringpool.h"
#include "props_shared.h"
#include "bone_accessor.h"
#include "vphysics/object_hash.h"
#include "rope_shared.h"

module ks.server:entity;

import ks.tier1.createinterface;
import ks.core.basetypes;
import ks.math.vector;
import std;
import ks.tier1.closed_set;
import std.compat;
import ks.core.types;
import ks.core.wchartypes;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.platform;
import ks.core.platform;
import ks.tier1.interfaces;
import ks.tier1.keyvalues;
import ks.core.threadtools;
import ks.tier1.reflect_wirevar;
import ks.core.vprof;
import ks.game.ai_activity;
import ks.math.ssequaternion;
import ks.core.dbg;
import ks.tier1.convar;
import ks.core.random;
import ks.math.ssemath;
import ks.math.vplane;
import ks.tier1.exprevaluator;
import ks.game.shareddefs;
import ks.core.color;
import ks.math.vmatrix;
import ks.tier1.icvar;
import ks.tier1.playerid;
import ks.game.entity_cast;
import ks.tier1.strtools;
import ks.game.entitycore;
import ks.game.mapentities_shared;
import ks.game.beam_flags;
import ks.tier1.fixed_pool;
import ks.tier1.envelope;
import ks.core.tslist;
import ks.tier1.bitbuf;
import ks.tier1.checksum_crc;
import ks.tier1.map_ops;
import ks.core.numeric;
import ks.game.igamemovement;
import ks.math.vector2d;
import ks.tier1.registry;
import :core_types;
import :entity_core;
import :entity_handle;
import :entity_io;
import :game_system;
import :reflect_fields;
import :shared_defs;
import :vscript_glue;

using namespace ::ks::reflect;

// Defined later in this partition, named earlier through pointers.
struct FindClosestPassableSpace_TraceAdapter_t;

extern void ResetGlobalState( void );

typedef enum { GLOBAL_OFF = 0, GLOBAL_ON = 1, GLOBAL_DEAD = 2 } GLOBALESTATE;

void		GlobalEntity_SetState( int globalIndex, GLOBALESTATE state );

void		GlobalEntity_SetMap( int globalIndex, string_t mapname );

int			GlobalEntity_Add( const char *pGlobalname, const char *pMapName, GLOBALESTATE state );

int			GlobalEntity_GetIndex( const char *pGlobalname );

GLOBALESTATE GlobalEntity_GetState( int globalIndex );

const char	*GlobalEntity_GetMap( int globalIndex );

const char	*GlobalEntity_GetName( int globalIndex );

int GlobalEntity_GetCounter( int globalIndex );

void GlobalEntity_SetCounter( int globalIndex, int counter );

int GlobalEntity_AddToCounter( int globalIndex, int delta );

int GlobalEntity_GetFlags( int globalIndex );

void GlobalEntity_SetFlags( int globalIndex, int flags );

void GlobalEntity_AddFlags( int globalIndex, int flags );

void GlobalEntity_RemoveFlags( int globalIndex, int flags );

int			GlobalEntity_GetNumGlobals( void );

void		GlobalEntity_EnableStateUpdates( bool bEnable );

inline int GlobalEntity_Add( string_t globalname, string_t mapName, GLOBALESTATE state )
{
	return GlobalEntity_Add( STRING(globalname), STRING(mapName), state );
}

inline int GlobalEntity_GetIndex( string_t globalname )
{
	return GlobalEntity_GetIndex( STRING(globalname) );
}

inline int GlobalEntity_IsInTable( string_t globalname )
{
	return GlobalEntity_GetIndex( STRING(globalname) ) >= 0 ? true : false;
}

inline int GlobalEntity_IsInTable( const char *pGlobalname )
{
	return GlobalEntity_GetIndex( pGlobalname ) >= 0 ? true : false;
}

inline void GlobalEntity_SetState( string_t globalname, GLOBALESTATE state )
{
	GlobalEntity_SetState( GlobalEntity_GetIndex( globalname ), state );
}

inline void GlobalEntity_SetMap( string_t globalname, string_t mapname )
{
	GlobalEntity_SetMap( GlobalEntity_GetIndex( globalname ), mapname );
}

inline GLOBALESTATE GlobalEntity_GetState( string_t globalname )
{
	return GlobalEntity_GetState( GlobalEntity_GetIndex( globalname ) );
}

inline GLOBALESTATE GlobalEntity_GetState( const char *pGlobalName )
{
	return GlobalEntity_GetState( GlobalEntity_GetIndex( pGlobalName ) );
}

inline int GlobalEntity_GetCounter( string_t globalname )
{
	return GlobalEntity_GetCounter( GlobalEntity_GetIndex( globalname ) );
}

inline int GlobalEntity_GetCounter( const char *pGlobalName )
{
	return GlobalEntity_GetCounter( GlobalEntity_GetIndex( pGlobalName ) );
}

inline void GlobalEntity_SetCounter( string_t globalname, int counter )
{
	GlobalEntity_SetCounter( GlobalEntity_GetIndex( globalname ), counter );
}

inline void GlobalEntity_SetCounter( const char *pGlobalName, int counter )
{
	GlobalEntity_SetCounter( GlobalEntity_GetIndex( pGlobalName ), counter );
}

inline int GlobalEntity_AddToCounter( string_t globalname, int delta )
{
	return GlobalEntity_AddToCounter( GlobalEntity_GetIndex( globalname ), delta );
}

inline int GlobalEntity_AddToCounter( const char *pGlobalName, int delta )
{
	return GlobalEntity_AddToCounter( GlobalEntity_GetIndex( pGlobalName ), delta );
}

inline int GlobalEntity_GetFlags( string_t globalname )
{
	return GlobalEntity_GetFlags( GlobalEntity_GetIndex( globalname ) );
}

inline int GlobalEntity_GetFlags( const char *pGlobalName )
{
	return GlobalEntity_GetFlags( GlobalEntity_GetIndex( pGlobalName ) );
}

inline void GlobalEntity_SetFlags( string_t globalname, int flags )
{
	GlobalEntity_SetFlags( GlobalEntity_GetIndex( globalname ), flags );
}

inline void GlobalEntity_SetFlags( const char *pGlobalName, int flags )
{
	GlobalEntity_SetFlags( GlobalEntity_GetIndex( pGlobalName ), flags );
}

inline void GlobalEntity_AddFlags( string_t globalname, int flags )
{
	GlobalEntity_AddFlags( GlobalEntity_GetIndex( globalname ), flags );
}

inline void GlobalEntity_AddFlags( const char *pGlobalName, int flags )
{
	GlobalEntity_AddFlags( GlobalEntity_GetIndex( pGlobalName ), flags );
}

inline void GlobalEntity_RemoveFlags( string_t globalname, int flags )
{
	GlobalEntity_RemoveFlags( GlobalEntity_GetIndex( globalname ), flags );
}

inline void GlobalEntity_RemoveFlags( const char *pGlobalName, int flags )
{
	GlobalEntity_RemoveFlags( GlobalEntity_GetIndex( pGlobalName ), flags );
}

inline GLOBALESTATE GlobalEntity_GetStateByIndex( int iIndex )
{
	return GlobalEntity_GetState( iIndex );
}

void ResetGlobalState( void );



int			GetAllChildren( CBaseEntity *pParent, std::vector< CBaseEntity * > &list );

bool		EntityIsParentOf( CBaseEntity *pParent, CBaseEntity *pEntity );

int			GetAllInHierarchy( CBaseEntity *pParent, std::vector< CBaseEntity * > &list );

typedef struct activityentry_s activityentry_t;

// Purpose: Hooks and classes for the support of humanoid NPCs with
//			groovy facial animation capabilities, aka, "Actors"

//-----------------------------------------------------------------------------
// CAI_BaseActor
//
// Purpose: The base class for all facially expressive NPCS.
//
//-----------------------------------------------------------------------------

class CAI_InterestTarget_t
{
public:
	enum CAI_InterestTarget_e
	{
		LOOKAT_ENTITY = 0,
		LOOKAT_POSITION, 
		LOOKAT_BOTH
	};

public:
	bool			IsThis( CBaseEntity *pThis );
	const Vector	&GetPosition( void );
	bool			IsActive( void );
	float			Interest( void );

public:
	CAI_InterestTarget_e	m_eType; // ????

	EHANDLE		m_hTarget;
	Vector		m_vecPosition;
	float		m_flStartTime;
	float		m_flEndTime;
	float		m_flRamp;
	float		m_flInterest;

	DECLARE_SIMPLE_DATADESC();
};

class CAI_InterestTarget : public std::vector< CAI_InterestTarget_t >
{
public:
	void Add( CBaseEntity *pTarget, float flImportance, float flDuration, float flRamp );
	void Add( const Vector &vecPosition, float flImportance, float flDuration, float flRamp );
	void Add( CBaseEntity *pTarget, const Vector &vecPosition, float flImportance, float flDuration, float flRamp );
	int Find( CBaseEntity *pTarget );
	
	void Cleanup( void );

private:
	void Add( CAI_InterestTarget_t::CAI_InterestTarget_e type, CBaseEntity *pTarget, const Vector &vecPosition, float flImportance, float flDuration, float flRamp );
};

//-----------------------------------------------------------------------------

// using ResponseRules::IResponseFilter;
// using ResponseRules::IResponseSystem;


//-----------------------------------------------------------------------------
// Force spatial partition updates (to avoid threading problems caused by lazy update)
//-----------------------------------------------------------------------------
void UpdateDirtySpatialPartitionEntities();

//-----------------------------------------------------------------------------
// For networking this bad boy
//-----------------------------------------------------------------------------
EXTERN_SEND_TABLE( DT_CollisionProperty );

class CBaseEntityClassList
{
public:
	// pfnLevelShutdownPostEntity: what the class list does at level shutdown (CEntityClassList empties its list)
	explicit CBaseEntityClassList( void ( *pfnLevelShutdownPostEntity )() );
	~CBaseEntityClassList();
	void LevelShutdownPostEntity() { m_pfnLevelShutdownPostEntity(); }

	CBaseEntityClassList *m_pNextClassList;

private:
	void ( *m_pfnLevelShutdownPostEntity )();
};

template< class T >
class CEntityClassList : public CBaseEntityClassList
{
public:
	CEntityClassList() : CBaseEntityClassList( [] { m_pClassList = nullptr; } ) {}

	void Insert( T *pEntity )
	{
		pEntity->m_pNext = m_pClassList;
		m_pClassList = pEntity;
	}

	void Remove( T *pEntity )
	{
		T **pPrev = &m_pClassList;
		T *pCur = *pPrev;
		while ( pCur )
		{
			if ( pCur == pEntity )
			{
				*pPrev = pCur->m_pNext;
				return;
			}
			pPrev = &pCur->m_pNext;
			pCur = *pPrev;
		}
	}

	static T *m_pClassList;
};

//-----------------------------------------------------------------------------
// Inlines.
//-----------------------------------------------------------------------------

//-----------------------------------------------------------------------------
// Common finds
//-----------------------------------------------------------------------------
// Purpose: Simple object for storing a list of objects
//-----------------------------------------------------------------------------
struct entitem_t
{
	EHANDLE hEnt;
	struct entitem_t *pNext;

	// uses pool memory
	static void* operator new( std::size_t stAllocateBlock );
	static void *operator new( std::size_t stAllocateBlock, int nBlockUse, const char *pFileName, int nLine );
	static void operator delete( void *pMem );
	static void operator delete( void *pMem, int nBlockUse, const char *pFileName, int nLine ) { operator delete( pMem ); }
};

class CEntityList
{
public:
	CEntityList();
	~CEntityList();

	int m_iNumItems;
	entitem_t *m_pItemList;	// null terminated singly-linked list

	void AddEntity( CBaseEntity * );
	void DeleteEntity( CBaseEntity * );
};

struct entitynotify_t
{
	CBaseEntity	*pNotify;
	CBaseEntity	*pWatched;
};

// The entity notification list (g_pNotify); its member functions are defined in doors.cpp
class CNotifyList
{
public:
	~CNotifyList();

	// Add notification for an entity
	void AddEntity( CBaseEntity *pNotify, CBaseEntity *pWatched );

	// Remove notification for an entity
	void RemoveEntity( CBaseEntity *pNotify, CBaseEntity *pWatched );

	// Call the named input in each entity who is watching pEvent's status
	void ReportNamedEvent( CBaseEntity *pEntity, const char *pEventName );

	// System events don't make sense as inputs, so are handled through a generic notify function
	void ReportSystemEvent( CBaseEntity *pEntity, notify_system_event_t eventType, const notify_system_event_params_t &params );

	inline void ReportDestroyEvent( CBaseEntity *pEntity )
	{
		notify_destroy_params_t destroy;
		ReportSystemEvent( pEntity, NOTIFY_EVENT_DESTROY, notify_system_event_params_t(&destroy) );
	}
	
	inline void ReportTeleportEvent( CBaseEntity *pEntity, const Vector &prevOrigin, const QAngle &prevAngles, bool physicsRotate )
	{
		notify_teleport_params_t teleport;
		teleport.prevOrigin = prevOrigin;
		teleport.prevAngles = prevAngles;
		teleport.physicsRotate = physicsRotate;
		ReportSystemEvent( pEntity, NOTIFY_EVENT_TELEPORT, notify_system_event_params_t(&teleport) );
	}
	
	// Remove this entity from the notify list
	void ClearEntity( CBaseEntity *pNotify );

	// entity listener (gEntList.AddListenerEntity)
	void OnEntityCreated( CBaseEntity *pEntity );
	void OnEntityDeleted( CBaseEntity *pEntity );

	// Called from CEntityListSystem
	void LevelInitPreEntity();
	void LevelShutdownPreEntity();

private:
	std::vector< entitynotify_t >	m_notifyList;
};

// singleton
extern CNotifyList *g_pNotify;

void EntityTouch_Add( CBaseEntity *pEntity );

void EntityTouch_Remove( CBaseEntity *pEntity );

int AimTarget_ListCount();

int AimTarget_ListCopy( CBaseEntity *pList[], int listMax );

CBaseEntity *AimTarget_ListElement( int iIndex );

void AimTarget_ForceRepopulateList();

void SimThink_EntityChanged( CBaseEntity *pEntity );

int SimThink_ListCount();

int SimThink_ListCopy( CBaseEntity *pList[], int listMax );



// Purpose: Declares basic entity communications classes, for input/output of data
//			between entities


inline constexpr auto EVENT_FIRE_ALWAYS = -1;

extern impactdamagetable_t gDefaultNPCImpactDamageTable;

extern impactdamagetable_t gDefaultPlayerImpactDamageTable;

extern impactdamagetable_t gDefaultPlayerVehicleImpactDamageTable;

// NOTE Default uses default NPC table
float CalculateDefaultPhysicsDamage( int index, gamevcollisionevent_t *pEvent, float energyScale, bool allowStaticDamage, int &damageTypeOut, string_t iszDamageTableName = NULL_STRING, bool bDamageFromHeldObjects = false );

// use passes in the table
float CalculatePhysicsImpactDamage( int index, gamevcollisionevent_t *pEvent, const impactdamagetable_t &table, float energyScale, bool allowStaticDamage, int &damageTypeOut, bool bDamageFromHeldObjects = false );

float CalculateObjectStress( IPhysicsObject *pObject, CBaseEntity *pOwnerEntity, vphysics_objectstress_t *pOutput );

//-----------------------------------------------------------------------------
// Purpose: Helper for parsing scene data file
//-----------------------------------------------------------------------------
extern ISceneTokenProcessor g_TokenProcessor;

void Scene_Printf( const char *pFormat, ... );

extern ConVar scene_clientflex;

inline constexpr auto SCRIPT_EVENT_DEAD = 1000; // character is now dead

inline constexpr auto SCRIPT_EVENT_NOINTERRUPT = 1001; // does not allow interrupt

inline constexpr auto SCRIPT_EVENT_CANINTERRUPT = 1002; // will allow interrupt

inline constexpr auto SCRIPT_EVENT_FIREEVENT = 1003; // Fires OnScriptEventXX output in the script entity, where XX is the event number from the options data.

inline constexpr auto SCRIPT_EVENT_SOUND = 1004; // Play named wave file (on CHAN_BODY)

inline constexpr auto SCRIPT_EVENT_SENTENCE = 1005; // Play named sentence

inline constexpr auto SCRIPT_EVENT_INAIR = 1006; // Leave the character in air at the end of the sequence (don't find the floor)

inline constexpr auto SCRIPT_EVENT_ENDANIMATION = 1007; // Set the animation by name after the sequence completes

inline constexpr auto SCRIPT_EVENT_SOUND_VOICE = 1008; // Play named wave file (on CHAN_VOICE)

inline constexpr auto SCRIPT_EVENT_SENTENCE_RND1 = 1009; // Play sentence group 25% of the time

inline constexpr auto SCRIPT_EVENT_NOT_DEAD = 1010; // Bring back to life (for life/death sequences)

inline constexpr auto SCRIPT_EVENT_EMPHASIS = 1011; // Emphasis point for gestures

inline constexpr auto SCRIPT_EVENT_BODYGROUPON = 1020; // Turn a bodygroup on

inline constexpr auto SCRIPT_EVENT_BODYGROUPOFF = 1021; // Turn a bodygroup off

inline constexpr auto SCRIPT_EVENT_BODYGROUPTEMP = 1022; // Turn a bodygroup on until this sequence ends

inline constexpr auto SCRIPT_EVENT_FIRE_INPUT = 1100; // Fires named input on the event handler

inline constexpr auto SENDPROP_PLAYER_EYE_ANGLES_PRIORITY = 3;

// Purpose: implements various common send proxies

void SendProxy_Color32ToInt( const SendProp *pProp, const void *pStruct, const void *pData, DVariant *pOut, int iElement, int objectID );

void SendProxy_EHandleToInt( const SendProp *pProp, const void *pStruct, const void *pVarData, DVariant *pOut, int iElement, int objectID );


void SendProxy_ShortAddOne( const SendProp *pProp, const void *pStruct, const void *pVarData, DVariant *pOut, int iElement, int objectID );

SendProp SendPropBool(
	const char *pVarName,
	int offset,
	int sizeofVar );

SendProp SendPropEHandle(
	const char *pVarName,
	int offset,
	int flags = 0,
	int sizeofVar=kSizeofIgnore,
	SendVarProxyFn proxyFn=SendProxy_EHandleToInt );

SendProp SendPropTime(
	const char *pVarName,
	int offset,
	int sizeofVar=kSizeofIgnore );

SendProp SendPropIntWithMinusOneFlag(
	const char *pVarName,
	int offset,
	int bits,
	int sizeofVar=kSizeofIgnore,
	SendVarProxyFn proxyFn=SendProxy_IntAddOne );

// Send a string_t as a string property.
SendProp SendPropStringT( const char *pVarName, int offset, int sizeofVar );

//-----------------------------------------------------------------------------
// Purpose: Proxy that only sends data to team members
//-----------------------------------------------------------------------------
void* SendProxy_OnlyToTeam( const SendProp *pProp, const void *pStruct, const void *pVarData, CSendProxyRecipients *pRecipients, int objectID );



// Entity input handler. typedescription_t keeps it in an inputfunc_storage_t, which datamap.h
// leaves untyped so that it names no game class.

inline inputfunc_t FromInputStorage( const inputfunc_storage_t &storage )
{
	inputfunc_t pFunction;
	std::memcpy( &pFunction, &storage, sizeof( pFunction ) );
	return pFunction;
}

//-----------------------------------------------------------------------------
// traceline methods
//-----------------------------------------------------------------------------
class CTraceFilterSimple
{
public:
	// It does have a base, but we'll never network anything below here..
	DECLARE_CLASS_NOBASE( CTraceFilterSimple );
	
	CTraceFilterSimple( const IHandleEntity *passentity, int collisionGroup, ShouldHitFunc_t pExtraShouldHitCheckFn = nullptr );
	bool ShouldHitEntity( IHandleEntity *pHandleEntity, int contentsMask );
	TraceType_t GetTraceType() const { return TRACE_EVERYTHING; }
	void SetPassEntity( const IHandleEntity *pPassEntity ) { m_pPassEnt = pPassEntity; }
	void SetCollisionGroup( int iCollisionGroup ) { m_collisionGroup = iCollisionGroup; }

	const IHandleEntity *GetPassEntity( void ){ return m_pPassEnt;}
	int GetCollisionGroup( void ) const { return m_collisionGroup; }

private:
	const IHandleEntity *m_pPassEnt;
	int m_collisionGroup;
	ShouldHitFunc_t m_pExtraShouldHitCheckFunction;

};

class CTraceFilterSkipTwoEntities : public CTraceFilterSimple
{
public:
	// It does have a base, but we'll never network anything below here..
	DECLARE_CLASS( CTraceFilterSkipTwoEntities, CTraceFilterSimple );
	
	CTraceFilterSkipTwoEntities( const IHandleEntity *passentity = nullptr, const IHandleEntity *passentity2 = nullptr, int collisionGroup = COLLISION_GROUP_NONE );
	bool ShouldHitEntity( IHandleEntity *pHandleEntity, int contentsMask );
	void SetPassEntity2( const IHandleEntity *pPassEntity2 ) { m_pPassEnt2 = pPassEntity2; }

private:
	const IHandleEntity *m_pPassEnt2;
};

class CTraceFilterSimpleList : public CTraceFilterSimple
{
public:
	CTraceFilterSimpleList( int collisionGroup );
	bool ShouldHitEntity( IHandleEntity *pHandleEntity, int contentsMask );

	void	AddEntityToIgnore( IHandleEntity *pEntity );
	void	AddEntitiesToIgnore( int nCount, IHandleEntity **ppEntities );

protected:
	std::vector< IHandleEntity* >	m_PassEntities;
};

class CTraceFilterNoNPCsOrPlayer : public CTraceFilterSimple
{
public:
	CTraceFilterNoNPCsOrPlayer( const IHandleEntity *passentity = nullptr, int collisionGroup = COLLISION_GROUP_NONE );

	bool ShouldHitEntity( IHandleEntity *pHandleEntity, int contentsMask );
};

class CTraceFilterNoPlayers : public CTraceFilterSimple
{
public:
	CTraceFilterNoPlayers( const IHandleEntity *passentity = nullptr, int collisionGroup = COLLISION_GROUP_NONE );

	bool ShouldHitEntity( IHandleEntity *pHandleEntity, int contentsMask );
};

//-----------------------------------------------------------------------------
// Purpose: Custom trace filter used for NPC LOS traces
//-----------------------------------------------------------------------------
class CTraceFilterLOS : public CTraceFilterSkipTwoEntities
{
public:
	CTraceFilterLOS( IHandleEntity *pHandleEntity, int collisionGroup, IHandleEntity *pHandleEntity2 = nullptr );
	bool ShouldHitEntity( IHandleEntity *pHandleEntity, int contentsMask );
};

// helper
void DebugDrawLine( const Vector& vecAbsStart, const Vector& vecAbsEnd, int r, int g, int b, bool test, float duration );

extern ConVar r_visualizetraces;

[[gnu::always_inline]] inline constexpr auto DidTraceSpike() { return false; }

inline void UTIL_TraceLine( const Vector& vecAbsStart, const Vector& vecAbsEnd, unsigned int mask, 
					 const IHandleEntity *ignore, int collisionGroup, trace_t *ptr )
{
	Ray_t ray;
	ray.Init( vecAbsStart, vecAbsEnd );
	CTraceFilterSimple traceFilter( ignore, collisionGroup );

	enginetrace->TraceRay( ray, mask, &traceFilter, ptr );

	if( r_visualizetraces.GetBool() || DidTraceSpike() )
	{
		DebugDrawLine( ptr->startpos, ptr->endpos, 255, 0, 0, true, ( r_visualizetraces.GetBool() ) ? -1.0f : .5 );
		if ( DidTraceSpike() ) // Opimizer will remove this block
		{
			Ray_t ray;
			ray.Init( vecAbsStart, vecAbsEnd );
			CTraceFilterSimple traceFilter( ignore, collisionGroup );

			enginetrace->TraceRay( ray, mask, &traceFilter, ptr );
			if ( DidTraceSpike() )
			{
			}
		}
	}
}

inline void UTIL_TraceLine( const Vector& vecAbsStart, const Vector& vecAbsEnd, unsigned int mask, 
					 TraceFilterView pFilter, trace_t *ptr )
{
	Ray_t ray;
	ray.Init( vecAbsStart, vecAbsEnd );

	enginetrace->TraceRay( ray, mask, pFilter, ptr );

	if( r_visualizetraces.GetBool() || DidTraceSpike() )
	{
		DebugDrawLine( ptr->startpos, ptr->endpos, 255, 0, 0, true, ( r_visualizetraces.GetBool() ) ? -1.0f : .5 );
		if ( DidTraceSpike() ) // Opimizer will remove this block
		{
			Ray_t ray;
			ray.Init( vecAbsStart, vecAbsEnd );

			enginetrace->TraceRay( ray, mask, pFilter, ptr );

			if ( DidTraceSpike() )
			{
			}
		}
	}
}

inline void UTIL_TraceHull( const Vector &vecAbsStart, const Vector &vecAbsEnd, const Vector &hullMin, 
					 const Vector &hullMax,	unsigned int mask, const IHandleEntity *ignore, 
					 int collisionGroup, trace_t *ptr )
{
	Ray_t ray;
	ray.Init( vecAbsStart, vecAbsEnd, hullMin, hullMax );
	CTraceFilterSimple traceFilter( ignore, collisionGroup );

	enginetrace->TraceRay( ray, mask, &traceFilter, ptr );

	if( r_visualizetraces.GetBool() || DidTraceSpike() )
	{
		DebugDrawLine( ptr->startpos, ptr->endpos, 255, 255, 0, true, ( r_visualizetraces.GetBool() ) ? -1.0f : .5 );
		if ( DidTraceSpike() ) // Opimizer will remove this block
		{
			Ray_t ray;
			ray.Init( vecAbsStart, vecAbsEnd, hullMin, hullMax );
			CTraceFilterSimple traceFilter( ignore, collisionGroup );

			enginetrace->TraceRay( ray, mask, &traceFilter, ptr );

			if ( DidTraceSpike() )
			{
			}
		}
	}
}

inline void UTIL_TraceHull( const Vector &vecAbsStart, const Vector &vecAbsEnd, const Vector &hullMin, 
					 const Vector &hullMax,	unsigned int mask, TraceFilterView pFilter, trace_t *ptr )
{
	Ray_t ray;
	ray.Init( vecAbsStart, vecAbsEnd, hullMin, hullMax );

	enginetrace->TraceRay( ray, mask, pFilter, ptr );

	if( r_visualizetraces.GetBool() || DidTraceSpike() )
	{
		DebugDrawLine( ptr->startpos, ptr->endpos, 255, 255, 0, true, ( r_visualizetraces.GetBool() ) ? -1.0f : .5 );
		if ( DidTraceSpike() ) // Opimizer will remove this block
		{
			Ray_t ray;
			ray.Init( vecAbsStart, vecAbsEnd, hullMin, hullMax );

			enginetrace->TraceRay( ray, mask, pFilter, ptr );

			if( DidTraceSpike() )
			{
			}
		}
	}
}

inline void UTIL_TraceRay( const Ray_t &ray, unsigned int mask, 
						  const IHandleEntity *ignore, int collisionGroup, trace_t *ptr )
{
	CTraceFilterSimple traceFilter( ignore, collisionGroup );

	enginetrace->TraceRay( ray, mask, &traceFilter, ptr );
	
	if( r_visualizetraces.GetBool() )
	{
		DebugDrawLine( ptr->startpos, ptr->endpos, 255, 0, 0, true, -1.0f );
	}
}

inline void UTIL_TraceRay( const Ray_t &ray, unsigned int mask, 
						  TraceFilterView pFilter, trace_t *ptr )
{
	enginetrace->TraceRay( ray, mask, pFilter, ptr );

	if( r_visualizetraces.GetBool() )
	{
		DebugDrawLine( ptr->startpos, ptr->endpos, 255, 0, 0, true, -1.0f );
	}
}

// Sweeps a particular entity through the world
void UTIL_TraceEntity( CBaseEntity *pEntity, const Vector &vecAbsStart, const Vector &vecAbsEnd, unsigned int mask, trace_t *ptr );

void UTIL_TraceEntity( CBaseEntity *pEntity, const Vector &vecAbsStart, const Vector &vecAbsEnd, 
					  unsigned int mask, TraceFilterView pFilter, trace_t *ptr );

void UTIL_TraceEntity( CBaseEntity *pEntity, const Vector &vecAbsStart, const Vector &vecAbsEnd, 
					  unsigned int mask, const IHandleEntity *ignore, int collisionGroup, trace_t *ptr );

bool UTIL_EntityHasMatchingRootParent( CBaseEntity *pRootParent, CBaseEntity *pEntity );

inline int UTIL_PointContents( const Vector &vec, int contentsMask )
{
	return enginetrace->GetPointContents( vec, contentsMask );
}

// Sweeps against a particular model, using collision rules 
void UTIL_TraceModel( const Vector &vecStart, const Vector &vecEnd, const Vector &hullMin, 
					  const Vector &hullMax, CBaseEntity *pentModel, int collisionGroup, trace_t *ptr );

void UTIL_ClipTraceToPlayers( const Vector& vecAbsStart, const Vector& vecAbsEnd, unsigned int mask, TraceFilterView filter, trace_t *tr );

// Particle effect tracer
void		UTIL_ParticleTracer( const char *pszTracerEffectName, const Vector &vecStart, const Vector &vecEnd, int iEntIndex = 0, int iAttachment = 0, bool bWhiz = false );

// Old style, non-particle system, tracers
void		UTIL_Tracer( const Vector &vecStart, const Vector &vecEnd, int iEntIndex = 0, int iAttachment = TRACER_DONT_USE_ATTACHMENT, float flVelocity = 0, bool bWhiz = false, const char *pCustomTracerName = nullptr, int iParticleID = 0 );

bool		UTIL_IsLowViolence( void );

bool		UTIL_ShouldShowBlood( int bloodColor );

void		UTIL_BloodDrips( const Vector &origin, const Vector &direction, int color, int amount );

void		UTIL_BloodImpact( const Vector &pos, const Vector &dir, int color, int amount );

void		UTIL_BloodDecalTrace( trace_t *pTrace, int bloodColor );

void		UTIL_DecalTrace( trace_t *pTrace, char const *decalName );

bool		UTIL_IsSpaceEmpty( CBaseEntity *pMainEnt, const Vector &vMin, const Vector &vMax );

bool		UTIL_IsSpaceEmpty( CBaseEntity *pMainEnt, const Vector &vMin, const Vector &vMax, unsigned int mask, TraceFilterView pFilter );

// Search for water transition along a vertical line
float UTIL_WaterLevel( const Vector &position, float minz, float maxz );

// Like UTIL_WaterLevel, but *way* less expensive.
// I didn't replace UTIL_WaterLevel everywhere to avoid breaking anything.
float UTIL_FindWaterSurface( const Vector &position, float minz, float maxz );

void		UTIL_StringToVector( float *pVector, const char *pString );

void		UTIL_StringToFloatArray( float *pVector, int count, const char *pString );

CBasePlayer *UTIL_PlayerByIndex( int entindex );

// decodes/encodes a buffer using a 64bit ICE key (inplace)
void		UTIL_DecodeICE( unsigned char * buffer, int size, const unsigned char *key );

void		UTIL_EncodeICE( unsigned char * buffer, unsigned int size, const unsigned char *key );

unsigned short UTIL_GetAchievementEventMask( void );	

//assumes the object is already in a mostly passable space
inline constexpr auto FL_AXIS_DIRECTION_NONE = ( 0 );

inline constexpr auto FL_AXIS_DIRECTION_X = ( 1 << 0 );

inline constexpr auto FL_AXIS_DIRECTION_NX = ( 1 << 1 );

inline constexpr auto FL_AXIS_DIRECTION_Y = ( 1 << 2 );

inline constexpr auto FL_AXIS_DIRECTION_NY = ( 1 << 3 );

inline constexpr auto FL_AXIS_DIRECTION_Z = ( 1 << 4 );

inline constexpr auto FL_AXIS_DIRECTION_NZ = ( 1 << 5 );

typedef void (*FN_RayTraceAdapterFunc)( const Ray_t &ray, trace_t *pResult, FindClosestPassableSpace_TraceAdapter_t *pTraceAdapter );

typedef bool (*FN_PointIsOutsideWorld)( const Vector &vTest, FindClosestPassableSpace_TraceAdapter_t *pTraceAdapter );

//derive from this to tack on additional data to your adapted functions
struct FindClosestPassableSpace_TraceAdapter_t
{
	FN_RayTraceAdapterFunc pTraceFunc;
	FN_PointIsOutsideWorld pPointOutsideWorldFunc;

	TraceFilterView pTraceFilter = nullptr;
	unsigned int fMask;
};

bool		UTIL_FindClosestPassableSpace( const Vector &vCenter, const Vector &vExtents, const Vector &vIndecisivePush, unsigned int iIterations, Vector &vCenterOut, int nAxisRestrictionFlags, FindClosestPassableSpace_TraceAdapter_t *pTraceAdapter );

bool		UTIL_FindClosestPassableSpace( const Vector &vCenter, const Vector &vExtents, const Vector &vIndecisivePush, TraceFilterView pTraceFilter, unsigned int fMask, unsigned int iIterations, Vector &vCenterOut, int nAxisRestrictionFlags = FL_AXIS_DIRECTION_NONE );

bool		UTIL_FindClosestPassableSpace( CBaseEntity *pEntity, const Vector &vIndecisivePush, unsigned int fMask, unsigned int iIterations, Vector &vOriginOut, Vector *pStartingPosition = nullptr, int nAxisRestrictionFlags = FL_AXIS_DIRECTION_NONE );

bool		UTIL_FindClosestPassableSpace( CBaseEntity *pEntity, const Vector &vIndecisivePush, unsigned int fMask, Vector *pStartingPosition = nullptr, int nAxisRestrictionFlags = FL_AXIS_DIRECTION_NONE );

inline float DistanceToRay( const Vector &pos, const Vector &rayStart, const Vector &rayEnd, float *along = nullptr, Vector *pointOnRay = nullptr )
{
	Vector to = pos - rayStart;
	Vector dir = rayEnd - rayStart;
	float length = dir.NormalizeInPlace();

	float rangeAlong = DotProduct( dir, to );
	if (along)
	{
		*along = rangeAlong;
	}

	float range;

	if (rangeAlong < 0.0f)
	{
		// off start point
		range = -(pos - rayStart).Length();

		if (pointOnRay)
		{
			*pointOnRay = rayStart;
		}
	}
	else if (rangeAlong > length)
	{
		// off end point
		range = -(pos - rayEnd).Length();

		if (pointOnRay)
		{
			*pointOnRay = rayEnd;
		}
	}
	else // within ray bounds
	{
		Vector onRay = rayStart + rangeAlong * dir;
		range = (pos - onRay).Length();

		if (pointOnRay)
		{
			*pointOnRay = onRay;
		}
	}

	return range;
}

EXTERN_SEND_TABLE(DT_IntervalTimer);

EXTERN_SEND_TABLE(DT_CountdownTimer);

inline constexpr auto TIMELINE_ARRAY_SIZE = 64;

inline constexpr auto TIMELINE_INTERVAL_START = 0.25f;

enum TimelineCompression_t
{
	TIMELINE_COMPRESSION_SUM,
	TIMELINE_COMPRESSION_COUNT_PER_INTERVAL,
	TIMELINE_COMPRESSION_AVERAGE,
	TIMELINE_COMPRESSION_AVERAGE_BLEND,

	TIMELINE_COMPRESSION_TOTAL
};

class CTimeline : public IntervalTimer
{
public:
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	~CTimeline();
private:
	[[= ks::reflect::NetTable{ .name = "DT_Timeline", .base = false } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTimeline, IntervalTimer );

	CTimeline( void )
	{
		ClearValues();
	}

	void ClearValues( void );
	void ClearAndStart( void ) { ClearValues(); Start(); }
	void StopRecording( void ) { m_bStopped = true; }
	void RecordValue( float flValue );
	void RecordFinalValue( float flValue ) { RecordValue( flValue ); StopRecording(); }

	int Count( void ) const
	{
		return m_nBucketCount;
	}

	float GetValue( int i ) const;

	float GetValueAtInterp( float fInterp ) const;

	float GetValueTime( int i ) const;

	float GetInterval( void ) const
	{
		return m_flInterval;
	}

	void SetCompressionType( TimelineCompression_t nCompressionType )
	{
		m_nCompressionType = nCompressionType;
	}

	TimelineCompression_t GetCompressionType( void ) const
	{
		return m_nCompressionType;
	}

private:
	int GetCurrentBucket( void )
	{
		return static_cast<float>( Now() - m_timestamp ) / m_flInterval;
	}

	void Compress( void );

	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] ks::net::array< float, TIMELINE_ARRAY_SIZE > m_flValues{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE, .enc = ks::reflect::WireEnc::Float } ]] ks::net::array< int, TIMELINE_ARRAY_SIZE > m_nValueCounts{ this };
	[[= ks::reflect::Net{ .bits = NumBitsForCount( TIMELINE_ARRAY_SIZE ), .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nBucketCount{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_flInterval{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_flFinalValue{ this };
	[[= ks::reflect::Net{ .flags = SPROP_UNSIGNED } ]] ks::net::var< TimelineCompression_t > m_nCompressionType{ this };
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bStopped{ this };
};

EXTERN_SEND_TABLE(DT_Timeline);

const char* ReadAndAllocStringValue( KeyValues *pSub, const char *pName, const char *pFilename = nullptr );

int UTIL_StringFieldToInt( const char *szValue, const char **pValueStrings, int iNumStrings );

int UTIL_CountNumBitsSet( unsigned int nVar );

int UTIL_CountNumBitsSet( uint64 nVar );

bool UTIL_GetModDir( char *lpszTextOut, unsigned int nSize );

int UTIL_CalcFrustumThroughConvexPolygon( const Vector *pPolyVertices, int iPolyVertCount, const Vector &vFrustumOrigin, const VPlane *pInputFrustumPlanes, int iInputFrustumPlanes, VPlane *pOutputFrustumPlanes, int iMaxOutputPlanes, int iPreserveCount );

//-----------------------------------------------------------------------------
// class CFlaggedEntitiesEnum
//-----------------------------------------------------------------------------
// enumerate entities that match a set of edict flags into a static array
class CFlaggedEntitiesEnum
{
public:
	CFlaggedEntitiesEnum( CBaseEntity **pList, int listMax, int flagMask );

	// This gets called	by the enumeration methods with each element
	// that passes the test.
	IterationRetval_t EnumElement( IHandleEntity *pHandleEntity );

	int GetCount() { return m_count; }
	bool AddToList( CBaseEntity *pEntity );

private:
	CBaseEntity		**m_pList;
	int				m_listMax;
	int				m_flagMask;
	int				m_count;
};

int			UTIL_EntitiesAlongRay( const Ray_t &ray, CFlaggedEntitiesEnum *pEnum  );

inline int UTIL_EntitiesAlongRay( CBaseEntity **pList, int listMax, const Ray_t &ray, int flagMask )
{
	CFlaggedEntitiesEnum rayEnum( pList, listMax, flagMask );
	return UTIL_EntitiesAlongRay( ray, &rayEnum );
}

void		UTIL_GetNextCommandLength( const char *pText, int nMaxLen, int *pCommandLength, int *pNextCommandOffset );

void UTIL_TrimEmptyWhitespaceFromHTML( wchar_t* pszDescWriter, std::size_t descWriterByteSize, const wchar_t* pszDescReader );

void UTIL_TrimEmptyWhitespaceFromHTML( char* pszDescWriter, std::size_t descWriterByteSize, const char* pszDescReader );

struct EntityFactory;





// Purpose: Misc utility code.

// A map transition target, used by trigger_changelevel and BuildChangeList.
struct levellist_t
{
	char	mapName[ MAX_MAP_NAME ];
	char	landmarkName[ 32 ];
	edict_t	*pentLandmark;
	Vector	vecLandmarkOrigin;
};

// Fatal contract failure (datamap.cpp): an entity made outside the factory.
[[noreturn]] void EntityKindFailure( const char *pszWhat, const char *pszClassname, int nKind );

// Gives the mixin interfaces of a new entity their kinds (baseentity.cpp, from entity_kinds.cppm).
void StampMixinKinds( CBaseEntity *pEnt );

// entity creation
// creates an entity that has not been linked to a classname; kind is EntityKinds::kind_of< T >, passed by
// the factory macros (CREATE_UNSAVED_ENTITY, LINK_ENTITY_TO_CLASS), which expand where the set is visible
template< class T >
T *_CreateEntityTemplate( T *newEnt, const char *className, std::uint16_t kind )
{
	newEnt = new T; // this is the only place 'new' should be used!
	// T's kind_stamp gave it its kind; a class without one keeps its base's (also a compile error in
	// entity_kinds.cppm, every_class_stamped).
	if ( newEnt->GetKind() != kind )
		EntityKindFailure( "constructed without the kind of its class", className, kind );
	StampMixinKinds( newEnt );
	newEnt->PostConstructor( className );
	return newEnt;
}

enum EUtilSayTextMessageType_t
{
	kEUtilSayTextMessageType_Default,		// default text
	kEUtilSayTextMessageType_TeamonlyChat,	// teamonly chat
	kEUtilSayTextMessageType_AllChat,		// all chat
};

// This is the glue that hooks .MAP entity class names to our CPP classes (members in util.cpp)
class CEntityFactoryDictionary
{
public:
	CEntityFactoryDictionary();
	~CEntityFactoryDictionary();

	void InstallFactory( EntityFactory *pFactory, const char *pClassName );
	IServerNetworkable * Create( const char *pClassName );
	void Destroy( const char *pClassName, IServerNetworkable *pNetworkable );
	EntityFactory * FindFactory( const char *pClassName );
	const char * GetCannonicalName( const char *pClassName );
	void ReportEntitySizes();

	ks::idict< EntityFactory * > m_Factories;
};

CEntityFactoryDictionary *EntityFactoryDictionary();

inline bool CanCreateEntityClass( const char *pszClassname )
{
	return ( EntityFactoryDictionary() != nullptr && EntityFactoryDictionary()->FindFactory( pszClassname ) != nullptr );
}

template <class T>
IServerNetworkable *CreateEntityOfType( const char *pClassName, std::uint16_t kind )
{
	T *pEnt = _CreateEntityTemplate( (T *)nullptr, pClassName, kind );
	return pEnt->NetworkProp();
}

// The non-virtual entity factory: one static record per registered class.
struct EntityFactory
{
	using create_fn = IServerNetworkable *( * )( const char *pClassName, std::uint16_t kind );

	std::uint16_t kind;
	std::size_t size;
	create_fn create;

	EntityFactory( const char *pClassName, std::uint16_t k, std::size_t s, create_fn c )
		: kind( k ), size( s ), create( c )
	{
		EntityFactoryDictionary()->InstallFactory( this, pClassName );
	}
};

extern bool g_bIsLogging;

inline edict_t* INDEXENT( int iEdictNum )		
{
	contract_assert( iEdictNum>=0 && iEdictNum < MAX_EDICTS );
	if ( gpGlobals->pEdicts )
	{
		edict_t *pEdict = gpGlobals->pEdicts + iEdictNum;
		if ( pEdict->IsFree() )
			return nullptr;
		return pEdict;
	}
	return nullptr;
}

// Testing the three types of "entity" for nullity
inline bool FNullEnt(const edict_t* pent)
{ 
	return pent == nullptr || ENTINDEX((edict_t*)pent) == 0; 
}

// Dot products for view cone checking
inline constexpr auto VIEW_FIELD_FULL = (float)-1.0; // +-180 degrees

inline constexpr auto VIEW_FIELD_WIDE = (float)-0.7; // +-135 degrees 0.1 // +-85 degrees, used for full FOV checks

inline constexpr auto VIEW_FIELD_NARROW = (float)0.7; // +-45 degrees, more narrow check used to set up ranged attacks

inline constexpr auto VIEW_FIELD_ULTRA_NARROW = (float)0.9; // +-25 degrees, more narrow check used to set up ranged attacks

// Misc useful
inline bool FStrEq(const char *sz1, const char *sz2)
{
	return ( sz1 == sz2 || stricmp(sz1, sz2) == 0 );
}

void		UTIL_ClearTrace			( trace_t &trace );

void		UTIL_SetTrace			(trace_t& tr, const Ray_t &ray, edict_t* edict, float fraction, int hitgroup, unsigned int contents, const Vector& normal, float intercept );

int			UTIL_PrecacheDecal		( const char *name, bool preload = false );

//-----------------------------------------------------------------------------

float		UTIL_GetSimulationInterval();

//-----------------------------------------------------------------------------
// Purpose: Gets a player pointer by 1-based index
//			If player is not yet spawned or connected, returns NULL
// Input  : playerIndex - index of the player - first player is index 1
//-----------------------------------------------------------------------------

// NOTENOTE: Use UTIL_GetLocalPlayer instead of UTIL_PlayerByIndex IF you're in single player
// and you want the player.
CBasePlayer	*UTIL_PlayerByIndex( int playerIndex );

// NOTENOTE: Use this instead of UTIL_PlayerByIndex IF you're in single player
// and you want the player.
// not useable in multiplayer - see UTIL_GetListenServerHost()
CBasePlayer* UTIL_GetLocalPlayer( void );

// The player of a single player game, else nullptr (no warning in multiplayer).
inline bool UTIL_IsSinglePlayer() { return gpGlobals->maxClients == 1; }

inline CBasePlayer *UTIL_GetSinglePlayer() { return UTIL_IsSinglePlayer() ? UTIL_GetLocalPlayer() : nullptr; }

// get the local player on a listen server
CBasePlayer *UTIL_GetListenServerHost( void );

// Convenience function so we don't have to make this check all over
inline CBasePlayer * UTIL_GetLocalPlayerOrListenServerHost( void )
{
	if ( gpGlobals->maxClients > 1 )
	{
		if ( engine->IsDedicatedServer() )
		{
			return nullptr;
		}

		return UTIL_GetListenServerHost();
	}

	return UTIL_GetLocalPlayer();
}

CBasePlayer* UTIL_PlayerByUserId( int userID );

CBasePlayer* UTIL_PlayerByName( const char *name ); // not case sensitive

CBasePlayer* UTIL_PlayerByAccountID( AccountID_t accountID );

// Returns true if the command was issued by the listenserver host, or by the dedicated server, via rcon or the server console.
// This is valid during ConCommand execution.
bool UTIL_IsCommandIssuedByServerAdmin( void );

CBaseEntity* UTIL_EntityByIndex( int entityIndex );

void		UTIL_GetPlayerConnectionInfo( int playerIndex, int& ping, int &packetloss );

void		UTIL_SetClientVisibilityPVS( edict_t *pClient, const unsigned char *pvs, int pvssize );

bool		UTIL_ClientPVSIsExpanded();

edict_t		*UTIL_FindClientInPVS( edict_t *pEdict );

edict_t		*UTIL_FindClientInVisibilityPVS( edict_t *pEdict );

edict_t		*UTIL_FindClientInPVSGuts(edict_t *pEdict, unsigned char *pvs, unsigned pvssize );

// This is a version which finds any clients whose PVS intersects the box
CBaseEntity *UTIL_FindClientInPVS( const Vector &vecBoxMins, const Vector &vecBoxMaxs );

CBaseEntity *UTIL_EntitiesInPVS( CBaseEntity *pPVSEntity, CBaseEntity *pStartingEntity );

// Pass in an array of pointers and an array size, it fills the array and returns the number inserted
int			UTIL_EntitiesInBox( const Vector &mins, const Vector &maxs, CFlaggedEntitiesEnum *pEnum  );

int			UTIL_EntitiesInSphere( const Vector &center, float radius, CFlaggedEntitiesEnum *pEnum  );

inline int UTIL_EntitiesInBox( CBaseEntity **pList, int listMax, const Vector &mins, const Vector &maxs, int flagMask )
{
	CFlaggedEntitiesEnum boxEnum( pList, listMax, flagMask );
	return UTIL_EntitiesInBox( mins, maxs, &boxEnum );
}

inline int UTIL_EntitiesInSphere( CBaseEntity **pList, int listMax, const Vector &center, float radius, int flagMask )
{
	CFlaggedEntitiesEnum sphereEnum( pList, listMax, flagMask );
	return UTIL_EntitiesInSphere( center, radius, &sphereEnum );
}

// deletes an entity, without any delay.  Only use this when sure no pointers rely on this entity.
void UTIL_DisableRemoveImmediate();

void UTIL_EnableRemoveImmediate();

void UTIL_RemoveImmediate( CBaseEntity *oldObj );

// make this a fixed size so it just sits on the stack
inline constexpr auto MAX_SPHERE_QUERY = 512;

class CEntitySphereQuery
{
public:
	// currently this builds the list in the constructor
	// UNDONE: make an iterative query of ISpatialPartition so we could
	// make queries like this optimal
	CEntitySphereQuery( const Vector &center, float radius, int flagMask=0 );
	CBaseEntity *GetCurrentEntity();
	inline void NextEntity() { m_listIndex++; }

private:
	int			m_listIndex;
	int			m_listCount;
	CBaseEntity *m_pList[MAX_SPHERE_QUERY];
};

// Drops an entity onto the floor
int			UTIL_DropToFloor( CBaseEntity *pEntity, unsigned int mask, CBaseEntity *pIgnore = nullptr );

// Returns false if any part of the bottom of the entity is off an edge that is not a staircase.
bool		UTIL_CheckBottom( CBaseEntity *pEntity, TraceFilterView pTraceFilter, float flStepSize );

void		UTIL_SetOrigin			( CBaseEntity *entity, const Vector &vecOrigin, bool bFireTriggers = false );

void		UTIL_EmitAmbientSound	( int entindex, const Vector &vecOrigin, const char *samp, float vol, soundlevel_t soundlevel, int fFlags, int pitch, float soundtime = 0.0f, float *duration = nullptr );

void		UTIL_ParticleEffect		( const Vector &vecOrigin, const Vector &vecDirection, uint32 ulColor, int ulCount );

void		UTIL_ScreenShake		( const Vector &center, float amplitude, float frequency, float duration, float radius, ShakeCommand_t eCommand, bool bAirShake = false, std::vector< CBasePlayer * > *ignore = nullptr );

void		UTIL_ScreenShakeObject	( CBaseEntity *pEnt, const Vector &center, float amplitude, float frequency, float duration, float radius, ShakeCommand_t eCommand, bool bAirShake=false );

void		UTIL_ScreenTilt			( const Vector &center, const QAngle &tiltAngle, float duration, float radius, float tiltTime, ShakeCommand_t eCommand, bool bEaseInOut );

void		UTIL_ViewPunch			( const Vector &center, QAngle angPunch, float radius, bool bInAir );

void		UTIL_ShowMessage		( const char *pString, CBasePlayer *pPlayer );

void		UTIL_ShowMessageAll		( const char *pString );

void		UTIL_ScreenFadeAll		( const color32 &color, float fadeTime, float holdTime, int flags );

void		UTIL_ScreenFade			( CBaseEntity *pEntity, const color32 &color, float fadeTime, float fadeHold, int flags );

void		UTIL_MuzzleFlash		( const Vector &origin, const QAngle &angles, int scale, int type );

Vector		UTIL_PointOnLineNearestPoint(const Vector& vStartPos, const Vector& vEndPos, const Vector& vPoint, bool clampEnds = false );

int			UTIL_EntityInSolid( CBaseEntity *ent );

bool		UTIL_IsMasterTriggered	(string_t sMaster, CBaseEntity *pActivator);

void		UTIL_BloodStream( const Vector &origin, const Vector &direction, int color, int amount );

void		UTIL_BloodSpray( const Vector &pos, const Vector &dir, int color, int amount, int flags );

void		UTIL_BloodSprayPrecache();

Vector		UTIL_RandomBloodVector( void );

void		UTIL_ImpactTrace( trace_t *pTrace, int iDamageType, const char *pCustomImpactName = nullptr );

void		UTIL_PlayerDecalTrace( trace_t *pTrace, Vector const &right, int playernum );

void		UTIL_Smoke( const Vector &origin, const float scale, const float framerate );

void		UTIL_AxisStringToPointDir( Vector &start, Vector &dir, const char *pString );

void		UTIL_AxisStringToPointPoint( Vector &start, Vector &end, const char *pString );

void		UTIL_AxisStringToUnitDir( Vector &dir, const char *pString );

void		UTIL_ClipPunchAngleOffset( QAngle &in, const QAngle &punch, const QAngle &clip );

void		UTIL_PredictedPosition( CBaseEntity *pTarget, float flTimeDelta, Vector *vecPredictedPosition );

void		UTIL_Beam( Vector &Start, Vector &End, int nModelIndex, int nHaloIndex, unsigned char FrameStart, unsigned char FrameRate,
				float Life, unsigned char Width, unsigned char EndWidth, unsigned char FadeLength, unsigned char Noise, unsigned char Red, unsigned char Green,
				unsigned char Blue, unsigned char Brightness, unsigned char Speed);

const char	*UTIL_VarArgs( const char *format, ... ) [[gnu::format(printf, 1, 2)]];

bool		UTIL_IsValidEntity( CBaseEntity *pEnt );

bool		UTIL_TeamsMatch( const char *pTeamName1, const char *pTeamName2 );

// snaps a vector to the nearest axis vector (if within epsilon)
void		UTIL_SnapDirectionToAxis( Vector &direction, float epsilon = 0.002f );

//Set the entity to point at the target specified
bool UTIL_PointAtEntity( CBaseEntity *pEnt, CBaseEntity *pTarget );

void UTIL_PointAtNamedEntity( CBaseEntity *pEnt, string_t strTarget );

// Copy the pose parameter values from one entity to the other
bool UTIL_TransferPoseParameters( CBaseEntity *pSourceEntity, CBaseEntity *pDestEntity );

void UTIL_Bubbles( const Vector& mins, const Vector& maxs, int count );

void UTIL_BubbleTrail( const Vector& from, const Vector& to, int count );

// allows precacheing of other entities
void UTIL_PrecacheOther( const char *szClassname, const char *modelName = nullptr );

// Creates the netoworking baseline for this entity's serverclass if it doesn't yet exist in the engine's list.
void UTIL_EnsureInstanceBaseline( const char *szClassname );

// prints a message to each client
void			UTIL_ClientPrintAll( int msg_dest, const char *msg_name, const char *param1 = nullptr, const char *param2 = nullptr, const char *param3 = nullptr, const char *param4 = nullptr );

inline void		UTIL_CenterPrintAll( const char *msg_name, const char *param1 = nullptr, const char *param2 = nullptr, const char *param3 = nullptr, const char *param4 = nullptr ) 
{
	UTIL_ClientPrintAll( HUD_PRINTCENTER, msg_name, param1, param2, param3, param4 );
}

void UTIL_ValidateSoundName( string_t &name, const char *defaultStr );

void UTIL_ClientPrintFilter( IRecipientFilter& filter, int msg_dest, const char *msg_name, const char *param1 = nullptr, const char *param2 = nullptr, const char *param3 = nullptr, const char *param4 = nullptr );

// prints messages through the HUD
void ClientPrint( CBasePlayer *player, int msg_dest, const char *msg_name, const char *param1 = nullptr, const char *param2 = nullptr, const char *param3 = nullptr, const char *param4 = nullptr );

// prints a message to the HUD say (chat)
void		UTIL_SayText( const char *pText, CBasePlayer *pEntity );

void		UTIL_SayTextAll( const char *pText, CBasePlayer *pEntity = nullptr, EUtilSayTextMessageType_t eMessageType = kEUtilSayTextMessageType_Default );

void		UTIL_SayTextFilter( IRecipientFilter& filter, const char *pText, CBasePlayer *pEntity, EUtilSayTextMessageType_t eMessageType );

void		UTIL_SayText2Filter( IRecipientFilter& filter, CBasePlayer *pEntity, EUtilSayTextMessageType_t eMessageType, const char *msg_name, const char *param1 = nullptr, const char *param2 = nullptr, const char *param3 = nullptr, const char *param4 = nullptr );

byte		*UTIL_LoadFileForMe( const char *filename, int *pLength );

void        UTIL_FreeFile( byte *buffer );

//-----------------------------------------------------------------------------
// These are inlined for backwards compatibility
//-----------------------------------------------------------------------------
inline float UTIL_Approach( float target, float value, float speed )
{
	return Approach( target, value, speed );
}

inline float UTIL_ApproachAngle( float target, float value, float speed )
{
	return ApproachAngle( target, value, speed );
}

inline float UTIL_AngleDistance( float next, float cur )
{
	return AngleDistance( next, cur );
}

inline float UTIL_AngleMod(float a)
{
	return anglemod(a);
}

inline float UTIL_AngleDiff( float destAngle, float srcAngle )
{
	return AngleDiff( destAngle, srcAngle );
}

typedef struct hudtextparms_s
{
	float		x;
	float		y;
	int			effect;
	byte		r1, g1, b1, a1;
	byte		r2, g2, b2, a2;
	float		fadeinTime;
	float		fadeoutTime;
	float		holdTime;
	float		fxTime;
	int			channel;
} hudtextparms_t;

//-----------------------------------------------------------------------------
// Sets the model to be associated with an entity
//-----------------------------------------------------------------------------
void UTIL_SetModel( CBaseEntity *pEntity, const char *pModelName );

// prints as transparent 'title' to the HUD
void			UTIL_HudMessageAll( const hudtextparms_t &textparms, const char *pMessage );

void			UTIL_HudMessage( CBasePlayer *pToPlayer, const hudtextparms_t &textparms, const char *pMessage );

// brings up hud keyboard hints display
void			UTIL_HudHintText( CBaseEntity *pEntity, const char *pMessage );

// Writes message to console with timestamp and FragLog header.
void			UTIL_LogPrintf( const char *fmt, ... ) [[gnu::format(printf, 1, 2)]];

// Sorta like FInViewCone, but for nonNPCs. 
float UTIL_DotPoints ( const Vector &vecSrc, const Vector &vecCheck, const Vector &vecDir );

void UTIL_StripToken( const char *pKey, char *pDest );// for redundant keynames

// Misc functions
int BuildChangeList( levellist_t *pLevelList, int maxList );

// computes gravity scale for an absolute gravity.  Pass the result into CBaseEntity::SetGravity()
float UTIL_ScaleForGravity( float desiredGravity );

void DBG_AssertFunction(bool fExpr, const char* szExpr, const char* szFile, int szLine, const char* szMessage);

//
// Constants that were used only by QC (maybe not used at all now)
//
// Un-comment only as needed
//

inline constexpr auto LFO_SQUARE = 1;

inline constexpr auto LFO_TRIANGLE = 2;

inline constexpr auto LFO_RANDOM = 3;

// func_rotating
inline constexpr auto SF_BRUSH_ROTATE_Y_AXIS = 0;

inline constexpr auto SF_BRUSH_ROTATE_START_ON = 1;

inline constexpr auto SF_BRUSH_ROTATE_BACKWARDS = 2;

inline constexpr auto SF_BRUSH_ROTATE_Z_AXIS = 4;

inline constexpr auto SF_BRUSH_ROTATE_X_AXIS = 8;

inline constexpr auto SF_BRUSH_ROTATE_SMALLRADIUS = 128;

inline constexpr auto SF_BRUSH_ROTATE_MEDIUMRADIUS = 256;

inline constexpr auto SF_BRUSH_ROTATE_LARGERADIUS = 512;

inline constexpr auto SF_BRUSH_ROTATE_CLIENTSIDE = 1024;

inline constexpr auto PUSH_BLOCK_ONLY_X = 1;

inline constexpr auto PUSH_BLOCK_ONLY_Y = 2;

inline constexpr auto SF_LIGHT_START_OFF = 1;

inline constexpr auto SPAWNFLAG_NOMESSAGE = 1;

inline constexpr auto SPAWNFLAG_NOTOUCH = 1;

inline constexpr auto SPAWNFLAG_DROIDONLY = 4;

inline constexpr auto SPAWNFLAG_USEONLY = 1; // can't be touched, must be used (buttons)

inline constexpr auto TELE_PLAYER_ONLY = 1;

inline constexpr auto TELE_SILENT = 2;

// Sound Utilities

void SENTENCEG_Init();

void SENTENCEG_Stop(edict_t *entity, int isentenceg, int ipick);

int SENTENCEG_PlayRndI(edict_t *entity, int isentenceg, float volume, soundlevel_t soundlevel, int flags, int pitch);

int SENTENCEG_PlayRndSz(edict_t *entity, const char *szrootname, float volume, soundlevel_t soundlevel, int flags, int pitch);

int SENTENCEG_PlaySequentialSz(edict_t *entity, const char *szrootname, float volume, soundlevel_t soundlevel, int flags, int pitch, int ipick, int freset);

void SENTENCEG_PlaySentenceIndex( edict_t *entity, int iSentenceIndex, float volume, soundlevel_t soundlevel, int flags, int pitch );

int SENTENCEG_PickRndSz(const char *szrootname);

int SENTENCEG_GetIndex(const char *szrootname);

int SENTENCEG_Lookup(const char *sample);

char TEXTURETYPE_Find( trace_t *ptr );

void UTIL_EmitSoundSuit(edict_t *entity, const char *sample);

int  UTIL_EmitGroupIDSuit(edict_t *entity, int isentenceg);

int  UTIL_EmitGroupnameSuit(edict_t *entity, const char *groupname);

void UTIL_RestartAmbientSounds( void );

class EntityMatrix : public VMatrix
{
public:
	void InitFromEntity( CBaseEntity *pEntity, int iAttachment=0 );
	void InitFromEntityLocal( CBaseEntity *entity );

	inline Vector LocalToWorld( const Vector &vVec ) const
	{
		return VMul4x3( vVec );
	}

	inline Vector WorldToLocal( const Vector &vVec ) const
	{
		return VMul4x3Transpose( vVec );
	}

	inline Vector LocalToWorldRotation( const Vector &vVec ) const
	{
		return VMul3x3( vVec );
	}

	inline Vector WorldToLocalRotation( const Vector &vVec ) const
	{
		return VMul3x3Transpose( vVec );
	}
};

inline float UTIL_DistApprox( const Vector &vec1, const Vector &vec2 );

inline float UTIL_DistApprox2D( const Vector &vec1, const Vector &vec2 );

//---------------------------------------------------------
//---------------------------------------------------------
inline float UTIL_DistApprox( const Vector &vec1, const Vector &vec2 )
{
	float dx;
	float dy;
	float dz;

	dx = vec1.x - vec2.x;
	dy = vec1.y - vec2.y;
	dz = vec1.z - vec2.z;

	return std::fabs(dx) + std::fabs(dy) + std::fabs(dz);
}

//---------------------------------------------------------
//---------------------------------------------------------
inline float UTIL_DistApprox2D( const Vector &vec1, const Vector &vec2 )
{
	float dx;
	float dy;

	dx = vec1.x - vec2.x;
	dy = vec1.y - vec2.y;

	return std::fabs(dx) + std::fabs(dy);
}

// Find out if an entity is facing another entity or position within a given tolerance range
bool UTIL_IsFacingWithinTolerance( CBaseEntity *pViewer, const Vector &vecPosition, float flDotTolerance, float *pflDot = nullptr );

bool UTIL_IsFacingWithinTolerance( CBaseEntity *pViewer, CBaseEntity *pTarget, float flDotTolerance, float *pflDot = nullptr );

void UTIL_GetDebugColorForRelationship( int nRelationship, int &r, int &g, int &b );

extern const char	*UTIL_FunctionToName( datamap_t *pMap, inputfunc_t pFunction );

extern void UTIL_FunctionFromName( datamap_t *pMap, const char *pName, inputfunc_t *ppFunction );

int UTIL_GetCommandClientIndex( void );

CBasePlayer *UTIL_GetCommandClient( void );

AngularImpulse WorldToLocalRotation( const VMatrix &localToWorld, const Vector &worldAxis, float rotation );

void UTIL_WorldToParentSpace( CBaseEntity *pEntity, Vector &vecPosition, QAngle &vecAngles );

void UTIL_WorldToParentSpace( CBaseEntity *pEntity, Vector &vecPosition, Quaternion &quat );

void UTIL_ParentToWorldSpace( CBaseEntity *pEntity, Vector &vecPosition, QAngle &vecAngles );

void UTIL_ParentToWorldSpace( CBaseEntity *pEntity, Vector &vecPosition, Quaternion &quat );

bool UTIL_LoadAndSpawnEntitiesFromScript( std::vector< CBaseEntity* > &entities, const char *pScriptFile, const char *pBlock, bool bActivate = true );

// HudMessagePanel helpers
void UTIL_MessageTextAll( const char *text, Color color = Color( 0, 0, 0, 0 ) );	// Send a HudMessagePanel string to clients

void UTIL_MessageText( CBasePlayer *player, const char *text, Color color = Color( 0, 0, 0, 0 ) );	// Send a HudMessagePanel string to a client

void UTIL_ResetMessageTextAll( void );												// Reset clients' HudMessagePanel

void UTIL_ResetMessageText( CBasePlayer *player );									// Reset a client's HudMessagePanel

void UTIL_SendClientCommandKVToPlayer( KeyValues *pKV, CBasePlayer *pPlayer = nullptr );

void UTIL_RecordAchievementEvent( const char *pszAchievementname, CBasePlayer *pPlayer = nullptr );

bool UTIL_IsGroundLevel( float radius, const Vector &position, float hullHeight, int mask, const CBaseEntity *ignore, bool debugTraces = false );

// Given a vector, clamps the scalar axes to MAX_COORD_FLOAT ranges from worldsize.h
void UTIL_BoundToWorldSize( Vector *pVecPos );

// maximum number of targets a single multi_manager entity may be assigned.
inline constexpr auto MAX_MULTI_TARGETS = 16;

// NPCEvent.h declarations

extern void FireTargets( const char *targetName, CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );

// people gib if their health is <= this at the time of death
inline constexpr auto GIB_HEALTH_VALUE = -30;

inline constexpr auto MAX_OLD_ENEMIES = 4; // how many old enemies to remember

// when calling KILLED(), a value that governs gib behavior is expected to be 
// one of these three values
inline constexpr auto GIB_NORMAL = 0; // gib if entity was overkilled

inline constexpr auto GIB_NEVER = 1; // never gib, no matter how much death damage is done ( freezing, etc )

inline constexpr auto GIB_ALWAYS = 2; // always gib

// The parts of the script interface that are bound to one game side: GetScriptDesc<T> is specialised
// for the side's classes and CScriptScope runs on the side's VM (g_pScriptVM). They are not part
// of ivscript.h, which is shared with the engine.


// We use template specialization to allow classes to optionally override this function.
// For a given class, if this function is NOT overridden, the class' descriptor will use the base class'
// IScriptInstanceHelper object.
// If this function IS overridden, it will use the return value of the overridden function
template < typename TScriptClass > 
IScriptInstanceHelper *GetScriptInstanceHelperOverride( IScriptInstanceHelper *pBaseClassHelper )
{
	return pBaseClassHelper;
}

inline IScriptInstanceHelper *GetScriptInstanceHelper_ScriptNoBase_t()
{
	return nullptr;
}

template <>
inline ScriptClassDesc_t *GetScriptDesc<ScriptNoBase_t>( ScriptNoBase_t *) { return nullptr; }

typedef void (CBaseEntity::*ENTITYFUNCPTR)(CBaseEntity *pOther );

typedef void (CBaseEntity::*USEPTR)( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );

// Debug overlay bits
enum DebugOverlayBits_t
{
	OVERLAY_TEXT_BIT			=	0x00000001,		// show text debug overlay for this entity
	OVERLAY_NAME_BIT			=	0x00000002,		// show name debug overlay for this entity
	OVERLAY_BBOX_BIT			=	0x00000004,		// show bounding box overlay for this entity
	OVERLAY_PIVOT_BIT			=	0x00000008,		// show pivot for this entity
	OVERLAY_MESSAGE_BIT			=	0x00000010,		// show messages for this entity
	OVERLAY_ABSBOX_BIT			=	0x00000020,		// show abs bounding box overlay
	OVERLAY_RBOX_BIT			=   0x00000040,     // show the rbox overlay
	OVERLAY_SHOW_BLOCKSLOS		=	0x00000080,		// show entities that block NPC LOS
	OVERLAY_ATTACHMENTS_BIT		=	0x00000100,		// show attachment points
	OVERLAY_AUTOAIM_BIT			=	0x00000200,		// Display autoaim radius

	OVERLAY_NPC_SELECTED_BIT	=	0x00001000,		// the npc is current selected
	OVERLAY_NPC_NEAREST_BIT		=	0x00002000,		// show the nearest node of this npc
	OVERLAY_NPC_ROUTE_BIT		=	0x00004000,		// draw the route for this npc
	OVERLAY_NPC_TRIANGULATE_BIT =	0x00008000,		// draw the triangulation for this npc
	OVERLAY_NPC_ZAP_BIT			=	0x00010000,		// destroy the NPC
	OVERLAY_NPC_ENEMIES_BIT		=	0x00020000,		// show npc's enemies
	OVERLAY_NPC_CONDITIONS_BIT	=	0x00040000,		// show NPC's current conditions
	OVERLAY_NPC_SQUAD_BIT		=	0x00080000,		// show npc squads
	OVERLAY_NPC_TASK_BIT		=	0x00100000,		// show npc task details
	OVERLAY_NPC_FOCUS_BIT		=	0x00200000,		// show line to npc's enemy and target
	OVERLAY_NPC_VIEWCONE_BIT	=	0x00400000,		// show npc's viewcone
	OVERLAY_NPC_KILL_BIT		=	0x00800000,		// kill the NPC, running all appropriate AI.

	OVERLAY_WC_CHANGE_ENTITY	=	0x01000000,		// object changed during WC edit
	OVERLAY_BUDDHA_MODE			=	0x02000000,		// take damage but don't die

	OVERLAY_NPC_STEERING_REGULATIONS	=	0x04000000,	// Show the steering regulations associated with the NPC

	OVERLAY_TASK_TEXT_BIT		=	0x08000000,		// show task and schedule names when they start

	OVERLAY_PROP_DEBUG			=	0x10000000,

	OVERLAY_NPC_RELATION_BIT	=	0x20000000,		// show relationships between target and all children

	OVERLAY_VIEWOFFSET			=	0x40000000,		// show view offset
};


// invalid or there is already an edict using that index, it will error out.
CBaseEntity *CreateEntityByName( const char *className, int iForceEdictIndex = -1, bool bNotify = true );

CBaseNetworkable *CreateNetworkableByName( const char *className );

// creates an entity by name, and ensure it's correctness
// does not spawn the entity
// use the CREATE_ENTITY() macro which wraps this, instead of using it directly
template< class T >
T *_CreateEntity( T *newClass, const char *className );

// creates an entity and calls all the necessary spawn functions
extern void SpawnEntityByName( const char *className, CEntityMapData *mapData = nullptr );

// calls the spawn functions for an entity
extern int DispatchSpawn( CBaseEntity *pEntity, bool bRunVScripts = true );


// Send tables exposed in this module.
EXTERN_SEND_TABLE(DT_Edict);

EXTERN_SEND_TABLE(DT_BaseEntity);

//-----------------------------------------------------------------------------
// Network state optimization
//-----------------------------------------------------------------------------
inline CBaseCombatCharacter *ToBaseCombatCharacter( CBaseEntity *pEntity )
{
	if ( !pEntity )
		return nullptr;

	return pEntity->MyCombatCharacterPointer();
}

// Ugly technique to override base member functions
// Normally it's illegal to cast a pointer to a member function of a derived class to a pointer to a 
// member function of a base class.  static_cast is a sleezy way around that problem.

inline bool FClassnameIs(CBaseEntity *pEntity, const char *szClassname)
{
	contract_assert( pEntity );
	return pEntity && pEntity->ClassMatches(szClassname); 
}

class CAbsQueryScopeGuard
{
public:
	CAbsQueryScopeGuard( bool state );
	~CAbsQueryScopeGuard()
	{
		CBaseEntity::SetAbsQueriesValid( m_bSavedState );
	}
private:
	bool	m_bSavedState;
};

extern bool EntityNamesMatchCStrings( const char *pszQuery, const char *pszNameToMatch );

[[gnu::always_inline]] inline bool EntityNamesMatch( const char *pszQuery, string_t nameToMatch )
{
	if ( nameToMatch == NULL_STRING )
		return (*pszQuery == 0 || *pszQuery == '*');

	const char *pszNameToMatch = STRING(nameToMatch);

	// If the pointers are identical, we're identical
	if ( pszNameToMatch == pszQuery )
		return true;

	return EntityNamesMatchCStrings( pszQuery, pszNameToMatch );
}




//-----------------------------------------------------------------------------
// The rotor wash shooter. It emits gibs when pushed by a rotor wash
//-----------------------------------------------------------------------------
class IRotorWashShooter
{
public:
	CBaseEntity * DoWashPush( float flWashStartTime, const Vector &vecForce );
	CBaseEntity *DoWashPush_Impl( float flWashStartTime, const Vector &vecForce ) = delete;

public:
	// The implementing entity class (the closed set over the entity classes deriving from this,
	// entity_kinds.cppm), set when the entity is made.
	std::uint16_t m_mixinKind = 0;
};

//-----------------------------------------------------------------------------
// Gets at the interface if the entity supports it
//-----------------------------------------------------------------------------
IRotorWashShooter *GetRotorWashShooter( CBaseEntity *pEntity );

class CEnvQuadraticBeam : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CEnvQuadraticBeam > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	CEnvQuadraticBeam();
	~CEnvQuadraticBeam();
private:
	[[= ks::reflect::NetTable{ .name = "DT_QuadraticBeam" } ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CEnvQuadraticBeam, CPointEntity );

public:
	void Spawn_Impl();
	void SetSpline( const Vector &control, const Vector &target );
	void SetScrollRate( float rate )
	{
		m_scrollRate = rate;
	}

	void SetWidth( float width )
	{
		m_flWidth = width;
	}

private:
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_targetPosition{ this };
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_controlPosition{ this };
	[[= ks::reflect::Net{ .bits = 8, .low = -4, .high = 4 } ]] ks::net::var< float > m_scrollRate{ this };
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_flWidth{ this };

	DECLARE_SERVERCLASS();
};

CEnvQuadraticBeam *CreateQuadraticBeam( const char *pSpriteName, const Vector &start, const Vector &control, const Vector &end, float width, CBaseEntity *pOwner );

//-----------------------------------------------------------------------------
// Purpose: for resolving touch/untouch pairs
//-----------------------------------------------------------------------------
enum touchlink_flags_t
{
	FTOUCHLINK_START_TOUCH = 0x00000001,
};

// means this touchlink is managed external to the main physics system
inline constexpr auto TOUCHSTAMP_EVENT_DRIVEN = -1;





// Spawnflags of CPathCorner
inline constexpr auto SF_CORNER_WAITFORTRIG = 0x001;

inline constexpr auto SF_CORNER_TELEPORT = 0x002;

// Tracktrain spawn flags
inline constexpr auto SF_TRACKTRAIN_NOPITCH = 0x0001;

inline constexpr auto SF_TRACKTRAIN_NOCONTROL = 0x0002;

inline constexpr auto SF_TRACKTRAIN_FORWARDONLY = 0x0004;

inline constexpr auto SF_TRACKTRAIN_PASSABLE = 0x0008;

inline constexpr auto SF_TRACKTRAIN_FIXED_ORIENTATION = 0x0010;

inline constexpr auto SF_TRACKTRAIN_HL1TRAIN = 0x0080;

inline constexpr auto SF_TRACKTRAIN_USE_MAXSPEED_FOR_PITCH = 0x0100;

inline constexpr auto SF_TRACKTRAIN_UNBLOCKABLE_BY_PLAYER = 0x0200;

inline constexpr auto SF_TRACKTRAIN_ALLOWROLL = 0x0400;

// CBaseEntity inlines
bool CBaseEntity::IsPlayerSimulated( void ) const
{
	return m_bIsPlayerSimulated;
}

inline HSCRIPT ToHScript( CBaseEntity *pEnt )
{
	return ( pEnt ) ? pEnt->GetScriptInstance() : nullptr;
}

template <> ScriptClassDesc_t *GetScriptDesc<CBaseEntity>( CBaseEntity * );

