// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

module;
#include <engine/IEngineSound.h>
#include "bone_setup.h"
#include "cdll_int.h"
#include "client_class.h"
#include "dlight.h"
#include "edict.h"
#include "engine/IEngineTrace.h"
#include "igameevents.h"
#include "inputsystem/iinputsystem.h"
#include "interpolatortypes.h"
#include "localize/ilocalize.h"
#include "materialsystem/itexture.h"
#include "networkvar.h"
#include "platforminputdevice.h"
#include "reflect_annotations.h"
#include "usermessages_schema.h"
#include "vphysics_interface.h"
#include "worldsize.h"
#include "../baseplayer.h"
#include "../user_message_register.h"
#include "../cdll_client_int.h"
#include "../reflect_predmap.h"
#include "../reflect_recvtable.h"
#include "../shareddefs.h"
#include "engine/ivmodelinfo.h"
#include "materialsystem/MaterialSystemUtil.h"
#include "../predictable_entity.h"
module ks.client;


import :entity_kinds;
import std;
import std.compat;
import ks.core.basetypes;
import ks.core.dbg;
import ks.core.random;
import ks.core.threadtools;
import ks.core.types;
import ks.core.vprof;
import ks.core.wchartypes;
import ks.game.beam_flags;
import ks.game.cstrike15.cs_player_rank_shared;
import ks.game.iplayeranimstate;
import ks.game.tempentity;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.ssemath;
import ks.math.transform;
import ks.math.vector;
import ks.math.vector2d;
import ks.math.vmatrix;
import ks.math.vplane;
import ks.platform;
import ks.tier1.convar;
import ks.tier1.exprevaluator;
import ks.tier1.iconvar;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import ks.tier1.interpolatedvar;
import ks.tier1.keyvalues;
import ks.tier1.reflect_wirevar;
import ks.tier1.registry;
import ks.tier1.strtools;
import ks.tier1.vector_ops;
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
import ks.game.ai_activity;
import :cstrike15.cs_team;
import :cstrike15.cs_player_shared;
import :cstrike15.gameui.bonusmapsdatabase;
import :gamevars_shared;
import :precache;
import ks.game.shareddefs;
import :triggers;
import :achievements_and_stats_interface;
import :econ.econ_item_schema_minimal;
import ks.game.gamemovement;
import ks.game.mapentities_shared;
import ks.tier1.tracked_ref;
import :cs_player_state;

class CEffectData;
class CIronSightController;
class CNewParticleEffect;
class CUserCmd;
class CAnimationLayer;
class CBaseAnimating;
class CBaseAnimatingOverlay;
class CBaseCombatWeapon;
class CBaseEntity;
class CBasePlayer;
class CBaseViewModel;
class CBaseWeaponWorldModel;
class CCSPlayer;
class CEconItemView;
class CRecipientFilter;
class CTeam;
class CWeaponCSBase;
class CRagdoll;


using namespace ::ks::reflect;

extern ConVar econ_use_cosmetics;

extern ConVar	spec_freeze_time;
extern ConVar	spec_freeze_traveltime;
extern ConVar	spec_freeze_traveltime_long;
extern ConVar	spec_freeze_distance_min;
extern ConVar	spec_freeze_distance_max;
extern ConVar	spec_freeze_target_fov;
extern ConVar	spec_freeze_target_fov_long;
extern ConVar	spec_freeze_deathanim_time;
extern ConVar	cl_clanid;
extern ConVar	mp_teammates_are_enemies;
extern ConVar	mp_use_respawn_waves;
extern ConVar	mp_respawn_on_death_ct;
extern ConVar   mp_respawn_on_death_t;
extern ConVar	sv_disable_immunity_alpha;
extern ConVar	cl_spec_use_tournament_content_standards;
extern ConVar	sv_spec_use_tournament_content_standards;

extern ConVar mp_playerid_delay;
extern ConVar mp_playerid_hold;

void CCSPlayer::CreateC4Effect( CBaseEntity *pEnt, bool bIsWeaponModel )
{
	if ( !pEnt )
		return;

	if ( bIsWeaponModel )
	{
		if ( !m_hC4WeaponLED )
		{
			//RemoveC4Effect( bIsWeaponModel );
			
			m_hC4WeaponLED = pEnt->ParticleProp()->Create( "c4_timer_light_held", PATTACH_POINT_FOLLOW, "led" );
			if ( m_hC4WeaponLED )
			{
				ParticleProp()->AddControlPoint( m_hC4WeaponLED, 0, pEnt, PATTACH_POINT_FOLLOW, "led" );
			}

			/*
			int splitScreenRenderFlags = 0x0;
			FOR_EACH_VALID_SPLITSCREEN_PLAYER( hh )
			{
				ACTIVE_SPLITSCREEN_PLAYER_GUARD( hh );
				CBasePlayer *pLocalPlayer = CBasePlayer::GetLocalPlayer();

				// We don't want to show third person muzzle flash effects for this player if the splitscreen viewer is looking at this player in first person mode.
				bool viewingInFirstPersonMode = ( pLocalPlayer == this ) ||
					( pLocalPlayer && pLocalPlayer->GetObserverTarget() == this && pLocalPlayer->GetObserverMode() == OBS_MODE_IN_EYE );

				if ( !viewingInFirstPersonMode )
				{
					splitScreenRenderFlags |= (0x1 << hh );
				}
			}

			int ledAttachmentIndex = pEnt->LookupAttachment("led" );
			DispatchParticleEffect( "c4_timer_light_held", PATTACH_POINT_FOLLOW, pEnt, ledAttachmentIndex, false, splitScreenRenderFlags );
			*/
		}
	}
	else
	{
		if ( m_hC4AddonLED )
		{
			RemoveC4Effect( bIsWeaponModel );
		}

		m_hC4AddonLED = ParticleProp()->Create( "c4_timer_light_held", PATTACH_ABSORIGIN_FOLLOW );

		if ( m_hC4AddonLED )
		{
			ParticleProp()->AddControlPoint( m_hC4AddonLED, 0, pEnt, PATTACH_POINT_FOLLOW, "led" );
		}
	}
}

void CCSPlayer::RemoveC4Effect( bool bIsWeaponModel )
{
	if ( bIsWeaponModel )
	{
		if ( m_hC4WeaponLED )
		{
			ParticleProp()->StopEmission( m_hC4WeaponLED );
			m_hC4WeaponLED = nullptr;
		}
	}
	else
	{
		if ( m_hC4AddonLED )
		{
			ParticleProp()->StopEmission( m_hC4AddonLED );
			m_hC4AddonLED = nullptr;
		}
	}
}

void CCSPlayer::NotifyShouldTransmit_Impl( ShouldTransmitState_t state )
{
	// Remove all addon models if we go out of the PVS.
	if ( state == SHOULDTRANSMIT_END )
	{
		RemoveAddonModels();

		if( m_pFlashlightBeam != nullptr )
		{
			FOR_EACH_VALID_SPLITSCREEN_PLAYER( hh )
			{
				ACTIVE_SPLITSCREEN_PLAYER_GUARD( hh );
				ReleaseFlashlight();
			}
		}
	}

	BaseClass::NotifyShouldTransmit_Impl( state );
}

void CCSPlayer::UpdateSoundEvents()
{
	for ( auto it = m_SoundEvents.begin(); it != m_SoundEvents.end(); )
	{
		CCSSoundEvent *pEvent = &*it;
		if ( gpGlobals->curtime >= pEvent->m_flEventTime )
		{
			const Vector *pOrigin = nullptr;
			if ( pEvent->m_bHasSoundOrigin )
			{
				pOrigin = &pEvent->m_SoundOrigin;
			}
			CLocalPlayerFilter filter;
			EmitSound( filter, GetSoundSourceIndex(), STRING( pEvent->m_SoundName ), pOrigin );

			it = m_SoundEvents.erase( it );
		}
		else
		{
			++it;
		}
	}
}

//-----------------------------------------------------------------------------
void CCSPlayer::UpdateMinModels( void )
{
	int modelIndex = m_nModelIndex;

	SetModelByIndex( modelIndex );
}
extern ConVar sv_showbullethits;
//-----------------------------------------------------------------------------
void CCSPlayer::ClientThink_Impl()
{
	if ( IsLocalPlayer() && cl_show_equipment_value.GetBool() )
	{
		engine->Con_NPrintf( 33, "round start: %d", GetRoundStartEquipmentValue() );
		engine->Con_NPrintf( 34, "current: %d", GetCurrentEquipmentValue() );
	}

	if ( IsAlive() )
	{
		m_vecLastAliveLocalVelocity = (m_vecLastAliveLocalVelocity * 0.8) + (GetLocalVelocity() * 0.2);
		ReevauluateAnimLOD();
	}

	CreateClientEffectModels();

	if ( m_hContactShadowLeft.Get() && m_hContactShadowRight.Get() )
	{
		if ( cl_foot_contact_shadows.GetBool() && 
			IsAlive() && 
			(GetFlags() & FL_ONGROUND) &&
			!IsAnimLODflagSet( ANIMLODFLAG_DISTANT | ANIMLODFLAG_OUTSIDEVIEWFRUSTUM | ANIMLODFLAG_INVISIBLELOCALPLAYER | ANIMLODFLAG_DORMANT ) &&
			ShouldDraw() )
		{
			int nLeftBoneIndex = LookupBone( "ankle_L" );
			matrix3x4_t matBoneLeft;
			GetBoneTransform( nLeftBoneIndex, matBoneLeft );
			Vector vecFootPosLeft = matBoneLeft.GetOrigin();

			int nRightBoneIndex = LookupBone( "ankle_R" );
			matrix3x4_t matBoneRight;
			GetBoneTransform( nRightBoneIndex, matBoneRight );
			Vector vecFootPosRight = matBoneRight.GetOrigin();

			if ( vecFootPosLeft.DistToSqr( m_vecLastContactShadowTraceOriginLeft ) > (8*8) )
			{
				trace_t trLeft;
				UTIL_TraceLine( vecFootPosLeft, vecFootPosLeft + Vector( 0, 0, -12.0f ), MASK_FLOORTRACE, this, COLLISION_GROUP_NONE, &trLeft );
				m_vecLastContactShadowTraceOriginLeft = trLeft.startpos;
				m_flLastContactShadowGroundHeightLeft = trLeft.endpos.z;
				//debugoverlay->AddLineOverlay( trLeft.startpos, trLeft.endpos, 255, 0, 0, true, 1.0f );
			}

			if ( vecFootPosRight.DistToSqr( m_vecLastContactShadowTraceOriginRight ) > (8*8) )
			{
				trace_t trRight;
				UTIL_TraceLine( vecFootPosRight, vecFootPosRight + Vector( 0, 0, -12.0f ), MASK_FLOORTRACE, this, COLLISION_GROUP_NONE, &trRight );
				m_vecLastContactShadowTraceOriginRight = trRight.startpos;
				m_flLastContactShadowGroundHeightRight = trRight.endpos.z;
				//debugoverlay->AddLineOverlay( trRight.startpos, trRight.endpos, 255, 0, 0, true, 1.0f );
			}

			float flTraceLengthLeft = vecFootPosLeft.z - m_flLastContactShadowGroundHeightLeft;
			m_hContactShadowLeft->SetRenderMode( kRenderTransAlpha );
			m_hContactShadowLeft->SetRenderAlpha( std::min<std::common_type_t<byte, float>>( GetRenderAlpha(), RemapValClamped( flTraceLengthLeft, 4.0f, 8.0f, 250.0f, 0.0f ) ) ); // don't be more opaque than the player
			m_hContactShadowLeft->RenderForceOpaquePass( true );

			float flTraceLengthRight = vecFootPosRight.z - m_flLastContactShadowGroundHeightRight;
			m_hContactShadowRight->SetRenderMode( kRenderTransAlpha );
			m_hContactShadowRight->SetRenderAlpha( std::min<std::common_type_t<byte, float>>( GetRenderAlpha(), RemapValClamped( flTraceLengthRight, 4.0f, 8.0f, 250.0f, 0.0f ) ) ); // don't be more opaque than the player
			m_hContactShadowRight->RenderForceOpaquePass( true );

			QAngle angLFoot;
			Vector vecLFootForward = -matBoneLeft.GetForward();
			vecLFootForward.z = 0;
			VectorAngles( vecLFootForward, angLFoot );
			m_hContactShadowLeft->SetAbsAngles( angLFoot );
			m_hContactShadowLeft->SetAbsOrigin( Vector( vecFootPosLeft.x, vecFootPosLeft.y, GetAbsOrigin().z + 0.25f ) );
			m_hContactShadowLeft->RemoveEffects( EF_NODRAW );

			QAngle angRFoot;
			Vector vecRFootForward = matBoneRight.GetForward();
			vecRFootForward.z = 0;
			VectorAngles( vecRFootForward, angRFoot );
			m_hContactShadowRight->SetAbsAngles( angRFoot );
			m_hContactShadowRight->SetAbsOrigin( Vector( vecFootPosRight.x, vecFootPosRight.y, GetAbsOrigin().z + 0.25f ) );
			m_hContactShadowRight->RemoveEffects( EF_NODRAW );
		}
		else
		{
			m_hContactShadowLeft->AddEffects( EF_NODRAW );
			m_hContactShadowRight->AddEffects( EF_NODRAW );
		}
	}

	BaseClass::ClientThink_Impl();

	// Cheap cheat detection code to catch cheat-engine users
	/** Removed for partner depot **/

	// velocity music handling
	if( GetCurrentMusic() == CSMUSIC_START &&  GetMusicStartRoundElapsed() > 0.5 )
	{
		Vector vAbsVelocity = GetAbsVelocity();
		float flAbsVelocity = vAbsVelocity.Length2D();
		if( flAbsVelocity > 10 )
		{
			if( this == GetHudPlayer() )
			{
				CLocalPlayerFilter filter;
				PlayMusicSelection( filter, CSMUSIC_ACTION );
			}
			SetCurrentMusic( CSMUSIC_ACTION );
		}
	}
	
	//Make sure smoke grenades that have expired are removed.
	for ( int it = 0; it < std::ssize( g_SmokeGrenadeHandles ); it++ )
	{
		CBaseCSGrenadeProjectile *pGrenade = static_cast< CBaseCSGrenadeProjectile* >( g_SmokeGrenadeHandles[it].Get() );
		if ( !pGrenade )
			ks::swap_remove( g_SmokeGrenadeHandles, it-- );
	}

	UpdateSoundEvents();

	UpdateFlashBangEffect();

	UpdateHostageCarryModels();

	// Client controls this addon. Set it if we need it, but respect the below hiding rules (which set all addons to 0)
	CCSPlayer *pLocalPlayer = GetLocalCSPlayer();
	if ( GetTeamNumber() == TEAM_TERRORIST && IsAssassinationTarget() && !IsControllingBot() && !m_bHasControlledBotThisRound )
	{
		m_iAddonBits |= ADDON_CLIENTSIDE_ASSASSINATION_TARGET;
	}

	UpdateAddonModels( m_bAddonModelsAreOutOfDate );

	// don't show IDs in chase spec mode
	bool inSpecMode = ( GetObserverMode() == OBS_MODE_CHASE || GetObserverMode() == OBS_MODE_DEATHCAM );

	if ( IsLocalPlayer( this ) && !inSpecMode && IsAlive() && ( mp_forcecamera.GetInt() != OBS_ALLOW_NONE ) )
	{
		UpdateIDTarget();
		UpdateTargetedWeapon();
	}

	////////////////////////////////////
	// show player shot locations
	bool bRenderForSpectator = CanSeeSpectatorOnlyTools() && spec_show_xray.GetInt();
	if ( bRenderForSpectator && GetLocalPlayer() && /*(GetLocalPlayer()->m_nButtons & IN_RELOAD) &&*/ (GetLocalPlayer()->GetObserverMode() == OBS_MODE_FIXED || GetLocalPlayer()->GetObserverMode() == OBS_MODE_ROAMING) )
	{
		Vector aimDir;
		AngleVectors( GetFinalAimAngle(), &aimDir );
		Vector vecShootPos = EyePosition();
		CWeaponCSBase* pActiveWeapon = GetActiveCSWeapon();
		bool bShowLine = true;
		if ( pActiveWeapon )	
		{
			QAngle angTemp;
			GetAttachment( LookupAttachment("facemask"), vecShootPos, angTemp );
			vecShootPos += aimDir * 10;
			if ( pActiveWeapon->m_bInReload )
				bShowLine = false;
		}

		if ( bShowLine )
		{
			Vector vecCamPos = g_bEngineIsHLTV ? HLTVCamera()->GetCameraPosition() : (GetLocalPlayer() ? GetLocalPlayer()->EyePosition() : Vector(0,0,0));
			trace_t result;
			UTIL_TraceLine( EyePosition(), EyePosition() + 2000 * aimDir, MASK_SOLID|CONTENTS_DEBRIS|CONTENTS_HITBOX, this, COLLISION_GROUP_NONE, &result );

			float flMaxLength = 1024;
			float flLength = VectorLength( vecShootPos - vecCamPos );
			float flLengthEndPoint = VectorLength( result.endpos - vecCamPos );
			float flLengthLine = VectorLength( result.endpos - vecShootPos );
			float flAlpha = (1.0f - (clamp( flLength, 0, flMaxLength ) / flMaxLength)) * 255.0f;
			float flAlphaEndPoint = (1.0f - (clamp( flLengthEndPoint, 0, flMaxLength ) / flMaxLength)) * 180.0f;
			if ( flAlphaEndPoint > flAlpha )
				flAlpha = flAlphaEndPoint;

			// reduce alpha if the line is really short
			float flAlphaMult = clamp( flLengthLine, 0, 256.0f ) / 256.0f;
			flAlpha *= flAlphaMult;

			if ( IsAlive() && GetTeamNumber() == TEAM_CT )
			{
				debugoverlay->AddBoxOverlay( result.endpos, Vector(-1,-1,-1), Vector(1,1,1), QAngle(0,0,0), 0,120,240, (int)flAlpha, 0.01f );
				debugoverlay->AddLineOverlayAlpha( result.endpos, vecShootPos, 0,120,240, flAlpha, true, 0.01f );
			}
			else if ( IsAlive() && GetTeamNumber() == TEAM_TERRORIST )
			{
				debugoverlay->AddBoxOverlay( result.endpos, Vector(-1,-1,-1), Vector(1,1,1), QAngle(0,0,0), 230,128,0, (int)flAlpha, 0.01f );
				debugoverlay->AddLineOverlayAlpha( result.endpos, vecShootPos, 230,128,0, flAlpha, true, 0.01f );
			}
		}
	}

	if ( gpGlobals->curtime >= m_fNextThinkPushAway )
	{
		PerformObstaclePushaway( this );
		m_fNextThinkPushAway =  gpGlobals->curtime + PUSHAWAY_THINK_INTERVAL;
	}

	// Do this every frame
	if( m_fGlowAlphaTargetTime != -1.0f )
		AnimateGlows();

	if ( IsLocalPlayer()
		&& (m_previousPlayerState != State_Get()
			|| gpGlobals->curtime >= m_fNextGlowCheckUpdate
			)
		)
	{
		if ( m_previousPlayerState != State_Get() )
			m_previousPlayerState = State_Get();

		UpdateGlowsForAllPlayers();
		m_fNextGlowCheckUpdate = gpGlobals->curtime + m_fNextGlowCheckInterval;
	}

	if ( IsLocalPlayer() )
	{
		if ( m_iObserverMode == OBS_MODE_FREEZECAM || g_HltvReplaySystem.GetHltvReplayDelay() )
		{
			static ConVarRef sv_disablefreezecam( "sv_disablefreezecam" );
			if ( !s_bPlayingFreezeCamSound && !cl_disablefreezecam.GetBool() && !sv_disablefreezecam.GetBool() && !g_HltvReplaySystem.IsDelayedReplayRequestPending() )
			{
				// Play sound
				s_bPlayingFreezeCamSound = true;

				CRecipientFilter filter;
				filter.AddRecipient( this );

				// this lets us know at what "level" to play the death cam stinger
				int nConsecutiveKills = GetLastConcurrentKilled();
				// 0 == suicide or no killer
				// 1, 2, 3 == consecutive number of kills from a player
				// 4 + same, but on the 4th kill, domination kicks in

				if ( CSGameRules()->IsPlayingGunGame() )
				{
					if ( nConsecutiveKills > 3 )
					{
						CBaseEntity::EmitSound( filter, SOUND_FROM_WORLD, "Music.GG_Nemesis" );
					}
					else if ( nConsecutiveKills > 2 )
					{
						CBaseEntity::EmitSound( filter, SOUND_FROM_WORLD, "Music.GG_DeathCam_03" );
					}
					else if ( nConsecutiveKills > 1 )
					{
						CBaseEntity::EmitSound( filter, SOUND_FROM_WORLD, "Music.GG_DeathCam_02" );
					}
					else if ( nConsecutiveKills > 0 )
					{
						CBaseEntity::EmitSound( filter, SOUND_FROM_WORLD, "Music.GG_DeathCam_01" );
					}

				}
				// don't play this here with competetive mode, we play it when the player gets the player_death event for that mode instead so it happens immediately
				else if ( !CSGameRules()->IsPlayingAnyCompetitiveStrictRuleset() )
				{
					PlayMusicSelection( filter, CSMUSIC_DEATHCAM );
				}
			}
		}
		else
		{
			s_bPlayingFreezeCamSound = false;
			CancelFreezeCamFlashlightEffect();
		}
	}

	if ( sv_disable_immunity_alpha.GetBool() == false )
	{
		ConVarRef mp_respawn_immunitytime( "mp_respawn_immunitytime" );
		float flImmuneTime = mp_respawn_immunitytime.GetFloat();
		if ( flImmuneTime > 0 || CSGameRules()->IsWarmupPeriod() )
		{
			if ( m_bGunGameImmunity )
			{
				SetRenderMode( kRenderTransAlpha );
				SetRenderAlpha( 128 );
			}
			else
			{
				SetRenderMode( kRenderNormal, true );
				SetRenderAlpha( 255 );
			}
		}
		else
		{
			if ( GetRenderAlpha() < 255 )
			{
				SetRenderMode( kRenderNormal, true );
				SetRenderAlpha( 255 );
			}
		}
	}

	if ( CSGameRules()->IsPlayingCoopGuardian() && CSGameRules()->IsWarmupPeriod() == false && 
		 mp_use_respawn_waves.GetInt() == 2 && this == GetLocalPlayer() && IsAlive() && 
		 GetObserverMode() == OBS_MODE_NONE )
	{
		bool bCanBuy = false;
		if ( !IsBot() && CSGameRules()->m_flGuardianBuyUntilTime - 3.5f > gpGlobals->curtime && m_iAccount > 0 )
		{
			bCanBuy = true;
		}

		//float flTimeLeft = m_fImmuneToGunGameDamageTime - gpGlobals->curtime;
		if ( bCanBuy )
		{
			//wchar_t szNotice[64] = L"";
// 			wchar_t wzTime[8] = L"";
// 			int nMinLeft = ( int )flTimeLeft / 60;
// 			int nSecLeft = ( int )flTimeLeft - ( nMinLeft * 60 );
// 			int nMSecLeft = ( flTimeLeft - ( ( float )( nMinLeft * 60 ) + ( float )nSecLeft ) ) * 10;
// 			V_swprintf_safe( wzTime, L"%d.%d", nSecLeft, nMSecLeft );

			wchar_t wzBuyBind[32] = L"";
			UTIL_ReplaceKeyBindings( L"%buymenu%", 0, wzBuyBind, sizeof( wzBuyBind ) );

			//wchar_t wzAutoBuyBind[32] = L"";
			//UTIL_ReplaceKeyBindings( L"%autobuy%", 0, wzAutoBuyBind, sizeof( wzAutoBuyBind ) );

		}
	}
	else if ( CSGameRules()->IsPlayingGunGameDeathmatch() && this == GetLocalPlayer() && IsAlive() && GetObserverMode() == OBS_MODE_NONE )
	{
		float flTimeLeft = m_fImmuneToGunGameDamageTime - gpGlobals->curtime;
		if ( m_fImmuneToGunGameDamageTimeLast != 0 || flTimeLeft >= 0 )
		{
			m_fImmuneToGunGameDamageTimeLast = m_fImmuneToGunGameDamageTime;
		}
	}
	else if ( IsAlive() && m_hCarriedHostage != nullptr && this == GetLocalPlayer() && IsAlive() && GetObserverMode() == OBS_MODE_NONE )
	{
	}
	else if ( !IsAlive() && mp_use_respawn_waves.GetBool() && CSGameRules() && IsAbleToInstantRespawn() && this == GetLocalPlayer() && GetObserverMode() > OBS_MODE_FREEZECAM )
	{
		if ( CSGameRules()->IsWarmupPeriod() == false )
		{
			float flTimeLeft = CSGameRules()->GetNextRespawnWave( GetTeamNumber(), nullptr ) - gpGlobals->curtime;
			if ( flTimeLeft > CSGameRules()->GetRespawnWaveMaxLength( GetTeamNumber() ) )
			{
            }
			else if ( flTimeLeft > 1.0f )
			{
				m_fImmuneToGunGameDamageTimeLast = m_fImmuneToGunGameDamageTime;
			}
			else if ( flTimeLeft > 0.75f )
			{
				m_fImmuneToGunGameDamageTimeLast = m_fImmuneToGunGameDamageTime;
			}
		}
	}

	// Otherwise buy random or get previous round's gear, depending on cl_dm_buyrandomweapons.
	if ( m_bShouldAutobuyDMWeapons )
	{
		if ( this == GetLocalPlayer() && IsAlive() && (GetTeamNumber() == TEAM_CT || GetTeamNumber() == TEAM_TERRORIST) )
		{
			if ( cl_dm_buyrandomweapons.GetBool() )
			{
				engine->ClientCmd_Unrestricted( "buyrandom" );
			}
			else
			{
				engine->ClientCmd_Unrestricted( "rebuy" );
			}

			if ( m_bIsRespawningForDMBonus )
			{

				engine->ClientCmd_Unrestricted( "drop" ); // 'drop' is overloaded for DM to respawn with bonus weapon.
			}

			m_bShouldAutobuyDMWeapons = false;
		}
	}

	//=============================================================================
	// HPE_BEGIN:
	// [dwenger] Added for auto-buy functionality
	//=============================================================================
	if (m_bShouldAutobuyNow )
	{
		if (this == GetLocalPlayer() )
		{
			bool bDoAutoBuy = true;

			// Make sure the player only has the starting equipment (USP for CT, Glock for T )
			if ( Weapon_GetSlot( WEAPON_SLOT_RIFLE ) != nullptr )
			{
				// Already has a primary weapon, so don't auto-buy
				bDoAutoBuy = false;
			}

			if (bDoAutoBuy )
			{
				engine->ClientCmd_Unrestricted("autobuy" );
			}
			else
			{
				// Test if armor should be bought
				if ( ArmorValue() < 100 )
				{
					engine->ClientCmd_Unrestricted("buy vesthelm" );
				}
			}
		}

		m_bShouldAutobuyNow = false;
	}

	//=============================================================================
	// HPE_END
	//=============================================================================

	if ( IsAlive() && ShouldDraw() )
	{
		// enable bone snapshots
		m_boneSnapshots[BONESNAPSHOT_ENTIRE_BODY].Enable();
		m_boneSnapshots[BONESNAPSHOT_UPPER_BODY].Enable();
	}
	else
	{
		m_boneSnapshots[BONESNAPSHOT_ENTIRE_BODY].Disable();
		m_boneSnapshots[BONESNAPSHOT_UPPER_BODY].Disable();
	}

	UpdateAllBulletHitModels();

	// code for following grenades
	if ( CanSeeSpectatorOnlyTools() && pLocalPlayer )
	{
		bool bHoldingGrenadeKey = IsHoldingSpecGrenadeKey();

		// if we don't have a target, but we have an old grenade target, the grenade exploded
		if ( pLocalPlayer->IsSpecFollowingGrenade() && pLocalPlayer->GetTeamNumber() == TEAM_SPECTATOR && pLocalPlayer->m_hOldGrenadeObserverTarget.Get() && 
			 (pLocalPlayer->GetObserverTarget() == nullptr || entity_cast<CBaseCSGrenadeProjectile>( pLocalPlayer->GetObserverTarget() ) ) )
		{
			CBaseCSGrenadeProjectile *pGrenade = entity_cast<CBaseCSGrenadeProjectile>( pLocalPlayer->GetObserverTarget() );
			CBaseEntity *pTarget = m_hOldGrenadeObserverTarget.Get();
			if ( pTarget )
			{
				Vector vecSpecPos = pLocalPlayer->EyePosition();
				QAngle angView;
				engine->GetViewAngles( angView );

				if ( !pGrenade )
				{
					pLocalPlayer->SetSpecWatchingGrenade( nullptr, false );
					pLocalPlayer->m_iObserverMode = pLocalPlayer->GetObserverMode();
				}

				//
// 				if ( bHoldingGrenadeKey || (pGrenade && pGrenade->GetMoveType() == MOVETYPE_NONE ) )
// 				{
// 					char commandBuffer[128];
// 					char commandB[32] = "spec_lerpto";
// 					float flLerpTime = 0.5f;
// 
// 					//Vector vecSpecPos = g_bEngineIsHLTV ? HLTVCamera()->GetCameraPosition() : pLocalPlayer->GetAbsOrigin();
// 					V_snprintf( commandBuffer, sizeof( commandBuffer ), "%s %f %f %f %f %f %d %f", commandB, vecSpecPos[0], vecSpecPos[1], vecSpecPos[2], angView[0], angView[1], pTarget->entindex(), flLerpTime );
// 
// 					engine->ClientCmd( commandBuffer );
// 				}
			}
		}

		if ( (!pLocalPlayer->GetObserverTarget() && !IsHLTV()) )
			return;

		int nTargetSpec = -1;

		if ( IsHLTV() )
		{
			if ( HLTVCamera()->GetPrimaryTarget() )
				nTargetSpec = HLTVCamera()->GetPrimaryTarget()->entindex();
		}
		else
		{
			if ( pLocalPlayer->GetObserverTarget() )
				nTargetSpec = pLocalPlayer->GetObserverTarget()->entindex();
		}

		CBasePlayer *pTarget = UTIL_PlayerByIndex( nTargetSpec );

		bool bIsFollowingGrenade = IsHLTV() ? HLTVCamera()->IsWatchingGrenade() : pLocalPlayer->m_bIsSpecFollowingGrenade;
		
		CBaseEntity *pGrenade = nullptr;
		if ( pTarget && bHoldingGrenadeKey && bIsFollowingGrenade == false )
		{
			CBaseEntity *pEnt = nullptr;
			
			float flNewest = 0;
			float flSpawnTime = 0;

			for ( CEntitySphereQuery sphere( pTarget->GetAbsOrigin(), 1024 ); ( pEnt = sphere.GetCurrentEntity() ) != nullptr; sphere.NextEntity() )
			{
				CBaseCSGrenadeProjectile* pGrenadeProjectile = entity_cast<CBaseCSGrenadeProjectile>( pEnt );
				// filter out non-tracks
				if ( pGrenadeProjectile && pGrenadeProjectile->GetThrower() && pTarget->entindex() == pGrenadeProjectile->GetThrower()->entindex() )
				{
					flSpawnTime = pGrenadeProjectile->m_flSpawnTime;
					if ( flSpawnTime > flNewest )
					{
						flNewest = flSpawnTime;
						pGrenade = pEnt;
					}
				}
			}
		}

		if ( pGrenade && bHoldingGrenadeKey )
		{
			if ( IsHLTV() )
			{
				HLTVCamera()->SetWatchingGrenade( pGrenade, bHoldingGrenadeKey );
			}
			else
			{
				pLocalPlayer->SetSpecWatchingGrenade( pGrenade, bHoldingGrenadeKey );
			}
		}
		else
		{
			// if we are currently following a grenade, but our "follow greande"
			// key isn't down, stop following

			if ( bHoldingGrenadeKey == false )
			{
				if ( IsHLTV() && bIsFollowingGrenade )
				{
					HLTVCamera()->SetWatchingGrenade( pGrenade, false );
				}
				else if ( bIsFollowingGrenade )
				{
					pLocalPlayer->SetSpecWatchingGrenade( pGrenade, false );
				}
			}
		}
	}

	m_StartOfRoundSoundEvents.Update();
}

void CCSPlayer::OnTimeJump_Impl()
{
	CBasePlayer::OnTimeJump_Impl();
	m_fNextGlowCheckUpdate = 0;
	UpdateGlows();
	ClearAllBulletHitModels();
}

bool CCSPlayer::IsHoldingSpecGrenadeKey( void )
{
	bool bHoldingGrenadeKey = false;
	int nGrenadeKey = cl_spec_follow_grenade_key.GetInt();
	if ( nGrenadeKey == 0 )
		bHoldingGrenadeKey = g_pInputSystem->IsButtonDown( KEY_LALT );
	else if ( nGrenadeKey == 1 )
		bHoldingGrenadeKey = g_pInputSystem->IsButtonDown( KEY_LSHIFT );
	else if ( nGrenadeKey == 2 )
		clientdll->IN_IsKeyDown( "in_reload", bHoldingGrenadeKey );

	int x = 1;
	if ( bHoldingGrenadeKey )
		x++;

	return bHoldingGrenadeKey;
}

void CCSPlayer::OnDataChanged_Impl( DataUpdateType_t type )
{
	BaseClass::OnDataChanged_Impl( type );

	if ( type == DATA_UPDATE_CREATED )
	{
		SetNextClientThink( CLIENT_THINK_ALWAYS );

		m_freezeCamSpotLightTexture.Init( "effects/flashlight_freezecam", TEXTURE_GROUP_OTHER, true );
	}

	CCSPlayer *player = CCSPlayer::GetLocalCSPlayer();

	if ( player == this && player->GetObserverMode() != player->m_iOldObserverMode )
	{
		bool bRespawning = false;
		bool bCompetitive = false;

		if ( CSGameRules() )
		{
			bRespawning = (State_Get() == STATE_GUNGAME_RESPAWN && IsAbleToInstantRespawn());
			if ( bRespawning )
				g_HltvReplaySystem.OnLocalPlayerRespawning();

			bCompetitive = CSGameRules()->IsPlayingAnyCompetitiveStrictRuleset();
		}

//		Commented out because new item acknowledgement will only happen in the main menu.
// 		if ( !IsAlive() && ((m_iOldObserverMode < OBS_MODE_FIXED && GetObserverMode() >= OBS_MODE_FIXED) || bRespawning) )
// 		{
// 			// Show items we've picked up when we exit freezecam, or after deathcam on suicide
// 			if ( !bCompetitive )
// 			{
// 				// Don't do this in competitive modes, instead we'll show those at the end of the match
// 				InventoryManager()->ShowItemsPickedUp();
// 			}
// 		}
	}

	if ( m_bPlayingHostageCarrySound == false && m_hCarriedHostage )
	{
		m_bPlayingHostageCarrySound = true;
		EmitSound( "Hostage.Breath" );
	}
	else if ( m_bPlayingHostageCarrySound == true && !m_hCarriedHostage )
	{
		m_bPlayingHostageCarrySound = false;
		StopSound( "Hostage.Breath" );	
	}

	if ( m_bOldIsScoped != m_bIsScoped )
	{
		m_bOldIsScoped = m_bIsScoped;
		FogControllerChanged( true );
	}

	UpdateVisibility();
}

void CCSPlayer::ValidateModelIndex_Impl( void )
{
	UpdateMinModels();
}

void CCSPlayer::SetModelPointer_Impl( const model_t *pModel )
{
	bool bModelPointerIsChanged = ( pModel != GetModel() );
	
	BaseClass::SetModelPointer_Impl( pModel );

	if ( bModelPointerIsChanged )
	{
		m_bUseNewAnimstate = ( V_stristr( modelinfo->GetModelName(GetModel()), "custom_player" ) != 0 );
		m_bAddonModelsAreOutOfDate = true; // next time we update addon models, do a complete refresh

		// apply BONE_ALWAYS_SETUP flag to certain hardcoded bone names, in case they're missing the flags in content
		CStudioHdr *pHdr = GetModelPtr();
		contract_assert( pHdr );
		if ( pHdr )
		{
			for ( int i=0; i<pHdr->numbones(); i++ )
			{
				if ( !V_stricmp( pHdr->pBone(i)->pszName(), "lh_ik_driver"	) ||
					 !V_stricmp( pHdr->pBone(i)->pszName(), "lean_root"		) ||
					 !V_stricmp( pHdr->pBone(i)->pszName(), "lfoot_lock"	) ||
					 !V_stricmp( pHdr->pBone(i)->pszName(), "rfoot_lock"	) ||
					 !V_stricmp( pHdr->pBone(i)->pszName(), "ball_l"		) ||
					 !V_stricmp( pHdr->pBone(i)->pszName(), "ball_r"		) ||
					 !V_stricmp( pHdr->pBone(i)->pszName(), "cam_driver"	) )
				{
					pHdr->setBoneFlags( i, BONE_ALWAYS_SETUP );
				}
			}
		}

	}
}

void CCSPlayer::PostDataUpdate_Impl( DataUpdateType_t updateType )
{
	// CBaseEntity assumes we're networking the entity's angles, so pretend that it
	// networked the same value we already have.
	SetNetworkAngles( GetLocalAngles() );

	BaseClass::PostDataUpdate_Impl( updateType );

	if ( updateType == DATA_UPDATE_CREATED )
	{
		if ( m_bUseNewAnimstate && m_PlayerAnimStateCSGO )
		{
			m_PlayerAnimStateCSGO->Reset();
			//m_PlayerAnimStateCSGO->Update( EyeAngles()[YAW], EyeAngles()[PITCH] );
		}
	}

	/*if ( m_nLastObserverMode != GetObserverMode() )
	{
		DevMsg( "Player %d tick %d observer mode %d\n", this->index, gpGlobals->tickcount, GetObserverMode() );
		m_nLastObserverMode = GetObserverMode();
	}*/
}

//-----------------------------------------------------------------------------
// Purpose: 
// Output : Returns true on success, false on failure.
//-----------------------------------------------------------------------------
bool CCSPlayer::Interpolate_Impl( float currentTime )
{
	if ( !BaseClass::Interpolate_Impl( currentTime ) )
		return false;

	if ( CSGameRules()->IsFreezePeriod() )
	{
		// don't interpolate players position during freeze periode
		SetAbsOrigin( GetNetworkOrigin() );
	}

	return true;
}

void CCSPlayer::PlayClientJumpSound( void )
{
	// during prediction play footstep sounds only once
	if ( prediction->InPrediction() && !prediction->IsFirstTimePredicted() )
		return;

	CLocalPlayerFilter filter;
	EmitSound( filter, entindex(), "Default.WalkJump" );
}

int	CCSPlayer::GetMaxHealth_Impl() const
{
	return 100;
}

bool CCSPlayer::ShouldInterpolate_Impl()
{
	// [msmith] Do we need to check this for split screen as well?
	// If this is the player, (or being observed by the player ) then we want to interpolate it.
	if ( this == GetLocalOrInEyeCSPlayer() )
	{
		return true;
	}

	return BaseClass::ShouldInterpolate_Impl();
}

//-----------------------------------------------------------------------------
// Purpose: Return the local player, or the player being spectated in-eye
//-----------------------------------------------------------------------------
CCSPlayer* GetLocalOrInEyeCSPlayer( void )
{
	CCSPlayer *player = CCSPlayer::GetLocalCSPlayer();

	if( player && player->GetObserverMode() == OBS_MODE_IN_EYE )
	{
		CBaseEntity *target = player->GetObserverTarget();

		if( target && target->IsPlayer() )
		{
			return ToCSPlayer( target );
		}
	}
	return player;
}

//-----------------------------------------------------------------------------
// Purpose: Return the local player, or the player being spectated
//-----------------------------------------------------------------------------
CCSPlayer* GetHudPlayer( void )
{
	CCSPlayer *player = CCSPlayer::GetLocalCSPlayer();

	if ( player && ( player->GetObserverMode() == OBS_MODE_IN_EYE || player->GetObserverMode() == OBS_MODE_CHASE ) )
	{
		CBaseEntity *target = player->GetObserverTarget();

		if( target && target->IsPlayer() )
		{
			return ToCSPlayer( target );
		}
	}
	return player;
}

// FIXME(hpe ) sb: some hackery to get split screen up and running
// CON_COMMAND( joinsplitscreen, "join split screen" )
// {
// 	char splitScreenCommand[1024] = {0};
// 
// 	ACTIVE_SPLITSCREEN_PLAYER_GUARD( 1 );
// 	V_snprintf(splitScreenCommand, sizeof( splitScreenCommand ), "jointeam 3\njoinclass\n" );
// 	//engine->ClientCmd_Unrestricted(splitScreenCommand );  // ClientCmd_Unrestricted uses in_forceuser so use ClientCmd which uses GET_ACTIVE_SPLITSCREEN_PLAYER
// 	engine->ClientCmd(splitScreenCommand );
// }

static void rangefinder( const CCommand &args );
static ConCommand rangefinder_command( side_registry(), "rangefinder", rangefinder, "rangefinder", FCVAR_CHEAT );
static void rangefinder( const CCommand &args )
{

	CBasePlayer *pPlayer = ToBasePlayer( CCSPlayer::GetLocalCSPlayer() );

	if ( !pPlayer )
		return;

	// Rangefinder
	trace_t tr;

 	Vector vecForward;
 
 	AngleVectors( pPlayer->EyeAngles(), &vecForward );

	UTIL_TraceLine( pPlayer->EyePosition(), pPlayer->EyePosition() + vecForward * MAX_COORD_RANGE, MASK_SHOT, pPlayer, COLLISION_GROUP_NONE, &tr );

	float flDist_aim = ( tr.fraction != 1.0 ) ? ( tr.startpos - tr.endpos ).Length() : 0;
	
	if ( flDist_aim )
	{
		float flDist_aim = ( tr.startpos - tr.endpos ).Length();
		float flDist_aim2D = ( tr.startpos - tr.endpos ).Length2D();
		Msg( "\nStartPos: %.4f %.4f %.4f --- EndPos: %.4f %.4f %.4f\n", tr.startpos.x, tr.startpos.y, tr.startpos.z, tr.endpos.x, tr.endpos.y, tr.endpos.z );
		Msg( "3D Distance: %.4f units --- 2D Distance: %.4f units\n", flDist_aim, flDist_aim2D );
	}
}

static constexpr auto MAX_FLASHBANG_OPACITY = 75.0f;

//-----------------------------------------------------------------------------
// Purpose: Update this client's targetid entity
//-----------------------------------------------------------------------------
ConVar clDrawTargetIDTrace( side_registry(), "clDrawTargetIDTrace", "0", FCVAR_CLIENTDLL | FCVAR_DEVELOPMENTONLY, "visualizing line trace for target ID" );
void CCSPlayer::UpdateIDTarget()
{
	ACTIVE_SPLITSCREEN_PLAYER_GUARD_ENT( this );

	// Clear old target and find a new one
	m_iIDEntIndex = 0;

	// don't show IDs if mp_playerid == 2
	if ( mp_playerid.GetInt() == 2 )
		return;

	//Check how much of a screen fade we have.
	//if it's more than 75 then we can't see what's going on so we don't display the id.
	byte color[4];
	bool blend;
	GetViewEffects()->GetFadeParams( &color[0], &color[1], &color[2], &color[3], &blend );

	if ( color[3] > MAX_FLASHBANG_OPACITY && ( IsAlive() || GetObserverMode() == OBS_MODE_IN_EYE ) )
		 return;

	trace_t tr;
	Vector vecStart, vecEnd;

	Vector forward;
	QAngle viewAngles;
	float fov;
	Vector eyePos;

	CalcPlayerView( eyePos, viewAngles, fov );

	if ( PlatformInputDevice::IsInputDeviceAPointer( g_pInputSystem->GetCurrentInputDevice() ) )
	{
		forward = GetAimDirection();
	}
	else
	{
		AngleVectors( viewAngles, &forward );
	}

	// convert to vector
	VectorMA( eyePos , 2500, forward, vecEnd );
	VectorMA( eyePos , 10,   forward, vecStart );

	#define BLUE 0,0,255
	if( clDrawTargetIDTrace.GetBool() )
	{
		DebugDrawLine( vecStart, vecEnd, BLUE, true, 60.0f );
		clDrawTargetIDTrace.SetValue( 0 );
	}

	UTIL_TraceLine( vecStart, vecEnd, MASK_VISIBLE_AND_NPCS | MASK_SOLID, GetLocalOrInEyeCSPlayer(), COLLISION_GROUP_NONE, &tr );

	vecEnd = tr.endpos + (32 * forward);

	if ( !tr.startsolid && !TraceDidHitNonWorldEntity( tr ) )
	{
		CTraceFilterSimple filter( GetLocalOrInEyeCSPlayer(), COLLISION_GROUP_NONE );

		// Check for player hitboxes extending outside their collision bounds
		const float rayExtension = 40.0f;
		UTIL_ClipTraceToPlayers(vecStart, vecEnd + forward * rayExtension, MASK_SOLID|CONTENTS_HITBOX, &filter, &tr );
	}

	if ( !tr.startsolid && TraceDidHitNonWorldEntity( tr ) )
	{
		CBaseEntity *pEntity = tr.Ent<CBaseEntity>();

		if ( pEntity && (pEntity != this ) )
		{
			if ( mp_playerid.GetInt() == 1 ) // only show team names
			{
				if ( pEntity->GetTeamNumber() != GetTeamNumber() )
				{
					return;
				}
			}

			if ( LineGoesThroughSmoke( vecStart, pEntity->WorldSpaceCenter(), 1.0f ) )
			{
				return;
			}

			// only test against hit boxes for enemy players
			if ( pEntity->GetTeamNumber() != GetTeamNumber() )
			{
				// trace again here to test hitboxes
				UTIL_TraceLine( vecStart, vecEnd, MASK_VISIBLE_AND_NPCS|CONTENTS_HITBOX, GetLocalOrInEyeCSPlayer(), COLLISION_GROUP_NONE, &tr );
				if ( (tr.surface.flags & SURF_HITBOX) == 0 )
					return;
			}

			if ( !GetIDTarget() && ( !m_iOldIDEntIndex || ( ( m_delayTargetIDTimer.GetRemainingRatio() == 0 ) && ( m_holdTargetIDTimer.GetRemainingRatio() == 0 ) ) ) )
			{
				// track when we first mouse over the target
				float flDelay = mp_playerid_delay.GetFloat();
				CCSPlayer *pPlayer = ( CCSPlayer* ) ToCSPlayer( pEntity );
				if ( pPlayer && pPlayer->IsAssassinationTarget() )
				{
					flDelay = 0; // Show assassination target names immediately
				}
				m_delayTargetIDTimer.Start( flDelay );
			}

			m_iIDEntIndex = pEntity->entindex();

			m_iOldIDEntIndex = m_iIDEntIndex;
			m_holdTargetIDTimer.Start( mp_playerid_hold.GetFloat() );
		}
	}
}

void CCSPlayer::UpdateTargetedWeapon( void )
{	
	m_iTargetedWeaponEntIndex = 0;

	Vector aimDir;
	AngleVectors( GetFinalAimAngle(), &aimDir );

	// FIXME: if you drop a weapon at a teammates' feet, you won't get the HUD prompt text because the teammate id
	// trace (which uses the bounding box of the teammate) is prioritized in the hud over the prompt to pick up the weapon.
	// Pressing USE while looking at a weapon a teammate is standing on will still swap to it, since this trace is 
	// succeeding - but you don't get the on-screen prompt. This kinda sucks during buytime, ideally the hud should
	// support drawing the teammate name AND the weapon pickup promt at the same time.

	trace_t result;
	CTraceFilterOmitPlayers traceFilter; // don't hit players with this trace
	UTIL_TraceLine( EyePosition(), EyePosition() + MAX_WEAPON_NAME_POPUP_RANGE * aimDir, MASK_SHOT, &traceFilter, &result );

	if ( TraceDidHitNonWorldEntity( result ) && result.Ent<CBaseEntity>()->IsBaseCombatWeapon() )
	{
		if ( LineGoesThroughSmoke( EyePosition(), result.Ent<CBaseEntity>()->WorldSpaceCenter(), 1.0f ) )
			return;

		//now that we have a weapon, we check to see if we are also looking at a bomb
		// setting the weaponEntIndex to the bomb prevents the hint coming up to 
		// pick up a weapon if it occupies the same space as a bomb
		if ( GetUsableHighPriorityEntity() )
			return;
		
		// Set if to point at the weapon
		m_iTargetedWeaponEntIndex = result.Ent<CBaseEntity>()->entindex();
	}
}

//-----------------------------------------------------------------------------
// Purpose: Input handling
//-----------------------------------------------------------------------------
bool CCSPlayer::CreateMove_Impl( float flInputSampleTime, CUserCmd *pCmd )
{
	// Bleh... we will wind up needing to access bones for attachments in here.
	CBaseAnimating::AutoAllowBoneAccess boneaccess( true, true );

	static QAngle angMoveAngle( 0.0f, 0.0f, 0.0f );

	bool bNoTaunt = true;
	bool bInTaunt = IsTaunting() && IsThirdPersonTaunt();
	if ( bInTaunt )
	{
		pCmd->forwardmove = 0.0f;
		pCmd->sidemove = 0.0f;
		pCmd->upmove = 0.0f;
		pCmd->weaponselect = 0;
		pCmd->buttons = 0;

		VectorCopy( angMoveAngle, pCmd->viewangles );
		bNoTaunt = false;
	}
	else
	{
		VectorCopy( pCmd->viewangles, angMoveAngle );
	}

	BaseClass::CreateMove_Impl( flInputSampleTime, pCmd );

	return bNoTaunt;
}

//-----------------------------------------------------------------------------
// Purpose: Flash this entity on the radar
//-----------------------------------------------------------------------------
bool CCSPlayer::IsInHostageRescueZone()
{
	return 	m_bInHostageRescueZone;
}

void CCSPlayer::SetBuyMenuOpen( bool bOpen ) 
{ 
	m_bIsBuyMenuOpen = bOpen;
	
	if ( bOpen == true )
		engine->ClientCmd( "open_buymenu" );
	else
		engine->ClientCmd( "close_buymenu" );
} 

CWeaponCSBase* CCSPlayer::GetActiveCSWeapon() const
{
	return static_cast< CWeaponCSBase* >( GetActiveWeapon() );
}

CWeaponCSBase* CCSPlayer::GetCSWeapon( CSWeaponID id ) const
{
	for (int i=0;i<MAX_WEAPONS;i++ ) 
	{
		CBaseCombatWeapon *weapon = GetWeapon( i );
		if ( weapon )
		{
			CWeaponCSBase *csWeapon = static_cast< CWeaponCSBase * >( weapon );
			if ( csWeapon )
			{
				if ( id == csWeapon->GetCSWeaponID() )
				{
					return csWeapon;
				}
			}
		}
	}

	return nullptr;
}

//REMOVEME
/*
void CCSPlayer::SetFireAnimation( PLAYER_ANIM playerAnim )
{
	Activity idealActivity = ACT_WALK;

	// Figure out stuff about the current state.
	float speed = GetAbsVelocity().Length2D();
	bool isMoving = ( speed != 0.0f ) ? true : false;
	bool isDucked = ( GetFlags() & FL_DUCKING ) ? true : false;
	bool isStillJumping = false; //!( GetFlags() & FL_ONGROUND );
	bool isRunning = false;

	if ( speed > ARBITRARY_RUN_SPEED )
	{
		isRunning = true;
	}

	// Now figure out what to do based on the current state and the new state.
	switch ( playerAnim )
	{
	default:
	case PLAYER_RELOAD:
	case PLAYER_ATTACK1:
	case PLAYER_IDLE:
	case PLAYER_WALK:
		// Are we still jumping?
		// If so, keep playing the jump animation.
		if ( !isStillJumping )
		{
			idealActivity = ACT_WALK;

			if ( isDucked )
			{
				idealActivity = !isMoving ? ACT_CROUCHIDLE : ACT_RUN_CROUCH;
			}
			else
			{
				if ( isRunning )
				{
					idealActivity = ACT_RUN;
				}
				else
				{
					idealActivity = isMoving ? ACT_WALK : ACT_IDLE;
				}
			}

			// Allow body yaw to override for standing and turning in place
			idealActivity = m_PlayerAnimState.BodyYawTranslateActivity( idealActivity );
		}
		break;

	case PLAYER_JUMP:
		idealActivity = ACT_HOP;
		break;

	case PLAYER_DIE:
		// Uses Ragdoll now???
		idealActivity = ACT_DIESIMPLE;
		break;

	// FIXME:  Use overlays for reload, start/leave aiming, attacking
	case PLAYER_START_AIMING:
	case PLAYER_LEAVE_AIMING:
		idealActivity = ACT_WALK;
		break;
	}
	
	CWeaponCSBase *pWeapon = GetActiveCSWeapon();
				
	if ( pWeapon )
	{
		Activity aWeaponActivity = idealActivity;

		if ( playerAnim == PLAYER_ATTACK1 )
		{
			switch ( idealActivity )
			{
				case ACT_WALK:
				default:
					aWeaponActivity = ACT_PLAYER_WALK_FIRE;
					break;
				case ACT_RUN:
					aWeaponActivity = ACT_PLAYER_RUN_FIRE;
					break;
				case ACT_IDLE:
					aWeaponActivity = ACT_PLAYER_IDLE_FIRE;
					break;
				case ACT_CROUCHIDLE:
					aWeaponActivity = ACT_PLAYER_CROUCH_FIRE;
					break;
				case ACT_RUN_CROUCH:
					aWeaponActivity = ACT_PLAYER_CROUCH_WALK_FIRE;
					break;
			}
		}

		m_PlayerAnimState.SetWeaponLayerSequence( pWeapon->GetPlayerAnimationExtension(), aWeaponActivity );
	}
}
*/

ShadowType_t CCSPlayer::ShadowCastType_Impl( void ) 
{
	if ( !IsVisible() )
		 return SHADOWS_NONE;

	return SHADOWS_RENDER_TO_TEXTURE_DYNAMIC;
}

//-----------------------------------------------------------------------------
// Purpose: Returns whether or not we can switch to the given weapon.
// Input  : pWeapon - 
//-----------------------------------------------------------------------------
bool CCSPlayer::Weapon_CanSwitchTo_Impl( CBaseCombatWeapon *pWeapon )
{
	if ( !pWeapon->CanDeploy() )
		return false;
	
	if ( GetActiveWeapon() )
	{
		if ( !GetActiveWeapon()->CanHolster() )
			return false;
	}

	return true;
}

ConVar clTaserShakeFreqMin( side_registry(), "clTaserShakeFreqMin", "0.2", 0, "how often the shake is applied (min time)" );
ConVar clTaserShakeFreqMax( side_registry(), "clTaserShakeFreqMax", "0.7", 0, "how often the shake is applied (max time)" );

ConVar clTaserShakeTimeTotal( side_registry(), "clTaserShakeTimeTotal", "7.0", 0, "time the taser shake is applied." );

void CCSPlayer::HandleTaserAnimation()
{
	if ( m_bClientSideRagdoll && m_bKilledByTaser )
	{
		if ( m_nextTaserShakeTime < gpGlobals->curtime )
		{
			// we're ready to apply a taser force
			CCSRagdoll *pRagdoll = (CCSRagdoll* )m_hRagdoll.Get();
			if ( pRagdoll )
			{
				pRagdoll->ApplyRandomTaserForce();
			}

			if ( m_firstTaserShakeTime == 0.0f )
			{
				m_firstTaserShakeTime = gpGlobals->curtime;
				EmitSound("Player.DeathTaser" ); // play death audio here
			}

			if ( m_firstTaserShakeTime + clTaserShakeTimeTotal.GetFloat() < gpGlobals->curtime )
			{
				// we've waited more than clTaserShakeTimeTotal since our first shake so we're done with the taze effect...  AKA: "DON'T TAZE ME BRO"
				m_bKilledByTaser = false;
				m_firstTaserShakeTime = 0.0f;
			}
			else
			{
				// set the timer for our next shake
				m_nextTaserShakeTime = gpGlobals->curtime + RandomFloat( clTaserShakeFreqMin.GetFloat(), clTaserShakeFreqMax.GetFloat() );
			}
		}
	}
}

void CCSPlayer::UpdateClientSideAnimation_Impl()
{
	if ( m_bUseNewAnimstate )
	{
		m_PlayerAnimStateCSGO->Update( EyeAngles()[YAW], EyeAngles()[PITCH] );
	}
	else
	{

		// We do this in a different order than the base class.
		// We need our cycle to be valid for when we call the playeranimstate update code, 
		// or else it'll synchronize the upper body anims with the wrong cycle.
		
		if ( GetSequence() != -1 )
		{
			// move frame forward
			FrameAdvance( 0.0f ); // 0 means to use the time we last advanced instead of a constant
		}

		if ( CBasePlayer::IsLocalPlayer( this ) )
			m_PlayerAnimState->Update( EyeAngles()[YAW], EyeAngles()[PITCH] );
		else
			m_PlayerAnimState->Update( m_angEyeAngles[YAW], m_angEyeAngles[PITCH] );
	}
		
	if ( GetSequence() != -1 )
	{
		// latch old values
		OnLatchInterpolatedVariables( LATCH_ANIMATION_VAR );
	}

	if ( m_bKilledByTaser )
	{
		HandleTaserAnimation();
	}

	// We only update the view model for the local player.
	if ( IsLocalPlayer( this ) )
	{
		CWeaponCSBase *pWeapon = GetActiveCSWeapon();
		if ( pWeapon )
		{
			CBaseViewModel *pViewModel = static_cast<CBaseViewModel *>( GetViewModel( pWeapon->m_nViewModelIndex ) );
			if ( pViewModel )
			{
				pViewModel->UpdateAllViewmodelAddons();
			}
		}
		else
		{
			//We have a null weapon so remove the add ons for all the view models for this player.
			for ( int i=0; i<MAX_VIEWMODELS; ++i )
			{
				CBaseViewModel *pViewModel = static_cast<CBaseViewModel *>( GetViewModel( i ) );
				if ( pViewModel )
				{
					pViewModel->RemoveViewmodelArmModels();
					pViewModel->RemoveViewmodelLabel();
					pViewModel->RemoveViewmodelStatTrak();
					pViewModel->RemoveViewmodelStickers();
				}
			}
		}
	}
}

float g_flMuzzleFlashScale=1;

void CCSPlayer::ProcessMuzzleFlashEvent_Impl()
{
	CWeaponCSBase *pWeapon = GetActiveCSWeapon();

	if ( !pWeapon )
		return;

	int splitScreenRenderFlags = 0x0;
	FOR_EACH_VALID_SPLITSCREEN_PLAYER( hh )
	{
		ACTIVE_SPLITSCREEN_PLAYER_GUARD( hh );
		CBasePlayer *pLocalPlayer = CBasePlayer::GetLocalPlayer();

		// We don't want to show third person muzzle flash effects for this player if the splitscreen viewer is looking at this player in first person mode.
		bool viewingInFirstPersonMode = ( pLocalPlayer == this && !pLocalPlayer->ShouldDraw() ) ||
										( pLocalPlayer && pLocalPlayer->GetObserverTarget() == this && pLocalPlayer->GetObserverMode() == OBS_MODE_IN_EYE && !pLocalPlayer->IsInObserverInterpolation() );

		if ( !viewingInFirstPersonMode )
		{
			splitScreenRenderFlags |= (0x1 << hh );
		}
	}

	// Don't draw the effects if this third person weapon is not drawing in any screen.
	if ( 0 == splitScreenRenderFlags )
	{
		return;
	}
	else if ( splitScreenRenderFlags >= 3 )
	{
		// Seen by both split screen players 1 and 2 so use -1 for visible to all split screen players.
		splitScreenRenderFlags = -1;
	}
	else
	{
		splitScreenRenderFlags -= 1;
	}

	// Muzzle Flash Effect.
	int iAttachmentIndex = pWeapon->GetMuzzleAttachmentIndex_3rdPerson();
	const char* pszEffect = pWeapon->GetMuzzleFlashEffectName_3rdPerson();
	CBaseWeaponWorldModel *pWeaponWorldModel = pWeapon->GetWeaponWorldModel();

	if ( !pWeaponWorldModel )
		return;

	if ( pszEffect && V_strlen(pszEffect ) > 0 && iAttachmentIndex >= 0 && pWeaponWorldModel && pWeaponWorldModel->ShouldDraw() && pWeaponWorldModel->IsVisible() && !pWeaponWorldModel->HasDormantOwner() )
	{
		pWeaponWorldModel->GetAttachment( iAttachmentIndex, m_vecLastMuzzleFlashPos, m_angLastMuzzleFlashAngle );
		DispatchParticleEffect( pszEffect, PATTACH_POINT_FOLLOW, pWeaponWorldModel, iAttachmentIndex, false, splitScreenRenderFlags );
	}

	// Brass Eject Effect.
	iAttachmentIndex = pWeapon->GetEjectBrassAttachmentIndex_3rdPerson();
	pszEffect = pWeapon->GetEjectBrassEffectName();
	if ( pszEffect && V_strlen(pszEffect ) > 0 && iAttachmentIndex >= 0 && pWeaponWorldModel && pWeaponWorldModel->ShouldDraw() && pWeaponWorldModel->IsVisible() && !pWeaponWorldModel->HasDormantOwner() )
	{
		DispatchParticleEffect( pszEffect, PATTACH_POINT_FOLLOW, pWeaponWorldModel, iAttachmentIndex, false, splitScreenRenderFlags );
	}
}

const QAngle& CCSPlayer::EyeAngles_Impl()
{
	if ( IsLocalPlayer( this ) && !g_nKillCamMode && !g_bEngineIsHLTV )
	{
		return BaseClass::EyeAngles_Impl();
	}
	else
	{
		return m_angEyeAngles;
	}
}

bool CCSPlayer::ShouldDraw_Impl( void )
{
	// If we're dead, our ragdoll will be drawn for us instead.
	if ( !IsAlive() )
		return false;

	if( GetTeamNumber() == TEAM_SPECTATOR )
		return false;

	if( IsLocalPlayer( this ) )
	{
		if ( IsRagdoll() )
			return true;

		return ShouldDrawLocalPlayer();
	}

	CBasePlayer *pLocalPlayer = CBasePlayer::GetLocalPlayer();

	// keep drawing players we're observing with the interpolating spectator camera
	if ( pLocalPlayer && pLocalPlayer->GetObserverInterpState() == OBSERVER_INTERP_TRAVELING )
	{
		return true;
	}

	// don't draw players we're observing in first-person
	if ( pLocalPlayer && pLocalPlayer->GetObserverTarget() == ToBasePlayer(this) && pLocalPlayer->GetObserverMode() == OBS_MODE_IN_EYE )
	{
		return false;
	}

	return BaseClass::ShouldDraw_Impl();
}

inline const Vector APPROX_CENTER_PLAYER = Vector(0,0,50);

bool CCSPlayer::GetAttachment_Impl( int number, matrix3x4_t &matrix )
{
	if ( IsAnimLODflagSet(ANIMLODFLAG_OUTSIDEVIEWFRUSTUM) || IsDormant() )
	{
		MatrixCopy( EntityToWorldTransform(), matrix );
		matrix.SetOrigin( matrix.GetOrigin() + APPROX_CENTER_PLAYER );
		return true;
	}

	return BaseClass::GetAttachment_Impl( number, matrix );
}

bool CCSPlayer::GetAttachment_Impl( int number, Vector &origin )
{
	if ( IsAnimLODflagSet(ANIMLODFLAG_OUTSIDEVIEWFRUSTUM) || IsDormant() )
	{
		origin = GetAbsOrigin() + APPROX_CENTER_PLAYER;
		return true;
	}
	return BaseClass::GetAttachment_Impl( number, origin );
}

bool CCSPlayer::GetAttachment_Impl( int number, Vector &origin, QAngle &angles )
{
	if ( IsAnimLODflagSet(ANIMLODFLAG_OUTSIDEVIEWFRUSTUM) || IsDormant() )
	{
		origin = GetAbsOrigin() + APPROX_CENTER_PLAYER;
		angles = GetAbsAngles();
		return true;
	}
	return BaseClass::GetAttachment_Impl( number, origin, angles );
}

//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
#ifdef DEBUG
ConVar cl_animlod_dotproduct( side_registry(), "cl_animlod_dotproduct", "0.3" );
#define animlod_dotproduct cl_animlod_dotproduct.GetFloat()
#else
#define animlod_dotproduct 0.3
#endif
void CCSPlayer::ReevauluateAnimLOD( int boneMask )
{
	
	if ( !engine->IsHLTV() && gpGlobals->framecount != m_nComputedLODframe )
	{
		m_nCustomBlendingRuleMask = -1;

		bool bFirstSetup = ( m_nComputedLODframe == 0 );

		m_nComputedLODframe = gpGlobals->framecount;

		// save off the old flags before we reset and recompute the new ones, so we have a one-step record of change
		m_nAnimLODflagsOld = m_nAnimLODflags;

		ClearAnimLODflags();

		if ( !bFirstSetup )
		{
			if ( !IsVisible() || IsDormant() || (IsLocalPlayer( this ) && !CBasePlayer::ShouldDrawLocalPlayer()) || !ShouldDraw() )
			{
				// always do cheap bone setup for an invisible local player
				SetAnimLODflag( ANIMLODFLAG_INVISIBLELOCALPLAYER );
			}
			else
			{

				// is this player being interpolated towards by an observer camera?
				CBasePlayer *pLocalPlayer = CBasePlayer::GetLocalPlayer();
				bool bTargetOfInterpolatingObsCam = ( pLocalPlayer && pLocalPlayer->GetObserverMode() == OBS_MODE_IN_EYE && 
					pLocalPlayer->GetObserverTarget() == ToBasePlayer(this) && 
					pLocalPlayer->GetObserverInterpState() != OBSERVER_INTERP_NONE );

				if ( !bTargetOfInterpolatingObsCam )
				{
					// if this player is behind the camera and beyond a certain distance, perform only cheap and simple bone setup.
					Vector vecEyeToPlayer = EyePosition() - MainViewOrigin(GET_ACTIVE_SPLITSCREEN_SLOT());
					m_flDistanceFromCamera = vecEyeToPlayer.Length();

					if ( m_flDistanceFromCamera > 400.0f )
					{
						SetAnimLODflag( ANIMLODFLAG_DISTANT );

						Vector vecEyeDir = MainViewForward(GET_ACTIVE_SPLITSCREEN_SLOT());
						float flEyeDirToPlayerDirDot = DotProduct( vecEyeToPlayer.Normalized(), vecEyeDir.Normalized() );

						if ( flEyeDirToPlayerDirDot < animlod_dotproduct )
						{
							SetAnimLODflag( ANIMLODFLAG_OUTSIDEVIEWFRUSTUM );
						}
					}
				}
			}
		}

		// weapon world model mimics player's anim lod flags
		CBaseCombatWeapon *pWeapon = GetActiveWeapon();
		if ( pWeapon )
		{
			CBaseWeaponWorldModel *pWeaponWorldModel = pWeapon->m_hWeaponWorldModel.Get();
			if ( pWeaponWorldModel )
			{
				pWeaponWorldModel->m_nAnimLODflags = m_nAnimLODflags;
				pWeaponWorldModel->m_nAnimLODflagsOld = m_nAnimLODflagsOld;
			}
		}

		bool bCrossedDistanceThreshold = ((m_nAnimLODflags & ANIMLODFLAG_DISTANT) != 0) != ((m_nAnimLODflagsOld & ANIMLODFLAG_DISTANT) != 0);

		// unless this is the first setup or the lod state is changing this frame, use a much more conservative bone mask for distant lod
		if ( !bFirstSetup && IsAnimLODflagSet( ANIMLODFLAG_DISTANT ) && !bCrossedDistanceThreshold )
		{
			m_nCustomBlendingRuleMask = (BONE_USED_BY_ATTACHMENT | BONE_USED_BY_HITBOX);
		}

		// if the player has just become awake (no longer dormant) then we should set up all the bones (treat it like a first setup)
		if ( bFirstSetup || (IsDormant() && !(m_nAnimLODflagsOld & ANIMLODFLAG_DORMANT)) )
		{
			m_nCustomBlendingRuleMask = -1;
		}

		//if ( bCrossedDistanceThreshold )
		//{
		//	if ( IsAnimLODflagSet( ANIMLODFLAG_DISTANT ) )
		//	{
		//		debugoverlay->AddTextOverlay( GetAbsOrigin(), 5, "Distant" );
		//	}
		//	else
		//	{
		//		debugoverlay->AddTextOverlay( GetAbsOrigin(), 5, "Closer" );
		//	}
		//}
		//
		//bool bEnteredFrustum = ((m_nAnimLODflags & ANIMLODFLAG_OUTSIDEVIEWFRUSTUM) != 0) != ((m_nAnimLODflagsOld & ANIMLODFLAG_OUTSIDEVIEWFRUSTUM) != 0);
		//
		//if ( bEnteredFrustum )
		//{
		//	if ( !IsAnimLODflagSet( ANIMLODFLAG_OUTSIDEVIEWFRUSTUM ) )
		//	{
		//		debugoverlay->AddTextOverlay( GetAbsOrigin(), 2, "Enter frustum" );
		//	}
		//}

	}

	//	// player models don't have explicit levels of vertex lod - yet. This is how vert lod would be masked:
	//	studiohwdata_t *pHardwareData = g_pMDLCache->GetHardwareData( modelinfo->GetCacheHandle( GetModel() ) );
	//	int nHighLod = std::max( pHardwareData->m_RootLOD, pHardwareData->m_NumLODs - 1 );
	//	m_nCustomBlendingRuleMask ... BONE_USED_BY_VERTEX_AT_LOD(nHighLod);
}

bool CCSPlayer::SetupBones_Impl( matrix3x4a_t *pBoneToWorldOut, int nMaxBones, int boneMask, float currentTime )
{
	ReevauluateAnimLOD( boneMask );

	return BaseClass::SetupBones_Impl( pBoneToWorldOut, nMaxBones, boneMask, currentTime );
}

void CCSPlayer::AccumulateLayers_Impl( IBoneSetup &boneSetup, BoneVector pos[], BoneQuaternion q[], float currentTime )
{
	if ( !engine->IsHLTV() && IsAnimLODflagSet( ANIMLODFLAG_DORMANT | ANIMLODFLAG_OUTSIDEVIEWFRUSTUM ) )
		return;

	CBaseCombatWeapon *pWeapon = GetActiveWeapon();
	CBaseWeaponWorldModel *pWeaponWorldModel = nullptr;
	if ( pWeapon )
		pWeaponWorldModel = pWeapon->m_hWeaponWorldModel.Get();

	if ( pWeapon && pWeaponWorldModel && m_bUseNewAnimstate && m_PlayerAnimStateCSGO )
	{
		m_PlayerAnimStateCSGO->OnClientWeaponChange( GetActiveCSWeapon() );

		//pre-bone-setup snapshot capture to grab bones before a deleted weapon pops the pose

		int oldReadableBones = m_BoneAccessor.GetReadableBones();
		m_BoneAccessor.SetReadableBones( BONE_USED_BY_ANYTHING );

		m_boneSnapshots[BONESNAPSHOT_ENTIRE_BODY].UpdateReadOnly();
		m_boneSnapshots[BONESNAPSHOT_UPPER_BODY].UpdateReadOnly();

		m_BoneAccessor.SetReadableBones( oldReadableBones );
		
		AccumulateInterleavedDispatchedLayers( pWeaponWorldModel, boneSetup, pos, q, currentTime, GetLocalOrInEyeCSPlayer() == this );
		return;
	}

	BaseClass::AccumulateLayers_Impl( boneSetup, pos, q, currentTime );
}

void CCSPlayer::NotifyOnLayerChangeSequence_Impl( const CAnimationLayer* pLayer, const int nNewSequence )
{
	if ( pLayer && m_bUseNewAnimstate && m_PlayerAnimStateCSGO )
	{
		m_PlayerAnimStateCSGO->NotifyOnLayerChangeSequence( pLayer, nNewSequence );
	}
}

void CCSPlayer::NotifyOnLayerChangeWeight_Impl( const CAnimationLayer* pLayer, const float flNewWeight )
{
	if ( pLayer && m_bUseNewAnimstate && m_PlayerAnimStateCSGO )
	{
		m_PlayerAnimStateCSGO->NotifyOnLayerChangeWeight( pLayer, flNewWeight );
	}
}

void CCSPlayer::NotifyOnLayerChangeCycle_Impl( const CAnimationLayer* pLayer, const float flNewCycle )
{
	if ( pLayer && m_bUseNewAnimstate && m_PlayerAnimStateCSGO )
	{
		m_PlayerAnimStateCSGO->NotifyOnLayerChangeCycle( pLayer, flNewCycle );
	}
}

//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------

void CCSPlayer::DoAnimStateEvent( PlayerAnimEvent_t evt )
{
	m_PlayerAnimState->DoAnimationEvent( evt );
}

void CBoneSnapshot::Update( CBaseAnimating* pEnt, bool bReadOnly )
{
	if ( m_flWeight > 0 )
		m_flWeight = clamp( smoothstep_bounds( m_flDecayEndTime, m_flDecayStartTime, gpGlobals->curtime ), 0, 1 );

	// if the last known bonesetup occurred too long ago, it doesn't make sense to capture a snapshot of severely outdated or possibly uninitialized bones.
	if ( !IsBoneSetupTimeIndexRecent() || !pEnt )
		return;

	if ( pEnt != m_pEnt )
	{
		Init( pEnt );
		return;
	}

	if ( !m_bEnabled || m_pEnt->Teleported() || m_pEnt->IsEffectActive(EF_NOINTERP) )
	{
		AbandonAnyPending();
		return;
	}

	CCSPlayer* pPlayer = ToCSPlayer( m_pEnt );
	if ( pPlayer && ( pPlayer->IsAnimLODflagSet(ANIMLODFLAG_INVISIBLELOCALPLAYER|ANIMLODFLAG_DORMANT|ANIMLODFLAG_OUTSIDEVIEWFRUSTUM) || (gpGlobals->curtime - pPlayer->m_flLastSpawnTimeIndex) <= 0.5f ) )
	{
		AbandonAnyPending();
		return;
	}

	if ( !m_bWeightlistInitialized )
		InitWeightList();

	if ( !bReadOnly && m_flWeight > 0 )
		PlaybackSnapshot();

	if ( IsCapturePending() )
		CaptureSnapshot();
}

void CBoneSnapshot::CaptureSnapshot( void )
{
	if ( !m_bCapturePending || !m_pEnt || !m_pEnt->IsVisible() )
		return;

	CStudioHdr *pHdr = m_pEnt->GetModelPtr();
	if ( !pHdr )
		return;

	const studiohdr_t *pRenderHdr = pHdr->GetRenderHdr();
	if ( pRenderHdr )
	{
		if ( m_nStudioRenderHdrId == -1 )
		{
			m_nStudioRenderHdrId = pRenderHdr->id;
		}
		else if ( m_nStudioRenderHdrId != pRenderHdr->id )
		{
			// render hdr id changed underneath us, likely a model swap
			Init( m_pEnt );
			return;
		}
	}

	matrix3x4_t matPlayer;
	AngleMatrix( m_pEnt->GetRenderAngles(), m_pEnt->GetRenderOrigin(), matPlayer );
	matrix3x4_t matPlayerInv = matPlayer.InverseTR();

	for (int i = 0; i < pHdr->numbones(); ++i)
	{
		if ( m_Weightlist[i] <= 0 )
			continue;

		ConcatTransforms( matPlayerInv, m_pEnt->GetBone(i), m_Cache[i] );
	}

	for ( CBoneSnapshot *pSubordinateSnapshot : m_vecSubordinateSnapshots )
	{
		if ( pSubordinateSnapshot )
			pSubordinateSnapshot->AbandonAnyPending();
	}

	m_vecWorldCapturePos = matPlayer.GetOrigin();

	m_flWeight = 1;

	m_bCapturePending = false;
}

void CBoneSnapshot::PlaybackSnapshot( void )
{
	if ( !m_pEnt )
		return;

	CStudioHdr *pHdr = m_pEnt->GetModelPtr();
	if ( !pHdr || !m_pEnt->IsVisible() || m_flWeight <= 0 )
		return;

	matrix3x4_t matPlayer;
	AngleMatrix( m_pEnt->GetRenderAngles(), m_pEnt->GetRenderOrigin(), matPlayer );

	float flFailsafeDistance = matPlayer.GetOrigin().DistToSqr( m_vecWorldCapturePos );
	m_flWeight = std::min( m_flWeight, RemapValClamped( flFailsafeDistance, 484.0f, 1296.0f, 1.0f, 0.0f ) );

	if ( m_flWeight <= 0 )
		return;

	for (int i = 0; i < pHdr->numbones(); ++i) 
	{
		if ( m_Weightlist[i] <= 0 )
			continue;

		float flWeightedElement = m_flWeight * m_Weightlist[i];

		matrix3x4_t matCurrent = m_pEnt->GetBone(i);
		matrix3x4_t matCached = ConcatTransforms( matPlayer, m_Cache[i] );

		Vector posCurrent = matCurrent.GetOrigin();
		Vector posCached = matCached.GetOrigin();

		if ( posCurrent.DistToSqr( posCached ) > 5000 )
		{
//#ifdef DEBUG
//			AssertMsgOnce( false, "Warning: Bonesnapshot lerp distance is too large.\n" );
//#endif
			break;
		}

		Quaternion qCurrent;
		MatrixQuaternion( matCurrent, qCurrent );

		Quaternion qCached;
		MatrixQuaternion( matCached, qCached );

		Quaternion qLerpOutput;
		QuaternionSlerp( qCurrent, qCached, flWeightedElement, qLerpOutput );
		
		Vector posLerpOutput = Lerp( flWeightedElement, posCurrent, posCached );

		AngleMatrix( RadianEuler( qLerpOutput ), posLerpOutput, m_pEnt->GetBoneForWrite(i) );
	}
}

void CBoneSnapshot::InitWeightList( void )
{
	if ( !m_pEnt )
		return;

	const model_t *pModel = m_pEnt->GetModel();
	if ( !pModel )
		return;

	KeyValues *pModelKV = modelinfo->GetModelKeyValues( pModel );
	if ( !pModelKV )
		return;

	pModelKV = pModelKV->FindKey( m_szWeightlistName );
	if ( !pModelKV )
		return;

	for ( int i=0; i<MAXSTUDIOBONES; i++ )
		m_Weightlist[i] = 1;

	for ( KeyValues *pBoneWeightKV = pModelKV->GetFirstSubKey(); pBoneWeightKV != nullptr; pBoneWeightKV = pBoneWeightKV->GetNextKey() )
	{
		int nBoneIdx = m_pEnt->LookupBone( pBoneWeightKV->GetName() );
		if ( nBoneIdx >= 0 && nBoneIdx < MAXSTUDIOBONES )
		{
			m_Weightlist[ nBoneIdx ] = pBoneWeightKV->GetFloat();
			//DevMsg( "Populating weightlist bone: %s (index %i) -> [%f]\n", pBoneWeightKV->GetName(), nBoneIdx, m_Weightlist[ nBoneIdx ] );
		}
	}

	m_bWeightlistInitialized = true;
}

bool CCSPlayer::IsAnyBoneSnapshotPending( void )
{
	return ( m_boneSnapshots[BONESNAPSHOT_UPPER_BODY].IsCapturePending() || m_boneSnapshots[BONESNAPSHOT_ENTIRE_BODY].IsCapturePending() );
}

static constexpr auto CS_ARM_HYPEREXTENSION_LIM = 22.0f;
static constexpr auto CS_ARM_HYPEREXTENSION_LIM_SQR = 484.0f;
static constexpr auto cl_player_toe_length = 4.5;
void CCSPlayer::DoExtraBoneProcessing_Impl( CStudioHdr *pStudioHdr, BoneVector pos[], BoneQuaternion q[], matrix3x4a_t boneToWorld[], CBoneBitList &boneComputed, CIKContext *pIKContext )
{
	if ( !m_bUseNewAnimstate || !m_PlayerAnimStateCSGO || IsAnimLODflagSet(ANIMLODFLAG_DORMANT|ANIMLODFLAG_INVISIBLELOCALPLAYER|ANIMLODFLAG_OUTSIDEVIEWFRUSTUM) )
		return;
	
	if ( !IsVisible() || (IsLocalPlayer( this ) && !CBasePlayer::ShouldDrawLocalPlayer()) || !ShouldDraw() )
		return;

	mstudioikchain_t *pLeftFootChain = nullptr;
	mstudioikchain_t *pRightFootChain = nullptr;
	mstudioikchain_t *pLeftArmChain = nullptr;

	int nLeftFootBoneIndex = LookupBone( "ankle_L" );
	int nRightFootBoneIndex = LookupBone( "ankle_R" );
	int nLeftHandBoneIndex = LookupBone( "hand_L" );

	contract_assert( nLeftFootBoneIndex != -1 && nRightFootBoneIndex != -1 && nLeftHandBoneIndex != -1 );

	for( int i = 0; i < pStudioHdr->numikchains(); i++ )
	{
		mstudioikchain_t *pchain = pStudioHdr->pIKChain( i );
		if ( nLeftFootBoneIndex == pchain->pLink( 2 )->bone )
		{
			pLeftFootChain = pchain;
		}
		else if ( nRightFootBoneIndex == pchain->pLink( 2 )->bone )
		{
			pRightFootChain = pchain;
		}
		else if ( nLeftHandBoneIndex == pchain->pLink( 2 )->bone )
		{
			pLeftArmChain = pchain;
		}

		if ( pLeftFootChain && pRightFootChain && pLeftArmChain )
			break;
	}
	
	contract_assert( pLeftFootChain && pRightFootChain );
	
	Vector vecAnimatedLeftFootPos = boneToWorld[nLeftFootBoneIndex].GetOrigin();
	Vector vecAnimatedRightFootPos = boneToWorld[nRightFootBoneIndex].GetOrigin();

	m_PlayerAnimStateCSGO->DoProceduralFootPlant( boneToWorld, pLeftFootChain, pRightFootChain, pos );
	
	// hack - keep the toes above the ground
	if ( (GetFlags() & FL_ONGROUND) && (GetMoveType() == MOVETYPE_WALK) )
	{
		float flZMaxToe = GetAbsOrigin().z + 0.75f;

		int nLeftToeBoneIndex = LookupBone( "ball_L" );
		int nRightToeBoneIndex = LookupBone( "ball_R" );

		if ( nLeftToeBoneIndex > 0 )
		{
			// need to build an extended toe position
			Vector vecToeLeft = boneToWorld[nLeftFootBoneIndex].TransformVector( pos[nLeftToeBoneIndex] );
			Vector vecForward;
			MatrixGetColumn( boneToWorld[nLeftToeBoneIndex], 0, vecForward );
			vecToeLeft += vecForward * cl_player_toe_length;
			if ( vecToeLeft.z < flZMaxToe )
			{
				boneToWorld[nLeftFootBoneIndex][2][3] += (flZMaxToe - vecToeLeft.z);
			}
		}

		if ( nRightToeBoneIndex > 0 )
		{
			Vector vecToeRight = boneToWorld[nRightFootBoneIndex].TransformVector( pos[nRightToeBoneIndex] );
			Vector vecForward;
			MatrixGetColumn( boneToWorld[nRightToeBoneIndex], 0, vecForward );
			vecToeRight -= vecForward * cl_player_toe_length; // right toe bone is backwards...
			if ( vecToeRight.z < flZMaxToe )
			{
				boneToWorld[nRightFootBoneIndex][2][3] += (flZMaxToe - vecToeRight.z);
			}
		}
	}

	Vector vecLeftFootPos = boneToWorld[nLeftFootBoneIndex].GetOrigin();
	Vector vecRightFootPos = boneToWorld[nRightFootBoneIndex].GetOrigin();

	boneToWorld[nLeftFootBoneIndex].SetOrigin( vecAnimatedLeftFootPos );
	boneToWorld[nRightFootBoneIndex].SetOrigin( vecAnimatedRightFootPos );

	Studio_SolveIK( pLeftFootChain->pLink( 0 )->bone, pLeftFootChain->pLink( 1 )->bone, nLeftFootBoneIndex, vecLeftFootPos, boneToWorld );
	Studio_SolveIK( pRightFootChain->pLink( 0 )->bone, pRightFootChain->pLink( 1 )->bone, nRightFootBoneIndex, vecRightFootPos, boneToWorld );

	int nLeftHandIkBoneDriver = LookupBone( "lh_ik_driver" );
	if ( nLeftHandIkBoneDriver > 0 && pos[nLeftHandIkBoneDriver].x > 0 )
	{
		MDLCACHE_CRITICAL_SECTION();

		int nRightHandWepBoneIndex = LookupBone( "weapon_hand_R" );
		if ( nRightHandWepBoneIndex > 0 )
		{
			// early out if the bone isn't in the ikcontext mask
			CStudioHdr *pPlayerHdr = GetModelPtr();
			if ( !(pPlayerHdr->boneFlags( nRightHandWepBoneIndex ) & pIKContext->GetBoneMask()) )
				return;

			CBaseCombatWeapon *pWeapon = GetActiveWeapon();
			if ( pWeapon )
			{
				CBaseWeaponWorldModel *pWeaponWorldModel = pWeapon->m_hWeaponWorldModel.Get();
				if ( pWeaponWorldModel && pWeaponWorldModel->IsVisible() && pWeaponWorldModel->GetLeftHandAttachBoneIndex() != -1 )
				{
					int nWepAttach = pWeaponWorldModel->GetLeftHandAttachBoneIndex();
					if ( nWepAttach > -1 )
					{
						// make sure the left hand attach bone is marked for setup
						CStudioHdr *pHdr = pWeaponWorldModel->GetModelPtr();
						if ( !( pHdr->boneFlags(nWepAttach) & BONE_ALWAYS_SETUP ) )
							pHdr->setBoneFlags( nWepAttach, BONE_ALWAYS_SETUP );

						if ( pHdr->boneParent( nWepAttach ) != -1 && pWeaponWorldModel->isBoneAvailableForRead(nWepAttach) )
						{
							pIKContext->BuildBoneChain( pos, q, nRightHandWepBoneIndex, boneToWorld, boneComputed );

							// Turns out the weapon hand attachment bone is sometimes expected to independently animate.
							// hack: derive the local position offset from cached bones, since otherwise the weapon (a child of the 
							// player) will try and set up the player before itself, then place itself in the wrong spot relative to
							// the player that's in the position we're setting up NOW
							Vector vecRelTarget;
							int nParent = pHdr->pBone(nWepAttach)->parent;
							if ( nParent != -1 )
							{
								matrix3x4_t matAttach;
								pWeaponWorldModel->GetCachedBoneMatrix( nWepAttach, matAttach );
								
								matrix3x4_t matAttachParent;
								pWeaponWorldModel->GetCachedBoneMatrix( nParent, matAttachParent );

								matrix3x4_t matRel = ConcatTransforms( matAttachParent.InverseTR(), matAttach );
								vecRelTarget = matRel.GetOrigin();
							}
							else
							{
								vecRelTarget = pHdr->pBone(nWepAttach)->pos;
							}

							Vector vecLHandAttach = boneToWorld[nRightHandWepBoneIndex].TransformVector( vecRelTarget );
							Vector vecTarget = Lerp( pos[nLeftHandIkBoneDriver].x, boneToWorld[nLeftHandBoneIndex].GetOrigin(), vecLHandAttach );

							// let the ik fail gracefully with an elastic-y pull instead of hyper-extension
							float flDist = vecTarget.DistToSqr( boneToWorld[pLeftArmChain->pLink( 0 )->bone].GetOrigin() );
							if ( flDist > CS_ARM_HYPEREXTENSION_LIM_SQR )
							{
								// HACK: force a valid elbow dir (down z)
								boneToWorld[pLeftArmChain->pLink( 1 )->bone][2][3] -= 0.5f;

								Vector vecShoulderToHand = (vecTarget - boneToWorld[pLeftArmChain->pLink( 0 )->bone].GetOrigin()).Normalized() * CS_ARM_HYPEREXTENSION_LIM;
								vecTarget = vecShoulderToHand + boneToWorld[pLeftArmChain->pLink( 0 )->bone].GetOrigin();							
							}

							//debugoverlay->AddBoxOverlay( vecTarget, Vector(-0.1,-0.1,-0.1), Vector(0.1,0.1,0.1), QAngle(0,0,0), 0,255,0,255, 0 );
							//debugoverlay->AddLineOverlay( boneToWorld[pLeftArmChain->pLink( 0 )->bone].GetOrigin(), boneToWorld[pLeftArmChain->pLink( 1 )->bone].GetOrigin(), 80,80,80,true,0);
							//debugoverlay->AddLineOverlay( boneToWorld[pLeftArmChain->pLink( 1 )->bone].GetOrigin(), boneToWorld[pLeftArmChain->pLink( 2 )->bone].GetOrigin(), 80,80,80,true,0);
							//debugoverlay->AddLineOverlay( boneToWorld[pLeftArmChain->pLink( 0 )->bone].GetOrigin(), boneToWorld[pLeftArmChain->pLink( 2 )->bone].GetOrigin(), 80,80,80,true,0);

							Studio_SolveIK( pLeftArmChain->pLink( 0 )->bone, pLeftArmChain->pLink( 1 )->bone, pLeftArmChain->pLink( 2 )->bone, vecTarget, boneToWorld );

							//debugoverlay->AddLineOverlay( boneToWorld[pLeftArmChain->pLink( 0 )->bone].GetOrigin(), boneToWorld[pLeftArmChain->pLink( 1 )->bone].GetOrigin(), 255,0,0,true,0);
							//debugoverlay->AddLineOverlay( boneToWorld[pLeftArmChain->pLink( 1 )->bone].GetOrigin(), boneToWorld[pLeftArmChain->pLink( 2 )->bone].GetOrigin(), 255,0,0,true,0);
							//debugoverlay->AddLineOverlay( boneToWorld[pLeftArmChain->pLink( 0 )->bone].GetOrigin(), boneToWorld[pLeftArmChain->pLink( 2 )->bone].GetOrigin(), 0,0,255,true,0);
						}
					}
				}
			}
		}
	}

}

//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
void CCSPlayer::BuildTransformations_Impl( CStudioHdr *pHdr, BoneVector *pos, BoneQuaternion q[], const matrix3x4_t& cameraTransform, int boneMask, CBoneBitList &boneComputed )
{
	// First, setup our model's transformations like normal.
	BaseClass::BuildTransformations_Impl( pHdr, pos, q, cameraTransform, boneMask, boneComputed );

	if ( !m_bUseNewAnimstate || !m_PlayerAnimStateCSGO )
		return;
	
	if ( !IsVisible() || IsDormant() || (IsLocalPlayer( this ) && !CBasePlayer::ShouldDrawLocalPlayer()) || !ShouldDraw() )
		return;

	if ( boneMask == BONE_USED_BY_ATTACHMENT )
		return; // we're only building transformations to get attachment positions. No need to update bone snapshots now.

	// process bone snapshots
	{
		int oldWritableBones = m_BoneAccessor.GetReadableBones();
		m_BoneAccessor.SetWritableBones( BONE_USED_BY_ANYTHING );
		int oldReadableBones = m_BoneAccessor.GetReadableBones();
		m_BoneAccessor.SetReadableBones( BONE_USED_BY_ANYTHING );

		m_boneSnapshots[BONESNAPSHOT_ENTIRE_BODY].Update( this );
		m_boneSnapshots[BONESNAPSHOT_UPPER_BODY].Update( this );

		m_boneSnapshots[BONESNAPSHOT_ENTIRE_BODY].SetLastBoneSetupTimeIndex();
		m_boneSnapshots[BONESNAPSHOT_UPPER_BODY].SetLastBoneSetupTimeIndex();		

		m_BoneAccessor.SetWritableBones( oldWritableBones );
		m_BoneAccessor.SetReadableBones( oldReadableBones );
	}

}

CBaseAnimating * CCSPlayer::BecomeRagdollOnClient_Impl()
{
	return nullptr;
}

CRagdoll* CCSPlayer::GetRepresentativeRagdoll_Impl() const
{
	if ( m_hRagdoll.Get() )
	{
		CCSRagdoll *pRagdoll = (CCSRagdoll* )m_hRagdoll.Get();

		return pRagdoll->GetIRagdoll();
	}
	else
	{
		return nullptr;
	}
}

void CCSPlayer::TeamChange_Impl( int iNewTeam )
{
	CBasePlayer::TeamChange_Impl( iNewTeam );

	// update the spectator glows
	UpdateGlowsForAllPlayers();

	if ( CBasePlayer::IsLocalPlayer( this ) && !IsBot() )
	{
		if ( CSGameRules() && CSGameRules()->IsPlayingGunGameDeathmatch())
			m_bShouldAutobuyDMWeapons = true;
	}

	SplitScreenConVarRef varOption( "cl_clanid" );
	const char *pClanID = varOption.GetString( 0 );
	varOption.SetValue( 0, pClanID );
}

void CCSPlayer::PlayReloadEffect( int iActAnimID, const Vector *pOrigin )
{
	// Only play the effect for other players.
	if ( this == CCSPlayer::GetLocalCSPlayer() )
	{
		return;
	}
	
	// Get the view model for our current gun.
	CWeaponCSBase *pWeapon = GetActiveCSWeapon();
	if ( !pWeapon )
		return;

	// The weapon needs two models, world and view, but can only cache one. Synthesize the other.
	const model_t *pModel = modelinfo->GetModel( modelinfo->GetModelIndex( pWeapon->GetViewModel() ) );
	if ( !pModel )
		return;
	CStudioHdr studioHdr( modelinfo->GetStudiomodel( pModel ), mdlcache );
	if ( !studioHdr.IsValid() )
		return;

	// Find the reload animation.
	for ( int iSeq=0; iSeq < studioHdr.GetNumSeq(); iSeq++ )
	{
		mstudioseqdesc_t *pSeq = &studioHdr.pSeqdesc( iSeq );
		
		if ( pSeq->activity == iActAnimID )
		{
			float poseParameters[MAXSTUDIOPOSEPARAM];
			memset( poseParameters, 0, sizeof( poseParameters ) );
			float cyclesPerSecond = Studio_CPS( &studioHdr, *pSeq, iSeq, poseParameters );

			// Now read out all the sound events with their timing
			for ( int iEvent=0; iEvent < pSeq->numevents; iEvent++ )
			{
				mstudioevent_for_client_server_t *pEvent = (mstudioevent_for_client_server_t* )pSeq->pEvent( iEvent );
				
				if ( pEvent->Event() == CL_EVENT_SOUND )
				{
					CCSSoundEvent event;
					event.m_SoundName = MAKE_STRING( pEvent->options );
					event.m_flEventTime = gpGlobals->curtime + pEvent->cycle / cyclesPerSecond;

					if ( pOrigin != nullptr )
					{
						event.m_SoundOrigin = *pOrigin;
						event.m_bHasSoundOrigin = true;
					}

					m_SoundEvents.push_back( event );
				}
			}

			break;
		}
	}	
}

void CCSPlayer::DoAnimationEvent( PlayerAnimEvent_t event, int nData )
{
	if ( m_bUseNewAnimstate )
	{
		return;
	}

	if ( event == PLAYERANIMEVENT_THROW_GRENADE )
	{
		// Let the server handle this event. It will update m_iThrowGrenadeCounter and the client will
		// pick up the event in CCSPlayerAnimState.
	}
	else
	{
		m_PlayerAnimState->DoAnimationEvent( event, nData );
	}
}

void CCSPlayer::DropPhysicsMag_Impl( const char *options )
{
	// create a client-side physical magazine model to drop in the world and clatter to the floor. Realism!
	
	if ( sv_magazine_drop_physics == 0 )
		return;

	CWeaponCSBase *pWeapon = GetActiveCSWeapon();
	if ( !pWeapon )
		return;

	CEconItemView *pItem = pWeapon->GetEconItemView();
	if ( !pItem || !pItem->GetMagazineModel() )
		return;
	
	Vector attachOrigin = GetAbsOrigin() + Vector(0,0,50);
	QAngle attachAngles = QAngle(0,0,0);

	// find the best attachment position to drop the mag from

	int iMagAttachIndex = -1;
	CBaseWeaponWorldModel *pWeaponWorldModel = pWeapon->m_hWeaponWorldModel.Get();

	if ( options && options[0] != 0 )
	{
		// if a custom attachment is specified, look for it on the weapon, then the player.
		if ( pWeaponWorldModel )
			iMagAttachIndex = pWeaponWorldModel->LookupAttachment( options );
		if ( iMagAttachIndex <= 0 )
			iMagAttachIndex = LookupAttachment( options );
	}

	if ( iMagAttachIndex <= 0 )
	{
		// we either didn't specify a custom attachment, or the one we did wasn't found. Find the default, 'mag_eject' on the weapon, then the player.
		if ( pWeaponWorldModel )
			iMagAttachIndex = pWeaponWorldModel->LookupAttachment( "mag_eject" );
		if ( iMagAttachIndex <= 0 )
			iMagAttachIndex = LookupAttachment( "mag_eject" );
	}

	if ( iMagAttachIndex <= 0 && pWeaponWorldModel )
	{
		// no luck looking for the custom attachment, or "mag_eject". How about "shell_eject"? Wrong, but better than nothing...
		iMagAttachIndex = pWeaponWorldModel->LookupAttachment( "shell_eject" );
	}
	
	// limit mag drops to one per second, in case animations accidentally overlap or events erroneously get fired too rapidly
	// let new attachment indices through though, for elites
	if ( m_flNextMagDropTime > gpGlobals->curtime && iMagAttachIndex == m_nLastMagDropAttachmentIndex )
		return;
	m_flNextMagDropTime = gpGlobals->curtime + 1;
	m_nLastMagDropAttachmentIndex = iMagAttachIndex;

	if ( iMagAttachIndex <= 0 )
	{
		return;
	}

	if ( !IsDormant() )
	{
		if ( pWeaponWorldModel )
		{
			pWeaponWorldModel->GetAttachment( iMagAttachIndex, attachOrigin, attachAngles );
		}
		else
		{
			GetAttachment( iMagAttachIndex, attachOrigin, attachAngles );
		}
	}

	//// hide the animation-driven w_model magazine
	//if ( pWeaponWorldModel )
	//{
	//	pWeaponWorldModel->SetBodygroupPreset( "hide_mag" );
	//}

	// The local first-person player can't drop mags in the correct world-space location, otherwise the mag would appear in mid-air.
	// Instead, first try to drop the mag slightly above the origin of the player.
	// However if the player is looking nearly straight down, they'll still see the mag appear. If this is the case,
	// drop the mags from 10 units behind their eyes. This means the mag ALWAYS drops in from "off-screen"
	if ( ( IsLocalPlayer() && !ShouldDraw() ) || GetSpectatorMode() == OBS_MODE_IN_EYE )
	{
		if ( EyeAngles().x < 42.0f ) //not looking extremely vertically downward
		{
			attachOrigin = GetAbsOrigin() + Vector(0,0,20);
		}
		else
		{
			attachOrigin = EyePosition() - ( Forward() * 10 );
		}
	}

	CPhysPropClientside *pEntity = CPhysPropClientside::CreateNew();
	if ( !pEntity )
		return;

	pEntity->SetModelName( AllocPooledString( pItem->GetMagazineModel() ) );
	pEntity->SetPhysicsMode( PHYSICS_MULTIPLAYER_CLIENTSIDE );
	pEntity->SetCollisionGroup( COLLISION_GROUP_DEBRIS );
	pEntity->SetDistanceFade( 500.0f, 550.0f );
	pEntity->SetLocalOrigin( attachOrigin );
	pEntity->SetLocalAngles( attachAngles );
	pEntity->m_iHealth = 0;
	pEntity->m_takedamage = DAMAGE_NO;

	if ( !pEntity->Initialize() )
	{
		pEntity->Release();
		return;
	}

	// apply custom material
	pEntity->ClearCustomMaterials();
	for ( int i = 0; i < pWeapon->GetCustomMaterialCount(); i++ )
		pEntity->SetCustomMaterial( pWeapon->GetCustomMaterial( i ), i );

	// fade out after set time
	pEntity->StartFadeOut( sv_magazine_drop_time );

	// apply starting velocity
	IPhysicsObject *pPhysicsObject = pEntity->VPhysicsGetObject();
	if( pPhysicsObject )
	{
		if ( !IsDormant() ) // don't apply velocity to mags dropped by dormant players
		{
			Vector vecMagVelocity; vecMagVelocity.Init();
			Quaternion quatMagAngular; quatMagAngular.Init();
			if ( pWeaponWorldModel )
			{
				pWeaponWorldModel->GetAttachmentVelocity( iMagAttachIndex, vecMagVelocity, quatMagAngular );
			}
			else
			{
				GetAttachmentVelocity( iMagAttachIndex, vecMagVelocity, quatMagAngular );
			}

			// if the local attachment is returning no motion, pull velocity from the player just to be sure
			if ( vecMagVelocity == vec3_origin )
				vecMagVelocity = GetLocalVelocity();

			if ( sv_magazine_drop_debug && debugoverlay )
			{
				debugoverlay->AddBoxOverlay( attachOrigin, Vector(-1,-1,-1), Vector(1,1,1), QAngle(0,0,0), 200,0,0, 255, 10.0f );
				debugoverlay->AddLineOverlayAlpha( attachOrigin, attachOrigin+vecMagVelocity, 0,200,0, 255, true, 10.0f );
			}

			QAngle angMagAngular; angMagAngular.Init();
			QuaternionAngles( quatMagAngular, angMagAngular );

			AngularImpulse angImpMagAngular; angImpMagAngular.Init();
			QAngleToAngularImpulse( angMagAngular, angImpMagAngular );

			// clamp to 300 max
			if ( vecMagVelocity.Length() > 300.0f )
				vecMagVelocity = vecMagVelocity.Normalized() * 300.0f;

			pPhysicsObject->SetVelocity( &vecMagVelocity, &angImpMagAngular );
		}
	}
	else
	{
		pEntity->Release();
		return;
	}
}

void CCSPlayer::FireEvent_Impl( const Vector& origin, const QAngle& angles, int event, const char *options )
{
	if ( event == AE_WPN_HIDE )
	{
		CBaseCombatWeapon *pWeapon = GetActiveWeapon();
		if (pWeapon && options && options[0] != 0)
			pWeapon->m_flWeaponTauntHideTimeout = gpGlobals->curtime + atof(options);
		return;
	}
	else if ( event == AE_CL_EJECT_MAG_UNHIDE )
	{
		// mag is unhidden by the server
		return;
	}
	else if ( event == AE_CL_EJECT_MAG )
	{
		CAnimationLayer *pWeaponLayer = GetAnimOverlay( ANIMATION_LAYER_WEAPON_ACTION );
		if ( pWeaponLayer && pWeaponLayer->m_nDispatchedDst != ACT_INVALID )
		{
			// let the weapon drop the mag
		}
		else
		{
			DropPhysicsMag( options );

			// hack: in first-person, the player isn't playing their third-person gun animations, so the events on the third-person gun model don't fire.
			// This means the event is fired from the player, and the player only fires ONE mag drop event. So while the elite model drops two data-driven mags
			// in third person, we need to help it out a little bit in first-person. So here's some one-off code to drop another physics mag only for the elite,
			// and only in first-person.

			CWeaponCSBase *pWeapon = GetActiveCSWeapon();
			if ( pWeapon && pWeapon->IsA(WEAPON_ELITE) )
			{
				DropPhysicsMag( "mag_eject2" );
			}

		}
		return;
	}

	if (event != 7001 && event != 7002 )
	{
		BaseClass::FireEvent_Impl(origin, angles, event, options);
		return;
	}

	bool kneesInWater, feetInWater;
	switch( GetWaterLevel() )
	{
	case WL_NotInWater:	default:	feetInWater = kneesInWater = false; break;
	case WL_Feet:					feetInWater = true; kneesInWater = false; break;
	case WL_Waist: case WL_Eyes:	feetInWater = kneesInWater = true; break;			
	}

	// If we're not on the ground, don't draw splashes for footsteps
	if ( !(GetFlags() & FL_ONGROUND) )	
	{
		kneesInWater = feetInWater = 0;
	}

	if ( !feetInWater && !kneesInWater )
		return;

	if ( event == 7001 )
	{

		//Msg( "run event ( %d )\n", bInWater ? 1 : 0 );

		if( feetInWater )
		{
			//run splash
			CEffectData data;

			//trace up from foot position to the water surface
			trace_t tr;
			Vector vecTrace(0,0,1024 );
			UTIL_TraceLine( origin, origin + vecTrace, MASK_WATER, nullptr, COLLISION_GROUP_NONE, &tr );
			if ( tr.fractionleftsolid )
			{
				data.m_vOrigin = origin + (vecTrace * tr.fractionleftsolid );
			}
			else
			{
				data.m_vOrigin = origin;
			}
			
			data.m_vNormal = Vector( 0,0,1 );
			data.m_flScale = random_valve->RandomFloat( 4.0f, 5.0f );
			DispatchEffect( "watersplash", data );
		}		
	}
	else if( event == 7002 )
	{

		//Msg( "walk event ( %d )\n", bInWater ? 1 : 0 );
		
		if( feetInWater )
		{
			//walk ripple
			CEffectData data;

			//trace up from foot position to the water surface
			trace_t tr;
			Vector vecTrace(0,0,1024 );
			UTIL_TraceLine( origin, origin + vecTrace, MASK_WATER, nullptr, COLLISION_GROUP_NONE, &tr );
			if ( tr.fractionleftsolid )
			{
				data.m_vOrigin = origin + (vecTrace * tr.fractionleftsolid );
			}
			else
			{
				data.m_vOrigin = origin;
			}
	
			data.m_vNormal = Vector( 0,0,1 );
			data.m_flScale = random_valve->RandomFloat( 4.0f, 7.0f );
			DispatchEffect( "waterripple", data );
		}
	}
}

void CCSPlayer::SetActivity( Activity eActivity )
{
	m_Activity = eActivity;
}

Activity CCSPlayer::GetActivity() const
{
	return m_Activity;
}

const Vector& CCSPlayer::GetRenderOrigin_Impl( void )
{
	if ( m_hRagdoll.Get() )
	{
		CCSRagdoll *pRagdoll = (CCSRagdoll* )m_hRagdoll.Get();
		if ( pRagdoll->IsInitialized() )
			return pRagdoll->GetRenderOrigin();
	}

	return BaseClass::GetRenderOrigin_Impl();
}

bool CCSPlayer::Simulate_Impl( void )
{
	if ( !CBasePlayer::IsLocalPlayer( this ) )
	{
		if ( IsEffectActive( EF_DIMLIGHT ) )
		{
			QAngle eyeAngles = EyeAngles();
			Vector vForward;
			AngleVectors( eyeAngles, &vForward );

			int iAttachment = LookupAttachment( "muzzle_flash" );

			if ( iAttachment < 0 )
				return false;

			Vector vecOrigin;
			QAngle dummy;
			GetAttachment( iAttachment, vecOrigin, dummy );
				
			trace_t tr;
			UTIL_TraceLine( vecOrigin, vecOrigin + (vForward * 200 ), MASK_SHOT, this, COLLISION_GROUP_NONE, &tr );

			if( !m_pFlashlightBeam )
			{
				BeamInfo_t beamInfo;
				beamInfo.m_nType = TE_BEAMPOINTS;
				beamInfo.m_vecStart = tr.startpos;
				beamInfo.m_vecEnd = tr.endpos;
				beamInfo.m_pszModelName = "sprites/glow01.vmt";
				beamInfo.m_pszHaloName = "sprites/glow01.vmt";
				beamInfo.m_flHaloScale = 3.0;
				beamInfo.m_flWidth = 8.0f;
				beamInfo.m_flEndWidth = 35.0f;
				beamInfo.m_flFadeLength = 300.0f;
				beamInfo.m_flAmplitude = 0;
				beamInfo.m_flBrightness = 60.0;
				beamInfo.m_flSpeed = 0.0f;
				beamInfo.m_nStartFrame = 0.0;
				beamInfo.m_flFrameRate = 0.0;
				beamInfo.m_flRed = 255.0;
				beamInfo.m_flGreen = 255.0;
				beamInfo.m_flBlue = 255.0;
				beamInfo.m_nSegments = 8;
				beamInfo.m_bRenderable = true;
				beamInfo.m_flLife = 0.5;
				beamInfo.m_nFlags = FBEAM_FOREVER | FBEAM_ONLYNOISEONCE | FBEAM_NOTILE | FBEAM_HALOBEAM;
				
				m_pFlashlightBeam = beams->CreateBeamPoints( beamInfo );
			}

			if( m_pFlashlightBeam )
			{
				BeamInfo_t beamInfo;
				beamInfo.m_vecStart = tr.startpos;
				beamInfo.m_vecEnd = tr.endpos;
				beamInfo.m_flRed = 255.0;
				beamInfo.m_flGreen = 255.0;
				beamInfo.m_flBlue = 255.0;

				beams->UpdateBeamInfo( m_pFlashlightBeam, beamInfo );

				dlight_t *el = effects->CL_AllocDlight( 0 );
				el->origin = tr.endpos;
				el->radius = 50; 
				el->color.r = 200;
				el->color.g = 200;
				el->color.b = 200;
				el->die = gpGlobals->curtime + 0.1;
			}
		}
		else if ( m_pFlashlightBeam )
		{
			ReleaseFlashlight();
		}
	}

	BaseClass::Simulate_Impl();
	return true;
}

void CCSPlayer::ReleaseFlashlight( void )
{
	ASSERT_LOCAL_PLAYER_RESOLVABLE();

	if( m_pFlashlightBeam )
	{
		m_pFlashlightBeam->flags = 0;
		m_pFlashlightBeam->die = gpGlobals->curtime - 1;

		m_pFlashlightBeam = nullptr;
	}
}

bool CCSPlayer::HasC4( void )
{
	if( CBasePlayer::IsLocalPlayer( this ) )
	{
		return Weapon_OwnsThisType( "weapon_c4" ) != nullptr;
	}
	else
	{
		CCS_PlayerResource *pCSPR = (CCS_PlayerResource* )GameResources();

		return pCSPR->HasC4( entindex() );
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
// Output : float
//-----------------------------------------------------------------------------
float CCSPlayer::GetFOV_Impl( void ) const
{
	float flCurFOV = BaseClass::GetFOV_Impl();

	CWeaponCSBase *pWeapon = GetActiveCSWeapon();
	if ( pWeapon )
	{
		CIronSightController* pIronSightController = pWeapon->GetIronSightController();
		if ( pIronSightController )
		{
			//bias the local client FOV change so ironsight transitions are nicer
			flCurFOV = pIronSightController->GetIronSightFOV( GetDefaultFOV(), true );
		}
	}

	if ( GetObserverInterpState() == OBSERVER_INTERP_TRAVELING )
		flCurFOV = GetDefaultFOV();

	return flCurFOV;
}

void CCSPlayer::SetSpecWatchingGrenade( CBaseEntity *pGrenade, bool bWatching )
{
	if ( bWatching )
	{
		if ( pGrenade && IsSpecFollowingGrenade() == false )
		{
			m_hOldGrenadeObserverTarget = GetObserverTarget();
			m_bIsSpecFollowingGrenade = true;
			SetObserverTarget( pGrenade );
		}
	}
	else
	{
		// only change state if we get a false
//		if ( pGrenade == GetObserverTarget() )
		{
			if ( IsSpecFollowingGrenade() == true )
			{
				m_bIsSpecFollowingGrenade = false;

				CBaseEntity *pLastTarget = m_hOldGrenadeObserverTarget.Get();
				if ( !pLastTarget || pLastTarget->IsDormant() || !pLastTarget->IsAlive() )
				{
					// find a player that is alive to go to
					for ( int i = 1; i <= MAX_PLAYERS; i++ )
					{
						CBasePlayer *pPlayer = UTIL_PlayerByIndex( i );
						if ( pPlayer && pPlayer->IsAlive() && ( pPlayer->GetTeamNumber() == TEAM_TERRORIST || pPlayer->GetTeamNumber() == TEAM_CT ) )
						{
							pLastTarget = pPlayer;
							break;
						}
					}
				}

				if ( pLastTarget )
				{
					SetObserverTarget( pLastTarget );
					m_hOldGrenadeObserverTarget = nullptr;
				}
			}
		}
	}
}

CBaseEntity	*CCSPlayer::GetObserverTarget_Impl() const	// returns players targer or NULL
{
	return BaseClass::GetObserverTarget_Impl();
}

int CCSPlayer::GetObserverMode_Impl() const
{
	if ( IsHLTV() )
		return BaseClass::GetObserverMode_Impl();

	if ( entity_cast<CBaseCSGrenadeProjectile>( GetObserverTarget() ) )
	{
		//m_bIsSpecFollowingGrenade = true;
		return OBS_MODE_CHASE;
	}

	return BaseClass::GetObserverMode_Impl();
}

//-----------------------------------------------------------------------------
void CCSPlayer::CalcObserverView_Impl( Vector& eyeOrigin, QAngle& eyeAngles, float& fov )
{
	CancelFreezeCamFlashlightEffect();

	/**
	 * TODO: Fix this!
	// CS:S standing eyeheight is above the collision volume, so we need to pull it
	// down when we go into close quarters.
	float maxEyeHeightAboveBounds = VEC_VIEW.z - VEC_HULL_MAX.z;
	if ( GetObserverMode() == OBS_MODE_IN_EYE &&
		maxEyeHeightAboveBounds > 0.0f &&
		GetObserverTarget() &&
		GetObserverTarget()->IsPlayer() )
	{
		const float eyeClearance = 12.0f; // eye pos must be this far below the ceiling

		CCSPlayer *target = ToCSPlayer( GetObserverTarget() );

		Vector offset = eyeOrigin - GetAbsOrigin();

		Vector vHullMin = VEC_HULL_MIN;
		vHullMin.z = 0.0f;
		Vector vHullMax = VEC_HULL_MAX;

		Vector start = GetAbsOrigin();
		start.z += vHullMax.z;
		Vector end = start;
		end.z += eyeClearance + VEC_VIEW.z - vHullMax.z;

		vHullMax.z = 0.0f;

		Vector fudge( 1, 1, 0 );
		vHullMin += fudge;
		vHullMax -= fudge;

		trace_t trace;
		Ray_t ray;
		ray.Init( start, end, vHullMin, vHullMax );
		UTIL_TraceRay( ray, MASK_PLAYERSOLID, target, COLLISION_GROUP_PLAYER_MOVEMENT, &trace );

		if ( trace.fraction < 1.0f )
		{
			float est = start.z + trace.fraction * (end.z - start.z ) - GetAbsOrigin().z - eyeClearance;
			if ( ( target->GetFlags() & FL_DUCKING ) == 0 && !target->GetFallVelocity() && !target->IsDucked() )
			{
				offset.z = est;
			}
			else
			{
				offset.z = std::min( est, offset.z );
			}
			eyeOrigin.z = GetAbsOrigin().z + offset.z;
		}
	}
	*/
	if ( GetObserverTarget() )
	{
		CBaseCSGrenadeProjectile *pGrenade = entity_cast<CBaseCSGrenadeProjectile>( GetObserverTarget() );
		if ( pGrenade )
		{
			m_bIsSpecFollowingGrenade = true;
		}
	}

	BaseClass::CalcObserverView_Impl( eyeOrigin, eyeAngles, fov );
}

ConVar cl_obs_interp_enable( side_registry(), "cl_obs_interp_enable", "1", FCVAR_ARCHIVE, "Enables interpolation between observer targets" );
ConVar cl_obs_interp_pos_rate( side_registry(), "cl_obs_interp_pos_rate", "0.27" );
ConVar cl_obs_interp_pos_halflife( side_registry(), "cl_obs_interp_pos_halflife", "0.26" );
ConVar cl_obs_interp_snap_dist( side_registry(), "cl_obs_interp_snap_dist", "1" );
ConVar cl_obs_interp_settle_dist( side_registry(), "cl_obs_interp_settle_dist", "16" );
ConVar cl_obs_interp_dist_to_turn_to_face( side_registry(), "cl_obs_interp_dist_to_turn_to_face", "500", 0, "Changing to a target further than this will cause the camera to face the direction of travel" );
ConVar cl_obs_interp_angle_progress_headstart( side_registry(), "cl_obs_interp_angle_progress_headstart", "0.025" );
ConVar cl_obs_interp_turn_to_face_start_frac( side_registry(), "cl_obs_interp_turn_to_face_start_frac", "0.1" );
ConVar cl_obs_interp_turn_to_face_end_frac( side_registry(), "cl_obs_interp_turn_to_face_end_frac", "0.65" );
ConVar cl_obs_interp_obstruction_behavior( side_registry(), "cl_obs_interp_obstruction_behavior", "2" );
extern ConVar sv_disable_observer_interpolation;

void CCSPlayer::InterpolateObserverView( Vector& vOutOrigin, QAngle& vOutAngles )
{
	contract_assert( vOutAngles.IsValid() && vOutOrigin.IsValid() );
	// Interpolate the view between observer target changes
	if ( m_obsInterpState != OBSERVER_INTERP_NONE && ShouldInterpolateObserverChanges() )
	{
		// We flag observer interpolation on as soon as observer targets change in the recvproxy change callback,
		// but we can't get entity position that early in the frame, so some setup is deferred until this point. We
		// have to set observer interpolation earlier, before the view is set up for this frame, otherwise we'll get a flicker
		// as the first frame after an observer target change will draw at the final position.
		if ( m_bObserverInterpolationNeedsDeferredSetup )
		{
			
			// Initial setup
			m_vecObserverInterpolateOffset = vOutOrigin - m_vecObserverInterpStartPos;
			m_flObsInterp_PathLength = m_vecObserverInterpolateOffset.Length();
			Vector vRight = m_vecObserverInterpolateOffset.Cross( Vector( 0, 0, 1 ) );
			Vector vUp = vRight.Cross( m_vecObserverInterpolateOffset );
			BasisToQuaternion( m_vecObserverInterpolateOffset.Normalized(), vRight.Normalized(), vUp.Normalized(), m_qObsInterp_OrientationTravelDir );
			m_bObserverInterpolationNeedsDeferredSetup = false;
		}

		float flPosProgress = ExponentialDecay( cl_obs_interp_pos_halflife.GetFloat(), cl_obs_interp_pos_rate.GetFloat(), gpGlobals->frametime );

		// Decay the offset vector until we reach the new observer position
		m_vecObserverInterpolateOffset *= flPosProgress;
		vOutOrigin -= m_vecObserverInterpolateOffset;

		// Angle interpolation is a function of position progress so they stay in sync (adding a slight head start for aesthetic reasons)
		float flPathProgress, flObserverInterpolateOffset = m_vecObserverInterpolateOffset.Length();
		if ( m_flObsInterp_PathLength <= 0.0001f * flObserverInterpolateOffset )
		{
			flPathProgress = 1.0f;
		}
		else
		{
			flPathProgress = ( flObserverInterpolateOffset / m_flObsInterp_PathLength ) - cl_obs_interp_angle_progress_headstart.GetFloat();
			flPathProgress = 1.0f - Clamp( flPathProgress, 0.0f, 1.0f );
		}

		// Messy and in flux... still tuning the interpolation code below
		Quaternion q1, q2;
		Quaternion qFinal;
		AngleQuaternion( vOutAngles, qFinal );
		float t = 0;
		if ( m_flObsInterp_PathLength > cl_obs_interp_dist_to_turn_to_face.GetFloat() && GetObserverMode() == OBS_MODE_IN_EYE )
		{
			// at a far enough distance, turn to face direction of motion before ending at final angles
			//QuaternionSlerp( m_qObsInterp_OrientationStart, m_qObsInterp_OrientationTravelDir, flPathProgress, q1 );
			//QuaternionSlerp( m_qObsInterp_OrientationTravelDir, qFinal, flPathProgress, q2 );

			if ( flPathProgress < cl_obs_interp_turn_to_face_start_frac.GetFloat() )
			{
				//QuaternionSlerp( m_qObsInterp_OrientationStart, m_qObsInterp_OrientationTravelDir, flPathProgress, q1 );
				q1 = m_qObsInterp_OrientationStart;
				q2 = m_qObsInterp_OrientationTravelDir;
				t = RemapVal( flPathProgress, 0.0, cl_obs_interp_turn_to_face_start_frac.GetFloat(), 0.0, 1.0 );
			}
			else if ( flPathProgress < cl_obs_interp_turn_to_face_end_frac.GetFloat() )
			{
				q1 = q2 = m_qObsInterp_OrientationTravelDir;
			}
			else
			{
				q1 = m_qObsInterp_OrientationTravelDir;
				q2 = qFinal;
				t = SimpleSplineRemapValClamped( flPathProgress, cl_obs_interp_turn_to_face_end_frac.GetFloat(), 1.0, 0.0, 1.0 );
			}
		}
		else
		{
			// Otherwise, interpolate from start to end orientation
			q1 = m_qObsInterp_OrientationStart;
			q2 = qFinal;
			t = flPathProgress;
		}

		Quaternion qOut;
		//QuaternionSlerp( q1, q2, flPathProgress, qOut );
		QuaternionSlerp( q1, q2, t, qOut );
		QuaternionAngles( qOut, vOutAngles );

		contract_assert( cl_obs_interp_snap_dist.GetFloat() < cl_obs_interp_settle_dist.GetFloat() );
		// At a close enough dist snap to final and stop interpolating
		if ( m_vecObserverInterpolateOffset.LengthSqr() < cl_obs_interp_snap_dist.GetFloat()*cl_obs_interp_snap_dist.GetFloat() )
		{
			m_obsInterpState = OBSERVER_INTERP_NONE;
			UpdateObserverTargetVisibility();
		}
		else if ( m_vecObserverInterpolateOffset.LengthSqr() < cl_obs_interp_settle_dist.GetFloat() * cl_obs_interp_settle_dist.GetFloat() )
		{
			m_obsInterpState = OBSERVER_INTERP_SETTLING;
			UpdateObserverTargetVisibility();
		}
	}
	contract_assert( vOutAngles.IsValid() && vOutOrigin.IsValid() );
}

extern void UpdateViewmodelVisibility( CBasePlayer *player );
void CCSPlayer::UpdateObserverTargetVisibility( void ) const
{
	CCSPlayer *pObservedPlayer = entity_cast<CCSPlayer>( GetObserverTarget() );
	if ( pObservedPlayer )
	{
		UpdateViewmodelVisibility( pObservedPlayer );
		pObservedPlayer->UpdateVisibility();

		CCSPlayer *pLocalPlayer = CCSPlayer::GetLocalCSPlayer();
		if ( pLocalPlayer )
			pLocalPlayer->UpdateGlowsForAllPlayers();
	}
}

bool CCSPlayer::ShouldInterpolateObserverChanges() const
{
	if ( !cl_obs_interp_enable.GetBool() )
		return false;

	// server doesn't want this
	if ( sv_disable_observer_interpolation.GetBool() )
		return false;

	// Disallow when playing on a team in a competitive match
	bool bIsPlayingOnCompetitiveTeam = CSGameRules() && CSGameRules()->IsPlayingAnyCompetitiveStrictRuleset() && ( GetAssociatedTeamNumber() == TEAM_CT || GetAssociatedTeamNumber() == TEAM_TERRORIST );
	if ( bIsPlayingOnCompetitiveTeam )
		return false;

	// supported modes
	if ( GetObserverMode() != OBS_MODE_IN_EYE && GetObserverMode() != OBS_MODE_CHASE && GetObserverMode() != OBS_MODE_ROAMING )
		return false;

	// In hltv, our camera man might be the player we're using for view. Only bother with the dynamic cast if needed.
	CBasePlayer *pCameraMan = nullptr;
	if ( engine->IsHLTV() )
		pCameraMan = HLTVCamera()->GetCameraMan();

	// If we are in hltv and have a camera man, only run for that player. Otherwise, only run for the local player.
	CBasePlayer *pInterpPlayer = ( engine->IsHLTV() && pCameraMan ) ? pCameraMan : CCSPlayer::GetLocalCSPlayer();

	if ( pInterpPlayer != this )
		return false;

	return true;
}

// Set up initial state for interpolating between observer positions
void CCSPlayer::StartObserverInterpolation( const QAngle& startAngles )
{
	// Find obstructions in the path, skip past them if needed
	m_vecObserverInterpStartPos = MainViewOrigin( GetSplitScreenPlayerSlot() );
	CCSPlayer* pObserverTarget = entity_cast<CCSPlayer>( GetObserverTarget() );
	if ( cl_obs_interp_obstruction_behavior.GetInt() > 0 && pObserverTarget )
	{
		trace_t tr;
		Ray_t ray;
		// HACK: This is wrong for chase and roam modes, but this is too early in the frame to call
		// CalcObserverView functions without trigger the absqueries valid assert... Revisit if needed,
		// but this will probably be a good enough test to see if we would lerp through solid
		ray.Init( pObserverTarget->GetNetworkOrigin() + VEC_VIEW, m_vecObserverInterpStartPos );
		CTraceFilterWorldAndPropsOnly filter;
		enginetrace->TraceRay( ray, MASK_VISIBLE, &filter, &tr );

		if ( tr.DidHit() )
		{
			if ( cl_obs_interp_obstruction_behavior.GetInt() == 1 )
			{
				m_vecObserverInterpStartPos = tr.endpos;
			}
			else if ( cl_obs_interp_obstruction_behavior.GetInt() == 2 )
			{
				m_obsInterpState = OBSERVER_INTERP_NONE;
				UpdateObserverTargetVisibility();
				return;
			}
		}
	}

	AngleQuaternion( startAngles, m_qObsInterp_OrientationStart );
	m_obsInterpState = OBSERVER_INTERP_TRAVELING;
	m_bObserverInterpolationNeedsDeferredSetup = true;
	UpdateObserverTargetVisibility();
}

CCSPlayer::eObserverInterpState CCSPlayer::GetObserverInterpState_Impl( void ) const
{
	if ( !ShouldInterpolateObserverChanges() )
		return OBSERVER_INTERP_NONE;

	return m_obsInterpState;
}

void CCSPlayer::SetObserverTarget_Impl( EHANDLE hTarget )
{
	EHANDLE prevTarget = m_hObserverTarget;
	BaseClass::SetObserverTarget_Impl( hTarget );
	if ( hTarget && prevTarget != hTarget && ShouldInterpolateObserverChanges() )
	{
		QAngle eyeAngles;
		if ( g_HltvReplaySystem.GetHltvReplayDelay() ) 
		{
			eyeAngles = view->GetViewSetup()->angles;
		}
		else
		{
			eyeAngles = EyeAngles();
		}
		StartObserverInterpolation( eyeAngles );
	}
}

// [tj] checks if this player has another given player as a friend.
bool CCSPlayer::HasPlayerAsFriend( CCSPlayer* player )
{
	return false;
}

// [menglish] Returns whether this player is dominating or is being dominated by the specified player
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

//-----------------------------------------------------------------------------
// Purpose: helper interpolation functions
//-----------------------------------------------------------------------------
namespace Interpolators
{
	inline float Linear( float t ) { return t; }

	inline float SmoothStep( float t )
	{
		t = 3 * t * t - 2.0f * t * t * t;
		return t;
	}

	inline float SmoothStep2( float t )
	{
		return t * t * t * (t * (t * 6.0f - 15.0f ) + 10.0f);
	}

	inline float SmoothStepStart( float t )
	{
		t = 0.5f * t;
		t = 3 * t * t - 2.0f * t * t * t;
		t = t* 2.0f;
		return t;
	}

	inline float SmoothStepEnd( float t )
	{
		t = 0.5f * t + 0.5f;
		t = 3 * t * t - 2.0f * t * t * t;
		t = (t - 0.5f ) * 2.0f;
		return t;
	}
}

float CCSPlayer::GetFreezeFrameInterpolant( void )
{

	float fCurTime = gpGlobals->curtime - m_flFreezeFrameStartTime;
	float fTravelTime = !m_bFreezeFrameCloseOnKiller ? spec_freeze_traveltime.GetFloat() : spec_freeze_traveltime_long.GetFloat();
	float fInterpolant = clamp( fCurTime / fTravelTime, 0.0f, 1.0f );
	
	return Interpolators::SmoothStepEnd( fInterpolant );
}

//-----------------------------------------------------------------------------
// Purpose: Calculate the view for the player while he's in freeze frame observer mode
//-----------------------------------------------------------------------------
void CCSPlayer::CalcFreezeCamView_Impl( Vector& eyeOrigin, QAngle& eyeAngles, float& fov )
{
	//SetFOV( CBaseEntity *pRequester, int FOV, float zoomRate = 0.0f, int iZoomStart = 0 );
	CBaseEntity *pTarget = GetObserverTarget();

	Vector prevEyeOrigin = eyeOrigin;
	QAngle prevEyeAngles = eyeAngles;

	// if we auto-start replay, we don't want to layer camera motion on top of fade on top of replay scene cut
	float fInterpolant = g_HltvReplaySystem.IsDelayedReplayRequestPending() ? 0.0f : GetFreezeFrameInterpolant();

	static ConVarRef sv_disablefreezecam( "sv_disablefreezecam" );
	if ( m_bAbortedFreezeFrame || !pTarget || pTarget == this || cl_disablefreezecam.GetBool() || sv_disablefreezecam.GetBool() || g_HltvReplaySystem.IsDelayedReplayRequestPending() )
	{
		if ( !pTarget )
		{
			if ( !m_bStartedFreezeFrame )
			{
				// randomly pick left or right
				int nLeftOrRight = RandomInt( 0, 1 );
				// sup dutch
				m_flFreezeFrameTilt = ( nLeftOrRight > 0 ) ? RandomFloat( 4, 10 ) : RandomFloat( -4, -10 );
				m_bStartedFreezeFrame = true;
			}		
			eyeAngles.z = Lerp( fInterpolant, 0.0f, m_flFreezeFrameTilt );
		}

		return CalcDeathCamView( eyeOrigin, eyeAngles, fov );
	}

	Vector targetOrig = pTarget->GetRenderOrigin();
	float flDistToTarg = (GetAbsOrigin() - targetOrig ).Length2D();

	Vector vLookAt = pTarget->GetObserverCamOrigin();	// Returns ragdoll origin if they're ragdolled
	vLookAt += GetChaseCamViewOffset( pTarget );
	Vector vecCamTarget = vLookAt;
	if ( pTarget->IsAlive() )
	{
		// Look at their chest, not their head
		Vector maxs = GameRules()->GetViewVectors()->m_vHullMax;
		vecCamTarget.z -= (maxs.z * 0.25 );
	}
	else
	{
		vecCamTarget.z += VEC_DEAD_VIEWHEIGHT.z;	// look over ragdoll, not through
	}

	float flScaler = pTarget->IsAlive() ? 0.1 : 0.075;
	float flDistFromCurToTarg2D = vLookAt.AsVector2D().DistTo( eyeOrigin.AsVector2D() );
	vecCamTarget.z -= clamp( (flDistFromCurToTarg2D )*flScaler, 0, 34 );

	// Figure out a view position in front of the target
	Vector vecEyeOnPlane = eyeOrigin;
	vecEyeOnPlane.z = vecCamTarget.z;
	Vector vTargetPos = vecCamTarget;
	Vector vToTarget = vTargetPos - vecEyeOnPlane;
	VectorNormalize( vToTarget );

	// Stop a few units away from the target, and shift up to be at the same height
	vTargetPos = vecCamTarget - (vToTarget * m_flFreezeFrameDistance );

	float flEyePosZ = pTarget->EyePosition().z;
	vTargetPos.z = flEyePosZ + m_flFreezeZOffset;

	if ( vToTarget == Vector( 0, 0, 0 ) )
	{
		// Abort!
		m_bAbortedFreezeFrame = true;
		return;
	}

	// Now trace out from the target, so that we're put in front of any walls
	trace_t trace;
	Vector vecHMinWall(-16,-16,-16 );
	Vector vecHMaxWall(16,16,16 );
	CBaseEntity::PushEnableAbsRecomputations( false ); // HACK don't recompute positions while doing RayTrace
	UTIL_TraceHull( vecCamTarget, vTargetPos, vecHMinWall, vecHMaxWall, MASK_SHOT, pTarget, COLLISION_GROUP_NONE, &trace );
	CBaseEntity::PopEnableAbsRecomputations();
	if ( trace.fraction < 1.0 )
	{
		// The camera's going to be really close to the target. So we don't end up
		// looking at someone's chest, aim close freezecams at the target's eyes.
		vTargetPos = trace.endpos;
		vecCamTarget = vLookAt;

		// To stop all close in views looking up at character's chins, move the view up.
		vTargetPos.z += fabs(vecCamTarget.z - vTargetPos.z ) * 0.85;
		CBaseEntity::PushEnableAbsRecomputations( false ); // HACK don't recompute positions while doing RayTrace
		UTIL_TraceHull( vecCamTarget, vTargetPos, WALL_MIN, WALL_MAX, MASK_SHOT, pTarget, COLLISION_GROUP_NONE, &trace );
		CBaseEntity::PopEnableAbsRecomputations();
		vTargetPos = trace.endpos;
	}

	// move the eye toward our killer
	if ( !m_bStartedFreezeFrame )
	{
		m_vecFreezeFrameStart = eyeOrigin;

		m_bFreezeFrameCloseOnKiller = false;
		m_vecFreezeFrameAnglesStart = eyeAngles;

		// randomly pick left or right
		int nLeftOrRight = RandomInt( 0, 1 );
		m_nFreezeFrameShiftSideDist = nLeftOrRight == 1 ? RandomInt( 12, 22 ) : RandomInt( -12, -22 );

		// sup dutch
		m_flFreezeFrameTilt = ( m_nFreezeFrameShiftSideDist > 0 ) ? RandomFloat( 6, 14 ) : RandomFloat( -6, -14 );

		if ( flDistToTarg >= FREEZECAM_LONGCAM_DIST )
		{
			m_bFreezeFrameCloseOnKiller = true;
		}
		else
		{
			// do a one time hull trace to the target and see if it's wide enough
			CBaseEntity::PushEnableAbsRecomputations( false ); // HACK don't recompute positions while doing RayTrace
			Vector vecHMin(-16,-16,-16 );
			Vector vecHMax(16,16,16 );
			trace_t trace3;
			UTIL_TraceHull( m_vecFreezeFrameStart, vTargetPos, vecHMin, vecHMax, MASK_SHOT, this, COLLISION_GROUP_DEBRIS, &trace3 );
			CBaseEntity::PopEnableAbsRecomputations();
			if ( trace3.fraction < 1.0 )
			{
				//Abort!
				m_bFreezeFrameCloseOnKiller = true;
			}
		}

		m_bStartedFreezeFrame = true;
	}

	//Vector vCamEnd = EyePosition() - ( vToTarget * 90 );
	if ( !m_bFreezeFrameCloseOnKiller && flDistToTarg < FREEZECAM_LONGCAM_DIST )
	{
		Vector vCamEnd = m_vecFreezeFrameStart - ( vToTarget * 8 );
		vCamEnd.z += std::max<std::common_type_t<double, int>>( (m_vecFreezeFrameStart.z - vecCamTarget.z )*0.75, 8 );

		Vector forward, right, up;
		QAngle angTemp;
		VectorAngles( vToTarget, angTemp );
		AngleVectors (angTemp, &forward, &right, &up );

		Vector vLRStart = m_vecFreezeFrameStart;
		Vector vLREnd = vCamEnd - ( right * m_nFreezeFrameShiftSideDist );
		trace_t traceLR;
		UTIL_TraceHull(m_vecFreezeFrameStart, vLREnd, WALL_MIN, WALL_MAX, MASK_SOLID, this, COLLISION_GROUP_NONE, &traceLR );

		CRagdoll *pRagdoll = GetRepresentativeRagdoll();
		if ( pRagdoll )
		{
			vLRStart = pRagdoll->GetRagdollOrigin();
			vLRStart.z = trace.endpos.z;
		}
		float distToOffset = vLRStart.AsVector2D().DistTo( trace.endpos.AsVector2D() );
		if ( traceLR.fraction < 0.2 || distToOffset < 16 )
		{
			// Abort!
			m_bFreezeFrameCloseOnKiller = true;
		}

		m_vecFreezeFrameEnd = traceLR.endpos;

		//DebugDrawLine( m_vecFreezeFrameStart, m_vecFreezeFrameEnd, 255, 0, 0, false, 25 );
	}

	float flNewFOV = spec_freeze_target_fov.GetFloat();

	// dont frame both player, just zoom on killer
	if ( m_bFreezeFrameCloseOnKiller )
	{
		m_vecFreezeFrameEnd = vTargetPos;
		flNewFOV = spec_freeze_target_fov_long.GetFloat();
	}

	// Look directly at the target
	vToTarget = vecCamTarget - prevEyeOrigin;
	VectorNormalize( vToTarget );
	VectorAngles( vToTarget, eyeAngles );
	// apply the tilt
	eyeAngles.z = Lerp( fInterpolant, 0.0f, m_flFreezeFrameTilt );

	// set the fov to the convar, but have it hit the target slightly before the camera stops
	fov = clamp( Lerp( fInterpolant + 0.05f, (float )GetDefaultFOV(), flNewFOV ), flNewFOV, GetDefaultFOV() );
	Interpolator_CurveInterpolate( INTERPOLATE_SIMPLE_CUBIC, m_vecFreezeFrameStart - Vector( 0, 0, -12 ), m_vecFreezeFrameStart, m_vecFreezeFrameEnd, vTargetPos, fInterpolant, eyeOrigin );

	float fCurTime = gpGlobals->curtime - m_flFreezeFrameStartTime;
	float fTravelTime = !m_bFreezeFrameCloseOnKiller ? spec_freeze_traveltime.GetFloat() : spec_freeze_traveltime_long.GetFloat();

	// cancel the light shortly after the freeze frame was taken
	if ( m_bSentFreezeFrame && fCurTime >= (fTravelTime + 0.25f ) )
	{
		CancelFreezeCamFlashlightEffect();
	}
	else
	{
		UpdateFreezeCamFlashlightEffect( pTarget, fInterpolant );
	}
	
	// [jason] check that our target position does not fall within the render extents of the target we're looking at;
	//	this can happen if our killer is in a tight spot and the camera is trying to avoid clipping geometry
	const int kFreezeCamTolerance = cl_freeze_cam_penetration_tolerance.GetInt();
	if ( !m_bSentFreezeFrame && kFreezeCamTolerance >= 0 )
	{
		// at really long distances the camera moves long distances each frame
		// this means that thecamera could bypass the target spot by a bunch, so
		// let' check to see if the target will surpass the target pos next frame and just go ahead and stop
		bool bStopCamera = false;
		float distFromPrev = eyeOrigin.AsVector2D().DistTo( prevEyeOrigin.AsVector2D() );
		float distToTargetPos = m_vecFreezeFrameEnd.AsVector2D().DistTo( eyeOrigin.AsVector2D() );

		// either use the render extents of the target, or the value we specified in the convar
		float targetRadius = (float )kFreezeCamTolerance;
		if ( m_bFreezeFrameCloseOnKiller && targetRadius <= 0.0f )
		{
			Vector vecMins, vecMaxs;
			pTarget->GetRenderBounds( vecMins, vecMaxs );
			targetRadius = vecMins.AsVector2D().DistTo( vecMaxs.AsVector2D() ) * 0.3f;
		}

		// figure out ho much we moved last frame and keep from clipping too far into the killer's face
		if ( distToTargetPos - (distFromPrev - distToTargetPos) < (targetRadius*0.5f) )
		{
			bStopCamera = true;
		}

		// disregard height, treat the target as an infinite cylinder so we don't end up with extreme up/down view angles
		float distFromTarget = vLookAt.AsVector2D().DistTo( eyeOrigin.AsVector2D() );

		if ( (m_bFreezeFrameCloseOnKiller && distFromTarget < targetRadius ) )
		{
			DevMsg( "CS_PLAYER: Detected overlap: Extents of target = %3.2f, Dist from them = %3.2f \n", targetRadius, distFromTarget );

			bStopCamera = true;
		}

		if ( bStopCamera )
		{
			eyeOrigin = prevEyeOrigin;
			eyeAngles = prevEyeAngles;
			fTravelTime = fCurTime;

			m_flFreezeFrameTilt = eyeAngles.z;
		}
	}

	if ( fCurTime >= fTravelTime && !m_bSentFreezeFrame )
	{
		IGameEvent *pEvent = gameeventmanager->CreateEvent( "freezecam_started" );
		if ( pEvent )
		{
			gameeventmanager->FireEventClientSide( pEvent );
		}

		m_bSentFreezeFrame = true;
		view->FreezeFrame( spec_freeze_time.GetFloat() );
	}
}

float CCSPlayer::GetDeathCamInterpolationTime_Impl()
{
	static ConVarRef sv_disablefreezecam( "sv_disablefreezecam" );
	if ( cl_disablefreezecam.GetBool() || sv_disablefreezecam.GetBool() || !GetObserverTarget() || g_HltvReplaySystem.IsDelayedReplayRequestPending() )
		return spec_freeze_time.GetFloat();
	else
		return spec_freeze_deathanim_time.GetFloat();
}

void CCSPlayer::UpdateFreezeCamFlashlightEffect( CBaseEntity *pTarget, float flAmount )
{
	if ( !pTarget )
	{
		CancelFreezeCamFlashlightEffect();
		return;
	}

	Vector brightness( spec_freeze_cinematiclight_r.GetFloat(), spec_freeze_cinematiclight_g.GetFloat(), spec_freeze_cinematiclight_b.GetFloat() );
	Vector dimWhite( 0.3f, 0.3f, 0.3f );

	if ( !m_bFreezeCamFlashlightActive )
	{
		//m_fFlashlightEffectStartTonemapScale = GetCurrentTonemapScale();
		m_bFreezeCamFlashlightActive = true;
		//m_fFlashlightEffectStartTime = gpGlobals->curtime;
		//m_flashLightFadeTimer.Start( 3.0f );
	}

	Vector vecFlashlightOrigin;
	Vector vecFlashlightForward( 0.0f, 0.0f, -1.0f );
	Vector vecFlashlightRight( 1.0f, 0.0f, 0.0f );
	Vector vecFlashlightUp( 0.0f, 1.0f, 0.0f );
	float fFOV = 0.0f;

	float invScale = 1.0f;
	//if ( m_fFlashlightEffectStartTonemapScale != 0.0f )
	//{
	//	invScale = 1.0f / m_fFlashlightEffectStartTonemapScale;
	//}
	brightness = (brightness * invScale * spec_freeze_cinematiclight_scale.GetFloat() ) * flAmount;

	//if ( isDying )
	{
		Vector targetOrig = pTarget->GetRenderOrigin();
		targetOrig.z += 32;
		Vector vToTarget = targetOrig - EyePosition();
		VectorNormalize( vToTarget );
		Vector forward, right, up;
		QAngle angTemp;
		VectorAngles( vToTarget, angTemp );
		AngleVectors (angTemp, &forward, &right, &up );

		if ( m_nFreezeFrameShiftSideDist > 0 )
			vecFlashlightOrigin = targetOrig + ( right * 80 );
		else
			vecFlashlightOrigin = targetOrig - ( right * 80 );
		vecFlashlightOrigin -= ( forward * 50 );
		vecFlashlightOrigin.z += 100.f;

		float flFOVExtra = 0;

		trace_t trace;
		UTIL_TraceLine( targetOrig, vecFlashlightOrigin, MASK_OPAQUE, pTarget, COLLISION_GROUP_DEBRIS, &trace );
		if ( trace.fraction >= 0.8 )
		{
			vecFlashlightOrigin = trace.endpos;
		}
		else
		{
			// just go the other way
			if ( m_nFreezeFrameShiftSideDist > 0 )
				vecFlashlightOrigin = targetOrig - ( right * 60 );
			else
				vecFlashlightOrigin = targetOrig + ( right * 60 );
			vecFlashlightOrigin -= ( forward * 40 );
			vecFlashlightOrigin.z += 80.f;
			UTIL_TraceLine( targetOrig, vecFlashlightOrigin, MASK_OPAQUE, pTarget, COLLISION_GROUP_DEBRIS, &trace );
			vecFlashlightOrigin = trace.endpos;

			flFOVExtra = (1 - trace.fraction ) * 20; 
			targetOrig.z += flFOVExtra;
		}

		Vector vToTarget2 = targetOrig - vecFlashlightOrigin;
		VectorNormalize( vToTarget2 );
		QAngle angTemp2;
		VectorAngles( vToTarget2, angTemp2 );
		AngleVectors (angTemp2, &vecFlashlightForward, &vecFlashlightRight, &vecFlashlightUp );

		fFOV = 50.f + flFOVExtra;
	}

	MDLCACHE_CRITICAL_SECTION();
	FlashlightEffectManager().EnableFlashlightOverride( true );
	FlashlightEffectManager().UpdateFlashlightOverride( true, vecFlashlightOrigin, vecFlashlightForward, vecFlashlightRight,
		vecFlashlightUp, fFOV, true, m_freezeCamSpotLightTexture, brightness );

	// force tonemapping down
	//if ( m_bOverrideTonemapping )
	//{
	//	SetOverrideTonemapScale( true, fTonemapScale );
	//}
}

void CCSPlayer::CancelFreezeCamFlashlightEffect()
{
	if( m_bFreezeCamFlashlightActive )
	{
		FlashlightEffectManager().EnableFlashlightOverride( false );
		m_bFreezeCamFlashlightActive = false;
	}
}

void CCSPlayer::CalcDeathCamView_Impl( Vector& eyeOrigin, QAngle& eyeAngles, float& fov )
{
	CBaseEntity* pKiller = nullptr;

	if ( mp_forcecamera.GetInt() == OBS_ALLOW_ALL )
	{
		// if mp_forcecamera is off let user see killer or look around
		pKiller = GetObserverTarget();
		eyeAngles = EyeAngles();
	}

	// NOTE: CS_DEATH_ANIMATION_TIME differs from base class implementation
	float interpolation = ( gpGlobals->curtime - m_flDeathTime ) / CS_DEATH_ANIMATION_TIME;

	interpolation = clamp( interpolation, 0.0f, 1.0f );

	m_flObserverChaseDistance += gpGlobals->frametime*48.0f;
	m_flObserverChaseDistance = clamp( m_flObserverChaseDistance, 16, CHASE_CAM_DISTANCE );

	QAngle aForward = eyeAngles;
	Vector origin = EyePosition();

	CRagdoll *pRagdoll = GetRepresentativeRagdoll();
	if ( pRagdoll )
	{
		origin = pRagdoll->GetRagdollOrigin();
		origin.z += VEC_DEAD_VIEWHEIGHT.z; // look over ragdoll, not through
	}

	if ( pKiller && pKiller->IsPlayer() && pKiller != this )
	{
		//Get the vector from the dead body EyePos to the killers EyePos
		Vector vKiller = pKiller->EyePosition() - origin;

		// Get the angles for that vector
		QAngle aKiller; VectorAngles( vKiller, aKiller );
		// Interpolate from the original eye angles to point at the killers EyePos
		InterpolateAngles( aForward, aKiller, eyeAngles, interpolation );
	}

	// Get the vector for our new view.  It should be looking at the killer
	Vector vForward; AngleVectors( eyeAngles, &vForward );

	VectorNormalize( vForward );
	// Add the two vectors with the negative chase distance as a scale
	VectorMA( origin, -m_flObserverChaseDistance, vForward, eyeOrigin );

	trace_t trace; // clip against world
	CBaseEntity::PushEnableAbsRecomputations( false ); // HACK don't recompute positions while doing RayTrace
	UTIL_TraceHull( origin, eyeOrigin, WALL_MIN, WALL_MAX, MASK_SOLID, this, COLLISION_GROUP_NONE, &trace );
	CBaseEntity::PopEnableAbsRecomputations();

	if ( trace.fraction < 1.0 )
	{
		eyeOrigin = trace.endpos;
		m_flObserverChaseDistance = VectorLength( origin - eyeOrigin );
	}

	fov = GetFOV();
}

bool CCSPlayer::IsCursorOnAutoAimTarget()
{
	// don't allow autoaiming on PC at all
		return false;

// disabled 6/29/15 -mtw
/*

	// [sbodenbender] $TODO: for now, we will still allow autoaim even when blinded
	// code lifted from hintupdate in server side player code
	//if ( IsBlind() || IsObserver() )
	//	return false;

	QAngle aimAngles = GetFinalAimAngle();

	Vector forward;
	AngleVectors( aimAngles, &forward );

	trace_t tr;
	// Search for objects in a sphere (tests for entities that are not solid, yet still useable )
	Vector searchStart = EyePosition();
	const float flMaxSearchDistance = 4098.0f; // Make sure this works for long shots like with sniper rifles.
	Vector searchEnd = searchStart + forward * flMaxSearchDistance;

	//int useableContents = MASK_NPCSOLID_BRUSHONLY | MASK_VISIBLE_AND_NPCS;
	int useableContents = MASK_SHOT; 

	UTIL_TraceLine( searchStart, searchEnd, useableContents, this, COLLISION_GROUP_NONE, &tr );

	if ( tr.fraction != 1.0f )
	{
		if (TraceDidHitNonWorldEntity( tr ) && tr.Ent<CBaseEntity>() )
		{
			CBaseEntity *pEntity = tr.Ent<CBaseEntity>();
			// Autoaim at enemy players or at any entity that specifically requests it.
			if ( pEntity && ( ( pEntity->IsPlayer() && !InSameTeam(pEntity ) ) || pEntity->IsAutoaimTarget() ) ) 
			{
				return true;
			}
		}
	}
*/
	return false;
}

bool CCSPlayer::CanUseGrenade( CSWeaponID nID )
{
	if ( nID == WEAPON_MOLOTOV || nID == WEAPON_INCGRENADE )
	{
		if ( gpGlobals->curtime < m_fMolotovUseTime )
		{
			// Can't use molotov until timer elapses
			return false;
		}
	}

	return true;
}

void CCSPlayer::DisplayInventory( bool showPistol )
{
	if ( !CBasePlayer::GetLocalPlayer() || !engine->IsLocalPlayerResolvable() )
		return;
}

MedalRank_t CCSPlayer::GetRank( MedalCategory_t category )
{
	if ( CDemoPlaybackParameters_t const *pParameters = engine->GetDemoPlaybackParameters() )
	{
		if ( pParameters->m_bAnonymousPlayerIdentity )
			return MEDAL_RANK_NONE;
	}

	return m_rank.Get( category );
}

uint32 CCSPlayer::GetMusicID( )
{
	return m_unMusicID.Get( );
}

void CCSPlayer::UpdateAllBulletHitModels( void )
{
	if ( sv_showbullethits.GetBool() )
	{
		for ( CBulletHitModel *pBulletHitModel : m_vecBulletHitModels )
		{
			pBulletHitModel->UpdatePosition();
		}
	}
	else
	{
		ClearAllBulletHitModels();
	}
}

void CCSPlayer::ClearAllBulletHitModels( void )
{
	if ( !m_vecBulletHitModels.empty() )
	{
		for ( CBulletHitModel *pBulletHitModel : m_vecBulletHitModels )
		{
			pBulletHitModel->Release();
		}
		m_vecBulletHitModels.clear();
	}
}

void CBulletHitModel::AttachToPlayer( CCSPlayer *pTargetPlayer, int nBoneIndex, matrix3x4_t matLocalOffset, bool bIsHit, Vector vecStartPos )
{
	InitializeAsClientEntity( "models/tools/bullet_hit_marker.mdl", false );

	m_hPlayerParent = pTargetPlayer;
	MatrixCopy( matLocalOffset, m_matLocal );
	m_iBoneIndex = nBoneIndex;
	m_flTimeCreated = gpGlobals->curtime;
	m_bIsHit = bIsHit;
	m_vecStartPos = vecStartPos;
	UpdatePosition();
	SetAllowFastPath( false );
}

CCSPlayer *CBulletHitModel::GetPlayerParent() { return m_hPlayerParent.IsValid() ? static_cast< CCSPlayer* >( m_hPlayerParent.Get() ) : nullptr; }

bool CBulletHitModel::UpdatePosition( void )
{
	CCSPlayer *pPlayer = GetPlayerParent();
	if ( !pPlayer )
		return false;

	float flDuration = gpGlobals->curtime - m_flTimeCreated;
	if ( flDuration > 5 && !m_bIsHit )
		return false;

	matrix3x4_t mat_boneToWorld;

	if ( pPlayer->IsAlive() )
	{
		pPlayer->GetBoneTransform( m_iBoneIndex, mat_boneToWorld );
	}
	else if ( pPlayer->m_hRagdoll.Get() )
	{
		CCSRagdoll *pRagdoll = (CCSRagdoll* )pPlayer->m_hRagdoll.Get();
		CBaseAnimating *pBaseAnimating = pRagdoll->GetBaseAnimating();
		pBaseAnimating->GetBoneTransform( m_iBoneIndex, mat_boneToWorld );
	}
	else
	{
		return false;
	}

	MatrixMultiply( mat_boneToWorld, m_matLocal, mat_boneToWorld );
	
	Vector vecPos;
	QAngle angAngles;
	MatrixAngles( mat_boneToWorld, angAngles, vecPos );

	SetAbsAngles( angAngles );

	if ( flDuration <= 0.1 )
		vecPos = Lerp( clamp(flDuration*10,0,1), m_vecStartPos, vecPos );

	SetAbsOrigin( vecPos );

	if ( m_bIsHit )
	{
		SetRenderColor( 240, 0, 0 );
	}
	else
	{
		float flDurationToColor = RemapValClamped( flDuration, 0, 0.8, 255, 0 );
		if ( std::fmod( gpGlobals->curtime, 0.25 ) < 0.125 )
			flDurationToColor = 0;
		flDurationToColor = std::max<std::common_type_t<float, int>>( flDurationToColor, 100 );
		SetRenderColor( flDurationToColor, flDurationToColor, flDurationToColor );
	}
	
	return true;
}

int CBulletHitModel::DrawModel_Impl( int flags, const RenderableInstance_t &instance )
{
	if ( m_hPlayerParent.IsValid() && m_hPlayerParent.Get() != GetLocalOrInEyeCSPlayer() && UpdatePosition() )
	{
		SetAllowFastPath( false );
		return BaseClass::DrawModel_Impl(flags, instance);
	}
	return 0;
}

// Adds a sound event to be played at the next round restart
void CStartOfRoundAudioPlayback::AddSound( CBaseEntity* pEntityPlayingSound, const char* pName, float fPlaybackDuration )
{
	// Ensure that the sound is not already in the playback list
	for ( int i = 0; i < std::ssize( m_SoundEvents ); ++i )
	{
		if ( V_strcmp( pName, m_SoundEvents[i].m_SoundName ) == 0 )
		{
			// Found a match, so skip adding this sound
			return;
		}
	}

	if ( pEntityPlayingSound && pName && ( V_strlen ( pName ) > 0 ) && ( fPlaybackDuration > 0.0f ) )
	{
		RoundStartSoundPlaybackData	playbackData;

		playbackData.m_pEntityPlayingSound = pEntityPlayingSound;

		V_snprintf( playbackData.m_SoundName, sizeof( playbackData.m_SoundName ), "%s", pName );
		playbackData.m_fPlaybackTime = m_NextAvailableTime;
		m_NextAvailableTime += fPlaybackDuration;

		m_SoundEvents.push_back( playbackData );
	}
}

// Play all the queued sounds
void CStartOfRoundAudioPlayback::PlaySounds( void )
{
	m_bPlaybackEnabled = true;

	// Loop through all the queued sound events and set their time to play
	float curtime = gpGlobals->curtime;
	for ( int i = 0; i < std::ssize( m_SoundEvents ); ++i )
	{
		m_SoundEvents[i].m_fPlaybackTime += curtime;
	}
}

// Play all the queued sounds
void CStartOfRoundAudioPlayback::Update( void )
{
	if ( m_bPlaybackEnabled )
	{
		int nTotalSoundsPlayed = 0;

		// Loop through each sound event to determine if it is time to play it
		for ( int i = 0; i < std::ssize( m_SoundEvents ); ++i )
		{
			if ( !m_SoundEvents[i].m_bHasBeenPlayed )
			{
				if ( ( m_SoundEvents[i].m_fPlaybackTime > 0.0f ) && ( m_SoundEvents[i].m_fPlaybackTime < gpGlobals->curtime ) )
				{
					// Play the bonus grenade voiceover sound
					if ( m_SoundEvents[i].m_pEntityPlayingSound )
					{
						CCSPlayer* pPlayer = static_cast<CCSPlayer*>( m_SoundEvents[i].m_pEntityPlayingSound );
						CRecipientFilter filter;
						filter.AddRecipient( pPlayer );
						CBaseEntity::EmitSound( filter, pPlayer->entindex(), m_SoundEvents[i].m_SoundName );

						//DevMsg( "Played %s for Entity %d\n", m_SoundEvents[i].m_SoundName, pPlayer->entindex() );
					}

					m_SoundEvents[i].m_bHasBeenPlayed = true;
				}
			}
			else
			{
				nTotalSoundsPlayed++;
			}
		}

		if ( nTotalSoundsPlayed == std::ssize( m_SoundEvents ) )
		{
			// All sounds have been played, so clear the list of pending sound events
			ClearSounds();
		}
	}
}

// Clear all the queued sounds
void CStartOfRoundAudioPlayback::ClearSounds( void )
{
	m_SoundEvents.clear();
	m_NextAvailableTime = 1.0f;
	m_bPlaybackEnabled = false;
}

void CStartOfRoundAudioPlayback::RemoveSoundByName( char* pName )
{
	for ( int i = (int)std::ssize( m_SoundEvents ) - 1; i >= 0; i-- )
	{
		if ( V_strcmp( m_SoundEvents[i].m_SoundName, pName ) == 0 )
		{
			m_SoundEvents.erase( m_SoundEvents.begin() + i );
		}
	}
}

static void CC_PlayerDecalTraceBloodDev( void )
{
	CBasePlayer *pPlayer = CBasePlayer::GetLocalPlayer();
	if ( pPlayer )
	{
		Vector vForward; AngleVectors( pPlayer->EyeAngles(), &vForward );
		Vector vecSrc	= pPlayer->Weapon_ShootPosition();
		Vector vecEnd	= vecSrc + vForward * 512;

		trace_t tr;
		UTIL_TraceLine( vecSrc, vecEnd, MASK_SOLID, pPlayer, COLLISION_GROUP_NONE, &tr );

		UTIL_BloodDecalTrace( &tr, BLOOD_COLOR_RED );
	}
}

static ConCommand cl_dev_decaltrace_blood( side_registry(), "cl_dev_decaltrace_blood", CC_PlayerDecalTraceBloodDev, "Shoot out a decal spray that shoots blood.", FCVAR_CHEAT | FCVAR_DEVELOPMENTONLY );

clientHitVerify_t::clientHitVerify_t()
{
	vecPosition = Vector(0, 0, 0);
	flTimestamp = 0;
	flExpireTime = -1;
}

clientHitVerify_t::clientHitVerify_t( Vector inPos, float flTimestamp, float flExpireTime)
{
	vecPosition = inPos;
	flTimestamp = flTimestamp;
	flExpireTime = flExpireTime;
}

void CBoneSnapshot::SetShouldCapture( float flNewDecayDuration)
{
	m_bCapturePending = true;
	m_flDecayIdealDuration = clamp( flNewDecayDuration, BONESNAPSHOT_DECAYDURATION_MIN, BONESNAPSHOT_DECAYDURATION_MAX );
	m_flDecayStartTime = gpGlobals->curtime;
	m_flDecayEndTime = m_flDecayStartTime + m_flDecayIdealDuration;
}

void CBoneSnapshot::AddSubordinate( CBoneSnapshot* pSnapshot)
{
	if ( !ks::contains( m_vecSubordinateSnapshots, pSnapshot ) )
	{
		m_vecSubordinateSnapshots.emplace_back() = pSnapshot;
	}
}

void CBoneSnapshot::AbandonAnyPending( void)
{
	m_flWeight = 0;
	m_bCapturePending = false;
}

const void CCSPlayer::SetCurrentMusic( CsMusicType_t nMusicType)
{
	m_nCurrentMusic = nMusicType;
		if( nMusicType == CSMUSIC_START )
		{
		m_flMusicRoundStartTime = gpGlobals->curtime;
	}
	m_flCurrentMusicStartTime = gpGlobals->curtime;
}
