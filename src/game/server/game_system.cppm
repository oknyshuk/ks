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
#include <stddef.h>
#include "animation.h"
#include "bone_setup.h"
#include "datacache/idatacache.h"
#include "gamestringpool.h"
#include "vphysics/constraints.h"
#include "const.h"
#include "props_shared.h"
#include "bone_accessor.h"
#include "materialsystem/imaterial.h"
#include "BaseAnimatingOverlay.h"
#include "iservernetworkable.h"
#include "baseplayer_shared.h"
#include "localflexcontroller.h"
#include "shattersurfacetypes.h"
#include "modelentities.h"
#include "cached_file_data.h"
#include "ihandleentity.h"
#include "datamodel/dmattributetypes.h"
#include "vote_controller.h"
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
#include "cmodel.h"
#include "ispatialpartition.h"
#include "vphysics/object_hash.h"
#include "rope_shared.h"
module ks.server:game_system;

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
import ks.tier1.datamanager;
import ks.game.igamemovement;
import ks.tier1.byte_reader;
import ks.tier1.byte_writer;
import ks.tier1.kvpacker;
import ks.tier1.map_ops;
import ks.tier1.timeutils;
import ks.tier1.uniqueid;
import ks.tier1.envelope;
import ks.core.tslist;
import ks.core.logging;
import ks.game.iplayeranimstate;
import ks.math.vector2d;
import ks.game.postprocess_shared;
import ks.game.beam_flags;
import ks.tier1.fixed_pool;
import ks.tier1.bitbuf;
import ks.tier1.checksum_crc;
import ks.tier1.memstack;
import ks.tier1.generichash;
import ks.tier1.vector_ops;
import ks.tier1.registry;
import ks.math.pfns;
import ks.vstdlib.callqueue;
import :core_types;
import :entity_core;
import :shared_defs;

using namespace ::ks::reflect;


// declarations / purview macros repeated from their home partition
extern IPhysicsSurfaceProps *physprops;

// Text stats get to print their stuff by implementing this type of function.
typedef void (*TextStatPrintFn)( IFileSystem *pFileSys, FileHandle_t hFile, void *pUserData );

typedef void (*TextStatFileFn)();

// The CTextStatsMgr is just a collection of CTextStat's that go into the same file.
class CTextStatsMgr
{
public:
	CTextStatsMgr( void );

	// Write a file with all the registered stats.
	bool				WriteFile( IFileSystem *pFileSystem, const char *pFilename = nullptr );

	// Get the preset filename to write stats to, if none is specified when writing
	char				*GetStatsFilename( void );

	// Set the filename to write stats to, if none is specified when writing
	void				SetStatsFilename( const char *sFilename );

private:
	char	m_szStatFilename[ MAX_PATH ];
};

// This is the default CTextStatsMgr, but there can be any number of them.
extern CTextStatsMgr g_TextStatsMgr;

// Make these to register text stat functions.
class CTextStat
{
friend class CTextStatsMgr;

public:
				CTextStat();
				CTextStat( TextStatPrintFn fn, void *pUserData, CTextStatsMgr *pMgr=&g_TextStatsMgr );
				~CTextStat();

	// This can be called if you don't want to pass parameters into the constructor.
	void		Init( TextStatPrintFn printFn, void *pUserData, CTextStatsMgr *pMgr=&g_TextStatsMgr );
	void		Term();

private:

				// Special constructor to just tie off the linked list.
						CTextStat( bool bGlobalListHead );

	// The global list of CTextStats.
	static CTextStat*	GetTextStatsList();
	
	static void	RemoveFn( void *pUserData );
	
	// Link it into the global list.
	CTextStat	*m_pPrev;
	CTextStat	*m_pNext;
	
	CTextStatsMgr	*m_pMgr;
	
	TextStatPrintFn	m_PrintFn;
	void			*m_pUserData;
};

// This class registers like a ConVar and acts like an int. When the game is shutdown,
// its value will be saved in the stats file along with its name.s
class CTextStatInt
{
public:
				CTextStatInt( const char *pName, int initialValue=0, CTextStatsMgr *pMgr=&g_TextStatsMgr );

				operator int() const	{ return m_Value; }
	int			operator=( int val )	{ m_Value = val; return m_Value; }

	int			operator++()			{ m_Value++; return m_Value; }
	int			operator--()			{ m_Value--; return m_Value; }
	int			operator+=( int val )	{ m_Value += val; return m_Value; }
	int			operator-=( int val )	{ m_Value -= val; return m_Value; }
	int			operator*=( int val )	{ m_Value *= val; return m_Value; }
	int			operator/=( int val )	{ m_Value /= val; return m_Value; }

private:

	static void	PrintFn( IFileSystem *pFileSys, FileHandle_t hFile, void *pUserData );
	
private:
	
	const char		*m_pName;
	int				m_Value;

	CTextStat	m_Reg;	// Use to register ourselves.
};

// This can be registered to get a callback when the text stats mgr is saving its files.
// You can write data out to your own file in here.
class CTextStatFile
{
public:
	CTextStatFile( TextStatFileFn fn );

private:
	friend class CTextStatsMgr;

	static CTextStatFile *s_pHead;
	CTextStatFile *m_pNext;
	TextStatFileFn m_pFn;
};




//=============================================================================
//
// Smoothly blends the timescale through an engine interface
//
class CGameTimescale : public CAutoGameSystemPerFrame
{
public:

	enum Interpolators_e
	{
		INTERPOLATOR_LINEAR,
		INTERPOLATOR_ACCEL,
		INTERPOLATOR_DEACCEL,
		INTERPOLATOR_EASE_IN_OUT,
	};

	// Creation/Destruction.
	CGameTimescale();
	~CGameTimescale();

	// Initialization/Shutdown.
	bool Init_Impl();	
	void Shutdown_Impl();

	void FrameUpdatePostEntityThink_Impl();

	// Level init, shutdown
	void LevelInitPostEntity_Impl();
	void LevelShutdownPostEntity_Impl();

	float GetCurrentTimescale( void ) const { return m_flCurrentTimescale; }
	float GetDesiredTimescale( void ) const { return m_flDesiredTimescale; }

	// Set the timescale to an exact value without doing a ramp in/out blend
	void SetCurrentTimescale( float flTimescale );

	// Sets the desired timescale and will automatically ramp in/out
	void SetDesiredTimescaleAtTime( float flDesiredTimescale, float flDurationRealTimeSeconds = 0.0f, Interpolators_e nInterpolatorType = INTERPOLATOR_LINEAR, float flStartBlendTime = 0.0f );
	void SetDesiredTimescale( float flDesiredTimescale, float flDurationRealTimeSeconds = 0.0f, Interpolators_e nInterpolatorType = INTERPOLATOR_LINEAR, float flDelayRealtime = 0.0f );

private:

	void UpdateTimescale( void );
	void ResetTimescale( void );

private:

	float m_flDesiredTimescale;
	float m_flCurrentTimescale;

	float m_flDurationRealTimeSeconds;
	Interpolators_e m_nInterpolatorType;

	float m_flStartTimescale;
	float m_flStartBlendTime;
	float m_flStartBlendRealtime;
};

CGameTimescale *GameTimescale();




const int GAMESTATS_VERSION = 1;

extern ConVar mp_forcecamera;

extern ConVar mp_allowspectators;

extern ConVar mp_teammates_are_enemies;



void CreateWeaponManager( const char *pWeaponName, int iMaxPieces );

void WeaponManager_AmmoMod( CBaseCombatWeapon *pWeapon );

void WeaponManager_AddManaged( CBaseEntity *pWeapon );

void WeaponManager_RemoveManaged( CBaseEntity *pWeapon );






// Purpose: A gib is a chunk of a body, or a piece of wood/metal/rocks/etc.

extern CBaseEntity *CreateRagGib( const char *szModel, const Vector &vecOrigin, const QAngle &vecAngles, const Vector &vecForce, float flFadeTime = 0.0, bool bShouldIgnite = false );

inline constexpr auto GERMAN_GIB_COUNT = 4;

inline constexpr auto HUMAN_GIB_COUNT = 6;

inline constexpr auto ALIEN_GIB_COUNT = 4;

// this system provides several piece of functionality to ai or other systems which wish to do
// traces and other trace-like queries. 

// a. By maintaining a set of incrementally updated trace results, it makes it simple to have ai
// code use hyteresis on traces as an optimization method.

// b. By updating the cache entries outside of the entity think functions, the update is done in a
// fully multi-threaded fashion

enum EQueryType_t
{
	EQUERY_INVALID = 0,									// an invalid or unused entry
	EQUERY_TRACELINE,
	EQUERY_ENTITY_LOS_CHECK,

};

enum EEntityOffsetMode_t
{
	EOFFSET_MODE_WORLDSPACE_CENTER,
	EOFFSET_MODE_EYEPOSITION,
	EOFFSET_MODE_NONE,										// nop
};

inline constexpr auto QCACHE_MAXPNTS = 3; // maximum number of points/entities

															// involved in a query

struct QueryCacheKey_t
{
	EQueryType_t m_Type;
	int m_nNumValidPoints;
	Vector m_Points[QCACHE_MAXPNTS];
	EHANDLE m_pEntities[QCACHE_MAXPNTS];
	EEntityOffsetMode_t m_nOffsetMode[QCACHE_MAXPNTS];
	unsigned int m_nTraceMask;
	unsigned int m_nHashIdx;
	int m_nCollisionGroup;
	ShouldHitFunc_t m_pTraceFilterFunction;

	float m_flMinimumUpdateInterval;

	void ComputeHashIndex( void );

	bool Matches( QueryCacheKey_t const *pNode ) const ;
};

struct QueryCacheEntry_t
{
	QueryCacheEntry_t *m_pNext;
	QueryCacheEntry_t *m_pPrev;
	QueryCacheKey_t m_QueryParams;
	float m_flLastUpdateTime;
	bool m_bUsedSinceUpdated;								// was this cell referenced?
	bool m_bSpeculativelyDone;
	bool m_bResult;											// for queries with a boolean result

	void IssueQuery( void );

};

bool IsLineOfSightBetweenTwoEntitiesClear( CBaseEntity *pSrcEntity,
										   EEntityOffsetMode_t nSrcOffsetMode,
										   CBaseEntity *pDestEntity,
										   EEntityOffsetMode_t nDestOffsetMode,
										   CBaseEntity *pSkipEntity,
										   int nCollisionGroup,
										   unsigned int nTraceMask,
										   ShouldHitFunc_t pTraceFilterCallback,
										   float flMinimumUpdateInterval = 0.2
	);

// call during main loop for threaded update of the query cache
void UpdateQueryCache( void );

// call on level transition or other significant step-functions
void InvalidateQueryCache( void );



// UNDONE: Remove and make dynamic?
inline constexpr auto RAGDOLL_MAX_ELEMENTS = 24;

inline constexpr auto RAGDOLL_INDEX_BITS = 5; // NOTE 1<<RAGDOLL_INDEX_BITS >= RAGDOLL_MAX_ELEMENTS

inline constexpr auto CORE_DISSOLVE_FADE_START = 0.2f;

inline constexpr auto CORE_DISSOLVE_MODEL_FADE_START = 0.1f;

inline constexpr auto CORE_DISSOLVE_MODEL_FADE_LENGTH = 0.05f;

inline constexpr auto CORE_DISSOLVE_FADEIN_LENGTH = 0.1f;

// Purpose: Server-side counterpart to C_MemoryLog (see c_memorylog.h)

class CMemoryLog : public CAutoGameSystemPerFrame
{
public:
	CMemoryLog();
private:
public:
	// Methods of IGameSystem
	void LevelInitPostEntity_Impl();

private:
};





//!! replace this with generic start enabled/disabled
inline constexpr auto SF_IGNORE_PLAYERUSE = 0x0002;

enum debughistorycategories_t
{
	HISTORY_ENTITY_IO,
	HISTORY_AI_DECISIONS,
	HISTORY_SCENE_PRINT,
	HISTORY_ALYX_BLIND,		// TEMP: until we find and fix this bug
	HISTORY_PLAYER_DAMAGE,  // record all damage done to the player

	// Add new categories here

	MAX_HISTORY_CATEGORIES,
};

void ClearDebugHistory();




// Purpose: Namespace for functions dealing with Debug Overlays

// An overlay line
struct OverlayLine_t 
{
	Vector			origin;
	Vector			dest;
	int				r;
	int				g;
	int				b;
	bool			noDepthTest;
	bool			draw;
};

extern void	UTIL_AddDebugLine( const Vector &startPos, const Vector &endPos, bool noDepthTest, bool testLOS );

extern void UTIL_DrawOverlayLines( void );

extern void DebugDrawLine( const Vector& vecAbsStart, const Vector& vecAbsEnd, int r, int g, int b, bool test, float duration );

// String tables used by the game DLL
inline constexpr auto MAX_VGUI_SCREEN_STRING_BITS = 8;

inline constexpr auto MAX_VGUI_SCREEN_STRINGS = ( 1 << MAX_VGUI_SCREEN_STRING_BITS );

inline constexpr auto VGUI_SCREEN_INVALID_STRING = ( MAX_VGUI_SCREEN_STRINGS - 1 );

inline constexpr auto MAX_MATERIAL_STRING_BITS = 10;

inline constexpr auto MAX_MATERIAL_STRINGS = ( 1 << MAX_MATERIAL_STRING_BITS );

inline constexpr auto OVERLAY_MATERIAL_INVALID_STRING = ( MAX_MATERIAL_STRINGS - 1 );

inline constexpr auto MAX_CHOREO_SCENES_STRINGS = ( 1 << MAX_CHOREO_SCENES_STRING_BITS );

inline constexpr auto CHOREO_SCENES_INVALID_STRING = ( MAX_CHOREO_SCENES_STRINGS - 1 );

inline constexpr auto MAX_PARTICLESYSTEMS_STRING_BITS = 10;

inline constexpr auto MAX_PARTICLESYSTEMS_STRINGS = ( 1 << MAX_PARTICLESYSTEMS_STRING_BITS );

inline constexpr auto PARTICLESYSTEMS_INVALID_STRING = ( MAX_PARTICLESYSTEMS_STRINGS - 1 );

inline constexpr auto MAX_MOVIE_STRING_BITS = 4;

inline constexpr auto MAX_MOVIE_STRINGS = ( 1 << MAX_MOVIE_STRING_BITS );

inline constexpr auto OVERLAY_MOVIE_INVALID_STRING = ( MAX_MOVIE_STRINGS - 1 );

extern INetworkStringTableContainer *networkstringtable;

extern INetworkStringTable *g_pStringTableVguiScreen;

extern INetworkStringTable *g_pStringTableClientSideChoreoScenes;

inline constexpr auto MAX_INFOPANEL_STRINGS = 128;

//-----------------------------------------------------------------------------

class CSimTimer : public CSimpleSimTimer
{
public:
	CSimTimer( float interval = 0.0, bool startExpired = true )	
	{ 
		Set( interval, startExpired );
	}
	
	void Set( float interval, bool startExpired = true )
	{ 
		m_interval = interval;
		m_next = (startExpired) ? -1.0 : gpGlobals->curtime + m_interval;
	}

	void Reset( float interval = -1.0 );

	float GetInterval() const
	{
		return m_interval;
	}

	DECLARE_SIMPLE_DATADESC();
	
private:
	float m_interval;
};

//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------

class CRandSimTimer : public CSimpleSimTimer
{
public:
	CRandSimTimer( float minInterval = 0.0, float maxInterval = 0.0, bool startExpired = true )	
	{ 
		Set( minInterval, maxInterval, startExpired );
	}
	
	void Set( float minInterval, float maxInterval = 0.0, bool startExpired = true )
	{ 
		m_minInterval = minInterval;
		m_maxInterval = maxInterval;
		
		if (startExpired)
		{
			m_next = -1;
		}
		else
		{
			if ( m_maxInterval == 0 )
				m_next = gpGlobals->curtime + m_minInterval;
			else
				m_next = gpGlobals->curtime + random_valve->RandomFloat( m_minInterval, m_maxInterval );
		}
	}

	void Reset();

	float GetMinInterval() const
	{
		return m_minInterval;
	}

	float GetMaxInterval() const
	{
		return m_maxInterval;
	}

	DECLARE_SIMPLE_DATADESC();
	
private:
	float m_minInterval;
	float m_maxInterval;
};

//-------------------------------------
class CSimpleStopwatch  : public CStopwatchBase
{
public:
	void Start( float minCountdown, float maxCountdown = 0.0 );

	void Stop()
	{
		m_fIsRunning = false;
	}

	bool Expired() const
	{
		return ( m_fIsRunning && CSimpleSimTimer::Expired() );
	}
};

//-------------------------------------

class CRandStopwatch : public CStopwatchBase
{
public:
	CRandStopwatch( float minInterval = 0.0, float maxInterval = 0.0 )	
	{ 
		Set( minInterval, maxInterval );
	}
	
	void Set( float minInterval, float maxInterval = 0.0 )
	{ 
		m_minInterval = minInterval;
		m_maxInterval = maxInterval;
	}

	void Start( float minOverride, float maxOverride = 0.0 );

	void Start()
	{
		Start( m_minInterval, m_maxInterval );
	}
	
	float GetInterval() const
	{
		return m_minInterval;
	}

	float GetMinInterval() const
	{
		return m_minInterval;
	}

	float GetMaxInterval() const
	{
		return m_maxInterval;
	}

	DECLARE_SIMPLE_DATADESC();
	
private:
	float m_minInterval;
	float m_maxInterval;
};

//-----------------------------------------------------------------------------

class CThinkOnceSemaphore
{
public:
	CThinkOnceSemaphore()
	 :	m_lastTime( -1 )
	{
	}

	bool EnterThink();

	bool DidThink() const;

	void SetDidThink()
	{
		m_lastTime = gpGlobals->curtime;
	}

private:
	float m_lastTime;
};

//-----------------------------------------------------------------------------




enum soundcommands_t
{
	SOUNDCTRL_CHANGE_VOLUME,
	SOUNDCTRL_CHANGE_PITCH,
	SOUNDCTRL_STOP,
	SOUNDCTRL_DESTROY,
};

//Envelope point
struct envelopePoint_t
{
	float	amplitudeMin, amplitudeMax;
	float	durationMin, durationMax;
};

//Envelope description
struct envelopeDescription_t
{
	envelopePoint_t	*pPoints;
	int				nNumPoints;
};








class CPrecacheRegister : public IGameSystem
{
	// Inherited from IGameSystem
public:
	char const *Name_Impl() { return "PrecacheRegister"; }
	bool IsPerFrame_Impl() { return false; }
	bool Init_Impl();
	void PostInit_Impl() {}
	void Shutdown_Impl() {}
	void LevelInitPreEntity_Impl();
	void LevelInitPostEntity_Impl() {}
	void LevelShutdownPreEntity_Impl() {}
	void LevelShutdownPostEntity_Impl();
	void OnSave_Impl() {}
	void OnRestore_Impl() {}
	void SafeRemoveIfDesired_Impl() {}

	// Other public methods
public:
	// constructor, destructor
	CPrecacheRegister();
	~CPrecacheRegister() {}

private:
};

//-----------------------------------------------------------------------------
// Singletons
//-----------------------------------------------------------------------------
extern PrecacheHandler_t g_PrecacheHandler;

extern CPrecacheRegister *g_pPrecacheRegister;



// For introspection

[[gnu::always_inline]] inline constexpr auto UsePrediction() { return 1; }










//Since I'm here, might as well explain how these work.  Base.fgd is the file that connects
//flags to entities.  It is full of lines with this number, a label, and a default value.
//Voila, dynamicly generated checkboxes on the Flags tab of Entity Properties.

// doors
inline constexpr auto SF_DOOR_ROTATE_YAW = 0; // yaw by default

inline constexpr auto SF_DOOR_START_OPEN_OBSOLETE = 1;

inline constexpr auto SF_DOOR_ROTATE_BACKWARDS = 2;

inline constexpr auto SF_DOOR_NONSOLID_TO_PLAYER = 4;

inline constexpr auto SF_DOOR_PASSABLE = 8;

inline constexpr auto SF_DOOR_ONEWAY = 16;

inline constexpr auto SF_DOOR_NO_AUTO_RETURN = 32;

inline constexpr auto SF_DOOR_ROTATE_ROLL = 64;

inline constexpr auto SF_DOOR_ROTATE_PITCH = 128;

inline constexpr auto SF_DOOR_PUSE = 256; // door can be opened by player's use button.

inline constexpr auto SF_DOOR_NONPCS = 512; // NPC can't open

inline constexpr auto SF_DOOR_PTOUCH = 1024; // player touch opens

inline constexpr auto SF_DOOR_LOCKED = 2048; // Door is initially locked

inline constexpr auto SF_DOOR_SILENT = 4096; // Door plays no audible sound, and does not alert NPCs when opened

inline constexpr auto SF_DOOR_USE_CLOSES = 8192; // Door can be +used to close before its autoreturn delay has expired.

inline constexpr auto SF_DOOR_SILENT_TO_NPCS = 16384; // Does not alert NPC's when opened.

inline constexpr auto SF_DOOR_IGNORE_USE = 32768; // Completely ignores player +use commands.

inline constexpr auto SF_DOOR_NEW_USE_RULES = 65536; // For func_door entities, behave more like prop_door_rotating with respect to +USE (changelist 242482)

inline constexpr auto SF_DOOR_START_BREAKABLE = 524288;

namespace physicssound
{
	struct impactsound_t
	{
		void			*pGameData;
		int				entityIndex;
		int				soundChannel;
		float			volume;
		float			impactSpeed;
		unsigned short	surfaceProps;
		unsigned short	surfacePropsHit;
		Vector			origin;
	};

	// UNDONE: Use a sorted container and sort by volume/distance?
	struct soundlist_t
	{
		std::vector< impactsound_t >	elements;
		impactsound_t	&GetElement(int index) { return elements[index]; }
		impactsound_t	&AddElement() { return elements.emplace_back(); }
		int Count() { return std::ssize( elements ); }
		void RemoveAll() { elements.clear(); }
	};

	void AddImpactSound( soundlist_t &list, void *pGameData, int entityIndex, int soundChannel, IPhysicsObject *pObject, int surfaceProps, int surfacePropsHit, float volume, float impactSpeed )
	{
		impactSpeed += 1e-4;
		for ( int i = list.Count()-1; i >= 0; --i )
		{
			impactsound_t &sound = list.GetElement(i);
			// UNDONE: Compare entity or channel somehow?
			// UNDONE: Doing one slot per entity is too noisy.  So now we use one slot per material

			// heuristic - after 4 impacts sounds in one frame, start merging everything
			if ( surfaceProps == sound.surfaceProps || list.Count() > 4 )
			{
				// UNDONE: Store instance volume separate from aggregate volume and compare that?
				if ( volume > sound.volume )
				{
					pObject->GetPosition( &sound.origin, nullptr );
					sound.pGameData = pGameData;
					sound.entityIndex = entityIndex;
					sound.soundChannel = soundChannel;
					sound.surfacePropsHit = surfacePropsHit;
				}
				sound.volume += volume;
				sound.impactSpeed = std::max(impactSpeed,sound.impactSpeed);
				return;
			}
		}

		impactsound_t &sound = list.AddElement();
		sound.pGameData = pGameData;
		sound.entityIndex = entityIndex;
		sound.soundChannel = soundChannel;
		pObject->GetPosition( &sound.origin, nullptr );
		sound.surfaceProps = surfaceProps;
		sound.surfacePropsHit = surfacePropsHit;
		sound.volume = volume;
		sound.impactSpeed = impactSpeed;
	}

	struct breaksound_t
	{
		Vector			origin;
		int				surfacePropsBreak;
	};

	void AddBreakSound( std::vector< breaksound_t > &list, const Vector &origin, unsigned short surfaceProps )
	{
		const surfacedata_t *psurf = physprops->GetSurfaceData( surfaceProps );
		if ( !psurf->sounds.breakSound )
			return;

		for ( int i = std::ssize( list )-1; i >= 0; --i )
		{
			breaksound_t &sound = list[ i ];
			// Allow 3 break sounds before you start merging anything.
			if ( std::ssize( list ) > 2 && surfaceProps == sound.surfacePropsBreak )
			{
				sound.origin = (sound.origin + origin) * 0.5f;
				return;
			}
		}
		breaksound_t sound;
		sound.origin = origin;
		sound.surfacePropsBreak = surfaceProps;
		list.push_back( sound );

	}
} // namespace physicssound
