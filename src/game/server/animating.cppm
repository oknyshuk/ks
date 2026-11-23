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
#include "shareddefs.h"
#include "cmodel.h"
#include "ispatialpartition.h"
#include "vphysics/object_hash.h"
#include "SoundEmitterSystem/isoundemittersystembase.h"
#include "rope_shared.h"
#include "videocfg/videocfg.h"
module ks.server:animating;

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
import ks.core.color;
import ks.core.dbg;
import ks.tier1.memstack;
import ks.tier1.generichash;
import ks.tier1.vector_ops;
import ks.tier1.icvar;
import ks.tier1.registry;
import ks.math.pfns;
import ks.vstdlib.callqueue;
import :core_types;
import :entity;
import :entity_core;
import :entity_handle;
import :entity_io;
import :game_system;
import :physics;
import :shared_defs;
import :weapon_info;

using namespace ::ks::reflect;

EXTERN_SEND_TABLE(DT_BaseAnimating);



class CRagdollMagnet : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CRagdollMagnet > m_kindStamp{ this };
public:
	DECLARE_CLASS( CRagdollMagnet, CPointEntity );
	DECLARE_DATADESC();

	Vector GetForceVector( CBaseEntity *pNPC );
	float GetRadius( void ) { return m_radius; }
	Vector GetAxisVector( void ) { return m_axis - GetAbsOrigin(); }
	float DistToPoint( const Vector &vecPoint );

	bool IsEnabled( void ) { return !m_bDisabled; }
	
	int IsBarMagnet( void ) { return (m_spawnflags & SF_RAGDOLLMAGNET_BAR); }

	static CRagdollMagnet *FindBestMagnet( CBaseEntity *pNPC );

	void Enable( bool bEnable ) { m_bDisabled = !bEnable; }

	// Inputs
	[[= ks::reflect::Input{ .name = "Enable", .type = FIELD_VOID } ]] void InputEnable( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Disable", .type = FIELD_VOID } ]] void InputDisable( inputdata_t &inputdata );

private:
	[[= ks::reflect::Key{ .name = "StartDisabled" } ]] bool	m_bDisabled;
	[[= ks::reflect::Key{ .name = "radius" } ]] float	m_radius;
	[[= ks::reflect::Key{ .name = "force" } ]] float	m_force;
	[[= ks::reflect::Key{ .name = "axis" } ]] Vector	m_axis;
};





// Purpose: System to generate events as specified entities become visible to players.

// A callback which will automatically be used instead of generating the generic
// 'on_entity_visible' game event. Often used so that the entity can generate
// its own, more unique game event. 
// Return true if you want the generic event generated after the callback
// Return false if you do not want the generic event generated
typedef bool (*VisibilityMonitorCallback)( CBaseEntity *pVisibleEntity, CBasePlayer *pViewingPlayer );

// This callback tells us which object is being seen, and by which client. The callback returns 'true'
// to allow visibility monitor to acknowledge the event, or false to suppress the event.
typedef bool (*VisibilityMonitorEvaluator)( CBaseEntity *pVisibleEntity, CBasePlayer *pViewingPlayer );

extern void VisibilityMonitor_AddEntity( CBaseEntity *pEntity, float flMinDist, VisibilityMonitorCallback pfnCallback, VisibilityMonitorEvaluator pfnEvaluator );

extern void VisibilityMonitor_AddEntity_NotVisibleThroughGlass( CBaseEntity *pEntity, float flMinDist, VisibilityMonitorCallback pfnCallback, VisibilityMonitorEvaluator pfnEvaluator );

extern void VisibilityMonitor_RemoveEntity( CBaseEntity *pEntity );


enum GibType_e
{
	GIB_HUMAN,
	GIB_ALIEN,
};

class CGib : public CBaseAnimating,
			 public CDefaultPlayerPickupVPhysics
{
	[[no_unique_address]] ks::kind_stamp< CGib > m_kindStamp{ this };
public:
	DECLARE_CLASS( CGib, CBaseAnimating );

	~CGib( void );

	void Spawn( const char *szGibModel, float flLifetime = 25.0f );

	void InitGib( CBaseEntity *pVictim, float fMaxVelocity, float fMinVelocity );
	void BounceGibTouch ( CBaseEntity *pOther );
	void StickyGibTouch ( CBaseEntity *pOther );
	void WaitTillLand( void );
	void DieThink( void );
	void LimitVelocity( void );
	bool SUB_AllowedToFade_Impl( void );

	void Use_Impl( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );

	int	ObjectCaps_Impl( void ) { return (BaseClass::ObjectCaps_Impl() & ~FCAP_ACROSS_TRANSITION) | FCAP_DONT_SAVE | FCAP_IMPULSE_USE; }
	static	void SpawnHeadGib( CBaseEntity *pVictim );
	static	void SpawnRandomGibs( CBaseEntity *pVictim, int cGibs, GibType_e eGibType );
	static  void SpawnStickyGibs( CBaseEntity *pVictim, Vector vecOrigin, int cGibs );
	static	void SpawnSpecificGibs( CBaseEntity *pVictim, int nNumGibs, float fMaxVelocity, float fMinVelocity, const char* cModelName, float flLifetime = 25);

	void SetPhysicsAttacker( CBasePlayer *pEntity, float flTime );
	void OnPhysGunPickup_Impl( CBasePlayer *pPhysGunUser, PhysGunPickup_t reason );
	void OnPhysGunDrop_Impl( CBasePlayer *pPhysGunUser, PhysGunDrop_t reason );
	CBasePlayer *HasPhysicsAttacker_Impl( float dt );

	void SetSprite( CBaseEntity *pSprite )
	{
		m_hSprite = pSprite;	
	}

	CBaseEntity *GetSprite( void )
	{
		return m_hSprite.Get();
	}

	void SetFlame( CBaseEntity *pFlame )
	{
		m_hFlame = pFlame;	
	}

	CBaseEntity *GetFlame( void )
	{
		return m_hFlame.Get();
	}

public:
	void SetBloodColor( int nBloodColor );

	int		m_cBloodDecals;
	int		m_material;
	float	m_lifeTime;
	bool	m_bForceRemove;

	CHandle<CBasePlayer>	m_hPhysicsAttacker;
	float					m_flLastPhysicsInfluenceTime;

private:
	// A little piece of duplicated code
	void AdjustVelocityBasedOnHealth( int nHealth, Vector &vecVelocity );
	int		m_bloodColor;

	EHANDLE m_hSprite;
	EHANDLE m_hFlame;

	// Limit the max number of extant Gibs (mainly a memory issue):
	static const int MAX_CONCURRENT_GIBS = 75;
	static std::vector< EHANDLE > s_ExtantGibs;
};

class CRagGib : public CBaseAnimating
{
	[[no_unique_address]] ks::kind_stamp< CRagGib > m_kindStamp{ this };
public:
	DECLARE_CLASS( CRagGib, CBaseAnimating );

	void Spawn( const char *szModel, const Vector &vecOrigin, const Vector &vecForce, float flFadeTime );
};

// Purpose: work in progress


struct ragdollelement_t
{
	Vector				originParentSpace;
	IPhysicsObject		*pObject;		// all valid elements have an object
	IPhysicsConstraint	*pConstraint;	// all valid elements have a constraint (except the root)
	int					parentIndex;
};

struct ragdoll_t
{
	int						listCount;
	bool					allowStretch;
	bool					unused;
	IPhysicsConstraintGroup *pGroup;
	// store these in separate arrays for save/load
	ragdollelement_t 	list[RAGDOLL_MAX_ELEMENTS];
	int					boneIndex[RAGDOLL_MAX_ELEMENTS];
	ragdollanimatedfriction_t animfriction;
};

struct ragdollparams_t
{
	void		*pGameData;
	vcollide_t	*pCollide;
	CStudioHdr	*pStudioHdr;
	int			modelIndex;
	Vector		forcePosition;
	Vector		forceVector;
	int			forceBoneIndex;
	const matrix3x4_t *pCurrentBones;
	float		jointFrictionScale;
	bool		allowStretch;
	bool		fixedConstraints;
};

class CRagdollEntry
{
public:
	CRagdollEntry( CBaseAnimating *pRagdoll, float flForcedRetireTime ) : m_hRagdoll( pRagdoll ), m_flForcedRetireTime( flForcedRetireTime )
	{
	}
	CBaseAnimating* Get() { return m_hRagdoll.Get(); }
	float GetForcedRetireTime() { return m_flForcedRetireTime; }

private:
	CHandle<CBaseAnimating> m_hRagdoll;
	float m_flForcedRetireTime;
};

//-----------------------------------------------------------------------------
// This hooks the main game systems callbacks to allow the AI system to manage memory
//-----------------------------------------------------------------------------
class CRagdollLRURetirement : public CAutoGameSystemPerFrame
{
public:
	CRagdollLRURetirement( char const *name );

	// Methods of IGameSystem
	void Update( float frametime );
	void FrameUpdatePostEntityThink_Impl( void );

	// Move it to the top of the LRU
	void MoveToTopOfLRU( CBaseAnimating *pRagdoll, bool bImportant = false, float flForcedRetireTime = 0.0f );
	void SetMaxRagdollCount( int iMaxCount ){ m_iMaxRagdolls = iMaxCount; }

	void LevelInitPreEntity_Impl( void );
	int CountRagdolls( bool bOnlySimulatingRagdolls ) { return bOnlySimulatingRagdolls ? m_iSimulatedRagdollCount : m_iRagdollCount; }

private:
	typedef CHandle<CBaseAnimating> CRagdollHandle;
	std::vector< CRagdollEntry > m_LRU; 
	std::vector< CRagdollEntry > m_LRUImportantRagdolls; 

	int m_iMaxRagdolls;
	int m_iSimulatedRagdollCount;
	int m_iRagdollCount;
};

extern CRagdollLRURetirement s_RagdollLRU;

// Manages ragdolls fading for the low violence versions
class CRagdollLowViolenceManager
{
public:
	CRagdollLowViolenceManager(){ m_bLowViolence = false; }
	// Turn the low violence ragdoll stuff off if we're in the HL2 Citadel maps because
	// the player has the super gravity gun and fading ragdolls will break things.
	void SetLowViolence( const char *pMapName );
	bool IsLowViolence( void ){ return m_bLowViolence; }

private:
	bool m_bLowViolence;
};

extern CRagdollLowViolenceManager g_RagdollLVManager;

bool RagdollCreate( ragdoll_t &ragdoll, const ragdollparams_t &params, IPhysicsEnvironment *pPhysEnv );

void RagdollActivate( ragdoll_t &ragdoll, vcollide_t *pCollide, int modelIndex, bool bForceWake = true );

void RagdollSetupCollisions( ragdoll_t &ragdoll, vcollide_t *pCollide, int modelIndex );

void RagdollDestroy( ragdoll_t &ragdoll );

// Gets the bone matrix for a ragdoll object
// NOTE: This is different than the object's position because it is
// forced to be rigidly attached in parent space
bool RagdollGetBoneMatrix( const ragdoll_t &ragdoll, CBoneAccessor &pBoneToWorld, int objectIndex );

// Parse the ragdoll and obtain the mapping from each physics element index to a bone index
// returns num phys elements
int RagdollExtractBoneIndices( int *boneIndexOut, CStudioHdr *pStudioHdr, vcollide_t *pCollide );

// computes an exact bbox of the ragdoll's physics objects
void RagdollComputeExactBbox( const ragdoll_t &ragdoll, const Vector &origin, Vector &outMins, Vector &outMaxs );

void RagdollComputeApproximateBbox( const ragdoll_t &ragdoll, const Vector &origin, Vector &outMins, Vector &outMaxs );

bool RagdollIsAsleep( const ragdoll_t &ragdoll );

void RagdollSetupAnimatedFriction( IPhysicsEnvironment *pPhysEnv, ragdoll_t *ragdoll, int iModelIndex );

void RagdollApplyAnimationAsVelocity( ragdoll_t &ragdoll, const matrix3x4_t *pBoneToWorld );

void RagdollApplyAnimationAsVelocity( ragdoll_t &ragdoll, const matrix3x4_t *pPrevBones, const matrix3x4_t *pCurrentBones, float dt );

void RagdollSolveSeparation( ragdoll_t &ragdoll, CBaseEntity *pEntity );




//-----------------------------------------------------------------------------
// Set this spawnflag before calling Spawn to get electrical effects
//-----------------------------------------------------------------------------
inline constexpr auto SF_RAGDOLL_BOOGIE_ELECTRICAL = 0x10000;

inline constexpr auto SF_RAGDOLL_BOOGIE_ELECTRICAL_NARROW_BEAM = 0x20000;

//-----------------------------------------------------------------------------
// Makes ragdolls DANCE!
//-----------------------------------------------------------------------------
class CRagdollBoogie : public CBaseEntity 
{
	[[no_unique_address]] ks::kind_stamp< CRagdollBoogie > m_kindStamp{ this };
	DECLARE_CLASS( CRagdollBoogie, CBaseEntity );

public:
	static CRagdollBoogie	*Create( CBaseEntity *pTarget, float flMagnitude, float flStartTime, float flLengthTime = 0.0f, int nSpawnFlags = 0 );
	static void IncrementSuppressionCount( CBaseEntity *pTarget );
	static void DecrementSuppressionCount( CBaseEntity *pTarget );

	void Precache_Impl();
	void Spawn_Impl();

private:
	void	AttachToEntity( CBaseEntity *pTarget );
	void	SetBoogieTime( float flStartTime, float flLengthTime );
	void	SetMagnitude( float flMagnitude );
	void	BoogieThink( void );
	void	ZapThink();
	
	float m_flStartTime;
	float m_flBoogieLength;
	float m_flMagnitude;
	int	m_nSuppressionCount;
};

bool VScriptServerReplaceClosures( const char *pszScriptName, HSCRIPT hScope, bool bWarnMissing = false );

EXTERN_SEND_TABLE(DT_BaseAnimatingOverlay);






// If a guy is moving slower than this, then he's considered to not be moving
// (so he goes to his idle animation at full playback rate rather than his walk 
// animation at low playback rate).
inline constexpr auto MOVING_MINIMUM_SPEED = 0.5f;

inline constexpr auto FOOTPLANT_MINIMUM_SPEED = 0.1f;

inline constexpr auto MAIN_IDLE_SEQUENCE_LAYER = 0; // For 8-way blended models, this layer blends an idle on top of the run/walk animation to simulate a 9-way blend.

									// For 9-way blended models, we don't use this layer.

inline constexpr auto AIMSEQUENCE_LAYER = 1; // Aim sequence uses layers 0 and 1 for the weapon idle animation (needs 2 layers so it can blend).

inline constexpr auto NUM_AIMSEQUENCE_LAYERS = 2; // Then it uses layers 2 and 3 to blend in the weapon run/walk/crouchwalk animation.

// cstrike15/cs_playeranimstate.cpp
CCSPlayerAnimState* CreatePlayerAnimState( CBaseAnimatingOverlay *pEntity, ICSPlayerAnimStateHelpers *pHelpers, LegAnimType_t legAnimType, bool bUseAimSequences );

CCSPlayerAnimState* CreateHostageAnimState( CBaseAnimatingOverlay *pEntity, ICSPlayerAnimStateHelpers *pHelpers, LegAnimType_t legAnimType, bool bUseAimSequences );

extern float g_flLastBodyPitch, g_flLastBodyYaw, m_flLastMoveYaw;






// Type of frequency modulations
enum PoseController_FModType_t
{
	POSECONTROLLER_FMODTYPE_NONE = 0,
	POSECONTROLLER_FMODTYPE_SINE,
	POSECONTROLLER_FMODTYPE_SQUARE,
	POSECONTROLLER_FMODTYPE_TRIANGLE,
	POSECONTROLLER_FMODTYPE_SAWTOOTH,
	POSECONTROLLER_FMODTYPE_NOISE,

	POSECONTROLLER_FMODTYPE_TOTAL,
};

//-----------------------------------------------------------------------------
// SERVER CLASS
//-----------------------------------------------------------------------------

inline constexpr auto MAX_POSE_CYCLE_FREQUENCY = 10.0f;

inline constexpr auto MAX_POSE_FMOD_AMPLITUDE = 10.0f;

inline constexpr auto MAX_POSE_FMOD_RATE = 10.0f;

inline constexpr auto MAX_POSE_INTERPOLATION_TIME = 10.0f;

class CPoseController : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CPoseController > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	CPoseController();
	~CPoseController();
private:
	[[= ks::reflect::NetTable{ .name = "DT_PoseController" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CPoseController, CBaseEntity );
	DECLARE_SERVERCLASS();
	DECLARE_DATADESC();

	 void Spawn_Impl( void );

	void Think_Impl( void );

	void BuildPropList( void );
	void BuildPoseIndexList( void );
	void SetPoseIndex( int i, int iValue );
	void SetCurrentPose( float fCurrentPoseValue );

	float GetPoseValue( void );

	void SetProp( CBaseAnimating *pProp );
	void SetPropName( const char *pName );
	void SetPoseParameterName( const char *pName );
	void SetPoseValue( float fValue );
	void SetInterpolationTime( float fValue );
	void SetInterpolationWrap( bool bWrap );
	void SetCycleFrequency( float fValue );
	void SetFModType( int nType );
	void SetFModTimeOffset( float fValue );
	void SetFModRate( float fValue );
	void SetFModAmplitude( float fValue );
	void RandomizeFMod( float fExtremeness );

	// Input handlers
	[[= ks::reflect::Input{ .name = "SetPoseParameterName", .type = FIELD_STRING } ]] void InputSetPoseParameterName( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetPoseValue", .type = FIELD_FLOAT } ]] void InputSetPoseValue( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetInterpolationTime", .type = FIELD_FLOAT } ]] void InputSetInterpolationTime( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetCycleFrequency", .type = FIELD_FLOAT } ]] void InputSetCycleFrequency( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetFModType", .type = FIELD_INTEGER } ]] void InputSetFModType( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetFModTimeOffset", .type = FIELD_FLOAT } ]] void InputSetFModTimeOffset( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetFModRate", .type = FIELD_FLOAT } ]] void InputSetFModRate( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetFModAmplitude", .type = FIELD_FLOAT } ]] void InputSetFModAmplitude( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "RandomizeFMod", .type = FIELD_FLOAT } ]] void InputRandomizeFMod( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "GetFMod", .type = FIELD_VOID } ]] void InputGetFMod( inputdata_t &inputdata );

private:

	[[= ks::reflect::Net{} ]] ks::net::array< EHANDLE, MAX_POSE_CONTROLLED_PROPS > m_hProps{ this };				// Handles to controlled models
	[[= ks::reflect::Net{ .bits = 5, .flags = SPROP_UNSIGNED } ]] ks::net::array< unsigned char, MAX_POSE_CONTROLLED_PROPS > m_chPoseIndex{ this };	// Pose parameter indices for each model

	bool		m_bDisablePropLookup;

	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bPoseValueParity{ this };

	[[= ks::reflect::Key{ .name = "PropName" } ]] string_t	m_iszPropName;				// Targetname of the models to control
	[[= ks::reflect::Key{ .name = "PoseParameterName" } ]] string_t	m_iszPoseParameterName;		// Pose parameter name to control

	[[= ks::reflect::Net{ .bits = 11, .low = 0.0f, .high = 1.0f } ]] [[= ks::reflect::Key{ .name = "PoseValue" } ]] ks::net::var< float > m_fPoseValue{ this };			// Normalized pose parameter value (maps to each pose parameter's min and max range)
	[[= ks::reflect::Net{ .bits = 11, .low = 0.0f, .high = MAX_POSE_INTERPOLATION_TIME } ]] [[= ks::reflect::Key{ .name = "InterpolationTime" } ]] ks::net::var< float > m_fInterpolationTime{ this };	// Interpolation speed for client matching absolute pose values
	[[= ks::reflect::Net{} ]] [[= ks::reflect::Key{ .name = "InterpolationWrap" } ]] ks::net::var< bool > m_bInterpolationWrap{ this };	// Interpolation for the client wraps 0 to 1.

	[[= ks::reflect::Net{ .bits = 11, .low = -MAX_POSE_CYCLE_FREQUENCY, .high = MAX_POSE_CYCLE_FREQUENCY } ]] [[= ks::reflect::Key{ .name = "CycleFrequency" } ]] ks::net::var< float > m_fCycleFrequency{ this };	// Cycles per second

	// Frequency modulation variables
	[[= ks::reflect::Net{ .bits = 3, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Key{ .name = "FModType" } ]] ks::net::var< PoseController_FModType_t > m_nFModType{ this };
	[[= ks::reflect::Net{ .bits = 11, .low = -1.0f, .high = 1.0f } ]] [[= ks::reflect::Key{ .name = "FModTimeOffset" } ]] ks::net::var< float > m_fFModTimeOffset{ this };
	[[= ks::reflect::Net{ .bits = 11, .low = -MAX_POSE_FMOD_RATE, .high = MAX_POSE_FMOD_RATE } ]] [[= ks::reflect::Key{ .name = "FModRate" } ]] ks::net::var< float > m_fFModRate{ this };
	[[= ks::reflect::Net{ .bits = 11, .low = 0.0f, .high = MAX_POSE_FMOD_AMPLITUDE } ]] [[= ks::reflect::Key{ .name = "FModAmplitude" } ]] ks::net::var< float > m_fFModAmplitude{ this };
};





// Purpose: Point entity used to create templates out of other entities or groups of entities

inline constexpr auto MAX_NUM_TEMPLATES = 16;

// NOTE: The table of watchers is NOT saved/loaded!  Recreate these links on restore
void ReportPositionChanged( CBaseEntity *pMovedEntity );

void WatchPositionChanges( CBaseEntity *pWatcher, CBaseEntity *pMovingEntity );

void RemovePositionWatcher( CBaseEntity *pWatcher, CBaseEntity *pMovingEntity );

// inherit from this interface to be able to call WatchPositionChanges
class IVPhysicsWatcher : public IWatcherCallback
{
public:
	void NotifyVPhysicsStateChanged( IPhysicsObject *pPhysics, CBaseEntity *pEntity, bool bAwake );
	void NotifyVPhysicsStateChanged_Impl( IPhysicsObject *pPhysics, CBaseEntity *pEntity, bool bAwake ) = delete;

	// The implementing entity class (see IPositionWatcher).
	std::uint16_t m_mixinKind = 0;
};

// NOTE: The table of watchers is NOT saved/loaded!  Recreate these links on restore
void ReportVPhysicsStateChanged( IPhysicsObject *pPhysics, CBaseEntity *pEntity, bool bAwake );

void WatchVPhysicsStateChanges( CBaseEntity *pWatcher, CBaseEntity *pPhysicsEntity );

void RemoveVPhysicsStateWatcher( CBaseEntity *pWatcher, CBaseEntity *pPhysicsEntity );





// Spawn Flags
inline constexpr auto SF_POSTPROCESS_MASTER = 0x0001;

class CEntityDissolve : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CEntityDissolve > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_EntityDissolve" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_SERVERCLASS();
	DECLARE_CLASS( CEntityDissolve, CBaseEntity );

	CEntityDissolve( void );
	~CEntityDissolve( void );

	static CEntityDissolve	*Create( CBaseEntity *pTarget, const char *pMaterialName, 
		float flStartTime, int nDissolveType = 0, bool *pRagdollCreated = nullptr );
	static CEntityDissolve	*Create( CBaseEntity *pTarget, CBaseEntity *pSource );
	
	void	Precache_Impl();
	void	Spawn_Impl();
	void	AttachToEntity( CBaseEntity *pTarget );
	void	SetStartTime( float flStartTime );
	void	SetDissolverOrigin( Vector vOrigin ) { m_vDissolverOrigin = vOrigin; }
	void	SetMagnitude( int iMagnitude ){ m_nMagnitude = iMagnitude; }
	void	SetDissolveType( int iType ) { m_nDissolveType = iType;	}

	Vector	GetDissolverOrigin( void );
	int		GetMagnitude( void ) { return m_nMagnitude;	}
	int		GetDissolveType( void ) { return m_nDissolveType;	}

	DECLARE_DATADESC();

	[[= ks::reflect::As{ FIELD_TIME } ]] [[= ks::reflect::Net{} ]] ks::net::var< float > m_flStartTime{ this };
	[[= ks::reflect::Net{ .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_flFadeInStart{ this };
	[[= ks::reflect::Net{ .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_flFadeInLength{ this };
	[[= ks::reflect::Net{ .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_flFadeOutModelStart{ this };
	[[= ks::reflect::Net{ .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_flFadeOutModelLength{ this };
	[[= ks::reflect::Net{ .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_flFadeOutStart{ this };
	[[= ks::reflect::Net{ .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_flFadeOutLength{ this };

protected:
	[[= ks::reflect::Input{ .name = "Dissolve", .type = FIELD_STRING } ]] void	InputDissolve( inputdata_t &inputdata );
	void	DissolveThink( void );
	void	ElectrocuteThink( void );

	[[= ks::reflect::Net{ .bits = ENTITY_DISSOLVE_BITS, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Key{ .name = "dissolvetype" } ]] ks::net::var< int > m_nDissolveType{ this };
	[[= ks::reflect::Net{ .flags = SPROP_NOSCALE } ]] ks::net::vec< Vector > m_vDissolverOrigin{ this };
	[[= ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Key{ .name = "magnitude" } ]] ks::net::var< int > m_nMagnitude{ this };
};




inline constexpr auto FLAME_DAMAGE_INTERVAL = 0.2f; // How often to deal damage.

inline constexpr auto FLAME_DIRECT_DAMAGE_PER_SEC = 5.0f;

inline constexpr auto FLAME_RADIUS_DAMAGE_PER_SEC = 4.0f;

inline constexpr auto FLAME_DIRECT_DAMAGE = ( FLAME_DIRECT_DAMAGE_PER_SEC * FLAME_DAMAGE_INTERVAL );

inline constexpr auto FLAME_RADIUS_DAMAGE = ( FLAME_RADIUS_DAMAGE_PER_SEC * FLAME_DAMAGE_INTERVAL );

inline constexpr auto FLAME_MAX_LIFETIME_ON_DEAD_NPCS = 10.0f;

class CEntityFlame : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CEntityFlame > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	~CEntityFlame();
private:
	[[= ks::reflect::NetTable{ .name = "DT_EntityFlame" } ]]
	static constexpr bool ks_class = true;

	DECLARE_SERVERCLASS();
	DECLARE_CLASS( CEntityFlame, CBaseEntity );

public:
	static CEntityFlame	*Create( CBaseEntity *pTarget, float flLifetime, float flSize = 0.0f, bool bUseHitboxes = true );

	CEntityFlame( void );

	void	AttachToEntity( CBaseEntity *pTarget );
	void	SetLifetime( float lifetime );
	void	SetUseHitboxes( bool use );

	void	SetNumHitboxFires( int iNumHitBoxFires );
	void	SetHitboxFireScale( float flHitboxFireScale );

	float	GetRemainingLife( void ) const;
	int		GetNumHitboxFires( void );
	float	GetHitboxFireScale( void );

	void Precache_Impl();
	void UpdateOnRemove_Impl();

	void Spawn_Impl();
	void Activate_Impl();

	void	UseCheapEffect( bool bCheap );

	void	SetSize( float size ) { m_flSize = size; }
	
	void	SetAttacker( CBaseEntity *pAttacker ) { m_hAttacker = pAttacker; }
	CBaseEntity *GetAttacker( void ) const;

protected:
	void	FlameThink( void );

	[[= ks::reflect::Net{} ]] ks::net::handle< CBaseEntity > m_hEntAttached{ this };		// The entity that we are burning (attached to).
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bCheapEffect{ this };

	ks::net::var< float > m_flSize{ this };
	ks::net::var< bool > m_bUseHitboxes{ this };
	ks::net::var< int > m_iNumHitboxFires{ this };
	ks::net::var< float > m_flHitboxFireScale{ this };

	[[= ks::reflect::Key{ .name = "lifetime" } ]] ks::net::var< float > m_flLifetime{ this };
	string_t	m_iszPlayingSound;	// Track the sound so we can StopSound later

	EHANDLE m_hAttacker;

	int m_iDangerSound;
	bool m_bPlayingSound;
};






class CEntityFreezing : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CEntityFreezing > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	CEntityFreezing();
	~CEntityFreezing();
private:
	[[= ks::reflect::NetTable{ .name = "DT_EntityFreezing" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_SERVERCLASS();
	DECLARE_CLASS( CEntityFreezing, CBaseEntity );

	static CEntityFreezing	*Create( CBaseAnimating *pTarget );
	
	void	Precache_Impl();
	void	Spawn_Impl();
	void	AttachToEntity( CBaseEntity *pTarget );
	void	SetFreezingOrigin( Vector vOrigin ) { m_vFreezingOrigin = vOrigin; }
	Vector	GetFreezingOrigin( void ) { return m_vFreezingOrigin; }
	void	SetFrozen( float flFrozen ){ m_flFrozen = flFrozen; }
	int		GetFrozen( void ) { return m_flFrozen; }
	void	FinishFreezing( void ) { m_bFinishFreezing = true; }

	DECLARE_DATADESC();

protected:
	[[= ks::reflect::Input{ .name = "Freeze", .type = FIELD_STRING } ]] void	InputFreeze( inputdata_t &inputdata );

	[[= ks::reflect::Net{ .flags = SPROP_NOSCALE } ]] ks::net::vec< Vector > m_vFreezingOrigin{ this };
	[[= ks::reflect::Net{} ]] [[= ks::reflect::Key{ .name = "frozen" } ]] ks::net::var< float > m_flFrozen{ this };
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bFinishFreezing{ this };

public:
	// Declared last, sent second. Left in Valve's order deliberately: the migration does not reorder members, and
	// tables are matched by name, so order does not matter.
	[[= ks::reflect::Net{} ]] ks::net::array< float, 50 > m_flFrozenPerHitbox{ this };
};





//-----------------------------------------------------------------------------
// Purpose: entity class for simple ragdoll physics
//-----------------------------------------------------------------------------

// UNDONE: Move this to a private header
class CRagdollProp : public CBaseAnimating, public CDefaultPlayerPickupVPhysics
{
	[[no_unique_address]] ks::kind_stamp< CRagdollProp > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_Ragdoll" } ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CRagdollProp, CBaseAnimating );

public:
	CRagdollProp( void );
	~CRagdollProp( void );

	void UpdateOnRemove_Impl( void );

	void DrawDebugGeometryOverlays_Impl();

	void Spawn_Impl( void );
	void Precache_Impl( void );

	// Disable auto fading under dx7 or when level fades are specified
	void DisableAutoFade();

	int ObjectCaps_Impl();

	DECLARE_SERVERCLASS();
	// Don't treat as a live target
	bool IsAlive( void );
	bool IsAlive_Impl( void ) { return false; }
	
	void TraceAttack_Impl( const CTakeDamageInfo &info, const Vector &dir, trace_t *ptr );
	bool TestCollision_Impl( const Ray_t &ray, unsigned int mask, trace_t& trace );
	void Teleport_Impl( const Vector *newPosition, const QAngle *newAngles, const Vector *newVelocity, bool bUseSlowHighAccuracyContacts );
	void SetupBones_Impl( matrix3x4a_t *pBoneToWorld, int boneMask );
	void VPhysicsUpdate_Impl( IPhysicsObject *pPhysics );
	int VPhysicsGetObjectList_Impl( IPhysicsObject **pList, int listMax );

	int DrawDebugTextOverlays_Impl(void);

	// Response system stuff
	ResponseRules::IResponseSystem *GetResponseSystem_Impl();
	void ModifyOrAppendCriteria_Impl( AI_CriteriaSet& set );
	void SetSourceClassName( const char *pClassname );

	// Physics attacker
	CBasePlayer *HasPhysicsAttacker_Impl( float dt );

	// locals
	void InitRagdollAnimation( void );
	void InitRagdoll( const Vector &forceVector, int forceBone, const Vector &forcePos, matrix3x4_t *pPrevBones, matrix3x4_t *pBoneToWorld, float dt, int collisionGroup, bool activateRagdoll, bool bWakeRagdoll = true );
	
	void RecheckCollisionFilter( void );
	void SetDebrisThink();
	void ClearFlagsThink( void );
	inline ragdoll_t *GetRagdoll( void ) { return &m_ragdoll; }

	bool	IsRagdoll_Impl() { return true; }

	// Damage passing
	void SetDamageEntity( CBaseEntity *pEntity );
	int		OnTakeDamage_Impl( const CTakeDamageInfo &info );
	void OnRestore_Impl();

	// Purpose: CDefaultPlayerPickupVPhysics
	void VPhysicsCollision_Impl( int index, gamevcollisionevent_t *pEvent );
	void OnPhysGunPickup_Impl( CBasePlayer *pPhysGunUser, PhysGunPickup_t reason );
	void OnPhysGunDrop_Impl( CBasePlayer *pPhysGunUser, PhysGunDrop_t Reason );
	AngularImpulse PhysGunLaunchAngularImpulse_Impl();
	bool HasPhysgunInteraction( const char *pszKeyName, const char *pszValue );
	void HandleFirstCollisionInteractions( int index, gamevcollisionevent_t *pEvent );

	void			SetUnragdoll( CBaseAnimating *pOther );

	void			SetBlendWeight( float weight ) { m_flBlendWeight = weight; }
	void			SetOverlaySequence( Activity activity );
	void			FadeOut( float flDelay = 0, float fadeTime = -1 );
	bool			IsFading();
	CBaseEntity*	GetKiller() { return m_hKiller; }
	void			SetKiller( CBaseEntity *pKiller ) { m_hKiller = pKiller; }
	void			GetAngleOverrideFromCurrentState( char *pOut, int size );

	void			DisableMotion( void );

	// Input/Output
	[[= ks::reflect::Input{ .name = "StartRagdollBoogie", .type = FIELD_VOID } ]] void			InputStartRadgollBoogie( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "EnableMotion", .type = FIELD_VOID } ]] void			InputEnableMotion( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "DisableMotion", .type = FIELD_VOID } ]] void			InputDisableMotion( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Enable", .type = FIELD_VOID } ]] void			InputTurnOn( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Disable", .type = FIELD_VOID } ]] void			InputTurnOff( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "FadeAndRemove", .type = FIELD_FLOAT } ]] void			InputFadeAndRemove( inputdata_t &inputdata );

	DECLARE_DATADESC();

protected:
	void CalcRagdollSize( void );
	ragdoll_t			m_ragdoll;

private:
	void UpdateNetworkDataFromVPhysics( IPhysicsObject *pPhysics, int index );
	void FadeOutThink();

	[[= ks::reflect::Key{ .name = "StartDisabled" } ]] bool				m_bStartDisabled;

	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD, .varlen = true } ]] ks::net::array< Vector, RAGDOLL_MAX_ELEMENTS > m_ragPos{ this };
	[[= ks::reflect::Net{ .bits = 13, .varlen = true } ]] ks::net::array< QAngle, RAGDOLL_MAX_ELEMENTS > m_ragAngles{ this };

	[[= ks::reflect::Key{ .name = "angleOverride" } ]] string_t			m_anglesOverrideString;

	typedef CHandle<CBaseAnimating> CBaseAnimatingHandle;
	[[= ks::reflect::Net{} ]] ks::net::var< CBaseAnimatingHandle > m_hUnragdoll{ this };

	unsigned int		m_lastUpdateTickCount;
	bool				m_allAsleep;
	bool				m_bFirstCollisionAfterLaunch;
	EHANDLE				m_hDamageEntity;
	EHANDLE				m_hKiller;	// Who killed me?
	CHandle<CBasePlayer>	m_hPhysicsAttacker;
	float					m_flLastPhysicsInfluenceTime;
	float				m_flFadeOutStartTime;
	float				m_flFadeTime;

	string_t			m_strSourceClassName;
	bool				m_bHasBeenPhysgunned;

	// If not 1, then allow underlying sequence to blend in with simulated bone positions
	[[= ks::reflect::Net{ .bits = 8, .low = 0.0f, .high = 1.0f, .flags = SPROP_ROUNDDOWN } ]] ks::net::var< float > m_flBlendWeight{ this };
	[[= ks::reflect::Net{ .bits = 11 } ]] ks::net::var< int > m_nOverlaySequence{ this };
	float	m_flDefaultFadeScale;
	
	Vector				m_ragdollMins[RAGDOLL_MAX_ELEMENTS];
	Vector				m_ragdollMaxs[RAGDOLL_MAX_ELEMENTS];
};

CBaseEntity *CreateServerRagdoll( CBaseAnimating *pAnimating, int forceBone, const CTakeDamageInfo &info, int collisionGroup, bool bUseLRURetirement = false );

CRagdollProp *CreateServerRagdollAttached( CBaseAnimating *pAnimating, const Vector &vecForce, int forceBone, int collisionGroup, IPhysicsObject *pAttached, CBaseAnimating *pParentEntity, int boneAttach, const Vector &originAttached, int parentBoneAttach, const Vector &boneOrigin );

void DetachAttachedRagdoll( CBaseEntity *pRagdollIn );

void DetachAttachedRagdollsForEntity( CBaseEntity *pRagdollParent );

CBaseAnimating *CreateServerRagdollSubmodel( CBaseAnimating *pOwner, const char *pModelName, const Vector &position, const QAngle &angles, int collisionGroup );

bool Ragdoll_IsPropRagdoll( CBaseEntity *pEntity );

void Ragdoll_GetAngleOverrideString( char *pOut, int size, CBaseEntity *pEntity );

ragdoll_t *Ragdoll_GetRagdoll( CBaseEntity *pEntity );





