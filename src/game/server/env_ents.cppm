// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2010 Valve Corporation

module;
#include "eiface.h"
#include "networkvar.h"
#include "reflect.h"
#include "responserules/response_types.h"
#include "server_class.h"
#include "studio.h"
#include "vphysics_interface.h"
#include "baseentity.h"
#include "reflect_datamap.h"
#include "reflect_sendtable.h"
#include "shareddefs.h"
#include "util.h"
#include "declare_class.h"
#include "predictable_entity.h"
#include "vscript/ivscript.h"
#include "vscript_game.h"
#include "igameevents.h"
#include "enginecallback.h"
#include "reflect_annotations.h"
#include "string_t.h"
#include "renderparm.h"
#include "engine/IEngineTrace.h"
#include "shake.h"
#include "usermessages_schema.h"
module ks.server:env_ents;

import ks.math.compressed_vector;
import ks.math.vector;
import ks.platform;
import ks.tier1.interfaces;
import ks.tier1.reflect_wirevar;
import ks.game.shareddefs;
import ks.game.gamemovement;
import ks.game.mapentities_shared;
import std;
import ks.tier1.closed_set;
import std.compat;
import ks.core.basetypes;
import ks.core.dbg;
import ks.core.types;
import ks.math.mathlib;
import ks.tier1.convar;
import ks.tier1.createinterface;
import ks.tier1.registry;
import ks.tier1.strtools;
import ks.tier1.iconvar;
import ks.core.threadtools;
import ks.core.vprof;
import ks.tier1.keyvalues;
import ks.game.ai_activity;
import ks.math.ssemath;
import ks.tier1.vector_ops;
import ks.game.triggers_shared;
import ks.core.random;
import ks.game.beam_flags;
import ks.core.numeric;
import :animating;
import :breakable;
import :brush;
import :combat_character;
import :core_types;
import :cstrike15.bot.bot;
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

class CEffectScriptElement
{
public:

	CEffectScriptElement();

	char m_szEffectName[128];
	CHandle<CSpriteTrail> m_pTrail;
	CHandle<CSprite> m_pSprite;
	int m_iType;
	int m_iRenderType;

	int m_iR;
	int m_iG;
	int m_iB;
	int m_iA;

	char m_szAttachment[128];
	char m_szMaterial[128];

	float m_flScale;
	float m_flFadeTime;
	float m_flTextureRes;

	bool  m_bStopFollowOnKill;

	bool IsActive( void ) { return m_bActive; }
	void Activate( void ) { m_bActive = true; }
	void Deactivate( void ) { m_bActive = false; }
private:

	bool m_bActive;
};

class CPhysicsShake : public IMotionEvent
{
	DECLARE_SIMPLE_DATADESC();

public:
	simresult_e	Simulate( IPhysicsMotionController *pController, IPhysicsObject *pObject, float deltaTime, Vector &linear, AngularImpulse &angular )
	{
		Vector contact;
		if ( !pObject->GetContactPoint( &contact, nullptr ) )
			return SIM_NOTHING;

		// fudge the force a bit to make it more dramatic
		pObject->CalculateForceOffset( m_force * (1.0f + pObject->GetMass()*0.4f), contact, &linear, &angular );

		return SIM_LOCAL_FORCE;
	}

	Vector  m_force;
};

inline constexpr auto MAX_DEBUG_HISTORY_LINE_LENGTH = 256;

inline constexpr auto MAX_DEBUG_HISTORY_LENGTH = (1000 * MAX_DEBUG_HISTORY_LINE_LENGTH);

void SendProxy_String_tToString( const SendProp *pProp, const void *pStruct, const void *pData, DVariant *pOut, int iElement, int objectID );

inline constexpr auto SF_TONEMAP_MASTER = 0x0001;

enum Touch_t
{
	touch_none = 0,
	touch_player_only,
	touch_npc_only,
	touch_player_or_npc,
	touch_player_or_npc_or_physicsprop,
};

extern ConVar cl_csm_auto_entity;

// The entity classes of env.cpp (their members are defined there), visible to :entity_kinds.
#define CsmDbgMsg(x)

class CDebugHistory : public CBaseEntity 
{
	[[no_unique_address]] ks::kind_stamp< CDebugHistory > m_kindStamp{ this };
public:
	~CDebugHistory();
private:
	DECLARE_CLASS( CDebugHistory, CBaseEntity );
public:

	void	Spawn_Impl();
	void	AddDebugHistoryLine( int iCategory, const char *szLine );
	void	ClearHistories( void );
	void	DumpDebugHistory( int iCategory );

private:
	char m_DebugLines[MAX_HISTORY_CATEGORIES][MAX_DEBUG_HISTORY_LENGTH];
	char *m_DebugLineEnd[MAX_HISTORY_CATEGORIES];
};

class CEnvEffectsScript : public CBaseAnimating
{
	[[no_unique_address]] ks::kind_stamp< CEnvEffectsScript > m_kindStamp{ this };
public:
	~CEnvEffectsScript();
private:
public:
	DECLARE_CLASS( CEnvEffectsScript, CBaseAnimating );
	DECLARE_DATADESC();

	void Precache_Impl();
	void Spawn_Impl();
	int  UpdateTransmitState_Impl();

	[[= ks::reflect::Input{ .name = "SetSequence", .type = FIELD_STRING } ]] void InputSetSequence( inputdata_t &inputdata );
	void ParseScriptFile( void );
	void LoadFromBuffer( const char *scriptfile, const char *buffer );

	void Think_Impl( void );

	void ParseNewEffect( void );

	const char *GetScriptFile( void ) 
	{
		return STRING( m_iszScriptName );
	}

	void HandleAnimEvent_Impl ( animevent_t *pEvent );
	void TrailEffectEvent( CEffectScriptElement *pEffect );
	void SpriteEffectEvent( CEffectScriptElement *pEffect );

	CEffectScriptElement *GetScriptElementByName( const char *pName );

private:
	
	[[= ks::reflect::Key{ .name = "scriptfile" } ]] string_t m_iszScriptName;
		
	std::vector< CEffectScriptElement > m_ScriptElements;

//-----------------------------------------------------------------------------
// Purpose: 
// Output : Returns true on success, false on failure.
//-----------------------------------------------------------------------------
	bool IsRootCommand( void )
	{
		if ( !V_stricmp( token, "effect" ) )
			return true;

		return false;
	}
};

class CEnvEntityMaker : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CEnvEntityMaker > m_kindStamp{ this };
public:
	~CEnvEntityMaker();
private:
	DECLARE_CLASS( CEnvEntityMaker, CPointEntity );
public:
	DECLARE_DATADESC();
	ScriptClassDesc_t *GetScriptDesc_Impl();

	void Spawn_Impl( void );
	void Activate_Impl( void );

	void		 SpawnEntity( Vector vecAlternateOrigin = vec3_invalid, QAngle vecAlternateAngles = vec3_angle );
	void		 CheckSpawnThink( void );
	[[= ks::reflect::Input{ .name = "ForceSpawn", .type = FIELD_VOID } ]] void		 InputForceSpawn( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "ForceSpawnAtEntityOrigin", .type = FIELD_STRING } ]] void		 InputForceSpawnAtEntityOrigin( inputdata_t &inputdata );

	void		 SpawnEntityFromScript();
	void		 SpawnEntityAtEntityOriginFromScript( HSCRIPT hEntity );
	void		 SpawnEntityAtNamedEntityOriginFromScript( const char *pszName );
	void		 SpawnEntityAtLocationFromScript( const Vector &vecAlternateOrigin, const Vector &vecAlternateAngles );

private:

	CPointTemplate *FindTemplate();

	bool HasRoomToSpawn();
	bool IsPlayerLooking();

	Vector			m_vecEntityMins;
	Vector			m_vecEntityMaxs;
	EHANDLE			m_hCurrentInstance;
	EHANDLE			m_hCurrentBlocker;	// Last entity that blocked us spawning something
	Vector			m_vecBlockerOrigin;

	// Movement after spawn
	[[= ks::reflect::Key{ .name = "PostSpawnDirection" } ]] QAngle			m_angPostSpawnDirection;
	[[= ks::reflect::Key{ .name = "PostSpawnDirectionVariance" } ]] float			m_flPostSpawnDirectionVariance;
	[[= ks::reflect::Key{ .name = "PostSpawnSpeed" } ]] float			m_flPostSpawnSpeed;
	[[= ks::reflect::Key{ .name = "PostSpawnInheritAngles" } ]] bool			m_bPostSpawnUseAngles;

	[[= ks::reflect::Key{ .name = "EntityTemplate" } ]] string_t		m_iszTemplate;

	[[= ks::reflect::Key{ .name = "OnEntitySpawned" } ]] COutputEvent	m_pOutputOnSpawned;
	[[= ks::reflect::Key{ .name = "OnEntityFailedSpawn" } ]] COutputEvent	m_pOutputOnFailedSpawn;
};

class CEnvInstructorHint : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CEnvInstructorHint > m_kindStamp{ this };
public:
	~CEnvInstructorHint();
private:
public:
	DECLARE_CLASS( CEnvInstructorHint, CPointEntity );
	DECLARE_DATADESC();

private:
	[[= ks::reflect::Input{ .name = "ShowHint", .type = FIELD_STRING } ]] void InputShowHint( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "EndHint", .type = FIELD_VOID } ]] void InputEndHint( inputdata_t &inputdata );
	
	[[= ks::reflect::Key{ .name = "hint_replace_key" } ]] string_t	m_iszReplace_Key;
	[[= ks::reflect::Key{ .name = "hint_target" } ]] string_t	m_iszHintTargetEntity;
	[[= ks::reflect::Key{ .name = "hint_timeout" } ]] int			m_iTimeout;
	[[= ks::reflect::Key{ .name = "hint_icon_onscreen" } ]] string_t	m_iszIcon_Onscreen;
	[[= ks::reflect::Key{ .name = "hint_icon_offscreen" } ]] string_t	m_iszIcon_Offscreen;
	[[= ks::reflect::Key{ .name = "hint_caption" } ]] string_t	m_iszCaption;
	[[= ks::reflect::Key{ .name = "hint_activator_caption" } ]] string_t	m_iszActivatorCaption;
	[[= ks::reflect::Key{ .name = "hint_color" } ]] color32		m_Color;
	[[= ks::reflect::Key{ .name = "hint_icon_offset" } ]] float		m_fIconOffset;
	[[= ks::reflect::Key{ .name = "hint_range" } ]] float		m_fRange;
	[[= ks::reflect::Key{ .name = "hint_pulseoption" } ]] uint8		m_iPulseOption;
	[[= ks::reflect::Key{ .name = "hint_alphaoption" } ]] uint8		m_iAlphaOption;
	[[= ks::reflect::Key{ .name = "hint_shakeoption" } ]] uint8		m_iShakeOption;
	[[= ks::reflect::Key{ .name = "hint_static" } ]] bool		m_bStatic;
	[[= ks::reflect::Key{ .name = "hint_nooffscreen" } ]] bool		m_bNoOffscreen;
	[[= ks::reflect::Key{ .name = "hint_forcecaption" } ]] bool		m_bForceCaption;
	[[= ks::reflect::Key{ .name = "hint_binding" } ]] string_t	m_iszBinding;
	[[= ks::reflect::Key{ .name = "hint_gamepad_binding" } ]] string_t	m_iszGamepadBinding;
	[[= ks::reflect::Key{ .name = "hint_allow_nodraw_target" } ]] bool		m_bAllowNoDrawTarget;
	[[= ks::reflect::Key{ .name = "hint_local_player_only" } ]] bool		m_bLocalPlayerOnly;
};

class CInfoInstructorHintTarget : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CInfoInstructorHintTarget > m_kindStamp{ this };
public:
	~CInfoInstructorHintTarget();
private:
public:
	DECLARE_CLASS( CInfoInstructorHintTarget, CPointEntity );

	int UpdateTransmitState_Impl( void )	// set transmit filter to transmit always
	{
		return SetTransmitState( FL_EDICT_ALWAYS );
	}

};

class CEnvParticleScript : public CBaseAnimating
{
	[[no_unique_address]] ks::kind_stamp< CEnvParticleScript > m_kindStamp{ this };
public:
	~CEnvParticleScript();
private:
	[[= ks::reflect::NetTable{ .name = "DT_EnvParticleScript" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CEnvParticleScript, CBaseAnimating );
	DECLARE_SERVERCLASS();
	DECLARE_DATADESC();

	CEnvParticleScript();

	void Precache_Impl();
	void Spawn_Impl();
	void Activate_Impl();
	int  UpdateTransmitState_Impl();

	[[= ks::reflect::Input{ .name = "SetSequence", .type = FIELD_STRING } ]] void InputSetSequence( inputdata_t &inputdata );

private:

	void	PrecacheAnimationEventMaterials();

	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_flSequenceScale{ this };
};

class CEnvScreenOverlay : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CEnvScreenOverlay > m_kindStamp{ this };
public:
	~CEnvScreenOverlay();
private:
	[[= ks::reflect::NetTable{ .name = "DT_EnvScreenOverlay" } ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CEnvScreenOverlay, CPointEntity );
public:
	DECLARE_DATADESC();
	DECLARE_SERVERCLASS();

	CEnvScreenOverlay();

	// Always transmit to clients
	int UpdateTransmitState_Impl();
	void Spawn_Impl( void );
	void Precache_Impl( void );

	[[= ks::reflect::Input{ .name = "StartOverlays", .type = FIELD_VOID } ]] void	InputStartOverlay( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "StopOverlays", .type = FIELD_VOID } ]] void	InputStopOverlay( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SwitchOverlay", .type = FIELD_INTEGER } ]] void	InputSwitchOverlay( inputdata_t &inputdata );

	void	SetActive( bool bActive ) { m_bIsActive = bActive; }
	
protected:
	[[= ks::reflect::Key{ .name = "OverlayName10", .index = 9 } ]]  [[= ks::reflect::Key{ .name = "OverlayName9", .index = 8 } ]]  [[= ks::reflect::Key{ .name = "OverlayName8", .index = 7 } ]]  [[= ks::reflect::Key{ .name = "OverlayName7", .index = 6 } ]]  [[= ks::reflect::Key{ .name = "OverlayName6", .index = 5 } ]]  [[= ks::reflect::Key{ .name = "OverlayName5", .index = 4 } ]]  [[= ks::reflect::Key{ .name = "OverlayName4", .index = 3 } ]]  [[= ks::reflect::Key{ .name = "OverlayName3", .index = 2 } ]]  [[= ks::reflect::Key{ .name = "OverlayName2", .index = 1 } ]]  [[= ks::reflect::Key{ .name = "OverlayName1", .index = 0 } ]]
	               [[= ks::reflect::Net{ .enc = ks::reflect::WireEnc::String, .varlen = true } ]]
	               [[= ks::reflect::Proxy<SendProxy_String_tToString, ks::reflect::WireSide::Send>{} ]] ks::net::array< string_t, MAX_SCREEN_OVERLAYS > m_iszOverlayNames{ this };
	[[= ks::reflect::Key{ .name = "OverlayTime10", .index = 9 } ]]  [[= ks::reflect::Key{ .name = "OverlayTime9", .index = 8 } ]]  [[= ks::reflect::Key{ .name = "OverlayTime8", .index = 7 } ]]  [[= ks::reflect::Key{ .name = "OverlayTime7", .index = 6 } ]]  [[= ks::reflect::Key{ .name = "OverlayTime6", .index = 5 } ]]  [[= ks::reflect::Key{ .name = "OverlayTime5", .index = 4 } ]]  [[= ks::reflect::Key{ .name = "OverlayTime4", .index = 3 } ]]  [[= ks::reflect::Key{ .name = "OverlayTime3", .index = 2 } ]]  [[= ks::reflect::Key{ .name = "OverlayTime2", .index = 1 } ]]  [[= ks::reflect::Key{ .name = "OverlayTime1", .index = 0 } ]]
	               [[= ks::reflect::Net{ .bits = 11, .low = -1.0f, .high = 63.0f, .flags = SPROP_ROUNDDOWN, .varlen = true } ]] ks::net::array< float, MAX_SCREEN_OVERLAYS > m_flOverlayTimes{ this };
	[[= ks::reflect::Net{ .bits = 32, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_flStartTime{ this };
	[[= ks::reflect::Net{ .bits = 5 } ]] ks::net::var< int > m_iDesiredOverlay{ this };
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bIsActive{ this };
};

class CEnvScreenEffect : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CEnvScreenEffect > m_kindStamp{ this };
public:
	~CEnvScreenEffect();
private:
	[[= ks::reflect::NetTable{ .name = "DT_EnvScreenEffect" } ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CEnvScreenEffect, CPointEntity );
public:
	DECLARE_DATADESC();
	DECLARE_SERVERCLASS();

	// We always want to be sent to the client
	CEnvScreenEffect( void ) { 	AddEFlags( EFL_FORCE_CHECK_TRANSMIT ); }
	int UpdateTransmitState_Impl( void )	{ return SetTransmitState( FL_EDICT_ALWAYS ); }
	void Spawn_Impl( void );
	void Precache_Impl( void );

private:

	[[= ks::reflect::Input{ .name = "StartEffect", .type = FIELD_FLOAT } ]] void InputStartEffect( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "StopEffect", .type = FIELD_FLOAT } ]] void InputStopEffect( inputdata_t &inputdata );

	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_flDuration{ this };
	[[= ks::reflect::Net{ .bits = 32, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Key{ .name = "type" } ]] ks::net::var< int > m_nType{ this };
};

class CTextureToggle : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CTextureToggle > m_kindStamp{ this };
public:
	~CTextureToggle();
private:
public:
	DECLARE_CLASS( CTextureToggle, CPointEntity );

	[[= ks::reflect::Input{ .name = "IncrementTextureIndex", .type = FIELD_VOID } ]] void	InputIncrementBrushTexIndex( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetTextureIndex", .type = FIELD_INTEGER } ]] void	InputSetBrushTexIndex( inputdata_t &inputdata );

private:
	
	DECLARE_DATADESC();
};

class CEnvTonemapController : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CEnvTonemapController > m_kindStamp{ this };
public:
	~CEnvTonemapController();
private:
	[[= ks::reflect::NetTable{ .name = "DT_EnvTonemapController" } ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CEnvTonemapController, CPointEntity );
public:
	DECLARE_DATADESC();
	DECLARE_SERVERCLASS();

	CEnvTonemapController();

	void	Spawn_Impl( void );
	int		UpdateTransmitState_Impl( void );

	bool	IsMaster( void ) const					{ return HasSpawnFlags( SF_TONEMAP_MASTER ); }

	// Inputs
	[[= ks::reflect::Input{ .name = "SetTonemapRate", .type = FIELD_FLOAT } ]] void	InputSetTonemapRate( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetAutoExposureMin", .type = FIELD_FLOAT } ]] void	InputSetAutoExposureMin( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetAutoExposureMax", .type = FIELD_FLOAT } ]] void	InputSetAutoExposureMax( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "UseDefaultAutoExposure", .type = FIELD_VOID } ]] void	InputUseDefaultAutoExposure( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetBloomScale", .type = FIELD_FLOAT } ]] void	InputSetBloomScale( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "UseDefaultBloomScale", .type = FIELD_VOID } ]] void	InputUseDefaultBloomScale( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetBloomScaleRange", .type = FIELD_FLOAT } ]] void	InputSetBloomScaleRange( inputdata_t &inputdata );

	[[= ks::reflect::Input{ .name = "SetBloomExponent", .type = FIELD_FLOAT } ]] void	InputSetBloomExponent( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetBloomSaturation", .type = FIELD_FLOAT } ]] void	InputSetBloomSaturation( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetTonemapPercentTarget", .type = FIELD_FLOAT } ]] void	InputSetTonemapPercentTarget( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetTonemapPercentBrightPixels", .type = FIELD_FLOAT } ]] void	InputSetTonemapPercentBrightPixels( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetTonemapMinAvgLum", .type = FIELD_FLOAT } ]] void	InputSetTonemapMinAvgLum( inputdata_t &inputdata );

public:
	[[= ks::reflect::Net{ .bits = 1, .flags = SPROP_UNSIGNED } ]] ks::net::var< bool > m_bUseCustomAutoExposureMin{ this };
	[[= ks::reflect::Net{ .bits = 1, .flags = SPROP_UNSIGNED } ]] ks::net::var< bool > m_bUseCustomAutoExposureMax{ this };
	[[= ks::reflect::Net{ .bits = 1, .flags = SPROP_UNSIGNED } ]] ks::net::var< bool > m_bUseCustomBloomScale{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_flCustomAutoExposureMin{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_flCustomAutoExposureMax{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_flCustomBloomScale{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_flCustomBloomScaleMinimum{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_flBloomExponent{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_flBloomSaturation{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_flTonemapPercentTarget{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_flTonemapPercentBrightPixels{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_flTonemapMinAvgLum{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_flTonemapRate{ this };
};

class CEnvZoom : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CEnvZoom > m_kindStamp{ this };
public:
	~CEnvZoom();
private:
public:
	DECLARE_CLASS( CEnvZoom, CPointEntity );

	[[= ks::reflect::Input{ .name = "Zoom", .type = FIELD_VOID } ]] void	InputZoom( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "UnZoom", .type = FIELD_VOID } ]] void	InputUnZoom( inputdata_t &inputdata );

	int	GetFOV( void ) { return m_nFOV;	}
	float GetSpeed( void ) { return m_flSpeed;	}
private:

	[[= ks::reflect::Key{ .name = "Rate" } ]] float	m_flSpeed;
	[[= ks::reflect::Key{ .name = "FOV" } ]] int		m_nFOV;

	DECLARE_DATADESC();
};

class CEnvBeam : public CBeam
{
	[[no_unique_address]] ks::kind_stamp< CEnvBeam > m_kindStamp{ this };
public:
	~CEnvBeam();
private:
	[[= ks::reflect::KeyFrom<"m_nClipStyle", ks::reflect::Key{ .name = "ClipStyle" } >{} ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CEnvBeam, CBeam );

	void	Spawn_Impl( void );
	void	Precache_Impl( void );
	void	Activate_Impl( void );

	void	StrikeThink( void );
	void	UpdateThink( void );
	void	RandomArea( void );
	void	RandomPoint( const Vector &vecSrc );
	void	Zap( const Vector &vecSrc, const Vector &vecDest );

	void	Strike( void );

	bool	PassesTouchFilters(CBaseEntity *pOther);

	[[= ks::reflect::Input{ .name = "TurnOn", .type = FIELD_VOID } ]] void InputTurnOn( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "TurnOff", .type = FIELD_VOID } ]] void InputTurnOff( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Toggle", .type = FIELD_VOID } ]] void InputToggle( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "StrikeOnce", .type = FIELD_VOID } ]] void InputStrikeOnce( inputdata_t &inputdata );

	void TurnOn( void );
	void TurnOff( void );
	void Toggle( void );
	
	const char *GetDecalName_Impl( void ){ return STRING( m_iszDecal );}

	inline bool ServerSide( void )
	{
		if ( m_life == 0 && !HasSpawnFlags(SF_BEAM_RING) )
			return true;

		return false;
	}

	DECLARE_DATADESC();

	void	BeamUpdateVars( void );

protected:
	// true if the end point vecline was specified in hammer
	inline bool HasEndPointHandle() { return !m_vEndPointRelative.IsZero();  }

	int		m_active;
	int		m_spriteTexture;

	[[= ks::reflect::Key{ .name = "LightningStart" } ]] string_t m_iszStartEntity;
	[[= ks::reflect::Key{ .name = "LightningEnd" } ]] string_t m_iszEndEntity;
	[[= ks::reflect::Key{ .name = "life" } ]] float	m_life;
	[[= ks::reflect::Key{ .name = "BoltWidth" } ]] float	m_boltWidth;
	[[= ks::reflect::Key{ .name = "NoiseAmplitude" } ]] float	m_noiseAmplitude;
	[[= ks::reflect::Key{ .name = "TextureScroll" } ]] int		m_speed;
	[[= ks::reflect::Key{ .name = "StrikeTime" } ]] float	m_restrike;
	[[= ks::reflect::Key{ .name = "texture" } ]] string_t m_iszSpriteName;
	[[= ks::reflect::Key{ .name = "framestart" } ]] int		m_frameStart;

	// endpoint may be optionally specified as a vecline instead of a target entity. 
	// note: this mechanism seems rather roundabout, because the parent CBeam has
	// the m_vecEndPos data member; however, the CEnvBeam is programmed to overwrite it 
	// each frame with the position of a target entity, so the easiest way to 
	// implement this behavior was to put this bit of redundant data in the child
	// class and have it get written back every frame. If this bothers you, 
	// please fix it.
	[[= ks::reflect::Key{ .name = "targetpoint" } ]] Vector m_vEndPointWorld;  // this is the point as read from the level spec; however it's not used, because
	Vector m_vEndPointRelative; // on spawn, endpoint is transformed into local space here.

	[[= ks::reflect::Key{ .name = "Radius" } ]] float	m_radius;

	[[= ks::reflect::Key{ .name = "TouchType" } ]] Touch_t		m_TouchType;
	[[= ks::reflect::Key{ .name = "filtername" } ]] string_t	m_iFilterName;
	EHANDLE		m_hFilter;

	[[= ks::reflect::Key{ .name = "decalname" } ]] string_t		m_iszDecal;

	[[= ks::reflect::Key{ .name = "OnTouchedByEntity" } ]] COutputEvent	m_OnTouchedByEntity;
};

class CEnvFade : public CLogicalEntity
{
	[[no_unique_address]] ks::kind_stamp< CEnvFade > m_kindStamp{ this };
public:
	~CEnvFade();
private:
private:

	[[= ks::reflect::Key{ .name = "duration" } ]] float m_Duration;
	[[= ks::reflect::Key{ .name = "holdtime" } ]] float m_HoldTime;

	[[= ks::reflect::Key{ .name = "OnBeginFade" } ]] COutputEvent m_OnBeginFade;

	DECLARE_DATADESC();

	float m_flFadeStartTime;
	float m_flReverseFadeStartTime;
	[[= ks::reflect::Key{ .name = "ReverseFadeDuration" } ]] float m_flReverseFadeDuration;

public:
	DECLARE_CLASS( CEnvFade, CLogicalEntity );

	CEnvFade();

	void Spawn_Impl( void );

	inline float Duration( void ) { return m_Duration; }
	inline float HoldTime( void ) { return m_HoldTime; }

	inline void SetDuration( float duration ) { m_Duration = duration; }
	inline void SetHoldTime( float hold ) { m_HoldTime = hold; }

	int DrawDebugTextOverlays_Impl(void);

	// Inputs
	[[= ks::reflect::Input{ .name = "Fade", .type = FIELD_VOID } ]] void InputFade( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "FadeReverse", .type = FIELD_VOID } ]] void InputReverseFade( inputdata_t &inputdata );
};

class CEnvHudHint : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CEnvHudHint > m_kindStamp{ this };
public:
	~CEnvHudHint();
private:
public:
	DECLARE_CLASS( CEnvHudHint, CPointEntity );

	void	Spawn_Impl( void );
	void	Precache_Impl( void );

private:
	[[= ks::reflect::Input{ .name = "ShowHudHint", .type = FIELD_VOID } ]] void InputShowHudHint( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "HideHudHint", .type = FIELD_VOID } ]] void InputHideHudHint( inputdata_t &inputdata );
	[[= ks::reflect::Key{ .name = "message" } ]] string_t m_iszMessage;
	DECLARE_DATADESC();
};

class CCredits : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CCredits > m_kindStamp{ this };
public:
	~CCredits();
private:
public:
	DECLARE_CLASS( CMessage, CPointEntity );
	DECLARE_DATADESC();

	void	Spawn_Impl( void );
	[[= ks::reflect::Input{ .name = "RollCredits", .type = FIELD_VOID } ]] void	InputRollCredits( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "RollOutroCredits", .type = FIELD_VOID } ]] void	InputRollOutroCredits( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "ShowLogo", .type = FIELD_VOID } ]] void	InputShowLogo( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetLogoLength", .type = FIELD_FLOAT } ]] void	InputSetLogoLength( inputdata_t &inputdata );

	[[= ks::reflect::Key{ .name = "OnCreditsDone" } ]] COutputEvent m_OnCreditsDone;

	void OnRestore_Impl();
private:

	void		RollOutroCredits();

	bool		m_bRolledOutroCredits;
	float		m_flLogoLength;
};

class COuttroStats : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< COuttroStats > m_kindStamp{ this };
public:
	~COuttroStats();
private:
public:
	DECLARE_CLASS( COuttroStats, CPointEntity );
	DECLARE_DATADESC();

	void Spawn_Impl( void );
	[[= ks::reflect::Input{ .name = "RollCredits", .type = FIELD_VOID } ]] void InputRollCredits( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "RollStatsCrawl", .type = FIELD_VOID } ]] void InputRollStatsCrawl( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SkipStateChanged", .type = FIELD_VOID } ]] void InputSkipStateChanged( inputdata_t &inputdata );

	void SkipThink( void );
	void CalcSkipState( int &skippingPlayers, int &totalPlayers );

	[[= ks::reflect::Key{ .name = "OnOuttroStatsDone" } ]] COutputEvent m_OnOuttroStatsDone;
};

class CEnvShake : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CEnvShake > m_kindStamp{ this };
private:
	[[= ks::reflect::Key{ .name = "amplitude" } ]] float m_Amplitude;
	[[= ks::reflect::Key{ .name = "frequency" } ]] float m_Frequency;
	[[= ks::reflect::Key{ .name = "duration" } ]] float m_Duration;
	[[= ks::reflect::Key{ .name = "radius" } ]] float m_Radius;			// radius of 0 means all players
	float m_stopTime;
	float m_nextShake;
	float m_currentAmp;

	Vector	m_maxForce;

	IPhysicsMotionController	*m_pShakeController;
	CPhysicsShake				m_shakeCallback;

	DECLARE_DATADESC();

public:
	DECLARE_CLASS( CEnvShake, CPointEntity );

	~CEnvShake( void );
	void	Precache_Impl( void );
	void	Spawn_Impl( void );
	void	OnRestore_Impl( void );

	inline	float	Amplitude( void ) { return m_Amplitude; }
	inline	float	Frequency( void ) { return m_Frequency; }
	inline	float	Duration( void ) { return m_Duration; }
	float			Radius( bool bPlayers = true );
	inline	void	SetAmplitude( float amplitude ) { m_Amplitude = amplitude; }
	inline	void	SetFrequency( float frequency ) { m_Frequency = frequency; }
	inline	void	SetDuration( float duration ) { m_Duration = duration; }
	inline	void	SetRadius( float radius ) { m_Radius = radius; }

	int DrawDebugTextOverlays_Impl(void);

	// Input handlers
	[[= ks::reflect::Input{ .name = "StartShake", .type = FIELD_VOID } ]] void InputStartShake( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "StopShake", .type = FIELD_VOID } ]] void InputStopShake( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Amplitude", .type = FIELD_FLOAT } ]] void InputAmplitude( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Frequency", .type = FIELD_FLOAT } ]] void InputFrequency( inputdata_t &inputdata );

	// Causes the camera/physics shakes to happen:
	void ApplyShake( ShakeCommand_t command ); 
	void Think_Impl( void );
};

class CEnvTilt : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CEnvTilt > m_kindStamp{ this };
public:
	~CEnvTilt();
private:
private:
	[[= ks::reflect::Key{ .name = "duration" } ]] float m_Duration;
	[[= ks::reflect::Key{ .name = "radius" } ]] float m_Radius;			// radius of 0 means all players
	[[= ks::reflect::Key{ .name = "tilttime" } ]] [[= ks::reflect::As{ FIELD_TIME } ]] float m_TiltTime;
	float m_stopTime;

	DECLARE_DATADESC();

public:
	DECLARE_CLASS( CEnvShake, CPointEntity );

	void	Precache_Impl( void );
	void	Spawn_Impl( void );

	QAngle			TiltAngle( void );
	inline	float	Duration( void ) { return m_Duration; }
	float			Radius( bool bPlayers = true );
	inline	float	TiltTime( void ) { return m_TiltTime; }
	inline	void	SetDuration( float duration ) { m_Duration = duration; }
	inline	void	SetRadius( float radius ) { m_Radius = radius; }

	int DrawDebugTextOverlays_Impl(void);

	// Input handlers
	[[= ks::reflect::Input{ .name = "StartTilt", .type = FIELD_VOID } ]] void InputStartTilt( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "StopTilt", .type = FIELD_VOID } ]] void InputStopTilt( inputdata_t &inputdata );

	// Causes the camera/physics shakes to happen:
	void ApplyTilt( ShakeCommand_t command ); 
};

class CEnvSpark : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CEnvSpark > m_kindStamp{ this };
public:
	~CEnvSpark();
private:
	DECLARE_CLASS( CEnvSpark, CPointEntity );

public:
	CEnvSpark( void );

	void	Spawn_Impl(void);
	void	Precache_Impl(void);
	void	SparkThink(void);

	// Input handlers
	[[= ks::reflect::Input{ .name = "StartSpark", .type = FIELD_VOID } ]] void InputStartSpark( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "StopSpark", .type = FIELD_VOID } ]] void InputStopSpark( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "ToggleSpark", .type = FIELD_VOID } ]] void InputToggleSpark( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SparkOnce", .type = FIELD_VOID } ]] void InputSparkOnce( inputdata_t &inputdata );
	
	DECLARE_DATADESC();

	[[= ks::reflect::Key{ .name = "MaxDelay" } ]] float			m_flDelay;
	int				m_nGlowSpriteIndex;
	[[= ks::reflect::Key{ .name = "Magnitude" } ]] int				m_nMagnitude;
	[[= ks::reflect::Key{ .name = "TrailLength" } ]] int				m_nTrailLength;

	[[= ks::reflect::Key{ .name = "OnSpark" } ]] COutputEvent	m_OnSpark;
};

class CCSMLightManager : public CAutoGameSystemPerFrame
{
public:
	CCSMLightManager();
	
	~CCSMLightManager()
	{
	}

	void LevelInitPreEntity_Impl()
	{
		CsmDbgMsg( "**** LevelInitPreEntity\n" );
	}

	void LevelInitPostEntity_Impl()
	{
		CsmDbgMsg( "**** LevelInitPostEntity\n" );

		if ( !cl_csm_auto_entity.GetBool() )
			return;
		if ( g_pCascadeLight ) 
			return;
				
		// Create the env_cascade_light automatically for cs:go - this is a hack that will hopefully go away as we add the entity to all of our maps.
		CBaseEntity *entity = CreateEntityByName( "env_cascade_light" );
		if (entity)
		{
			entity->Precache();
			entity->KeyValue( "targetname", "cascadelight" );
			DispatchSpawn(entity);
		}
	}

	void LevelShutdownPreEntity_Impl()
	{
		CsmDbgMsg( "**** LevelShutdownPreEntity\n" );
	}
	
	void LevelShutdownPostEntity_Impl()
	{
		CsmDbgMsg( "**** LevelShutdownPostEntity\n" );
	}

	void Shutdown_Impl()
	{
		CsmDbgMsg( "**** Shutdown\n" );
	}
};
