// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

module;
#include "eiface.h"
#include "engine/IEngineTrace.h"
#include "game/client/viewport_panel_names.h"
#include "igameevents.h"
#include "irecipientfilter.h"
#include "networkvar.h"
#include "reflect.h"
#include "responserules/response_types.h"
#include "server_class.h"
#include "shake.h"
#include "studio.h"
#include "tier2/resourceprecacher.h"
#include "usermessages_schema.h"
#include "vphysics/player_controller.h"
#include "vphysics_interface.h"
#include "../ai_activity.h"
#include "../ai_criteria.h"
#include "../baseentity.h"
#include "cs_gamerules.h"
#include "../reflect_datamap.h"
#include "../reflect_sendtable.h"
#include "../shareddefs.h"
#include "../util.h"
#include "csgo_limits.h"
#include "reflect_annotations.h"
#include "../predictable_entity.h"
module ks.server;

import std;
import std.compat;
import ks.core.basetypes;
import ks.core.cmdline;
import ks.core.dbg;
import ks.core.platform;
import ks.core.random;
import ks.core.threadtools;
import ks.core.types;
import ks.core.vprof;
import ks.core.wchartypes;
import ks.game.cstrike15.cs_achievement_constants;
import ks.game.cstrike15.cs_achievementdefs;
import ks.game.cstrike15.cs_player_rank_shared;
import ks.game.cstrike15.cstrike15_gcconstants;
import ks.game.cstrike15.playerdecals_signature;
import ks.game.in_buttons;
import ks.game.iplayeranimstate;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.ssemath;
import ks.math.transform;
import ks.math.vector;
import ks.math.vector2d;
import ks.math.vmatrix;
import ks.platform;
import ks.tier1.bit_ops;
import ks.tier1.convar;
import ks.tier1.cvar;
import ks.tier1.exprevaluator;
import ks.tier1.fmtstr;
import ks.tier1.iconvar;
import ks.tier1.icvar;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import ks.tier1.keyvalues;
import ks.tier1.playerid;
import ks.tier1.reflect_wirevar;
import ks.tier1.registry;
import ks.tier1.strtools;
import ks.tier1.vector_ops;
import :shared_defs;
import :game_system;
import :entity_handle;
import :entity_io;
import :physics;
import :animating;
import :flex;
import :combat_character;
import :breakable;
import :brush;
import :env;
import :effects;
import :tempent;
import :logic;
import :player;
import :gamerules;
import :nav;
import :vscript_glue;
import :weapon_info;
import :entity_list;
import :props;
import :triggers;
import :entity;
import :sound;
import ks.game.ai_activity;
import :sharedvar;
import :reflect_fields;
import :cstrike15.Effects.chicken;
import :cstrike15.weapons;
import :cstrike15.gamerules;
import :cstrike15.nav;
import :cstrike15.player;
import :cstrike15.stats;
import :cstrike15.bot.bot;
import :cstrike15.bot.cs_bot;
import :cstrike15.hostage.cs_simple_hostage;
import :phys_objects;
import :econ.econ_item_schema_minimal;
import :functors;
import ks.game.shareddefs;
import ks.game.gamemovement;
import ks.game.mapentities_shared;
import ks.tier1.map_ops;
import :cs_player_state;
import :entity_kinds;

class BotProfile;
class CAnimationLayer;
class CBaseAnimating;
class CBaseAnimatingOverlay;
class CBaseCombatCharacter;
class CBaseCombatWeapon;
class CBaseEntity;
class CBasePlayer;
class CBaseTempEntity;
class CBaseViewModel;
class CCSBot;
class CCSBotManager;
class CCSPlayer;
class CCSWeaponInfo;
class CConfigurationForHighPriorityUseEntity_t;
class CEconItemAttributeDefinition;
class CEconItemDefinition;
class CEconItemView;
class CEconPersonaDataPublic;
class CEffectData;
class CHintMessageQueue;
class CHostage;
class CItem;
class CNavArea;
class CPaintKit;
class CRecipientFilter;
class CTakeDamageInfo;
class CTeam;
class CUserCmd;
class CWeaponCSBase;
class CWorld;
struct animevent_t;
struct inputdata_t;

using namespace ::ks::reflect;

// TE_PlayerAnimEvent is defined in cs_player.cpp (it needs the TU-local
// CTEPlayerAnimEvent temp entity), so the game TU only gets a declaration.
void TE_PlayerAnimEvent( CBasePlayer *pPlayer, PlayerAnimEvent_t event, int nData );
void CCSPlayer::State_Transition( CSPlayerState newState )
{
	State_Leave();
	State_Enter( newState );
}

void CCSPlayer::State_Enter( CSPlayerState newState )
{
	m_iPlayerState = newState;
	m_pCurStateInfo = State_LookupInfo( newState );

	if ( cs_ShowStateTransitions.GetInt() == -1 || cs_ShowStateTransitions.GetInt() == entindex() )
	{
		if ( m_pCurStateInfo )
			Msg( "ShowStateTransitions: entering '%s'\n", m_pCurStateInfo->m_pStateName );
		else
			Msg( "ShowStateTransitions: entering #%d\n", newState );
	}

	// Initialize the new state.
	if ( m_pCurStateInfo && m_pCurStateInfo->pfnEnterState )
		(this->*m_pCurStateInfo->pfnEnterState )();
}

void CCSPlayer::State_Leave()
{
	if ( m_pCurStateInfo && m_pCurStateInfo->pfnLeaveState )
	{
		(this->*m_pCurStateInfo->pfnLeaveState )();
	}
}

void CCSPlayer::State_PreThink()
{
	if ( m_pCurStateInfo && m_pCurStateInfo->pfnPreThink )
	{
		(this->*m_pCurStateInfo->pfnPreThink )();
	}
}

CCSPlayerStateInfo* CCSPlayer::State_LookupInfo( CSPlayerState state )
{
	// This table MUST match the
	static CCSPlayerStateInfo playerStateInfos[] =
	{
		{ STATE_ACTIVE,			"STATE_ACTIVE",			&CCSPlayer::State_Enter_ACTIVE, nullptr, &CCSPlayer::State_PreThink_ACTIVE },
		{ STATE_WELCOME,		"STATE_WELCOME",		&CCSPlayer::State_Enter_WELCOME, nullptr, &CCSPlayer::State_PreThink_WELCOME },
		{ STATE_PICKINGTEAM,	"STATE_PICKINGTEAM",	&CCSPlayer::State_Enter_PICKINGTEAM, nullptr,	&CCSPlayer::State_PreThink_OBSERVER_MODE },
		{ STATE_PICKINGCLASS,	"STATE_PICKINGCLASS",	&CCSPlayer::State_Enter_PICKINGCLASS, nullptr,	&CCSPlayer::State_PreThink_OBSERVER_MODE },
		{ STATE_DEATH_ANIM,		"STATE_DEATH_ANIM",		&CCSPlayer::State_Enter_DEATH_ANIM,	nullptr, &CCSPlayer::State_PreThink_DEATH_ANIM },
		{ STATE_DEATH_WAIT_FOR_KEY,	"STATE_DEATH_WAIT_FOR_KEY",	&CCSPlayer::State_Enter_DEATH_WAIT_FOR_KEY,	nullptr, &CCSPlayer::State_PreThink_DEATH_WAIT_FOR_KEY },
		{ STATE_OBSERVER_MODE,	"STATE_OBSERVER_MODE",	&CCSPlayer::State_Enter_OBSERVER_MODE,	nullptr, &CCSPlayer::State_PreThink_OBSERVER_MODE },
		{ STATE_GUNGAME_RESPAWN, "STATE_GUNGAME_RESPAWN", &CCSPlayer::State_Enter_GUNGAME_RESPAWN, nullptr, &CCSPlayer::State_PreThink_GUNGAME_RESPAWN },
		{ STATE_DORMANT,		"STATE_DORMANT",		nullptr, nullptr, nullptr },
	};

	for ( int i=0; i < std::size( playerStateInfos ); i++ )
	{
		if ( playerStateInfos[i].m_iPlayerState == state )
			return &playerStateInfos[i];
	}

	return nullptr;
}

void CCSPlayer::PhysObjectSleep()
{
	IPhysicsObject *pObj = VPhysicsGetObject();
	if ( pObj )
		pObj->Sleep();
}

void CCSPlayer::PhysObjectWake()
{
	IPhysicsObject *pObj = VPhysicsGetObject();
	if ( pObj )
		pObj->Wake();
}

void CCSPlayer::State_Enter_WELCOME()
{
	StartObserverMode( OBS_MODE_ROAMING );

	// Important to set MOVETYPE_NONE or our physics object will fall while we're sitting at one of the intro cameras.
	SetMoveType( MOVETYPE_NONE );
	AddSolidFlags( FSOLID_NOT_SOLID );

	PhysObjectSleep();

	const ConVar *hostname = cvar->FindVar( "hostname" );
	const char *title = (hostname ) ? hostname->GetString() : "MESSAGE OF THE DAY";

	// this is where we send the string table data down to the client
	// NOTE, we dont' show the panel here, we just send the data, the naming is bad....

	// Show info panel (if it's not a simple demo map ).
	if ( !CSGameRules()->IsLogoMap() )
	{
		const bool enableMOTD = true;
		if ( CommandLine()->FindParm( "-makereslists" ) ) // don't show the MOTD when making reslists
		{
			engine->ClientCommand( edict(), "jointeam 3\n" );
		}
		else if ( enableMOTD )
		{
			KeyValues *data = new KeyValues("data" );
			data->SetString( "title", title );		// info panel title
			data->SetString( "type", "1" );			// show userdata from stringtable entry
			data->SetString( "msg",	"motd" );		// use this stringtable entry
			// [Forrest] Replaced text window command string with TEXTWINDOW_CMD enumeration
			// of options.  Passing a command string is dangerous and allowed a server network
			// message to run arbitrary commands on the client.
			data->SetInt( "cmd", TEXTWINDOW_CMD_JOINGAME );	// exec this command if panel closed

			ShowViewPortPanel( PANEL_INFO, true, data );

			data->deleteThis();
		}
	}
}

void CCSPlayer::State_PreThink_WELCOME()
{
	// Verify some state.
	contract_assert( IsSolidFlagSet( FSOLID_NOT_SOLID ) );

	// Update whatever intro camera it's at.
	if( m_pIntroCamera && (gpGlobals->curtime >= m_fIntroCamTime ) )
	{
		MoveToNextIntroCamera();
	}
}

void CCSPlayer::State_Enter_PICKINGTEAM()
{
	ShowViewPortPanel( "team" ); // show the team menu
}

void CCSPlayer::State_Enter_DEATH_ANIM()
{
	if ( HasWeapons() )
	{
		// we drop the guns here because weapons that have an area effect and can kill their user
		// will sometimes crash coming back from CBasePlayer::Killed() if they kill their owner because the
		// player class sometimes is freed. It's safer to manipulate the weapons once we know
		// we aren't calling into any of their code anymore through the player pointer.
		PackDeadPlayerItems();
	}

	// Used for a timer.
	m_flDeathTime = gpGlobals->curtime;

	m_bAbortFreezeCam = false;

	StartObserverMode( OBS_MODE_DEATHCAM );	// go to observer mode
	RemoveEffects( EF_NODRAW );	// still draw player body

	if ( mp_forcecamera.GetInt() == OBS_ALLOW_NONE )
	{
		color32_s clr = {0,0,0,255};
		UTIL_ScreenFade( this, clr, 0.3f, 3, FFADE_OUT | FFADE_STAYOUT );

		//Don't perform any freezecam stuff if we are fading to black
		State_Transition( STATE_DEATH_WAIT_FOR_KEY );
	}

	if ( m_bKilledByHeadshot )
	{
		m_iDeathPostEffect = 15; // POST_EFFECT_DEATH_CAM_HEADSHOT;
	}
	else
	{
		m_iDeathPostEffect = 14; // POST_EFFECT_DEATH_CAM_BODYSHOT;
	}
}

void CCSPlayer::State_PreThink_DEATH_ANIM()
{
	if ( IsAlive() )
		return;

	// If the anim is done playing, go to the next state (waiting for a keypress to
	// either respawn the guy or put him into observer mode ).
	if ( GetFlags() & FL_ONGROUND )
	{
		float flForward = GetAbsVelocity().Length() - 20;
		if (flForward <= 0 )
		{
			SetAbsVelocity( vec3_origin );
		}
		else
		{
			Vector vAbsVel = GetAbsVelocity();
			VectorNormalize( vAbsVel );
			vAbsVel *= flForward;
			SetAbsVelocity( vAbsVel );
		}
	}

	float flDeathDelayDefault = spec_freeze_deathanim_time.GetFloat();
	//float flDeathDelayDefault = CS_DEATH_ANIMATION_TIME;

	CBaseEntity* pKiller = GetObserverTarget();

	// there is a bug here where if you are spectating another player and they die, you won't see the death anim because the deathanim delay is so show
	// we need to find a way to differentiate from the local player and a player that you are spectating.  this doesn't work below
	//if ( GetObserverMode() == OBS_MODE_DEATHCAM && pKiller && pKiller != this )
	//	flDeathDelayDefault = CS_DEATH_ANIMATION_TIME;

	float fDeathEnd = m_flDeathTime + flDeathDelayDefault;
	float fFreezeEnd = fDeathEnd + spec_freeze_traveltime.GetFloat() + spec_freeze_time.GetFloat();
	float fFreezeLock = fDeathEnd + spec_freeze_time_lock.GetFloat();

	// if we use repsawn waves, its time to respawn and we are ABLE to respawn, then do so
	// otherwise, just check to see if we are able to respawn
	bool bShouldRespawnNow = IsAbleToInstantRespawn();
	if ( CSGameRules() && !CSGameRules()->IsWarmupPeriod() && mp_use_respawn_waves.GetBool() && CSGameRules()->GetNextRespawnWave( GetTeamNumber(), nullptr ) > gpGlobals->curtime )
		bShouldRespawnNow = false;

	// transition to Freezecam mode once the death animation is complete
	if ( gpGlobals->curtime >= fDeathEnd )
	{
		if ( !m_bAbortFreezeCam && gpGlobals->curtime < fFreezeEnd && ( GetObserverMode() != OBS_MODE_FREEZECAM ) )
		{
			CPlantedC4* pPlantedC4 = pKiller ? entity_cast<CPlantedC4>( pKiller ) : nullptr;

			if ( pPlantedC4 == nullptr )
			{
				// before we can replay, we need to freezecam for a little while (1-2 seconds) to let the player see the killer and output the stats
				StartObserverMode( OBS_MODE_FREEZECAM );
			}
		}
		else if(GetObserverMode() == OBS_MODE_FREEZECAM )
		{
			if ( m_bAbortFreezeCam && ( mp_forcecamera.GetInt() != OBS_ALLOW_NONE || CSGameRules()->IsWarmupPeriod() ) )
			{
				if ( bShouldRespawnNow )
				{
					// Respawn in gun game progressive
					State_Transition( STATE_GUNGAME_RESPAWN );
				}
				else
				{
					State_Transition( STATE_OBSERVER_MODE );
				}
			}
		}
	}

	// Don't transfer to observer state until the freeze cam is done
	// Players in competitive mode may bypass this mode with a key press
	if ( ( gpGlobals->curtime > fFreezeEnd ) ||
	     ( gpGlobals->curtime > fFreezeLock && ( m_nButtons & ~IN_SCORE ) && mp_deathcam_skippable.GetBool() ) ||
		 m_bIsRespawningForDMBonus )
	{
		if ( bShouldRespawnNow )
		{
			// Transition to respawn in gun game progressive
			State_Transition( STATE_GUNGAME_RESPAWN );
		}
		else
		{
			State_Transition( STATE_OBSERVER_MODE );
		}
	}
}

bool CCSPlayer::StartHltvReplayEvent( const ClientReplayEventParams_t &params )
{
	float flEventTime = params.m_flEventTime;
	int nPrimaryTargetEntIndex = params.m_nPrimaryTargetEntIndex;

	if ( params.m_nEventType == ks::net::REPLAY_EVENT_DEATH )
	{
		flEventTime = GetDeathTime();

		if ( flEventTime < gpGlobals->curtime - 10.0f )
			return false;

		if ( IsAlive() )
		{
			DevMsg( "Player is active, replaying last kill will interfere with the gameplay" );
			return false;
		}
		nPrimaryTargetEntIndex = params.m_nPrimaryTargetEntIndex > 0 ? params.m_nPrimaryTargetEntIndex : m_nLastKillerIndex;
	}

	float flPostEventAnimTime = spec_replay_winddown_time.GetFloat();
	static ConVarRef spec_replay_leadup_time( "spec_replay_leadup_time" );
	float flPreEventReplayLength = spec_replay_leadup_time.GetFloat();
	float flReplayStartTime = flEventTime - flPreEventReplayLength;
	float flReplayEndTime = flEventTime + flPostEventAnimTime;
	float flCurTime = gpGlobals->curtime;
	float flDelay = flCurTime - flReplayStartTime;

	if ( flDelay < 1.0f )
	{
		DevMsg( "Cannot replay with a delay of %.2f sec\n", flDelay );
		return false;
	}

	HltvReplayParams_t hltvReplay;
	hltvReplay.m_nPrimaryTargetEntIndex = nPrimaryTargetEntIndex;
	hltvReplay.m_flDelay = flDelay;
	hltvReplay.m_flStopAt = flReplayEndTime - flCurTime;
	int nPlayerEntIndex = this->entindex();
	if ( hltvReplay.m_nPrimaryTargetEntIndex > 0  // there is someone to observe in replay
		 && hltvReplay.m_flStopAt > 1.0f - flDelay // the replay should last a bit
	)
	{
		m_bAbortFreezeCam = true;

		if ( params.m_flSlowdownRate > 0.125f && params.m_flSlowdownRate < 8.0f && params.m_flSlowdownLength > 1.0f / 1024.0f )
		{
			hltvReplay.m_flSlowdownRate = params.m_flSlowdownRate;
			hltvReplay.m_flSlowdownBeginAt = flEventTime - flCurTime - params.m_flSlowdownLength;
			hltvReplay.m_flSlowdownEndAt = flEventTime - flCurTime;
		}

		// it only makes sense to replay if we have at least 1+ seconds of footage
		return engine->StartClientHltvReplay( nPlayerEntIndex - 1, hltvReplay );
	}
	else
	{
		DevMsg( "Cannot replay: last killer %d, player %d, stop at %g, delay %g\n", ( int )nPrimaryTargetEntIndex, nPlayerEntIndex, hltvReplay.m_flStopAt, hltvReplay.m_flDelay );
		return false;
	}
}

void CCSPlayer::State_Enter_DEATH_WAIT_FOR_KEY()
{
	// Remember when we died, so we can automatically put them into observer mode
	// if they don't hit a key soon enough.

	m_lifeState = LIFE_DEAD;

	StopAnimation();

	// Don't do this.  The ragdoll system expects to be able to read from this player on
	// the next update and will read it at the new origin if this is set.
	// Since it is more complicated to redesign the ragdoll system to not need that data
	// it is easier to cause a less obvious bug than popping ragdolls
	//AddEffects( EF_NOINTERP );
}

void CCSPlayer::State_PreThink_DEATH_WAIT_FOR_KEY()
{
	// once we're done animating our death and we're on the ground, we want to set movetype to None so our dead body won't do collisions and stuff anymore
	// this prevents a bug where the dead body would go to a player's head if he walked over it while the dead player was clicking their button to respawn
	if ( GetMoveType() != MOVETYPE_NONE && (GetFlags() & FL_ONGROUND ) )
		SetMoveType( MOVETYPE_NONE );

	// if the player has been dead for one second longer than allowed by forcerespawn,
	// forcerespawn isn't on. Send the player off to an intermission camera until they
	// choose to respawn.

	bool fAnyButtonDown = (m_nButtons & ~IN_SCORE ) != 0;
	if ( mp_forcecamera.GetInt() == OBS_ALLOW_NONE )
		fAnyButtonDown = false;

	// after a certain amount of time switch to observer mode even if they don't press a key.
	else if (gpGlobals->curtime >= (m_flDeathTime + DEATH_ANIMATION_TIME + 3.0 ) )
	{
		fAnyButtonDown = true;
	}

	if ( fAnyButtonDown )
	{
		// if we use repsawn waves, its time to respawn and we are ABLE to respawn, then do so
		// otherwise, just check to see if we are able to respawn
		bool bShouldRespawnNow = IsAbleToInstantRespawn();
		if ( mp_use_respawn_waves.GetBool() && CSGameRules() && CSGameRules()->GetNextRespawnWave( GetTeamNumber(), nullptr ) > gpGlobals->curtime )
			bShouldRespawnNow = false;

		if ( bShouldRespawnNow )
		{
			// Early out transition to respawn when playing death animation
			State_Transition( STATE_GUNGAME_RESPAWN );
		}
		else
		{

			State_Transition( STATE_OBSERVER_MODE );
		}
	}
}

void CCSPlayer::State_Enter_OBSERVER_MODE()
{
	// do we have fadetoblack on? (need to fade their screen back in )
	if ( mp_forcecamera.GetInt() == OBS_ALLOW_NONE )
	{
		color32_s clr = { 0,0,0,255 };
		UTIL_ScreenFade( this, clr, 0, 0, FFADE_IN | FFADE_PURGE );
	}

	m_iDeathPostEffect = 0;

	int observerMode = m_iObserverLastMode;
	if ( IsNetClient() )
	{
		const char *pIdealMode = engine->GetClientConVarValue( entindex(), "cl_spec_mode" );
		if ( pIdealMode )
		{
			int nIdealMode = std::atoi( pIdealMode );

			if ( nIdealMode < OBS_MODE_IN_EYE )
			{
				nIdealMode = OBS_MODE_IN_EYE;
			}
			else if ( nIdealMode > OBS_MODE_ROAMING )
			{
				nIdealMode = OBS_MODE_ROAMING;
			}

			observerMode = nIdealMode;
		}
	}

	StartObserverMode( observerMode );

	PhysObjectSleep();
}

void CCSPlayer::State_Leave_OBSERVER_MODE()
{
	m_bCanControlObservedBot = false;
}

void CCSPlayer::State_PreThink_OBSERVER_MODE()
{
// 	// check here first to see if we are on a team, our class isn't 0 ( that means we just spawn for the first time int he game) and our respawn wave lets us respawn
// 	// if we use repsawn waves, its time to respawn and we are ABLE to respawn, then do so
// 	// otherwise, just check to see if we are able to respawn
// 	bool bShouldRespawnNow = ( PlayerClass() != 0 && GetTeamNumber() > TEAM_SPECTATOR && mp_use_respawn_waves.GetBool() && CSGameRules() && CSGameRules()->GetNextRespawnWave( GetTeamNumber(), NULL ) <= gpGlobals->curtime ) && IsAbleToInstantRespawn();
// 	if ( bShouldRespawnNow )
// 	{
// 		State_Transition( STATE_GUNGAME_RESPAWN );
// 		return;
// 	}

	// Make sure nobody has changed any of our state.
//	Assert( GetMoveType() == MOVETYPE_FLY );
	contract_assert( m_takedamage == DAMAGE_NO );
	contract_assert( IsSolidFlagSet( FSOLID_NOT_SOLID ) );
//	Assert( IsEffectActive( EF_NODRAW ) );

	// Must be dead.
	contract_assert( m_lifeState == LIFE_DEAD );
	contract_assert( pl.deadflag );

	m_bCanControlObservedBot = false;
	if ( GetObserverMode() >= OBS_MODE_IN_EYE )
	{
		CCSBot * pBot = ToCSBot( GetObserverTarget() );
		if ( CanControlBot(pBot ) )
		{
			m_bCanControlObservedBot = true;
		}
	}
}

void CCSPlayer::State_Enter_GUNGAME_RESPAWN()
{
	TryGungameRespawn();
}

void CCSPlayer::TryGungameRespawn()
{
	int nPlayerEntIndex = this->entindex();
	if ( engine->GetClientHltvReplayDelay( nPlayerEntIndex - 1 ) == 0 )
	{
		// no delay, we can actually respawn
		if ( !m_bRespawning )
		{
			// Perform the respawn of the player in gun game progressive
			m_bRespawning = true;
			State_Transition( STATE_ACTIVE );
			respawn( this, false );
			m_nButtons = 0;
			SetNextThink( TICK_NEVER_THINK );

			int nTeamCheck = CSGameRules()->IsHostageRescueMap() ? TEAM_TERRORIST : TEAM_CT;
			//int nOtherTeam = IsHostageRescueMap() ? TEAM_CT : TEAM_TERRORIST;
			if ( (CSGameRules()->IsPlayingCoopGuardian() && GetTeamNumber() == nTeamCheck) ||
				 CSGameRules()->IsPlayingCoopMission() && GetTeamNumber() == TEAM_CT)
			{
				GiveHealthAndArmorForGuardianMode( false );
			}
		}
	}
}

void CCSPlayer::State_PreThink_GUNGAME_RESPAWN()
{
	TryGungameRespawn();
}

void CCSPlayer::State_Enter_PICKINGCLASS()
{
	if ( CommandLine()->FindParm( "-makereslists" ) ) // don't show the menu when making reslists
	{
		engine->ClientCommand( edict(), "joinclass\n" );
		return;
	}

	// go to spec mode, if dying keep deathcam
	if ( GetObserverMode() == OBS_MODE_DEATHCAM )
	{
		StartObserverMode( OBS_MODE_DEATHCAM );
	}

	m_iClass = (int )CS_CLASS_NONE;

	PhysObjectSleep();

	// show the class menu:
	if ( ( GetTeamNumber() == TEAM_TERRORIST )
		||  ( GetTeamNumber() == TEAM_CT ) )
	{
		engine->ClientCommand( edict(), "joinclass\n" );
	}
	else
	{
		HandleCommand_JoinClass();
	}
}

void CCSPlayer::State_Enter_ACTIVE()
{
	SetMoveType( MOVETYPE_WALK );
	RemoveSolidFlags( FSOLID_NOT_SOLID );
	m_Local.m_iHideHUD = 0;
	PhysObjectWake();

	SetPendingTeamNum( GetTeamNumber() );

	m_bRespawning = false;
}

void CCSPlayer::State_PreThink_ACTIVE()
{
	// Calculate timeout for gun game immunity
	ConVarRef mp_respawn_immunitytime( "mp_respawn_immunitytime" );
	float flImmuneTime = mp_respawn_immunitytime.GetFloat();
	if ( flImmuneTime > 0 || ( CSGameRules() && CSGameRules()->IsWarmupPeriod() ) )
	{
		if ( m_bGunGameImmunity )
		{
			if ( gpGlobals->curtime > m_fImmuneToGunGameDamageTime )
			{
				// Player immunity has timed out
				ClearGunGameImmunity();
				m_fJustLeftImmunityTime = gpGlobals->curtime + 2.0f;

			}
			// or if we've moved and there's more than 1s of immunity left. Check for 1s because the above case adds 1s.
			else if ( IsAbleToInstantRespawn() && m_bHasMovedSinceSpawn && ( m_fImmuneToGunGameDamageTime - gpGlobals->curtime > 1.0f ) )
			{
				m_fImmuneToGunGameDamageTime = gpGlobals->curtime + 1.0f;
			}
		}

		// track that we just left immunity
		if( m_fJustLeftImmunityTime != 0.0f && gpGlobals->curtime > m_fJustLeftImmunityTime )
		{
			m_fJustLeftImmunityTime = 0.0f;
		}
	}

	// track low health achievement
	if( m_lowHealthGoalTime != 0.0f && gpGlobals->curtime > m_lowHealthGoalTime )
	{
		m_lowHealthGoalTime = 0.0f;
		AwardAchievement(CSStillAlive );
	}

	// We only allow noclip here only because noclip is useful for debugging.
	// It would be nice if the noclip command set some flag so we could tell that they
	// did it intentionally.
	if ( IsEFlagSet( EFL_NOCLIP_ACTIVE ) )
	{
//		Assert( GetMoveType() == MOVETYPE_NOCLIP );
	}
	else
	{
//		Assert( GetMoveType() == MOVETYPE_WALK );
	}

	contract_assert( !IsSolidFlagSet( FSOLID_NOT_SOLID ) );
}

bool CCSPlayer::StartObserverMode_Impl( int mode )
{
	if ( !BaseClass::StartObserverMode_Impl( mode ) )
		return false;

	// When you enter observer mode, you are no longer planting the bomb or crouch-jumping.
	m_bDuckOverride = false;
	m_duckUntilOnGround = false;

	return true;
}

bool CCSPlayer::SetObserverTarget_Impl(CBaseEntity *target)
{
	if ( target )
	{
		CCSPlayer *pPlayer = entity_cast<CCSPlayer>( target );
		if ( pPlayer )
			pPlayer->RefreshCarriedHostage( false );
	}

	return BaseClass::SetObserverTarget_Impl(target);
}

void CCSPlayer::ValidateCurrentObserverTarget_Impl( void )
{
	if ( !m_bForcedObserverMode )
	{
		CCSPlayer *pPlayer = ToCSPlayer( m_hObserverTarget.Get() );
		if ( IsValidObserverTarget( pPlayer ) && ( pPlayer->IsTaunting() && pPlayer->IsThirdPersonTaunt() ) )
		{
			ForceObserverMode( OBS_MODE_CHASE );
		}
	}

	BaseClass::ValidateCurrentObserverTarget_Impl();
}

void CCSPlayer::CheckObserverSettings_Impl( void )
{
	BaseClass::CheckObserverSettings_Impl();

	if ( m_bForcedObserverMode )
	{
		CCSPlayer *pPlayer = ToCSPlayer( m_hObserverTarget.Get() );
		if ( IsValidObserverTarget( pPlayer ) && !( pPlayer->IsTaunting() && pPlayer->IsThirdPersonTaunt() ) )
		{
			SetObserverMode( m_iObserverLastMode ); // switch to last mode
			m_bForcedObserverMode = false;	// disable force mode
		}
	}
}

void CCSPlayer::Weapon_Equip_Impl( CBaseCombatWeapon *pWeapon )
{
	CWeaponCSBase *pCSWeapon = entity_cast<CWeaponCSBase>( pWeapon );
	if ( pCSWeapon )
	{
		// For rifles, pistols, or the knife, drop our old weapon in this slot.
		if ( pCSWeapon->GetSlot() == WEAPON_SLOT_RIFLE ||
			pCSWeapon->GetSlot() == WEAPON_SLOT_PISTOL )
		{
			CBaseCombatWeapon *pDropWeapon = Weapon_GetSlot( pCSWeapon->GetSlot() );
			if ( pDropWeapon )
			{
				CSWeaponDrop( pDropWeapon, false, true );
			}
		}
		else if( pCSWeapon->GetWeaponType() == WEAPONTYPE_GRENADE || pCSWeapon->GetWeaponType() == WEAPONTYPE_STACKABLEITEM )
		{
			//if we already have this weapon, just add the ammo and destroy it
			if( Weapon_OwnsThisType( pCSWeapon->GetClassname() ) )
			{
				Weapon_EquipAmmoOnly( pWeapon );
				UTIL_Remove( pCSWeapon );

				RecalculateCurrentEquipmentValue();
				return;
			}
		}

		pCSWeapon->SetSolidFlags( FSOLID_NOT_SOLID );
 		pCSWeapon->SetOwnerEntity( this );
	}

	BaseClass::Weapon_Equip_Impl( pWeapon );

	// old players don't know how to unhide their world models a little bit into their deploys,
	// because old players don't have deploy animations at all.
	if ( !m_bUseNewAnimstate && pWeapon && pWeapon->GetWeaponWorldModel() )
	{
		pWeapon->ShowWeaponWorldModel( true );
	}

	RecalculateCurrentEquipmentValue();
}

bool CCSPlayer::Weapon_CanUse_Impl( CBaseCombatWeapon *pBaseWeapon )
{
	CWeaponCSBase *pWeapon = entity_cast<CWeaponCSBase>( pBaseWeapon );

	if ( pWeapon )
	{
		// we don't want bots picking up items for players in the world
		if ( IsBot() && CSGameRules() && CSGameRules()->IsPlayingCoopMission() )
		{
			if ( pWeapon->IsConstrained() || pWeapon->IsA( WEAPON_TAGRENADE ) )
				return false;
		}

		if ( pWeapon->IsA(WEAPON_TASER) && !pWeapon->HasAnyAmmo() )
			return false;

		if ( CanAcquire( pWeapon->GetCSWeaponID(), AcquireMethod::PickUp ) != AcquireResult::Allowed )
			return false;

		bool bAllowCustomKnifeSpawns = false;

		if ( !bAllowCustomKnifeSpawns && pWeapon->IsMeleeWeapon() && pWeapon->GetEconItemView() &&
			 !( pWeapon->GetEconItemView()->GetItemDefinition()->IsDefaultSlotItem() || pWeapon->GetEconItemView()->GetItemID() != 0 || FClassnameIs( pWeapon, "weapon_knifegg" ) ) )
		{
			return false;
		}
	}

	return true;
}

extern int gEvilImpulse101;
bool CCSPlayer::BumpWeapon_Impl( CBaseCombatWeapon *pBaseWeapon )
{
	CWeaponCSBase *pWeapon = entity_cast<CWeaponCSBase>( pBaseWeapon );
	if ( !pWeapon )
	{
		contract_assert( !pWeapon );
		pBaseWeapon->AddSolidFlags( FSOLID_NOT_SOLID );
		pBaseWeapon->AddEffects( EF_NODRAW );
		Weapon_Equip( pBaseWeapon );
		return true;
	}

	CBaseCombatCharacter *pOwner = pWeapon->GetOwner();

	// Can I have this weapon type?
	if ( pOwner || !Weapon_CanUse( pWeapon ) || !g_pGameRules->CanHavePlayerItem( this, pWeapon ) )
	{
		if ( gEvilImpulse101 || CSGameRules()->IsPlayingGunGameDeathmatch() )
		{
			UTIL_Remove( pWeapon );
		}
		return false;
	}

	// Even if we already have a grenade in this slot, we can pickup another one if we don't already
	// own this type of grenade.
	bool bPickupGrenade =  ( pWeapon->GetWeaponType() == WEAPONTYPE_GRENADE );

	bool bStackableItem =  ( pWeapon->GetWeaponType() == WEAPONTYPE_STACKABLEITEM );
	/*
	// ----------------------------------------
	// If I already have it just take the ammo
	// ----------------------------------------
	if ( !bPickupGrenade && Weapon_SlotOccupied( pWeapon ) )
	{
		Weapon_EquipAmmoOnly( pWeapon );
		// Only remove me if I have no ammo left
		// Can't just check HasAnyAmmo because if I don't use clips, I want to be removed,
		if ( pWeapon->UsesClipsForAmmo1() && pWeapon->HasPrimaryAmmo() )
			return false;

		UTIL_Remove( pWeapon );
		return false;
	}
	*/

	if ( HasShield() && pWeapon->CanBeUsedWithShield() == false )
		 return false;

	bool bPickupTaser = ( pWeapon->IsA( WEAPON_TASER ) );
	if ( bPickupTaser )
	{
		CBaseCombatWeapon *pOwnedTaser = CSWeapon_OwnsThisType( pWeapon->GetEconItemView() );
		if ( pOwnedTaser )
			return false;
	}

	bool bPickupC4 = ( pWeapon->GetWeaponType() == WEAPONTYPE_C4 );
	if ( bPickupC4 )
	{
		// we're only allowed to pick up one c4 at a time
		CBaseCombatWeapon *pC4 = Weapon_OwnsThisType( "weapon_c4" );
		if ( pC4 )
			return false;

		// see if we're trying to pick up the bomb without being able to "see" it
		// prevent picking it up through a thin wall
		float flDist = (pWeapon->GetAbsOrigin() - GetAbsOrigin()).AsVector2D().Length();
		if ( flDist > 34 )
		{
			trace_t tr;
			UTIL_TraceLine( pWeapon->GetAbsOrigin(), EyePosition(), MASK_VISIBLE, this, COLLISION_GROUP_DEBRIS, &tr );
			if ( tr.fraction < 1.0 )
				return false;
		}
	}

	// don't let AFK players catch the bomb
	if ( bPickupC4 && !m_bHasMovedSinceSpawn && CSGameRules()->GetRoundElapsedTime() > sv_spawn_afk_bomb_drop_time.GetFloat()
		 && !CSGameRules()->IsPlayingCoopMission() )
	{
		return false;
	}

//	bool bPickupCarriableItem = ( pWeapon->GetCSWpnData().m_WeaponType == WEAPONTYPE_CARRIABLEITEM );
//	if ( bPickupCarriableItem && Weapon_SlotOccupied( pWeapon ) )
//	{
//		CBaseCarribleItem *pPickupItem = static_cast<CBaseCarribleItem*>(pWeapon);
//		if ( pPickupItem )
//		{
//			CBaseCarribleItem *pOwnedItem = static_cast<CBaseCarribleItem*>(Weapon_OwnsThisType( pPickupItem->GetClassname(), pPickupItem->GetSubType() ));
//			if ( pOwnedItem && pOwnedItem->GetCurrentItems() < pOwnedItem->GetMaxItems() )
//			{
//				pOwnedItem->AddAmmo( pPickupItem->GetCurrentItems() );
//				UTIL_Remove( pPickupItem );
//			}
//
//			return false;
//		}
//	}

	if( bPickupC4 || bStackableItem || bPickupGrenade || bPickupTaser || /*bPickupCarriableItem || */ !Weapon_SlotOccupied( pWeapon ) )
	{
		// we have to do this here because picking up weapons placed in the world don't have their clips set
		// TODO: give the weapon a clip on spawn and not when picked up!
		if ( !pWeapon->GetPreviousOwner() )
			StockPlayerAmmo( pWeapon );

		SetPickedUpWeaponThisRound( true );
		pWeapon->CheckRespawn();

		pWeapon->AddSolidFlags( FSOLID_NOT_SOLID );
		pWeapon->AddEffects( EF_NODRAW );

		CCSPlayer* donor = pWeapon->GetDonor();
		if (donor )
		{
			CCS_GameStats.Event_PlayerDonatedWeapon(donor );
			pWeapon->SetDonor(nullptr );
		}

		Weapon_Equip( pWeapon );

		// Made obsolete when ammo was moved from player to weapon
// 		int iExtraAmmo = pWeapon->GetExtraAmmoCount();
//
// 		if( iExtraAmmo /*&& !bPickupGrenade*/ /*&& !bPickupCarriableItem*/ )
// 		{
// 			//Find out the index of the ammo
// 			int iAmmoIndex = pWeapon->GetPrimaryAmmoType();
//
// 			if( iAmmoIndex != -1 )
// 			{
// 				//Remove the extra ammo from the weapon
// 				pWeapon->SetExtraAmmoCount(0 );
//
// 				//Give it to the player
// 				SetAmmoCount( iExtraAmmo, iAmmoIndex );
// 			}
// 		}

		bool bIsSilentPickup = ShouldPickupItemSilently( this );
		IGameEvent * event = gameeventmanager->CreateEvent( "item_pickup" );
		if( event )
		{
			const char *weaponName = pWeapon->GetClassname();
			if ( IsWeaponClassname( weaponName ) )
			{
				weaponName += WEAPON_CLASSNAME_PREFIX_LENGTH;
			}
			event->SetInt( "userid", GetUserID() );
			event->SetString( "item", weaponName );
			event->SetBool( "silent", bIsSilentPickup );
			gameeventmanager->FireEvent( event );
		}

		if ( !bIsSilentPickup )
			EmitSound( "Player.PickupWeapon" );

		return true;
	}

	return false;
}

void CCSPlayer::ResetStamina( void )
{
	m_flStamina = 0.0f;
}

void CCSPlayer::RescueZoneTouch( inputdata_t &inputdata )
{
	m_bInHostageRescueZone = true;
	if ( GetTeamNumber() == TEAM_CT && !(m_iDisplayHistoryBits & DHF_IN_RESCUE_ZONE ) )
	{
		HintMessage( "#Hint_hostage_rescue_zone", false );
		m_iDisplayHistoryBits |= DHF_IN_RESCUE_ZONE;
	}

	// if the player is carrying a hostage when he touches the rescue zone, pass the touch input to it
	if ( m_hCarriedHostage && m_hCarriedHostage.Get() )
	{
		variant_t emptyVariant;
		m_hCarriedHostage.Get()->AcceptInput( "OnRescueZoneTouch", nullptr, nullptr, emptyVariant, 0 );
	}
}

//------------------------------------------------------------------------------------------
static void timeleft( const CCommand &args );
static ConCommand timeleft_command( side_registry(), "timeleft", timeleft, "prints the time remaining in the match", FCVAR_GAMEDLL_FOR_REMOTE_CLIENTS );
static void timeleft( const CCommand &args )
{
	CCSPlayer *pPlayer = ToCSPlayer( UTIL_GetCommandClient() );
	if ( pPlayer && pPlayer->m_iNextTimeCheck >= gpGlobals->curtime )
	{
		return; // rate limiting
	}

	int iTimeRemaining = (int )CSGameRules()->GetMapRemainingTime();

	if ( iTimeRemaining < 0 )
	{
		if ( pPlayer )
		{
			ClientPrint( pPlayer, HUD_PRINTTALK, "#Game_no_timelimit" );
		}
		else
		{
			Msg( "* No Time Limit *\n" );
		}
	}
	else if ( iTimeRemaining == 0 )
	{
		if ( pPlayer )
		{
			ClientPrint( pPlayer, HUD_PRINTTALK, "#Game_last_round" );
		}
		else
		{
			Msg( "* Last Round *\n" );
		}
	}
	else
	{
		int iMinutes, iSeconds;
		iMinutes = iTimeRemaining / 60;
		iSeconds = iTimeRemaining % 60;

		char minutes[8];
		char seconds[8];

		V_snprintf( minutes, sizeof(minutes ), "%d", iMinutes );
		V_snprintf( seconds, sizeof(seconds ), "%2.2d", iSeconds );

		if ( pPlayer )
		{
			ClientPrint( pPlayer, HUD_PRINTTALK, "#Game_timelimit", minutes, seconds );
		}
		else
		{
			Msg( "Time Remaining:  %s:%s\n", minutes, seconds );
		}
	}

	if ( pPlayer )
	{
		pPlayer->m_iNextTimeCheck = gpGlobals->curtime + 1;
	}
}

//------------------------------------------------------------------------------------------
/**
 * Emit given sound that only we can hear
 */
void CCSPlayer::EmitPrivateSound( const char *soundName )
{
	CSoundParameters params;
	if (!GetParametersForSound( soundName, params, nullptr ) )
		return;

	CSingleUserRecipientFilter filter( this );
	EmitSound( filter, entindex(), soundName );
}

//=====================
//==============================================
//AutoBuy - do the work of deciding what to buy
//==============================================
void CCSPlayer::AutoBuy( const char *autobuyString )
{
	if ( !IsInBuyZone() )
	{
		EmitPrivateSound( "BuyPreset.CantBuy" );
		return;
	}

	if ( !autobuyString || !*autobuyString )
	{
		EmitPrivateSound( "BuyPreset.AlreadyBought" );
		return;
	}

	bool boughtPrimary = false, boughtSecondary = false;

	m_bIsInAutoBuy = true;
	ParseAutoBuyString(autobuyString, boughtPrimary, boughtSecondary );
	m_bIsInAutoBuy = false;

	m_bAutoReload = true;

	//TODO ?: stripped out all the attempts to buy career weapons.
	// as we're not porting cs:cz, these were skipped
}

int	CCSPlayer::GetAccountBalance( void )
{
	if ( CSGameRules() && CSGameRules()->IsPlayingGunGameDeathmatch() )
		return 99999;

	return m_iAccount;
}

void CCSPlayer::ParseAutoBuyString(const char *string, bool &boughtPrimary, bool &boughtSecondary )
{
	char command[32];
	int nBuffSize = sizeof(command ) - 1; // -1 to leave space for the NUL at the end of the string
	const char *c = string;

	if (c == nullptr )
	{
		EmitPrivateSound( "BuyPreset.AlreadyBought" );
		return;
	}

	BuyResult_e overallResult = BUY_ALREADY_HAVE;

	// loop through the string of commands, trying each one in turn.
	while (*c != 0 )
	{
		int i = 0;
		// copy the next word into the command buffer.
		while ((*c != 0 ) && (*c != ' ' ) && (i < nBuffSize))
		{
			command[i] = *(c );
			++c;
			++i;
		}
		if (*c == ' ' )
		{
			++c; // skip the space.
		}

		command[i] = 0; // terminate the string.

		// clear out any spaces.
		i = 0;
		while (command[i] != 0 )
		{
			if (command[i] == ' ' )
			{
				command[i] = 0;
				break;
			}
			++i;
		}

		// make sure we actually have a command.
		if (std::strlen(command ) == 0 )
		{
			continue;
		}

		AutoBuyInfoStruct * commandInfo = GetAutoBuyCommandInfo(command );

		if (ShouldExecuteAutoBuyCommand(commandInfo, boughtPrimary, boughtSecondary ) )
		{
			BuyResult_e result = HandleCommand_Buy( command, commandInfo->m_LoadoutPosition );

			overallResult = CombineBuyResults( overallResult, result );

			// check to see if we actually bought a primary or secondary weapon this time.
			PostAutoBuyCommandProcessing(commandInfo, boughtPrimary, boughtSecondary );
		}
	}

	if ( overallResult == BUY_CANT_AFFORD )
	{
		EmitPrivateSound( "BuyPreset.CantBuy" );
	}
	else if ( overallResult == BUY_ALREADY_HAVE )
	{
		EmitPrivateSound( "BuyPreset.AlreadyBought" );
	}
}

BuyResult_e CCSPlayer::CombineBuyResults( BuyResult_e prevResult, BuyResult_e newResult )
{
	if ( newResult == BUY_BOUGHT )
	{
		prevResult = BUY_BOUGHT;
	}
	else if ( prevResult != BUY_BOUGHT &&
		(newResult == BUY_CANT_AFFORD || newResult == BUY_INVALID_ITEM || newResult == BUY_PLAYER_CANT_BUY ) )
	{
		prevResult = BUY_CANT_AFFORD;
	}

	return prevResult;
}

//==============================================
//PostAutoBuyCommandProcessing
//==============================================
void CCSPlayer::PostAutoBuyCommandProcessing(const AutoBuyInfoStruct *commandInfo, bool &boughtPrimary, bool &boughtSecondary )
{
	if (commandInfo == nullptr )
	{
		return;
	}

	CBaseCombatWeapon *pPrimary = Weapon_GetSlot( WEAPON_SLOT_RIFLE );
	CBaseCombatWeapon *pSecondary = Weapon_GetSlot( WEAPON_SLOT_PISTOL );

	if ((pPrimary != nullptr ) && (stricmp(pPrimary->GetClassname(), commandInfo->m_classname ) == 0))
	{
		// I just bought the gun I was trying to buy.
		boughtPrimary = true;
	}
	else if ((pPrimary == nullptr ) && ((commandInfo->m_class & AUTOBUYCLASS_SHIELD ) == AUTOBUYCLASS_SHIELD) && HasShield())
	{
		// the shield is a primary weapon even though it isn't a "real" weapon.
		boughtPrimary = true;
	}
	else if ((pSecondary != nullptr ) && (stricmp(pSecondary->GetClassname(), commandInfo->m_classname ) == 0))
	{
		// I just bought the pistol I was trying to buy.
		boughtSecondary = true;
	}
}

bool CCSPlayer::ShouldExecuteAutoBuyCommand(const AutoBuyInfoStruct *commandInfo, bool boughtPrimary, bool boughtSecondary )
{
	if (commandInfo == nullptr )
	{
		return false;
	}

	if ((boughtPrimary ) && ((commandInfo->m_class & AUTOBUYCLASS_PRIMARY ) != 0) && ((commandInfo->m_class & AUTOBUYCLASS_AMMO) == 0))
	{
		// this is a primary weapon and we already have one.
		return false;
	}

	if ((boughtSecondary ) && ((commandInfo->m_class & AUTOBUYCLASS_SECONDARY ) != 0) && ((commandInfo->m_class & AUTOBUYCLASS_AMMO) == 0))
	{
		// this is a secondary weapon and we already have one.
		return false;
	}

	if( commandInfo->m_class & AUTOBUYCLASS_ARMOR && ArmorValue() >= 100 )
	{
		return false;
	}

	return true;
}

AutoBuyInfoStruct *CCSPlayer::GetAutoBuyCommandInfo(const char *command )
{
	int i = 0;
	AutoBuyInfoStruct *ret = nullptr;
	AutoBuyInfoStruct *temp = &(g_autoBuyInfo[i] );

	// loop through all the commands till we find the one that matches.
	while ((ret == nullptr ) && (temp->m_class != (AutoBuyClassType )0))
	{
		temp = &(g_autoBuyInfo[i] );
		++i;

		if (stricmp(temp->m_command, command ) == 0 )
		{
			ret = temp;
		}
	}

	return ret;
}

//==============================================
//PostAutoBuyCommandProcessing
//- reorders the tokens in autobuyString based on the order of tokens in the priorityString.
//==============================================
void CCSPlayer::PrioritizeAutoBuyString(char *autobuyString, const char *priorityString )
{
	char newString[256];
	int newStringPos = 0;
	char priorityToken[32];

	if ((priorityString == nullptr ) || (autobuyString == nullptr ))
	{
		return;
	}

	const char *priorityChar = priorityString;

	while (*priorityChar != 0 )
	{
		int i = 0;

		// get the next token from the priority string.
		while ((*priorityChar != 0 ) && (*priorityChar != ' ' ))
		{
			priorityToken[i] = *priorityChar;
			++i;
			++priorityChar;
		}
		priorityToken[i] = 0;

		// skip spaces
		while (*priorityChar == ' ' )
		{
			++priorityChar;
		}

		if (std::strlen(priorityToken ) == 0 )
		{
			continue;
		}

		// see if the priority token is in the autobuy string.
		// if  it is, copy that token to the new string and blank out
		// that token in the autobuy string.
		char *autoBuyPosition = std::strstr(autobuyString, priorityToken );
		if (autoBuyPosition != nullptr )
		{
			while ((*autoBuyPosition != 0 ) && (*autoBuyPosition != ' ' ))
			{
				newString[newStringPos] = *autoBuyPosition;
				*autoBuyPosition = ' ';
				++newStringPos;
				++autoBuyPosition;
			}

			newString[newStringPos++] = ' ';
		}
	}

	// now just copy anything left in the autobuyString to the new string in the order it's in already.
	char *autobuyPosition = autobuyString;
	while (*autobuyPosition != 0 )
	{
		// skip spaces
		while (*autobuyPosition == ' ' )
		{
			++autobuyPosition;
		}

		// copy the token over to the new string.
		while ((*autobuyPosition != 0 ) && (*autobuyPosition != ' ' ))
		{
			newString[newStringPos] = *autobuyPosition;
			++newStringPos;
			++autobuyPosition;
		}

		// add a space at the end.
		newString[newStringPos++] = ' ';
	}

	// terminate the string.  Trailing spaces shouldn't matter.
	newString[newStringPos] = 0;

	V_snprintf(autobuyString, sizeof(autobuyString ), "%s", newString );
}

bool CCSPlayer::AttemptToBuyDMBonusWeapon( void )
{
	if ( !CSGameRules() || !( CSGameRules()->IsDMBonusActive() ) )
		return false;

	loadout_positions_t unPosition = CSGameRules()->GetDMBonusWeaponLoadoutSlot();

	const CBaseCombatWeapon *pHaveWeapon = Weapon_GetPosition( unPosition );

	// If we already have the bonus weapon, switch to it.
	if ( pHaveWeapon )
	{
		switch( pHaveWeapon->GetSlot() )
		{
		case WEAPON_SLOT_RIFLE:
			engine->ClientCommand( edict(), "slot1\n");
			break;
		case WEAPON_SLOT_PISTOL:
			engine->ClientCommand( edict(), "slot2\n");
			break;
		case WEAPON_SLOT_KNIFE:
			engine->ClientCommand( edict(), "slot3\n");
			break;
		}

		m_bIsRespawningForDMBonus = false;
		m_bHasUsedDMBonusRespawn = true;
		return true;
	}

	// Otherwise, if we don't own it but can buy it, buy it.
	if ( CanPlayerBuy( false ) )
	{
		CEconItemView* pItem = Inventory()->GetItemInLoadout( GetTeamNumber(), unPosition );

		BuyResult_e buyresult = HandleCommand_Buy( pItem->GetItemDefinition()->GetDefinitionName(), unPosition, false );

		if ( buyresult == BUY_BOUGHT )
		{

			CSWeaponID wid = WeaponIdFromString( pItem->GetStaticData()->GetItemClass() );
			const CCSWeaponInfo* pWeaponInfo = GetWeaponInfo( wid );
			int iSlot = pWeaponInfo->GetBucketSlot( pItem );

			switch ( iSlot )
			{
			case WEAPON_SLOT_RIFLE:
				engine->ClientCommand( edict(), "slot1\n" );
				break;
			case WEAPON_SLOT_PISTOL:
				engine->ClientCommand( edict(), "slot2\n" );
				break;
			case WEAPON_SLOT_KNIFE:
				engine->ClientCommand( edict(), "slot3\n" );
				break;
			}

		}

		m_bIsRespawningForDMBonus = false;
		m_bHasUsedDMBonusRespawn = true;

		return true;
	}

	// otherwise respawn, which will end up in the 'buy it' case above.

	if ( !m_bHasUsedDMBonusRespawn )
	{
		m_bIsRespawningForDMBonus = true;
		m_bHasUsedDMBonusRespawn = true;

		RecordRebuyStructLastRound();
		ForceRespawn();

		return true;
	}

	return false;
}

//==============================================================
// ReBuy
// system for attempting to buy the weapons you had last round
//==============================================================

void CCSPlayer::AddToRebuy( CSWeaponID weaponId, int nPos )
{
	if ( weaponId == ITEM_NVG )
	{
		m_rebuyStruct.SetNightVision( true );
		return;
	}

	if ( weaponId == ITEM_KEVLAR )
	{
		m_rebuyStruct.SetArmor( 1 );
		return;
	}

	if ( weaponId == ITEM_ASSAULTSUIT )
	{
		m_rebuyStruct.SetArmor( 2 );
		return;
	}

	if ( weaponId == ITEM_DEFUSER )
	{
		m_rebuyStruct.SetDefuser( true );
		return;
	}

	const CCSWeaponInfo* pWeaponInfo = GetWeaponInfo( weaponId );

	// TODO: Add special handling for equipment without info data?
	if ( pWeaponInfo == nullptr )
		return;

	switch ( pWeaponInfo->iSlot )
	{
	case WEAPON_SLOT_RIFLE:
		m_rebuyStruct.SetPrimary( nPos );
		break;

	case WEAPON_SLOT_PISTOL:
		m_rebuyStruct.SetSecondary( nPos );
		break;

	case WEAPON_SLOT_KNIFE:
		m_rebuyStruct.SetTertiary( weaponId );
		break;

	case WEAPON_SLOT_GRENADES:
		AddToGrenadeRebuy( weaponId );
		break;

	case WEAPON_SLOT_C4:
		break;

	default:
		Error( "Unhandled weapon slot (%i) in AddToRebuy\n", pWeaponInfo->iSlot );
		break;
	}
}

void CCSPlayer::AddToGrenadeRebuy( CSWeaponID weaponId )
{
	int iQueueSize = std::min( ammo_grenade_limit_total.GetInt(), m_rebuyStruct.numGrenades() );

	// see if it's already in the list
	for ( int i = 0; i < iQueueSize; ++i )
	{
		if ( m_rebuyStruct.GetGrenade( i ) == weaponId )
			return;
	}

	// shift the list down
	for ( int i = m_rebuyStruct.numGrenades() - 1; i > 0; --i )
	{
		m_rebuyStruct.SetGrenade( i, m_rebuyStruct.GetGrenade( i - 1 ) );
	}

	// add it to the front
	m_rebuyStruct.SetGrenade( 0, weaponId );
}

void CCSPlayer::Rebuy( const char *rebuyString )
{
	if ( !IsInBuyZone() )
	{
		EmitPrivateSound( "BuyPreset.CantBuy" );
		return;
	}

	if ( !rebuyString || !*rebuyString )
	{
		EmitPrivateSound( "BuyPreset.AlreadyBought" );
		return;
	}

	m_bIsInRebuy = true;
	BuyResult_e overallResult = BUY_ALREADY_HAVE;

	char token[256];
	rebuyString = engine->ParseFile( rebuyString, token, sizeof( token ) );

	while (rebuyString != nullptr )
	{
		BuyResult_e result = BUY_ALREADY_HAVE;

		if ( V_strcasecmp( token, "PrimaryWeapon" ) == 0 )
		{
			result = RebuyPrimaryWeapon();
		}
		else if ( V_strcasecmp(token, "SecondaryWeapon" ) == 0 )
		{
			result = RebuySecondaryWeapon();
		}
		else if ( V_strcasecmp(token, "Taser" ) == 0 )		// TODO[pmf]: handle this better
		{
			result = RebuyTaser();
		}
		else if ( V_strcasecmp(token, "Armor" ) == 0 )
		{
			result = RebuyArmor();
		}
		else if ( V_strcasecmp(token, "Defuser" ) == 0 )
		{
			result = RebuyDefuser();
		}
		else if ( V_strcasecmp(token, "NightVision" ) == 0 )
		{
			result = RebuyNightVision();
		}
		else
		{
			CSWeaponID weaponId = AliasToWeaponID( token );
			if ( weaponId != WEAPON_NONE )
				result = RebuyGrenade( weaponId );
		}

		overallResult = CombineBuyResults( overallResult, result );

		rebuyString = engine->ParseFile( rebuyString, token, sizeof( token ) );
	}

	m_bIsInRebuy = false;

	// after we're done buying, the user is done with their equipment purchasing experience.
	// so we are effectively out of the buy zone.
//	if (TheTutor != NULL )
//	{
//		TheTutor->OnEvent(EVENT_PLAYER_LEFT_BUY_ZONE );
//	}

	m_bAutoReload = true;

	if ( overallResult == BUY_CANT_AFFORD )
	{
		EmitPrivateSound( "BuyPreset.CantBuy" );
	}
	else if ( overallResult == BUY_ALREADY_HAVE )
	{
		EmitPrivateSound( "BuyPreset.AlreadyBought" );
	}
}

BuyResult_e CCSPlayer::RebuyPrimaryWeapon()
{
	CBaseCombatWeapon *primary = Weapon_GetSlot( WEAPON_SLOT_RIFLE );
	if (primary != nullptr )
		return BUY_ALREADY_HAVE;	// don't drop primary weapons via rebuy - if the player picked up a different weapon, he wants to keep it.

	int nPos = m_rebuyStructLastRound.GetPrimary();
	if ( nPos != 0 )
	{
		return HandleCommand_Buy( "", nPos );
	}

	return BUY_INVALID_ITEM;
}

BuyResult_e CCSPlayer::RebuySecondaryWeapon()
{
	CBaseCombatWeapon *pistol = Weapon_GetSlot( WEAPON_SLOT_PISTOL );
	if (pistol != nullptr && !m_bUsingDefaultPistol )
		return BUY_ALREADY_HAVE;	// don't drop pistols via rebuy if we've bought one other than the default pistol

	int nPos = m_rebuyStructLastRound.GetSecondary();
	if ( nPos != 0 )
	{
		// skip pistol rebuy if the deathmatch bonus weapon is the default pistol
		if ( m_bIsRespawningForDMBonus &&
			( CSGameRules()->GetDMBonusWeaponLoadoutSlot() == LOADOUT_POSITION_SECONDARY0 ) )
		{
			return BUY_BOUGHT;
		}
		else
		{
			return HandleCommand_Buy( "", nPos );
		}
	}

	return BUY_INVALID_ITEM;
}

BuyResult_e CCSPlayer::RebuyTaser()
{
	if ( m_rebuyStructLastRound.GetTertiary() == WEAPON_TASER )
		return HandleCommand_Buy( "taser", LOADOUT_POSITION_EQUIPMENT2 );

	return BUY_INVALID_ITEM;
}

BuyResult_e CCSPlayer::RebuyGrenade( CSWeaponID weaponId )
{
	int iQueueSize = std::min( ammo_grenade_limit_total.GetInt(), m_rebuyStructLastRound.numGrenades() );

	// is it in the rebuy list
	for ( int i = 0; i < iQueueSize; ++i )
	{
		if ( m_rebuyStructLastRound.GetGrenade( i ) == weaponId )
		{
			int nPos = -1;

			char wpnClassName[ MAX_WEAPON_STRING ];
			wpnClassName[ 0 ] = '\0';
			V_sprintf_safe( wpnClassName, "weapon_%s", WeaponIDToAlias( weaponId ) );

			const CCStrike15ItemDefinition * pItemDef = static_cast<const CCStrike15ItemDefinition *>( GetItemSchema()->GetItemDefinitionByName( wpnClassName ) );

			contract_assert( pItemDef );

			nPos = pItemDef->GetLoadoutSlot( GetTeamNumber() );

			return HandleCommand_Buy( WeaponIDToAlias( weaponId ), nPos );
		}
	}
	return BUY_INVALID_ITEM;
}

BuyResult_e CCSPlayer::RebuyDefuser()
{
	if ( m_rebuyStructLastRound.GetDefuser() )
	{
		if ( HasDefuser() )
			return BUY_ALREADY_HAVE;
		else
			return HandleCommand_Buy( "defuser" );
	}

	return BUY_INVALID_ITEM;
}

BuyResult_e CCSPlayer::RebuyNightVision()
{
	if ( m_rebuyStructLastRound.GetNightVision() )
	{
		if ( m_bHasNightVision )
			return BUY_ALREADY_HAVE;
		else
			return HandleCommand_Buy( "nvgs" );
	}

	return BUY_INVALID_ITEM;
}

BuyResult_e CCSPlayer::RebuyArmor()
{
	if (m_rebuyStructLastRound.GetArmor() > 0 )
	{
		int armor = 0;

		if( m_bHasHelmet )
			armor = 2;
		else if( ArmorValue() > 0 )
			armor = 1;

		if( armor < m_rebuyStructLastRound.GetArmor() )
		{
			if (m_rebuyStructLastRound.GetArmor() == 1 )
			{
				return HandleCommand_Buy("vest" );
			}
			else
			{
				return HandleCommand_Buy("vesthelm" );
			}
		}
	}

	return BUY_ALREADY_HAVE;
}

static void BuyRandom( void )
{
	CCSPlayer *player = ToCSPlayer( UTIL_GetCommandClient() );

	if ( !player )
		return;

		player->BuyRandom();
}

static ConCommand buyrandom( side_registry(), "buyrandom", BuyRandom, "Buy random primary and secondary. Primarily for deathmatch where cost is not an issue.", FCVAR_GAMEDLL_FOR_REMOTE_CLIENTS );

void CCSPlayer::BuyRandom( void )
{
	if ( !IsInBuyZone() )
	{
		EmitPrivateSound( "BuyPreset.CantBuy" );
		return;
	}

	m_bIsInAutoBuy = true;
	// Make lists of primary and secondary weapons.
	std::vector< int > primaryweapons;
	std::vector< int > secondaryweapons;

	for ( int w = WEAPON_FIRST; w < WEAPON_LAST; w++ )
	{
		const CCSWeaponInfo* pWeaponInfo = GetWeaponInfo( (CSWeaponID)w );
		if ( pWeaponInfo )
		{
			bool isRifle = pWeaponInfo->iSlot == WEAPON_SLOT_RIFLE;
			bool isPistol = pWeaponInfo->iSlot == WEAPON_SLOT_PISTOL;
			bool isTeamAppropriate = ( ( pWeaponInfo->GetUsedByTeam() == GetTeamNumber() ) ||
										( pWeaponInfo->GetUsedByTeam() == TEAM_UNASSIGNED ) );

			if ( isRifle && isTeamAppropriate )
			{
				primaryweapons.push_back( w );
			}
			else if ( isPistol && isTeamAppropriate )
			{
				secondaryweapons.push_back( w );
			}

//			Msg( "%i, %s, %s, %i\n", w, pWeaponInfo->szClassName, ( isRifle ? "primary" : ( isPistol ? "secondary" : "other" ) ), isTeamAppropriate );
		}
//		else
//		{
//			Msg( "%i, %s\n", w, "*********DOESN'T EXIST" );
//		}
	}

	// randomly pick one of each.
	int primaryToBuy = random_valve->RandomInt( 1, std::ssize( primaryweapons ) );
	int secondaryToBuy = random_valve->RandomInt( 1, std::ssize( secondaryweapons ) );

//	Msg( "random pick: p: %i, s: %i", primaryweapons[primaryToBuy], secondaryweapons[secondaryToBuy] );

	// buy
	// TODO: get itemid
	HandleCommand_Buy( WeaponIDToAlias( primaryweapons[primaryToBuy - 1] ) );
	HandleCommand_Buy( WeaponIDToAlias( secondaryweapons[secondaryToBuy - 1] ) );
	m_bIsInAutoBuy = false;
}

bool CCSPlayer::IsUseableEntity_Impl( CBaseEntity *pEntity, unsigned int requiredCaps )
{
	// High priority entities go through a different use code path requiring
	// other conditions like distance and view angles to be satisfied
	CConfigurationForHighPriorityUseEntity_t cfgUseEntity;
	if ( GetUseConfigurationForHighPriorityUseEntity( pEntity, cfgUseEntity ) )
		return false;

	CWeaponCSBase *pCSWepaon = entity_cast<CWeaponCSBase>(pEntity );

	if( pCSWepaon )
	{
		// we can't USE dropped weapons
		return true;
	}

	CBaseCSGrenadeProjectile *pGrenade = entity_cast<CBaseCSGrenadeProjectile>(pEntity );
	if ( pGrenade )
	{
		// we can't USE thrown grenades
	}

	

	return BaseClass::IsUseableEntity_Impl( pEntity, requiredCaps );
}

CBaseEntity *CCSPlayer::FindUseEntity_Impl()
{
	CBaseEntity *entity = nullptr;

	// Check to see if the bomb is close enough to use before attempting to use anything else.

	entity = GetUsableHighPriorityEntity();

	if ( entity== nullptr && !CSGameRules()->IsPlayingGunGame() && !CSGameRules()->IsPlayingTraining() )
	{
		Vector aimDir;
		AngleVectors( EyeAngles(), &aimDir );

		trace_t result;
		UTIL_TraceLine( EyePosition(), EyePosition() + MAX_WEAPON_NAME_POPUP_RANGE * aimDir, MASK_ALL, this, COLLISION_GROUP_NONE, &result );

		if ( TraceDidHitNonWorldEntity( result ) && result.Ent<CBaseEntity>()->IsBaseCombatWeapon() )
		{

				CWeaponCSBase *pWeapon = entity_cast<CWeaponCSBase>( result.Ent<CBaseEntity>() );
				CSWeaponType nType = pWeapon->GetWeaponType();
				if ( CSGameRules()->IsPlayingCoopMission() || IsPrimaryOrSecondaryWeapon( nType ) )
				{
					entity = pWeapon;
				}

		}
	}

	if ( entity == nullptr )
	{
		entity = BaseClass::FindUseEntity_Impl();
	}

	return entity;
}

void CCSPlayer::StockPlayerAmmo( CBaseCombatWeapon *pNewWeapon )
{
	// this function not only gives extra ammo, but also the needed default ammo for the default clip
	CWeaponCSBase *pWeapon =  entity_cast<CWeaponCSBase>( pNewWeapon );

	if ( pWeapon )
	{
		if ( pWeapon->GetWpnData().iFlags & ITEM_FLAG_EXHAUSTIBLE )
			return;

		int nAmmo = pWeapon->GetPrimaryAmmoType();

		if ( nAmmo != -1 )
		{
			if ( !CSGameRules()->IsPlayingTraining() )
				pWeapon->SetReserveAmmoCount( AMMO_POSITION_PRIMARY, 9999 );

			pWeapon->m_iClip1 = pWeapon->GetMaxClip1();
		}

		return;
	}

	pWeapon = entity_cast<CWeaponCSBase>(Weapon_GetSlot( WEAPON_SLOT_RIFLE ) );

	if ( pWeapon )
	{
		int nAmmo = pWeapon->GetPrimaryAmmoType();

		if ( nAmmo != -1 )
		{
			if ( !CSGameRules()->IsPlayingTraining() )
				pWeapon->SetReserveAmmoCount( AMMO_POSITION_PRIMARY, 9999 );

			pWeapon->m_iClip1 = pWeapon->GetMaxClip1();
		}
	}

	pWeapon = entity_cast<CWeaponCSBase>(Weapon_GetSlot( WEAPON_SLOT_PISTOL ) );

	if ( pWeapon )
	{
		int nAmmo = pWeapon->GetPrimaryAmmoType();

		if ( nAmmo != -1 )
		{
			if ( !CSGameRules()->IsPlayingTraining() )
				pWeapon->SetReserveAmmoCount( AMMO_POSITION_PRIMARY, 9999 );

			pWeapon->m_iClip1 = pWeapon->GetMaxClip1();
		}
	}
}

void CCSPlayer::FindMatchingWeaponsForTeamLoadout( const char *pchName, int nTeam, bool bMustBeTeamSpecific, std::vector< CEconItemView* > &matchingWeapons )
{
	// Only process items that exist in the schema (weapons, not equipment like item_assaultsuit)
    CEconItemDefinition *itemDef = GEconItemSchema().GetItemDefinitionByName( pchName );
    if( !itemDef )
        return;

    const char *weaponName = pchName;
    KeyValues *pRawDef = itemDef->GetRawDefinition();
    if( pRawDef )
    {
        const char *slotName = pRawDef->GetString( "item_slot" );
        if( slotName && slotName[0] && !V_stricmp( slotName, "melee" ) )
        {
            if( nTeam == TEAM_TERRORIST )
            {
                weaponName = "weapon_knife_t";
            }
            else
            {
                weaponName = "weapon_knife";
            }
        }
    }

    bool isGunGameDM = true;
    if( CSGameRules() && CSGameRules()->IsPlayingGunGame() ){
        isGunGameDM = CSGameRules()->IsPlayingGunGameDeathmatch();
    }

    CEconItemView *baseItemForSlot = nullptr;
    int slot = LOADOUT_POSITION_MELEE;

    while( true )
    {
        baseItemForSlot = CSInventoryManager()->GetBaseItemForTeam( nTeam, slot );
        if( !baseItemForSlot || !baseItemForSlot->IsValid() )
        {
            if( ++slot >= 3 )
                break;
            continue;
        }

        const GameItemDefinition_t *baseItemDef = baseItemForSlot->GetItemDefinition();
        if( !V_strcmp(baseItemDef->GetItemBaseName(), weaponName) )
            break;

        if( ++slot >= 3 )
        {
            // go through the slots in loadout_positions_t
            for( int slotItr = LOADOUT_POSITION_SECONDARY0; slotItr <= LOADOUT_POSITION_HEAVY5; slotItr++ )
            {
                CEconItemView *slotItrItem = m_Inventory.GetItemInLoadout( nTeam, slotItr );
                if( !slotItrItem || !slotItrItem->IsValid() )
                    continue;
                if( V_strcmp( slotItrItem->GetItemDefinition()->GetItemBaseName(), weaponName ) )
                    continue;

                if( !bMustBeTeamSpecific ||
                (slotItrItem->GetStaticData()->GetUsedByTeam() == nTeam || slotItrItem->GetStaticData()->GetUsedByTeam() == TEAM_UNASSIGNED ) )
                {
                    matchingWeapons.push_back( slotItrItem );
                }
            }
            return;
        }
    }

    CEconItemView *slotItem = m_Inventory.GetItemInLoadout( nTeam, slot );
    if( slotItem && slotItem->IsValid() && slotItem != baseItemForSlot )
    {
        if( (isGunGameDM | slot < 2) || !V_strcmp( slotItem->GetItemDefinition()->GetDefinitionName(), weaponName ) )
        {
            if( !bMustBeTeamSpecific ||
            (slotItem->GetStaticData()->GetUsedByTeam() == nTeam || slotItem->GetStaticData()->GetUsedByTeam() == TEAM_UNASSIGNED ) )
            {
                matchingWeapons.push_back( slotItem );
            }
        }
    }
    //lwss end
}

CBaseEntity	*CCSPlayer::GiveNamedItem_Impl( const char *pchName, int iSubType /*= 0*/, CEconItemView *pScriptItem /*= NULL*/, bool bForce /*= false*/ )
{
	if ( !pchName || !pchName[0] )
		return  nullptr;

	CBaseEntity *pItem = nullptr;

	if ( ( !pScriptItem || !pScriptItem->IsValid() ) && !( CSGameRules() && CSGameRules()->IsPlayingTraining() ) )
	{
		std::vector< CEconItemView* > matchingWeapons;
		FindMatchingWeaponsForTeamLoadout( pchName, GetTeamNumber(), false, matchingWeapons );

		if ( !matchingWeapons.empty() )
		{
			pScriptItem = matchingWeapons[ RandomInt( 0, std::ssize( matchingWeapons ) - 1 ) ];
		}
		else if ( CSGameRules() && CSGameRules()->IsPlayingGunGame() )
		{
			// In gun game it can give the painted version of team specific items
			FindMatchingWeaponsForTeamLoadout( pchName, ( GetTeamNumber() != TEAM_TERRORIST ? TEAM_TERRORIST : TEAM_CT ), true, matchingWeapons );

			if ( !matchingWeapons.empty() )
			{
				pScriptItem = matchingWeapons[ RandomInt( 0, std::ssize( matchingWeapons ) - 1 ) ];
			}
		}
	}
//#if !defined( NO_STEAM_GAMECOORDINATOR )
	if ( pScriptItem && pScriptItem->IsValid() )
	{
		// Generate a weapon directly from that item
		pItem = ItemGeneration()->GenerateItemFromScriptData( pScriptItem, GetLocalOrigin(), vec3_angle, pScriptItem->GetStaticData()->GetItemClass() );
	}
	else
	{
		// Generate a base item of the specified type
		CItemSelectionCriteria criteria;
		criteria.SetQuality( AE_NORMAL );
		criteria.BAddCondition( "name", k_EOperator_String_EQ, pchName, true );
		pItem = ItemGeneration()->GenerateRandomItem( &criteria, GetAbsOrigin(), vec3_angle );

		if ( !pItem )
		{
			criteria.SetQuality( AE_UNIQUE );
			pItem = ItemGeneration()->GenerateRandomItem( &criteria, GetAbsOrigin(), vec3_angle );
		}
	}
//#endif
	if ( pItem == nullptr )
	{
		// Trap for guns that 'exist' but never shipped.
		if ( V_strcmp( pchName, "weapon_galil" ) &&
			V_strcmp( pchName, "weapon_mp5navy" ) &&
			V_strcmp( pchName, "weapon_p228" ) &&
			V_strcmp( pchName, "weapon_scar17" ) &&
			V_strcmp( pchName, "weapon_scout" ) &&
			V_strcmp( pchName, "weapon_sg550" ) &&
			V_strcmp( pchName, "weapon_tmp" ) &&
			V_strcmp( pchName, "weapon_usp" ) )
		{
			CEconItemDefinition *pItemDef = GetItemSchema()->GetItemDefinitionByName( pchName );
			const char *pszEntityClass = pItemDef ? pItemDef->GetItemClass() : pchName;
			if ( !pszEntityClass || !*pszEntityClass )
				pszEntityClass = pchName;

			pItem = CreateEntityByName( pszEntityClass );

			if ( pItem && pItemDef )
			{
				CWeaponCSBase *pWeapon = entity_cast<CWeaponCSBase>( pItem );
				if ( pWeapon )
				{
					pWeapon->SetEconItemDefinition( pItemDef );
				}
			}
		}

		if ( pItem == nullptr )
		{
			Msg( "NULL Ent in GiveNamedItem!\n" );
			return nullptr;
		}
	}

	Vector pos = ( GetLocalOrigin() + Weapon_ShootPosition() ) * 0.5f;
	QAngle angles;

	MDLCACHE_CRITICAL_SECTION();
	int weaponBoneAttachment = LookupAttachment( "weapon_hand_R" );

	if ( weaponBoneAttachment == 0 )
		weaponBoneAttachment = LookupAttachment( "weapon_bone" );

	if ( weaponBoneAttachment == 0 || !GetAttachment( weaponBoneAttachment, pos, angles ) )
	{
		Warning("Missing weapon hand bone attachment for player model.\n");
	}

	pItem->SetLocalOrigin( pos );
	pItem->AddSpawnFlags( SF_NORESPAWN );

	CBaseCombatWeapon *pWeapon = entity_cast<CBaseCombatWeapon>( pItem );
	if ( pWeapon )
	{
		if ( iSubType )
		{
			pWeapon->SetSubType( iSubType );
		}
	}

	// is this item prohibited by mp_weapons_disallowed
	if ( CSGameRules() )
	{
		int nDefIndex = 0;

		if ( pScriptItem )
		{
			nDefIndex = pScriptItem->GetItemDefinition()->GetDefinitionIndex();
		}
		else
		{
			CEconItemDefinition *pItemDef = GetItemSchema()->GetItemDefinitionByName( pItem->GetClassname() );

			if ( pItemDef )
			{
				nDefIndex = pItemDef->GetDefinitionIndex();
			}
		}

		if ( nDefIndex != 0 )
		{
			for ( int i = 0; i < MAX_PROHIBITED_ITEMS; i++ )
			{
				if ( CSGameRules()->m_arrProhibitedItemIndices[ i ] == nDefIndex )
					return nullptr;
			}
		}
	}

	DispatchSpawn( pItem );

	m_bIsBeingGivenItem = true;
	if ( pItem != nullptr && !(pItem->IsMarkedForDeletion() ) )
	{
		CItem *pItemEnt = entity_cast<CItem>( pItem );
		if ( pItemEnt )
		{
			pItemEnt->ItemForceTouch( this );
		}
		else
		{
			pItem->Touch( this );
		}
	}
	m_bIsBeingGivenItem = false;

	// this function not only gives extra ammo, but also the needed default ammo for the default clip
	StockPlayerAmmo( pWeapon );

	if ( StringHasPrefix( pchName, "weapon_molotov" ) )
	{
		// Set up molotov use time since the molotov cannot be used right away
		ConVarRef mp_molotovusedelay( "mp_molotovusedelay" );
		m_fMolotovUseTime = gpGlobals->curtime + mp_molotovusedelay.GetFloat();
	}

	// Send a game event for getting the c4
	if ( StringHasPrefix( pchName, "weapon_c4" ) )
	{
		IGameEvent *event = gameeventmanager->CreateEvent( "player_given_c4" );
		if ( event )
		{
			event->SetInt( "userid", GetUserID() );
			gameeventmanager->FireEvent( event );
		}
	}

	return pItem;
}

bool CCSPlayer::CanUseGrenade( CSWeaponID nID )
{
	if ( nID == WEAPON_MOLOTOV )
	{
		if ( gpGlobals->curtime < m_fMolotovUseTime )
		{
			// Can't use molotov until timer elapses
			return false;
		}
	}

	return true;
}

void CCSPlayer::DoAnimStateEvent( PlayerAnimEvent_t evt )
{
	m_PlayerAnimState->DoAnimationEvent( evt );
}

void CCSPlayer::DoAnimationEvent( PlayerAnimEvent_t event, int nData )
{
	if ( m_bUseNewAnimstate )
	{
		// run the event on the server
		m_PlayerAnimStateCSGO->DoAnimationEvent( event, nData );
		return;
	}
	else
	{
		if ( event == PLAYERANIMEVENT_THROW_GRENADE )
		{
			// Grenade throwing has to synchronize exactly with the player's grenade weapon going away,
			// and events get delayed a bit, so we let CCSPlayerAnimState pickup the change to this
			// variable.
			m_iThrowGrenadeCounter = (m_iThrowGrenadeCounter+1 ) % (1<<THROWGRENADE_COUNTER_BITS );
		}
		else
		{
			m_PlayerAnimState->DoAnimationEvent( event, nData );
			TE_PlayerAnimEvent( this, event, nData );	// Send to any clients who can see this guy.
		}
	}
}

//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
int CCSPlayer::FlashlightIsOn_Impl( void )
{
	return IsEffectActive( EF_DIMLIGHT );
}

extern ConVar flashlight;

//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
bool CCSPlayer::FlashlightTurnOn_Impl( bool playSound /*= false*/ )
{
	if( flashlight.GetInt() > 0 && IsAlive() )
	{
		AddEffects( EF_DIMLIGHT );
		EmitSound( "Player.FlashlightOn" );
	}
	else
	{
		engine->ClientCommand( edict(), "+lookatweapon\n" );
		engine->ClientCommand( edict(), "-lookatweapon\n" );
	}

	return true;
}

//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
void CCSPlayer::FlashlightTurnOff_Impl( bool playSound /*= false*/ )
{
	RemoveEffects( EF_DIMLIGHT );

	if( IsAlive() )
	{
		EmitSound( "Player.FlashlightOff" );
	}
}

void CCSPlayer::SetViewModelArms( const char *armsModel )
{
	V_strncpy( m_szArmsModel.GetForModify(), armsModel, MAX_MODEL_STRING_SIZE );
}

bool CCSPlayer::HandleDropWeapon( CBaseCombatWeapon *pWeapon, bool bSwapping )
{

	CWeaponCSBase *pCSWeapon = entity_cast<CWeaponCSBase>( pWeapon ? pWeapon : GetActiveWeapon() );

	if( pCSWeapon )
	{
/*
		CBaseCarribleItem *pItem = dynamic_cast< CBaseCarribleItem * >( pCSWeapon );
		if ( pItem  )
		{
			pItem->DropItem();

			// decrement the ammo
			pItem->DecrementAmmo( this );
			// if that was the last item, delete this one
			if ( pItem->GetCurrentItems() <= 0 )
			{
				CSWeaponDrop( pItem, true, true );
				UTIL_Remove( pItem );
				UpdateAddonBits();
			}

			return false;
		}
*/
		if ( mp_death_drop_c4.GetBool() == 0 && pCSWeapon->IsA( WEAPON_C4 ) )
			return true;

		if ( mp_death_drop_gun.GetInt() == 0 && !pCSWeapon->IsA( WEAPON_C4 ) )
			return true;

		// [dwenger] Determine value of dropped item.
		if ( !pCSWeapon->IsAPriorOwner( this ) )
		{
			pCSWeapon->AddPriorOwner( this );
			CCS_GameStats.IncrementStat(this, CSTAT_ITEMS_DROPPED_VALUE, pCSWeapon->GetWeaponPrice() );
		}
		CEconItemView *pItem = pCSWeapon->GetEconItemView();

		if ( pCSWeapon->IsA( WEAPON_HEALTHSHOT ) )
		{
			CItem_Healthshot* pHealth = entity_cast<CItem_Healthshot>( pCSWeapon );
			if ( pHealth )
			{
				pHealth->DropHealthshot();
				ClientPrint( this, HUD_PRINTCENTER, "#SFUI_Notice_YouDroppedWeapon", pCSWeapon->GetPrintName() );

			}
			return true;
		}

		CSWeaponType type = pCSWeapon->GetWeaponType();
		switch ( type )
		{
		// Only certail weapons can be dropped when drop is initiated by player
		case WEAPONTYPE_PISTOL:
		case WEAPONTYPE_SUBMACHINEGUN:
		case WEAPONTYPE_RIFLE:
		case WEAPONTYPE_SHOTGUN:
		case WEAPONTYPE_SNIPER_RIFLE:
		case WEAPONTYPE_MACHINEGUN:
		case WEAPONTYPE_C4:
		{
			if (CSGameRules()->GetCanDonateWeapon() && !pCSWeapon->GetDonated() )
			{
				pCSWeapon->SetDonated(true );
				pCSWeapon->SetDonor(this );
			}
			CSWeaponDrop( pCSWeapon, true, true );

			if ( IsAlive() && !bSwapping )
				ClientPrint( this, HUD_PRINTCENTER, "#SFUI_Notice_YouDroppedWeapon", ( pItem ? pItem->GetItemDefinition()->GetItemBaseName() : pCSWeapon->GetPrintName() ) );
		}
		break;

		default:
		{
			// let dedicated servers optionally allow droppable knives and grenades
			if ( ( type == WEAPONTYPE_KNIFE && mp_drop_knife_enable.GetBool() ) || ( type == WEAPONTYPE_GRENADE && mp_drop_grenade_enable.GetBool() ) )
			{
				if ( CSGameRules( )->GetCanDonateWeapon( ) && !pCSWeapon->GetDonated( ) )
				{
					pCSWeapon->SetDonated( true );
					pCSWeapon->SetDonor( this );
				}
				CSWeaponDrop( pCSWeapon, true, true );

				if ( IsAlive( ) && !bSwapping )
					ClientPrint( this, HUD_PRINTCENTER, "#SFUI_Notice_YouDroppedWeapon", ( pItem ? pItem->GetItemDefinition( )->GetItemBaseName( ) : pCSWeapon->GetPrintName( ) ) );
			}
			else if ( IsAlive( ) && !bSwapping )
			{
				ClientPrint( this, HUD_PRINTCENTER, "#SFUI_Notice_CannotDropWeapon", ( pItem ? pItem->GetItemDefinition( )->GetItemBaseName( ) : pCSWeapon->GetPrintName( ) ) );
			}
		}
		break;
		}

		return true;
	}

	return false;
}

void CCSPlayer::DestroyWeapon( CBaseCombatWeapon *pWeapon )
{
	if ( pWeapon )
	{
		pWeapon->DestroyItem();
	}
}

void CCSPlayer::DestroyWeapons( bool bDropC4 /* = true */ )
{
	// Destroy the Defuser
	if( HasDefuser() && mp_death_drop_defuser.GetBool() )
	{
		RemoveDefuser();
	}

	CBaseCombatWeapon *pWeapon = nullptr;

	// Destroy the primary weapon if it exists
	pWeapon = Weapon_GetSlot( WEAPON_SLOT_RIFLE );
	DestroyWeapon( pWeapon );

	// Destroy the secondary weapon if it exists
	pWeapon = Weapon_GetSlot( WEAPON_SLOT_PISTOL );
	DestroyWeapon( pWeapon );

	CBaseCombatWeapon *pC4 = Weapon_OwnsThisType( "weapon_c4" );
	if ( CSGameRules()->IsPlayingCoopMission() )
	{
		if ( pC4 )
			DestroyWeapon( pC4 );
	}

	// Destroy any grenades
	const char* GrenadePriorities[] =
	{
		"weapon_molotov",
		"weapon_incgrenade",
		"weapon_smokegrenade",
		"weapon_hegrenade",
		"weapon_flashbang",
		"weapon_tagrenade",
		"weapon_decoy",
	};

	CBaseCSGrenade *pGrenade = nullptr;
	for ( int i = 0; i < std::size( GrenadePriorities ); ++i )
	{
		pGrenade = entity_cast<CBaseCSGrenade>(Weapon_OwnsThisType(GrenadePriorities[i] ) );
		if ( pGrenade && pGrenade->HasAmmo() )
		{
			pGrenade->DestroyItem();
		}
	}

	if ( bDropC4 && pC4 )
	{
		// Drop the C4
		SetBombDroppedTime( gpGlobals->curtime );
		CSWeaponDrop( pC4, false, true );
	}
}

//Drop the appropriate weapons:
// Defuser if we have one
// C4 if we have one
// The best weapon we have, first check primary,
// then secondary and drop the best one

void CCSPlayer::DropWeapons( bool fromDeath, bool killedByEnemy )
{
	CBaseCombatWeapon *pC4 = Weapon_OwnsThisType( "weapon_c4" );
	if ( pC4 )
	{
		if ( mp_death_drop_c4.GetBool() == 1 )
		{
			SetBombDroppedTime( gpGlobals->curtime );
			CSWeaponDrop( pC4, false, true );
			if ( fromDeath )
			{
				if ( killedByEnemy )
				{
					( static_cast< CC4* > ( pC4 ) )->SetDroppedFromDeath( true );
				}
			}
		}
	}

	if( HasDefuser() && mp_death_drop_defuser.GetBool() )
	{

		if ( !CSGameRules()->IsWarmupPeriod() )
		{
			//Drop an item_defuser
			Vector vForward, vRight;
			AngleVectors( GetAbsAngles(), &vForward, &vRight, nullptr );

			CBaseAnimating *pDefuser = nullptr;
			if ( CSGameRules()->IsHostageRescueMap() )
				pDefuser = (CBaseAnimating * )CBaseEntity::Create( "item_cutters", WorldSpaceCenter(), GetLocalAngles(), nullptr );
			else
				pDefuser = (CBaseAnimating * )CBaseEntity::Create( "item_defuser", WorldSpaceCenter(), GetLocalAngles(), nullptr );
			pDefuser->ApplyAbsVelocityImpulse( vForward * 200 + vRight * random_valve->RandomFloat( -50, 50 ) );
		}

		RemoveDefuser();
	}

	if ( HasShield() )
	{
		DropShield();
	}

	if ( mp_death_drop_gun.GetInt() != 0 )
	{
		CWeaponCSBase* pWeapon = nullptr;

		if ( mp_death_drop_gun.GetInt() == 2 )
		{
			pWeapon = GetActiveCSWeapon();
			if ( pWeapon && !(pWeapon->GetSlot() == WEAPON_SLOT_PISTOL || pWeapon->GetSlot() == WEAPON_SLOT_RIFLE ) )
			{
				pWeapon = nullptr;
			}
		}

		if ( pWeapon == nullptr )
		{
			//drop the best weapon we have
			if( !DropWeaponSlot( WEAPON_SLOT_RIFLE, true ) )
				DropWeaponSlot( WEAPON_SLOT_PISTOL, true );

		}
	}

	// wills: note - this may seem counter-intuitive below,
	// but the player can only play grenade-related animations
	// (like throwing) while 'holding' the grenade WEAPON. This means
	// it's possible to still be holding the grenade WEAPON even
	// after the actual grenade itself is flying away, so the
	// player's throw anim can smoothly finish. That's why we need
	// to check if the grenade has emitted a projectile; we don't
	// want to drop a duplicate of the thrown grenade if we're killed
	// AFTER the grenade is in flight but BEFORE the throw anim is over.

	bool bGrenadeDropped = false;

	// drop any live grenades so they explode
	CBaseCSGrenade *pGrenade = entity_cast<CBaseCSGrenade>(GetActiveCSWeapon() );

	if ( pGrenade && pGrenade->HasEmittedProjectile() )
		pGrenade = nullptr; // the currently active grenade weapon, while active, is NOT eligible to drop because it has thrown a projectile into the world.

	if ( pGrenade )
	{
		if ( pGrenade->IsPinPulled() || pGrenade->IsBeingThrown() )
		{
			// NOTE[pmf]: Molotov is excluded from this list. Consider making this a weapon property
			if (
				pGrenade->ClassMatches("weapon_hegrenade" ) ||
				pGrenade->ClassMatches("weapon_flashbang" ) ||
				pGrenade->ClassMatches("weapon_smokegrenade" ) ||
				pGrenade->ClassMatches("weapon_decoy" ) )
			{
				pGrenade->DropGrenade();
				pGrenade->DecrementAmmo( this );
				bGrenadeDropped = true;
			}
		}

		if ( mp_death_drop_grenade.GetInt() == 2 && !bGrenadeDropped )
		{
			// drop currently active grenade
			bGrenadeDropped = CSWeaponDrop(pGrenade, false );
		}
	}

	if ( mp_death_drop_grenade.GetInt() == 3 )
	{
		for ( int i = 0; i < MAX_WEAPONS; ++i )
		{
			CBaseCSGrenade *pCurGrenade = entity_cast<CBaseCSGrenade>( GetWeapon( i ) );
			if ( pCurGrenade && pCurGrenade->HasAmmo() && !pCurGrenade->HasEmittedProjectile() )
			{
				bGrenadeDropped = CSWeaponDrop( pCurGrenade, false );
			}
		}
	}
	else if ( mp_death_drop_grenade.GetInt() != 0 && !bGrenadeDropped )
	{
		// drop the "best" grenade remaining according to the following priorities
		const char* GrenadePriorities[] =
		{
			"weapon_molotov",	// first slot might get overridden by player last held grenade type below
			"weapon_molotov",
			"weapon_incgrenade",
			"weapon_smokegrenade",
			"weapon_hegrenade",
			"weapon_flashbang",
			"weapon_tagrenade",
			"weapon_decoy",
		};

		switch ( m_nPreferredGrenadeDrop )
		{
		case WEAPON_FLASHBANG: GrenadePriorities[0] = "weapon_flashbang"; break;
		case WEAPON_MOLOTOV: GrenadePriorities[0] = "weapon_molotov"; break;
		case WEAPON_INCGRENADE: GrenadePriorities[0] = "weapon_incgrenade"; break;
		case WEAPON_HEGRENADE: GrenadePriorities[0] = "weapon_hegrenade"; break;
		case WEAPON_SMOKEGRENADE: GrenadePriorities[0] = "weapon_smokegrenade"; break;
		case WEAPON_DECOY: GrenadePriorities[0] = "weapon_decoy"; break;
		case WEAPON_TAGRENADE: GrenadePriorities[0] = "weapon_tagrenade"; break;
		}
		m_nPreferredGrenadeDrop = 0; // after we drop a preferred grenade make sure we reset the field

		for ( int i = 0; ( i < std::size( GrenadePriorities ) ) && !bGrenadeDropped; ++i )
		{
			pGrenade = entity_cast<CBaseCSGrenade>(Weapon_OwnsThisType(GrenadePriorities[i] ) );
			if ( pGrenade && pGrenade->HasAmmo() && !pGrenade->HasEmittedProjectile() )
			{
				bGrenadeDropped = CSWeaponDrop(pGrenade, false );
			}
		}
	}
/*
	CBaseCarribleItem *pItem = dynamic_cast< CBaseCarribleItem * >( Weapon_OwnsThisType( "weapon_carriableitem" ) );
	if ( pItem && pItem->HasAmmo() )
	{
		for ( int i = 1; i < pItem->Clip1(); ++i )
		{
			pItem->DropItem();
			pItem->DecrementAmmo( this );
		}

		// drop the remaining item
		CSWeaponDrop( pItem, false );
	}
*/
	if ( m_hCarriedHostage != nullptr && GetNumFollowers() > 0 )
	{
		CHostage *pHostage = entity_cast<CHostage>( m_hCarriedHostage.Get() );
		if ( pHostage )
			pHostage->DropHostage( GetAbsOrigin() );
	}
}

//-----------------------------------------------------------------------------
// Purpose: Put the player in the specified team
//-----------------------------------------------------------------------------
void CCSPlayer::ChangeTeam_Impl( int iTeamNum )
{
	if ( !CSGameRules() )
		return;

	if ( !GetGlobalTeam( iTeamNum ) )
	{
		Warning( "CCSPlayer::ChangeTeam( %d ) - invalid team index.\n", iTeamNum );
		return;
	}

	int iOldTeam = GetTeamNumber();

	// if this is our current team, just abort
	if ( iTeamNum == iOldTeam )
		return;

	/*
	// [wills] Trying to squash T-pose orphaned wearables. Note: it isn't great to remove wearables all over the place,
	// since it may trigger an unnecessary texture re-composite, which is potentially costly.
	RemoveAllWearables();
	*/

	if ( IsBot() && ( iTeamNum == TEAM_UNASSIGNED || iTeamNum == TEAM_SPECTATOR ) )
	{
		// Destroy weapons since bot is going away
		DestroyWeapons();
	}
	else
	{
		// [tj] Added a parameter so we know if it was death that caused the drop
		// Drop Our best weapon
		DropWeapons(false, false );
	}

	// [tj] Clear out dominations
	RemoveNemesisRelationships();

	// Always allow a change to spectator, and don't count it as one of our team changes.
	// We now store the old team, so if a player changes once to one team, then to spectator,
	// they won't be able to change back to their old old team, but will still be able to join
	// the team they initially changed to.
	if( iTeamNum != TEAM_SPECTATOR )
	{
		// set the play time for the round since we won't be logging it after changing teams
		CCS_GameStats.IncrementStat( this, CSSTAT_PLAYTIME, (int )CSGameRules()->GetRoundElapsedTime(), true );

		m_bTeamChanged = true;
		m_bJustBecameSpectator = false;
	}
	else
	{
		m_iOldTeam = iOldTeam;
		m_bJustBecameSpectator = true;
	}

	// do the team change:
	BaseClass::ChangeTeam_Impl( iTeamNum );

	if ( !IsBot() )
	{
		if ( GetTeamNumber() != TEAM_UNASSIGNED )
		{
			m_iLastTeam = GetTeamNumber();
		}
	}

	//reset class
	m_iClass = (int )CS_CLASS_NONE;

	// reset addons updates
	m_iAddonBits = 0;

	// update client state

	if ( iTeamNum == TEAM_UNASSIGNED )
	{
		// Never let a player sit idle as TEAM_UNASSIGNED. Start the auto team select timer.
		State_Transition( STATE_OBSERVER_MODE );
		ResetForceTeamThink();
		SetContextThink( &CBasePlayer::PlayerForceTeamThink, TICK_NEVER_THINK, CS_FORCE_TEAM_THINK_CONTEXT );
	}
	else if ( iTeamNum == TEAM_SPECTATOR )
	{
		//Reset money
		ResetAccount();

		RemoveAllItems( true );

		State_Transition( STATE_OBSERVER_MODE );
	}
	else // active player
	{
		if ( iOldTeam == TEAM_SPECTATOR )
		{
			// If they're switching from being a spectator to ingame player
			// [tj] Changed this so players either retain their existing money or,
			//		if they have less than the default, give them the default.
			int startMoney = CSGameRules()->GetStartMoney();
			if ( startMoney > GetAccountBalance() )
			{
				InitializeAccount( startMoney );
			}
		}

		// bots get to this state on TEAM_UNASSIGNED, yet they are marked alive.  Don't kill them.
		else if ( iOldTeam != TEAM_UNASSIGNED  && !IsDead() )
		{
			// Kill player if switching teams while alive
			CommitSuicide();
		}

		// Put up the class selection menu.
		HandleCommand_JoinClass();
		// State_Transition( STATE_PICKINGCLASS );
	}

	// Initialize the player counts now that a player has switched teams
	int NumDeadCT, NumDeadTerrorist, NumAliveTerrorist, NumAliveCT;
	CSGameRules()->InitializePlayerCounts( NumAliveTerrorist, NumAliveCT, NumDeadTerrorist, NumDeadCT );

	if ( !IsBot() )
	{
		// Fire a generic team change event to say that someone changed teams.
		// This is caught by the client, who then notifies their matchmaking framework
		// with the proper data to update matchmaking properties based on team distribution.
		IGameEvent *event = gameeventmanager->CreateEvent( "switch_team" );
		if ( event )
		{
			int numPlayers = GetGlobalTeam( TEAM_UNASSIGNED )->GetNumPlayers();
			int numSpectators = GetGlobalTeam( TEAM_SPECTATOR )->GetNumPlayers();
			int numCTs = 0, numTs = 0;

			CTeam *pTeam = GetGlobalTeam( TEAM_TERRORIST );
			for ( int i=0; i<pTeam->GetNumPlayers(); ++i )
			{
				if ( !pTeam->GetPlayer( i )->IsBot() )
				{
					++numPlayers;
					++numTs;
				}
			}
			pTeam = GetGlobalTeam( TEAM_CT );
			for ( int i=0; i<pTeam->GetNumPlayers(); ++i )
			{
				if ( !pTeam->GetPlayer( i )->IsBot() )
				{
					++numPlayers;
					++numCTs;
				}
			}

			event->SetInt( "numPlayers", numPlayers );
			event->SetInt( "numSpectators", numSpectators );

			CCSGameRules* pGameRules = CSGameRules();
			event->SetInt( "numTSlotsFree", pGameRules->MaxNumPlayersOnTerrTeam() - numTs );
			event->SetInt( "numCTSlotsFree", pGameRules->MaxNumPlayersOnCTTeam() - numCTs );

			// let the client know the average skill rank
			event->SetInt( "timeout", 0 );

			gameeventmanager->FireEvent( event );
		}
	}

	CSGameRules()->UpdateTeamClanNames( TEAM_TERRORIST );
	CSGameRules()->UpdateTeamClanNames( TEAM_CT );

	CCSPlayerResource *pResource = entity_cast<CCSPlayerResource>( g_pPlayerResource );
	if ( /*iTeamNum <= TEAM_SPECTATOR && */pResource )
	{
		for ( int i = 1; i <= gpGlobals->maxClients; i++ )
		{
			CCSPlayer* pPlayer = ( CCSPlayer* )UTIL_PlayerByIndex( i );
			if ( pPlayer && pPlayer == this )
				pResource->ResetPlayerTeammateColor( i );
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose: Put the player in the specified team without penalty
//-----------------------------------------------------------------------------
void CCSPlayer::SwitchTeam( int iTeamNum )
{
	if ( !GetGlobalTeam( iTeamNum ) || (iTeamNum != TEAM_CT && iTeamNum != TEAM_TERRORIST ) )
	{
		Warning( "CCSPlayer::SwitchTeam( %d ) - invalid team index.\n", iTeamNum );
		return;
	}

	int iOldTeam = GetTeamNumber();

	// if this is our current team, just abort
	if ( iTeamNum == iOldTeam )
		return;

	// [wills] Trying to squash T-pose orphaned wearables. Note: it isn't great to remove wearables all over the place,
	// since it may trigger an unnecessary texture re-composite, which is potentially costly.
	// RemoveAllWearables();

	// set the play time for the round since we won't be logging it after changing teams
	CCS_GameStats.IncrementStat( this, CSSTAT_PLAYTIME, (int )CSGameRules()->GetRoundElapsedTime(), true );

	// Always allow a change to spectator, and don't count it as one of our team changes.
	// We now store the old team, so if a player changes once to one team, then to spectator,
	// they won't be able to change back to their old old team, but will still be able to join
	// the team they initially changed to.
	m_bTeamChanged = true;

	// do the team change:
	BaseClass::ChangeTeam_Impl( iTeamNum );

	if( HasDefuser() )
	{
		RemoveDefuser();
	}

	m_iClass = PlayerModelInfo::GetPtr()->GetNextClassForTeam( iTeamNum );

	if ( IsControllingBot() )
	{
		// Switch team + controlling bot should reset the model class to the new one
		m_PreControlData.m_iClass = m_iClass;
	}

	// Initialize the player counts now that a player has switched teams
	int NumDeadCT, NumDeadTerrorist, NumAliveTerrorist, NumAliveCT;
	CSGameRules()->InitializePlayerCounts( NumAliveTerrorist, NumAliveCT, NumDeadTerrorist, NumDeadCT );

	CSGameRules()->UpdateTeamClanNames( TEAM_TERRORIST );
	CSGameRules()->UpdateTeamClanNames( TEAM_CT );
}

void CCSPlayer::ModifyOrAppendCriteria_Impl( AI_CriteriaSet& set )
{
	BaseClass::ModifyOrAppendCriteria_Impl( set );

	// Fix up the model name for rule matching
	char modelName[MAX_PATH];
	V_FileBase( STRING( GetModelName() ), modelName, sizeof( modelName ) );
	char *pEnd = V_stristr( modelName, "_var" );
	if ( pEnd )
		*pEnd = 0;

	int myteam = GetTeamNumber();
	int otherTeam = ( myteam == TEAM_CT ) ? TEAM_TERRORIST : TEAM_CT;

	set.AppendCriteria( "team", myteam );
	set.AppendCriteria( "model", modelName );
	set.AppendCriteria( "liveallies", GetTeam()->GetAliveMembers() );
	set.AppendCriteria( "liveenemies", GetGlobalTeam( otherTeam )->GetAliveMembers() );
}

void CCSPlayer::ModifyOrAppendPlayerCriteria_Impl( AI_CriteriaSet& set )
{
	// this is for giving player info to the hostage response system
	// and is as yet unused.
	// Eventually we could give the hostage a few tidbits about this player,
	// eg their health, what weapons they have, and the hostage could
	// comment accordingly.

	//do not append any player data to the Criteria!

	//we don't know which player we should be caring about
}


void CCSPlayer::StartNewBulletGroup()
{
	s_BulletGroupCounter++;
}

uint32 CCSPlayer::GetBulletGroup()
{
	return s_BulletGroupCounter;
}

void CCSPlayer::ResetBulletGroup()
{
	s_BulletGroupCounter = 0;
}

CDamageRecord::CDamageRecord( CCSPlayer * pPlayerDamager, CCSPlayer * pPlayerRecipient, int iDamage, int iCounter, int iActualHealthRemoved )
{
	if ( pPlayerDamager )
	{
		m_PlayerDamager = pPlayerDamager;
		m_PlayerDamagerControlledBot = pPlayerDamager->IsControllingBot() ? pPlayerDamager->GetControlledBot() : nullptr;
		V_strncpy( m_szPlayerDamagerName, pPlayerDamager->GetPlayerName(), sizeof(m_szPlayerDamagerName) );
	}
	else
	{
		V_strncpy( m_szPlayerDamagerName, "World", sizeof(m_szPlayerDamagerName) );
	}

	if ( pPlayerRecipient )
	{
		m_PlayerRecipient = pPlayerRecipient;
		m_PlayerRecipientControlledBot = pPlayerRecipient->IsControllingBot() ? pPlayerRecipient->GetControlledBot() : nullptr;
		V_strncpy( m_szPlayerRecipientName, pPlayerRecipient->GetPlayerName(), sizeof(m_szPlayerRecipientName) );
	}
	else
	{
		V_strncpy( m_szPlayerRecipientName, "World", sizeof(m_szPlayerRecipientName) );
	}

	m_iDamage = iDamage;
	m_iActualHealthRemoved = iActualHealthRemoved;
	m_iNumHits = 1;
	m_iLastBulletUpdate = iCounter;
}

bool CDamageRecord::IsDamageRecordStillValidForDamagerAndRecipient( CCSPlayer * pPlayerDamager, CCSPlayer * pPlayerRecipient )
{
	if ( ( pPlayerDamager   != m_PlayerDamager )   ||
		 ( pPlayerRecipient != m_PlayerRecipient ) ||
		 ( pPlayerDamager != nullptr   && pPlayerDamager->IsControllingBot()   && m_PlayerDamagerControlledBot   != pPlayerDamager->GetControlledBot() ) ||
		 ( pPlayerRecipient != nullptr && pPlayerRecipient->IsControllingBot() && m_PlayerRecipientControlledBot != pPlayerRecipient->GetControlledBot() )  )
	{
		return false;
	}

	return true;
}

//=======================================================
// Remember this amount of damage that we dealt for stats
//=======================================================
void CCSPlayer::RecordDamage( CCSPlayer* damageDealer, CCSPlayer* damageTaker, int iDamageDealt, int iActualHealthRemoved )
{
	for ( const auto &pDamageRecord : m_DamageList )
	{

		if ( pDamageRecord->IsDamageRecordStillValidForDamagerAndRecipient( damageDealer, damageTaker ) )
		{
			pDamageRecord->AddDamage( iDamageDealt, s_BulletGroupCounter, iActualHealthRemoved );
			return;
		}
	}

	m_DamageList.push_back( std::make_unique< CDamageRecord >( damageDealer, damageTaker, iDamageDealt, s_BulletGroupCounter, iActualHealthRemoved ) );
}

int CCSPlayer::GetNumAttackersFromDamageList( void )
{
	//Doesn't distinguish friend or enemy, this will return total friendly and enemy attackers
	int nTotalAttackers = 0;
	for ( const auto &pDamageRecord : m_DamageList )
	{
		if ( pDamageRecord->GetPlayerDamagerPtr() && pDamageRecord->GetPlayerRecipientPtr() == this )
			nTotalAttackers++;
	}
	return nTotalAttackers;
}

int CCSPlayer::GetMostNumHitsDamageRecordFrom( CCSPlayer *pAttacker )
{
	int iNumHits = 0;
	for ( const auto &pDamageRecord : m_DamageList )
	{
		if ( pDamageRecord->GetPlayerDamagerPtr() == pAttacker )
		{
			if ( pDamageRecord->GetNumHits() >= iNumHits )
				iNumHits = pDamageRecord->GetNumHits();
		}
	}
	return iNumHits;
}

//=======================================================
// Reset our damage given and taken counters
//=======================================================
void CCSPlayer::ResetDamageCounters()
{
	m_DamageList.clear();
}

void CCSPlayer::RemoveSelfFromOthersDamageCounters()
{
	// Now clear out any reference of this player in other players' damage lists.
	std::vector< CCSPlayer * > playerVector;
	CollectPlayers( &playerVector );

	for ( CCSPlayer *player : playerVector )
	{
		if ( player == this )
			continue;

		auto it = std::ranges::find_if( player->m_DamageList, [this]( const auto &pDamageRecord ) { return pDamageRecord->GetPlayerDamagerPtr() == this || pDamageRecord->GetPlayerRecipientPtr() == this; } );
		if ( it != player->m_DamageList.end() )
			player->m_DamageList.erase( it );
	}
}

//=======================================================
// Output the damage that we dealt to other players
//=======================================================
void CCSPlayer::OutputDamageTaken( void )
{
	if ( sv_damage_print_enable.GetBool() == false )
		return;

	bool bPrintHeader = true;
	CDamageRecord *pRecord;
	char buf[64];
	int msg_dest = HUD_PRINTCONSOLE;

	for ( const auto &pDamageRecord : m_DamageList )
	{
		if( bPrintHeader )
		{
			ClientPrint( this, msg_dest, "Player: %s1 - Damage Taken\n", GetPlayerName() );
			ClientPrint( this, msg_dest, "-------------------------\n" );
			bPrintHeader = false;
		}
		pRecord = pDamageRecord.get();

		if( pRecord && pRecord->GetPlayerRecipientPtr() == this )
		{
			if (pRecord->GetNumHits() == 1 )
			{
				V_snprintf( buf, sizeof(buf ), "%d in %d hit", pRecord->GetDamage(), pRecord->GetNumHits() );
			}
			else
			{
				V_snprintf( buf, sizeof(buf ), "%d in %d hits", pRecord->GetDamage(), pRecord->GetNumHits() );
			}
			ClientPrint( this, msg_dest, "Damage Taken from \"%s1\" - %s2\n", pRecord->GetPlayerDamagerName(), buf );
		}
	}
}

//=======================================================
// Output the damage that we took from other players
//=======================================================
void CCSPlayer::OutputDamageGiven( void )
{
	int nDamageGivenThisRound = 0;
	//CDamageRecord *pDamageList = pAttacker->GetDamageGivenList();
	for ( const auto &pDamageRecord : m_DamageList )
	{
		if ( pDamageRecord->GetPlayerDamagerPtr() &&
			pDamageRecord->GetPlayerDamagerPtr() == this &&
			pDamageRecord->GetPlayerRecipientPtr() &&
			pDamageRecord->GetPlayerRecipientPtr() != this &&
			IsOtherSameTeam( pDamageRecord->GetPlayerRecipientPtr()->GetTeamNumber() ) &&
			!IsOtherEnemy( pDamageRecord->GetPlayerRecipientPtr() ) )
		{
			nDamageGivenThisRound += pDamageRecord->GetActualHealthRemoved();
		}
	}

	IncrementTeamDamagePoints( nDamageGivenThisRound );
	m_bTDGaveProtectionWarningThisRound = false;

	if ( sv_damage_print_enable.GetBool() == false )
		return;

	bool bPrintHeader = true;
	CDamageRecord *pRecord;
	char buf[64];
	int msg_dest = HUD_PRINTCONSOLE;

	for ( const auto &pDamageRecord : m_DamageList )
	{
		if( bPrintHeader )
		{
			ClientPrint( this, msg_dest, "Player: %s1 - Damage Given\n", GetPlayerName() );
			ClientPrint( this, msg_dest, "-------------------------\n" );
			bPrintHeader = false;
		}

		pRecord = pDamageRecord.get();

		if( pRecord && pRecord->GetPlayerDamagerPtr() == this )
		{
			if (pRecord->GetNumHits() == 1 )
			{
				V_snprintf( buf, sizeof(buf ), "%d in %d hit", pRecord->GetDamage(), pRecord->GetNumHits() );
			}
			else
			{
				V_snprintf( buf, sizeof(buf ), "%d in %d hits", pRecord->GetDamage(), pRecord->GetNumHits() );
			}
			ClientPrint( this, msg_dest, "Damage Given to \"%s1\" - %s2\n", pRecord->GetPlayerRecipientName(), buf );
		}
	}
}

void CCSPlayer::SendLastKillerDamageToClient( CCSPlayer *pLastKiller )
{
	int nNumHitsGiven = 0;
	int nDamageGiven = 0;

	int nNumHitsTaken = 0;
	int nDamageTaken = 0;
	if ( sv_damage_print_enable.GetBool() )
	{
		for ( const auto &pDamageRecord : m_DamageList )
		{
			if( pDamageRecord->IsDamageRecordValidPlayerToPlayer() )
			{
				if ( pDamageRecord->IsDamageRecordStillValidForDamagerAndRecipient( this, pLastKiller ) )
				{
					nDamageGiven = pDamageRecord->GetDamage();
					nNumHitsGiven = pDamageRecord->GetNumHits();
				}
				if ( pDamageRecord->IsDamageRecordStillValidForDamagerAndRecipient( pLastKiller, this ) )
				{
					nDamageTaken = pDamageRecord->GetDamage();
					nNumHitsTaken = pDamageRecord->GetNumHits();
				}
			}
		}
	}

	// Send a user message to the local player with the hits/damage data
	//-----------------------------------------------------------------
	CSingleUserRecipientFilter filter( this );
	filter.MakeReliable();
	ks::net::CCSUsrMsg_SendLastKillerDamageToClient msg;
	msg.num_hits_given = nNumHitsGiven;
	msg.damage_given = nDamageGiven;
	msg.num_hits_taken = nNumHitsTaken;
	msg.damage_taken = nDamageTaken;
	SendUserMessage( filter, ks::net::CS_UM_SendLastKillerDamageToClient, msg );
	//-----------------------------------------------------------------
}

void CCSPlayer::CreateViewModel_Impl( int index /*=0*/ )
{
	contract_assert( index >= 0 && index < MAX_VIEWMODELS );

	if ( GetViewModel( index ) )
		return;

	CPredictedViewModel *vm = ( CPredictedViewModel * )CreateEntityByName( "predicted_viewmodel" );
	if ( vm )
	{
		vm->SetAbsOrigin( GetAbsOrigin() );
		vm->SetOwner( this );
		vm->SetIndex( index );
		DispatchSpawn( vm );
		vm->FollowEntity( this, false );
		m_hViewModel.Set( index, vm );
	}
}

bool CCSPlayer::HasC4() const
{
	return ( Weapon_OwnsThisType( "weapon_c4" ) != nullptr );
}

int CCSPlayer::GetNextObserverSearchStartPoint_Impl( bool bReverse )
{
	// Brock H. - TR - 05/05/09
	// If the server is set up to allow controllable bots,
	// and if we don't already have a target,
	// then start with the nearest controllable bot.
	if ( cv_bot_controllable.GetBool() )
	{
		if ( !IsValidObserverTarget( m_hObserverTarget.Get() ) )
		{
			if ( CCSBot *pBot = FindNearestControllableBot(true ) )
			{
				return pBot->entindex();
			}
			else if ( m_nLastKillerIndex > 0 )
			{
				return m_nLastKillerIndex;
			}
		}
	}

	// If we are currently watching someone who is dead, they must have died while we were watching (since
	// a dead guy is not a valid pick to start watching ).  He was given his killer as an observer target
	// when he died, so let's start by trying to observe his killer.  If we fail, we'll use the normal way.
	// And this is just the start point anyway, but we want to start the search here in case it is okay.
	if( m_hObserverTarget && !m_hObserverTarget->IsAlive() )
	{
		CCSPlayer *targetPlayer = ToCSPlayer(m_hObserverTarget );
		if( targetPlayer && targetPlayer->GetObserverTarget() )
			return targetPlayer->GetObserverTarget()->entindex();
	}

	return BaseClass::GetNextObserverSearchStartPoint_Impl( bReverse );
}

void CCSPlayer::PlayStepSound_Impl( Vector &vecOrigin, surfacedata_t *psurface, float fvol, bool force )
{
	BaseClass::PlayStepSound_Impl( vecOrigin, psurface, fvol, force );

	if ( !sv_footsteps.GetFloat() )
		return;

	if ( !psurface )
		return;

	m_iFootsteps++;
	IGameEvent * event = gameeventmanager->CreateEvent( "player_footstep" );
	if ( event )
	{
		event->SetInt("userid", GetUserID() );
		gameeventmanager->FireEvent( event );
	}

	m_bMadeFootstepNoise = true;
}

void CCSPlayer::ModifyTauntDuration( float flTimingChange )
{
	m_flLookWeaponEndTime -= flTimingChange;
	if ( !m_bUseNewAnimstate )
		m_PlayerAnimState->ModifyTauntDuration( flTimingChange );
}

void CCSPlayer::SelectDeathPose( const CTakeDamageInfo &info )
{
	MDLCACHE_CRITICAL_SECTION();
	if ( !GetModelPtr() )
		return;

	Activity aActivity = ACT_INVALID;
	int iDeathFrame = 0;

	if ( m_bUseNewAnimstate && m_PlayerAnimStateCSGO )
	{
		float flDeathYaw = 0;
		m_PlayerAnimStateCSGO->SelectDeathPose( info, m_LastHitGroup, aActivity, flDeathYaw );
		SetDeathPoseYaw( flDeathYaw );
	}
	else
	{
		SelectDeathPoseActivityAndFrame( this, info, m_LastHitGroup, aActivity, iDeathFrame );
	}

	if ( aActivity == ACT_INVALID )
	{
		SetDeathPose( ACT_INVALID );
		SetDeathPoseFrame( 0 );
		return;
	}

	SetDeathPose( SelectWeightedSequence( aActivity ) );
	SetDeathPoseFrame( iDeathFrame );
}

void CCSPlayer::HandleAnimEvent_Impl( animevent_t *pEvent )
{
	if ( pEvent->Event() == 4001 || pEvent->Event() == 4002 )
	{
		// Ignore these for now - soon we will be playing footstep sounds based on these events
		// that mark footfalls in the anims.
	}
	else if ( pEvent->Event() == AE_WPN_UNHIDE )
	{
		CWeaponCSBase *pWeapon = GetActiveCSWeapon();
		if ( pWeapon && pWeapon->GetWeaponWorldModel() )
		{
			pWeapon->ShowWeaponWorldModel( true );
		}
	}
	else if ( pEvent->Event() == AE_CL_EJECT_MAG || pEvent->Event() == AE_CL_EJECT_MAG_UNHIDE )
	{
		CAnimationLayer *pWeaponLayer = GetAnimOverlay( ANIMATION_LAYER_WEAPON_ACTION );
		if ( pWeaponLayer && pWeaponLayer->m_nDispatchedDst != ACT_INVALID )
		{
			// If the weapon is running a dispatched animation, we can eat these events from the player.
			// The weapon itself assumes the responsibility for these events when dispatched.
		}
		else
		{
			CWeaponCSBase *pWeapon = GetActiveCSWeapon();
			if ( pWeapon && pWeapon->GetWeaponWorldModel() )
			{
				pWeapon->GetWeaponWorldModel()->HandleAnimEvent( pEvent );
			}
		}
	}
	else
	{
		BaseClass::HandleAnimEvent_Impl( pEvent );
	}
}

bool CCSPlayer::CanChangeName( void )
{
	if ( IsBot() )
		return true;

	// enforce the minimum interval
	if ( (m_flNameChangeHistory[0] + MIN_NAME_CHANGE_INTERVAL ) >= gpGlobals->curtime )
	{
		return false;
	}

	// enforce that we dont do more than NAME_CHANGE_HISTORY_SIZE
	// changes within NAME_CHANGE_HISTORY_INTERVAL
	if ( (m_flNameChangeHistory[NAME_CHANGE_HISTORY_SIZE-1] + NAME_CHANGE_HISTORY_INTERVAL ) >= gpGlobals->curtime )
	{
		return false;
	}

	return true;
}

void CCSPlayer::ChangeName( const char *pszNewName )
{
	// make sure name is not too long
	char trimmedName[MAX_PLAYER_NAME_LENGTH];
	V_strncpy( trimmedName, pszNewName, sizeof( trimmedName ) );

	const char *pszOldName = GetPlayerName();

	if ( IsBot() && CSGameRules() && CSGameRules()->IsPlayingCooperativeGametype() )
	{}
	else
	{
		// send colored message to everyone
		CReliableBroadcastRecipientFilter filter;
		UTIL_SayText2Filter( filter, this, kEUtilSayTextMessageType_AllChat, "#Cstrike_Name_Change", pszOldName, trimmedName );

		// broadcast event
		IGameEvent * event = gameeventmanager->CreateEvent( "player_changename" );
		if ( event )
		{
			event->SetInt( "userid", GetUserID() );
			event->SetString( "oldname", pszOldName );
			event->SetString( "newname", trimmedName );
			gameeventmanager->FireEvent( event );
		}
	}

	// change shared player name
	SetPlayerName( trimmedName );
	if ( m_uiAccountId )
	{
		if ( CCSGameRules::CQMMPlayerData_t *pQMM = CSGameRules()->QueuedMatchmakingPlayersDataFind( m_uiAccountId ) )
		{
			V_strncpy( pQMM->m_chPlayerName, this->GetPlayerName(), std::size( pQMM->m_chPlayerName ) );
		}
	}

	// tell engine to use new name
	engine->ClientCommand( edict(), "name \"%s\"", GetPlayerName() );

	// remember time of name change
	for ( int i=NAME_CHANGE_HISTORY_SIZE-1; i>0; i-- )
	{
		m_flNameChangeHistory[i] = m_flNameChangeHistory[i-1];
	}

	m_flNameChangeHistory[0] = gpGlobals->curtime; // last change
}

bool CCSPlayer::StartReplayMode_Impl( float fDelay, float fDuration, int iEntity )
{
	if ( !BaseClass::StartReplayMode_Impl( fDelay, fDuration, iEntity ) )
		return false;

	CSingleUserRecipientFilter filter( this );
	filter.MakeReliable();

	ks::net::CCSUsrMsg_KillCam msg;

	msg.obs_mode = OBS_MODE_IN_EYE;

		if ( m_hObserverTarget.Get() )
		{
		msg.first_target = m_hObserverTarget.Get()->entindex();	// first target
		msg.second_target = entindex();	//second target
		}
		else
		{
		msg.first_target = entindex();	// first target
		msg.second_target = 0;	//second target
		}

	SendUserMessage( filter, ks::net::CS_UM_KillCam, msg );

	ClientPrint( this, HUD_PRINTCENTER, "Kill Cam Replay" );

	return true;
}

static void replay_start( const CCommand &args );
static ConCommand replay_start_command( side_registry(), "replay_start", replay_start, "Start GOTV replay: replay_start <delay> [<player name or index>]", FCVAR_CHEAT );
static void replay_start( const CCommand &args )
{
	if ( CBasePlayer *pPlayer = UTIL_GetCommandClient() )
	{
		float flDelay = HLTV_MIN_DIRECTOR_DELAY + 1;
		int nPlayerEntIndex = pPlayer->entindex(), nObserverEntIndex = nPlayerEntIndex;
		if ( args.ArgC() > 1 )
		{
			flDelay = V_atof( args.Arg( 1 ) );
			if ( args.ArgC() > 2 )
			{
				const char *pOtherPlayerName = args.Arg( 2 );
				nObserverEntIndex = V_atoi( pOtherPlayerName );
				if ( nObserverEntIndex )
				{
					if ( CBasePlayer *pObserverPlayer = UTIL_PlayerByIndex( nObserverEntIndex ) )
					{
						Msg( "replpaying from %s (%d) pov\n", pObserverPlayer->GetPlayerName(), nObserverEntIndex );
					}
				}
				else
				{
					CBasePlayer *pObserverPlayer = UTIL_PlayerByName( pOtherPlayerName );
					if ( pObserverPlayer )
					{
						nObserverEntIndex = pObserverPlayer->entindex();
						Msg( "replpaying from %s (%d) pov\n", pObserverPlayer->GetPlayerName(), nObserverEntIndex );
					}
				}
			}
		}
		HltvReplayParams_t params;
		params.m_nPrimaryTargetEntIndex = nObserverEntIndex;
		params.m_flDelay = flDelay;
		engine->StartClientHltvReplay( nPlayerEntIndex - 1, params );
	}
}

static void replay_death( const CCommand &args );
static ConCommand replay_death_command( side_registry(), "replay_death", replay_death, "start hltv replay of last death", FCVAR_CHEAT );
static void replay_death( const CCommand &args )
{
	CBasePlayer *pBasePlayer = UTIL_GetCommandClient();
	if ( !pBasePlayer )
		return;

	CCSPlayer *pPlayer = entity_cast<CCSPlayer>( pBasePlayer );
	if ( !pPlayer )
		return;
	ClientReplayEventParams_t params( ks::net::REPLAY_EVENT_DEATH ) ;
	pPlayer->StartHltvReplayEvent( params );
}

static void replay_stop( const CCommand &args );
static ConCommand replay_stop_command( side_registry(), "replay_stop", replay_stop, "stop hltv replay", FCVAR_GAMEDLL_FOR_REMOTE_CLIENTS );
static void replay_stop( const CCommand &args )
{
	if ( CBasePlayer *pPlayer = UTIL_GetCommandClient() )
	{
		int nPlayerEntIndex = pPlayer->entindex();
		engine->StopClientHltvReplay( nPlayerEntIndex - 1 );
	}
}

void CCSPlayer::StopReplayMode_Impl()
{
	BaseClass::StopReplayMode_Impl();

	CSingleUserRecipientFilter filter( this );
	filter.MakeReliable();

	ks::net::CCSUsrMsg_KillCam msg;

	msg.obs_mode = OBS_MODE_NONE;
	msg.first_target = 0;	// first target
	msg.second_target = 0;	//second target

	SendUserMessage( filter, ks::net::CS_UM_KillCam, msg );
}

void CCSPlayer::PlayUseDenySound_Impl()
{
	// Don't do a sound here because it can mute your footsteps giving you an advantage.
	// The CS:S content for this sound is silent anyways.
	//EmitSound( "Player.UseDeny" );
}

// [menglish, tj] This is where we reset all the per-round information for achievements for this player
void CCSPlayer::ResetRoundBasedAchievementVariables()
{
	m_KillingSpreeStartTime = -1;

	int numCTPlayers = 0, numTPlayers = 0;
	for (int i = 0; i < std::ssize( g_Teams ); i++ )
	{
		if(g_Teams[i] )
		{
			if ( g_Teams[i]->GetTeamNumber() == TEAM_CT )
				numCTPlayers = g_Teams[i]->GetNumPlayers();
			else if(g_Teams[i]->GetTeamNumber() == TEAM_TERRORIST )
				numTPlayers = g_Teams[i]->GetNumPlayers();
		}
	}
	m_NumEnemiesKilledThisRound = 0;
	m_NumEnemiesKilledThisSpawn = 0;
	m_maxNumEnemiesKillStreak = 0;
	m_bLastKillUsedUniqueWeapon = false;

	m_NumChickensKilledThisSpawn = 0;

	if(GetTeamNumber() == TEAM_CT )
		m_NumEnemiesAtRoundStart = numTPlayers;
	else if(GetTeamNumber() == TEAM_TERRORIST )
		m_NumEnemiesAtRoundStart = numCTPlayers;

	//Clear the previous owner field for currently held weapons
	CWeaponCSBase* pWeapon = entity_cast<CWeaponCSBase>(Weapon_GetSlot( WEAPON_SLOT_RIFLE ) );
	if ( pWeapon )
	{
		pWeapon->SetPreviousOwner(nullptr );
	}
	pWeapon = entity_cast<CWeaponCSBase>(Weapon_GetSlot( WEAPON_SLOT_PISTOL ) );
	if ( pWeapon )
	{
		pWeapon->SetPreviousOwner(nullptr );
	}

	//Clear list of weapons used to get kills
	m_killWeapons.clear();

	//Clear sliding window of kill times
	m_killTimes.clear();

	//clear round kills
	m_enemyPlayersKilledThisRound.clear();

	m_killsWhileBlind = 0;
	m_bombCarrierkills = 0;
	m_knifeKillBombPlacer = false;

	m_bSurvivedHeadshotDueToHelmet = false;

	m_gooseChaseStep = GC_NONE;
	m_defuseDefenseStep = DD_NONE;
	m_pGooseChaseDistractingPlayer = nullptr;

	m_bMadeFootstepNoise = false;
	m_knifeKillsWhenOutOfAmmo = 0;
	m_attemptedBombPlace = false;

	m_bombPickupTime = -1.0f;
	m_bombPlacedTime = -1.0f;
	m_bombDroppedTime = -1.0f;
	m_killedTime = -1.0f;
	m_spawnedTime = -1.0f;
	m_longestLife = -1.0f;
	m_triggerPulled = false;
	m_triggerPulls = 0;

	m_bMadePurchseThisRound = false;

	m_bKilledDefuser = false;
	m_bKilledRescuer = false;
	m_maxGrenadeKills = 0;
	m_grenadeDamageTakenThisRound = 0;
	m_firstShotKills = 0;
	m_hasReloaded = false;

	WieldingKnifeAndKilledByGun(false );
	SetWasKilledThisRound(false );
	m_WeaponTypesUsed.clear();
	m_WeaponTypesHeld.clear();
	m_WeaponTypesRunningOutOfAmmo.clear();
	m_BurnDamageDeltVec.clear();
	m_bPickedUpDefuser = false;
	m_bPickedUpWeapon = false;
	m_bDefusedWithPickedUpKit = false;
	m_bAttemptedDefusal = false;
	m_flDefusedBombWithThisTimeRemaining = 0;
}

void CCSPlayer::HandleEndOfRound()
{
	// store longest life time (for funfacts )
	if( gpGlobals->curtime - m_spawnedTime > m_longestLife )
	{
		m_longestLife = gpGlobals->curtime - m_spawnedTime;
	}

	AllowImmediateDecalPainting();

	RecordRebuyStructLastRound();
}

void CCSPlayer::RecordRebuyStructLastRound( void )
{

	if ( !m_rebuyStruct.isEmpty() )
	{
		m_rebuyStructLastRound = m_rebuyStruct;
		m_rebuyStruct.Clear();
	}
}

void CCSPlayer::SetKilledTime( float time )
{
	m_killedTime = time;
	if( m_killedTime - m_spawnedTime > m_longestLife )
	{
		m_longestLife = m_killedTime - m_spawnedTime;
	}
}

/**
 *	static public CCSPlayer::GetCSWeaponIDCausingDamange()
 *
 *		Helper function to get the weapon info for the weapon causing damage.
 *		This is slightly non-trivial because when the damage is from a
 *		grenade, we don't have a pointer to the original weapon (and in any
 *		case, the object may no longer be around).
 */
const CCSWeaponInfo* CCSPlayer::GetWeaponInfoFromDamageInfo( const CTakeDamageInfo &info )
{
	CWeaponCSBase* pWeapon = entity_cast<CWeaponCSBase>( info.GetWeapon() );
	if ( pWeapon != nullptr )
		return &pWeapon->GetCSWpnData();

	// if the inflictor is a grenade, we won't have a weapon in the damageinfo structure, but we can get the weaponinfo directly from the projectile
	CBaseCSGrenadeProjectile* pGrenade = entity_cast<CBaseCSGrenadeProjectile>( info.GetInflictor() );
	if ( pGrenade )
		return pGrenade->m_pWeaponInfo;

	CInferno* pInferno = entity_cast<CInferno>( info.GetInflictor() );
	if ( pInferno )
		return pInferno->GetSourceWeaponInfo();

	return nullptr;
}

void CCSPlayer::RestoreWeaponOnC4Abort( void )
{
	if ( !m_lastWeaponBeforeC4AutoSwitch )
	{
		return;
	}
	else
	{
		if ( GetActiveCSWeapon() )
		{
			GetActiveCSWeapon()->SendWeaponAnim( ACT_VM_IDLE );
		}

		Weapon_Switch( m_lastWeaponBeforeC4AutoSwitch );
	}
}

void CCSPlayer::PlayerUsedKnife( void )
{
	// Player immunity in gun game is cleared upon weapon use
	ClearGunGameImmunity();
}

void CCSPlayer::PlayerUsedGrenade( int nWeaponID )
{
	// Player immunity in gun game is cleared upon weapon use
	ClearGunGameImmunity();

	if ( CSGameRules()->IsPlayingGunGameTRBomb() )
	{
		// Clear ownership flag for a grenade used in TR mode
		if ( nWeaponID == WEAPON_FLASHBANG && m_bGunGameTRModeHasFlashbang )
		{
			m_bGunGameTRModeHasFlashbang = false;
		}
		else if ( nWeaponID == WEAPON_HEGRENADE && m_bGunGameTRModeHasHEGrenade )
		{
			m_bGunGameTRModeHasHEGrenade = false;
		}
		else if ( nWeaponID == WEAPON_MOLOTOV && m_bGunGameTRModeHasMolotov )
		{
			m_bGunGameTRModeHasMolotov = false;
		}
		else if ( nWeaponID == WEAPON_INCGRENADE && m_bGunGameTRModeHasIncendiary )
		{
			m_bGunGameTRModeHasIncendiary = false;
		}
	}
}
void CCSPlayer::PlayerUsedFirearm( CBaseCombatWeapon* pBaseWeapon )
{
	// Player immunity in gun game is cleared upon weapon use
	ClearGunGameImmunity();

	if ( pBaseWeapon )
	{
		CWeaponCSBase* pWeapon = entity_cast<CWeaponCSBase>( pBaseWeapon );

		if ( pWeapon )
		{
			CSWeaponType weaponType = pWeapon->GetWeaponType();
			CSWeaponID weaponID = static_cast<CSWeaponID>( pWeapon->GetCSWeaponID() );

			if ( weaponType != WEAPONTYPE_KNIFE && weaponType != WEAPONTYPE_C4 && weaponType != WEAPONTYPE_GRENADE )
			{
				if ( ks::find_index( m_WeaponTypesUsed, weaponID ) == -1 )
				{
					// Add this weapon to the list of weapons used by the player
					m_WeaponTypesUsed.push_back( weaponID );
				}
			}
		}
	}
}

void CCSPlayer::AddBurnDamageDelt( int entityIndex )
{
	if ( ks::find_index( m_BurnDamageDeltVec, entityIndex ) == -1 )
	{
		// Add this index to the list
		m_BurnDamageDeltVec.push_back( entityIndex );
	}

}

int CCSPlayer::GetNumPlayersDamagedWithFire()
{
	return std::ssize( m_BurnDamageDeltVec );
}
void CCSPlayer::PlayerEmptiedAmmoForFirearm( CBaseCombatWeapon* pBaseWeapon )
{
	if ( pBaseWeapon )
	{
		CWeaponCSBase* pWeapon = entity_cast<CWeaponCSBase>( pBaseWeapon );

		if ( pWeapon )
		{
			CSWeaponType weaponType = pWeapon->GetWeaponType();
			CSWeaponID weaponID = static_cast<CSWeaponID>( pWeapon->GetCSWeaponID() );

			if ( weaponType != WEAPONTYPE_KNIFE && weaponType != WEAPONTYPE_C4 && weaponType != WEAPONTYPE_GRENADE )
			{
				if ( ks::find_index( m_WeaponTypesRunningOutOfAmmo, weaponID ) == -1 )
				{
					// Add this weapon to the list of weapons used by the player
					m_WeaponTypesRunningOutOfAmmo.push_back( weaponID );
				}
			}
		}
	}
}

bool CCSPlayer::DidPlayerEmptyAmmoForWeapon( CBaseCombatWeapon* pBaseWeapon )
{
	if ( pBaseWeapon )
	{
		CWeaponCSBase* pWeapon = entity_cast<CWeaponCSBase>( pBaseWeapon );

		if ( pWeapon )
		{
			CSWeaponType weaponType = pWeapon->GetWeaponType();
			CSWeaponID weaponID = static_cast<CSWeaponID>( pWeapon->GetCSWeaponID() );

			if ( weaponType != WEAPONTYPE_KNIFE && weaponType != WEAPONTYPE_C4 && weaponType != WEAPONTYPE_GRENADE )
			{
				if ( ks::find_index( m_WeaponTypesRunningOutOfAmmo, weaponID ) != -1 )
				{
					return true;

				}
			}
		}
	}

	return false;
}

void CCSPlayer::SetWasKilledThisRound(bool wasKilled )
{
	m_wasKilledThisRound = wasKilled;
	if( wasKilled )
	{
		m_numRoundsSurvived = 0;
	}
}
/**
 *	public CCSPlayer::ProcessPlayerDeathAchievements()
 *
 *		Do Achievement processing whenever a player is killed
 *
 *  Parameters:
 * 		pAttacker -
 * 		pVictim -
 * 		info -
 */
void CCSPlayer::ProcessPlayerDeathAchievements( CCSPlayer *pAttacker, CCSPlayer *pVictim, const CTakeDamageInfo &info )
{
	contract_assert( pVictim != nullptr );
	CBaseEntity *pInflictor = info.GetInflictor();
	if ( pVictim )
	{
		pVictim->SetWasKilledThisRound(true );
		pVictim->m_lowHealthGoalTime = 0.0f;

	}
	// all these achievements require a valid attacker on a different team
	if ( pAttacker != nullptr && pVictim != nullptr && pVictim->GetTeamNumber() != pAttacker->GetTeamNumber() )
	{
		// get the weapon used - some of the achievements will need this data
		CWeaponCSBase* pVictimWeapon = entity_cast<CWeaponCSBase>(pVictim->GetActiveWeapon() );
		const CCSWeaponInfo* pAttackerWeaponInfo = GetWeaponInfoFromDamageInfo( info );
		CSWeaponID attackerWeaponId = pAttackerWeaponInfo ? pAttackerWeaponInfo->m_weaponId : WEAPON_NONE;

		bool bIsAttackerEligibleForAchievements = !pAttacker->HasControlledBotThisRound() &&
												  !pAttacker->HasBeenControlledThisRound();

		if (pVictim->m_bIsDefusing )
		{
			pAttacker->AwardAchievement( CSKilledDefuser );
			pAttacker->m_bKilledDefuser = true;

			if (attackerWeaponId == WEAPON_HEGRENADE && bIsAttackerEligibleForAchievements)
			{
				pAttacker->AwardAchievement( CSKilledDefuserWithGrenade );
			}
		}

		// [pfreese] Achievement check for attacker killing player while reloading
		if (pVictim->IsReloading() && bIsAttackerEligibleForAchievements )
		{
			pAttacker->AwardAchievement( CSKillEnemyReloading );
		}

		// check for first shot kills
		const CWeaponCSBase* pAttackerWeapon = entity_cast<CWeaponCSBase>( info.GetWeapon() );
		if ( pAttackerWeapon && CSGameRules()->IsPlayingGunGameProgressive() )
		{
			// CSN-8954 - m_iClip1 gets decremented AFTER these achievement checks, so this was previously counting kills with the second bullet.
			// also restricting to arms race to match the description.
			if ( pAttackerWeapon->UsesClipsForAmmo1() && (pAttackerWeapon->Clip1() /*+ 1*/ == pAttackerWeapon->GetMaxClip1() && bIsAttackerEligibleForAchievements ) )
			{
				pAttacker->IncrementFirstShotKills(1 );
				if ( pAttacker->GetFirstShotKills() >= 3 )
				{
					pAttacker->AwardAchievement( CSFirstBulletKills );
				}
			}
			else
			{ // if we missed one first shot kill, start our tracking over
				pAttacker->ResetFirstShotKills();
			}
		}

		if ( pAttacker->m_bulletsFiredSinceLastSpawn == 1 && CSGameRules()->IsPlayingGunGameProgressive() && bIsAttackerEligibleForAchievements )
		{
			pAttacker->AwardAchievement( CSBornReady );
		}

		if ( pVictim->IsRescuing() )
		{
			// Ensure the killer did not injure any hostages
			if ( !pAttacker->InjuredAHostage() && bIsAttackerEligibleForAchievements )
			{
				pAttacker->AwardAchievement( CSKilledRescuer );
				pAttacker->m_bKilledRescuer = true;
			}
		}

		// [menglish] Achievement check for doing 95% or more damage to a player and having another player kill them
		for ( const auto &pDamageRecord : pVictim->m_DamageList )
		{
			if ( pDamageRecord->IsDamageRecordValidPlayerToPlayer() &&
				 pDamageRecord->GetPlayerRecipientPtr() == pVictim &&
				 pDamageRecord->GetPlayerDamagerPtr() != pAttacker &&
				 (pDamageRecord->GetDamage() >= pVictim->GetMaxHealth() - AchievementConsts::DamageNoKill_MaxHealthLeftOnKill ) &&
				 pVictim->IsOtherEnemy( pDamageRecord->GetPlayerDamagerPtr() ) &&
				 !pDamageRecord->GetPlayerDamagerPtr()->HasControlledBotThisRound() &&
				 !pDamageRecord->GetPlayerDamagerPtr()->HasBeenControlledThisRound() )
			{
				pDamageRecord->GetPlayerDamagerPtr()->AwardAchievement( CSDamageNoKill );
			}
		}

		pAttacker->m_NumEnemiesKilledThisRound++;
		pAttacker->m_NumEnemiesKilledThisSpawn++;
		if ( pAttacker->m_NumEnemiesKilledThisSpawn > pAttacker->m_maxNumEnemiesKillStreak )
			pAttacker->m_maxNumEnemiesKillStreak = pAttacker->m_NumEnemiesKilledThisSpawn;

		//store a list of kill times for spree tracking
		pAttacker->m_killTimes.push_back( gpGlobals->curtime );

		//Add the victim to the list of players killed this round
		pAttacker->m_enemyPlayersKilledThisRound.push_back( pVictim );

		//Calculate Avenging for all players the victim has killed
		for ( int avengedIndex = 0; avengedIndex < std::ssize( pVictim->m_enemyPlayersKilledThisRound ); avengedIndex++ )
		{
			CCSPlayer* avengedPlayer = pVictim->m_enemyPlayersKilledThisRound[avengedIndex];

			if (avengedPlayer )
			{
				//Make sure you are avenging someone on your own team (This is the expected flow. Just here to avoid edge cases like team-switching ).
				if ( avengedPlayer->IsOtherSameTeam( pAttacker->GetTeamNumber() ) )
				{
					CCS_GameStats.Event_PlayerAvengedTeammate(pAttacker, pVictim->m_enemyPlayersKilledThisRound[avengedIndex] );
				}
			}
		}

		//remove elements older than a certain time
		while ( !pAttacker->m_killTimes.empty() && pAttacker->m_killTimes[0] + AchievementConsts::KillingSpree_WindowTime < gpGlobals->curtime )
		{
			pAttacker->m_killTimes.erase( pAttacker->m_killTimes.begin() + 0 );
		}

		//If we killed enough players in the time window, award the achievement
		if ( CSGameRules()->IsPlayingClassic() && std::ssize( pAttacker->m_killTimes ) >= AchievementConsts::KillingSpree_Kills && bIsAttackerEligibleForAchievements )
		{
			pAttacker->m_KillingSpreeStartTime = gpGlobals->curtime;
			pAttacker->AwardAchievement( CSKillingSpree );
		}

		// Did the attacker just kill someone on a killing spree?
		if ( pVictim->m_KillingSpreeStartTime >= 0 && pVictim->m_KillingSpreeStartTime - gpGlobals->curtime <= AchievementConsts::KillingSpreeEnder_TimeWindow && bIsAttackerEligibleForAchievements )
		{
			pAttacker->AwardAchievement( CSKillingSpreeEnder );
		}

		// Check the "killed someone with their own weapon" achievement
		if ( pAttackerWeapon &&
			bIsAttackerEligibleForAchievements &&
			pAttackerWeapon->GetPreviousOwner() == pVictim )
		{
			pAttacker->AwardAchievement( CSKillEnemyWithFormerGun );
		}

		// If this player has killed the entire team award him the achievement
		if ( pAttacker->m_NumEnemiesKilledThisRound == pAttacker->m_NumEnemiesAtRoundStart &&
			pAttacker->m_NumEnemiesKilledThisRound >= AchievementConsts::KillEnemyTeam_MinKills &&
			bIsAttackerEligibleForAchievements )
		{
			if ( CSGameRules()->IsPlayingClassic() )
			{
				pAttacker->AwardAchievement( CSKillEnemyTeam );
			}

			if ( CSGameRules()->IsPlayingGunGameTRBomb() && CSGameRules()->m_bBombPlanted == false )
			{
				if ( pAttacker->GetTeamNumber() == TEAM_CT )
				{
					pAttacker->AwardAchievement( CSKillEnemyTerrTeamBeforeBombPlant );
				}
				else
				{
					pAttacker->AwardAchievement( CSKillEnemyCTTeamBeforeBombPlant );
				}
			}
		}

		if ( pVictim->JustLeftSpawnImmunity() && bIsAttackerEligibleForAchievements && CSGameRules()->IsPlayingGunGameProgressive() )
		{
			pAttacker->AwardAchievement( CSSpawnCamper );
		}

		//If this is a posthumous kill award the achievement
		if ( !pAttacker->IsAlive() && attackerWeaponId == WEAPON_HEGRENADE && bIsAttackerEligibleForAchievements )
		{
			CCS_GameStats.IncrementStat(pAttacker, CSSTAT_GRENADE_POSTHUMOUSKILLS, 1 );
			ToCSPlayer(pAttacker )->AwardAchievement( CSPosthumousGrenadeKill );
		}

		if ( pAttacker->GetActiveWeapon() &&
			pAttacker->GetActiveWeapon()->Clip1() == 1 &&
			pAttackerWeapon &&
			pAttackerWeapon->GetWeaponType() != WEAPONTYPE_SNIPER_RIFLE &&
			pAttackerWeapon->GetWeaponType() != WEAPONTYPE_KNIFE &&
			attackerWeaponId != WEAPON_TASER )
		{
			if (pInflictor == pAttacker && bIsAttackerEligibleForAchievements )
			{
				pAttacker->AwardAchievement( CSKillEnemyLastBullet );
				CCS_GameStats.IncrementStat( pAttacker, CSSTAT_KILLS_WITH_LAST_ROUND, 1 );
			}
		}

		// [dwenger] Fun-fact processing
		if ( pVictimWeapon && pVictimWeapon->GetWeaponType() == WEAPONTYPE_KNIFE && !pVictimWeapon->IsA( WEAPON_TASER ) &&
			pInflictor == pAttacker &&
			pAttackerWeapon &&
			!pAttackerWeapon->IsA( WEAPON_KNIFE ) &&
			pAttackerWeapon->GetWeaponType() != WEAPONTYPE_C4 &&
			pAttackerWeapon->GetWeaponType() != WEAPONTYPE_GRENADE &&
			!pVictim->HasControlledBotThisRound() &&
			!pVictim->HasBeenControlledThisRound() )
		{
			// Victim was wielding knife when killed by a gun
			pVictim->WieldingKnifeAndKilledByGun( true );
		}

		//see if this is a unique weapon
		if ( attackerWeaponId != WEAPON_NONE  )
		{
			if ( ks::find_index( pAttacker->m_killWeapons, attackerWeaponId ) == -1 )
			{
				pAttacker->m_bLastKillUsedUniqueWeapon = true;

				pAttacker->m_killWeapons.push_back( attackerWeaponId );
				if (std::ssize( pAttacker->m_killWeapons ) >= AchievementConsts::KillsWithMultipleGuns_MinWeapons &&
					bIsAttackerEligibleForAchievements && !CSGameRules()->IsPlayingGunGameProgressive() )
				{
					pAttacker->AwardAchievement( CSKillsWithMultipleGuns );
				}
			}
			else
			{
				pAttacker->m_bLastKillUsedUniqueWeapon = false;
			}
		}

		//Check for kills while blind
		if ( pAttacker->IsBlindForAchievement() )
		{
			//if this is from a different blinding, restart the kill counter and set the time
			if ( pAttacker->m_blindStartTime != pAttacker->m_firstKillBlindStartTime )
			{
				pAttacker->m_killsWhileBlind = 0;
				pAttacker->m_firstKillBlindStartTime = pAttacker->m_blindStartTime;
			}

			++pAttacker->m_killsWhileBlind;
			if ( pAttacker->m_killsWhileBlind >= AchievementConsts::KillEnemiesWhileBlind_Kills && bIsAttackerEligibleForAchievements )
			{
				pAttacker->AwardAchievement( CSKillEnemiesWhileBlind );
			}

			if ( pAttacker->m_killsWhileBlind >= AchievementConsts::KillEnemiesWhileBlindHard_Kills && bIsAttackerEligibleForAchievements )
			{
				pAttacker->AwardAchievement( CSKillEnemiesWhileBlindHard );
			}
		}

		//Check sniper killing achievements
		bool victimZoomed = ( pVictim->GetFOV() != pVictim->GetDefaultFOV() );
		bool attackerZoomed = ( pAttacker->GetFOV() != pAttacker->GetDefaultFOV() );
		bool attackerUsedSniperRifle = pAttackerWeapon && pAttackerWeapon->GetWeaponType() == WEAPONTYPE_SNIPER_RIFLE && pInflictor == pAttacker;
		if ( victimZoomed && attackerUsedSniperRifle && bIsAttackerEligibleForAchievements )
		{
			pAttacker->AwardAchievement( CSKillSniperWithSniper );
		}

		if ( attackerWeaponId == WEAPON_KNIFE && victimZoomed && bIsAttackerEligibleForAchievements )
		{
			pAttacker->AwardAchievement( CSKillSniperWithKnife );
		}
		if ( attackerUsedSniperRifle && !attackerZoomed && bIsAttackerEligibleForAchievements )
		{
			pAttacker->AwardAchievement( CSHipShot );
		}

		//Kill a player at low health
		if ( pAttacker->IsAlive() && pAttacker->GetHealth() <= AchievementConsts::KillWhenAtLowHealth_MaxHealth && bIsAttackerEligibleForAchievements )
		{
			pAttacker->AwardAchievement( CSKillWhenAtLowHealth );
		}
		//Kill a player at medium health
		if ( pAttacker->IsAlive() && pAttacker->GetHealth() <= AchievementConsts::KillWhenAtMediumHealth_MaxHealth && bIsAttackerEligibleForAchievements )
		{
			pAttacker->m_iMediumHealthKills++;
		}
		//Kill a player with a knife during the pistol round
		if ( CSGameRules()->IsPistolRound() && CSGameRules()->IsPlayingClassic() )
		{
			if ( attackerWeaponId == WEAPON_KNIFE && bIsAttackerEligibleForAchievements )
			{
				pAttacker->AwardAchievement( CSPistolRoundKnifeKill );
			}
		}

		// [tj] Check for dual elites fight
		CWeaponCSBase* victimWeapon = pVictim->GetActiveCSWeapon();

		if ( victimWeapon )
		{
			CSWeaponID victimWeaponID = static_cast<CSWeaponID>( victimWeapon->GetCSWeaponID() );

			if (attackerWeaponId == WEAPON_ELITE && victimWeaponID == WEAPON_ELITE && bIsAttackerEligibleForAchievements )
			{
				pAttacker->AwardAchievement( CSWinDualDuel );
			}
		}

		// [tj] See if the attacker or defender are in the air [sbodenbender] dont include ladders
		bool attackerInAir = pAttacker->GetMoveType() != MOVETYPE_LADDER && pAttacker->GetNearestSurfaceBelow(AchievementConsts::KillInAir_MinimumHeight ) == nullptr;
		bool victimInAir = pVictim->GetMoveType() != MOVETYPE_LADDER && pVictim->GetNearestSurfaceBelow(AchievementConsts::KillInAir_MinimumHeight ) == nullptr;

		// [dkorus] in air achievements are only allowable when using a gun weapon (including taser)
		if ( pAttackerWeapon && IsGunWeapon(pAttackerWeapon->GetWeaponType()) && bIsAttackerEligibleForAchievements )
		{
			if ( attackerInAir )
			{
				pAttacker->AwardAchievement( CSKillWhileInAir );
			}
			if ( victimInAir )
			{
				pAttacker->AwardAchievement( CSKillEnemyInAir );
			}
			if ( attackerInAir && victimInAir )
			{
				pAttacker->AwardAchievement( CSKillerAndEnemyInAir );
			}
		}

		// [tj] advance to the next stage of the defuse defense achievement
		if (pAttacker->m_defuseDefenseStep == DD_STARTED_DEFUSE )
		{
			pAttacker->m_defuseDefenseStep = DD_KILLED_TERRORIST;
		}

		if (pVictim->HasC4() && pVictim->GetBombPickuptime() + AchievementConsts::KillBombPickup_MaxTime > gpGlobals->curtime && bIsAttackerEligibleForAchievements )
		{
			pAttacker->AwardAchievement( CSKillBombPickup );
		}

		// for progressive it's always the first round...  for TR/Demolition mode, we need to check it's the first round
		bool isFirstRoundOfArsenalMode = CSGameRules()->IsPlayingGunGameProgressive() || ( CSGameRules()->IsPlayingGunGameTRBomb() && CSGameRules()->m_iTotalRoundsPlayed == 0 );
		if ( isFirstRoundOfArsenalMode && CSGameRules()->m_bNoTerroristsKilled && CSGameRules()->m_bNoCTsKilled && bIsAttackerEligibleForAchievements )
		{
			// first kill of the match!  Check for achievements
			pAttacker->AwardAchievement( CSGunGameFirstKill );
		}

		// victim may have just dropped C4 or still have it...  increment kills either way
		if ( pVictim->HasC4() || pVictim->GetBombDroppedTime() > 0.0f )
		{
			pAttacker->m_bombCarrierkills++;
		}
	}

	//If you kill a friendly player while blind (from an enemy player ), give the guy that blinded you an achievement
	if ( pAttacker != nullptr && pVictim != nullptr && pVictim->IsOtherSameTeam( pAttacker->GetTeamNumber() ) && pAttacker->IsBlind() )
	{
		CCSPlayer* flashbangAttacker = pAttacker->GetLastFlashbangAttacker();
		if (flashbangAttacker &&
			pAttacker->IsOtherEnemy( flashbangAttacker->entindex() ) &&
			!flashbangAttacker->HasControlledBotThisRound() &&
			!flashbangAttacker->HasBeenControlledThisRound() )
		{
			flashbangAttacker->AwardAchievement( CSCauseFriendlyFireWithFlashbang );
		}
	}

	// do a scan to determine count of players still alive
	int livePlayerCount = 0;
	// Zero initialize the arrays.
	int teamCount[TEAM_MAXCOUNT] = {};
	int teamIgnoreCount[TEAM_MAXCOUNT] = {};
	int teamAliveCount[TEAM_MAXCOUNT] = {};

	CCSPlayer *pAlivePlayer = nullptr;
	for ( int i = 1; i <= gpGlobals->maxClients; i++ )
	{
		CCSPlayer* pPlayer = (CCSPlayer* )UTIL_PlayerByIndex( i );
		if (pPlayer )
		{
			int teamNum = pPlayer->GetTeamNumber();
			if ( teamNum >= 0 )
			{
				++teamCount[teamNum];
				if (pPlayer->WasNotKilledNaturally() )
				{
					teamIgnoreCount[teamNum]++;
				}
			}
			if (pPlayer->IsAlive() && pPlayer != pVictim )
			{
				if ( teamNum >= 0 )
				{
					++teamAliveCount[teamNum];
				}
				++livePlayerCount;
				pAlivePlayer = pPlayer;
			}
		}
	}

	// Achievement check for being the last player alive in a match
	if (pAlivePlayer )
	{
		int alivePlayerTeam = pAlivePlayer->GetTeamNumber();
		int alivePlayerOpposingTeam = alivePlayerTeam == TEAM_CT ? TEAM_TERRORIST : TEAM_CT;
		if (livePlayerCount == 1
			&& CSGameRules()->m_iRoundWinStatus == WINNER_NONE
			&& teamCount[alivePlayerTeam] - teamIgnoreCount[alivePlayerTeam] >= AchievementConsts::LastPlayerAlive_MinPlayersOnTeam
			&& teamCount[alivePlayerOpposingTeam] - teamIgnoreCount[alivePlayerOpposingTeam] >= AchievementConsts::DefaultMinOpponentsForAchievement
			&& ( !(pAlivePlayer->m_iDisplayHistoryBits & DHF_FRIEND_KILLED ) )
			&& !pAlivePlayer->HasControlledBotThisRound()
			&& !pAlivePlayer->HasBeenControlledThisRound() )
		{
			pAlivePlayer->AwardAchievement( CSLastPlayerAlive);
		}
	}

	// [tj] Added hook into player killed stat that happens before weapon drop
	CCS_GameStats.Event_PlayerKilled_PreWeaponDrop(pVictim, info );
}

//[tj]  traces up to maxTrace units down and returns any standable object it hits
//      (doesn't check slope for standability )
CBaseEntity* CCSPlayer::GetNearestSurfaceBelow(float maxTrace )
{
	trace_t trace;
	Ray_t ray;

	Vector traceStart = this->GetAbsOrigin();
	Vector traceEnd = traceStart;
	traceEnd.z -= maxTrace;

	Vector minExtent = this->m_Local.m_bDucked  ? VEC_DUCK_HULL_MIN : VEC_HULL_MIN;
	Vector maxExtent = this->m_Local.m_bDucked  ? VEC_DUCK_HULL_MAX : VEC_HULL_MAX;

	ray.Init( traceStart, traceEnd, minExtent, maxExtent );
	UTIL_TraceRay( ray, MASK_PLAYERSOLID, this, COLLISION_GROUP_PLAYER_MOVEMENT, &trace );

	return trace.Ent<CBaseEntity>();
}

// [tj] Added a way to react to the round ending before we reset.
//      It is important to note that this happens before the bomb explodes, so a player may die
//      after this from a bomb explosion or a late kill after a defuse/detonation/rescue.
void CCSPlayer::OnRoundEnd(int winningTeam, int reason )
{
	if ( IsAlive() && !m_bIsControllingBot )
	{
		m_numRoundsSurvived++;
		if ( m_numRoundsSurvived > m_maxNumRoundsSurvived )
		{
			m_maxNumRoundsSurvived = m_numRoundsSurvived;
		}

	}

	if ( CSGameRules()->IsPlayingGunGameProgressive() )
	{
		// Send a game event to clear out the round-start sound events
		IGameEvent *event = gameeventmanager->CreateEvent( "gg_reset_round_start_sounds" );
		if ( event )
		{
			event->SetInt( "userid", GetUserID() );
			gameeventmanager->FireEvent( event );
		}
	}

	if (winningTeam == WINNER_CT || winningTeam == WINNER_TER )
	{
		int losingTeamId = (winningTeam == TEAM_CT ) ? TEAM_TERRORIST : TEAM_CT;

		if ( CSGameRules()->IsPlayingGunGameTRBomb() && !CSGameRules()->IsWarmupPeriod() )
		{
			ConVarRef mp_ggtr_bomb_pts_for_upgrade(	"mp_ggtr_bomb_pts_for_upgrade" );
			if ( m_iNumGunGameTRKillPoints >= mp_ggtr_bomb_pts_for_upgrade.GetInt() || CSGameRules()->GetGunGameTRBonusGrenade( this ) > 0 )
			{
				// Play client sound for impending weapon upgrade...
				SendGunGameWeaponUpgradeAlert();
			}

			if ( m_iNumGunGameTRKillPoints > mp_ggtr_bomb_pts_for_upgrade.GetInt() - 1 )
			{
				// Need to bump the player's TR Bomb Mode weapon to the next level
				m_bShouldProgressGunGameTRBombModeWeapon = true;
			}
		}

		CTeam* losingTeam = GetGlobalTeam(losingTeamId );

		int losingTeamPlayers = 0;

		if (losingTeam )
		{
			losingTeamPlayers = losingTeam->GetNumPlayers();

			int ignoreCount = 0;
			for ( int i = 1; i <= gpGlobals->maxClients; i++ )
			{
				CCSPlayer* pPlayer = (CCSPlayer* )UTIL_PlayerByIndex( i );
				if (pPlayer )
				{
					int teamNum = pPlayer->GetTeamNumber();
					if ( teamNum == losingTeamId )
					{
						if (pPlayer->WasNotKilledNaturally() )
						{
							ignoreCount++;
						}
					}
				}
			}

			losingTeamPlayers -= ignoreCount;
		}

		//Check fast round win achievement
		if (    IsAlive() &&
				gpGlobals->curtime - CSGameRules()->GetRoundStartTime() < AchievementConsts::FastRoundWin_Time &&
				GetTeamNumber() == winningTeam &&
				losingTeamPlayers >= AchievementConsts::DefaultMinOpponentsForAchievement )
		{
			AwardAchievement(CSFastRoundWin );
		}

		//Check goosechase achievement
		if (IsAlive() && reason == Target_Bombed && m_gooseChaseStep == GC_STOPPED_AFTER_GETTING_SHOT && m_pGooseChaseDistractingPlayer )
		{
			m_pGooseChaseDistractingPlayer->AwardAchievement(CSGooseChase );
		}

		//Check Defuse Defense achievement
		if (IsAlive() && reason == Bomb_Defused && m_defuseDefenseStep == DD_KILLED_TERRORIST )
		{
			AwardAchievement(CSDefuseDefense );
		}

		//Check silent win
		if (m_NumEnemiesKilledThisRound > 0 && GetTeamNumber() == winningTeam && !m_bMadeFootstepNoise )
		{
			AwardAchievement(CSSilentWin );
		}

		//Process && Check "win rounds without buying" achievement
		if ( ( GetTeamNumber() == winningTeam ) && !m_bMadePurchseThisRound )
		{
			m_roundsWonWithoutPurchase++;
			if ( ( m_roundsWonWithoutPurchase > AchievementConsts::WinRoundsWithoutBuying_Rounds ) &&
				CSGameRules() && CSGameRules()->IsPlayingClassic() )
			{
				AwardAchievement(CSWinRoundsWithoutBuying );
			}
		}
		else
		{
			m_roundsWonWithoutPurchase = 0;
		}
	}

	// reset cash spent this round
	m_iCashSpentThisRound = 0;

	m_lastRoundResult = reason;
}

void CCSPlayer::SendGunGameWeaponUpgradeAlert( void )
{
	// Send a game event for leveling up
	IGameEvent *event = gameeventmanager->CreateEvent( "gg_player_impending_upgrade" );
	if ( event )
	{
		event->SetInt( "userid", GetUserID() );
		gameeventmanager->FireEvent( event );
	}
}

void CCSPlayer::OnPreResetRound()
{

	if (IsAlive() && m_grenadeDamageTakenThisRound > AchievementConsts::SurviveGrenade_MinDamage )
	{
		AwardAchievement(CSSurviveGrenade );
	}

	//Check achievement for surviving attacks from multiple players.
	if (IsAlive() )
	{
		int numberOfEnemyDamagers = GetNumEnemyDamagers();

		if (numberOfEnemyDamagers >= AchievementConsts::SurviveManyAttacks_NumberDamagingPlayers )
		{
			AwardAchievement(CSSurviveManyAttacks );
		}
	}

	if ( IsAlive() && CSGameRules() && CSGameRules()->ShouldRecordMatchStats() )
	{
		int round = CSGameRules()->GetRoundsPlayed() - 1; // last round because roundsplayed has already incremented.

		if ( round >= 0 )
		{
			m_iMatchStats_LiveTime.GetForModify( round ) += CSGameRules()->GetRoundElapsedTime();

			// Keep track in QMM data
			if ( m_uiAccountId && CSGameRules() )
			{
				if ( CCSGameRules::CQMMPlayerData_t *pQMM = CSGameRules()->QueuedMatchmakingPlayersDataFind( m_uiAccountId ) )
				{
					pQMM->m_iMatchStats_LiveTime[ round ] = m_iMatchStats_LiveTime.Get( round );
				}
			}
		}
	}

	m_bJustBecameSpectator = false;

	m_isCurrentGunGameLeader = false;
	m_isCurrentGunGameTeamLeader = false;

	if ( m_switchTeamsOnNextRoundReset )
	{
		m_switchTeamsOnNextRoundReset = false;
		bool bSwitched = false;
		int teamNum = GetTeamNumber();
		if ( teamNum == TEAM_TERRORIST )
		{

			SwitchTeam( TEAM_CT );
			bSwitched = true;
		}
		else if ( teamNum == TEAM_CT )
		{
			SwitchTeam( TEAM_TERRORIST );
			bSwitched = true;
		}
		else if ( teamNum == TEAM_SPECTATOR )
		{
			if ( GetCoachingTeam() == TEAM_CT )
			{
				m_iCoachingTeam = TEAM_TERRORIST;
			}
			else if ( GetCoachingTeam() == TEAM_TERRORIST )
			{
				m_iCoachingTeam = TEAM_CT;
			}

			return;	// We're done with spectators.
		}

		// do this for all modes, when you switch sides, you want the second half to start for the opposite team as if it were the first half
// 		if ( CSGameRules()->IsPlayingClassic() )
// 		{
			// Remove all weapons
			RemoveAllItems( true );

			// Reset money
			ResetAccount();
			InitializeAccount( CSGameRules()->GetStartMoney() );

			// For queued matchmaking mode reset money for start
			for ( auto &[uiAccountID, pQMM] : CSGameRules()->m_mapQueuedMatchmakingPlayersData )
			{
				pQMM->m_cash = CSGameRules()->GetStartMoney();
			}

			// Make sure player doesn't receive any winnings from the prior round
			MarkAsNotReceivingMoneyNextRound();
/*		}*/

		if ( bSwitched )
		{
			// Send a game event for halftime team swap
			IGameEvent *event = gameeventmanager->CreateEvent( "gg_halftime" );
			if ( event )
			{
				event->SetInt( "userid", GetUserID() );
				gameeventmanager->FireEvent( event );
			}

		}
	}
}
void CCSPlayer::OnCanceledDefuse()
{
	if (m_gooseChaseStep == GC_SHOT_DURING_DEFUSE )
	{
		m_gooseChaseStep = GC_STOPPED_AFTER_GETTING_SHOT;
	}
}

void CCSPlayer::OnStartedDefuse()
{
	m_bAttemptedDefusal = true;

	if (m_defuseDefenseStep == DD_NONE )
	{
		m_defuseDefenseStep = DD_STARTED_DEFUSE;
	}

	if ( !IsBot() && m_flDefusingTalkTimer < gpGlobals->curtime )
	{
		Radio( "DefusingBomb", "#Cstrike_TitlesTXT_Defusing_Bomb" );
		m_flDefusingTalkTimer = gpGlobals->curtime + 6.0f;
	}
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void CCSPlayer::AttemptToExitFreezeCam_Impl( void )
{
	float fEndFreezeTravel = m_flDeathTime + spec_freeze_deathanim_time.GetFloat() + spec_freeze_traveltime.GetFloat();
	if ( gpGlobals->curtime < fEndFreezeTravel )
		return;

	m_bAbortFreezeCam = true;
}

//-----------------------------------------------------------------------------
// Purpose: Sets whether this player is dominating the specified other player
//-----------------------------------------------------------------------------
void CCSPlayer::SetPlayerDominated( CCSPlayer *pPlayer, bool bDominated )
{
	int iPlayerIndex = pPlayer->entindex();
	m_bPlayerDominated.Set( iPlayerIndex, bDominated );
	pPlayer->SetPlayerDominatingMe( this, bDominated );
}

//-----------------------------------------------------------------------------
// Purpose: Sets whether this player is being dominated by the other player
//-----------------------------------------------------------------------------
void CCSPlayer::SetPlayerDominatingMe( CCSPlayer *pPlayer, bool bDominated )
{
	int iPlayerIndex = pPlayer->entindex();
	m_bPlayerDominatingMe.Set( iPlayerIndex, bDominated );
}

//-----------------------------------------------------------------------------
// Purpose: Returns whether this player is dominating the specified other player
//-----------------------------------------------------------------------------
bool CCSPlayer::IsPlayerDominated( int iPlayerIndex )
{
	if ( CSGameRules()->IsPlayingGunGame() )
		return m_bPlayerDominated.Get( iPlayerIndex );

	return false;
}

bool CCSPlayer::IsPlayerDominatingMe( int iPlayerIndex )
{
	if ( CSGameRules()->IsPlayingGunGame() )
		return m_bPlayerDominatingMe.Get( iPlayerIndex );

	return false;
}

uint32 Helper_AddMusicKitMVPsPendingSend( CEconItemView *pEconItemView, CCSGameRules::CQMMPlayerData_t *pQMM, int nIncBy )
{
	if ( !pEconItemView || !pQMM )
		return 0;

	static CSchemaAttributeDefHandle pAttr_KillEater( "kill eater" );
	uint32 unCurrent = 0;
	if ( !pEconItemView->FindAttribute( pAttr_KillEater, &unCurrent ) )
		return 0;

	// a new entry starts at zero
	attrib_value_t &unPending = pQMM->m_mapMusicKitUpdates[ pEconItemView->GetItemID() ];
	unPending += nIncBy;

	return unCurrent + unPending;
}

extern ConVar sv_matchend_drops_enabled;

void CCSPlayer::IncrementNumMVPs( CSMvpReason_t mvpReason )
{
	// [Forrest] Allow MVP to be turned off for a server
	if ( sv_nomvp.GetBool() )
	{
		Msg( "Round MVP disabled: sv_nomvp is set.\n" );
		return;
	}

	m_iMVPs++;

	// Keep track in QMM data
	CCSGameRules::CQMMPlayerData_t *pQMM = nullptr;
	if ( m_uiAccountId && CSGameRules() )
	{
		pQMM = CSGameRules()->QueuedMatchmakingPlayersDataFind( m_uiAccountId );
		if ( pQMM )
			pQMM->m_numMVPs = m_iMVPs;
	}

	// Set the global MVP in CSGameRules
	if ( CSGameRules() )
	{
		CCSPlayer *pOtherMvpCheck = CSGameRules()->m_pMVP.Get();
		if ( pOtherMvpCheck && ( pOtherMvpCheck != this ) )
			Warning( "CCSPlayer: MVP override ( %s -> %s )\n", pOtherMvpCheck->GetPlayerName(), this->GetPlayerName() );
		CSGameRules()->m_pMVP = this;
	}

	CCS_GameStats.Event_MVPEarned( this );
	IGameEvent *mvpEvent = gameeventmanager->CreateEvent( "round_mvp" );

	CPlayerId OwnerPlayerID;
	uint32 unMusicKitMVPs = 0; // this will remain zero if we fail to send the stat increment to GC

	if ( mvpEvent )
	{
		mvpEvent->SetInt( "userid", GetUserID() );
		mvpEvent->SetInt( "reason", mvpReason );
		if ( unMusicKitMVPs > 0  )
			mvpEvent->SetInt( "musickitmvps", (int)unMusicKitMVPs );
		gameeventmanager->FireEvent( mvpEvent );
	}
}

//-----------------------------------------------------------------------------
// Purpose: Sets the number of rounds this player has caused to be won for their team
//-----------------------------------------------------------------------------
void CCSPlayer::SetNumMVPs( int iNumMVP )
{
	m_iMVPs = iNumMVP;

	// Keep track in QMM data
	if ( m_uiAccountId && CSGameRules() )
	{
		if ( CCSGameRules::CQMMPlayerData_t *pQMM = CSGameRules()->QueuedMatchmakingPlayersDataFind( m_uiAccountId ) )
		{
			pQMM->m_numMVPs = m_iMVPs;
		}
	}
}
//-----------------------------------------------------------------------------
// Purpose: Returns the number of rounds this player has caused to be won for their team
//-----------------------------------------------------------------------------
int CCSPlayer::GetNumMVPs()
{
	return m_iMVPs;
}

//-----------------------------------------------------------------------------
// Purpose: Removes all nemesis relationships between this player and others
//-----------------------------------------------------------------------------
void CCSPlayer::RemoveNemesisRelationships()
{
	for ( int i = 1 ; i <= gpGlobals->maxClients ; i++ )
	{
		CCSPlayer *pTemp = ToCSPlayer( UTIL_PlayerByIndex( i ) );
		if ( pTemp && pTemp != this )
		{
			// set this player to be not dominating anyone else
			SetPlayerDominated( pTemp, false );

			// set no one else to be dominating this player
			pTemp->SetPlayerDominated( this, false );
		}
	}
}

void CCSPlayer::CheckMaxGrenadeKills(int grenadeKills )
{
	if (grenadeKills > m_maxGrenadeKills )
	{
		m_maxGrenadeKills = grenadeKills;
	}
}

void CCSPlayer::CommitSuicide_Impl( bool bExplode /*= false*/, bool bForce /*= false*/ )
{
	m_wasNotKilledNaturally = true;
	BaseClass::CommitSuicide_Impl(bExplode, bForce );
}

void CCSPlayer::CommitSuicide_Impl( const Vector &vecForce, bool bExplode /*= false*/, bool bForce /*= false*/ )
{
	m_wasNotKilledNaturally = true;
	BaseClass::CommitSuicide_Impl(vecForce, bExplode, bForce );
}

void CCSPlayer::DecrementProgressiveWeaponFromSuicide( void )
{
	if ( CSGameRules()->IsPlayingGunGameProgressive() )
	{
		if ( ( m_LastDamageType & DMG_FALL ) || m_wasNotKilledNaturally ) // Did we die from falling or changing teams?
		{
			// Reset kill count with respect to new weapon
			m_iNumGunGameKillsWithCurrentWeapon = 0;

			// Suicided, so drop one weapon class
			SubtractProgressiveWeaponIndex();

			CRecipientFilter filter;
			filter.AddRecipient( this );
			filter.MakeReliable();
			UTIL_ClientPrintFilter( filter, HUD_PRINTTALK, "#Cstrike_TitlesTXT_Hint_lost_a_level_generic" );
		}
	}
}

int CCSPlayer::GetNumEnemyDamagers()
{
	int numberOfEnemyDamagers = 0;
	for ( const auto &pDamageRecord : m_DamageList )
	{
		if ( pDamageRecord->IsDamageRecordValidPlayerToPlayer() &&
			 pDamageRecord->GetPlayerRecipientPtr() == this &&
			 IsOtherEnemy( pDamageRecord->GetPlayerDamagerPtr() ) )
		{
			numberOfEnemyDamagers++;
		}
	}
	return numberOfEnemyDamagers;
}

int CCSPlayer::GetNumEnemiesDamaged()
{
	int numberOfEnemiesDamaged = 0;
	for ( const auto &pDamageRecord : m_DamageList )
	{
		if ( pDamageRecord->IsDamageRecordValidPlayerToPlayer() &&
			pDamageRecord->GetPlayerDamagerPtr() == this &&
			IsOtherEnemy( pDamageRecord->GetPlayerRecipientPtr() ) )
		{
			numberOfEnemiesDamaged++;
		}
	}
	return numberOfEnemiesDamaged;
}

int CCSPlayer::GetTotalActualHealthRemovedFromEnemies()
{
	int totalDamage = 0;
	for ( const auto &pDamageRecord : m_DamageList )
	{
		if ( pDamageRecord->IsDamageRecordValidPlayerToPlayer() &&
			pDamageRecord->GetPlayerDamagerPtr() == this &&
			IsOtherEnemy( pDamageRecord->GetPlayerRecipientPtr() ) )
		{
			totalDamage += pDamageRecord->GetActualHealthRemoved();
		}
	}
	return totalDamage;
}

bool CCSPlayer::ShouldCollide_Impl( int collisionGroup, int contentsMask ) const
{
	if ( collisionGroup == COLLISION_GROUP_PLAYER_MOVEMENT )
	{
		unsigned int myTeamMask = ( PhysicsSolidMaskForEntity() & ( CONTENTS_TEAM1 | CONTENTS_TEAM2 ) );
		unsigned int otherTeamMask = ( contentsMask & ( CONTENTS_TEAM1 | CONTENTS_TEAM2 ) );

		// See if we have a team and we're on the same team.
		// If we are on the same team, then don't collide.
		if ( myTeamMask != 0x0 && myTeamMask == otherTeamMask  )
		{
			return false;
		}
	}

	return BaseClass::ShouldCollide_Impl( collisionGroup, contentsMask );
}

void CCSPlayer::GiveHealthAndArmorForGuardianMode( bool bAdditive )
{
	if ( !CSGameRules() )
		return;

	// we only do it every other, starting round 4
	int nRoundsPlayed = CSGameRules()->GetTotalRoundsPlayed();
	nRoundsPlayed = nRoundsPlayed - ( nRoundsPlayed % 2 );

	if ( CSGameRules()->IsPlayingCoopMission() )
	{
		m_iHealth = 100;
		m_bHasHelmet = true;
		SetArmorValue( 100 );
		m_bHasHeavyArmor = true;
		return;
	}
	else
	{
		int nStartHealth = bAdditive ? m_iHealth : 0;
		int nHealthToGive = 50;
		if ( nRoundsPlayed > 3 )
		{
			nHealthToGive = std::min( GetMaxHealth(), 50 + ( ( nRoundsPlayed - 3 ) * 15 ) );
		}

		m_iHealth = std::min( nStartHealth + nHealthToGive, GetMaxHealth() );
	}

	// armor?
	int nStartArmor = bAdditive ? ArmorValue() : 0;
	int nArmorToGive = 50;
	if ( CSGameRules()->IsPlayingCoopGuardian() )
	{
		if ( nRoundsPlayed > 3 )
		{
			nArmorToGive = std::min( 100, 20 + ( ( nRoundsPlayed - 3 ) * 20 ) );
		}
	}

	int nArmor = std::min( nStartArmor + nArmorToGive, 100 );
	SetArmorValue( nArmor );
}

void CCSPlayer::SetHealth_Impl( int amt )
{
	m_iHealth = amt;
}

//--------------------------------------------------------------------------------------------------------
/**
* player used healthshot, make them heal
*/
void CCSPlayer::OnHealthshotUsed( void )
{
	EmitSound( "Healthshot.Success" );
}

//--------------------------------------------------------------------------------------------------------
bool CCSPlayer::UpdateTeamLeaderPlaySound( int nTeam )
{
	if ( CSGameRules()->IsPlayingGunGameProgressive() == false )
		return false;

	bool bPlayedSound = false;

	//GetGGLeader( int nTeam )
	int nOtherTeam = (nTeam == TEAM_CT) ? TEAM_TERRORIST : TEAM_CT;
	int nLeaderUserID = -1;
	for ( int i = 1; i <= MAX_PLAYERS; i++ )
	{
		CCSPlayer *pPlayer = ToCSPlayer( UTIL_PlayerByIndex( i ) );
		if ( !pPlayer || pPlayer->GetTeamNumber() != nTeam )
			continue;

		if ( pPlayer->entindex() == GetGlobalTeam( pPlayer->GetTeamNumber() )->GetGGLeader( pPlayer->GetTeamNumber() ) )
		{
			//if we made it this far, we are the current leader
			IGameEvent *event = gameeventmanager->CreateEvent( "gg_team_leader" );
			if ( event )
			{
				event->SetInt( "playerid", pPlayer->GetUserID() );
				gameeventmanager->FireEvent( event );
			}

			nLeaderUserID = pPlayer->GetUserID();

			break;
		}
	}

	for ( int i = 1; i <= MAX_PLAYERS; i++ )
	{
		CCSPlayer *pPlayer = ToCSPlayer( UTIL_PlayerByIndex( i ) );
		if ( !pPlayer || pPlayer->GetTeamNumber() != nTeam )
			continue;

		if ( nLeaderUserID == pPlayer->GetUserID() )
		{
			bool bIsMatchLeader = false;
			CCSPlayer *pOtherLeader = ToCSPlayer( UTIL_PlayerByIndex( GetGlobalTeam( nOtherTeam )->GetGGLeader( nOtherTeam ) ) );
			int nOtherIndex = pOtherLeader ? pOtherLeader->m_iGunGameProgressiveWeaponIndex : -1;
			// if our GG index is higher than the other team's leader, we are the match leader
			if ( pPlayer->m_iGunGameProgressiveWeaponIndex > nOtherIndex )
			{
				// check if we aren't already the match leader and if this is ane
				if ( pPlayer->m_isCurrentGunGameLeader == false )
				{
					ClientPrint( pPlayer, HUD_PRINTCENTER, "#SFUI_Notice_Gun_Game_Leader" );
					CSingleUserRecipientFilter filter( pPlayer );
					EmitSound( filter, pPlayer->entindex(), "UI.ArmsRace.BecomeMatchLeader" );
					bPlayedSound = true;
				}

				// they are the leader
				pPlayer->m_isCurrentGunGameLeader = true;

				// now kick everyone else off
				int nLeaderIndex = pPlayer->entindex();
				for ( int j = 1; j <= MAX_PLAYERS; j++ )
				{
					CCSPlayer *pNonLeader = ToCSPlayer( UTIL_PlayerByIndex( j ) );
					if ( !pNonLeader )
						continue;

					if ( pNonLeader->entindex() != nLeaderIndex )
						pNonLeader->m_isCurrentGunGameLeader = false;
				}
			}

			// if we aren't the match leader and we just became the team lader, send them a message, hurrah!
			if ( !bIsMatchLeader && pPlayer->m_isCurrentGunGameTeamLeader == false )
			{
				ClientPrint( pPlayer, HUD_PRINTCENTER, "#SFUI_Notice_Gun_Game_Team_Leader" );
				CSingleUserRecipientFilter filter( pPlayer );
				EmitSound( filter, pPlayer->entindex(), "UI.ArmsRace.BecomeTeamLeader" );
				bPlayedSound = true;
			}

			pPlayer->m_isCurrentGunGameTeamLeader = true;
		}
		else
		{
			if ( pPlayer->m_isCurrentGunGameTeamLeader == true && nLeaderUserID != pPlayer->GetUserID() )
			{
				if ( CCSPlayer *pNewLeader = ( ( nLeaderUserID != -1 )
					? ToCSPlayer( UTIL_PlayerByUserId( nLeaderUserID ) )
					: nullptr ) )
				{	// If we cannot resolve the name of the new leader then print no message, but still play the sound
					ClientPrint( pPlayer, HUD_PRINTCENTER, "#SFUI_Notice_Stolen_Leader", CFmtStr( "#ENTNAME[%d]%s", pNewLeader->entindex(), pNewLeader->GetPlayerName() ) );
				}

				CSingleUserRecipientFilter filter( pPlayer );
				EmitSound( filter, pPlayer->entindex(), "UI.ArmsRace.Demoted" );
				bPlayedSound = true;
			}

			pPlayer->m_isCurrentGunGameTeamLeader = false;
		}
	}

	return bPlayedSound;
}

void CCSPlayer::UpdateLeader( void )
{
	// this code isn't used anymore
/*
	for ( int i = 1; i <= MAX_PLAYERS; i++ )
	{
		CCSPlayer *pPlayer = ToCSPlayer( UTIL_PlayerByIndex( i ) );

		if ( pPlayer && pPlayer != this && GetPlayerGunGameWeaponIndex() <= pPlayer->GetPlayerGunGameWeaponIndex() )
		{
			return;
		}
	}

	//if we made it this far, we are the current leader
	IGameEvent *event = gameeventmanager->CreateEvent( "gg_leader" );
	if ( event )
	{
		event->SetInt( "playerid", GetUserID() );
		gameeventmanager->FireEvent( event );
	}
	*/
}

void CCSPlayer::ResetTRBombModeData( void )
{
	m_iGunGameProgressiveWeaponIndex = 0;
	m_iNumGunGameKillsWithCurrentWeapon = 0;
	m_iNumGunGameTRKillPoints = 0;
	m_iNumGunGameTRBombTotalPoints = 0;
	m_bShouldProgressGunGameTRBombModeWeapon = false;
	m_bMadeFinalGunGameProgressiveKill = false;
}

void CCSPlayer::SavePreControlData()
{
	m_PreControlData.m_iClass	= GetClass();
	m_PreControlData.m_iAccount	= m_iAccount;
	m_PreControlData.m_iAccountMoneyEarnedForNextRound = m_iAccountMoneyEarnedForNextRound;
	m_PreControlData.m_iFrags	= FragCount();
	m_PreControlData.m_iAssists	= AssistsCount();
	m_PreControlData.m_iDeaths	= DeathCount();

	if ( dev_reportmoneychanges.GetBool() )
		Msg( "**** %s is Caching Pre-Bot Control Data (total: %d)	\n", GetPlayerName(), m_PreControlData.m_iAccount );
}

bool CCSPlayer::CanControlBot( CCSBot *pBot, bool bSkipTeamCheck )
{
	if ( !cv_bot_controllable.GetBool() )
		return false;

	if ( !pBot )
		return false;

	if ( !pBot->IsAlive() )
		return false;

	if ( !bSkipTeamCheck && IsOtherEnemy( pBot->entindex() ) )
		return false;

	if ( !bSkipTeamCheck && !IsValidObserverTarget(pBot ) )
		return false;

	if ( pBot->HasControlledByPlayer() )
		return false;

	if ( pBot->IsDefusingBomb() )
		return false;

	// Can't control a bot that is setting a bomb
	const CC4 *pC4 = entity_cast<CC4>( pBot->GetActiveWeapon() );
	if ( pC4 && pC4->m_bStartedArming )
		return false;

	if ( CSGameRules()->IsRoundOver() )
		return false;

	if ( CSGameRules()->IsFreezePeriod() )
		return false;

	if ( CSGameRules()->IsWarmupPeriod() )
		return false;

	if ( !bSkipTeamCheck && IsAlive() )
		return false;

	return true;
}

bool CCSPlayer::TakeControlOfBot( CCSBot *pBot, bool bSkipTeamCheck )
{
	if ( !CanControlBot(pBot, bSkipTeamCheck ) )
		return false;

	// First Save off our pre-control settings
	SavePreControlData();

	// don't save for bot, the account of the player who is taking over will transfer back
	//pBot->SavePreControlData();

	// Save off stuff we want from the bot
	// Position / Orientation
	// Appearance
	// Health, Armor, Stamina
	const Vector vecBotPosition = pBot->GetAbsOrigin();
	QAngle vecBotAngles = pBot->GetAbsAngles();
	const int nBotClass = pBot->GetClass();
	const int nBotHealth = pBot->GetHealth();
	const float flBotStamina = pBot->m_flStamina;
	const float flBotVelocityModifier = pBot->m_flVelocityModifier;
	const bool bBotDucked = pBot->m_Local.m_bDucked;
	const bool bBotDucking = pBot->m_Local.m_bDucking;
	const bool bBotFL_DUCKING = (pBot->GetFlags() & FL_DUCKING ) != 0;
	const bool bBotFL_ANIMDUCKING = ( pBot->GetFlags() & FL_ANIMDUCKING ) != 0;
	const float flBotDuckAmount = pBot->m_flDuckAmount;
	const MoveType_t eBotMoveType = pBot->GetMoveType();

	CWeaponCSBase * pBotWeapon = pBot->GetActiveCSWeapon();
	CBaseViewModel * pBotVM = pBot->GetViewModel();

	const float flBotNextAttack = pBot->GetNextAttack();
	const float flBotWeaponNextPrimaryAttack = pBotWeapon ? pBotWeapon->m_flNextPrimaryAttack : gpGlobals->curtime;
	const float flBotWeaponNextSecondaryAttack = pBotWeapon ? pBotWeapon->m_flNextSecondaryAttack : gpGlobals->curtime;
	const float flBotWeaponTimeWeaponIdle = pBotWeapon ?  pBotWeapon->m_flTimeWeaponIdle : gpGlobals->curtime;
	const bool bBotWeaponInReload = pBotWeapon ? pBotWeapon->m_bInReload : false;
	//char szBotAnimExtension[32]; pBot->m_szAnimExtension;
	//pBotWeapon->m_IdealActivity;
	//pBotWeapon->m_nIdealSequence;
	const Activity eBotWeaponActivity = pBotWeapon ? pBotWeapon->GetActivity() : ACT_IDLE;
	//pBotWeapon->m_nSequence;
	const float flBotWeaponCycle = pBotWeapon ? pBotWeapon->GetCycle() : 0.0f;

	const float flBotVMCycle = pBotVM ? pBotVM->GetCycle() : 0.0f;
	char szBotWeaponClassname[64];
	szBotWeaponClassname[0] = 0;
	if ( pBotWeapon )
	{
		V_strncpy( szBotWeaponClassname, pBotWeapon->GetClassname(), sizeof(szBotWeaponClassname ) );
	}
	//const Activity eBotActivity = GetActivity();
	//pBotWeapon->m_flAccuracy;
	//pBot->m_iShotsFired;
	//pBotWeapon->m_bDelayFire;

	if ( bSkipTeamCheck && pBot->GetTeamNumber() != GetTeamNumber() )
	{
		// player needs to switch teams before controlling this bot
		SwitchTeam( pBot->GetTeamNumber() );
	}

	if ( bSkipTeamCheck && HasControlledBot() )
	{
		CCSBot *pOldBot = ToCSBot( GetControlledBot() );
		pBot->SwitchTeam( GetTeamNumber() );
		ReleaseControlOfBot();
		pOldBot->Spawn();
		pOldBot->Teleport( &GetAbsOrigin(), &GetAbsAngles(), &vec3_origin );
		pOldBot->State_Transition( STATE_ACTIVE );

	}

	// Next set the control EHANDLEs
	SetControlledBot( pBot );
	pBot->SetControlledByPlayer( this );
	m_bIsControllingBot = true;
	m_iControlledBotEntIndex = pBot->entindex();

	// [wills] Trying to squash T-pose orphaned wearables. Note: it isn't great to remove wearables all over the place,
	// since it may trigger an unnecessary texture re-composite, which is potentially costly.
	// RemoveAllWearables();

	// If we have a ragdoll, cut it loose now
	if ( CCSRagdoll *pRagdoll = entity_cast<CCSRagdoll>( m_hRagdoll.Get() ) )
	{
		pRagdoll->m_hPlayer = nullptr;
		m_hRagdoll = nullptr;
	}

	// Now copy over various things from the bot
	m_iClass = nBotClass;

	// Make the bot dormant, so he no longer thinks, transmits, or simulates
	pBot->MakeDormant();
	pBot->State_Transition( STATE_DORMANT );
	pBot->m_iHealth = 0;
	pBot->m_lifeState = LIFE_DEAD;
	pBot->RemoveAllWearables();
	pBot->m_flVelocityModifier = 0.0f;

	m_flVelocityModifier = flBotVelocityModifier;		// GET FROM BOT?!?!?

	// Finally, run some normal spawn logic
	// Here, I'm trying to copy what happens when we call CCSPlayer::Spawn, in some places
	// using values from the bot rather than init values

	StopObserverMode();
	State_Transition( STATE_ACTIVE );

	bool hasChangedTeamTemp = m_bTeamChanged;
	int numBotsControlled = m_botsControlled;

	// HACK: Bots sometimes have some roll applied when the player takes them over due to acceleration lean
	// which gets stuck on when the player takes them over. Easiest just to clear the roll on the bot when taking over
	vecBotAngles.z = 0;

	SetCSSpawnLocation( vecBotPosition, vecBotAngles );
	Spawn();
	m_bHasControlledBotThisRound = true;
	pBot->m_bHasBeenControlledByPlayerThisRound = true;

	m_fImmuneToGunGameDamageTime = 0;
	m_bGunGameImmunity = false;

	m_bTeamChanged = hasChangedTeamTemp; // dkorus: we want m_bTeamChanged to persist past the Spawn() call.  This is how we acomplish this
	m_botsControlled = numBotsControlled;

	m_flStamina = flBotStamina;		// FROM BOT
	State_Transition( m_iPlayerState );
	pBot->TransferInventory( this );

	m_iHealth = nBotHealth;
	m_lifeState = LIFE_ALIVE;

	m_nNumFastDucks = 0;

	m_bDuckOverride = false;

	// afk check disabled for players whose first action is taking over a bot
	m_bHasMovedSinceSpawn = true;

	SetMoveType( eBotMoveType );
	m_Local.m_bDucked = bBotDucked;
	m_Local.m_bDucking = bBotDucking;
	if ( bBotFL_DUCKING )
		AddFlag( FL_DUCKING );
	else
		RemoveFlag( FL_DUCKING );
	if ( bBotFL_ANIMDUCKING )
		AddFlag( FL_ANIMDUCKING );
	else
		RemoveFlag( FL_ANIMDUCKING );
	m_flDuckAmount = flBotDuckAmount;

	pBot->DispatchUpdateTransmitState();
	DispatchUpdateTransmitState();

	CBaseCombatWeapon* pWeapon = pBotWeapon ? CSWeapon_OwnsThisType( pBotWeapon->GetEconItemView() ) : nullptr;

	if ( pWeapon )
	{
		Weapon_Switch( pWeapon );

		pWeapon->SendWeaponAnim( eBotWeaponActivity );
		pWeapon->SetCycle( flBotWeaponCycle );
		pWeapon->m_flTimeWeaponIdle = flBotWeaponTimeWeaponIdle;
		pWeapon->m_flNextPrimaryAttack = flBotWeaponNextPrimaryAttack;
		pWeapon->m_flNextSecondaryAttack = flBotWeaponNextSecondaryAttack;
		pWeapon->m_bInReload = bBotWeaponInReload;

		if ( CBaseViewModel * pVM = GetViewModel() )
		{
			pVM->SetCycle( flBotVMCycle );
		}

		SetNextAttack( flBotNextAttack );
	}

	if ( pBot->IsRescuing() )
	{
		// Tell the hostages controlled by the bot that they should now follow this player
		for ( int iHostage=0; iHostage < std::ssize( g_Hostages ); iHostage++ )
		{
			CHostage *pHostage = g_Hostages[iHostage];

			if ( pHostage && pHostage->GetLeader() == pBot )
			{
				pHostage->Follow( this );
			}
		}

		if (!mp_hostages_moveable.GetBool() && pBot->m_hCarriedHostageProp != nullptr )
		{
			// transfer any carried hostages and refresh the viewmodel
			CHostageCarriableProp *pHostageProp = static_cast< CHostageCarriableProp* >( pBot->m_hCarriedHostageProp.Get() );
			if ( pHostageProp )
			{
				pBot->m_hCarriedHostageProp = nullptr;
				pHostageProp->SetAbsOrigin( GetAbsOrigin() );
				pHostageProp->SetParent( this );
				pHostageProp->SetOwnerEntity( this );
				pHostageProp->FollowEntity( this );
				m_hCarriedHostageProp = pHostageProp;
			}

			CBaseViewModel *vm = pBot->GetViewModel( 1 );
			UTIL_Remove( vm );
			pBot->m_hViewModel.Set( 1, INVALID_EHANDLE );
		}
	}

	RefreshCarriedHostage( true );

	m_botsControlled++;

	IGameEvent * event = gameeventmanager->CreateEvent( "bot_takeover" );
	if ( event )
	{
		event->SetInt( "userid", GetUserID() );
		event->SetInt( "botid", pBot->GetUserID() );
		event->SetInt( "index", GetClientIndex() );

		gameeventmanager->FireEvent( event );
	}

	return true;
}

void CCSPlayer::ReleaseControlOfBot()
{
	if( m_bIsControllingBot == false )
		return;

	CCSBot *pBot = ToCSBot( m_hControlledBot.Get() );

	if ( pBot )
	{
		pBot->SetControlledByPlayer( nullptr );

		TransferInventory( pBot );
		Msg( "    %s RELEASED CONTROL of %s\n", GetPlayerName(), pBot->GetPlayerName() );

		pBot->RemoveEFlags( EFL_DORMANT );
	}
	else
	{
		// dkorus: make sure we clear out any items the player has and reset states.  This makes sure he doesn't keep the bot's items into the next round
		SetArmorValue( 0 );
		m_bHasHelmet = false;
		m_bHasHeavyArmor = false;
		m_bHasNightVision = false;
		m_bNightVisionOn = false;

		RemoveAllItems( true );
	}
	m_iClass = m_PreControlData.m_iClass;
	m_iAccount = m_PreControlData.m_iAccount;
	m_iAccountMoneyEarnedForNextRound = m_PreControlData.m_iAccountMoneyEarnedForNextRound;

	if ( dev_reportmoneychanges.GetBool() )
		Msg( "**** %s			(total: %d)	Restoring m_PreControlData from %s\n", GetPlayerName(), m_PreControlData.m_iAccount, pBot->GetPlayerName() );

	SetControlledBot( nullptr );
	//UpdateAppearanceIndex();
	m_bIsControllingBot = false;
	m_iControlledBotEntIndex = -1;

	DispatchUpdateTransmitState();
}

/*
CBaseEntity * CCSPlayer::FindNearestThrownGrenade(bool bReverse)
{
	// early out if the option is disabled by the server
	if ( !cv_bot_controllable.GetBool() )
		return NULL;

	float32 flNearestDistSqr = 0.0f;
	CCSBot *pNearestBot = NULL;

	for ( int idx = 1; idx <= gpGlobals->maxClients; ++idx )
	{
		CCSBot *pBot = ToCSBot( UTIL_PlayerByIndex( idx ) );

		if ( !pBot )
			continue;

		if ( !CanControlBot( pBot ) )
			continue;

		if ( bMustBeValidObserverTarget && !IsValidObserverTarget( pBot ) )
			continue;

		const float flDistSqr = GetAbsOrigin().DistToSqr( pBot->GetAbsOrigin() );

		if ( pNearestBot == NULL || flDistSqr < flNearestDistSqr )
		{
			flNearestDistSqr = flDistSqr;
			pNearestBot = pBot;
		}
	}

	return pNearestBot;
}
*/

CCSBot* CCSPlayer::FindNearestControllableBot( bool bMustBeValidObserverTarget )
{
	// early out if the option is disabled by the server
	if ( !cv_bot_controllable.GetBool() )
		return nullptr;

	float32 flNearestDistSqr = 0.0f;
	CCSBot *pNearestBot = nullptr;

	for ( int idx = 1; idx <= gpGlobals->maxClients; ++idx )
	{
		CCSBot *pBot = ToCSBot( UTIL_PlayerByIndex( idx ) );

		if ( !pBot )
			continue;

		if ( !CanControlBot(pBot ) )
			continue;

		if ( bMustBeValidObserverTarget && !IsValidObserverTarget(pBot ) )
			continue;

		const float flDistSqr = GetAbsOrigin().DistToSqr( pBot->GetAbsOrigin() );

		if ( pNearestBot == nullptr || flDistSqr < flNearestDistSqr )
		{
			flNearestDistSqr = flDistSqr;
			pNearestBot = pBot;
		}
	}

	return pNearestBot;
}

void CCSPlayer::UpdateInventory( bool bInit )
{
}

void CCSPlayer::UpdateOnRemove_Impl( void )
{
	BaseClass::UpdateOnRemove_Impl();

}

void CCSPlayer::IncrementFragCount_Impl( int nCount, int nHeadshots )
{
	// calculate frag count properly for a bot-controlled player
	if( IsControllingBot() )
	{
		CCSPlayer* controlledPlayerScorer = GetControlledBot();
		if( controlledPlayerScorer )
		{
			controlledPlayerScorer->IncrementFragCount( nCount, nHeadshots );
		}

		// Keep track in QMM data for aggregate kills even when using a bot
		if ( m_uiAccountId && CSGameRules() && !CSGameRules()->IsWarmupPeriod() )
		{
			++ m_iEnemyKillsAgg;
			if ( CCSGameRules::CQMMPlayerData_t *pQMM = CSGameRules()->QueuedMatchmakingPlayersDataFind( m_uiAccountId ) )
			{
				CCSGameRules::CQMMPlayerData_t &qmmPlayerData = *pQMM;
				qmmPlayerData.m_numEnemyKillsAgg = m_iEnemyKillsAgg;
			}
		}
		return;
	}

	m_iFrags += nCount;
	pl.frags = m_iFrags;

	if ( nCount == -1 )
	{
		++m_iNumRoundTKs;
	}
	else if ( ( nCount == 1 ) && ( nHeadshots != -1 ) )
	{
		++m_iNumRoundKills;
		if ( nHeadshots == 1 )
		{
			++m_iNumRoundKillsHeadshots;
		}

		if ( CSGameRules() && !CSGameRules()->IsWarmupPeriod() )
		{
			++ m_iEnemyKills;
			++ m_iEnemyKillsAgg;
			if ( nHeadshots == 1 )
			{
				++ m_iEnemyKillHeadshots;
			}

			if ( m_iNumRoundKills == 3 ) // We are now 3K!
			{
				++ m_iEnemy3Ks;
			}
			else if ( m_iNumRoundKills == 4 ) // We are now 4K!
			{
				-- m_iEnemy3Ks;
				++ m_iEnemy4Ks;
			}
			else if ( m_iNumRoundKills == 5 ) // We are now 5K!
			{
				-- m_iEnemy4Ks;
				++ m_iEnemy5Ks;
			}

			if ( CSGameRules()->m_bNoEnemiesKilled )
			{
				CSGameRules()->m_bNoEnemiesKilled = false;
				++ m_numFirstKills;
				DevMsg( "Player '%s'[%08X] got first kill of the round.\n",
					GetPlayerName(), GetHumanPlayerAccountID() );
			}

			int nMyTeamID = GetTeamNumber();
			if ( ( nMyTeamID == TEAM_TERRORIST ) || ( nMyTeamID == TEAM_CT ) )
			{
				// Is this a clutch kill? There must be no alive teammates if so:
				bool bFoundAliveTeammates = false;
				for ( int i = 1; i <= gpGlobals->maxClients; i++ )
				{
					CCSPlayer *pPlayer = ToCSPlayer( UTIL_PlayerByIndex( i ) );
					if ( pPlayer && ( pPlayer != this ) && pPlayer->IsAlive()
						&& ( pPlayer->GetTeamNumber() == nMyTeamID ) )
					{
						bFoundAliveTeammates = true;
						break;
					}
				}

				if ( !bFoundAliveTeammates )
				{
					++ m_numClutchKills;
				}
			}
		}

		if ( CSGameRules()->ShouldRecordMatchStats() )
		{
			++ m_iMatchStats_Kills.GetForModify( CSGameRules()->GetRoundsPlayed() );

			( nHeadshots == 1 ) ? ++ m_iMatchStats_HeadShotKills.GetForModify( CSGameRules()->GetRoundsPlayed() ) : 0;
		}
	}

	// calculate killstreak.
	//if ( gpGlobals->curtime < GetLastKillTime() + 8.0  )
	{
		IncrementKillStreak( nCount );
	}
	//else
	//{
	//	ResetKillStreak();
	//}
	SetLastKillTime( gpGlobals->curtime );

	// Keep track in QMM data
	if ( m_uiAccountId && CSGameRules() )
	{
		if ( CCSGameRules::CQMMPlayerData_t *pQMM = CSGameRules()->QueuedMatchmakingPlayersDataFind( m_uiAccountId ) )
		{
			CCSGameRules::CQMMPlayerData_t &qmmPlayerData = *pQMM;
			qmmPlayerData.m_numKills = m_iFrags;

			qmmPlayerData.m_numEnemyKills = m_iEnemyKills;
			qmmPlayerData.m_numEnemyKillHeadshots = m_iEnemyKillHeadshots;
			qmmPlayerData.m_numEnemy3Ks = m_iEnemy3Ks;
			qmmPlayerData.m_numEnemy4Ks = m_iEnemy4Ks;
			qmmPlayerData.m_numEnemy5Ks = m_iEnemy5Ks;
			qmmPlayerData.m_numEnemyKillsAgg = m_iEnemyKillsAgg;
			qmmPlayerData.m_numFirstKills = m_numFirstKills;
			qmmPlayerData.m_numClutchKills = m_numClutchKills;
			qmmPlayerData.m_numPistolKills = m_numPistolKills;
			qmmPlayerData.m_numSniperKills = m_numSniperKills;

			if ( CSGameRules()->ShouldRecordMatchStats() )
			{
				qmmPlayerData.m_iMatchStats_Kills[ CSGameRules()->GetRoundsPlayed() ] = m_iMatchStats_Kills.Get( CSGameRules()->GetRoundsPlayed() );
				qmmPlayerData.m_iMatchStats_HeadShotKills[ CSGameRules()->GetRoundsPlayed() ] = m_iMatchStats_HeadShotKills.Get( CSGameRules()->GetRoundsPlayed() );
			}

		}
	}
}

void CCSPlayer::IncrementTeamKillsCount( int nCount )
{
	m_iTeamKills += nCount;

	// Keep track in QMM data
	if ( m_uiAccountId && CSGameRules() )
	{
		if ( CCSGameRules::CQMMPlayerData_t *pQMM = CSGameRules()->QueuedMatchmakingPlayersDataFind( m_uiAccountId ) )
		{
			pQMM->m_numTeamKills = m_iTeamKills;
		}
	}
}

void CCSPlayer::IncrementHostageKillsCount( int nCount )
{
	m_iHostagesKilled += nCount;

	// Keep track in QMM data
	if ( m_uiAccountId && CSGameRules() )
	{
		if ( CCSGameRules::CQMMPlayerData_t *pQMM = CSGameRules()->QueuedMatchmakingPlayersDataFind( m_uiAccountId ) )
		{
			pQMM->m_numHostageKills = m_iHostagesKilled;
		}
	}
}

void CCSPlayer::IncrementTeamDamagePoints( int numDamagePoints )
{
	m_nTeamDamageGivenForMatch += numDamagePoints;

	// Keep track in QMM data
	if ( m_uiAccountId && CSGameRules() )
	{
		if ( CCSGameRules::CQMMPlayerData_t *pQMM = CSGameRules()->QueuedMatchmakingPlayersDataFind( m_uiAccountId ) )
		{
			pQMM->m_numTeamDamagePoints = m_nTeamDamageGivenForMatch;
		}
	}
}

void CCSPlayer::IncrementAssistsCount_Impl( int nCount )
{
	// calculate assists properly for a bot-controlled player
	if( IsControllingBot() )
	{
		CCSPlayer* controlledPlayerScorer = GetControlledBot();
		if( controlledPlayerScorer )
		{
			controlledPlayerScorer->IncrementAssistsCount( nCount );
		}
		return;
	}
	m_iAssists += nCount;
	pl.assists = m_iAssists;

	if ( CSGameRules()->ShouldRecordMatchStats() )
	{
		++ m_iMatchStats_Assists.GetForModify( CSGameRules()->GetTotalRoundsPlayed() );
	}

	// Keep track in QMM data
	if ( m_uiAccountId && CSGameRules() )
	{
		if ( CCSGameRules::CQMMPlayerData_t *pQMM = CSGameRules()->QueuedMatchmakingPlayersDataFind( m_uiAccountId ) )
		{
			pQMM->m_numAssists = m_iAssists;

			if ( CSGameRules()->ShouldRecordMatchStats() )
			{
				pQMM->m_iMatchStats_Assists[ CSGameRules()->GetTotalRoundsPlayed() ] = m_iMatchStats_Assists.GetForModify( CSGameRules()->GetTotalRoundsPlayed() );
			}
		}
	}
}

void CCSPlayer::IncrementDeathCount_Impl( int nCount )
{

	// calculate death count properly for a bot-controlled player
	if( IsControllingBot() )
	{
		CCSPlayer* controlledPlayerScorer = GetControlledBot();
		if( controlledPlayerScorer )
		{
			controlledPlayerScorer->IncrementDeathCount( nCount );
		}
		return;
	}

	m_iDeaths += nCount;
	pl.deaths = m_iDeaths;

	if ( CSGameRules()->ShouldRecordMatchStats() )
	{
		++ m_iMatchStats_Deaths.GetForModify( CSGameRules()->GetTotalRoundsPlayed() );
	}

	// Keep track in QMM data
	if ( m_uiAccountId && CSGameRules() )
	{
		if ( CCSGameRules::CQMMPlayerData_t *pQMM = CSGameRules()->QueuedMatchmakingPlayersDataFind( m_uiAccountId ) )
		{
			pQMM->m_numDeaths = m_iDeaths;

			if ( CSGameRules()->ShouldRecordMatchStats() )
			{
				pQMM->m_iMatchStats_Deaths[ CSGameRules()->GetTotalRoundsPlayed() ] = m_iMatchStats_Deaths.Get( CSGameRules()->GetTotalRoundsPlayed() );
			}
		}
	}
}

void CCSPlayer::SetLastKillTime( float time )
{
	m_flLastKillTime = time;
}

float CCSPlayer::GetLastKillTime()
{
	return m_flLastKillTime;
}

void CCSPlayer::IncrementKillStreak( int nCount )
{
	m_iKillStreak += nCount;

	if ( CSGameRules()->IsPlayingGunGameProgressive() && m_iKillStreak > 1 )
	{
		char strStreak[64];
		V_snprintf( strStreak, sizeof( strStreak ), "%d", m_iKillStreak );
		if ( m_iKillStreak >= 4 )
		{
			Radio( "OnARollBrag" );

			ClientPrint( this, HUD_PRINTCENTER, "#Player_Killing_Spree_more", strStreak );

			CRecipientFilter filter;
			filter.AddAllPlayers();
			filter.MakeReliable();
			CFmtStr fmtEntName( "#ENTNAME[%d]%s", entindex(), GetPlayerName() );
			UTIL_ClientPrintFilter( filter, HUD_PRINTTALK, "#Player_On_Killing_Spree", fmtEntName.Access(), strStreak );
		}
// 		else if ( m_iKillStreak >= 4 )
// 		{
// 			ClientPrint( this, HUD_PRINTCENTER, "#Player_Killing_Spree_4" );
// 		}
// 		else if ( m_iKillStreak >= 3 )
// 		{
// 			ClientPrint( this, HUD_PRINTCENTER, "#Player_Killing_Spree_3" );
// 		}
// 		else
// 		{
// 			ClientPrint( this, HUD_PRINTCENTER, "#Player_Killing_Spree_2" );
// 		}
	}
}

void CCSPlayer::ResetKillStreak()
{
	m_iKillStreak = 0;
}

int CCSPlayer::GetKillStreak()
{
	return m_iKillStreak;
}

void CCSPlayer::AddContributionScore( int iPoints )
{
	// calculate score count properly for a bot-controlled player
	if( IsControllingBot() )
	{
		CCSPlayer* controlledPlayerScorer = GetControlledBot();
		if( controlledPlayerScorer )
		{
			controlledPlayerScorer->AddContributionScore( iPoints );
		}
	}
	else
	{
		m_iContributionScore += iPoints;
		AddRoundContributionScore( iPoints );
		// note, the round score isn't capped to be positive...  on any given round we expect that it may go negative (example:  for determining griefers )
	}

	if ( m_iContributionScore < 0 )
		m_iContributionScore = 0; // cap negative points at zero
	pl.score = m_iContributionScore;

	// Keep track in QMM data
	if ( m_uiAccountId && CSGameRules() )
	{
		if ( CCSGameRules::CQMMPlayerData_t *pQMM = CSGameRules()->QueuedMatchmakingPlayersDataFind( m_uiAccountId ) )
		{
			pQMM->m_numScorePoints = m_iContributionScore;
		}
	}
}

void CCSPlayer::AddScore( int iPoints )
{
	// calculate score count properly for a bot-controlled player
	if( IsControllingBot() )
	{
		CCSPlayer* controlledPlayerScorer = GetControlledBot();
		if( controlledPlayerScorer )
		{
			controlledPlayerScorer->AddScore( iPoints );
		}
	}
	else
	{
		m_iScore += iPoints;
		// note, the round score isn't capped to be positive...  on any given round we expect that it may go negative (example:  determining griefers )
	}

	if ( m_iScore < 0 )
		m_iScore = 0; // cap negative points at zero

}
void CCSPlayer::AddRoundContributionScore( int iPoints )
{
	m_iRoundContributionScore += iPoints;
}

void CCSPlayer::AddRoundProximityScore( int iPoints )
{
	m_iRoundProximityScore += iPoints;
}

int CCSPlayer::GetNumConcurrentDominations( )
{
	//Check concurrent dominations achievement
	int numConcurrentDominations = 0;
	for ( int i = 1 ; i <= gpGlobals->maxClients ; i++ )
	{
		CCSPlayer *pPlayer = ToCSPlayer( UTIL_PlayerByIndex( i ) );
		if ( pPlayer && IsPlayerDominated( pPlayer->entindex() ) )
		{
			numConcurrentDominations++;
		}
	}
	return numConcurrentDominations;
}

static void observer_use( const CCommand &args );
static ConCommand observer_use_command( side_registry(), "observer_use", observer_use, "", FCVAR_GAMEDLL_FOR_REMOTE_CLIENTS );
static void observer_use( const CCommand &args )
{
	CCSPlayer *pPlayer = ToCSPlayer( UTIL_GetCommandClient() );

	if ( pPlayer )
		pPlayer->ObserverUse( true );
}

//This effectively disables the rendering of the flashbang effect,
//but allows the server to finish and game rules processing.
//(Used to hide effect at the end of a match so that players can see the scoreboard. )
void CCSPlayer::Unblind( void )
{
	m_flFlashDuration = 0.0f;
	m_flFlashMaxAlpha = 0.0f;
}

// the client already has a players account, sending a team only message doesn't make it more secure and it breaks GOTV
// void CCSPlayer::UpdateTeamMoney()
// {
// 	if ( ( m_flLastMoneyUpdateTime + 0.1f ) > gpGlobals->curtime )
// 		return;
//
// 	m_flLastMoneyUpdateTime = gpGlobals->curtime;
//
// 	CSingleUserRecipientFilter user( this );
// 	UserMessageBegin( user, "UpdateTeamMoney" );
//
// 	for ( int i=0; i < MAX_PLAYERS; i++ )
// 	{
// 		CCSPlayer *pPlayer = ToCSPlayer( UTIL_PlayerByIndex( i+1 ) );
//
// 		if ( !pPlayer || !pPlayer->IsConnected() )
// 			continue;
//
// 		if ( pPlayer->GetTeamNumber() != GetTeamNumber() && GetTeamNumber() != TEAM_SPECTATOR )
// 			continue;
//
// 		WRITE_BYTE( i+1 ); // player index as entity
// 		WRITE_SHORT( pPlayer->GetAccountForScoreboard() );
//
// 	}
//
// 	WRITE_BYTE( 0 ); // end marker
//
// 	MessageEnd();
// }

int CCSPlayer::GetAccountForScoreboard()
{
	if ( IsControllingBot() )
		return m_PreControlData.m_iAccount;

	CCSPlayer* pControllingPlayer = GetControlledByPlayer();
	if ( pControllingPlayer != nullptr )
		return pControllingPlayer->m_iAccount;
	return m_iAccount;
}

void CCSPlayer::UpdateRankFromKV( KeyValues *pKV )
{
	if ( !pKV )
		return;

	for ( int i = 0; i < MEDAL_CATEGORY_ACHIEVEMENTS_END; ++i )
	{
		int rank = pKV->GetInt( CFmtStr( "rank%d", i), -1 );
		if ( rank >= 0 && rank < MEDAL_RANK_COUNT )
		{
			SetRank( (MedalCategory_t)i, (MedalRank_t)rank );
		}
	}
}

void CCSPlayer::SetRank( MedalCategory_t category, MedalRank_t rank )
{
	m_rank.Set( category, rank );
}

void CCSPlayer::UpdateEquippedCoinFromInventory()
{
	m_bNeedToUpdateCoinFromInventory = true;
}

void CCSPlayer::SetMusicID( uint16 unMusicID )
{
	m_unMusicID.Set( unMusicID );
}
void CCSPlayer::UpdateEquippedMusicFromInventory()
{
	m_bNeedToUpdateMusicFromInventory = true;
}

void CCSPlayer::UpdateEquippedPlayerSprayFromInventory()
{
	m_bNeedToUpdatePlayerSprayFromInventory = true;
}

void CCSPlayer::UpdatePersonaDataFromInventory()
{
	m_bNeedToUpdatePersonaDataPublicFromInventory = true;
}
CEconPersonaDataPublic const * CCSPlayer::GetPersonaDataPublic() const
{
	return m_pPersonaDataPublic;
}

bool CCSPlayer::CanKickFromTeam_Impl( int kickTeam )
{
	int oppositeKickTeam = ( kickTeam == TEAM_TERRORIST ) ? TEAM_CT : TEAM_TERRORIST;

	// Address issue with bots getting kicked during half-time (this was resulting in bots from the wrong team being kicked)
	return ( ( GetTeamNumber() == kickTeam && !WillSwitchTeamsAtRoundReset() ) ||
			 ( GetTeamNumber() == oppositeKickTeam && WillSwitchTeamsAtRoundReset() ) );
}

bool CCSPlayer::CanHearAndReadChatFrom_Impl( CBasePlayer *pPlayer )
{
	// can always hear the console unless we're ignoring all chat
	if ( !pPlayer )
		return m_iIgnoreGlobalChat != CHAT_IGNORE_EVERYTHING;

	// check if we're ignoring all chat
	if ( m_iIgnoreGlobalChat == CHAT_IGNORE_BROADCAST_AND_TEAM )
		return false;

	// check if we're ignoring all but teammates
	if ( m_iIgnoreGlobalChat == CHAT_IGNORE_BROADCAST && IsOtherEnemy( pPlayer->entindex() ) )
		return false;

	return true;
}

void CCSPlayer::ObserverUse_Impl( bool bIsPressed )
{
	if ( !bIsPressed )
		return;

 	CBasePlayer * target = ToBasePlayer( GetObserverTarget() );

 	if ( target && target->IsBot() )
 	{
 		if ( m_bCanControlObservedBot )
 		{
			CCSPlayer *pPlayer = this;

			CCSBot *pBot = ToCSBot( pPlayer->GetObserverTarget() );

			if ( pBot != nullptr && pBot->IsBot() )
			{
				if ( !pPlayer->IsDead() )
				{
					Msg( "Player %s tried to take control of bot %s but was disallowed by the server\n", pPlayer->GetPlayerName(), pBot->GetPlayerName() );
				}
				else if ( !cv_bot_controllable.GetBool() )
				{
					Msg( "Player %s tried to take control of bot %s but was disallowed by the server\n", pPlayer->GetPlayerName(), pBot->GetPlayerName() );
				}
				else if ( ( pPlayer->GetPendingTeamNumber() != TEAM_UNASSIGNED ) && ( pPlayer->GetPendingTeamNumber() != TEAM_INVALID ) && ( pPlayer->GetTeamNumber() != pPlayer->GetPendingTeamNumber() ) )
				{
					Msg( "Player %s tried to take control of bot %s but was disallowed due to a pending team switch\n", pPlayer->GetPlayerName(), pBot->GetPlayerName() );
				}
				else if ( engine->GetClientHltvReplayDelay( pPlayer->entindex() - 1 ) )
				{
					Msg( "Player %s tried to take control of bot %s but was in replay mode\n", pPlayer->GetPlayerName(), pBot->GetPlayerName() );
				}
				else if ( pPlayer->TakeControlOfBot( pBot ) )
				{
					Msg( "Player %s took control bot %s (%d)\n", pPlayer->GetPlayerName(), pBot->GetPlayerName(), pBot->entindex() );
				}
				else
				{
					Msg( "Player %s tried to take control of bot %s but failed\n", pPlayer->GetPlayerName(), pBot->GetPlayerName() );
				}
			}
			else
			{
				Msg( "Player %s tried to take control of bot but none could be found\n", pPlayer->GetPlayerName() );
			}

 			return;
 		}
 	}

	BaseClass::ObserverUse_Impl( bIsPressed );

}

bool CCSPlayer::GetBulletHitLocalBoneOffset( const trace_t &tr, int &boneIndexOut, Vector &vecPositionOut, QAngle &angAngleOut )
{
	int nBoneIndex = GetHitboxBone( tr.hitbox );

	if ( nBoneIndex < 0 || tr.DidHit() == false )
		return false;

	// build a matrix from the trace hit start and end position
	matrix3x4_t matWorldSpaceBulletHit;
	VectorMatrix( tr.startpos - tr.endpos, matWorldSpaceBulletHit );
	PositionMatrix( tr.endpos, matWorldSpaceBulletHit );

	// get the transform of the bone that owns the hitbox
	matrix3x4_t matBoneToWorldTransform;
	GetBoneTransform( nBoneIndex, matBoneToWorldTransform );

	// get the local transform of the hit transform relative to the bone transform
	matrix3x4_t matHitLocal;
	MatrixInvert( matBoneToWorldTransform, matHitLocal );
	MatrixMultiply( matHitLocal, matWorldSpaceBulletHit, matHitLocal );

	boneIndexOut = nBoneIndex;
	MatrixAngles( matHitLocal, angAngleOut, vecPositionOut );

	return ( angAngleOut.IsValid() && vecPositionOut.IsValid() );
}

CSPlayerState CCSPlayer::State_Get() const
{
	return m_iPlayerState;
}

bool CCSPlayer::IsReloading( void ) const
{
	CBaseCombatWeapon *gun = GetActiveWeapon();
	if (gun == nullptr)
		return false;

	return gun->m_bInReload;
}

bool CCSPlayer::IsProtectedByShield( void ) const
{ 
	return HasShield() && IsShieldDrawn();
}

bool CCSPlayer::IsBlind( void ) const
{ 
	return gpGlobals->curtime < m_blindUntilTime;
}

bool CCSPlayer::IsBlindForAchievement()
{
	return (m_blindStartTime + m_flFlashDuration) > gpGlobals->curtime;
}

bool CCSPlayer::IsAutoFollowAllowed( void ) const		
{ 
	return (gpGlobals->curtime > m_allowAutoFollowTime); 
}

void CCSPlayer::InhibitAutoFollow( float duration )	
{ 
	m_allowAutoFollowTime = gpGlobals->curtime + duration; 
}

void CCSPlayer::AllowAutoFollow( void )	
{ 
	m_allowAutoFollowTime = 0.0f; 
}

int CCSPlayer::GetClass( void ) const
{
	return m_iClass;
}

int CCSPlayer::GetTeammatePreferredColor( void ) const
{
	return m_iTeammatePreferredColor;
}

const char *CCSPlayer::GetClanTag( void ) const
{
	return m_szClanTag;
}

const char *CCSPlayer::GetClanName( void ) const
{
	return m_szClanName;
}

void CDamageRecord::AddDamage( int iDamage, int iCounter, int iActualHealthRemoved)
{
	m_iDamage += iDamage;
	m_iActualHealthRemoved += iActualHealthRemoved;

	if ( m_iLastBulletUpdate != iCounter || GetPlayerDamagerPtr() == nullptr )
		m_iNumHits++;

	m_iLastBulletUpdate = iCounter;
}

void CCSPlayer::SetFlinchVelocityModifier( float fVelocityModifier)
{
	// this function only allows more flinch (smaller values) to be applied, not less
	m_flVelocityModifier = Min(m_flVelocityModifier.Get(), fVelocityModifier);
}
