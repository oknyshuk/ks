// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

module;
#include <wchar.h>
#include "edict.h"
#include "engine/IEngineSound.h"
#include "igameevents.h"
#include "inputsystem/ButtonCode.h"
#include "localize/ilocalize.h"
#include "usermessages_schema.h"
#include "view_shared.h"
#include "cdll_client_int.h"
#include "hud_element_helper.h"
#include "hud_macros.h"
module ks.client;

import std;
import std.compat;
import ks.core.cmdline;
import ks.core.dbg;
import ks.core.platform;
import ks.core.types;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.vector;
import ks.math.vector2d;
import ks.platform;
import ks.tier1.convar;
import ks.tier1.iconvar;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import ks.tier1.keyvalues;
import ks.tier1.reflect_wirevar;
import ks.tier1.registry;
import ks.tier1.string_ops;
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
import :cstrike15.gameui.bonusmapsdatabase;
import :game_controls.baseviewport;
import :precache;
import ks.game.shareddefs;
import :achievements_and_stats_interface;
import :econ.econ_item_schema_minimal;
import ks.game.gamemovement;
import ks.game.mapentities_shared;

class CBaseHudChat;
class CBaseHudWeaponSelection;
class CHudWeaponSelection;
class CIronSightController;
class CUserCmd;
class CBaseCombatWeapon;
class CBaseEntity;
class CBasePlayer;
class CTeam;
class CWeaponCSBase;

using namespace ::ks::reflect;

// Purpose: Normal HUD mode


ConVar cl_drawhud( side_registry(), "cl_drawhud", "1", FCVAR_CHEAT, "Enable the rendering of the hud" );
ConVar hud_takesshots( side_registry(), "hud_takesshots", "0", FCVAR_CLIENTDLL | FCVAR_ARCHIVE, "Auto-save a scoreboard screenshot at the end of a map." );
ConVar spec_usenumberkeys_nobinds( side_registry(), "spec_usenumberkeys_nobinds", "1", FCVAR_CLIENTDLL | FCVAR_ARCHIVE, "If set to 1, map voting and spectator view use the raw number keys instead of the weapon binds (slot1, slot2, etc)." );
ConVar spec_cameraman_ui( side_registry(), "spec_cameraman_ui", "0", FCVAR_CLIENTDLL | FCVAR_CLIENTCMD_CAN_EXECUTE, "If a cameraman is active then use their UI commands (scoreboard, overview, etc.)" );
ConVar spec_cameraman_xray( side_registry(), "spec_cameraman_xray", "0", FCVAR_CLIENTDLL | FCVAR_CLIENTCMD_CAN_EXECUTE, "If a cameraman is active then use their Xray state." );
ConVar spec_cameraman_disable_with_user_control( side_registry(), "spec_cameraman_disable_with_user_control", "0", FCVAR_CLIENTDLL | FCVAR_CLIENTCMD_CAN_EXECUTE, "Disable cameraman UI control when user controls camera." );

extern ConVar v_viewmodel_fov;
extern ConVar spec_show_xray;
extern ConVar spec_hide_players;

static bool __MsgFunc_Rumble( const ks::net::CCSUsrMsg_Rumble &msg )
{
	unsigned char waveformIndex;
	unsigned char rumbleData;
	unsigned char rumbleFlags;

	waveformIndex = msg.index;
	rumbleData = msg.data;
	rumbleFlags = msg.flags;

	int userID = XBX_GetActiveUserId();

	RumbleEffect( userID, waveformIndex, rumbleData, rumbleFlags );

	return true;
}

static bool __MsgFunc_VGUIMenu( const ks::net::CCSUsrMsg_VGUIMenu &msg )
{
	bool bShow = msg.show;

	ASSERT_LOCAL_PLAYER_RESOLVABLE();

	KeyValues *keys = nullptr;

	if ( msg.subkeys.size() > 0 )
	{
		keys = new KeyValues("data");

		for (int i = 0; i < msg.subkeys.size(); i ++ )
		{
			const ks::net::CCSUsrMsg_VGUIMenu::Subkey& subkey = msg.subkeys[ i ];
						
			keys->SetString( subkey.name->c_str(), subkey.str->c_str() );
		}
	}

	GetViewPortInterface()->ShowPanel( msg.name->c_str(), bShow, keys, true );

	// Don't do this since ShowPanel auto-deletes the keys
	// keys->deleteThis();

	// is the server telling us to show the scoreboard (at the end of a map)?
	if ( V_stricmp( msg.name->c_str(), "scores" ) == 0 )
	{
		if ( hud_takesshots.GetBool() == true )
		{
			GetHud().SetScreenShotTime( gpGlobals->curtime + 1.0 ); // take a screenshot in 1 second
		}
	}

	return true;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
ClientModeShared::ClientModeShared()
{
	m_pViewport = nullptr;
	m_pChatElement = nullptr;
	m_pWeaponSelection = nullptr;
	m_nRootSize[ 0 ] = m_nRootSize[ 1 ] = -1;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
ClientModeShared::~ClientModeShared() noexcept
{
	// UI_Shutdown() should have deleted/NULL'd
	contract_assert( !m_pViewport );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void ClientModeShared::Init_Impl()
{
	InitChatHudElement();

	InitWeaponSelectionHudElement();

	// Derived ClientMode class must make sure m_Viewport is instantiated
	contract_assert( m_pViewport );
	m_pViewport->LoadHudLayout();

	ListenForGameEvent( "player_connect_full" );
	ListenForGameEvent( "player_connect" );
	ListenForGameEvent( "player_disconnect" );
	ListenForGameEvent( "player_team" );
	ListenForGameEvent( "server_cvar" );
	ListenForGameEvent( "player_changename" );
	ListenForGameEvent( "teamplay_broadcast_audio" );

	ListenForGameEvent( "item_found" );
	ListenForGameEvent( "items_gifted" );

	HLTVCamera()->Init();

	HOOK_MESSAGE( VGUIMenu );
	HOOK_MESSAGE( Rumble );
}

void ClientModeShared::InitChatHudElement()
{
	m_pChatElement = CBaseHudChat::GetHudChat();
	contract_assert( m_pChatElement );
}

void ClientModeShared::InitWeaponSelectionHudElement()
{
	m_pWeaponSelection = ( CBaseHudWeaponSelection * )GET_HUDELEMENT( CHudWeaponSelection );
	contract_assert( m_pWeaponSelection );
}

void ClientModeShared::InitViewport_Impl()
{
}

void ClientModeShared::UI_Shutdown()
{
	delete m_pViewport;
	m_pViewport = nullptr;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void ClientModeShared::Shutdown()
{
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : frametime - 
//			*cmd - 
//-----------------------------------------------------------------------------
bool ClientModeShared::CreateMove( float flInputSampleTime, CUserCmd *cmd )
{
	// Let the player override the view.
	CBasePlayer *pPlayer = CBasePlayer::GetLocalPlayer();
	if(!pPlayer)
		return true;

	// Let the player at it
	return pPlayer->CreateMove( flInputSampleTime, cmd );
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : *pSetup - 
//-----------------------------------------------------------------------------
void ClientModeShared::OverrideView( CViewSetup *pSetup )
{
	QAngle camAngles;

	// Let the player override the view.
	CBasePlayer *pPlayer = CBasePlayer::GetLocalPlayer();
	if(!pPlayer)
		return;

	pPlayer->OverrideView( pSetup );

	if( ::input->CAM_IsThirdPerson() )
	{
		Vector cam_ofs;

		::input->CAM_GetCameraOffset( cam_ofs );

		camAngles[ PITCH ] = cam_ofs[ PITCH ];
		camAngles[ YAW ] = cam_ofs[ YAW ];
		camAngles[ ROLL ] = 0;

		Vector camForward, camRight, camUp;
		AngleVectors( camAngles, &camForward, &camRight, &camUp );

		float flSavedZ = pSetup->origin.z;
		pSetup->origin = pPlayer->GetThirdPersonViewPosition();
		pSetup->origin.z -= (pSetup->origin.z - flSavedZ);

		VectorMA( pSetup->origin, -cam_ofs[ ROLL ], camForward, pSetup->origin );

		static ConVarRef c_thirdpersonshoulder( "c_thirdpersonshoulder" );
		if ( c_thirdpersonshoulder.GetBool() )
		{
			static ConVarRef c_thirdpersonshoulderoffset( "c_thirdpersonshoulderoffset" );
			static ConVarRef c_thirdpersonshoulderheight( "c_thirdpersonshoulderheight" );
			static ConVarRef c_thirdpersonshoulderaimdist( "c_thirdpersonshoulderaimdist" );

			// add the shoulder offset to the origin in the cameras right vector
			VectorMA( pSetup->origin, c_thirdpersonshoulderoffset.GetFloat(), camRight, pSetup->origin );

			// add the shoulder height to the origin in the cameras up vector
			VectorMA( pSetup->origin, c_thirdpersonshoulderheight.GetFloat(), camUp, pSetup->origin );

			// adjust the yaw to the aim-point
			camAngles[ YAW ] += RAD2DEG( std::atan(c_thirdpersonshoulderoffset.GetFloat() / (c_thirdpersonshoulderaimdist.GetFloat() + cam_ofs[ ROLL ])) );

			// adjust the pitch to the aim-point
			camAngles[ PITCH ] += RAD2DEG( atan(c_thirdpersonshoulderheight.GetFloat() / (c_thirdpersonshoulderaimdist.GetFloat() + cam_ofs[ ROLL ])) );
		}

		// Override angles from third person camera
		VectorCopy( camAngles, pSetup->angles );
	}
	else if (::input->CAM_IsOrthographic())
	{
		pSetup->m_bOrtho = true;
		float w, h;
		::input->CAM_OrthographicSize( w, h );
		w *= 0.5f;
		h *= 0.5f;
		pSetup->m_OrthoLeft   = -w;
		pSetup->m_OrthoTop    = -h;
		pSetup->m_OrthoRight  = w;
		pSetup->m_OrthoBottom = h;
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
bool ClientModeShared::ShouldDrawEntity(CBaseEntity *pEnt)
{
	return true;
}

bool ClientModeShared::ShouldDrawParticles( )
{
	return true;
}

//-----------------------------------------------------------------------------
// Purpose: Allow weapons to override mouse input (for binoculars)
//-----------------------------------------------------------------------------
void ClientModeShared::OverrideMouseInput( float *x, float *y )
{
	CBasePlayer *pPlayer = CBasePlayer::GetLocalPlayer();
	CBaseCombatWeapon *pWeapon = pPlayer ? pPlayer->GetActiveWeapon() : nullptr;;
	if ( pWeapon )
	{
		pWeapon->OverrideMouseInput( x, y );
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
bool ClientModeShared::ShouldDrawViewModel_Impl()
{
	return true;
}

bool ClientModeShared::ShouldDrawDetailObjects( )
{
	return true;
}

//-----------------------------------------------------------------------------
// Purpose: 
// Output : Returns true on success, false on failure.
//-----------------------------------------------------------------------------
bool ClientModeShared::ShouldDrawCrosshair( void )
{
	return true;
}

//-----------------------------------------------------------------------------
// Purpose: Don't draw the current view entity if we are not in 3rd person
//-----------------------------------------------------------------------------
bool ClientModeShared::ShouldDrawLocalPlayer( CBasePlayer *pPlayer )
{
	if ( pPlayer->IsViewEntity() && !pPlayer->ShouldDrawLocalPlayer() )
		return false;

	return true;
}

//-----------------------------------------------------------------------------
// Purpose: The mode can choose to not draw fog
//-----------------------------------------------------------------------------
bool ClientModeShared::ShouldDrawFog( void )
{
	return true;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void ClientModeShared::AdjustEngineViewport( int& x, int& y, int& width, int& height )
{
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void ClientModeShared::PreRender_Impl( CViewSetup *pSetup )
{
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void ClientModeShared::PostRender()
{
	// Let the particle manager simulate things that haven't been simulated.
	ParticleMgr()->PostRender();
}

void ClientModeShared::PostRenderVGui_Impl()
{
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void ClientModeShared::Update_Impl()
{
	UpdateRumbleEffects( XBX_GetActiveUserId() );
}

//-----------------------------------------------------------------------------
// This processes all input before SV Move messages are sent
//-----------------------------------------------------------------------------

void ClientModeShared::ProcessInput(bool bActive)
{
	GetHud().ProcessInput( bActive );
}

//-----------------------------------------------------------------------------
// Purpose: We've received a keypress from the engine. Return 1 if the engine is allowed to handle it.
//-----------------------------------------------------------------------------
int	ClientModeShared::KeyInput_Impl( int down, ButtonCode_t keynum, const char *pszCurrentBinding )
{
	if ( engine->Con_IsVisible() )
		return 1;

	// Should we start typing a message?
	if ( pszCurrentBinding &&
		( V_strcmp( pszCurrentBinding, "messagemode" ) == 0 ||
		V_strcmp( pszCurrentBinding, "say" ) == 0 ) )
	{
		if ( down )
		{
			StartMessageMode( MM_SAY );
		}
		return 0;
	}
	else if ( pszCurrentBinding &&
		( V_strcmp( pszCurrentBinding, "messagemode2" ) == 0 ||
		V_strcmp( pszCurrentBinding, "say_team" ) == 0 ) )
	{
		if ( down )
		{
			StartMessageMode( MM_SAY_TEAM );
		}
		return 0;
	}

	CBasePlayer *pPlayer = CBasePlayer::GetLocalPlayer();

	if ( IsJoystickCode( keynum ) )
	{
		keynum = GetBaseButtonCode( keynum );
	}

	// If SourceMod menu is open (they use CHudMenu), give it input priority.
	bool bIsHudMenuOpen = false;
	CHudMenu *pHudMenu = GET_HUDELEMENT( CHudMenu );
	bIsHudMenuOpen = ( pHudMenu && pHudMenu->IsMenuOpen() );
	if ( bIsHudMenuOpen && !HudElementKeyInput( down, keynum, pszCurrentBinding ) )
	{
		return 0;
	}

	// if ingame spectator mode, let spectator input intercept key event here
	if( pPlayer &&
		( pPlayer->GetObserverMode() > OBS_MODE_DEATHCAM ) &&
		!HandleSpectatorKeyInput( down, keynum, pszCurrentBinding ) )
	{
		return 0;
	}

	// Let game-specific hud elements get a crack at the key input
	if ( !HudElementKeyInput( down, keynum, pszCurrentBinding ) )
	{
		return 0;
	}

	CBaseCombatWeapon *pWeapon = pPlayer ? pPlayer->GetActiveWeapon() : nullptr;
	if ( pWeapon )
	{
		return pWeapon->KeyInput( down, keynum, pszCurrentBinding );
	}

	return 1;
}

//-----------------------------------------------------------------------------
// Purpose: Helper to find if a binding exists in a possible chain of bindings
//-----------------------------------------------------------------------------
bool ContainsBinding( const char *pszBindingString, const char *pszBinding, bool bSearchAliases /*= false*/ )
{
	if ( !strchr( pszBindingString, ';' ) && !bSearchAliases )
	{
		return !V_stricmp( pszBindingString, pszBinding );
	}
	else
	{
		std::vector< std::string > cmdStrings;
        // Tokenize the binding name
        V_SplitString( pszBindingString, ";", cmdStrings );
		for ( const auto &cmdString : cmdStrings )
		{
			const char* szCmd = cmdString.c_str();
			if ( bSearchAliases )
			{
				// Search for command in any contained aliases. 
				const char* szAliasCmd = engine->AliasToCommandString( szCmd );
				// NOTE: we could use some kind of recursion guard, but recursive aliases already infinite loop 
				// when being processed by the cmd system. 
				if ( szAliasCmd )
				{
					std::string strCmd( ks::nz( szAliasCmd ) );
					V_StripTrailingWhitespace( strCmd.data() ); // Alias adds trailing spaces to commands, strip it here so the compare works
					if ( ContainsBinding( strCmd.data(), pszBinding, true ) )
						return true;
				}
			}

			if ( !V_stricmp( pszBinding, szCmd ) )
			{
				return true;
			}
		}
		return false;
	}
}

void ClientModeShared::UpdateCameraManUIState( int iType, int nOptionalParam, uint64 xuid )
{
	/* Removed for partner depot */
}

void SendCameraManUIStateChange( HltvUiType_t eventType, int nOptionalParam )
{
	// this sends a client command to the server which will then change the server side states and propagate that out to everyone
	CBasePlayer *pPlayer = CBasePlayer::GetLocalPlayer();
	if ( pPlayer && pPlayer->IsActiveCameraMan() )
	{
		char szTemp[ 256 ];
		V_sprintf_safe( szTemp, "cameraman_ui_state %d %d", eventType, nOptionalParam );
		engine->ClientCmd( szTemp );
	}
}

void ClientModeShared::ScoreboardOff()
{
	//SendCameraManUIStateChange( HLTV_UI_SCOREBOARD_OFF );
}

void ClientModeShared::GraphPageChanged()
{
	/* Removed for partner depot */
}

//-----------------------------------------------------------------------------
// Purpose: See if spectator input occurred. Return 0 if the key is swallowed.
//-----------------------------------------------------------------------------
int ClientModeShared::HandleSpectatorKeyInput( int down, ButtonCode_t keynum, const char *pszCurrentBinding )
{
	/* Removed for partner depot */
	return 1;
}

//-----------------------------------------------------------------------------
// Purpose: See if hud elements want key input. Return 0 if the key is swallowed
//-----------------------------------------------------------------------------
int ClientModeShared::HudElementKeyInput( int down, ButtonCode_t keynum, const char *pszCurrentBinding )
{
	if ( GetFullscreenClientMode() && GetFullscreenClientMode() != this &&
		!GetFullscreenClientMode()->HudElementKeyInput( down, keynum, pszCurrentBinding ) )
		return 0;

	if ( CSGameRules() && CSGameRules()->IsEndMatchVotingForNextMap() )
	{
		// this looks messy, but essentially, if the convar is set to true, use the bindings, if not use the raw keys
		if ( down && (( spec_usenumberkeys_nobinds.GetBool() == false && pszCurrentBinding &&
			( ContainsBinding( pszCurrentBinding, "slot1" ) ||
			ContainsBinding( pszCurrentBinding, "slot2" ) ||
			ContainsBinding( pszCurrentBinding, "slot3" ) ||
			ContainsBinding( pszCurrentBinding, "slot4" ) ||
			ContainsBinding( pszCurrentBinding, "slot5" ) ||
			ContainsBinding( pszCurrentBinding, "slot6" ) ||
			ContainsBinding( pszCurrentBinding, "slot7" ) ||
			ContainsBinding( pszCurrentBinding, "slot8" ) ||
			ContainsBinding( pszCurrentBinding, "slot9" ) ||
			ContainsBinding( pszCurrentBinding, "slot10" ) ) )
			||
			( spec_usenumberkeys_nobinds.GetBool() == true &&
			( keynum == KEY_1 ||
			keynum == KEY_2 ||
			keynum == KEY_3 ||
			keynum == KEY_4 ||
			keynum == KEY_5 ||
			keynum == KEY_6 ||
			keynum == KEY_7 ||
			keynum == KEY_8 ||
			keynum == KEY_9 ||
			keynum == KEY_0 ) ) ) )
		{
			int slotnum = 0;
			if ( spec_usenumberkeys_nobinds.GetBool() )
			{
				slotnum = ( keynum - KEY_0 ) - 1;
			}
			else
			{
				char* slotnumberchar = ( char * )pszCurrentBinding + strlen( pszCurrentBinding ) - 1;
				slotnum = atoi( slotnumberchar ) - 1;
			}

			if ( slotnum < 0 )
				slotnum = 10 + slotnum;

			char commandBuffer[32];
			V_snprintf( commandBuffer, sizeof( commandBuffer ), "endmatch_votenextmap %d", slotnum );
			engine->ClientCmd( commandBuffer );

			return 0;
		}
	}

	if ( down && pszCurrentBinding && ContainsBinding( pszCurrentBinding, "radio1" ) )
	{
		/* Removed for partner depot */
		return 0;
	}

	if ( m_pWeaponSelection )
	{
		if ( !m_pWeaponSelection->KeyInput( down, keynum, pszCurrentBinding ) )
		{
			return 0;
		}
	}		

	return 1;
}

//-----------------------------------------------------------------------------
// Purpose: The player has started to type a message
//-----------------------------------------------------------------------------
void ClientModeShared::StartMessageMode( int iMessageModeType )
{
	// Can only show chat UI in multiplayer!!!
	if ( gpGlobals->maxClients == 1 )
	{
		return;
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : *newmap - 
//-----------------------------------------------------------------------------
void ClientModeShared::LevelInit( const char *newmap )
{
	m_pViewport->GetAnimationController()->StartAnimationSequence("LevelInit");

	// Tell the Chat Interface
	if ( m_pChatElement )
	{
		m_pChatElement->LevelInitMap( newmap );
	}

	// we have to fake this event clientside, because clients connect after that
	IGameEvent *event = gameeventmanager->CreateEvent( "game_newmap" );
	if ( event )
	{
		event->SetString("mapname", newmap );
		gameeventmanager->FireEventClientSide( event );
	}

	// Reset any player explosion/shock effects
	CLocalPlayerFilter filter;
	enginesound->SetPlayerDSP( filter, 0, true );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void ClientModeShared::LevelShutdown_Impl( void )
{
	if ( m_pChatElement )
	{
	m_pChatElement->LevelShutdown();
	}

	// Reset any player explosion/shock effects
	CLocalPlayerFilter filter;
	enginesound->SetPlayerDSP( filter, 0, true );
}

void ClientModeShared::Enable()
{
	Layout();
}

void ClientModeShared::Disable()
{
}

void ClientModeShared::Layout( bool bForce /*= false*/)
{
}

#ifdef DEBUG
	ConVar ironsight_scoped_viewmodel_fov( side_registry(), "ironsight_scoped_viewmodel_fov", "54", FCVAR_CHEAT, "The fov of the viewmodel when ironsighted" );
#else
	constexpr auto IRONSIGHT_SCOPED_FOV = 54.0f;
#endif

float ClientModeShared::GetViewModelFOV( void )
{

	CBasePlayer *pPlayer = CBasePlayer::GetLocalPlayer();
	if ( pPlayer )
	{
		CWeaponCSBase *pIronSightWeapon = (CWeaponCSBase*)pPlayer->GetActiveWeapon();
		if ( pIronSightWeapon )
		{
			CIronSightController* pIronSightController = pIronSightWeapon->GetIronSightController();
			if ( pIronSightController && pIronSightController->IsInIronSight() )
			{
				return FLerp( v_viewmodel_fov.GetFloat(),	
					#ifdef DEBUG
						ironsight_scoped_viewmodel_fov.GetFloat(),
					#else
						IRONSIGHT_SCOPED_FOV,
					#endif
				pIronSightController->GetIronSightAmount() );
			}
		}
	}

	return v_viewmodel_fov.GetFloat();
}


bool PlayerNameNotSetYet( const char *pszName )
{
	if ( pszName && pszName[0] )
	{
		// Don't show "unconnected" if we haven't got the players name yet
		if ( StringHasPrefix( pszName, "unconnected" ) )
			return true;
		if ( StringHasPrefix( pszName, "NULLNAME" ) )
			return true;
	}

	return false;
}

void ClientModeShared::FireGameEvent( IGameEvent *event )
{
	ACTIVE_SPLITSCREEN_PLAYER_GUARD( GetSplitScreenPlayerSlot() );

	CBaseHudChat *hudChat = CBaseHudChat::GetHudChat();

	const char *eventname = event->GetName();

	if ( V_strcmp( "player_connect", eventname ) == 0 )
	{

		if ( this == GetFullscreenClientMode() )
			return;
		if ( !hudChat )
			return;
		if ( PlayerNameNotSetYet(event->GetString("name")) )
			return;

		{
			wchar_t wszLocalized[100];
			wchar_t wszPlayerName[MAX_PLAYER_NAME_LENGTH];
			g_pLocalize->ConvertANSIToUnicode( event->GetString("name"), wszPlayerName, sizeof(wszPlayerName) );
			g_pLocalize->ConstructString( wszLocalized, sizeof( wszLocalized ), g_pLocalize->Find( "#game_player_connecting" ), 1, wszPlayerName );

			char szLocalized[100];
			g_pLocalize->ConvertUnicodeToANSI( wszLocalized, szLocalized, sizeof(szLocalized) );

			hudChat->Printf( CHAT_FILTER_JOINLEAVE, "%s", szLocalized );
		}
	}
	else if ( V_strcmp( "player_connect_full", eventname ) == 0 )
	{
		CLocalPlayerFilter filter;
		CBaseEntity::EmitSound( filter, SOUND_FROM_LOCAL_PLAYER, "Music.StopMenuMusic" );
		GameUI().SetBackgroundMusicDesired( false );
	}
	else if ( V_strcmp( "player_disconnect", eventname ) == 0 )
	{

		if ( this == GetFullscreenClientMode() )
			return;
		int userID = event->GetInt("userid");
		CBasePlayer *pPlayer = USERID2PLAYER( userID );

		// don't show disconnects for bots in coop
		if ( CSGameRules() && CSGameRules()->IsPlayingCooperativeGametype() && (pPlayer && pPlayer->IsBot()) )
			return;

		if ( !hudChat || !pPlayer )
			return;
		if ( PlayerNameNotSetYet(event->GetString("name")) )
			return;

		{

			wchar_t wszPlayerName[MAX_DECORATED_PLAYER_NAME_LENGTH];
			CCS_PlayerResource *pCSPR = ( CCS_PlayerResource* )GameResources();
			pCSPR->GetDecoratedPlayerName( pPlayer->entindex(), wszPlayerName, sizeof( wszPlayerName ), ( EDecoratedPlayerNameFlag_t) ( k_EDecoratedPlayerNameFlag_DontUseNameOfControllingPlayer | k_EDecoratedPlayerNameFlag_DontUseAssassinationTargetName ) );

			wchar_t wszReasonBuf[64];
			wchar_t const *wszReason = wszReasonBuf;
			char const *szReasonToken = event->GetString("reason");

			static bool s_bPerfectWorld = !!CommandLine()->FindParm( "-perfectworld" ); // we don't localize reasons in Perfect World because they are supplied by server
			if ( s_bPerfectWorld && !( szReasonToken && szReasonToken[0] == '#' ) )
				wszReason = g_pLocalize->Find( "#SFUI_Disconnect_Title" );
			else
				g_pLocalize->ConvertANSIToUnicode( event->GetString( "reason" ), wszReasonBuf, sizeof( wszReasonBuf ) );

			wchar_t wszLocalized[100];
			g_pLocalize->ConstructString( wszLocalized, sizeof( wszLocalized ), g_pLocalize->Find( "#game_player_left_game" ), 2, wszPlayerName, wszReason );

			char szLocalized[100];
			g_pLocalize->ConvertUnicodeToANSI( wszLocalized, szLocalized, sizeof(szLocalized) );

			hudChat->Printf( CHAT_FILTER_JOINLEAVE, "%s", szLocalized );
		}
	}
	else if ( V_strcmp( "player_fullyjoined", eventname ) == 0 )
	{
		if ( !hudChat )
			return;
		if ( PlayerNameNotSetYet(event->GetString("name")) )
			return;

		wchar_t wszLocalized[100];
		wchar_t wszPlayerName[MAX_PLAYER_NAME_LENGTH];
		g_pLocalize->ConvertANSIToUnicode( event->GetString("name"), wszPlayerName, sizeof(wszPlayerName) );
		g_pLocalize->ConstructString( wszLocalized, sizeof( wszLocalized ), g_pLocalize->Find( "#game_player_joined_game" ), 1, wszPlayerName );

		char szLocalized[100];
		g_pLocalize->ConvertUnicodeToANSI( wszLocalized, szLocalized, sizeof(szLocalized) );

		hudChat->Printf( CHAT_FILTER_JOINLEAVE, "%s", szLocalized );
	}
	else if ( V_strcmp( "player_team", eventname ) == 0 )
	{
		if ( this == GetFullscreenClientMode() )
			return;

		CBasePlayer *pPlayer = USERID2PLAYER( event->GetInt("userid") );
		if ( !hudChat )
			return;
		if ( !pPlayer )
			return;

		bool bDisconnected = event->GetBool("disconnect");

		if ( bDisconnected )
			return;

		int team = event->GetInt( "team" );
		bool bAutoTeamed = event->GetBool( "autoteam", false );
		bool bSilent = event->GetBool( "silent", false );

		const char *pszName = pPlayer->GetPlayerName();
		if ( PlayerNameNotSetYet(pszName) )
			return;

		if ( !bSilent )
		{
			wchar_t wszPlayerName[MAX_PLAYER_NAME_LENGTH];
			g_pLocalize->ConvertANSIToUnicode( pszName, wszPlayerName, sizeof(wszPlayerName) );

			wchar_t wszTeam[64];
			CTeam *pTeam = GetGlobalTeam( team );
			if ( pTeam )
			{
				g_pLocalize->ConvertANSIToUnicode( pTeam->Get_Name(), wszTeam, sizeof(wszTeam) );
			}
			else
			{
				V_snwprintf ( wszTeam, sizeof( wszTeam ) / sizeof( wchar_t ), L"%d", team );
			}

			{
				wchar_t wszLocalized[100];
				if ( bAutoTeamed )
				{
					g_pLocalize->ConstructString( wszLocalized, sizeof( wszLocalized ), g_pLocalize->Find( "#game_player_joined_autoteam" ), 2, wszPlayerName, wszTeam );
				}
				else
				{
					g_pLocalize->ConstructString( wszLocalized, sizeof( wszLocalized ), g_pLocalize->Find( "#game_player_joined_team" ), 2, wszPlayerName, wszTeam );
				}

				char szLocalized[100];
				g_pLocalize->ConvertUnicodeToANSI( wszLocalized, szLocalized, sizeof(szLocalized) );

				hudChat->Printf( CHAT_FILTER_TEAMCHANGE, "%s", szLocalized );
			}
		}

		if ( CBasePlayer::IsLocalPlayer( pPlayer ) )
		{
			ACTIVE_SPLITSCREEN_PLAYER_GUARD_ENT( pPlayer );

			// that's me
			pPlayer->TeamChange( team );
		}
	}
	else if ( V_strcmp( "player_changename", eventname ) == 0 )
	{
		if ( this == GetFullscreenClientMode() )
			return;

		if ( !hudChat )
			return;

		const char *pszOldName = event->GetString("oldname");
		if ( PlayerNameNotSetYet(pszOldName) )
			return;

		wchar_t wszOldName[MAX_PLAYER_NAME_LENGTH];
		g_pLocalize->ConvertANSIToUnicode( pszOldName, wszOldName, sizeof(wszOldName) );

		wchar_t wszNewName[MAX_PLAYER_NAME_LENGTH];
		g_pLocalize->ConvertANSIToUnicode( event->GetString( "newname" ), wszNewName, sizeof(wszNewName) );

		wchar_t wszLocalized[100];
		g_pLocalize->ConstructString( wszLocalized, sizeof( wszLocalized ), g_pLocalize->Find( "#game_player_changed_name" ), 2, wszOldName, wszNewName );

		char szLocalized[100];
		g_pLocalize->ConvertUnicodeToANSI( wszLocalized, szLocalized, sizeof(szLocalized) );

		hudChat->Printf( CHAT_FILTER_NAMECHANGE, "%s", szLocalized );
	}
	else if ( V_strcmp( "teamplay_broadcast_audio", eventname ) == 0 )
	{
		if ( this == GetFullscreenClientMode() )
			return;

		int team = event->GetInt( "team" );

		bool bValidTeam = false;

		if ( (GetLocalTeam() && GetLocalTeam()->GetTeamNumber() == team) )
		{
			bValidTeam = true;
		}

		//If we're in the spectator team then we should be getting whatever messages the person I'm spectating gets.
		if ( bValidTeam == false )
		{
			CBasePlayer *pSpectatorTarget = UTIL_PlayerByIndex( GetSpectatorTarget() );

			if ( pSpectatorTarget && (GetSpectatorMode() == OBS_MODE_IN_EYE || GetSpectatorMode() == OBS_MODE_CHASE) )
			{
				if ( pSpectatorTarget->GetTeamNumber() == team )
				{
					bValidTeam = true;
				}
			}
		}

		//lwss fix
		//if ( team == 0 && GetLocalTeam() > 0 )
		if ( team == 0 && GetLocalPlayerTeam() > 0 )
		{
			bValidTeam = false;
		}

		if ( team == 255 )
		{
			bValidTeam = true;
		}

		if ( bValidTeam == true )
		{
			CLocalPlayerFilter filter;
			const char *pszSoundName = event->GetString("sound");
			CBaseEntity::EmitSound( filter, SOUND_FROM_LOCAL_PLAYER, pszSoundName );
		}
	}
	else if ( V_strcmp( "teamplay_broadcast_audio", eventname ) == 0 )
	{
		if ( this == GetFullscreenClientMode() )
			return;

		int team = event->GetInt( "team" );
		if ( !team || (GetLocalTeam() && GetLocalTeam()->GetTeamNumber() == team) )
		{
			CLocalPlayerFilter filter;
			const char *pszSoundName = event->GetString("sound");
			CBaseEntity::EmitSound( filter, SOUND_FROM_LOCAL_PLAYER, pszSoundName );
		}
	}
	else if ( V_strcmp( "server_cvar", eventname ) == 0 )
	{

		if ( this == GetFullscreenClientMode() )
			return;

		static bool s_bPerfectWorld = !!CommandLine()->FindParm( "-perfectworld" );
		if ( s_bPerfectWorld )
			return; // Perfect World cvars are not printed in client

		char const *szCvarName = event->GetString("cvarname");
		char const * arrIgnoredCvars[] = { "nextlevel" };
		bool bIgnoredCvar = false;
		for ( int ii = 0; ii < std::size( arrIgnoredCvars ); ++ ii )
		{
			if ( !V_stricmp( szCvarName, arrIgnoredCvars[ii] ) )
			{
				bIgnoredCvar = true;
				break;
			}
		}

		if ( !bIgnoredCvar )
		{
			wchar_t wszCvarName[64];
			g_pLocalize->ConvertANSIToUnicode( event->GetString("cvarname"), wszCvarName, sizeof(wszCvarName) );

			wchar_t wszCvarValue[16];
			g_pLocalize->ConvertANSIToUnicode( event->GetString("cvarvalue"), wszCvarValue, sizeof(wszCvarValue) );

			wchar_t wszLocalized[100];
			g_pLocalize->ConstructString( wszLocalized, sizeof( wszLocalized ), g_pLocalize->Find( "#game_server_cvar_changed" ), 2, wszCvarName, wszCvarValue );

			char szLocalized[100];
			g_pLocalize->ConvertUnicodeToANSI( wszLocalized, szLocalized, sizeof(szLocalized) );

			hudChat->Printf( CHAT_FILTER_SERVERMSG, "%s", szLocalized );
		}
	}
	else if ( V_strcmp( "item_found", eventname ) == 0 )
	{
		int iPlayerIndex = event->GetInt( "player" );
		//entityquality_t iItemQuality = event->GetInt( "quality" );
		int iMethod = event->GetInt( "method" );
		int iItemDef = event->GetInt( "itemdef" );
		CBasePlayer *pPlayer = UTIL_PlayerByIndex( iPlayerIndex );
		const GameItemDefinition_t *pItemDefinition = static_cast<const GameItemDefinition_t *>( GetItemSchema()->GetItemDefinition( iItemDef ) );

		if ( !pPlayer || !pItemDefinition )
			return;

		if ( g_PR )
		{
			wchar_t wszPlayerName[MAX_PLAYER_NAME_LENGTH];
			g_pLocalize->ConvertANSIToUnicode( g_PR->GetPlayerName( iPlayerIndex ), wszPlayerName, sizeof( wszPlayerName ) );

			if ( iMethod < 0 || iMethod >= std::size( g_pszItemFoundMethodStrings ) )
			{
				iMethod = 0;
			}

			const char *pszLocString = g_pszItemFoundMethodStrings[iMethod];
			if ( pszLocString )
			{
				wchar_t wszItemFound[256];
				V_swprintf_safe( wszItemFound, L"%ls", g_pLocalize->Find( pszLocString ) );

				wchar_t *colorMarker = wcsstr( wszItemFound, L"::" );
				if ( colorMarker )
				{
					//const char *pszQualityColorString = EconQuality_GetColorString( (EEconItemQuality)iItemQuality );
					//if ( pszQualityColorString )
					//{
					//	hudChat->SetCustomColor( pszQualityColorString );
					//	*(colorMarker+1) = COLOR_CUSTOM;
					//}

					*(colorMarker+1) = wszItemFound[ 0 ];
				}

				// TODO: Update the localization strings to only have two format parameters since that's all we need.
				wchar_t wszLocalizedString[256];
				g_pLocalize->ConstructString( wszLocalizedString, sizeof( wszLocalizedString ), wszItemFound, 3, wszPlayerName, g_pLocalize->Find( pItemDefinition->GetItemBaseName() ), L"" );

				char szLocalized[256];
				g_pLocalize->ConvertUnicodeToANSI( wszLocalizedString, szLocalized, sizeof( szLocalized ) );

				hudChat->ChatPrintf( iPlayerIndex, CHAT_FILTER_SERVERMSG, "%s", szLocalized );
			}
		}		
	}
	else
	{
		DevMsg( 2, "Unhandled GameEvent in ClientModeShared::FireGameEvent - %s\n", event->GetName()  );
	}
}

int ClientModeShared::GetSplitScreenPlayerSlot() const
{
	return 0;
}
