// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

module;
#include "irecipientfilter.h"
#include "networkvar.h"
#include "server_class.h"
#include "reflect_sendtable.h"
#include "dt_common.h"
#include "edict.h"
#include "eiface.h"
#include "responserules/response_types.h"
#include "studio.h"
#include "vphysics_interface.h"
#include "baseentity.h"
#include "predictable_entity.h"
#include "util.h"
#include "declare_class.h"
#include "model_types.h"
#include "reflect.h"
#include "reflect_datamap.h"
#include "dt_recv.h"
#include "reflect_annotations.h"
#include "worldsize.h"
#include "shareddefs.h"
#include "bone_setup.h"
module ks.server:basetempentity_ents;

import ks.core.dbg;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.vector;
import ks.platform;
import ks.tier1.convar;
import ks.tier1.createinterface;
import ks.tier1.reflect_wirevar;
import ks.game.shareddefs;
import std;
import ks.tier1.closed_set;
import std.compat;
import ks.core.basetypes;
import ks.tier1.interfaces;
import ks.tier1.small_vector;
import ks.game.gamemovement;
import ks.game.mapentities_shared;
import ks.tier1.exprevaluator;
import ks.game.beam_flags;
import ks.tier1.strtools;
import ks.core.types;
import ks.core.numeric;
import ks.core.random;
import ks.math.ssemath;
import ks.math.transform;
import ks.math.vmatrix;
import :animating;
import :breakable;
import :brush;
import :combat_character;
import :core_types;
import :cstrike15.bot.bot;
import :econ.econ_item_schema_minimal;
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

void SendProxy_FuncRotatingAngle( const SendProp *pProp, const void *pStruct,
    const void *pData, DVariant *pOut, int iElement, int objectID );

void SendProxy_FuncRotatingOrigin( const SendProp *pProp, const void *pStruct,
    const void *pData, DVariant *pOut, int iElement, int objectID );

void SendProxy_FuncRotatingSimulationTime( const SendProp *pProp, const void *pStruct,
    const void *pData, DVariant *pOut, int iElement, int objectID );

// The entity classes of basetempentity.cpp (their members are defined there), visible to :entity_kinds.

class CInfoTarget : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CInfoTarget > m_kindStamp{ this };
public:
	~CInfoTarget();
private:
public:
	DECLARE_CLASS( CInfoTarget, CPointEntity );

	void	Spawn_Impl( void );
	 int UpdateTransmitState_Impl();
};

class CBeamSpotlight : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CBeamSpotlight > m_kindStamp{ this };
public:
	~CBeamSpotlight();
private:
	[[= ks::reflect::NetTable{ .name = "DT_BeamSpotlight" } ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CBeamSpotlight, CBaseEntity );
public:
	DECLARE_DATADESC();
	DECLARE_SERVERCLASS();

	CBeamSpotlight();

	void	Spawn_Impl( void );
	void	Precache_Impl( void );

	[[= ks::reflect::Input{ .name = "LightOn",  .type = FIELD_VOID } ]] void InputTurnOn( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "LightOff", .type = FIELD_VOID } ]] void InputTurnOff( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Start",    .type = FIELD_VOID } ]] void InputStart( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Stop",     .type = FIELD_VOID } ]] void InputStop( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Reverse",  .type = FIELD_VOID } ]] void InputReverse( inputdata_t &inputdata );

protected:
	public: using BaseClass::KeyValue_Impl;
	bool KeyValue_Impl( const char *szKeyName, const char *szValue );
	protected:

private:
	public: int  UpdateTransmitState_Impl();
	private:
	void RecalcRotation( void );

	[[= ks::reflect::Net{ .bits = 16, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nHaloIndex{ this };

	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bSpotlightOn{ this, false };
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bHasDynamicLight{ this, true };

	[[= ks::reflect::Key{ .name = "SpotlightLength" } ]] [[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_flSpotlightMaxLength{ this, 500.0f };
	[[= ks::reflect::Key{ .name = "SpotlightWidth" } ]] [[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_flSpotlightGoalWidth{ this, 50.0f };
	[[= ks::reflect::Key{ .name = "HDRColorScale" } ]] [[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_flHDRColorScale{ this, 0.7f };
	ks::net::var< int > m_nMinDXLevel{ this };
	[[= ks::reflect::Net{ .bits = 2, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nRotationAxis{ this, 0 };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_flRotationSpeed{ this, 0.0f };

	[[= ks::reflect::Key{ .name = "maxspeed" } ]] float m_flmaxSpeed;
	bool m_isRotating;
	bool m_isReversed;

public:
	// Split from one declaration: each output needs its own external name.
	[[= ks::reflect::Key{ .name = "OnLightOn" } ]]  COutputEvent m_OnOn;
	[[= ks::reflect::Key{ .name = "OnLightOff" } ]] COutputEvent m_OnOff;
};

class CFuncWall : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CFuncWall > m_kindStamp{ this };
public:
	~CFuncWall();
private:
public:
	DECLARE_DATADESC();
	DECLARE_CLASS( CFuncWall, CBaseEntity );
	void	Spawn_Impl( void );
	bool	CreateVPhysics_Impl( void );
	void	Use_Impl( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );

	int		m_nState;
};

class CFuncWallToggle : public CFuncWall
{
	[[no_unique_address]] ks::kind_stamp< CFuncWallToggle > m_kindStamp{ this };
public:
	~CFuncWallToggle();
private:
public:
	DECLARE_CLASS( CFuncWallToggle, CFuncWall );

	DECLARE_DATADESC();

	void	Spawn_Impl( void );
	void	Use_Impl( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );

	[[= ks::reflect::Input{ .name = "Toggle", .type = FIELD_VOID } ]] void	InputToggle( inputdata_t &inputdata );

	void	TurnOff( void );
	void	TurnOn( void );
	bool	IsOn( void );
};

class CFuncVehicleClip : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CFuncVehicleClip > m_kindStamp{ this };
public:
	~CFuncVehicleClip();
private:
public:
	DECLARE_CLASS( CFuncVehicleClip, CBaseEntity );
	DECLARE_DATADESC();

	void Spawn_Impl();
	bool CreateVPhysics_Impl( void );

	[[= ks::reflect::Input{ .name = "Enable", .type = FIELD_VOID } ]] void InputEnable( inputdata_t &data );
	[[= ks::reflect::Input{ .name = "Disable", .type = FIELD_VOID } ]] void InputDisable( inputdata_t &data );

private:
};

class CFuncConveyor : public CFuncWall
{
	[[no_unique_address]] ks::kind_stamp< CFuncConveyor > m_kindStamp{ this };
public:
	~CFuncConveyor();
private:
	[[= ks::reflect::NetTable{ .name = "DT_FuncConveyor" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CFuncConveyor, CFuncWall );
	DECLARE_DATADESC();
	DECLARE_SERVERCLASS();

	CFuncConveyor();

	void	Spawn_Impl( void );
	void	Use_Impl( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );
	void	UpdateSpeed( float flNewSpeed );

	void	GetGroundVelocityToApply_Impl( Vector &vecGroundVel );

	// Input handlers.
	[[= ks::reflect::Input{ .name = "ToggleDirection", .type = FIELD_VOID } ]] void	InputToggleDirection( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetSpeed", .type = FIELD_VOID } ]] void	InputSetSpeed( inputdata_t &inputdata );

private:

	[[= ks::reflect::Key{ .name = "movedir" } ]] Vector m_vecMoveDir;
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_flConveyorSpeed{ this };
};

class CFuncIllusionary : public CBaseEntity 
{
	[[no_unique_address]] ks::kind_stamp< CFuncIllusionary > m_kindStamp{ this };
public:
	~CFuncIllusionary();
private:
	DECLARE_CLASS( CFuncIllusionary, CBaseEntity );
public:
	void Spawn_Impl( void );
};

class CFuncRotating : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CFuncRotating > m_kindStamp{ this };
public:
	~CFuncRotating();
private:
	[[= ks::reflect::NetTable{ .name = "DT_FuncRotating" } ]]
	[[= ks::reflect::From<"m_vecOrigin", ks::reflect::Net{ .bits = -1, .low = 0.0f, .high = kHighDefault, .flags = SPROP_COORD|SPROP_CHANGES_OFTEN, .enc = ks::reflect::WireEnc::Vector }, SendProxy_FuncRotatingOrigin>{} ]]
	[[= ks::reflect::From<"m_angRotation", ks::reflect::Net{ .bits = 13, .flags = SPROP_CHANGES_OFTEN, .index = 0 }, SendProxy_FuncRotatingAngle>{} ]]
	[[= ks::reflect::From<"m_angRotation", ks::reflect::Net{ .bits = 13, .flags = SPROP_CHANGES_OFTEN, .index = 1 }, SendProxy_FuncRotatingAngle>{} ]]
	[[= ks::reflect::From<"m_angRotation", ks::reflect::Net{ .bits = 13, .flags = SPROP_CHANGES_OFTEN, .index = 2 }, SendProxy_FuncRotatingAngle>{} ]]
	[[= ks::reflect::From<"m_flSimulationTime", ks::reflect::Net{ .bits = SIMULATION_TIME_WINDOW_BITS, .flags = SPROP_UNSIGNED|SPROP_CHANGES_OFTEN|SPROP_ENCODED_AGAINST_TICKCOUNT, .enc = ks::reflect::WireEnc::Int }, SendProxy_FuncRotatingSimulationTime>{} ]]
	[[= ks::reflect::Exclude{ .table = "DT_BaseEntity", .prop = "m_angRotation" } ]]
	[[= ks::reflect::Exclude{ .table = "DT_BaseEntity", .prop = "m_vecOrigin" } ]]
	[[= ks::reflect::Exclude{ .table = "DT_BaseEntity", .prop = "m_flSimulationTime" } ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CFuncRotating, CBaseEntity );
public:
	// basic functions
	void Spawn_Impl( void  );
	void Precache_Impl( void  );
	bool CreateVPhysics_Impl( void );
	void SpinUpMove( void );
	void SpinDownMove( void );
	using BaseClass::KeyValue_Impl;
	bool KeyValue_Impl( const char *szKeyName, const char *szValue );
	void HurtTouch ( CBaseEntity *pOther );
	void RotatingUse( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );
	void RotateMove( void );
	void ReverseMove( void );
	void RampPitchVol( void );
	void Blocked_Impl( CBaseEntity *pOther );
	void SetTargetSpeed( float flSpeed );
	void UpdateSpeed( float flNewSpeed );
	
	int	 DrawDebugTextOverlays_Impl(void);

	DECLARE_DATADESC();
	DECLARE_SERVERCLASS();

protected:
	bool SpinDown( float flTargetSpeed );
	float GetMoveSpeed( float flSpeed );

	float GetNextMoveInterval() const;

	// If our euler angle is starting to get too big, normalize it
	void NormalizeAngleIfNeeded();

	// Input handlers
	[[= ks::reflect::Input{ .name = "SetSpeed", .type = FIELD_FLOAT } ]] void InputSetSpeed( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "GetSpeed", .type = FIELD_VOID } ]] void InputGetSpeed( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Start", .type = FIELD_VOID } ]] void InputStart( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Stop", .type = FIELD_VOID } ]] void InputStop( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "StartForward", .type = FIELD_VOID } ]] void InputStartForward( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "StartBackward", .type = FIELD_VOID } ]] void InputStartBackward( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Toggle", .type = FIELD_VOID } ]] void InputToggle( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Reverse", .type = FIELD_VOID } ]] void InputReverse( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "StopAtStartPos", .type = FIELD_VOID } ]] void InputStopAtStartPos( inputdata_t &inputdata );

	QAngle	m_vecMoveAng;

	float m_flFanFriction;
	float m_flAttenuation;
	float m_flVolume;
	float m_flTargetSpeed;			// Target value for m_flSpeed, used for spinning up and down.
	[[= ks::reflect::Key{ .name = "maxspeed" } ]] float m_flMaxSpeed;				// Maximum value for m_flSpeed, used for ramping sound effects.
	[[= ks::reflect::Key{ .name = "dmg" } ]] float m_flBlockDamage;			// Damage inflicted when blocked.
	[[= ks::reflect::As{ FIELD_SOUNDNAME } ]] [[= ks::reflect::Key{ .name = "message" } ]] string_t m_NoiseRunning;
	bool m_bReversed;

	QAngle	m_angStart;
	bool m_bStopAtStartPos;

	[[= ks::reflect::Key{ .name = "solidbsp" } ]] bool m_bSolidBsp;				// Brush is SOLID_BSP

	//outputs
	[[= ks::reflect::Key{ .name = "OnGetSpeed" } ]] COutputFloat m_OnGetSpeed;	// Used for polling the speed value.

public:
	Vector m_vecClientOrigin;
	QAngle m_vecClientAngles;
};

class CFuncVPhysicsClip : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CFuncVPhysicsClip > m_kindStamp{ this };
public:
	~CFuncVPhysicsClip();
private:
	DECLARE_DATADESC();
	DECLARE_CLASS( CFuncVPhysicsClip, CBaseEntity );

public:
	void Spawn_Impl();
	void Activate_Impl();
	bool CreateVPhysics_Impl( void );

	bool EntityPassesFilter( CBaseEntity *pOther );
	bool ForceVPhysicsCollide_Impl( CBaseEntity *pEntity );

	[[= ks::reflect::Input{ .name = "Enable", .type = FIELD_VOID } ]] void InputEnable( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Disable", .type = FIELD_VOID } ]] void InputDisable( inputdata_t &inputdata );

private:

	[[= ks::reflect::Key{ .name = "filtername" } ]] string_t						m_iFilterName;
	CHandle<CBaseFilter>			m_hFilter;
	bool							m_bDisabled;
};
