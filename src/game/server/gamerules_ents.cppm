// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation
// Copyright (c) Valve Corporation

module;
#include "eiface.h"
#include "igameevents.h"
#include "irecipientfilter.h"
#include "networkvar.h"
#include "server_class.h"
#include "predictable_entity.h"
#include "reflect_sendtable.h"
#include "util.h"
#include "declare_class.h"
#include "reflect_annotations.h"
#include "networkstringtabledefs.h"
#include "string_t.h"
#include "gamestringpool.h"
#include "gametrace.h"
#include "reflect.h"
#include "responserules/response_types.h"
#include "studio.h"
#include "vphysics_interface.h"
#include "baseentity.h"
#include "reflect_datamap.h"
#include "edict.h"
#include "filesystem.h"
#include "tier2/tier2_logging.h"
#include "basehandle.h"
#include "usermessages_schema.h"
module ks.server:gamerules_ents;

import std;
import ks.tier1.closed_set;
import std.compat;
import ks.core.basetypes;
import ks.core.dbg;
import ks.core.vprof;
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
import ks.game.shareddefs;
import ks.game.gamemovement;
import ks.game.mapentities_shared;
import ks.tier1.keyvalues;
import ks.math.polyhedron;
import ks.tier1.map_ops;
import ks.core.random;
import ks.tier1.vector_ops;
import ks.core.memalloc;
import ks.core.platform;
import ks.core.scratcharena;
import ks.core.threadtools;
import ks.tier1.intern_pool;
import ks.tier1.string_ops;
import ks.tier1.text_writer;
import ks.tier1.timeutils;
import ks.tier1.uniqueid;
import ks.core.tslist;
import ks.core.time;
import ks.tier1.icvar;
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

class CGameWeaponManager;
extern std::vector< CGameWeaponManager * > g_Managers;

struct globalentity_t
{
	DECLARE_SIMPLE_DATADESC();

	// Views into CGlobalState::m_nameList.
	std::string_view	name;
	std::string_view	levelName;
	GLOBALESTATE	state;
	int				counter;
};

// The entity classes of gamerules.cpp (their members are defined there), visible to :entity_kinds.

class CGameWeaponManager : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CGameWeaponManager > m_kindStamp{ this };
	DECLARE_CLASS( CGameWeaponManager, CBaseEntity );
	DECLARE_DATADESC();

public:
	void Spawn_Impl();
	CGameWeaponManager()
	{
		m_flAmmoMod = 1.0f;
		m_bExpectingWeapon = false;
		g_Managers.push_back( this );
	}

	~CGameWeaponManager()
	{
		ks::erase_first( g_Managers, this );
	}

	void Think_Impl();
	[[= ks::reflect::Input{ .name = "SetMaxPieces", .type = FIELD_INTEGER } ]] void InputSetMaxPieces( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetAmmoModifier", .type = FIELD_FLOAT } ]] void InputSetAmmoModifier( inputdata_t &inputdata );

	[[= ks::reflect::Key{ .name = "weaponname" } ]] string_t	m_iszWeaponName;
	[[= ks::reflect::Key{ .name = "maxpieces" } ]] int			m_iMaxPieces;
	[[= ks::reflect::Key{ .name = "ammomod" } ]] float		m_flAmmoMod;
	bool		m_bExpectingWeapon;

	std::vector< EHANDLE > m_ManagedNonWeapons;

};

class CGunTarget : public CBaseToggle
{
	[[no_unique_address]] ks::kind_stamp< CGunTarget > m_kindStamp{ this };
public:
	~CGunTarget();
private:
	DECLARE_CLASS( CGunTarget, CBaseToggle );

public:

	void Spawn_Impl( void );
	void Activate_Impl( void );
	bool CreateVPhysics_Impl( void );

	int BloodColor_Impl( void ) { return DONT_BLEED; }

	Class_T Classify_Impl( void ) { return CLASS_NONE; }
	int OnTakeDamage_Impl( const CTakeDamageInfo &info );
	Vector BodyTarget_Impl( const Vector &posSrc, bool bNoisy = true ) { return GetAbsOrigin(); }

	// Input handlers
	[[= ks::reflect::Input{ .name = "Start", .type = FIELD_VOID } ]] void InputStart( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Stop", .type = FIELD_VOID } ]] void InputStop( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Toggle", .type = FIELD_VOID } ]] void InputToggle( inputdata_t &inputdata );

	DECLARE_DATADESC();

protected:

	void Next( void );
	void Start( void );
	void Wait( void );
	void Stop( void );

private:

	bool			m_on;
	EHANDLE			m_hTargetEnt;

	// Outputs
	[[= ks::reflect::Key{ .name = "OnDeath" } ]] COutputEvent	m_OnDeath;
};

class CGameStringPool : public CBaseGameSystem
{
	template < std::meta::info, const auto & > friend struct ks::closed_set;
public:
	CGameStringPool();
private:
public:
	~CGameStringPool();
private:
	char const *Name_Impl() { return "CGameStringPool"; }

	void LevelShutdownPostEntity_Impl() 
	{
		FreeAll();
		PurgeDeferredDeleteList();
		CGameString::IncrementSerialNumber();
	}

public:
	// Case-insensitive; keeps the first spelling. string_t holds the returned pointer, which a node set keeps stable.
	const char *Allocate( const char *pszValue )
	{
		auto it = m_Strings.find( std::string_view( pszValue ) );
		if ( it == m_Strings.end() )
			it = m_Strings.emplace( pszValue ).first;
		return it->c_str();
	}

	const char *Find( const char *pszValue )
	{
		if ( !pszValue )
			return nullptr;
		auto it = m_Strings.find( std::string_view( pszValue ) );
		return it == m_Strings.end() ? nullptr : it->c_str();
	}

	void FreeAll()
	{
		m_Strings.clear();
	}

	void PurgeDeferredDeleteList()
	{
		m_DeferredDeleteList.clear(); m_DeferredDeleteList.shrink_to_fit();
	}

	void Dump( void )
	{
		std::vector< const char * > sorted;
		for ( const std::string &s : m_Strings )
			sorted.push_back( s.c_str() );
		std::sort( sorted.begin(), sorted.end(), ks::cstr_iless() );
		for ( int i = 0; i < std::ssize( sorted ); i++ )
		{
			DevMsg( "  %d (0x%p) : %s\n", i, sorted[i], sorted[i] );
		}
		DevMsg( "\n" );
		DevMsg( "Size:  %d items\n", (int)m_Strings.size() );
	}

	// Existing string_t's may still point at the string, so it stays allocated until level shutdown.
	void Remove( const char *pszValue )
	{
		if ( !pszValue )
			return;
		auto it = m_Strings.find( std::string_view( pszValue ) );
		if ( it != m_Strings.end() )
		{
			m_DeferredDeleteList.push_back( m_Strings.extract( it ) );
		}
	}

private:
	using StringSet_t = std::unordered_set< std::string, ks::ihash, ks::iequal >;
	StringSet_t m_Strings;
	std::vector< StringSet_t::node_type > m_DeferredDeleteList;
};

class CGlobalState : public CAutoGameSystem
{
public:
	~CGlobalState();
private:
public:
	CGlobalState( char const *name );

	// IGameSystem
	void LevelShutdownPreEntity_Impl() 
	{
		// don't allow state updates during shutdowns
		contract_assert( !m_disableStateUpdates );
		m_disableStateUpdates = true;
	}
	
	void LevelShutdownPostEntity_Impl() 
	{
		contract_assert( m_disableStateUpdates );
		m_disableStateUpdates = false;
	}

	void EnableStateUpdates( bool bEnable )
	{
		m_disableStateUpdates = !bEnable;
	}

	void SetState( int globalIndex, GLOBALESTATE state )
	{
		if ( m_disableStateUpdates || !ks::is_valid_index( m_list, globalIndex ) )
			return;
		m_list[globalIndex].state = state;
	}

	GLOBALESTATE GetState( int globalIndex )
	{
		if ( !ks::is_valid_index( m_list, globalIndex ) )
			return GLOBAL_OFF;
		return m_list[globalIndex].state;
	}

	void SetCounter( int globalIndex, int counter )
	{
		if ( m_disableStateUpdates || !ks::is_valid_index( m_list, globalIndex ) )
			return;
		m_list[globalIndex].counter = counter;
	}

	int AddToCounter( int globalIndex, int delta )
	{
		if ( m_disableStateUpdates || !ks::is_valid_index( m_list, globalIndex ) )
			return 0;
		return ( m_list[globalIndex].counter += delta );
	}

	int GetCounter( int globalIndex )
	{
		if ( !ks::is_valid_index( m_list, globalIndex ) )
			return 0;
		return m_list[globalIndex].counter;
	}

	void SetMap( int globalIndex, string_t mapname )
	{
		if ( !ks::is_valid_index( m_list, globalIndex ) )
			return;
		m_list[globalIndex].levelName = m_nameList.intern( STRING(mapname) );
	}

	const char *GetMap( int globalIndex )
	{
		if ( !ks::is_valid_index( m_list, globalIndex ) )
			return nullptr;
		return m_list[globalIndex].levelName.data();
	}

	const char *GetName( int globalIndex )
	{
		if ( !ks::is_valid_index( m_list, globalIndex ) )
			return nullptr;
		return m_list[globalIndex].name.data();
	}

	int GetIndex( const char *pGlobalname )
	{
		std::string_view symName = m_nameList.find( pGlobalname );

		if ( symName.data() )
		{
			for ( int i = std::ssize( m_list ) - 1; i >= 0; --i )
			{
				// Same pool, so identity is equality.
				if ( m_list[i].name.data() == symName.data() )
					return i;
			}
		}

		return -1;
	}

	int AddEntity( const char *pGlobalname, const char *pMapName, GLOBALESTATE state )
	{
		globalentity_t entity;
		entity.name = m_nameList.intern( pGlobalname );
		entity.levelName = m_nameList.intern( pMapName );
		entity.state = state;

		int index = GetIndex( entity.name.data() );
		if ( index >= 0 )
			return index;
		m_list.push_back( entity ); return (int)std::ssize( m_list ) - 1;
	}

	int GetNumGlobals( void )
	{
		return std::ssize( m_list );
	}

	void			Reset( void );
	DECLARE_SIMPLE_DATADESC();

//#ifdef _DEBUG
	void			DumpGlobals( void );
//#endif

public:
	ks::intern_pool	m_nameList;
private:
	bool			m_disableStateUpdates;
	std::vector< globalentity_t > m_list;
};
