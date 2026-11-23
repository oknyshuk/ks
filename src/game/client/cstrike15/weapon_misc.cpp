// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2009 Valve Corporation

module;
#include "client_class.h"
#include "edict.h"
#include "../predictable_entity.h"
#include "../reflect_predmap.h"
#include "../reflect_recvtable.h"
#include "networkvar.h"
#include "reflect_annotations.h"
#include "tier2/resourceprecacher.h"
#include "vphysics_interface.h"
#include "engine/ivmodelinfo.h"
#include "inputsystem/iinputsystem.h"
#include "irecipientfilter.h"
#include "platforminputdevice.h"
#include "../cdll_client_int.h"
#include "../cdll_util.h"
#include "../shareddefs.h"
#include "declare_class.h"
#include "materialsystem/imaterialvar.h"
#include "shaderapi/ishaderapi.h"
#include "view_shared.h"
#include "../baseentity_shared.h"
module ks.client;
import :cstrike15.weapon_misc;


import :entity_kinds;
import ks.core.platform;
import ks.game.in_buttons;
import ks.game.rumble_shared;
import ks.math.mathlib;
import ks.platform;
import ks.tier1.reflect_wirevar;
import ks.game.ai_activity;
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
import :precache;
import :achievements_and_stats_interface;
import :cstrike15.cs_player_shared;
import ks.game.gamemovement;
import ks.game.mapentities_shared;
import ks.game.shareddefs;
import ks.game.iplayeranimstate;
import ks.tier1.convar;
import ks.core.basetypes;
import ks.math.compressed_vector;
import ks.math.vector;
import ks.tier1.strtools;
import :econ.econ_item_schema_minimal;
import std;
import std.compat;
import ks.core.dbg;
import ks.core.types;
import ks.math.vector2d;
import ks.tier1.bit_ops;
import ks.tier1.exprevaluator;
import ks.tier1.fmtstr;
import ks.tier1.iconvar;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import ks.tier1.registry;
import ks.tier1.vector_ops;
import ks.core.random;
import ks.math.vmatrix;

class CBaseHudWeaponSelection;
class CBaseCombatCharacter;
class CBaseCombatWeapon;
class CBasePlayer;
class CBaseViewModel;
class CCSPlayer;

using namespace ::ks::reflect;
using namespace ::ks::reflect;


IMPLEMENT_NETWORKCLASS_ALIASED( DEagle, DT_WeaponDEagle )

IMPLEMENT_REFLECT_TABLE( CDEagle, DT_WeaponDEagle );

IMPLEMENT_REFLECT_PREDMAP( CDEagle );

LINK_ENTITY_TO_CLASS_ALIASED( weapon_deagle, DEagle );
// PRECACHE_REGISTER( CLIENTGLOBAL, weapon_deagle );

CDEagle::CDEagle()
{
}

bool CDEagle::SendWeaponAnim_Impl( int iActivity )
{
	if ( iActivity == ACT_VM_PRIMARYATTACK && m_iClip1 == 1 )
		iActivity = ACT_VM_DRYFIRE;
	return BaseClass::SendWeaponAnim_Impl( iActivity );
}

using namespace ::ks::reflect;

IMPLEMENT_NETWORKCLASS_ALIASED( DecoyGrenade, DT_DecoyGrenade )

IMPLEMENT_REFLECT_TABLE( CDecoyGrenade, DT_DecoyGrenade );

IMPLEMENT_REFLECT_PREDMAP( CDecoyGrenade );

LINK_ENTITY_TO_CLASS_ALIASED( weapon_decoy, DecoyGrenade );
PRECACHE_REGISTER( CLIENTGLOBAL, weapon_decoy );

class CBaseViewModel;
class CBaseWeaponWorldModel;

using namespace ::ks::reflect;


IMPLEMENT_NETWORKCLASS_ALIASED( WeaponElite, DT_WeaponElite )

IMPLEMENT_REFLECT_TABLE( CWeaponElite, DT_WeaponElite );

IMPLEMENT_REFLECT_PREDMAP( CWeaponElite );

LINK_ENTITY_TO_CLASS_ALIASED( weapon_elite, WeaponElite );
// PRECACHE_REGISTER( CLIENTGLOBAL, weapon_elite );

CWeaponElite::CWeaponElite()
{
	m_inPrecache = false;
}

void CWeaponElite::Spawn_Impl( )
{
	BaseClass::Spawn_Impl();
}

void CWeaponElite::Precache_Impl()
{
	m_inPrecache = true;

	PrecacheModel( "models/weapons/w_pist_elite.mdl" );
	PrecacheModel( "models/weapons/w_eq_eholster_elite.mdl" );
	PrecacheModel( "models/weapons/w_eq_eholster.mdl" );
	PrecacheModel( "models/weapons/w_pist_elite_single.mdl" );

	BaseClass::Precache_Impl();

	PrecacheEffect( "CS_MuzzleFlash" );
	m_inPrecache = false;
}

bool CWeaponElite::Deploy_Impl( void )
{
	m_iState = WEAPON_IS_CARRIED_BY_PLAYER;
	return BaseClass::Deploy_Impl();
}

bool CWeaponElite::FiringLeft() const
{
	// fire left-hand gun with even number of bullets left
	return (m_iClip1 & 1) == 0;
}

void CWeaponElite::PrimaryAttack_Impl()
{
	CSBaseGunFire( GetCycleTime(), FiringLeft() ? Primary_Mode : Secondary_Mode);
}

bool CWeaponElite::SendWeaponAnim_Impl( int iActivity )
{
	if ( iActivity == ACT_VM_PRIMARYATTACK )
	{
		if ( FiringLeft() )
		{
			if ( m_iClip1 > 2 )
				iActivity = ACT_VM_PRIMARYATTACK;
			else
				iActivity = ACT_VM_DRYFIRE_LEFT;
		}
		else
		{
			if ( m_iClip1 > 2 )
				iActivity = ACT_VM_SECONDARYATTACK;
			else
				iActivity = ACT_VM_DRYFIRE;
		}
	}
	return BaseClass::SendWeaponAnim_Impl( iActivity );
}

void CWeaponElite::WeaponIdle_Impl()
{
	if (m_flTimeWeaponIdle > gpGlobals->curtime)
		return;

	// only idle if the slid isn't back
	if ( m_iClip1 < 2 )
		return;

//	NB. If we show one or more empty guns when idling, we'll get visual pops when holstering or drawing weapons
// 	if ( m_iClip1 == 1 )
// 		SendWeaponAnim( ACT_VM_IDLE_EMPTY_LEFT );

	SendWeaponAnim( ACT_VM_IDLE );
	SetWeaponIdleTime( gpGlobals->curtime + GetCSWpnData().GetIdleInterval() );
}

	int CWeaponElite::GetMuzzleAttachmentIndex_1stPerson_Impl( CBaseViewModel *pViewModel )
	{
		if ( FiringLeft() )
			return pViewModel->LookupAttachment( "1" );
		else
			return pViewModel->LookupAttachment( "2" );
	}

	int CWeaponElite::GetMuzzleAttachmentIndex_3rdPerson_Impl( void )
	{
		CBaseWeaponWorldModel *pWeaponWorldModel = GetWeaponWorldModel();
		if ( !pWeaponWorldModel )
			return -1;

		if ( FiringLeft() )
			return pWeaponWorldModel->LookupAttachment( "muzzle_flash2" );
		else
			return pWeaponWorldModel->LookupAttachment( "muzzle_flash" );	
	}

	int CWeaponElite::GetEjectBrassAttachmentIndex_3rdPerson_Impl( void )
	{
		CBaseWeaponWorldModel *pWeaponWorldModel = GetWeaponWorldModel();
		if ( !pWeaponWorldModel )
			return -1;

		if ( FiringLeft() )
			return pWeaponWorldModel->LookupAttachment( "shell_eject2" );
		else
			return pWeaponWorldModel->LookupAttachment( "shell_eject" );	
	}

using namespace ::ks::reflect;


IMPLEMENT_NETWORKCLASS_ALIASED( Flashbang, DT_Flashbang )

IMPLEMENT_REFLECT_TABLE( CFlashbang, DT_Flashbang );

IMPLEMENT_REFLECT_PREDMAP( CFlashbang );

LINK_ENTITY_TO_CLASS_ALIASED( weapon_flashbang, Flashbang );
PRECACHE_REGISTER( CLIENTGLOBAL, weapon_flashbang );

using namespace ::ks::reflect;


IMPLEMENT_NETWORKCLASS_ALIASED( HEGrenade, DT_HEGrenade )

IMPLEMENT_REFLECT_TABLE( CHEGrenade, DT_HEGrenade );

IMPLEMENT_REFLECT_PREDMAP( CHEGrenade );

LINK_ENTITY_TO_CLASS_ALIASED( weapon_hegrenade, HEGrenade );
PRECACHE_REGISTER( CLIENTGLOBAL, weapon_hegrenade );

class CIronSightController;
class CBaseCombatCharacter;
class CCSPlayer;
class CEconItemView;
class CWeaponCSBase;

using namespace ::ks::reflect;

// Purpose: Class to control 'aim-down-sights' aka "IronSight" weapon functionality

static constexpr auto IRONSIGHT_VIEWMODEL_BOB_MULT_X = 0.05;
static constexpr auto IRONSIGHT_VIEWMODEL_BOB_PERIOD_X = 6;
static constexpr auto IRONSIGHT_VIEWMODEL_BOB_MULT_Y = 0.1;
static constexpr auto IRONSIGHT_VIEWMODEL_BOB_PERIOD_Y = 10;

#ifdef DEBUG
	ConVar ironsight_override(				side_registry(), "ironsight_override",			"0",		FCVAR_DEVELOPMENTONLY | FCVAR_CHEAT );
	ConVar ironsight_position(				side_registry(), "ironsight_position",			"0 0 0",	FCVAR_DEVELOPMENTONLY | FCVAR_CHEAT );
	ConVar ironsight_angle(					side_registry(), "ironsight_angle",				"0 0 0",	FCVAR_DEVELOPMENTONLY | FCVAR_CHEAT );
	ConVar ironsight_fov(					side_registry(), "ironsight_fov",				"60",		FCVAR_DEVELOPMENTONLY | FCVAR_CHEAT );
	ConVar ironsight_pivot_forward(			side_registry(), "ironsight_pivot_forward",		"0",		FCVAR_DEVELOPMENTONLY | FCVAR_CHEAT );
	ConVar ironsight_looseness(				side_registry(), "ironsight_looseness",			"0.1",		FCVAR_DEVELOPMENTONLY | FCVAR_CHEAT );
	ConVar ironsight_speed_bringup(			side_registry(), "ironsight_speed_bringup",		"4.0",		FCVAR_DEVELOPMENTONLY | FCVAR_CHEAT );
	ConVar ironsight_speed_putdown(			side_registry(), "ironsight_speed_putdown",		"2.0",		FCVAR_DEVELOPMENTONLY | FCVAR_CHEAT );
	
	ConVar ironsight_catchupspeed(			side_registry(), "ironsight_catchupspeed",		"60.0",		FCVAR_DEVELOPMENTONLY | FCVAR_CHEAT );
	ConVar ironsight_running_looseness(		side_registry(), "ironsight_running_looseness",	"0.3",		FCVAR_DEVELOPMENTONLY | FCVAR_CHEAT );

	ConVar ironsight_spew_amount(			side_registry(), "ironsight_spew_amount",		"0",		FCVAR_DEVELOPMENTONLY | FCVAR_CHEAT );
#else
	constexpr auto ironsight_catchupspeed = 60.0f;
#endif

CIronSightController::CIronSightController( void )
{
	m_bIronSightAvailable			= false;
	m_angPivotAngle.Init();
	m_vecEyePos.Init();
	m_flIronSightAmount				= 0.0f;
	m_flIronSightPullUpSpeed		= 8.0f;
	m_flIronSightPutDownSpeed		= 4.0f;
	m_flIronSightFOV				= 80.0f;
	m_flIronSightPivotForward		= 10.0f;
	m_flIronSightLooseness			= 0.5f;
	m_pAttachedWeapon				= nullptr;	

	m_angViewLast.Init();
	for ( int i=0; i<IRONSIGHT_ANGLE_AVERAGE_SIZE; i++ )
	{
		m_angDeltaAverage[i].Init();
	}
	m_vecDotCoords.Init();
	m_flDotBlur						= 0.0f;
	m_flSpeedRatio					= 0.0f;
}

void CIronSightController::SetState( CSIronSightMode newState )
{
	if ( newState == IronSight_viewmodel_is_deploying || newState == IronSight_weapon_is_dropped )
	{
		m_flIronSightAmount = 0.0f;
	}
	if ( m_pAttachedWeapon )
	{
		m_pAttachedWeapon->m_iIronSightMode = newState;
	}
}

bool CIronSightController::IsApproachingSighted(void)
{
	return (m_pAttachedWeapon && m_pAttachedWeapon->m_iIronSightMode == IronSight_should_approach_sighted);
}

bool CIronSightController::IsApproachingUnSighted(void)
{
	return (m_pAttachedWeapon && m_pAttachedWeapon->m_iIronSightMode == IronSight_should_approach_unsighted);
}

bool CIronSightController::IsDeploying(void)
{
	return (m_pAttachedWeapon && m_pAttachedWeapon->m_iIronSightMode == IronSight_viewmodel_is_deploying);
}

bool CIronSightController::IsDropped(void)
{
	return (m_pAttachedWeapon && m_pAttachedWeapon->m_iIronSightMode == IronSight_weapon_is_dropped);
}

void CIronSightController::UpdateIronSightAmount( void )
{

	if (!m_pAttachedWeapon || IsDeploying() || IsDropped())
	{
		//ignore and discard any lingering ironsight amount.
		m_flIronSightAmount = 0.0f;
		m_flIronSightAmountGained = 0.0f;
		return;
	}

	//first determine if we are going into or out of ironsights, and set m_flIronSightAmount accordingly
	float flIronSightAmountTarget = IsApproachingSighted() ? 1.0f : 0.0f;
	float flIronSightUpdOrDownSpeed = IsApproachingSighted() ? m_flIronSightPullUpSpeed : m_flIronSightPutDownSpeed;

#ifdef DEBUG
	if (ironsight_override.GetBool())
		flIronSightUpdOrDownSpeed = IsApproachingSighted() ? ironsight_speed_bringup.GetFloat() : ironsight_speed_putdown.GetFloat();
#endif

	m_flIronSightAmount = Approach(flIronSightAmountTarget, m_flIronSightAmount, gpGlobals->frametime * flIronSightUpdOrDownSpeed);

	m_flIronSightAmountGained = Gain( m_flIronSightAmount, 0.8f );
	m_flIronSightAmountBiased = Bias( m_flIronSightAmount, 0.2f );

#ifdef DEBUG
	if ( ironsight_spew_amount.GetBool() )
		DevMsg( "Ironsight amount: %f, Gained: %f, Biased: %f\n", m_flIronSightAmount, m_flIronSightAmountGained, m_flIronSightAmountBiased );
#endif

}

void CIronSightController::IncreaseDotBlur(float flAmount)
{
	if ( IsInIronSight() && prediction->IsFirstTimePredicted() )
		m_flDotBlur = clamp(m_flDotBlur + flAmount, 0, 1);
}

float CIronSightController::GetDotBlur(void)
{
	return Bias(1.0f - Max(m_flDotBlur, m_flSpeedRatio * 0.5f), 0.2f);
}

float CIronSightController::GetDotWidth(void)
{
	return (32 + (256 * Max(m_flDotBlur, m_flSpeedRatio * 0.3f)));

}
Vector2D CIronSightController::GetDotCoords(void)
{
	return m_vecDotCoords;
}

bool CIronSightController::ShouldHideCrossHair( void )
{
	return ( (IsApproachingSighted() || IsApproachingUnSighted()) && GetIronSightAmount() > IRONSIGHT_HIDE_CROSSHAIR_THRESHOLD );
}

const char *CIronSightController::GetDotMaterial( void )
{
	//TODO: convert to schema attribute
	if ( m_pAttachedWeapon && m_pAttachedWeapon->GetCSWeaponID() == WEAPON_SG556 )
		return "models/weapons/shared/scope/scope_dot_red";

	return "models/weapons/shared/scope/scope_dot_green";
}

QAngle CIronSightController::QAngleDiff( QAngle &angTarget, QAngle &angSrc )
{
	return QAngle(	AngleDiff( angTarget.x, angSrc.x ),
					AngleDiff( angTarget.y, angSrc.y ),
					AngleDiff( angTarget.z, angSrc.z ) );
}

QAngle CIronSightController::GetAngleAverage( void )
{
	QAngle temp;
	temp.Init();

	if (GetIronSightAmount() < 1.0f)
		return temp;

	for ( int i=0; i<IRONSIGHT_ANGLE_AVERAGE_SIZE; i++ )
	{
		temp += m_angDeltaAverage[i];
	}

	return ( temp * IRONSIGHT_ANGLE_AVERAGE_DIVIDE );
}

void CIronSightController::AddToAngleAverage( QAngle newAngle )
{

	if (GetIronSightAmount() < 1.0f)
		return;

	newAngle.x = clamp( newAngle.x, -2, 2 );
	newAngle.y = clamp( newAngle.y, -2, 2 );
	newAngle.z = clamp( newAngle.z, -2, 2 );

	for ( int i=IRONSIGHT_ANGLE_AVERAGE_SIZE-1; i>0; i-- )
	{
		m_angDeltaAverage[i] = m_angDeltaAverage[i-1];
	}

	m_angDeltaAverage[0] = newAngle;
}

extern ConVar cl_righthand;
void CIronSightController::ApplyIronSightPositioning( Vector &vecPosition, QAngle &angAngle, const Vector &vecBobbedEyePosition, const QAngle &angBobbedEyeAngle )
{
	UpdateIronSightAmount();

	if ( m_flIronSightAmount == 0 )
		return;

	//check if the player is moving and save off a usable movement speed ratio for later
	if ( m_pAttachedWeapon->GetOwner() )
	{
		CBaseCombatCharacter *pPlayer = m_pAttachedWeapon->GetOwner();
		m_flSpeedRatio = Approach( pPlayer->GetAbsVelocity().Length() / m_pAttachedWeapon->GetMaxSpeed(), m_flSpeedRatio, gpGlobals->frametime * 10.0f );
	}

	//if we're more than 10% ironsighted, apply looseness.
	if ( m_flIronSightAmount > 0.1f )
	{
		//get the difference between current angles and last angles
		QAngle angDelta = QAngleDiff( m_angViewLast, angAngle );
	
		//dampen the delta to simulate 'looseness', but the faster we move, the more looseness approaches ironsight_running_looseness.GetFloat(), which is as waggly as possible
#ifdef DEBUG
		if ( ironsight_override.GetBool() )
		{
			AddToAngleAverage( angDelta * Lerp(m_flSpeedRatio, ironsight_looseness.GetFloat(), ironsight_running_looseness.GetFloat()) );
		}
		else
#endif
		{
			AddToAngleAverage( angDelta * Lerp(m_flSpeedRatio, m_flIronSightLooseness, 0.3f ) );
		}

		//m_angViewLast tries to catch up to angAngle
#ifdef DEBUG
		m_angViewLast -= angDelta * clamp( gpGlobals->frametime * ironsight_catchupspeed.GetFloat(), 0, 1 );
#else
		m_angViewLast -= angDelta * clamp( gpGlobals->frametime * ironsight_catchupspeed, 0, 1 );
#endif

	}
	else
	{
		m_angViewLast = angAngle;
	}
		
	//now the fun part - move the viewmodel to look down the sights

	//create a working matrix at the current eye position and angles
	VMatrix matIronSightMatrix = SetupMatrixOrgAngles( vecPosition, angAngle );

	//offset the matrix by the ironsight eye position
#ifdef DEBUG
	if ( ironsight_override.GetBool() )
	{
		Vector vecTemp; //when overridden use convar values instead of schema driven ones so we can iterate on the values quickly while authoring
		if ( sscanf( ironsight_position.GetString(), "%f %f %f", &vecTemp.x, &vecTemp.y, &vecTemp.z ) == 3 )
			MatrixTranslate( matIronSightMatrix, (-vecTemp) * GetIronSightAmountGained() );
	}
	else
#endif
	{
		//use schema defined offset
		MatrixTranslate( matIronSightMatrix, (-m_vecEyePos) * GetIronSightAmountGained() );
	}
	
	//additionally offset by the ironsight origin of rotation, the weapon will pivot around this offset from the eye
#ifdef DEBUG
	if ( ironsight_override.GetBool() )
	{
		MatrixTranslate( matIronSightMatrix, Vector( ironsight_pivot_forward.GetFloat(), 0, 0 ) );
	}
	else
#endif
	{
		MatrixTranslate( matIronSightMatrix, Vector( m_flIronSightPivotForward, 0, 0 ) );
	}

	QAngle angDeltaAverage = GetAngleAverage();

	if ( !cl_righthand.GetBool() )
		angDeltaAverage = -angDeltaAverage;

	//apply ironsight eye rotation
#ifdef DEBUG
	if ( ironsight_override.GetBool() )
	{
		QAngle angTemp;  //when overridden use convar values instead of schema driven ones so we can iterate on the values quickly while authoring
		if ( sscanf( ironsight_angle.GetString(), "%f %f %f", &angTemp.x, &angTemp.y, &angTemp.z ) == 3 )
		{
			MatrixRotate( matIronSightMatrix, Vector( 1, 0, 0 ), (angDeltaAverage.z + angTemp.z) * GetIronSightAmountGained() );
			MatrixRotate( matIronSightMatrix, Vector( 0, 1, 0 ), (angDeltaAverage.x + angTemp.x) * GetIronSightAmountGained() );
			MatrixRotate( matIronSightMatrix, Vector( 0, 0, 1 ), (angDeltaAverage.y + angTemp.y) * GetIronSightAmountGained() );
		}
	}
	else
#endif
	{
		
		//use schema defined angles
		MatrixRotate( matIronSightMatrix, Vector( 1, 0, 0 ), (angDeltaAverage.z + m_angPivotAngle.z) * GetIronSightAmountGained() );
		MatrixRotate( matIronSightMatrix, Vector( 0, 1, 0 ), (angDeltaAverage.x + m_angPivotAngle.x) * GetIronSightAmountGained() );
		MatrixRotate( matIronSightMatrix, Vector( 0, 0, 1 ), (angDeltaAverage.y + m_angPivotAngle.y) * GetIronSightAmountGained() );

	}
	
	if ( !cl_righthand.GetBool() )
		angDeltaAverage = -angDeltaAverage;

	//move the weapon back to the ironsight eye position
#ifdef DEBUG
	if ( ironsight_override.GetBool() )
	{
		MatrixTranslate( matIronSightMatrix, Vector( -ironsight_pivot_forward.GetFloat(), 0, 0 ) );
	}
	else
#endif
	{
		MatrixTranslate( matIronSightMatrix, Vector( -m_flIronSightPivotForward, 0, 0 ) );
	}	

	//if the player is moving, pull down and re-bob the weapon
	if ( m_pAttachedWeapon->GetOwner() )
	{
		//magic bob value, replace me
		Vector vecIronSightBob = Vector(
			1,
			IRONSIGHT_VIEWMODEL_BOB_MULT_X * std::sin( gpGlobals->curtime * IRONSIGHT_VIEWMODEL_BOB_PERIOD_X ),			
			IRONSIGHT_VIEWMODEL_BOB_MULT_Y * sin( gpGlobals->curtime * IRONSIGHT_VIEWMODEL_BOB_PERIOD_Y ) - IRONSIGHT_VIEWMODEL_BOB_MULT_Y
			);
	
		m_vecDotCoords.x = -vecIronSightBob.y;
		m_vecDotCoords.y = -vecIronSightBob.z;
		m_vecDotCoords *= 0.1f;
		m_vecDotCoords.x -= angDeltaAverage.y * 0.03f;
		m_vecDotCoords.y += angDeltaAverage.x * 0.03f;
		m_vecDotCoords *= m_flSpeedRatio;

		if ( !cl_righthand.GetBool() )
			vecIronSightBob.y = -vecIronSightBob.y;

		MatrixTranslate( matIronSightMatrix, vecIronSightBob * m_flSpeedRatio );
	}

	//extract the final position and angles and apply them as differences from the passed in values
	vecPosition -= ( vecPosition - matIronSightMatrix.GetTranslation() );

	QAngle angIronSightAngles;
	MatrixAngles( matIronSightMatrix.As3x4(), angIronSightAngles );
	angAngle -= QAngleDiff( angAngle, angIronSightAngles );

	//dampen dot blur
	m_flDotBlur = Approach(0.0f, m_flDotBlur, gpGlobals->frametime * 2.0f);

}

static void SetRenderTargetAndViewPort(ITexture *rt)
{
	CMatRenderContextPtr pRenderContext(materials);
	pRenderContext->SetRenderTarget(rt);
	if (rt)
	{
		pRenderContext->Viewport(0, 0, rt->GetActualWidth(), rt->GetActualHeight());
	}
}

#ifdef DEBUG
ConVar r_ironsight_scope_effect(side_registry(), "r_ironsight_scope_effect", "1", FCVAR_DEVELOPMENTONLY | FCVAR_CHEAT);
ConVar ironsight_laser_dot_render_tweak1(side_registry(), "ironsight_laser_dot_render_tweak1", "61", FCVAR_DEVELOPMENTONLY | FCVAR_CHEAT);
ConVar ironsight_laser_dot_render_tweak2(side_registry(), "ironsight_laser_dot_render_tweak2", "64", FCVAR_DEVELOPMENTONLY | FCVAR_CHEAT);
#endif

bool CIronSightController::PrepareScopeEffect( int x, int y, int w, int h, CViewSetup *pViewSetup )
{
#ifdef DEBUG
	if (!r_ironsight_scope_effect.GetBool())
		return false;
#endif

	if (!IsInIronSight())
		return false;

	Rect_t actualRect;
	UpdateScreenEffectTexture(0, x, y, w, h, false, &actualRect);
	ITexture *pRtFullFrame = GetFullFrameFrameBufferTexture(0);

	CMatRenderContextPtr pRenderContext(materials);
	pRenderContext->PushRenderTargetAndViewport();

	// DOWNSAMPLE _rt_FullFrameFB TO _rt_SmallFB0
	IMaterial *pMatDownsample = materials->FindMaterial("dev/scope_downsample", TEXTURE_GROUP_OTHER, true);
	ITexture *pRtQuarterSize0 = materials->FindTexture("_rt_SmallFB0", TEXTURE_GROUP_RENDER_TARGET);
	SetRenderTargetAndViewPort(pRtQuarterSize0);

	int nSrcWidth = pViewSetup->width;
	int nSrcHeight = pViewSetup->height;

	pRenderContext->DrawScreenSpaceRectangle(pMatDownsample, 0, 0, nSrcWidth / 4, nSrcHeight / 4,
		0, 0, nSrcWidth - 4, nSrcHeight - 4,
		pRtFullFrame->GetActualWidth(), pRtFullFrame->GetActualHeight());

	//horizontally blur pRtQuarterSize0 over to pRtQuarterSize1
	IMaterial *pMatBlurX = materials->FindMaterial("dev/scope_blur_x", TEXTURE_GROUP_OTHER, true);
	ITexture *pRtQuarterSize1 = materials->FindTexture("_rt_SmallFB1", TEXTURE_GROUP_RENDER_TARGET);
	SetRenderTargetAndViewPort(pRtQuarterSize1);

	pRenderContext->DrawScreenSpaceRectangle(pMatBlurX, 0, 0, nSrcWidth / 4, nSrcHeight / 4,
		0, 0, nSrcWidth / 4 - 1, nSrcHeight / 4 - 1,
		pRtQuarterSize0->GetActualWidth(), pRtQuarterSize0->GetActualHeight());

	//vertically blur pRtQuarterSize1 over to pRtQuarterSize0
	IMaterial *pMatBlurY = materials->FindMaterial("dev/scope_blur_y", TEXTURE_GROUP_OTHER, true);
	SetRenderTargetAndViewPort(pRtQuarterSize0);

	pRenderContext->DrawScreenSpaceRectangle(pMatBlurY, 0, 0, nSrcWidth / 4, nSrcHeight / 4,
		0, 0, nSrcWidth / 4 - 1, nSrcHeight / 4 - 1,
		pRtQuarterSize0->GetActualWidth(), pRtQuarterSize0->GetActualHeight());

	pRenderContext->PopRenderTargetAndViewport();

	//Prepare to render the scope lens mask shape into the stencil buffer.
	//The weapon itself will take care of using the correct blend mode and override material.

	ShaderStencilState_t stencilState;
	stencilState.m_bEnable = true;
	stencilState.m_nReferenceValue = 1;
	stencilState.m_CompareFunc = SHADER_STENCILFUNC_ALWAYS;

	stencilState.m_PassOp = SHADER_STENCILOP_SET_TO_REFERENCE;
	stencilState.m_FailOp = SHADER_STENCILOP_KEEP;
	stencilState.m_ZFailOp = SHADER_STENCILOP_KEEP;

	pRenderContext->SetStencilState(stencilState);

	return true;
}

void CIronSightController::RenderScopeEffect( int x, int y, int w, int h, CViewSetup *pViewSetup )
{

#ifdef DEBUG
	if ( !r_ironsight_scope_effect.GetBool() )
		return;
#endif

	if ( !IsInIronSight() )
		return;

	// apply the blur effect to the screen while masking out the scope lens

	CMatRenderContextPtr pRenderContext(materials);

	ShaderStencilState_t stencilState_skip_scope_lens_pixels;
	stencilState_skip_scope_lens_pixels.m_bEnable = true;
	stencilState_skip_scope_lens_pixels.m_nReferenceValue = 1;
	stencilState_skip_scope_lens_pixels.m_CompareFunc = SHADER_STENCILFUNC_NOTEQUAL;
	stencilState_skip_scope_lens_pixels.m_PassOp = SHADER_STENCILOP_KEEP;
	stencilState_skip_scope_lens_pixels.m_FailOp = SHADER_STENCILOP_KEEP;
	stencilState_skip_scope_lens_pixels.m_ZFailOp = SHADER_STENCILOP_KEEP;
	pRenderContext->SetStencilState(stencilState_skip_scope_lens_pixels);

	// RENDER _rt_SmallFB0 to screen
	IMaterial *pBlurOverlayMaterial = materials->FindMaterial("dev/scope_bluroverlay", TEXTURE_GROUP_OTHER, true);

	//set alpha to the amount of ironsightedness
	IMaterialVar *pAlphaVar = pBlurOverlayMaterial->FindVar("$alpha", 0);
	if (pAlphaVar != nullptr)
	{
		pAlphaVar->SetFloatValue(Bias( GetIronSightAmount(), 0.2f));
	}
	pRenderContext->DrawScreenSpaceQuad(pBlurOverlayMaterial);

	// now draw the laser dot, masked to ONLY render on the lens

	Vector2D dotCoords = GetDotCoords();
	dotCoords.x *= engine->GetScreenAspectRatio(w, h);

	//CMatRenderContextPtr pRenderContext(materials);
	IMaterial *pMatDot = materials->FindMaterial(GetDotMaterial(), TEXTURE_GROUP_OTHER, true);

	pRenderContext->OverrideDepthEnable(true, false, false);

	ShaderStencilState_t stencilState_use_only_scope_lens_pixels;
	stencilState_use_only_scope_lens_pixels.m_bEnable = true;
	stencilState_use_only_scope_lens_pixels.m_nReferenceValue = 1;
	stencilState_use_only_scope_lens_pixels.m_CompareFunc = SHADER_STENCILFUNC_EQUAL;
	stencilState_use_only_scope_lens_pixels.m_PassOp = SHADER_STENCILOP_KEEP;
	stencilState_use_only_scope_lens_pixels.m_FailOp = SHADER_STENCILOP_KEEP;
	stencilState_use_only_scope_lens_pixels.m_ZFailOp = SHADER_STENCILOP_KEEP;
	pRenderContext->SetStencilState(stencilState_use_only_scope_lens_pixels);

	int iWidth = GetDotWidth();

	IMaterialVar *pAlphaVar2 = pMatDot->FindVar("$alpha", 0);
	if (pAlphaVar2 != nullptr)
	{
		pAlphaVar2->SetFloatValue(GetDotBlur());
	}

	dotCoords.x += 0.5f;
	dotCoords.y += 0.5f;
#ifdef DEBUG
	pRenderContext->DrawScreenSpaceRectangle(pMatDot, (w * dotCoords.x) - (iWidth / 2), (h * dotCoords.y) - (iWidth / 2), iWidth, iWidth,
		0, 0, ironsight_laser_dot_render_tweak1.GetInt(), ironsight_laser_dot_render_tweak1.GetInt(),
		ironsight_laser_dot_render_tweak2.GetInt(), ironsight_laser_dot_render_tweak2.GetInt());
#else
	pRenderContext->DrawScreenSpaceRectangle(pMatDot, (w * dotCoords.x) - (iWidth / 2), (h * dotCoords.y) - (iWidth / 2), iWidth, iWidth,
		0, 0, 61, 61,
		64, 64);
#endif

	pRenderContext->OverrideDepthEnable(false, true);

	// restore a disabled stencil state

	ShaderStencilState_t stencilStateDisable;
	stencilStateDisable.m_bEnable = false;
	pRenderContext->SetStencilState(stencilStateDisable);

	//clean up stencil buffer once we're done so render elements like the glow pass draw correctly
	pRenderContext->ClearBuffers(false, false, true);

}

bool CIronSightController::IsInIronSight( void )
{
	if ( m_pAttachedWeapon )
	{
		if ( IsDeploying() ||
			 IsDropped() ||
			 m_pAttachedWeapon->m_bInReload || 
			 m_pAttachedWeapon->IsSwitchingSilencer() )
			return false;

		CCSPlayer *pPlayer = ToCSPlayer( m_pAttachedWeapon->GetOwner() );
		if ( pPlayer && pPlayer->IsLookingAtWeapon() )
			return false;

		CCSPlayer *pLocalPlayer = CCSPlayer::GetLocalCSPlayer();
		if ( pLocalPlayer && pLocalPlayer->GetObserverTarget() == pPlayer && pLocalPlayer->GetObserverInterpState() == CCSPlayer::OBSERVER_INTERP_TRAVELING )
			return false;

		if ( GetIronSightAmount() > 0  && (IsApproachingSighted() || IsApproachingUnSighted()) )
			return true;
	}

	return false;
}

float CIronSightController::GetIronSightFOV( float flDefaultFOV, bool bUseBiasedValue /*= false*/ )
{
	//sets biased value between the current FOV and the ideal IronSight FOV based on how 'ironsighted' the weapon currently is
	
	if ( !IsInIronSight() )
		return flDefaultFOV;

	float flIronSightFOVAmount = bUseBiasedValue ? GetIronSightAmountBiased() : GetIronSightAmount();

#ifdef DEBUG
	if ( ironsight_override.GetBool() )
	{
		return Lerp( flIronSightFOVAmount, flDefaultFOV, ironsight_fov.GetFloat() );
	}
#endif
	
	return Lerp( flIronSightFOVAmount, flDefaultFOV, GetIronSightIdealFOV() );
}

bool CIronSightController::Init( CWeaponCSBase *pWeaponToMonitor )
{
	if ( IsInitializedAndAvailable() )
	{
		return true;
	}
	else if( pWeaponToMonitor )
	{
		// currently only the following hardcoded weapon types support ironsights:
		if (pWeaponToMonitor->GetCSWeaponID() != WEAPON_AUG &&
			pWeaponToMonitor->GetCSWeaponID() != WEAPON_SG556)
		{
			return false;
		}

		if ( pWeaponToMonitor->GetCSWeaponID() == WEAPON_AUG )
		{
			m_pAttachedWeapon = pWeaponToMonitor;

			m_bIronSightAvailable			= true;
			m_flIronSightLooseness			= 0.03f;
			m_flIronSightPullUpSpeed		= 10.0f;
			m_flIronSightPutDownSpeed		= 8.0f;
			m_flIronSightFOV				= 45.0f;
			m_flIronSightPivotForward		= 10.0f;
			m_vecEyePos						= Vector( -1.56, -3.6, -0.07 );
			m_angPivotAngle					= QAngle( 0.78, -0.1, -0.03 );
			return true;
		}
		else if (pWeaponToMonitor->GetCSWeaponID() == WEAPON_SG556)
		{
			m_pAttachedWeapon = pWeaponToMonitor;

			m_bIronSightAvailable			= true;
			m_flIronSightLooseness			= 0.03f;
			m_flIronSightPullUpSpeed		= 10.0f;
			m_flIronSightPutDownSpeed		= 8.0f;
			m_flIronSightFOV				= 45.0f;
			m_flIronSightPivotForward		= 8.0f;
			m_vecEyePos						= Vector(0.72, -5.12, -1.33);
			m_angPivotAngle					= QAngle(0.52, 0.04, 0.72);
			return true;
		}

		CEconItemView *pEconItem = ( (CWeaponCSBase *)pWeaponToMonitor )->GetEconItemView();

		if ( pEconItem && pEconItem->IsValid() )
		{
			m_pAttachedWeapon = pWeaponToMonitor;

			float flTemp;
			uint32 unTemp;

			static CSchemaAttributeDefHandle pAttrbIronSightCapable("aimsight capable");
			if (pEconItem->FindAttribute(pAttrbIronSightCapable, &unTemp))
			{
				m_bIronSightAvailable = (unTemp != 0);
				if (m_bIronSightAvailable)
				{
					static CSchemaAttributeDefHandle pAttrflIronSightLooseness("aimsight looseness");
					FindAttribute_UnsafeBitwiseCast<attrib_value_t>(pEconItem, pAttrflIronSightLooseness, &flTemp);
					m_flIronSightLooseness = flTemp;

					static CSchemaAttributeDefHandle pAttrflIronSightPullUpSpeed("aimsight speed up");
					FindAttribute_UnsafeBitwiseCast<attrib_value_t>(pEconItem, pAttrflIronSightPullUpSpeed, &flTemp);
					m_flIronSightPullUpSpeed = flTemp;

					static CSchemaAttributeDefHandle pAttrflIronSightPutDownSpeed("aimsight speed down");
					FindAttribute_UnsafeBitwiseCast<attrib_value_t>(pEconItem, pAttrflIronSightPutDownSpeed, &flTemp);
					m_flIronSightPutDownSpeed = flTemp;

					static CSchemaAttributeDefHandle pAttrflIronSightFOV("aimsight fov");
					FindAttribute_UnsafeBitwiseCast<attrib_value_t>(pEconItem, pAttrflIronSightFOV, &flTemp);
					m_flIronSightFOV = flTemp;

					static CSchemaAttributeDefHandle pAttrflIronSightPivotForward("aimsight pivot forward");
					FindAttribute_UnsafeBitwiseCast<attrib_value_t>(pEconItem, pAttrflIronSightPivotForward, &flTemp);
					m_flIronSightPivotForward = flTemp;

					static CSchemaAttributeDefHandle pAttrDef_IronSightEyePos("aimsight eye pos");
					pEconItem->FindAttribute(pAttrDef_IronSightEyePos, &m_vecEyePos);

					static CSchemaAttributeDefHandle pAttrDef_IronSightPivotAngle("aimsight pivot angle");
					Vector temp;
					pEconItem->FindAttribute(pAttrDef_IronSightPivotAngle, &temp);
					m_angPivotAngle.x = temp.x;
					m_angPivotAngle.y = temp.y;
					m_angPivotAngle.z = temp.z;

					return true;
				}

			}

		}

	}
	
	return false;
}

class CEffectData;
class CBaseEntity;
class CBasePlayer;
class CCSPlayer;

using namespace ::ks::reflect;

static constexpr auto KNIFE_BODYHIT_VOLUME = 128;
static constexpr auto KNIFE_WALLHIT_VOLUME = 512;

static constexpr auto KNIFE_RANGE_SHORT = 32;
static constexpr auto KNIFE_RANGE_LONG = 48;

Vector head_hull_mins( -16, -16, -18 );
Vector head_hull_maxs( 16, 16, 18 );

// ----------------------------------------------------------------------------- //
// CKnife tables.
// ----------------------------------------------------------------------------- //

IMPLEMENT_NETWORKCLASS_ALIASED( Knife, DT_WeaponKnife )

IMPLEMENT_REFLECT_TABLE( CKnife, DT_WeaponKnife );

IMPLEMENT_REFLECT_PREDMAP( CKnife );

LINK_ENTITY_TO_CLASS_ALIASED( weapon_knife, Knife );
PRECACHE_REGISTER( CLIENTGLOBAL, weapon_knife );

// ----------------------------------------------------------------------------- //
// CKnife implementation.
// ----------------------------------------------------------------------------- //

CKnife::CKnife()
{

}

bool CKnife::HasPrimaryAmmo_Impl()
{
	return true;
}

bool CKnife::CanBeSelected_Impl()
{
	return true;
}

void CKnife::Precache_Impl()
{
	BaseClass::Precache_Impl();

	PrecacheScriptSound( "Weapon_Knife.Deploy" );
	PrecacheScriptSound( "Weapon_Knife.Slash" );
	PrecacheScriptSound( "Weapon_Knife.Stab" );
	PrecacheScriptSound( "Weapon_Knife.Hit" );
	PrecacheEffect( "KnifeSlash" );
}

void CKnife::Spawn_Impl()
{
	m_iClip1 = -1;
	BaseClass::Spawn_Impl();
}

//
// Different knives seem to have a slightly different deploy timing on the animation
// we hardcode the next attack to be consistent with any knife
//
static constexpr auto hardcoded_knife_deploy_time = 1.0f;
bool CKnife::Deploy_Impl()
{
	// NOTE (wills): Knives no longer use model bodygroups to change their appearance 
	// between CT and T versions. Team-specific knives now support team-specific
	// viewmodel and world animations, so they are stored as unique models.
	// If a knife needs to look aesthetically different between CT/T teams,
	// add an asset_modifier block to the item definition to divert the whole model.

	/*
	// We need to set the model for the knife based on what team the player is on.
	// We must do this after running deploy to avoid frame locking issues.
	CCSPlayer *pPlayer = GetPlayerOwner();
	if ( pPlayer != NULL )
	{
		MDLCACHE_CRITICAL_SECTION_(g_pMDLCache);
		int bodyPartID = ( pPlayer->GetTeamNumber() == TEAM_TERRORIST ) ? 0 : 1;
		SetBodygroup( 0 , bodyPartID );
	}
	*/
	
	if ( !BaseClass::Deploy_Impl() )
		return false;

	// Fix for different knife models having different deploy times.  If it's short,
	// you just idle a bit before you attack.  If it's long, we animation-cancel the
	// deploy animation and go straight into the swing/stab after a fixed amount of
	// time.
	if ( CBasePlayer *pOwner = ToBasePlayer( GetOwner() ) )
		pOwner->SetNextAttack( gpGlobals->curtime + hardcoded_knife_deploy_time );

	return true;
}

void CKnife::WeaponAnimation ( int iAnimation )
{
	/*
	int flag;
	#if defined( CLIENT_WEAPONS )
		flag = FEV_NOTHOST;
	#else
		flag = 0;
	#endif

	PLAYBACK_EVENT_FULL( flag, pPlayer->edict(), m_usKnife,
		0.0, (float *)&g_vecZero, (float *)&g_vecZero, 
		0.0,
		0.0,
		iAnimation, 2, 3, 4 );
	*/
}

void FindHullIntersection( const Vector &vecSrc, trace_t &tr, const Vector &mins, const Vector &maxs, CBaseEntity *pEntity )
{
	int			i, j, k;
	float		distance;
	Vector minmaxs[2] = {mins, maxs};
	trace_t tmpTrace;
	Vector		vecHullEnd = tr.endpos;
	Vector		vecEnd;

	distance = 1e6f;

	vecHullEnd = vecSrc + ((vecHullEnd - vecSrc)*2);
	UTIL_TraceLine( vecSrc, vecHullEnd, MASK_SOLID, pEntity, COLLISION_GROUP_NONE, &tmpTrace );
	if ( tmpTrace.fraction < 1.0 )
	{
		tr = tmpTrace;
		return;
	}

	for ( i = 0; i < 2; i++ )
	{
		for ( j = 0; j < 2; j++ )
		{
			for ( k = 0; k < 2; k++ )
			{
				vecEnd.x = vecHullEnd.x + minmaxs[i][0];
				vecEnd.y = vecHullEnd.y + minmaxs[j][1];
				vecEnd.z = vecHullEnd.z + minmaxs[k][2];

				UTIL_TraceLine( vecSrc, vecEnd, MASK_SOLID, pEntity, COLLISION_GROUP_NONE, &tmpTrace );
				if ( tmpTrace.fraction < 1.0 )
				{
					float thisDistance = (tmpTrace.endpos - vecSrc).Length();
					if ( thisDistance < distance )
					{
						tr = tmpTrace;
						distance = thisDistance;
					}
				}
			}
		}
	}
}

void CKnife::PrimaryAttack_Impl()
{
	CCSPlayer *pPlayer = GetPlayerOwner();
	if ( pPlayer )
	{
		SwingOrStab( Primary_Mode );
	}
}

void CKnife::SecondaryAttack_Impl()
{
	CCSPlayer *pPlayer = GetPlayerOwner();
	if ( pPlayer && !pPlayer->m_bIsDefusing && !CSGameRules()->IsFreezePeriod() )
	{
		SwingOrStab( Secondary_Mode );
	}
}

void CKnife::WeaponIdle_Impl()
{
	if (m_flTimeWeaponIdle > gpGlobals->curtime)
		return;

	CCSPlayer *pPlayer = GetPlayerOwner();
	if ( !pPlayer )
		return;

	if ( pPlayer->IsShieldDrawn() )
		 return;

	SetWeaponIdleTime( gpGlobals->curtime + 20 );

	// only idle if the slid isn't back
	SendWeaponAnim( ACT_VM_IDLE );
}

// [tj] Hacky cheat code to control knife damage

bool CKnife::SwingOrStab( CSWeaponMode weaponMode )
{
	CCSPlayer *pPlayer = GetPlayerOwner();
	if ( !pPlayer )
		return false;

	// bStab: false=primary, true=secondary
	float fRange = (weaponMode == Primary_Mode) ? KNIFE_RANGE_LONG : KNIFE_RANGE_SHORT; // knife range
	
	Vector vForward; AngleVectors( pPlayer->EyeAngles(), &vForward );
	Vector vecSrc	= pPlayer->Weapon_ShootPosition();
	Vector vecEnd	= vecSrc + vForward * fRange;

	trace_t tr;
	UTIL_TraceLine( vecSrc, vecEnd, MASK_SOLID, pPlayer, COLLISION_GROUP_NONE, &tr );

	//check for hitting glass - TODO - fix this hackiness, doesn't always line up with what FindHullIntersection returns

	if ( tr.fraction >= 1.0 )
	{
		UTIL_TraceHull( vecSrc, vecEnd, head_hull_mins, head_hull_maxs, MASK_SOLID, pPlayer, COLLISION_GROUP_NONE, &tr );
		if ( tr.fraction < 1.0 )
		{
			// Calculate the point of intersection of the line (or hull) and the object we hit
			// This is and approximation of the "best" intersection
			CBaseEntity *pHit = tr.Ent<CBaseEntity>();
			if ( !pHit || pHit->IsBSPModel() )
				FindHullIntersection( vecSrc, tr, VEC_DUCK_HULL_MIN, VEC_DUCK_HULL_MAX, pPlayer );
			vecEnd = tr.endpos;	// This is the point on the actual surface (the hull could have hit space)
		}
	}

	bool bDidHit = tr.fraction < 1.0f;

	float fPrimDelay, fSecDelay;

	if ( weaponMode == Secondary_Mode )
	{
		fPrimDelay = fSecDelay = bDidHit ? 1.1f : 1.0f;
	}
	else // swing
	{
		fPrimDelay = bDidHit ? 0.5f : 0.4f;
		fSecDelay = bDidHit ? 0.5f : 0.5f;
	}

	if ( pPlayer->HasShield() )
	{
		fPrimDelay += 0.7f; // 0.7 seconds slower if we carry a shield
		fSecDelay += 0.7f;
	}

	m_flNextPrimaryAttack = gpGlobals->curtime + fPrimDelay;
	m_flNextSecondaryAttack = gpGlobals->curtime + fSecDelay;
	SetWeaponIdleTime( gpGlobals->curtime + 2 );
	
	bool bBackStab = false;

	if ( bDidHit )
	{
		// server side damage calculations
		CBaseEntity *pEntity = tr.Ent<CBaseEntity>();

		if ( pEntity && pEntity->IsPlayer() )
		{
			Vector vTragetForward;

			AngleVectors( pEntity->GetAbsAngles(), &vTragetForward );

			Vector2D vecLOS = (pEntity->GetAbsOrigin() - pPlayer->GetAbsOrigin()).AsVector2D();
			Vector2DNormalize( vecLOS );

			float flDot = vecLOS.Dot( vTragetForward.AsVector2D() );

			//Triple the damage if we are stabbing them in the back.
			if ( flDot > 0.475f )
				bBackStab = true;
		}

		if ( weaponMode == Secondary_Mode )
		{
			SendWeaponAnim( bBackStab ? ACT_VM_SWINGHARD : ACT_VM_HITCENTER2 );
		}
		else // swing
		{
			SendWeaponAnim( bBackStab ? ACT_VM_SWINGHIT : ACT_VM_HITCENTER );
		}

		if ( tr.Ent<CBaseEntity>() )
		{
			CPASAttenuationFilter filter( this );
			filter.UsePredictionRules();

			if ( tr.Ent<CBaseEntity>()->IsPlayer()  )
			{
				EmitSound( filter, entindex(),  (weaponMode == Secondary_Mode) ? "Weapon_Knife.Stab" : "Weapon_Knife.Hit" );
			}
			else
			{
				EmitSound( filter, entindex(), "Weapon_Knife.HitWall" );
			}
		}

		CEffectData data;
		data.m_vOrigin = tr.endpos;
		data.m_vStart = tr.startpos;
		data.m_nSurfaceProp = tr.surface.surfaceProps;
		data.m_nDamageType = DMG_SLASH;
		data.m_nHitBox = tr.hitbox;
		data.m_hEntity = tr.Ent<CBaseEntity>()->GetRefEHandle();

		CPASFilter filter( data.m_vOrigin );

		data.m_vAngles = pPlayer->GetAbsAngles();
		data.m_fFlags = 0x1;	//IMPACT_NODECAL;
		DispatchEffect( filter, 0.0, "KnifeSlash", data );
	}
	else
	{
		// play wiff or swish sound
		CPASAttenuationFilter filter( this );
		filter.UsePredictionRules();
		EmitSound( filter, entindex(), "Weapon_Knife.Slash" );

		if ( weaponMode == Secondary_Mode )
		{
			SendWeaponAnim( ACT_VM_MISSCENTER2 );
		}
		else // swing
		{
			SendWeaponAnim( ACT_VM_MISSCENTER );
		}
	}

	RumbleEffect( XBX_GetUserId( pPlayer->GetSplitScreenPlayerSlot() ), !bDidHit ? RUMBLE_CROWBAR_SWING : RUMBLE_AR2, 0, RUMBLE_FLAG_RESTART );

	return bDidHit;
}

bool CKnife::CanDrop()
{
	return false;
}

// ----------------------------------------------------------------------------- //
// CKnifeGG tables.
// ----------------------------------------------------------------------------- //

IMPLEMENT_NETWORKCLASS_ALIASED( KnifeGG, DT_WeaponKnifeGG )

IMPLEMENT_REFLECT_TABLE( CKnifeGG, DT_WeaponKnifeGG );

IMPLEMENT_REFLECT_PREDMAP( CKnifeGG );

LINK_ENTITY_TO_CLASS_ALIASED( weapon_knifegg, KnifeGG );
PRECACHE_REGISTER( CLIENTGLOBAL, weapon_knifegg );

class CCSWeaponInfo;
class CBaseEntity;
class CCSPlayer;
class CWeaponCSBase;

using namespace ::ks::reflect;


IMPLEMENT_NETWORKCLASS_ALIASED( WeaponM3, DT_WeaponM3 )

IMPLEMENT_REFLECT_TABLE( CWeaponM3, DT_WeaponM3 );

IMPLEMENT_REFLECT_PREDMAP( CWeaponM3 );

LINK_ENTITY_TO_CLASS_ALIASED( weapon_m3, WeaponM3 );
// PRECACHE_REGISTER( CLIENTGLOBAL, weapon_m3 );

CWeaponM3::CWeaponM3()
{
	m_flPumpTime = 0;
	m_reloadState = 0;
}

void CWeaponM3::PrimaryAttack_Impl()
{
	CCSPlayer *pPlayer = GetPlayerOwner();
	if ( !pPlayer )
		return;

	const CCSWeaponInfo& weaponInfo = GetCSWpnData();

	float flCycleTime = GetCycleTime();

	// don't fire underwater
	if (pPlayer->GetWaterLevel() == WL_Eyes)
	{
		PlayEmptySound( );
		m_flNextPrimaryAttack = gpGlobals->curtime + 0.15;
		return;
	}

	// Out of ammo?
	if ( m_iClip1 <= 0 )
	{
		Reload();
		if ( m_iClip1 == 0 )
		{
			PlayEmptySound();
			m_flNextPrimaryAttack = gpGlobals->curtime + 0.2;
		}

		return;
	}

	SendWeaponAnim( ACT_VM_PRIMARYATTACK );

	pPlayer->DoMuzzleFlash();

	// player "shoot" animation
	pPlayer->SetAnimation( PLAYER_ATTACK1 );

    uint16 nItemDefIndex = GetEconItemView()->GetItemIndex();

	// Dispatch the FX right away with full accuracy.
	float flCurAttack = CalculateNextAttackTime( flCycleTime );
	FX_FireBullets( 
		pPlayer->entindex(),
		nItemDefIndex,
		pPlayer->Weapon_ShootPosition(), 
		pPlayer->GetFinalAimAngle(),
		GetCSWeaponID(),
		Primary_Mode,
		CBaseEntity::GetPredictionRandomSeed( SERVER_PLATTIME_RNG ) & 255, // wrap it for network traffic so it's the same between client and server
		GetInaccuracy(),
		GetSpread(),
		GetAccuracyFishtail(),
		flCurAttack,
		SINGLE,
		m_flRecoilIndex );

	// are we firing the last round in the clip?
	if ( m_iClip1 == 1 )
	{
		SetWeaponIdleTime( gpGlobals->curtime + 0.875f );
	}
	else
	{
		m_flPumpTime = gpGlobals->curtime + 0.5f;
		SetWeaponIdleTime( gpGlobals->curtime + 2.5f );
	}

	m_reloadState = 0;

	// update accuracy
	m_fAccuracyPenalty += weaponInfo.GetInaccuracyFire( GetEconItemView(), Primary_Mode );

	// table driven recoil
	Recoil( Primary_Mode );

	++pPlayer->m_iShotsFired;
	m_flRecoilIndex += 1.0f;
	--m_iClip1;
}

bool CWeaponM3::Reload_Impl()
{
	CCSPlayer *pPlayer = GetPlayerOwner();
	if ( !pPlayer )
		return false;

	if ( GetReserveAmmoCount( AMMO_POSITION_PRIMARY ) <= 0 || m_iClip1 == GetMaxClip1())
		return true;

	// don't reload until recoil is done
	if (m_flNextPrimaryAttack > gpGlobals->curtime)
		return true;
		
	// check to see if we're ready to reload
	if (m_reloadState == 0)
	{
		pPlayer->SetAnimation( PLAYER_RELOAD );

		SendWeaponAnim( ACT_SHOTGUN_RELOAD_START );
		m_reloadState = 1;
		pPlayer->m_flNextAttack = gpGlobals->curtime + 0.5;
		m_flNextPrimaryAttack = gpGlobals->curtime + 0.5;
		m_flNextSecondaryAttack = gpGlobals->curtime + 0.5;
		SetWeaponIdleTime( gpGlobals->curtime + 0.5 );

		return true;
	}
	else if (m_reloadState == 1)
	{
		if (m_flTimeWeaponIdle > gpGlobals->curtime)
			return true;
		// was waiting for gun to move to side
		m_reloadState = 2;

		SendWeaponAnim( ACT_VM_RELOAD );
		SetWeaponIdleTime( gpGlobals->curtime + 0.5 );
	}
	else
	{
		// Add them to the clip
		m_iClip1 += 1;
		
		CCSPlayer *pPlayer = GetPlayerOwner();

		if ( pPlayer )
			 GiveReserveAmmo( AMMO_POSITION_PRIMARY, -1 );

		m_reloadState = 1;
	}

	return true;
}

void CWeaponM3::WeaponIdle_Impl()
{
	CCSPlayer *pPlayer = GetPlayerOwner();
	if ( !pPlayer )
		return;

	if (m_flPumpTime && m_flPumpTime < gpGlobals->curtime)
	{
		// play pumping sound
		m_flPumpTime = 0;
	}

	if (m_flTimeWeaponIdle < gpGlobals->curtime)
	{
		if (m_iClip1 == 0 && m_reloadState == 0 && GetReserveAmmoCount( AMMO_POSITION_PRIMARY ))
		{
			Reload( );
		}
		else if (m_reloadState != 0)
		{
			if (m_iClip1 != 8 && GetReserveAmmoCount( AMMO_POSITION_PRIMARY ))
			{
				Reload( );
			}
			else
			{
				// reload debounce has timed out
				//MIKETODO: shotgun anims
				SendWeaponAnim( ACT_SHOTGUN_RELOAD_FINISH );
				
				// play cocking sound
				m_reloadState = 0;
				SetWeaponIdleTime( gpGlobals->curtime + 1.5 );
			}
		}
		else
		{
			SendWeaponAnim( ACT_VM_IDLE );
		}
	}
}

class CNewParticleEffect;
class CBaseAnimating;
class CBaseWeaponWorldModel;
class CCSPlayer;
class CWeaponCSBase;

using namespace ::ks::reflect;

IMPLEMENT_NETWORKCLASS_ALIASED( MolotovGrenade, DT_MolotovGrenade )

IMPLEMENT_REFLECT_TABLE( CMolotovGrenade, DT_MolotovGrenade );

IMPLEMENT_REFLECT_PREDMAP( CMolotovGrenade );

LINK_ENTITY_TO_CLASS_ALIASED( weapon_molotov, MolotovGrenade );
PRECACHE_REGISTER( CLIENTGLOBAL, weapon_molotov );

static int s_nMolotovFire;
PRECACHE_REGISTER_BEGIN( CLIENTGLOBAL, CMolotovGrenade )
	PRECACHE_INDEX( PARTICLE_SYSTEM, "weapon_molotov_held", s_nMolotovFire );
PRECACHE_REGISTER_END()

void CMolotovGrenade::UpdateParticles( void )
{
	// FIXME: This is bogus; we need to make the particle property have particle system types:
	// first person, third person, owner, and logic in the particle property to know whether
	// to render a given system given these rules and knowledge of what mode the owner is in
	CCSPlayer *pPlayer = ToCSPlayer( GetOwner() );
	if ( !pPlayer )
		return;

	int nRenderFlags = 0;

	CWeaponCSBase *pCSWeapon = (CWeaponCSBase*)pPlayer->GetActiveWeapon();
	if ( !pCSWeapon )
		return;

	int iWeaponId = pCSWeapon->GetCSWeaponID();

	if ( iWeaponId == WEAPON_MOLOTOV )
	{
		bool bIsFirstOrThirdpersonMolotovVisible = pCSWeapon->IsWeaponVisible();
		
		CBaseAnimating *pWeaponBaseAnimating = pCSWeapon->GetBaseAnimating();

		CBaseWeaponWorldModel *pWeaponWorldModel = pCSWeapon->GetWeaponWorldModel();
		if ( pWeaponWorldModel && pWeaponWorldModel->ShouldDraw() )
		{
			pWeaponBaseAnimating = pWeaponWorldModel->GetBaseAnimating();
			bIsFirstOrThirdpersonMolotovVisible = true;
		}

		if ( m_molotovParticleEffect.IsValid() ) 
		{
//			m_molotovParticleEffect->SetDormant( pPlayer->GetPlayerAnimState()->ShouldHideWeapon() ); // ShouldHideWeapon is a Terror Codebase function, not CStrike15
			m_molotovParticleEffect->SetDormant( !bIsFirstOrThirdpersonMolotovVisible ); // Is the weapon Hidden?
		}

		if ( bIsFirstOrThirdpersonMolotovVisible )
		{	
			if ( m_bPinPulled )
			{
				if ( !m_molotovParticleEffect() )
				{
					// TEST: [mlowrance] This is to test for attachment.
					int iAttachment = -1;
					if ( pWeaponBaseAnimating )
						iAttachment = pWeaponBaseAnimating->LookupAttachment( "Wick" );

					if ( iAttachment >= 0 )
					{
						// FIXME: Precache 'Wick' attachment index
						m_molotovParticleEffect = pWeaponBaseAnimating->ParticleProp()->CreatePrecached( s_nMolotovFire, PATTACH_POINT_FOLLOW, iAttachment );
						EmitSound( "Molotov.IdleLoop" );
						SetLoopingSoundPlaying( true );

						//DevMsg( 1, "++++++++++>Playing Molotov.IdleLoop 1\n" );

					}
				}

				if ( m_molotovParticleEffect() )
				{
					if ( nRenderFlags != 3 )
					{
						m_molotovParticleEffect->SetDrawOnlyForSplitScreenUser( nRenderFlags - 1 );
					}
					else
					{
						m_molotovParticleEffect->SetDrawOnlyForSplitScreenUser( -1 );
					}
				}
			}
		}
	}
	else
	{
		if ( m_molotovParticleEffect.IsValid() )
		{
			StopSound( "Molotov.IdleLoop" );
			//DevMsg( 1, "---------->Stopping Molotov.IdleLoop 1\n" );
			m_molotovParticleEffect->StopEmission( false, false );
			m_molotovParticleEffect->SetRemoveFlag();
			m_molotovParticleEffect = nullptr;
		}
	}
}

bool CMolotovGrenade::Simulate_Impl( void )
{
	UpdateParticles();
	return BaseClass::Simulate_Impl();
}

//--------------------------------------------------------------------------------------------------------
void CMolotovGrenade::OnParticleEffectDeleted_Impl( CNewParticleEffect *pParticleEffect )
{
	if ( m_molotovParticleEffect() == pParticleEffect )
	{
		m_molotovParticleEffect = nullptr;
	}
}

void CMolotovGrenade::Drop_Impl(const Vector& vecVelocity)
{
	CBaseCSGrenade::Drop_Impl(vecVelocity);
	StopSound( "Molotov.IdleLoop" ); 
	SetLoopingSoundPlaying( false );
}

IMPLEMENT_NETWORKCLASS_ALIASED( IncendiaryGrenade, DT_IncendiaryGrenade )

	IMPLEMENT_REFLECT_TABLE( CIncendiaryGrenade, DT_IncendiaryGrenade );

	//BEGIN_PREDICTION_DATA( CIncendiaryGrenade )
	//END_PREDICTION_DATA()

LINK_ENTITY_TO_CLASS_ALIASED( weapon_incgrenade, IncendiaryGrenade );
PRECACHE_REGISTER( CLIENTGLOBAL, weapon_incgrenade );

class CCSWeaponInfo;
class CBaseEntity;
class CCSPlayer;
class CWeaponCSBase;

using namespace ::ks::reflect;


IMPLEMENT_NETWORKCLASS_ALIASED( WeaponNOVA, DT_WeaponNOVA )

IMPLEMENT_REFLECT_TABLE( CWeaponNOVA, DT_WeaponNOVA );

IMPLEMENT_REFLECT_PREDMAP( CWeaponNOVA );

LINK_ENTITY_TO_CLASS_ALIASED( weapon_nova, WeaponNOVA );
// PRECACHE_REGISTER( CLIENTGLOBAL, weapon_nova );

CWeaponNOVA::CWeaponNOVA( void )
{
	m_flPumpTime = 0.0f;
	m_reloadState = 0;
}

void CWeaponNOVA::PrimaryAttack_Impl( void )
{
	CCSPlayer *pPlayer = GetPlayerOwner();
	if ( !pPlayer )
		return;

	const CCSWeaponInfo& weaponInfo = GetCSWpnData();

	float flCycleTime = GetCycleTime();

	// don't fire underwater
	if ( pPlayer->GetWaterLevel() == WL_Eyes )
	{
		PlayEmptySound();
		m_flNextPrimaryAttack = gpGlobals->curtime + 0.15f;
		return;
	}

	// Out of ammo?
	if ( m_iClip1 <= 0 )
	{
		Reload();
		if ( m_iClip1 == 0 )
		{
			PlayEmptySound();
			m_flNextPrimaryAttack = gpGlobals->curtime + 0.2f;
		}

		return;
	}

	SendWeaponAnim( ACT_VM_PRIMARYATTACK );

	pPlayer->DoMuzzleFlash();

	// player "shoot" animation
	pPlayer->SetAnimation( PLAYER_ATTACK1 );

    uint16 nItemDefIndex = GetEconItemView()->GetItemIndex();

	// Dispatch the FX right away with full accuracy.
	float flCurAttack = CalculateNextAttackTime( flCycleTime );
	FX_FireBullets( 
		pPlayer->entindex(),
		nItemDefIndex,
		pPlayer->Weapon_ShootPosition(), 
		pPlayer->GetFinalAimAngle(),
		GetCSWeaponID(),
		Primary_Mode,
		CBaseEntity::GetPredictionRandomSeed( SERVER_PLATTIME_RNG ) & 255, // wrap it for network traffic so it's the same between client and server
		GetInaccuracy(),
		GetSpread(),
		GetAccuracyFishtail(),
		flCurAttack,
		SINGLE,
		m_flRecoilIndex );

	// are we firing the last round in the clip?
	if ( m_iClip1 == 1 )
	{
		SetWeaponIdleTime( gpGlobals->curtime + 0.875f );
	}
	else
	{
		m_flPumpTime = gpGlobals->curtime + 0.5f;
		SetWeaponIdleTime( gpGlobals->curtime + 2.5f );
	}

	m_reloadState = 0;

	// update accuracy
	m_fAccuracyPenalty += weaponInfo.GetInaccuracyFire( GetEconItemView(), Primary_Mode );

	// table driven recoil
	Recoil( Primary_Mode );

	++pPlayer->m_iShotsFired;
	m_flRecoilIndex += 1.0f;
	--m_iClip1;
}

bool CWeaponNOVA::Reload_Impl( void )
{
	CCSPlayer *pPlayer = GetPlayerOwner();
	if ( !pPlayer )
		return false;

	if ( GetReserveAmmoCount( AMMO_POSITION_PRIMARY ) <= 0 || m_iClip1 == GetMaxClip1() )
		return true;

	// don't reload until recoil is done
	if ( m_flNextPrimaryAttack > gpGlobals->curtime )
		return true;
		
	// check to see if we're ready to reload
	if ( m_reloadState == 0 )
	{
		pPlayer->SetAnimation( PLAYER_RELOAD );

		SendWeaponAnim( ACT_SHOTGUN_RELOAD_START );
		m_reloadState = 1;
		pPlayer->m_flNextAttack = gpGlobals->curtime + 0.5f;
		m_flNextPrimaryAttack = gpGlobals->curtime + 0.5f;
		m_flNextSecondaryAttack = gpGlobals->curtime + 0.5f;
		SetWeaponIdleTime( gpGlobals->curtime + 0.5f );

		return true;
	}
	else if ( m_reloadState == 1 )
	{
		if ( m_flTimeWeaponIdle > gpGlobals->curtime )
			return true;
		// was waiting for gun to move to side
		m_reloadState = 2;

		SendWeaponAnim( ACT_VM_RELOAD );
		SetWeaponIdleTime( gpGlobals->curtime + 0.5f );
	}
	else
	{
		// Add them to the clip
		m_iClip1 += 1;
		
		GiveReserveAmmo( AMMO_POSITION_PRIMARY, -1, true );
		m_reloadState = 1;
	}

	return true;
}

void CWeaponNOVA::WeaponIdle_Impl( void )
{
	CCSPlayer *pPlayer = GetPlayerOwner();
	if ( !pPlayer )
		return;

	if ( m_flPumpTime && m_flPumpTime < gpGlobals->curtime )
	{
		// play pumping sound
		m_flPumpTime = 0.0f;
	}

	if ( m_flTimeWeaponIdle < gpGlobals->curtime )
	{
		if ( m_iClip1 == 0 && m_reloadState == 0 && GetReserveAmmoCount( AMMO_POSITION_PRIMARY ) )
		{
			Reload();
		}
		else if ( m_reloadState != 0 )
		{
			if ( m_iClip1 != GetMaxClip1() && GetReserveAmmoCount( AMMO_POSITION_PRIMARY ) )
			{
				Reload();
			}
			else
			{
				// reload debounce has timed out
				//MIKETODO: shotgun anims
				SendWeaponAnim( ACT_SHOTGUN_RELOAD_FINISH );

				// play cocking sound
				m_reloadState = 0;
				SetWeaponIdleTime( gpGlobals->curtime + 1.5f );
			}
		}
		else
		{
			SendWeaponAnim( ACT_VM_IDLE );
		}
	}
}

class CCSWeaponInfo;
class CBaseEntity;
class CCSPlayer;
class CWeaponCSBase;

using namespace ::ks::reflect;


IMPLEMENT_NETWORKCLASS_ALIASED( WeaponSawedoff, DT_WeaponSawedoff )

IMPLEMENT_REFLECT_TABLE( CWeaponSawedoff, DT_WeaponSawedoff );

IMPLEMENT_REFLECT_PREDMAP( CWeaponSawedoff );

LINK_ENTITY_TO_CLASS_ALIASED( weapon_sawedoff, WeaponSawedoff );
// PRECACHE_REGISTER( CLIENTGLOBAL, weapon_sawedoff );

CWeaponSawedoff::CWeaponSawedoff( void )
{
	m_flPumpTime = 0.0f;
	m_reloadState = 0;
}

void CWeaponSawedoff::PrimaryAttack_Impl( void )
{
	CCSPlayer *pPlayer = GetPlayerOwner();
	if ( !pPlayer )
		return;

	const CCSWeaponInfo& weaponInfo = GetCSWpnData();

	float flCycleTime = GetCycleTime();

	// don't fire underwater
	if ( pPlayer->GetWaterLevel() == WL_Eyes )
	{
		PlayEmptySound();
		m_flNextPrimaryAttack = gpGlobals->curtime + 0.15f;
		return;
	}

	// Out of ammo?
	if ( m_iClip1 <= 0 )
	{
		Reload();
		if ( m_iClip1 == 0 )
		{
			PlayEmptySound();
			m_flNextPrimaryAttack = gpGlobals->curtime + 0.2f;
		}

		return;
	}

	SendWeaponAnim( ACT_VM_PRIMARYATTACK );

	pPlayer->DoMuzzleFlash();

	// player "shoot" animation
	pPlayer->SetAnimation( PLAYER_ATTACK1 );

    uint16 nItemDefIndex = GetEconItemView()->GetItemIndex();

	// Dispatch the FX right away with full accuracy.
	float flCurAttack = CalculateNextAttackTime( flCycleTime );
	FX_FireBullets( 
		pPlayer->entindex(),
		nItemDefIndex,
		pPlayer->Weapon_ShootPosition(), 
		pPlayer->GetFinalAimAngle(),
		GetCSWeaponID(),
		Primary_Mode,
		CBaseEntity::GetPredictionRandomSeed( SERVER_PLATTIME_RNG ) & 255, // wrap it for network traffic so it's the same between client and server
		GetInaccuracy(),
		GetSpread(),
		GetAccuracyFishtail(),
		flCurAttack,
		SINGLE,
		m_flRecoilIndex );

	// are we firing the last round in the clip?
	if ( m_iClip1 == 1 )
	{
		SetWeaponIdleTime( gpGlobals->curtime + 0.875f );
	}
	else
	{
		m_flPumpTime = gpGlobals->curtime + 0.5f;
		SetWeaponIdleTime( gpGlobals->curtime + 2.5f );
	}

	m_reloadState = 0;

	// update accuracy
	m_fAccuracyPenalty += weaponInfo.GetInaccuracyFire( GetEconItemView(), Primary_Mode );

	// table driven recoil
	Recoil( Primary_Mode );

	++pPlayer->m_iShotsFired;
	m_flRecoilIndex += 1.0f;
	--m_iClip1;
}

bool CWeaponSawedoff::Reload_Impl( void )
{
	CCSPlayer *pPlayer = GetPlayerOwner();
	if ( !pPlayer )
		return false;

	if ( GetReserveAmmoCount( AMMO_POSITION_PRIMARY ) <= 0 || m_iClip1 == GetMaxClip1() )
		return true;

	// don't reload until recoil is done
	if ( m_flNextPrimaryAttack > gpGlobals->curtime )
		return true;
		
	// check to see if we're ready to reload
	if ( m_reloadState == 0 )
	{
		pPlayer->SetAnimation( PLAYER_RELOAD );

		SendWeaponAnim( ACT_SHOTGUN_RELOAD_START );
		m_reloadState = 1;
		pPlayer->m_flNextAttack = gpGlobals->curtime + 0.5f;
		m_flNextPrimaryAttack = gpGlobals->curtime + 0.5f;
		m_flNextSecondaryAttack = gpGlobals->curtime + 0.5f;
		SetWeaponIdleTime( gpGlobals->curtime + 0.5f );

		return true;
	}
	else if ( m_reloadState == 1 )
	{
		if ( m_flTimeWeaponIdle > gpGlobals->curtime )
			return true;
		// was waiting for gun to move to side
		m_reloadState = 2;

		SendWeaponAnim( ACT_VM_RELOAD );
		SetWeaponIdleTime( gpGlobals->curtime + 0.5f );
	}
	else
	{
		// Add them to the clip
		m_iClip1 += 1;
		
		GiveReserveAmmo( AMMO_POSITION_PRIMARY, -1, true );
		m_reloadState = 1;
	}

	return true;
}

void CWeaponSawedoff::WeaponIdle_Impl( void )
{
	CCSPlayer *pPlayer = GetPlayerOwner();
	if ( !pPlayer )
		return;

	if ( m_flPumpTime && m_flPumpTime < gpGlobals->curtime )
	{
		// play pumping sound
		m_flPumpTime = 0.0f;
	}

	if ( m_flTimeWeaponIdle < gpGlobals->curtime )
	{
		if ( m_iClip1 == 0 && m_reloadState == 0 && GetReserveAmmoCount( AMMO_POSITION_PRIMARY ) )
		{
			Reload();
		}
		else if ( m_reloadState != 0 )
		{
			if ( m_iClip1 != GetMaxClip1() && GetReserveAmmoCount( AMMO_POSITION_PRIMARY ) )
			{
				Reload();
			}
			else
			{
				// reload debounce has timed out
				//MIKETODO: shotgun anims
				SendWeaponAnim( ACT_SHOTGUN_RELOAD_FINISH );
				
				// play cocking sound
				m_reloadState = 0;
				SetWeaponIdleTime( gpGlobals->curtime + 1.5f );
			}
		}
		else
		{
			SendWeaponAnim( ACT_VM_IDLE );
		}
	}
}

using namespace ::ks::reflect;

IMPLEMENT_NETWORKCLASS_ALIASED( SensorGrenade, DT_SensorGrenade )

IMPLEMENT_REFLECT_TABLE( CSensorGrenade, DT_SensorGrenade );

IMPLEMENT_REFLECT_PREDMAP( CSensorGrenade );

LINK_ENTITY_TO_CLASS_ALIASED( weapon_tagrenade, SensorGrenade );
PRECACHE_REGISTER( CLIENTGLOBAL, weapon_tagrenade );

class CCSPlayer;

using namespace ::ks::reflect;


IMPLEMENT_NETWORKCLASS_ALIASED( WeaponSG552, DT_WeaponSG552 )

IMPLEMENT_REFLECT_TABLE( CWeaponSG552, DT_WeaponSG552 );

IMPLEMENT_REFLECT_PREDMAP( CWeaponSG552 );

LINK_ENTITY_TO_CLASS_ALIASED( weapon_sg552, WeaponSG552 );
// PRECACHE_REGISTER( CLIENTGLOBAL, weapon_sg552 );

CWeaponSG552::CWeaponSG552()
{
}

void CWeaponSG552::PrimaryAttack_Impl()
{
	CCSPlayer *pPlayer = GetPlayerOwner();
	if ( !pPlayer )
		return;

	bool bZoomed = pPlayer->GetFOV() < pPlayer->GetDefaultFOV();

	float flCycleTime = GetCycleTime();

	if ( bZoomed )
		flCycleTime = 0.135f;

	CSBaseGunFire( flCycleTime, m_weaponMode );
}

using namespace ::ks::reflect;

IMPLEMENT_NETWORKCLASS_ALIASED( SmokeGrenade, DT_SmokeGrenade )

IMPLEMENT_REFLECT_TABLE( CSmokeGrenade, DT_SmokeGrenade );

IMPLEMENT_REFLECT_PREDMAP( CSmokeGrenade );

LINK_ENTITY_TO_CLASS_ALIASED( weapon_smokegrenade, SmokeGrenade );
PRECACHE_REGISTER( CLIENTGLOBAL, weapon_smokegrenade );

using namespace ::ks::reflect;

inline constexpr const char *TASER_BIRTHDAY_PARTICLES = "weapon_confetti";
inline constexpr const char *TASER_BIRTHDAY_SOUND = "Weapon_PartyHorn.Single";


IMPLEMENT_NETWORKCLASS_ALIASED( WeaponTaser, DT_WeaponTaser )

IMPLEMENT_REFLECT_TABLE( CWeaponTaser, DT_WeaponTaser );

IMPLEMENT_REFLECT_PREDMAP( CWeaponTaser );

LINK_ENTITY_TO_CLASS_ALIASED( weapon_taser, WeaponTaser );
// PRECACHE_REGISTER( CLIENTGLOBAL, weapon_taser );

CWeaponTaser::CWeaponTaser() :
	m_fFireTime(0.0f)
{
}

void CWeaponTaser::Precache_Impl()
{
	BaseClass::Precache_Impl();

	PrecacheParticleSystem( TASER_BIRTHDAY_PARTICLES );
	PrecacheScriptSound( TASER_BIRTHDAY_SOUND );
}

void CWeaponTaser::PrimaryAttack_Impl( void )
{
	if ( !CSBaseGunFire( GetCycleTime(), Primary_Mode ) )
		return;

	m_fFireTime = gpGlobals->curtime;

	if ( CSGameRules() && CSGameRules()->IsCSGOBirthday() )
	{
		//CPASAttenuationFilter filter( this, params.soundlevel );
		//EmitSound( filter, entindex(), TASER_BIRTHDAY_SOUND, &GetLocalOrigin(), 0.0f );

		CPASAttenuationFilter filter( this );
		filter.UsePredictionRules();
		EmitSound( filter, entindex(), TASER_BIRTHDAY_SOUND );
	}
}

const char* CWeaponTaser::GetMuzzleFlashEffectName_1stPerson_Impl( void )
{
	if ( CSGameRules() && CSGameRules()->IsCSGOBirthday() )
	{
		return TASER_BIRTHDAY_PARTICLES;
	}
	else
	{
		return GetCSWpnData().GetMuzzleFlashEffectName_1stPerson( GetEconItemView() );
	}
}

const char* CWeaponTaser::GetMuzzleFlashEffectName_3rdPerson_Impl( void )
{
	if ( CSGameRules() && CSGameRules()->IsCSGOBirthday() )
	{
		return TASER_BIRTHDAY_PARTICLES;
	}
	else
	{
		return GetCSWpnData().GetMuzzleFlashEffectName_3rdPerson( GetEconItemView() );
	}
}



class CCSWeaponInfo;
class CBaseEntity;
class CCSPlayer;
class CWeaponCSBase;

using namespace ::ks::reflect;


IMPLEMENT_NETWORKCLASS_ALIASED( WeaponXM1014, DT_WeaponXM1014 )

IMPLEMENT_REFLECT_TABLE( CWeaponXM1014, DT_WeaponXM1014 );

IMPLEMENT_REFLECT_PREDMAP( CWeaponXM1014 );

LINK_ENTITY_TO_CLASS_ALIASED( weapon_xm1014, WeaponXM1014 );
// PRECACHE_REGISTER( CLIENTGLOBAL, weapon_xm1014 );

CWeaponXM1014::CWeaponXM1014( void )
{
	m_flPumpTime = 0;
	m_reloadState = 0;
}

void CWeaponXM1014::PrimaryAttack_Impl( void )
{
	CCSPlayer *pPlayer = GetPlayerOwner();
	if ( !pPlayer )
		return;

	const CCSWeaponInfo& weaponInfo = GetCSWpnData();

	float flCycleTime = GetCycleTime();

	// don't fire underwater
	if ( pPlayer->GetWaterLevel() == WL_Eyes )
	{
		PlayEmptySound();
		m_flNextPrimaryAttack = gpGlobals->curtime + 0.15f;
		return;
	}

	if ( m_iClip1 <= 0 )
	{
		Reload();
		
		if ( m_iClip1 == 0 )
		{
			PlayEmptySound();
			m_flNextPrimaryAttack = gpGlobals->curtime + 0.25f;
		}

		return;
	}

	 SendWeaponAnim( ACT_VM_PRIMARYATTACK );
	 
	//pPlayer->m_iWeaponVolume = LOUD_GUN_VOLUME;
	//pPlayer->m_iWeaponFlash = BRIGHT_GUN_FLASH;

	pPlayer->DoMuzzleFlash();

	// player "shoot" animation
	pPlayer->SetAnimation( PLAYER_ATTACK1 );

    uint16 nItemDefIndex = GetEconItemView()->GetItemIndex();

	// Dispatch the FX right away with full accuracy.
	float flCurAttack = CalculateNextAttackTime( flCycleTime );
	FX_FireBullets( 
		pPlayer->entindex(),
		nItemDefIndex,
		pPlayer->Weapon_ShootPosition(), 
		pPlayer->GetFinalAimAngle(),
		GetCSWeaponID(),
		Primary_Mode,
		CBaseEntity::GetPredictionRandomSeed( SERVER_PLATTIME_RNG ) & 255, // wrap it for network traffic so it's the same between client and server
		GetInaccuracy(),
		GetSpread(), // flSpread
		GetAccuracyFishtail(),
		flCurAttack,
		SINGLE,
		m_flRecoilIndex );

	// are we firing the last round in the clip?
	if ( m_iClip1 == 1 )
	{
		SetWeaponIdleTime( gpGlobals->curtime + 0.25f );
	}
	else
	{
		m_flPumpTime = gpGlobals->curtime + 0.5f;
		SetWeaponIdleTime( gpGlobals->curtime + 2.5f );
	}
		
	m_reloadState = 0;

	// update accuracy
	m_fAccuracyPenalty += weaponInfo.GetInaccuracyFire( GetEconItemView(), Primary_Mode );

	// table driven recoil
	Recoil( Primary_Mode );

	++pPlayer->m_iShotsFired;
	m_flRecoilIndex += 1.0f;
	--m_iClip1;
}

bool CWeaponXM1014::Reload_Impl( void )
{
	CCSPlayer *pPlayer = GetPlayerOwner();
	if ( !pPlayer )
		return false;

	if ( GetReserveAmmoCount( AMMO_POSITION_PRIMARY ) <= 0 || m_iClip1 == GetMaxClip1() )
		return true;

	// don't reload until recoil is done
	if ( m_flNextPrimaryAttack > gpGlobals->curtime )
		return true;
	
	//MIKETODO: shotgun reloading (wait until we get content)
	
	// check to see if we're ready to reload
	if ( m_reloadState == 0 )
	{
		pPlayer->SetAnimation( PLAYER_RELOAD );

		SendWeaponAnim( ACT_SHOTGUN_RELOAD_START );
		m_reloadState = 1;
		pPlayer->m_flNextAttack = gpGlobals->curtime + 0.5f;
		SetWeaponIdleTime( gpGlobals->curtime + 0.5f );
		m_flNextPrimaryAttack = gpGlobals->curtime + 0.5f;
		m_flNextSecondaryAttack = gpGlobals->curtime + 0.5f;

		return true;
	}
	else if ( m_reloadState == 1 )
	{
		if ( m_flTimeWeaponIdle > gpGlobals->curtime )
			return true;
		// was waiting for gun to move to side
		m_reloadState = 2;

		SendWeaponAnim( ACT_VM_RELOAD );
		SetWeaponIdleTime( gpGlobals->curtime + 0.5f );
	}
	else
	{
		// Add them to the clip
		m_iClip1 += 1;
		
		GiveReserveAmmo( AMMO_POSITION_PRIMARY, -1, true );
		m_reloadState = 1;
	}
	
	return true;
}

void CWeaponXM1014::WeaponIdle_Impl( void )
{
	CCSPlayer *pPlayer = GetPlayerOwner();
	if ( !pPlayer )
		return;

	if ( m_flPumpTime && m_flPumpTime < gpGlobals->curtime )
	{
		// play pumping sound
		m_flPumpTime = 0;
	}

	if ( m_flTimeWeaponIdle < gpGlobals->curtime )
	{
		if ( m_iClip1 == 0 && m_reloadState == 0 && GetReserveAmmoCount( AMMO_POSITION_PRIMARY ) )
		{
			Reload();
		}
		else if ( m_reloadState != 0 )
		{
			if ( m_iClip1 != GetMaxClip1() && GetReserveAmmoCount( AMMO_POSITION_PRIMARY ) )
			{
				Reload();
			}
			else
			{
				// reload debounce has timed out
				//MIKETODO: shotgun anims
				SendWeaponAnim( ACT_SHOTGUN_RELOAD_FINISH );
				
				// play cocking sound
				m_reloadState = 0;
				SetWeaponIdleTime( gpGlobals->curtime + 1.5f );
			}
		}
		else
		{
			SendWeaponAnim( ACT_VM_IDLE );
		}
	}
}
