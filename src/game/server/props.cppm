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
#include "shareddefs.h"
#include "cmodel.h"
#include "edict.h"
#include "ihandleentity.h"
#include "ispatialpartition.h"
#include "vphysics/object_hash.h"
#include "iservernetworkable.h"
#include "SoundEmitterSystem/isoundemittersystembase.h"
#include "irecipientfilter.h"
#include "rope_shared.h"
#include "videocfg/videocfg.h"
module ks.server:props;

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
import ks.core.color;
import ks.core.dbg;
import ks.tier1.memstack;
import ks.core.random;
import ks.math.vector2d;
import ks.tier1.generichash;
import ks.tier1.vector_ops;
import ks.tier1.bitbuf;
import ks.tier1.icvar;
import ks.tier1.playerid;
import ks.tier1.registry;
import ks.math.pfns;
import ks.vstdlib.callqueue;
import :animating;
import :breakable;
import :core_types;
import :entity;
import :entity_core;
import :entity_handle;
import :entity_io;
import :flex;
import :physics;

using namespace ::ks::reflect;



// Spawnflags
inline constexpr auto SF_DYNAMICPROP_USEHITBOX_FOR_RENDERBOX = 64;

inline constexpr auto SF_DYNAMICPROP_NO_VPHYSICS = 128;

inline constexpr auto SF_DYNAMICPROP_DISABLE_COLLISION = 256;

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CPhysicsProp : public CBreakableProp, public INavAvoidanceObstacle
{
	[[no_unique_address]] ks::kind_stamp< CPhysicsProp > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_PhysicsProp" } ]]
	[[= ks::reflect::Exclude{ .table = "DT_BaseAnimating", .prop = "m_flPoseParameter" } ]]
	[[= ks::reflect::Exclude{ .table = "DT_BaseAnimating", .prop = "m_flPlaybackRate" } ]]
	[[= ks::reflect::Exclude{ .table = "DT_BaseAnimating", .prop = "m_nMuzzleFlashParity" } ]]
	[[= ks::reflect::Exclude{ .table = "DT_BaseAnimatingOverlay", .prop = "overlay_vars" } ]]
	[[= ks::reflect::Exclude{ .table = "DT_BaseFlex", .prop = "m_flexWeight" } ]]
	[[= ks::reflect::Exclude{ .table = "DT_BaseFlex", .prop = "m_blinktoggle" } ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CPhysicsProp, CBreakableProp );
	DECLARE_SERVERCLASS();

public:
	~CPhysicsProp();
	CPhysicsProp( void );

	void Spawn_Impl( void );
	void Precache_Impl();
	bool CreateVPhysics_Impl( void );
	bool OverridePropdata_Impl( void );

	void VPhysicsUpdate_Impl( IPhysicsObject *pPhysics );
	void VPhysicsCollision_Impl( int index, gamevcollisionevent_t *pEvent );

	[[= ks::reflect::Input{ .name = "Wake", .type = FIELD_VOID } ]] void InputWake( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Sleep", .type = FIELD_VOID } ]] void InputSleep( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "EnableMotion", .type = FIELD_VOID } ]] void InputEnableMotion( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "DisableMotion", .type = FIELD_VOID } ]] void InputDisableMotion( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "DisableFloating", .type = FIELD_VOID } ]] void InputDisableFloating( inputdata_t &inputdata );

	void EnableMotion( void );
	bool CanBePickedUpByPhyscannon( void );
	void OnPhysGunPickup_Impl( CBasePlayer *pPhysGunUser, PhysGunPickup_t reason );
	void OnPhysGunDrop_Impl( CBasePlayer *pPhysGunUser, PhysGunDrop_t reason );

	bool GetPropDataAngles( const char *pKeyName, QAngle &vecAngles );
	float GetCarryDistanceOffset( void );

	int ObjectCaps_Impl();
	void Use_Impl( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );
	bool ShouldDisableMotionOnFreeze( void );

	void GetMassCenter( Vector *pMassCenter );
	float GetMass() const;

	int ExploitableByPlayer() const { return m_iExploitableByPlayer; }

	void ClearFlagsThink( void );

	bool IsPotentiallyAbleToObstructNavAreas_Impl( void ) const;	// could we at some future time obstruct nav?
	float GetNavObstructionHeight_Impl( void ) const;			// height at which to obstruct nav areas
	bool CanObstructNavAreas_Impl( void ) const;					// can we obstruct nav right this instant?
	CBaseEntity *GetObstructingEntity_Impl( void ) { return this; }
	void OnNavMeshLoaded_Impl( void );
	void NavThink( void );

	int OnTakeDamage_Impl( const CTakeDamageInfo &info );
	int DrawDebugTextOverlays_Impl(void);
	bool IsGib();
	DECLARE_DATADESC();

	// Specific interactions
	void	HandleAnyCollisionInteractions( int index, gamevcollisionevent_t *pEvent );

private:
	// Compute impulse to apply to the enabled entity.
	void ComputeEnablingImpulse( int index, gamevcollisionevent_t *pEvent );

	[[= ks::reflect::Key{ .name = "OnMotionEnabled" } ]] COutputEvent m_MotionEnabled;
	[[= ks::reflect::Key{ .name = "OnAwakened" } ]] COutputEvent m_OnAwakened;
	[[= ks::reflect::Key{ .name = "OnPhysGunPickup" } ]] COutputEvent m_OnPhysGunPickup;
	[[= ks::reflect::Key{ .name = "OnPhysGunPunt" } ]] COutputEvent m_OnPhysGunPunt;
	[[= ks::reflect::Key{ .name = "OnPhysGunOnlyPickup" } ]] COutputEvent m_OnPhysGunOnlyPickup;
	[[= ks::reflect::Key{ .name = "OnPhysGunDrop" } ]] COutputEvent m_OnPhysGunDrop;
	[[= ks::reflect::Key{ .name = "OnPlayerUse" } ]] COutputEvent m_OnPlayerUse;
	[[= ks::reflect::Key{ .name = "OnPlayerPickup" } ]] COutputEvent m_OnPlayerPickup;
	[[= ks::reflect::Key{ .name = "OnOutOfWorld" } ]] COutputEvent m_OnOutOfWorld;

	[[= ks::reflect::Key{ .name = "massscale" } ]] float		m_massScale;
	[[= ks::reflect::Key{ .name = "inertiascale" } ]] float		m_inertiaScale;
	[[= ks::reflect::Key{ .name = "Damagetype" } ]] int			m_damageType;
	[[= ks::reflect::Key{ .name = "overridescript" } ]] string_t	m_iszOverrideScript;
	[[= ks::reflect::Key{ .name = "damagetoenablemotion" } ]] int			m_damageToEnableMotion;
	[[= ks::reflect::Key{ .name = "forcetoenablemotion" } ]] float		m_flForceToEnableMotion;

	bool		m_bThrownByPlayer;
	bool		m_bFirstCollisionAfterLaunch;
	[[= ks::reflect::Key{ .name = "ExploitableByPlayer" } ]] int			m_iExploitableByPlayer;
	bool		m_bHasBeenAwakened;
	float		m_fNextCheckDisableMotionContactsTime;

protected:
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bAwake{ this };

};

//--------------------------------------------------------------------------------------------------------
class CCSPropExplodingBarrel : public CPhysicsProp
{
	[[no_unique_address]] ks::kind_stamp< CCSPropExplodingBarrel > m_kindStamp{ this };
	DECLARE_CLASS( CCSPropExplodingBarrel, CPhysicsProp );

public:

	void Spawn_Impl( void );
	void Precache_Impl( void );
	void FadeOut( void );
	void StopParticle( void );
	int OnTakeDamage_Impl( const CTakeDamageInfo &info );
	void Event_Killed_Impl( const CTakeDamageInfo &info );
	int DrawDebugTextOverlays_Impl( void );
	bool IsBreakable( void ) { return true; }

	EHANDLE m_hBarrelTop;

private:
	bool m_bExploded;

};

// An interface so that objects parented to props can receive collision interaction events.
enum parentCollisionInteraction_t
{
	COLLISIONINTER_PARENT_FIRST_IMPACT = 1,
};

// Used by prop_physics_create and the server benchmark.
// pModelName should not include the "models/" prefix.
CPhysicsProp* CreatePhysicsProp( const char *pModelName, const Vector &vTraceStart, const Vector &vTraceEnd, const IHandleEntity *pTraceIgnore, bool bRequireVCollide, const char *pClassName="physics_prop" );

float GetBreakableDamage( const CTakeDamageInfo &inputInfo, IBreakableWithPropData *pProp = nullptr );

int PropBreakablePrecacheAll( string_t modelName );

extern ConVar func_breakdmg_bullet;

extern ConVar func_breakdmg_club;

extern ConVar func_breakdmg_explosive;










// Purpose: A base class for model-based doors. The exact movement required to
//			open or close the door is not dictated by this class, only that
//			the door has open, closed, opening, and closing states.
//			Doors must satisfy these requirements:
//			- Derived classes must support being opened by NPCs.
//			- Never autoclose in the face of a player.
//			- Never close into an NPC.

extern ConVar g_debug_doors;

struct opendata_t
{
	Vector vecStandPos;		// Where the NPC should stand.
	Vector vecFaceDir;		// What direction the NPC should face.
	Activity eActivity;		// What activity the NPC should play.
};

//===============================================
// Rotating prop door
//===============================================
// Check directions for door movement
enum doorCheck_e
{
	DOOR_CHECK_FORWARD,		// Door's forward opening direction
	DOOR_CHECK_BACKWARD,	// Door's backward opening direction
	DOOR_CHECK_FULL,		// Door's complete movement volume
};

enum PropDoorRotatingSpawnPos_t
{
	DOOR_SPAWN_CLOSED = 0,
	DOOR_SPAWN_OPEN_FORWARD,
	DOOR_SPAWN_OPEN_BACK,
	DOOR_SPAWN_AJAR,
};

enum PropDoorRotatingOpenDirection_e
{
	DOOR_ROTATING_OPEN_BOTH_WAYS = 0,
	DOOR_ROTATING_OPEN_FORWARD,
	DOOR_ROTATING_OPEN_BACKWARD,
};

class CPropDoorRotating : public CBasePropDoor
{
	[[no_unique_address]] ks::kind_stamp< CPropDoorRotating > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_PropDoorRotating" } ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CPropDoorRotating, CBasePropDoor );

	public:

	~CPropDoorRotating();

	int		DrawDebugTextOverlays_Impl( void );

	void	Spawn_Impl( void );
	void	MoveDone_Impl( void );
	void	BeginOpening_Impl( CBaseEntity *pOpenAwayFrom );
	void	BeginClosing_Impl( void );
	void	OnRestore_Impl( void );

	void	DoorTeleportToSpawnPosition_Impl();


	void	DoorClose( void );
	bool	DoorCanClose_Impl( bool bAutoClose );
	void	DoorOpen( CBaseEntity *pOpenAwayFrom );

	void	OnDoorOpened_Impl();
	void	OnDoorClosed_Impl();

	void	DoorResume_Impl( void );
	void	DoorStop_Impl( void );

	float	GetOpenInterval_Impl();

	bool	OverridePropdata_Impl() { return true; }

	[[= ks::reflect::Input{ .name = "SetSpeed", .type = FIELD_FLOAT } ]] void	InputSetSpeed( inputdata_t &inputdata );

	void ComputeDoorExtent_Impl( Extent *extent, unsigned int extentType );	// extent contains the volume encompassing open + closed states

	int UpdateTransmitState_Impl() { return SetTransmitState( FL_EDICT_ALWAYS ); }

	DECLARE_DATADESC();
	DECLARE_SERVERCLASS();

	private:

	bool	IsHingeOnLeft();

	void	AngularMove( const QAngle &vecDestAngle, float flSpeed );
	void	CalculateDoorVolume( QAngle closedAngles, QAngle openAngles, Vector *destMins, Vector *destMaxs );

	bool	CheckDoorClear( doorCheck_e state );

	doorCheck_e	GetOpenState( void );

	[[= ks::reflect::Input{ .name = "SetRotationDistance", .type = FIELD_FLOAT } ]] void	InputSetRotationDistance( inputdata_t &inputdata );			// Set the degree difference between open and closed
	[[= ks::reflect::Input{ .name = "MoveToRotationDistance", .type = FIELD_FLOAT } ]] void	InputMoveToRotationDistance( inputdata_t &inputdata );			// Set the degree difference between open and closed and move to open

	void	CalcOpenAngles( void );		// Subroutine to setup the m_angRotation QAngles based on the m_flDistance variable

	[[= ks::reflect::Key{ .name = "axis" } ]] Vector	m_vecAxis;					// The axis of rotation.
	[[= ks::reflect::Key{ .name = "distance" } ]] float	m_flDistance;				// How many degrees we rotate between open and closed.

	[[= ks::reflect::Key{ .name = "spawnpos" } ]] PropDoorRotatingSpawnPos_t m_eSpawnPosition;
	[[= ks::reflect::Key{ .name = "opendir" } ]] PropDoorRotatingOpenDirection_e m_eOpenDirection;

	[[= ks::reflect::Key{ .name = "ajarangles" } ]] QAngle	m_angRotationAjar;			// Angles to spawn at if we are set to spawn ajar.
	QAngle	m_angRotationClosed;		// Our angles when we are fully closed.
	QAngle	m_angRotationOpenForward;	// Our angles when we are fully open towards our forward vector.
	QAngle	m_angRotationOpenBack;		// Our angles when we are fully open away from our forward vector.

	QAngle	m_angGoal;

	Vector	m_vecForwardBoundsMin;
	Vector	m_vecForwardBoundsMax;
	Vector	m_vecBackBoundsMin;
	Vector	m_vecBackBoundsMax;

	[[= ks::reflect::Key{ .name = "OnRotationDone" } ]] COutputEvent m_OnRotationDone;		// Triggered when we finish rotating.

	CHandle<CEntityBlocker>	m_hDoorBlocker;
};

//--------------------------------------------------------------------------------------------------------
class CPropDoorRotatingBreakable : public CPropDoorRotating
{
	[[no_unique_address]] ks::kind_stamp< CPropDoorRotatingBreakable > m_kindStamp{ this };
	DECLARE_CLASS( CPropDoorRotatingBreakable, CPropDoorRotating );

	public:

	DECLARE_DATADESC();

	void Spawn_Impl( void );
	void Precache_Impl( void );
	void UpdateOnRemove_Impl( void );
	void PrecacheBreakables( void );
	int OnTakeDamage_Impl( const CTakeDamageInfo &info );
	void Event_Killed_Impl( const CTakeDamageInfo &info );
	void InputSetRotationDistance( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetUnbreakable", .type = FIELD_VOID } ]] void InputSetUnbreakable( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetBreakable", .type = FIELD_VOID } ]] void InputSetBreakable( inputdata_t &inputdata );
	bool IsAbleToCloseAreaPortals_Impl( void ) const;
	int DrawDebugTextOverlays_Impl( void );
	bool IsBreakable( void ) { return m_bBreakable; }

	void Lock_Impl();
	void Unlock_Impl();

	void OnDoorOpened_Impl( void )
	{
		UnblockNav();
		BaseClass::OnDoorOpened_Impl();
	}

	void OnDoorClosed_Impl( void )
	{
		BaseClass::OnDoorClosed_Impl();
	}

	bool operator()( CNavArea *area );	// functor that blocks areas in our extent

	static bool CalculateBlocked( bool *pResultByTeam, const Vector &vecMins, const Vector &vecMaxs );

	private:

	void UpdateBlocked( bool bBlocked );
	void BlockNav( void );
	void UnblockNav( void );

	// 	void BlockNavArea( bool blocked )
	// 	{
	// 		/**
	// 		 * MSB: I'm commenting this out, because we can't use BLOCKED for this,
	// 		 * since *nothing* can path thru a blocked area - SurvivorBots, population
	// 		 * algorithms, etc.
	// 		 * However, something like "closed door" might be useful to flag here
	// 		 * in the future.
	// 		 *
	// 		 
	// 		if ( blocked )
	// 		{
	// 			CNavArea *area = TheNavMesh->GetNavArea( WorldSpaceCenter() );
	// 			if ( area )
	// 			{
	// 				area->Block();
	// 				m_blockedNavAreaID = area->GetID();
	// 			}
	// 		}
	// 		else
	// 		{
	// 			if ( m_blockedNavAreaID > 0 )
	// 			{
	// 				CNavArea *area = TheNavMesh->GetNavAreaByID( m_blockedNavAreaID );
	// 				if ( area )
	// 				{
	// 					area->UpdateBlocked( true ); // give it a chance to stay blocked by something else
	// 				}
	// 			}
	// 		}
	// 		*/
	// 	}

	int m_blockedNavAreaID;

	bool m_bBreakable;
	bool m_isAbleToCloseAreaPortals;
	int m_currentDamageState;
	int m_blockedTeamNumber;
	bool m_isBlockingNav[MAX_NAV_TEAMS];
	std::vector< string_t > m_damageStates;
};




enum
{
	DEATH_FRAME_HEAD = 1,
	DEATH_FRAME_STOMACH,
	DEATH_FRAME_LEFTARM,
	DEATH_FRAME_RIGHTARM,
	DEATH_FRAME_LEFTLEG,
	DEATH_FRAME_RIGHTLEG,
	MAX_DEATHPOSE_FRAMES  = DEATH_FRAME_RIGHTLEG
};

/// Calculates death pose activity and frame
void SelectDeathPoseActivityAndFrame( CBaseAnimating *entity, const CTakeDamageInfo &info, int hitgroup, Activity& activity, int& frame );


//=============================================================================
// NDebugOverlay
//=============================================================================
namespace NDebugOverlay
{
	void	Box(const Vector &origin, const Vector &mins, const Vector &maxs, int r, int g, int b, int a, float flDuration);
	void	BoxDirection(const Vector &origin, const Vector &mins, const Vector &maxs, const Vector &forward, int r, int g, int b, int a, float flDuration);
	void	BoxAngles(const Vector &origin, const Vector &mins, const Vector &maxs, const QAngle &angles, int r, int g, int b, int a, float flDuration);
	void	SweptBox(const Vector& start, const Vector& end, const Vector& mins, const Vector& maxs, const QAngle & angles, int r, int g, int b, int a, float flDuration);
	void	EntityBounds( const CBaseEntity *pEntity, int r, int g, int b, int a, float flDuration );
	void	Line( const Vector &origin, const Vector &target, int r, int g, int b, bool noDepthTest, float flDuration );
	void	Triangle( const Vector &p1, const Vector &p2, const Vector &p3, int r, int g, int b, int a, bool noDepthTest, float duration );
	void	EntityText( int entityID, int text_offset, const char *text, float flDuration, int r = 255, int g = 255, int b = 255, int a = 255);
	void	EntityTextAtPosition( const Vector &origin, int text_offset, const char *text, float flDuration, int r = 255, int g = 255, int b = 255, int a = 255);
	void	Grid( const Vector &vPosition );
	void	Text( const Vector &origin, const char *text, bool bViewCheck, float flDuration );
	void	ScreenText( float fXpos, float fYpos, const char *text, int r, int g, int b, int a, float flDuration);
	void	Cross3D(const Vector &position, const Vector &mins, const Vector &maxs, int r, int g, int b, bool noDepthTest, float flDuration );
	void	Cross3D(const Vector &position, float size, int r, int g, int b, bool noDepthTest, float flDuration );
	void	Cross3DOriented( const Vector &position, const QAngle &angles, float size, int r, int g, int b, bool noDepthTest, float flDuration );
	void	Cross3DOriented( const matrix3x4_t &m, float size, int c, bool noDepthTest, float flDuration );
	void	DrawOverlayLines(void);
	void	DrawTickMarkedLine(const Vector &startPos, const Vector &endPos, float tickDist, int tickTextDist, int r, int g, int b, bool noDepthTest, float flDuration );
	void	DrawGroundCrossHairOverlay();
	void	HorzArrow( const Vector &startPos, const Vector &endPos, float width, int r, int g, int b, int a, bool noDepthTest, float flDuration);
	void	YawArrow( const Vector &startPos, float yaw, float length, float width, int r, int g, int b, int a, bool noDepthTest, float flDuration);
	void	VertArrow( const Vector &startPos, const Vector &endPos, float width, int r, int g, int b, int a, bool noDepthTest, float flDuration);
	void	Axis( const Vector &position, const QAngle &angles, float size, bool noDepthTest, float flDuration );
	void	Sphere( const Vector &center, float radius, int r, int g, int b, bool noDepthTest, float flDuration );
	void	Circle( const Vector &position, float radius, int r, int g, int b, int a, bool bNoDepthTest, float flDuration );
	void	Circle( const Vector &position, const QAngle &angles, float radius, int r, int g, int b, int a, bool bNoDepthTest, float flDuration );
	void	Circle( const Vector &position, const Vector &xAxis, const Vector &yAxis, float radius, int r, int g, int b, int a, bool bNoDepthTest, float flDuration );
	void	Sphere( const Vector &position, const QAngle &angles, float radius, int r, int g, int b, int a, bool bNoDepthTest, float flDuration );
	void	Cone( const Vector &position, const Vector &axis, float angleRadians, float length, int r, int g, int b, int a, bool bNoDepthTest, float flDuration );
	void	Cross( const Vector &position, float radius, int r, int g, int b, bool bNoDepthTest, float flDuration );
	void	Capsule(const Vector &vStart, const Vector &vEnd, const float &flRadius, int r, int g, int b, int a, float flDuration);
	void	PurgeTextOverlays();
};

// NOTE: If you add a tex type, be sure to modify the s_pImpactEffect
// array in fx_impact.cpp to get an effect when that surface is shot.
inline constexpr auto CHAR_TEX_ANTLION = 'A';

inline constexpr auto CHAR_TEX_BLOODYFLESH = 'B';

inline constexpr auto CHAR_TEX_CONCRETE = 'C';

inline constexpr auto CHAR_TEX_DIRT = 'D';

inline constexpr auto CHAR_TEX_EGGSHELL = 'E'; ///< the egg sacs in the tunnels in ep2.

inline constexpr auto CHAR_TEX_FLESH = 'F';

inline constexpr auto CHAR_TEX_GRATE = 'G';

inline constexpr auto CHAR_TEX_ALIENFLESH = 'H';

inline constexpr auto CHAR_TEX_CLIP = 'I';

inline constexpr auto CHAR_TEX_GRASS = 'J'; // L4D addition

inline constexpr auto CHAR_TEX_SNOW = 'K';

inline constexpr auto CHAR_TEX_PLASTIC = 'L';

inline constexpr auto CHAR_TEX_METAL = 'M';

inline constexpr auto CHAR_TEX_SAND = 'N';

inline constexpr auto CHAR_TEX_FOLIAGE = 'O';

inline constexpr auto CHAR_TEX_COMPUTER = 'P';

inline constexpr auto CHAR_TEX_ASPHALT = 'Q'; // L4D addition

inline constexpr auto CHAR_TEX_BRICK = 'R'; // L4D addition

inline constexpr auto CHAR_TEX_SLOSH = 'S';

inline constexpr auto CHAR_TEX_TILE = 'T';

inline constexpr auto CHAR_TEX_CARDBOARD = 'U'; // L4D addition

inline constexpr auto CHAR_TEX_VENT = 'V';

inline constexpr auto CHAR_TEX_WOOD = 'W';

//#define CHAR_TEX_UNUSED		'X' ///< do not use - "fake" materials use this (ladders, wading, clips, etc)
inline constexpr auto CHAR_TEX_GLASS = 'Y';

inline constexpr auto CHAR_TEX_WARPSHIELD = 'Z'; ///< wierd-looking jello effect for advisor shield.

inline constexpr auto FIRST_CHAR_TEX = CHAR_TEX_ANTLION;

inline constexpr auto LAST_CHAR_TEX = CHAR_TEX_WARPSHIELD;

inline constexpr auto CHAR_TEX_CLAY = 1; // L4D addition

inline constexpr auto CHAR_TEX_PLASTER = 2; // L4D addition

inline constexpr auto CHAR_TEX_ROCK = 3; // L4D addition

inline constexpr auto CHAR_TEX_RUBBER = 4; // L4D addition

inline constexpr auto CHAR_TEX_SHEETROCK = 5; // L4D addition

inline constexpr auto CHAR_TEX_CLOTH = 6; // L4D addition

inline constexpr auto CHAR_TEX_CARPET = 7; // L4D addition

inline constexpr auto CHAR_TEX_PAPER = 8; // L4D addition

inline constexpr auto CHAR_TEX_UPHOLSTERY = 9; // L4D addition

inline constexpr auto CHAR_TEX_PUDDLE = 10; // L4D addition

inline constexpr auto CHAR_TEX_MUD = 11; // L4D addition

inline constexpr auto CHAR_TEX_SANDBARREL = 12; // CSGO addition (no penetration) - sand filled barrel

inline constexpr auto FIRST_L4D_CHAR_TEX = CHAR_TEX_CLAY;

inline constexpr auto LAST_L4D_CHAR_TEX = CHAR_TEX_SANDBARREL;

struct outer_collision_obb_t
{
	bool	bDirty;
	Vector	vecPos;
	Vector	vecMins;
	Vector	vecMaxs;
	QAngle	angAngles;

	std::vector< short >	iSpheres;
};

//-----------------------------------------------------------------------------
// Purpose: entity class for simple ragdoll physics
//-----------------------------------------------------------------------------

// UNDONE: Move this to a private header
class CStatueProp : public CPhysicsProp
{
	[[no_unique_address]] ks::kind_stamp< CStatueProp > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	~CStatueProp();
private:
	[[= ks::reflect::NetTable{ .name = "DT_StatueProp" } ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CStatueProp, CPhysicsProp );
	DECLARE_SERVERCLASS();

public:
	CStatueProp( void );

	void	Spawn_Impl( void );
	void	Precache_Impl();

	bool	CreateVPhysics_Impl();
	void	VPhysicsUpdate_Impl( IPhysicsObject *pPhysics );

	//virtual float	GetAutoAimRadius() { return 24.0f; }

	void	ComputeWorldSpaceSurroundingBox_Impl( Vector *pMins, Vector *pMaxs );
	bool	TestCollision_Impl( const Ray_t &ray, unsigned int fContentsMask, trace_t& tr );
	int		OnTakeDamage_Impl( const CTakeDamageInfo &info );
	void	Event_Killed_Impl( const CTakeDamageInfo &info );

	void	Freeze_Impl( float flFreezeAmount = -1.0f, CBaseEntity *pFreezer = nullptr, Ray_t *pFreezeRay = nullptr );

	void	CollisionPartnerThink( void );

private:

	bool	CreateVPhysicsFromHitBoxes( CBaseAnimating *pInitBaseAnimating );
	bool	CreateVPhysicsFromOBBs( CBaseAnimating *pInitBaseAnimating );

public:

	[[= ks::reflect::Net{} ]] ks::net::handle< CBaseAnimating > m_hInitBaseAnimating{ this };

	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bShatter{ this };
	[[= ks::reflect::Net{ .bits = 3 } ]] ks::net::var< int > m_nShatterFlags{ this };
	[[= ks::reflect::Net{ .bits = 32, .flags = SPROP_NOSCALE, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_vShatterPosition{ this };
	[[= ks::reflect::Net{ .bits = 32, .flags = SPROP_NOSCALE, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_vShatterForce{ this };

	const std::vector< outer_collision_obb_t >	*m_pInitOBBs;
};

CBaseEntity *CreateServerStatue( CBaseAnimating *pAnimating, int collisionGroup );

CBaseEntity *CreateServerStatueFromOBBs( const std::vector< outer_collision_obb_t > &vecSphereOrigins, CBaseAnimating *pChildEntity );





extern IPhysicsObject		*g_PhysWorldObject;

extern IPhysics				*physics;

extern IPhysicsCollision	*physcollision;

extern IPhysicsEnvironment	*physenv;


extern IPhysicsObjectPairHash *g_EntityCollisionHash;

extern const objectparams_t g_PhysDefaultObjectParams;

// Compute enough energy of a reference mass travelling at speed
// makes numbers more intuitive
template <typename T1, typename T2> [[gnu::always_inline]] inline constexpr auto MASS_SPEED2ENERGY( T1 mass, T2 speed ) { return ((speed)*(speed)*(mass)); }

// energy of a 10kg mass moving at speed
template <typename T1> [[gnu::always_inline]] inline auto MASS10_SPEED2ENERGY( T1 speed ) { return MASS_SPEED2ENERGY(10,speed); }

template <typename T1, typename T2> [[gnu::always_inline]] inline auto MASS_ENERGY2SPEED( T1 mass, T2 energy ) { return (FastSqrt((energy)/mass)); }

inline constexpr auto ENERGY_VOLUME_SCALE = (1.0f / 15500.0f);

inline constexpr auto FLUID_TIME_MAX = 2.0f; // keep track of last time hitting fluid for up to 2 seconds
