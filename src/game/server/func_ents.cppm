// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2010 Valve Corporation

module;
#include "declare_class.h"
#include "eiface.h"
#include "networkvar.h"
#include "reflect.h"
#include "responserules/response_types.h"
#include "studio.h"
#include "vphysics_interface.h"
#include "baseentity.h"
#include "reflect_datamap.h"
#include "util.h"
#include "server_class.h"
#include "reflect_sendtable.h"
#include "igameevents.h"
#include "materialsystem/imaterial.h"
#include "materialsystem/imaterialvar.h"
#include "shattersurfacetypes.h"
#include "irecipientfilter.h"
#include "worldsize.h"
#include "predictable_entity.h"
#include "shareddefs.h"
#include "reflect_annotations.h"
#include "string_t.h"
module ks.server:func_ents;

import std;
import ks.tier1.closed_set;
import std.compat;
import ks.math.compressed_vector;
import ks.math.vector;
import ks.platform;
import ks.tier1.interfaces;
import ks.tier1.reflect_wirevar;
import ks.game.shareddefs;
import ks.game.gamemovement;
import ks.game.mapentities_shared;
import ks.math.vplane;
import ks.tier1.vector_ops;
import ks.core.basetypes;
import ks.core.cmdline;
import ks.core.dbg;
import ks.core.threadtools;
import ks.math.mathlib;
import ks.tier1.convar;
import ks.tier1.iconvar;
import ks.tier1.createinterface;
import ks.tier1.registry;
import ks.tier1.strtools;
import ks.core.numeric;
import ks.math.ssemath;
import ks.math.vector2d;
import ks.core.platform;
import ks.core.wchartypes;
import ks.game.func_dust_shared;
import ks.core.vprof;
import :animating;
import :breakable;
import :brush;
import :combat_character;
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

inline constexpr auto DUST_LIFETIME_NETWORK_BITS = 4;

// The entity classes of func.cpp (their members are defined there), visible to :entity_kinds.

class CAreaPortal : public CFuncAreaPortalBase
{
	[[no_unique_address]] ks::kind_stamp< CAreaPortal > m_kindStamp{ this };
public:
	~CAreaPortal();
private:
	[[= ks::reflect::KeyFrom<"m_portalNumber", ks::reflect::Key{ .name = "portalnumber" } >{} ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CAreaPortal, CFuncAreaPortalBase );

					CAreaPortal();

	void	Spawn_Impl( void );
	void	Precache_Impl( void );
	void	Use_Impl( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );
	using BaseClass::KeyValue_Impl;
	bool	KeyValue_Impl( const char *szKeyName, const char *szValue );
	int		UpdateTransmitState_Impl();

	// Input handlers
	[[= ks::reflect::Input{ .name = "Open", .type = FIELD_VOID } ]] [[= ks::reflect::Input{ .name = "TurnOff", .type = FIELD_VOID } ]] void InputOpen( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Close", .type = FIELD_VOID } ]] [[= ks::reflect::Input{ .name = "TurnOn", .type = FIELD_VOID } ]] void InputClose( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Toggle", .type = FIELD_VOID } ]] void InputToggle( inputdata_t &inputdata );

	bool	UpdateVisibility_Impl( const std::vector< Vector > &vecOrigins, float fovDistanceAdjustFactor, bool &bIsOpenOnClient );

	DECLARE_DATADESC();

private:
	bool	UpdateState( void );

	int		m_state;
};

class CPushable : public CBreakable
{
	[[no_unique_address]] ks::kind_stamp< CPushable > m_kindStamp{ this };
public:
	~CPushable();
private:
public:
	DECLARE_CLASS( CPushable, CBreakable );

	void	Spawn_Impl ( void );
	bool	CreateVPhysics_Impl( void );
	void	Use_Impl( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );

	int	ObjectCaps_Impl( void ) { return BaseClass::ObjectCaps_Impl() | FCAP_ONOFF_USE; }

	// breakables use an overridden takedamage
	int OnTakeDamage_Impl( const CTakeDamageInfo &info );
	void VPhysicsCollision_Impl( int index, gamevcollisionevent_t *pEvent );
	unsigned int PhysicsSolidMaskForEntity_Impl( void ) const { return MASK_PLAYERSOLID; }
};

class CFunc_Dust : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CFunc_Dust > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_Func_Dust", .base = false } ]]
	[[= ks::reflect::From<"m_nModelIndex", ks::reflect::Net{ .enc = ks::reflect::WireEnc::ModelIndex } >{} ]]
	[[= ks::reflect::FromTable<"m_Collision", &REFERENCE_SEND_TABLE( DT_CollisionProperty )>{} ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CFunc_Dust, CBaseEntity );
	DECLARE_SERVERCLASS();
	DECLARE_DATADESC();

					CFunc_Dust();
	~CFunc_Dust();

// CBaseEntity overrides.
public:

	void	Spawn_Impl();
	void	Activate_Impl();
	void	Precache_Impl();
	using BaseClass::KeyValue_Impl;
	bool	KeyValue_Impl( const char *szKeyName, const char *szValue );

// Input handles.
public:
	
	[[= ks::reflect::Input{ .name = "TurnOn", .type = FIELD_VOID } ]] void InputTurnOn( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "TurnOff", .type = FIELD_VOID } ]] void InputTurnOff( inputdata_t &inputdata );

// FGD properties.
public:

	[[= ks::reflect::Net{ .bits = 32, .flags = SPROP_UNSIGNED } ]]
	                              [[= ks::reflect::Proxy<SendProxy_Color32ToInt32, ks::reflect::WireSide::Send>{} ]] [[= ks::reflect::Key{ .name = "Color" } ]] ks::net::var< color32 > m_Color{ this };
	[[= ks::reflect::Net{ .bits = 12, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Key{ .name = "SpawnRate" } ]] ks::net::var< int > m_SpawnRate{ this };
	
	[[= ks::reflect::Net{ .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Key{ .name = "SizeMin" } ]] ks::net::var< float > m_flSizeMin{ this };
	[[= ks::reflect::Net{ .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Key{ .name = "SizeMax" } ]] ks::net::var< float > m_flSizeMax{ this };

	[[= ks::reflect::Net{ .bits = 12, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Key{ .name = "SpeedMax" } ]] ks::net::var< int > m_SpeedMax{ this };

	[[= ks::reflect::Net{ .bits = DUST_LIFETIME_NETWORK_BITS, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Key{ .name = "LifetimeMin" } ]] ks::net::var< int > m_LifetimeMin{ this };
	[[= ks::reflect::Net{ .bits = DUST_LIFETIME_NETWORK_BITS, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Key{ .name = "LifetimeMax" } ]] ks::net::var< int > m_LifetimeMax{ this };

	[[= ks::reflect::Net{ .bits = 16, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Key{ .name = "DistMax" } ]] ks::net::var< int > m_DistMax{ this };

	[[= ks::reflect::Net{ .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Key{ .name = "FallSpeed" } ]] ks::net::var< float > m_FallSpeed{ this };

	[[= ks::reflect::Net{} ]] [[= ks::reflect::Key{ .name = "AffectedByWind" } ]] ks::net::var< bool > m_bAffectedByWind{ this };

public:

	[[= ks::reflect::Net{ .bits = DUST_NUMFLAGS, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_DustFlags{ this };	// Combination of DUSTFLAGS_

private:	
	int			m_iAlpha;

};

class CFunc_DustMotes : public CFunc_Dust
{
	[[no_unique_address]] ks::kind_stamp< CFunc_DustMotes > m_kindStamp{ this };
public:
	~CFunc_DustMotes();
private:
	DECLARE_CLASS( CFunc_DustMotes, CFunc_Dust );
public:
					CFunc_DustMotes();
};

class CFunc_DustCloud : public CFunc_Dust
{
	[[no_unique_address]] ks::kind_stamp< CFunc_DustCloud > m_kindStamp{ this };
public:
	~CFunc_DustCloud();
private:
	DECLARE_CLASS( CFunc_DustCloud, CFunc_Dust );
public:
};

class CEnvDustPuff : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CEnvDustPuff > m_kindStamp{ this };
public:
	~CEnvDustPuff();
private:
	DECLARE_CLASS( CEnvDustPuff, CPointEntity );

public:
	
	DECLARE_DATADESC();

protected:

	// Input handlers
	[[= ks::reflect::Input{ .name = "SpawnDust", .type = FIELD_VOID } ]] void InputSpawnDust( inputdata_t &inputdata );

	[[= ks::reflect::Key{ .name = "scale" } ]] float		m_flScale;
	[[= ks::reflect::Key{ .name = "color" } ]] color32		m_rgbaColor;
};

class CFuncInstanceIoProxy : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CFuncInstanceIoProxy > m_kindStamp{ this };
public:
	~CFuncInstanceIoProxy();
private:
public:
	DECLARE_CLASS( CFuncInstanceIoProxy, CBaseEntity );

	// Input handlers
	[[= ks::reflect::Input{ .name = "OnProxyRelay1", .type = FIELD_STRING } ]] void InputProxyRelay1( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "OnProxyRelay2", .type = FIELD_STRING } ]] void InputProxyRelay2( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "OnProxyRelay3", .type = FIELD_STRING } ]] void InputProxyRelay3( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "OnProxyRelay4", .type = FIELD_STRING } ]] void InputProxyRelay4( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "OnProxyRelay5", .type = FIELD_STRING } ]] void InputProxyRelay5( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "OnProxyRelay6", .type = FIELD_STRING } ]] void InputProxyRelay6( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "OnProxyRelay7", .type = FIELD_STRING } ]] void InputProxyRelay7( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "OnProxyRelay8", .type = FIELD_STRING } ]] void InputProxyRelay8( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "OnProxyRelay9", .type = FIELD_STRING } ]] void InputProxyRelay9( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "OnProxyRelay10", .type = FIELD_STRING } ]] void InputProxyRelay10( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "OnProxyRelay11", .type = FIELD_STRING } ]] void InputProxyRelay11( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "OnProxyRelay12", .type = FIELD_STRING } ]] void InputProxyRelay12( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "OnProxyRelay13", .type = FIELD_STRING } ]] void InputProxyRelay13( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "OnProxyRelay14", .type = FIELD_STRING } ]] void InputProxyRelay14( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "OnProxyRelay15", .type = FIELD_STRING } ]] void InputProxyRelay15( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "OnProxyRelay16", .type = FIELD_STRING } ]] void InputProxyRelay16( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "OnProxyRelay17", .type = FIELD_STRING } ]] void InputProxyRelay17( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "OnProxyRelay18", .type = FIELD_STRING } ]] void InputProxyRelay18( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "OnProxyRelay19", .type = FIELD_STRING } ]] void InputProxyRelay19( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "OnProxyRelay20", .type = FIELD_STRING } ]] void InputProxyRelay20( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "OnProxyRelay21", .type = FIELD_STRING } ]] void InputProxyRelay21( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "OnProxyRelay22", .type = FIELD_STRING } ]] void InputProxyRelay22( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "OnProxyRelay23", .type = FIELD_STRING } ]] void InputProxyRelay23( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "OnProxyRelay24", .type = FIELD_STRING } ]] void InputProxyRelay24( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "OnProxyRelay25", .type = FIELD_STRING } ]] void InputProxyRelay25( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "OnProxyRelay26", .type = FIELD_STRING } ]] void InputProxyRelay26( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "OnProxyRelay27", .type = FIELD_STRING } ]] void InputProxyRelay27( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "OnProxyRelay28", .type = FIELD_STRING } ]] void InputProxyRelay28( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "OnProxyRelay29", .type = FIELD_STRING } ]] void InputProxyRelay29( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "OnProxyRelay30", .type = FIELD_STRING } ]] void InputProxyRelay30( inputdata_t &inputdata );
;

	DECLARE_DATADESC();

private:

	[[= ks::reflect::Key{ .name = "OnProxyRelay1" } ]] COutputEvent m_OnProxyRelay1;
	[[= ks::reflect::Key{ .name = "OnProxyRelay2" } ]] COutputEvent m_OnProxyRelay2;
	[[= ks::reflect::Key{ .name = "OnProxyRelay3" } ]] COutputEvent m_OnProxyRelay3;
	[[= ks::reflect::Key{ .name = "OnProxyRelay4" } ]] COutputEvent m_OnProxyRelay4;
	[[= ks::reflect::Key{ .name = "OnProxyRelay5" } ]] COutputEvent m_OnProxyRelay5;
	[[= ks::reflect::Key{ .name = "OnProxyRelay6" } ]] COutputEvent m_OnProxyRelay6;
	[[= ks::reflect::Key{ .name = "OnProxyRelay7" } ]] COutputEvent m_OnProxyRelay7;
	[[= ks::reflect::Key{ .name = "OnProxyRelay8" } ]] COutputEvent m_OnProxyRelay8;
	[[= ks::reflect::Key{ .name = "OnProxyRelay9" } ]] COutputEvent m_OnProxyRelay9;
	[[= ks::reflect::Key{ .name = "OnProxyRelay10" } ]] COutputEvent m_OnProxyRelay10;
	[[= ks::reflect::Key{ .name = "OnProxyRelay11" } ]] COutputEvent m_OnProxyRelay11;
	[[= ks::reflect::Key{ .name = "OnProxyRelay12" } ]] COutputEvent m_OnProxyRelay12;
	[[= ks::reflect::Key{ .name = "OnProxyRelay13" } ]] COutputEvent m_OnProxyRelay13;
	[[= ks::reflect::Key{ .name = "OnProxyRelay14" } ]] COutputEvent m_OnProxyRelay14;
	[[= ks::reflect::Key{ .name = "OnProxyRelay15" } ]] COutputEvent m_OnProxyRelay15;
	[[= ks::reflect::Key{ .name = "OnProxyRelay16" } ]] COutputEvent m_OnProxyRelay16;
	[[= ks::reflect::Key{ .name = "OnProxyRelay17" } ]] COutputEvent m_OnProxyRelay17;
	[[= ks::reflect::Key{ .name = "OnProxyRelay18" } ]] COutputEvent m_OnProxyRelay18;
	[[= ks::reflect::Key{ .name = "OnProxyRelay19" } ]] COutputEvent m_OnProxyRelay19;
	[[= ks::reflect::Key{ .name = "OnProxyRelay20" } ]] COutputEvent m_OnProxyRelay20;
	[[= ks::reflect::Key{ .name = "OnProxyRelay21" } ]] COutputEvent m_OnProxyRelay21;
	[[= ks::reflect::Key{ .name = "OnProxyRelay22" } ]] COutputEvent m_OnProxyRelay22;
	[[= ks::reflect::Key{ .name = "OnProxyRelay23" } ]] COutputEvent m_OnProxyRelay23;
	[[= ks::reflect::Key{ .name = "OnProxyRelay24" } ]] COutputEvent m_OnProxyRelay24;
	[[= ks::reflect::Key{ .name = "OnProxyRelay25" } ]] COutputEvent m_OnProxyRelay25;
	[[= ks::reflect::Key{ .name = "OnProxyRelay26" } ]] COutputEvent m_OnProxyRelay26;
	[[= ks::reflect::Key{ .name = "OnProxyRelay27" } ]] COutputEvent m_OnProxyRelay27;
	[[= ks::reflect::Key{ .name = "OnProxyRelay28" } ]] COutputEvent m_OnProxyRelay28;
	[[= ks::reflect::Key{ .name = "OnProxyRelay29" } ]] COutputEvent m_OnProxyRelay29;
	[[= ks::reflect::Key{ .name = "OnProxyRelay30" } ]] COutputEvent m_OnProxyRelay30;

};

class CFuncLadderEndPoint : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CFuncLadderEndPoint > m_kindStamp{ this };
public:
	~CFuncLadderEndPoint();
private:
public:
	DECLARE_CLASS( CFuncLadderEndPoint, CBaseEntity );

	void Activate_Impl();

private:
	bool		Validate();
};

class CFunc_LOD : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CFunc_LOD > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_Func_LOD" } ]]
	static constexpr bool ks_class = true;

	DECLARE_DATADESC();
	DECLARE_CLASS( CFunc_LOD, CBaseEntity );
public:
	DECLARE_SERVERCLASS();

					CFunc_LOD();
	~CFunc_LOD();

	// When the viewer is between:
	// (0 and m_fNonintrusiveDist):					the bmodel is forced to be visible
	// (m_fNonintrusiveDist and m_fDisappearDist):	the bmodel is trying to appear or disappear nonintrusively
	//												(waits until it's out of the view frustrum or until there's a lot of motion)
	// (m_fDisappearDist+):							the bmodel is forced to be invisible
	[[= ks::reflect::Net{ .bits = 16, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Key{ .name = "DisappearMinDist" } ]] ks::net::var< int > m_nDisappearMinDist{ this };
	[[= ks::reflect::Net{ .bits = 16, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Key{ .name = "DisappearMaxDist" } ]] ks::net::var< int > m_nDisappearMaxDist{ this };

// CBaseEntity overrides.
public:

	void	Spawn_Impl();
	bool			CreateVPhysics_Impl();
	void	Activate_Impl();
	using BaseClass::KeyValue_Impl;
	bool	KeyValue_Impl( const char *szKeyName, const char *szValue );
};

class CFuncOccluder : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CFuncOccluder > m_kindStamp{ this };
public:
	~CFuncOccluder();
private:
	[[= ks::reflect::NetTable{ .name = "DT_FuncOccluder", .base = false } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CFuncOccluder, CBaseEntity );

					CFuncOccluder();

	void	Spawn_Impl( void );
	int		UpdateTransmitState_Impl( void );

	// Input handlers
	[[= ks::reflect::Input{ .name = "Activate", .type = FIELD_VOID } ]] void InputActivate( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Deactivate", .type = FIELD_VOID } ]] void InputDeactivate( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Toggle", .type = FIELD_VOID } ]] void InputToggle( inputdata_t &inputdata );

	DECLARE_DATADESC();
	DECLARE_SERVERCLASS();

private:
	[[= ks::reflect::Net{} ]] [[= ks::reflect::Key{ .name = "StartActive" } ]] ks::net::var< bool > m_bActive{ this };
	[[= ks::reflect::Net{ .bits = 10, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Key{ .name = "occludernumber" } ]] ks::net::var< int > m_nOccluderIndex{ this };
};

class CFuncReflectiveGlass : public CFuncBrush
{
	[[no_unique_address]] ks::kind_stamp< CFuncReflectiveGlass > m_kindStamp{ this };
public:
	~CFuncReflectiveGlass();
private:
	[[= ks::reflect::NetTable{ .name = "DT_FuncReflectiveGlass" } ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CFuncReflectiveGlass, CFuncBrush );
	DECLARE_SERVERCLASS();
};

class CFuncSmokeVolume : public CBaseParticleEntity
{
	[[no_unique_address]] ks::kind_stamp< CFuncSmokeVolume > m_kindStamp{ this };
public:
	~CFuncSmokeVolume();
private:
	[[= ks::reflect::NetTable{ .name = "DT_FuncSmokeVolume" } ]]
	[[= ks::reflect::From<"m_spawnflags", ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED }>{} ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CFuncSmokeVolume, CBaseParticleEntity );
	DECLARE_SERVERCLASS();
	DECLARE_DATADESC();

	CFuncSmokeVolume();
	void Spawn_Impl();
	void Activate_Impl( void );

	// Set the times it fades out at.
	void SetDensity( float density );

private:
	[[= ks::reflect::Net{ .bits = 32, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Proxy<SendProxy_Color32ToInt32, ks::reflect::WireSide::Send>{} ]] [[= ks::reflect::Key{ .name = "Color1" } ]] ks::net::var< color32 > m_Color1{ this };
	[[= ks::reflect::Net{ .bits = 32, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Proxy<SendProxy_Color32ToInt32, ks::reflect::WireSide::Send>{} ]] [[= ks::reflect::Key{ .name = "Color2" } ]] ks::net::var< color32 > m_Color2{ this };
	[[= ks::reflect::Net{} ]] ks::net::string< 255 > m_MaterialName{ this };
	[[= ks::reflect::Key{ .name = "Material" } ]] string_t m_String_tMaterialName;
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Key{ .name = "ParticleDrawWidth" } ]] ks::net::var< float > m_ParticleDrawWidth{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Key{ .name = "ParticleSpacingDistance" } ]] ks::net::var< float > m_ParticleSpacingDistance{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Key{ .name = "DensityRampSpeed" } ]] ks::net::var< float > m_DensityRampSpeed{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Key{ .name = "RotationSpeed" } ]] [[= ks::reflect::Key{ .name = "SetRotationSpeed", .input = true } ]] ks::net::var< float > m_RotationSpeed{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Key{ .name = "MovementSpeed" } ]] [[= ks::reflect::Key{ .name = "SetMovementSpeed", .input = true } ]] ks::net::var< float > m_MovementSpeed{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Key{ .name = "Density" } ]] [[= ks::reflect::Key{ .name = "SetDensity", .input = true } ]] ks::net::var< float > m_Density{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Key{ .name = "MaxDrawDistance" } ]] ks::net::var< float > m_maxDrawDistance{ this };
};

class CTEDust : public CTEParticleSystem
{
	[[= ks::reflect::NetTable{ .name = "DT_TEDust" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTEDust, CTEParticleSystem );
	DECLARE_SERVERCLASS_NONVIRTUAL();

					CTEDust( const char *name );
	~CTEDust( void );

	void	Test( const Vector& current_origin, const QAngle& current_angles ) { };
	
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD } ]] ks::net::var< float > m_flSize{ this };
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD } ]] ks::net::var< float > m_flSpeed{ this };
	[[= ks::reflect::Net{ .bits = 4, .low = -1.0f, .high = 1.0f, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_vecDirection{ this };
};
