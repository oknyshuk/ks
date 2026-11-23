// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2009 Valve Corporation

module;
#include "eiface.h"
#include "igameevents.h"
#include "ihltv.h"
#include "networkvar.h"
#include "shareddefs.h"
#include "datacache/imdlcache.h"
#include "declare_class.h"
#include "reflect.h"
#include "responserules/response_types.h"
#include "studio.h"
#include "vphysics_interface.h"
#include "baseentity.h"
#include "reflect_datamap.h"
#include "util.h"
#include "server_class.h"
#include "reflect_sendtable.h"
#include "vphysics/constraints.h"
#include "vscript/ivscript.h"
module ks.server:hltvdirector_ents;

import std;
import ks.tier1.closed_set;
import ks.core.dbg;
import ks.core.random;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.ssemath;
import ks.math.vector;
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
import ks.math.ssequaternion;
import ks.core.basetypes;
import ks.math.transform;
import ks.math.vmatrix;
import ks.core.color;
import ks.core.platform;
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

IPhysicsObject *FindPhysicsObjectByNameOrWorld( string_t name, CBaseEntity *pErrorEntity );

inline constexpr auto LIGHTGLOW_MAXDIST_BITS = 16;

inline constexpr auto LIGHTGLOW_MAXDIST_MAX_VALUE = ((1 << LIGHTGLOW_MAXDIST_BITS)-1);

inline constexpr auto LIGHTGLOW_OUTERMAXDIST_BITS = 16;

inline constexpr auto LIGHTGLOW_OUTERMAXDIST_MAX_VALUE = ((1 << LIGHTGLOW_OUTERMAXDIST_BITS)-1);

inline constexpr auto MAX_LOGIC_BRANCH_NAMES = 16;

inline constexpr auto MAX_LOGIC_CASES = 16;

inline constexpr auto MAX_SCRIPT_GROUP = 16;

inline constexpr auto MS_MAX_TARGETS = 32;

enum navproperties_t
{
	NAV_IGNORE = 1<<0,
};

// The entity classes of hltvdirector.cpp (their members are defined there), visible to :entity_kinds.

class CInfoCameraLink : public CLogicalEntity
{
	[[no_unique_address]] ks::kind_stamp< CInfoCameraLink > m_kindStamp{ this };
	DECLARE_CLASS( CInfoCameraLink, CLogicalEntity );
 	DECLARE_DATADESC();

public:
	CInfoCameraLink();
	~CInfoCameraLink();

	void Activate_Impl();

private:
	[[= ks::reflect::Input{ .name = "SetCamera", .type = FIELD_STRING } ]] void InputSetCamera(inputdata_t &inputdata);
	void InputSetTargetEntity(inputdata_t &inputdata);
	void SetCameraByName(const char *szName);

	CHandle<CPointCamera> m_hCamera;
	EHANDLE m_hTargetEntity;
	[[= ks::reflect::Key{ .name = "PointCamera" } ]] string_t m_strPointCamera;

	friend CBaseEntity *CreateInfoCameraLink( CBaseEntity *pTarget, CPointCamera *pCamera );
	friend void PointCameraSetupVisibility( CBaseEntity *pPlayer, int area, unsigned char *pvs, int pvssize );
};

class CInfoOverlayAccessor : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CInfoOverlayAccessor > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	CInfoOverlayAccessor();
private:
public:
	~CInfoOverlayAccessor();
private:
	[[= ks::reflect::NetTable{ .name = "DT_InfoOverlayAccessor", .base = false } ]]
	[[= ks::reflect::From<"m_iTextureFrameIndex", ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED }>{} ]]
	static constexpr bool ks_class = true;

public:

	DECLARE_CLASS( CInfoOverlayAccessor, CPointEntity );

	int  	UpdateTransmitState_Impl();

	DECLARE_SERVERCLASS();
	DECLARE_DATADESC();

private:

	[[= ks::reflect::Net{ .bits = 32, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Key{ .name = "OverlayID" } ]] ks::net::var< int > m_iOverlayID{ this };
};

class CInfoIntermission:public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CInfoIntermission > m_kindStamp{ this };
public:
	~CInfoIntermission();
private:
public:
	DECLARE_CLASS( CInfoIntermission, CPointEntity );

	void Spawn_Impl( void );
	void Think_Impl( void );
};

class CWorldItem : public CBaseAnimating
{
	[[no_unique_address]] ks::kind_stamp< CWorldItem > m_kindStamp{ this };
public:
	~CWorldItem();
private:
public:
	DECLARE_CLASS( CWorldItem, CBaseAnimating );

	using BaseClass::KeyValue_Impl;
	bool	KeyValue_Impl( const char *szKeyName, const char *szValue ); 
	void	Spawn_Impl( void );

	int		m_iType;
};

class CLightGlow : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CLightGlow > m_kindStamp{ this };
public:
	~CLightGlow();
private:
	[[= ks::reflect::NetTable{ .name = "DT_LightGlow", .base = false } ]]
	[[= ks::reflect::From<"m_clrRender", ks::reflect::Net{ .bits = 32, .flags = SPROP_UNSIGNED }, SendProxy_Color32ToInt32>{} ]]
	[[= ks::reflect::From<"m_spawnflags", ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED }>{} ]]
	[[= ks::reflect::From<"m_vecOrigin", ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD, .enc = ks::reflect::WireEnc::Vector }>{} ]]
	[[= ks::reflect::From<"m_angRotation", ks::reflect::Net{ .bits = 13, .enc = ks::reflect::WireEnc::QAngles }, SendProxy_Angles>{} ]]
	[[= ks::reflect::From<"m_hMoveParent", ks::reflect::Net{ .wire = "moveparent" }>{} ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CLightGlow, CBaseEntity );
	DECLARE_SERVERCLASS();
	DECLARE_DATADESC();

					CLightGlow();
					
	void	Spawn_Impl( void );
	void	Activate_Impl( void );
	int		UpdateTransmitState_Impl( void );

	[[= ks::reflect::Input{ .name = "Color", .type = FIELD_COLOR32 } ]] void InputColor(inputdata_t &data);

public:
	[[= ks::reflect::Net{ .bits = 16, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Key{ .name = "HorizontalGlowSize" } ]] ks::net::var< int > m_nHorizontalSize{ this };
	[[= ks::reflect::Net{ .bits = 16, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Key{ .name = "VerticalGlowSize" } ]] ks::net::var< int > m_nVerticalSize{ this };
	[[= ks::reflect::Net{ .bits = 16, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Key{ .name = "MinDist" } ]] ks::net::var< int > m_nMinDist{ this };
	[[= ks::reflect::Net{ .bits = LIGHTGLOW_MAXDIST_BITS, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Key{ .name = "MaxDist" } ]] ks::net::var< int > m_nMaxDist{ this };
	[[= ks::reflect::Net{ .bits = LIGHTGLOW_OUTERMAXDIST_BITS, .flags = SPROP_UNSIGNED } ]] [[= ks::reflect::Key{ .name = "OuterMaxDist" } ]] ks::net::var< int > m_nOuterMaxDist{ this };

	[[= ks::reflect::Net{ .bits = 6, .low = 0.0f, .high = 64.0f, .flags = SPROP_ROUNDUP } ]] [[= ks::reflect::Key{ .name = "GlowProxySize" } ]] ks::net::var< float > m_flGlowProxySize{ this };
	[[= ks::reflect::Net{ .bits = 0, .low = 0.0f, .high = 100.0f, .flags = SPROP_NOSCALE, .wire = "HDRColorScale" } ]] [[= ks::reflect::Key{ .name = "HDRColorScale" } ]] ks::net::var< float > m_flHDRColorScale{ this };
};

class CEnvLight : public CLight
{
	[[no_unique_address]] ks::kind_stamp< CEnvLight > m_kindStamp{ this };
public:
	~CEnvLight();
private:
public:
	DECLARE_CLASS( CEnvLight, CLight );

	using BaseClass::KeyValue_Impl;
	bool	KeyValue_Impl( const char *szKeyName, const char *szValue ); 
	void	Spawn_Impl( void );
};

class CLogicMeasureMovement : public CLogicalEntity
{
	[[no_unique_address]] ks::kind_stamp< CLogicMeasureMovement > m_kindStamp{ this };
public:
	~CLogicMeasureMovement();
private:
	DECLARE_DATADESC();
	DECLARE_CLASS( CLogicMeasureMovement, CLogicalEntity );

public:
	void Activate_Impl();

private:
	void SetMeasureTarget( const char *pName );
	void SetMeasureReference( const char *pName );
	void SetTarget( const char *pName );
	void SetTargetReference( const char *pName );

	[[= ks::reflect::Input{ .name = "SetMeasureTarget", .type = FIELD_STRING } ]] void InputSetMeasureTarget( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetMeasureReference", .type = FIELD_STRING } ]] void InputSetMeasureReference( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetTarget", .type = FIELD_STRING } ]] void InputSetTarget( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetTargetReference", .type = FIELD_STRING } ]] void InputSetTargetReference( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetTargetScale", .type = FIELD_FLOAT } ]] void InputSetTargetScale( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Enable", .type = FIELD_VOID } ]] void InputEnable( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Disable", .type = FIELD_VOID } ]] void InputDisable( inputdata_t &inputdata );

	void MeasureThink();

private:
	enum
	{
		MEASURE_POSITION = 0,
		MEASURE_EYE_POSITION,
	};

	[[= ks::reflect::Key{ .name = "MeasureTarget" } ]] string_t m_strMeasureTarget;
	[[= ks::reflect::Key{ .name = "MeasureReference" } ]] string_t m_strMeasureReference;
	[[= ks::reflect::Key{ .name = "TargetReference" } ]] string_t m_strTargetReference;

	EHANDLE m_hMeasureTarget;
	EHANDLE m_hMeasureReference;
	EHANDLE m_hTarget;
	EHANDLE m_hTargetReference;

	[[= ks::reflect::Key{ .name = "TargetScale" } ]] float m_flScale;
	[[= ks::reflect::Key{ .name = "MeasureType" } ]] int m_nMeasureType;
};

class CLogicNavigation : public CLogicalEntity
{
	[[no_unique_address]] ks::kind_stamp< CLogicNavigation > m_kindStamp{ this };
public:
	~CLogicNavigation();
private:
	DECLARE_CLASS( CLogicNavigation, CLogicalEntity );

	public: using BaseClass::KeyValue_Impl;
	bool KeyValue_Impl( const char *szKeyName, const char *szValue );
	private:
	public: void Activate_Impl( void );
	private:

private:
	public: void UpdateOnRemove_Impl();
	private:

	void OnEntitySpawned( CBaseEntity *pEntity );

	// Inputs
	[[= ks::reflect::Input{ .name = "TurnOn", .type = FIELD_VOID } ]] void InputTurnOn( inputdata_t &inputdata ) { TurnOn(); }
	[[= ks::reflect::Input{ .name = "TurnOff", .type = FIELD_VOID } ]] void InputTurnOff( inputdata_t &inputdata ) { TurnOff(); }
	[[= ks::reflect::Input{ .name = "Toggle", .type = FIELD_VOID } ]] void InputToggle( inputdata_t &inputdata ) 
	{ 
		if ( m_isOn )
			TurnOff();
		else
			TurnOn();
	}

	void TurnOn();
	void TurnOff();
	void UpdateProperty();

	DECLARE_DATADESC();

	bool				m_isOn;
	navproperties_t		m_navProperty;
};

class CLogicPlayMovie : public CLogicalEntity
{
	[[no_unique_address]] ks::kind_stamp< CLogicPlayMovie > m_kindStamp{ this };
public:
	DECLARE_CLASS( CLogicPlayMovie, CLogicalEntity );
	DECLARE_DATADESC();

	CLogicPlayMovie( void ) { }
	~CLogicPlayMovie( void ) { }

	void Precache_Impl( void );
	void Spawn_Impl( void );
	
private:

	[[= ks::reflect::Input{ .name = "PlayMovie", .type = FIELD_VOID } ]] void		InputPlayMovie( inputdata_t &data );
	[[= ks::reflect::Input{ .name = "PlayMovieForAllPlayers", .type = FIELD_VOID } ]] void		InputPlayMovieForAllPlayers( inputdata_t &data );
	[[= ks::reflect::Input{ .name = "PlayLevelTransitionMovie", .type = FIELD_VOID } ]] void		InputPlayLevelTransitionMovie( inputdata_t &data );
	[[= ks::reflect::Input{ .name = "FadeAllMovies", .type = FIELD_VOID } ]] void		InputFadeAllMovies( inputdata_t &data );
	[[= ks::reflect::Input{ .name = "__MovieFinished", .type = FIELD_VOID } ]] void		InputMovieFinished( inputdata_t &data );

	[[= ks::reflect::Key{ .name = "MovieFilename" } ]] string_t	m_strMovieFilename;
	[[= ks::reflect::Key{ .name = "allowskip" } ]] bool		m_bAllowUserSkip;
	[[= ks::reflect::Key{ .name = "loopvideo" } ]] bool		m_bLoopVideo;
	[[= ks::reflect::Key{ .name = "fadeintime" } ]] float		m_bFadeInTime;

	[[= ks::reflect::Key{ .name = "OnPlaybackFinished" } ]] COutputEvent	m_OnPlaybackFinished;
};

class CLogicAuto : public CBaseEntity, public CGameEventListener
{
	[[no_unique_address]] ks::kind_stamp< CLogicAuto > m_kindStamp{ this };
public:
	~CLogicAuto();
private:
public:
	DECLARE_CLASS( CLogicAuto, CBaseEntity );

	void Activate_Impl(void);
	void Think_Impl(void);

	int ObjectCaps_Impl(void) { return BaseClass::ObjectCaps_Impl() & ~FCAP_ACROSS_TRANSITION; }

	void FireGameEvent( IGameEvent *event );					// incoming event processing

	DECLARE_DATADESC();

private:

	// fired no matter why the map loaded
	[[= ks::reflect::Key{ .name = "OnMapSpawn" } ]] COutputEvent m_OnMapSpawn;

	// fired for specified types of map loads
	[[= ks::reflect::Key{ .name = "OnNewGame" } ]] COutputEvent m_OnNewGame;
	[[= ks::reflect::Key{ .name = "OnLoadGame" } ]] COutputEvent m_OnLoadGame;
	[[= ks::reflect::Key{ .name = "OnMapTransition" } ]] COutputEvent m_OnMapTransition;
	[[= ks::reflect::Key{ .name = "OnBackgroundMap" } ]] COutputEvent m_OnBackgroundMap;
	[[= ks::reflect::Key{ .name = "OnMultiNewMap" } ]] COutputEvent m_OnMultiNewMap;
	[[= ks::reflect::Key{ .name = "OnMultiNewRound" } ]] COutputEvent m_OnMultiNewRound;

	[[= ks::reflect::Key{ .name = "globalstate" } ]] string_t m_globalstate;
};

class CLogicScript : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CLogicScript > m_kindStamp{ this };
public:
	~CLogicScript();
private:
public:
	DECLARE_CLASS( CLogicScript, CPointEntity );
	DECLARE_DATADESC();

	void RunVScripts_Impl()
	{
		/*
			EntityGroup <- [];
			function __AppendToScriptGroup( name ) 
			{
				if ( name.len() == 0 ) 
				{ 
					EntityGroup.append( null ); 
				} 
				else
				{ 
					local ent = Entities.FindByName( null, name );
					EntityGroup.append( ent );
					if ( ent != 0 )
					{
						ent.ValidateScriptScope();
						ent.GetScriptScope().EntityGroup <- EntityGroup;
					}
				}
			}
		*/

 		static const char szAddCode[] =
		{
			0x45,0x6e,0x74,0x69,0x74,0x79,0x47,0x72,0x6f,0x75,0x70,0x20,0x3c,0x2d,0x20,0x5b,0x5d,0x3b,0x0d,0x0a,
			0x66,0x75,0x6e,0x63,0x74,0x69,0x6f,0x6e,0x20,0x5f,0x5f,0x41,0x70,0x70,0x65,0x6e,0x64,0x54,0x6f,0x53,
			0x63,0x72,0x69,0x70,0x74,0x47,0x72,0x6f,0x75,0x70,0x28,0x20,0x6e,0x61,0x6d,0x65,0x20,0x29,0x20,0x0d,
			0x0a,0x7b,0x0d,0x0a,0x09,0x69,0x66,0x20,0x28,0x20,0x6e,0x61,0x6d,0x65,0x2e,0x6c,0x65,0x6e,0x28,0x29,
			0x20,0x3d,0x3d,0x20,0x30,0x20,0x29,0x20,0x0d,0x0a,0x09,0x7b,0x20,0x0d,0x0a,0x09,0x09,0x45,0x6e,0x74,
			0x69,0x74,0x79,0x47,0x72,0x6f,0x75,0x70,0x2e,0x61,0x70,0x70,0x65,0x6e,0x64,0x28,0x20,0x6e,0x75,0x6c,
			0x6c,0x20,0x29,0x3b,0x20,0x0d,0x0a,0x09,0x7d,0x20,0x0d,0x0a,0x09,0x65,0x6c,0x73,0x65,0x0d,0x0a,0x09,
			0x7b,0x20,0x0d,0x0a,0x09,0x09,0x6c,0x6f,0x63,0x61,0x6c,0x20,0x65,0x6e,0x74,0x20,0x3d,0x20,0x45,0x6e,
			0x74,0x69,0x74,0x69,0x65,0x73,0x2e,0x46,0x69,0x6e,0x64,0x42,0x79,0x4e,0x61,0x6d,0x65,0x28,0x20,0x6e,
			0x75,0x6c,0x6c,0x2c,0x20,0x6e,0x61,0x6d,0x65,0x20,0x29,0x3b,0x0d,0x0a,0x09,0x09,0x45,0x6e,0x74,0x69,
			0x74,0x79,0x47,0x72,0x6f,0x75,0x70,0x2e,0x61,0x70,0x70,0x65,0x6e,0x64,0x28,0x20,0x65,0x6e,0x74,0x20,
			0x29,0x3b,0x0d,0x0a,0x09,0x09,0x69,0x66,0x20,0x28,0x20,0x65,0x6e,0x74,0x20,0x21,0x3d,0x20,0x6e,0x75,
			0x6c,0x6c,0x20,0x29,0x0d,0x0a,0x09,0x09,0x7b,0x0d,0x0a,0x09,0x09,0x09,0x65,0x6e,0x74,0x2e,0x56,0x61,
			0x6c,0x69,0x64,0x61,0x74,0x65,0x53,0x63,0x72,0x69,0x70,0x74,0x53,0x63,0x6f,0x70,0x65,0x28,0x29,0x3b,
			0x0d,0x0a,0x09,0x09,0x09,0x65,0x6e,0x74,0x2e,0x47,0x65,0x74,0x53,0x63,0x72,0x69,0x70,0x74,0x53,0x63,
			0x6f,0x70,0x65,0x28,0x29,0x2e,0x45,0x6e,0x74,0x69,0x74,0x79,0x47,0x72,0x6f,0x75,0x70,0x20,0x3c,0x2d,
			0x20,0x45,0x6e,0x74,0x69,0x74,0x79,0x47,0x72,0x6f,0x75,0x70,0x3b,0x0d,0x0a,0x09,0x09,0x7d,0x0d,0x0a,
			0x09,0x7d,0x0d,0x0a,0x7d,0x0d,0x0a,0x00
		};

		int iLastMember;
		for ( iLastMember = MAX_SCRIPT_GROUP - 1; iLastMember >= 0; iLastMember-- )
		{
			if ( m_iszGroupMembers[iLastMember] != NULL_STRING )
			{
				break;
			}
		}

		if ( iLastMember >= 0 )
		{
			HSCRIPT hAddScript = g_pScriptVM->CompileScript( szAddCode );
			if ( hAddScript )
			{
				ValidateScriptScope();
				m_ScriptScope.Run( hAddScript );
				HSCRIPT hAddFunc = m_ScriptScope.LookupFunction( "__AppendToScriptGroup" );
				if ( hAddFunc )
				{
					for ( int i = 0; i <= iLastMember; i++ )
					{
						m_ScriptScope.Call( hAddFunc, nullptr, STRING(m_iszGroupMembers[i]) );
					}
					g_pScriptVM->ReleaseFunction( hAddFunc );
					m_ScriptScope.ClearValue( "__AppendToScriptGroup" );
				}

				g_pScriptVM->ReleaseScript( hAddScript );
			}
		}
		BaseClass::RunVScripts_Impl();
	}

	[[= ks::reflect::Key{ .name = "Group16", .index = 15 } ]] [[= ks::reflect::Key{ .name = "Group14", .index = 14 } ]] [[= ks::reflect::Key{ .name = "Group13", .index = 13 } ]] [[= ks::reflect::Key{ .name = "Group12", .index = 12 } ]] [[= ks::reflect::Key{ .name = "Group11", .index = 11 } ]] [[= ks::reflect::Key{ .name = "Group10", .index = 10 } ]] [[= ks::reflect::Key{ .name = "Group09", .index = 9 } ]] [[= ks::reflect::Key{ .name = "Group08", .index = 8 } ]] [[= ks::reflect::Key{ .name = "Group07", .index = 7 } ]] [[= ks::reflect::Key{ .name = "Group06", .index = 6 } ]] [[= ks::reflect::Key{ .name = "Group05", .index = 5 } ]] [[= ks::reflect::Key{ .name = "Group04", .index = 4 } ]] [[= ks::reflect::Key{ .name = "Group03", .index = 3 } ]] [[= ks::reflect::Key{ .name = "Group02", .index = 2 } ]] [[= ks::reflect::Key{ .name = "Group01", .index = 1 } ]] [[= ks::reflect::Key{ .name = "Group00", .index = 0 } ]] string_t m_iszGroupMembers[MAX_SCRIPT_GROUP];

};

class CLogicCompareInteger : public CLogicalEntity
{
	[[no_unique_address]] ks::kind_stamp< CLogicCompareInteger > m_kindStamp{ this };
public:
	~CLogicCompareInteger();
private:
public:
	DECLARE_CLASS( CLogicCompareInteger, CLogicalEntity );

	// outputs
	[[= ks::reflect::Key{ .name = "OnEqual" } ]] COutputEvent m_OnEqual;
	[[= ks::reflect::Key{ .name = "OnNotEqual" } ]] COutputEvent m_OnNotEqual;

	// data
	[[= ks::reflect::Key{ .name = "IntegerValue" } ]] int m_iIntegerValue;
	[[= ks::reflect::Key{ .name = "ShouldComparetoValue" } ]] int m_iShouldCompareToValue;

	DECLARE_DATADESC();

	CMultiInputVar m_AllIntCompares;

	// Input handlers
	[[= ks::reflect::Input{ .name = "InputValue", .type = FIELD_INPUT } ]] void InputValue( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "CompareValues", .type = FIELD_INPUT } ]] void InputCompareValues( inputdata_t &inputdata );
};

class CLogicRegisterActivator : public CLogicalEntity
{
	[[no_unique_address]] ks::kind_stamp< CLogicRegisterActivator > m_kindStamp{ this };
public:
	~CLogicRegisterActivator();
private:
public:
	DECLARE_CLASS( CLogicRegisterActivator, CLogicalEntity );

	CLogicRegisterActivator();

	// Input handlers
	[[= ks::reflect::Input{ .name = "Enable", .type = FIELD_VOID } ]] void InputEnable( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Disable", .type = FIELD_VOID } ]] void InputDisable( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Toggle", .type = FIELD_VOID } ]] void InputToggle( inputdata_t &inputdata );

	[[= ks::reflect::Input{ .name = "RegisterEntity", .type = FIELD_STRING } ]] void InputRegisterEntity( inputdata_t &inputdata );

	[[= ks::reflect::Input{ .name = "FireRegisteredAsActivator1", .type = FIELD_VOID } ]] void InputFireRegisteredAsActivator1( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "FireRegisteredAsActivator2", .type = FIELD_VOID } ]] void InputFireRegisteredAsActivator2( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "FireRegisteredAsActivator3", .type = FIELD_VOID } ]] void InputFireRegisteredAsActivator3( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "FireRegisteredAsActivator4", .type = FIELD_VOID } ]] void InputFireRegisteredAsActivator4( inputdata_t &inputdata );

	DECLARE_DATADESC();

	// Outputs
	[[= ks::reflect::Key{ .name = "OnRegisteredActivate1" } ]] COutputEvent m_OnRegisteredActivate1;
	[[= ks::reflect::Key{ .name = "OnRegisteredActivate2" } ]] COutputEvent m_OnRegisteredActivate2;
	[[= ks::reflect::Key{ .name = "OnRegisteredActivate3" } ]] COutputEvent m_OnRegisteredActivate3;
	[[= ks::reflect::Key{ .name = "OnRegisteredActivate4" } ]] COutputEvent m_OnRegisteredActivate4;
	
private:

	[[= ks::reflect::Key{ .name = "StartDisabled" } ]] bool m_bDisabled;
	EHANDLE	m_hRegisteredEntity;
};

class CTimerEntity : public CLogicalEntity
{
	[[no_unique_address]] ks::kind_stamp< CTimerEntity > m_kindStamp{ this };
public:
	~CTimerEntity();
private:
public:
	DECLARE_CLASS( CTimerEntity, CLogicalEntity );

	void Spawn_Impl( void );
	void Think_Impl( void );

	void Toggle( void );
	void Enable( void );
	void Disable( void );
	void FireTimer( void );

	int DrawDebugTextOverlays_Impl(void);

	// outputs
	[[= ks::reflect::Key{ .name = "OnTimer" } ]] COutputEvent m_OnTimer;
	[[= ks::reflect::Key{ .name = "OnTimerHigh" } ]] COutputEvent m_OnTimerHigh;
	[[= ks::reflect::Key{ .name = "OnTimerLow" } ]] COutputEvent m_OnTimerLow;

	// inputs
	[[= ks::reflect::Input{ .name = "Toggle", .type = FIELD_VOID } ]] void InputToggle( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Enable", .type = FIELD_VOID } ]] void InputEnable( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Disable", .type = FIELD_VOID } ]] void InputDisable( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "FireTimer", .type = FIELD_VOID } ]] void InputFireTimer( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "RefireTime", .type = FIELD_FLOAT } ]] void InputRefireTime( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "ResetTimer", .type = FIELD_VOID } ]] void InputResetTimer( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "AddToTimer", .type = FIELD_FLOAT } ]] void InputAddToTimer( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SubtractFromTimer", .type = FIELD_FLOAT } ]] void InputSubtractFromTimer( inputdata_t &inputdata );

	[[= ks::reflect::Key{ .name = "StartDisabled" } ]] int m_iDisabled;
	[[= ks::reflect::Key{ .name = "RefireTime" } ]] float m_flRefireTime;
	bool m_bUpDownState;
	[[= ks::reflect::Key{ .name = "UseRandomTime", .input = true } ]] int m_iUseRandomTime;
	[[= ks::reflect::Key{ .name = "LowerRandomBound", .input = true } ]] float m_flLowerRandomBound;
	[[= ks::reflect::Key{ .name = "UpperRandomBound", .input = true } ]] float m_flUpperRandomBound;

	// methods
	void ResetTimer( void );
	
	DECLARE_DATADESC();
};

class CLogicLineToEntity : public CLogicalEntity
{
	[[no_unique_address]] ks::kind_stamp< CLogicLineToEntity > m_kindStamp{ this };
public:
	~CLogicLineToEntity();
private:
public:
	DECLARE_CLASS( CLogicLineToEntity, CLogicalEntity );

	void Activate_Impl(void);
	void Spawn_Impl( void );
	void Think_Impl( void );

	// outputs
	[[= ks::reflect::Key{ .name = "Line" } ]] COutputVector m_Line;

	DECLARE_DATADESC();

private:
	[[= ks::reflect::Key{ .name = "source" } ]] string_t m_SourceName;
	EHANDLE	m_StartEntity;
	EHANDLE m_EndEntity;
};

class CMathRemap : public CLogicalEntity
{
	[[no_unique_address]] ks::kind_stamp< CMathRemap > m_kindStamp{ this };
public:
	~CMathRemap();
private:
public:

	DECLARE_CLASS( CMathRemap, CLogicalEntity );

	void Spawn_Impl(void);

	// Keys
	[[= ks::reflect::Key{ .name = "in1" } ]] float m_flInMin;
	[[= ks::reflect::Key{ .name = "in2" } ]] float m_flInMax;
	[[= ks::reflect::Key{ .name = "out1" } ]] float m_flOut1;		// Output value when input is m_fInMin
	[[= ks::reflect::Key{ .name = "out2" } ]] float m_flOut2;		// Output value when input is m_fInMax

	bool  m_bEnabled;

	// Inputs
	[[= ks::reflect::Input{ .name = "InValue", .type = FIELD_FLOAT } ]] void InputValue( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Enable", .type = FIELD_VOID } ]] void InputEnable( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Disable", .type = FIELD_VOID } ]] void InputDisable( inputdata_t &inputdata );

	// Outputs
	[[= ks::reflect::Key{ .name = "OutValue" } ]] COutputFloat m_OutValue;

	DECLARE_DATADESC();
};

class CMathColorBlend : public CLogicalEntity
{
	[[no_unique_address]] ks::kind_stamp< CMathColorBlend > m_kindStamp{ this };
public:
	~CMathColorBlend();
private:
public:

	DECLARE_CLASS( CMathColorBlend, CLogicalEntity );

	void Spawn_Impl(void);

	// Keys
	[[= ks::reflect::Key{ .name = "inmin" } ]] float m_flInMin;
	[[= ks::reflect::Key{ .name = "inmax" } ]] float m_flInMax;
	[[= ks::reflect::Key{ .name = "colormin" } ]] color32 m_OutColor1;		// Output color when input is m_fInMin
	[[= ks::reflect::Key{ .name = "colormax" } ]] color32 m_OutColor2;		// Output color when input is m_fInMax

	// Inputs
	[[= ks::reflect::Input{ .name = "InValue", .type = FIELD_FLOAT } ]] void InputValue( inputdata_t &inputdata );

	// Outputs
	[[= ks::reflect::Key{ .name = "OutColor" } ]] COutputColor32 m_OutValue;

	DECLARE_DATADESC();
};

class CEnvGlobal : public CLogicalEntity
{
	[[no_unique_address]] ks::kind_stamp< CEnvGlobal > m_kindStamp{ this };
public:
	~CEnvGlobal();
private:
public:
	DECLARE_CLASS( CEnvGlobal, CLogicalEntity );

	void Spawn_Impl( void );

	// Input handlers
	[[= ks::reflect::Input{ .name = "TurnOn", .type = FIELD_VOID } ]] void InputTurnOn( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "TurnOff", .type = FIELD_VOID } ]] void InputTurnOff( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Remove", .type = FIELD_VOID } ]] void InputRemove( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Toggle", .type = FIELD_VOID } ]] void InputToggle( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetCounter", .type = FIELD_INTEGER } ]] void InputSetCounter( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "AddToCounter", .type = FIELD_INTEGER } ]] void InputAddToCounter( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "GetCounter", .type = FIELD_VOID } ]] void InputGetCounter( inputdata_t &inputdata );

	int DrawDebugTextOverlays_Impl(void);

	DECLARE_DATADESC();

	[[= ks::reflect::Key{ .name = "Counter" } ]] COutputInt m_outCounter;
		
	[[= ks::reflect::Key{ .name = "globalstate" } ]] string_t	m_globalstate;
	int			m_triggermode;
	[[= ks::reflect::Key{ .name = "initialstate" } ]] int			m_initialstate;
	[[= ks::reflect::Key{ .name = "counter" } ]] int			m_counter;			// A counter value associated with this global.
};

class CMultiSource : public CLogicalEntity
{
	[[no_unique_address]] ks::kind_stamp< CMultiSource > m_kindStamp{ this };
public:
	~CMultiSource();
private:
public:
	DECLARE_CLASS( CMultiSource, CLogicalEntity );

	void Spawn_Impl( );
	using BaseClass::KeyValue_Impl;
	bool KeyValue_Impl( const char *szKeyName, const char *szValue );
	void Use_Impl( ::CBaseEntity *pActivator, ::CBaseEntity *pCaller, USE_TYPE useType, float value );
	int	ObjectCaps_Impl( void ) { return(BaseClass::ObjectCaps_Impl() | FCAP_MASTER); }
	bool IsTriggered_Impl( ::CBaseEntity *pActivator );
	void Register( void );

	DECLARE_DATADESC();

	EHANDLE		m_rgEntities[MS_MAX_TARGETS];
	int			m_rgTriggered[MS_MAX_TARGETS];

	[[= ks::reflect::Key{ .name = "OnTrigger" } ]] COutputEvent m_OnTrigger;		// Fired when all connections are triggered.

	int			m_iTotal;
	[[= ks::reflect::Key{ .name = "globalstate" } ]] string_t	m_globalstate;
};

class CMathCounter : public CLogicalEntity
{
	[[no_unique_address]] ks::kind_stamp< CMathCounter > m_kindStamp{ this };
public:
	~CMathCounter();
private:
	DECLARE_CLASS( CMathCounter, CLogicalEntity );
private:
	[[= ks::reflect::Key{ .name = "min" } ]] float m_flMin;		// Minimum clamp value. If min and max are BOTH zero, no clamping is done.
	[[= ks::reflect::Key{ .name = "max" } ]] float m_flMax;		// Maximum clamp value.
	bool m_bHitMin;		// Set when we reach or go below our minimum value, cleared if we go above it again.
	bool m_bHitMax;		// Set when we reach or exceed our maximum value, cleared if we fall below it again.

	[[= ks::reflect::Key{ .name = "StartDisabled" } ]] bool m_bDisabled;

	public: using BaseClass::KeyValue_Impl;
	bool KeyValue_Impl(const char *szKeyName, const char *szValue);
	private:
	public: void Spawn_Impl(void);
	private:

	public: int DrawDebugTextOverlays_Impl(void);
	private:

	void UpdateOutValue(CBaseEntity *pActivator, float fNewValue);

	// Inputs
	[[= ks::reflect::Input{ .name = "Add", .type = FIELD_FLOAT } ]] void InputAdd( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Divide", .type = FIELD_FLOAT } ]] void InputDivide( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Multiply", .type = FIELD_FLOAT } ]] void InputMultiply( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetValue", .type = FIELD_FLOAT } ]] void InputSetValue( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetValueNoFire", .type = FIELD_FLOAT } ]] void InputSetValueNoFire( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetMaxValueNoFire", .type = FIELD_FLOAT } ]] void InputSetMaxValueNoFire( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetMinValueNoFire", .type = FIELD_FLOAT } ]] void InputSetMinValueNoFire( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Subtract", .type = FIELD_FLOAT } ]] void InputSubtract( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetHitMax", .type = FIELD_FLOAT } ]] void InputSetHitMax( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetHitMin", .type = FIELD_FLOAT } ]] void InputSetHitMin( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "GetValue", .type = FIELD_VOID } ]] void InputGetValue( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Enable", .type = FIELD_VOID } ]] void InputEnable( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Disable", .type = FIELD_VOID } ]] void InputDisable( inputdata_t &inputdata );

	// Outputs
	[[= ks::reflect::Key{ .name = "OutValue" } ]] COutputFloat m_OutValue;
	[[= ks::reflect::Key{ .name = "OnGetValue" } ]] COutputFloat m_OnGetValue;	// Used for polling the counter value.
	[[= ks::reflect::Key{ .name = "OnHitMin" } ]] COutputEvent m_OnHitMin;
	[[= ks::reflect::Key{ .name = "OnHitMax" } ]] COutputEvent m_OnHitMax;
	[[= ks::reflect::Key{ .name = "OnChangedFromMin" } ]] COutputEvent m_OnChangedFromMin;
	[[= ks::reflect::Key{ .name = "OnChangedFromMax" } ]] COutputEvent m_OnChangedFromMax;

	DECLARE_DATADESC();
};

class CLogicCase : public CLogicalEntity
{
	[[no_unique_address]] ks::kind_stamp< CLogicCase > m_kindStamp{ this };
public:
	~CLogicCase();
private:
	DECLARE_CLASS( CLogicCase, CLogicalEntity );
private:
	[[= ks::reflect::Key{ .name = "Case16", .index = 15 } ]] [[= ks::reflect::Key{ .name = "Case15", .index = 14 } ]] [[= ks::reflect::Key{ .name = "Case14", .index = 13 } ]] [[= ks::reflect::Key{ .name = "Case13", .index = 12 } ]] [[= ks::reflect::Key{ .name = "Case12", .index = 11 } ]] [[= ks::reflect::Key{ .name = "Case11", .index = 10 } ]] [[= ks::reflect::Key{ .name = "Case10", .index = 9 } ]] [[= ks::reflect::Key{ .name = "Case09", .index = 8 } ]] [[= ks::reflect::Key{ .name = "Case08", .index = 7 } ]] [[= ks::reflect::Key{ .name = "Case07", .index = 6 } ]] [[= ks::reflect::Key{ .name = "Case06", .index = 5 } ]] [[= ks::reflect::Key{ .name = "Case05", .index = 4 } ]] [[= ks::reflect::Key{ .name = "Case04", .index = 3 } ]] [[= ks::reflect::Key{ .name = "Case03", .index = 2 } ]] [[= ks::reflect::Key{ .name = "Case02", .index = 1 } ]] [[= ks::reflect::Key{ .name = "Case01", .index = 0 } ]] string_t m_nCase[MAX_LOGIC_CASES];

	int m_nShuffleCases;
	int m_nLastShuffleCase;
	unsigned char m_uchShuffleCaseMap[MAX_LOGIC_CASES];

	public: void Spawn_Impl(void);
	private:

	int BuildCaseMap(unsigned char *puchMap);

	// Inputs
	[[= ks::reflect::Input{ .name = "InValue", .type = FIELD_INPUT } ]] void InputValue( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "PickRandom", .type = FIELD_VOID } ]] void InputPickRandom( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "PickRandomShuffle", .type = FIELD_VOID } ]] void InputPickRandomShuffle( inputdata_t &inputdata );

	// Outputs
	[[= ks::reflect::Key{ .name = "OnCase01", .index = 0 } ]] [[= ks::reflect::Key{ .name = "OnCase02", .index = 1 } ]] [[= ks::reflect::Key{ .name = "OnCase03", .index = 2 } ]] [[= ks::reflect::Key{ .name = "OnCase04", .index = 3 } ]] [[= ks::reflect::Key{ .name = "OnCase05", .index = 4 } ]] [[= ks::reflect::Key{ .name = "OnCase06", .index = 5 } ]] [[= ks::reflect::Key{ .name = "OnCase07", .index = 6 } ]] [[= ks::reflect::Key{ .name = "OnCase08", .index = 7 } ]] [[= ks::reflect::Key{ .name = "OnCase09", .index = 8 } ]] [[= ks::reflect::Key{ .name = "OnCase10", .index = 9 } ]] [[= ks::reflect::Key{ .name = "OnCase11", .index = 10 } ]] [[= ks::reflect::Key{ .name = "OnCase12", .index = 11 } ]] [[= ks::reflect::Key{ .name = "OnCase13", .index = 12 } ]] [[= ks::reflect::Key{ .name = "OnCase14", .index = 13 } ]] [[= ks::reflect::Key{ .name = "OnCase15", .index = 14 } ]] [[= ks::reflect::Key{ .name = "OnCase16", .index = 15 } ]] COutputEvent m_OnCase[MAX_LOGIC_CASES];		// Fired when the input value matches one of the case values.
	[[= ks::reflect::Key{ .name = "OnDefault" } ]] COutputVariant m_OnDefault;					// Fired when no match was found.

	DECLARE_DATADESC();
};

class CLogicCompare : public CLogicalEntity
{
	[[no_unique_address]] ks::kind_stamp< CLogicCompare > m_kindStamp{ this };
public:
	~CLogicCompare();
private:
	DECLARE_CLASS( CLogicCompare, CLogicalEntity );

public:
	int DrawDebugTextOverlays_Impl(void);

private:
	// Inputs
	[[= ks::reflect::Input{ .name = "SetValue", .type = FIELD_FLOAT } ]] void InputSetValue( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetValueCompare", .type = FIELD_FLOAT } ]] void InputSetValueCompare( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetCompareValue", .type = FIELD_FLOAT } ]] void InputSetCompareValue( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Compare", .type = FIELD_VOID } ]] void InputCompare( inputdata_t &inputdata );

	void DoCompare(CBaseEntity *pActivator, float flInValue);

	[[= ks::reflect::Key{ .name = "InitialValue" } ]] float m_flInValue;					// Place to hold the last input value for a recomparison.
	[[= ks::reflect::Key{ .name = "CompareValue" } ]] float m_flCompareValue;				// The value to compare the input value against.

	// Outputs
	[[= ks::reflect::Key{ .name = "OnLessThan" } ]] COutputFloat m_OnLessThan;			// Fired when the input value is less than the compare value.
	[[= ks::reflect::Key{ .name = "OnEqualTo" } ]] COutputFloat m_OnEqualTo;			// Fired when the input value is equal to the compare value.
	[[= ks::reflect::Key{ .name = "OnNotEqualTo" } ]] COutputFloat m_OnNotEqualTo;		// Fired when the input value is not equal to the compare value.
	[[= ks::reflect::Key{ .name = "OnGreaterThan" } ]] COutputFloat m_OnGreaterThan;		// Fired when the input value is greater than the compare value.

	DECLARE_DATADESC();
};

class CLogicBranch : public CLogicalEntity
{
	[[no_unique_address]] ks::kind_stamp< CLogicBranch > m_kindStamp{ this };
public:
	~CLogicBranch();
private:
	DECLARE_CLASS( CLogicBranch, CLogicalEntity );
	
public:

	void UpdateOnRemove_Impl();

	void AddLogicBranchListener( CBaseEntity *pEntity );
	inline bool GetLogicBranchState();
	int DrawDebugTextOverlays_Impl( void );

private:

	enum LogicBranchFire_t
	{
		LOGIC_BRANCH_FIRE,
		LOGIC_BRANCH_NO_FIRE,
	};

	// Inputs
	[[= ks::reflect::Input{ .name = "SetValue", .type = FIELD_BOOLEAN } ]] void InputSetValue( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetValueTest", .type = FIELD_BOOLEAN } ]] void InputSetValueTest( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Toggle", .type = FIELD_VOID } ]] void InputToggle( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "ToggleTest", .type = FIELD_VOID } ]] void InputToggleTest( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Test", .type = FIELD_VOID } ]] void InputTest( inputdata_t &inputdata );

	void UpdateValue(bool bNewValue, CBaseEntity *pActivator, LogicBranchFire_t eFire);

	[[= ks::reflect::Key{ .name = "InitialValue" } ]] bool m_bInValue;					// Place to hold the last input value for a future test.
	
	std::vector< EHANDLE > m_Listeners;	// A list of logic_branch_listeners that are monitoring us.

	// Outputs
	[[= ks::reflect::Key{ .name = "OnTrue" } ]] COutputEvent m_OnTrue;				// Fired when the value is true.
	[[= ks::reflect::Key{ .name = "OnFalse" } ]] COutputEvent m_OnFalse;				// Fired when the value is false.

	DECLARE_DATADESC();
};

class CLogicAutosave : public CLogicalEntity
{
	[[no_unique_address]] ks::kind_stamp< CLogicAutosave > m_kindStamp{ this };
public:
	~CLogicAutosave();
private:
	DECLARE_CLASS( CLogicAutosave, CLogicalEntity );

protected:
	// Inputs
	[[= ks::reflect::Input{ .name = "Save", .type = FIELD_VOID } ]] void InputSave( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SaveDangerous", .type = FIELD_FLOAT } ]] void InputSaveDangerous( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetMinHitpointsThreshold", .type = FIELD_INTEGER } ]] void InputSetMinHitpointsThreshold( inputdata_t &inputdata );

	DECLARE_DATADESC();
	[[= ks::reflect::Key{ .name = "NewLevelUnit" } ]] bool m_bForceNewLevelUnit;
	[[= ks::reflect::Key{ .name = "MinimumHitPoints" } ]] int m_minHitPoints;
	[[= ks::reflect::Key{ .name = "MinHitPointsToCommit" } ]] int m_minHitPointsToCommit;
};

class CLogicActiveAutosave : public CLogicAutosave
{
	[[no_unique_address]] ks::kind_stamp< CLogicActiveAutosave > m_kindStamp{ this };
public:
	~CLogicActiveAutosave();
private:
	DECLARE_CLASS( CLogicActiveAutosave, CLogicAutosave );

	[[= ks::reflect::Input{ .name = "Enable", .type = FIELD_VOID } ]]
	void InputEnable( inputdata_t &inputdata )
	{
		m_flStartTime = -1;
		SetThink( &CLogicActiveAutosave::SaveThink );
		SetNextThink( gpGlobals->curtime );
	}

	[[= ks::reflect::Input{ .name = "Disable", .type = FIELD_VOID } ]]
	void InputDisable( inputdata_t &inputdata )
	{
		SetThink( nullptr );
	}

	void SaveThink()
	{
		CBasePlayer *pPlayer = UTIL_GetLocalPlayer();
		if ( pPlayer )
		{
			if ( m_flStartTime < 0 )
			{
				if ( pPlayer->GetHealth() <= m_minHitPoints )
				{
					m_flStartTime = gpGlobals->curtime;
				}
			}
			else
			{
				if ( pPlayer->GetHealth() >= m_TriggerHitPoints )
				{
					inputdata_t inputdata;
					DevMsg( 2, "logic_active_autosave (%s, %d) triggered\n", STRING( GetEntityName() ), entindex() );
					if ( !m_flDangerousTime )
					{
						InputSave( inputdata );
					}
					else
					{
						inputdata.value.SetFloat( m_flDangerousTime );
						InputSaveDangerous( inputdata );
					}
					m_flStartTime = -1;
				}
				else if ( m_flTimeToTrigger > 0 && gpGlobals->curtime - m_flStartTime > m_flTimeToTrigger )
				{
					m_flStartTime = -1;
				}
			}
		}

		float thinkInterval = ( m_flStartTime < 0 ) ? 1.0 : 0.5;
		SetNextThink( gpGlobals->curtime + thinkInterval );
	}

	DECLARE_DATADESC();

	[[= ks::reflect::Key{ .name = "TriggerHitPoints" } ]] int m_TriggerHitPoints;
	[[= ks::reflect::Key{ .name = "TimeToTrigger" } ]] float m_flTimeToTrigger;
	float m_flStartTime;
	[[= ks::reflect::Key{ .name = "DangerousTime" } ]] float m_flDangerousTime;
};

class CLogicCollisionPair : public CLogicalEntity
{
	[[no_unique_address]] ks::kind_stamp< CLogicCollisionPair > m_kindStamp{ this };
public:
	~CLogicCollisionPair();
private:
	DECLARE_CLASS( CLogicCollisionPair, CLogicalEntity );
public:

	void EnableCollisions( bool bEnable )
	{
		IPhysicsObject *pPhysics0 = FindPhysicsObjectByNameOrWorld( m_nameAttach1, this );
		IPhysicsObject *pPhysics1 = FindPhysicsObjectByNameOrWorld( m_nameAttach2, this );

		// need two different objects to do anything
		if ( pPhysics0 && pPhysics1 && pPhysics0 != pPhysics1 )
		{
			m_disabled = !bEnable;
			m_succeeded = true;
			if ( bEnable )
			{
				PhysEnableEntityCollisions( pPhysics0, pPhysics1 );
			}
			else
			{
				PhysDisableEntityCollisions( pPhysics0, pPhysics1 );
			}
		}
		else
		{
			m_succeeded = false;
		}
	}

	void Activate_Impl( void )
	{
		if ( m_disabled )
		{
			EnableCollisions( false );
		}
		BaseClass::Activate_Impl();
	}

	[[= ks::reflect::Input{ .name = "DisableCollisions", .type = FIELD_VOID } ]]
	void InputDisableCollisions( inputdata_t &inputdata )
	{
		if ( m_succeeded && m_disabled )
			return;
		EnableCollisions( false );
	}

	[[= ks::reflect::Input{ .name = "EnableCollisions", .type = FIELD_VOID } ]]
	void InputEnableCollisions( inputdata_t &inputdata )
	{
		if ( m_succeeded && !m_disabled )
			return;
		EnableCollisions( true );
	}
	// If Activate() becomes PostSpawn()
	//void OnRestore() { Activate(); }

	DECLARE_DATADESC();

private:
	[[= ks::reflect::Key{ .name = "attach1" } ]] string_t		m_nameAttach1;
	[[= ks::reflect::Key{ .name = "attach2" } ]] string_t		m_nameAttach2;
	[[= ks::reflect::Key{ .name = "startdisabled" } ]] bool			m_disabled;
	bool			m_succeeded;
};

class CLogicBranchList : public CLogicalEntity
{
	[[no_unique_address]] ks::kind_stamp< CLogicBranchList > m_kindStamp{ this };
public:
	~CLogicBranchList();
private:
	DECLARE_CLASS( CLogicBranchList, CLogicalEntity );

	public: void Spawn_Impl();
	private:
	public: void Activate_Impl();
	private:
	public: int DrawDebugTextOverlays_Impl( void );
	private:

private:

	enum LogicBranchListenerLastState_t
	{
		LOGIC_BRANCH_LISTENER_NOT_INIT = 0,
		LOGIC_BRANCH_LISTENER_ALL_TRUE,
		LOGIC_BRANCH_LISTENER_ALL_FALSE,
		LOGIC_BRANCH_LISTENER_MIXED,
	};

	void DoTest( CBaseEntity *pActivator );

	[[= ks::reflect::Key{ .name = "Branch16", .index = 15 } ]] [[= ks::reflect::Key{ .name = "Branch15", .index = 14 } ]] [[= ks::reflect::Key{ .name = "Branch14", .index = 13 } ]] [[= ks::reflect::Key{ .name = "Branch13", .index = 12 } ]] [[= ks::reflect::Key{ .name = "Branch12", .index = 11 } ]] [[= ks::reflect::Key{ .name = "Branch11", .index = 10 } ]] [[= ks::reflect::Key{ .name = "Branch10", .index = 9 } ]] [[= ks::reflect::Key{ .name = "Branch09", .index = 8 } ]] [[= ks::reflect::Key{ .name = "Branch08", .index = 7 } ]] [[= ks::reflect::Key{ .name = "Branch07", .index = 6 } ]] [[= ks::reflect::Key{ .name = "Branch06", .index = 5 } ]] [[= ks::reflect::Key{ .name = "Branch05", .index = 4 } ]] [[= ks::reflect::Key{ .name = "Branch04", .index = 3 } ]] [[= ks::reflect::Key{ .name = "Branch03", .index = 2 } ]] [[= ks::reflect::Key{ .name = "Branch02", .index = 1 } ]] [[= ks::reflect::Key{ .name = "Branch01", .index = 0 } ]] string_t m_nLogicBranchNames[MAX_LOGIC_BRANCH_NAMES];
	std::vector< EHANDLE > m_LogicBranchList;
	LogicBranchListenerLastState_t m_eLastState;

	// Inputs
	[[= ks::reflect::Input{ .name = "_OnLogicBranchRemoved", .type = FIELD_INPUT } ]] void Input_OnLogicBranchRemoved( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "_OnLogicBranchChanged", .type = FIELD_INPUT } ]] void Input_OnLogicBranchChanged( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Test", .type = FIELD_INPUT } ]] void InputTest( inputdata_t &inputdata );

	// Outputs
	[[= ks::reflect::Key{ .name = "OnAllTrue" } ]] COutputEvent m_OnAllTrue;			// Fired when all the registered logic_branches become true.
	[[= ks::reflect::Key{ .name = "OnAllFalse" } ]] COutputEvent m_OnAllFalse;			// Fired when all the registered logic_branches become false.
	[[= ks::reflect::Key{ .name = "OnMixed" } ]] COutputEvent m_OnMixed;				// Fired when one of the registered logic branches changes, but not all are true or false.

	DECLARE_DATADESC();
};

class CRemarkableEntityList : public CAutoGameSystem
{
public:
	~CRemarkableEntityList();
private:
public:
	CRemarkableEntityList( char const *name );

	void LevelShutdownPostEntity_Impl()  
	{ 
		m_list = {};
	}

	void AddEntity( CInfoRemarkable *pItem )
	{
		m_list.push_back( pItem );
	}

	void RemoveEntity( CInfoRemarkable *pItem )
	{
		ks::erase_first( m_list, pItem );
	}
	CInfoRemarkable::tRemarkableList m_list;
};
