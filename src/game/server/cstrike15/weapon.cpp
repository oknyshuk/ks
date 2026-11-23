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


IMPLEMENT_NETWORKCLASS_ALIASED( BaseCSGrenade, DT_BaseCSGrenade )

IMPLEMENT_REFLECT_TABLE( CBaseCSGrenade, DT_BaseCSGrenade );

LINK_ENTITY_TO_CLASS_ALIASED( weapon_basecsgrenade, BaseCSGrenade );

ConVar sv_ignoregrenaderadio( side_registry(), "sv_ignoregrenaderadio", "0", FCVAR_RELEASE, "Turn off Fire in the hole messages" );

	constexpr auto GRENADE_SECONDARY_DAMPENING = 0.3f;
	constexpr auto GRENADE_SECONDARY_LOWER = 12.0f;
	constexpr auto GRENADE_SECONDARY_TRANSITION = 1.3f;
	constexpr auto GRENADE_SECONDARY_INTERP = 2.0f;

CBaseCSGrenade::CBaseCSGrenade()
{
	m_bRedraw = false;
	m_bIsHeldByPlayer = false;
	m_bPinPulled = false;
	m_fThrowTime = 0;
	m_bLoopingSoundPlaying = false;
	m_flThrowStrength = 1.0f;
	m_flThrowStrengthClientSmooth = 1.0f;

	m_bHasEmittedProjectile = false;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CBaseCSGrenade::Precache_Impl()
{
	BaseClass::Precache_Impl();
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
bool CBaseCSGrenade::Deploy_Impl()
{
	m_bRedraw = false;
	m_bIsHeldByPlayer = true;
	m_bPinPulled = false;
	m_flThrowStrength = 1.0f;
	m_flThrowStrengthClientSmooth = 1.0f;
	m_fThrowTime = 0;
	// if we're officially out of grenades, ditch this weapon
	CCSPlayer *pPlayer = GetPlayerOwner();
	if ( !pPlayer )
		return false;

	if ( pPlayer->GetAmmoCount(m_iPrimaryAmmoType) <= 0 )
	{
		pPlayer->Weapon_Drop( this, nullptr, nullptr );
		UTIL_Remove(this);
		return false;
	}

	return BaseClass::Deploy_Impl();
}

//-----------------------------------------------------------------------------
// Purpose: 
// Output : Returns true on success, false on failure.
//-----------------------------------------------------------------------------
bool CBaseCSGrenade::Holster_Impl( CBaseCombatWeapon *pSwitchingTo )
{
	m_bRedraw = false;
	// we don't want to set m_bIsHeldByPlayer to true because the weapon actually holsters before it's removed from the inventory after the last grenade has been thrown
	// this causes a visual bug in the weapon selection UI
	m_bPinPulled = false; // when this is holstered make sure the pin isnt pulled.
	m_flThrowStrength = 1.0f;
	m_flThrowStrengthClientSmooth = 1.0f;
	m_fThrowTime = 0;
	// If they attempt to switch weapons before the throw animation is done, 
	// allow it, but kill the weapon if we have to.
	CCSPlayer *pPlayer = GetPlayerOwner();
	if ( !pPlayer )
		return false;

	if( pPlayer->GetAmmoCount(m_iPrimaryAmmoType) <= 0 )
	{
		CBaseCombatCharacter *pOwner = (CBaseCombatCharacter *)pPlayer;
		pOwner->Weapon_Drop( this );
		UTIL_Remove(this);
	}

	return BaseClass::Holster_Impl( pSwitchingTo );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CBaseCSGrenade::PrimaryAttack_Impl()
{
	if ( !m_bIsHeldByPlayer || m_bPinPulled || m_fThrowTime > 0.0f )
		return;

	CCSPlayer *pPlayer = GetPlayerOwner();
	if ( !pPlayer || pPlayer->GetAmmoCount( m_iPrimaryAmmoType ) <= 0 )
		return;

	// Ensure that the player can use this grenade
	if ( !pPlayer->CanUseGrenade( GetCSWeaponID() ) )
	{
		return;
	}

	pPlayer->DoAnimationEvent( PLAYERANIMEVENT_GRENADE_PULL_PIN );

	// The pull pin animation has to finish, then we wait until they aren't holding the primary
	// attack button, then throw the grenade.
	SendWeaponAnim( ACT_VM_PULLPIN );
	m_bPinPulled = true;

	// Don't let weapon idle interfere in the middle of a throw!
	MDLCACHE_CRITICAL_SECTION();
	SetWeaponIdleTime( gpGlobals->curtime + SequenceDuration() );

	m_flNextPrimaryAttack	= gpGlobals->curtime + SequenceDuration();
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CBaseCSGrenade::SecondaryAttack_Impl()
{

	if ( !m_bPinPulled )
	{
		m_flThrowStrength = 0.0f;
		m_flThrowStrengthClientSmooth = 0.0f;
	}

	if ( CSGameRules()->IsFreezePeriod() )	// Don't let Brian molotov the team during freezetime
		return;

	PrimaryAttack();
	return;

	/*if ( m_bRedraw )
		return;

	CCSPlayer *pPlayer = GetPlayerOwner();
	
	if ( pPlayer == NULL )
		return;

	//See if we're ducking
	if ( pPlayer->GetFlags() & FL_DUCKING )
	{
		//Send the weapon animation
		SendWeaponAnim( ACT_VM_SECONDARYATTACK );
	}
	else
	{
		//Send the weapon animation
		SendWeaponAnim( ACT_VM_HAULBACK );
	}

	// Don't let weapon idle interfere in the middle of a throw!
	SetWeaponIdleTime( gpGlobals->curtime + SequenceDuration() );

	m_flNextSecondaryAttack	= gpGlobals->curtime + SequenceDuration();*/
}

//-----------------------------------------------------------------------------
// Purpose: 
// Output : Returns true on success, false on failure.
//-----------------------------------------------------------------------------
bool CBaseCSGrenade::Reload_Impl()
{
	if ( ( m_bRedraw ) && ( m_flNextPrimaryAttack <= gpGlobals->curtime ) && ( m_flNextSecondaryAttack <= gpGlobals->curtime ) )
	{
		//Redraw the weapon
		SendWeaponAnim( ACT_VM_DRAW );

		//Update our times
		m_flNextPrimaryAttack	= gpGlobals->curtime + SequenceDuration();
		m_flNextSecondaryAttack	= gpGlobals->curtime + SequenceDuration();

		SetWeaponIdleTime( gpGlobals->curtime + SequenceDuration() );
		
		//Mark this as done
	//	m_bRedraw = false;
	}

	return true;
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : *pPicker - 
//-----------------------------------------------------------------------------
void CBaseCSGrenade::OnPickedUp_Impl( CBaseCombatCharacter *pNewOwner )
{
	BaseClass::OnPickedUp_Impl( pNewOwner );

	if ( pNewOwner )
	{
		m_bIsHeldByPlayer = true;
	}
}

void CBaseCSGrenade::ItemPreFrame_Impl()
{
	BaseClass::ItemPreFrame_Impl();

	CBasePlayer *pOwner = ToBasePlayer( GetOwner() );
	if ( pOwner == nullptr )
		return;

}

float CBaseCSGrenade::ApproachThrownStrength()
{
	 m_flThrowStrengthClientSmooth = Approach( 
			m_flThrowStrength, 
			m_flThrowStrengthClientSmooth, 
			gpGlobals->frametime * GRENADE_SECONDARY_INTERP
			);
	 return m_flThrowStrengthClientSmooth;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CBaseCSGrenade::ItemPostFrame_Impl()
{
	CCSPlayer *pPlayer = GetPlayerOwner();
	if ( !pPlayer )
		return;

	CBaseViewModel *vm = pPlayer->GetViewModel( m_nViewModelIndex );
	if ( !vm )
		return;

	bool bPrimaryHeld = (pPlayer->m_nButtons & IN_ATTACK) != 0;
	bool bSecondaryHeld = (pPlayer->m_nButtons & IN_ATTACK2) != 0;
	
	if ( m_bPinPulled && ( bPrimaryHeld || bSecondaryHeld ) )
	{
		float flIdealThrowStrength = 0.5f;

		if ( bPrimaryHeld )
			flIdealThrowStrength += 0.5f;

		if ( bSecondaryHeld )
			flIdealThrowStrength -= 0.5f;

		m_flThrowStrength = Approach( flIdealThrowStrength, m_flThrowStrength, gpGlobals->frametime * GRENADE_SECONDARY_TRANSITION );
	}

	// If they let go of the fire buttons, they want to throw the grenade.
	if ( m_bPinPulled && !(bPrimaryHeld) && !(bSecondaryHeld) ) 
	{
		if ( IsThrownUnderhand() )
		{
			pPlayer->DoAnimationEvent( PLAYERANIMEVENT_THROW_GRENADE_UNDERHAND );
		}
		else
		{
			pPlayer->DoAnimationEvent( PLAYERANIMEVENT_THROW_GRENADE );
		}

		StartGrenadeThrow();
		
		MDLCACHE_CRITICAL_SECTION();
		m_bPinPulled = false;
		
		if ( IsThrownUnderhand() )
		{
			SendWeaponAnim( ACT_VM_RELEASE );
		}
		else
		{
			SendWeaponAnim( ACT_VM_THROW );	
		}
		
		SetWeaponIdleTime( gpGlobals->curtime + SequenceDuration() );

		m_flNextPrimaryAttack	= gpGlobals->curtime + SequenceDuration(); // we're still throwing, so reset our next primary attack

		IGameEvent * event = gameeventmanager->CreateEvent( "weapon_fire" );
		if( event )
		{
			const char *weaponName = STRING( m_iClassname );
			if ( IsWeaponClassname( weaponName ) )
			{
				weaponName += WEAPON_CLASSNAME_PREFIX_LENGTH;
			}

			event->SetInt( "userid", pPlayer->GetUserID() );
			event->SetString( "weapon", weaponName );
			event->SetBool( "silenced", false );
			gameeventmanager->FireEvent( event );
		}

	}
	else if ((m_fThrowTime > 0) && (m_fThrowTime < gpGlobals->curtime))
	{
		// only decrement our ammo when we actually create the projectile
		DecrementAmmo( pPlayer );

		ThrowGrenade();
	}
	else if( !m_bIsHeldByPlayer )
	{
		// Has the throw animation finished playing
		if( m_flTimeWeaponIdle < gpGlobals->curtime )
		{
			// if we're officially out of grenades, ditch this weapon
			int nAmmoCount = pPlayer->GetAmmoCount(m_iPrimaryAmmoType);
			if( nAmmoCount <= 0 )
			{
				pPlayer->Weapon_Drop( this, nullptr, nullptr );
				//pPlayer->RemoveWeaponOnPlayer( this );
				UTIL_Remove(this);
			}

			else
			{
				pPlayer->SwitchToNextBestWeapon( this );
			}
			return;	//don't animate this grenade any more!
		}	
	}
	else if( !m_bRedraw )
	{
		BaseClass::ItemPostFrame_Impl();
	}
}

	int CBaseCSGrenade::CapabilitiesGet_Impl()
	{
		return bits_CAP_WEAPON_RANGE_ATTACK1; 
	}

	//-----------------------------------------------------------------------------
	// Purpose: 
	// Input  : *pOwner - 
	//-----------------------------------------------------------------------------
	void CBaseCSGrenade::DecrementAmmo( CBaseCombatCharacter *pOwner )
	{
		pOwner->RemoveAmmo( 1, m_iPrimaryAmmoType );
	}

	void CBaseCSGrenade::StartGrenadeThrow()
	{
		m_fThrowTime = gpGlobals->curtime + 0.1f;

		CBroadcastRecipientFilter filter;
		CSoundParameters params;
		if ( GetParametersForSound( GetShootSound( SINGLE ), params, nullptr ) )
		{
			//CPASAttenuationFilter filter( this );
			EmitSound( filter, entindex(), GetShootSound( SINGLE )); 
		}

		//WeaponSound(SINGLE, gpGlobals->curtime + 3.0f);
	}

	void CBaseCSGrenade::ThrowGrenade()
	{
		CBasePlayer *pPlayer = ToBasePlayer( GetOwner() );
		if ( !pPlayer )
		{
			contract_assert( false );
			return;
		}

		QAngle angThrow = pPlayer->GetFinalAimAngle();

		if ( angThrow[PITCH] > 90.0f )
		{
			angThrow[PITCH] -= 360.0f;
		}
		else if ( angThrow[PITCH] < -90.0f )
		{
			angThrow[PITCH] += 360.0f;
		}

		contract_assert( ( angThrow[PITCH] <= 90.0f && angThrow[PITCH] >= -90.0f ) && "Grenade throw pitch angle must be between -90 and 90 for the adustments to work." );

		// NB. a pitch of +90 is looking straight down, -90 is looking straight up

		// add a 10 degrees upwards angle to the throw when looking horizontal, lerp the upwards boost to 0 at the pitch extremes
		angThrow[PITCH] -= 10.0f * (90.0f - std::fabsf(angThrow[PITCH])) / 90.0f;

		const float kBaseVelocity = GetThrowVelocity();
		//const float kThrowVelocityClampRatio = 750.0f / 540.0f;	// from original CSS values
			
		//float flVel = clamp((90 - angThrow.x) / 90, 0.0f, kThrowVelocityClampRatio) * kBaseVelocity;
		float flVel = clamp( (kBaseVelocity * 0.9f), 15, 750 );

		//clamp the throw strength ranges just to be sure
		float flClampedThrowStrength = m_flThrowStrength;
		flClampedThrowStrength = clamp( flClampedThrowStrength, 0.0f, 1.0f );

		flVel *= Lerp( flClampedThrowStrength, GRENADE_SECONDARY_DAMPENING, 1.0f );
		Vector vForward;
		AngleVectors( angThrow, &vForward );

		Vector vecSrc = pPlayer->GetAbsOrigin() + pPlayer->GetViewOffset();

		vecSrc += Vector(0, 0, Lerp( flClampedThrowStrength, -GRENADE_SECONDARY_LOWER, 0.0f ) );
		// We want to throw the grenade from 16 units out.  But that can cause problems if we're facing
		// a thin wall.  Do a hull trace to be safe.
		// Wills: Moved the trace length out to 22 inches, then subtract 6. This way we default to 16, 
		// but pull back 6 from wherever we hit, so we don't emit from EXACTLY inside the close surface, which can lead to 
		// the grenade penetrating the wall anyway.
		trace_t trace;
		Vector mins( -2, -2, -2 );
		Vector maxs(  2,  2,  2 );
		UTIL_TraceHull( vecSrc, vecSrc + vForward * 22, mins, maxs, MASK_SOLID | CONTENTS_GRENADECLIP, pPlayer, COLLISION_GROUP_NONE, &trace );
		vecSrc = trace.endpos - (vForward * 6);

		Vector vecThrow = vForward * flVel + (pPlayer->GetAbsVelocity() * 1.25);

		EmitGrenade( vecSrc, vec3_angle, vecThrow, AngularImpulse(600,random_valve->RandomInt(-1200,1200),0), pPlayer, GetCSWpnData() );

		m_bHasEmittedProjectile = true; // Flag the grenade weapon as having emitted a projectile. The 'grenade' is now flying away from the player, so we don't want to drop *this* grenade on death (that'll make a duplicate)

		m_bRedraw = true;
		m_bIsHeldByPlayer = false;
		m_fThrowTime = 0.0f;

		CCSPlayer *pCSPlayer = ToCSPlayer( pPlayer );

		if ( pCSPlayer )
		{
			int iWeaponId = GetCSWeaponID();

			pCSPlayer->PlayerUsedGrenade( iWeaponId );

			if ( !sv_ignoregrenaderadio.GetBool() )
			{
				if ( iWeaponId == WEAPON_FLASHBANG )
					pCSPlayer->Radio( "Radio.Flashbang",   "#SFUI_TitlesTXT_Flashbang_in_the_hole", true );
				else if ( iWeaponId == WEAPON_SMOKEGRENADE )
					pCSPlayer->Radio( "Radio.Smoke",   "#SFUI_TitlesTXT_Smoke_in_the_hole", true );
				else if ( iWeaponId == WEAPON_MOLOTOV )
					pCSPlayer->Radio( "Radio.Molotov",   "#SFUI_TitlesTXT_Molotov_in_the_hole", true );
				else if ( iWeaponId == WEAPON_INCGRENADE )
					pCSPlayer->Radio( "Radio.Incendiary",   "#SFUI_TitlesTXT_Incendiary_in_the_hole", true );
				else if ( iWeaponId == WEAPON_DECOY )
					pCSPlayer->Radio( "Radio.Decoy",   "#SFUI_TitlesTXT_Decoy_in_the_hole", true );
				else
					pCSPlayer->Radio( "Radio.FireInTheHole",   "#SFUI_TitlesTXT_Fire_in_the_hole", true );
			}
			CCS_GameStats.IncrementStat( pCSPlayer, CSSTAT_GRENADES_THROWN, 1 );
		}

		IGameEvent * event = gameeventmanager->CreateEvent( "grenade_thrown" );
		if ( event )
		{
			const char *weaponName = STRING( m_iClassname );
			if ( IsWeaponClassname( weaponName ) )
			{
				weaponName += WEAPON_CLASSNAME_PREFIX_LENGTH;
			}

			event->SetInt( "userid", pPlayer->GetUserID() );
			event->SetString( "weapon", weaponName );
			gameeventmanager->FireEvent( event );
		}
	}

	void CBaseCSGrenade::DropGrenade()
	{
		CBasePlayer *pPlayer = ToBasePlayer( GetOwner() );
		if ( !pPlayer )
		{
			contract_assert( false );
			return;
		}

		Vector vForward;
		pPlayer->EyeVectors( &vForward );
		Vector vecSrc = pPlayer->GetAbsOrigin() + pPlayer->GetViewOffset() + vForward * 16; 

		Vector vecVel = pPlayer->GetAbsVelocity();

		EmitGrenade( vecSrc, vec3_angle, vecVel, AngularImpulse(600,random_valve->RandomInt(-1200,1200),0), pPlayer, GetCSWpnData() );

		CCSPlayer *pCSPlayer = ToCSPlayer( pPlayer );
		if( pCSPlayer )
		{
			CCS_GameStats.IncrementStat( pCSPlayer, CSSTAT_GRENADES_THROWN, 1 );
		}

		m_bRedraw = true;
		m_bIsHeldByPlayer = false;
		m_fThrowTime = 0.0f;
	}

	void CBaseCSGrenade::EmitGrenade_Impl( Vector vecSrc, QAngle vecAngles, Vector vecVel, AngularImpulse angImpulse, CBasePlayer *pPlayer, const CCSWeaponInfo& weaponInfo )
	{
		contract_assert( 0 && "CBaseCSGrenade::EmitGrenade should not be called. Make sure to implement this in your subclass!\n" );
	}

	bool CBaseCSGrenade::AllowsAutoSwitchFrom_Impl( void ) const
	{
		return !m_bPinPulled;
	}

bool CBaseCSGrenade::IsPinPulled() const
{
	return m_bPinPulled;
}

class CBaseCombatWeapon;
class CCSPlayer;

using namespace ::ks::reflect;

// Purpose: base class for belt items, eg pills and adrenaline

IMPLEMENT_NETWORKCLASS_ALIASED( WeaponBaseItem, DT_WeaponBaseItem )

IMPLEMENT_REFLECT_TABLE( CWeaponBaseItem, DT_WeaponBaseItem );

CWeaponBaseItem::CWeaponBaseItem()
{
	m_bRedraw = false;
}

//--------------------------------------------------------------------------------------------------------
void CWeaponBaseItem::Spawn_Impl( void )
{
	m_UseTimer.Invalidate();
	BaseClass::Spawn_Impl();
	SetCollisionGroup( COLLISION_GROUP_WEAPON );
}

//--------------------------------------------------------------------------------------------------------
bool CWeaponBaseItem::Deploy_Impl( void )
{
	m_bRedraw = false;
	m_UseTimer.Invalidate();
	return BaseClass::Deploy_Impl();
}

//--------------------------------------------------------------------------------------------------------
bool CWeaponBaseItem::Holster_Impl( CBaseCombatWeapon *pSwitchingTo )
{
	m_bRedraw = false;
	m_UseTimer.Invalidate();
	return BaseClass::Holster_Impl( pSwitchingTo );
}

//--------------------------------------------------------------------------------------------------
// bool CWeaponBaseItem::CanExtendHelpingHand( void ) const
// {
// 	return !m_UseTimer.HasStarted() && BaseClass::CanExtendHelpingHand();
// }

//--------------------------------------------------------------------------------------------------------
void CWeaponBaseItem::PrimaryAttack_Impl( void )
{
	CCSPlayer *pPlayer = ToCSPlayer( GetPlayerOwner() );
	if (pPlayer == nullptr)
		return;

	if ( m_UseTimer.HasStarted() )
	{
		return;
	}

// 	if ( HelpingHandPrimaryAttack() )
// 	{
// 		return;
// 	}

	if ( !CanUseOnSelf( pPlayer ) )
		return;

	SendWeaponAnim( ACT_VM_PRIMARYATTACK );
	pPlayer->DoAnimationEvent( PLAYERANIMEVENT_FIRE_GUN_PRIMARY );

	OnStartUse( pPlayer );

	m_UseTimer.Start( GetUseTimerDuration() );
}

float CWeaponBaseItem::GetUseTimerDuration_Impl( void )
{
	return SequenceDuration();
}

extern ConVar z_use_belt_item_tolerance;

//--------------------------------------------------------------------------------------------------------
void CWeaponBaseItem::SecondaryAttack_Impl( void )
{
	CCSPlayer *pPlayer = ToCSPlayer( GetPlayerOwner() );
	if (pPlayer == nullptr)
		return;

	if ( m_UseTimer.HasStarted() )
		return;

// 	static const float GiveRange = 256.0f;
// 	CCSPlayer *target = ToCSPlayer( pPlayer->FindUseEntity( GiveRange, 0.0f, z_use_belt_item_tolerance.GetFloat(), NULL, true ) ); // Prefer to hit players
// 	if ( target && target->IsOnASurvivorTeam() && !target->IsIncapacitated() )
// 	{
// #ifdef GAME_DLL
// 		pPlayer->GiveActiveWeapon( target );
// #endif
// 		return;
// 	}

	BaseClass::SecondaryAttack_Impl();
}

//--------------------------------------------------------------------------------------------------------
/**
* Called when no buttons are pressed
*/
void CWeaponBaseItem::WeaponIdle_Impl( void )
{
}

//-----------------------------------------------------------------------------
// Purpose: 
// Output : Returns true on success, false on failure.
//-----------------------------------------------------------------------------
bool CWeaponBaseItem::Reload_Impl()
{
	if ( ( m_bRedraw ) && ( m_flNextPrimaryAttack <= gpGlobals->curtime ) && ( m_flNextSecondaryAttack <= gpGlobals->curtime ) )
	{
		//Redraw the weapon
		SendWeaponAnim( ACT_VM_DRAW );

		//Update our times
		m_flNextPrimaryAttack = gpGlobals->curtime + SequenceDuration();
		m_flNextSecondaryAttack = gpGlobals->curtime + SequenceDuration();

		SetWeaponIdleTime( gpGlobals->curtime + SequenceDuration() );

		//Mark this as done
		//	m_bRedraw = false;
	}

	return true;
}

//--------------------------------------------------------------------------------------------------------
/**
* Called each frame by the player PostThink
*/
void CWeaponBaseItem::ItemPostFrame_Impl( void )
{
	CCSPlayer *pPlayer = ToCSPlayer( GetPlayerOwner() );
	if ( !pPlayer )
		return;

	int buttons = pPlayer->m_nButtons;

	BaseClass::ItemPostFrame_Impl();

	if ( m_UseTimer.HasStarted() && m_UseTimer.IsElapsed() )
	{
		// pills can only help you so much
		CCSPlayer *pPlayer = ToCSPlayer( GetPlayerOwner() );
		if ( !pPlayer || !pPlayer->IsAlive() )
		{
			m_UseTimer.Invalidate();
			return;
		}
		CompleteUse( pPlayer );
		// BaseClass::ItemPostFrame() clears IN_ATTACK2, so we restore it here to prevent the next weapon from bashing immediately
		pPlayer->m_nButtons = buttons;

		m_bRedraw = true;
		m_UseTimer.Invalidate();

		// remove the ammo
		pPlayer->RemoveAmmo( 1, m_iPrimaryAmmoType );

		if ( pPlayer->GetAmmoCount(m_iPrimaryAmmoType) <= 0 )
		{
			pPlayer->Weapon_Drop( this, nullptr, nullptr );
			UTIL_Remove( this );
		}
		else
		{
			pPlayer->SwitchToNextBestWeapon( this );
		}
	}

}

// //--------------------------------------------------------------------------------------------------------
// bool CWeaponBaseItem::OnHit( trace_t &trace, const Vector &swingVector, bool firstTime ) 
// {
// 	if ( trace.Ent<CBaseEntity>() && trace.Ent<CBaseEntity>()->IsPlayer() && IsASurvivorTeam( trace.Ent<CBaseEntity>()->GetTeamNumber() ) )
// 		return false;	// don't hit survivors who are outside of heal range if we're trying to get close and heal them.
// 
// 	return BaseClass::OnHit( trace, swingVector, firstTime );
// }

//--------------------------------------------------------------------------------------------------------
bool CWeaponBaseItem::SendWeaponAnim_Impl( int iActivity )
{
	//iActivity = TranslateViewmodelActivity( (Activity)iActivity );
	return BaseClass::SendWeaponAnim_Impl( iActivity );
}

//--------------------------------------------------------------------------------------------------------
bool CWeaponBaseItem::CanFidget( void )
{
	return false;
}

//--------------------------------------------------------------------------------------------------------

bool CWeaponBaseItem::HasPrimaryAmmo_Impl( void )
{
	return true;
}

bool CWeaponBaseItem::CanBeSelected_Impl( void )
{
	return true;
}

class CBaseCombatCharacter;
class CBaseCombatWeapon;
class CBaseEntity;
class CBasePlayer;
class CBaseViewModel;
class CCSPlayer;
class CConfigurationForHighPriorityUseEntity_t;
class CTakeDamageInfo;
class CUserCmd;
struct inputdata_t;

using namespace ::ks::reflect;

static constexpr auto BLINK_INTERVAL = 2.5;
inline constexpr const char *PLANTED_C4_MODEL = "models/weapons/w_ied_dropped.mdl";
static constexpr auto HEIST_MODE_C4_TIME = 25;

static constexpr auto WEAPON_C4_ARM_TIME = 3.0;

static constexpr auto WEAPON_C4_UPDATE_LAST_VALID_PLAYER_HELD_POSITION_INTERVAL = 0.2;

// amount of time a player can stop defusing and continue
static const float C4_DEFUSE_GRACE_PERIOD = 0.5f;

// amount of time a player is forced to continue defusing after not USEing. this effects other player's ability to interrupt
static const float C4_DEFUSE_LOCKIN_PERIOD = 0.05f;	

extern ConVar mp_anyone_can_pickup_c4;
extern ConVar mp_c4_cannot_be_defused;

static void clear_bombs( const CCommand &args );
static ConCommand clear_bombs_command( side_registry(), "clear_bombs", clear_bombs, "", FCVAR_CHEAT );
static void clear_bombs( const CCommand &args )
{
	for ( CPlantedC4 *pC4 : g_PlantedC4s )
	{
		if ( pC4 )
		{
			UTIL_Remove( pC4 );
		}
	}
	g_PlantedC4s.clear();
}

LINK_ENTITY_TO_CLASS( planted_c4, CPlantedC4 );
PRECACHE_REGISTER( SERVERGLOBAL, planted_c4 );

IMPLEMENT_REFLECT_DATAMAP( CPlantedC4 )
	
IMPLEMENT_REFLECT_SERVERCLASS( CPlantedC4, DT_PlantedC4 )

	std::vector< CPlantedC4* > g_PlantedC4s;

	CPlantedC4::CPlantedC4()
	{
		g_PlantedC4s.push_back( this );

		// [tj] No planter initially
		m_pPlanter = nullptr;
		m_pBombDefuser = nullptr; //No Defuser Initially

		// [tj] Assume this is the original owner
		m_bPlantedAfterPickup = false;

		m_bTrainingPlacedByPlayer = false;
		m_bVoiceAlertFired = false;

		SetSpotRules( CCSEntitySpotting::SPOT_RULE_CT | CCSEntitySpotting::SPOT_RULE_ALWAYS_SEEN_BY_T );
	}

	CPlantedC4::~CPlantedC4()
	{
		ks::erase_first( g_PlantedC4s, this );

		RemoveControlPanels();
	}

	void CPlantedC4::Spawn_Impl()
	{
		BaseClass::Spawn_Impl();

		SetMoveType( MOVETYPE_NONE );
		SetSolid( SOLID_NONE );
		AddFlag( FL_OBJECT );

		SetModel( PLANTED_C4_MODEL );
		SetSequence(1);	// this sequence keeps the toggle switch in the 'up' position

		SetCollisionBounds( Vector( 0, 0, 0 ), Vector( 8, 8, 8 ) );

		// Detonate in "time" seconds
		SetThink( &CPlantedC4::C4Think );

		SetNextThink( gpGlobals->curtime + 0.1f );

		if ( CSGameRules() && CSGameRules()->IsPlayingCoopMission() && mp_anyone_can_pickup_c4.GetBool() )
			m_flTimerLength = 9999;
		else
			m_flTimerLength = mp_c4timer.GetInt();

		m_flC4Blow = gpGlobals->curtime + m_flTimerLength;
		m_fLastDefuseTime = 0.0f;
		m_bBeingDefused = false;
		m_bHasExploded = false;
		m_bBombDefused = false;

		SetFriction( 0.9 );

		m_flDefuseLength = 0.0f;

		SpawnControlPanels();

		VisibilityMonitor_AddEntity( this, 600.0f, nullptr, nullptr );
	}

	int CPlantedC4::UpdateTransmitState_Impl()
	{
		return SetTransmitState( FL_EDICT_FULLCHECK );
	}

	int CPlantedC4::ShouldTransmit_Impl( const CCheckTransmitInfo *pInfo )
	{
		// Terrorists always need this object for the radar
		// Everybody needs it for hiding the round timer and showing the planted C4 scenario icon
		return FL_EDICT_ALWAYS;
	}

	void CPlantedC4::Precache_Impl()
	{
		PrecacheModel( "models/weapons/w_c4_planted.mdl" ); // old, unused
		PrecacheModel( PLANTED_C4_MODEL );
		PrecacheModel( "models/props/de_overpass/balloon.mdl" );
		PrecacheParticleSystem( "weapon_confetti_balloons" );
		PrecacheModel( "models/weapons/w_eq_multimeter.mdl" );
	}

	void CPlantedC4::GetControlPanelInfo( int nPanelIndex, const char *&pPanelName )
	{
		pPanelName = "c4_panel";
	}

	void CPlantedC4::GetControlPanelClassName( int nPanelIndex, const char *&pPanelName )
	{
		pPanelName = "vgui_screen";
	}

	//-----------------------------------------------------------------------------
	// This is called by the base object when it's time to spawn the control panels
	//-----------------------------------------------------------------------------
	void CPlantedC4::SpawnControlPanels()
	{
	}

	void CPlantedC4::RemoveControlPanels()
	{
	}

	void CPlantedC4::SetTransmit_Impl( CCheckTransmitInfo *pInfo, bool bAlways )
	{
		// Are we already marked for transmission?
		if ( (*pInfo->m_pTransmitEdict)[ entindex() ] )
			return;

		BaseClass::SetTransmit_Impl( pInfo, bAlways );
	}

	CPlantedC4* CPlantedC4::ShootSatchelCharge( CCSPlayer *pevOwner, Vector vecStart, QAngle vecAngles )
	{
		CPlantedC4 *pGrenade;
		bool bTrainingPlacedByPlayer = false;
		if ( CSGameRules()->IsPlayingTraining() )
		{
			pGrenade = entity_cast<CPlantedC4Training>( CreateEntityByName( "planted_c4_training" ) );
			bTrainingPlacedByPlayer = true;
		}
		else
		{
			pGrenade = entity_cast<CPlantedC4>( CreateEntityByName( "planted_c4" ) );
		}

		if ( pGrenade )
		{
			vecAngles[0] = 0;
			vecAngles[2] = 0;
			pGrenade->Init( pevOwner, vecStart, vecAngles, bTrainingPlacedByPlayer );
			return pGrenade;
		}
		else
		{
			Warning( "Can't create planted_c4 entity!\n" );
			return nullptr;
		}
	}

	void CPlantedC4::Init_Impl( CCSPlayer *pevOwner, Vector vecStart, QAngle vecAngles, bool bTrainingPlacedByPlayer )
	{
		SetAbsOrigin( vecStart );
		SetAbsAngles( vecAngles );
		SetOwnerEntity( pevOwner );
		SetPlanter( pevOwner );

		m_bTrainingPlacedByPlayer = bTrainingPlacedByPlayer;
		if ( !m_bTrainingPlacedByPlayer )
			m_bBombTicking = true;

		Spawn();
	}

	void CPlantedC4::C4Think()
	{
		if (!IsInWorld())
		{
			UTIL_Remove( this );
			return;
		}

		// network the defuser handle
		if ( m_bBeingDefused )
		{
			m_hBombDefuser = m_pBombDefuser;
			SetBodygroupPreset( "show_clips" );
		}
		else
		{
			m_hBombDefuser = INVALID_EHANDLE;
			SetBodygroupPreset( "hide_clips" );
		}

		if ( m_bHasExploded )
		{
			if ( CSGameRules()->IsPlayingTraining() )
			{
				SetThink( &CBaseEntity::SUB_Remove );
				SetNextThink( gpGlobals->curtime + 1.0f );

				if ( m_pBombDefuser )
				{
					m_pBombDefuser->m_bIsDefusing = false;
					m_pBombDefuser->SetProgressBarTime( 0 );
					m_pBombDefuser->OnCanceledDefuse();
					m_pBombDefuser = nullptr;
				}

				m_bBeingDefused = false;
				m_flDefuseCountDown = 0;
				m_flDefuseLength = 0;
			}

			return;
		}

		//Bomb is not ticking, don't think anymore
		if( !IsBombActive() )
		{
			SetThink( nullptr );
			return;
		}
		// [hpe:jason] Decrease the latency between c4 think updates
		SetNextThink( gpGlobals->curtime + 0.05f );

		// let the bots hear the bomb beeping
		// BOTPORT: Emit beep events at same time as client effects
		IGameEvent * event = gameeventmanager->CreateEvent( "bomb_beep" );
		if( event )
		{
			event->SetInt( "entindex", entindex() );
			gameeventmanager->FireEvent( event );
		}
		
		// 4 seconds before the bomb blows up, have anyone close by on each team say something about it going to blow
		if (m_flC4Blow - 3.0 <= gpGlobals->curtime && !m_bVoiceAlertFired)
		{
			CCSPlayer *pCT = nullptr;
			CCSPlayer *pT = nullptr;
			for ( int i = 1; i <= MAX_PLAYERS; i++ )
			{
				CCSPlayer *pPlayer = ToCSPlayer( UTIL_PlayerByIndex( i ) );
				if ( pPlayer && pPlayer->IsAlive() )
				{
					if ( !pCT && pPlayer->GetTeamNumber() == TEAM_CT && pCT != m_pBombDefuser )
					{
						if ((GetAbsOrigin() - pPlayer->GetAbsOrigin()).AsVector2D().IsLengthLessThan( 1200.0 ))
							pCT = pPlayer;
					}
					else if ( !pT && pPlayer->GetTeamNumber() == TEAM_TERRORIST )
					{
						if ((GetAbsOrigin() - pPlayer->GetAbsOrigin()).AsVector2D().IsLengthLessThan( 1200.0 ))
							pT = pPlayer;
					}
				}

				// we have a player from both teams, don't need to find anymore
				if ( pCT && pT )
					break;
			}

			if ( pCT && (!m_bBeingDefused || (m_bBeingDefused && (m_flDefuseCountDown > m_flC4Blow) ) ) )
			{
				pCT->Radio( "Radio.GetOutOfThere", "", true );
				m_bVoiceAlertFired = true;
			}

			if ( pT )
			{
				pT->Radio( "Radio.GetOutOfThere", "", true );
				m_bVoiceAlertFired = true;
			}
		}

		// IF the timer has expired ! blow this bomb up!
		if (m_flC4Blow <= gpGlobals->curtime)
		{
			// kick off the person trying to defuse the bomb
			if ( m_pBombDefuser )
			{
				m_pBombDefuser->m_bIsDefusing = false;
				m_pBombDefuser->SetProgressBarTime( 0 );
				m_pBombDefuser->OnCanceledDefuse();
				m_pBombDefuser = nullptr;
				m_bBeingDefused = false;
			}

			// for the music, we added a tension filled second after the bomb has ceased to be defusable and explode 1 second after
			if (m_flC4Blow + 1.0f <= gpGlobals->curtime)
			{
				// give the bomber credit for planting the bomb
				CCSPlayer* pBombOwner = ToCSPlayer(GetOwnerEntity());

//				NOTE[pmf]: removed by design decision
// 				if ( pBombOwner )
// 				{
// 					if (CSGameRules()->m_iRoundWinStatus == WINNER_NONE)
// 						pBombOwner->IncrementFragCount( 3 );
// 				}

				CSGameRules()->m_bBombDropped = false;

				trace_t tr;
				Vector vecSpot = GetAbsOrigin();
				vecSpot[2] += 8;

				UTIL_TraceLine( vecSpot, vecSpot + Vector ( 0, 0, -40 ), MASK_SOLID, this, COLLISION_GROUP_NONE, &tr );

				Explode( &tr, DMG_BLAST );

				CSGameRules()->m_bBombPlanted = false;

				CCS_GameStats.Event_BombExploded(pBombOwner);

				IGameEvent * event = gameeventmanager->CreateEvent( "bomb_exploded" );
				if( event )
				{
					event->SetInt( "userid", pBombOwner?pBombOwner->GetUserID():-1 );
					event->SetInt( "site", m_iBombSiteIndex );
					event->SetInt( "priority", 20 ); // bomb_exploded
					gameeventmanager->FireEvent( event );
				}

				RemoveControlPanels();

				// skip additional processing once the bomb has exploded
				return;
			}

		}

		// make sure our defuser exists
		if ( m_bBeingDefused && (m_pBombDefuser == nullptr) )
		{
			m_bBeingDefused = false;
		}

		//if the defusing process has started
		if ( m_bBeingDefused && (m_pBombDefuser != nullptr) && mp_c4_cannot_be_defused.GetBool() == false )
		{
			//if the defusing process has not ended yet
			if ( gpGlobals->curtime < m_flDefuseCountDown )
			{
				int iOnGround = FBitSet( m_pBombDefuser->GetFlags(), FL_ONGROUND );

				const CUserCmd *pCmd = m_pBombDefuser->GetLastUserCommand();
				bool bPlayerStoppedHoldingUse = !(pCmd->buttons & IN_USE) && (gpGlobals->curtime > m_fLastDefuseTime + C4_DEFUSE_LOCKIN_PERIOD);

				CConfigurationForHighPriorityUseEntity_t cfgUseEntity;
				bool bPlayerUseIsValidNow = m_pBombDefuser->GetUseConfigurationForHighPriorityUseEntity( this, cfgUseEntity ) &&
					( cfgUseEntity.m_pEntity == this ) && cfgUseEntity.UseByPlayerNow( m_pBombDefuser, cfgUseEntity.k_EPlayerUseType_Progress );

				//if the bomb defuser has stopped defusing the bomb
				if ( bPlayerStoppedHoldingUse || !bPlayerUseIsValidNow || !iOnGround )
				{
					if ( !iOnGround && m_pBombDefuser->IsAlive() )
						ClientPrint( m_pBombDefuser, HUD_PRINTCENTER, "#SFUI_Notice_C4_Defuse_Must_Be_On_Ground");

					// tell the bots someone has aborted defusing
					IGameEvent * event = gameeventmanager->CreateEvent( "bomb_abortdefuse" );
					if( event )
					{
						event->SetInt("userid", m_pBombDefuser->GetUserID() );
						event->SetInt( "priority", 5 ); // bomb_abortdefuse
						gameeventmanager->FireEvent( event );
					}

					//cancel the progress bar
					m_pBombDefuser->SetProgressBarTime( 0 );
					m_pBombDefuser->OnCanceledDefuse();

					// release the player from being frozen
					m_pBombDefuser->m_bIsDefusing = false;
					m_bBeingDefused = false;
				}

				return;
			}
			// training has to pick elements
			else if ( m_pBombDefuser->IsAlive() && CSGameRules()->IsPlayingTraining() )
			{
				Vector soundPosition = m_pBombDefuser->GetAbsOrigin() + Vector( 0, 0, 5 );
				CPASAttenuationFilter filter( soundPosition );

				IGameEvent * event = gameeventmanager->CreateEvent( "bomb_defused" );
				if( event )
				{
					event->SetInt("userid", m_pBombDefuser->GetUserID() );
					event->SetInt("site", m_iBombSiteIndex );
					event->SetInt( "priority", 5 ); // bomb_defused
					gameeventmanager->FireEvent( event );
				}

				EmitSound( filter, 0, "c4.disarmfinish", &GetAbsOrigin() );
				
				// The bomb has just been disarmed.. Check to see if the round should end now
				m_bBombTicking = false;

				// release the player from being frozen
				m_pBombDefuser->m_bIsDefusing = false;

				// Clear their progress bar.
				m_pBombDefuser->SetProgressBarTime( 0 );

				m_pBombDefuser = nullptr;
				m_bBeingDefused = false;

				m_flDefuseLength = 10;

				m_OnBombDefused.FireOutput(this, m_pBombDefuser);
				return;
			}
			//if the defuse process has ended, kill the c4 (for safety we also check whether the Terrorists have already won the round in which case we cannot score the defuse!)
			else if ( m_pBombDefuser->IsAlive() && ( CSGameRules()->m_iRoundWinStatus != WINNER_TER ) )
			{
				bool roundWasAlreadyWon = ( CSGameRules()->m_iRoundWinStatus != WINNER_NONE );	// This condition checks whether CTs already won the round
				// Check if there are Terrorists alive
				bool bTerroristsAlive = false;
				for ( int i = 1; i <= MAX_PLAYERS; i++ )
				{
					CCSPlayer* pCheckPlayer = (CCSPlayer*)UTIL_PlayerByIndex( i );
					if ( !pCheckPlayer )
						continue;
					if ( pCheckPlayer->GetTeamNumber() != TEAM_TERRORIST )
						continue;
					if ( pCheckPlayer->IsAlive() )
					{
						bTerroristsAlive = true;
						break;
					}
				}

				// set down-to-the-wire defuse fun fact
				m_pBombDefuser->SetDefusedBombWithThisTimeRemaining( m_flC4Blow - gpGlobals->curtime );

				CCS_GameStats.Event_BombDefused(m_pBombDefuser);
				CSGameRules()->ScoreBombDefuse( m_pBombDefuser, ( bTerroristsAlive && !roundWasAlreadyWon ) );
				m_pBombDefuser->AddAccountAward( PlayerCashAward::BOMB_DEFUSED );

				// record in matchstats
				if ( CSGameRules()->ShouldRecordMatchStats() )
				{
					int iCurrentRound = CSGameRules()->GetTotalRoundsPlayed();
					++ m_pBombDefuser->m_iMatchStats_Objective.GetForModify( iCurrentRound );

					// Keep track of Match stats in QMM data
					if ( CCSGameRules::CQMMPlayerData_t *pQMM = CSGameRules()->QueuedMatchmakingPlayersDataFind( m_pBombDefuser->GetHumanPlayerAccountID() ) )
					{
						pQMM->m_iMatchStats_Objective[ iCurrentRound ] = m_pBombDefuser->m_iMatchStats_Objective.Get( iCurrentRound );
					}
				}

				if ( !roundWasAlreadyWon )
				{
					// All alive CTs also get assistance credit for bomb defuse.
					// This way if all Terrorists are eliminated then all alive CTs get 1pt and defuser gets 2pt;
					// if a Terrorist remains alive then the defuser gets 5 pts and all other alive
					// teammates get 1 pt for assist / suppressing fire.
					for ( int i = 1; i <= MAX_PLAYERS; i++ )
					{
						CCSPlayer* pCheckPlayer = (CCSPlayer*)UTIL_PlayerByIndex( i );
						if ( !pCheckPlayer )
							continue;
						if ( pCheckPlayer->GetTeamNumber() != TEAM_CT )
							continue;
						if ( pCheckPlayer->IsAlive() )
							CSGameRules()->ScoreBombDefuse( pCheckPlayer, false );
					}
				}

				IGameEvent * event = gameeventmanager->CreateEvent( "bomb_defused" );
				if( event )
				{
					event->SetInt("userid", m_pBombDefuser->GetUserID() );
					event->SetInt("site", m_iBombSiteIndex );
					event->SetInt( "priority", 5 ); // bomb_defused
					gameeventmanager->FireEvent( event );

					m_pBombDefuser->AwardAchievement( CSWinBombDefuse );

					float timeToDetonation = ( m_flC4Blow - gpGlobals->curtime );

					if ( (timeToDetonation > 0.0f) && (timeToDetonation <= AchievementConsts::BombDefuseCloseCall_MaxTimeRemaining) )
					{
						// Give achievement for defusing with < 1 second before detonation
						m_pBombDefuser->AwardAchievement( CSBombDefuseCloseCall );
					}

					// [dwenger] Added for fun-fact support
					if ( m_pBombDefuser->PickedUpDefuser() )
					{
						// Defuser kit was picked up, so set the fun fact
						m_pBombDefuser->SetDefusedWithPickedUpKit( true );
					}
				}

				Vector soundPosition = m_pBombDefuser->GetAbsOrigin() + Vector( 0, 0, 5 );
				CPASAttenuationFilter filter( soundPosition );

				EmitSound( filter, 0, "c4.disarmfinish", &GetAbsOrigin() );

				// The bomb has just been disarmed.. Check to see if the round should end now
				m_bBombTicking = false;

				// release the player from being frozen
				m_pBombDefuser->m_bIsDefusing = false;

				CSGameRules()->m_bBombDefused = true;
				
				if ( CSGameRules() && CSGameRules()->IsCSGOBirthday() )
				{
					DispatchParticleEffect( "weapon_confetti_balloons", GetAbsOrigin(), QAngle( 0, 0, 0 ) );
					CPASAttenuationFilter filter( this );
					filter.UsePredictionRules();
					EmitSound( filter, entindex(), "Weapon_PartyHorn.Single" );
					//EmitSound( filter, entindex(), "Birthday_PartyHorn.VO" );
					//C_BaseEntity::EmitSound(filter, SOUND_FROM_LOCAL_PLAYER, "Birthday_PartyHorn.VO");
				}

				// Setup MVP granting class in case round wasn't already won
				class CPlantedC4DefusedMVP
				{
				public:
					CCSPlayer* operator()()
					{
						if( m_pBombDefuser->HasControlledBotThisRound() )
						{ 
							// [dkorus] if we controlled a bot this round, use standard MVP conditions
							return CSGameRules()->CalculateEndOfRoundMVP();
						}

						bool bTerroristsAlive = false;
						for ( int i = 1; i <= MAX_PLAYERS; i++ )
						{
							CCSPlayer* pCheckPlayer = (CCSPlayer*)UTIL_PlayerByIndex( i );
							if ( !pCheckPlayer )
								continue;
							if ( pCheckPlayer->GetTeamNumber() != TEAM_TERRORIST )
								continue;
							if ( pCheckPlayer->IsAlive() )
							{
								bTerroristsAlive = true;
								break;
							}
						}

						if ( bTerroristsAlive || ( m_pBombDefuser->GetNumRoundKills() && !m_pBombDefuser->m_iNumRoundTKs ) )
						{
							m_pBombDefuser->IncrementNumMVPs( CSMVP_BOMBDEFUSE );
							return m_pBombDefuser;
						}

						if ( CCSPlayer *pDefaultMvp = CSGameRules()->CalculateEndOfRoundMVP() )
							return pDefaultMvp;

						m_pBombDefuser->IncrementNumMVPs( CSMVP_BOMBDEFUSE );
						return m_pBombDefuser;
					}
					CHandle<CCSPlayer> m_pBombDefuser;
				} mvpHook;
				mvpHook.m_pBombDefuser = m_pBombDefuser;
				if ( !roundWasAlreadyWon )
					CSGameRules()->m_pfnCalculateEndOfRoundMVPHook.emplace( mvpHook );

				// [menglish] Give the bomb defuser an mvp if they ended the round
				CSGameRules()->CheckWinConditions();

				// Reset the MVP hook
				if ( !roundWasAlreadyWon )
					CSGameRules()->m_pfnCalculateEndOfRoundMVPHook.reset();

//				NOTE[pmf]: removed by design decision
// 				// give the defuser credit for defusing the bomb
// 				m_pBombDefuser->IncrementFragCount( 3 );

				CSGameRules()->m_bBombDropped = false;
				CSGameRules()->m_bBombPlanted = false;
				
				// Clear their progress bar.
				m_pBombDefuser->SetProgressBarTime( 0 );

				m_pBombDefuser = nullptr;
				m_bBeingDefused = false;
				m_bBombDefused = true;

				m_flDefuseLength = 10;

				m_OnBombDefused.FireOutput(this, m_pBombDefuser);

				return;
			}

			//if it gets here then the previouse defuser has taken off or been killed
			m_OnBombDefuseAborted.FireOutput(this, m_pBombDefuser);

			// tell the bots someone has aborted defusing
			IGameEvent * event = gameeventmanager->CreateEvent( "bomb_abortdefuse" );
			if ( event )
			{
				event->SetInt("userid", m_pBombDefuser->GetUserID() );
				event->SetInt( "priority", 5 ); // bomb_abortdefuse
				gameeventmanager->FireEvent( event );
			}

			// release the player from being frozen
			m_pBombDefuser->m_bIsDefusing = false;
			m_bBeingDefused = false;
			m_pBombDefuser = nullptr;
		}
	}

	// Regular explosions
	void CPlantedC4::Explode_Impl( trace_t *pTrace, int bitsDamageType )
	{
		// Check to see if the round is over after the bomb went off...
		CSGameRules()->m_bTargetBombed = true;
		m_bBombTicking = false;
		m_bHasExploded = true;
		m_bBombDefused = false;

		bool roundWasAlreadyWon = ( CSGameRules()->m_iRoundWinStatus != WINNER_NONE );

		// MVP hook to award the MVP to person who planted the bomb
		class CPlantedC4ExplodedMVP
		{
		public:
			CCSPlayer* operator()()
			{
				// All alive Terrorists also get credit for bomb exploding,
				// this intentionally may include the original planter.
				// This way if bomb planter survives until explosion he will
				// get 2 pts and all other alive teammates will get 1 pt
				// If bomb planter doesn't survive then he gets 1 pt and all
				// teammates who remained alive defending the bomb get 1 pt
				for ( int i = 1; i <= MAX_PLAYERS; i++ )
				{
					CCSPlayer* pCheckPlayer = (CCSPlayer*)UTIL_PlayerByIndex( i );
					if ( !pCheckPlayer )
						continue;
					if ( pCheckPlayer->GetTeamNumber() != TEAM_TERRORIST )
						continue;
					if ( pCheckPlayer->IsAlive() )
						CSGameRules()->ScoreBombExploded( pCheckPlayer );
				}

				if ( !pBombOwner )
					return CSGameRules()->CalculateEndOfRoundMVP();

				// Person who planted the bomb gets credit for the explosion
				CSGameRules()->ScoreBombExploded( pBombOwner );

				if( pBombOwner->HasControlledBotThisRound() )
				{ 
					// [dkorus] if we controlled a bot this round, use standard MVP conditions
					return CSGameRules()->CalculateEndOfRoundMVP();
				}
				else 
				{
					pBombOwner->IncrementNumMVPs( CSMVP_BOMBPLANT );
					return pBombOwner;
				}
			}
			CCSPlayer *pBombOwner;
		} mvpHook;
		mvpHook.pBombOwner = ToCSPlayer( GetOwnerEntity() );

		if ( !roundWasAlreadyWon )
			CSGameRules()->m_pfnCalculateEndOfRoundMVPHook.emplace( mvpHook );

		bool bWin = CSGameRules()->CheckWinConditions();
		if ( bWin && mvpHook.pBombOwner )
		{
			mvpHook.pBombOwner->AwardAchievement( CSWinBombPlant );

			//[tj]more specific achievement for planting the bomb after recovering it.
			if ( m_bPlantedAfterPickup )
			{
				mvpHook.pBombOwner->AwardAchievement( CSWinBombPlantAfterRecovery );
			}
		}

		if ( !roundWasAlreadyWon )
			CSGameRules()->m_pfnCalculateEndOfRoundMVPHook.reset();

		// Do the Damage
		float flBombRadius;
		
		if ( CSGameRules()->IsPlayingGunGameTRBomb() )
		{
			flBombRadius = 300;
		}
		else
		{
			flBombRadius = 500;
		}

		if ( g_pMapInfo )
			flBombRadius = g_pMapInfo->m_flBombRadius;

		// Output to the bomb target ent
		CBaseEntity *pTarget = nullptr;
		variant_t emptyVariant;
		while ((pTarget = gEntList.FindEntityByClassname( pTarget, "func_bomb_target" )) != nullptr)
		{
			//Adrian - But only to the one we want!
			if ( pTarget->entindex() != m_iBombSiteIndex )
				 continue;
			
			pTarget->AcceptInput( "BombExplode", this, this, emptyVariant, 0 );
				break;
		}	

		// Pull out of the wall a bit
		if ( pTrace->fraction != 1.0 )
		{
			SetAbsOrigin( pTrace->endpos + (pTrace->plane.normal * 0.6) );
		}

		{
			Vector pos = GetAbsOrigin() + Vector( 0,0,8 );

			// Make sure that the bomb exploding is a reliable effect that all clients on this server and GOTV receive
			CReliableBroadcastRecipientFilter filterBombExplodeReliable;

			// Try using the new particle system instead of temp ents
			QAngle	vecAngles;
			DispatchParticleEffect( "explosion_c4_500", pos, vecAngles, ( CBaseEntity * ) nullptr, int( -1 ), &filterBombExplodeReliable );
		}

		// Sound! for everyone
		CBroadcastRecipientFilter filter;
		EmitSound( filter, 0, "c4.explode", &GetAbsOrigin() );

		// Decal!
		UTIL_DecalTrace( pTrace, "Scorch" );

		// Shake!
		UTIL_ScreenShake( pTrace->endpos, 25.0, 150.0, 1.0, 3000, SHAKE_START );

		SetOwnerEntity( nullptr ); // can't traceline attack owner if this is set

		CSGameRules()->RadiusDamage( 
			CTakeDamageInfo( this, GetOwnerEntity(), flBombRadius, bitsDamageType ),
			GetAbsOrigin(),
			flBombRadius * 3.5,	//Matt - don't ask me, this is how CS does it.
			CLASS_NONE,
			true );	// IGNORE THE WORLD!!

		// send director message, that something important happed here
		/*
		MESSAGE_BEGIN( MSG_SPEC, SVC_DIRECTOR );
			WRITE_BYTE ( 9 );	// command length in bytes
			WRITE_BYTE ( DRC_CMD_EVENT );	// bomb explode
			WRITE_SHORT( ENTINDEX(this->edict()) );	// index number of primary entity
			WRITE_SHORT( 0 );	// index number of secondary entity
			WRITE_LONG( 15 | DRC_FLAG_FINAL );   // eventflags (priority and flags)
		MESSAGE_END();
		*/
	}

	// For CTs to defuse the c4
	void CPlantedC4::Use_Impl( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value )
	{
		//Can't defuse if its already defused or if it has blown up (or training)
		if( !IsBombActive() || m_flC4Blow < gpGlobals->curtime || mp_c4_cannot_be_defused.GetBool() == true )
		{
			SetUse( nullptr );
			return;
		}

		CCSPlayer *player = entity_cast<CCSPlayer>( pActivator );

		// Can't defuse a bomb if we're not CT or we're in a no defuse area.
		if ( !player || player->GetTeamNumber() != TEAM_CT || player->m_bInNoDefuseArea)
			return;

		// make sure human players can see the bomb (or the bomb's nearby line-of-sight points)
		// to ensure we aren't defusing from the room below or something
		if ( !player->IsBot() )
		{
			trace_t result;
			bool bFoundBomb = false;

			Vector vecLineOfSightPoints[] = {
				Vector(  0,  0,  1 ),
				Vector(  5,  5,  5 ),
				Vector( -5,  5,  5 ),
				Vector(  5, -5,  5 ),
				Vector( -5, -5,  5 ),
				Vector(  0,  0,  5 )
			};
			int nNumLOSpts = std::size( vecLineOfSightPoints );

			for ( int i=0; i<nNumLOSpts; i++ )
			{
				Vector vecLineOfSightTarget = VectorTransform( vecLineOfSightPoints[i], EntityToWorldTransform() );
				//debugoverlay->AddBoxOverlay( vecLineOfSightTarget, Vector(-0.5f,-0.5f,-0.5f), Vector(0.5f,0.5f,0.5f), QAngle(0,0,0), 0,0,255,255, 5 );

				UTIL_TraceLine( player->EyePosition(), vecLineOfSightTarget, CONTENTS_SOLID, this, COLLISION_GROUP_NONE, &result );

				if ( result.fraction < 1.0f )
				{
					//debugoverlay->AddLineOverlay( result.startpos, result.endpos, 255,0,0, 255, 0.15f, 10 );
					continue;
				}
				//debugoverlay->AddLineOverlay( result.startpos, result.endpos, 0,255,0, 255, 0.15f, 10 );

				// this trace succeeded, so we're ok to defuse.
				bFoundBomb = true;
				break;
			}

			if ( !bFoundBomb )
				return;
		}

		if ( m_bBeingDefused )
		{
			if ( player != m_pBombDefuser )
			{
				if ( player->m_iNextTimeCheck < gpGlobals->curtime )
				{
					ClientPrint( player, HUD_PRINTCENTER, "#SFUI_Notice_Bomb_Already_Being_Defused" );
					player->m_iNextTimeCheck = gpGlobals->curtime + 1.f;
				}
				return;
			}

			m_fLastDefuseTime = gpGlobals->curtime;
		}
		else
		{
			// freeze the player in place while defusing

			IGameEvent * event = gameeventmanager->CreateEvent("bomb_begindefuse" );
			if( event )
			{
				event->SetInt( "userid", player->GetUserID() );
				if ( player->HasDefuser() )
				{
					event->SetInt( "haskit", 1 );
				}
				else
				{
					event->SetInt( "haskit", 0 );
				}
				event->SetInt( "priority", 5 ); // bomb_begindefuse
				gameeventmanager->FireEvent( event );
			}

			Vector soundPosition = player->GetAbsOrigin() + Vector( 0, 0, 5 );
			CPASAttenuationFilter filter( soundPosition );
			EmitSound( filter, 0, "c4.disarmstart", &GetAbsOrigin() );

/*
			if ( m_pBombDefuser == player && gpGlobals->curtime < ( m_fLastDefuseTime + C4_DEFUSE_GRACE_PERIOD ) )
			{
				// if we're allowing the player to continue defusing, push the completion time ahead by the appropriate amount
				float fTimeGap = m_fLastDefuseTime - gpGlobals->curtime;
				m_flDefuseCountDown += fTimeGap;

				// we don't have a method for setting up the progress bar "in progress", so do it manually
				player->m_iProgressBarDuration = m_flDefuseLength;
				player->m_flProgressBarStartTime = m_flDefuseCountDown - m_flDefuseLength;
			}
			else
*/
			{
				m_flDefuseLength = player->HasDefuser() ? 5 : 10;
				m_flDefuseCountDown = gpGlobals->curtime + m_flDefuseLength;
				player->SetProgressBarTime( m_flDefuseLength );
			}

			m_pBombDefuser = player;
			m_bBeingDefused = true;
			player->m_bIsDefusing = true;
			
			m_fLastDefuseTime = gpGlobals->curtime;

			//start the progress bar

			player->OnStartedDefuse();

			m_OnBombBeginDefuse.FireOutput(this, player);
		}
	}

	void CPlantedC4::ActivateSetTimerLength( float flTimerLength )
	{
		if ( flTimerLength < 0 )
		{
			Error( "ActivateSetTimerLength value is less than 0!" );
			return;
		}

		// Detonate in "time" seconds
		m_flTimerLength = flTimerLength;
		m_flC4Blow = gpGlobals->curtime + m_flTimerLength;

		SetThink( &CPlantedC4::C4Think );
		SetNextThink( gpGlobals->curtime + 0.1f );

		m_bBombTicking = true;
	}

///////////////////////////////////////////////////////////
// Training version of the C4 - doesn't explode
///////////////////////////////////////////////////////////

	LINK_ENTITY_TO_CLASS( planted_c4_training, CPlantedC4Training );
	PRECACHE_REGISTER( SERVERGLOBAL, planted_c4_training );

	IMPLEMENT_REFLECT_DATAMAP( CPlantedC4Training )

	void CPlantedC4Training::InputActivateSetTimerLength( inputdata_t &inputdata )
	{
		ActivateSetTimerLength( inputdata.value.Float() );
	}

	void CPlantedC4Training::Explode_Impl( trace_t *pTrace, int bitsDamageType )
	{
		// Check to see if the round is over after the bomb went off...
		CSGameRules()->m_bTargetBombed = true;
		m_bBombTicking = false;
		m_bHasExploded = true;

		// Pull out of the wall a bit
		if ( pTrace->fraction != 1.0 )
		{
			SetAbsOrigin( pTrace->endpos + (pTrace->plane.normal * 0.6) );
		}

		QAngle	vecAngles;
		DispatchParticleEffect( "c4_train_ground_effect", GetAbsOrigin(), vecAngles );

		// Sound! for everyone
		CBroadcastRecipientFilter filter;
		EmitSound( filter, 0, "tr.C4Explode", &GetAbsOrigin() );

		// Decal!
		//UTIL_DecalTrace( pTrace, "Scorch" );

		// Shake!
		//UTIL_ScreenShake( pTrace->endpos, 25.0, 150.0, 1.0, 3000, SHAKE_START );

		SetOwnerEntity( nullptr ); // can't traceline attack owner if this is set

		m_OnBombExploded.FireOutput(this, this);
	}

// -------------------------------------------------------------------------------- //
// Tables.
// -------------------------------------------------------------------------------- //

IMPLEMENT_NETWORKCLASS_ALIASED( C4, DT_WeaponC4 )

IMPLEMENT_REFLECT_TABLE( CC4, DT_WeaponC4 );

LINK_ENTITY_TO_CLASS_ALIASED( weapon_c4, C4 );
PRECACHE_REGISTER( SERVERGLOBAL, weapon_c4 );

// -------------------------------------------------------------------------------- //
// Globals.
// -------------------------------------------------------------------------------- //

static const float DROPPED_LIGHT_INTERVAL = 1.0f;

// -------------------------------------------------------------------------------- //
// CC4 implementation.
// -------------------------------------------------------------------------------- //

CC4::CC4()
{
	m_bDroppedFromDeath = false;

	SetSpotRules( CCSEntitySpotting::SPOT_RULE_CT | CCSEntitySpotting::SPOT_RULE_ALWAYS_SEEN_BY_T );
	m_vecLastValidPlayerHeldPosition = Vector(0,0,0);

	m_bIsPlantingViaUse = false;
}

CC4::~CC4()
{
}

void CC4::Spawn_Impl()
{
	BaseClass::Spawn_Impl();

	//Don't allow players to shoot the C4 around
	SetCollisionGroup( COLLISION_GROUP_DEBRIS );

	//Don't be damaged / moved by explosions
	m_takedamage = DAMAGE_NO;

	m_bBombPlanted = false;
	
	SetNextThink( gpGlobals->curtime );

}

void CC4::ItemPostFrame_Impl()
{
	CCSPlayer *pPlayer = GetPlayerOwner();
	if ( !pPlayer )
		return;

	// Disable all the firing code.. the C4 grenade is all custom.
	if ( pPlayer->m_nButtons & IN_ATTACK || (pPlayer->m_nButtons & IN_USE && m_bIsPlantingViaUse) )
	{
		if ( gpGlobals->curtime >= m_flNextPrimaryAttack ) 
			PrimaryAttack();
	}
	else
	{
		WeaponIdle();
	}

	if ( !(pPlayer->m_nButtons & IN_USE) )
		m_bIsPlantingViaUse = false;
	
}

void CC4::WeaponReset_Impl( void )
{
	m_bShowC4LED = false;

	BaseClass::WeaponReset_Impl();
}

void CC4::PhysicsTouchTriggers_Impl(const Vector *pPrevAbsOrigin)
{
	// Normally items like ammo or weapons aren't expected to touch other triggers, but C4 is a special case
	edict_t *pEntity = edict();

	if (pEntity && !IsWorld())
	{
		contract_assert( CollisionProp() );

		//Dropped bombs are both solid and have no owner. In this state, unlike other weapons, they can  
		//now touch triggers so long they haven't had their position reset by a bomb reset trigger.
		if ( IsSolid() && (GetPlayerOwner() == nullptr) )
		{
			SetCheckUntouch(true);
			engine->SolidMoved(pEntity, CollisionProp(), pPrevAbsOrigin, sm_bAccurateTriggerBboxChecks);
		}
	}
}

	void CC4::Think_Impl()
	{
		//If the bomb is held by an alive player standing on the ground, then we can use this
		//position as the last known valid position to respawn the bomb if it gets reset.
		CCSPlayer *pPlayer = GetPlayerOwner();
		if ( pPlayer && pPlayer->IsAlive() && FBitSet( pPlayer->GetFlags(), FL_ONGROUND ) )
		{
			m_vecLastValidPlayerHeldPosition = pPlayer->GetAbsOrigin();
		}

		SetNextThink( gpGlobals->curtime + WEAPON_C4_UPDATE_LAST_VALID_PLAYER_HELD_POSITION_INTERVAL );
	}

	void CC4::ResetToLastValidPlayerHeldPosition()
	{
		//When reset, the bomb returns to its last known valid position.
		CCSPlayer *pPlayer = GetPlayerOwner();
		if ( !pPlayer && GetAbsOrigin() != m_vecLastValidPlayerHeldPosition )
		{
			// Teleport the bomb facing up so the flashing light is clearly visible.
			Vector vecResetPos = m_vecLastValidPlayerHeldPosition + Vector(0,0,8);
			QAngle angResetAng = QAngle( 0, RandomInt(0,360), 0 );

			// trace to ground
			trace_t c4TeleportTrace;
			UTIL_TraceHull( vecResetPos, vecResetPos + Vector(0,0,-8), Vector(-3,-3,-1), Vector(3,3,1), MASK_PLAYERSOLID, nullptr, COLLISION_GROUP_PLAYER_MOVEMENT, &c4TeleportTrace );
			if ( !c4TeleportTrace.startsolid && c4TeleportTrace.DidHit() )
			{
				vecResetPos += ( c4TeleportTrace.fraction * Vector(0,0,-8) );
			}

			Teleport( &vecResetPos, &angResetAng, nullptr );

			// Set the physics object asleep so it doesn't tumble off precarious ledges and keep resetting.
			IPhysicsObject *pObj = VPhysicsGetObject();
			if ( pObj )
				pObj->Sleep();

		}
	}

	unsigned int CC4::PhysicsSolidMaskForEntity_Impl( void ) const
	{
		return BaseClass::PhysicsSolidMaskForEntity_Impl() | CONTENTS_PLAYERCLIP;
	}

	void CC4::Precache_Impl()
	{
		PrecacheScriptSound( "c4.disarmfinish" );
		PrecacheScriptSound( "c4.explode" );
		PrecacheScriptSound( "c4.disarmstart" );
		PrecacheScriptSound( "c4.plant" );
		PrecacheScriptSound( "C4.PlantSound" );
		PrecacheScriptSound( "c4.click" );

		// training
		PrecacheParticleSystem( "c4_train_ground_effect" );
		PrecacheScriptSound( "tr.C4Explode" );

		BaseClass::Precache_Impl();
	}

	int CC4::UpdateTransmitState_Impl()
	{
		return SetTransmitState( FL_EDICT_FULLCHECK );
	}

	int CC4::ShouldTransmit_Impl( const CCheckTransmitInfo *pInfo )
	{
		CBasePlayer *pPlayer = ToBasePlayer( CBaseEntity::Instance( pInfo->m_pClientEnt ) );
		if ( pPlayer && pPlayer->GetTeamNumber() == TEAM_CT )
		{
			return FL_EDICT_PVSCHECK;
		}
		else
		{
			// This is needed for the instructor message
			return FL_EDICT_ALWAYS;
		}
	}

	//-----------------------------------------------------------------------------
	// Purpose: Gets info about the control panels
	//-----------------------------------------------------------------------------
	void CC4::GetControlPanelInfo_Impl( int nPanelIndex, const char *&pPanelName )
	{
		pPanelName = "c4_view_panel";
	}

	bool CC4::ShouldRemoveOnRoundRestart_Impl()
	{
		// Doesn't matter if we have an owner or not.. always remove the C4 when the round restarts.
		// The gamerules will give another C4 to some lucky player.
		CCSPlayer *pPlayer = GetPlayerOwner();
		if ( pPlayer && pPlayer->GetActiveWeapon() == this )
			engine->ClientCommand( pPlayer->edict(), "lastinv reset\n" );
		return true;
	}

bool CC4::Deploy_Impl( )
{
	m_bShowC4LED = true;

	return BaseClass::Deploy_Impl();
}

bool CC4::Holster_Impl( CBaseCombatWeapon *pSwitchingTo )
{

	CCSPlayer *pPlayer = GetPlayerOwner();
	if ( pPlayer )
		pPlayer->SetProgressBarTime( 0 );

	if ( m_bStartedArming )
	{
		AbortBombPlant();
	}

	m_bShowC4LED = false;

	return BaseClass::Holster_Impl( pSwitchingTo );
}

void CC4::PrimaryAttack_Impl()
{
	bool	bArmingTimeSatisfied = false;
	CCSPlayer *pPlayer = GetPlayerOwner();
	if ( !pPlayer )
		return;

	int onGround = FBitSet( pPlayer->GetFlags(), FL_ONGROUND );
	CBaseEntity *groundEntity = (onGround) ? pPlayer->GetGroundEntity() : nullptr;
	trace_t trPlant;
	if ( groundEntity )
	{
		// Don't let us stand on players, breakables, or pushaway physics objects to plant
		if ( groundEntity->IsPlayer() ||
			IsPushableEntity( groundEntity ) ||
			IsBreakableEntity( groundEntity ) ||
			IsPushAwayEntity( groundEntity ) )
		{
			onGround = false;
		}

		if ( onGround )
		{
			Vector vecStart = GetAbsOrigin() + Vector(0,0,8);
			Vector vecEnd = GetAbsOrigin() + Vector(0,0,-38);
			UTIL_TraceHull( vecStart, vecEnd, Vector( -3, -3, 0 ), Vector( 3, 3, 16 ), MASK_PLAYERSOLID, pPlayer, COLLISION_GROUP_PLAYER_MOVEMENT, &trPlant );
			if ( trPlant.fraction == 1.0 )
			{
				onGround = false;
			}
		}
	}

	if( m_bStartedArming == false && m_bBombPlanted == false )
	{
		if( pPlayer->m_bInBombZone && onGround )
		{
			m_bStartedArming = true;
			m_fArmedTime = gpGlobals->curtime + WEAPON_C4_ARM_TIME;
			m_bBombPlacedAnimation = false;

			pPlayer->m_bDuckOverride = true;

			pPlayer->SetAttemptedBombPlace();

			// init the beep flags
			int i;
			for( i=0;i<NUM_BEEPS;i++ )
				m_bPlayedArmingBeeps[i] = false;

			// freeze the player in place while planting

			// player "arming bomb" animation
			pPlayer->SetAnimation( PLAYER_ATTACK1 );
	
			pPlayer->SetNextAttack( gpGlobals->curtime );

			IGameEvent * event = gameeventmanager->CreateEvent( "bomb_beginplant" );
			if( event )
			{
				event->SetInt("userid", pPlayer->GetUserID() );
				event->SetInt("site", pPlayer->m_iBombSiteIndex );
				event->SetInt( "priority", 5 ); // bomb_beginplant
				gameeventmanager->FireEvent( event );
			}

			PlayPlantInitSound();

			if ( pPlayer && !pPlayer->IsBot() && pPlayer->m_flC4PlantTalkTimer < gpGlobals->curtime )
			{
				// for console, we don't want to show the chat text because it almost always overlaps 
				// with the bomb planted alert text in the center of the screen
					pPlayer->Radio( "PlantingBomb", "#Cstrike_TitlesTXT_Planting_Bomb", true );
				pPlayer->m_flC4PlantTalkTimer = gpGlobals->curtime + 10.0f;
			}

			SendWeaponAnim( ACT_VM_PRIMARYATTACK );

			if ( pPlayer && !pPlayer->IsDormant() )
			{
				pPlayer->DoAnimationEvent( PLAYERANIMEVENT_FIRE_GUN_PRIMARY );
			}
			//FX_PlantBomb( pPlayer->entindex(), pPlayer->Weapon_ShootPosition(), PLANTBOMB_PLANT );
		}
		else
		{
			if ( !pPlayer->GetUseEntity() )
			{
				if ( !pPlayer->m_bInBombZone )
				{
					ClientPrint( pPlayer, HUD_PRINTCENTER, "#SFUI_Notice_C4_Plant_At_Bomb_Spot");
				}
				else
				{
					ClientPrint( pPlayer, HUD_PRINTCENTER, "#SFUI_Notice_C4_Plant_Must_Be_On_Ground");
				}
			}

			m_flNextPrimaryAttack = gpGlobals->curtime + 1.0;
			return;
		}
	}
	else
	{
		if ( !onGround || !pPlayer->m_bInBombZone )
		{
			if( !pPlayer->m_bInBombZone )
			{
				ClientPrint( pPlayer, HUD_PRINTCENTER, "#SFUI_Notice_C4_Arming_Cancelled" );
			}
			else
			{
				ClientPrint( pPlayer, HUD_PRINTCENTER, "#SFUI_Notice_C4_Plant_Must_Be_On_Ground" );
			}

			AbortBombPlant();

			if(m_bBombPlacedAnimation == true) //this means the placement animation is canceled
			{
				SendWeaponAnim( ACT_VM_DRAW );
			}
			else
			{
				SendWeaponAnim( ACT_VM_IDLE );
			}
			
			return;
		}
		else
		{
		// we no longer play arming beeps to all player, we only play the initialization sound
// #ifndef CLIENT_DLL
// 			PlayArmingBeeps();
// #endif

			if( gpGlobals->curtime >= m_fArmedTime ) //the c4 is ready to be armed
			{
				//check to make sure the player is still in the bomb target area
				bArmingTimeSatisfied = true;
			}
			else if( ( gpGlobals->curtime >= (m_fArmedTime - 0.75) ) && ( !m_bBombPlacedAnimation ) )
			{
				//call the c4 Placement animation 
				m_bBombPlacedAnimation = true;

				SendWeaponAnim( ACT_VM_SECONDARYATTACK );
				
			}
		}
	}

	if ( bArmingTimeSatisfied && m_bStartedArming )
	{
		m_bStartedArming = false;
		m_fArmedTime = 0;
		
		if( pPlayer->m_bInBombZone )
		{
			CPlantedC4 *pC4 = CPlantedC4::ShootSatchelCharge( pPlayer, pPlayer->GetAbsOrigin(), pPlayer->GetAbsAngles() );

			if ( pC4 && trPlant.fraction < 1.0 )
			{
				pC4->SetBombSiteIndex( pPlayer->m_iBombSiteIndex );
				pC4->SetAbsOrigin( trPlant.endpos );

				//bomb aligns to planted surface normal within a threshold
				if ( fabs(trPlant.plane.normal.Dot(Vector(0,0,1))) > 0.65f )
				{
					//get the player forward vector
					Vector vecFlatForward;
					VectorCopy( pPlayer->Forward(), vecFlatForward );
					vecFlatForward.z = 0;

					//derive c4 forward and right
					Vector vecC4Right = CrossProduct( vecFlatForward.Normalized(), trPlant.plane.normal );
					Vector vecC4Forward = CrossProduct( vecC4Right, trPlant.plane.normal );
					
					QAngle C4Angle;
					VectorAngles( -vecC4Forward, trPlant.plane.normal, C4Angle );
					pC4->SetAbsAngles( C4Angle );
				}

				CBombTarget *pBombTarget = (CBombTarget*)UTIL_EntityByIndex( pPlayer->m_iBombSiteIndex );
				
				if ( pBombTarget )
				{
					CBaseEntity *pAttachPoint = gEntList.FindEntityByName( nullptr, pBombTarget->GetBombMountTarget() );

					if ( pAttachPoint )
					{
						pC4->SetAbsOrigin( pAttachPoint->GetAbsOrigin() );
						pC4->SetAbsAngles( pAttachPoint->GetAbsAngles() );
						pC4->SetParent( pAttachPoint );
					}

					variant_t emptyVariant;
					pBombTarget->AcceptInput( "BombPlanted", pC4, pC4, emptyVariant, 0 );
				}

				// [tj] If the bomb is planted by someone that picked it up after the 
				//      original owner was killed, pass that along to the planted bomb
				pC4->SetPlantedAfterPickup( m_bDroppedFromDeath );
			}

			// Determine how elapsed time from start of round until the bomb was planted
			float plantingTime = gpGlobals->curtime - CSGameRules()->GetRoundStartTime();

			// Award achievement to bomb planter if time <= 25 seconds
			if ( (plantingTime > 0.0f) && 
				 (plantingTime <= AchievementConsts::FastBombPlant_Time) &&
				 !CSGameRules()->IsPlayingGunGameTRBomb() )
			{
				pPlayer->AwardAchievement( CSPlantBombWithin25Seconds );
			}

			pPlayer->SetLastWeaponBeforeAutoSwitchToC4( nullptr ); // completed a bomb plant, this clears out our saved value for switching back to a saved weapon
			pPlayer->SetBombPlacedTime( gpGlobals->curtime );
			CCS_GameStats.Event_BombPlanted( pPlayer );
			CSGameRules()->ScoreBombPlant( pPlayer );

			// record in matchstats
			if ( CSGameRules()->ShouldRecordMatchStats() )
			{
				int iCurrentRound = CSGameRules()->GetTotalRoundsPlayed();
				++ pPlayer->m_iMatchStats_Objective.GetForModify( iCurrentRound );

				// Keep track of Match stats in QMM data
				if ( CCSGameRules::CQMMPlayerData_t *pQMM = CSGameRules()->QueuedMatchmakingPlayersDataFind( pPlayer->GetHumanPlayerAccountID() ) )
				{
					pQMM->m_iMatchStats_Objective[ iCurrentRound ] = pPlayer->m_iMatchStats_Objective.Get( iCurrentRound );
				}
			}

			pPlayer->AddAccountAward( PlayerCashAward::BOMB_PLANTED );

			IGameEvent * event = gameeventmanager->CreateEvent( "bomb_planted" );
			if( event )
			{
				event->SetInt("userid", pPlayer->GetUserID() );
				event->SetInt("site", pPlayer->m_iBombSiteIndex );
				event->SetInt("posx", pPlayer->GetAbsOrigin().x );
				event->SetInt("posy", pPlayer->GetAbsOrigin().y );
				event->SetInt( "priority", 5 ); // bomb_planted
				gameeventmanager->FireEvent( event );
			}

			// Fire a beep event also so the bots have a chance to hear the bomb
			event = gameeventmanager->CreateEvent( "bomb_beep" );

			if ( event )
			{
				event->SetInt( "entindex", entindex() );
				gameeventmanager->FireEvent( event );
			}

			pPlayer->SetProgressBarTime( 0 );

			CSGameRules()->m_bBombDropped = false;
			CSGameRules()->m_bBombPlanted = true;

			// Play the plant sound.
			// don't play a bomb plant sound for everyone anymore ?
			Vector plantPosition = pPlayer->GetAbsOrigin() + Vector( 0, 0, 5 );
			CPASAttenuationFilter filter( plantPosition );
			EmitSound( filter, 0, "c4.plantquiet", &GetAbsOrigin() );

			// No more c4!
			pPlayer->Weapon_Drop( this, nullptr, nullptr );
			UTIL_Remove( this );

			pPlayer->m_bDuckOverride = false;
			//don't allow the planting to start over again next frame.
			m_bBombPlanted = true;

			if ( CSGameRules()->IsPlayingCooperativeGametype() )
				CSGameRules()->CheckWinConditions();// %plant bomb%

			return;
		}
		else
		{
			ClientPrint( pPlayer, HUD_PRINTCENTER, "#SFUI_Notice_C4_Activated_At_Bomb_Spot" );

			//pPlayer->SetAnimation( PLAYER_HOLDBOMB );

			IGameEvent * event = gameeventmanager->CreateEvent( "bomb_abortplant" );
			if( event )
			{
				event->SetInt("userid", pPlayer->GetUserID() );
				event->SetInt("site", pPlayer->m_iBombSiteIndex );
				event->SetInt( "priority", 5 ); // bomb_abortplant
				gameeventmanager->FireEvent( event );
			}

			m_flNextPrimaryAttack = gpGlobals->curtime + 1.0;
			return;
		}
	}

	m_flNextPrimaryAttack = gpGlobals->curtime + 0.3;
	SetWeaponIdleTime( gpGlobals->curtime + SharedRandomFloat("C4IdleTime", 10, 15 ) );
}

void CC4::WeaponIdle_Impl()
{
	// if the player releases the attack button cancel the arming sequence
	if ( m_bStartedArming )
	{
		AbortBombPlant();

		CCSPlayer *pPlayer = GetPlayerOwner();

		pPlayer->m_bDuckOverride = false;

		// TODO: make this use SendWeaponAnim and activities when the C4 has the activities hooked up.
		if ( pPlayer )
		{
			SendWeaponAnim( ACT_VM_IDLE );
			pPlayer->SetNextAttack( gpGlobals->curtime );
		}

		if(m_bBombPlacedAnimation == true) //this means the placement animation is canceled
			SendWeaponAnim( ACT_VM_DRAW );
		else
			SendWeaponAnim( ACT_VM_IDLE );
	}
}

void CC4::UpdateShieldState_Impl( void )
{
	//ADRIANTODO
	CCSPlayer *pPlayer = GetPlayerOwner();
	if ( !pPlayer )
		return;
	
	if ( pPlayer->HasShield() )
	{
		pPlayer->SetShieldDrawnState( false );

		CBaseViewModel *pVM = pPlayer->GetViewModel( 1 );

		if ( pVM )
		{
			pVM->AddEffects( EF_NODRAW );
		}
			//pPlayer->SetHitBoxSet( 3 );
	}
	else
		BaseClass::UpdateShieldState_Impl();
}

int m_iBeepFrames[NUM_BEEPS] = { 20, 29, 37, 44, 50, 59, 65 };
int iNumArmingAnimFrames = 83;

void CC4::PlayArmingBeeps( void )
{
	float flStartTime = m_fArmedTime - WEAPON_C4_ARM_TIME;

	float flProgress = ( gpGlobals->curtime - flStartTime ) / ( WEAPON_C4_ARM_TIME - 0.75 );

	int currentFrame = (int)( (float)iNumArmingAnimFrames * flProgress );

	int i;
	for( i=0;i<NUM_BEEPS;i++ )
	{
		if( currentFrame <= m_iBeepFrames[i] )
		{
			break;
		}
		else if( !m_bPlayedArmingBeeps[i] )
		{
			m_bPlayedArmingBeeps[i] = true;

			CCSPlayer *owner = GetPlayerOwner();
			if ( !owner && !owner->IsAlive() )
				break;

			Vector soundPosition = owner->GetAbsOrigin() + Vector( 0, 0, 5 );
			CPASAttenuationFilter filter( soundPosition );

			filter.RemoveRecipient( owner );

			// remove anyone that is first person spec'ing the planter
			int i;
			CBasePlayer *pPlayer;
			for( i=1;i<=gpGlobals->maxClients;i++ )
			{
				pPlayer = UTIL_PlayerByIndex( i );

				if ( !pPlayer )
					continue;

				if( pPlayer->GetObserverMode() == OBS_MODE_IN_EYE && pPlayer->GetObserverTarget() == GetOwner() )
				{
					filter.RemoveRecipient( pPlayer );
				}
			}

			EmitSound(filter, 0, "c4.click", &GetAbsOrigin() );
			
			break;
		}
	}
}

void CC4::PlayPlantInitSound( void )
{
	CCSPlayer *owner = GetPlayerOwner();
	if ( !owner && !owner->IsAlive() )
		return;

	Vector soundPosition = owner->GetAbsOrigin() + Vector( 0, 0, 5 );
	CPASAttenuationFilter filter( soundPosition );

	filter.RemoveRecipient( owner );

	// remove anyone that is first person spec'ing the planter
	int i;
	CBasePlayer *pPlayer;
	for( i=1;i<=gpGlobals->maxClients;i++ )
	{
		pPlayer = UTIL_PlayerByIndex( i );

		if ( !pPlayer )
			continue;

		if( pPlayer->GetObserverMode() == OBS_MODE_IN_EYE && pPlayer->GetObserverTarget() == GetOwner() )
		{
			filter.RemoveRecipient( pPlayer );
		}
	}

	EmitSound(filter, 0, "c4.initiate", &GetAbsOrigin() );
}

float CC4::GetMaxSpeed_Impl() const
{
	if ( m_bStartedArming )
		return CS_PLAYER_SPEED_STOPPED;
	else
		return BaseClass::GetMaxSpeed_Impl();
}

void CC4::OnPickedUp_Impl( CBaseCombatCharacter *pNewOwner )
{
	BaseClass::OnPickedUp_Impl( pNewOwner );

	CCSPlayer *pPlayer = entity_cast<CCSPlayer>( pNewOwner );

	IGameEvent * event = gameeventmanager->CreateEvent( "bomb_pickup" );
	if ( event )
	{
		event->SetInt( "userid", pPlayer->GetUserID() );
		event->SetInt( "priority", 5 ); // bomb_pickup
		gameeventmanager->FireEvent( event );
	}

	CSGameRules()->m_bBombDropped = false;

	if ( !CSGameRules()->IsPlayingTraining() )
		ClientPrint( pPlayer, HUD_PRINTCENTER, "#SFUI_Notice_Got_Bomb" );

	pPlayer->SetBombPickupTime( gpGlobals->curtime );
}

// HACK - Ask Mike Booth...

void CC4::Drop_Impl( const Vector &vecVelocity )
{
	if ( !CSGameRules()->m_bBombPlanted ) // its not dropped if its planted
	{
		// tell the bots about the dropped bomb
		TheCSBots()->SetLooseBomb( this );

		CSGameRules()->m_bBombDropped = true;

		CBasePlayer *pPlayer = entity_cast<CBasePlayer>(GetOwnerEntity());
		contract_assert( pPlayer );
		if ( pPlayer )
		{
			CCSPlayer *pCCSPlayer = entity_cast<CCSPlayer>( pPlayer );

			pCCSPlayer->SetBombDroppedTime( gpGlobals->curtime );
			IGameEvent * event = gameeventmanager->CreateEvent( "bomb_dropped" );
			if ( event )
			{
				event->SetInt( "userid", pPlayer->GetUserID() );
				event->SetInt( "entindex", entindex() );
				event->SetInt( "priority", 5 ); // bomb_dropped
				gameeventmanager->FireEvent( event );

				//event->SetInt( "entindex", iTest );
			}
		}
	}

	if ( m_bStartedArming )
		AbortBombPlant();  // stop arming sequence

	BaseClass::Drop_Impl( vecVelocity );
}

void CC4::AbortBombPlant()
{
	m_bStartedArming = false; 

	CCSPlayer *pPlayer = GetPlayerOwner();
	if ( !pPlayer )
		return;

	m_flNextPrimaryAttack = gpGlobals->curtime + 1.0;

	pPlayer->SetProgressBarTime( 0 );

	IGameEvent * event = gameeventmanager->CreateEvent( "bomb_abortplant" );
	if( event )
	{
		event->SetInt("userid", pPlayer->GetUserID() );
		event->SetInt("site", pPlayer->m_iBombSiteIndex );
		event->SetInt( "priority", 5 ); // bomb_abortplant
		gameeventmanager->FireEvent( event );
	}

	if( pPlayer->GetLastWeaponBeforeAutoSwitchToC4() != nullptr )
	{
		CBaseViewModel *vm = pPlayer->GetViewModel();
		if ( vm )
		{
			vm->AddEffects( EF_NODRAW );
		}

		pPlayer->Weapon_Switch( pPlayer->GetLastWeaponBeforeAutoSwitchToC4() );
		pPlayer->SetLastWeaponBeforeAutoSwitchToC4( nullptr );
	}

	if ( pPlayer && !pPlayer->IsDormant() )
	{
		pPlayer->DoAnimationEvent( PLAYERANIMEVENT_CLEAR_FIRING );
	}
	//FX_PlantBomb( pPlayer->entindex(), pPlayer->Weapon_ShootPosition(), PLANTBOMB_ABORT );
}

class CBaseCombatCharacter;
class CBaseCombatWeapon;
class CBaseEntity;
class CBasePlayer;
class CBaseViewModel;
class CCSPlayer;
class CCSWeaponInfo;
class CEconItemDefinition;
class CEconItemView;
class CEffectData;
class CIronSightController;
class CWeaponCSBase;
struct animevent_t;


// ----------------------------------------------------------------------------- //
// Global functions.
// ----------------------------------------------------------------------------- //

struct WeaponAliasTranslationInfoStruct
{
	const char* alias;
	const char* translatedAlias;
};

static const WeaponAliasTranslationInfoStruct s_WeaponAliasTranslationInfo[] =
{
	{ "cv47", "ak47" },
	{ "defender", "galil" },
	{ "krieg552", "sg552" },
	{ "magnum", "awp" },
	{ "d3au1", "g3sg1" },
	{ "clarion", "famas" },
	{ "bullpup", "aug" },
	{ "krieg550", "sg550" },
	{ "9x19mm", "glock" },
	{ "km45", "usp" },
	{ "228compact", "p228" },
	{ "nighthawk", "deagle" },
	{ "elites", "elite" },
	{ "fn57", "fiveseven" },
	{ "12gauge", "m3" },
	{ "autoshotgun", "xm1014" },
	{ "mp", "tmp" },
	{ "smg", "mp5navy" },
	{ "mp5", "mp5navy" },
	{ "c90", "p90" },
	{ "vest", "kevlar" },
	{ "vesthelm", "assaultsuit" },
	{ "nvgs", "nightvision" },

	{ "", "" } // this needs to be last
};

struct WeaponAliasInfo
{
	CSWeaponID id;
	const char* alias;
};

bool IsAmmoType( int iAmmoType, const char *pAmmoName )
{
	return GetAmmoDef()->Index( pAmmoName ) == iAmmoType;
}

//--------------------------------------------------------------------------------------------------------
//
// Given an alias, return the translated alias.
//
const char * GetTranslatedWeaponAlias( const char *szAlias )
{
	for ( int i = 0; i < std::size( s_WeaponAliasTranslationInfo ); ++i )
	{
		if ( V_stricmp( s_WeaponAliasTranslationInfo[i].alias, szAlias ) == 0 )
		{
			return s_WeaponAliasTranslationInfo[i].translatedAlias;
		}
	}

	return szAlias;
}

//--------------------------------------------------------------------------------------------------------
//
// Given a translated alias, return the alias.
//
const char * GetWeaponAliasFromTranslated( const char *translatedAlias )
{
	int i = 0;
	const WeaponAliasTranslationInfoStruct *info = &( s_WeaponAliasTranslationInfo[i] );

	while ( info->alias[0] != 0 )
	{
		if ( V_stricmp( translatedAlias, info->translatedAlias ) == 0 )
		{
			return info->alias;
		}
		info = &( s_WeaponAliasTranslationInfo[++i] );
	}

	return translatedAlias;
}

//--------------------------------------------------------------------------------------------------------
//
// Return true if given weapon ID is a primary weapon
//
bool IsPrimaryWeapon( CSWeaponID id )
{
	const CCSWeaponInfo* pWeaponInfo = GetWeaponInfo( id );
	if ( pWeaponInfo )
	{
		return pWeaponInfo->iSlot == WEAPON_SLOT_RIFLE;
	}

	return false;
}

//--------------------------------------------------------------------------------------------------------
//
// Return true if given weapon ID is a secondary weapon
//
bool IsSecondaryWeapon( CSWeaponID id )
{
	const CCSWeaponInfo* pWeaponInfo = GetWeaponInfo( id );
	if ( pWeaponInfo )
		return pWeaponInfo->iSlot == WEAPON_SLOT_PISTOL;

	return false;
}

//--------------------------------------------------------------------------------------------------------
//
// Return true if given weapon ID is a grenade weapon
//
bool IsGrenadeWeapon( CSWeaponID id )
{
	const CCSWeaponInfo* pWeaponInfo = GetWeaponInfo( id );
	if ( pWeaponInfo )
	{
		return pWeaponInfo->iSlot == WEAPON_SLOT_GRENADES;
	}

	return false;
}

//--------------------------------------------------------------------------------------------------------
//
// Return true if given weapon ID is armor
//
bool IsArmor( CSWeaponID id )
{
	return id == ITEM_ASSAULTSUIT || id == ITEM_KEVLAR;
}

// ----------------------------------------------------------------------------- //
// CWeaponCSBase tables.
// ----------------------------------------------------------------------------- //

