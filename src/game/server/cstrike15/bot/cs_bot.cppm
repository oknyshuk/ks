// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

module;
#include "edict.h"
#include "igameevents.h"
#include "cs_bot_manager.h"
#include "declare_class.h"
#include "responserules/response_types.h"
#include "../../ai_criteria.h"
// headers the original (pre-split) context of these declarations included
#include <stddef.h>
#include "studio.h"
#include "animation.h"
#include "bone_setup.h"
#include "datacache/idatacache.h"
#include "eiface.h"
#include "networkvar.h"
#include "reflect_annotations.h"
#include "server_class.h"
#include "vscript/ivscript.h"
#include "baseentity.h"
#include "predictable_entity.h"
#include "vscript_game.h"
#include "gamestringpool.h"
#include "vphysics/constraints.h"
#include "vphysics_interface.h"
#include "props_shared.h"
#include "bone_accessor.h"
#include "vcollide_parse.h"
#include "materialsystem/imaterial.h"

module ks.server:cstrike15.bot.cs_bot;

import std;
import std.compat;
import ks.core.platform;
import ks.core.random;
import ks.math.compressed_vector;
import ks.math.vector;
import ks.platform;
import ks.tier1.closed_set;
import ks.tier1.convar;
import ks.tier1.reflect_wirevar;
import ks.core.basetypes;
import ks.core.wchartypes;
import ks.tier1.exprevaluator;
import ks.game.shareddefs;
import :animating;
import :breakable;
import :brush;
import :combat_character;
import :core_types;
import :cstrike15.bot.bot;
import :cstrike15.gamerules;
import :cstrike15.nav;
import :cstrike15.player;
import :cstrike15.stats;
import :cstrike15.weapons;
import :effects;
import :entity;
import :entity_core;
import :entity_handle;
import :entity_io;
import :entity_list;
import :env;
import :flex;
import :game_system;
import :gamerules;
import :logic;
import :nav;
import :phys_objects;
import :physics;
import :player;
import :props;
import :reflect_fields;
import :shared_defs;
import :sharedvar;
import :sound;
import :tempent;
import :triggers;
import :vscript_glue;
import :weapon_info;



using namespace ::ks::reflect;


/**
 * Given one team, return the other
 */
inline int OtherTeam( int team )
{
	return (team == TEAM_TERRORIST) ? TEAM_CT : TEAM_TERRORIST;
}

#undef DECLARE_BOTMANAGER_EVENT_LISTENER
#undef DECLARE_CSBOTMANAGER_EVENT_LISTENER


using namespace ::ks::reflect;



using namespace ::ks::reflect;

//
// Author: Michael S. Booth (mike@turtlerockstudios.com), 2003
//
// NOTE: The CS Bot code uses Doxygen-style comments. If you run Doxygen over this code, it will 
// auto-generate documentation.  Visit www.doxygen.org to download the system for free.
//

//--------------------------------------------------------------------------------------------------------------
/**
 * For use with player->m_rgpPlayerItems[]
 */
enum InventorySlotType
{
	PRIMARY_WEAPON_SLOT = 1,
	PISTOL_SLOT,
	KNIFE_SLOT,
	GRENADE_SLOT,
	C4_SLOT
};

// The concrete states; the set they form replaces the former virtuals of BotState.
inline constexpr std::meta::info kBotStates[] = {
	^^IdleState,
	^^HuntState,
	^^AttackState,
	^^InvestigateNoiseState,
	^^BuyState,
	^^MoveToState,
	^^FetchBombState,
	^^PlantBombState,
	^^DefuseBombState,
	^^PickupHostageState,
	^^HideState,
	^^EscapeFromBombState,
	^^FollowState,
	^^UseEntityState,
	^^OpenDoorState,
	^^EscapeFromFlamesState,
};
using BotStateKinds = ks::closed_set< ^^BotState, kBotStates >;

inline IdleState::IdleState( void ) : BotState( BotStateKinds::kind_of< IdleState > ) { }
inline HuntState::HuntState( void ) : BotState( BotStateKinds::kind_of< HuntState > ) { }
inline AttackState::AttackState( void ) : BotState( BotStateKinds::kind_of< AttackState > ) { }
inline InvestigateNoiseState::InvestigateNoiseState( void ) : BotState( BotStateKinds::kind_of< InvestigateNoiseState > ) { }
inline BuyState::BuyState( void ) : BotState( BotStateKinds::kind_of< BuyState > ) { }
inline MoveToState::MoveToState( void ) : BotState( BotStateKinds::kind_of< MoveToState > ) { }
inline FetchBombState::FetchBombState( void ) : BotState( BotStateKinds::kind_of< FetchBombState > ) { }
inline PlantBombState::PlantBombState( void ) : BotState( BotStateKinds::kind_of< PlantBombState > ) { }
inline DefuseBombState::DefuseBombState( void ) : BotState( BotStateKinds::kind_of< DefuseBombState > ) { }
inline PickupHostageState::PickupHostageState( void ) : BotState( BotStateKinds::kind_of< PickupHostageState > ) { }
inline HideState::HideState( void ) : BotState( BotStateKinds::kind_of< HideState > ) { }
inline EscapeFromBombState::EscapeFromBombState( void ) : BotState( BotStateKinds::kind_of< EscapeFromBombState > ) { }
inline FollowState::FollowState( void ) : BotState( BotStateKinds::kind_of< FollowState > ) { }
inline UseEntityState::UseEntityState( void ) : BotState( BotStateKinds::kind_of< UseEntityState > ) { }
inline OpenDoorState::OpenDoorState( void ) : BotState( BotStateKinds::kind_of< OpenDoorState > ) { }
inline EscapeFromFlamesState::EscapeFromFlamesState( void ) : BotState( BotStateKinds::kind_of< EscapeFromFlamesState > ) { }

inline void BotState::OnEnter( CCSBot *bot ) { BotStateKinds::dispatch< ^^BotState::OnEnter_Impl >( this, m_kind, bot ); }
inline void BotState::OnUpdate( CCSBot *bot ) { BotStateKinds::dispatch< ^^BotState::OnUpdate_Impl >( this, m_kind, bot ); }
inline void BotState::OnExit( CCSBot *bot ) { BotStateKinds::dispatch< ^^BotState::OnExit_Impl >( this, m_kind, bot ); }
inline const char *BotState::GetName( void ) const { return BotStateKinds::dispatch< ^^BotState::GetName_Impl >( this, m_kind ); }

//
// Inlines
//

	

//--------------------------------------------------------------------------------------------------------------
/**
 * Return true if the given weapon is a sniper rifle
 */
inline bool IsSniperRifle( CWeaponCSBase *weapon )
{
	if (weapon == nullptr)
		return false;

	return weapon->IsKindOf(WEAPONTYPE_SNIPER_RIFLE);
}

//--------------------------------------------------------------------------------------------------------------
/**
 * Functor used with NavAreaBuildPath()
 */
class PathCost
{
public:
	PathCost( CCSBot *bot, RouteType route = SAFEST_ROUTE );

	// HPE_TODO[pmf]: check that these new parameters are okay to be ignored
	float operator() ( CNavArea *area, CNavArea *fromArea, const CNavLadder *ladder, const CFuncElevator *elevator, float length )
	{
        float dangerFactor = m_dangerFactor;

		if (fromArea == nullptr)
		{
			if (m_route == FASTEST_ROUTE)
				return 0.0f;

			// first area in path, cost is just danger
			return dangerFactor * area->GetDanger( m_bot->GetTeamNumber() );
		}
		else if ((fromArea->GetAttributes() & NAV_MESH_JUMP) && (area->GetAttributes() & NAV_MESH_JUMP))
		{
			// cannot actually walk in jump areas - disallow moving from jump area to jump area
			return -1.0f;
		}
		if ( area->GetAttributes() & NAV_MESH_NO_HOSTAGES && m_bot->GetHostageEscortCount() )
		{
			// if we're leading hostages, don't try to go where they can't
			return -1.0f;
		}
		else
		{
			// compute distance from previous area to this area
			float dist;
			if (ladder)
			{
				// ladders are slow to use
				const float ladderPenalty = 1.0f; // 3.0f;
				dist = ladderPenalty * ladder->m_length;

				// if we are currently escorting hostages, avoid ladders (hostages are confused by them)
				//if (m_bot->GetHostageEscortCount())
				//	dist *= 100.0f;
			}
			else
			{
				dist = (area->GetCenter() - fromArea->GetCenter()).Length();
			}

			// compute distance travelled along path so far
			float cost = dist + fromArea->GetCostSoFar();

			// add cost of "jump down" pain unless we're jumping into water
			if (!area->IsUnderwater() && area->IsConnected( fromArea, NUM_DIRECTIONS ) == false)
			{
				// this is a "jump down" (one way drop) transition - estimate damage we will take to traverse it
				float fallDistance = -fromArea->ComputeGroundHeightChange( area );

				// if it's a drop-down ladder, estimate height from the bottom of the ladder to the lower area
				if ( ladder && ladder->m_bottom.z < fromArea->GetCenter().z && ladder->m_bottom.z > area->GetCenter().z )
				{
					fallDistance = ladder->m_bottom.z - area->GetCenter().z;
				}

				float fallDamage = m_bot->GetApproximateFallDamage( fallDistance );

				if (fallDamage > 0.0f)
				{
					// if the fall would kill us, don't use it
					const float deathFallMargin = 10.0f;
					if (fallDamage + deathFallMargin >= m_bot->GetHealth())
						return -1.0f;

					// if we need to get there in a hurry, ignore minor pain
					const float painTolerance = 15.0f * m_bot->GetProfile()->GetAggression() + 10.0f;
					if (m_route != FASTEST_ROUTE || fallDamage > painTolerance)
					{
						// cost is proportional to how much it hurts when we fall
						// 10 points - not a big deal, 50 points - ouch!
						cost += 100.0f * fallDamage * fallDamage;
					}
				}
			}

			// if this is a "crouch" or "walk" area, add penalty
			if (area->GetAttributes() & (NAV_MESH_CROUCH | NAV_MESH_WALK))
			{
				// these areas are very slow to move through
				float penalty = (m_route == FASTEST_ROUTE) ? 20.0f : 5.0f;

				// avoid crouch areas if we are rescuing hostages 
				if ((area->GetAttributes() & NAV_MESH_CROUCH) && m_bot->GetHostageEscortCount())
				{
					penalty *= 3.0f;
				}

				cost += penalty * dist;
			}

			// if this is a "jump" area, add penalty
			if (area->GetAttributes() & NAV_MESH_JUMP)
			{
				// jumping can slow you down
				//const float jumpPenalty = (m_route == FASTEST_ROUTE) ? 100.0f : 0.5f;
				const float jumpPenalty = 1.0f;
				cost += jumpPenalty * dist;
			}

			// if this is an area to avoid, add penalty
			if ( area->IsDamaging() )
			{
				const float damagingPenalty = 100.0f;
				cost += damagingPenalty * dist;
			}

			// if this is an area to avoid, add penalty
			if (area->GetAttributes() & NAV_MESH_AVOID)
			{
				const float avoidPenalty = 20.0f;
				cost += avoidPenalty * dist;
			}

			if (m_route == SAFEST_ROUTE)
			{
				// add in the danger of this path - danger is per unit length traveled
				cost += dist + ( dist * dangerFactor * area->GetDanger( m_bot->GetTeamNumber() ) );
			}

			// this term causes the same bot to choose different routes over time,
			// but keep the same route for a period in case of repaths
			int timeMod = (int)( gpGlobals->curtime / 10.0f ) + 1;
			
			int uniqueID = ((std::size_t)area) >> 7; // areas are 128-byte aligned, so shift address over
			// We just need a unique number approximately between 1 and 300, so take the mod 293 because it's prime
			unsigned int nRandomCost = ( unsigned int )( m_bot->entindex() * uniqueID * timeMod ) % 293;
			cost += 1.0f + (float)nRandomCost;

			if (!m_bot->IsAttacking())
			{
				// add in cost of teammates in the way

				// approximate density of teammates based on area
				float size = (area->GetSizeX() + area->GetSizeY())/2.0f;

				// degenerate check
				if (size >= 1.0f)
				{
					// cost is proportional to the density of teammates in this area
					const float costPerFriendPerUnit = 50000.0f;
					cost += costPerFriendPerUnit * (float)area->GetPlayerCount( m_bot->GetTeamNumber() ) / size;
				}
			}

			return cost;
		}
	}

private:
	CCSBot *	m_bot;
	RouteType	m_route;
	float		m_dangerFactor;
};

inline CCSBot *ToCSBot( CBaseEntity *pEntity )
{
	// CCSBot is the only bot class: every fake client is a CCSBot, except the GOTV/replay proxies (plain CCSPlayers)
	if ( !pEntity || !pEntity->IsPlayer() )
		return nullptr;

	CBasePlayer *pPlayer = static_cast<CBasePlayer*>( pEntity );
	if ( !pPlayer->IsBot() || pPlayer->IsHLTV() || pPlayer->IsReplay() )
		return nullptr;

	return static_cast<CCSBot*>( pPlayer );
}

//--------------------------------------------------------------------------------------------------------------
//
// Prototypes
//
extern int GetBotFollowCount( CCSPlayer *leader );
extern const Vector *FindNearbyRetreatSpot( CCSBot *me, float maxRange = 250.0f );
extern const HidingSpot *FindInitialEncounterSpot( CBaseEntity *me, const Vector &searchOrigin, float enemyArriveTime, float maxRange, bool isSniper );



using namespace ::ks::reflect;
inline constexpr auto UNDEFINED_COUNT = 0xFFFF;
inline constexpr auto COUNT_CURRENT_ENEMIES = 0xFF; // use the number of enemies we see right when we speak
inline constexpr auto COUNT_MANY = 4; // equal to or greater than this is "many"

/// @todo Make Place a class with member fuctions for this
bool GetRandomSpotAtPlace( Place place, Vector *pPos );

//----------------------------------------------------------------------------------------------------
class BotHelpMeme : public BotMeme
{
public:
	BotHelpMeme( Place place = UNDEFINED_PLACE );
	void Interpret_Impl( CCSBot *sender, CCSBot *receiver ) const;		///< cause the given bot to act on this meme

private:
	Place m_place;			///< where the help is needed
};

//----------------------------------------------------------------------------------------------------
class BotBombsiteStatusMeme : public BotMeme
{
public:
	enum StatusType { CLEAR, PLANTED };

	BotBombsiteStatusMeme( int zoneIndex, StatusType status );
	void Interpret_Impl( CCSBot *sender, CCSBot *receiver ) const;		///< cause the given bot to act on this meme

private:
	int m_zoneIndex;			///< the bombsite
	StatusType m_status;		///< whether it is cleared or the bomb is there (planted)
};

//----------------------------------------------------------------------------------------------------
class BotBombStatusMeme : public BotMeme
{
public:
	BotBombStatusMeme( CSGameState::BombState state, const Vector &pos );
	void Interpret_Impl( CCSBot *sender, CCSBot *receiver ) const;		///< cause the given bot to act on this meme

private:
	CSGameState::BombState m_state;
	Vector m_pos;
};

//----------------------------------------------------------------------------------------------------
class BotFollowMeme : public BotMeme
{
public:
	BotFollowMeme( void );
	void Interpret_Impl( CCSBot *sender, CCSBot *receiver ) const;		///< cause the given bot to act on this meme
};

//----------------------------------------------------------------------------------------------------
class BotDefendHereMeme : public BotMeme
{
public:
	BotDefendHereMeme( const Vector &pos );
	void Interpret_Impl( CCSBot *sender, CCSBot *receiver ) const;		///< cause the given bot to act on this meme

private:
	Vector m_pos;
};

//----------------------------------------------------------------------------------------------------
class BotWhereBombMeme : public BotMeme
{
public:
	BotWhereBombMeme( void );
	void Interpret_Impl( CCSBot *sender, CCSBot *receiver ) const;		///< cause the given bot to act on this meme
};

//----------------------------------------------------------------------------------------------------
class BotRequestReportMeme : public BotMeme
{
public:
	BotRequestReportMeme( void );
	void Interpret_Impl( CCSBot *sender, CCSBot *receiver ) const;		///< cause the given bot to act on this meme
};

//----------------------------------------------------------------------------------------------------
class BotAllHostagesGoneMeme : public BotMeme
{
public:
	BotAllHostagesGoneMeme( void );
	void Interpret_Impl( CCSBot *sender, CCSBot *receiver ) const;		///< cause the given bot to act on this meme
};

//----------------------------------------------------------------------------------------------------
class BotHostageBeingTakenMeme : public BotMeme
{
public:
	BotHostageBeingTakenMeme( void );
	void Interpret_Impl( CCSBot *sender, CCSBot *receiver ) const;		///< cause the given bot to act on this meme
};

//----------------------------------------------------------------------------------------------------
class BotHeardNoiseMeme : public BotMeme
{
public:
	BotHeardNoiseMeme( void );
	void Interpret_Impl( CCSBot *sender, CCSBot *receiver ) const;		///< cause the given bot to act on this meme
};

//----------------------------------------------------------------------------------------------------
class BotWarnSniperMeme : public BotMeme
{
public:
	BotWarnSniperMeme( void );
	void Interpret_Impl( CCSBot *sender, CCSBot *receiver ) const;		///< cause the given bot to act on this meme
};

// The concrete memes; the set they form replaces the former virtuals of BotMeme.
inline constexpr std::meta::info kBotMemes[] = {
	^^BotHelpMeme,
	^^BotBombsiteStatusMeme,
	^^BotBombStatusMeme,
	^^BotFollowMeme,
	^^BotDefendHereMeme,
	^^BotWhereBombMeme,
	^^BotRequestReportMeme,
	^^BotAllHostagesGoneMeme,
	^^BotHostageBeingTakenMeme,
	^^BotHeardNoiseMeme,
	^^BotWarnSniperMeme,
};
using BotMemeKinds = ks::closed_set< ^^BotMeme, kBotMemes >;

inline BotFollowMeme::BotFollowMeme( void ) : BotMeme( BotMemeKinds::kind_of< BotFollowMeme > ) { }
inline BotWhereBombMeme::BotWhereBombMeme( void ) : BotMeme( BotMemeKinds::kind_of< BotWhereBombMeme > ) { }
inline BotRequestReportMeme::BotRequestReportMeme( void ) : BotMeme( BotMemeKinds::kind_of< BotRequestReportMeme > ) { }
inline BotAllHostagesGoneMeme::BotAllHostagesGoneMeme( void ) : BotMeme( BotMemeKinds::kind_of< BotAllHostagesGoneMeme > ) { }
inline BotHostageBeingTakenMeme::BotHostageBeingTakenMeme( void ) : BotMeme( BotMemeKinds::kind_of< BotHostageBeingTakenMeme > ) { }
inline BotHeardNoiseMeme::BotHeardNoiseMeme( void ) : BotMeme( BotMemeKinds::kind_of< BotHeardNoiseMeme > ) { }
inline BotWarnSniperMeme::BotWarnSniperMeme( void ) : BotMeme( BotMemeKinds::kind_of< BotWarnSniperMeme > ) { }
inline BotHelpMeme::BotHelpMeme( Place place ) : BotMeme( BotMemeKinds::kind_of< BotHelpMeme > ), m_place( place ) { }
inline BotDefendHereMeme::BotDefendHereMeme( const Vector &pos ) : BotMeme( BotMemeKinds::kind_of< BotDefendHereMeme > ), m_pos( pos ) { }
inline void BotMeme::Interpret( CCSBot *sender, CCSBot *receiver ) const { BotMemeKinds::dispatch< ^^BotMeme::Interpret_Impl >( this, m_kind, sender, receiver ); }

/**
 * Return time last statement of given type was emitted by a teammate for the given place
 */

/**
 * Set time of last statement of given type was emitted by a teammate for the given place
 */

extern BotPhraseManager *TheBotPhrases;

// In player vs bot game modes, have the bots chatter about what they're doing to the players
class BotChatterCoop : public BotChatterInterface
{
	typedef BotChatterInterface BaseClass;
public:
	BotChatterCoop( CCSBot *me );
	void KilledMyEnemy_Impl( int nVictimID );
	void EnemiesRemaining_Impl( void );
	void CelebrateWin_Impl( void );
	void EnemySpotted_Impl( void );
};

inline constexpr std::meta::info kBotChatters[] = { ^^BotChatterInterface, ^^BotChatterCoop };
using BotChatterKinds = ks::closed_set< ^^BotChatterInterface, kBotChatters >;
