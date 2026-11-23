// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

// Purpose: the CBasePlayer methods that CCSPlayer refines, dispatched over EntityKinds like the other
// former virtuals of the entities.

module;
#include "eiface.h"
#include "networkvar.h"
#include "responserules/response_types.h"
#include "server_class.h"
#include "studio.h"
#include "vphysics_interface.h"
#include "../ai_criteria.h"
#include "../reflect_sendtable.h"
#include "../util.h"
#include "igameevents.h"
#include "platforminputdevice.h"
#include "reflect.h"
#include "usermessages_schema.h"
#include "../reflect_datamap.h"
module ks.server;

import std;
import std.compat;
import ks.core.basetypes;
import ks.core.random;
import ks.game.cstrike15.cs_player_rank_shared;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.vector;
import ks.platform;
import ks.tier1.convar;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import ks.tier1.reflect_wirevar;
import ks.tier1.registry;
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
import :sharedvar;
import :sound;
import :reflect_fields;
import :cstrike15.bot.bot;
import :cstrike15.bot.cs_bot;
import :cstrike15.weapons;
import :cstrike15.gamerules;
import :cstrike15.nav;
import :cstrike15.player;
import :cstrike15.stats;
import :cstrike15.hostage.cs_simple_hostage;
import :phys_objects;
import ks.game.shareddefs;
import :econ.econ_item_schema_minimal;
import :functors;
import ks.game.gamemovement;
import ks.game.mapentities_shared;
import :entity_kinds;

void CBasePlayer::CreateViewModel( int viewmodelindex )
{
	EntityKinds::dispatch< ^^CBasePlayer::CreateViewModel_Impl >( this, m_kind, viewmodelindex );
}

void CBasePlayer::SetupVisibility( CBaseEntity *pViewEntity, unsigned char *pvs, int pvssize )
{
	EntityKinds::dispatch< ^^CBasePlayer::SetupVisibility_Impl >( this, m_kind, pViewEntity, pvs, pvssize );
}

bool CBasePlayer::ShouldCheckOcclusion( CBasePlayer *pOtherPlayer )
{
	return EntityKinds::dispatch< ^^CBasePlayer::ShouldCheckOcclusion_Impl >( this, m_kind, pOtherPlayer );
}

bool CBasePlayer::WantsLagCompensationOnEntity( const CBaseEntity *entity, const CUserCmd *pCmd, const std::bitset<MAX_EDICTS> *pEntityTransmitBits ) const
{
	return EntityKinds::dispatch< ^^CBasePlayer::WantsLagCompensationOnEntity_Impl >( this, m_kind, entity, pCmd, pEntityTransmitBits );
}

void CBasePlayer::PostSpawnPointSelection(  )
{
	EntityKinds::dispatch< ^^CBasePlayer::PostSpawnPointSelection_Impl >( this, m_kind );
}

void CBasePlayer::InitialSpawn(  )
{
	EntityKinds::dispatch< ^^CBasePlayer::InitialSpawn_Impl >( this, m_kind );
}

void CBasePlayer::InitHUD(  )
{
	EntityKinds::dispatch< ^^CBasePlayer::InitHUD_Impl >( this, m_kind );
}

void CBasePlayer::ShowViewPortPanel( const char * name, bool bShow, KeyValues *data )
{
	EntityKinds::dispatch< ^^CBasePlayer::ShowViewPortPanel_Impl >( this, m_kind, name, bShow, data );
}

void CBasePlayer::PlayerDeathThink(  )
{
	EntityKinds::dispatch< ^^CBasePlayer::PlayerDeathThink_Impl >( this, m_kind );
}

void CBasePlayer::PlayerForceTeamThink(  )
{
	EntityKinds::dispatch< ^^CBasePlayer::PlayerForceTeamThink_Impl >( this, m_kind );
}


void CBasePlayer::PreThink(  )
{
	EntityKinds::dispatch< ^^CBasePlayer::PreThink_Impl >( this, m_kind );
}

void CBasePlayer::PostThink(  )
{
	EntityKinds::dispatch< ^^CBasePlayer::PostThink_Impl >( this, m_kind );
}

void CBasePlayer::OnSwitchWeapons( CBaseCombatWeapon* pWeapon )
{
	EntityKinds::dispatch< ^^CBasePlayer::OnSwitchWeapons_Impl >( this, m_kind, pWeapon );
}

void CBasePlayer::OnDamagedByExplosion( const CTakeDamageInfo &info )
{
	EntityKinds::dispatch< ^^CBasePlayer::OnDamagedByExplosion_Impl >( this, m_kind, info );
}

bool CBasePlayer::CanKickFromTeam( int kickTeam )
{
	return EntityKinds::dispatch< ^^CBasePlayer::CanKickFromTeam_Impl >( this, m_kind, kickTeam );
}




void CBasePlayer::RemoveAllItems( bool removeSuit )
{
	EntityKinds::dispatch< ^^CBasePlayer::RemoveAllItems_Impl >( this, m_kind, removeSuit );
}

void CBasePlayer::UpdateClientData(  )
{
	EntityKinds::dispatch< ^^CBasePlayer::UpdateClientData_Impl >( this, m_kind );
}

int CBasePlayer::FlashlightIsOn(  )
{
	return EntityKinds::dispatch< ^^CBasePlayer::FlashlightIsOn_Impl >( this, m_kind );
}

bool CBasePlayer::FlashlightTurnOn( bool playSound )
{
	return EntityKinds::dispatch< ^^CBasePlayer::FlashlightTurnOn_Impl >( this, m_kind, playSound );
}

void CBasePlayer::FlashlightTurnOff( bool playSound )
{
	EntityKinds::dispatch< ^^CBasePlayer::FlashlightTurnOff_Impl >( this, m_kind, playSound );
}

void CBasePlayer::UpdateStepSound( surfacedata_t *psurface, const Vector &vecOrigin, const Vector &vecVelocity )
{
	EntityKinds::dispatch< ^^CBasePlayer::UpdateStepSound_Impl >( this, m_kind, psurface, vecOrigin, vecVelocity );
}

void CBasePlayer::PlayStepSound( Vector &vecOrigin, surfacedata_t *psurface, float fvol, bool force )
{
	EntityKinds::dispatch< ^^CBasePlayer::PlayStepSound_Impl >( this, m_kind, vecOrigin, psurface, fvol, force );
}

void CBasePlayer::DeathSound( const CTakeDamageInfo &info )
{
	EntityKinds::dispatch< ^^CBasePlayer::DeathSound_Impl >( this, m_kind, info );
}

void CBasePlayer::SetAnimation( PLAYER_ANIM playerAnim )
{
	EntityKinds::dispatch< ^^CBasePlayer::SetAnimation_Impl >( this, m_kind, playerAnim );
}

void CBasePlayer::ImpulseCommands(  )
{
	EntityKinds::dispatch< ^^CBasePlayer::ImpulseCommands_Impl >( this, m_kind );
}

void CBasePlayer::CheatImpulseCommands( int iImpulse )
{
	EntityKinds::dispatch< ^^CBasePlayer::CheatImpulseCommands_Impl >( this, m_kind, iImpulse );
}

bool CBasePlayer::StartObserverMode( int mode )
{
	return EntityKinds::dispatch< ^^CBasePlayer::StartObserverMode_Impl >( this, m_kind, mode );
}

bool CBasePlayer::SetObserverTarget( CBaseEntity * target )
{
	return EntityKinds::dispatch< ^^CBasePlayer::SetObserverTarget_Impl >( this, m_kind, target );
}

void CBasePlayer::ObserverUse( bool bIsPressed )
{
	EntityKinds::dispatch< ^^CBasePlayer::ObserverUse_Impl >( this, m_kind, bIsPressed );
}

CBaseEntity		* CBasePlayer::FindNextObserverTarget( bool bReverse )
{
	return EntityKinds::dispatch< ^^CBasePlayer::FindNextObserverTarget_Impl >( this, m_kind, bReverse );
}

int CBasePlayer::GetNextObserverSearchStartPoint( bool bReverse )
{
	return EntityKinds::dispatch< ^^CBasePlayer::GetNextObserverSearchStartPoint_Impl >( this, m_kind, bReverse );
}

bool CBasePlayer::IsValidObserverTarget( CBaseEntity * target )
{
	return EntityKinds::dispatch< ^^CBasePlayer::IsValidObserverTarget_Impl >( this, m_kind, target );
}

void CBasePlayer::CheckObserverSettings(  )
{
	EntityKinds::dispatch< ^^CBasePlayer::CheckObserverSettings_Impl >( this, m_kind );
}

void CBasePlayer::ValidateCurrentObserverTarget(  )
{
	EntityKinds::dispatch< ^^CBasePlayer::ValidateCurrentObserverTarget_Impl >( this, m_kind );
}

void CBasePlayer::AttemptToExitFreezeCam(  )
{
	EntityKinds::dispatch< ^^CBasePlayer::AttemptToExitFreezeCam_Impl >( this, m_kind );
}

bool CBasePlayer::StartReplayMode( float fDelay, float fDuration, int iEntity )
{
	return EntityKinds::dispatch< ^^CBasePlayer::StartReplayMode_Impl >( this, m_kind, fDelay, fDuration, iEntity );
}

void CBasePlayer::StopReplayMode(  )
{
	EntityKinds::dispatch< ^^CBasePlayer::StopReplayMode_Impl >( this, m_kind );
}

CBaseEntity		* CBasePlayer::EntSelectSpawnPoint(  )
{
	return EntityKinds::dispatch< ^^CBasePlayer::EntSelectSpawnPoint_Impl >( this, m_kind );
}

void CBasePlayer::ItemPostFrame(  )
{
	EntityKinds::dispatch< ^^CBasePlayer::ItemPostFrame_Impl >( this, m_kind );
}

CBaseEntity		* CBasePlayer::GiveNamedItem( const char *pchName, int iSubType, CEconItemView *pScriptItem, bool bForce )
{
	return EntityKinds::dispatch< ^^CBasePlayer::GiveNamedItem_Impl >( this, m_kind, pchName, iSubType, pScriptItem, bForce );
}

void CBasePlayer::PlayUseDenySound(  )
{
	EntityKinds::dispatch< ^^CBasePlayer::PlayUseDenySound_Impl >( this, m_kind );
}

CBaseEntity		* CBasePlayer::FindUseEntity(  )
{
	return EntityKinds::dispatch< ^^CBasePlayer::FindUseEntity_Impl >( this, m_kind );
}

bool CBasePlayer::IsUseableEntity( CBaseEntity *pEntity, unsigned int requiredCaps )
{
	return EntityKinds::dispatch< ^^CBasePlayer::IsUseableEntity_Impl >( this, m_kind, pEntity, requiredCaps );
}


void CBasePlayer::PlayerRunCommand( CUserCmd *ucmd, IMoveHelper *moveHelper )
{
	EntityKinds::dispatch< ^^CBasePlayer::PlayerRunCommand_Impl >( this, m_kind, ucmd, moveHelper );
}

bool CBasePlayer::CanHearAndReadChatFrom( CBasePlayer *pPlayer )
{
	return EntityKinds::dispatch_overload< ^^CBasePlayer, "CanHearAndReadChatFrom", bool( CBasePlayer * ) >( this, m_kind, pPlayer );
}

void CBasePlayer::ModifyOrAppendPlayerCriteria( AI_CriteriaSet& set )
{
	EntityKinds::dispatch< ^^CBasePlayer::ModifyOrAppendPlayerCriteria_Impl >( this, m_kind, set );
}

QAngle CBasePlayer::GetAimPunchAngle(  )
{
	return EntityKinds::dispatch< ^^CBasePlayer::GetAimPunchAngle_Impl >( this, m_kind );
}


void CBasePlayer::CreateRagdollEntity(  )
{
	EntityKinds::dispatch< ^^CBasePlayer::CreateRagdollEntity_Impl >( this, m_kind );
}

void CBasePlayer::InitVCollision( const Vector &vecAbsOrigin, const Vector &vecAbsVelocity )
{
	EntityKinds::dispatch< ^^CBasePlayer::InitVCollision_Impl >( this, m_kind, vecAbsOrigin, vecAbsVelocity );
}


void CBasePlayer::IncrementFragCount( int nCount, int nHeadshots )
{
	EntityKinds::dispatch< ^^CBasePlayer::IncrementFragCount_Impl >( this, m_kind, nCount, nHeadshots );
}

void CBasePlayer::IncrementAssistsCount( int nCount )
{
	EntityKinds::dispatch< ^^CBasePlayer::IncrementAssistsCount_Impl >( this, m_kind, nCount );
}

void CBasePlayer::IncrementDeathCount( int nCount )
{
	EntityKinds::dispatch< ^^CBasePlayer::IncrementDeathCount_Impl >( this, m_kind, nCount );
}

float CBasePlayer::GetPlayerMaxSpeed(  )
{
	return EntityKinds::dispatch< ^^CBasePlayer::GetPlayerMaxSpeed_Impl >( this, m_kind );
}

void CBasePlayer::CommitSuicide( bool bExplode, bool bForce )
{
	EntityKinds::dispatch_overload< ^^CBasePlayer, "CommitSuicide", void( bool, bool ) >( this, m_kind, bExplode, bForce );
}

void CBasePlayer::CommitSuicide( const Vector &vecForce, bool bExplode, bool bForce )
{
	EntityKinds::dispatch_overload< ^^CBasePlayer, "CommitSuicide", void( const Vector &, bool, bool ) >( this, m_kind, vecForce, bExplode, bForce );
}

int CBasePlayer::SpawnArmorValue(  ) const
{
	return EntityKinds::dispatch< ^^CBasePlayer::SpawnArmorValue_Impl >( this, m_kind );
}

