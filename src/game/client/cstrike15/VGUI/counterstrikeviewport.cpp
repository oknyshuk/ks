// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

module;
#include "IGameUIFuncs.h"
#include "edict.h"
#include "igameevents.h"
#include "game/client/viewport_panel_names.h"
#include "../../cdll_client_int.h"
#include "../../cdll_util.h"
module ks.client;

import std;
import std.compat;
import ks.core.vprof;
import ks.platform;
import ks.tier1.convar;
import ks.tier1.iconvar;
import ks.tier1.createinterface;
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
import :cstrike15.RocketUI.rkconsole;
import :cstrike15.VGUI.counterstrikeviewport;
import :game_controls.baseviewport;
import :precache;
import ks.game.shareddefs;
import :triggers;
import :achievements_and_stats_interface;
import :cstrike15.cs_player_shared;
import :econ.econ_item_schema_minimal;
import ks.game.gamemovement;

class CCSPlayer;

using namespace ::ks::reflect;

// Purpose: Client DLL VGUI2 Viewport

// vgui panel includes

// client dll/engine defines

// cstrike specific dialogs

// viewport definitions
// #include "user_message_register.h"

ConVar crosshair( side_registry(), "crosshair", "1", FCVAR_ARCHIVE  | FCVAR_SS );
ConVar cl_disablefreezecam(
        side_registry(), "cl_disablefreezecam",
        "0",
        FCVAR_ARCHIVE,
        "Turn on/off freezecam on client"
);
void PrintBuyTimeOverMessage( void )
{
}

static void teammenu( const CCommand &args );
static ConCommand teammenu_command( side_registry(), "teammenu", teammenu, "Show team selection window", FCVAR_SERVER_CAN_EXECUTE );
static void teammenu( const CCommand &args )
{
	CCSPlayer *pPlayer = CCSPlayer::GetLocalCSPlayer();
	
	if( pPlayer && pPlayer->CanShowTeamMenu() )
	{
		// RmlUi team-select (VGUI teardown): the vgui PANEL_TEAM panel no longer exists.
		RocketTeamMenuDocument::ShowPanel( true );
	}

}

static void buymenu( const CCommand &args );
static ConCommand buymenu_command( side_registry(), "buymenu", buymenu, "Show or hide main buy menu", FCVAR_SERVER_CAN_EXECUTE );
extern ConVar mp_buy_anywhere;
extern ConVar mp_buy_during_immunity;
static void buymenu( const CCommand &args )
{
	bool bShowIt = true;

	CCSPlayer *pPlayer = CCSPlayer::GetLocalCSPlayer();

	if ( args.ArgC() == 2 )
	{
		bShowIt = atoi( args[ 1 ] ) == 1;
	}

	if( pPlayer && bShowIt )
	{
		if ( pPlayer->m_lifeState != LIFE_ALIVE && pPlayer->State_Get() != STATE_ACTIVE )
			return;

		static ConVarRef sv_buy_status_override_ref( "sv_buy_status_override" );
		// UNUSED: int nGuardianTeam = CSGameRules()->IsHostageRescueMap() ? TEAM_TERRORIST : TEAM_CT;

		if ( CSGameRules()->IsPlayingCooperativeGametype() )
		{
			if ( CSGameRules()->IsWarmupPeriod() == false && 
				 CSGameRules()->m_flGuardianBuyUntilTime < gpGlobals->curtime )
			{
				int nTeam = CSGameRules()->IsHostageRescueMap() ? TEAM_TERRORIST : TEAM_CT;
				int iBuyStatus = sv_buy_status_override_ref.GetInt();
				if ( iBuyStatus > 0 && (( nTeam == TEAM_CT && iBuyStatus != 1 ) || ( nTeam == TEAM_TERRORIST && iBuyStatus != 2 )) )
					GetCenterPrint()->Print( "#SFUI_BuyMenu_CantBuy" );
				else
					GetCenterPrint()->Print( "#SFUI_BuyMenu_CantBuyTilNextWave" );
			}
			else
			{
				CSGameRules()->OpenBuyMenu( pPlayer->GetUserID() );
			}
		}
		else if ( CSGameRules()->IsPlayingCoopMission() && sv_buy_status_override_ref.GetInt() == 3 )
		{
			GetCenterPrint()->Print( "#SFUI_BuyMenu_CantBuy" );
		}
		else if ( !pPlayer->IsInBuyPeriod() )
		{
			PrintBuyTimeOverMessage();
		}
		else if ( !pPlayer->IsInBuyZone()  )
		{
			GetCenterPrint()->Print( "#SFUI_BuyMenu_NotInBuyZone" );
		}
		else
		{
			CSGameRules()->OpenBuyMenu( pPlayer->GetUserID() );
		}
	}
	else if( pPlayer && !bShowIt )
	{
		// Hide the menu
		CSGameRules()->CloseBuyMenu( pPlayer->GetUserID() );
	}

}

//CON_COMMAND_F( spec_help, "Show spectator help screen", FCVAR_CLIENTCMD_CAN_EXECUTE )
//{
//	if ( GetViewPortInterface() )
//		GetViewPortInterface()->ShowPanel( PANEL_INFO, true );
//}

static void spec_menu( const CCommand &args );
static ConCommand spec_menu_command( side_registry(), "spec_menu", spec_menu, "Activates spectator menu", FCVAR_CLIENTCMD_CAN_EXECUTE );
static void spec_menu( const CCommand &args )
{
	bool bShowIt = true;

	CCSPlayer *pPlayer = CCSPlayer::GetLocalCSPlayer();

	if ( pPlayer && !pPlayer->IsObserver() )
		return;

	if ( args.ArgC() == 2 )
	{
		 bShowIt = atoi( args[ 1 ] ) == 1;
	}
	
	if ( GetViewPortInterface() )
		GetViewPortInterface()->ShowPanel( PANEL_SPECMENU, bShowIt );
}

static void spec_gui( const CCommand &args );
static ConCommand spec_gui_command( side_registry(), "spec_gui", spec_gui, "Shows or hides the spectator bar", FCVAR_CLIENTCMD_CAN_EXECUTE );
static void spec_gui( const CCommand &args )
{
	bool bShowIt = true;

	CCSPlayer *pPlayer = CCSPlayer::GetLocalCSPlayer();

	if ( pPlayer && !pPlayer->IsObserver() )
		return;

	if ( args.ArgC() == 2 )
	{
		bShowIt = atoi( args[ 1 ] ) == 1;
	}

	if ( GetViewPortInterface() )
		GetViewPortInterface()->ShowPanel( PANEL_SPECGUI, bShowIt );
}

static void togglescores( const CCommand &args );
static ConCommand togglescores_command( side_registry(), "togglescores", togglescores, "Toggles score panel", FCVAR_CLIENTCMD_CAN_EXECUTE );
static void togglescores( const CCommand &args )
{
	// The VGUI scoreboard panel no longer exists.
}

static void hidescores( const CCommand &args );
static ConCommand hidescores_command( side_registry(), "hidescores", hidescores, "Forcibly hide score panel", FCVAR_CLIENTCMD_CAN_EXECUTE );
static void hidescores( const CCommand &args )
{
	// The VGUI scoreboard panel no longer exists.
}

/*
==========================
HUD_ChatInputPosition

Sets the location of the input for chat text
==========================
*/
//MIKETODO: positioning of chat text ( and other engine output )
/*
	#include "Exports.h"

	void CL_DLLEXPORT HUD_ChatInputPosition( int *x, int *y )
	{
		RecClChatInputPosition( x, y );
		if ( GetViewPortInterface() )
		{
			GetViewPortInterface()->ChatInputPosition( x, y );
		}
	}

*/
