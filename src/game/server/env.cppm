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
module ks.server:env;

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
import ks.math.ssemath;
import :core_types;
import :entity_core;
import :entity_handle;

using namespace ::ks::reflect;


//=============================================================================
//
// ColorCorrection Controller System. Just a place to store a master controller
//
class CColorCorrectionSystem : public CAutoGameSystem, public CGameEventListener
{
public:

	// Creation/Init.
	CColorCorrectionSystem( char const *name );

	~CColorCorrectionSystem()
	{
		m_hMasterController = nullptr;
	}

	void LevelInitPreEntity_Impl();
	void LevelInitPostEntity_Impl();
	void FireGameEvent( IGameEvent *pEvent );
	CColorCorrection *GetMasterColorCorrection( void )			{ return m_hMasterController; }

private:

	void InitMasterController( void );
	CHandle< CColorCorrection > m_hMasterController;
};

CColorCorrectionSystem *ColorCorrectionSystem( void );

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CLight : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CLight > m_kindStamp{ this };
public:
	DECLARE_CLASS( CLight, CPointEntity );

	using BaseClass::KeyValue_Impl;
	bool	KeyValue_Impl( const char *szKeyName, const char *szValue );
	void	Spawn_Impl( void );
	void	FadeThink( void );
	void	Use_Impl( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );
	
	void	TurnOn( void );
	void	TurnOff( void );
	void	Toggle( void );

	// Input handlers
	[[= ks::reflect::Input{ .name = "SetPattern", .type = FIELD_STRING } ]] void	InputSetPattern( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "FadeToPattern", .type = FIELD_STRING } ]] void	InputFadeToPattern( inputdata_t &inputdata );

	[[= ks::reflect::Input{ .name = "Toggle", .type = FIELD_VOID } ]] void	InputToggle( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "TurnOn", .type = FIELD_VOID } ]] void	InputTurnOn( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "TurnOff", .type = FIELD_VOID } ]] void	InputTurnOff( inputdata_t &inputdata );

	DECLARE_DATADESC();

private:
	[[= ks::reflect::Key{ .name = "style" } ]] int		m_iStyle;
	[[= ks::reflect::Key{ .name = "defaultstyle" } ]] int		m_iDefaultStyle;
	[[= ks::reflect::Key{ .name = "pattern" } ]] string_t m_iszPattern;
	char	m_iCurrentFade;
	char	m_iTargetFade;
};

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CPointCamera : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CPointCamera > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_PointCamera" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CPointCamera, CBaseEntity );
	DECLARE_SERVERCLASS();
	DECLARE_DATADESC();
	CPointCamera();
	~CPointCamera();

	void Spawn_Impl( void );

	// Tell the client that this camera needs to be rendered
	void SetActive( bool bActive );
	bool IsActive( void ) { return m_bActive; }
	int  UpdateTransmitState_Impl(void);

	void ChangeFOVThink( void );
	float GetFOV() { return m_FOV; }

	[[= ks::reflect::Input{ .name = "ChangeFOV", .type = FIELD_STRING } ]] void InputChangeFOV( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetOnAndTurnOthersOff", .type = FIELD_VOID } ]] void InputSetOnAndTurnOthersOff( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetOn", .type = FIELD_VOID } ]] void InputSetOn( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetOff", .type = FIELD_VOID } ]] void InputSetOff( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Activate", .type = FIELD_VOID } ]] void InputForceActive( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Deactivate", .type = FIELD_VOID } ]] void InputForceInactive( inputdata_t &inputdata );

private:
	float m_TargetFOV;
	float m_DegreesPerSecond;

	[[= ks::reflect::Net{ .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Key{ .name = "FOV" } ]] ks::net::var< float > m_FOV{ this };
	[[= ks::reflect::Net{ .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Key{ .name = "resolution" } ]] ks::net::var< float > m_Resolution{ this };
	[[= ks::reflect::Net{} ]] [[= ks::reflect::Key{ .name = "fogEnable" } ]] ks::net::var< bool > m_bFogEnable{ this };
	[[= ks::reflect::Net{ .bits = 32, .flags = SPROP_UNSIGNED } ]]
	                             [[= ks::reflect::Proxy<SendProxy_Color32ToInt32, ks::reflect::WireSide::Send>{} ]] [[= ks::reflect::Key{ .name = "fogColor" } ]] ks::net::color<> m_FogColor{ this };
	[[= ks::reflect::Net{ .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Key{ .name = "fogStart" } ]] ks::net::var< float > m_flFogStart{ this };
	[[= ks::reflect::Net{ .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Key{ .name = "fogEnd" } ]] ks::net::var< float > m_flFogEnd{ this };
	[[= ks::reflect::Net{ .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Key{ .name = "fogMaxDensity" } ]] ks::net::var< float > m_flFogMaxDensity{ this };
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bActive{ this };
	[[= ks::reflect::Net{} ]] [[= ks::reflect::Key{ .name = "UseScreenAspectRatio" } ]] ks::net::var< bool > m_bUseScreenAspectRatio{ this };

	// Allows the mapmaker to control whether a camera is active or not
	bool	m_bIsOn;

public:
	CPointCamera	*m_pNext;
};

CPointCamera *GetPointCameraList();







// fish.h
// Simple fish behavior
// Author: Michael S. Booth, April 2005

void SendProxy_FishAngle( const SendProp *pProp, const void *pStruct,
    const void *pData, DVariant *pOut, int iElement, int objectID );

//=============================================================================
//
// Fog Controller System.
//
class CFogSystem : public CAutoGameSystem, public CGameEventListener
{
public:

	// Creation/Init.
	CFogSystem( char const *name );

	~CFogSystem()
	{
		m_hMasterController = nullptr;
	}

	void LevelInitPreEntity_Impl();
	void LevelInitPostEntity_Impl();
	void FireGameEvent( IGameEvent *pEvent );
	CFogController *GetMasterFogController( void )			{ return m_hMasterController; }
	void SetMasterController( CFogController *pFogController );

private:

	void InitMasterController( void );
	CHandle< CFogController > m_hMasterController;
};

CFogSystem *FogSystem( void );

//=============================================================================
//
// Postprocess Controller System.
//
class CPostProcessSystem : public CAutoGameSystem, public CGameEventListener
{
public:

	// Creation/Init.
	CPostProcessSystem( char const *name );

	~CPostProcessSystem()
	{
		m_hMasterController = nullptr;
	}

	void LevelInitPreEntity_Impl();
	void LevelInitPostEntity_Impl();
	void FireGameEvent( IGameEvent *pEvent );
	CPostProcessController *GetMasterPostProcessController( void )			{ return m_hMasterController; }

private:

	void InitMasterController( void );
	CHandle< CPostProcessController > m_hMasterController;
};

CPostProcessSystem *PostProcessSystem( void );




//-----------------------------------------------------------------------------
// Implementation of the class that controls detail prop fade distances
//-----------------------------------------------------------------------------
class CEnvDetailController : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CEnvDetailController > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_DetailController", .base = false } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CEnvDetailController, CBaseEntity );
	DECLARE_NETWORKCLASS();

	CEnvDetailController();
	~CEnvDetailController();

using BaseClass::KeyValue_Impl;
	 bool KeyValue_Impl( const char *szKeyName, const char *szValue );

	[[= ks::reflect::Net{ .bits = 32 } ]] ks::net::var< float > m_flFadeStartDist{ this };
	[[= ks::reflect::Net{ .bits = 32 } ]] ks::net::var< float > m_flFadeEndDist{ this };

	// ALWAYS transmit to all clients.
	 int UpdateTransmitState_Impl( void );
};

CEnvDetailController * GetDetailController();





//-----------------------------------------------------------------------------
// Implementation of the class that computes windspeed
//-----------------------------------------------------------------------------
class CEnvWindShared : public CEmbeddedNetworkVar
{
	[[= ks::reflect::NetTable{ .name = "DT_EnvWindShared", .base = false } ]]
	[[= ks::reflect::From<"m_iMinWind", ks::reflect::Net{ .bits = 10, .flags = SPROP_UNSIGNED }>{} ]]
	[[= ks::reflect::From<"m_iMaxWind", ks::reflect::Net{ .bits = 10, .flags = SPROP_UNSIGNED }>{} ]]
	[[= ks::reflect::From<"m_iMinGust", ks::reflect::Net{ .bits = 10, .flags = SPROP_UNSIGNED }>{} ]]
	[[= ks::reflect::From<"m_iMaxGust", ks::reflect::Net{ .bits = 10, .flags = SPROP_UNSIGNED }>{} ]]
	[[= ks::reflect::From<"m_flMinGustDelay", ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE }>{} ]]
	[[= ks::reflect::From<"m_flMaxGustDelay", ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE }>{} ]]
	[[= ks::reflect::From<"m_iGustDirChange", ks::reflect::Net{ .bits = 9, .flags = SPROP_UNSIGNED }>{} ]]
	[[= ks::reflect::From<"m_iWindSeed", ks::reflect::Net{ .bits = 32, .flags = SPROP_UNSIGNED }>{} ]]
	[[= ks::reflect::From<"m_iInitialWindDir", ks::reflect::Net{ .bits = 9, .flags = SPROP_UNSIGNED }>{} ]]
	[[= ks::reflect::From<"m_flInitialWindSpeed", ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE }>{} ]]
	[[= ks::reflect::From<"m_flStartTime", ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE }>{} ]]
	[[= ks::reflect::From<"m_flGustDuration", ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE }>{} ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS_NOBASE( CEnvWindShared );
	
	CEnvWindShared();
	~CEnvWindShared();

	CEnvWindShared( const CEnvWindShared & ) = delete;
	CEnvWindShared& operator= ( const CEnvWindShared& ) = delete;

	void Init( int iEntIndex, int iRandomSeed, float flTime, int iWindDir, float flInitialWindSpeed );

	void SetLocation( const Vector &location );

	// Method to update the wind speed
	// Time passed in here is global time, not delta time
	// The function returns the time at which it must be called again
	float WindThink( float flTime );

	// FIXME: These really should be private
	ks::net::var< float > m_flStartTime{ this };

	ks::net::var< int > m_iWindSeed{ this };		// random number seed...

	ks::net::var< int > m_iMinWind{ this };			// the slowest the wind can normally blow
	ks::net::var< int > m_iMaxWind{ this };			// the fastest the wind can normally blow
	ks::net::var< int > m_windRadius{ this };		// the radius this entity affects with its windiness, so a map can have multiple
	ks::net::var< int > m_iMinGust{ this };			// the slowest that a gust can be
	ks::net::var< int > m_iMaxGust{ this };			// the fastest that a gust can be

	ks::net::var< float > m_flMinGustDelay{ this };	// min time between gusts
	ks::net::var< float > m_flMaxGustDelay{ this };	// max time between gusts

	ks::net::var< float > m_flGustDuration{ this };	// max time between gusts

	ks::net::var< int > m_iGustDirChange{ this };	// max number of degrees wind dir changes on gusts.
	ks::net::vec< Vector > m_location{ this };			// The location of this wind controller

	int m_iszGustSound;		// name of the wind sound to play for gusts.
	int m_iWindDir;			// wind direction (yaw)
	float m_flWindSpeed;	// the wind speed

	Vector m_currentWindVector;	// For all the talk of proper prediction, we ended up just storing and returning through a static vector.  Now we can have multiple env_wind, so we need this in here.
	Vector m_CurrentSwayVector;
	Vector m_PrevSwayVector;

	ks::net::var< int > m_iInitialWindDir{ this };
	ks::net::var< float > m_flInitialWindSpeed{ this };

	COutputEvent m_OnGustStart;
	COutputEvent m_OnGustEnd;

private:
	void ComputeWindVariation( float flTime );

	// Updates the wind sound
	void UpdateWindSound( float flTotalWindSpeed );

	void UpdateTreeSway( float flTime );

	float	m_flVariationTime;
	float	m_flSwayTime;
	float	m_flSimTime;		// What's the time I last simulated up to?
	float	m_flSwitchTime;		// when do I actually switch from gust to not gust
	float	m_flAveWindSpeed;	// the average wind speed
	bool	m_bGusting;			// is the wind gusting right now?

	float m_flWindAngleVariation;
	float m_flWindSpeedVariation;

	int m_iEntIndex;

	// Used to generate random numbers
	CUniformRandomStream m_Stream;

	// NOTE: In order to make this algorithm independent of calling frequency
	// I have to decouple the stream used to generate average wind speed
	// and the stream used to generate wind variation since they are
	// simulated using different timesteps
	CUniformRandomStream m_WindVariationStream;

	// Used to generate the wind sound...
	CSoundPatch *m_pWindSound;
};

//-----------------------------------------------------------------------------
// Method to sample the wind speed at a particular location
//-----------------------------------------------------------------------------
Vector GetWindspeedAtLocation( const Vector &location );

//-----------------------------------------------------------------------------
// Method to sample the windspeed at a particular time
//-----------------------------------------------------------------------------
void GetWindspeedAtTime( float flTime, Vector &vecVelocity );

//-----------------------------------------------------------------------------
// Method to reset wind speed..
//-----------------------------------------------------------------------------
void ResetWindspeed();


bool CanOverrideEnvZoomOwner( CBaseEntity *pZoomOwner );

float GetZoomOwnerDesiredFOV( CBaseEntity *pZoomOwner );





class CMessage : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CMessage > m_kindStamp{ this };
public:
	DECLARE_CLASS( CMessage, CPointEntity );

	void	Spawn_Impl( void );
	void	Precache_Impl( void );

	inline void SetMessage( string_t iszMessage ) { m_iszMessage = iszMessage; }

	void Use_Impl( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );

private:

	[[= ks::reflect::Input{ .name = "ShowMessage", .type = FIELD_VOID } ]] void InputShowMessage( inputdata_t &inputdata );

	[[= ks::reflect::Key{ .name = "message" } ]] string_t m_iszMessage;		// Message to display.
	[[= ks::reflect::Key{ .name = "messagevolume" } ]] float m_MessageVolume;
	[[= ks::reflect::Key{ .name = "messageattenuation" } ]] int m_MessageAttenuation;
	float m_Radius;

	DECLARE_DATADESC();

	[[= ks::reflect::As{ FIELD_SOUNDNAME } ]] [[= ks::reflect::Key{ .name = "messagesound" } ]] string_t m_sNoise;
	[[= ks::reflect::Key{ .name = "OnShowMessage" } ]] COutputEvent m_OnShowMessage;
};






const int SF_MICROPHONE_SOUND_COMBAT			= 0x01;

const int SF_MICROPHONE_SOUND_WORLD				= 0x02;

const int SF_MICROPHONE_SOUND_PLAYER			= 0x04;

const int SF_MICROPHONE_SOUND_BULLET_IMPACT		= 0x08;

const int SF_MICROPHONE_SWALLOW_ROUTED_SOUNDS	= 0x10;

const int SF_MICROPHONE_SOUND_EXPLOSION			= 0x20;

const int SF_MICROPHONE_IGNORE_NONATTENUATED	= 0x40;

//-----------------------------------------------------------------------------
// Retrives the current skycamera
//-----------------------------------------------------------------------------
CSkyCamera*		GetCurrentSkyCamera();

CSkyCamera*		GetSkyCameraList();





class CSpatialEntity : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CSpatialEntity > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	~CSpatialEntity();
private:
	[[= ks::reflect::NetTable{ .name = "DT_SpatialEntity", .base = false } ]]
	[[= ks::reflect::From<"m_vecOrigin", ks::reflect::Net{ .bits = -1, .low = 0.0f, .high = kHighDefault, .flags = SPROP_NOSCALE, .enc = ks::reflect::WireEnc::Vector }, SendProxy_Origin>{} ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CSpatialEntity, CBaseEntity );
public:
	DECLARE_SERVERCLASS();
	DECLARE_DATADESC();

	CSpatialEntity();

	void Spawn_Impl( void );
	int  UpdateTransmitState_Impl();

	int	ObjectCaps_Impl( void ) { return BaseClass::ObjectCaps_Impl() & ~FCAP_ACROSS_TRANSITION; }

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

	[[= ks::reflect::Key{ .name = "fadeInDuration" } ]] float	m_flFadeInDuration;		// Duration for a full 0->MaxWeight transition
	[[= ks::reflect::Key{ .name = "fadeOutDuration" } ]] float	m_flFadeOutDuration;	// Duration for a full Max->0 transition
	float	m_flStartFadeInWeight;
	float	m_flStartFadeOutWeight;
	float	m_flTimeStartFadeIn;
	float	m_flTimeStartFadeOut;

	[[= ks::reflect::Key{ .name = "maxweight" } ]] float	m_flMaxWeight;

	[[= ks::reflect::Key{ .name = "StartDisabled" } ]] bool	m_bStartDisabled;
	[[= ks::reflect::Net{} ]] [[= ks::reflect::Key{ .name = "enabled" } ]] ks::net::var< bool > m_bEnabled{ this };

	[[= ks::reflect::Net{ .bits = 32 } ]] [[= ks::reflect::Key{ .name = "minfalloff" } ]] ks::net::var< float > m_MinFalloff{ this };
	[[= ks::reflect::Net{ .bits = 32 } ]] [[= ks::reflect::Key{ .name = "maxfalloff" } ]] ks::net::var< float > m_MaxFalloff{ this };
	[[= ks::reflect::Net{ .bits = 32 } ]] ks::net::var< float > m_flCurWeight{ this };

	[[= ks::reflect::Key{ .name = "filename" } ]] string_t	m_lookupFilename;
};

// Declared in the unit of its base class: a class derived from CSpatialEntity that declares a CNetworkVar in another
// module unit makes GCC fail reading the importing unit ("failed to load pendings for CNetworkVarBase").
//------------------------------------------------------------------------------
// Purpose : Ambient light controller entity
//------------------------------------------------------------------------------
class CEnvAmbientLight : public CSpatialEntity
{
	[[no_unique_address]] ks::kind_stamp< CEnvAmbientLight > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	CEnvAmbientLight();
	~CEnvAmbientLight();
private:
	[[= ks::reflect::NetTable{ .name = "DT_EnvAmbientLight" } ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CEnvAmbientLight, CSpatialEntity );

public:
	DECLARE_SERVERCLASS();
	DECLARE_DATADESC();

	void Spawn_Impl( void );

	[[= ks::reflect::Input{ .name = "SetColor", .type = FIELD_COLOR32 } ]] void InputSetColor(inputdata_t &inputdata);
	void SetColor( const Vector &vecColor );

private:
	[[= ks::reflect::Key{ .name = "Color" } ]] color32	m_Color;

	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_vecColor{ this };
};




// Purpose: Dynamic light at the end of a spotlight

class CSpotlightEnd : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CSpotlightEnd > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	CSpotlightEnd();
	~CSpotlightEnd();
private:
	[[= ks::reflect::NetTable{ .name = "DT_SpotlightEnd" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CSpotlightEnd, CBaseEntity );

	void				Spawn_Impl( void );

	int					ObjectCaps_Impl( void );

	DECLARE_SERVERCLASS();

public:
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_flLightScale{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_Radius{ this };
//	CNetworkVector( m_vSpotlightDir );
//	CNetworkVector( m_vSpotlightOrg );
	Vector			m_vSpotlightDir;
	Vector			m_vSpotlightOrg;
};





inline constexpr auto SF_SPRITE_STARTON = 0x0001;

inline constexpr auto SF_SPRITE_ONCE = 0x0002;

inline constexpr auto SF_SPRITE_TEMPORARY = 0x8000;

constexpr float MAX_GLOW_PROXY_SIZE = 64.0f;

constexpr float MAX_SPRITE_SCALE = 64.0f;

void RecvProxy_SpriteScale( const CRecvProxyData *pData, void *pStruct, void *pOut );

//------------------------------------------------------------------------------
// Purpose : Sunlight shadow control entity
//------------------------------------------------------------------------------
class CCascadeLight : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CCascadeLight > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_CascadeLight", .base = false } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CCascadeLight, CBaseEntity );

	CCascadeLight();
	~CCascadeLight();

	void Spawn_Impl( void );
	void Release( void );
	void OnActivate();
	void OnDeactivate();

	using BaseClass::KeyValue_Impl;
	bool KeyValue_Impl( const char *szKeyName, const char *szValue );
	bool GetKeyValue_Impl( const char *szKeyName, char *szValue, int iMaxLen );
	int  UpdateTransmitState_Impl();

	inline const Vector &GetShadowDirection() const { return m_shadowDirection; }
	inline const Vector &GetEnvLightShadowDirection() const { return m_envLightShadowDirection; }
	// Inputs
	[[= ks::reflect::Input{ .name = "SetAngles", .type = FIELD_STRING } ]] void	InputSetAngles( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Enable", .type = FIELD_VOID } ]] void	InputEnable( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Disable", .type = FIELD_VOID } ]] void	InputDisable( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "LightColor", .type = FIELD_COLOR32 } ]] void	InputSetLightColor( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "LightColorScale", .type = FIELD_INTEGER } ]] void	InputSetLightColorScale( inputdata_t &inputdata );

	int	ObjectCaps_Impl( void ) { return BaseClass::ObjectCaps_Impl() & ~FCAP_ACROSS_TRANSITION; }

	DECLARE_SERVERCLASS();
	DECLARE_DATADESC();

	static void SetEnvLightShadowPitch( float flPitch );
	static void SetEnvLightShadowAngles( const QAngle &angles );
	static void SetLightColor( int r, int g, int b, int a );
	void SetEnabled( bool bEnable );

private:
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_NOSCALE, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_shadowDirection{ this };
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_NOSCALE, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_envLightShadowDirection{ this };

	[[= ks::reflect::Net{} ]] [[= ks::reflect::Key{ .name = "enabled" } ]] ks::net::var< bool > m_bEnabled{ this };
	[[= ks::reflect::Key{ .name = "StartDisabled" } ]] bool m_bStartDisabled;
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bUseLightEnvAngles{ this };

	[[= ks::reflect::Net{ .bits = 32, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Proxy<SendProxy_Color32ToInt32, ks::reflect::WireSide::Send>{} ]] ks::net::color<> m_LightColor{ this };
	[[= ks::reflect::Net{ .bits = 32 } ]] [[= ks::reflect::Proxy<SendProxy_Int32ToInt32, ks::reflect::WireSide::Send>{} ]] ks::net::var< int > m_LightColorScale{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_flMaxShadowDist{ this };

	void UpdateEnvLight();

	static float m_flEnvLightShadowPitch;
	static QAngle m_EnvLightShadowAngles;
	static bool m_bEnvLightShadowValid;
	static color32 m_EnvLightColor;
	static int m_EnvLightColorScale;
};

extern CCascadeLight *g_pCascadeLight;




struct DOFControlSettings_t
{
	// Near plane
	float	flNearBlurDepth;
	float	flNearBlurRadius;
	float	flNearFocusDistance;
	// Far plane
	float	flFarBlurDepth;
	float	flFarBlurRadius;
	float	flFarFocusDistance;
};

//-----------------------------------------------------------------------------
// Purpose: Entity that controls depth of field postprocessing
//-----------------------------------------------------------------------------
class CEnvDOFController : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CEnvDOFController > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	CEnvDOFController();
	~CEnvDOFController();
private:
	[[= ks::reflect::NetTable{ .name = "DT_EnvDOFController" } ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CEnvDOFController, CPointEntity );
public:
	DECLARE_DATADESC();
	DECLARE_SERVERCLASS();

	void	Spawn_Impl( void );
	void	Activate_Impl( void );
	int		UpdateTransmitState_Impl( void );
	void			SetControllerState( DOFControlSettings_t setting );

	void	UpdateParamBlend( void );

	// Inputs
	[[= ks::reflect::Input{ .name = "SetNearBlurDepth", .type = FIELD_FLOAT } ]] void	InputSetNearBlurDepth( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetNearFocusDepth", .type = FIELD_FLOAT } ]] void	InputSetNearFocusDepth( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetFarFocusDepth", .type = FIELD_FLOAT } ]] void	InputSetFarFocusDepth( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetFarBlurDepth", .type = FIELD_FLOAT } ]] void	InputSetFarBlurDepth( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetNearBlurRadius", .type = FIELD_FLOAT } ]] void	InputSetNearBlurRadius( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetFarBlurRadius", .type = FIELD_FLOAT } ]] void	InputSetFarBlurRadius( inputdata_t &inputdata );
	void	InputBlendDOFScale( inputdata_t &inputdata );
	
	[[= ks::reflect::Input{ .name = "SetFocusTarget", .type = FIELD_STRING } ]] void	InputSetFocusTarget( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetFocusTargetRange", .type = FIELD_STRING } ]] void	InputSetFocusTargetRange( inputdata_t &inputdata );

private:
	[[= ks::reflect::Key{ .name = "focus_range" } ]] float	m_flFocusTargetRange;

	[[= ks::reflect::Key{ .name = "focus_target" } ]] string_t	m_strFocusTargetName;	// Name of the entity to focus on
	EHANDLE		m_hFocusTarget;

	[[= ks::reflect::Net{ .bits = 1, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Key{ .name = "enabled" } ]] ks::net::var< bool > m_bDOFEnabled{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Key{ .name = "near_blur" } ]] ks::net::var< float > m_flNearBlurDepth{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Key{ .name = "near_focus" } ]] ks::net::var< float > m_flNearFocusDepth{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Key{ .name = "far_focus" } ]] ks::net::var< float > m_flFarFocusDepth{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Key{ .name = "far_blur" } ]] ks::net::var< float > m_flFarBlurDepth{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Key{ .name = "near_radius" } ]] ks::net::var< float > m_flNearBlurRadius{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Key{ .name = "far_radius" } ]] ks::net::var< float > m_flFarBlurRadius{ this };
};





inline constexpr auto ENV_PROJECTEDTEXTURE_STARTON = (1<<0);

inline constexpr auto ENV_PROJECTEDTEXTURE_ALWAYSUPDATE = (1<<1);

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CEnvProjectedTexture : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CEnvProjectedTexture > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	~CEnvProjectedTexture();
private:
	[[= ks::reflect::NetTable{ .name = "DT_EnvProjectedTexture" } ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CEnvProjectedTexture, CPointEntity );
public:
	DECLARE_DATADESC();
	DECLARE_SERVERCLASS();

	CEnvProjectedTexture();
	using BaseClass::KeyValue_Impl;
	bool KeyValue_Impl( const char *szKeyName, const char *szValue );
	bool GetKeyValue_Impl( const char *szKeyName, char *szValue, int iMaxLen );

	// Always transmit to clients
	int UpdateTransmitState_Impl();
	void Activate_Impl( void );
	void Spawn_Impl( void );

	[[= ks::reflect::Input{ .name = "TurnOn", .type = FIELD_VOID } ]] void InputTurnOn( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "TurnOff", .type = FIELD_VOID } ]] void InputTurnOff( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "AlwaysUpdateOn", .type = FIELD_VOID } ]] void InputAlwaysUpdateOn( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "AlwaysUpdateOff", .type = FIELD_VOID } ]] void InputAlwaysUpdateOff( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "FOV", .type = FIELD_FLOAT } ]] void InputSetFOV( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Target", .type = FIELD_EHANDLE } ]] void InputSetTarget( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "CameraSpace", .type = FIELD_BOOLEAN } ]] void InputSetCameraSpace( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "LightOnlyTarget", .type = FIELD_BOOLEAN } ]] void InputSetLightOnlyTarget( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "LightWorld", .type = FIELD_BOOLEAN } ]] void InputSetLightWorld( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "EnableShadows", .type = FIELD_BOOLEAN } ]] void InputSetEnableShadows( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "LightColor", .type = FIELD_COLOR32 } ]] void InputSetLightColor( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SpotlightTexture", .type = FIELD_STRING } ]] void InputSetSpotlightTexture( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Ambient", .type = FIELD_FLOAT } ]] void InputSetAmbient( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetLightStyle", .type = FIELD_INTEGER } ]] void InputSetLightStyle( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetPattern", .type = FIELD_STRING } ]] void InputSetPattern( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetNearZ", .type = FIELD_FLOAT } ]] void InputSetNearZ( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetFarZ", .type = FIELD_FLOAT } ]] void InputSetFarZ( inputdata_t &inputdata );

	void InitialThink( void );

	[[= ks::reflect::Net{} ]] ks::net::handle< CBaseEntity > m_hTargetEntity{ this };

private:

	void EnforceSingleProjectionRules( bool bWarnOnEnforcement = false );

	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bState{ this };
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bAlwaysUpdate{ this };
	[[= ks::reflect::Net{ .bits = 32 } ]] [[= ks::reflect::Key{ .name = "lightfov" } ]] ks::net::var< float > m_flLightFOV{ this };
	[[= ks::reflect::Net{} ]] [[= ks::reflect::Key{ .name = "enableshadows" } ]] ks::net::var< bool > m_bEnableShadows{ this };
	[[= ks::reflect::Net{} ]] [[= ks::reflect::Key{ .name = "simpleprojection" } ]] ks::net::var< bool > m_bSimpleProjection{ this };
	[[= ks::reflect::Net{} ]] [[= ks::reflect::Key{ .name = "lightonlytarget" } ]] ks::net::var< bool > m_bLightOnlyTarget{ this };
	[[= ks::reflect::Net{} ]] [[= ks::reflect::Key{ .name = "lightworld" } ]] ks::net::var< bool > m_bLightWorld{ this };
	[[= ks::reflect::Net{} ]] [[= ks::reflect::Key{ .name = "cameraspace" } ]] ks::net::var< bool > m_bCameraSpace{ this };
	[[= ks::reflect::Net{ .bits = 32 } ]] [[= ks::reflect::Key{ .name = "brightnessscale" } ]] ks::net::var< float > m_flBrightnessScale{ this };
	[[= ks::reflect::Net{ .bits = 32, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Proxy<SendProxy_Color32ToInt32, ks::reflect::WireSide::Send>{} ]] ks::net::color<> m_LightColor{ this };
	[[= ks::reflect::Net{ .bits = 32 } ]] [[= ks::reflect::Key{ .name = "colortransitiontime" } ]] ks::net::var< float > m_flColorTransitionTime{ this };
	[[= ks::reflect::Net{ .bits = 32 } ]] [[= ks::reflect::Key{ .name = "ambient" } ]] ks::net::var< float > m_flAmbient{ this };
	[[= ks::reflect::Net{} ]] ks::net::string< MAX_PATH > m_SpotlightTextureName{ this };
	[[= ks::reflect::Net{ .bits = -1 } ]] [[= ks::reflect::Key{ .name = "textureframe" } ]] ks::net::var< int > m_nSpotlightTextureFrame{ this };
	[[= ks::reflect::Net{ .bits = 16, .low = 0.0f, .high = 500.0f, .flags = SPROP_ROUNDDOWN } ]] [[= ks::reflect::Key{ .name = "nearz" } ]] ks::net::var< float > m_flNearZ{ this };
	[[= ks::reflect::Net{ .bits = 18, .low = 0.0f, .high = 2500.0f, .flags = SPROP_ROUNDDOWN } ]] [[= ks::reflect::Key{ .name = "farz" } ]] ks::net::var< float > m_flFarZ{ this };
	[[= ks::reflect::Net{ .bits = 1, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Key{ .name = "shadowquality" } ]] ks::net::var< int > m_nShadowQuality{ this };
	[[= ks::reflect::Net{ .bits = 32 } ]] [[= ks::reflect::Key{ .name = "projection_size" } ]] ks::net::var< float > m_flProjectionSize{ this };
	[[= ks::reflect::Net{ .bits = 32 } ]] [[= ks::reflect::Key{ .name = "projection_rotation" } ]] ks::net::var< float > m_flRotation{ this };
	
	// Light style
	[[= ks::reflect::Net{ .bits = -1 } ]] [[= ks::reflect::Key{ .name = "style" } ]] ks::net::var< int > m_iStyle{ this };
	[[= ks::reflect::Key{ .name = "defaultstyle" } ]] int			m_iDefaultStyle;
	[[= ks::reflect::Key{ .name = "pattern" } ]] string_t	m_iszPattern;

};


//--------------------------------------------------------------------------------------------------------
// Tonemap Controller System.
class CTonemapSystem : public CAutoGameSystem
{
public:

	// Creation/Init.
	CTonemapSystem( char const *name );

	~CTonemapSystem()
	{
		m_hMasterController = nullptr;
	}

	void LevelInitPreEntity_Impl();
	void LevelInitPostEntity_Impl();
	CBaseEntity *GetMasterTonemapController( void ) const;

private:

	EHANDLE m_hMasterController;
};

//--------------------------------------------------------------------------------------------------------
CTonemapSystem *TheTonemapSystem( void );







//--------------------------------------------------------------------------------------------------------


//--------------------------------------------------------------------------------------------------------
// Fog volume entity
class CFogVolume : public CServerOnlyEntity
{
	[[no_unique_address]] ks::kind_stamp< CFogVolume > m_kindStamp{ this };
	DECLARE_CLASS( CFogVolume, CServerOnlyEntity );
	DECLARE_DATADESC();

public:
	CFogVolume();
	~CFogVolume();
	void Spawn_Impl( void );
	void Activate_Impl();

	static CFogVolume *FindFogVolumeForPosition( const Vector &position );

	const char *GetFogControllerName() const 
	{
		return STRING( m_fogName );
	}

	CFogController* GetFogController( ) const
	{
		return m_hFogController.Get();
	}

	CPostProcessController* GetPostProcessController( ) const
	{
		return m_hPostProcessController.Get();
	}

	CColorCorrection* GetColorCorrectionController( ) const
	{
		return m_hColorCorrectionController.Get();
	}

	[[= ks::reflect::Input{ .name = "Enable", .type = FIELD_VOID } ]] void InputEnable( inputdata_t &data );
	[[= ks::reflect::Input{ .name = "Disable", .type = FIELD_VOID } ]] void InputDisable( inputdata_t &data );

private:
	[[= ks::reflect::Key{ .name = "FogName" } ]] string_t m_fogName;
	[[= ks::reflect::Key{ .name = "PostProcessName" } ]] string_t m_postProcessName;
	[[= ks::reflect::Key{ .name = "ColorCorrectionName" } ]] string_t m_colorCorrectionName;

	CHandle< CFogController > m_hFogController;
	CHandle< CPostProcessController > m_hPostProcessController;
	CHandle< CColorCorrection > m_hColorCorrectionController;

	[[= ks::reflect::Key{ .name = "StartDisabled" } ]] bool m_bDisabled;
	bool m_bInFogVolumesList;

	void AddToGlobalList();
	void RemoveFromGlobalList();
};

extern std::vector< CFogVolume * > TheFogVolumes;



// func_elevator.h

//--------------------------------------------------------------------------------------------------------
