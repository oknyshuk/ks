// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

module;
#include "IGameUIFuncs.h"
#include "igameevents.h"
#include "../cdll_client_int.h"
#include "../cdll_util.h"
module ks.client;

import std;
import ks.core.dbg;
import ks.core.vprof;
import ks.platform;
import ks.tier1.convar;
import ks.tier1.iconvar;
import ks.tier1.createinterface;
import ks.tier1.keyvalues;
import ks.tier1.reflect_wirevar;
import ks.tier1.registry;
import ks.tier1.strtools;
import :animating;
import :brush;
import :clientmode;
import :combat_character;
import :core_types;
import :cstrike15.gamerules;
import :cstrike15.hud;
import :cstrike15.player;
import :cstrike15.stats;
import :cstrike15.weapons;
import :effects;
import :entity;
import :entity_core;
import :entity_handle;
import :entity_list;
import :env_lighting;
import :flex;
import :game_system;
import :gamerules;
import :hud_core;
import :particles;
import :player;
import :reflect_fields;
import :render;
import :shared_defs;
import :vscript_glue;
import :weapon_info;
import :game_controls.baseviewport;
import :precache;
import ks.game.shareddefs;
import :achievements_and_stats_interface;
import ks.game.gamemovement;

using namespace ::ks::reflect;

// Purpose: Client DLL VGUI2 Viewport

// our definition

static CBaseViewport *s_pFullscreenViewportInterface;
static CBaseViewport *s_pViewportInterfaces[ MAX_SPLITSCREEN_PLAYERS ];

CBaseViewport *GetViewPortInterface()
{
	ASSERT_LOCAL_PLAYER_RESOLVABLE();
	return s_pViewportInterfaces[ GET_ACTIVE_SPLITSCREEN_SLOT() ];
}

CBaseViewport *GetFullscreenViewPortInterface()
{
	return s_pFullscreenViewportInterface;
}

ConVar hud_autoreloadscript(side_registry(), "hud_autoreloadscript", "0", FCVAR_NONE, "Automatically reloads the animation script each time one is ran");

static ConVar cl_leveloverviewmarker( side_registry(), "cl_leveloverviewmarker", "0", FCVAR_CHEAT );

static void showpanel( const CCommand &args );
static ConCommand showpanel_command( side_registry(), "showpanel", showpanel, "Shows a viewport panel <name>" );
static void showpanel( const CCommand &args )
{
	if ( !GetViewPortInterface() )
		return;

	if ( args.ArgC() != 2 )
		return;

	GetViewPortInterface()->ShowPanel( args[ 1 ], true );
}

static void hidepanel( const CCommand &args );
static ConCommand hidepanel_command( side_registry(), "hidepanel", hidepanel, "Hides a viewport panel <name>" );
static void hidepanel( const CCommand &args )
{
	if ( !GetViewPortInterface() )
		return;

	if ( args.ArgC() != 2 )
		return;

	GetViewPortInterface()->ShowPanel( args[ 1 ], false );
}

//================================================================
CBaseViewport::CBaseViewport( Kind kind )
	: m_kind( kind )
{
	m_bInitialized = false;
	m_bFullscreenViewport = false;

	m_GameuiFuncs = nullptr;
	m_GameEventManager = nullptr;
}

// No viewport panel exists any more, so showing or hiding one by name only has to
// release the data the caller handed over.
void CBaseViewport::ShowPanel( const char *pName, bool state, KeyValues *data, bool autoDeleteData )
{
	if ( data && autoDeleteData )
	{
		data->deleteThis();
	}
}

void CBaseViewport::ShowPanel( const char *pName, bool state )
{
	ASSERT_LOCAL_PLAYER_RESOLVABLE();
}

CBaseViewport::~CBaseViewport() noexcept
{
	m_bInitialized = false;
}

void CBaseViewport::InitViewportSingletons( void )
{
	if ( m_kind == Kind::Fullscreen )
	{
		SetAsFullscreenViewportInterface();
		return;
	}

	ASSERT_LOCAL_PLAYER_RESOLVABLE();
	s_pViewportInterfaces[ GET_ACTIVE_SPLITSCREEN_SLOT() ] = this;
}

//-----------------------------------------------------------------------------
// Purpose: called when the viewport subsystem starts up
//-----------------------------------------------------------------------------
void CBaseViewport::Start( IGameUIFuncs *pGameUIFuncs, IGameEventManager2 * pGameEventManager )
{
	InitViewportSingletons();

	m_GameuiFuncs = pGameUIFuncs;
	m_GameEventManager = pGameEventManager;

	m_bInitialized = true;
}

void CBaseViewport::LoadHudLayout( void )
{
}

int CBaseViewport::GetDeathMessageStartHeight( void )
{
	return YRES(2);
}

void CBaseViewport::SetAsFullscreenViewportInterface( void )
{
	s_pFullscreenViewportInterface = this;
	m_bFullscreenViewport = true;
}

bool CBaseViewport::IsFullscreenViewport() const
{
	return m_bFullscreenViewport;
}
