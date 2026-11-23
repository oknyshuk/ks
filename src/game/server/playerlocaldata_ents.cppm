// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2007 Valve Corporation

module;
#include "dt_send.h"
#include "edict.h"
#include "networkvar.h"
#include "reflect.h"
#include "reflect_datamap.h"
#include "reflect_sendtable.h"
#include "eiface.h"
#include "GameUI/IGameUI.h"
#include "declare_class.h"
#include "igameevents.h"
#include "responserules/response_types.h"
#include "studio.h"
#include "vphysics_interface.h"
#include "baseentity.h"
#include "util.h"
#include "server_class.h"
#include "worldsize.h"
#include "shareddefs.h"
#include "vscript/ivscript.h"
#include "datacache/iprecachesystem.h"
#include "datacache/iresourceaccesscontrol.h"
#include "filesystem.h"
#include "predictable_entity.h"
module ks.server:playerlocaldata_ents;

import std;
import ks.tier1.closed_set;
import std.compat;
import ks.core.vprof;
import ks.math.compressed_vector;
import ks.math.vector;
import ks.platform;
import ks.tier1.interfaces;
import ks.tier1.reflect_wirevar;
import ks.tier1.vector_ops;
import ks.game.shareddefs;
import ks.game.gamemovement;
import ks.game.mapentities_shared;
import ks.tier1.convar;
import ks.tier1.createinterface;
import ks.tier1.keyvalues;
import ks.tier1.registry;
import ks.tier1.strtools;
import ks.core.cmdline;
import ks.core.dbg;
import ks.core.basetypes;
import ks.core.random;
import ks.game.beam_flags;
import ks.math.mathlib;
import ks.core.scratcharena;
import ks.math.vmatrix;
import ks.math.ssemath;
import ks.tier1.iconvar;
import ks.math.vector2d;
import ks.core.threadtools;
import ks.game.postprocess_shared;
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

extern int g_iDevShotCameraCount;

// The entity classes of playerlocaldata.cpp (their members are defined there), visible to :entity_kinds.

class CPointBonusMapsAccessor : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CPointBonusMapsAccessor > m_kindStamp{ this };
public:
	~CPointBonusMapsAccessor();
private:
public:
	DECLARE_CLASS( CPointBonusMapsAccessor, CPointEntity );
	DECLARE_DATADESC();

	 void	Activate_Impl( void );

	[[= ks::reflect::Input{ .name = "Unlock", .type = FIELD_VOID } ]] void InputUnlock( inputdata_t& inputdata );
	[[= ks::reflect::Input{ .name = "Complete", .type = FIELD_VOID } ]] void InputComplete( inputdata_t& inputdata );
	[[= ks::reflect::Input{ .name = "Save", .type = FIELD_VOID } ]] void InputSave( inputdata_t& inputdata );

private:
	[[= ks::reflect::Key{ .name = "filename" } ]] string_t	m_String_tFileName;
	[[= ks::reflect::Key{ .name = "mapname" } ]] string_t	m_String_tMapName;
	void		*m_pGameUI;
};

class CPointDevShotCamera : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CPointDevShotCamera > m_kindStamp{ this };
public:
	~CPointDevShotCamera();
private:
	DECLARE_CLASS( CPointDevShotCamera, CBaseEntity );
public:
	DECLARE_DATADESC();

	void Spawn_Impl( void );
	void DevShotThink_Setup( void );
	void DevShotThink_TakeShot( void );
	void DevShotThink_PostShot( void );

	// Always transmit to clients so they know where to move the view to
	int UpdateTransmitState_Impl();

private:
	[[= ks::reflect::Key{ .name = "cameraname" } ]] string_t	m_iszCameraName;
	[[= ks::reflect::Key{ .name = "FOV" } ]] int			m_iFOV;
};

class CPointPlayerMoveConstraint : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CPointPlayerMoveConstraint > m_kindStamp{ this };
public:
	~CPointPlayerMoveConstraint();
private:
	DECLARE_CLASS( CPointPlayerMoveConstraint, CBaseEntity );
public:
	DECLARE_DATADESC();

	int		UpdateTransmitState_Impl( void );
	void	Activate_Impl( void );
	void	ConstraintThink( void );

	[[= ks::reflect::Input{ .name = "TurnOn", .type = FIELD_VOID } ]] void	InputTurnOn( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "TurnOff", .type = FIELD_VOID } ]] void	InputTurnOff( inputdata_t &inputdata );

private:
	[[= ks::reflect::Key{ .name = "radius" } ]] float				m_flRadius;	
	[[= ks::reflect::Key{ .name = "width" } ]] float				m_flConstraintWidth;
	[[= ks::reflect::Key{ .name = "speedfactor" } ]] float				m_flSpeedFactor;
	float				m_flRadiusSquared;	
	std::vector< EHANDLE >	m_hConstrainedPlayers;
	[[= ks::reflect::Key{ .name = "OnConstraintBroken" } ]] COutputEvent		m_OnConstraintBroken;
};

class CPointSpotlight : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CPointSpotlight > m_kindStamp{ this };
public:
	~CPointSpotlight();
private:
	DECLARE_CLASS( CPointSpotlight, CPointEntity );
public:
	DECLARE_DATADESC();

	CPointSpotlight();

	void	Precache_Impl(void);
	void	Spawn_Impl(void);
	void Activate_Impl();

	void OnEntityEvent_Impl( EntityEvent_t event, void *pEventData );

private:
	public: int 	UpdateTransmitState_Impl();
	private:
	void	SpotlightThink(void);
	void	SpotlightUpdate(void);
	Vector	SpotlightCurrentPos(void);
	void	SpotlightCreate(void);
	void	SpotlightDestroy(void);

	// ------------------------------
	//  Inputs
	// ------------------------------
	[[= ks::reflect::Input{ .name = "LightOn", .type = FIELD_VOID } ]] void InputLightOn( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "LightOff", .type = FIELD_VOID } ]] void InputLightOff( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetColor", .type = FIELD_COLOR32 } ]] void InputSetColor( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "ForceUpdate", .type = FIELD_VOID } ]] void InputForceUpdate( inputdata_t &inputdata );

	// Creates the efficient spotlight 
	void CreateEfficientSpotlight();

	// Computes render info for a spotlight
	void ComputeRenderInfo();

private:
	bool	m_bSpotlightOn;
	bool	m_bEfficientSpotlight;
	Vector	m_vSpotlightTargetPos;
	Vector	m_vSpotlightCurrentPos;
	Vector	m_vSpotlightDir;
	int		m_nHaloSprite;
	CHandle<CBeam>			m_hSpotlight;
	CHandle<CSpotlightEnd>	m_hSpotlightTarget;
	
	[[= ks::reflect::Key{ .name = "SpotlightLength" } ]] float	m_flSpotlightMaxLength;
	float	m_flSpotlightCurLength;
	[[= ks::reflect::Key{ .name = "SpotlightWidth" } ]] float	m_flSpotlightGoalWidth;
	[[= ks::reflect::Key{ .name = "HDRColorScale" } ]] float	m_flHDRColorScale;

public:
	[[= ks::reflect::Key{ .name = "OnLightOn" } ]] COutputEvent m_OnOn;     ///< output fires when turned on
	[[= ks::reflect::Key{ .name = "OnLightOff" } ]] COutputEvent m_OnOff;    ///< output fires when turned off
};

class CPointAngularVelocitySensor : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CPointAngularVelocitySensor > m_kindStamp{ this };
public:
	~CPointAngularVelocitySensor();
private:
	DECLARE_CLASS( CPointAngularVelocitySensor, CPointEntity );

public:

	CPointAngularVelocitySensor();
	void Activate_Impl(void);
	void Spawn_Impl(void);
	void Think_Impl(void);

private:

	float SampleAngularVelocity(CBaseEntity *pEntity);
	int CompareToThreshold(CBaseEntity *pEntity, float flThreshold, bool bFireVelocityOutput);
	void FireCompareOutput(int nCompareResult, CBaseEntity *pActivator);
	void DrawDebugLines( void );

	// Input handlers
	[[= ks::reflect::Input{ .name = "Test", .type = FIELD_VOID } ]] void InputTest( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "TestWithInterval", .type = FIELD_VOID } ]] void InputTestWithInterval( inputdata_t &inputdata );

	EHANDLE m_hTargetEntity;				// Entity whose angles are being monitored.
	[[= ks::reflect::Key{ .name = "threshold" } ]] float m_flThreshold;					// The threshold angular velocity that we are looking for.
	int m_nLastCompareResult;				// The comparison result from our last measurement, expressed as -1, 0, or 1
	int m_nLastFireResult;					// The last result for which we fire the output.
	
	float m_flFireTime;
	[[= ks::reflect::Key{ .name = "fireinterval" } ]] float m_flFireInterval;
	float m_flLastAngVelocity;
	
	QAngle m_lastOrientation;

	[[= ks::reflect::Key{ .name = "axis" } ]] Vector m_vecAxis;
	[[= ks::reflect::Key{ .name = "usehelper" } ]] bool m_bUseHelper;

	// Outputs
	[[= ks::reflect::Key{ .name = "AngularVelocity" } ]] COutputFloat m_AngularVelocity;

	// Compare the target's angular velocity to the threshold velocity and fire the appropriate output.
	// These outputs are filtered by m_flFireInterval to ignore excessive oscillations.
	[[= ks::reflect::Key{ .name = "OnLessThan" } ]] COutputEvent m_OnLessThan;
	[[= ks::reflect::Key{ .name = "OnLessThanOrEqualTo" } ]] COutputEvent m_OnLessThanOrEqualTo;		
	[[= ks::reflect::Key{ .name = "OnGreaterThan" } ]] COutputEvent m_OnGreaterThan;			
	[[= ks::reflect::Key{ .name = "OnGreaterThanOrEqualTo" } ]] COutputEvent m_OnGreaterThanOrEqualTo;
	[[= ks::reflect::Key{ .name = "OnEqualTo" } ]] COutputEvent m_OnEqualTo;

	DECLARE_DATADESC();
};

class CPointVelocitySensor : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CPointVelocitySensor > m_kindStamp{ this };
public:
	~CPointVelocitySensor();
private:
	DECLARE_CLASS( CPointVelocitySensor, CPointEntity );

public:

	void Spawn_Impl();
	void Activate_Impl( void );
	void Think_Impl( void );

private:

	void SampleVelocity( void );

	EHANDLE m_hTargetEntity;				// Entity whose angles are being monitored.
	[[= ks::reflect::Key{ .name = "axis" } ]] Vector	m_vecAxis;						// Axis along which to measure the speed.
	[[= ks::reflect::Key{ .name = "enabled" } ]] bool	m_bEnabled;						// Whether we're measuring or not

	// Outputs
	float m_fPrevVelocity; // stores velocity from last frame, so we only write the output if it has changed
	[[= ks::reflect::Key{ .name = "Velocity" } ]] COutputFloat m_Velocity;

	[[= ks::reflect::Input{ .name = "Enable", .type = FIELD_VOID } ]] void	InputEnable( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Disable", .type = FIELD_VOID } ]] void	InputDisable( inputdata_t &inputdata );

	DECLARE_DATADESC();
};

class CPointAngleSensor : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CPointAngleSensor > m_kindStamp{ this };
public:
	~CPointAngleSensor();
private:
	DECLARE_CLASS(CPointAngleSensor, CPointEntity);
public:

	using BaseClass::KeyValue_Impl;
	bool KeyValue_Impl(const char *szKeyName, const char *szValue);
	void Activate_Impl(void);
	void Spawn_Impl(void);
	void Think_Impl(void);

	int DrawDebugTextOverlays_Impl(void);

protected:

	void Enable();
	void Disable();

	// Input handlers
	[[= ks::reflect::Input{ .name = "Enable", .type = FIELD_VOID } ]] void InputEnable(inputdata_t &inputdata);
	[[= ks::reflect::Input{ .name = "Disable", .type = FIELD_VOID } ]] void InputDisable(inputdata_t &inputdata);
	[[= ks::reflect::Input{ .name = "Toggle", .type = FIELD_VOID } ]] void InputToggle(inputdata_t &inputdata);
	[[= ks::reflect::Input{ .name = "Test", .type = FIELD_VOID } ]] void InputTest(inputdata_t &inputdata);
	[[= ks::reflect::Input{ .name = "SetTargetEntity", .type = FIELD_STRING } ]] void InputSetTargetEntity(inputdata_t &inputdata);

	bool IsFacingWithinTolerance(CBaseEntity *pEntity, CBaseEntity *pTarget, float flTolerance, float *pflDot = nullptr);

	[[= ks::reflect::Key{ .name = "StartDisabled" } ]] bool m_bDisabled;				// When disabled, we do not think or fire outputs.
	[[= ks::reflect::Key{ .name = "lookatname" } ]] string_t m_nLookAtName;			// Name of the entity that the target must point at to fire the OnTrue output.

	EHANDLE m_hTargetEntity;		// Entity whose angles are being monitored.
	EHANDLE m_hLookAtEntity;		// Entity that the target must look at to fire the OnTrue output.

	[[= ks::reflect::Key{ .name = "duration" } ]] float m_flDuration;				// Time in seconds for which the entity must point at the target.
	float m_flDotTolerance;			// Degrees of error allowed to satisfy the condition, expressed as a dot product.
	float m_flFacingTime;			// The time at which the target entity pointed at the lookat entity.
	bool m_bFired;					// Latches the output so it only fires once per true.

	// Outputs
	[[= ks::reflect::Key{ .name = "OnFacingLookat" } ]] COutputEvent	m_OnFacingLookat;		// Fired when the target points at the lookat entity.
	[[= ks::reflect::Key{ .name = "OnNotFacingLookat" } ]] COutputEvent	m_OnNotFacingLookat;	// Fired in response to a Test input if the target is not looking at the lookat entity.
	[[= ks::reflect::Key{ .name = "TargetDir" } ]] COutputVector	m_TargetDir;
	[[= ks::reflect::Key{ .name = "FacingPercentage" } ]] COutputFloat	m_FacingPercentage;	// Normalize value representing how close the entity is to facing directly at the target

	DECLARE_DATADESC();
};

class CPointProximitySensor : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CPointProximitySensor > m_kindStamp{ this };
public:
	~CPointProximitySensor();
private:
	DECLARE_CLASS( CPointProximitySensor, CPointEntity );

public:

	void Activate_Impl( void );

protected:

	public: void Think_Impl( void );
	protected:
	void Enable( void );
	void Disable( void );

	// Input handlers
	[[= ks::reflect::Input{ .name = "Enable", .type = FIELD_VOID } ]] void InputEnable(inputdata_t &inputdata);
	[[= ks::reflect::Input{ .name = "Disable", .type = FIELD_VOID } ]] void InputDisable(inputdata_t &inputdata);
	[[= ks::reflect::Input{ .name = "Toggle", .type = FIELD_VOID } ]] void InputToggle(inputdata_t &inputdata);
	[[= ks::reflect::Input{ .name = "SetTargetEntity", .type = FIELD_STRING } ]] void InputSetTargetEntity(inputdata_t &inputdata);

private:

	[[= ks::reflect::Key{ .name = "StartDisabled" } ]] bool	m_bDisabled;			// When disabled, we do not think or fire outputs.
	EHANDLE m_hTargetEntity;		// Entity whose angles are being monitored.

	[[= ks::reflect::Key{ .name = "Distance" } ]] COutputFloat	m_Distance;

	DECLARE_DATADESC();
};

class CPointHurt : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CPointHurt > m_kindStamp{ this };
public:
	~CPointHurt();
private:
	DECLARE_CLASS( CPointHurt, CPointEntity );

public:
	void	Spawn_Impl( void );
	void	Precache_Impl( void );
	void	HurtThink( void );

	// Input handlers
	[[= ks::reflect::Input{ .name = "TurnOn", .type = FIELD_VOID } ]] void InputTurnOn(inputdata_t &inputdata);
	[[= ks::reflect::Input{ .name = "TurnOff", .type = FIELD_VOID } ]] void InputTurnOff(inputdata_t &inputdata);
	[[= ks::reflect::Input{ .name = "Toggle", .type = FIELD_VOID } ]] void InputToggle(inputdata_t &inputdata);
	[[= ks::reflect::Input{ .name = "Hurt", .type = FIELD_VOID } ]] void InputHurt(inputdata_t &inputdata);
	
	DECLARE_DATADESC();

	[[= ks::reflect::Key{ .name = "Damage" } ]] int			m_nDamage;
	[[= ks::reflect::Key{ .name = "DamageType" } ]] int			m_bitsDamageType;
	[[= ks::reflect::Key{ .name = "DamageRadius" } ]] float		m_flRadius;
	[[= ks::reflect::Key{ .name = "DamageDelay" } ]] float		m_flDelay;
	[[= ks::reflect::Key{ .name = "DamageTarget" } ]] string_t	m_strTarget;
	EHANDLE		m_pActivator;
};

class CPointTeleport : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CPointTeleport > m_kindStamp{ this };
public:
	~CPointTeleport();
private:
	DECLARE_CLASS( CPointTeleport, CBaseEntity );
public:
	void	Activate_Impl( void );

	[[= ks::reflect::Input{ .name = "Teleport", .type = FIELD_VOID } ]] void InputTeleport( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "TeleportEntity", .type = FIELD_STRING } ]] void InputTeleportEntity( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "TeleportToCurrentPos", .type = FIELD_VOID } ]] void InputTeleportToCurrentPos( inputdata_t &inputdata );

	int	ObjectCaps_Impl( void )
	{ 
		return (BaseClass::ObjectCaps_Impl() & ~FCAP_ACROSS_TRANSITION); 
	}

private:
	
	void	DoTeleport( inputdata_t &inputdata, const Vector &vecOrigin, const QAngle &angRotation, bool bOverrideTarget = false );
	bool	EntityMayTeleport( CBaseEntity *pTarget );

	Vector m_vSaveOrigin;
	QAngle m_vSaveAngles;

	DECLARE_DATADESC();
};

class CProp_Hallucination : public CBaseAnimating
{
	[[no_unique_address]] ks::kind_stamp< CProp_Hallucination > m_kindStamp{ this };
public:
	~CProp_Hallucination();
private:
	[[= ks::reflect::NetTable{ .name = "DT_Prop_Hallucination" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CProp_Hallucination, CBaseAnimating );
	DECLARE_SERVERCLASS();
	DECLARE_DATADESC();

	CProp_Hallucination( void );
	void Precache_Impl( void );
	void Spawn_Impl( void );
	int DrawDebugTextOverlays_Impl( void );
	[[= ks::reflect::Input{ .name = "Enable", .type = FIELD_VOID } ]] void InputEnable( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Disable", .type = FIELD_VOID } ]] void InputDisable( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetVisibleTime", .type = FIELD_FLOAT } ]] void InputSetVisibleTime( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetRechargeTime", .type = FIELD_FLOAT } ]] void InputSetRechargeTime( inputdata_t &inputdata );

	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bEnabled{ this };
	[[= ks::reflect::Key{ .name = "EnabledChance" } ]] float m_fStartEnabledChance; //0.0 - 100.0% chance that this hallucination will start enabled
	[[= ks::reflect::Net{ .bits = 32 } ]] [[= ks::reflect::Key{ .name = "VisibleTime" } ]] ks::net::var< float > m_fVisibleTime{ this }; //how long in seconds this hallucination can remain on screen from first sighting
	[[= ks::reflect::Net{ .bits = 32 } ]] [[= ks::reflect::Key{ .name = "RechargeTime" } ]] ks::net::var< float > m_fRechargeTime{ this }; //how long in seconds it takes the hallucination to recharge before becoming visible again. 0 to disable
};

class CDevShotSystem : public CAutoGameSystemPerFrame
{
public:
	~CDevShotSystem();
private:
public:

	CDevShotSystem( char const *name );

	void LevelInitPreEntity_Impl()
	{
		m_bIssuedNextMapCommand = false;
		g_iDevShotCameraCount = 0;
		m_bParsedMapFile = false;
	}

	void SafeRemoveIfDesired_Impl( void )
	{
		// If we're not making devshots, remove this system immediately
		if ( !CommandLine()->FindParm("-makedevshots") )
		{
			Remove( this );
			return;
		}
	}

	void FrameUpdatePostEntityThink_Impl( void )
	{
		// Wait until we're all spawned in
		if ( gpGlobals->curtime < 5 )
			return;

		if ( m_bIssuedNextMapCommand )
			return;

		if ( !m_bParsedMapFile )
		{
			m_bParsedMapFile = true;

			// See if we've got a camera file to import cameras from
			char szFullName[512];
			V_snprintf(szFullName,sizeof(szFullName), "maps/%s.txt", STRING( gpGlobals->mapname ));
			KeyValues *pkvMapCameras = new KeyValues( "MapCameras" );
			if ( pkvMapCameras->LoadFromFile( filesystem, szFullName, "MOD" ) )
			{
				Warning( "Devshots: Loading point_devshot_camera positions from %s. \n", szFullName );

				// Get each camera, and add it to our list
				KeyValues *pkvCamera = pkvMapCameras->GetFirstSubKey();
				while ( pkvCamera )
				{
					// Get camera name
					const char *pCameraName = pkvCamera->GetName();

					// Make a camera, and move it to the position specified
					CPointDevShotCamera	*pCamera = (CPointDevShotCamera*)CreateEntityByName( "point_devshot_camera" );
					contract_assert( pCamera );
					pCamera->KeyValue( "cameraname", pCameraName );
					pCamera->KeyValue( "origin", pkvCamera->GetString( "origin", "0 0 0" ) );
					pCamera->KeyValue( "angles", pkvCamera->GetString( "angles", "0 0 0" ) );
					pCamera->KeyValue( "FOV", pkvCamera->GetString( "FOV", "75" ) );
					DispatchSpawn( pCamera );
					pCamera->Activate();

					// Move to next camera
					pkvCamera = pkvCamera->GetNextKey();
				}
			}

			if ( !g_iDevShotCameraCount )
			{
				Warning( "Devshots: No point_devshot_camera in %s. Moving to next map.\n", STRING( gpGlobals->mapname ) );

				CBasePlayer *pPlayer = UTIL_GetLocalPlayerOrListenServerHost();
				if ( pPlayer )
				{
					engine->ClientCommand( pPlayer->edict(), "devshots_nextmap" );
					m_bIssuedNextMapCommand = true;
					return;
				}
			}
		}
	}

private:
	bool	m_bIssuedNextMapCommand;
	bool	m_bParsedMapFile;
};

class CPointTemplatePrecacher : public CAutoGameSystem
{
public:
	~CPointTemplatePrecacher();
private:
public:

	CPointTemplatePrecacher( char const *name );

	void AddToPrecache( CPointTemplate *ent )
	{
		m_Ents.push_back( ent );
	}

	void LevelInitPreEntity_Impl()
	{
		m_Ents.clear();
	}

	void Shutdown_Impl()
	{
		m_Ents.clear();
	}

	void Precache()
	{
		int c = std::ssize( m_Ents );
		for ( int i = 0 ; i < c; ++i )
		{
			CPointTemplate *ent = m_Ents[ i ].Get();
			if ( ent )
			{
				ent->PerformPrecache();
			}
		}

		m_Ents.clear();
	}
private:

	std::vector< CHandle< CPointTemplate > >	m_Ents;
};
