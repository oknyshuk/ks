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

using namespace ::ks::reflect;

// Purpose: Laser Rifle & Shield combo

// CS-PRO TEST CHANGE: instant movement inaccuracy, curve exponent x^0.25
static constexpr auto MOVEMENT_WALK_CURVE01_EXPONENT = 0.85;
static constexpr auto MOVEMENT_CURVE01_EXPONENT = 0.25;

static constexpr auto SILENCER_VISIBLE = 0;
static constexpr auto SILENCER_HIDDEN = 1;

	extern IVModelInfo* modelinfo;

extern ConVar crosshair;

extern WeaponRecoilData g_WeaponRecoilData;

extern ConVar cl_righthand;
extern ConVar mp_weapons_allow_map_placed;
extern ConVar mp_weapons_glow_on_ground;
extern ConVar sv_jump_impulse;

ConVar weapon_land_dip_amt( side_registry(), "weapon_land_dip_amt", "20.0", FCVAR_DEVELOPMENTONLY | FCVAR_CHEAT | FCVAR_REPLICATED, "The amount the gun should dip when the player lands after a jump." );

ConVar weapon_recoil_decay1( side_registry(), "weapon_recoil_decay1_exp", "3.5", FCVAR_RELEASE | FCVAR_CHEAT | FCVAR_REPLICATED, "Decay factor exponent for weapon recoil" );
ConVar weapon_recoil_decay2_exp( side_registry(), "weapon_recoil_decay2_exp", "8", FCVAR_RELEASE | FCVAR_CHEAT | FCVAR_REPLICATED, "Decay factor exponent for weapon recoil" );
ConVar weapon_recoil_decay2_lin( side_registry(), "weapon_recoil_decay2_lin", "18", FCVAR_RELEASE | FCVAR_CHEAT | FCVAR_REPLICATED, "Decay factor (linear term) for weapon recoil" );
ConVar weapon_recoil_vel_decay( side_registry(), "weapon_recoil_vel_decay", "4.5", FCVAR_RELEASE | FCVAR_CHEAT | FCVAR_REPLICATED, "Decay factor for weapon recoil velocity" );

ConVar weapon_recoil_decay_coefficient( side_registry(), "weapon_recoil_decay_coefficient", "2.0", FCVAR_RELEASE | FCVAR_CHEAT | FCVAR_REPLICATED, "" );

ConVar weapon_accuracy_nospread( side_registry(), "weapon_accuracy_nospread", "0", FCVAR_RELEASE | FCVAR_CHEAT | FCVAR_REPLICATED, "Disable weapon inaccuracy spread" );
ConVar weapon_recoil_cooldown( side_registry(), "weapon_recoil_cooldown", "0.55", FCVAR_RELEASE | FCVAR_CHEAT | FCVAR_REPLICATED, "DEPRECATED. Recoil now decays using weapon_recoil_decay_coefficient");
ConVar weapon_recoil_scale( side_registry(), "weapon_recoil_scale", "2.0", FCVAR_RELEASE | FCVAR_CHEAT | FCVAR_REPLICATED, "Overall scale factor for recoil. Used to reduce recoil on specific platforms");
ConVar weapon_recoil_scale_motion_controller( side_registry(), "weapon_recoil_scale_motion_controller", "1.0", FCVAR_RELEASE | FCVAR_CHEAT |FCVAR_REPLICATED, "Overall scale factor for recoil. Used to reduce recoil.  Only for motion controllers");
ConVar weapon_air_spread_scale( side_registry(), "weapon_air_spread_scale", "1.0", FCVAR_RELEASE | FCVAR_CHEAT | FCVAR_REPLICATED, "Scale factor for jumping inaccuracy, set to 0 to make jumping accuracy equal to standing", true, 0.0f, false, 1.0f );

ConVar weapon_legacy_recoiltable( side_registry(), "weapon_legacy_recoiltable", "0", FCVAR_REPLICATED | FCVAR_DEVELOPMENTONLY );
ConVar weapon_reticle_knife_show( side_registry(), "weapon_reticle_knife_show", "0", FCVAR_RELEASE | FCVAR_REPLICATED, "When enabled will show knife reticle on clients. Used for game modes requiring target id display when holding a knife." );

ConVar weapon_auto_cleanup_time( side_registry(), "weapon_auto_cleanup_time", "0", FCVAR_RELEASE | FCVAR_REPLICATED, "If set to non-zero, weapons will delete themselves after the specified time (in seconds) if no players are near." );
ConVar weapon_max_before_cleanup( side_registry(), "weapon_max_before_cleanup", "0", FCVAR_RELEASE | FCVAR_REPLICATED, "If set to non-zero, will remove the oldest dropped weapon to maintain the specified number of dropped weapons in the world." );



void TE_DynamicLight( IRecipientFilter& filter, float delay,
	const Vector* org, int r, int g, int b, int exponent, float radius, float time, float decay, int nLightIndex = LIGHT_INDEX_TE_DYNAMIC );
IMPLEMENT_NETWORKCLASS_ALIASED( WeaponCSBase, DT_WeaponCSBase )

IMPLEMENT_REFLECT_TABLE( CWeaponCSBase, DT_WeaponCSBase );

LINK_ENTITY_TO_CLASS_ALIASED( weapon_cs_base, WeaponCSBase );

inline constexpr const char *REMOVEUNOWNEDWEAPON_THINK_CONTEXT = "WeaponCSBase_RemoveUnownedWeaponThink";
static constexpr auto REMOVEUNOWNEDWEAPON_THINK_INTERVAL = 0.2;
static constexpr auto REMOVEUNOWNEDWEAPON_THINK_REMOVE = 3;

	IMPLEMENT_REFLECT_DATAMAP( CWeaponCSBase )

// must be included after the above macros

// ----------------------------------------------------------------------------- //
// CWeaponCSBase implementation.
// ----------------------------------------------------------------------------- //
CWeaponCSBase::CWeaponCSBase()
{
	m_nWeaponID = WEAPON_NONE;
	SetPredictionEligible( true );
	m_nextOwnerTouchTime = 0.0f;
	m_nextPrevOwnerTouchTime = 0.0f;
	m_hPrevOwner = nullptr;
	AddSolidFlags( FSOLID_TRIGGER ); // Nothing collides with these but it gets touches.

	m_bCanBePickedUp = true;

	m_fAccuracyPenalty = 0.0f;
	m_fLastShotTime = 0.0f;
	m_weaponMode = Primary_Mode;
	m_fAccuracySmoothedForZoom = 0.0f;
	m_fScopeZoomEndTime = 0.0f;
	m_bBurstMode = false;

	ResetPostponeFireReadyTime();

	m_bWasOwnedByCT = false;
	m_bWasOwnedByTerrorist = false;

	m_iDefaultExtraAmmo = 0;
	m_bFiredOutOfAmmoEvent = false;
	m_numRemoveUnownedWeaponThink = 0;

	m_nEconItemDefIndex = 0;
	m_bReloadVisuallyComplete = false;

	m_bSilencerOn = false;
	m_flDoneSwitchingSilencer = 0.0f;

	m_iOriginalTeamNumber = 0;

	ResetGunHeat();

	m_iIronSightMode = IronSight_should_approach_unsighted;
	m_IronSightController = nullptr;
	UpdateIronSightController();

}

CWeaponCSBase::~CWeaponCSBase()
{

	delete m_IronSightController;
	m_IronSightController = nullptr;

	if ( CSGameRules() )
		CSGameRules()->RemoveDroppedWeaponFromList( this );
}

void CWeaponCSBase::ResetGunHeat()
{

}

bool CWeaponCSBase::KeyValue_Impl( const char *szKeyName, const char *szValue )
{
	if ( !BaseClass::KeyValue_Impl( szKeyName, szValue ) )
	{
		if ( FStrEq( szKeyName, "ammo" ) )
		{
			int bullets = std::atoi( szValue );
			if ( bullets < 0 )
				return false;

			m_iDefaultExtraAmmo = bullets;

			return true;
		}
	}

	return false;
}

bool CWeaponCSBase::IsPredicted_Impl() const
{
	return true;
}

bool CWeaponCSBase::IsPistol() const
{
	return GetWeaponType() == WEAPONTYPE_PISTOL;
}

bool CWeaponCSBase::PlayEmptySound()
{
	//MIKETODO: certain weapons should override this to make it empty:
	//	C4
	//	Flashbang
	//	HE Grenade
	//	Smoke grenade

	CPASAttenuationFilter filter( this );
	filter.UsePredictionRules();

	if ( IsPistol() )
	{
		EmitSound( filter, entindex(), "Default.ClipEmpty_Pistol" );
	}
	else
	{
		EmitSound( filter, entindex(), "Default.ClipEmpty_Rifle" );
	}

	return 0;
}

const char *CWeaponCSBase::GetShootSound_Impl( int iIndex ) const
{
	CEconItemView *pItem = ( (CWeaponCSBase *)this )->GetEconItemView();
	if ( pItem && pItem->IsValid() )
	{
		const char *pszSound = pItem->GetStaticData()->GetWeaponReplacementSound( (WeaponSound_t)iIndex );
		if ( pszSound )
		{
			return pszSound;
		}
	}

	return BaseClass::GetShootSound_Impl(iIndex);
}

const char *CWeaponCSBase::GetPlayerAnimationExtension( void ) const
{
	CEconItemView *pItem = ( (CWeaponCSBase *)this )->GetEconItemView();
	if ( pItem && pItem->IsValid() )
	{
		return GetCSWpnData().GetPlayerAnimationExtension( pItem );
	}

	return GetCSWpnData().GetPlayerAnimationExtension();
}

const char *CWeaponCSBase::GetAddonModel( void ) const
{
	CEconItemView *pItem = ( (CWeaponCSBase *)this )->GetEconItemView();
	if ( pItem && pItem->IsValid() )
	{
		return GetCSWpnData().GetAddonModel( pItem );
	}

	return GetCSWpnData().GetAddonModel();
}

CCSPlayer* CWeaponCSBase::GetPlayerOwner() const
{
	return entity_cast<CCSPlayer>( GetOwner() );
}

void CWeaponCSBase::AddToPriorOwnerList( CCSPlayer* pPlayer )
{
	if ( !IsAPriorOwner( pPlayer ) )
	{
		// Add player to prior owner list
		m_PriorOwners.push_back( pPlayer );
	}
}

void CWeaponCSBase::AddPriorOwner( CCSPlayer* pPlayer )
{
	if ( pPlayer )
	{
		if ( !IsAPriorOwner( pPlayer ) )
			AddToPriorOwnerList( pPlayer );

		// Assign the team that once owned this weapon
		if ( pPlayer->GetTeamNumber() == TEAM_CT )
		{
			m_bWasOwnedByCT = true;
		}
		else if ( pPlayer->GetTeamNumber() == TEAM_TERRORIST )
		{
			m_bWasOwnedByTerrorist = true;
		}
	}
}

bool CWeaponCSBase::WasOwnedByTeam( int teamNumber )
{
	// Verify if the incoming team matches the team of a previous owner
	switch ( teamNumber )
	{
	case TEAM_CT:
		return m_bWasOwnedByCT;

	case TEAM_TERRORIST:
		return m_bWasOwnedByTerrorist;
	}

	return false;
}

bool CWeaponCSBase::IsAPriorOwner( CCSPlayer* pPlayer ) const
{
	return ( ks::find_index( m_PriorOwners, pPlayer ) != -1 );
}

void CWeaponCSBase::SecondaryAttack_Impl( void )
{
	CCSPlayer *pPlayer = GetPlayerOwner();

	if ( !pPlayer )
		return;

	if ( pPlayer->HasShield() == false )
		 BaseClass::SecondaryAttack_Impl();
	else
	{
		pPlayer->SetShieldDrawnState( !pPlayer->IsShieldDrawn() );

		if ( pPlayer->IsShieldDrawn() )
			 SendWeaponAnim( ACT_SHIELD_UP );
		else
			 SendWeaponAnim( ACT_SHIELD_DOWN );

		m_flNextSecondaryAttack = gpGlobals->curtime + 0.4;
		m_flNextPrimaryAttack = gpGlobals->curtime + 0.4;
	}
}

bool CWeaponCSBase::SendWeaponAnim_Impl( int iActivity )
{

	return BaseClass::SendWeaponAnim_Impl( iActivity );
}

void CWeaponCSBase::SendViewModelAnim_Impl( int nSequence )
{
	CCSPlayer *pPlayer = GetPlayerOwner();
	if ( !pPlayer || pPlayer->IsTaunting() || pPlayer->IsLookingAtWeapon() )
		return;

	CBaseViewModel *vm = pPlayer->GetViewModel( m_nViewModelIndex );
	if (vm)
	{
		bool bIsLookingAt = ( vm->GetSequence() != ACT_INVALID && V_stristr( vm->GetSequenceName(vm->GetSequence()), "lookat" ) );

		if ( vm->GetCycle() < 0.98f && bIsLookingAt && V_stristr( vm->GetSequenceName( nSequence ), "idle" ) )
		{
			// Don't switch from taunt to idle
			return;
		}

	}

	BaseClass::SendViewModelAnim_Impl( nSequence );
}

// Common code put here to support separate zoom from silencer/burst
void CWeaponCSBase::CallSecondaryAttack()
{
	CCSPlayer *pPlayer = GetPlayerOwner();

	if ( !pPlayer )
		return;

	if ( m_iClip2 != -1 && !GetReserveAmmoCount( AMMO_POSITION_SECONDARY ) )
	{
		m_bFireOnEmpty = true;
	}

	if ( pPlayer->HasShield() )
		CWeaponCSBase::SecondaryAttack_Impl();
	else
		SecondaryAttack();
}

void CWeaponCSBase::UpdateGunHeat( float heat, int iAttachmentIndex )
{

}

void CWeaponCSBase::ItemPostFrame_Impl()
{
	CCSPlayer *pPlayer = GetPlayerOwner();

	if ( !pPlayer )
		return;

	UpdateAccuracyPenalty();

	UpdateShieldState();

	if ( ( m_bInReload ) && ( pPlayer->m_flNextAttack <= gpGlobals->curtime ))
	{
		// the AE_WPN_COMPLETE_RELOAD event should handle the stocking the clip, but in case it's missing, we can do it here as well
		int j = std::min( GetMaxClip1() - m_iClip1, GetReserveAmmoCount( AMMO_POSITION_PRIMARY ) );
		// Add them to the clip
		m_iClip1 += j;
		GiveReserveAmmo( AMMO_POSITION_PRIMARY, -j, true );

		m_bInReload = false;
	}

	if ( (pPlayer->m_nButtons & IN_ATTACK ) && ( m_flNextPrimaryAttack <= gpGlobals->curtime ) )
	{
		ItemPostFrame_ProcessPrimaryAttack( pPlayer );
	}
	else if ( ( pPlayer->m_nButtons & IN_ZOOM ) && ( m_flNextSecondaryAttack <= gpGlobals->curtime ) )
	{
		if ( ItemPostFrame_ProcessZoomAction( pPlayer ) )
			pPlayer->m_nButtons &= ~IN_ZOOM;
	}
	else if ( (pPlayer->m_nButtons & IN_ATTACK2 ) && ( m_flNextSecondaryAttack <= gpGlobals->curtime ))
	{
		if ( ItemPostFrame_ProcessSecondaryAttack( pPlayer ) )
			pPlayer->m_nButtons &= ~IN_ATTACK2;
	}
	else if ( pPlayer->m_nButtons & IN_RELOAD && GetMaxClip1() != WEAPON_NOCLIP && !m_bInReload && m_flNextPrimaryAttack < gpGlobals->curtime )
	{
		ItemPostFrame_ProcessReloadAction( pPlayer );
	}
	else if ( !( pPlayer->m_nButtons & ( IN_ATTACK|IN_ATTACK2|IN_ZOOM ) ) )
	{
		ItemPostFrame_ProcessIdleNoAction( pPlayer );
	}
}

void CWeaponCSBase::ItemPostFrame_ProcessPrimaryAttack( CCSPlayer *pPlayer )
{
	if ( ( m_iClip1 == 0 ) || ( GetMaxClip1() == -1 && !GetReserveAmmoCount( AMMO_POSITION_PRIMARY ) ) )
	{
		m_bFireOnEmpty = true;
	}

	if ( CSGameRules()->IsFreezePeriod() )	// Can't shoot during the freeze period
		return;

	if ( pPlayer->m_bIsDefusing )
		return;

	if ( pPlayer->State_Get() != STATE_ACTIVE )
		return;

	if ( pPlayer->IsShieldDrawn() )
		return;

	// don't repeat fire if this is not a full auto weapon or it's clip is empty
	if ( pPlayer->m_iShotsFired > 0 && ( !IsFullAuto() || m_iClip1 == 0 ) )
		return;

	// ignore attack if we're waiting for the attack button to be released
	if ( pPlayer->m_bWaitForNoAttack )
		return;

	if ( !CanPrimaryAttack() )
		return;

	if ( IsRevolver() ) // holding primary, will fire when time is elapsed
	{

		// don't allow a rapid fire shot instantly in the middle of a haul back hold, let the hammer return first
		m_flNextSecondaryAttack = gpGlobals->curtime + 0.25f;

		if ( GetActivity() != ACT_VM_HAULBACK )
		{
			ResetPostponeFireReadyTime();
			BaseClass::SendWeaponAnim_Impl( ACT_VM_HAULBACK );
			return;
		}

		m_weaponMode = Primary_Mode;

		if ( !IsPostponFireReadyTimeElapsed() )
			return;

		if ( m_bFireOnEmpty )
		{
			ResetPostponeFireReadyTime();
			m_flNextPrimaryAttack = m_flNextSecondaryAttack = gpGlobals->curtime + 0.5f;
		}

		// we're going to fire after this point

	}

	PrimaryAttack();
	m_fLastShotTime = gpGlobals->curtime;

	if ( IsRevolver() )
	{
		// we just fired.
		// there's a bit of a cool-off before you can alt-fire at normal alt-fire rate
		m_flNextSecondaryAttack = gpGlobals->curtime + ( GetCycleTime( Secondary_Mode ) * 1.7f );
	}
}

bool CWeaponCSBase::ItemPostFrame_ProcessZoomAction( CCSPlayer *pPlayer )
{
	if ( IsRevolver() )	// Revolver treats zoom as secondary fire
		return ItemPostFrame_ProcessSecondaryAttack( pPlayer );

	if ( HasZoom() || IsKindOf( WEAPONTYPE_KNIFE ) )
	{
		CallSecondaryAttack();
	}
	return true;
}

bool CWeaponCSBase::ItemPostFrame_ProcessSecondaryAttack( CCSPlayer *pPlayer )
{
	if ( IsRevolver() )
	{
		if ( CSGameRules()->IsFreezePeriod() )	// you can't fire the revolver in freezetime
			return false;

		if ( pPlayer->m_bIsDefusing )
			return false;

		if ( pPlayer->State_Get() != STATE_ACTIVE )
			return false;

		if ( ( m_iClip1 == 0 ) || ( GetMaxClip1() == -1 && !GetReserveAmmoCount( AMMO_POSITION_PRIMARY ) ) )
		{
			m_bFireOnEmpty = true;
		}

		m_weaponMode = Secondary_Mode;

		if ( !m_bFireOnEmpty )
		{
			ResetPostponeFireReadyTime();

			if ( GetActivity() == ACT_VM_HAULBACK )
			{
				BaseClass::SendWeaponAnim_Impl( ACT_VM_IDLE );
				return false;
			}
		}

		if ( pPlayer->m_iShotsFired > 0 ) // revolver secondary isn't full-auto even though primary is
			return false; // shots fired is zeroed when the buttons release

		if ( m_bFireOnEmpty )
		{
			if ( GetActivity() != ACT_VM_HAULBACK )
			{
				ResetPostponeFireReadyTime();
				BaseClass::SendWeaponAnim_Impl( ACT_VM_HAULBACK );
				return false;
			}

			if ( !IsPostponFireReadyTimeElapsed() )
				return false;
		}
	}

	CallSecondaryAttack();
	return true;
}

void CWeaponCSBase::ItemPostFrame_ProcessReloadAction( CCSPlayer *pPlayer )
{
	// reload when reload is pressed, or if no buttons are down and weapon is empty.

	//MIKETODO: add code for shields...
	//if ( !FBitSet( m_iWeaponState, WPNSTATE_SHIELD_DRAWN ) )

	ItemPostFrame_RevolverResetHaulback();

	if ( !pPlayer->IsShieldDrawn() )
	{
		if ( Reload() )
		{
			// allow the bots to react to the reload
			pPlayer->SetHasReloaded();
			IGameEvent * event = gameeventmanager->CreateEvent( "weapon_reload" );
			if ( event )
			{
				event->SetInt( "userid", pPlayer->GetUserID() );
				gameeventmanager->FireEvent( event );
			}
		}
	}
}

void CWeaponCSBase::ItemPostFrame_ProcessIdleNoAction( CCSPlayer *pPlayer )
{
	ItemPostFrame_RevolverResetHaulback();

	// no fire buttons down
	m_bFireOnEmpty = false;

	// we can fire after this
	pPlayer->m_bWaitForNoAttack = false;

	// set the shots fired to 0 after the player releases a button
	pPlayer->m_iShotsFired = 0;

	if ( CSGameRules() && CSGameRules()->IsPlayingTraining() )
	{
		if ( !m_bFiredOutOfAmmoEvent && m_iClip1 == 0 && !m_bInReload && !pPlayer->GetAmmoCount( GetPrimaryAmmoType() ) )
		{
			IGameEvent * event = gameeventmanager->CreateEvent( "weapon_outofammo" );
			if ( event )
			{
				m_bFiredOutOfAmmoEvent = true;
				event->SetInt( "userid", pPlayer->GetUserID() );
				gameeventmanager->FireEvent( event );
			}
		}
	}

	if ( gpGlobals->curtime > m_flNextPrimaryAttack && m_iClip1 == 0 && IsUseable() && !( GetWeaponFlags() & ITEM_FLAG_NOAUTORELOAD ) && !m_bInReload )
	{
		// Reload if current clip is empty and weapon has waited as long as it has to after firing
		Reload();
		pPlayer->SetHasReloaded();
		return;
	}

	UpdateIronSightController();
	if ( m_iIronSightMode == IronSight_viewmodel_is_deploying && GetActivity() != GetDeployActivity() )
	{
		m_iIronSightMode = IronSight_should_approach_unsighted;
	}

	WeaponIdle();
}

void CWeaponCSBase::ItemPostFrame_RevolverResetHaulback()
{
	if ( IsRevolver() ) // not holding any weapon buttons
	{
		m_weaponMode = Secondary_Mode;
		ResetPostponeFireReadyTime();
		if ( GetActivity() == ACT_VM_HAULBACK )
		{
			BaseClass::SendWeaponAnim_Impl( ACT_VM_IDLE );
		}
	}
}

void CWeaponCSBase::ItemBusyFrame_Impl()
{
	UpdateAccuracyPenalty();

	CCSPlayer *pPlayer = GetPlayerOwner();
	if ( pPlayer && !( pPlayer->m_nButtons & ( IN_ATTACK|IN_ATTACK2|IN_ZOOM ) ) )
	{
		// we can fire after this
		pPlayer->m_bWaitForNoAttack = false;
	}

	BaseClass::ItemBusyFrame_Impl();
}

float CWeaponCSBase::GetInaccuracy() const
{
	CCSPlayer *pPlayer = GetPlayerOwner();
	if ( !pPlayer )
		return 0.0f;

	if ( weapon_accuracy_nospread.GetBool() )
		return 0.0f;

	const CCSWeaponInfo& weaponInfo = GetCSWpnData();

	float fMaxSpeed = GetMaxSpeed();
	if ( fMaxSpeed == 0.0f )
		fMaxSpeed = GetCSWpnData().GetMaxSpeed( GetEconItemView(), 0 );

	float fAccuracy = m_fAccuracyPenalty;

	// CS-PRO TEST FEATURE
	// Adding movement penalty here results in an instaneous penalty that doesn't persist.
	float flVerticalSpeed = abs( pPlayer->GetAbsVelocity().z );

	float flMovementInaccuracyScale = RemapValClamped(pPlayer->GetAbsVelocity().Length2D(),
		fMaxSpeed * CS_PLAYER_SPEED_DUCK_MODIFIER,
		fMaxSpeed * 0.95f,							// max out at 95% of run speed to avoid jitter near max speed
		0.0f, 1.0f );

	if ( flMovementInaccuracyScale > 0.0f )
	{
		// power curve only applies at speeds greater than walk
		if (( true ) && ( pPlayer->m_bIsWalking ) )
		{
			//flMovementInaccuracyScale *= 1.0;	// reduce inaccuracy when walking or slower. This is commented out because at 1.0, it's a noop but preserved in case a different value is desired.
			//flMovementInaccuracyScale = powf( flMovementInaccuracyScale, float( MOVEMENT_WALK_CURVE01_EXPONENT ) );
		}
		else
		{
			flMovementInaccuracyScale = std::powf( flMovementInaccuracyScale, float( MOVEMENT_CURVE01_EXPONENT ));
		}

		fAccuracy += flMovementInaccuracyScale * weaponInfo.GetInaccuracyMove( GetEconItemView(), m_weaponMode );
	}

	// If we are in the air/on ladder, add inaccuracy based on vertical speed (maximum accuracy at apex of jump)
	if ( pPlayer->GetGroundEntity() == nullptr )
	{
		float flInaccuracyJumpInitial = weaponInfo.GetInaccuracyJumpInitial( GetEconItemView() ) * weapon_air_spread_scale.GetFloat();
		static const float kMaxFallingPenalty = 2.0f;	// Accuracy is never worse than 2x starting penalty

		// Use sqrt here to make the curve more "sudden" around the accurate point at the apex of the jump
		float fSqrtMaxJumpSpeed = std::sqrtf( sv_jump_impulse.GetFloat() );
		float fSqrtVerticalSpeed = sqrtf( flVerticalSpeed );

		float flAirSpeedInaccuracy = RemapVal( fSqrtVerticalSpeed,
			fSqrtMaxJumpSpeed * 0.25f,	// Anything less than 6.25% of maximum speed has no additional accuracy penalty for z-motion (6.25% = .25 * .25)
			fSqrtMaxJumpSpeed,			// Penalty at max jump speed
			0.0f,						// No movement-related penalty when close to stopped
			flInaccuracyJumpInitial );	// Movement-penalty at start of jump

		// Clamp to min/max values.  (Don't use RemapValClamped because it makes clamping to > kJumpMovePenalty hard)
		if ( flAirSpeedInaccuracy < 0 )
			flAirSpeedInaccuracy = 0;
		else if ( flAirSpeedInaccuracy > ( kMaxFallingPenalty * flInaccuracyJumpInitial ) )
			flAirSpeedInaccuracy = kMaxFallingPenalty * flInaccuracyJumpInitial;

		// Apply air velocity inaccuracy penalty
		// (There is an additional penalty for being in the air at all applied in UpdateAccuracyPenalty())
		fAccuracy += flAirSpeedInaccuracy;
	}

	if ( fAccuracy > 1.0f )
		fAccuracy = 1.0f;

	return fAccuracy;
}

int CWeaponCSBase::GetRecoilSeed( void ) const
{
	CEconItemView *pItem = ( (CWeaponCSBase *)this )->GetEconItemView();
	if ( pItem->IsValid() )
	{
		return GetCSWpnData().GetRecoilSeed( pItem );
	}

	return GetCSWpnData().GetRecoilSeed();
}

const CCSWeaponInfo &CWeaponCSBase::GetCSWpnData_Impl() const
{
	// If we don't have a weapon file the below code will do a bogus cast.
	// There is a ton of code that assumes this function can't fail so if somebody
	// is bored they can do a massive find/replace and allow this function to return null.
	// For now, just crash now instead of creating a time bomb for later.
	if ( GetWeaponFileInfoHandle() == GetInvalidWeaponInfoHandle() )
	{
		CFmtStr outputStr( "Weapon '%s' script file not found, but its data was accessed. This error is fatal.\n", GetName() ? GetName() : "<unknown>" );
		contract_assert( 0 );
	}

	const CCSWeaponInfo *pWeaponInfo = &GetWpnData();
	const CCSWeaponInfo *pCSInfo = static_cast< const CCSWeaponInfo* >( pWeaponInfo );
	return *pCSInfo;
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
const char *CWeaponCSBase::GetViewModel_Impl( int /*viewmodelindex = 0 -- this is ignored in the base class here*/ ) const
{
	CCSPlayer *pOwner = GetPlayerOwner();

	if ( pOwner == nullptr )
	{
		 return BaseClass::GetViewModel_Impl();
	}

	if ( pOwner->HasShield() && CanBeUsedWithShield() )
		 return GetShieldViewModel();
	else
		 return BaseClass::GetViewModel_Impl();
}

// bool CWeaponCSBase::AllowTaunts( void )
// {
// 	//return true; // hack: all weapons can taunt for now
// 	return CALL_ATTRIB_HOOK_BOOL( taunt_id );
// }

void CWeaponCSBase::Precache_Impl( void )
{
	BaseClass::Precache_Impl();

	if ( GetSilencerModel()[0] != 0 )
	{
		PrecacheModel( GetSilencerModel() );
	}

	PrecacheScriptSound( "Default.ClipEmpty_Pistol" );
	PrecacheScriptSound( "Default.ClipEmpty_Rifle" );
	if ( GetZoomInSound() && GetZoomInSound()[0] )
	{
		PrecacheScriptSound( GetZoomInSound() );
	}
	if ( GetZoomOutSound() && GetZoomOutSound()[0] )
	{
		PrecacheScriptSound( GetZoomOutSound() );
	}

	const char *pMuzzleFlashEffectName_1stPerson = GetCSWpnData().GetMuzzleFlashEffectName_1stPerson( GetEconItemView() );
	if ( pMuzzleFlashEffectName_1stPerson && pMuzzleFlashEffectName_1stPerson[0] )
	{
		PrecacheEffect( pMuzzleFlashEffectName_1stPerson );
	}

	const char *pMuzzleFlashEffectName_1stPersonAlt = GetCSWpnData().GetMuzzleFlashEffectName_1stPersonAlt( GetEconItemView() );
	if ( pMuzzleFlashEffectName_1stPersonAlt && pMuzzleFlashEffectName_1stPersonAlt[0] )
	{
		PrecacheEffect( pMuzzleFlashEffectName_1stPersonAlt );
	}

	const char *pMuzzleFlashEffectName_3rdPerson = GetCSWpnData().GetMuzzleFlashEffectName_3rdPerson( GetEconItemView() );
	if ( pMuzzleFlashEffectName_3rdPerson && pMuzzleFlashEffectName_3rdPerson[0] )
	{
		PrecacheEffect( pMuzzleFlashEffectName_3rdPerson );
	}

	const char *pMuzzleFlashEffectName_3rdPersonAlt = GetCSWpnData().GetMuzzleFlashEffectName_3rdPersonAlt( GetEconItemView() );
	if ( pMuzzleFlashEffectName_3rdPersonAlt && pMuzzleFlashEffectName_3rdPersonAlt[0] )
	{
		PrecacheEffect( pMuzzleFlashEffectName_3rdPersonAlt );
	}

	const char *pEjectBrassEffectName = GetCSWpnData().GetEjectBrassEffectName( GetEconItemView() );
	if ( pEjectBrassEffectName && pEjectBrassEffectName[0] )
	{
		PrecacheEffect( pEjectBrassEffectName );
	}

	const char *pHeatEffectName = GetCSWpnData().GetHeatEffectName( GetEconItemView() );
	if ( pHeatEffectName && pHeatEffectName[0] )
	{
		PrecacheEffect( pHeatEffectName );
	}

	PrecacheEffect( "gunshotsplash" );

}

Activity CWeaponCSBase::GetDeployActivity_Impl( void )
{
	CBaseCombatCharacter *pOwner = GetOwner();
	if (pOwner)
	{
		if ( GetReserveAmmoCount( AMMO_POSITION_PRIMARY ) <= 0 && LookupActivity( "ACT_VM_EMPTY_DRAW" ) > 0 )
		{
			return ACT_VM_EMPTY_DRAW;
		}
	}
	return ACT_VM_DRAW;
}

bool CWeaponCSBase::DefaultDeploy_Impl( char *szViewModel, char *szWeaponModel, int iActivity, char *szAnimExt )
{
	// Msg( "deploy %s at %f\n", GetClassname(), gpGlobals->curtime );
	CCSPlayer *pOwner = GetPlayerOwner();
	if ( !pOwner )
	{
		return false;
	}

	pOwner->SetAnimationExtension( szAnimExt );

	SetViewModel();
	SendWeaponAnim( GetDeployActivity() );

	pOwner->SetNextAttack( gpGlobals->curtime + SequenceDuration() );
	m_flNextPrimaryAttack	= gpGlobals->curtime;
	m_flNextSecondaryAttack	= gpGlobals->curtime;

	SetWeaponVisible( true );
	pOwner->SetShieldDrawnState( false );

	if ( pOwner->HasShield() == true )
		 SetWeaponModelIndex( SHIELD_WORLD_MODEL );
	else
		 SetWeaponModelIndex( szWeaponModel );

//#ifndef CLIENT_DLL
//	SetWeaponModules();
//#endif

	m_iIronSightMode = IronSight_viewmodel_is_deploying;

	return true;
}

void CWeaponCSBase::UpdateShieldState_Impl( void )
{
	//empty by default.
	CCSPlayer *pOwner = GetPlayerOwner();

	if ( pOwner == nullptr )
		 return;

	//ADRIANTODO
	//Make the hitbox set switches here!!!
	if ( pOwner->HasShield() == false )
	{

		pOwner->SetShieldDrawnState( false );
		//pOwner->SetHitBoxSet( 0 );
		return;
	}
	else
	{
		//pOwner->SetHitBoxSet( 1 );
	}
}

void CWeaponCSBase::SetWeaponModelIndex( const char *pName )
{
 	 m_iWorldModelIndex = modelinfo->GetModelIndex( pName );
}

bool CWeaponCSBase::CanBeSelected_Impl( void )
{
	if ( !VisibleInWeaponSelection() )
		return false;

	return true;
}

bool CWeaponCSBase::CanDeploy_Impl( void )
{
	CCSPlayer *pPlayer = GetPlayerOwner();
	if ( !pPlayer )
		return false;

	if ( pPlayer->HasShield() && CanBeUsedWithShield() == false )
		 return false;

	return BaseClass::CanDeploy_Impl();
}

float CWeaponCSBase::CalculateNextAttackTime( float fCycleTime )
{
	float fCurAttack = m_flNextPrimaryAttack;
	float fDeltaAttack = gpGlobals->curtime - fCurAttack;
	if ( fDeltaAttack < 0 || fDeltaAttack > gpGlobals->interval_per_tick )
	{
		fCurAttack = gpGlobals->curtime;
	}
	m_flNextSecondaryAttack = m_flNextPrimaryAttack = fCurAttack + fCycleTime;

	return fCurAttack;
}

bool CWeaponCSBase::Holster_Impl( CBaseCombatWeapon *pSwitchingTo )
{
	CCSPlayer *pPlayer = GetPlayerOwner();
	if ( !pPlayer )
		return false;

	if ( pPlayer )
		pPlayer->SetFOV( pPlayer, 0, 0.0f ); // reset the default FOV.

	if ( pPlayer )
		pPlayer->SetShieldDrawnState( false );

	ResetGunHeat();

	return BaseClass::Holster_Impl( pSwitchingTo );
}

bool CWeaponCSBase::Deploy_Impl()
{

	if ( GetIronSightController() )
		GetIronSightController()->SetState( IronSight_viewmodel_is_deploying );

	CCSPlayer *pPlayer = GetPlayerOwner();
	if ( pPlayer )
	{
		pPlayer->m_iShotsFired = 0;
		pPlayer->m_bResumeZoom = false;
		pPlayer->m_bIsScoped = false;
		pPlayer->SetFOV( pPlayer, 0 );
		pPlayer->m_bWaitForNoAttack = true;
	}
	m_fAccuracyPenalty = 0.0f;
//	m_iRecoilIndex = 0;	DEPRECATED
	m_flRecoilIndex = 0.0f;

	ResetGunHeat();

	return BaseClass::Deploy_Impl();
}

bool CWeaponCSBase::IsRemoveable_Impl()
{
	if ( BaseClass::IsRemoveable() == true )
	{
		if ( m_nextPrevOwnerTouchTime > gpGlobals->curtime || m_nextOwnerTouchTime > gpGlobals->curtime )
		{
			return false;
		}
	}

	// currently held or never had an owner (level designer placed)
	if ( GetOwner() || !m_hPrevOwner.m_Value.IsValid() )
		return false;

	return BaseClass::IsRemoveable();
}

void CWeaponCSBase::RemoveUnownedWeaponThink()
{
	// Keep thinking in case we need to remove ourselves
	SetContextThink( &CWeaponCSBase::RemoveUnownedWeaponThink, gpGlobals->curtime + REMOVEUNOWNEDWEAPON_THINK_INTERVAL, REMOVEUNOWNEDWEAPON_THINK_CONTEXT );

	if ( GetOwner() )	// owned weapons don't get deleted, reset counter
	{
		if ( m_numRemoveUnownedWeaponThink )
		{
			m_numRemoveUnownedWeaponThink = 0;
		}
		return;
	}

	if ( weapon_auto_cleanup_time.GetFloat() > 0  )
	{
		if ( !GetGroundEntity() )
			return; // gun is falling, and might land near a player - don't remove until we're on the ground

		float flSpawnTime = m_nextOwnerTouchTime;
//		if ( m_nextOwnerTouchTime > flSpawnTime )
//			flSpawnTime = m_nextOwnerTouchTime;

		float flTime = weapon_auto_cleanup_time.GetFloat();

		// check if it's out of ammo, if so clean it up super quick
		if ( m_iClip1 == 0  )
			flTime = std::min<std::common_type_t<int, float>>( 5, flTime ) ;

		if ( flSpawnTime > 0 && (gpGlobals->curtime - flSpawnTime) < flTime )
			return;

		// check to see if any players are close
		for ( int i = 1; i <= MAX_PLAYERS; i++ )
		{
			CBasePlayer *pPlayer = UTIL_PlayerByIndex( i );
			if ( !pPlayer )
				continue;

			if ( (GetAbsOrigin() - pPlayer->GetAbsOrigin()).Length() < 1200 )
				return;
		}
	}
	else if ( m_numRemoveUnownedWeaponThink <= REMOVEUNOWNEDWEAPON_THINK_REMOVE )
	{
		++ m_numRemoveUnownedWeaponThink;
		return; // let the server think a few frames while the owner might acquire this weapon
	}

	// Schedule this weapon to be removed
	UTIL_Remove( this );
}

ConVar mp_weapon_prev_owner_touch_time( side_registry(), "mp_weapon_prev_owner_touch_time", "1.5", FCVAR_CHEAT | FCVAR_REPLICATED );
void CWeaponCSBase::Drop_Impl( const Vector &vecVelocity )
{

	// Once somebody drops a gun, it's fair game for removal when/if
	// a game_weapon_manager does a cleanup on surplus weapons in the
	// world.
	SetRemoveable( true );

	StopAnimation();
	StopFollowingEntity( );
	SetMoveType( MOVETYPE_FLYGRAVITY );
	// clear follow stuff, setup for collision
	SetGravity( 1.0 );
	m_iState = WEAPON_NOT_CARRIED;
	RemoveEffects( EF_NODRAW );
	SetGroundEntity( nullptr );

	m_bInReload = false; // stop reloading
	m_bReloadVisuallyComplete = false;

	SetThink( nullptr );
	m_nextPrevOwnerTouchTime = gpGlobals->curtime + mp_weapon_prev_owner_touch_time.GetFloat();
	// [msmith] There is an issue where the model index does not get updated on the client if we let a player
	// pick up a weapon in the same frame that it is thrown down by a different player.
	// The m_nextOwnerTouchTime delay fixes that.
	m_nextOwnerTouchTime = gpGlobals->curtime + 0.1f;
	m_hPrevOwner = GetPlayerOwner();

	SetOwnerEntity( nullptr );
	SetOwner( nullptr );

	VerifyAndSetContextSensitiveWeaponModel();

	FallInit();

	if ( CSGameRules()->IsPlayingGunGameProgressive() || CSGameRules()->IsPlayingGunGameTRBomb() )
	{
		// Don't allow non-c4 weapon pickups in gun game progressive mode
		if ( !IsA( WEAPON_C4 ) )
		{
			SetTouch( nullptr );
		}
		else
		{
			SetTouch( &CWeaponCSBase::DefaultTouch );
		}
	}
	else
	{
		SetTouch( &CWeaponCSBase::DefaultTouch );
	}

	IPhysicsObject *pObj = VPhysicsGetObject();
	if ( pObj != nullptr )
	{
		AngularImpulse	angImp( 100, 100, 100 );
		pObj->AddVelocity( &vecVelocity, &angImp );
	}
	else
	{
		SetAbsVelocity( vecVelocity );
	}

	SetNextThink( gpGlobals->curtime );

	// add it to the list of dropped weapons
	if ( CSGameRules() )
		CSGameRules()->AddDroppedWeaponToList( this );

	if ( GetIronSightController() )
		GetIronSightController()->SetState( IronSight_weapon_is_dropped );

}

// whats going on here is that if the player drops this weapon, they shouldn't take it back themselves
// for a little while.  But if they throw it at someone else, the other player should get it immediately.
void CWeaponCSBase::DefaultTouch_Impl( CBaseEntity *pOther )
{
	if ( m_bCanBePickedUp == false )
		return;

	if ( pOther->GetFlags() & FL_CONVEYOR )
	{
		pOther->StartTouch( this );
	}

	// Add a small delay in general so the networking has a chance to update the values on the client side before someone
	// picks up the weapon.
	if ( gpGlobals->curtime < m_nextOwnerTouchTime )
	{
		return;
	}

	if ( ( m_hPrevOwner != nullptr ) && ( pOther == m_hPrevOwner ) && ( gpGlobals->curtime < m_nextPrevOwnerTouchTime ) )
	{
		return;
	}

	BaseClass::DefaultTouch_Impl( pOther );
}

//-----------------------------------------------------------------------------
// Purpose: Get the accuracy derived from weapon and player, and return it
//-----------------------------------------------------------------------------
const Vector& CWeaponCSBase::GetBulletSpread_Impl()
{
	static Vector cone = VECTOR_CONE_8DEGREES;
	return cone;
}

//-----------------------------------------------------------------------------
// Purpose: Match the anim speed to the weapon speed while crouching
//-----------------------------------------------------------------------------
float CWeaponCSBase::GetDefaultAnimSpeed_Impl()
{
	return 1.0;
}

//-----------------------------------------------------------------------------
// Purpose: Draw the laser rifle effect
//-----------------------------------------------------------------------------
void CWeaponCSBase::BulletWasFired( const Vector &vecStart, const Vector &vecEnd )
{
}

bool CWeaponCSBase::ShouldRemoveOnRoundRestart_Impl()
{
	if ( GetPlayerOwner() )
		return false;
	else
		return true;
}

void CWeaponCSBase::OnRoundRestart( void )
{
	// Clear out the list of prior owners
//	m_PriorOwners.RemoveAll();
}

//=========================================================
// Materialize - make a CWeaponCSBase visible and tangible
//=========================================================
void CWeaponCSBase::Materialize_Impl()
{
	if ( IsEffectActive( EF_NODRAW ) )
	{
		// changing from invisible state to visible.
		RemoveEffects( EF_NODRAW );
		DoMuzzleFlash();
	}

	AddSolidFlags( FSOLID_TRIGGER );

	//SetTouch( &CWeaponCSBase::DefaultTouch );

	SetThink( nullptr );

}

//=========================================================
// AttemptToMaterialize - the item is trying to rematerialize,
// should it do so now or wait longer?
//=========================================================
void CWeaponCSBase::AttemptToMaterialize()
{
	float time = g_pGameRules->FlWeaponTryRespawn( this );

	if ( time == 0 )
	{
		Materialize();
		return;
	}

	SetNextThink( gpGlobals->curtime + time );
}

//=========================================================
// CheckRespawn - a player is taking this weapon, should
// it respawn?
//=========================================================
void CWeaponCSBase::CheckRespawn_Impl()
{
	//GOOSEMAN : Do not respawn weapons!
	return;
}

//=========================================================
// Respawn- this item is already in the world, but it is
// invisible and intangible. Make it visible and tangible.
//=========================================================
CBaseEntity* CWeaponCSBase::Respawn_Impl()
{
	// make a copy of this weapon that is invisible and inaccessible to players ( no touch function ). The weapon spawn/respawn code
	// will decide when to make the weapon visible and touchable.
	CBaseEntity *pNewWeapon = CBaseEntity::Create( GetClassname(), g_pGameRules->VecWeaponRespawnSpot( this ), GetAbsAngles(), GetOwner() );

	if ( pNewWeapon )
	{
		pNewWeapon->AddEffects( EF_NODRAW );// invisible for now
		pNewWeapon->SetTouch( nullptr );// no touch
		pNewWeapon->SetThink( &CWeaponCSBase::AttemptToMaterialize );

		UTIL_DropToFloor( this, MASK_SOLID );

		// not a typo! We want to know when the weapon the player just picked up should respawn! This new entity we created is the replacement,
		// but when it should respawn is based on conditions belonging to the weapon that was taken.
		pNewWeapon->SetNextThink( gpGlobals->curtime + g_pGameRules->FlWeaponRespawnTime( this ) );
	}
	else
	{
		Msg( "Respawn failed to create %s!\n", GetClassname() );
	}

	return pNewWeapon;
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void CWeaponCSBase::Use_Impl( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value )
{
	CBasePlayer *pPlayer = ToBasePlayer( pActivator );

	if ( pPlayer )
	{
		m_OnPlayerUse.FireOutput( pActivator, pCaller );
	}
}

//-----------------------------------------------------------------------------
// Purpose:
// Input  : *pEvent -
//			*pOperator -
//-----------------------------------------------------------------------------
void CWeaponCSBase::Operator_HandleAnimEvent_Impl( animevent_t *pEvent, CBaseCombatCharacter *pOperator )
{
	int nEvent = pEvent->Event();

	if ( (pEvent->type & AE_TYPE_NEWEVENTSYSTEM) && (pEvent->type & AE_TYPE_SERVER) )
	{
		if ( nEvent == AE_WPN_COMPLETE_RELOAD )
		{
			m_bReloadVisuallyComplete = true;
			CCSPlayer *pPlayer = GetPlayerOwner();

			if ( pPlayer )
			{
				int j = std::min( GetMaxClip1() - m_iClip1, GetReserveAmmoCount( AMMO_POSITION_PRIMARY ) );

				// Add them to the clip
				m_iClip1 += j;
				GiveReserveAmmo( AMMO_POSITION_PRIMARY, -j, true );

				m_flRecoilIndex = 0;
			}
		}
		else if ( nEvent == AE_BEGIN_TAUNT_LOOP )
		{
			CCSPlayer *pPlayer = GetPlayerOwner();

			if ( pPlayer && pPlayer->IsLookingAtWeapon() && pPlayer->IsHoldingLookAtWeapon() )
			{
				CBaseViewModel *pViewModel = pPlayer->GetViewModel();

				float flPrevCycle = pViewModel->GetCycle();
				float flNewCycle = V_atof( pEvent->options );
				pViewModel->SetCycle( flNewCycle );

				float flSequenceDuration = pViewModel->SequenceDuration( pViewModel->GetSequence() );
				pPlayer->ModifyTauntDuration( ( flNewCycle - flPrevCycle ) * flSequenceDuration );
			}

 			//if ( pPlayer && pPlayer->IsTaunting() && pPlayer->IsHoldingTaunt() )
 			//{
 			//	CBaseViewModel *pViewModel = pPlayer->GetViewModel();
 			//
 			//	float flPrevCycle = pViewModel->GetCycle();
 			//	float flNewCycle = V_atof( pEvent->options );
 			//	pViewModel->SetCycle( flNewCycle );
 			//
 			//	float flSequenceDuration = pViewModel->SequenceDuration( pViewModel->GetSequence() );
 			//	pPlayer->ModifyTauntDuration( ( flNewCycle - flPrevCycle ) * flSequenceDuration );
 			//}

			return;
		}
		//update the bullet bodygroup on the client
		else if ( nEvent == AE_CL_BODYGROUP_SET_TO_CLIP )
		{
			CBasePlayer *pOwner = ToBasePlayer( GetPlayerOwner() );
			if ( pOwner )
			{
				CBaseViewModel *vm = pOwner->GetViewModel( m_nViewModelIndex );
				if ( vm )
				{
					int iNumBodygroupIndices = vm->GetNumBodyGroups();

					for ( int iGroup=1; iGroup<iNumBodygroupIndices; iGroup++ )
					{
						vm->SetBodygroup( iGroup, (m_iClip1 >= iGroup) ? 0 : 1 );
					}
				}
			}
		}
		else if ( nEvent == AE_CL_BODYGROUP_SET_TO_NEXTCLIP )
		{
			CBasePlayer *pOwner = ToBasePlayer( GetPlayerOwner() );
			if ( pOwner )
			{
				CBaseViewModel *vm = pOwner->GetViewModel( m_nViewModelIndex );
				if ( vm )
				{
					int iNextClip = std::min( GetMaxClip1(), m_iClip1 + GetReserveAmmoCount( AMMO_POSITION_PRIMARY ) );
					int iNumBodygroupIndices = vm->GetNumBodyGroups();
					for ( int iGroup=1; iGroup<iNumBodygroupIndices; iGroup++ )
					{
						vm->SetBodygroup( iGroup, (iNextClip >= iGroup) ? 0 : 1 );
					}
				}
			}
		}
		else if ( nEvent == AE_WPN_NEXTCLIP_TO_POSEPARAM )
		{
			// sets the given pose param to a 0..1 value representing the clip amount after an impending reload
			CBasePlayer *pOwner = ToBasePlayer( GetPlayerOwner() );
			if ( pOwner )
			{
				CBaseViewModel *vm = pOwner->GetViewModel( m_nViewModelIndex );
				if ( vm )
				{
					int iNextClip = std::min( GetMaxClip1(), m_iClip1 + GetReserveAmmoCount( AMMO_POSITION_PRIMARY ) );
					vm->SetPoseParameter( pEvent->options, 1.0f - (((float)iNextClip) / ((float)GetMaxClip1())) );
				}
			}
		}
		else if ( nEvent == AE_WPN_CLIP_TO_POSEPARAM )
		{
			// sets the given pose param to a 0..1 value representing the clip amount
			CBasePlayer *pOwner = ToBasePlayer( GetPlayerOwner() );
			if ( pOwner )
			{
				CBaseViewModel *vm = pOwner->GetViewModel( m_nViewModelIndex );
				if ( vm )
				{
					vm->SetPoseParameter( pEvent->options, 1.0f - (((float)m_iClip1) / ((float)GetMaxClip1())) );
				}
			}
		}
		else if ( nEvent == AE_WPN_EMPTYSHOTS_TO_POSEPARAM )
		{
			// sets the given pose param to a 0..1 value representing the number of empty shots
			CBasePlayer *pOwner = ToBasePlayer( GetPlayerOwner() );
			if ( pOwner )
			{
				CBaseViewModel *vm = pOwner->GetViewModel( m_nViewModelIndex );
				if ( vm )
				{
					vm->SetPoseParameter( pEvent->options, std::fmod( m_iNumEmptyAttacks, (float)GetMaxClip1() ) / (float)GetMaxClip1() );
				}
			}
		}
		else if ( nEvent == AE_CL_SHOW_SILENCER )
		{
			if ( CBasePlayer *pOwner = ToBasePlayer( GetPlayerOwner() ) )
			{
				if ( CBaseViewModel *vm = pOwner->GetViewModel( m_nViewModelIndex ) )
				{
					vm->SetBodygroup( vm->FindBodygroupByName( "silencer" ), SILENCER_VISIBLE );
				}
			}

			//world model
			CBaseWeaponWorldModel *pWorldModel = GetWeaponWorldModel();
			if ( pWorldModel )
			{
				pWorldModel->SetBodygroupPreset( "show_silencer" );
			}
			else
			{
				SetBodygroup( FindBodygroupByName( "silencer" ), SILENCER_VISIBLE );
			}
		}
		else if ( nEvent == AE_CL_HIDE_SILENCER )
		{
			if ( CBasePlayer *pOwner = ToBasePlayer( GetPlayerOwner() ) )
			{
				if ( CBaseViewModel *vm = pOwner->GetViewModel( m_nViewModelIndex ) )
				{
					vm->SetBodygroup( vm->FindBodygroupByName( "silencer" ), SILENCER_HIDDEN );
				}
			}

			//world model
			CBaseWeaponWorldModel *pWorldModel = GetWeaponWorldModel();
			if ( pWorldModel )
			{
				pWorldModel->SetBodygroupPreset( "hide_silencer" );
			}
			else
			{
				SetBodygroup( FindBodygroupByName( "silencer" ), SILENCER_HIDDEN );
			}
		}
		else if ( nEvent == AE_CL_ATTACH_SILENCER_COMPLETE )
		{
			CBasePlayer *pPlayer = ToBasePlayer( GetPlayerOwner() );
			m_bSilencerOn = true;
			m_weaponMode = Secondary_Mode;
			IGameEvent * event = gameeventmanager->CreateEvent( "silencer_on" );
			if ( event && pPlayer )
			{
				event->SetInt( "userid", pPlayer->GetUserID() );
				gameeventmanager->FireEvent( event );
			}
		}
		else if ( nEvent == AE_CL_DETACH_SILENCER_COMPLETE )
		{
			CBasePlayer *pPlayer = ToBasePlayer( GetPlayerOwner() );
			m_bSilencerOn = false;
			m_weaponMode = Primary_Mode;
			IGameEvent * event = gameeventmanager->CreateEvent( "silencer_off" );
			if ( event && pPlayer )
			{
				event->SetInt( "userid", pPlayer->GetUserID() );
				gameeventmanager->FireEvent( event );
			}
		}
		else if ( nEvent == AE_WPN_CZ_DUMP_CURRENT_MAG )
		{
			CCSPlayer *pCSPlayer = GetPlayerOwner();
			if ( pCSPlayer && pCSPlayer->GetActiveCSWeapon() )
			{
				//m_iClip1 = 0;
				if ( CBaseViewModel *vm = pCSPlayer->GetViewModel( m_nViewModelIndex ) )
				{
					vm->SetBodygroup( vm->FindBodygroupByName( "front_mag" ), 1 );
					//world model
					CBaseWeaponWorldModel *pWorldModel = GetWeaponWorldModel();
					if ( pWorldModel )
					{
						pWorldModel->SetBodygroup( pWorldModel->FindBodygroupByName( "front_mag" ), 1 );
					}
					else
					{
						SetBodygroup( FindBodygroupByName( "front_mag" ), 1 );
					}

					//if the front mag is removed, all subsequent anims use the non-front mag reload
					m_iReloadActivityIndex = ACT_SECONDARY_VM_RELOAD;
				}
			}
		}
		else if ( nEvent == AE_WPN_CZ_UPDATE_BODYGROUP )
		{
			CCSPlayer *pCSPlayer = GetPlayerOwner();
			if ( pCSPlayer && pCSPlayer->GetActiveCSWeapon() )
			{
				int iGroupNum = ( GetReserveAmmoCount( AMMO_POSITION_PRIMARY ) <= 0) ? 1 : 0;

				if ( CBaseViewModel *vm = pCSPlayer->GetViewModel( m_nViewModelIndex ) )
				{
					vm->SetBodygroup( vm->FindBodygroupByName( "front_mag" ), iGroupNum );
					//world model
					CBaseWeaponWorldModel *pWorldModel = GetWeaponWorldModel();
					if ( pWorldModel )
					{
						pWorldModel->SetBodygroup( pWorldModel->FindBodygroupByName( "front_mag" ), iGroupNum );
					}
					else
					{
						SetBodygroup( FindBodygroupByName( "front_mag" ), iGroupNum );
					}

					//if the front mag is removed, all subsequent anims use the non-front mag reload
					m_iReloadActivityIndex = ( iGroupNum == 0 ) ? ACT_VM_RELOAD : ACT_SECONDARY_VM_RELOAD;

				}
			}
		}
		else if ( nEvent == AE_WPN_PRIMARYATTACK )
		{

			// delay time
			const char *p = pEvent->options;
			char token[256];
			p = nexttoken(token, p, ' ');
			if ( token )
			{
				SetPostponeFireReadyTime( gpGlobals->curtime + std::atof( token ) );

				// play the prepare warning sound to other players
				CCSPlayer *pCSPlayer = GetPlayerOwner();
				if ( pCSPlayer )
				{
					Vector soundPosition = pCSPlayer->GetAbsOrigin() + Vector( 0, 0, 50 );
					CPASAttenuationFilter filter( soundPosition );
					filter.RemoveRecipient( pCSPlayer );

					// remove anyone that is first person spectating this player, since the viewmodel should play this sound for them on their client.
					int i;
					CBasePlayer *pPlayer;
					for( i=1;i<=gpGlobals->maxClients;i++ )
					{
						pPlayer = UTIL_PlayerByIndex( i );

						if ( !pPlayer )
							continue;

						if( pPlayer->GetObserverMode() == OBS_MODE_IN_EYE && pPlayer->GetObserverTarget() == pCSPlayer )
						{
							filter.RemoveRecipient( pPlayer );
						}
					}

					EmitSound( filter, entindex(), "Weapon_Revolver.Prepare" );
				}

			}

			return;
		}
		else if ( nEvent == AE_CL_BODYGROUP_SET_VALUE )
		{
			CCSPlayer *pCSPlayer = GetPlayerOwner();
			if ( pCSPlayer && pCSPlayer->GetActiveCSWeapon() )
			{
				if ( CBaseViewModel *vm = pCSPlayer->GetViewModel( m_nViewModelIndex ) )
				{
					char szBodygroupName[256];
					int value = 0;

					char token[256];

					const char *p = pEvent->options;

					// Bodygroup Name
					p = nexttoken(token, p, ' ');
					if ( token )
					{
						V_strncpy( szBodygroupName, token, sizeof(szBodygroupName) );
					}

					// Get the desired value
					p = nexttoken(token, p, ' ');
					if ( token )
					{
						value = std::atoi( token );
					}

					int index = vm->FindBodygroupByName( szBodygroupName );
					if ( index >= 0 )
					{
						vm->SetBodygroup( index, value );
					}
				}
			}
			return;
		}

	}

	BaseClass::Operator_HandleAnimEvent_Impl( pEvent, pOperator );
}

bool CWeaponCSBase::Reload_Impl()
{
	m_bFiredOutOfAmmoEvent = false;
	m_bReloadVisuallyComplete = false;

	m_iIronSightMode = IronSight_should_approach_unsighted;

	return true;//BaseClass::Reload();
}

void CWeaponCSBase::SetEconItemDefinition( CEconItemDefinition *pDef )
{
	if ( !pDef )
		return;

	m_EconItemView.Init( pDef );
	m_nEconItemDefIndex = pDef->GetDefinitionIndex();
}

void CWeaponCSBase::InitializeEconItemView( const char *pszItemName )
{
	if ( m_EconItemView.IsValid() )
		return;

	CEconItemDefinition *pDef = GetItemSchema()->GetItemDefinitionByName( pszItemName );
	if ( pDef )
		SetEconItemDefinition( pDef );
}

void CWeaponCSBase::Spawn_Impl()
{
	m_nWeaponID = WeaponIdFromString( GetClassname() );
	InitializeEconItemView( GetClassname() );

	BaseClass::Spawn_Impl();

	// Override the bloat that our base class sets as it's a little bit bigger than we want.
	// If it's too big, you drop a weapon and its box is so big that you're still touching it
	// when it falls and you pick it up again right away.
	CollisionProp()->UseTriggerBounds( true, 30 );

	// Set this here to allow players to shoot dropped weapons
	SetCollisionGroup( COLLISION_GROUP_WEAPON );

	SetExtraAmmoCount( m_iDefaultExtraAmmo );	//Start with no additional ammo

	ResetGunHeat();

	m_nextOwnerTouchTime = 0.0f;
	m_nextPrevOwnerTouchTime = 0.0f;

	m_hPrevOwner = nullptr;

	// [tj] initialize donor of this weapon
	m_donor = nullptr;
	m_donated = false;

	m_bSilencerOn = HasSilencer();
	m_weaponMode = HasSilencer() ? Secondary_Mode : Primary_Mode;

	VisibilityMonitor_AddEntity( this, 400.0f, nullptr, nullptr );

	UpdateIronSightController();

	if (  mp_death_drop_gun.GetInt() == 0 && !IsA( WEAPON_C4 ) )
	{
		SetContextThink( &CWeaponCSBase::RemoveUnownedWeaponThink, gpGlobals->curtime + REMOVEUNOWNEDWEAPON_THINK_INTERVAL, REMOVEUNOWNEDWEAPON_THINK_CONTEXT );
	}

}

bool CWeaponCSBase::DefaultReload( int iClipSize1, int iClipSize2, int iActivity )
{
	if ( BaseClass::DefaultReload( iClipSize1, iClipSize2, iActivity ) )
	{
		SendActivityEvents();
		return true;
	}
	else
	{
		return false;
	}
}

void CWeaponCSBase::SendActivityEvents( int nActEvents )
{
	CCSPlayer *pPlayer = entity_cast<CCSPlayer>( GetOwner() );
	if ( !pPlayer )
		return;

	// Send a message to any clients that have this entity to play the reload.
	CPASFilter filter( pPlayer->GetAbsOrigin() );
	filter.RemoveRecipient( pPlayer );

	ks::net::CCSUsrMsg_ReloadEffect msg;
	msg.entidx = pPlayer->entindex();
	msg.actanim = nActEvents;

	const Vector& origin = pPlayer->GetAbsOrigin();
	msg.origin_x = origin.x;
	msg.origin_y = origin.y;
	msg.origin_z = origin.z;

	SendUserMessage( filter, ks::net::CS_UM_ReloadEffect, msg );

	if ( nActEvents == ACT_VM_RELOAD || nActEvents == ACT_SECONDARY_VM_RELOAD )
	{
		// Make the player play his reload animation.
		pPlayer->DoAnimationEvent( PLAYERANIMEVENT_RELOAD );
	}
}

bool CWeaponCSBase::DefaultPistolReload()
{
	CCSPlayer *pPlayer = GetPlayerOwner();
	if ( !pPlayer )
		return false;

	if ( GetReserveAmmoCount( AMMO_POSITION_PRIMARY ) <= 0 )
		return true;

	if ( !DefaultReload( GetCSWpnData().iDefaultClip1, 0, ACT_VM_RELOAD ) )
		return false;

	pPlayer->m_iShotsFired = 0;

	return true;
}

bool CWeaponCSBase::IsUseable()
{
	CCSPlayer *pPlayer = GetPlayerOwner();
	if ( !pPlayer )
		return false;

	if ( Clip1() <= 0 )
	{
		if ( GetReserveAmmoCount( AMMO_POSITION_PRIMARY ) <= 0 && GetMaxClip1() != -1 )
		{
			// clip is empty ( or nonexistant ) and the player has no more ammo of this type.
			return false;
		}
	}

	return true;
}

void CWeaponCSBase::AddViewmodelBob_Impl( CBaseViewModel *viewmodel, Vector &origin, QAngle &angles )
{

}

float CWeaponCSBase::CalcViewmodelBob_Impl( void )
{
	return 0.0f;
}

bool CWeaponCSBase::PhysicsSplash_Impl( const Vector &centerPoint, const Vector &normal, float rawSpeed, float scaledSpeed )
{
	if ( rawSpeed > 20 )
	{

		float size = 4.0f;
		if ( !IsPistol() )
			size += 2.0f;

		// adjust splash size based on speed
		size += RemapValClamped( rawSpeed, 0, 400, 0, 3 );

		CEffectData	data;
		data.m_vOrigin = centerPoint;
		data.m_vNormal = normal;
		data.m_flScale = random_valve->RandomFloat( size, size + 1.0f );

		if ( GetWaterType() & CONTENTS_SLIME )
		{
			data.m_fFlags |= FX_WATER_IN_SLIME;
		}

		DispatchEffect( "gunshotsplash", data );

		return true;
	}

	return false;
}

//-----------------------------------------------------------------------------
// Purpose:
// Input  : *pPicker -
//-----------------------------------------------------------------------------
void CWeaponCSBase::OnPickedUp_Impl( CBaseCombatCharacter *pNewOwner )
{
	RemoveEffects( EF_ITEM_BLINK );

	if( pNewOwner->IsPlayer() && pNewOwner->IsAlive() )
	{
		m_OnPlayerPickup.FireOutput( pNewOwner, this );

		m_bFiredOutOfAmmoEvent = false;

		// Robin: We don't want to delete weapons the player has picked up, so
		// clear the name of the weapon. This prevents wildcards that are meant
		// to find NPCs finding weapons dropped by the NPCs as well.
		SetName( NULL_STRING );

		if ( m_hPrevOwner == nullptr )
		{
			CCSPlayer *pPlayer = ToCSPlayer( pNewOwner );
			m_iOriginalTeamNumber = pPlayer ? pPlayer->GetTeamNumber() : 0;
		}

		if ( CSGameRules() )
			CSGameRules()->RemoveDroppedWeaponFromList( this );
	}

	// Someone picked me up, so make it so that I can't be removed.
	SetRemoveable( false );

	UpdateIronSightController();

}

void CWeaponCSBase::UpdateAccuracyPenalty( )
{
	CCSPlayer *pPlayer = GetPlayerOwner( );
	if ( !pPlayer )
		return;

	const CCSWeaponInfo& weaponInfo = GetCSWpnData( );

	float fNewPenalty = 0.0f;

	// Adding movement penalty here results in a penalty that persists and requires decay to eliminate.

	// on ladder?
	if ( pPlayer->GetMoveType( ) == MOVETYPE_LADDER )
	{
		fNewPenalty += weaponInfo.GetInaccuracyLadder( GetEconItemView( ), m_weaponMode ) + weaponInfo.GetInaccuracyLadder( GetEconItemView( ), Primary_Mode );
	}
	// in the air?
	else if ( pPlayer->GetGroundEntity() == nullptr )
	// 	else if ( !FBitSet( pPlayer->GetFlags(), FL_ONGROUND ) )
	{
		fNewPenalty += weaponInfo.GetInaccuracyStand( GetEconItemView(), m_weaponMode );
		fNewPenalty += weaponInfo.GetInaccuracyJump( GetEconItemView(), m_weaponMode ) * weapon_air_spread_scale.GetFloat();
	}
	else if ( FBitSet( pPlayer->GetFlags( ), FL_DUCKING ) )
	{
		fNewPenalty += weaponInfo.GetInaccuracyCrouch( GetEconItemView( ), m_weaponMode );
	}
	else
	{
		fNewPenalty += weaponInfo.GetInaccuracyStand( GetEconItemView( ), m_weaponMode );
	}

	if ( m_bInReload )
	{
		fNewPenalty += weaponInfo.GetInaccuracyReload( GetEconItemView( ) );
	}

	if ( fNewPenalty > m_fAccuracyPenalty )
	{
		m_fAccuracyPenalty = fNewPenalty;
	}
	else
	{
		float fDecayFactor = std::logf( 10.0f ) / GetRecoveryTime( );

		m_fAccuracyPenalty = Lerp( std::expf( TICK_INTERVAL * -fDecayFactor ), fNewPenalty, ( float ) m_fAccuracyPenalty );
	}

static constexpr auto WEAPON_RECOIL_DECAY_THRESHOLD = 1.10;
	// Decay the recoil index if a little more than cycle time has elapsed since the last shot. In other words,
	// don't decay if we're firing full-auto.
	if ( gpGlobals->curtime > m_fLastShotTime + ( GetCycleTime() * WEAPON_RECOIL_DECAY_THRESHOLD ) )
	{
		float fDecayFactor = std::logf( 10.0f ) * weapon_recoil_decay_coefficient.GetFloat( );

		m_flRecoilIndex = Lerp( std::expf( TICK_INTERVAL * -fDecayFactor ), 0.0f, ( float ) m_flRecoilIndex );
	}
}

float CWeaponCSBase::GetRecoveryTime( void )
{
	CCSPlayer *pPlayer = GetPlayerOwner( );
	if ( !pPlayer )
		return -1.0f;

	const CCSWeaponInfo& weaponInfo = GetCSWpnData( );

	if ( pPlayer->GetMoveType( ) == MOVETYPE_LADDER )
	{
		return weaponInfo.GetRecoveryTimeStand( GetEconItemView( ) );
	}
	else if ( !FBitSet( pPlayer->GetFlags( ), FL_ONGROUND ) )	// in air
	{
		// enforce a large recovery speed penalty (400%) for players in the air; this helps to provide
		// comparable in-air accuracy to the old weapon model

		return weaponInfo.GetRecoveryTimeCrouch( GetEconItemView( ) ) * 4.0f;
	}
	else if ( FBitSet( pPlayer->GetFlags( ), FL_DUCKING ) )
	{
		float flRecoveryTime = weaponInfo.GetRecoveryTimeCrouch( GetEconItemView( ) );
		float flRecoveryTimeFinal = weaponInfo.GetRecoveryTimeCrouchFinal( GetEconItemView( ) );

		if ( flRecoveryTimeFinal != -1.0f )	// uninitialized final recovery values are set to -1.0 from the weapon_base prefab in schema
		{
			int nRecoilIndex = m_flRecoilIndex;

			flRecoveryTime = RemapValClamped( nRecoilIndex, weaponInfo.GetRecoveryTransitionStartBullet( GetEconItemView( ) ), weaponInfo.GetRecoveryTransitionEndBullet( GetEconItemView( ) ), flRecoveryTime, flRecoveryTimeFinal );
		}

		return flRecoveryTime;
	}
	else
	{
		float flRecoveryTime = weaponInfo.GetRecoveryTimeStand( GetEconItemView( ) );
		float flRecoveryTimeFinal = weaponInfo.GetRecoveryTimeStandFinal( GetEconItemView( ) );

		if ( flRecoveryTimeFinal != -1.0f )	// uninitialized final recovery values are set to -1.0 from the weapon_base prefab in schema
		{
			int nRecoilIndex = m_flRecoilIndex;

			flRecoveryTime = RemapValClamped( nRecoilIndex, weaponInfo.GetRecoveryTransitionStartBullet( GetEconItemView( ) ), weaponInfo.GetRecoveryTransitionEndBullet( GetEconItemView( ) ), flRecoveryTime, flRecoveryTimeFinal );
		}

		return flRecoveryTime;
	}
}

void CWeaponCSBase::OnJump( float fImpulse )
{
}

void CWeaponCSBase::OnLand( float fVelocity )
{
	float fPenalty = GetCSWpnData().GetInaccuracyLand( GetEconItemView(), m_weaponMode ) * fVelocity;
	m_fAccuracyPenalty += fPenalty;
	fPenalty = clamp( fPenalty, -1.0f, 1.0f );

	CCSPlayer *pPlayer = GetPlayerOwner();
	if ( !pPlayer )
		return;

	// NOTE: do NOT call GetAimPunchAngle() here because it may be adjusted by some recoil scalar.
	// We just want to update the raw punch angle.
	QAngle angle = pPlayer->GetRawAimPunchAngle();
	float fVKick = RAD2DEG(std::asinf(fPenalty)) * 0.2f;
	float fHKick = SharedRandomFloat("LandPunchAngleYaw", -1.0f, +1.0f) * fVKick * 0.1f;

	angle.x += fVKick;	// pitch
	angle.y += fHKick;	// yaw

	pPlayer->SetAimPunchAngle( angle );
}

void CWeaponCSBase::Recoil( CSWeaponMode weaponMode )
{
	/** Removed for partner depot **/
    //lwss - rebuilt this function from reversing retail bins
    float angle;
    float magnitude;
    int seed;
    CCSPlayer *pPlayer = GetPlayerOwner();

    if ( !pPlayer )
        return;

    //update: Special Thanks to PiMoNFeeD for noticing I missed an if-statement here with the vfunc IsFullAuto().
    // The recoil was a bit wonky.
    if( !IsFullAuto() )
    {
        seed = GetPredictionRandomSeed();
    }
    else
    {
        seed = (int) m_flRecoilIndex;
    }

    if( weapon_legacy_recoiltable.GetBool() )
    {
        GetCSWpnData().GetRecoilOffsets( weaponMode, seed, angle, magnitude );
    }
    else
    {
        g_WeaponRecoilData.GetRecoilOffsets( this, weaponMode, seed, angle, magnitude );
    }

    pPlayer->KickBack( angle, magnitude );
    //lwss end
}

CIronSightController *CWeaponCSBase::GetIronSightController( void )
{
	if ( m_IronSightController && m_IronSightController->IsInitializedAndAvailable() )
	{
		return m_IronSightController;
	}
	return nullptr;
}

void CWeaponCSBase::UpdateIronSightController()
{
	if (!m_IronSightController)
		m_IronSightController = new CIronSightController();

	if (m_IronSightController)
		m_IronSightController->Init(this);
}

int CWeaponCSBase::GetZoomFOV( int nZoomLevel ) const
{
	switch( nZoomLevel )
	{
	case 0: return 0; // not used -- always default FoV
	case 1:	return GetCSWpnData().GetZoomFOV1();
	case 2:	return GetCSWpnData().GetZoomFOV2();
	default: contract_assert( 0 ); return 0;
	}
}

float CWeaponCSBase::GetZoomTime( int nZoomLevel ) const
{
	switch ( nZoomLevel )
	{
	case 0:	return GetCSWpnData().GetZoomTime0();
	case 1:	return GetCSWpnData().GetZoomTime1();
	case 2:	return GetCSWpnData().GetZoomTime2();
	default: contract_assert( 0 ); return 0;
	}
}

CCSPlayer * CWeaponCSBase::GetOriginalOwner()
{
	if ( !m_PriorOwners.empty() )
		return m_PriorOwners[ 0 ];

	return nullptr;
}

BobState_t::BobState_t()
{
	m_flBobTime = 0; 
	m_flLastBobTime = 0;
	m_flLastSpeed = 0;
	m_flVerticalBob = 0;
	m_flLateralBob = 0;
	m_flRawVerticalBob = 0;
	m_flRawLateralBob = 0;
}
