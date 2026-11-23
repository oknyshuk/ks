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
#include <ihltv.h>
#include <ihltvdirector.h>
#include "../../public/responserules/response_types.h"
#include "responserules/rr_speechconcept.h"
#include "ai_speech.h"
#include "baseentity_shared.h"
#include "game/server/iplayerinfo.h"
#include "input_device.h"
#include "vphysics/player_controller.h"
#include "isaverestore.h"
#include "reflect.h"
#include "reflect_datamap.h"
#include "dt_utlvector_common.h"
#include "reflect_sendtable.h"
#include "cmodel.h"
#include "ispatialpartition.h"
#include "vphysics/object_hash.h"
#include "rope_shared.h"
#include "../predictable_entity.h"
#include "usermessages_schema.h"
#include "cs_gamerules.h"
#include "csgo_limits.h"
#include "../ai_criteria.h"
#include "coordsize.h"
#include "csgo_playeranimstate.h"
// headers the original (pre-split) context of these declarations included
#include "ihltv.h"

module ks.server:shared_defs;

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
import ks.core.numeric;
import ks.tier1.registry;
import ks.tier1.memstack;
import ks.tier1.generichash;
import ks.tier1.vector_ops;
import ks.math.pfns;
import ks.vstdlib.callqueue;
import ks.game.cstrike15.cstrike15_gcconstants;
import ks.game.cstrike15.cs_player_rank_shared;
import :core_types;
import :econ.econ_item_schema_minimal;
import :entity_core;
import :entity_handle;
import :env;
import :vscript_glue;

using namespace ::ks::reflect;


// declarations / purview macros repeated from their home partition
typedef void (CBaseEntity::*inputfunc_t)(inputdata_t &data);
extern ConVar ai_shot_bias_min;
extern ConVar ai_shot_bias_max;

class CActivityRemap
{
public:

	CActivityRemap()
	{
		pExtraBlock = nullptr;
	}

	void SetExtraKeyValueBlock ( KeyValues *pKVBlock )
	{
		pExtraBlock = pKVBlock;
	}

	KeyValues *GetExtraKeyValueBlock ( void ) { return pExtraBlock; }

	Activity 		activity;
	Activity		mappedActivity;

private:

	KeyValues		*pExtraBlock;
};

class CActivityRemapCache
{
public:

	CActivityRemapCache()
	{
	}

	CActivityRemapCache( const CActivityRemapCache& src );

	CActivityRemapCache& operator = ( const CActivityRemapCache& src )
	{
		if ( this == &src )
			return *this;

		int c = std::ssize( src.m_cachedActivityRemaps );
		for ( int i = 0; i < c; i++ )
		{
			m_cachedActivityRemaps.push_back( src.m_cachedActivityRemaps[ i ] );
		}

		return *this;
	}

	std::vector< CActivityRemap > m_cachedActivityRemaps;
};

void UTIL_LoadActivityRemapFile( const char *filename, const char *section, std::vector< CActivityRemap > &entries );

//=========================================================
//=========================================================
extern void ActivityList_Init( void );

extern void ActivityList_Free( void );

extern bool ActivityList_RegisterSharedActivity( const char *pszActivityName, int iActivityIndex );

extern Activity ActivityList_RegisterPrivateActivity( const char *pszActivityName );

extern int ActivityList_IndexForName( const char *pszActivityName );

extern const char *ActivityList_NameForIndex( int iActivityIndex );

extern int ActivityList_HighestIndex();

// This macro guarantees that the names of each activity and the constant used to
// reference it in the code are identical.

// Implemented in shared code
extern void ActivityList_RegisterSharedActivities( void );




inline inputfunc_storage_t ToInputStorage( inputfunc_t pFunction )
{
	static_assert( sizeof( inputfunc_t ) == sizeof( inputfunc_storage_t ) );
	inputfunc_storage_t storage = {};
	std::memcpy( &storage, &pFunction, sizeof( pFunction ) );
	return storage;
}

bool IsHeadTrackingEnabled();

// Purpose: Exposes client-server neutral interfaces implemented in both places


extern IFileSystem				*filesystem;

extern CGaussianRandomStream *randomgaussian;

extern IEngineSound				*enginesound;

extern IMapData					*g_pMapData;			// TODO: current implementations of the 

extern IVoiceServer				*g_pVoiceServer;


extern IStaticPropMgrServer		*staticpropmgr;

extern ISpatialPartition		*partition;


extern IVModelInfo				*modelinfo;

extern IEngineTrace				*enginetrace;

extern CFileLoggingListener		*filelogginglistener;

extern IVDebugOverlay			*debugoverlay;

extern IScriptManager			*scriptmanager;

//-----------------------------------------------------------------------------
// Precaches a material
//-----------------------------------------------------------------------------
void PrecacheMaterial( const char *pMaterialName );

//-----------------------------------------------------------------------------
// Converts a previously precached material into an index
//-----------------------------------------------------------------------------
int GetMaterialIndex( const char *pMaterialName );

//-----------------------------------------------------------------------------
// Converts a previously precached material index into a string
//-----------------------------------------------------------------------------
const char *GetMaterialNameFromIndex( int nMaterialIndex );

//-----------------------------------------------------------------------------
// Precache-related methods for particle systems
//-----------------------------------------------------------------------------
int PrecacheParticleSystem( const char *pParticleSystemName );

int GetParticleSystemIndex( const char *pParticleSystemName );

const char *GetParticleSystemNameFromIndex( int nIndex );

//-----------------------------------------------------------------------------
// Precache-related methods for movies
//-----------------------------------------------------------------------------
void PrecacheMovie( const char *pMovieName );

int GetMovieIndex( const char *pMovieName );

const char *GetMovieNameFromIndex( int nMovieIndex );

// Precache-related methods for effects (used by DispatchEffect)
//-----------------------------------------------------------------------------
void PrecacheEffect( const char *pParticleSystemName );

int GetEffectIndex( const char *pParticleSystemName );

const char *GetEffectNameFromIndex( int nIndex );

void EntityMessageBegin( CBaseEntity * entity, bool reliable = false );

void MessageEnd( void );

// bytewise
void MessageWriteByte( int iValue);

void MessageWriteChar( int iValue);

void MessageWriteShort( int iValue);

void MessageWriteWord( int iValue );

void MessageWriteLong( int iValue);

void MessageWriteFloat( float flValue);

void MessageWriteAngle( float flValue);

void MessageWriteCoord( float flValue);

void MessageWriteVec3Coord( const Vector& rgflValue);

void MessageWriteVec3Normal( const Vector& rgflValue);

void MessageWriteAngles( const QAngle& rgflValue);

void MessageWriteString( const char *sz );

void MessageWriteEntity( int iValue);

void MessageWriteEHandle( CBaseEntity *pEntity ); //encoded as a long

// bitwise
void MessageWriteBool( bool bValue );

void MessageWriteUBitLong( unsigned int data, int numbits );

void MessageWriteSBitLong( int data, int numbits );

void MessageWriteBits( const void *pIn, int nBits );

void MessageWriteBitVecIntegral( const Vector& vecValue );

inline constexpr auto WRITE_LONG = (MessageWriteLong);

inline constexpr auto WRITE_FLOAT = (MessageWriteFloat);

inline constexpr auto WRITE_ANGLE = (MessageWriteAngle);

inline constexpr auto WRITE_COORD = (MessageWriteCoord);

inline constexpr auto WRITE_VEC3COORD = (MessageWriteVec3Coord);

inline constexpr auto WRITE_VEC3NORMAL = (MessageWriteVec3Normal);

inline constexpr auto WRITE_ANGLES = (MessageWriteAngles);

inline constexpr auto WRITE_STRING = (MessageWriteString);

inline constexpr auto WRITE_ENTITY = (MessageWriteEntity);

inline constexpr auto WRITE_EHANDLE = (MessageWriteEHandle);

// Bitwise
inline constexpr auto WRITE_BOOL = (MessageWriteBool);

inline constexpr auto WRITE_UBITLONG = (MessageWriteUBitLong);

inline constexpr auto WRITE_SBITLONG = (MessageWriteSBitLong);

inline constexpr auto WRITE_BITS = (MessageWriteBits);

inline constexpr auto WRITE_VEC3_INTEGRAL = (MessageWriteBitVecIntegral);






// Purpose: Shared util code between client and server.

//-----------------------------------------------------------------------------
// Forward declarations
//-----------------------------------------------------------------------------

extern ConVar developer;	// developer mode

// Clear all recipients of a send proxy and set only the specified client (and its split screen
// players), or set all recipients save for it. Server only. Note: these are CLIENT indices.
void SendProxyRecipients_SetOnly( CSendProxyRecipients *pRecipients, int iClient );

void SendProxyRecipients_ExcludeOnly( CSendProxyRecipients *pRecipients, int iClient );

// Returns true if the trace hit the world entity.
// If this returns true, then you can't use GetHitBoxIndex().
bool TraceDidHitWorld( const CGameTrace &tr );

// Returns true if the trace hit something and it wasn't the world.
bool TraceDidHitNonWorldEntity( const CGameTrace &tr );

// Gets the entity's network index if the trace has hit an entity.
// If not, returns -1.
int TraceGetEntityIndex( const CGameTrace &tr );

//-----------------------------------------------------------------------------
// Language IDs.
//-----------------------------------------------------------------------------
inline constexpr auto LANGUAGE_ENGLISH = 0;

inline constexpr auto LANGUAGE_GERMAN = 1;

inline constexpr auto LANGUAGE_FRENCH = 2;

inline constexpr auto LANGUAGE_BRITISH = 3;

//-----------------------------------------------------------------------------
// Pitch + yaw
//-----------------------------------------------------------------------------
float		UTIL_VecToYaw			(const Vector &vec);

float		UTIL_VecToPitch			(const Vector &vec);

float		UTIL_VecToYaw			(const matrix3x4_t& matrix, const Vector &vec);

float		UTIL_VecToPitch			(const matrix3x4_t& matrix, const Vector &vec);

Vector		UTIL_YawToVector		( float yaw );

//-----------------------------------------------------------------------------
// Shared random number generators for shared/predicted code:
// whenever generating random numbers in shared/predicted code, these functions
// have to be used. Each call should specify a unique "sharedname" string that
// seeds the random number generator. In loops make sure the "additionalSeed"
// is increased with the loop counter, otherwise it will always return the
// same random number
//-----------------------------------------------------------------------------
float	SharedRandomFloat( const char *sharedname, float flMinVal, float flMaxVal, int additionalSeed = 0 );

int		SharedRandomInt( const char *sharedname, int iMinVal, int iMaxVal, int additionalSeed = 0 );

Vector	SharedRandomVector( const char *sharedname, float minVal, float maxVal, int additionalSeed = 0 );

QAngle	SharedRandomAngle( const char *sharedname, float minVal, float maxVal, int additionalSeed = 0 );

//-----------------------------------------------------------------------------
// Standard collision filters...
//-----------------------------------------------------------------------------
bool PassServerEntityFilter( const IHandleEntity *pTouch, const IHandleEntity *pPass );

bool StandardFilterRules( IHandleEntity *pHandleEntity, int fContentsMask );

// "weapon_"
inline constexpr auto WEAPON_CLASSNAME_PREFIX_LENGTH = 7;

bool IsWeaponClassname( const char *pszClassName );

//-----------------------------------------------------------------------------
// Converts an IHandleEntity to an CBaseEntity
//-----------------------------------------------------------------------------
const CBaseEntity *EntityFromEntityHandle( const IHandleEntity *pConstHandleEntity );

CBaseEntity *EntityFromEntityHandle( IHandleEntity *pHandleEntity );

typedef bool (*ShouldHitFunc_t)( IHandleEntity *pHandleEntity, int contentsMask );


void IndexModelSequences( CStudioHdr *pstudiohdr );

void VerifySequenceIndex( CStudioHdr *pstudiohdr );

void SetEventIndexForSequence( mstudioseqdesc_t &seqdesc );

void BuildAllAnimationEventIndexes( CStudioHdr *pstudiohdr );

float GetSequenceLinearMotionAndDuration( CStudioHdr *pstudiohdr, int iSequence, const float poseParameter[], Vector *pVec );

void GetEyePosition( CStudioHdr *pstudiohdr, Vector &vecEyePosition );

inline constexpr auto NOMOTION = 99999;

int GetSequenceFlags( CStudioHdr *pstudiohdr, int sequence );

int GetAnimationEvent( CStudioHdr *pstudiohdr, int sequence, animevent_t *pNPCEvent, float flStart, float flEnd, int index );

bool HasAnimationEventOfType( CStudioHdr *pstudiohdr, int sequence, int type );

void GetAttachmentLocalSpace( CStudioHdr *pstudiohdr, int attachIndex, matrix3x4_t &pLocalToWorld );

float SetBlending( CStudioHdr *pstudiohdr, int sequence, int *pblendings, int iBlender, float flValue );

int FindHitboxSetByName( CStudioHdr *pstudiohdr, const char *name );

enum animtag_indices
{
	ANIMTAG_INVALID = -1,
	ANIMTAG_UNINITIALIZED = 0,
	ANIMTAG_STARTCYCLE_N,
	ANIMTAG_STARTCYCLE_NE,
	ANIMTAG_STARTCYCLE_E,
	ANIMTAG_STARTCYCLE_SE,
	ANIMTAG_STARTCYCLE_S,
	ANIMTAG_STARTCYCLE_SW,
	ANIMTAG_STARTCYCLE_W,
	ANIMTAG_STARTCYCLE_NW,
	ANIMTAG_AIMLIMIT_YAWMIN_IDLE,
	ANIMTAG_AIMLIMIT_YAWMAX_IDLE,
	ANIMTAG_AIMLIMIT_YAWMIN_WALK,
	ANIMTAG_AIMLIMIT_YAWMAX_WALK,
	ANIMTAG_AIMLIMIT_YAWMIN_RUN,
	ANIMTAG_AIMLIMIT_YAWMAX_RUN,
	ANIMTAG_AIMLIMIT_YAWMIN_CROUCHIDLE,
	ANIMTAG_AIMLIMIT_YAWMAX_CROUCHIDLE,
	ANIMTAG_AIMLIMIT_YAWMIN_CROUCHWALK,
	ANIMTAG_AIMLIMIT_YAWMAX_CROUCHWALK,
	ANIMTAG_AIMLIMIT_PITCHMIN_IDLE,
	ANIMTAG_AIMLIMIT_PITCHMAX_IDLE,
	ANIMTAG_AIMLIMIT_PITCHMIN_WALKRUN,
	ANIMTAG_AIMLIMIT_PITCHMAX_WALKRUN,
	ANIMTAG_AIMLIMIT_PITCHMIN_CROUCH,
	ANIMTAG_AIMLIMIT_PITCHMAX_CROUCH,
	ANIMTAG_AIMLIMIT_PITCHMIN_CROUCHWALK,
	ANIMTAG_AIMLIMIT_PITCHMAX_CROUCHWALK,
	ANIMTAG_WEAPON_POSTLAYER,
	ANIMTAG_FLASHBANG_PASSABLE,
	ANIMTAG_COUNT
};











inline constexpr auto BCF_NO_ANIMATION_SKIP = ( 1 << 0 ); // Do not allow PVS animation skipping (mostly for attachments being critical to an entity)

inline constexpr auto BCF_IS_IN_SPAWN = ( 1 << 1 ); // Is currently inside of spawn, always evaluate animations

extern IDataCache *datacache;


//=========================================================
// Plane
//=========================================================
class CPlane 
{
public:
	CPlane ( void );

	//=========================================================
	// InitializePlane - Takes a normal for the plane and a
	// point on the plane and 
	//=========================================================
	void InitializePlane ( const Vector &vecNormal, const Vector &vecPoint );

	//=========================================================
	// PointInFront - determines whether the given vector is 
	// in front of the plane. 
	//=========================================================
	bool PointInFront ( const Vector &vecPoint );

	//=========================================================
	// How far off the plane is this point?
	//=========================================================
	float PointDist( const Vector &vecPoint );

private:
	Vector	m_vecNormal;
	float	m_flDist;
	bool	m_fInitialized;
};





// Purpose: Used to influence the initial force for a dying NPC's ragdoll.
//			Passive entity. Just represents position in the world, radius, force

inline constexpr auto SF_RAGDOLLMAGNET_BAR = 0x00000002; // this is a bar magnet.


template <typename T1> [[gnu::always_inline]] inline auto AllocPooledStringConstant( T1 pszValue ) { return AllocPooledString( pszValue ); }

string_t FindPooledString( const char *pszValue );

void RemovePooledString( const char *pszValue );

//-----------------------------------------------------------------------------
// String system accessor
//-----------------------------------------------------------------------------
IGameSystem *GameStringSystem();

// This class provides hooks into the map-entity loading process that allows CS to do some tricks
// when restarting the round. The main trick it tries to do is recreate all 
// What the map-entity parse functions take: a pointer to any filter object with
// ShouldCreateEntity( const char * ) and CreateNextEntity( const char * ), or null (create everything).
class MapEntityFilterRef
{
public:
	MapEntityFilterRef( std::nullptr_t ) {}

	template < class T > requires requires( T &t, const char *pClassname ) { { t.ShouldCreateEntity( pClassname ) } -> std::convertible_to< bool >; { t.CreateNextEntity( pClassname ) } -> std::convertible_to< CBaseEntity * >; }
	MapEntityFilterRef( T *pFilter )
	{
		if ( !pFilter )
			return;
		m_pObj = pFilter;
		m_pShouldCreate = []( void *o, const char *pClassname ) -> bool { return static_cast< T * >( o )->ShouldCreateEntity( pClassname ); };
		m_pCreateNext = []( void *o, const char *pClassname ) -> CBaseEntity * { return static_cast< T * >( o )->CreateNextEntity( pClassname ); };
	}

	bool ShouldCreateEntity( const char *pClassname ) const { return m_pShouldCreate( m_pObj, pClassname ); }
	CBaseEntity *CreateNextEntity( const char *pClassname ) const { return m_pCreateNext( m_pObj, pClassname ); }

	// false for the null filter
	explicit operator bool() const { return m_pObj != nullptr; }

private:
	void			*m_pObj = nullptr;
	bool			( *m_pShouldCreate )( void *, const char * ) = nullptr;
	CBaseEntity *	( *m_pCreateNext )( void *, const char * ) = nullptr;
};


const char *GetWeaponProficiencyName( WeaponProficiency_t proficiency );





// Purpose: The worldspawn entity. This spawns first when each level begins.

enum
{
	TIME_MIDNIGHT	= 0,
	TIME_DAWN,
	TIME_MORNING,
	TIME_AFTERNOON,
	TIME_DUSK,
	TIME_EVENING,
};









// When moving this fast, he plays run anim.
inline constexpr auto ARBITRARY_RUN_SPEED = 175.0f;

inline constexpr auto HOSTAGE_JUMP_POWER = 200.0f;

inline constexpr const char *HOSTAGE_ANIM_MODEL = "models/hostage/hostage.mdl";

inline constexpr auto MOVESTATE_IDLE = 0;

inline constexpr auto MOVESTATE_WALK = 1;

inline constexpr auto MOVESTATE_RUN = 2;

// Loadout slot names for debugging
inline const char* g_szLoadoutStrings[] = {
	"melee", "c4", "secondary0", "secondary1", "secondary2", "secondary3", "secondary4",
	"smg0", "smg1", "smg2", "smg3", "smg4",
	"rifle0", "rifle1", "rifle2", "rifle3", "rifle4", "rifle5",
	"heavy0", "heavy1", "heavy2", "heavy3", "heavy4", "heavy5",
	"grenade0", "grenade1", "grenade2", "grenade3", "grenade4", "grenade5",
	"equipment0", "equipment1", "equipment2", "equipment3", "equipment4",
	"clothing_hands", "musickit", "flair0", "spray0"
};

inline constexpr auto INVALID_ITEM_ID = ((itemid_t)0);

// Kill eater event types (StatTrak)
enum kill_eater_event_t
{
	kKillEaterEvent_Kills = 0,
	kKillEaterEvent_PlayerKill = 0,
	kKillEaterEvent_MVPs,
	kKillEaterEvent_COUNT
};

// Forward declarations for item schema stubs (defined in weapon_parse.h)

// CCStrike15ItemDefinition and GameItemDefinition_t are aliases for CEconItemDefinition
typedef CEconItemDefinition CCStrike15ItemDefinition;

typedef CEconItemDefinition GameItemDefinition_t;

// Item found method strings (stub)
inline constexpr auto NUM_ITEM_FOUND_METHODS = 22;

extern const char *g_pszItemFoundMethodStrings[NUM_ITEM_FOUND_METHODS];

// CS-specific viewport panels
inline constexpr const char *PANEL_CHOOSE_CLASS = "choose_class";

// Buy sub menus
// #define MENU_PISTOL					"menu_pistol"
// #define MENU_SHOTGUN				"menu_shotgun"
// #define MENU_RIFLE					"menu_rifle"
// #define MENU_SMG					"menu_smg"
// #define MENU_MACHINEGUN				"menu_mg"
// #define MENU_EQUIPMENT				"menu_equip"

inline constexpr auto CSTRIKE_VISUALS_DATA_BYTES = 96;

inline constexpr auto MAX_HOSTAGE_RESCUES = 4;

inline constexpr auto MATCH_STATS_TEAM_SWAP_ROUND = 15;

inline constexpr auto GRENADE_DEFAULT_SIZE = 2.0;

// Brock H. - TR - 03/31/09
// This will allow the player to control CS bots

// demo & press build flags

// Code for subscribing to SO caches for other players is disabled on the client because
// we don't use it, and the optimization to have the server send all inventory data instead
// of the gc has broken it. If we need that in the future for some reason, re-enable and figure out 
// how to network (subscribing is expensive, probably should network from server like dota does).
//#define ENABLE_CLIENT_INVENTORIES_FOR_OTHER_PLAYERS

// E3

//=============================================================================
inline constexpr const char *CSTRIKE_DEFAULT_AVATAR = "avatar_default_64";

inline constexpr const char *CSTRIKE_DEFAULT_T_AVATAR = "avatar_default-t_64";

inline constexpr const char *CSTRIKE_DEFAULT_CT_AVATAR = "avatar_default_64";

//=============================================================================

extern const float CS_PLAYER_SPEED_RUN;

extern const float CS_PLAYER_SPEED_VIP;

extern const float CS_PLAYER_SPEED_SHIELD;

extern const float CS_PLAYER_SPEED_STOPPED;

extern const float CS_PLAYER_SPEED_HAS_HOSTAGE;

extern const float CS_PLAYER_SPEED_OBSERVER;

extern const float CS_PLAYER_SPEED_DUCK_MODIFIER;

extern const float CS_PLAYER_SPEED_WALK_MODIFIER;

extern const float CS_PLAYER_SPEED_CLIMB_MODIFIER;

extern const float CS_PLAYER_HEAVYARMOR_FLINCH_MODIFIER;

extern const float CS_PLAYER_DUCK_SPEED_IDEAL;

namespace TeamJoinFailedReason
{
	enum Type
	{
		CHANGED_TOO_OFTEN,
		BOTH_TEAMS_FULL,
		TERRORISTS_FULL,
		CTS_FULL,
		CANT_JOIN_SPECTATOR,
		HUMANS_CAN_ONLY_JOIN_TS,
		HUMANS_CAN_ONLY_JOIN_CTS,
		TOO_MANY_TS,
		TOO_MANY_CTS,
	};
};

inline constexpr auto CS_HOSTAGE_TRANSTIME_PICKUP = 0.1;

inline constexpr auto CS_HOSTAGE_TRANSTIME_DROP = 0.25;

inline constexpr auto CS_HOSTAGE_TRANSTIME_RESCUE = 4.0;

enum EHostageStates_t
{
	k_EHostageStates_Idle = 0,
	k_EHostageStates_BeingUntied,
	k_EHostageStates_GettingPickedUp,
	k_EHostageStates_BeingCarried,
	k_EHostageStates_FollowingPlayer,
	k_EHostageStates_GettingDropped,
	k_EHostageStates_Rescued,
	k_EHostageStates_Dead,
};

inline constexpr auto CONSTANT_UNITS_SMOKEGRENADERADIUS = 166;

inline constexpr auto CONSTANT_UNITS_GENERICGRENADERADIUS = 115;

const float SmokeGrenadeRadius = CONSTANT_UNITS_SMOKEGRENADERADIUS;

const float FlashbangGrenadeRadius = CONSTANT_UNITS_GENERICGRENADERADIUS;

const float HEGrenadeRadius = CONSTANT_UNITS_GENERICGRENADERADIUS;

const float MolotovGrenadeRadius = CONSTANT_UNITS_GENERICGRENADERADIUS;

const float DecoyGrenadeRadius = CONSTANT_UNITS_GENERICGRENADERADIUS;

// These go in CCSPlayer::m_iAddonBits and get sent to the client so it can create
// grenade models hanging off players.
// [mlowrance] Molotov purposely left out
inline constexpr auto ADDON_FLASHBANG_1 = 0x0001;

inline constexpr auto ADDON_FLASHBANG_2 = 0x0002;

inline constexpr auto ADDON_HE_GRENADE = 0x0004;

inline constexpr auto ADDON_SMOKE_GRENADE = 0x0008;

inline constexpr auto ADDON_C4 = 0x0010;

inline constexpr auto ADDON_DEFUSEKIT = 0x0020;

inline constexpr auto ADDON_PRIMARY = 0x0040;

inline constexpr auto ADDON_PISTOL = 0x0080;

inline constexpr auto ADDON_PISTOL2 = 0x0100;

inline constexpr auto ADDON_DECOY = 0x0200;

inline constexpr auto ADDON_KNIFE = 0x0400;

inline constexpr auto ADDON_MASK = 0x0800;

inline constexpr auto ADDON_TAGRENADE = 0x1000;

inline constexpr auto ADDON_CLIENTSIDE_HOLIDAY_HAT = ( 0x1 << NUM_ADDON_BITS );

inline constexpr auto ADDON_CLIENTSIDE_GHOST = ( 0x2 << NUM_ADDON_BITS );

inline constexpr auto ADDON_CLIENTSIDE_ASSASSINATION_TARGET = ( 0x4 << NUM_ADDON_BITS );

inline constexpr auto NUM_CLIENTSIDE_ADDON_BITS = 3;

// Indices of each weapon slot.
inline constexpr auto WEAPON_SLOT_RIFLE = 0; // (primary slot)

inline constexpr auto WEAPON_SLOT_PISTOL = 1; // (secondary slot)

inline constexpr auto WEAPON_SLOT_KNIFE = 2;

inline constexpr auto WEAPON_SLOT_GRENADES = 3;

inline constexpr auto WEAPON_SLOT_C4 = 4;

inline constexpr auto WEAPON_SLOT_FIRST = 0;

inline constexpr auto WEAPON_SLOT_LAST = 4;

inline constexpr auto TEAM_TERRORIST_BASE0 = TEAM_TERRORIST - 2;

inline constexpr auto TEAM_CT_BASE0 = TEAM_CT - 2;

// [menglish] CS specific death animation time now that freeze cam is implemented
//			in order to linger on the players body less 
inline constexpr auto CS_DEATH_ANIMATION_TIME = 0.5;

 
// [tj] The number of times you must kill a given player to be dominating them
// Should always be more than 1
inline constexpr auto CS_KILLS_FOR_DOMINATION = 4;

inline constexpr auto CS_DEATH_DOMINATION = 0x0001; // killer is dominating victim

inline constexpr auto CS_DEATH_REVENGE = 0x0002; // killer got revenge on victim

//--------------
// CSPort Specific damage flags
//--------------
inline constexpr auto DMG_HEADSHOT = (DMG_LASTGENERICFLAG<<1);

struct PlayerViewmodelArmConfig
{
	const char *szPlayerModelSearchSubStr;
	const char *szSkintoneIndex;
	const char *szAssociatedGloveModel;
	const char *szAssociatedSleeveModel;
	const char *szAssociatedSleeveModelEconOverride;
};

inline constexpr auto PUSHAWAY_THINK_INTERVAL = (1.0f / 20.0f);

inline constexpr auto GLOWUPDATE_DEFAULT_THINK_INTERVAL = 0.2f;

inline constexpr auto CS_MAX_PLAYER_MODELS = 10;

inline constexpr auto CS_CLASS_NONE = 0;

const PlayerViewmodelArmConfig *GetPlayerViewmodelArmConfigForPlayerModel( const char* szPlayerModel );

class PlayerModelInfo
{
public:
	PlayerModelInfo();

	bool IsTClass( int classID );
	bool IsCTClass( int classID );

	int GetFirstTClass( void ) const { return 1; }
	int GetFirstCTClass( void ) const { return m_NumTModels + 1; }
	int GetFirstClass( void ) const { return GetFirstTClass(); }

	int GetLastTClass( void ) const { return m_NumTModels; }
	int GetLastCTClass( void ) const { return m_NumTModels + m_NumCTModels; }
	int GetLastClass( void ) const { return GetLastCTClass(); }

	int GetNextClassForTeam( int team );

	const char *GetClassName( int classID );
	const char *GetClassModelPath( int classID );

	int GetNumTModels( void ) const { return m_NumTModels; }
	int GetNumCTModels( void ) const { return m_NumCTModels; }

	void InitializeForCurrentMap( void );

private:	
	void AddModel( const char *modelName );
	void SetTViewModelArms( const char *modelName );
	void SetCTViewModelArms( const char *modelName );

public:
	static const char* g_customizationModelCT;
	static const char* g_customizationModelT;
	static const char *g_defaultTModel;
	static const char *g_defaultCTModel;

	static PlayerModelInfo* GetPtr( void ) { return &s_PlayerModelInfo; }

private:
	static PlayerModelInfo s_PlayerModelInfo;

	char m_ClassModelPaths[CS_MAX_PLAYER_MODELS][MAX_MODEL_STRING_SIZE];
	char m_ClassNames[CS_MAX_PLAYER_MODELS][MAX_MODEL_STRING_SIZE];
	char m_mapName[MAX_MODEL_STRING_SIZE];

	int m_NumTModels;
	int m_NumCTModels;
	int m_NumModels;
	int m_nNextClassT;
	int m_nNextClassCT;
};

// Keep these in sync with CSClasses.
inline constexpr auto CS_MUZZLEFLASH_NONE = -1;

inline constexpr auto CS_MUZZLEFLASH_NORM = 0;

inline constexpr auto CS_MUZZLEFLASH_X = 1;

extern const char *pszWinPanelCategoryHeaders[];


enum
{
	VPHYS_WALK = 0,
	VPHYS_CROUCH,
	VPHYS_NOCLIP,
};

// useful cosines
inline constexpr auto DOT_1DEGREE = 0.9998476951564;

inline constexpr auto DOT_2DEGREE = 0.9993908270191;

inline constexpr auto DOT_3DEGREE = 0.9986295347546;

inline constexpr auto DOT_4DEGREE = 0.9975640502598;

inline constexpr auto DOT_5DEGREE = 0.9961946980917;

inline constexpr auto DOT_6DEGREE = 0.9945218953683;

inline constexpr auto DOT_7DEGREE = 0.9925461516413;

inline constexpr auto DOT_8DEGREE = 0.9902680687416;

inline constexpr auto DOT_9DEGREE = 0.9876883405951;

inline constexpr auto DOT_10DEGREE = 0.9848077530122;

inline constexpr auto DOT_15DEGREE = 0.9659258262891;

inline constexpr auto DOT_20DEGREE = 0.9396926207859;

inline constexpr auto DOT_25DEGREE = 0.9063077870367;

inline constexpr auto DOT_30DEGREE = 0.866025403784;

inline constexpr auto DOT_45DEGREE = 0.707106781187;

//#define DEBUG_MOTION_CONTROLLERS  //uncomment to spew debug data while in a motion controller

enum HltvUiType_t
{
	HLTV_UI_XRAY_ON = 0,
	HLTV_UI_XRAY_OFF,
	HLTV_UI_SCOREBOARD_ON,
	HLTV_UI_SCOREBOARD_OFF,
	HLTV_UI_OVERVIEW_ON,
	HLTV_UI_OVERVIEW_OFF,
	HLTV_UI_GRAPHS_ON,
	HLTV_UI_GRAPHS_OFF
};






// Purpose: Defines a class for objects that break after taking a certain amount
//			of damage.

typedef enum { expRandom = 0, expDirected, expUsePrecise} Explosions;

typedef enum { matGlass = 0, matWood, matMetal, matFlesh, matCinderBlock, matCeilingTile, matComputer, matUnbreakableGlass, matRocks, matMetalPanel, matNone, matLastMaterial } Materials;

// Each game rules class must register using this in it's .cpp file.

class CGameRulesRegister
{
public:
	using CreateGameRulesFn = void (*)();

	CGameRulesRegister( const char *pClassName, CreateGameRulesFn fn );

	// Constructs a T, then publishes it as g_pGameRules. The constructors call code that reaches GameRules(),
	// so publishing from the CGameRules base constructor exposed unconstructed members. Work that needs the
	// published rules goes into an optional T::FinishConstruction(), run once the object is complete.
	template < class T >
	static void Create()
	{
		T *pRules = new T;
		g_pGameRules = pRules;
		if constexpr ( requires { pRules->FinishConstruction(); } )
			pRules->FinishConstruction();
	}

	// Allocates the gamerules object associated with this class.
	void CreateGameRules();

	static CGameRulesRegister* FindByName( const char *pName );

private:
	const char *m_pClassName;
	CreateGameRulesFn m_pFn;
	CGameRulesRegister *m_pNext;	// Links it into the global list.
	
	static CGameRulesRegister *s_pHead;

};

	// Server calls this at startup.
	void CreateNetworkStringTables_GameRules();

	
	// Server calls this to install a specific game rules object. The class should have been registered
	// with a CGameRulesRegister.
	void CreateGameRulesObject( const char *pClassName );

class CModelSoundsCache
{
public:
	std::flat_set< int > sounds;

	CModelSoundsCache();
	CModelSoundsCache( const CModelSoundsCache& src );

	void PrecacheSoundList();

	void Save( ks::byte_writer& buf );
	void Restore( ks::byte_reader& buf );
	void Rebuild( char const *filename );

	static void FindOrAddScriptSound( std::flat_set< int >& sounds, char const *soundname );
	static void BuildAnimationEventSoundList( CStudioHdr *hdr, std::flat_set< int >& sounds );
private:
	char const *GetSoundName( int index );
};

IMoveHelper* MoveHelperServer();


const int MAX_PUSHED_ENTITIES = 32;

// Purpose: Controls the pose parameters of a model

inline constexpr auto MAX_POSE_CONTROLLED_PROPS = 4; // Number of entities by the same name that can be controlled


inline constexpr auto EVENT_SPECIFIC = 0;

inline constexpr auto EVENT_SCRIPTED = 1000; // see scriptevent.h

inline constexpr auto EVENT_SHARED = 2000;

inline constexpr auto EVENT_WEAPON = 3000;

inline constexpr auto EVENT_CLIENT = 5000;

inline constexpr auto NPC_EVENT_BODYDROP_LIGHT = 2001;

inline constexpr auto NPC_EVENT_BODYDROP_HEAVY = 2002;

inline constexpr auto NPC_EVENT_SWISHSOUND = 2010;

inline constexpr auto NPC_EVENT_180TURN = 2020;

inline constexpr auto NPC_EVENT_ITEM_PICKUP = 2040;

inline constexpr auto NPC_EVENT_WEAPON_DROP = 2041;

inline constexpr auto NPC_EVENT_WEAPON_SET_SEQUENCE_NAME = 2042;

inline constexpr auto NPC_EVENT_WEAPON_SET_SEQUENCE_NUMBER = 2043;

inline constexpr auto NPC_EVENT_WEAPON_SET_ACTIVITY = 2044;

inline constexpr auto NPC_EVENT_LEFTFOOT = 2050;

inline constexpr auto NPC_EVENT_RIGHTFOOT = 2051;

inline constexpr auto NPC_EVENT_OPEN_DOOR = 2060;

// !! DON'T CHANGE TO ORDER OF THESE.  THEY ARE HARD CODED IN THE WEAPON QC FILES (YUCK!) !!
inline constexpr auto EVENT_WEAPON_MELEE_HIT = 3001;

inline constexpr auto EVENT_WEAPON_SMG1 = 3002;

inline constexpr auto EVENT_WEAPON_MELEE_SWISH = 3003;

inline constexpr auto EVENT_WEAPON_SHOTGUN_FIRE = 3004;

inline constexpr auto EVENT_WEAPON_THROW = 3005;

inline constexpr auto EVENT_WEAPON_AR1 = 3006;

inline constexpr auto EVENT_WEAPON_AR2 = 3007;

inline constexpr auto EVENT_WEAPON_HMG1 = 3008;

inline constexpr auto EVENT_WEAPON_SMG2 = 3009;

inline constexpr auto EVENT_WEAPON_MISSILE_FIRE = 3010;

inline constexpr auto EVENT_WEAPON_SNIPER_RIFLE_FIRE = 3011;

inline constexpr auto EVENT_WEAPON_AR2_GRENADE = 3012;

inline constexpr auto EVENT_WEAPON_THROW2 = 3013;

inline constexpr auto EVENT_WEAPON_PISTOL_FIRE = 3014;

inline constexpr auto EVENT_WEAPON_RELOAD = 3015;

inline constexpr auto EVENT_WEAPON_THROW3 = 3016;

inline constexpr auto EVENT_WEAPON_RELOAD_SOUND = 3017; // Use this + EVENT_WEAPON_RELOAD_FILL_CLIP to prevent shooting during the reload animation

inline constexpr auto EVENT_WEAPON_RELOAD_FILL_CLIP = 3018;

inline constexpr auto EVENT_WEAPON_SMG1_BURST1 = 3101; // first round in a 3-round burst

inline constexpr auto EVENT_WEAPON_SMG1_BURSTN = 3102; // 2, 3 rounds

inline constexpr auto EVENT_WEAPON_AR2_ALTFIRE = 3103;

inline constexpr auto EVENT_WEAPON_SEQUENCE_FINISHED = 3900;

// NOTE: MUST BE THE LAST WEAPON EVENT -- ONLY WEAPON EVENTS BETWEEN EVENT_WEAPON AND THIS
inline constexpr auto EVENT_WEAPON_LAST = 3999;

// Because the client and server have a shared memory space for event data,
// but use different indexes for the event (servers cache them all upfront, 
// while client creates them as sequences fire) we're going to store the server
// index in the low word and the client index in the high word.
//
// studio.h is a public header, so we'll use this matching struct to do the
// conversion and not force us to macro all the code that checks the event member.
// This struct's data MUST match mstudioevent_t
//
// BUT events that use the old event system use the entire dword which will always
// match between client and server. Instead of wrapping everything in if checks, 
// for ( type & AE_TYPE_NEWEVENTSYSTEM ) we use the Event accessors to set/get 
// while doing the check under the hood.
//
// -Jeep
struct mstudioevent_for_client_server_t
{
	float				cycle;
	unsigned short	_event_highword;	// Placeholder for the high word
	union
	{
		// Server shares with the low word
		unsigned short	_event_lowword;
		unsigned short	event_newsystem;
	};

	int					type;
	inline const char * pszOptions( void ) const { return options; }
	char				options[64];

	int					szeventindex;
	inline char * const pszEventName( void ) const { return ((char *)this) + szeventindex; }

	// For setting and getting through Event, check the AE_TYPE_NEWEVENTSYSTEM flag to decide
	// if we should set/get just the short used by the client/server or use the whole int.
	int Event_OldSystem( void ) const { return *static_cast< const int* >( static_cast< const void* >( &_event_highword ) ); }
	void Event_OldSystem( int nEvent ) { *static_cast< int* >( static_cast< void* >( &_event_highword ) ) = nEvent; }
	int Event( void ) const
	{
		if ( type & AE_TYPE_NEWEVENTSYSTEM )
			return event_newsystem;

		return Event_OldSystem();
	}
	void Event( int nEvent )
	{
		if ( type & AE_TYPE_NEWEVENTSYSTEM )
		{
			event_newsystem = nEvent;
		}
		else
		{
			Event_OldSystem( nEvent );
		}
	}
};





	inline int Server_EHandleToInt( const EHANDLE &hIn )
	{
		if ( hIn.Get() )
		{
			int iSerialNum = hIn.GetSerialNumber() & (1 << NUM_NETWORKED_EHANDLE_SERIAL_NUMBER_BITS) - 1;
			return ( hIn.GetEntryIndex() | (iSerialNum << MAX_EDICT_BITS) );
		}
		else
		{
			return INVALID_NETWORKED_EHANDLE_VALUE;
		}
	}

//---------------------------------------------------------
// Caches off a shot direction and allows you to perform
// various operations on it without having to recalculate
// vecRight and vecUp each time. 
//---------------------------------------------------------
class CShotManipulator
{
public:
	CShotManipulator( const Vector &vecForward )
	{
		SetShootDir( vecForward );
	};

	void SetShootDir( const Vector &vecForward )
	{
		m_vecShotDirection = vecForward;
		VectorVectors( m_vecShotDirection, m_vecRight, m_vecUp );
	}

	const Vector &ApplySpread( const Vector &vecSpread, float bias = 1.0 );
	const Vector &ApplyAngularSpread( const Vector &vecSpread, float bias = 1.0 );

	const Vector &GetShotDirection()	{ return m_vecShotDirection; }
	const Vector &GetResult()			{ return m_vecResult; }
	const Vector &GetRightVector()		{ return m_vecRight; }
	const Vector &GetUpVector()			{ return m_vecUp;}

private:
	Vector m_vecShotDirection;
	Vector m_vecRight;
	Vector m_vecUp;
	Vector m_vecResult;
};


//---------------------------------------------------------
// Take a vector (direction) and another vector (spread) 
// and modify the direction to point somewhere within the 
// spread. This used to live inside FireBullets.
//---------------------------------------------------------
const Vector &CShotManipulator::ApplySpread( const Vector &vecSpread, float bias )
{
	// get circular gaussian spread
	float x, y, z;

	if ( bias > 1.0 )
		bias = 1.0;
	else if ( bias < 0.0 )
		bias = 0.0;

	float shotBiasMin = ai_shot_bias_min.GetFloat();
	float shotBiasMax = ai_shot_bias_max.GetFloat();

	// 1.0 gaussian, 0.0 is flat, -1.0 is inverse gaussian
	float shotBias = ( ( shotBiasMax - shotBiasMin ) * bias ) + shotBiasMin;

	float flatness = ( std::fabsf(shotBias) * 0.5 );

	do
	{
		x = random_valve->RandomFloat(-1,1) * flatness + random_valve->RandomFloat(-1,1) * (1 - flatness);
		y = random_valve->RandomFloat(-1,1) * flatness + random_valve->RandomFloat(-1,1) * (1 - flatness);
		if ( shotBias < 0 )
		{
			x = ( x >= 0 ) ? 1.0 - x : -1.0 - x;
			y = ( y >= 0 ) ? 1.0 - y : -1.0 - y;
		}
		z = x*x+y*y;
	} while (z > 1);

	m_vecResult = m_vecShotDirection + x * vecSpread.x * m_vecRight + y * vecSpread.y * m_vecUp;

	return m_vecResult;
}

const Vector &CShotManipulator::ApplyAngularSpread( const Vector &vecSpread, float bias )
{
	float x, y, z;
	x = vecSpread[0] * random_valve->RandomFloat(-0.5f, 0.5f);
	y = vecSpread[1] * random_valve->RandomFloat(-0.5f, 0.5f);
	z = vecSpread[2] * random_valve->RandomFloat(-0.5f, 0.5f);

	matrix3x4_t matrix;
	QAngle qa(x,y,z);
	AngleMatrix( qa, matrix );
	VectorTransform(m_vecShotDirection, matrix, m_vecResult);
	return m_vecResult;
}

// solid_t parsing
class CSolidSetDefaults
{
public:
	void ParseKeyValue( void *pData, const char *pKey, const char *pValue ) {}
	void SetDefaults( void *pData );
};

extern CSolidSetDefaults g_SolidSetup;





// Soundent.h - the entity that spawns when the world 
// spawns, and handles the world's active and free sound
// lists.

enum
{
	MAX_WORLD_SOUNDS_SP	= 64,	// Maximum number of sounds handled by the world at one time in single player.
	// This is also the number of entries saved in a savegame file (for b/w compatibility).

	MAX_WORLD_SOUNDS_MP	= 128	// The sound array size is set this large but we'll only use gpGlobals->maxPlayers+32 entries in mp.
};

enum
{
	SOUND_NONE				= 0,
	SOUND_COMBAT			= 0x00000001,
	SOUND_WORLD				= 0x00000002,
	SOUND_PLAYER			= 0x00000004,
	SOUND_DANGER			= 0x00000008,
	SOUND_BULLET_IMPACT		= 0x00000010,
	SOUND_CARCASS			= 0x00000020,
	SOUND_MEAT				= 0x00000040,
	SOUND_GARBAGE			= 0x00000080,
	SOUND_THUMPER			= 0x00000100, // keeps certain creatures at bay
	SOUND_BUGBAIT			= 0x00000200, // gets the antlion's attention
	SOUND_PHYSICS_DANGER	= 0x00000400,
	SOUND_DANGER_SNIPERONLY	= 0x00000800, // only scares the sniper NPC.
	SOUND_MOVE_AWAY			= 0x00001000,
	SOUND_PLAYER_VEHICLE	= 0x00002000,
	SOUND_READINESS_LOW		= 0x00004000, // Changes listener's readiness (Player Companion only)
	SOUND_READINESS_MEDIUM	= 0x00008000,
	SOUND_READINESS_HIGH	= 0x00010000,

	// Contexts begin here.
	SOUND_CONTEXT_FROM_SNIPER		= 0x00100000, // additional context for SOUND_DANGER
	SOUND_CONTEXT_GUNFIRE			= 0x00200000, // Added to SOUND_COMBAT
	SOUND_CONTEXT_MORTAR			= 0x00400000, // Explosion going to happen here.
	SOUND_CONTEXT_COMBINE_ONLY		= 0x00800000, // Only combine can hear sounds marked this way
	SOUND_CONTEXT_REACT_TO_SOURCE	= 0x01000000, // React to sound source's origin, not sound's location
	SOUND_CONTEXT_EXPLOSION			= 0x02000000, // Context added to SOUND_COMBAT, usually.
	SOUND_CONTEXT_EXCLUDE_COMBINE	= 0x04000000, // Combine do NOT hear this
	SOUND_CONTEXT_DANGER_APPROACH   = 0x08000000, // Treat as a normal danger sound if you see the source, otherwise turn to face source.
	SOUND_CONTEXT_ALLIES_ONLY		= 0x10000000, // Only player allies can hear this sound
	SOUND_CONTEXT_PLAYER_VEHICLE	= 0x20000000, // HACK: need this because we're not treating the SOUND_xxx values as true bit values! See switch in OnListened.
	SOUND_CONTEXT_FROM_FIRE			= 0x40000000,	// A fire is nearby
	SOUND_CONTEXT_FOLLOW_OWNER		= 0x80000000,	// The sound origin is at the owner

	ALL_CONTEXTS			= 0xFFF00000,

	ALL_SCENTS				= SOUND_CARCASS | SOUND_MEAT | SOUND_GARBAGE,

	ALL_SOUNDS				= 0x000FFFFF & ~ALL_SCENTS,

};

// Make as many of these as you want. 
enum
{
	SOUNDENT_CHANNEL_UNSPECIFIED = 0,
	SOUNDENT_CHANNEL_REPEATING,
	SOUNDENT_CHANNEL_REPEATED_DANGER,	// for things that make danger sounds frequently.
	SOUNDENT_CHANNEL_REPEATED_PHYSICS_DANGER,
	SOUNDENT_CHANNEL_WEAPON,
	SOUNDENT_CHANNEL_INJURY,
	SOUNDENT_CHANNEL_BULLET_IMPACT,
	SOUNDENT_CHANNEL_NPC_FOOTSTEP,
	SOUNDENT_CHANNEL_SPOOKY_NOISE,		// made by zombies in darkness
	SOUNDENT_CHANNEL_ZOMBINE_GRENADE,
};

enum
{
	SOUNDLIST_EMPTY = -1
};

inline constexpr auto SOUNDENT_VOLUME_MACHINEGUN = 1500.0;

inline constexpr auto SOUNDENT_VOLUME_SHOTGUN = 1500.0;

inline constexpr auto SOUNDENT_VOLUME_PISTOL = 1500.0;

inline constexpr auto SOUNDENT_VOLUME_EMPTY = 500.0; // volume of the "CLICK" when you have no bullets

enum
{
	SOUND_PRIORITY_VERY_LOW = -2,
	SOUND_PRIORITY_LOW,
	SOUND_PRIORITY_NORMAL = 0,
	SOUND_PRIORITY_HIGH,
	SOUND_PRIORITY_VERY_HIGH,
	SOUND_PRIORITY_HIGHEST,
};

//-----------------------------------------------------------------------------
// Purpose: Multi damage. Used to collect multiple damages in the same frame (i.e. shotgun pellets)
//-----------------------------------------------------------------------------
class CMultiDamage : public CTakeDamageInfo
{
	DECLARE_CLASS( CMultiDamage, CTakeDamageInfo );
public:
	CMultiDamage();

	bool			IsClear( void ) { return (m_hTarget == nullptr); }
	CBaseEntity		*GetTarget() const;
	void			SetTarget( CBaseEntity *pTarget );

	void			Init( CBaseEntity *pTarget, CBaseEntity *pInflictor, CBaseEntity *pAttacker, CBaseEntity *pWeapon, const Vector &damageForce, const Vector &damagePosition, const Vector &reportedPosition, float flDamage, int bitsDamageType, int iKillType, int iObjectsPenetrated );

protected:
	EHANDLE			m_hTarget;

	DECLARE_SIMPLE_DATADESC();
};

extern CMultiDamage g_MultiDamage;

// Multidamage accessors
void ClearMultiDamage( void );

void ApplyMultiDamage( void );

void AddMultiDamage( const CTakeDamageInfo &info, CBaseEntity *pEntity );

//-----------------------------------------------------------------------------
// Purpose: Utility functions for physics damage force calculation 
//-----------------------------------------------------------------------------
float ImpulseScale( float flTargetMass, float flDesiredSpeed );

void CalculateExplosiveDamageForce( CTakeDamageInfo *info, const Vector &vecDir, const Vector &vecForceOrigin, float flScale = 1.0 );

void CalculateBulletDamageForce( CTakeDamageInfo *info, int iBulletType, const Vector &vecBulletDir, const Vector &vecForceOrigin, float flScale = 1.0 );

void CalculateMeleeDamageForce( CTakeDamageInfo *info, const Vector &vecMeleeDir, const Vector &vecForceOrigin, float flScale = 1.0 );

void GuessDamageForce( CTakeDamageInfo *info, const Vector &vecForceDir, const Vector &vecForceOrigin, float flScale = 1.0 );

// -------------------------------------------------------------------------------------------------- //
// Inlines.
// -------------------------------------------------------------------------------------------------- //


//-----------------------------------------------------------------------------
// Particle attachment methods
//-----------------------------------------------------------------------------
enum ParticleAttachment_t
{
	PATTACH_ABSORIGIN = 0,			// Create at absorigin, but don't follow
	PATTACH_ABSORIGIN_FOLLOW,		// Create at absorigin, and update to follow the entity
	PATTACH_CUSTOMORIGIN,			// Create at a custom origin, but don't follow
	PATTACH_CUSTOMORIGIN_FOLLOW,	// Create at a custom origin, follow relative position to specified entity
	PATTACH_POINT,					// Create on attachment point, but don't follow
	PATTACH_POINT_FOLLOW,			// Create on attachment point, and update to follow the entity
	PATTACH_EYES_FOLLOW,			// Create on eyes of the attached entity, and update to follow the entity
	PATTACH_OVERHEAD_FOLLOW,		// Create at the top of the entity's bbox
	PATTACH_WORLDORIGIN,			// Used for control points that don't attach to an entity
	PATTACH_ROOTBONE_FOLLOW,		// Create at the root bone of the entity, and update to follow

	MAX_PATTACH_TYPES,
};

extern int GetAttachTypeFromString( const char *pszString );

inline constexpr auto PARTICLE_DISPATCH_FROM_ENTITY = (1<<0);

inline constexpr auto PARTICLE_DISPATCH_RESET_PARTICLES = (1<<1);

inline constexpr auto PARTICLE_DISPATCH_ALLOW_DORMANT = (1<<2);

//-----------------------------------------------------------------------------
// Particle parsing methods
//-----------------------------------------------------------------------------
// Parse the particle manifest file & register the effects within it
// Only needs to be called once per game, unless tools change particle definitions
void ParseParticleEffects( bool bLoadSheets );

// Precaches standard particle systems (only necessary on server)
// Should be called once per level
void PrecacheStandardParticleSystems( );

//-----------------------------------------------------------------------------
// Particle spawning methods
//-----------------------------------------------------------------------------
void DispatchParticleEffect( const char *pszParticleName, ParticleAttachment_t iAttachType, CBaseEntity *pEntity, const char *pszAttachmentName, bool bResetAllParticlesOnEntity = false, int nSplitScreenPlayerSlot = -1, IRecipientFilter *filter = nullptr );

void DispatchParticleEffect( const char *pszParticleName, ParticleAttachment_t iAttachType, CBaseEntity *pEntity = nullptr, int iAttachmentPoint = -1, bool bResetAllParticlesOnEntity = false, int nSplitScreenPlayerSlot = -1, IRecipientFilter *filter = nullptr, bool bAllowDormantSpawn = false );

void DispatchParticleEffect( const char *pszParticleName, Vector vecOrigin, QAngle vecAngles, CBaseEntity *pEntity = nullptr, int nSplitScreenPlayerSlot = -1, IRecipientFilter *filter = nullptr );

void DispatchParticleEffect( const char *pszParticleName, const Vector &vecOrigin, const QAngle &vecAngles, ParticleAttachment_t iAttachType, CBaseEntity *pEntity = nullptr, int nSplitScreenPlayerSlot = -1 );

void DispatchParticleEffect( const char *pszParticleName, Vector vecOrigin, Vector vecStart, QAngle vecAngles, CBaseEntity *pEntity = nullptr, int nSplitScreenPlayerSlot = -1, IRecipientFilter *filter = nullptr );

void DispatchParticleEffect( int iEffectIndex, Vector vecOrigin, Vector vecStart, QAngle vecAngles, CBaseEntity *pEntity = nullptr, int nSplitScreenPlayerSlot = -1, IRecipientFilter *filter = nullptr );

void DispatchParticleEffectLink( const char *pszParticleName, ParticleAttachment_t iAttachType, CBaseEntity *pEntity = nullptr, CBaseEntity *pOtherEntity = nullptr, int iAttachmentPoint = -1, bool bResetAllParticlesOnEntity = false, int nSplitScreenPlayerSlot = -1 );

void DispatchParticleEffect( int iEffectIndex, const Vector &vecOrigin, const QAngle &vecAngles, ParticleAttachment_t iAttachType, CBaseEntity *pEntity = nullptr, int nSplitScreenPlayerSlot = -1 );

void StopParticleEffects( CBaseEntity *pEntity );

void StopParticleEffect( CBaseEntity *pEntity, const char *pszParticleName );




inline constexpr const char *PARTICLESMOKEGRENADE_ENTITYNAME = "env_particlesmokegrenade";

inline constexpr auto MIN_SMOKE_TINT = 0.5f;

inline constexpr auto MAX_SMOKE_TINT = 0.6f;

class CEntityGroundContact
{
public:
	int					entindex;
	float				minheight;
	float				maxheight;
};

void ReadUsercmd( bf_read *buf, CUserCmd *move, CUserCmd *from );

void WriteUsercmd( bf_write *buf, const CUserCmd *to, const CUserCmd *from );

//-----------------------------------------------------------------------------

//-----------------------------------------------------------------------------
// Purpose: Interface for registering and dispatching usermessages
// Shred code creates same ordered list on client/server
//-----------------------------------------------------------------------------
class CUserMessages
{
public:

	CUserMessages();
	~CUserMessages();

	bool DispatchUserMessage( int msg_type, int32 nPassthroughFlags, int size, const void *msg );
	void BindMessage( IUserMessageBinder *pMessageBinder );
	bool UnbindMessage( IUserMessageBinder *pMessageBinder );

private:
	typedef std::vector< IUserMessageBinder * > UserMessageBinderVec_t;
	typedef std::map< int, std::inplace_vector< UserMessageBinderVec_t, MAX_SPLITSCREEN_PLAYERS > > UserMessageHandlerMap_t;
	UserMessageHandlerMap_t m_UserMessageBinderMap;
};

extern CUserMessages *UserMessages();

// The server never binds user messages; shared code only declares binders.
class CUserMessageBinder
{
public:
	void Unbind() {}
	bool IsBound() const { return false; }
};

typedef ResponseRules::ResponseParams	AI_ResponseParams ;

// Purpose: Holds defintion for game ammo types


struct Ammo_t 
{
	char 				*pName;
	int					nDamageType;
	int					eTracerType;
	int					nMinSplashSize;
	int					nMaxSplashSize;

	int					nFlags;

	// Values for player/NPC damage and carrying capability
	// If the integers are set, they override the CVars
	int					pPlrDmg;					// CVar for player damage amount
	int					pNPCDmg;					// CVar for NPC damage amount
	int					pMaxCarry;					// CVar for maximum number can carry
	int					pPhysicsForceImpulse;		// CVar for the physics impulse
	const ConVar*		pPlrDmgCVar;				// CVar for player damage amount
	const ConVar*		pNPCDmgCVar;				// CVar for NPC damage amount
	const ConVar*		pMaxCarryCVar;				// CVar for maximum number can carry
	const ConVar*		pPhysicsForceImpulseCVar;	// CVar for maximum number can carry
};

// Used to tell AmmoDef to use the cvars, not the integers
inline constexpr auto USE_CVAR = -1;

// Ammo is infinite
inline constexpr auto INFINITE_AMMO = -2;

enum AmmoTracer_t
{
	TRACER_NONE,
	TRACER_LINE,
	TRACER_RAIL,
	TRACER_BEAM,
	TRACER_LINE_AND_WHIZ,
};

enum AmmoFlags_t
{
	AMMO_FORCE_DROP_IF_CARRIED = 0x1,
	AMMO_INTERPRET_PLRDAMAGE_AS_DAMAGE_TO_PLAYER = 0x2,
};

//=============================================================================
//	>> CAmmoDef
//=============================================================================
class CAmmoDef
{

public:
	int					m_nAmmoIndex;

	Ammo_t				m_AmmoType[MAX_AMMO_TYPES];

	Ammo_t				*GetAmmoOfIndex(int nAmmoIndex);
	int					Index(const char *psz);
	int					PlrDamage(int nAmmoIndex);
	int					NPCDamage(int nAmmoIndex);
	int					MaxCarry(int nAmmoIndex, const CBaseCombatCharacter *owner);
	bool				CanCarryInfiniteAmmo(int nAmmoIndex);
	int					DamageType(int nAmmoIndex);
	int					TracerType(int nAmmoIndex);
	float				DamageForce(int nAmmoIndex);
	int					MinSplashSize(int nAmmoIndex);
	int					MaxSplashSize(int nAmmoIndex);
	int					Flags(int nAmmoIndex);

	void				AddAmmoType(char const* name, int damageType, int tracerType, int plr_dmg, int npc_dmg, int carry, int impulse, int nFlags, int minSplashSize = 4, int maxSplashSize = 8 );
	void				AddAmmoType(char const* name, int damageType, int tracerType, char const* plr_cvar, char const* npc_var, char const* carry_cvar, char const* impulse_cvar, int nFlags, int minSplashSize = 4, int maxSplashSize = 8 );
	int					NumAmmoTypes() { return m_nAmmoIndex; }

	CAmmoDef(void);
	~CAmmoDef( void ); // the ammo def is a static CCSAmmoDef (cs_gamerules.cpp), never deleted through this

private:
	bool				AddAmmoType(char const* name, int damageType, int tracerType, int nFlags, int minSplashSize, int maxSplashSize );
};

// Get the global ammodef object. This is usually implemented in each mod's game rules file somewhere,
// so the mod can setup custom ammo types.
CAmmoDef* GetAmmoDef();





extern ConVar hl2_episodic;

// Simple shared header file for common base entities

// How many bits are used to transmit parent attachment indices?

// Maximum number of vphysics objects per entity
inline constexpr auto VPHYSICS_MAX_OBJECT_LIST_COUNT = 1024;

inline constexpr auto DEFAULT_LOOK_AT_USE_ANGLE = 0.8f;

// Shared EntityMessage between game and client .dlls
inline constexpr auto BASEENTITY_MSG_REMOVE_DECALS = 1;

inline bool IsPushableMoveType( int nMoveType )
{
	if ( nMoveType == MOVETYPE_PUSH || nMoveType == MOVETYPE_NONE || 
		nMoveType == MOVETYPE_VPHYSICS || nMoveType == MOVETYPE_NOCLIP )
		return false;
	return true;
}

extern float k_flMaxEntityPosCoord;

extern float k_flMaxEntityEulerAngle;

extern float k_flMaxEntitySpeed;

extern float k_flMaxEntitySpinRate;

inline bool IsEntityCoordinateReasonable( const vec_t c )
{
	float r = k_flMaxEntityPosCoord;
	return c > -r && c < r;
}

inline bool IsEntityPositionReasonable( const Vector &v )
{
	float r = k_flMaxEntityPosCoord;
	return
		v.x > -r && v.x < r &&
		v.y > -r && v.y < r &&
		v.z > -r && v.z < r;
}

// Returns:
//   -1 - velocity is really, REALLY bad and probably should be rejected.
//   0  - velocity was suspicious and clamped.
//   1  - velocity was OK and not modified
extern int CheckEntityVelocity( Vector &v );

inline bool IsEntityQAngleReasonable( const QAngle &q )
{
	float r = k_flMaxEntityEulerAngle;
	return
		q.x > -r && q.x < r &&
		q.y > -r && q.y < r &&
		q.z > -r && q.z < r;
}

// Angular velocity in exponential map form
inline bool IsEntityAngularVelocityReasonable( const Vector &q )
{
	float r = k_flMaxEntitySpinRate;
	return
		q.x > -r && q.x < r &&
		q.y > -r && q.y < r &&
		q.z > -r && q.z < r;
}

// Angular velocity of each Euler angle.
inline bool IsEntityQAngleVelReasonable( const QAngle &q )
{
	float r = k_flMaxEntitySpinRate;
	return
		q.x > -r && q.x < r &&
		q.y > -r && q.y < r &&
		q.z > -r && q.z < r;
}

// Should we emit physics spew into the log or not?
extern bool CheckEmitReasonablePhysicsSpew();





//-----------------------------------------------------------------------------
// Forward declarations
//-----------------------------------------------------------------------------

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CBaseEntity *CreateInfoCameraLink( CBaseEntity *pTarget, CPointCamera *pCamera );

//-----------------------------------------------------------------------------
// Sets up visibility 
//-----------------------------------------------------------------------------
void PointCameraSetupVisibility( CBaseEntity *pPlayer, int area, unsigned char *pvs, int pvssize );










// List of the last 5 lines of speech from NPCs for bug reports
inline constexpr auto SPEECH_LIST_MAX_SOUNDS = 5;






// Purpose: Holds defintion for game ammo types

struct CSAmmoCost
{
	int	buySize;
	int	cost;
};

//=============================================================================
//	>> CCSAmmoDef
//=============================================================================
class CCSAmmoDef : public CAmmoDef
{

public:

	void AddAmmoCost( char const* name, int cost, int buySize );

	CCSAmmoDef(void);
	~CCSAmmoDef( void );

	int GetBuySize( int nAmmoIndex ) const;
	int GetCost( int nAmmoIndex ) const;

private:
	CSAmmoCost	m_csAmmo[MAX_AMMO_TYPES];
};

// Get the global ammodef object. This is usually implemented in each mod's game rules file somewhere,
// so the mod can setup custom ammo types.
CCSAmmoDef* GetCSAmmoDef();

inline constexpr auto GGLIST_PISTOLS_TOTAL = 9;

inline constexpr auto GGLIST_PISTOLS_START = 0;

inline constexpr auto GGLIST_PISTOLS_LAST = (GGLIST_PISTOLS_START+GGLIST_PISTOLS_TOTAL-1);

namespace DT_CSGameRules { extern SendTable g_SendTable; }

// This runs on both the client and the server.
// On the server, it dispatches a TE_PlantBomb to visible clients.
// On the client, it plays the planting animation.
enum PlantBombOption_t
{
	PLANTBOMB_PLANT, // play the planting animation
	PLANTBOMB_ABORT, // abort the planting animation
	// NOTE: If you add additional items to this enum then m_option in CTEPlantBomb will need to have its SendPropInt setting changed to have more than one bit.
};

void FX_PlantBomb( int iPlayer, const Vector &vOrigin, PlantBombOption_t option );











