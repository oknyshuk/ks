// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2009 Valve Corporation
// Copyright (c) Valve Corporation

// The entity core: CBaseEntity and the classes its member signatures reach, which reach it back.

module;
#include <stdarg.h>
#include "basehandle.h"
#include "string_t.h"
#include "bspfile.h"
#include "mathlib/femodeldesc.h"
#include "filesystem.h"
#include "tier2/tier2_logging.h"
#include "declare_class.h"
#include "../../baseentity.h"
#include "edict.h"
#include "entity_mixins.h"
#include "server_class.h"
#include "activitylist.h"
#include "datamap.h"
#include "dt_recv.h"
#include "dt_send.h"
#include "eiface.h"
#include "ichoreoeventcallback.h"
#include "iclientunknown.h"
#include "networkvar.h"
#include "reflect_annotations.h"
#include "model_types.h"
#include "vphysics_interface.h"
#include "ai_activity.h"
#include "predictable_entity.h"
#include "choreoactor.h"
#include "choreochannel.h"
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
#include "cs_bot_manager.h"
#include "ivoiceserver.h"
#include "proto_types.h"
#include "vscript/ivscript.h"
#include "../../ai_criteria.h"
#include "cs_simple_hostage.h"
#include "../../predictable_entity.h"
#include "../../vscript_game.h"
#include "enginecallback.h"
#include "irecipientfilter.h"
#include "shake.h"
#include "util.h"
#include "vscript_game.h"
#include "ai_debug_shared.h"
#include "responserules/response_types.h"
#include "scenefilecache/ISceneFileCache.h"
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

module ks.server:entity_core;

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
import ks.game.iplayeranimstate;
import ks.math.vector2d;
import ks.tier1.byte_reader;
import ks.tier1.byte_writer;
import ks.tier1.kvpacker;
import ks.tier1.timeutils;
import ks.tier1.uniqueid;
import ks.game.igamemovement;
import ks.game.postprocess_shared;
import ks.tier1.datamanager;
import ks.tier1.map_ops;
import ks.tier1.envelope;
import ks.core.tslist;
import ks.core.logging;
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
import ks.game.in_buttons;
import ks.game.rumble_shared;
import ks.math.transform;
import ks.game.gamemovement;
import ks.core.cmdline;
import ks.core.time;
import ks.tier1.iconvar;
import ks.tier1.intern_pool;
import :core_types;

using namespace ::ks::reflect;

// The classes of this partition name each other through pointers and references.
class ActiveGrenade;
class AttackState;
class BotChatterInterface;
class BotMeme;
class BotPhrase;
class BotPhraseManager;
class BotState;
class BotStatement;
class BuyState;
class CAI_Concept;
class CAI_ExpresserSink;
class CAI_TimedSemaphore;
class CAnimationLayer;
class CAutoGameSystem;
class CAutoGameSystemPerFrame;
class CBaseAnimating;
class CBaseAnimatingOverlay;
class CBaseCombatCharacter;
class CBaseCombatWeapon;
class CBaseDoor;
class CBaseEntity;
class CBaseEntityOutput;
class CBaseFilter;
class CBaseFlex;
class CBaseGameSystem;
class CBaseGameSystemPerFrame;
class CBaseGrenade;
class CBaseIssue;
class CBaseMultiplayerPlayer;
class CBasePlayer;
class CBaseProp;
class CBasePropDoor;
class CBaseToggle;
class CBaseTrigger;
class CBaseViewModel;
class CBaseWeaponWorldModel;
class CBoneFollower;
class CBoneFollowerManager;
class CBoneMergeCache;
class CBotManager;
class CBreakableProp;
class CCSBot;
class CCSBotManager;
class CCSFunFactMgr;
class CCSGOPlayerAnimState;
class CCSGameRules;
class CCSNavPath;
class CCSPlayer;
class CCSPlayerStateInfo;
class CCleanupDefaultRelationShips;
class CCollisionEvent;
class CCollisionProperty;
class CColorCorrection;
class CConfigurationForHighPriorityUseEntity_t;
class CCopyRecipientFilter;
class CDamageRecord;
class CDefaultPlayerPickupVPhysics;
class CDisablePredictionFiltering;
class CDynamicProp;
class CFlexCycler;
class CFogController;
class CGameCoopMissionManager;
class CGameRules;
class CGameRulesProxy;
class CGlobalEntityList;
class CHintMessage;
class CHintMessageQueue;
class CHintMessageTimers;
class CHintSystem;
class CHostage;
class CHostageExpresserShim;
class CImprovLocomotor;
class CInstancedSceneEntity;
class CIronSightController;
class CItem;
class CLogicPlayerProxy;
class CLogicalEntity;
class CMultiplayRules;
class CMultiplayer_Expresser;
class CNavArea;
class CNavAreaCriticalData;
class CNavLadder;
class CNavMesh;
class CNavNode;
class CNavPathFollower;
class COutputEvent;
class CPlayerLocalData;
class CPlayerMove;
class CPlayerState;
class CPointEntity;
class CPostProcessController;
class CPushAwayEnumerator;
class CRecipientFilter;
class CResponseQueue;
class CRuleEntity;
class CRulePointEntity;
class CSGameState;
class CSceneEntity;
class CSceneEventInfo;
class CSceneListManager;
class CSceneManager;
class CSequenceTransitioner;
class CServerNetworkProperty;
class CServerOnlyEntity;
class CServerOnlyPointEntity;
class CSkyCamera;
class CSoundPatch;
class CStuckMonitor;
class CTakeDamageInfo;
class CTeam;
class CTeamSpawnPoint;
class CTeamplayRules;
class CTonemapTrigger;
class CVoteController;
class CWeaponCSBase;
class CWorld;
class CountdownTimer;
class DefuseBombState;
class EntityFindFilterRef;
class EscapeFromBombState;
class EscapeFromFlamesState;
class FetchBombState;
class FollowState;
class HideState;
class HidingSpot;
class HuntState;
class ICSPlayerAnimStateHelpers;
class IGameSystem;
class IGameSystemPerFrame;
class IHasOwner;
class INavAvoidanceObstacle;
class IPlayerPickupVPhysics;
class IPositionWatcher;
class IPredictionSystem;
class CTempEntsSystem;
class IdleState;
class IntervalTimer;
class InvestigateNoiseState;
class MoveToState;
class OpenDoorState;
class PickupHostageState;
class PlantBombState;
class SpawnPoint;
class SpawnPointCoopEnemy;
class UseEntityState;
class variant_t;
struct EntityListener_t;
struct Extent;
struct FireBulletsInfo_t;
struct NavConnect;
struct Relationship_t;
struct SpotEncounter;
struct SpotOrder;
struct animevent_t;
struct animstate_pose_param_cache_t;
struct audioparams_t;
struct autoaim_params_t;
struct damageevent_t;
struct fluidevent_t;
struct fogparams_t;
struct fogplayerparams_t;
struct friction_t;
struct gamevcollisionevent_t;
struct groundlink_t;
struct inputdata_t;
struct penetrateevent_t;
struct physfollower_t;
struct sky3dparams_t;
struct thinkfunc_t;
struct touchevent_t;
struct touchlink_t;
struct triggerevent_t;
union NavLadderConnect;


// ==========================================================================================
// entity handles (former :entity_handle)
// ==========================================================================================


typedef CHandle<CBaseEntity> EHANDLE;

// ==========================================================================================
// shared definitions (former :shared_defs)
// ==========================================================================================

struct FireBulletsInfo_t
{
	FireBulletsInfo_t()
	{
		m_iShots = 1;
		m_vecSpread.Init( 0, 0, 0 );
		m_flDistance = 8192;
		m_iTracerFreq = 4;
		m_flDamage = 0.0f;
		m_flPlayerDamage = 0.0f;
		m_pAttacker = nullptr;
		m_nFlags = 0;
		m_pAdditionalIgnoreEnt = nullptr;
		m_flDamageForceScale = 1.0f;

		m_bPrimaryAttack = true;
	}

	FireBulletsInfo_t( int nShots, const Vector &vecSrc, const Vector &vecDir, const Vector &vecSpread, float flDistance, int nAmmoType, bool bPrimaryAttack = true )
	{
		m_iShots = nShots;
		m_vecSrc = vecSrc;
		m_vecDirShooting = vecDir;
		m_vecSpread = vecSpread;
		m_flDistance = flDistance;
		m_iAmmoType = nAmmoType;
		m_iTracerFreq = 4;
		m_flDamage = 0;
		m_flPlayerDamage = 0;
		m_pAttacker = nullptr;
		m_nFlags = 0;
		m_pAdditionalIgnoreEnt = nullptr;
		m_flDamageForceScale = 1.0f;
		m_bPrimaryAttack = bPrimaryAttack;
	}

	int m_iShots;
	Vector m_vecSrc;
	Vector m_vecDirShooting;
	Vector m_vecSpread;
	float m_flDistance;
	int m_iAmmoType;
	int m_iTracerFreq;
	float m_flDamage;
	float m_flPlayerDamage;	// Damage to be used instead of m_flDamage if we hit a player
	int m_nFlags;			// See FireBulletsFlags_t
	float m_flDamageForceScale;
	CBaseEntity *m_pAttacker;
	CBaseEntity *m_pAdditionalIgnoreEnt;
	bool m_bPrimaryAttack;
};


//-----------------------------------------------------------------------------
// Purpose: Allows an entity to access its owner regardless of entity type
//-----------------------------------------------------------------------------
class IHasOwner
{
public:
	CBaseEntity * GetOwnerViaInterface( void );
	CBaseEntity			*GetOwnerViaInterface_Impl( void ) = delete;

public:
	// The implementing entity class (the closed set over the entity classes deriving from this,
	// entity_kinds.cppm), set when the entity is made.
	std::uint16_t m_mixinKind = 0;
};

// Only care about this stuff in game/client .dlls

class CPlayerState : public CEmbeddedNetworkVar
{
public:
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	CPlayerState();
	~CPlayerState();
private:
	[[= ks::reflect::NetTable{ .name = "DT_PlayerState", .base = false } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS_NOBASE( CPlayerState );

	// true if the player is dead
	[[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]]
	                             [[= ks::reflect::Net{ .bits = 1, .flags = SPROP_UNSIGNED } ]] ks::net::var< bool > deadflag{ this };
	// Viewing angle (player only)
	QAngle		v_angle;

// The client .dll only cares about deadflag
//  the game and engine .dlls need to worry about the rest of this data
	// Player's network name
	string_t	netname;
	// 0:nothing, 1:force view angles, 2:add avelocity
	int			fixangle;
	// delta angle for fixangle == FIXANGLE_RELATIVE
	QAngle		anglechange;
	// flag to single the HLTV/Replay fake client, not transmitted
	bool		hltv;
	bool		replay;
	int			frags;
	int			assists;
	int			deaths;
	int			score;

// NOTE:  Only care about this stuff in game/client dlls
// Put at end in case it has any effect on size of structure
	DECLARE_SIMPLE_DATADESC();

};

struct autoaim_params_t
{
	autoaim_params_t();

	Vector		m_vecAutoAimDir;		// Output: The direction autoaim wishes to point.
	Vector		m_vecAutoAimPoint;		// Output: The point (world space) that autoaim is aiming at.
	EHANDLE		m_hAutoAimEntity;		// Output: The entity that autoaim is aiming at.
	float		m_fScale;				// Input:
	float		m_fMaxDist;				// Input:
	float		m_fMaxDeflection;		// Input:
	bool		m_bOnTargetQueryOnly;	// Input: Don't do expensive assistance, just resolve m_bOnTargetNatural
	bool		m_bAutoAimAssisting;	// Output: If this is true, autoaim is aiming at the target.
	bool		m_bOnTargetNatural;		// Output: If true, the player is on target without assistance.
};

// These structs are contained in each player's local data and shared by the client & server

struct fogparams_t : public CEmbeddedNetworkVar
{
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	fogparams_t();
	~fogparams_t();
	DECLARE_CLASS_NOBASE( fogparams_t );

	DECLARE_SIMPLE_DATADESC();

	bool operator !=( const fogparams_t& other ) const;

	ks::net::vec< Vector > dirPrimary{ this };
	ks::net::color<> colorPrimary{ this };
	ks::net::color<> colorSecondary{ this };
	ks::net::color<> colorPrimaryLerpTo{ this };
	ks::net::color<> colorSecondaryLerpTo{ this };
	ks::net::var< float > start{ this };
	ks::net::var< float > end{ this };
	ks::net::var< float > farz{ this };
	ks::net::var< float > maxdensity{ this };

	ks::net::var< float > startLerpTo{ this };
	ks::net::var< float > endLerpTo{ this };
	ks::net::var< float > maxdensityLerpTo{ this };
	ks::net::var< float > lerptime{ this };
	ks::net::var< float > duration{ this };
	ks::net::var< bool > enable{ this };
	ks::net::var< bool > blend{ this };

	ks::net::var< float > ZoomFogScale{ this };

	ks::net::var< float > HDRColorScale{ this };
};

// Crappy. Needs to be here because it wants to use


struct fogplayerparams_t : public CEmbeddedNetworkVar
{
	DECLARE_CLASS_NOBASE( fogplayerparams_t );

	~fogplayerparams_t();	// out of line (playerlocaldata.cpp), see ~CBaseAnimatingOverlay

	DECLARE_SIMPLE_DATADESC();

	ks::net::handle< CFogController > m_hCtrl{ this };
	float					m_flTransitionTime;

	color32					m_OldColor;
	float					m_flOldStart;
	float					m_flOldEnd;
	float					m_flOldMaxDensity;
	float					m_flOldHDRColorScale;
	float					m_flOldFarZ;

	color32					m_NewColor;
	float					m_flNewStart;
	float					m_flNewEnd;
	float					m_flNewMaxDensity;
	float					m_flNewHDRColorScale;
	float					m_flNewFarZ;

	float					m_flZoomFogScale;

	fogplayerparams_t()
	{
		m_flTransitionTime = -1.0f;
		m_OldColor.r = m_OldColor.g = m_OldColor.g = m_OldColor.a = 0.0f;
		m_flOldStart = 0.0f;
		m_flOldEnd = 0.0f;
		m_flOldMaxDensity = 1.0f;
		m_flOldHDRColorScale = 1.0f;
		m_flOldFarZ = 0;
		m_NewColor.r = m_NewColor.g = m_NewColor.g = m_NewColor.a = 0.0f;
		m_flNewStart = 0.0f;
		m_flNewEnd = 0.0f;
		m_flNewMaxDensity = 1.0f;
		m_flNewHDRColorScale = 1.0f;
		m_flNewFarZ = 0;
		m_flZoomFogScale = 1.0f;
	}
};

struct sky3dparams_t : public CEmbeddedNetworkVar
{
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	sky3dparams_t();
	~sky3dparams_t();
	DECLARE_CLASS_NOBASE( sky3dparams_t );

	DECLARE_SIMPLE_DATADESC();

	// 3d skybox camera data
	ks::net::var< int > scale{ this };
	ks::net::vec< Vector > origin{ this };
	ks::net::var< int > area{ this };

	// 3d skybox fog data
	ks::net::embedded< fogparams_t > fog{ this };
};

struct audioparams_t : public CEmbeddedNetworkVar
{
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	audioparams_t();
	~audioparams_t();
	DECLARE_CLASS_NOBASE( audioparams_t );

	DECLARE_SIMPLE_DATADESC();

	ks::net::array< Vector, NUM_AUDIO_LOCAL_SOUNDS > localSound{ this };
	ks::net::var< int > soundscapeIndex{ this };	// index of the current soundscape from soundscape.txt
	ks::net::var< int > localBits{ this };			// if bits 0,1,2,3 are set then position 0,1,2,3 are valid/used
	ks::net::var< int > entIndex{ this };		// the entity setting the soundscape
};

struct animevent_t
{
	// see mstudioevent_for_client_server_t comment below
	unsigned short	_event_highword;
	union
	{
		unsigned short	_event_lowword;
		unsigned short	event_newsystem;
	};

	const char		*options;
	float			cycle;
	float			eventtime;
	int				type;
	CBaseAnimating	*pSource;
	bool			m_bHandledByScript;

	// see mstudioevent_for_client_server_t comment below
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

class CTakeDamageInfo
{
public:
	DECLARE_CLASS_NOBASE( CTakeDamageInfo );

					CTakeDamageInfo();
					CTakeDamageInfo( CBaseEntity *pInflictor, CBaseEntity *pAttacker, float flDamage, int bitsDamageType, int iKillType = 0, int iObjectsPenetrated = 0 );
					CTakeDamageInfo( CBaseEntity *pInflictor, CBaseEntity *pAttacker, CBaseEntity *pWeapon, float flDamage, int bitsDamageType, int iKillType = 0, int iObjectsPenetrated = 0 );
					CTakeDamageInfo( CBaseEntity *pInflictor, CBaseEntity *pAttacker, const Vector &damageForce, const Vector &damagePosition, float flDamage, int bitsDamageType, int iKillType = 0, Vector *reportedPosition = nullptr, int iObjectsPenetrated = 0 );
					CTakeDamageInfo( CBaseEntity *pInflictor, CBaseEntity *pAttacker, CBaseEntity *pWeapon, const Vector &damageForce, const Vector &damagePosition, float flDamage, int bitsDamageType, int iKillType = 0, Vector *reportedPosition = nullptr, int iObjectsPenetrated = 0 );

	// Inflictor is the weapon or rocket (or player) that is dealing the damage.
	CBaseEntity*	GetInflictor() const;
	void			SetInflictor( CBaseEntity *pInflictor );

	// Weapon is the weapon that did the attack.
	// For hitscan weapons, it'll be the same as the inflictor. For projectile weapons, the projectile
	// is the inflictor, and this contains the weapon that created the projectile.
	CBaseEntity*	GetWeapon() const;
	void			SetWeapon( CBaseEntity *pWeapon );

	// Attacker is the character who originated the attack (like a player or an AI).
	CBaseEntity*	GetAttacker() const;
	void			SetAttacker( CBaseEntity *pAttacker );

	float			GetDamage() const;
	void			SetDamage( float flDamage );
	float			GetMaxDamage() const;
	void			SetMaxDamage( float flMaxDamage );
	void			ScaleDamage( float flScaleAmount );
	void			AddDamage( float flAddAmount );
	void			SubtractDamage( float flSubtractAmount );

	float			GetBaseDamage() const;
	bool			BaseDamageIsValid() const;

	Vector			GetDamageForce() const;
	void			SetDamageForce( const Vector &damageForce );
	void			ScaleDamageForce( float flScaleAmount );

	Vector			GetDamagePosition() const;
	void			SetDamagePosition( const Vector &damagePosition );

	Vector			GetReportedPosition() const;
	void			SetReportedPosition( const Vector &reportedPosition );

	int				GetDamageType() const;
	void			SetDamageType( int bitsDamageType );
	void			AddDamageType( int bitsDamageType );
	int				GetDamageCustom( void ) const;
	void			SetDamageCustom( int iDamageCustom );
	int				GetDamageStats( void ) const;
	void			SetDamageStats( int iDamageStats );

	int				GetAmmoType() const;
	void			SetAmmoType( int iAmmoType );
	const char *	GetAmmoName() const;

	float			GetRadius() const;
	void			SetRadius( float fRadius );

	int				GetObjectsPenetrated() const;	// Returns number of objects this damage has passed through
	void			SetObjectsPenetrated( int iObjectrPenetrated );

	int				GetDamagedOtherPlayers() const     { return m_iDamagedOtherPlayers; }
	void			SetDamagedOtherPlayers( int iVal ) { m_iDamagedOtherPlayers = iVal; }

	void			Set( CBaseEntity *pInflictor, CBaseEntity *pAttacker, float flDamage, int bitsDamageType, int iKillType = 0, int iObjectsPenetrated = 0);
	void			Set( CBaseEntity *pInflictor, CBaseEntity *pAttacker, CBaseEntity *pWeapon, float flDamage, int bitsDamageType, int iKillType = 0, int iObjectsPenetrated = 0 );
	void			Set( CBaseEntity *pInflictor, CBaseEntity *pAttacker, const Vector &damageForce, const Vector &damagePosition, float flDamage, int bitsDamageType, int iKillType = 0, Vector *reportedPosition = nullptr, int iObjectsPenetrated = 0 );
	void			Set( CBaseEntity *pInflictor, CBaseEntity *pAttacker, CBaseEntity *pWeapon, const Vector &damageForce, const Vector &damagePosition, float flDamage, int bitsDamageType, int iKillType = 0, Vector *reportedPosition = nullptr, int iObjectsPenetrated = 0 );

	void			AdjustPlayerDamageInflictedForSkillLevel();
	void			AdjustPlayerDamageTakenForSkillLevel();

	// Given a damage type (composed of the #defines above), fill out a string with the appropriate text.
	// For designer debug output.
	static void		DebugGetDamageTypeString(unsigned int DamageType, char *outbuf, int outbuflength );

//private:
	void			CopyDamageToBaseDamage();

	uint32			GetBulletID() const				{ return m_uiBulletID; }
	uint8			GetRecoilIndex() const			{ return m_uiRecoilIndex; }
	void			SetBulletID( uint32 bulletid, uint8 uiRecoilIndex );
protected:
	void			Init( CBaseEntity *pInflictor, CBaseEntity *pAttacker, CBaseEntity *pWeapon, const Vector &damageForce, const Vector &damagePosition, const Vector &reportedPosition, float flDamage, int bitsDamageType, int iKillType, int iObjectsPenetrated );

	Vector			m_vecDamageForce;
	Vector			m_vecDamagePosition;
	Vector			m_vecReportedPosition;	// Position players are told damage is coming from
	EHANDLE			m_hInflictor;
	EHANDLE			m_hAttacker;
	EHANDLE			m_hWeapon;
	float			m_flDamage;
	float			m_flMaxDamage;
	float			m_flBaseDamage;			// The damage amount before skill leve adjustments are made. Used to get uniform damage forces.
	int				m_bitsDamageType;
	int				m_iDamageCustom;
	int				m_iDamageStats;
	int				m_iAmmoType;			// AmmoType of the weapon used to cause this damage, if any
	float			m_flRadius;
	int				m_iDamagedOtherPlayers;
	int				m_iObjectsPenetrated;	// Number of objects penetrated
	uint32			m_uiBulletID;
	uint8			m_uiRecoilIndex;

	DECLARE_SIMPLE_DATADESC();
};

// ==========================================================================================
// reflection send tables (former :reflect_fields)
// ==========================================================================================

namespace ksr::net
{
// A SubTable<>'s Table argument is `auto`, so one annotation vocabulary serves both
// directions: the send side names &DT_X::g_SendTable and the receive side
// &DT_X::g_RecvTable. Each emitter therefore takes only the annotations whose pointer type is
// its own -- extracting the other side's does not merely give the wrong answer, it fails to
// compile.
consteval std::vector<std::meta::info> send_sub_tables( std::meta::info cls, bool at_head )
{
	std::vector<std::meta::info> out;
	for ( auto t : sub_tables( cls, at_head ) )
		if ( std::meta::remove_cv( std::meta::type_of( std::meta::template_arguments_of( t )[1] ) )
		     == ^^SendTable * )
			out.push_back( t );
	return out;
}

enum class PropKind
{
	Int, Float, Time, Vector, VectorXY, QAngles, Angle, ModelIndex, Bool, EHandle, String,
	StringT,
	Table,       // SendPropDataTable
	Array,       // SendPropArray3, which takes its element prop by value
	ArrayInner,  // InternalSendPropArray, whose element prop is a sibling in the table
	UtlVector,   // SendPropUtlVector, which also takes its element prop by value
	Exclude,     // SendPropExclude
};

// Everything a SendProp factory needs, as plain data. Tables are described at compile time; make_prop builds
// one engine prop per description at load time. SendProp has a virtual destructor, so it cannot be compile-time.
struct PropDesc
{
	const char *name  = nullptr;
	PropKind    kind  = PropKind::Int;
	int         offset = 0;        // networkvar flags OR'd into the high bits, as SENDINFO does
	int         size   = 0;
	int         bits   = -1;
	int         flags  = 0;
	float       low    = 0.f;
	float       high   = kHighDefault;
	int         elements = 1;
	int         stride   = 0;
	SendVarProxyFn proxy = nullptr;   // from a Proxy<F> annotation; null means the factory default
	int         priority = -1;        // -1 means SENDPROP_DEFAULT_PRIORITY

	// Table, named by a thunk: a base's m_pClassSendTable is read at load time, an embedded class's is
	// &table<T>(), and a SubTable<> annotation carries the pointer as a constant.
	SendTable *(*subtable)() = nullptr;
	// Null means the factory's own default, which also carries SPROP_PROXY_ALWAYS_YES; passing a
	// null proxy explicitly would override both, so the two cases cannot share one field.
	SendTableProxyFn tableProxy = nullptr;

	ArrayLengthSendProxyFn lenProxy = nullptr;   // ArrayInner
	WireVecOps              vec;                 // UtlVector
	int                     max      = 0;        // UtlVector: nMaxElements
	const char             *excludeProp = nullptr;  // Exclude: the prop being excluded

	// Array and UtlVector take their element prop by value: it is another descriptor at index `elem`, marked
	// `nested` so the table loop does not emit it as a prop of its own.
	int  elem   = -1;
	bool nested = false;
};

// The wrapper's own type, before unwrap(), carries the CNetworkVector/XYZ/XY_SeparateZ
// distinction that SendPropFloat refuses to be wrong about.
template <class W>
consteval int networkvar_flags()
{
	if constexpr ( requires { W::GetNetworkVarFlags(); } ) return W::GetNetworkVarFlags();
	else return 0;
}

consteval PropKind kind_of_tag( fieldtype_t tag, std::meta::info payload, std::meta::info where )
{
	switch ( tag )
	{
	case FIELD_FLOAT:            return PropKind::Float;
	case FIELD_TIME:             return PropKind::Time;
	case FIELD_BOOLEAN:          return PropKind::Bool;
	case FIELD_EHANDLE:          return PropKind::EHandle;
	case FIELD_STRING:           return PropKind::StringT;
	case FIELD_EMBEDDED:         return PropKind::Table;
	case FIELD_MODELINDEX:       return PropKind::ModelIndex;
	// color32 goes on the wire as a 32-bit int through a packing proxy.
	case FIELD_COLOR32:          return PropKind::Int;
	case FIELD_VECTOR:
	case FIELD_POSITION_VECTOR:  return payload == ^^QAngle ? PropKind::QAngles : PropKind::Vector;
	case FIELD_INTEGER:
	case FIELD_SHORT:
	case FIELD_CHARACTER:
	case FIELD_INTEGER64:
	case FIELD_TICK:             return PropKind::Int;
	default:
		throw std::meta::exception( "no send-prop kind for this field tag", where );
	}
}

consteval PropKind kind_of_member( std::meta::info m, const Net &n )
{
	const std::meta::info t = std::meta::type_of( m );
	// One element of an array member is a scalar prop of the element type, so everything below has
	// to reason about the element rather than the array.
	const std::meta::info te = n.elem >= 0 ? std::meta::remove_extent( unwrap( t ) ) : t;

	if ( is_string_member( t ) ) return PropKind::String;
	if ( is_array_member( t ) && n.elem < 0 ) return PropKind::Array;
	// One component of a Vector is a float, and one component of a QAngle is an angle -- which is
	// why this cannot be a blanket PropKind::Float: SENDINFO_VECTORELEM on a QAngle is written with
	// SendPropAngle, whose range and SPROP_ROUNDDOWN a float prop does not reproduce.
	if ( n.index >= 0 && n.enc == WireEnc::Auto )
		return unwrap( te ) == ^^QAngle ? PropKind::Angle : PropKind::Float;
	switch ( n.enc )
	{
	case WireEnc::Angle:      return PropKind::Angle;
	case WireEnc::ModelIndex: return PropKind::ModelIndex;
	case WireEnc::Vector:     return PropKind::Vector;
	case WireEnc::VectorXY:   return PropKind::VectorXY;
	case WireEnc::QAngles:    return PropKind::QAngles;
	// A float member can still be sent as an int: DT_AnimTimeMustBeFirst packs m_flAnimTime into 8
	// bits with SendPropInt. Which factory the wire wants is not a property of the C++ type.
	case WireEnc::Int:        return PropKind::Int;
	// And the reverse: CTimeline's int array m_nValueCounts is sent with SendPropFloat.
	case WireEnc::Float:      return PropKind::Float;
	default:             break;
	}
	const fieldtype_t tag = tag_of( m );
	// A bool with an explicit width is a SendPropInt, not a SendPropBool: SendPropBool hardcodes
	// one bit, and DT_Embers sends its flag in two.
	if ( tag == FIELD_BOOLEAN && n.bits != kBitsDefault && n.bits != 1 ) return PropKind::Int;
	return kind_of_tag( tag, unwrap( te ), m );
}

// The wire name: an override if given, else the identifier. Takes the Net explicitly so a From<>
// entry can name a member it does not own.
consteval const char *wire_name_of( std::meta::info m, const Net &n )
{
	if ( !n.wire.empty() ) return intern( n.wire );
	// SENDINFO_VECTORELEM stringifies to "m_angRotation[1]", so an indexed prop is named for its
	// component rather than for the member.
	if ( n.index >= 0 ) return indexed_wire_name( m, std::meta::identifier_of( m ), n.index );
	return intern( std::meta::identifier_of( m ) );
}

consteval PropKind element_kind_of( std::meta::info m )
{
	// The encoding overrides the element type as well as the member type: CTimeline sends its
	// int array m_nValueCounts through SendPropFloat, one element at a time.
	if ( get<Net>( m ).enc == WireEnc::Float ) return PropKind::Float;
	if ( get<Net>( m ).enc == WireEnc::Int )   return PropKind::Int;
	if ( get<Net>( m ).enc == WireEnc::String ) return PropKind::String;
	const std::meta::info elem = std::meta::remove_extent( unwrap( std::meta::type_of( m ) ) );
	return kind_of_tag( tag_of_type( elem ), elem, m );
}

// The value the legacy call site would have passed when the annotation says nothing. Float and
// vector call sites overwhelmingly pass 0; SendPropInt's own default is -1, which auto-sizes
// from sizeofVar; SendPropAngle's is 32. Any class where the guess is wrong fails the
// byte-compare, loudly.
consteval int default_bits( PropKind k )
{
	if ( k == PropKind::Int ) return -1;
	if ( k == PropKind::Angle ) return 32;
	return 0;
}

// One entry, from a member reflection plus the wire parameters that apply to it. The offset is
// passed in because a From<> entry's offset is relative to the sending class, not the declaring
// one, and only the caller knows which.
template <std::meta::info M>
consteval PropDesc desc_of( Net n, int offset, SendVarProxyFn proxy )
{
	const std::meta::info t = std::meta::type_of( M );

	PropDesc d;
	d.kind   = kind_of_member( M, n );
	d.name   = wire_name_of( M, n );
	d.offset = offset;
	d.bits   = n.bits == kBitsDefault ? default_bits( d.kind ) : n.bits;
	d.flags  = n.flags;
	d.low    = n.low;
	d.high   = n.high;
	d.proxy  = proxy;
	d.priority = n.priority;

	if ( d.kind == PropKind::Array || d.kind == PropKind::String )
	{
		d.elements = static_cast<int>( array_extent_of( t ) );
		d.stride   = static_cast<int>( array_element_size( t ) );
		d.size     = d.kind == PropKind::String ? d.elements : d.stride;
		// SENDINFO_ARRAY/_ARRAY3 do not OR in the networkvar flags the way SENDINFO does.
		if ( d.kind == PropKind::Array ) d.offset &= SENDPROP_OFFSET_MASK;
	}
	else
	{
		// An element prop is sized by the element, not by the whole array.
		d.size = static_cast<int>( n.elem >= 0 ? array_element_size( t ) : ks::reflect::wire_size_of( t ) );
		// A component prop is one lane of a Vector or QAngle, both of which are three of them.
		if ( n.index >= 0 )
			d.size = static_cast<int>( std::meta::size_of( unwrap( t ) ) ) / 3;
		// SENDINFO_STRUCTARRAYELEM takes the raw offset, unlike SENDINFO_STRUCTELEM.
		if ( n.elem >= 0 ) d.offset &= SENDPROP_OFFSET_MASK;
	}

	if ( d.kind == PropKind::EHandle && d.flags != 0 )
		throw std::meta::exception( "ehandle props cannot carry Net::flags; see header", M );

	return d;
}

// SENDINFO ORs the networkvar flags into the offset; SENDINFO_ARRAY and friends do not.
template <std::meta::info M>
consteval int offset_with_nv_flags( std::size_t off )
{
	using Wrapper = typename [: std::meta::type_of( M ) :];
	return static_cast<int>( off )
	     | ( networkvar_flags<Wrapper>() << SENDPROP_NETWORKVAR_FLAGS_SHIFT );
}

template <std::meta::info M>
consteval SendVarProxyFn proxy_of()
{
	if constexpr ( has_proxy( M, WireSide::Send ) ) return std::meta::extract<SendVarProxyFn>( proxy_arg_of( M, WireSide::Send ) );
	else return nullptr;
}

// One description to one engine prop. `all` resolves the element of an Array or a UtlVector,
// which is a descriptor in the same array rather than something owned.
SendProp make_prop( const PropDesc &d, std::span<const PropDesc> all );

// One Send/RecvPropArray2 pair. The element prop is a prop of the table itself; the array prop
// follows it. Template arguments again, for the P2564 reason above.
template <name_t ElemName, name_t ArrayName, int Count, int Stride, int Size,
          Net N, auto ElemFn, auto LenFn>
constexpr void push_bare_array( std::vector<PropDesc> &out )
{
	constexpr const char *en = intern( ElemName );
	constexpr const char *an = intern( ArrayName );
	PropDesc d;
	d.name  = en;
	d.kind  = N.enc == WireEnc::Float ? PropKind::Float : PropKind::Int;
	d.offset = 0;
	d.size  = Size;
	d.bits  = N.bits;
	d.flags = N.flags;
	d.proxy = ElemFn;
	out.push_back( d );

	PropDesc a;
	a.kind     = PropKind::ArrayInner;
	a.name     = an;
	a.elements = Count;
	a.stride   = Stride;
	a.lenProxy = LenFn;
	out.push_back( a );
}

template <class C> SendTable &table();

// A class may send several tables: CBaseCombatCharacter has DT_BCCLocalPlayerExclusive and
// DT_BCCNonLocalPlayerExclusive besides DT_BaseCombatCharacter, and CBasePlayer sends
// DT_LocalPlayerExclusive as its "localdata" prop. Each member says which one it belongs to, so
// the wire spec stays on the member; a table is then the members that name it.
template <name_t Table, class C>
consteval const NetTable table_annotation()
{
	for ( auto t : all<NetTable>( ^^C ) )
		if ( same_name( t.name, Table ) )
			return t;
	throw std::meta::exception( "no NetTable annotation names that table", ^^C );
}

// One table's descriptions become the engine's props, in order. A nested descriptor is the input
// to the prop that owns it, never a prop of the table itself.
inline std::vector<SendProp> materialize( std::span<const PropDesc> all )
{
	std::vector<SendProp> out;
	out.reserve( all.size() );
	for ( const PropDesc &d : all )
		if ( !d.nested ) out.push_back( make_prop( d, all ) );
	return out;
}

// A prop that sends a sub-table, reached through a thunk (see PropDesc::subtable).
constexpr PropDesc table_prop( const char *name, int offset, SendTable *(*get)(), SendTableProxyFn proxy )
{
	PropDesc d;
	d.kind       = PropKind::Table;
	d.name       = name;
	d.offset     = offset;
	d.subtable   = get;
	d.tableProxy = proxy;
	return d;
}

// One UtlVector member's element prop plus its array prop (moved from :entity with build_desc).
template <class C, name_t Member, int Max, auto Table, auto Fn>
constexpr void push_utl_vec( std::vector<PropDesc> &out )
{
	constexpr auto ref = require_member( ^^C, Member );
	constexpr const char *nm = intern( Member );
	constexpr int off = (int)ref.offset;
	using Vec = typename [: std::meta::type_of( ref.member ) :];
	using WV  = WireVec<Vec>;

	// The element prop is unnamed and at offset 0 either way; a null Table means the elements are
	// scalars, whose kind comes from the vector's element type (DT_SceneEntity holds EHANDLEs).
	if constexpr ( Table == nullptr )
	{
		constexpr std::meta::info et = ^^typename WV::elem_type;
		constexpr PropKind ek = kind_of_tag( tag_of_type( et ), et, ^^C );
		PropDesc ed;
		ed.kind   = ek;
		ed.nested = true;
		out.push_back( ed );
	}
	else
	{
		PropDesc ed;
		ed.kind     = PropKind::Table;
		ed.subtable = +[]() -> SendTable * { return Table; };
		ed.nested   = true;
		out.push_back( ed );
	}

	PropDesc d;
	d.kind     = PropKind::UtlVector;
	d.name     = nm;
	d.offset   = off;
	d.size     = (int)sizeof( typename WV::elem_type );
	d.vec      = WV::ops();
	d.max      = Max;
	d.elem     = (int)out.size() - 1;
	out.push_back( d );
}

// One member's contribution to a table. The primary and named-table generators each had their own
// copy of this, and they diverged: the named one called make_prop directly, so the first array
// member in a secondary table (CCSPlayer::m_bPlayerDominated) exited 70 on an unhandled kind.
template <std::meta::info M, std::size_t Base = 0>
constexpr void push_member_prop( std::vector<PropDesc> &out )
{
	// Indexed props are handled here, as on the recv side, not by build_desc's loop.
	if constexpr ( !indexed_nets<M>( WireSide::Send ).empty() )
	{
		template for ( constexpr auto n : std::define_static_array( indexed_nets<M>( WireSide::Send ) ) )
			out.push_back( desc_of<M>(
			    n, offset_with_nv_flags<M>( Base + byte_offset_of( M )
			        + n.index * (int)( std::meta::size_of( unwrap( std::meta::type_of( M ) ) ) / 3 ) ),
			    proxy_of<M>() ) );
		return;
	}

	constexpr Net n = get<Net>( M );
	constexpr PropDesc d = desc_of<M>( n, offset_with_nv_flags<M>( Base + byte_offset_of( M ) ),
	                                   proxy_of<M>() );
	if constexpr ( d.kind == PropKind::Table )
	{
		using Sub = typename [: embedded_class_of( std::meta::type_of( M ) ) :];
		PropDesc t = d;
		t.offset   = d.offset & SENDPROP_OFFSET_MASK;
		t.subtable = +[]() -> SendTable * { return &table<Sub>(); };
		out.push_back( t );
	}
	else if constexpr ( d.kind == PropKind::Array )
	{
		// Both array forms want the same element description; they differ in where it goes.
		constexpr PropDesc elem = [] {
			constexpr Net mn = get<Net>( M );
			PropDesc e = desc_of<M>( mn, Base + byte_offset_of( M ), proxy_of<M>() );
			e.kind = element_kind_of( M );
			e.size = e.stride;
			e.bits = mn.bits == kBitsDefault ? default_bits( e.kind ) : mn.bits;
			return e;
		}();

		if constexpr ( n.varlen )
		{
			// SendPropArray == SendPropVariableLengthArray: the element template is a real prop of the
			// table, carrying the array's own name and offset, and the array prop follows it.
			PropDesc e = elem;
			e.offset &= SENDPROP_OFFSET_MASK;
			out.push_back( e );

			PropDesc a = d;
			a.kind     = PropKind::ArrayInner;
			a.offset   = 0;   // InternalSendPropArray takes no offset
			a.lenProxy = nullptr;
			out.push_back( a );
		}
		else
		{
			// SENDINFO_ARRAY3: the element prop carries the array's name and a zero offset;
			// SendPropArray3 renumbers and re-offsets the copies it makes.
			PropDesc a = d;
			a.offset = d.offset & SENDPROP_OFFSET_MASK;
			a.elem   = (int)out.size();
			PropDesc e = elem;
			e.nested = true;
			out.push_back( e );
			out.push_back( a );
		}
	}
	else
	{
		out.push_back( d );
	}
}

// Every table's description, computed at compile time. A class may send several: the primary table is the
// NetTable annotation no member singles out; a member that names another table belongs to that one.
// Only a primary table carries the excludes, the string-named sub-tables and the indexed Nets.
template <class C, name_t Table = name_t{}, bool Primary = false>
consteval std::vector<PropDesc> build_desc()
{
	std::vector<PropDesc> out;
	constexpr NetTable nt = Primary ? primary_net_table<C>() : table_annotation<Table, C>();

	// The base is taken from bases_of rather than from the class's BaseClass typedef: that
	// typedef is private in some classes, and the legacy macro only reaches it because
	// ServerClassInit is a friend. m_pClassSendTable itself is public.
	if constexpr ( nt.base )
	{
		using Base = typename [: base_with_static_member( ^^C, "m_pClassSendTable" ) :];
		// The name has to come from intern(): a pointer to a string literal cannot be a reflection
		// constant, only one to a define_static_string.
		out.push_back( table_prop( intern( std::string_view( "baseclass" ) ), 0,
		                           +[]() -> SendTable * { return Base::m_pClassSendTable; },
		                           SendProxy_DataTableToDataTable ) );
	}

	// Send/RecvPropArray2 pairs, which have no member behind them.
	template for ( constexpr auto ba : std::define_static_array( bare_arrays( ^^C ) ) )
	{
		constexpr auto aa = std::define_static_array( std::meta::template_arguments_of( ba ) );
		push_bare_array<([: aa[0] :]), ([: aa[1] :]), ([: aa[2] :]), ([: aa[3] :]),
		                ([: aa[4] :]), ([: aa[5] :]), ([: aa[6] :]), ([: aa[7] :])>( out );
	}

	// CUtlVector props.
	template for ( constexpr auto uv : std::define_static_array( utl_vecs( ^^C, Table ) ) )
	{
		constexpr auto ua = std::define_static_array( std::meta::template_arguments_of( uv ) );
		push_utl_vec<C, ([: ua[0] :]), ([: ua[1] :]), ([: ua[2] :]), ([: ua[3] :])>( out );
	}

	// Excludes sit at the head of the table, which is where the macro lists put them. They are the
	// class's, so a member's table never carries them.
	if constexpr ( Primary )
		template for ( constexpr auto ex : std::define_static_array( all<Exclude>( ^^C ) ) )
	{
		PropDesc d;
		d.kind        = PropKind::Exclude;
		d.name        = intern( ex.table );
		d.excludeProp = intern( ex.prop );
		out.push_back( d );
	}

	// A sub-table prop named by a string rather than derived from a member.
	if constexpr ( Primary )
		template for ( constexpr auto st : std::define_static_array( send_sub_tables( ^^C, true ) ) )
	{
		constexpr auto sa = std::define_static_array( std::meta::template_arguments_of( st ) );
		// Omitting the proxy means the factory's default, SendProxy_DataTableToDataTable,
		// which also carries SPROP_PROXY_ALWAYS_YES; passing nullptr would override both.
		constexpr SendTableProxyFn fn = extract_fn<SendTableProxyFn>( sa[2] );
		constexpr SendTable *pTable = std::meta::extract<SendTable *>( sa[1] );
		out.push_back( table_prop( intern( std::meta::extract<name_t>( sa[0] ) ), 0,
		                           +[]() -> SendTable * { return pTable; }, fn ) );
	}

	// Only the members that do not single out another of the class's tables.
	template for ( constexpr auto m : std::define_static_array( members_in<Table, C>( WireSide::Send ) ) )
		push_member_prop<m, flattened_offset( ^^C, m )>( out );

	// Members declared in a base that this table sends itself. Appended rather than
	// interleaved: the compare is keyed by name, so position does not matter.
	template for ( constexpr auto ann : std::define_static_array( from_annotations_in( ^^C, Table, WireSide::Send ) ) )
	{
		constexpr FromEntry fe = from_entry( ann );
		// A dotted path is the prop's wire name, as SENDINFO/RECVINFO stringify it.
		constexpr auto ref  = require_member( ^^C, fe.name );
		// A bracketed path resolved to one element; the Net has to say so, because the kind
		// and the size are the element's, not the array's.
		constexpr Net  n    = with_elem( wire_from_path( fe.net, fe.name ), ref.elem );
		// An inherited member can be indexed too: CFuncRotating re-sends the three components
		// of CBaseEntity's m_angRotation. desc_of already names and sizes a component; the
		// offset is the one thing it cannot know, because it is relative to the sending class.
		constexpr int comp = n.index < 0 ? 0
		    : n.index * (int)( std::meta::size_of( unwrap( std::meta::type_of( ref.member ) ) ) / 3 );
		constexpr int off = n.raw ? (int)ref.offset + comp
		                          : offset_with_nv_flags<ref.member>( (int)ref.offset + comp );
		constexpr PropDesc d = desc_of<ref.member>(
		    n, off, extract_fn<SendVarProxyFn>( fe.proxy ) );

		if constexpr ( fe.table != std::meta::info{} )
		{
			// FromTable<>: use the named table rather than regenerating one.
			static_assert( d.kind == PropKind::Table, "FromTable<> on a non-embedded member" );
			constexpr SendTable *pTable = std::meta::extract<SendTable *>( fe.table );
			out.push_back( table_prop( d.name, d.offset & SENDPROP_OFFSET_MASK,
			                           +[]() -> SendTable * { return pTable; }, nullptr ) );
		}
		else if constexpr ( d.kind == PropKind::Table )
		{
			// The embedded type must be migrated. ^^Sub would reflect the *alias*, whose own
			// annotation list is empty, so check the class's reflection.
			constexpr std::meta::info sub =
			    embedded_class_of( std::meta::type_of( ref.member ) );
			static_assert( has<NetTable>( sub ),
			    "embedded member is neither migrated nor given its legacy sub-table" );
			out.push_back( table_prop( d.name, d.offset & SENDPROP_OFFSET_MASK,
			                           +[]() -> SendTable * { return &table<typename [: sub :]>(); },
			                           nullptr ) );
		}
		else if constexpr ( d.kind == PropKind::Array )
		{
			// An inherited array cannot be annotated on the member: that would put the prop in
			// the *base* class's table. CBasePlayer re-sends CBaseCombatCharacter::m_iAmmo.
			constexpr PropDesc elem = [&fe] {
				PropDesc e = desc_of<ref.member>( n, (int)ref.offset,
				                                  extract_fn<SendVarProxyFn>( fe.proxy ) );
				e.kind = element_kind_of( ref.member );
				e.size = e.stride;
				e.bits = n.bits == kBitsDefault ? default_bits( e.kind ) : n.bits;
				return e;
			}();
			PropDesc a = d;
			a.offset = d.offset & SENDPROP_OFFSET_MASK;
			a.elem   = (int)out.size();
			PropDesc e = elem;
			e.nested = true;
			out.push_back( e );
			out.push_back( a );
		}
		else
		{
			static_assert( d.kind != PropKind::String,
			    "From<> does not build string props; annotate the member instead" );
			out.push_back( d );
		}
	}

	// A sub-table prop named by a string rather than derived from a member.
	if constexpr ( Primary )
		template for ( constexpr auto st : std::define_static_array( send_sub_tables( ^^C, false ) ) )
	{
		constexpr auto sa = std::define_static_array( std::meta::template_arguments_of( st ) );
		// Omitting the proxy means the factory's default, SendProxy_DataTableToDataTable,
		// which also carries SPROP_PROXY_ALWAYS_YES; passing nullptr would override both.
		constexpr SendTableProxyFn fn = extract_fn<SendTableProxyFn>( sa[2] );
		constexpr SendTable *pTable = std::meta::extract<SendTable *>( sa[1] );
		out.push_back( table_prop( intern( std::meta::extract<name_t>( sa[0] ) ), 0,
		                           +[]() -> SendTable * { return pTable; }, fn ) );
	}
	return out;
}

template <class C>
inline constexpr std::span<const PropDesc> table_desc =
    std::define_static_array( build_desc<C, name_t{}, true>() );

template <class C, name_t Table = name_t{}>
inline constexpr std::span<const PropDesc> table_desc_in =
    std::define_static_array( build_desc<C, Table>() );

template <class C>
std::vector<SendProp> &table_props()
{
	static std::vector<SendProp> props = materialize( table_desc<C> );
	return props;
}

template <class C, name_t Table = name_t{}>
std::vector<SendProp> &table_props_in()
{
	static std::vector<SendProp> props = materialize( table_desc_in<C, Table> );
	return props;
}

template <class C, name_t Table>
SendTable &table_in()
{
	static SendTable t = [] {
		auto &p = table_props_in<C, Table>();
		return SendTable( p.data(), static_cast<int>( p.size() ), intern( Table ) );
	}();
	return t;
}

template <class C>
SendTable &table()
{
	static SendTable t = [] {
		auto &p = table_props<C>();
		return SendTable( p.data(), static_cast<int>( p.size() ), table_name<C>() );
	}();
	return t;
}

} // namespace ksr::net

// ==========================================================================================
// entity I/O (former :entity_io)
// ==========================================================================================


// declarations / purview macros repeated from their home partition

//
// A variant class for passing data in entity input/output connections.
//
class variant_t
{
	union
	{
		bool bVal;
		string_t iszVal;
		int iVal;
		float flVal;
		float vecVal[3];
		color32 rgbaVal;
	};
	CHandle<CBaseEntity> eVal; // this can't be in the union because it has a constructor.

	fieldtype_t fieldType;

public:

	// constructor
	variant_t() : fieldType(FIELD_VOID), iVal(0) {}

	inline bool Bool( void ) const						{ return( fieldType == FIELD_BOOLEAN ) ? bVal : false; }
	inline const char *String( void ) const				{ return( fieldType == FIELD_STRING ) ? STRING(iszVal) : ToString(); }
	inline string_t StringID( void ) const				{ return( fieldType == FIELD_STRING ) ? iszVal : NULL_STRING; }
	inline int Int( void ) const						{ return( fieldType == FIELD_INTEGER ) ? iVal : 0; }
	inline float Float( void ) const					{ return( fieldType == FIELD_FLOAT ) ? flVal : 0; }
	inline const CHandle<CBaseEntity> &Entity(void) const;
	inline color32 Color32(void) const					{ return rgbaVal; }
	inline void Vector3D(Vector &vec) const;

	fieldtype_t FieldType( void ) { return fieldType; }

	void SetBool( bool b ) { bVal = b; fieldType = FIELD_BOOLEAN; }
	void SetString( string_t str ) { iszVal = str, fieldType = FIELD_STRING; }
	void SetInt( int val ) { iVal = val, fieldType = FIELD_INTEGER; }
	void SetFloat( float val ) { flVal = val, fieldType = FIELD_FLOAT; }
	void SetEntity( CBaseEntity *val );
	void SetVector3D( const Vector &val ) { vecVal[0] = val[0]; vecVal[1] = val[1]; vecVal[2] = val[2]; fieldType = FIELD_VECTOR; }
	void SetPositionVector3D( const Vector &val ) { vecVal[0] = val[0]; vecVal[1] = val[1]; vecVal[2] = val[2]; fieldType = FIELD_POSITION_VECTOR; }
	void SetColor32( color32 val ) { rgbaVal = val; fieldType = FIELD_COLOR32; }
	void SetColor32( int r, int g, int b, int a ) { rgbaVal.r = r; rgbaVal.g = g; rgbaVal.b = b; rgbaVal.a = a; fieldType = FIELD_COLOR32; }
	void Set( fieldtype_t ftype, void *data );
	void SetOther( void *data );
	bool Convert( fieldtype_t newType );

protected:

	//
	// Returns a string representation of the value without modifying the variant.
	//
	const char *ToString( void ) const;

	friend class CVariantSaveDataOps;
};

//-----------------------------------------------------------------------------
// Purpose: Stores a list of connections to other entities, for data/commands to be
//			communicated along.
//-----------------------------------------------------------------------------
class CBaseEntityOutput
{
public:
	~CBaseEntityOutput();

	void ParseEventAction( const char *EventData );
	void AddEventAction( CEventAction *pEventAction );
	void RemoveEventAction( CEventAction *pEventAction );

	int NumberOfElements( void );

	float GetMaxDelay( void );

	fieldtype_t ValueFieldType() { return m_Value.FieldType(); }

	void FireOutput( variant_t Value, CBaseEntity *pActivator, CBaseEntity *pCaller, float fDelay = 0 );

	/// Delete every single action in the action list.
	void DeleteAllElements( void ) ;

	CEventAction *GetFirstAction() { return m_ActionList; }

	const CEventAction *GetActionForTarget( string_t iSearchTarget ) const;
protected:
	variant_t m_Value;
	CEventAction *m_ActionList;
	DECLARE_SIMPLE_DATADESC();

	CBaseEntityOutput() {} // this class cannot be created, only it's children

private:
	CBaseEntityOutput( CBaseEntityOutput& ); // protect from accidental copying
};

//-----------------------------------------------------------------------------
// Purpose: wraps variant_t data handling in convenient, compiler type-checked template
//-----------------------------------------------------------------------------
template< class Type, fieldtype_t fieldType >
class CEntityOutputTemplate : public CBaseEntityOutput
{
public:
	CEntityOutputTemplate();
	~CEntityOutputTemplate();

	//
	// Sets an initial value without firing the output.
	//
	void Init( Type value )
	{
		m_Value.Set( fieldType, &value );
	}

	//
	// Sets a value and fires the output.
	//
	void Set( Type value, CBaseEntity *pActivator, CBaseEntity *pCaller )
	{
		m_Value.Set( fieldType, &value );
		FireOutput( m_Value, pActivator, pCaller );
	}

	//
	// Returns the current value.
	//
	Type Get( void )
	{
		return *((Type*)&m_Value);
	}
};

//
// Template specializations for type Vector, so we can implement Get, Set, and Init differently.
//
template<>
class CEntityOutputTemplate< Vector, FIELD_VECTOR> : public CBaseEntityOutput
{
public:
	CEntityOutputTemplate();
	~CEntityOutputTemplate();

	void Init( const Vector &value )
	{
		m_Value.SetVector3D( value );
	}

	void Set( const Vector &value, CBaseEntity *pActivator, CBaseEntity *pCaller )
	{
		m_Value.SetVector3D( value );
		FireOutput( m_Value, pActivator, pCaller );
	}

	void Get( Vector &vec )
	{
		m_Value.Vector3D(vec);
	}
};

template<>
class CEntityOutputTemplate< Vector, FIELD_POSITION_VECTOR> : public CBaseEntityOutput
{
public:
	CEntityOutputTemplate();
	~CEntityOutputTemplate();

	void Init( const Vector &value )
	{
		m_Value.SetPositionVector3D( value );
	}

	void Set( const Vector &value, CBaseEntity *pActivator, CBaseEntity *pCaller )
	{
		m_Value.SetPositionVector3D( value );
		FireOutput( m_Value, pActivator, pCaller );
	}

	void Get( Vector &vec )
	{
		m_Value.Vector3D(vec);
	}
};

//-----------------------------------------------------------------------------
// Purpose: parameterless entity event
//-----------------------------------------------------------------------------
class COutputEvent : public CBaseEntityOutput
{
public:
	COutputEvent() noexcept;
	~COutputEvent();

	// void Firing, no parameter
	void FireOutput( CBaseEntity *pActivator, CBaseEntity *pCaller, float fDelay = 0 );
};

typedef CEntityOutputTemplate<int,FIELD_INTEGER>			COutputInt;

typedef CEntityOutputTemplate<float,FIELD_FLOAT>			COutputFloat;


void PhysicsSplash( IPhysicsFluidController *pFluid, IPhysicsObject *pObject, CBaseEntity *pEntity );

// ==========================================================================================
// game systems (former :game_system)
// ==========================================================================================



//-----------------------------------------------------------------------------
// Game systems are singleton objects in the client + server codebase responsible for
// various tasks
// The order in which the server systems appear in this list are the
// order in which they are initialized and updated. They are shut down in
// reverse order from which they are initialized.
//-----------------------------------------------------------------------------

// UNDONE: Do these need GameInit/GameShutdown as well?
// UNDONE: Remove the Pre/Post entity semantics and rely on system ordering?
// FIXME: Remove all ifdef CLIENT_DLL if we can...
class IGameSystem
{
public:
	// GameSystems are expected to implement these methods (as M_Impl; the members of the same name run
	// the M_Impl of the system's class, GameSystemKinds in gamesystem_kinds.cppm).
	char const *Name();

	// Init, shutdown
	// return true on success. false to abort DLL init!
	bool Init();
	void PostInit();
	void Shutdown();

	// Level init, shutdown
	void LevelInitPreEntity();
	// entities are created / spawned / precached here
	void LevelInitPostEntity();

	void LevelShutdownPreEntity();
	// Entities are deleted / released here...
	void LevelShutdownPostEntity();
	// end of level shutdown

	// Called during game save
	void OnSave();

	// Called during game restore, after the local player has connected and entities have been fully restored
	void OnRestore();

	// Called every frame. It's safe to remove an igamesystem from within this callback.
	void SafeRemoveIfDesired();

	bool	IsPerFrame();

	// the defaults
	char const *Name_Impl() { return "unnamed"; }
	bool Init_Impl() { return true; }
	void PostInit_Impl() {}
	void Shutdown_Impl() {}
	void LevelInitPreEntity_Impl() {}
	void LevelInitPostEntity_Impl() {}
	void LevelShutdownPreEntity_Impl() {}
	void LevelShutdownPostEntity_Impl() {}
	void OnSave_Impl() {}
	void OnRestore_Impl() {}
	void SafeRemoveIfDesired_Impl() {}
	bool IsPerFrame_Impl() { return false; }

	// The class of the system, set by the constructor of its class (GameSystemKinds::kind_of).
	std::uint16_t m_kind = std::numeric_limits< std::uint16_t >::max();	// ks::kNoKind until set: dispatch traps on it

	~IGameSystem();

	// Client systems can use this to get at the map name
	static char const*	MapName();

	// These methods are used to add and remove server systems from the
	// main server loop. The systems are invoked in the order in which
	// they are added.
	static void Add ( IGameSystem* pSys );
	static void Remove ( IGameSystem* pSys );
	static void RemoveAll (  );

	// These methods are used to initialize, shutdown, etc all systems
	static bool InitAllSystems();
	static void PostInitAllSystems();
	static void ShutdownAllSystems();
	static void LevelInitPreEntityAllSystems( char const* pMapName );
	static void LevelInitPostEntityAllSystems();
	static void LevelShutdownPreEntityAllSystems();
	static void LevelShutdownPostEntityAllSystems();

	static void OnSaveAllSystems();
	static void OnRestoreAllSystems();

	static void SafeRemoveIfDesiredAllSystems();

	static void FrameUpdatePreEntityThinkAllSystems();
	static void FrameUpdatePostEntityThinkAllSystems();
	static void PreClientUpdateAllSystems();

	// Accessors for the above function
	static CBasePlayer *RunCommandPlayer();
	static CUserCmd *RunCommandUserCmd();
};

class IGameSystemPerFrame : public IGameSystem
{
public:
	IGameSystemPerFrame();
	~IGameSystemPerFrame();

	// Called each frame before entities think
	void FrameUpdatePreEntityThink();
	// called after entities think
	void FrameUpdatePostEntityThink();
	void PreClientUpdate();

	bool IsPerFrame_Impl() { return true; }
	void FrameUpdatePreEntityThink_Impl() {}
	void FrameUpdatePostEntityThink_Impl() {}
	void PreClientUpdate_Impl() {}
};

// Quick and dirty server system for users who don't care about precise ordering
// and usually only want to implement a few of the callbacks
class CBaseGameSystem : public IGameSystem
{
};

// Quick and dirty server system for users who don't care about precise ordering
// and usually only want to implement a few of the callbacks
class CBaseGameSystemPerFrame : public IGameSystemPerFrame
{
};

class CAutoGameSystem : public CBaseGameSystem
{
public:
	CAutoGameSystem( char const *name = nullptr );	// hooks in at startup, no need to explicitly add
	CAutoGameSystem		*m_pNext;

	char const *Name_Impl() { return m_pszName ? m_pszName : "unnamed"; }

private:
	char const *m_pszName;
};

//-----------------------------------------------------------------------------
// Purpose: This is a CAutoGameSystem which also cares about the "per frame" hooks
//-----------------------------------------------------------------------------
class CAutoGameSystemPerFrame : public CBaseGameSystemPerFrame
{
public:
	CAutoGameSystemPerFrame( char const *name = nullptr );
	CAutoGameSystemPerFrame *m_pNext;

	char const *Name_Impl() { return m_pszName ? m_pszName : "unnamed"; }

private:
	char const *m_pszName;
};

// ==========================================================================================
// entities (former :entity)
// ==========================================================================================

//
// Lightweight base class for networkable data on the server.
//
class CServerNetworkProperty : public IServerNetworkable, public IEventRegisterCallback
{
public:
	DECLARE_CLASS_NOBASE( CServerNetworkProperty );

public:
	CServerNetworkProperty();
	~CServerNetworkProperty();

public:
// IServerNetworkable implementation.
	IHandleEntity  *GetEntityHandle( );
	edict_t			*GetEdict() const;
	CBaseNetworkable* GetBaseNetworkable();
	IServerUnknown*	GetBaseEntity();
	ServerClass*	GetServerClass();
	const char*		GetClassName() const;
	void			Release();
	int				AreaNum() const;
	PVSInfo_t*		GetPVSInfo();

public:
	// Other public methods
	void Init( CBaseEntity *pEntity );
	void CacheServerClass();

	void AttachEdict( edict_t *pRequiredEdict = nullptr );

	// Methods to get the entindex + edict
	int	entindex() const;
	edict_t *edict();
	const edict_t *edict() const;

	// Sets the edict pointer (for swapping edicts)
	void SetEdict( edict_t *pEdict );

	// All these functions call through to CNetStateMgr.
	// See CNetStateMgr for details about these functions.
	void NetworkStateForceUpdate();
	void NetworkStateChanged();
	void NetworkStateChanged( unsigned short offset );

	// Marks the PVS information dirty
	void MarkPVSInformationDirty();

	// Marks for deletion
	void MarkForDeletion();
	bool IsMarkedForDeletion() const;

	// Sets the network parent
	void SetNetworkParent( EHANDLE hParent );
	CServerNetworkProperty* GetNetworkParent();

	// This is useful for entities that don't change frequently or that the client
	// doesn't need updates on very often. If you use this mode, the server will only try to
	// detect state changes every N seconds, so it will save CPU cycles and bandwidth.
	//
	// Note: N must be less than AUTOUPDATE_MAX_TIME_LENGTH.
	//
	// Set back to zero to disable the feature.
	//
	// This feature works on top of manual mode.
	// - If you turn it on and manual mode is off, it will autodetect changes every N seconds.
	// - If you turn it on and manual mode is on, then every N seconds it will only say there
	//   is a change if you've called NetworkStateChanged.
	void			SetUpdateInterval( float N );

	// You can use this to override any entity's ShouldTransmit behavior.
	// void SetTransmitProxy( CBaseTransmitProxy *pProxy );

	// This version does a PVS check which also checks for connected areas
	bool IsInPVS( const CCheckTransmitInfo *pInfo );

	// This version doesn't do the area check
	bool IsInPVS( const edict_t *pRecipient, const void *pvs, int pvssize );

	// Called by the timed event manager when it's time to detect a state change.
	void FireEvent_Impl();

	// Recomputes PVS information
	void RecomputePVSInformation();

private:
	// Detaches the edict.. should only be called by CBaseNetworkable's destructor.
	void DetachEdict();

public:
	CBaseEntity *GetOuter();

private:
	// Marks the networkable that it will should transmit
	void SetTransmit( CCheckTransmitInfo *pInfo );

private:
	CBaseEntity *m_pOuter;
	// CBaseTransmitProxy *m_pTransmitProxy;
	edict_t	*m_pPev;
	PVSInfo_t m_PVSInfo;
	ServerClass *m_pServerClass;

	// NOTE: This state is 'owned' by the entity. It's only copied here
	// also to help improve cache performance in networking code.
	EHANDLE m_hParent;

	// Counters for SetUpdateInterval.
	CEventRegister	m_TimerEvent;
	bool m_bPendingStateChange : 1;

//	friend class CBaseTransmitProxy;
};


//-----------------------------------------------------------------------------
// Purpose: Used for tracking many to one ground entity chains ( many ents can share a single ground entity )
//-----------------------------------------------------------------------------
struct groundlink_t
{
	EHANDLE					entity;
	groundlink_t			*nextLink;
	groundlink_t			*prevLink;
};

// Purpose: Contains the set of functions for manipulating entity hierarchies.


void		UnlinkFromParent( CBaseEntity *pRemove );

void		TransferChildren( CBaseEntity *pOldParent, CBaseEntity *pNewParent );

void		LinkChild( CBaseEntity *pParent, CBaseEntity *pChild );

void		UnlinkAllChildren( CBaseEntity *pParent );

//-----------------------------------------------------------------------------
// Encapsulates collision representation for an entity
//-----------------------------------------------------------------------------
class CCollisionProperty : public ICollideable, public CEmbeddedNetworkVar
{
	[[= ks::reflect::NetTable{ .name = "DT_CollisionProperty", .base = false } ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS_NOBASE( CCollisionProperty );
	DECLARE_PREDICTABLE();

	DECLARE_DATADESC();

public:
	CCollisionProperty();
	~CCollisionProperty();

	void Init( CBaseEntity *pEntity );

	// Methods of ICollideable
	IHandleEntity	*GetEntityHandle();
 	const Vector&	OBBMins( ) const;
	const Vector&	OBBMaxs( ) const;
	void			WorldSpaceTriggerBounds( Vector *pVecWorldMins, Vector *pVecWorldMaxs ) const;
	bool			TestCollision( const Ray_t &ray, unsigned int fContentsMask, trace_t& tr );
	bool			TestHitboxes( const Ray_t &ray, unsigned int fContentsMask, trace_t& tr );
	int				GetCollisionModelIndex();
	const model_t*	GetCollisionModel();
	const Vector&	GetCollisionOrigin() const;
	const QAngle&	GetCollisionAngles() const;
	const matrix3x4_t&	CollisionToWorldTransform() const;
	SolidType_t		GetSolid() const;
	int				GetSolidFlags() const;
	IClientUnknown*	GetIClientUnknown();
	int				GetCollisionGroup() const;
	void			WorldSpaceSurroundingBounds( Vector *pVecMins, Vector *pVecMaxs );
	uint			GetRequiredTriggerFlags() const;
	const matrix3x4_t *GetRootParentToWorldTransform() const;
	IPhysicsObject	*GetVPhysicsObject() const;

public:
	// Spatial partition management
	void						CreatePartitionHandle();
	void						DestroyPartitionHandle();
	SpatialPartitionHandle_t	GetPartitionHandle() const;

	// Marks the spatial partition dirty
	void			MarkPartitionHandleDirty();

	// Sets the collision bounds + the size (OBB)
	void			SetCollisionBounds( const Vector& mins, const Vector &maxs );

	// Sets special trigger bounds. The bloat amount indicates how much bigger the
	// trigger bounds should be beyond the bounds set in SetCollisionBounds
	// This method will also set the FSOLID flag FSOLID_USE_TRIGGER_BOUNDS
	void			UseTriggerBounds( bool bEnable, float flBloat = 0.0f );

	// Sets the method by which the surrounding collision bounds is set
	// You must pass in values for mins + maxs if you select the USE_SPECIFIED_BOUNDS type.
	void			SetSurroundingBoundsType( SurroundingBoundsType_t type, const Vector *pMins = nullptr, const Vector *pMaxs = nullptr );
	SurroundingBoundsType_t GetSurroundingBoundsType() const;

	// Sets the solid type (which type of collision representation)
	void			SetSolid( SolidType_t val );

	// Methods related to size. The OBB here is measured in CollisionSpace
	// (specified by GetCollisionToWorld)
	const Vector&	OBBSize( ) const;

	// Returns a radius (or the square of the radius) of a sphere
	// *centered at the world space center* bounding the collision representation
	// of the entity. NOTE: The world space center *may* move when the entity rotates.
	float			BoundingRadius() const;
	float			BoundingRadius2D() const;

	// Returns the center of the OBB in collision space
	const Vector &	OBBCenter( ) const;

	// center point of entity measured in world space
	// NOTE: This point *may* move when the entity moves depending on
	// which solid type is being used.
	const Vector &	WorldSpaceCenter( ) const;

	// Methods related to solid flags
	void			ClearSolidFlags( void );
	void			RemoveSolidFlags( int flags );
	void			AddSolidFlags( int flags );
	bool			IsSolidFlagSet( int flagMask ) const;
	void		 	SetSolidFlags( int flags );
	bool			IsSolid() const;

	// Updates the spatial partition
	void			UpdatePartition( );

	// Are the bounds defined in entity space?
	bool			IsBoundsDefinedInEntitySpace() const;

	// Transforms a point in OBB space to world space
	const Vector &	CollisionToWorldSpace( const Vector &in, Vector *pResult ) const;

	// Transforms a point in world space to OBB space
	const Vector &	WorldToCollisionSpace( const Vector &in, Vector *pResult ) const;

	// Transforms a direction in world space to OBB space
	const Vector &	WorldDirectionToCollisionSpace( const Vector &in, Vector *pResult ) const;

	// Selects a random point in the bounds given the normalized 0-1 bounds
	void			RandomPointInBounds( const Vector &vecNormalizedMins, const Vector &vecNormalizedMaxs, Vector *pPoint) const;

	// Is a worldspace point within the bounds of the OBB?
	bool			IsPointInBounds( const Vector &vecWorldPt ) const;

	// Computes a bounding box in world space surrounding the collision bounds
	void			WorldSpaceAABB( Vector *pWorldMins, Vector *pWorldMaxs ) const;

	// Computes a "normalized" point (range 0,0,0 - 1,1,1) in collision space
	// Useful for things like getting a point 75% of the way along z on the OBB, for example
	const Vector &	NormalizedToCollisionSpace( const Vector &in, Vector *pResult ) const;

	// Computes a "normalized" point (range 0,0,0 - 1,1,1) in world space
	const Vector &	NormalizedToWorldSpace( const Vector &in, Vector *pResult ) const;

	// Transforms a point in world space to normalized space
	const Vector &	WorldToNormalizedSpace( const Vector &in, Vector *pResult ) const;

	// Transforms a point in collision space to normalized space
	const Vector &	CollisionToNormalizedSpace( const Vector &in, Vector *pResult ) const;

	// Computes the nearest point in the OBB to a point specified in world space
	void			CalcNearestPoint( const Vector &vecWorldPt, Vector *pVecNearestWorldPt ) const;

	// Computes the distance from a point in world space to the OBB
	float			CalcDistanceFromPoint( const Vector &vecWorldPt ) const;
	float			CalcSqrDistanceFromPoint( const Vector &vecWorldPt ) const;

	// Does a rotation make us need to recompute the surrounding box?
	bool			DoesRotationInvalidateSurroundingBox( ) const;

	// Does VPhysicsUpdate make us need to recompute the surrounding box?
	bool			DoesVPhysicsInvalidateSurroundingBox( ) const;

	// Does a sequence change make us need to recompute the surrounding box?
	bool			DoesSequenceChangeInvalidateSurroundingBox( ) const;

	// Marks the entity has having a dirty surrounding box
	void			MarkSurroundingBoundsDirty();

	// Compute the largest dot product of the OBB and the specified direction vector
	float			ComputeSupportMap( const Vector &vecDirection ) const;

private:
	// Transforms an AABB measured in collision space to a box that surrounds it in world space
	void CollisionAABBToWorldAABB( const Vector &entityMins, const Vector &entityMaxs, Vector *pWorldMins, Vector *pWorldMaxs ) const;

	// Expand trigger bounds..
	void ComputeVPhysicsSurroundingBox( Vector *pVecWorldMins, Vector *pVecWorldMaxs );

	// Expand trigger bounds..
	bool ComputeHitboxSurroundingBox( Vector *pVecWorldMins, Vector *pVecWorldMaxs );
	bool ComputeEntitySpaceHitboxSurroundingBox( Vector *pVecWorldMins, Vector *pVecWorldMaxs );

	// Computes the surrounding collision bounds based on the current sequence box
	void ComputeOBBBounds( Vector *pVecWorldMins, Vector *pVecWorldMaxs );

	// Computes the surrounding collision bounds from the current sequence box
	void ComputeRotationExpandedSequenceBounds( Vector *pVecWorldMins, Vector *pVecWorldMaxs );

	// Computes the surrounding collision bounds based on whatever algorithm we want...
	void ComputeCollisionSurroundingBox( bool bUseVPhysics, Vector *pVecWorldMins, Vector *pVecWorldMaxs );

	// Computes the surrounding collision bounds from the OBB (not vphysics)
	void ComputeRotationExpandedBounds( Vector *pVecWorldMins, Vector *pVecWorldMaxs );

	// Computes the surrounding collision bounds based on whatever algorithm we want...
	void ComputeSurroundingBox( Vector *pVecWorldMins, Vector *pVecWorldMaxs );

	// Check for untouch
	void CheckForUntouch();

	// Updates the spatial partition
	void UpdateServerPartitionMask( );
	uint ComputeServerPartitionMask( );
	inline const Vector&	GetCollisionOrigin_Inline() const;

	// Outer
	CBaseEntity *GetOuter();
	const CBaseEntity *GetOuter() const;

private:
	CBaseEntity *m_pOuter;

// BEGIN PREDICTION DATA COMPACTION (these fields are together to allow for faster copying in prediction system)
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE, .enc = ks::reflect::WireEnc::Vector } ]] [[= ks::reflect::Proxy<RecvProxy_OBBMins, ks::reflect::WireSide::Recv>{} ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::vec< Vector > m_vecMins{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE, .enc = ks::reflect::WireEnc::Vector } ]] [[= ks::reflect::Proxy<RecvProxy_OBBMaxs, ks::reflect::WireSide::Recv>{} ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::vec< Vector > m_vecMaxs{ this };
	[[= ks::reflect::Net{ .bits = FSOLID_MAX_BITS, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Proxy<SendProxy_SolidFlags, ks::reflect::WireSide::Send>{} ]] [[= ks::reflect::Proxy<RecvProxy_SolidFlags, ks::reflect::WireSide::Recv>{} ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< unsigned short > m_usSolidFlags{ this };
	// One of the SOLID_ defines. Use GetSolid/SetSolid.
	[[= ks::reflect::Net{ .bits = 3, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Key{ .name = "solid" } ]] [[= ks::reflect::Proxy<SendProxy_Solid, ks::reflect::WireSide::Send>{} ]] [[= ks::reflect::Proxy<RecvProxy_Solid, ks::reflect::WireSide::Recv>{} ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< unsigned char > m_nSolidType{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< unsigned char > m_triggerBloat{ this };
// END PREDICTION DATA COMPACTION

	float m_flRadius;

	// Spatial partition
	SpatialPartitionHandle_t m_Partition;
	[[= ks::reflect::Net{ .bits = SURROUNDING_TYPE_BIT_COUNT, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Proxy<RecvProxy_IntDirtySurround, ks::reflect::WireSide::Recv>{} ]] ks::net::var< unsigned char > m_nSurroundType{ this };

	// SUCKY: We didn't use to have to store this previously
	// but storing it here means that we can network it + avoid a ton of
	// client-side mismatch problems
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_vecSpecifiedSurroundingMins{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE, .enc = ks::reflect::WireEnc::Vector } ]] [[= ks::reflect::Proxy<RecvProxy_VectorDirtySurround, ks::reflect::WireSide::Recv>{} ]] ks::net::vec< Vector > m_vecSpecifiedSurroundingMaxs{ this };

	// Cached off world-aligned surrounding bounds
	Vector	m_vecSurroundingMins;
	Vector	m_vecSurroundingMaxs;

	// pointer to the entity's physics object (vphysics.dll)
	//IPhysicsObject	*m_pPhysicsObject;

	friend class CBaseEntity;
};


// An object registered with gEntList (AddListenerEntity) to receive entity create/spawn/delete
// notification, and its handlers (null for an event its class does not handle).
struct EntityListener_t
{
	void *pListener;
	void ( *pfnCreated )( void *pListener, CBaseEntity *pEntity );
	void ( *pfnSpawned )( void *pListener, CBaseEntity *pEntity );
	void ( *pfnDeleted )( void *pListener, CBaseEntity *pEntity );
};

// What entity list searches take to filter what they find: a pointer to any object with
// ShouldFindEntity( CBaseEntity * ), or null (find everything).
class EntityFindFilterRef
{
public:
	EntityFindFilterRef( std::nullptr_t ) {}

	template < class T > requires requires( T &t, CBaseEntity *pEntity ) { { t.ShouldFindEntity( pEntity ) } -> std::convertible_to< bool >; }
	EntityFindFilterRef( T *pFilter )
	{
		if ( !pFilter )
			return;
		m_pObj = pFilter;
		m_pShouldFind = []( void *o, CBaseEntity *pEntity ) -> bool { return static_cast< T * >( o )->ShouldFindEntity( pEntity ); };
	}

	bool ShouldFindEntity( CBaseEntity *pEntity ) const { return m_pShouldFind( m_pObj, pEntity ); }

	// false for the null filter
	explicit operator bool() const { return m_pObj != nullptr; }

private:
	void	*m_pObj = nullptr;
	bool	( *m_pShouldFind )( void *, CBaseEntity * ) = nullptr;
};

//-----------------------------------------------------------------------------
// Purpose: a global list of all the entities in the game.  All iteration through
//			entities is done through this object.
//-----------------------------------------------------------------------------
class CGlobalEntityList : public CBaseEntityList
{
public:
private:
	int m_iHighestEnt; // the topmost used array index
	int m_iNumEnts;
	int m_iNumEdicts;

	bool m_bClearingEntities;
	std::vector< EntityListener_t >	m_entityListeners;

public:
	CBaseHandle AddNetworkableEntity( IHandleEntity *pEnt, int index, int iForcedSerialNum = -1 );
	CBaseHandle AddNonNetworkableEntity( IHandleEntity *pEnt );

	void UpdateName( IHandleEntity *pEnt, CBaseHandle hEnt );
	void UpdateName( IHandleEntity *pEnt );

	IServerNetworkable* GetServerNetworkable( CBaseHandle hEnt ) const;
	CBaseNetworkable* GetBaseNetworkable( CBaseHandle hEnt ) const;
	CBaseEntity* GetBaseEntity( CBaseHandle hEnt ) const;
	edict_t* GetEdict( CBaseHandle hEnt ) const;

	int NumberOfEntities( void );
	int NumberOfEdicts( void );

	// mark an entity as deleted
	void AddToDeleteList( IServerNetworkable *ent );
	// call this before and after each frame to delete all of the marked entities.
	void CleanupDeleteList( void );
	int ResetDeleteList( void );

	// frees all entities in the game
	void Clear( void );

	// Returns true while in the Clear() call.
	bool	IsClearingEntities()	{return m_bClearingEntities;}

	// add an object that gets notified of entity events: whichever of
	// OnEntityCreated / OnEntitySpawned / OnEntityDeleted( CBaseEntity * ) its class declares is called
	template < class T >
	void AddListenerEntity( T *pListener )
	{
		EntityListener_t listener{ pListener, nullptr, nullptr, nullptr };
		if constexpr ( requires( T &t, CBaseEntity *pEntity ) { t.OnEntityCreated( pEntity ); } )
			listener.pfnCreated = []( void *pSelf, CBaseEntity *pEntity ) { static_cast< T * >( pSelf )->OnEntityCreated( pEntity ); };
		if constexpr ( requires( T &t, CBaseEntity *pEntity ) { t.OnEntitySpawned( pEntity ); } )
			listener.pfnSpawned = []( void *pSelf, CBaseEntity *pEntity ) { static_cast< T * >( pSelf )->OnEntitySpawned( pEntity ); };
		if constexpr ( requires( T &t, CBaseEntity *pEntity ) { t.OnEntityDeleted( pEntity ); } )
			listener.pfnDeleted = []( void *pSelf, CBaseEntity *pEntity ) { static_cast< T * >( pSelf )->OnEntityDeleted( pEntity ); };
		RegisterEntityListener( listener );
	}
	template < class T >
	void RemoveListenerEntity( T *pListener ) { UnregisterEntityListener( static_cast< void * >( pListener ) ); }
	void RegisterEntityListener( const EntityListener_t &listener );
	void UnregisterEntityListener( void *pListener );

	void ReportEntityFlagsChanged( CBaseEntity *pEntity, unsigned int flagsOld, unsigned int flagsNow );
	// Schedule this entity for notification once client messages have been sent
	void AddPostClientMessageEntity( CBaseEntity *pEntity );
	void PostClientMessagesSent();

	// entity is about to be removed, notify the listeners
	void NotifyCreateEntity( CBaseEntity *pEnt );
	void NotifySpawn( CBaseEntity *pEnt );
	void NotifyRemoveEntity( CBaseEntity *pEnt );
	// iteration functions

	// returns the next entity after pCurrentEnt;  if pCurrentEnt is NULL, return the first entity
	CBaseEntity *NextEnt( CBaseEntity *pCurrentEnt );
	CBaseEntity *FirstEnt() { return NextEnt(nullptr); }

	// returns the next entity of the specified class (defined in entity_kinds.cppm: it needs the entity kinds)
	template< class T >
	T *NextEntByClass( T *start );

	// search functions
	bool		 IsEntityPtr( void *pTest );
	CBaseEntity *FindEntityByClassname( CBaseEntity *pStartEntity, const char *szName );
	CBaseEntity *FindEntityByName( CBaseEntity *pStartEntity, const char *szName, CBaseEntity *pSearchingEntity = nullptr, CBaseEntity *pActivator = nullptr, CBaseEntity *pCaller = nullptr, EntityFindFilterRef pFilter = nullptr );
	CBaseEntity *FindEntityByName( CBaseEntity *pStartEntity, string_t iszName, CBaseEntity *pSearchingEntity = nullptr, CBaseEntity *pActivator = nullptr, CBaseEntity *pCaller = nullptr, EntityFindFilterRef pFilter = nullptr )
	{
		return FindEntityByName( pStartEntity, STRING(iszName), pSearchingEntity, pActivator, pCaller, pFilter );
	}
	CBaseEntity *FindEntityInSphere( CBaseEntity *pStartEntity, const Vector &vecCenter, float flRadius );
	CBaseEntity *FindEntityByTarget( CBaseEntity *pStartEntity, const char *szName );
	CBaseEntity *FindEntityByModel( CBaseEntity *pStartEntity, const char *szModelName );
	CBaseEntity	*FindEntityByOutputTarget( CBaseEntity *pStartEntity, string_t iTarget );

	CBaseEntity *FindEntityByNameNearest( const char *szName, const Vector &vecSrc, float flRadius, CBaseEntity *pSearchingEntity = nullptr, CBaseEntity *pActivator = nullptr, CBaseEntity *pCaller = nullptr );
	CBaseEntity *FindEntityByNameWithin( CBaseEntity *pStartEntity, const char *szName, const Vector &vecSrc, float flRadius, CBaseEntity *pSearchingEntity = nullptr, CBaseEntity *pActivator = nullptr, CBaseEntity *pCaller = nullptr );
	CBaseEntity *FindEntityByClassnameNearest( const char *szName, const Vector &vecSrc, float flRadius );
	CBaseEntity *FindEntityByClassnameNearest2D( const char *szName, const Vector &vecSrc, float flRadius );
	CBaseEntity *FindEntityByClassnameWithin( CBaseEntity *pStartEntity , const char *szName, const Vector &vecSrc, float flRadius );
	CBaseEntity *FindEntityByClassnameWithin( CBaseEntity *pStartEntity , const char *szName, const Vector &vecMins, const Vector &vecMaxs );

	CBaseEntity *FindEntityGeneric( CBaseEntity *pStartEntity, const char *szName, CBaseEntity *pSearchingEntity = nullptr, CBaseEntity *pActivator = nullptr, CBaseEntity *pCaller = nullptr );
	CBaseEntity *FindEntityGenericWithin( CBaseEntity *pStartEntity, const char *szName, const Vector &vecSrc, float flRadius, CBaseEntity *pSearchingEntity = nullptr, CBaseEntity *pActivator = nullptr, CBaseEntity *pCaller = nullptr );
	CBaseEntity *FindEntityGenericNearest( const char *szName, const Vector &vecSrc, float flRadius, CBaseEntity *pSearchingEntity = nullptr, CBaseEntity *pActivator = nullptr, CBaseEntity *pCaller = nullptr );

	CBaseEntity *FindEntityNearestFacing( const Vector &origin, const Vector &facing, float threshold);
	CBaseEntity *FindEntityClassNearestFacing( const Vector &origin, const Vector &facing, float threshold, char *classname);
	CBaseEntity *FindEntityByNetname( CBaseEntity *pStartEntity, const char *szModelName );

	CBaseEntity *FindEntityProcedural( const char *szName, CBaseEntity *pSearchingEntity = nullptr, CBaseEntity *pActivator = nullptr, CBaseEntity *pCaller = nullptr );

	// Fast versions that require a (real) string_t, and won't do wildcarding
	CBaseEntity *FindEntityByClassnameFast( CBaseEntity *pStartEntity, string_t iszClassname );
	CBaseEntity *FindEntityByClassnameNearestFast( string_t iszClassname, const Vector &vecSrc, float flRadius );
	CBaseEntity *FindEntityByNameFast( CBaseEntity *pStartEntity, string_t iszName );

	CGlobalEntityList();

// Notifications from CBaseEntityList, whose only derived class this is (public: it calls them).
public:

	// It can cache info here if it wants.
	void OnAddEntity( IHandleEntity *pEnt, CBaseHandle handle );
	// It is safe to delete the entity here. We won't be accessing the pointer after
	// calling OnRemoveEntity.
	void OnRemoveEntity( IHandleEntity *pEnt, CBaseHandle handle );
protected:

};

extern CGlobalEntityList gEntList;





//-----------------------------------------------------------------------------
// Purpose: One of a number of currently playing scene events for this actor
//-----------------------------------------------------------------------------
// FIXME: move this, it's only used in in baseflex and baseactor
class CSceneEventInfo
{
public:
	CSceneEventInfo();
	~CSceneEventInfo(); // out-of-line default destructor to deal with template on forward-declared class

	// The event handle of the current scene event
	CChoreoEvent	*m_pEvent;

	// Current Scene
	CChoreoScene	*m_pScene;

	// Current actor
	CChoreoActor	*m_pActor;

	CHandle< CSceneEntity >	m_hSceneEntity;

	// Set after the first time the event has been configured ( allows
	//  bumping markov index only at start of event playback, not every frame )
	bool			m_bStarted;

public:
	//	EVENT local data...
	// FIXME: Evil, make accessors or figure out better place
	// FIXME: This won't work, scenes don't save and restore...
	int						m_iLayer;
	int						m_iPriority;
	int						m_nSequence;
	bool					m_bIsGesture;
	float					m_flWeight; // used for suppressions of posture while moving

	// movement, faceto targets?
	EHANDLE					m_hTarget;
	bool					m_bIsMoving;
	bool					m_bHasArrived;
	float					m_flInitialYaw;
	float					m_flTargetYaw;
	float					m_flFacingYaw;

	// generic AI events
	int						m_nType;
	float					m_flNext;

	// is this event only client side?
	bool					m_bClientSide;

	// cached flex file
	const flexsettinghdr_t *m_pExpHdr;

	void					InitWeight( CBaseFlex *pActor );
	float					UpdateWeight( CBaseFlex *pActor );
};

class IntervalTimer : public CEmbeddedNetworkVar
{
public:
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	~IntervalTimer();
private:
	[[= ks::reflect::NetTable{ .name = "DT_IntervalTimer", .base = false } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS_NOBASE( IntervalTimer );

	IntervalTimer( void );

	void Reset( void )
	{
		m_timestamp = Now();
	}

	void Start( void )
	{
		m_timestamp = Now();
	}

	void StartFromTime( float startTime )
	{
		m_timestamp = startTime;
	}

	void Invalidate( void )
	{
		m_timestamp = -1.0f;
	}

	bool HasStarted( void ) const
	{
		return (m_timestamp > 0.0f);
	}

	/// if not started, elapsed time is very large
	float GetElapsedTime( void ) const
	{
		return (HasStarted()) ? (Now() - m_timestamp) : 99999.9f;
	}

	bool IsLessThen( float duration ) const
	{
		return (Now() - m_timestamp < duration) ? true : false;
	}

	bool IsGreaterThen( float duration ) const
	{
		return (Now() - m_timestamp > duration) ? true : false;
	}

	float GetStartTime( void ) const
	{
		return m_timestamp;
	}

protected:
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< float > m_timestamp{ this, -1.0f };
	float Now( void ) const;		// work-around since client header doesn't like inlined gpGlobals->curtime
};

class CountdownTimer : public CEmbeddedNetworkVar
{
public:
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	~CountdownTimer();
private:
	[[= ks::reflect::NetTable{ .name = "DT_CountdownTimer", .base = false } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS_NOBASE( CountdownTimer );

	CountdownTimer( void );

	void Reset( void )
	{
		m_timestamp = Now() + m_duration;
	}

	void Start( float duration );

	void StartFromTime( float startTime, float duration );

	void Invalidate( void )
	{
		m_timestamp = -1.0f;
	}

	bool HasStarted( void ) const
	{
		return (m_timestamp > 0.0f);
	}

	bool IsElapsed( void ) const
	{
		return (Now() > m_timestamp);
	}

	float GetElapsedTime( void ) const
	{
		return Now() - m_timestamp + m_duration;
	}

	float GetRemainingTime( void ) const
	{
		return (m_timestamp - Now());
	}

	float GetTargetTime() const
	{
		return m_timestamp;
	}

	/// return original countdown time
	float GetCountdownDuration( void ) const
	{
		return (m_timestamp > 0.0f) ? m_duration : 0.0f;
	}

	/// 1.0 for newly started, 0.0 for elapsed
	float GetRemainingRatio( void ) const
	{
		if ( HasStarted() )
		{
			float left = GetRemainingTime() / m_duration;
			if ( left < 0.0f )
				return 0.0f;
			if ( left > 1.0f )
				return 1.0f;
			return left;
		}

		return 0.0f;
	}

	float GetElapsedRatio() const;

	// Usage:
	//    Declaration: CountdownTimer mTimer;
	//    Think function:
	//        while(mTimer.RunEvery( timerInterval ))
	//        {
	//			  do fixed-rate stuff
	//        }
	//
	//        nextThinkTime = min(nextThinkTime, mTimer.GetTargetTime());
	//
	// This avoids 'losing' ticks on a repeating timer when
	// the think rate is not a multiple of the timer duration,
	// especially since SetNextThink rounds ticks up/down, causing
	// even a timer that is running exactly at the think rate of
	// the underlying class to not elapse correctly.
	//
	// It also makes sure that ticks are never lost
	bool RunEvery( float amount = -1.0f )
	{
		// First call starts the timer
		if(!HasStarted())
		{
			if(amount > 0.0f)
				Start( amount );

			return false;
		}

		if( IsElapsed() )
		{
			if ( amount > 0.0f )
				m_duration = amount;

			m_timestamp += m_duration;
			return true;
		}

		return false;
	}

	// Same as RunEvery() but only returns true once per 'tick', then guarantees being non-elapsed.
	// Useful when "do fixed rate stuff" is idempotent, like updating something to match
	// the current time.
	bool Interval( float amount = -1.0f )
	{
		// First call starts the timer
		if ( !HasStarted() )
		{
			if ( amount > 0.0f )
				Start( amount );

			return false;
		}

		if ( IsElapsed() )
		{
			if ( amount > 0.0f )
				m_duration = amount;

			m_timestamp += m_duration;

			// If we are still expired, add a multiple of the interval
			// until we become non-elapsed
			float remaining = GetRemainingTime();
			if ( remaining < 0.0f)
			{
				float numIntervalsRequired = -std::floorf( remaining / m_duration );
				m_timestamp += m_duration * numIntervalsRequired;
			}

			// We should no longer be elapsed
			contract_assert( !IsElapsed() );

			return true;
		}

		return false;
	}

private:
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< float > m_duration{ this, 0.0f };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< float > m_timestamp{ this, -1.0f };
	float Now( void ) const;		// work-around since client header doesn't like inlined gpGlobals->curtime
};

int	  ENTINDEX( CBaseEntity *pEnt );

// Misc. Prototypes
void		UTIL_SetSize			(CBaseEntity *pEnt, const Vector &vecMin, const Vector &vecMax);

void UTIL_Remove( CBaseEntity *oldObj );

struct inputdata_t
{
	CBaseEntity *pActivator;		// The entity that initially caused this chain of output events.
	CBaseEntity *pCaller;			// The entity that fired this particular output.
	variant_t value;				// The data parameter for this output.
	int nOutputID;					// The unique ID of the output that was fired.
};

//-----------------------------------------------------------------------------

typedef void (CBaseEntity::*BASEPTR)(void);

CBaseEntity *ToEnt( HSCRIPT hScript );

inline CBaseEntity *GetContainingEntity( edict_t *pent );

//-----------------------------------------------------------------------------
// Purpose: think contexts
//-----------------------------------------------------------------------------
struct thinkfunc_t
{
	BASEPTR		m_pfnThink;
	string_t	m_iszContext;
	int			m_nNextThinkTick;
	int			m_nLastThinkTick;

	DECLARE_SIMPLE_DATADESC();
};

//
// Base Entity.  All entity types derive from this
//
extern CWorld *g_WorldEntity;

// The stores of ks::kind_stamp for entities (every entity class's first member): the kind of T while T is
// being constructed or destroyed, and the kind of T's parent after T is destroyed. Defined in
// entity_kinds.cppm, where the kinds are known; a constructor in an earlier partition calls them.
template < class T >
	requires std::is_base_of_v< CBaseEntity, T >
void ks_kind_enter( T *pEnt ) noexcept;
template < class T >
	requires std::is_base_of_v< CBaseEntity, T >
void ks_kind_leave( T *pEnt ) noexcept;

class CBaseEntity : public IServerEntity, public CEntityCore
{

public:
	DECLARE_CLASS_NOBASE( CBaseEntity );

	//----------------------------------------
	// Class vars and functions
	//----------------------------------------
	static inline void Debug_Pause(bool bPause);
	static inline bool Debug_IsPaused(void);
	static inline void Debug_SetSteps(int nSteps);
	static inline bool Debug_ShouldStep(void);
	static inline bool Debug_Step(void);

	static bool				m_bInDebugSelect;
	static int				m_nDebugPlayer;

protected:

	static bool				m_bDebugPause;		// Whether entity i/o is paused for debugging.
	static int				m_nDebugSteps;		// Number of entity outputs to fire before pausing again.

	static bool				sm_bDisableTouchFuncs;	// Disables PhysicsTouch and PhysicsStartTouch function calls
public:
	static bool				sm_bAccurateTriggerBboxChecks;	// SOLID_BBOX entities do a fully accurate trigger vs bbox check when this is set

public:
	// If bServerOnly is true, then the ent never goes to the client. This is used
	// by logical entities.
	CBaseEntity( bool bServerOnly=false );
protected:
	// Use UTIL_Remove (DestroyEntity) to delete: the destructor is not virtual, so `delete` through a base
	// pointer does not compile. noexcept like every entity destructor (GCC ICE otherwise, see the client).
	~CBaseEntity() noexcept;
public:
	// deletes the entity as the class of its kind (the destructor is not virtual)
	static void DestroyEntity( CBaseEntity *pEntity );

	// The class of this entity (EntityKinds, entity_kinds.cppm): the class whose constructor or destructor
	// runs, else the most-derived class, as a vptr was. CBaseEntity's own kind (0) here; every derived class
	// stores its kind through its ks::kind_stamp member. The dispatchers and entity_cast use it.
	std::uint16_t GetKind() const { return m_kind; }
	std::uint16_t m_kind = 0;
	// The interface subobject of each mixin the entity implements, or nullptr; stamped by
	// StampEntityMixinKinds and read by mixin_cast (entity_kinds.cppm).
	const void *m_mixins[kEntityMixinCount] = {};
	const void *GetMixin( EntityMixin m ) const { return m_mixins[static_cast< unsigned >( m )]; }
	void SetMixin( EntityMixin m, const void *p ) { m_mixins[static_cast< unsigned >( m )] = p; }
public:

	// Entities are not copyable
	CBaseEntity( const CBaseEntity& ) = delete;
	CBaseEntity& operator=( const CBaseEntity& ) = delete;

	// prediction system
	DECLARE_PREDICTABLE();
	// network data
	DECLARE_SERVERCLASS();
	// data description
	DECLARE_DATADESC();
	// script description of the most derived scripted class, dispatched over the entity kinds
	ScriptClassDesc_t *GetScriptDesc();
	ScriptClassDesc_t *GetScriptDesc_Impl();

	// memory handling
    void *operator new( std::size_t stAllocateBlock );
    void *operator new( std::size_t stAllocateBlock, int nBlockUse, const char *pFileName, int nLine );
	void operator delete( void *pMem );
	void operator delete( void *pMem, int nBlockUse, const char *pFileName, int nLine ) { operator delete(pMem); }

	// Class factory
	static CBaseEntity				*CreatePredictedEntityByName( const char *classname, const char *module, int line, bool persist = false );

// IHandleEntity overrides.
public:

// IServerUnknown overrides
	ICollideable	*GetCollideable();
	IServerNetworkable *GetNetworkable();
	CBaseEntity		*GetBaseEntity();

// IServerEntity overrides.
public:
	void			SetModelIndex( int index );
	int				GetModelIndex( void ) const;
 	string_t		GetModelName( void ) const;
	const char				*ScriptGetModelName( void ) const;

	 string_t		GetAIAddOn( void ) const;

public:
	// virtual methods for derived classes to override
	bool TestCollision( const Ray_t& ray, unsigned int mask, trace_t& trace );
	bool TestCollision_Impl( const Ray_t& ray, unsigned int mask, trace_t& trace );
	bool TestHitboxes( const Ray_t &ray, unsigned int fContentsMask, trace_t& tr );
	bool TestHitboxes_Impl( const Ray_t &ray, unsigned int fContentsMask, trace_t& tr );
	void ComputeWorldSpaceSurroundingBox( Vector *pWorldMins, Vector *pWorldMaxs );
	void ComputeWorldSpaceSurroundingBox_Impl( Vector *pWorldMins, Vector *pWorldMaxs );

	// non-virtual methods. Don't override these!
public:
	// An inline version the game code can use
	CCollisionProperty		 *CollisionProp();
	const CCollisionProperty *CollisionProp() const;
	CServerNetworkProperty   *NetworkProp();
	const CServerNetworkProperty *NetworkProp() const;

	bool					IsCurrentlyTouching( void ) const;
	const Vector&			GetAbsOrigin( void ) const;
	const QAngle&			GetAbsAngles( void ) const;  // see also GetVectors()
	inline Vector			Forward() const __restrict__; ///< get my forward (+x) vector
	inline Vector			Left() const __restrict__;    ///< get my left    (+y) vector
	inline Vector			Up() const __restrict__;      ///< get my up      (+z) vector

	SolidType_t				GetSolid() const;
	int			 			GetSolidFlags( void ) const;

	int						GetEFlags() const;
	void					SetEFlags( int iEFlags );
	void					AddEFlags( int nEFlagMask );
	void					RemoveEFlags( int nEFlagMask );

	// Quick way to ask if we have a player entity as a child anywhere in our hierarchy.
	void					RecalcHasPlayerChildBit();
	bool					DoesHavePlayerChild();

	void					SetNavIgnore( float duration = std::numeric_limits<float>::max() );
	void					ClearNavIgnore();
	bool					IsNavIgnored() const;

	// Is the entity floating?
	bool					IsFloating();

	// Called by physics to see if we should avoid a collision test....
	bool ShouldCollide( int collisionGroup, int contentsMask ) const;
	bool ShouldCollide_Impl( int collisionGroup, int contentsMask ) const;

	// Move type / move collide
	void					SetMoveType( MoveType_t val, MoveCollide_t moveCollide = MOVECOLLIDE_DEFAULT );

	// Returns the entity-to-world transform
	matrix3x4_t				&EntityToWorldTransform();
	const matrix3x4_t		&EntityToWorldTransform() const;

	// Some helper methods that transform a point from entity space to world space + back
	void					EntityToWorldSpace( const Vector &in, Vector *pOut ) const;
	void					WorldToEntitySpace( const Vector &in, Vector *pOut ) const;

	// This function gets your parent's transform. If you're parented to an attachment,
	// this calculates the attachment's transform and gives you that.
	//
	// You must pass in tempMatrix for scratch space - it may need to fill that in and return it instead of
	// pointing you right at a variable in your parent.
	matrix3x4_t&			GetParentToWorldTransform( matrix3x4_t &tempMatrix );

	// Externalized data objects ( see sharreddefs.h for DataObjectType_t )
	bool					HasDataObjectType( int type ) const;
	void					AddDataObjectType( int type );
	void					RemoveDataObjectType( int type );

	void					*GetDataObject( int type );
	void					*CreateDataObject( int type );
	void					DestroyDataObject( int type );
	void					DestroyAllDataObjects( void );

public:
	void SetScaledPhysics( IPhysicsObject *pNewObject );

	// virtual methods; you can override these
public:
	// Owner entity.
	// FIXME: These are virtual only because of CNodeEnt
	CBaseEntity				*GetOwnerEntity() const;
	void SetOwnerEntity( CBaseEntity* pOwner );
	void					SetEffectEntity( CBaseEntity *pEffectEnt );
	CBaseEntity				*GetEffectEntity() const;
	HSCRIPT					GetScriptOwnerEntity();
	 void			SetScriptOwnerEntity( HSCRIPT pOwner );

	// Only CBaseEntity implements these. CheckTransmit calls the virtual ShouldTransmit to see if the
	// entity wants to be sent. If so, it calls SetTransmit, which will mark any dependents for transmission too.
	int ShouldTransmit( const CCheckTransmitInfo *pInfo );
	int ShouldTransmit_Impl( const CCheckTransmitInfo *pInfo );

	// update the global transmit state if a transmission rule changed
		    int				SetTransmitState( int nFlag);
			int				GetTransmitState( void );
	int						DispatchUpdateTransmitState();

	// Do NOT call this directly. Use DispatchUpdateTransmitState.
	int UpdateTransmitState();
	int UpdateTransmitState_Impl();

	// Entities (like ropes) use this to own the transmit state of another entity
	// by forcing it to not call UpdateTransmitState.
	void					IncrementTransmitStateOwnedCounter();
	void					DecrementTransmitStateOwnedCounter();
public:

	// This marks the entity for transmission and passes the SetTransmit call to any dependents.
	void SetTransmit( CCheckTransmitInfo *pInfo, bool bAlways );
	void SetTransmit_Impl( CCheckTransmitInfo *pInfo, bool bAlways );

	// This function finds out if the entity is in the 3D skybox. If so, it sets the EFL_IN_SKYBOX
	// flag so the entity gets transmitted to all the clients.
	// Entities usually call this during their Activate().
	// Returns true if the entity is in the skybox (and EFL_IN_SKYBOX was set).
	bool					DetectInSkybox();

	// Returns which skybox the entity is in
	CSkyCamera				*GetEntitySkybox();

	bool					IsSimulatedEveryTick() const;
	bool					IsAnimatedEveryTick() const;
	void					SetSimulatedEveryTick( bool sim );
	void					SetAnimatedEveryTick( bool anim );

public:

	const char * GetTracerType( void );
	const char * GetTracerType_Impl( void );

	// returns a pointer to the entities edict, if it has one.  should be removed!
	inline edict_t			*edict( void )			{ return NetworkProp()->edict(); }
	inline const edict_t	*edict( void ) const	{ return NetworkProp()->edict(); }
	inline int				entindex( ) const		{ return m_Network.entindex(); };
	inline int				GetSoundSourceIndex() const		{ return entindex(); }

	void	SetFadeDistance( float minFadeDist, float maxFadeDist );
	void	SetGlobalFadeScale( float flFadeScale );
	float	GetGlobalFadeScale() const;

	// These methods encapsulate MOVETYPE_FOLLOW, which became obsolete
	void FollowEntity( CBaseEntity *pBaseEntity, bool bBoneMerge = true );
	void StopFollowingEntity( );	// will also change to MOVETYPE_NONE
	bool IsFollowingEntity();
	CBaseEntity *GetFollowedEntity();

	// initialization
	void Spawn( void );
	void Spawn_Impl( void );
	void Precache( void );
	void Precache_Impl( void ) {}

	void SetModel( const char *szModelName );
	void SetModel_Impl( const char *szModelName );

protected:
	// Notification on model load. May be called multiple times for dynamic models.
	// Implementations must call BaseClass::OnNewModel and pass return value through.
	public:
	CStudioHdr* OnNewModel();
	CStudioHdr* OnNewModel_Impl();
protected:

public:

	 void InitSharedVars( void ) {};
	void PostConstructor( const char *szClassname );
	void PostConstructor_Impl( const char *szClassname );
	void PostClientActive( void );
	void PostClientActive_Impl( void );
	void ParseMapData( CEntityMapData *mapData );
	 void OnParseMapDataFinished();
	bool KeyValue( const char *szKeyName, const char *szValue );
	bool KeyValue_Impl( const char *szKeyName, const char *szValue );
	bool KeyValue( const char *szKeyName, float flValue );
	bool KeyValue_Impl( const char *szKeyName, float flValue );
	bool KeyValue( const char *szKeyName, int nValue );
	bool KeyValue_Impl( const char *szKeyName, int nValue );
	bool KeyValue( const char *szKeyName, const Vector &vecValue );
	bool KeyValue_Impl( const char *szKeyName, const Vector &vecValue );
	bool GetKeyValue( const char *szKeyName, char *szValue, int iMaxLen );
	bool GetKeyValue_Impl( const char *szKeyName, char *szValue, int iMaxLen );
	bool KeyValueFromString( const char *szKeyName, const char *szValue )		{ return KeyValue( szKeyName, szValue ); }
	bool KeyValueFromFloat( const char *szKeyName, float flValue )				{ return KeyValue( szKeyName, flValue ); }
	bool KeyValueFromInt( const char *szKeyName, int nValue )					{ return KeyValue( szKeyName, nValue ); }
	bool KeyValueFromVector( const char *szKeyName, const Vector &vecValue )	{ return KeyValue( szKeyName, vecValue ); }

	void ValidateEntityConnections();
	void FireNamedOutput( const char *pszOutput, variant_t variant, CBaseEntity *pActivator, CBaseEntity *pCaller, float flDelay = 0.0f );
	CBaseEntityOutput *FindNamedOutput( const char *pszOutput );

	// Activate - called for each entity after each load game and level load
	void Activate( void );
	void Activate_Impl( void );

	// Called once per frame after the server frame loop has finished and after all messages being
	//  sent to clients have been sent.
	// NOTE: This will not be called unless the entity requests it via gEntList.AddPostClientMessageEntity
	void PostClientMessagesSent( void );

	// Hierarchy traversal
	CBaseEntity *GetMoveParent( void );
	CBaseEntity *GetRootMoveParent();
	CBaseEntity *FirstMoveChild( void );
	CBaseEntity *NextMovePeer( void );

	void		SetName( string_t newTarget );
	void		SetParent( string_t newParent, CBaseEntity *pActivator, int iAttachment = -1 );

	// Set the movement parent. Your local origin and angles will become relative to this parent.
	// If iAttachment is a valid attachment on the parent, then your local origin and angles
	// are relative to the attachment on this entity. If iAttachment == -1, it'll preserve the
	// current m_iParentAttachment.
	void SetParent( CBaseEntity* pNewParent, int iAttachment = -1 );
	void SetParent_Impl( CBaseEntity* pNewParent, int iAttachment = -1 );
	CBaseEntity* GetParent();
	int			GetParentAttachment();

	string_t	GetEntityName();
	const char *GetEntityNameAsCStr();	// This method is temporary for VSCRIPT functionality until we figure out what to do with string_t (sjb)
	const char *GetPreTemplateName(); // Not threadsafe. Get the name stripped of template unique decoration

	bool		NameMatches( const char *pszNameOrWildcard );
	bool		ClassMatches( const char *pszClassOrWildcard );
	bool		NameMatches( string_t nameStr );
	bool		ClassMatches( string_t nameStr );
	bool		NameMatchesExact( string_t nameStr );
	bool		ClassMatchesExact( string_t nameStr );

	void		MarkNeedsNamePurge();

	template <typename T>
	bool		Downcast( string_t iszClass, T **ppResult );

	const float	GetUseLookAtAngle( void ) { return m_flUseLookAtAngle; }
	void		SetUseLookAtAngle( float flNewValue ) { m_flUseLookAtAngle = flNewValue; }

private:

	[[= ks::reflect::Net{ .bits = 32 } ]] ks::net::var< float > m_flUseLookAtAngle{ this }; // dot product angle used for +USE events

	bool		NameMatchesComplex( const char *pszNameOrWildcard );
	bool		ClassMatchesComplex( const char *pszClassOrWildcard );
	void		TransformStepData_WorldToParent( CBaseEntity *pParent );
	void		TransformStepData_ParentToParent( CBaseEntity *pOldParent, CBaseEntity *pNewParent );
	void		TransformStepData_ParentToWorld( CBaseEntity *pParent );

public:
	int			GetSpawnFlags( void ) const;
	void		AddSpawnFlags( int nFlags );
	void		RemoveSpawnFlags( int nFlags );
	void		ClearSpawnFlags( void );
	bool		HasSpawnFlags( int nFlags ) const;

	int			GetEffects( void ) const;
	void		AddEffects( int nEffects );
	void		RemoveEffects( int nEffects );
	void		ClearEffects( void );
	void		SetEffects( int nEffects );
	bool		IsEffectActive( int nEffects ) const;

	// makes the entity inactive
	void		MakeDormant( void );
	int			IsDormant( void );

protected:

public:
	void		RemoveDeferred( void );	// Sets the entity invisible, and makes it remove itself on the next frame

	// checks to see if the entity is marked for deletion

	// capabilities
	int ObjectCaps( void );
	int ObjectCaps_Impl( void );

	// Verifies that the data description is valid in debug builds.

	// handles an input (usually caused by outputs)
	// returns true if the the value in the pass in should be set, false if the input is to be ignored
	 bool AcceptInput( const char *szInputName, CBaseEntity *pActivator, CBaseEntity *pCaller, variant_t Value, int outputID );

	//
	// Input handlers.
	//
	[[= ks::reflect::Input{ .name = "AlternativeSorting", .type = FIELD_BOOLEAN } ]] void InputAlternativeSorting( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Alpha", .type = FIELD_INTEGER } ]] void InputAlpha( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Color", .type = FIELD_COLOR32 } ]] void InputColor( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetParent", .type = FIELD_STRING } ]] void InputSetParent( inputdata_t &inputdata );
	void SetParentAttachment( const char *szInputName, const char *szAttachment, bool bMaintainOffset );
	[[= ks::reflect::Input{ .name = "SetParentAttachment", .type = FIELD_STRING } ]] void InputSetParentAttachment( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetParentAttachmentMaintainOffset", .type = FIELD_STRING } ]] void InputSetParentAttachmentMaintainOffset( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "ClearParent", .type = FIELD_VOID } ]] void InputClearParent( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetLocalOrigin", .type = FIELD_STRING } ]] void InputSetLocalOrigin( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetLocalAngles", .type = FIELD_STRING } ]] void InputSetLocalAngles( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetTeam", .type = FIELD_INTEGER } ]] void InputSetTeam( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Use", .type = FIELD_VOID } ]] void InputUse( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Kill", .type = FIELD_VOID } ]] void InputKill( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "KillHierarchy", .type = FIELD_VOID } ]] void InputKillHierarchy( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetDamageFilter", .type = FIELD_STRING } ]] void InputSetDamageFilter( inputdata_t &inputdata );
	void InputDispatchEffect( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "EnableDamageForces", .type = FIELD_VOID } ]] void InputEnableDamageForces( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "DisableDamageForces", .type = FIELD_VOID } ]] void InputDisableDamageForces( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "AddContext", .type = FIELD_STRING } ]] void InputAddContext( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "RemoveContext", .type = FIELD_STRING } ]] void InputRemoveContext( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "ClearContext", .type = FIELD_STRING } ]] void InputClearContext( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "DispatchResponse", .type = FIELD_STRING } ]] void InputDispatchResponse( inputdata_t& inputdata );
	[[= ks::reflect::Input{ .name = "DisableShadow", .type = FIELD_VOID } ]] void InputDisableShadow( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "EnableShadow", .type = FIELD_VOID } ]] void InputEnableShadow( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "DisableReceivingFlashlight", .type = FIELD_VOID } ]] void InputDisableReceivingFlashlight( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "EnableReceivingFlashlight", .type = FIELD_VOID } ]] void InputEnableReceivingFlashlight( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "DisableDrawInFastReflection", .type = FIELD_VOID } ]] void InputDisableDrawInFastReflection( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "EnableDrawInFastReflection", .type = FIELD_VOID } ]] void InputEnableDrawInFastReflection( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "DisableDraw", .type = FIELD_VOID } ]] void InputDisableDraw( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "EnableDraw", .type = FIELD_VOID } ]] void InputEnableDraw( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "AddOutput", .type = FIELD_STRING } ]] void InputAddOutput( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "FireUser1", .type = FIELD_STRING } ]] void InputFireUser1( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "FireUser2", .type = FIELD_STRING } ]] void InputFireUser2( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "FireUser3", .type = FIELD_STRING } ]] void InputFireUser3( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "FireUser4", .type = FIELD_STRING } ]] void InputFireUser4( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "RunScriptCode", .type = FIELD_STRING } ]] void InputRunScript( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "RunScriptFile", .type = FIELD_STRING } ]] void InputRunScriptFile( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "CallScriptFunction", .type = FIELD_STRING } ]] void InputCallScriptFunction( inputdata_t &inputdata );

	bool RunScriptFile( const char *pScriptFile, bool bUseRootScope = false );
	bool RunScript( const char *pScriptText, const char *pDebugFilename = "CBaseEntity::RunScript" );

	// tries to read a field from the entities data description - result is placed in variant_t
	bool ReadKeyField( const char *varName, variant_t *var );

	// classname access
	void		SetClassname( const char *className );
	const char* GetClassname();

	const char * GetPlayerName() const;
	const char * GetPlayerName_Impl() const{ return nullptr; }

	// Debug Overlays
	void		 EntityText( int text_offset, const char *text, float flDuration, int r = 255, int g = 255, int b = 255, int a = 255 );
	const char	*GetDebugName(void); // do not make this virtual -- designed to handle NULL this
	void         DrawVPhysicsObjectCenterAndContactPoints(IPhysicsObject *obj);
	void DrawDebugGeometryOverlays(void);
	void DrawDebugGeometryOverlays_Impl(void);
	int DrawDebugTextOverlays(void);
	int DrawDebugTextOverlays_Impl(void);
	void		 DrawTimedOverlays( void );
	void		 DrawBBoxOverlay( float flDuration = 0.0f );
	void		 DrawAbsBoxOverlay();
	void		 DrawRBoxOverlay();

	void		 DrawInputOverlay(const char *szInputName, CBaseEntity *pCaller, variant_t Value);
	void		 DrawOutputOverlay(CEventAction *ev);
	void		 SendDebugPivotOverlay( void );
	void		 AddTimedOverlay( const char *msg, int endTime );

	void		SetSolid( SolidType_t val );

	// save/restore
	// only overload these if you have special data to serialize
	bool ShouldSavePhysics();
	bool ShouldSavePhysics_Impl();

	// handler to reset stuff after you are restored
	// called after all entities have been loaded from all affected levels
	// called before activate
	// NOTE: Always chain to base class when implementing this!
	void OnRestore();
	void OnRestore_Impl();

	int			 GetTextureFrameIndex( void );
	void		 SetTextureFrameIndex( int iIndex );

	// Entities block Line-Of-Sight for NPCs by default.
	// Set this to false if you want to change this behavior.
	void		 SetBlocksLOS( bool bBlocksLOS );
	bool		 BlocksLOS( void );

	void		 SetAIWalkable( bool bBlocksLOS );
	bool		 IsAIWalkable( void );

	// This comes from the "id" key/value that Hammer adds to entities.
	// It is used by Foundry to match up live (engine) entities with Hammer entities.
	inline int		GetHammerID() const { return m_iHammerID; }
private:

public:
	// Networking related methods
	void	NetworkStateChanged();
	void	NetworkStateChanged( void *pVar );

public:
 	void CalcAbsolutePosition();

	// returns the edict index the entity requires when used in save/restore (eg players, world)
	// -1 means it doesn't require any special index
	int RequiredEdictIndex( void );
	int RequiredEdictIndex_Impl( void ){ return -1; }

	// interface function pts
	void (CBaseEntity::*m_pfnMoveDone)(void);
	void MoveDone( void );
	void MoveDone_Impl( void ){ if (m_pfnMoveDone) (this->*m_pfnMoveDone)();};

	// Why do we have two separate static Instance functions?
	static CBaseEntity *Instance( const CBaseHandle &hEnt );
	static CBaseEntity *Instance( const edict_t *pent );
	static CBaseEntity *Instance( edict_t *pent );
	static CBaseEntity* Instance( int iEnt );

	// Think function handling
	void (CBaseEntity::*m_pfnThink)(void);
	void Think( void );
	void Think_Impl( void ){ if (m_pfnThink) (this->*m_pfnThink)();};

	// Think functions with contexts
	int		RegisterThinkContext( const char *szContext );
	BASEPTR	ThinkSet( BASEPTR func, float flNextThinkTime = 0, const char *szContext = nullptr );
	void	SetNextThink( float nextThinkTime, const char *szContext = nullptr );
	float	GetNextThink( const char *szContext = nullptr );
	float	GetLastThink( const char *szContext = nullptr );
	int		GetNextThinkTick( const char *szContext = nullptr );
	int		GetLastThinkTick( const char *szContext = nullptr );

	float				GetAnimTime() const;
	void				SetAnimTime( float at );

	float				GetSimulationTime() const;
	void				SetSimulationTime( float st );

	void				SetRenderMode( RenderMode_t nRenderMode );
	RenderMode_t		GetRenderMode() const;
	void				SetRenderFX( RenderFx_t nRenderFX );
	RenderFx_t			GetRenderFX() const;

private:
	// NOTE: Keep this near vtable so it's in cache with vtable.
	CServerNetworkProperty m_Network;

public:
	// members
	[[= ks::reflect::Key{ .name = "classname" } ]] string_t m_iClassname;  // identifier for entity creation and save/restore

public:
	const color24 GetRenderColor() const;
	void SetRenderColor( byte r, byte g, byte b );
	void SetRenderColorR( byte r );
	void SetRenderColorG( byte g );
	void SetRenderColorB( byte b );
	void SetRenderAlpha( byte a );
	byte GetRenderAlpha( ) const;

	// was pev->animtime:  consider moving to CBaseAnimating
	float		m_flPrevAnimTime;
	[[= ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED|SPROP_CHANGES_OFTEN|SPROP_ENCODED_AGAINST_TICKCOUNT, .enc = ks::reflect::WireEnc::Int, .table = "DT_AnimTimeMustBeFirst" } ]] [[= ks::reflect::Proxy<SendProxy_AnimTime, ks::reflect::WireSide::Send>{} ]] ks::net::var< float > m_flAnimTime{ this };  // this is the point in time that the client will interpolate to position,angle,frame,etc.
	[[= ks::reflect::Net{ .bits = SIMULATION_TIME_WINDOW_BITS, .flags = SPROP_UNSIGNED|SPROP_CHANGES_OFTEN|SPROP_ENCODED_AGAINST_TICKCOUNT, .enc = ks::reflect::WireEnc::Int, .priority = SENDPROP_SIMULATION_TIME_PRIORITY } ]] [[= ks::reflect::Proxy<SendProxy_SimulationTime, ks::reflect::WireSide::Send>{} ]] ks::net::var< float > m_flSimulationTime{ this };

	int				m_nLastThinkTick;

	// used so we know when things are no longer touching
	int			touchStamp;

protected:

	// think function handling
	enum thinkmethods_t
	{
		THINK_FIRE_ALL_FUNCTIONS,
		THINK_FIRE_BASE_ONLY,
		THINK_FIRE_ALL_BUT_BASE,
	};
	int		GetIndexForThinkContext( const char *pszContext );
	std::vector< thinkfunc_t >	m_aThinkFunctions;

	void RemoveExpiredConcepts( void );
	bool ContextExpired( int index ) const;
public:
	void		AddContext( const char *nameandvalue ); ///< when name and value are catenated together into one string like name:value
	void		AddContext( const char *pName, const char *pValue, float duration );
	int			GetContextCount() const;						// Call RemoveExpiredConcepts to clean out expired concepts
	int 		FindContextByName( const char *name ) const;
	const char *GetContextName( int index ) const;		// note: context may be expired
	const char *GetContextValue( int index ) const; 	// note: context may be expired
	inline const ResponseContext_t	*GetContextData( int index ) const; // note: context may be expired
	void		ClearAllContexts( void );

protected:
	std::vector< ResponseContext_t > m_ResponseContexts;

	// Map defined context sets
	[[= ks::reflect::Key{ .name = "ResponseContext" } ]] string_t	m_iszResponseContext;

private:
	// list handling
	friend class CGlobalEntityList;
	friend class CThinkSyncTester;

	// was pev->nextthink
	[[= ks::reflect::As{ FIELD_TICK } ]] [[= ks::reflect::Key{ .name = "nextthink" } ]] ks::net::var< int, ks::net::for_derived > m_nNextThinkTick{ this };
	// was pev->effects
	[[= ks::reflect::Key{ .name = "effects" } ]] [[= ks::reflect::Net{ .bits = EF_MAX_BITS, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_fEffects{ this };

////////////////////////////////////////////////////////////////////////////

public:

	// Returns a CBaseAnimating if the entity is derived from CBaseAnimating.
	CBaseAnimating* GetBaseAnimating();
	CBaseAnimating* GetBaseAnimating_Impl(){ return 0; }
	CBaseAnimatingOverlay * GetBaseAnimatingOverlay();
	CBaseAnimatingOverlay * GetBaseAnimatingOverlay_Impl(){ return nullptr; }

	ResponseRules::IResponseSystem * GetResponseSystem();
	ResponseRules::IResponseSystem * GetResponseSystem_Impl();
	void DispatchResponse( const char *conceptName );
	void DispatchResponse_Impl( const char *conceptName );

// Classify - returns the type of group (i.e, "houndeye", or "human military" so that NPCs with different classnames
// still realize that they are teammates. (overridden for NPCs that form groups)
	Class_T Classify( void );
	datamap_t *GetDataDescMap( void );
	ServerClass *GetServerClass( void );
	Class_T Classify_Impl( void );
	 void	DeathNotice ( CBaseEntity *pVictim ) {}// NPC maker children use this to tell the NPC maker that they have died.
	 bool	ShouldAttractAutoAim( CBaseEntity *pAimingEnt ) { return ((GetFlags() & FL_AIMTARGET) != 0); }
	float GetAutoAimRadius();
	float GetAutoAimRadius_Impl();
	Vector GetAutoAimCenter(){ return WorldSpaceCenter(); }

	 TraceFilterView GetBeamTraceFilter( void );

	// Call this to do a TraceAttack on an entity, performs filtering. Don't call TraceAttack() directly except when chaining up to base class
	void			DispatchTraceAttack( const CTakeDamageInfo &info, const Vector &vecDir, trace_t *ptr );
	bool PassesDamageFilter( const CTakeDamageInfo &info );
	bool PassesDamageFilter_Impl( const CTakeDamageInfo &info );

protected:
	void TraceAttack( const CTakeDamageInfo &info, const Vector &vecDir, trace_t *ptr );
	public: void TraceAttack_Impl( const CTakeDamageInfo &info, const Vector &vecDir, trace_t *ptr );

public:

	 bool	CanBeHitByMeleeAttack( CBaseEntity *pAttacker ) { return true; }

	// returns the amount of damage inflicted
	int OnTakeDamage( const CTakeDamageInfo &info );
	int OnTakeDamage_Impl( const CTakeDamageInfo &info );

	// This is what you should call to apply damage to an entity.
	void TakeDamage( const CTakeDamageInfo &info );

	int TakeHealth( float flHealth, int bitsDamageType );
	int TakeHealth_Impl( float flHealth, int bitsDamageType );

	bool	IsAlive( void )const;
	// Entity killed (only fired once)
	void Event_Killed( const CTakeDamageInfo &info );
	void Event_Killed_Impl( const CTakeDamageInfo &info );

	void SendOnKilledGameEvent( const CTakeDamageInfo &info );

	// Notifier that I've killed some other entity. (called from Victim's Event_Killed).
	void Event_KilledOther( CBaseEntity *pVictim, const CTakeDamageInfo &info );
	void Event_KilledOther_Impl( CBaseEntity *pVictim, const CTakeDamageInfo &info ){ return; }

	// UNDONE: Make this data?
	int BloodColor( void );
	int BloodColor_Impl( void );

	void					TraceBleed( float flDamage, const Vector &vecDir, trace_t *ptr, int bitsDamageType );
	bool IsTriggered( CBaseEntity *pActivator );
	bool IsTriggered_Impl( CBaseEntity *pActivator ){return true;}
	bool IsNPC( void ) const{ return false; }
	CBaseCombatCharacter * MyCombatCharacterPointer( void );
	CBaseCombatCharacter * MyCombatCharacterPointer_Impl( void ){ return nullptr; }
	 INextBot		*MyNextBotPointer( void ) { return nullptr; }
	float GetDelay( void );
	float GetDelay_Impl( void ){ return 0; }
	bool IsMoving( void );
	bool IsMoving_Impl( void );
	bool					IsWorld() const {  return (void *)this == (void *)g_WorldEntity; }
	char const * DamageDecal( int bitsDamageType, int gameMaterial );
	char const * DamageDecal_Impl( int bitsDamageType, int gameMaterial );
	void DecalTrace( trace_t *pTrace, char const *decalName );
	void DecalTrace_Impl( trace_t *pTrace, char const *decalName );
	void ImpactTrace( trace_t *pTrace, int iDamageType, const char *pCustomImpactName = nullptr );
	void ImpactTrace_Impl( trace_t *pTrace, int iDamageType, const char *pCustomImpactName = nullptr );

	void			AddPoints( int score, bool bAllowNegativeScore );
	void			AddPointsToTeam( int score, bool bAllowNegativeScore );
	void			RemoveAllDecals( void );

	bool OnControls( CBaseEntity *pControls );
	bool OnControls_Impl( CBaseEntity *pControls ){ return false; }
	 bool	HasTarget( string_t targetname );
	bool IsPlayer( void ) const;
	bool IsPlayer_Impl( void ) const{ return false; }
	bool IsNetClient( void ) const;
	bool IsNetClient_Impl( void ) const{ return false; }
	bool IsTemplate( void ){ return false; }
	 bool	IsBaseObject( void ) const { return false; }
	bool IsBaseTrain( void ) const;
	bool IsBaseTrain_Impl( void ) const{ return false; }
	bool			IsBSPModel() const;
	bool			IsInWorld( void ) const;

	bool IsBaseCombatWeapon( void ) const;
	bool IsBaseCombatWeapon_Impl( void ) const{ return false; }
	CBaseCombatWeapon * MyCombatWeaponPointer( void );
	CBaseCombatWeapon * MyCombatWeaponPointer_Impl( void ){ return nullptr; }
	//virtual bool					IsGrenadeProjectile( void ) { return false; };

	// If this is a vehicle, returns the vehicle interface

	// UNDONE: Make this data instead of procedural?
	bool IsViewable( void );
	bool IsViewable_Impl( void );					// is this something that would be looked at (model, sprite, etc.)?

	// Team Handling
	CTeam			*GetTeam( void ) const;				// Get the Team this entity is on
	int				GetTeamNumber( void ) const;		// Get the Team number of the team this entity is on
	int				GetPendingTeamNumber( void ) const;	// Get the pending Team number of the team this is entity will be on at the beginning of the next round
	void ChangeTeam( int iTeamNum );
	void ChangeTeam_Impl( int iTeamNum );			// Assign this entity to a team.
	bool			IsInTeam( CTeam *pTeam ) const;		// Returns true if this entity's in the specified team
	bool			InSameTeam( CBaseEntity *pEntity ) const;	// Returns true if the specified entity is on the same team as this one
	bool			IsInAnyTeam( void ) const;			// Returns true if this entity is in any team
	const char		*TeamID( void ) const;				// Returns the name of the team this entity is on.

	// Entity events... these are events targetted to a particular entity
	// Each event defines its own well-defined event data structure
	void OnEntityEvent( EntityEvent_t event, void *pEventData );
	void OnEntityEvent_Impl( EntityEvent_t event, void *pEventData );

	// can stand on this entity?
	bool IsStandable() const;

	// UNDONE: Do these three functions actually need to be virtual???
	bool CanStandOn( CBaseEntity *pSurface ) const{ return (pSurface && !pSurface->IsStandable()) ? false : true; }
	bool CanStandOn( edict_t	*ent ) const{ return CanStandOn( GetContainingEntity( ent ) ); }
	CBaseEntity * GetEnemy( void );
	CBaseEntity * GetEnemy_Impl( void ){ return nullptr; }
	CBaseEntity * GetEnemy( void ) const;
	CBaseEntity * GetEnemy_Impl( void ) const{ return nullptr; }

	// Paint helper
	// Should never be called on anything that doesn't use PropPaintPowerUser, which overrides this.

	void	ViewPunch( const QAngle &angleOffset );
	void	VelocityPunch( const Vector &vecForce );

	CBaseEntity *GetNextTarget( void );

	// fundamental callbacks
	void Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );
	void Use_Impl( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );
	void StartTouch( CBaseEntity *pOther );
	void StartTouch_Impl( CBaseEntity *pOther );
	void Touch( CBaseEntity *pOther );
	void Touch_Impl( CBaseEntity *pOther );
	void EndTouch( CBaseEntity *pOther );
	void EndTouch_Impl( CBaseEntity *pOther );
	void StartBlocked( CBaseEntity *pOther );
	void StartBlocked_Impl( CBaseEntity *pOther ){}
	void Blocked( CBaseEntity *pOther );
	void Blocked_Impl( CBaseEntity *pOther );
	void EndBlocked( void );
	void EndBlocked_Impl( void ){}

	// Physics simulation
	void PhysicsSimulate( void );
	void PhysicsSimulate_Impl( void );

public:
	// HACKHACK:Get the trace_t from the last physics touch call (replaces the even-hackier global trace vars)
	static const trace_t &	GetTouchTrace( void );

	// FIXME: Should be private, but I can't make em private just yet
	void					PhysicsImpact( CBaseEntity *other, trace_t &trace );
 	void					PhysicsMarkEntitiesAsTouching( CBaseEntity *other, trace_t &trace );
	void					PhysicsMarkEntitiesAsTouchingEventDriven( CBaseEntity *other, trace_t &trace );
	void PhysicsTouchTriggers( const Vector *pPrevAbsOrigin = nullptr );
	void PhysicsTouchTriggers_Impl( const Vector *pPrevAbsOrigin = nullptr );
	 void			PhysicsLandedOnGround( float flFallingSpeed ) { return; }

	// Physics helper
	static void				PhysicsRemoveTouchedList( CBaseEntity *ent );
	static void				PhysicsNotifyOtherOfUntouch( CBaseEntity *ent, CBaseEntity *other );
	static void				PhysicsRemoveToucher( CBaseEntity *other, touchlink_t *link );

	groundlink_t			*AddEntityToGroundList( CBaseEntity *other );
	void					PhysicsStartGroundContact( CBaseEntity *pentOther );

	static void				PhysicsNotifyOtherOfGroundRemoval( CBaseEntity *ent, CBaseEntity *other );
	static void				PhysicsRemoveGround( CBaseEntity *other, groundlink_t *link );
	static void				PhysicsRemoveGroundList( CBaseEntity *ent );

	void					StartGroundContact( CBaseEntity *ground );
	void					EndGroundContact( CBaseEntity *ground );

	void					SetGroundChangeTime( float flTime );
	float					GetGroundChangeTime( void );

	// Remove this as ground entity for all object resting on this object
	void					WakeRestingObjects();
	bool					HasNPCsOnIt();

	void UpdateOnRemove( void );
	void UpdateOnRemove_Impl( void );
	 void			StopLoopingSounds( void ) {}

	// common member functions
	void					SUB_Remove( void );
	void					SUB_DoNothing( void );
	void					SUB_StartFadeOut( float delay = 10.0f, bool bNotSolid = true );
	void					SUB_StartFadeOutInstant();
	void					SUB_FadeOut ( void );
	void					SUB_Vanish( void );
	void					SUB_CallUseToggle( void ) { this->Use( this, this, USE_TOGGLE, 0 ); }
	void					SUB_PerformFadeOut( void );
	bool SUB_AllowedToFade( void );
	bool SUB_AllowedToFade_Impl( void );

	// change position, velocity, orientation instantly
	// passing NULL means no change
	void Teleport( const Vector *newPosition, const QAngle *newAngles, const Vector *newVelocity, bool bUseSlowHighAccuracyContacts = true );
	void Teleport_Impl( const Vector *newPosition, const QAngle *newAngles, const Vector *newVelocity, bool bUseSlowHighAccuracyContacts = true );
	// notify that another entity (that you were watching) was teleported
	void NotifySystemEvent( CBaseEntity *pNotify, notify_system_event_t eventType, const notify_system_event_params_t &params );
	void NotifySystemEvent_Impl( CBaseEntity *pNotify, notify_system_event_t eventType, const notify_system_event_params_t &params );

	int						ShouldToggle( USE_TYPE useType, int currentState );

	// UNDONE: Move these virtuals to CBaseCombatCharacter?
	void MakeTracer( const Vector &vecTracerSrc, const trace_t &tr, int iTracerType );
	void MakeTracer_Impl( const Vector &vecTracerSrc, const trace_t &tr, int iTracerType );
	 int	GetTracerAttachment( void );
	void FireBullets( const FireBulletsInfo_t &info );
	void DoImpactEffect( trace_t &tr, int nDamageType );
	void DoImpactEffect_Impl( trace_t &tr, int nDamageType ); // give shooter a chance to do a custom impact.

	// OLD VERSION! Use the struct version
	void FireBullets( int cShots, const Vector &vecSrc, const Vector &vecDirShooting,
		const Vector &vecSpread, float flDistance, int iAmmoType, int iTracerFreq = 4,
		int firingEntID = -1, int attachmentID = -1, float flDamage = 0,
		CBaseEntity *pAttacker = nullptr, bool bFirstShotAccurate = false, bool bPrimaryAttack = true );

	CBaseEntity * Respawn( void );
	CBaseEntity * Respawn_Impl( void ){ return nullptr; }

	// Method used to deal with attacks passing through triggers
	void TraceAttackToTriggers( const CTakeDamageInfo &info, const Vector& start, const Vector& end, const Vector& dir );

	// Do the bounding boxes of these two intersect?
	bool	Intersects( CBaseEntity *pOther );
	bool IsLockedByMaster( void );
	bool IsLockedByMaster_Impl( void ){ return false; }

	// Health accessors.
	 int		GetMaxHealth()  const	{ return m_iMaxHealth; }
	void	SetMaxHealth( int amt )	{ m_iMaxHealth = amt; }

	int		GetHealth() const		{ return m_iHealth; }
	void SetHealth( int amt );
	void SetHealth_Impl( int amt ){ m_iHealth = amt; }

	// Ugly code to lookup all functions to make sure they are in the table when set.
	// Turn this off in 64-bit builds because OSX-64 fails to compile.
	void ModifyOrAppendCriteria( AI_CriteriaSet& set );
	void ModifyOrAppendCriteria_Impl( AI_CriteriaSet& set );
	// this computes criteria that depend on the other criteria having been set.
	// needs to be done in a second pass because we may have multiple overrids for
	// a context before it all settles out.
	 void	ModifyOrAppendDerivedCriteria( AI_CriteriaSet& set ) {};
	void			AppendContextToCriteria( AI_CriteriaSet& set, const char *prefix = "" );
	void			DumpResponseCriteria( void );
protected:
	[[= ks::reflect::Key{ .name = "model", .global = true } ]] [[= ks::reflect::As{ FIELD_MODELNAME } ]] string_t		m_ModelName;

	[[= ks::reflect::Key{ .name = "is_autoaim_target" } ]] [[= ks::reflect::Net{} ]] ks::net::var< bool > m_bIsAutoaimTarget{ this };
private:
	friend class CAI_Senses;
	CBaseEntity	*m_pLink;// used for temporary link-list operations.

public:
	// variables promoted from edict_t
	[[= ks::reflect::Key{ .name = "target" } ]] string_t	m_target;

	// virtual functions used by a few classes

	// creates an entity of a specified class, by name
	static CBaseEntity *Create( const char *szName, const Vector &vecOrigin, const QAngle &vecAngles, CBaseEntity *pOwner = nullptr );
	static CBaseEntity *CreateNoSpawn( const char *szName, const Vector &vecOrigin, const QAngle &vecAngles, CBaseEntity *pOwner = nullptr );

	// Collision group accessors
	int				GetCollisionGroup() const;
	void			SetCollisionGroup( int collisionGroup );
	void			CollisionRulesChanged();

	// Damage accessors
	int GetDamageType() const;
	float GetDamage();
	float GetDamage_Impl(){ return 0; }
	void SetDamage(float flDamage);
	void SetDamage_Impl(float flDamage){}

	Vector EyePosition( void );
	Vector EyePosition_Impl( void );			// position of eyes
	const QAngle & EyeAngles( void );
	const QAngle & EyeAngles_Impl( void );		// Direction of eyes in world space
	const QAngle & LocalEyeAngles( void );
	const QAngle & LocalEyeAngles_Impl( void );	// Direction of eyes
	 Vector	EarPosition( void );			// position of ears
	void	EyePositionZOnly( Vector *pPosition );	// position of eyes, ignoring X and Y

	float GetDistanceToEntity( const CBaseEntity *other ) const; // Distance between GetAbsOrigins.

	// Const versions are intentionally not virtual so you don't have to override two versions.  The const one just
	// gets rid of const and then calls the virtual regular version.
	Vector	EyePosition( void ) const;			// position of eyes
	const QAngle &EyeAngles( void ) const;		// Direction of eyes in world space
	const QAngle &LocalEyeAngles( void ) const;	// Direction of eyes
	Vector	EarPosition( void ) const;			// position of ears

	Vector BodyTarget( const Vector &posSrc, bool bNoisy = true);
	Vector BodyTarget_Impl( const Vector &posSrc, bool bNoisy = true);		// position to shoot at
	 Vector	HeadTarget( const Vector &posSrc );
	void GetVectors(Vector* forward, Vector* right, Vector* up) const;

	 const Vector &GetViewOffset() const;
	 void SetViewOffset( const Vector &v );

	// NOTE: Setting the abs velocity in either space will cause a recomputation
	// in the other space, so setting the abs velocity will also set the local vel
	void			SetLocalVelocity( const Vector &vecVelocity );
	void			ApplyLocalVelocityImpulse( const Vector &vecImpulse );
	void			SetAbsVelocity( const Vector &vecVelocity );
	void			ApplyAbsVelocityImpulse( const Vector &vecImpulse );
	void			ApplyLocalAngularVelocityImpulse( const AngularImpulse &angImpulse );
	const Vector&	ScriptGetLocalAngularVelocity( void );
	void			ScriptSetLocalAngularVelocity( float pitchVel, float yawVel, float rollVel );

	const Vector&	GetAbsVelocity( ) const;

	// NOTE: Setting the abs velocity in either space will cause a recomputation
	// in the other space, so setting the abs velocity will also set the local vel
	void			SetLocalAngularVelocity( const QAngle &vecAngVelocity );

	// FIXME: While we're using (dPitch, dYaw, dRoll) as our local angular velocity
	// representation, we can't actually solve this problem
//	void			SetAbsAngularVelocity( const QAngle &vecAngVelocity );
//	const QAngle&	GetAbsAngularVelocity( ) const;


	Vector GetSmoothedVelocity( void );
	Vector GetSmoothedVelocity_Impl( void );

	// FIXME: Figure out what to do about this
	void GetVelocity(Vector *vVelocity, AngularImpulse *vAngVelocity = nullptr);
	void GetVelocity_Impl(Vector *vVelocity, AngularImpulse *vAngVelocity = nullptr);

	 float	GetFriction( void ) const;
	void			SetFriction( float flFriction );

	// Mechanism for overriding friction for a short duration
	void			OverrideFriction( float duration, float friction );

	bool FVisible( CBaseEntity *pEntity, int traceMask = MASK_BLOCKLOS, CBaseEntity **ppBlocker = nullptr );
	bool FVisible_Impl( CBaseEntity *pEntity, int traceMask = MASK_BLOCKLOS, CBaseEntity **ppBlocker = nullptr );
	bool FVisible( const Vector &vecTarget, int traceMask = MASK_BLOCKLOS, CBaseEntity **ppBlocker = nullptr );
	bool FVisible_Impl( const Vector &vecTarget, int traceMask = MASK_BLOCKLOS, CBaseEntity **ppBlocker = nullptr );

	 bool CanBeSeenBy( CAI_BaseNPC *pNPC ) { return true; } // allows entities to be 'invisible' to NPC senses.

	// This function returns a value that scales all damage done by this entity.
	// Use CDamageModifier to hook in damage modifiers on a guy.
	 float			GetAttackDamageScale( CBaseEntity *pVictim );
	// This returns a value that scales all damage done to this entity
	// Use CDamageModifier to hook in damage modifiers on a guy.
	 float			GetReceivedDamageScale( CBaseEntity *pAttacker );

 	void					SetCheckUntouch( bool check );
	bool					GetCheckUntouch() const;

	void					SetGroundEntity( CBaseEntity *ground );
	CBaseEntity				*GetGroundEntity( void );
	CBaseEntity				*GetGroundEntity( void ) const { return const_cast<CBaseEntity *>(this)->GetGroundEntity(); }
	 void			OnGroundChanged( CBaseEntity *oldGround, CBaseEntity *newGround ) {}

	// Gets the velocity we impart to a player standing on us
	void GetGroundVelocityToApply( Vector &vecGroundVel );
	void GetGroundVelocityToApply_Impl( Vector &vecGroundVel ){ vecGroundVel = vec3_origin; }


	bool PhysicsSplash( const Vector &centerPoint, const Vector &normal, float rawSpeed, float scaledSpeed );
	bool PhysicsSplash_Impl( const Vector &centerPoint, const Vector &normal, float rawSpeed, float scaledSpeed ){ return false; }
	void Splash();
	void Splash_Impl(){}

	void					ClearSolidFlags( void );
	void					RemoveSolidFlags( int flags );
	void					AddSolidFlags( int flags );
	bool					IsSolidFlagSet( int flagMask ) const;
	void				 	SetSolidFlags( int flags );
	bool					IsSolid() const;

	void					SetModelName( string_t name );

	model_t					*GetModel( void );

	void					SetAIAddOn( string_t name );

	// These methods return a *world-aligned* box relative to the absorigin of the entity.
	// This is used for collision purposes and is *not* guaranteed
	// to surround the entire entity's visual representation
	// NOTE: It is illegal to ask for the world-aligned bounds for
	// SOLID_BSP objects
	const Vector&			WorldAlignMins( ) const;
	const Vector&			WorldAlignMaxs( ) const;

	// This defines collision bounds in OBB space
	void					SetCollisionBounds( const Vector& mins, const Vector &maxs );
	const Vector&			ScriptGetBoundingMins( void );
	const Vector&			ScriptGetBoundingMaxs( void );

	// NOTE: The world space center *may* move when the entity rotates.
	const Vector& WorldSpaceCenter( ) const;
	const Vector& WorldSpaceCenter_Impl( ) const;
 	const Vector&			WorldAlignSize( ) const;

	// Returns a radius of a sphere
	// *centered at the world space center* bounding the collision representation
	// of the entity. NOTE: The world space center *may* move when the entity rotates.
	float					BoundingRadius() const;
	bool					IsPointSized() const;

	// NOTE: Setting the abs origin or angles will cause the local origin + angles to be set also
	void					SetAbsOrigin( const Vector& origin );
	void					SetAbsAngles( const QAngle& angles );

	// Origin and angles in local space ( relative to parent )
	// NOTE: Setting the local origin or angles will cause the abs origin + angles to be set also
	void					SetLocalOrigin( const Vector& origin );

	void					SetLocalAngles( const QAngle& angles );

	void					SetElasticity( float flElasticity );
	float					GetElasticity( void ) const;

	void					SetShadowCastDistance( float flDistance );
	float					GetShadowCastDistance( void ) const;
	void					SetShadowCastDistance( float flDesiredDistance, float flDelay );

	float					GetLocalTime( void ) const;
	void					IncrementLocalTime( float flTimeDelta );
	float					GetMoveDoneTime( ) const;
	void					SetMoveDoneTime( float flTime );

	// Cell position
	void					SetCellBits( int cellbits = CELL_BASEENTITY_ORIGIN_CELL_BITS );
	void					UpdateCell();

	static void SendProxy_CellX( const SendProp *pProp, const void *pStruct, const void *pData, DVariant *pOut, int iElement, int objectID);
	static void SendProxy_CellY( const SendProp *pProp, const void *pStruct, const void *pData, DVariant *pOut, int iElement, int objectID);
	static void SendProxy_CellZ( const SendProp *pProp, const void *pStruct, const void *pData, DVariant *pOut, int iElement, int objectID);
	static void SendProxy_CellOrigin( const SendProp *pProp, const void *pStruct, const void *pData, DVariant *pOut, int iElement, int objectID );
	static void SendProxy_CellOriginXY( const SendProp *pProp, const void *pStruct, const void *pData, DVariant *pOut, int iElement, int objectID );
	static void SendProxy_CellOriginZ( const SendProp *pProp, const void *pStruct, const void *pData, DVariant *pOut, int iElement, int objectID );

	// Used by the PAS filters to ask the entity where in world space the sounds it emits come from.
	// This is used right now because if you have something sitting on an incline, using our axis-aligned
	// bounding boxes can return a position in solid space, so you won't hear sounds emitted by the object.
	// For now, we're hacking around it by moving the sound emission origin up on certain objects like vehicles.
	//
	// When OBBs get in, this can probably go away.
	 Vector			GetSoundEmissionOrigin() const;


	// Sets the local position from a transform
	void					SetLocalTransform( const matrix3x4_t &localTransform );

	// See CSoundEmitterSystem
	// Will return the sound guid. If negative, the guid is unknown (call may be successful or not). 0 if the sound was not emitted. Positive if the guid is valid.
	int						EmitSound( const char *soundname, float soundtime = 0.0f, float *duration = nullptr );  // Override for doing the general case of CPASAttenuationFilter filter( this ), and EmitSound( filter, entindex(), etc. );
	int						EmitSound( const char *soundname, HSOUNDSCRIPTHASH& handle, float soundtime = 0.0f, float *duration = nullptr );  // Override for doing the general case of CPASAttenuationFilter filter( this ), and EmitSound( filter, entindex(), etc. );
	void					ScriptEmitSound( const char *soundname );
	void					ScriptStopSound( const char *soundname );
	float					ScriptSoundDuration( const char *soundname, const char *actormodel );
	void					StopSound( const char *soundname );
	void					StopSound( const char *soundname, HSOUNDSCRIPTHASH& handle );
	void					GenderExpandString( char const *in, char *out, int maxlen );

	void					SetPendingTeamNum( int nTeamID );

	void UpdateLastMadeNoiseTime( const char* pszSoundName = nullptr );

	static float GetSoundDuration( const char *soundname, char const *actormodel );

	static bool	GetParametersForSound( const char *soundname, CSoundParameters &params, char const *actormodel );
	static bool	GetParametersForSound( const char *soundname, HSOUNDSCRIPTHASH& handle, CSoundParameters &params, char const *actormodel );

	static int EmitSound( IRecipientFilter& filter, int iEntIndex, const char *soundname, const Vector *pOrigin = nullptr, float soundtime = 0.0f, float *duration = nullptr );
	static int EmitSound( IRecipientFilter& filter, int iEntIndex, const char *soundname, HSOUNDSCRIPTHASH& handle, const Vector *pOrigin = nullptr, float soundtime = 0.0f, float *duration = nullptr );
	static void StopSound( int iEntIndex, const char *soundname );
	static soundlevel_t LookupSoundLevel( const char *soundname );
	static soundlevel_t LookupSoundLevel( const char *soundname, HSOUNDSCRIPTHASH& handle );

	static int EmitSound( IRecipientFilter& filter, int iEntIndex, const EmitSound_t & params );
	static int EmitSound( IRecipientFilter& filter, int iEntIndex, const EmitSound_t & params, HSOUNDSCRIPTHASH& handle );

	static void StopSound( int iEntIndex, int iChannel, const char *pSample, bool bIsStoppingSpeakerSound = false );

	static void EmitAmbientSound( int entindex, const Vector& origin, const char *soundname, int flags = 0, float soundtime = 0.0f, float *duration = nullptr );

	// keep track of other-player audible sounds.
	[[= ks::reflect::Net{ .bits = 32 } ]] ks::net::var< float > m_flLastMadeNoiseTime{ this };

	// These files need to be listed in scripts/game_sounds_manifest.txt
	static HSOUNDSCRIPTHASH PrecacheScriptSound( const char *soundname );
	static void PrefetchScriptSound( const char *soundname );
	void VScriptPrecacheScriptSound( const char *soundname );

	// For each client who appears to be a valid recipient, checks the client has disabled CC and if so, removes them from
	//  the recipient list.
	static void RemoveRecipientsIfNotCloseCaptioning( CRecipientFilter& filter );
	static void EmitCloseCaption( IRecipientFilter& filter, int entindex, char const *token, std::vector< Vector >& soundorigins, float duration, bool warnifmissing = false );
	static void	EmitSentenceByIndex( IRecipientFilter& filter, int iEntIndex, int iChannel, int iSentenceIndex,
		float flVolume, soundlevel_t iSoundlevel, int iFlags = 0, int iPitch = PITCH_NORM,
		const Vector *pOrigin = nullptr, const Vector *pDirection = nullptr, bool bUpdatePositions = true, float soundtime = 0.0f );

	static bool IsPrecacheAllowed();
	static void SetAllowPrecache( bool allow );

	static bool m_bAllowPrecache;

	static bool IsSimulatingOnAlternateTicks();

//	void Relink() {}

public:

	// VPHYSICS Integration -----------------------------------------------
	//
	// --------------------------------------------------------------------
	// UNDONE: Move to IEntityVPhysics? or VPhysicsProp() ?
	// Called after spawn, and in the case of self-managing objects, after load
	bool CreateVPhysics();
	bool CreateVPhysics_Impl();

	// Convenience routines to init the vphysics simulation for this object.
	// This creates a static object.  Something that behaves like world geometry - solid, but never moves
	IPhysicsObject *VPhysicsInitStatic( void );

	// This creates a normal vphysics simulated object - physics determines where it goes (gravity, friction, etc)
	// and the entity receives updates from vphysics.  SetAbsOrigin(), etc do not affect the object!
	IPhysicsObject *VPhysicsInitNormal( SolidType_t solidType, int nSolidFlags, bool createAsleep, solid_t *pSolid = nullptr );

	// This creates a vphysics object with a shadow controller that follows the AI
	// Move the object to where it should be and call UpdatePhysicsShadowToCurrentPosition()
	IPhysicsObject *VPhysicsInitShadow( bool allowPhysicsMovement, bool allowPhysicsRotation, solid_t *pSolid = nullptr );

	// Force a non-solid (ie. solid_trigger) physics object to collide with other entities.
	bool ForceVPhysicsCollide( CBaseEntity *pEntity );
	bool ForceVPhysicsCollide_Impl( CBaseEntity *pEntity ){ return false; }

private:
	// called by all vphysics inits
	bool			VPhysicsInitSetup();
public:

	void			VPhysicsSetObject( IPhysicsObject *pPhysics );
	// destroy and remove the physics object for this entity
	void VPhysicsDestroyObject( void );
	void VPhysicsDestroyObject_Impl( void );
	void			VPhysicsSwapObject( IPhysicsObject *pSwap );

	void VPhysicsUpdate( IPhysicsObject *pPhysics );
	void VPhysicsUpdate_Impl( IPhysicsObject *pPhysics );
	void			VPhysicsUpdatePusher( IPhysicsObject *pPhysics );

	// react physically to damage (called from CBaseEntity::OnTakeDamage() by default)
	 int		VPhysicsTakeDamage( const CTakeDamageInfo &info );
	void VPhysicsShadowCollision( int index, gamevcollisionevent_t *pEvent );
	void VPhysicsShadowCollision_Impl( int index, gamevcollisionevent_t *pEvent );
	void VPhysicsShadowUpdate( IPhysicsObject *pPhysics );
	void VPhysicsShadowUpdate_Impl( IPhysicsObject *pPhysics ){}
	void VPhysicsCollision( int index, gamevcollisionevent_t *pEvent );
	void VPhysicsCollision_Impl( int index, gamevcollisionevent_t *pEvent );
	void VPhysicsFriction( IPhysicsObject *pObject, float energy, int surfaceProps, int surfacePropsHit );
	void VPhysicsFriction_Impl( IPhysicsObject *pObject, float energy, int surfaceProps, int surfacePropsHit );

	// update the shadow so it will coincide with the current AI position at some time
	// in the future (or 0 for now)
	void UpdatePhysicsShadowToCurrentPosition( float deltaTime );
	int VPhysicsGetObjectList( IPhysicsObject **pList, int listMax );
	int VPhysicsGetObjectList_Impl( IPhysicsObject **pList, int listMax );
	 bool	VPhysicsIsFlesh( void );
	// --------------------------------------------------------------------

public:
	// The player drives simulation of this entity
	void					SetPlayerSimulated( CBasePlayer *pOwner );
	void					UnsetPlayerSimulated( void );
	bool					IsPlayerSimulated( void ) const;
	CBasePlayer				*GetSimulatingPlayer( void );
	// FIXME: Make these private!
	void					PhysicsCheckForEntityUntouch( void );
 	bool					PhysicsRunThink( thinkmethods_t thinkMethod = THINK_FIRE_ALL_FUNCTIONS );
	bool					PhysicsRunSpecificThink( int nContextIndex, BASEPTR thinkFunc );
	bool					PhysicsTestEntityPosition( CBaseEntity **ppEntity = nullptr );
	void					PhysicsPushEntity( const Vector& push, trace_t *pTrace );
	bool					PhysicsCheckWater( void );
	void					PhysicsCheckWaterTransition( void );
	void					PhysicsStepRecheckGround();
	// Computes the water level + type
	void					UpdateWaterState();
	bool					IsEdictFree() const { return edict()->IsFree(); }
	 bool			CanPushEntity( CBaseEntity *other ) const {return true;}	//Any special reason we can't push this other thing while moving?

	// Callbacks for the physgun/cannon picking up an entity
	CBasePlayer * HasPhysicsAttacker( float dt );
	CBasePlayer * HasPhysicsAttacker_Impl( float dt ){ return nullptr; }

	// UNDONE: Make this data?
	unsigned int PhysicsSolidMaskForEntity( void ) const;
	unsigned int PhysicsSolidMaskForEntity_Impl( void ) const;

	// Computes the abs position of a point specified in local space
	void					ComputeAbsPosition( const Vector &vecLocalPosition, Vector *pAbsPosition );

	// Computes the abs position of a direction specified in local space
	void					ComputeAbsDirection( const Vector &vecLocalDirection, Vector *pAbsDirection );

	void					SetPredictionEligible( bool canpredict );

	// Precache model sounds + particles
	static void PrecacheModelComponents( int nModelIndex );
	static void PrecacheSoundHelper( const char *pName );

protected:
	// Invalidates the abs state of all children
	void					InvalidatePhysicsRecursive( int nChangeFlags );

	int						PhysicsClipVelocity (const Vector& in, const Vector& normal, Vector& out, float overbounce );
	void					PhysicsRelinkChildren( float dt );

	// Performs the collision resolution for fliers.
	void					PerformFlyCollisionResolution( trace_t &trace, Vector &move );
	void					ResolveFlyCollisionBounce( trace_t &trace, Vector &vecVelocity, float flMinTotalElasticity = 0.0f );
	void					ResolveFlyCollisionSlide( trace_t &trace, Vector &vecVelocity );
	void ResolveFlyCollisionCustom( trace_t &trace, Vector &vecVelocity );
public: void ResolveFlyCollisionCustom_Impl( trace_t &trace, Vector &vecVelocity );
protected:

private:
	// Physics-related private methods
	void					PhysicsStep( void );
	void					PhysicsPusher( void );
	void					PhysicsNone( void );
	void					PhysicsNoclip( void );
	void					PhysicsStepRunTimestep( float timestep );
	void					PhysicsToss( void );
	void					PhysicsCustom( void );
	void					PerformPush( float movetime );

	// Simulation in local space of rigid children
	void					PhysicsRigidChild( void );

	// Computes the base velocity
	void					UpdateBaseVelocity( void );

	// Implement this if you use MOVETYPE_CUSTOM
	 void			PerformCustomPhysics( Vector *pNewPosition, Vector *pNewVelocity, QAngle *pNewAngles, QAngle *pNewAngVelocity );

	void					PhysicsDispatchThink( BASEPTR thinkFunc );

	touchlink_t				*PhysicsMarkEntityAsTouched( CBaseEntity *other );
	void					PhysicsTouch( CBaseEntity *pentOther );
	void					PhysicsStartTouch( CBaseEntity *pentOther );

	CBaseEntity				*PhysicsPushMove( float movetime );
	CBaseEntity				*PhysicsPushRotate( float movetime );

	CBaseEntity				*PhysicsCheckRotateMove( rotatingpushmove_t &rotPushmove, CBaseEntity **pPusherList, int pusherListCount );
	CBaseEntity				*PhysicsCheckPushMove( const Vector& move, CBaseEntity **pPusherList, int pusherListCount );
	int						PhysicsTryMove( float flTime, trace_t *steptrace );

	void					PhysicsCheckVelocity( void );
	void					PhysicsAddHalfGravity( float timestep );
	void					PhysicsAddGravityMove( Vector &move );

	void					CalcAbsoluteVelocity();
	void					CalcAbsoluteAngularVelocity();

	// Checks a sweep without actually performing the move
	void					PhysicsCheckSweep( const Vector& vecAbsStart, const Vector &vecAbsDelta, trace_t *pTrace );

	// Computes new angles based on the angular velocity
	void					SimulateAngles( float flFrameTime );

	void					CheckStepSimulationChanged();
	// Run regular think and latch off angle/origin changes so we can interpolate them on the server to fake simulation
	void					StepSimulationThink( float dt );

	// Compute network origin
private:
	void					ComputeStepSimulationNetwork( StepSimulationData *step );

public:
	bool					UseStepSimulationNetworkOrigin( const Vector **out_v, int cell[3] = nullptr ); // cell should be a 3 int array
	bool					UseStepSimulationNetworkAngles( const QAngle **out_a );

public:
	// Add a discontinuity to a step
	bool					AddStepDiscontinuity( float flTime, const Vector &vecOrigin, const QAngle &vecAngles );
	int						GetFirstThinkTick();	// get first tick thinking on any context
	void					RebaseThinkTicks( bool bMakeDeltas );	// Rebase all the think times as deltas or from deltas to current ticks
private:
	// origin and angles to use in step calculations
	public:
	Vector GetStepOrigin( void ) const;
	Vector GetStepOrigin_Impl( void ) const;
private:
	public:
	QAngle GetStepAngles( void ) const;
	QAngle GetStepAngles_Impl( void ) const;
private:

	// These set entity flags (EFL_*) to help optimize queries
	void					CheckHasThinkFunction( bool isThinkingHint = false );
	void					CheckHasGamePhysicsSimulation();
	bool					WillThink();
	bool					WillSimulateGamePhysics();

	friend class CPushBlockerEnum;

	// Sets/Gets the next think based on context index
	void SetNextThink( int nContextIndex, float thinkTime );
	void SetLastThink( int nContextIndex, float thinkTime );
	float GetNextThink( int nContextIndex ) const;
	int	GetNextThinkTick( int nContextIndex ) const;

	// Shot statistics

protected:
	// Handle shot entering water
	bool HandleShotImpactingWater( const FireBulletsInfo_t &info, const Vector &vecEnd, TraceFilterView pTraceFilter, Vector *pVecTracerDest );

	// Handle shot entering water
	void HandleShotImpactingGlass( const FireBulletsInfo_t &info, const trace_t &tr, const Vector &vecDir, TraceFilterView pTraceFilter );

	// Should we draw bubbles underwater?
	bool ShouldDrawUnderwaterBulletBubbles();

	// Computes the tracer start position
	void ComputeTracerStartPosition( const Vector &vecShotSrc, Vector *pVecTracerStart );

	// Computes the tracer start position
	void CreateBubbleTrailTracer( const Vector &vecShotSrc, const Vector &vecShotEnd, const Vector &vecShotDir );

	 bool ShouldDrawWaterImpacts() { return true; }

private:
	// Changes shadow cast distance over time
	void ShadowCastDistThink( );

public:
	// was pev->renderfx
	[[= ks::reflect::Key{ .name = "renderfx" } ]] [[= ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED } ]] ks::net::var< unsigned char > m_nRenderFX{ this };
	// was pev->rendermode
	[[= ks::reflect::Key{ .name = "rendermode" } ]] [[= ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED } ]] ks::net::var< unsigned char > m_nRenderMode{ this };
	[[= ks::reflect::Key{ .name = "modelindex", .global = true } ]] [[= ks::reflect::Net{ .enc = ks::reflect::WireEnc::ModelIndex } ]] ks::net::var< short > m_nModelIndex{ this };
	// was pev->rendercolor
	[[= ks::reflect::Key{ .name = "rendercolor" } ]] [[= ks::reflect::Net{ .bits = 32, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Proxy<SendProxy_Color32ToInt32, ks::reflect::WireSide::Send>{} ]] ks::net::color<> m_clrRender{ this };

protected:
	// Which frame did I simulate?

protected:
	// was pev->flags

	[[= ks::reflect::Net{} ]] ks::net::var< string_t > m_iName{ this }; // name used to identify this entity

	// Damage modifiers

	EHANDLE m_pParent;  // for movement hierarchy
	byte	m_nTransmitStateOwnedCounter;
	[[= ks::reflect::Net{ .bits = NUM_PARENTATTACHMENT_BITS, .flags = SPROP_UNSIGNED } ]] ks::net::var< unsigned char > m_iParentAttachment{ this }; // 0 if we're relative to the parent's absorigin and absangles.

	// Our immediate parent in the movement hierarchy.
	// FIXME: clarify m_pParent vs. m_pMoveParent
	[[= ks::reflect::Net{ .wire = "moveparent" } ]] ks::net::handle< CBaseEntity > m_hMoveParent{ this };
	// cached child list
	EHANDLE m_hMoveChild;
	// generated from m_pMoveParent
	EHANDLE m_hMovePeer;

	friend class CCollisionProperty;
	friend class CServerNetworkProperty;
	[[= ks::reflect::Net{} ]] ks::net::embedded< CCollisionProperty > m_Collision{ this };

	[[= ks::reflect::Net{} ]] ks::net::handle< CBaseEntity > m_hOwnerEntity{ this };	// only used to point to an edict it won't collide with

	[[= ks::reflect::Key{ .name = "CollisionGroup" } ]] [[= ks::reflect::Net{ .bits = 5, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_CollisionGroup{ this };		// used to cull collision tests

	// Sets water type + level for physics objects
	unsigned char	m_nWaterTouch;
	unsigned char	m_nSlimeTouch;
	float			m_flNavIgnoreUntilTime;


	// Velocity of the thing we're standing on (world space)

	// Global velocity

	// Local angular velocity

	// Global angular velocity
//	QAngle			m_vecAbsAngVelocity;

	// local coordinate frame of entity

	// was pev->friction
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_COORD } ]] ks::net::var< float > m_flElasticity{ this };
	// was pev->ltime
	[[= ks::reflect::Key{ .name = "ltime" } ]] float			m_flLocalTime;
	// local time at the beginning of this frame
	float			m_flVPhysicsUpdateLocalTime;
	// local time the movement has ended
	float			m_flMoveDoneTime;

	// A counter to help quickly build a list of potentially pushed objects for physics
	int				m_nPushEnumCount;


	// Physics state
	EHANDLE			m_pBlocker;

	//Adrian
	[[= ks::reflect::Key{ .name = "texframeindex" } ]] [[= ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED } ]] ks::net::var< unsigned char > m_iTextureFrameIndex{ this };

	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bSimulatedEveryTick{ this };
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bAnimatedEveryTick{ this };
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bAlternateSorting{ this };

	[[= ks::reflect::Key{ .name = "mincpulevel" } ]] [[= ks::reflect::Net{ .bits = CPU_LEVEL_BIT_COUNT, .flags = SPROP_UNSIGNED } ]] ks::net::var< unsigned char > m_nMinCPULevel{ this };
	[[= ks::reflect::Key{ .name = "maxcpulevel" } ]] [[= ks::reflect::Net{ .bits = CPU_LEVEL_BIT_COUNT, .flags = SPROP_UNSIGNED } ]] ks::net::var< unsigned char > m_nMaxCPULevel{ this };
	[[= ks::reflect::Key{ .name = "mingpulevel" } ]] [[= ks::reflect::Net{ .bits = GPU_LEVEL_BIT_COUNT, .flags = SPROP_UNSIGNED } ]] ks::net::var< unsigned char > m_nMinGPULevel{ this };
	[[= ks::reflect::Key{ .name = "maxgpulevel" } ]] [[= ks::reflect::Net{ .bits = GPU_LEVEL_BIT_COUNT, .flags = SPROP_UNSIGNED } ]] ks::net::var< unsigned char > m_nMaxGPULevel{ this };

public:
	// was pev->speed
	[[= ks::reflect::Key{ .name = "globalname", .global = true } ]] string_t m_iGlobalname; // identifier for carrying entity across level transitions
	[[= ks::reflect::Key{ .name = "parentname" } ]] string_t m_iParent;	// the name of the entities parent; linked into m_pParent during Activate()

	// This comes from the "id" key/value that Hammer adds to entities.
	// It is used by Foundry to match up live (engine) entities with Hammer entities.
	[[= ks::reflect::Key{ .name = "hammerid" } ]] int		m_iHammerID; // Hammer unique edit id number
	[[= ks::reflect::Key{ .name = "speed" } ]] float		m_flSpeed;
	[[= ks::reflect::Key{ .name = "max_health" } ]] ks::net::var< int, ks::net::for_derived > m_iMaxHealth{ this }; // CBaseEntity doesn't care about changes to this variable, but there are derived classes that do.
	[[= ks::reflect::Key{ .name = "health" } ]] ks::net::var< int, ks::net::for_derived > m_iHealth{ this };
	// Damage filtering
	[[= ks::reflect::Key{ .name = "damagefilter" } ]] string_t	m_iszDamageFilterName;	// The name of the entity to use as our damage filter.
	EHANDLE		m_hDamageFilter;		// The entity that controls who can damage us.

	void (CBaseEntity ::*m_pfnTouch)( CBaseEntity *pOther );
	void (CBaseEntity ::*m_pfnUse)( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );
	void (CBaseEntity ::*m_pfnBlocked)( CBaseEntity *pOther );

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Winvalid-offsetof"
	static uint GetOriginPrefetchOffset() { return __builtin_offsetof(CBaseEntity,m_vecAbsOrigin); }
#pragma GCC diagnostic pop
	ks::net::var< bool, ks::net::for_derived > m_bClientSideRagdoll{ this };
	ks::net::var< char, ks::net::for_derived > m_lifeState{ this };
	ks::net::var< char, ks::net::for_derived > m_takedamage{ this };

private:
	ks::net::var< bool > m_bIsPlayerSimulated{ this };
	// Player who is driving my simulation
	ks::net::handle< CBasePlayer > m_hPlayerSimulationOwner{ this };
	// User outputs. Fired when the "FireInputX" input is triggered.
	[[= ks::reflect::Key{ .name = "OnUser1" } ]] COutputEvent m_OnUser1;
	[[= ks::reflect::Key{ .name = "OnUser2" } ]] COutputEvent m_OnUser2;
	[[= ks::reflect::Key{ .name = "OnUser3" } ]] COutputEvent m_OnUser3;
	[[= ks::reflect::Key{ .name = "OnUser4" } ]] COutputEvent m_OnUser4;

	COutputEvent m_OnKilled;

	// We cache the cell width for convenience
	int m_cellwidth;

	[[= ks::reflect::Net{ .bits = MINIMUM_BITS_NEEDED( 32 ), .flags = SPROP_UNSIGNED, .priority = SENDPROP_CELL_INFO_PRIORITY } ]] ks::net::var< int > m_cellbits{ this };

	// Cell of the current origin
//	CNetworkArray( int, m_cellXY, 2 );
	[[= ks::reflect::Net{ .bits = CELL_COUNT_BITS( CELL_BASEENTITY_ORIGIN_CELL_BITS ), .flags = SPROP_UNSIGNED, .priority = SENDPROP_CELL_INFO_PRIORITY } ]] [[= ks::reflect::Proxy<CBaseEntity::SendProxy_CellX, ks::reflect::WireSide::Send>{} ]] ks::net::var< int > m_cellX{ this };
	[[= ks::reflect::Net{ .bits = CELL_COUNT_BITS( CELL_BASEENTITY_ORIGIN_CELL_BITS ), .flags = SPROP_UNSIGNED, .priority = SENDPROP_CELL_INFO_PRIORITY } ]] [[= ks::reflect::Proxy<CBaseEntity::SendProxy_CellY, ks::reflect::WireSide::Send>{} ]] ks::net::var< int > m_cellY{ this };
	[[= ks::reflect::Net{ .bits = CELL_COUNT_BITS( CELL_BASEENTITY_ORIGIN_CELL_BITS ), .flags = SPROP_UNSIGNED, .priority = SENDPROP_CELL_INFO_PRIORITY } ]] [[= ks::reflect::Proxy<CBaseEntity::SendProxy_CellZ, ks::reflect::WireSide::Send>{} ]] ks::net::var< int > m_cellZ{ this };

	// The class-level reflection annotations sit here, after every proxy they name.
	[[= ks::reflect::NetTable{ .name = "DT_AnimTimeMustBeFirst", .base = false } ]]
	[[= ks::reflect::NetTable{ .name = "DT_BaseEntity", .base = false } ]]
	[[= ks::reflect::SubTable<"AnimTimeMustBeFirst", &DT_AnimTimeMustBeFirst::g_SendTable,
	SendProxy_ClientSideAnimation, true>{} ]]
	[[= ks::reflect::KeyFrom<"m_vecAngVelocity", ks::reflect::Key{ .name = "avelocity" } >{} ]]
	[[= ks::reflect::KeyFrom<"m_flGravity", ks::reflect::Key{ .name = "gravity" } >{} ]]
	[[= ks::reflect::KeyFrom<"m_MoveType", ks::reflect::Key{ .name = "MoveType" } >{} ]]
	[[= ks::reflect::From<"m_MoveType", ks::reflect::Net{ .bits = MOVETYPE_MAX_BITS, .flags = SPROP_UNSIGNED, .wire = "movetype" } >{} ]]
	[[= ks::reflect::From<"m_MoveCollide", ks::reflect::Net{ .bits = MOVECOLLIDE_MAX_BITS, .flags = SPROP_UNSIGNED, .wire = "movecollide" } >{} ]]
	[[= ks::reflect::From<"m_vecOrigin", ks::reflect::Net{ .bits = CELL_BASEENTITY_ORIGIN_CELL_BITS, .flags = SENDPROP_VECORIGIN_FLAGS, .enc = ks::reflect::WireEnc::Vector }, &CBaseEntity::SendProxy_CellOrigin>{} ]]
	[[= ks::reflect::From<"m_angRotation", ks::reflect::Net{ .bits = SENDPROP_ANGROTATION_DEFAULT_BITS, .flags = SPROP_CHANGES_OFTEN, .enc = ks::reflect::WireEnc::QAngles }, &SendProxy_Angles>{} ]]
	[[= ks::reflect::KeyFrom<"m_nWaterLevel", ks::reflect::Key{ .name = "waterlevel" } >{} ]]
	[[= ks::reflect::KeyFrom<"m_vecBaseVelocity", ks::reflect::Key{ .name = "basevelocity" } >{} ]]
	[[= ks::reflect::KeyFrom<"m_flFriction", ks::reflect::Key{ .name = "friction" } >{} ]]
	[[= ks::reflect::KeyFrom<"m_vecVelocity", ks::reflect::Key{ .name = "velocity" } >{} ]]
	[[= ks::reflect::KeyFrom<"m_vecViewOffset", ks::reflect::Key{ .name = "view_ofs" } >{} ]]
	static constexpr bool ks_class = true;

	// was pev->view_ofs ( FIXME:  Move somewhere up the hierarch, CBaseAnimating, etc. )

	CBaseEntity	**		m_ppListByClassHead;	// head slot of this classname's list in g_EntsByClassname
	CBaseEntity	*		m_pPrevByClass;
	CBaseEntity	*		m_pNextByClass;
	// So it can get at the physics methods
	friend class CCollisionEvent;

	// Team handling
	[[= ks::reflect::Key{ .name = "TeamNum", .input = true } ]] int			m_iInitialTeamNum;		// Team number of this entity's team read from file
	[[= ks::reflect::Key{ .name = "teamnumber" } ]] [[= ks::reflect::Net{ .bits = TEAMNUM_NUM_BITS } ]] ks::net::var< int > m_iTeamNum{ this };				// Team number of this entity's team.
	[[= ks::reflect::Key{ .name = "pendingteamnumber" } ]] [[= ks::reflect::Net{ .bits = TEAMNUM_NUM_BITS } ]] ks::net::var< int > m_iPendingTeamNum{ this };				// Team number of this entity's pending team.

protected:
	// FIXME: Make this private! Still too many references to do so...
	[[= ks::reflect::Key{ .name = "spawnflags" } ]] ks::net::var< int > m_spawnflags{ this };
	[[= ks::reflect::Key{ .name = "addon" } ]] string_t		m_AIAddOn;
	// was pev->gravity;
	[[= ks::reflect::Net{} ]] ks::net::handle< CBaseEntity > m_hEffectEntity{ this };	// Fire/Dissolve entity.
	[[= ks::reflect::Key{ .name = "fademindist", .input = true } ]] [[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_fadeMinDist{ this };	// Point at which fading is absolute
	[[= ks::reflect::Key{ .name = "fademaxdist", .input = true } ]] [[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_fadeMaxDist{ this };	// Point at which fading is inactive
	[[= ks::reflect::Key{ .name = "fadescale" } ]] [[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_flFadeScale{ this };	// Scale applied to min / max
	[[= ks::reflect::Key{ .name = "shadowcastdist" } ]] [[= ks::reflect::Net{ .bits = 12, .flags = SPROP_UNSIGNED } ]] ks::net::var< float > m_flShadowCastDistance{ this };
	float		m_flDesiredShadowCastDistance;

// Methods shared by client and server
public:
	void							SetSize( const Vector &vecMin, const Vector &vecMax ); // UTIL_SetSize( this, mins, maxs );
	static int						PrecacheModel( const char *name, bool bPreload = true );
	static bool						PrecacheSound( const char *name );
	static void						PrefetchSound( const char *name );
	void							Remove( ); // UTIL_Remove( this );

	void							SetNetworkQuantizeOriginAngAngles( bool bQuantize );

	// Default implementation, assumes SPROP_COORD precision and default CBaseEntity SendPropQAngles!!!
	void							NetworkQuantize( Vector &org, QAngle &angles );

	bool							ShouldLagCompensate() const;

private:

	// This is a random seed used by the networking code to allow client - side prediction code
	//  randon number generators to spit out the same random numbers on both sides for a particular
	//  usercmd input.
	static int						m_nPredictionRandomSeed;
	static int						m_nPredictionRandomSeedServer;
	static CBasePlayer				*m_pPredictionPlayer;

	// FIXME: Make hierarchy a member of CBaseEntity
	// or a contained private class...
	friend void UnlinkChild( CBaseEntity *pParent, CBaseEntity *pChild );
	friend void LinkChild( CBaseEntity *pParent, CBaseEntity *pChild );
	friend void ClearParent( CBaseEntity *pEntity );
	friend void UnlinkAllChildren( CBaseEntity *pParent );
	friend void UnlinkFromParent( CBaseEntity *pRemove );
	friend void TransferChildren( CBaseEntity *pOldParent, CBaseEntity *pNewParent );

	bool m_bNetworkQuantizeOriginAndAngles;
	[[= ks::reflect::Key{ .name = "LagCompensate" } ]] bool m_bLagCompensate; // Special flag for certain l4d2 props to use

	bool m_bForcePurgeFixedupStrings; // For template entites so we don't leak strings.

public:
	// Accessors for above
	static int						GetPredictionRandomSeed( bool bUseUnSyncedServerPlatTime = false );
	static void						SetPredictionRandomSeed( const CUserCmd *cmd );
	static CBasePlayer				*GetPredictionPlayer( void );
	static void						SetPredictionPlayer( CBasePlayer *player );

	// For debugging shared code
	static bool						IsServer( void )
	{
		return true;
	}

	static bool						IsClient( void )
	{
		return false;
	}

	static char const				*GetDLLType( void )
	{
		return "server";
	}

	// Used to access m_vecAbsOrigin during restore when it's unsafe to call GetAbsOrigin.
	friend class CPlayerRestoreHelper;

	static bool s_bAbsQueriesValid;

	CGlobalEvent	*m_pEvent;
	// Debugging / devolopment fields
	int				m_debugOverlays;	// For debug only (bitfields)
	TimedOverlay_t*	m_pTimedOverlay;	// For debug only

	// VSCRIPT
	HSCRIPT GetScriptInstance();
	bool ValidateScriptScope();
	void RunVScripts();
	void RunVScripts_Impl();
	bool CallScriptFunction( const char *pFunctionName, ScriptVariant_t *pFunctionReturn );
	void ConnectOutputToScript( const char *pszOutput, const char *pszScriptFunc );
	void DisconnectOutputFromScript( const char *pszOutput, const char *pszScriptFunc );
	void ScriptThink( );
	const char *GetScriptId();
	HSCRIPT GetScriptScope();
	void RunPrecacheScripts( void );
	void RunOnPostSpawnScripts( void );

	HSCRIPT ScriptGetMoveParent( void );
	HSCRIPT ScriptGetRootMoveParent();
	HSCRIPT ScriptFirstMoveChild( void );
	HSCRIPT ScriptNextMovePeer( void );

	const Vector &ScriptEyePosition( void ) { static Vector vec; vec = EyePosition(); return vec;}
	void ScriptSetAngles( float fPitch, float fYaw, float fRoll ) {QAngle angles(fPitch,fYaw,fRoll); Teleport(nullptr, &angles, nullptr);}
	const Vector &ScriptGetAngles( void ) { static Vector vec; QAngle qa = GetAbsAngles(); vec.x = qa.x; vec.y = qa.y; vec.z = qa.z; return vec;}

	void ScriptSetSize( const Vector &mins, const Vector &maxs ) { UTIL_SetSize( this, mins, maxs ); }
	void ScriptUtilRemove( void ) { UTIL_Remove( this ); }
	void ScriptSetOwner( HSCRIPT hEntity ) { SetOwnerEntity( ToEnt( hEntity ) ); }
	void ScriptSetOrigin( const Vector &v ) { Teleport( &v, nullptr, nullptr ); }
	void ScriptSetForward( const Vector &v ) { QAngle angles; VectorAngles( v, angles ); Teleport( nullptr, &angles, nullptr ); }
	const Vector &ScriptGetForward( void ) { static Vector vecForward; GetVectors( &vecForward, nullptr, nullptr ); return vecForward; }
	const Vector &ScriptGetLeft( void ) { static Vector vecLeft; GetVectors( nullptr, &vecLeft, nullptr ); return vecLeft; }
	const Vector &ScriptGetUp( void ) { static Vector vecUp; GetVectors( nullptr, nullptr, &vecUp ); return vecUp; }

	HSCRIPT ScriptGetModelKeyValues( void );

	void ScriptPrecacheModel( const char *name );
	void ScriptPrecacheScriptSound( const char *name );

	[[= ks::reflect::Key{ .name = "vscripts" } ]] string_t		m_iszVScripts;
	[[= ks::reflect::Key{ .name = "thinkfunction" } ]] string_t		m_iszScriptThinkFunction;
	CScriptScope	m_ScriptScope;
	HSCRIPT			m_hScriptInstance;
	string_t		m_iszScriptId;
	CScriptKeyValues *m_pScriptModelKeyValues;

	// Call this when hierarchy is not completely set up (such as during Restore) to throw asserts
	// when people call GetAbsAnything.
	static inline void SetAbsQueriesValid( bool bValid )
	{
		s_bAbsQueriesValid = bValid;
	}

	static inline bool IsAbsQueriesValid()
	{
		return s_bAbsQueriesValid;
	}

public:

public:
	void	ClearSpotRule( int nRuleFlags );
	void	SetSpotRules( int nRuleFlags );
	bool	CanBeSpotted( void );

	bool	IsSpotted( void );
	void	SetIsSpotted( bool bSpotted );
	void	ClearSpottedBy( void );
	void	SetIsSpottedBy( int nPlayerEntIndex );
	int		GetSpotRules( void );

protected:
	// SpottingRules_T flags for limiting conditions under
	// which an entity is spotted
	int		m_nSpotRules;
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bSpotted{ this };

	[[= ks::reflect::Net{ .flags = SPROP_UNSIGNED } ]] ks::net::array< uint32, kNumSpottedByMask > m_bSpottedByMask{ this };
	float	m_fLastSpotCheck;
};

// handling entity/edict transforms
inline CBaseEntity *GetContainingEntity( edict_t *pent )
{
	if ( pent && pent->GetUnknown() )
	{
		return EntityCast<CBaseEntity>( pent->GetUnknown()->GetBaseEntity() );
	}

	return nullptr;
}

class CPointEntity : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CPointEntity > m_kindStamp{ this };
public:
	DECLARE_CLASS( CPointEntity, CBaseEntity );

	~CPointEntity();

	void	Spawn_Impl( void );
	int	ObjectCaps_Impl( void ) { return BaseClass::ObjectCaps_Impl() & ~FCAP_ACROSS_TRANSITION; }
	using BaseClass::KeyValue_Impl;
	bool KeyValue_Impl( const char *szKeyName, const char *szValue );
private:
};

// Has a position + size
class CServerOnlyEntity : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CServerOnlyEntity > m_kindStamp{ this };
	DECLARE_CLASS( CServerOnlyEntity, CBaseEntity );
public:
	CServerOnlyEntity() : CBaseEntity( true ) {}
	~CServerOnlyEntity();

	int ObjectCaps_Impl( void ) { return (BaseClass::ObjectCaps_Impl() & ~FCAP_ACROSS_TRANSITION); }
};

// Has only a position, no size
class CServerOnlyPointEntity : public CServerOnlyEntity
{
	[[no_unique_address]] ks::kind_stamp< CServerOnlyPointEntity > m_kindStamp{ this };
	DECLARE_CLASS( CServerOnlyPointEntity, CServerOnlyEntity );

public:
	~CServerOnlyPointEntity();
	using BaseClass::KeyValue_Impl;
	bool KeyValue_Impl( const char *szKeyName, const char *szValue );
};

// Has no position or size
class CLogicalEntity : public CServerOnlyEntity
{
	[[no_unique_address]] ks::kind_stamp< CLogicalEntity > m_kindStamp{ this };
	DECLARE_CLASS( CLogicalEntity, CServerOnlyEntity );

public:
	~CLogicalEntity();
	using BaseClass::KeyValue_Impl;
	bool KeyValue_Impl( const char *szKeyName, const char *szValue );
};

struct touchlink_t
{
	EHANDLE				entityTouched;
	int					touchStamp;
	touchlink_t			*nextLink;
	touchlink_t			*prevLink;
	int					flags;
};

CBaseEntity *ToEnt( HSCRIPT hScript )
{

	return ( hScript ) ? (CBaseEntity *)g_pScriptVM->GetInstanceValue( hScript, GetScriptDescForClass(CBaseEntity) ) : nullptr;
}

// ==========================================================================================
// physics (former :physics)
// ==========================================================================================

// declarations / purview macros repeated from their home partition
bool IsPushAwayEntity( CBaseEntity *pEnt );

class IPlayerPickupVPhysics
{
public:
	// Callbacks for the physgun/cannon picking up an entity
	bool OnAttemptPhysGunPickup( CBasePlayer *pPhysGunUser, PhysGunPickup_t reason = PICKED_UP_BY_CANNON );
	bool			OnAttemptPhysGunPickup_Impl( CBasePlayer *pPhysGunUser, PhysGunPickup_t reason = PICKED_UP_BY_CANNON ) = delete;
	CBaseEntity * OnFailedPhysGunPickup( Vector vPhysgunPos );
	CBaseEntity		*OnFailedPhysGunPickup_Impl( Vector vPhysgunPos ) = delete;
	void OnPhysGunPickup( CBasePlayer *pPhysGunUser, PhysGunPickup_t reason = PICKED_UP_BY_CANNON );
	void			OnPhysGunPickup_Impl( CBasePlayer *pPhysGunUser, PhysGunPickup_t reason = PICKED_UP_BY_CANNON ) = delete;
	void OnPhysGunDrop( CBasePlayer *pPhysGunUser, PhysGunDrop_t Reason );
	void			OnPhysGunDrop_Impl( CBasePlayer *pPhysGunUser, PhysGunDrop_t Reason ) = delete;
	bool HasPreferredCarryAnglesForPlayer( CBasePlayer *pPlayer = nullptr );
	bool			HasPreferredCarryAnglesForPlayer_Impl( CBasePlayer *pPlayer = nullptr ) = delete;
	QAngle PreferredCarryAngles( void );
	QAngle			PreferredCarryAngles_Impl( void )  = delete;
	bool ForcePhysgunOpen( CBasePlayer *pPlayer );
	bool			ForcePhysgunOpen_Impl( CBasePlayer *pPlayer ) = delete;
	AngularImpulse PhysGunLaunchAngularImpulse(  );
	AngularImpulse	PhysGunLaunchAngularImpulse_Impl() = delete;
	bool ShouldPuntUseLaunchForces( PhysGunForce_t reason );
	bool			ShouldPuntUseLaunchForces_Impl( PhysGunForce_t reason ) = delete;
	Vector PhysGunLaunchVelocity( const Vector &vecForward, float flMass );
	Vector			PhysGunLaunchVelocity_Impl( const Vector &vecForward, float flMass ) = delete;

public:
	// The implementing entity class (the closed set over the entity classes deriving from this,
	// entity_kinds.cppm), set when the entity is made.
	std::uint16_t m_mixinKind = 0;
};

class CDefaultPlayerPickupVPhysics : public IPlayerPickupVPhysics
{
public:
	bool			OnAttemptPhysGunPickup_Impl( CBasePlayer *pPhysGunUser, PhysGunPickup_t reason = PICKED_UP_BY_CANNON ) { return true; }
	CBaseEntity		*OnFailedPhysGunPickup_Impl( Vector vPhysgunPos ) { return nullptr; }
	void			OnPhysGunPickup_Impl( CBasePlayer *pPhysGunUser, PhysGunPickup_t reason = PICKED_UP_BY_CANNON ) {}
	void			OnPhysGunDrop_Impl( CBasePlayer *pPhysGunUser, PhysGunDrop_t reason ) {}
	bool			HasPreferredCarryAnglesForPlayer_Impl( CBasePlayer *pPlayer ) { return false; }
	QAngle			PreferredCarryAngles_Impl( void ) { return vec3_angle; }
	bool			ForcePhysgunOpen_Impl( CBasePlayer *pPlayer ) { return false; }
	AngularImpulse	PhysGunLaunchAngularImpulse_Impl() { return RandomAngularImpulse( -600, 600 ); }
	bool			ShouldPuntUseLaunchForces_Impl( PhysGunForce_t reason ) { return false; }
	Vector			PhysGunLaunchVelocity_Impl( const Vector &vecForward, float flMass )
	{
		return Pickup_DefaultPhysGunLaunchVelocity( vecForward, flMass );
	}
};

struct gamevcollisionevent_t : public vcollisionevent_t
{
	Vector			preVelocity[2];
	Vector			postVelocity[2];
	AngularImpulse	preAngularVelocity[2];
	CBaseEntity		*pEntities[2];

	void Init( vcollisionevent_t *pEvent )
	{
		*((vcollisionevent_t *)this) = *pEvent;
		pEntities[0] = nullptr;
		pEntities[1] = nullptr;
	}
};

struct triggerevent_t
{
	CBaseEntity		*pTriggerEntity;
	IPhysicsObject	*pTriggerPhysics;
	CBaseEntity		*pEntity;
	IPhysicsObject	*pObject;
	bool			bStart;

	inline void Init( CBaseEntity *triggerEntity, IPhysicsObject *triggerPhysics, CBaseEntity *entity, IPhysicsObject *object, bool startTouch )
	{
		pTriggerEntity = triggerEntity;
		pTriggerPhysics= triggerPhysics;
		pEntity = entity;
		pObject = object;
		bStart = startTouch;
	}
	inline void Clear()
	{
		std::memset( this, 0, sizeof(*this) );
	}
};



//
// To use bone followers in an entity, contain a CBoneFollowerManager in it. Then:
//		- Call InitBoneFollowers() in the entity's CreateVPhysics().
//		- Call UpdateBoneFollowers() after you move your bones.
//		- Call DestroyBoneFollowers() when your entity's removed

struct physfollower_t
{
	DECLARE_SIMPLE_DATADESC();
	int boneIndex;
	CHandle<CBoneFollower> hFollower;
};

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
class CBoneFollowerManager
{
	DECLARE_SIMPLE_DATADESC();
public:
	CBoneFollowerManager();
	~CBoneFollowerManager();

	// Use either of these to create the bone followers in your entity's CreateVPhysics()
	void InitBoneFollowers( CBaseAnimating *pParentEntity, int iNumBones, const char **pFollowerBoneNames );
	void AddBoneFollower( CBaseAnimating *pParentEntity, const char *pFollowerBoneName, solid_t *pSolid = nullptr );	// Adds a single bone follower

	// Call this after you move your bones
	void UpdateBoneFollowers( CBaseAnimating *pParentEntity );

	// Call this when your entity's removed
	void DestroyBoneFollowers( void );

	physfollower_t *GetBoneFollower( int iFollowerIndex );
	int				GetBoneFollowerIndex( CBoneFollower *pFollower );
	int				GetNumBoneFollowers( void ) const { return m_iNumBones; }

private:
	bool CreatePhysicsFollower( CBaseAnimating *pParentEntity, physfollower_t &follow, const char *pBoneName, solid_t *pSolid );

private:
	int							m_iNumBones;
	std::vector< physfollower_t >	m_physBones;
};

class CBoneFollower : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CBoneFollower > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	CBoneFollower();
	~CBoneFollower();
private:
	[[= ks::reflect::NetTable{ .name = "DT_BoneFollower" } ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CBoneFollower, CBaseEntity );
	DECLARE_SERVERCLASS();
public:
	// CBaseEntity
	void VPhysicsUpdate_Impl( IPhysicsObject *pPhysics );
	int  UpdateTransmitState_Impl(void);

	// NOTE: These are forwarded to the parent object!
	void VPhysicsCollision_Impl( int index, gamevcollisionevent_t *pEvent );
	void VPhysicsFriction_Impl( IPhysicsObject *pObject, float energy, int surfaceProps, int surfacePropsHit );
	void VPhysicsShadowCollision_Impl( int index, gamevcollisionevent_t *pEvent );

	bool TestCollision_Impl( const Ray_t &ray, unsigned int mask, trace_t& trace );
	int	 ObjectCaps_Impl( void );
	void Use_Impl( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );

	void Touch_Impl( CBaseEntity *pOther );

	void TraceAttack_Impl( const CTakeDamageInfo &info, const Vector &vecDir, trace_t *ptr );

	// locals
	bool Init( CBaseEntity *pOwner, const char *pModelName, solid_t &solid, const Vector &position, const QAngle &orientation );
	void UpdateFollower( const Vector &position, const QAngle &orientation, float flInterval );
	void SetTraceData( int physicsBone, int hitGroup );

	// factory
	static CBoneFollower *Create( CBaseEntity *pOwner, const char *pModelName, solid_t &solid, const Vector &position, const QAngle &orientation );

private:
	[[= ks::reflect::Net{ .enc = ks::reflect::WireEnc::ModelIndex } ]] ks::net::var< int > m_modelIndex{ this };
	[[= ks::reflect::Net{ .bits = 6, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_solidIndex{ this };
	int		m_physicsBone;
	int		m_hitGroup;
};

//--------------------------------------------------------------------------------------------------------------
class CPushAwayEnumerator
{
public:
	// Forced constructor
	CPushAwayEnumerator(CBaseEntity **ents, int nMaxEnts);

	// runs the EnumElement_Impl of the enumerator's class (PushAwayKinds, pushaway_kinds.cppm)
	IterationRetval_t EnumElement( IHandleEntity *pHandleEntity );

	// the class of the enumerator, set by the constructor of its class
	std::uint16_t m_kind = std::numeric_limits< std::uint16_t >::max();	// ks::kNoKind until set: dispatch traps on it

	// Actual work code
	IterationRetval_t EnumElement_Impl( IHandleEntity *pHandleEntity )
	{
		CBaseEntity *pEnt = gEntList.GetBaseEntity( pHandleEntity->GetRefEHandle() );

		if ( IsPushAwayEntity( pEnt ) && m_nAlreadyHit < m_nMaxHits )
		{
			m_AlreadyHit[m_nAlreadyHit] = pEnt;
			m_nAlreadyHit++;
		}

		return ITERATION_CONTINUE;
	}

public:

	CBaseEntity **m_AlreadyHit;
	int m_nAlreadyHit;
	int m_nMaxHits;
};



//-----------------------------------------------------------------------------
// Purpose: A little cache of current objects making noises
//-----------------------------------------------------------------------------
struct friction_t
{
	CSoundPatch	*patch;
	CBaseEntity	*pObject;
	float		flLastUpdateTime;
	float		flLastEffectTime;
};

struct touchevent_t
{
	CBaseEntity *pEntity0;
	CBaseEntity *pEntity1;
	int			touchType;
	Vector		endPoint;	//sv
	Vector		normal;		//sv
};

struct fluidevent_t
{
	EHANDLE			hEntity;
	float			impactTime;
};

struct damageevent_t
{
	CBaseEntity		*pEntity;
	IPhysicsObject	*pInflictorPhysics;
	CTakeDamageInfo	info;
	bool			bRestoreVelocity;
};

struct penetrateevent_t
{
	EHANDLE			hEntity0;
	EHANDLE			hEntity1;
	float			startTime;
	float			timeStamp;
	int				collisionState;
};

class CCollisionEvent
{
public:
	CCollisionEvent();
	friction_t *FindFriction( CBaseEntity *pObject );
	void ShutdownFriction( friction_t &friction );
	void FrameUpdate();
	void LevelShutdown( void );

	// IPhysicsCollisionEvent
	void PreCollision( vcollisionevent_t *pEvent );
	void PostCollision( vcollisionevent_t *pEvent );
	void Friction( IPhysicsObject *pObject, float energy, int surfaceProps, int surfacePropsHit, IPhysicsCollisionData *pData );
	void StartTouch( IPhysicsObject *pObject1, IPhysicsObject *pObject2, IPhysicsCollisionData *pTouchData );
	void EndTouch( IPhysicsObject *pObject1, IPhysicsObject *pObject2, IPhysicsCollisionData *pTouchData );
	void FluidStartTouch( IPhysicsObject *pObject, IPhysicsFluidController *pFluid );
	void FluidEndTouch( IPhysicsObject *pObject, IPhysicsFluidController *pFluid );
	void PostSimulationFrame();
	void ObjectEnterTrigger( IPhysicsObject *pTrigger, IPhysicsObject *pObject );
	void ObjectLeaveTrigger( IPhysicsObject *pTrigger, IPhysicsObject *pObject );

	bool GetTriggerEvent( triggerevent_t *pEvent, CBaseEntity *pTriggerEntity );
	void BufferTouchEvents( bool enable ) { m_bBufferTouchEvents = enable; }
	void AddDamageEvent( CBaseEntity *pEntity, const CTakeDamageInfo &info, IPhysicsObject *pInflictorPhysics, bool bRestoreVelocity, const Vector &savedVel, const AngularImpulse &savedAngVel );
	void AddImpulseEvent( IPhysicsObject *pPhysicsObject, const Vector &vecCenterForce, const AngularImpulse &vecCenterTorque );
	void AddSetVelocityEvent( IPhysicsObject *pPhysicsObject, const Vector &vecVelocity );
	void AddRemoveObject(IServerNetworkable *pRemove);
	void FlushQueuedOperations();

	// IPhysicsCollisionSolver
	int		ShouldCollide( IPhysicsObject *pObj0, IPhysicsObject *pObj1, void *pGameData0, void *pGameData1 );
	int		ShouldSolvePenetration( IPhysicsObject *pObj0, IPhysicsObject *pObj1, void *pGameData0, void *pGameData1, float dt );
	bool	ShouldFreezeObject( IPhysicsObject *pObject );
	static const char *ModuleName() { return CBaseEntity::IsServer() ? "SERVER" : "CLIENT"; }
	int		AdditionalCollisionChecksThisTick( int currentChecksDone )
	{
		//CallbackContext check(this);
		if ( currentChecksDone < 1200 )
		{
			DevMsg(1,"%s: VPhysics Collision detection getting expensive, check for too many convex pieces!\n", ModuleName());
			return 1200 - currentChecksDone;
		}
		DevMsg(1,"%s: VPhysics exceeded collision check limit (%d)!!!\nInterpenetration may result!\n", ModuleName(), currentChecksDone );
		return 0;
	}
	bool ShouldFreezeContacts( IPhysicsObject **pObjectList, int objectCount );

	// IPhysicsObjectEvent
	// these can be used to optimize out queries on sleeping objects
	// Called when an object is woken after sleeping
	void ObjectWake( IPhysicsObject *pObject );
	// called when an object goes to sleep (no longer simulating)
	void ObjectSleep( IPhysicsObject *pObject );

	// locals
	bool GetInflictorVelocity( IPhysicsObject *pInflictor, Vector &velocity, AngularImpulse &angVelocity );

	void GetListOfPenetratingEntities( CBaseEntity *pSearch, std::vector< CBaseEntity * > &list );
	bool IsInCallback() { return m_inCallback > 0 ? true : false; }

	void RemovePenetrationEvents( CBaseEntity *pEntity );

private:

	void UpdateFrictionSounds();
	void UpdateTouchEvents();
	void UpdateDamageEvents();
	void UpdatePenetrateEvents( void );
	void UpdateFluidEvents();
	void UpdateRemoveObjects();
	void AddTouchEvent( CBaseEntity *pEntity0, CBaseEntity *pEntity1, int touchType, const Vector &point, const Vector &normal );
	penetrateevent_t &FindOrAddPenetrateEvent( CBaseEntity *pEntity0, CBaseEntity *pEntity1 );
	float DeltaTimeSinceLastFluid( CBaseEntity *pEntity );

	void RestoreDamageInflictorState( IPhysicsObject *pInflictor );
	void RestoreDamageInflictorState( int inflictorStateIndex, float velocityBlend );
	int AddDamageInflictor( IPhysicsObject *pInflictorPhysics, float otherMass, const Vector &savedVel, const AngularImpulse &savedAngVel, bool addList );
	int	FindDamageInflictor( IPhysicsObject *pInflictorPhysics );

	// make the call into the entity system
	void DispatchStartTouch( CBaseEntity *pEntity0, CBaseEntity *pEntity1, const Vector &point, const Vector &normal );
	void DispatchEndTouch( CBaseEntity *pEntity0, CBaseEntity *pEntity1 );

	class CallbackContext
	{
	public:
		CallbackContext(CCollisionEvent *pOuter)
		{
			m_pOuter = pOuter;
			m_pOuter->m_inCallback++;
		}
		~CallbackContext()
		{
			m_pOuter->m_inCallback--;
		}
	private:
		CCollisionEvent *m_pOuter;
	};
	friend class CallbackContext;

	friction_t					m_current[4];
	gamevcollisionevent_t		m_gameEvent;
	std::vector< triggerevent_t >	m_triggerEvents;
	triggerevent_t				m_currentTriggerEvent;
	std::vector< touchevent_t >	m_touchEvents;
	std::vector< damageevent_t >	m_damageEvents;
	std::vector< inflictorstate_t >	m_damageInflictors;
	std::vector< penetrateevent_t > m_penetrateEvents;
	std::vector< fluidevent_t >	m_fluidEvents;
	std::vector< IServerNetworkable * > m_removeObjects;
	int							m_inCallback;
	int							m_lastTickFrictionError;	// counter to control printing of the dev warning for large contact systems
	bool						m_bBufferTouchEvents;
};

// ==========================================================================================
// weapon info (former :weapon_info)
// ==========================================================================================

// This abstracts the differences between CS players and hostages.
class ICSPlayerAnimStateHelpers
{
public:
	CWeaponCSBase* CSAnim_GetActiveWeapon(  );
	CWeaponCSBase* CSAnim_GetActiveWeapon_Impl() = delete;
	bool CSAnim_CanMove(  );
	bool CSAnim_CanMove_Impl() = delete;

public:
	// The implementing entity class (the closed set over the entity classes deriving from this,
	// entity_kinds.cppm), set when the entity is made.
	std::uint16_t m_mixinKind = 0;
};

// ==========================================================================================
// animating (former :animating)
// ==========================================================================================


// declarations / purview macros repeated from their home partition

class CBaseAnimating : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CBaseAnimating > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_ServerAnimationData", .base = false } ]]
	[[= ks::reflect::NetTable{ .name = "DT_BaseAnimating" } ]]
	[[= ks::reflect::From<"m_bClientSideRagdoll", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::SubTable<"serveranimdata", &DT_ServerAnimationData::g_SendTable, SendProxy_ClientSideAnimation, false>{} ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CBaseAnimating, CBaseEntity );

	CBaseAnimating();
	~CBaseAnimating();

	DECLARE_PREDICTABLE();

	enum
	{
		NUM_POSEPAREMETERS = 24,
		NUM_BONECTRLS = 4
	};

	DECLARE_DATADESC();
	DECLARE_SERVERCLASS();
	ScriptClassDesc_t *GetScriptDesc_Impl();

	void SetModel_Impl( const char *szModelName );
	void Activate_Impl();
	void Spawn_Impl();
	void Precache_Impl();
	void SetTransmit_Impl( CCheckTransmitInfo *pInfo, bool bAlways );

	void OnRestore_Impl();

	CStudioHdr *GetModelPtr( void );
	void InvalidateMdlCache() { UnlockStudioHdr(); delete m_pStudioHdr; m_pStudioHdr = nullptr; }

	CBaseAnimating*	GetBaseAnimating_Impl() { return this; }

	// Cycle access
	void ForceCycle( float flCycle );
	void SetCycle( float flCycle );
	float GetCycle() const;

	float	GetAnimTimeInterval( void ) const;

	// Call this in your constructor to tell it that you will not use animtime. Then the
	// interpolation will be done correctly on the client.
	// This defaults to off.
	void	UseClientSideAnimation();

	// Tells whether or not we're using client-side animation. Used for controlling
	// the transmission of animtime.
	bool	IsUsingClientSideAnimation()	{ return m_bClientSideAnimation; }

	// Basic NPC Animation functions
	float	GetIdealSpeed( ) const;
	float	GetIdealAccel( ) const;
	void StudioFrameAdvance();
	void StudioFrameAdvance_Impl(); // advance animation frame to some time in the future
	void StudioFrameAdvanceManual( float flInterval );
	bool	IsValidSequence( int iSequence );
	void	ReachedEndOfSequence() { return; }

	inline float					GetPlaybackRate() const;
	inline void						SetPlaybackRate( float rate );

	inline int GetSequence() { return m_nSequence; }
	// inline void SetSequence(int nSequence) { Assert( GetModelPtr( ) && nSequence >= 0 && nSequence < GetModelPtr( )->GetNumSeq() );  m_nSequence = nSequence; }
	void SetSequence(int nSequence);
	void OnSequenceSet( int nOldSequence ) {}
	/* inline */ void ResetSequence(int nSequence);
	// FIXME: push transitions support down into CBaseAnimating?
	bool IsActivityFinished( void ) { return m_bSequenceFinished; }
	inline bool IsSequenceFinished( void ) { return m_bSequenceFinished; }
	inline bool SequenceLoops( void ) { return m_bSequenceLoops; }
	bool		 IsSequenceLooping( CStudioHdr *pStudioHdr, int iSequence );
	inline bool	 IsSequenceLooping( int iSequence ) { return IsSequenceLooping(GetModelPtr(),iSequence); }
	inline float SequenceDuration( void ) { return SequenceDuration( m_nSequence ); }
	float	SequenceDuration( CStudioHdr *pStudioHdr, int iSequence );
	inline float SequenceDuration( int iSequence ) { return SequenceDuration(GetModelPtr(), iSequence); }
	float	GetSequenceCycleRate( CStudioHdr *pStudioHdr, int iSequence );
	inline float	GetSequenceCycleRate( int iSequence ) { return GetSequenceCycleRate(GetModelPtr(),iSequence); }
	float	GetLastVisibleCycle( CStudioHdr *pStudioHdr, int iSequence );
	float	GetSequenceGroundSpeed( CStudioHdr *pStudioHdr, int iSequence );
	inline float GetSequenceGroundSpeed( int iSequence ) { return GetSequenceGroundSpeed(GetModelPtr(), iSequence); }
	float GetLayerSequenceCycleRate( CAnimationLayer *pLayer, int iSequence );
	float GetLayerSequenceCycleRate_Impl( CAnimationLayer *pLayer, int iSequence ) { return GetSequenceCycleRate(GetModelPtr(),iSequence); }
	void	ResetActivityIndexes ( void );
	void    ResetEventIndexes ( void );
	int		SelectWeightedSequence ( Activity activity );
	int		SelectWeightedSequence ( Activity activity, int curSequence );
	int		SelectWeightedSequenceFromModifiers( Activity activity, const ActivityModifierSym_t *pActivityModifiers, int iModifierCount );
	int		SelectHeaviestSequence ( Activity activity );
	int		LookupActivity( const char *label );
	int		LookupSequence ( const char *label );
	int		LookupSequence ( CStudioHdr* pHdr, const char *label );
	float	GetFirstSequenceAnimTag( int sequence, int nDesiredTag, float flStart = 0, float flEnd = 1 );
	float	GetAnySequenceAnimTag( int sequence, int nDesiredTag, float flDefault );
	KeyValues *GetSequenceKeyValues( int iSequence );

	float GetSequenceMoveYaw( int iSequence );
	float GetSequenceMoveDist( CStudioHdr *pStudioHdr, int iSequence );
	inline float GetSequenceMoveDist( int iSequence ) { return GetSequenceMoveDist(GetModelPtr(),iSequence);}
	void  GetSequenceLinearMotion( int iSequence, Vector *pVec );
	const char *GetSequenceName( int iSequence );
	const char *GetSequenceActivityName( int iSequence );
	Activity GetSequenceActivity( int iSequence );

	void ResetSequenceInfo ( );
	// This will stop animation until you call ResetSequenceInfo() at some point in the future
	inline void StopAnimation( void ) { m_flPlaybackRate = 0; }

	void ClampRagdollForce( const Vector &vecForceIn, Vector *vecForceOut ) { *vecForceOut = vecForceIn; } // Base class does nothing.
	bool BecomeRagdollOnClient( const Vector &force );
	bool IsRagdoll();
	bool IsRagdoll_Impl();
	bool CanBecomeRagdoll( void ); //Check if this entity will ragdoll when dead.

	void GetSkeleton( CStudioHdr *pStudioHdr, BoneVector pos[], BoneQuaternionAligned q[], int boneMask );
	void GetSkeleton_Impl( CStudioHdr *pStudioHdr, BoneVector pos[], BoneQuaternionAligned q[], int boneMask );

	void GetBoneTransform( int iBone, matrix3x4_t &pBoneToWorld );
	void SetupBones( matrix3x4a_t *pBoneToWorld, int boneMask );
	void SetupBones_Impl( matrix3x4a_t *pBoneToWorld, int boneMask );
	void CalculateIKLocks( float currentTime );
	void Teleport_Impl( const Vector *newPosition, const QAngle *newAngles, const Vector *newVelocity, bool bUseSlowHighAccuracyContacts = true );

	bool HasAnimEvent( int nSequence, int nEvent );
	void DispatchAnimEvents( CBaseAnimating *eventHandler );
	void DispatchAnimEvents_Impl( CBaseAnimating *eventHandler ); // Handle events that have happend since last time called up until X seconds into the future
	void HandleAnimEvent( animevent_t *pEvent );
	void HandleAnimEvent_Impl( animevent_t *pEvent );
	bool HandleScriptedAnimEvent( animevent_t *pEvent ) { return false; }
	bool HandleBehaviorAnimEvent( animevent_t *pEvent ) { return false; }

	int		LookupPoseParameter( CStudioHdr *pStudioHdr, const char *szName );
	inline int	LookupPoseParameter( const char *szName ) { return LookupPoseParameter(GetModelPtr(), szName); }

	float	SetPoseParameter( CStudioHdr *pStudioHdr, const char *szName, float flValue );
	inline float SetPoseParameter( const char *szName, float flValue ) { return SetPoseParameter( GetModelPtr(), szName, flValue ); }
	float	SetPoseParameter( CStudioHdr *pStudioHdr, int iParameter, float flValue );
	inline float SetPoseParameter( int iParameter, float flValue ) { return SetPoseParameter( GetModelPtr(), iParameter, flValue ); }

	float	GetPoseParameter( const char *szName );
	float	GetPoseParameter( int iParameter );
	bool	GetPoseParameterRange( int index, float &minValue, float &maxValue );
	bool	HasPoseParameter( int iSequence, const char *szName );
	bool	HasPoseParameter( int iSequence, int iParameter );
	float	EdgeLimitPoseParameter( int iParameter, float flValue, float flBase = 0.0f );

protected:
	// The modus operandi for pose parameters is that you should not use the const char * version of the functions
	// in general code -- it causes many many string comparisons, which is slower than you think. Better is to
	// save off your pose parameters in member variables in your derivation of this function:
	void	PopulatePoseParameters( void );

private:
	CBoneMergeCache					*m_pBoneMergeCache;

public:

	CBaseAnimating*	FindFollowedEntity();

	int  LookupBone( const char *szName );
	void GetBonePosition( const char *szName, Vector &origin, QAngle &angles );
	void GetBonePosition( int iBone, Vector &origin, QAngle &angles );

	void GetHitboxBonePosition( int iBone, Vector &origin, QAngle &angles, QAngle hitboxOrientation );
	void GetHitboxBoneTransform( int iBone, QAngle hitboxOrientation, matrix3x4_t &pOut );

	int	GetPhysicsBone( int boneIndex );

	int GetNumBones ( void );

	int  FindTransitionSequence( int iCurrentSequence, int iGoalSequence, int *piDir );
	bool GotoSequence( int iCurrentSequence, float flCurrentCycle, float flCurrentRate,  int iGoalSequence, int &iNextSequence, float &flCycle, int &iDir );
	int  GetEntryNode( int iSequence );
	int  GetExitNode( int iSequence );

	void GetEyeballs( Vector &origin, QAngle &angles ); // ?? remove ??

	int LookupAttachment( const char *szName );

	// These return the attachment in world space
	bool GetAttachment( const char *szName, Vector &absOrigin, QAngle &absAngles );
	bool GetAttachment( int iAttachment, Vector &absOrigin, QAngle &absAngles );
	int GetAttachmentBone( int iAttachment );
	bool GetAttachment( int iAttachment, matrix3x4_t &attachmentToWorld );
	const Vector& ScriptGetAttachmentOrigin( int iAttachment );
	const Vector& ScriptGetAttachmentAngles( int iAttachment );

	// These return the attachment in the space of the entity
	bool GetAttachmentLocal( const char *szName, Vector &origin, QAngle &angles );
	bool GetAttachmentLocal( int iAttachment, Vector &origin, QAngle &angles );
	bool GetAttachmentLocal( int iAttachment, matrix3x4_t &attachmentToLocal );

	// Non-angle versions of the attachments in world space
	bool GetAttachment(  const char *szName, Vector &absOrigin, Vector *forward = nullptr, Vector *right = nullptr, Vector *up = nullptr );
	bool GetAttachment( int iAttachment, Vector &absOrigin, Vector *forward = nullptr, Vector *right = nullptr, Vector *up = nullptr );

	void SetBodygroup( int iGroup, int iValue );
	int GetBodygroup( int iGroup );
	void SetBodygroupPreset( char const *szName );
	int GetSkin() { return m_nSkin; }

	const char *GetBodygroupName( int iGroup );
	int FindBodygroupByName( const char *name );
	const char *GetBodygroupPartName( int iGroup, int iPart );
	int GetBodygroupCount( int iGroup );
	int GetNumBodyGroups( void );
	int CountBodyGroupVariants( int group );
	int FindBodyGroupVariant( int group, int variant );	///< Find undamaged bodygroup part index
	int FindDamagedBodyGroupVariant( int group );		///< Find a damaged version of the current part for the given bodygroup
	void RandomizeBodygroups( std::vector< const char * >& groups );

	void					SetHitboxSet( int setnum );
	void					SetHitboxSetByName( const char *setname );
	int						GetHitboxSet( void );
	char const				*GetHitboxSetName( void );
	int						GetHitboxSetCount( void );
	int						GetHitboxBone( int hitboxIndex );
	bool					LookupHitbox( const char *szName, int& outSet, int& outBox );

	// Computes a box that surrounds all hitboxes
	bool ComputeHitboxSurroundingBox( Vector *pVecWorldMins, Vector *pVecWorldMaxs );
	bool ComputeEntitySpaceHitboxSurroundingBox( Vector *pVecWorldMins, Vector *pVecWorldMaxs );

	// Computes a box that surrounds a single hitboxes
	bool ComputeHitboxSurroundingBox( int iHitbox, Vector *pVecWorldMins, Vector *pVecWorldMaxs );

	// Clone a CBaseAnimating from another (copies model & sequence data)
	void CopyAnimationDataFrom( CBaseAnimating *pSource );

	int ExtractBbox( int sequence, Vector& mins, Vector& maxs );
	void SetSequenceBox( void );
	int RegisterPrivateActivity( const char *pszActivityName );

	void	ResetClientsideFrame( void );

// Controllers.
	void			InitBoneControllers ( void );

	// Return's the controller's angle/position in bone space.
	float					GetBoneController ( int iController );

	// Maps the angle/position value you specify into the bone's start/end and sets the specified controller to the value.
	float					SetBoneController ( int iController, float flValue );

	void					GetVelocity_Impl(Vector *vVelocity, AngularImpulse *vAngVelocity);

	// these two need to move somewhere else
	LocalFlexController_t GetNumFlexControllers( void );
	const char *GetFlexDescFacs( int iFlexDesc );
	const char *GetFlexControllerName( LocalFlexController_t iFlexController );
	const char *GetFlexControllerType( LocalFlexController_t iFlexController );

	Vector GetGroundSpeedVelocity( void );

	bool GetIntervalMovement( float flIntervalUsed, bool &bMoveSeqFinished, Vector &newPosition, QAngle &newAngles );
	bool GetSequenceMovement( int nSequence, float fromCycle, float toCycle, Vector &deltaPosition, QAngle &deltaAngles );
	float GetInstantaneousVelocity( float flInterval = 0.0 );
	float GetEntryVelocity( int iSequence );
	float GetExitVelocity( int iSequence );
	float GetMovementFrame( float flDist );
	bool HasMovement( int iSequence );

	void ReportMissingActivity( int iActivity );
	bool TestCollision_Impl( const Ray_t &ray, unsigned int fContentsMask, trace_t& tr );
	bool TestHitboxes_Impl( const Ray_t &ray, unsigned int fContentsMask, trace_t& tr );
	class CBoneCache *GetBoneCache( void );
	void InvalidateBoneCache( void );
	int DrawDebugTextOverlays_Impl( void );
	bool IsViewModel() const;
	bool IsViewModel_Impl() const { return false; }

	// See note in code re: bandwidth usage!!!
	void				DrawServerHitboxes( float duration = 0.0f, bool monocolor = false );
	void				DrawRawSkeleton( matrix3x4_t boneToWorld[], int boneMask, bool noDepthTest = true, float duration = 0.0f, bool monocolor = false );

	void				SetModelScale( float scale, float change_duration = 0.0f, ModelScaleType_t scaleType = HIERARCHICAL_MODEL_SCALE );
	float				GetModelScale() const;
	float				GetModelHierarchyScale();	// Get the overall scale of the entire hierarchy (model scale can be local, per-bone)

	ModelScaleType_t GetModelScaleType() const;
	void SetModelScaleType( ModelScaleType_t scaleType );

	void				UpdateModelScale();

	// also calculate IK on server? (always done on client)
	void EnableServerIK();
	void DisableServerIK();

	// for ragdoll vs. car
	int GetHitboxesFrontside( int *boxList, int boxMax, const Vector &normal, float dist );

	void	ModifyOrAppendCriteria_Impl( AI_CriteriaSet& set );

	// Send a muzzle flash event to the client for this entity.
	void DoMuzzleFlash();

	// Fire
	void Ignite( float flFlameLifetime, bool bNPCOnly = true, float flSize = 0.0f, bool bCalledByLevelDesigner = false );
	void Ignite_Impl( float flFlameLifetime, bool bNPCOnly = true, float flSize = 0.0f, bool bCalledByLevelDesigner = false );
	void IgniteLifetime( float flFlameLifetime );
	void IgniteUseCheapEffect( bool bUseCheapEffect );
	void Extinguish() { RemoveFlag( FL_ONFIRE ); }
	bool IsOnFire() { return ( (GetFlags() & FL_ONFIRE) != 0 ); }
	void Scorch( int rate, int floor );
	[[= ks::reflect::Input{ .name = "Ignite", .type = FIELD_VOID } ]]
	[[= ks::reflect::Input{ .name = "IgniteNumHitboxFires", .type = FIELD_INTEGER } ]]
	[[= ks::reflect::Input{ .name = "IgniteHitboxFireScale", .type = FIELD_FLOAT } ]] void InputIgnite( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "IgniteLifetime", .type = FIELD_FLOAT } ]] void InputIgniteLifetime( inputdata_t &inputdata );
	void InputIgniteNumHitboxFires( inputdata_t &inputdata );
	void InputIgniteHitboxFireScale( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "BecomeRagdoll", .type = FIELD_VOID } ]] void InputBecomeRagdoll( inputdata_t &inputdata );

	// Ice
	bool	IsFrozen( void ) { return m_flFrozen >= 1.0f; }
	float			GetFrozenAmount( void ) const { return m_flFrozen; }
	float			GetFrozenThawRate( void ) { return m_flFrozenThawRate; }
	void			Thaw( float flThawAmount );
	void			ToggleFreeze(void);
	void Freeze( float flFreezeAmount = -1.0f, CBaseEntity *pFreezer = nullptr, Ray_t *pFreezeRay = nullptr );
	void Freeze_Impl( float flFreezeAmount = -1.0f, CBaseEntity *pFreezer = nullptr, Ray_t *pFreezeRay = nullptr );
	void	Unfreeze();

	// Dissolve, returns true if the ragdoll has been created
	bool Dissolve( const char *pMaterialName, float flStartTime, bool bNPCOnly = true, int nDissolveType = 0, Vector vDissolverOrigin = vec3_origin, int iMagnitude = 0 );
	bool IsDissolving() { return ( (GetFlags() & FL_DISSOLVING) != 0 ); }
	void TransferDissolveFrom( CBaseAnimating *pAnim );

	// animation needs
	float				m_flGroundSpeed;	// computed linear movement rate for current sequence
	float				m_flLastEventCheck;	// cycle index of when events were last checked

	void SetLightingOriginRelative( CBaseEntity *pLightingOriginRelative );
	void SetLightingOriginRelative_Impl( CBaseEntity *pLightingOriginRelative );
	void SetLightingOriginRelative( string_t strLightingOriginRelative );
	CBaseEntity *GetLightingOriginRelative();

	void SetLightingOrigin( CBaseEntity *pLightingOrigin );
	void SetLightingOrigin( string_t strLightingOrigin );
	CBaseEntity *GetLightingOrigin();

	const float* GetPoseParameterArray() { return m_flPoseParameter.Base(); }
	const float* GetEncodedControllerArray() { return m_flEncodedController.Base(); }

	void	SetFadeDistance( float minFadeDist, float maxFadeDist );

	int		GetBoneCacheFlags( void ) { return m_fBoneCacheFlags; }
	inline void	SetBoneCacheFlags( unsigned short fFlag ) { m_fBoneCacheFlags |= fFlag; }
	inline void	ClearBoneCacheFlags( unsigned short fFlag ) { m_fBoneCacheFlags &= ~fFlag; }

	bool PrefetchSequence( int iSequence );

private:
	void LockStudioHdr();
	void UnlockStudioHdr();

	void StudioFrameAdvanceInternal( CStudioHdr *pStudioHdr, float flInterval );
	[[= ks::reflect::Input{ .name = "SetLightingOriginHack", .type = FIELD_STRING } ]] void InputSetLightingOriginRelative( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetLightingOrigin", .type = FIELD_STRING } ]] void InputSetLightingOrigin( inputdata_t &inputdata );

public:
	bool CanSkipAnimation( void );

public:

	[[= ks::reflect::Net{ .bits = 8 } ]] ks::net::var< int > m_nForceBone{ this };
	[[= ks::reflect::Net{ .bits = 32, .flags = SPROP_NOSCALE, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_vecForce{ this };

	[[= ks::reflect::Net{ .bits = ANIMATION_SKIN_BITS } ]] [[= ks::reflect::Key{ .name = "ModelSkin" } ]] [[= ks::reflect::Key{ .name = "skin", .input = true } ]] ks::net::var< int > m_nSkin{ this };
	[[= ks::reflect::Net{ .bits = ANIMATION_BODY_BITS } ]] [[= ks::reflect::Key{ .name = "body" } ]] [[= ks::reflect::Key{ .name = "SetBodyGroup", .input = true } ]] ks::net::var< int > m_nBody{ this };
	[[= ks::reflect::Net{ .bits = ANIMATION_HITBOXSET_BITS, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Key{ .name = "hitboxset" } ]] ks::net::var< int > m_nHitboxSet{ this };

	// For making things thin during barnacle swallowing, e.g.
	[[= ks::reflect::Net{ .bits = 32 } ]] [[= ks::reflect::Key{ .name = "ModelScale" } ]] ks::net::var< float > m_flModelScale{ this };

	// was pev->framerate
	[[= ks::reflect::Net{ .bits = ANIMATION_PLAYBACKRATE_BITS, .low = -4.0, .high = 12.0f, .flags = SPROP_ROUNDUP } ]] [[= ks::reflect::Key{ .name = "playbackrate" } ]] ks::net::var< float > m_flPlaybackRate{ this };

private:
	[[= ks::reflect::Net{ .bits = -1 } ]] ks::net::var< ModelScaleType_t > m_ScaleType{ this };

public:
	void InitStepHeightAdjust( void );
	void SetIKGroundContactInfo( float minHeight, float maxHeight );
	void UpdateStepOrigin( void );

protected:
	float				m_flIKGroundContactTime;
	float				m_flIKGroundMinHeight;
	float				m_flIKGroundMaxHeight;

	float				m_flEstIkFloor; // debounced
	float				m_flEstIkOffset;

  	CIKContext			*m_pIk;
	int					m_iIKCounter;

public:
	Vector	GetStepOrigin_Impl( void ) const;
	QAngle	GetStepAngles_Impl( void ) const;

protected:
	bool				m_bSequenceFinished;// flag set when StudioAdvanceFrame moves across a frame boundry
	bool				m_bSequenceLoops;	// true if the sequence loops
	float				m_flDissolveStartTime;

	[[no_unique_address]] ks::net::sent_by_derived< "m_bClientSideRagdoll" > m_sentByDerived{ this };

	// was pev->frame
	[[= ks::reflect::Net{ .bits = ANIMATION_CYCLE_BITS, .low = 0.0f, .high = 1.0f, .flags = SPROP_CHANGES_OFTEN|SPROP_ROUNDDOWN, .table = "DT_ServerAnimationData" } ]] [[= ks::reflect::Key{ .name = "cycle" } ]] ks::net::var< float > m_flCycle{ this };
	[[= ks::reflect::Net{ .bits = ANIMATION_SEQUENCE_BITS, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Key{ .name = "sequence" } ]] ks::net::var< int > m_nSequence{ this };
	[[= ks::reflect::Net{ .bits = ANIMATION_POSEPARAMETER_BITS, .low = 0.0f, .high = 1.0f } ]] ks::net::array< float, NUM_POSEPAREMETERS > m_flPoseParameter{ this };	// must be private so manual mode works!
	[[= ks::reflect::Net{ .bits = 11, .low = 0.0f, .high = 1.0f, .flags = SPROP_ROUNDDOWN } ]] ks::net::array< float, NUM_BONECTRLS > m_flEncodedController{ this };		// bone controller setting (0..1)

	// Client-side animation (useful for looping animation objects)
	[[= ks::reflect::Net{ .bits = 1, .flags = SPROP_UNSIGNED } ]] ks::net::var< bool > m_bClientSideAnimation{ this };
	[[= ks::reflect::Net{ .bits = 1, .flags = SPROP_UNSIGNED } ]] ks::net::var< bool > m_bClientSideFrameReset{ this };

	[[= ks::reflect::Net{ .bits = EF_PARITY_BITS, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nNewSequenceParity{ this };
	[[= ks::reflect::Net{ .bits = EF_PARITY_BITS, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nResetEventsParity{ this };

	[[= ks::reflect::Net{} ]] [[= ks::reflect::Key{ .name = "SuppressAnimSounds" } ]] ks::net::var< bool > m_bSuppressAnimSounds{ this };

	// Incremented each time the entity is told to do a muzzle flash.
	// The client picks up the change and draws the flash.
	[[= ks::reflect::Net{ .bits = EF_MUZZLEFLASH_BITS, .flags = SPROP_UNSIGNED } ]] ks::net::var< unsigned char > m_nMuzzleFlashParity{ this };

	[[= ks::reflect::Net{} ]] ks::net::handle< CBaseEntity > m_hLightingOrigin{ this };
	ks::net::handle< CBaseEntity > m_hLightingOriginRelative{ this };

	[[= ks::reflect::Key{ .name = "LightingOriginHack" } ]] string_t m_iszLightingOriginRelative;	// for reading from the file only
	[[= ks::reflect::Key{ .name = "LightingOrigin" } ]] string_t m_iszLightingOrigin;			// for reading from the file only

	memhandle_t		m_boneCacheHandle;
	unsigned short	m_fBoneCacheFlags;		// Used for bone cache state on model

	[[= ks::reflect::Net{ .bits = 32 } ]] ks::net::var< float > m_flFrozen{ this };		// 0 - 1 amount that the model is frozen
	float				m_flMovementFrozen;	// How frozen are the movement parts
	float				m_flAttackFrozen;	// How frozen are the attacking parts
	float				m_flFrozenThawRate;	// amount it unfreezes per second
	float				m_flFrozenMax;		// maximum amount this entitiy is allowed to freeze

public:
	[[= ks::reflect::Key{ .name = "OnIgnite" } ]] COutputEvent m_OnIgnite;

private:
	CStudioHdr			*m_pStudioHdr;
	std::recursive_mutex	m_StudioHdrInitLock;
	std::recursive_mutex	m_BoneSetupMutex;

// FIXME: necessary so that cyclers can hack m_bSequenceFinished
friend class CBaseAnimatingOverlay;
friend class CFlexCycler;
friend class CCycler;
friend class CBlendingCycler;
};

class CAnimationLayer : public CMemZeroOnNew
{
public:
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	~CAnimationLayer();
private:
	[[= ks::reflect::NetTable{ .name = "DT_Animationlayer", .base = false } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS_NOBASE( CAnimationLayer );

	CAnimationLayer( void );
	void	Init( CBaseAnimatingOverlay *pOverlay );

	// float	SetBlending( int iBlender, float flValue, CBaseAnimating *pOwner );
	void	StudioFrameAdvance( float flInterval, CBaseAnimating *pOwner );
	void	DispatchAnimEvents( CBaseAnimating *eventHandler, CBaseAnimating *pOwner );
	void	SetOrder( int nOrder );

	float GetFadeout( float flCurTime );

	// For CNetworkVars.
	void NetworkStateChanged();
	void NetworkStateChanged( void *pVar );

public:

#define ANIM_LAYER_KILLME		0x0004
#define ANIM_LAYER_CHECKACCESS	0x0010
#define ANIM_LAYER_DYING		0x0020

	int		m_fFlags;

	bool	m_bSequenceFinished;
	bool	m_bLooping;

	[[= ks::reflect::Net{ .bits = ANIMATION_SEQUENCE_BITS, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nSequence{ this };
	[[= ks::reflect::Net{ .bits = ANIMATION_CYCLE_BITS, .low = 0.0f, .high = 1.0f, .flags = SPROP_ROUNDDOWN } ]] ks::net::var< float > m_flCycle{ this };
	[[= ks::reflect::Net{ .bits = WEIGHT_BITS, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_flPlaybackRate{ this };
	[[= ks::reflect::Net{ .bits = ANIMATION_CYCLE_BITS, .low = 0.0f, .high = 1.0f, .flags = SPROP_ROUNDDOWN } ]] ks::net::var< float > m_flPrevCycle{ this };
	[[= ks::reflect::Net{ .bits = WEIGHT_BITS, .low = 0.0f, .high = 1.0f } ]] ks::net::var< float > m_flWeight{ this };
	[[= ks::reflect::Net{ .bits = WEIGHT_BITS, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_flWeightDeltaRate{ this };

	float	m_flBlendIn; // start and end blend frac (0.0 for now blend)
	float	m_flBlendOut;

	float	m_flKillRate;
	float	m_flKillDelay;

	float	m_flLayerAnimtime;
	float	m_flLayerFadeOuttime;

	// dispatch flags
	CStudioHdr *m_pDispatchedStudioHdr;
	int		m_nDispatchedSrc;
	int		m_nDispatchedDst;

	// For checking for duplicates
	Activity	m_nActivity;

	// order of layering on client
	int		m_nPriority;
	[[= ks::reflect::Net{ .bits = ORDER_BITS, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nOrder{ this };
	int		GetOrder( void ) { return m_nOrder; }

	bool	IsActive( void ) { return ((m_fFlags & ANIM_LAYER_ACTIVE) != 0); }
	bool	IsAutokill( void ) { return ((m_fFlags & ANIM_LAYER_AUTOKILL) != 0); }
	bool	IsKillMe( void ) { return ((m_fFlags & ANIM_LAYER_KILLME) != 0); }
	bool	IsAutoramp( void ) { return (m_flBlendIn != 0.0 || m_flBlendOut != 0.0); }
	void	KillMe( void ) { m_fFlags |= ANIM_LAYER_KILLME; }
	void	Dying( void ) { m_fFlags |= ANIM_LAYER_DYING; }
	bool	IsDying( void ) { return ((m_fFlags & ANIM_LAYER_DYING) != 0); }
	void	Dead( void ) { m_fFlags &= ~ANIM_LAYER_DYING; }
	bool	NoEvents( void ) { return ((m_fFlags & ANIM_LAYER_NOEVENTS) != 0); }

	void	SetSequence( int nSequence );
	void	SetCycle( float flCycle );
	void	SetPrevCycle( float flCycle );
	void	SetPlaybackRate( float flPlaybackRate );
	void	SetWeight( float flWeight );
	void	SetWeightDeltaRate( float flDelta );

	int		GetSequence( ) const;
	float	GetCycle( ) const;
	float	GetPrevCycle( ) const;
	float	GetPlaybackRate( ) const;
	float	GetWeight( ) const;
	float	GetWeightDeltaRate( ) const;

	bool	IsAbandoned( void );
	void	MarkActive( void );

	float	m_flLastEventCheck;

	float	m_flLastAccess;

	// Network state changes get forwarded here.
	CBaseAnimatingOverlay *m_pOwnerEntity;

	DECLARE_SIMPLE_DATADESC();
};

class CBaseAnimatingOverlay : public CBaseAnimating
{
	[[no_unique_address]] ks::kind_stamp< CBaseAnimatingOverlay > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_BaseAnimatingOverlay" } ]]
	[[= ks::reflect::SubTable<"overlay_vars", &DT_OverlayVars::g_SendTable, nullptr, true>{} ]]
	[[= ks::reflect::NetTable{ .name = "DT_OverlayVars", .base = false } ]]
	// 15, i.e. CBaseAnimatingOverlay::MAX_OVERLAYS -- the class is incomplete here
	[[= ks::reflect::UtlVec<"m_AnimOverlay", 15, &DT_Animationlayer::g_SendTable, nullptr, "DT_OverlayVars">{} ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CBaseAnimatingOverlay, CBaseAnimating );

public:
	// Out of line (BaseAnimatingOverlay.cpp): an implicit one read lazily from the module ICEs GCC in
	// CreateEntityOfType< leaf >.
	CBaseAnimatingOverlay();
	~CBaseAnimatingOverlay();

	enum
	{
		MAX_OVERLAYS = 15,
	};

private:
	std::vector< CAnimationLayer > m_AnimOverlay;
	//int				m_nActiveLayers;
	//int				m_nActiveBaseLayers;

public:

	CBaseAnimatingOverlay *	GetBaseAnimatingOverlay_Impl() { return this; }

	void	OnRestore_Impl();
	void	SetModel_Impl( const char *szModelName );

	void	StudioFrameAdvance_Impl();
	void	DispatchAnimEvents_Impl ( CBaseAnimating *eventHandler );
	void	GetSkeleton_Impl( CStudioHdr *pStudioHdr, BoneVector pos[], BoneQuaternionAligned q[], int boneMask );

	int		AddGestureSequence( int sequence, bool autokill = true );
	int		AddGestureSequence( int sequence, float flDuration, bool autokill = true );
	int		AddGesture( Activity activity, bool autokill = true );
	int		AddGesture( Activity activity, float flDuration, bool autokill = true );
	bool	IsPlayingGesture( Activity activity );
	void	RestartGesture( Activity activity, bool addifmissing = true, bool autokill = true );
	void	RemoveGesture( Activity activity );
	void	RemoveAllGestures( void );

	int		AddLayeredSequence( int sequence, int iPriority );

	void	SetLayerPriority( int iLayer, int iPriority );

	bool	IsValidLayer( int iLayer );

	void	SetLayerDuration( int iLayer, float flDuration );
	float	GetLayerDuration( int iLayer );

	void	SetLayerCycle( int iLayer, float flCycle );
	void	SetLayerCycle( int iLayer, float flCycle, float flPrevCycle );
	float	GetLayerCycle( int iLayer );

	void	SetLayerPlaybackRate( int iLayer, float flPlaybackRate );
	void	SetLayerWeight( int iLayer, float flWeight );
	float	GetLayerWeight( int iLayer );
	void	SetLayerBlendIn( int iLayer, float flBlendIn );
	void	SetLayerBlendOut( int iLayer, float flBlendOut );
	void	SetLayerAutokill( int iLayer, bool bAutokill );
	void	SetLayerLooping( int iLayer, bool bLooping );
	void	SetLayerNoRestore( int iLayer, bool bNoRestore );
	void	SetLayerNoEvents( int iLayer, bool bNoEvents );

	Activity	GetLayerActivity( int iLayer );
	int			GetLayerSequence( int iLayer );

	int		FindGestureLayer( Activity activity );

	void	RemoveLayer( int iLayer, float flKillRate = 0.2, float flKillDelay = 0.0 );
	void	FastRemoveLayer( int iLayer );

	CAnimationLayer *GetAnimOverlay( int iIndex, bool bUseOrder = true );
	int GetNumAnimOverlays() const;
	void SetNumAnimOverlays( int num );

	void VerifyOrder( void );

	bool	HasActiveLayer( void );

	bool UpdateDispatchLayer( CAnimationLayer *pLayer, CStudioHdr *pWeaponStudioHdr, int iSequence );
	bool UpdateDispatchLayer_Impl( CAnimationLayer *pLayer, CStudioHdr *pWeaponStudioHdr, int iSequence );
	void AccumulateDispatchedLayers( CBaseAnimatingOverlay *pWeapon, CStudioHdr *pWeaponStudioHdr, IBoneSetup &boneSetup, BoneVector pos[], BoneQuaternion q[], float currentTime );
	void RegenerateDispatchedLayers( IBoneSetup &boneSetup, BoneVector pos[], BoneQuaternion q[], float currentTime );

private:
	int		AllocateLayer( int iPriority = 0 ); // lower priorities are processed first

	DECLARE_SERVERCLASS();
	DECLARE_DATADESC();
	DECLARE_PREDICTABLE();
};



// ------------------------------------------------------------------------------------------------ //
// CSequenceTransitioner declaration.
// ------------------------------------------------------------------------------------------------ //
class CSequenceTransitioner
{
public:
	void CheckForSequenceChange(
		// Describe the current animation state with these parameters.
		CStudioHdr *hdr,
		int nCurSequence,

		// Even if the sequence hasn't changed, you can force it to interpolate from the previous
		// spot in the same sequence to the current spot in the same sequence by setting this to true.
		bool bForceNewSequence,

		// Follows EF_NOINTERP.
		bool bInterpolate
		);

	void UpdateCurrent(
		// Describe the current animation state with these parameters.
		CStudioHdr *hdr,
		int nCurSequence,
		float flCurCycle,
		float flCurPlaybackRate,
		float flCurTime
		);

	void RemoveAll( void ) { m_animationQueue.clear(); };

public:
	std::vector< CAnimationLayer >	m_animationQueue;
};

// The animation state of a CS player or hostage (methods in cstrike15/cs_playeranimstate.cpp and ambientgeneric.cpp).
class CCSPlayerAnimState
{
public:
	DECLARE_CLASS_NOBASE( CCSPlayerAnimState );
	friend CCSPlayerAnimState* CreatePlayerAnimState( CBaseAnimatingOverlay *pEntity, ICSPlayerAnimStateHelpers *pHelpers, LegAnimType_t legAnimType, bool bUseAimSequences );
	friend CCSPlayerAnimState* CreateHostageAnimState( CBaseAnimatingOverlay *pEntity, ICSPlayerAnimStateHelpers *pHelpers, LegAnimType_t legAnimType, bool bUseAimSequences );

	enum
	{
		TURN_NONE = 0,
		TURN_LEFT,
		TURN_RIGHT
	};

						CCSPlayerAnimState();
	~CCSPlayerAnimState() noexcept;

	void Init( CBaseAnimatingOverlay *pPlayer, const CModAnimConfig &config );
	// Destroys the object (as its implementation class).
	void Release() { delete this; }

	// Update() and DoAnimationEvent() together maintain the entire player's animation state.
	//
	// Update() maintains the the lower body animation (the player's m_nSequence)
	// and the upper body overlay based on the player's velocity and look direction.
	//
	// It also modulates these based on events triggered by DoAnimationEvent.
	void Update( float eyeYaw, float eyePitch );

	// This is called by the client when a new player enters the PVS to clear any events
	// the dormant version of the entity may have been playing.
	void ClearAnimationState(  );

	// This is called every frame to prepare the animation layers to be filled with data
	// since we reconstruct them every frame (in case they get stomped by the networking
	// or anything else).
	void ClearAnimationLayers(  );

	// The client uses this to figure out what angles to render the entity with (since as the guy turns,
	// it will change his body_yaw pose parameter before changing his rendered angle).
	const QAngle& GetRenderAngles(  );

	void SetForceAimYaw( bool bForce );

	void ModifyTauntDuration( float flTimingChange );

	// This is called by both the client and the server in the same way to trigger events for
	// players firing, jumping, throwing grenades, etc.
	void DoAnimationEvent( PlayerAnimEvent_t event, int nData = 0 );

	// Returns true if we're playing the grenade prime or throw animation.
	bool IsThrowingGrenade(  );
	bool ShouldHideGrenadeDuringThrow(  );

// Overrideables.
public:

	bool ShouldUpdateAnimState();

	// This is called near the start of each frame.
	// The base class figures out the main sequence and the aim sequence, and derived
	// classes can overlay whatever other animations they want.
	void ComputeSequences( CStudioHdr *pStudioHdr );

	// This is called to figure out what the main activity is. The mod-specific class
	// overrides this to handle events like jumping, firing, etc.
	Activity CalcMainActivity(  );

	// This is called to calculate the aim layer sequence. It usually figures out the
	// animation prefixes and suffixes and calls CalcSequenceIndex().
	int CalcAimLayerSequence( float *flCycle, float *flAimSequenceWeight, bool bForceIdle );

	// This lets server-controlled idle sequences to play unchanged on the client
	bool ShouldChangeSequences( void ) const;

	// If this returns true, then it will blend the current aim layer sequence with an idle aim layer
	// sequence based on how fast the character is moving, so it doesn't play the upper-body run at
	// full speed if he's moving really slowly.
	//
	// We return false on this for animations that don't have blends, like reloads.
	bool ShouldBlendAimSequenceToIdle();

	// For the body left/right rotation, some models use a pose parameter and some use a bone controller.
	float SetOuterBodyYaw( float flValue );

	// Return true if the player is allowed to move.
	bool CanThePlayerMove(  );

	// This is called every frame to see what the maximum speed the player can move is.
	// It is used to determine where to put the move_x/move_y pose parameters or to
	// determine the animation playback rate, based on the player's movement speed.
	// The return value from here is interpolated so the playback rate or pose params don't move sharply.
	float GetCurrentMaxGroundSpeed(  );

	// Display Con_NPrint output about the animation state. This is called if
	// we're on the client and if cl_showanimstate holds the current entity's index.
	void DebugShowAnimStateFull( int iStartLine );

	void DebugShowAnimState( int iStartLine );
	void AnimStatePrintf( int iLine, const char *pMsg, ... );
	void AnimStateLog( const char *pMsg, ... );

	// Calculate the playback rate for movement layer
	float CalcMovementPlaybackRate( bool *bIsMoving );

	// Allow inheriting classes to translate their desired activity, while keeping all
	// internal ACT comparisons using the base activity
	Activity TranslateActivity( Activity actDesired ) { return actDesired; }

	// Allow inheriting classes to override SelectWeightedSequence
	int SelectWeightedSequence( Activity activity );

public:

	void				GetPoseParameters( CStudioHdr *pStudioHdr, float poseParameter[MAXSTUDIOPOSEPARAM] );

	CBaseAnimatingOverlay	*GetOuter() const;

	void				RestartMainSequence();

	float GetFeetYawRate( void );

// Helpers for the derived classes to use.
protected:


	Activity GetCurrentMainSequenceActivity() const;

	void				GetOuterAbsVelocity( Vector& vel ) const;
	float				GetOuterXYSpeed() const;

	// How long has it been since we cleared the animation state?
	float				TimeSinceLastAnimationStateClear() const;

	float				GetEyeYaw() const { return m_flEyeYaw; }

	void				SetOuterPoseParameter( int iParam, float flValue );

protected:

	CModAnimConfig		m_AnimConfig;
	CBaseAnimatingOverlay	*m_pOuter;

protected:
	int			ConvergeAngles( float goal,float maxrate, float maxgap, float dt, float& current );
	void		ComputePoseParam_MoveYaw( CStudioHdr *pStudioHdr );
	void		ComputePoseParam_BodyPitch( CStudioHdr *pStudioHdr );
	void		ComputePoseParam_BodyYaw();

	void		ResetGroundSpeed( void );
	bool		ShouldResetGroundSpeed( Activity oldActivity, Activity idealActivity );

protected:
	// The player's eye yaw and pitch angles.
	float m_flEyeYaw;
	float m_flEyePitch;

	// The following variables are used for tweaking the yaw of the upper body when standing still and
	//  making sure that it smoothly blends in and out once the player starts moving
	// Direction feet were facing when we stopped moving
	float				m_flGoalFeetYaw;

	float				m_flCurrentFeetYaw;
	bool				m_bCurrentFeetYawInitialized;

	bool				m_bForceAimYaw;

	float				m_flCurrentTorsoYaw;

	// To check if they are rotating in place
	float				m_flLastYaw;

	// Time when we stopped moving
	float				m_flLastTurnTime;

	// One of the above enums
	int					m_nTurningInPlace;

	QAngle				m_angRender;

	Vector2D			m_vLastMovePose;

	bool				m_bInFootPlantIdleTurn;
	float				m_flFootPlantIdleTurnCycle;
	bool				m_bFootPlantIdleNeedToLiftFeet;

	float				m_flPoseParamTargetDampenedScaleIdeal;

private:

	// Update the prone state machine.
	void		UpdateProneState();


	Activity			BodyYawTranslateActivity( Activity activity );

	void				EstimateYaw();

	bool		ShouldResetMainSequence( int iCurrentSequence, int iNewSequence );
	void				ComputeMainSequence();
	void				ComputeAimSequence();

	void				ComputePlaybackRate();

	void				ResetCycleAcrossCustomActivityChange( Activity iCurrent, Activity iNew );

	void UpdateInterpolators();
	float GetInterpolatedGroundSpeed();

private:

	float m_flMaxGroundSpeed;

	float m_flLastAnimationStateClearTime;

	// If he's using 8-way blending, then we blend to this idle
	int m_iCurrent8WayIdleSequence;
	int m_iCurrent8WayCrouchIdleSequence;

	// Last activity we've used on the lower body. Used to determine if animations should restart.
	Activity m_eCurrentMainSequenceActivity;

	float				m_flGaitYaw;
	float				m_flStoredCycle;

	void UpdateAimSequenceLayers(
		float flCycle,
		int iFirstLayer,
		bool bForceIdle,
		CSequenceTransitioner *pTransitioner,
		float flWeightScale
		);

	void OptimizeLayerWeights( int iFirstLayer, int nLayers );

protected:

	// This gives us smooth transitions between aim anim sequences on the client.
	CSequenceTransitioner	m_HighAimSequenceTransitioner;
	CSequenceTransitioner	m_LowAimSequenceTransitioner;
protected:
	// the shared parts the CS methods of the same name build on
	float BaseGetFeetYawRate();
	void BaseClearAnimationState();
	void BaseDebugShowAnimState( int iStartLine );
	void BaseComputeSequences( CStudioHdr *pStudioHdr );
	void BaseUpdate( float eyeYaw, float eyePitch );

// former CCSPlayerAnimState members
public:
	void InitCS( CBaseAnimatingOverlay *pPlayer, ICSPlayerAnimStateHelpers *pHelpers, LegAnimType_t legAnimType, bool bUseAimSequences );
	
protected:

	int CalcFireLayerSequence(PlayerAnimEvent_t animEvent);
	void ComputeFireSequence( CStudioHdr *pStudioHdr );

	void ComputeDeploySequence( CStudioHdr *pStudioHdr );
	int CalcDeployLayerSequence( void );

	void ComputeReloadSequence( CStudioHdr *pStudioHdr );
	int CalcReloadLayerSequence( PlayerAnimEvent_t animEvent );

	void ComputeSilencerChangeSequence( CStudioHdr *pStudioHdr );
	int CalcSilencerChangeLayerSequence( PlayerAnimEvent_t animEvent );

	int CalcFlashedLayerSequence( CBaseCombatCharacter *pBaseCombatCharacter );
	void ComputeFlashedSequence( CStudioHdr *pStudioHdr );

	int CalcFlinchLayerSequence( CBaseCombatCharacter *pBaseCombatCharacter );
	void ComputeFlinchSequence( CStudioHdr *pStudioHdr );

	int CalcTauntLayerSequence( CBaseCombatCharacter *pBaseCombatCharacter );
	void ComputeTauntSequence( CStudioHdr *pStudioHdr );

	void ComputeFootPlantSequence(CStudioHdr *pStudioHdr);

	bool IsOuterGrenadePrimed();
	void ComputeGrenadeSequence( CStudioHdr *pStudioHdr );
	int CalcGrenadePrimeSequence();
	int CalcGrenadeThrowSequence( bool bUnderhand = false );
	int GetOuterGrenadeThrowCounter();

	const char* GetWeaponSuffix();
	bool HandleJumping();

	void UpdateLayerSequenceGeneric( CStudioHdr *pStudioHdr, int iLayer, bool &bEnabled, float &flCurCycle, int &iSequence, bool bWaitAtEnd, float flWeight = 1.0f );

	int CalcSequenceIndex( const char *pBaseName, ... );

	bool ActiveWeaponIsDeployed();

	float GetTimeSinceLastActChange();
	void UpdateTimeSinceLastActChange();

private:

	// Current state variables.
	bool m_bJumping;			// Set on a jump event.
	float m_flJumpStartTime;
	bool m_bFirstJumpFrame;
	
	float m_flPostLandCrouchEndTime;
	
	// Aim sequence plays reload while this is on.
	bool m_bReloading;
	float m_flReloadCycle;
	int m_iReloadSequence;
	float m_flReloadHoldEndTime;	// Intermediate shotgun reloads get held a fraction of a second

	// Sequence for silencer changing
	bool m_bSilencerChanging;
	float m_flSilencerChangeCycle;
	int m_iSilencerChangeSequence;

	// Sequence for flashbang reaction
	float m_flFlashedAmountDelayed;
	float m_flFlashedAmount;
	float m_flLastFlashDuration;
	int m_iFlashedSequence;

	// Sequence for flinches
	float m_flFlinchStartTime;
	float m_flFlinchLength;
	int m_nFlinchSequence;

	// Sequence for taunts
	float m_flTauntStartTime;
	float m_flTauntLength;
	int m_nTauntSequence;

	// Deploy sequence
	bool m_bDeploying;
	int m_iDeploySequence;
	float m_flDeployCycle;

	int m_iCurrentAimSequence;
	float m_flTargetMaxSpeed;
	float m_flCurrentMaxSpeed;

	int m_iIdleFireSequence;

	// This is set to true if ANY animation is being played in the fire layer.
	bool m_bFiring;						// If this is on, then it'll continue the fire animation in the fire layer
										// until it completes.
	int m_iFireSequence;				// (For any sequences in the fire layer, including grenade throw).
	float m_flFireCycle;
	PlayerAnimEvent_t m_delayedFire;	// if we fire while reloading, delay the fire by one frame so we can cancel the reload first
	PlayerAnimEvent_t m_activeFireEvent;// The current or last set fire event.

	// These control grenade animations.
	bool m_bThrowingGrenade;
	bool m_bPrimingGrenade;
	float m_flGrenadeCycle;
	int m_iGrenadeSequence;
	int m_iLastThrowGrenadeCounter;	// used to detect when the guy threw the grenade.

	bool m_bTryingToRunAfterJump;		// State information that allows us to skip the transition animations to running right after a jump.
	Activity m_CurrentActivity;

	CCSPlayer *m_pPlayer;

	// m_iDeployedWeaponID is the active weapon used for animations.  It does not necessarily line up with what the player has active
	// since the animation system uses events that have higher latency than networked variables.
	// Having our own weapon id will make sure we play animations with the correct weapon.
	CSWeaponID m_iDeployedWeaponID;
	float m_flWeaponSwitchTime;

	ICSPlayerAnimStateHelpers *m_pHelpers;

	void CheckCachedSequenceValidity( void );
	void ClearAnimationLayer( int layer );

	int m_sequenceCache[ ACT_CROUCHIDLE+1 ];	// Cache the first N sequences, since we don't have weights.
	int m_cachedModelIndex;						// Model index for which the sequence cache is valid.

	float m_flLastActChangeTime;
	Activity m_LastActivity;

	// The hostage animation mechanism (CreateHostageAnimState): its own main activity and feet yaw rate.
	bool m_bHostage;
	Activity m_HostageActivity;
	Activity CalcHostageMainActivity();
};







class CBoneMergeCache
{
public:

	CBoneMergeCache();

	void Init( CBaseAnimating *pOwner );

	// Updates the lookups that let it merge bones quickly.
	void UpdateCache();

	// This copies the transform from all bones in the followed entity that have
	// names that match our bones.
	void BuildMatricesWithBoneMerge( const CStudioHdr *pStudioHdr, const QAngle& angles,
		const Vector& origin, const Vector pos[MAXSTUDIOBONES],
		const Quaternion q[MAXSTUDIOBONES], matrix3x4_t bonetoworld[MAXSTUDIOBONES],
		CBaseAnimating *pParent, CBoneCache *pParentCache, int boneMask );

	void MergeMatchingPoseParams( void );

	void CopyFromFollow( const BoneVector followPos[], const BoneQuaternion followQ[], int boneMask, BoneVector myPos[], BoneQuaternion myQ[] );
	void CopyToFollow( const BoneVector myPos[], const BoneQuaternion myQ[], int boneMask, BoneVector followPos[], BoneQuaternion followQ[] );
	bool IsCopied( );

	// Returns true if the specified bone is one that gets merged in MergeMatchingBones.
	int IsBoneMerged( int iBone ) const;

	// Gets the origin for the first merge bone on the parent.
	bool GetAimEntOrigin( Vector *pAbsOrigin, QAngle *pAbsAngles );
	bool GetRootBone( matrix3x4_t &rootBone );

	void ForceCacheClear( void ) { m_bForceCacheClear = true; UpdateCache(); }

	const unsigned short *GetRawIndexMapping( void ) { return &m_iRawIndexMapping[0]; }

protected:

	// This is the entity that we're keeping the cache updated for.
	CBaseAnimating *m_pOwner;

	// All the cache data is based off these. When they change, the cache data is regenerated.
	// These are either all valid pointers or all NULL.
	CBaseAnimating *m_pFollow;
	CStudioHdr		*m_pFollowHdr;
	const studiohdr_t *m_pFollowRenderHdr;
	CStudioHdr		*m_pOwnerHdr;
	const studiohdr_t *m_pOwnerRenderHdr;

	// keeps track if this entity is part of a reverse bonemerge
	int				m_nCopiedFramecount;

	// This is the mask we need to use to set up bones on the followed entity to do the bone merge
	int				m_nFollowBoneSetupMask;

	// Cache data.
	class CMergedBone
	{
	public:
		unsigned short m_iMyBone;		// index of MergeCache's owner's bone
		unsigned short m_iParentBone;	// index of m_pFollow's matching bone
	};

	// This is an array of pose param indices on the follower to pose param indices on the owner
	int				m_nOwnerToFollowPoseParamMapping[MAXSTUDIOPOSEPARAM];

	std::vector< CMergedBone > m_MergedBones;
	std::vector< bool > m_BoneMergeBits;	// One bit for each bone. The bit is set if the bone gets merged.

	unsigned short m_iRawIndexMapping[ MAXSTUDIOBONES ];

	bool m_bForceCacheClear;
};

class IPositionWatcher : public IWatcherCallback
{
public:
	void NotifyPositionChanged( CBaseEntity *pEntity );
	void NotifyPositionChanged_Impl( CBaseEntity *pEntity ) = delete;

	// The implementing entity class (the closed set over the entity classes deriving from this,
	// entity_kinds.cppm), set when the entity is made.
	std::uint16_t m_mixinKind = 0;
};

// ==========================================================================================
// flex and speech (former :flex)
// ==========================================================================================

//-----------------------------------------------------------------------------
// Purpose: Animated characters who have vertex flex capability (e.g., facial expressions)
//-----------------------------------------------------------------------------
class CBaseFlex : public CBaseAnimatingOverlay
{
	[[no_unique_address]] ks::kind_stamp< CBaseFlex > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_BaseFlex" } ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CBaseFlex, CBaseAnimatingOverlay );
public:
	DECLARE_SERVERCLASS();
	DECLARE_DATADESC();
	DECLARE_PREDICTABLE();
	// script description
	ScriptClassDesc_t *GetScriptDesc_Impl();

	// Construction
						CBaseFlex( void );
						~CBaseFlex( void );

	void		SetModel_Impl( const char *szModelName );
	CStudioHdr *OnNewModel_Impl();

	void Blink( );

	void		SetViewtarget( const Vector &viewtarget );
	const Vector		&GetViewtarget( void ) const;

	void				SetFlexWeight( char *szName, float value );
	void				SetFlexWeight( LocalFlexController_t index, float value );
	float				GetFlexWeight( char *szName );
	float				GetFlexWeight( LocalFlexController_t index );

	// Look up flex controller index by global name
	LocalFlexController_t	FindFlexController( const char *szName );
	void				EnsureTranslations( const flexsettinghdr_t *pSettinghdr );

	// Keep track of what scenes are being played
	void				StartChoreoScene( CChoreoScene *scene );
	void				RemoveChoreoScene( CChoreoScene *scene, bool canceled = false );

	// Start the specifics of an scene event
	bool		StartSceneEvent( CSceneEventInfo *info, CChoreoScene *scene, CChoreoEvent *event, CChoreoActor *actor, CBaseEntity *pTarget );

	// Manipulation of events for the object
	// Should be called by think function to process all scene events
	// The default implementation resets m_flexWeight array and calls
	//  AddSceneEvents
	void ProcessSceneEvents( void );
	void ProcessSceneEvents_Impl( void );

	// Assumes m_flexWeight array has been set up, this adds the actual currently playing
	//  expressions to the flex weights and adds other scene events as needed
	bool		ProcessSceneEvent( CSceneEventInfo *info, CChoreoScene *scene, CChoreoEvent *event );

	// Remove all playing events
	void				ClearSceneEvents( CChoreoScene *scene, bool canceled );

	// Stop specifics of event
	bool		ClearSceneEvent( CSceneEventInfo *info, bool fastKill, bool canceled );

	// Add the event to the queue for this actor
	void				AddSceneEvent( CChoreoScene *scene, CChoreoEvent *event, CBaseEntity *pTarget = nullptr, CSceneEntity* pSceneEntity = nullptr );

	// Remove the event from the queue for this actor
	void				RemoveSceneEvent( CChoreoScene *scene, CChoreoEvent *event, bool fastKill );

	// Checks to see if the event should be considered "completed"
	bool				CheckSceneEvent( float currenttime, CChoreoScene *scene, CChoreoEvent *event );

	// Checks to see if a event should be considered "completed"
	bool		CheckSceneEventCompletion( CSceneEventInfo *info, float currenttime, CChoreoScene *scene, CChoreoEvent *event );

	// Finds the layer priority of the current scene
	int					GetScenePriority( CChoreoScene *scene );

	// Returns true if the actor is not currently in a scene OR if the actor
	//  is in a scene, but a PERMIT_RESPONSES event is active and the permit time
	//  period has enough time remaining to handle the response in full.
	bool				PermitResponse( float response_length );

	// Set response end time (0 to clear response blocking)
	void				SetPermitResponse( float endtime );

	void				SentenceStop( void ) { EmitSound( "Default.Null" ); }

	float		PlayScene( const char *pszScene, float flDelay = 0.0f, AI_Response *response = nullptr, IRecipientFilter *filter = nullptr );
	float		ScriptPlayScene( const char *pszScene, float flDelay = 0.0f );
	float		PlayAutoGeneratedSoundScene( const char *soundname );
	// Returns the script instance of the scene entity associated with our oldest ("top level") scene event
	HSCRIPT		ScriptGetOldestScene( void );
	HSCRIPT		ScriptGetSceneByIndex( int index );

protected:
	// For handling .vfe files
	// Search list, or add if not in list
	const void			*FindSceneFile( const char *filename );

	// Find setting by name
	const flexsetting_t *FindNamedSetting( const flexsettinghdr_t *pSettinghdr, const char *expr );

	// Called at the lowest level to actually apply an expression
	void				AddFlexSetting( const char *expr, float scale, const flexsettinghdr_t *pSettinghdr, bool newexpression );

	// Called at the lowest level to actually apply a flex animation
	void				AddFlexAnimation( CSceneEventInfo *info );

	bool				HasSceneEvents() const;
	bool				IsRunningSceneMoveToEvent();

	LocalFlexController_t	FlexControllerLocalToGlobal( const flexsettinghdr_t *pSettinghdr, int key );

private:
	// Starting various expression types

	bool RequestStartSequenceSceneEvent( CSceneEventInfo *info, CChoreoScene *scene, CChoreoEvent *event, CChoreoActor *actor, CBaseEntity *pTarget );
	bool RequestStartGestureSceneEvent( CSceneEventInfo *info, CChoreoScene *scene, CChoreoEvent *event, CChoreoActor *actor, CBaseEntity *pTarget );

	bool HandleStartSequenceSceneEvent( CSceneEventInfo *info, CChoreoScene *scene, CChoreoEvent *event, CChoreoActor *actor );
	bool HandleStartGestureSceneEvent( CSceneEventInfo *info, CChoreoScene *scene, CChoreoEvent *event, CChoreoActor *actor );
	bool StartFacingSceneEvent( CSceneEventInfo *info, CChoreoScene *scene, CChoreoEvent *event, CChoreoActor *actor, CBaseEntity *pTarget );
	bool StartMoveToSceneEvent( CSceneEventInfo *info, CChoreoScene *scene, CChoreoEvent *event, CChoreoActor *actor, CBaseEntity *pTarget );

	// Processing various expression types
	bool ProcessFlexAnimationSceneEvent( CSceneEventInfo *info, CChoreoScene *scene, CChoreoEvent *event );
	bool ProcessFlexSettingSceneEvent( CSceneEventInfo *info, CChoreoScene *scene, CChoreoEvent *event );
	bool ProcessSequenceSceneEvent( CSceneEventInfo *info, CChoreoScene *scene, CChoreoEvent *event );
	bool ProcessGestureSceneEvent( CSceneEventInfo *info, CChoreoScene *scene, CChoreoEvent *event );
	bool ProcessFacingSceneEvent( CSceneEventInfo *info, CChoreoScene *scene, CChoreoEvent *event );
	bool ProcessMoveToSceneEvent( CSceneEventInfo *info, CChoreoScene *scene, CChoreoEvent *event );
	bool ProcessLookAtSceneEvent( CSceneEventInfo *info, CChoreoScene *scene, CChoreoEvent *event );

	// Set playing the scene sequence
public:
	bool EnterSceneSequence( CChoreoScene *scene, CChoreoEvent *event, bool bRestart = false );
private:
	bool ExitSceneSequence( void );

private:
	[[= ks::reflect::Net{ .bits = 12, .low = 0.0f, .high = 1.0f, .flags = SPROP_ROUNDDOWN } ]] ks::net::array< float, MAXSTUDIOFLEXCTRL > m_flexWeight{ this };	// indexed by model local flexcontroller

	// Vector from actor to eye target
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_viewtarget{ this };

	// Blink state
	[[= ks::reflect::Net{ .bits = 1, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_blinktoggle{ this };

	// Array of active SceneEvents, in order oldest to newest
	std::vector< CSceneEventInfo >		m_SceneEvents;

	// Mapping for each loaded scene file used by this actor: local flex controller index -> global
	std::map< const flexsettinghdr_t *, std::vector< LocalFlexController_t > > m_LocalToGlobal;

	// The NPC is in a scene, but another .vcd (such as a short wave to say in response to the player doing something )
	//  can be layered on top of this actor (assuming duration matches, etc.
	float				m_flAllowResponsesEndTime;

	// List of actively playing scenes
	std::vector< CChoreoScene * >		m_ActiveChoreoScenes;
	bool				m_bUpdateLayerPriorities;

public:
	bool				IsSuppressedFlexAnimation( CSceneEventInfo *info );

private:
	// last time a foreground flex animation was played
	float				m_flLastFlexAnimationTime;

public:
	void DoBodyLean( void );

	void Teleport_Impl( const Vector *newPosition, const QAngle *newAngles, const Vector *newVelocity, bool bUseSlowHighAccuracyContacts = true );

};






//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------

class CFlexCycler : public CBaseFlex
{
	[[no_unique_address]] ks::kind_stamp< CFlexCycler > m_kindStamp{ this };
private:
	DECLARE_CLASS( CFlexCycler, CBaseFlex );
public:
	DECLARE_DATADESC();

	CFlexCycler() { m_iszSentence = NULL_STRING; m_sentence = 0; }
	void GenericCyclerSpawn(char *szModel, Vector vecMin, Vector vecMax);
	int	ObjectCaps_Impl( void ) { return (BaseClass::ObjectCaps_Impl() | FCAP_IMPULSE_USE); }
	int OnTakeDamage_Impl( const CTakeDamageInfo &info );
	void Spawn_Impl( void );
	void Think_Impl( void );

	void ProcessSceneEvents_Impl( void );

	// Don't treat as a live target
	bool IsAlive( void );
	bool IsAlive_Impl( void ) { return false; }

	float m_flextime;
	LocalFlexController_t m_flexnum;
	float m_flextarget[64];
	float m_blinktime;
	float m_looktime;
	Vector m_lookTarget;
	float m_speaktime;
	int	m_istalking;
	int	m_phoneme;

	[[= ks::reflect::Key{ .name = "Sentence" } ]] string_t m_iszSentence;
	int m_sentence;

	void SetFlexTarget( LocalFlexController_t flexnum );
	LocalFlexController_t LookupFlex( const char *szTarget );
};

// Purpose: Class data for an AI Concept, an atom of response-driven dialog.

class CAI_Concept : public ResponseRules::CRR_Concept
{
public:
	CAI_Concept() {};
	// construct concept from a string.
	CAI_Concept(const char *fromString) : CRR_Concept(fromString) {} ;

	// get/set BS
	inline EHANDLE GetSpeaker() const { return m_hSpeaker; }
	inline void SetSpeaker(EHANDLE val) { m_hSpeaker = val; }

	/*
	inline EHANDLE GetTarget() const { return m_hTarget; }
	inline void SetTarget(EHANDLE val) { m_hTarget = val; }
	inline EHANDLE GetTopic() const { return m_hTopic; }
	inline void SetTopic(EHANDLE val) { m_hTopic = val; }
	*/

protected:
	EHANDLE m_hSpeaker;

	/*
	EHANDLE m_hTarget;
	EHANDLE m_hTopic;
	*/
};

typedef CAI_Concept AIConcept_t;

// Allows you to postpone AI speech concepts to a later time, or to direct them to
// a specific character, or all of them.
class CResponseQueue
{
	//////////////////// Local types ////////////////////
public:

	// We pack up contexts to send along with the concept.
	// For now I'll just copy criteria sets, but it will be better to do something
	// more efficient in the future.
	typedef AI_CriteriaSet DeferredContexts_t;

	struct CFollowupTargetSpec_t ///< to whom a followup is directed. Can be a specific entity or something more exotic.
	{
		DeferredResponseTarget_t m_iTargetType; ///< ANY, ALL, or SPECIFIC. If specific, pass through a handle to:
		EHANDLE	m_hHandle; ///< a specific target for the message, or a specific character to OMIT.
		inline bool IsValid( void ) const;

		// constructors/destructors
		explicit CFollowupTargetSpec_t(const DeferredResponseTarget_t &targetType, const EHANDLE &handle)
			: m_iTargetType(targetType), m_hHandle(handle)
		{};
		explicit CFollowupTargetSpec_t(const EHANDLE &handle)
			: m_iTargetType(kDRT_SPECIFIC), m_hHandle(handle)
		{};
		CFollowupTargetSpec_t(DeferredResponseTarget_t target) // eg, ANY, ALL, etc.
			: m_iTargetType(target)
		{
			contract_assert( ( m_iTargetType != kDRT_SPECIFIC ) && "Response rule followup tried to specify an entity target, but didn't provide the target.\n" );
		}
		CFollowupTargetSpec_t(void) // default: invalid
			: m_iTargetType(kDRT_MAX)
		{};
	};

	/// A single deferred response.
	struct CDeferredResponse
	{
		AIConcept_t m_concept;
		DeferredContexts_t m_contexts; ///< contexts to send along with the concept
		float m_fDispatchTime;
		EHANDLE m_hIssuer; ///< an entity, if issued by an entity
		/*
		DeferredResponseTarget_t m_iTargetType;
		EHANDLE m_hTarget; // May be invalid.
		*/
		CFollowupTargetSpec_t m_Target;

		inline void Init( const AIConcept_t &conc, const AI_CriteriaSet * __restrict__ contexts, float dtime, const CFollowupTargetSpec_t &target, CBaseEntity *pIssuer );
		inline bool IsQuashed() { return !m_Target.IsValid(); }
		void Quash(); ///< make this response invalid.
	};
	/// write
	static void DeferContextsFromCriteriaSet( DeferredContexts_t &contextsOut, const AI_CriteriaSet *criteriaIn );

	//////////////////// Methods ////////////////////
public:
	CResponseQueue( int queueSize );

	/// Add a deferred response.
	void Add( const AIConcept_t &conc,  ///< concept to dispatch
			  const AI_CriteriaSet * __restrict__ contexts, ///< the contexts that come with it (may be NULL)
			  float time,					 ///< when to dispatch it. You can specify a time of zero to mean "immediately."
			  const CFollowupTargetSpec_t &targetspec, /// All information necessary to target this response
			  CBaseEntity *pIssuer = nullptr ///< the entity who should not respond if this is a ANY or ALL rule. (eg, don't let people talk to themselves.)
			  );

	/// Remove all deferred responses matching the concept and issuer.
	void Remove( const AIConcept_t &conc,  ///< concept to dispatch
		CBaseEntity * const pIssuer = nullptr ///< the entity issuing the response, if one exists.
		) __restrict__;

	/// Remove all deferred responses queued to be spoken by given character
	void RemoveSpeechQueuedFor( const CBaseEntity *pSpeaker	);

    /// Empty out all pending events
	void Evacuate();

	/// Go through and dispatch any deferred responses.
	void PerFrameDispatch();

	/// Add an expressor owner to this queue.
	void AddExpresserHost(CBaseEntity *host);

	/// Remove an expresser host from this queue.
	void RemoveExpresserHost(CBaseEntity *host);

	/// Iterate over potential expressers for this queue
	inline int GetNumExpresserTargets() const;
	inline CBaseEntity *GetExpresserHost(int which) const;

protected:
	/// Actually send off one response to a consumer
	/// Return true if dispatch succeeded
	bool DispatchOneResponse( CDeferredResponse &response );

private:
	/// Helper function for one case in DispatchOneResponse
	/// (for better organization)
	bool DispatchOneResponse_ThenANY( CDeferredResponse &response, AI_CriteriaSet * __restrict__ pDeferredCriteria, CBaseEntity *  const __restrict__ pIssuer, float followupMaxDistSq );

	//////////////////// Data ////////////////////
protected:
	typedef std::list< CDeferredResponse > QueueType_t;
	QueueType_t m_Queue; // the queue of deferred responses, will eventually be sorted
	/// Note  about the queue type: if you move to replace it with a sorted priority queue,
	/// make sure it is a type such that an iterator is not invalidated by inserts and deletes.
	/// CResponseQueue::PerFrameDispatch() iterates over the queue calling DispatchOneResponse
	/// on each in turn, and those responses may very easily add new events to the queue.
	/// A crash will result if the iterator used in CResponseQueue::PerFrameDispatch()'s loop
	/// becomes invalid.

	std::vector< EHANDLE > m_ExpresserTargets; // a list of legitimate expresser targets
};

//-----------------------------------------------------------------------------
// Purpose: Used to share a global resource or prevent a system stepping on
//			own toes.
//-----------------------------------------------------------------------------

class CAI_TimedSemaphore
{
public:
	CAI_TimedSemaphore()
	 :	m_ReleaseTime( 0 )
	{
		m_hCurrentTalker = nullptr;
	}

	void Acquire( float time, CBaseEntity *pTalker )		{ m_ReleaseTime = gpGlobals->curtime + time; m_hCurrentTalker = pTalker; }
	void Release()					{ m_ReleaseTime = 0; m_hCurrentTalker = nullptr; }

	// Current owner of the semaphore is always allowed to talk
	bool IsAvailable( CBaseEntity *pTalker ) const		{ return ((gpGlobals->curtime > m_ReleaseTime) || (m_hCurrentTalker == pTalker)); }
	float GetReleaseTime() const 	{ return m_ReleaseTime; }

	CBaseEntity *GetOwner()	{ return m_hCurrentTalker; }

private:
	float		m_ReleaseTime;
	EHANDLE		m_hCurrentTalker;
};

//-----------------------------------------------------------------------------
// CAI_Expresser
//
// Purpose: Provides the functionality of going from abstract concept ("hello")
//			to specific sentence/scene/wave
//

//-------------------------------------
// Sink supports behavior control and receives notifications of internal events

class CAI_ExpresserSink
{
public:
	void OnSpokeConcept( AIConcept_t conc, AI_Response *response )	{};
	void OnStartSpeaking()						{}
	bool UseSemaphore()							{ return true; }
};

//-------------------------------------

// One expresser for every talker: the former CAI_Expresser / CAI_ExpresserWithFollowup chain folded in.
class CMultiplayer_Expresser
{
public:
	CMultiplayer_Expresser( CBaseFlex *pOuter = nullptr );
	~CMultiplayer_Expresser() noexcept;

	// --------------------------------

	bool Connect( CAI_ExpresserSink *pSink )		{ m_pSink = pSink; return true; }
	bool Disconnect( CAI_ExpresserSink *pSink )	{ m_pSink = nullptr; return true;}

	void TestAllResponses();

	// --------------------------------

	// the followup version (former CAI_ExpresserWithFollowup::Speak)
	bool Speak( AIConcept_t &conc, const char *modifiers = nullptr, char *pszOutResponseChosen = nullptr, std::size_t bufsize = 0, IRecipientFilter *filter = nullptr );
	// the former CAI_Expresser::Speak( conc, modifiers ): callers that went through a CAI_Expresser pointer
	bool SpeakWithoutFollowup( AIConcept_t &conc, const char *modifiers = nullptr, char *pszOutResponseChosen = nullptr, std::size_t bufsize = 0, IRecipientFilter *filter = nullptr );
	bool Speak( AIConcept_t &conc, AI_CriteriaSet *criteria, char *pszOutResponseChosen = nullptr, std::size_t bufsize = 0, IRecipientFilter *filter = nullptr );

	// Given modifiers (which are colon-delimited strings), fill out a criteria set including this
	// character's contexts and the ones in the modifier. This lets us hang on to them after a call
	// to SpeakFindResponse.
	void GatherCriteria( AI_CriteriaSet *outputCritera, const AIConcept_t &conc, const char *modifiers );
	// These two methods allow looking up a response and dispatching it to be two different steps
	// AI_Response *SpeakFindResponse( AIConcept_t conc, const char *modifiers = NULL );
	// AI_Response *SpeakFindResponse( AIConcept_t &conc, AI_CriteriaSet *criteria );
	// Find the appropriate response for the given concept. Return false if none found.
	// Fills out the response object that you provide.
	bool FindResponse( AI_Response &outResponse, AIConcept_t &conc, AI_CriteriaSet *modifiers = nullptr );
	bool SpeakDispatchResponse( AIConcept_t &conc, AI_Response *response, AI_CriteriaSet *criteria, IRecipientFilter *filter = nullptr );
	float GetResponseDuration( AI_Response *response );

	int SpeakRawSentence( const char *pszSentence, float delay, float volume = VOL_NORM, soundlevel_t soundlevel = SNDLVL_TALKING, CBaseEntity *pListener = nullptr );

	bool SemaphoreIsAvailable( CBaseEntity *pTalker );
	float GetSemaphoreAvailableTime( CBaseEntity *pTalker );

	void OnSpeechFinished();
	void SpeakDispatchFollowup( AI_ResponseFollowup &followup );

	// This function can be overriden by games to suppress speech altogether during glue screens, etc
	static bool IsSpeechGloballySuppressed();

	// --------------------------------

	bool IsSpeaking();
	bool CanSpeak();
	bool CanSpeakAfterMyself();
	float GetTimeSpeechComplete() const 	{ return m_flStopTalkTime; }
	void  BlockSpeechUntil( float time );

	// --------------------------------

	bool CanSpeakConcept( AIConcept_t conc );
	bool SpokeConcept( AIConcept_t conc );
	float GetTimeSpokeConcept( AIConcept_t conc ); // returns -1 if never
	void SetSpokeConcept( AIConcept_t conc, AI_Response *response, bool bCallback = true );
	void ClearSpokeConcept( AIConcept_t conc );

	// --------------------------------

	void SetVoicePitch( int voicePitch )	{ m_voicePitch = voicePitch; }
	int GetVoicePitch() const;

	void NoteSpeaking( float duration, float delay = 0 );

	// Force the NPC to release the semaphore & clear next speech time
	void ForceNotSpeaking( void );

	void AllowMultipleScenes();
	void DisallowMultipleScenes();

	// helper used in dealing with RESPONSE_ENTITYIO
	// response is the output of AI_Response::GetName
	// note: the response string will get stomped on (by strtok)
	// returns false on failure (eg, couldn't match parse contents)
	static bool FireEntIOFromResponse( char *response, CBaseEntity *pInitiator );

protected:
	CAI_TimedSemaphore *GetMySpeechSemaphore( CBaseEntity *pNpc );

	bool SpeakRawScene( const char *pszScene, float delay, AI_Response *response, IRecipientFilter *filter = nullptr );
	// This will create a fake .vcd/CChoreoScene to wrap the sound to be played
	bool SpeakAutoGeneratedScene( char const *soundname, float delay );

	void DumpHistories();

	void SpeechMsg( CBaseEntity *pFlex, const char *pszFormat, ... );

	// --------------------------------

	CAI_ExpresserSink *GetSink() { return m_pSink; }

	static void DispatchFollowupThroughQueue( const AIConcept_t &conc,
		const char *criteriaStr,
		const CResponseQueue::CFollowupTargetSpec_t &target,
		float delay,
		CBaseEntity * __restrict__ pOuter		);

	AI_ResponseFollowup *m_pPostponedFollowup; // TODO: save/restore
	CResponseQueue::CFollowupTargetSpec_t	m_followupTarget;

public:
	// the response filter (ResponseRules::IResponseFilter handle) calls this
	bool IsValidResponse( ResponseType_t type, const char *pszValue );

private:
	// the former CAI_Expresser::SpeakDispatchResponse body, without the followup handling
	bool SpeakDispatchResponseWithoutFollowup( AIConcept_t &conc, AI_Response *response, AI_CriteriaSet *criteria, IRecipientFilter *filter );

	// --------------------------------

	CAI_ExpresserSink *m_pSink;
	bool m_bAllowMultipleScenes;

	// --------------------------------
	//
	// Speech concept data structures
	//

	ks::idict< ConceptHistory_t > m_ConceptHistories;

	// --------------------------------
	//
	// Speaking states
	//

	float				m_flStopTalkTime;				// when in the future that I'll be done saying this sentence.
	float				m_flStopTalkTimeWithoutDelay;	// same as the above, but minus the delay before other people can speak
	float				m_flBlockedTalkTime;
	int					m_voicePitch;					// pitch of voice for this head
	float				m_flLastTimeAcceptedSpeak;		// because speech may not be blocked until NoteSpeaking called by scene ent, this handles in-think blocking

	DECLARE_SIMPLE_DATADESC();

	// --------------------------------
	//
public:
	void SetOuter( CBaseFlex *pOuter );

	CBaseFlex *		GetOuter() 			{ return m_pOuter; }
	const CBaseFlex *	GetOuter() const 	{ return m_pOuter; }

private:
	CHandle<CBaseFlex>	m_pOuter;
};

//-----------------------------------------------------------------------------
//
// An NPC base class to assist a branch of the inheritance graph
// in utilizing CAI_Expresser
//

template <class BASE_NPC>
class CAI_ExpresserHost : public BASE_NPC, protected CAI_ExpresserSink
{
	[[no_unique_address]] ks::kind_stamp< CAI_ExpresserHost > m_kindStamp{ this };
	DECLARE_CLASS_NOFRIEND( CAI_ExpresserHost, BASE_NPC );

public:
	void	NoteSpeaking( float duration, float delay );

	bool 	Speak( AIConcept_t conc, const char *modifiers = nullptr, char *pszOutResponseChosen = nullptr, std::size_t bufsize = 0, IRecipientFilter *filter = nullptr );
	bool 	Speak( AIConcept_t conc, AI_CriteriaSet *pCriteria, char *pszOutResponseChosen = nullptr, std::size_t bufsize = 0, IRecipientFilter *filter = nullptr );

	void GatherCriteria( AI_CriteriaSet *outputCritera, const AIConcept_t &conc, const char *modifiers );
	// These two methods allow looking up a response and dispatching it to be two different steps
	// AI_Response *	SpeakFindResponse( AIConcept_t conc, const char *modifiers = NULL );
	// AI_Response *SpeakFindResponse( AIConcept_t conc, AI_CriteriaSet *criteria );
	// AI_Response *SpeakFindResponse( AIConcept_t conc );
	// Find the appropriate response for the given concept. Return false if none found.
	// Fills out the response object that you provide.
	bool FindResponse( AI_Response &outResponse, AIConcept_t &conc, AI_CriteriaSet *criteria = nullptr );

	bool 			SpeakDispatchResponse( AIConcept_t conc, AI_Response *response,  AI_CriteriaSet *criteria = nullptr );
	void	PostSpeakDispatchResponse( AIConcept_t conc, AI_Response *response ) { return; }
	float 			GetResponseDuration( AI_Response *response );

	float GetTimeSpeechComplete() const 	{ return this->GetExpresser()->GetTimeSpeechComplete(); }

	bool IsSpeaking()				{ return this->GetExpresser()->IsSpeaking(); }
	bool CanSpeak_Impl()				{ return this->GetExpresser()->CanSpeak(); }
	bool CanSpeakAfterMyself()		{ return this->GetExpresser()->CanSpeakAfterMyself(); }

	void SetSpokeConcept( AIConcept_t conc, AI_Response *response, bool bCallback = true ) 		{ this->GetExpresser()->SetSpokeConcept( conc, response, bCallback ); }
	float GetTimeSpokeConcept( AIConcept_t conc )												{ return this->GetExpresser()->GetTimeSpokeConcept( conc ); }
	bool SpokeConcept( AIConcept_t conc )														{ return this->GetExpresser()->SpokeConcept( conc ); }

protected:
	int 			PlaySentence( const char *pszSentence, float delay, float volume = VOL_NORM, soundlevel_t soundlevel = SNDLVL_TALKING, CBaseEntity *pListener = nullptr );
	public: void	ModifyOrAppendCriteria_Impl( AI_CriteriaSet& set );
	protected:

	public: ResponseRules::IResponseSystem *GetResponseSystem_Impl();
	protected:
	// Override of base entity response input handler
	public: void	DispatchResponse_Impl( const char *conceptName );
	protected:
};

//-----------------------------------------------------------------------------

bool IsRunningScriptedScene( CBaseFlex *pActor, bool bIgnoreInstancedScenes = true );

bool IsRunningScriptedSceneAndNotPaused( CBaseFlex *pActor, bool bIgnoreInstancedScenes = true );

bool IsRunningScriptedSceneWithSpeech( CBaseFlex *pActor, bool bIgnoreInstancedScenes = false );

bool IsRunningScriptedSceneWithSpeechAndNotPaused( CBaseFlex *pActor, bool bIgnoreInstancedScenes = false );

bool IsInInterruptableScenes( CBaseFlex *pActor );

// ==========================================================================================
// combat characters and weapons (former :combat_character)
// ==========================================================================================
using BASECOMBATWEAPON_DERIVED_FROM = CBaseAnimating;


class CItem : public CBaseAnimating, public CDefaultPlayerPickupVPhysics
{
	[[no_unique_address]] ks::kind_stamp< CItem > m_kindStamp{ this };
public:
	DECLARE_CLASS( CItem, CBaseAnimating );

	CItem();
	~CItem();

	void Spawn_Impl( void );
	void Precache_Impl();

	bool HasBloatedCollision( void ) const { return true; } // Does this item increase its collision box to make it easier to pick up?

	CBaseEntity* Respawn_Impl( void );
	void ItemTouch( CBaseEntity *pOther );
	void ItemForceTouch( CBaseEntity *pOther );

	void Materialize( void );
	void Materialize_Impl( void );
	bool MyTouch( CBasePlayer *pPlayer );
	bool MyTouch_Impl( CBasePlayer *pPlayer ) { return false; }

	// Become touchable when we are at rest
	void OnEntityEvent_Impl( EntityEvent_t event, void *pEventData );

	// Activate when at rest, but don't allow pickup until then
	void ActivateWhenAtRest( float flTime = 0.5f );

	// IPlayerPickupVPhysics
	void OnPhysGunPickup_Impl( CBasePlayer *pPhysGunUser, PhysGunPickup_t reason = PICKED_UP_BY_CANNON );
	void OnPhysGunDrop_Impl( CBasePlayer *pPhysGunUser, PhysGunDrop_t reason );

	int	ObjectCaps_Impl() { return BaseClass::ObjectCaps_Impl() | FCAP_IMPULSE_USE | FCAP_WCEDIT_POSITION; };
	void Use_Impl( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );
	Vector	GetOriginalSpawnOrigin( void ) { return m_vOriginalSpawnOrigin;	}
	QAngle	GetOriginalSpawnAngles( void ) { return m_vOriginalSpawnAngles;	}
	void	SetOriginalSpawnOrigin( const Vector& origin ) { m_vOriginalSpawnOrigin = origin; }
	void	SetOriginalSpawnAngles( const QAngle& angles ) { m_vOriginalSpawnAngles = angles; }
	bool	CreateItemVPhysicsObject( void );
	bool ItemCanBeTouchedByPlayer( CBasePlayer *pPlayer );
	DECLARE_DATADESC();
private:
	void ComeToRest( void );
	void ItemTouchInternal( CBaseEntity *pOther, bool bForceTouch );

private:
	bool		m_bActivateWhenAtRest;
	[[= ks::reflect::Key{ .name = "OnPlayerTouch" } ]] COutputEvent m_OnPlayerTouch;
	[[= ks::reflect::Key{ .name = "OnCacheInteraction" } ]] COutputEvent m_OnCacheInteraction;

	Vector		m_vOriginalSpawnOrigin;
	QAngle		m_vOriginalSpawnAngles;

	IPhysicsConstraint		*m_pConstraint;
};

struct Relationship_t
{
	EHANDLE			entity;			// Relationship to a particular entity
	Class_T			classType;		// Relationship to a class  CLASS_NONE = not class based (Def. in baseentity.h)
	int				faction;		// Relationship to a faction FACTION_NONE = not faction based

	Disposition_t	disposition;	// D_HT (Hate), D_FR (Fear), D_LI (Like), D_NT (Neutral)
	int				priority;		// Relative importance of this relationship (higher numbers mean more important)

	DECLARE_SIMPLE_DATADESC();
};
typedef CHandle<CBaseCombatWeapon> CBaseCombatWeaponHandle;

class CBaseCombatCharacter : public CBaseFlex
{
	[[no_unique_address]] ks::kind_stamp< CBaseCombatCharacter > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_BaseCombatCharacter" } ]]
	[[= ks::reflect::SubTable<"bcc_localdata", &DT_BCCLocalPlayerExclusive::g_SendTable,
	SendProxy_SendBaseCombatCharacterLocalDataTable, true>{} ]]
	[[= ks::reflect::SubTable<"bcc_nonlocaldata", &DT_BCCNonLocalPlayerExclusive::g_SendTable,
	SendProxy_SendBaseCombatCharacterNonLocalDataTable, true>{} ]]
	[[= ks::reflect::NetTable{ .name = "DT_BCCLocalPlayerExclusive", .base = false } ]]
	[[= ks::reflect::NetTable{ .name = "DT_BCCNonLocalPlayerExclusive", .base = false } ]]
	[[= ks::reflect::From<"m_flTimeOfLastInjury", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_nRelativeDirectionOfLastInjury", ks::reflect::Net{ .bits = 3, .flags = SPROP_UNSIGNED }>{} ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CBaseCombatCharacter, CBaseFlex );

public:
	CBaseCombatCharacter(void);
	~CBaseCombatCharacter(void);

	DECLARE_SERVERCLASS();
	DECLARE_DATADESC();
	DECLARE_PREDICTABLE();

public:

	void		Spawn_Impl( void );

	void		Precache_Impl();

	const impactdamagetable_t & GetPhysicsImpactDamageTable( void );
	const impactdamagetable_t & GetPhysicsImpactDamageTable_Impl( void );

	int					TakeHealth_Impl( float flHealth, int bitsDamageType );
	void				CauseDeath( const CTakeDamageInfo &info );

	bool		FVisible_Impl ( CBaseEntity *pEntity, int traceMask = MASK_BLOCKLOS, CBaseEntity **ppBlocker = nullptr ); // true iff the parameter can be seen by me.
	bool		FVisible_Impl( const Vector &vecTarget, int traceMask = MASK_BLOCKLOS, CBaseEntity **ppBlocker = nullptr )	{ return BaseClass::FVisible_Impl( vecTarget, traceMask, ppBlocker ); }
	static void			ResetVisibilityCache( CBaseCombatCharacter *pBCC = nullptr );

	bool		FInViewCone( CBaseEntity *pEntity );
	bool		FInViewCone( const Vector &vecSpot );

	bool		FInAimCone( CBaseEntity *pEntity );
	bool		FInAimCone( const Vector &vecSpot );

	bool		ShouldShootMissTarget( CBaseCombatCharacter *pAttacker );
	CBaseEntity *FindMissTarget( void );

	// Do not call HandleInteraction directly, use DispatchInteraction
	bool				DispatchInteraction( int interactionType, void *data, CBaseCombatCharacter* sourceEnt )	{ return ( interactionType > 0 ) ? HandleInteraction( interactionType, data, sourceEnt ) : false; }
	bool		HandleInteraction( int interactionType, void *data, CBaseCombatCharacter* sourceEnt );

	QAngle BodyAngles();
	QAngle BodyAngles_Impl();
	Vector		BodyDirection2D( void );
	Vector		BodyDirection3D( void );
	Vector		HeadDirection2D( void )	{ return BodyDirection2D( ); }; // No head motion so just return body dir
	Vector		HeadDirection3D( void )	{ return BodyDirection2D( ); }; // No head motion so just return body dir
	Vector		EyeDirection2D( void ) 	{ return HeadDirection2D( );  }; // No eye motion so just return head dir
	Vector		EyeDirection3D( void ) 	{ return HeadDirection3D( );  }; // No eye motion so just return head dir

	void SetTransmit_Impl( CCheckTransmitInfo *pInfo, bool bAlways );

	// -----------------------
	// Fog
	// -----------------------
	void				OnFogTriggerStartTouch( CBaseEntity *fogTrigger );
	void				OnFogTriggerEndTouch( CBaseEntity *fogTrigger );
	CBaseEntity *		GetFogTrigger( void );

	bool		IsHiddenByFog( const Vector &target ) const;	///< return true if given target cant be seen because of fog
	bool		IsHiddenByFog( CBaseEntity *target ) const;		///< return true if given target cant be seen because of fog
	bool		IsHiddenByFog( float range ) const;				///< return true if given distance is too far to see through the fog
	float		GetFogObscuredRatio( const Vector &target ) const;///< return 0-1 ratio where zero is not obscured, and 1 is completely obscured
	float		GetFogObscuredRatio( CBaseEntity *target ) const;	///< return 0-1 ratio where zero is not obscured, and 1 is completely obscured
	float		GetFogObscuredRatio( float range ) const;		///< return 0-1 ratio where zero is not obscured, and 1 is completely obscured
	bool		GetFogParams( fogparams_t *fog ) const;			///< return the current fog parameters

	// -----------------------
	// Vision
	// -----------------------
	enum FieldOfViewCheckType { USE_FOV, DISREGARD_FOV };

	// Visible starts with line of sight, and adds all the extra game checks like fog, smoke, camo...
	bool IsAbleToSee( const CBaseEntity *entity, FieldOfViewCheckType checkFOV );
	bool IsAbleToSee( CBaseCombatCharacter *pBCC, FieldOfViewCheckType checkFOV );

	bool IsLookingTowards( const CBaseEntity *target, float cosTolerance = BCC_DEFAULT_LOOK_TOWARDS_TOLERANCE ) const;	// return true if our view direction is pointing at the given target, within the cosine of the angular tolerance. LINE OF SIGHT IS NOT CHECKED.
	bool IsLookingTowards( const Vector &target, float cosTolerance = BCC_DEFAULT_LOOK_TOWARDS_TOLERANCE ) const;	// return true if our view direction is pointing at the given target, within the cosine of the angular tolerance. LINE OF SIGHT IS NOT CHECKED.

	bool IsInFieldOfView( CBaseEntity *entity ) const;	// Calls IsLookingTowards with the current field of view.
	bool IsInFieldOfView( const Vector &pos ) const;

	enum LineOfSightCheckType
	{
		IGNORE_NOTHING,
		IGNORE_ACTORS
	};
	bool IsLineOfSightClear( CBaseEntity *entity, LineOfSightCheckType checkType = IGNORE_NOTHING ) const;// strictly LOS check with no other considerations
	bool IsLineOfSightClear( const Vector &pos, LineOfSightCheckType checkType = IGNORE_NOTHING, CBaseEntity *entityToIgnore = nullptr ) const;

	// -----------------------
	// Footsteps
	// -----------------------
	void PlayFootstepSound( const Vector& origin, bool leftFoot, bool feetInWater, bool kneesInWater, bool jumping = false );
	void OnFootstep( const Vector& origin, bool leftFoot, bool feetInWater, bool kneesInWater, bool jumping ) {}

	// -----------------------
	// Ammo
	// -----------------------
	int			GiveAmmo( int iCount, int iAmmoIndex, bool bSuppressSound = false );
	int					GiveAmmo( int iCount, const char *szName, bool bSuppressSound = false );
	void				RemoveAmmo( int iCount, int iAmmoIndex );
	void				RemoveAmmo( int iCount, const char *szName );
	void				RemoveAllAmmo( );
	int					GetAmmoCount( int iAmmoIndex ) const;
	int					GetAmmoCount( char *szName ) const;

	Activity	NPC_TranslateActivity( Activity baseAct );

	// -----------------------
	// Weapons
	// -----------------------
	CBaseCombatWeapon*	Weapon_Create( const char *pWeaponName );
	Activity	Weapon_TranslateActivity( Activity baseAct, bool *pRequired = nullptr );
	void				Weapon_SetActivity( Activity newActivity, float duration );
	void		Weapon_FrameUpdate( void );
	void		Weapon_HandleAnimEvent( animevent_t *pEvent );
	CBaseCombatWeapon*	Weapon_OwnsThisType( const char *pszWeapon, int iSubType = 0 ) const;  // True if already owns a weapon of this class
	bool Weapon_CanUse( CBaseCombatWeapon *pWeapon );
	bool Weapon_CanUse_Impl( CBaseCombatWeapon *pWeapon );		// True is allowed to use this class of weapon
	void Weapon_Equip( CBaseCombatWeapon *pWeapon );
	void Weapon_Equip_Impl( CBaseCombatWeapon *pWeapon );			// Adds weapon to player
	bool		Weapon_EquipAmmoOnly( CBaseCombatWeapon *pWeapon );	// Adds weapon ammo to player, leaves weapon
	bool				Weapon_Detach( CBaseCombatWeapon *pWeapon );		// Clear any pointers to the weapon.
	void Weapon_Drop( CBaseCombatWeapon *pWeapon, const Vector *pvecTarget = nullptr, const Vector *pVelocity = nullptr );
	void Weapon_Drop_Impl( CBaseCombatWeapon *pWeapon, const Vector *pvecTarget = nullptr, const Vector *pVelocity = nullptr );
	bool Weapon_Switch( CBaseCombatWeapon *pWeapon, int viewmodelindex = 0 );
	bool Weapon_Switch_Impl( CBaseCombatWeapon *pWeapon, int viewmodelindex = 0 );		// Switch to given weapon if has ammo (false if failed)
	Vector Weapon_ShootPosition( );
	Vector Weapon_ShootPosition_Impl( );		// gun position at current position/orientation
	bool				Weapon_IsOnGround( CBaseCombatWeapon *pWeapon );
	CBaseEntity*		Weapon_FindUsable( const Vector &range );			// search for a usable weapon in this range
	bool Weapon_CanSwitchTo(CBaseCombatWeapon *pWeapon);
	bool Weapon_CanSwitchTo_Impl(CBaseCombatWeapon *pWeapon);
	bool		Weapon_SlotOccupied( CBaseCombatWeapon *pWeapon );
	CBaseCombatWeapon *Weapon_GetSlot( int slot ) const;
	CBaseCombatWeapon *Weapon_GetPosition( int pos ) const;

	CBaseCombatWeapon	*Weapon_GetWpnForAmmo( int iAmmoIndex );
	bool ShouldPickupItemSilently( CBaseCombatCharacter *pNewOwner );
	bool ShouldPickupItemSilently_Impl( CBaseCombatCharacter *pNewOwner ) { return false; }

	// For weapon strip
	void				Weapon_DropAll( bool bDisallowWeaponPickup = false );

	bool			AddPlayerItem( CBaseCombatWeapon *pItem ) { return false; }
	bool RemovePlayerItem( CBaseCombatWeapon *pItem );
	bool RemovePlayerItem_Impl( CBaseCombatWeapon *pItem ) { return false; }

	bool			CanBecomeServerRagdoll( void ) { return true; }

	// -----------------------
	// Damage
	// -----------------------
	// Don't override this for characters, override the per-life-state versions below
	int				OnTakeDamage_Impl( const CTakeDamageInfo &info );

	// Override these to control how your character takes damage in different states
	int OnTakeDamage_Alive( const CTakeDamageInfo &info );
	int OnTakeDamage_Alive_Impl( const CTakeDamageInfo &info );
	int				OnTakeDamage_Dying( const CTakeDamageInfo &info );
	int				OnTakeDamage_Dead( const CTakeDamageInfo &info );

	float			GetAliveDuration( void ) const;			// return time we have been alive (only valid when alive)

	void 			OnFriendDamaged( CBaseCombatCharacter *pSquadmate, CBaseEntity *pAttacker ) {}
	void 			NotifyFriendsOfDamage( CBaseEntity *pAttackerEntity ) {}
	bool			HasEverBeenInjured( int team = TEAM_ANY ) const;			// return true if we have ever been injured by a member of the given team
	float			GetTimeSinceLastInjury( int team = TEAM_ANY ) const;		// return time since we were hurt by a member of the given team
	RelativeDamagedDirection_t GetLastInjuryRelativeDirection( void ) { return m_nRelativeDirectionOfLastInjury; }

	uint32					GetLastDamageTypeFlags( void ) const { return m_uiLastDamageTypeFlags; }

	void			OnPlayerKilledOther( CBaseEntity *pVictim, const CTakeDamageInfo &info ) {}

	// utility function to calc damage force
	Vector			CalcDeathForceVector( const CTakeDamageInfo &info );

	int				BloodColor_Impl();
	Activity		GetDeathActivity( void );

	bool			CorpseGib( const CTakeDamageInfo &info );
	void			CorpseFade( void );	// Called instead of GibNPC() when gibs are disabled
	bool			HasHumanGibs( void );
	bool			HasAlienGibs( void );
	bool			ShouldGib( const CTakeDamageInfo &info ) { return false; }	// Always ragdoll, unless specified by the leaf class

	float GetDamageAccumulator() { return m_flDamageAccumulator; }
	int	  GetDamageCount( void ) { return m_iDamageCount; }	// # of times NPC has been damaged.  used for tracking 1-shot kills.

	// Character killed (only fired once)
	void			Event_Killed_Impl( const CTakeDamageInfo &info );
	bool			ShouldDropActiveWeaponWhenKilled() { return true; }

	// Killed a character
	[[= ks::reflect::Input{ .name = "KilledNPC", .type = FIELD_VOID } ]] void InputKilledNPC( inputdata_t &inputdata );
	void OnKilledNPC( CBaseCombatCharacter *pKilled ) {};

	// Exactly one of these happens immediately after killed (gibbed may happen later when the corpse gibs)
	// Character gibbed or faded out (violence controls) (only fired once)
	// returns true if gibs were spawned
	bool			Event_Gibbed( const CTakeDamageInfo &info );
	// Character entered the dying state without being gibbed (only fired once)
	void Event_Dying( void );
	void Event_Dying_Impl( void );
	// character died and should become a ragdoll now
	// return true if converted to a ragdoll, false to use AI death
	bool			BecomeRagdoll( const CTakeDamageInfo &info, const Vector &forceVector );
	void			FixupBurningServerRagdoll( CBaseEntity *pRagdoll );

	bool			BecomeRagdollBoogie( CBaseEntity *pKiller, const Vector &forceVector, float duration, int flags );

	CBaseEntity				*FindHealthItem( const Vector &vecPosition, const Vector &range );

	CBaseEntity		*CheckTraceHullAttack( float flDist, const Vector &mins, const Vector &maxs, float flDamage, int iDmgType, float forceScale = 1.0f, bool bDamageAnyNPC = false );
	CBaseEntity		*CheckTraceHullAttack( const Vector &vStart, const Vector &vEnd, const Vector &mins, const Vector &maxs, float flDamage, int iDmgType, float flForceScale = 1.0f, bool bDamageAnyNPC = false );

	CBaseCombatCharacter *MyCombatCharacterPointer_Impl( void ) { return this; }

	// VPHYSICS
	void			VPhysicsShadowCollision_Impl( int index, gamevcollisionevent_t *pEvent );
	void			VPhysicsUpdate_Impl( IPhysicsObject *pPhysics );
	float					CalculatePhysicsStressDamage( vphysics_objectstress_t *pStressOut, IPhysicsObject *pPhysics );
	void					ApplyStressDamage( IPhysicsObject *pPhysics, bool bRequireLargeObject );

	void PushawayTouch( CBaseEntity *pOther );
	void PushawayTouch_Impl( CBaseEntity *pOther ) {}

	void SetImpactEnergyScale( float fScale ) { m_impactEnergyScale = fScale; }

	void			UpdateOnRemove_Impl( void );

	Disposition_t	IRelationType( CBaseEntity *pTarget );
	int				IRelationPriority( CBaseEntity *pTarget );

	void			SetLightingOriginRelative_Impl( CBaseEntity *pLightingOrigin );

protected:
	Relationship_t			*FindEntityRelationship( CBaseEntity *pTarget );

public:

	// Vehicle queries
	bool ExitVehicle( void ) { return false; }

	// Blood color (see BLOOD_COLOR_* macros in baseentity.h)
	void SetBloodColor( int nBloodColor );

	// Weapons..
	CBaseCombatWeapon*	GetActiveWeapon() const;
	int					WeaponCount() const;
	CBaseCombatWeapon*	GetWeapon( int i ) const;
	bool				RemoveWeapon( CBaseCombatWeapon *pWeapon );
	void		RemoveAllWeapons();
	void		RemoveAllWearables( void );
	void		RemoveWeaponOnPlayer( CBaseCombatWeapon *pWeapon );
	WeaponProficiency_t GetCurrentWeaponProficiency() { return m_CurrentWeaponProficiency; }
	void				SetCurrentWeaponProficiency( WeaponProficiency_t iProficiency ) { m_CurrentWeaponProficiency = iProficiency; }
	WeaponProficiency_t CalcWeaponProficiency( CBaseCombatWeapon *pWeapon );
	Vector		GetAttackSpread( CBaseCombatWeapon *pWeapon, CBaseEntity *pTarget = nullptr );
	float GetSpreadBias(  CBaseCombatWeapon *pWeapon, CBaseEntity *pTarget );
	void DoMuzzleFlash();
	void DoMuzzleFlash_Impl();

	// Interactions
	static void			InitInteractionSystem();

	// Relationships
	static void			SetDefaultFactionRelationship(int nFaction, int nFactionTarget, Disposition_t nDisposition, int nPriority);
	Disposition_t		GetFactionRelationshipDisposition( int nFaction );
	static void			AllocateDefaultRelationships( );
	static void			AllocateDefaultFactionRelationships( );
	static void			SetDefaultRelationship( Class_T nClass, Class_T nClassTarget,  Disposition_t nDisposition, int nPriority );
	Disposition_t		GetDefaultRelationshipDisposition( Class_T nClassTarget );
	void		AddEntityRelationship( CBaseEntity *pEntity, Disposition_t nDisposition, int nPriority );
	bool		RemoveEntityRelationship( CBaseEntity *pEntity );
	void		AddClassRelationship( Class_T nClass, Disposition_t nDisposition, int nPriority );
	void		AddFactionRelationship(int nFaction, Disposition_t nDisposition, int nPriority);

	// Factions
	static int			GetNumFactions( void );
	static std::vector< EHANDLE > *GetEntitiesInFaction( int nFaction );
	int					GetFaction( void ) const { return m_nFaction; }
	void		ChangeFaction( int nNewFaction );

	void		ChangeTeam_Impl( int iTeamNum );

	// Nav hull type

	// FIXME: The following 3 methods are backdoor hack methods

	// This is a sort of hack back-door only used by physgun!
	void SetAmmoCount( int iCount, int iAmmoIndex );

	// This is a hack to blat out the current active weapon...
	// Used by weapon_slam + game_ui
	void SetActiveWeapon( CBaseCombatWeapon *pNewWeapon );
	void ClearActiveWeapon() { SetActiveWeapon( nullptr ); }
	void OnChangeActiveWeapon( CBaseCombatWeapon *pOldWeapon, CBaseCombatWeapon *pNewWeapon ) {}

	// I can't use my current weapon anymore. Switch me to the next best weapon.
	bool SwitchToNextBestWeapon(CBaseCombatWeapon *pCurrent);

	// This is a hack to copy the relationship strings used by monstermaker
	void SetRelationshipString( string_t theString ) { m_RelationshipString = theString; }

	float				GetNextAttack() const { return m_flNextAttack; }
	void				SetNextAttack( float flWait ) { m_flNextAttack = flWait; }

	bool				m_bForceServerRagdoll;

	// Pickup prevention
	bool				IsAllowedToPickupWeapons( void ) { return !m_bPreventWeaponPickup; }
	void				SetPreventWeaponPickup( bool bPrevent ) { m_bPreventWeaponPickup = bPrevent; }
	bool				m_bPreventWeaponPickup;

	CNavArea * GetLastKnownArea( void ) const;
	CNavArea * GetLastKnownArea_Impl( void ) const { return m_lastNavArea; }		// return the last nav area the player occupied - NULL if unknown
	bool IsAreaTraversable( const CNavArea *area ) const;							// return true if we can use the given area
	void ClearLastKnownArea( void );
	void UpdateLastKnownArea( void );										// invoke this to update our last known nav area (since there is no think method chained to CBaseCombatCharacter)
	void OnNavAreaChanged( CNavArea *enteredArea, CNavArea *leftArea ) { }	// invoked (by UpdateLastKnownArea) when we enter a new nav area (or it is reset to NULL)
	void OnNavAreaRemoved( CNavArea *removedArea );

	// -----------------------
	// Notification from INextBots.
	// -----------------------
	void OnPursuedBy( INextBot * __restrict__ pPursuer ){} // called every frame while pursued by a bot in DirectChase.

public:
	// returns the last body region that took damage
	int	LastHitGroup() const				{ return m_LastHitGroup; }
protected:
	void SetLastHitGroup( int nHitGroup )	{ m_LastHitGroup = nHitGroup; }

public:
	[[= ks::reflect::As{ FIELD_TIME } ]] [[= ks::reflect::Net{ .table = "DT_BCCLocalPlayerExclusive" } ]] ks::net::var< float > m_flNextAttack{ this };			// cannot attack again until this time

private:

protected:
	[[= ks::reflect::Key{ .name = "BloodColor" } ]] int			m_bloodColor;			// color of blood particless

	// -------------------
	// combat ability data
	// -------------------
	float		m_flFieldOfView;		// cosine of field of view for this character
	Vector		m_HackedGunPos;			// HACK until we can query end of gun
	[[= ks::reflect::Key{ .name = "Relationship" } ]] string_t	m_RelationshipString;	// Used to load up relationship keyvalues
	[[= ks::reflect::Key{ .name = "physdamagescale", .input = true } ]] float		m_impactEnergyScale;// scale the amount of energy used to calculate damage this ent takes due to physics

	byte		m_weaponIDToIndex[WEAPON_MAX];

public:
	static int					GetInteractionID();	// Returns the next interaction #

	float		GetTimeOfLastInjury( void ) const {  return m_flTimeOfLastInjury; };

protected:
	// Visibility-related stuff
	bool ComputeLOS( const Vector &vecEyePosition, const Vector &vecTarget ) const;
private:
	bool ComputeTargetIsInDarkness( const Vector &vecEyePosition, CNavArea *pTargetNavArea, const Vector &vecTargetPos ) const;

protected:
	// For weapon strip
	void ThrowDirForWeaponStrip( CBaseCombatWeapon *pWeapon, const Vector &vecForward, Vector *pVecThrowDir );
	void DropWeaponForWeaponStrip( CBaseCombatWeapon *pWeapon, const Vector &vecForward, const QAngle &vecAngles, float flDiameter );

protected:
	friend class CScriptedTarget; // needs to access GetInteractionID()

	static int					m_lastInteraction;	// Last registered interaction #
	static Relationship_t**		m_DefaultRelationship;
	static Relationship_t**		m_FactionRelationship;
	static std::vector< std::vector< EHANDLE > > m_aFactions;

public:
	// attack/damage
	[[= ks::reflect::Net{ .bits = 4, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_LastHitGroup{ this };			// the last body region that took damage

private:
	float				m_flDamageAccumulator;	// so very small amounts of damage do not get lost.
	int					m_iDamageCount;			// # of times NPC has been damaged.  used for tracking 1-shot kills.

	// Weapon proficiency gets calculated each time an NPC changes his weapon, and then
	// cached off as the CurrentWeaponProficiency.
	WeaponProficiency_t m_CurrentWeaponProficiency;

	// ---------------
	//  Relationships
	// ---------------
	std::vector< Relationship_t >		m_Relationship;						// Array of relationships
	int								m_nFaction;

	// Used by trigger_fog to manage when the character is touching multiple fog triggers simultaneously.
	// The one at the HEAD of the list is always the current fog trigger for the character.
	std::vector< EHANDLE > m_hTriggerFogList;
	EHANDLE m_hLastFogTrigger;
protected:
	// shared ammo slots
	ks::net::array< int, MAX_AMMO_TYPES, ks::net::for_derived > m_iAmmo{ this };

	// Usable character items
	[[= ks::reflect::Net{} ]] ks::net::array< CBaseCombatWeaponHandle, MAX_WEAPONS > m_hMyWeapons{ this };
	[[= ks::reflect::Net{} ]] ks::net::handle< CBaseCombatWeapon > m_hActiveWeapon{ this };

	IntervalTimer m_aliveTimer;

	unsigned int m_hasBeenInjured;							// bitfield corresponding to team ID that did the injury

	// we do this because MAX_TEAMS is 32, which is wasteful for most games
	enum { MAX_DAMAGE_TEAMS = 4 };
	struct DamageHistory
	{
		int team;					// which team hurt us (TEAM_INVALID means slot unused)
		IntervalTimer interval;		// how long has it been
	};
	DamageHistory m_damageHistory[ MAX_DAMAGE_TEAMS ];

	ks::net::var< float > m_flTimeOfLastInjury{ this };
	ks::net::var< RelativeDamagedDirection_t > m_nRelativeDirectionOfLastInjury{ this };

	// CNetworkVar( uint32, m_uiLastDamageTypeFlags );
	uint32 m_uiLastDamageTypeFlags;

	// last known navigation area of player - NULL if unknown
	CNavArea *m_lastNavArea;
	int m_registeredNavTeam;	// ugly, but needed to clean up player team counts in nav mesh

	friend class CCleanupDefaultRelationShips;
};

void RadiusDamage( const CTakeDamageInfo &info, const Vector &vecSrc, float flRadius, int iClassIgnore, CBaseEntity *pEntityIgnore );

void ClientCommand( CBasePlayer *pSender, const CCommand &args );


class CBaseViewModel : public CBaseAnimating, public IHasOwner
{
	[[no_unique_address]] ks::kind_stamp< CBaseViewModel > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_BaseViewModel", .base = false } ]]
	[[= ks::reflect::From<"m_nModelIndex", ks::reflect::Net{ .enc = ks::reflect::WireEnc::ModelIndex, .side = ks::reflect::WireSide::Send }>{} ]]
	[[= ks::reflect::From<"m_nModelIndex", ks::reflect::Net{ .side = ks::reflect::WireSide::Recv }, RecvProxy_Viewmodel>{} ]]
	[[= ks::reflect::From<"m_nBody", ks::reflect::Net{ .bits = ANIMATION_BODY_BITS }>{} ]]
	[[= ks::reflect::From<"m_nSkin", ks::reflect::Net{ .bits = 10 }>{} ]]
	[[= ks::reflect::From<"m_nSequence", ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED, .side = ks::reflect::WireSide::Send }>{} ]]
	[[= ks::reflect::From<"m_nSequence", ks::reflect::Net{ .side = ks::reflect::WireSide::Recv }, RecvProxy_ViewmodelSequenceNum>{} ]]
	[[= ks::reflect::From<"m_flPlaybackRate", ks::reflect::Net{ .bits = 8, .low = -4.0, .high = 12.0f, .flags = SPROP_ROUNDUP }>{} ]]
	[[= ks::reflect::From<"m_fEffects", ks::reflect::Net{ .bits = EF_MAX_BITS, .flags = SPROP_UNSIGNED, .side = ks::reflect::WireSide::Send }>{} ]]
	[[= ks::reflect::From<"m_fEffects", ks::reflect::Net{ .side = ks::reflect::WireSide::Recv }, RecvProxy_EffectFlags>{} ]]
	[[= ks::reflect::From<"m_nNewSequenceParity", ks::reflect::Net{ .bits = EF_PARITY_BITS, .flags = SPROP_UNSIGNED }>{} ]]
	[[= ks::reflect::From<"m_nResetEventsParity", ks::reflect::Net{ .bits = EF_PARITY_BITS, .flags = SPROP_UNSIGNED }>{} ]]
	[[= ks::reflect::From<"m_nMuzzleFlashParity", ks::reflect::Net{ .bits = EF_MUZZLEFLASH_BITS, .flags = SPROP_UNSIGNED }>{} ]]
	[[= ks::reflect::PredFrom<"m_nModelIndex", ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE | FTYPEDESC_MODELINDEX } >{} ]]
	[[= ks::reflect::PredFrom<"m_nSkin", ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } >{} ]]
	[[= ks::reflect::PredFrom<"m_nBody", ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } >{} ]]
	[[= ks::reflect::PredFrom<"m_nSequence", ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } >{} ]]
	[[= ks::reflect::PredFrom<"m_flPlaybackRate", ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE, .tolerance = 0.125f } >{} ]]
	[[= ks::reflect::PredFrom<"m_fEffects", ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE | FTYPEDESC_OVERRIDE } >{} ]]
	[[= ks::reflect::PredFrom<"m_flAnimTime", ks::reflect::Pred{ .flags = 0 } >{} ]]
	[[= ks::reflect::PredFrom<"m_flCycle", ks::reflect::Pred{ .flags = FTYPEDESC_PRIVATE | FTYPEDESC_OVERRIDE | FTYPEDESC_NOERRORCHECK } >{} ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CBaseViewModel, CBaseAnimating );
public:

	DECLARE_NETWORKCLASS();
	DECLARE_PREDICTABLE();

							CBaseViewModel( void );
							~CBaseViewModel( void );

	bool IsViewable_Impl(void) { return false; }

	 void					UpdateOnRemove_Impl( void );

	// Weapon client handling
	void SendViewModelMatchingSequence( int sequence );
	void SetWeaponModel( const char *pszModelname, CBaseCombatWeapon *weapon );

	void CalcViewModelLag( Vector& origin, QAngle& angles, QAngle& original_angles );
	void CalcViewModelLag_Impl( Vector& origin, QAngle& angles, QAngle& original_angles );
	void CalcViewModelView( CBasePlayer *owner, const Vector& eyePosition,
								const QAngle& eyeAngles );
	void CalcViewModelView_Impl( CBasePlayer *owner, const Vector& eyePosition,
								const QAngle& eyeAngles );
	void AddViewModelBob( CBasePlayer *owner, Vector& eyePosition, QAngle& eyeAngles );
	void AddViewModelBob_Impl( CBasePlayer *owner, Vector& eyePosition, QAngle& eyeAngles ) {}

	void					CalcViewModelUnzoom( CBasePlayer *owner, Vector& origin, QAngle& angles );

	// Initializes the viewmodel for use
	void					SetOwner( CBaseEntity *pEntity );
	void					SetIndex( int nIndex );
	// Returns which viewmodel it is
	int						ViewModelIndex( ) const;

	 void			Precache_Impl( void );

	 void			Spawn_Impl( void );

	CBaseEntity * GetOwner( void ) { return m_hOwner; }

	void AddEffects( int nEffects );
	void RemoveEffects( int nEffects );

	void					SpawnControlPanels();
	void					DestroyControlPanels();
	void					SetControlPanelsActive( bool bState );
	void					ShowControlPanells( bool show );

	CBaseCombatWeapon * GetOwningWeapon( void );

	CBaseEntity * GetOwnerViaInterface_Impl( void ) { return GetOwner(); }

	bool IsSelfAnimating() {
		return true;
	}

	Vector					m_vecLastFacing;

	bool			IsViewModel_Impl() const { return true; }
	bool IsViewModelOrAttachment() const { return true; }

	void					UpdateAllViewmodelAddons( void );

	void					AddViewmodelLabel( CEconItemView *pItem );
	void					AddViewmodelStatTrak( CEconItemView *pItem, int nStatTrakType, int nWeaponID, AccountID_t holderAcctId );
	void					AddViewmodelStickers( CEconItemView *pItem, int nWeaponID );
	bool					ViewmodelStickersAreValid( int nWeaponID );

	void					RemoveViewmodelArmModels( void );
	void					RemoveViewmodelLabel( void );
	void					RemoveViewmodelStatTrak( void );
	void					RemoveViewmodelStickers( void );

	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bShouldIgnoreOffsetAndAccuracy{ this };
	void SetShouldIgnoreOffsetAndAccuracy( bool bIgnore ) { m_bShouldIgnoreOffsetAndAccuracy = bIgnore; }

	 int				UpdateTransmitState_Impl( void );
	 int				ShouldTransmit_Impl( const CCheckTransmitInfo *pInfo );
	 void			SetTransmit_Impl( CCheckTransmitInfo *pInfo, bool bAlways );

private:
	typedef CHandle< CBaseCombatWeapon > CBaseCombatWeaponHandle;
// FTYPEDESC_INSENDTABLE STUFF
	[[= ks::reflect::Net{ .bits = VIEWMODEL_INDEX_BITS, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< int > m_nViewModelIndex{ this };		// Which viewmodel is it?
	// Used to force restart on client, only needs a few bits
	[[= ks::reflect::Net{ .bits = 3, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< int > m_nAnimationParity{ this };
	[[= ks::reflect::Net{} ]] [[= ks::reflect::Proxy<RecvProxy_Weapon, ks::reflect::WireSide::Recv>{} ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< CBaseCombatWeaponHandle > m_hWeapon{ this };
// FTYPEDESC_INSENDTABLE STUFF (end)

	[[= ks::reflect::Net{} ]] [[= ks::reflect::Proxy<RecvProxy_Owner, ks::reflect::WireSide::Recv>{} ]] ks::net::handle< CBaseEntity > m_hOwner{ this };				// Player or AI carrying this weapon

	// soonest time Update will call WeaponIdle
	float					m_flTimeWeaponIdle;

	Activity				m_Activity;

	// Weapon art
	string_t				m_sVMName;			// View model of this weapon
	string_t				m_sAnimationPrefix;		// Prefix of the animations that should be used by the player carrying this weapon

};

class CBaseWeaponWorldModel : public CBaseAnimatingOverlay
{
	[[no_unique_address]] ks::kind_stamp< CBaseWeaponWorldModel > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_BaseWeaponWorldModel", .base = false } ]]
	[[= ks::reflect::From<"m_nModelIndex", ks::reflect::Net{ .enc = ks::reflect::WireEnc::ModelIndex, .side = ks::reflect::WireSide::Send }>{} ]]
	[[= ks::reflect::From<"m_nModelIndex", ks::reflect::Net{ .side = ks::reflect::WireSide::Recv }, RecvProxy_WeaponWorldmodel>{} ]]
	[[= ks::reflect::From<"m_nBody", ks::reflect::Net{ .bits = ANIMATION_BODY_BITS }>{} ]]
	[[= ks::reflect::From<"m_fEffects", ks::reflect::Net{ .bits = EF_MAX_BITS, .flags = SPROP_UNSIGNED, .side = ks::reflect::WireSide::Send }>{} ]]
	[[= ks::reflect::From<"m_fEffects", ks::reflect::Net{ .side = ks::reflect::WireSide::Recv }, RecvProxy_EffectFlagsWeaponWorldmodel>{} ]]
	[[= ks::reflect::From<"m_hMoveParent", ks::reflect::Net{ .side = ks::reflect::WireSide::Send, .wire = "moveparent" }>{} ]]
	[[= ks::reflect::From<"m_hNetworkMoveParent", ks::reflect::Net{ .side = ks::reflect::WireSide::Recv, .wire = "moveparent" }, RecvProxy_IntToMoveParent>{} ]]
	[[= ks::reflect::PredFrom<"m_nModelIndex", ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE | FTYPEDESC_MODELINDEX } >{} ]]
	[[= ks::reflect::PredFrom<"m_nBody", ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } >{} ]]
	[[= ks::reflect::PredFrom<"m_fEffects", ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE | FTYPEDESC_OVERRIDE } >{} ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CBaseWeaponWorldModel, CBaseAnimatingOverlay );
	DECLARE_NETWORKCLASS();
	DECLARE_PREDICTABLE();

public:
	CBaseWeaponWorldModel();
	~CBaseWeaponWorldModel();
	void SetOwningWeapon( CBaseCombatWeapon *pWeaponParent );
	void ShowWorldModel( bool bVisible );
	bool HoldsPlayerAnimations( void );

	void HandleAnimEvent_Impl( animevent_t *pEvent );
	 int  ShouldTransmit_Impl( const CCheckTransmitInfo *pInfo ) ;
	 int	UpdateTransmitState_Impl() ;

	bool IsWeaponWorldModel( void ) const { return true; }

	void ValidateParent( void );

	int GetLeftHandAttachBoneIndex();
	int GetRightHandAttachBoneIndex();
	int GetMuzzleAttachIndex();
	int GetMuzzleBoneIndex();
	void ResetCachedBoneIndices();

	bool HasDormantOwner( void );

	typedef CHandle<CBaseCombatWeapon> CBaseCombatWeaponHandle;
	[[= ks::reflect::Net{} ]] [[= ks::reflect::Proxy<RecvProxy_WeaponWorldmodelCosmetics, ks::reflect::WireSide::Recv>{} ]] ks::net::var< CBaseCombatWeaponHandle > m_hCombatWeaponParent{ this };

private:
	WeaponHoldsPlayerAnimCapability_t m_nHoldsPlayerAnims;

	int m_nLeftHandAttachBoneIndex;
	int m_nRightHandAttachBoneIndex;
	int m_nMuzzleAttachIndex;
	int m_nMuzzleBoneIndex;

};

//-----------------------------------------------------------------------------
// Purpose: Client side rep of CBaseTFCombatWeapon
//-----------------------------------------------------------------------------
// Hacky
class CBaseCombatWeapon : public BASECOMBATWEAPON_DERIVED_FROM
{
	[[no_unique_address]] ks::kind_stamp< CBaseCombatWeapon > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_BaseCombatWeapon" } ]]
	[[= ks::reflect::NetTable{ .name = "DT_LocalWeaponData", .base = false } ]]
	[[= ks::reflect::NetTable{ .name = "DT_LocalActiveWeaponData", .base = false } ]]
	[[= ks::reflect::SubTable<"LocalWeaponData", &DT_LocalWeaponData::g_SendTable,
	SendProxy_SendLocalWeaponDataTable, true>{} ]]
	[[= ks::reflect::SubTable<"LocalActiveWeaponData", &DT_LocalActiveWeaponData::g_SendTable,
	SendProxy_SendActiveLocalWeaponDataTable, true>{} ]]
	[[= ks::reflect::From<"m_nNextThinkTick", ks::reflect::Net{ .bits = -1, .table = "DT_LocalActiveWeaponData" }>{} ]]
	[[= ks::reflect::PredFrom<"m_nNextThinkTick", ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE | FTYPEDESC_NOERRORCHECK } >{} ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CBaseCombatWeapon, BASECOMBATWEAPON_DERIVED_FROM );
	DECLARE_NETWORKCLASS();
	DECLARE_PREDICTABLE();

							CBaseCombatWeapon();
	~CBaseCombatWeapon();

	// Get unique weapon ID
	// FIXMEL4DTOMAINMERGE
	// We might have to disable this code in main until we refactor all weapons to use this system, as it's a pretty good perf boost
	int GetWeaponID( void ) const;
	int GetWeaponID_Impl( void ) const { return 0; }

	const CEconItemView* GetEconItemView( void ) const;
	const CEconItemView* GetEconItemView_Impl( void ) const { static CEconItemView s_DummyEconItemView; return &s_DummyEconItemView; }
	CEconItemView* GetEconItemView( void );
	CEconItemView* GetEconItemView_Impl( void ) { static CEconItemView s_DummyEconItemView; return &s_DummyEconItemView; }

	// Xuid methods stub (econ removed)
	uint64 GetOriginalOwnerXuid() const;
	uint64 GetOriginalOwnerXuid_Impl() const { return 0; }
	void SetOriginalOwnerXuid( uint32, uint32 );
	void SetOriginalOwnerXuid_Impl( uint32, uint32 ) {}

	 bool			IsBaseCombatWeapon_Impl( void ) const { return true; }
	 CBaseCombatWeapon *MyCombatWeaponPointer_Impl( void ) { return this; }

	// A derived weapon class should return true here so that weapon sounds, etc, can
	//  apply the proper filter
	bool IsPredicted( void ) const;
	bool IsPredicted_Impl( void ) const { return false; }

	 void			Spawn_Impl( void );
	 void			Precache_Impl( void );

	void					MakeTracer_Impl( const Vector &vecTracerSrc, const trace_t &tr, int iTracerType );

	// Subtypes are used to manage multiple weapons of the same type on the player.
	int GetSubType( void ) { return m_iSubType; }
	void SetSubType( int iType ) { m_iSubType = iType; }

	void Equip( CBaseCombatCharacter *pOwner );
	void Drop( const Vector &vecVelocity );
	void Drop_Impl( const Vector &vecVelocity );

	int UpdateClientData( CBasePlayer *pPlayer );
	int UpdateClientData_Impl( CBasePlayer *pPlayer );

	bool IsAllowedToSwitch( void );
	bool CanBeSelected( void );
	bool CanBeSelected_Impl( void );
	bool VisibleInWeaponSelection( void );
	bool HasAmmo( void );

	// Weapon Pickup For Player
	void SetPickupTouch( void );
	void DefaultTouch( CBaseEntity *pOther );
	void DefaultTouch_Impl( CBaseEntity *pOther );	// default weapon touch
	void GiveTo( CBaseEntity *pOther );

	// HUD Hints
	bool ShouldDisplayAltFireHUDHint();
	void DisplayAltFireHudHint();
	void RescindAltFireHudHint(); ///< undisplay the hud hint and pretend it never showed.

	bool ShouldDisplayReloadHUDHint();
	void DisplayReloadHudHint();
	void RescindReloadHudHint();

	// Weapon client handling
	void SetViewModelIndex( int index = 0 );
	bool SendWeaponAnim( int iActivity );
	bool SendWeaponAnim_Impl( int iActivity );
	void SendViewModelAnim( int nSequence );
	void SendViewModelAnim_Impl( int nSequence );
	float					GetViewModelSequenceDuration();	// Return how long the current view model sequence is.
	bool					IsViewModelSequenceFinished( void ); // Returns if the viewmodel's current animation is finished

	void SetViewModel();

	bool HasWeaponIdleTimeElapsed( void );
	void SetWeaponIdleTime( float time );
	float GetWeaponIdleTime( void );

	// Weapon selection
	bool HasAnyAmmo( void );							// Returns true is weapon has ammo
	bool HasPrimaryAmmo( void );
	bool HasPrimaryAmmo_Impl( void );						// Returns true is weapon has ammo
	bool HasSecondaryAmmo( void );					// Returns true is weapon has ammo
	bool					UsesPrimaryAmmo( void );					// returns true if the weapon actually uses primary ammo
	bool					UsesSecondaryAmmo( void );					// returns true if the weapon actually uses secondary ammo
	void					GiveDefaultAmmo( void );

	bool CanHolster( void ) { return true; }		// returns true if the weapon can be holstered
	bool DefaultDeploy( char *szViewModel, char *szWeaponModel, int iActivity, char *szAnimExt );
	bool DefaultDeploy_Impl( char *szViewModel, char *szWeaponModel, int iActivity, char *szAnimExt );
	bool CanDeploy( void );
	bool CanDeploy_Impl( void ) { return true; }			// return true if the weapon's allowed to deploy
	bool Deploy( void );
	bool Deploy_Impl( void );								// returns true is deploy was successful
	bool Holster( CBaseCombatWeapon *pSwitchingTo = nullptr );
	bool Holster_Impl( CBaseCombatWeapon *pSwitchingTo = nullptr );
	CBaseCombatWeapon * GetLastWeapon( void ) { return this; }
	void SetWeaponVisible( bool visible );
	bool IsWeaponVisible( void );
	bool ReloadOrSwitchWeapons( void );
	bool HolsterOnDetach() { return false; }
	bool IsHolstered() { return false; }

	// Weapon behaviour
	void ItemPreFrame( void );
	void ItemPreFrame_Impl( void );					// called each frame by the player PreThink
	void ItemPostFrame( void );
	void ItemPostFrame_Impl( void );					// called each frame by the player PostThink
	void ItemBusyFrame( void );
	void ItemBusyFrame_Impl( void );					// called each frame by the player PostThink, if the player's not ready to attack yet
	void ItemHolsterFrame( void ) {}			// called each frame by the player PreThink, if the weapon is holstered
	void WeaponIdle( void );
	void WeaponIdle_Impl( void );						// called when no buttons pressed
	void HandleFireOnEmpty();					// Called when they have the attack button down
																	// but they are out of ammo. The default implementation
																	// either reloads, switches weapons, or plays an empty sound.

	bool ShouldBlockPrimaryFire() { return true; }

	bool IsZoomed() const;
	bool IsZoomed_Impl() const { return false; }		// Is this weapon in its 'zoomed in' mode?

	// Reloading
	void CheckReload( void );
	void FinishReload( void );
	void AbortReload( void );
	bool Reload( void );
	bool Reload_Impl( void );
	bool					DefaultReload( int iClipSize1, int iClipSize2, int iActivity );

	// Weapon firing
	void PrimaryAttack( void );
	void PrimaryAttack_Impl( void );						// do "+ATTACK"
	void SecondaryAttack( void );
	void SecondaryAttack_Impl( void ) { return; }			// do "+ATTACK2"
	void BaseForceFire( CBaseCombatCharacter *pOperator, CBaseEntity *pTarget = nullptr );

	// Firing animations
	Activity GetPrimaryAttackActivity( void );
	Activity GetSecondaryAttackActivity( void );
	Activity GetDrawActivity( void );
	float GetDefaultAnimSpeed( void );
	float GetDefaultAnimSpeed_Impl( void ) { return 1.0; }

	// Bullet launch information
	int GetBulletType( void );
	const Vector& GetBulletSpread( void );
	const Vector& GetBulletSpread_Impl( void );
	Vector GetBulletSpread( WeaponProficiency_t proficiency );
	Vector GetBulletSpread_Impl( WeaponProficiency_t proficiency ) { return GetBulletSpread(); }
	float GetSpreadBias( WeaponProficiency_t proficiency ) { return 1.0; }
	float GetAccuracyFishtail() const { return 0.0f; }
	float GetFireRate( void );
	int GetMinBurst() { return 1; }
	int GetMaxBurst() { return 1; }
	float GetMinRestTime() { return 0.3; }
	float GetMaxRestTime() { return 0.6; }
	int GetRandomBurst() { return random_valve->RandomInt( GetMinBurst(), GetMaxBurst() ); }
	void WeaponSound( WeaponSound_t sound_type, float soundtime = 0.0f );
	void StopWeaponSound( WeaponSound_t sound_type );
	const WeaponProficiencyInfo_t * GetProficiencyValues();

	// Autoaim
	float GetMaxAutoAimDeflection() { return 0.99f; }
	float WeaponAutoAimScale() { return 1.0f; } // allows a weapon to influence the perceived size of the target's autoaim radius.

	// TF Sprinting functions
	bool StartSprinting( void ) { return false; }
	bool StopSprinting( void ) { return false; }

	// TF Injury functions
	float GetDamageAtDistance( float flDistance, int iLocation ) { return 0.0; }

	void SetActivity( Activity act, float duration );
	inline void				SetActivity( Activity eActivity ) { m_Activity = eActivity; }
	inline Activity			GetActivity( void ) { return m_Activity; }

	void AddViewKick( void );	// Add in the view kick for the weapon

	const char * GetDeathNoticeName( void );	// Get the string to print death notices with

	CBaseCombatCharacter	*GetOwner() const;
	void					SetOwner( CBaseCombatCharacter *owner );
	void OnPickedUp( CBaseCombatCharacter *pNewOwner );
	void OnPickedUp_Impl( CBaseCombatCharacter *pNewOwner );

	void AddViewmodelBob( CBaseViewModel *viewmodel, Vector &origin, QAngle &angles );
	void AddViewmodelBob_Impl( CBaseViewModel *viewmodel, Vector &origin, QAngle &angles ) {}
	float CalcViewmodelBob( void );
	float CalcViewmodelBob_Impl( void ) { return 0.0f; }

	// Returns information about the various control panels
	void GetControlPanelInfo( int nPanelIndex, const char *&pPanelName );
	void GetControlPanelInfo_Impl( int nPanelIndex, const char *&pPanelName );
	void GetControlPanelClassName( int nPanelIndex, const char *&pPanelName );

	bool ShouldShowControlPanels( void ) { return true; }

	void					Lock( float lockTime, CBaseEntity *pLocker );
	bool					IsLocked( CBaseEntity *pAsker );

	//All weapons can be picked up by NPCs by default
	bool CanBePickedUpByNPCs( void ) { return true;	}

public:

	// Weapon info accessors for data in the weapon's data file
	const CCSWeaponInfo	&GetWpnData( void ) const;
	const char * GetViewModel( int viewmodelindex = 0 ) const;
	const char * GetViewModel_Impl( int viewmodelindex = 0 ) const;
	const char * GetWorldModel( void ) const;
	const char * GetWorldModel_Impl( void ) const;
	const char * GetWorldDroppedModel( void ) const;
	const char * GetAnimPrefix( void ) const;
	int GetMaxClip1( void ) const { return GetWpnData().GetPrimaryClipSize( GetEconItemView() ); }
	int GetMaxClip2( void ) const { return GetWpnData().GetSecondaryClipSize( GetEconItemView() ); }
	int GetDefaultClip1( void ) const { return GetWpnData().GetDefaultPrimaryClipSize( GetEconItemView() ); }
	int GetDefaultClip2( void ) const { return GetWpnData().GetDefaultSecondaryClipSize( GetEconItemView() ); }
	int GetReserveAmmoMax( AmmoPosition_t nAmmoPos ) const;
	int GetWeight( void ) const;
	bool AllowsAutoSwitchTo( void ) const;
	bool AllowsAutoSwitchFrom( void ) const;
	bool AllowsAutoSwitchFrom_Impl( void ) const;
	int GetWeaponFlags( void ) const;
	int GetSlot( void ) const;
	int GetPosition( void ) const;
	char const * GetName( void ) const;
	char const * GetName_Impl( void ) const;
	char const * GetPrintName( void ) const;
	char const * GetShootSound( int iIndex ) const;
	char const * GetShootSound_Impl( int iIndex ) const;
	int GetRumbleEffect() const;
	bool UsesClipsForAmmo1( void ) const;
	bool UsesClipsForAmmo2( void ) const;
	bool					IsMeleeWeapon() const;

	void OnMouseWheel( int nDirection ) {}

	// derive this function if you mod uses encrypted weapon info files
	const unsigned char * GetEncryptionKey( void );
	const unsigned char * GetEncryptionKey_Impl( void );

	int GetPrimaryAmmoType( void ) const { return m_iPrimaryAmmoType; }
	int GetSecondaryAmmoType( void ) const { return m_iSecondaryAmmoType; }
	int						Clip1() const { return m_iClip1; }
	int						Clip2() const { return m_iClip2; }

	// Ammo quantity queries for weapons that do not use clips. These are only
	// used to determine how much ammo is in a weapon that does not have an owner.
	// That is, a weapon that's on the ground for the player to get ammo out of.
	int GetPrimaryAmmoCount() { return m_iPrimaryAmmoCount; }
	void SetPrimaryAmmoCount( int count ) { m_iPrimaryAmmoCount = count; }

	int GetSecondaryAmmoCount() { return m_iSecondaryAmmoCount; }
	void SetSecondaryAmmoCount( int count ) { m_iSecondaryAmmoCount = count; }

	int GetReserveAmmoCount( AmmoPosition_t nAmmoPosition, CBaseCombatCharacter * pForcedOwner = nullptr  );
	int SetReserveAmmoCount( AmmoPosition_t nAmmoPosition, int nCount, bool bSuppressSound = false, CBaseCombatCharacter * pOwner = nullptr );
	int GiveReserveAmmo( AmmoPosition_t nAmmoPosition, int nCount, bool bSuppressSound = false, CBaseCombatCharacter * pOwner = nullptr );

	CHudTexture const * GetSpriteActive( void ) const;
	CHudTexture const * GetSpriteInactive( void ) const;
	CHudTexture const * GetSpriteAmmo( void ) const;
	CHudTexture const * GetSpriteAmmo2( void ) const;
	CHudTexture const * GetSpriteCrosshair( void ) const;
	CHudTexture const * GetSpriteAutoaim( void ) const;
	CHudTexture const * GetSpriteZoomedCrosshair( void ) const;
	CHudTexture const * GetSpriteZoomedAutoaim( void ) const;

	Activity ActivityOverride( Activity baseAct, bool *pRequired );
	acttable_t* ActivityList( void ) { return nullptr; }
	int ActivityListCount( void ) { return 0; }

	 void			Activate_Impl( void );

public:

// Server Only Methods

	CBaseWeaponWorldModel*	CreateWeaponWorldModel( void );

	DECLARE_DATADESC();
	void FallInit( void );						// prepare to fall to the ground
	void FallThink( void );						// make the weapon fall to the ground after spawning

	// Weapon spawning
	bool					IsConstrained() { return m_pConstraint != nullptr; }
	bool					IsInBadPosition ( void );				// Is weapon in bad position to pickup?
	bool					RepositionWeapon ( void );				// Attempts to reposition the weapon in a location where it can be
	void Materialize( void );
	void Materialize_Impl( void );					// make a weapon visible and tangible
	void					AttemptToMaterialize( void );			// see if the game rules will let the weapon become visible and tangible
	void CheckRespawn( void );
	void CheckRespawn_Impl( void );					// see if this weapon should respawn after being picked up
	CBaseEntity				*Respawn_Impl ( void );						// copy a weapon

	static int				GetAvailableWeaponsInBox( CBaseCombatWeapon **pList, int listMax, const Vector &mins, const Vector &maxs );

	// Weapon dropping / destruction
	void Delete( void );
	void					DestroyItem( void );
	void Kill( void );

	int CapabilitiesGet( void );
	int CapabilitiesGet_Impl( void ) { return 0; }
	 int				ObjectCaps_Impl( void );

	bool					IsRemoveable() { return m_bRemoveable; }
	void					SetRemoveable( bool bRemoveable ) { m_bRemoveable = bRemoveable; }

	// Returns bits for	weapon conditions

	void Operator_FrameUpdate( CBaseCombatCharacter  *pOperator );
	void Operator_HandleAnimEvent( animevent_t *pEvent, CBaseCombatCharacter *pOperator );
	void Operator_HandleAnimEvent_Impl( animevent_t *pEvent, CBaseCombatCharacter *pOperator );
	void Operator_ForceNPCFire( CBaseCombatCharacter  *pOperator, bool bSecondary, CBaseEntity *pTarget = nullptr ) { return; }
	// NOTE: This should never be called when a character is operating the weapon.  Animation events should be
	// routed through the character, and then back into CharacterAnimEvent()
	void					HandleAnimEvent_Impl( animevent_t *pEvent );

	 int				UpdateTransmitState_Impl( void );

	[[= ks::reflect::Input{ .name = "HideWeapon", .type = FIELD_VOID } ]] void					InputHideWeapon( inputdata_t &inputdata );
	void					Use_Impl( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );

	void MakeWeaponNameFromEntity( CBaseEntity *pOther );

	//weapon module body groups
	void SetWeaponModules( void );

// Client only methods

// 	virtual float GetAttributeFloat( const char* szAttribClassName ) const;
// 	virtual bool GetAttributeBool( const char* szAttribClassName ) const;
// 	virtual int GetAttributeInt( const char* szAttribClassName ) const;

	WEAPON_FILE_INFO_HANDLE	GetWeaponFileInfoHandle() const { return m_hWeaponFileInfo; }

	// Is the carrier alive?
	bool					IsCarrierAlive() const;
	bool IsAlwaysActive( void ) { return false; }

	bool CanLower( void ) { return false; }
	bool Ready( void ) { return false; }
	bool Lower( void ) { return false; }

	void HideThink( void );
	bool CanReload( void ) { return true; }

	bool IsSilentPickupThirdperson( CBaseCombatCharacter *pNewOwner ) { return false; }

// FTYPEDESC_INSENDTABLE STUFF
private:
	typedef CHandle< CBaseCombatCharacter > CBaseCombatCharacterHandle;
	[[= ks::reflect::Net{} ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< CBaseCombatCharacterHandle > m_hOwner{ this };				// Player carrying this weapon
public:
	// Networked fields
	[[= ks::reflect::Net{ .bits = VIEWMODEL_INDEX_BITS, .flags = SPROP_UNSIGNED, .table = "DT_LocalWeaponData" } ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< int > m_nViewModelIndex{ this };
	// Weapon firing
	[[= ks::reflect::Net{ .table = "DT_LocalActiveWeaponData" } ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE, .tolerance = TD_MSECTOLERANCE } ]] ks::net::var< float > m_flNextPrimaryAttack{ this };						// soonest time ItemPostFrame will call PrimaryAttack
	[[= ks::reflect::Net{ .table = "DT_LocalActiveWeaponData" } ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE, .tolerance = TD_MSECTOLERANCE } ]] ks::net::var< float > m_flNextSecondaryAttack{ this };						// soonest time ItemPostFrame will call SecondaryAttack

	// Weapon art
	[[= ks::reflect::Net{ .enc = ks::reflect::WireEnc::ModelIndex } ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE | FTYPEDESC_MODELINDEX } ]] ks::net::var< int > m_iViewModelIndex{ this };
	[[= ks::reflect::Net{ .enc = ks::reflect::WireEnc::ModelIndex } ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE | FTYPEDESC_MODELINDEX } ]] ks::net::var< int > m_iWorldModelIndex{ this };

	[[= ks::reflect::Net{ .enc = ks::reflect::WireEnc::ModelIndex } ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE | FTYPEDESC_MODELINDEX } ]] ks::net::var< int > m_iWorldDroppedModelIndex{ this };

	[[= ks::reflect::Net{ .bits = 8, .table = "DT_LocalWeaponData" } ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< int > m_iWeaponModule{ this };

	[[= ks::reflect::Net{ .bits = 8 } ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< int > m_iNumEmptyAttacks{ this };

	typedef CHandle<CBaseWeaponWorldModel> CBaseWeaponWorldModelHandle;
	[[= ks::reflect::Net{} ]] ks::net::var< CBaseWeaponWorldModelHandle > m_hWeaponWorldModel{ this };

	CBaseWeaponWorldModel* GetWeaponWorldModel( void ) { return m_hWeaponWorldModel->Get(); }

	void ShowWeaponWorldModel( bool bVisible );

public:
	// Weapon data
	[[= ks::reflect::Net{ .bits = 2, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Proxy<RecvProxy_State, ks::reflect::WireSide::Recv>{} ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< int > m_iState{ this };				// See WEAPON_* definition
	[[= ks::reflect::Net{ .bits = 8, .table = "DT_LocalWeaponData" } ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< int > m_iPrimaryAmmoType{ this };		// "primary" ammo index into the ammo info array
	[[= ks::reflect::Net{ .bits = 8, .table = "DT_LocalWeaponData" } ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< int > m_iSecondaryAmmoType{ this };	// "secondary" ammo index into the ammo info array
	[[= ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Proxy<SendProxy_IntAddOne, ks::reflect::WireSide::Send>{} ]] [[= ks::reflect::Proxy<RecvProxy_IntSubOne, ks::reflect::WireSide::Recv>{} ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< int > m_iClip1{ this };				// number of shots left in the primary weapon clip, -1 it not used
	[[= ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Proxy<SendProxy_IntAddOne, ks::reflect::WireSide::Send>{} ]] [[= ks::reflect::Proxy<RecvProxy_IntSubOne, ks::reflect::WireSide::Recv>{} ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< int > m_iClip2{ this };				// number of shots left in the secondary weapon clip, -1 it not used

	[[= ks::reflect::Net{ .bits = 10 } ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< int > m_iPrimaryReserveAmmoCount{ this };	// amount of reserve ammo. This used to be on the player ( m_iAmmo ) but we're moving it to the weapon.
	[[= ks::reflect::Net{ .bits = 10 } ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< int > m_iSecondaryReserveAmmoCount{ this };	// amount of reserve ammo. This used to be on the player ( m_iAmmo ) but we're moving it to the weapon.

public:

	float					m_flLastTimeInAir;
	 void			PhysicsSimulate_Impl( void );

// Non-networked prediction fields
	[[= ks::reflect::Net{ .table = "DT_LocalActiveWeaponData" } ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE, .tolerance = TD_MSECTOLERANCE } ]] ks::net::var< float > m_flTimeWeaponIdle{ this };							// soonest time ItemPostFrame will call WeaponIdle
	// Sounds
	float					m_flNextEmptySoundTime;				// delay on empty sound playing
	float					m_fMinRange1;			// What's the closest this weapon can be used?
	float					m_fMinRange2;			// What's the closest this weapon can be used?
	float					m_fMaxRange1;			// What's the furthest this weapon can be used?
	float					m_fMaxRange2;			// What's the furthest this weapon can be used?
	float					m_fFireDuration;		// The amount of time that the weapon has sustained firing
	int						m_iReloadActivityIndex;

private:
	Activity				m_Activity;
	int						m_iPrimaryAmmoCount;
	int						m_iSecondaryAmmoCount;

public:
	string_t				m_iszName;				// Classname of this weapon.

private:
	bool					m_bRemoveable;
public:
	// Weapon state
	ks::net::var< bool > m_bInReload{ this };									// Are we in the middle of a reload;
	bool					m_bFireOnEmpty;												// True when the gun is empty and the player is still holding down the attack key(s)
	bool					m_bFiresUnderwater;		// true if this weapon can fire underwater
	bool					m_bAltFiresUnderwater;		// true if this weapon can fire underwater
	bool					m_bReloadsSingly;		// Tryue if this weapon reloads 1 round at a time

	float					m_flWeaponTauntHideTimeout;

// FTYPEDESC_INSENDTABLE STUFF (end)
public:
	Activity				GetIdealActivity( void ) { return m_IdealActivity; }
	int						GetIdealSequence( void ) { return m_nIdealSequence; }

	bool					SetIdealActivity( Activity ideal );
	void					MaintainIdealActivity( void );

private:
	int						m_nIdealSequence;
	Activity				m_IdealActivity;

public:

	[[no_unique_address]] ks::net::sent_by_derived< "m_nNextThinkTick" > m_sentByDerived; // initialised in the constructor (basecombatweapon.cpp)

	int						WeaponState() const { return m_iState; }

	int						m_iSubType;

	float					m_flUnlockTime;
	EHANDLE					m_hLocker;				// Who locked this weapon.

	[[= ks::reflect::Net{ .bits = -1, .table = "DT_LocalWeaponData" } ]] ks::net::var< bool > m_bFlipViewModel{ this };

	[[= ks::reflect::Net{ .bits = -1, .table = "DT_LocalWeaponData" } ]] ks::net::var< int > m_iWeaponOrigin{ this };			// How the player acquired the weapon

	IPhysicsConstraint		*GetConstraint() { return m_pConstraint; }

	 CStudioHdr			*OnNewModel_Impl() ;
	void						ClassifyWeaponModel( void );
	WeaponModelClassification_t	GetWeaponModelClassification( void );
	void						VerifyAndSetContextSensitiveWeaponModel( void );

private:
	WeaponModelClassification_t m_WeaponModelClassification;

	WEAPON_FILE_INFO_HANDLE	m_hWeaponFileInfo;
	IPhysicsConstraint		*m_pConstraint;

	int						m_iAltFireHudHintCount;		// How many times has this weapon displayed its alt-fire HUD hint?
	int						m_iReloadHudHintCount;		// How many times has this weapon displayed its reload HUD hint?
	bool					m_bAltFireHudHintDisplayed;	// Have we displayed an alt-fire HUD hint since this weapon was deployed?
	bool					m_bReloadHudHintDisplayed;	// Have we displayed a reload HUD hint since this weapon was deployed?
	float					m_flHudHintPollTime;	// When to poll the weapon again for whether it should display a hud hint.
	float					m_flHudHintMinDisplayTime; // if the hint is squelched before this, reset my counter so we'll display it again.

	// Server only

	// Outputs
protected:
	[[= ks::reflect::Key{ .name = "OnPlayerUse" } ]] COutputEvent			m_OnPlayerUse;		// Fired when the player uses the weapon.
	[[= ks::reflect::Key{ .name = "OnPlayerPickup" } ]] COutputEvent			m_OnPlayerPickup;	// Fired when the player picks up the weapon.
	[[= ks::reflect::Key{ .name = "OnNPCPickup" } ]] COutputEvent			m_OnNPCPickup;		// Fired when an NPC picks up the weapon.
	[[= ks::reflect::Key{ .name = "OnCacheInteraction" } ]] COutputEvent			m_OnCacheInteraction;	// For awarding lambda cache achievements in HL2 on 360. See .FGD file for details

};




class CBaseGrenade : public CBaseAnimating, public CDefaultPlayerPickupVPhysics
{
	[[no_unique_address]] ks::kind_stamp< CBaseGrenade > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_BaseGrenade" } ]]
	[[= ks::reflect::From<"m_flDamage", ks::reflect::Net{ .bits = 10, .low = 0.0, .high = 256.0f, .flags = SPROP_ROUNDDOWN }>{} ]]
	[[= ks::reflect::From<"m_DmgRadius", ks::reflect::Net{ .bits = 10, .low = 0.0, .high = 1024.0f, .flags = SPROP_ROUNDDOWN }>{} ]]
	[[= ks::reflect::From<"m_bIsLive", ks::reflect::Net{ .bits = 1, .flags = SPROP_UNSIGNED }>{} ]]
	[[= ks::reflect::From<"m_hThrower", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_vecVelocity", ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE, .enc = ks::reflect::WireEnc::Vector }>{} ]]
	[[= ks::reflect::From<"m_fFlags", ks::reflect::Net{ .bits = PLAYER_FLAG_BITS, .flags = SPROP_UNSIGNED }, SendProxy_CropFlagsToPlayerFlagBitsLength>{} ]]
	[[= ks::reflect::Exclude{ .table = "DT_AnimTimeMustBeFirst", .prop = "m_flAnimTime" } ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CBaseGrenade, CBaseAnimating );
public:

	CBaseGrenade(void);
	~CBaseGrenade(void);

	DECLARE_PREDICTABLE();
	DECLARE_NETWORKCLASS();

	DECLARE_DATADESC();

	 void		Precache_Impl( void );

	void Explode( trace_t *pTrace, int bitsDamageType );
	void Explode_Impl( trace_t *pTrace, int bitsDamageType );
	void				Smoke( void );

	void				BounceTouch( CBaseEntity *pOther );
	void				SlideTouch( CBaseEntity *pOther );
	void				ExplodeTouch( CBaseEntity *pOther );
	void				DangerSoundThink( void );
	void				PreDetonate( void );
	void Detonate( void );
	void Detonate_Impl( void );
	void				DetonateUse( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );
	void				TumbleThink( void );

	Vector GetBlastForce() { return vec3_origin; }

	void BounceSound( void );
	void BounceSound_Impl( void );
	 int			BloodColor_Impl( void ) { return DONT_BLEED; }
	 void		Event_Killed_Impl( const CTakeDamageInfo &info );

	float GetShakeAmplitude( void );
	float GetShakeAmplitude_Impl( void ) { return 25.0; }
	float GetShakeRadius( void ) { return 750.0; }

	const char * GetParticleSystemName( int pointContents, surfacedata_t *pdata = nullptr );
	const char * GetParticleSystemName_Impl( int pointContents, surfacedata_t *pdata = nullptr ) { return nullptr; }

	GrenadeType_t GetGrenadeType( void );
	GrenadeType_t GetGrenadeType_Impl( void ) { return GRENADE_TYPE_EXPLOSIVE; }

	// Damage accessors.
	 float GetDamage_Impl()
	{
		return m_flDamage;
	}
	float GetDamageRadius() {
		return m_DmgRadius;
	}

	 void SetDamage_Impl(float flDamage)
	{
		m_flDamage = flDamage;
	}

	void SetDamageRadius(float flDamageRadius) {
		m_DmgRadius = flDamageRadius;
	}

	// Bounce sound accessors.
	void SetBounceSound( const char *pszBounceSound )
	{
		m_iszBounceSound = MAKE_STRING( pszBounceSound );
	}

	CBaseCombatCharacter *GetThrower( void );
	void				  SetThrower( CBaseCombatCharacter *pThrower );
	CBaseEntity *GetOriginalThrower() { return m_hOriginalThrower; }

	// Allow +USE pickup
	int ObjectCaps_Impl()
	{
		return (BaseClass::ObjectCaps_Impl() | FCAP_IMPULSE_USE | FCAP_USE_IN_RADIUS);
	}

	void				Use_Impl( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );

public:
	[[no_unique_address]] ks::net::sent_by_derived< "m_vecVelocity", "m_fFlags" > m_sentByDerived; // initialised in the constructor (baseflex.cpp)

	bool				m_bHasWarnedAI;				// whether or not this grenade has issued its DANGER sound to the world sound list yet.
	[[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< bool > m_bIsLive{ this };					// Is this grenade live, or can it be picked up?
	[[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< float > m_DmgRadius{ this };				// How far do I do damage?
	[[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE, .tolerance = TD_MSECTOLERANCE } ]] ks::net::var< float > m_flNextAttack{ this };
	float				m_flDetonateTime;			// Time at which to detonate.
	float				m_flWarnAITime;				// Time at which to warn the AI

protected:

	[[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< float > m_flDamage{ this };		// Damage to inflict.
	string_t m_iszBounceSound;	// The sound to make on bouncing.  If not NULL, overrides the BounceSound() function.

private:
	[[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::handle< CBaseEntity > m_hThrower{ this };					// Who threw this grenade
	EHANDLE			m_hOriginalThrower;							// Who was the original thrower of this grenade

	CBaseGrenade( const CBaseGrenade & ); // not defined, not accessible

};

// ==========================================================================================
// props (former :props)
// ==========================================================================================



class INavAvoidanceObstacle
{
public:
	bool IsPotentiallyAbleToObstructNavAreas( void ) const;	// could we at some future time obstruct nav?
	float GetNavObstructionHeight( void ) const;			// height at which to obstruct nav areas
	bool CanObstructNavAreas( void ) const;					// can we obstruct nav right this instant?
	CBaseEntity *GetObstructingEntity( void );
	void OnNavMeshLoaded( void );

	// the former pure virtuals: every obstacle class implements them
	bool IsPotentiallyAbleToObstructNavAreas_Impl( void ) const = delete;
	float GetNavObstructionHeight_Impl( void ) const = delete;
	bool CanObstructNavAreas_Impl( void ) const = delete;
	CBaseEntity *GetObstructingEntity_Impl( void ) = delete;
	void OnNavMeshLoaded_Impl( void ) = delete;

protected:
	explicit INavAvoidanceObstacle( std::uint16_t kind ) : m_obstacleKind( kind ) { }

private:
	std::uint16_t m_obstacleKind;
};

class CBaseProp : public CBaseAnimating
{
	[[no_unique_address]] ks::kind_stamp< CBaseProp > m_kindStamp{ this };
	DECLARE_CLASS( CBaseProp, CBaseAnimating );
public:

	void Spawn_Impl( void );
	void Precache_Impl( void );
	void Activate_Impl( void );
	using BaseClass::KeyValue_Impl;
	bool KeyValue_Impl( const char *szKeyName, const char *szValue );
	void CalculateBlockLOS( void );
	int  ParsePropData( void );

	void DrawDebugGeometryOverlays_Impl( void );

	// Don't treat as a live target
	bool IsAlive( void );
	bool IsAlive_Impl( void ) { return false; }
	bool OverridePropdata();
	bool OverridePropdata_Impl() { return true; }
};

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
class CBreakableProp : public CBaseProp, public IBreakableWithPropData, public CDefaultPlayerPickupVPhysics
{
	[[no_unique_address]] ks::kind_stamp< CBreakableProp > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_BreakableProp" } ]]
	static constexpr bool ks_class = true;

public:
	// Defined in props.cpp: implicit here, GCC 17 writes the member destructor instantiations
	// (CEntityOutputTemplate) into the BMI in a form its lazy reader rejects ("Bad file data").
	~CBreakableProp();
	CBreakableProp();

	DECLARE_CLASS( CBreakableProp, CBaseProp );
	DECLARE_SERVERCLASS();
	DECLARE_DATADESC();

	void Spawn_Impl();
	void Precache_Impl();
	float GetAutoAimRadius_Impl() { return 24.0f; }
	void UpdateOnRemove_Impl();

	void BreakablePropTouch( CBaseEntity *pOther );

	int OnTakeDamage_Impl( const CTakeDamageInfo &info );
	void Event_Killed_Impl( const CTakeDamageInfo &info );
	void Break( CBaseEntity *pBreaker, const CTakeDamageInfo &info );
	void BreakThink( void );
	void AnimateThink( void );

	void PlayPuntSound();

	[[= ks::reflect::Input{ .name = "Break", .type = FIELD_VOID } ]] void InputBreak( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "AddHealth", .type = FIELD_INTEGER } ]] void InputAddHealth( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "RemoveHealth", .type = FIELD_INTEGER } ]] void InputRemoveHealth( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetHealth", .type = FIELD_INTEGER } ]] void InputSetHealth( inputdata_t &inputdata );

	int	 GetNumBreakableChunks( void ) { return m_iNumBreakableChunks; }

	bool OverridePropdata_Impl() { return false; }
	IPhysicsObject * GetRootPhysicsObjectForBreak();
	IPhysicsObject * GetRootPhysicsObjectForBreak_Impl();

	bool PropDataOverrodeBlockLOS( void ) { return m_bBlockLOSSetByPropData; }
	bool PropDataOverrodeAIWalkable( void ) { return m_bIsWalkableSetByPropData; }

	bool HasPreferredCarryAnglesForPlayer_Impl( CBasePlayer *pPlayer );

	QAngle PreferredCarryAngles_Impl( void ) { return m_preferredCarryAngles; }

	void Ignite_Impl( float flFlameLifetime, bool bNPCOnly, float flSize = 0.0f, bool bCalledByLevelDesigner = false );

	// Specific interactions
	void	HandleFirstCollisionInteractions( int index, gamevcollisionevent_t *pEvent );
	void	HandleInteractionStick( int index, gamevcollisionevent_t *pEvent );
	void	StickAtPosition( const Vector &stickPosition, const Vector &savePosition, const QAngle &saveAngles );

	// Disable auto fading under dx7 or when level fades are specified
	void	DisableAutoFade();

public:
	[[= ks::reflect::Key{ .name = "OnBreak" } ]] COutputEvent	m_OnBreak;
	[[= ks::reflect::Key{ .name = "OnHealthChanged" } ]] COutputFloat	m_OnHealthChanged;
	[[= ks::reflect::Key{ .name = "OnTakeDamage" } ]] COutputEvent	m_OnTakeDamage;

	[[= ks::reflect::Key{ .name = "physdamagescale", .input = true } ]] float			m_impactEnergyScale;

	[[= ks::reflect::Key{ .name = "minhealthdmg" } ]] int				m_iMinHealthDmg;

	QAngle			m_preferredCarryAngles;

public:
// IBreakableWithPropData
	void			SetDmgModBullet_Impl( float flDmgMod ) { m_flDmgModBullet = flDmgMod; }
	void			SetDmgModClub_Impl( float flDmgMod ) { m_flDmgModClub = flDmgMod; }
	void			SetDmgModExplosive_Impl( float flDmgMod ) { m_flDmgModExplosive = flDmgMod; }
	void			SetDmgModFire( float flDmgMod ) { m_flDmgModFire = flDmgMod; }
	float			GetDmgModBullet_Impl( void ) { return m_flDmgModBullet; }
	float			GetDmgModClub_Impl( void ) { return m_flDmgModClub; }
	float			GetDmgModExplosive_Impl( void ) { return m_flDmgModExplosive; }
	float			GetDmgModFire_Impl( void ) { return m_flDmgModFire; }
	void			SetExplosiveRadius_Impl( float flRadius ) { m_explodeRadius = flRadius; }
	void			SetExplosiveDamage_Impl( float flDamage ) { m_explodeDamage = flDamage; }
	float			GetExplosiveRadius_Impl( void ) { return m_explodeRadius; }
	float			GetExplosiveDamage_Impl( void ) { return m_explodeDamage; }
	void			SetPhysicsDamageTable_Impl( string_t iszTableName ) { m_iszPhysicsDamageTableName = iszTableName; }
	string_t		GetPhysicsDamageTable_Impl( void ) { return m_iszPhysicsDamageTableName; }
	void			SetBreakableModel_Impl( string_t iszModel ) { m_iszBreakableModel = iszModel; }
	string_t 		GetBreakableModel_Impl( void ) { return m_iszBreakableModel; }
	void			SetBreakableSkin_Impl( int iSkin ) { m_iBreakableSkin = iSkin; }
	int				GetBreakableSkin_Impl( void ) { return m_iBreakableSkin; }
	void			SetBreakableCount_Impl( int iCount ) { m_iBreakableCount = iCount; }
	int				GetBreakableCount_Impl( void ) { return m_iBreakableCount; }
	void			SetMaxBreakableSize_Impl( int iSize ) { m_iMaxBreakableSize = iSize; }
	int				GetMaxBreakableSize_Impl( void ) { return m_iMaxBreakableSize; }
	void			SetPropDataBlocksLOS_Impl( bool bBlocksLOS ) { m_bBlockLOSSetByPropData = true; SetBlocksLOS( bBlocksLOS ); }
	void			SetPropDataIsAIWalkable_Impl( bool b ) { m_bIsWalkableSetByPropData = true; SetAIWalkable( b ); }
	void			SetBasePropData_Impl( string_t iszBase ) { m_iszBasePropData = iszBase; }
	string_t		GetBasePropData_Impl( void ) { return m_iszBasePropData; }
	void			SetInteraction_Impl( propdata_interactions_t Interaction ) { m_iInteractions |= (1 << Interaction); }
	void			RemoveInteraction( propdata_interactions_t Interaction ) { m_iInteractions &= ~(1 << Interaction); }
	bool			HasInteraction_Impl( propdata_interactions_t Interaction ) { return ( m_iInteractions & (1 << Interaction) ) != 0; }
	void			SetMultiplayerBreakMode_Impl( mp_break_t mode ) { m_mpBreakMode = mode; }
	mp_break_t		GetMultiplayerBreakMode_Impl( void ) const { return m_mpBreakMode; }

// derived by multiplayer phys props:
	// Base prop_physics can be client-side etc
	void SetPhysicsMode_Impl(int iMode) { m_iPhysicsMode = iMode; }
	int GetPhysicsMode_Impl() { return m_iPhysicsMode; }

	// Copy fade from another breakable prop
	void CopyFadeFrom( CBreakableProp *pSource );

protected:

	bool			UpdateHealth( int iNewHealth, CBaseEntity *pActivator );
	public:
	void OnBreak( const Vector &vecVelocity, const AngularImpulse &angVel, CBaseEntity *pBreaker ) {}
protected:

protected:

	//Base prop_physics can be client-side etc
	int				m_iPhysicsMode;

	unsigned int	m_createTick;
	[[= ks::reflect::Key{ .name = "PressureDelay" } ]] float			m_flPressureDelay;
	EHANDLE			m_hBreaker;

	[[= ks::reflect::Key{ .name = "PerformanceMode" } ]] PerformanceMode_t m_PerformanceMode;

	// Prop data storage
	float			m_flDmgModBullet;
	float			m_flDmgModClub;
	float			m_flDmgModExplosive;
	float			m_flDmgModFire;
	string_t		m_iszPhysicsDamageTableName;
	string_t		m_iszBreakableModel;
	int				m_iBreakableSkin;
	int				m_iBreakableCount;
	int				m_iMaxBreakableSize;
	string_t		m_iszBasePropData;
	int				m_iInteractions;
	[[= ks::reflect::Key{ .name = "ExplodeDamage" } ]] float			m_explodeDamage;
	[[= ks::reflect::Key{ .name = "ExplodeRadius" } ]] float			m_explodeRadius;

	// Count of how many pieces we'll break into, custom or generic
	int				m_iNumBreakableChunks;

	void			SetEnableMotionPosition( const Vector &position, const QAngle &angles );
	bool			GetEnableMotionPosition( Vector *pPosition, QAngle *pAngles );
	void			ClearEnableMotionPosition();
private:
	CBaseEntity		*FindEnableMotionFixup();

public:
	bool OnAttemptPhysGunPickup_Impl( CBasePlayer *pPhysGunUser, PhysGunPickup_t reason );
	void OnPhysGunPickup_Impl( CBasePlayer *pPhysGunUser, PhysGunPickup_t reason );
	void OnPhysGunDrop_Impl( CBasePlayer *pPhysGunUser, PhysGunDrop_t reason );
	AngularImpulse PhysGunLaunchAngularImpulse_Impl();
	CBasePlayer *HasPhysicsAttacker_Impl( float dt );
	void SetPhysicsAttacker( CBasePlayer *pEntity, float flTime );

protected:
	void CheckRemoveRagdolls();

private:
	[[= ks::reflect::Input{ .name = "EnablePhyscannonPickup", .type = FIELD_VOID } ]] void InputEnablePhyscannonPickup( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "DisablePhyscannonPickup", .type = FIELD_VOID } ]] void InputDisablePhyscannonPickup( inputdata_t &inputdata );

	[[= ks::reflect::Input{ .name = "EnablePuntSound", .type = FIELD_VOID } ]] void InputEnablePuntSound( inputdata_t &inputdata ) { m_bUsePuntSound = true; }
	[[= ks::reflect::Input{ .name = "DisablePuntSound", .type = FIELD_VOID } ]] void InputDisablePuntSound( inputdata_t &inputdata ) { m_bUsePuntSound = false; }

	// Prevents fade scale from happening
	void ForceFadeScaleToAlwaysVisible();
	void RampToDefaultFadeScale();

private:
	enum PhysgunState_t
	{
		PHYSGUN_MUST_BE_DETACHED = 0,
		PHYSGUN_IS_DETACHING,
		PHYSGUN_CAN_BE_GRABBED,
		PHYSGUN_ANIMATE_ON_PULL,
		PHYSGUN_ANIMATE_IS_ANIMATING,
		PHYSGUN_ANIMATE_FINISHED,
		PHYSGUN_ANIMATE_IS_PRE_ANIMATING,
		PHYSGUN_ANIMATE_IS_POST_ANIMATING,
	};

	CHandle<CBasePlayer>	m_hPhysicsAttacker;
	float					m_flLastPhysicsInfluenceTime;
	bool					m_bBlockLOSSetByPropData;
	bool					m_bIsWalkableSetByPropData;
	bool					m_bOriginalBlockLOS;	// BlockLOS state before physgun pickup
	char					m_nPhysgunState;		// Ripped-off state
	[[= ks::reflect::Key{ .name = "OnPhysCannonDetach" } ]] COutputEvent			m_OnPhysCannonDetach;	// We've ripped it off!
	[[= ks::reflect::Key{ .name = "OnPhysCannonAnimatePreStarted" } ]] COutputEvent			m_OnPhysCannonAnimatePreStarted;	// Started playing the pre-pull animation
	[[= ks::reflect::Key{ .name = "OnPhysCannonAnimatePullStarted" } ]] COutputEvent			m_OnPhysCannonAnimatePullStarted;	// Player started the pull anim
	[[= ks::reflect::Key{ .name = "OnPhysCannonAnimatePostStarted" } ]] COutputEvent			m_OnPhysCannonAnimatePostStarted;	// Started playing the post-pull animation
	[[= ks::reflect::Key{ .name = "OnPhysCannonPullAnimFinished" } ]] COutputEvent			m_OnPhysCannonPullAnimFinished; // We've had our pull anim finished, or the post-pull has finished if there is one
	float					m_flDefaultFadeScale;	// Things may temporarily change the fade scale, but this is its steady-state condition

	mp_break_t m_mpBreakMode;

	EHANDLE					m_hLastAttacker;		// Last attacker that harmed me.
	EHANDLE					m_hFlareEnt;
	[[= ks::reflect::Key{ .name = "puntsound" } ]] string_t				m_iszPuntSound;
	ks::net::var< bool > m_noGhostCollision{ this };
	bool					m_bUsePuntSound;
protected:
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE, .enc = ks::reflect::WireEnc::QAngles } ]] [[= ks::reflect::Proxy<SendProxy_UnmodifiedQAngles, ks::reflect::WireSide::Send>{} ]] ks::net::vec< QAngle > m_qPreferredPlayerCarryAngles{ this };
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bClientPhysics{ this };
};

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
class CDynamicProp : public CBreakableProp, public IPositionWatcher
{
	[[no_unique_address]] ks::kind_stamp< CDynamicProp > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_DynamicProp" } ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CDynamicProp, CBreakableProp );

public:
	// Defined in props.cpp: implicit here, GCC 17 writes the member destructor instantiations
	// (CEntityOutputTemplate) into the BMI in a form its lazy reader rejects ("Bad file data").
	~CDynamicProp();
	DECLARE_SERVERCLASS();
	DECLARE_DATADESC();

	CDynamicProp();

	void	Spawn_Impl( void );
	bool	CreateVPhysics_Impl( void );
	void	CreateBoneFollowers();
	void	UpdateOnRemove_Impl( void );
	void	AnimThink( void );
	void	PropSetSequence( int nSequence );
	void	OnRestore_Impl( void );
	bool	OverridePropdata_Impl( void );
	void	HandleAnimEvent_Impl( animevent_t *pEvent );
	int		ShouldTransmit_Impl( const CCheckTransmitInfo *pInfo );

	// baseentity - watch dynamic hierarchy updates
	void	SetParent_Impl( CBaseEntity* pNewParent, int iAttachment = -1 );
	bool			TestCollision_Impl( const Ray_t &ray, unsigned int mask, trace_t& trace );

	// breakable prop
	IPhysicsObject *GetRootPhysicsObjectForBreak_Impl();

	// IPositionWatcher
	void NotifyPositionChanged_Impl( CBaseEntity *pEntity );

	inline void SetGlowColor( int r, int g, int b );
	inline const color24 GetGlowColor() const;

	// Input handlers
	[[= ks::reflect::Input{ .name = "SetAnimation", .type = FIELD_STRING } ]] void InputSetAnimation( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetAnimationNoReset", .type = FIELD_STRING } ]] void InputSetAnimationNoReset( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetDefaultAnimation", .type = FIELD_STRING } ]] void InputSetDefaultAnimation( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "TurnOn", .type = FIELD_VOID } ]]
	[[= ks::reflect::Input{ .name = "Enable", .type = FIELD_VOID } ]] void InputTurnOn( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "TurnOff", .type = FIELD_VOID } ]]
	[[= ks::reflect::Input{ .name = "Disable", .type = FIELD_VOID } ]] void InputTurnOff( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "DisableCollision", .type = FIELD_VOID } ]] void InputDisableCollision( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "EnableCollision", .type = FIELD_VOID } ]] void InputEnableCollision( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetPlaybackRate", .type = FIELD_FLOAT } ]] void InputSetPlaybackRate( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "BecomeRagdoll", .type = FIELD_VOID } ]] void InputBecomeRagdoll( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "FadeAndKill", .type = FIELD_VOID } ]] void InputFadeAndKill( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetGlowEnabled", .type = FIELD_VOID } ]] void InputSetGlowEnabled( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetGlowDisabled", .type = FIELD_VOID } ]] void InputSetGlowDisabled( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetGlowColor", .type = FIELD_COLOR32 } ]] void InputSetGlowColor( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "GlowColorRedValue", .type = FIELD_FLOAT } ]] void InputGlowColorRedValue( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "GlowColorGreenValue", .type = FIELD_FLOAT } ]] void InputGlowColorGreenValue( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "GlowColorBlueValue", .type = FIELD_FLOAT } ]] void InputGlowColorBlueValue( inputdata_t &inputdata );

	void UpdateBoneFollowers( void );

	[[= ks::reflect::Key{ .name = "OnAnimationBegun" } ]] COutputEvent		m_pOutputAnimBegun;
	[[= ks::reflect::Key{ .name = "OnAnimationDone" } ]] COutputEvent		m_pOutputAnimOver;

	[[= ks::reflect::Key{ .name = "DefaultAnim" } ]] string_t			m_iszDefaultAnim;

	int					m_iGoalSequence;
	int					m_iTransitionDirection;

	// Random animations
	bool				m_bAnimationDone;
	[[= ks::reflect::Key{ .name = "HoldAnimation" } ]] bool				m_bHoldAnimation;
	[[= ks::reflect::Key{ .name = "RandomAnimation" } ]] bool				m_bRandomAnimator;
	[[= ks::reflect::Key{ .name = "DisableBoneFollowers" } ]] bool				m_bDisableBoneFollowers;
	float				m_flNextRandAnim;
	[[= ks::reflect::Key{ .name = "MinAnimTime" } ]] float				m_flMinRandAnimTime;
	[[= ks::reflect::Key{ .name = "MaxAnimTime" } ]] float				m_flMaxRandAnimTime;
	short				m_nPendingSequence;

	[[= ks::reflect::Key{ .name = "StartDisabled" } ]] bool				m_bStartDisabled;
	[[= ks::reflect::Key{ .name = "AnimateEveryFrame" } ]] bool				m_bAnimateEveryFrame;

	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bUseHitboxesForRenderBox{ this };

	[[= ks::reflect::Net{ .bits = 32 } ]] [[= ks::reflect::Key{ .name = "glowdist" } ]] ks::net::var< float > m_flGlowMaxDist{ this };
	[[= ks::reflect::Net{} ]] [[= ks::reflect::Key{ .name = "glowenabled" } ]] ks::net::var< bool > m_bShouldGlow{ this };
	[[= ks::reflect::Net{ .bits = 32, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Proxy<SendProxy_Color32ToInt32, ks::reflect::WireSide::Send>{} ]] [[= ks::reflect::Key{ .name = "glowcolor" } ]] ks::net::color<> m_clrGlow{ this };
	[[= ks::reflect::Net{ .bits = -1 } ]] [[= ks::reflect::Key{ .name = "glowstyle" } ]] ks::net::var< int > m_nGlowStyle{ this };

protected:
	void FinishSetSequence( int nSequence );
	void PropSetAnim( const char *szAnim );
	bool ShouldSetCreateTime( inputdata_t &inputdata );
	void BoneFollowerHierarchyChanged();

	// Contained Bone Follower manager
	CBoneFollowerManager	m_BoneFollowerManager;
};

class CBasePropDoor : public CDynamicProp
{
	[[no_unique_address]] ks::kind_stamp< CBasePropDoor > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_BasePropDoor" } ]]
	[[= ks::reflect::Exclude{ .table = "DT_BaseAnimating", .prop = "m_flPoseParameter" } ]]
	[[= ks::reflect::Exclude{ .table = "DT_BaseAnimating", .prop = "m_flPlaybackRate" } ]]
	[[= ks::reflect::Exclude{ .table = "DT_BaseAnimating", .prop = "m_nMuzzleFlashParity" } ]]
	[[= ks::reflect::Exclude{ .table = "DT_BaseAnimatingOverlay", .prop = "overlay_vars" } ]]
	[[= ks::reflect::Exclude{ .table = "DT_BaseFlex", .prop = "m_flexWeight" } ]]
	[[= ks::reflect::Exclude{ .table = "DT_BaseFlex", .prop = "m_blinktoggle" } ]]
	[[= ks::reflect::KeyFrom<"m_ls.sLockedSound", ks::reflect::Key{ .name = "soundlockedoverride", .as = FIELD_SOUNDNAME } >{} ]]
	[[= ks::reflect::KeyFrom<"m_ls.sUnlockedSound", ks::reflect::Key{ .name = "soundunlockedoverride", .as = FIELD_SOUNDNAME } >{} ]]
	static constexpr bool ks_class = true;

public:
	// Defined in props.cpp: implicit here, GCC 17 writes the member destructor instantiations
	// (CEntityOutputTemplate) into the BMI in a form its lazy reader rejects ("Bad file data").
	~CBasePropDoor();

	DECLARE_CLASS( CBasePropDoor, CDynamicProp );
	DECLARE_SERVERCLASS();

	CBasePropDoor( void );

	void Spawn_Impl();
	void Precache_Impl();
	void Activate_Impl();
	int	ObjectCaps_Impl();

	bool IsAbleToCloseAreaPortals( void ) const;
	bool IsAbleToCloseAreaPortals_Impl( void ) const;

	void HandleAnimEvent_Impl( animevent_t *pEvent );

	// Base class services.
	// Do not make the functions in this block virtual!!
	// {
	inline bool IsDoorOpen();
	inline bool IsDoorAjar();
	inline bool IsDoorOpening();
	inline bool IsDoorClosed();
	inline bool IsDoorClosing();
	inline bool IsDoorBlocked() const;
	inline bool IsPlayerOpening();
	inline bool IsOpener(CBaseEntity *pEnt);

	bool IsDoorLocked() { return m_bLocked; }

	bool TestCollision_Impl( const Ray_t &ray, unsigned int mask, trace_t& trace );
	// }

	// Implement these in your leaf class.
	// {
	bool DoorCanClose( bool bAutoClose );
	bool DoorCanClose_Impl( bool bAutoClose ) { return true; }
	bool DoorCanOpen( void ) { return true; }

	float GetOpenInterval(void);
	float GetOpenInterval_Impl(void) = delete;

	enum DoorExtent_t
	{
		DOOR_EXTENT_OPEN = 1,
		DOOR_EXTENT_CLOSED = 2,
	};
	void ComputeDoorExtent( Extent *extent, unsigned int extentType );
	void ComputeDoorExtent_Impl( Extent *extent, unsigned int extentType ) = delete;	// extent contains the volume encompassing by the door in the specified states
	// }

protected:

	enum DoorState_t
	{
		DOOR_STATE_CLOSED = 0,
		DOOR_STATE_OPENING,
		DOOR_STATE_OPEN,
		DOOR_STATE_CLOSING,
		DOOR_STATE_AJAR,
	};

	// dvs: FIXME: make these private
	void DoorClose();

	CBasePropDoor *GetMaster( void ) { return m_hMaster; }
	bool HasSlaves( void ) { return ( !m_hDoorList.empty() ); }

	inline void SetDoorState( DoorState_t eDoorState );

	public:
	void CalcDoorSounds();
protected:

	[[= ks::reflect::Key{ .name = "returndelay" } ]] float m_flAutoReturnDelay;	// How many seconds to wait before automatically closing, -1 never closes automatically.
	std::vector< CHandle< CBasePropDoor > >	m_hDoorList;	// List of doors linked to us

	inline CBaseEntity *GetActivator();

	[[= ks::reflect::Key{ .name = "hardware" } ]] int		m_nHardwareType;

	// Called when the door becomes fully closed.
	public:
	void OnDoorClosed();
	void OnDoorClosed_Impl() {}
protected:
private:

	// Implement these in your leaf class.
	// {
	// Called when the door becomes fully open.
	public:
	void OnDoorOpened();
	void OnDoorOpened_Impl() {}
private:

	// Called to tell the door to start opening.
	public:
	void BeginOpening(CBaseEntity *pOpenAwayFrom);
	void BeginOpening_Impl(CBaseEntity *pOpenAwayFrom) = delete;
private:

	// Called to tell the door to start closing.
	public:
	void BeginClosing( void );
	void BeginClosing_Impl( void ) = delete;
private:

	// Called when blocked to tell the door to stop moving.
	public:
	void DoorStop( void );
	void DoorStop_Impl( void ) = delete;
private:

	// Called when blocked to tell the door to continue moving.
	public:
	void DoorResume( void );
	void DoorResume_Impl( void ) = delete;
private:

	// Called to send the door instantly to its spawn positions.
	public:
	void DoorTeleportToSpawnPosition();
	void DoorTeleportToSpawnPosition_Impl() = delete;
private:
	// }

protected:
	void UpdateAreaPortals( bool bOpen );
	void DisableAreaPortalThink( void );
	public:
	void Lock();
	void Lock_Impl();
protected:
	public:
	void Unlock();
	void Unlock_Impl();
protected:

private:

	// Main entry points for the door base behaviors.
	// Do not make the functions in this block virtual!!
	// {
	bool DoorActivate();
	void DoorOpen( CBaseEntity *pOpenAwayFrom );
	void OpenIfUnlocked(CBaseEntity *pActivator, CBaseEntity *pOpenAwayFrom);

	void DoorOpenMoveDone();
	void DoorCloseMoveDone();
	void DoorAutoCloseThink();

	public: void Use_Impl(CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value);
	private:
	void OnUse( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );

	inline bool WillAutoReturn() { return m_flAutoReturnDelay != -1; }

	public: void StartBlocked_Impl(CBaseEntity *pOther);
	private:
	void OnStartBlocked( CBaseEntity *pOther );
	void MasterStartBlocked( CBaseEntity *pOther );

	public: void Blocked_Impl(CBaseEntity *pOther);
	private:
	public: void EndBlocked_Impl(void);
	private:
	void OnEndBlocked( void );

	// Input handlers
	[[= ks::reflect::Input{ .name = "Close", .type = FIELD_VOID } ]] void InputClose(inputdata_t &inputdata);
	[[= ks::reflect::Input{ .name = "Lock", .type = FIELD_VOID } ]] void InputLock(inputdata_t &inputdata);
	[[= ks::reflect::Input{ .name = "Open", .type = FIELD_VOID } ]] void InputOpen(inputdata_t &inputdata);
	[[= ks::reflect::Input{ .name = "OpenAwayFrom", .type = FIELD_STRING } ]] void InputOpenAwayFrom(inputdata_t &inputdata);
	[[= ks::reflect::Input{ .name = "Toggle", .type = FIELD_VOID } ]] void InputToggle(inputdata_t &inputdata);
	[[= ks::reflect::Input{ .name = "Unlock", .type = FIELD_VOID } ]] void InputUnlock(inputdata_t &inputdata);

	void SetDoorBlocker( CBaseEntity *pBlocker );

	void SetMaster( CBasePropDoor *pMaster ) { m_hMaster = pMaster; }

	DoorState_t m_eDoorState;	// Holds whether the door is open, closed, opening, or closing.

	locksound_t m_ls;			// The sounds the door plays when being locked, unlocked, etc.
	EHANDLE		m_hActivator;

	EHANDLE	m_hBlocker;				// Entity blocking the door currently
	bool	m_bFirstBlocked;		// Marker for being the first door (in a group) to be blocked (needed for motion control)

protected:
	bool	m_bLocked;				// True if the door is locked.
	[[= ks::reflect::Key{ .name = "forceclosed" } ]] bool m_bForceClosed;			// True if this door must close no matter what.

	[[= ks::reflect::As{ FIELD_SOUNDNAME } ]] [[= ks::reflect::Key{ .name = "soundmoveoverride" } ]] string_t m_SoundMoving;
	[[= ks::reflect::As{ FIELD_SOUNDNAME } ]] [[= ks::reflect::Key{ .name = "soundopenoverride" } ]] string_t m_SoundOpen;
	[[= ks::reflect::As{ FIELD_SOUNDNAME } ]] [[= ks::reflect::Key{ .name = "soundcloseoverride" } ]] string_t m_SoundClose;

	int m_nPhysicsMaterial;

	// dvs: FIXME: can we remove m_flSpeed from CBaseEntity?
	//float m_flSpeed;			// Rotation speed when opening or closing in degrees per second.

	DECLARE_DATADESC();

	[[= ks::reflect::Key{ .name = "slavename" } ]] string_t m_SlaveName;

	CHandle< CBasePropDoor > m_hMaster;

	static void RegisterPrivateActivities();

	// Outputs
	[[= ks::reflect::Key{ .name = "OnBlockedClosing" } ]] COutputEvent m_OnBlockedClosing;		// Triggered when the door becomes blocked while closing.
	[[= ks::reflect::Key{ .name = "OnBlockedOpening" } ]] COutputEvent m_OnBlockedOpening;		// Triggered when the door becomes blocked while opening.
	[[= ks::reflect::Key{ .name = "OnUnblockedClosing" } ]] COutputEvent m_OnUnblockedClosing;		// Triggered when the door becomes unblocked while closing.
	[[= ks::reflect::Key{ .name = "OnUnblockedOpening" } ]] COutputEvent m_OnUnblockedOpening;		// Triggered when the door becomes unblocked while opening.
	[[= ks::reflect::Key{ .name = "OnFullyClosed" } ]] COutputEvent m_OnFullyClosed;			// Triggered when the door reaches the fully closed position.
	[[= ks::reflect::Key{ .name = "OnFullyOpen" } ]] COutputEvent m_OnFullyOpen;				// Triggered when the door reaches the fully open position.
	[[= ks::reflect::Key{ .name = "OnClose" } ]] COutputEvent m_OnClose;					// Triggered when the door is told to close.
	[[= ks::reflect::Key{ .name = "OnOpen" } ]] COutputEvent m_OnOpen;					// Triggered when the door is told to open.
	[[= ks::reflect::Key{ .name = "OnLockedUse" } ]] COutputEvent m_OnLockedUse;				// Triggered when the user tries to open a locked door.
};

// ==========================================================================================
// brush entities (former :brush)
// ==========================================================================================

// declarations / purview macros repeated from their home partition

// Purpose: For the slow removing of the CBaseToggle entity
//			only old entities that need it for backwards-compatibility should
//			include this file


class CBaseToggle : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CBaseToggle > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	~CBaseToggle();
private:
	[[= ks::reflect::NetTable{ .name = "DT_BaseToggle" } ]]
	[[= ks::reflect::From<"m_vecFinalDest", ks::reflect::Net{ .bits = 32, .flags = SPROP_NOSCALE, .enc = ks::reflect::WireEnc::Vector }>{} ]]
	[[= ks::reflect::From<"m_movementType", ks::reflect::Net{ .bits = -1 }>{} ]]
	[[= ks::reflect::From<"m_flMoveTargetTime", ks::reflect::Net{ .bits = 32 }>{} ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CBaseToggle, CBaseEntity );
	DECLARE_SERVERCLASS();

public:
	CBaseToggle();

	using BaseClass::KeyValue_Impl;
	bool		KeyValue_Impl( const char *szKeyName, const char *szValue );
	bool		KeyValue_Impl( const char *szKeyName, float flValue ) { return BaseClass::KeyValue_Impl( szKeyName, flValue ); };

	TOGGLE_STATE		m_toggle_state;
	float				m_flMoveDistance;// how far a door should slide or rotate
	float				m_flWait;
	float				m_flLip;

	Vector				m_vecPosition1;
	Vector				m_vecPosition2;

	QAngle				m_vecMoveAng;
	QAngle				m_vecAngle1;
	QAngle				m_vecAngle2;

	float				m_flHeight;
	EHANDLE				m_hActivator;
	ks::net::vec< Vector > m_vecFinalDest{ this };
	QAngle				m_vecFinalAngle;

	ks::net::var< int > m_movementType{ this };

	ks::net::var< float > m_flMoveTargetTime{ this }; //absolute time, not local time

	DECLARE_DATADESC();

	float	GetDelay_Impl( void ) { return m_flWait; }

	// common member functions
	void LinearMove( const Vector &vecDest, float flSpeed );
	void LinearMoveDone( void );
	void AngularMove( const QAngle &vecDestAngle, float flSpeed );
	void AngularMoveDone( void );
	bool IsLockedByMaster_Impl( void );
	void MoveDone_Impl( void );

	void GetGroundVelocityToApply_Impl( Vector &vecGroundVel );

	static float AxisValue( int flags, const QAngle &angles );
	void AxisDir( void );
	static float AxisDelta( int flags, const QAngle &angle1, const QAngle &angle2 );

	string_t m_sMaster;		// If this button has a master switch, this is the targetname.
							// A master switch must be of the multisource type. If all
							// of the switches in the multisource have been triggered, then
							// the button will be allowed to operate. Otherwise, it will be
							// deactivated.
};

class CBaseDoor : public CBaseToggle
{
	[[no_unique_address]] ks::kind_stamp< CBaseDoor > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	CBaseDoor();
	~CBaseDoor();
private:
	[[= ks::reflect::NetTable{ .name = "DT_BaseDoor" } ]]
	[[= ks::reflect::KeyFrom<"m_ls.sLockedSound", ks::reflect::Key{ .name = "locked_sound", .as = FIELD_SOUNDNAME } >{} ]]
	[[= ks::reflect::KeyFrom<"m_ls.sUnlockedSound", ks::reflect::Key{ .name = "unlocked_sound", .as = FIELD_SOUNDNAME } >{} ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CBaseDoor, CBaseToggle );

	DECLARE_SERVERCLASS();

	void Spawn_Impl( void );
	void Precache_Impl( void );
	bool CreateVPhysics_Impl();
	using BaseClass::KeyValue_Impl;
	bool KeyValue_Impl( const char *szKeyName, const char *szValue );
	void Use_Impl( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );

	void StartBlocked_Impl( CBaseEntity *pOther );
	void Blocked_Impl( CBaseEntity *pOther );
	void EndBlocked_Impl( void );

	void Activate_Impl( void );

	int	ObjectCaps_Impl( void );

	DECLARE_DATADESC();

	// This is ONLY used by the node graph to test movement through a door
	[[= ks::reflect::Input{ .name = "SetToggleState", .type = FIELD_FLOAT } ]] void InputSetToggleState( inputdata_t &inputdata );
	void SetToggleState( int state );
	void SetToggleState_Impl( int state );

	bool IsRotatingDoor();
	bool IsRotatingDoor_Impl() { return false; }
	bool ShouldSavePhysics_Impl();
	// used to selectivly override defaults
	void DoorTouch( CBaseEntity *pOther );

	// local functions
	int DoorActivate( );
	void DoorGoUp( void );
	void DoorGoDown( void );
	void DoorHitTop( void );
	void DoorHitBottom( void );
	void UpdateAreaPortals( bool isOpen );
	void Unlock( void );
	void Lock( void );
	int GetDoorMovementGroup( CBaseDoor *pDoorList[], int listMax );

	// Input handlers
	[[= ks::reflect::Input{ .name = "Close", .type = FIELD_VOID } ]] void InputClose( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Lock", .type = FIELD_VOID } ]] void InputLock( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Open", .type = FIELD_VOID } ]] void InputOpen( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Toggle", .type = FIELD_VOID } ]] void InputToggle( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Unlock", .type = FIELD_VOID } ]] void InputUnlock( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetSpeed", .type = FIELD_FLOAT } ]] void InputSetSpeed( inputdata_t &inputdata );

	[[= ks::reflect::Key{ .name = "movedir" } ]] Vector m_vecMoveDir;		// The direction of motion for linear moving doors.

	locksound_t m_ls;			// door lock sounds

	byte	m_bLockedSentence;
	byte	m_bUnlockedSentence;

	[[= ks::reflect::Key{ .name = "forceclosed" } ]] bool	m_bForceClosed;			// If set, always close, even if we're blocked.
	bool	m_bDoorGroup;
	bool	m_bLocked;				// Whether the door is locked
	[[= ks::reflect::Key{ .name = "ignoredebris" } ]] bool	m_bIgnoreDebris;

	[[= ks::reflect::Key{ .name = "spawnpos" } ]] FuncDoorSpawnPos_t m_eSpawnPosition;

	[[= ks::reflect::Key{ .name = "dmg" } ]] float	m_flBlockDamage;		// Damage inflicted when blocked.
	[[= ks::reflect::As{ FIELD_SOUNDNAME } ]] [[= ks::reflect::Key{ .name = "noise1" } ]] string_t	m_NoiseMoving;		//Start/Looping sound
	[[= ks::reflect::As{ FIELD_SOUNDNAME } ]] [[= ks::reflect::Key{ .name = "noise2" } ]] string_t	m_NoiseArrived;		//End sound
	[[= ks::reflect::As{ FIELD_SOUNDNAME } ]] [[= ks::reflect::Key{ .name = "startclosesound" } ]] string_t	m_NoiseMovingClosed;		//Start/Looping sound
	[[= ks::reflect::As{ FIELD_SOUNDNAME } ]] [[= ks::reflect::Key{ .name = "closesound" } ]] string_t	m_NoiseArrivedClosed;		//End sound
	[[= ks::reflect::Key{ .name = "chainstodoor" } ]] string_t	m_ChainTarget;		///< Entity name to pass Touch and Use events to

	[[= ks::reflect::Net{ .bits = 8, .low = 0.0f, .high = 8.0f, .flags = SPROP_ROUNDUP } ]] [[= ks::reflect::Key{ .name = "WaveHeight" } ]] ks::net::var< float > m_flWaveHeight{ this };

	// Outputs
	[[= ks::reflect::Key{ .name = "OnBlockedClosing" } ]] COutputEvent m_OnBlockedClosing;		// Triggered when the door becomes blocked while closing.
	[[= ks::reflect::Key{ .name = "OnBlockedOpening" } ]] COutputEvent m_OnBlockedOpening;		// Triggered when the door becomes blocked while opening.
	[[= ks::reflect::Key{ .name = "OnUnblockedClosing" } ]] COutputEvent m_OnUnblockedClosing;		// Triggered when the door becomes unblocked while closing.
	[[= ks::reflect::Key{ .name = "OnUnblockedOpening" } ]] COutputEvent m_OnUnblockedOpening;		// Triggered when the door becomes unblocked while opening.
	[[= ks::reflect::Key{ .name = "OnFullyClosed" } ]] COutputEvent m_OnFullyClosed;			// Triggered when the door reaches the fully closed position.
	[[= ks::reflect::Key{ .name = "OnFullyOpen" } ]] COutputEvent m_OnFullyOpen;				// Triggered when the door reaches the fully open position.
	[[= ks::reflect::Key{ .name = "OnClose" } ]] COutputEvent m_OnClose;					// Triggered when the door is told to close.
	[[= ks::reflect::Key{ .name = "OnOpen" } ]] COutputEvent m_OnOpen;					// Triggered when the door is told to open.
	[[= ks::reflect::Key{ .name = "OnLockedUse" } ]] COutputEvent m_OnLockedUse;				// Triggered when the user tries to open a locked door.

	void			StartMovingSound( void );
	void StopMovingSound( void );
	void			MovingSoundThink( void );

	bool		ShouldLoopMoveSound( void ) { return m_bLoopMoveSound; }
	[[= ks::reflect::Key{ .name = "loopmovesound" } ]] bool		m_bLoopMoveSound;			// Move sound loops until stopped

private:
	void ChainUse( void );	///< Chains +use on through to m_ChainTarget
	void ChainTouch( CBaseEntity *pOther );	///< Chains touch on through to m_ChainTarget
	void SetChaining( bool chaining )	{ m_isChaining = chaining; }	///< Latch to prevent recursion
	bool m_isChaining;

	void CloseAreaPortalsThink( void );	///< Delays turning off area portals when closing doors to prevent visual artifacts
};

// ==========================================================================================
// triggers (former :triggers)
// ==========================================================================================


// declarations / purview macros repeated from their home partition

class CWorld : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CWorld > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_WORLD" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CWorld, CBaseEntity );

	CWorld();
	~CWorld();

	DECLARE_SERVERCLASS();

	int RequiredEdictIndex_Impl( void ) { return 0; }   // the world always needs to be in slot 0

	static void RegisterSharedActivities( void );
	static void RegisterSharedEvents( void );
	void Spawn_Impl( void );
	void Precache_Impl( void );
	void UpdateOnRemove_Impl( void );
	using BaseClass::KeyValue_Impl;
	bool KeyValue_Impl( const char *szKeyName, const char *szValue );
	void DecalTrace_Impl( trace_t *pTrace, char const *decalName );
	void VPhysicsCollision_Impl( int index, gamevcollisionevent_t *pEvent ) {}
	void VPhysicsFriction_Impl( IPhysicsObject *pObject, float energy, int surfaceProps, int surfacePropsHit ) {}

	inline void GetWorldBounds( Vector &vecMins, Vector &vecMaxs )
	{
		VectorCopy( m_WorldMins, vecMins );
		VectorCopy( m_WorldMaxs, vecMaxs );
	}

	inline float GetWaveHeight() const
	{
		return (float)m_flWaveHeight;
	}

	bool GetDisplayTitle() const;
	bool GetStartDark() const;

	void SetDisplayTitle( bool display );
	void SetStartDark( bool startdark );

	int GetTimeOfDay() const;
	void SetTimeOfDay( int iTimeOfDay );

	bool IsColdWorld( void );

	int GetTimeOfDay()	{ return m_iTimeOfDay; }

private:
	DECLARE_DATADESC();

	[[= ks::reflect::Key{ .name = "chaptertitle" } ]] string_t m_iszChapterTitle;

	[[= ks::reflect::Net{ .bits = 8, .low = 0.0f, .high = 8.0f, .flags = SPROP_ROUNDUP } ]] ks::net::var< float > m_flWaveHeight{ this };
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_WorldMins{ this };
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_WorldMaxs{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Key{ .name = "maxoccludeearea" } ]] ks::net::var< float > m_flMaxOccludeeArea{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Key{ .name = "minoccluderarea" } ]] ks::net::var< float > m_flMinOccluderArea{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Key{ .name = "minpropscreenwidth" } ]] ks::net::var< float > m_flMinPropScreenSpaceWidth{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Key{ .name = "maxpropscreenwidth" } ]] ks::net::var< float > m_flMaxPropScreenSpaceWidth{ this };
	[[= ks::reflect::Net{} ]] [[= ks::reflect::Key{ .name = "detailmaterial" } ]] ks::net::var< string_t > m_iszDetailSpriteMaterial{ this };

	// start flags
	[[= ks::reflect::Net{ .bits = 1, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Key{ .name = "startdark" } ]] ks::net::var< bool > m_bStartDark{ this };
	[[= ks::reflect::Net{ .bits = 1, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Key{ .name = "coldworld" } ]] ks::net::var< bool > m_bColdWorld{ this };
	ks::net::var< int > m_iTimeOfDay{ this };
	[[= ks::reflect::Key{ .name = "gametitle" } ]] bool m_bDisplayTitle;

};

// Purpose: Filters are outboard entities that hold a set of rules that other
//			entities can use to determine behaviors.
//			For example, triggers can use an activator filter to determine who
//			activates them. NPCs and breakables can use a damage filter to
//			determine what can damage them.
//			Current filter criteria are:
//				Activator name
//				Activator class
//				Activator team
//				Damage type (for damage filters only)
//			More than one filter can be combined to create a more complex boolean
//			expression by using filter_multi.

// ###################################################################
//	> BaseFilter
// ###################################################################
class CBaseFilter : public CLogicalEntity
{
	[[no_unique_address]] ks::kind_stamp< CBaseFilter > m_kindStamp{ this };
	DECLARE_CLASS( CBaseFilter, CLogicalEntity );

public:

	DECLARE_DATADESC();

	bool PassesFilter( CBaseEntity *pCaller, CBaseEntity *pEntity );
	bool PassesDamageFilter_Impl( const CTakeDamageInfo &info );

	[[= ks::reflect::Key{ .name = "Negated" } ]] bool m_bNegated;

	// Inputs
	[[= ks::reflect::Input{ .name = "TestActivator", .type = FIELD_INPUT } ]] void InputTestActivator( inputdata_t &inputdata );

	// Outputs
	[[= ks::reflect::Key{ .name = "OnPass" } ]] COutputEvent	m_OnPass;		// Fired when filter is passed
	[[= ks::reflect::Key{ .name = "OnFail" } ]] COutputEvent	m_OnFail;		// Fired when filter is failed

protected:

	public:
	bool PassesFilterImpl( CBaseEntity *pCaller, CBaseEntity *pEntity );
	bool PassesFilterImpl_Impl( CBaseEntity *pCaller, CBaseEntity *pEntity );
protected:
	public:
	bool PassesDamageFilterImpl(const CTakeDamageInfo &info);
	bool PassesDamageFilterImpl_Impl(const CTakeDamageInfo &info);
protected:
};




// DVS TODO: get rid of CBaseToggle
//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
class CBaseTrigger : public CBaseToggle
{
	[[no_unique_address]] ks::kind_stamp< CBaseTrigger > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_BaseTrigger" } ]]
	[[= ks::reflect::From<"m_spawnflags", ks::reflect::Net{ .bits = -1, .flags = SPROP_NOSCALE }>{} ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CBaseTrigger, CBaseToggle );
	DECLARE_SERVERCLASS();
public:
	// Defined in triggers.cpp: an implicit destructor here makes GCC 17 write the member
	// instantiations into this partition's BMI in a form its lazy reader rejects ("Bad file data").
	~CBaseTrigger();
	CBaseTrigger();

	void Activate_Impl( void );
	void PostClientActive_Impl( void );
	void InitTrigger( void );

	void Enable( void );
	void Enable_Impl( void );
	void Disable( void );
	void Disable_Impl( void );

	void Spawn_Impl( void );
	void UpdateOnRemove_Impl( void );
	void TouchTest(  void );

	// Input handlers
	[[= ks::reflect::Input{ .name = "Enable", .type = FIELD_VOID } ]] void InputEnable( inputdata_t &inputdata );
	void InputEnable_Impl( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Disable", .type = FIELD_VOID } ]] void InputDisable( inputdata_t &inputdata );
	void InputDisable_Impl( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Toggle", .type = FIELD_VOID } ]] void InputToggle( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "TouchTest", .type = FIELD_VOID } ]] void InputTouchTest( inputdata_t &inputdata );

	[[= ks::reflect::Input{ .name = "StartTouch", .type = FIELD_VOID } ]] void InputStartTouch( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "EndTouch", .type = FIELD_VOID } ]] void InputEndTouch( inputdata_t &inputdata );

	bool UsesFilter( void ) { return ( m_hFilter.Get() != nullptr ); }
	bool PassesTriggerFilters(CBaseEntity *pOther);
	bool PassesTriggerFilters_Impl(CBaseEntity *pOther);
	void StartTouch_Impl(CBaseEntity *pOther);
	void EndTouch_Impl(CBaseEntity *pOther);

	void OnStartTouchAll(CBaseEntity *pOther);
	void OnEndTouchAll(CBaseEntity *pOther);
	void OnEndTouchAll_Impl(CBaseEntity *pOther);

	bool IsTouching( CBaseEntity *pOther );

	CBaseEntity *GetTouchedEntityOfType( const char *sClassName );

	int	 DrawDebugTextOverlays_Impl(void);

	// by default, triggers don't deal with TraceAttack
	void TraceAttack(CBaseEntity *pAttacker, float flDamage, const Vector &vecDir, trace_t *ptr, int bitsDamageType) {}

	[[= ks::reflect::Key{ .name = "StartDisabled" } ]] ks::net::var< bool, ks::net::for_derived > m_bDisabled{ this };
	[[= ks::reflect::Key{ .name = "filtername" } ]] string_t	m_iFilterName;
	CHandle<class CBaseFilter>	m_hFilter;

	const std::vector< EHANDLE > *GetTouchingEntities( void ) const
	{
		return &m_hTouchingEntities;
	}

protected:

	// Outputs
	[[= ks::reflect::Key{ .name = "OnStartTouch" } ]] COutputEvent m_OnStartTouch;
	[[= ks::reflect::Key{ .name = "OnStartTouchAll" } ]] COutputEvent m_OnStartTouchAll;
	[[= ks::reflect::Key{ .name = "OnEndTouch" } ]] COutputEvent m_OnEndTouch;
	[[= ks::reflect::Key{ .name = "OnEndTouchAll" } ]] COutputEvent m_OnEndTouchAll;
	[[= ks::reflect::Key{ .name = "OnTouching" } ]] COutputEvent m_OnTouching;
	[[= ks::reflect::Key{ .name = "OnNotTouching" } ]] COutputEvent m_OnNotTouching;

	// Entities currently being touched by this trigger
	std::vector< EHANDLE >	m_hTouchingEntities;

	DECLARE_DATADESC();

	// True if trigger participates in client side prediction
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bClientSidePredicted{ this };
};

// ==========================================================================================
// environment (former :env)
// ==========================================================================================

// declarations / purview macros repeated from their home partition

class CColorCorrection : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CColorCorrection > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	~CColorCorrection();
private:
	[[= ks::reflect::NetTable{ .name = "DT_ColorCorrection", .base = false } ]]
	[[= ks::reflect::From<"m_vecOrigin", ks::reflect::Net{ .bits = -1, .low = 0.0f, .high = kHighDefault, .flags = SPROP_NOSCALE, .enc = ks::reflect::WireEnc::Vector }, SendProxy_Origin>{} ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CColorCorrection, CBaseEntity );
public:
	DECLARE_SERVERCLASS();
	DECLARE_DATADESC();

	CColorCorrection();

	void Spawn_Impl( void );
	int  UpdateTransmitState_Impl();
	void Activate_Impl( void );

	int	ObjectCaps_Impl( void ) { return BaseClass::ObjectCaps_Impl() & ~FCAP_ACROSS_TRANSITION; }

	bool IsMaster( void ) const { return HasSpawnFlags( SF_COLORCORRECTION_MASTER ); }

	bool IsClientSide( void ) const { return HasSpawnFlags( SF_COLORCORRECTION_CLIENTSIDE ); }

	bool IsExclusive( void ) const { return m_bExclusive; }

	// Inputs
	[[= ks::reflect::Input{ .name = "Enable", .type = FIELD_VOID } ]] void	InputEnable( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Disable", .type = FIELD_VOID } ]] void	InputDisable( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetFadeInDuration", .type = FIELD_FLOAT } ]] void	InputSetFadeInDuration ( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetFadeOutDuration", .type = FIELD_FLOAT } ]] void	InputSetFadeOutDuration ( inputdata_t &inputdata );

private:
	void	FadeIn ( void );
	void	FadeOut ( void );

	void FadeInThink( void );	// Fades lookup weight from Cur->MaxWeight
	void FadeOutThink( void );	// Fades lookup weight from CurWeight->0.0

	[[= ks::reflect::Net{ .bits = 32 } ]] [[= ks::reflect::Key{ .name = "fadeInDuration" } ]] ks::net::var< float > m_flFadeInDuration{ this };	// Duration for a full 0->MaxWeight transition
	[[= ks::reflect::Net{ .bits = 32 } ]] [[= ks::reflect::Key{ .name = "fadeOutDuration" } ]] ks::net::var< float > m_flFadeOutDuration{ this };	// Duration for a full Max->0 transition
	float	m_flStartFadeInWeight;
	float	m_flStartFadeOutWeight;
	float	m_flTimeStartFadeIn;
	float	m_flTimeStartFadeOut;

	[[= ks::reflect::Net{ .bits = 32 } ]] [[= ks::reflect::Key{ .name = "maxweight" } ]] ks::net::var< float > m_flMaxWeight{ this };

	[[= ks::reflect::Key{ .name = "StartDisabled" } ]] bool	m_bStartDisabled;
	[[= ks::reflect::Net{} ]] [[= ks::reflect::Key{ .name = "enabled" } ]] ks::net::var< bool > m_bEnabled{ this };
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bMaster{ this };
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bClientSide{ this };
	[[= ks::reflect::Net{} ]] [[= ks::reflect::Key{ .name = "exclusive" } ]] ks::net::var< bool > m_bExclusive{ this };

	[[= ks::reflect::Net{ .bits = 32 } ]] [[= ks::reflect::Key{ .name = "minfalloff" } ]] ks::net::var< float > m_MinFalloff{ this };
	[[= ks::reflect::Net{ .bits = 32 } ]] [[= ks::reflect::Key{ .name = "maxfalloff" } ]] ks::net::var< float > m_MaxFalloff{ this };
	[[= ks::reflect::Net{ .bits = 32 } ]] ks::net::var< float > m_flCurWeight{ this };
	[[= ks::reflect::Net{} ]] ks::net::string< MAX_PATH > m_netlookupFilename{ this };

	[[= ks::reflect::Key{ .name = "filename" } ]] string_t	m_lookupFilename;
};

//=============================================================================
//
// Class Fog Controller:
// Compares a set of integer inputs to the one main input
// Outputs true if they are all equivalant, false otherwise
//
class CFogController : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CFogController > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_FogController", .base = false } ]]
	[[= ks::reflect::From<"m_fog.enable", ks::reflect::Net{ .bits = 1,  .flags = SPROP_UNSIGNED }>{} ]]
	[[= ks::reflect::From<"m_fog.blend", ks::reflect::Net{ .bits = 1,  .flags = SPROP_UNSIGNED }>{} ]]
	[[= ks::reflect::From<"m_fog.dirPrimary", ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD }>{} ]]
	[[= ks::reflect::From<"m_fog.colorPrimary", ks::reflect::Net{ .bits = 32, .flags = SPROP_UNSIGNED }, SendProxy_Color32ToInt32>{} ]]
	[[= ks::reflect::From<"m_fog.colorSecondary", ks::reflect::Net{ .bits = 32, .flags = SPROP_UNSIGNED }, SendProxy_Color32ToInt32>{} ]]
	[[= ks::reflect::From<"m_fog.start", ks::reflect::Net{ .bits = 0,  .flags = SPROP_NOSCALE }>{} ]]
	[[= ks::reflect::From<"m_fog.end", ks::reflect::Net{ .bits = 0,  .flags = SPROP_NOSCALE }>{} ]]
	[[= ks::reflect::From<"m_fog.maxdensity", ks::reflect::Net{ .bits = 0,  .flags = SPROP_NOSCALE }>{} ]]
	[[= ks::reflect::From<"m_fog.farz", ks::reflect::Net{ .bits = 0,  .flags = SPROP_NOSCALE }>{} ]]
	[[= ks::reflect::From<"m_fog.colorPrimaryLerpTo", ks::reflect::Net{ .bits = 32, .flags = SPROP_UNSIGNED }, SendProxy_Color32ToInt32>{} ]]
	[[= ks::reflect::From<"m_fog.colorSecondaryLerpTo", ks::reflect::Net{ .bits = 32, .flags = SPROP_UNSIGNED }, SendProxy_Color32ToInt32>{} ]]
	[[= ks::reflect::From<"m_fog.startLerpTo", ks::reflect::Net{ .bits = 0,  .flags = SPROP_NOSCALE }>{} ]]
	[[= ks::reflect::From<"m_fog.endLerpTo", ks::reflect::Net{ .bits = 0,  .flags = SPROP_NOSCALE }>{} ]]
	[[= ks::reflect::From<"m_fog.maxdensityLerpTo", ks::reflect::Net{ .bits = 0,  .flags = SPROP_NOSCALE }>{} ]]
	[[= ks::reflect::From<"m_fog.lerptime", ks::reflect::Net{ .bits = 0,  .flags = SPROP_NOSCALE }>{} ]]
	[[= ks::reflect::From<"m_fog.duration", ks::reflect::Net{ .bits = 0,  .flags = SPROP_NOSCALE }>{} ]]
	[[= ks::reflect::From<"m_fog.HDRColorScale", ks::reflect::Net{ .bits = 0,  .flags = SPROP_NOSCALE }>{} ]]
	[[= ks::reflect::From<"m_fog.ZoomFogScale", ks::reflect::Net{ .bits = 0,  .flags = SPROP_NOSCALE }>{} ]]
	[[= ks::reflect::KeyFrom<"m_fog.colorPrimary", ks::reflect::Key{ .name = "fogcolor" } >{} ]]
	[[= ks::reflect::KeyFrom<"m_fog.colorSecondary", ks::reflect::Key{ .name = "fogcolor2" } >{} ]]
	[[= ks::reflect::KeyFrom<"m_fog.dirPrimary", ks::reflect::Key{ .name = "fogdir" } >{} ]]
	[[= ks::reflect::KeyFrom<"m_fog.enable", ks::reflect::Key{ .name = "fogenable" } >{} ]]
	[[= ks::reflect::KeyFrom<"m_fog.blend", ks::reflect::Key{ .name = "fogblend" } >{} ]]
	[[= ks::reflect::KeyFrom<"m_fog.start", ks::reflect::Key{ .name = "fogstart" } >{} ]]
	[[= ks::reflect::KeyFrom<"m_fog.end", ks::reflect::Key{ .name = "fogend" } >{} ]]
	[[= ks::reflect::KeyFrom<"m_fog.maxdensity", ks::reflect::Key{ .name = "fogmaxdensity" } >{} ]]
	[[= ks::reflect::KeyFrom<"m_fog.farz", ks::reflect::Key{ .name = "farz" } >{} ]]
	[[= ks::reflect::KeyFrom<"m_fog.duration", ks::reflect::Key{ .name = "foglerptime" } >{} ]]
	[[= ks::reflect::KeyFrom<"m_fog.HDRColorScale", ks::reflect::Key{ .name = "HDRColorScale" } >{} ]]
	[[= ks::reflect::KeyFrom<"m_fog.ZoomFogScale", ks::reflect::Key{ .name = "ZoomFogScale" } >{} ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_SERVERCLASS();
	DECLARE_DATADESC();
	DECLARE_CLASS( CFogController, CBaseEntity );

	CFogController();
	~CFogController();

	// Parse data from a map file
	void Activate_Impl();
	int UpdateTransmitState_Impl();

	// Input handlers
	[[= ks::reflect::Input{ .name = "SetStartDist", .type = FIELD_FLOAT } ]] void InputSetStartDist(inputdata_t &data);
	[[= ks::reflect::Input{ .name = "SetEndDist", .type = FIELD_FLOAT } ]] void InputSetEndDist(inputdata_t &data);
	[[= ks::reflect::Input{ .name = "TurnOn", .type = FIELD_VOID } ]] void InputTurnOn(inputdata_t &data);
	[[= ks::reflect::Input{ .name = "TurnOff", .type = FIELD_VOID } ]] void InputTurnOff(inputdata_t &data);
	[[= ks::reflect::Input{ .name = "SetColor", .type = FIELD_COLOR32 } ]] void InputSetColor(inputdata_t &data);
	[[= ks::reflect::Input{ .name = "SetColorSecondary", .type = FIELD_COLOR32 } ]] void InputSetColorSecondary(inputdata_t &data);
	[[= ks::reflect::Input{ .name = "SetFarZ", .type = FIELD_INTEGER } ]] void InputSetFarZ( inputdata_t &data );
	[[= ks::reflect::Input{ .name = "SetAngles", .type = FIELD_STRING } ]] void InputSetAngles( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetMaxDensity", .type = FIELD_FLOAT } ]] void InputSetMaxDensity( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetZoomFogScale", .type = FIELD_STRING } ]] void InputSetZoomFogScale( inputdata_t &inputdata );

	[[= ks::reflect::Input{ .name = "SetColorLerpTo", .type = FIELD_COLOR32 } ]] void InputSetColorLerpTo(inputdata_t &data);
	[[= ks::reflect::Input{ .name = "SetColorSecondaryLerpTo", .type = FIELD_COLOR32 } ]] void InputSetColorSecondaryLerpTo(inputdata_t &data);
	[[= ks::reflect::Input{ .name = "SetStartDistLerpTo", .type = FIELD_FLOAT } ]] void InputSetStartDistLerpTo(inputdata_t &data);
	[[= ks::reflect::Input{ .name = "SetEndDistLerpTo", .type = FIELD_FLOAT } ]] void InputSetEndDistLerpTo(inputdata_t &data);
	[[= ks::reflect::Input{ .name = "SetMaxDensityLerpTo", .type = FIELD_FLOAT } ]] void InputSetMaxDensityLerpTo(inputdata_t &data);

	[[= ks::reflect::Input{ .name = "StartFogTransition", .type = FIELD_VOID } ]] void InputStartFogTransition(inputdata_t &data);

	int DrawDebugTextOverlays_Impl(void);

	void SetLerpValues( void );
	void Spawn_Impl( void );

	bool IsMaster( void )					{ return HasSpawnFlags( SF_FOG_MASTER ); }

public:

	ks::net::embedded< fogparams_t > m_fog{ this };
	[[= ks::reflect::Key{ .name = "use_angles" } ]] bool					m_bUseAngles;
	int						m_iChangedVariables;
};




//=============================================================================
//
// Class Postprocess Controller:
//
class CPostProcessController : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CPostProcessController > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_PostProcessController" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_SERVERCLASS();
	DECLARE_DATADESC();
	DECLARE_CLASS( CPostProcessController, CBaseEntity );

	CPostProcessController();
	~CPostProcessController();

	// Parse data from a map file
	void Activate_Impl();
	int UpdateTransmitState_Impl();

	// Input handlers
	[[= ks::reflect::Input{ .name = "SetFadeTime", .type = FIELD_FLOAT } ]] void InputSetFadeTime(inputdata_t &data);
	[[= ks::reflect::Input{ .name = "SetLocalContrastStrength", .type = FIELD_FLOAT } ]] void InputSetLocalContrastStrength(inputdata_t &data);
	[[= ks::reflect::Input{ .name = "SetLocalContrastEdgeStrength", .type = FIELD_FLOAT } ]] void InputSetLocalContrastEdgeStrength(inputdata_t &data);
	[[= ks::reflect::Input{ .name = "SetVignetteStart", .type = FIELD_FLOAT } ]] void InputSetVignetteStart(inputdata_t &data);
	[[= ks::reflect::Input{ .name = "SetVignetteEnd", .type = FIELD_FLOAT } ]] void InputSetVignetteEnd(inputdata_t &data);
	[[= ks::reflect::Input{ .name = "SetVignetteBlurStrength", .type = FIELD_FLOAT } ]] void InputSetVignetteBlurStrength(inputdata_t &data);
	[[= ks::reflect::Input{ .name = "SetFadeToBlackStrength", .type = FIELD_FLOAT } ]] void InputSetFadeToBlackStrength(inputdata_t &data);
	[[= ks::reflect::Input{ .name = "SetDepthBlurFocalDistance", .type = FIELD_FLOAT } ]] void InputSetDepthBlurFocalDistance(inputdata_t &data);
	[[= ks::reflect::Input{ .name = "SetDepthBlurStrength", .type = FIELD_FLOAT } ]] void InputSetDepthBlurStrength(inputdata_t &data);
	[[= ks::reflect::Input{ .name = "SetScreenBlurStrength", .type = FIELD_FLOAT } ]] void InputSetScreenBlurStrength(inputdata_t &data);
	[[= ks::reflect::Input{ .name = "SetFilmGrainStrength", .type = FIELD_FLOAT } ]] void InputSetFilmGrainStrength(inputdata_t &data);

	void InputTurnOn(inputdata_t &data);
	void InputTurnOff(inputdata_t &data);

	void Spawn_Impl( void );

	bool IsMaster( void ) const { return HasSpawnFlags( SF_FOG_MASTER ); }

public:
	[[= ks::reflect::Net{ .bits = 32 } ]] [[= ks::reflect::Key{ .name = "filmgrainstrength", .index = PPPN_FILM_GRAIN_STRENGTH } ]] [[= ks::reflect::Key{ .name = "screenblurstrength", .index = PPPN_SCREEN_BLUR_STRENGTH } ]] [[= ks::reflect::Key{ .name = "depthblurstrength", .index = PPPN_DEPTH_BLUR_STRENGTH } ]] [[= ks::reflect::Key{ .name = "depthblurfocaldistance", .index = PPPN_DEPTH_BLUR_FOCAL_DISTANCE } ]] [[= ks::reflect::Key{ .name = "fadetoblackstrength", .index = PPPN_FADE_TO_BLACK_STRENGTH } ]] [[= ks::reflect::Key{ .name = "vignetteblurstrength", .index = PPPN_VIGNETTE_BLUR_STRENGTH } ]] [[= ks::reflect::Key{ .name = "vignetteend", .index = PPPN_VIGNETTE_END, .as = FIELD_TIME } ]] [[= ks::reflect::Key{ .name = "vignettestart", .index = PPPN_VIGNETTE_START, .as = FIELD_TIME } ]] [[= ks::reflect::Key{ .name = "localcontrastedgestrength", .index = PPPN_LOCAL_CONTRAST_EDGE_STRENGTH } ]] [[= ks::reflect::Key{ .name = "localcontraststrength", .index = PPPN_LOCAL_CONTRAST_STRENGTH } ]] [[= ks::reflect::Key{ .name = "fadetime", .index = PPPN_FADE_TIME } ]] ks::net::array< float, POST_PROCESS_PARAMETER_COUNT > m_flPostProcessParameters{ this };

	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bMaster{ this, false };
};

// Purpose: Resource collection entity


//=============================================================================
//
// Sky Camera Class
//
class CSkyCamera : public CLogicalEntity
{
	[[no_unique_address]] ks::kind_stamp< CSkyCamera > m_kindStamp{ this };
	[[= ks::reflect::KeyFrom<"m_skyboxData.scale", ks::reflect::Key{ .name = "scale" } >{} ]]
	[[= ks::reflect::KeyFrom<"m_skyboxData.fog.enable", ks::reflect::Key{ .name = "fogenable" } >{} ]]
	[[= ks::reflect::KeyFrom<"m_skyboxData.fog.blend", ks::reflect::Key{ .name = "fogblend" } >{} ]]
	[[= ks::reflect::KeyFrom<"m_skyboxData.fog.dirPrimary", ks::reflect::Key{ .name = "fogdir" } >{} ]]
	[[= ks::reflect::KeyFrom<"m_skyboxData.fog.colorPrimary", ks::reflect::Key{ .name = "fogcolor" } >{} ]]
	[[= ks::reflect::KeyFrom<"m_skyboxData.fog.colorSecondary", ks::reflect::Key{ .name = "fogcolor2" } >{} ]]
	[[= ks::reflect::KeyFrom<"m_skyboxData.fog.start", ks::reflect::Key{ .name = "fogstart" } >{} ]]
	[[= ks::reflect::KeyFrom<"m_skyboxData.fog.end", ks::reflect::Key{ .name = "fogend" } >{} ]]
	[[= ks::reflect::KeyFrom<"m_skyboxData.fog.maxdensity", ks::reflect::Key{ .name = "fogmaxdensity" } >{} ]]
	[[= ks::reflect::KeyFrom<"m_skyboxData.fog.HDRColorScale", ks::reflect::Key{ .name = "HDRColorScale" } >{} ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CSkyCamera, CLogicalEntity );

public:

	DECLARE_DATADESC();
	CSkyCamera();
	~CSkyCamera();
	void Spawn_Impl( void );
	void Activate_Impl();

	[[= ks::reflect::Input{ .name = "ActivateSkybox", .type = FIELD_VOID } ]] void InputActivateSkybox( inputdata_t &inputdata );

public:
	sky3dparams_t	m_skyboxData;
	[[= ks::reflect::Key{ .name = "use_angles" } ]] bool			m_bUseAngles;
	CSkyCamera		*m_pNext;
};




//--------------------------------------------------------------------------------------------------------

//--------------------------------------------------------------------------------------------------------
class CTonemapTrigger : public CBaseTrigger
{
	[[no_unique_address]] ks::kind_stamp< CTonemapTrigger > m_kindStamp{ this };
public:
	DECLARE_CLASS( CTonemapTrigger, CBaseTrigger );
	DECLARE_DATADESC();

	void Spawn_Impl( void );
	void StartTouch_Impl( CBaseEntity *other );
	void EndTouch_Impl( CBaseEntity *other );

	CBaseEntity *GetTonemapController( void ) const;

private:
	[[= ks::reflect::Key{ .name = "TonemapName" } ]] string_t m_tonemapControllerName;
	EHANDLE m_hTonemapController;
};

// ==========================================================================================
// logic entities (former :logic)
// ==========================================================================================




//-----------------------------------------------------------------------------
// Purpose: Used to relay outputs/inputs from the player to the world and vice versa
//-----------------------------------------------------------------------------
class CLogicPlayerProxy : public CLogicalEntity
{
	[[no_unique_address]] ks::kind_stamp< CLogicPlayerProxy > m_kindStamp{ this };
	DECLARE_CLASS( CLogicPlayerProxy, CLogicalEntity );
	DECLARE_DATADESC();

public:
	// FIXME: Subclass

	COutputEvent m_PlayerHasAmmo;
	COutputEvent m_PlayerHasNoAmmo;
	[[= ks::reflect::Key{ .name = "PlayerDied" } ]] COutputEvent m_PlayerDied;

	[[= ks::reflect::Key{ .name = "OnDuck" } ]] COutputEvent m_OnDuck;
	[[= ks::reflect::Key{ .name = "OnUnDuck" } ]] COutputEvent m_OnUnDuck;
	[[= ks::reflect::Key{ .name = "OnJump" } ]] COutputEvent m_OnJump;

	[[= ks::reflect::Key{ .name = "PlayerHealth" } ]] COutputInt m_RequestedPlayerHealth;

	void InputRequestPlayerHealth( inputdata_t &inputdata );
	void InputSetPlayerHealth( inputdata_t &inputdata );
	void InputRequestAmmoState( inputdata_t &inputdata );
	void InputEnableCappedPhysicsDamage( inputdata_t &inputdata );
	void InputDisableCappedPhysicsDamage( inputdata_t &inputdata );

	void Activate_Impl( void );

	bool PassesDamageFilter_Impl( const CTakeDamageInfo &info );

	EHANDLE m_hPlayer;
};

class CRuleEntity : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CRuleEntity > m_kindStamp{ this };
	public:
	DECLARE_CLASS( CRuleEntity, CBaseEntity );

	void	Spawn_Impl( void );

	DECLARE_DATADESC();

	void	SetMaster( string_t iszMaster ) { m_iszMaster = iszMaster; }

	protected:
	bool	CanFireForActivator( CBaseEntity *pActivator );

	private:
	[[= ks::reflect::Key{ .name = "master" } ]] string_t	m_iszMaster;
};

//
// CRulePointEntity -- base class for all rule "point" entities (not brushes)
//
class CRulePointEntity : public CRuleEntity
{
	[[no_unique_address]] ks::kind_stamp< CRulePointEntity > m_kindStamp{ this };
	public:
	DECLARE_DATADESC();
	DECLARE_CLASS( CRulePointEntity, CRuleEntity );

	int		m_Score;
	void		Spawn_Impl( void );
};

class CGameCoopMissionManager : public CRulePointEntity
{
	[[no_unique_address]] ks::kind_stamp< CGameCoopMissionManager > m_kindStamp{ this };
	public:
	DECLARE_CLASS( CGameCoopMissionManager, CRulePointEntity );
	ScriptClassDesc_t *GetScriptDesc_Impl();
	DECLARE_DATADESC();

	void	Spawn_Impl( void );
	using BaseClass::KeyValue_Impl;
	bool	KeyValue_Impl( const char *szKeyName, const char *szValue );

	int		GetWaveNumber( void );
	void	SetWaveCompleted( void );
	void	SetRoundReset( void );
	void	SetSpawnsReset( void ); // used for spawns
	void	SetRoundLostKilled( void );
	void	SetRoundLostTime( void );
	void	SetMissionCompleted( void );

	//void InputGetWaveNumber( inputdata_t &inputdata );

	private:
	[[= ks::reflect::Key{ .name = "OnWaveCompleted" } ]] COutputEvent	m_OnWaveCompleted;
	[[= ks::reflect::Key{ .name = "OnRoundReset" } ]] COutputEvent	m_OnRoundReset;
	[[= ks::reflect::Key{ .name = "OnSpawnsReset" } ]] COutputEvent	m_OnSpawnsReset;
	[[= ks::reflect::Key{ .name = "OnRoundLostKilled" } ]] COutputEvent	m_OnRoundLostKilled;
	[[= ks::reflect::Key{ .name = "OnRoundLostTime" } ]] COutputEvent	m_OnRoundLostTime;
	[[= ks::reflect::Key{ .name = "OnMissionCompleted" } ]] COutputEvent	m_OnMissionCompleted;
};

// ==========================================================================================
// players (former :player)
// ==========================================================================================

//-----------------------------------------------------------------------------
// Purpose: Player specific data ( sent only to local player, too )
//-----------------------------------------------------------------------------
class CPlayerLocalData : public CPlayerLocalMoveCore, public CEmbeddedNetworkVar
{
public:
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	~CPlayerLocalData();
private:
	[[= ks::reflect::NetTable{ .name = "DT_Local", .base = false } ]]
	[[= ks::reflect::From<"m_skybox3d.scale", ks::reflect::Net{ .bits = 12 }>{} ]]
	[[= ks::reflect::From<"m_skybox3d.origin", ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD }>{} ]]
	[[= ks::reflect::From<"m_skybox3d.area", ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED }>{} ]]
	[[= ks::reflect::From<"m_skybox3d.fog.enable", ks::reflect::Net{ .bits = 1, .flags = SPROP_UNSIGNED }>{} ]]
	[[= ks::reflect::From<"m_skybox3d.fog.blend", ks::reflect::Net{ .bits = 1, .flags = SPROP_UNSIGNED }>{} ]]
	[[= ks::reflect::From<"m_skybox3d.fog.dirPrimary", ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD }>{} ]]
	[[= ks::reflect::From<"m_skybox3d.fog.colorPrimary", ks::reflect::Net{ .bits = 32, .flags = SPROP_UNSIGNED }, SendProxy_Color32ToInt32>{} ]]
	[[= ks::reflect::From<"m_skybox3d.fog.colorSecondary", ks::reflect::Net{ .bits = 32, .flags = SPROP_UNSIGNED }, SendProxy_Color32ToInt32>{} ]]
	[[= ks::reflect::From<"m_skybox3d.fog.start", ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE }>{} ]]
	[[= ks::reflect::From<"m_skybox3d.fog.end", ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE }>{} ]]
	[[= ks::reflect::From<"m_skybox3d.fog.maxdensity", ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE }>{} ]]
	[[= ks::reflect::From<"m_skybox3d.fog.HDRColorScale", ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE }>{} ]]
	[[= ks::reflect::From<"m_audio.localSound[0]", ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD }>{} ]]
	[[= ks::reflect::From<"m_audio.localSound[1]", ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD }>{} ]]
	[[= ks::reflect::From<"m_audio.localSound[2]", ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD }>{} ]]
	[[= ks::reflect::From<"m_audio.localSound[3]", ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD }>{} ]]
	[[= ks::reflect::From<"m_audio.localSound[4]", ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD }>{} ]]
	[[= ks::reflect::From<"m_audio.localSound[5]", ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD }>{} ]]
	[[= ks::reflect::From<"m_audio.localSound[6]", ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD }>{} ]]
	[[= ks::reflect::From<"m_audio.localSound[7]", ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD }>{} ]]
	[[= ks::reflect::From<"m_audio.soundscapeIndex", ks::reflect::Net{ .bits = 17, .flags = 0 }>{} ]]
	[[= ks::reflect::From<"m_audio.localBits", ks::reflect::Net{ .bits = NUM_AUDIO_LOCAL_SOUNDS, .flags = SPROP_UNSIGNED }>{} ]]
	[[= ks::reflect::From<"m_audio.entIndex", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_nDuckTimeMsecs", ks::reflect::Net{ .bits = 10, .flags = SPROP_UNSIGNED|SPROP_CHANGES_OFTEN }>{} ]]
	[[= ks::reflect::From<"m_nDuckJumpTimeMsecs", ks::reflect::Net{ .bits = 10, .flags = SPROP_UNSIGNED }>{} ]]
	[[= ks::reflect::From<"m_nJumpTimeMsecs", ks::reflect::Net{ .bits = 10, .flags = SPROP_UNSIGNED }>{} ]]
	[[= ks::reflect::From<"m_flFallVelocity", ks::reflect::Net{ .bits = 17, .low = -4096.0f, .high = 4096.0f, .flags = SPROP_CHANGES_OFTEN }>{} ]]
	[[= ks::reflect::From<"m_flStepSize", ks::reflect::Net{ .bits = 16, .low = 0.0f, .high = 128.0f, .flags = SPROP_ROUNDUP }>{} ]]
	[[= ks::reflect::From<"m_viewPunchAngle", ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD|SPROP_CHANGES_OFTEN, .enc = ks::reflect::WireEnc::Vector }>{} ]]
	[[= ks::reflect::From<"m_aimPunchAngle", ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD|SPROP_CHANGES_OFTEN, .enc = ks::reflect::WireEnc::Vector }>{} ]]
	[[= ks::reflect::From<"m_aimPunchAngleVel", ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD|SPROP_CHANGES_OFTEN, .enc = ks::reflect::WireEnc::Vector }>{} ]]
	[[= ks::reflect::From<"m_bDucked", ks::reflect::Net{ .bits = 1, .flags = SPROP_UNSIGNED, .enc = ks::reflect::WireEnc::Int }>{} ]]
	[[= ks::reflect::From<"m_bDucking", ks::reflect::Net{ .bits = 1, .flags = SPROP_UNSIGNED, .enc = ks::reflect::WireEnc::Int }>{} ]]
	[[= ks::reflect::From<"m_flLastDuckTime", ks::reflect::Net{ .bits = -1, .flags = SPROP_NOSCALE }>{} ]]
	[[= ks::reflect::From<"m_bInDuckJump", ks::reflect::Net{ .bits = 1, .flags = SPROP_UNSIGNED, .enc = ks::reflect::WireEnc::Int }>{} ]]
	[[= ks::reflect::From<"m_bAllowAutoMovement", ks::reflect::Net{ .bits = 1, .flags = SPROP_UNSIGNED, .enc = ks::reflect::WireEnc::Int }>{} ]]
	static constexpr bool ks_class = true;

public:
	// Save/restore
	DECLARE_SIMPLE_DATADESC();
	// Prediction data copying
	DECLARE_CLASS_NOBASE( CPlayerLocalData );
	// the embedded network var's (bound by ks::net::embedded), not the move core's, which forwards here
	using CEmbeddedNetworkVar::NetworkStateChanged;

	CPlayerLocalData();

	void UpdateAreaBits( CBasePlayer *pl, unsigned char chAreaPortalBits[MAX_AREA_PORTAL_STATE_BYTES] );

public:
	[[= ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED } ]] ks::net::array< unsigned char, MAX_AREA_STATE_BYTES > m_chAreaBits{ this };					// Which areas are potentially visible to the client?
	[[= ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED } ]] ks::net::array< unsigned char, MAX_AREA_PORTAL_STATE_BYTES > m_chAreaPortalBits{ this };	// Which area portals are open?

	[[= ks::reflect::Net{ .bits = HIDEHUD_BITCOUNT, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_iHideHUD{ this };		// bitfields containing sections of the HUD to hide
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_flFOVRate{ this };		// rate at which the FOV changes (defaults to 0)

	Vector				m_vecOverViewpoint;			// Viewpoint overriding the real player's viewpoint

	// Fully ducked
	// In process of ducking
	// Last time the user pressed duck (to handle duck-spam)
	// In process of duck-jumping
	// During ducking process, amount of time before full duc
	// Jump time, time to auto unduck (since we auto crouch jump now).
	// Step sound side flip/flip
	// Velocity at time when we hit ground
	// Previous button state
	class CSkyCamera *m_pOldSkyCamera;
	// Base velocity that was passed in to server physics so
	//  client can predict conveyors correctly.  Server zeroes it, so we need to store here, too.
	// auto-decaying view angle adjustment
	// Draw view model for the player
	[[= ks::reflect::Net{ .bits = 1, .flags = SPROP_UNSIGNED, .enc = ks::reflect::WireEnc::Int } ]] ks::net::var< bool > m_bDrawViewmodel{ this };

	// Is the player wearing the HEV suit
	[[= ks::reflect::Net{ .bits = 1, .flags = SPROP_UNSIGNED, .enc = ks::reflect::WireEnc::Int } ]] ks::net::var< bool > m_bWearingSuit{ this };
	[[= ks::reflect::Net{  } ]] ks::net::var< bool > m_bPoisoned{ this };

	// Autoaim
	ks::net::var< bool > m_bAutoAimTarget{ this };

	// 3d skybox
	ks::net::embedded< sky3dparams_t > m_skybox3d{ this };
	// world fog
	ks::net::embedded< fogplayerparams_t > m_PlayerFog{ this };
	fogparams_t			m_fog;
	// audio environment
	ks::net::embedded< audioparams_t > m_audio{ this };

	ks::net::var< float > m_fTBeamEndTime{ this };
};



//--------------------------------------------------------------------------------------------------------------
class CHintMessage
{
public:
	CHintMessage( const char * hintString, std::vector< const char * > * args, float duration );
	~CHintMessage();

	float GetDuration() const { return m_duration; }
	void Send( CBasePlayer *client );

	bool IsEquivalent( const char *hintString, std::vector< const char * > * args ) const;

private:
	const char * m_hintString;					///< hintString is a pointer to a string that should never be deleted.
	std::vector< char * > m_args;				///< list of arguments.  The memory for these strings is internal to the CHintMessage.
	float m_duration;							///< time until the next message can be displayed
};

//--------------------------------------------------------------------------------------------------------------
class CHintMessageQueue
{
public:
	CHintMessageQueue( CBasePlayer *pPlayer );
	void		Reset();
	void		Update();
	bool		AddMessage( const char* message, float duration = 6.0f, std::vector< const char * > * args = nullptr );
	inline bool IsEmpty() { return m_messages.empty(); }

private:
	float		m_tmMessageEnd;
	std::vector< CHintMessage * > m_messages;
	CBasePlayer *m_pPlayer;
};

//--------------------------------------------------------------------------------------------------------------

//--------------------------------------------------------------------------------------------------------------
// Timers that manage hint messages that should be displayed after some time.
class CHintMessageTimers
{
public:
	CHintMessageTimers( void );
	CHintMessageTimers( CHintSystem *pSystem, CHintMessageQueue *pQueue );

	void		Reset();
	void		Update();

	// Add / Register timers that will be started/stopped during play
	void		AddTimer( int iHintID, float timer_duration, float message_duration = 6.0f, std::vector< const char * > * args = nullptr );
	void		RemoveTimer( int iHintID );

	// Start / Stop timers that were previously registered via AddTimer()
	void		StartTimer( int iHintID );
	void		StopTimer( int iHintID );

private:
	int			GetTimerIndex( int iHintID );

private:
	struct hintmessagetime_t
	{
		hintmessagetime_t( float flTimerDuration ) :
			timer(flTimerDuration)
		{
			iHintID = 0;
			flMessageDuration = 6.0;
		}

		~hintmessagetime_t()
		{
			for ( int i=0; i<std::ssize( args ); ++i )
			{
				delete[] args[i];
			}
			args.clear();
		}

		int						iHintID;
		CStopwatch				timer;
		float					flMessageDuration;
		std::vector< char * >	args;
	};

	std::vector< hintmessagetime_t* >  m_Timers;
	CHintMessageQueue				  *m_pQueue;
	CHintSystem						  *m_pHintSystem;
};

// Purpose: A class embedded in players to provide hints to that player



typedef bool (*HintTimerCallback)( CBasePlayer *pOnPlayer );

//-----------------------------------------------------------------------------
// Purpose: A class embedded in players to provide hints to that player
//-----------------------------------------------------------------------------
class CHintSystem
{
	DECLARE_CLASS_NOBASE( CHintSystem );

public:
	CHintSystem();
	~CHintSystem();

	//-----------------------------------------------------
	// Call this from your player constructor
	void Init( CBasePlayer *pPlayer, int iMaxHintTypes, const char **pszHintStrings );

	//-----------------------------------------------------
	// CBasePlayer calls these for you, if you fall back to its
	// versions of Spawn(), Event_Killed(), and PreThink().
	// Call this when your player respawns
	void				ResetHints( void );

	// Call this when your player dies
	void				ResetHintTimers( void );

	// Call this when in your player PreThink()
	void				Update( void );

	//-----------------------------------------------------
	// Hint addition
	// Call these to add a hint directly onscreen
	bool 				HintMessage( int hint, bool bForce = false, bool bOnlyIfClear = false );
	void 				HintMessage( const char *pMessage );

	// Call this to add a hint timer. It'll be reset for you automatically
	// everytime ResetHintTimers() is called.
	void				RegisterHintTimer( int iHintID, float flTimerDuration, bool bOnlyIfClear = false, HintTimerCallback pfnCallback = nullptr );

	// Call these to start & stop registered hint timers
	void				StartHintTimer( int iHintID );
	void				StopHintTimer( int iHintID );
	void				RemoveHintTimer( int iHintID );
	bool				TimerShouldFire( int iHintID );

	// Set whether a player should see any hints at all
	void				SetShowHints( bool bShowHints ) { m_bShowHints = bShowHints; }
	void				SetHintPlayed( int iHintID );
	bool				ShouldShowHints( void );

	// Returns true if the hint has been played already
	bool				HasPlayedHint( int iHintID );
	void				PlayedAHint( void );
	void				ClearHintHistory( void ) { std::ranges::fill( m_HintHistory, false ); }

	// Not really an optimal solution, but saves us querying the hud element,
	// which wouldn't be easy with derived versions in different mods.
	bool				HintIsCurrentlyVisible( void ) { return (gpGlobals->curtime - m_flLastHintPlayedAt < 11 ); }

private:
	void				ReAddHintTimerIfNotDisplayed( int iHintID, float flTimerDuration );

private:
	CBasePlayer			*m_pPlayer;

	float				m_flLastHintPlayedAt;
	bool				m_bShowHints;
	std::vector< bool >	m_HintHistory;
	const char			**m_pszHintMessages;
	CHintMessageQueue	*m_pHintMessageQueue;
	CHintMessageTimers	*m_pHintMessageTimers;

	struct onresethints_t
	{
		int					iHintID;
		float				flTimer;
		bool				bOnlyIfClear;
		HintTimerCallback	pfnCallback;
	};
	std::vector< onresethints_t >	m_RegisteredResetHints;
};


class CBasePlayer : public CBaseCombatCharacter, public CPlayerMoveCore
{
	[[no_unique_address]] ks::kind_stamp< CBasePlayer > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_BasePlayer" } ]]
	[[= ks::reflect::NetTable{ .name = "DT_LocalPlayerExclusive", .base = false } ]]
	[[= ks::reflect::From<"m_iHealth", ks::reflect::Net{ .bits = 16 }>{} ]]
	[[= ks::reflect::From<"m_lifeState", ks::reflect::Net{ .bits = 3, .flags = SPROP_UNSIGNED }>{} ]]
	[[= ks::reflect::From<"m_iAmmo", ks::reflect::Net{ .bits = 10, .flags = SPROP_UNSIGNED }>{} ]]
	[[= ks::reflect::From<"m_fFlags",
	ks::reflect::Net{ .bits = PLAYER_FLAG_BITS, .flags = SPROP_UNSIGNED|SPROP_CHANGES_OFTEN },
	SendProxy_CropFlagsToPlayerFlagBitsLength>{} ]]
	[[= ks::reflect::From<"m_hGroundEntity", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_PlayerFog.m_hCtrl", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::SubTable<"localdata", &DT_LocalPlayerExclusive::g_SendTable,
	SendProxy_SendLocalDataTable>{} ]]
	[[= ks::reflect::From<"m_vecViewOffset", ks::reflect::Net{ .bits = 8, .low = -32.0, .high = 32.0f, .flags = SPROP_ROUNDDOWN, .table = "DT_LocalPlayerExclusive", .index = 0 }>{} ]]
	[[= ks::reflect::From<"m_vecViewOffset", ks::reflect::Net{ .bits = 8, .low = -32.0, .high = 32.0f, .flags = SPROP_ROUNDDOWN, .table = "DT_LocalPlayerExclusive", .index = 1 }>{} ]]
	[[= ks::reflect::From<"m_vecViewOffset", ks::reflect::Net{ .bits = 10, .low = 0.0f, .high = 128.0f, .flags = SPROP_CHANGES_OFTEN, .table = "DT_LocalPlayerExclusive", .index = 2 }>{} ]]
	[[= ks::reflect::From<"m_flFriction", ks::reflect::Net{ .bits = 8, .low = 0.0f, .high = 4.0f, .flags = SPROP_ROUNDDOWN, .table = "DT_LocalPlayerExclusive" }>{} ]]
	[[= ks::reflect::From<"m_nNextThinkTick", ks::reflect::Net{ .table = "DT_LocalPlayerExclusive" }>{} ]]
	[[= ks::reflect::From<"m_vecVelocity", ks::reflect::Net{ .bits = 32, .flags = SPROP_NOSCALE, .table = "DT_LocalPlayerExclusive", .index = 0, .priority = SENDPROP_PLAYER_VELOCITY_XY_PRIORITY }>{} ]]
	[[= ks::reflect::From<"m_vecVelocity", ks::reflect::Net{ .bits = 32, .flags = SPROP_NOSCALE, .table = "DT_LocalPlayerExclusive", .index = 1, .priority = SENDPROP_PLAYER_VELOCITY_XY_PRIORITY }>{} ]]
	[[= ks::reflect::From<"m_vecVelocity", ks::reflect::Net{ .bits = 32, .flags = SPROP_NOSCALE, .table = "DT_LocalPlayerExclusive", .index = 2, .priority = SENDPROP_PLAYER_VELOCITY_Z_PRIORITY }>{} ]]
	[[= ks::reflect::From<"m_vecBaseVelocity", ks::reflect::Net{ .bits = 20, .low = -1000, .high = 1000, .flags = 0, .table = "DT_LocalPlayerExclusive" }>{} ]]
	[[= ks::reflect::From<"m_nWaterLevel", ks::reflect::Net{ .bits = 2, .flags = SPROP_UNSIGNED, .table = "DT_LocalPlayerExclusive" }>{} ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CBasePlayer, CBaseCombatCharacter );

	// Names CPlayerMoveCore shares with the entity chain mean the entity's here.
	using CBaseCombatCharacter::GetFlags;
	using CBaseCombatCharacter::AddFlag;
	using CBaseCombatCharacter::RemoveFlag;
	using CBaseCombatCharacter::GetMoveType;
	using CBaseCombatCharacter::GetMoveCollide;
	using CBaseCombatCharacter::SetMoveCollide;
	using CBaseCombatCharacter::GetBaseVelocity;
	using CBaseCombatCharacter::SetBaseVelocity;
	using CBaseCombatCharacter::GetWaterLevel;
	using CBaseCombatCharacter::SetWaterLevel;
	using CBaseCombatCharacter::GetWaterType;
	using CBaseCombatCharacter::SetWaterType;
	using CBaseCombatCharacter::GetGravity;
	using CBaseCombatCharacter::SetGravity;
	using CBaseCombatCharacter::GetAbsVelocity;
	using CBaseCombatCharacter::entindex;
	using CBaseCombatCharacter::IsServer;
	using CBaseCombatCharacter::GetGroundEntity;
	using CBaseCombatCharacter::SetGroundEntity;
	using CBaseCombatCharacter::SetMoveType;
	using CBaseCombatCharacter::GetViewOffset;
	using CBaseCombatCharacter::SetViewOffset;
	using CBaseCombatCharacter::GetHealth;
protected:
	// HACK FOR BOTS
	friend class CBotManager;
	static edict_t *s_PlayerEdict; // must be set before calling constructor
public:
	DECLARE_DATADESC();
	DECLARE_SERVERCLASS();
	// script description
	ScriptClassDesc_t *GetScriptDesc_Impl();

	CBasePlayer();
	~CBasePlayer();

	void					StartUserMessageThrottling( char const *pchMessageNames[], int nNumMessageNames );
	void					FinishUserMessageThrottling();

	bool					ShouldThrottleUserMessage( char const *pchMessageName );

	void			SetModel_Impl( const char *szModelName );
	void					SetBodyPitch( float flPitch );

	void			UpdateOnRemove_Impl( void );

	static CBasePlayer		*CreatePlayer( const char *className, edict_t *ed );	void			CreateViewModel( int viewmodelindex = 0 );
	void			CreateViewModel_Impl( int viewmodelindex = 0 );
	CBaseViewModel			*GetViewModel( int viewmodelindex = 0 );
	void					HideViewModels( void );
	void					DestroyViewModels( void );

	CPlayerState			*PlayerData( void ) { return pl.Get(); }
	const CPlayerState		*PlayerData( void ) const { return pl.Get(); }

	int						RequiredEdictIndex_Impl( void ) { return ENTINDEX(edict()); }

	void					LockPlayerInPlace( void );
	void					UnlockPlayer( void );

	void			DrawDebugGeometryOverlays_Impl(void);	void			SetupVisibility( CBaseEntity *pViewEntity, unsigned char *pvs, int pvssize );
	// Networking is about to update this entity, let it and specify it's own pvs
	void			SetupVisibility_Impl( CBaseEntity *pViewEntity, unsigned char *pvs, int pvssize );
	int				UpdateTransmitState_Impl();
	int				ShouldTransmit_Impl( const CCheckTransmitInfo *pInfo );	bool			ShouldCheckOcclusion( CBasePlayer *pOtherPlayer );
	bool			ShouldCheckOcclusion_Impl( CBasePlayer *pOtherPlayer ) { return false;  }	bool			WantsLagCompensationOnEntity( const CBaseEntity *entity, const CUserCmd *pCmd, const std::bitset<MAX_EDICTS> *pEntityTransmitBits ) const;
	// Returns true if this player wants pPlayer to be moved back in time when this player runs usercmds.
	// Saves a lot of overhead on the server if we can cull out entities that don't need to lag compensate
	// (like team members, entities out of our PVS, etc).
	bool			WantsLagCompensationOnEntity_Impl( const CBaseEntity *entity, const CUserCmd *pCmd, const std::bitset<MAX_EDICTS> *pEntityTransmitBits ) const;

	void			Spawn_Impl( void );
	void			Activate_Impl( void );
	void			SharedSpawn(); // Shared between client and server.
	void			ForceRespawn( void );	void			PostSpawnPointSelection( void );
	void			PostSpawnPointSelection_Impl( void );	void			InitialSpawn( void );
	void			InitialSpawn_Impl( void );	void			InitHUD( void );
	void			InitHUD_Impl( void ) {}	void			ShowViewPortPanel( const char * name, bool bShow = true, KeyValues *data = nullptr );
	void			ShowViewPortPanel_Impl( const char * name, bool bShow = true, KeyValues *data = nullptr );

	const char *	GetPlayerModelName( void );	void			PlayerDeathThink( void );
	void			PlayerDeathThink_Impl( void );	void			PlayerForceTeamThink( void );
	void			PlayerForceTeamThink_Impl( void );

	void Jump( void );
	void Jump_Impl( void );	void			Duck( void );

	const char				*GetTracerType_Impl( void );
	void					MakeTracer_Impl( const Vector &vecTracerSrc, const trace_t &tr, int iTracerType );
	void					DoImpactEffect_Impl( trace_t &tr, int nDamageType );

	// If a map clean up has been done after a respawn, this function will reassign the entity pointers to those map entities that were deleted.
	void					UpdateMapEntityPointers( void );

	void					AddToPlayerSimulationList( CBaseEntity *other );
	void					RemoveFromPlayerSimulationList( CBaseEntity *other );
	void					SimulatePlayerSimulatedEntities( void );
	void					ClearPlayerSimulationList( void );

	// Physics simulation (player executes it's usercmd's here)
	void			PhysicsSimulate_Impl( void );

	// Forces processing of usercmds (e.g., even if game is paused, etc.)
	void					ForceSimulation();

	unsigned int	PhysicsSolidMaskForEntity_Impl( void ) const;

	// Move us a bit to ensure we're spawning somewhere we can actually move around.
	void					EnsureValidSpawnLocation();	void			PreThink( void );
	void			PreThink_Impl( void );	void			PostThink( void );
	void			PostThink_Impl( void );
	int				TakeHealth_Impl( float flHealth, int bitsDamageType );
	void			TraceAttack_Impl( const CTakeDamageInfo &info, const Vector &vecDir, trace_t *ptr );
	bool					ShouldTakeDamageInCommentaryMode( const CTakeDamageInfo &inputInfo );
	int				OnTakeDamage_Impl( const CTakeDamageInfo &info );
	void			DamageEffect(float flDamage, int fDamageType);	void			OnSwitchWeapons( CBaseCombatWeapon* pWeapon );
	void			OnSwitchWeapons_Impl( CBaseCombatWeapon* pWeapon ){}	void			OnDamagedByExplosion( const CTakeDamageInfo &info );
	void			OnDamagedByExplosion_Impl( const CTakeDamageInfo &info );	bool			CanKickFromTeam( int kickTeam );
	bool			CanKickFromTeam_Impl( int kickTeam ) { return GetTeamNumber() == kickTeam; }

	void					PauseBonusProgress( bool bPause = true );
	void					SetBonusProgress( int iBonusProgress );
	void					SetBonusChallenge( int iBonusChallenge );

	int						GetBonusProgress() const { return m_iBonusProgress; }
	int						GetBonusChallenge() const { return m_iBonusChallenge; }

	Vector			EyePosition_Impl( );			// position of eyes
	const QAngle			&EyeAngles_Impl( );
	void					EyePositionAndVectors( Vector *pPosition, Vector *pForward, Vector *pRight, Vector *pUp );
	const QAngle	&LocalEyeAngles_Impl();		// Direction of eyes
	void					EyeVectors( Vector *pForward, Vector *pRight = nullptr, Vector *pUp = nullptr );

	// Sets the view angles
	void					SnapEyeAngles( const QAngle &viewAngles );

	QAngle			BodyAngles_Impl();
	Vector			BodyTarget_Impl( const Vector &posSrc, bool bNoisy);
	bool			ShouldFadeOnDeath( void ) { return false; }

	const impactdamagetable_t &GetPhysicsImpactDamageTable_Impl();
	int				OnTakeDamage_Alive_Impl( const CTakeDamageInfo &info );
	void			Event_Killed_Impl( const CTakeDamageInfo &info );
	// Notifier that I've killed some other entity. (called from Victim's Event_Killed).
	void			Event_KilledOther_Impl( CBaseEntity *pVictim, const CTakeDamageInfo &info );

	void					Event_Dying_Impl( void );

	bool					IsHLTV( void ) const { return pl.hltv; }
	bool					IsReplay( void ) const { return pl.replay; }
	bool			IsPlayer_Impl( void ) const { return true; }			// Spectators return true for this, use IsObserver to seperate cases
	bool			IsNetClient_Impl( void ) const { return true; }		// Bots should return false for this, they can't receive NET messages
																			// Spectators should return true for this

	bool			IsFakeClient( void ) const;

	// Get the client index (entindex-1).
	int						GetClientIndex()	{ return ENTINDEX( edict() ) - 1; }

	// returns the player name
	const char *			GetPlayerName_Impl() const { return m_szNetname; }

	void					SetPlayerName( const char *name );

	const char *	GetCharacterDisplayName() { return GetPlayerName(); }

	int						GetUserID() const { return engine->GetPlayerUserId( edict() ); }
	const char *			GetNetworkIDString();	const Vector	GetPlayerMins( void ) const;
		const Vector	GetPlayerMaxs( void ) const; // uses local player
	// uses local player

	void			UpdateCollisionBounds( void );

	void					VelocityPunch( const Vector &vecForce );
	void					ViewPunch( const QAngle &angleOffset );
	void					ViewPunchReset( float tolerance = 0 );
	void					ShowViewModel( bool bShow );
	void					ShowCrosshair( bool bShow );

	bool					ScriptIsPlayerNoclipping( void );
	void			NoClipStateChanged( void ) { };

	// View model prediction setup
	void					CalcView( Vector &eyeOrigin, QAngle &eyeAngles, float &zNear, float &zFar, float &fov );

	// Handle view smoothing when going up stairs
	void					SmoothViewOnStairs( Vector& eyeOrigin );	float			CalcRoll (const QAngle& angles, const Vector& velocity, float rollangle, float rollspeed);
	void					CalcViewRoll( QAngle& eyeAngles );
	void			CalcViewBob( Vector& eyeOrigin );
	void			CalcAddViewmodelCameraAnimation( Vector& eyeOrigin, QAngle& eyeAngles );

	bool			ShouldSavePhysics_Impl();
	void			OnRestore_Impl( void );

	void			PackDeadPlayerItems( void );	void			RemoveAllItems( bool removeSuit );
	void			RemoveAllItems_Impl( bool removeSuit );
	bool					IsDead() const;
	bool IsRunning( void ) const;
	bool IsRunning_Impl( void ) const { return false; } // bot support under cstrike (AR)

	bool					HasPhysicsFlag( unsigned int flag ) { return (m_afPhysicsFlags & flag) != 0; }

	CBaseCombatCharacter *ActivePlayerCombatCharacter( void ) { return this; }

	// Weapon stuff
	Vector			Weapon_ShootPosition_Impl( );
	bool			Weapon_CanUse_Impl( CBaseCombatWeapon *pWeapon );
	void			Weapon_Equip_Impl( CBaseCombatWeapon *pWeapon );
	void			Weapon_Drop_Impl( CBaseCombatWeapon *pWeapon, const Vector *pvecTarget /* = NULL */, const Vector *pVelocity /* = NULL */ );
	bool			Weapon_Switch_Impl( CBaseCombatWeapon *pWeapon, int viewmodelindex = 0 );		// Switch to given weapon if has ammo (false if failed)
	void			Weapon_SetLast( CBaseCombatWeapon *pWeapon );
	bool			Weapon_ShouldSetLast( CBaseCombatWeapon *pOldWeapon, CBaseCombatWeapon *pNewWeapon ) { return true; }
	bool			Weapon_ShouldSelectItem( CBaseCombatWeapon *pWeapon );
	void					Weapon_DropSlot( int weaponSlot );
	CBaseCombatWeapon		*Weapon_GetLast( void ) { return m_hLastWeapon.Get(); }

	bool			HasUnlockableWeapons( int iUnlockedableIndex ) { return false; }
	bool					HasUnlockedWpn( int iIndex ) { return false; }
	bool					HasAnyAmmoOfType( int nAmmoIndex );	void			UpdateClientData( void );
	// JOHN:  sends custom messages if player HUD data has changed  (eg health, ammo)
	void			UpdateClientData_Impl( void );
	void			UpdateBattery( void );
	void			RumbleEffect( unsigned char index, unsigned char rumbleData, unsigned char rumbleFlags );

	// Player is moved across the transition by other means
	int				ObjectCaps_Impl( void ) { return BaseClass::ObjectCaps_Impl() & ~FCAP_ACROSS_TRANSITION; }
	void			Precache_Impl( void );
	bool					IsOnLadder( void );
	void			ExitLadder() {}
	surfacedata_t	*GetLadderSurface( const Vector &origin );

	void			SetFlashlightEnabled( bool bState ) { };	int				FlashlightIsOn( void );
	int				FlashlightIsOn_Impl( void ) { return false; }	bool			FlashlightTurnOn( bool playSound = false );
	bool			FlashlightTurnOn_Impl( bool playSound = false ) { return false; };	void			FlashlightTurnOff( bool playSound = false );
	// Skip sounds when not necessary
	void			FlashlightTurnOff_Impl( bool playSound = false ) { };	// Skip sounds when not necessary
	bool			IsIlluminatedByFlashlight( CBaseEntity *pEntity, float *flReturnDot ) {return false; }

	void			UpdatePlayerSound ( void );	void			UpdateStepSound( surfacedata_t *psurface, const Vector &vecOrigin, const Vector &vecVelocity );
	void			UpdateStepSound_Impl( surfacedata_t *psurface, const Vector &vecOrigin, const Vector &vecVelocity );	void			PlayStepSound( Vector &vecOrigin, surfacedata_t *psurface, float fvol, bool force );
	void			PlayStepSound_Impl( Vector &vecOrigin, surfacedata_t *psurface, float fvol, bool force );
	void			GetStepSoundVelocities( float *velwalk, float *velrun );
	void			SetStepSoundTime( stepsoundtimes_t iStepSoundTime, bool bWalking );	void			DeathSound( const CTakeDamageInfo &info );
	void			DeathSound_Impl( const CTakeDamageInfo &info );
	const Vector &			GetMovementCollisionNormal( void ) const;	// return the normal of the surface we last collided with
	const Vector &			GetGroundNormal( void ) const;

	void SetFogController( CFogController *pFogController );

	// return the entity used for soundscape radius checks
	CBaseEntity		*GetSoundscapeListener();

	Class_T					Classify_Impl ( void );	void			SetAnimation( PLAYER_ANIM playerAnim );
	void			SetAnimation_Impl( PLAYER_ANIM playerAnim );
	void			OnMainActivityComplete( Activity newActivity, Activity oldActivity ) {}
	void			OnMainActivityInterrupted( Activity newActivity, Activity oldActivity ) {}
	void					SetWeaponAnimType( const char *szExtention );	void			ImpulseCommands( void );
	// custom player functions
	void			ImpulseCommands_Impl( void );	void			CheatImpulseCommands( int iImpulse );
	void			CheatImpulseCommands_Impl( int iImpulse );
	bool ClientCommand( const CCommand &args );
	bool ClientCommand_Impl( const CCommand &args );

	static CBasePlayer*		GetPlayerByPlayerID( const CPlayerId &playerUID );

	void					NotifySinglePlayerGameEnding() { m_bSinglePlayerGameEnding = true; }
	bool					IsSinglePlayerGameEnding() { return m_bSinglePlayerGameEnding == true; }

	bool					HandleVoteCommands( const CCommand &args );
	IntervalTimer &			GetLastHeldVoteTimer(){ return m_lastHeldVoteTimer; }

	CVoteController *		GetTeamVoteController( void );	bool			StartObserverMode(int mode);
	// returns one of the two team vote controllers, g_voteControllerT or g_voteControllerCT

	// Observer functions
	bool			StartObserverMode_Impl(int mode); // true, if successful
	void			StopObserverMode( void );	// stop spectator mode
	bool			ModeWantsSpectatorGUI( int iMode ) { return true; }
	bool			SetObserverMode(int mode); // sets new observer mode, returns true if successful
	int GetObserverMode( void );
	bool			SetObserverTarget(CBaseEntity * target);
	// returns observer mode or OBS_NONE
	bool			SetObserverTarget_Impl(CBaseEntity * target);	void			ObserverUse( bool bIsPressed );
	void			ObserverUse_Impl( bool bIsPressed ); // observer pressed use
	CBaseEntity * GetObserverTarget( void );
	CBaseEntity		*FindNextObserverTarget( bool bReverse );
	// returns players targer or NULL
	CBaseEntity		*FindNextObserverTarget_Impl( bool bReverse );	int				GetNextObserverSearchStartPoint( bool bReverse );
	// returns next/prev player to follow or NULL
	int				GetNextObserverSearchStartPoint_Impl( bool bReverse ); // Where we should start looping the player list in a FindNextObserverTarget call
	bool			PassesObserverFilter( const CBaseEntity *entity );	bool			IsValidObserverTarget(CBaseEntity * target);
	// returns true if the entity passes the specified filter
	bool			IsValidObserverTarget_Impl(CBaseEntity * target);	void			CheckObserverSettings();
	// true, if player is allowed to see this target
	void			CheckObserverSettings_Impl(); // checks, if target still valid (didn't die etc)
	void			JumptoPosition(const Vector &origin, const QAngle &angles);
	void			SpecLerptoPosition(const Vector &origin, const QAngle &angles, float flTime);
	void			ForceObserverMode(int mode); // sets a temporary mode, force because of invalid targets
	void			ResetObserverMode();	void			ValidateCurrentObserverTarget( void );
	// resets all observer related settings
	void			ValidateCurrentObserverTarget_Impl( void );	void			AttemptToExitFreezeCam( void );
	// Checks the current observer target, and moves on if it's not valid anymore
	void			AttemptToExitFreezeCam_Impl( void );	bool			StartReplayMode( float fDelay, float fDuration, int iEntity );
	bool			StartReplayMode_Impl( float fDelay, float fDuration, int iEntity );	void			StopReplayMode();
	void			StopReplayMode_Impl();
	int				GetDelayTicks();
	int				GetReplayEntity();

	CLogicPlayerProxy		*GetPlayerProxy( void );
	void					FirePlayerProxyOutput( const char *pszOutputName, variant_t variant, CBaseEntity *pActivator, CBaseEntity *pCaller );

	void			CreateCorpse( void ) { }	CBaseEntity		*EntSelectSpawnPoint( void );
	CBaseEntity		*EntSelectSpawnPoint_Impl( void );

	// Vehicles

	// override these for

	void					AddPoints( int score, bool bAllowNegativeScore );
	void					AddPointsToTeam( int score, bool bAllowNegativeScore );
	bool BumpWeapon( CBaseCombatWeapon *pWeapon );
	bool BumpWeapon_Impl( CBaseCombatWeapon *pWeapon );
	bool					RemovePlayerItem_Impl( CBaseCombatWeapon *pItem );
	CBaseEntity				*HasNamedPlayerItem( const char *pszItemName );
	bool 					HasWeapons( void );// do I have ANY weapons?
	void			SelectLastItem(void);
	void 			SelectItem( const char *pstr, int iSubType = 0 );
	void					ItemPreFrame( void );	void			ItemPostFrame( void );
	void			ItemPostFrame_Impl( void );	CBaseEntity		*GiveNamedItem( const char *pchName, int iSubType = 0, CEconItemView *pScriptItem = nullptr, bool bForce = false );
	CBaseEntity		*GiveNamedItem_Impl( const char *pchName, int iSubType = 0, CEconItemView *pScriptItem = nullptr, bool bForce = false );

	void					EnableControl(bool fControl);
	void			CheckTrainUpdate( void );
	void					AbortReload( void );

	void					SendAmmoUpdate(void);

	void					WaterMove( void );
	float					GetWaterJumpTime() const;
	void					SetWaterJumpTime( float flWaterJumpTime );
	float					GetSwimSoundTime( void ) const;
	void					SetSwimSoundTime( float flSwimSoundTime );

	void			SetPlayerUnderwater( bool state );
	void					UpdateUnderwaterState( void );
	bool					IsPlayerUnderwater( void ) { return m_bPlayerUnderwater; }

	bool			CanBreatheUnderwater() const { return false; }
	bool			CanRecoverCurrentDrowningDamage( void ) const { return true; }// Are we allowed to later recover the drowning damage we are taking right now?  (Not, can we right now recover drowning damage.)
	void			PlayerUse( void );	void			PlayUseDenySound();
	void			PlayUseDenySound_Impl() {}	CBaseEntity		*FindUseEntity( void );
	CBaseEntity		*FindUseEntity_Impl( void );	bool			IsUseableEntity( CBaseEntity *pEntity, unsigned int requiredCaps );
	bool			IsUseableEntity_Impl( CBaseEntity *pEntity, unsigned int requiredCaps );
	bool					ClearUseEntity();
	CBaseEntity				*DoubleCheckUseNPC( CBaseEntity *pNPC, const Vector &vecSrc, const Vector &vecDir );

	// physics interactions
	// mass/size limit set to zero for none
	static bool				CanPickupObject( CBaseEntity *pObject, float massLimit, float sizeLimit );
	void			PickupObject( CBaseEntity *pObject, bool bLimitMassAndSize = true ) {}
	void			ForceDropOfCarriedPhysObjects( CBaseEntity *pOnlyIfHoldindThis = nullptr ) {}
	float			GetHeldObjectMass( IPhysicsObject *pHeldObject );

	void					CheckSuitUpdate();
	void					SetSuitUpdate(const char *name, int fgroup, int iNoRepeat);
	void			UpdateGeigerCounter( void );
	void					CheckTimeBasedDamage( void );

	void					ResetAutoaim( void );

	Vector			GetAutoaimVector( float flScale );
	Vector			GetAutoaimVector( float flScale, float flMaxDist );
	Vector			GetAutoaimVector( float flScale, float flMaxDist, float flMaxDeflection, AimResults *pAimResults );
	void			GetAutoaimVector( autoaim_params_t &params );

	bool			ShouldAutoaim( void );

	void					SetViewEntity( CBaseEntity *pEntity, bool bShouldDrawPlayer = true );
	CBaseEntity				*GetViewEntity( void ) { return m_hViewEntity; }

	void			ForceClientDllUpdate( void );  // Forces all client .dll specific data to be resent to client.

	void					DeathMessage( CBaseEntity *pKiller );	void			ProcessUsercmds( CUserCmd *cmds, int numcmds, int totalcmds,
								int dropped_packets, bool paused );
	bool					HasQueuedUsercmds( void ) const;

	void					AvoidPhysicsProps( CUserCmd *pCmd );	void			PlayerRunCommand(CUserCmd *ucmd, IMoveHelper *moveHelper);
	// Run a user command. The default implementation calls ::PlayerRunCommand. In TF, this controls a vehicle if
	// the player is in one.
	void			PlayerRunCommand_Impl(CUserCmd *ucmd, IMoveHelper *moveHelper);
	void					RunNullCommand();

	// Team Handling
	void			ChangeTeam_Impl( int iTeamNum ) { ChangeTeam(iTeamNum,false, false); }
	using BaseClass::ChangeTeam;
	void ChangeTeam( int iTeamNum, bool bAutoTeam, bool bSilent );
	void ChangeTeam_Impl( int iTeamNum, bool bAutoTeam, bool bSilent );	bool			CanHearAndReadChatFrom( CBasePlayer *pPlayer );
	// say/sayteam allowed?
	bool			CanHearAndReadChatFrom_Impl( CBasePlayer *pPlayer ) { return true; }
	bool CanSpeak( void );
	bool CanSpeak_Impl( void ) { return true; }

	audioparams_t			&GetAudioParams() { return *m_Local.m_audio.Get(); }	void 			ModifyOrAppendPlayerCriteria( AI_CriteriaSet& set );
	void 			ModifyOrAppendPlayerCriteria_Impl( AI_CriteriaSet& set );

	QAngle GetViewPunchAngle();
	void					SetViewPunchAngle( const QAngle &punchAngle );
	void					SetViewPunchAngle( int axis, float value );	QAngle			GetAimPunchAngle();
	QAngle			GetAimPunchAngle_Impl();
	void					SetAimPunchAngle( const QAngle &angle );
	void					SetAimPunchAngleVelocity( const QAngle &punchAngleVelocity );

	// TrackIR
	const Vector&		GetEyeOffset() const;
	void				SetEyeOffset( const Vector& v );

	const QAngle &		GetEyeAngleOffset() const;
	void				SetEyeAngleOffset( const QAngle & qa );
	// TrackIR

	const Vector &		GetAimDirection() const;
	void				SetAimDirection( const Vector & v );

	bool				IsCoach( void ) const;
	int					GetCoachingTeam( void ) const;

	int					GetAssociatedTeamNumber( void ) const; // Returns coaching team if player is a coach. Otherwise returns GetTeamNumber.

	bool				IsSpectator( void ) const; // is TEAM_SPECTATOR and is not a coach.

	// Returns the eye or pointer angle plus the punch angle.
	QAngle					GetFinalAimAngle();

	void					PropagatePunchAnglesToObservers( void );

	void			DoMuzzleFlash_Impl();

	CNavArea				*GetLastKnownArea_Impl( void ) const		{ return m_lastNavArea; }		// return the last nav area the player occupied - NULL if unknown
	const char				*GetLastKnownPlaceName( void ) const	{ return m_szLastPlaceName; }
	// return the last nav place name the player occupied

	void			CheckChatText( char *p, int bufsize ) {}	void			CreateRagdollEntity( void );
	void			CreateRagdollEntity_Impl( void ) { return; }

	void			HandleAnimEvent_Impl( animevent_t *pEvent );

	CBaseEntity				*GetTonemapController( void ) const
	{
		return m_hTonemapController.Get();
	}

	bool			ShouldAnnounceAchievement( void ){ return true; }

	bool					IsSplitScreenPartner( CBasePlayer *pPlayer );
	void					SetSplitScreenPlayer( bool bSplitScreenPlayer, CBasePlayer *pOwner );
	bool					IsSplitScreenPlayer() const;
	CBasePlayer				*GetSplitScreenPlayerOwner();
	bool					IsSplitScreenUserOnEdict( edict_t *edict );
	int						GetSplitScreenPlayerSlot();

	void					AddSplitScreenPlayer( CBasePlayer *pOther );
	void					RemoveSplitScreenPlayer( CBasePlayer *pOther );
	std::vector< CHandle< CBasePlayer > >& GetSplitScreenPlayers();
	bool					HasAttachedSplitScreenPlayers() const;

	void					AddPictureInPicturePlayer( CBasePlayer *pOther );
	void					RemovePictureInPicturePlayer( CBasePlayer *pOther );
	std::vector< CHandle< CBasePlayer > >& GetSplitScreenAndPictureInPicturePlayers();
	std::vector< CHandle< CBasePlayer > >& GetPictureInPicturePlayers( void );

	void					SetCrossPlayPlatform( CrossPlayPlatform_t clientPlatform );
	CrossPlayPlatform_t		GetCrossPlayPlatform( void ) const;

	// Returns true if team was changed
	bool			EnsureSplitScreenTeam();

	void			ForceChangeTeam( int iTeamNum ) { }

	void					UpdateFXVolume( void );

	// ===============================================================
	// player's client platform and input device selection
	void					SetPlayerInputDevice( InputDevice_t controller )	{ m_PlayerInputDevice = controller; }
	InputDevice_t			GetPlayerInputDevice( void )						{ return m_PlayerInputDevice; }

	void					SetPlayerPlatform( InputDevicePlatform_t platform ) { m_PlayerPlatform = platform; }
	InputDevicePlatform_t	GetPlayerPlatform( void )							{ return m_PlayerPlatform; }

	void					SetLastRequestedClientInfoTime( float newTime )		{ m_lastRequestedClientInfoTime = newTime; }
	float					GetLastRequestedClientInfoTime( void )				{ return m_lastRequestedClientInfoTime; }

public:
	// Player Physics Shadow
	void					SetupVPhysicsShadow( const Vector &vecAbsOrigin, const Vector &vecAbsVelocity, CPhysCollide *pStandModel, const char *pStandHullName, CPhysCollide *pCrouchModel, const char *pCrouchHullName );
	IPhysicsPlayerController* GetPhysicsController() { return m_pPhysicsController; }
	void			VPhysicsCollision_Impl( int index, gamevcollisionevent_t *pEvent );
	void					VPhysicsUpdate_Impl( IPhysicsObject *pPhysics );
	void			VPhysicsShadowUpdate_Impl( IPhysicsObject *pPhysics );
	bool			IsFollowingPhysics( void ) { return false; }
	bool					IsRideablePhysics( IPhysicsObject *pPhysics );
	IPhysicsObject			*GetGroundVPhysics();

	void			Touch_Impl( CBaseEntity *pOther );
	void					SetTouchedPhysics( bool bTouch );
	bool					TouchedPhysics( void );
	Vector					GetSmoothedVelocity_Impl( void );	void			InitVCollision( const Vector &vecAbsOrigin, const Vector &vecAbsVelocity );
	void			InitVCollision_Impl( const Vector &vecAbsOrigin, const Vector &vecAbsVelocity );
	void			VPhysicsDestroyObject_Impl();
	void					SetVCollisionState( const Vector &vecAbsOrigin, const Vector &vecAbsVelocity, int collisionState );
	void					PostThinkVPhysics( void );
	void UpdatePhysicsShadowToCurrentPosition();
	void					UpdatePhysicsShadowToPosition( const Vector &vecAbsOrigin );
	void					UpdateVPhysicsPosition( const Vector &position, const Vector &velocity, float secondsToArrival );

	// Hint system
	CHintSystem		*Hints( void ) { return nullptr; }
	bool					ShouldShowHints( void ) { return Hints() ? Hints()->ShouldShowHints() : false; }
	void					SetShowHints( bool bShowHints ) { if (Hints()) Hints()->SetShowHints( bShowHints ); }
	bool 					HintMessage( int hint, bool bForce = false ) { return Hints() ? Hints()->HintMessage( hint, bForce ) : false; }
	void 					HintMessage( const char *pMessage ) { if (Hints()) Hints()->HintMessage( pMessage ); }
	void					StartHintTimer( int iHintID ) { if (Hints()) Hints()->StartHintTimer( iHintID ); }
	void					StopHintTimer( int iHintID ) { if (Hints()) Hints()->StopHintTimer( iHintID ); }
	void					RemoveHintTimer( int iHintID ) { if (Hints()) Hints()->RemoveHintTimer( iHintID ); }

	// Accessor methods
	int		FragCount() const		{ return m_iFrags; }
	int		AssistsCount() const	{ return m_iAssists; }
	int		DeathCount() const		{ return m_iDeaths;}
	bool	IsConnected() const		{ return m_iConnected != PlayerDisconnected; }
	bool	IsDisconnecting() const	{ return m_iConnected == PlayerDisconnecting; }
	bool	IsSuitEquipped() const	{ return m_Local.m_bWearingSuit; }
	int		ArmorValue() const		{ return m_ArmorValue; }
	bool	HUDNeedsRestart() const { return m_fInitHUD; }
	float	MaxSpeed() const		{ return m_flMaxspeed; }
	Activity GetActivity( ) const	{ return m_Activity; }
	inline void SetActivity( Activity eActivity ) { m_Activity = eActivity; }
	bool	IsPlayerLockedInPlace() const { return m_iPlayerLocked != 0; }
	bool	IsObserver() const		{ return (m_afPhysicsFlags & PFLAG_OBSERVER) != 0; }
	bool	IsOnTarget() const		{ return m_fOnTarget; }
	float	MuzzleFlashTime() const { return m_flFlashTime; }
	float	PlayerDrownTime() const	{ return m_AirFinished; }

	void	SetPlayerLocked( int nLock )					{ m_iPlayerLocked = nLock; }
	int		GetPlayerLocked( void )							{ return m_iPlayerLocked; }

	int		GetObserverMode() const	{ return m_iObserverMode; }
	CBaseEntity *GetObserverTarget() const	{ return m_hObserverTarget; }
	bool	IsActiveCameraMan() const { return m_bActiveCameraMan; }
	void	SetActiveCameraMan( bool bState ) { m_bActiveCameraMan = bState; }

	// Round gamerules
	bool	IsReadyToPlay( void ) { return true; }
	bool	IsReadyToSpawn( void ) { return true; }
	bool	ShouldGainInstantSpawn( void ) { return false; }
	void	ResetPerRoundStats( void ) { return; }
	void			AllowInstantSpawn( void ) { m_bAllowInstantSpawn = true; }
	void	ResetScores( void ) { ResetFragCount(); ResetAssistsCount(); ResetDeathCount(); }
	void			ResetFragCount();	void	IncrementFragCount( int nCount, int nHeadshots = 0 );
	void	IncrementFragCount_Impl( int nCount, int nHeadshots = 0 );

	void			ResetAssistsCount();	void	IncrementAssistsCount( int nCount );
	void	IncrementAssistsCount_Impl( int nCount );

	void			ResetDeathCount();	void	IncrementDeathCount( int nCount );
	void	IncrementDeathCount_Impl( int nCount );

	void	SetArmorValue( int value );
	void	IncrementArmorValue( int nCount, int nMaxValue = -1 );

	void	SetConnected( PlayerConnectedState iConnected ) { m_iConnected = iConnected; }
	void EquipSuit( bool bPlayEffects = true );
	void RemoveSuit( void );
	void	SetMaxSpeed( float flMaxSpeed ) { m_flMaxspeed = flMaxSpeed; }

	void	NotifyNearbyRadiationSource( float flRange );

	void	SetAnimationExtension( const char *pExtension );

	void	SetAdditionalPVSOrigin( const Vector &vecOrigin );
	void	SetCameraPVSOrigin( const Vector &vecOrigin );
	void	SetMuzzleFlashTime( float flTime );
	void	SetDropEnabled( bool bEnabled );
	void	SetDuckEnabled( bool bEnabled );
	void	SetUseEntity( CBaseEntity *pUseEntity );
	CBaseEntity* GetUseEntity( void );
	CBaseEntity* GetPotentialUseEntity( void );	float GetPlayerMaxSpeed();
	float GetPlayerMaxSpeed_Impl();

	// Used to set private physics flags PFLAG_*
	void	SetPhysicsFlag( int nFlag, bool bSet );

	void	AllowImmediateDecalPainting();
	void	PushAwayDecalPaintingTime( float flTime );	void CommitSuicide( bool bExplode = false, bool bForce = false );
	// Suicide...
	void CommitSuicide_Impl( bool bExplode = false, bool bForce = false );	void CommitSuicide( const Vector &vecForce, bool bExplode = false, bool bForce = false );
	void CommitSuicide_Impl( const Vector &vecForce, bool bExplode = false, bool bForce = false );

	// For debugging...
	void	ForceOrigin( const Vector &vecOrigin );

	// Bot accessors...
	void	SetTimeBase( float flTimeBase );
	float	GetTimeBase() const;
	void	SetLastUserCommand( const CUserCmd &cmd );
	const CUserCmd *GetLastUserCommand( void );
	bool IsBot() const;
	bool IsBot_Impl() const;

	bool	IsPredictingWeapons( void ) const;
	int		CurrentCommandNumber() const;
	const CUserCmd *GetCurrentUserCommand() const;
	int		GetLockViewanglesTickNumber() const { return m_iLockViewanglesTickNumber; }
	QAngle	GetLockViewanglesData() const { return m_qangLockViewangles; }

	int		GetFOV( void );														// Get the current FOV value
	int		GetDefaultFOV( void ) const;										// Default FOV if not specified otherwise
	int		GetFOVForNetworking( void );										// Get the current FOV used for network computations
	bool	SetFOV( CBaseEntity *pRequester, int FOV, float zoomRate = 0.0f, int iZoomStart = 0 );	// Alters the base FOV of the player (must have a valid requester)
	void	SetDefaultFOV( int FOV );											// Sets the base FOV if nothing else is affecting it by zooming
	CBaseEntity *GetFOVOwner( void ) { return m_hZoomOwner; }
	float	GetFOVDistanceAdjustFactor(); // shared between client and server
	float	GetFOVDistanceAdjustFactorForNetworking();

	int		GetImpulse( void ) const { return m_nImpulse; }

	// Movement constraints
	void	ActivateMovementConstraint( CBaseEntity *pEntity, const Vector &vecCenter, float flRadius, float flConstraintWidth, float flSpeedFactor, bool constraintPastRadius = false );
	void	DeactivateMovementConstraint( );

	// talk control
	void	NotePlayerTalked() { m_fLastPlayerTalkTime = gpGlobals->curtime; }
	float	LastTimePlayerTalked() { return m_fLastPlayerTalkTime; }

	void	DisableButtons( int nButtons );
	void	EnableButtons( int nButtons );
	void	ForceButtons( int nButtons );
	void	UnforceButtons( int nButtons );

	//---------------------------------
	// Inputs
	//---------------------------------
	[[= ks::reflect::Input{ .name = "SetHealth", .type = FIELD_INTEGER } ]] void	InputSetHealth( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetHUDVisibility", .type = FIELD_BOOLEAN } ]] void	InputSetHUDVisibility( inputdata_t &inputdata );

	surfacedata_t *GetSurfaceData( void ) const { return m_pSurfaceData; }
	void SetLadderNormal( Vector vecLadderNormal ) { m_vecLadderNormal = vecLadderNormal; }
	const Vector &GetLadderNormal( void ) const { return m_vecLadderNormal; }
	// If a derived class extends ImpulseCommands() and changes an existing impulse, it'll need to clear out the impulse.
	void ClearImpulse( void ) { m_nImpulse = 0; }

	// Here so that derived classes can use the expresser
	CMultiplayer_Expresser * GetExpresser();
	CMultiplayer_Expresser * GetExpresser_Impl() { return nullptr; }

	//----------------------------
	// Player ID handling
	bool		GetPlayerID( CPlayerId *pID, bool bRequireFullyAuthenticated = false );
	uint64		GetPlayerIDAsUInt64( void );

	void				IncrementEFNoInterpParity();
	int					GetEFNoInterpParity() const;

private:

	// For queueing up CUserCmds and running them from PhysicsSimulate
	int					GetCommandContextCount( void ) const;
	CCommandContext		*GetCommandContext( int index );
	CCommandContext		*AllocCommandContext( void );
	void				RemoveCommandContext( int index );
	void				RemoveAllCommandContexts( void );
	CCommandContext		*RemoveAllCommandContextsExceptNewest( void );
	void				ReplaceContextCommands( CCommandContext *ctx, CUserCmd *pCommands, int nCommands );

	int					DetermineSimulationTicks( void );
	void				AdjustPlayerTimeBase( int simulation_ticks );
	void				UpdateSplitScreenAndPictureInPicturePlayerList();

public:

	// Used by gamemovement to check if the entity is stuck.

	// FIXME: Make these protected or private!

	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_CHANGES_OFTEN } ]] ks::net::var< float > m_flDuckAmount{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_CHANGES_OFTEN } ]] ks::net::var< float > m_flDuckSpeed{ this };
	Vector2D m_vecLastPositionAtFullCrouchSpeed;

	int m_nSuicides;

	// This player's data that should only be replicated to
	//  the player and not to other players.
	[[= ks::reflect::Net{ .table = "DT_LocalPlayerExclusive" } ]] ks::net::embedded< CPlayerLocalData > m_Local{ this };

	ks::net::embedded< fogplayerparams_t > m_PlayerFog{ this };
	void InitFogController( void );
	[[= ks::reflect::Input{ .name = "SetFogController", .type = FIELD_STRING } ]] void InputSetFogController( inputdata_t &inputdata );

	void OnTonemapTriggerStartTouch( CTonemapTrigger *pTonemapTrigger );
	void OnTonemapTriggerEndTouch( CTonemapTrigger *pTonemapTrigger );
	std::vector< CHandle< CTonemapTrigger > > m_hTriggerTonemapList;

	[[= ks::reflect::Net{} ]] ks::net::handle< CPostProcessController > m_hPostProcessCtrl{ this };	// active postprocessing controller
	[[= ks::reflect::Net{} ]] ks::net::handle< CColorCorrection > m_hColorCorrectionCtrl{ this };		// active FXVolume color correction
	void InitPostProcessController( void );
	void InputSetPostProcessController( inputdata_t &inputdata );
	void InitColorCorrectionController( void );
	void InputSetColorCorrectionController( inputdata_t &inputdata );

	// Used by env_soundscape_triggerable to manage when the player is touching multiple
	// soundscape triggers simultaneously.
	// The one at the HEAD of the list is always the current soundscape for the player.
	std::vector< EHANDLE > m_hTriggerSoundscapeList;

	// Player data that's sometimes needed by the engine
	[[= ks::reflect::Net{} ]] ks::net::embedded< CPlayerState > pl{ this };

	[[no_unique_address]] ks::net::sent_by_derived< "m_fFlags", "m_vecViewOffset", "m_flFriction", "m_iAmmo", "m_hGroundEntity", "m_lifeState", "m_iHealth", "m_vecBaseVelocity", "m_nNextThinkTick", "m_vecVelocity", "m_nWaterLevel" > m_sentByDerived{ this };

	[[= ks::reflect::Net{ .bits = 3, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_iCoachingTeam{ this };	// When on TEAM_SPECTATOR, is this player restricted to a team, aka 'coaching' a team

	int						m_nButtons;
	int						m_afButtonPressed;
	int						m_afButtonReleased;
	int						m_afButtonLast;
	int						m_afButtonDisabled;	// A mask of input flags that are cleared automatically
	int						m_afButtonForced;	// These are forced onto the player's inputs

	[[= ks::reflect::Net{ .bits = 2, .flags = SPROP_UNSIGNED, .table = "DT_LocalPlayerExclusive" } ]] ks::net::var< bool > m_fOnTarget{ this };		//Is the crosshair on a target?

	char					m_szAnimExtension[32];

	int						m_nUpdateRate;		// user snapshot rate cl_updaterate
	float					m_fLerpTime;		// users cl_interp
	bool					m_bLagCompensation;	// user wants lag compenstation
	bool					m_bPredictWeapons; //  user has client side predicted weapons
	bool					m_bPredictionEnabled; // user has prediction enabled

	float		GetDeathTime( void ) { return m_flDeathTime; }

	void		ClearZoomOwner( void );

	void		SetPreviouslyPredictedOrigin( const Vector &vecAbsOrigin );
	const Vector &GetPreviouslyPredictedOrigin() const;
	float		GetFOVTime( void ){ return m_flFOVTime; }

	void		AdjustDrownDmg( int nAmount );

private:

	Activity				m_Activity;

protected:

	void			CalcPlayerView( Vector& eyeOrigin, QAngle& eyeAngles, float& fov );
	void					CalcObserverView( Vector& eyeOrigin, QAngle& eyeAngles, float& fov );
	void					CalcViewModelView( const Vector& eyeOrigin, const QAngle& eyeAngles);

	// FIXME: Make these private! (tf_player uses them)

	// Secondary point to derive PVS from when zoomed in with binoculars/sniper rifle.  The PVS is
	//  a merge of the standing origin and this additional origin
	Vector					m_vecAdditionalPVSOrigin;
	// Extra PVS origin if we are using a camera object
	Vector					m_vecCameraPVSOrigin;

	bool					m_bIsSpecLerping;
	float					m_flSpecLerpTime;
	float					m_flSpecLerpEndTime;
	Vector					m_vecSpecLerpIdealPos;
	QAngle					m_angSpecLerpIdealAng;
	Vector					m_vecSpecLerpOldPos;
	QAngle					m_angSpecLerpOldAng;

	bool					m_bDropEnabled;
	bool					m_bDuckEnabled;
	[[= ks::reflect::Net{} ]] ks::net::handle< CBaseEntity > m_hUseEntity{ this };			// the player is currently controlling this entity because of +USE latched, NULL if no entity

	int						m_iTrain;				// Train control position

	float					m_iRespawnFrames;	// used in PlayerDeathThink() to make sure players can always respawn
 	[[= ks::reflect::Net{ .bits = 6, .flags = SPROP_UNSIGNED } ]] ks::net::var< unsigned int > m_afPhysicsFlags{ this };	// physics flags - set when 'normal' physics should be revisited or overriden

	// Vehicles

	void					UpdateButtonState( int nUserCmdButtonMask );

	bool	m_bPauseBonusProgress;
	[[= ks::reflect::Net{ .bits = 15 } ]] ks::net::var< int > m_iBonusProgress{ this };
	[[= ks::reflect::Net{ .bits = 4 } ]] ks::net::var< int > m_iBonusChallenge{ this };

	float m_flTimeLastTouchedGround;

	int						m_lastDamageAmount;		// Last damage taken
	float					m_fTimeLastHurt;

	Vector					m_DmgOrigin;
	float					m_DmgTake;
	float					m_DmgSave;
	int						m_bitsDamageType;	// what types of damage has player taken
	int						m_bitsHUDDamage;	// Damage bits for the current fame. These get sent to the hud via gmsgDamage

	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE, .table = "DT_LocalPlayerExclusive" } ]] ks::net::var< float > m_flDeathTime{ this };		// the time at which the player died  (used in PlayerDeathThink())
	float					m_flDeathAnimTime;	// the time at which the player finished their death anim (used in PlayerDeathThink() and ShouldTransmit())

	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE, .table = "DT_LocalPlayerExclusive" } ]] ks::net::var< float > m_fForceTeam{ this };			// the time at which the player will be forced onto a team ( use in PlayerForceTeamThink())

	[[= ks::reflect::Net{ .bits = 3, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_iObserverMode{ this };	// if in spectator mode != 0
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bActiveCameraMan{ this };		// the player is an active cameraman for gotv viewers.
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bCameraManXRay{ this };			// XRay state for cameraman
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bCameraManOverview{ this };		// Overview state for cameraman
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bCameraManScoreBoard{ this };	// ScoreBoard state for cameraman
	[[= ks::reflect::Net{ .bits = 4, .flags = SPROP_UNSIGNED } ]] ks::net::var< uint8 > m_uCameraManGraphs{ this };		// Graphs state for cameraman
	[[= ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED|SPROP_CHANGES_OFTEN } ]] ks::net::var< int > m_iFOV{ this };			// field of view
	[[= ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_iDefaultFOV{ this };	// default field of view
	[[= ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_iFOVStart{ this };		// What our FOV started at
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_CHANGES_OFTEN } ]] ks::net::var< float > m_flFOVTime{ this };		// Time our FOV change started

	int						m_iObserverLastMode; // last used observer mode
	[[= ks::reflect::Net{} ]] ks::net::handle< CBaseEntity > m_hObserverTarget{ this };	// entity handle to m_iObserverTarget
	bool					m_bForcedObserverMode; // true, player was forced by invalid targets to switch mode

	[[= ks::reflect::Net{} ]] ks::net::handle< CBaseEntity > m_hZoomOwner{ this };	//This is a pointer to the entity currently controlling the player's zoom
													//Only this entity can change the zoom state once it has ownership

	float					m_tbdPrev;				// Time-based damage timer
	int						m_idrowndmg;			// track drowning damage taken
	int						m_idrownrestored;		// track drowning damage restored
	int						m_nPoisonDmg;			// track recoverable poison damage taken
	int						m_nPoisonRestored;		// track poison damage restored
	// NOTE: bits damage type appears to only be used for time-based damage
	BYTE					m_rgbTimeBasedDamage[CDMG_TIMEBASED];

	// Player Physics Shadow
	[[= ks::reflect::Net{} ]] ks::net::var< int > m_vphysicsCollisionState{ this };	int SpawnArmorValue( void ) const;
public:	// dispatched over EntityKinds
	int SpawnArmorValue_Impl( void ) const { return 0; }

protected:
	float					m_fNextSuicideTime; // the time after which the player can next use the suicide command
	int						m_iSuicideCustomKillFlags;

	// Replay mode
	float					m_fDelay;			// replay delay in seconds
	float					m_fReplayEnd;		// time to stop replay mode
	int						m_iReplayEntity;	// follow this entity in replay

	void UpdateTonemapController( void );
	[[= ks::reflect::Net{ .table = "DT_LocalPlayerExclusive" } ]] ks::net::handle< CBaseEntity > m_hTonemapController{ this };

	bool m_bKilledByHeadshot;

public:
	[[= ks::reflect::Net{} ]] ks::net::var< int > m_iDeathPostEffect{ this };		// which deathcam post effect to use

private:
	void HandleFuncTrain();

// DATA
private:
	std::vector< CCommandContext > m_CommandContext;
	// Player Physics Shadow

protected: //used to be private, but need access for portal mod (Dave Kircher)
	IPhysicsPlayerController	*m_pPhysicsController;
	IPhysicsObject				*m_pShadowStand;
	IPhysicsObject				*m_pShadowCrouch;
	Vector						m_oldOrigin;
	Vector						m_vecSmoothedVelocity;
	bool						m_bTouchedPhysObject;
	bool						m_bPhysicsWasFrozen;
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE, .table = "DT_LocalPlayerExclusive" } ]] ks::net::var< float > m_flNextDecalTime{ this };	// next time this player can spray a decal
	bool			m_bNextDecalTimeExpedited;	// whether decal time was shortened already

private:

	int						m_iPlayerSound;// the index of the sound list slot reserved for this player
	int						m_iTargetVolume;// ideal sound volume.

	int						m_rgItems[MAX_ITEMS];

	// Voting info
	IntervalTimer 			m_lastHeldVoteTimer;	///< How long since we last created a vote.  Prevents vote spam.

	// these are time-sensitive things that we keep track of
	float					m_flSwimTime;		// how long player has been underwater
	float					m_flDuckTime;		// how long we've been ducking
	float					m_flDuckJumpTime;

	float					m_flSuitUpdate;					// when to play next suit update
	int						m_rgSuitPlayList[CSUITPLAYLIST];// next sentencenum to play for suit update
	int						m_iSuitPlayNext;				// next sentence slot for queue storage;
	int						m_rgiSuitNoRepeat[CSUITNOREPEAT];		// suit sentence no repeat list
	float					m_rgflSuitNoRepeatTime[CSUITNOREPEAT];	// how long to wait before allowing repeat

	float					m_flgeigerRange;		// range to nearest radiation source
	float					m_flgeigerDelay;		// delay per update of range msg to client
	int						m_igeigerRangePrev;

	bool					m_fInitHUD;				// True when deferred HUD restart msg needs to be sent
	bool					m_fGameHUDInitialized;
	bool					m_fWeapon;				// Set this to false to force a reset of the current weapon HUD info

	int						m_iUpdateTime;		// stores the number of frame ticks before sending HUD update messages
	int						m_iClientBattery;	// the Battery currently known by the client.  If this changes, send a new

	// Autoaim data
	QAngle					m_vecAutoAim;

	// Team Handling
	// char					m_szTeamName[TEAM_NAME_LENGTH];

	// Multiplayer handling
	PlayerConnectedState	m_iConnected;

	// from edict_t
	// CBasePlayer doesn't send this but CCSPlayer does.
	ks::net::var< int, ks::net::for_derived > m_ArmorValue{ this };
	float					m_AirFinished;
	float					m_PainFinished;

	// player locking
	int						m_iPlayerLocked;

	CSimpleSimTimer			m_AutoaimTimer;

protected:
	int						m_iFrags;
	int						m_iAssists;
	int						m_iDeaths;

	// the player's personal view model
	typedef CHandle<CBaseViewModel> CBaseViewModelHandle;
	[[= ks::reflect::Net{ .varlen = true } ]] ks::net::array< CBaseViewModelHandle, MAX_VIEWMODELS > m_hViewModel{ this };

	// Last received usercmd (in case we drop a lot of packets )
	CUserCmd				m_LastCmd;
	CUserCmd				*m_pCurrentCommand;
	int						m_iLockViewanglesTickNumber;
	QAngle					m_qangLockViewangles;


	bool					m_bAllowInstantSpawn;

	// Input device info
	InputDevice_t			m_PlayerInputDevice;
	InputDevicePlatform_t	m_PlayerPlatform;
	float					m_lastRequestedClientInfoTime;

private:

// Replicated to all clients
	[[= ks::reflect::Net{ .bits = 12, .low = 0.0f, .high = 2048.0f, .flags = SPROP_ROUNDDOWN } ]] ks::net::var< float > m_flMaxspeed{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_ladderSurfaceProps{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NORMAL } ]] ks::net::vec< Vector > m_vecLadderNormal{ this };	// Clients may need this for climbing anims

protected:
// Not transmitted
	int						m_nImpulse;

private:
	float					m_flFlashTime;
	int						m_nDrownDmgRate;		// Drowning damage in points per second without air.

	int						m_nNumCrouches;			// Number of times we've crouched (for hinting)
	bool					m_bDuckToggled;		// If true, the player is crouching via a toggle

public:
	bool					GetToggledDuckState( void ) { return m_bDuckToggled; }
	void					ToggleDuck( void );
	float					GetStickDist( void );

	float					m_flForwardMove;
	float					m_flSideMove;
	int						m_nNumCrateHudHints;

private:

	// Used in test code to teleport the player to random locations in the map.
	Vector					m_vForcedOrigin;
	bool					m_bForceOrigin;

	// Clients try to run on their own realtime clock, this is this client's clock
	[[= ks::reflect::Net{ .bits = -1, .flags = 0, .table = "DT_LocalPlayerExclusive", .priority = SENDPROP_TICKBASE_PRIORITY } ]] ks::net::var< int > m_nTickBase{ this };

	bool					m_bGamePaused;
	float					m_fLastPlayerTalkTime;

	[[= ks::reflect::Net{ .table = "DT_LocalPlayerExclusive" } ]] ks::net::var< CBaseCombatWeaponHandle > m_hLastWeapon{ this };

	std::vector< CHandle< CBaseEntity > > m_SimulatedByThisPlayer;

	float					m_flOldPlayerZ;
	float					m_flOldPlayerViewOffsetZ;

	bool					m_bPlayerUnderwater;

	[[= ks::reflect::Net{} ]] ks::net::handle< CBaseEntity > m_hViewEntity{ this };
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bShouldDrawPlayerWhileUsingViewEntity{ this };

	// Movement constraints
	[[= ks::reflect::Net{ .table = "DT_LocalPlayerExclusive" } ]] ks::net::handle< CBaseEntity > m_hConstraintEntity{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE, .table = "DT_LocalPlayerExclusive" } ]] ks::net::vec< Vector > m_vecConstraintCenter{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE, .table = "DT_LocalPlayerExclusive" } ]] ks::net::var< float > m_flConstraintRadius{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE, .table = "DT_LocalPlayerExclusive" } ]] ks::net::var< float > m_flConstraintWidth{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE, .table = "DT_LocalPlayerExclusive" } ]] ks::net::var< float > m_flConstraintSpeedFactor{ this };
	[[= ks::reflect::Net{ .table = "DT_LocalPlayerExclusive" } ]] ks::net::var< bool > m_bConstraintPastRadius{ this };

	friend class CPlayerMove;
	friend class CPlayerClass;
	friend class CASW_PlayerMove;
	friend class CDOTAPlayerMove;
	friend class CPaintPlayerMove;

	// Player name
	char					m_szNetname[MAX_PLAYER_NAME_LENGTH];

protected:
	// HACK FOR TF2 Prediction
	friend class CTFGameMovementRecon;
	friend class CTFGameMovement;
	friend class CHL1GameMovement;
	friend class CCSGameMovement;
	friend class CHL2GameMovement;
	friend class CPortalGameMovement;
	friend class CASW_MarineGameMovement;

	// Accessors for gamemovement
	bool IsDucked( void ) const { return m_Local.m_bDucked; }
	bool IsDucking( void ) const { return m_Local.m_bDucking; }
	float GetStepSize( void ) const { return m_Local.m_flStepSize; }

	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE, .table = "DT_LocalPlayerExclusive" } ]] ks::net::var< float > m_flLaggedMovementValue{ this };

	// These are generated while running usercmds, then given to UpdateVPhysicsPosition after running all queued commands.
	Vector m_vNewVPhysicsPosition;
	Vector m_vNewVPhysicsVelocity;


	Vector m_vecPreviouslyPredictedOrigin; // Used to determine if non-gamemovement game code has teleported, or tweaked the player's origin
	int		m_nBodyPitchPoseParam;

	[[= ks::reflect::Net{} ]] ks::net::string< MAX_PLACE_NAME_LENGTH > m_szLastPlaceName{ this };
	unsigned int    m_nTicksSinceLastPlaceUpdate;

	char m_szNetworkIDString[MAX_NETWORKID_LENGTH];

	// Texture names and surface data, used by CGameMovement

	bool			m_bSinglePlayerGameEnding;

	[[= ks::reflect::Net{ .bits = 2, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_ubEFNoInterpParity{ this };	// bits: NOINTERP_PARITY_MAX_BITS

	EHANDLE			m_hPlayerProxy;	// Handle to a player proxy entity for quicker reference

public:

	float  GetLaggedMovementValue( void ){ return m_flLaggedMovementValue;	}
	void   SetLaggedMovementValue( float flValue ) { m_flLaggedMovementValue = flValue;	}

	inline bool IsAutoKickDisabled( void ) const;
	inline void DisableAutoKick( bool disabled );

	void	DumpPerfToRecipient( CBasePlayer *pRecipient, int nMaxRecords );

	// picker debug utility functions
	CBaseEntity*	FindEntityClassForward( char *classname );
	CBaseEntity*	FindEntityForward( bool fHull );
	CBaseEntity*	FindPickerEntityClass( char *classname );
	CBaseEntity*	FindPickerEntity();

	void PrepareForFullUpdate( void );

	void OnSpeak( CBasePlayer *actor, const char *sound, float duration ) {}

	// A voice packet from this client was received by the server
	void OnVoiceTransmit( void ) {}

	float GetRemainingMovementTimeForUserCmdProcessing() const { return m_flMovementTimeForUserCmdProcessingRemaining; }
	float ConsumeMovementTimeForUserCmdProcessing( float flTimeNeeded );

private:
	// How much of a movement time buffer can we process from this user?
	float				m_flMovementTimeForUserCmdProcessingRemaining;

public:
	float				GetInitialSpawnTime() const { return m_flInitialSpawnTime; }
private:
	float				m_flInitialSpawnTime;

	bool m_autoKickDisabled;

	struct StepSoundCache_t
	{
		StepSoundCache_t() : m_usSoundNameIndex( 0 ) {}
		CSoundParameters	m_SoundParameters;
		unsigned short		m_usSoundNameIndex;
	};
	// One for left and one for right side of step
	StepSoundCache_t		m_StepSoundCache[ 2 ];

	std::deque< CPlayerSimInfo >  m_vecPlayerSimInfo;
	std::deque< CPlayerCmdInfo >  m_vecPlayerCmdInfo;

	friend class CMoveHelperServer;
	Vector m_movementCollisionNormal;
	Vector m_groundNormal;
	CHandle< CBaseCombatCharacter > m_stuckCharacter;

	// If true, the m_hSplitOwner points to who owns us
	bool			m_bSplitScreenPlayer;
	CHandle< CBasePlayer > m_hSplitOwner;
	// If we have any attached split users, this is the list of them
	std::vector< CHandle< CBasePlayer > > m_hSplitScreenPlayers;
	std::vector< CHandle< CBasePlayer > > m_hSplitScreenAndPipPlayers;
	std::vector< CHandle< CBasePlayer > > m_hPipPlayers;

	CrossPlayPlatform_t m_ClientPlatform;

public:
	float GetAirTime( void );

private:
	float	GetAutoaimScore( const Vector &eyePosition, const Vector &viewDir, const Vector &vecTarget, CBaseEntity *pTarget, float fScale, CBaseCombatWeapon *pActiveWeapon );
	QAngle	AutoaimDeflection( Vector &vecSrc, autoaim_params_t &params );

public:	unsigned int PlayerSolidMask( bool brushOnly = false ) const;	// returns the solid mask for the given player, so bots can have a more-restrictive set

private:
	// Eye/angle offsets - used for TrackIR and motion controllers
	Vector							m_vecEyeOffset;
	QAngle							m_EyeAngleOffset;
	Vector							m_AimDirection;
};


//-----------------------------------------------------------------------------
// Purpose: Server side player movement
//-----------------------------------------------------------------------------
class CPlayerMove
{
public:
	DECLARE_CLASS_NOBASE( CPlayerMove );

	// Construction/destruction
					CPlayerMove( void );
	~CPlayerMove( void ) {}

	// Public interfaces:
	// Run a movement command from the player
	void	RunCommand ( CBasePlayer *player, CUserCmd *ucmd, IMoveHelper *moveHelper );

protected:
	// Prepare for running movement
	void SetupMove( CBasePlayer *player, CUserCmd *ucmd, IMoveHelper *pHelper, CMoveData *move );

	// Finish movement
	void FinishMove( CBasePlayer *player, CUserCmd *ucmd, CMoveData *move );

	// Called before and after any movement processing
	void	StartCommand( CBasePlayer *player, CUserCmd *cmd );
	void			FinishCommand( CBasePlayer *player );

	// Helper to determine if the user is standing on ground
	void			CheckMovingGround( CBasePlayer *player, double frametime );

	// Helpers to call pre and post think for player, and to call think if a think function is set
	void			RunPreThink( CBasePlayer *player );
	void			RunThink (CBasePlayer *ent, double frametime );
	void			RunPostThink( CBasePlayer *player );
};

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
class CBaseMultiplayerPlayer : public CAI_ExpresserHost<CBasePlayer>
{
	[[no_unique_address]] ks::kind_stamp< CBaseMultiplayerPlayer > m_kindStamp{ this };

	DECLARE_CLASS( CBaseMultiplayerPlayer, CAI_ExpresserHost<CBasePlayer> );
public:
	ScriptClassDesc_t *GetScriptDesc_Impl();
private:

public:

	CBaseMultiplayerPlayer();
	~CBaseMultiplayerPlayer();

	friend class CBasePlayer;
	void		Spawn_Impl( void );

	void		PostConstructor_Impl( const char *szClassname );
	void		ModifyOrAppendCriteria_Impl( AI_CriteriaSet& criteriaSet );

	bool SpeakIfAllowed( AIConcept_t conc, SpeechPriorityType priority, const char *modifiers = nullptr, char *pszOutResponseChosen = nullptr, std::size_t bufsize = 0, IRecipientFilter *filter = nullptr );
	void				SpeakConcept( AI_Response &outresponse, int iConcept );
	bool SpeakConceptIfAllowed( int iConcept, const char *modifiers = nullptr, char *pszOutResponseChosen = nullptr, std::size_t bufsize = 0, IRecipientFilter *filter = nullptr );

	bool		CanHearAndReadChatFrom_Impl( CBasePlayer *pPlayer );
	bool		CanSpeak_Impl( void ) { return true; }

	void		Precache_Impl( void );

	bool		ClientCommand_Impl( const CCommand &args );

	bool CanSpeakVoiceCommand( void ) { return true; }
	bool ShouldShowVoiceSubtitleToEnemy( void );
	void NoteSpokeVoiceCommand( const char *pszScenePlayed ) {}

	void OnAchievementEarned( int iAchievement ) {}

	enum ChatIgnore
	{
		CHAT_IGNORE_NONE = 0,
		CHAT_IGNORE_BROADCAST,
		CHAT_IGNORE_BROADCAST_AND_TEAM,
		CHAT_IGNORE_EVERYTHING,
	};

	int m_iIgnoreGlobalChat;

	//---------------------------------
	// Speech support
	CMultiplayer_Expresser *GetExpresser_Impl() { return m_pExpresser; }
	CMultiplayer_Expresser * GetMultiplayerExpresser() { return m_pExpresser; }

	void SetLastForcedChangeTeamTimeToNow( void ) { m_flLastForcedChangeTeamTime = gpGlobals->curtime; }
	float GetLastForcedChangeTeamTime( void ) { return m_flLastForcedChangeTeamTime; }

	void SetTeamBalanceScore( int iScore ) { m_iBalanceScore = iScore; }
	int GetTeamBalanceScore( void ) { return m_iBalanceScore; }

	int CalculateTeamBalanceScore( void );

	void AwardAchievement( int iAchievement, int iCount = 1 );
	void AwardAchievement_Impl( int iAchievement, int iCount = 1 );
	int	GetPerLifeCounterKV( const char *name );
	void SetPerLifeCounterKV( const char *name, int value );
	void ResetPerLifeCounters( void );

	KeyValues *GetPerLifeCounterKeys( void ) { return m_pAchievementKV; }

	void EscortScoringThink( void );
	void StartScoringEscortPoints( float flRate );
	void StopScoringEscortPoints( void );
	float m_flAreaCaptureScoreAccumulator;
	float m_flCapPointScoreRate;

	float GetConnectionTime( void ) { return m_flConnectionTime; }

	//----------------------------
	// Player id handling
	bool		GetPlayerID( CPlayerId *pID ) const;
	uint64		GetPlayerIDAsUInt64( void ) const;

protected:
	public:
	CMultiplayer_Expresser * CreateExpresser( void );
protected:

	int		m_iCurrentConcept;
private:
	//---------------------------------
	CMultiplayer_Expresser		*m_pExpresser;

	float m_flConnectionTime;
	float m_flLastForcedChangeTeamTime;

	int m_iBalanceScore;	// a score used to determine which players are switched to balance the teams

	KeyValues	*m_pAchievementKV;
};

// ==========================================================================================
// game rules and teams (former :gamerules)
// ==========================================================================================

// This class has the data tables and gets the CGameRules data to the client.
class CGameRulesProxy : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CGameRulesProxy > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_GameRulesProxy", .base = false } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CGameRulesProxy, CBaseEntity );
	DECLARE_NETWORKCLASS();

	CGameRulesProxy();
	~CGameRulesProxy();

	// UNDONE: Is this correct, Mike?
	// Don't carry these across a transition, they are recreated.
	 int	ObjectCaps_Impl( void ) { return BaseClass::ObjectCaps_Impl() & ~FCAP_ACROSS_TRANSITION; }

	// ALWAYS transmit to all clients.
	 int UpdateTransmitState_Impl( void );

	// CGameRules chains its NetworkStateChanged calls to here, since this
	// is the actual entity that will send the data.
	static void NotifyNetworkStateChanged();

private:

	static CGameRulesProxy *s_pGameRulesProxy;
};

class CGameRules : public CMemZeroOnNew, public CAutoGameSystemPerFrame
{
public:
	DECLARE_CLASS_GAMEROOT( CGameRules, CAutoGameSystemPerFrame );

	char const * Name_Impl() { return "CGameRules"; }

	// Stuff shared between client and server.

	CGameRules(void);

	~CGameRules( void );

	bool Init_Impl();

	// Damage Queries - these need to be implemented by the various subclasses (single-player, multi-player, etc).
	// The queries represent queries against damage types and properties.
	bool Damage_IsTimeBased( int iDmgType );
	bool Damage_IsTimeBased_Impl( int iDmgType ) = delete;			// Damage types that are time-based.
	bool Damage_ShouldGibCorpse( int iDmgType );
	bool Damage_ShouldGibCorpse_Impl( int iDmgType ) = delete;		// Damage types that gib the corpse.
	bool Damage_ShowOnHUD( int iDmgType );
	bool Damage_ShowOnHUD_Impl( int iDmgType ) = delete;			// Damage types that have client HUD art.
	bool Damage_NoPhysicsForce( int iDmgType );
	bool Damage_NoPhysicsForce_Impl( int iDmgType ) = delete;		// Damage types that don't have to supply a physics force & position.
	bool Damage_ShouldNotBleed( int iDmgType );
	bool Damage_ShouldNotBleed_Impl( int iDmgType ) = delete;		// Damage types that don't make the player bleed.
	//Temp: These will go away once DamageTypes become enums.
	int Damage_GetTimeBased( void );
	int Damage_GetTimeBased_Impl( void ) = delete;				// Actual bit-fields.
	int Damage_GetShouldGibCorpse( void );
	int Damage_GetShouldGibCorpse_Impl( void ) = delete;
	int Damage_GetShowOnHud( void );
	int Damage_GetShowOnHud_Impl( void ) = delete;
	int Damage_GetNoPhysicsForce( void );
	int Damage_GetNoPhysicsForce_Impl( void ) = delete;
	int Damage_GetShouldNotBleed( void );
	int Damage_GetShouldNotBleed_Impl( void ) = delete;

// Ammo Definitions
	//CAmmoDef* GetAmmoDef();

	bool SwitchToNextBestWeapon( CBaseCombatCharacter *pPlayer, CBaseCombatWeapon *pCurrentWeapon );
	bool SwitchToNextBestWeapon_Impl( CBaseCombatCharacter *pPlayer, CBaseCombatWeapon *pCurrentWeapon ); // Switch to the next best weapon
	CBaseCombatWeapon * GetNextBestWeapon( CBaseCombatCharacter *pPlayer, CBaseCombatWeapon *pCurrentWeapon );
	CBaseCombatWeapon * GetNextBestWeapon_Impl( CBaseCombatCharacter *pPlayer, CBaseCombatWeapon *pCurrentWeapon ); // I can't use this weapon anymore, get me the next best one.
	bool ShouldCollide( int collisionGroup0, int collisionGroup1 );
	bool ShouldCollide_Impl( int collisionGroup0, int collisionGroup1 );

	int DefaultFOV( void );
	int DefaultFOV_Impl( void ) { return 90; }

	// This function is here for our CNetworkVars.
	inline void NetworkStateChanged()
	{
		// Forward the call to the entity that will send the data.
		CGameRulesProxy::NotifyNetworkStateChanged();
	}

	inline void NetworkStateChanged( void *pVar )
	{
		// Forward the call to the entity that will send the data.
		CGameRulesProxy::NotifyNetworkStateChanged();
	}

	// Get the view vectors for this mod.
	const CViewVectors* GetViewVectors() const;
	const CViewVectors* GetViewVectors_Impl() const;

// Damage rules for ammo types
	float GetAmmoDamage( CBaseEntity *pAttacker, CBaseEntity *pVictim, int nAmmoType );
	float GetDamageMultiplier( void ) { return 1.0f; }

// Functions to verify the single/multiplayer status of a game
	bool IsMultiplayer( void );
	bool IsMultiplayer_Impl( void ) = delete;// is this a multiplayer game? (either coop or deathmatch)

	const unsigned char * GetEncryptionKey();
	const unsigned char * GetEncryptionKey_Impl() { return nullptr; }

	bool InRoundRestart( void ) { return false; }

	bool CheckAchievementsEnabled( int iAchievementID ) { return true; }

	void RegisterScriptFunctions( void );
	void RegisterScriptFunctions_Impl( void ) { }

	void ClientCommandKeyValues( edict_t *pEntity, KeyValues *pKeyValues );
	void ClientCommandKeyValues_Impl( edict_t *pEntity, KeyValues *pKeyValues ) {}

	// IsConnectedUserInfoChangeAllowed allows to override FCVAR_NOT_CONNECTED rule when
	// player is on team spectator or team unassigned for example
	// Default and previous engine implementation will never allow FCVAR_NOT_CONNECTED cvars
	// to be changed while connected to a game server
	bool IsConnectedUserInfoChangeAllowed( CBasePlayer *pPlayer );
	bool IsConnectedUserInfoChangeAllowed_Impl( CBasePlayer *pPlayer ) { return false; }

	void GetTaggedConVarList( KeyValues *pCvarTagList );
	void GetTaggedConVarList_Impl( KeyValues *pCvarTagList ) {}

// CBaseEntity overrides.
public:

// Setup
	void OnBeginChangeLevel( const char *nextMapName, KeyValues *saveData ) {}	///< called just before a trigger_changelevel starts a changelevel

	// Called when game rules are destroyed by CWorld
	void LevelShutdown( void );
	void LevelShutdown_Impl( void ) {}

	void Precache( void );
	void Precache_Impl( void );

	void RefreshSkillData( bool forceUpdate );
	void RefreshSkillData_Impl( bool forceUpdate );// fill skill data struct with proper values

	// Called each frame. This just forwards the call to Think().
	void FrameUpdatePostEntityThink_Impl();

	void Think( void );
	void Think_Impl( void );		// GR_Think - runs every server frame, should handle any timer tasks, periodic events, etc.
	bool IsAllowedToSpawn( CBaseEntity *pEntity );
	bool IsAllowedToSpawn_Impl( CBaseEntity *pEntity ) = delete;  // Can this item spawn (eg NPCs don't spawn in deathmatch).

	// Called at the end of GameFrame (i.e. after all game logic has run this frame)
	void EndGameFrame( void );
	void EndGameFrame_Impl( void );

	bool IsSkillLevel( int iLevel ) { return GetSkillLevel() == iLevel; }
	int GetSkillLevel() { return g_iSkillLevel; }
	void OnSkillLevelChanged( int iNewLevel ) {}
	void SetSkillLevel( int iLevel );

	bool FAllowFlashlight( void );
	bool FAllowFlashlight_Impl( void ) = delete;// Are players allowed to switch on their flashlight?
	bool FShouldSwitchWeapon( CBasePlayer *pPlayer, CBaseCombatWeapon *pWeapon );
	bool FShouldSwitchWeapon_Impl( CBasePlayer *pPlayer, CBaseCombatWeapon *pWeapon ) = delete;// should the player switch to this weapon?

// Functions to verify the single/multiplayer status of a game
	bool IsDeathmatch( void );
	bool IsDeathmatch_Impl( void ) = delete;//is this a deathmatch game?
	bool IsTeamplay( void );
	bool IsTeamplay_Impl( void ) { return false; }// is this deathmatch game being played with team rules?
	bool IsCoOp( void );
	bool IsCoOp_Impl( void ) = delete;// is this a coop game?
	const char * GetGameDescription( void );
	const char * GetGameDescription_Impl( void ) { return "Half-Life 2"; }  // this is the game name that gets seen in the server browser

// Client connection/disconnection
	bool ClientConnected( edict_t *pEntity, const char *pszName, const char *pszAddress, char *reject, int maxrejectlen );
	bool ClientConnected_Impl( edict_t *pEntity, const char *pszName, const char *pszAddress, char *reject, int maxrejectlen ) = delete;// a client just connected to the server (player hasn't spawned yet)
	void InitHUD( CBasePlayer *pl );
	void InitHUD_Impl( CBasePlayer *pl ) = delete;		// the client dll is ready for updating
	void ClientDisconnected( edict_t *pClient );
	void ClientDisconnected_Impl( edict_t *pClient ) = delete;// a client just disconnected from the server
	bool ShouldTimeoutClient( int nUserID, float flTimeSinceLastReceived ) { return false; } // return true to disconnect client due to timeout (used to do stricter timeouts when the game is sure the client isn't loading a map)

// Client damage rules
	float FlPlayerFallDamage( CBasePlayer *pPlayer );
	float FlPlayerFallDamage_Impl( CBasePlayer *pPlayer ) = delete;// this client just hit the ground after a fall. How much damage?
	bool FPlayerCanTakeDamage( CBasePlayer *pPlayer, CBaseEntity *pAttacker );
	bool FPlayerCanTakeDamage_Impl( CBasePlayer *pPlayer, CBaseEntity *pAttacker ) {return true;}// can this player take damage from this attacker?
	bool ShouldAutoAim( CBasePlayer *pPlayer, edict_t *target );
	bool ShouldAutoAim_Impl( CBasePlayer *pPlayer, edict_t *target ) { return true; }
	float GetAutoAimScale( CBasePlayer *pPlayer ) { return 1.0f; }
	int GetAutoAimMode() { return AUTOAIM_ON; }

	bool ShouldUseRobustRadiusDamage(CBaseEntity *pEntity) { return false; }
	void RadiusDamage( const CTakeDamageInfo &info, const Vector &vecSrc, float flRadius, int iClassIgnore, CBaseEntity *pEntityIgnore );
	void RadiusDamage_Impl( const CTakeDamageInfo &info, const Vector &vecSrc, float flRadius, int iClassIgnore, CBaseEntity *pEntityIgnore );
	// Let the game rules specify if fall death should fade screen to black
	bool FlPlayerFallDeathDoesScreenFade( CBasePlayer *pl );
	bool FlPlayerFallDeathDoesScreenFade_Impl( CBasePlayer *pl ) { return true; }

	bool AllowDamage( CBaseEntity *pVictim, const CTakeDamageInfo &info );
	bool AllowDamage_Impl( CBaseEntity *pVictim, const CTakeDamageInfo &info ) = delete;

// Client spawn/respawn control
	void PlayerSpawn( CBasePlayer *pPlayer );
	void PlayerSpawn_Impl( CBasePlayer *pPlayer ) = delete;// called by CBasePlayer::Spawn just before releasing player into the game
	void PlayerThink( CBasePlayer *pPlayer );
	void PlayerThink_Impl( CBasePlayer *pPlayer ) = delete; // called by CBasePlayer::PreThink every frame, before physics are run and after keys are accepted
	bool FPlayerCanRespawn( CBasePlayer *pPlayer );
	bool FPlayerCanRespawn_Impl( CBasePlayer *pPlayer ) = delete;// is this player allowed to respawn now?
	float FlPlayerSpawnTime( CBasePlayer *pPlayer );
	float FlPlayerSpawnTime_Impl( CBasePlayer *pPlayer ) = delete;// When in the future will this player be able to spawn?
	CBaseEntity * GetPlayerSpawnSpot( CBasePlayer *pPlayer );
	CBaseEntity * GetPlayerSpawnSpot_Impl( CBasePlayer *pPlayer );// Place this player on their spawnspot and face them the proper direction.
	bool IsSpawnPointValid( CBaseEntity *pSpot, CBasePlayer *pPlayer );
	bool IsSpawnPointValid_Impl( CBaseEntity *pSpot, CBasePlayer *pPlayer );

	bool AllowAutoTargetCrosshair( void );
	bool AllowAutoTargetCrosshair_Impl( void ) { return true; }
	bool ClientCommand( CBaseEntity *pEdict, const CCommand &args );
	bool ClientCommand_Impl( CBaseEntity *pEdict, const CCommand &args );  // handles the user commands;  returns true if command handled properly
	void ClientSettingsChanged( CBasePlayer *pPlayer );
	void ClientSettingsChanged_Impl( CBasePlayer *pPlayer );		 // the player has changed cvars

	bool CanClientCustomizeOwnIdentity();
	bool CanClientCustomizeOwnIdentity_Impl() { return true; }

// Client kills/scoring
	int IPointsForKill( CBasePlayer *pAttacker, CBasePlayer *pKilled );
	int IPointsForKill_Impl( CBasePlayer *pAttacker, CBasePlayer *pKilled ) = delete;// how many points do I award whoever kills this player?
	void PlayerKilled( CBasePlayer *pVictim, const CTakeDamageInfo &info );
	void PlayerKilled_Impl( CBasePlayer *pVictim, const CTakeDamageInfo &info ) = delete;// Called each time a player dies
	void DeathNotice( CBasePlayer *pVictim, const CTakeDamageInfo &info );
	void DeathNotice_Impl( CBasePlayer *pVictim, const CTakeDamageInfo &info ) = delete;// Call this from within a GameRules class to report an obituary.
	const char * GetDamageCustomString( const CTakeDamageInfo &info ) { return nullptr; }

	bool IgnorePlayerKillCommand( void ) const;
	bool IgnorePlayerKillCommand_Impl( void ) const { return false; }

// Weapon Damage
	// Determines how much damage Player's attacks inflict, based on skill level.
	float AdjustPlayerDamageInflicted( float damage ) { return damage; }
	void AdjustPlayerDamageTaken( CTakeDamageInfo *pInfo ) {} // Base class does nothing.

// Weapon retrieval
	bool CanHavePlayerItem( CBasePlayer *pPlayer, CBaseCombatWeapon *pWeapon );
	bool CanHavePlayerItem_Impl( CBasePlayer *pPlayer, CBaseCombatWeapon *pWeapon );// The player is touching an CBaseCombatWeapon, do I give it to him?

// Weapon spawn/respawn control
	int WeaponShouldRespawn( CBaseCombatWeapon *pWeapon );
	int WeaponShouldRespawn_Impl( CBaseCombatWeapon *pWeapon ) = delete;// should this weapon respawn?
	float FlWeaponRespawnTime( CBaseCombatWeapon *pWeapon );
	float FlWeaponRespawnTime_Impl( CBaseCombatWeapon *pWeapon ) = delete;// when may this weapon respawn?
	float FlWeaponTryRespawn( CBaseCombatWeapon *pWeapon );
	float FlWeaponTryRespawn_Impl( CBaseCombatWeapon *pWeapon ) = delete; // can i respawn now,  and if not, when should i try again?
	Vector VecWeaponRespawnSpot( CBaseCombatWeapon *pWeapon );
	Vector VecWeaponRespawnSpot_Impl( CBaseCombatWeapon *pWeapon ) = delete;// where in the world should this weapon respawn?

// Item retrieval
	bool CanHaveItem( CBasePlayer *pPlayer, CItem *pItem );
	bool CanHaveItem_Impl( CBasePlayer *pPlayer, CItem *pItem ) = delete;// is this player allowed to take this item?
	void PlayerGotItem( CBasePlayer *pPlayer, CItem *pItem );
	void PlayerGotItem_Impl( CBasePlayer *pPlayer, CItem *pItem ) = delete;// call each time a player picks up an item (battery, healthkit)

// Item spawn/respawn control
	int ItemShouldRespawn( CItem *pItem );
	int ItemShouldRespawn_Impl( CItem *pItem ) = delete;// Should this item respawn?
	float FlItemRespawnTime( CItem *pItem );
	float FlItemRespawnTime_Impl( CItem *pItem ) = delete;// when may this item respawn?
	Vector VecItemRespawnSpot( CItem *pItem );
	Vector VecItemRespawnSpot_Impl( CItem *pItem ) = delete;// where in the world should this item respawn?
	QAngle VecItemRespawnAngles( CItem *pItem );
	QAngle VecItemRespawnAngles_Impl( CItem *pItem ) = delete;// what angles should this item use when respawing?

// Ammo retrieval
	bool CanHaveAmmo( CBaseCombatCharacter *pPlayer, int iAmmoIndex ); // can this player take more of this ammo?
	bool CanHaveAmmo( CBaseCombatCharacter *pPlayer, const char *szName );
	void PlayerGotAmmo( CBaseCombatCharacter *pPlayer, char *szName, int iCount );
	void PlayerGotAmmo_Impl( CBaseCombatCharacter *pPlayer, char *szName, int iCount ) = delete;// called each time a player picks up some ammo in the world
	float GetAmmoQuantityScale( int iAmmoIndex ) { return 1.0f; }

// AI Definitions
	void InitDefaultAIRelationships( void );
	void InitDefaultAIRelationships_Impl( void ) { return; }
	const char* AIClassText(int classType);
	const char* AIClassText_Impl(int classType) { return nullptr; }
	int NumEntityClasses() const { return LAST_SHARED_ENTITY_CLASS; }
	int NumFactions() const { return LAST_SHARED_FACTION; }

// Healthcharger respawn control
	float FlHealthChargerRechargeTime( void );
	float FlHealthChargerRechargeTime_Impl( void ) = delete;// how long until a depleted HealthCharger recharges itself?
	float FlHEVChargerRechargeTime( void );
	float FlHEVChargerRechargeTime_Impl( void ) { return 0; }// how long until a depleted HealthCharger recharges itself?

// What happens to a dead player's weapons
	int DeadPlayerWeapons( CBasePlayer *pPlayer );
	int DeadPlayerWeapons_Impl( CBasePlayer *pPlayer ) = delete;// what do I do with a player's weapons when he's killed?

// What happens to a dead player's ammo
	int DeadPlayerAmmo( CBasePlayer *pPlayer );
	int DeadPlayerAmmo_Impl( CBasePlayer *pPlayer ) = delete;// Do I drop ammo when the player dies? How much?

// Teamplay stuff
	int PlayerRelationship( CBaseEntity *pPlayer, CBaseEntity *pTarget );
	int PlayerRelationship_Impl( CBaseEntity *pPlayer, CBaseEntity *pTarget ) = delete;// What is the player's relationship with this entity?
	bool PlayerCanHearChat( CBasePlayer *pListener, CBasePlayer *pSpeaker, bool bTeamOnly );
	bool PlayerCanHearChat_Impl( CBasePlayer *pListener, CBasePlayer *pSpeaker, bool bTeamOnly ) = delete;
	void CheckChatText( CBasePlayer *pPlayer, char *pText ) { return; }

	int GetTeamIndex( const char *pTeamName );
	int GetTeamIndex_Impl( const char *pTeamName ) { return -1; }
	const char * GetIndexedTeamName( int teamIndex );
	const char * GetIndexedTeamName_Impl( int teamIndex ) { return ""; }
	bool IsValidTeam( const char *pTeamName );
	bool IsValidTeam_Impl( const char *pTeamName ) { return true; }
	void ChangePlayerTeam( CBasePlayer *pPlayer, const char *pTeamName, bool bKill, bool bGib );
	void ChangePlayerTeam_Impl( CBasePlayer *pPlayer, const char *pTeamName, bool bKill, bool bGib ) {}
	const char * SetDefaultPlayerTeam( CBasePlayer *pPlayer );
	const char * SetDefaultPlayerTeam_Impl( CBasePlayer *pPlayer ) { return ""; }
	void UpdateClientData( CBasePlayer *pPlayer );
	void UpdateClientData_Impl( CBasePlayer *pPlayer ) { }
	bool IsTeamChangeSilent( CBasePlayer *pPlayer, int iTeamNum, bool bAutoTeam, bool bSilent );
	bool IsTeamChangeSilent_Impl( CBasePlayer *pPlayer, int iTeamNum, bool bAutoTeam, bool bSilent ) { return bSilent; }

// Sounds
	bool PlayTextureSounds( void );
	bool PlayTextureSounds_Impl( void ) { return true; }
	bool PlayFootstepSounds( CBasePlayer *pl );
	bool PlayFootstepSounds_Impl( CBasePlayer *pl ) { return true; }
	bool AllowSoundscapes( void ) { return true; }

// NPCs
	bool FAllowNPCs( void );
	bool FAllowNPCs_Impl( void ) = delete;//are NPCs allowed

	// Immediately end a multiplayer game
	void EndMultiplayerGame( void );
	void EndMultiplayerGame_Impl( void ) {}

	// trace line rules
	float WeaponTraceEntity( CBaseEntity *pEntity, const Vector &vecStart, const Vector &vecEnd, unsigned int mask, trace_t *ptr );

	// Setup g_pPlayerResource (some mods use a different entity type here).
	void CreateStandardEntities();
	void CreateStandardEntities_Impl();

	// Team name, etc shown in chat and dedicated server console
	const char * GetChatPrefix( bool bTeamOnly, CBasePlayer *pPlayer );
	const char * GetChatPrefix_Impl( bool bTeamOnly, CBasePlayer *pPlayer );

	// Location name shown in chat
	const char * GetChatLocation( bool bTeamOnly, CBasePlayer *pPlayer );
	const char * GetChatLocation_Impl( bool bTeamOnly, CBasePlayer *pPlayer ) { return nullptr; }

	// VGUI format string for chat, if desired
	const char * GetChatFormat( bool bTeamOnly, CBasePlayer *pPlayer );
	const char * GetChatFormat_Impl( bool bTeamOnly, CBasePlayer *pPlayer ) { return nullptr; }

	// Whether props that are on fire should get a DLIGHT.
	bool ShouldBurningPropsEmitLight() { return false; }

	bool CanEntityBeUsePushed( CBaseEntity *pEnt ) { return true; }

	void CreateCustomNetworkStringTables( void ) { }

	// Game Achievements (server version)
	void MarkAchievement( IRecipientFilter& filter, char const *pchAchievementName );

	void ResetMapCycleTimeStamp( void );
	void ResetMapCycleTimeStamp_Impl( void ) { return; }

	void OnNavMeshLoad( void ) { return; }

	edict_t * DoFindClientInPVS( edict_t *pEdict, unsigned char *pvs, unsigned pvssize );

	const char * GetGameTypeName( void ) { return nullptr; }
	int GetGameType( void ) { return 0; }

	bool ForceSplitScreenPlayersOnToSameTeam();
	bool ForceSplitScreenPlayersOnToSameTeam_Impl() { return true; }

	bool IsTopDown() { return false; }
	const QAngle& GetTopDownMovementAxis() { return vec3_angle; }

	// Assume the game doesn't care
	int GetMaxHumanPlayers() const;
	int GetMaxHumanPlayers_Impl() const { return -1; }
};


//-----------------------------------------------------------------------------
// Gets us at the game rules
//-----------------------------------------------------------------------------

extern CGameRules *g_pGameRules;

// Deletes g_pGameRules as the class of its kind (CGameRules has no virtual destructor) and clears it.
void DestroyGameRules();

inline CGameRules* GameRules()
{
	return g_pGameRules;
}

//=========================================================
// CMultiplayRules - rules for the basic half life multiplayer
// competition
//=========================================================
class CMultiplayRules : public CGameRules
{
public:
	DECLARE_CLASS( CMultiplayRules, CGameRules );

// Functions to verify the single/multiplayer status of a game
	bool IsMultiplayer_Impl( void );

	// Damage query implementations.
	bool	Damage_IsTimeBased_Impl( int iDmgType );			// Damage types that are time-based.
	bool	Damage_ShouldGibCorpse_Impl( int iDmgType );		// Damage types that gib the corpse.
	bool	Damage_ShowOnHUD_Impl( int iDmgType );				// Damage types that have client HUD art.
	bool	Damage_NoPhysicsForce_Impl( int iDmgType );		// Damage types that don't have to supply a physics force & position.
	bool	Damage_ShouldNotBleed_Impl( int iDmgType );			// Damage types that don't make the player bleed.
	// TEMP: These will go away once DamageTypes become enums.
	int		Damage_GetTimeBased_Impl( void );
	int		Damage_GetShouldGibCorpse_Impl( void );
	int		Damage_GetShowOnHud_Impl( void );
	int		Damage_GetNoPhysicsForce_Impl( void );
	int		Damage_GetShouldNotBleed_Impl( void );

	CMultiplayRules();
	~CMultiplayRules() {}

	void LoadVoiceCommandScript( void );

// GR_Think
	void Think_Impl( void );
	void RefreshSkillData_Impl( bool forceUpdate );
	bool IsAllowedToSpawn_Impl( CBaseEntity *pEntity );
	bool FAllowFlashlight_Impl( void );

	bool FShouldSwitchWeapon_Impl( CBasePlayer *pPlayer, CBaseCombatWeapon *pWeapon );
	CBaseCombatWeapon *GetNextBestWeapon_Impl( CBaseCombatCharacter *pPlayer, CBaseCombatWeapon *pCurrentWeapon );
	bool SwitchToNextBestWeapon_Impl( CBaseCombatCharacter *pPlayer, CBaseCombatWeapon *pCurrentWeapon );

// Functions to verify the single/multiplayer status of a game
	bool IsDeathmatch_Impl( void );
	bool IsCoOp_Impl( void );

// Client connection/disconnection
	// If ClientConnected returns false, the connection is rejected and the user is provided the reason specified in
	//  svRejectReason
	// Only the client's name and remote address are provided to the dll for verification.
	bool ClientConnected_Impl( edict_t *pEntity, const char *pszName, const char *pszAddress, char *reject, int maxrejectlen );
	void InitHUD_Impl( CBasePlayer *pl );		// the client dll is ready for updating
	void ClientDisconnected_Impl( edict_t *pClient );

// Client damage rules
	float FlPlayerFallDamage_Impl( CBasePlayer *pPlayer );
	bool  FPlayerCanTakeDamage_Impl( CBasePlayer *pPlayer, CBaseEntity *pAttacker );
	bool AllowDamage_Impl( CBaseEntity *pVictim, const CTakeDamageInfo &info );

// Client spawn/respawn control
	void PlayerSpawn_Impl( CBasePlayer *pPlayer );
	void PlayerThink_Impl( CBasePlayer *pPlayer );
	bool FPlayerCanRespawn_Impl( CBasePlayer *pPlayer );
	float FlPlayerSpawnTime_Impl( CBasePlayer *pPlayer );
	CBaseEntity *GetPlayerSpawnSpot_Impl( CBasePlayer *pPlayer );

	bool AllowAutoTargetCrosshair_Impl( void );

// Client kills/scoring
	int IPointsForKill_Impl( CBasePlayer *pAttacker, CBasePlayer *pKilled );
	void PlayerKilled_Impl( CBasePlayer *pVictim, const CTakeDamageInfo &info );
	void DeathNotice_Impl( CBasePlayer *pVictim, const CTakeDamageInfo &info );
	CBasePlayer *GetDeathScorer( CBaseEntity *pKiller, CBaseEntity *pInflictor );									// old version of method - kept for backward compat
	CBasePlayer * GetDeathScorer( CBaseEntity *pKiller, CBaseEntity *pInflictor, CBaseEntity *pVictim );		// new version of method

// Weapon retrieval
	bool CanHavePlayerItem_Impl( CBasePlayer *pPlayer, CBaseCombatWeapon *pWeapon );// The player is touching an CBaseCombatWeapon, do I give it to him?

// Weapon spawn/respawn control
	int WeaponShouldRespawn_Impl( CBaseCombatWeapon *pWeapon );
	float FlWeaponRespawnTime_Impl( CBaseCombatWeapon *pWeapon );
	float FlWeaponTryRespawn_Impl( CBaseCombatWeapon *pWeapon );
	Vector VecWeaponRespawnSpot_Impl( CBaseCombatWeapon *pWeapon );

// Item retrieval
	bool CanHaveItem_Impl( CBasePlayer *pPlayer, CItem *pItem );
	void PlayerGotItem_Impl( CBasePlayer *pPlayer, CItem *pItem );

// Item spawn/respawn control
	int ItemShouldRespawn_Impl( CItem *pItem );
	float FlItemRespawnTime_Impl( CItem *pItem );
	Vector VecItemRespawnSpot_Impl( CItem *pItem );
	QAngle VecItemRespawnAngles_Impl( CItem *pItem );

// Ammo retrieval
	void PlayerGotAmmo_Impl( CBaseCombatCharacter *pPlayer, char *szName, int iCount );

// Healthcharger respawn control
	float FlHealthChargerRechargeTime_Impl( void );
	float FlHEVChargerRechargeTime_Impl( void );

// What happens to a dead player's weapons
	int DeadPlayerWeapons_Impl( CBasePlayer *pPlayer );

// What happens to a dead player's ammo
	int DeadPlayerAmmo_Impl( CBasePlayer *pPlayer );

// Teamplay stuff
	int PlayerRelationship_Impl( CBaseEntity *pPlayer, CBaseEntity *pTarget );
	bool PlayerCanHearChat_Impl( CBasePlayer *pListener, CBasePlayer *pSpeaker, bool bTeamOnly );

	bool PlayTextureSounds_Impl( void ) { return false; }
	bool PlayFootstepSounds_Impl( CBasePlayer *pl );

// NPCs
	bool FAllowNPCs_Impl( void );

	// Immediately end a multiplayer game
	void EndMultiplayerGame_Impl( void ) { GoToIntermission(); }

// Voice commands
	bool ClientCommand_Impl( CBaseEntity *pEdict, const CCommand &args );
	VoiceCommandMenuItem_t * VoiceCommand( CBaseMultiplayerPlayer *pPlayer, int iMenu, int iItem );

// Bugbait report
	bool IsLoadingBugBaitReport( void );

	void ResetMapCycleTimeStamp_Impl( void ){ m_nMapCycleTimeStamp = 0; }

	void HandleTimeLimitChange( void ) { return; }

	void IncrementMapCycleIndex();

	void HaveAllPlayersSpeakConceptIfAllowed( int iConcept );

	void GetTaggedConVarList_Impl( KeyValues *pCvarTagList );

	void SkipNextMapInCycle();

	float GetIntermissionStartTime() const { return m_flIntermissionStartTime; }

	bool OnReplayPrompt( CBasePlayer *pVictim, CBasePlayer *pScorer );
	bool OnReplayPrompt_Impl( CBasePlayer *pVictim, CBasePlayer *pScorer );
protected:
	public:
	bool UseSuicidePenalty() { return true; }
protected:		// apply point penalty for suicide?
	public:
	void GetNextLevelName( char *szNextMap, int bufsize, bool bRandom = false );
protected:
	public:
	void ChangeLevel( void );
protected:
	public:
	void GoToIntermission( void );
protected:
	float GetIntermissionDuration() const;
	float m_flIntermissionStartTime;
	static int m_nMapCycleTimeStamp;
	static int m_nMapCycleindex;
	static std::vector< std::string > m_MapList;
	const char* m_szNextLevelName;

	private:
		std::vector< std::vector< VoiceCommandMenuItem_t > > m_VoiceCommandMenus;

};

class CTeam : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CTeam > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_Team", .base = false } ]]
	[[= ks::reflect::BareArray<"player_array_element", "\"player_array\"", MAX_PLAYERS, 0, 4,
	ks::reflect::Net{ .bits = 10, .flags = SPROP_UNSIGNED },
	SendProxy_PlayerList, SendProxyArrayLength_PlayerArray>{} ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CTeam, CBaseEntity );
public:
	CTeam( void );
	~CTeam( void );

	DECLARE_SERVERCLASS();

	void Precache_Impl( void ) { return; };

	void Think_Impl( void );
	int  UpdateTransmitState_Impl( void );

	//-----------------------------------------------------------------------------
	// Initialization
	//-----------------------------------------------------------------------------
	void Init( const char *pName, int iNumber );
	void Init_Impl( const char *pName, int iNumber );

	//-----------------------------------------------------------------------------
	// Data Handling
	//-----------------------------------------------------------------------------
	int GetTeamNumber( void ) const;
	void SetName( const char *pName );
	const char * GetName( void );
	const char * GetName_Impl( void );
	void UpdateClientData( CBasePlayer *pPlayer );
	void UpdateClientData_Impl( CBasePlayer *pPlayer );
	int ShouldTransmitToPlayer( CBasePlayer* pRecipient, CBaseEntity* pEntity );
	void SetClanName( const char *pName );
	const char * GetClanName( void );
	void SetClanID( uint32 iClanID );
	uint32 GetClanID( void );
	void SetFlagImageString( const char *pName );
	const char * GetFlagImageString( void );
	void SetLogoImageString( const char *pName );
	const char * GetLogoImageString( void );
	void SetNumMapVictories( int numVictories );

	//-----------------------------------------------------------------------------
	// Spawnpoints
	//-----------------------------------------------------------------------------
	void InitializeSpawnpoints( void );
	void AddSpawnpoint( CTeamSpawnPoint *pSpawnpoint );
	void RemoveSpawnpoint( CTeamSpawnPoint *pSpawnpoint );
	CBaseEntity * SpawnPlayer( CBasePlayer *pPlayer );

	//-----------------------------------------------------------------------------
	// Players
	//-----------------------------------------------------------------------------
	void InitializePlayers( void );
	void AddPlayer( CBasePlayer *pPlayer );
	void AddPlayer_Impl( CBasePlayer *pPlayer );
	void RemovePlayer( CBasePlayer *pPlayer );
	void RemovePlayer_Impl( CBasePlayer *pPlayer );
	int GetNumPlayers( void );
	CBasePlayer * GetPlayer( int iIndex );
	static int TeamGGSortFunction( CCSPlayer* const *entry1, CCSPlayer* const *entry2 );
	void DetermineGGLeaderAndSort( void );
	int GetGGLeader( int nTeam );

	//-----------------------------------------------------------------------------
	// Scoring
	//-----------------------------------------------------------------------------
	void AddScore( int score ) { m_scoreTotal += score; }
	void AddScoreFirstHalf( int score ) { m_scoreFirstHalf += score; }
	void AddScoreSecondHalf( int score ) { m_scoreSecondHalf += score; }
	void AddScoreOvertime( int score ) { m_scoreOvertime += score; }

	void SetScore( int score ) { m_scoreTotal = score; }
	void SetScoreFirstHalf( int score ) { m_scoreFirstHalf = score; }
	void SetScoreSecondHalf( int score ) { m_scoreSecondHalf = score; }
	void SetScoreOvertime( int score ) { m_scoreOvertime = score; }

	int GetScore( void ) { return m_scoreTotal; }
	int GetScoreFirstHalf( void ) { return m_scoreFirstHalf; }
	int GetScoreSecondHalf( void ) { return m_scoreSecondHalf; }
	int GetScoreOvertime( void ) { return m_scoreOvertime; }

	void ResetScores( void );
	void ResetTeamLeaders( void );

	void MarkSurrendered() { m_bSurrendered = 1; }

	void AwardAchievement( int iAchievement );

	int GetAliveMembers( void );

	int GetBotMembers( std::vector< class CCSBot* > *pOutVecBots = nullptr );
	int GetHumanMembers( std::vector< class CCSPlayer* > *pOutVecPlayers = nullptr );

	float m_flLastPlayerSortTime;
	static int m_nStaticGGLeader_CT;
	static int m_nStaticGGLeader_T;

	int m_nLastGGLeader_CT;
	int m_nLastGGLeader_T;

public:
	std::vector< CTeamSpawnPoint * > m_aSpawnPoints;
	std::vector< CBasePlayer * >		m_aPlayers;

	// Data
	[[= ks::reflect::Net{} ]] ks::net::string< MAX_TEAM_NAME_LENGTH > m_szTeamname{ this };
	[[= ks::reflect::Net{} ]] ks::net::string< MAX_TEAM_NAME_LENGTH > m_szClanTeamname{ this };
	[[= ks::reflect::Net{} ]] ks::net::string< MAX_TEAM_FLAG_ICON_LENGTH > m_szTeamFlagImage{ this };
	[[= ks::reflect::Net{} ]] ks::net::string< MAX_TEAM_LOGO_ICON_LENGTH > m_szTeamLogoImage{ this };
	[[= ks::reflect::Net{} ]] ks::net::string< MAX_PATH > m_szTeamMatchStat{ this };
	[[= ks::reflect::Net{ .bits = 4, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_numMapVictories{ this };
	[[= ks::reflect::Net{ .bits = 32, .flags = SPROP_UNSIGNED } ]] ks::net::var< uint32 > m_iClanID{ this };
	[[= ks::reflect::Net{ .bits = 0 } ]] ks::net::var< int > m_bSurrendered{ this };
	[[= ks::reflect::Net{ .bits = 0 } ]] ks::net::var< int > m_scoreTotal{ this };
	[[= ks::reflect::Net{ .bits = 0 } ]] ks::net::var< int > m_scoreFirstHalf{ this };
	[[= ks::reflect::Net{ .bits = 0 } ]] ks::net::var< int > m_scoreSecondHalf{ this };
	[[= ks::reflect::Net{ .bits = 0 } ]] ks::net::var< int > m_scoreOvertime{ this };
	int		m_iDeaths;

	[[= ks::reflect::Net{ .bits = 0 } ]] ks::net::var< int > m_nGGLeaderEntIndex_CT{ this };
	[[= ks::reflect::Net{ .bits = 0 } ]] ks::net::var< int > m_nGGLeaderEntIndex_T{ this };
	bool	m_bGGHasLeader_CT;
	bool	m_bGGHasLeader_T;

	// Spawnpoints
	int		m_iLastSpawn;		// Index of the last spawnpoint used

	[[= ks::reflect::Net{ .bits = 5 } ]] ks::net::var< int > m_iTeamNum{ this };			// Which team is this?
};





// Purpose: Team spawnpoint entity


//-----------------------------------------------------------------------------
// Purpose: points at which the player can spawn, restricted by team
//-----------------------------------------------------------------------------
class CTeamSpawnPoint : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CTeamSpawnPoint > m_kindStamp{ this };
public:
	DECLARE_CLASS( CTeamSpawnPoint, CPointEntity );

	void	Activate_Impl( void );
	bool IsValid( CBasePlayer *pPlayer );

	[[= ks::reflect::Key{ .name = "OnPlayerSpawn" } ]] COutputEvent m_OnPlayerSpawn;

protected:
	[[= ks::reflect::Key{ .name = "StartDisabled" } ]] int		m_iDisabled;

	// Input handlers
	[[= ks::reflect::Input{ .name = "Enable", .type = FIELD_VOID } ]] void InputEnable( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Disable", .type = FIELD_VOID } ]] void InputDisable( inputdata_t &inputdata );

	DECLARE_DATADESC();
};

class CTeamplayRules : public CMultiplayRules
{
public:
	DECLARE_CLASS( CTeamplayRules, CMultiplayRules );

	// Return the value of this player towards capturing a point
	int GetCaptureValueForPlayer( CBasePlayer *pPlayer ) { return 1; }
	bool TeamMayCapturePoint( int iTeam, int iPointIndex ) { return true; }
	bool PlayerMayCapturePoint( CBasePlayer *pPlayer, int iPointIndex, char *pszReason = nullptr, int iMaxReasonLength = 0 ) { return true; }
	bool PlayerMayBlockPoint( CBasePlayer *pPlayer, int iPointIndex, char *pszReason = nullptr, int iMaxReasonLength = 0 ) { return false; }

	// Return false if players aren't allowed to cap points at this time (i.e. in WaitingForPlayers)
	bool PointsMayBeCaptured( void ) { return true; }
	void SetLastCapPointChanged( int iIndex ) { return; }

	CTeamplayRules();
	~CTeamplayRules() {};

	void Precache_Impl( void );

	bool ClientCommand_Impl( CBaseEntity *pEdict, const CCommand &args );
	void ClientSettingsChanged_Impl( CBasePlayer *pPlayer );
	bool IsTeamplay_Impl( void );
	bool FPlayerCanTakeDamage_Impl( CBasePlayer *pPlayer, CBaseEntity *pAttacker );
	int PlayerRelationship_Impl( CBaseEntity *pPlayer, CBaseEntity *pTarget );
	bool PlayerCanHearChat_Impl( CBasePlayer *pListener, CBasePlayer *pSpeaker, bool bTeamOnly );
	bool ShouldAutoAim_Impl( CBasePlayer *pPlayer, edict_t *target );
	int IPointsForKill_Impl( CBasePlayer *pAttacker, CBasePlayer *pKilled );
	void InitHUD_Impl( CBasePlayer *pl );
	void DeathNotice_Impl( CBasePlayer *pVictim, const CTakeDamageInfo &info );
	const char *GetGameDescription_Impl( void ) { return "Teamplay"; }  // this is the game name that gets seen in the server browser
	void PlayerKilled_Impl( CBasePlayer *pVictim, const CTakeDamageInfo &info );
	void Think_Impl ( void );
	int GetTeamIndex_Impl( const char *pTeamName );
	const char *GetIndexedTeamName_Impl( int teamIndex );
	bool IsValidTeam_Impl( const char *pTeamName );
	const char *SetDefaultPlayerTeam_Impl( CBasePlayer *pPlayer );
	void ChangePlayerTeam_Impl( CBasePlayer *pPlayer, const char *pTeamName, bool bKill, bool bGib );
	void ClientDisconnected_Impl( edict_t *pClient );
	bool TimerMayExpire( void ) { return true; }

	// A game has been won by the specified team
	void SetWinningTeam( int team, int iWinReason, bool bForceMapReset = true, bool bSwitchTeams = false, bool bDontAddScore = false ) { return; }
	void SetStalemate( int iReason, bool bForceMapReset = true, bool bSwitchTeams = false ) { return; }

	// Used to determine if all players should switch teams
	void SetSwitchTeams( bool bSwitch ) { m_bSwitchTeams = bSwitch; }
	bool ShouldSwitchTeams( void ) { return m_bSwitchTeams; }
	void HandleSwitchTeams( void ) { return; }

	// Used to determine if we should scramble the teams
	void SetScrambleTeams( bool bScramble ) { m_bScrambleTeams = bScramble; }
	bool ShouldScrambleTeams( void ) { return m_bScrambleTeams; }
	void HandleScrambleTeams( void );
	void HandleScrambleTeams_Impl( void ) { return; }

protected:
	bool m_DisableDeathMessages;

private:
	void RecountTeams( void );
	const char *TeamWithFewestPlayers( void );

	bool m_DisableDeathPenalty;
	bool m_teamLimit;				// This means the server set only some teams as valid
	char m_szTeamList[TEAMPLAY_TEAMLISTLENGTH];
	bool m_bSwitchTeams;
	bool m_bScrambleTeams;

};

class CBaseIssue	// Abstract base class for all things-that-can-be-voted-on.
{
public:
	CBaseIssue( const char *typeString, CVoteController *pVoteController );
	// The most-derived issue class (IssueKinds, cs_gamerules.cpp), set by NewTeamIssue/NewGlobalIssue.
	std::uint16_t m_kind = std::numeric_limits< std::uint16_t >::max();	// ks::kNoKind until set: dispatch traps on it
	~CBaseIssue();
	// Deletes an issue as the class of its kind (the destructor is not virtual).
	static void Destroy( CBaseIssue *pIssue );
	const char			*GetTypeString( void );						// Connection between console command and specific type of issue
	const char * GetDetailsString(  );
	const char	*GetDetailsString_Impl();
	void		SetIssueDetails( const char *pszDetails );	// We need to know the details part of the con command for later
	void OnVoteFailed( void );
	void		OnVoteFailed_Impl( void );						// The moment the vote fails, also has some time for feedback before the window goes away
	void OnVoteStarted( void );
	void		OnVoteStarted_Impl( void ) {}					// Called as soon as the vote starts
	bool IsEnabled( void );
	bool		IsEnabled_Impl( void ) { return false; }			// Query the issue to see if it's enabled
	bool IsEnabledInQueuedMatchmaking( void );
	bool		IsEnabledInQueuedMatchmaking_Impl( void ) { return false; } // Query if the issue is supported in queued matchmaking mode
	bool IsEnabledDuringWarmup( void );
	bool		IsEnabledDuringWarmup_Impl( void )		{ return false; } // Can this vote be called during warmup?
	float GetCommandDelay( void );
	float		GetCommandDelay_Impl( void );
	bool ShouldIgnoreCreationTimer( void );
	bool		ShouldIgnoreCreationTimer_Impl( void ) { return false; }	// should this issue ignore sv_vote_creation_timer that prevents spamming callvotes?
	bool CanTeamCallVote( int iTeam ) const;
	bool		CanTeamCallVote_Impl( int iTeam ) const;			// Can someone on the given team call this vote?
	bool CanCallVote( int iEntIndex, const char *pszCommand, const char *pszDetails, vote_create_failed_t &nFailCode, int &nTime );
	bool		CanCallVote_Impl( int iEntIndex, const char *pszCommand, const char *pszDetails, vote_create_failed_t &nFailCode, int &nTime ); // Can this guy hold a vote on this issue?
	bool IsAllyRestrictedVote( void );
	bool		IsAllyRestrictedVote_Impl( void );				// Can only members of the same team vote on this?
	bool IsUnanimousVoteToPass( void );
	bool		IsUnanimousVoteToPass_Impl( void ) {return false; }	// Requires all potential voters to pass
	bool IsVoteCallExclusiveToSpectators( void );
	bool		IsVoteCallExclusiveToSpectators_Impl( void ) { return false; }		// Whether only spectators can call the vote
	int GetVotesRequiredToPass( void );
	int			GetVotesRequiredToPass_Impl( void );					// how many votes are required to pass
	const char * GetDisplayString( void );
	const char *GetDisplayString_Impl( void ) = delete;				// The string that will be passed to the client for display
	const char * GetOtherTeamDisplayString( void );
	const char *GetOtherTeamDisplayString_Impl( void ) = delete;				// The string that will be passed to the client for a vote being cast by the other team
	void ExecuteCommand( void );
	void		ExecuteCommand_Impl( void ) = delete;					// Where the magic happens.  Do your thing.
	void ListIssueDetails( CBasePlayer *pForWhom );
	void		ListIssueDetails_Impl( CBasePlayer *pForWhom ) = delete;	// Someone would like to know all your valid details
	const char * GetVotePassedString( void );
	const char *GetVotePassedString_Impl( void );				// Get the string an issue would like to display when it passes.
	int			CountPotentialVoters( void );
	int GetNumberVoteOptions( void );
	int			GetNumberVoteOptions_Impl( void );				// How many choices this vote will have.  i.e. Returns 2 on a Yes/No issue (the default).
	bool IsYesNoVote( void );
	bool		IsYesNoVote_Impl( void );
	void		SetYesNoVoteCount( int iNumYesVotes, int iNumNoVotes, int iNumPotentialVotes );
	bool		GetVoteOptions( std::vector< const char* > &vecNames );	// We use this to generate options for voting
	int GetVoteIssue( void );
	int			GetVoteIssue_Impl( void ) { return VOTEISSUE_UNDEFINED; }
	float GetFailedVoteLockOutTime( void );
	float		GetFailedVoteLockOutTime_Impl( void );			// How long to wait before a failed vote can be resubmitted.
	vote_create_failed_t MakeVoteFailErrorCodeForClients( vote_create_failed_t eDefaultFailCode );
	vote_create_failed_t MakeVoteFailErrorCodeForClients_Impl( vote_create_failed_t eDefaultFailCode ) { return eDefaultFailCode; }

protected:
	static void			ListStandardNoArgCommand( CBasePlayer *forWhom, const char *issueString );		// List a Yes vote command

	struct FailedVote
	{
		char	szFailedVoteCommand[MAX_COMMAND_LENGTH];
		char	szFailedVoteParameter[MAX_VOTE_DETAILS_LENGTH];
		float	flLockoutTime;
	};

	std::vector< FailedVote * > m_FailedVotes;

	char				m_szTypeString[MAX_COMMAND_LENGTH];
	char				m_szDetailsString[MAX_PATH];

	int m_iNumYesVotes;
	int m_iNumNoVotes;
	int m_iNumPotentialVotes;

	CVoteController *m_pVoteController;

};

class CVoteController : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CVoteController > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	CVoteController();
private:
	[[= ks::reflect::NetTable{ .name = "DT_VoteController" } ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CVoteController, CBaseEntity );

public:
	DECLARE_SERVERCLASS();

	~CVoteController();

	enum TryCastVoteResult
	{
		CAST_OK,
		CAST_FAIL_SERVER_DISABLE,
		CAST_FAIL_NO_ACTIVE_ISSUE,
		CAST_FAIL_TEAM_RESTRICTED,
		CAST_FAIL_NO_CHANGES,
		CAST_FAIL_DUPLICATE,
		CAST_FAIL_VOTE_CLOSED,
		CAST_FAIL_SYSTEM_ERROR
	};

	void	Spawn_Impl( void );
	int		UpdateTransmitState_Impl( void );

	bool			SetupVote( int iEntIndex );	// This creates a list of issues for the UI
	bool			CreateVote( int iEntIndex, const char *pszTypeString, const char *pszDetailString );	// This is what the UI passes in
	TryCastVoteResult TryCastVote( int iEntIndex, const char *pszVoteString );
	float			GetAcceptingVotesTimeLeft() { return m_acceptingVotesTimer.GetRemainingTime(); }
	void			RegisterIssue( CBaseIssue *pNewIssue );
	void			ListIssues( CBasePlayer *pForWhom );
	bool			IsValidVoter( CBasePlayer *pWhom );
	bool			CanTeamCastVote( int iTeam ) const;
	void			SendVoteFailedMessage( vote_create_failed_t nReason = VOTE_FAILED_GENERIC, CBasePlayer *pVoteCaller = nullptr, int nTime = -1 );
	void			VoteChoice_Increment( int nVoteChoice );
	void			VoteChoice_Decrement( int nVoteChoice );
	int				GetWinningVoteOption( void );
	int				GetCallingEntity( void )  { return m_iEntityHoldingVote; }
	int				GetPotentialVotes( void ) { return m_nPotentialVotes.Get(); }
	bool			IsAVoteInProgress( void ) { return ( m_iActiveIssueIndex != INVALID_ISSUE ); }
	bool			HasIssue( const char *pszIssue );
	void			EndVoteImmediately( void );

protected:
	void			ResetData( void );
	void			VoteControllerThink( void );
	void			CheckForEarlyVoteClose( void ); // If everyone has voted (and changing votes is not allowed) then end early

	[[= ks::reflect::Net{ .bits = -1 } ]] ks::net::var< int > m_iActiveIssueIndex{ this };					// Type of thing being voted on
	[[= ks::reflect::Net{ .bits = -1 } ]] ks::net::var< int > m_iOnlyTeamToVote{ this };						// If an Ally restricted vote, the team number that is allowed to vote
	[[= ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED } ]] ks::net::array< int, MAX_VOTE_OPTIONS > m_nVoteOptionCount{ this };	// Vote options counter
	[[= ks::reflect::Net{ .bits = -1 } ]] ks::net::var< int > m_nPotentialVotes{ this };						// How many votes could come in, so we can close ballot early
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bIsYesNoVote{ this };						// Is the current issue Yes/No?
	CountdownTimer	m_acceptingVotesTimer;						// How long from vote start until we count the ballots
	CountdownTimer	m_executeCommandTimer;						// How long after end of vote time until we execute a passed vote
	CountdownTimer	m_resetVoteTimer;							// when the current vote will end
	std::vector< uint64 > m_arrVotedUsers;						// SteamIDs of users who voted already
	int				m_nVotesCast[MAX_PLAYERS];					// votes cast by each entity
	int				m_iEntityHoldingVote;
	int				m_nHighestCountIndex;

	std::vector< CBaseIssue * > m_potentialIssues;
	std::vector< const char * > m_VoteOptions;
};

// ==========================================================================================
// entity list and recipient filters (former :entity_list)
// ==========================================================================================




//-----------------------------------------------------------------------------
// Purpose: Interfaces derived from this are able to filter out the local player
//  when doing prediction on the client, this includes not sending network data to
//  the local player from the server if needed.
//-----------------------------------------------------------------------------
class IPredictionSystem
{
public:
	IPredictionSystem()
	{
		m_pNextSystem = g_pPredictionSystems;
		g_pPredictionSystems = this;

		m_bSuppressEvent = false;
		m_pSuppressHost = nullptr;

		m_nStatusPushed = 0;
	};

	~IPredictionSystem() {};

	IPredictionSystem *GetNext()
	{
		return m_pNextSystem;
	}

	void SetSuppressEvent( bool state )
	{
		m_bSuppressEvent = state;
	}

	void SetSuppressHost( CBaseEntity *host )
	{
		m_pSuppressHost = host;
	}

	CBaseEntity const *GetSuppressHost( void )
	{
		if ( DisableFiltering() )
		{
			return nullptr;
		}

		return m_pSuppressHost;
	}

	bool CanPredict( void ) const
	{
		if ( DisableFiltering() )
		{
			return false;
		}

		return !m_bSuppressEvent;
	}

	static IPredictionSystem *g_pPredictionSystems;

	static void SuppressEvents( bool state )
	{
		IPredictionSystem *sys = g_pPredictionSystems;
		while ( sys )
		{
			sys->SetSuppressEvent( state );
			sys = sys->GetNext();
		}
	}

	static void SuppressHostEvents( CBaseEntity *host )
	{
		IPredictionSystem *sys = g_pPredictionSystems;
		while ( sys )
		{
			sys->SetSuppressHost( host );
			sys = sys->GetNext();
		}
	}

private:

	static void Push( void )
	{
		IPredictionSystem *sys = g_pPredictionSystems;
		while ( sys )
		{
			sys->_Push();
			sys = sys->GetNext();
		}
	}

	static void Pop( void )
	{
		IPredictionSystem *sys = g_pPredictionSystems;
		while ( sys )
		{
			sys->_Pop();
			sys = sys->GetNext();
		}
	}

	void _Push( void )
	{
		++m_nStatusPushed;
	}
	void _Pop( void )
	{
		--m_nStatusPushed;
	}

	bool DisableFiltering( void ) const
	{
		return ( m_nStatusPushed > 0  ) ? true : false;
	}

	IPredictionSystem	*m_pNextSystem;
	bool				m_bSuppressEvent;
	CBaseEntity			*m_pSuppressHost;

	int					m_nStatusPushed;

	friend class CDisablePredictionFiltering;
};

class CDisablePredictionFiltering
{
public:
	CDisablePredictionFiltering( bool disable = true )
	{
		m_bDisabled = disable;
		if ( m_bDisabled )
		{
			IPredictionSystem::Push();
		}
	}

	~CDisablePredictionFiltering( void )
	{
		if ( m_bDisabled )
		{
			IPredictionSystem::Pop();
		}
	}
private:
	bool	m_bDisabled;
};


























//-----------------------------------------------------------------------------
// Purpose: A generic filter for determining whom to send message/sounds etc. to and
//  providing a bit of additional state information
//-----------------------------------------------------------------------------
class CRecipientFilter : public IRecipientFilter
{
public:
					CRecipientFilter();
					~CRecipientFilter();

public:

	void			CopyFrom( const CRecipientFilter& src );

	void			Reset( void );

	void			MakeInitMessage( void );

	void			MakeReliable( void );

	void			AddAllPlayers( void );
	void			AddRecipientsByPVS( const Vector& origin );
	void			RemoveRecipientsByPVS( const Vector& origin );
	void			AddRecipientsByPAS( const Vector& origin );
	void			AddRecipient( CBasePlayer *player );
	void			RemoveAllRecipients( void );
	void			RemoveRecipient( CBasePlayer *player );
	void			RemoveRecipientByPlayerIndex( int playerindex );
	void			AddRecipientsByTeam( CTeam *team );
	void			RemoveRecipientsByTeam( CTeam *team );
	void			RemoveRecipientsNotOnTeam( CTeam *team );

	void			UsePredictionRules( void );
	bool			IsUsingPredictionRules( void ) const;

	bool			IgnorePredictionCull( void ) const;
	void			SetIgnorePredictionCull( bool ignore );

	void			AddPlayersFromBitMask( CPlayerBitVec& playerbits );
	void			RemovePlayersFromBitMask( CPlayerBitVec& playerbits );

	void			RemoveSplitScreenPlayers();
	void			ReplaceSplitScreenPlayersWithOwners();

	void			RemoveDuplicateRecipients();

protected:

	// If using prediction rules, the filter itself suppresses local player
	bool				m_bUsingPredictionRules;
	// If ignoring prediction cull, then external systems can determine
	//  whether this is a special case where culling should not occur
	bool				m_bIgnorePredictionCull;
};

// ==========================================================================================
// navigation mesh (former :nav)
// ==========================================================================================

struct Extent
{
	Vector lo, hi;

	void Init( void )
	{
		lo.Init();
		hi.Init();
	}

	void Init( CBaseEntity *entity )
	{
		entity->CollisionProp()->WorldSpaceSurroundingBounds( &lo, &hi );
	}

	float SizeX( void ) const	{ return hi.x - lo.x; }
	float SizeY( void ) const	{ return hi.y - lo.y; }
	float SizeZ( void ) const	{ return hi.z - lo.z; }
	float Area( void ) const	{ return SizeX() * SizeY(); }

	// Increase bounds to contain the given point
	void Encompass( const Vector &pos )
	{
		for ( int i=0; i<3; ++i )
		{
			if ( pos[i] < lo[i] )
			{
				lo[i] = pos[i];
			}
			else if ( pos[i] > hi[i] )
			{
				hi[i] = pos[i];
			}
		}
	}

	// Increase bounds to contain the given extent
	void Encompass( const Extent &extent )
	{
		Encompass( extent.lo );
		Encompass( extent.hi );
	}

	/// return true if 'pos' is inside of this extent
	bool Contains( const Vector &pos ) const
	{
		return (pos.x >= lo.x && pos.x <= hi.x &&
				pos.y >= lo.y && pos.y <= hi.y &&
				pos.z >= lo.z && pos.z <= hi.z);
	}

	/// return true if this extent overlaps the given one
	bool IsOverlapping( const Extent &other ) const
	{
		return (lo.x <= other.hi.x && hi.x >= other.lo.x &&
				lo.y <= other.hi.y && hi.y >= other.lo.y &&
				lo.z <= other.hi.z && hi.z >= other.lo.z);
	}
};











class CNavLadder
{
public:
	CNavLadder( void );

	~CNavLadder();

	void OnRoundRestart( void );			///< invoked when a game round restarts

	void Save( ks::byte_writer &fileBuffer, unsigned int version ) const;
	void Load( ks::byte_reader &fileBuffer, unsigned int version );

	unsigned int GetID( void ) const	{ return m_id; }		///< return this ladder's unique ID
	static void CompressIDs( void );							///<re-orders ladder ID's so they are continuous

	enum LadderDirectionType
	{
		LADDER_UP = 0,
		LADDER_DOWN,

		NUM_LADDER_DIRECTIONS
	};

	Vector m_top;									///< world coords of the top of the ladder
	Vector m_bottom;								///< world coords of the top of the ladder
	float m_length;									///< the length of the ladder
	float m_width;

	Vector GetPosAtHeight( float height ) const;	///< Compute x,y coordinate of the ladder at a given height

	CNavArea *m_topForwardArea;						///< the area at the top of the ladder
	CNavArea *m_topLeftArea;
	CNavArea *m_topRightArea;
	CNavArea *m_topBehindArea;						///< area at top of ladder "behind" it - only useful for descending
	CNavArea *m_bottomArea;							///< the area at the bottom of the ladder

	bool IsConnected( const CNavArea *area, LadderDirectionType dir ) const;	///< returns true if given area is connected in given direction

	void ConnectGeneratedLadder( float maxHeightAboveTopArea );		///< Connect a generated ladder to nav areas at the end of nav generation

	void ConnectTo( CNavArea *area );				///< connect this ladder to given area
	void Disconnect( CNavArea *area );				///< disconnect this ladder from given area

	void OnSplit( CNavArea *original, CNavArea *alpha, CNavArea *beta );	///< when original is split into alpha and beta, update our connections
	void OnDestroyNotify( CNavArea *dead );			///< invoked when given area is going away

	void DrawLadder( void ) const;					///< Draws ladder and connections
	void DrawConnectedAreas( void );				///< Draws connected areas

	void UpdateDangling( void );					///< Checks if the ladder is dangling (bots cannot go up)

	bool IsInUse( const CBasePlayer *ignore = nullptr ) const;	///< return true if someone is on this ladder (other than 'ignore')

	void SetDir( NavDirType dir );
	NavDirType GetDir( void ) const;
	const Vector &GetNormal( void ) const;

	void Shift( const Vector &shift );							///< shift the nav ladder

	bool IsUsableByTeam( int teamNumber ) const;
	CBaseEntity *GetLadderEntity( void ) const;

private:
	void FindLadderEntity( void );

	EHANDLE m_ladderEntity;

	NavDirType m_dir;								///< which way the ladder faces (ie: surface normal of climbable side)
	Vector m_normal;								///< surface normal of the ladder surface (or Vector-ized m_dir, if the traceline fails)

	enum LadderConnectionType						///< Ladder connection directions, to facilitate iterating over connections
	{
		LADDER_TOP_FORWARD = 0,
		LADDER_TOP_LEFT,
		LADDER_TOP_RIGHT,
		LADDER_TOP_BEHIND,
		LADDER_BOTTOM,

		NUM_LADDER_CONNECTIONS
	};

	CNavArea ** GetConnection( LadderConnectionType dir );

	static unsigned int m_nextID;					///< used to allocate unique IDs
	unsigned int m_id;								///< unique area ID
};

typedef std::vector< CNavLadder * > NavLadderVector;

struct NavConnect
{
	NavConnect();

	union
	{
		unsigned int id;
		CNavArea *area;
	};

	mutable float length;

	bool operator==( const NavConnect &other ) const
	{
		return (area == other.area) ? true : false;
	}
};

typedef std::vector< NavConnect > NavConnectVector;

union NavLadderConnect
{
	unsigned int id;
	CNavLadder *ladder;

	bool operator==( const NavLadderConnect &other ) const
	{
		return (ladder == other.ladder) ? true : false;
	}
};

typedef std::vector< NavLadderConnect > NavLadderConnectVector;

class HidingSpot
{
public:

	enum
	{
		IN_COVER			= 0x01,							// in a corner with good hard cover nearby
		GOOD_SNIPER_SPOT	= 0x02,							// had at least one decent sniping corridor
		IDEAL_SNIPER_SPOT	= 0x04,							// can see either very far, or a large area, or both
		EXPOSED				= 0x08							// spot in the open, usually on a ledge or cliff
	};

	bool HasGoodCover( void ) const			{ return (m_flags & IN_COVER) ? true : false; }	// return true if hiding spot in in cover
	bool IsGoodSniperSpot( void ) const		{ return (m_flags & GOOD_SNIPER_SPOT) ? true : false; }
	bool IsIdealSniperSpot( void ) const	{ return (m_flags & IDEAL_SNIPER_SPOT) ? true : false; }
	bool IsExposed( void ) const			{ return (m_flags & EXPOSED) ? true : false; }

	int GetFlags( void ) const		{ return m_flags; }

	void Save( ks::byte_writer &fileBuffer, unsigned int version ) const;
	void Load( ks::byte_reader &fileBuffer, unsigned int version );
	NavErrorType PostLoad( void );

	const Vector &GetPosition( void ) const		{ return m_pos; }	// get the position of the hiding spot
	unsigned int GetID( void ) const			{ return m_id; }
	const CNavArea *GetArea( void ) const		{ return m_area; }	// return nav area this hiding spot is within
	void SetArea( CNavArea *pArea ) { m_area = pArea; }

	void Mark( void )							{ m_marker = m_masterMarker; }
	bool IsMarked( void ) const					{ return (m_marker == m_masterMarker) ? true : false; }
	static void ChangeMasterMarker( void )		{ ++m_masterMarker; }

	void SetSaved( bool bSaved ) { m_bIsSaved = bSaved; }
	bool IsSaved( void ) const { return m_bIsSaved; }

public:
	void SetFlags( int flags )				{ m_flags |= flags; }	// FOR INTERNAL USE ONLY
	void SetPosition( const Vector &pos )	{ m_pos = pos; }		// FOR INTERNAL USE ONLY

private:
	friend class CNavMesh;
	friend void ClassifySniperSpot( HidingSpot *spot );

	HidingSpot( void );										// must use factory to create

	Vector m_pos;											// world coordinates of the spot
	unsigned int m_id;										// this spot's unique ID
	unsigned int m_marker;									// this spot's unique marker
	CNavArea *m_area;										// the nav area containing this hiding spot

	unsigned char m_flags;									// bit flags
	bool m_bIsSaved;										// this hiding spot saves to the nav file (spots specified by entities do not save)

	static unsigned int m_nextID;							// used when allocating spot ID's
	static unsigned int m_masterMarker;						// used to mark spots
};

typedef std::vector< HidingSpot * > HidingSpotVector;

struct SpotOrder
{
	float t;						// parametric distance along ray where this spot first has LOS to our path
	union
	{
		HidingSpot *spot;			// the spot to look at
		unsigned int id;			// spot ID for save/load
	};
};

typedef std::vector< SpotOrder > SpotOrderVector;

struct SpotEncounter
{
	NavConnect from;
	NavDirType fromDir;
	NavConnect to;
	NavDirType toDir;
	Ray path;									// the path segment
	SpotOrderVector spots;						// list of spots to look at, in order of occurrence
};

typedef std::vector< std::unique_ptr< SpotEncounter > > SpotEncounterVector;

class CNavAreaCriticalData
{
protected:
	// --- Begin critical data, which is heavily hit during pathing operations and carefully arranged for cache performance [7/24/2008 tom] ---

	/* 0  */	Vector m_nwCorner;											// north-west corner position (2D mins)
	/* 12 */	Vector m_seCorner;											// south-east corner position (2D maxs)
	/* 24 */	float m_invDxCorners;
	/* 28 */	float m_invDyCorners;
	/* 32 */	float m_neZ;												// height of the implicit corner defined by (m_seCorner.x, m_nwCorner.y, m_neZ)
	/* 36 */	float m_swZ;												// height of the implicit corner defined by (m_nwCorner.x, m_seCorner.y, m_neZ)
	/* 40 */	float		m_danger[ MAX_NAV_TEAMS ];						// danger of this area, allowing bots to avoid areas where they died in the past - zero is no danger
	/* 48 */	float		m_dangerTimestamp;								// time when danger value was set - used for decaying
	/* 52 */	int			m_damagingTickCount;

	/* 56 */	unsigned char m_playerCount[ MAX_NAV_TEAMS ];				// the number of players currently in this area

	/* 58 */	unsigned char m_isBlocked[ MAX_NAV_TEAMS ];					// if true, some part of the world is preventing movement through this nav area

	/* 60 */	float m_totalCost;											// the distance so far plus an estimate of the distance left
	/* 64 */	float m_costSoFar;											// distance travelled so far

	/* 68 */	CNavArea *m_nextOpen, *m_prevOpen;							// only valid if m_openMarker == m_masterMarker
	/* 76 */	uint32 m_openMarker;									    // if this equals the current marker value, we are on the open list
	/* 80 */	uint32 m_marker;										    // used to flag the area as visited

	/* 84 */	int	m_attributeFlags;										// set of attribute bit flags (see NavAttributeType)

	//- connections to adjacent areas -------------------------------------------------------------------
	/* 88 */	NavConnectVector m_connect[ NUM_DIRECTIONS ];				// a list of adjacent areas for each direction
	/* 104*/	NavLadderConnectVector m_ladder[ CNavLadder::NUM_LADDER_DIRECTIONS ];	// list of ladders leading up and down from this area

	/* 112 */	uint32 m_nearNavSearchMarker;								// used in GetNearestNavArea()

	/* 116 */	uint16 m_isUnderwater : 15;									// true if the center of the area is underwater
	/* 116.1 */ uint16 m_isInheritedFrom : 1;								// latch used during visibility inheritance computation
	/* 118 */	uint16 /* NavTraverseType */ m_parentHow;							// how we get from parent to us

	/* 120*/	CNavArea *m_parent;											// the area just prior to this on in the search path
	/* 124*/	float m_pathLengthSoFar;									// length of path so far, needed for limiting pathfind max path length

	/* *************** 360 cache line *************** */

	// --- End critical data ---
};

class CNavArea : public CNavAreaCriticalData
{
public:
	DECLARE_CLASS_NOBASE( CNavArea )

	CNavArea( void );
	~CNavArea();

	void OnServerActivate( void );						// invoked when map is initially loaded
	void OnRoundRestart( void );						// invoked for each area when the round restarts
	void OnRoundRestartPreEntity( void ) { }			// invoked for each area when the round restarts, but before entities are deleted and recreated
	void OnEnter( CBaseCombatCharacter *who, CNavArea *areaJustLeft ) { }	// invoked when player enters this area
	void OnExit( CBaseCombatCharacter *who, CNavArea *areaJustEntered ) { }	// invoked when player exits this area

	void OnDestroyNotify( CNavArea *dead );				// invoked when given area is going away
	void OnDestroyNotify( CNavLadder *dead );			// invoked when given ladder is going away

	void OnEditCreateNotify( CNavArea *newArea ) { }		// invoked when given area has just been added to the mesh in edit mode
	void OnEditDestroyNotify( CNavArea *deadArea ) { }		// invoked when given area has just been deleted from the mesh in edit mode
	void OnEditDestroyNotify( CNavLadder *deadLadder ) { }	// invoked when given ladder has just been deleted from the mesh in edit mode

	void Save( ks::byte_writer &fileBuffer, unsigned int version ) const;
	NavErrorType Load( ks::byte_reader &fileBuffer, unsigned int version, unsigned int subVersion );
	NavErrorType PostLoad( void );								// invoked after all areas have been loaded - for pointer binding, etc

	void SaveBase( ks::byte_writer &fileBuffer, unsigned int version ) const;	// the base area data; Save()/Load()/PostLoad() add the Counter-Strike data
	NavErrorType LoadBase( ks::byte_reader &fileBuffer, unsigned int version, unsigned int subVersion );
	NavErrorType PostLoadBase( void );

	void SaveToSelectedSet( KeyValues *areaKey ) const;		// saves attributes for the area to a KeyValues
	void RestoreFromSelectedSet( KeyValues *areaKey );		// restores attributes from a KeyValues

	// for interactively building or generating nav areas
	void Build( CNavNode *nwNode, CNavNode *neNode, CNavNode *seNode, CNavNode *swNode );
	void Build( const Vector &corner, const Vector &otherCorner );
	void Build( const Vector &nwCorner, const Vector &neCorner, const Vector &seCorner, const Vector &swCorner );

	void ConnectTo( CNavArea *area, NavDirType dir );			// connect this area to given area in given direction
	void Disconnect( CNavArea *area );							// disconnect this area from given area

	void ConnectTo( CNavLadder *ladder );						// connect this area to given ladder
	void Disconnect( CNavLadder *ladder );						// disconnect this area from given ladder

	unsigned int GetID( void ) const	{ return m_id; }		// return this area's unique ID
	static void CompressIDs( void );							// re-orders area ID's so they are continuous
	unsigned int GetDebugID( void ) const { return 0; }		// not used, need the space for cache optimization

	void SetAttributes( int bits )			{ m_attributeFlags = bits; }
	int GetAttributes( void ) const			{ return m_attributeFlags; }
	bool HasAttributes( int bits ) const	{ return ( m_attributeFlags & bits ) ? true : false; }
	void RemoveAttributes( int bits )		{ m_attributeFlags &= ( ~bits ); }

	void SetPlace( Place place )		{ m_place = place; }	// set place descriptor
	Place GetPlace( void ) const		{ return m_place; }		// get place descriptor

	void MarkAsBlocked( int teamID, CBaseEntity *blocker, bool bGenerateEvent = true );	// An entity can force a nav area to be blocked
	void MarkAsUnblocked( int teamID, bool bGenerateEvent = true );	// An entity can force a nav area to be blocked
	// Use nav blockers in coop mode. There is a bug with these functions causing bots to lose
	// their path at the start of rounds that is undiagnosed at the time of this comment. Coop needs nav blockers
	// and doesn't (seem) to have any issues with blocked nav so let's leave it on for them
	void UpdateBlocked( bool force = false, int teamID = TEAM_ANY );		// Updates the (un)blocked status of the nav area (throttled)
	bool IsBlocked( int teamID, bool ignoreNavBlockers = false ) const;
	void UpdateBlockedBase( bool force, int teamID );
	bool IsBlockedBase( int teamID, bool ignoreNavBlockers ) const;

	void CheckFloor( CBaseEntity *ignore );						// Checks if there is a floor under the nav area, in case a breakable floor is gone

	void MarkObstacleToAvoid( float obstructionHeight );
	void UpdateAvoidanceObstacles( void );
	bool HasAvoidanceObstacle( float maxObstructionHeight = StepHeight ) const; // is there a large, immobile object obstructing this area
	float GetAvoidanceObstacleHeight( void ) const; // returns the maximum height of the obstruction above the ground

	void CheckWaterLevel( void );
	bool IsUnderwater( void ) const		{ return !!m_isUnderwater; }

	bool IsOverlapping( const Vector &pos, float tolerance = 0.0f ) const;	// return true if 'pos' is within 2D extents of area.
	bool IsOverlapping( const CNavArea *area ) const;			// return true if 'area' overlaps our 2D extents
	bool IsOverlapping( const Extent &extent ) const;			// return true if 'extent' overlaps our 2D extents
	bool IsOverlappingX( const CNavArea *area ) const;			// return true if 'area' overlaps our X extent
	bool IsOverlappingY( const CNavArea *area ) const;			// return true if 'area' overlaps our Y extent
	inline float GetZ( const Vector * __restrict__ pPos ) const __restrict__;			// return Z of area at (x,y) of 'pos'
	inline float GetZ( const Vector &pos ) const __restrict__;						// return Z of area at (x,y) of 'pos'
	float GetZ( float x, float y ) const __restrict__;				// return Z of area at (x,y) of 'pos'
	bool Contains( const Vector &pos ) const;					// return true if given point is on or above this area, but no others
	bool Contains( const CNavArea *area ) const;
	bool IsCoplanar( const CNavArea *area ) const;				// return true if this area and given area are approximately co-planar
	void GetClosestPointOnArea( const Vector * __restrict__ pPos, Vector *close ) const __restrict__;	// return closest point to 'pos' on this area - returned point in 'close'
	void GetClosestPointOnArea( const Vector &pos, Vector *close ) const { return GetClosestPointOnArea( &pos, close ); }
	float GetDistanceSquaredToPoint( const Vector &pos ) const;	// return shortest distance between point and this area
	bool IsDegenerate( void ) const;							// return true if this area is badly formed
	bool IsRoughlySquare( void ) const;							// return true if this area is approximately square
	bool IsFlat( void ) const;									// return true if this area is approximately flat
	bool HasNodes( void ) const;
	void GetNodes( NavDirType dir, std::vector< CNavNode * > *nodes ) const;	// build a vector of nodes along the given direction
	CNavNode *FindClosestNode( const Vector &pos, NavDirType dir ) const;	// returns the closest node along the given edge to the given point

	bool IsContiguous( const CNavArea *other ) const;			// return true if the given area and 'other' share a colinear edge (ie: no drop-down or step/jump/climb)
	float ComputeAdjacentConnectionHeightChange( const CNavArea *destinationArea ) const;			// return height change between edges of adjacent nav areas (not actual underlying ground)

	bool IsEdge( NavDirType dir ) const;						// return true if there are no bi-directional links on the given side

	bool IsDamaging( void ) const;								// Return true if continuous damage (ie: fire) is in this area
	void MarkAsDamaging( float duration );						// Mark this area is damaging for the next 'duration' seconds

	bool IsVisible( const Vector &eye, Vector *visSpot = nullptr ) const;	// return true if area is visible from the given eyepoint, return visible spot

	int GetAdjacentCount( NavDirType dir ) const	{ return std::ssize( m_connect[ dir ] ); }	// return number of connected areas in given direction
	CNavArea *GetAdjacentArea( NavDirType dir, int i ) const;	// return the i'th adjacent area in the given direction
	CNavArea *GetRandomAdjacentArea( NavDirType dir ) const;

	const NavConnectVector *GetAdjacentAreas( NavDirType dir ) const	{ return &m_connect[dir]; }
	bool IsConnected( const CNavArea *area, NavDirType dir ) const;	// return true if given area is connected in given direction
	bool IsConnected( const CNavLadder *ladder, CNavLadder::LadderDirectionType dir ) const;	// return true if given ladder is connected in given direction
	float ComputeGroundHeightChange( const CNavArea *area );			// compute change in actual ground height from this area to given area

	const NavConnectVector *GetIncomingConnections( NavDirType dir ) const	{ return &m_incomingConnect[dir]; }	// get areas connected TO this area by a ONE-WAY link (ie: we have no connection back to them)
	void AddIncomingConnection( CNavArea *source, NavDirType incomingEdgeDir );

	const NavLadderConnectVector *GetLadders( CNavLadder::LadderDirectionType dir ) const	{ return &m_ladder[dir]; }

	void ComputePortal( const CNavArea *to, NavDirType dir, Vector *center, float *halfWidth ) const;		// compute portal to adjacent area
	NavDirType ComputeLargestPortal( const CNavArea *to, Vector *center, float *halfWidth ) const;		// compute largest portal to adjacent area, returning direction
	void ComputeClosestPointInPortal( const CNavArea *to, NavDirType dir, const Vector &fromPos, Vector *closePos ) const; // compute closest point within the "portal" between to adjacent areas
	NavDirType ComputeDirection( Vector *point ) const;			// return direction from this area to the given point

	//- for hunting algorithm ---------------------------------------------------------------------------
	void SetClearedTimestamp( int teamID );						// set this area's "clear" timestamp to now
	float GetClearedTimestamp( int teamID ) const;				// get time this area was marked "clear"

	//- hiding spots ------------------------------------------------------------------------------------
	const HidingSpotVector *GetHidingSpots( void ) const	{ return &m_hidingSpots; }
	void AddHidingSpot( HidingSpot * pSpot );
	void RemoveHidingSpot( HidingSpot * pSpot );
	unsigned char GetSavedHidingSpotCount( void ) const;

	SpotEncounter *GetSpotEncounter( const CNavArea *from, const CNavArea *to );	// given the areas we are moving between, return the spots we will encounter
	int GetSpotEncounterCount( void ) const				{ return std::ssize( m_spotEncounters ); }

	//- "danger" ----------------------------------------------------------------------------------------
	void IncreaseDanger( int teamID, float amount );			// increase the danger of this area for the given team
	float GetDanger( int teamID );								// return the danger of this area (decays over time)
	float GetDangerDecayRate( void ) const;				// return danger decay rate per second

	//- extents -----------------------------------------------------------------------------------------
	float GetSizeX( void ) const			{ return m_seCorner.x - m_nwCorner.x; }
	float GetSizeY( void ) const			{ return m_seCorner.y - m_nwCorner.y; }
	void GetExtent( Extent *extent ) const;						// return a computed extent (XY is in m_nwCorner and m_seCorner, Z is computed)

	Vector GetCenter( void ) const
	{
		Vector center;

		center.x = (m_nwCorner.x + m_seCorner.x)/2.0f;
		center.y = (m_nwCorner.y + m_seCorner.y)/2.0f;
		center.z = (m_nwCorner.z + m_seCorner.z)/2.0f;

		return center;
	}

	Vector GetRandomPoint( void ) const;
	Vector GetCorner( NavCornerType corner ) const;
	void SetCorner( NavCornerType corner, const Vector& newPosition );
	void ComputeNormal( Vector *normal, bool alternate = false ) const;	// Computes the area's normal based on m_nwCorner.  If 'alternate' is specified, m_seCorner is used instead.
	void RemoveOrthogonalConnections( NavDirType dir );

	//- occupy time ------------------------------------------------------------------------------------
	float GetEarliestOccupyTimeBase( int teamID ) const;
	float GetEarliestOccupyTime( int teamID ) const;			// returns the minimum time for someone of the given team to reach this spot from their spawn

	//- player counting --------------------------------------------------------------------------------
	void IncrementPlayerCount( int teamID, int entIndex );		// add one player to this area's count
	void DecrementPlayerCount( int teamID, int entIndex );		// subtract one player from this area's count
	unsigned char GetPlayerCount( int teamID = 0 ) const;		// return number of players of given team currently within this area (team of zero means any/all)

	//- lighting ----------------------------------------------------------------------------------------
	float GetLightIntensity( const Vector &pos ) const;			// returns a 0..1 light intensity for the given point
	float GetLightIntensity( float x, float y ) const;			// returns a 0..1 light intensity for the given point
	float GetLightIntensity( void ) const;						// returns a 0..1 light intensity averaged over the whole area

	//- A* pathfinding algorithm ------------------------------------------------------------------------
	static void MakeNewMarker( void )	{ ++m_masterMarker; if (m_masterMarker == 0) m_masterMarker = 1; }
	void Mark( void )					{ m_marker = m_masterMarker; }
	BOOL IsMarked( void ) const			{ return (m_marker == m_masterMarker) ? true : false; }

	void SetParent( CNavArea *parent, NavTraverseType how = NUM_TRAVERSE_TYPES )	{ m_parent = parent; m_parentHow = how; }
	CNavArea *GetParent( void ) const	{ return m_parent; }
	NavTraverseType GetParentHow( void ) const	{ return (NavTraverseType)m_parentHow; }

	bool IsOpen( void ) const;									// true if on "open list"
	void AddToOpenList( void );									// add to open list in decreasing value order
	void AddToOpenListTail( void );								// add to tail of the open list
	void UpdateOnOpenList( void );								// a smaller value has been found, update this area on the open list
	void RemoveFromOpenList( void );
	static bool IsOpenListEmpty( void );
	static CNavArea *PopOpenList( void );						// remove and return the first element of the open list

	bool IsClosed( void ) const;								// true if on "closed list"
	void AddToClosedList( void );								// add to the closed list
	void RemoveFromClosedList( void );

	static void ClearSearchLists( void );						// clears the open and closed lists for a new search

	void SetTotalCost( float value )	{ contract_assert( value >= 0.0 && !IS_NAN(value) ); m_totalCost = value; }
	float GetTotalCost( void ) const	{ return m_totalCost; }

	void SetCostSoFar( float value )	{ contract_assert( value >= 0.0 && !IS_NAN(value) ); m_costSoFar = value; }
	float GetCostSoFar( void ) const	{ return m_costSoFar; }

	void SetPathLengthSoFar( float value )	{ contract_assert( value >= 0.0 && !IS_NAN(value) ); m_pathLengthSoFar = value; }
	float GetPathLengthSoFar( void ) const	{ return m_pathLengthSoFar; }

	//- editing -----------------------------------------------------------------------------------------
	void Draw( void ) const;							// draw area for debugging & editing
	void DrawFilled( int r, int g, int b, int a, float deltaT = 0.1f, bool noDepthTest = true, float margin = 5.0f ) const;	// draw area as a filled rect of the given color
	void DrawSelectedSet( const Vector &shift ) const;	// draw this area as part of a selected set
	void DrawDragSelectionSet( Color &dragSelectionSetColor ) const;
	void DrawConnectedAreas( void ) const;
	void DrawHidingSpots( void ) const;
	bool SplitEdit( bool splitAlongX, float splitEdge, CNavArea **outAlpha = nullptr, CNavArea **outBeta = nullptr );	// split this area into two areas at the given edge
	bool MergeEdit( CNavArea *adj );							// merge this area and given adjacent area
	bool SpliceEdit( CNavArea *other );							// create a new area between this area and given area
	void RaiseCorner( NavCornerType corner, int amount, bool raiseAdjacentCorners = true );	// raise/lower a corner (or all corners if corner == NUM_CORNERS)
	void PlaceOnGround( NavCornerType corner, float inset = 0.0f );	// places a corner (or all corners if corner == NUM_CORNERS) on the ground
	NavCornerType GetCornerUnderCursor( void ) const;
	bool GetCornerHotspot( NavCornerType corner, Vector hotspot[NUM_CORNERS] ) const;	// returns true if the corner is under the cursor
	void Shift( const Vector &shift );							// shift the nav area

	//- ladders -----------------------------------------------------------------------------------------
	void AddLadderUp( CNavLadder *ladder );
	void AddLadderDown( CNavLadder *ladder );

	//- generation and analysis -------------------------------------------------------------------------
	void ComputeHidingSpots( void );					// analyze local area neighborhood to find "hiding spots" in this area - for map learning
	void ComputeSniperSpots( void );					// analyze local area neighborhood to find "sniper spots" in this area - for map learning
	void ComputeSpotEncounters( void );					// compute spot encounter data - for map learning
	void ComputeEarliestOccupyTimes( void );
	void CustomAnalysis( bool isIncremental = false );		// for game-specific analysis
	bool ComputeLighting( void );						// compute 0..1 light intensity at corners and center (requires client via listenserver)
	bool TestStairs( void );									// Test an area for being on stairs
	bool IsAbleToMergeWith( CNavArea *other ) const;

	void InheritAttributes( CNavArea *first, CNavArea *second = nullptr );

	//- visibility -------------------------------------------------------------------------------------
	enum VisibilityType
	{
		NOT_VISIBLE				= 0x00,
		POTENTIALLY_VISIBLE		= 0x01,
		COMPLETELY_VISIBLE		= 0x02,
	};

	VisibilityType ComputeVisibility( const CNavArea *area, bool isPVSValid, bool bCheckPVS = true, bool *pOutsidePVS = nullptr ) const;	// do actual line-of-sight traces to determine if any part of given area is visible from this area
	void SetupPVS( void ) const;
	bool IsInPVS( void ) const;					// return true if this area is within the current PVS

	struct AreaBindInfo							// for pointer loading and binding
	{
		union
		{
			CNavArea *area;
			unsigned int id;
		};

		unsigned char attributes;				// VisibilityType

		bool operator==( const AreaBindInfo &other ) const
		{
			return ( area == other.area );
		}
	};

	bool IsEntirelyVisible( const Vector &eye, CBaseEntity *ignore = nullptr ) const;				// return true if entire area is visible from given eyepoint (CPU intensive)
	bool IsPartiallyVisible( const Vector &eye, CBaseEntity *ignore = nullptr ) const;				// return true if any portion of the area is visible from given eyepoint (CPU intensive)

	bool IsPotentiallyVisible( const CNavArea *area ) const;		// return true if given area is potentially visible from somewhere in this area (very fast)
	bool IsPotentiallyVisibleToTeam( int team ) const;				// return true if any portion of this area is visible to anyone on the given team (very fast)

	bool IsCompletelyVisible( const CNavArea *area ) const;			// return true if given area is completely visible from somewhere in this area (very fast)
	bool IsCompletelyVisibleToTeam( int team ) const;				// return true if given area is completely visible from somewhere in this area by someone on the team (very fast)

	//-------------------------------------------------------------------------------------
	/**
	 * Apply the functor to all navigation areas that are potentially
	 * visible from this area.
	 */
	template < typename Functor >
	bool ForAllPotentiallyVisibleAreas( Functor &func )
	{
		int i;

		++s_nCurrVisTestCounter;

		for ( i=0; i<std::ssize( m_potentiallyVisibleAreas ); ++i )
		{
			CNavArea *area = m_potentiallyVisibleAreas[i].area;
			if ( !area )
				continue;

			// If this assertion triggers, an area is in here twice!
			contract_assert( area->m_nVisTestCounter != s_nCurrVisTestCounter );
			area->m_nVisTestCounter = s_nCurrVisTestCounter;

			if ( m_potentiallyVisibleAreas[i].attributes == NOT_VISIBLE )
				continue;

			if ( func( area ) == false )
				return false;
		}

		// for each inherited area
		if ( !m_inheritVisibilityFrom.area )
			return true;

		CAreaBindInfoArray &inherited = m_inheritVisibilityFrom.area->m_potentiallyVisibleAreas;

		for ( i=0; i<std::ssize( inherited ); ++i )
		{
			if ( !inherited[i].area )
				continue;

			// We may have visited this from m_potentiallyVisibleAreas
			if ( inherited[i].area->m_nVisTestCounter == s_nCurrVisTestCounter )
				continue;

			// Theoretically, this shouldn't matter. But, just in case!
			inherited[i].area->m_nVisTestCounter = s_nCurrVisTestCounter;

			if ( inherited[i].attributes == NOT_VISIBLE )
				continue;

			if ( func( inherited[i].area ) == false )
				return false;
		}

		return true;
	}

	//-------------------------------------------------------------------------------------
	/**
	 * Apply the functor to all navigation areas that are
	 * completely visible from somewhere in this area.
	 */
	template < typename Functor >
	bool ForAllCompletelyVisibleAreas( Functor &func )
	{
		int i;

		++s_nCurrVisTestCounter;

		for ( i=0; i<std::ssize( m_potentiallyVisibleAreas ); ++i )
		{
			CNavArea *area = m_potentiallyVisibleAreas[i].area;
			if ( !area )
				continue;

			// If this assertion triggers, an area is in here twice!
			contract_assert( area->m_nVisTestCounter != s_nCurrVisTestCounter );
			area->m_nVisTestCounter = s_nCurrVisTestCounter;

			if ( ( m_potentiallyVisibleAreas[i].attributes & COMPLETELY_VISIBLE ) == 0 )
				continue;

			if ( func( area ) == false )
				return false;
		}

		if ( !m_inheritVisibilityFrom.area )
			return true;

		// for each inherited area
		CAreaBindInfoArray &inherited = m_inheritVisibilityFrom.area->m_potentiallyVisibleAreas;

		for ( i=0; i<std::ssize( inherited ); ++i )
		{
			if ( !inherited[i].area )
				continue;

			// We may have visited this from m_potentiallyVisibleAreas
			if ( inherited[i].area->m_nVisTestCounter == s_nCurrVisTestCounter )
				continue;

			// Theoretically, this shouldn't matter. But, just in case!
			inherited[i].area->m_nVisTestCounter = s_nCurrVisTestCounter;

			if ( ( inherited[i].attributes & COMPLETELY_VISIBLE ) == 0 )
				continue;

			if ( func( inherited[i].area ) == false )
				return false;
		}

		return true;
	}

	//- approach areas (Counter-Strike) -----------------------------------------------------------------
	struct ApproachInfo
	{
		NavConnect here;										///< the approach area
		NavConnect prev;										///< the area just before the approach area on the path
		NavConnect next;										///< the area just after the approach area on the path
		uint16 prevToHereHow;                                   // NavTraverseType
		uint16 hereToNextHow;
	};
	const ApproachInfo *GetApproachInfo( int i ) const	{ return &m_approach[i]; }
	int GetApproachInfoCount( void ) const				{ return m_approachCount; }
	void ComputeApproachAreas( void );							///< determine the set of "approach areas" - for map learning

	//- player counting (Counter-Strike) ----------------------------------------------------------------
	void ClearPlayerCount( void );								///< set the player count to zero

protected:
	void UnblockArea( void );
	NavErrorType LoadLegacy( ks::byte_reader &fileBuffer, unsigned int version, unsigned int subVersion );

private:
	friend class CNavMesh;
	friend class CNavLadder;

	static bool m_isReset;										// if true, don't bother cleaning up in destructor since everything is going away

	/*
	m_nwCorner
		nw           ne
		 +-----------+
		 | +-->x     |
		 | |         |
		 | v         |
		 | y         |
		 |           |
		 +-----------+
		sw           se
					m_seCorner
	*/

	static unsigned int m_nextID;								// used to allocate unique IDs
	unsigned int m_id;											// unique area ID

	Place m_place;												// place descriptor

	CountdownTimer m_blockedTimer;								// Throttle checks on our blocked state while blocked
	void UpdateBlockedFromNavBlockers( void );					// checks if nav blockers are still blocking the area

	float m_avoidanceObstacleHeight;							// if nonzero, a prop is obstructing movement through this nav area
	CountdownTimer m_avoidanceObstacleTimer;					// Throttle checks on our obstructed state while obstructed

	//- for hunting -------------------------------------------------------------------------------------
	float m_clearedTimestamp[ MAX_NAV_TEAMS ];					// time this area was last "cleared" of enemies

	//- "danger" ----------------------------------------------------------------------------------------
	void DecayDanger( void );

	//- hiding spots ------------------------------------------------------------------------------------
	HidingSpotVector m_hidingSpots;
	bool IsHidingSpotCollision( const Vector &pos ) const;		// returns true if an existing hiding spot is too close to given position

	//- encounter spots ---------------------------------------------------------------------------------
	SpotEncounterVector m_spotEncounters;						// list of possible ways to move thru this area, and the spots to look at as we do
	void AddSpotEncounters( const CNavArea *from, NavDirType fromDir, const CNavArea *to, NavDirType toDir );	// add spot encounter data when moving from area to area

	float m_earliestOccupyTime[ MAX_NAV_TEAMS ];				// min time to reach this spot from spawn

	//- lighting ----------------------------------------------------------------------------------------
	float m_lightIntensity[ NUM_CORNERS ];						// 0..1 light intensity at corners

	//- A* pathfinding algorithm ------------------------------------------------------------------------
	static uint32 m_masterMarker;

	static CNavArea *m_openList;
	static CNavArea *m_openListTail;

	//- connections to adjacent areas -------------------------------------------------------------------
	NavConnectVector m_incomingConnect[ NUM_DIRECTIONS ];		// a list of adjacent areas for each direction that connect TO us, but we have no connection back to them

	//---------------------------------------------------------------------------------------------------
	CNavNode *m_node[ NUM_CORNERS ];							// nav nodes at each corner of the area

	void ResetNodes( void );									// nodes are going away as part of an incremental nav generation
	void Strip( void );											// remove "analyzed" data from nav area

	void FinishMerge( CNavArea *adjArea );						// recompute internal data once nodes have been adjusted during merge
	void MergeAdjacentConnections( CNavArea *adjArea );			// for merging with "adjArea" - pick up all of "adjArea"s connections
	void AssignNodes( CNavArea *area );							// assign internal nodes to the given area

	void FinishSplitEdit( CNavArea *newArea, NavDirType ignoreEdge );	// given the portion of the original area, update its internal data

	void CalcDebugID();

	CNavArea *m_prevHash, *m_nextHash;							// for hash table in CNavMesh

	void ConnectElevators( void );								// find elevator connections between areas

	//- visibility --------------------------------------------------------------------------------------
	void ComputeVisibilityToMesh( void );						// compute visibility to surrounding mesh
	void ResetPotentiallyVisibleAreas();
	static void ComputeVisToArea( CNavArea *&pOtherArea );

	using CAreaBindInfoArray = std::vector<AreaBindInfo>;

	AreaBindInfo m_inheritVisibilityFrom;						// if non-NULL, m_potentiallyVisibleAreas becomes a list of additions and deletions (NOT_VISIBLE) to the list of this area

	// This does not appear to be used in CS:GO, so take it out of the instances for now
	CAreaBindInfoArray m_potentiallyVisibleAreas;				// list of areas potentially visible from inside this area (after PostLoad(), use area portion of union)

	const CAreaBindInfoArray &ComputeVisibilityDelta( const CNavArea *other ) const;	// return a list of the delta between our visibility list and the given adjacent area

	uint32 m_nVisTestCounter;
	static uint32 s_nCurrVisTestCounter;

	//- approach areas ----------------------------------------------------------------------------------
	enum { MAX_APPROACH_AREAS = 16 };
	ApproachInfo m_approach[ MAX_APPROACH_AREAS ];
	unsigned char m_approachCount;
};

typedef std::vector< CNavArea * > NavAreaVector;

extern NavAreaVector TheNavAreas;

class CNavMesh : public CGameEventListener
{
public:
	CNavMesh( void );
	~CNavMesh();

	void PreLoadAreas( int nAreas ) {}
	CNavArea *CreateArea( void ) const;							// CNavArea factory
	void DestroyArea( CNavArea * ) const;
	HidingSpot *CreateHidingSpot( void ) const;					// Hiding Spot factory

	void Reset( void );											// destroy Navigation Mesh data and revert to initial state
	void ResetBase( void );
	void Update( void );										// invoked on each game frame

	void FireGameEvent( IGameEvent *event );					// incoming event processing

	NavErrorType Load( void );									// load navigation data from a file
	NavErrorType PostLoad( unsigned int version );				// invoked after all areas have been loaded - for pointer binding, etc
	NavErrorType PostLoadBase( unsigned int version );
	bool IsLoaded( void ) const		{ return m_isLoaded; }				// return true if a Navigation Mesh has been loaded
	bool IsAnalyzed( void ) const	{ return m_isAnalyzed; }			// return true if a Navigation Mesh has been analyzed

	/**
	 * Return true if nav mesh can be trusted for all climbing/jumping decisions because game environment is fairly simple.
	 * Authoritative meshes mean path followers can skip CPU intensive realtime scanning of unpredictable geometry.
	 */
	bool IsAuthoritative( void ) const { return false; }

	const std::vector< Place > *GetPlacesFromNavFile( bool *hasUnnamedPlaces );	// Reads the used place names from the nav file (can be used to selectively precache before the nav is loaded)

	bool Save( void ) const;									// store Navigation Mesh to a file
	bool IsOutOfDate( void ) const	{ return m_isOutOfDate; }			// return true if the Navigation Mesh is older than the current map version

	unsigned int GetSubVersionNumber( void ) const;										// returns sub-version number of the game-specific data format
	void SaveCustomData( ks::byte_writer &fileBuffer ) const { }								// store game-specific mesh data
	void LoadCustomData( ks::byte_reader &fileBuffer, unsigned int subVersion ) { }			// load game-specific mesh data
	void SaveCustomDataPreArea( ks::byte_writer &fileBuffer ) const { }						// store game-specific mesh data that needs to be loaded before areas are read in
	void LoadCustomDataPreArea( ks::byte_reader &fileBuffer, unsigned int subVersion ) { }	// load game-specific mesh data that needs to be loaded before areas are read in

	// events
	void OnServerActivate( void );								// invoked when server loads a new map
	void OnRoundRestart( void );								// invoked when a game round restarts
	void OnRoundRestartPreEntity( void );						// invoked when a game round restarts, but before entities are deleted and recreated
	void OnBreakableCreated( CBaseEntity *breakable ) { }		// invoked when a breakable is created
	void OnBreakableBroken( CBaseEntity *broken ) { }			// invoked when a breakable is broken
	void OnAreaBlocked( CNavArea *area );						// invoked when the area becomes blocked
	void OnAreaUnblocked( CNavArea *area );						// invoked when the area becomes un-blocked
	void OnAvoidanceObstacleEnteredArea( CNavArea *area );					// invoked when the area becomes obstructed
	void OnAvoidanceObstacleLeftArea( CNavArea *area );					// invoked when the area becomes un-obstructed

	void OnEditCreateNotify( CNavArea *newArea );				// invoked when given area has just been added to the mesh in edit mode
	void OnEditDestroyNotify( CNavArea *deadArea );				// invoked when given area has just been deleted from the mesh in edit mode
	void OnEditDestroyNotify( CNavLadder *deadLadder );			// invoked when given ladder has just been deleted from the mesh in edit mode
	void OnNodeAdded( CNavNode *node ) {};

	// Obstructions
	void RegisterAvoidanceObstacle( INavAvoidanceObstacle *obstruction );
	void UnregisterAvoidanceObstacle( INavAvoidanceObstacle *obstruction );
	const std::vector< INavAvoidanceObstacle * > &GetObstructions( void ) const { return m_avoidanceObstacles; }

	unsigned int GetNavAreaCount( void ) const	{ return m_areaCount; }	// return total number of nav areas

	// See GetNavAreaFlags_t for flags
	CNavArea *GetNavArea( const Vector &pos, float beneathLimt = 120.0f, bool checkLOS = false ) const;	// given a position, return the nav area that IsOverlapping and is *immediately* beneath it
	CNavArea *GetNavArea( CBaseEntity *pEntity, int nGetNavAreaFlags, float flBeneathLimit = 120.0f ) const;
	CNavArea *GetNavAreaByID( unsigned int id ) const;
	CNavArea *GetNearestNavArea( const Vector &pos, bool anyZ = false, float maxDist = 10000.0f, bool checkLOS = false, bool checkGround = true ) const;
	CNavArea *GetNearestNavArea( CBaseEntity *pEntity, int nGetNavAreaFlags = GETNAVAREA_CHECK_GROUND, float maxDist = 10000.0f ) const;

	Place GetPlace( const Vector &pos ) const;							// return Place at given coordinate
	const char *PlaceToName( Place place ) const;						// given a place, return its name
	Place NameToPlace( const char *name ) const;						// given a place name, return a place ID or zero if no place is defined
	Place PartialNameToPlace( const char *name ) const;					// given the first part of a place name, return a place ID or zero if no place is defined, or the partial match is ambiguous
	void PrintAllPlaces( void ) const;									// output a list of names to the console
	int PlaceNameAutocomplete( char const *partial, char commands[ COMMAND_COMPLETION_MAXITEMS ][ COMMAND_COMPLETION_ITEM_LENGTH ] );	// Given a partial place name, fill in possible place names for ConCommand autocomplete

	bool GetGroundHeight( const Vector &pos, float *height, Vector *normal = nullptr ) const;		// get the Z coordinate of the topmost ground level below the given point
	bool GetSimpleGroundHeight( const Vector &pos, float *height, Vector *normal = nullptr ) const;// get the Z coordinate of the ground level directly below the given point

	/// increase "danger" weights in the given nav area and nearby ones
	void IncreaseDangerNearby( int teamID, float amount, CNavArea *area, const Vector &pos, float maxRadius, float dangerLimit = -1.0f );
	void DrawDanger( void ) const;										// draw the current danger levels

	void DrawPlayerCounts( void ) const;								// draw the current player counts for each area

	//-------------------------------------------------------------------------------------
	// Auto-generation
	//
	void BeginGeneration( bool incremental = false );					// initiate the generation process
	void BeginAnalysis( bool quitWhenFinished = false );						// re-analyze an existing Mesh.  Determine Hiding Spots, Encounter Spots, etc.

	bool IsGenerating( void ) const		{ return m_generationMode != GENERATE_NONE; }	// return true while a Navigation Mesh is being generated
	const char *GetPlayerSpawnName( void ) const;						// return name of player spawn entity
	void SetPlayerSpawnName( const char *name );						// define the name of player spawn entities
	void AddWalkableSeed( const Vector &pos, const Vector &normal );	// add given walkable position to list of seed positions for map sampling
	void AddWalkableSeeds( void );								// adds walkable positions for any/all positions a mod specifies
	void ClearWalkableSeeds( void )		{ m_walkableSeeds.clear(); }	// erase all walkable seed positions
	void MarkStairAreas( void );

	unsigned int GetGenerationTraceMask( void ) const;			// return the mask used by traces when generating the mesh

	//-------------------------------------------------------------------------------------
	// Edit mode
	//
	unsigned int GetNavPlace( void ) const			{ return m_navPlace; }
	void SetNavPlace( unsigned int place )			{ m_navPlace = place; }

	// Edit callbacks from ConCommands
	void CommandNavDelete( void );										// delete current area
	void CommandNavDeleteMarked( void );								// delete current marked area

	void CommandNavFloodSelect( const CCommand &args );			// select current area and all connected areas, recursively
	void CommandNavToggleSelectedSet( void );							// toggles all areas into/out of the selected set
	void CommandNavStoreSelectedSet( void );							// stores the current selected set for later
	void CommandNavRecallSelectedSet( void );							// restores an older selected set
	void CommandNavAddToSelectedSet( void );							// add current area to selected set
	void CommandNavAddToSelectedSetByID(  const CCommand &args );		// add specified area id to selected set
	void CommandNavRemoveFromSelectedSet( void );						// remove current area from selected set
	void CommandNavToggleInSelectedSet( void );							// add/remove current area from selected set
	void CommandNavClearSelectedSet( void );							// clear the selected set to empty
	void CommandNavBeginSelecting( void );								// start continuously selecting areas into the selected set
	void CommandNavEndSelecting( void );								// stop continuously selecting areas into the selected set
	void CommandNavBeginDragSelecting( void );							// start dragging a selection area
	void CommandNavEndDragSelecting( void );							// stop dragging a selection area
	void CommandNavBeginDragDeselecting( void );						// start dragging a deselection area
	void CommandNavEndDragDeselecting( void );							// stop dragging a deselection area
	void CommandNavRaiseDragVolumeMax( void );							// raise the top of the drag volume
	void CommandNavLowerDragVolumeMax( void );							// lower the top of the drag volume
	void CommandNavRaiseDragVolumeMin( void );							// raise the bottom of the drag volume
	void CommandNavLowerDragVolumeMin( void );							// lower the bottom of the drag volume
	void CommandNavToggleSelecting( bool playSound = true );			// start/stop continuously selecting areas into the selected set
	void CommandNavBeginDeselecting( void );							// start continuously de-selecting areas from the selected set
	void CommandNavEndDeselecting( void );								// stop continuously de-selecting areas from the selected set
	void CommandNavToggleDeselecting( bool playSound = true );			// start/stop continuously de-selecting areas from the selected set
	void CommandNavSelectInvalidAreas( void );							// adds invalid areas to the selected set
	void CommandNavSelectBlockedAreas( void );							// adds blocked areas to the selected set
	void CommandNavSelectObstructedAreas( void );						// adds obstructed areas to the selected set
	void CommandNavSelectDamagingAreas( void );							// adds damaging areas to the selected set
	void CommandNavSelectHalfSpace( const CCommand &args );				// selects all areas that intersect the half-space
	void CommandNavSelectStairs( void );								// adds stairs areas to the selected set

	void CommandNavSplit( void );										// split current area
	void CommandNavMerge( void );										// merge adjacent areas
	void CommandNavMark( const CCommand &args );						// mark an area for further operations
	void CommandNavUnmark( void );										// removes the mark

	void CommandNavBeginArea( void );									// begin creating a new nav area
	void CommandNavEndArea( void );										// end creation of the new nav area

	void CommandNavBeginShiftXY( void );								// begin shifting selected set in the XY plane
	void CommandNavEndShiftXY( void );									// end shifting selected set in the XY plane

	void CommandNavConnect( void );										// connect marked area to selected area
	void CommandNavDisconnect( void );									// disconnect marked area from selected area
	void CommandNavSplice( void );										// create new area in between marked and selected areas
	void CommandNavCrouch( void );										// toggle crouch attribute on current area
	void CommandNavTogglePlaceMode( void );								// switch between normal and place editing
	void CommandNavSetPlaceMode( void );								// switch between normal and place editing
	void CommandNavPlaceFloodFill( void );								// floodfill areas out from current area
	void CommandNavPlaceSet( void );									// sets the Place for the selected set
	void CommandNavPlacePick( void );									// "pick up" the place at the current area
	void CommandNavTogglePlacePainting( void );							// switch between "painting" places onto areas
	void CommandNavMarkUnnamed( void );									// mark an unnamed area for further operations
	void CommandNavCornerSelect( void );								// select a corner on the current area
	void CommandNavCornerRaise( const CCommand &args );					// raise a corner on the current area
	void CommandNavCornerLower( const CCommand &args );					// lower a corner on the current area
	void CommandNavCornerPlaceOnGround( const CCommand &args );			// position a corner on the current area at ground height
	void CommandNavWarpToMark( void );									// warp a spectating local player to the selected mark
	void CommandNavLadderFlip( void );									// Flips the direction a ladder faces
	void CommandNavToggleAttribute( NavAttributeType attribute );		// toggle an attribute on current area
	void CommandNavMakeSniperSpots( void );								// cuts up the marked area into individual areas suitable for sniper spots
	void CommandNavBuildLadder( void );									// builds a nav ladder on the climbable surface under the cursor
	void CommandNavRemoveJumpAreas( void );								// removes jump areas, replacing them with connections
	void CommandNavSubdivide( const CCommand &args );					// subdivide each nav area in X and Y to create 4 new areas - limit min size
	void CommandNavSaveSelected( const CCommand &args );				// Save selected set to disk
	void CommandNavMergeMesh( const CCommand &args );					// Merge a saved selected set into the current mesh
	void CommandNavMarkWalkable( void );

	void AddToDragSelectionSet( CNavArea *pArea );
	void RemoveFromDragSelectionSet( CNavArea *pArea );
	void ClearDragSelectionSet( void );

	CNavArea *GetMarkedArea( void ) const;										// return area marked by user in edit mode
	CNavLadder *GetMarkedLadder( void ) const	{ return m_markedLadder; }		// return ladder marked by user in edit mode

	CNavArea *GetSelectedArea( void ) const		{ return m_selectedArea; }		// return area user is pointing at in edit mode
	CNavLadder *GetSelectedLadder( void ) const	{ return m_selectedLadder; }	// return ladder user is pointing at in edit mode
	void SetMarkedLadder( CNavLadder *ladder );							// mark ladder for further edit operations
	void SetMarkedArea( CNavArea *area );								// mark area for further edit operations

	bool IsContinuouslySelecting( void ) const
	{
		return m_isContinuouslySelecting;
	}

	bool IsContinuouslyDeselecting( void ) const
	{
		return m_isContinuouslyDeselecting;
	}

	void CreateLadder( const Vector &mins, const Vector &maxs, float maxHeightAboveTopArea );
	void CreateLadder( const Vector &top, const Vector &bottom, float width, const Vector2D &ladderDir, float maxHeightAboveTopArea );

	float SnapToGrid( float x, bool forceGrid = false ) const;					// snap given coordinate to generation grid boundary
	Vector SnapToGrid( const Vector& in, bool snapX = true, bool snapY = true, bool forceGrid = false ) const;	// snap given vector's X & Y coordinates to generation grid boundary

	const Vector &GetEditCursorPosition( void ) const	{ return m_editCursorPos; }	// return position of edit cursor
	void StripNavigationAreas( void );
	const char *GetFilename( void ) const;								// return the filename for this map's "nav" file

	/// @todo Remove old select code and make all commands use this selected set
	void AddToSelectedSet( CNavArea *area );							// add area to the currently selected set
	void RemoveFromSelectedSet( CNavArea *area );						// remove area from the currently selected set
	void ClearSelectedSet( void );										// clear the currently selected set to empty
	bool IsSelectedSetEmpty( void ) const;								// return true if the selected set is empty
	bool IsInSelectedSet( const CNavArea *area ) const;					// return true if the given area is in the selected set
	int GetSelecteSetSize( void ) const;
	const NavAreaVector &GetSelectedSet( void ) const;					// return the selected set

	/**
	 * Apply the functor to all navigation areas in the Selected Set,
	 * or the current selected area.
	 * If functor returns false, stop processing and return false.
	 */
	template < typename Functor >
	bool ForAllSelectedAreas( Functor &func )
	{
		if (IsSelectedSetEmpty())
		{
			CNavArea *area = GetSelectedArea();

			if (area)
			{
				if (func( area ) == false)
					return false;
			}
		}
		else
		{
			for ( CNavArea *area : m_selectedSet )
			{
				if (func( area ) == false)
					return false;
			}
		}

		return true;
	}

	//-------------------------------------------------------------------------------------
	/**
	 * Apply the functor to all navigation areas.
	 * If functor returns false, stop processing and return false.
	 */
	template < typename Functor >
	bool ForAllAreas( Functor &func )
	{
		for ( CNavArea *area : TheNavAreas )
		{
			if (func( area ) == false)
				return false;
		}

		return true;
	}

	// const version of the above
	template < typename Functor >
	bool ForAllAreas( Functor &func ) const
	{
		for ( const CNavArea *area : TheNavAreas )
		{
			if (func( area ) == false)
				return false;
		}

		return true;
	}

	//-------------------------------------------------------------------------------------
	/**
	 * Apply the functor to all navigation areas that overlap the given extent.
	 * If functor returns false, stop processing and return false.
	 */
	template < typename Functor >
	bool ForAllAreasOverlappingExtent( Functor &func, const Extent &extent )
	{
		CVProfScope _( "CNavMesh::ForAllAreasOverlappingExtent", 0, "NextBot", false, BUDGETFLAG_OTHER );

		if ( m_grid.empty() )
		{
			return true;
		}
		static unsigned int searchMarker = RandomInt(0, 1024*1024 );
		if ( ++searchMarker == 0 )
		{
			++searchMarker;
		}

		Extent areaExtent;

		// get list in cell that contains position
		int startX = WorldToGridX( extent.lo.x );
		int endX = WorldToGridX( extent.hi.x );
		int startY = WorldToGridY( extent.lo.y );
		int endY = WorldToGridY( extent.hi.y );

		for( int x = startX; x <= endX; ++x )
		{
			for( int y = startY; y <= endY; ++y )
			{
				int iGrid = x + y*m_gridSizeX;
				if ( iGrid >= std::ssize( m_grid ) )
				{
					ExecuteNTimes( 10, [&]{ Warning( "** Walked off of the CNavMesh::m_grid in ForAllAreasOverlappingExtent()\n" ); } );
					return true;
				}

				NavAreaVector *areaVector = &m_grid[ iGrid ];

				// find closest area in this cell
				for ( CNavArea *area : *areaVector )
				{
					// skip if we've already visited this area
					if ( area->m_nearNavSearchMarker == searchMarker )
						continue;

					// mark as visited
					area->m_nearNavSearchMarker = searchMarker;
					area->GetExtent( &areaExtent );

					if ( extent.IsOverlapping( areaExtent ) )
					{
						if ( func( area ) == false )
							return false;
					}
				}
			}
		}
		return true;
	}

	template < typename Functor >
	bool ForAllAreasInRadius( Functor &func, const Vector &pos, float radius )
	{
		// use a unique marker for this method, so it can be used within a SearchSurroundingArea() call
		static unsigned int searchMarker = RandomInt(0, 1024*1024 );

		++searchMarker;

		if ( searchMarker == 0 )
		{
			++searchMarker;
		}

		// get list in cell that contains position
		int originX = WorldToGridX( pos.x );
		int originY = WorldToGridY( pos.y );
		int shiftLimit = std::ceil( radius / m_gridCellSize );
		float radiusSq = radius * radius;
		if ( radius == 0.0f )
		{
			shiftLimit = std::max( m_gridSizeX, m_gridSizeY );	// range 0 means all areas
		}

		for( int x = originX - shiftLimit; x <= originX + shiftLimit; ++x )
		{
			if ( x < 0 || x >= m_gridSizeX )
				continue;

			for( int y = originY - shiftLimit; y <= originY + shiftLimit; ++y )
			{
				if ( y < 0 || y >= m_gridSizeY )
					continue;

				NavAreaVector *areaVector = &m_grid[ x + y*m_gridSizeX ];

				// find closest area in this cell
				for ( CNavArea *area : *areaVector )
				{
					// skip if we've already visited this area
					if ( area->m_nearNavSearchMarker == searchMarker )
						continue;

					// mark as visited
					area->m_nearNavSearchMarker = searchMarker;

					float distSq = ( area->GetCenter() - pos ).LengthSqr();

					if ( ( distSq <= radiusSq ) || ( radiusSq == 0 ) )
					{
						if ( func( area ) == false )
							return false;
					}
				}
			}
		}
		return true;
	}

	//-------------------------------------------------------------------------------------
	/**
	 * Apply the functor to all navigation ladders.
	 * If functor returns false, stop processing and return false.
	 */
	template < typename Functor >
	bool ForAllLadders( Functor &func )
	{
		for ( int i=0; i<std::ssize( m_ladders ); ++i )
		{
			CNavLadder *ladder = m_ladders[i];

			if (func( ladder ) == false)
				return false;
		}

		return true;
	}

	//-------------------------------------------------------------------------------------
	/**
	 * Apply the functor to all navigation ladders.
	 * If functor returns false, stop processing and return false.
	 */
	template < typename Functor >
	bool ForAllLadders( Functor &func ) const
	{
		for ( int i=0; i<std::ssize( m_ladders ); ++i )
		{
			const CNavLadder *ladder = m_ladders[i];

			if (func( ladder ) == false)
				return false;
		}

		return true;
	}

	//-------------------------------------------------------------------------------------
	/**
	 * tests a new area for connections to adjacent pre-existing areas
	 */
	template < typename Functor > void StitchAreaIntoMesh( CNavArea *area, NavDirType dir, Functor &func );

	//-------------------------------------------------------------------------------------
	/**
	 * Use the functor to test if an area is needing stitching into the existing nav mesh.
	 * The functor is different from how we normally use functors - it does no processing,
	 * and it's return value is true if the area is in the new set to be stiched, and false
	 * if it's a pre-existing area.
	 */
	template < typename Functor >
		bool StitchMesh( Functor &func )
	{
		for ( CNavArea *area : TheNavAreas )
		{
			if ( func( area ) )
			{
				StitchAreaIntoMesh( area, NORTH, func );
				StitchAreaIntoMesh( area, SOUTH, func );
				StitchAreaIntoMesh( area, EAST, func );
				StitchAreaIntoMesh( area, WEST, func );
			}
		}

		return true;
	}

	NavLadderVector& GetLadders( void ) { return m_ladders; }	// Returns the list of ladders
	CNavLadder *GetLadderByID( unsigned int id ) const;

	std::vector< CNavArea * >& GetTransientAreas( void ) { return m_transientAreas; }

	enum EditModeType
	{
		NORMAL,				// normal mesh editing
		PLACE_PAINTING,		// in place painting mode
		CREATING_AREA,		// creating a new nav area
		CREATING_LADDER,	// creating a nav ladder
		DRAG_SELECTING,		// drag selecting a set of areas
		SHIFTING_XY,		// shifting selected set in XY plane
		SHIFTING_Z,			// shifting selected set in Z plane
	};
	EditModeType GetEditMode( void ) const;						// return the current edit mode
	void SetEditMode( EditModeType mode );						// change the edit mode
	bool IsEditMode( EditModeType mode ) const;					// return true if current mode matches given mode

	bool FindNavAreaOrLadderAlongRay( const Vector &start, const Vector &end, CNavArea **area, CNavLadder **ladder, CNavArea *ignore = nullptr );

	void PostProcessCliffAreas();
	void SimplifySelectedAreas( void );	// Simplifies the selected set by reducing to 1x1 areas and re-merging them up with loosened tolerances

protected:
	void PostCustomAnalysis( void ) { }					// invoked when custom analysis step is complete
	bool FindActiveNavArea( void );								// Finds the area or ladder the local player is currently pointing at.  Returns true if a surface was hit by the traceline.
	void RemoveNavArea( CNavArea *area );				// remove an area from the grid
	bool FindGroundForNode( Vector *pos, Vector *normal );
	void GenerateNodes( const Extent &bounds );
	void RemoveNodes( void );

	bool IsMeshVisibilityGenerated( void ) const	{ return false; }	// mesh visibility is not generated (costly to compute and store)

private:
	friend class CNavArea;
	friend class CNavNode;
	friend class CNavUIBasePanel;

	mutable std::vector< NavAreaVector > m_grid;
	float m_gridCellSize;										// the width/height of a grid cell for spatially partitioning nav areas for fast access
	int m_gridSizeX;
	int m_gridSizeY;
	float m_minX;
	float m_minY;
	unsigned int m_areaCount;									// total number of nav areas

	bool m_isLoaded;											// true if a Navigation Mesh has been loaded
	bool m_isOutOfDate;											// true if the Navigation Mesh is older than the actual BSP
	bool m_isAnalyzed;											// true if the Navigation Mesh needs analysis

	enum { HASH_TABLE_SIZE = 256 };
	CNavArea *m_hashTable[ HASH_TABLE_SIZE ];					// hash table to optimize lookup by ID
	int ComputeHashKey( unsigned int id ) const;				// returns a hash key for the given nav area ID

	int WorldToGridX( float wx ) const;							// given X component, return grid index
	int WorldToGridY( float wy ) const;							// given Y component, return grid index
	void AllocateGrid( float minX, float maxX, float minY, float maxY );	// clear and reset the grid to the given extents
	void GridToWorld( int gridX, int gridY, Vector *pos ) const;

	void AddNavArea( CNavArea *area );							// add an area to the grid

	void DestroyNavigationMesh( bool incremental = false );		// free all resources of the mesh and reset it to empty state
	void DestroyHidingSpots( void );

	void ComputeBattlefrontAreas( void );						// determine areas where rushing teams will first meet

	//----------------------------------------------------------------------------------
	// Place directory
	//
	char **m_placeName;											// master directory of place names (ie: "places")
	unsigned int m_placeCount;									// number of "places" defined in placeName[]
	void LoadPlaceDatabase( void );								// load the place names from a file

	//----------------------------------------------------------------------------------
	// Edit mode
	//
	EditModeType m_editMode;									// the current edit mode
	bool m_isEditing;											// true if in edit mode

	unsigned int m_navPlace;									// current navigation place for editing
	void OnEditModeStart( void );								// called when edit mode has just been enabled
	void DrawEditMode( void );									// draw navigation areas
	void OnEditModeEnd( void );									// called when edit mode has just been disabled
	void UpdateDragSelectionSet( void );							// update which areas are overlapping the drag selected bounds
	Vector m_editCursorPos;										// current position of the cursor
	CNavArea *m_markedArea;										// currently marked area for edit operations
	CNavArea *m_selectedArea;									// area that is selected this frame
	CNavArea *m_lastSelectedArea;								// area that was selected last frame
	NavCornerType m_markedCorner;								// currently marked corner for edit operations
	Vector m_anchor;											// first corner of an area being created
	bool m_isPlacePainting;										// if true, we set an area's place by pointing at it
	bool m_splitAlongX;											// direction the selected nav area would be split
	float m_splitEdge;											// location of the possible split

	bool m_climbableSurface;									// if true, the cursor is pointing at a climable surface
	Vector m_surfaceNormal;										// Normal of the surface the cursor is pointing at
	Vector m_ladderAnchor;										// first corner of a ladder being created
	Vector m_ladderNormal;										// Normal of the surface of the ladder being created
	CNavLadder *m_selectedLadder;								// ladder that is selected this frame
	CNavLadder *m_lastSelectedLadder;							// ladder that was selected last frame
	CNavLadder *m_markedLadder;									// currently marked ladder for edit operations

	bool FindLadderCorners( Vector *c1, Vector *c2, Vector *c3 );	// computes the other corners of a ladder given m_ladderAnchor, m_editCursorPos, and m_ladderNormal

	void GetEditVectors( Vector *pos, Vector *forward );		// Gets the eye position and view direction of the editing player

	CountdownTimer m_showAreaInfoTimer;							// Timer that controls how long area info is displayed

	NavAreaVector m_selectedSet;								// all currently selected areas
	NavAreaVector m_dragSelectionSet;							// all areas in the current drag selection
	bool m_isContinuouslySelecting;								// if true, we are continuously adding to the selected set
	bool m_isContinuouslyDeselecting;							// if true, we are continuously removing from the selected set

	bool m_bIsDragDeselecting;
	int m_nDragSelectionVolumeZMax;
	int m_nDragSelectionVolumeZMin;

	void DoToggleAttribute( CNavArea *area, NavAttributeType attribute );		// toggle an attribute on given area

	//----------------------------------------------------------------------------------
	// Auto-generation
	//
	bool UpdateGeneration( float maxTime = 0.25f );				// process the auto-generation for 'maxTime' seconds. return false if generation is complete.

	void BeginCustomAnalysis( bool bIncremental ) {}
	void EndCustomAnalysis() {}

	CNavNode *m_currentNode;									// the current node we are sampling from
	NavDirType m_generationDir;
	CNavNode *AddNode( const Vector &destPos, const Vector &destNormal, NavDirType dir, CNavNode *source, bool isOnDisplacement, float obstacleHeight, float flObstacleStartDist, float flObstacleEndDist );		// add a nav node and connect it, update current node

	NavLadderVector m_ladders;									// list of ladder navigation representations
	void BuildLadders( void );
	void DestroyLadders( void );

	bool SampleStep( void );									// sample the walkable areas of the map
	void CreateNavAreasFromNodes( void );						// cover all of the sampled nodes with nav areas

	bool TestArea( CNavNode *node, int width, int height );		// check if an area of size (width, height) can fit, starting from node as upper left corner
	int BuildArea( CNavNode *node, int width, int height );		// create a CNavArea of size (width, height) starting fom node at upper left corner
	bool CheckObstacles( CNavNode *node, int width, int height, int x, int y );

	void MarkPlayerClipAreas( void );
	void MarkJumpAreas( void );
	void StichAndRemoveJumpAreas( void );
	void RemoveJumpAreas( void );
	void SquareUpAreas( void );
	void MergeGeneratedAreas( void );
	void ConnectGeneratedAreas( void );
	void FixUpGeneratedAreas( void );
	void FixCornerOnCornerAreas( void );
	void FixConnections( void );
	void SplitAreasUnderOverhangs( void );
	void ValidateNavAreaConnections( void );
	void StitchGeneratedAreas( void );							// Stitches incrementally-generated areas into the existing mesh
	void StitchAreaSet( std::vector< CNavArea * > *areas );		// Stitches an arbitrary set of areas into the existing mesh
	void HandleObstacleTopAreas( void );						// Handles fixing/generating areas on top of slim obstacles such as fences and railings
	void RaiseAreasWithInternalObstacles();
	void CreateObstacleTopAreas();
	bool CreateObstacleTopAreaIfNecessary( CNavArea *area, CNavArea *areaOther, NavDirType dir, bool bMultiNode );
	void RemoveOverlappingObstacleTopAreas();

	enum GenerationStateType
	{
		SAMPLE_WALKABLE_SPACE,
		CREATE_AREAS_FROM_SAMPLES,
		FIND_HIDING_SPOTS,
		FIND_ENCOUNTER_SPOTS,
		FIND_SNIPER_SPOTS,
		FIND_EARLIEST_OCCUPY_TIMES,
		FIND_LIGHT_INTENSITY,
		COMPUTE_MESH_VISIBILITY,
		CUSTOM,													// mod-specific generation step
		SAVE_NAV_MESH,

		NUM_GENERATION_STATES
	}
	m_generationState;											// the state of the generation process
	enum GenerationModeType
	{
		GENERATE_NONE,
		GENERATE_FULL,
		GENERATE_INCREMENTAL,
		GENERATE_SIMPLIFY,
		GENERATE_ANALYSIS_ONLY,
	}
	m_generationMode;											// true while a Navigation Mesh is being generated
	int m_generationIndex;										// used for iterating nav areas during generation process
	int m_sampleTick;											// counter for displaying pseudo-progress while sampling walkable space
	bool m_bQuitWhenFinished;
	float m_generationStartTime;
	Extent m_simplifyGenerationExtent;

	char *m_spawnName;											// name of player spawn entity, used to initiate sampling

	struct WalkableSeedSpot
	{
		Vector pos;
		Vector normal;
	};
	std::vector< WalkableSeedSpot > m_walkableSeeds;				// list of walkable seed spots for sampling

	CNavNode *GetNextWalkableSeedNode( void );					// return the next walkable seed as a node
	int m_seedIdx;
	int m_hostThreadModeRestoreValue;							// stores the value of host_threadmode before we changed it

	void BuildTransientAreaList( void );
	std::vector< CNavArea * > m_transientAreas;

	void UpdateAvoidanceObstacleAreas( void );
	std::vector< CNavArea * > m_avoidanceObstacleAreas;
	std::vector< INavAvoidanceObstacle * > m_avoidanceObstacles;

	void UpdateBlockedAreas( void );
	std::vector< CNavArea * > m_blockedAreas;

	std::vector< int > m_storedSelectedSet;						// "Stored" selected set, so we can do some editing and then restore the old selected set.  Done by ID, so we don't have to worry about split/delete/etc.

	void BeginVisibilityComputations( void );
	void EndVisibilityComputations( void );

	void TestAllAreasForBlockedStatus( void );					// Used to update blocked areas after a round restart. Need to delay so the map logic has all fired.
	CountdownTimer m_updateBlockedAreasTimer;

	//- Counter-Strike ----------------------------------------------------------------------------------
public:
	void ClearPlayerCounts( void );										///< zero player counts in all areas

	void ResetDMSpawns( void );

private:
	void MaintainChickenPopulation( void );
	int m_desiredChickenCount;
	CountdownTimer m_refreshChickenTimer;
	std::vector< CHandle< CBaseEntity > > m_chickenVector;

	void MaintainDMSpawnPopulation( void );
	int m_desiredDMSpawns;
	int m_consecutiveFailedAttempts;
	CountdownTimer m_refreshDMSpawnTimer;
	std::vector< CHandle< CBaseEntity > > m_DMSpawnVector;

	bool IsSpawnBlockedByTrigger( Vector pos );

	int AllEdictsAlongRay( CBaseEntity **pList, int listMax, const Ray_t &ray, int flagMask );
};

// the global singleton interface
extern CNavMesh *TheNavMesh;




class CNavNode
{
public:
	CNavNode( const Vector &pos, const Vector &normal, CNavNode *parent, bool onDisplacement );
	~CNavNode();

	static CNavNode *GetNode( const Vector &pos );					///< return navigation node at the position, or NULL if none exists
	static void CleanupGeneration();

	CNavNode *GetConnectedNode( NavDirType dir ) const;				///< get navigation node connected in given direction, or NULL if cant go that way
	const Vector *GetPosition( void ) const;
	const Vector *GetNormal( void ) const		{ return &m_normal; }
	unsigned int GetID( void ) const			{ return m_id; }

	static CNavNode *GetFirst( void )			{ return m_list; }
	static unsigned int GetListLength( void )	{ return m_listLength; }
	CNavNode *GetNext( void )					{ return m_next; }

	void Draw( void );

	void ConnectTo( CNavNode *node, NavDirType dir, float obstacleHeight, float flObstacleStartDist, float flObstacleEndDist );		///< create a connection FROM this node TO the given node, in the given direction
	CNavNode *GetParent( void ) const;

	void MarkAsVisited( NavDirType dir );							///< mark the given direction as having been visited
	BOOL HasVisited( NavDirType dir );								///< return true if the given direction has already been searched
	BOOL IsBiLinked( NavDirType dir ) const;						///< node is bidirectionally linked to another node in the given direction
	BOOL IsClosedCell( void ) const;								///< node is the NW corner of a bi-linked quad of nodes

	void Cover( void )				{ m_isCovered = true; }			///< @todo Should pass in area that is covering
	BOOL IsCovered( void ) const	{ return m_isCovered; }			///< return true if this node has been covered by an area

	void AssignArea( CNavArea *area );								///< assign the given area to this node
	CNavArea *GetArea( void ) const;								///< return associated area

	void SetAttributes( int bits )		{ m_attributeFlags = bits; }
	int GetAttributes( void ) const		{ return m_attributeFlags; }
	float GetGroundHeightAboveNode( NavCornerType cornerType ) const;	///< return ground height above node in given corner direction (NUM_CORNERS for highest in any direction)
	bool IsBlockedInAnyDirection( void) const;						///< return true if the node is blocked in any direction

	bool IsOnDisplacement( void ) const				{ return m_isOnDisplacement; }

private:
	friend class CNavMesh;

	bool TestForCrouchArea( NavCornerType cornerNum, const Vector& mins, const Vector& maxs, float *groundHeightAboveNode );
	void CheckCrouch( void );

	Vector m_pos;													///< position of this node in the world
	Vector m_normal;												///< surface normal at this location
	CNavNode *m_to[ NUM_DIRECTIONS ];								///< links to north, south, east, and west. NULL if no link
	float  m_obstacleHeight[ NUM_DIRECTIONS ];						///< obstacle height (delta from nav node z position) that must be climbed to reach next node in this direction
	float  m_obstacleStartDist[ NUM_DIRECTIONS ];					///< distance along this direction to reach the beginning of the obstacle
	float  m_obstacleEndDist[ NUM_DIRECTIONS ];						///< distance along this direction to reach the end of the obstacle
	unsigned int m_id;												///< unique ID of this node
	int	m_attributeFlags;											///< set of attribute bit flags (see NavAttributeType)

	static CNavNode *m_list;										///< the master list of all nodes for this map
	static unsigned int m_listLength;
	static unsigned int m_nextID;
	CNavNode *m_next;												///< next link in master list
	CNavNode *m_nextAtXY;											///< next link at a particular position

	// below are only needed when generating
	unsigned char m_visited;										///< flags for automatic node generation. If direction bit is clear, that direction hasn't been explored yet.
	CNavNode *m_parent;												///< the node prior to this in the search, which we pop back to when this node's search is done (a stack)
	bool m_isCovered;												///< true when this node is "covered" by a CNavArea
	CNavArea *m_area;												///< the area this node is contained within

	bool m_isBlocked[ NUM_CORNERS ];
	bool m_crouch[ NUM_CORNERS ];
	float m_groundHeightAboveNode[ NUM_CORNERS ];
	bool m_isOnDisplacement;
};

template< typename CostFunctor >
bool NavAreaBuildPath( CNavArea *startArea, CNavArea *goalArea, const Vector *goalPos, CostFunctor &costFunc, CNavArea **closestArea = nullptr, float maxPathLength = 0.0f, int teamID = TEAM_ANY, bool ignoreNavBlockers = false )
{
	CVProfScope _( "NavAreaBuildPath", 0, "NextBotSpiky", false, BUDGETFLAG_OTHER );

	if ( closestArea )
	{
		*closestArea = startArea;
	}

	bool isDebug = ( g_DebugPathfindCounter-- > 0 );

	if (startArea == nullptr)
		return false;

	if (goalArea != nullptr && goalArea->IsBlocked( teamID, ignoreNavBlockers ))
		goalArea = nullptr;

	if (goalArea == nullptr && goalPos == nullptr)
		return false;

	startArea->SetParent( nullptr );

	// if we are already in the goal area, build trivial path
	if (startArea == goalArea)
	{
		goalArea->SetParent( nullptr );
		return true;
	}

	// determine actual goal position
	Vector actualGoalPos = (goalPos) ? *goalPos : goalArea->GetCenter();

	// start search
	CNavArea::ClearSearchLists();

	// compute estimate of path length
	/// @todo Cost might work as "manhattan distance"
	startArea->SetTotalCost( (startArea->GetCenter() - actualGoalPos).Length() );

	float initCost = costFunc( startArea, nullptr, nullptr, nullptr, -1.0f );
	if (initCost < 0.0f)
		return false;
	startArea->SetCostSoFar( initCost );
	startArea->SetPathLengthSoFar( 0.0 );

	startArea->AddToOpenList();

	// keep track of the area we visit that is closest to the goal
	if (closestArea)
		*closestArea = startArea;
	float closestAreaDist = startArea->GetTotalCost();

	// do A* search
	while( !CNavArea::IsOpenListEmpty() )
	{
		// get next area to check
		CNavArea *area = CNavArea::PopOpenList();

		if ( isDebug )
		{
			area->DrawFilled( 0, 255, 0, 128, 30.0f );
		}

		// don't consider blocked areas
		if ( area->IsBlocked( teamID, ignoreNavBlockers ) )
			continue;

		// check if we have found the goal area or position
		if (area == goalArea || (goalArea == nullptr && goalPos && area->Contains( *goalPos )))
		{
			if (closestArea)
			{
				*closestArea = area;
			}

			return true;
		}

		// search adjacent areas
		enum SearchType
		{
			SEARCH_FLOOR, SEARCH_LADDERS, SEARCH_ELEVATORS
		};
		SearchType searchWhere = SEARCH_FLOOR;
		int searchIndex = 0;

		int dir = NORTH;
		const NavConnectVector *floorList = area->GetAdjacentAreas( NORTH );

		bool ladderUp = true;
		const NavLadderConnectVector *ladderList = nullptr;
		enum { AHEAD = 0, LEFT, RIGHT, BEHIND, NUM_TOP_DIRECTIONS };
		int ladderTopDir = AHEAD;
		bool bHaveMaxPathLength = ( maxPathLength > 0.0f );
		float length = -1;

		while( true )
		{
			CNavArea *newArea = nullptr;
			NavTraverseType how;
			const CNavLadder *ladder = nullptr;
			const CFuncElevator *elevator = nullptr;

			//
			// Get next adjacent area - either on floor or via ladder
			//
			if ( searchWhere == SEARCH_FLOOR )
			{
				// if exhausted adjacent connections in current direction, begin checking next direction
				if ( searchIndex >= std::ssize( *floorList ) )
				{
					++dir;

					if ( dir == NUM_DIRECTIONS )
					{
						// checked all directions on floor - check ladders next
						searchWhere = SEARCH_LADDERS;

						ladderList = area->GetLadders( CNavLadder::LADDER_UP );
						searchIndex = 0;
						ladderTopDir = AHEAD;
					}
					else
					{
						// start next direction
						floorList = area->GetAdjacentAreas( (NavDirType)dir );
						searchIndex = 0;
					}

					continue;
				}

				const NavConnect &floorConnect = (*floorList)[ searchIndex ];
				newArea = floorConnect.area;
				length = floorConnect.length;
				how = (NavTraverseType)dir;
				++searchIndex;

			}
			else if ( searchWhere == SEARCH_LADDERS )
			{
				if ( searchIndex >= std::ssize( *ladderList ) )
				{
					if ( !ladderUp )
					{
						// checked both ladder directions - check elevators next
						searchWhere = SEARCH_ELEVATORS;
						searchIndex = 0;
						ladder = nullptr;
					}
					else
					{
						// check down ladders
						ladderUp = false;
						ladderList = area->GetLadders( CNavLadder::LADDER_DOWN );
						searchIndex = 0;
					}
					continue;
				}

				if ( ladderUp )
				{
					ladder = (*ladderList)[ searchIndex ].ladder;

					// do not use BEHIND connection, as its very hard to get to when going up a ladder
					if ( ladderTopDir == AHEAD )
					{
						newArea = ladder->m_topForwardArea;
					}
					else if ( ladderTopDir == LEFT )
					{
						newArea = ladder->m_topLeftArea;
					}
					else if ( ladderTopDir == RIGHT )
					{
						newArea = ladder->m_topRightArea;
					}
					else
					{
						++searchIndex;
						ladderTopDir = AHEAD;
						continue;
					}

					how = GO_LADDER_UP;
					++ladderTopDir;
				}
				else
				{
					newArea = (*ladderList)[ searchIndex ].ladder->m_bottomArea;
					how = GO_LADDER_DOWN;
					ladder = (*ladderList)[ searchIndex ].ladder;
					++searchIndex;
				}

				if ( newArea == nullptr )
					continue;

				length = -1.0f;
			}
			else // if ( searchWhere == SEARCH_ELEVATORS )
			{
				elevator = nullptr;
				break;
			}

			// don't backtrack
			if ( newArea == area )
				continue;

			// don't consider blocked areas
			if ( newArea->IsBlocked( teamID, ignoreNavBlockers ) )
				continue;

			float newCostSoFar = costFunc( newArea, area, ladder, elevator, length );

			// check if cost functor says this area is a dead-end
			if ( newCostSoFar < 0.0f )
				continue;

			// stop if path length limit reached
			if ( bHaveMaxPathLength )
			{
				// keep track of path length so far
				float deltaLength = ( newArea->GetCenter() - area->GetCenter() ).Length();
				float newLengthSoFar = area->GetPathLengthSoFar() + deltaLength;
				if ( newLengthSoFar > maxPathLength )
					continue;

				newArea->SetPathLengthSoFar( newLengthSoFar );
			}

			if ( ( newArea->IsOpen() || newArea->IsClosed() ) && newArea->GetCostSoFar() <= newCostSoFar )
			{
				// this is a worse path - skip it
				continue;
			}
			else
			{
				// compute estimate of distance left to go
				float distSq = ( newArea->GetCenter() - actualGoalPos ).LengthSqr();
				float newCostRemaining = ( distSq > 0.0 ) ? FastSqrt( distSq ) : 0.0 ;

				// track closest area to goal in case path fails
				if ( closestArea && newCostRemaining < closestAreaDist )
				{
					*closestArea = newArea;
					closestAreaDist = newCostRemaining;
				}

				newArea->SetCostSoFar( newCostSoFar );
				newArea->SetTotalCost( newCostSoFar + newCostRemaining );

				if ( newArea->IsClosed() )
				{
					newArea->RemoveFromClosedList();
				}

				if ( newArea->IsOpen() )
				{
					// area already on open list, update the list order to keep costs sorted
					newArea->UpdateOnOpenList();
				}
				else
				{
					newArea->AddToOpenList();
				}

				newArea->SetParent( area, how );
			}
		}

		// we have searched this area
		area->AddToClosedList();
	}

	return false;
}

template< typename CostFunctor >
float NavAreaTravelDistance( CNavArea *startArea, CNavArea *endArea, CostFunctor &costFunc, float maxPathLength = 0.0f )
{
	if (startArea == nullptr)
		return -1.0f;

	if (endArea == nullptr)
		return -1.0f;

	if (startArea == endArea)
		return 0.0f;

	// compute path between areas using given cost heuristic
	if (NavAreaBuildPath( startArea, endArea, nullptr, costFunc, nullptr, maxPathLength ) == false)
		return -1.0f;

	// compute distance along path
	float distance = 0.0f;
	for( CNavArea *area = endArea; area->GetParent(); area = area->GetParent() )
	{
		distance += (area->GetCenter() - area->GetParent()->GetCenter()).Length();
	}

	return distance;
}

// ==========================================================================================
// cs navigation (former :cstrike15.nav)
// ==========================================================================================

class CCSNavPath
{
public:
	CCSNavPath( void )
	{
		m_segmentCount = 0;
	}

	struct PathSegment
	{
		CNavArea *area;											///< the area along the path
		NavTraverseType how;									///< how to enter this area from the previous one
		Vector pos;												///< our movement goal position at this point in the path
		const CNavLadder *ladder;								///< if "how" refers to a ladder, this is it
	};

	const PathSegment * operator[] ( int i ) const		{ return (i >= 0 && i < m_segmentCount) ? &m_path[i] : nullptr; }
	const PathSegment *GetSegment( int i ) const		{ return (i >= 0 && i < m_segmentCount) ? &m_path[i] : nullptr; }
	int GetSegmentCount( void ) const					{ return m_segmentCount; }
	const Vector &GetEndpoint( void ) const				{ return m_path[ m_segmentCount-1 ].pos; }
	bool IsAtEnd( const Vector &pos ) const;					///< return true if position is at the end of the path

	float GetLength( void ) const;								///< return length of path from start to finish
	bool GetPointAlongPath( float distAlong, Vector *pointOnPath ) const;	///< return point a given distance along the path - if distance is out of path bounds, point is clamped to start/end

	/// return the node index closest to the given distance along the path without going over - returns (-1) if error
	int GetSegmentIndexAlongPath( float distAlong ) const;

	bool IsValid( void ) const	{ return (m_segmentCount > 0); }
	void Invalidate( void )		{ m_segmentCount = 0; }

	void Draw( const Vector &color = Vector( 1.0f, 0.3f, 0 ) );	///< draw the path for debugging

	/// compute closest point on path to given point
	bool FindClosestPointOnPath( const Vector *worldPos, int startIndex, int endIndex, Vector *close ) const;

	void Optimize( void );

	/**
	 * Compute shortest path from 'start' to 'goal' via A* algorithm.
	 * If returns true, path was build to the goal position.
	 * If returns false, path may either be invalid (use IsValid() to check), or valid but
	 * doesn't reach all the way to the goal.
	 */
	template< typename CostFunctor >
	bool Compute( const Vector &start, const Vector &goal, CostFunctor &costFunc )
	{
		Invalidate();

		CNavArea *startArea = TheNavMesh->GetNearestNavArea( start + Vector( 0.0f, 0.0f, 1.0f ) );
		if (startArea == nullptr)
		{
			return false;
		}

		CNavArea *goalArea = TheNavMesh->GetNavArea( goal );

		// if we are already in the goal area, build trivial path
		if (startArea == goalArea)
		{
			BuildTrivialPath( start, goal );
			return true;
		}

		// make sure path end position is on the ground
		Vector pathEndPosition = goal;
		if (goalArea)
		{
			pathEndPosition.z = goalArea->GetZ( pathEndPosition );
		}
		else
		{
			TheNavMesh->GetGroundHeight( pathEndPosition, &pathEndPosition.z );
		}

		//
		// Compute shortest path to goal
		//
		CNavArea *closestArea;
		bool pathResult = NavAreaBuildPath( startArea, goalArea, &goal, costFunc, &closestArea );

		//
		// Build path by following parent links
		//

		// get count
		int count = 0;
		CNavArea *area;
		for( area = closestArea; area; area = area->GetParent() )
		{
			++count;
		}

		// save room for endpoint
		if (count > MAX_PATH_SEGMENTS-1)
		{
			count = MAX_PATH_SEGMENTS-1;
		}

		if (count == 0)
		{
			return false;
		}

		if (count == 1)
		{
			BuildTrivialPath( start, goal );
			return true;
		}

		// build path
		m_segmentCount = count;
		for( area = closestArea; count && area; area = area->GetParent() )
		{
			--count;
			m_path[ count ].area = area;
			m_path[ count ].how = area->GetParentHow();
		}

		// compute path positions
		if (ComputePathPositions() == false)
		{
			//PrintIfWatched( "CNavPath::Compute: Error building path\n" );
			Invalidate();
			return false;
		}

		// append path end position
		m_path[ m_segmentCount ].area = closestArea;
		m_path[ m_segmentCount ].pos = pathEndPosition;
		m_path[ m_segmentCount ].ladder = nullptr;
		m_path[ m_segmentCount ].how = NUM_TRAVERSE_TYPES;
		++m_segmentCount;

		return pathResult;
	}

private:
	enum { MAX_PATH_SEGMENTS = 256 };
	PathSegment m_path[ MAX_PATH_SEGMENTS ];
	int m_segmentCount;

	bool ComputePathPositions( void );									///< determine actual path positions
	bool BuildTrivialPath( const Vector &start, const Vector &goal );	///< utility function for when start and goal are in the same area

	int FindNextOccludedNode( int anchor );								///< used by Optimize()
};

class CStuckMonitor
{
public:
	CStuckMonitor( void );

	void Reset( void );
	void Update( CImprovLocomotor *improv );
	bool IsStuck( void ) const		{ return m_isStuck; }

	float GetDuration( void ) const	{ return (m_isStuck) ? m_stuckTimer.GetElapsedTime() : 0.0f; }

private:
	bool m_isStuck;													///< if true, we are stuck
	Vector m_stuckSpot;												///< the location where we became stuck
	IntervalTimer m_stuckTimer;										///< how long we have been stuck

	enum { MAX_VEL_SAMPLES = 5 };
	float m_avgVel[ MAX_VEL_SAMPLES ];
	int m_avgVelIndex;
	int m_avgVelCount;
	Vector m_lastCentroid;
	float m_lastTime;
};

class CNavPathFollower
{
public:
	CNavPathFollower( void );

	void SetImprov( CImprovLocomotor *improv ) { m_improv = improv; }
	void SetPath( CCSNavPath *path ) { m_path = path; }

	void Reset( void );

	void Update( float deltaT, bool avoidObstacles = true );		///< move improv along path
	void Debug( bool status )		{ m_isDebug = status; }			///< turn debugging on/off

	bool IsStuck( void ) const		{ return m_stuckMonitor.IsStuck(); }	///< return true if improv is stuck
	void ResetStuck( void )			{ m_stuckMonitor.Reset(); }
	float GetStuckDuration( void ) const	{ return m_stuckMonitor.GetDuration(); }	///< return how long we've been stuck

	void FeelerReflexAdjustment( Vector *goalPosition, float height = -1.0f );	///< adjust goal position if "feelers" are touched

private:
	CImprovLocomotor *m_improv;										///< who is doing the path following

	CCSNavPath *m_path;												///< the path being followed

	int m_segmentIndex;												///< the point on the path the improv is moving towards
	int m_behindIndex;												///< index of the node on the path just behind us
	Vector m_goal;													///< last computed follow goal

	bool m_isLadderStarted;

	bool m_isDebug;

	int FindOurPositionOnPath( Vector *close, bool local ) const;	///< return the closest point to our current position on current path
	int FindPathPoint( float aheadRange, Vector *point, int *prevIndex );	///< compute a point a fixed distance ahead along our path.

	CStuckMonitor m_stuckMonitor;
};



template< typename CostFunctor >
float NavAreaTravelDistance( const Vector &startPos, const Vector &goalPos, CostFunctor &costFunc )
{
	CNavArea *startArea = TheNavMesh->GetNearestNavArea( startPos );
	if (startArea == nullptr)
	{
		return -1.0f;
	}

	// compute path between areas using given cost heuristic
	CNavArea *goalArea = nullptr;
	if (NavAreaBuildPath( startArea, nullptr, &goalPos, costFunc, &goalArea ) == false)
	{
		return -1.0f;
	}

	// compute distance along path
	if (goalArea->GetParent() == nullptr)
	{
		// both points are in the same area - return euclidean distance
		return (goalPos - startPos).Length();
	}
	else
	{
		CNavArea *area;
		float distance;

		// goalPos is assumed to be inside goalArea (or very close to it) - skip to next area
		area = goalArea->GetParent();
		distance = (goalPos - area->GetCenter()).Length();

		for( ; area->GetParent(); area = area->GetParent() )
		{
			distance += (area->GetCenter() - area->GetParent()->GetCenter()).Length();
		}

		// add in distance to startPos
		distance += (startPos - area->GetCenter()).Length();

		return distance;
	}
}

// ==========================================================================================
// cs game rules (former :cstrike15.gamerules)
// ==========================================================================================

class SpawnPoint : public CServerOnlyPointEntity
{
	[[no_unique_address]] ks::kind_stamp< SpawnPoint > m_kindStamp{ this };
	DECLARE_CLASS( SpawnPoint, CServerOnlyPointEntity );
	DECLARE_DATADESC();
public:
	SpawnPoint();
	void Spawn_Impl( void );
	bool IsEnabled() { return m_bEnabled; }
	[[= ks::reflect::Input{ .name = "SetEnabled", .type = FIELD_VOID } ]] void InputSetEnabled( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetDisabled", .type = FIELD_VOID } ]] void InputSetDisabled( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "ToggleEnabled", .type = FIELD_VOID } ]] void InputToggleEnabled( inputdata_t &inputdata );
	void SetSpawnEnabled( bool bEnabled );

	[[= ks::reflect::Key{ .name = "priority" } ]] int		m_iPriority;
	[[= ks::reflect::Key{ .name = "enabled" } ]] bool	m_bEnabled;
	int		m_nType;

	enum Type
	{
		Default = 0,
		Deathmatch = 1,
		ArmsRace = 2,
	};
};

class SpawnPointCoopEnemy : public SpawnPoint
{
	[[no_unique_address]] ks::kind_stamp< SpawnPointCoopEnemy > m_kindStamp{ this };
	DECLARE_CLASS( SpawnPointCoopEnemy, SpawnPoint );
	DECLARE_DATADESC();
public:
	SpawnPointCoopEnemy();
	void	Spawn_Impl( void );
	void	Precache_Impl( void );
	const char *GetWeaponsToGive( void ) { return STRING( m_szWeaponsToGive ); }
	const char *GetPlayerModelToUse( void ) { return STRING( m_szPlayerModelToUse ); }
	int			GetArmorToSpawnWith( void ) { return m_nArmorToSpawnWith; }
	bool		ShouldStartAsleep( void ) { return m_bStartAsleep; }
	int			GetBotDifficulty( void ) { return m_nBotDifficulty; }
	bool		IsBotAgressive( void ) { return m_bIsAgressive; }
	CNavArea	*FindNearestArea( void );
	float HideRadius() const { return m_flHideRadius; }
	void HideRadius(bool val) { m_flHideRadius = val; }

	enum BotDefaultBehavior_t
	{
		DEFEND_AREA = 0,
		HUNT,
		CHARGE_ENEMY,
		DEFEND_INVESTIGATE,
	};
	BotDefaultBehavior_t GetDefaultBehavior() const { return m_nDefaultBehavior; }
	void SetDefaultBehavior( BotDefaultBehavior_t val ) { m_nDefaultBehavior = val; }

protected:
	[[= ks::reflect::Key{ .name = "weapons_to_give" } ]] string_t	m_szWeaponsToGive;
	[[= ks::reflect::Key{ .name = "model_to_use" } ]] string_t	m_szPlayerModelToUse;
	[[= ks::reflect::Key{ .name = "armor_to_give" } ]] int			m_nArmorToSpawnWith;
	[[= ks::reflect::Key{ .name = "default_behavior" } ]] BotDefaultBehavior_t m_nDefaultBehavior;
	[[= ks::reflect::Key{ .name = "bot_difficulty" } ]] int			m_nBotDifficulty;
	[[= ks::reflect::Key{ .name = "is_agressive" } ]] bool		m_bIsAgressive;
	[[= ks::reflect::Key{ .name = "start_asleep" } ]] bool		m_bStartAsleep;
	[[= ks::reflect::Key{ .name = "hide_radius" } ]] float		m_flHideRadius;
	CNavArea	*m_pMyArea;
};

class CCSGameRules : public CTeamplayRules
{
	[[= ks::reflect::NetTable{ .name = "DT_CSGameRules", .base = false } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CCSGameRules, CTeamplayRules );

	// Stuff that is shared between client and server.
	bool IsFreezePeriod();
	bool IsWarmupPeriod() const;
	float GetWarmupPeriodEndTime() const;
	bool IsWarmupPeriodPaused();
	void SetWarmupPeriodStartTime( float fl )	{ m_fWarmupPeriodStart = fl; }
	float GetWarmupPeriodStartTime( void )	{ return m_fWarmupPeriodStart; }
	bool AllowTaunts( void );

	bool IsTimeOutActive() const { return ( IsTerroristTimeOutActive() || IsCTTimeOutActive() ); }
	bool IsTerroristTimeOutActive() const { return m_bTerroristTimeOutActive; }
	bool IsCTTimeOutActive() const { return m_bCTTimeOutActive; }

	void StartTerroristTimeOut( void );
	void StartCTTimeOut( void );
	void EndTerroristTimeOut( void );
	void EndCTTimeOut( void );

	float GetCTTimeOutRemaining() const { return m_flCTTimeOutRemaining; }
	float GetTerroristTimeOutRemaining() const { return m_flTerroristTimeOutRemaining; }

	int GetCTTimeOuts( ) const { return m_nCTTimeOuts; }
	int GetTerroristTimeOuts( ) const { return m_nTerroristTimeOuts; }

	void StartWarmup( void );
	void EndWarmup( void );

	bool IsTeamChangeSilent_Impl( CBasePlayer *pPlayer, int iTeamNum, bool bAutoTeam, bool bSilent ) { return bSilent || m_bForceTeamChangeSilent; }

	bool IsConnectedUserInfoChangeAllowed_Impl( CBasePlayer *pPlayer );

	bool ShouldCollide_Impl( int collisionGroup0, int collisionGroup1 );

	float	GetRoundRestartTime( void ) { return m_flRestartRoundTime; }
	bool	IsGameRestarting( void ) { return m_bGameRestart; }
	float GetMapRemainingTime();	// time till end of map, -1 if timelimit is disabled
	float GetMapElapsedTime();	// How much time has elapsed since the map started.
	float GetRoundRemainingTime() const;	// time till end of round
	float GetRoundStartTime();		// When this round started.
	float GetRoundElapsedTime();	// How much time has elapsed since the round started.
	float GetBuyTimeLength();
	int GetRoundLength() const { return m_iRoundTime; }
	int   SelectDefaultTeam( bool ignoreBots = false );
	int   GetHumanTeam();			// TEAM_UNASSIGNED if no restrictions

	void CalculateMaxGunGameProgressiveWeaponIndex( void );
	int GetMaxGunGameProgressiveWeaponIndex( void ) { return m_iMaxGunGameProgressiveWeaponIndex; }

	AcquireResult::Type IsWeaponAllowed( const CCSWeaponInfo *pWeaponInfo, int nTeamNumber ,CEconItemView *pItem = nullptr  );

	bool IsBombDefuseMap() const;
	bool IsHostageRescueMap() const;
	bool MapHasBuyZone() const;
	bool CanSpendMoneyInMap();
	bool IsIntermission() const;
	bool IsLogoMap() const;
	bool IsSpawnPointValid_Impl( CBaseEntity *pSpot, CBasePlayer *pPlayer );
	bool IsSpawnPointHiddenFromOtherPlayers( CBaseEntity *pSpot, CBasePlayer *pPlayer, int nHideFromTeam = 0 );

	bool IsBuyTimeElapsed();
	bool IsMatchWaitingForResume( void );
	void SetMatchWaitingForResume( bool pause )				{ m_bMatchWaitingForResume = pause; };

	int	DefaultFOV_Impl();

	// Get the view vectors for this mod.
	const CViewVectors* GetViewVectors_Impl() const;

	bool IsCSGOBirthday( void );

	int  GetStartMoney( void );
	int	 GetMaxMoney( void );
	int  GetBetweenRoundMoney( void );
	bool PlayerCashAwardsEnabled( void );
	bool TeamCashAwardsEnabled( void );

	void AddHostageRescueTime( void );

	bool IsPlayingCustomGametype( void ) const;
	bool IsPlayingGunGameProgressive( void ) const;
	bool IsPlayingGunGameDeathmatch( void ) const;
	bool IsPlayingGunGameTRBomb( void ) const;
	bool IsPlayingGunGame( void ) const;
	bool IsPlayingClassic( void ) const;
	bool IsPlayingOffline( void ) const;
	bool IsPlayingTraining( void ) const;
	bool IsPlayingCooperativeGametype( void ) const;

	bool IsPlayingClassicCasual( void ) const;
	bool IsPlayingAnyCompetitiveStrictRuleset( void ) const;
	bool IsPlayingCoopGuardian( void ) const;
	bool IsPlayingCoopMission( void ) const;

	bool IsQueuedMatchmaking( void ) const;
	bool IsValveDS( void ) const;
	bool IsQuestEligible( void ) const;
	bool ShouldRecordMatchStats( void ) const;

	bool IgnorePlayerKillCommand_Impl( void ) const { return IsQueuedMatchmaking() && !IsWarmupPeriod(); }

	bool IsAwardsProgressAllowedForBotDifficulty() const; // returns false if the user is playing offline with trivial bots (no bots, harmless bots)

	bool IsTeammateSolid( void ) const;				// returns true if teammates are solid obstacles in the current game mode
	bool IsArmorFree( void ) const;

	bool HasHalfTime( void ) const;

	bool IsRoundOver() const;

	int GetCustomBotDifficulty( void ) const;

	int GetCurrentGunGameWeapon ( int nCurrentWeaponIndex, int nTeamID );
	int GetNextGunGameWeapon( int nCurrentWeaponIndex, int nTeamID );
	int GetPreviousGunGameWeapon( int nCurrentWeaponIndex, int nTeamID );
	bool IsFinalGunGameProgressiveWeapon( int nCurrentWeaponIndex, int nTeamID );
	int GetGunGameNumKillsRequiredForWeapon( int nCurrentWeaponIndex, int nTeamID );

	void AddGunGameWeapon( const char* pWeaponName, int nNumKillsToUpgrade, int nTeamID );
	int GetNumProgressiveGunGameWeapons( int nTeamID ) const;
	int GetProgressiveGunGameWeapon( int nWeaponIndex, int nTeamID ) const { return nTeamID == TEAM_CT ? m_GGProgressiveWeaponOrderCT[nWeaponIndex] : m_GGProgressiveWeaponOrderT[nWeaponIndex]; }
	int GetProgressiveGunGameWeaponKillRequirement( int nWeaponIndex, int nTeamID ) const { return nTeamID == TEAM_CT ? m_GGProgressiveWeaponKillUpgradeOrderCT[nWeaponIndex] : m_GGProgressiveWeaponKillUpgradeOrderT[nWeaponIndex]; }
	int GetGunGameTRBonusGrenade( CCSPlayer *pPlayer );

	void IncrementGunGameTerroristWeapons( void );
	void IncrementGunGameCTWeapons( void );

	bool IsBotOnlyTeam( int nTeamNumber );
	int TeamCashAwardValue( TeamCashAward::Type reason);
	int PlayerCashAwardValue( PlayerCashAward::Type reason);

	int GetMaxSpectatorSlots( void ) const;

	float GetTimeUntilNextPhaseStarts( void ) 	{ return m_timeUntilNextPhaseStarts; }
	GamePhase GetGamePhase( void ) const		{ return ( GamePhase ) m_gamePhase.Get(); }
	int GetTotalRoundsPlayed( void ) const		{ return m_totalRoundsPlayed; }
	int GetOvertimePlaying( void ) const		{ return m_nOvertimePlaying; }

	int GetNumWinsToClinch( void ) const;
	bool IsLastRoundOfMatch() const;
	bool IsMatchPoint() const;

	// AreTeamsPlayingSwitchedSides() -- will return true when match is in second half, or in the half of overtime period where teams are switched.
	// Overtime logic is as follows: TeamA plays CTs as first half of regulation, then Ts as second half of regulation,
	//				then if tied in regulation continues to play Ts as first half of 1st overtime, then switches to CTs for second half of 1st overtime,
	//				then if still tied after 1st OT they continue to play CTs as first half of 2nd overtime, then switch to Ts for second half of 2nd overtime,
	//				then if still tied after 2nd OT they continue to play Ts as first half of 3rd overtime, then switch to CTs for second half of 3rd overtime,
	//				and so on until the match determines a winner.
	// So AreTeamsPlayingSwitchedSides will return true when TeamA is playing T-side and will return false when TeamA plays CT-side as they started match on CT
	// in scenario outlined above.
	bool AreTeamsPlayingSwitchedSides() const;

	void SetIsWarmupPeriod( bool bIsWarmup )	{ m_bWarmupPeriod = bIsWarmup; }

	bool HasMatchStarted()	{ return m_bHasMatchStarted; }

	int GetWeaponScoreForDeathmatch( int nPos );

	float GetRestartRoundTime( void ) const;

	int GetCoopWaveNumber( void ) { return m_nGuardianModeWaveNumber; }
	CGameCoopMissionManager *GetCoopMissionManager( void );
	EHANDLE m_coopMissionManager;

	void SetCoopMissionManager( CBaseEntity *pPoint ) { m_coopMissionManager = pPoint; }

	void CoopSetBotQuotaAndRefreshSpawns( int nMaxEnemiesToSpawn );
	void CoopMissionSetNextRespawnIn( float flSeconds, bool bIncrementWaveNumber );
	void CoopMissionSpawnFirstEnemies( int nMaxEnemiesToSpawn );
	void CoopMissionSpawnNextWave( int nMaxEnemiesToSpawn );
	void CoopMissionRespawnDeadPlayers( void );
	void CoopCollectBonusCoin( void );

	bool OnReplayPrompt_Impl( CBasePlayer *pVictim, CBasePlayer *pScorer );
	int GetGuardianRequiredKills( void ) const;
	int GetGuardianKillsRemaining( void ) const;
	int GetGuardianSpecialWeapon( void ) const;

private:
	float GetExplosionDamageAdjustment(Vector & vecSrc, Vector & vecEnd, CBaseEntity *pEntityToIgnore); // returns multiplier between 0.0 and 1.0 that is the percentage of any damage done from vecSrc to vecEnd that actually makes it.
	float GetAmountOfEntityVisible(Vector & src, CBaseEntity *player); // returns a value from 0 to 1 that is the percentage of player visible from src.

	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bFreezePeriod{ this };	 // true at beginning of round, set to false when the period expires
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bWarmupPeriod{ this };	 //
	[[= ks::reflect::Net{ .bits = 32 } ]] ks::net::var< float > m_fWarmupPeriodEnd{ this }; // OBSOLETE. LEFT IN FOR DEMO COMPATIBILITY.
	[[= ks::reflect::Net{ .bits = 32 } ]] ks::net::var< float > m_fWarmupPeriodStart{ this };

	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bTerroristTimeOutActive{ this };
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bCTTimeOutActive{ this };
	[[= ks::reflect::Net{ .bits = 32 } ]] ks::net::var< float > m_flTerroristTimeOutRemaining{ this };
	[[= ks::reflect::Net{ .bits = 32 } ]] ks::net::var< float > m_flCTTimeOutRemaining{ this };
	[[= ks::reflect::Net{ .bits = -1 } ]] ks::net::var< int > m_nTerroristTimeOuts{ this };
	[[= ks::reflect::Net{ .bits = -1 } ]] ks::net::var< int > m_nCTTimeOuts{ this };

	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bMatchWaitingForResume{ this }; // When mp_pause_match is called, this state becomes true and will prevent the next freezetime from ending.
	[[= ks::reflect::Net{ .bits = 16 } ]] ks::net::var< int > m_iRoundTime{ this };		 // (From mp_roundtime) - How many seconds long this round is.
	[[= ks::reflect::Net{ .bits = 32, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_fMatchStartTime{ this }; // time when match has started
	[[= ks::reflect::Net{ .bits = 32, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_fRoundStartTime{ this }; // time round has started
	[[= ks::reflect::Net{ .bits = 32 } ]] ks::net::var< float > m_flRestartRoundTime{ this }; // the global time when the round is supposed to end, if this is not 0
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bGameRestart{ this }; // True = mp_restartgame is being processed
	[[= ks::reflect::Net{ .bits = 32, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_flGameStartTime{ this };
	[[= ks::reflect::Net{ .bits = 32, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_timeUntilNextPhaseStarts{ this };
	[[= ks::reflect::Net{ .bits = 4, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_gamePhase{ this };
	[[= ks::reflect::Net{ .bits = 16 } ]] ks::net::var< int > m_totalRoundsPlayed{ this };
	[[= ks::reflect::Net{ .bits = 16 } ]] ks::net::var< int > m_nOvertimePlaying{ this };
	[[= ks::reflect::Net{ .bits = 4 } ]] ks::net::var< int > m_iHostagesRemaining{ this };
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bAnyHostageReached{ this };
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bMapHasBombTarget{ this };
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bMapHasRescueZone{ this };
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bMapHasBuyZone{ this };
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bIsQueuedMatchmaking{ this };
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bIsValveDS{ this };
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bLogoMap{ this };		 // If there's an info_player_logo entity, then it's a logo map.
	[[= ks::reflect::Net{ .bits = -1 } ]] ks::net::var< int > m_iNumGunGameProgressiveWeaponsCT{ this };	// total number of CT gun game progressive weapons
	[[= ks::reflect::Net{ .bits = -1 } ]] ks::net::var< int > m_iNumGunGameProgressiveWeaponsT{ this };	// total number of T gun game progressive weapons
	[[= ks::reflect::Net{ .bits = -1 } ]] ks::net::var< int > m_iSpectatorSlotCount{ this };				// max spectator slots available
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_UNSIGNED } ]] ks::net::array< int, 60 > m_GGProgressiveWeaponOrderCT{ this };				// CT gun game weapon order and # kills per weapon. Size is meant to be larger than the current number of different weapons defined in the CSWeaponID enum
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_UNSIGNED } ]] ks::net::array< int, 60 > m_GGProgressiveWeaponOrderT{ this };				// T gun game weapon order and # kills per weapon. Size is meant to be larger than the current number of different weapons defined in the CSWeaponID enum
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_UNSIGNED } ]] ks::net::array< int, 60 > m_GGProgressiveWeaponKillUpgradeOrderCT{ this };	// CT gun game number of kills per weapon. Size is meant to be larger than the current number of different weapons defined in the CSWeaponID enum
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_UNSIGNED } ]] ks::net::array< int, 60 > m_GGProgressiveWeaponKillUpgradeOrderT{ this };	// T gun game number of kills per weapon. Size is meant to be larger than the current number of different weapons defined in the CSWeaponID enum
	[[= ks::reflect::Net{ .bits = -1 } ]] ks::net::var< int > m_MatchDevice{ this };
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bHasMatchStarted{ this };
	[[= ks::reflect::Net{ .bits = 32 } ]] ks::net::var< float > m_flDMBonusStartTime{ this };
	[[= ks::reflect::Net{ .bits = 32 } ]] ks::net::var< float > m_flDMBonusTimeLength{ this };
	[[= ks::reflect::Net{ .bits = -1 } ]] ks::net::var< uint16 > m_unDMBonusWeaponLoadoutSlot{ this };
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bDMBonusActive{ this };
	[[= ks::reflect::Net{ .bits = -1 } ]] ks::net::var< int > m_nNextMapInMapgroup{ this };
	[[= ks::reflect::Net{} ]] ks::net::string< MAX_PATH > m_szTournamentEventName{ this };
	[[= ks::reflect::Net{} ]] ks::net::string< MAX_PATH > m_szTournamentEventStage{ this };
	[[= ks::reflect::Net{} ]] ks::net::string< MAX_PATH > m_szMatchStatTxt{ this };
	[[= ks::reflect::Net{} ]] ks::net::string< MAX_PATH > m_szTournamentPredictionsTxt{ this };
	[[= ks::reflect::Net{ .bits = -1 } ]] ks::net::var< int > m_nTournamentPredictionsPct{ this };
	[[= ks::reflect::Net{ .bits = 32, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_flCMMItemDropRevealStartTime{ this };
	[[= ks::reflect::Net{ .bits = 32, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_flCMMItemDropRevealEndTime{ this };
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bIsDroppingItems{ this };	 //
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bIsQuestEligible{ this };

	[[= ks::reflect::Net{ .bits = -1 } ]] ks::net::var< int > m_nGuardianModeWaveNumber{ this };
	[[= ks::reflect::Net{ .bits = -1 } ]] ks::net::var< int > m_nGuardianModeSpecialKillsRemaining{ this };
	[[= ks::reflect::Net{ .bits = -1 } ]] ks::net::var< int > m_nGuardianModeSpecialWeaponNeeded{ this };
	int m_nGuardianGrenadesToGiveBots;
public:

	// HACK: Low on time, don't have a better place for this. Hang some global data guardian needs to bookkeep heavy spawns.
	int m_nNumHeaviesToSpawn;
	//
	// Holiday gifts global presence
	//
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_UNSIGNED } ]] ks::net::var< uint32 > m_numGlobalGiftsGiven{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_UNSIGNED } ]] ks::net::var< uint32 > m_numGlobalGifters{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_UNSIGNED } ]] ks::net::var< uint32 > m_numGlobalGiftsPeriodSeconds{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_UNSIGNED } ]] ks::net::array< uint32, MAX_GIFT_GIVERS_FEATURED_COUNT > m_arrFeaturedGiftersAccounts{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_UNSIGNED } ]] ks::net::array< uint32, MAX_GIFT_GIVERS_FEATURED_COUNT > m_arrFeaturedGiftersGifts{ this };

	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_UNSIGNED } ]] ks::net::array< uint16, MAX_PROHIBITED_ITEMS > m_arrProhibitedItemIndices{ this };

	//
	// Tournament Casters
	//
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_UNSIGNED } ]] ks::net::array< uint32, MAX_TOURNAMENT_ACTIVE_CASTER_COUNT > m_arrTournamentActiveCasterAccounts{ this };

	// These three are part of a hack to move an expensive network call (ClientPrint) out of
	// the death code and defer it by a short time. The level of network traffic is causing hitches on ps3.
// 	CCallQueue m_DeferredCallQueue;
// 	float m_flDeferredCallDispatchTime;

	// Tournament best-of-N
	[[= ks::reflect::Net{ .bits = 4, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_numBestOfMaps{ this };

	// halloween mask seed
	[[= ks::reflect::Net{ .bits = -1 } ]] ks::net::var< int > m_nHalloweenMaskListSeed{ this };

	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bBombDropped{ this };
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bBombPlanted{ this };
	[[= ks::reflect::Net{ .bits = -1 } ]] ks::net::var< int > m_iRoundWinStatus{ this };	// 1 == CT's won last round, 2 == Terrorists did, 3 == Draw, no winner
	[[= ks::reflect::Net{ .bits = -1 } ]] ks::net::var< int > m_eRoundWinReason{ this };	// see: e_RoundEndReason
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bTCantBuy{ this };			// Who can and can't buy.
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bCTCantBuy{ this };
	[[= ks::reflect::Net{ .bits = 32 } ]] ks::net::var< float > m_flGuardianBuyUntilTime{ this };

	[[= ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED } ]] ks::net::array< int, MAX_MATCH_STATS_ROUNDS > m_iMatchStats_RoundResults{ this };
	[[= ks::reflect::Net{ .bits = 6, .flags = SPROP_UNSIGNED } ]] ks::net::array< int, MAX_MATCH_STATS_ROUNDS > m_iMatchStats_PlayersAlive_CT{ this };
	[[= ks::reflect::Net{ .bits = 6, .flags = SPROP_UNSIGNED } ]] ks::net::array< int, MAX_MATCH_STATS_ROUNDS > m_iMatchStats_PlayersAlive_T{ this };

	[[= ks::reflect::Net{ .bits = 32 } ]] ks::net::array< float, MAX_TEAMS > m_TeamRespawnWaveTimes{ this };	// Time between each team's respawn wave

	CEconQuestDefinition* GetActiveAssassinationQuest( void ) const;
	int GetActiveServerQuestID( void ) const { return m_iActiveAssassinationTargetMissionID; }
protected:
	[[= ks::reflect::Net{} ]] ks::net::array< float, MAX_TEAMS > m_flNextRespawnWave{ this };		// Minor waste, but cleaner code
	[[= ks::reflect::Net{ .bits = -1 } ]] ks::net::var< int > m_iActiveAssassinationTargetMissionID{ this };			// we cannot change the name of this field for networking compatibility, but in coopgametypes this means the server questid
	bool m_bDontIncrementCoopWave;

public:
	float GetCMMItemDropRevealDuration();
	float GetCMMItemDropRevealEndTime() { return m_flCMMItemDropRevealEndTime; }
	bool IsDroppingItems() { return m_bIsDroppingItems; }

	loadout_positions_t GetDMBonusWeaponLoadoutSlot( void ) { return ( loadout_positions_t )m_unDMBonusWeaponLoadoutSlot.Get(); }
	float GetDMBonusStartTime( void ) { return m_flDMBonusStartTime; }
	float GetDMBonusTimeLength( void ) { return m_flDMBonusTimeLength; }
	bool IsDMBonusActive( void ) { return m_bDMBonusActive; }
	void SetNextMapInMapGroup( int nIndex ) { m_nNextMapInMapgroup = nIndex; }
	int GetNextMapInMapGroup( void ) { return m_nNextMapInMapgroup; }

	bool CheckGotGuardianModeSpecialKill( CWeaponCSBase* pAttackerWeapon );

	int GetNumHostagesRemaining( void ) { return m_iHostagesRemaining; }

	CBaseCombatWeapon *GetNextBestWeapon_Impl( CBaseCombatCharacter *pPlayer, CBaseCombatWeapon *pCurrentWeapon );

	const unsigned char *GetEncryptionKey_Impl( void ) { return (unsigned char *)"d7NSuLq2"; } // both the client and server need this key

	void CreateFriendlyMapNameToken( const char* szShortName, char* szOutBuffer, int nBuffSize  );

	// This is unlocalized and shouldn't be used for display
	const char *GetDefaultTeamName( int nTeam );

	void OpenBuyMenu( int nPlayerIndex );
	void CloseBuyMenu( int nPlayerIndex );

	// respawn
	void			SetNextTeamRespawnWaveDelay( int iTeam, float flDelay );
	float	GetNextRespawnWave( int iTeam, CBasePlayer *pPlayer );
	float			GetMinTimeWhenPlayerMaySpawn( CBasePlayer *pPlayer );
	float			GetRespawnWaveMaxLength( int iTeam, bool bScaleWithNumPlayers = true );
	float			GetRespawnTimeScalar( int iTeam );

	//float			GetTimeUntilEndMatchNextMapVoteEnds( void );
	bool			IsEndMatchVotingForNextMap();
	bool			IsEndMatchVotingForNextMapEnabled();

	// End Match Voting
	[[= ks::reflect::Net{ .bits = -1 } ]] ks::net::array< int, MAX_ENDMATCH_VOTE_PANELS > m_nEndMatchMapGroupVoteOptions{ this };				// For mapgroups >10 maps these will be vote options

	// these functions cover recording and sending item drops for display in game modes where you don't allow drops during the match/round
	std::vector< std::unique_ptr< ks::net::CEconItemPreviewDataBlock > > m_ItemsPtrDroppedDuringMatch;
	const std::vector< std::unique_ptr< ks::net::CEconItemPreviewDataBlock > >& GetItemsDroppedDuringMatch( void ) const
	{
		return m_ItemsPtrDroppedDuringMatch;
	}
	void ClearItemsDroppedDuringMatch( void );
	void RecordPlayerItemDrop( const ks::net::CEconItemPreviewDataBlock &iteminfo );

	static int GetMaxPlayers(); // always available

	// COOP
	void CoopResetRoundStartTime( void );
	void CoopGiveC4sToCTs( int nC4sToGive );

	int m_coopBonusCoinsFound;
	bool m_coopBonusPistolsOnly;
	bool m_coopPlayersInDeploymentZone;

	DECLARE_SERVERCLASS_NOBASE(); // This makes datatables able to access our private vars.

	CCSGameRules();
	~CCSGameRules();

	// The part of construction that needs the rules published as g_pGameRules (team managers, map cfg
	// execution whose convar callbacks reach CSGameRules()). Run by CGameRulesRegister::Create< CCSGameRules >.
	void FinishConstruction();

	void RefreshSkillData_Impl( bool forceUpdate );

	void DumpTimers( void ) const;	// debugging to help track down a stuck server (rare?)

	CBaseEntity *GetPlayerSpawnSpot_Impl( CBasePlayer *pPlayer );

	static void EndRound();

	void PlayerKilled_Impl( CBasePlayer *pVictim, const CTakeDamageInfo &info );
	void Think_Impl();

	void SwitchTeamsAtRoundReset( void );

	void ClearGunGameData( void );

	void FreezePlayers( void );

	// Called at the end of GameFrame (i.e. after all game logic has run this frame)
	void EndGameFrame_Impl( void );

	// Called when game rules are destroyed by CWorld
	void LevelShutdown_Impl( void );

	void UpdateTeamClanNames( int nTeam );
	void UpdateTeamPredictions();

	// vscript function
	void	SetPlayerCompletedTraining( bool bCompleted );
	bool	GetPlayerCompletedTraining( void );
	void	SetBestTrainingCourseTime( int nTime );
	int		GetBestTrainingCourseTime( void );
	int		GetValveTrainingCourseTime( void );
	bool	IsLocalPlayerUsingController( void );
	void	TrainingGivePlayerAmmo( void );
	void	TrainingSetRadarHidden( bool bHide );
	void	TrainingSetMiniScoreHidden(  bool bHide );
	void	TrainingHighlightAmmoCounter( void );
	void	TrainingShowFinishMsgBox( void );
	void	TrainingShowExitDoorMsg( void );

	void RegisterScriptFunctions_Impl( void );
	bool ClientCommand_Impl( CBaseEntity *pEdict, const CCommand &args );
	void PlayerSpawn_Impl( CBasePlayer *pPlayer );
			void ShowSpawnPoints( int duration );

	void SpawningLatePlayer( CCSPlayer* pLatePlayer );

	bool IsPistolRound( void );

	void HostageKilled( void ) { m_hostageWasKilled = true; }
	void HostageInjured( void ) { m_hostageWasInjured = true; }

	bool WasHostageKilled( void ) { return m_hostageWasKilled; }
	bool WasHostageInjured( void ) { return m_hostageWasInjured; }

	void PlayerTookDamage( CCSPlayer* player, const CTakeDamageInfo &damageInfo );

	void SendKickBanToGC( CCSPlayer *pPlayer, EMsgGCCStrike15_v2_MatchmakingKickBanReason_t eReason );
	void SendKickBanToGCforAccountId( uint32 uiAccountId, EMsgGCCStrike15_v2_MatchmakingKickBanReason_t eReason );

	bool PlayTextureSounds_Impl( void ) { return true; }
	// Let the game rules specify if fall death should fade screen to black
	bool  FlPlayerFallDeathDoesScreenFade_Impl( CBasePlayer *pl ) { return false; }

	void  RadiusDamage_Impl( const CTakeDamageInfo &info, const Vector &vecSrcIn, float flRadius, int iClassIgnore, CBaseEntity *pEntityIgnore );
	void RadiusDamage( const CTakeDamageInfo &info, const Vector &vecSrcIn, float flRadius, int iClassIgnore, bool bIgnoreWorld );

	void UpdateClientData_Impl( CBasePlayer *pl );

	CCSPlayer* CheckAndAwardAssists( CCSPlayer* pCSVictim, CCSPlayer* pKiller );

	// Death notices
	void		DeathNotice_Impl( CBasePlayer *pVictim, const CTakeDamageInfo &info );
	IGameEvent * CreateWeaponKillGameEvent( char const *szEventName, const CTakeDamageInfo &info );

	void			InitDefaultAIRelationships_Impl( void );

	const char *GetGameDescription_Impl( void ) { return "Counter-Strike: Global Offensive"; }  // this is the game name that gets seen in the server browser
	const char *AIClassText_Impl(int classType);

	bool FShouldSwitchWeapon_Impl( CBasePlayer *pPlayer, CBaseCombatWeapon *pWeapon );

	const char *SetDefaultPlayerTeam_Impl( CBasePlayer *pPlayer );

	// Called before entities are created
	void LevelInitPreEntity_Impl();

	// Called after the map has finished loading.
	void LevelInitPostEntity_Impl();

	float FlPlayerFallDamage_Impl( CBasePlayer *pPlayer );

	bool ClientConnected_Impl( edict_t *pEntity, const char *pszName, const char *pszAddress, char *reject, int maxrejectlen );
	void ClientDisconnected_Impl( edict_t *pClient );

	void ClientCommandKeyValues_Impl( edict_t *pEntity, KeyValues *pKeyValues );

	int GetMaxHumanPlayers_Impl() const;

	// Recreate all the map entities from the map data (preserving their indices),
	// then remove everything else except the players.
	// Also get rid of all world decals.
	void CleanUpMap();

	void CheckFreezePeriodExpired();
	void CheckRoundTimeExpired();

	// check if the scenario has been won/lost
	// return true if the scenario is over, false if the scenario is still in progress
	bool CheckWinConditions( void );

	// this is used by entities like X and increments the round and ends it
	void IncrementAndTerminateRound( float tmDelay, int reason );

	void TerminateRound( float tmDelay, int reason );

	void ProcessEndOfRoundAchievements( int iWinnerTeam, int iReason );

	void SaveRoundDataInformation( char const *szFilenameOverride = nullptr );
	void LoadRoundDataInformation( char const *szFilename );

	void ResetMasterSpawnPointsForCoop( void );
	// The following round-related functions are called as follows:
	//
	// At Match Start:
	//		PreRestartRound() -> RestartRound() -> PostRestartRound()
	//
	// During Subsequent Round Gameplay:
	//		RoundWin() is called at the point when the winner of the round has been determined - prior to free-play commencing
	//		PreRestartRound() is called with 1 second remaining prior to the round officially ending (This is after a round
	//						  winner has been chosen and players are allowed to continue playing)
	//		RoundEnd() is then called when the round has completely ended
	//		RestartRound() is then called immediately after RoundEnd()
	//		PostRestartRound() is called immediately after RestartRound() has completed
	void PreRestartRound( void );
	void RestartRound( void );
	void PostRestartRound( void );
	void RoundWin( void );
	void RoundEnd( void );
	int	 GetRoundsPlayed( void ) const		{ return m_match.GetRoundsPlayed(); }

	void BalanceTeams( void );
	void HandleScrambleTeams_Impl( void );
	void HandleSwapTeams( void );
	void MoveHumansToHumanTeam( void );
	bool TeamFull( int team_id );
	int	 MaxNumPlayersOnTerrTeam();
	int  MaxNumPlayersOnCTTeam();

	bool WillTeamHaveRoomForPlayer( CCSPlayer* pPlayer, int newTeam );

	bool TeamStacked( int newTeam_id, int curTeam_id  );
	bool FPlayerCanRespawn_Impl( CBasePlayer *pPlayer );
	void UpdateTeamScores();
	void CheckMapConditions();
	void MarkLivingPlayersOnTeamAsNotReceivingMoneyNextRound(int team);

	// Check various conditions to end the map.
	bool CheckGameOver();
	bool CheckWinLimit();
	bool CheckFragLimit();

	void CheckLevelInitialized();
	void CheckRestartRound();

	bool FPlayerCanTakeDamage_Impl( CBasePlayer *pPlayer, CBaseEntity *pAttacker );
	int IPointsForKill_Impl( CBasePlayer *pAttacker, CBasePlayer *pKilled );

	bool CanPlayerHearTalker( CBasePlayer* pListener, CBasePlayer *pSpeaker, bool bTeamOnly );
	int PlayerRelationship_Impl( CBaseEntity *pPlayer, CBaseEntity *pTarget );
	bool PlayerCanHearChat_Impl( CBasePlayer *pListener, CBasePlayer *pSpeaker, bool bTeamOnly );

	void GuardianUpdateBotAccountAndWeapons( CCSPlayer *pBot );
	void GiveGuardianBotGrenades( CCSPlayer *pBot );

	// repsawning
	void SetTeamRespawnWaveTime( int iTeam, float flValue );
	bool HasPassedMinRespawnTime( CBasePlayer *pPlayer );
	void	CheckRespawnWaves( void );

	// Checks if it still needs players to start a round, or if it has enough players to start rounds.
	// Starts a round and returns true if there are enough players.
	bool NeededPlayersCheck( bool &bNeededPlayers );

	// Setup counts for m_iNumTerrorist, m_iNumCT, m_iNumSpawnableTerrorist, m_iNumSpawnableCT, etc.
	void InitializePlayerCounts(
		int &NumAliveTerrorist,
		int &NumAliveCT,
		int &NumDeadTerrorist,
		int &NumDeadCT
		);

	// Check to see if the round is over for the various game types. Terminates the round
	// and returns true if the round should end.
	bool PrisonRoundEndCheck();
	bool BombRoundEndCheck( bool bNeededPlayers );
	bool HostageRescueRoundEndCheck( bool bNeededPlayers );
	bool BombPlantedRoundEndCheck();
	bool CTsReachedHostageRoundEndCheck();
	bool GuardianAllKillsAchievedCheck();
	bool m_bHasHostageBeenTouched;

	CCSPlayer* CalculateEndOfRoundMVP();

	// Check to see if the teams exterminated each other. Ends the round and returns true if so.
	bool TeamExterminationCheck(
		int NumAliveTerrorist,
		int NumAliveCT,
		int NumDeadTerrorist,
		int NumDeadCT,
		bool bNeededPlayers
		);

	void ReadMultiplayCvars();
	void SwapAllPlayers();

	void OnTeamsSwappedAtRoundReset();

	void ResetForTradeshow( void );		// reset player scores, reset team scores, reset player controls, restart round; used for demos

	void BroadcastSound( const char *sound, int team = -1 );

	// GUN GAME PROGRESSIVE FUNCTION
	bool GunGameProgressiveEndCheck( void );

	// BOMB MAP FUNCTIONS
	void GiveC4ToRandomPlayer();
	void GiveDefuserToRandomPlayer();
	CCSPlayer *IsThereABomber();
	bool IsThereABomb();

	// HOSTAGE MAP FUNCTIONS
	void HostageTouched();

	// Contribution score helpers
	void ScorePlayerKill( CCSPlayer* pPlayer );
	void ScorePlayerAssist( CCSPlayer* pPlayer, CCSPlayer* pCSVictim );
	void ScorePlayerObjectiveKill( CCSPlayer* pPlayer );
	void ScorePlayerSuicide( CCSPlayer* pPlayer );
	void ScorePlayerTeamKill( CCSPlayer* pPlayer );
	void ScorePlayerDamage( CCSPlayer* pPlayer, float fDamage );
	void ScoreBombPlant( CCSPlayer* pPlayer );
	void ScoreBombExploded( CCSPlayer* pPlayer );
	void ScoreBombDefuse( CCSPlayer* pPlayer, bool bMajorEvent );
	void ScoreHostageRescue( CCSPlayer* pPlayer, CHostage* pHostage, bool bMajorEvent );
	void ScoreHostageKilled( CCSPlayer* pPlayer );
	void ScoreHostageDamage( CCSPlayer* pPlayer, float fDamage );
	void ScoreFriendlyFire( CCSPlayer* pPlayer, float fDamage );
	void ScoreBlindEnemy( CCSPlayer* pPlayer );
	void ScoreBlindFriendly( CCSPlayer* pPlayer );

	// Sets up g_pPlayerResource.
	void CreateStandardEntities_Impl();
	const char *GetChatPrefix_Impl( bool bTeamOnly, CBasePlayer *pPlayer );
	const char *GetChatLocation_Impl( bool bTeamOnly, CBasePlayer *pPlayer );
	const char *GetChatFormat_Impl( bool bTeamOnly, CBasePlayer *pPlayer );
	void ClientSettingsChanged_Impl( CBasePlayer *pPlayer );

	bool CanClientCustomizeOwnIdentity_Impl();

	bool IsCareer( void ) const		{ return false; }		// returns true if this is a CZ "career" game

	bool FAllowNPCs_Impl( void );

	bool CheckSetVoteTime();

	void GoToMatchRestartIntermission();

	CCSMatch* GetMatch( void );

	// Let's the match store recplicated vars in the game rules.
	void SetGamePhase( GamePhase newPhase ) { m_gamePhase = newPhase; }
	void SetTotalRoundsPlayed( int roundsPlayed ) { m_totalRoundsPlayed = roundsPlayed; }
	void SetOvertimePlaying( int nOvertimePlaying ) { m_nOvertimePlaying = nOvertimePlaying; }

	void SetScrambleTeamsOnRestart( bool scramble ) { m_bScrambleTeamsOnRestart = scramble; }
	bool GetScrambleTeamsOnRestart( void ) { return m_bScrambleTeamsOnRestart; }

	void SetSwapTeamsOnRestart( bool swapTeams ) { m_bSwapTeamsOnRestart = swapTeams; }
	bool GetSwapTeamsOnRestart( void ) { return m_bSwapTeamsOnRestart; }

	bool GameModeSupportsHealthBuffer( void );

protected:
	// these functions cover recording and sending item drops for display in game modes where you don't allow drops during the match/round
	void SendPlayerItemDropsToClient( void );
	bool m_bPlayerItemsHaveBeenDisplayed;

	void RewardMatchEndDrops( bool bAbortedMatch );
	void GoToIntermission( bool bAbortedMatch = false );

	void UpdateMatchStats( CCSPlayer* pPlayer, int winnerIndex ) ;

	static void SplitScoreAmongPlayersInZone( int iPoints, int iTeam, CCSPlayer* pExcludePlayer, uint iPlace );
	static void SplitScoreAmongPlayersInRange( int iPoints, int iTeam, CCSPlayer* pExcludePlayer, const Vector& center, float fRangeInner, float fRangeOuter );

	void GotoTRBombModeHalftime( void );
	void EndTRBombModeHalftime( void );

	float CalculateAveragePlayerContributionScore( void );
	float CalculateAverageBotContributionScore( void );

public:
	void ModifyRealtimeBotDifficulty( CCSPlayer* pOnlyBotToProcess = nullptr );

public:

	bool IsFriendlyFireOn() const;

	bool	IsLastRoundBeforeHalfTime( void );

	void	SetAllowWeaponSwitch( bool allow );
	bool	GetAllowWeaponSwitch( void );

	bool			ShouldGunGameSpawnBomb( void );
	void			SetGunGameSpawnBomb( bool allow );

	bool			IsClanTeam( CTeam *pTeam );

	//int				GetEndMatchCurrentMapVotes();

	// VARIABLES FOR ALL TYPES OF MAPS
	bool m_bLevelInitialized;
	int m_iTotalRoundsPlayed;
	int m_iUnBalancedRounds;	// keeps track of the # of consecutive rounds that have gone by where one team outnumbers the other team by more than 2
	bool m_endMatchOnRoundReset;
	bool m_endMatchOnThink;

	float m_flCoopRespawnAndHealTime;

	// GAME TIMES
	int m_iFreezeTime;		// (From mp_freezetime) - How many seconds long the intro round (when players are frozen) is.

	int m_iNumTerrorist;		// The number of terrorists on the team (this is generated at the end of a round)
	int m_iNumCT;				// The number of CTs on the team (this is generated at the end of a round)
	int m_iNumSpawnableTerrorist;
	int m_iNumSpawnableCT;
	std::vector< int > m_arrSelectedHostageSpawnIndices; // The indices of hostage spawn locations selected for the match

	bool m_bFirstConnected;
	bool m_bCompleteReset;		// Set to true to have the scores reset next time round restarts
	bool m_bPickNewTeamsOnReset;
	bool m_bScrambleTeamsOnRestart;
	bool m_bSwapTeamsOnRestart;

	enum EEndMatchMapVoteState_t
	{
		k_EEndMatchMapVoteState_MatchInProgress,
		k_EEndMatchMapVoteState_VoteInProgress,
		k_EEndMatchMapVoteState_VoteTimeEnded,
		k_EEndMatchMapVoteState_AllPlayersVoted,
		k_EEndMatchMapVoteState_SelectingWinner,
		k_EEndMatchMapVoteState_SettingNextLevel,
		k_EEndMatchMapVoteState_VoteAllDone,
	};

	EEndMatchMapVoteState_t m_eEndMatchMapVoteState;
	int m_nEndMatchMapVoteWinner;
	std::vector< int >	m_nEndMatchTiedVotes;
	void CreateEndMatchMapGroupVoteOptions( void );

	enum EQueuedMatchmakingRematchState_t
	{
		k_EQueuedMatchmakingRematchState_MatchInProgress,
		k_EQueuedMatchmakingRematchState_VoteStarting,
		k_EQueuedMatchmakingRematchState_VoteToRematchInProgress,
		k_EQueuedMatchmakingRematchState_VoteToRematchSucceeded,
		k_EQueuedMatchmakingRematchState_VoteToRematchFailed,
		k_EQueuedMatchmakingRematchState_VoteToRematchFailed_Done,
		k_EQueuedMatchmakingRematchState_VoteToRematch_Done,
		k_EQueuedMatchmakingRematchState_VoteToRematch_T_Surrender,
		k_EQueuedMatchmakingRematchState_VoteToRematch_CT_Surrender,
		k_EQueuedMatchmakingRematchState_VoteToRematch_Aborted,
	};
	EQueuedMatchmakingRematchState_t m_eQueuedMatchmakingRematchState;
	bool m_bNeedToAskPlayersForContinueVote;
	uint32 m_numQueuedMatchmakingAccounts;
	char *m_pQueuedMatchmakingReservationString;
	uint32 m_numTotalTournamentDrops;
	uint32 m_numSpectatorsCountMax;
	uint32 m_numSpectatorsCountMaxTV;
	uint32 m_numSpectatorsCountMaxLnk;
	ks::net::CMsgGCCStrike15_v2_MatchmakingServerRoundStats *m_pQueuedMatchmakingReportedRoundStats;
	static ks::net::CMsgGCCStrike15_v2_MatchmakingGC2ServerReserve sm_QueuedServerReservation;
	void ReportRoundEndStatsToGC( ks::net::CMsgGCCStrike15_v2_MatchmakingServerRoundStats **ppAllocateStats = nullptr );

	struct CQMMPlayerData_t
	{
		CQMMPlayerData_t()
		{
			V_memset( this, 0, __builtin_offsetof( CQMMPlayerData_t, m_uiCustomNonPodFields ) );
		}
		void Reset()
		{	// Reset everything starting from m_numKills to the end
			V_memset( ( ( char * ) this ) + __builtin_offsetof( CQMMPlayerData_t, m_numKills ), 0,
				__builtin_offsetof( CQMMPlayerData_t, m_uiCustomNonPodFields ) - __builtin_offsetof( CQMMPlayerData_t, m_numKills ) );
		}

		uint32 m_uiPlayerAccountId;		// QMM player account ID
		int m_iDraftIndex;				// Index of the player in the draft [0-4: team 1; 5-9: team 2]
		uint32 m_msDisconnectionTimestamp; // Timestamp of player's disconnection if not 0
		uint32 m_uiAbandonRecordedReason; // We recorded the fact that the player abandoned the match and this is the reason
		bool m_bAbandonAllowsSurrender;	// This player abandoning the match allows for his teammates to surrender
		char m_chPlayerName[128];		// Last known player name
		bool m_bEverFullyConnected;			// Has this player ever connected to the server
		bool m_bDisconnection1MinWarningPrinted;	// Whether 1 minute warning has been printed

		// RESETTABLE SECTION:
		int m_numKills;					// number of kills
		int m_numAssists;				// number of assists
		int m_numDeaths;				// number of deaths
		int m_numScorePoints;			// number of score points
		int m_numMVPs;					// number of MVP rounds
		int m_cash;						// player's cash
		int m_numTeamKills;				// number of team kills
		int m_numTeamDamagePoints;		// number of team damage points
		int m_numHostageKills;			// number of hostages killed
		int m_numEnemyKills;			// number of enemies killed
		int m_numEnemyKillHeadshots;	// number of enemies killed with headshot
		int m_numEnemy3Ks;				// number of 3Ks
		int m_numEnemy4Ks;				// number of 4Ks
		int m_numEnemy5Ks;				// number of 5Ks
		int m_numEnemyKillsAgg;			// number of enemies killed on aggregate
		int m_numRoundsWon;				// rounds won
		int m_numFirstKills;			// number of times this player got first kill of the round
		int m_numClutchKills;			// number of times this player got a kill with no teammates alive
		int m_numPistolKills;			// number of pistol kills this player got
		int m_numSniperKills;			// number of sniper kills this player got
		int m_numHealthPointsRemovedTotal;	// total number of health points removed (used for coop gameplay)
		int m_numHealthPointsDealtTotal;	// total number of health points dmg dealt to enemies (used for coop gameplay)
		int m_numShotsFiredTotal;			// total number of shots fired (incremented by one every time player pulls trigger, not per each shotgun pellet; used for coop gameplay)
		int m_numShotsOnTargetTotal;		// total number of shots on target (incremented by no moer than one per each time player pulls trigger, not per each shotgun pellet; used for coop gameplay)

		bool m_bReceiveNoMoneyNextRound;	// player is marked to not receive any money next round

		// match stat data for the spectator graphs
		int m_iMatchStats_Kills[MAX_MATCH_STATS_ROUNDS];
		int m_iMatchStats_Damage[MAX_MATCH_STATS_ROUNDS];
		int m_iMatchStats_EquipmentValue[MAX_MATCH_STATS_ROUNDS];
		int m_iMatchStats_MoneySaved[MAX_MATCH_STATS_ROUNDS];
		int m_iMatchStats_KillReward[MAX_MATCH_STATS_ROUNDS];
		int m_iMatchStats_LiveTime[MAX_MATCH_STATS_ROUNDS];
		int m_iMatchStats_Deaths[ MAX_MATCH_STATS_ROUNDS ];
		int m_iMatchStats_Assists[ MAX_MATCH_STATS_ROUNDS ];
		int m_iMatchStats_HeadShotKills[ MAX_MATCH_STATS_ROUNDS ];
		int m_iMatchStats_Objective[ MAX_MATCH_STATS_ROUNDS ];
		int m_iMatchStats_CashEarned[ MAX_MATCH_STATS_ROUNDS ];
		int m_iMatchStats_UtilityDamage[ MAX_MATCH_STATS_ROUNDS ];
		int m_iMatchStats_EnemiesFlashed[ MAX_MATCH_STATS_ROUNDS ];

		// per weapon kills
		uint32 m_uiCustomNonPodFields;

		// END RESETTABLE SECTION

		std::map< uint32, uint32 > m_mapQuestEventPoints;

		// TODO: If we have more attributes we want to be processed with the timed rewards job, try to generify this
		typedef std::map< itemid_t, attrib_value_t > StattrakMusicKitValues_t;
		StattrakMusicKitValues_t m_mapMusicKitUpdates;

		// once the player purchases an econ item, cache it and rebuy it from the cache.
		typedef std::map< uint16, item_definition_index_t > LoadoutSlotToDefIndexMap_t;
		LoadoutSlotToDefIndexMap_t m_mapLoadoutSlotToItem[ 2 ];

	};
	typedef std::map< uint32, std::unique_ptr< CQMMPlayerData_t > > QueuedMatchmakingPlayersDataMap_t;
	QueuedMatchmakingPlayersDataMap_t m_mapQueuedMatchmakingPlayersData;
	CQMMPlayerData_t * QueuedMatchmakingPlayersDataFind( uint32 uiAccountID ) const
	{
		if ( !uiAccountID ) return nullptr;
		auto it = m_mapQueuedMatchmakingPlayersData.find( uiAccountID );
		return ( it == m_mapQueuedMatchmakingPlayersData.end() ) ? nullptr : it->second.get();
	}
	CQMMPlayerData_t * QueuedMatchmakingPlayersDataFindOrCreate( CCSPlayer *pPlayer );

	bool m_bForceTeamChangeSilent;
	bool m_bLoadingRoundBackupData;

	// While set, calculates the end of round MVP instead of the default rules (a callable owned by the
	// code that sets it, which resets it before the callable goes away).
	std::optional< std::function_ref< CCSPlayer *() > > m_pfnCalculateEndOfRoundMVPHook;

	typedef std::map< int32, uint32 > MapMatchInfoShownCounts;
	MapMatchInfoShownCounts m_mapMatchInfoShownCounts; // tracks how many times each match info piece was shown
	enum MapMatchInfoShownCountsSpecial_t
	{
		k_MapMatchInfoShownCounts_None = 0xF0000,
		k_MapMatchInfoShownCounts_Predictions = 0xF0001,
		k_MapMatchInfoShownCounts_MapDraft = 0xF0002,
	};
	int m_nMatchInfoShowType; // which match info is preferred to be shown
	float m_flMatchInfoDecidedTime; // what curtime moment was when match info was decided

	struct ServerPlayerDecalData_t
	{
		ServerPlayerDecalData_t() { V_memset( this, 0, sizeof(*this) ); }
		bool operator == ( ServerPlayerDecalData_t const &x ) const { return !V_memcmp( this, &x, __builtin_offsetof( ServerPlayerDecalData_t, m_rtGcTime ) ); }

		AccountID_t m_unAccountID;
		int m_nTraceID;

		Vector m_vecOrigin;
		Vector m_vecStart;
		Vector m_vecRight;
		Vector m_vecNormal;
		int m_nEquipSlot;
		int m_nPlayer;
		int m_nEntity;
		int m_nHitbox;
		int m_nTintID;
		float m_flCreationTime;
		uint32 m_rtGcTime;	// not participating in memcmp (set by GC, authoritative)

		void CopyToMsg( ks::net::CCSUsrMsg_PlayerDecalDigitalSignature &msg ) const;
		void InitFromMsg( ks::net::CCSUsrMsg_PlayerDecalDigitalSignature const &msg );
	};
	std::vector< ServerPlayerDecalData_t > m_arrServerPlayerDecalData;

	int m_iAccountTerrorist;
	int m_iAccountCT;

	int m_iNumConsecutiveCTLoses;		//SupraFiend: the number of rounds the CTs have lost in a row.
	int m_iNumConsecutiveTerroristLoses;//SupraFiend: the number of rounds the Terrorists have lost in a row.

	int m_iSpawnPointCount_Terrorist;		// Number of Terrorist spawn points
	int m_iSpawnPointCount_CT;				// Number of CT spawn points

	int m_iMaxNumTerrorists;
	int m_iMaxNumCTs;

	int m_iLoserBonus;			// SupraFiend: the amount of money the losing team gets. This scales up as they lose more rounds in a row
	float m_tmNextPeriodicThink;

	bool m_bVoiceWonMatchBragFired;

	float m_fWarmupNextChatNoticeTime;

	CHandle<CCSPlayer> m_pMVP;

	// HOSTAGE RESCUE VARIABLES
	int		m_iHostagesRescued;
	int		m_iHostagesTouched;
	float	m_flNextHostageAnnouncement;

	// [tj] Accessor for weapons donation ability
	bool GetCanDonateWeapon( void ) { return m_bCanDonateWeapons; }

	// [tj] flawless and lossless round related flags
	bool m_bNoTerroristsKilled;
	bool m_bNoCTsKilled;
	bool m_bNoTerroristsDamaged;
	bool m_bNoCTsDamaged;
	bool m_bNoEnemiesKilled;

	// [tj] Find out if dropped weapons count as donations
	bool m_bCanDonateWeapons;

	// [tj] Keep track of first kill
	CHandle<CCSPlayer> m_pFirstKill;
	float m_firstKillTime;

	// [menglish] Keep track of first blood
	CHandle<CCSPlayer> m_pFirstBlood;
	float m_firstBloodTime;

	// [dwenger] Rescue-related achievement values
	std::vector< CHandle<CCSPlayer> > m_arrRescuers;

	bool m_hostageWasInjured;
	bool m_hostageWasKilled;

	// [menglish] Fun Fact Manager
	CCSFunFactMgr *m_pFunFactManager;

	// Automatic vote called near the end of a map
	bool	m_bVoteCalled;
	bool	m_bServerVoteOnReset;
	float	m_flVoteCheckThrottle;

	// [tj] To avoid rewriting the same piece of code, we can get all the information
	//		we want from one call that fills in an array of structures.
	struct TeamPlayerCounts
	{
		int totalPlayers;
		int totalAlivePlayers;
		int totalDeadPlayers; //sum of killedPlayers + suicidedPlayers + unenteredPlayers
		int killedPlayers;
		int suicidedPlayers;
		int unenteredPlayers;
	};

	void GetPlayerCounts( TeamPlayerCounts teamCounts[TEAM_MAXCOUNT] );

	bool m_bBuyTimeEnded;

	int m_nLastFreezeEndBeep;

	// PRISON ESCAPE VARIABLES
	int		m_iHaveEscaped;
	bool	m_bMapHasEscapeZone;
	int		m_iNumEscapers;
	int		m_iNumEscapeRounds;		// keeps track of the # of consecutive rounds of escape played.. Teams will be swapped after 8 rounds

	// BOMB MAP VARIABLES
	bool	m_bTargetBombed;	// whether or not the bomb has been bombed
	bool	m_bBombDefused;	// whether or not the bomb has been defused
	bool	m_bMapHasBombZone;
/*	bool	m_bBombPlanted;*/

	bool	m_bGunGameRespawnWithBomb;	// Whether or not the next terrorist to spawn should have the bomb
	float	m_fGunGameBombRespawnTimer;	// Time until the bomb can be respawned

	void			AddTeamAccount( int team, TeamCashAward::Type reason );
	void			AddTeamAccount( int team, TeamCashAward::Type reason, int amount, const char* szAwardText = nullptr );

public:
	CBaseEntity* GetNextSpawnpoint( int teamNumber );

	void DoCoopSpawnAndNavInit( void );
	void AddSpawnPointToMasterList( SpawnPoint* pSpawnPoint );
	void GenerateSpawnPointListsFirstTime( void );
	void RefreshCurrentSpawnPointLists( void );

	CCSMatch		m_match{ *this };

	Vector	m_vecMainCTSpawnPos;

	void ShuffleSpawnPointLists( void );
	void ShuffleMasterSpawnPointLists( void );
	void SortSpawnPointLists( void );
	void SortMasterSpawnPointLists( void );
	void ShufflePlayerList( std::vector< CCSPlayer* > &playersList );

protected:
	std::vector< SpawnPoint* >	m_CTSpawnPointsMasterList;			// The master list of CT spawn points (contains all points whether enabled or disabled)
	std::vector< SpawnPoint* >	m_TerroristSpawnPointsMasterList;	// The master list of Terrorist spawn points (contains all points whether enabled or disabled)

	int m_iNextCTSpawnPoint;						// Used when picking the next CT spawn point to assign
	int m_iNextTerroristSpawnPoint;					// Used when picking the next Terrorist spawn point to assign
	std::vector< SpawnPoint* >	m_CTSpawnPoints;		// List of CT spawn points sorted by their priorities
	std::vector< SpawnPoint* >	m_TerroristSpawnPoints;	// List of Terrorist spawn points sorted by their priorities

private:

	float m_fAutobalanceDisplayTime;
	AutobalanceStatus::Type m_AutobalanceStatus;
	CRecipientFilter m_AutoBalanceTraitors;
	CRecipientFilter m_AutoBalanceLoyalists;

	// Don't allow switching weapons while gaining new technologies
	bool			m_bAllowWeaponSwitch;

	bool			m_bRoundTimeWarningTriggered;

	float			m_phaseChangeAnnouncementTime;
	float			m_fNextUpdateTeamClanNamesTime;

	float			m_flLastThinkTime;

	CRecipientFilter m_filterTerrorist;
	CRecipientFilter m_filterCT;

	// Methods & memeber variables on both client and server DLLs

public:

	bool ForceSplitScreenPlayersOnToSameTeam_Impl( void );

	void UpdatePlayerEloBracket( CCSPlayer *pPlayer, int32 bracket );

	bool IsSwitchingTeamsAtRoundReset( void ) { return m_bSwitchingTeamsAtRoundReset; }

	float CheckTotalSmokedLength( float flRadius, Vector vecGrenadePos, Vector from, Vector to );

protected:
	loadout_positions_t PickRandomWeaponForDMBonus( void );

	void AssignStartingMoneyToAllPlayers( void );

	void InitializeGameTypeAndMode( void );

	bool m_bHasTriggeredRoundStartMusic;
	bool m_bHasTriggeredCoopSpawnReset;

public:
	BotProfileDevice_t GetMatchDevice( void ) const { return ( BotProfileDevice_t )( m_MatchDevice.Get() ); }

	void AddDroppedWeaponToList( CWeaponCSBase *pWeapon );
	void RemoveDroppedWeaponFromList( CWeaponCSBase *pWeapon );
	int GetTotalDroppedWeaponsInWorld( void ) { return std::ssize( m_weaponsDroppedInWorld ); }

protected:
	void ProcessAutoBalance( void );

private:
	void UnfreezeAllPlayers( void );

	bool m_bSwitchingTeamsAtRoundReset;
	int m_iMaxGunGameProgressiveWeaponIndex;

	std::vector< CHandle<CWeaponCSBase> > m_weaponsDroppedInWorld;
};

//-----------------------------------------------------------------------------
// Gets us at the team fortress game rules
//-----------------------------------------------------------------------------

inline CCSGameRules* CSGameRules()
{
	return static_cast<CCSGameRules*>(g_pGameRules);
}

// ==========================================================================================
// cs weapons (former :cstrike15.weapons)
// ==========================================================================================

class CWeaponCSBase : public CBaseCombatWeapon
{
	[[no_unique_address]] ks::kind_stamp< CWeaponCSBase > m_kindStamp{ this };
public:
	using CBaseCombatWeapon::GetBulletSpread_Impl;

	[[= ks::reflect::NetTable{ .name = "DT_WeaponCSBase" } ]]
	[[= ks::reflect::Exclude{ .table = "DT_AnimTimeMustBeFirst", .prop = "m_flAnimTime" } ]]
	[[= ks::reflect::Exclude{ .table = "DT_BaseAnimating", .prop = "m_nSequence" } ]]
	[[= ks::reflect::PredFrom<"m_flTimeWeaponIdle", ks::reflect::Pred{ .flags = FTYPEDESC_OVERRIDE | FTYPEDESC_NOERRORCHECK }>{} ]]
	[[= ks::reflect::PredFrom<"m_flNextPrimaryAttack", ks::reflect::Pred{ .flags = FTYPEDESC_OVERRIDE | FTYPEDESC_NOERRORCHECK }>{} ]]
	[[= ks::reflect::PredFrom<"m_flNextSecondaryAttack", ks::reflect::Pred{ .flags = FTYPEDESC_OVERRIDE | FTYPEDESC_NOERRORCHECK }>{} ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CWeaponCSBase, CBaseCombatWeapon );
	DECLARE_NETWORKCLASS();
	DECLARE_PREDICTABLE();

	CWeaponCSBase();
	~CWeaponCSBase();

		DECLARE_DATADESC();

		void CheckRespawn_Impl();
		 CBaseEntity* Respawn_Impl();

		const Vector& GetBulletSpread_Impl();
		float	GetDefaultAnimSpeed_Impl();

		void BulletWasFired( const Vector &vecStart, const Vector &vecEnd );
		bool ShouldRemoveOnRoundRestart();
	bool ShouldRemoveOnRoundRestart_Impl();
		void OnRoundRestart();

		bool DefaultReload( int iClipSize1, int iClipSize2, int iActivity );

		void SendActivityEvents( int nActEvents = ACT_VM_RELOAD );

		void Materialize_Impl();
		void AttemptToMaterialize();
		 void Use_Impl( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );

		bool IsRemoveable();
	bool IsRemoveable_Impl();

		void RemoveUnownedWeaponThink();

	int GetShotgunReloadState( void );
	int GetShotgunReloadState_Impl( void ) { return 0; } // only shotguns use this for multi-stage reloads

	bool	Holster_Impl( CBaseCombatWeapon *pSwitchingTo );
	void	AddViewmodelBob_Impl( CBaseViewModel *viewmodel, Vector &origin, QAngle &angles );
	float	CalcViewmodelBob_Impl( void );
	BobState_t		*GetBobState();
	// All predicted weapons need to implement and return true
	bool	IsPredicted_Impl() const;

 	bool			IsPistol() const;

	int GetWeaponPrice() const { return GetCSWpnData().										GetWeaponPrice( GetEconItemView() ); }
	bool IsFullAuto() const;
	bool IsFullAuto_Impl() const { return GetCSWpnData().											IsFullAuto( GetEconItemView() ); }
	int GetDamage() const;
	int GetDamage_Impl() const { return GetCSWpnData().											GetDamage( GetEconItemView() ); }
	int GetKillAward() const { return GetCSWpnData().										GetKillAward( GetEconItemView() ); }
	float GetCycleTime( int mode = Primary_Mode ) const { return GetCSWpnData().				GetCycleTime( GetEconItemView(), mode ); }
	float GetArmorRatio() const { return GetCSWpnData().										GetArmorRatio( GetEconItemView() ); }
	bool HasTraditionalScope() const { return GetCSWpnData().								HasTraditionalScope( GetEconItemView() ); }
	float GetInaccuracyStand( int mode = Primary_Mode ) const { return GetCSWpnData().		GetInaccuracyStand( GetEconItemView(), mode ); }
	float GetInaccuracyCrouch( int mode = Primary_Mode ) const { return GetCSWpnData().		GetInaccuracyCrouch( GetEconItemView(), mode ); }

	bool CannotShootUnderwater() const { return GetCSWpnData().								CannotShootUnderwater( GetEconItemView() ); }

	int GetRecoilMagnitude( int mode ) const { return GetCSWpnData().						GetRecoilMagnitude( GetEconItemView(), mode ); }
	int GetRecoilMagnitudeVariance( int mode ) const { return GetCSWpnData().				GetRecoilMagnitudeVariance( GetEconItemView(), mode ); }
	int GetRecoilAngle( int mode ) const { return GetCSWpnData().							GetRecoilAngle( GetEconItemView(), mode ); }
	int GetRecoilAngleVariance( int mode ) const { return GetCSWpnData().					GetRecoilAngleVariance( GetEconItemView(), mode ); }

	float GetMaxSpeed() const;
	float GetMaxSpeed_Impl() const { return GetCSWpnData().										GetMaxSpeed( GetEconItemView(), m_weaponMode ); }	// What's the player's max speed while holding this weapon.

	int GetZoomLevels() const { return GetCSWpnData().										GetZoomLevels( GetEconItemView() ); }

	bool CanBeUsedWithShield() const { return GetCSWpnData().							CanBeUsedWithShield(); }
	const char* GetZoomInSound() const { return GetCSWpnData().								GetZoomInSound(); }
	const char* GetZoomOutSound() const { return GetCSWpnData().								GetZoomOutSound(); }
	float GetBotAudibleRange() const { return GetCSWpnData().								GetBotAudibleRange(); }
	const char* GetWrongTeamMsg() const { return GetCSWpnData().								GetWrongTeamMsg(); }
	const char* GetAnimExtension() const { return GetCSWpnData().								GetAnimExtension(); }
	const char* GetShieldViewModel() const { return GetCSWpnData().								GetShieldViewModel(); }
	const char* GetSilencerModel() const { return GetCSWpnData().								GetSilencerModel(); }
	float GetAddonScale() const { return GetCSWpnData().									GetAddonScale(); }
	float GetThrowVelocity() const { return GetCSWpnData().								GetThrowVelocity(); }

	int GetZoomFOV( int nZoomLevel ) const;
	float GetZoomTime( int nZoomLevel ) const;

	CSWeaponType GetWeaponType( void ) const { return GetCSWpnData().GetWeaponType( GetEconItemView() ); }
	const char * GetDefinitionName( void ) const { return GetEconItemView()->GetStaticData()->GetDefinitionName(); }

	const CEconItemView* GetEconItemView_Impl( void ) const { return &m_EconItemView; }
	CEconItemView* GetEconItemView_Impl( void ) { return &m_EconItemView; }
	void InitializeEconItemView( const char *pszItemName );
	void SetEconItemDefinition( CEconItemDefinition *pDef );

	CCSPlayer* GetPlayerOwner() const;

	int GetRecoilSeed( void ) const;

	// Get CS-specific weapon data.
	CCSWeaponInfo const & GetCSWpnData() const;
	CCSWeaponInfo const & GetCSWpnData_Impl() const;
	int GetCSZoomLevel();
	int GetCSZoomLevel_Impl() { return 0; }

	// Get specific CS weapon ID (ie: WEAPON_AK47, etc)
	CSWeaponID GetCSWeaponID( void ) const;
	CSWeaponID GetCSWeaponID_Impl( void ) const { return m_nWeaponID; }

	// return true if this weapon is an instance of the given weapon type (ie: "IsA" WEAPON_GLOCK)
	bool IsA( CSWeaponID id ) const						{ return GetCSWeaponID() == id; }

	// return true if this weapon is a kinf of the given weapon type (ie: "IsKindOf" WEAPONTYPE_RIFLE )
	bool IsKindOf( CSWeaponType type ) const			{ return GetCSWpnData().GetWeaponType() == type; }

	const char		*GetTracerType_Impl( void ) { return GetCSWpnData().GetTracerEffectName( GetEconItemView() ); }

	loadout_positions_t GetDefaultLoadoutSlot( void ) { return (loadout_positions_t)( GetEconItemView() ? GetEconItemView()->GetItemDefinition()->GetLoadoutSlot( 0 ) : 0 ); }

	// return true if this weapon has a silencer equipped
	bool IsSilenced( void ) const { return m_bSilencerOn; }
	// return true is this weapon is capable of being silenced
	// TODO: allow weapons to define this in the weapon script file and have it live in WpnData
	bool HasSilencer( void ) const {
		return GetCSWpnData().HasSilencer( GetEconItemView() );
	}

	void SetWeaponModelIndex( const char *pName );
	void OnPickedUp_Impl( CBaseCombatCharacter *pNewOwner );

	void OnJump( float fImpulse );
	void OnLand( float fVelocity );

	float GetRecoveryTime( void );

	bool HasZoom();
	bool HasZoom_Impl() { return false; }
	void			CallSecondaryAttack();

public:
		void	Operator_HandleAnimEvent_Impl( animevent_t *pEvent, CBaseCombatCharacter *pOperator );
		bool	Reload_Impl();
		 void	Spawn_Impl();
		using BaseClass::KeyValue_Impl;
	 bool	KeyValue_Impl( const char *szKeyName, const char *szValue );

		 bool PhysicsSplash_Impl( const Vector &centerPoint, const Vector &normal, float rawSpeed, float scaledSpeed );

	bool IsUseable();
	bool	CanDeploy_Impl( void );
	void UpdateShieldState( void );
	void UpdateShieldState_Impl( void );
	bool	SendWeaponAnim_Impl( int iActivity );
	void	SendViewModelAnim_Impl( int nSequence );
	void	SecondaryAttack_Impl( void );
	bool CanPrimaryAttack( void );
	bool CanPrimaryAttack_Impl( void ) {return true;}
	 void	Precache_Impl( void );
	bool	CanBeSelected_Impl( void );
	Activity GetDeployActivity( void );
	Activity GetDeployActivity_Impl( void );
	bool	DefaultDeploy_Impl( char *szViewModel, char *szWeaponModel, int iActivity, char *szAnimExt );
	void 	DefaultTouch_Impl( CBaseEntity *pOther );	// default weapon touch
	bool DefaultPistolReload();

	bool	Deploy_Impl();
	void	Drop_Impl( const Vector &vecVelocity );
	bool PlayEmptySound();
	const char *GetShootSound_Impl( int iIndex ) const;
	const char * GetPlayerAnimationExtension( void ) const;
	const char * GetAddonModel( void ) const;
	void	ItemPostFrame_Impl();
	void	ItemBusyFrame_Impl();
	const char *GetViewModel_Impl( int viewmodelindex = 0 ) const;
	void WeaponReset( void );
	void WeaponReset_Impl( void ) {}
	bool WeaponHasBurst() const;
	bool WeaponHasBurst_Impl() const { return false; }
	bool IsInBurstMode() { return m_bBurstMode; }
    //lwss - added some more that were missing
    float GetBurstModeTimeBetweenShots();
	float GetBurstModeTimeBetweenShots_Impl() { return 0.0f; }
    float GetBurstModeCycleTime();
	float GetBurstModeCycleTime_Impl() { return 0.0f; }
    float GetZoomedCycleTime();
	float GetZoomedCycleTime_Impl() { return 0.0f; }
    //lwss end
	bool IsRevolver() const;
	bool IsRevolver_Impl() const { return false; }

	void			ItemPostFrame_ProcessPrimaryAttack( CCSPlayer *pPlayer );
	bool			ItemPostFrame_ProcessZoomAction( CCSPlayer *pPlayer );
	bool			ItemPostFrame_ProcessSecondaryAttack( CCSPlayer *pPlayer );
	void			ItemPostFrame_ProcessReloadAction( CCSPlayer *pPlayer );
	void			ItemPostFrame_ProcessIdleNoAction( CCSPlayer *pPlayer );

	void			ItemPostFrame_RevolverResetHaulback();

	[[= ks::reflect::Net{ .bits = 1, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< CSWeaponMode > m_weaponMode{ this };

	float GetInaccuracy() const;
	float GetSpread() const { return GetCSWpnData().GetSpread( GetEconItemView(), m_weaponMode.Get() ); }

	void UpdateAccuracyPenalty();

	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_CHANGES_OFTEN } ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE, .tolerance = TD_MSECTOLERANCE } ]] ks::net::var< float > m_fAccuracyPenalty{ this };
	float m_fAccuracySmoothedForZoom;
	float m_fScopeZoomEndTime;
	[[= ks::reflect::Net{ .side = ks::reflect::WireSide::Recv } ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< int > m_iRecoilIndex{ this };	// DEPRECATED. Kept for old demo compatibility.
	[[= ks::reflect::Net{ .bits = 32 } ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< float > m_flRecoilIndex{ this };
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bBurstMode{ this };

	[[= ks::reflect::Net{} ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_OVERRIDE | FTYPEDESC_NOERRORCHECK } ]] ks::net::var< float > m_flPostponeFireReadyTime{ this };
	void ResetPostponeFireReadyTime( void ) { m_flPostponeFireReadyTime = std::numeric_limits<float>::max(); }
	void SetPostponeFireReadyTime( float flFutureTime ) { m_flPostponeFireReadyTime = flFutureTime; }
	bool IsPostponFireReadyTimeElapsed( void ) { return (m_flPostponeFireReadyTime < gpGlobals->curtime); }

	bool IsReloadVisuallyComplete() {return m_bReloadVisuallyComplete; }
	[[= ks::reflect::Net{} ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< bool > m_bReloadVisuallyComplete{ this };

	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bSilencerOn{ this };
	[[= ks::reflect::Net{} ]] ks::net::var< float > m_flDoneSwitchingSilencer{ this };	// soonest time switching the silencer will be complete
	ks::net::var< float > m_flDroppedAtTime{ this }; // when was this weapon last dropped

	bool IsSwitchingSilencer( void ) { return ( m_flDoneSwitchingSilencer >= gpGlobals->curtime ); }

	void SetExtraAmmoCount( int count ) { m_iExtraPrimaryAmmo = count; }
	int GetExtraAmmoCount( void ) const { return m_iExtraPrimaryAmmo; }

	void SetPreviousOwner( CCSPlayer* player ) { m_hPrevOwner = ( CBasePlayer * )player; }
	CCSPlayer* GetPreviousOwner() const { return ( CCSPlayer* )m_hPrevOwner.Get(); }

    // [tj] Accessors for the donor system
	void SetDonor( CCSPlayer* player ) { m_donor.Set( player ); }
    CCSPlayer* GetDonor() const { return m_donor.Get(); }
    void SetDonated(bool donated) { m_donated = true;}
    bool GetDonated() const { return m_donated; }

    //[dwenger] Accessors for the prior owner list
	void AddToPriorOwnerList( CCSPlayer* pPlayer );
	bool IsAPriorOwner( CCSPlayer* pPlayer ) const;

	CCSPlayer * GetOriginalOwner();

	// Xuid methods stub (econ removed)
	uint64 GetOriginalOwnerXuid_Impl() const { return 0; }
	void SetOriginalOwnerXuid_Impl( uint32, uint32 ) {}

	[[= ks::reflect::Net{ .bits = -1 } ]] ks::net::var< int > m_iOriginalTeamNumber{ this };

	int GetOriginalTeamNumber()	{ return m_iOriginalTeamNumber; }

	void AddPriorOwner( CCSPlayer* pPlayer );
	bool WasOwnedByTeam( int teamNumber );
	bool CanBePickedUp( void ) { return m_bCanBePickedUp; }

protected:

	float CalculateNextAttackTime( float flCycleTime );
	void Recoil( CSWeaponMode weaponMode );

	[[= ks::reflect::Key{ .name = "CanBePickedUp" } ]] bool m_bCanBePickedUp;

private:
	CEconItemView m_EconItemView;
	[[= ks::reflect::Net{ .bits = 16, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nEconItemDefIndex{ this };

	CWeaponCSBase( const CWeaponCSBase & );public:


	int GetWeaponID_Impl( void ) const		{ return GetCSWeaponID(); }
private:

	CSWeaponID	m_nWeaponID;

	int		m_iExtraPrimaryAmmo;

	float	m_nextOwnerTouchTime;
	float	m_nextPrevOwnerTouchTime;

	[[= ks::reflect::Net{} ]] ks::net::handle< CBasePlayer > m_hPrevOwner{ this };

	int m_iDefaultExtraAmmo;

	// [dwenger] track all prior owners of this weapon
	std::vector< CCSPlayer* > m_PriorOwners;

	// [tj] To keep track of people who drop weapons for teammates during the buy round
	CHandle<CCSPlayer> m_donor;
	bool m_donated;

	void ResetGunHeat( void );
	void UpdateGunHeat( float heat, int iAttachmentIndex );

	[[= ks::reflect::Net{ .bits = 32 } ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< float > m_fLastShotTime{ this };

	bool m_bWasOwnedByCT;
	bool m_bWasOwnedByTerrorist;

	bool m_bFiredOutOfAmmoEvent;
	int m_numRemoveUnownedWeaponThink;

public:

	CIronSightController *GetIronSightController( void );
	void				 UpdateIronSightController( void );
	CIronSightController *m_IronSightController;
	[[= ks::reflect::Net{ .bits = 2, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Pred{ .flags = FTYPEDESC_INSENDTABLE } ]] ks::net::var< int > m_iIronSightMode{ this };

};

// class to keep track of and update iron sight values and state information
class CIronSightController
{

public:

	CIronSightController();

	bool				Init( CWeaponCSBase *pWeaponToMonitor );
	inline bool			IsInitializedAndAvailable( void )		{ return m_bIronSightAvailable; }

	void				UpdateIronSightAmount( void );

	float				GetIronSightFOV( float flDefaultFOV, bool bUseBiasedValue = false );

	inline float		GetIronSightAmount( void )				{ return m_flIronSightAmount; }
	inline float		GetIronSightAmountGained( void )		{ return m_flIronSightAmountGained; }
	inline float		GetIronSightAmountBiased( void )		{ return m_flIronSightAmountBiased; }

	inline float		GetIronSightIdealFOV( void )			{ return m_flIronSightFOV; }
	inline float		GetIronSightPullUpDuration( void )		{ return (m_flIronSightPullUpSpeed > 0) ? (1.0f / m_flIronSightPullUpSpeed) : 0.0f; } // pull up duration is how long the pull up would take in seconds, not the speed
	inline float		GetIronSightPutDownDuration( void )		{ return (m_flIronSightPutDownSpeed > 0) ? (1.0f / m_flIronSightPutDownSpeed) : 0.0f; } // put down duration is how long the put down would take in seconds, not the speed

	inline bool			IsApproachingSighted( void ); //still true when weapon is 100% ironsighted
	inline bool			IsApproachingUnSighted( void ); //still true when weapon is 0% ironsighted
	inline bool			IsDeploying( void ); //is still playing deploy animation
	inline bool			IsDropped( void ); //is dropped loose in the world with no player owner

	bool				IsInIronSight( void ); //true if the weapon is ironsighted any positive amount

	void				SetState( CSIronSightMode newState );

private:

	bool		m_bIronSightAvailable;				//only true if members are initialized, valid, and ready to use

	QAngle		m_angPivotAngle;
	Vector		m_vecEyePos;
	float		m_flIronSightAmount;				//0.0 (not ironsighted at all) to 1.0 (fully looking down the sights)
	float		m_flIronSightAmountGained;
	float		m_flIronSightAmountBiased;
	float		m_flIronSightPullUpSpeed;			//speed to pull the weapon up to the eye
	float		m_flIronSightPutDownSpeed;			//speed to put the weapon back down into normal viewmodel position
	float		m_flIronSightPivotForward;
	float		m_flIronSightFOV;
	float		m_flIronSightLooseness;				//how rigidly the viewmodel reacts to changes in m_vecViewDeltaVelocity

	CWeaponCSBase	*m_pAttachedWeapon;

};

// ==========================================================================================
// cs players (former :cstrike15.player)
// ==========================================================================================



// Function table for each player state.
class CCSPlayerStateInfo
{
public:
	CSPlayerState m_iPlayerState;
	const char *m_pStateName;

	void (CCSPlayer::*pfnEnterState)();	// Init and deinit the state.
	void (CCSPlayer::*pfnLeaveState)();

	void (CCSPlayer::*pfnPreThink)();	// Do a PreThink() in this state.
};

//=======================================
//Record of either damage taken or given.
//Contains the player name that we hurt or that hurt us,
//and the total damage
//=======================================
class CDamageRecord
{
public:
	CDamageRecord( CCSPlayer * pPlayerDamager, CCSPlayer * pPlayerRecipient, int iDamage, int iCounter, int iActualHealthRemoved );

	void AddDamage( int iDamage, int iCounter, int iActualHealthRemoved = 0 );

	bool IsDamageRecordStillValidForDamagerAndRecipient( CCSPlayer * pPlayerDamager, CCSPlayer * pPlayerRecipient );
	bool IsDamageRecordValidPlayerToPlayer(void) { return ( this && m_PlayerDamager && m_PlayerRecipient) ? true : false; }

	CCSPlayer* GetPlayerDamagerPtr( void ) { return m_PlayerDamager; }
	CCSPlayer* GetPlayerRecipientPtr( void ) { return m_PlayerRecipient; }

	char *GetPlayerDamagerName( void ) { return m_szPlayerDamagerName; }
	char *GetPlayerRecipientName( void ) { return m_szPlayerRecipientName; }

	int GetDamage( void ) { return m_iDamage; }
	int GetActualHealthRemoved( void ) { return m_iActualHealthRemoved; }
	int GetNumHits( void ) { return m_iNumHits; }

	CCSPlayer* GetPlayerDamagerControlledBotPtr( void ) { return m_PlayerDamagerControlledBot; }
	CCSPlayer* GetPlayerRecipientControlledBotPtr( void ) { return m_PlayerRecipientControlledBot; }

private:
	CHandle<CCSPlayer> m_PlayerDamager;
	CHandle<CCSPlayer> m_PlayerRecipient;

	char m_szPlayerDamagerName[MAX_PLAYER_NAME_LENGTH];
	char m_szPlayerRecipientName[MAX_PLAYER_NAME_LENGTH];

	int m_iDamage;		//how much damage was delivered
	int m_iActualHealthRemoved;		//how much damage was actually applied
	int m_iNumHits;		//how many hits
	int	m_iLastBulletUpdate; // update counter

	CHandle<CCSPlayer> m_PlayerDamagerControlledBot;
	CHandle<CCSPlayer> m_PlayerRecipientControlledBot;
};

typedef std::vector< std::unique_ptr< CDamageRecord > > DamageRecordList_t;

class CCSPlayer : public CBaseMultiplayerPlayer, public ICSPlayerAnimStateHelpers
{
	[[no_unique_address]] ks::kind_stamp< CCSPlayer > m_kindStamp{ this };
	friend class CBasePlayer;	// CBasePlayer::Name reaches CCSPlayer::Name_Impl (cs_player_dispatch.cpp)
	[[= ks::reflect::NetTable{ .name = "DT_CSLocalPlayerExclusive", .base = false } ]]
	[[= ks::reflect::From<"m_vecOrigin",
	ks::reflect::Net{ .bits = -1, .low = 0.0f, .high = kHighDefault, .flags = SPROP_NOSCALE|SPROP_CHANGES_OFTEN,
	.enc = ks::reflect::WireEnc::VectorXY, .table = "DT_CSLocalPlayerExclusive", .priority = SENDPROP_LOCALPLAYER_ORIGINXY_PRIORITY },
	SendProxy_OriginXY>{} ]]
	[[= ks::reflect::From<"m_vecOrigin",
	ks::reflect::Net{ .bits = -1, .low = 0.0f, .high = kHighDefault, .flags = SPROP_NOSCALE|SPROP_CHANGES_OFTEN,
	.table = "DT_CSLocalPlayerExclusive", .index = 2, .priority = SENDPROP_LOCALPLAYER_ORIGINZ_PRIORITY },
	SendProxy_OriginZ>{} ]]
	[[= ks::reflect::NetTable{ .name = "DT_CSNonLocalPlayerExclusive", .base = false } ]]
	[[= ks::reflect::From<"m_vecOrigin",
	ks::reflect::Net{ .bits = -1, .low = 0.0f, .high = kHighDefault, .flags = SPROP_NOSCALE|SPROP_CHANGES_OFTEN,
	.enc = ks::reflect::WireEnc::VectorXY, .table = "DT_CSNonLocalPlayerExclusive", .priority = SENDPROP_NONLOCALPLAYER_ORIGINXY_PRIORITY },
	SendProxy_OriginXY>{} ]]
	[[= ks::reflect::From<"m_vecOrigin",
	ks::reflect::Net{ .bits = -1, .low = 0.0f, .high = kHighDefault, .flags = SPROP_NOSCALE|SPROP_CHANGES_OFTEN,
	.table = "DT_CSNonLocalPlayerExclusive", .index = 2, .priority = SENDPROP_NONLOCALPLAYER_ORIGINZ_PRIORITY },
	SendProxy_OriginZ>{} ]]
	[[= ks::reflect::NetTable{ .name = "DT_CSPlayer" } ]]
	[[= ks::reflect::From<"m_ArmorValue",
	ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED }>{} ]]
	[[= ks::reflect::Exclude{ .table = "DT_BaseAnimating", .prop = "m_flPoseParameter" } ]]
	[[= ks::reflect::Exclude{ .table = "DT_BaseAnimating", .prop = "m_flPlaybackRate" } ]]
	[[= ks::reflect::Exclude{ .table = "DT_BaseAnimating", .prop = "m_nSequence" } ]]
	[[= ks::reflect::Exclude{ .table = "DT_BaseAnimating", .prop = "m_nNewSequenceParity" } ]]
	[[= ks::reflect::Exclude{ .table = "DT_BaseAnimating", .prop = "m_nResetEventsParity" } ]]
	[[= ks::reflect::Exclude{ .table = "DT_BaseAnimating", .prop = "m_nMuzzleFlashParity" } ]]
	[[= ks::reflect::Exclude{ .table = "DT_BaseEntity", .prop = "m_angRotation" } ]]
	[[= ks::reflect::Exclude{ .table = "DT_BaseEntity", .prop = "m_vecOrigin" } ]]
	[[= ks::reflect::Exclude{ .table = "DT_BaseEntity", .prop = "m_cellbits" } ]]
	[[= ks::reflect::Exclude{ .table = "DT_BaseEntity", .prop = "m_cellX" } ]]
	[[= ks::reflect::Exclude{ .table = "DT_BaseEntity", .prop = "m_cellY" } ]]
	[[= ks::reflect::Exclude{ .table = "DT_BaseEntity", .prop = "m_cellZ" } ]]
	[[= ks::reflect::Exclude{ .table = "DT_ServerAnimationData", .prop = "m_flCycle" } ]]
	[[= ks::reflect::Exclude{ .table = "DT_AnimTimeMustBeFirst", .prop = "m_flAnimTime" } ]]
	[[= ks::reflect::SubTable<"cslocaldata", &DT_CSLocalPlayerExclusive::g_SendTable, SendProxy_SendLocalDataTable>{} ]]
	[[= ks::reflect::SubTable<"csnonlocaldata", &DT_CSNonLocalPlayerExclusive::g_SendTable, SendProxy_SendNonLocalDataTable>{} ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CCSPlayer, CBaseMultiplayerPlayer );
	DECLARE_SERVERCLASS();
	DECLARE_PREDICTABLE();
	DECLARE_DATADESC();

	CCSPlayer();
	~CCSPlayer();

	static CCSPlayer *CreatePlayer( const char *className, edict_t *ed );
	static CCSPlayer* Instance( int iEnt );

	void		Precache_Impl();
	void		Spawn_Impl();
	void		InitialSpawn_Impl( void );
	void		UpdateOnRemove_Impl( void );
	void		PostSpawnPointSelection_Impl( void );

	void SetCSSpawnLocation( Vector position, QAngle angle );

	void		ImpulseCommands_Impl();
	void		CheatImpulseCommands_Impl( int iImpulse );
	void		PlayerRunCommand_Impl( CUserCmd *ucmd, IMoveHelper *moveHelper );
	void		PostThink_Impl();

	void				SprayPaint( ks::net::CCSUsrMsg_PlayerDecalDigitalSignature const &msg );

	// Registered for its lifetime: every player damage calls the callback (non-owning; the callable
	// lives at least as long as the listener, usually it is the object deriving from the listener).
	class ITakeDamageListener
	{
	public:
		using Callback = std::function_ref< void( CCSPlayer *pVictim, CTakeDamageInfo &infoTweakable ) >;
		explicit ITakeDamageListener( Callback callback );
		~ITakeDamageListener();
		ITakeDamageListener( const ITakeDamageListener & ) = delete;
		ITakeDamageListener &operator=( const ITakeDamageListener & ) = delete;
		void OnTakeDamageListenerCallback( CCSPlayer *pVictim, CTakeDamageInfo &infoTweakable ) { m_callback( pVictim, infoTweakable ); }
	private:
		Callback m_callback;
	};
	int			OnTakeDamage_Impl( const CTakeDamageInfo &inputInfo );
	int			OnTakeDamage_Alive_Impl( const CTakeDamageInfo &info );

	void		Event_Killed_Impl( const CTakeDamageInfo &info );
	void		Event_KilledOther_Impl( CBaseEntity *pVictim, const CTakeDamageInfo &info );

	void		TraceAttack_Impl( const CTakeDamageInfo &inputInfo, const Vector &vecDir, trace_t *ptr );

	void FindMatchingWeaponsForTeamLoadout( const char *pchName, int nTeam, bool bMustBeTeamSpecific, std::vector< CEconItemView* > &matchingWeapons );
	CBaseEntity	*GiveNamedItem_Impl( const char *pchName, int iSubType = 0, CEconItemView *pScriptItem = nullptr, bool bForce = false );

	bool		IsBeingGivenItem() const { return m_bIsBeingGivenItem; }

	CBaseEntity *FindUseEntity_Impl( void );
	bool		IsUseableEntity_Impl( CBaseEntity *pEntity, unsigned int requiredCaps );

	void		CreateViewModel_Impl( int viewmodelindex = 0 );
	void		ShowViewPortPanel_Impl( const char * name, bool bShow = true, KeyValues *data = nullptr );

	void HandleOutOfAmmoKnifeKills( CCSPlayer* pAttackerPlayer, CWeaponCSBase* pAttackerWeapon );
	// This passes the event to the client's and server's CPlayerAnimState.
	void DoAnimationEvent( PlayerAnimEvent_t event, int nData = 0 );

	// from CBasePlayer
	void		SetupVisibility_Impl( CBaseEntity *pViewEntity, unsigned char *pvs, int pvssize );

	bool		ShouldCheckOcclusion_Impl( CBasePlayer *pOtherPlayer );

	bool		ShouldCollide_Impl( int collisionGroup, int contentsMask ) const;

	// from CBasePlayer
	bool		IsValidObserverTarget_Impl(CBaseEntity * target);
	CBaseEntity* FindNextObserverTarget_Impl( bool bReverse );

	int 		GetNextObserverSearchStartPoint_Impl( bool bReverse );

	bool UpdateDispatchLayer_Impl( CAnimationLayer *pLayer, CStudioHdr *pWeaponStudioHdr, int iSequence );

// In shared code.
public:

	// ICSPlayerAnimState overrides.
	CWeaponCSBase* CSAnim_GetActiveWeapon_Impl() ;
	bool CSAnim_CanMove_Impl() ;

	float GetPlayerMaxSpeed_Impl();
	void CheckForWeaponFiredAchievement();

	void FireBullet(
		Vector vecSrc,
		const QAngle &shootAngles,
		float flDistance,
		float flPenetration,
		int nPenetrationCount,
		int iBulletType,
		int iDamage,
		float flRangeModifier,
		CBaseEntity *pevAttacker,
		bool bDoEffects,
		float xSpread, float ySpread );

	bool HandleBulletPenetration(
		float &flPenetration,
		int &iEnterMaterial,
		bool &hitGrate,
		trace_t &tr,
		Vector &vecDir,
		surfacedata_t *pSurfaceData,
		float flPenetrationModifier,
		float flDamageModifier,
		bool bDoEffects,
		int iDamageType,
		float flPenetrationPower,
		int &nPenetrationCount,
		Vector &vecSrc,
		float flDistance,
		float flCurrentDistance,
		float &fCurrentDamage );

	QAngle	GetAimPunchAngle_Impl( void );
	QAngle	GetRawAimPunchAngle( void ) const;

	void KickBack(
		float fAngle,
		float fMagnitude );

	void GetBulletTypeParameters(
		int iBulletType,
		float &fPenetrationPower,
		float &flPenetrationDistance );

	int GetDefaultCrouchedFOV( void ) const;

	void DisplayPenetrationDebug( Vector vecEnter, Vector vecExit, float flDistance, float flInitialDamage, float flDamageLostImpact, float flTotalLostDamage, short nEnterSurf, short nExitSurf );

	// Returns true if the player is allowed to move.
	bool CanMove() const;

	// Returns the player mask which includes the solid mask plus the team mask.
	unsigned int PhysicsSolidMaskForEntity_Impl( void ) const;

	void OnJump( float fImpulse );
	void OnLand( float fVelocity );

	bool HasC4() const;	// Is this player carrying a C4 bomb?
	bool IsVIP() const;
	bool IsCloseToActiveBomb();
	bool IsCloseToHostage();
	bool IsObjectiveKill( CCSPlayer* pCSVictim );

	int GetClass( void ) const;

	void MakeVIP( bool isVIP );

	void SetAnimation_Impl( PLAYER_ANIM playerAnim );
	void DoAnimStateEvent( PlayerAnimEvent_t evt );

	bool StartReplayMode_Impl( float fDelay, float fDuration, int iEntity );
	void StopReplayMode_Impl();
	void PlayUseDenySound_Impl();

	bool IsOtherSameTeam( int nTeam );
	bool IsOtherEnemy( CCSPlayer *pPlayer );
	bool IsOtherEnemy( int nEntIndex );
	bool IsOtherEnemyAndPlaying( int nEntIndex ); // Doesn't consider observer to be an enemy

public:

	// Simulates a single frame of movement for a player
	void RunPlayerMove( const QAngle& viewangles, float forwardmove, float sidemove, float upmove, unsigned short buttons, byte impulse, float frametime );
	void HandleAnimEvent_Impl( animevent_t *pEvent );

	void UpdateStepSound_Impl( surfacedata_t *psurface, const Vector &vecOrigin, const Vector &vecVelocity  );
	void PlayStepSound_Impl( Vector &vecOrigin, surfacedata_t *psurface, float fvol, bool force );

	// from cbasecombatcharacter
	void InitVCollision_Impl( const Vector &vecAbsOrigin, const Vector &vecAbsVelocity );
	void VPhysicsShadowUpdate_Impl( IPhysicsObject *pPhysics );

	bool HasWeaponOfType( int nWeaponID ) const;
	bool IsPrimaryOrSecondaryWeapon( CSWeaponType nType );

	bool IsTaunting( void ) const { return m_bIsTaunting; }
	bool IsThirdPersonTaunt( void ) const { return m_bIsThirdPersonTaunt; }
	float GetTauntYaw( void ) const { return m_flTauntYaw; }
	void StopTaunting( void ) { m_bIsTaunting = false; }

	bool IsLookingAtWeapon( void ) const { return m_bIsLookingAtWeapon; }
	bool IsHoldingLookAtWeapon( void ) const { return m_bIsHoldingLookAtWeapon; }
	void StopLookingAtWeapon( void ) { m_bIsLookingAtWeapon = false; m_bIsHoldingLookAtWeapon = false; }
	void ModifyTauntDuration( float flTimingChange );

	CBaseEntity *GetUsableHighPriorityEntity( void );
	bool GetUseConfigurationForHighPriorityUseEntity( CBaseEntity *pEntity, CConfigurationForHighPriorityUseEntity_t &cfg );

	bool HasShield() const;
	bool IsShieldDrawn() const;
	void GiveShield( void );
	void RemoveShield( void );
	bool IsProtectedByShield( void ) const;		// returns true if player has a shield and is currently hidden behind it

	bool HasPrimaryWeapon( void );
	bool HasSecondaryWeapon( void );

	bool IsReloading( void ) const;				// returns true if current weapon is reloading

	void GiveDefaultItems();
	void GiveDefaultWearables();
	void GiveWearableFromSlot( loadout_positions_t position );
	void RemoveAllItems_Impl( bool removeSuit );	//overridden to remove the defuser
	void ValidateWearables( void );

	// Reset account, get rid of shield, etc..
	void Reset( bool resetScore );

	void RoundRespawn( void );
	void ObserverRoundRespawn( void );
	void CheckTKPunishment( void );

	void ObserverUse_Impl( bool bIsPressed ); // observer pressed use

	// Add money to this player's account.
	void ResetAccount();
	void InitializeAccount( int amount = -1 );
	void AddAccount( int amount, bool bTrackChange = true, bool bItemBought = false, const char *pItemName = nullptr );
	bool AreAccountAwardsEnabled( PlayerCashAward::Type reason ) const;
	void AddAccountAward( PlayerCashAward::Type reason );
	void AddAccountAward( PlayerCashAward::Type reason, int amount, const CWeaponCSBase *pWeapon = nullptr );
	void AddAccountFromTeam( int amount, bool bTrackChange, TeamCashAward::Type reason );

	int AddDeathmatchKillScore( int nScore, CSWeaponID wepID, int iSlot, bool bIsAssist = false, const char* szVictim = nullptr );

	void HintMessage( const char *pMessage, bool bDisplayIfDead, bool bOverrideClientSettings = false ); // Displays a hint message to the player
	CHintMessageQueue *m_pHintMessageQueue;
	unsigned int m_iDisplayHistoryBits;
	bool m_bShowHints;
	float m_flLastAttackedTeammate;
	float m_flNextMouseoverUpdate;
	void UpdateMouseoverHints();

	float m_flDominateEffectDelayTime;
	EHANDLE m_hDominateEffectPlayer;

	// mark this player as not receiving money at the start of the next round.
	void ProcessSuicideAsKillReward();
	void MarkAsNotReceivingMoneyNextRound( bool bAllowMoneyNextRound = false );
	bool DoesPlayerGetRoundStartMoney(); // self-explanitory :)

	bool ShouldPickupItemSilently_Impl( CBaseCombatCharacter *pNewOwner );

	void DropC4();	// Get rid of the C4 bomb.

	[[= ks::reflect::Net{} ]] ks::net::handle< CBaseEntity > m_hCarriedHostage{ this };	// networked entity handle
	//EHANDLE GetCarriedHostage() const;
	void GiveCarriedHostage( EHANDLE hHostage );
	void RefreshCarriedHostage( bool bForceCreate );
	void RemoveCarriedHostage();
	[[= ks::reflect::Net{} ]] ks::net::handle< CBaseEntity > m_hCarriedHostageProp{ this };	// networked entity handle
	EHANDLE	m_hHostageViewModel;

	bool HasDefuser();		// Is this player carrying a bomb defuser?
	void GiveDefuser( bool bPickedUp = false );		// give the player a defuser
	void RemoveDefuser();	// remove defuser from the player and remove the model attachment

	bool PickedUpDefuser() { return m_bPickedUpDefuser; }
	void SetDefusedWithPickedUpKit(bool bDefusedWithPickedUpKit) { m_bDefusedWithPickedUpKit = bDefusedWithPickedUpKit; }
	bool GetDefusedWithPickedUpKit() { return m_bDefusedWithPickedUpKit; }
	bool AttemptedToDefuseBomb() { return m_bAttemptedDefusal; }

	void SetDefusedBombWithThisTimeRemaining( float flTimeRemaining ) { m_flDefusedBombWithThisTimeRemaining = flTimeRemaining; }
	float GetDefusedBombWithThisTimeRemaining() { return m_flDefusedBombWithThisTimeRemaining; }

	bool IsBlindForAchievement();	// more stringent than IsBlind; more accurately represents when the player can see again

	// [jpaquin] auto refill ammo
	float m_flNextAutoBuyAmmoTime;
	void AutoBuyAmmo( bool bForce = false );
	void GuardianForceFillAmmo( void );

	bool IsBlind( void ) const;		// return true if this player is blind (from a flashbang)
	void Blind( float holdTime, float fadeTime, float startingAlpha = 255 );
	void Blind_Impl( float holdTime, float fadeTime, float startingAlpha = 255 );	// player blinded by a flashbang
	void Unblind( void );	// removes the blind effect from the player
	float m_blindUntilTime;
	float m_blindStartTime;

	void Deafen( float flDistance );		//make the player deaf / apply dsp preset to muffle sound

	void ApplyDeafnessEffect();				// apply the deafness effect for a nearby explosion.

	bool IsAutoFollowAllowed( void ) const;		// return true if this player will allow bots to auto follow
	void InhibitAutoFollow( float duration );	// prevent bots from auto-following for given duration
	void AllowAutoFollow( void );				// allow bots to auto-follow immediately
	float m_allowAutoFollowTime;				// bots can auto-follow after this time

	// Have this guy speak a message into his radio.
	void Radio( const char *szRadioSound, const char *szRadioText = nullptr , bool bTriggeredAutomatically = false );
	void ConstructRadioFilter( CRecipientFilter& filter );
	float m_flGotHostageTalkTimer;
	float m_flDefusingTalkTimer;
	float m_flC4PlantTalkTimer;

	bool CanHearAndReadChatFrom_Impl( CBasePlayer *pPlayer );

	void EmitPrivateSound( const char *soundName );		///< emit given sound that only we can hear

	bool Weapon_Switch_Impl( CBaseCombatWeapon *pWeapon, int viewmodelindex = 0 );
	CWeaponCSBase* GetActiveCSWeapon() const;

	int GetNumTriggerPulls() { return m_triggerPulls; }
	void LogTriggerPulls();

	void PreThink_Impl();

	// This is the think function for the player when they first join the server and have to select a team
	void JoiningThink();

	bool ClientCommand_Impl( const CCommand &args );

	bool AllowTaunts( void );
	void Taunt( void );
	void LookAtHeldWeapon( void );

	void SendJoinTeamFailedMessage( int reason, bool raiseTeamScreen );

	bool HandleCommand_JoinClass( void );
	bool HandleCommand_JoinTeam( int iTeam, bool bQueue = false, int iCoachTeam = 0 ); // if bQueue is true then the team move will not occur until round restart

	BuyResult_e HandleCommand_Buy( const char *item, int nPos = -1, bool bAddToRebuy = true );
	BuyResult_e HandleCommand_Buy_Internal( const char * item, int nPos = -1, bool bAddToRebuy = true  );

	ks::net::var< bool > m_bIsBuyMenuOpen{ this };
	bool IsBuyMenuOpen( void ) { return m_bIsBuyMenuOpen; }
	void SetBuyMenuOpen( bool bOpen );

	AcquireResult::Type CanAcquire( CSWeaponID weaponId, AcquireMethod::Type acquireMethod, CEconItemView *pItem = nullptr );
	int					GetCarryLimit( CSWeaponID weaponId );
	int	GetWeaponPrice( CSWeaponID weaponId, const CEconItemView *pWepView = nullptr ) const;
	CWeaponCSBase*		CSWeapon_OwnsThisType( CEconItemView *pItem ) const;

	void HandleMenu_Radio1( int slot );
	void HandleMenu_Radio2( int slot );
	void HandleMenu_Radio3( int slot );

	float m_flRadioTime;
	int m_iRadioMessages;
	int iRadioMenu;

	void ListPlayers();

	bool m_bIgnoreRadio;

	// Returns one of the CS_CLASS_ enums.
	int PlayerClass() const;

	void MoveToNextIntroCamera();

	// Used to be GETINTOGAME state.
	void GetIntoGame();

	CBaseEntity* EntSelectSpawnPoint_Impl();

	void SetProgressBarTime( int barTime );
	void PlayerDeathThink_Impl();
	void PlayerForceTeamThink_Impl();
	void ResetForceTeamThink();

	bool StartObserverMode_Impl( int mode );
	bool SetObserverTarget_Impl( CBaseEntity *target );
	void ValidateCurrentObserverTarget_Impl( void );
	void CheckObserverSettings_Impl( void );

	void Weapon_Equip_Impl( CBaseCombatWeapon *pWeapon );
	bool BumpWeapon_Impl( CBaseCombatWeapon *pWeapon );
	bool Weapon_CanUse_Impl( CBaseCombatWeapon *pWeapon );

	void ClearFlashbangScreenFade ( void );
	bool ShouldDoLargeFlinch( const CTakeDamageInfo& info, int nHitGroup );

	void ResetStamina( void );
	bool IsArmored( int nHitGroup );
	void Pain( CCSPlayer* attacker, bool HasArmour, int nDmgTypeBits = 0 );

	void DeathSound_Impl( const CTakeDamageInfo &info );

	bool Weapon_CanSwitchTo_Impl( CBaseCombatWeapon *pWeapon );
	void OnSwitchWeapons_Impl( CBaseCombatWeapon* pWeapon );
	void ChangeTeam_Impl( int iTeamNum );
	void SwitchTeam( int iTeamNum );	// Changes teams without penalty - used for auto team balancing

	void ModifyOrAppendCriteria_Impl( AI_CriteriaSet& set );
	void ModifyOrAppendPlayerCriteria_Impl( AI_CriteriaSet& set );

	void OnDamagedByExplosion_Impl( const CTakeDamageInfo &info );

	bool CanKickFromTeam_Impl( int kickTeam );

	// Called whenever this player fires a shot.
	void NoteWeaponFired();
	bool WantsLagCompensationOnEntity_Impl( const CBaseEntity *pPlayer, const CUserCmd *pCmd, const std::bitset<MAX_EDICTS> *pEntityTransmitBits ) const;

	// training map - used to set hud element visibility via script
	void SetMiniScoreHidden( bool bHidden ) { m_bHud_MiniScoreHidden = bHidden; }
	bool IsMiniScoreHidden( void ) { return m_bHud_MiniScoreHidden; }
	void SetRadarHidden( bool bHidden ) { m_bHud_RadarHidden = bHidden; }
	bool IsRadarHidden( void ) { return m_bHud_RadarHidden; }

	void SetLastKillerIndex( int nLastKillerIndex ) { m_nLastKillerIndex = nLastKillerIndex; }
	int GetLastKillerIndex( void ) { return m_nLastKillerIndex; }
	void SetLastConcurrentKilled( int nLastConcurrentKilled ) { m_nLastConcurrentKilled = nLastConcurrentKilled; }
	int GetLastConcurrentKilled( void ) { return m_nLastConcurrentKilled; }
	void SetDeathCamMusicIndex( int nDeathCamMusicIndex ) { m_nDeathCamMusic = nDeathCamMusicIndex; }
	int GetDeathCamMusicIndex( void ) { return m_nDeathCamMusic; }

	void UpdateEquippedCoinFromInventory();
	void SetRank( MedalCategory_t category, MedalRank_t rank );
	MedalRank_t GetRank( MedalCategory_t category ) { return m_rank.Get( category ); }
	void UpdateRankFromKV( KeyValues *pKV );

	void UpdateEquippedMusicFromInventory();
	void SetMusicID( uint16 unMusicID );
	uint32 GetMusicID( ) { return m_unMusicID.Get(); }

	void UpdateEquippedPlayerSprayFromInventory();

	void UpdatePersonaDataFromInventory();
	CEconPersonaDataPublic const * GetPersonaDataPublic() const;

	void AwardAchievement_Impl( int iAchievement, int iCount = 1 );

// ------------------------------------------------------------------------------------------------ //
// Player state management.
// ------------------------------------------------------------------------------------------------ //
public:

	void State_Transition( CSPlayerState newState );	// Cleanup the previous state and enter a new state.
	CSPlayerState State_Get() const;				// Get the current state.

private:
	void State_Enter( CSPlayerState newState );		// Initialize the new state.
	void State_Leave();								// Cleanup the previous state.
	void State_PreThink();							// Update the current state.

	// Find the state info for the specified state.
	static CCSPlayerStateInfo* State_LookupInfo( CSPlayerState state );

	// This tells us which state the player is currently in (joining, observer, dying, etc).
	// Each state has a well-defined set of parameters that go with it (ie: observer is movetype_noclip, nonsolid,
	// invisible, etc).
	[[= ks::reflect::Net{ .bits = 4, .flags = SPROP_UNSIGNED } ]] ks::net::var< CSPlayerState > m_iPlayerState{ this };

	CCSPlayerStateInfo *m_pCurStateInfo;			// This can be NULL if no state info is defined for m_iPlayerState.

	// tells us whether or not this player gets money at the start of the next round.
	bool m_receivesMoneyNextRound;

	// Specific state handler functions.
	void State_Enter_WELCOME();
	void State_PreThink_WELCOME();

	void State_Enter_PICKINGTEAM();
	void State_Enter_PICKINGCLASS();

	void State_Enter_ACTIVE();
	void State_PreThink_ACTIVE();

	void State_Enter_OBSERVER_MODE();
	void State_Leave_OBSERVER_MODE();
	void State_PreThink_OBSERVER_MODE();

	void State_Enter_GUNGAME_RESPAWN();
	void State_PreThink_GUNGAME_RESPAWN();
	void TryGungameRespawn();

	void State_Enter_DEATH_WAIT_FOR_KEY();
	void State_PreThink_DEATH_WAIT_FOR_KEY();

	void State_Enter_DEATH_ANIM();
	void State_PreThink_DEATH_ANIM();

public:	// dispatched over EntityKinds
	int FlashlightIsOn_Impl( void );
	bool FlashlightTurnOn_Impl( bool playSound = false );
	void FlashlightTurnOff_Impl( bool playSound = false );
private:

	void UpdateAddonBits();
	void ProcessSpottedEntityUpdate();
	void AppendSpottedEntityUpdateMessage( int entindex, bool bSpotted,
		ks::net::CCSUsrMsg_ProcessSpottedEntityUpdate::SpottedEntityUpdate *pMsg );
	//void UpdateTeamMoney();
	int GetAccountForScoreboard();

public:
	bool StartHltvReplayEvent( const ClientReplayEventParams_t &params );
	int		GetHealth() const		{ return m_iHealth; }
	void	SetHealth_Impl( int amt );

	void				SetDeathPose( const int &iDeathPose ) { m_iDeathPose = iDeathPose; }
	void				SetDeathPoseFrame( const int &iDeathPoseFrame ) { m_iDeathFrame = iDeathPoseFrame; }
	void				SetDeathPoseYaw( const float &flDeathPoseYaw ) { m_flDeathYaw = flDeathPoseYaw; }

	void				SelectDeathPose( const CTakeDamageInfo &info );

	bool				MadeFinalGunGameProgressiveKill( void ) { return m_bMadeFinalGunGameProgressiveKill; }
	bool				JustLeftSpawnImmunity(){return m_fJustLeftImmunityTime > 0.0f;}

	void		IncrementFragCount_Impl( int nCount, int nHeadshots = 0 );
	void		IncrementAssistsCount_Impl( int nCount );
	void		IncrementDeathCount_Impl( int nCount );
	void				IncrementTeamKillsCount( int nCount );
	void				IncrementHostageKillsCount( int nCount );
	void				IncrementTeamDamagePoints( int numDamagePoints );

	void	SetLastKillTime( float time );
	float	GetLastKillTime();
	void	IncrementKillStreak( int nCount );
	void	ResetKillStreak();
	int		GetKillStreak();

	void	ResetNumRoundKills() { m_iNumRoundKills = 0; m_iNumRoundKillsHeadshots = 0; }

	int GetNumConcurrentDominations( void );
	void GiveWeaponFromID ( int nWeaponID );

private:
	int		m_iKillStreak;
	float	m_flLastKillTime;

	int	m_iDeathPose;
	int	m_iDeathFrame;
	float m_flDeathYaw;
	bool m_bAbortFreezeCam;
	bool m_bJustBecameSpectator;

	bool m_bRespawning;
	int m_iNumGunGameTRBombTotalPoints;
	bool m_bShouldProgressGunGameTRBombModeWeapon;
	bool m_switchTeamsOnNextRoundReset;
	float m_fJustLeftImmunityTime;
	float m_lowHealthGoalTime;

	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_UNSIGNED } ]] ks::net::array< MedalRank_t, MEDAL_CATEGORY_COUNT > m_rank{ this };
	bool m_bNeedToUpdateCoinFromInventory;

	[[= ks::reflect::Net{ .bits = 16, .flags = SPROP_UNSIGNED } ]] ks::net::var< uint16 > m_unMusicID{ this };
	bool m_bNeedToUpdateMusicFromInventory;

	uint16 m_unEquippedPlayerSprayIDs[ /*LOADOUT_POSITION_SPRAY3*/ LOADOUT_POSITION_SPRAY0 + 1 - LOADOUT_POSITION_SPRAY0 ];
	bool m_bNeedToUpdatePlayerSprayFromInventory;

	CEconPersonaDataPublic *m_pPersonaDataPublic;
	bool m_bNeedToUpdatePersonaDataPublicFromInventory;

protected:
public:	// dispatched over EntityKinds
	void AttemptToExitFreezeCam_Impl( void );
protected:

	void GiveCurrentProgressiveGunGameWeapon( void );
	void GiveNextProgressiveGunGameWeapon( void );
	void SubtractProgressiveWeaponIndex( void );

	void SendGunGameWeaponUpgradeAlert( void );

public:

	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bIsScoped{ this };
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bIsWalking{ this };
	// Predicted variables.
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bResumeZoom{ this };
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bIsDefusing{ this };			// tracks whether this player is currently defusing a bomb
	bool IsDefusing( void ) { return m_bIsDefusing; }
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bIsGrabbingHostage{ this };			// tracks whether this player is currently grabbing a hostage
	[[= ks::reflect::Net{} ]] ks::net::var< float > m_fImmuneToGunGameDamageTime{ this };	// When gun game spawn damage immunity will expire
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bGunGameImmunity{ this };	// tracks whether this player is currently immune in gun game
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bMadeFinalGunGameProgressiveKill{ this };
	[[= ks::reflect::Net{ .bits = 32, .flags = SPROP_UNSIGNED | SPROP_CHANGES_OFTEN } ]] ks::net::var< int > m_iGunGameProgressiveWeaponIndex{ this };	// index of current gun game weapon
	[[= ks::reflect::Net{} ]] ks::net::var< int > m_iNumGunGameTRKillPoints{ this };	// number of kill points accumulated so far in TR Gun Game mode (resets to 0 when weapon is upgraded)
	[[= ks::reflect::Net{} ]] ks::net::var< int > m_iNumGunGameKillsWithCurrentWeapon{ this };
	[[= ks::reflect::Net{} ]] ks::net::var< int > m_iNumRoundKills{ this };	// number of kills a player has in a single round
	[[= ks::reflect::Net{} ]] ks::net::var< int > m_iNumRoundKillsHeadshots{ this }; // number of kills a player got this round with headshots
	int m_iNumRoundTKs;	// number of teammate kills a player has in a single round
	[[= ks::reflect::Net{} ]] ks::net::var< float > m_fMolotovUseTime{ this };	// Molotov can be used if current time is after this time
	[[= ks::reflect::Net{} ]] ks::net::var< float > m_fMolotovDamageTime{ this };	// Last time when this player was burnt by Molotov damage

	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bHasMovedSinceSpawn{ this };		// Whether player has moved from spawn position

	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bCanMoveDuringFreezePeriod{ this };

	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_isCurrentGunGameLeader{ this };
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_isCurrentGunGameTeamLeader{ this };

	[[= ks::reflect::Net{} ]] ks::net::var< float > m_flGuardianTooFarDistFrac{ this };
	float m_flNextGuardianTooFarHurtTime;

	[[= ks::reflect::Net{} ]] ks::net::var< float > m_flDetectedByEnemySensorTime{ this };

	void GiveHealthAndArmorForGuardianMode( bool bAdditive );
	int GetPlayerGunGameWeaponIndex( void ) { return m_iGunGameProgressiveWeaponIndex; }
	int GetNumGunGameTRKillPoints( void ) { return m_iNumGunGameTRKillPoints; }
	int GetNumRoundKills( void ) { return m_iNumRoundKills; }
	int GetNumRoundKillsHeadshots( void ) { return m_iNumRoundKillsHeadshots; }
	int GetNumGunGameKillsWithCurrentWeapon( void ) { return m_iNumGunGameKillsWithCurrentWeapon; }

	//--------------------------------------------------------------------------------------------------------
	void OnHealthshotUsed( void );
	bool UpdateTeamLeaderPlaySound( int nTeam );
	void UpdateLeader( void );

	void IncrementGunGameProgressiveWeapon( int nNumLevelsToIncrease );

	// [tj] overriding the base suicides to trash CS specific stuff
	void CommitSuicide_Impl( bool bExplode = false, bool bForce = false );
	void CommitSuicide_Impl( const Vector &vecForce, bool bExplode = false, bool bForce = false );

	void WieldingKnifeAndKilledByGun( bool bState ) { m_bWieldingKnifeAndKilledByGun = bState; }
	bool WasWieldingKnifeAndKilledByGun() { return m_bWieldingKnifeAndKilledByGun; }

	void RecordRebuyStructLastRound();

	void HandleEndOfRound();
	bool WasKilledThisRound(){return m_wasKilledThisRound;}
	void SetWasKilledThisRound(bool wasKilled);
	int GetMaxNumRoundsSurvived() {return m_maxNumRoundsSurvived;}
	int GetCurNumRoundsSurvived() {return m_numRoundsSurvived;}

	// [dwenger] adding tracking for weapon used fun fact
	void PlayerUsedFirearm( CBaseCombatWeapon* pBaseWeapon );
	void PlayerEmptiedAmmoForFirearm( CBaseCombatWeapon* pBaseWeapon );
	void PlayerOutOfAmmoForFirearm( CBaseCombatWeapon* pBaseWeapon );
	void PlayerHeldFirearm( CBaseCombatWeapon* pBaseWeapon );
	void AddBurnDamageDelt( int entityIndex);
	int GetNumPlayersDamagedWithFire();

	int GetNumFirearmsHeld() { return std::ssize( m_WeaponTypesHeld ); }
	int GetNumFirearmsUsed() { return std::ssize( m_WeaponTypesUsed ); }
	int GetNumFirearmsRanOutOfAmmo() { return std::ssize( m_WeaponTypesRunningOutOfAmmo ); }
	bool DidPlayerEmptyAmmoForWeapon( CBaseCombatWeapon* pBaseWeapon );
	void SetLastWeaponBeforeAutoSwitchToC4( CBaseCombatWeapon * weapon ){m_lastWeaponBeforeC4AutoSwitch = weapon;}
	CBaseCombatWeapon* GetLastWeaponBeforeAutoSwitchToC4( void ){return m_lastWeaponBeforeC4AutoSwitch;}
	void RestoreWeaponOnC4Abort();

	void PlayerUsedGrenade( int nWeaponID );
	void PlayerUsedKnife( void );

	void ImpactTrace_Impl( trace_t *pTrace, int iDamageType, const char *pCustomImpactName );

	bool HasHeavyArmor() const	{return m_bHasHeavyArmor;}
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bHasHelmet{ this };				// Does the player have helmet armor
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bHasHeavyArmor{ this };				// Does the player have heavy armor?
	bool m_bEscaped;			// Has this terrorist escaped yet?

	// Other variables.
	bool m_bIsVIP;				// Are we the VIP?
	int m_iNumSpawns;			// Number of times player has spawned this round
	int m_iOldTeam;				// Keep what team they were last on so we can allow joining spec and switching back to their real team
	bool m_bTeamChanged;		// Just allow one team change per round
	int m_iShouldHaveCash;

	bool m_bHasSeenJoinGame;	// Since creation, have we seen a joingame command for this player?

	int m_iLastTeam;			// Last team on which this player was a member

	bool m_bJustKilledTeammate;
	bool m_bPunishedForTK;
	int m_iTeamKills;
	float m_flLastAction;
	int m_iNextTimeCheck;		// Next time the player can execute a "timeleft" command

	float m_flNameChangeHistory[NAME_CHANGE_HISTORY_SIZE]; // index 0 = most recent change

	bool CanChangeName( void );	// Checks if the player can change his name
	void ChangeName( const char *pszNewName );

	void SetClanTag( const char *pTag );
	const char *GetClanTag( void ) const;
	void SetClanName( const char *pName );
	const char *GetClanName( void ) const;

	void InitTeammatePreferredColor();
	void SetTeammatePreferredColor( int nColor );
	int GetTeammatePreferredColor( void ) const;

	//RecvPropEHandle( RECVINFO(m_hCarriedHostage) ),

	[[= ks::reflect::Net{ .bits = 1, .flags = SPROP_UNSIGNED } ]] ks::net::var< bool > m_bHasDefuser{ this };			// Does this player have a defuser kit?
	float m_fLastGivenDefuserTime;				// the last time this player received the defuser
	float m_fLastGivenBombTime;					// the last time this player received the bomb
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bHasNightVision{ this };		// Does this player have night vision?
	[[= ks::reflect::Net{ .bits = 1, .flags = SPROP_UNSIGNED } ]] ks::net::var< bool > m_bNightVisionOn{ this };		// Is the NightVision turned on ?

	float m_fNextRadarUpdateTime;
	float m_flLastMoneyUpdateTime;

	// Backup copy of the menu text so the player can change this and the menu knows when to update.
	char	m_MenuStringBuffer[MENU_STRING_BUFFER_SIZE];

	// When the player joins, it cycles their view between trigger_camera entities.
	// This is the current camera, and the time that we'll switch to the next one.
	EHANDLE m_pIntroCamera;
	float m_fIntroCamTime;

	// Set to true each frame while in a bomb zone.
	// Reset after prediction (in PostThink).
	[[= ks::reflect::Net{ .bits = 1, .flags = SPROP_UNSIGNED } ]] ks::net::var< bool > m_bInBombZone{ this };
	[[= ks::reflect::Net{ .bits = 1, .flags = SPROP_UNSIGNED } ]] ks::net::var< bool > m_bInBuyZone{ this };
	// See if we need to prevent player from being able to diffuse bomb.
	[[= ks::reflect::Net{ .bits = 1, .flags = SPROP_UNSIGNED } ]] ks::net::var< bool > m_bInNoDefuseArea{ this };
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bKilledByTaser{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_CHANGES_OFTEN } ]] ks::net::var< int > m_iMoveState{ this };		// Is the player trying to run?  Used for state transitioning after a player lands from a jump etc.

	[[= ks::reflect::Net{} ]] ks::net::string< MAX_MODEL_STRING_SIZE > m_szArmsModel{ this };		// Which arms we're using for the view model.

	// Match Stats data
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_UNSIGNED, .priority = SENDPROP_MATCHSTATS_PRIORITY } ]] ks::net::array< int, MAX_MATCH_STATS_ROUNDS > m_iMatchStats_Kills{ this };				//kills, per round
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_UNSIGNED, .priority = SENDPROP_MATCHSTATS_PRIORITY } ]] ks::net::array< int, MAX_MATCH_STATS_ROUNDS > m_iMatchStats_Damage{ this };				//damage, per round
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_UNSIGNED, .priority = SENDPROP_MATCHSTATS_PRIORITY } ]] ks::net::array< int, MAX_MATCH_STATS_ROUNDS > m_iMatchStats_EquipmentValue{ this };				//Equipment value, per round
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_UNSIGNED, .priority = SENDPROP_MATCHSTATS_PRIORITY } ]] ks::net::array< int, MAX_MATCH_STATS_ROUNDS > m_iMatchStats_MoneySaved{ this };				//Saved money, per round
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_UNSIGNED, .priority = SENDPROP_MATCHSTATS_PRIORITY } ]] ks::net::array< int, MAX_MATCH_STATS_ROUNDS > m_iMatchStats_KillReward{ this };				//Money earned from kills, per round
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_UNSIGNED, .priority = SENDPROP_MATCHSTATS_PRIORITY } ]] ks::net::array< int, MAX_MATCH_STATS_ROUNDS > m_iMatchStats_LiveTime{ this };				//Time spent alive, per round
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_UNSIGNED, .priority = SENDPROP_MATCHSTATS_PRIORITY } ]] ks::net::array< int, MAX_MATCH_STATS_ROUNDS > m_iMatchStats_Deaths{ this };				//Deaths
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_UNSIGNED, .priority = SENDPROP_MATCHSTATS_PRIORITY } ]] ks::net::array< int, MAX_MATCH_STATS_ROUNDS > m_iMatchStats_Assists{ this };				//Assists
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_UNSIGNED, .priority = SENDPROP_MATCHSTATS_PRIORITY } ]] ks::net::array< int, MAX_MATCH_STATS_ROUNDS > m_iMatchStats_HeadShotKills{ this };				// Head shot kills
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_UNSIGNED, .priority = SENDPROP_MATCHSTATS_PRIORITY } ]] ks::net::array< int, MAX_MATCH_STATS_ROUNDS > m_iMatchStats_Objective{ this };				// successful objectives ( bomb plants, defuses, hostage rescues )
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_UNSIGNED, .priority = SENDPROP_MATCHSTATS_PRIORITY } ]] ks::net::array< int, MAX_MATCH_STATS_ROUNDS > m_iMatchStats_CashEarned{ this };				// Cash awards
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_UNSIGNED, .priority = SENDPROP_MATCHSTATS_PRIORITY } ]] ks::net::array< int, MAX_MATCH_STATS_ROUNDS > m_iMatchStats_UtilityDamage{ this };				// Grenade etc damage
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_UNSIGNED, .priority = SENDPROP_MATCHSTATS_PRIORITY } ]] ks::net::array< int, MAX_MATCH_STATS_ROUNDS > m_iMatchStats_EnemiesFlashed{ this };				// Enemies flashed

	bool m_bUseNewAnimstate;
	void SetModel_Impl( const char *szModelName );

	Vector Weapon_ShootPosition_Impl();

	int m_iBombSiteIndex;
	// keep track of when we enter and exit a bombzone
	bool	m_bInBombZoneTrigger;
	bool	m_bWasInBombZoneTrigger;
	bool	m_bWasInHostageRescueZone;
	// keep track of when we enter and exit a buyzone
	bool m_bWasInBuyZone;

	bool IsInBuyZone();
	bool IsInBuyPeriod();
	bool CanBuyDuringImmunity();
	bool CanPlayerBuy( bool display );

	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bInHostageRescueZone{ this };
	[[= ks::reflect::Input{ .name = "OnRescueZoneTouch", .type = FIELD_VOID } ]] void RescueZoneTouch( inputdata_t &inputdata );

	[[= ks::reflect::Net{ .bits = 14, .low = 0, .high = 100.0f, .flags = 0, .table = "DT_CSLocalPlayerExclusive" } ]] ks::net::var< float > m_flStamina{ this };
	[[= ks::reflect::Net{ .bits = 1, .flags = SPROP_UNSIGNED, .table = "DT_CSLocalPlayerExclusive" } ]] ks::net::var< int > m_iDirection{ this };	// The current lateral kicking direction; 1 = right,  0 = left
	[[= ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED, .table = "DT_CSLocalPlayerExclusive" } ]] ks::net::var< int > m_iShotsFired{ this };	// number of shots fired recently (seems inconsistent, based on specific weapons incrementing this value)
	[[= ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED, .table = "DT_CSLocalPlayerExclusive" } ]] ks::net::var< int > m_nNumFastDucks{ this };  // UNUSED.  Kept for backwards demo compatibility.  $$$REI TODO: Investigate safely removing variables
	[[= ks::reflect::Net{ .table = "DT_CSLocalPlayerExclusive" } ]] ks::net::var< bool > m_bDuckOverride{ this }; // force the player to duck regardless of if they're holding crouch

	// Make sure to register changes for armor.
	[[no_unique_address]] ks::net::sent_by_derived< "m_ArmorValue" > m_sentByDerived{ this };

	float m_flFlinchStack; // we add to this stack everytime we take damage that would "tag" us - decays constantly
	[[= ks::reflect::Net{ .bits = 8, .low = 0, .high = 1, .flags = 0, .table = "DT_CSLocalPlayerExclusive" } ]] ks::net::var< float > m_flVelocityModifier{ this };
	void SetFlinchVelocityModifier( float fVelocityModifier );
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_CHANGES_OFTEN } ]] ks::net::var< float > m_flGroundAccelLinearFracLastTime{ this };

	int	m_iHostagesKilled;
	int m_bulletsFiredSinceLastSpawn;

	void SetShieldDrawnState( bool bState );
	void DropShield( void );

	char m_szNewName [MAX_PLAYER_NAME_LENGTH]; // not empty if player requested a namechange
	char m_szClanTag[MAX_CLAN_TAG_LENGTH];
	char m_szClanName[MAX_TEAM_NAME_LENGTH];

	Vector m_vecTotalBulletForce;	//Accumulator for bullet force in a single frame

	// preferred teammate color that user has set for themselves
	int m_iTeammatePreferredColor;

	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_flFlashDuration{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_flFlashMaxAlpha{ this };

	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_flProgressBarStartTime{ this };
	[[= ks::reflect::Net{ .bits = 4, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_iProgressBarDuration{ this };
	[[= ks::reflect::Net{ .bits = 3, /* THROWGRENADE_COUNTER_BITS, defined in cs_player.cpp */ .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_iThrowGrenadeCounter{ this };	// used to trigger grenade throw animations.
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bWaitForNoAttack{ this };	// flag to indicate player cannot attack until the attack button is released
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bIsRespawningForDMBonus{ this }; // flag to indicate player wants to spawn with the deathmatch bonus weapons

	[[= ks::reflect::Net{ .bits = 8, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_flLowerBodyYawTarget{ this };
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bStrafing{ this };

	// Tracks our ragdoll entity.
	[[= ks::reflect::Net{} ]] ks::net::handle< CBaseEntity > m_hRagdoll{ this };	// networked entity handle

	// Bots and hostages auto-duck during jumps
	bool m_duckUntilOnGround;

	Vector m_lastStandingPos; // used by the gamemovement code for finding ladders

	void SurpressLadderChecks( const Vector& pos, const Vector& normal );
	bool CanGrabLadder( const Vector& pos, const Vector& normal );

	void ClearGunGameImmunity( void );
	void ClearGunGameProgressiveWeaponIndex( void ) { m_iGunGameProgressiveWeaponIndex = 0; }
	void ResetTRBombModeWeaponProgressFlag( void ) { m_bShouldProgressGunGameTRBombModeWeapon = false; }
	void ResetTRBombModeKillPoints( void ) { m_iNumGunGameTRKillPoints = 0; }
	void SwitchTeamsAtRoundReset( void ) { m_switchTeamsOnNextRoundReset = true; }
	bool WillSwitchTeamsAtRoundReset( void ) { return m_switchTeamsOnNextRoundReset; }
	void ResetTRBombModeData( void );

	void SetPickedUpWeaponThisRound( bool pickedUp ){m_bPickedUpWeapon = pickedUp;}
	bool GetPickedUpWeaponThisRound( void ){return m_bPickedUpWeapon;}

	bool CanUseGrenade( CSWeaponID );

	bool CSWeaponDrop( CBaseCombatWeapon *pWeapon, bool bDropShield = true, bool bThrow = false );
	bool CSWeaponDrop( CBaseCombatWeapon *pWeapon, Vector targetPos, bool bDropShield = true );

	bool HandleDropWeapon( CBaseCombatWeapon *pWeapon = nullptr, bool bSwapping = false );

	void SetViewModelArms( const char *armsModel );

	void DestroyWeapon( CBaseCombatWeapon *pWeapon );

	void DestroyWeapons( bool bDropC4 = true );

	bool IsPlayerSpawning( void ) { return m_bIsSpawning; }
	void SetPlayerSpawning( bool bIsSpawning ) { m_bIsSpawning = bIsSpawning; }

private:
	CountdownTimer m_ladderSurpressionTimer;
	Vector m_lastLadderNormal;
	Vector m_lastLadderPos;

protected:

public:	// dispatched over EntityKinds
	void CreateRagdollEntity_Impl();
protected:

	bool IsHittingShield( const Vector &vecDirection, trace_t *ptr );

	void PhysObjectSleep();
	void PhysObjectWake();

	bool RunMimicCommand( CUserCmd& cmd );

	bool SelectSpawnSpot( const char *pEntClassName, CBaseEntity* &pSpot );

	void SetModelFromClass( void );
	[[= ks::reflect::Net{ .bits = 4, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_iClass{ this }; // One of the CS_CLASS_ enums.

	void TransferInventory( CCSPlayer* pTargetPlayer );
	bool DropWeaponSlot( int nSlot, bool fromDeath = false );

	void DropWeapons( bool fromDeath, bool killedByEnemy );

public:	// dispatched over EntityKinds
	int SpawnArmorValue_Impl( void ) const { return ArmorValue(); }
protected:

	bool BAttemptToBuyCheckSufficientBalance( int nCostOfPurchaseToCheck, bool bClientPrint = true );
	BuyResult_e AttemptToBuyAmmo( int iAmmoType );
	BuyResult_e AttemptToBuyAmmoSingle( int iAmmoType );
	BuyResult_e AttemptToBuyVest( void );
	BuyResult_e AttemptToBuyAssaultSuit( void );
	BuyResult_e AttemptToBuyHeavyAssaultSuit( void );
	BuyResult_e AttemptToBuyDefuser( void );
	BuyResult_e AttemptToBuyNightVision( void );

	BuyResult_e BuyAmmo( int nSlot, bool bBlinkMoney );
	BuyResult_e BuyGunAmmo( CBaseCombatWeapon *pWeapon, bool bBlinkMoney );

	void InternalAutoBuyAmmo( int slot );

	void PushawayThink();

private:

	CCSPlayerAnimState *m_PlayerAnimState;
	CCSGOPlayerAnimState *m_PlayerAnimStateCSGO;

	// Aiming heuristics code
	float						m_flIdleTime;		//Amount of time we've been motionless
	float						m_flMoveTime;		//Amount of time we've been in motion
	float						m_flLastDamageTime;	//Last time we took damage
	float						m_flTargetFindTime;

	int							m_lastDamageHealth;		// Last damage given to our health
	int							m_lastDamageArmor;		// Last damage given to our armor

	bool						m_bPickedUpWeapon;
	bool						m_bPickedUpDefuser;			// Did player pick up the defuser kit as opposed to buying it?
	bool						m_bDefusedWithPickedUpKit;	// Did player defuse the bomb with a picked-up defuse kit?
	bool						m_bAttemptedDefusal;
	int							m_nPreferredGrenadeDrop;

	float						m_flDefusedBombWithThisTimeRemaining;

	// Last usercmd we shot a bullet on.
	int m_iLastWeaponFireUsercmd;

	// Copyed from EyeAngles() so we can send it to the client.
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_NOSCALE | SPROP_CHANGES_OFTEN,
	                 .enc = ks::reflect::WireEnc::Angle, .index = 0 } ]]
	    [[= ks::reflect::Net{ .bits = -1, .flags = SPROP_NOSCALE | SPROP_CHANGES_OFTEN,
	                 .enc = ks::reflect::WireEnc::Angle, .index = 1 } ]] ks::net::vec_xyz< Vector > m_angEyeAngles{ this };

	bool m_bVCollisionInitted;

	Vector m_storedSpawnPosition;
	QAngle m_storedSpawnAngle;
	bool m_bIsSpawning;

public:
	[[= ks::reflect::Net{ .bits = 8, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_flThirdpersonRecoil{ this };

// AutoBuy functions.
public:
	void			AutoBuy( const char *autobuyString ); // this should take into account what the player can afford and should buy the best equipment for them.

	bool			IsInAutoBuy( void ) { return m_bIsInAutoBuy; }
	bool			IsInReBuy( void ) { return m_bIsInRebuy; }
	int				GetAccountBalance( );

private:
	bool			ShouldExecuteAutoBuyCommand(const AutoBuyInfoStruct *commandInfo, bool boughtPrimary, bool boughtSecondary);
	void			PostAutoBuyCommandProcessing(const AutoBuyInfoStruct *commandInfo, bool &boughtPrimary, bool &boughtSecondary);
	void			ParseAutoBuyString(const char *string, bool &boughtPrimary, bool &boughtSecondary);
	AutoBuyInfoStruct *GetAutoBuyCommandInfo(const char *command);
	void			PrioritizeAutoBuyString(char *autobuyString, const char *priorityString); // reorders the tokens in autobuyString based on the order of tokens in the priorityString.
	BuyResult_e	CombineBuyResults( BuyResult_e prevResult, BuyResult_e newResult );

	bool			m_bIsInAutoBuy;
	bool			m_bAutoReload;

//ReBuy functions

public:
	void			Rebuy( const char *rebuyString );
	bool			AttemptToBuyDMBonusWeapon( void );
private:
	void			AddToRebuy( CSWeaponID weaponId, int nPos );
	void			AddToGrenadeRebuy( CSWeaponID weaponId );

	BuyResult_e	RebuyPrimaryWeapon();
	BuyResult_e	RebuySecondaryWeapon();
	BuyResult_e	RebuyTaser();
	BuyResult_e	RebuyGrenade( CSWeaponID weaponId );
	BuyResult_e	RebuyDefuser();
	BuyResult_e	RebuyNightVision();
	BuyResult_e	RebuyArmor();

	bool			m_bIsInRebuy;
	RebuyStruct		m_rebuyStruct;
	RebuyStruct		m_rebuyStructLastRound;
	bool			m_bUsingDefaultPistol;

	bool			m_bIsBeingGivenItem;

//BuyRandom functions
public:
	void			BuyRandom();

	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bHud_MiniScoreHidden{ this };
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bHud_RadarHidden{ this };

	[[= ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nLastKillerIndex{ this };
	[[= ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nLastConcurrentKilled{ this };
	[[= ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nDeathCamMusic{ this }; // this players deathcam music index

	// This is a combination of the ADDON_ flags in cs_shareddefs.h.
	[[= ks::reflect::Net{ .bits = NUM_ADDON_BITS, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_iAddonBits{ this };

	// Clients don't know about holstered weapons, so we need to tell them the weapon type here
	[[= ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_iPrimaryAddon{ this };
	[[= ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_iSecondaryAddon{ this };

	[[= ks::reflect::Net{ .bits = 16, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_iAccount{ this };	// How much cash this player has.
	int m_iAccountMoneyEarnedForNextRound;	// How much of this player's cash cannot be used during this round (kill rewards, suicide rewards, etc.)
	[[= ks::reflect::Net{ .bits = 16, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_iStartAccount{ this };	// How much cash this player started the round with

	[[= ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_totalHitsOnServer{ this }; // used to compare against client's hit counts to see how 'wrong' the client was.

//Damage record functions
public:

	static void	StartNewBulletGroup();	// global function
	static uint32 GetBulletGroup();		// global function
	static void ResetBulletGroup();		// global function, called at the beginning of every match

	void RecordDamage( CCSPlayer* damageDealer, CCSPlayer* damageTaker, int iDamageDealt, int iActualHealthRemoved );

	void ResetDamageCounters();	//Reset all lists

	void RemoveSelfFromOthersDamageCounters(); // Additional cleanup to damage counters when not in a round respawn mode.

	void OutputDamageTaken( void );
	void OutputDamageGiven( void );

	void SendLastKillerDamageToClient( CCSPlayer *pLastKiller );

	void StockPlayerAmmo( CBaseCombatWeapon *pNewWeapon = nullptr );

	DamageRecordList_t& GetDamageList() {return m_DamageList;}
	int GetNumAttackersFromDamageList( void );
	int GetMostNumHitsDamageRecordFrom( CCSPlayer *pAttacker );

	int m_nTeamDamageGivenForMatch;
	bool m_bTDGaveProtectionWarning;
	bool m_bTDGaveProtectionWarningThisRound;

private:
	//A unified list of recorded damage that includes giver and taker in each entry
	DamageRecordList_t	m_DamageList;

protected:
	float m_flLastTHWarningTime;
	float m_applyDeafnessTime;
	int m_currentDeafnessFilter;

	bool m_isVIP;

// Command rate limiting.
private:

	bool ShouldRunRateLimitedCommand( const CCommand &args );

	// This lets us rate limit the commands the players can execute so they don't overflow things like reliable buffers.
	ks::idict<float>	m_RateLimitLastCommandTimes;

	[[= ks::reflect::Net{ .bits = 4, .flags = SPROP_UNSIGNED | SPROP_CHANGES_OFTEN } ]] ks::net::var< int > m_cycleLatch{ this };	// Every so often, we are going to transmit our cycle to the client to correct divergence caused by PVS changes
	CountdownTimer m_cycleLatchTimer;

public:
	void ResetRoundBasedAchievementVariables();
	void OnRoundEnd(int winningTeam, int reason);
	void OnPreResetRound();

	void DecrementProgressiveWeaponFromSuicide( void );
	int GetNumEnemyDamagers();
	int GetNumEnemiesDamaged();
	int GetTotalActualHealthRemovedFromEnemies();
	CBaseEntity* GetNearestSurfaceBelow(float maxTrace);

	// Returns the % of the enemies this player killed in the round
	int GetPercentageOfEnemyTeamKilled();

	//List of times of recent kills to check for sprees
	std::vector< float >			m_killTimes;

	//List of all players killed this round
	std::vector< CHandle<CCSPlayer> >		m_enemyPlayersKilledThisRound;

	//List of weapons we have used to kill players with this round
	std::vector< int >				m_killWeapons;

	//List of weapons we have used to kill players with this match
	std::vector< int >				m_uniqueKillWeaponsMatch;
	bool						m_bLastKillUsedUniqueWeaponMatch;

	int m_NumEnemiesKilledThisSpawn;
	int m_maxNumEnemiesKillStreak;
	int m_NumEnemiesKilledThisRound;
	int m_NumEnemiesAtRoundStart;
	int m_KillingSpreeStartTime;

	int m_NumChickensKilledThisSpawn;

	bool m_bLastKillUsedUniqueWeapon;

 	int m_iRoundsWon;

	float m_firstKillBlindStartTime; //This is the start time of the blind effect during which we got our most recent kill.
	int m_killsWhileBlind;
	int m_bombCarrierkills;

	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bIsRescuing{ this };	// tracks whether a player is currently rescuing a hostage :: Networked to provide access at OGS RoundData recording time
	//bool m_bIsRescuing;			// tracks whether this player is currently rescuing a hostage
	bool m_bInjuredAHostage;	// tracks whether this player injured a hostage
	int  m_iNumFollowers;		// Number of hostages following this player
	bool m_bSurvivedHeadshotDueToHelmet;
	bool m_knifeKillBombPlacer;
	bool m_attemptedBombPlace;
	int m_knifeKillsWhenOutOfAmmo;
	bool m_triggerPulled;
	int m_triggerPulls;

	bool m_bHasUsedDMBonusRespawn;

	// mainly fun-fact/achievement related values below
	int GetKnifeKillsWhenOutOfAmmo() { return m_knifeKillsWhenOutOfAmmo; }
	void IncrKnifeKillsWhenOutOfAmmo() { m_knifeKillsWhenOutOfAmmo++; }
	bool HasAttemptedBombPlace(){ return m_attemptedBombPlace; }
	void SetAttemptedBombPlace(){ m_attemptedBombPlace = true; }
	int GetNumBombCarrierKills( void ) { return m_bombCarrierkills; }
	void IncrementNumFollowers() { m_iNumFollowers++; }
	void DecrementNumFollowers() { m_iNumFollowers--; if (m_iNumFollowers < 0) m_iNumFollowers = 0; }
	int GetNumFollowers() { return m_iNumFollowers; }
	void SetIsRescuing(bool in_bRescuing) { m_bIsRescuing = in_bRescuing; }
	bool IsRescuing() { return m_bIsRescuing; }
	void SetInjuredAHostage(bool in_bInjured) { m_bInjuredAHostage = in_bInjured; }
	bool InjuredAHostage() { return m_bInjuredAHostage; }
	bool PlacedBombThisRound() { return (GetBombPlacedTime() >= 0.0f); }
	float GetBombPickuptime() { return m_bombPickupTime; }
	float GetBombPlacedTime() {return m_bombPlacedTime; }
	float GetBombDroppedTime() {return m_bombDroppedTime; }
	void SetBombPickupTime(float time) { m_bombPickupTime = time; }
	void SetBombPlacedTime( float time) { m_bombPlacedTime = time; }
	void SetBombDroppedTime( float time) { m_bombDroppedTime = time; }
	void SetKnifeLevelKilledBombPlacer( void ) { m_knifeKillBombPlacer = true; }
	bool GetKnifeLevelKilledBombPlacer() {return m_knifeKillBombPlacer; }
	CCSPlayer* GetLastFlashbangAttacker() { return m_lastFlashBangAttacker; }
	void SetLastFlashbangAttacker(CCSPlayer* attacker) { m_lastFlashBangAttacker = attacker; }
	float GetKilledTime( void ) { return m_killedTime; }
	void SetKilledTime( float time );
	static const CCSWeaponInfo* GetWeaponInfoFromDamageInfo( const CTakeDamageInfo &info );
	static void ProcessPlayerDeathAchievements( CCSPlayer *pAttacker, CCSPlayer *pVictim, const CTakeDamageInfo &info );
	float GetLongestSurvivalTime( void ) { return m_longestLife; }

	void						OnCanceledDefuse();
	void						OnStartedDefuse();
	GooseChaseAchievementStep	m_gooseChaseStep;
	DefuseDefenseAchivementStep	m_defuseDefenseStep;
	CHandle<CCSPlayer>			m_pGooseChaseDistractingPlayer;

	int							m_lastRoundResult; //save the reason for the last round ending.

	bool						m_bMadeFootstepNoise;

	float						m_bombPickupTime;
	float						m_bombPlacedTime;
	float						m_bombDroppedTime;
	float						m_killedTime;
	float						m_spawnedTime;
	float						m_longestLife;

	bool						m_bMadePurchseThisRound;

	int							m_roundsWonWithoutPurchase;

	bool						m_bKilledDefuser;
	bool						m_bKilledRescuer;
	int							m_maxGrenadeKills;

	int							m_grenadeDamageTakenThisRound;
	int							m_firstShotKills;
	bool						m_hasReloaded;

	void						SetHasReloaded(){m_hasReloaded = true;}
	bool						HasReloaded(){return m_hasReloaded;}
	void						IncrementFirstShotKills(int amount){m_firstShotKills += amount;}
	void						ResetFirstShotKills(){m_firstShotKills = 0;}
	int							GetFirstShotKills(){return m_firstShotKills;}

	bool						GetKilledDefuser() { return m_bKilledDefuser; }
	bool						GetKilledRescuer() { return m_bKilledRescuer; }
	int							GetMaxGrenadeKills() { return m_maxGrenadeKills; }

	void						CheckMaxGrenadeKills(int grenadeKills);

	CHandle<CCSPlayer>			m_lastFlashBangAttacker;

	void	SetPlayerDominated( CCSPlayer *pPlayer, bool bDominated );
	void	SetPlayerDominatingMe( CCSPlayer *pPlayer, bool bDominated );
	bool	IsPlayerDominated( int iPlayerIndex );
	bool	IsPlayerDominatingMe( int iPlayerIndex );

	bool	m_wasNotKilledNaturally; //Set if the player is dead from a kill command or late login

	bool	WasNotKilledNaturally() { return m_wasNotKilledNaturally; }

	void	SetNumMVPs( int iNumMVP );
	void	IncrementNumMVPs( CSMvpReason_t mvpReason );
	int		GetNumMVPs();

	void	SetEnemyKillTrackInfo( int iEnemyKills, int iEnemyKillHeadshots, int iEnemy3Ks, int iEnemy4Ks, int iEnemy5Ks, int iEnemyKillsAgg ) { m_iEnemyKills = iEnemyKills; m_iEnemyKillHeadshots = iEnemyKillHeadshots; m_iEnemy3Ks = iEnemy3Ks; m_iEnemy4Ks = iEnemy4Ks; m_iEnemy5Ks = iEnemy5Ks; m_iEnemyKillsAgg = iEnemyKillsAgg; }
	void	GetEnemyKillTrackInfo( int &iEnemyKills, int &iEnemyKillHeadshots, int &iEnemy3Ks, int &iEnemy4Ks, int &iEnemy5Ks, int &iEnemyKillsAgg ) { iEnemyKills = m_iEnemyKills; iEnemyKillHeadshots = m_iEnemyKillHeadshots; iEnemy3Ks = m_iEnemy3Ks; iEnemy4Ks = m_iEnemy4Ks; iEnemy5Ks = m_iEnemy5Ks; iEnemyKillsAgg = m_iEnemyKillsAgg; }

	void	SetEnemyFirstKills( int numFirstKills, int numClutchKills ) { m_numFirstKills = numFirstKills; m_numClutchKills = numClutchKills; }
	void	GetEnemyFirstKills( int &numFirstKills, int &numClutchKills ) { numFirstKills = m_numFirstKills; numClutchKills = m_numClutchKills; }
	void	SetEnemyWeaponKills( int numPistolKills, int numSniperKills ) { m_numPistolKills = numPistolKills; m_numSniperKills = numSniperKills; }
	void	GetEnemyWeaponKills( int &numPistolKills, int &numSniperKills ) { numPistolKills = m_numPistolKills; numSniperKills = m_numSniperKills; }

	void    ClearRoundContributionScore( void ) { m_iRoundContributionScore = 0; }
	void    AddRoundContributionScore( int iPoints );
	int		GetRoundContributionScore( void ) { return m_iRoundContributionScore; }

	void	ClearRoundProximityScore( void ){ m_iRoundProximityScore  = 0; }
	void	AddRoundProximityScore( int iPoints );
	int		GetRoundProximityScore( void ) { return m_iRoundProximityScore ; }

	void	ClearScore( void );
	void	AddScore( int iPoints );

	int		GetScore() const { return m_iContributionScore; }

	int	GetContributionScore( void ) { return m_iContributionScore; }
	void ClearContributionScore( void ){ m_iContributionScore = 0; pl.score = 0; }
	void AddContributionScore( int iPoints );

	uint32 GetHumanPlayerAccountID() const { return m_uiAccountId; }
	void SetHumanPlayerAccountID( uint32 uiAccountId );

	void    RemoveNemesisRelationships();
	void	SetDeathFlags( int iDeathFlags ) { m_iDeathFlags = iDeathFlags; }
	int		GetDeathFlags() { return m_iDeathFlags; }
	int		GetNumBotsControlled( void ) { return m_botsControlled; }
	int		GetNumFootsteps( void ) { return m_iFootsteps; }
	int		GetMediumHealthKills( void ) { return m_iMediumHealthKills; }
	int		GetTotalCashSpent( void ) { return m_iTotalCashSpent; }
	int		GetCashSpentThisRound( void ) { return m_iCashSpentThisRound; }

	int		GetEndMatchNextMapVote( void ) { return m_nEndMatchNextMapVote; }

	void	ClearTRModeHEGrenade( void ) { m_bGunGameTRModeHasHEGrenade = false; }
	void	ClearTRModeFlashbang( void ) { m_bGunGameTRModeHasFlashbang = false; }
	void	ClearTRModeMolotov( void ) { m_bGunGameTRModeHasMolotov = false; }
	void	ClearTRModeIncendiary( void ) { m_bGunGameTRModeHasIncendiary = false; }

private:
	[[= ks::reflect::Net{ .table = "DT_CSLocalPlayerExclusive" } ]] ks::net::array< bool, MAX_PLAYERS+1 > m_bPlayerDominated{ this };		// array of state per other player whether player is dominating other players
	[[= ks::reflect::Net{ .table = "DT_CSLocalPlayerExclusive" } ]] ks::net::array< bool, MAX_PLAYERS+1 > m_bPlayerDominatingMe{ this };	// array of state per other player whether other players are dominating this player

	[[= ks::reflect::Net{ .bits = 4, .flags = SPROP_UNSIGNED, .table = "DT_CSLocalPlayerExclusive" } ]] ks::net::array< int, MAX_WEAPONS > m_iWeaponPurchasesThisRound{ this };	// number of times weapons purchased this round; used to limit repurchases

	ks::net::var< bool > m_bIsTaunting{ this };
	ks::net::var< bool > m_bIsThirdPersonTaunt{ this };
	ks::net::var< bool > m_bIsHoldingTaunt{ this };
	ks::net::var< float > m_flTauntYaw{ this };

	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bIsLookingAtWeapon{ this };
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bIsHoldingLookAtWeapon{ this };

	float m_flTauntEndTime;
	float m_flLookWeaponEndTime;
	bool m_bMustNotMoveDuringTaunt;

	// [menglish] number of rounds this player has caused to be won for their team
	int m_iMVPs;
	uint32 m_uiAccountId;

	// Competitive scorecard tracking information
	int m_iEnemyKills;
	int m_iEnemyKillHeadshots;
	int m_iEnemy3Ks;
	int m_iEnemy4Ks;
	int m_iEnemy5Ks;
	int m_iEnemyKillsAgg;
	int m_numFirstKills;
	int m_numClutchKills;
	int m_numPistolKills;
	int m_numSniperKills;

	// [pfreese] new contribution score system
	int m_iScore;
	int m_iRoundProximityScore;
	int m_iRoundContributionScore;
	int m_iContributionScore;

	// [dwenger] adding tracking for fun fact
	bool m_bWieldingKnifeAndKilledByGun;
	int m_botsControlled;
	int m_iFootsteps;
	int m_iMediumHealthKills;

	// tracking Money spent to calculate Cash Per Kill
	int m_iTotalCashSpent;
	// tracking just the cash spent in this round
	int m_iCashSpentThisRound;

	// this players vote for the next map in the mapgroup at the end of the match
	int m_nEndMatchNextMapVote;

	// [dkorus] achievement tracking
	bool m_wasKilledThisRound;
	int	 m_numRoundsSurvived;
	int  m_maxNumRoundsSurvived;

	// [dwenger] adding tracking for which weapons this player has used in a round
	std::vector< CSWeaponID > m_WeaponTypesUsed;
	std::vector< CSWeaponID > m_WeaponTypesHeld;
	std::vector< CSWeaponID > m_WeaponTypesRunningOutOfAmmo;
	std::vector< int >		   m_BurnDamageDeltVec;

	CBaseCombatWeapon* m_lastWeaponBeforeC4AutoSwitch;

	int m_iDeathFlags; // Flags holding revenge and domination info about a death

	// Track last damage type
	int	m_LastDamageType;

	// Used to track whether or not a player in TR gun game mode has earned grenades
	bool m_bGunGameTRModeHasHEGrenade;
	bool m_bGunGameTRModeHasFlashbang;
	bool m_bGunGameTRModeHasMolotov;
	bool m_bGunGameTRModeHasIncendiary;

public:
	bool IsAbleToInstantRespawn( void );
	bool IsAssassinationTarget( void ) const;
	char const * IsAbleToApplySpray( trace_t *ptr, Vector *pvecForward, Vector *pvecRight );

	uint32 GetActiveQuestID( void ) const;
	QuestProgress::Reason GetQuestProgressReason( void ) const;

private:
	ks::net::var< bool > m_bIsAssassinationTarget{ this };	// This player is an assassination target for an active mission

public:

	bool CanControlBot( CCSBot *pBot ,bool bSkipTeamCheck = false );
	bool TakeControlOfBot( CCSBot *pBot, bool bSkipTeamCheck = false );
	void ReleaseControlOfBot( void );
	CCSBot* FindNearestControllableBot( bool bMustBeValidObserverTarget );
	bool IsControllingBot( void )							const { return m_bIsControllingBot; }

	bool HasControlledBot( void )						const { return m_hControlledBot.Get() != nullptr; }
	CCSPlayer* GetControlledBot( void )				const { return static_cast<CCSPlayer*>(m_hControlledBot.Get()); }
	void SetControlledBot( CCSPlayer* pOther )	      { m_hControlledBot = pOther; }

	bool HasControlledByPlayer( void )					const { return m_hControlledByPlayer.Get() != nullptr; }
	CCSPlayer* GetControlledByPlayer( void )				const { return static_cast<CCSPlayer*>(m_hControlledByPlayer.Get()); }
	void SetControlledByPlayer( CCSPlayer* pOther )	      { m_hControlledByPlayer = pOther; }

	bool HasBeenControlledThisRound( void ) { return m_bHasBeenControlledByPlayerThisRound; }
	bool HasControlledBotThisRound( void ) {return m_bHasControlledBotThisRound;}

private:
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bIsControllingBot{ this };	// Are we controlling a bot?
	// Note that this can be true even if GetControlledPlayer() returns NULL,
	// IFF we started controlling a bot and then the bot was deleted for some reason.

	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bCanControlObservedBot{ this };	// set to true if we can take control of the bot we are observing, for client UI feedback.

	[[= ks::reflect::Net{} ]] ks::net::var< int > m_iControlledBotEntIndex{ this };	// Are we controlling a bot?

	CHandle<CCSPlayer> m_hControlledBot;		// The is the OTHER player that THIS player is controlling
	CHandle<CCSPlayer> m_hControlledByPlayer;	// This is the OTHER player that is controlling THIS player
	bool m_bHasBeenControlledByPlayerThisRound;
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bHasControlledBotThisRound{ this };

	// Various values from this character before they took control or were controlled
	struct PreControlData
	{
		int m_iClass;		// CS class (such as CS_CLASS_PHOENIX_CONNNECTION or CS_CLASS_SEAL_TEAM_6)
		int m_iAccount;		// money
		int m_iAccountMoneyEarnedForNextRound; // money earned this round
		int m_iFrags;		// kills / score
		int m_iAssists;
		int m_iDeaths;
	};

	void SavePreControlData();

	PreControlData	m_PreControlData;

public:
	PreControlData	GetBotPreControlData( void ) { return m_PreControlData; }

	void		UpdateInventory( bool bInit );

	// Inventory access
	CCSPlayerInventory	*Inventory( void ) { return &m_Inventory; }
	const CCSPlayerInventory	*Inventory( void ) const { return &m_Inventory; }
	CEconItemView *GetEquippedItemInLoadoutSlot( int iLoadoutSlot ) { return Inventory()->GetInventoryItemByItemID( m_EquippedLoadoutItemIndices[iLoadoutSlot] ); }
	CEconItemView *GetEquippedItemInLoadoutSlotOrBaseItem( int iLoadoutSlot );

	uint32 RecalculateCurrentEquipmentValue( void );
	void UpdateFreezetimeEndEquipmentValue( void );

	//void UpdateAppearanceIndex( void );

private:
	CCSPlayerInventory	m_Inventory;
	// Items that have been equipped on this player instance (the inventory loadout may have changed)
	itemid_t				m_EquippedLoadoutItemIndices[LOADOUT_POSITION_COUNT];

	//uint16 m_unAppearanceIndex;
	[[= ks::reflect::Net{ .bits = 16, .flags = SPROP_UNSIGNED } ]] ks::net::var< uint16 > m_unCurrentEquipmentValue{ this };
	[[= ks::reflect::Net{ .bits = 16, .flags = SPROP_UNSIGNED } ]] ks::net::var< uint16 > m_unRoundStartEquipmentValue{ this };
	[[= ks::reflect::Net{ .bits = 16, .flags = SPROP_UNSIGNED } ]] ks::net::var< uint16 > m_unFreezetimeEndEquipmentValue{ this };

private:
	// override for weapon driving animations
	bool UpdateLayerWeaponDispatch( CAnimationLayer *pLayer, int iSequence );
public:
	float	GetLayerSequenceCycleRate_Impl( CAnimationLayer *pLayer, int iSequence );

	bool GetBulletHitLocalBoneOffset( const trace_t &tr, int &boneIndexOut, Vector &vecPositionOut, QAngle &angAngleOut );

	// Quest state
private:
	// Can we make progress in our current quest?  If not, why not?
	[[= ks::reflect::Net{ .bits = QuestProgress::QuestReasonBits, .flags = SPROP_UNSIGNED, .table = "DT_CSLocalPlayerExclusive" } ]] ks::net::var< QuestProgress::Reason > m_nQuestProgressReason{ this };
};

struct animstate_pose_param_cache_t
{
	bool		m_bInitialized;
	int			m_nIndex;
	const char* m_szName;

	animstate_pose_param_cache_t();

	int		GetIndex( void );
	float	GetValue( CCSPlayer* pPlayer );
	void	SetValue( CCSPlayer* pPlayer, float flValue );
	bool	Init( CCSPlayer* pPlayer, const char* szPoseParamName );
};

class CCSGOPlayerAnimState
{

public:

	DECLARE_CLASS_NOBASE( CCSGOPlayerAnimState );
	CCSGOPlayerAnimState( CCSPlayer *pPlayer );

	void					Reset( void );
	void					Release( void ) { delete this; }
	void					Update( float eyeYaw, float eyePitch, bool bForce = false );

	float					GetPrimaryCycle( void ) { return m_flPrimaryCycle; }

	void					SetUpVelocity( void );
	void					SetUpAimMatrix( void );
	void					SetUpWeaponAction( void );
	void					SetUpMovement( void );
	void					SetUpAliveloop( void );
	void					SetUpWholeBodyAction( void );
	void					SetUpFlashedReaction( void );
	void					SetUpFlinch( void );
	void					SetUpLean( void );

	void					UpdateAnimLayer( animstate_layer_t nLayerIndex, int nSequence, float flPlaybackRate, float flWeight, float flCycle = 0 );
	void					IncrementLayerCycleWeightRateGeneric( animstate_layer_t nLayerIndex );
	void					IncrementLayerCycle( animstate_layer_t nLayerIndex, bool bAllowLoop = false );
	void					IncrementLayerWeight( animstate_layer_t nLayerIndex );
	void					SetLayerRate( animstate_layer_t nLayerIndex, float flRate );
	void					SetLayerCycle( animstate_layer_t nLayerIndex, float flCycle );
	void					SetLayerWeight( animstate_layer_t nLayerIndex, float flWeight );
	void					SetLayerWeightRate( animstate_layer_t nLayerIndex, float flPrevious );
	void					SetLayerSequence( animstate_layer_t nLayerIndex, int nSequence );
	float					GetLayerWeight( animstate_layer_t nLayerIndex );
	float					GetLayerIdealWeightFromSeqCycle( animstate_layer_t nLayerIndex );
	float					GetLayerRate( animstate_layer_t nLayerIndex );
	float					GetLayerCycle( animstate_layer_t nLayerIndex );
	int						GetLayerSequence( animstate_layer_t nLayerIndex );
	Activity				GetLayerActivity( animstate_layer_t nLayerIndex );
	bool					IsLayerSequenceCompleted( animstate_layer_t nLayerIndex );
	bool					LayerSequenceHasActMod( animstate_layer_t nLayerIndex, const char* szActMod );

	void					WriteAnimstateDebugBuffer( char *pDest );

	void					ApplyLayerOrderPreset( animlayerpreset nNewPreset, bool bForce = false );
	void					UpdateLayerOrderPreset( animstate_layer_t nLayerIndex, int nSequence );
	animlayerpreset			m_pLayerOrderPreset;

	bool					m_bFirstRunSinceInit;

	void					ModifyEyePosition( Vector& vecInputEyePos );

	void					AddActivityModifier( const char *szName );
	void					UpdateActivityModifiers( void );
	int						SelectSequenceFromActMods( Activity iAct );
	void					DoAnimationEvent( PlayerAnimEvent_t event, int nData = 0 );
	void					SelectDeathPose( const CTakeDamageInfo &info, int hitgroup, Activity& activity, float& yaw );

	float					m_flFlashedAmountEaseOutStart;
	float					m_flFlashedAmountEaseOutEnd;

private:

	aimmatrix_transition_t	m_tStandWalkAim;
	aimmatrix_transition_t	m_tStandRunAim;
	aimmatrix_transition_t	m_tCrouchWalkAim;

	bool					LayerToIndex( const CAnimationLayer* pLayer, int &nIndex );

	float					LerpCrouchWalkRun( float flCrouchVal, float flWalkVal, float flRunVal );

	bool					CacheSequences( void );
	const char*				GetWeaponPrefix( void );
	int						m_cachedModelIndex;

	CCSPlayer*				m_pPlayer;
	CWeaponCSBase*			m_pWeapon;
	CWeaponCSBase*			m_pWeaponLast;

	float					m_flLastUpdateTime;
	int						m_nLastUpdateFrame;
	float					m_flLastUpdateIncrement;

	float					m_flEyeYaw;
	float					m_flEyePitch;
	float					m_flFootYaw;
	float					m_flFootYawLast;
	float					m_flMoveYaw;
	float					m_flMoveYawIdeal;
	float					m_flMoveYawCurrentToIdeal;
	float					m_flTimeToAlignLowerBody;

	float					m_flPrimaryCycle;
	float					m_flMoveWeight;
	float					m_flMoveWeightSmoothed;
	float					m_flAnimDuckAmount;
	float					m_flDuckAdditional;
	float					m_flRecrouchWeight;

	Vector					m_vecPositionCurrent;
	Vector					m_vecPositionLast;

	Vector					m_vecVelocity;
	Vector					m_vecVelocityNormalized;
	Vector					m_vecVelocityNormalizedNonZero;
	float					m_flVelocityLengthXY;
	float					m_flVelocityLengthZ;

	float					m_flSpeedAsPortionOfRunTopSpeed;
	float					m_flSpeedAsPortionOfWalkTopSpeed;
	float					m_flSpeedAsPortionOfCrouchTopSpeed;

	float					m_flDurationMoving;
	float					m_flDurationStill;

	bool					m_bOnGround;
	bool					m_bJumping;
	float					m_flLowerBodyRealignTimer;
	bool					m_bLanding;
	float					m_flJumpToFall;
	float					m_flDurationInAir;
	float					m_flLeftGroundHeight;
	float					m_flLandAnimMultiplier;

	float					m_flWalkToRunTransition;

	bool					m_bLandedOnGroundThisFrame;
	bool					m_bLeftTheGroundThisFrame;
	float					m_flInAirSmoothValue;

	bool					m_bOnLadder;
	float					m_flLadderWeight;
	float					m_flLadderSpeed;

	bool					m_bWalkToRunTransitionState;

	bool					m_bDefuseStarted;
	bool					m_bPlantAnimStarted;
	bool					m_bTwitchAnimStarted;
	bool					m_bAdjustStarted;

	std::vector< ActivityModifierSym_t >	m_ActivityModifiers;

	float					m_flNextTwitchTime;

	float					m_flTimeOfLastKnownInjury;

	float					m_flLastVelocityTestTime;
	Vector					m_vecVelocityLast;
	Vector					m_vecTargetAcceleration;
	Vector					m_vecAcceleration;
	float					m_flAccelerationWeight;

	float					m_flAimMatrixTransition;
	float					m_flAimMatrixTransitionDelay;

	bool					m_bFlashed;

	float					m_flStrafeChangeWeight;
	float					m_flStrafeChangeTargetWeight;
	float					m_flStrafeChangeCycle;
	int						m_nStrafeSequence;
	bool					m_bStrafeChanging;
	float					m_flDurationStrafing;

	float					m_flFootLerp;

	bool					m_bFeetCrossed;

	bool					m_bPlayerIsAccelerating;

	animstate_pose_param_cache_t m_tPoseParamMappings[ PLAYER_POSE_PARAM_COUNT ];

	bool					m_bDeployRateLimiting;

	float					m_flDurationMoveWeightIsTooHigh;
	float					m_flStaticApproachSpeed;

	int						m_nPreviousMoveState;
	float					m_flStutterStep;

	float					m_flActionWeightBiasRemainder;

	float					m_flAimYawMin;
	float					m_flAimYawMax;
	float					m_flAimPitchMin;
	float					m_flAimPitchMax;

	//float					m_flMoveWalkWeight;
	//float					m_flMoveCrouchWalkWeight;
	//float					m_flMoveRunWeight;

	int						m_nAnimstateModelVersion;
};

//
// Configuration for using high priority entities by CS players
//
class CConfigurationForHighPriorityUseEntity_t
{
public:
	enum EPriority_t
	{	// Priority of use entities, higher number is higher priority for use
		k_EPriority_Default,
		k_EPriority_Hostage,
		k_EPriority_Bomb
	};
	enum EPlayerUseType_t
	{
		k_EPlayerUseType_Start,		// Player wants to initiate the use
		k_EPlayerUseType_Progress	// Player wants to make progress using the entity
	};
	enum EDistanceCheckType_t
	{
		k_EDistanceCheckType_3D,
		k_EDistanceCheckType_2D
	};

	CBaseEntity *m_pEntity;
	EPriority_t m_ePriority;
	EDistanceCheckType_t m_eDistanceCheckType;
	Vector m_pos;
	float m_flMaxUseDistance;
	float m_flLosCheckDistance;
	float m_flDotCheckAngle;
	float m_flDotCheckAngleMax;

public:
	// Check if this high priority use entity is better for use than the other one
	bool IsBetterForUseThan( CConfigurationForHighPriorityUseEntity_t const &other ) const;

	// Check if this entity can be used by the given player according to its use rules
	bool UseByPlayerNow( CCSPlayer *pPlayer, EPlayerUseType_t ePlayerUseType );
};

// ==========================================================================================
// temp entities (former :tempent)
// ==========================================================================================




//-----------------------------------------------------------------------------
// Purpose:  The temp entity system (te); its member functions are defined in te.cpp
//-----------------------------------------------------------------------------
class CTempEntsSystem : public IPredictionSystem
{
public:
	bool SuppressTE( IRecipientFilter& filter );
	void ArmorRicochet( IRecipientFilter& filer, float delay,
		const Vector* pos, const Vector* dir );
	void BeamEntPoint( IRecipientFilter& filer, float delay,
		int	nStartEntity, const Vector *start, int nEndEntity, const Vector* end,
		int modelindex, int haloindex, int startframe, int framerate,
		float life, float width, float endWidth, int fadeLength, float amplitude,
		int r, int g, int b, int a, int speed );
	void BeamEnts( IRecipientFilter& filer, float delay,
		int	start, int end, int modelindex, int haloindex, int startframe, int framerate,
		float life, float width, float endWidth, int fadeLength, float amplitude,
		int r, int g, int b, int a, int speed );
	void BeamFollow( IRecipientFilter& filter, float delay,
		int iEntIndex, int modelIndex, int haloIndex, float life, float width, float endWidth,
		float fadeLength, float r, float g, float b, float a );
	void BeamPoints( IRecipientFilter& filer, float delay,
		const Vector* start, const Vector* end, int modelindex, int haloindex, int startframe, int framerate,
		float life, float width, float endWidth, int fadeLength, float amplitude,
		int r, int g, int b, int a, int speed );
	void BeamLaser( IRecipientFilter& filer, float delay,
		int	start, int end, int modelindex, int haloindex, int startframe, int framerate,
		float life, float width, float endWidth, int fadeLength, float amplitude, int r, int g, int b, int a, int speed );
	void BeamRing( IRecipientFilter& filer, float delay,
		int	start, int end, int modelindex, int haloindex, int startframe, int framerate,
		float life, float width, int spread, float amplitude, int r, int g, int b, int a, int speed, int flags = 0 );
	void BeamRingPoint( IRecipientFilter& filer, float delay,
		const Vector& center, float start_radius, float end_radius, int modelindex, int haloindex, int startframe, int framerate,
		float life, float width, int spread, float amplitude, int r, int g, int b, int a, int speed, int flags = 0 );
	void BeamSpline( IRecipientFilter& filer, float delay,
		int points, Vector* rgPoints );
	void BloodStream( IRecipientFilter& filer, float delay,
		const Vector* org, const Vector* dir, int r, int g, int b, int a, int amount );
	void BloodSprite( IRecipientFilter& filer, float delay,
		const Vector* org, const Vector *dir, int r, int g, int b, int a, int size );
	void BreakModel( IRecipientFilter& filer, float delay,
		const Vector& pos, const QAngle &angle, const Vector& size, const Vector& vel,
		int modelindex, int randomization, int count, float time, int flags );
	void BSPDecal( IRecipientFilter& filer, float delay,
		const Vector* pos, int entity, int index );
	void ProjectDecal( IRecipientFilter& filter, float delay,
		const Vector* pos, const QAngle *angles, float distance, int index );
	void Bubbles( IRecipientFilter& filer, float delay,
		const Vector* mins, const Vector* maxs, float height, int modelindex, int count, float speed );
	void BubbleTrail( IRecipientFilter& filer, float delay,
		const Vector* mins, const Vector* maxs, float height, int modelindex, int count, float speed );
	void Decal( IRecipientFilter& filer, float delay,
		const Vector* pos, const Vector* start, int entity, int hitbox, int index );
	void DynamicLight( IRecipientFilter& filer, float delay,
		const Vector* org, int r, int g, int b, int exponent, float radius, float time, float decay );
	void Explosion( IRecipientFilter& filer, float delay,
		const Vector& pos, int modelindex, float scale, int framerate, int flags, int radius, int magnitude, const Vector* normal = nullptr, unsigned char materialType = 'C' );
	void ShatterSurface( IRecipientFilter& filer, float delay,
		const Vector* pos, const QAngle* angle, const Vector* vForce, const Vector* vForcePos,
		float width, float height, float shardsize, ShatterSurface_t surfacetype,
		int front_r, int front_g, int front_b, int back_r, int back_g, int back_b );
	void GlowSprite( IRecipientFilter& filer, float delay,
		const Vector* pos, int modelindex, float life, float size, int brightness );
	void FootprintDecal( IRecipientFilter& filer, float delay, const Vector *origin, const Vector* right,
		int entity, int index, unsigned char materialType );
	void Fizz( IRecipientFilter& filer, float delay,
		const CBaseEntity *ed, int modelindex, int density, int current );
	void KillPlayerAttachments( IRecipientFilter& filer, float delay,
		int player );
	void LargeFunnel( IRecipientFilter& filer, float delay,
		const Vector* pos, int modelindex, int reversed );
	void MetalSparks( IRecipientFilter& filer, float delay,
		const Vector* pos, const Vector* dir );
	void EnergySplash( IRecipientFilter& filer, float delay,
		const Vector* pos, const Vector* dir, bool bExplosive );
	void PlayerDecal( IRecipientFilter& filer, float delay,
		const Vector* pos, const Vector* start, const Vector* right, int player, int entity, int hitbox );
	void ShowLine( IRecipientFilter& filer, float delay,
		const Vector* start, const Vector* end );
	void Smoke( IRecipientFilter& filer, float delay,
		const Vector* pos, int modelindex, float scale, int framerate );
	void Sparks( IRecipientFilter& filer, float delay,
		const Vector* pos, int nMagnitude, int nTrailLength, const Vector *pDir );
	void Sprite( IRecipientFilter& filer, float delay,
		const Vector* pos, int modelindex, float size, int brightness );
	void SpriteSpray( IRecipientFilter& filer, float delay,
		const Vector* pos, const Vector* dir, int modelindex, int speed, float noise, int count );
	void WorldDecal( IRecipientFilter& filer, float delay,
		const Vector* pos, int index );
	void MuzzleFlash( IRecipientFilter& filer, float delay,
		const Vector &start, const QAngle &angles, float scale, int type );
	void Dust( IRecipientFilter& filer, float delay,
				 const Vector &pos, const Vector &dir, float size, float speed );
	void GaussExplosion( IRecipientFilter& filer, float delay,
				const Vector &pos, const Vector &dir, int type );
	void PhysicsProp( IRecipientFilter& filter, float delay, int modelindex, int skin,
		const Vector& pos, const QAngle &angles, const Vector& vel, int flags, int effects, color24 renderColor );

	// For playback from external tools
	void TriggerTempEntity( KeyValues *pKeyValues );

	void ClientProjectile( IRecipientFilter& filter, float delay,
		const Vector* vecOrigin, const Vector* vecVelocity, int modelindex, int lifetime, CBaseEntity *pOwner );
};

extern CTempEntsSystem *te;

// ==========================================================================================
// bots (former :cstrike15.bot.bot)
// ==========================================================================================

//--------------------------------------------------------------------------------------------------------------

/**
 * An ActiveGrenade is a representation of a grenade in the world
 * NOTE: Currently only used for smoke grenade line-of-sight testing
 * @todo Use system allow bots to avoid HE and Flashbangs
 */
class ActiveGrenade
{
public:
	ActiveGrenade( CBaseGrenade *grenadeEntity );

	void OnEntityGone( void );								///< called when the grenade in the world goes away
	void Update( void );									///< called every frame
	bool IsValid( void ) const	;							///< return true if this grenade is valid

	bool IsEntity( CBaseGrenade *grenade ) const		{ return (grenade == m_entity) ? true : false; }
	CBaseGrenade *GetEntity( void ) const				{ return m_entity; }

	const Vector &GetDetonationPosition( void ) const	{ return m_detonationPosition; }
	const Vector &GetPosition( void ) const;
	bool IsSmoke( void ) const							{ return m_isSmoke; }
	bool IsFlashbang( void ) const						{ return m_isFlashbang; }
	bool IsMolotov( void ) const						{ return m_isMolotov; }
	bool IsDecoy( void ) const							{ return m_isDecoy; }
	bool IsSensor( void ) const							{ return m_isSensor; }
	CBaseGrenade *GetGrenade( void ) { return m_entity; }
	float GetRadius( void ) const { return m_radius; }
	void SetRadius( float radius ) { m_radius = radius; }

private:
	CBaseGrenade *m_entity;									///< the entity
	Vector m_detonationPosition;							///< the location where the grenade detonated (smoke)
	float m_dieTimestamp;									///< time this should go away after m_entity is NULL
	bool m_isSmoke;											///< true if this is a smoke grenade
	bool m_isFlashbang;										///< true if this is a flashbang grenade
	bool m_isMolotov;										///< true if this is a molotov grenade
	bool m_isDecoy;											///< true if this is a decoy grenade
	bool m_isSensor;										///< true if this is a sensor grenade
	float m_radius;
};

typedef std::vector<std::unique_ptr<ActiveGrenade>> ActiveGrenadeList;

//--------------------------------------------------------------------------------------------------------------
/**
 * This class manages all active bots, propagating events to them and updating them.
 */
class CBotManager
{
public:
	CBotManager();
	~CBotManager();

	// CCSBotManager (the only bot manager) provides AllocateBotEntity(), ClientDisconnect(), ClientCommand(),
	// ServerActivate(), ServerDeactivate(), ServerCommand(), RestartRound(), StartFrame() and GetPlayerPriority().
	// Use TheCSBots() to reach them.

	static void SetPlayerEdictForNextBot( edict_t *ed )	{ CBasePlayer::s_PlayerEdict = ed; }	///< sets the edict the next bot entity binds to; call before constructing it

	void RestartRoundBase( void );								///< invoked by CCSBotManager::RestartRound()
	void StartFrameBase( void );								///< invoked by CCSBotManager::StartFrame()

	void AddGrenade( CBaseGrenade *grenade );					///< add an active grenade to the bot's awareness
	void RemoveGrenade( CBaseGrenade *grenade );				///< the grenade entity in the world is going away
	void SetGrenadeRadius( CBaseGrenade *grenade, float radius );	///< the radius of the grenade entity (or associated smoke cloud)
	void ValidateActiveGrenades( void );						///< destroy any invalid active grenades
	void DestroyAllGrenades( void );
	bool IsLineBlockedBySmoke( const Vector &from, const Vector &to, float grenadeBloat = 1.0f );	///< return true if line intersects smoke volume, with grenade radius increased by the grenadeBloat factor
	bool IsInsideSmokeCloud( const Vector *pos, float radius );	///< return true if sphere at position overlaps a smoke cloud

	//
	// Invoke functor on all active grenades.
	// If any functor call return false, return false.  Otherwise, return true.
	//
	template < typename T >
	bool ForEachGrenade( T &func )
	{
		for ( auto it = m_activeGrenadeList.begin(); it != m_activeGrenadeList.end(); )
		{
			ActiveGrenade *ag = it->get();

			// lazy validation
			if (!ag->IsValid())
			{
				it = m_activeGrenadeList.erase( it );
				continue;
			}
			else
			{
				if (func( ag ) == false)
				{
					return false;
				}
			}
			++it;
		}

		return true;
	}

	enum { MAX_DBG_MSG_SIZE = 1024 };
	struct DebugMessage
	{
		char m_string[ MAX_DBG_MSG_SIZE ];
		IntervalTimer m_age;
	};

	// debug message history -------------------------------------------------------------------------------
	int GetDebugMessageCount( void ) const;						///< get number of debug messages in history
	const DebugMessage *GetDebugMessage( int which = 0 ) const;	///< return the debug message emitted by the bot (0 = most recent)
	void ClearDebugMessages( void );
	void AddDebugMessage( const char *msg );

	ActiveGrenadeList m_activeGrenadeList;///< the list of active grenades the bots are aware of

private:

	enum { MAX_DBG_MSGS = 6 };
	DebugMessage m_debugMessage[ MAX_DBG_MSGS ];				///< debug message history
	int m_debugMessageCount;
	int m_currentDebugMessage;

	IntervalTimer m_frameTimer;									///< for measuring each frame's duration
};

//--------------------------------------------------------------------------------------------------------
// BOTPORT: Convert everything to assume "origin" means "feet"

//
// Utility function to get "centroid" or center of player or player equivalent
//
inline Vector GetCentroid( const CBaseEntity *player )
{
	Vector centroid = player->GetAbsOrigin();

	const Vector &mins = player->WorldAlignMins();
	const Vector &maxs = player->WorldAlignMaxs();

	centroid.z += (maxs.z - mins.z)/2.0f;

	//centroid.z += HalfHumanHeight;

	return centroid;
}

template < class PlayerType >
class CBot : public PlayerType
{
	[[no_unique_address]] ks::kind_stamp< CBot > m_kindStamp{ this };
public:
	DECLARE_CLASS( CBot, PlayerType );

	CBot( void );												///< constructor initializes all values to zero
	~CBot();
	bool Initialize( const BotProfile *profile, int team );		///< prepare bot for action

	unsigned int GetID( void ) const		{ return m_id; }	///< return bot's unique ID

	bool IsBot_Impl( void ) const { return true; }
	 bool IsNetClient_Impl( void ) const { return false; }	// Bots should return false for this, they can't receive NET messages

	 void Spawn_Impl( void );									///< (EXTEND) spawn the bot into the game

	// Upkeep() and Update() are provided by CCSBot

	void Run( void );
	void Walk( void );
	bool IsRunning_Impl( void ) const		{ return m_isRunning; }

	void Crouch( void );
	void StandUp( void );
	bool IsCrouching( void ) const	{ return m_isCrouching; }

	void PushPostureContext( void );							///< push the current posture context onto the top of the stack
	void PopPostureContext( void );								///< restore the posture context to the next context on the stack

	void MoveForward( void );
	void MoveBackward( void );
	void StrafeLeft( void );
	void StrafeRight( void );

	bool Jump( bool mustJump = false );					///< returns true if jump was started
	bool IsJumping( void );										///< returns true if we are in the midst of a jump
	float GetJumpTimestamp( void ) const	{ return m_jumpTimestamp; }	///< return time last jump began

	void ClearMovement( void );						///< zero any MoveForward(), Jump(), etc

	const Vector &GetViewVector( void );						///< return the actual view direction

	//------------------------------------------------------------------------------------
	// Weapon interface
	//
	void UseEnvironment( void );
	void PrimaryAttack( void );
	void ClearPrimaryAttack( void );
	void TogglePrimaryAttack( void );
	void SecondaryAttack( void );
	void Reload( void );

	float GetActiveWeaponAmmoRatio( void ) const;				///< returns ratio of ammo left to max ammo (1 = full clip, 0 = empty)
	bool IsActiveWeaponClipEmpty( void ) const;					///< return true if active weapon has any empty clip
	bool IsActiveWeaponOutOfAmmo( void ) const;					///< return true if active weapon has no ammo at all
	bool IsActiveWeaponRecoilHigh( void ) const;				///< return true if active weapon's bullet spray has become large and inaccurate
	bool IsUsingScope( void );									///< return true if looking thru weapon's scope

	//------------------------------------------------------------------------------------
	// Event hooks
	//

	/// invoked when injured by something (EXTEND) - returns the amount of damage inflicted
	 int OnTakeDamage_Impl( const CTakeDamageInfo &info )
	{
		return PlayerType::OnTakeDamage_Impl( info );
	}

	/// invoked when killed (EXTEND)
	 void Event_Killed_Impl( const CTakeDamageInfo &info )
	{
		PlayerType::Event_Killed_Impl( info );
	}

	bool IsEnemy( CBaseEntity *ent ) const;						///< returns true if given entity is our enemy
	int GetEnemiesRemaining( void ) const;						///< return number of enemies left alive
	int GetFriendsRemaining( void ) const;						///< return number of friends left alive

	bool IsPlayerFacingMe( CBasePlayer *enemy ) const;			///< return true if player is facing towards us
	bool IsPlayerLookingAtMe( CBasePlayer *enemy, float cosTolerance = 0.9f ) const;		///< returns true if other player is pointing right at us
	bool IsLookingAtPosition( const Vector &pos, float angleTolerance = 20.0f ) const;	///< returns true if looking (roughly) at given position

	bool IsLocalPlayerWatchingMe( void ) const;					///< return true if local player is observing this bot

	void PrintIfWatched( const char *format, ... ) const;				///< output message to console if we are being watched by the local player

	void UpdatePlayer( void );							///< update player physics, movement, weapon firing commands, etc
	void BuildUserCmd( CUserCmd& cmd, const QAngle& viewangles, float forwardmove, float sidemove, float upmove, int buttons, byte impulse );
	void AvoidPlayers( CUserCmd *pCmd ) { }				///< some game types allow players to pass through each other, this method pushes them apart
	 void SetModel_Impl( const char *modelName );

	 void Think_Impl( void ) { }

	const BotProfile *GetProfile( void ) const		{ return m_profile; }	///< return our personality profile

	bool ClientCommand_Impl( const CCommand &args );			///< Do a "client command" - useful for invoking menu choices, etc.
	int Cmd_Argc( void );								///< Returns the number of tokens in the command string
	char *Cmd_Argv( int argc );							///< Retrieves a specified token

private:
	std::vector< char * > m_args;

protected:
	const BotProfile *m_profile;								///< the "personality" profile of this bot
	bool	m_bHasSpawned;

private:
	friend class CBotManager;

	unsigned int m_id;											///< unique bot ID

	CUserCmd m_userCmd;
	bool m_isRunning;											///< run/walk mode
	bool m_isCrouching;											///< true if crouching (ducking)
	float m_forwardSpeed;
	float m_strafeSpeed;
	float m_verticalSpeed;
	int m_buttonFlags;											///< bitfield of movement buttons

	float m_jumpTimestamp;										///< time when we last began a jump

	Vector m_viewForward;										///< forward view direction (only valid when GetViewVector() is used)

	/// the PostureContext represents the current settings of walking and crouching
	struct PostureContext
	{
		bool isRunning;
		bool isCrouching;
	};
	enum { MAX_POSTURE_STACK = 8 };
	PostureContext m_postureStack[ MAX_POSTURE_STACK ];
	int m_postureStackIndex;									///< index of top of stack

	void ResetCommand( void );
	//byte ThrottledMsec( void ) const;

protected:
	float GetMoveSpeed( void );									///< returns current movement speed (for walk/run)
};


// improv_locomotor.h
// Interface for moving Improvs along computed paths
// Author: Michael Booth, July 2004

// TODO: Remove duplicate methods from CImprov, and update CImprov to use this class

/**
 * A locomotor owns the movement of an Improv.
 * Each method forwards to the concrete class (CHostage or CChicken) according to the Kind
 * (see hostage/cs_simple_hostage.cpp).
 */
class CImprovLocomotor
{
public:
	enum MoveToFailureType
	{
		FAIL_INVALID_PATH,
		FAIL_STUCK,
		FAIL_FELL_OFF,
	};

	const Vector & GetCentroid( void ) const;
	const Vector & GetFeet( void ) const;		///< return position of "feet" - point below centroid of improv at feet level
	const Vector & GetEyes( void ) const;
	float GetMoveAngle( void ) const;		///< return direction of movement
	CNavArea * GetLastKnownArea( void ) const;
	bool GetSimpleGroundHeightWithFloor( const Vector &pos, float *height, Vector *normal = nullptr );		///< find "simple" ground height, treating current nav area as part of the floor
	void Crouch( void );
	void StandUp( void );		///< "un-crouch"
	bool IsCrouching( void ) const;
	void Jump( void );		///< initiate a jump
	bool IsJumping( void ) const;
	void Run( void );		///< set movement speed to running
	void Walk( void );		///< set movement speed to walking
	bool IsRunning( void ) const;
	void StartLadder( const CNavLadder *ladder, NavTraverseType how, const Vector &approachPos, const Vector &departPos );		///< invoked when a ladder is encountered while following a path
	bool TraverseLadder( const CNavLadder *ladder, NavTraverseType how, const Vector &approachPos, const Vector &departPos, float deltaT );		///< traverse given ladder
	bool IsUsingLadder( void ) const;
	void TrackPath( const Vector &pathGoal, float deltaT );		///< move along path by following "pathGoal"
	void OnMoveToSuccess( const Vector &goal );		///< invoked when an improv reaches its MoveTo goal
	void OnMoveToFailure( const Vector &goal, MoveToFailureType reason );		///< invoked when an improv fails to reach a MoveTo goal

	// the former pure virtuals: CHostage and CChicken implement them
	const Vector & GetCentroid_Impl( void ) const = delete;
	const Vector & GetFeet_Impl( void ) const = delete;
	const Vector & GetEyes_Impl( void ) const = delete;
	float GetMoveAngle_Impl( void ) const = delete;
	CNavArea * GetLastKnownArea_Impl( void ) const = delete;
	bool GetSimpleGroundHeightWithFloor_Impl( const Vector &pos, float *height, Vector *normal ) = delete;
	void Crouch_Impl( void ) = delete;
	void StandUp_Impl( void ) = delete;
	bool IsCrouching_Impl( void ) const = delete;
	void Jump_Impl( void ) = delete;
	bool IsJumping_Impl( void ) const = delete;
	void Run_Impl( void ) = delete;
	void Walk_Impl( void ) = delete;
	bool IsRunning_Impl( void ) const = delete;
	void StartLadder_Impl( const CNavLadder *ladder, NavTraverseType how, const Vector &approachPos, const Vector &departPos ) = delete;
	bool TraverseLadder_Impl( const CNavLadder *ladder, NavTraverseType how, const Vector &approachPos, const Vector &departPos, float deltaT ) = delete;
	bool IsUsingLadder_Impl( void ) const = delete;
	void TrackPath_Impl( const Vector &pathGoal, float deltaT ) = delete;
	void OnMoveToSuccess_Impl( const Vector &goal ) = delete;
	void OnMoveToFailure_Impl( const Vector &goal, MoveToFailureType reason ) = delete;

protected:
	explicit CImprovLocomotor( std::uint16_t kind ) : m_improvKind( kind ) { }

private:
	std::uint16_t m_improvKind;
};

// ==========================================================================================
// cs stats (former :cstrike15.stats)
// ==========================================================================================

class CCSFunFactMgr : public CAutoGameSystemPerFrame, public CGameEventListener
{
public:
	CCSFunFactMgr();
	~CCSFunFactMgr();

	bool Init_Impl();
	void Shutdown_Impl();
	void Update( float frametime );

	bool GetRoundEndFunFact( int iWinningTeam, e_RoundEndReason iRoundResult, FunFact& funfact );

protected:
	float ScoreFunFact( const FunFact& funfact );
public:
	void FireGameEvent( IGameEvent *event );
protected:

private:

	// Weights for all players. Updated every round
	// index 0 is for "all players" funfacts, and has the same cooldown behavior as for individual players
	float m_playerCooldown[MAX_PLAYERS + 1];

	struct FunFactDatabaseEntry
	{
		std::unique_ptr< const FunFactEvaluator > pEvaluator;
		int iOccurrences;
		float fCooldown;
	};
	std::map<int, FunFactDatabaseEntry> m_funFactDatabase;
	int m_numRounds;
};

// global singleton to create and control bots
extern CBotManager *TheBots;

// accessor for CS-specific bots
inline CCSBotManager *TheCSBots( void )
{
	return reinterpret_cast< CCSBotManager * >( TheBots );
}

// ==========================================================================================
// cs bots (former :cstrike15.bot.cs_bot)
// ==========================================================================================

//--------------------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------------------
/**
 * Macro to set up an OnEventClass() in TheCSBots.
 */
#define DECLARE_BOTMANAGER_EVENT_LISTENER( BotManagerSingleton, EventClass, EventName ) \
	public: \
	void On##EventClass( IGameEvent *data ); \
	private: \
	class EventClass##Event : public BotEventInterface \
	{ \
		bool m_enabled; \
	public: \
		EventClass##Event( void ) : BotEventInterface( #EventName, GameEventCallback_t( std::cw<&EventClass##Event::FireGameEvent>, this ) ) \
		{ \
			gameeventmanager->AddListener( static_cast< BotEventInterface * >( this ), GetCallback(), #EventName, true ); \
			m_enabled = true; \
		} \
		~EventClass##Event( void ) \
		{ \
			if ( m_enabled ) gameeventmanager->RemoveListener( static_cast< BotEventInterface * >( this ) ); \
		} \
		void Enable( bool enable ) \
		{ \
			m_enabled = enable; \
			if ( enable ) \
				gameeventmanager->AddListener( static_cast< BotEventInterface * >( this ), GetCallback(), #EventName, true ); \
			else \
				gameeventmanager->RemoveListener( static_cast< BotEventInterface * >( this ) ); \
		} \
		bool IsEnabled( void ) const { return m_enabled; } \
		void FireGameEvent( IGameEvent *event ) \
		{ \
			BotManagerSingleton()->On##EventClass( event ); \
		} \
	}; \
	EventClass##Event m_##EventClass##Event;

//--------------------------------------------------------------------------------------------------------------
#define DECLARE_CSBOTMANAGER_EVENT_LISTENER( EventClass, EventName ) DECLARE_BOTMANAGER_EVENT_LISTENER( TheCSBots, EventClass, EventName )

//--------------------------------------------------------------------------------------------------------------
/**
 * Macro to propogate an event from the bot manager to all bots
 */
// CCSBot is the only bot type

//--------------------------------------------------------------------------------------------------------------
//
// The manager for Counter-Strike specific bots
//
class CCSBotManager : public CBotManager
{
public:
	CCSBotManager();

	CBasePlayer *AllocateAndBindBotEntity( edict_t *ed );	///< allocate the appropriate entity for the bot and bind it to the given edict
	CBasePlayer *AllocateBotEntity( void );					///< factory method to allocate the appropriate entity for the bot

	void ClientDisconnect( CBaseEntity *entity );
	bool ClientCommand( CBasePlayer *player, const CCommand &args );

	void ServerActivate( void );
	void ServerDeactivate( void );
	bool ServerCommand( const char *cmd );
	bool IsServerActive( void ) const { return m_serverActive; }

	void RestartRound( void );						///< invoked when a new round begins
	void StartFrame( void );						///< called each frame

	unsigned int GetPlayerPriority( CBasePlayer *player ) const;	///< return priority of player (0 = max pri)
	bool IsImportantPlayer( CCSPlayer *player ) const;				///< return true if player is important to scenario (VIP, bomb carrier, etc)

	void ExtractScenarioData( void );							///< search the map entities to determine the game scenario and define important zones

	// difficulty levels -----------------------------------------------------------------------------------------
	static BotDifficultyType GetDifficultyLevel( void )
	{
		static ConVarRef sv_mmqueue_reservation( "sv_mmqueue_reservation" );
		if ( sv_mmqueue_reservation.GetString()[0] == 'Q' && CSGameRules() && !CSGameRules()->IsPlayingCooperativeGametype() )
			return BOT_EASY;	// Queue matchmaking always subs people with easy bots
		if (cv_bot_difficulty.GetFloat() < 0.9f)
			return BOT_EASY;
		if (cv_bot_difficulty.GetFloat() < 1.9f)
			return BOT_NORMAL;
		if (cv_bot_difficulty.GetFloat() < 2.9f)
			return BOT_HARD;

		return BOT_EXPERT;
	}

	// the supported game scenarios ------------------------------------------------------------------------------
	enum GameScenarioType
	{
		SCENARIO_DEATHMATCH,
		SCENARIO_DEFUSE_BOMB,
		SCENARIO_RESCUE_HOSTAGES,
		SCENARIO_ESCORT_VIP
	};
	GameScenarioType GetScenario( void ) const		{ return m_gameScenario; }

	// "zones" ---------------------------------------------------------------------------------------------------
	// depending on the game mode, these are bomb zones, rescue zones, etc.

	enum { MAX_ZONES = 4 };										///< max # of zones in a map
	enum { MAX_ZONE_NAV_AREAS = 16 };							///< max # of nav areas in a zone
	struct Zone
	{
		CBaseEntity *m_entity;									///< the map entity
		CNavArea *m_area[ MAX_ZONE_NAV_AREAS ];					///< nav areas that overlap this zone
		int m_areaCount;
		Vector m_center;
		bool m_isLegacy;										///< if true, use pev->origin and 256 unit radius as zone
		int m_index;
		bool m_isBlocked;
		Extent m_extent;
	};

	const Zone *GetZone( int i ) const				{ return ( ( i >= 0 ) && ( i < m_zoneCount ) ) ? ( &m_zone[i] ) : nullptr; }
	const Zone *GetZone( const Vector &pos ) const;				///< return the zone that contains the given position
	const Zone *GetClosestZone( const Vector &pos ) const;		///< return the closest zone to the given position
	const Zone *GetClosestZone( const CBaseEntity *entity ) const;	///< return the closest zone to the given entity
	int GetZoneCount( void ) const					{ return m_zoneCount; }
	void CheckForBlockedZones( void );

	const Vector *GetRandomPositionInZone( const Zone *zone ) const;	///< return a random position inside the given zone
	CNavArea *GetRandomAreaInZone( const Zone *zone ) const;			///< return a random area inside the given zone

	/**
	 * Return the zone closest to the given position, using the given cost heuristic
	 */
	template< typename CostFunctor >
	const Zone *GetClosestZone( CNavArea *startArea, CostFunctor costFunc, float *travelDistance = nullptr ) const
	{
		const Zone *closeZone = nullptr;
		float closeDist = 99999999.9f;

		if (startArea == nullptr)
			return nullptr;

		for( int i=0; i<m_zoneCount; ++i )
		{
			if (m_zone[i].m_areaCount == 0)
				continue;

			if ( m_zone[i].m_isBlocked )
				continue;

			// just use the first overlapping nav area as a reasonable approximation
			float dist = NavAreaTravelDistance( startArea, m_zone[i].m_area[0], costFunc );

			if (dist >= 0.0f && dist < closeDist)
			{
				closeZone = &m_zone[i];
				closeDist = dist;
			}
		}

		if (travelDistance)
			*travelDistance = closeDist;

		return closeZone;
	}

	/// pick a zone at random and return it
	const Zone *GetRandomZone( void ) const
	{
		if (m_zoneCount == 0)
			return nullptr;

		int i;
		std::vector< const Zone * > unblockedZones;
		for ( i=0; i<m_zoneCount; ++i )
		{
			if ( m_zone[i].m_isBlocked )
				continue;

			unblockedZones.push_back( &(m_zone[i]) );
		}

		if ( unblockedZones.empty() )
			return nullptr;

		return unblockedZones[ RandomInt( 0, std::ssize( unblockedZones )-1 ) ];
	}

	/// returns a random spawn point for the given team (no arg means use both team spawnpoints)
	CBaseEntity *GetRandomSpawn( int team = TEAM_MAXCOUNT ) const;

	bool IsBombPlanted( void ) const			{ return m_isBombPlanted; }			///< returns true if bomb has been planted
	float GetBombPlantTimestamp( void ) const	{ return m_bombPlantTimestamp; }	///< return time bomb was planted
	bool IsTimeToPlantBomb( void ) const;											///< return true if it's ok to try to plant bomb
	CCSPlayer *GetBombDefuser( void ) const		{ return m_bombDefuser; }			///< return the player currently defusing the bomb, or NULL
	float GetBombTimeLeft( void ) const;											///< get the time remaining before the planted bomb explodes
	CBaseEntity *GetLooseBomb( void )			{ return m_looseBomb; }				///< return the bomb if it is loose on the ground
	CNavArea *GetLooseBombArea( void ) const	{ return m_looseBombArea; }			///< return area that bomb is in/near
	void SetLooseBomb( CBaseEntity *bomb );

	enum ETStrat
	{
		k_ETStrat_Rush,			// Hit the target site asap
		k_ETStrat_Slow,			// Spend time at initial engagement spots, move in if time is low or if team gets a kill
		k_ETStrat_Fake,			// One player goes to the site not being hit

		k_ETStrat_Count,
	};
	ETStrat GetTStrat( void ) const { return m_eTStrat; }
	int GetTerroristTargetSite( void ) const { return m_iTerroristTargetSite; }

	enum ECTStrat
	{
		k_ECTStrat_GuardRandomSite,		// Used for testing
		k_ECTStrat_212,					// 2 each site, one aggressive mid
		k_ECTStrat_StackSite,			// 4 on priority site, 1 alternate site

		k_ECTStrat_Count,
	};
	ECTStrat GetCTStrat( void ) const { return m_eCTStrat; }
	int GetCTPrioritySite( void ) const { return m_iCTPrioritySite; }

	float GetRadioMessageTimestamp( RadioType event, int teamID ) const;			///< return the last time the given radio message was sent for given team
	float GetRadioMessageInterval( RadioType event, int teamID ) const;				///< return the interval since the last time this message was sent
	void SetRadioMessageTimestamp( RadioType event, int teamID );
	void ResetRadioMessageTimestamps( void );

	float GetLastSeenEnemyTimestamp( void ) const	{ return m_lastSeenEnemyTimestamp; }	///< return the last time anyone has seen an enemy
	void SetLastSeenEnemyTimestamp( void ) 			{ m_lastSeenEnemyTimestamp = gpGlobals->curtime; }

	float GetRoundStartTime( void ) const			{ return m_roundStartTimestamp; }
	float GetElapsedRoundTime( void ) const			{ return gpGlobals->curtime - m_roundStartTimestamp; }	///< return the elapsed time since the current round began

	bool AllowRogues( void ) const					{ return cv_bot_allow_rogues.GetBool(); }
	bool AllowPistols( void ) const					{ return cv_bot_allow_pistols.GetBool(); }
	bool AllowShotguns( void ) const				{ return cv_bot_allow_shotguns.GetBool(); }
	bool AllowSubMachineGuns( void ) const			{ return cv_bot_allow_sub_machine_guns.GetBool(); }
	bool AllowRifles( void ) const					{ return cv_bot_allow_rifles.GetBool(); }
	bool AllowMachineGuns( void ) const				{ return cv_bot_allow_machine_guns.GetBool(); }
	bool AllowGrenades( void ) const				{ return cv_bot_allow_grenades.GetBool(); }
	bool AllowSnipers( void ) const					{ return cv_bot_allow_snipers.GetBool(); }
	bool AllowTacticalShield( void ) const			{ return false; }

	bool AllowFriendlyFireDamage( void ) const		{ return mp_friendlyfire.GetBool(); }

	bool IsWeaponUseable( const CWeaponCSBase *weapon ) const;	///< return true if the bot can use this weapon

	bool IsDefenseRushing( void ) const				{ return m_isDefenseRushing; }		///< returns true if defense team has "decided" to rush this round
	bool IsOnDefense( const CCSPlayer *player ) const;		///< return true if this player is on "defense"
	bool IsOnOffense( const CCSPlayer *player ) const;		///< return true if this player is on "offense"

	bool IsRoundOver( void ) const					{ return m_isRoundOver; }		///< return true if the round has ended

	bool BotAddCommand( int team, bool isFromConsole = false, const char *profileName = nullptr, CSWeaponType weaponType = WEAPONTYPE_UNKNOWN, BotDifficultyType difficulty = NUM_DIFFICULTY_LEVELS );	///< process the "bot_add" console command

	bool BotPlaceCommand( uint nTeamMask = 0xFFFFFFFF ); //Moves a bot at the location under the cursor.  For perf and lighting testing.

	// Called to mark that an expensive operation has happened this frame, used for budgeting/throttling AI
	void OnExpensiveBotOperation() { m_nNumExpensiveOperationsThisFrame ++; }
	// Query to see if we have exceeded our per-frame budget for "expensive" AI operations
	bool AllowedToDoExpensiveBotOperationThisFrame() { return !throttle_expensive_ai.GetBool() || m_nNumExpensiveOperationsThisFrame < 1; }

	void ForceMaintainBotQuota( void ) { MaintainBotQuota(); }

private:
	enum SkillType { LOW, AVERAGE, HIGH, RANDOM };

	void MaintainBotQuota( void );

	static bool m_isMapDataLoaded;							///< true if we've attempted to load map data
	bool m_serverActive;									///< true between ServerActivate() and ServerDeactivate()

	GameScenarioType m_gameScenario;						///< what kind of game are we playing

	Zone m_zone[ MAX_ZONES ];
	int m_zoneCount;

	bool m_isBombPlanted;									///< true if bomb has been planted
	float m_bombPlantTimestamp;								///< time bomb was planted
	float m_earliestBombPlantTimestamp;						///< don't allow planting until after this time has elapsed
	CHandle<CCSPlayer> m_bombDefuser;						///< the player currently defusing a bomb
	EHANDLE m_looseBomb;									///< will be non-NULL if bomb is loose on the ground
	CNavArea *m_looseBombArea;								///< area that bomb is is/near

	bool m_isRoundOver;										///< true if the round has ended

	CountdownTimer m_checkTransientAreasTimer;				///< when elapsed, all transient nav areas should be checked for blockage

	float m_radioMsgTimestamp[ RADIO_END - RADIO_START_1 ][ 2 ];

	float m_lastSeenEnemyTimestamp;
	float m_roundStartTimestamp;							///< the time when the current round began

	bool m_isDefenseRushing;								///< whether defensive team is rushing this round or not

	int m_nNumExpensiveOperationsThisFrame;

	// Cooperative mode vars
	ETStrat m_eTStrat;										// Current plan for T
	int m_iTerroristTargetSite;								// Bomb site Ts are planing to plant at

	ECTStrat m_eCTStrat;									// Current plan for CT
	int m_iCTPrioritySite;									// Guess at which site will be attacked

	// Event Handlers --------------------------------------------------------------------------------------------
	DECLARE_CSBOTMANAGER_EVENT_LISTENER( PlayerFootstep,		player_footstep )
	DECLARE_CSBOTMANAGER_EVENT_LISTENER( PlayerRadio,			player_radio )
	DECLARE_CSBOTMANAGER_EVENT_LISTENER( PlayerDeath,			player_death )
	DECLARE_CSBOTMANAGER_EVENT_LISTENER( PlayerFallDamage,		player_falldamage )

	DECLARE_CSBOTMANAGER_EVENT_LISTENER( BombPickedUp,			bomb_pickup )
	DECLARE_CSBOTMANAGER_EVENT_LISTENER( BombPlanted,			bomb_planted )
	DECLARE_CSBOTMANAGER_EVENT_LISTENER( BombBeep,				bomb_beep )
	DECLARE_CSBOTMANAGER_EVENT_LISTENER( BombDefuseBegin,		bomb_begindefuse )
	DECLARE_CSBOTMANAGER_EVENT_LISTENER( BombDefused,			bomb_defused )
	DECLARE_CSBOTMANAGER_EVENT_LISTENER( BombDefuseAbort,		bomb_abortdefuse )
	DECLARE_CSBOTMANAGER_EVENT_LISTENER( BombExploded,			bomb_exploded )

	DECLARE_CSBOTMANAGER_EVENT_LISTENER( RoundEnd,				round_end )
	DECLARE_CSBOTMANAGER_EVENT_LISTENER( RoundStart,			round_start )
	DECLARE_CSBOTMANAGER_EVENT_LISTENER( RoundFreezeEnd,		round_freeze_end )

	DECLARE_CSBOTMANAGER_EVENT_LISTENER( DoorMoving,			door_moving )

	DECLARE_CSBOTMANAGER_EVENT_LISTENER( BreakProp,				break_prop )
	DECLARE_CSBOTMANAGER_EVENT_LISTENER( BreakBreakable,		break_breakable )

	DECLARE_CSBOTMANAGER_EVENT_LISTENER( HostageFollows,		hostage_follows )
	DECLARE_CSBOTMANAGER_EVENT_LISTENER( HostageRescuedAll,		hostage_rescued_all )

	DECLARE_CSBOTMANAGER_EVENT_LISTENER( WeaponFire,			weapon_fire )
	DECLARE_CSBOTMANAGER_EVENT_LISTENER( WeaponFireOnEmpty,		weapon_fire_on_empty )
	DECLARE_CSBOTMANAGER_EVENT_LISTENER( WeaponReload,			weapon_reload )
	DECLARE_CSBOTMANAGER_EVENT_LISTENER( WeaponZoom,			weapon_zoom )

	DECLARE_CSBOTMANAGER_EVENT_LISTENER( BulletImpact,			bullet_impact )

	DECLARE_CSBOTMANAGER_EVENT_LISTENER( HEGrenadeDetonate,		hegrenade_detonate )
	DECLARE_CSBOTMANAGER_EVENT_LISTENER( FlashbangDetonate,		flashbang_detonate )
	DECLARE_CSBOTMANAGER_EVENT_LISTENER( SmokeGrenadeDetonate,	smokegrenade_detonate )
	DECLARE_CSBOTMANAGER_EVENT_LISTENER( MolotovDetonate,		molotov_detonate )
	DECLARE_CSBOTMANAGER_EVENT_LISTENER( DecoyDetonate,			decoy_detonate )
	DECLARE_CSBOTMANAGER_EVENT_LISTENER( DecoyFiring,			decoy_firing )
	DECLARE_CSBOTMANAGER_EVENT_LISTENER( GrenadeBounce,			grenade_bounce )

	DECLARE_CSBOTMANAGER_EVENT_LISTENER( NavBlocked,			nav_blocked )

	DECLARE_CSBOTMANAGER_EVENT_LISTENER( ServerShutdown,		server_shutdown )

	std::vector< BotEventInterface * > m_commonEventListeners;	// These event listeners fire often, and can be disabled for performance gains when no bots are present.
	bool m_eventListenersEnabled;
	void EnableEventListeners( bool enable );
};


// Author: Michael S. Booth (mike@turtlerockstudios.com), 2003


/**
 * This class represents the game state as known by a particular bot
 */
class CSGameState
{
public:
	CSGameState( CCSBot *owner );
	~CSGameState();	// out of line (cs_gamestate.cpp), see ~CBaseAnimatingOverlay

	void Reset( void );

	// Event handling
	void OnHostageRescuedAll( IGameEvent *event );
	void OnRoundEnd( IGameEvent *event );
	void OnRoundStart( IGameEvent *event );
	void OnBombPlanted( IGameEvent *event );
	void OnBombDefused( IGameEvent *event );
	void OnBombExploded( IGameEvent *event );

	bool IsRoundOver( void ) const;								///< true if round has been won or lost (but not yet reset)

	// bomb defuse scenario -----------------------------------------------------------------------------

	enum BombState
	{
		MOVING,					///< being carried by a Terrorist
		LOOSE,					///< loose on the ground somewhere
		PLANTED,				///< planted and ticking
		DEFUSED,				///< the bomb has been defused
		EXPLODED				///< the bomb has exploded
	};

	bool IsBombMoving( void ) const						{ return (m_bombState == MOVING); }
	bool IsBombLoose( void ) const						{ return (m_bombState == LOOSE); }
	bool IsBombPlanted( void ) const					{ return (m_bombState == PLANTED); }
	bool IsBombDefused( void ) const					{ return (m_bombState == DEFUSED); }
	bool IsBombExploded( void ) const					{ return (m_bombState == EXPLODED); }

	void UpdateLooseBomb( const Vector &pos );					///< we see the loose bomb
	float TimeSinceLastSawLooseBomb( void ) const;				///< how long has is been since we saw the loose bomb
	bool IsLooseBombLocationKnown( void ) const;				///< do we know where the loose bomb is

	void UpdateBomber( const Vector &pos );						///< we see the bomber
	float TimeSinceLastSawBomber( void ) const;					///< how long has is been since we saw the bomber

	void UpdatePlantedBomb( const Vector &pos );				///< we see the planted bomb
	bool IsPlantedBombLocationKnown( void ) const;				///< do we know where the bomb was planted
	void MarkBombsiteAsPlanted( int zoneIndex );				///< mark bombsite as the location of the planted bomb

	enum { UNKNOWN = -1 };
	int GetPlantedBombsite( void ) const;						///< return the zone index of the planted bombsite, or UNKNOWN
	bool IsAtPlantedBombsite( void ) const;						///< return true if we are currently in the bombsite where the bomb is planted

	int GetNextBombsiteToSearch( void );						///< return the zone index of the next bombsite to search
	bool IsBombsiteClear( int zoneIndex ) const;				///< return true if given bombsite has been cleared
	void ClearBombsite( int zoneIndex );						///< mark bombsite as clear

	const Vector *GetBombPosition( void ) const;				///< return where we think the bomb is, or NULL if we don't know

	// hostage rescue scenario ------------------------------------------------------------------------
	CHostage *GetNearestFreeHostage( Vector *knowPos = nullptr ) const;	///< return the closest free hostage, and where we think it is (knowPos)
	const Vector *GetRandomFreeHostagePosition( void ) const;
	bool AreAllHostagesBeingRescued( void ) const;				///< return true if there are no free hostages
	bool AreAllHostagesGone( void ) const;						///< all hostages have been rescued or are dead
	void AllHostagesGone( void );								///< someone told us all the hostages are gone
	bool HaveSomeHostagesBeenTaken( void ) const				///< return true if one or more hostages have been moved by the CT's
	{
		return m_haveSomeHostagesBeenTaken;
	}
	void HostageWasTaken( void )								///< someone told us a CT is talking to a hostage
	{
		m_haveSomeHostagesBeenTaken = true;
	}

	CHostage *GetNearestVisibleFreeHostage( void ) const;

	enum ValidateStatusType
	{
		NO_CHANGE = 0x00,
		HOSTAGE_DIED = 0x01,
		HOSTAGE_GONE = 0x02,
		HOSTAGES_ALL_GONE = 0x04
	};
	unsigned char ValidateHostagePositions( void );				///< update our knowledge with what we currently see - returns bitflag events

	BombState GetBombState( void ) const			{ return m_bombState; }
private:
	CCSBot *m_owner;											///< who owns this gamestate

	bool m_isRoundOver;											///< true if round is over, but no yet reset

	// bomb defuse scenario ---------------------------------------------------------------------------
	void SetBombState( BombState state );

	BombState m_bombState;										///< what we think the bomb is doing

	IntervalTimer m_lastSawBomber;
	Vector m_bomberPos;

	IntervalTimer m_lastSawLooseBomb;
	Vector m_looseBombPos;

	bool m_isBombsiteClear[ CCSBotManager::MAX_ZONES ];			///< corresponds to zone indices in CCSBotManager
	int m_bombsiteSearchOrder[ CCSBotManager::MAX_ZONES ];		///< randomized order of bombsites to search
	int m_bombsiteCount;
	int m_bombsiteSearchIndex;									///< the next step in the search

	int m_plantedBombsite;										///< zone index of the bombsite where the planted bomb is

	bool m_isPlantedBombPosKnown;								///< if true, we know the exact location of the bomb
	Vector m_plantedBombPos;

	// hostage rescue scenario ------------------------------------------------------------------------
	struct HostageInfo
	{
		CHandle<CHostage> hostage;
		Vector knownPos;
		bool isValid;
		bool isAlive;
		bool isFree;		///< not being escorted by a CT
	}
	m_hostage[ MAX_HOSTAGES ];
	int m_hostageCount;											///< number of hostages left in map
	CountdownTimer m_validateInterval;

	CBaseEntity *GetNearestHostage( void ) const;				///< return the closest live hostage
	void InitializeHostageInfo( void );							///< initialize our knowledge of the number and location of hostages

	bool m_allHostagesRescued;
	bool m_haveSomeHostagesBeenTaken;							///< true if a hostage has been moved by a CT (and we've seen it)
};

//--------------------------------------------------------------------------------------------------------------
/**
 * The definition of a bot's behavior state.  One or more finite state machines
 * using these states implement a bot's behaviors.
 */
class BotState
{
public:
	// dispatched over BotStateKinds (below) to the concrete state's M_Impl
	void OnEnter( CCSBot *bot );						///< when state is entered
	void OnUpdate( CCSBot *bot );						///< state behavior
	void OnExit( CCSBot *bot );							///< when state exited
	const char *GetName( void ) const;					///< return state name

	void OnEnter_Impl( CCSBot *bot ) { }
	void OnUpdate_Impl( CCSBot *bot ) { }
	void OnExit_Impl( CCSBot *bot ) { }
	const char *GetName_Impl( void ) const { return ""; }

protected:
	explicit BotState( std::uint16_t kind ) : m_kind( kind ) { }

private:
	std::uint16_t m_kind;
};

//--------------------------------------------------------------------------------------------------------------
/**
 * The state is invoked when a bot has nothing to do, or has finished what it was doing.
 * A bot never stays in this state - it is the main action selection mechanism.
 */
class IdleState : public BotState
{
public:
	IdleState( void );

	void OnEnter_Impl( CCSBot *bot );
	void OnUpdate_Impl( CCSBot *bot );
	const char *GetName_Impl( void ) const		{ return "Idle"; }

	void UpdateCoop( CCSBot *bot );
};

//--------------------------------------------------------------------------------------------------------------
/**
 * When a bot is actively searching for an enemy.
 */
class HuntState : public BotState
{
public:
	HuntState( void );

	void OnEnter_Impl( CCSBot *bot );
	void OnUpdate_Impl( CCSBot *bot );
	void OnExit_Impl( CCSBot *bot );
	const char *GetName_Impl( void ) const		{ return "Hunt"; }

	void ClearHuntArea( void )						{ m_huntArea = nullptr; }

private:
	CNavArea *m_huntArea;										///< "far away" area we are moving to
};

//--------------------------------------------------------------------------------------------------------------
/**
 * When a bot has an enemy and is attempting to kill it
 */
class AttackState : public BotState
{
public:
	AttackState( void );

	void OnEnter_Impl( CCSBot *bot );
	void OnUpdate_Impl( CCSBot *bot );
	void OnExit_Impl( CCSBot *bot );
	const char *GetName_Impl( void ) const		{ return "Attack"; }

	void SetCrouchAndHold( bool crouch )			{ m_crouchAndHold = crouch; }

protected:
	enum DodgeStateType
	{
		STEADY_ON,
		SLIDE_LEFT,
		SLIDE_RIGHT,
		JUMP,

		NUM_ATTACK_STATES
	};
	DodgeStateType m_dodgeState;
	float m_nextDodgeStateTimestamp;

	CountdownTimer m_repathTimer;
	float m_scopeTimestamp;

	bool m_haveSeenEnemy;										///< false if we haven't yet seen the enemy since we started this attack (told by a friend, etc)
	bool m_isEnemyHidden;										///< true we if we have lost line-of-sight to our enemy
	float m_reacquireTimestamp;									///< time when we can fire again, after losing enemy behind cover
	float m_shieldToggleTimestamp;								///< time to toggle shield deploy state
	bool m_shieldForceOpen;										///< if true, open up and shoot even if in danger

	float m_pinnedDownTimestamp;								///< time when we'll consider ourselves "pinned down" by the enemy

	bool m_crouchAndHold;
	bool m_didAmbushCheck;
	bool m_shouldDodge;
	bool m_firstDodge;

	bool m_isCoward;											///< if true, we'll retreat if outnumbered during this fight
	CountdownTimer m_retreatTimer;

	void StopAttacking( CCSBot *bot );
	void Dodge( CCSBot *bot );									///< do dodge behavior
};

//--------------------------------------------------------------------------------------------------------------
/**
 * When a bot has heard an enemy noise and is moving to find out what it was.
 */
class InvestigateNoiseState : public BotState
{
public:
	InvestigateNoiseState( void );

	void OnEnter_Impl( CCSBot *bot );
	void OnUpdate_Impl( CCSBot *bot );
	void OnExit_Impl( CCSBot *bot );
	const char *GetName_Impl( void ) const		{ return "InvestigateNoise"; }

private:
	void AttendCurrentNoise( CCSBot *bot );						///< move towards currently heard noise
	Vector m_checkNoisePosition;								///< the position of the noise we're investigating
	CountdownTimer m_minTimer;									///< minimum time we will investigate our current noise
};

//--------------------------------------------------------------------------------------------------------------
/**
 * When a bot is buying equipment at the start of a round.
 */
class BuyState : public BotState
{
public:
	BuyState( void );

	void OnEnter_Impl( CCSBot *bot );
	void OnUpdate_Impl( CCSBot *bot );
	void OnExit_Impl( CCSBot *bot );
	const char *GetName_Impl( void ) const		{ return "Buy"; }

private:
	bool m_isInitialDelay;
	int m_prefRetries;											///< for retrying buying preferred weapon at current index
	int m_prefIndex;											///< where are we in our list of preferred weapons

	int m_retries;
	bool m_doneBuying;
	bool m_buyDefuseKit;
	bool m_buyGrenade;
	bool m_buyShield;
	bool m_buyPistol;
};

//--------------------------------------------------------------------------------------------------------------
/**
 * When a bot is moving to a potentially far away position in the world.
 */
class MoveToState : public BotState
{
public:
	MoveToState( void );

	void OnEnter_Impl( CCSBot *bot );
	void OnUpdate_Impl( CCSBot *bot );
	void OnExit_Impl( CCSBot *bot );
	const char *GetName_Impl( void ) const		{ return "MoveTo"; }
	void SetGoalPosition( const Vector &pos )		{ m_goalPosition = pos; }
	void SetRouteType( RouteType route )			{ m_routeType = route; }

private:
	Vector m_goalPosition;										///< goal position of move
	RouteType m_routeType;										///< the kind of route to build
	bool m_radioedPlan;
	bool m_askedForCover;
};

//--------------------------------------------------------------------------------------------------------------
/**
 * When a Terrorist bot is moving to pick up a dropped bomb.
 */
class FetchBombState : public BotState
{
public:
	FetchBombState( void );

	void OnEnter_Impl( CCSBot *bot );
	void OnUpdate_Impl( CCSBot *bot );
	const char *GetName_Impl( void ) const	{ return "FetchBomb"; }
};

//--------------------------------------------------------------------------------------------------------------
/**
 * When a Terrorist bot is actually planting the bomb.
 */
class PlantBombState : public BotState
{
public:
	PlantBombState( void );

	void OnEnter_Impl( CCSBot *bot );
	void OnUpdate_Impl( CCSBot *bot );
	void OnExit_Impl( CCSBot *bot );
	const char *GetName_Impl( void ) const	{ return "PlantBomb"; }
};

//--------------------------------------------------------------------------------------------------------------
/**
 * When a CT bot is actually defusing a live bomb.
 */
class DefuseBombState : public BotState
{
public:
	DefuseBombState( void );

	void OnEnter_Impl( CCSBot *bot );
	void OnUpdate_Impl( CCSBot *bot );
	void OnExit_Impl( CCSBot *bot );
	const char *GetName_Impl( void ) const	{ return "DefuseBomb"; }
};

//--------------------------------------------------------------------------------------------------------------
/**
 * When a CT bot is picking up a hostage
 */
class PickupHostageState : public BotState
{
public:
	PickupHostageState( void );

	void OnEnter_Impl( CCSBot *bot );
	void OnUpdate_Impl( CCSBot *bot );
	void OnExit_Impl( CCSBot *bot );
	const char *GetName_Impl( void ) const	{ return "PickupHostage"; }

	void SetEntity( CBaseEntity *entity )				{ m_entity = entity; }

private:
	EHANDLE m_entity;
};

//--------------------------------------------------------------------------------------------------------------
/**
 * When a bot is hiding in a corner.
 * NOTE: This state also includes MOVING TO that hiding spot, which may be all the way
 * across the map!
 */
class HideState : public BotState
{
public:
	HideState( void );

	void OnEnter_Impl( CCSBot *bot );
	void OnUpdate_Impl( CCSBot *bot );
	void OnExit_Impl( CCSBot *bot );
	const char *GetName_Impl( void ) const	{ return "Hide"; }

	void SetHidingSpot( const Vector &pos )		{ m_hidingSpot = pos; }
	const Vector &GetHidingSpot( void ) const	{ return m_hidingSpot; }

	void SetSearchArea( CNavArea *area )		{ m_searchFromArea = area; }
	void SetSearchRange( float range )			{ m_range = range; }
	void SetDuration( float time )				{ m_duration = time; }
	void SetHoldPosition( bool hold )			{ m_isHoldingPosition = hold; }

	bool IsAtSpot( void ) const					{ return m_isAtSpot; }

	float GetHideTime( void ) const;

private:
	CNavArea *m_searchFromArea;
	float m_range;

	Vector m_hidingSpot;
	bool m_isLookingOutward;
	bool m_isAtSpot;
	float m_duration;
	CountdownTimer m_hideTimer;								///< how long to hide

	bool m_isHoldingPosition;
	float m_holdPositionTime;								///< how long to hold our position after we hear nearby enemy noise

	bool m_heardEnemy;										///< set to true when we first hear an enemy
	float m_firstHeardEnemyTime;							///< when we first heard the enemy

	int m_retry;											///< counter for retrying hiding spot

	Vector m_leaderAnchorPos;								///< the position of our follow leader when we decided to hide

	bool m_isPaused;										///< if true, we have paused in our retreat for a moment
	CountdownTimer m_pauseTimer;							///< for stoppping and starting our pauses while we retreat
};

//--------------------------------------------------------------------------------------------------------------
/**
 * When a bot is attempting to flee from a bomb that is about to explode.
 */
class EscapeFromBombState : public BotState
{
public:
	EscapeFromBombState( void );

	void OnEnter_Impl( CCSBot *bot );
	void OnUpdate_Impl( CCSBot *bot );
	void OnExit_Impl( CCSBot *bot );
	const char *GetName_Impl( void ) const		{ return "EscapeFromBomb"; }
};

//--------------------------------------------------------------------------------------------------------------
/**
 * When a bot is following another player.
 */
class FollowState : public BotState
{
public:
	FollowState( void );

	void OnEnter_Impl( CCSBot *bot );
	void OnUpdate_Impl( CCSBot *bot );
	void OnExit_Impl( CCSBot *bot );
	const char *GetName_Impl( void ) const		{ return "Follow"; }

	void SetLeader( CCSPlayer *player )				{ m_leader = player; }

private:
	CHandle< CCSPlayer > m_leader;								///< the player we are following
	Vector m_lastLeaderPos;										///< where the leader was when we computed our follow path
	bool m_isStopped;
	float m_stoppedTimestamp;

	enum LeaderMotionStateType
	{
		INVALID,
		STOPPED,
		WALKING,
		RUNNING
	};
	LeaderMotionStateType m_leaderMotionState;
	IntervalTimer m_leaderMotionStateTime;

	bool m_isSneaking;
	float m_lastSawLeaderTime;
	CountdownTimer m_repathInterval;

	IntervalTimer m_walkTime;
	bool m_isAtWalkSpeed;

	float m_waitTime;
	CountdownTimer m_idleTimer;

	void ComputeLeaderMotionState( float leaderSpeed );
};

//--------------------------------------------------------------------------------------------------------------
/**
 * When a bot is actually using another entity (ie: facing towards it and pressing the use key)
 */
class UseEntityState : public BotState
{
public:
	UseEntityState( void );

	void OnEnter_Impl( CCSBot *bot );
	void OnUpdate_Impl( CCSBot *bot );
	void OnExit_Impl( CCSBot *bot );
	const char *GetName_Impl( void ) const			{ return "UseEntity"; }

	void SetEntity( CBaseEntity *entity )				{ m_entity = entity; }

private:
	EHANDLE m_entity;											///< the entity we will use
};

//--------------------------------------------------------------------------------------------------------------
/**
 * When a bot is opening a door
 */
class OpenDoorState : public BotState
{
public:
	OpenDoorState( void );

	void OnEnter_Impl( CCSBot *bot );
	void OnUpdate_Impl( CCSBot *bot );
	void OnExit_Impl( CCSBot *bot );
	const char *GetName_Impl( void ) const		{ return "OpenDoor"; }

	void SetDoor( CBaseEntity *door );

	bool IsDone( void ) const						{ return m_isDone; }	///< return true if behavior is done

private:
	CHandle< CBaseDoor > m_funcDoor;									///< the func_door we are opening
	CHandle< CBasePropDoor > m_propDoor;								///< the prop_door we are opening
	bool m_isDone;
	CountdownTimer m_timeout;
};

//--------------------------------------------------------------------------------------------------------------
/**
 * When a bot is attempting to escape from a field of flames (probably from a Molotov)
 */
class EscapeFromFlamesState : public BotState
{
public:
	EscapeFromFlamesState( void );

	void OnEnter_Impl( CCSBot *bot );
	void OnUpdate_Impl( CCSBot *bot );
	void OnExit_Impl( CCSBot *bot );
	const char *GetName_Impl( void ) const		{ return "EscapeFromFlames"; }

private:
	CNavArea *FindNearestNonDamagingArea( CCSBot *bot ) const;
	CountdownTimer m_searchTimer;
	CNavArea *m_safeArea;
};

//--------------------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------------------
/**
 * The Counter-strike Bot
 */
class CCSBot : public CBot< CCSPlayer >
{
	[[no_unique_address]] ks::kind_stamp< CCSBot > m_kindStamp{ this };
public:
	DECLARE_CLASS( CCSBot, CBot< CCSPlayer > );

	CCSBot( void );												///< constructor initializes all values to zero
	~CCSBot();
	bool Initialize( const BotProfile *profile, int team );		///< prepare bot for action
	void CoopInitialize( void ); // initialize for Coop missions

	void Spawn_Impl( void );									///< (EXTEND) spawn the bot into the game
	void Touch_Impl( CBaseEntity *other );					///< (EXTEND) when touched by another entity

	void Upkeep( void );								///< lightweight maintenance, invoked frequently
	void Update( void );								///< heavyweight algorithms, invoked less often
	void BuildUserCmd( CUserCmd& cmd, const QAngle& viewangles, float forwardmove, float sidemove, float upmove, int buttons, byte impulse );
	void AvoidPlayers( CUserCmd *pCmd );				///< some game types allow players to pass through each other, this method pushes them apart
	float GetMoveSpeed( void );							///< returns current movement speed (for walk/run)

	void Walk( void );
	bool Jump( bool mustJump = false );					///< returns true if jump was started

	//- behavior properties ------------------------------------------------------------------------------------------
	float GetCombatRange( void ) const;
	bool IsRogue( void ) const;									///< return true if we dont listen to teammates or pursue scenario goals
	void SetRogue( bool rogue );
	bool IsHurrying( void ) const;								///< return true if we are in a hurry
	void Hurry( float duration );								///< force bot to hurry
	bool IsSafe( void ) const;									///< return true if we are in a safe region
	bool IsWellPastSafe( void ) const;							///< return true if it is well past the early, "safe", part of the round
	bool IsEndOfSafeTime( void ) const;							///< return true if we were in the safe time last update, but not now
	float GetSafeTimeRemaining( void ) const;					///< return the amount of "safe time" we have left
	float GetSafeTime( void ) const;							///< return what we think the total "safe time" for this map is
	void Blind_Impl( float holdTime, float fadeTime, float startingAlpha = 255 );	// player blinded by a flashbang
	bool IsUnhealthy( void ) const;								///< returns true if bot is low on health

	bool IsAlert( void ) const;									///< return true if bot is in heightened "alert" mode
	void BecomeAlert( void );									///< bot becomes "alert" for immediately nearby enemies

	bool IsSneaking( void ) const;								///< return true if bot is sneaking
	void Sneak( float duration );								///< sneak for given duration

	//- behaviors ---------------------------------------------------------------------------------------------------
	void Idle( void );
	bool IsIdling( void ) const;

	void Hide( CNavArea *searchFromArea = nullptr, float duration = -1.0f, float hideRange = 750.0f, bool holdPosition = false );	///< DEPRECATED: Use TryToHide() instead
	bool TryToHide( CNavArea *searchFromArea = nullptr, float duration = -1.0f, float hideRange = 750.0f, bool holdPosition = false, bool useNearest = false, const Vector *pStartPosOverride = nullptr );	///< try to hide nearby, return false if cannot
	void Hide( const Vector &hidingSpot, float duration = -1.0f, bool holdPosition = false );	///< move to the given hiding place
	bool IsHiding( void ) const;								///< returns true if bot is currently hiding
	bool IsAtHidingSpot( void ) const;							///< return true if we are hiding and at our hiding spot
	float GetHidingTime( void ) const;							///< return number of seconds we have been at our current hiding spot

	bool MoveToInitialEncounter( void );						///< move to a hiding spot and wait for initial encounter with enemy team (return false if no spots are available)

	bool TryToRetreat( float maxRange = 1000.0f, float duration = -1.0f );	///< retreat to a nearby hiding spot, away from enemies

	void Hunt( void );
	bool IsHunting( void ) const;								///< returns true if bot is currently hunting

	void Attack( CCSPlayer *victim );
	void FireWeaponAtEnemy( void );								///< fire our active weapon towards our current enemy
	void StopAttacking( void );
	bool IsAttacking( void ) const;								///< returns true if bot is currently engaging a target

	void MoveTo( const Vector &pos, RouteType route = SAFEST_ROUTE );	///< move to potentially distant position
	bool IsMovingTo( void ) const;								///< return true if we are in the MoveTo state

	void PlantBomb( void );

	void FetchBomb( void );										///< bomb has been dropped - go get it
	bool NoticeLooseBomb( void ) const;							///< return true if we noticed the bomb on the ground or on radar
	bool CanSeeLooseBomb( void ) const;							///< return true if we directly see the loose bomb

	void DefuseBomb( void );

	void PickupHostage( CBaseEntity *entity );
	bool IsPickingupHostage( void ) const;

	bool IsDefusingBomb( void ) const;							///< returns true if bot is currently defusing the bomb
	bool CanSeePlantedBomb( void ) const;						///< return true if we directly see the planted bomb

	void EscapeFromBomb( void );
	bool IsEscapingFromBomb( void ) const;						///< return true if we are escaping from the bomb

	void EscapeFromFlames( void );
	bool IsEscapingFromFlames( void ) const;					///< return true if we are escaping from a field of flames

	void RescueHostages( void );								///< begin process of rescuing hostages

	void UseEntity( CBaseEntity *entity );						///< use the entity

	void OpenDoor( CBaseEntity *door );							///< open the door (assumes we are right in front of it)
	bool IsOpeningDoor( void ) const;							///< return true if we are in the process of opening a door

	void Buy( void );											///< enter the buy state
	bool IsBuying( void ) const;

	void Panic( void );											///< look around in panic
	bool IsPanicking( void ) const;								///< return true if bot is panicked
	void StopPanicking( void );									///< end our panic
	void UpdatePanicLookAround( void );							///< do panic behavior

	void TryToJoinTeam( int team );								///< try to join the given team

	void Follow( CCSPlayer *player );							///< begin following given Player
	void ContinueFollowing( void );								///< continue following our leader after finishing what we were doing
	void StopFollowing( void );									///< stop following
	bool IsFollowing( void ) const;								///< return true if we are following someone (not necessarily in the follow state)
	CCSPlayer *GetFollowLeader( void ) const;					///< return the leader we are following
	float GetFollowDuration( void ) const;						///< return how long we've been following our leader
	bool CanAutoFollow( void ) const;							///< return true if we can auto-follow

	bool IsNotMoving( float minDuration = 0.0f ) const;			///< return true if we are currently standing still and have been for minDuration

	void AimAtEnemy( void );									///< point our weapon towards our enemy
	void StopAiming( void );									///< stop aiming at enemy
	bool IsAimingAtEnemy( void ) const;							///< returns true if we are trying to aim at an enemy

	float GetStateTimestamp( void ) const;						///< get time current state was entered

	bool IsDoingScenario( void ) const;							///< return true if we will do scenario-related tasks

	//- scenario / gamestate -----------------------------------------------------------------------------------------
	CSGameState *GetGameState( void );							///< return an interface to this bot's gamestate
	const CSGameState *GetGameState( void ) const;				///< return an interface to this bot's gamestate

	bool IsAtBombsite( void );									///< return true if we are in a bomb planting zone
	bool GuardRandomZone( float range = 500.0f );				///< pick a random zone and hide near it

	bool IsBusy( void ) const;									///< return true if we are busy doing something important

	//- high-level tasks ---------------------------------------------------------------------------------------------
	enum TaskType
	{
		SEEK_AND_DESTROY,
		PLANT_BOMB,
		FIND_TICKING_BOMB,
		DEFUSE_BOMB,
		GUARD_TICKING_BOMB,
		GUARD_BOMB_DEFUSER,
		GUARD_LOOSE_BOMB,
		GUARD_BOMB_ZONE,
		GUARD_INITIAL_ENCOUNTER,
		ESCAPE_FROM_BOMB,
		HOLD_POSITION,
		FOLLOW,
		VIP_ESCAPE,
		GUARD_VIP_ESCAPE_ZONE,
		COLLECT_HOSTAGES,
		RESCUE_HOSTAGES,
		GUARD_HOSTAGES,
		GUARD_HOSTAGE_RESCUE_ZONE,
		MOVE_TO_LAST_KNOWN_ENEMY_POSITION,
		MOVE_TO_SNIPER_SPOT,
		SNIPING,
		ESCAPE_FROM_FLAMES,

		NUM_TASKS
	};
	void SetTask( TaskType task, CBaseEntity *entity = nullptr );	///< set our current "task"
	TaskType GetTask( void ) const;
	CBaseEntity *GetTaskEntity( void );
	const char *GetTaskName( void ) const;						///< return string describing current task

	// You probably never want to call these on CS bots.
	CBaseEntity		*GetEnemy_Impl( void )  { contract_assert( 0 ); return nullptr; }
	CBaseEntity		*GetEnemy_Impl( void ) const  { contract_assert( 0 ); return nullptr; }

	//- behavior modifiers ------------------------------------------------------------------------------------------
	enum DispositionType
	{
		ENGAGE_AND_INVESTIGATE,								///< engage enemies on sight and investigate enemy noises
		OPPORTUNITY_FIRE,									///< engage enemies on sight, but only look towards enemy noises, dont investigate
		SELF_DEFENSE,										///< only engage if fired on, or very close to enemy
		IGNORE_ENEMIES,										///< ignore all enemies - useful for ducking around corners, running away, etc

		NUM_DISPOSITIONS
	};
	void SetDisposition( DispositionType disposition );		///< define how we react to enemies
	DispositionType GetDisposition( void ) const;
	const char *GetDispositionName( void ) const;			///< return string describing current disposition

	void IgnoreEnemies( float duration );					///< ignore enemies for a short duration

	enum MoraleType
	{
		TERRIBLE = -3,
		BAD = -2,
		NEGATIVE = -1,
		NEUTRAL = 0,
		POSITIVE = 1,
		GOOD = 2,
		EXCELLENT = 3,
	};
	MoraleType GetMorale( void ) const;
	const char *GetMoraleName( void ) const;				///< return string describing current morale
	void IncreaseMorale( void );
	void DecreaseMorale( void );

	void Surprise( float duration );						///< become "surprised" - can't attack
	bool IsSurprised( void ) const;							///< return true if we are "surprised"

	//- listening for noises ----------------------------------------------------------------------------------------
	bool IsNoiseHeard( void ) const;							///< return true if we have heard a noise
	bool HeardInterestingNoise( void );							///< return true if we heard an enemy noise worth checking in to

	float GetNoiseInvestigateChance( void ) const;

	void InvestigateNoise( void );								///< investigate recent enemy noise
	bool IsInvestigatingNoise( void ) const;					///< return true if we are investigating a noise
	const Vector *GetNoisePosition( void ) const;				///< return position of last heard noise, or NULL if none heard
	CNavArea *GetNoiseArea( void ) const;						///< return area where noise was heard
	void ForgetNoise( void );									///< clear the last heard noise
	bool CanSeeNoisePosition( void ) const;						///< return true if we directly see where we think the noise came from
	float GetNoiseRange( void ) const;							///< return approximate distance to last noise heard

	bool CanHearNearbyEnemyGunfire( float range = -1.0f ) const;///< return true if we hear nearby threatening enemy gunfire within given range (-1 == infinite)
	PriorityType GetNoisePriority( void ) const;				///< return priority of last heard noise

	//- radio and chatter--------------------------------------------------------------------------------------------
	void SendRadioMessage( RadioType event );					///< send a radio message
	void SpeakAudio( const char *voiceFilename, float duration, int pitch );	///< send voice chatter
	bool SpeakAudioResponseRules( const char *pConcept, AI_CriteriaSet *criteria, float duration );	///< send voice chatter through response rules system
	BotChatterInterface *GetChatter( void );					///< return an interface to this bot's chatter system
	bool RespondToHelpRequest( CCSPlayer *player, Place place, float maxRange = -1.0f );	///< decide if we should move to help the player, return true if we will
	bool IsUsingVoice() const;									///< new-style "voice" chatter gets voice feedback

	//- enemies ------------------------------------------------------------------------------------------------------
	// BOTPORT: GetEnemy() collides with GetEnemy() in CBaseEntity - need to use different nomenclature
	void SetBotEnemy( CCSPlayer *enemy );						///< set given player as our current enemy
	CCSPlayer *GetBotEnemy( void ) const;
	int GetNearbyEnemyCount( void ) const;						///< return max number of nearby enemies we've seen recently
	unsigned int GetEnemyPlace( void ) const;					///< return location where we see the majority of our enemies
	bool CanSeeBomber( void ) const;							///< return true if we can see the bomb carrier
	CCSPlayer *GetBomber( void ) const;

	int GetNearbyFriendCount( void ) const;						///< return number of nearby teammates
	CCSPlayer *GetClosestVisibleFriend( void ) const;			///< return the closest friend that we can see
	CCSPlayer *GetClosestVisibleHumanFriend( void ) const;		///< return the closest human friend that we can see

	bool IsOutnumbered( void ) const;							///< return true if we are outnumbered by enemies
	int OutnumberedCount( void ) const;							///< return number of enemies we are outnumbered by

	CCSPlayer *GetImportantEnemy( bool checkVisibility = false ) const;	///< return the closest "important" enemy for the given scenario (bomb carrier, VIP, hostage escorter)

	void UpdateReactionQueue( void );							///< update our reaction time queue
	CCSPlayer *GetRecognizedEnemy( void );						///< return the most dangerous threat we are "conscious" of
	bool IsRecognizedEnemyReloading( void );					///< return true if the enemy we are "conscious" of is reloading
	bool IsRecognizedEnemyProtectedByShield( void );			///< return true if the enemy we are "conscious" of is hiding behind a shield
	float GetRangeToNearestRecognizedEnemy( void );				///< return distance to closest enemy we are "conscious" of

	CCSPlayer *GetAttacker( void ) const;						///< return last enemy that hurt us
	float GetTimeSinceAttacked( void ) const;					///< return duration since we were last injured by an attacker
	float GetFirstSawEnemyTimestamp( void ) const;				///< time since we saw any enemies
	float GetLastSawEnemyTimestamp( void ) const;
	float GetTimeSinceLastSawEnemy( void ) const;
	float GetTimeSinceAcquiredCurrentEnemy( void ) const;
	float GetTimeSinceBurnedByFlames( void ) const;
	bool HasNotSeenEnemyForLongTime( void ) const;				///< return true if we haven't seen an enemy for "a long time"
	const Vector &GetLastKnownEnemyPosition( void ) const;
	bool IsEnemyVisible( void ) const;							///< is our current enemy visible
	float GetEnemyDeathTimestamp( void ) const;
	bool IsFriendInLineOfFire( void );							///< return true if a friend is in our weapon's way
	bool IsAwareOfEnemyDeath( void ) const;						///< return true if we *noticed* that our enemy died
	int GetLastVictimID( void ) const;							///< return the ID (entindex) of the last victim we killed, or zero

	bool CanSeeSniper( void ) const;							///< return true if we can see an enemy sniper
	bool HasSeenSniperRecently( void ) const;					///< return true if we have seen a sniper recently

	float GetTravelDistanceToPlayer( CCSPlayer *player ) const;	///< return shortest path travel distance to this player
	bool DidPlayerJustFireWeapon( const CCSPlayer *player ) const;	///< return true if the given player just fired their weapon

	//- navigation --------------------------------------------------------------------------------------------------
	bool HasPath( void ) const;
	void DestroyPath( void );

	float GetFeetZ( void ) const;								///< return Z of bottom of feet

	enum PathResult
	{
		PROGRESSING,		///< we are moving along the path
		END_OF_PATH,		///< we reached the end of the path
		PATH_FAILURE		///< we failed to reach the end of the path
	};
	PathResult UpdatePathMovement( bool allowSpeedChange = true );	///< move along our computed path - if allowSpeedChange is true, bot will walk when near goal to ensure accuracy

	//bool AStarSearch( CNavArea *startArea, CNavArea *goalArea );	///< find shortest path from startArea to goalArea - don't actually buid the path
	bool ComputePath( const Vector &goal, RouteType route = SAFEST_ROUTE );	///< compute path to goal position
	bool StayOnNavMesh( void );
	const Vector &GetPathEndpoint( void ) const;					///< return final position of our current path
	float GetPathDistanceRemaining( void ) const;					///< return estimated distance left to travel along path
	void ResetStuckMonitor( void );
	bool IsAreaVisible( const CNavArea *area ) const;				///< is any portion of the area visible to this bot
	const Vector &GetPathPosition( int index ) const;
	bool GetSimpleGroundHeightWithFloor( const Vector &pos, float *height, Vector *normal = nullptr );	///< find "simple" ground height, treating current nav area as part of the floor
	void BreakablesCheck( void );
	void DoorCheck( void );											///< Check for any doors along our path that need opening

	void PushawayTouch_Impl( CBaseEntity *pOther );

	Place GetPlace( void ) const;									///< get our current radio chatter place

	bool IsUsingLadder( void ) const;								///< returns true if we are in the process of negotiating a ladder
	void GetOffLadder( void );										///< immediately jump off of our ladder, if we're on one

	void SetGoalEntity( CBaseEntity *entity );
	CBaseEntity *GetGoalEntity( void );

	bool IsNearJump( void ) const;									///< return true if nearing a jump in the path
	float GetApproximateFallDamage( float height ) const;			///< return how much damage will will take from the given fall height

	void ForceRun( float duration );								///< force the bot to run if it moves for the given duration
	bool IsRunning_Impl( void ) const;

	void Wait( float duration );									///< wait where we are for the given duration
	bool IsWaiting( void ) const;									///< return true if we are waiting
	void StopWaiting( void );										///< stop waiting

	void Wiggle( void );											///< random movement, for getting un-stuck

	bool IsFriendInTheWay( const Vector &goalPos );					///< return true if a friend is between us and the given position
	void FeelerReflexAdjustment( Vector *goalPosition );			///< do reflex avoidance movements if our "feelers" are touched

	bool HasVisitedEnemySpawn( void ) const;						///< return true if we have visited enemy spawn at least once
	bool IsAtEnemySpawn( void ) const;								///< return true if we are at the/an enemy spawn right now

	//- looking around ----------------------------------------------------------------------------------------------

	// BOTPORT: EVIL VILE HACK - why is EyePosition() not const?!?!?
	const Vector &EyePositionConst( void ) const;

	void SetLookAngles( float yaw, float pitch );					///< set our desired look angles
	void UpdateLookAngles( void );									///< move actual view angles towards desired ones
	void UpdateLookAround( bool updateNow = false );				///< update "looking around" mechanism
	void InhibitLookAround( float duration );						///< block all "look at" and "looking around" behavior for given duration - just look ahead

	/// @todo Clean up notion of "forward angle" and "look ahead angle"
	void SetForwardAngle( float angle );							///< define our forward facing
	void SetLookAheadAngle( float angle );							///< define default look ahead angle

	/// look at the given point in space for the given duration (-1 means forever)
	void SetLookAt( const char *desc, const Vector &pos, PriorityType pri, float duration = -1.0f, bool clearIfClose = false, float angleTolerance = 5.0f, bool attack = false );
	void ClearLookAt( void );										///< stop looking at a point in space and just look ahead
	bool IsLookingAtSpot( PriorityType pri = PRIORITY_LOW ) const;	///< return true if we are looking at spot with equal or higher priority
	bool IsViewMoving( float angleVelThreshold = 1.0f ) const;		///< returns true if bot's view angles are rotating (not still)
	bool HasViewBeenSteady( float duration ) const;					///< how long has our view been "steady" (ie: not moving) for given duration

	bool HasLookAtTarget( void ) const;								///< return true if we are in the process of looking at a target

	enum VisiblePartType
	{
		NONE		= 0x00,
		GUT			= 0x01,
		HEAD		= 0x02,
		LEFT_SIDE	= 0x04,			///< the left side of the object from our point of view (not their left side)
		RIGHT_SIDE	= 0x08,			///< the right side of the object from our point of view (not their right side)
		FEET		= 0x10
	};

	bool IsVisible( const Vector &pos, bool testFOV = false, const CBaseEntity *ignore = nullptr ) const;	///< return true if we can see the point
	bool IsVisible( CCSPlayer *player, bool testFOV = false, unsigned char *visParts = nullptr ) const;	///< return true if we can see any part of the player

	bool IsBeyondBotMaxVisionDistance( const Vector &vecTargetPosition ) const;

	bool IsNoticable( const CCSPlayer *player, unsigned char visibleParts ) const;	///< return true if we "notice" given player

	bool IsEnemyPartVisible( VisiblePartType part ) const;			///< if enemy is visible, return the part we see for our current enemy
	const Vector &GetPartPosition( CCSPlayer *player, VisiblePartType part ) const;	///< return world space position of given part on player

	float ComputeWeaponSightRange( void );							///< return line-of-sight distance to obstacle along weapon fire ray

	bool IsAnyVisibleEnemyLookingAtMe( bool testFOV = false ) const;///< return true if any enemy I have LOS to is looking directly at me

	bool IsSignificantlyCloser( const CCSPlayer *testPlayer, const CCSPlayer *referencePlayer ) const;	///< return true if testPlayer is significantly closer than referencePlayer

	//- approach points ---------------------------------------------------------------------------------------------
	void ComputeApproachPoints( void );								///< determine the set of "approach points" representing where the enemy can enter this region
	void UpdateApproachPoints( void );								///< recompute the approach point set if we have moved far enough to invalidate the current ones
	void ClearApproachPoints( void );
	void DrawApproachPoints( void ) const;							///< for debugging
	float GetHidingSpotCheckTimestamp( HidingSpot *spot ) const;	///< return time when given spot was last checked
	void SetHidingSpotCheckTimestamp( HidingSpot *spot );			///< set the timestamp of the given spot to now

	const CNavArea *GetInitialEncounterArea( void ) const;			///< return area where we think we will first meet the enemy
	void SetInitialEncounterArea( const CNavArea *area );

	//- weapon query and equip --------------------------------------------------------------------------------------
	void EquipBestWeapon( bool mustEquip = false );					///< equip the best weapon we are carrying that has ammo
	void EquipPistol( void );										///< equip our pistol
	void EquipKnife( void );										///< equip the knife

	bool EquipGrenade( bool noSmoke = false );						///< equip a grenade, return false if we cant

	bool IsUsingKnife( void ) const;								///< returns true if we have knife equipped
	bool IsUsingPistol( void ) const;								///< returns true if we have pistol equipped
	bool IsUsingGrenade( void ) const;								///< returns true if we have grenade equipped
	bool IsUsingSniperRifle( void ) const;							///< returns true if using a "sniper" rifle
	bool IsUsing( CSWeaponID weapon ) const;						///< returns true if using the specific weapon
	bool IsSniper( void ) const;									///< return true if we have a sniper rifle in our inventory
	bool IsSniping( void ) const;									///< return true if we are actively sniping (moving to sniper spot or settled in)
	bool IsUsingShotgun( void ) const;								///< returns true if using a shotgun
	bool IsUsingMachinegun( void ) const;							///< returns true if using the big 'ol machinegun
	void ThrowGrenade( const Vector &target );						///< begin the process of throwing the grenade
	bool IsThrowingGrenade( void ) const;							///< return true if we are in the process of throwing a grenade
	bool HasGrenade( void ) const;									///< return true if we have a grenade in our inventory
	void AvoidEnemyGrenades( void );								///< react to enemy grenades we see
	bool IsAvoidingGrenade( void ) const;							///< return true if we are in the act of avoiding a grenade
	bool DoesActiveWeaponHaveRemoveableSilencer( void ) const;		///< returns true if we are using a weapon with a removable silencer
	bool CanActiveWeaponFire( void ) const;							///< returns true if our current weapon can attack
	CWeaponCSBase *GetActiveCSWeapon( void ) const;					///< get our current Counter-Strike weapon

	void GiveWeapon( const char *weaponAlias );						///< Debug command to give a named weapon

	void PrimaryAttack( void );								///< presses the fire button, unless we're holding a pistol that can't fire yet (so we can just always call PrimaryAttack())

	enum ZoomType { NO_ZOOM, LOW_ZOOM, HIGH_ZOOM };
	ZoomType GetZoomLevel( void );									///< return the current zoom level of our weapon

	bool AdjustZoom( float range );									///< change our zoom level to be appropriate for the given range
	bool IsWaitingForZoom( void ) const;							///< return true if we are reacquiring after our zoom

	bool IsPrimaryWeaponEmpty( void ) const;						///< return true if primary weapon doesn't exist or is totally out of ammo
	bool IsPistolEmpty( void ) const;								///< return true if pistol doesn't exist or is totally out of ammo

	int GetHostageEscortCount( void ) const;						///< return the number of hostages following me
	void IncreaseHostageEscortCount( void );
	float GetRangeToFarthestEscortedHostage( void ) const;			///< return euclidean distance to farthest escorted hostage
	void ResetWaitForHostagePatience( void );

	//------------------------------------------------------------------------------------
	// Event hooks
	//

	/// invoked when injured by something (EXTEND) - returns the amount of damage inflicted
	int OnTakeDamage_Impl( const CTakeDamageInfo &info );

	/// invoked when killed (EXTEND)
	void Event_Killed_Impl( const CTakeDamageInfo &info );

	bool BumpWeapon_Impl( CBaseCombatWeapon *pWeapon );		///< invoked when in contact with a CWeaponBox

	/// invoked when event occurs in the game (some events have NULL entity)
	void OnPlayerFootstep( IGameEvent *event );
	void OnPlayerRadio( IGameEvent *event );
	void OnPlayerDeath( IGameEvent *event );
	void OnPlayerFallDamage( IGameEvent *event );

	void OnBombPickedUp( IGameEvent *event );
	void OnBombPlanted( IGameEvent *event );
	void OnBombBeep( IGameEvent *event );
	void OnBombDefuseBegin( IGameEvent *event );
	void OnBombDefused( IGameEvent *event );
	void OnBombDefuseAbort( IGameEvent *event );
	void OnBombExploded( IGameEvent *event );

	void OnRoundEnd( IGameEvent *event );
	void OnRoundStart( IGameEvent *event );

	void OnDoorMoving( IGameEvent *event );

	void OnBreakProp( IGameEvent *event );
	void OnBreakBreakable( IGameEvent *event );

	void OnHostageFollows( IGameEvent *event );
	void OnHostageRescuedAll( IGameEvent *event );

	void OnWeaponFire( IGameEvent *event );
	void OnWeaponFireOnEmpty( IGameEvent *event );
	void OnWeaponReload( IGameEvent *event );
	void OnWeaponZoom( IGameEvent *event );

	void OnBulletImpact( IGameEvent *event );

	void OnHEGrenadeDetonate( IGameEvent *event );
	void OnFlashbangDetonate( IGameEvent *event );
	void OnSmokeGrenadeDetonate( IGameEvent *event );
	void OnMolotovDetonate( IGameEvent *event );
	void OnDecoyDetonate( IGameEvent *event );
	void OnDecoyFiring( IGameEvent *event );
	void OnGrenadeBounce( IGameEvent *event );

	void OnNavBlocked( IGameEvent *event );

	void OnEnteredNavArea( CNavArea *newArea );						///< invoked when bot enters a nav area

	void OnAudibleEvent( IGameEvent *event, CBasePlayer *player, float range, PriorityType priority, bool isHostile, bool isFootstep = false, const Vector *actualOrigin = nullptr );	///< Checks if the bot can hear the event

	void SetLastCoopSpawnPoint( SpawnPointCoopEnemy *spawn );
	SpawnPointCoopEnemy *GetLastCoopSpawnPoint( void ) const;
	CHandle< SpawnPointCoopEnemy > m_lastCoopSpawnPoint;				/// the last spawn point entity that we spawned from

protected:

	float SlowNoise( float fTau ) const;

	BotProfile *m_pLocalProfile;										///< local profile of the bot - can change over time due to dynamic bot difficulty changes

private:
	friend class CCSBotManager;

	/// @todo Get rid of these
	friend class AttackState;
	friend class BuyState;

	// BOTPORT: Remove this vile hack
	Vector m_eyePosition;

	void ResetValues( void );										///< reset internal data to initial state
	void BotDeathThink( void );

	char m_name[64];												///< copied from STRING(pev->netname) for debugging
	void DebugDisplay( void ) const;								///< render bot debug info

	//- behavior properties ------------------------------------------------------------------------------------------
	float m_combatRange;											///< desired distance between us and them during gunplay
	mutable bool m_isRogue;											///< if true, the bot is a "rogue" and listens to no-one
	mutable CountdownTimer m_rogueTimer;
	MoraleType m_morale;											///< our current morale, based on our win/loss history
	bool m_diedLastRound;											///< true if we died last round
	float m_safeTime;												///< duration at the beginning of the round where we feel "safe"
	bool m_wasSafe;													///< true if we were in the safe time last update
	void AdjustSafeTime( void );									///< called when enemy seen to adjust safe time for this round
	NavRelativeDirType m_blindMoveDir;								///< which way to move when we're blind
	bool m_blindFire;												///< if true, fire weapon while blinded
	CountdownTimer m_surpriseTimer;									///< when we were surprised

	bool m_isFollowing;												///< true if we are following someone
	CHandle< CCSPlayer > m_leader;									///< the ID of who we are following
	float m_followTimestamp;										///< when we started following
	float m_allowAutoFollowTime;									///< time when we can auto follow

	CountdownTimer m_hurryTimer;									///< if valid, bot is in a hurry
	CountdownTimer m_alertTimer;									///< if valid, bot is alert
	CountdownTimer m_sneakTimer;									///< if valid, bot is sneaking
	CountdownTimer m_panicTimer;									///< if valid, bot is panicking

	// instances of each possible behavior state, to avoid dynamic memory allocation during runtime
	IdleState				m_idleState;
	HuntState				m_huntState;
	AttackState				m_attackState;
	InvestigateNoiseState	m_investigateNoiseState;
	BuyState				m_buyState;
	MoveToState				m_moveToState;
	FetchBombState			m_fetchBombState;
	PlantBombState			m_plantBombState;
	DefuseBombState			m_defuseBombState;
	PickupHostageState		m_pickupHostageState;
	HideState				m_hideState;
	EscapeFromBombState		m_escapeFromBombState;
	FollowState				m_followState;
	UseEntityState			m_useEntityState;
	OpenDoorState			m_openDoorState;
	EscapeFromFlamesState	m_escapeFromFlamesState;

	/// @todo Allow multiple simultaneous state machines (look around, etc)
	void SetState( BotState *state );								///< set the current behavior state
	BotState *m_state;												///< current behavior state
	float m_stateTimestamp;											///< time state was entered
	bool m_isAttacking;												///< if true, special Attack state is overriding the state machine
	bool m_isOpeningDoor;											///< if true, special OpenDoor state is overriding the state machine

	TaskType m_task;												///< our current task
	EHANDLE m_taskEntity;											///< an entity used for our task

	//- navigation ---------------------------------------------------------------------------------------------------
	Vector m_goalPosition;
	EHANDLE m_goalEntity;
	void MoveTowardsPosition( const Vector &pos );					///< move towards position, independant of view angle
	void MoveAwayFromPosition( const Vector &pos );					///< move away from position, independant of view angle
	void StrafeAwayFromPosition( const Vector &pos );				///< strafe (sidestep) away from position, independant of view angle
	void StuckCheck( void );										///< check if we have become stuck
	CNavArea *m_currentArea;										///< the nav area we are standing on
	CNavArea *m_lastKnownArea;										///< the last area we were in
	EHANDLE m_avoid;												///< higher priority player we need to make way for
	float m_avoidTimestamp;
	bool m_isStopping;												///< true if we're trying to stop because we entered a 'stop' nav area
	bool m_hasVisitedEnemySpawn;									///< true if we have been at the enemy spawn
	IntervalTimer m_stillTimer;										///< how long we have been not moving
	void CoopUpdateChecks( void );									///< checks needed for coop

	//- path navigation data ----------------------------------------------------------------------------------------
	enum { MAX_PATH_LENGTH = 256 };
	struct ConnectInfo
	{
		CNavArea *area;												///< the area along the path
		NavTraverseType how;										///< how to enter this area from the previous one
		Vector pos;													///< our movement goal position at this point in the path
		const CNavLadder *ladder;									///< if "how" refers to a ladder, this is it
	}
	m_path[ MAX_PATH_LENGTH ];
	int m_pathLength;
	int m_pathIndex;												///< index of next area on path
	float m_areaEnteredTimestamp;
	void BuildTrivialPath( const Vector &goal );					///< build trivial path to goal, assuming we are already in the same area

	CountdownTimer m_repathTimer;									///< must have elapsed before bot can pathfind again

	bool ComputePathPositions( void );								///< determine actual path positions bot will move between along the path
	void SetupLadderMovement( void );
	void SetPathIndex( int index );									///< set the current index along the path
	void DrawPath( void );
	int FindOurPositionOnPath( Vector *close, bool local = false ) const;	///< compute the closest point to our current position on our path
	int FindPathPoint( float aheadRange, Vector *point, int *prevIndex = nullptr );	///< compute a point a fixed distance ahead along our path.
	bool FindClosestPointOnPath( const Vector &pos, int startIndex, int endIndex, Vector *close ) const;	///< compute closest point on path to given point
	bool IsStraightLinePathWalkable( const Vector &goal ) const;	///< test for un-jumpable height change, or unrecoverable fall
	void ComputeLadderAngles( float *yaw, float *pitch );			///< computes ideal yaw/pitch for traversing the current ladder on our path

	mutable CountdownTimer m_avoidFriendTimer;						///< used to throttle how often we check for friends in our path
	mutable bool m_isFriendInTheWay;								///< true if a friend is blocking our path
	CountdownTimer m_politeTimer;									///< we'll wait for friend to move until this runs out
	bool m_isWaitingBehindFriend;									///< true if we are waiting for a friend to move

	bool DiscontinuityJump( float ground, bool onlyJumpDown = false, bool mustJump = false ); ///< check if we need to jump due to height change

	enum LadderNavState
	{
		APPROACH_ASCENDING_LADDER,									///< prepare to scale a ladder
		APPROACH_DESCENDING_LADDER,									///< prepare to go down ladder
		FACE_ASCENDING_LADDER,
		FACE_DESCENDING_LADDER,
		MOUNT_ASCENDING_LADDER,										///< move toward ladder until "on" it
		MOUNT_DESCENDING_LADDER,									///< move toward ladder until "on" it
		ASCEND_LADDER,												///< go up the ladder
		DESCEND_LADDER,												///< go down the ladder
		DISMOUNT_ASCENDING_LADDER,									///< get off of the ladder
		DISMOUNT_DESCENDING_LADDER,									///< get off of the ladder
		MOVE_TO_DESTINATION,										///< dismount ladder and move to destination area
	}
	m_pathLadderState;
	bool m_pathLadderFaceIn;										///< if true, face towards ladder, otherwise face away
	const CNavLadder *m_pathLadder;									///< the ladder we need to use to reach the next area
	bool UpdateLadderMovement( void );								///< called by UpdatePathMovement()
	NavRelativeDirType m_pathLadderDismountDir;						///< which way to dismount
	float m_pathLadderDismountTimestamp;							///< time when dismount started
	float m_pathLadderEnd;											///< if ascending, z of top, if descending z of bottom
	void ComputeLadderEndpoint( bool ascending );
	float m_pathLadderTimestamp;									///< time when we started using ladder - for timeout check

	CountdownTimer m_mustRunTimer;									///< if nonzero, bot cannot walk
	CountdownTimer m_waitTimer;										///< if nonzero, we are waiting where we are

	void UpdateTravelDistanceToAllPlayers( void );					///< periodically compute shortest path distance to each player
	CountdownTimer m_updateTravelDistanceTimer;						///< for throttling travel distance computations
	float m_playerTravelDistance[ MAX_PLAYERS ];					///< current distance from this bot to each player
	unsigned char m_travelDistancePhase;							///< a counter for optimizing when to compute travel distance

	//- game scenario mechanisms -------------------------------------------------------------------------------------
	CSGameState m_gameState;										///< our current knowledge about the state of the scenario

	byte m_hostageEscortCount;										///< the number of hostages we're currently escorting
	void UpdateHostageEscortCount( void );							///< periodic check of hostage count in case we lost some
	float m_hostageEscortCountTimestamp;

	int m_desiredTeam;												///< the team we want to be on
	bool m_hasJoined;												///< true if bot has actually joined the game

	bool m_isWaitingForHostage;
	CountdownTimer m_inhibitWaitingForHostageTimer;					///< if active, inhibits us waiting for lagging hostages
	CountdownTimer m_waitForHostageTimer;							///< stops us waiting too long

	//- listening mechanism ------------------------------------------------------------------------------------------
	Vector m_noisePosition;											///< position we last heard non-friendly noise
	float m_noiseTravelDistance;									///< the travel distance to the noise
	float m_noiseTimestamp;											///< when we heard it (can get zeroed)
	CNavArea *m_noiseArea;											///< the nav area containing the noise
	PriorityType m_noisePriority;									///< priority of currently heard noise
	bool UpdateLookAtNoise( void );									///< return true if we decided to look towards the most recent noise source
	CountdownTimer m_noiseBendTimer;								///< for throttling how often we bend our line of sight to the noise location
	Vector m_bentNoisePosition;										///< the last computed bent line of sight
	bool m_bendNoisePositionValid;

	//- "looking around" mechanism -----------------------------------------------------------------------------------
	float m_lookAroundStateTimestamp;								///< time of next state change
	float m_lookAheadAngle;											///< our desired forward look angle
	float m_forwardAngle;											///< our current forward facing direction
	float m_inhibitLookAroundTimestamp;								///< time when we can look around again

	enum LookAtSpotState
	{
		NOT_LOOKING_AT_SPOT,			///< not currently looking at a point in space
		LOOK_TOWARDS_SPOT,				///< in the process of aiming at m_lookAtSpot
		LOOK_AT_SPOT,					///< looking at m_lookAtSpot
		NUM_LOOK_AT_SPOT_STATES
	}
	m_lookAtSpotState;
	Vector m_lookAtSpot;											///< the spot we're currently looking at
	PriorityType m_lookAtSpotPriority;
	float m_lookAtSpotDuration;										///< how long we need to look at the spot
	float m_lookAtSpotTimestamp;									///< when we actually began looking at the spot
	float m_lookAtSpotAngleTolerance;								///< how exactly we must look at the spot
	bool m_lookAtSpotClearIfClose;									///< if true, the look at spot is cleared if it gets close to us
	bool m_lookAtSpotAttack;										///< if true, the look at spot should be attacked
	const char *m_lookAtDesc;										///< for debugging
	void UpdateLookAt( void );
	void UpdatePeripheralVision();									///< update enounter spot timestamps, etc
	float m_peripheralTimestamp;

	enum { MAX_APPROACH_POINTS = 16 };
	struct ApproachPoint
	{
		Vector m_pos;
		CNavArea *m_area;
	};

	ApproachPoint m_approachPoint[ MAX_APPROACH_POINTS ];
	unsigned char m_approachPointCount;
	Vector m_approachPointViewPosition;								///< the position used when computing current approachPoint set

	CBaseEntity * FindEntitiesOnPath( float distance, CPushAwayEnumerator *enumerator, bool checkStuck );

	IntervalTimer m_viewSteadyTimer;								///< how long has our view been "steady" (ie: not moving)

	bool BendLineOfSight( const Vector &eye, const Vector &target, Vector *bend, float angleLimit = 135.0f ) const;		///< "bend" our line of sight until we can see the target point. Return bend point, false if cant bend.
	bool FindApproachPointNearestPath( Vector *pos );				///< find the approach point that is nearest to our current path, ahead of us
	bool FindGrenadeTossPathTarget( Vector *pos );					///< find spot to throw grenade ahead of us and "around the corner" along our path
	enum GrenadeTossState
	{
		NOT_THROWING,				///< not yet throwing
		START_THROW,				///< lining up throw
		THROW_LINED_UP,				///< pause for a moment when on-line
		FINISH_THROW,				///< throwing
	};
	GrenadeTossState m_grenadeTossState;
	CountdownTimer m_tossGrenadeTimer;								///< timeout timer for grenade tossing
	const CNavArea *m_initialEncounterArea;							///< area where we think we will initially encounter the enemy
	void LookForGrenadeTargets( void );								///< look for grenade throw targets and throw our grenade at them
	void UpdateGrenadeThrow( void );								///< process grenade throwing
	CountdownTimer m_isAvoidingGrenade;								///< if nonzero we are in the act of avoiding a grenade

	SpotEncounter *m_spotEncounter;									///< the spots we will encounter as we move thru our current area
	float m_spotCheckTimestamp;										///< when to check next encounter spot

	/// @todo Add timestamp for each possible client to hiding spots
	enum { MAX_CHECKED_SPOTS = 64 };
	struct HidingSpotCheckInfo
	{
		HidingSpot *spot;
		float timestamp;
	}
	m_checkedHidingSpot[ MAX_CHECKED_SPOTS ];
	int m_checkedHidingSpotCount;

	//- view angle mechanism -----------------------------------------------------------------------------------------
	float m_lookPitch;												///< our desired look pitch angle
	float m_lookPitchVel;
	float m_lookYaw;												///< our desired look yaw angle
	float m_lookYawVel;

	//- aim angle mechanism -----------------------------------------------------------------------------------------
	void PickNewAimSpot();											///< set the current aim offset
	void UpdateAimPrediction( void );								///< wiggle aim based on aim error term
	Vector m_targetSpot;											///< the spot we currently wish to fire at
	Vector m_targetSpotVelocity;									///< the spot we currently wish to fire at
	Vector m_targetSpotPredicted;									///< the spot we currently wish to fire at
	QAngle m_aimError;
	QAngle m_aimGoal;
	float m_targetSpotTime;
	float m_aimFocus;												///< radius of aim focus
	float m_aimFocusInterval;										///< time interval of current offset adjustment (can be random)
	float m_aimFocusNextUpdate;										///< time of next offset adjustment

	struct PartInfo
	{
		Vector m_headPos;											///< current head position
		Vector m_gutPos;											///< current gut position
		Vector m_feetPos;											///< current feet position
		Vector m_leftSidePos;										///< current left side position
		Vector m_rightSidePos;										///< current right side position
		int m_validFrame;											///< frame of last computation (for lazy evaluation)
	};
	static PartInfo m_partInfo[ MAX_PLAYERS ];						///< part positions for each player
	void ComputePartPositions( CCSPlayer *player );					///< compute part positions from bone location

	//- attack state data --------------------------------------------------------------------------------------------
	DispositionType m_disposition;									///< how we will react to enemies
	CountdownTimer m_ignoreEnemiesTimer;							///< how long will we ignore enemies
	mutable CHandle< CCSPlayer > m_enemy;							///< our current enemy
	bool m_isEnemyVisible;											///< result of last visibility test on enemy
	unsigned char m_visibleEnemyParts;								///< which parts of the visible enemy do we see
	Vector m_lastEnemyPosition;										///< last place we saw the enemy
	float m_lastSawEnemyTimestamp;
	float m_firstSawEnemyTimestamp;
	float m_currentEnemyAcquireTimestamp;
	float m_enemyDeathTimestamp;									///< if m_enemy is dead, this is when he died
	float m_friendDeathTimestamp;									///< time since we saw a friend die
	bool m_isLastEnemyDead;											///< true if we killed or saw our last enemy die
	int m_nearbyEnemyCount;											///< max number of enemies we've seen recently
	unsigned int m_enemyPlace;										///< the location where we saw most of our enemies

	struct WatchInfo
	{
		float timestamp;											///< time we last saw this player, zero if never seen
		bool isEnemy;
	}
	m_watchInfo[ MAX_PLAYERS ];
	mutable CHandle< CCSPlayer > m_bomber;							///< points to bomber if we can see him

	int m_nearbyFriendCount;										///< number of nearby teammates
	mutable CHandle< CCSPlayer > m_closestVisibleFriend;			///< the closest friend we can see
	mutable CHandle< CCSPlayer > m_closestVisibleHumanFriend;		///< the closest human friend we can see

	IntervalTimer m_attentionInterval;								///< time between attention checks

	mutable CHandle< CCSPlayer > m_attacker;						///< last enemy that hurt us (may not be same as m_enemy)
	float m_attackedTimestamp;										///< when we were hurt by the m_attacker
	IntervalTimer m_burnedByFlamesTimer;

	int m_lastVictimID;												///< the entindex of the last victim we killed, or zero
	bool m_isAimingAtEnemy;											///< if true, we are trying to aim at our enemy
	bool m_isRapidFiring;											///< if true, RunUpkeep() will toggle our primary attack as fast as it can
	IntervalTimer m_equipTimer;										///< how long have we had our current weapon equipped
	CountdownTimer m_zoomTimer;										///< for delaying firing immediately after zoom
	bool DoEquip( CWeaponCSBase *gun );								///< equip the given item

	void ReloadCheck( void );										///< reload our weapon if we must
	void SilencerCheck( void );										///< use silencer

	float m_fireWeaponTimestamp;

	// sleeping
	bool m_bIsSleeping;

	bool m_isEnemySniperVisible;									///< do we see an enemy sniper right now
	CountdownTimer m_sawEnemySniperTimer;							///< tracking time since saw enemy sniper

	//- reaction time system -----------------------------------------------------------------------------------------
	enum { MAX_ENEMY_QUEUE = 20 };
	struct ReactionState
	{
		// NOTE: player position & orientation is not currently stored separately
		CHandle<CCSPlayer> player;
		bool isReloading;
		bool isProtectedByShield;
	}
	m_enemyQueue[ MAX_ENEMY_QUEUE ];								///< round-robin queue for simulating reaction times
	byte m_enemyQueueIndex;
	byte m_enemyQueueCount;
	byte m_enemyQueueAttendIndex;									///< index of the timeframe we are "conscious" of

	CCSPlayer *FindMostDangerousThreat( void );						///< return most dangerous threat in my field of view (feeds into reaction time queue)

	//- stuck detection ---------------------------------------------------------------------------------------------
	bool m_isStuck;
	float m_stuckTimestamp;											///< time when we got stuck
	Vector m_stuckSpot;												///< the location where we became stuck
	NavRelativeDirType m_wiggleDirection;
	CountdownTimer m_wiggleTimer;
	CountdownTimer m_stuckJumpTimer;								///< time for next jump when stuck
	float m_nextCleanupCheckTimestamp;

	enum { MAX_VEL_SAMPLES = 10 };
	float m_avgVel[ MAX_VEL_SAMPLES ];
	int m_avgVelIndex;
	int m_avgVelCount;
	Vector m_lastOrigin;

	//- radio --------------------------------------------------------------------------------------------------------
	RadioType m_lastRadioCommand;									///< last radio command we recieved
	float m_lastRadioRecievedTimestamp;								///< time we recieved a radio message
	float m_lastRadioSentTimestamp;									///< time when we send a radio message
	CHandle< CCSPlayer > m_radioSubject;							///< who issued the radio message
	Vector m_radioPosition;											///< position referred to in radio message
	void RespondToRadioCommands( void );
	bool IsRadioCommand( RadioType event ) const;					///< returns true if the radio message is an order to do something

	/// new-style "voice" chatter gets voice feedback
	float m_voiceEndTimestamp;

	BotChatterInterface *m_pChatter;									///< chatter mechanism

	public: int ObjectCaps_Impl( void ) { return ( BaseClass::ObjectCaps_Impl() | FCAP_IMPULSE_USE ); }
	private: //allow +use

};

//----------------------------------------------------------------------------------------------------
/**
 * A meme is a unit information that bots use to
 * transmit information to each other via the radio
 */
class BotMeme
{
public:
	void Transmit( CCSBot *sender ) const;									///< transmit meme to other bots
	void Interpret( CCSBot *sender, CCSBot *receiver ) const;				///< cause the given bot to act on this meme (dispatched over BotMemeKinds, below)
	void Interpret_Impl( CCSBot *sender, CCSBot *receiver ) const = delete;
	static void Destroy( BotMeme *meme );									///< delete a meme through its concrete type

protected:
	explicit BotMeme( std::uint16_t kind ) : m_kind( kind ) { }
	~BotMeme() = default;

private:
	std::uint16_t m_kind;
};

//----------------------------------------------------------------------------------------------------
/**
 * The BotPhrase class is a collection of Speakables associated with a name, ID, and criteria
 */
class BotPhrase
{
public:
	char *GetSpeakable( int bankIndex, float *duration = nullptr ) const;		///< return a random speakable and its duration in seconds that meets the current criteria

	// NOTE: Criteria must be set just before the GetSpeakable() call, since they are shared among all bots
	void ClearCriteria( void ) const;
	void SetPlaceCriteria( PlaceCriteria place ) const;	///< all returned phrases must have this place criteria
	void SetCountCriteria( CountCriteria count ) const;	///< all returned phrases must have this count criteria
	void SetCriteriaSet( AI_CriteriaSet &criteria ) const;

	const char *GetName( void ) const					{ return m_name; }
	const unsigned int GetPlace( void ) const		{ return m_place; }
	RadioType GetRadioEquivalent( void ) const	{ return m_radioEvent; }			///< return equivalent "standard radio" event
	bool IsImportant( void ) const						{ return m_isImportant; }	///< return true if this phrase is part of an important statement

	bool IsPlace( void ) const								{ return m_isPlace; }

	void Randomize( void );									///< randomly shuffle the speakable order

	PlaceCriteria GetPlaceCriteria( void ) const { return m_placeCriteria; }
	CountCriteria GetCountCriteria( void ) const { return m_countCriteria; }
	AI_CriteriaSet &GetCriteriaSet( void ) const { return m_contexts; }
private:
	friend class BotPhraseManager;
	BotPhrase( bool isPlace );
	~BotPhrase();

	char *m_name;
	Place m_place;
	bool m_isPlace;											///< true if this is a Place phrase
	RadioType m_radioEvent;									///< equivalent radio event
	bool m_isImportant;										///< mission-critical statement

	mutable BotVoiceBankVector m_voiceBank;					///< array of voice banks (arrays of speakables)
	std::vector< int > m_count;								///< number of speakables
	mutable std::vector< int > m_index;						///< index of next speakable to return
	int m_numVoiceBanks;									///< number of voice banks that have been initialized
	void InitVoiceBank( int bankIndex );					///< sets up the vector of voice banks for the first bankIndex voice banks

	mutable PlaceCriteria m_placeCriteria;
	mutable CountCriteria m_countCriteria;
	mutable AI_CriteriaSet m_contexts;
};
typedef std::vector< BotPhrase * > BotPhraseList;

//----------------------------------------------------------------------------------------------------
/**
 * The BotPhraseManager is a singleton that provides an interface to all BotPhrase collections
 */
class BotPhraseManager
{
public:
	BotPhraseManager( void );
	~BotPhraseManager();

	bool Initialize( const char *filename, int bankIndex );	///< initialize phrase system from database file for a specific voice bank (0 is the default voice bank)

	void OnRoundRestart( void );												///< invoked when round resets
	void OnMapChange( void );														///< invoked when map changes
	void Reset( void );

	const BotPhrase *GetPhrase( const char *name ) const;		///< given a name, return the associated phrase collection
	const BotPhrase *GetPainPhrase( void ) const { return m_painPhrase; }					///< optimization, replaces a static pointer to the phrase
	const BotPhrase *GetAgreeWithPlanPhrase( void ) const { return m_agreeWithPlanPhrase; }	///< optimization, replaces a static pointer to the phrase

	const BotPhrase *GetPlace( const char *name ) const;		///< given a name, return the associated Place phrase collection
	const BotPhrase *GetPlace( unsigned int id ) const;			///< given an id, return the associated Place phrase collection

	const BotPhraseList *GetPlaceList( void ) const	{ return &m_placeList; }

	float GetPlaceStatementInterval( Place where ) const;	///< return time last statement of given type was emitted by a teammate for the given place
	void ResetPlaceStatementInterval( Place where );			///< set time of last statement of given type was emitted by a teammate for the given place

	BotChatterOutputType GetOutputType( int voiceBank ) const;

private:
	BotPhraseList m_list;																	///< master list of all phrase collections
	BotPhraseList m_placeList;														///< master list of all Place phrases

	BotOutputList m_output;

	const BotPhrase *m_painPhrase;
	const BotPhrase *m_agreeWithPlanPhrase;

	struct PlaceTimeInfo
	{
		Place placeID;
		IntervalTimer timer;
	};
	mutable PlaceTimeInfo m_placeStatementHistory[ MAX_PLACES_PER_MAP ];
	mutable int m_placeCount;
	int FindPlaceIndex( Place where ) const;
};

//----------------------------------------------------------------------------------------------------
/**
 * Statements are meaningful collections of phrases
 */
class BotStatement
{
public:
	BotStatement( BotChatterInterface *chatter, BotStatementType type, float expireDuration );
	~BotStatement();

	BotChatterInterface *GetChatter( void ) const	{ return m_chatter; }
	CCSBot *GetOwner( void ) const;

	BotStatementType GetType( void ) const	{ return m_type; }	///< return the type of statement this is
	bool IsImportant( void ) const;								///< return true if this statement is "important" and not personality chatter

	bool HasSubject( void ) const	{ return (m_subject == UNDEFINED_SUBJECT) ? false : true; }
	void SetSubject( int playerID )	{ m_subject = playerID; }	///< who this statement is about
	int GetSubject( void ) const	{ return m_subject; }		///< who this statement is about

	bool HasPlace( void ) const		{ return (GetPlace()) ? true : false; }
	Place GetPlace( void ) const;								///< if this statement refers to a specific place, return that place
	void SetPlace( Place where )	{ m_place = where; }		///< explicitly set place

	bool HasCount( void ) const;								///< return true if this statement has an associated count

	bool IsRedundant( const BotStatement *say ) const;			///< return true if this statement is the same as the given one
	bool IsObsolete( void ) const;								///< return true if this statement is no longer appropriate to say
	void Convert( const BotStatement *say );					///< possibly change what were going to say base on what teammate is saying

	void AppendPhrase( const BotPhrase *phrase );

	void SetStartTime( float timestamp )	{ m_startTime = timestamp; }	///< define the earliest time this statement can be spoken
	float GetStartTime( void ) const		{ return m_startTime; }

	enum ConditionType
	{
		IS_IN_COMBAT,
		RADIO_SILENCE,
		ENEMIES_REMAINING,

		NUM_CONDITIONS
	};

	void AddCondition( ConditionType condition );				///< conditions must be true for the statement to be spoken
	bool IsValid( void ) const;									///< verify all attached conditions

	enum ContextType
	{
		CURRENT_ENEMY_COUNT,
		REMAINING_ENEMY_COUNT,
		SHORT_DELAY,
		LONG_DELAY,
		ACCUMULATE_ENEMIES_DELAY
	};
	void AppendPhrase( ContextType contextPhrase );				///< special phrases that depend on the context

	bool Update( void );											///< emit statement over time, return false if statement is done
	bool IsSpeaking( void ) const		{ return m_isSpeaking; }	///< return true if this statement is currently being spoken
	float GetTimestamp( void ) const	{ return m_timestamp; }		///< get time statement was created (but not necessarily started talking)

	void AttachMeme( BotMeme *meme );							///< attach a meme to this statement, to be transmitted to other friendly bots when spoken

private:
	friend class BotChatterInterface;

	BotChatterInterface *m_chatter;								///< the chatter system this statement is part of

	BotStatement *m_next, *m_prev;								///< linked list hooks

	BotStatementType m_type;									///< what kind of statement this is
	int m_subject;												///< who this subject is about
	Place m_place;												///< explicit place - note some phrases have implicit places as well
	BotMeme *m_meme;											///< a statement can only have a single meme for now

	float m_timestamp;											///< time when message was created
	float m_startTime;											///< the earliest time this statement can be spoken
	float m_expireTime;											///< time when this statement is no longer valid
	float m_speakTimestamp;										///< time when message began being spoken
	bool m_isSpeaking;											///< true if this statement is current being spoken

	float m_nextTime;											///< time for next phrase to begin

	enum { MAX_BOT_PHRASES = 4 };
	struct
	{
		bool isPhrase;
		union
		{
			const BotPhrase *phrase;
			ContextType context;
		};
	}
	m_statement[ MAX_BOT_PHRASES ];

	enum { MAX_BOT_CONDITIONS = 4 };
	ConditionType m_condition[ MAX_BOT_CONDITIONS ];			///< conditions that must be true for the statement to be said
	int m_conditionCount;

	int m_index;												///< m_index refers to the phrase currently being spoken, or -1 if we havent started yet
	int m_count;
};

//----------------------------------------------------------------------------------------------------
/**
 * This class defines the interface to the bot radio chatter system
 */
class BotChatterInterface
{
public:
	explicit BotChatterInterface( CCSBot *me );
	~BotChatterInterface();

	void Reset( void );											///< reset to initial state
	void Update( void );										///< process ongoing chatter

	/// invoked when event occurs in the game (some events have NULL entities)
	void OnDeath( void );										///< invoked when we die

	enum VerbosityType
	{
		NORMAL,				///< full chatter
		MINIMAL,			///< only scenario-critical events
		RADIO,				///< use the standard radio instead
		OFF						///< no chatter at all
	};
	VerbosityType GetVerbosity( void ) const;					///< return our current level of verbosity

	CCSBot *GetOwner( void ) const							{ return m_me; }

	bool IsTalking( void ) const;								///< return true if we are currently talking
	float GetRadioSilenceDuration( void );						///< return time since any teammate said anything
	void ResetRadioSilenceDuration( void );

	enum { MUST_ADD = 1 };
	void AddStatement( BotStatement *statement, bool mustAdd = false );			///< register a statement for speaking
	void RemoveStatement( BotStatement *statement );			///< remove a statement

	BotStatement *GetActiveStatement( void );					///< returns the statement that is being spoken, or is next to be spoken if no-one is speaking now
	BotStatement *GetStatement( void ) const;					///< returns our current statement, or NULL if we aren't speaking

	int GetPitch( void ) const			{ return m_pitch; }

	//-- things the bots can say ---------------------------------------------------------------------
	void Say( const char *phraseName, float lifetime = 3.0f, float delay = 0.0f );

	void AnnouncePlan( const char *phraseName, Place where );
	void Affirmative( void );
	void Negative( void );

	// EnemySpotted, KilledMyEnemy, EnemiesRemaining and CelebrateWin dispatch over BotChatterKinds (below)
	void EnemySpotted( void );											///< report enemy sightings
	void KilledMyEnemy( int victimID );
	void EnemiesRemaining( void );

	void SpottedSniper( void );
	void FriendSpottedSniper( void );

	void Clear( Place where );

	void ReportIn( void );										///< ask for current situation
	void ReportingIn( void );									///< report current situation

	bool NeedBackup( void );
	void PinnedDown( void );
	void Scared( void );
	void HeardNoise( const Vector &pos );
	void FriendHeardNoise( void );

	void TheyPickedUpTheBomb( void );
	void GoingToPlantTheBomb( Place where );
	void BombsiteClear( int zoneIndex );
	void FoundPlantedBomb( int zoneIndex );
	void PlantingTheBomb( Place where );
	void SpottedBomber( CBasePlayer *bomber );
	void SpottedLooseBomb( CBaseEntity *bomb );
	void GuardingLooseBomb( CBaseEntity *bomb );
	void RequestBombLocation( void );

	void GuardingHostages( Place where, bool isPlan = false );
	void GuardingHostageEscapeZone( bool isPlan = false );
	void HostagesBeingTaken( void );
	void HostagesTaken( void );
	void TalkingToHostages( void );
	void EscortingHostages( void );
	void HostageDown( void );
	void GuardingBombsite( Place where );

	void CelebrateWin( void );

	void Encourage( const char *phraseName, float repeatInterval = 10.0f, float lifetime = 3.0f );	///< "encourage" the player to do the scenario

	void KilledFriend( void );
	void FriendlyFire( const char *pDmgType );
	void DoPhoenixHeavyWakeTaunt( void );

	bool SeesAtLeastOneEnemy( void ) const { return m_seeAtLeastOneEnemy; }

protected:
	BotChatterInterface( CCSBot *me, std::uint16_t kind );

public:
	void EnemySpotted_Impl( void );
	void KilledMyEnemy_Impl( int victimID );
	void EnemiesRemaining_Impl( void );
	void CelebrateWin_Impl( void );

private:
	std::uint16_t m_kind;

	BotStatement *m_statementList;										///< list of all active/pending messages for this bot

	void ReportEnemies( void );											///< track nearby enemy count and generate enemy activity statements
	bool ShouldSpeak( void ) const;										///< return true if we speaking makes sense now

	CCSBot *m_me;														///< the bot this chatter is for

	bool m_seeAtLeastOneEnemy;
	float m_timeWhenSawFirstEnemy;
	bool m_reportedEnemies;
	bool m_requestedBombLocation;										///< true if we already asked where the bomb has been planted

	int m_pitch;

	static IntervalTimer m_radioSilenceInterval[ 2 ];					///< one timer for each team

	IntervalTimer m_needBackupInterval;
	IntervalTimer m_spottedBomberInterval;
	IntervalTimer m_scaredInterval;
	IntervalTimer m_planInterval;
	CountdownTimer m_spottedLooseBombTimer;
	CountdownTimer m_heardNoiseTimer;
	CountdownTimer m_escortingHostageTimer;
	CountdownTimer m_warnSniperTimer;
	static CountdownTimer m_encourageTimer;								///< timer to know when we can "encourage" the human player again - shared by all bots
	CountdownTimer m_heavyTauntTimer;
};

// ==========================================================================================
// hostages (former :cstrike15.hostage.cs_simple_hostage)
// ==========================================================================================


// cs_simple_hostage.h
// Simple CS1.6 level hostage
// Author: Michael S. Booth, July 2004

// The send table quantises m_vel against this, and the annotation lives in this header.



class CHostageExpresserShim : public CBaseCombatCharacter
{
	[[no_unique_address]] ks::kind_stamp< CHostageExpresserShim > m_kindStamp{ this };
public:
	inline CMultiplayer_Expresser *GetExpresser( void ) { return m_pExpresser; }
	inline const CMultiplayer_Expresser *GetMultiplayerExpresser( void ) const { return m_pExpresser; }

protected:
	CMultiplayer_Expresser *m_pExpresser;
};

//----------------------------------------------------------------------------------------------------------------
/**
 * A Counter-Strike Hostage
 */
class CHostage : public CAI_ExpresserHost< CHostageExpresserShim >, public CImprovLocomotor, public ICSPlayerAnimStateHelpers
{
	[[no_unique_address]] ks::kind_stamp< CHostage > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_CHostage" } ]]
	[[= ks::reflect::From<"m_iHealth", ks::reflect::Net{ .bits = 10 }>{} ]]
	[[= ks::reflect::From<"m_iMaxHealth", ks::reflect::Net{ .bits = 10 }>{} ]]
	[[= ks::reflect::From<"m_lifeState", ks::reflect::Net{ .bits = 3, .flags = SPROP_UNSIGNED }>{} ]]
	[[= ks::reflect::From<"m_fFlags", ks::reflect::Net{ .bits = PLAYER_FLAG_BITS, .flags = SPROP_UNSIGNED }, SendProxy_CropFlagsToPlayerFlagBitsLength>{} ]]
	[[= ks::reflect::Exclude{ .table = "DT_BaseAnimating", .prop = "m_flPoseParameter" } ]]
	[[= ks::reflect::Exclude{ .table = "DT_BaseAnimating", .prop = "m_flPlaybackRate" } ]]
	[[= ks::reflect::Exclude{ .table = "DT_BaseAnimating", .prop = "m_nSequence" } ]]
	[[= ks::reflect::Exclude{ .table = "DT_BaseAnimating", .prop = "m_nNewSequenceParity" } ]]
	[[= ks::reflect::Exclude{ .table = "DT_BaseAnimating", .prop = "m_nResetEventsParity" } ]]
	[[= ks::reflect::Exclude{ .table = "DT_BaseAnimatingOverlay", .prop = "overlay_vars" } ]]
	[[= ks::reflect::Exclude{ .table = "DT_ServerAnimationData", .prop = "m_flCycle" } ]]
	[[= ks::reflect::Exclude{ .table = "DT_AnimTimeMustBeFirst", .prop = "m_flAnimTime" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CHostage, CHostageExpresserShim );
	ScriptClassDesc_t *GetScriptDesc_Impl();
	DECLARE_SERVERCLASS();
	DECLARE_DATADESC();

	CHostage( void );
	~CHostage();

public:
	void Spawn_Impl( void );
	void Precache_Impl();
	int ObjectCaps_Impl( void ) { return (BaseClass::ObjectCaps_Impl() | FCAP_IMPULSE_USE); }	// make hostage "useable"
	using BaseClass::KeyValue_Impl;
	bool KeyValue_Impl( const char *szKeyName, const char *szValue );

	void PhysicsSimulate_Impl( void );

	int OnTakeDamage_Alive_Impl( const CTakeDamageInfo &info );
	void TraceAttack_Impl( const CTakeDamageInfo &info, const Vector &vecDir, trace_t *ptr );

	void Event_Killed_Impl( const CTakeDamageInfo &info );
	void Touch_Impl( CBaseEntity *other );				// in contact with "other"

	[[= ks::reflect::Input{ .name = "OnRescueZoneTouch", .type = FIELD_VOID } ]] void HostageRescueZoneTouch( inputdata_t &inputdata );	// invoked when hostage touches a rescue zone

	void HostageThink( void );								// periodic update to initiate behaviors

	void GiveCTUseBonus( CCSPlayer *rescuer );				// give bonus to CT's for talking to a hostage
	void CheckForHostageAbuse( CCSPlayer *player );			// check for hostage-killer abuse

	// queries
	bool IsBeingCarried( void );
	bool IsFollowingSomeone( void );
	bool IsFollowing( const CBaseEntity *entity );
	bool IsValid( void ) const;
	bool IsRescuable( void ) const;
	bool IsRescued( void ) const;
	bool IsOnGround( void ) const;

	bool IsVisible( const Vector &pos, bool testFOV = false ) const;	// return true if hostage can see position

	// hostage states
	void Idle( void );										// stand idle
	void Follow( CCSPlayer *leader );						// begin following "leader"
	CCSPlayer *GetLeader( void ) const;						// return our leader, or NULL

	void DropHostage( Vector vecPosition, bool bIsRescued = false );

	void FaceTowards( const Vector &target, float deltaT );	// rotate body to face towards "target"
	void ApplyForce( const Vector &force )		{ m_accel += force; }	// apply a force to the hostage

	unsigned int PhysicsSolidMaskForEntity_Impl() const;
	Class_T Classify_Impl ( void ) { return CLASS_PLAYER_ALLY; }

public:
	// begin CImprovLocomotor -----------------------------------------------------------------------------------------------------------------
	const Vector &GetCentroid_Impl( void ) const;
	const Vector &GetFeet_Impl( void ) const;			// return position of "feet" - point below centroid of improv at feet level
	const Vector &GetEyes_Impl( void ) const;
	float GetMoveAngle_Impl( void ) const;				// return direction of movement

	CNavArea *GetLastKnownArea_Impl( void ) const;
	bool GetSimpleGroundHeightWithFloor_Impl( const Vector &pos, float *height, Vector *normal = nullptr );	// find "simple" ground height, treating current nav area as part of the floor

	void Crouch_Impl( void );
	void StandUp_Impl( void );							// "un-crouch"
	bool IsCrouching_Impl( void ) const;

	void Jump_Impl( void );								// initiate a jump
	bool IsJumping_Impl( void ) const;

	void Run_Impl( void );								// set movement speed to running
	void Walk_Impl( void );								// set movement speed to walking
	bool IsRunning_Impl( void ) const;

	void StartLadder_Impl( const CNavLadder *ladder, NavTraverseType how, const Vector &approachPos, const Vector &departPos );	// invoked when a ladder is encountered while following a path
	bool TraverseLadder_Impl( const CNavLadder *ladder, NavTraverseType how, const Vector &approachPos, const Vector &departPos, float deltaT );	// traverse given ladder
	bool IsUsingLadder_Impl( void ) const;

	void TrackPath_Impl( const Vector &pathGoal, float deltaT );		// move along path by following "pathGoal"
	void OnMoveToSuccess_Impl( const Vector &goal );					// invoked when an improv reaches its MoveTo goal
	void OnMoveToFailure_Impl( const Vector &goal, MoveToFailureType reason );	// invoked when an improv fails to reach a MoveTo goal
	// end CImprovLocomotor -------------------------------------------------------------------------------------------------------------------

public:
	CWeaponCSBase* CSAnim_GetActiveWeapon_Impl() ;
	bool CSAnim_CanMove_Impl() ;

	void ModifyOrAppendCriteria_Impl( AI_CriteriaSet& set );

	int GetHostageState( void ) { return m_nHostageState; }

	uint32 GetHostageSpawnExclusionGroup() const { return m_uiHostageSpawnExclusionGroupMask; }
	uint32 GetHostageSpawnRandomFactor() const { return m_nHostageSpawnRandomFactor; }

	[[= ks::reflect::Key{ .name = "OnHostageBeginGrab" } ]] COutputEvent m_OnHostageBeginGrab;
	[[= ks::reflect::Key{ .name = "OnFirstPickedUp" } ]] COutputEvent m_OnFirstPickedUp;
	[[= ks::reflect::Key{ .name = "OnDroppedNotRescued" } ]] COutputEvent m_OnDroppedNotRescued;
	[[= ks::reflect::Key{ .name = "OnRescued" } ]] COutputEvent m_OnRescued;

protected:
	public:
	CMultiplayer_Expresser * CreateExpresser( void );
protected:
	void HostageUse( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );
	void SetHostageStartFollowingPlayer( CCSPlayer *pPlayer );
	void SmoothlyDropHostageToGround( Vector vecPosition );

private:
	uint32 m_uiHostageSpawnExclusionGroupMask;	// Mask of hostage spawn exclusion groups
	uint32 m_nHostageSpawnRandomFactor; // Additional weight when building random spawn locations
	bool m_bRemove; // We've exceeded MAX_HOSTAGES; delete excess entities upon spawn.

	float GetModifiedDamage( float flDamage, int nHitGroup );

	CCSPlayerAnimState *m_PlayerAnimState;

	[[no_unique_address]] ks::net::sent_by_derived< "m_iMaxHealth", "m_iHealth", "m_lifeState", "m_fFlags" > m_sentByDerived{ this };

	[[= ks::reflect::Net{ .bits = 12, .low = -MAX_HOSTAGE_MOVE_FORCE, .high = MAX_HOSTAGE_MOVE_FORCE, .flags = 0x0, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::var< Vector > m_vel{ this };

	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_isRescued{ this };						// true if the hostage has been rescued
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_jumpedThisFrame{ this };

	[[= ks::reflect::Net{ .bits = -1 } ]] ks::net::var< int > m_nHostageState{ this };

	[[= ks::reflect::Net{} ]] ks::net::var< EHANDLE > m_leader{ this };						// the player we are following
	void UpdateFollowing( float deltaT );					// do following behavior

	int m_lastLeaderID;

	CountdownTimer m_reuseTimer;							// to throttle how often hostage can be used
	bool m_hasBeenUsed;										// flag to give first rescuer bonus money

	Vector m_accel;

	bool m_isRunning;										// true if hostage move speed is to run (walk if false)
	bool m_isCrouching;										// true if hostage is crouching
	CountdownTimer m_jumpTimer;								// if zero, we can jump

	bool m_isWaitingForLeader;								// true if we are waiting for our rescuer to move

	CCSNavPath m_path;										// current path to follow
	CountdownTimer m_repathTimer;							// throttle pathfinder

	CountdownTimer m_inhibitDoorTimer;

	CNavPathFollower m_pathFollower;						// path tracking mechanism
	CountdownTimer m_inhibitObstacleAvoidanceTimer;			// when active, turn off path following feelers

	CNavArea *m_lastKnownArea;								// last area we were in

	void Wiggle( void );									// attempt to wiggle-out of begin stuck
	CountdownTimer m_wiggleTimer;							// for wiggling
	NavRelativeDirType m_wiggleDirection;

	bool m_isAdjusted;										// hack for adjusting bounding box

	// Info for defusing.
	bool			m_bHandsHaveBeenCut;
	//bool			m_bBeingGrabbed;
	CHandle<CCSPlayer> m_pHostageGrabber;
	float			m_fLastGrabTime;
	float			m_flGrabbingLength;		//How long does the defuse take? Depends on if a defuser was used
	Vector			m_vecPositionWhenStartedDroppingToGround; // Where was the hostage when he started dropping to ground

	Vector			m_vecGrabbedPos;
	[[= ks::reflect::Net{ .bits = 32 } ]] ks::net::var< float > m_flRescueStartTime{ this };
	[[= ks::reflect::Net{ .bits = 32 } ]] ks::net::var< float > m_flGrabSuccessTime{ this };		//What time did the grabbing succeed?
	[[= ks::reflect::Net{ .bits = 32 } ]] ks::net::var< float > m_flDropStartTime{ this };		//What time did the grabbing succeed?

	void PushawayThink( void );								// pushes physics objects away from the hostage
	void AvoidPhysicsProps( void );							// guides the hostage away from physics props
};

// ==========================================================================================
// combat character relationships (former :basecombatcharacter_ents)
// ==========================================================================================

// The classes of basecombatcharacter.cpp (their members are defined there), visible to the kind sets.

class CCleanupDefaultRelationShips : public CAutoGameSystem
{
public:
	~CCleanupDefaultRelationShips();
private:
public:
	CCleanupDefaultRelationShips( char const *name );

	void Shutdown_Impl()
	{
		if ( CBaseCombatCharacter::m_DefaultRelationship != nullptr )
		{
			int iNumClasses = GameRules() ? GameRules()->NumEntityClasses() : LAST_SHARED_ENTITY_CLASS;
			for ( int i=0; i<iNumClasses; ++i )
			{
				delete[] CBaseCombatCharacter::m_DefaultRelationship[ i ];
			}

			delete[] CBaseCombatCharacter::m_DefaultRelationship;
			CBaseCombatCharacter::m_DefaultRelationship = nullptr;
		}

		if ( CBaseCombatCharacter::m_FactionRelationship != nullptr )
		{
			for( int i = 0; i < std::ssize( CBaseCombatCharacter::m_aFactions ); i++ )
			{
				delete[] CBaseCombatCharacter::m_FactionRelationship[ i ];
				CBaseCombatCharacter::m_aFactions[ i ].clear(); CBaseCombatCharacter::m_aFactions[ i ].shrink_to_fit();
			}
			CBaseCombatCharacter::m_aFactions.clear(); CBaseCombatCharacter::m_aFactions.shrink_to_fit();
			delete[] CBaseCombatCharacter::m_FactionRelationship;
			CBaseCombatCharacter::m_FactionRelationship = nullptr;
		}
	}
};

// ==========================================================================================
// scene entities (former :sceneentity_ents)
// ==========================================================================================

// The entity classes of sceneentity.cpp (their members are defined there), visible to :entity_kinds.

class CSceneListManager : public CLogicalEntity
{
	[[no_unique_address]] ks::kind_stamp< CSceneListManager > m_kindStamp{ this };
public:
	~CSceneListManager();
private:
	DECLARE_CLASS( CSceneListManager, CLogicalEntity );
public:
	DECLARE_DATADESC();

	void Activate_Impl( void );

	void		 ShutdownList( void );
	void		 SceneStarted( CBaseEntity *pSceneOrManager );
	void		 AddListManager( CSceneListManager *pManager );
	void		 RemoveScene( int iIndex );

	// Inputs
	[[= ks::reflect::Input{ .name = "Shutdown", .type = FIELD_VOID } ]] void	InputShutdown( inputdata_t &inputdata );

private:
	std::vector< CHandle< CSceneListManager > >	m_hListManagers;
	[[= ks::reflect::Key{ .name = "scene15", .index = 15 } ]] [[= ks::reflect::Key{ .name = "scene14", .index = 14 } ]] [[= ks::reflect::Key{ .name = "scene13", .index = 13 } ]] [[= ks::reflect::Key{ .name = "scene12", .index = 12 } ]] [[= ks::reflect::Key{ .name = "scene11", .index = 11 } ]] [[= ks::reflect::Key{ .name = "scene10", .index = 10 } ]] [[= ks::reflect::Key{ .name = "scene9", .index = 9 } ]] [[= ks::reflect::Key{ .name = "scene8", .index = 8 } ]] [[= ks::reflect::Key{ .name = "scene7", .index = 7 } ]] [[= ks::reflect::Key{ .name = "scene6", .index = 6 } ]] [[= ks::reflect::Key{ .name = "scene5", .index = 5 } ]] [[= ks::reflect::Key{ .name = "scene4", .index = 4 } ]] [[= ks::reflect::Key{ .name = "scene3", .index = 3 } ]] [[= ks::reflect::Key{ .name = "scene2", .index = 2 } ]] [[= ks::reflect::Key{ .name = "scene1", .index = 1 } ]] [[= ks::reflect::Key{ .name = "scene0", .index = 0 } ]] string_t				m_iszScenes[SCENE_LIST_MANAGER_MAX_SCENES];
	EHANDLE					m_hScenes[SCENE_LIST_MANAGER_MAX_SCENES];
};

class CSceneManager : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CSceneManager > m_kindStamp{ this };
public:
	~CSceneManager();
private:
	DECLARE_CLASS( CSceneManager, CBaseEntity );

public:
	void			Spawn_Impl()
	{
		BaseClass::Spawn_Impl();
		SetNextThink( gpGlobals->curtime );
	}

	int				ObjectCaps_Impl( void ) { return BaseClass::ObjectCaps_Impl() | FCAP_DONT_SAVE; }

	void			Think_Impl();

			void			ClearAllScenes();

			void			AddSceneEntity( CSceneEntity *scene );
			void			RemoveSceneEntity( CSceneEntity *scene );

			void			ActivateScene( CSceneEntity *scene );
			void			DeactivateScene( CSceneEntity *scene );

			void			QueueRestoredSound( CBaseFlex *actor, char const *soundname, soundlevel_t soundlevel, float time_in_past );

			void			OnClientActive( CBasePlayer *player );

			void			RemoveActorFromScenes( CBaseFlex *pActor, bool bInstancedOnly, bool bNonIdleOnly, const char *pszThisSceneOnly );
			void			PauseActorsScenes( CBaseFlex *pActor, bool bInstancedOnly  );
			bool			IsInInterruptableScenes( CBaseFlex *pActor );
			void			ResumeActorsScenes( CBaseFlex *pActor, bool bInstancedOnly  );
			void			QueueActorsScenesToResume( CBaseFlex *pActor, bool bInstancedOnly  );
			bool			IsRunningScriptedScene( CBaseFlex *pActor, bool bIgnoreInstancedScenes );
			bool			IsRunningScriptedSceneAndNotPaused( CBaseFlex *pActor, bool bIgnoreInstancedScenes );
			bool			IsRunningScriptedSceneWithSpeech( CBaseFlex *pActor, bool bIgnoreInstancedScenes );
			bool			IsRunningScriptedSceneWithSpeechAndNotPaused( CBaseFlex *pActor, bool bIgnoreInstancedScenes );

private:

	struct CRestoreSceneSound
	{
		CRestoreSceneSound()
		{
			actor = nullptr;
			soundname[ 0 ] = 0;
			soundlevel = SNDLVL_NORM;
			time_in_past = 0.0f;
		}

		CHandle< CBaseFlex >	actor;
		char					soundname[ 128 ];
		soundlevel_t			soundlevel;
		float					time_in_past;
	};

	std::vector< CHandle< CSceneEntity > >	m_ActiveScenes;

	std::vector< CHandle< CSceneEntity > >	m_Scenes;

	std::vector< CRestoreSceneSound >		m_QueuedSceneSounds;
};

class CSceneEntity : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CSceneEntity > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_SceneEntity", .base = false } ]]
	[[= ks::reflect::UtlVec<"m_hActorList", MAX_ACTORS_IN_SCENE, nullptr>{} ]]
	static constexpr bool ks_class = true;

	friend class CInstancedSceneEntity;
	friend class CSceneManager;
public:

	enum
	{
		SCENE_ACTION_UNKNOWN = 0,
		SCENE_ACTION_CANCEL,
		SCENE_ACTION_RESUME,
	};

	enum
	{
		SCENE_BUSYACTOR_DEFAULT = 0,
		SCENE_BUSYACTOR_WAIT,
		SCENE_BUSYACTOR_INTERRUPT,
		SCENE_BUSYACTOR_INTERRUPT_CANCEL,
	};

	DECLARE_CLASS( CSceneEntity, CPointEntity );
	DECLARE_SERVERCLASS();
	// script description
	ScriptClassDesc_t *GetScriptDesc_Impl();

							CSceneEntity( void );
							~CSceneEntity( void );

	// The choreo event callbacks (the scene calls them through an IChoreoEventCallback handle to this)
	void StartEvent( float currenttime, CChoreoScene *scene, CChoreoEvent *event );
	void EndEvent( float currenttime, CChoreoScene *scene, CChoreoEvent *event );
	void ProcessEvent( float currenttime, CChoreoScene *scene, CChoreoEvent *event );
	bool CheckEvent( float currenttime, CChoreoScene *scene, CChoreoEvent *event );

	int				UpdateTransmitState_Impl();
	int				ShouldTransmit_Impl( const CCheckTransmitInfo *pInfo );

	void					SetRecipientFilter( IRecipientFilter *filter );

	void			Activate_Impl();

	void			Precache_Impl( void );
	void			Spawn_Impl( void );
	void			UpdateOnRemove_Impl( void );

	void			OnRestore_Impl();
	void OnLoaded(  );
	void OnLoaded_Impl();

	int				DrawDebugTextOverlays_Impl();

	DECLARE_DATADESC();

	void OnSceneFinished( bool canceled, bool fireoutput );

	void DoThink( float frametime );
	void DoThink_Impl( float frametime );
	void PauseThink( void );

	bool					IsPlayingBack() const			{ return m_bIsPlayingBack; }
	bool					IsPaused() const				{ return m_bPaused; }
	bool					IsMultiplayer() const			{ return m_bMultiplayer; }

	bool					IsInterruptable();
	void ClearInterrupt();
	void CheckInterruptCompletion();

	bool InterruptThisScene( CSceneEntity *otherScene );
	void					RequestCompletionNotification( CSceneEntity *otherScene );

	void NotifyOfCompletion( CSceneEntity *interruptor );

	void					AddListManager( CSceneListManager *pManager );

	void					ClearActivatorTargets( void );

	void					SetBreakOnNonIdle( bool bBreakOnNonIdle ) { m_bBreakOnNonIdle = bBreakOnNonIdle; }
	bool					ShouldBreakOnNonIdle( void ) { return m_bBreakOnNonIdle; }

	// Inputs
	[[= ks::reflect::Input{ .name = "Start", .type = FIELD_VOID } ]] void InputStartPlayback( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Pause", .type = FIELD_VOID } ]] void InputPausePlayback( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Resume", .type = FIELD_VOID } ]] void InputResumePlayback( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Cancel", .type = FIELD_VOID } ]] void InputCancelPlayback( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "CancelAtNextInterrupt", .type = FIELD_VOID } ]] void InputCancelAtNextInterrupt( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "PitchShift", .type = FIELD_FLOAT } ]] void InputPitchShiftPlayback( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Trigger", .type = FIELD_INTEGER } ]] void InputTriggerEvent( inputdata_t &inputdata );

	// If the scene is playing, finds an actor in the scene who can respond to the specified concept token
	[[= ks::reflect::Input{ .name = "InterjectResponse", .type = FIELD_STRING } ]] void InputInterjectResponse( inputdata_t &inputdata );

	// If this scene is waiting on an actor, give up and quit trying.
	[[= ks::reflect::Input{ .name = "StopWaitingForActor", .type = FIELD_VOID } ]] void InputStopWaitingForActor( inputdata_t &inputdata );

	void StartPlayback( void );
	void StartPlayback_Impl( void );
	void PausePlayback( void );
	void ResumePlayback( void );
	void CancelPlayback( void );
	void PitchShiftPlayback( float fPitch );
	void QueueResumePlayback( void );

	bool		 ValidScene() const;

	// Scene load/unload
	static CChoreoScene			*LoadScene( const char *filename, IChoreoEventCallback callback );

	void					UnloadScene( void );

	struct SpeakEventSound_t
	{
		std::string_view	m_Symbol;	// view into the prefetch pool
		float		m_flStartTime;
	};

	// Sort by event start time
	struct SpeakEventSoundLess
	{
		bool operator()( const SpeakEventSound_t& lhs, const SpeakEventSound_t& rhs ) const { return lhs.m_flStartTime < rhs.m_flStartTime; }
	};
	using SpeakEventSounds_t = std::multiset< SpeakEventSound_t, SpeakEventSoundLess >;

	bool					GetSoundNameForPlayer( CChoreoEvent *event, CBasePlayer *player, char *buf, std::size_t buflen );

	void					BuildSortedSpeakEventSoundsPrefetchList(
								CChoreoScene *scene,
								ks::intern_pool& table,
								SpeakEventSounds_t& soundnames,
								float timeOffset );
	void					PrefetchSpeakEventSounds( const SpeakEventSounds_t& soundnames );

	// Event handlers
	void DispatchStartExpression( CChoreoScene *scene, CBaseFlex *actor, CChoreoEvent *event );
	void DispatchEndExpression( CChoreoScene *scene, CBaseFlex *actor, CChoreoEvent *event );
	void DispatchStartFlexAnimation( CChoreoScene *scene, CBaseFlex *actor, CChoreoEvent *event );
	void DispatchEndFlexAnimation( CChoreoScene *scene, CBaseFlex *actor, CChoreoEvent *event );
	void DispatchStartGesture( CChoreoScene *scene, CBaseFlex *actor, CChoreoEvent *event );
	void DispatchEndGesture( CChoreoScene *scene, CBaseFlex *actor, CChoreoEvent *event );
	void DispatchStartLookAt( CChoreoScene *scene, CBaseFlex *actor, CBaseEntity *actor2, CChoreoEvent *event );
	void DispatchEndLookAt( CChoreoScene *scene, CBaseFlex *actor, CChoreoEvent *event );
	void DispatchStartMoveTo( CChoreoScene *scene, CBaseFlex *actor, CBaseEntity *actor2, CChoreoEvent *event );
	void DispatchStartMoveTo_Impl( CChoreoScene *scene, CBaseFlex *actor, CBaseEntity *actor2, CChoreoEvent *event );
	void DispatchEndMoveTo( CChoreoScene *scene, CBaseFlex *actor, CChoreoEvent *event );
	void DispatchEndMoveTo_Impl( CChoreoScene *scene, CBaseFlex *actor, CChoreoEvent *event );
	void DispatchStartSpeak( CChoreoScene *scene, CBaseFlex *actor, CChoreoEvent *event, soundlevel_t iSoundlevel );
	void DispatchEndSpeak( CChoreoScene *scene, CBaseFlex *actor, CChoreoEvent *event );
	void DispatchStartFace( CChoreoScene *scene, CBaseFlex *actor, CBaseEntity *actor2, CChoreoEvent *event );
	void DispatchStartFace_Impl( CChoreoScene *scene, CBaseFlex *actor, CBaseEntity *actor2, CChoreoEvent *event );
	void DispatchEndFace( CChoreoScene *scene, CBaseFlex *actor, CChoreoEvent *event );
	void DispatchEndFace_Impl( CChoreoScene *scene, CBaseFlex *actor, CChoreoEvent *event );
	void DispatchStartSequence( CChoreoScene *scene, CBaseFlex *actor, CChoreoEvent *event );
	void DispatchStartSequence_Impl( CChoreoScene *scene, CBaseFlex *actor, CChoreoEvent *event );
	void DispatchEndSequence( CChoreoScene *scene, CBaseFlex *actor, CChoreoEvent *event );
	void DispatchEndSequence_Impl( CChoreoScene *scene, CBaseFlex *actor, CChoreoEvent *event );
	void DispatchStartSubScene( CChoreoScene *scene, CBaseFlex *actor, CChoreoEvent *event );
	void DispatchStartInterrupt( CChoreoScene *scene, CChoreoEvent *event );
	void DispatchEndInterrupt( CChoreoScene *scene, CChoreoEvent *event );
	void DispatchStartGeneric( CChoreoScene *scene, CBaseFlex *actor, CChoreoEvent *event );
	void DispatchEndGeneric( CChoreoScene *scene, CBaseFlex *actor, CChoreoEvent *event );

	// NPC can play interstitial vcds (such as responding to the player doing something during a scene)
	void DispatchStartPermitResponses( CChoreoScene *scene, CBaseFlex *actor, CChoreoEvent *event );
	void DispatchEndPermitResponses( CChoreoScene *scene, CBaseFlex *actor, CChoreoEvent *event );

	// Global events
	void DispatchProcessLoop( CChoreoScene *scene, CChoreoEvent *event );
	void DispatchPauseScene( CChoreoScene *scene, const char *parameters );
	void DispatchPauseScene_Impl( CChoreoScene *scene, const char *parameters );
	void DispatchStopPoint( CChoreoScene *scene, const char *parameters );

	float EstimateLength( void );
	float EstimateLength_Impl( void );

	void					CancelIfSceneInvolvesActor( CBaseEntity *pActor );
	bool					InvolvesActor( CBaseEntity *pActor );		// NOTE: returns false if scene hasn't loaded yet

	void					GenerateSoundScene( CBaseFlex *pActor, const char *soundname );

	float GetPostSpeakDelay(  );
	float GetPostSpeakDelay_Impl() { return 1.0; }

	bool					HasUnplayedSpeech( void );
	bool					HasFlexAnimation( void );

	void					SetCurrentTime( float t, bool forceClientSync );

	[[= ks::reflect::Input{ .name = "ScriptPlayerDeath", .type = FIELD_VOID } ]]
	void					InputScriptPlayerDeath( inputdata_t &inputdata );

	[[= ks::reflect::Input{ .name = "SetTarget1", .type = FIELD_STRING } ]] void	InputSetTarget1( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetTarget2", .type = FIELD_STRING } ]] void	InputSetTarget2( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetTarget3", .type = FIELD_STRING } ]] void	InputSetTarget3( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetTarget4", .type = FIELD_STRING } ]] void	InputSetTarget4( inputdata_t &inputdata );

	void					AddBroadcastTeamTarget( int nTeamIndex );
	void					RemoveBroadcastTeamTarget( int nTeamIndex );

// Data
public:
	[[= ks::reflect::Key{ .name = "SceneFile" } ]] string_t				m_iszSceneFile;

	[[= ks::reflect::Key{ .name = "ResumeSceneFile" } ]] string_t		m_iszResumeSceneFile;
	EHANDLE					m_hWaitingForThisResumeScene;
	bool					m_bWaitingForResumeScene;

	[[= ks::reflect::Key{ .name = "target1" } ]] string_t				m_iszTarget1;
	[[= ks::reflect::Key{ .name = "target2" } ]] string_t				m_iszTarget2;
	[[= ks::reflect::Key{ .name = "target3" } ]] string_t				m_iszTarget3;
	[[= ks::reflect::Key{ .name = "target4" } ]] string_t				m_iszTarget4;
	[[= ks::reflect::Key{ .name = "target5" } ]] string_t				m_iszTarget5;
	[[= ks::reflect::Key{ .name = "target6" } ]] string_t				m_iszTarget6;
	[[= ks::reflect::Key{ .name = "target7" } ]] string_t				m_iszTarget7;
	[[= ks::reflect::Key{ .name = "target8" } ]] string_t				m_iszTarget8;

	EHANDLE					m_hTarget1;
	EHANDLE					m_hTarget2;
	EHANDLE					m_hTarget3;
	EHANDLE					m_hTarget4;
	EHANDLE					m_hTarget5;
	EHANDLE					m_hTarget6;
	EHANDLE					m_hTarget7;
	EHANDLE					m_hTarget8;

	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bIsPlayingBack{ this };
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bPaused{ this };
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bMultiplayer{ this };
	[[= ks::reflect::Net{ .bits = 32 } ]] ks::net::var< float > m_flForceClientTime{ this };

	float					m_flCurrentTime;
	float					m_flFrameTime;
	bool					m_bCancelAtNextInterrupt;

	float					m_fPitch;

	bool					m_bAutomated;
	int						m_nAutomatedAction;
	float					m_flAutomationDelay;
	float					m_flAutomationTime;

	// A pause from an input require	s another input to unpause (it's a hard pause)
	bool					m_bPausedViaInput;

// Moved for cache [9/22/2010 tom]
// 	// Waiting for the actor to be able to speak.
// 	bool					m_bWaitingForActor;
//
// 	// Waiting for a point at which we can interrupt our actors
// 	bool					m_bWaitingForInterrupt;
	bool					m_bInterruptedActorsScenes;

	bool					m_bBreakOnNonIdle;

public:
	CBaseFlex * FindNamedActor( int index );
	CBaseFlex * FindNamedActor( CChoreoActor *pChoreoActor );
	CBaseFlex * FindNamedActor( const char *name );
	CBaseEntity * FindNamedEntity( const char *name, CBaseEntity *pActor = nullptr, bool bBaseFlexOnly = false, bool bUseClear = false );
	CBaseEntity * FindNamedEntity_Impl( const char *name, CBaseEntity *pActor = nullptr, bool bBaseFlexOnly = false, bool bUseClear = false );
	CBaseEntity				*FindNamedTarget( string_t iszTarget, bool bBaseFlexOnly = false );
	CBaseEntity * FindNamedEntityClosest( const char *name, CBaseEntity *pActor = nullptr, bool bBaseFlexOnly = false, bool bUseClear = false, const char *pszSecondary = nullptr );
	HSCRIPT					ScriptFindNamedEntity( const char *name );
	bool					ScriptLoadSceneFromString( const char * pszFilename, const char *pszData );

private:

	std::vector< CHandle< CBaseFlex > >		m_hActorList;

private:

	inline void				SetRestoring( bool bRestoring );

	// Prevent derived classed from using this!
	public: void			Think_Impl( void ) {}
	private:;

	void					ClearSceneEvents( CChoreoScene *scene, bool canceled );
	void					ClearSchedules( CChoreoScene *scene );

	float					GetSoundSystemLatency( void );
	void					PrecacheScene( CChoreoScene *scene );

	CChoreoScene			*GenerateSceneForSound( CBaseFlex *pFlexActor, const char *soundname );

	bool					CheckActors();

	void					PrefetchAnimBlocks( CChoreoScene *scene );

	bool					ShouldNetwork() const;
	// Set if we tried to async the scene but the FS returned that the data was not loadable
	bool					m_bSceneMissing;

	// Moved for cache [9/22/2010 tom]
	// 	CChoreoScene			*m_pScene;
	[[= ks::reflect::Net{ .bits = MAX_CHOREO_SCENES_STRING_BITS, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nSceneStringIndex{ this };

	[[= ks::reflect::Key{ .name = "OnStart" } ]] COutputEvent			m_OnStart;
	[[= ks::reflect::Key{ .name = "OnCompletion" } ]] COutputEvent		m_OnCompletion;
	[[= ks::reflect::Key{ .name = "OnCanceled" } ]] COutputEvent		m_OnCanceled;
	[[= ks::reflect::Key{ .name = "OnTrigger1" } ]] COutputEvent		m_OnTrigger1;
	[[= ks::reflect::Key{ .name = "OnTrigger2" } ]] COutputEvent		m_OnTrigger2;
	[[= ks::reflect::Key{ .name = "OnTrigger3" } ]] COutputEvent		m_OnTrigger3;
	[[= ks::reflect::Key{ .name = "OnTrigger4" } ]] COutputEvent		m_OnTrigger4;
	[[= ks::reflect::Key{ .name = "OnTrigger5" } ]] COutputEvent		m_OnTrigger5;
	[[= ks::reflect::Key{ .name = "OnTrigger6" } ]] COutputEvent		m_OnTrigger6;
	[[= ks::reflect::Key{ .name = "OnTrigger7" } ]] COutputEvent		m_OnTrigger7;
	[[= ks::reflect::Key{ .name = "OnTrigger8" } ]] COutputEvent		m_OnTrigger8;
	[[= ks::reflect::Key{ .name = "OnTrigger9" } ]] COutputEvent		m_OnTrigger9;
	[[= ks::reflect::Key{ .name = "OnTrigger10" } ]] COutputEvent		m_OnTrigger10;
	[[= ks::reflect::Key{ .name = "OnTrigger11" } ]] COutputEvent		m_OnTrigger11;
	[[= ks::reflect::Key{ .name = "OnTrigger12" } ]] COutputEvent		m_OnTrigger12;
	[[= ks::reflect::Key{ .name = "OnTrigger13" } ]] COutputEvent		m_OnTrigger13;
	[[= ks::reflect::Key{ .name = "OnTrigger14" } ]] COutputEvent		m_OnTrigger14;
	[[= ks::reflect::Key{ .name = "OnTrigger15" } ]] COutputEvent		m_OnTrigger15;
	[[= ks::reflect::Key{ .name = "OnTrigger16" } ]] COutputEvent		m_OnTrigger16;

	CChoreoScene			*m_pScene;

	// Waiting for the actor to be able to speak.
	bool					m_bWaitingForActor;

	// Waiting for a point at which we can interrupt our actors
	bool					m_bWaitingForInterrupt;

	int						m_nInterruptCount;
	bool					m_bInterrupted;
	CHandle< CSceneEntity >	m_hInterruptScene;

	bool					m_bCompletedEarly;

	bool					m_bInterruptSceneFinished;
	std::vector< CHandle< CSceneEntity > >	m_hNotifySceneCompletion;
	std::vector< CHandle< CSceneListManager > >	m_hListManagers;

	bool					m_bRestoring;

	bool					m_bGenerated;
	string_t				m_iszSoundName;
	CHandle< CBaseFlex >	m_hActor;

	EHANDLE					m_hActivator;

	[[= ks::reflect::Key{ .name = "busyactor" } ]] int				m_BusyActor;

	[[= ks::reflect::Key{ .name = "onplayerdeath" } ]] int			m_iPlayerDeathBehavior;

	CRecipientFilter		*m_pRecipientFilter;

public:
	void					SetBackground( bool bIsBackground );
	bool					IsBackground( void );
};

class CInstancedSceneEntity : public CSceneEntity
{
	[[no_unique_address]] ks::kind_stamp< CInstancedSceneEntity > m_kindStamp{ this };
public:
	~CInstancedSceneEntity();
private:
public:
	using CSceneEntity::FindNamedActor;

	DECLARE_CLASS( CInstancedSceneEntity, CSceneEntity );
public:
	EHANDLE					m_hOwner;
	bool					m_bHadOwner;
	float					m_flPostSpeakDelay;
	float					m_flPreDelay;
	char					m_szInstanceFilename[ CChoreoScene::MAX_SCENE_FILENAME ];
	bool					m_bIsBackground;

	void			StartPlayback_Impl( void );
	CBaseEntity		*FindNamedEntity_Impl( const char *name, CBaseEntity *pActor = nullptr, bool bBaseFlexOnly = false, bool bUseClear = false );
	void			DoThink_Impl( float frametime );
	CBaseFlex		*FindNamedActor( const char *name );
	CBaseEntity * FindNamedEntity( const char *name );
	float			GetPostSpeakDelay_Impl()	{ return m_flPostSpeakDelay; }
	void SetPostSpeakDelay( float flDelay ) { m_flPostSpeakDelay = flDelay; }
	float GetPreDelay() { return m_flPreDelay; }
	void SetPreDelay( float flDelay ) { m_flPreDelay = flDelay; }

	void			OnLoaded_Impl();

	void			DispatchStartMoveTo_Impl( CChoreoScene *scene, CBaseFlex *actor, CBaseEntity *actor2, CChoreoEvent *event )
							{
								if (PassThrough( actor )) BaseClass::DispatchStartMoveTo_Impl( scene, actor, actor2, event );
							};

	void			DispatchEndMoveTo_Impl( CChoreoScene *scene, CBaseFlex *actor, CChoreoEvent *event )
							{
								if (PassThrough( actor )) BaseClass::DispatchEndMoveTo_Impl( scene, actor, event );
							};

	void			DispatchStartFace_Impl( CChoreoScene *scene, CBaseFlex *actor, CBaseEntity *actor2, CChoreoEvent *event )
							{
								if (PassThrough( actor )) BaseClass::DispatchStartFace_Impl( scene, actor, actor2, event );
							};

	void			DispatchEndFace_Impl( CChoreoScene *scene, CBaseFlex *actor, CChoreoEvent *event )
							{
								if (PassThrough( actor )) BaseClass::DispatchEndFace_Impl( scene, actor, event );
							};

	void			DispatchStartSequence_Impl( CChoreoScene *scene, CBaseFlex *actor, CChoreoEvent *event )  { /* suppress */ };
	void			DispatchEndSequence_Impl( CChoreoScene *scene, CBaseFlex *actor, CChoreoEvent *event ) { /* suppress */ };
	void			DispatchPauseScene_Impl( CChoreoScene *scene, const char *parameters ) { /* suppress */ };

	void OnRestore_Impl();

	float			EstimateLength_Impl( void );

private:
	bool					PassThrough( CBaseFlex *actor );
};

// ==========================================================================================
// sound patches (former :soundent_ents)
// ==========================================================================================

class CCopyRecipientFilter : public IRecipientFilter
{
public:
	~CCopyRecipientFilter();
private:
public:
	DECLARE_SIMPLE_DATADESC();

	CCopyRecipientFilter() : m_Flags(0) {}

	void Init( IRecipientFilter *pSrc )
	{
		m_Flags = FLAG_ACTIVE;
		if ( pSrc->IsReliable() )
		{
			m_Flags |= FLAG_RELIABLE;
		}

		if ( pSrc->IsInitMessage() )
		{
			m_Flags |= FLAG_INIT_MESSAGE;
		}

		for ( int i = 0; i < pSrc->GetRecipientCount(); i++ )
		{
			int index = pSrc->GetRecipientIndex( i );

			if ( index >= 0 )
				m_Recipients.push_back( index );
		}
	}

	// The IRecipientFilter view of this filter (what the engine calls take).
	IRecipientFilter &AsFilter()
	{
		IRecipientFilter::m_bReliable = ( m_Flags & FLAG_RELIABLE ) != 0;
		IRecipientFilter::m_bInitMessage = ( m_Flags & FLAG_INIT_MESSAGE ) != 0;
		IRecipientFilter::m_Recipients = m_Recipients;
		return *this;
	}

	bool IsActive() const
	{
		return (m_Flags & FLAG_ACTIVE) != 0;
	}

	bool AddRecipient( CBasePlayer *player )
	{
		contract_assert( player );

		int index = player->entindex();

		if ( index < 0 )
			return false;

		// Already in list
		if ( ks::find_index( m_Recipients, index ) != -1 )
			return false;

		m_Recipients.push_back( index );
		return true;
	}

private:
	enum
	{
		FLAG_ACTIVE = 0x1,
		FLAG_RELIABLE = 0x2,
		FLAG_INIT_MESSAGE = 0x4,
	};

	int m_Flags;
	std::vector< int > m_Recipients;
};

class CSoundPatch : public ks::pooled< CSoundPatch >
{
public:
	DECLARE_SIMPLE_DATADESC();

	static int g_SoundPatchCount;
	CSoundPatch()
	{
		g_SoundPatchCount++;
		m_iszSoundName = NULL_STRING;
		m_iszSoundScriptName = NULL_STRING;
		m_flCloseCaptionDuration = soundpatch_captionlength.GetFloat();
		m_soundOrigin.Init();
		m_soundEntityIndex = -1;
		m_guid = -1;

		m_hSoundScriptHash = SOUNDEMITTER_INVALID_HASH;
		m_nSoundEntryVersion = 1;
	}
	~CSoundPatch()
	{
		g_SoundPatchCount--;
	}

	void	Init( IRecipientFilter *pFilter, CBaseEntity *pEnt, int channel, const char *pSoundName,
				soundlevel_t iSoundLevel, const Vector *pSoundOrigin, float scriptVolume = 1.0f );
	void	ChangePitch( float pitchTarget, float deltaTime );
	void	ChangeVolume( float volumeTarget, float deltaTime );
	void	FadeOut( float deltaTime, bool destroyOnFadeout );
	float	GetPitch( void );
	float	GetVolume( void );
	string_t GetName() { return m_iszSoundName; };

	string_t GetScriptName() { return m_iszSoundScriptName; }
	// UNDONE: Don't call this, use the controller to shut down
	void	Shutdown( void );
	bool	Update( float time, float deltaTime );
	void	Reset( void );
	void	StartSound( float flStartTime = 0 );
	void	ResumeSound( void );
	int		IsPlaying( void ) { return m_isPlaying; }
	float	GetShutdownTime( void ) const { return m_shutdownTime; } // TERROR: debugging
	void	AddPlayerPost( CBasePlayer *pPlayer );
	void	SetCloseCaptionDuration( float flDuration ) { m_flCloseCaptionDuration = flDuration; }

	void	SetBaseFlags( int iFlags ) { m_baseFlags = iFlags; }

	// Returns the ent index
	int		EntIndex() const;

private:
	// SoundPatches take volumes between 0 & 1, and use that to multiply the sounds.txt specified volume.
	// This function is an internal method of accessing the real volume passed into the engine (i.e. post multiply)
	float	GetVolumeForEngine( void );

private:
	CSoundEnvelope	m_pitch;
	CSoundEnvelope	m_volume;

	int				m_guid;
	soundlevel_t	m_soundlevel;
	float			m_shutdownTime;
	string_t		m_iszSoundName;
	string_t		m_iszSoundScriptName;
	HSOUNDSCRIPTHASH m_hSoundScriptHash;
	int             m_nSoundEntryVersion;
	EHANDLE			m_hEnt;
	int				m_entityChannel;
	int				m_soundEntityIndex;
	Vector			m_soundOrigin;
	int				m_flags;
	int				m_baseFlags;
	int				m_isPlaying;
	float			m_flScriptVolume;	// Volume for this sound in sounds.txt
	CCopyRecipientFilter m_Filter;

	float			m_flCloseCaptionDuration;

	private:
		static ks::fixed_pool s_Allocator;
		friend class ks::pooled< CSoundPatch >;
};

// ==========================================================================================
// Inline and template member definitions of this partition's classes (moved from the partitions that
// used to hold them: an inline definition must be reachable wherever the member is used).
// ==========================================================================================

//-----------------------------------------------------------------------------
// Purpose: Pauses or resumes entity i/o events. When paused, no outputs will
//			fire unless Debug_SetSteps is called with a nonzero step value.
// Input  : bPause - true to pause, false to resume.
//-----------------------------------------------------------------------------
void CBaseEntity::Debug_Pause(bool bPause)
{
	CBaseEntity::m_bDebugPause = bPause;
}

//-----------------------------------------------------------------------------
// Purpose: Returns true if entity i/o is paused, false if not.
//-----------------------------------------------------------------------------
bool CBaseEntity::Debug_IsPaused(void)
{
	return(CBaseEntity::m_bDebugPause);
}

//-----------------------------------------------------------------------------
// Purpose: Decrements the debug step counter. Used when the entity i/o system
//			is in single step mode, this is called every time an output is fired.
// Output : Returns true on to continue firing outputs, false to stop.
//-----------------------------------------------------------------------------
bool CBaseEntity::Debug_Step(void)
{
	if (CBaseEntity::m_nDebugSteps > 0)
	{
		CBaseEntity::m_nDebugSteps--;
	}
	return(CBaseEntity::m_nDebugSteps > 0);
}

//-----------------------------------------------------------------------------
// Purpose: Sets the number of entity outputs to allow to fire before pausing
//			the entity i/o system.
// Input  : nSteps - Number of steps to execute.
//-----------------------------------------------------------------------------
void CBaseEntity::Debug_SetSteps(int nSteps)
{
	CBaseEntity::m_nDebugSteps = nSteps;
}

//-----------------------------------------------------------------------------
// Purpose: Returns true if we should allow outputs to be fired, false if not.
//-----------------------------------------------------------------------------
bool CBaseEntity::Debug_ShouldStep(void)
{
	return(!CBaseEntity::m_bDebugPause || CBaseEntity::m_nDebugSteps > 0);
}

template <typename T>
inline bool CBaseEntity::Downcast( string_t iszClass, T **ppResult )
{
	if ( IDENT_STRINGS( iszClass, m_iClassname ) )
	{
		*ppResult = (T *)this;
		return true;
	}
	*ppResult = nullptr;
	return false;
}

//-----------------------------------------------------------------------------
// An inline version the game code can use
//-----------------------------------------------------------------------------





//-----------------------------------------------------------------------------
// AddOn related methods
//-----------------------------------------------------------------------------

const ResponseContext_t	*CBaseEntity::GetContextData( int index ) const
{
	return &m_ResponseContexts[index];
}

Vector	CBaseEntity::Forward() const __restrict__  ///< get my forward (+x) vector
{
	const matrix3x4_t &mat = EntityToWorldTransform();
	return Vector( mat[0][0], mat[1][0], mat[2][0] );
}

Vector	CBaseEntity::Left() const __restrict__     ///< get my left    (+y) vector
{
	const matrix3x4_t &mat = EntityToWorldTransform();
	return Vector( mat[0][1], mat[1][1], mat[2][1] );
}

Vector	CBaseEntity::Up() const  __restrict__      ///< get my up      (+z) vector
{
	const matrix3x4_t &mat = EntityToWorldTransform();
	return Vector( mat[0][2], mat[1][2], mat[2][2] );
}

//-----------------------------------------------------------------------------
// Purpose: Returns this variant as a vector.
//-----------------------------------------------------------------------------
void variant_t::Vector3D(Vector &vec) const
{
	if (( fieldType == FIELD_VECTOR ) || ( fieldType == FIELD_POSITION_VECTOR ))
	{
		vec[0] =  vecVal[0];
		vec[1] =  vecVal[1];
		vec[2] =  vecVal[2];
	}
	else
	{
		vec = vec3_origin;
	}
}

//-----------------------------------------------------------------------------
// Purpose: Returns this variant as an EHANDLE.
//-----------------------------------------------------------------------------
const CHandle<CBaseEntity> &variant_t::Entity(void) const
{
	if ( fieldType == FIELD_EHANDLE )
		return eVal;

	static const CHandle<CBaseEntity> hNull(INVALID_EHANDLE);
	return(hNull);
}

EXTERN_SEND_TABLE(DT_BasePlayer)

bool CBasePlayer::IsAutoKickDisabled( void ) const
{
	return m_autoKickDisabled;
}

void CBasePlayer::DisableAutoKick( bool disabled )
{
	m_autoKickDisabled = disabled;
}

void CBasePropDoor::SetDoorState( DoorState_t eDoorState )
{
	m_eDoorState = eDoorState;
}

bool CBasePropDoor::IsDoorOpen()
{
	return m_eDoorState == DOOR_STATE_OPEN;
}

bool CBasePropDoor::IsDoorAjar()
{
	return ( m_eDoorState == DOOR_STATE_AJAR );
}

bool CBasePropDoor::IsDoorOpening()
{
	return m_eDoorState == DOOR_STATE_OPENING;
}

bool CBasePropDoor::IsDoorClosed()
{
	return m_eDoorState == DOOR_STATE_CLOSED;
}

bool CBasePropDoor::IsDoorClosing()
{
	return m_eDoorState == DOOR_STATE_CLOSING;
}

CBaseEntity *CBasePropDoor::GetActivator()
{
	return m_hActivator;
}

bool CBasePropDoor::IsDoorBlocked() const
{
	return ( m_hBlocker != nullptr );
}

bool CBasePropDoor::IsPlayerOpening()
{
	return ( GetActivator() && GetActivator()->IsPlayer() );
}

bool CBasePropDoor::IsOpener(CBaseEntity *pEnt)
{
	return ( GetActivator() == pEnt );
}

float CNavArea::GetZ( const Vector * __restrict__ pos ) const __restrict__
{
	return GetZ( pos->x, pos->y );
}

float CNavArea::GetZ( const Vector & pos ) const __restrict__
{
	return GetZ( pos.x, pos.y );
}

float CBaseAnimating::GetPlaybackRate() const
{

	// Slow the animation while partially frozen
	return m_flPlaybackRate * clamp( 1.0f - m_flFrozen, 0.0f, 1.0f );
}

void CBaseAnimating::SetPlaybackRate( float rate )
{
	// if we start going in a new direction, the current animation isn't finished anymore
	m_bSequenceFinished = false;
	m_flPlaybackRate = rate;
}

[[gnu::always_inline]] inline void CAnimationLayer::SetSequence( int nSequence )
{
	m_nSequence = nSequence;
}

[[gnu::always_inline]] inline void CAnimationLayer::SetCycle( float flCycle )
{
	m_flCycle = flCycle;
}

[[gnu::always_inline]] inline void CAnimationLayer::SetWeight( float flWeight )
{
	m_flWeight = flWeight;
}

[[gnu::always_inline]] inline void CAnimationLayer::SetWeightDeltaRate( float flDelta )
{
	m_flWeightDeltaRate = flDelta;
}

[[gnu::always_inline]] inline void CAnimationLayer::SetPrevCycle( float flPrevCycle )
{
	m_flPrevCycle = flPrevCycle;
}

[[gnu::always_inline]] inline void CAnimationLayer::SetPlaybackRate( float flPlaybackRate )
{
	m_flPlaybackRate = flPlaybackRate;
}

[[gnu::always_inline]] inline int	CAnimationLayer::GetSequence( ) const
{
	return m_nSequence;
}

[[gnu::always_inline]] inline float CAnimationLayer::GetCycle( ) const
{
	return m_flCycle;
}

[[gnu::always_inline]] inline float CAnimationLayer::GetPrevCycle( ) const
{
	return m_flPrevCycle;
}

[[gnu::always_inline]] inline float CAnimationLayer::GetPlaybackRate( ) const
{
	return m_flPlaybackRate;
}

[[gnu::always_inline]] inline float CAnimationLayer::GetWeight( ) const
{
	return m_flWeight;
}

[[gnu::always_inline]] inline float CAnimationLayer::GetWeightDeltaRate( ) const
{
	return m_flWeightDeltaRate;
}

int CResponseQueue::GetNumExpresserTargets() const
{
	return std::ssize( m_ExpresserTargets );
}

CBaseEntity *CResponseQueue::GetExpresserHost(int which) const
{
	return m_ExpresserTargets[which];
}

//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
template <class BASE_NPC>
inline void CAI_ExpresserHost<BASE_NPC>::NoteSpeaking( float duration, float delay )
{
	this->GetExpresser()->NoteSpeaking( duration, delay );
}

//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
template <class BASE_NPC>
inline bool CAI_ExpresserHost<BASE_NPC>::Speak( AIConcept_t conc, const char *modifiers /*= NULL*/, char *pszOutResponseChosen /*=NULL*/, std::size_t bufsize /* = 0 */, IRecipientFilter *filter /* = NULL */ )
{
	contract_assert( this->GetExpresser()->GetOuter() == this );
	return this->GetExpresser()->SpeakWithoutFollowup( conc, modifiers, pszOutResponseChosen, bufsize, filter );
}

//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
template <class BASE_NPC>
inline bool CAI_ExpresserHost<BASE_NPC>::Speak( AIConcept_t conc, AI_CriteriaSet *pCriteria, char *pszOutResponseChosen /*=NULL*/, std::size_t bufsize /* = 0 */, IRecipientFilter *filter /* = NULL */ )
{
	contract_assert( this->GetExpresser()->GetOuter() == this );
	CMultiplayer_Expresser * const __restrict__ pExpresser = this->GetExpresser();
	conc.SetSpeaker( this );
	// add in any local criteria to the one passed on the command line.
	pExpresser->GatherCriteria( pCriteria, conc, nullptr );
	// call the "I have aleady gathered criteria" version of Expresser::Speak
	return pExpresser->Speak( conc, pCriteria, pszOutResponseChosen, bufsize, filter );
}

//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
template <class BASE_NPC>
inline int CAI_ExpresserHost<BASE_NPC>::PlaySentence( const char *pszSentence, float delay, float volume, soundlevel_t soundlevel, CBaseEntity *pListener )
{
	return this->GetExpresser()->SpeakRawSentence( pszSentence, delay, volume, soundlevel, pListener );
}

//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------

template <class BASE_NPC>
inline void CAI_ExpresserHost<BASE_NPC>::ModifyOrAppendCriteria_Impl( AI_CriteriaSet& criteriaSet )
{
	BaseClass::ModifyOrAppendCriteria_Impl( criteriaSet );


}

//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
template <class BASE_NPC>
inline void CAI_ExpresserHost<BASE_NPC>::GatherCriteria( AI_CriteriaSet *outputCriteria, const AIConcept_t &conc, const char *modifiers )
{
	return this->GetExpresser()->GatherCriteria( outputCriteria, conc, modifiers );
}

//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
template <class BASE_NPC>
inline bool CAI_ExpresserHost<BASE_NPC>::FindResponse( AI_Response &outResponse, AIConcept_t &conc, AI_CriteriaSet *criteria )
{
	return this->GetExpresser()->FindResponse( outResponse, conc, criteria );
}

//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
template <class BASE_NPC>
inline bool CAI_ExpresserHost<BASE_NPC>::SpeakDispatchResponse( AIConcept_t conc, AI_Response *response,  AI_CriteriaSet *criteria )
{
	if ( this->GetExpresser()->SpeakDispatchResponse( conc, response, criteria ) )
	{
		PostSpeakDispatchResponse( conc, response );
		return true;
	}

	return false;
}

//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
template <class BASE_NPC>
inline float CAI_ExpresserHost<BASE_NPC>::GetResponseDuration( AI_Response *response )
{
	return this->GetExpresser()->GetResponseDuration( response );
}

//-----------------------------------------------------------------------------
// Override of base entity response input handler
//-----------------------------------------------------------------------------
template <class BASE_NPC>
inline void CAI_ExpresserHost<BASE_NPC>::DispatchResponse_Impl( const char *conceptName )
	{
		Speak( (AIConcept_t)conceptName );
	}

// Definitions of the entity templates declared in :baseentity: they need the numeric kinds, and
// :baseentity cannot import this partition (this partition imports it).

//----------------------------------------------------------------------------------------------------------------
//----------------------------------------------------------------------------------------------------------------
/**
 * The base bot class from which bots for specific games are derived
 * A template is needed here because the CBot class must be derived from CBasePlayer,
 * but also may need to be derived from a more specific player class, such as CCSPlayer
 */

//-----------------------------------------------------------------------------------------------------------
//-----------------------------------------------------------------------------------------------------------
//
// Inlines
//

//--------------------------------------------------------------------------------------------------------------
template < class T >
inline void CBot<T>::SetModel_Impl( const char *modelName )
{
	BaseClass::SetModel_Impl( modelName );
}

//-----------------------------------------------------------------------------------------------------------
template < class T >
inline float CBot<T>::GetMoveSpeed( void )
{
	// dgoodenough - Fix GCC / MSVC difference
	// PS3_BUILDFIX
	// For reasons unknown, GCC requires an explicit this-> to be able to find this function, while MSVC doesn't.
	return this->MaxSpeed();
}

//-----------------------------------------------------------------------------------------------------------
template < class T >
inline void CBot<T>::Run( void )
{
	m_isRunning = true;
}

//-----------------------------------------------------------------------------------------------------------
template < class T >
inline void CBot<T>::Walk( void )
{
	m_isRunning = false;
}

//-----------------------------------------------------------------------------------------------------------
template < class T >
inline bool CBot<T>::IsActiveWeaponRecoilHigh( void ) const
{
	const QAngle &angles = const_cast< CBot<T> * >( this )->GetAimPunchAngle();
	const float highRecoil = -1.5f;
	return (angles.x < highRecoil);
}

//-----------------------------------------------------------------------------------------------------------
template < class T >
inline void CBot<T>::PushPostureContext( void )
{
	if (m_postureStackIndex == MAX_POSTURE_STACK)
	{
		PrintIfWatched( "PushPostureContext() overflow error!\n" );
		return;
	}

	m_postureStack[ m_postureStackIndex ].isRunning = m_isRunning;
	m_postureStack[ m_postureStackIndex ].isCrouching = m_isCrouching;
	++m_postureStackIndex;
}

//-----------------------------------------------------------------------------------------------------------
template < class T >
inline void CBot<T>::PopPostureContext( void )
{
	if (m_postureStackIndex == 0)
	{
		PrintIfWatched( "PopPostureContext() underflow error!\n" );
		m_isRunning = true;
		m_isCrouching = false;
		return;
	}

	--m_postureStackIndex;
	m_isRunning = m_postureStack[ m_postureStackIndex ].isRunning;
	m_isCrouching = m_postureStack[ m_postureStackIndex ].isCrouching;
}

//-----------------------------------------------------------------------------------------------------------
template < class T >
inline bool CBot<T>::IsPlayerFacingMe( CBasePlayer *other ) const
{
	// dgoodenough - Fix GCC / MSVC difference
	// PS3_BUILDFIX
	// For reasons unknown, GCC requires an explicit this-> to be able to find this function, while MSVC doesn't.
	Vector toOther = other->GetAbsOrigin() - this->GetAbsOrigin();

	Vector otherForward;
	AngleVectors( other->EyeAngles() + other->GetViewPunchAngle(), &otherForward );

	if (DotProduct( otherForward, toOther ) < 0.0f)
		return true;

	return false;
}

//-----------------------------------------------------------------------------------------------------------
template < class T >
inline bool CBot<T>::IsPlayerLookingAtMe( CBasePlayer *other, float cosTolerance ) const
{
	// dgoodenough - Fix GCC / MSVC difference
	// PS3_BUILDFIX
	// For reasons unknown, GCC requires an explicit this-> to be able to find this function, while MSVC doesn't.
	Vector toOther = other->GetAbsOrigin() - this->GetAbsOrigin();

	toOther.NormalizeInPlace();

	Vector otherForward;
	AngleVectors( other->EyeAngles() + other->GetViewPunchAngle(), &otherForward );

	// other player must be pointing nearly right at us to be "looking at" us
	if (DotProduct( otherForward, toOther ) < -cosTolerance)
		return true;

	return false;
}

//-----------------------------------------------------------------------------------------------------------
template < class T >
inline const Vector &CBot<T>::GetViewVector( void )
{
	// dgoodenough - Fix GCC / MSVC difference
	// PS3_BUILDFIX
	// For reasons unknown, GCC requires an explicit this-> to be able to find this function, while MSVC doesn't.
	AngleVectors( this->EyeAngles() + this->GetViewPunchAngle(), &m_viewForward );
	return m_viewForward;
}

//-----------------------------------------------------------------------------------------------------------
template < class T >
inline bool CBot<T>::IsLookingAtPosition( const Vector &pos, float angleTolerance ) const
{
	// forced to do this since many methods in CBaseEntity are not const, but should be
	CBot< T > *me = const_cast< CBot< T > * >( this );

	Vector to = pos - me->EyePosition();

	QAngle idealAngles;
	VectorAngles( to, idealAngles );

	QAngle viewAngles = me->EyeAngles();

	float deltaYaw = AngleNormalize( idealAngles.y - viewAngles.y );
	float deltaPitch = AngleNormalize( idealAngles.x - viewAngles.x );

	if (fabs( deltaYaw ) < angleTolerance && abs( deltaPitch ) < angleTolerance)
		return true;

	return false;
}

//--------------------------------------------------------------------------------------------------------------
template < class PlayerType >
inline CBot< PlayerType >::CBot( void )
{
	// the profile will be attached after this instance is constructed
	m_profile = nullptr;

	// assign this bot a unique ID
	static unsigned int nextID = 1;

	// wraparound (highly unlikely)
	if (nextID == 0)
		++nextID;

	m_id = nextID;
	++nextID;

	m_postureStackIndex = 0;
}

//--------------------------------------------------------------------------------------------------------------
template < class PlayerType >
inline CBot< PlayerType >::~CBot( void )
{
}

//--------------------------------------------------------------------------------------------------------------
/**
 * Prepare bot for action
 */
template < class PlayerType >
inline bool CBot< PlayerType >::Initialize( const BotProfile *profile, int team )
{
	m_profile = profile;
	return true;
}

/*
//--------------------------------------------------------------------------------------------------------------
template < class PlayerType >
inline void CBot< PlayerType >::BotThink( void )
{
float g_flBotFullThinkInterval	= 1.0 / 15.0;	// full AI at lower frequency (was 10 in GoldSrc)

	Upkeep();

	if (gpGlobals->curtime >= m_flNextFullBotThink)
	{
		m_flNextFullBotThink = gpGlobals->curtime + g_flBotFullThinkInterval;

		ResetCommand();
		Update();
	}

	UpdatePlayer();
}
*/

//--------------------------------------------------------------------------------------------------------------
template < class PlayerType >
inline void CBot< PlayerType >::MoveForward( void )
{
	m_forwardSpeed = static_cast< CCSBot * >( this )->GetMoveSpeed();
	SETBITS( m_buttonFlags, IN_FORWARD );

	// make mutually exclusive
	CLEARBITS( m_buttonFlags, IN_BACK );
}

//--------------------------------------------------------------------------------------------------------------
template < class PlayerType >
inline void CBot< PlayerType >::MoveBackward( void )
{
	m_forwardSpeed = -static_cast< CCSBot * >( this )->GetMoveSpeed();
	SETBITS( m_buttonFlags, IN_BACK );

	// make mutually exclusive
	CLEARBITS( m_buttonFlags, IN_FORWARD );
}

//--------------------------------------------------------------------------------------------------------------
template < class PlayerType >
inline void CBot< PlayerType >::StrafeLeft( void )
{
	m_strafeSpeed = -static_cast< CCSBot * >( this )->GetMoveSpeed();
	SETBITS( m_buttonFlags, IN_MOVELEFT );

	// make mutually exclusive
	CLEARBITS( m_buttonFlags, IN_MOVERIGHT );
}

//--------------------------------------------------------------------------------------------------------------
template < class PlayerType >
inline void CBot< PlayerType >::StrafeRight( void )
{
	m_strafeSpeed = static_cast< CCSBot * >( this )->GetMoveSpeed();
	SETBITS( m_buttonFlags, IN_MOVERIGHT );

	// make mutually exclusive
	CLEARBITS( m_buttonFlags, IN_MOVELEFT );
}

//--------------------------------------------------------------------------------------------------------------
template < class PlayerType >
inline bool CBot< PlayerType >::Jump( bool mustJump )
{
	if (IsJumping() || IsCrouching())
		return false;

	if (!mustJump)
	{
		const float minJumpInterval = 0.9f; // 1.5f;
		if (gpGlobals->curtime - m_jumpTimestamp < minJumpInterval)
			return false;
	}

	// still need sanity check for jumping frequency
	const float sanityInterval = 0.3f;
	if (gpGlobals->curtime - m_jumpTimestamp < sanityInterval)
		return false;

	// jump
	SETBITS( m_buttonFlags, IN_JUMP );
	m_jumpTimestamp = gpGlobals->curtime;
	return true;
}

//--------------------------------------------------------------------------------------------------------------
/**
 * Zero any MoveForward(), Jump(), etc
 */
template < class PlayerType >
void CBot< PlayerType >::ClearMovement( void )
{
	m_forwardSpeed = 0.0;
	m_strafeSpeed = 0.0;
	m_verticalSpeed	= 100.0; // stay at the top of water, so we don't drown.  TODO: swim logic
	m_buttonFlags &= ~(IN_FORWARD | IN_BACK | IN_LEFT | IN_RIGHT | IN_JUMP);
}

//--------------------------------------------------------------------------------------------------------------
/**
 * Returns true if we are in the midst of a jump
 */
template < class PlayerType >
inline bool CBot< PlayerType >::IsJumping( void )
{
	// if long time after last jump, we can't be jumping
	if (gpGlobals->curtime - m_jumpTimestamp > 3.0f)
		return false;

	// if we just jumped, we're still jumping
	if (gpGlobals->curtime - m_jumpTimestamp < 0.9f) // 1.0f
		return true;

	// a little after our jump, we're jumping until we hit the ground
	// dgoodenough - Fix GCC / MSVC difference
	// PS3_BUILDFIX
	// For reasons unknown, GCC requires an explicit this-> to be able to find this function, while MSVC doesn't.
	if (FBitSet( this->GetFlags(), FL_ONGROUND ))
		return false;

	return true;
}

//--------------------------------------------------------------------------------------------------------------
template < class PlayerType >
inline void CBot< PlayerType >::Crouch( void )
{
	m_isCrouching = true;
}

//--------------------------------------------------------------------------------------------------------------
template < class PlayerType >
inline void CBot< PlayerType >::StandUp( void )
{
	m_isCrouching = false;
}

//--------------------------------------------------------------------------------------------------------------
template < class PlayerType >
inline void CBot< PlayerType >::UseEnvironment( void )
{
	SETBITS( m_buttonFlags, IN_USE );
}

//--------------------------------------------------------------------------------------------------------------
template < class PlayerType >
inline void CBot< PlayerType >::PrimaryAttack( void )
{
	SETBITS( m_buttonFlags, IN_ATTACK );
}

//--------------------------------------------------------------------------------------------------------------
template < class PlayerType >
inline void CBot< PlayerType >::ClearPrimaryAttack( void )
{
	CLEARBITS( m_buttonFlags, IN_ATTACK );
}

//--------------------------------------------------------------------------------------------------------------
template < class PlayerType >
inline void CBot< PlayerType >::TogglePrimaryAttack( void )
{
	if (FBitSet( m_buttonFlags, IN_ATTACK ))
	{
		CLEARBITS( m_buttonFlags, IN_ATTACK );
	}
	else
	{
		SETBITS( m_buttonFlags, IN_ATTACK );
	}
}

//--------------------------------------------------------------------------------------------------------------
template < class PlayerType >
inline void CBot< PlayerType >::SecondaryAttack( void )
{
	SETBITS( m_buttonFlags, IN_ATTACK2 );
}

//--------------------------------------------------------------------------------------------------------------
template < class PlayerType >
inline void CBot< PlayerType >::Reload( void )
{
	SETBITS( m_buttonFlags, IN_RELOAD );
}

//--------------------------------------------------------------------------------------------------------------
/**
 * Returns ratio of ammo left to max ammo (1 = full clip, 0 = empty)
 */
template < class PlayerType >
inline float CBot< PlayerType >::GetActiveWeaponAmmoRatio( void ) const
{
	// dgoodenough - Fix GCC / MSVC difference
	// PS3_BUILDFIX
	// For reasons unknown, GCC requires an explicit this-> to be able to find this function, while MSVC doesn't.
	CWeaponCSBase *weapon = this->GetActiveCSWeapon();

	if (weapon == nullptr)
		return 0.0f;

	// weapons with no ammo are always full
	if (weapon->Clip1() < 0)
		return 1.0f;

	return (float)weapon->Clip1() / (float)weapon->GetMaxClip1();
}

//--------------------------------------------------------------------------------------------------------------
/**
 * Return true if active weapon has an empty clip
 */
template < class PlayerType >
inline bool CBot< PlayerType >::IsActiveWeaponClipEmpty( void ) const
{
	// dgoodenough - Fix GCC / MSVC difference
	// PS3_BUILDFIX
	// For reasons unknown, GCC requires an explicit this-> to be able to find this function, while MSVC doesn't.
	CWeaponCSBase *gun = this->GetActiveCSWeapon();

	if (gun && gun->Clip1() == 0)
		return true;

	return false;
}

//--------------------------------------------------------------------------------------------------------------
/**
 * Return true if active weapon has no ammo at all
 */
template < class PlayerType >
inline bool CBot< PlayerType >::IsActiveWeaponOutOfAmmo( void ) const
{
	// dgoodenough - Fix GCC / MSVC difference
	// PS3_BUILDFIX
	// For reasons unknown, GCC requires an explicit this-> to be able to find this function, while MSVC doesn't.
	CWeaponCSBase *weapon = this->GetActiveCSWeapon();
	if (weapon == nullptr)
		return true;

	return !weapon->HasAnyAmmo();
}

//--------------------------------------------------------------------------------------------------------------
/**
 * Return true if looking thru weapon's scope
 */
template < class PlayerType >
inline bool CBot< PlayerType >::IsUsingScope( void )
{
	// if our field of view is less than 90, we're looking thru a scope (maybe only true for CS...)
	// dgoodenough - Fix GCC / MSVC difference
	// PS3_BUILDFIX
	// For reasons unknown, GCC requires an explicit this-> to be able to find this function, while MSVC doesn't.
	if (this->GetFOV() < this->GetDefaultFOV())
		return true;

	return false;
}

//--------------------------------------------------------------------------------------------------------------
/**
 * Fill in a CUserCmd with our data
 */
template < class PlayerType >
inline void CBot< PlayerType >::BuildUserCmd( CUserCmd& cmd, const QAngle& viewangles, float forwardmove, float sidemove, float upmove, int buttons, byte impulse )
{
	cmd.Reset();
	cmd.command_number = gpGlobals->tickcount;
	cmd.forwardmove = forwardmove;
	cmd.sidemove = sidemove;
	cmd.upmove = upmove;
	cmd.buttons = buttons;
	cmd.impulse = impulse;

	VectorCopy( viewangles, cmd.viewangles );
	cmd.random_seed = random_valve->RandomInt( 0, 0x7fffffff );
}

//--------------------------------------------------------------------------------------------------------------
/**
 * Update player physics, movement, weapon firing commands, etc
 */
template < class PlayerType >
inline void CBot< PlayerType >::UpdatePlayer( void )
{
	if (m_isCrouching)
	{
		SETBITS( m_buttonFlags, IN_DUCK );
	}
	else if (!m_isRunning)
	{
		SETBITS( m_buttonFlags, IN_SPEED );
	}

	// dgoodenough - Fix GCC / MSVC difference
	// PS3_BUILDFIX
	// For reasons unknown, GCC requires an explicit this-> to be able to find this function, while MSVC doesn't.
	if ( this->IsEFlagSet(EFL_BOT_FROZEN) )
	{
		m_buttonFlags = 0; // Freeze.
		m_forwardSpeed = 0;
		m_strafeSpeed = 0;
		m_verticalSpeed = 0;
	}

	// Fill in a CUserCmd with our data
	// dgoodenough - Fix GCC / MSVC difference
	// PS3_BUILDFIX
	// For reasons unknown, GCC requires an explicit this-> to be able to find this function, while MSVC doesn't.
	static_cast< CCSBot * >( this )->BuildUserCmd( m_userCmd, this->EyeAngles(), m_forwardSpeed, m_strafeSpeed, m_verticalSpeed, m_buttonFlags, 0 );

	static_cast< CCSBot * >( this )->AvoidPlayers( &m_userCmd );

	// Save off the CUserCmd to execute later
	// dgoodenough - Fix GCC / MSVC difference
	// PS3_BUILDFIX
	// For reasons unknown, GCC requires an explicit this-> to be able to find this function, while MSVC doesn't.
	this->ProcessUsercmds( &m_userCmd, 1, 1, 0, false );
}

//--------------------------------------------------------------------------------------------------------------
template < class PlayerType >
inline void CBot< PlayerType >::ResetCommand( void )
{
	m_forwardSpeed = 0.0;
	m_strafeSpeed = 0.0;
	m_verticalSpeed	= 100.0; // stay at the top of water, so we don't drown.  TODO: swim logic
	m_buttonFlags = 0;
}

//--------------------------------------------------------------------------------------------------------------
/**
 * Returns the number of tokens in the command string
 */
template < class PlayerType >
inline int CBot< PlayerType >::Cmd_Argc()
{
	return std::ssize( m_args );
}

//--------------------------------------------------------------------------------------------------------------
/**
 * Retrieves a specified token
 */
template < class PlayerType >
inline char * CBot< PlayerType >::Cmd_Argv( int argc )
{
	if ( argc < 0 || argc >= std::ssize( m_args ) )
		return nullptr;
	return m_args[argc];
}

//--------------------------------------------------------------------------------------------------------------
/**
 * Returns TRUE if given entity is our enemy
 */
template < class PlayerType >
inline bool CBot< PlayerType >::IsEnemy( CBaseEntity *ent ) const
{
	// only Players (real and AI) can be enemies
	if (!ent->IsPlayer())
		return false;

	// corpses are no threat
	if (!ent->IsAlive())
		return false;

	CBasePlayer *player = static_cast<CBasePlayer *>( ent );

	// if they are on our team, they are our friends
	// dgoodenough - Fix GCC / MSVC difference
	// PS3_BUILDFIX
	// For reasons unknown, GCC requires an explicit this-> to be able to find this function, while MSVC doesn't.
	if (player->GetTeamNumber() == this->GetTeamNumber())
		return false;

	// yep, we hate 'em
	return true;
}
