// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

module;
#include "declare_class.h"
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
#include "util.h"
#include "map_utils.h"
#include "datamap.h"
#include "worldsize.h"
module ks.server:subs_ents;

import std;
import ks.tier1.closed_set;
import std.compat;
import ks.core.basetypes;
import ks.core.dbg;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.vector;
import ks.platform;
import ks.tier1.interfaces;
import ks.tier1.reflect_wirevar;
import ks.game.shareddefs;
import ks.game.gamemovement;
import ks.game.mapentities_shared;
import ks.core.platform;
import ks.tier1.strtools;
import ks.tier1.convar;
import ks.tier1.iconvar;
import ks.tier1.createinterface;
import ks.tier1.registry;
import ks.core.types;
import ks.core.vprof;
import ks.math.ssemath;
import :animating;
import :breakable;
import :brush;
import :combat_character;
import :core_types;
import :cstrike15.bot.bot;
import :cstrike15.bot.cs_bot;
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

// The entity classes of subs.cpp (their members are defined there), visible to :entity_kinds.

class CNullEntity : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CNullEntity > m_kindStamp{ this };
public:
	~CNullEntity();
private:
public:
	DECLARE_CLASS( CNullEntity, CBaseEntity );

	void Spawn_Impl( void );
};

class CBaseDMStart : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CBaseDMStart > m_kindStamp{ this };
public:
	~CBaseDMStart();
private:
public:
	DECLARE_CLASS( CBaseDMStart, CPointEntity );

	bool IsTriggered_Impl( CBaseEntity *pEntity );

	DECLARE_DATADESC();

	[[= ks::reflect::Key{ .name = "master" } ]] string_t m_Master;

private:
};

class CSun : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CSun > m_kindStamp{ this };
public:
	~CSun();
private:
	[[= ks::reflect::NetTable{ .name = "DT_Sun", .base = false } ]]
	[[= ks::reflect::From<"m_clrRender", ks::reflect::Net{ .bits = 32, .flags = SPROP_UNSIGNED }, SendProxy_Color32ToInt32>{} ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CSun, CBaseEntity );
	DECLARE_SERVERCLASS();
	DECLARE_DATADESC();

	CSun();

	void	Activate_Impl();

	// Input handlers
	[[= ks::reflect::Input{ .name = "TurnOn", .type = FIELD_VOID } ]] void InputTurnOn( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "TurnOff", .type = FIELD_VOID } ]] void InputTurnOff( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetColor", .type = FIELD_COLOR32 } ]] void InputSetColor( inputdata_t &inputdata );

	int UpdateTransmitState_Impl();

public:
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NORMAL, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_vDirection{ this };
	
	[[= ks::reflect::Key{ .name = "material" } ]] string_t	m_strMaterial;
	[[= ks::reflect::Key{ .name = "overlaymaterial" } ]] string_t	m_strOverlayMaterial;

	[[= ks::reflect::Key{ .name = "use_angles" } ]] int		m_bUseAngles;
	[[= ks::reflect::Key{ .name = "pitch" } ]] float	m_flPitch;
	[[= ks::reflect::Key{ .name = "angle" } ]] float	m_flYaw;
	
	[[= ks::reflect::Net{ .bits = 10, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Key{ .name = "size" } ]] ks::net::var< int > m_nSize{ this };		// Size of the main core image
	[[= ks::reflect::Net{ .bits = 10, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Key{ .name = "overlaysize" } ]] ks::net::var< int > m_nOverlaySize{ this }; // Size for the glow overlay
	[[= ks::reflect::Net{ .bits = 32, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Proxy<SendProxy_Color32ToInt32, ks::reflect::WireSide::Send>{} ]] [[= ks::reflect::Key{ .name = "overlaycolor" } ]] ks::net::var< color32 > m_clrOverlay{ this };
	[[= ks::reflect::Net{ .bits = 1, .flags = SPROP_UNSIGNED } ]] ks::net::var< bool > m_bOn{ this };
	[[= ks::reflect::Net{ .bits = 32, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nMaterial{ this };
	[[= ks::reflect::Net{ .bits = 32, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_nOverlayMaterial{ this };
	[[= ks::reflect::Net{ .bits = 0, .low = 0.0f, .high = 100.0f, .flags = SPROP_NOSCALE, .wire = "HDRColorScale" } ]] [[= ks::reflect::Key{ .name = "HDRColorScale" } ]] ks::net::var< float > m_flHDRColorScale{ this };
};

class CSunlightShadowControl : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CSunlightShadowControl > m_kindStamp{ this };
public:
	~CSunlightShadowControl();
private:
	[[= ks::reflect::NetTable{ .name = "DT_SunlightShadowControl", .base = false } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CSunlightShadowControl, CBaseEntity );

	CSunlightShadowControl();

	void Spawn_Impl( void );
	using BaseClass::KeyValue_Impl;
	bool KeyValue_Impl( const char *szKeyName, const char *szValue );
	bool GetKeyValue_Impl( const char *szKeyName, char *szValue, int iMaxLen );
	int  UpdateTransmitState_Impl();

	// Inputs
	[[= ks::reflect::Input{ .name = "SetAngles", .type = FIELD_STRING } ]] void	InputSetAngles( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Enable", .type = FIELD_VOID } ]] void	InputEnable( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Disable", .type = FIELD_VOID } ]] void	InputDisable( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetTexture", .type = FIELD_STRING } ]] void	InputSetTexture( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "EnableShadows", .type = FIELD_BOOLEAN } ]] void	InputSetEnableShadows( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "LightColor", .type = FIELD_COLOR32 } ]] void	InputSetLightColor( inputdata_t &inputdata );

	int	ObjectCaps_Impl( void ) { return BaseClass::ObjectCaps_Impl() & ~FCAP_ACROSS_TRANSITION; }

	DECLARE_SERVERCLASS();
	DECLARE_DATADESC();

private:
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_NOSCALE, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_shadowDirection{ this };

	[[= ks::reflect::Net{} ]] [[= ks::reflect::Key{ .name = "enabled" } ]] ks::net::var< bool > m_bEnabled{ this };
	[[= ks::reflect::Key{ .name = "StartDisabled" } ]] bool m_bStartDisabled;

	[[= ks::reflect::Net{} ]] ks::net::string< MAX_PATH > m_TextureName{ this };
	[[= ks::reflect::Net{ .bits = 32, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Proxy<SendProxy_Color32ToInt32, ks::reflect::WireSide::Send>{} ]] ks::net::color<> m_LightColor{ this };
	[[= ks::reflect::Net{ .bits = 32 } ]] [[= ks::reflect::Key{ .name = "colortransitiontime" } ]] ks::net::var< float > m_flColorTransitionTime{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Key{ .name = "distance" } ]] [[= ks::reflect::Key{ .name = "SetDistance", .input = true } ]] ks::net::var< float > m_flSunDistance{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Key{ .name = "fov" } ]] [[= ks::reflect::Key{ .name = "SetFOV", .input = true } ]] ks::net::var< float > m_flFOV{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Key{ .name = "nearz" } ]] [[= ks::reflect::Key{ .name = "SetNearZDistance", .input = true } ]] ks::net::var< float > m_flNearZ{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Key{ .name = "northoffset" } ]] [[= ks::reflect::Key{ .name = "SetNorthOffset", .input = true } ]] ks::net::var< float > m_flNorthOffset{ this };
	[[= ks::reflect::Net{} ]] [[= ks::reflect::Key{ .name = "enableshadows" } ]] ks::net::var< bool > m_bEnableShadows{ this };
};

class CFuncTankTrain : public CFuncTrackTrain
{
	[[no_unique_address]] ks::kind_stamp< CFuncTankTrain > m_kindStamp{ this };
public:
	~CFuncTankTrain();
private:
public:
	DECLARE_CLASS( CFuncTankTrain, CFuncTrackTrain );

	void Spawn_Impl( void );

	// Filter out damage messages that don't contain blast damage (impervious to other forms of attack)
	int	OnTakeDamage_Impl( const CTakeDamageInfo &info );
	void Event_Killed_Impl( const CTakeDamageInfo &info );
	void Blocked_Impl( CBaseEntity *pOther )
	{
		// FIxme, set speed to zero?
	}
	DECLARE_DATADESC();

private:

	[[= ks::reflect::Key{ .name = "OnDeath" } ]] COutputEvent m_OnDeath;
};

class CTankTargetChange : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CTankTargetChange > m_kindStamp{ this };
public:
	~CTankTargetChange();
private:
public:
	DECLARE_CLASS( CTankTargetChange, CPointEntity );

	void Precache_Impl( void );
	void Use_Impl( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );

	DECLARE_DATADESC();

private:
	variant_t	m_newTarget;
	[[= ks::reflect::Key{ .name = "newtarget" } ]] string_t	m_newTargetName;
};

class CTankTrainAI : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CTankTrainAI > m_kindStamp{ this };
public:
	DECLARE_CLASS( CTankTrainAI, CPointEntity );

	~CTankTrainAI( void );

	void Precache_Impl( void );
	void Spawn_Impl( void );
	void Activate_Impl( void );
	void Think_Impl( void );

	int		SoundEnginePitch( void );
	void	SoundEngineStart( void );
	void	SoundEngineStop( void );
	void	SoundShutdown( void );

	CBaseEntity *FindTarget( string_t target, CBaseEntity *pActivator );

	DECLARE_DATADESC();

	// INPUTS
	[[= ks::reflect::Input{ .name = "TargetEntity", .type = FIELD_STRING } ]] void InputTargetEntity( inputdata_t &inputdata );

private:
	CHandle<CFuncTrackTrain>	m_hTrain;
	EHANDLE			m_hTargetEntity;
	int				m_soundPlaying;

	CSoundPatch		*m_soundTreads;
	CSoundPatch		*m_soundEngine;

	[[= ks::reflect::Key{ .name = "startsound" } ]] string_t		m_startSoundName;
	[[= ks::reflect::Key{ .name = "enginesound" } ]] string_t		m_engineSoundName;
	[[= ks::reflect::Key{ .name = "movementsound" } ]] string_t		m_movementSoundName;
	string_t		m_targetEntityName;
};
