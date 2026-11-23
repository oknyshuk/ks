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
#include "dt_recv.h"
#include "worldsize.h"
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
#include "ai_criteria.h"
#include "responserules/rr_speechconcept.h"
#include "ai_speech.h"
#include "baseentity_shared.h"
#include "game/server/iplayerinfo.h"
#include "input_device.h"
#include "vphysics/player_controller.h"
#include "shareddefs.h"
#include "isaverestore.h"
#include "reflect.h"
#include "reflect_datamap.h"
#include "dt_utlvector_common.h"
#include "reflect_sendtable.h"
#include "cmodel.h"
#include "ispatialpartition.h"
#include "vphysics/object_hash.h"
#include "SoundEmitterSystem/isoundemittersystembase.h"
#include "rope_shared.h"
#include "videocfg/videocfg.h"
#include "../predictable_entity.h"
#include "usermessages_schema.h"
#include "cs_gamerules.h"
#include "csgo_limits.h"
#include "../ai_criteria.h"
#include "coordsize.h"
#include "csgo_playeranimstate.h"
module ks.server:gamerules;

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
import ks.tier1.playerid;
import ks.game.beam_flags;
import ks.core.random;
import ks.tier1.fixed_pool;
import ks.tier1.bitbuf;
import ks.tier1.checksum_crc;
import ks.core.numeric;
import ks.tier1.icvar;
import ks.tier1.registry;
import ks.core.color;
import ks.core.dbg;
import ks.tier1.memstack;
import ks.tier1.generichash;
import ks.tier1.vector_ops;
import ks.math.pfns;
import ks.vstdlib.callqueue;
import ks.game.cstrike15.cstrike15_gcconstants;
import ks.game.cstrike15.cs_player_rank_shared;
import :brush;
import :combat_character;
import :core_types;
import :effects;
import :entity;
import :entity_core;
import :entity_io;
import :game_system;
import :logic;
import :player;
import :reflect_fields;
import :shared_defs;

using namespace ::ks::reflect;



// declarations / purview macros repeated from their home partition
void *SendProxy_CSGameRules( const SendProp *pProp, const void *pStruct,
    const void *pVarData, CSendProxyRecipients *pRecipients,
    int objectID );

enum StatSendType_t
{
	STATSEND_LEVELSHUTDOWN,
	STATSEND_APPSHUTDOWN
};

struct StatsBufferRecord_t
{
	float m_flFrameRate;									// fps
	float m_flServerPing;									// client ping to server
	float m_flMainThreadTimeMS;								// time in ms taken by the main thread
	float m_flMainThreadWaitTimeMS;							// time in ms the main thread is waiting for the render thread (cf EndFrame)
	float m_flRenderThreadTimeMS;							// time in ms taken by the render thread
	float m_flRenderThreadWaitTimeMS;						// time in ms waiting for the gpu (time spent in ForceHardwareSync)

	bool operator< ( const StatsBufferRecord_t &a) const
	{
		return m_flFrameRate < a.m_flFrameRate;
	}
};

class CFpsHistory
{
public:
	enum FpsEnum_t 
	{
		FPS_120,
		FPS_90,
		FPS_60,
		FPS_45,
		FPS_30,
		FPS_20,
		FPS_10,
		FPS_LOW,
		FPS_BIN_COUNT
	};

	enum HistoryBufSizeEnum_t { HISTORY_BUF_SIZE = 32 };
	struct Rec_t
	{
		float m_flFps;
		float m_flCpuWait;
	};

	CFpsHistory()
	{
		V_memset( this, 0, sizeof( *this ) );
	}

	uint8 Update( float flFps, float flCpuWait );

	uint8 operator []( int i ) const 
	{
		return m_History[ ( m_nNext + HISTORY_BUF_SIZE - 1 - i ) % HISTORY_BUF_SIZE ];
	}

	int m_nNext;
	uint8 m_History[ HISTORY_BUF_SIZE ];

};

class CFpsHistogram
{
public:
	enum FpsEnum_t
	{
		FPS_BIN_COUNT = CFpsHistory::FPS_BIN_COUNT
	};

	CFpsHistogram()
	{
		Reset();
	}
	void Reset()
	{
		V_memset( this, 0, sizeof( *this ) );
	}
	void Update( uint8 nBin );
	int64 Encode()const;
protected:
	uint32 m_nFps[ FPS_BIN_COUNT ];
	uint32 m_nCpuWaits[ FPS_BIN_COUNT ];
};

class CFpsSelectiveHistogram: public CFpsHistogram
{
public:
	CFpsSelectiveHistogram();

	void Reset()
	{
		V_memset( this, 0, sizeof( *this ) );
	}

	void Fire( int nLookAhead, int nLookBack, const CFpsHistory &history );

	void Update( uint8 nBin );
	int GetInactiveCount() const { return m_nLookBack; }
	void ResetInactiveCount() { m_nLookBack = 0; }

protected:
	int m_nLookAhead; // this is how many more frames we need to collect statistics (stay active)
	int m_nLookBack; // this is how many frames we skipped (did not collect statistics)
};

enum PerfStatsEventEnum_t
{
	PERF_STATS_SMOKE,
	PERF_STATS_BULLET,
	PERF_STATS_PLAYER,
	PERF_STATS_PLAYER_SPAWN,
	PERF_STATS_EVENT_COUNT
};

inline constexpr auto STATS_WINDOW_SIZE = ( 60 * 10 ); // # of records to hold

inline constexpr auto STATS_TRAILING_WINDOW_SIZE = ( 30 ); // # of records to hold in trailing window prior to stat recording

inline constexpr auto STATS_RECORD_INTERVAL = 1; // # of seconds between data grabs. 2 * 300 = every 10 minutes


void UpdatePerfStats( void );

void FirePerfStatsEvent( PerfStatsEventEnum_t nEvent, int nLookAhead = CFpsHistory::HISTORY_BUF_SIZE, int nLookBack = CFpsHistory::HISTORY_BUF_SIZE );

void SetGameStatsHandler( CGameStats *pGameStats );

inline constexpr auto GAMESTATS_STANDARD_NOT_SAVED = 0xFEEDBEEF;

enum GameStatsVersions_t
{
	GAMESTATS_FILE_VERSION_OLD = 001,
	GAMESTATS_FILE_VERSION_OLD2,
	GAMESTATS_FILE_VERSION_OLD3,
	GAMESTATS_FILE_VERSION_OLD4,
	GAMESTATS_FILE_VERSION_OLD5,
	GAMESTATS_FILE_VERSION
};

struct BasicGameStatsRecord_t
{
public:
	BasicGameStatsRecord_t() :
	  m_nCount( 0 ),
		  m_nSeconds( 0 ),
		  m_nCommentary( 0 ),
		  m_nHDR( 0 ),
		  m_nCaptions( 0 ),
		  m_bSteam( true ),
		  m_bCyberCafe( false ),
		  m_nDeaths( 0 )
	  {
		  V_memset( m_nSkill, 0, sizeof( m_nSkill ) );
	  }

	  void		Clear();

	  void		SaveToBuffer( ks::byte_writer& buf );
	  bool		ParseFromBuffer( ks::byte_reader& buf, int iBufferStatsVersion );

	  // Data
public:
	int			m_nCount;
	int			m_nSeconds;

	int			m_nCommentary;
	int			m_nHDR;
	int			m_nCaptions;
	int			m_nSkill[ 3 ];
	bool		m_bSteam;
	bool		m_bCyberCafe;
	int			m_nDeaths;
};

struct BasicGameStats_t
{
public:
	BasicGameStats_t() :
		  m_nSecondsToCompleteGame( 0 ),
		  m_bSteam( true ),
		  m_bCyberCafe( false ),
		  m_nDXLevel( 0 )
	  {
	  }

	  void						Clear();

	  void						SaveToBuffer( ks::byte_writer& buf );
	  bool						ParseFromBuffer( ks::byte_reader& buf, int iBufferStatsVersion );

	  BasicGameStatsRecord_t	*FindOrAddRecordForMap( char const *mapname );

	  // Data
public:
	int							m_nSecondsToCompleteGame; // 0 means they haven't finished playing yet

	BasicGameStatsRecord_t		m_Summary;			// Summary record
	ks::idict< BasicGameStatsRecord_t > m_MapTotals;
	bool						m_bSteam;
	bool						m_bCyberCafe;
	int							m_nDXLevel;
};

class CBaseGameStats 
{
public:
	CBaseGameStats();

	// the format to send.  New products should use new format.
	bool UseOldFormat() 
	{ 
		return true;		// servers by default send old format for backward compat
	}

	// For new format gamestats.
	// Return true if you added data to KeyValues, false if you have no data to report
	bool AddDataForSend( KeyValues *pKV, StatSendType_t sendType ) { return false; }

	// These methods used for new format gamestats only and control when data gets sent.
	bool ShouldSendDataOnLevelShutdown()
	{
		// by default, servers send data at every level change and clients don't
		return true;
	}
	bool ShouldSendDataOnAppShutdown();

	void Event_Init( void );
	void Event_Shutdown( void );
	void Event_MapChange( const char *szOldMapName, const char *szNewMapName );
	void Event_LevelInit( void );
	void Event_LevelShutdown( float flElapsed );
	void Event_SaveGame( void );
	void Event_LoadGame( void );

	void StatsLog( char const *fmt, ... );
	
	// Frees up data from gamestats and resets it to a clean state.
	void Clear( void );

	bool StatTrackingEnabledForMod( void ) { return false; } // Stat tracking is disabled by default and will always be disabled at the user's request
	static bool StatTrackingAllowed( void ); //query whether stat tracking is possible and warranted by the user
	bool HaveValidData( void ) { return true; } // whether we currently have an interesting enough data set to upload.  Called at upload time; if false, data is not uploaded.

	bool ShouldTrackStandardStats( void ) { return true; } //exactly what was tracked for EP1 release
	
	//Get mod specific strings used for tracking, defaults should work fine for most cases
	const char *GetStatSaveFileName( void );
	const char *GetStatUploadRegistryKeyName( void );
	const char *GetUserPseudoUniqueID( void );

	bool UserPlayedAllTheMaps( void ) { return false; }

	void Event_PlayerKilled( CBasePlayer *pPlayer, const CTakeDamageInfo &info );	
	void Event_PlayerConnected( CBasePlayer *pBasePlayer );
	void Event_PlayerDisconnected( CBasePlayer *pBasePlayer );
	void Event_PlayerDamage( CBasePlayer *pBasePlayer, const CTakeDamageInfo &info );
	void Event_PlayerKilledOther( CBasePlayer *pAttacker, CBaseEntity *pVictim, const CTakeDamageInfo &info );
	void Event_Credits();
	void Event_Commentary();
	void Event_CrateSmashed();
	void Event_Punted( CBaseEntity *pObject );
	void Event_PlayerTraveled( CBasePlayer *pBasePlayer, float distanceInInches, bool bInVehicle, bool bSprinting );
	void Event_WeaponFired( CBasePlayer *pShooter, bool bPrimary, char const *pchWeaponName );
	void Event_WeaponHit( CBasePlayer *pShooter, bool bPrimary, char const *pchWeaponName, const CTakeDamageInfo &info );
	void Event_PreSaveGameLoaded( char const *pSaveName, bool bInGame );
	void Event_PlayerEnteredGodMode( CBasePlayer *pBasePlayer );
	void Event_PlayerEnteredNoClip( CBasePlayer *pBasePlayer );
	void Event_DecrementPlayerEnteredNoClip( CBasePlayer *pBasePlayer );
	void Event_IncrementCountedStatistic( const Vector& vecAbsOrigin, char const *pchStatisticName, float flIncrementAmount );	
	void Event_WindowShattered( CBasePlayer *pPlayer );

	//custom data to tack onto existing stats if you're not doing a complete overhaul
	void AppendCustomDataToSaveBuffer( ks::byte_writer &SaveBuffer ) { } //custom data you want thrown into the default save and upload path
	void LoadCustomDataFromBuffer( ks::byte_reader &LoadBuffer ) { }; //when loading the saved stats file, this will point to where you started saving data to the save buffer

	void LoadingEvent_PlayerIDDifferentThanLoadedStats( void ); //Only called if you use the base SaveToFileNOW() and LoadFromFile() functions. Used in case you want to keep/invalidate data that was just loaded. 

	bool LoadFromFile( void ); //called just before Event_Init()
	bool SaveToFileNOW( bool bForceSyncWrite = false ); //saves buffers to their respective files now, returns success or failure
	bool UploadStatsFileNOW( void ); //uploads data to the CSER now, returns success or failure

	static bool AppendLump( int nMaxLumpCount, ks::byte_writer &SaveBuffer, unsigned short iLump, unsigned short iLumpCount, std::size_t nSize, void *pData );
	static bool GetLumpHeader( int nMaxLumpCount, ks::byte_reader &LoadBuffer, unsigned short &iLump, unsigned short &iLumpCount, bool bPermissive = false );
	static void LoadLump( ks::byte_reader &LoadBuffer, unsigned short iLumpCount, std::size_t nSize, void *pData );

	//default save behavior is to save on level shutdown, and game shutdown
	bool AutoSave_OnInit( void ) { return false; }
	bool AutoSave_OnShutdown( void ) { return true; }
	bool AutoSave_OnMapChange( void ) { return false; }
	bool AutoSave_OnLevelInit( void ) { return false; }
	bool AutoSave_OnLevelShutdown( void ) { return true; }

	//default upload behavior is to upload on game shutdown
	bool AutoUpload_OnInit( void ) { return false; }
	bool AutoUpload_OnShutdown( void ) { return true; }
	bool AutoUpload_OnMapChange( void ) { return false; }
	bool AutoUpload_OnLevelInit( void ) { return false; }
	bool AutoUpload_OnLevelShutdown( void ) { return false; }

	// Helper for builtin stuff
	void SetCyberCafeStatistic( bool bIsCyberCafeUser );
	void SetHDRStatistic( bool bHDREnabled );
	void SetCaptionsStatistic( bool bClosedCaptionsEnabled );
	void SetSkillStatistic( int iSkillSetting );
	void SetDXLevelStatistic( int iDXLevel );
public:
	BasicGameStats_t m_BasicStats; //exposed in case you do a complete overhaul and still want to save it
	bool			m_bLogging : 1;
	bool			m_bLoggingToFile : 1;
};






//------------------------------------------------------------------------------
// FIXME: This really should inherit from something	more lightweight
//------------------------------------------------------------------------------

//------------------------------------------------------------------------------
// Purpose : Shadow control entity
//------------------------------------------------------------------------------

class CGlobalEventLog : public CAutoGameSystemPerFrame
{
	template < std::meta::info, const auto & > friend struct ks::closed_set;
public:
	typedef enum
	{
		GLOBAL_EVENT_NPCS = 0,

		GLOBAL_EVENT_MAX
	} EGlobalEvent;

public:
	CGlobalEventLog( );

	CGlobalEvent	*GetGlobalEvent( EGlobalEvent GlobalEvent );

	CGlobalEvent	*CreateEvent( const char *pszName, bool bIsHighLevel, CGlobalEvent *pParent = nullptr );
	CGlobalEvent	*CreateTempEvent( const char *pszName, CGlobalEvent *pParent = nullptr );
	void			RemoveEvent( CGlobalEvent *pEvent );

	void			AddKeyValue( CGlobalEvent *pEvent, bool bVarying, const char *pszKey, const char *pszValueFormat, ... );

	void			SendUpdate( );

protected:
	void PostInit_Impl( );
	void FrameUpdatePostEntityThink_Impl( );

private:
	unsigned int					m_nNextID;
	std::vector< CGlobalEvent * >	m_Events;
	std::vector< CGlobalEvent * >	m_TempEvents;
	std::vector< CGlobalEvent * >	m_DirtyEvents;
	CGlobalEvent					*m_pGlobalEvents[ GLOBAL_EVENT_MAX ];
};

extern CGlobalEventLog	GlobalEventLog;

extern Vector g_vecAttackDir;

extern bool g_fGameOver;

extern ConVar g_Language;






// Armor given by a battery
inline constexpr auto MAX_NORMAL_BATTERY = 100;

// Ammo counts given by ammo items
inline constexpr auto SIZE_AMMO_PISTOL = 20;

inline constexpr auto SIZE_AMMO_PISTOL_LARGE = 100;

inline constexpr auto SIZE_AMMO_SMG1 = 45;

inline constexpr auto SIZE_AMMO_SMG1_LARGE = 225;

inline constexpr auto SIZE_AMMO_AR2 = 20;

inline constexpr auto SIZE_AMMO_AR2_LARGE = 100;

inline constexpr auto SIZE_AMMO_RPG_ROUND = 1;

inline constexpr auto SIZE_AMMO_SMG1_GRENADE = 1;

inline constexpr auto SIZE_AMMO_BUCKSHOT = 20;

inline constexpr auto SIZE_AMMO_357 = 6;

inline constexpr auto SIZE_AMMO_357_LARGE = 20;

inline constexpr auto SIZE_AMMO_CROSSBOW = 6;

inline constexpr auto SIZE_AMMO_AR2_ALTFIRE = 1;

inline constexpr auto SIZE_AMMO_FLECHETTE = 60;

inline constexpr auto SIZE_AMMO_URANIUM = 30;

inline constexpr auto SF_ITEM_START_CONSTRAINED = 0x00000001;

inline constexpr auto SF_ITEM_MUST_EXIST = 0x00000002; // prevent the procedural population system from modifying this item

	void InstallGameRules();

	// Create user messages for game here, calls into static player class creation functions
	void RegisterUserMessages( void );

inline CMultiplayRules* MultiplayRules()
{
	return static_cast<CMultiplayRules*>(g_pGameRules);
}




const float GenerationStepSize = 25.0f;			// (30) was 20, but bots can't fit always fit

const float JumpHeight = 41.8f;					// if delta Z is less than this, we can jump up on it

const float JumpCrouchHeight = 58.0f;			// (48) if delta Z is less than or equal to this, we can jumpcrouch up on it

// TERROR: Increased DeathDrop from 200, since zombies don't take falling damage
const float DeathDrop = 200.0f;					// (300) distance at which we will die if we fall - should be about 600, and pay attention to fall damage during pathfind

const float ClimbUpHeight = JumpCrouchHeight;	// CSBots assume all jump up links are reachable

const float CliffHeight = 300.0f;				// height which we consider a significant cliff which we would not want to fall off of

// TERROR: Converted these values to use the same numbers as the player bounding boxes etc
inline constexpr auto HalfHumanWidth = 16;

inline constexpr auto HalfHumanHeight = 35.5;

inline constexpr auto HumanHeight = 71;

inline constexpr auto HumanEyeHeight = 62;

inline constexpr auto HumanCrouchHeight = 55;

inline constexpr auto HumanCrouchEyeHeight = 37;

inline constexpr auto NAV_MAGIC_NUMBER = 0xFEEDFACE; // to help identify nav files

inline constexpr auto UNDEFINED_PLACE = 0; // ie: "no place"

inline constexpr auto ANY_PLACE = 0xFFFF;

extern std::vector< CTeam * > g_Teams;

extern CTeam *GetGlobalTeam( int iIndex );

extern int GetNumberOfTeams( void );

extern const char* GetTeamName( int iTeam );

//-----------------------------------------------------------------------------
// Purpose: points at which vehicles can spawn, restricted by team
//-----------------------------------------------------------------------------
class CTeamVehicleSpawnPoint : public CTeamSpawnPoint
{
	[[no_unique_address]] ks::kind_stamp< CTeamVehicleSpawnPoint > m_kindStamp{ this };
	DECLARE_CLASS( CTeamVehicleSpawnPoint, CTeamSpawnPoint );
public:
	void	Activate_Impl( void );
	bool	IsValid( void );

	[[= ks::reflect::Key{ .name = "OnVehicleSpawn" } ]] COutputEvent m_OnVehicleSpawn;

	DECLARE_DATADESC();
};


inline CTeamplayRules* TeamplayGameRules()
{
	return static_cast<CTeamplayRules*>(g_pGameRules);
}

// Purpose: round based game rule convars shared by the multiplayer rules.

extern ConVar mp_respawnwavetime;

	extern ConVar mp_showroundtransitions;

	extern ConVar mp_enableroundwaittime;

	extern ConVar mp_showcleanedupents;

	extern ConVar mp_bonusroundtime;

	extern ConVar mp_restartround;

	extern ConVar mp_winlimit;

	extern ConVar mp_stalemate_timelimit;

	extern ConVar mp_stalemate_enable;

// Utility function
bool FindInList( const char **pStrings, const char *pToFind );



// Purpose: Template entities are used by spawners to create copies of entities
//			that were configured by the level designer. This allows us to spawn
//			entities with arbitrary sets of key/value data and entity I/O
//			connections.


int			Templates_Add(CBaseEntity *pEntity, const char *pszMapData, int nLen, int nHammerID=-1);

string_t	Templates_FindByIndex( int iIndex );

int			Templates_GetStringSize( int iIndex );

string_t	Templates_FindByTargetName(const char *pszName);

void		Templates_ReconnectIOForGroup( CPointTemplate *pGroup );

// Some templates have Entity I/O connecting the entities within the template.
// Unique versions of these templates need to be created whenever they're instanced.
void		Templates_StartUniqueInstance( void );

bool		Templates_IndexRequiresEntityIOFixup( int iIndex );

char		*Templates_GetEntityIOFixedMapData( int iIndex );

// Used by Foundry.
void		Templates_RemoveByHammerID( int nHammerID );

// Save / Restore

inline constexpr auto VOICE_MAX_PLAYERS = MAX_PLAYERS;

inline constexpr auto VOICE_MAX_PLAYERS_DW = ((VOICE_MAX_PLAYERS / 32) + !!(VOICE_MAX_PLAYERS & 31));

inline constexpr auto VOICE_DEFAULT_PROXIMITY_RANGE = 1200; //100 feet


// The game's voice rules (single implementation, defined by the game: cs_gamerules.cpp).
class IVoiceGameMgrHelper
{
public:
	// Called each frame to determine which players are allowed to hear each other.	This overrides
	// whatever squelch settings players have.
	bool		CanPlayerHearPlayer(CBasePlayer *pListener, CBasePlayer *pTalker, bool &bProximity );
};

// CVoiceGameMgr manages which clients can hear which other clients.
class CVoiceGameMgr
{
public:
						CVoiceGameMgr();
	~CVoiceGameMgr();
	
	bool				Init(
		IVoiceGameMgrHelper *m_pHelper,
		int maxClients
		);

	void				SetHelper(IVoiceGameMgrHelper *pHelper);

	// Updates which players can hear which other players.
	// If gameplay mode is DM, then only players within the PVS can hear each other.
	// If gameplay mode is teamplay, then only players on the same team can hear each other.
	// Player masks are always applied.
	void				Update(double frametime);

	// Called when a new client connects (unsquelches its entity for everyone).
	void				ClientConnected(struct edict_t *pEdict);

	// Called on ClientCommand. Checks for the squelch and unsquelch commands.
	// Returns true if it handled the command.
	bool				ClientCommand(CBasePlayer *pPlayer, const CCommand &args );

	bool				CheckProximity( int iDistance );
	void				SetProximityDistance( int iDistance );

	bool				IsPlayerIgnoringPlayer( int iTalker, int iListener );

private:

	// Force it to update the client masks.
	void				UpdateMasks();

private:
	IVoiceGameMgrHelper	*m_pHelper;
	int					m_nMaxPlayers;
	double				m_UpdateInterval;						// How long since the last update.
	int					m_iProximityDistance;
};

// Use this to access CVoiceGameMgr.
CVoiceGameMgr* GetVoiceGameMgr();






// Purpose: Player-driven Voting System for Multiplayer Source games (currently implemented for TF2)

inline constexpr auto MAX_CREATE_ERROR_STRING = 96;

// TODO: look into doing enum instead of string compares here - mtw
inline constexpr const char *VOTEISSUE_NAME_KICK = "Kick";

inline constexpr const char *VOTEISSUE_NAME_CHANGELEVEL = "ChangeLevel";

inline constexpr const char *VOTEISSUE_NAME_NEXTLEVEL = "NextLevel";

inline constexpr const char *VOTEISSUE_NAME_SWAPTEAMS = "SwapTeams";

inline constexpr const char *VOTEISSUE_NAME_SCRAMBLE = "ScrambleTeams";

inline constexpr const char *VOTEISSUE_NAME_RESTARTGAME = "RestartGame";

inline constexpr const char *VOTEISSUE_NAME_SURRENDER = "Surrender";

inline constexpr const char *VOTEISSUE_NAME_REMATCH = "Rematch";

inline constexpr const char *VOTEISSUE_NAME_CONTINUE = "ContinueGame";

inline constexpr const char *VOTEISSUE_NAME_PAUSEMATCH = "PauseMatch";

inline constexpr const char *VOTEISSUE_NAME_UNPAUSEMATCH = "UnpauseMatch";

inline constexpr const char *VOTEISSUE_NAME_LOADBACKUP = "LoadBackup";

inline constexpr const char *VOTEISSUE_NAME_READYFORMATCH = "ReadyForMatch";

inline constexpr const char *VOTEISSUE_NAME_NOTREADYFORMATCH = "NotReadyForMatch";

inline constexpr const char *VOTEISSUE_NAME_STARTTIMEOUT = "StartTimeOut";

extern CVoteController *g_voteControllerGlobal;

extern CVoteController *g_voteControllerCT;

extern CVoteController *g_voteControllerT;

class CEventLog : public CGameEventListener, public CBaseGameSystem
{
	template < std::meta::info, const auto & > friend struct ks::closed_set;
	
public:
	CEventLog();
	~CEventLog();

public: // game event handling
	
	void FireGameEvent( IGameEvent * event );
	
public: // CBaseGameSystem overrides

	bool Init_Impl();
	//virtual void Shutdown() {}

	void FormatPlayer( CBaseEntity *ent, char *str, int len ) const;
	const char *FormatPlayer( CBaseEntity *ent ) const;

	enum
	{
		PLAYER_LOGINFO_SIZE = 256,
	};

protected:

	bool PrintEvent( IGameEvent * event );
	bool PrintEvent_Impl( IGameEvent * event );
	bool PrintGameEvent( IGameEvent * event );
	bool PrintPlayerEvent( IGameEvent * event );
	bool PrintTeamEvent( IGameEvent * event );
	bool PrintOtherEvent( IGameEvent * event );
};

extern CEventLog *GameLogSystem();


class CHLTVGameEvent
{
public:
		int			m_Tick;		// tick of this command
		int			m_Priority; // game event priority
		IGameEvent	*m_Event;	// IGameEvent
};

// Orders events by tick; transparent so the history can be searched by tick.
struct CHLTVGameEventLess
{
	using is_transparent = void;
	bool operator()( const CHLTVGameEvent &e1, const CHLTVGameEvent &e2 ) const { return e1.m_Tick < e2.m_Tick; }
	bool operator()( const CHLTVGameEvent &e, int tick ) const { return e.m_Tick < tick; }
	bool operator()( int tick, const CHLTVGameEvent &e ) const { return tick < e.m_Tick; }
};

class CHLTVDirector : public CGameEventListener, public CBaseGameSystemPerFrame
{
	template < std::meta::info, const auto & > friend struct ks::closed_set;
public:
	DECLARE_CLASS_NOBASE( CHLTVDirector );

	char const *Name_Impl() { return "CHLTVDirector"; }

	CHLTVDirector();
	~CHLTVDirector();

	void AddHLTVServer( IHLTVServer *hltv );
	void AddHLTVServer_Impl( IHLTVServer *hltv ); // give the director an HLTV interface 
	void RemoveHLTVServer( IHLTVServer *hltv );
	IHLTVServer* GetHLTVServer( int nIndex ) { return m_HltvServers[ nIndex ].m_pHLTVServer; }
	int GetHLTVServerCount() { return std::ssize( m_HltvServers ); }
	int		GetDirectorTick( void );	// get current broadcast tick from director
	int		GetPVSEntity( void ); // get current view entity (PVS)
	Vector	GetPVSOrigin( void ); // get current PVS origin, if PVS entity is 0
	float	GetDelay( void ); // returns current delay in seconds
	bool	IsActive( void );

	const char** GetModEvents(  );
	const char** GetModEvents_Impl(); // returns list of event names forwarded to HLTV clients

	void	BuildCameraList( void );

	// Starts automatic recording of the current session
	void	StartAutoRecording( void );
		
public: // game event handling
	void	FireGameEvent( IGameEvent * event );
	
public: // CBaseGameSystem overrides

	bool	Init_Impl();
	void	Shutdown_Impl();
	void	FrameUpdatePostEntityThink_Impl();
	void	LevelInitPostEntity_Impl();
	const char	*GetFixedCameraEntityName( void ) { return "point_viewcontrol"; }

			bool	SetCameraMan( int iPlayerIndex );
			int		GetCameraMan() { return m_iCameraManIndex; }

protected:

	void	StartNewShot();	
	void	StartRandomShot();
	void	StartDelayMessage();
	void	StartBestFixedCameraShot(bool bForce);
	void	StartBestPlayerCameraShot();
	void	StartFixedCameraShot(int iCamera, int iTarget);
	void	StartChaseCameraShot(int iTarget1, int iTarget2, int distance, int phi, int theta, bool bInEye);
	void	UpdateSettings();
	void	AnalyzePlayers();
	void 	AnalyzeCameras();
	bool	StartCameraManShot();
	void	StartInstantBroadcastShot();
	void	FinishCameraManShot();
	void	BuildActivePlayerList();
	const CHLTVGameEvent *FindBestGameEvent();
	void CreateShotFromEvent( const CHLTVGameEvent *ge );
	void	CreateShotFromEvent_Impl( const CHLTVGameEvent *ge );

	// events with equal ticks stay in arrival order
	using EventHistory_t = std::multiset<CHLTVGameEvent, CHLTVGameEventLess>;

	EventHistory_t::const_iterator FindFirstEvent( int tick ) const; // finds first event >= tick
	void	CheckHistory();
	void	RemoveEventsFromHistory(int tick); // removes all commands < tick, or all if tick -1
	
	struct HltvServerRecord_t
	{
		IHLTVServer		*m_pHLTVServer;	// interface to servers HLTV object
		CBasePlayer		*m_pHLTVClient; // the HLTV fake client
	};
	std::vector< HltvServerRecord_t > m_HltvServers;

	float			m_fDelay;	// hltv delay in seconds
	int				m_nBroadcastTick; // world time that is currently "on the air"
	int				m_iPVSEntity;	// entity for PVS center
	Vector			m_vPVSOrigin;	// PVS origin if PVS entity is 0
	int				m_iCameraMan;	//  >0 if current view entity is a cameraman
	int				m_nNextShotTick;	// time for the next scene cut
	int				m_iLastPlayer;		// last player in random rotation

	int				m_nNextAnalyzeTick;	
		
	int				m_nNumFixedCameras;	//number of cameras in current map
	CBaseEntity		*m_pFixedCameras[MAX_NUM_CAMERAS]; // fixed cameras (point_viewcontrol)
	
	int				m_nNumActivePlayers;	//number of cameras in current map
	CBasePlayer		*m_pActivePlayers[MAX_PLAYERS]; // fixed cameras (point_viewcontrol)
	int				m_iCameraManIndex;		// entity index of current camera man or 0
	
	EventHistory_t	m_EventHistory;
};

extern IGameSystem* HLTVDirectorSystem();

extern CHLTVDirector* HLTVDirector();



// Purpose: Client-server neutral effects interface

//-----------------------------------------------------------------------------
// Forward declarations
//-----------------------------------------------------------------------------

//-----------------------------------------------------------------------------
// Client-server neutral effects interface
//-----------------------------------------------------------------------------


// Player / Client related functions
// Most of this is implemented in gameinterface.cpp, but some of it is per-mod
// in files like cs_gameinterface.cpp, etc.
class CServerGameClients {
public:
  bool ClientConnect(edict_t *pEntity, char const *pszName,
                             char const *pszAddress, char *reject,
                             int maxrejectlen);
  void ClientActive(edict_t *pEntity, bool bLoadGame);
  void ClientFullyConnect(edict_t *pEntity);
  void ClientDisconnect(edict_t *pEntity);
  void ClientPutInServer(edict_t *pEntity, const char *playername);
  void ClientCommand(edict_t *pEntity, const CCommand &args);
  void ClientSettingsChanged(edict_t *pEntity);
  void ClientSetupVisibility(edict_t *pViewEntity, edict_t *pClient,
                                     unsigned char *pvs, int pvssize);
  float ProcessUsercmds(edict_t *player, bf_read *buf, int numcmds,
                                int totalcmds, int dropped_packets, bool ignore,
                                bool paused);
  // Player is running a command
  void PostClientMessagesSent(void);
  void SetCommandClient(int index);
  void *GetPlayerState(edict_t *player);
  void ClientEarPosition(edict_t *pEntity, Vector *pEarOrigin);
  bool
  ClientReplayEvent(edict_t *pEdict,
                    const ClientReplayEventParams_t &params);

  void GetPlayerLimits(int &minplayers, int &maxplayers,
                               int &defaultMaxPlayers) const;

  // returns number of delay ticks if player is in Replay mode (0 = no delay)
  int GetReplayDelay(edict_t *player, int &entity);
  // Anything this game .dll wants to add to the bug reporter text (e.g., the
  // entity/model under the picker crosshair)
  //  can be added here
  void GetBugReportInfo(char *buf, int buflen);

  // A player sent a voice packet
  void ClientVoice(edict_t *pEdict);

  void NetworkIDValidated(const char *pszUserName,
                                  const char *pszNetworkID,
                                  CPlayerId playerUID);
  int GetMaxSplitscreenPlayers();
  int GetMaxHumanPlayers();

  // The client has submitted a keyvalues command
  void ClientCommandKeyValues(edict_t *pEntity, KeyValues *pKeyValues);

  // Server for supplied client name
  const char *ClientNameHandler(uint64 xuid,
                                        const char *pchName);

  void ClientSvcUserMessage(edict_t *pEntity, int nType,
                                    int nPassthrough, uint32 cbSize,
                                    const void *pvBuffer);
};

class CServerGameDLL {
public:
  bool DLLInit(CreateInterfaceFn engineFactory,
                       CreateInterfaceFn physicsFactory,
                       CreateInterfaceFn fileSystemFactory,
                       CGlobalVars *pGlobals);
  void DLLShutdown(void);
  // Get the simulation interval (must be compiled with identical values into
  // both client and game .dll for MOD!!!)
  float GetTickInterval(void) const;
  bool GameInit(void);
  void GameShutdown(void);
  bool LevelInit(const char *pMapName, char const *pMapEntities,
                         char const *pOldLevel, char const *pLandmarkName,
                         bool loadGame, bool background);
  void ServerActivate(edict_t *pEdictList, int edictCount,
                              int clientMax);
  void LevelShutdown(void);
  void GameFrame(bool simulating); // could be called multiple times
                                           // before sending data to clients
  void
  PreClientUpdate(bool simulating); // called after all GameFrame() calls,
                                    // before sending data to clients

  ServerClass *GetAllServerClasses(void);
  const char *GetGameDescription(void);
  void CreateNetworkStringTables(void);

  bool IsRestoring();

  CStandardSendProxies *GetStandardSendProxies();

  void PostInit();
  void Think(bool finalTick);

  void OnQueryCvarValueFinished(QueryCvarCookie_t iCookie,
                                        edict_t *pPlayerEntity,
                                        EQueryCvarValueStatus eStatus,
                                        const char *pCvarName,
                                        const char *pCvarValue);

  void PreSaveGameLoaded(char const *pSaveName, bool bInGame);

  // Returns true if the game DLL wants the server not to be made public.
  // Used by commentary system to hide multiplayer commentary servers from the
  // master.
  bool ShouldHideServer(void);

  void InvalidateMdlCache();

  // Called to apply lobby settings to a dedicated server
  void ApplyGameSettings(KeyValues *pKV);

  void GetMatchmakingTags(char *buf, std::size_t bufSize);

  void ServerHibernationUpdate(bool bHibernating);

  bool ShouldAllowDirectConnect(void);
  bool FriendsReqdForDirectConnect(void);
  bool IsLoadTestServer(void);

  bool IsValveDS(void);

  // Builds extended server info for new connecting client
  KeyValues *GetExtendedServerInfoForNewClient();

  // Marks the queue matchmaking game as starting
  void ReportGCQueuedMatchStart(int32 iReservationStage,
                                        uint32 *puiConfirmedAccounts,
                                        int numConfirmedAccounts);

  // Precaches particle systems defined in the specific file
  void PrecacheParticleSystemFile(const char *pParticleSystemFile);

  // Matchmaking game data buffer
  void GetMatchmakingGameData(char *buf, std::size_t bufSize);

  float m_fAutoSaveDangerousTime;
  float m_fAutoSaveDangerousMinHealthToCommit;
  bool m_bIsHibernating;

  // Returns which encryption key to use for messages to be encrypted for TV
  EncryptedMessageKeyType_t
  GetMessageEncryptionKey(INetMessage *pMessage);

  // If server game dll needs more time before server process quits then
  // it should return true to hold game server reservation from this interface
  // method. If this method returns false then the server process will clear the
  // reservation and might shutdown to meet uptime or memory limit requirements.
  bool
  ShouldHoldGameServerReservation(float flTimeElapsedWithoutClients);

  // Pure server validation failed for the given client, client supplied
  // data is included in the payload
  void OnPureServerFileValidationFailure(
      edict_t *edictClient, const char *path, const char *fileName, uint32 crc,
      int32 hashType, int32 len, int packNumber, int packFileID);

  // Last chance validation on connect packet for the client, non-NULL return
  // value causes the client connect to be aborted with the provided error
  char const *ClientConnectionValidatePreNetChan(bool bGameServer,
                                                         char const *adr,
                                                         int nAuthProtocol,
                                                         uint64 ullPlayerID);

  // validate if player is a caster and add them to the active caster list
  bool ValidateAndAddActiveCaster(const CPlayerId &playerUID);

  // Network channel notification from engine to game server code
  void OnEngineClientNetworkEvent(edict_t *edictClient,
                                          uint64 ullPlayerID, int nEventType,
                                          void *pvParam);

  void EngineGotvSyncPacket(const ks::net::CEngineGotvSyncPacket *pPkt);

  // GOTV client attempt redirect over SDR
  bool OnEngineClientProxiedRedirect(uint64 ullClient,
                                             const char *adrProxiedRedirect,
                                             const char *adrRegular);

private:
  // This can just be a wrapper on MapEntity_ParseAllEntities, but CS does some
  // tricks in here with the entity list.
  void LevelInit_ParseAllEntities(const char *pMapEntities);
  void LoadMessageOfTheDay();
};

// Normally, when the engine calls ClientPutInServer, it calls a global function
// in the game DLL by the same name. Use this to override the function that it
// calls. This is used for bots.
typedef CBasePlayer *(*ClientPutInServerOverrideFn)(edict_t *pEdict,
                                                    const char *playername);

void ClientPutInServerOverride(ClientPutInServerOverrideFn fn);

// --------------------------------------------------------------------------------------------
// // Entity list management stuff.
// --------------------------------------------------------------------------------------------
// // These are created for map entities in order as the map entities are
// spawned.
class CMapEntityRef {
public:
  int m_iEdict; // Which edict slot this entity got. -1 if CreateEntityByName
                // failed.
  int m_iSerialNumber; // The edict serial number. TODO used anywhere ?
};

extern std::vector<CMapEntityRef> g_MapEntityRefs;

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
class CMapLoadEntityFilter {
public:
  bool ShouldCreateEntity(const char *pClassname);

  CBaseEntity *CreateNextEntity(const char *pClassname);
};

bool IsEngineThreaded();

class CServerGameTags {
public:
  void GetTaggedConVarList(KeyValues *pCvarTagList);
};

inline CServerGameTags s_Singleton_CServerGameTags;
