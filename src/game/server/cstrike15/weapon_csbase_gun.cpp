// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2009 Valve Corporation

module;
#include "eiface.h"
#include "igameevents.h"
#include "networkvar.h"
#include "responserules/response_types.h"
#include "server_class.h"
#include "studio.h"
#include "vphysics_interface.h"
#include "../ai_criteria.h"
#include "../predictable_entity.h"
#include "../reflect_sendtable.h"
#include "../util.h"
#include "reflect_annotations.h"
#include "edict.h"
#include "reflect.h"
#include "shake.h"
#include "tier2/resourceprecacher.h"
#include "../baseentity.h"
#include "../reflect_datamap.h"
#include "irecipientfilter.h"
#include "usermessages_schema.h"
#include "../basecombatweapon_shared.h"
#include "../shareddefs.h"
#include "declare_class.h"
#include "../ai_activity.h"
module ks.server;

import std;
import std.compat;
import ks.core.basetypes;
import ks.game.in_buttons;
import ks.game.iplayeranimstate;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.vector;
import ks.platform;
import ks.tier1.convar;
import ks.tier1.iconvar;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import ks.tier1.reflect_wirevar;
import ks.tier1.registry;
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
import ks.game.ai_activity;
import :entity;
import :sharedvar;
import :sound;
import :reflect_fields;
import :cstrike15.weapons;
import :cstrike15.gamerules;
import :cstrike15.nav;
import :cstrike15.player;
import :cstrike15.stats;
import :phys_objects;
import ks.game.shareddefs;
import :cstrike15.bot.bot;
import :cstrike15.bot.cs_bot;
import :cstrike15.hostage.cs_simple_hostage;
import :econ.econ_item_schema_minimal;
import :functors;
import ks.game.gamemovement;
import ks.game.mapentities_shared;
import ks.core.dbg;
import ks.core.random;
import ks.game.cstrike15.cs_achievement_constants;
import ks.game.cstrike15.cs_achievementdefs;
import ks.math.ssemath;
import ks.math.vector2d;
import ks.tier1.vector_ops;
import ks.core.threadtools;
import ks.core.types;
import ks.core.vprof;
import ks.tier1.fmtstr;
import ks.tier1.strtools;
import :entity_kinds;

class CBaseCombatCharacter;
class CBaseCombatWeapon;
class CBasePlayer;
class CBaseViewModel;
class CCSPlayer;
class CCSWeaponInfo;

using namespace ::ks::reflect;

class CBaseCombatWeapon;
class CBaseEntity;
class CBaseViewModel;
class CCSPlayer;
class CCSWeaponInfo;
class CIronSightController;

using namespace ::ks::reflect;

static constexpr auto SILENCER_BODYGROUP_UNSET = -2;

IMPLEMENT_NETWORKCLASS_ALIASED( WeaponCSBaseGun, DT_WeaponCSBaseGun )

	IMPLEMENT_REFLECT_TABLE( CWeaponCSBaseGun, DT_WeaponCSBaseGun );

LINK_ENTITY_TO_CLASS_ALIASED( weapon_csbase_gun, WeaponCSBaseGun );

CWeaponCSBaseGun::CWeaponCSBaseGun()
{
	m_pWeaponInfo = nullptr;
	m_zoomLevel = 0;
	m_inPrecache = false;
}

void CWeaponCSBaseGun::Spawn_Impl( )
{
	BaseClass::Spawn_Impl();

	m_bBurstMode = false;
	m_iBurstShotsRemaining = 0;
	m_fNextBurstShot = 0.0f;	
	ResetPostponeFireReadyTime();
}

void CWeaponCSBaseGun::Precache_Impl()
{
	m_inPrecache = true;
	BaseClass::Precache_Impl();
	m_inPrecache = false;
}

const char * CWeaponCSBaseGun::GetWorldModel_Impl( void ) const
{
	return BaseClass::GetWorldModel_Impl();
}

Activity CWeaponCSBaseGun::GetDeployActivity_Impl( void )
{
	if( IsSilenced() )
	{
		return ACT_VM_DRAW_SILENCED;
	}
	else
	{
		return BaseClass::GetDeployActivity_Impl();
	}
}

void CWeaponCSBaseGun::Drop_Impl( const Vector &vecVelocity )
{
	// re-deploying the weapon is punishment enough for canceling a silencer attach/detach before completion
	if ( (GetActivity() == ACT_VM_ATTACH_SILENCER && m_bSilencerOn == false) ||
		 (GetActivity() == ACT_VM_DETACH_SILENCER && m_bSilencerOn == true ) )
	{
		m_flDoneSwitchingSilencer = gpGlobals->curtime;
		m_flNextSecondaryAttack = gpGlobals->curtime;
		m_flNextPrimaryAttack = gpGlobals->curtime;
	}

	//make sure the world-model silencer bodygroup is correct, we might have hidden/unhidden it prematurely to make the 3rd-person animation look correct
	else if ( (GetActivity() == ACT_VM_ATTACH_SILENCER) || (GetActivity() == ACT_VM_DETACH_SILENCER) )
	{
		int iBodyGroup = FindBodygroupByName( "silencer" );
		if ( iBodyGroup != -1 )
			SetBodygroup( iBodyGroup, m_bSilencerOn ? 0 : 1 );
	}

	BaseClass::Drop_Impl( vecVelocity );
}

void CWeaponCSBaseGun::ItemBusyFrame_Impl()
{
	CCSPlayer *pPlayer = GetPlayerOwner();

	if ( !pPlayer )
		return;

	// if we're scoped during a reload, pull us out of the scope for the duration (and set resumezoom so we'll re-zoom when reloading is done)
	if ( HasZoom() && (IsZoomed() || pPlayer->m_bIsScoped) && m_bInReload )
	{
		//m_zoomLevel = 0; //don't affect zoom level, so it'll restore when reloading is done
		pPlayer->m_bIsScoped = false;
		pPlayer->m_bResumeZoom = true;
		pPlayer->SetFOV( pPlayer, GetZoomFOV( 0 ), GetZoomTime( 0 ) );
		m_weaponMode = Primary_Mode;
	}

	BaseClass::ItemBusyFrame_Impl();
}

void CWeaponCSBaseGun::ItemPostFrame_Impl()
{
	CCSPlayer *pPlayer = GetPlayerOwner();

	if ( !pPlayer )
		return;

	// smoother out the accuracy a bit
	//float flFOV = GetFOVForAccuracy();

	//GOOSEMAN : Return zoom level back to previous zoom level before we fired a shot. This is used only for the AWP.
	// And Scout.
	if ( (m_flNextPrimaryAttack <= gpGlobals->curtime) && (pPlayer->m_bResumeZoom == true) 
		&& m_zoomLevel > 0 ) // only need to re-zoom the zoom when there's a zoom to re-zoom to. who knew?
	{
		if ( m_iClip1 != 0 || ( GetWeaponFlags() & ITEM_FLAG_NOAUTORELOAD ) )
		{
			m_weaponMode = Secondary_Mode;
			// the zoom amount is taking care of below
			pPlayer->SetFOV( pPlayer, GetZoomFOV( m_zoomLevel ), 0.1f );
			m_fScopeZoomEndTime = gpGlobals->curtime + 0.1;
			pPlayer->m_bIsScoped = true;
		}

		pPlayer->m_bResumeZoom = false;
	}

	/*
	// do this for sniper rifles only and only when the initial zoom has finished zooming
	if ( GetCSWpnData().m_iZoomLevels >= 2 && (m_fScopeZoomEndTime <= gpGlobals->curtime) && m_weaponMode == Secondary_Mode )
	{
		// if we're zoomed in
		if ( IsZoomed() )
		{
			// this is the zoom we are suppoed to be at if we're standing still

			float flFOVDiff = std::max( 0, flFOV - pPlayer->GetFOV() );

			flFOV = ceil( flFOV );
			if ( flFOV < 0 )
				flFOV *= -1;

			if ( flFOVDiff >= 1.0f )
			{
				flFOVDiff = std::min( flFOVDiff, 10.0f )/50;
				if ( flFOVDiff < 0.05f )
					flFOVDiff = 0;

				pPlayer->SetFOV( pPlayer, flFOV, flFOVDiff );
			}
		}
		else
		{
			m_fAccuracySmoothedForZoom = 0;
		}
	}
	*/

	if ( WeaponHasBurst() )
	{
		if ( m_iBurstShotsRemaining > 0 && gpGlobals->curtime >= m_fNextBurstShot )
		{
			BurstFireRemaining();
		}
	}

	BaseClass::ItemPostFrame_Impl();
}

bool CWeaponCSBaseGun::SendWeaponAnim_Impl( int iActivity )
{
	// firing or reloading should interrupt weapon inspection
	if ( iActivity == ACT_VM_PRIMARYATTACK || iActivity == ACT_VM_RELOAD || iActivity == ACT_SECONDARY_VM_RELOAD || iActivity == ACT_VM_ATTACH_SILENCER || iActivity == ACT_VM_DETACH_SILENCER )
	{
		if ( CCSPlayer *pPlayer = GetPlayerOwner() )
		{
			pPlayer->StopLookingAtWeapon();
		}
	}

	return BaseClass::SendWeaponAnim_Impl( iActivity );
}

float CWeaponCSBaseGun::GetFOVForAccuracy( void )
{
	const CCSWeaponInfo& weaponInfo = GetCSWpnData();
	CCSPlayer *pPlayer = GetPlayerOwner();
	if ( !pPlayer )
		return 0;

	float flDefaultAccuracy = weaponInfo.GetInaccuracyStand( GetEconItemView(), m_weaponMode );
// 	if ( pPlayer->GetMoveType() == MOVETYPE_LADDER )
// 	{
// 		flDefaultAccuracy = weaponInfo.GetInaccuracyLadder( m_weaponMode, GetEconItemView() ) + weaponInfo.GetInaccuracyLadder( 0, GetEconItemView() );
// 	}
	if ( FBitSet( pPlayer->GetFlags(), FL_DUCKING ) )
 	{
 		flDefaultAccuracy = weaponInfo.GetInaccuracyCrouch( GetEconItemView(), m_weaponMode );
 	}

	m_fAccuracySmoothedForZoom = Approach( GetInaccuracy(), m_fAccuracySmoothedForZoom, gpGlobals->frametime * 10.0f );
	float flTargetFOVForZoom = GetZoomFOV( m_zoomLevel );
	float flFOV = flTargetFOVForZoom;

	// and apply it to the player's fov
	if ( m_fAccuracySmoothedForZoom >= 0 )
	{
		flFOV = flTargetFOVForZoom - ( m_fAccuracySmoothedForZoom - flDefaultAccuracy ) * 10;//std::min( flTargetFOVForZoom * ( 1 + ( m_fAccuracySmoothedForZoom*2 ) ), flTargetFOVForZoom * ( 1 + ( m_fAccuracySmoothedForZoom ) ) );
		//Msg( "flFOV = %f\n", flFOV );
	}

	return flFOV;
}

void CWeaponCSBaseGun::PrimaryAttack_Impl()
{
	CCSPlayer *pPlayer = GetPlayerOwner();
	if ( !pPlayer )
		return;

	if ( CannotShootUnderwater() )
	{
		PlayEmptySound();
		m_flNextPrimaryAttack = gpGlobals->curtime + 0.15f;
		return;
	}

	float flCycleTime = GetCycleTime();

	// change a few things if we're in burst mode
	if ( IsInBurstMode() )
	{
        //lwss - replaced usage of CALL_ATTRIB_HOOK* for GET_WEAPON_ATTR_FUNC() instead.
        flCycleTime = GetBurstModeCycleTime();
		m_iBurstShotsRemaining = 2;
		m_fNextBurstShot = gpGlobals->curtime + GetBurstModeTimeBetweenShots();
	}

	if ( IsZoomed() )
	{
	}
																	
	if ( !CSBaseGunFire( flCycleTime, m_weaponMode ) )								// <--	'PEW PEW' HAPPENS HERE
		return;

	if ( IsSilenced() )
		SendWeaponAnim( ACT_VM_PRIMARYATTACK_SILENCED );

	// Does this gun unzoom after a shot, as in a bolt action rifle?
	if ( IsZoomed() && ( DoesUnzoomAfterShot() ) )
	{
		pPlayer->m_bIsScoped = false;
		pPlayer->m_bResumeZoom = true;
		pPlayer->SetFOV( pPlayer, pPlayer->GetDefaultFOV(), 0.05f );
		m_weaponMode = Primary_Mode;
	}
}

void CWeaponCSBaseGun::SecondaryAttack_Impl()
{
	CCSPlayer *pPlayer = GetPlayerOwner();
	if ( pPlayer == nullptr )
	{
		contract_assert( pPlayer != nullptr );
		return;
	}

	if ( HasZoom() )
	{
		if ( ++m_zoomLevel > GetZoomLevels() )
			m_zoomLevel = 0;

		bool bIsSniperRifle = GetWeaponType() == WEAPONTYPE_SNIPER_RIFLE;

		if ( IsZoomed() )
		{
			m_weaponMode = Secondary_Mode;

			//float flFOV = GetFOVForAccuracy();

			if ( bIsSniperRifle )
				pPlayer->SetFOV( pPlayer, GetZoomFOV( m_zoomLevel ), GetZoomTime( m_zoomLevel) );
			
			m_fAccuracyPenalty += GetCSWpnData().GetInaccuracyAltSwitch();
			m_fAccuracySmoothedForZoom = 0;

			pPlayer->m_bIsScoped = true;

			if ( pPlayer->GetActiveCSWeapon() )
			{
				CIronSightController *pIronSightController = pPlayer->GetActiveCSWeapon()->GetIronSightController();
				if (pIronSightController)
				{
					pPlayer->GetActiveCSWeapon()->UpdateIronSightController();
					pPlayer->SetFOV(pPlayer, pIronSightController->GetIronSightIdealFOV(), pIronSightController->GetIronSightPullUpDuration());
					pIronSightController->SetState( IronSight_should_approach_sighted );

					//stop looking at weapon when going into ironsights
					pPlayer->StopLookingAtWeapon();

					//force idle animation
					CBaseViewModel *pViewModel = pPlayer->GetViewModel();
					if (pViewModel)
					{
						int nSequence = pViewModel->LookupSequence("idle");
						if (nSequence != ACTIVITY_NOT_AVAILABLE)
						{
							pViewModel->ForceCycle(0);
							pViewModel->ResetSequence(nSequence);
						}
					}
				}
			}
			
		}
		else
		{
			m_weaponMode = Primary_Mode;

			if ( bIsSniperRifle )
			{
				int iFOV = FBitSet( pPlayer->GetFlags(), FL_DUCKING ) ? pPlayer->GetDefaultCrouchedFOV() : pPlayer->GetDefaultFOV();
				pPlayer->SetFOV( pPlayer, iFOV, GetZoomTime( 0 ));
			}

			m_fAccuracySmoothedForZoom = 0;
			pPlayer->m_bIsScoped = false;

			if ( pPlayer->GetActiveCSWeapon() )
			{
				CIronSightController *pIronSightController = pPlayer->GetActiveCSWeapon()->GetIronSightController();
				if (pIronSightController)
				{
					pPlayer->GetActiveCSWeapon()->UpdateIronSightController();
					int iFOV = FBitSet(pPlayer->GetFlags(), FL_DUCKING) ? pPlayer->GetDefaultCrouchedFOV() : pPlayer->GetDefaultFOV();
					pPlayer->SetFOV(pPlayer, iFOV, pIronSightController->GetIronSightPutDownDuration());
					pIronSightController->SetState(IronSight_should_approach_unsighted);
					SendWeaponAnim(ACT_VM_FIDGET);
				}
			}

		}

		// If this isn't guarded, the sound will be emitted twice, once by the server and once by the client.
		// Let the server play it since if only the client plays it, it's liable to get played twice cause of
		// a prediction error. joy.

		// [tj] Playing this from the player so that we don't try to play the sound outside the level.
		if ( GetPlayerOwner() )
		{
			if ( IsZoomed() )
			{
				const char *pszZoomSound = GetZoomInSound();
				if ( pszZoomSound && pszZoomSound[0] )
				{
					GetPlayerOwner()->EmitSound( pszZoomSound );
				}

				//if ( !bIsSniperRifle )
				//{
				//	color32 clr = {0, 0, 0, 200};
				//	float flZoomTime = weaponInfo.m_fZoomTime[m_zoomLevel];
				//	float flBlackTime = std::max( flZoomTime/15, 0.02 );
				//	UTIL_ScreenFade( pPlayer, clr, flBlackTime, (flZoomTime - (flZoomTime/5)) - flBlackTime, FFADE_IN );
				//}
			}
			else
			{
				const char *pszZoomSound = GetZoomOutSound();
				if ( pszZoomSound && pszZoomSound[0] )
				{
					GetPlayerOwner()->EmitSound( pszZoomSound );
				}

				//if ( !bIsSniperRifle )
				//{
				//	color32 clr = {0, 0, 0, 175};
				//	float flZoomTime = weaponInfo.m_fZoomTime[0];
				//	float flBlackTime = std::max( flZoomTime/15, 0.02 );
				//	UTIL_ScreenFade( pPlayer, clr, flBlackTime, flZoomTime - flBlackTime, FFADE_OUT );
				//}
			}

			if ( bIsSniperRifle )
			{
				// let the bots hear the sniper rifle zoom
				IGameEvent * event = gameeventmanager->CreateEvent( "weapon_zoom" );
				if ( event )
				{
					event->SetInt( "userid", pPlayer->GetUserID() );
					gameeventmanager->FireEvent( event );
				}
			}
			else
			{
				// exists for the game instructor to let it know when the player zoomed in with a regular rifle
				// different from the above weapon_zoom because we don't use this event to notify bots
				IGameEvent * event = gameeventmanager->CreateEvent( "weapon_zoom_rifle" );
				if ( event )
				{
					event->SetInt( "userid", pPlayer->GetUserID() );
					gameeventmanager->FireEvent( event );
				}
			}
		}

		m_fScopeZoomEndTime = gpGlobals->curtime + GetZoomTime( m_zoomLevel );
	}
	else if ( WeaponHasBurst() )
	{
		if ( IsInBurstMode() )
		{
			pPlayer->HintMessage( "#Cstrike_TitlesTXT_Switch_To_FullAuto", false );
			m_bBurstMode = false;
			m_weaponMode = Primary_Mode;
		}
		else
		{
			pPlayer->HintMessage( "#Cstrike_TitlesTXT_Switch_To_BurstFire", false );
			m_bBurstMode = true;
			m_weaponMode = Secondary_Mode;
		}

		pPlayer->EmitSound( "Weapon.AutoSemiAutoSwitch" );
	}
	else if ( HasSilencer() && m_flDoneSwitchingSilencer <= gpGlobals->curtime )
	{
		if ( m_bSilencerOn )
		{
			SendWeaponAnim( ACT_VM_DETACH_SILENCER );

			SendActivityEvents( ACT_VM_DETACH_SILENCER );
			pPlayer->DoAnimationEvent( PLAYERANIMEVENT_SILENCER_DETACH );

			IGameEvent * event = gameeventmanager->CreateEvent( "silencer_detach" );
			if ( event )
			{
				event->SetInt( "userid", pPlayer->GetUserID() );
				gameeventmanager->FireEvent( event );
			}

		}
		else
		{
			SendWeaponAnim( ACT_VM_ATTACH_SILENCER );

			SendActivityEvents( ACT_VM_ATTACH_SILENCER );
			pPlayer->DoAnimationEvent( PLAYERANIMEVENT_SILENCER_ATTACH );
		}

		float nextAttackTime = gpGlobals->curtime + SequenceDuration();

		m_flDoneSwitchingSilencer = nextAttackTime;
		m_flNextSecondaryAttack = nextAttackTime;
		m_flNextPrimaryAttack = nextAttackTime;
		SetWeaponIdleTime( nextAttackTime );

	}
	else if ( IsRevolver() && m_flNextSecondaryAttack < gpGlobals->curtime )
	{
		float flCycletimeAlt = GetCycleTime( Secondary_Mode );
		m_weaponMode = Secondary_Mode;
		UpdateAccuracyPenalty();
		// Logic for weapon_fire event mimics weapon_csbase.cpp CWeaponCSBase::ItemPostFrame() primary fire implementation
		IGameEvent * event = gameeventmanager->CreateEvent( ( HasAmmo() ) ? "weapon_fire" : "weapon_fire_on_empty" );
		if ( event )
		{
			const char *weaponName = GetDefinitionName();
			event->SetInt( "userid", pPlayer->GetUserID() );
			event->SetString( "weapon", weaponName );
			event->SetBool( "silenced", IsSilenced() );
			gameeventmanager->FireEvent( event );
		}
		CSBaseGunFire( flCycletimeAlt, Secondary_Mode );								// <--	'PEW PEW' HAPPENS HERE
		m_flNextSecondaryAttack = gpGlobals->curtime + flCycletimeAlt;
		return;
	}

	else
	{
		BaseClass::SecondaryAttack_Impl();
	}

	m_flNextSecondaryAttack = gpGlobals->curtime + 0.3f;
}

void CWeaponCSBaseGun::BurstFireRemaining()
{
	CCSPlayer *pPlayer = GetPlayerOwner();
	if ( !pPlayer || m_iClip1 <= 0 )
	{
		m_iClip1 = 0;
		m_iBurstShotsRemaining = 0;
		m_fNextBurstShot = 0.0f;
		return;
	}

    const CCSWeaponInfo& weaponInfo = GetCSWpnData();
    uint16 nItemDefIndex = GetEconItemView()->GetItemIndex();

	FX_FireBullets(
		pPlayer->entindex(),
		nItemDefIndex,
		pPlayer->Weapon_ShootPosition(),
		pPlayer->GetFinalAimAngle(),
		GetCSWeaponID(),
		Secondary_Mode,
		CBaseEntity::GetPredictionRandomSeed(  ) & 255,
		GetInaccuracy(),
		GetSpread(),
		GetAccuracyFishtail(),
		m_fNextBurstShot,
		(HasSilencer() && IsSilenced()) ? SPECIAL1 : SINGLE,
		m_flRecoilIndex );

	SendWeaponAnim( ACT_VM_PRIMARYATTACK );

	pPlayer->DoMuzzleFlash();
	pPlayer->SetAnimation( PLAYER_ATTACK1 );

	--m_iBurstShotsRemaining;

	if ( m_iBurstShotsRemaining > 0 )
	{
	    //lwss - replaced usage of CALL_ATTRIB_HOOK* for GET_WEAPON_ATTR_FUNC() instead.
		m_fNextBurstShot = gpGlobals->curtime + weaponInfo.GetBurstModeTimeBetweenShots( GetEconItemView() );
	}
	else
	{
		m_fNextBurstShot = 0.0f;
	}

	// update accuracy
	m_fAccuracyPenalty += weaponInfo.GetInaccuracyFire( GetEconItemView(), m_weaponMode );

	// table driven recoil
	Recoil( Secondary_Mode );

	++pPlayer->m_iShotsFired;
	m_flRecoilIndex += 1.0f;
	--m_iClip1;
}

bool CWeaponCSBaseGun::CSBaseGunFire( float flCycleTime, CSWeaponMode weaponMode )
{
	CCSPlayer *pPlayer = GetPlayerOwner();
	if ( !pPlayer )
		return false;

	const CCSWeaponInfo& weaponInfo = GetCSWpnData();

	if ( m_iClip1 == 0 )
	{
		if ( m_bFireOnEmpty )
		{
			PlayEmptySound();

			m_iNumEmptyAttacks++;

			// NOTE[pmf]: we don't want to actually play the dry fire animations, as most seem to depict the weapon actually firing.
			// SendWeaponAnim( ACT_VM_DRYFIRE );

			//++pPlayer->m_iShotsFired;	// don't play "auto" empty clicks -- make the player release the trigger before clicking again
			m_flNextPrimaryAttack = gpGlobals->curtime + 0.2f;

			if ( IsRevolver() )
			{
				m_flNextPrimaryAttack = m_flNextSecondaryAttack = gpGlobals->curtime + GetCycleTime( weaponMode );
				BaseClass::SendWeaponAnim_Impl( ACT_VM_DRYFIRE ); // empty!
			}

		}

		return false;
	}

	float flCurAttack = CalculateNextAttackTime( flCycleTime );

	if ( (GetWeaponType() != WEAPONTYPE_SNIPER_RIFLE && IsZoomed()) || (IsRevolver() && weaponMode == Secondary_Mode) )
	{
		SendWeaponAnim( ACT_VM_SECONDARYATTACK );
	}
	else if ( IsRevolver() )
	{
		BaseClass::SendWeaponAnim_Impl( ACT_VM_PRIMARYATTACK );
	}
	else
	{
		SendWeaponAnim( ACT_VM_PRIMARYATTACK );
	}

	// player "shoot" animation
	pPlayer->SetAnimation( PLAYER_ATTACK1 );

	uint16 nItemDefIndex = GetEconItemView()->GetItemIndex();

	FX_FireBullets(
		pPlayer->entindex(),
		nItemDefIndex,
		pPlayer->Weapon_ShootPosition(),
		pPlayer->GetFinalAimAngle(),
		GetCSWeaponID(),
		weaponMode,
		CBaseEntity::GetPredictionRandomSeed(  ) & 255,
		GetInaccuracy(),
		GetSpread(), 
		GetAccuracyFishtail(),
		flCurAttack,
		(HasSilencer() && IsSilenced()) ? SPECIAL1 : SINGLE,
		m_flRecoilIndex );

	DoFireEffects();

	SetWeaponIdleTime( gpGlobals->curtime + weaponInfo.GetTimeToIdleAfterFire( GetEconItemView() ) );

	// update accuracy
	m_fAccuracyPenalty += weaponInfo.GetInaccuracyFire( GetEconItemView(), weaponMode );

	// table driven recoil
	Recoil( weaponMode );

	++pPlayer->m_iShotsFired;
	m_flRecoilIndex += 1.0f;
	--m_iClip1;

	return true;
}

bool CWeaponCSBaseGun::IsFullAuto_Impl() const
{ 
	if ( BaseClass::IsFullAuto_Impl() )
	{
		return !IsInBurstMode(); 
	}
	else
	{
		return false;
	}
}

void CWeaponCSBaseGun::DoFireEffects()
{
	if ( IsSilenced() )
		return;

	CCSPlayer *pPlayer = GetPlayerOwner();

	if ( pPlayer )
		pPlayer->DoMuzzleFlash();
}

bool CWeaponCSBaseGun::Reload_Impl()
{
	CCSPlayer *pPlayer = GetPlayerOwner();
	if ( !pPlayer )
		return false;

	if ( GetReserveAmmoCount( AMMO_POSITION_PRIMARY ) <= 0 )
		return false;

	int iResult = 0;

		iResult = DefaultReload( GetMaxClip1(), GetMaxClip2(), m_iReloadActivityIndex );

	if ( !iResult )
		return false;

	pPlayer->SetAnimation( PLAYER_RELOAD );

	if ( HasZoom() )
	{
		m_zoomLevel = 0;
		m_weaponMode = Primary_Mode;
	}

	if ( pPlayer->GetFOV() != pPlayer->GetDefaultFOV() && pPlayer->m_bIsScoped)
	{
		pPlayer->SetFOV( pPlayer, pPlayer->GetDefaultFOV(), 0.0f );
		pPlayer->m_bIsScoped = false;
	}

	pPlayer->m_iShotsFired = 0;
	m_flRecoilIndex += 1.0f;

	return BaseClass::Reload_Impl();
}

void CWeaponCSBaseGun::WeaponIdle_Impl()
{
	if (m_flTimeWeaponIdle > gpGlobals->curtime)
		return;

	// only idle if the slid isn't back
	if ( m_iClip1 != 0 )
	{
		SetWeaponIdleTime( gpGlobals->curtime + GetCSWpnData().GetIdleInterval( GetEconItemView() ) );

		//silencers are bodygroups, so there is no longer a silencer-specific idle.
		SendWeaponAnim( ACT_VM_IDLE );
	}
}

bool CWeaponCSBaseGun::Holster_Impl( CBaseCombatWeapon *pSwitchingTo )
{
	// re-deploying the weapon is punishment enough for canceling a silencer attach/detach before completion
	if ( (GetActivity() == ACT_VM_ATTACH_SILENCER && m_bSilencerOn == false) ||
		 (GetActivity() == ACT_VM_DETACH_SILENCER && m_bSilencerOn == true ) )
	{
		m_flDoneSwitchingSilencer = gpGlobals->curtime;
		m_flNextSecondaryAttack = gpGlobals->curtime;
		m_flNextPrimaryAttack = gpGlobals->curtime;
	}

	if ( HasZoom() )
	{
		m_zoomLevel = 0;
		m_weaponMode = Primary_Mode;
	}

	// not sure we want to fully support animation cancelling
	if ( m_bInReload && !m_bReloadVisuallyComplete )
	{
		m_flNextPrimaryAttack = m_flNextSecondaryAttack = gpGlobals->curtime;
	}
	return BaseClass::Holster_Impl(pSwitchingTo);
}

bool CWeaponCSBaseGun::Deploy_Impl()
{
	// don't allow weapon switching to shortcut cycle time (quickswitch exploit)
	float fOldNextPrimaryAttack	= m_flNextPrimaryAttack;
	float fOldNextSecondaryAttack = m_flNextSecondaryAttack;

	m_flDoneSwitchingSilencer = 0.0f;
	m_iBurstShotsRemaining = 0;
	m_fNextBurstShot = 0.0f;

	if ( !BaseClass::Deploy_Impl() )
		return false;

	if ( HasZoom() )
	{
		m_zoomLevel = 0;
		m_weaponMode = Primary_Mode;
	}

	if ( IsRevolver() )
	{
		m_weaponMode = Secondary_Mode;
	}

	m_flNextPrimaryAttack	= Max( m_flNextPrimaryAttack.Get(), fOldNextPrimaryAttack );
	m_flNextSecondaryAttack	= Max( m_flNextSecondaryAttack.Get(), fOldNextSecondaryAttack );
	return true;
}

bool CWeaponCSBaseGun::HasZoom_Impl()
{
	return GetZoomLevels() != 0;
}

CCSWeaponInfo const	& CWeaponCSBaseGun::GetCSWpnData_Impl() const
{
	if ( m_pWeaponInfo != nullptr )
		return *m_pWeaponInfo;
	else
		return BaseClass::GetCSWpnData_Impl();
}

bool CWeaponCSBaseGun::IsInBurstMode() const
{
	return m_bBurstMode;
}

bool CWeaponCSBaseGun::IsZoomed_Impl( void ) const
{
	return ( m_zoomLevel > 0 );
}
