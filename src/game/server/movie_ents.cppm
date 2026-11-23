// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2009 Valve Corporation

module;
#include "eiface.h"
#include "networkvar.h"
#include "reflect.h"
#include "responserules/response_types.h"
#include "server_class.h"
#include "studio.h"
#include "vphysics_interface.h"
#include "baseentity.h"
#include "enginecallback.h"
#include "reflect_datamap.h"
#include "reflect_sendtable.h"
#include "util.h"
#include "gametypes.h"
#include "igameevents.h"
module ks.server:movie_ents;

import ks.core.basetypes;
import ks.core.dbg;
import ks.core.wchartypes;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.vector;
import ks.math.vmatrix;
import ks.platform;
import ks.tier1.interfaces;
import ks.tier1.reflect_wirevar;
import ks.tier1.strtools;
import ks.game.shareddefs;
import ks.game.gamemovement;
import ks.game.mapentities_shared;
import std;
import ks.tier1.closed_set;
import std.compat;
import ks.tier1.createinterface;
import ks.core.cmdline;
import ks.core.platform;
import ks.core.random;
import ks.tier1.convar;
import ks.tier1.iconvar;
import ks.tier1.keyvalues;
import ks.tier1.registry;
import :animating;
import :breakable;
import :brush;
import :combat_character;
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

// The entity classes of movie.cpp (their members are defined there), visible to :entity_kinds.

class CMovieDisplay : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CMovieDisplay > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_MovieDisplay" } ]]
	static constexpr bool ks_class = true;

public:

	DECLARE_CLASS( CMovieDisplay, CBaseEntity );
	DECLARE_DATADESC();
	DECLARE_SERVERCLASS();

	CMovieDisplay()
		: m_bForcePrecache( false )
	{
	}

	~CMovieDisplay();

	using BaseClass::KeyValue_Impl;
	bool KeyValue_Impl( const char *szKeyName, const char *szValue );

	int  UpdateTransmitState_Impl();
	void SetTransmit_Impl( CCheckTransmitInfo *pInfo, bool bAlways );

	void Spawn_Impl( void );
	void Precache_Impl( void );
	void OnRestore_Impl( void );

	void	ScreenVisible( bool bVisible );

	void	Disable( void );
	void	Enable( void );

	[[= ks::reflect::Input{ .name = "Disable", .type = FIELD_VOID } ]] void	InputDisable( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "Enable", .type = FIELD_VOID } ]] void	InputEnable( inputdata_t &inputdata );

	[[= ks::reflect::Input{ .name = "SetDisplayText", .type = FIELD_STRING } ]] void	InputSetDisplayText( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "TakeOverAsMaster", .type = FIELD_VOID } ]] void	InputTakeOverAsMaster( inputdata_t &inputdata );

	[[= ks::reflect::Input{ .name = "SetMovie", .type = FIELD_STRING } ]] void	InputSetMovie( inputdata_t &inputdata );

	[[= ks::reflect::Input{ .name = "SetUseCustomUVs", .type = FIELD_BOOLEAN } ]] void	InputSetUseCustomUVs( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetUMin", .type = FIELD_FLOAT } ]] void	InputSetUMin( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetVMin", .type = FIELD_FLOAT } ]] void	InputSetVMin( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetUMax", .type = FIELD_FLOAT } ]] void	InputSetUMax( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetVMax", .type = FIELD_FLOAT } ]] void	InputSetVMax( inputdata_t &inputdata );	

private:

	// Control panel
	void GetControlPanelInfo( int nPanelIndex, const char *&pPanelName );
	void GetControlPanelClassName( int nPanelIndex, const char *&pPanelName );
	void SpawnControlPanels( void );
	void RestoreControlPanels( void );

private:
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bEnabled{ this };
	[[= ks::reflect::Net{} ]] [[= ks::reflect::Key{ .name = "looping" } ]] ks::net::var< bool > m_bLooping{ this };
	[[= ks::reflect::Net{} ]] [[= ks::reflect::Key{ .name = "stretch" } ]] ks::net::var< bool > m_bStretchToFill{ this };
	[[= ks::reflect::Net{} ]] [[= ks::reflect::Key{ .name = "forcedslave" } ]] ks::net::var< bool > m_bForcedSlave{ this };
	[[= ks::reflect::Key{ .name = "forceprecache" } ]] bool m_bForcePrecache;

	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bUseCustomUVs{ this };
	[[= ks::reflect::Net{ .bits = 32 } ]] ks::net::var< float > m_flUMin{ this };
	[[= ks::reflect::Net{ .bits = 32 } ]] ks::net::var< float > m_flUMax{ this };
	[[= ks::reflect::Net{ .bits = 32 } ]] ks::net::var< float > m_flVMin{ this };
	[[= ks::reflect::Net{ .bits = 32 } ]] ks::net::var< float > m_flVMax{ this };

	ks::net::string< 128 > m_szDisplayText{ this };

	// Filename of the movie to play
	[[= ks::reflect::Net{} ]] ks::net::string< 128 > m_szMovieFilename{ this };
	[[= ks::reflect::Key{ .name = "moviefilename" } ]] string_t	m_strMovieFilename;

	// "Group" name.  Screens of the same group name will play the same movie at the same time
	// Effectively this lets multiple screens tune to the same "channel" in the world
	[[= ks::reflect::Net{} ]] ks::net::string< 128 > m_szGroupName{ this };
	[[= ks::reflect::Key{ .name = "groupname" } ]] string_t	m_strGroupName;

	[[= ks::reflect::Key{ .name = "width" } ]] int			m_iScreenWidth;
	[[= ks::reflect::Key{ .name = "height" } ]] int			m_iScreenHeight;

	bool		m_bDoFullTransmit;
};
