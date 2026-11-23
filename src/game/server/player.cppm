// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2008 Valve Corporation
// Copyright (c) Valve Corporation

module;
#include <stddef.h>
#include "studio.h"
#include "animation.h"
#include "bone_setup.h"
#include "datacache/idatacache.h"
#include "eiface.h"
#include "networkvar.h"
#include "reflect_annotations.h"
#include "responserules/response_types.h"
#include "server_class.h"
#include "vscript/ivscript.h"
#include "baseentity.h"
#include "predictable_entity.h"
#include "vscript_game.h"
#include "igameevents.h"
#include "string_t.h"
#include "declare_class.h"
#include "gamestringpool.h"
#include "vphysics/constraints.h"
#include "bspfile.h"
#include "const.h"
#include "vphysics_interface.h"
#include "props_shared.h"
#include "bone_accessor.h"
#include "vcollide_parse.h"
#include "filesystem.h"
#include "materialsystem/imaterial.h"
#include "BaseAnimatingOverlay.h"
#include "choreoactor.h"
#include "choreoscene.h"
#include "irecipientfilter.h"
#include "engine/IEngineTrace.h"
#include "iservernetworkable.h"
#include "baseplayer_shared.h"
#include "edict.h"
#include "datamap.h"
#include "dt_send.h"
#include "localflexcontroller.h"
#include "shattersurfacetypes.h"
#include "modelentities.h"
#include "cached_file_data.h"
#include "ihandleentity.h"
#include "datamodel/dmattributetypes.h"
#include "vote_controller.h"
#include <ihltv.h>
#include <ihltvdirector.h>
#include "../../public/responserules/response_types.h"
#include "ai_criteria.h"
#include "responserules/rr_speechconcept.h"
#include "ai_speech.h"
#include "soundflags.h"
#include "baseentity_shared.h"
#include "game/server/iplayerinfo.h"
#include "input_device.h"
#include "vphysics/player_controller.h"
#include "shareddefs.h"
#include "dt_recv.h"
module ks.server:player;

import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.vector;
import ks.platform;
import std;
import ks.tier1.closed_set;
import std.compat;
import ks.core.basetypes;
import ks.core.threadtools;
import ks.tier1.datamanager;
import ks.tier1.exprevaluator;
import ks.tier1.interfaces;
import ks.tier1.keyvalues;
import ks.tier1.reflect_wirevar;
import ks.game.ai_activity;
import ks.game.shareddefs;
import ks.math.ssequaternion;
import ks.tier1.createinterface;
import ks.game.igamemovement;
import ks.tier1.convar;
import ks.core.types;
import ks.tier1.byte_reader;
import ks.tier1.byte_writer;
import ks.tier1.kvpacker;
import ks.tier1.map_ops;
import ks.tier1.strtools;
import ks.tier1.timeutils;
import ks.tier1.uniqueid;
import ks.core.platform;
import ks.core.wchartypes;
import ks.core.vprof;
import ks.tier1.envelope;
import ks.core.tslist;
import ks.core.logging;
import ks.game.iplayeranimstate;
import ks.math.vector2d;
import ks.game.entitycore;
import ks.math.vmatrix;
import ks.game.postprocess_shared;
import ks.core.numeric;
import ks.tier1.icvar;
import ks.tier1.playerid;
import :animating;
import :combat_character;
import :core_types;
import :entity;
import :entity_core;
import :entity_handle;
import :entity_io;
import :env;
import :flex;
import :game_system;
import :logic;
import :shared_defs;

using namespace ::ks::reflect;



// declarations / purview macros repeated from their home partition

enum LagCompensationType
{
	LAG_COMPENSATE_BOUNDS,
	LAG_COMPENSATE_HITBOXES,
	LAG_COMPENSATE_HITBOXES_ALONG_RAY,
};

// This side's move helper. srceng links both sides, so the instance cannot live in ks.game.
inline IMoveHelper *g_pMoveHelper = nullptr;

inline IMoveHelper *MoveHelper()
{
	return g_pMoveHelper;
}

extern void GameDLLInit( void );

extern ConVar	displaysoundlist;

extern ConVar	mapcyclefile;

extern ConVar	servercfgfile;

extern ConVar	lservercfgfile;

// multiplayer server rules
extern ConVar	teamplay;

extern ConVar	fraglimit;

extern ConVar	falldamage;

extern ConVar	weaponstay;

extern ConVar	forcerespawn;

extern ConVar	footsteps;

extern ConVar	flashlight;

extern ConVar	aimcrosshair;

extern ConVar	teamlist;

extern ConVar	teamoverride;

extern ConVar	defaultteam;

extern ConVar	allowNPCs;

extern ConVar	suitvolume;

// Engine Cvars
extern const ConVar *g_pDeveloper;

// Purpose: Entity that propagates general data needed by clients for every player.

class CPlayerResource : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CPlayerResource > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	CPlayerResource();
	~CPlayerResource();
private:
	[[= ks::reflect::NetTable{ .name = "DT_PlayerResource", .base = false } ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CPlayerResource, CBaseEntity );
public:
	DECLARE_SERVERCLASS();

	void Spawn_Impl( void );
	int	 ObjectCaps_Impl( void ) { return BaseClass::ObjectCaps_Impl() | FCAP_DONT_SAVE; }
	void ResourceThink( void );
	void UpdatePlayerData( void );
	int  UpdateTransmitState_Impl(void);
	int GetPlayerSmoothPing( int iClientIndex );

protected:
	// Data for each player that's propagated to all clients
	// Stored in individual arrays so they can be sent down via datatables
	[[= ks::reflect::Net{ .bits = 10, .flags = SPROP_UNSIGNED } ]] ks::net::array< int, MAX_PLAYERS+1 > m_iPing{ this };
	[[= ks::reflect::Net{ .bits = 16 } ]] ks::net::array< int, MAX_PLAYERS+1 > m_iKills{ this };
	[[= ks::reflect::Net{ .bits = 16 } ]] ks::net::array< int, MAX_PLAYERS+1 > m_iAssists{ this };
	[[= ks::reflect::Net{ .bits = 12 } ]] ks::net::array< int, MAX_PLAYERS+1 > m_iDeaths{ this };
	[[= ks::reflect::Net{ .bits = 1, .flags = SPROP_UNSIGNED } ]] ks::net::array< int, MAX_PLAYERS+1 > m_bConnected{ this };
	[[= ks::reflect::Net{ .bits = 4 } ]] ks::net::array< int, MAX_PLAYERS+1 > m_iTeam{ this };
	[[= ks::reflect::Net{ .bits = 4 } ]] ks::net::array< int, MAX_PLAYERS+1 > m_iPendingTeam{ this };
	[[= ks::reflect::Net{ .bits = 1, .flags = SPROP_UNSIGNED } ]] ks::net::array< int, MAX_PLAYERS+1 > m_bAlive{ this };
	[[= ks::reflect::Net{ .bits = 10 } ]] ks::net::array< int, MAX_PLAYERS+1 > m_iHealth{ this };

	[[= ks::reflect::Net{ .bits = 4 } ]] ks::net::array< int, MAX_PLAYERS + 1 > m_iCoachingTeam{ this };
		
	int	m_nUpdateCounter;
};

extern CPlayerResource *g_pPlayerResource;


class CPlayerVoiceListener : public CAutoGameSystem
{
public:
	CPlayerVoiceListener( void );

	// Auto-game cleanup
	void LevelInitPreEntity_Impl( void );
	void LevelShutdownPreEntity_Impl( void );

	bool IsPlayerSpeaking( int nPlayerIndex );
	bool IsPlayerSpeaking( CBasePlayer *pPlayer );
	bool ScriptIsPlayerSpeaking( int nPlayerIndex );

	void AddPlayerSpeakTime( int nPlayerIndex );
	void AddPlayerSpeakTime( CBasePlayer *pPlayer );

	float GetPlayerLastSpeechTime( int nPlayerIndex );
	float GetPlayerLastSpeechTime( CBasePlayer *pPlayer );

	float GetPlayerSilenceDuration( int nPlayerIndex );
	float GetPlayerSilenceDuration( CBasePlayer *pPlayer );

	float GetPlayerSpeechDuration( int nPlayerIndex );
	float GetPlayerSpeechDuration( CBasePlayer *pPlayer );
	float ScriptGetPlayerSpeechDuration( int nPlayerIndex );

private:
	void	InitData( void );

	float	m_flLastPlayerSpeechTime[MAX_PLAYERS];
	float	m_flPlayerSpeechDuration[MAX_PLAYERS];
};

extern CPlayerVoiceListener &PlayerVoiceListener( void );

EXTERN_SEND_TABLE(DT_Local);










inline constexpr auto HLTV_MIN_DIRECTOR_DELAY = 3; // minimum delay if director is enabled

inline constexpr auto HLTV_MAX_DELAY = 120; // maximum delay

inline constexpr auto MAX_NUM_CAMERAS = 64; // support up to 64 fixed cameras per level

inline constexpr auto MIN_SHOT_LENGTH = 4.0f; // minimum time of a cut (seconds)

inline constexpr auto MAX_SHOT_LENGTH = 8.0f; // maximum time of a cut (seconds)

inline constexpr auto DEF_SHOT_LENGTH = 6.0f; // average time of a cut (seconds)

//-----------------------------------------------------------------------------
// Forward declarations: 
//-----------------------------------------------------------------------------

// for step sounds

// !!!set this bit on guns and stuff that should never respawn.
inline constexpr auto SF_NORESPAWN = ( 1 << 30 );

inline constexpr auto SUIT_REPEAT_OK = 0;

inline constexpr auto SUIT_NEXT_IN_30SEC = 30;

inline constexpr auto SUIT_NEXT_IN_1MIN = 60;

inline constexpr auto SUIT_NEXT_IN_5MIN = 300;

inline constexpr auto SUIT_NEXT_IN_10MIN = 600;

inline constexpr auto SUIT_NEXT_IN_30MIN = 1800;

inline constexpr auto SUIT_NEXT_IN_1HOUR = 3600;

inline constexpr auto TEAM_NAME_LENGTH = 16;

// constant items
inline constexpr auto ITEM_HEALTHKIT = 1;

inline constexpr auto ITEM_BATTERY = 4;

extern bool gInitHUD;

extern ConVar *sv_cheats;

typedef CHandle<CBasePlayer> CBasePlayerHandle;

//-----------------------------------------------------------------------------
// Converts an entity to a player
//-----------------------------------------------------------------------------
inline CBasePlayer *ToBasePlayer( CBaseEntity *pEntity )
{
	if ( !pEntity || !pEntity->IsPlayer() )
		return nullptr;

	return static_cast<CBasePlayer *>( pEntity );
}

inline const CBasePlayer *ToBasePlayer( const CBaseEntity *pEntity )
{
	if ( !pEntity || !pEntity->IsPlayer() )
		return nullptr;

	return static_cast< const CBasePlayer * >( pEntity );
}

template < typename Functor >
bool ForEachPlayer( Functor &func )
{
	CVProfScope _( "ForEachPlayer", 1, VPROF_BUDGETGROUP_OTHER_UNACCOUNTED, false, 0 );
	for( int i=1; i<=gpGlobals->maxClients; ++i )
	{
		CBasePlayer *player = static_cast<CBasePlayer *>( UTIL_PlayerByIndex( i ) );

		if (player == nullptr)
			continue;

		if (FNullEnt( player->edict() ))
			continue;

		if (!player->IsPlayer())
			continue;

		if( !player->IsConnected() )
			continue;

		if (func( player ) == false)
			return false;
	}

	return true;
}

//--------------------------------------------------------------------------------------------------------------
//
// Collect all valid, connected players into given vector.
// Returns number of players collected.
//
inline constexpr auto COLLECT_ONLY_LIVING_PLAYERS = true;

inline constexpr auto APPEND_PLAYERS = true;

template < typename T >
int CollectPlayers( std::vector< T * > *playerVector, int team = TEAM_ANY, bool isAlive = false, bool shouldAppend = false )
{
	if ( !shouldAppend )
	{
		playerVector->clear();
	}

	for( int i=1; i<=gpGlobals->maxClients; ++i )
	{
		T *player = static_cast< T * >( UTIL_PlayerByIndex( i ) );

		if ( player == nullptr )
			continue;

		if ( FNullEnt( player->edict() ) )
			continue;

		if ( !player->IsPlayer() )
			continue;

		if ( !player->IsConnected() )
			continue;

		if ( team != TEAM_ANY && player->GetTeamNumber() != team )
			continue;

		if ( isAlive && !player->IsAlive() )
			continue;

		playerVector->push_back( player );
	}

	return std::ssize( *playerVector );
}

enum
{
	VEHICLE_ANALOG_BIAS_NONE = 0,
	VEHICLE_ANALOG_BIAS_FORWARD,
	VEHICLE_ANALOG_BIAS_REVERSE,
};

// Helper class
class CAutoUserMessageThrottle
{
public:
	CAutoUserMessageThrottle( CBasePlayer *pPlayer, char const *pchMessages[], int nNumMessage );

	  ~CAutoUserMessageThrottle();
private:

	CBasePlayer	*m_pPlayer;
};


//-----------------------------------------------------------------------------
// Singleton accessor
//-----------------------------------------------------------------------------
CPlayerMove *PlayerMove();






// Purpose: Manages the server moving things back in time to match up to where clients thought they were
//			when the client commited an action

inline constexpr int MAX_LAYER_RECORDS = CBaseAnimatingOverlay::MAX_OVERLAYS;

struct LayerRecord
{
	int m_sequence;
	float m_cycle;
	float m_weight;
	int m_order;

	LayerRecord()
	{
		Clear();
	}

	LayerRecord( const LayerRecord& src );

	void Clear()
	{
		m_sequence = 0;
		m_cycle = 0;
		m_weight = 0;
		m_order = 0;
	}
};

struct LagRecord
{
public:
	LagRecord()
	{
		Clear();
	}

	LagRecord( const LagRecord& src );

	void Clear()
	{
		m_fFlags = 0;
		m_vecOrigin.Init();
		m_vecAngles.Init();
		m_vecMins.Init();
		m_vecMaxs.Init();
		m_flSimulationTime = -1;
		m_masterSequence = 0;
		m_masterCycle = 0;
		for( int layerIndex = 0; layerIndex < MAX_LAYER_RECORDS; ++layerIndex )
		{
			m_layerRecords[layerIndex].Clear();
		}

		for( int i=0; i<MAXSTUDIOPOSEPARAM; i++ )
		{
			m_flPoseParameters[i] = 0;
		}
	}

	// Did player die this frame
	int						m_fFlags;

	// Player position, orientation and bbox
	Vector					m_vecOrigin;
	QAngle					m_vecAngles;
	Vector					m_vecMins;
	Vector					m_vecMaxs;

	float					m_flSimulationTime;	

	// Player animation details, so we can get the legs in the right spot.
	LayerRecord				m_layerRecords[MAX_LAYER_RECORDS];
	int						m_masterSequence;
	float					m_masterCycle;

	float					m_flPoseParameters[MAXSTUDIOPOSEPARAM];
};

typedef std::deque< LagRecord > LagRecordList;	// newest at front

//-----------------------------------------------------------------------------
class CLagCompensationManager : public CAutoGameSystemPerFrame
{
public:
	CLagCompensationManager( char const *name );

	// IServerSystem stuff
	void Shutdown_Impl()
	{
		ClearHistory();
	}

	void LevelShutdownPostEntity_Impl()
	{
		ClearHistory();
	}

	// called after entities think
	void FrameUpdatePostEntityThink_Impl();

	// Called during player movement to set up/restore after lag compensation
	void			StartLagCompensation( CBasePlayer *player, LagCompensationType lagCompensationType, const Vector& weaponPos = vec3_origin, const QAngle &weaponAngles = vec3_angle, float weaponRange = 0.0f );
	void			FinishLagCompensation( CBasePlayer *player );

	// Mappers can flag certain additional entities to lag compensate, this handles them
	void	AddAdditionalEntity( CBaseEntity *pEntity );
	void	RemoveAdditionalEntity( CBaseEntity *pEntity );

	void RecordDataIntoTrack( CBaseEntity *entity, LagRecordList *track, bool wantsAnims );
	bool BacktrackEntity( CBaseEntity *entity, float flTargetTime, LagRecordList *track, LagRecord *restore, LagRecord *change, bool wantsAnims );
	void RestoreEntityFromRecords( CBaseEntity *entity, LagRecord *restore, LagRecord *change, bool wantsAnims );
private:

	void ClearHistory()
	{
		m_CompensatedEntities.clear();
	}

	struct EntityLagData
	{
		EntityLagData() : m_bRestoreEntity( false )
		{
		}

		// True if lag compensation altered entity data
		bool			m_bRestoreEntity;			   
		// keep a list of lag records for each player
		LagRecordList	m_LagRecords;				   

		// Entity data before we moved him back
		LagRecord		m_RestoreData;
		// Entity data where we moved him back
		LagRecord		m_ChangeData;
	};

	std::map< EHANDLE, std::unique_ptr< EntityLagData > > m_CompensatedEntities;

	// True if at least one entity was changed
	bool					m_bNeedToRestore;
	CBasePlayer				*m_pCurrentPlayer;	// The player we are doing lag compensation for

	LagCompensationType		m_lagCompensationType;
	Vector					m_weaponPos;
	QAngle					m_weaponAngles;
	float					m_weaponRange;
	bool					m_isCurrentlyDoingCompensation;	// Sentinel to prevent calling StartLagCompensation a second time before a Finish.

    // List of additional entities flagged by mappers for lag compensation (shouldn't be more than a few)
	std::set< EHANDLE >		m_AdditionalEntities;
};

extern CLagCompensationManager *lagcompensation;







inline constexpr auto BASEGRENADE_EXPLOSION_VOLUME = 1024;


void RecvProxy_LocalVelocity( const CRecvProxyData *pData, void *pStruct, void *pOut );

//-----------------------------------------------------------------------------
// Inline methods
//-----------------------------------------------------------------------------
inline CBaseMultiplayerPlayer *ToBaseMultiplayerPlayer( CBaseEntity *pEntity )
{
	if ( !pEntity || !pEntity->IsPlayer() )
		return nullptr;
	return static_cast<CBaseMultiplayerPlayer *>( pEntity );
}
