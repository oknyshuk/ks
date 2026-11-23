// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

module;
#include "datacache/idatacache.h"
#include "engine_entry.h"
#include "eiface.h"
#include "engine/IEngineSound.h"
#include "engine/IEngineTrace.h"
#include "engine/IStaticPropMgr.h"
#include "engine/iblackbox.h"
#include "engine/ivdebugoverlay.h"
#include "gametypes.h"
#include "igameevents.h"
#include "ivoiceserver.h"
#include "matchmaking/imatchframework.h"
#include "networkvar.h"
#include "particles/particles.h"
#include "scenefilecache/ISceneFileCache.h"
#include "server_class.h"
#include "studio.h"
#include "tier2/tier2_logging.h"
#include "vphysics_interface.h"
#include "vscript/ivscript.h"
#include "shareddefs.h"
module ks.server;

import std;
import std.compat;
import ks.core.basetypes;
import ks.core.cmdline;
import ks.core.dbg;
import ks.core.numeric;
import ks.core.platform;
import ks.core.random;
import ks.core.threadtools;
import ks.core.types;
import ks.core.vprof;
import ks.game.entity_cast;
import ks.math.aabb;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.ssemath;
import ks.math.vector;
import ks.platform;
import ks.tier1.bitbuf;
import ks.tier1.convar;
import ks.tier1.cvar;
import ks.tier1.functors;
import ks.tier1.iappsystem;
import ks.tier1.iconvar;
import ks.tier1.icvar;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import ks.tier1.keyvalues;
import ks.tier1.reflect_wirevar;
import ks.tier1.registry;
import ks.tier1.strtools;
import ks.vstdlib.jobthread;
import :shared_defs;
import :game_system;
import :entity_io;
import :entity;
import :sharedvar;
import :physics;
import :animating;
import :combat_character;
import :triggers;
import :env;
import :effects;
import :sound;
import :tempent;
import :logic;
import :gamerules;
import :vscript_glue;
import :weapon_info;
import :entity_list;
import :breakable;
import :props;
import :player;
import :reflect_fields;
import :entity_handle;
import :nav;
import :flex;
import :brush;
import :cstrike15.bot.bot;
import :cstrike15.bot.cs_bot;
import :cstrike15.weapons;
import :cstrike15.gamerules;
import :cstrike15.nav;
import :cstrike15.player;
import :cstrike15.stats;
import :phys_objects;
import :functors;
import ks.game.shareddefs;
import ks.game.gamemovement;
import ks.game.mapentities_shared;
import ks.tier1.playerid;
import :entity_kinds;

class CBaseAnimating;
class CBaseEntity;
class CBasePlayer;
class CCSPlayer;
class CSound;
class CTimedEventMgr;
class CUserCmd;
class IGameSystem;

using namespace ::ks::reflect;

// Purpose: encapsulates and implements all the accessing of the game dll from external
//			sources (only the engine at the time of writing)
//			This files ONLY contains functions and data necessary to build an interface
//			to external modules

ConVar occlusion_test_shadow_length( side_registry(), "occlusion_test_shadow_length", "144", FCVAR_RELEASE, "Max length of completely occluded shadow to consider a player for occlusion test. If shadow provably stops at this distance, the player may be considered for occlusion test. For longer shadows, we just don't do occlusion because we are not likely to find full occlusion when one of the boxes is expanded too much." );
//ConVar occlusion_test_margins( "occlusion_test_margins", "36", FCVAR_RELEASE, "Amount by which the player bounding box is expanded for occlusion test. This margin should be large enough to accommodate player movement within a frame or two, and the longest weapon they might hold. Shadow does not take this into account." ); // default: 360 (max speed) / 30 ( give it a couple of frames) + however much the biggest weapon can stick out
ConVar occlusion_test_camera_margins( side_registry(), "occlusion_test_camera_margins", "12", FCVAR_RELEASE, "Amount by which the camera (viewer's eye) is expanded for occlusion test. This should be large enough to accommodate eye's movement within a frame or two" ); // default: 360 (max speed) / 30 ( give it a couple of frames)
ConVar occlusion_test_jump_margin( side_registry(), "occlusion_test_jump_margin", "12", FCVAR_RELEASE, "Amount by which the player bounding box is expanded up for occlusion test to account for jumping. This margin should be large enough to accommodate player movement within a frame or two. Affects both camera box and player box." ); // default: 360 (max speed) / 30 ( give it a couple of frames) + however much the biggest weapon can stick out
//ConVar occlusion_test_shadow_max_distance( "occlusion_test_shadow_max_distance", "1500", FCVAR_RELEASE, "Max distance at which to consider shadows for occlusion computations" );
ConVar pvs_min_player_distance( side_registry(), "pvs_min_player_distance", "1500", FCVAR_RELEASE, "Min distance to player at which PVS is used. At closer distances, PVS assumes we can see a shadow or something else from the player, so it's safer to just always be \"Visible\"" );

bool ShouldHideAllPlayers() { return false; }

IUploadGameStats *gamestatsuploader = nullptr;

CTimedEventMgr g_NetworkPropertyEventMgr;

std::vector<CMapEntityRef> g_MapEntityRefs;

// Engine interfaces.
IVEngineServer	*engine = nullptr;
IVoiceServer	*g_pVoiceServer = nullptr;
IFileSystem		*filesystem = nullptr;
INetworkStringTableContainer *networkstringtable = nullptr;
IStaticPropMgrServer *staticpropmgr = nullptr;
CUniformRandomStream *random_valve = nullptr;
IEngineSound *enginesound = nullptr;
ISpatialPartition *partition = nullptr;
IVModelInfo *modelinfo = nullptr;
IEngineTrace *enginetrace = nullptr;
CFileLoggingListener *filelogginglistener = nullptr;
IGameEventManager2 *gameeventmanager = nullptr;
IDataCache *datacache = nullptr;
IVDebugOverlay * debugoverlay = nullptr;
ISoundEmitterSystemBase *soundemitterbase = nullptr;
ISceneFileCache *scenefilecache = nullptr;
IScriptManager *scriptmanager = nullptr;
IBlackBox *blackboxrecorder = nullptr;

IGameSystem *SoundEmitterSystem();
void SoundSystemPreloadSounds( void );

bool ModelSoundsCacheInit();
void ModelSoundsCacheShutdown();

void SceneManager_ClientActive( CBasePlayer *player );

extern ConVar sv_noclipduringpause;
ConVar sv_massreport( side_registry(), "sv_massreport", "0" );
ConVar sv_force_transmit_ents( side_registry(), "sv_force_transmit_ents", "0", FCVAR_RELEASE, "Will transmit all entities to client, regardless of PVS conditions (will still skip based on transmit flags, however)." );

ConVar sv_autosave( side_registry(), "sv_autosave", "1", 0, "Set to 1 to autosave game on level transition. Does not affect autosave triggers." );
ConVar *sv_maxreplay = nullptr;

ConVar sv_comp_mode_allow_dc( side_registry(), "sv_comp_mode_allow_dc", 
	"0", FCVAR_DEVELOPMENTONLY, 
	"Set this to 1 to allow direct connects in Competitive mode" );

ConVar sv_dc_friends_reqd(
	side_registry(), "sv_dc_friends_reqd",
	"0", FCVAR_RELEASE,
	"Set this to 0 to allow direct connects to a game in progress even if no presents are present" );

static ConVar *g_pcv_ThreadMode = nullptr;

// String tables
INetworkStringTable *g_pStringTableParticleEffectNames = nullptr;
INetworkStringTable *g_pStringTableEffectDispatch = nullptr;
INetworkStringTable *g_pStringTableVguiScreen = nullptr;
INetworkStringTable *g_pStringTableMaterials = nullptr;
INetworkStringTable *g_pStringTableInfoPanel = nullptr;
INetworkStringTable *g_pStringTableClientSideChoreoScenes = nullptr;
INetworkStringTable *g_pStringTableExtraParticleFiles = nullptr;
INetworkStringTable *g_pStringTableMovies = nullptr;

// Holds global variables shared between engine and game.
CGlobalVars *gpGlobals;
static int		g_nCommandClientIndex = -1;

// The chapter number of the current
static int		g_nCurrentChapterIndex = -1;

static ClientPutInServerOverrideFn g_pClientPutInServerOverride = nullptr;
static void UpdateChapterRestrictions( const char *mapname );


void ClientPutInServerOverride( ClientPutInServerOverrideFn fn )
{
	g_pClientPutInServerOverride = fn;
}

ConVar ai_post_frame_navigation( side_registry(), "ai_post_frame_navigation", "0" );

static bool g_bHeadTrackingEnabled = false;

bool IsHeadTrackingEnabled()
{
	return false;
}

//-----------------------------------------------------------------------------
// Purpose: 
// Output : int
//-----------------------------------------------------------------------------
int UTIL_GetCommandClientIndex( void )
{
	// -1 == unknown,dedicated server console
	// 0  == player 1

	// Convert to 1 based offset
	return (g_nCommandClientIndex+1);
}

//-----------------------------------------------------------------------------
// Purpose: 
// Output : CBasePlayer
//-----------------------------------------------------------------------------
CBasePlayer *UTIL_GetCommandClient( void )
{
	int idx = UTIL_GetCommandClientIndex();
	if ( idx > 0 )
	{
		return UTIL_PlayerByIndex( idx );
	}

	// HLDS console issued command
	return nullptr;
}

extern void InitializeCvars( void );

float			GetFloorZ(const Vector &origin);
void			UpdateAllClientData( void );
void			DrawMessageEntities();

// For now just using one big AI network
extern ConVar think_limit;

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void DrawAllDebugOverlays( void ) 
{
	NDebugOverlay::PurgeTextOverlays();

	// If in debug select mode print the selection entities name or classname
	if (CBaseEntity::m_bInDebugSelect)
	{
		CBasePlayer* pPlayer =  UTIL_PlayerByIndex( CBaseEntity::m_nDebugPlayer );

		if (pPlayer)
		{
			// First try to trace a hull to an entity
			CBaseEntity *pEntity = pPlayer->FindPickerEntity();

			if ( pEntity ) 
			{
				pEntity->DrawDebugTextOverlays();
				pEntity->DrawBBoxOverlay();
				pEntity->SendDebugPivotOverlay();
			}
		}
	}

	// --------------------------------------------------------
	//  Draw debug overlay lines 
	// --------------------------------------------------------
	UTIL_DrawOverlayLines();

	// In edit mode, a crosshair on the ground where the player looks
	if (engine->IsInEditMode() && UTIL_PlayerByIndex( CBaseEntity::m_nDebugPlayer ))
	{
		NDebugOverlay::DrawGroundCrossHairOverlay();
	}

	// PERFORMANCE: only do this in developer mode
	if ( g_pDeveloper->GetInt() )
	{
		// iterate through all objects for debug overlays
		const CEntInfo *pInfo = gEntList.FirstEntInfo();

		for ( ;pInfo; pInfo = pInfo->m_pNext )
		{
			CBaseEntity *ent = (CBaseEntity *)pInfo->m_pEntity;
			// HACKHACK: to flag off these calls
			if ( ent->m_debugOverlays || ent->m_pTimedOverlay )
			{
				MDLCACHE_CRITICAL_SECTION();
				ent->DrawDebugGeometryOverlays();
			}
		}
	}

	if ( sv_massreport.GetInt() )
	{
		// iterate through all objects for debug overlays
		const CEntInfo *pInfo = gEntList.FirstEntInfo();

		for ( ;pInfo; pInfo = pInfo->m_pNext )
		{
			CBaseEntity *ent = (CBaseEntity *)pInfo->m_pEntity;
			if (!ent->VPhysicsGetObject())
				continue;

			char tempstr[512];
			V_snprintf(tempstr, sizeof(tempstr),"%s: Mass: %.2f kg / %.2f lb (%s)", 
				STRING(ent->GetModelName()), ent->VPhysicsGetObject()->GetMass(), 
				kg2lbs(ent->VPhysicsGetObject()->GetMass()), 
				GetMassEquivalent(ent->VPhysicsGetObject()->GetMass()));
			ent->EntityText(0, tempstr, 0);
		}
	}

	// A hack to draw point_message entities w/o developer required
	DrawMessageEntities();
}

// enable threading of init functions on x360
static ConVar sv_threaded_init(side_registry(), "sv_threaded_init", "0");

static bool InitGameSystems( CreateInterfaceFn appSystemFactory )
{
	// The string system must init first + shutdown last
	IGameSystem::Add( GameStringSystem() );

	// Physics must occur before the sound envelope manager
	IGameSystem::Add( PhysicsGameSystem() );

	// Precache system must be next (requires physics game system)
	IGameSystem::Add( g_pPrecacheRegister );

	// Used to service deferred navigation queries for NPCs

	// Add game log system
	IGameSystem::Add( GameLogSystem() );

	// Add HLTV director 
	IGameSystem::Add( HLTVDirectorSystem() );

	// Add sound emitter
	IGameSystem::Add( SoundEmitterSystem() );

	// load Mod specific game events ( MUST be before InitAllSystems() so it can pickup the mod specific events)
	gameeventmanager->LoadEventsFromFile("resource/ModEvents.res");

	InstallBotControl();

	if ( !IGameSystem::InitAllSystems() )
		return false;

	// Due to dependencies, these are not autogamesystems
	if ( !ModelSoundsCacheInit() )
	{
		return false;
	}

	// Parse the particle manifest file & register the effects within it
//	ParseParticleEffects( false );

	InvalidateQueryCache();

	// create the Navigation Mesh interface
	TheNavMesh = NavMeshFactory();

	// init the gamestatsupload connection
	gamestatsuploader->InitConnection();

	return true;
}

CServerGameDLL g_ServerGameDLL;

bool CServerGameDLL::DLLInit( CreateInterfaceFn appSystemFactory, 
		CreateInterfaceFn physicsFactory, CreateInterfaceFn fileSystemFactory, 
		CGlobalVars *pGlobals)
{
	// The tier libraries are shared with the engine, which has connected them.
	if ( cvar == nullptr )
		return false;

	COM_TimestampedLog( "Factories - Start" );

	// The engine objects, reached directly.
	engine = &ks::eng::engine_server();
	g_pVoiceServer = &ks::eng::voice_server();
	networkstringtable = &ks::eng::string_tables_server();
	staticpropmgr = &ks::eng::static_props();
	random_valve = &GlobalUniformRandomStream();
	enginesound = &ks::eng::sound_server();
	::partition = &ks::eng::spatial_partition();
	modelinfo = &ks::eng::model_info_server();
	enginetrace = &ks::eng::trace_server();
	filelogginglistener = &ks::eng::file_logging_listener();
	gameeventmanager = &ks::eng::game_events();
	gamestatsuploader = &ks::eng::upload_game_stats();
	blackboxrecorder = &ks::eng::black_box();
	filesystem = g_pFullFileSystem;

	datacache = g_pDataCache;
	soundemitterbase = g_pSoundEmitterSystem;
	if ( !mdlcache )
		return false;
	scenefilecache = &g_SceneFileCache;

	if ( !CommandLine()->CheckParm( "-noscripting") )
	{
		scriptmanager = &g_ScriptManager;
	}

	if ( !g_pMatchFramework )
		return false;
	if ( IMatchExtensions *pIMatchExtensions = g_pMatchFramework->GetMatchExtensions() )
		pIMatchExtensions->RegisterExtensionInterface(
			INTERFACEVERSION_SERVERGAMEDLL, &ServerGameDLLEntry );

	COM_TimestampedLog( "Factories - Finish" );

	COM_TimestampedLog( "soundemitterbase->Connect" );

	// Yes, both the client and game .dlls will try to Connect, the soundemittersystem.dll will handle this gracefully
	if ( !soundemitterbase->Connect() )
		return false;

	if ( CommandLine()->FindParm( "-headtracking" ) )
		g_bHeadTrackingEnabled = true;

	// cache the globals
	gpGlobals = pGlobals;

	COM_TimestampedLog( "MathLib_Init" );

	MathLib_Init( 2.2f, 2.2f, 0.0f, 2.0f );

	// save these in case other system inits need them
	factorylist_t factories;
	factories.engineFactory = appSystemFactory;
	factories.fileSystemFactory = fileSystemFactory;
	factories.physicsFactory = physicsFactory;
	FactoryList_Store( factories );

	COM_TimestampedLog( "gameeventmanager->LoadEventsFromFile" );
	// load used game events  
	gameeventmanager->LoadEventsFromFile("resource/gameevents.res");

	COM_TimestampedLog( "InitializeCvars" );
	// init the cvar list first in case inits want to reference them
	InitializeCvars();
	
	COM_TimestampedLog( "g_pParticleSystemMgr->Init" );
	// The particle system manager is shared with the client, which supplies the query it simulates
	// with. The server only loads and precaches the definitions.
	bool bPrecacheParticles = true;
	if ( !g_pParticleSystemMgr->Init( nullptr, bPrecacheParticles ) )
	{
		return false;
	}

	sv_cheats = g_pCVar->FindVar( "sv_cheats" );
	if ( !sv_cheats )
		return false;

	g_pcv_ThreadMode = g_pCVar->FindVar( "host_thread_mode" );

	sv_maxreplay = g_pCVar->FindVar( "sv_maxreplay" );

	bool bInitSuccess = false;
	if ( sv_threaded_init.GetBool() )
	{
		CJob *pGameJob = new CJob( CreateFunctor( ParseParticleEffects, false ) );
		g_pThreadPool->AddJob( pGameJob );
		bInitSuccess = InitGameSystems( appSystemFactory );

		// FIXME: This method is a bit of a hack.
		// Try to update the screen every .06 seconds while waiting.
		float flLastUpdateTime = -1.0f;

		while( !pGameJob->IsFinished() )
		{
			float flTime = Plat_FloatTime();

			if ( flTime - flLastUpdateTime > .06f )
			{
				flLastUpdateTime = flTime;
				engine->RefreshScreenIfNecessary();
			}

			ThreadSleep( 0 );
		}
		pGameJob->Release();
	}
	else
	{
		COM_TimestampedLog( "ParseParticleEffects" );
		ParseParticleEffects( false );
		COM_TimestampedLog( "InitGameSystems - Start" );
		bInitSuccess = InitGameSystems( appSystemFactory );
		COM_TimestampedLog( "InitGameSystems - Finish" );
	}
	// try to get debug overlay, may be NULL if on HLDS
	debugoverlay = &ks::eng::debug_overlay();

	// init the gamestatsupload connection
	gamestatsuploader->InitConnection();

	// Load the game types.
	g_pGameTypes->Initialize();

	return true;
}

void CServerGameDLL::PostInit()
{
	IGameSystem::PostInitAllSystems();

}

void CServerGameDLL::DLLShutdown( void )
{

	// Due to dependencies, these are not autogamesystems
	ModelSoundsCacheShutdown();

	g_pParticleSystemMgr->Shutdown();

	char *pFilename = g_TextStatsMgr.GetStatsFilename();
	if ( !pFilename || !pFilename[0] )
	{
		g_TextStatsMgr.SetStatsFilename( "stats.txt" );
	}
	g_TextStatsMgr.WriteFile( filesystem );

	IGameSystem::ShutdownAllSystems();

	RemoveBotControl();

	// destroy the Navigation Mesh interface
	if (TheNavMesh)
	{
		delete TheNavMesh;
		TheNavMesh = nullptr;
	}

	ConVar_Unregister( side_registry().convars );
}

//-----------------------------------------------------------------------------
// Purpose: See shareddefs.h for redefining this.  Don't even think about it, though, for HL2.  Or you will pay.  ywb 9/22/03
// Output : float
//-----------------------------------------------------------------------------
float CServerGameDLL::GetTickInterval( void ) const
{
	float tickinterval = DEFAULT_TICK_INTERVAL;

// Ignoring this for now, server ops are abusing it
	// override if tick rate specified in command line
	if ( CommandLine()->CheckParm( "-tickrate" ) )
	{
		float tickrate = CommandLine()->ParmValue( "-tickrate", 0.0f );
		if ( tickrate > 0 )
		{
			float fDesiredTickInterval = 1.0f / tickrate;

			// quantize tick intervals to the nearest N / 512 fraction
			float fNumerator = std::floorf(fDesiredTickInterval * 512.0f + 0.5f);

			tickinterval = fNumerator / 512.0f;
		}

		tickinterval = clamp(tickinterval, MINIMUM_TICK_INTERVAL, MAXIMUM_TICK_INTERVAL);
	}

	return tickinterval;
}

// This is called when a new game is started. (restart, map)
bool CServerGameDLL::GameInit( void )
{
	ResetGlobalState();

	const char* szConfigName = "game.cfg";

	char szCommand[64];
	V_snprintf(szCommand, sizeof(szCommand), "exec %s\n", szConfigName);
	engine->ServerCommand( szCommand );

	engine->ServerExecute( );
	CBaseEntity::sm_bAccurateTriggerBboxChecks = true;
	
	IGameEvent *event = gameeventmanager->CreateEvent( "game_init" );
	if ( event )
	{
		gameeventmanager->FireEvent( event );
	}

	return true;
}

// This is called when a game ends (server disconnect, death, restart, load)
// NOT on level transitions within a game
void CServerGameDLL::GameShutdown( void )
{
	ResetGlobalState();
}

static bool g_OneWayTransition = false;
void Game_SetOneWayTransition( void )
{
	g_OneWayTransition = true;
}

static std::vector< EHANDLE > g_RestoredEntities;
// just for debugging, assert that this is the only time this function is called
static bool g_InRestore = false;

void AddRestoredEntity( CBaseEntity *pEntity )
{
	contract_assert( g_InRestore );
	if ( !pEntity )
		return;

	g_RestoredEntities.push_back( pEntity );
}

void EndRestoreEntities()
{
	if ( !g_InRestore )
		return;
		
	// The entire hierarchy is restored, so we can call GetAbsOrigin again.
	//CBaseEntity::SetAbsQueriesValid( true );

	// Call all entities' OnRestore handlers
	for ( int i = std::ssize( g_RestoredEntities )-1; i >=0; --i )
	{
		CBaseEntity *pEntity = g_RestoredEntities[i].Get();
		if ( pEntity && !pEntity->IsDormant() )
		{
			MDLCACHE_CRITICAL_SECTION();
			pEntity->OnRestore();
		}
	}

	g_RestoredEntities.clear(); g_RestoredEntities.shrink_to_fit();

	IGameSystem::OnRestoreAllSystems();

	g_InRestore = false;
	gEntList.CleanupDeleteList();

	// HACKHACK: UNDONE: We need to redesign the main loop with respect to save/load/server activate
	g_ServerGameDLL.ServerActivate( nullptr, 0, 0 );
	CBaseEntity::SetAllowPrecache( false );
}

void BeginRestoreEntities()
{
	if ( g_InRestore )
	{
		DevMsg( "BeginRestoreEntities without previous EndRestoreEntities.\n" );
		gEntList.CleanupDeleteList();
	}
	g_RestoredEntities.clear(); g_RestoredEntities.shrink_to_fit();
	g_InRestore = true;

	CBaseEntity::SetAllowPrecache( true );

	// No calls to GetAbsOrigin until the entire hierarchy is restored!
	//CBaseEntity::SetAbsQueriesValid( false );
}

//-----------------------------------------------------------------------------
// Purpose: This prevents sv.tickcount/gpGlobals->tickcount from advancing during restore which
//  would cause a lot of the NPCs to fast forward their think times to the same
//  tick due to some ticks being elapsed during restore where there was no simulation going on
//-----------------------------------------------------------------------------
bool CServerGameDLL::IsRestoring()
{
	return g_InRestore;
}

// Called any time a new level is started (after GameInit() also on level transitions within a game)
bool CServerGameDLL::LevelInit( const char *pMapName, char const *pMapEntities, char const *pOldLevel, char const *pLandmarkName, bool loadGame, bool background )
{
	CVProfScope _( "CServerGameDLL::LevelInit", 1, VPROF_BUDGETGROUP_OTHER_UNACCOUNTED, false, 0 );
	ResetWindspeed();
	UpdateChapterRestrictions( pMapName );

	// IGameSystem::LevelInitPreEntityAllSystems() is called when the world is precached
	// That happens either in LoadGameState() or in MapEntity_ParseAllEntities()
	if ( loadGame )
	{
		if ( pOldLevel )
		{
			gpGlobals->eLoadType = MapLoad_Transition;
		}
		else
		{
			gpGlobals->eLoadType = MapLoad_LoadGame;
		}

		BeginRestoreEntities();
		if ( !engine->LoadGameState( pMapName, 1 ) )
		{
			if ( pOldLevel )
			{
				MapEntity_ParseAllEntities( pMapEntities );
			}
			else
			{
				// Regular save load case
				return false;
			}
		}

		if ( pOldLevel )
		{
			engine->LoadAdjacentEnts( pOldLevel, pLandmarkName );
		}

		if ( g_OneWayTransition )
		{
			engine->ClearSaveDirAfterClientLoad();
		}

		if ( pOldLevel && sv_autosave.GetBool() == true && gpGlobals->maxClients == 1 )
		{
			// This is a single-player style level transition.
			// Queue up an autosave one second into the level
			CBaseEntity *pAutosave = CBaseEntity::Create( "logic_autosave", vec3_origin, vec3_angle, nullptr );
			if ( pAutosave )
			{
				g_EventQueue.AddEvent( pAutosave, "Save", 1.0, nullptr, nullptr );
				g_EventQueue.AddEvent( pAutosave, "Kill", 1.1, nullptr, nullptr );
			}
		}
	}
	else
	{
		if ( background )
		{
			gpGlobals->eLoadType = MapLoad_Background;
		}
		else
		{
			gpGlobals->eLoadType = MapLoad_NewGame;
		}

		// Clear out entity references, and parse the entities into it.
		g_MapEntityRefs = {};
		CMapLoadEntityFilter filter;
		MapEntity_ParseAllEntities( pMapEntities, &filter );

		// Now call the mod specific parse
		LevelInit_ParseAllEntities( pMapEntities );
	}

	// Check low violence settings for this map
	g_RagdollLVManager.SetLowViolence( pMapName );

	// Now that all of the active entities have been loaded in, precache any entities who need point_template parameters
	//  to be parsed (the above code has loaded all point_template entities)
	PrecachePointTemplates();

	// load MOTD from file into stringtable
	LoadMessageOfTheDay();

	// Sometimes an ent will Remove() itself during its precache, so RemoveImmediate won't happen.
	// This makes sure those ents get cleaned up.
	gEntList.CleanupDeleteList();

	g_AIFriendliesTalkSemaphore.Release();
	g_AIFoesTalkSemaphore.Release();
	g_OneWayTransition = false;

	// clear any pending autosavedangerous
	m_fAutoSaveDangerousTime = 0.0f;
	m_fAutoSaveDangerousMinHealthToCommit = 0.0f;

	return true;
}

//-----------------------------------------------------------------------------
// Purpose: called after every level change and load game, iterates through all the
//			active entities and gives them a chance to fix up their state
//-----------------------------------------------------------------------------
#ifdef DEBUG
bool g_bReceivedChainedActivate;
bool g_bCheckForChainedActivate;
#define BeginCheckChainedActivate() if (0) ; else { g_bCheckForChainedActivate = true; g_bReceivedChainedActivate = false; }
#define EndCheckChainedActivate( bCheck )	\
	if (0) ; else \
	{ \
		if ( bCheck ) \
		{ \
			char msg[ 1024 ];	\
			V_snprintf( msg, sizeof( msg ),  "Entity (%i/%s/%s) failed to call base class Activate()\n", pClass->entindex(), pClass->GetClassname(), STRING( pClass->GetEntityName() ) );	\
			contract_assert( g_bReceivedChainedActivate == true ); \
		} \
		g_bCheckForChainedActivate = false; \
	}
#else
#define BeginCheckChainedActivate()			((void)0)
#define EndCheckChainedActivate( bCheck )	((void)0)
#endif

void CServerGameDLL::ServerActivate( edict_t *pEdictList, int edictCount, int clientMax )
{
	// HACKHACK: UNDONE: We need to redesign the main loop with respect to save/load/server activate
	if ( g_InRestore )
		return;

	if ( gEntList.ResetDeleteList() != 0 )
	{
		Msg( "ERROR: Entity delete queue not empty on level start!\n" );
	}

	for ( CBaseEntity *pClass = gEntList.FirstEnt(); pClass != nullptr; pClass = gEntList.NextEnt(pClass) )
	{
		if ( pClass && !pClass->IsDormant() )
		{
			MDLCACHE_CRITICAL_SECTION();

			BeginCheckChainedActivate();
			pClass->Activate();
			
			// We don't care if it finished activating if it decided to remove itself.
			EndCheckChainedActivate( !( pClass->GetEFlags() & EFL_KILLME ) ); 
		}
	}

	IGameSystem::LevelInitPostEntityAllSystems();
	// No more precaching after PostEntityAllSystems!!!
	CBaseEntity::SetAllowPrecache( false );

	// only display the think limit when the game is run with "developer" mode set
	if ( !g_pDeveloper->GetInt() )
	{
		think_limit.SetValue( 0 );
	}

	// load the Navigation Mesh for this map
	TheNavMesh->Load();
	TheNavMesh->OnServerActivate();

	TheCSBots()->ServerActivate();
}

//-----------------------------------------------------------------------------
// Purpose: Called at the start of every game frame
//-----------------------------------------------------------------------------
ConVar  trace_report( side_registry(), "trace_report", "0" );

extern void GameStartFrame( void );
extern void ServiceEventQueue( void );
extern void Physics_RunThinkFunctions( bool simulating );
void CServerGameDLL::GameFrame( bool simulating )
{
	CVProfScope _( "CServerGameDLL::GameFrame", 1, VPROF_BUDGETGROUP_OTHER_UNACCOUNTED, false, 0 );

	// Don't run frames until fully restored
	if ( g_InRestore )
		return;

	g_bIsLogging = engine->IsLogEnabled();
	if ( CBaseEntity::IsSimulatingOnAlternateTicks() )
	{
		// only run simulation on even numbered ticks
		if ( gpGlobals->tickcount & 1 )
		{
			UpdateAllClientData();
			return;
		}
		// If we're skipping frames, then the frametime is 2x the normal tick
		gpGlobals->frametime *= 2.0f;
	}

	float oldframetime = gpGlobals->frametime;

	// Delete anything that was marked for deletion
	//  outside of server frameloop (e.g., in response to concommand)
	gEntList.CleanupDeleteList();

	{
		MDLCACHE_CRITICAL_SECTION();

		IGameSystem::FrameUpdatePreEntityThinkAllSystems();
		GameStartFrame();

		TheNavMesh->Update();

		{
			CVProfScope _( "gamestatsuploader->UpdateConnection", 1, VPROF_BUDGETGROUP_OTHER_UNACCOUNTED, false, 0 );
			gamestatsuploader->UpdateConnection();
		}
		{
			CVProfScope _( "UpdateQueryCache", 1, VPROF_BUDGETGROUP_OTHER_UNACCOUNTED, false, 0 );
			UpdateQueryCache();
		}

		Physics_RunThinkFunctions( simulating );
		
		IGameSystem::FrameUpdatePostEntityThinkAllSystems();

		// UNDONE: Make these systems IGameSystems and move these calls into FrameUpdatePostEntityThink()
		// service event queue, firing off any actions whos time has come
		ServiceEventQueue();
	}

	// free all ents marked in think functions
	gEntList.CleanupDeleteList();

	// FIXME:  Should this only occur on the final tick?
	UpdateAllClientData();

	if ( g_pGameRules )
	{
		CVProfScope _( "g_pGameRules->EndGameFrame", 1, VPROF_BUDGETGROUP_OTHER_UNACCOUNTED, false, 0 );
		g_pGameRules->EndGameFrame();
	}

	if ( trace_report.GetBool() )
	{
		int total = 0, totals[3];
		for ( int i = 0; i < 3; i++ )
		{
			totals[i] = enginetrace->GetStatByIndex( i, true );
			if ( totals[i] > 0 )
			{
				total += totals[i];
			}
		}

		if ( total )
		{
			Msg("Trace: %d, contents %d, enumerate %d\n", totals[0], totals[1], totals[2] );
		}
	}

	// Any entities that detect network state changes on a timer do it here.
	g_NetworkPropertyEventMgr.FireEvents();

	gpGlobals->frametime = oldframetime;
}

//-----------------------------------------------------------------------------
// Purpose: Called every frame even if not ticking
// Input  : simulating - 
//-----------------------------------------------------------------------------
void CServerGameDLL::PreClientUpdate( bool simulating )
{
	if ( !simulating )
		return;

	/*
	if (game_speeds.GetInt())
	{
		DrawMeasuredSections();
	}
	*/

//#ifdef _DEBUG  - allow this in release for now
	DrawAllDebugOverlays();
//#endif
	
	IGameSystem::PreClientUpdateAllSystems();

}

void CServerGameDLL::Think( bool finalTick )
{
	if ( m_fAutoSaveDangerousTime != 0.0f && m_fAutoSaveDangerousTime < gpGlobals->curtime )
	{
		// The safety timer for a dangerous auto save has expired
		CBasePlayer *pPlayer = UTIL_PlayerByIndex( 1 );

		if ( pPlayer && ( pPlayer->GetDeathTime() == 0.0f || pPlayer->GetDeathTime() > gpGlobals->curtime )
			&& !pPlayer->IsSinglePlayerGameEnding()
			)
		{
			if( pPlayer->GetHealth() >= m_fAutoSaveDangerousMinHealthToCommit )
			{
				// The player isn't dead, so make the dangerous auto save safe
				engine->ServerCommand( "autosavedangerousissafe\n" );
			}
		}

		m_fAutoSaveDangerousTime = 0.0f;
		m_fAutoSaveDangerousMinHealthToCommit = 0.0f;
	}
}

void CServerGameDLL::OnQueryCvarValueFinished( QueryCvarCookie_t iCookie, edict_t *pPlayerEntity, EQueryCvarValueStatus eStatus, const char *pCvarName, const char *pCvarValue )
{
}

// Called when a level is shutdown (including changing levels)
void CServerGameDLL::LevelShutdown( void )
{
	MDLCACHE_CRITICAL_SECTION();
	IGameSystem::LevelShutdownPreEntityAllSystems();

	// YWB:
	// This entity pointer is going away now and is corrupting memory on level transitions/restarts
	CSoundEnt::ShutdownSoundEnt();

	ClearDebugHistory();

	gEntList.Clear();

	InvalidateQueryCache();

	IGameSystem::LevelShutdownPostEntityAllSystems();

	// In case we quit out during initial load
	CBaseEntity::SetAllowPrecache( false );

	// reset the Navigation Mesh
	if ( TheNavMesh )
	{
		TheNavMesh->Reset();
	}

	g_nCurrentChapterIndex = -1;
	CStudioHdr::CActivityToSequenceMapping::ResetMappings();
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : 
// Output : ServerClass*
//-----------------------------------------------------------------------------
ServerClass* CServerGameDLL::GetAllServerClasses()
{
	return g_pServerClassHead;
}

const char *CServerGameDLL::GetGameDescription( void )
{
	return ::GetGameDescription();
}

void CServerGameDLL::CreateNetworkStringTables( void )
{
	// Create any shared string tables here (and only here!)
	// E.g.:  xxx = networkstringtable->CreateStringTable( "SceneStrings", 512 );
	g_pStringTableExtraParticleFiles = networkstringtable->CreateStringTable( "ExtraParticleFilesTable", MAX_PARTICLESYSTEMS_STRINGS, 0, 0, NSF_DICTIONARY_ENABLED );
	g_pStringTableParticleEffectNames = networkstringtable->CreateStringTable( "ParticleEffectNames", MAX_PARTICLESYSTEMS_STRINGS, 0, 0, NSF_DICTIONARY_ENABLED );
	g_pStringTableEffectDispatch = networkstringtable->CreateStringTable( "EffectDispatch", MAX_EFFECT_DISPATCH_STRINGS );
	g_pStringTableVguiScreen = networkstringtable->CreateStringTable( "VguiScreen", MAX_VGUI_SCREEN_STRINGS );
	g_pStringTableMaterials = networkstringtable->CreateStringTable( "Materials", MAX_MATERIAL_STRINGS, 0, 0, NSF_DICTIONARY_ENABLED );
	g_pStringTableInfoPanel = networkstringtable->CreateStringTable( "InfoPanel", MAX_INFOPANEL_STRINGS );
	g_pStringTableClientSideChoreoScenes = networkstringtable->CreateStringTable( "Scenes", MAX_CHOREO_SCENES_STRINGS, 0, 0, NSF_DICTIONARY_ENABLED );
	g_pStringTableMovies = networkstringtable->CreateStringTable( "Movies", MAX_MOVIE_STRINGS, 0, 0, NSF_DICTIONARY_ENABLED );

	contract_assert( g_pStringTableParticleEffectNames &&
			g_pStringTableEffectDispatch &&
			g_pStringTableVguiScreen &&
			g_pStringTableMaterials &&
			g_pStringTableInfoPanel &&
			g_pStringTableClientSideChoreoScenes &&
			g_pStringTableExtraParticleFiles && 
			g_pStringTableMovies );

	// Need this so we have the error material always handy
	PrecacheMaterial( "debug/debugempty" );
	contract_assert( GetMaterialIndex( "debug/debugempty" ) == 0 );

	PrecacheParticleSystem( "error" );	// ensure error particle system is handy
	contract_assert( GetParticleSystemIndex( "error" ) == 0 );

	PrecacheEffect( "error" );	// ensure error effect is handy
	contract_assert( GetEffectIndex( "error" ) == 0 );

	CreateNetworkStringTables_GameRules();

	// Set up save/load utilities for string tables
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : msg_type - 
//			*name - 
//			size - 
// Output : Returns true on success, false on failure.
//-----------------------------------------------------------------------------

CStandardSendProxies* CServerGameDLL::GetStandardSendProxies()
{
	return &g_StandardSendProxies;
}

// This little hack lets me marry BSP names to messages in titles.txt
typedef struct
{
	const char *pBSPName;
	const char *pTitleName;
} TITLECOMMENT;

// this list gets searched for the first partial match, so some are out of order
static TITLECOMMENT gTitleComments[] =
{
	{ "intro", "#HL2_Chapter1_Title" },

	{ "d1_trainstation_05", "#HL2_Chapter2_Title" },
	{ "d1_trainstation_06", "#HL2_Chapter2_Title" },
	
	{ "d1_trainstation_", "#HL2_Chapter1_Title" },

	{ "d1_canals_06", "#HL2_Chapter4_Title" },
	{ "d1_canals_07", "#HL2_Chapter4_Title" },
	{ "d1_canals_08", "#HL2_Chapter4_Title" },
	{ "d1_canals_09", "#HL2_Chapter4_Title" },
	{ "d1_canals_1", "#HL2_Chapter4_Title" },
	
	{ "d1_canals_0", "#HL2_Chapter3_Title" },

	{ "d1_eli_", "#HL2_Chapter5_Title" },

	{ "d1_town_", "#HL2_Chapter6_Title" },

	{ "d2_coast_09", "#HL2_Chapter8_Title" },
	{ "d2_coast_1", "#HL2_Chapter8_Title" },
	{ "d2_prison_01", "#HL2_Chapter8_Title" },

	{ "d2_coast_", "#HL2_Chapter7_Title" },

	{ "d2_prison_06", "#HL2_Chapter9a_Title" },
	{ "d2_prison_07", "#HL2_Chapter9a_Title" },
	{ "d2_prison_08", "#HL2_Chapter9a_Title" },

	{ "d2_prison_", "#HL2_Chapter9_Title" },

	{ "d3_c17_01", "#HL2_Chapter9a_Title" },
	{ "d3_c17_09", "#HL2_Chapter11_Title" },
	{ "d3_c17_1", "#HL2_Chapter11_Title" },

	{ "d3_c17_", "#HL2_Chapter10_Title" },

	{ "d3_citadel_", "#HL2_Chapter12_Title" },

	{ "d3_breen_", "#HL2_Chapter13_Title" },
	{ "credits", "#HL2_Chapter14_Title" },

	{ "ep1_citadel_00", "#episodic_Chapter1_Title" },
	{ "ep1_citadel_01", "#episodic_Chapter1_Title" },
	{ "ep1_citadel_02b", "#episodic_Chapter1_Title" },
	{ "ep1_citadel_02", "#episodic_Chapter1_Title" },
	{ "ep1_citadel_03", "#episodic_Chapter2_Title" },
	{ "ep1_citadel_04", "#episodic_Chapter2_Title" },
	{ "ep1_c17_00a", "#episodic_Chapter3_Title" },
	{ "ep1_c17_00", "#episodic_Chapter3_Title" },
	{ "ep1_c17_01", "#episodic_Chapter4_Title" },
	{ "ep1_c17_02b", "#episodic_Chapter4_Title" },
	{ "ep1_c17_02", "#episodic_Chapter4_Title" },
	{ "ep1_c17_05", "#episodic_Chapter5_Title" },
	{ "ep1_c17_06", "#episodic_Chapter5_Title" },

	{ "ep2_outland_01a", "#ep2_Chapter1_Title" },
	{ "ep2_outland_01", "#ep2_Chapter1_Title" },
	{ "ep2_outland_02", "#ep2_Chapter2_Title" },
	{ "ep2_outland_03", "#ep2_Chapter2_Title" },
	{ "ep2_outland_04", "#ep2_Chapter2_Title" },
	{ "ep2_outland_05", "#ep2_Chapter3_Title" },
	
	{ "ep2_outland_06a", "#ep2_Chapter4_Title" },
	{ "ep2_outland_06", "#ep2_Chapter3_Title" },

	{ "ep2_outland_07", "#ep2_Chapter4_Title" },
	{ "ep2_outland_08", "#ep2_Chapter4_Title" },
	{ "ep2_outland_09", "#ep2_Chapter5_Title" },
	
	{ "ep2_outland_10a", "#ep2_Chapter5_Title" },
	{ "ep2_outland_10", "#ep2_Chapter5_Title" },

	{ "ep2_outland_11a", "#ep2_Chapter6_Title" },
	{ "ep2_outland_11", "#ep2_Chapter6_Title" },
	
	{ "ep2_outland_12a", "#ep2_Chapter7_Title" },
	{ "ep2_outland_12", "#ep2_Chapter6_Title" },
};

void CServerGameDLL::PreSaveGameLoaded( char const *pSaveName, bool bInGame )
{
	gamestats->Event_PreSaveGameLoaded( pSaveName, bInGame );
}

//-----------------------------------------------------------------------------
// Purpose: Returns true if the game DLL wants the server not to be made public.
//-----------------------------------------------------------------------------
bool CServerGameDLL::ShouldHideServer( void )
{
	if ( gpGlobals->eLoadType == MapLoad_Background )
		return true;

	return false;
}

//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
void CServerGameDLL::InvalidateMdlCache()
{
	CBaseAnimating *pAnimating;
	for ( CBaseEntity *pEntity = gEntList.FirstEnt(); pEntity != nullptr; pEntity = gEntList.NextEnt(pEntity) )
	{
		pAnimating = entity_cast<CBaseAnimating>(pEntity);
		if ( pAnimating )
		{
			pAnimating->InvalidateMdlCache();
		}
	}
	CStudioHdr::CActivityToSequenceMapping::ResetMappings();
}

static KeyValues * FindLaunchOptionByValue( KeyValues *pLaunchOptions, char const *szLaunchOption )
{
	if ( !pLaunchOptions || !szLaunchOption || !*szLaunchOption )
		return nullptr;

	for ( KeyValues *val = pLaunchOptions->GetFirstSubKey(); val; val = val->GetNextKey() )
	{
		char const *szValue = val->GetString();
		if ( szValue && *szValue && !V_stricmp( szValue, szLaunchOption ) )
			return val;
	}

	return nullptr;
}

bool CServerGameDLL::ShouldAllowDirectConnect()
{
	bool bAllowDC = true;
	DevMsg( "Not Valve ds: Direct-connect is allowed\n");
	return bAllowDC;
}

bool CServerGameDLL::FriendsReqdForDirectConnect()
{
	return sv_dc_friends_reqd.GetBool();
}

bool CServerGameDLL::IsLoadTestServer()
{
	if ( CommandLine()->FindParm( "-sv_load_test" ) )
	{
		return true;
	}

	return false;
}

bool CServerGameDLL::IsValveDS()
{
	return IsValveDedicated();
}

KeyValues*	CServerGameDLL::GetExtendedServerInfoForNewClient()
{
	static KeyValues *s_pExtendedServerInfo = nullptr;
	static char s_szExtendedHashKey[256] = {0};

	int iGameType = g_pGameTypes->GetCurrentGameType();
	int iGameMode = g_pGameTypes->GetCurrentGameMode();
	int nNumSlots = g_pGameTypes->GetMaxPlayersForTypeAndMode( iGameType, iGameMode );
	uint32 uiOfficialReservationGameType = 0;

	char szHashKey[256] = {0};
	V_snprintf( szHashKey, sizeof( szHashKey ), "%u:%d:%d:%d:%s", uiOfficialReservationGameType, iGameType, iGameMode, nNumSlots, gpGlobals->mapname.ToCStr() );

	if ( V_strcmp( s_szExtendedHashKey, szHashKey ) )
	{
		V_strncpy( s_szExtendedHashKey, szHashKey, std::size( s_szExtendedHashKey ) );
		if ( s_pExtendedServerInfo )
			s_pExtendedServerInfo->deleteThis();
		
		s_pExtendedServerInfo = new KeyValues( "ExtendedServerInfo" );

		const char* mapGroupName = gpGlobals->mapGroupName.ToCStr();
		s_pExtendedServerInfo->SetString( "map", gpGlobals->mapname.ToCStr() );
		s_pExtendedServerInfo->SetString( "mapgroup", mapGroupName );

		s_pExtendedServerInfo->SetString( "requires_attr", g_pGameTypes->GetRequiredAttrForMap( STRING( gpGlobals->mapname ) ) );
		s_pExtendedServerInfo->SetInt( "requires_attr_value", g_pGameTypes->GetRequiredAttrValueForMap( STRING( gpGlobals->mapname ) ) );
		s_pExtendedServerInfo->SetString( "requires_attr_reward", g_pGameTypes->GetRequiredAttrRewardForMap( STRING( gpGlobals->mapname ) ) );
		s_pExtendedServerInfo->SetInt( "reward_drop_list", g_pGameTypes->GetRewardDropListForMap( STRING( gpGlobals->mapname ) ) );
		if ( IsValveDedicated() )
		{
			s_pExtendedServerInfo->SetInt( "official", 1 );
		}

		s_pExtendedServerInfo->SetInt( "numSlots", nNumSlots );
		s_pExtendedServerInfo->SetInt( "c_game_type", iGameType );
		s_pExtendedServerInfo->SetInt( "c_game_mode", iGameMode );
		s_pExtendedServerInfo->SetInt( "default_game_type", g_pGameTypes->GetDefaultGameTypeForMap( gpGlobals->mapname.ToCStr() ) );
		s_pExtendedServerInfo->SetInt( "default_game_mode", g_pGameTypes->GetDefaultGameModeForMap( gpGlobals->mapname.ToCStr() ) );
		s_pExtendedServerInfo->SetString( "ct_arms", g_pGameTypes->GetCTViewModelArmsForMap( gpGlobals->mapname.ToCStr() ) );
		s_pExtendedServerInfo->SetString( "t_arms", g_pGameTypes->GetTViewModelArmsForMap( gpGlobals->mapname.ToCStr() ) );

		if ( const std::vector< std::string > *pCTModelNames = g_pGameTypes->GetCTModelsForMap( gpGlobals->mapname.ToCStr() ) )
		{
			for ( const std::string &sModelName : *pCTModelNames )
			{
				const char *modelName = sModelName.c_str();
				if ( modelName )
				{
					KeyValues *val = new KeyValues( "" );
					val->SetString( nullptr, modelName );
					s_pExtendedServerInfo->FindKey( "ct_models", true )->AddSubKey( val );
				}
			}
		}
		if ( const std::vector< std::string > *pTModelNames = g_pGameTypes->GetTModelsForMap( gpGlobals->mapname.ToCStr() ) )
		{
			for ( const std::string &sModelName : *pTModelNames )
			{
				const char *modelName = sModelName.c_str();
				if ( modelName )
				{
					KeyValues *val = new KeyValues( "" );
					val->SetString( nullptr, modelName );
					s_pExtendedServerInfo->FindKey( "t_models", true )->AddSubKey( val );
				}
			}
		}
		
		if ( const std::vector< std::string >* mapsInGroup = g_pGameTypes->GetMapGroupMapList( mapGroupName ) )
		{
			for ( const std::string &sMapName : *mapsInGroup )
			{
				const char *sz = sMapName.c_str();
				if ( sz )
				{
					KeyValues *val = new KeyValues( "" );
					val->SetString( nullptr, sz );
					s_pExtendedServerInfo->FindKey( "maplist", true )->AddSubKey( val );
				}
			}
		}

		KeyValuesDumpAsDevMsg( s_pExtendedServerInfo, 1, 1 );
	}
	return s_pExtendedServerInfo;
}

void CServerGameDLL::GetMatchmakingTags( char *buf, std::size_t bufSize )
{
	// Additional "tags" that matchmaking wants to know about
	// AssertMsg( false, "fixme" );

	buf[0] = 0;

	if ( CommandLine()->FindParm( "-sv_load_test" ) )
	{
		V_strncat( buf, ",sv_load_test", bufSize);
	}
}

void CServerGameDLL::ServerHibernationUpdate( bool bHibernating )
{
	m_bIsHibernating = bHibernating;
}

//-----------------------------------------------------------------------------
// Purpose: Sanity-check to verify that a path is a relative path inside the game dir
// Taken From: engine/cmd.cpp
//-----------------------------------------------------------------------------
static bool IsValidPath( const char *pszFilename )
{
	if ( !pszFilename )
	{
		return false;
	}

	if ( V_strlen( pszFilename ) <= 0    ||
		 V_IsAbsolutePath( pszFilename ) || // to protect absolute paths
		 V_strstr( pszFilename, ".." ) )    // to protect relative paths
	{
		return false;
	}

	return true;
}

static void ValidateMOTDFilename( ConVar *pConVar, const char *oldValue, float flOldValue )
{
	ConVarRef var( pConVar );
	if ( !IsValidPath( var.GetString() ) )
	{
		var.SetValue( var.GetDefault() );
	}
}

static ConVar motdfile( side_registry(), "motdfile", "motd.txt", FCVAR_RELEASE, "The MOTD file to load.", ValidateMOTDFilename );
static ConVar hostfile( side_registry(), "hostfile", "host.txt", FCVAR_RELEASE, "The HOST file to load.", ValidateMOTDFilename );
void LoadMOTDFile( const char *stringname, ConVar *pConvarFilename )
{
	char data[2048];

	int length = filesystem->Size( pConvarFilename->GetString(), "GAME" );
	if ( length <= 0 || length >= (sizeof(data)-1) )
	{
		DevMsg("Invalid file size for %s\n", pConvarFilename->GetString() );
		return;
	}

	FileHandle_t hFile = filesystem->Open( pConvarFilename->GetString(), "rb", "GAME" );
	if ( hFile == FILESYSTEM_INVALID_HANDLE )
		return;

	filesystem->Read( data, length, hFile );
	filesystem->Close( hFile );

	data[length] = 0;

	g_pStringTableInfoPanel->AddString( CBaseEntity::IsServer(), stringname, length+1, data );
}

extern ConVar sv_server_graphic1;
extern ConVar sv_server_graphic2;

void LoadServerImageFile( const char *stringname )
{
	char data[ 1 << 14 ];	// MAX_USERDATA_SIZE

	if ( stringname && stringname[0] )
	{
		int length = filesystem->Size( stringname, "GAME" );
		if ( length <= 0 || length >= ( sizeof( data )-1 ) )
		{
			DevMsg( "Invalid file size for %s\n", stringname );
			return;
		}

		FileHandle_t hFile = filesystem->Open( stringname, "rb", "GAME" );
		if ( hFile == FILESYSTEM_INVALID_HANDLE )
			return;

		filesystem->Read( data, length, hFile );
		filesystem->Close( hFile );

		g_pStringTableInfoPanel->AddString( CBaseEntity::IsServer(), stringname, length, data );
	}
}

void CServerGameDLL::LoadMessageOfTheDay()
{
	LoadMOTDFile( "motd", &motdfile );
	LoadMOTDFile( "hostfile", &hostfile );
	LoadServerImageFile( sv_server_graphic1.GetString() );
	LoadServerImageFile( sv_server_graphic2.GetString() );
}

// keeps track of which chapters the user has unlocked
ConVar sv_unlockedchapters( side_registry(), "sv_unlockedchapters", "1", FCVAR_ARCHIVE );

//-----------------------------------------------------------------------------
// Purpose: Updates which chapters are unlocked
//-----------------------------------------------------------------------------
void UpdateChapterRestrictions( const char *mapname )
{
	// look at the chapter for this map
	char chapterTitle[64];
	chapterTitle[0] = 0;
	for ( int i = 0; i < std::size( gTitleComments ); i++ )
	{
		if ( !V_strnicmp( mapname, gTitleComments[i].pBSPName, std::strlen(gTitleComments[i].pBSPName) ) )
		{
			// found
			V_strncpy( chapterTitle, gTitleComments[i].pTitleName, sizeof( chapterTitle ) );
			int j = 0;
			while ( j < 64 && chapterTitle[j] )
			{
				if ( chapterTitle[j] == '\n' || chapterTitle[j] == '\r' )
					chapterTitle[j] = 0;
				else
					j++;
			}

			break;
		}
	}

	if ( !chapterTitle[0] )
		return;

	// make sure the specified chapter title is unlocked
	strlwr( chapterTitle );
	
	// Get our active mod directory name
	char modDir[MAX_PATH];
	if ( UTIL_GetModDir( modDir, sizeof(modDir) ) == false )
		return;

	char chapterNumberPrefix[64];
	V_snprintf(chapterNumberPrefix, sizeof(chapterNumberPrefix), "#%s_chapter", modDir);

	const char *newChapterNumber = std::strstr( chapterTitle, chapterNumberPrefix );
	if ( newChapterNumber )
	{
		// cut off the front
		newChapterNumber += std::strlen( chapterNumberPrefix );
		char newChapter[32];
		V_strncpy( newChapter, newChapterNumber, sizeof(newChapter) );

		// cut off the end
		char *end = strstr( newChapter, "_title" );
		if ( end )
		{
			*end = 0;
		}

		int nNewChapter = std::atoi( newChapter );

		// HACK: HL2 added a zany chapter "9a" which wreaks
		//       havoc in this stupid atoi-based chapter code.
		if ( !V_stricmp( modDir, "hl2" ) )
		{
			if ( !V_stricmp( newChapter, "9a" ) )
			{
				nNewChapter = 10;
			}
			else if ( nNewChapter > 9 )
			{
				nNewChapter++;
			}
		}

		// ok we have the string, see if it's newer
		const char *unlockedChapter = sv_unlockedchapters.GetString();
		int nUnlockedChapter = atoi( unlockedChapter );

		if ( nUnlockedChapter < nNewChapter )
		{
			// ok we're at a higher chapter, unlock
			sv_unlockedchapters.SetValue( nNewChapter );

			// HACK: Call up through a better function than this? 7/23/07 - jdw
		}

		g_nCurrentChapterIndex = nNewChapter;
	}
}

//-----------------------------------------------------------------------------
// Precaches a vgui screen overlay material
//-----------------------------------------------------------------------------
void PrecacheMaterial( const char *pMaterialName )
{
	contract_assert( pMaterialName && pMaterialName[0] );
	g_pStringTableMaterials->AddString( CBaseEntity::IsServer(), pMaterialName );
}

//-----------------------------------------------------------------------------
// Converts a previously precached material into an index
//-----------------------------------------------------------------------------
int GetMaterialIndex( const char *pMaterialName )
{
	if (pMaterialName)
	{
		int nIndex = g_pStringTableMaterials->FindStringIndex( pMaterialName );
		
		if (nIndex != INVALID_STRING_INDEX )
		{
			return nIndex;
		}
		else
		{
			DevMsg("Warning! GetMaterialIndex: couldn't find material %s\n ", pMaterialName );
			return 0;
		}
	}

	// This is the invalid string index
	return 0;
}

//-----------------------------------------------------------------------------
// Converts a previously precached material index into a string
//-----------------------------------------------------------------------------
const char *GetMaterialNameFromIndex( int nMaterialIndex )
{
	return g_pStringTableMaterials->GetString( nMaterialIndex );
}

//-----------------------------------------------------------------------------
// Precaches a vgui screen overlay material
//-----------------------------------------------------------------------------
int PrecacheParticleSystem( const char *pParticleSystemName )
{
	contract_assert( pParticleSystemName && pParticleSystemName[0] );
	return g_pStringTableParticleEffectNames->AddString( CBaseEntity::IsServer(), pParticleSystemName );
}

void PrecacheParticleFileAndSystems( const char *pParticleSystemFile )
{
	g_pParticleSystemMgr->ShouldLoadSheets( true );
	g_pParticleSystemMgr->ReadParticleConfigFile( pParticleSystemFile, true, false );
	g_pParticleSystemMgr->DecommitTempMemory();

	contract_assert( pParticleSystemFile && pParticleSystemFile[0] );
	g_pStringTableExtraParticleFiles->AddString( CBaseEntity::IsServer(), pParticleSystemFile );

	std::vector< std::string > systems;
	g_pParticleSystemMgr->GetParticleSystemsInFile( pParticleSystemFile, &systems );

	int nCount = std::ssize( systems );
	for ( int i = 0; i < nCount; ++i )
	{
		PrecacheParticleSystem( systems[i].c_str() );
	}
}

void CServerGameDLL::PrecacheParticleSystemFile( const char *pParticleSystemFile )
{
	PrecacheParticleFileAndSystems( pParticleSystemFile );
}

// this appears to be DOTA specific and therefore bShouldPreload and bShouldAutocache are insignificant parameters
void PrecacheGameSoundsFile( const char *pSoundFile )
{
	soundemitterbase->AddSoundsFromFile( pSoundFile, true, false );
	SoundSystemPreloadSounds();
}

//-----------------------------------------------------------------------------
// Converts a previously precached material into an index
//-----------------------------------------------------------------------------
int GetParticleSystemIndex( const char *pParticleSystemName )
{
	if ( pParticleSystemName )
	{
		int nIndex = g_pStringTableParticleEffectNames->FindStringIndex( pParticleSystemName );
		if (nIndex != INVALID_STRING_INDEX )
			return nIndex;

		DevWarning("Server: Missing precache for particle system \"%s\"!\n", pParticleSystemName );
	}

	// This is the invalid string index
	return 0;
}

//-----------------------------------------------------------------------------
// Converts a previously precached material index into a string
//-----------------------------------------------------------------------------
const char *GetParticleSystemNameFromIndex( int nMaterialIndex )
{
	if ( nMaterialIndex < g_pStringTableParticleEffectNames->GetMaxStrings() )
		return g_pStringTableParticleEffectNames->GetString( nMaterialIndex );
	return "error";
}

//-----------------------------------------------------------------------------
// Precaches an effect (used by DispatchEffect)
//-----------------------------------------------------------------------------
void PrecacheEffect( const char *pEffectName )
{
	contract_assert( pEffectName && pEffectName[0] );
	g_pStringTableEffectDispatch->AddString( CBaseEntity::IsServer(), pEffectName );
}

//-----------------------------------------------------------------------------
// Converts a previously precached effect into an index
//-----------------------------------------------------------------------------
int GetEffectIndex( const char *pEffectName )
{
	if ( pEffectName )
	{
		int nIndex = g_pStringTableEffectDispatch->FindStringIndex( pEffectName );
		if (nIndex != INVALID_STRING_INDEX )
			return nIndex;

		DevWarning("Server: Missing precache for effect \"%s\"!\n", pEffectName );
	}

	// This is the invalid string index
	return 0;
}

//-----------------------------------------------------------------------------
// Converts a previously precached effect index into a string
//-----------------------------------------------------------------------------
const char *GetEffectNameFromIndex( int nEffectIndex )
{
	if ( nEffectIndex < g_pStringTableEffectDispatch->GetMaxStrings() )
		return g_pStringTableEffectDispatch->GetString( nEffectIndex );
	return "error";
}

//-----------------------------------------------------------------------------
// Precaches a movie
//-----------------------------------------------------------------------------
void PrecacheMovie( const char *pMovieName )
{
	contract_assert( CBaseEntity::IsPrecacheAllowed() );

	contract_assert( pMovieName && pMovieName[0] );
	g_pStringTableMovies->AddString( CBaseEntity::IsServer(), pMovieName );
}

//-----------------------------------------------------------------------------
// Converts a previously precached material into an index
//-----------------------------------------------------------------------------
int GetMovieIndex( const char *pMovieName )
{
	if ( pMovieName )
	{
		int nIndex = g_pStringTableMovies->FindStringIndex( pMovieName );
		if ( nIndex != INVALID_STRING_INDEX )
		{
			return nIndex;
		}
		else
		{
			DevMsg( "Warning! GetMovieIndex: couldn't find movie %s\n ", pMovieName );
			return 0;
		}
	}

	// This is the invalid string index
	return 0;
}

//-----------------------------------------------------------------------------
// Converts a previously precached movie index into a string
//-----------------------------------------------------------------------------
const char *GetMovieNameFromIndex( int nMovieIndex )
{
	return g_pStringTableMovies->GetString( nMovieIndex );
}

//-----------------------------------------------------------------------------
// Returns true if host_thread_mode is set to non-zero (and engine is running in threaded mode)
//-----------------------------------------------------------------------------
bool IsEngineThreaded()
{
	if ( g_pcv_ThreadMode )
	{
		return g_pcv_ThreadMode->GetBool();
	}
	return false;
}

class CServerGameEnts
{
public:
	void			MarkEntitiesAsTouching( edict_t *e1, edict_t *e2 );
	void			FreeContainingEntity( edict_t * ); 
	edict_t*		BaseEntityToEdict( IServerUnknown *pEnt );
	CBaseEntity*	EdictToBaseEntity( edict_t *pEdict );
	void			CheckTransmit( CCheckTransmitInfo *pInfo, const unsigned short *pEdictIndices, int nEdicts );
	void			PrepareForFullUpdate( edict_t *pEdict );
};
static CServerGameEnts s_Singleton_CServerGameEnts;

//-----------------------------------------------------------------------------
// Purpose: Marks entities as touching
// Input  : *e1 - 
//			*e2 - 
//-----------------------------------------------------------------------------
void CServerGameEnts::MarkEntitiesAsTouching( edict_t *e1, edict_t *e2 )
{
	CBaseEntity *entity = GetContainingEntity( e1 );
	CBaseEntity *entityTouched = GetContainingEntity( e2 );
	if ( entity && entityTouched )
	{
		// HACKHACK: UNDONE: Pass in the trace here??!?!?
		trace_t tr;
		UTIL_ClearTrace( tr );
		tr.endpos = (entity->GetAbsOrigin() + entityTouched->GetAbsOrigin()) * 0.5;
		entity->PhysicsMarkEntitiesAsTouching( entityTouched, tr );
	}
}

void CServerGameEnts::FreeContainingEntity( edict_t *e )
{
	::FreeContainingEntity(e);
}

edict_t* CServerGameEnts::BaseEntityToEdict( IServerUnknown *pEnt )
{
	if ( pEnt )
		return EntityCast<CBaseEntity>( pEnt )->edict();
	else
		return nullptr;
}

CBaseEntity* CServerGameEnts::EdictToBaseEntity( edict_t *pEdict )
{
	if ( pEdict )
		return CBaseEntity::Instance( pEdict );
	else
		return nullptr;
}

/* Yuck.. ideally this would be in CServerNetworkProperty's header, but it requires CBaseEntity and
// inlining it gives a nice speedup.
void CServerNetworkProperty::CheckTransmit( CCheckTransmitInfo *pInfo )
{
	// If we have a transmit proxy, let it hook our ShouldTransmit return value.
	if ( m_pTransmitProxy )
	{
		nShouldTransmit = m_pTransmitProxy->ShouldTransmit( pInfo, nShouldTransmit );
	}

	if ( m_pOuter->ShouldTransmit( pInfo ) )
	{
		m_pOuter->SetTransmit( pInfo );
	}
} */

ConVar sv_occlude_players( side_registry(), "sv_occlude_players", "1", FCVAR_RELEASE /*, "Do additional traces on the server to hide players occluded by large brushes from each other - anti-cheat"*/ );

// A bitmap which records whether players were occluded under sv_occlude_players
// rules. This is so other code areas which are interested in player-player
// PVS can also check what the occlusion rules said.
static std::bitset< (MAX_PLAYERS+1)*(MAX_PLAYERS+1) > g_occludePlayersCacheBitVec;

bool WasPlayerOccluded( int fromplayer, int toplayer )
{
	if ( fromplayer > MAX_PLAYERS || toplayer > MAX_PLAYERS )
	{
		Error( "Player indexes too large: %d %d", fromplayer, toplayer );
		return false;
	}

	const int index = fromplayer*( MAX_PLAYERS + 1 )+ toplayer;
	return g_occludePlayersCacheBitVec[index];
}

void SetPlayerOccluded( int index, bool newvalue )
{
	if ( index > (MAX_PLAYERS + 1 ) * ( MAX_PLAYERS + 1 ) )
	{
		Error( "Player indexes too large: %d %d", index % (MAX_PLAYERS+1), index / (MAX_PLAYERS+1) );
		return;
	}

	g_occludePlayersCacheBitVec.set( index, newvalue );

}

/*
AABB_t GetOcclusionBounds( CBasePlayer *pPlayer )
{
	AABB_t aabb;
	// does server run at 30 fps? can player run faster than 260 (when falling? when climbing ladders?)
	// what to do about falling? (if we always expand down, we'll miss a lot of cases due to looking from under floor)
	Vector vUncertainty = Vector( CS_PLAYER_SPEED_RUN / 30.0f, CS_PLAYER_SPEED_RUN / 30.0f, 0 );
	if ( ( pPlayer->GetFlags() & ( FL_DUCKING | FL_ANIMDUCKING ) ) == ( FL_DUCKING | FL_ANIMDUCKING ) )
	{
		aabb.m_vMinBounds = VEC_DUCK_HULL_MIN - vUncertainty;
		aabb.m_vMaxBounds = VEC_DUCK_HULL_MAX + vUncertainty;
	}
	else
	{
		aabb.m_vMinBounds = VEC_HULL_MIN - vUncertainty;
		aabb.m_vMaxBounds = VEC_HULL_MAX + vUncertainty;
	}
	
	return aabb;
}
*/

AABB_t GetOcclusionBounds( CBaseEntity *pItem )
{
	AABB_t aabb;
	CCollisionProperty *pColl = pItem->CollisionProp();
	pColl->WorldSpaceAABB( &aabb.m_vMinBounds, &aabb.m_vMaxBounds );
	return aabb;
}

AABB_t GetCameraBounds( CBasePlayer *pPlayer )
{
	contract_assert( !pPlayer->IsDead() && pPlayer->GetObserverMode() != OBS_MODE_DEATHCAM );
	Vector vPlayerOrigin = pPlayer->GetAbsOrigin(); // pPlayer->GetViewOffset() varies between VEC_DUC_VIEW and VEC_VIEW for an alive player
	AABB_t aabb;
	float flCameraMargin = occlusion_test_camera_margins.GetFloat();
	float flJumpMargin = occlusion_test_jump_margin.GetFloat();
	aabb.m_vMinBounds = vPlayerOrigin + VEC_DUCK_VIEW - Vector( flCameraMargin, flCameraMargin, 0 );
	aabb.m_vMaxBounds = vPlayerOrigin + VEC_VIEW + Vector( flCameraMargin, flCameraMargin, flJumpMargin );
	return aabb;
}

void CServerGameEnts::CheckTransmit( CCheckTransmitInfo *pInfo, const unsigned short *pEdictIndices, int nEdicts )
{
	// NOTE: for speed's sake, this assumes that all networkables are CBaseEntities and that the edict list
	// is consecutive in memory. If either of these things change, then this routine needs to change, but
	// ideally we won't be calling any virtual from this routine. This speedy routine was added as an
	// optimization which would be nice to keep.
	edict_t *pBaseEdict = gpGlobals->pEdicts;

	CBaseEntity *pRecipientEntity = CBaseEntity::Instance( pInfo->m_pClientEnt );
	contract_assert( pRecipientEntity && pRecipientEntity->IsPlayer() );
	if ( !pRecipientEntity )
		return;
	
	MDLCACHE_CRITICAL_SECTION();
	CBasePlayer *pRecipientPlayer = static_cast<CBasePlayer*>( pRecipientEntity );
	int nRecipientPlayerEntIndexMulNumPlayers = pRecipientPlayer->entindex() * ( MAX_PLAYERS + 1 );

	// If the player is freshly spawned then give it a small window in
	// which it sees all entities so that it gets their basic information.
	const bool bIsFreshlySpawned = pRecipientPlayer->GetInitialSpawnTime()+3.0f > gpGlobals->curtime;
	const int skyBoxArea = pRecipientPlayer->m_Local.m_skybox3d.area;
	const bool bIsHLTV = pRecipientPlayer->IsHLTV();
	const bool bIsReplay = false;

	// m_pTransmitAlways must be set if HLTV client
	contract_assert( bIsHLTV == ( pInfo->m_pTransmitAlways != nullptr) ||
		    bIsReplay == ( pInfo->m_pTransmitAlways != nullptr) );
	IEngineTrace::CAutoSuspendOcclusionTests autoSuspender( enginetrace ); // suspend the async engine traces for the time being
	for ( int i=0; i < nEdicts; i++ )
	{
		int iEdict = pEdictIndices[i];

		edict_t *pEdict = &pBaseEdict[iEdict];
		int nFlags = pEdict->m_fStateFlags & (FL_EDICT_DONTSEND|FL_EDICT_ALWAYS|FL_EDICT_PVSCHECK|FL_EDICT_FULLCHECK);

		// entity needs no transmit
		if ( nFlags & FL_EDICT_DONTSEND )
			continue;

		// entity is already marked for sending
		if ( (*pInfo->m_pTransmitEdict)[ iEdict ] )
			continue;
		
		if ( nFlags & FL_EDICT_ALWAYS )
		{
			// FIXME: Hey! Shouldn't this be using SetTransmit so as 
			// to also force network down dependent entities?
			while ( true )
			{
				// mark entity for sending
				pInfo->m_pTransmitEdict->set( iEdict );
	
				if ( bIsHLTV || bIsReplay )
				{
					pInfo->m_pTransmitAlways->set( iEdict );
				}
				CServerNetworkProperty *pEnt = static_cast<CServerNetworkProperty*>( pEdict->GetNetworkable() );
				if ( !pEnt )
					break;

				CServerNetworkProperty *pParent = pEnt->GetNetworkParent();
				if ( !pParent )
					break;

				pEdict = pParent->edict();
				iEdict = pParent->entindex();
			}
			continue;
		}

		// FIXME: Would like to remove all dependencies
		CBaseEntity *pEnt = ( CBaseEntity * )pEdict->GetUnknown();
		contract_assert( entity_cast<CBaseEntity>( pEnt ) == pEnt );

		if ( pEnt->entindex() <= MAX_PLAYERS )
		{
			SetPlayerOccluded( pEnt->entindex() + nRecipientPlayerEntIndexMulNumPlayers, false );
		}

		if ( nFlags == FL_EDICT_FULLCHECK )
		{
			// do a full ShouldTransmit() check, may return FL_EDICT_CHECKPVS
			nFlags = pEnt->ShouldTransmit( pInfo );

			contract_assert( !(nFlags & FL_EDICT_FULLCHECK) );

			if ( nFlags & FL_EDICT_ALWAYS )
			{
				pEnt->SetTransmit( pInfo, true );
				continue;
			}	
		}

		// don't send this entity
		if ( !( nFlags & FL_EDICT_PVSCHECK ) )
			continue;

		CServerNetworkProperty *netProp = static_cast<CServerNetworkProperty*>( pEdict->GetNetworkable() );

		if ( bIsHLTV || bIsReplay )
		{
			// for the HLTV/Replay we don't cull against PVS
			if ( netProp->AreaNum() == skyBoxArea )
			{
				pEnt->SetTransmit( pInfo, true );
			}
			else
			{
				pEnt->SetTransmit( pInfo, false );
			}
			continue;
		}

		// Always send entities in the player's 3d skybox.
		// Sidenote: call of AreaNum() ensures that PVS data is up to date for this entity
		bool bSameAreaAsSky = netProp->AreaNum() == skyBoxArea;
		if ( bSameAreaAsSky )
		{
			pEnt->SetTransmit( pInfo, true );
			continue;
		}

		CBasePlayer *pPlayer = entity_cast<CBasePlayer>( pEnt );

		// Team Lead in gungame should be always visible in counter-strike. Yes, even if he's out of PVS. Yes, even if he's behind the wall.
		if ( pPlayer && static_cast< CCSPlayer* >( pPlayer )->m_isCurrentGunGameTeamLeader )
		{ // do not check PVS or occlusion for a gun game team leader
			pEnt->SetTransmit( pInfo, false );
			continue;
		}

		bool bInPVS;
		if ( pPlayer && ( pPlayer->GetAbsOrigin() - pRecipientPlayer->GetAbsOrigin() ).LengthSqr() < Sqr( pvs_min_player_distance.GetFloat() ) )
			bInPVS = true;
		else
			bInPVS = netProp->IsInPVS( pInfo );

		CServerNetworkProperty *check = netProp->GetNetworkParent();

		if ( bInPVS && sv_occlude_players.GetBool() )
		{
			if ( pPlayer )
			{
				if ( pRecipientPlayer->ShouldCheckOcclusion( pPlayer ) )
				{
					// if ( IsDebug() && ShouldHideAllPlayers() ) bInPVS = false;

					// the other player is from an opposing team, otherwise the iBaseResult would be "Always Transmit"
					AABB_t playerBounds = GetOcclusionBounds( pPlayer );
					AABB_t recipientBounds  = GetCameraBounds( pRecipientPlayer );

					int nOcclusionKey = pPlayer->entindex() + nRecipientPlayerEntIndexMulNumPlayers;
					if ( enginetrace->IsFullyOccluded( nOcclusionKey, playerBounds, recipientBounds, g_pCascadeLight ? ( g_pCascadeLight->GetShadowDirection() * occlusion_test_shadow_length.GetFloat() ) : vec3_origin ) )
					{
						bInPVS = false; // forget that the player is in PVS. If it's fully occluded, we just act as if he's outside of PVS.
						SetPlayerOccluded( nOcclusionKey, true );
					}

					// if ( dump_occlusion_probes.GetBool() ) Msg( "Occlusion probe %s - %s: %s\n", pRecipientPlayer->GetPlayerName(), pPlayer->GetPlayerName(), bInPVS ? "miss" : "occluded" );
				}
			}
			else if ( CServerNetworkProperty *pNetworkParent = check )
			{
				do
				{
					if ( CBaseEntity *pParent = EntityCast<CBaseEntity>( pNetworkParent->GetBaseEntity() ) )
					{
						if ( pParent->IsPlayer() )
						{
							// Is the parent-owner-player marked or not market for transmission? If not, let's not transmit its children
							if ( !(*pInfo->m_pTransmitEdict)[ pParent->entindex() ] )
							{
								bInPVS = false;
								check = nullptr; // don't check anything, just don't transmit this entity
							}
							/*
							if ( CBasePlayer *pParentPlayer = entity_cast<CBasePlayer>( pParent ) )
							{
								if ( pRecipientPlayer->ShouldCheckOcclusion( pParentPlayer ) )
								{
									AABB_t entityBounds = GetOcclusionBounds( pEnt );
									AABB_t recipientBounds = GetCameraBounds( pRecipientPlayer );

									if ( IsFullyOccluded_WithShadow( entityBounds, recipientBounds ) )
									{
										bInPVS = false; // the weapon is fully occluded
									}
									if ( dump_occlusion_probes.GetBool() )
									{
										Msg( "Occlusion probe %s - item %s of %s: %s\n", pRecipientPlayer->GetPlayerName(), pEnt->GetDebugName(), pParentPlayer->GetPlayerName(), bInPVS ? "miss" : "occluded" );
									}
								}
							}
							*/
							
							break;
						}
					}
					pNetworkParent = pNetworkParent->GetNetworkParent();
				} while ( pNetworkParent );
			}
		}

		// If a player has just been spawned, forcibly send it for a brief
		// window so that everyone gets its basic info.
		const bool bFreshlySpawnedTargetPlayer = pPlayer != nullptr && pPlayer->GetInitialSpawnTime()+3.0f > gpGlobals->curtime;
		if ( bInPVS || bIsFreshlySpawned || bFreshlySpawnedTargetPlayer || sv_force_transmit_ents.GetBool() )
		{
			// only send if entity is in PVS
			pEnt->SetTransmit( pInfo, false );
			continue;
		}

		// If the entity is marked "check PVS" but it's in hierarchy, walk up the hierarchy looking for the
		//  for any parent which is also in the PVS.  If none are found, then we don't need to worry about sending ourself
		CBaseEntity *orig = pEnt;

		// BUG BUG:  I think it might be better to build up a list of edict indices which "depend" on other answers and then
		// resolve them in a second pass.  Not sure what happens if an entity has two parents who both request PVS check?
        while ( check )
		{
			int checkIndex = check->entindex();

			// Parent already being sent
			if ( (*pInfo->m_pTransmitEdict)[ checkIndex ] )
			{
				orig->SetTransmit( pInfo, true );
				break;
			}

			edict_t *checkEdict = check->edict();
			int checkFlags = checkEdict->m_fStateFlags & (FL_EDICT_DONTSEND|FL_EDICT_ALWAYS|FL_EDICT_PVSCHECK|FL_EDICT_FULLCHECK);
			if ( checkFlags & FL_EDICT_DONTSEND )
				break;

			if ( checkFlags & FL_EDICT_ALWAYS )
			{
				orig->SetTransmit( pInfo, true );
				break;
			}

			if ( checkFlags == FL_EDICT_FULLCHECK )
			{
				// do a full ShouldTransmit() check, may return FL_EDICT_CHECKPVS
				CBaseEntity *pCheckEntity = EntityCast<CBaseEntity>( check->GetBaseEntity() );
				nFlags = pCheckEntity->ShouldTransmit( pInfo );
				contract_assert( !(nFlags & FL_EDICT_FULLCHECK) );
				if ( nFlags & FL_EDICT_ALWAYS )
				{
					pCheckEntity->SetTransmit( pInfo, true );
					orig->SetTransmit( pInfo, true );
				}
				break;
			}

			if ( checkFlags & FL_EDICT_PVSCHECK )
			{
				// Check pvs
				check->RecomputePVSInformation();
				bool bMoveParentInPVS = check->IsInPVS( pInfo );
				if ( bMoveParentInPVS )
				{
					orig->SetTransmit( pInfo, true );
					break;
				}
			}

			// Continue up chain just in case the parent itself has a parent that's in the PVS...
			check = check->GetNetworkParent();
		}
	}

//	Msg("A:%i, N:%i, F: %i, P: %i\n", always, dontSend, fullCheck, PVS );
}

//-----------------------------------------------------------------------------
// Purpose: called before a full update, so the server can flush any custom PVS info, etc
//-----------------------------------------------------------------------------
void CServerGameEnts::PrepareForFullUpdate( edict_t *pEdict )
{
	CBaseEntity *pEntity = CBaseEntity::Instance( pEdict );

	contract_assert( pEntity && pEntity->IsPlayer() );

	if ( !pEntity )
		return;

	CBasePlayer *pPlayer = static_cast<CBasePlayer*>( pEntity );
	pPlayer->PrepareForFullUpdate();
}

CServerGameClients g_ServerGameClients;

//-----------------------------------------------------------------------------
// Purpose: called when a player tries to connect to the server
// Input  : *pEdict - the new player
//			char *pszName - the players name
//			char *pszAddress - the IP address of the player
//			reject - output - fill in with the reason why
//			maxrejectlen -- sizeof output buffer
//			the player was not allowed to connect.
// Output : Returns true if player is allowed to join, false if connection is denied.
//-----------------------------------------------------------------------------
bool CServerGameClients::ClientConnect( edict_t *pEdict, const char *pszName, const char *pszAddress, char *reject, int maxrejectlen )
{
	if ( !g_pGameRules )
		return false;
	
	return g_pGameRules->ClientConnected( pEdict, pszName, pszAddress, reject, maxrejectlen );
}

//-----------------------------------------------------------------------------
// Purpose: Called when a player is fully active (i.e. ready to receive messages)
// Input  : *pEntity - the player
//-----------------------------------------------------------------------------
void CServerGameClients::ClientActive( edict_t *pEdict, bool bLoadGame )
{
	MDLCACHE_CRITICAL_SECTION();
	
	::ClientActive( pEdict, bLoadGame );

	// If we just loaded from a save file, call OnRestore on valid entities
	EndRestoreEntities();

	if ( gpGlobals->eLoadType != MapLoad_LoadGame )
	{
		// notify all entities that the player is now in the game
		for ( CBaseEntity *pEntity = gEntList.FirstEnt(); pEntity != nullptr; pEntity = gEntList.NextEnt(pEntity) )
		{
			pEntity->PostClientActive();
		}
	}

	// Tell the sound controller to check looping sounds
	CBasePlayer *pPlayer = ( CBasePlayer * )CBaseEntity::Instance( pEdict );
	CSoundEnvelopeController::GetController().CheckLoopingSoundsForPlayer( pPlayer );
	SceneManager_ClientActive( pPlayer );
}

//-----------------------------------------------------------------------------
// Purpose: Called when a player is fully connect ( initial baseline entities have been received )
// Input  : *pEntity - the player
//-----------------------------------------------------------------------------
void CServerGameClients::ClientFullyConnect( edict_t *pEdict )
{
	::ClientFullyConnect( pEdict );
}

//-----------------------------------------------------------------------------
// Purpose: called when a player disconnects from a server
// Input  : *pEdict - the player
//-----------------------------------------------------------------------------
extern bool	g_fGameOver;
void CServerGameClients::ClientDisconnect( edict_t *pEdict )
{

	CBasePlayer *player = ( CBasePlayer * )CBaseEntity::Instance( pEdict );
	if ( player )
	{
		if ( !g_fGameOver )
		{
			player->SetMaxSpeed( 0.0f );

			CSound *pSound;
			pSound = CSoundEnt::SoundPointerForIndex( CSoundEnt::ClientSoundIndex( pEdict ) );
			{
				// since this client isn't around to think anymore, reset their sound. 
				if ( pSound )
				{
					pSound->Reset();
				}
			}

		// since the edict doesn't get deleted, fix it so it doesn't interfere.
			player->RemoveFlag( FL_AIMTARGET ); // don't attract autoaim
			player->AddFlag( FL_DONTTOUCH );	// stop it touching anything
			player->AddFlag( FL_NOTARGET );	// stop NPCs noticing it
			player->AddSolidFlags( FSOLID_NOT_SOLID );		// nonsolid

			if ( g_pGameRules )
			{
				g_pGameRules->ClientDisconnected( pEdict );
				gamestats->Event_PlayerDisconnected( player );
			}
		}

		// Make sure all Untouch()'s are called for this client leaving
		CBaseEntity::PhysicsRemoveTouchedList( player );
		CBaseEntity::PhysicsRemoveGroundList( player );

		// Make sure anything we "own" is simulated by the server from now on
		player->ClearPlayerSimulationList();
	}
}

void CServerGameClients::ClientPutInServer( edict_t *pEntity, const char *playername )
{
	if ( g_pClientPutInServerOverride )
		g_pClientPutInServerOverride( pEntity, playername );
	else
		::ClientPutInServer( pEntity, playername );

	CBasePlayer *pPlayer = ToBasePlayer( GetContainingEntity( pEntity ) );
	if ( pPlayer )
	{
		bool bIsSplitScreenPlayer = engine->IsSplitScreenPlayer( pPlayer->entindex() );
		CBasePlayer *pAttachedTo = nullptr;
		if ( bIsSplitScreenPlayer )
		{
			pAttachedTo = (CBasePlayer *)::GetContainingEntity( engine->GetSplitScreenPlayerAttachToEdict( pPlayer->entindex() ) );
		}

		pPlayer->SetSplitScreenPlayer( bIsSplitScreenPlayer, pAttachedTo );

		pPlayer->SetCrossPlayPlatform( engine->GetClientCrossPlayPlatform( pPlayer->entindex() ) );
	}
}

void CServerGameClients::ClientCommand( edict_t *pEntity, const CCommand &args )
{
	CBasePlayer *pPlayer = ToBasePlayer( GetContainingEntity( pEntity ) );
	::ClientCommand( pPlayer, args );
}

//-----------------------------------------------------------------------------
// Purpose: called after the player changes userinfo - gives dll a chance to modify 
//			it before it gets sent into the rest of the engine->
// Input  : *pEdict - the player
//			*infobuffer - their infobuffer
//-----------------------------------------------------------------------------
void CServerGameClients::ClientSettingsChanged( edict_t *pEdict )
{
	// Is the client spawned yet?
	if ( !pEdict->GetUnknown() )
		return;

	CBasePlayer *player = ( CBasePlayer * )CBaseEntity::Instance( pEdict );
	
	if ( !player )
		return;

	bool bAllowNetworkingClientSettingsChange = g_pGameRules->IsConnectedUserInfoChangeAllowed( player );
	if ( bAllowNetworkingClientSettingsChange )
	{

#define QUICKGETCVARVALUE(v) (engine->GetClientConVarValue( player->entindex(), v ))

	// get network setting for prediction & lag compensation
	
	// Unfortunately, we have to duplicate the code in cdll_bounded_cvars.cpp here because the client
	// doesn't send the virtualized value up (because it has no way to know when the virtualized value
	// changes). Possible todo: put the responsibility on the bounded cvar to notify the engine when
	// its virtualized value has changed.		

	//
	// Most important part in this code is to keep server computations same as client
	// side evaluation of convar string values. That is why the server parses values
	// as floats, then casts them to int to ensure that it yields the same result as
	// when the client sets convar string value and later checks it with GetInt or
	// GetBool accessors that at the moment of fixing this code were parsing original
	// string value as a float and then casting it to an int.
	//
	
	float flUpdateRateValue = V_atof( QUICKGETCVARVALUE("cl_updaterate") );
	if ( !player->IsHLTV() )
	{
		static const ConVar *pMinUpdateRate = g_pCVar->FindVar( "sv_minupdaterate" );
		static const ConVar *pMaxUpdateRate = g_pCVar->FindVar( "sv_maxupdaterate" );
		if ( pMinUpdateRate && pMaxUpdateRate )
			flUpdateRateValue = clamp( flUpdateRateValue, pMinUpdateRate->GetFloat(), pMaxUpdateRate->GetFloat() );
	}
	player->m_nUpdateRate = ( int ) flUpdateRateValue;

	bool useInterpolation = !player->IsBot() || ( int( V_atof( QUICKGETCVARVALUE("cl_interpolate") ) ) != 0 );
	if ( useInterpolation )
	{
		float flLerpRatio = V_atof( QUICKGETCVARVALUE("cl_interp_ratio") );
		if ( flLerpRatio == 0 )
			flLerpRatio = 1.0f;
		float flLerpAmount = V_atof( QUICKGETCVARVALUE("cl_interp") );

		static const ConVar *pMin = g_pCVar->FindVar( "sv_client_min_interp_ratio" );
		static const ConVar *pMax = g_pCVar->FindVar( "sv_client_max_interp_ratio" );
		if ( pMin && pMax && pMin->GetFloat() != -1 )
		{
			flLerpRatio = clamp( flLerpRatio, pMin->GetFloat(), pMax->GetFloat() );
		}
		else
		{
			if ( flLerpRatio == 0 )
				flLerpRatio = 1.0f;
		}
		// #define FIXME_INTERP_RATIO
		player->m_fLerpTime = std::max( flLerpAmount, flLerpRatio / flUpdateRateValue );
	}
	else
	{
		player->m_fLerpTime = 0.0f;
	}
	
	bool usePrediction = ( int( V_atof( QUICKGETCVARVALUE("cl_predict")) ) != 0 );

	if ( usePrediction )
	{
		player->m_bPredictionEnabled = usePrediction;
		player->m_bPredictWeapons  = ( int( V_atof( QUICKGETCVARVALUE("cl_predictweapons")) ) != 0 );
		player->m_bLagCompensation = ( int( V_atof( QUICKGETCVARVALUE("cl_lagcompensation")) ) != 0 );
	}
	else
	{
		player->m_bPredictionEnabled = false;
		player->m_bPredictWeapons  = false;
		player->m_bLagCompensation = false;
	}

	//HACKHACK: There's a bug in portal 2 splitscreen where the primary player will be set to non-predictive and the secondary player will be set to predictive.
	//	It's probably a better idea in the long run to have CBaseClient::ProcessSetConVar() in engine better handle splitscreen. But for now we're going for a surgical fix
	{
		//stomp attached splitscreen players to have the same prediction settings as the primary player
		std::vector< CHandle<CBasePlayer> > &splitscreenPlayers = player->GetSplitScreenPlayers();
		for( int i = 0; i < std::ssize( splitscreenPlayers ); ++i )
		{
			CBasePlayer *pAttachedPlayer = splitscreenPlayers[i];
			if( pAttachedPlayer )
			{
				pAttachedPlayer->m_bPredictionEnabled = player->m_bPredictionEnabled;
				pAttachedPlayer->m_bPredictWeapons = player->m_bPredictWeapons;
				pAttachedPlayer->m_bLagCompensation = player->m_bLagCompensation;
			}
		}
	}
	
#undef QUICKGETCVARVALUE
	}

	g_pGameRules->ClientSettingsChanged( player );
}

//-----------------------------------------------------------------------------
// Purpose: A client can have a separate "view entity" indicating that his/her view should depend on the origin of that
//  view entity.  If that's the case, then pViewEntity will be non-NULL and will be used.  Otherwise, the current
//  entity's origin is used.  Either is offset by the m_vecViewOffset to get the eye position.
// From the eye position, we set up the PAS and PVS to use for filtering network messages to the client.  At this point, we could
//  override the actual PAS or PVS values, or use a different origin.
// NOTE:  Do not cache the values of pas and pvs, as they depend on reusable memory in the engine, they are only good for this one frame
// Input  : *pViewEntity - 
//			*pClient - 
//			**pvs - 
//			**pas - 
//-----------------------------------------------------------------------------
void CServerGameClients::ClientSetupVisibility( edict_t *pViewEntity, edict_t *pClient, unsigned char *pvs, int pvssize )
{
	Vector org;

	// Reset the PVS!!!
	engine->ResetPVS( pvs, pvssize );

	// Find the client's PVS
	CBaseEntity *pVE = nullptr;
	if ( pViewEntity )
	{
		pVE = GetContainingEntity( pViewEntity );
		// If we have a viewentity, it overrides the player's origin
		if ( pVE )
		{
			org = pVE->EyePosition();
			engine->AddOriginToPVS( org );
		}
	}

	float fovDistanceAdjustFactor = 1;

	std::vector< Vector > areaPortalOrigins;

	CBasePlayer *pPlayer = ( CBasePlayer * )GetContainingEntity( pClient );
	if ( pPlayer )
	{
		if ( !pVE )
		{
			org = pPlayer->EyePosition();
		}
		pPlayer->SetupVisibility( pVE, pvs, pvssize );
		UTIL_SetClientVisibilityPVS( pClient, pvs, pvssize );
		fovDistanceAdjustFactor = pPlayer->GetFOVDistanceAdjustFactorForNetworking();

		areaPortalOrigins.push_back( org );

		// Merge in areaportal "window" states from from split screen players by passing in the extra PVS origins!!!

		std::vector< CHandle< CBasePlayer > > &list = pPlayer->GetSplitScreenAndPictureInPicturePlayers();
		for ( int i = 0; i < std::ssize( list ); ++i )
		{
			CBasePlayer *pl = list[ i ];
			if ( !pl )
			{
				continue;
			}

			org = pl->EyePosition();
			areaPortalOrigins.push_back( org );
		}
	}
	else
	{
		Warning( "ClientSetupVisibility: No entity for edict!\n" );
		areaPortalOrigins.push_back( org );
	}

	unsigned char portalBits[MAX_AREA_PORTAL_STATE_BYTES];
	std::memset( portalBits, 0, sizeof( portalBits ) );
	
	int portalNums[512];
	int isOpen[512];
	int iOutPortal = 0;

	for( CFuncAreaPortalBase *pCur : g_AreaPortals )
	{

		bool bIsOpenOnClient = true;
		
		// Update our array of which portals are open and flush it if necessary.		
		portalNums[iOutPortal] = pCur->m_portalNumber;
		isOpen[iOutPortal] = pCur->UpdateVisibility( areaPortalOrigins, fovDistanceAdjustFactor, bIsOpenOnClient );

		++iOutPortal;
		if ( iOutPortal >= std::size( portalNums ) )
		{
			engine->SetAreaPortalStates( portalNums, isOpen, iOutPortal );
			iOutPortal = 0;
		}

		// Version 0 portals (ie: shipping Half-Life 2 era) are always treated as open
		// for purposes of the m_chAreaPortalBits array on the client.
		if ( pCur->m_iPortalVersion == 0 )
			bIsOpenOnClient = true;

		if ( bIsOpenOnClient )
		{
			if ( pCur->m_portalNumber < 0 )
				continue;
			else if ( pCur->m_portalNumber >= sizeof( portalBits ) * 8 )
				Error( "ClientSetupVisibility: portal number (%d) too large", pCur->m_portalNumber );
			else
				portalBits[pCur->m_portalNumber >> 3] |= (1 << (pCur->m_portalNumber & 7));
		}	
	}

	// Flush the remaining areaportal states.
	engine->SetAreaPortalStates( portalNums, isOpen, iOutPortal );

	// Update the area bits that get sent to the client.
	contract_assert( pPlayer );
	if ( pPlayer )
	{
		pPlayer->m_Local.UpdateAreaBits( pPlayer, portalBits );
	}

}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : *player - 
//			*buf - 
//			numcmds - 
//			totalcmds - 
//			dropped_packets - 
//			ignore - 
//			paused - 
// Output : float
//-----------------------------------------------------------------------------
static constexpr auto CMD_MAXBACKUP = 64;

static ConVar sv_max_usercmd_move_magnitude( side_registry(), "sv_max_usercmd_move_magnitude", "1000", 0, "Maximum move magnitude that can be requested by client." );

float CServerGameClients::ProcessUsercmds( edict_t *player, bf_read *buf, int numcmds, int totalcmds,
	int dropped_packets, bool ignore, bool paused )
{
	int				i;
	CUserCmd		*from, *to;

	// We track last three command in case we drop some 
	//  packets but get them back.
	CUserCmd cmds[ CMD_MAXBACKUP ];  

	CUserCmd		cmdNull;  // For delta compression
	
	contract_assert( numcmds >= 0 );
	contract_assert( ( totalcmds - numcmds ) >= 0 );

	CBasePlayer *pPlayer = nullptr;
	CBaseEntity *pEnt = CBaseEntity::Instance(player);
	if ( pEnt && pEnt->IsPlayer() )
	{
		pPlayer = static_cast< CBasePlayer * >( pEnt );
	}
	// Too many commands?
	if ( totalcmds < 0 || totalcmds >= ( CMD_MAXBACKUP - 1 ) || numcmds < 0 || numcmds > totalcmds )
	{
		const char *name = "unknown";
		if ( pPlayer )
		{
			name = pPlayer->GetPlayerName();
		}

		Msg("CBasePlayer::ProcessUsercmds: too many cmds %i sent for player %s\n", totalcmds, name );
		// FIXME:  Need a way to drop the client from here
		//SV_DropClient ( host_client, false, "CMD_MAXBACKUP hit" );
		buf->SetOverflowFlag();
		return 0.0f;
	}

	// Initialize for reading delta compressed usercmds
	cmdNull.Reset();
	from = &cmdNull;
	for ( i = totalcmds - 1; i >= 0; i-- )
	{
		to = &cmds[ i ];
		ReadUsercmd( buf, to, from );
		from = to;

		// Validate UserCmd that we parsed:
		if ( !to->viewangles.IsValid() )
		{
            //lwss - untrusted here in retail
            to->viewangles.Init();
		}

		if ( !IsEntityQAngleReasonable( to->viewangles ) )
		{	// Make sure we don't crash the server even if we ban the dude
            //lwss - untrusted here in retail
            to->viewangles.Init();
		}

		if ( !IsFinite( to->forwardmove ) ||
			!IsFinite( to->sidemove ) ||
			!IsFinite( to->upmove ) )
		{
            //lwss - untrusted here in retail
			to->forwardmove = 0;
			to->sidemove = 0;
			to->upmove = 0;
		}

		if ( ( fabs( to->forwardmove ) > sv_max_usercmd_move_magnitude.GetFloat() ) ||
			( fabs( to->sidemove ) > sv_max_usercmd_move_magnitude.GetFloat() ) ||
			( fabs( to->upmove ) > sv_max_usercmd_move_magnitude.GetFloat() ) )
		{
			to->forwardmove = 0;
			to->sidemove = 0;
			to->upmove = 0;
		}
	}

	// Client not fully connected or server has gone inactive  or is paused, just ignore
	if ( ignore || !pPlayer )
	{
		return 0.0f;
	}

	MDLCACHE_CRITICAL_SECTION();
	pPlayer->ProcessUsercmds( cmds, numcmds, totalcmds, dropped_packets, paused );

	return TICK_INTERVAL;
}

void CServerGameClients::PostClientMessagesSent( void )
{
	CVProfScope _( "CServerGameClients::PostClient", 1, VPROF_BUDGETGROUP_OTHER_UNACCOUNTED, false, 0 );
	gEntList.PostClientMessagesSent();
}

// Sets the client index for the client who typed the command into his/her console
void CServerGameClients::SetCommandClient( int index )
{
	g_nCommandClientIndex = index;
}

int	CServerGameClients::GetReplayDelay( edict_t *pEdict, int &entity )
{
	CBasePlayer *pPlayer = ( CBasePlayer * )CBaseEntity::Instance( pEdict );

	if ( !pPlayer )
		return 0;

	entity = pPlayer->GetReplayEntity();

	return pPlayer->GetDelayTicks();
}

//-----------------------------------------------------------------------------
// The client's userinfo data lump has changed
//-----------------------------------------------------------------------------
void CServerGameClients::ClientEarPosition( edict_t *pEdict, Vector *pEarOrigin )
{
	CBasePlayer *pPlayer = ( CBasePlayer * )CBaseEntity::Instance( pEdict );
	if (pPlayer)
	{
		*pEarOrigin = pPlayer->EarPosition();
	}
	else
	{
		// Shouldn't happen
		contract_assert( 0 );
		*pEarOrigin = vec3_origin;
	}
}

bool CServerGameClients::ClientReplayEvent( edict_t *pEdict, const ClientReplayEventParams_t &params )
{
	CCSPlayer *pPlayer = ( CCSPlayer * )CBaseEntity::Instance( pEdict );
	if ( pPlayer )
	{
		return pPlayer->StartHltvReplayEvent( params );
	}
	else
	{
		return 0.0f;
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : *player - 
// Output : CPlayerState
//-----------------------------------------------------------------------------
void *CServerGameClients::GetPlayerState( edict_t *player )
{
	// Is the client spawned yet?
	if ( !player || !player->GetUnknown() )
		return nullptr;

	CBasePlayer *pBasePlayer = ( CBasePlayer * )CBaseEntity::Instance( player );
	if ( !pBasePlayer )
		return nullptr;

	return &pBasePlayer->pl;
}

//-----------------------------------------------------------------------------
// Purpose: Anything this game .dll wants to add to the bug reporter text (e.g., the entity/model under the picker crosshair)
//  can be added here
// Input  : *buf - 
//			buflen - 
//-----------------------------------------------------------------------------
void CServerGameClients::GetBugReportInfo( char *buf, int buflen )
{
	recentNPCSpeech_t speech[ SPEECH_LIST_MAX_SOUNDS ];
	int  num;
	int  i;

	buf[ 0 ] = 0;

	if ( gpGlobals->maxClients == 1 )
	{
		CBaseEntity *ent = UTIL_PlayerByIndex(1) ? UTIL_PlayerByIndex(1)->FindPickerEntity() : nullptr;
		if ( ent )
		{
			V_snprintf( buf, buflen, "Picker %i/%s - ent %s model %s\n",
				ent->entindex(),
				ent->GetClassname(),
				STRING( ent->GetEntityName() ),
				STRING(ent->GetModelName()) );
		}

		// get any sounds that were spoken by NPCs recently
		num = GetRecentNPCSpeech( speech );
		if ( num > 0 )
		{
			V_snprintf( buf, buflen, "%sRecent NPC speech:\n", buf );
			for( i = 0; i < num; i++ )
			{
				V_snprintf( buf, buflen, "%s   time: %6.3f   sound name: %s   scene: %s\n", buf, speech[ i ].time, speech[ i ].name, speech[ i ].sceneName );
			}
			V_snprintf( buf, buflen, "%sCurrent time: %6.3f\n", buf, gpGlobals->curtime );
		}
	}

}

//-----------------------------------------------------------------------------
// Purpose: A player sent a voice packet
//-----------------------------------------------------------------------------
void CServerGameClients::ClientVoice( edict_t *pEdict )
{
	CBasePlayer *pPlayer = ( CBasePlayer * )CBaseEntity::Instance( pEdict );
	if (pPlayer)
	{
		pPlayer->OnVoiceTransmit();
		
		// Notify the voice listener that we've spoken
		PlayerVoiceListener().AddPlayerSpeakTime( pPlayer );
	}
}

int CServerGameClients::GetMaxSplitscreenPlayers()
{
	return MAX_SPLITSCREEN_PLAYERS;
}

int CServerGameClients::GetMaxHumanPlayers()
{
	if ( g_pGameRules )
	{
		return g_pGameRules->GetMaxHumanPlayers();
	}
	return -1;
}

// The client has submitted a keyvalues command
void CServerGameClients::ClientCommandKeyValues( edict_t *pEntity, KeyValues *pKeyValues )
{
	if ( !pKeyValues )
		return;

	g_pGameRules->ClientCommandKeyValues( pEntity, pKeyValues );

	char const *szCommand = pKeyValues->GetName();
	if ( FStrEq( szCommand, "OnPlayerAward" ) )
	{
		// Player received an award
		// On server, send to all connected clients
		UTIL_SendClientCommandKVToPlayer( pKeyValues->MakeCopy() );
	}
}

// Server override for supplied client name (implemented in cs_gameinterface)
// const char * CServerGameClients::ClientNameHandler( uint64 xuid, const char *pchName )
// {
// 	return pchName;
// }

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
static bf_write *g_pMsgBuffer = nullptr;

void EntityMessageBegin( CBaseEntity * entity, bool reliable /*= false*/ ) 
{
	contract_assert( !g_pMsgBuffer );

	contract_assert( entity );

	g_pMsgBuffer = engine->EntityMessageBegin( entity->entindex(), entity->GetServerClass(), reliable );
}

void MessageEnd( void )
{
	contract_assert( g_pMsgBuffer );

	engine->MessageEnd();

	g_pMsgBuffer = nullptr;
}

void MessageWriteByte( int iValue)
{
	if (!g_pMsgBuffer)
		Error( "WRITE_BYTE called with no active message\n" );

	g_pMsgBuffer->WriteByte( iValue );
}

void MessageWriteChar( int iValue)
{
	if (!g_pMsgBuffer)
		Error( "WRITE_CHAR called with no active message\n" );

	g_pMsgBuffer->WriteChar( iValue );
}

void MessageWriteShort( int iValue)
{
	if (!g_pMsgBuffer)
		Error( "WRITE_SHORT called with no active message\n" );

	g_pMsgBuffer->WriteShort( iValue );
}

void MessageWriteWord( int iValue )
{
	if (!g_pMsgBuffer)
		Error( "WRITE_WORD called with no active message\n" );

	g_pMsgBuffer->WriteWord( iValue );
}

void MessageWriteLong( int iValue)
{
	if (!g_pMsgBuffer)
		Error( "WriteLong called with no active message\n" );

	g_pMsgBuffer->WriteLong( iValue );
}

void MessageWriteFloat( float flValue)
{
	if (!g_pMsgBuffer)
		Error( "WriteFloat called with no active message\n" );

	g_pMsgBuffer->WriteFloat( flValue );
}

void MessageWriteAngle( float flValue)
{
	if (!g_pMsgBuffer)
		Error( "WriteAngle called with no active message\n" );

	g_pMsgBuffer->WriteBitAngle( flValue, 8 );
}

void MessageWriteCoord( float flValue)
{
	if (!g_pMsgBuffer)
		Error( "WriteCoord called with no active message\n" );

	g_pMsgBuffer->WriteBitCoord( flValue );
}

void MessageWriteVec3Coord( const Vector& rgflValue)
{
	if (!g_pMsgBuffer)
		Error( "WriteVec3Coord called with no active message\n" );

	g_pMsgBuffer->WriteBitVec3Coord( rgflValue );
}

void MessageWriteVec3Normal( const Vector& rgflValue)
{
	if (!g_pMsgBuffer)
		Error( "WriteVec3Normal called with no active message\n" );

	g_pMsgBuffer->WriteBitVec3Normal( rgflValue );
}

void MessageWriteBitVecIntegral( const Vector& vecValue )
{
	if (!g_pMsgBuffer)
		Error( "MessageWriteBitVecIntegral called with no active message\n" );

	for ( int i = 0; i < 3; ++i )
	{
		g_pMsgBuffer->WriteBitCoordMP( vecValue[ i ], kCW_Integral );
	}
}

void MessageWriteAngles( const QAngle& rgflValue)
{
	if (!g_pMsgBuffer)
		Error( "WriteVec3Normal called with no active message\n" );

	g_pMsgBuffer->WriteBitAngles( rgflValue );
}

void MessageWriteString( const char *sz )
{
	if (!g_pMsgBuffer)
		Error( "WriteString called with no active message\n" );

	g_pMsgBuffer->WriteString( sz );
}

void MessageWriteEntity( int iValue)
{
	if (!g_pMsgBuffer)
		Error( "WriteEntity called with no active message\n" );

	g_pMsgBuffer->WriteShort( iValue );
}

void MessageWriteEHandle( CBaseEntity *pEntity )
{
	if (!g_pMsgBuffer)
		Error( "WriteEHandle called with no active message\n" );

	long iEncodedEHandle;
	
	if( pEntity )
	{
		EHANDLE hEnt = pEntity;

		int iSerialNum = hEnt.GetSerialNumber() & (1 << NUM_NETWORKED_EHANDLE_SERIAL_NUMBER_BITS) - 1;
		iEncodedEHandle = hEnt.GetEntryIndex() | (iSerialNum << MAX_EDICT_BITS);
	}
	else
	{
		iEncodedEHandle = INVALID_NETWORKED_EHANDLE_VALUE;
	}
	
	g_pMsgBuffer->WriteLong( iEncodedEHandle );
}

// bitwise
void MessageWriteBool( bool bValue )
{
	if (!g_pMsgBuffer)
		Error( "WriteBool called with no active message\n" );

	g_pMsgBuffer->WriteOneBit( bValue ? 1 : 0 );
}

void MessageWriteUBitLong( unsigned int data, int numbits )
{
	if (!g_pMsgBuffer)
		Error( "WriteUBitLong called with no active message\n" );

	g_pMsgBuffer->WriteUBitLong( data, numbits );
}

void MessageWriteSBitLong( int data, int numbits )
{
	if (!g_pMsgBuffer)
		Error( "WriteSBitLong called with no active message\n" );

	g_pMsgBuffer->WriteSBitLong( data, numbits );
}

void MessageWriteBits( const void *pIn, int nBits )
{
	if (!g_pMsgBuffer)
		Error( "WriteBits called with no active message\n" );

	g_pMsgBuffer->WriteBits( pIn, nBits );
}


//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
void CServerGameTags::GetTaggedConVarList( KeyValues *pCvarTagList )
{
	if ( pCvarTagList && g_pGameRules )
	{
		g_pGameRules->GetTaggedConVarList( pCvarTagList );
	}
}

bool CMapLoadEntityFilter::ShouldCreateEntity(const char *pClassname)
{
  // During map load, create all the entities.
  return true;
}

CBaseEntity * CMapLoadEntityFilter::CreateNextEntity(const char *pClassname)
{
  CBaseEntity *pRet = CreateEntityByName(pClassname);

  CMapEntityRef ref;
  ref.m_iEdict = -1;
  ref.m_iSerialNumber = -1;

  if (pRet) {
    ref.m_iEdict = pRet->entindex();
    if (pRet->edict())
      ref.m_iSerialNumber = pRet->edict()->m_NetworkSerialNumber;
  }

  g_MapEntityRefs.push_back(ref);
  return pRet;
}

// The engine-facing entry points (eiface.h): the engine calls these, they forward to the side objects.
extern "C++" {

bool IServerGameDLL::DLLInit( CreateInterfaceFn engineFactory, CreateInterfaceFn physicsFactory, CreateInterfaceFn fileSystemFactory, CGlobalVars *pGlobals )
{
	return g_ServerGameDLL.DLLInit( engineFactory, physicsFactory, fileSystemFactory, pGlobals );
}

bool IServerGameDLL::GameInit(  )
{
	return g_ServerGameDLL.GameInit(  );
}

bool IServerGameDLL::LevelInit( char const *pMapName, char const *pMapEntities, char const *pOldLevel, char const *pLandmarkName, bool loadGame, bool background )
{
	return g_ServerGameDLL.LevelInit( pMapName, pMapEntities, pOldLevel, pLandmarkName, loadGame, background );
}

void IServerGameDLL::ServerActivate( edict_t *pEdictList, int edictCount, int clientMax )
{
	g_ServerGameDLL.ServerActivate( pEdictList, edictCount, clientMax );
}

void IServerGameDLL::GameFrame( bool simulating )
{
	g_ServerGameDLL.GameFrame( simulating );
}

void IServerGameDLL::PreClientUpdate( bool simulating )
{
	g_ServerGameDLL.PreClientUpdate( simulating );
}

void IServerGameDLL::LevelShutdown(  )
{
	g_ServerGameDLL.LevelShutdown(  );
}

void IServerGameDLL::GameShutdown(  )
{
	g_ServerGameDLL.GameShutdown(  );
}

void IServerGameDLL::DLLShutdown(  )
{
	g_ServerGameDLL.DLLShutdown(  );
}

float IServerGameDLL::GetTickInterval(  ) const
{
	return g_ServerGameDLL.GetTickInterval(  );
}

ServerClass* IServerGameDLL::GetAllServerClasses(  )
{
	return g_ServerGameDLL.GetAllServerClasses(  );
}

const char * IServerGameDLL::GetGameDescription(  )
{
	return g_ServerGameDLL.GetGameDescription(  );
}

void IServerGameDLL::CreateNetworkStringTables(  )
{
	g_ServerGameDLL.CreateNetworkStringTables(  );
}

bool IServerGameDLL::IsRestoring(  )
{
	return g_ServerGameDLL.IsRestoring(  );
}

CStandardSendProxies* IServerGameDLL::GetStandardSendProxies(  )
{
	return g_ServerGameDLL.GetStandardSendProxies(  );
}

void IServerGameDLL::PostInit(  )
{
	g_ServerGameDLL.PostInit(  );
}

void IServerGameDLL::Think( bool finalTick )
{
	g_ServerGameDLL.Think( finalTick );
}

bool IServerGameDLL::ShouldHideServer(  )
{
	return g_ServerGameDLL.ShouldHideServer(  );
}

void IServerGameDLL::InvalidateMdlCache(  )
{
	g_ServerGameDLL.InvalidateMdlCache(  );
}

void IServerGameDLL::OnQueryCvarValueFinished( QueryCvarCookie_t iCookie, edict_t *pPlayerEntity, EQueryCvarValueStatus eStatus, const char *pCvarName, const char *pCvarValue )
{
	g_ServerGameDLL.OnQueryCvarValueFinished( iCookie, pPlayerEntity, eStatus, pCvarName, pCvarValue );
}

void IServerGameDLL::ApplyGameSettings( KeyValues *pKV )
{
	g_ServerGameDLL.ApplyGameSettings( pKV );
}

void IServerGameDLL::GetMatchmakingTags( char *buf, std::size_t bufSize )
{
	g_ServerGameDLL.GetMatchmakingTags( buf, bufSize );
}

void IServerGameDLL::ServerHibernationUpdate( bool bHibernating )
{
	g_ServerGameDLL.ServerHibernationUpdate( bHibernating );
}

bool IServerGameDLL::ShouldAllowDirectConnect(  )
{
	return g_ServerGameDLL.ShouldAllowDirectConnect(  );
}

bool IServerGameDLL::FriendsReqdForDirectConnect(  )
{
	return g_ServerGameDLL.FriendsReqdForDirectConnect(  );
}

bool IServerGameDLL::IsLoadTestServer(  )
{
	return g_ServerGameDLL.IsLoadTestServer(  );
}

bool IServerGameDLL::IsValveDS(  )
{
	return g_ServerGameDLL.IsValveDS(  );
}

KeyValues* IServerGameDLL::GetExtendedServerInfoForNewClient(  )
{
	return g_ServerGameDLL.GetExtendedServerInfoForNewClient(  );
}

void IServerGameDLL::ReportGCQueuedMatchStart( int32 iReservationStage, uint32 *puiConfirmedAccounts, int numConfirmedAccounts )
{
	g_ServerGameDLL.ReportGCQueuedMatchStart( iReservationStage, puiConfirmedAccounts, numConfirmedAccounts );
}

void IServerGameDLL::GetMatchmakingGameData( char *buf, std::size_t bufSize )
{
	g_ServerGameDLL.GetMatchmakingGameData( buf, bufSize );
}

EncryptedMessageKeyType_t IServerGameDLL::GetMessageEncryptionKey( INetMessage *pMessage )
{
	return g_ServerGameDLL.GetMessageEncryptionKey( pMessage );
}

bool IServerGameDLL::ShouldHoldGameServerReservation( float flTimeElapsedWithoutClients )
{
	return g_ServerGameDLL.ShouldHoldGameServerReservation( flTimeElapsedWithoutClients );
}

void IServerGameDLL::OnPureServerFileValidationFailure( edict_t *edictClient, const char *path, const char *fileName, uint32 crc, int32 hashType, int32 len, int packNumber, int packFileID )
{
	g_ServerGameDLL.OnPureServerFileValidationFailure( edictClient, path, fileName, crc, hashType, len, packNumber, packFileID );
}

void IServerGameDLL::PrecacheParticleSystemFile( const char *pParticleSystemFile )
{
	g_ServerGameDLL.PrecacheParticleSystemFile( pParticleSystemFile );
}

char const * IServerGameDLL::ClientConnectionValidatePreNetChan( bool bGameServer, char const *adr, int nAuthProtocol, uint64 ullPlayerID )
{
	return g_ServerGameDLL.ClientConnectionValidatePreNetChan( bGameServer, adr, nAuthProtocol, ullPlayerID );
}

void IServerGameDLL::OnEngineClientNetworkEvent( edict_t *edictClient, uint64 ullPlayerID, int nEventType, void *pvParam )
{
	g_ServerGameDLL.OnEngineClientNetworkEvent( edictClient, ullPlayerID, nEventType, pvParam );
}

void IServerGameDLL::EngineGotvSyncPacket( const ks::net::CEngineGotvSyncPacket *pPkt )
{
	g_ServerGameDLL.EngineGotvSyncPacket( pPkt );
}

bool IServerGameDLL::OnEngineClientProxiedRedirect( uint64 ullClient, const char *adrProxiedRedirect, const char *adrRegular )
{
	return g_ServerGameDLL.OnEngineClientProxiedRedirect( ullClient, adrProxiedRedirect, adrRegular );
}

void IServerGameEnts::MarkEntitiesAsTouching( edict_t *e1, edict_t *e2 )
{
	s_Singleton_CServerGameEnts.MarkEntitiesAsTouching( e1, e2 );
}

void IServerGameEnts::FreeContainingEntity( edict_t *pEdict )
{
	s_Singleton_CServerGameEnts.FreeContainingEntity( pEdict );
}

edict_t* IServerGameEnts::BaseEntityToEdict( IServerUnknown *pEnt )
{
	return s_Singleton_CServerGameEnts.BaseEntityToEdict( pEnt );
}

IServerUnknown* IServerGameEnts::EdictToBaseEntity( edict_t *pEdict )
{
	return s_Singleton_CServerGameEnts.EdictToBaseEntity( pEdict );
}

void IServerGameEnts::CheckTransmit( CCheckTransmitInfo *pInfo, const unsigned short *pEdictIndices, int nEdicts )
{
	s_Singleton_CServerGameEnts.CheckTransmit( pInfo, pEdictIndices, nEdicts );
}

void IServerGameEnts::PrepareForFullUpdate( edict_t *pEdict )
{
	s_Singleton_CServerGameEnts.PrepareForFullUpdate( pEdict );
}

void IServerGameClients::GetPlayerLimits( int& minplayers, int& maxplayers, int &defaultMaxPlayers ) const
{
	g_ServerGameClients.GetPlayerLimits( minplayers, maxplayers, defaultMaxPlayers );
}

bool IServerGameClients::ClientConnect( edict_t *pEntity, const char *pszName, const char *pszAddress, char *reject, int maxrejectlen )
{
	return g_ServerGameClients.ClientConnect( pEntity, pszName, pszAddress, reject, maxrejectlen );
}

void IServerGameClients::ClientActive( edict_t *pEntity, bool bLoadGame )
{
	g_ServerGameClients.ClientActive( pEntity, bLoadGame );
}

void IServerGameClients::ClientFullyConnect( edict_t *pEntity )
{
	g_ServerGameClients.ClientFullyConnect( pEntity );
}

void IServerGameClients::ClientDisconnect( edict_t *pEntity )
{
	g_ServerGameClients.ClientDisconnect( pEntity );
}

void IServerGameClients::ClientPutInServer( edict_t *pEntity, char const *playername )
{
	g_ServerGameClients.ClientPutInServer( pEntity, playername );
}

void IServerGameClients::ClientCommand( edict_t *pEntity, const CCommand &args )
{
	g_ServerGameClients.ClientCommand( pEntity, args );
}

void IServerGameClients::SetCommandClient( int index )
{
	g_ServerGameClients.SetCommandClient( index );
}

void IServerGameClients::ClientSettingsChanged( edict_t *pEdict )
{
	g_ServerGameClients.ClientSettingsChanged( pEdict );
}

void IServerGameClients::ClientSetupVisibility( edict_t *pViewEntity, edict_t *pClient, unsigned char *pvs, int pvssize )
{
	g_ServerGameClients.ClientSetupVisibility( pViewEntity, pClient, pvs, pvssize );
}

float IServerGameClients::ProcessUsercmds( edict_t *player, bf_read *buf, int numcmds, int totalcmds, int dropped_packets, bool ignore, bool paused )
{
	return g_ServerGameClients.ProcessUsercmds( player, buf, numcmds, totalcmds, dropped_packets, ignore, paused );
}

void IServerGameClients::PostClientMessagesSent(  )
{
	g_ServerGameClients.PostClientMessagesSent(  );
}

void * IServerGameClients::GetPlayerState( edict_t *player )
{
	return g_ServerGameClients.GetPlayerState( player );
}

void IServerGameClients::ClientEarPosition( edict_t *pEntity, Vector *pEarOrigin )
{
	g_ServerGameClients.ClientEarPosition( pEntity, pEarOrigin );
}

bool IServerGameClients::ClientReplayEvent( edict_t *pEntity, const ClientReplayEventParams_t &params )
{
	return g_ServerGameClients.ClientReplayEvent( pEntity, params );
}

int IServerGameClients::GetReplayDelay( edict_t *player, int& entity )
{
	return g_ServerGameClients.GetReplayDelay( player, entity );
}

void IServerGameClients::GetBugReportInfo( char *buf, int buflen )
{
	g_ServerGameClients.GetBugReportInfo( buf, buflen );
}

void IServerGameClients::ClientVoice( edict_t *pEdict )
{
	g_ServerGameClients.ClientVoice( pEdict );
}

void IServerGameClients::NetworkIDValidated( const char *pszUserName, const char *pszNetworkID, CPlayerId playerUID )
{
	g_ServerGameClients.NetworkIDValidated( pszUserName, pszNetworkID, playerUID );
}

int IServerGameClients::GetMaxSplitscreenPlayers(  )
{
	return g_ServerGameClients.GetMaxSplitscreenPlayers(  );
}

int IServerGameClients::GetMaxHumanPlayers(  )
{
	return g_ServerGameClients.GetMaxHumanPlayers(  );
}

void IServerGameClients::ClientCommandKeyValues( edict_t *pEntity, KeyValues *pKeyValues )
{
	g_ServerGameClients.ClientCommandKeyValues( pEntity, pKeyValues );
}

const char * IServerGameClients::ClientNameHandler( uint64 xuid, const char *pchName )
{
	return g_ServerGameClients.ClientNameHandler( xuid, pchName );
}

void IServerGameClients::ClientSvcUserMessage( edict_t *pEntity, int nType, int nPassthrough, uint32 cbSize, const void *pvBuffer )
{
	g_ServerGameClients.ClientSvcUserMessage( pEntity, nType, nPassthrough, cbSize, pvBuffer );
}


void IServerGameTags::GetTaggedConVarList( KeyValues *pCvarTagList )
{
	s_Singleton_CServerGameTags.GetTaggedConVarList( pCvarTagList );
}

}
