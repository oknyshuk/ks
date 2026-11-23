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
#include "dt_recv.h"
#include "iservernetworkable.h"
#include "worldsize.h"
#include "basecombatweapon_shared.h"
#include "dt_send.h"
#include "env_debughistory.h"
#include "soundflags.h"
#include "eventlist.h"
#include "datamap.h"
#include "bspflags.h"
#include "networkstringtabledefs.h"
#include "ispsharedmemory.h"
#include "edict.h"
#include "irecipientfilter.h"
#include "stringregistry.h"
#include "vphysics/vehicles.h"
#include "tier2/resourceprecacher.h"
#include "trains.h"
// headers the original (pre-split) context of these declarations included
#include "reflect_sendtable.h"
#include "util.h"
#include "reflect.h"
#include "reflect_datamap.h"
#include "particles/particles.h"
#include "shareddefs.h"

module ks.server:triggers;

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
import ks.tier1.playerid;
import ks.game.beam_flags;
import ks.core.random;
import ks.tier1.fixed_pool;
import ks.tier1.bitbuf;
import ks.tier1.checksum_crc;
import :brush;
import :core_types;
import :entity;
import :entity_core;
import :entity_handle;
import :entity_io;

using namespace ::ks::reflect;

CWorld* GetWorldEntity();

extern const char *GetDefaultLightstyleString( int styleIndex );

//-----------------------------------------------------------------------------
// Purpose: Entity that fires outputs whenever the player stands on a different surface
//-----------------------------------------------------------------------------
class CEnvPlayerSurfaceTrigger : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CEnvPlayerSurfaceTrigger > m_kindStamp{ this };
	DECLARE_CLASS( CEnvPlayerSurfaceTrigger, CPointEntity );
public:
	DECLARE_DATADESC();

	~CEnvPlayerSurfaceTrigger( void );
	void	Spawn_Impl( void );
	void	OnRestore_Impl( void );

	// Main interface to all surface triggers
	static void	SetPlayerSurface( CBasePlayer *pPlayer, char gameMaterial );

	void	UpdateMaterialThink( void );

private:
	void	PlayerSurfaceChanged( CBasePlayer *pPlayer, char gameMaterial );
	[[= ks::reflect::Input{ .name = "Disable", .type = FIELD_VOID } ]] void	InputDisable( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Enable", .type = FIELD_VOID } ]] void	InputEnable( inputdata_t &inputdata );

private:
	[[= ks::reflect::Key{ .name = "gamematerial" } ]] int		m_iTargetGameMaterial;
	int		m_iCurrentGameMaterial;
	bool	m_bDisabled;

	// Outputs
	[[= ks::reflect::Key{ .name = "OnSurfaceChangedToTarget" } ]] COutputEvent m_OnSurfaceChangedToTarget;
	[[= ks::reflect::Key{ .name = "OnSurfaceChangedFromTarget" } ]] COutputEvent m_OnSurfaceChangedFromTarget;
};

// Purpose: Implements visual effects entities: sprites, beams, bubbles, etc.

//-----------------------------------------------------------------------------
// Forward declarations
//-----------------------------------------------------------------------------




//Spawnflags
inline constexpr auto SF_FIRE_INFINITE = 0x00000001;

inline constexpr auto SF_FIRE_SMOKELESS = 0x00000002;

inline constexpr auto SF_FIRE_START_ON = 0x00000004;

inline constexpr auto SF_FIRE_START_FULL = 0x00000008;

inline constexpr auto SF_FIRE_DONT_DROP = 0x00000010;

inline constexpr auto SF_FIRE_NO_GLOW = 0x00000020;

inline constexpr auto SF_FIRE_DIE_PERMANENT = 0x00000080;

inline constexpr auto SF_FIRE_VISIBLE_FROM_ABOVE = 0x00000100;

enum TrackOrientationType_t
{
	TrackOrientation_Fixed = 0,
	TrackOrientation_FacePath,
	TrackOrientation_FacePathAngles,
};

//-----------------------------------------------------------------------------
// Paths!
//-----------------------------------------------------------------------------
class CPathTrack : public CServerOnlyPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CPathTrack > m_kindStamp{ this };
	DECLARE_CLASS( CPathTrack, CServerOnlyPointEntity );

public:
	CPathTrack();

	void		Spawn_Impl( void );
	void		Activate_Impl( void );
	void		DrawDebugGeometryOverlays_Impl();
	
	void		ToggleAlternatePath( void );
	void		EnableAlternatePath( void );
	void		DisableAlternatePath( void );
	bool		HasAlternathPath() const;

	void		TogglePath( void );
	void		EnablePath( void );
	void		DisablePath( void );

	static CPathTrack	*ValidPath( CPathTrack *ppath, int testFlag = true );		// Returns ppath if enabled, NULL otherwise

	CPathTrack	*GetNextInDir( bool bForward );
	CPathTrack	*GetNext( void );
	CPathTrack	*GetPrevious( void );
	
	CPathTrack	*Nearest( const Vector &origin );
	//CPathTrack *LookAhead( Vector &origin, float dist, int move );
	CPathTrack *LookAhead( Vector &origin, float dist, int move, CPathTrack **pNextNext = nullptr );

	TrackOrientationType_t GetOrientationType();
	QAngle GetOrientation( bool bForwardDir );

	CPathTrack	*m_pnext;
	CPathTrack	*m_pprevious;
	CPathTrack	*m_paltpath;

	float GetRadius() const { return m_flRadius; }

	// These four methods help for circular path checking. Call BeginIteration
	// before iterating, EndInteration afterwards. Call Visit on each path in the
	// list. Then you can use HasBeenVisited to see if you've visited the node
	// already, which means you've got a circular or lasso path. You can use the
	// macro BEGIN_PATH_TRACK_ITERATION below to simplify the calls to
	// BeginInteration + EndIteration.
	static void BeginIteration();
	static void EndIteration();
	void		Visit();
	bool		HasBeenVisited() const;

private:
	void		Project( CPathTrack *pstart, CPathTrack *pend, Vector &origin, float dist );
	void		SetPrevious( CPathTrack *pprevious );
	void		Link( void );
	
	static CPathTrack *Instance( edict_t *pent );

	[[= ks::reflect::Input{ .name = "InPass", .type = FIELD_VOID } ]] void InputPass( inputdata_t &inputdata );
	
	[[= ks::reflect::Input{ .name = "ToggleAlternatePath", .type = FIELD_VOID } ]] void InputToggleAlternatePath( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "EnableAlternatePath", .type = FIELD_VOID } ]] void InputEnableAlternatePath( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "DisableAlternatePath", .type = FIELD_VOID } ]] void InputDisableAlternatePath( inputdata_t &inputdata );

	[[= ks::reflect::Input{ .name = "TogglePath", .type = FIELD_VOID } ]] void InputTogglePath( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "EnablePath", .type = FIELD_VOID } ]] void InputEnablePath( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "DisablePath", .type = FIELD_VOID } ]] void InputDisablePath( inputdata_t &inputdata );

	DECLARE_DATADESC();

	[[= ks::reflect::Key{ .name = "radius" } ]] float		m_flRadius;
	float		m_length;
	[[= ks::reflect::Key{ .name = "altpath" } ]] string_t	m_altName;
    int			m_nIterVal;
	[[= ks::reflect::Key{ .name = "orientationtype" } ]] TrackOrientationType_t m_eOrientationType;

	[[= ks::reflect::Key{ .name = "OnPass" } ]] COutputEvent m_OnPass;

	static int	s_nCurrIterVal;
	static bool s_bIsIterating;
};

class CPathTrackVisitor
{
public:
	CPathTrackVisitor() { CPathTrack::BeginIteration(); }
	~CPathTrackVisitor() { CPathTrack::EndIteration(); }
};


inline constexpr auto SF_THRUST_STARTACTIVE = 0x0001;

inline constexpr auto SF_THRUST_FORCE = 0x0002;

inline constexpr auto SF_THRUST_TORQUE = 0x0004;

inline constexpr auto SF_THRUST_LOCAL_ORIENTATION = 0x0008;

inline constexpr auto SF_THRUST_MASS_INDEPENDENT = 0x0010;

inline constexpr auto SF_THRUST_IGNORE_POS = 0x0020;

CBaseEntity *CreateKeepUpright( const Vector &vecOrigin, const QAngle &vecAngles, CBaseEntity *pOwner, float flAngularLimit, bool bActive );

CBaseEntity *CreatePhysThruster( const Vector &vecOrigin, const QAngle &vecAngles, CBaseEntity *pOwner, float flForce, float flForcetime, bool bActive, int nFlags );

AngularImpulse ComputeRotSpeedToAlignAxes( const Vector &testAxis, const Vector &alignAxis, const AngularImpulse &currentSpeed, 
										  float damping, float scale, float maxSpeed );

enum TrainVelocityType_t
{
        TrainVelocity_Instantaneous = 0,
        TrainVelocity_LinearBlend,
        TrainVelocity_EaseInEaseOut,
};

enum TrainOrientationType_t
{
        TrainOrientation_Fixed = 0,
        TrainOrientation_AtPathTracks,
        TrainOrientation_LinearBlend,
        TrainOrientation_EaseInEaseOut,
};

class CFuncTrackTrain : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CFuncTrackTrain > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_FuncTrackTrain" } ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CFuncTrackTrain, CBaseEntity );
public:
	ScriptClassDesc_t *GetScriptDesc_Impl();
private:
	DECLARE_SERVERCLASS();

public:
	CFuncTrackTrain();

	void Spawn_Impl( void );
	bool CreateVPhysics_Impl( void );
	void Precache_Impl( void );
	void UpdateOnRemove_Impl();
	void MoveDone_Impl();

	void Blocked_Impl( CBaseEntity *pOther );
	using BaseClass::KeyValue_Impl;
	bool KeyValue_Impl( const char *szKeyName, const char *szValue );

	int DrawDebugTextOverlays_Impl();
	void DrawDebugGeometryOverlays_Impl();

	void Next( void );
	void Find( void );
	void NearestPath( void );
	void DeadEnd( void );

	void SetTrack( CPathTrack *track ) { m_ppath = track->Nearest(GetLocalOrigin()); }
	void SetControls( CBaseEntity *pControls );
	bool OnControls_Impl( CBaseEntity *pControls );

	void SoundStop( void );
	void SoundUpdate( void );

	void Start( void );
	void Stop( void );

	bool IsDirForward();
	void SetDirForward( bool bForward );
	void SetSpeed( float flSpeed, bool bAccel = false );
	void Use_Impl( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );
	
	// Input handlers
	[[= ks::reflect::Input{ .name = "SetSpeed", .type = FIELD_FLOAT } ]] void InputSetSpeed( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetMaxSpeed", .type = FIELD_FLOAT } ]] void InputSetMaxSpeed( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetSpeedDir", .type = FIELD_FLOAT } ]] void InputSetSpeedDir( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetSpeedReal", .type = FIELD_FLOAT } ]] void InputSetSpeedReal( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Stop", .type = FIELD_VOID } ]] void InputStop( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Resume", .type = FIELD_VOID } ]] void InputResume( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Reverse", .type = FIELD_VOID } ]] void InputReverse( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "StartForward", .type = FIELD_VOID } ]] void InputStartForward( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "StartBackward", .type = FIELD_VOID } ]] void InputStartBackward( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Toggle", .type = FIELD_VOID } ]] void InputToggle( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetSpeedDirAccel", .type = FIELD_FLOAT } ]] void InputSetSpeedDirAccel( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "MoveToPathNode", .type = FIELD_STRING } ]] void InputMoveToPathNode( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "TeleportToPathNode", .type = FIELD_STRING } ]] void InputTeleportToPathNode( inputdata_t &inputdata );

	[[= ks::reflect::Input{ .name = "LockOrientation", .type = FIELD_VOID } ]] void InputLockOrientation( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "UnlockOrientation", .type = FIELD_VOID } ]] void InputUnlockOrientation( inputdata_t &inputdata );
	
	static CFuncTrackTrain *Instance( edict_t *pent );

	DECLARE_DATADESC();

	int	ObjectCaps_Impl( void ) { return BaseClass::ObjectCaps_Impl() | FCAP_DIRECTIONAL_USE | FCAP_USE_ONGROUND; }

	void	OnRestore_Impl( void );

	float GetMaxSpeed() const { return m_maxSpeed; }
	float GetCurrentSpeed() const { return m_flSpeed; }
	float GetDesiredSpeed() const { return m_flDesiredSpeed;}

	bool IsBaseTrain_Impl( void ) const { return true; }
	Vector ScriptGetFuturePosition( float flSeconds, float flMinSpeed );

private:

	void ArriveAtNode( CPathTrack *pNode );
	void FirePassInputs( CPathTrack *pStart, CPathTrack *pEnd, bool forward );

public:

	// UNDONE: Add accessors?
	CPathTrack	*m_ppath;
	[[= ks::reflect::Key{ .name = "wheels" } ]] float		m_length;
	
private:

	TrainVelocityType_t GetTrainVelocityType();
	void UpdateTrainVelocity( CPathTrack *pnext, CPathTrack *pNextNext, const Vector &nextPos, float flInterval );

	TrainOrientationType_t GetTrainOrientationType();
	void UpdateTrainOrientation( CPathTrack *pnext, CPathTrack *pNextNext, const Vector &nextPos, float flInterval );
	void UpdateOrientationAtPathTracks( CPathTrack *pnext, CPathTrack *pNextNext, const Vector &nextPos, float flInterval );
	void UpdateOrientationBlend( TrainOrientationType_t eOrientationType, CPathTrack *pPrev, CPathTrack *pNext, const Vector &nextPos, float flInterval );
	void DoUpdateOrientation( const QAngle &curAngles, const QAngle &angles, float flInterval );

	void TeleportToPathTrack( CPathTrack *pTeleport );

	Vector		m_controlMins;
	Vector		m_controlMaxs;
	Vector		m_lastBlockPos;				// These are used to build a heuristic decision about being temporarily blocked by physics objects
	int			m_lastBlockTick;			// ^^^^^^^
	float		m_flVolume;
	[[= ks::reflect::Key{ .name = "bank" } ]] float		m_flBank;
	float		m_oldSpeed;
	[[= ks::reflect::Key{ .name = "dmg" } ]] float		m_flBlockDamage;			// Damage to inflict when blocked.
	[[= ks::reflect::Key{ .name = "height" } ]] float		m_height;
	[[= ks::reflect::Key{ .name = "startspeed" } ]] float		m_maxSpeed;
	float		m_dir;

	[[= ks::reflect::As{ FIELD_SOUNDNAME } ]] [[= ks::reflect::Key{ .name = "MoveSound" } ]] string_t	m_iszSoundMove;				// Looping sound to play while moving. Pitch shifted based on speed.
	[[= ks::reflect::As{ FIELD_SOUNDNAME } ]] [[= ks::reflect::Key{ .name = "MovePingSound" } ]] string_t	m_iszSoundMovePing;			// Ping sound to play while moving. Interval decreased based on speed.
	[[= ks::reflect::As{ FIELD_SOUNDNAME } ]] [[= ks::reflect::Key{ .name = "StartSound" } ]] string_t	m_iszSoundStart;			// Sound to play when starting to move.
	[[= ks::reflect::As{ FIELD_SOUNDNAME } ]] [[= ks::reflect::Key{ .name = "StopSound" } ]] string_t	m_iszSoundStop;				// Sound to play when stopping.

	string_t	m_strPathTarget;			// Destination node 

	[[= ks::reflect::Key{ .name = "MoveSoundMinTime" } ]] float		m_flMoveSoundMinTime;		// The most often to play the move 'ping' sound (used at max speed)
	[[= ks::reflect::Key{ .name = "MoveSoundMaxTime" } ]] float		m_flMoveSoundMaxTime;		// The least often to play the move 'ping' sound (used approaching zero speed)
	float		m_flNextMoveSoundTime;

	[[= ks::reflect::Key{ .name = "MoveSoundMinPitch" } ]] int			m_nMoveSoundMinPitch;		// The sound pitch to approach as we come to a stop
	[[= ks::reflect::Key{ .name = "MoveSoundMaxPitch" } ]] int			m_nMoveSoundMaxPitch;		// The sound pitch to approach as we approach our max speed (actually, it's hardcoded to 1000 in/sec)

	[[= ks::reflect::Key{ .name = "orientationtype" } ]] TrainOrientationType_t m_eOrientationType;
	[[= ks::reflect::Key{ .name = "velocitytype" } ]] TrainVelocityType_t m_eVelocityType;
	bool		m_bSoundPlaying;

	[[= ks::reflect::Key{ .name = "OnStart" } ]] COutputEvent m_OnStart;
	[[= ks::reflect::Key{ .name = "OnNextPoint" } ]] COutputEvent m_OnNext;
	[[= ks::reflect::Key{ .name = "OnArrivedAtDestinationNode" } ]] COutputEvent m_OnArrivedAtDestinationNode;

	[[= ks::reflect::Key{ .name = "ManualSpeedChanges" } ]] bool		m_bManualSpeedChanges;		// set when we want to send entity IO to govern speed and obey our TrainVelocityType_t
	float		m_flDesiredSpeed;			// target speed, when m_bManualSpeedChanges is set
	float		m_flSpeedChangeTime;
	[[= ks::reflect::Key{ .name = "ManualAccelSpeed" } ]] float		m_flAccelSpeed;
	[[= ks::reflect::Key{ .name = "ManualDecelSpeed" } ]] float		m_flDecelSpeed;
	bool		m_bAccelToSpeed;

	float		m_flNextMPSoundTime;
};



//-----------------------------------------------------------------------------
// Purpose: Variable sized repeatable trigger.  Must be targeted at one or more entities.
//			If "delay" is set, the trigger waits some time after activating before firing.
//			"wait" : Seconds between triggerings. (.2 default/minimum)
//-----------------------------------------------------------------------------
class CTriggerMultiple : public CBaseTrigger
{
	[[no_unique_address]] ks::kind_stamp< CTriggerMultiple > m_kindStamp{ this };
	DECLARE_CLASS( CTriggerMultiple, CBaseTrigger );
public:
	void Spawn_Impl( void );
	void MultiTouch( CBaseEntity *pOther );
	void MultiWaitOver( void );
	void ActivateMultiTrigger(CBaseEntity *pActivator);

	DECLARE_DATADESC();

	// Outputs
	[[= ks::reflect::Key{ .name = "OnTrigger" } ]] COutputEvent m_OnTrigger;
};

// Global list of triggers that care about weapon fire
extern std::vector< CHandle<CTriggerMultiple> >	g_hWeaponFireTriggers;

//------------------------------------------------------------------------------
// Base VPhysics trigger implementation
// NOTE: This uses vphysics to compute touch events.  It doesn't do a per-frame Touch call, so the 
// Entity I/O is different from a regular trigger
//------------------------------------------------------------------------------
inline constexpr auto SF_VPHYSICS_MOTION_MOVEABLE = 0x1000;

class CBaseVPhysicsTrigger : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CBaseVPhysicsTrigger > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	CBaseVPhysicsTrigger();
	~CBaseVPhysicsTrigger();
private:
	[[= ks::reflect::NetTable{ .name = "DT_BaseVPhysicsTrigger" } ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CBaseVPhysicsTrigger , CBaseEntity );
	DECLARE_SERVERCLASS();

public:
	DECLARE_DATADESC();

	void Spawn_Impl();
	void UpdateOnRemove_Impl();
	bool CreateVPhysics_Impl();
	void Activate_Impl( void );
	bool PassesTriggerFilters(CBaseEntity *pOther);
	bool PassesTriggerFilters_Impl(CBaseEntity *pOther);

	// UNDONE: Pass trigger event in or change Start/EndTouch.  Add ITriggerVPhysics perhaps?
	// BUGBUG: If a player touches two of these, his movement will screw up.
	// BUGBUG: If a player uses crouch/uncrouch it will generate touch events and clear the motioncontroller flag
	void StartTouch_Impl( CBaseEntity *pOther );
	void EndTouch_Impl( CBaseEntity *pOther );

	[[= ks::reflect::Input{ .name = "Toggle", .type = FIELD_VOID } ]] void InputToggle( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Enable", .type = FIELD_VOID } ]] void InputEnable( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Disable", .type = FIELD_VOID } ]] void InputDisable( inputdata_t &inputdata );
	
protected:
	[[= ks::reflect::Key{ .name = "StartDisabled" } ]] ks::net::var< bool, ks::net::for_derived > m_bDisabled{ this };
	[[= ks::reflect::Key{ .name = "filtername" } ]] string_t					m_iFilterName;
	CHandle<class CBaseFilter>	m_hFilter;
};

//-----------------------------------------------------------------------------
// Purpose: Hurts anything that touches it. If the trigger has a targetname,
//			firing it will toggle state.
//-----------------------------------------------------------------------------
class CTriggerHurt : public CBaseTrigger
{
	[[no_unique_address]] ks::kind_stamp< CTriggerHurt > m_kindStamp{ this };
public:
	CTriggerHurt();

	DECLARE_CLASS( CTriggerHurt, CBaseTrigger );

	void Spawn_Impl( void );
	void RadiationThink( void );
	void HurtThink( void );
	void Touch_Impl( CBaseEntity *pOther );
	void EndTouch_Impl( CBaseEntity *pOther );
	bool HurtEntity( CBaseEntity *pOther, float damage );
	int HurtAllTouchers( float dt );

	void NavThink( void );

	DECLARE_DATADESC();

	float	m_flOriginalDamage;	// Damage as specified by the level designer.
	[[= ks::reflect::Key{ .name = "damage" } ]] [[= ks::reflect::Key{ .name = "SetDamage", .input = true } ]] float	m_flDamage;			// Damage per second.
	[[= ks::reflect::Key{ .name = "damagecap" } ]] float	m_flDamageCap;		// Maximum damage per second.
	float	m_flLastDmgTime;	// Time that we last applied damage.
	float	m_flDmgResetTime;	// For forgiveness, the time to reset the counter that accumulates damage.
	[[= ks::reflect::Key{ .name = "damagetype" } ]] int		m_bitsDamageInflict;	// DMG_ damage type that the door or tigger does
	[[= ks::reflect::Key{ .name = "damagemodel" } ]] int		m_damageModel;
	[[= ks::reflect::Key{ .name = "nodmgforce" } ]] bool	m_bNoDmgForce;		// Should damage from this trigger impart force on what it's hurting

	enum
	{
		DAMAGEMODEL_NORMAL = 0,
		DAMAGEMODEL_DOUBLE_FORGIVENESS,
	};

	// Outputs
	[[= ks::reflect::Key{ .name = "OnHurt" } ]] COutputEvent m_OnHurt;
	[[= ks::reflect::Key{ .name = "OnHurtPlayer" } ]] COutputEvent m_OnHurtPlayer;

	std::vector< EHANDLE >	m_hurtEntities;
};

//
//  Callback trigger
//

class CTriggerCallback : public CBaseTrigger
{
	[[no_unique_address]] ks::kind_stamp< CTriggerCallback > m_kindStamp{ this };
public:
	DECLARE_CLASS( CTriggerCallback, CBaseTrigger );
	DECLARE_DATADESC();
	
	void Spawn_Impl( void );
	void StartTouch_Impl( CBaseEntity *pOther );

	static CTriggerCallback *Create( const Vector &vecOrigin, const QAngle &vecAngles, const Vector &vecMins, const Vector &vecMaxs, CBaseEntity *pOwner, void (CBaseEntity::*pfnCallback)(CBaseEntity *) );

private:
	void (CBaseEntity::*m_pfnCallback)(CBaseEntity *);
};

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CTriggerCamera : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CTriggerCamera > m_kindStamp{ this };
public:
	DECLARE_CLASS( CTriggerCamera, CBaseEntity );
	// script description
	ScriptClassDesc_t *GetScriptDesc_Impl();

	CTriggerCamera();
	void Spawn_Impl( void );
	using BaseClass::KeyValue_Impl;
	bool KeyValue_Impl( const char *szKeyName, const char *szValue );
	void Enable( void );
	void Disable( void );
	void SetPlayer( CBaseEntity *pPlayer );
	void Use_Impl( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );
	void FindAttachment( void );
	void FollowTarget( void );
	void ReturnToEyes( void );
	void MoveViewTo( QAngle vecGoalView );
	void Move( void );
	void StartCameraShot( const char *pszShotType, CBaseEntity *pSceneEntity, CBaseEntity *pActor1, CBaseEntity *pActor2, float duration );
	int ScriptGetFov( void );
	void ScriptSetFov( int iFOV, float rate );

	// Always transmit to clients so they know where to move the view to
	int UpdateTransmitState_Impl();

	DECLARE_DATADESC();

	// Input handlers
	[[= ks::reflect::Input{ .name = "Enable", .type = FIELD_VOID } ]] void InputEnable( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Disable", .type = FIELD_VOID } ]] void InputDisable( inputdata_t &inputdata );

	[[= ks::reflect::Input{ .name = "SetTarget", .type = FIELD_STRING } ]] void InputSetTarget( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetTargetAttachment", .type = FIELD_STRING } ]] void InputSetTargetAttachment( inputdata_t &inputdata );

	[[= ks::reflect::Input{ .name = "ReturnToEyes", .type = FIELD_VOID } ]] void InputReturnToEyes( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "TeleportToView", .type = FIELD_VOID } ]] void InputTeleportToView( inputdata_t &inputdata );
	
	[[= ks::reflect::Input{ .name = "SetTrackSpeed", .type = FIELD_FLOAT } ]] void InputSetTrackSpeed( inputdata_t &inputdata );

	[[= ks::reflect::Input{ .name = "SetPath", .type = FIELD_STRING } ]] void InputSetPath( inputdata_t &inputdata );

private:
	EHANDLE m_hPlayer;
	EHANDLE m_hTarget;

	// used for moving the camera along a path (rail rides)
	CBaseEntity *m_pPath;
	string_t m_sPath;
	float m_flWait;
	float m_flReturnTime;
	float m_flStopTime;
	float m_moveDistance;
	float m_targetSpeed;
	float m_initialSpeed;
	float m_acceleration;
	float m_deceleration;
	int	  m_state;
	Vector m_vecMoveDir;

	[[= ks::reflect::Key{ .name = "fov" } ]] float m_fov;
	[[= ks::reflect::Key{ .name = "fov_rate" } ]] float m_fovSpeed;
	[[= ks::reflect::Key{ .name = "trackspeed" } ]] float m_trackSpeed;

	[[= ks::reflect::Key{ .name = "targetattachment" } ]] string_t m_iszTargetAttachment;
	int	  m_iAttachmentIndex;
	bool  m_bSnapToGoal;

	int   m_nPlayerButtons;
	int m_nOldTakeDamage;

private:
	[[= ks::reflect::Key{ .name = "OnEndFollow" } ]] COutputEvent m_OnEndFollow;
};

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CTriggerViewProxy : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CTriggerViewProxy > m_kindStamp{ this };
public:
	DECLARE_CLASS( CTriggerViewProxy, CBaseEntity );

	CTriggerViewProxy();
	void Spawn_Impl( void );
	using BaseClass::KeyValue_Impl;
	bool KeyValue_Impl( const char *szKeyName, const char *szValue );
	void Enable( void );
	void Disable( void );
	void SetPlayer( CBaseEntity *pPlayer );
	void TranslateViewToProxy( void );
	void Move( void );

	Vector GetPlayerOffset();

	// Always transmit to clients so they know where to move the view to
	int UpdateTransmitState_Impl();

	DECLARE_DATADESC();

	// Input handlers
	[[= ks::reflect::Input{ .name = "Enable", .type = FIELD_VOID } ]] void InputEnable( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Disable", .type = FIELD_VOID } ]] void InputDisable( inputdata_t &inputdata );

	[[= ks::reflect::Input{ .name = "TeleportPlayerToProxy", .type = FIELD_VOID } ]] void InputTeleportPlayerToProxy( inputdata_t &inputdata );

private:
	EHANDLE m_hPlayer;

	CBaseEntity *m_pProxy;
	[[= ks::reflect::Key{ .name = "proxy" } ]] string_t m_sProxy;
	[[= ks::reflect::Key{ .name = "proxyattachment" } ]] string_t m_sProxyAttachment;
	int m_nParentAttachment;
	int	m_state;
	[[= ks::reflect::Key{ .name = "offsettype" } ]] int	m_nOffsetType;
	Vector m_vecInitialPosition;
	Vector m_vecLastPosition;
	Vector m_vecLastVelocity;
	Vector m_vecInitialOffset;

	[[= ks::reflect::Key{ .name = "tiltfraction" } ]] float m_flTiltFraction;
	float m_flStartTime;

	[[= ks::reflect::Key{ .name = "usefakeacceleration" } ]] bool m_bUseFakeAcceleration;
	[[= ks::reflect::Key{ .name = "skewaccelerationforward" } ]] bool m_bSkewAccelerationForward;
	[[= ks::reflect::Key{ .name = "accelerationscalar" } ]] float m_flAccelerationScalar;

	[[= ks::reflect::Key{ .name = "easeanglestocamera" } ]] bool m_bEaseAnglesToCamera;

	int m_nPlayerButtons;
	int m_nOldTakeDamage;
};
