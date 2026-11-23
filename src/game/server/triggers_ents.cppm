// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

module;
#include "eiface.h"
#include "networkvar.h"
#include "reflect.h"
#include "responserules/response_types.h"
#include "server_class.h"
#include "studio.h"
#include "vphysics_interface.h"
#include "vscript/ivscript.h"
#include "baseentity.h"
#include "reflect_datamap.h"
#include "reflect_sendtable.h"
#include "util.h"
#include "vscript_game.h"
#include "reflect_annotations.h"
module ks.server:triggers_ents;

import std;
import ks.tier1.closed_set;
import std.compat;
import ks.core.basetypes;
import ks.core.dbg;
import ks.core.platform;
import ks.core.types;
import ks.core.vprof;
import ks.core.wchartypes;
import ks.game.in_buttons;
import ks.game.triggers_shared;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.ssemath;
import ks.math.transform;
import ks.math.vector;
import ks.math.vmatrix;
import ks.platform;
import ks.tier1.convar;
import ks.tier1.iconvar;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import ks.tier1.reflect_wirevar;
import ks.tier1.registry;
import ks.tier1.strtools;
import ks.tier1.vector_ops;
import ks.game.shareddefs;
import ks.game.gamemovement;
import ks.game.mapentities_shared;
import :animating;
import :breakable;
import :brush;
import :combat_character;
import :core_types;
import :cstrike15.bot.bot;
import :cstrike15.gamerules;
import :cstrike15.nav;
import :cstrike15.player;
import :cstrike15.stats;
import :cstrike15.weapons;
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

inline constexpr auto cchMapNameMost = 32;

class CPhysicsWind : public IMotionEvent
{
	DECLARE_SIMPLE_DATADESC();

public:
	simresult_e Simulate( IPhysicsMotionController *pController, IPhysicsObject *pObject, float deltaTime, Vector &linear, AngularImpulse &angular )
	{
		// If we have no windspeed, we're not doing anything
		if ( !m_flWindSpeed )
			return IMotionEvent::SIM_NOTHING;

		// Get a cosine modulated noise between 5 and 20 that is object specific
		int nNoiseMod = 5+(int)(intp)pObject%15; // 

		// Turn wind yaw direction into a vector and add noise
		QAngle vWindAngle = vec3_angle;	
		vWindAngle[1] = m_nWindYaw+(30*std::cos(nNoiseMod * gpGlobals->curtime + nNoiseMod));
		Vector vWind;
		AngleVectors(vWindAngle,&vWind);

		// Add lift with noise
		vWind.z = 1.1 + (1.0 * std::sin(nNoiseMod * gpGlobals->curtime + nNoiseMod));

		linear = 3*vWind*m_flWindSpeed;
		angular = vec3_origin;
		return IMotionEvent::SIM_GLOBAL_FORCE;	
	}

	int		m_nWindYaw;
	float	m_flWindSpeed;
};

struct softbarrierplane_t
{
	cplane_t m_plane;
	Vector m_vecWorldPointOnPlane;
};

// The entity classes of triggers.cpp (their members are defined there), visible to :entity_kinds.

class CTriggerRemove : public CBaseTrigger
{
	[[no_unique_address]] ks::kind_stamp< CTriggerRemove > m_kindStamp{ this };
public:
	~CTriggerRemove();
private:
public:
	DECLARE_CLASS( CTriggerRemove, CBaseTrigger );

	void Spawn_Impl( void );
	void Touch_Impl( CBaseEntity *pOther );
	
	DECLARE_DATADESC();
	
	// Outputs
	[[= ks::reflect::Key{ .name = "OnRemove" } ]] COutputEvent m_OnRemove;
};

class CTriggerOnce : public CTriggerMultiple
{
	[[no_unique_address]] ks::kind_stamp< CTriggerOnce > m_kindStamp{ this };
public:
	~CTriggerOnce();
private:
	DECLARE_CLASS( CTriggerOnce, CTriggerMultiple );
public:

	void Spawn_Impl( void );
};

class CTriggerLook : public CTriggerOnce
{
	[[no_unique_address]] ks::kind_stamp< CTriggerLook > m_kindStamp{ this };
public:
	~CTriggerLook();
private:
	DECLARE_CLASS( CTriggerLook, CTriggerOnce );
public:

	EHANDLE m_hLookTarget;
	[[= ks::reflect::Key{ .name = "FieldOfView", .input = true } ]] float m_flFieldOfView;
	[[= ks::reflect::Key{ .name = "LookTime", .input = true } ]] float m_flLookTime;			// How long must I look for
	float m_flLookTimeTotal;	// How long have I looked
	float m_flLookTimeLast;		// When did I last look
	[[= ks::reflect::Key{ .name = "timeout" } ]] float m_flTimeoutDuration;	// Number of seconds after start touch to fire anyway
	bool m_bTimeoutFired;		// True if the OnTimeout output fired since the last StartTouch.
	EHANDLE m_hActivator;		// The entity that triggered us.

	void Spawn_Impl( void );
	void Activate_Impl( void );
	void Touch_Impl( CBaseEntity *pOther );
	void StartTouch_Impl(CBaseEntity *pOther);
	void EndTouch_Impl( CBaseEntity *pOther );
	void OnEndTouchAll_Impl(CBaseEntity *pOther);
	int	 DrawDebugTextOverlays_Impl(void);

	DECLARE_DATADESC();

private:

	void Trigger(CBaseEntity *pActivator, bool bTimeout);
	void TimeoutThink();

	[[= ks::reflect::Key{ .name = "OnTimeout" } ]] COutputEvent m_OnTimeout;
};

class CTriggerVolume : public CPointEntity	// Derive from point entity so this doesn't move across levels
{
	[[no_unique_address]] ks::kind_stamp< CTriggerVolume > m_kindStamp{ this };
public:
	~CTriggerVolume();
private:
public:
	DECLARE_CLASS( CTriggerVolume, CPointEntity );

	void	Spawn_Impl( void );
	void	Activate_Impl( void );
};

class CChangeLevel : public CBaseTrigger
{
	[[no_unique_address]] ks::kind_stamp< CChangeLevel > m_kindStamp{ this };
public:
	~CChangeLevel();
private:
	DECLARE_DATADESC();

public:
	DECLARE_CLASS( CChangeLevel, CBaseTrigger );

	void Spawn_Impl( void );
	void Activate_Impl( void );
	using BaseClass::KeyValue_Impl;
	bool KeyValue_Impl( const char *szKeyName, const char *szValue );

	static int ChangeList( levellist_t *pLevelList, int maxList );

private:
	void TouchChangeLevel( CBaseEntity *pOther );
	void ChangeLevelNow( CBaseEntity *pActivator );

	[[= ks::reflect::Input{ .name = "ChangeLevel", .type = FIELD_VOID } ]] void InputChangeLevel( inputdata_t &inputdata );

	bool IsEntityInTransition( CBaseEntity *pEntity );
	void NotifyEntitiesOutOfTransition();

	static CBaseEntity *FindLandmark( const char *pLandmarkName );
	static int AddTransitionToList( levellist_t *pLevelList, int listCount, const char *pMapName, const char *pLandmarkName, edict_t *pentLandmark );
	static int InTransitionVolume( CBaseEntity *pEntity, const char *pVolumeName );

	// Builds the list of entities to save when moving across a transition
	static int BuildChangeLevelList( levellist_t *pLevelList, int maxList );

	// Builds the list of entities to bring across a particular transition
	static int BuildEntityTransitionList( CBaseEntity *pLandmarkEntity, const char *pLandmarkName, CBaseEntity **ppEntList, int *pEntityFlags, int nMaxList );

	// Adds a single entity to the transition list, if appropriate. Returns the new count
	static int AddEntityToTransitionList( CBaseEntity *pEntity, int flags, int nCount, CBaseEntity **ppEntList, int *pEntityFlags );

	// Adds in all entities depended on by entities near the transition

	// Figures out save flags for the entity
	static int ComputeEntitySaveFlags( CBaseEntity *pEntity );

private:
	char m_szMapName[cchMapNameMost];		// trigger_changelevel only:  next map
	char m_szLandmarkName[cchMapNameMost];		// trigger_changelevel only:  landmark on next map
	bool m_bTouched;

	// Outputs
	[[= ks::reflect::Key{ .name = "OnChangeLevel" } ]] COutputEvent m_OnChangeLevel;
};

class CTriggerSoftBarrier : public CBaseTrigger
{
	[[no_unique_address]] ks::kind_stamp< CTriggerSoftBarrier > m_kindStamp{ this };
public:
	~CTriggerSoftBarrier();
private:
public:
	DECLARE_CLASS( CTriggerSoftBarrier, CBaseTrigger );

	void Spawn_Impl( void );
	void Activate_Impl( void );
	void Touch_Impl( CBaseEntity *pOther );
	void Untouch( CBaseEntity *pOther );
	[[= ks::reflect::Input{ .name = "SetPushDirection", .type = FIELD_VECTOR } ]] void InputSetPushDirection( inputdata_t &inputdata );

	[[= ks::reflect::Key{ .name = "pushdir" } ]] Vector m_vecPushDir;

	DECLARE_DATADESC();

	void SetupFrontAndBackPlanes( void );
	float GetDistanceToPlane( int nPlaneIdx, Vector vecWorldPos );

	softbarrierplane_t m_planes[2];
	bool m_bInitialized;
};

class CTriggerPush : public CBaseTrigger
{
	[[no_unique_address]] ks::kind_stamp< CTriggerPush > m_kindStamp{ this };
public:
	~CTriggerPush();
private:
public:
	DECLARE_CLASS( CTriggerPush, CBaseTrigger );

	void Spawn_Impl( void );
	void Activate_Impl( void );
	void Touch_Impl( CBaseEntity *pOther );
	void Untouch( CBaseEntity *pOther );
	void DrawDebugGeometryOverlays_Impl();

	[[= ks::reflect::Input{ .name = "SetPushDirection", .type = FIELD_VECTOR } ]] void InputSetPushDirection( inputdata_t &inputdata );

	[[= ks::reflect::Key{ .name = "pushdir" } ]] Vector m_vecPushDir;

	DECLARE_DATADESC();
	
	[[= ks::reflect::Key{ .name = "alternateticksfix" } ]] float m_flAlternateTicksFix; // Scale factor to apply to the push speed when running with alternate ticks
	float m_flPushSpeed;
};

class CTriggerBombReset : public CBaseTrigger
{
	[[no_unique_address]] ks::kind_stamp< CTriggerBombReset > m_kindStamp{ this };
public:
	~CTriggerBombReset();
private:
public:
	DECLARE_CLASS(CTriggerBombReset, CBaseTrigger);

	void Spawn_Impl(void);
	void Touch_Impl(CBaseEntity *pOther);

};

class CTriggerTeleport : public CBaseTrigger
{
	[[no_unique_address]] ks::kind_stamp< CTriggerTeleport > m_kindStamp{ this };
public:
	~CTriggerTeleport();
private:
public:
	DECLARE_CLASS( CTriggerTeleport, CBaseTrigger );

	void Spawn_Impl( void );
	void Touch_Impl( CBaseEntity *pOther );

	[[= ks::reflect::Input{ .name = "SetRemoteDestination", .type = FIELD_STRING } ]] void InputSetTarget( inputdata_t &inputdata );

	[[= ks::reflect::Key{ .name = "landmark" } ]] string_t m_iLandmark;

private:
	[[= ks::reflect::Key{ .name = "UseLandmarkAngles" } ]] bool							m_bUseLandmarkAngles;
	[[= ks::reflect::Key{ .name = "CheckDestIfClearForPlayer" } ]] bool							m_bCheckDestIfClearForPlayer;

	CBaseEntity						*m_pentTarget;

	DECLARE_DATADESC();
};

class CTriggerToggleSave : public CBaseTrigger
{
	[[no_unique_address]] ks::kind_stamp< CTriggerToggleSave > m_kindStamp{ this };
public:
	~CTriggerToggleSave();
private:
public:
	DECLARE_CLASS( CTriggerToggleSave, CBaseTrigger );

	void Spawn_Impl( void );
	void Touch_Impl( CBaseEntity *pOther );

	[[= ks::reflect::Input{ .name = "Enable", .type = FIELD_VOID } ]] void InputEnable_Impl( inputdata_t &inputdata )
	{
		m_bDisabled = false;
	}

	[[= ks::reflect::Input{ .name = "Disable", .type = FIELD_VOID } ]] void InputDisable_Impl( inputdata_t &inputdata )
	{
		m_bDisabled = true;
	}

	[[= ks::reflect::Key{ .name = "StartDisabled" } ]] bool	m_bDisabled;		// Initial state
	
	DECLARE_DATADESC();
};

class CTriggerSave : public CBaseTrigger
{
	[[no_unique_address]] ks::kind_stamp< CTriggerSave > m_kindStamp{ this };
public:
	~CTriggerSave();
private:
public:
	DECLARE_CLASS( CTriggerSave, CBaseTrigger );

	void Spawn_Impl( void );
	void Touch_Impl( CBaseEntity *pOther );
	DECLARE_DATADESC();

	[[= ks::reflect::Key{ .name = "NewLevelUnit" } ]] bool m_bForceNewLevelUnit;
	[[= ks::reflect::Key{ .name = "DangerousTimer" } ]] float m_fDangerousTimer;
	[[= ks::reflect::Key{ .name = "MinimumHitPoints" } ]] int m_minHitPoints;
};

class CTriggerGravity : public CBaseTrigger
{
	[[no_unique_address]] ks::kind_stamp< CTriggerGravity > m_kindStamp{ this };
public:
	~CTriggerGravity();
private:
public:
	DECLARE_CLASS( CTriggerGravity, CBaseTrigger );

	void Spawn_Impl( void );
	void GravityTouch( CBaseEntity *pOther );
	void EndTouch_Impl(CBaseEntity *pOther);
};

class CMoveableCamera : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CMoveableCamera > m_kindStamp{ this };
public:
	~CMoveableCamera();
private:
public:
	DECLARE_CLASS( CMoveableCamera, CBaseEntity );

	CMoveableCamera();

	void Spawn_Impl( void );

	void Enable( void );
	void Enable_Impl( void );
	void Disable( void );
	void Disable_Impl( void );
	Vector GetEndPos( EHANDLE hTarget );
	float MoveTime( float flTime );
	float MoveTime_Impl( float flTime );
	void SetTarget( EHANDLE hTarget );

	void StartMovement( void );
	void FollowTarget( void );
	void Move( void );

	bool  m_bEnabled;
	bool  m_bDisableOnMoveEnd;
	bool  m_bMovementStarted;

	// these are interpolation vars used for interpolating the camera over time
	Vector m_vStartPos;
	QAngle m_vStartAngles;
	float m_flInterpStartTime;
	float m_flInterpTime;

	EHANDLE m_hTargetEnt;
};

class CTriggerCameraMultiplayer : public CMoveableCamera
{
	[[no_unique_address]] ks::kind_stamp< CTriggerCameraMultiplayer > m_kindStamp{ this };
public:
	~CTriggerCameraMultiplayer();
private:
	[[= ks::reflect::KeyFrom<"m_flInterpTime", ks::reflect::Key{ .name = "interp_time" } >{} ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTriggerCameraMultiplayer, CMoveableCamera );

	CTriggerCameraMultiplayer()
	{
		m_fov = 90;
		m_fovSpeed = 1;
		m_nTeamNum = -1;
	}

	void Spawn_Impl( void );
	void Enable_Impl( void );
	void Disable_Impl( void );
	void AddPlayer( CBasePlayer *player );
	void RemovePlayer( CBasePlayer *player );
	float MoveTime_Impl( float flTime );

	// Always transmit to clients so they know where to move the view to
	int UpdateTransmitState_Impl();

	DECLARE_DATADESC();

	// Input handlers
	[[= ks::reflect::Input{ .name = "Enable", .type = FIELD_VOID } ]] void InputEnable( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Disable", .type = FIELD_VOID } ]] void InputDisable( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "AddPlayer", .type = FIELD_VOID } ]] void InputAddPlayer( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "RemovePlayer", .type = FIELD_VOID } ]] void InputRemovePlayer( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "StartMovement", .type = FIELD_VOID } ]] void InputStartMovement( inputdata_t &inputdata );

private:
	std::vector< EHANDLE > m_players;
	[[= ks::reflect::Key{ .name = "fov" } ]] float m_fov;
	[[= ks::reflect::Key{ .name = "fov_rate" } ]] float m_fovSpeed;
	float m_fMoveTime;
	[[= ks::reflect::Key{ .name = "target_entity" } ]] string_t m_targetEntName;
	[[= ks::reflect::Key{ .name = "target_team" } ]] int m_nTeamNum;
};

class CTriggerCDAudio : public CBaseTrigger
{
	[[no_unique_address]] ks::kind_stamp< CTriggerCDAudio > m_kindStamp{ this };
public:
	~CTriggerCDAudio();
private:
public:
	DECLARE_CLASS( CTriggerCDAudio, CBaseTrigger );

	void Spawn_Impl( void );

	void Use_Impl( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );
	void PlayTrack( void );
	void Touch_Impl ( CBaseEntity *pOther );
};

class CTriggerProximity : public CBaseTrigger
{
	[[no_unique_address]] ks::kind_stamp< CTriggerProximity > m_kindStamp{ this };
public:
	~CTriggerProximity();
private:
public:

	DECLARE_CLASS( CTriggerProximity, CBaseTrigger );

	void Spawn_Impl(void);
	void Activate_Impl(void);
	void StartTouch_Impl(CBaseEntity *pOther);
	void EndTouch_Impl(CBaseEntity *pOther);

	void MeasureThink(void);

protected:

	EHANDLE m_hMeasureTarget;
	[[= ks::reflect::Key{ .name = "measuretarget" } ]] string_t m_iszMeasureTarget;		// The entity from which we measure proximities.
	[[= ks::reflect::Key{ .name = "radius" } ]] float m_fRadius;			// The radius around the measure target that we measure within.
	int m_nTouchers;			// Number of entities touching us.

	// Outputs
	[[= ks::reflect::Key{ .name = "NearestEntityDistance" } ]] COutputFloat m_NearestEntityDistance;

	DECLARE_DATADESC();
};

class CTriggerWind : public CBaseVPhysicsTrigger
{
	[[no_unique_address]] ks::kind_stamp< CTriggerWind > m_kindStamp{ this };
public:
	~CTriggerWind();
private:
	DECLARE_CLASS( CTriggerWind, CBaseVPhysicsTrigger );
public:
	DECLARE_DATADESC();

	void	Spawn_Impl( void );
	using BaseClass::KeyValue_Impl;
	bool	KeyValue_Impl( const char *szKeyName, const char *szValue );
	void	OnRestore_Impl();
	void	UpdateOnRemove_Impl();
	bool	CreateVPhysics_Impl();
	void	StartTouch_Impl( CBaseEntity *pOther );
	void	EndTouch_Impl( CBaseEntity *pOther );
	void	WindThink( void );
	int		DrawDebugTextOverlays_Impl( void );

	// Input handlers
	void	InputEnable( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetSpeed", .type = FIELD_INTEGER } ]] void	InputSetSpeed( inputdata_t &inputdata );

private:
	int 	m_nSpeedBase;	// base line for how hard the wind blows
	[[= ks::reflect::Key{ .name = "SpeedNoise" } ]] int		m_nSpeedNoise;	// noise added to wind speed +/-
	int		m_nSpeedCurrent;// current wind speed
	int		m_nSpeedTarget;	// wind speed I'm approaching

	int		m_nDirBase;		// base line for direction the wind blows (yaw)
	[[= ks::reflect::Key{ .name = "DirectionNoise" } ]] int		m_nDirNoise;	// noise added to wind direction
	int		m_nDirCurrent;	// the current wind direction
	int		m_nDirTarget;	// wind direction I'm approaching

	[[= ks::reflect::Key{ .name = "HoldTime" } ]] int		m_nHoldBase;	// base line for how long to wait before changing wind
	[[= ks::reflect::Key{ .name = "HoldNoise" } ]] int		m_nHoldNoise;	// noise added to how long to wait before changing wind

	bool	m_bSwitch;		// when does wind change

	IPhysicsMotionController*	m_pWindController;
	CPhysicsWind				m_WindCallback;

};

class CTriggerHierarchy : public CTriggerMultiple
{
	[[no_unique_address]] ks::kind_stamp< CTriggerHierarchy > m_kindStamp{ this };
public:
	~CTriggerHierarchy();
private:
	DECLARE_CLASS( CTriggerHierarchy, CTriggerMultiple );
public:
	DECLARE_DATADESC();

	[[= ks::reflect::Key{ .name = "childfiltername" } ]] string_t					m_iChildFilterName;
	CHandle<class CBaseFilter>	m_hChildFilter;

	void Activate_Impl( void );
	bool PassesTriggerFilters_Impl( CBaseEntity *pOther );

	bool HasChildThatPassesChildFilter( CBaseEntity *pEnt );
};

class CTriggerImpact : public CTriggerMultiple
{
	[[no_unique_address]] ks::kind_stamp< CTriggerImpact > m_kindStamp{ this };
public:
	~CTriggerImpact();
private:
	DECLARE_CLASS( CTriggerImpact, CTriggerMultiple );
public:
	DECLARE_DATADESC();

	[[= ks::reflect::Key{ .name = "Magnitude" } ]] float	m_flMagnitude;
	[[= ks::reflect::Key{ .name = "Noise" } ]] float	m_flNoise;
	[[= ks::reflect::Key{ .name = "Viewkick" } ]] float	m_flViewkick;

	void	Spawn_Impl( void );
	void	StartTouch_Impl( CBaseEntity *pOther );

	// Inputs
	[[= ks::reflect::Input{ .name = "SetMagnitude", .type = FIELD_FLOAT } ]] void InputSetMagnitude( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Impact", .type = FIELD_VOID } ]] void InputImpact( inputdata_t &inputdata );

	// Outputs
	[[= ks::reflect::Key{ .name = "ImpactForce" } ]] COutputVector	m_pOutputForce;		// Output force in case anyone else wants to use it

	// Debug
	int		DrawDebugTextOverlays_Impl(void);
};

class CTriggerPlayerMovement : public CBaseTrigger
{
	[[no_unique_address]] ks::kind_stamp< CTriggerPlayerMovement > m_kindStamp{ this };
public:
	~CTriggerPlayerMovement();
private:
	[[= ks::reflect::NetTable{ .name = "DT_TriggerPlayerMovement" } ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CTriggerPlayerMovement, CBaseTrigger );
	DECLARE_SERVERCLASS();
public:

	void Spawn_Impl( void );
	void StartTouch_Impl( CBaseEntity *pOther );
	void EndTouch_Impl( CBaseEntity *pOther );
	
};

class CTriggerSoundOperator : public CBaseTrigger
{
	[[no_unique_address]] ks::kind_stamp< CTriggerSoundOperator > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	CTriggerSoundOperator();
private:
public:
	~CTriggerSoundOperator();
private:
	[[= ks::reflect::NetTable{ .name = "DT_TriggerSoundOperator" } ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CTriggerSoundOperator, CBaseTrigger );
	DECLARE_SERVERCLASS();
public:

	void Spawn_Impl( void );
	void StartTouch_Impl( CBaseEntity *pOther );
	void EndTouch_Impl( CBaseEntity *pOther );

	DECLARE_DATADESC();

protected:
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Key{ .name = "sosvar" } ]] ks::net::var< int > m_nSoundOperator{ this };
};

class CTriggerVPhysicsMotion : public CBaseVPhysicsTrigger, public IMotionEvent
{
	[[no_unique_address]] ks::kind_stamp< CTriggerVPhysicsMotion > m_kindStamp{ this };
public:
	~CTriggerVPhysicsMotion();
private:
	DECLARE_CLASS( CTriggerVPhysicsMotion, CBaseVPhysicsTrigger );

public:
	void Spawn_Impl();
	void Precache_Impl();
	void UpdateOnRemove_Impl();
	bool CreateVPhysics_Impl();
	void OnRestore_Impl();

	// UNDONE: Pass trigger event in or change Start/EndTouch.  Add ITriggerVPhysics perhaps?
	// BUGBUG: If a player touches two of these, his movement will screw up.
	// BUGBUG: If a player uses crouch/uncrouch it will generate touch events and clear the motioncontroller flag
	void StartTouch_Impl( CBaseEntity *pOther );
	void EndTouch_Impl( CBaseEntity *pOther );

	[[= ks::reflect::Input{ .name = "SetVelocityLimitTime", .type = FIELD_STRING } ]] void InputSetVelocityLimitTime( inputdata_t &inputdata );

	float LinearLimit();

	inline bool HasGravityScale() { return m_gravityScale != 1.0 ? true : false; }
	inline bool HasAirDensity() { return m_addAirDensity != 0 ? true : false; }
	inline bool HasLinearLimit() { return LinearLimit() != 0.0f; }
	inline bool HasLinearScale() { return m_linearScale != 1.0 ? true : false; }
	inline bool HasAngularLimit() { return m_angularLimit != 0 ? true : false; }
	inline bool HasAngularScale() { return m_angularScale != 1.0 ? true : false; }
	inline bool HasLinearForce() { return m_linearForce != 0.0 ? true : false; }

	DECLARE_DATADESC();

	simresult_e Simulate( IPhysicsMotionController *pController, IPhysicsObject *pObject, float deltaTime, Vector &linear, AngularImpulse &angular );

private:
	IPhysicsMotionController	*m_pController;

	EntityParticleTrailInfo_t	m_ParticleTrail;

	[[= ks::reflect::Key{ .name = "SetGravityScale", .input = true } ]] float						m_gravityScale;
	[[= ks::reflect::Key{ .name = "SetAdditionalAirDensity", .input = true } ]] float						m_addAirDensity;
	[[= ks::reflect::Key{ .name = "SetVelocityLimit", .input = true } ]] float						m_linearLimit;
	[[= ks::reflect::Key{ .name = "SetVelocityLimitDelta", .input = true } ]] float						m_linearLimitDelta;
	float						m_linearLimitTime;
	float						m_linearLimitStart;
	float						m_linearLimitStartTime;
	[[= ks::reflect::Key{ .name = "SetVelocityScale", .input = true } ]] float						m_linearScale;
	[[= ks::reflect::Key{ .name = "SetAngVelocityLimit", .input = true } ]] float						m_angularLimit;
	[[= ks::reflect::Key{ .name = "SetAngVelocityScale", .input = true } ]] float						m_angularScale;
	[[= ks::reflect::Key{ .name = "SetLinearForce", .input = true } ]] float						m_linearForce;
	[[= ks::reflect::Key{ .name = "SetLinearForceAngles", .input = true } ]] QAngle						m_linearForceAngles;
};

class CServerRagdollTrigger : public CBaseTrigger
{
	[[no_unique_address]] ks::kind_stamp< CServerRagdollTrigger > m_kindStamp{ this };
public:
	~CServerRagdollTrigger();
private:
	DECLARE_CLASS( CServerRagdollTrigger, CBaseTrigger );

public:

	void StartTouch_Impl( CBaseEntity *pOther );
	void EndTouch_Impl( CBaseEntity *pOther );
	void Spawn_Impl( void );

};

class CTriggerAutoCrouch : public CBaseTrigger
{
	[[no_unique_address]] ks::kind_stamp< CTriggerAutoCrouch > m_kindStamp{ this };
public:
	~CTriggerAutoCrouch();
private:
public:
	DECLARE_CLASS( CTriggerAutoCrouch, CBaseTrigger );

	void Spawn_Impl( void );

	bool PassesTriggerFilters_Impl( CBaseEntity *pOther )
	{
		return pOther && pOther->IsPlayer();
	}

	void StartTouch_Impl( CBaseEntity *pOther );
	void EndTouch_Impl( CBaseEntity *pOther );

};
