// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

module;
#include "declare_class.h"
#include "eiface.h"
#include "shareddefs.h"
#include "cmodel.h"
#include "igameevents.h"
#include "networkvar.h"
#include "reflect_annotations.h"
#include "server_class.h"
#include "vphysics_interface.h"
#include "bspfile.h"
#include "string_t.h"
#include "edict.h"
#include "ihandleentity.h"
#include "ispatialpartition.h"
#include "responserules/response_types.h"
#include "baseentity.h"
#include "filesystem.h"
#include "vcollide_parse.h"
#include "vphysics/object_hash.h"
#include "vphysics/constraints.h"
#include "iservernetworkable.h"
#include "SoundEmitterSystem/isoundemittersystembase.h"
#include "const.h"
#include "irecipientfilter.h"
#include "rope_shared.h"
#include "videocfg/videocfg.h"
#include "vscript/ivscript.h"
// headers the original (pre-split) context of these declarations included
#include <stddef.h>
#include "studio.h"
#include "animation.h"
#include "bone_setup.h"
#include "predictable_entity.h"
#include "vscript_game.h"
#include "gamestringpool.h"
#include "props_shared.h"
#include "bone_accessor.h"

module ks.server:phys_objects;

import std;
import ks.tier1.closed_set;
import std.compat;
import ks.math.compressed_vector;
import ks.math.vector;
import ks.platform;
import ks.tier1.byte_reader;
import ks.tier1.byte_writer;
import ks.tier1.keyvalues;
import ks.tier1.kvpacker;
import ks.tier1.reflect_wirevar;
import ks.tier1.timeutils;
import ks.tier1.uniqueid;
import ks.core.basetypes;
import ks.core.color;
import ks.core.dbg;
import ks.core.types;
import ks.math.mathlib;
import ks.tier1.memstack;
import ks.game.shareddefs;
import ks.core.random;
import ks.core.vprof;
import ks.math.vector2d;
import ks.tier1.convar;
import ks.tier1.exprevaluator;
import ks.tier1.generichash;
import ks.tier1.vector_ops;
import ks.core.threadtools;
import ks.game.ai_activity;
import ks.core.wchartypes;
import ks.tier1.createinterface;
import ks.tier1.strtools;
import ks.tier1.bitbuf;
import ks.tier1.icvar;
import ks.tier1.interfaces;
import ks.tier1.playerid;
import ks.tier1.registry;
import ks.math.pfns;
import ks.vstdlib.callqueue;
import :animating;
import :breakable;
import :combat_character;
import :core_types;
import :effects;
import :entity;
import :entity_core;
import :entity_handle;
import :entity_io;
import :physics;
import :player;

using namespace ::ks::reflect;


// declarations / purview macros repeated from their home partition

// UNDONE: Hook collisions into the physics system to generate touch functions and take damage on falls
// UNDONE: Base class PhysBrush
class CPhysBox : public CBreakable
{
	[[no_unique_address]] ks::kind_stamp< CPhysBox > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_PhysBox" } ]]
	static constexpr bool ks_class = true;

DECLARE_CLASS( CPhysBox, CBreakable );

public:
	DECLARE_SERVERCLASS();

	void	Spawn_Impl ( void );
	bool	CreateVPhysics_Impl();
	void	Move( const Vector &force );
	int ObjectCaps_Impl();
	void Use_Impl( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );
	
	int DrawDebugTextOverlays_Impl(void);

	void VPhysicsUpdate_Impl( IPhysicsObject *pPhysics );
	void VPhysicsCollision_Impl( int index, gamevcollisionevent_t *pEvent );
	int		OnTakeDamage_Impl( const CTakeDamageInfo &info );
	void		 EnableMotion( void );

	bool CanBePickedUpByPhyscannon();

	// IPlayerPickupVPhysics
	void OnPhysGunPickup_Impl( CBasePlayer *pPhysGunUser, PhysGunPickup_t reason );
	void OnPhysGunDrop_Impl( CBasePlayer *pPhysGunUser, PhysGunDrop_t Reason );

	bool		 HasPreferredCarryAnglesForPlayer_Impl( CBasePlayer *pPlayer );
	QAngle PreferredCarryAngles_Impl( void ) { return m_angPreferredCarryAngles; }

	int			ExploitableByPlayer() const { return m_iExploitableByPlayer; }

	// inputs
	[[= ks::reflect::Input{ .name = "Wake", .type = FIELD_VOID } ]] void InputWake( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Sleep", .type = FIELD_VOID } ]] void InputSleep( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "EnableMotion", .type = FIELD_VOID } ]] void InputEnableMotion( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "DisableMotion", .type = FIELD_VOID } ]] void InputDisableMotion( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Enable", .type = FIELD_VOID } ]] void InputEnable( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Disable", .type = FIELD_VOID } ]] void InputDisable( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "ForceDrop", .type = FIELD_VOID } ]] void InputForceDrop( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "DisableFloating", .type = FIELD_VOID } ]] void InputDisableFloating( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "BecomeDebris", .type = FIELD_VOID } ]] void InputBecomeDebris( inputdata_t &inputdata );

	DECLARE_DATADESC();
	
protected:
	[[= ks::reflect::Key{ .name = "Damagetype" } ]] int				m_damageType;
	[[= ks::reflect::Key{ .name = "massScale" } ]] float			m_massScale;
	[[= ks::reflect::Key{ .name = "overridescript" } ]] string_t		m_iszOverrideScript;
	[[= ks::reflect::Key{ .name = "damagetoenablemotion" } ]] int				m_damageToEnableMotion;
	[[= ks::reflect::Key{ .name = "forcetoenablemotion" } ]] float			m_flForceToEnableMotion;
	[[= ks::reflect::Key{ .name = "preferredcarryangles" } ]] QAngle			m_angPreferredCarryAngles;
	[[= ks::reflect::Key{ .name = "notsolid" } ]] bool			m_bNotSolidToWorld;
	[[= ks::reflect::Key{ .name = "ExploitableByPlayer" } ]] int				m_iExploitableByPlayer;

	// Outputs
	[[= ks::reflect::Key{ .name = "OnDamaged" } ]] COutputEvent	m_OnDamaged;
	[[= ks::reflect::Key{ .name = "OnAwakened" } ]] COutputEvent	m_OnAwakened;
	[[= ks::reflect::Key{ .name = "OnMotionEnabled" } ]] COutputEvent	m_OnMotionEnabled;
	[[= ks::reflect::Key{ .name = "OnPhysGunPickup" } ]] COutputEvent	m_OnPhysGunPickup;
	[[= ks::reflect::Key{ .name = "OnPhysGunPunt" } ]] COutputEvent	m_OnPhysGunPunt;
	[[= ks::reflect::Key{ .name = "OnPhysGunOnlyPickup" } ]] COutputEvent	m_OnPhysGunOnlyPickup;
	[[= ks::reflect::Key{ .name = "OnPhysGunDrop" } ]] COutputEvent	m_OnPhysGunDrop;
	[[= ks::reflect::Key{ .name = "OnPlayerUse" } ]] COutputEvent	m_OnPlayerUse;

	CHandle<CBasePlayer>	m_hCarryingPlayer;	// Player who's carrying us
};

// ---------------------------------------------------------------------
//
// CPhysExplosion -- physically simulated explosion
//
// ---------------------------------------------------------------------
inline constexpr auto SF_PHYSEXPLOSION_NODAMAGE = 0x0001;

inline constexpr auto SF_PHYSEXPLOSION_PUSH_PLAYER = 0x0002;

inline constexpr auto SF_PHYSEXPLOSION_RADIAL = 0x0004;

inline constexpr auto SF_PHYSEXPLOSION_TEST_LOS = 0x0008;

inline constexpr auto SF_PHYSEXPLOSION_DISORIENT_PLAYER = 0x0010;

class CPhysExplosion : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CPhysExplosion > m_kindStamp{ this };
public:
	DECLARE_CLASS( CPhysExplosion, CPointEntity );

	void	Spawn_Impl ( void );
	void	Explode( CBaseEntity *pActivator, CBaseEntity *pCaller );
	void	ExplodeAndRemove( CBaseEntity *pActivator, CBaseEntity *pCaller );

	CBaseEntity *FindEntity( CBaseEntity *pEntity, CBaseEntity *pActivator, CBaseEntity *pCaller );

	int DrawDebugTextOverlays_Impl(void);

	// Input handlers
	[[= ks::reflect::Input{ .name = "Explode", .type = FIELD_VOID } ]] void InputExplode( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "ExplodeAndRemove", .type = FIELD_VOID } ]] void InputExplodeAndRemove( inputdata_t &inputdata );

	DECLARE_DATADESC();
	
	float		GetRadius( void );
	[[= ks::reflect::Key{ .name = "magnitude" } ]] float		m_damage;
	[[= ks::reflect::Key{ .name = "radius" } ]] float		m_radius;
	[[= ks::reflect::Key{ .name = "targetentityname" } ]] string_t	m_targetEntityName;
	[[= ks::reflect::Key{ .name = "inner_radius" } ]] float		m_flInnerRadius;
	
	[[= ks::reflect::Key{ .name = "OnPushedPlayer" } ]] COutputEvent	m_OnPushedPlayer;	
};

void CreatePhysExplosion( Vector origin, float magnitude, float radius, string_t target, float innerRadius, int flags );

//==================================================
// CPhysImpact
//==================================================

class CPhysImpact : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CPhysImpact > m_kindStamp{ this };
public:
	DECLARE_CLASS( CPhysImpact, CPointEntity );

	void		Spawn_Impl( void );
	//void		Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );
	void		Activate_Impl( void );

	[[= ks::reflect::Input{ .name = "Impact", .type = FIELD_VOID } ]] void		InputImpact( inputdata_t &inputdata );

	DECLARE_DATADESC();

private:

	void		PointAtEntity( void );

	[[= ks::reflect::Key{ .name = "magnitude" } ]] float		m_damage;
	[[= ks::reflect::Key{ .name = "distance" } ]] float		m_distance;
	[[= ks::reflect::Key{ .name = "directionentityname" } ]] string_t	m_directionEntityName;
};

//-----------------------------------------------------------------------------
// Purpose: A magnet that creates constraints between itself and anything it touches 
//-----------------------------------------------------------------------------

struct magnetted_objects_t
{
	IPhysicsConstraint *pConstraint;
	EHANDLE			   hEntity;

	DECLARE_SIMPLE_DATADESC();
};

class CPhysMagnet : public CBaseAnimating
{
	[[no_unique_address]] ks::kind_stamp< CPhysMagnet > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_PhysMagnet" } ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CPhysMagnet, CBaseAnimating );
public:
	DECLARE_DATADESC();
	DECLARE_SERVERCLASS();

	CPhysMagnet();
	~CPhysMagnet();

	void	Spawn_Impl( void );
	void	Precache_Impl( void );
	void	Touch_Impl( CBaseEntity *pOther );
	void	VPhysicsCollision_Impl( int index, gamevcollisionevent_t *pEvent );
	void	DoMagnetSuck( CBaseEntity *pOther );
	void	SetConstraintGroup( IPhysicsConstraintGroup *pGroup );

	bool	IsOn( void ) { return m_bActive; }
	int		GetNumAttachedObjects( void );
	float	GetTotalMassAttachedObjects( void );
	CBaseEntity *GetAttachedObject( int iIndex );

	// Checking for hitting something
	void	ResetHasHitSomething( void ) { m_bHasHitSomething = false; }
	bool	HasHitSomething( void ) { return m_bHasHitSomething; }

	// Inputs
	[[= ks::reflect::Input{ .name = "Toggle", .type = FIELD_VOID } ]] void	InputToggle( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "TurnOn", .type = FIELD_VOID } ]] void	InputTurnOn( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "TurnOff", .type = FIELD_VOID } ]] void	InputTurnOff( inputdata_t &inputdata );

	void	InputConstraintBroken( inputdata_t &inputdata );

	void	DetachAll( void );

// IPhysicsConstraintEvent
public:
	void	ConstraintBroken( IPhysicsConstraint *pConstraint );
	
protected:
	// Outputs
	[[= ks::reflect::Key{ .name = "OnAttach" } ]] COutputEvent	m_OnMagnetAttach;
	[[= ks::reflect::Key{ .name = "OnDetach" } ]] COutputEvent	m_OnMagnetDetach;

	// Keys
	[[= ks::reflect::Key{ .name = "massScale" } ]] float			m_massScale;
	[[= ks::reflect::Key{ .name = "overridescript" } ]] string_t		m_iszOverrideScript;
	[[= ks::reflect::Key{ .name = "forcelimit" } ]] float			m_forceLimit;
	[[= ks::reflect::Key{ .name = "torquelimit" } ]] float			m_torqueLimit;

	std::vector< magnetted_objects_t >	m_MagnettedEntities;
	IPhysicsConstraintGroup				*m_pConstraintGroup;

	bool			m_bActive;
	bool			m_bHasHitSomething;
	float			m_flTotalMass;
	float			m_flRadius;
	float			m_flNextSuckTime;
	[[= ks::reflect::Key{ .name = "maxobjects" } ]] int				m_iMaxObjectsAttached;
};



//==================================================
// CPlasma
//==================================================

//NOTENOTE: Mirrored in cl_dll/c_plasma.cpp
inline constexpr auto bitsPLASMA_FREE = 0x00000002;

class CThrustController : public IMotionEvent
{
	DECLARE_SIMPLE_DATADESC();

public:
	IMotionEvent::simresult_e Simulate( IPhysicsMotionController *pController, IPhysicsObject *pObject, float deltaTime, Vector &linear, AngularImpulse &angular );

	void CalcThrust( const Vector &position, const Vector &direction, IPhysicsObject *pPhys );

	Vector			m_thrustVector;
	AngularImpulse	m_torqueVector;
	[[= ks::reflect::Key{ .name = "thrust" } ]] float			m_thrust;
};

class CPhysicsCannister : public CBaseCombatCharacter, public CDefaultPlayerPickupVPhysics
{
	[[no_unique_address]] ks::kind_stamp< CPhysicsCannister > m_kindStamp{ this };
	DECLARE_CLASS( CPhysicsCannister, CBaseCombatCharacter );
public:
	~CPhysicsCannister( void );

	void Spawn_Impl( void );
	void Precache_Impl( void );
	void OnRestore_Impl();
	bool CreateVPhysics_Impl();

	DECLARE_DATADESC();
	void VPhysicsUpdate_Impl( IPhysicsObject *pPhysics );

	QAngle PreferredCarryAngles_Impl( void ) { return QAngle( -90, 0, 0 ); }
	bool HasPreferredCarryAnglesForPlayer_Impl( CBasePlayer *pPlayer ) { return true; }

	//
	// Input handlers.
	//
	[[= ks::reflect::Input{ .name = "Activate", .type = FIELD_VOID } ]] void InputActivate(inputdata_t &data);
	[[= ks::reflect::Input{ .name = "Deactivate", .type = FIELD_VOID } ]] void InputDeactivate(inputdata_t &data);
	[[= ks::reflect::Input{ .name = "Explode", .type = FIELD_VOID } ]] void InputExplode(inputdata_t &data);
	[[= ks::reflect::Input{ .name = "Wake", .type = FIELD_VOID } ]] void InputWake( inputdata_t &data );

	bool TestCollision_Impl( const Ray_t &ray, unsigned int mask, trace_t& trace );

	int OnTakeDamage_Impl( const CTakeDamageInfo &info );

	int ObjectCaps_Impl() 
	{ 
		return (BaseClass::ObjectCaps_Impl() | FCAP_IMPULSE_USE);
	}
	void Use_Impl( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );

	void CannisterActivate( CBaseEntity *pActivator, const Vector &thrustOffset );
	void CannisterFire( CBaseEntity *pActivator );
	void Deactivate( void );
	void Explode( CBaseEntity *pAttacker );
	void ExplodeTouch( CBaseEntity *pOther );
	void VPhysicsCollision_Impl( int index, gamevcollisionevent_t *pEvent );

	// Don't treat as a live target
	bool IsAlive( void );
	bool IsAlive_Impl( void ) { return false; }

	void TraceAttack_Impl( const CTakeDamageInfo &info, const Vector &dir, trace_t *ptr );

	void	ShutdownJet( void );
	void	BeginShutdownThink( void );

public:
	bool OnAttemptPhysGunPickup_Impl( CBasePlayer *pPhysGunUser, PhysGunPickup_t reason ) { return true; }
	void OnPhysGunPickup_Impl( CBasePlayer *pPhysGunUser, PhysGunPickup_t reason );
	void OnPhysGunDrop_Impl( CBasePlayer *pPhysGunUser, PhysGunDrop_t reason );
	CBasePlayer *HasPhysicsAttacker_Impl( float dt );
	bool ShouldPuntUseLaunchForces_Impl( PhysGunForce_t reason );
	AngularImpulse PhysGunLaunchAngularImpulse_Impl( void ) { return vec3_origin; }
	Vector PhysGunLaunchVelocity_Impl( const Vector &forward, float flMass ) { return vec3_origin; }

protected:
	void SetPhysicsAttacker( CBasePlayer *pEntity, float flTime );

public:
	Vector				m_thrustOrigin;
	CThrustController	m_thruster;
	IPhysicsMotionController *m_pController;
	CSteamJet			*m_pJet;
	bool				m_active;
	[[= ks::reflect::Key{ .name = "fuel" } ]] float				m_thrustTime;
	[[= ks::reflect::Key{ .name = "expdamage" } ]] float				m_damage;
	[[= ks::reflect::Key{ .name = "expradius" } ]] float				m_damageRadius;

	float				m_activateTime;
	[[= ks::reflect::As{ FIELD_SOUNDNAME } ]] [[= ks::reflect::Key{ .name = "gassound" } ]] string_t			m_gasSound;

	bool				m_bFired;		// True if this cannister was fire by a weapon

	[[= ks::reflect::Key{ .name = "OnActivate" } ]] COutputEvent		m_onActivate;
	[[= ks::reflect::Key{ .name = "OnAwakened" } ]] COutputEvent		m_OnAwakened;

	CHandle<CBasePlayer>	m_hPhysicsAttacker;
	float					m_flLastPhysicsInfluenceTime;
	EHANDLE					m_hLauncher;	// Entity that caused this cannister to launch

private:
	Vector CalcLocalThrust( const Vector &offset );
};







// Purpose: Pulling CCollisionEvent's definition out of physics.cpp so it can be abstracted upon (for the portal mod)

extern CCallQueue g_PostSimulationQueue;
