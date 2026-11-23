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

// TE_RadioIcon is defined in point.cpp; the declaration lived in the first part of
// the old cs_player.cpp, so the combat TU carries its own copy.
void TE_RadioIcon( IRecipientFilter& filter, float delay, CBaseEntity *pPlayer );

class CBombShieldTraceEnum
{
public:
	CBombShieldTraceEnum( Ray_t *pRay ) : m_pRay(pRay), m_bHitBombBlocker(false)
	{
	}

	bool EnumEntity( IHandleEntity *pHandleEntity )
	{
		contract_assert( pHandleEntity );

		trace_t tr;
		enginetrace->ClipRayToEntity( *m_pRay, MASK_ALL, pHandleEntity, &tr );

		if (( tr.fraction < 1.0f ) || (tr.startsolid) || (tr.allsolid))
		{
			if ( !V_strcmp( tr.surface.name, "TOOLS/TOOLSBLOCKBOMB" ) )
			{
				m_bHitBombBlocker = true;
				return false;
			}
		}

		return true;
	}

	bool HitBombBlocker( void ) { return m_bHitBombBlocker; }

private:
	Ray_t	*m_pRay;
	bool m_bHitBombBlocker;
};

CCSPlayer::ITakeDamageListener::ITakeDamageListener( Callback callback ) : m_callback( callback )
{
	s_arrTakeDamageListeners.push_back( this );
}
CCSPlayer::ITakeDamageListener::~ITakeDamageListener()
{
	( ks::erase_first( s_arrTakeDamageListeners, this ) );
}

int CCSPlayer::OnTakeDamage_Impl( const CTakeDamageInfo &inputInfo )
{
	CTakeDamageInfo info = inputInfo;
	for ( int idxTDL = (int)std::ssize( s_arrTakeDamageListeners ) - 1; idxTDL >= 0; idxTDL-- )
	{
		s_arrTakeDamageListeners[idxTDL]->OnTakeDamageListenerCallback( this, info );
	}

	if ( m_bGunGameImmunity )
	{
		// No damage if immune
		return 0;
	}

	CBaseEntity *pInflictor = info.GetInflictor();

	if ( !pInflictor )
		return 0;

	if ( GetMoveType() == MOVETYPE_NOCLIP || GetMoveType() == MOVETYPE_OBSERVER )
		return 0;

	//if this is C4 bomb damage, make sure it didn't pass through any bomb blockers to reach this player.
	CPlantedC4 *pInflictorC4 = entity_cast<CPlantedC4>( pInflictor );
	if ( pInflictorC4 )
	{
		Ray_t ray;
		ray.Init( pInflictorC4->GetAbsOrigin(), GetAbsOrigin() );

		CBombShieldTraceEnum bombShieldTrace( &ray );
		enginetrace->EnumerateEntities( ray, true, &bombShieldTrace );

		if ( bombShieldTrace.HitBombBlocker() )
		{
			return 0;
		}
	}

	// Because explosions and fire damage don't do raytracing, but rather lookup entities in volume,
	// we need to set damage hitgroup to generic to make sure previous bullet damage hitgroup is not
	// carried over. Only bullets do raytracing so force it here!
	if ( ( info.GetDamageType() & DMG_BULLET ) == 0 )
		m_LastHitGroup = HITGROUP_GENERIC;

	float flArmorBonus = 0.5f;
	float flArmorRatio = 0.5f;
	float flDamage = info.GetDamage();

	bool bFriendlyFireEnabled = CSGameRules()->IsFriendlyFireOn();

	m_LastDamageType = info.GetDamageType();

	CSGameRules()->PlayerTookDamage(this, info );

	CCSPlayer *pAttacker = ToCSPlayer(info.GetAttacker() );

	// determine some useful info about the source of this damage
	bool bDamageIsFromTeammate = pAttacker && ( pAttacker != this ) && IsOtherSameTeam( pAttacker->GetTeamNumber() ) && !IsOtherEnemy( pAttacker );

	if ( (!bFriendlyFireEnabled && bDamageIsFromTeammate) || ( bDamageIsFromTeammate && CSGameRules()->IsFreezePeriod() ) )
	{
		// when FF is off and that damage is from a teammate (not yourself ) never do damage
		// this FF setting should be consistent and the behavior should match player expectations (no middle ground ) [mtw]
		return 0;
	}

	bool bDamageIsFromSelf = (pAttacker == this );
	bool bDamageIsFromGunfire = !!(info.GetDamageType() & DMG_BULLET ); //  check the damage type [mtw]
	bool bDamageIsFromGrenade = pInflictor && !!(info.GetDamageType() & DMG_BLAST ) && entity_cast<CHEGrenadeProjectile>( pInflictor ) != nullptr;
	bool bDamageIsFromFire = !!(info.GetDamageType() & DMG_BURN ); //  check the damage type [mtw]
	bool bDamageIsFromOpponent = pAttacker != nullptr && IsOtherEnemy( pAttacker );

	// Check "Goose Chase" achievement
	if ( m_bIsDefusing && ( m_gooseChaseStep == GC_NONE ) && bDamageIsFromOpponent && pAttacker )
	{
		CTeam *pAttackerTeam = GetGlobalTeam( pAttacker->GetTeamNumber() );
		if ( pAttackerTeam )
		{
			// count enemies
			int livingEnemies = 0;

			for ( int iPlayer=0; iPlayer < pAttackerTeam->GetNumPlayers(); iPlayer++ )
			{
				CCSPlayer *pPlayer = ToCSPlayer( pAttackerTeam->GetPlayer( iPlayer ) );
				contract_assert( pPlayer );
				if ( !pPlayer )
					continue;

				contract_assert( pPlayer->GetTeamNumber() == pAttackerTeam->GetTeamNumber() );

				if ( pPlayer->m_lifeState == LIFE_ALIVE )
				{
					livingEnemies++;
				}
			}

			//Must be last enemy alive;
			if (livingEnemies == 1 )
			{
				m_gooseChaseStep = GC_SHOT_DURING_DEFUSE;
				m_pGooseChaseDistractingPlayer = pAttacker;
			}
		}
	}

	// score penalty for damage to teammates, regardless of whether it is actually applied
	if ( bDamageIsFromTeammate || bDamageIsFromSelf )
	{
		CSGameRules()->ScoreFriendlyFire( pAttacker, flDamage );
	}

	// warn about team attacks
	// ignoring the FF check so both players are notified that they hit their teammate [mtw]
	// don't do this when a player is hurt by a molotov [mtw]
	if ( bDamageIsFromTeammate && !bDamageIsFromFire && pAttacker )
	{
		if ( !(pAttacker->m_iDisplayHistoryBits & DHF_FRIEND_INJURED ) )
		{
			ClientPrint( pAttacker, HUD_PRINTCENTER, "#Hint_try_not_to_injure_teammates" );

			pAttacker->m_iDisplayHistoryBits |= DHF_FRIEND_INJURED;
		}

		// [Jason] Change the constant time interval to be a convar instead (was 1.0f before )
		if ( (pAttacker->m_flLastAttackedTeammate + CS_WarnFriendlyDamageInterval.GetInt() ) < gpGlobals->curtime )
		{
			pAttacker->m_flLastAttackedTeammate = gpGlobals->curtime;

			// tell the rest of this player's team
			for ( int i=1; i<=gpGlobals->maxClients; ++i )
			{
				CBasePlayer *pPlayer = UTIL_PlayerByIndex( i );
				if ( pPlayer && IsOtherSameTeam( pPlayer->GetTeamNumber() ) && !IsOtherEnemy( pPlayer->entindex() ) )
				{
					ClientPrint( pPlayer, HUD_PRINTTALK, "#Cstrike_TitlesTXT_Game_teammate_attack", CFmtStr( "#ENTNAME[%d]%s", pAttacker->entindex(), pAttacker->GetPlayerName() ) );
				}
			}
		}
	}

	float fFriendlyFireDamageReductionRatio = 1.0f;

	// if a player damages them self with a grenade, scale by the convar
	if ( bDamageIsFromSelf && bDamageIsFromGrenade )
	{
		fFriendlyFireDamageReductionRatio = ff_damage_reduction_grenade_self.GetFloat();
	}
	else if ( bDamageIsFromTeammate )
	{
		// reduce all other FF damage per convar settings
		if ( bDamageIsFromGunfire )
		{
			fFriendlyFireDamageReductionRatio = ff_damage_reduction_bullets.GetFloat();
		}
		else if ( bDamageIsFromGrenade )
		{
			fFriendlyFireDamageReductionRatio = ff_damage_reduction_grenade.GetFloat();
		}
		else
		{
			fFriendlyFireDamageReductionRatio = ff_damage_reduction_other.GetFloat();
		}

		if ( CSGameRules() && CSGameRules()->IsWarmupPeriod() )
			fFriendlyFireDamageReductionRatio = 0;

	}

	flDamage *= fFriendlyFireDamageReductionRatio;

	float fHeavyArmorDamageReductionRatio = 0.85f;
	if ( CSGameRules() && CSGameRules()->IsPlayingCooperativeGametype() && IsBot() )
		fHeavyArmorDamageReductionRatio = 0.35f;

	if ( HasHeavyArmor() )
		flDamage *= fHeavyArmorDamageReductionRatio;

	// TODO[pmf]: we should be able to replace all this below with pWeapon = info.GetWeapon()
	const CCSWeaponInfo* pFlinchInfoSource = nullptr;
	CCSPlayer *pInflictorPlayer = ToCSPlayer( info.GetInflictor() );
	CWeaponCSBase *pInflictorWeapon = nullptr;

	if ( pInflictorPlayer )
	{
		pInflictorWeapon = pInflictorPlayer->GetActiveCSWeapon();

		if ( pInflictorWeapon )
		{
			pFlinchInfoSource = &pInflictorWeapon->GetCSWpnData();
		}
	}

	CBaseCSGrenadeProjectile* pGrenade = entity_cast<CBaseCSGrenadeProjectile>( pInflictor );
	if ( !pFlinchInfoSource	 )
	{
		if ( pGrenade )
		{
			pFlinchInfoSource = pGrenade->m_pWeaponInfo;
		}
	}

	// special case for inferno (caused by molotov projectiles )
	if ( !pFlinchInfoSource	 )
	{
		if ( pInflictor->ClassMatches( "inferno" ) )
		{
			pFlinchInfoSource = GetWeaponInfo( WEAPON_MOLOTOV );
		}
	}

	if ( pAttacker )
	{
		// [paquin. forest] if  this is blast damage, and we haven't opted out with a cvar,
		// we need to get the armor ratio out of the inflictor

		if( info.GetDamageType() & DMG_BURN )
		{
			// (DDK ) Ideally we'd use the info's weapon information instead of damage type, but this field appears to be unused and not available when passing this thru
			pAttacker->AddBurnDamageDelt( entindex() );
		}

		if ( info.GetDamageType() & DMG_BLAST )
		{
			// [paquin] if we know this is a grenade, use it's armor ratio, otherwise
			// use the he grenade armor ratio

			const CCSWeaponInfo* pWeaponInfo;

			if ( pGrenade && pGrenade->m_pWeaponInfo )
			{
				pWeaponInfo = pGrenade->m_pWeaponInfo;
			}
			else
			{
				pWeaponInfo = GetWeaponInfo( WEAPON_HEGRENADE );
			}

			if ( pWeaponInfo )
			{
				flArmorRatio *= pWeaponInfo->GetArmorRatio( pInflictorWeapon ? pInflictorWeapon->GetEconItemView() : nullptr );
			}
		}
		else
		{
			const CCSWeaponInfo* pWeaponInfo = GetWeaponInfoFromDamageInfo(info);
			if ( pWeaponInfo )
			{
				flArmorRatio *= pWeaponInfo->GetArmorRatio( pInflictorWeapon ? pInflictorWeapon->GetEconItemView() : nullptr );

				if ( info.GetDamageType() & DMG_BULLET && bDamageIsFromOpponent )
				{
					CCS_GameStats.Event_ShotHit( pAttacker, info );	// [pmf] Should this be done AFTER damage reduction?
				}
			}
		}
	}

	float fDamageToHealth = flDamage;
	float fDamageToArmor = 0;
	float fHeavyArmorBonus = 1.0f;

	if ( HasHeavyArmor() )
	{
		flArmorRatio *= 0.5f;
		flArmorBonus = 0.33f;
		fHeavyArmorBonus = 0.33f;
	}

	// Deal with Armour
	bool bDamageTypeAppliesToArmor = ( info.GetDamageType() == DMG_GENERIC ) ||
		( info.GetDamageType() & (DMG_BULLET | DMG_BLAST | DMG_CLUB | DMG_SLASH) );
	if ( bDamageTypeAppliesToArmor && ArmorValue() && IsArmored( m_LastHitGroup ) )
	{
		fDamageToHealth = flDamage * flArmorRatio;
		fDamageToArmor = (flDamage - fDamageToHealth ) * (flArmorBonus * fHeavyArmorBonus);

		int armorValue = ArmorValue();

		// Does this use more armor than we have?
		if (fDamageToArmor > armorValue )
		{
			fDamageToHealth = flDamage - armorValue / flArmorBonus;
			fDamageToArmor = armorValue;
			armorValue = 0;
		}
		else
		{

			if ( fDamageToArmor < 0 )
					fDamageToArmor = 1;

			armorValue -= fDamageToArmor;
		}
		m_lastDamageArmor = (int )fDamageToArmor;
		SetArmorValue(armorValue );

		// [tj] Handle headshot-surviving achievement
		if ( ( m_LastHitGroup == HITGROUP_HEAD ) && bDamageIsFromGunfire )
		{
			if ( flDamage > GetHealth() && fDamageToHealth < GetHealth() )
			{
				m_bSurvivedHeadshotDueToHelmet = true;
			}
		}

		flDamage = fDamageToHealth;

		info.SetDamage( flDamage );

		if ( ArmorValue() <= 0.0 )
		{
			m_bHasHelmet = false;
			m_bHasHeavyArmor = false;
		}

		if( !(info.GetDamageType() & DMG_FALL ) && !(info.GetDamageType() & DMG_BURN ) && !(info.GetDamageType() & DMG_BLAST ) )
		{

			Pain( pAttacker, true /*has armor*/, info.GetDamageType() );
		}
	}
	else
	{
		m_lastDamageArmor = 0;
		if( !(info.GetDamageType() & DMG_FALL ) )
			Pain( pAttacker, false /*no armor*/, info.GetDamageType() );
	}

	CEconItemView *pItem = nullptr;

	if ( pInflictorWeapon != nullptr || ( pGrenade && fDamageToHealth > 0 ) )
	{
		if ( !pGrenade )
			pItem = pInflictorWeapon->GetEconItemView();

		// The word "flinch" actually means "tagging" here which reduces your movement velocity
		int nKnifeSpeed = 250;
		float fFlinchModifier = 1.0;// ShouldDoLargeFlinch( info, m_LastHitGroup ) ? pFlinchInfoSource->GetFlinchVelocityModifierLarge( pInflictorWeapon->GetEconItemView() ) : pFlinchInfoSource->GetFlinchVelocityModifierSmall( pInflictorWeapon->GetEconItemView() );

		float flFlinchModLarge = pFlinchInfoSource->GetFlinchVelocityModifierLarge( pItem );
		float flFlinchModSmall = pFlinchInfoSource->GetFlinchVelocityModifierSmall( pItem );

		// if grenade, scale by the damage
		if ( pGrenade )
		{
			float flScale = 1.0f - ( fDamageToHealth / 40.0f );
			flFlinchModLarge += ( flScale * 1.05 );
			flFlinchModLarge = std::min( 1.5f, flFlinchModLarge );
		}

		// apply the minimum large flinch amount on the first hit and on subsequent hits,
		// apply a portion of the small amount - less as we apply more
		m_flFlinchStack = std::min( m_flFlinchStack, std::min( flFlinchModLarge, flFlinchModLarge - ( 1.0f - m_flFlinchStack ) * flFlinchModSmall ) );

		// don't modify m_flFlinchStack, keep it raw because it will decay in Think
		fFlinchModifier = m_flFlinchStack;

		//Msg( "%s: m_flFlinchStack = %f\n", GetPlayerName(), m_flFlinchStack );

		// scale this by a global convar value
		fFlinchModifier *= mp_tagging_scale.GetFloat();

		float flHeavyArmorFlinchBonus = m_bHasHeavyArmor ? CS_PLAYER_HEAVYARMOR_FLINCH_MODIFIER : 1;
		fFlinchModifier *= flHeavyArmorFlinchBonus;
		//float flExosuitFlinchBonus = m_bHasExosuit ? CS_PLAYER_EXOSUIT_FLINCH_MODIFIER : 1;
		//fFlinchModifier *= flExosuitFlinchBonus;

		// get the player's current max speed based on their weapon
		float flWepMaxSpeed = GetActiveCSWeapon() ? GetActiveCSWeapon()->GetMaxSpeed() : nKnifeSpeed;

		// this is the value we use to scale the above fFlinchModifier -
		// knives receive less, AKs receive a bit more, etc
		float flLocalWepScaler = std::max( 0.15f, ( flWepMaxSpeed - 120 ) / ( nKnifeSpeed - 120 ) ) * 0.8f;
		flLocalWepScaler += 0.08;
		fFlinchModifier = ( fFlinchModifier * flLocalWepScaler );

		// the held weapon also determines what the tagging cap should be
		// since it's accumulative, we want to be able to cap it so we don't keep getting more
		// tagged the more someone shoots us
		float flRatio = (std::min( 1.0f, ( ( flWepMaxSpeed - 80 ) / ( nKnifeSpeed - 80 ) ) ) * 1.2f) - 0.08f;
		//float flClampMin = std::max( 0.2, flRatio - ( 0.65 * ( 1 + ( 1.0 - flRatio ) ) ) );
		float flClampMin = std::max( 0.2f, (flRatio / 4) );

		float flClampMax = ( flFlinchModLarge > 0.65 ) ? flFlinchModLarge : 0.65;
		// do the clamp
		fFlinchModifier = clamp( fFlinchModifier, flClampMin, flClampMax );

		// reduce stamina slightly
		m_flStamina = clamp( m_flStamina + ( 8 * ( 1.0 - fFlinchModifier ) ), 0.0f, sv_staminamax.GetFloat() );

		// lerp between no flinch (all damage reduced to 0) to specified flinch (full damage)
		SetFlinchVelocityModifier( Lerp( fFriendlyFireDamageReductionRatio, 1.0f, fFlinchModifier ) );

		//Msg( "%s: flClampMin = %f, m_flFlinchStack = %f, fFlinchModifier = %f\n", GetPlayerName(), flClampMin, m_flFlinchStack, fFlinchModifier );
	}

	// keep track of amount of damage last sustained
	m_lastDamageAmount = flDamage;

	// round damage to integer
	m_lastDamageHealth = (int )flDamage;
	info.SetDamage( m_lastDamageHealth );

	if ( info.GetDamage() <= 0 )
		return 0;

	CSingleUserAndReplayRecipientFilter user( this );
	user.MakeReliable();

	ks::net::CCSUsrMsg_Damage msg;

	msg.amount = (int )info.GetDamage();
	msg.victim_entindex = entindex();

	const Vector& inflictor = info.GetInflictor()->WorldSpaceCenter();
	msg.inflictor_world_pos.mut().x = inflictor.x;
	msg.inflictor_world_pos.mut().y = inflictor.y;
	msg.inflictor_world_pos.mut().z = inflictor.z;

	SendUserMessage( user, ks::net::CS_UM_Damage, msg );

	// Do special explosion damage effect
	if ( info.GetDamageType() & DMG_BLAST )
	{
		OnDamagedByExplosion( info );
	}

	if ( info.GetDamageType() & DMG_BURN )
	{
		m_fMolotovDamageTime = gpGlobals->curtime;
	}

	if( m_lowHealthGoalTime == 0.0f && GetHealth() - info.GetDamage() <= AchievementConsts::StillAlive_MaxHealthLeft )
	{
		// we're really low on health...
		// set an achievement timer in case we can stay alive with this much health for a while
		m_lowHealthGoalTime = gpGlobals->curtime + 30.0f;
	}

	// [menglish] Achievement award for kill stealing i.e. killing an enemy who was very damaged from other players   <--- "LOL" -mtw
	// [Forrest] Moved this check before RecordDamageTaken so that the damage currently being dealt by this player
	//           won't disqualify them from getting the achievement.
	if(GetHealth() - info.GetDamage() <= 0 && GetHealth() <= AchievementConsts::KillLowDamage_MaxHealthLeft )
	{
		bool onlyDamage = true;
		if( pAttacker && IsOtherEnemy( pAttacker ) )
		{
			//Verify that the killer has not done damage to this player beforehand
			for ( const auto &pDamageRecord : m_DamageList )
			{
				if ( pDamageRecord->GetPlayerRecipientPtr() == this && pDamageRecord->GetPlayerDamagerPtr() == pAttacker )
				{
					onlyDamage = false;
					break;
				}
			}
			if ( onlyDamage )
			{
				pAttacker->AwardAchievement(CSKillLowDamage );
			}
		}
	}

	//
	// this is the actual damage applied to the player and not the raw damage that was output from the weapon
	int nHealthRemoved = (GetHealth() < info.GetDamage()) ? GetHealth() : info.GetDamage();

	if ( pAttacker )
	{
		// Record for the shooter
		pAttacker->RecordDamage( pAttacker, this, info.GetDamage(), nHealthRemoved );

		if ( CSGameRules()->ShouldRecordMatchStats() )
		{
			pAttacker->m_iMatchStats_Damage.GetForModify( CSGameRules()->GetRoundsPlayed() ) += nHealthRemoved;	// record in MatchStats'

			// Keep track in QMM data
			if ( pAttacker->m_uiAccountId && CSGameRules() )
			{
				if ( CCSGameRules::CQMMPlayerData_t *pQMM = CSGameRules()->QueuedMatchmakingPlayersDataFind( pAttacker->m_uiAccountId ) )
				{
					pQMM->m_iMatchStats_Damage[ CSGameRules()->GetRoundsPlayed() ] = pAttacker->m_iMatchStats_Damage.Get( CSGameRules()->GetRoundsPlayed() );
				}
			}

			// utility damage
			if ( bDamageIsFromGrenade || ( pInflictor->ClassMatches( "inferno" ) ) )
			{
				pAttacker->m_iMatchStats_UtilityDamage.GetForModify( CSGameRules( )->GetRoundsPlayed( ) ) += nHealthRemoved;	// record in MatchStats'

				// Keep track in QMM data
				if ( pAttacker->m_uiAccountId && CSGameRules( ) )
				{
					if ( CCSGameRules::CQMMPlayerData_t *pQMM = CSGameRules( )->QueuedMatchmakingPlayersDataFind( pAttacker->m_uiAccountId ) )
					{
						pQMM->m_iMatchStats_UtilityDamage[ CSGameRules( )->GetRoundsPlayed( ) ] = pAttacker->m_iMatchStats_UtilityDamage.Get( CSGameRules( )->GetRoundsPlayed( ) );
					}
				}
			}

		}

		// And for the victim (don't double-record if it is the same person)
		if ( pAttacker != this )
		{
			RecordDamage( pAttacker, this, info.GetDamage(), nHealthRemoved );
		}

		// Track total number of health points removed
		if ( bDamageIsFromOpponent && ( nHealthRemoved > 0 ) &&
			!this->IsBot() && !CSGameRules()->IsWarmupPeriod() )
		{
			if ( CCSGameRules::CQMMPlayerData_t *pQMM = CSGameRules()->QueuedMatchmakingPlayersDataFind( GetHumanPlayerAccountID() ) )
			{
				pQMM->m_numHealthPointsRemovedTotal += nHealthRemoved;
			}
		}
		if ( bDamageIsFromOpponent && ( nHealthRemoved > 0 ) &&
			!pAttacker->IsBot() && !CSGameRules()->IsWarmupPeriod() )
		{
			if ( CCSGameRules::CQMMPlayerData_t *pQMM = CSGameRules()->QueuedMatchmakingPlayersDataFind( pAttacker->GetHumanPlayerAccountID() ) )
			{
				pQMM->m_numHealthPointsDealtTotal += nHealthRemoved;
			}
		}

		// if a player is dealing damage to a bot without a pistol, then they lose pistols only bonus
		if ( bDamageIsFromOpponent && ( nHealthRemoved > 0 ) &&
			IsBot() && CSGameRules()->IsPlayingCoopMission() )
		{
			if ( CWeaponCSBase *pWeaponDamage = entity_cast<CWeaponCSBase>( info.GetWeapon() ) )
			switch ( pWeaponDamage->GetWeaponType() )
			{
			case WEAPONTYPE_SUBMACHINEGUN:
			case WEAPONTYPE_RIFLE:
			case WEAPONTYPE_SHOTGUN:
			case WEAPONTYPE_SNIPER_RIFLE:
			case WEAPONTYPE_MACHINEGUN:
				CSGameRules()->m_coopBonusPistolsOnly = false;
				break;
			}
		}

		if ( bDamageIsFromOpponent )
		{
			CSGameRules()->ScorePlayerDamage( pAttacker, info.GetDamage() );
		}
		else if ( bDamageIsFromTeammate )
		{
			// we need to check to see how much damage our attacker has done to teammates during this round and warm or kick as needed
			int nDamageGivenThisRound = 0;
			//CDamageRecord *pDamageList = pAttacker->GetDamageGivenList();
			for ( const auto &pDamageRecord : pAttacker->GetDamageList() )
			{
				if ( !pDamageRecord )
					continue;

				if ( pDamageRecord->GetPlayerDamagerPtr() != pAttacker )
					continue;

				CCSPlayer *pDamageGivenListPlayer = pDamageRecord->GetPlayerRecipientPtr();
				if ( !pDamageGivenListPlayer )
					continue;

				int nGivenTeam = pDamageGivenListPlayer->GetTeamNumber();
				if( ( pDamageGivenListPlayer != pAttacker ) && pAttacker->IsOtherSameTeam( nGivenTeam ) && !IsOtherEnemy( pDamageGivenListPlayer ) )
				{
					nDamageGivenThisRound += pDamageRecord->GetActualHealthRemoved();
				}
			}

			bool bIsPlayingOffline = CSGameRules() && CSGameRules()->IsPlayingOffline();

			if ( mp_autokick.GetBool() && !bIsPlayingOffline )
			{
				if ( mp_spawnprotectiontime.GetInt() > 0 && CSGameRules() && CSGameRules()->GetRoundElapsedTime() < mp_spawnprotectiontime.GetInt() )
				{
					if ( nDamageGivenThisRound > mp_td_spawndmgthreshold.GetInt() )
					{
						// if we've already warned, but haven't warned this round, kick them or if we already have given a warning previously for doing too much in general
						if ( (pAttacker->m_bTDGaveProtectionWarning && !pAttacker->m_bTDGaveProtectionWarningThisRound) || (pAttacker->m_nTeamDamageGivenForMatch + nDamageGivenThisRound) > mp_td_dmgtowarn.GetInt() )
						{
							if ( sv_kick_ban_duration.GetInt() > 0 )
							{
								CSGameRules()->SendKickBanToGC( pAttacker, k_EMsgGCCStrike15_v2_MatchmakingKickBanReason_THSpawn );
								// don't roll the kick command into this, it will fail on a lan, where kickid will go through
								engine->ServerCommand( CFmtStr( "banid %d %d;", sv_kick_ban_duration.GetInt(), pAttacker->GetUserID() ) );
							}

							engine->ServerCommand( UTIL_VarArgs( "kickid_ex %d %d For doing too much team damage\n", pAttacker->GetUserID(), bIsPlayingOffline ? 0 : 1 ) );
						}
						else if ( !pAttacker->m_bTDGaveProtectionWarningThisRound )
						{
							pAttacker->m_bTDGaveProtectionWarningThisRound = true;
							pAttacker->m_bTDGaveProtectionWarning = true;

							// give a warning
							ClientPrint( pAttacker, HUD_PRINTTALK, "#Cstrike_TitlesTXT_Hint_warning_team_damage_start" );
						}
					}
				}

				if ( (pAttacker->m_nTeamDamageGivenForMatch + nDamageGivenThisRound) > mp_td_dmgtowarn.GetInt() )
				{
					if ( (m_flLastTHWarningTime + 5.0f) < gpGlobals->curtime )
					{
						m_flLastTHWarningTime = gpGlobals->curtime;
						ClientPrint( pAttacker, HUD_PRINTTALK, "#Cstrike_TitlesTXT_Hint_warning_team_damage" );
					}

					if ( (pAttacker->m_nTeamDamageGivenForMatch + nDamageGivenThisRound) > mp_td_dmgtokick.GetInt() )
					{
						if ( sv_kick_ban_duration.GetInt() > 0 )
						{
							CSGameRules()->SendKickBanToGC( pAttacker, k_EMsgGCCStrike15_v2_MatchmakingKickBanReason_THLimit );
							// don't roll the kick command into this, it will fail on a lan, where kickid will go through
							engine->ServerCommand( CFmtStr( "banid %d %d;", sv_kick_ban_duration.GetInt(), pAttacker->GetUserID() ) );
						}

						engine->ServerCommand( UTIL_VarArgs( "kickid_ex %d %d For doing too much team damage\n", pAttacker->GetUserID(), bIsPlayingOffline ? 0 : 1 ) );
					}
				}

				//Msg( "nDamageGiven from %s is %d, m_nTeamDamageGivenForMatch is %d\n", pAttacker->GetPlayerName(), nDamageGivenThisRound, pAttacker->m_nTeamDamageGivenForMatch );
			}
		}
	}
	else
	{
		RecordDamage( nullptr, this, info.GetDamage(), nHealthRemoved ); //damaged by a null player - likely the world
	}

	m_vecTotalBulletForce += info.GetDamageForce();

	gamestats->Event_PlayerDamage( this, info );

	return CBaseCombatCharacter::OnTakeDamage_Impl( info );
}

//MIKETODO: this probably should let the shield model catch the trace attacks.
bool CCSPlayer::IsHittingShield( const Vector &vecDirection, trace_t *ptr )
{
	if ( HasShield() == false )
		 return false;

	if ( IsShieldDrawn() == false )
		 return false;

	float		flDot;
	Vector		vForward;
	Vector2D	vec2LOS = vecDirection.AsVector2D();
	AngleVectors( GetLocalAngles(), &vForward );

	Vector2DNormalize( vForward.AsVector2D() );
	Vector2DNormalize( vec2LOS );

	flDot = DotProduct2D ( vec2LOS , vForward.AsVector2D() );

	if ( flDot < -0.87f )
		 return true;

	return false;
}

void CCSPlayer::AwardAchievement_Impl( int iAchievement, int iCount )
{
	if ( IsControllingBot() )
	{
		// Players controlling bots cannot earn achievements
		return;
	}

	BaseClass::AwardAchievement_Impl( iAchievement, iCount );
}

void CCSPlayer::ClearGunGameImmunity( void )
{
	// Fired a shot so no longer immune
	m_bGunGameImmunity = false;
	m_fImmuneToGunGameDamageTime = 0.0f;
}


//ConVar aimpunch_fix( "aimpunch_fix", "0" );

void CCSPlayer::TraceAttack_Impl( const CTakeDamageInfo &info, const Vector &vecDir, trace_t *ptr )
{
	bool bShouldBleed = true;
	bool bShouldSpark = false;
	bool bHitShield = IsHittingShield( vecDir, ptr );

	CBasePlayer *pAttacker = (CBasePlayer* )ToBasePlayer( info.GetAttacker() );

	// show blood for firendly fire only if FF is on
	if ( pAttacker && IsOtherSameTeam( pAttacker->GetTeamNumber() ) && !IsOtherEnemy( pAttacker->entindex() ) )
		 bShouldBleed = CSGameRules()->IsFriendlyFireOn();

	if ( m_takedamage != DAMAGE_YES )
		return;

	m_LastHitGroup = ptr->hitgroup;

	m_nForceBone = ptr->physicsbone;	//Save this bone for ragdoll

	float flDamage = info.GetDamage();

	QAngle punchAngle;
	float flAng;

	bool hitByBullet = false;
	bool hitByGrenadeProjectile = false;
	bool bHeadShot = false;

	float flBodyDamageScale = (GetTeamNumber() == TEAM_CT) ? mp_damage_scale_ct_body.GetFloat() : mp_damage_scale_t_body.GetFloat();
	float flHeadDamageScale = (GetTeamNumber() == TEAM_CT) ? mp_damage_scale_ct_head.GetFloat() : mp_damage_scale_t_head.GetFloat();

	// heavy armor reduces headshot damage by have of what it is, so it does x2 instead of x4
	if ( HasHeavyArmor() )
		flHeadDamageScale = flHeadDamageScale * 0.5;

	if( m_bGunGameImmunity )
	{
		bShouldBleed = false;
	}
	else if( bHitShield )
	{
		flDamage = 0;
		bShouldBleed = false;
		bShouldSpark = true;
	}
	else if( info.GetDamageType() & DMG_SHOCK )
	{
		bShouldBleed = false;
	}
	else if( info.GetDamageType() & DMG_BLAST )
	{
		if ( ArmorValue() > 0 )
			 bShouldBleed = false;

			if ( bShouldBleed == true )
			{
				// punch view if we have no armor
				punchAngle = GetRawAimPunchAngle();
				punchAngle.x = mp_flinch_punch_scale.GetFloat() * flDamage * -0.1;

				if ( punchAngle.x < mp_flinch_punch_scale.GetFloat() * -4 )
					punchAngle.x = mp_flinch_punch_scale.GetFloat() * -4;

				SetAimPunchAngle( punchAngle );
			}
		}
		else
		{
			const CCSWeaponInfo* pWeaponInfo = GetWeaponInfoFromDamageInfo( info );
			CWeaponCSBase *pWeapon = entity_cast<CWeaponCSBase>(info.GetWeapon());
			CEconItemView *pItem = nullptr;

			if ( pWeapon )
				pItem = pWeapon->GetEconItemView();

			if ( pWeaponInfo )
			{
				hitByBullet = IsGunWeapon( pWeaponInfo->GetWeaponType( pItem ) );
				hitByGrenadeProjectile = ( ( pWeaponInfo->GetWeaponType( pItem ) == WEAPONTYPE_GRENADE ) && ( info.GetDamageType() & DMG_CLUB ) != 0 );
			}

			switch ( ptr->hitgroup )
			{
			case HITGROUP_GENERIC:
				break;

			case HITGROUP_HEAD:

				if ( m_bHasHelmet && !hitByGrenadeProjectile )
				{
					//				bShouldBleed = false;
					bShouldSpark = true;
				}

				flDamage *= 4;
				flDamage *= flHeadDamageScale;

				if ( !m_bHasHelmet )
				{
					punchAngle = GetRawAimPunchAngle();

					punchAngle.x += mp_flinch_punch_scale.GetFloat() * flDamage * -0.5;

					if ( punchAngle.x < mp_flinch_punch_scale.GetFloat() * -12 )
						punchAngle.x = mp_flinch_punch_scale.GetFloat() * -12;

					punchAngle.z = mp_flinch_punch_scale.GetFloat() * flDamage * random_valve->RandomFloat(-1,1 );

					if ( punchAngle.z < mp_flinch_punch_scale.GetFloat() * -9 )
						punchAngle.z = mp_flinch_punch_scale.GetFloat() * -9;

					else if ( punchAngle.z > mp_flinch_punch_scale.GetFloat() * 9 )
						punchAngle.z = mp_flinch_punch_scale.GetFloat() * 9;

					SetAimPunchAngle( punchAngle );
				}

				bHeadShot = true;

				break;

			case HITGROUP_CHEST:

				flDamage *= 1.0;
				flDamage *= flBodyDamageScale;

				if ( ArmorValue() <= 0 )
					flAng = -0.1;
				else
					flAng = -0.005;

				punchAngle = GetRawAimPunchAngle();

				punchAngle.x += mp_flinch_punch_scale.GetFloat() * flDamage * flAng;

				if ( punchAngle.x < mp_flinch_punch_scale.GetFloat() * -4 )
					punchAngle.x = mp_flinch_punch_scale.GetFloat() * -4;

				SetAimPunchAngle( punchAngle );

				break;

			case HITGROUP_STOMACH:

				flDamage *= 1.25;
				flDamage *= flBodyDamageScale;

				if ( ArmorValue() <= 0 )
					flAng = -0.1;
				else
					flAng = -0.005;

				punchAngle = GetRawAimPunchAngle();

				punchAngle.x += mp_flinch_punch_scale.GetFloat() * flDamage * flAng;

				if ( punchAngle.x < mp_flinch_punch_scale.GetFloat() * -4 )
					punchAngle.x = mp_flinch_punch_scale.GetFloat() * -4;

				SetAimPunchAngle( punchAngle );

				break;

			case HITGROUP_LEFTARM:
			case HITGROUP_RIGHTARM:

				flDamage *= 1.0;
				flDamage *= flBodyDamageScale;
				//
				// 			punchAngle = GetRawAimPunchAngle();
				// 			punchAngle.x = mp_flinch_punch_scale.GetFloat() * flDamage * -0.005;
				//
				// 			if ( punchAngle.x < mp_flinch_punch_scale.GetFloat() * -2 )
				// 				punchAngle.x = mp_flinch_punch_scale.GetFloat() * -2;
				//
				// 			SetAimPunchAngle( punchAngle );
				//
				break;

			case HITGROUP_LEFTLEG:
			case HITGROUP_RIGHTLEG:

				flDamage *= 0.75;
				flDamage *= flBodyDamageScale;
				//
				// 			punchAngle = GetRawAimPunchAngle();
				// 			punchAngle.x = mp_flinch_punch_scale.GetFloat() * flDamage * -0.005;
				//
				// 			if ( punchAngle.x < mp_flinch_punch_scale.GetFloat() * -1 )
				// 				punchAngle.x = mp_flinch_punch_scale.GetFloat() * -1;
				//
				// 			SetAimPunchAngle( punchAngle );
				//
				break;

			default:
				break;
		}
	}

	// Since this code only runs on the server, make sure it shows the tempents it creates.
	CDisablePredictionFiltering disabler;

	if ( bShouldBleed )
	{
		// This does smaller splotches on the guy and splats blood on the world.
		TraceBleed( flDamage, vecDir, ptr, info.GetDamageType() );

		CEffectData	data;
		data.m_vOrigin = ptr->endpos;
		data.m_vNormal = vecDir * -1;
		data.m_nEntIndex = ptr->Ent<CBaseEntity>() ?  ptr->Ent<CBaseEntity>()->entindex() : 0;
		data.m_flMagnitude = flDamage;

		// reduce blood effect if target has armor
		if ( ArmorValue() > 0 )
			data.m_flMagnitude *= 0.5f;

		// reduce blood effect if target is hit in the helmet
		if ( ptr->hitgroup == HITGROUP_HEAD && bShouldSpark )
			data.m_flMagnitude = 1;

		DispatchEffect( "csblood", data );
	}
	if ( ( ptr->hitgroup == HITGROUP_HEAD/* || bHitShield*/ ) && bShouldSpark ) // they hit a helmet
	{
		// show metal spark effect
		//g_pEffects->Sparks( ptr->endpos, 1, 1, &ptr->plane.normal );

		QAngle angle;
		VectorAngles( ptr->plane.normal, angle );
		DispatchParticleEffect( "impact_helmet_headshot", ptr->endpos, angle );
	}

	if ( !bHitShield )
	{
		CTakeDamageInfo subInfo = info;

		subInfo.SetDamage( flDamage );

		float impulseMultiplier = 1.0f;

		if ( hitByBullet )
		{
			impulseMultiplier = phys_playerscale.GetFloat();
			if ( bHeadShot )
			{
				subInfo.AddDamageType( DMG_HEADSHOT );
				impulseMultiplier *= phys_headshotscale.GetFloat();
			}
		}

		if ( hitByGrenadeProjectile )
		{
			impulseMultiplier = 0.0f;
		}

		subInfo.SetDamageForce( info.GetDamageForce() * impulseMultiplier );

		AddMultiDamage( subInfo, this );
	}
}

void CCSPlayer::Reset( bool resetScore )
{
	if( resetScore )
	{
		RemoveNemesisRelationships();
		ResetFragCount();
		ResetAssistsCount();
		ResetDeathCount();
		ClearScore();
		ClearContributionScore();
		// when score is reset, make sure
		m_numRoundsSurvived = m_maxNumRoundsSurvived = 0;
		m_longestLife = -1.0f;
		m_iTotalCashSpent = 0;
		m_iCashSpentThisRound = 0;
		m_nTeamDamageGivenForMatch = 0;
		m_bTDGaveProtectionWarning = false;
		m_bTDGaveProtectionWarningThisRound = false;
		m_nEndMatchNextMapVote = -1;

		m_iEnemyKills = 0;
		m_iEnemyKillHeadshots = 0;
		m_iEnemy3Ks = 0;
		m_iEnemy4Ks = 0;
		m_iEnemy5Ks = 0;
		m_iEnemyKillsAgg = 0;
		m_numFirstKills = 0;
		m_numClutchKills = 0;
		m_numPistolKills = 0;
		m_numSniperKills = 0;

		m_iRoundsWon = 0;

		m_bLastKillUsedUniqueWeaponMatch = 0;
		m_uniqueKillWeaponsMatch.clear();
	}

	ResetDamageCounters();
	ResetAccount();		// remove all player cash

	//remove any weapons they bought before the round started
	RemoveAllItems( true );

	//RemoveShield();

	if ( !resetScore )
		InitializeAccount();		// don't track initial amount as earned
	else
		InitializeAccount( CSGameRules()->GetStartMoney() );

	// setting this to the current time prevents late-joining players from getting prioritized for receiving the defuser/bomb
	m_fLastGivenDefuserTime = gpGlobals->curtime;
	m_fLastGivenBombTime = gpGlobals->curtime;

}

//-----------------------------------------------------------------------------
// Purpose: Displays a hint message to the player
// Input  : *pMessage -
//			bDisplayIfDead -
//			bOverrideClientSettings -
//-----------------------------------------------------------------------------
void CCSPlayer::HintMessage( const char *pMessage, bool bDisplayIfDead, bool bOverrideClientSettings )
{
	if ( !bDisplayIfDead && !IsAlive() || !IsNetClient() || !m_pHintMessageQueue )
		return;

	if ( bOverrideClientSettings || m_bShowHints )
		m_pHintMessageQueue->AddMessage( pMessage );
}

void CCSPlayer::ResetAccount()
{
	m_iAccount = 0;
	m_iAccountMoneyEarnedForNextRound = 0;
}

void CCSPlayer::InitializeAccount( int amount )
{
	if ( ( amount == -1 ) && m_uiAccountId )
	{
		if ( CCSGameRules::CQMMPlayerData_t *pQMM = CSGameRules()->QueuedMatchmakingPlayersDataFind( m_uiAccountId ) )
		{
			amount = pQMM->m_cash;
		}
	}

	m_iAccount = ( amount == -1 ) ? CSGameRules()->GetStartMoney() : amount;
	m_iAccountMoneyEarnedForNextRound = 0;

	int MaxAmount = CSGameRules()->GetMaxMoney();
	contract_assert( m_iAccount >= 0 && m_iAccount <= MaxAmount );

	m_iAccount = clamp<int, int, int>( m_iAccount, 0, MaxAmount );

	if ( CSGameRules()->ShouldRecordMatchStats() )
	{
		m_iMatchStats_CashEarned.GetForModify( CSGameRules()->GetTotalRoundsPlayed() ) = m_iAccount;
	}

	// Keep track in QMM data
	if ( m_uiAccountId && CSGameRules() )
	{
		if ( CCSGameRules::CQMMPlayerData_t *pQMM = CSGameRules()->QueuedMatchmakingPlayersDataFind( m_uiAccountId ) )
		{
			pQMM->m_cash = m_iAccount;

			if ( CSGameRules()->ShouldRecordMatchStats() )
			{
				pQMM->m_iMatchStats_CashEarned[ CSGameRules()->GetTotalRoundsPlayed() ] = m_iMatchStats_CashEarned.Get( CSGameRules()->GetTotalRoundsPlayed() );
			}
		}
	}
}

bool CCSPlayer::AreAccountAwardsEnabled( PlayerCashAward::Type reason ) const
{
	// no awards in the warmup period
	if ( CSGameRules() && CSGameRules()->IsWarmupPeriod() )
		return false;

	// cash awards for individual actions must be enabled for this game mode
	if ( !mp_playercashawards.GetBool() )
		return false;

	return true;
}

void CCSPlayer::AddAccountAward( PlayerCashAward::Type reason )
{
	contract_assert( reason != PlayerCashAward::NONE );
	AddAccountAward(reason, CSGameRules()->PlayerCashAwardValue ( reason ) );
}

extern ConVar cash_player_killed_enemy_default;
extern ConVar cash_player_killed_enemy_factor;
void CCSPlayer::AddAccountAward( PlayerCashAward::Type reason, int amount, const CWeaponCSBase *pWeapon )
{
	if ( !AreAccountAwardsEnabled( reason ) )
		return;

	if ( amount == 0 )
		return;

	const char* awardReasonToken = nullptr;
	const char* sign_string = "+$";
	const char* szWeaponName = nullptr;

	int currentround = CSGameRules()->GetTotalRoundsPlayed();

	switch ( reason )
	{
	case PlayerCashAward::KILL_TEAMMATE:
		awardReasonToken = "#Player_Cash_Award_Kill_Teammate";
		sign_string = "-$";
		break;
	case PlayerCashAward::KILLED_ENEMY:

		awardReasonToken = "#Player_Cash_Award_Killed_Enemy_Generic";

		// if award amount is non-default, use the verbose message.
		if ( pWeapon && ( amount != cash_player_killed_enemy_default.GetInt() ))
		{
			szWeaponName = pWeapon->GetEconItemView()->GetItemDefinition()->GetItemBaseName();
			awardReasonToken = "#Player_Cash_Award_Killed_Enemy";
		}

		// scale amount by kill award factor convar.
		amount = RoundFloatToInt( amount * cash_player_killed_enemy_factor.GetFloat() );

		// Match stats

		if ( CSGameRules()->ShouldRecordMatchStats() )
		{
			m_iMatchStats_KillReward.GetForModify( currentround ) += amount;

			// Keep track of Match stats in QMM data
			if ( m_uiAccountId && CSGameRules() )
			{
				if ( CCSGameRules::CQMMPlayerData_t *pQMM = CSGameRules()->QueuedMatchmakingPlayersDataFind( m_uiAccountId ) )
				{
					pQMM->m_iMatchStats_KillReward[ currentround ] = m_iMatchStats_EquipmentValue.Get( currentround );
				}
			}
		}

		break;
	case PlayerCashAward::BOMB_PLANTED:
		awardReasonToken = "#Player_Cash_Award_Bomb_Planted";
		break;
	case PlayerCashAward::BOMB_DEFUSED:
		awardReasonToken = "#Player_Cash_Award_Bomb_Defused";
		break;
	case PlayerCashAward::RESCUED_HOSTAGE:
		awardReasonToken = "#Player_Cash_Award_Rescued_Hostage";
		break;
	case PlayerCashAward::INTERACT_WITH_HOSTAGE:
		awardReasonToken = "#Player_Cash_Award_Interact_Hostage";
		break;
	case PlayerCashAward::RESPAWN:
		awardReasonToken = "#Player_Cash_Award_Respawn";
		break;
	case PlayerCashAward::GET_KILLED:
		awardReasonToken = "#Player_Cash_Award_Get_Killed";
		break;
	case PlayerCashAward::DAMAGE_HOSTAGE:
		awardReasonToken = "#Player_Cash_Award_Damage_Hostage";
		sign_string = "-$";
		break;
	case PlayerCashAward::KILL_HOSTAGE:
		awardReasonToken = "#Player_Cash_Award_Kill_Hostage";
		sign_string = "-$";
		break;
	default:
		break;
	}

	char strAmount[64];
	V_snprintf( strAmount, sizeof( strAmount ), "%s%d", sign_string, abs( amount ));

	// don't message 0 or negative values in coop
	if ( CSGameRules() && CSGameRules()->IsPlayingCoopMission() && amount <= 0 )
	{
	}
	else
	{
		ClientPrint( this, HUD_PRINTTALK, awardReasonToken, strAmount, szWeaponName );
	}

	AddAccount( amount, true, false );

	if ( dev_reportmoneychanges.GetBool() )
	{
		CCSBot *pBot = ToCSBot( m_hControlledBot.Get() );
		if ( pBot )
			Msg( "%s earned %d (for %s)	(while being controlled by %s)		(total money: %d)\n", pBot->GetPlayerName(), amount, awardReasonToken, GetPlayerName(), GetAccountBalance() );
		else
			Msg( "%s earned %d (for %s)			(total money: %d)\n", GetPlayerName(), amount, awardReasonToken, GetAccountBalance() );
	}
}

void CCSPlayer::AddAccountFromTeam( int amount, bool bTrackChange, TeamCashAward::Type reason )
{
	// no awards in the warmup period
	if ( CSGameRules() && CSGameRules()->IsWarmupPeriod() )
		return;

	AddAccount( amount, bTrackChange, false, nullptr );

	if( IsControllingBot() )
	{
		// make sure we award team bonus to the actual player controlling the bot
		m_PreControlData.m_iAccount = clamp( m_PreControlData.m_iAccount + amount, 0, CSGameRules()->GetMaxMoney() );

		if ( CSGameRules() && CSGameRules()->IsPlayingClassic() &&
			!CSGameRules()->IsWarmupPeriod() && !CSGameRules()->IsFreezePeriod() &&
			( amount > 0 ) )
		{	// Any money earned during the round cannot be used until next round starts.
			m_PreControlData.m_iAccountMoneyEarnedForNextRound = clamp( ( int ) m_PreControlData.m_iAccountMoneyEarnedForNextRound + amount, 0, CSGameRules()->GetMaxMoney() );
		}

		if ( CSGameRules()->ShouldRecordMatchStats() )
		{
			m_iMatchStats_CashEarned.GetForModify( CSGameRules()->GetTotalRoundsPlayed() ) = m_PreControlData.m_iAccount;
		}

		// Keep track in QMM data
		if ( m_uiAccountId && CSGameRules() )
		{
			if ( CCSGameRules::CQMMPlayerData_t *pQMM = CSGameRules()->QueuedMatchmakingPlayersDataFind( m_uiAccountId ) )
			{
				pQMM->m_cash = m_PreControlData.m_iAccount;

				if ( CSGameRules()->ShouldRecordMatchStats() )
				{
					pQMM->m_iMatchStats_CashEarned[ CSGameRules()->GetTotalRoundsPlayed() ] = m_iMatchStats_CashEarned.Get( CSGameRules()->GetTotalRoundsPlayed() );
				}
			}
		}

		if ( dev_reportmoneychanges.GetBool() )
		{
			CCSBot *pBot = ToCSBot( m_hControlledBot.Get() );
			Msg( "%s earned %d (while controlling %s), Adding to Pre-Bot Control Data Account		(total cached money: %d)\n", GetPlayerName(), amount, pBot ? pBot->GetPlayerName() : "NULL", m_PreControlData.m_iAccount );
		}
	}
}

void CCSPlayer::AddAccount( int amount, bool bTrackChange, bool bItemBought, const char *pItemName )
{
	// we don't want to award a bot money that is being controlled by a player because the player is currently storing the bots money
	if ( IsBot() && HasControlledByPlayer() )
		return;

	int iAccountStarting = m_iAccount;

	m_iAccount += amount;

	if ( CSGameRules() && CSGameRules()->IsPlayingClassic() &&
		!CSGameRules()->IsWarmupPeriod() && !CSGameRules()->IsFreezePeriod() &&
		( amount > 0 ) )
	{	// Any money earned during the round cannot be used until next round starts.
		m_iAccountMoneyEarnedForNextRound = clamp( (int) m_iAccountMoneyEarnedForNextRound + amount, 0, CSGameRules()->GetMaxMoney() );
	}

	if ( dev_reportmoneychanges.GetBool() && amount < 0 && bItemBought )
	{
		CCSBot *pBot = ToCSBot( m_hControlledBot.Get() );
		if ( pBot )
			Msg( "%s spent %d on a %s (while being controlled by %s)		(total left: %d)\n", pBot->GetPlayerName(), amount, pItemName, GetPlayerName(), m_iAccount.Get() );
		else
			Msg( "%s spent %d on a %s		(total left: %d)\n", GetPlayerName(), amount, pItemName, m_iAccount.Get() );
	}

	if ( bTrackChange )
	{
		// note: if we lost money, but didn't make a purchase, we don't log it as money spent or earned, it's a penalty

		if ( amount > 0 )
		{
			CCS_GameStats.Event_MoneyEarned( this, amount );
		}
		else if ( amount < 0 && bItemBought )
		{
			CCS_GameStats.Event_MoneySpent( this, -amount, pItemName );
			m_iTotalCashSpent += -amount;
			m_iCashSpentThisRound += -amount;
		}
	}

	m_iAccount = clamp( (int)m_iAccount, 0, CSGameRules()->GetMaxMoney() );

	CSingleUserRecipientFilter user( this );

	ks::net::CCSUsrMsg_AdjustMoney msg;
	msg.amount = amount;
	SendUserMessage( user, ks::net::CS_UM_AdjustMoney, msg );

	if ( CSGameRules()->ShouldRecordMatchStats() )
	{
		m_iMatchStats_CashEarned.GetForModify( CSGameRules()->GetTotalRoundsPlayed() ) = m_iAccount;
	}

	// Keep track in QMM data
	if ( m_uiAccountId && CSGameRules() && !IsControllingBot() )
	{
		if ( CCSGameRules::CQMMPlayerData_t *pQMM = CSGameRules()->QueuedMatchmakingPlayersDataFind( m_uiAccountId ) )
		{
			pQMM->m_cash = m_iAccount;

			if ( CSGameRules()->ShouldRecordMatchStats() )
			{
				pQMM->m_iMatchStats_CashEarned[ CSGameRules()->GetTotalRoundsPlayed() ] = m_iMatchStats_CashEarned.Get( CSGameRules()->GetTotalRoundsPlayed() );
			}
		}
	}

	if ( mp_logmoney.GetBool() && amount && ( m_iAccount != iAccountStarting ) )
	{
		UTIL_LogPrintf( "\"%s<%i><%s><%s>\" money change %d%s%d = $%d%s%s%s%s%s\n",
			GetPlayerName(),
			entindex(),
			GetNetworkIDString(),
			GetTeam()->GetName(),
			iAccountStarting, ( amount > 0 ) ? "+" : "", amount, m_iAccount.Get(),
			bTrackChange ? " (tracked)" : "",
			bItemBought ? " (purchase" : "",
			( pItemName && *pItemName ) ? ": " : "",
			( pItemName && *pItemName ) ? pItemName : "",
			bItemBought ? ")" : ""
			);
	}
}

int CCSPlayer::AddDeathmatchKillScore( int nScore, CSWeaponID wepID, int iSlot, bool bIsAssist, const char* szVictim )
{
	if ( !CSGameRules() || !CSGameRules()->IsPlayingGunGameDeathmatch() )
		return 0;

	if ( nScore <= 0 )
		return 0;

	int nBonus = 0;

	if ( CSGameRules()->IsDMBonusActive() && CSGameRules()->GetDMBonusWeaponLoadoutSlot() == iSlot && !bIsAssist )
		nBonus = ( (float)( mp_dm_bonus_percent.GetInt() ) / 100.0f ) * nScore;

	const char* awardReasonToken = nullptr;

	// handle econ weapons
	const char* szWeaponName = "unknown";
	CEconItemView *pItem = Inventory()->GetItemInLoadout( GetTeamNumber(), iSlot );
	if ( pItem )
	{
		szWeaponName = pItem->GetItemDefinition()->GetItemBaseName();
	}

	if ( bIsAssist )
	{
		if ( nScore == 1 )
			awardReasonToken = "#Player_Point_Award_Assist_Enemy";
		else
			awardReasonToken = "#Player_Point_Award_Assist_Enemy_Plural";

		szWeaponName = szVictim;
	}
	else
	{
		if ( nScore == 1 )
			awardReasonToken = "#Player_Point_Award_Killed_Enemy";
		else
			awardReasonToken = "#Player_Point_Award_Killed_Enemy_Plural";
	}

	char strnScore[64];
	if ( nBonus > 0 )
		V_snprintf( strnScore, sizeof( strnScore ), "%d (+%d)", abs( nScore ), abs( nBonus ) );
	else
		V_snprintf( strnScore, sizeof( strnScore ), "%d", abs( nScore ));

	ClientPrint( this, HUD_PRINTTALK, awardReasonToken, strnScore, szWeaponName );

	AddContributionScore( nScore + nBonus );

	// return if not the current leader
	bool bCurrentLeader = true;
	for ( int i = 1; i <= MAX_PLAYERS; i++ )
	{
		CCSPlayer *pPlayer = ToCSPlayer( UTIL_PlayerByIndex( i ) );

		if ( pPlayer && pPlayer != this && GetScore() <= pPlayer->GetScore() )
		{
			bCurrentLeader = false;
			break;
		}
	}

	if ( bCurrentLeader )
	{
		//if we made it this far, we are the current leader
		IGameEvent *event = gameeventmanager->CreateEvent( "gg_leader" );
		if ( event )
		{
			event->SetInt( "playerid", GetUserID() );
			gameeventmanager->FireEvent( event );
		}
	}

	return nScore + nBonus;
}

void CCSPlayer::MarkAsNotReceivingMoneyNextRound( bool bAllowMoneyNextRound /*=false*/ )
{
	m_receivesMoneyNextRound = bAllowMoneyNextRound;

	// Keep track in QMM data
	if ( m_uiAccountId && CSGameRules() )
	{
		if ( CCSGameRules::CQMMPlayerData_t *pQMM = CSGameRules()->QueuedMatchmakingPlayersDataFind( m_uiAccountId ) )
		{
			pQMM->m_bReceiveNoMoneyNextRound = !bAllowMoneyNextRound;
		}
	}
}

extern ConVar cash_player_killed_enemy_default;
extern ConVar cash_player_killed_enemy_factor;
void CCSPlayer::ProcessSuicideAsKillReward()
{
	// Don't give any rewards during warmup period or freezetime aka buytime
	// If any human disconnects during buytime then a bot will replace their vacant spot on the team
	// so enemies will have fodder to kill and get a kill reward
	if ( CCSGameRules *pCSGameRules = CSGameRules() )
	{
		if ( pCSGameRules->IsWarmupPeriod() )
			return;
		if ( pCSGameRules->IsFreezePeriod() )
			return;
	}

	// Find alive players on the enemy team and give them maximum possible kill reward
	// tie break by an enemy player with the lowest amount of money
	int myteam = GetTeamNumber();
	int team = myteam;
	switch ( team )
	{
	case TEAM_TERRORIST:
		team = TEAM_CT;
		break;
	case TEAM_CT:
		team = TEAM_TERRORIST;
		break;
	default:
		return;
	}

	// Best bonus enemy
	CCSPlayer *pBestEnemy = nullptr;
	int numBestBonusMoney = 0;

	// Look at alive players on the team
	for ( int nAttempt = 0; ( nAttempt < 3 ) && !pBestEnemy; ++ nAttempt )
	{
		for ( int playerNum = 1; playerNum <= gpGlobals->maxClients; ++playerNum )
		{
			CCSPlayer *player = ( CCSPlayer * ) UTIL_PlayerByIndex( playerNum );
			if ( !player )
				continue;
			if ( !player->IsAlive() )
				continue;
			if ( player->GetTeamNumber() != team )
				continue;
			if ( !player->AreAccountAwardsEnabled( PlayerCashAward::KILLED_ENEMY ) )
				continue;
			if ( ( nAttempt < 2 ) && player->IsControllingBot() )
				continue;
			if ( ( nAttempt < 1 ) && player->IsBot() )
				continue;

			// Let's see which guns this player has?
			int numBonusMoney = cash_player_killed_enemy_default.GetInt();
			int arrSlots[] = { WEAPON_SLOT_RIFLE, WEAPON_SLOT_PISTOL };
			for ( int k = 0; k < std::size( arrSlots ); ++k )
			{
				CBaseCombatWeapon *pWpn = player->Weapon_GetSlot( arrSlots[ k ] );
				CWeaponCSBase *pWpnCsBase = entity_cast<CWeaponCSBase>( pWpn );
				if ( !pWpnCsBase ) continue;

				int numWpnKillAward = pWpnCsBase->GetKillAward();
				if ( numWpnKillAward > numBonusMoney )
					numBonusMoney = numWpnKillAward;
			}

			// See if this is a better player to reward?
			if ( ( numBonusMoney > numBestBonusMoney ) ||
				( ( numBonusMoney == numBestBonusMoney ) && ( player->GetAccountBalance() < pBestEnemy->GetAccountBalance() ) ) )
			{
				pBestEnemy = player;
				numBestBonusMoney = numBonusMoney;
			}
		}
	}

	// Give the player kill reward
	int numDollarsEarned = RoundFloatToInt( numBestBonusMoney * cash_player_killed_enemy_factor.GetFloat() );
	if ( pBestEnemy && ( numDollarsEarned > 0 ) )
	{
		pBestEnemy->AddAccountAward( PlayerCashAward::KILLED_ENEMY, numBestBonusMoney );

		CFmtStr fmtDollarsEarned( "%u", numDollarsEarned );
		ClientPrint( pBestEnemy, HUD_PRINTTALK, "#Player_Cash_Award_ExplainSuicide_YouGotCash", CFmtStr( "#ENTNAME[%d]%s", this->entindex(), this->GetPlayerName() ), fmtDollarsEarned.Get() );

		// Notify all players about what just happened?
		CRecipientFilter rfSuicidingTeam, rfGettingMoneyTeam;
		rfSuicidingTeam.MakeReliable(); rfGettingMoneyTeam.MakeReliable();
		for ( int playerNum = 1; playerNum <= gpGlobals->maxClients; ++playerNum )
		{
			CCSPlayer *player = ( CCSPlayer * ) UTIL_PlayerByIndex( playerNum );
			if ( !player || ( player == pBestEnemy ) )
				continue;
			if ( player->GetTeamNumber() == myteam )
			{
				rfSuicidingTeam.AddRecipient( player );
			}
			else if ( player->GetTeamNumber() == team )
			{
				rfGettingMoneyTeam.AddRecipient( player );
			}
		}

		UTIL_ClientPrintFilter( rfGettingMoneyTeam, HUD_PRINTTALK, "#Player_Cash_Award_ExplainSuicide_TeammateGotCash",
			CFmtStr( "#ENTNAME[%d]%s", this->entindex(), this->GetPlayerName() ), fmtDollarsEarned.Get(),
			CFmtStr( "#ENTNAME[%d]%s", pBestEnemy->entindex(), pBestEnemy->GetPlayerName() ) );
		UTIL_ClientPrintFilter( rfSuicidingTeam, HUD_PRINTTALK, "#Player_Cash_Award_ExplainSuicide_EnemyGotCash",
			CFmtStr( "#ENTNAME[%d]%s", this->entindex(), this->GetPlayerName() ) );

		// Notify spectators
		CTeamRecipientFilter teamfilter( TEAM_SPECTATOR, true );
		UTIL_ClientPrintFilter( teamfilter, HUD_PRINTTALK, "#Player_Cash_Award_ExplainSuicide_Spectators",
			CFmtStr( "#ENTNAME[%d]%s", this->entindex(), this->GetPlayerName() ), fmtDollarsEarned.Get(),
			CFmtStr( "#ENTNAME[%d]%s", pBestEnemy->entindex(), pBestEnemy->GetPlayerName() ) );
	}
}

bool CCSPlayer::DoesPlayerGetRoundStartMoney()
{
	return m_receivesMoneyNextRound;
}

CCSPlayer* CCSPlayer::Instance( int iEnt )
{
	return entity_cast<CCSPlayer>( CBaseEntity::Instance( INDEXENT( iEnt ) ) );
}

bool CCSPlayer::ShouldPickupItemSilently_Impl( CBaseCombatCharacter *pNewOwner )
{
	CCSPlayer *pNewCSOwner = entity_cast<CCSPlayer>( pNewOwner );
	if ( !pNewCSOwner || !CSGameRules() || CSGameRules()->IsFreezePeriod() /*|| pNewCSOwner->CanPlayerBuy( false )*/ )
		return false; // turns out that item touch calls happen in between FinishMove and the trigger touch so CanPlayerBuy always returns false in this case.....

	if ( pNewCSOwner->GetAbsVelocity().Length2D() < (CS_PLAYER_SPEED_RUN * CS_PLAYER_SPEED_WALK_MODIFIER) )
		return true;

	if ( CSGameRules() && CSGameRules()->IsPlayingCooperativeGametype() && IsBot() && (m_spawnedTime + 0.15) < gpGlobals->curtime)
		return true;

	return false;
}

void CCSPlayer::DropC4()
{
}

bool CCSPlayer::HasDefuser()
{
	return m_bHasDefuser;
}

void CCSPlayer::RemoveDefuser()
{
	m_bHasDefuser = false;
}

void CCSPlayer::GiveDefuser( bool bPickedUp /* = false */ )
{
	if ( !m_bHasDefuser )
	{
		bool bIsSilentPickup = ShouldPickupItemSilently( this );
		IGameEvent * event = gameeventmanager->CreateEvent( "item_pickup" );
		if( event )
		{
			event->SetInt( "userid", GetUserID() );
			event->SetString( "item", "defuser" );
			event->SetBool( "silent", bIsSilentPickup );
			gameeventmanager->FireEvent( event );
		}

		if ( !bIsSilentPickup )
			EmitSound( "Player.PickupWeapon" );
	}

	m_bHasDefuser = true;

	if ( !bPickedUp )
	{
		m_fLastGivenDefuserTime = gpGlobals->curtime;
	}

	// [dwenger] Added for fun-fact support
	m_bPickedUpDefuser = bPickedUp;

	RecalculateCurrentEquipmentValue();
}

// player blinded by a flashbang grenade
void CCSPlayer::Blind_Impl( float holdTime, float fadeTime, float startingAlpha )
{
	// Don't flash a spectator.
	color32 clr = {255, 255, 255, 255};

	clr.a = startingAlpha;

	// estimate when we can see again
	float oldBlindUntilTime = m_blindUntilTime;
	float oldBlindStartTime = m_blindStartTime;
	m_blindUntilTime = std::max( m_blindUntilTime, gpGlobals->curtime + holdTime + 0.5f * fadeTime );
	m_blindStartTime = gpGlobals->curtime;

	fadeTime /= 1.4f;

	if ( gpGlobals->curtime > oldBlindUntilTime )
	{
		// The previous flashbang is wearing off, or completely gone
		m_flFlashDuration = fadeTime;
		m_flFlashMaxAlpha = startingAlpha;
	}
	else
	{
		// The previous flashbang is still going strong - only extend the duration
		float remainingDuration = oldBlindStartTime + m_flFlashDuration - gpGlobals->curtime;

		float flNewDuration = Max( remainingDuration, fadeTime );

		// The flashbang client effect runs off a network var change callback... Make sure the bits for duration get
		// sent by changing it a tiny bit whenever these end up being equal.
		if ( m_flFlashDuration == flNewDuration )
			flNewDuration += 0.01f;

		m_flFlashDuration = flNewDuration;
		m_flFlashMaxAlpha = Max( m_flFlashMaxAlpha.Get(), startingAlpha );
	}

	if ( m_bUseNewAnimstate && m_PlayerAnimStateCSGO )
	{
		// Magic numbers to reduce the fade time to within 'perceptible' range.
		// Players can see well enough to shoot back somewhere around 50% white plus burn-in effect.
		// Varies by player and amount of panic ;)
		// So this makes raised arm goes down earlier, making it a better representation of actual blindness.
		float flAdjustedHold = holdTime * 0.45f;
		float flAdjustedEnd = fadeTime * 0.7f;

		//DevMsg( "Flashing. Time is: %f. Params: holdTime: %f, fadeTime: %f, alpha: %f\n", gpGlobals->curtime, holdTime, fadeTime, m_flFlashMaxAlpha );

		m_PlayerAnimStateCSGO->m_flFlashedAmountEaseOutStart = gpGlobals->curtime + flAdjustedHold;
		m_PlayerAnimStateCSGO->m_flFlashedAmountEaseOutEnd = gpGlobals->curtime + flAdjustedEnd;

		// This check moves the ease-out start and end to account for a non-255 starting alpha.
		// However it looks like starting alpha is ALWAYS 255, since no current code path seems to ever pass in less.
		if ( m_flFlashMaxAlpha < 255 )
		{
			float flScaleBack = 1.0f - (( flAdjustedEnd / 255.0f ) * m_flFlashMaxAlpha);
			m_PlayerAnimStateCSGO->m_flFlashedAmountEaseOutStart -= flScaleBack;
			m_PlayerAnimStateCSGO->m_flFlashedAmountEaseOutEnd -= flScaleBack;
		}

		// when fade out time is very soon, don't pull the arm up all the way. It looks silly and robotic.
		if ( flAdjustedEnd < 1.5f )
		{
			m_PlayerAnimStateCSGO->m_flFlashedAmountEaseOutStart -= 1.0f;
		}
	}
}

void CCSPlayer::Deafen( float flDistance )
{
	// Spectators don't get deafened
	if ( (GetObserverMode() == OBS_MODE_NONE )  ||  (GetObserverMode() == OBS_MODE_IN_EYE ) )
	{
		// dsp presets are defined in hl2/scripts/dsp_presets.txt

		int effect;

		if( flDistance < 100 )
		{
			effect = 134;
		}
		else if( flDistance < 500 )
		{
			effect = 135;
		}
		else if( flDistance < 1000 )
		{
			effect = 136;
		}
		else
		{
			// too far for us to get an effect
			return;
		}

		CSingleUserRecipientFilter user( this );
		enginesound->SetPlayerDSP( user, effect, false );

		//TODO: bots can't hear sound for a while?
	}
}

void CCSPlayer::GiveShield( void )
{
}

void CCSPlayer::RemoveShield( void )
{
}

void CCSPlayer::RemoveAllItems_Impl( bool removeSuit )
{

	//reset addon bits
	m_iAddonBits = 0;

	if( HasDefuser() )
	{
		RemoveDefuser();
	}

	if ( HasShield() )
	{
		RemoveShield();
	}

	m_bHasNightVision = false;
	m_bNightVisionOn = false;

	// [dwenger] Added for fun-fact support
	m_bPickedUpDefuser = false;
	m_bDefusedWithPickedUpKit = false;
	m_bPickedUpWeapon = false;
	m_bAttemptedDefusal = false;
	m_nPreferredGrenadeDrop = 0;

	if ( removeSuit )
	{
		m_bHasHelmet = false;
		m_bHasHeavyArmor = false;
		SetArmorValue( 0 );
	}

	BaseClass::RemoveAllItems_Impl( removeSuit );
}

void CCSPlayer::ValidateWearables( void )
{
	/** Removed for partner depot **/
}

void CCSPlayer::ObserverRoundRespawn()
{
	ClearFlashbangScreenFade();

	// did we change our name last round?
	if ( m_szNewName[0] != 0 )
	{
		// ... and force the name change now.  After this happens, the gamerules will get
		// a ClientSettingsChanged callback from the above ClientCommand, but the name
		// matches what we're setting here, so it will do nothing.
		ChangeName( m_szNewName );
		m_szNewName[0] = 0;
	}

	m_unRoundStartEquipmentValue = m_unCurrentEquipmentValue = 0;

	// Resets camera mode, specifically for the case where coaches are popped into 3rd to spectate a bomb
	// when it's the only valid target. Limited to coach because no one ever complained about other situations
	// where this happens.
	if ( IsCoach() )
	{
		// check mp_forcecamera settings
		if ( ( GetObserverMode() > OBS_MODE_FIXED ) )
		{
			switch ( mp_forcecamera.GetInt() )
			{
			case OBS_ALLOW_ALL	:	break;	// no restrictions
			case OBS_ALLOW_TEAM :	SetObserverMode( OBS_MODE_IN_EYE );	break;
			case OBS_ALLOW_NONE :	SetObserverMode( OBS_MODE_FIXED ); break;	// don't allow anything
			}
		}
	}
}

void CCSPlayer::RoundRespawn()
{
	if ( CSGameRules()->IsPlayingGunGame() )
	{
		bool resetScore = CSGameRules()->IsPlayingGunGameProgressive();
		Reset( resetScore );

		// Reinitialize some gun-game progressive variables

		m_bMadeFinalGunGameProgressiveKill = false;
		m_iNumGunGameKillsWithCurrentWeapon = 0;

		// Ensure the player has the proper gun-game progressive weapons
		if ( CSGameRules()->IsPlayingGunGameProgressive() )
		{
			// Clear out weapons in progressive mode
			m_iGunGameProgressiveWeaponIndex = 0;

			// Reset the UI to default tint when we are no longer at last weapon level
			if ( !CSGameRules()->IsFinalGunGameProgressiveWeapon( m_iGunGameProgressiveWeaponIndex, GetTeamNumber() ) )
			{
				ConVarRef sf_ui_tint( "sf_ui_tint" );
				if ( sf_ui_tint.GetInt() == g_KnifeLevelTint )
				{
					if ( GetTeamNumber() == TEAM_TERRORIST )
						sf_ui_tint.SetValue( g_T_Tint );
					else
						sf_ui_tint.SetValue( g_CT_Tint );
				}
			}
		}

		if ( !CSGameRules()->IsPlayingGunGameTRBomb() )
		{
			// Ensure player has the default items
			GiveDefaultItems();
		}

		if ( CSGameRules()->IsPlayingGunGameTRBomb() )
		{
			// Progress weapons over rounds for TR Bomb mode
			if ( m_bShouldProgressGunGameTRBombModeWeapon )
			{
				ResetTRBombModeWeaponProgressFlag();
				if ( CSGameRules()->GetRoundsPlayed() > 0 )
					IncrementGunGameProgressiveWeapon( 1 );
			}
		}
	}

	//MIKETODO: menus
	//if ( m_iMenu != Menu_ChooseAppearance )
	{
		// remove them from any vehicle they may be in
		

		if ( GetParent() )
			SetParent( nullptr );

		// Put them back into the game.
		StopObserverMode();
		State_Transition( STATE_ACTIVE );

		respawn( this, false );

		m_nButtons = 0;
		SetNextThink( TICK_NEVER_THINK );
		ResetForceTeamThink();
	}

	if ( CSGameRules()->IsPlayingGunGameTRBomb() )
	{
		// [hpe:jason] Reset the kill points after we award the upgrade, so the UI continues to show that
		//		the next weapon level has been unlocked until we respawn for the next round.
		m_iNumGunGameTRKillPoints = 0;

	}

	m_iNumRoundKills = 0;
	m_iNumRoundKillsHeadshots = 0;
	m_iNumRoundTKs = 0;

	m_receivesMoneyNextRound = true; // reset this variable so they can receive their cash next round.
	m_iAccountMoneyEarnedForNextRound = 0;

	//If they didn't die, this will print out their damage info
	OutputDamageGiven();
	OutputDamageTaken();
	ResetDamageCounters();

	m_unRoundStartEquipmentValue = RecalculateCurrentEquipmentValue();

}

void CCSPlayer::CheckTKPunishment( void )
{
	// teamkill punishment..
	if ( (m_bJustKilledTeammate == true ) && mp_tkpunish.GetInt() )
	{
		m_bJustKilledTeammate = false;
		m_bPunishedForTK = true;
		CommitSuicide();
	}
}

bool CCSPlayer::Weapon_Switch_Impl( CBaseCombatWeapon *pWeapon, int viewmodelindex /*= 0*/ )
{
	if ( IsTaunting() )
	{
		// Don't allow weapon switch while taunting
		if ( IsThirdPersonTaunt() )
			return false;

		// Stop taunting for view model look at
		StopTaunting();
	}

	if ( IsLookingAtWeapon() )
	{
		StopLookingAtWeapon();
	}

	bool bBaseClassSwitch = BaseClass::Weapon_Switch_Impl( pWeapon, viewmodelindex );

	// clear any bomb-plant force-duck when switching to any weapon
	if( bBaseClassSwitch )
		m_bDuckOverride = false;

	return bBaseClassSwitch;
}

class CCSPlayerResourcePlayer : public CCSPlayerResource { friend class CCSPlayer; };
CWeaponCSBase* CCSPlayer::GetActiveCSWeapon() const
{
	CWeaponCSBase *csWeapon = entity_cast<CWeaponCSBase>( GetActiveWeapon( ) );
	/** Removed for partner depot **/
	return csWeapon;
}

void CCSPlayer::LogTriggerPulls()
{
	if( !(m_nButtons & IN_ATTACK ) )
	{
		m_triggerPulled = false;
	}
	else if( !m_triggerPulled )
	{
		// we are pulling a trigger, and we weren't already pulling it.
		m_triggerPulled = true;
		m_triggerPulls++;
	}
}

void CCSPlayer::PreThink_Impl()
{
	BaseClass::PreThink_Impl();
	if ( m_bAutoReload )
	{
		m_bAutoReload = false;
		m_nButtons |= IN_RELOAD;
	}
	LogTriggerPulls();

	if ( m_afButtonLast != m_nButtons )
		m_flLastAction = gpGlobals->curtime;

	if ( g_fGameOver )
		return;

	// Quest update from matchmaking data
	// TODO: Valve official servers only?
	// TODO: Send quest id too?
	CCSGameRules::CQMMPlayerData_t* pQMM = nullptr;
	if( m_uiAccountId && CSGameRules() )
	{
		pQMM = CSGameRules()->QueuedMatchmakingPlayersDataFind( m_uiAccountId );
	}

	State_PreThink();

	if ( m_pHintMessageQueue )
		m_pHintMessageQueue->Update();

	//Reset bullet force accumulator, only lasts one frame
	m_vecTotalBulletForce = vec3_origin;

	if ( mp_autokick.GetBool() && !IsBot() && !IsHLTV() && !IsAutoKickDisabled() )
	{
		if ( this != UTIL_GetLocalPlayerOrListenServerHost() )
		{
			if ( gpGlobals->curtime - m_flLastAction > CSGameRules()->GetRoundLength() * 2 )
			{
				UTIL_ClientPrintAll( HUD_PRINTCONSOLE, "#Game_idle_kick", CFmtStr( "#ENTNAME[%d]%s", entindex(), GetPlayerName() ) );
				engine->ServerCommand( UTIL_VarArgs( "kickid_ex %d %d %s\n", GetUserID(), CSGameRules()->IsPlayingOffline() ? 0 : 1, "Player idle" ) );
				m_flLastAction = gpGlobals->curtime;
			}
		}
	}

	if ( m_flDominateEffectDelayTime > -1 && m_flDominateEffectDelayTime <= gpGlobals->curtime && m_hDominateEffectPlayer.Get() )
	{
		CCSPlayer *pOtherPlayer = entity_cast<CCSPlayer>( m_hDominateEffectPlayer.Get() );
		if ( pOtherPlayer )
		{
			int victimEntIndex = pOtherPlayer->entindex();
			int killerEntIndex = entindex();

			if ( IsPlayerDominated( victimEntIndex ) )
			{
				//PlayerStats_t statsVictim = CCS_GameStats.FindPlayerStats( pOtherPlayer );
				int iKills = CCS_GameStats.FindPlayerStats( pOtherPlayer ).statsKills.iNumKilledByUnanswered[killerEntIndex];
				CFmtStr fmtPrintEntName( "#ENTNAME[%d]%s", pOtherPlayer->entindex(), pOtherPlayer->GetPlayerName() );
				if ( CS_KILLS_FOR_DOMINATION == iKills )
				{
					ClientPrint( this, HUD_PRINTTALK, "#Player_You_Are_Now_Dominating", fmtPrintEntName.Access() );
				}
				else
				{
					ClientPrint( this, HUD_PRINTTALK, "#Player_You_Are_Still_Dominating", fmtPrintEntName.Access() );
				}
				// Play gun game domination sound
				CRecipientFilter filter;
				filter.AddRecipient( this );
				EmitSound( filter, entindex(), "Music.GG_Dominating" );

				// have this player brag to his team about dominating someone
				Radio( "NiceShot"/*"OnARollBrag"*/ );
			}
		}
		m_flDominateEffectDelayTime = -1;
		m_hDominateEffectPlayer = nullptr;
	}

	++ m_nTicksSinceLastPlaceUpdate;
	// No reason to update this every tick! Once per second is good enough
	if ( m_nTicksSinceLastPlaceUpdate > 30 )
	{
		m_nTicksSinceLastPlaceUpdate = 0;
		// CS would like their players to continue to update their LastArea since it is displayed in the hud voice chat UI
		// But we won't do the population tracking while dead.
		// We need to check simple line of sight to make sure we don't grab nav areas from floors under us if we're slightly off
		// the nav mesh up above.
		const bool checkLOSToGround  = true;
		CNavArea *area = TheNavMesh->GetNavArea( WorldSpaceCenter(), 1000, checkLOSToGround );
		if ( area && area != m_lastNavArea )
		{
			m_lastNavArea = area;
			if ( area->GetPlace() != UNDEFINED_PLACE )
			{
				const char *placeName = TheNavMesh->PlaceToName( area->GetPlace() );
				if ( placeName && *placeName )
				{
					V_strncpy( m_szLastPlaceName.GetForModify(), placeName, MAX_PLACE_NAME_LENGTH );
				}
			}
		}
	}
}

void CCSPlayer::MoveToNextIntroCamera()
{
	m_pIntroCamera = gEntList.FindEntityByClassname( m_pIntroCamera, "point_viewcontrol" );

	// if m_pIntroCamera is NULL we just were at end of list, start searching from start again
	if(!m_pIntroCamera )
		m_pIntroCamera = gEntList.FindEntityByClassname(m_pIntroCamera, "point_viewcontrol" );

	// find the target
	CBaseEntity *Target = nullptr;

	if( m_pIntroCamera )
	{
		Target = gEntList.FindEntityByName( nullptr, STRING(m_pIntroCamera->m_target ) );
	}

	// if we still couldn't find a camera, goto T spawn
	if(!m_pIntroCamera )
		m_pIntroCamera = gEntList.FindEntityByClassname(m_pIntroCamera, "info_player_terrorist" );

	SetViewOffset( vec3_origin );	// no view offset
	UTIL_SetSize( this, vec3_origin, vec3_origin ); // no bbox

	if( !Target ) //if there are no cameras(or the camera has no target, find a spawn point and black out the screen
	{
		if ( m_pIntroCamera.IsValid() )
			SetAbsOrigin( m_pIntroCamera->GetAbsOrigin() + VEC_VIEW );

		SetAbsAngles( QAngle( 0, 0, 0 ) );

		m_pIntroCamera = nullptr;  // never update again
		return;
	}

	Vector vCamera = Target->GetAbsOrigin() - m_pIntroCamera->GetAbsOrigin();
	Vector vIntroCamera = m_pIntroCamera->GetAbsOrigin();

	VectorNormalize( vCamera );

	QAngle CamAngles;
	VectorAngles( vCamera, CamAngles );

	SetAbsOrigin( vIntroCamera );
	SetAbsAngles( CamAngles );
	SnapEyeAngles( CamAngles );
	m_fIntroCamTime = gpGlobals->curtime + 6;
}

class NotVIP
{
public:
	bool operator()( CBasePlayer *player )
	{
		CCSPlayer *csPlayer = static_cast< CCSPlayer * >(player );
		csPlayer->MakeVIP( false );

		return true;
	}
};

// Expose the VIP selection to plugins, since we don't have an official VIP mode.  This
// allows plugins to access the (limited ) VIP functionality already present (scoreboard
// identification and radar color ).
static void cs_make_vip( const CCommand &args );
static ConCommand cs_make_vip_command( side_registry(), "cs_make_vip", cs_make_vip, "Marks a player as the VIP" );
static void cs_make_vip( const CCommand &args )
{
	if ( !UTIL_IsCommandIssuedByServerAdmin() )
		return;

	if ( args.ArgC() != 2 )
	{
		return;
	}

	CCSPlayer *player = static_cast< CCSPlayer * >(UTIL_PlayerByIndex( std::atoi( args[1] ) ) );
	if ( !player )
	{
		// Invalid value clears out VIP
		NotVIP notVIP;
		ForEachPlayer( notVIP );
		return;
	}

	player->MakeVIP( true );
}

void CCSPlayer::MakeVIP( bool isVIP )
{
	if ( isVIP )
	{
		NotVIP notVIP;
		ForEachPlayer( notVIP );
	}
	m_isVIP = isVIP;
}

bool CCSPlayer::IsVIP() const
{
	return m_isVIP;
}

void CCSPlayer::DropShield( void )
{
}

void CCSPlayer::SetShieldDrawnState( bool bState )
{
}

bool CCSPlayer::CSWeaponDrop(CBaseCombatWeapon *pWeapon, bool bDropShield, bool bThrowForward)
{
	Vector vTossPos = WorldSpaceCenter();
	if (bThrowForward)
	{
		Vector vForward;
		AngleVectors(EyeAngles(), &vForward, nullptr, nullptr);
		vTossPos = vTossPos + vForward * 100;
	}
	return CSWeaponDrop( pWeapon, vTossPos, bDropShield );
}

bool CCSPlayer::CSWeaponDrop( CBaseCombatWeapon *pWeapon, Vector targetPos, bool bDropShield )
{
	bool bSuccess = false;

	CWeaponCSBase *pCSWeapon = entity_cast<CWeaponCSBase>( pWeapon );

	if ( pWeapon )
		pWeapon->ShowWeaponWorldModel( false );

	if (  mp_death_drop_gun.GetInt() == 0 && pCSWeapon && !pCSWeapon->IsA( WEAPON_C4 ))
	{
		if ( pWeapon )
			UTIL_Remove( pWeapon );

		UpdateAddonBits();
		return true;
	}

	if ( HasShield() && bDropShield == true )
	{
		DropShield();
		return true;
	}

	if ( pWeapon )
	{

		Weapon_Drop( pWeapon, &targetPos, nullptr );

		pWeapon->SetSolidFlags( FSOLID_NOT_STANDABLE | FSOLID_TRIGGER | FSOLID_USE_TRIGGER_BOUNDS );
		pWeapon->SetMoveCollide( MOVECOLLIDE_FLY_BOUNCE );

		if( pCSWeapon )
		{
			// Track which player was owner of this weapon ( needed to track kills with enemy weapon stats )
			pCSWeapon->AddPriorOwner( this );

			pCSWeapon->SetModel( pCSWeapon->GetWorldDroppedModel() );

			// set silencer bodygroup
			if ( pCSWeapon->HasSilencer() )
			{
				pCSWeapon->SetBodygroup( pCSWeapon->FindBodygroupByName( "silencer" ), pCSWeapon->IsSilenced() ? 0 : 1 );
			}

			//Find out the index of the ammo type
			int iAmmoIndex = pCSWeapon->GetPrimaryAmmoType();

			//If it has an ammo type, find out how much the player has
			if( iAmmoIndex != -1 )
			{
				// Check to make sure we don't have other weapons using this ammo type
				bool bAmmoTypeInUse = false;
				if ( IsAlive() && GetHealth() > 0 )
				{
					for ( int i=0; i<MAX_WEAPONS; ++i )
					{
						CBaseCombatWeapon *pOtherWeapon = GetWeapon( i );
						if ( pOtherWeapon && pOtherWeapon != pWeapon && pOtherWeapon->GetPrimaryAmmoType() == iAmmoIndex )
						{
							bAmmoTypeInUse = true;
							break;
						}
					}
				}

				if ( !bAmmoTypeInUse )
				{
					int iAmmoToDrop = GetAmmoCount( iAmmoIndex );

					// only add 1 ammo to dropped grenades
					if( pCSWeapon->GetWeaponType() == WEAPONTYPE_GRENADE )
						iAmmoToDrop = 0;

//					//Add this much to the dropped weapon
//					pCSWeapon->SetExtraAmmoCount( iAmmoToDrop );

					//Remove all ammo of this type from the player
					SetAmmoCount( 0, iAmmoIndex );
				}
			}

			//record this time as when this weapon was last dropped
			pCSWeapon->m_flDroppedAtTime = gpGlobals->curtime;
		}

		//=========================================
		// Teleport the weapon to the player's hand
		//=========================================
		int iBIndex = -1;
		int iWeaponBoneIndex = -1;

		MDLCACHE_CRITICAL_SECTION();

		if ( !m_bUseNewAnimstate )
		{

			// now we use the weapon_bone to drop the item from.  Previously we were incorrectly using the root position from the character
			iBIndex = LookupBone( "ValveBiped.weapon_bone" );
			iWeaponBoneIndex = pWeapon->LookupBone( "ValveBiped.weapon_bone" );

			// dkorus: If we hit this assert, the model changed and we no longer have a valid "ValveBiped.weapon_bone" to use for our weapon drop position
			//		   This code will have to change to match the new bone name
			contract_assert( ( iBIndex != -1 ) && "Missing weapon bone from player!  Make sure the bone exists and or that the string is updated." );

			if ( iBIndex == -1 || iWeaponBoneIndex == -1 )
			{
				iBIndex = LookupBone( "ValveBiped.Bip01_R_Hand" );
				iWeaponBoneIndex = 0; // use the root
			}

			if ( iBIndex != -1 )
			{
				Vector origin;
				QAngle angles;
				matrix3x4_t transform;

				// Get the transform for the weapon bonetoworldspace in the NPC
				GetBoneTransform( iBIndex, transform );

				// find offset of root bone from origin in local space
				// Make sure we're detached from hierarchy before doing this!!!
				pWeapon->StopFollowingEntity();
				MatrixAngles( transform, angles, origin );

				pWeapon->SetAbsOrigin( Vector( 0, 0, 0 ) );
				pWeapon->SetAbsAngles( QAngle( 0, 0, 0 ) );
				pWeapon->InvalidateBoneCache();
				matrix3x4_t rootLocal;
				pWeapon->GetBoneTransform( iWeaponBoneIndex, rootLocal );

				// invert it
				matrix3x4_t rootInvLocal;
				MatrixInvert( rootLocal, rootInvLocal );

				matrix3x4_t weaponMatrix;
				ConcatTransforms( transform, rootInvLocal, weaponMatrix );
				MatrixAngles( weaponMatrix, angles, origin );

				// run a hull trace to prevent throwing guns through walls or world geometry
				trace_t trDropTrace;
				UTIL_TraceHull( EyePosition(), origin, Vector( -5, -5, -5 ), Vector( 5, 5, 5 ), MASK_SOLID, this, COLLISION_GROUP_PLAYER_MOVEMENT, &trDropTrace );
				if ( trDropTrace.fraction != 1.0 )
				{
					////uncomment to see debug visualization
					//debugoverlay->AddBoxOverlay( origin, Vector(-5,-5,-5), Vector(5,5,5), QAngle(0,0,0), 0,200,0,128, 4.0f );
					//debugoverlay->AddBoxOverlay( EyePosition(), Vector(-5,-5,-5), Vector(5,5,5), QAngle(0,0,0), 200,0,0,128, 4.0f );
					//debugoverlay->AddLineOverlay( EyePosition(), origin, 255,0,0, true, 4.0f );

					// move the weapon drop position to a valid point between the player's eyes (assumed valid) and their right hand (assumed invalid)
					origin -= (( origin - EyePosition() ) * trDropTrace.fraction);

					//debugoverlay->AddBoxOverlay( origin, Vector(-5,-5,-5), Vector(5,5,5), QAngle(0,0,0), 0,0,200,128, 4.0f );
				}

				pWeapon->Teleport( &origin, &angles, nullptr );

				//Have to teleport the physics object as well
				IPhysicsObject *pWeaponPhys = pWeapon->VPhysicsGetObject();

				if( pWeaponPhys )
				{
					Vector vPos;
					QAngle vAngles;

					pWeaponPhys->GetPosition( &vPos, &vAngles );
					pWeaponPhys->SetPosition( vPos, vAngles, true );

					AngularImpulse	angImp(0,0,0 );
					Vector vecAdd = (GetAbsVelocity() * 0.5f) + Vector( 0, 0, 110 );
					pWeaponPhys->AddVelocity( &vecAdd, &angImp );
				}
			}

		}
		else
		{
			contract_assert( pWeapon->GetModel() );

			Vector vecWeaponThrowFromPos = EyePosition();
			QAngle angWeaponThrowFromAngle = EyeAngles();

			int nPlayerRightHandAttachment = LookupAttachment( "weapon_hand_R" );
			if ( nPlayerRightHandAttachment != -1 )
			{
				bool bAttachSuccess = GetAttachment( nPlayerRightHandAttachment, vecWeaponThrowFromPos );
				contract_assert( bAttachSuccess ); bAttachSuccess;
			}
			else
			{
				DevWarning( "Warning: Can't find player's right hand attachment! [weapon_hand_R]\n" );
			}

			pWeapon->StopFollowingEntity();

			// run a hull trace to prevent throwing guns through walls or world geometry
			// Note we do a conservative trace here that blocks against more stuff than is absolutely necessary
			// (we could figure out what kind of object is being thrown, and use a different trace based on that,
			// but it doesn't really matter since it will just move the drop point slightly back towards your head)
			trace_t trDropTrace;
			UTIL_TraceHull( EyePosition(), vecWeaponThrowFromPos, Vector( -5, -5, -5 ), Vector( 5, 5, 5 ), MASK_PLAYERSOLID|CONTENTS_GRENADECLIP, this, COLLISION_GROUP_PLAYER_MOVEMENT, &trDropTrace );
			if ( trDropTrace.fraction != 1.0 )
			{

				//uncomment to see debug visualization
				//debugoverlay->AddBoxOverlay( vecWeaponThrowFromPos, Vector(-5,-5,-5), Vector(5,5,5), QAngle(0,0,0), 0,200,0,128, 4.0f );
				//debugoverlay->AddBoxOverlay( EyePosition(), Vector(-5,-5,-5), Vector(5,5,5), QAngle(0,0,0), 200,0,0,128, 4.0f );
				//debugoverlay->AddLineOverlay( EyePosition(), vecWeaponThrowFromPos, 255,0,0, true, 4.0f );

				// move the weapon drop position to a valid point between the player's eyes (assumed valid) and their right hand (assumed invalid)
				vecWeaponThrowFromPos -= (( vecWeaponThrowFromPos - EyePosition() ) * trDropTrace.fraction);
			}

			//debugoverlay->AddBoxOverlay( vecWeaponThrowFromPos, Vector(-1,-1,-1), Vector(1,1,1), QAngle(0,0,0), 0,0,200,128, 4.0f );

			pWeapon->SetAbsOrigin( vecWeaponThrowFromPos );
			pWeapon->SetAbsAngles( angWeaponThrowFromAngle );

			if ( pWeapon->m_hWeaponWorldModel.Get() )
				pWeapon->Teleport( &vecWeaponThrowFromPos, &angWeaponThrowFromAngle, nullptr );

			//Have to teleport the physics object as well
			IPhysicsObject *pWeaponPhys = pWeapon->VPhysicsGetObject();

			if( pWeaponPhys )
			{
				Vector vPos;
				QAngle vAngles;

				pWeaponPhys->GetPosition( &vPos, &vAngles );
				pWeaponPhys->SetPosition( vPos, vAngles, true );

				AngularImpulse	angImp(0,0,0 );
				Vector vecAdd = (GetAbsVelocity() * 0.5f) + Vector( 0, 0, 110 );
				pWeaponPhys->AddVelocity( &vecAdd, &angImp );
			}
		}

		bSuccess = true;
	}

	UpdateAddonBits();

	return bSuccess;
}

// PiMoN: reverse-engineered from release binaries
void CCSPlayer::TransferInventory( CCSPlayer* pTargetPlayer )
{
	pTargetPlayer->RemoveAllItems(true);

	for (int i = 0; i < MAX_WEAPONS; i++)
	{
		CBaseCombatWeapon* pWeapon = entity_cast<CBaseCombatWeapon>(GetWeapon(i));
		if (pWeapon && ((pWeapon->GetWpnData().iFlags & ITEM_FLAG_EXHAUSTIBLE) == 0 || pWeapon->HasAmmo()))
		{
			// PiMoN: was CEconEntity, changed to CWeaponCSBase for a couple of fixes below
			CWeaponCSBase* pNewWeapon = entity_cast<CWeaponCSBase>(pTargetPlayer->GiveNamedItem(pWeapon->GetName(), 0, pWeapon->GetEconItemView()));
			if (pNewWeapon)
			{
				uint64 verylong = pWeapon->GetOriginalOwnerXuid();
				pNewWeapon->SetOriginalOwnerXuid((uint32)verylong, (uint32)(verylong >> 32));

				// PiMoN: everything below is not part of Valve's code
				pNewWeapon->SetReserveAmmoCount(AMMO_POSITION_PRIMARY, pWeapon->GetReserveAmmoCount(AMMO_POSITION_PRIMARY), true);
				pNewWeapon->SetReserveAmmoCount(AMMO_POSITION_SECONDARY, pWeapon->GetReserveAmmoCount(AMMO_POSITION_SECONDARY), true);
				pNewWeapon->m_iClip1 = pWeapon->m_iClip1;
				pNewWeapon->m_iClip2 = pWeapon->m_iClip2;
				// PiMoN: this also should set silencer, but I don't think that bots ever change it
			}
		}
	}

	if (HasDefuser())
		pTargetPlayer->GiveDefuser();

	pTargetPlayer->SetArmorValue(ArmorValue());
	pTargetPlayer->m_bHasHelmet = m_bHasHelmet;
	pTargetPlayer->m_bHasHeavyArmor = m_bHasHeavyArmor;
	pTargetPlayer->m_bHasNightVision = m_bHasNightVision;
	pTargetPlayer->m_bNightVisionOn = m_bNightVisionOn;
	pTargetPlayer->m_iAccount = m_iAccount;
	pTargetPlayer->m_iAccountMoneyEarnedForNextRound = m_iAccountMoneyEarnedForNextRound;

	if (dev_reportmoneychanges.GetBool())
	{
		Msg("-- %s\t\t\t(total: %d)\tTransferInventory to %s\n", GetPlayerName(), (int)pTargetPlayer->m_iAccount, pTargetPlayer->GetPlayerName());
	}

	// as part of transferring inventory, remove what WE have
	SetArmorValue( 0 );
	m_bHasHelmet = false;
	m_bHasHeavyArmor = false;
	m_bHasNightVision = false;
	m_bNightVisionOn = false;

	RemoveAllItems( true );
}

bool CCSPlayer::DropWeaponSlot( int nSlot, bool fromDeath )
{
	bool bSuccess = false;

	CWeaponCSBase *pWeapon = static_cast< CWeaponCSBase* >( Weapon_GetSlot( nSlot ) );
	if ( pWeapon )
	{
		bSuccess = CSWeaponDrop( pWeapon, false );

		// UNDONE!
		// The idea here was to add progressive permanent wear to a weapon
		// This was a really inefficient way to deal with this in the first place
		// Also ends up creating a new weapon which caused the weapon to unequip
		/*if ( fromDeath && bSuccess )
		{
			CAttributeContainer *pAttributeContainer = pWeapon->GetAttributeContainer();
			if ( pAttributeContainer )
			{
				CEconItemView *pItem = pAttributeContainer->GetItem();
				if ( pItem )
				{
					if ( pItem->GetItemID() > 0 )
					{
						CSingleUserRecipientFilter filter( this );
						filter.MakeReliable();

						ks::net::CCSUsrMsg_ItemDrop msg;
						msg.itemid = pItem->GetItemID();
						msg.death = true;
						SendUserMessage( filter, ks::net::CS_UM_ItemDrop, msg );
					}
				}
			}
		}*/
	}

	return bSuccess;
}

bool CCSPlayer::HasPrimaryWeapon( void )
{
	bool bSuccess = false;

	CBaseCombatWeapon *pWeapon = Weapon_GetSlot( WEAPON_SLOT_RIFLE );

	if ( pWeapon )
	{
		bSuccess = true;
	}

	return bSuccess;
}

bool CCSPlayer::HasSecondaryWeapon( void )
{
	bool bSuccess = false;

	CBaseCombatWeapon *pWeapon = Weapon_GetSlot( WEAPON_SLOT_PISTOL );
	if ( pWeapon )
	{
		bSuccess = true;
	}

	return bSuccess;
}

uint32 CCSPlayer::RecalculateCurrentEquipmentValue( void )
{
	m_unCurrentEquipmentValue = 0;
	return m_unCurrentEquipmentValue;
}

void CCSPlayer::UpdateFreezetimeEndEquipmentValue( void )
{
	m_unFreezetimeEndEquipmentValue = m_unCurrentEquipmentValue;
}

/*void CCSPlayer::UpdateAppearanceIndex( void )
{
	static const char *pchRandomHeadName = "ctm_head_random";
	static const CCStrike15ItemDefinition *pRandomAppearanceDef = static_cast<const CCStrike15ItemDefinition *>( GetItemSchema()->GetItemDefinitionByName( pchRandomHeadName ) );

	if ( IsControllingBot() && GetControlledBot() )
	{
		m_unAppearanceIndex = GetControlledBot()->m_unAppearanceIndex;
		return;
	}

	const char *pAppearance = pchRandomHeadName;

	const CCStrike15ItemDefinition *pDef = static_cast<const CCStrike15ItemDefinition *>( GetItemSchema()->GetItemDefinitionByName( pAppearance ) );
	if ( !pDef || !AreSlotsConsideredIdentical( pDef->GetLoadoutSlot( GetTeamNumber() ), LOADOUT_POSITION_APPEARANCE ) )
	{
		pDef = pRandomAppearanceDef;
	}

	if ( pDef )
	{
		if ( pDef == pRandomAppearanceDef )
		{
			std::vector< const CCStrike15ItemDefinition* > vecAppearances;

			// Make a list of all appearances and randomly choose
			const CEconItemSchema::ItemDefinitionMap_t &mapItems = GetItemSchema()->GetItemDefinitionMap();
			FOR_EACH_MAP_FAST( mapItems, i )
			{
				const CCStrike15ItemDefinition *pItemDef = static_cast<const CCStrike15ItemDefinition *>( mapItems[ i ] );
				if ( !pItemDef->IsHidden() && pItemDef != pRandomAppearanceDef &&
					 AreSlotsConsideredIdentical( pItemDef->GetLoadoutSlot( GetTeamNumber() ), LOADOUT_POSITION_APPEARANCE ) )
				{
					vecAppearances.AddToTail( pItemDef );
				}
			}

			if ( vecAppearances.Count() > 0 )
			{
				pDef = vecAppearances[ RandomInt( 0, vecAppearances.Count() - 1 ) ];
			}
		}

		m_unAppearanceIndex = pDef->GetDefinitionIndex();
	}
}*/

bool CCSPlayer::BAttemptToBuyCheckSufficientBalance( int nCostOfPurchaseToCheck, bool bClientPrint )
{
	if ( GetAccountBalance() - m_iAccountMoneyEarnedForNextRound < nCostOfPurchaseToCheck )
	{
		if ( !m_bIsInAutoBuy && !m_bIsInRebuy )
		{
			if ( ( m_iAccountMoneyEarnedForNextRound <= 0 ) || ( GetAccountBalance() < nCostOfPurchaseToCheck ) )	// simply not enough money
				ClientPrint( this, HUD_PRINTCENTER, "#Not_Enough_Money" );
			else // money has been earned that is only useful next round, inform the user about that case separately
				ClientPrint( this, HUD_PRINTCENTER, "#Not_Enough_Money_NextRound", CFmtStr( "%d", m_iAccountMoneyEarnedForNextRound ) );
		}
		return false;
	}
	else
		return true;
}

BuyResult_e CCSPlayer::AttemptToBuyVest( void )
{
	int iKevlarPrice = ITEM_PRICE_KEVLAR;

	if ( ArmorValue() >= 100 )
	{
		if( !m_bIsInAutoBuy && !m_bIsInRebuy )
			ClientPrint( this, HUD_PRINTCENTER, "#Already_Have_Kevlar" );
		return BUY_ALREADY_HAVE;
	}
	else if ( !BAttemptToBuyCheckSufficientBalance( iKevlarPrice ) )
	{
		return BUY_CANT_AFFORD;
	}
	else
	{
		if ( m_bHasHelmet )
		{
			if( !m_bIsInAutoBuy && !m_bIsInRebuy )
				ClientPrint( this, HUD_PRINTCENTER, "#Already_Have_Helmet_Bought_Kevlar" );
		}

		IGameEvent * event = gameeventmanager->CreateEvent( "item_pickup" );
		if( event )
		{
			event->SetInt( "userid", GetUserID() );
			event->SetString( "item", "vest" );
			event->SetBool( "silent", false );
			gameeventmanager->FireEvent( event );
		}

		EmitSound( "Player.PickupWeapon" );

		const char* szKevlarName = "item_kevlar";
		GiveNamedItem( szKevlarName );
		AddAccount( -iKevlarPrice, true, true, szKevlarName );
		return BUY_BOUGHT;
	}
}

//************************************
// Try to buy kevlar vest + helmet
//************************************
BuyResult_e CCSPlayer::AttemptToBuyAssaultSuit( void )
{
	int iPrice = GetWeaponPrice( ITEM_ASSAULTSUIT );

	// process the result
	if ( !BAttemptToBuyCheckSufficientBalance( iPrice ) )
	{
		return BUY_CANT_AFFORD;
	}

	bool bHasFullArmor = ArmorValue() >= 100;

	// special messaging
	if( !m_bIsInAutoBuy && !m_bIsInRebuy )
	{
		if ( bHasFullArmor && m_bHasHelmet )
		{
			ClientPrint( this, HUD_PRINTCENTER, "#Already_Have_Kevlar_Helmet" );
		}
		else if ( bHasFullArmor && !m_bHasHelmet )
		{
			ClientPrint( this, HUD_PRINTCENTER, "#Already_Have_Kevlar_Bought_Helmet" );
		}
		else if ( !bHasFullArmor && m_bHasHelmet )
		{
			ClientPrint( this, HUD_PRINTCENTER, "#Already_Have_Helmet_Bought_Kevlar" );
			iPrice = ITEM_PRICE_KEVLAR;
		}
	}
	if ( /*bHasFullArmor && */m_bHasHelmet )
	{
		return BUY_ALREADY_HAVE;
	}

	IGameEvent * event = gameeventmanager->CreateEvent( "item_pickup" );
	if( event )
	{
		event->SetInt( "userid", GetUserID() );
		event->SetString( "item", "vesthelm" );
		event->SetBool( "silent", false );
		gameeventmanager->FireEvent( event );
	}

	EmitSound( "Player.PickupWeapon" );

	const char* szAssaultSuitName = "item_assaultsuit";
	GiveNamedItem( szAssaultSuitName );
	AddAccount( -iPrice, true, true, szAssaultSuitName );
	return BUY_BOUGHT;
}

//************************************
// Try to buy kevlar vest + helmet
//************************************
BuyResult_e CCSPlayer::AttemptToBuyHeavyAssaultSuit( void )
{
	int iPrice = GetWeaponPrice( ITEM_HEAVYASSAULTSUIT );

	// process the result
	if ( !BAttemptToBuyCheckSufficientBalance( iPrice ) )
	{
		return BUY_CANT_AFFORD;
	}

	bool bHasFullArmor = ArmorValue() >= 200;

	// special messaging
	if( !m_bIsInAutoBuy && !m_bIsInRebuy )
	{
		if ( bHasFullArmor && m_bHasHelmet )
		{
			ClientPrint( this, HUD_PRINTCENTER, "#Already_Have_Kevlar_Helmet" );
		}
		else if ( bHasFullArmor && !m_bHasHelmet )
		{
			ClientPrint( this, HUD_PRINTCENTER, "#Already_Have_Kevlar_Bought_Helmet" );
		}
		else if ( !bHasFullArmor && m_bHasHelmet )
		{
			ClientPrint( this, HUD_PRINTCENTER, "#Already_Have_Helmet_Bought_Kevlar" );
			iPrice = ITEM_PRICE_KEVLAR;
		}
	}
// 	if ( /*bHasFullArmor && */m_bHasHelmet )
// 	{
// 		return BUY_ALREADY_HAVE;
// 	}

	IGameEvent * event = gameeventmanager->CreateEvent( "item_pickup" );
	if( event )
	{
		event->SetInt( "userid", GetUserID() );
		event->SetString( "item", "heavyarmor" );
		event->SetBool( "silent", false );
		gameeventmanager->FireEvent( event );
	}

	EmitSound( "Player.PickupWeapon" );

	const char* szAssaultSuitName = "item_heavyassaultsuit";
	GiveNamedItem( szAssaultSuitName );
	AddAccount( -iPrice, true, true, szAssaultSuitName );
	return BUY_BOUGHT;
}

BuyResult_e CCSPlayer::AttemptToBuyDefuser( void )
{
	CCSGameRules *MPRules = CSGameRules();

	if( ( GetTeamNumber() == TEAM_CT ) && MPRules->IsBombDefuseMap() || MPRules->IsHostageRescueMap() )
	{
		if ( HasDefuser() )		// prevent this guy from buying more than 1 Defuse Kit
		{
			if( !m_bIsInAutoBuy && !m_bIsInRebuy )
				ClientPrint( this, HUD_PRINTCENTER, "#Already_Have_One" );
			return BUY_ALREADY_HAVE;
		}
		else if ( !BAttemptToBuyCheckSufficientBalance( ITEM_PRICE_DEFUSEKIT )  )
		{
			return BUY_CANT_AFFORD;
		}
		else
		{
			GiveDefuser();

//			CBroadcastRecipientFilter filter;
// 			EmitSound( filter, entindex(), "Player.PickupWeapon" );

			if ( CSGameRules()->IsHostageRescueMap() )
				AddAccount( -ITEM_PRICE_DEFUSEKIT, true, true, "item_cutters" );
			else
				AddAccount( -ITEM_PRICE_DEFUSEKIT, true, true, "item_defuser" );

			return BUY_BOUGHT;
		}
	}

	return BUY_NOT_ALLOWED;
}

BuyResult_e CCSPlayer::AttemptToBuyNightVision( void )
{
	int iNVGPrice = ITEM_PRICE_NVG;

	if ( m_bHasNightVision == true )
	{
		if( !m_bIsInAutoBuy && !m_bIsInRebuy )
			ClientPrint( this, HUD_PRINTCENTER, "#Already_Have_One" );
		return BUY_ALREADY_HAVE;
	}
	else if ( !BAttemptToBuyCheckSufficientBalance( iNVGPrice ) )
	{
		return BUY_CANT_AFFORD;
	}
	else
	{
//			CBroadcastRecipientFilter filter;
// 		EmitSound( filter, entindex(), "Player.PickupWeapon" );

		m_bHasNightVision = true;

		AddAccount( -iNVGPrice, true, true, "weapon_nvg" );

		IGameEvent * event = gameeventmanager->CreateEvent( "item_pickup" );
		if( event )
		{
			event->SetInt( "userid", GetUserID() );
			event->SetString( "item", "nvgs" );
			event->SetBool( "silent", false );
			gameeventmanager->FireEvent( event );
		}

		EmitSound( "Player.PickupWeapon" );

		if ( !(m_iDisplayHistoryBits & DHF_NIGHTVISION ) )
		{
			HintMessage( "#Hint_use_nightvision", false );
			m_iDisplayHistoryBits |= DHF_NIGHTVISION;
		}
		return BUY_BOUGHT;
	}
}

// Handles the special "buy" alias commands we're creating to accommodate the buy
// scripts players use (now that we've rearranged the buy menus and broken the scripts )
BuyResult_e CCSPlayer::HandleCommand_Buy( const char *item, int nPos, bool bAddToRebuy/* = true */  )
{
	bAddToRebuy = ( bAddToRebuy && !m_bIsInRebuy ); // Only addtorebuy if bAddToRebuy is default and we're not in rebuy.

	if ( StringIsEmpty( item ) )
	{
		CEconItemView *pItem = Inventory()->GetItemInLoadout( GetTeamNumber(), nPos );
		if ( pItem && pItem->IsValid() )
		{
			item = pItem->GetItemDefinition()->GetDefinitionName();
		}
	}

	BuyResult_e result = HandleCommand_Buy_Internal( item, nPos, bAddToRebuy );
	if (result == BUY_BOUGHT )
	{
		m_bMadePurchseThisRound = true;
		CCS_GameStats.IncrementStat(this, CSSTAT_ITEMS_PURCHASED, 1 );

		// strip "weapon_" from the weapon class name
		const char *item_name = item;
		if ( IsWeaponClassname( item_name ) )
		{
			item_name += WEAPON_CLASSNAME_PREFIX_LENGTH;
		}

		IGameEvent * event = gameeventmanager->CreateEvent( "item_purchase" );
		if ( event )
		{
			event->SetInt( "userid", GetUserID() );
			event->SetInt( "team", GetTeamNumber() );
			event->SetString( "weapon", item_name );
			gameeventmanager->FireEvent( event );
		}

		if ( CSGameRules() && CSGameRules()->IsPlayingGunGameDeathmatch() )
			AddAccount( 9999, false, false );
	}
	return result;
}

BuyResult_e CCSPlayer::HandleCommand_Buy_Internal( const char * wpnName, int nPos, bool bAddToRebuy/* = true */ )
{
	char itemNameUsed[ 256 ];

	BuyResult_e result = CanPlayerBuy( false ) ? BUY_PLAYER_CANT_BUY : BUY_INVALID_ITEM; // set some defaults

	// translate the new weapon names to the old ones that are actually being used.
	wpnName = GetTranslatedWeaponAlias( wpnName );

	CEconItemView *pItem = Inventory()->GetItemInLoadoutFilteredByProhibition( GetTeamNumber(), nPos );

	CSWeaponID weaponId = WEAPON_NONE;
	const CCSWeaponInfo* pWeaponInfo = nullptr;
	if ( pItem && pItem->IsValid() )
	{
		weaponId = WeaponIdFromString( pItem->GetStaticData()->GetItemClass() );
		if ( weaponId == WEAPON_NONE )
			return BUY_INVALID_ITEM;

		pWeaponInfo = GetWeaponInfo( weaponId );
	}
	else
	{
		weaponId = AliasToWeaponID( wpnName );
		pWeaponInfo = GetWeaponInfo( weaponId );
	}

	if ( pWeaponInfo == nullptr )
	{
		if ( V_stricmp( itemNameUsed, "primammo" ) == 0 )
		{
			result = AttemptToBuyAmmo( 0 );
		}
		else if ( V_stricmp( itemNameUsed, "secammo" ) == 0 )
		{
			result = AttemptToBuyAmmo( 1 );
		}
	}
	else
	{
		if( !CanPlayerBuy( true ) )
		{
			return BUY_PLAYER_CANT_BUY;
		}

		AcquireResult::Type acquireResult = CanAcquire( weaponId, AcquireMethod::Buy, pItem );
		switch ( acquireResult )
		{
		case AcquireResult::Allowed:
			break;

		case AcquireResult::AlreadyOwned:
		case AcquireResult::ReachedGrenadeTotalLimit:
		case AcquireResult::ReachedGrenadeTypeLimit:
			if( !m_bIsInAutoBuy && !m_bIsInRebuy )
				ClientPrint( this, HUD_PRINTCENTER, "#Cannot_Carry_Anymore" );
			return BUY_ALREADY_HAVE;

		case AcquireResult::NotAllowedByTeam:
			if ( !m_bIsInAutoBuy && !m_bIsInRebuy && pWeaponInfo->GetWrongTeamMsg()[0] != 0 )
			{
				ClientPrint( this, HUD_PRINTCENTER, "#Alias_Not_Avail", pWeaponInfo->GetWrongTeamMsg() );
			}
			return BUY_NOT_ALLOWED;

		case AcquireResult::NotAllowedByProhibition:

			return BUY_NOT_ALLOWED;

		default:
			// other unhandled reason
			return BUY_NOT_ALLOWED;
		}

		BuyResult_e equipResult = BUY_INVALID_ITEM;

		if ( weaponId == ITEM_KEVLAR )
		{
			equipResult = AttemptToBuyVest();
		}
		else if ( weaponId == ITEM_ASSAULTSUIT  )
		{
			equipResult = AttemptToBuyAssaultSuit();
		}
		else if ( weaponId == ITEM_HEAVYASSAULTSUIT )
		{
			equipResult = AttemptToBuyHeavyAssaultSuit();
		}
		else if ( weaponId == ITEM_DEFUSER || weaponId == ITEM_CUTTERS )
		{
			equipResult = AttemptToBuyDefuser();
		}
		else if ( weaponId == ITEM_NVG )
		{
			equipResult = AttemptToBuyNightVision();
		}

		if ( equipResult != BUY_INVALID_ITEM )
		{
			if ( equipResult == BUY_BOUGHT )
			{
				if ( bAddToRebuy )
				{
					itemid_t ullItemID = 0;
					if ( pItem )
					{
						pItem->GetItemID() != 0 ? pItem->GetItemID() : pItem->GetFauxItemIDFromDefinitionIndex();
					}
					else
					{
						CEconItemDefinition *pDef = GetItemSchema()->GetItemDefinitionByName( pWeaponInfo->szClassName );
						if ( pDef )
						{
							ullItemID = CombinedItemIdMakeFromDefIndexAndPaint( pDef->GetDefinitionIndex(), 0 );
						}
					}

					AddToRebuy( weaponId, ullItemID );
				}
				m_iWeaponPurchasesThisRound.GetForModify(weaponId)++;
				static_assert( WEAPON_MAX < MAX_WEAPONS );
			}
			return equipResult; // intentional early return here
		}

		bool bPurchase = false;

		// do they have enough money?
		if ( !BAttemptToBuyCheckSufficientBalance( pWeaponInfo->GetWeaponPrice( pItem ) ) )
		{
			return BUY_CANT_AFFORD;
		}
		else // essentially means: ( GetAccountBalance() >= pWeaponInfo->GetWeaponPrice( pItem ) )
		{
			if ( m_lifeState != LIFE_DEAD )
			{
				if ( pWeaponInfo->iSlot == WEAPON_SLOT_PISTOL )
				{
					DropWeaponSlot( WEAPON_SLOT_PISTOL );
				}
				else if ( pWeaponInfo->iSlot == WEAPON_SLOT_RIFLE )
				{
					DropWeaponSlot( WEAPON_SLOT_RIFLE );
				}
			}

			bPurchase = true;
		}

		if ( HasShield() )
		{
			if ( pWeaponInfo->CanBeUsedWithShield() == false )
			{
				return BUY_NOT_ALLOWED;
			}
		}

		if ( bPurchase )
		{
			result = BUY_BOUGHT;

			if ( pWeaponInfo->iSlot == WEAPON_SLOT_PISTOL )
				m_bUsingDefaultPistol = false;

			{
				const char *szWeaponName = pWeaponInfo->szClassName;
				AddAccount( -pWeaponInfo->GetWeaponPrice(), true, true, szWeaponName );
				GiveNamedItem( szWeaponName );
			}
		}
	}

	if ( result == BUY_BOUGHT )
	{
		if ( bAddToRebuy )
		{
			AddToRebuy( weaponId, nPos );
		}
		m_iWeaponPurchasesThisRound.GetForModify(weaponId)++;
	}

	return result;
}

extern ConVar mp_buy_during_immunity;
void CCSPlayer::SetBuyMenuOpen( bool bOpen )
{
	m_bIsBuyMenuOpen = bOpen;

	if ( CanBuyDuringImmunity() )
	{
		if ( bOpen )
			m_fImmuneToGunGameDamageTime += 10;
		else
			m_fImmuneToGunGameDamageTime -= 10;
	}
}

BuyResult_e CCSPlayer::BuyGunAmmo( CBaseCombatWeapon *pWeapon, bool bBlinkMoney )
{
	if ( !CanPlayerBuy( false ) )
	{
		return BUY_PLAYER_CANT_BUY;
	}

	// Ensure that the weapon uses ammo
	int nAmmo = pWeapon->GetPrimaryAmmoType();
	if ( nAmmo == -1 )
	{
		return BUY_ALREADY_HAVE;
	}

	// Can only buy if the player does not already have full ammo
	int maxcarry = pWeapon->GetReserveAmmoMax( AMMO_POSITION_PRIMARY );

	if ( pWeapon->GetReserveAmmoCount( AMMO_POSITION_PRIMARY ) >= maxcarry )
	{
		return BUY_ALREADY_HAVE;
	}

	// Purchase the ammo if the player has enough money
	if ( GetAccountBalance() >= GetCSAmmoDef()->GetCost( nAmmo ) )
	{
		GiveAmmo( GetCSAmmoDef()->GetBuySize( nAmmo ), nAmmo, true );
		AddAccount( -GetCSAmmoDef()->GetCost( nAmmo ), true, true, GetCSAmmoDef()->GetAmmoOfIndex( nAmmo )->pName  );
		return BUY_BOUGHT;
	}

	if ( bBlinkMoney )
	{
		// Not enough money.. let the player know
		if( !m_bIsInAutoBuy && !m_bIsInRebuy )
					ClientPrint( this, HUD_PRINTCENTER, "#Not_Enough_Money" );
	}

	return BUY_CANT_AFFORD;
}

BuyResult_e CCSPlayer::BuyAmmo( int nSlot, bool bBlinkMoney )
{
	if ( !CanPlayerBuy( false ) )
	{
		return BUY_PLAYER_CANT_BUY;
	}

	if ( nSlot < 0 || nSlot > 1 )
	{
		return BUY_INVALID_ITEM;
	}

	// Buy one ammo clip for all weapons in the given slot
	//
	//  nSlot == 1 : Primary weapons
	//  nSlot == 2 : Secondary weapons

	CBaseCombatWeapon *pSlot = Weapon_GetSlot( nSlot );
	if ( !pSlot )
		return BUY_INVALID_ITEM;

	//MIKETODO: shield.
	//if ( player->HasShield() && player->m_rgpPlayerItems[2] )
	//	 pItem = player->m_rgpPlayerItems[2];

	return BuyGunAmmo( pSlot, bBlinkMoney );
}

BuyResult_e CCSPlayer::AttemptToBuyAmmo( int iAmmoType )
{
	contract_assert( iAmmoType == 0 || iAmmoType == 1 );

	BuyResult_e result = BuyAmmo( iAmmoType, true );

	if ( result == BUY_BOUGHT )
	{
		while ( BuyAmmo( iAmmoType, false ) == BUY_BOUGHT )
		{
			// empty loop - keep buying
		}

		return BUY_BOUGHT;
	}

	return result;
}

BuyResult_e CCSPlayer::AttemptToBuyAmmoSingle( int iAmmoType )
{
	return BuyAmmo( iAmmoType, true );
}

void CCSPlayer::InternalAutoBuyAmmo( int nSlot )
{
	CBaseCombatWeapon *pWeapon = Weapon_GetSlot( nSlot );
	if ( pWeapon )
	{
		int nAmmo = pWeapon->GetPrimaryAmmoType();
		if ( nAmmo != -1 )
		{
			int maxAmmo = pWeapon->GetReserveAmmoMax( AMMO_POSITION_PRIMARY );

			if ( pWeapon->GetReserveAmmoCount( AMMO_POSITION_PRIMARY ) < maxAmmo )
			{
				bool playRearmSound = true;

				do
				{
					pWeapon->GiveReserveAmmo( AMMO_POSITION_PRIMARY, GetCSAmmoDef()->GetBuySize( nAmmo ), playRearmSound );
					playRearmSound = false;
				}
				while( pWeapon->GetReserveAmmoCount( AMMO_POSITION_PRIMARY ) < maxAmmo );
			}
		}
	}
}

void CCSPlayer::AutoBuyAmmo( bool bForce )
{
	if ( (sv_autobuyammo.GetBool() || bForce) && ( m_flNextAutoBuyAmmoTime < gpGlobals->curtime ) && (CanPlayerBuy( false ) || CSGameRules()->IsPlayingCoopMission()) )
	{
		// only allow this check to happen every 2 seconds.
		m_flNextAutoBuyAmmoTime = gpGlobals->curtime + SECONDS_BETWEEN_AUTOAMMOBUY_CHECKS - std::fmodf( gpGlobals->curtime - m_flNextAutoBuyAmmoTime, SECONDS_BETWEEN_AUTOAMMOBUY_CHECKS );

		InternalAutoBuyAmmo( WEAPON_SLOT_PISTOL );
		InternalAutoBuyAmmo( WEAPON_SLOT_RIFLE );
	}
}

void CCSPlayer::GuardianForceFillAmmo( void )
{
	if ( CSGameRules()->IsPlayingCoopGuardian() )
	{
		InternalAutoBuyAmmo( WEAPON_SLOT_PISTOL );
		InternalAutoBuyAmmo( WEAPON_SLOT_RIFLE );
	}
}


/**
 * Convert name to RadioType
 */
RadioType NameToRadioEvent( const char *name )
{
	for( int i=0; RadioEventName[i]; ++i )
		if (!stricmp( RadioEventName[i], name ) )
			return static_cast<RadioType>( i );

	return RADIO_INVALID;
}

void CCSPlayer::HandleMenu_Radio1( int slot )
{
	if( m_iRadioMessages < 0 )
		return;

	if( m_flRadioTime > gpGlobals->curtime )
		return;

	m_iRadioMessages--;
	m_flRadioTime = gpGlobals->curtime + 1.5;

	switch ( slot )
	{
		case RADIO_COVER_ME :
			Radio( "Radio.CoverMe",   "#Cstrike_TitlesTXT_Cover_me" );
			break;

		case RADIO_YOU_TAKE_THE_POINT :
			Radio( "Radio.YouTakeThePoint", "#Cstrike_TitlesTXT_You_take_the_point" );
			break;

		case RADIO_HOLD_THIS_POSITION :
			Radio( "Radio.HoldPosition",  "#Cstrike_TitlesTXT_Hold_this_position" );
			break;

		case RADIO_REGROUP_TEAM :
			Radio( "Radio.Regroup",   "#Cstrike_TitlesTXT_Regroup_team" );
			break;

		case RADIO_FOLLOW_ME :
			Radio( "Radio.FollowMe",  "#Cstrike_TitlesTXT_Follow_me" );
			break;

		case RADIO_TAKING_FIRE :
			Radio( "Radio.TakingFire", "#Cstrike_TitlesTXT_Taking_fire" );
			break;
	}

	// tell bots about radio message
	IGameEvent * event = gameeventmanager->CreateEvent( "player_radio" );
	if ( event )
	{
		event->SetInt("userid", GetUserID() );
		event->SetInt("slot", slot );
		gameeventmanager->FireEvent( event );
	}
}

void CCSPlayer::HandleMenu_Radio2( int slot )
{
	if( m_iRadioMessages < 0 )
		return;

	if( m_flRadioTime > gpGlobals->curtime )
		return;

	m_iRadioMessages--;
	m_flRadioTime = gpGlobals->curtime + 1.5;

	switch ( slot )
	{
		case RADIO_GO_GO_GO :
			Radio( "Radio.GoGoGo",			"#Cstrike_TitlesTXT_Go_go_go" );
			break;

		case RADIO_TEAM_FALL_BACK :
			Radio( "Radio.TeamFallBack",	"#Cstrike_TitlesTXT_Team_fall_back" );
			break;

		case RADIO_STICK_TOGETHER_TEAM :
			Radio( "Radio.StickTogether",	"#Cstrike_TitlesTXT_Stick_together_team" );
			break;

		case RADIO_THANKS :
			Radio( "Radio.Thanks",   "#Cstrike_TitlesTXT_Thanks" );
			break;

		case RADIO_CHEER :
			Radio( "Radio.Cheer",		"#Cstrike_TitlesTXT_Cheer" );
			break;

		case RADIO_COMPLIMENT :
			Radio( "Radio.Compliment",		"#Cstrike_TitlesTXT_Compliment" );
			break;

		case RADIO_REPORT_IN_TEAM :
			Radio( "Radio.ReportInTeam",	"#Cstrike_TitlesTXT_Report_in_team" );
			break;
	}

	// tell bots about radio message
	IGameEvent * event = gameeventmanager->CreateEvent( "player_radio" );
	if ( event )
	{
		event->SetInt("userid", GetUserID() );
		event->SetInt("slot", slot );
		gameeventmanager->FireEvent( event );
	}
}

void CCSPlayer::HandleMenu_Radio3( int slot )
{
	if( m_iRadioMessages < 0 )
		return;

	if( m_flRadioTime > gpGlobals->curtime )
		return;

	m_iRadioMessages--;
	m_flRadioTime = gpGlobals->curtime + 1.5;

	switch ( slot )
	{
		case RADIO_AFFIRMATIVE :
			if ( random_valve->RandomInt( 0,1 ) )
				Radio( "Radio.Affirmitive",	"#Cstrike_TitlesTXT_Affirmative" );
			else
				Radio( "Radio.Roger",		"#Cstrike_TitlesTXT_Roger_that" );

			break;

		case RADIO_ENEMY_SPOTTED :
			Radio( "Radio.EnemySpotted",	"#Cstrike_TitlesTXT_Enemy_spotted" );
			break;

		case RADIO_NEED_BACKUP :
			Radio( "Radio.NeedBackup",		"#Cstrike_TitlesTXT_Need_backup" );
			break;

		case RADIO_SECTOR_CLEAR :
			Radio( "Radio.SectorClear",		"#Cstrike_TitlesTXT_Sector_clear" );
			break;

		case RADIO_IN_POSITION :
			Radio( "Radio.InPosition",		"#Cstrike_TitlesTXT_In_position" );
			break;

		case RADIO_REPORTING_IN :
			Radio( "Radio.ReportingIn",		"#Cstrike_TitlesTXT_Reporting_in" );
			break;

		case RADIO_GET_OUT_OF_THERE :
			Radio( "Radio.GetOutOfThere",	"#Cstrike_TitlesTXT_Get_out_of_there" );
			break;

		case RADIO_NEGATIVE :
			Radio( "Radio.Negative",		"#Cstrike_TitlesTXT_Negative" );
			break;

		case RADIO_ENEMY_DOWN :
			Radio( "Radio.EnemyDown",		"#Cstrike_TitlesTXT_Enemy_down" );
			break;
	}

	// tell bots about radio message
	IGameEvent * event = gameeventmanager->CreateEvent( "player_radio" );
	if ( event )
	{
		event->SetInt("userid", GetUserID() );
		event->SetInt("slot", slot );
		gameeventmanager->FireEvent( event );
	}
}

void UTIL_CSRadioMessage( IRecipientFilter& filter, int iClient, int msg_dest, const char *msg_name, const char *param1 = nullptr, const char *param2 = nullptr, const char *param3 = nullptr, const char *param4 = nullptr )
{
	ks::net::CCSUsrMsg_RadioText msg;

	msg.msg_dst = msg_dest;
	msg.client = iClient;
	msg.msg_name = msg_name;

	if ( param1 )
		msg.params.emplace_back( param1 );
	else
		msg.params.emplace_back( "" );

	if ( param2 )
		msg.params.emplace_back( param2 );
	else
		msg.params.emplace_back( "" );

	if ( param3 )
		msg.params.emplace_back( param3 );
	else
		msg.params.emplace_back( "" );

	if ( param4 )
		msg.params.emplace_back( param4 );
	else
		msg.params.emplace_back( "" );

	SendUserMessage( filter, ks::net::CS_UM_RadioText, msg );
}

void CCSPlayer::ConstructRadioFilter( CRecipientFilter& filter )
{
	filter.MakeReliable();

	for ( int i = 1; i <= gpGlobals->maxClients; ++i )
	{
		CCSPlayer *player = static_cast<CCSPlayer *>( UTIL_PlayerByIndex( i ) );
		if ( !player )
			continue;

		if ( player->IsHLTV() )
		{
			if ( tv_relayradio.GetBool() )
				filter.AddRecipient( player );
			else
				continue;
		}
		else
		{
			// Skip players ignoring the radio
			if ( player->m_bIgnoreRadio )
				continue;

			bool bTeamOnly = true;
			if ( CSGameRules() && CSGameRules()->IsPlayingCoopMission() )
				bTeamOnly = false;
			if ( CSGameRules()->CanPlayerHearTalker( player, this, bTeamOnly ) )
				filter.AddRecipient( player );
		}
	}
}

void CCSPlayer::Radio( const char *pszRadioSound, const char *pszRadioText, bool bTriggeredAutomatically )
{
	if ( !IsAlive() )
		return;

	if ( IsObserver() )
		return;

	if ( CSGameRules() && CSGameRules()->IsPlayingTraining() )
		return;

	CRecipientFilter filter;
	ConstructRadioFilter( filter );

	// Don't show radio messages in chat for terrorists in coop missions
	bool bHideRadioChatText = ( CSGameRules()->IsPlayingCoopMission() && GetTeamNumber() == TEAM_TERRORIST );

	if ( pszRadioText && !bHideRadioChatText )
	{
		CFmtStr fmtPrintEntName( "#ENTNAME[%d]%s", entindex(), GetPlayerName() );
		const char *pszLocationText = CSGameRules()->GetChatLocation( true, this );
		if ( pszLocationText && *pszLocationText )
		{
			UTIL_CSRadioMessage( filter, entindex(), HUD_PRINTTALK, "#Game_radio_location", fmtPrintEntName.Access(), pszLocationText, pszRadioText, (bTriggeredAutomatically ? "auto" : "") );
		}
		else
		{
			UTIL_CSRadioMessage( filter, entindex(), HUD_PRINTTALK, "#Game_radio", fmtPrintEntName.Access(), pszRadioText, "", (bTriggeredAutomatically ? "auto" : "") );
		}
	}

	if ( bot_chatter_use_rr.GetBool() )
	{
		AIConcept_t conc( pszRadioSound );

		AI_CriteriaSet botCriteria;
		if ( IsBot() )
		{
			if ( CSGameRules()->IsPlayingCoopMission() )
			{
				botCriteria.AppendCriteria( "gamemode", "coop" );
			}
			if ( HasHeavyArmor() )
			{
				botCriteria.AppendCriteria( "isheavy", 1 );
			}
		}

		Speak( conc, &botCriteria, nullptr, 0, &filter );
	}
	else
	{
		ks::net::CCSUsrMsg_SendAudio msg;
		msg.radio_sound = pszRadioSound;
		SendUserMessage ( filter, ks::net::CS_UM_SendAudio, msg );
	}

	//icon over the head for teammates
	if ( !CSGameRules()->IsPlayingCoopMission() )
		TE_RadioIcon( filter, 0.0, this );
}

//-----------------------------------------------------------------------------
// Purpose: Outputs currently connected players to the console
//-----------------------------------------------------------------------------
void CCSPlayer::ListPlayers()
{
	char buf[64];
	for ( int i=1; i <= gpGlobals->maxClients; i++ )
	{
		CCSPlayer *pPlayer = entity_cast<CCSPlayer>( UTIL_PlayerByIndex( i ) );
		if ( pPlayer && !pPlayer->IsDormant() )
		{
			if ( pPlayer->IsBot() )
			{
				V_snprintf( buf, sizeof(buf ), "B %d : %s", pPlayer->GetUserID(), pPlayer->GetPlayerName() );
			}
			else
			{
				V_snprintf( buf, sizeof(buf ), "  %d : %s", pPlayer->GetUserID(), pPlayer->GetPlayerName() );
			}
			ClientPrint( this, HUD_PRINTCONSOLE, buf );
		}
	}
	ClientPrint( this, HUD_PRINTCONSOLE, "\n" );
}

//-----------------------------------------------------------------------------
// Purpose:
// Input  : &info -
//-----------------------------------------------------------------------------
void CCSPlayer::OnDamagedByExplosion_Impl( const CTakeDamageInfo &info )
{
	float lastDamage = info.GetDamage();

	//Adrian - This is hacky since we might have been damaged by something else
	//but since the round is ending, who cares.
	if ( CSGameRules()->m_bTargetBombed == true )
		 return;

	float distanceFromPlayer = 9999.0f;

	CBaseEntity *inflictor = info.GetInflictor();
	if ( inflictor )
	{
		Vector delta = GetAbsOrigin() - inflictor->GetAbsOrigin();
		distanceFromPlayer = delta.Length();
	}

	bool shock = lastDamage >= 30.0f;

	if ( !shock )
		return;

	m_applyDeafnessTime = gpGlobals->curtime + 0.3;
	m_currentDeafnessFilter = 0;
}

void CCSPlayer::ApplyDeafnessEffect()
{
	// what's happening here is that the low-pass filter and the oscillator frequency effects need
	// to fade in and out slowly.  So we have several filters that we switch between to achieve this
	// effect.  The first 3rd of the total effect will be the "fade in" of the effect.  Which means going
	// from filter to filter from the first to the last.  Then we keep on the "last" filter for another
	// third of the total effect time.  Then the last third of the time we go back from the last filter
	// to the first.  Clear as mud?

	// glossary:
	//  filter: an individual filter as defined in dsp_presets.txt
	//  section: one of the sections for the total effect, fade in, full, fade out are the possible sections
	//  effect: the total effect of combining all the sections, the whole of what the player hears from start to finish.

	const int firstGrenadeFilterIndex = 137;
	const int lastGrenadeFilterIndex = 139;
	const float grenadeEffectLengthInSecs = 4.5f; // time of the total effect
	const float fadeInSectionTime = 0.1f;
	const float fadeOutSectionTime = 1.5f;

	const float timeForEachFilterInFadeIn = fadeInSectionTime / (lastGrenadeFilterIndex - firstGrenadeFilterIndex );
	const float timeForEachFilterInFadeOut = fadeOutSectionTime / (lastGrenadeFilterIndex - firstGrenadeFilterIndex );

	float timeIntoEffect = gpGlobals->curtime - m_applyDeafnessTime;

	if (timeIntoEffect >= grenadeEffectLengthInSecs )
	{
		// the effect is done, so reset the deafness variables.
		m_applyDeafnessTime = 0.0f;
		m_currentDeafnessFilter = 0;
		return;
	}

	int section = 0;

	if (timeIntoEffect < fadeInSectionTime )
	{
		section = 0;
	}
	else if (timeIntoEffect < (grenadeEffectLengthInSecs - fadeOutSectionTime ) )
	{
		section = 1;
	}
	else
	{
		section = 2;
	}

	int filterToUse = 0;

	if (section == 0 )
	{
		// fade into the effect.
		int filterIndex = (int )(timeIntoEffect / timeForEachFilterInFadeIn );
		filterToUse = filterIndex += firstGrenadeFilterIndex;
	}
	else if (section == 1 )
	{
		// in full effect.
		filterToUse = lastGrenadeFilterIndex;
	}
	else if (section == 2 )
	{
		// fade out of the effect
		float timeIntoSection = timeIntoEffect - (grenadeEffectLengthInSecs - fadeOutSectionTime );
		int filterIndex = (int )(timeIntoSection / timeForEachFilterInFadeOut );
		filterToUse = lastGrenadeFilterIndex - filterIndex - 1;
	}

	if (filterToUse != m_currentDeafnessFilter )
	{
		m_currentDeafnessFilter = filterToUse;

		CSingleUserRecipientFilter user( this );
		enginesound->SetPlayerDSP( user, m_currentDeafnessFilter, false );
	}
}

void CCSPlayer::NoteWeaponFired()
{
	contract_assert( m_pCurrentCommand );
	if( m_pCurrentCommand )
	{
		m_iLastWeaponFireUsercmd = m_pCurrentCommand->command_number;
	}

	// Remember the tickcount when the weapon was fired and lock viewangles here!
	if ( m_iLockViewanglesTickNumber != gpGlobals->tickcount )
	{
		m_iLockViewanglesTickNumber = gpGlobals->tickcount;
		m_qangLockViewangles = pl.v_angle;
	}
}

bool CCSPlayer::WantsLagCompensationOnEntity_Impl( const CBaseEntity *entity, const CUserCmd *pCmd, const std::bitset<MAX_EDICTS> *pEntityTransmitBits ) const
{
	// No need to lag compensate at all if we're not attacking in this command and
	// we haven't attacked recently.
	if ( !( pCmd->buttons & IN_ATTACK ) && (pCmd->command_number - m_iLastWeaponFireUsercmd > 5 ) )
	{
		if ( ( pCmd->buttons & (IN_ATTACK2 | IN_ZOOM) ) == 0 )
			return false;

		CWeaponCSBase *weapon = GetActiveCSWeapon();
		if ( !weapon )
			return false;

		if ( weapon->GetCSWeaponID() != WEAPON_KNIFE )
			return false;	// IN_ATTACK2 with WEAPON_KNIFE should do lag compensation
	}

	return BaseClass::WantsLagCompensationOnEntity_Impl( entity, pCmd, pEntityTransmitBits );
}

// Handles the special "radio" alias commands we're creating to accommodate the scripts players use
// ** Returns true if we've handled the command **
bool HandleRadioAliasCommands( CCSPlayer *pPlayer, const char *pszCommand )
{
	bool bRetVal = false;

	// don't execute them if we are not alive or are an observer
	if( !pPlayer->IsAlive() || pPlayer->IsObserver() )
		return false;

	// Radio1 commands
	if ( FStrEq( pszCommand, "coverme" ) )
	{
		bRetVal = true;
		pPlayer->HandleMenu_Radio1( RADIO_COVER_ME );
	}
	else if ( FStrEq( pszCommand, "takepoint" ) )
	{
		bRetVal = true;
		pPlayer->HandleMenu_Radio1( RADIO_YOU_TAKE_THE_POINT );
	}
	else if ( FStrEq( pszCommand, "holdpos" ) )
	{
		bRetVal = true;
		pPlayer->HandleMenu_Radio1( RADIO_HOLD_THIS_POSITION );
	}
	else if ( FStrEq( pszCommand, "regroup" ) )
	{
		bRetVal = true;
		pPlayer->HandleMenu_Radio1( RADIO_REGROUP_TEAM );
	}
	else if ( FStrEq( pszCommand, "followme" ) )
	{
		bRetVal = true;
		pPlayer->HandleMenu_Radio1( RADIO_FOLLOW_ME );
	}
	else if ( FStrEq( pszCommand, "takingfire" ) )
	{
		bRetVal = true;
		pPlayer->HandleMenu_Radio1( RADIO_TAKING_FIRE );
	}
	// Radio2 commands
	else if ( FStrEq( pszCommand, "go" ) )
	{
		bRetVal = true;
		pPlayer->HandleMenu_Radio2( RADIO_GO_GO_GO );
	}
	else if ( FStrEq( pszCommand, "fallback" ) )
	{
		bRetVal = true;
		pPlayer->HandleMenu_Radio2( RADIO_TEAM_FALL_BACK );
	}
	else if ( FStrEq( pszCommand, "sticktog" ) )
	{
		bRetVal = true;
		pPlayer->HandleMenu_Radio2( RADIO_STICK_TOGETHER_TEAM );
	}
	else if ( FStrEq( pszCommand, "cheer" ) )
	{
		bRetVal = true;
		pPlayer->HandleMenu_Radio2( RADIO_CHEER );
	}
	else if ( FStrEq( pszCommand, "thanks" ) )
	{
		bRetVal = true;
		pPlayer->HandleMenu_Radio2( RADIO_THANKS );
	}
	else if ( FStrEq( pszCommand, "compliment" ) )
	{
		bRetVal = true;
		pPlayer->HandleMenu_Radio2( RADIO_COMPLIMENT );
	}
	//else if ( FStrEq( pszCommand, "getinpos" ) )
	//{
	//	bRetVal = true;
	//	pPlayer->HandleMenu_Radio2( 4 );
	//}
	//else if ( FStrEq( pszCommand, "stormfront" ) )
	//{
	//	bRetVal = true;
	//	pPlayer->HandleMenu_Radio2( 5 );
	//}
	else if ( FStrEq( pszCommand, "report" ) )
	{
		bRetVal = true;
		pPlayer->HandleMenu_Radio2( RADIO_REPORT_IN_TEAM );
	}
	// Radio3 commands
	else if ( FStrEq( pszCommand, "roger" ) )
	{
		bRetVal = true;
		pPlayer->HandleMenu_Radio3( RADIO_AFFIRMATIVE );
	}
	else if ( FStrEq( pszCommand, "enemyspot" ) )
	{
		bRetVal = true;
		pPlayer->HandleMenu_Radio3( RADIO_ENEMY_SPOTTED );
	}
	else if ( FStrEq( pszCommand, "needbackup" ) )
	{
		bRetVal = true;
		pPlayer->HandleMenu_Radio3( RADIO_NEED_BACKUP );
	}
	else if ( FStrEq( pszCommand, "sectorclear" ) )
	{
		bRetVal = true;
		pPlayer->HandleMenu_Radio3( RADIO_SECTOR_CLEAR);
	}
	else if ( FStrEq( pszCommand, "inposition" ) )
	{
		bRetVal = true;
		pPlayer->HandleMenu_Radio3( RADIO_IN_POSITION );
	}
	else if ( FStrEq( pszCommand, "reportingin" ) )
	{
		bRetVal = true;
		pPlayer->HandleMenu_Radio3( RADIO_REPORTING_IN );
	}
	else if ( FStrEq( pszCommand, "getout" ) )
	{
		bRetVal = true;
		pPlayer->HandleMenu_Radio3( RADIO_GET_OUT_OF_THERE );
	}
	else if ( FStrEq( pszCommand, "negative" ) )
	{
		bRetVal = true;
		pPlayer->HandleMenu_Radio3( RADIO_NEGATIVE );
	}
	else if ( FStrEq( pszCommand, "enemydown" ) )
	{
		bRetVal = true;
		pPlayer->HandleMenu_Radio3( RADIO_ENEMY_DOWN );
	}

	return bRetVal;
}

bool CCSPlayer::ShouldRunRateLimitedCommand( const CCommand &args )
{
	const char *pcmd = args[0];

	auto [it, bInserted] = m_RateLimitLastCommandTimes.try_emplace( pcmd, gpGlobals->curtime );
	if ( bInserted )
	{
		return true;
	}
	else if ( (gpGlobals->curtime - it->second ) < CS_COMMAND_MAX_RATE )
	{
		// Too fast.
		return false;
	}
	else
	{
		it->second = gpGlobals->curtime;
		return true;
	}
}

bool CCSPlayer::ClientCommand_Impl( const CCommand &args )
{
	const char *pcmd = args[0];

	// Bots mimic our client commands.
/*
	if ( bot_mimic.GetInt() && !( GetFlags() & FL_FAKECLIENT ) )
	{
		for ( int i=1; i <= gpGlobals->maxClients; i++ )
		{
			CCSPlayer *pPlayer = entity_cast<CCSPlayer>( UTIL_PlayerByIndex( i ) );
			if ( pPlayer && pPlayer != this && ( pPlayer->GetFlags() & FL_FAKECLIENT ) )
			{
				pPlayer->ClientCommand( pcmd );
			}
		}
	}
*/
	static ConVarRef sv_mmqueue_reservation( "sv_mmqueue_reservation" );
	const bool cbIsMatchmaking = sv_mmqueue_reservation.GetString()[ 0 ] == 'Q';

#if defined ( DEBUG )

	if ( FStrEq( pcmd, "bot_cmd" ) )
	{
		CCSPlayer *pPlayer = entity_cast<CCSPlayer>( UTIL_PlayerByIndex( atoi( args[1] ) ) );
		if ( pPlayer && pPlayer != this && ( pPlayer->GetFlags() & FL_FAKECLIENT ) )
		{
			CCommand botArgs( args.ArgC() - 2, &args.ArgV()[2], kCommandSrcCode );
			pPlayer->ClientCommand( botArgs );
			pPlayer->RemoveEffects( EF_NODRAW );
		}
		return true;
	}

	if ( FStrEq( pcmd, "blind" ) )
	{
		if ( ShouldRunRateLimitedCommand( args ) )
		{
			if ( args.ArgC() == 3 )
			{
				Blind( atof( args[1] ), atof( args[2] ) );
			}
			else
			{
				ClientPrint( this, HUD_PRINTCONSOLE, "usage: blind holdtime fadetime\n" );
			}
		}
		return true;
	}

	if ( FStrEq( pcmd, "deafen" ) )
	{
		Deafen( 0.0f );
		return true;
	}

	if ( FStrEq( pcmd, "he_deafen" ) )
	{
		m_applyDeafnessTime = gpGlobals->curtime + 0.3;
		m_currentDeafnessFilter = 0;
		return true;
	}

	if ( FStrEq( pcmd, "hint_reset" ) )
	{
		m_iDisplayHistoryBits = 0;
		return true;
	}

	if ( FStrEq( pcmd, "punch" ) )
	{
		float flDamage = 100;

		QAngle punchAngle = GetViewPunchAngle();

		punchAngle.x = flDamage * random_valve->RandomFloat ( -0.15, 0.15 );
		punchAngle.y = flDamage * random_valve->RandomFloat ( -0.15, 0.15 );
		punchAngle.z = flDamage * random_valve->RandomFloat ( -0.15, 0.15 );

		clamp( punchAngle.x, -4, punchAngle.x );
		clamp( punchAngle.y, -5, 5 );
		clamp( punchAngle.z, -5, 5 );

		// +y == down
		// +x == left
		// +z == roll clockwise
		if ( args.ArgC() == 4 )
		{
			punchAngle.x = atof(args[1] );
			punchAngle.y = atof(args[2] );
			punchAngle.z = atof(args[3] );
		}

		SetViewPunchAngle( punchAngle );

		return true;
	}

#endif //DEBUG

	if ( FStrEq( pcmd, "jointeam" ) )
	{
		// Players can spam this at the wrong time to get into states we don't want them in. Ignore those cases.
		if ( ( !IsBot() && !IsHLTV() ) && cbIsMatchmaking )
			return true;

		if( !m_bHasSeenJoinGame )
		{
			ClientPrint( this, HUD_PRINTTALK, "Please join the game first\n" );
			return true;
		}

		if ( args.ArgC() < 2 )
		{
			Warning( "Player sent bad jointeam syntax\n" );
		}

		if ( ShouldRunRateLimitedCommand( args ) )
		{
			int iTeam = std::atoi( args[1] );
			bool bForceChange = false;

			if ( args.ArgC() > 2)
			{
				bForceChange = atoi( args[2] ) > 0;
			}

			if ( m_fForceTeam == -1.0f || gpGlobals->curtime < m_fForceTeam )
			{
				HandleCommand_JoinTeam( iTeam, !bForceChange );
			}
		}
		return true;
	}
	// [dwenger] - reset the team info (used only in support of the "back" option
	// from the class choice menu ).
	else if ( FStrEq( pcmd, "resetteam" ) )
	{
		// Players can spam this at the wrong time to get into states we don't want them in. Ignore those cases.
		if ( ( !IsBot() && !IsHLTV() ) && ( !m_bHasSeenJoinGame || cbIsMatchmaking ) )
			return true;

		m_bTeamChanged = false;
		m_iOldTeam = TEAM_UNASSIGNED;
		m_iClass = (int )CS_CLASS_NONE;

		return true;
	}
	else if ( FStrEq( pcmd, "spectate" ) )
	{
		// Players can spam this at the wrong time to get into states we don't want them in. Ignore those cases.
		if ( ( !IsBot() && !IsHLTV() ) && ( !m_bHasSeenJoinGame || cbIsMatchmaking ) )
			return true;

		if ( ShouldRunRateLimitedCommand( args ) )
		{
			// instantly join spectators
			HandleCommand_JoinTeam( TEAM_SPECTATOR );
		}

		return true;
	}

	else if ( FStrEq( pcmd, "coach" ) )
	{
		// Players can spam this at the wrong time to get into states we don't want them in. Ignore those cases.
		if ( ( !IsBot() && !IsHLTV() ) && ( !m_bHasSeenJoinGame || cbIsMatchmaking ) )
			return true;

		if ( sv_coaching_enabled.GetBool() && args.ArgC() == 2 )
		{
			if ( !CSGameRules()->IsFreezePeriod() && !CSGameRules()->IsWarmupPeriod() )
			{
				Msg( "You can only choose to coach a team during warmup or freeze time.\n" );

				return true;
			}

			CReliableBroadcastRecipientFilter filter;

			if ( FStrEq( args[1], "ct") || FStrEq( args[1], "t") )
			{
				if ( ShouldRunRateLimitedCommand( args ) )
				{
					// already coaching CTs
					if ( FStrEq( args[1], "ct") )
					{
						if ( GetCoachingTeam() == TEAM_CT )
						{
							return true;
						}

						HandleCommand_JoinTeam( TEAM_SPECTATOR, false, TEAM_CT );

						UTIL_SayText2Filter( filter, this, kEUtilSayTextMessageType_AllChat, "#CSGO_Coach_Join_CT", GetPlayerName() );
					}
					else if ( FStrEq( args[1], "t") )
					{
						// already coaching Ts
						if ( GetCoachingTeam() == TEAM_TERRORIST )
						{
							return true;
						}

						HandleCommand_JoinTeam( TEAM_SPECTATOR, false, TEAM_TERRORIST );

						UTIL_SayText2Filter( filter, this, kEUtilSayTextMessageType_AllChat, "#CSGO_Coach_Join_T", GetPlayerName() );
					}

					SetObserverMode( OBS_MODE_IN_EYE );
				}
			}
			else
			{
				Msg( "Type either 'coach ct' or 'coach t'.\n" );

				m_iCoachingTeam = 0;
			}
		}
		else if ( !sv_coaching_enabled.GetBool() )
		{
			Msg( "Coaching is disabled. The server needs to set sv_coaching_enabled 1.\n" );

			m_iCoachingTeam = 0;
		}
		else if ( args.ArgC() != 2 )
		{
			Msg( "Type either 'coach ct' or 'coach t'.\n" );

			m_iCoachingTeam = 0;

		}

		return true;
	}

	else if ( FStrEq( pcmd, "joingame" ) )
	{
		// player just closed MOTD dialog
		if ( m_iPlayerState == STATE_WELCOME )
		{
			if ( !CSGameRules() )
				return false;

			SetContextThink( &CBasePlayer::PlayerForceTeamThink, gpGlobals->curtime + 0.5f, CS_FORCE_TEAM_THINK_CONTEXT );
			int nAutoJoinTeam = 0;
			if ( CSGameRules() && CSGameRules()->IsPlayingTraining() )
				nAutoJoinTeam = TEAM_CT;
			if ( !IsBot() && CSGameRules()->IsPlayingCoopMission() )
				nAutoJoinTeam = TEAM_CT;

			if ( CSGameRules()->IsPlayingCoopGuardian() )
			{
				if ( CSGameRules()->IsHostageRescueMap() )
				{
					nAutoJoinTeam = TEAM_TERRORIST;
				}
				else
				{
					nAutoJoinTeam = TEAM_CT;
				}
			}
			if ( nAutoJoinTeam != 0 )
			{
				HandleCommand_JoinTeam( nAutoJoinTeam, false );
			}
			else
			{
				// When playing queued matchmaking we will just automatically join the correct team
				if ( cbIsMatchmaking )
					HandleCommand_JoinTeam( TEAM_CT, false ); // join team code will actually auto-adjust the team based on server queue reservation
				else
					State_Transition( STATE_PICKINGTEAM );
			}

			// Let other commands know they may now be legal.
			m_bHasSeenJoinGame = true;
		}

		return true;
	}
//  	else if ( FStrEq( pcmd, "joinclass" ) )
//  	{
//  		if ( ShouldRunRateLimitedCommand( args ) && ( !g_pGameRules->IgnorePlayerKillCommand() || !IsAlive() ) )
//  		{
//  			HandleCommand_JoinClass();
//  		}
//  		return true;
// 	}
	else if ( FStrEq( pcmd, "drop" ) )
	{
		if ( !AttemptToBuyDMBonusWeapon() ) // Overload 'drop' when in deathmatch.
			HandleDropWeapon();

		return true;
	}
	else if ( FStrEq( pcmd, "buy" ) )
	{
		BuyResult_e result = BUY_INVALID_ITEM;
		if ( args.ArgC() == 3 )
		{
			int nPos = std::atoi( args[2] );
			result = HandleCommand_Buy( args[1], nPos );
		}
		else if ( args.ArgC() == 2 )
		{
			AutoBuyInfoStruct * commandInfo = GetAutoBuyCommandInfo( args[1] );

			if ( commandInfo )
				result = HandleCommand_Buy( args[1], commandInfo->m_LoadoutPosition );
		}
		if ( ( result == BUY_INVALID_ITEM ) && ShouldRunRateLimitedCommand( args ) ) // rate limit spew
		{
			// Print out a message on the console
			int msg_dest = HUD_PRINTCONSOLE;

			ClientPrint( this, msg_dest, "usage: buy <item>\n" );

			ClientPrint( this, msg_dest, "  p228\n" );
			ClientPrint( this, msg_dest, "  glock\n" );
			ClientPrint( this, msg_dest, "  scout\n" );
			ClientPrint( this, msg_dest, "  xm1014\n" );
			ClientPrint( this, msg_dest, "  mac10\n" );
			ClientPrint( this, msg_dest, "  aug\n" );
			ClientPrint( this, msg_dest, "  elite\n" );
			ClientPrint( this, msg_dest, "  fiveseven\n" );
			ClientPrint( this, msg_dest, "  ump45\n" );
			ClientPrint( this, msg_dest, "  sg550\n" );
			ClientPrint( this, msg_dest, "  galil\n" );
			ClientPrint( this, msg_dest, "  galilar\n" );
			ClientPrint( this, msg_dest, "  famas\n" );
			ClientPrint( this, msg_dest, "  usp_silencer\n" );
			ClientPrint( this, msg_dest, "  awp\n" );
			ClientPrint( this, msg_dest, "  mp5navy\n" );
			ClientPrint( this, msg_dest, "  m249\n" );
			ClientPrint( this, msg_dest, "  nova\n" );
			ClientPrint( this, msg_dest, "  m4a1\n" );
			ClientPrint( this, msg_dest, "  m4a1_silencer\n" );
			ClientPrint( this, msg_dest, "  tmp\n" );
			ClientPrint( this, msg_dest, "  g3sg1\n" );
			ClientPrint( this, msg_dest, "  deagle\n" );
			ClientPrint( this, msg_dest, "  sg552\n" );
			ClientPrint( this, msg_dest, "  ak47\n" );
			ClientPrint( this, msg_dest, "  p90\n" );
			ClientPrint( this, msg_dest, "  bizon\n" );
			ClientPrint( this, msg_dest, "  mag7\n" );
			ClientPrint( this, msg_dest, "  negev\n" );
			ClientPrint( this, msg_dest, "  sawedoff\n" );
			ClientPrint( this, msg_dest, "  tec9\n" );
			ClientPrint( this, msg_dest, "  taser\n" );
			ClientPrint( this, msg_dest, "  hkp2000\n" );
			ClientPrint( this, msg_dest, "  mp7\n" );
			ClientPrint( this, msg_dest, "  mp9\n" );
			ClientPrint( this, msg_dest, "  nova\n" );
			ClientPrint( this, msg_dest, "  p250\n" );
			ClientPrint( this, msg_dest, "  scar17\n" );
			ClientPrint( this, msg_dest, "  scar20\n" );
			ClientPrint( this, msg_dest, "  sg556\n" );
			ClientPrint( this, msg_dest, "  ssg08\n" );

			ClientPrint( this, msg_dest, "  flashbang\n" );
			ClientPrint( this, msg_dest, "  smokegrenade\n" );
			ClientPrint( this, msg_dest, "  hegrenade\n" );
			ClientPrint( this, msg_dest, "  molotov\n" );
			ClientPrint( this, msg_dest, "  decoy\n" );

			ClientPrint( this, msg_dest, "  primammo\n" );
			ClientPrint( this, msg_dest, "  secammo\n" );
		}

		return true;
	}
	else if ( FStrEq( pcmd, "autobuy" ) )
	{
		// hijack autobuy for when money isnt relevant and we want random weapons instead, such as deathmatch.
		if ( CSGameRules()->IsPlayingGunGameDeathmatch() )
		{
			if ( IsBuyMenuOpen() )
			{
				BuyRandom();
			}
			else
			{
				engine->ClientCommand( edict(), "dm_togglerandomweapons" );
			}
		}
		else
		{
			AutoBuy( ( args.ArgC() > 1 ) ? args.Arg( 1 ) : "" );
		}
		return true;
	}
	else if ( FStrEq( pcmd, "rebuy" ) )
	{
		Rebuy( (args.ArgC() > 1) ? args.Arg( 1 ) : "" );
		return true;
	}
	else if ( FStrEq( pcmd, "open_buymenu" ) )
	{
		SetBuyMenuOpen( true );
		return true;
	}
	else if ( FStrEq( pcmd, "close_buymenu" ) )
	{
		SetBuyMenuOpen( false );
		return true;
	}
// 	else if ( FStrEq( pcmd, "buyammo1" ) )
// 	{
// 		AttemptToBuyAmmoSingle(0 );
// 		return true;
// 	}
// 	else if ( FStrEq( pcmd, "buyammo2" ) )
// 	{
// 		AttemptToBuyAmmoSingle(1 );
// 		return true;
// 	}
	else if ( FStrEq( pcmd, "mute" ) )
	{
		// This is only used in scaleform (by the scoreboard),
		// but there is an error if the binding doesn't have a handler in code.
		// So we simply add a handler to to eat the command here.
		return true;
	}
	else if ( FStrEq( pcmd, "nightvision" ) )
	{
		if ( ShouldRunRateLimitedCommand( args ) )
		{
			if( m_bHasNightVision )
			{
				if( m_bNightVisionOn )
				{
					CBroadcastRecipientFilter filter;
					EmitSound( filter, entindex(), "Player.NightVisionOff" );
				}
				else
				{
					CBroadcastRecipientFilter filter;
					EmitSound( filter, entindex(), "Player.NightVisionOn" );
				}

				m_bNightVisionOn = !m_bNightVisionOn;
			}
		}
		return true;
	}
	else if ( FStrEq( pcmd, "extendfreeze" ) )
	{
		if ( ShouldRunRateLimitedCommand( args ) && CSGameRules() && !CSGameRules()->IsPlayingAnyCompetitiveStrictRuleset() )
		{
			m_flDeathTime += 2.0f;
		}
		return true;
	}
	else if ( FStrEq( pcmd, "menuselect" ) )
	{
		return true;
	}
	else if ( HandleRadioAliasCommands( this, pcmd ) )
	{
		return true;
	}
	else if ( FStrEq( pcmd, "listplayers" ) )
	{
		if ( ShouldRunRateLimitedCommand( args ) )
			ListPlayers();
		return true;
	}

	else if ( FStrEq( pcmd, "ignorerad" ) )
	{
		if ( ShouldRunRateLimitedCommand( args ) )
		{
			m_bIgnoreRadio = !m_bIgnoreRadio;
			if ( m_bIgnoreRadio )
			{
				ClientPrint( this, HUD_PRINTTALK, "#Ignore_Radio" );
			}
			else
			{
				ClientPrint( this, HUD_PRINTTALK, "#Accept_Radio" );
			}
		}
		return true;
	}
	else if ( FStrEq( pcmd, "become_vip" ) )
	{
		//MIKETODO: VIP mode
		/*
		if ( ( CSGameRules()->m_iMapHasVIPSafetyZone == 1 ) && ( m_iTeam == TEAM_CT ) )
		{
			mp->AddToVIPQueue( this );
		}
		*/
		return true;
	}
	else if ( FStrEq( pcmd, "spec_next" ) || FStrEq( pcmd, "spec_prev" ) || FStrEq( pcmd, "spec_grenade" ) || FStrEq( pcmd, "spec_scoreboard" ) )
	{
		if ( GetTeamNumber() == TEAM_SPECTATOR )
		{
			// Showing the scoreboard should ensure a spectating player doesn't go AFK
			m_flLastAction = gpGlobals->curtime;
		}
		return true; // we handled this command, don't spam console
	}
	else if ( FStrEq( pcmd, "endmatch_votenextmap" ) )
	{
		if ( GetTeamNumber() == TEAM_SPECTATOR )
			return false;

		int index = std::atoi( args[1] );

		CCSPlayerResource *pResource = entity_cast<CCSPlayerResource>( g_pPlayerResource );
		if ( !pResource || pResource->EndMatchNextMapAllVoted() || ( m_nEndMatchNextMapVote > -1 ) ||
			( index < 0 ) || ( index >= MAX_ENDMATCH_VOTE_PANELS ) || !CSGameRules() ||
			!CSGameRules()->IsEndMatchVotingForNextMap() || ( CSGameRules()->m_nEndMatchMapGroupVoteOptions[index] == -1 ) )
		{
			CSingleUserRecipientFilter filter( this );
			EmitSound( filter, entindex(), "Vote.Failed" );
		}
		else
		{
			// TODO: make a sound or message when you try to vote twice?
			m_nEndMatchNextMapVote = index;
		}

		return true;
	}
	else if ( FStrEq( pcmd, "+taunt" ) )
	{
		m_bIsHoldingTaunt = true;

		if ( ShouldRunRateLimitedCommand( args ) )
		{
			Taunt();
		}

		return true;
	}
	else if ( FStrEq( pcmd, "-taunt" ) )
	{
		m_bIsHoldingTaunt = false;

		return true;
	}
	else if ( FStrEq( pcmd, "+lookatweapon" ) )
	{
		m_bIsHoldingLookAtWeapon = true;

		if ( ShouldRunRateLimitedCommand( args ) )
		{
			LookAtHeldWeapon();
		}

		return true;
	}
	else if ( FStrEq( pcmd, "-lookatweapon" ) )
	{
		m_bIsHoldingLookAtWeapon = false;

		return true;
	}

	return BaseClass::ClientCommand_Impl( args );
}

bool CCSPlayer::AllowTaunts( void )
{
	// Check to see if we are in water (above our waist).
	if ( GetWaterLevel() > WL_Waist )
		return false;

	// Check to see if we are on the ground.
	if ( GetGroundEntity() == nullptr )
		return false;

	return true;
}

void CCSPlayer::Taunt( void )
{
	return;
	/*
	if ( IsTaunting() )
		return;

	// We always allow first person taunts, but 3rd person is more restricted
	m_bIsThirdPersonTaunt = AllowTaunts() && CSGameRules() && CSGameRules()->AllowTaunts();

	int nSequence = ACTIVITY_NOT_AVAILABLE;

	// Need a weapon to taunt
	CWeaponCSBase *pActiveWeapon = GetActiveCSWeapon();
	if ( !pActiveWeapon )
		return;

	// Can't taunt while zoomed
	if ( pActiveWeapon->IsZoomed() )
		return;

	//if ( m_bUseNewAnimstate && m_PlayerAnimStateCSGO )
	//{
	//	// just hardcode the team-specific taunts for now
	//	m_flTauntEndTime = m_PlayerAnimStateCSGO->AttemptTauntAnimation(
	//		GetTeamNumber() == TEAM_TERRORIST ? "taunt_fistswing_pump" : "taunt_salute"
	//		);
	//
	//	m_bIsTaunting = ( m_flTauntEndTime > gpGlobals->curtime );
	//}
	//else
	{
		// Do cool 3rd person taunt if this weapon allows it
		CEconItemView *pItemView = pActiveWeapon->GetAttributeContainer()->GetItem();
		if ( !pItemView->IsValid() )
			return;

		const CEconTauntDefinition *pTauntDef = GetItemSchema()->GetTauntDefinition( pItemView->GetTauntID() );
		if ( !pTauntDef )
			return;

		const char *pchTauntSequenceName = "";
		pchTauntSequenceName = pTauntDef->GetSequenceName();
		if ( StringIsEmpty( pchTauntSequenceName ) )
			return;

		nSequence = LookupSequence( pchTauntSequenceName );
		if ( nSequence == ACTIVITY_NOT_AVAILABLE )
			return;

		m_bIsTaunting = true;
		m_flTauntEndTime = gpGlobals->curtime + SequenceDuration( nSequence );
	}

	//	m_flTauntYaw = BodyAngles().y + 160.0f;
	// m_bMustNotMoveDuringTaunt = false;
	*/
}

void CCSPlayer::LookAtHeldWeapon( void )
{
	if ( IsTaunting() || IsLookingAtWeapon() )
		return;

	int nSequence = ACTIVITY_NOT_AVAILABLE;

	// Need a weapon to taunt
	CWeaponCSBase *pActiveWeapon = GetActiveCSWeapon();
	if ( !pActiveWeapon )
		return;

	// Can't taunt while zoomed, reloading, or switching silencer
	if ( pActiveWeapon->IsZoomed() || pActiveWeapon->m_bInReload || pActiveWeapon->IsSwitchingSilencer() )
		return;

	// don't let me inspect a shotgun that's reloading
	if ( pActiveWeapon->GetWeaponType() == WEAPONTYPE_SHOTGUN && pActiveWeapon->GetShotgunReloadState() != 0 )
	{
		return;
	}

	if ( pActiveWeapon->m_iIronSightMode == IronSight_should_approach_sighted )
		return;

	CBaseViewModel *pViewModel = GetViewModel();
	if ( pViewModel )
	{
		nSequence = pViewModel->SelectWeightedSequence( ACT_VM_IDLE_LOWERED );

		if ( nSequence == ACT_INVALID )
			nSequence = pViewModel->LookupSequence( "lookat01" );

		// make sure the silencer bodygroup is correct
		if ( GetActiveCSWeapon() && GetActiveCSWeapon()->HasSilencer() )
		{
			pViewModel->SetBodygroup( pViewModel->FindBodygroupByName( "silencer" ), GetActiveCSWeapon()->IsSilenced() ? 0 : 1 );
		}

		IGameEvent * event = gameeventmanager->CreateEvent( "inspect_weapon" );
		if ( event )
		{
			event->SetInt( "userid", GetUserID() );
			gameeventmanager->FireEvent( event );
		}

		// UNDONE: Nothing happens if the weapon has no lookat
		/*if ( nSequence == ACTIVITY_NOT_AVAILABLE )
		{
			// Fallback to draw since not all the lookats have been created
			nSequence = pViewModel->LookupSequence( "draw" );
		}*/

		if ( nSequence != ACTIVITY_NOT_AVAILABLE )
		{
			m_flLookWeaponEndTime = gpGlobals->curtime + pViewModel->SequenceDuration( nSequence );
			m_bIsLookingAtWeapon = true;

			pViewModel->ForceCycle( 0 );
			pViewModel->ResetSequence( nSequence );
		}
	}

}

// called by the jointeam to command to let the client know the reason
// for the jointeam having failed
void CCSPlayer::SendJoinTeamFailedMessage( int reason, bool raiseTeamScreen )
{
	IGameEvent * event = gameeventmanager->CreateEvent( "jointeam_failed" );
	if ( event )
	{
		event->SetInt( "userid", GetUserID() );
		event->SetInt( "reason", reason );
		gameeventmanager->FireEvent( event );
	}

	if ( raiseTeamScreen && IsHLTV() == false )
	{
		ShowViewPortPanel( PANEL_TEAM );
	}

}

// returns true if the selection has been handled and the player's menu
// can be closed...false if the menu should be displayed again
// if bQueue is true then the team move will not occur until round restart
bool CCSPlayer::HandleCommand_JoinTeam( int team, bool bQueue, int iCoachTeam  )
{
	//coaching
	if ( ( m_iCoachingTeam != 0 ) && ( iCoachTeam == 0 ) )
	{
		CReliableBroadcastRecipientFilter filter;
		UTIL_SayText2Filter( filter, this, kEUtilSayTextMessageType_AllChat, "#CSGO_No_Longer_Coach", GetPlayerName() );
	}
	m_iCoachingTeam = iCoachTeam;

	// prevent suicide for deranking
	if ( g_pGameRules->IgnorePlayerKillCommand() && IsAlive() )
		return false;

	if ( CSGameRules()->IsPlayingCoopGuardian() )
	{
		int nTeam = CSGameRules()->IsHostageRescueMap() ? TEAM_TERRORIST : TEAM_CT;
		if ( GetTeamNumber() == nTeam )
			return false;
	}

	if ( CSGameRules()->IsPlayingCooperativeGametype() )
	{
		int nTeam = TEAM_CT;
		if ( GetTeamNumber() == nTeam )
			return false;
	}

	if ( IsAbleToInstantRespawn() )
	{
		bQueue = false;
	}

	if ( !IsBot() )
	{
		if  (( team == TEAM_UNASSIGNED ) && ( m_iLastTeam == TEAM_SPECTATOR ) && (GetTeamNumber() != TEAM_SPECTATOR) )
		{
			// Default the player to the spectator team since the player was a spectator during the last match
			team = TEAM_SPECTATOR;
		}
	}

	CCSGameRules *mp = CSGameRules();

	//
	// When playing queued matchmaking we force team assignment based on GC configuration
	//
	static ConVarRef sv_mmqueue_reservation( "sv_mmqueue_reservation" );
	if ( !IsBot() && ( sv_mmqueue_reservation.GetString()[0] == 'Q' ) )
	{
		CPlayerId const *pThisPlayerId = engine->GetClientPlayerID( this->edict() );
		int numTotalPlayers = 0;
		int idxThisPlayer = -1;
		for ( char const *pszPrev = sv_mmqueue_reservation.GetString(), *pszNext = pszPrev;
			( pszNext = std::strchr( pszPrev, '[' ) ) != nullptr; pszPrev = pszNext + 1 )
		{
			uint32 uiAccountId = 0;
			std::sscanf( pszNext, "[%x]", &uiAccountId );
			if ( uiAccountId && pThisPlayerId && ( pThisPlayerId->GetAccountID() == uiAccountId ) )
			{
				idxThisPlayer = numTotalPlayers;
			}
			++ numTotalPlayers;
		}

		if ( idxThisPlayer == -1 )
		{
			if ( std::strstr( sv_mmqueue_reservation.GetString(), CFmtStr( "{%x}", pThisPlayerId ? pThisPlayerId->GetAccountID() : 0 ) ) )
				idxThisPlayer = -2;

			team = TEAM_SPECTATOR;
			DevMsg( "Forcing spectator team for %s player/%d (%x - %s).\n", ( ( idxThisPlayer == -2 ) ? "caster" : "UNKNOWN" ),
				numTotalPlayers, ( pThisPlayerId ? pThisPlayerId->GetAccountID() : 0 ),
				GetPlayerName() );
		}
		else
		{
			bool bThisPlayerIsFirstTeam = ( idxThisPlayer < ( numTotalPlayers / 2 ) );
			bool bAreTeamsSwitched = mp ? mp->AreTeamsPlayingSwitchedSides() : false;

			// Force team according to queue reservation
			team = ( bThisPlayerIsFirstTeam == !bAreTeamsSwitched ) ? TEAM_CT : TEAM_TERRORIST;

			// In cooperative mode use the map type
			if ( mp )
			{
				if ( mp->IsPlayingCoopGuardian() )
				{
					if ( mp->IsHostageRescueMap() )
						team = TEAM_TERRORIST;
					else
						team = TEAM_CT;
				}
				else if ( mp->IsPlayingCoopMission() )
				{
					team = TEAM_CT;
				}
			}

			DevMsg( "Team for queue player#%d/%d (%x - %s) on %s team for %s teams: %s\n",
				idxThisPlayer+1, numTotalPlayers, ( pThisPlayerId ? pThisPlayerId->GetAccountID() : 0 ),
				GetPlayerName(), bThisPlayerIsFirstTeam ? "first" : "second", bAreTeamsSwitched ? "switched" : "normal",
				( (team == TEAM_CT) ? "CT" : "T" ) );

			// Mark player as having connected once
			if ( CCSGameRules::CQMMPlayerData_t *pQMM = CSGameRules()->QueuedMatchmakingPlayersDataFind( pThisPlayerId->GetAccountID() ) )
			{
				if ( !pQMM->m_bEverFullyConnected )
				{
					pQMM->m_bEverFullyConnected = true;
				}
			}
		}
	}
	else if ( mp && ( ( mp->GetGamePhase() == GAMEPHASE_WARMUP_ROUND ) || mp->IsWarmupPeriod() ) )
	{
		// Allow immediate team changes in warmup
		bQueue = false;
	}

	if ( !GetGlobalTeam( team ) )
	{
		DevWarning( "HandleCommand_JoinTeam( %d ) - invalid team index.\n", team );
		return false;
	}

	// If this player is a VIP, don't allow him to switch teams/appearances unless the following conditions are met :
	// a ) There is another TEAM_CT player who is in the queue to be a VIP
	// b ) This player is dead

	//MIKETODO: handle this when doing VIP mode
	/*
	if ( m_bIsVIP == true )
	{
		if ( !IsDead() )
		{
			ClientPrint( this, HUD_PRINTCENTER, "#Cannot_Switch_From_VIP" );
			MenuReset();
			return true;
		}
		else if ( mp->IsVIPQueueEmpty() == true )
		{
			ClientPrint( this, HUD_PRINTCENTER, "#Cannot_Switch_From_VIP" );
			MenuReset();
			return true;
		}
	}

	//MIKETODO: VIP mode

	case 3:
		if ( ( mp->m_iMapHasVIPSafetyZone == 1 ) && ( m_iTeam == TEAM_CT ) )
		{
			mp->AddToVIPQueue( player );
			MenuReset();
			return true;
		}
		else
		{
			return false;
		}
		break;
	*/

	int currTeam = GetTeamNumber();

	// If we already died and changed teams once, deny
	if ( bQueue && ( ( GetPendingTeamNumber() != GetTeamNumber() ) || m_bJustBecameSpectator ) )
	{
		SendJoinTeamFailedMessage( TeamJoinFailedReason::CHANGED_TOO_OFTEN, true );
		return true;
	}

	// check if we're limited in our team selection
	if ( team == TEAM_UNASSIGNED && !IsBot() )
	{
		team = mp->GetHumanTeam(); // returns TEAM_UNASSIGNED if we're unrestricted
	}

	if ( team == TEAM_UNASSIGNED )
	{
		// Attempt to auto-select a team, may set team to T, CT or SPEC
		team = mp->SelectDefaultTeam( !IsBot() );

		if ( team == TEAM_UNASSIGNED )
		{
			// still team unassigned, try to kick a bot if possible

			// kick a bot to allow human to join
			if ( cv_bot_auto_vacate.GetBool() && !IsBot() )
			{
				team = ( random_valve->RandomInt( 0, 1 ) == 0 ) ? TEAM_TERRORIST : TEAM_CT;
				if ( UTIL_KickBotFromTeam( team, bQueue ) == false )
				{
					// no bots on that team, try the other
					team = ( team == TEAM_CT ) ? TEAM_TERRORIST : TEAM_CT;
					if ( UTIL_KickBotFromTeam( team, bQueue ) == false )
					{
						// couldn't kick any bots, fail
						team = TEAM_UNASSIGNED;
					}
				}
			}

			if ( team == TEAM_UNASSIGNED )
			{
				SendJoinTeamFailedMessage( TeamJoinFailedReason::BOTH_TEAMS_FULL, true );
				return false;
			}
		}
	}

	// Do custom team validation when loading round backup data
	bool bLoadingRoundBackupData = ( CSGameRules() && CSGameRules()->m_bLoadingRoundBackupData );

	if ( !mp->WillTeamHaveRoomForPlayer( this, team ) )
	{
		// attempt to kick a bot to make room for this player
		bool madeRoom = false;
		if ( cv_bot_auto_vacate.GetBool() && !IsBot() && team != TEAM_SPECTATOR )
		{
			if ( UTIL_KickBotFromTeam( team, bQueue ) )
				madeRoom = true;
		}

		if ( !madeRoom )
		{
			// in training, we don't want to print messages or show the team screen or anything
			if ( CSGameRules() && CSGameRules()->IsPlayingTraining() )
				return false;

			if ( !bLoadingRoundBackupData )
			{	// Don't fail team joining when loading round backup data
				if ( team == TEAM_TERRORIST )
				{
					SendJoinTeamFailedMessage( TeamJoinFailedReason::TERRORISTS_FULL, true );
				}
				else if ( team == TEAM_CT )
				{
					SendJoinTeamFailedMessage( TeamJoinFailedReason::CTS_FULL, true );
				}
				else if ( team == TEAM_SPECTATOR )
				{
					SendJoinTeamFailedMessage( TeamJoinFailedReason::CANT_JOIN_SPECTATOR, true );
				}

				return false;
			}
		}
	}

	// check if humans are restricted to a single team ( Tour of Duty, etc )
	if ( !IsBot() && team != TEAM_SPECTATOR )
	{
		int humanTeam = mp->GetHumanTeam();
		if ( humanTeam != TEAM_UNASSIGNED && humanTeam != team )
		{
			if ( humanTeam == TEAM_TERRORIST )
			{
				SendJoinTeamFailedMessage( TeamJoinFailedReason::HUMANS_CAN_ONLY_JOIN_TS, true );
			}
			else if ( humanTeam == TEAM_CT )
			{
				SendJoinTeamFailedMessage( TeamJoinFailedReason::HUMANS_CAN_ONLY_JOIN_CTS, true );
			}

			return false;
		}
	}

	if ( team == TEAM_SPECTATOR )
	{
		// Prevent this if the cvar is set
		if ( !bLoadingRoundBackupData )
		{
			if ( (!mp_allowspectators.GetInt() && !IsHLTV()) || (CSGameRules() && CSGameRules()->IsPlayingTraining()) )
			{
				SendJoinTeamFailedMessage( TeamJoinFailedReason::CANT_JOIN_SPECTATOR, false );
				return false;
			}
		}

		if ( GetTeamNumber() != TEAM_UNASSIGNED && State_Get() == STATE_ACTIVE )
		{
			m_fNextSuicideTime = gpGlobals->curtime;	// allow the suicide to work

			CommitSuicide();

			// add 1 to frags to balance out the 1 subtracted for killing yourself
			IncrementFragCount( 1 );
		}

		ChangeTeam( TEAM_SPECTATOR );
		m_iClass = (int )CS_CLASS_NONE;

		// do we have fadetoblack on? (need to fade their screen back in )
		if ( mp_forcecamera.GetInt() == OBS_ALLOW_NONE && CSGameRules()->IsPlayingCooperativeGametype() )
		{
			color32_s clr = { 0,0,0,255 };
			UTIL_ScreenFade( this, clr, 0, 0, FFADE_IN | FFADE_PURGE );
		}

		m_iDeathPostEffect = 0;

		if ( bQueue )
		{
			IGameEvent * event = gameeventmanager->CreateEvent( "teamchange_pending" );
			if ( event )
			{
				event->SetInt( "userid", GetUserID() );
				event->SetInt( "toteam", GetPendingTeamNumber() );
				gameeventmanager->FireEvent( event );
			}
		}

		return true;
	}

	// If the code gets this far, the team is not TEAM_UNASSIGNED

	if (mp->TeamStacked( team, GetTeamNumber() ) )//players are allowed to change to their own team so they can just change their model
	{
		// attempt to kick a bot to make room for this player
		bool madeRoom = false;
		if (cv_bot_auto_vacate.GetBool() && !IsBot() )
		{
			if (UTIL_KickBotFromTeam( team, bQueue ) )
				madeRoom = true;
		}

		if ( !madeRoom && !bLoadingRoundBackupData )
		{
			// The specified team is full
			SendJoinTeamFailedMessage( ( team == TEAM_TERRORIST ) ?	TeamJoinFailedReason::TOO_MANY_TS : TeamJoinFailedReason::TOO_MANY_CTS, true );

			return false;
		}
	}

	// Show the appropriate Choose Appearance menu
	// This must come before ClientKill() for CheckWinConditions() to function properly

	SetPendingTeamNum( team );

	if ( bQueue )
	{
		IGameEvent * event = gameeventmanager->CreateEvent( "teamchange_pending" );
		if ( event )
		{
			event->SetInt( "userid", GetUserID() );
			event->SetInt( "toteam", GetPendingTeamNumber() );
			gameeventmanager->FireEvent( event );
		}

		CommitSuicide();
	}
	else
	{
		// Switch their actual team...
		ChangeTeam( team );

		if ( IsAbleToInstantRespawn() &&
			( ( CSGameRules()->IsPlayingOffline() && CSGameRules()->GetCustomBotDifficulty() != CUSTOM_BOT_DIFFICULTY_NOBOTS ) || !CSGameRules()->IsPlayingOffline() ) )
		{
			// Handle the case when playing Arms Race and bots are in the game
			if ( team == TEAM_CT || team == TEAM_TERRORIST || team == TEAM_SPECTATOR )
			{
				// Fill in the spot left by the player going to another team
				if ( currTeam == TEAM_CT )
				{
					engine->ServerCommand( UTIL_VarArgs( "bot_add_ct\n" ) );
				}
				else if ( currTeam == TEAM_TERRORIST )
				{
					engine->ServerCommand( UTIL_VarArgs( "bot_add_t\n" ) );
				}
			}
		}
	}

	// If a player joined at halftime he would have missed the requirement to switch teams at round reset,
	// cause him to pick up that rule here:
	if ( CSGameRules() && CSGameRules()->IsSwitchingTeamsAtRoundReset() && !WillSwitchTeamsAtRoundReset() &&
		( ( GetAssociatedTeamNumber() == TEAM_CT ) || ( GetAssociatedTeamNumber() == TEAM_TERRORIST ) ) )
		SwitchTeamsAtRoundReset();

	//
	// Transfer all parameters that we know about
	//
	CPlayerId const *pThisPlayerId = engine->GetClientPlayerID( this->edict() );
	if ( pThisPlayerId && pThisPlayerId->IsValid() && pThisPlayerId->GetAccountID() && !IsBot() && CSGameRules() )
	{
		SetHumanPlayerAccountID( pThisPlayerId->GetAccountID() );
	}

	return true;
}

bool CCSPlayer::HandleCommand_JoinClass( void )
{

	int iClass = CS_CLASS_NONE;
	// Choose a random class based on the team.
	switch ( GetTeamNumber() )
	{
		case TEAM_CT :
		case TEAM_TERRORIST :
			iClass = PlayerModelInfo::GetPtr()->GetNextClassForTeam( GetTeamNumber() );
			break;
	}

	// Reset the player's state
	if ( State_Get() == STATE_ACTIVE )
	{
		CSGameRules()->CheckWinConditions();
	}

	if ( !IsBot() && State_Get() == STATE_ACTIVE ) // Bots are responsible about only switching classes when they join.
	{
		// Kill player if switching classes while alive.
		// This mimics goldsrc CS 1.6, and prevents a player from hiding, and switching classes to
		// make the opposing team think there are more enemies than there really are.
		CommitSuicide();
	}

	m_iClass = iClass;

	//if ( State_Get() == STATE_PICKINGTEAM )
	{
		//State_Transition( STATE_ACTIVE );
		GetIntoGame();
	}
	return true;
}

/*
void CheckStartMoney( void )
{
	if ( mp_startmoney.GetInt() > 16000 )
	{
		mp_startmoney.SetInt( 16000 );
	}
	else if ( mp_startmoney.GetInt() < 800 )
	{
		mp_startmoney.SetInt( 800 );
	}
}
*/

void CCSPlayer::GetIntoGame()
{
	// Set their model and if they're allowed to spawn right now, put them into the world.
	//SetPlayerModel( iClass );

	SetFOV( this, 0 );
	m_flLastAction = gpGlobals->curtime;

	CCSGameRules *MPRules = CSGameRules();

/*	//MIKETODO: Escape gameplay ?
	if ( ( MPRules->m_bMapHasEscapeZone == true ) && ( m_iTeam == TEAM_CT ) )
	{
		ResetAccount();

		CheckStartMoney();
		AddAccount( (int )startmoney.value, false );
	}
	*/

//	bool bSpawnNow = IsAbleToInstantRespawn();
//	if ( CSGameRules() && !CSGameRules()->IsWarmupPeriod() && mp_use_respawn_waves.GetBool() && CSGameRules()->GetNextRespawnWave( GetTeamNumber(), NULL ) > gpGlobals->curtime )
//		bSpawnNow = false;

	//****************New Code by SupraFiend************
	if ( !MPRules->FPlayerCanRespawn( this ) )
	{
		// This player is joining in the middle of a round or is an observer. Put them directly into observer mode.
		//pev->deadflag		= DEAD_RESPAWNABLE;
		//pev->classname		= MAKE_STRING("player" );
		//pev->flags		   &= ( FL_PROXY | FL_FAKECLIENT );	// clear flags, but keep proxy and bot flags that might already be set
		//pev->flags		   |= FL_CLIENT | FL_SPECTATOR;
		//SetThink(PlayerDeathThink );

		State_Transition( STATE_OBSERVER_MODE );

		m_wasNotKilledNaturally = true;

		MPRules->CheckWinConditions();
	}
	else
	{
		State_Transition( STATE_ACTIVE );
		Spawn();

		MPRules->CheckWinConditions();

		// [menglish] Have the rules update anything related to a player spawning in late
		MPRules->SpawningLatePlayer(this );

		if( MPRules->GetRoundRestartTime() == 0.0f )
		{
			//Bomb target, no bomber and no bomb lying around.
			if( !MPRules->IsPlayingCoopMission() && !MPRules->IsPlayingGunGameProgressive() &&
				!MPRules->IsPlayingGunGameDeathmatch() && !MPRules->IsWarmupPeriod() &&
				MPRules->IsBombDefuseMap() && !MPRules->IsThereABomber() && !MPRules->IsThereABomb() )
			{
				MPRules->GiveC4ToRandomPlayer(); //Checks for terrorists.
			}
		}

		// If a new terrorist is entering the fray, then up the # of potential escapers.
		if ( GetTeamNumber() == TEAM_TERRORIST )
			MPRules->m_iNumEscapers++;

		// [menglish] Reset Round Based Achievement Variables
		ResetRoundBasedAchievementVariables();

		// HACK: Joining from the observer team happens here instead of with the rest of the team... set round start money
		m_unRoundStartEquipmentValue = RecalculateCurrentEquipmentValue();

		// resetting takes away the players' weapons on first spawn....
		//if ( MPRules && MPRules->IsWarmupPeriod() )
		//	Reset( false );

		if ( !IsObserver() )
		{
			IGameEvent * event = gameeventmanager->CreateEvent( "player_spawned" );

			// Check for a pending round restart in order to determine if the 'post team select' overlay needs to be shown
			int nRestartTime = static_cast<int>( std::ceil( CSGameRules( )->GetRoundRestartTime() ) );

			// If there are needed players then a round restart will be pending after they connect
			bool bNeeded = false;
			CSGameRules( )->NeededPlayersCheck( bNeeded );

			// If there are no bots on this map then bypass the overlay
			ConVarRef bot_quota( "bot_quota" );

			if ( event )
			{
				event->SetInt( "userid", GetUserID() );
				event->SetBool( "inrestart", ( !CSGameRules()->IsPlayingTraining() && ( bot_quota.GetInt() > 0 ) && ( nRestartTime > 0 || bNeeded ) ) );
				gameeventmanager->FireEvent( event );
			}
		}
	}
}

int CCSPlayer::PlayerClass() const
{
	return m_iClass;
}

bool CCSPlayer::SelectSpawnSpot( const char *pEntClassName, CBaseEntity* &pStartSpot )
{
	CBaseEntity* pSpot = pStartSpot;

	const int kNumSpawnSpotsToScan = 32;	// Scanning spawn points loops around, so it's ok to scan same points multiple times

	if ( V_strcmp( pEntClassName, "info_player_counterterrorist" ) == 0 )
	{
		for ( int i = kNumSpawnSpotsToScan; i > 0; i-- )
		{
			pSpot = ( CSGameRules()->GetNextSpawnpoint( TEAM_CT ) );

			if ( pSpot && g_pGameRules->IsSpawnPointValid( pSpot, this ) && pSpot->GetAbsOrigin() != Vector( 0, 0, 0 ) )
			{
				pStartSpot = pSpot;
				return true;
			}
		}
	}
	else if ( V_strcmp( pEntClassName, "info_player_terrorist" ) == 0 )
	{
		for ( int i = kNumSpawnSpotsToScan; i > 0; i-- )
		{
			pSpot = ( CSGameRules()->GetNextSpawnpoint( TEAM_TERRORIST ) );

			if ( pSpot && g_pGameRules->IsSpawnPointValid( pSpot, this ) && pSpot->GetAbsOrigin() != Vector( 0, 0, 0 ) )
			{
				pStartSpot = pSpot;
				return true;
			}
		}
	}
	else if ( V_strcmp( pEntClassName, "info_enemy_terrorist_spawn" ) == 0 )
	{
		if ( mp_randomspawn_los.GetBool() == false )
		{
			for ( int i = kNumSpawnSpotsToScan; i > 0; i-- )
			{
				pSpot = ( CSGameRules()->GetNextSpawnpoint( TEAM_TERRORIST ) );

				bool bIsValid = true;
				if ( !pSpot || g_pGameRules->IsSpawnPointValid( pSpot, this ) == false || pSpot->GetAbsOrigin() == Vector( 0, 0, 0 ) )
					bIsValid = false;

				if ( bIsValid )
				{
					pStartSpot = pSpot;
					return true;
				}
				else
				{
					Msg( "FAILED TO GET A VALID SPAWN SPOT\n" );
				}
			}
		}

		// if we made it down here, we just need to find any valid spot

		CBaseEntity* pSpotValidButVisible = nullptr;

		while ( true )
		{
			pSpot = gEntList.FindEntityByClassname( pSpot, pEntClassName );
			SpawnPoint* pSpawnpoint = static_cast< SpawnPoint* >( pSpot );

			bool bSpawnValid = g_pGameRules->IsSpawnPointValid( pSpawnpoint, this );
			// check if pSpot is valid
			if ( pSpawnpoint && pSpawnpoint->IsEnabled() && bSpawnValid && pSpawnpoint->GetAbsOrigin() != Vector( 0, 0, 0 ) )
			{
				if ( mp_randomspawn_los.GetBool() )
				{
					if ( CSGameRules() && CSGameRules()->IsSpawnPointHiddenFromOtherPlayers( pSpawnpoint, this, TEAM_CT )
						 && UTIL_IsRandomSpawnFarEnoughAwayFromTeam( pSpawnpoint->GetAbsOrigin(), TEAM_CT ) )
					{
						pStartSpot = pSpawnpoint;
						return true;
					}
					else	// the spawn point is either hidden, or we don't care
					{
						pSpotValidButVisible = pSpawnpoint;
					}
				}
				else	// the spawn point is either hidden, or we don't care
				{
					pSpotValidButVisible = pSpawnpoint;
				}
			}

			// if we're back to the start of the list
			if ( pSpawnpoint == pStartSpot )
			{
				// use the valid but unfortunately visible spot.
				if ( pSpotValidButVisible != nullptr )
				{
					pStartSpot = pSpotValidButVisible;
					return true;
				}
				else
				{
					pStartSpot = ( CSGameRules()->GetNextSpawnpoint( TEAM_TERRORIST ) );
					return true;
				}
				break;
			}
		}

//		for ( int i = kNumSpawnSpotsToScan; i > 0; i-- )
// 		{
// 			pSpot = ( CSGameRules()->GetNextSpawnpoint( TEAM_TERRORIST ) );
//
// 			bool bIsValid = true;
// 			if ( !pSpot || g_pGameRules->IsSpawnPointValid( pSpot, this ) == false || pSpot->GetAbsOrigin() == Vector( 0, 0, 0 ) )
// 				bIsValid = false;
//
// 			if ( CSGameRules()->IsPlayingCoopTilegen() && UTIL_IsVisibleToTeam( pSpot->GetAbsOrigin(), TEAM_CT ) == true )
// 				bIsValid = false;
//
// 			if ( CSGameRules()->IsPlayingCoopMission() )
// 			{
// 				if ( mp_randomspawn_los.GetBool() && GetTeamNumber() == TEAM_TERRORIST &&
// 					 CSGameRules()->IsSpawnPointHiddenFromOtherPlayers( pSpot, this, TEAM_CT ) == false )
// 				{
// 					bIsValid = false;
// 				}
// 			}
//
// 			if ( bIsValid )
// 			{
// 				pStartSpot = pSpot;
// 				return true;
// 			}
// 			else
// 			{
// 				Msg( "FAILED TO GET A VALID SPAWN SPOT\n" );
// 			}
// 		}
	}
	else
	{
		pSpot = pStartSpot;

		CBaseEntity* pSpotValidButVisible = nullptr;

		while ( true )
		{
			pSpot = gEntList.FindEntityByClassname( pSpot, pEntClassName );
			SpawnPoint* pSpawnpoint = static_cast< SpawnPoint* >( pSpot );

			bool bSpawnValid = g_pGameRules->IsSpawnPointValid( pSpawnpoint, this );
			// check if pSpot is valid
			if ( pSpawnpoint && pSpawnpoint->IsEnabled() && bSpawnValid && pSpawnpoint->GetAbsOrigin() != Vector( 0, 0, 0 ) )
			{
				if ( mp_randomspawn_los.GetBool() )
				{
					if ( CSGameRules() && CSGameRules()->IsSpawnPointHiddenFromOtherPlayers( pSpawnpoint, this )
						 && UTIL_IsRandomSpawnFarEnoughAwayFromTeam( pSpawnpoint->GetAbsOrigin(), TEAM_CT ) )
					{
						pStartSpot = pSpawnpoint;
						return true;
					}
					else	// the spawn point is either hidden, or we don't care
					{
						pSpotValidButVisible = pSpawnpoint;
					}
				}
				else	// the spawn point is either hidden, or we don't care
				{
					pSpotValidButVisible = pSpawnpoint;
				}
			}

			// if we're back to the start of the list
			if ( pSpawnpoint == pStartSpot )
			{
				// use the valid but unfortunately visible spot.
				if ( pSpotValidButVisible != nullptr )
				{
					pStartSpot = pSpotValidButVisible;
					return true;
				}
				else
				{
					if ( GetTeamNumber() == TEAM_CT )
						SelectSpawnSpot( "info_player_counterterrorist", pStartSpot );

					else if ( GetTeamNumber() == TEAM_TERRORIST )
						SelectSpawnSpot( "info_player_terrorist", pStartSpot );

					return true;
				}
				break;
			}
		}

		DevMsg( "CCSPlayer::SelectSpawnSpot: couldn't find valid spawn point.\n" );
	}

	return true;
}

//-----------------------------------------------------------------------------
// Purpose: Called directly after we select a spawn point and teleport to it
//-----------------------------------------------------------------------------
void CCSPlayer::PostSpawnPointSelection_Impl( )
{
	if(m_storedSpawnAngle.LengthSqr( ) > 0.0f || m_storedSpawnPosition != vec3_origin )
	{
		Teleport( &m_storedSpawnPosition, &m_storedSpawnAngle, &vec3_origin );
		m_storedSpawnPosition = vec3_origin;
		m_storedSpawnAngle.Init( );
	}
}

CBaseEntity* CCSPlayer::EntSelectSpawnPoint_Impl()
{
	CBaseEntity *pSpot;

	pSpot = nullptr;
	if ( CSGameRules()->IsLogoMap() )
	{
		// This is a logo map. Don't allow movement or logos or menus.
		SelectSpawnSpot( "info_player_logo", pSpot );
		LockPlayerInPlace();
		goto ReturnSpot;
	}
	else
	{
		// The map maker can force use of map-placed spawns in deathmatch using an info_map_parameters entity.
		bool bUseNormalSpawnsForDM = ( g_pMapInfo ? g_pMapInfo->m_bUseNormalSpawnsForDM : false );
		if ( !bUseNormalSpawnsForDM &&
			(	mp_randomspawn.GetInt() == GetTeamNumber() ||
				mp_randomspawn.GetInt() == 1 ) )
		{
			pSpot = g_pLastCTSpawn; // reusing g_pLastCTSpawn.
			// Randomize the start spot
			for ( int i = random_valve->RandomInt(1,10); i > 0; i-- )
			{
				pSpot = gEntList.FindEntityByClassname( pSpot, "info_deathmatch_spawn" );
			}
			if ( !pSpot )  // skip over the null point
				pSpot = gEntList.FindEntityByClassname( pSpot, "info_deathmatch_spawn" );

			if ( SelectSpawnSpot( "info_deathmatch_spawn", pSpot ))
			{
				g_pLastCTSpawn = pSpot;
				goto ReturnSpot;
			}
		}

		else if ( GetTeamNumber() == TEAM_CT )
		{
			pSpot = g_pLastCTSpawn;
// 			if ( CSGameRules()->IsPlayingGunGameProgressive() )
// 			{
// 				if ( SelectSpawnSpot( "info_armsrace_counterterrorist", pSpot ) )
// 				{
// 					g_pLastCTSpawn = pSpot;
// 					goto ReturnSpot;
// 				}
// 			}

			if ( SelectSpawnSpot( "info_player_counterterrorist", pSpot ) )
			{
				g_pLastCTSpawn = pSpot;
				goto ReturnSpot;
			}
		}

		/*********************************************************/
		// The terrorist spawn points
		else if ( GetTeamNumber() == TEAM_TERRORIST )
		{
			pSpot = g_pLastTerroristSpawn;

// 			if ( CSGameRules()->IsPlayingGunGameProgressive() )
// 			{
// 				if ( SelectSpawnSpot( "info_armsrace_terrorist", pSpot ) )
// 				{
// 					g_pLastCTSpawn = pSpot;
// 					goto ReturnSpot;
// 				}
// 			}

			const char* szTSpawnEntName = "info_player_terrorist";
			if ( CSGameRules()->IsPlayingCoopMission() )
				szTSpawnEntName = "info_enemy_terrorist_spawn";

			if ( SelectSpawnSpot( szTSpawnEntName, pSpot ) )
			{
				g_pLastTerroristSpawn = pSpot;
				goto ReturnSpot;
			}
		}
	}

	// If forced startspot is set, (re )spawn there.
	// never attempt to use any random spots because we don't want CTs spawning in Ts buyzone
	if ( !!gpGlobals->startspot && V_strlen( STRING(gpGlobals->startspot ) ) )
	{
		pSpot = gEntList.FindEntityByTarget( nullptr, STRING(gpGlobals->startspot ) );
		if ( pSpot )
			goto ReturnSpot;
	}

ReturnSpot:
	if ( !pSpot )
	{
		if( CSGameRules()->IsLogoMap() )
			Warning( "PutClientInServer: no info_player_logo on level\n" );
		else
			Warning( "PutClientInServer: no info_player_start on level\n" );

		return CBaseEntity::Instance( INDEXENT(0 ) );
	}

	return pSpot;
}

void CCSPlayer::SetProgressBarTime( int barTime )
{
	m_iProgressBarDuration = barTime;
	m_flProgressBarStartTime = this->m_flSimulationTime;
}

void CCSPlayer::PlayerDeathThink_Impl()
{
}

void CCSPlayer::ResetForceTeamThink()
{
	m_fForceTeam = -1.0f;
	SetContextThink( &CBasePlayer::PlayerForceTeamThink, TICK_NEVER_THINK, CS_FORCE_TEAM_THINK_CONTEXT );
}

void CCSPlayer::PlayerForceTeamThink_Impl()
{
	if ( GetTeamNumber() != TEAM_UNASSIGNED )
	{
		// player joined a team between last think and now
		ResetForceTeamThink();
		return;
	}

	SetContextThink( &CBasePlayer::PlayerForceTeamThink, gpGlobals->curtime + 0.5f, CS_FORCE_TEAM_THINK_CONTEXT );

	if ( m_fForceTeam == -1.0f )
	{
		ConVarRef cvTime( "mp_force_pick_time" );
		m_fForceTeam = gpGlobals->curtime + cvTime.GetFloat();
	}

	if ( gpGlobals->curtime > m_fForceTeam )
	{
		// selection time expired. try to auto team.
		if ( !HandleCommand_JoinTeam( 0, false ) )
		{
			// failed to join CT, T, or spectator. Force disconnect.
			engine->ClientCommand( edict(), "disconnect\n" );
		}
	}
}
