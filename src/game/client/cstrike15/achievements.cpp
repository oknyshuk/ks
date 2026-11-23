// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

module;
#include "declare_class.h"
#include "edict.h"
#include "iachievementmgr.h"
#include "igameevents.h"
#include "matchmaking/imatchframework.h"
#include "client_class.h"
#include "../predictable_entity.h"
#include "../reflect_recvtable.h"
module ks.client;


import :entity_kinds;
import std;
import ks.tier1.closed_set;
import std.compat;
import ks.core.platform;
import ks.game.cstrike15.cs_achievement_constants;
import ks.game.cstrike15.cs_achievementdefs;
import ks.platform;
import ks.tier1.convar;
import ks.tier1.iconvar;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import ks.tier1.keyvalues;
import ks.tier1.reflect_wirevar;
import ks.tier1.registry;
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
import :cstrike15.cs_team;
import :precache;
import :achievements_and_stats_interface;
import :cstrike15.cs_player_shared;
import ks.game.gamemovement;
import ks.core.color;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.vector;
import ks.tier1.interpolatedvar;
import ks.game.shareddefs;
import :econ.econ_item_schema_minimal;

class CAchievementMgr;
class CAchievement_StatGoal;
class CBaseAchievement;
class CCSPlayer;

using namespace ::ks::reflect;

// [dwenger] Necessary for sorting achievements by award time

ConVar achievements_easymode( side_registry(), "achievement_easymode", "0", FCVAR_CLIENTDLL | FCVAR_DEVELOPMENTONLY,
						 "Enables all stat-based achievements to be earned at 10% of goals" );

// global achievement mgr for CS
CAchievementMgr g_AchievementMgrCS;		

CAchievementMgr * CAchievementMgr::GetInstance()
{
	return &g_AchievementMgrCS;
}

CCSBaseAchievement::CCSBaseAchievement()
{
	m_kind = Kind::CSBase;
}

//-----------------------------------------------------------------------------
// Purpose: Determines the timestamp when the achievement is awarded
//-----------------------------------------------------------------------------
void CCSBaseAchievement::OnAchieved_Impl()
{
}

//-----------------------------------------------------------------------------
// Purpose: Returns the time values when the achievement was awarded.
//-----------------------------------------------------------------------------
bool CCSBaseAchievement::GetAwardTime( int& year, int& month, int& day, int& hour, int& minute, int& second )
{
	if ( GetUnlockTime() )
	{
		time_t timeOfDay = (time_t) GetUnlockTime( );

		// [dkorus] note, structuredTime is a pointer to a static structure that will last until another time structure function is called.
		struct tm* structuredTimePtr = localtime( &timeOfDay );
		if ( structuredTimePtr )
		{
			year = structuredTimePtr->tm_year + 1900;
			month = structuredTimePtr->tm_mon + 1;	// 0..11
			day = structuredTimePtr->tm_mday;
			hour = structuredTimePtr->tm_hour;
			minute = structuredTimePtr->tm_min;
			second = structuredTimePtr->tm_sec;
		}

		return true;
	}
	else
	{
		return false;
	}
}

void CCSBaseAchievement::GetSettings( KeyValues* pNodeOut )
{
	BaseClass::GetSettings(pNodeOut);

	pNodeOut->SetInt("unlockTime", GetUnlockTime());
}

void CCSBaseAchievement::ApplySettings( /* const */ KeyValues* pNodeIn )
{
	BaseClass::ApplySettings(pNodeIn);

	SetUnlockTime(pNodeIn->GetInt("unlockTime"));
}

/**
* Meta Achievement base class methods
*/
void CAchievement_Meta::Init_Impl()
{
	SetFlags( ACH_SAVE_GLOBAL );
	SetGoal( 1 );
}

void CAchievement_Meta::OnAchievementAwarded_Impl()
{
	if ( IsAchieved() )
		return;

	int iAchieved = 0;

	for ( int nRequirement : m_requirements )
	{
		CBaseAchievement* pAchievement = m_pAchievementMgr->GetAchievementByID(nRequirement, m_nUserSlot);
		contract_assert( pAchievement );

		if ( pAchievement->IsAchieved() )
			iAchieved++;
		else
			break;
	}

	if ( iAchieved == std::ssize( m_requirements ) )
	{
		AwardAchievement();
	}
}

void CAchievement_StatGoal::OnPlayerStatsUpdate_Impl( int nUserSlot )
{
	// when stats are updated by server, use most recent stat value
	const StatsCollection_t& roundStats = g_CSClientGameStats.GetLifetimeStats( nUserSlot );

	int iOldCount = GetCount();
	SetCount(roundStats[m_StatId]);
	if ( GetCount() != iOldCount )
	{
		m_pAchievementMgr->SetDirty(true, m_nUserSlot);
	}

	int iGoal = GetGoal();
	if (!IsAchieved() && iGoal > 0 )
	{
		if (achievements_easymode.GetBool())
		{
			iGoal /= 10;
			if ( iGoal == 0 )
				iGoal = 1;
		}

		if ( GetCount() >= iGoal )
		{
			AwardAchievement();
		}
	}
}

void CAchievement_Meta::AddRequirement( int nAchievementId )
{
	m_requirements.push_back( nAchievementId );
}

// The kind of an achievement class in AchievementKinds (defined at the end of the file, after the classes).
template < class T >
std::uint16_t AchievementKind();

// Makes an achievement of class T with its kind, ID, name and points.
template < class T >
T *NewAchievement( int iAchievementID, const char *pszName, int iPointValue, bool bHidden = false )
{
	T *pAchievement = new T();
	pAchievement->m_achievementKind = AchievementKind< T >();
	pAchievement->SetAchievementID( iAchievementID );
	pAchievement->SetName( pszName );
	pAchievement->SetPointValue( iPointValue );
	pAchievement->SetHideUntilAchieved( bHidden );
	return pAchievement;
}

// Registers one achievement per row of a table: Create< Table, I >::Make makes the achievement of row I.
template < const auto &Table, template < const auto &, std::size_t > class Create >
auto RegisterAchievements()
{
	return [] < std::size_t... I > ( std::index_sequence< I... > )
	{
		return std::array< CBaseAchievementHelper, sizeof...( I ) >{ CBaseAchievementHelper( &Create< Table, I >::Make )... };
	}( std::make_index_sequence< std::size( Table ) >{} );
}

// A stat goal achievement: awarded when a stat reaches the goal.
struct StatGoalDef
{
	int iAchievementID;
	const char *pszName;
	int iPointValue;
	CSStatType_t iStatId;
	int iGoal;
};

template < const auto &Table, std::size_t I >
struct CreateStatGoal
{
	static CBaseAchievement *Make()
	{
		const StatGoalDef &def = Table[I];
		CAchievement_StatGoal *pAchievement = NewAchievement< CAchievement_StatGoal >( def.iAchievementID, def.pszName, def.iPointValue );
		pAchievement->SetStatId( def.iStatId );
		pAchievement->SetGoal( def.iGoal );
		return pAchievement;
	}
};


static constexpr StatGoalDef kStatGoals[] = {
	{ CSEnemyKillsLow,		    "KILL_ENEMY_LOW",			10,	CSSTAT_KILLS,					25 }, //25
	{ CSEnemyKillsMed,		    "KILL_ENEMY_MED",			10,	CSSTAT_KILLS,					500 }, //500
	{ CSEnemyKillsHigh,		    "KILL_ENEMY_HIGH",			10,	CSSTAT_KILLS,					10000 }, //10000

	{ CSWinRoundsLow,			"WIN_ROUNDS_LOW",			10,	CSSTAT_ROUNDS_WON,				10 }, //10
	{ CSWinRoundsMed,            "WIN_ROUNDS_MED",			10,	CSSTAT_ROUNDS_WON,				200 }, //200
	{ CSWinRoundsHigh,		    "WIN_ROUNDS_HIGH",			10,	CSSTAT_ROUNDS_WON,				5000 }, //5000

	{ CSGGWinRoundsLow,			"WIN_GUN_GAME_ROUNDS_LOW",	10,	CSSTAT_GUN_GAME_MATCHES_WON,				1 },
	{ CSGGWinRoundsMed,          "WIN_GUN_GAME_ROUNDS_MED",			10,	CSSTAT_GUN_GAME_MATCHES_WON,				25 },
	{ CSGGWinRoundsHigh,		    "WIN_GUN_GAME_ROUNDS_HIGH",		10,	CSSTAT_GUN_GAME_MATCHES_WON,				100 },
	{ CSGGWinRoundsExtreme,	    "WIN_GUN_GAME_ROUNDS_EXTREME",		10,	CSSTAT_GUN_GAME_MATCHES_WON,				500 },
	{ CSGGWinRoundsUltimate,	    "WIN_GUN_GAME_ROUNDS_ULTIMATE",	10,	CSSTAT_GUN_GAME_MATCHES_WON,			1000 },

	{ CSGGRoundsLow,				"GUN_GAME_ROUNDS_LOW",		10,	CSSTAT_GUN_GAME_MATCHES_PLAYED,			100 },
	{ CSGGRoundsMed,				"GUN_GAME_ROUNDS_MED",		10,	CSSTAT_GUN_GAME_MATCHES_PLAYED,			500 },
	{ CSGGRoundsHigh,			"GUN_GAME_ROUNDS_HIGH",		10,	CSSTAT_GUN_GAME_MATCHES_PLAYED,			5000 },
	
	{ CSWinPistolRoundsLow,	    "WIN_PISTOLROUNDS_LOW",		10,	CSSTAT_PISTOLROUNDS_WON,		5 }, //5
	{ CSWinPistolRoundsMed,	    "WIN_PISTOLROUNDS_MED",		10,	CSSTAT_PISTOLROUNDS_WON,		25 }, //25
	{ CSWinPistolRoundsHigh,	    "WIN_PISTOLROUNDS_HIGH",	10,	CSSTAT_PISTOLROUNDS_WON,		250 }, //250

	{ CSMoneyEarnedLow,		    "EARN_MONEY_LOW",			10,	CSSTAT_MONEY_EARNED,			50000 }, //125000
	{ CSMoneyEarnedMed,		    "EARN_MONEY_MED",			10,	CSSTAT_MONEY_EARNED,			2500000 }, //2500000
	{ CSMoneyEarnedHigh,		    "EARN_MONEY_HIGH",			10,	CSSTAT_MONEY_EARNED,			50000000 }, //50000000

	{ CSGiveDamageLow,		    "GIVE_DAMAGE_LOW",			10,	CSSTAT_DAMAGE,					2500 }, //2500
	{ CSGiveDamageMed,		    "GIVE_DAMAGE_MED",			10,	CSSTAT_DAMAGE,					50000 }, //50000
	{ CSGiveDamageHigh,		    "GIVE_DAMAGE_HIGH",			10,	CSSTAT_DAMAGE,					1000000 }, //1000000

	{ CSEnemyKillsDeagle,		"KILL_ENEMY_DEAGLE",		5,	CSSTAT_KILLS_DEAGLE,			200 }, //200
//	{ CSEnemyKillsUSP,		    "KILL_ENEMY_USP",			5,	CSSTAT_KILLS_USP,				200 }, //200
	{ CSEnemyKillsGlock,		    "KILL_ENEMY_GLOCK",			5,	CSSTAT_KILLS_GLOCK,				100 }, //200
	{ CSEnemyKillsHKP2000,	    "KILL_ENEMY_HKP2000",		5,	CSSTAT_KILLS_HKP2000,			100 },
//	{ CSEnemyKillsP228,		    "KILL_ENEMY_P228",			5,	CSSTAT_KILLS_P228,				200 }, //200
	{ CSEnemyKillsElite,		    "KILL_ENEMY_ELITE",			5,	CSSTAT_KILLS_ELITE,				25 }, //100
	{ CSEnemyKillsFiveSeven,	    "KILL_ENEMY_FIVESEVEN",		5,	CSSTAT_KILLS_FIVESEVEN,			25 }, //100
	{ CSEnemyKillsP250,		    "KILL_ENEMY_P250",			5,	CSSTAT_KILLS_P250,				25 },

	{ CSEnemyKillsTaser,			"KILL_ENEMY_TASER",			5,	CSSTAT_KILLS_TASER,				10 }, //100

	{ CSEnemyKillsAWP,		    "KILL_ENEMY_AWP",			5,	CSSTAT_KILLS_AWP,				500 }, //1000
	{ CSEnemyKillsAK47,		    "KILL_ENEMY_AK47",			5,	CSSTAT_KILLS_AK47,				1000 }, //1000
	{ CSEnemyKillsM4A1,		    "KILL_ENEMY_M4A1",			5,	CSSTAT_KILLS_M4A1,				1000 }, //1000
	{ CSEnemyKillsAUG,		    "KILL_ENEMY_AUG",			5,	CSSTAT_KILLS_AUG,				250 }, //500
//	{ CSEnemyKillsSG552,		    "KILL_ENEMY_SG552",         5,	CSSTAT_KILLS_SG552,				500 }, //500
//	{ CSEnemyKillsSG550,		    "KILL_ENEMY_SG550",			5,	CSSTAT_KILLS_SG550,				500 }, //500
//	{ CSEnemyKillsGALIL,		    "KILL_ENEMY_GALIL",			5,	CSSTAT_KILLS_GALIL,				500 },
	{ CSEnemyKillsGALILAR,		"KILL_ENEMY_GALILAR",		5,	CSSTAT_KILLS_GALILAR,			250 },
	{ CSEnemyKillsFAMAS,		    "KILL_ENEMY_FAMAS",			5,	CSSTAT_KILLS_FAMAS,				100 }, //500
//	{ CSEnemyKillsScout,		    "KILL_ENEMY_SCOUT",			5,	CSSTAT_KILLS_SCOUT,				1000 }, //1000
	{ CSEnemyKillsG3SG1,		    "KILL_ENEMY_G3SG1",			5,	CSSTAT_KILLS_G3SG1,				100 }, //500
//	{ CSEnemyKillsSCAR17,	    "KILL_ENEMY_SCAR17",		5,	CSSTAT_KILLS_SCAR17,			1000 },
	{ CSEnemyKillsSCAR20,	    "KILL_ENEMY_SCAR20",		5,	CSSTAT_KILLS_SCAR20,			100 },
	{ CSEnemyKillsSG556,		    "KILL_ENEMY_SG556",			5,	CSSTAT_KILLS_SG556,				100 },
	{ CSEnemyKillsSSG08,		    "KILL_ENEMY_SSG08",			5,	CSSTAT_KILLS_SSG08,				100 },

	{ CSEnemyKillsP90,		    "KILL_ENEMY_P90",			5,	CSSTAT_KILLS_P90,				500 }, //1000
	{ CSEnemyKillsTec9,			"KILL_ENEMY_TEC9",			5,	CSSTAT_KILLS_TEC9,				100 }, //100
	{ CSEnemyKillsBizon,			"KILL_ENEMY_BIZON",			5,	CSSTAT_KILLS_BIZON,				250 },
//	{ CSEnemyKillsMP5NAVY,	    "KILL_ENEMY_MP5NAVY",		5,	CSSTAT_KILLS_MP5NAVY,			1000 }, //1000
//	{ CSEnemyKillsTMP,		    "KILL_ENEMY_TMP",			5,	CSSTAT_KILLS_TMP,				500 }, //500
	{ CSEnemyKillsMAC10,		    "KILL_ENEMY_MAC10",			5,	CSSTAT_KILLS_MAC10,				100 }, //500
	{ CSEnemyKillsUMP45,		    "KILL_ENEMY_UMP45",			5,	CSSTAT_KILLS_UMP45,				250 }, //1000
	{ CSEnemyKillsMP7,		    "KILL_ENEMY_MP7",			5,	CSSTAT_KILLS_MP7,				250 },
	{ CSEnemyKillsMP9,		    "KILL_ENEMY_MP9",			5,	CSSTAT_KILLS_MP9,				100 },

//	{ CSEnemyKillsM3,			"KILL_ENEMY_M3",			5,	CSSTAT_KILLS_M3,				200 }, //200
	{ CSEnemyKillsXM1014,		"KILL_ENEMY_XM1014",		5,	CSSTAT_KILLS_XM1014,			200 }, //200
	{ CSEnemyKillsMag7,			"KILL_ENEMY_MAG7",			5,	CSSTAT_KILLS_MAG7,				50 },
	{ CSEnemyKillsSawedoff,		"KILL_ENEMY_SAWEDOFF",		5,	CSSTAT_KILLS_SAWEDOFF,			50 },
	{ CSEnemyKillsNova,			"KILL_ENEMY_NOVA",			5,	CSSTAT_KILLS_NOVA,				100 },

	{ CSEnemyKillsM249,		    "KILL_ENEMY_M249",			5,	CSSTAT_KILLS_M249,				100 }, //500
	{ CSEnemyKillsNegev,		    "KILL_ENEMY_NEGEV",			5,	CSSTAT_KILLS_NEGEV,				100 },
	{ CSEnemyKillsKnife,		    "KILL_ENEMY_KNIFE",			5,	CSSTAT_KILLS_KNIFE,				100 }, //100
	{ CSEnemyKillsHEGrenade,	    "KILL_ENEMY_HEGRENADE",		5,	CSSTAT_KILLS_HEGRENADE,			100 }, //500
	{ CSEnemyKillsMolotov,	    "KILL_ENEMY_MOLOTOV",		5,	CSSTAT_KILLS_MOLOTOV,			100 },

	{ CSHeadshots,				"HEADSHOTS",				5,	CSSTAT_KILLS_HEADSHOT,			250 }, //250
	{ CSKillsEnemyWeapon,		"KILLS_ENEMY_WEAPON",		5,	CSSTAT_KILLS_ENEMY_WEAPON,		100 }, //100

	{ CSKillEnemyBlinded,		"KILL_ENEMY_BLINDED",		5,	CSSTAT_KILLS_ENEMY_BLINDED,		25 }, //25

	{ CSDefuseBombsLow,          "BOMB_DEFUSE_LOW",			5,	CSSTAT_NUM_BOMBS_DEFUSED,		100 }, //100
	{ CSPlantBombsLow,		    "BOMB_PLANT_LOW",			5,	CSSTAT_NUM_BOMBS_PLANTED,		100 }, //100

	{ CSDefuseBombsTRLow,        "TR_BOMB_DEFUSE_LOW",		5,	CSSTAT_TR_NUM_BOMBS_DEFUSED,	5 },
	{ CSPlantBombsTRLow,		    "TR_BOMB_PLANT_LOW",		5,	CSSTAT_TR_NUM_BOMBS_PLANTED,	5 },

	{ CSRescueHostagesLow,	    "RESCUE_HOSTAGES_LOW",		5,	CSSTAT_NUM_HOSTAGES_RESCUED,	100 }, //100
	{ CSRescueHostagesMid,	    "RESCUE_HOSTAGES_MED",		5,	CSSTAT_NUM_HOSTAGES_RESCUED,	500 }, //500

	{ CSWinKnifeFightsLow,       "WIN_KNIFE_FIGHTS_LOW",		5,  CSSTAT_KILLS_KNIFE_FIGHT,       1 }, //1
	{ CSWinKnifeFightsHigh,      "WIN_KNIFE_FIGHTS_HIGH",	5,  CSSTAT_KILLS_KNIFE_FIGHT,       100 }, //100

//	{ CSDecalSprays,             "DECAL_SPRAYS",				5,	CSSTAT_DECAL_SPRAYS,            100 }, //100

	{ CSKillSnipers,             "KILL_SNIPERS",				5,	CSSTAT_KILLS_AGAINST_ZOOMED_SNIPER, 100 }, //100

//	{ CSWinMapCS_ASSAULT,        "WIN_MAP_CS_ASSAULT",       5,  CSSTAT_MAP_WINS_CS_ASSAULT,     100 }, //100
	{ CSWinMapCS_ITALY,          "WIN_MAP_CS_ITALY",         5,  CSSTAT_MAP_WINS_CS_ITALY,       100 }, //100
	{ CSWinMapCS_OFFICE,         "WIN_MAP_CS_OFFICE",        5,  CSSTAT_MAP_WINS_CS_OFFICE,      100 }, //100
	{ CSWinMapDE_AZTEC,          "WIN_MAP_DE_AZTEC",         5,  CSSTAT_MAP_WINS_DE_AZTEC,       100 }, //100
//	{ CSWinMapDE_CBBLE,          "WIN_MAP_DE_CBBLE",         5,  CSSTAT_MAP_WINS_DE_CBBLE,       100 }, //100
	{ CSWinMapDE_DUST2,          "WIN_MAP_DE_DUST2",         5,  CSSTAT_MAP_WINS_DE_DUST2,       100 }, //100
	{ CSWinMapDE_DUST,           "WIN_MAP_DE_DUST",          5,  CSSTAT_MAP_WINS_DE_DUST,        100 }, //100
	{ CSWinMapDE_INFERNO,        "WIN_MAP_DE_INFERNO",       5,  CSSTAT_MAP_WINS_DE_INFERNO,     100 }, //100
	{ CSWinMapDE_NUKE,           "WIN_MAP_DE_NUKE",          5,  CSSTAT_MAP_WINS_DE_NUKE,        100 }, //100
//	{ CSWinMapDE_PIRANESI,       "WIN_MAP_DE_PIRANESI",      5,  CSSTAT_MAP_WINS_DE_PIRANESI,    100 }, //100
//	{ CSWinMapDE_PRODIGY,        "WIN_MAP_DE_PRODIGY",       5,  CSSTAT_MAP_WINS_DE_PRODIGY,     100 }, //100
	{ CSWinMapDE_TRAIN,			"WIN_MAP_DE_TRAIN",			5,  CSSTAT_MAP_WINS_DE_TRAIN,		100 }, //100

// anticipating medals for these.  Just uncomment and add strings to cstrike15_english to enable
//	{ CSWinMapDE_VERTIGO,        "WIN_MAP_DE_VERTIGO",       5,  CSSTAT_MAP_WINS_DE_VERTIGO,       100 }, //100
//	{ CSWinMapDE_BALKAN,         "WIN_MAP_DE_BALKAN",        5,  CSSTAT_MAP_WINS_DE_BALKAN,       100 }, //100
//	{ CSWinMapAR_MONASTERY,	  "WIN_MAP_AR_MONASTERY",     5,  CSSTAT_MAP_WINS_AR_MONASTERY,    5 }, //100

// gungame maps
//	{ CSWinMatchDE_EMBASSY,       "WIN_MAP_DE_EMBASSY",      5,  CSSTAT_MAP_MATCHES_WON_EMBASSY,    5 }, //100
//	{ CSWinMatchDE_DEPOT,          "WIN_MAP_DE_DEPOT",         5,  CSSTAT_MAP_MATCHES_WON_DEPOT,       5 }, //100
	{ CSWinMatchDE_BANK,			"WIN_MAP_DE_BANK",			5,  CSSTAT_MAP_MATCHES_WON_BANK,        5 }, //100
	{ CSWinMatchAR_SHOOTS,		"WIN_MAP_AR_SHOOTS",		5,  CSSTAT_MAP_MATCHES_WON_SHOOTS,        5 }, //100

	{ CSWinMatchDE_STMARC,         "WIN_MAP_DE_STMARC",        5,  CSSTAT_MAP_MATCHES_WON_STMARC,      5 }, //100
	{ CSWinMatchDE_SUGARCANE,	"WIN_MAP_DE_SUGARCANE",		5,  CSSTAT_MAP_MATCHES_WON_SUGARCANE,     5 }, //100
	{ CSWinMatchDE_SAFEHOUSE,    "WIN_MAP_DE_SAFEHOUSE",     5,  CSSTAT_MAP_MATCHES_WON_SAFEHOUSE,       5 }, //100
	{ CSWinMatchDE_LAKE,			"WIN_MAP_DE_LAKE",			5,  CSSTAT_MAP_MATCHES_WON_LAKE,			5 }, //100
	{ CSWinMatchAR_BAGGAGE,		"WIN_MAP_AR_BAGGAGE",		5,  CSSTAT_MAP_MATCHES_WON_BAGGAGE,        5 }, //100
	{ CSWinMatchDE_SHORTTRAIN,	"WIN_MAP_DE_SHORTTRAIN",	5,  CSSTAT_MAP_MATCHES_WON_SHORTTRAIN,     5 }, //100

	{ CSDonateWeapons,           "DONATE_WEAPONS",           5,  CSSTAT_WEAPONS_DONATED,         100 }, //100

	{ CSDominationsLow,          "DOMINATIONS_LOW",          5,  CSSTAT_DOMINATIONS,             1 }, //1
	{ CSDominationsHigh,         "DOMINATIONS_HIGH",         5,  CSSTAT_DOMINATIONS,             10 }, //10
	{ CSDominationOverkillsLow,  "DOMINATION_OVERKILLS_LOW", 5,  CSSTAT_DOMINATION_OVERKILLS,    1 }, //1
	{ CSDominationOverkillsHigh, "DOMINATION_OVERKILLS_HIGH",5,  CSSTAT_DOMINATION_OVERKILLS,    100 }, //100
	{ CSRevengesLow,             "REVENGES_LOW",             5,  CSSTAT_REVENGES,                1 }, //1
	{ CSRevengesHigh,            "REVENGES_HIGH",            5,  CSSTAT_REVENGES,                20 }, //20
};
static auto g_StatGoalHelpers = RegisterAchievements< kStatGoals, CreateStatGoal >();

//-----------------------------------------------------------------------------
// Purpose: Generic server awarded achievement
//-----------------------------------------------------------------------------
class CAchievementCS_ServerAwarded : public CCSBaseAchievement
{
public:
	void Init_Impl() 
	{
		SetGoal(1);
		SetFlags( ACH_SAVE_GLOBAL );
	}
private:

	// server fires an event for this achievement, no other code within achievement necessary
};

struct ServerAwardedDef
{
	int iAchievementID;
	const char *pszName;
	int iPointValue;
};

template < const auto &Table, std::size_t I >
struct CreateServerAwarded
{
	static CBaseAchievement *Make()
	{
		const ServerAwardedDef &def = Table[I];
		return NewAchievement< CAchievementCS_ServerAwarded >( def.iAchievementID, def.pszName, def.iPointValue );
	}
};

// server triggered achievements
static constexpr ServerAwardedDef kServerAwarded[] = {
	{ CSBombDefuseCloseCall, "BOMB_DEFUSE_CLOSE_CALL", 5 },
//	{ CSDefuseAndNeededKit, "BOMB_DEFUSE_NEEDED_KIT", 5 },
	{ CSKilledDefuser, "KILL_BOMB_DEFUSER", 5 },
	{ CSWinBombPlant, "WIN_BOMB_PLANT", 5 },
	{ CSWinBombDefuse, "WIN_BOMB_DEFUSE", 5 },
	{ CSPlantBombWithin25Seconds, "BOMB_PLANT_IN_25_SECONDS", 5 },
	{ CSRescueAllHostagesInARound, "RESCUE_ALL_HOSTAGES", 5 },
	{ CSKillEnemyWithFormerGun, "KILL_WITH_OWN_GUN", 5 },
	{ CSKillingSpree, "KILLING_SPREE", 5 },
	{ CSKillTwoWithOneShot, "KILL_TWO_WITH_ONE_SHOT", 5 },
	{ CSKillEnemyReloading, "KILL_ENEMY_RELOADING", 5 },
	{ CSKillsWithMultipleGuns, "KILLS_WITH_MULTIPLE_GUNS", 5 },
	{ CSPosthumousGrenadeKill, "DEAD_GRENADE_KILL", 5 },
	{ CSKillEnemyTeam, "KILL_ENEMY_TEAM", 5 },
	{ CSLastPlayerAlive, "LAST_PLAYER_ALIVE", 5 },
	{ CSKillEnemyLastBullet, "KILL_ENEMY_LAST_BULLET", 5 },
	{ CSKillingSpreeEnder, "KILLING_SPREE_ENDER", 5 },
	{ CSKillEnemiesWhileBlind, "KILL_ENEMIES_WHILE_BLIND", 5 },
	{ CSKillEnemiesWhileBlindHard, "KILL_ENEMIES_WHILE_BLIND_HARD", 5 },
	{ CSDamageNoKill, "DAMAGE_NO_KILL", 5 },
	{ CSKillLowDamage, "KILL_LOW_DAMAGE", 5 },
	{ CSKilledRescuer, "KILL_HOSTAGE_RESCUER", 5 },
	{ CSSurviveGrenade, "SURVIVE_GRENADE", 5 },
	{ CSKilledDefuserWithGrenade, "KILLED_DEFUSER_WITH_GRENADE", 5 },
//	{ CSSurvivedHeadshotDueToHelmet, "SURVIVED_HEADSHOT_DUE_TO_HELMET", 5 },
	{ CSKillSniperWithSniper, "KILL_SNIPER_WITH_SNIPER", 5 },
	{ CSKillSniperWithKnife, "KILL_SNIPER_WITH_KNIFE", 5 },
	{ CSHipShot, "HIP_SHOT", 5 },
	{ CSKillWhenAtLowHealth, "KILL_WHEN_AT_LOW_HEALTH", 5 },
	{ CSGrenadeMultikill, "GRENADE_MULTIKILL", 5 },
	{ CSBombMultikill, "BOMB_MULTIKILL", 5 },
	{ CSPistolRoundKnifeKill, "PISTOL_ROUND_KNIFE_KILL", 5 },
	{ CSFastRoundWin, "FAST_ROUND_WIN", 5 },
	{ CSSurviveManyAttacks, "SURVIVE_MANY_ATTACKS", 5 },
	{ CSGooseChase, "GOOSE_CHASE", 5 },
	{ CSWinBombPlantAfterRecovery, "WIN_BOMB_PLANT_AFTER_RECOVERY", 5 },
	{ CSLosslessExtermination, "LOSSLESS_EXTERMINATION", 5 },
	{ CSFlawlessVictory, "FLAWLESS_VICTORY", 5 },
	{ CSWinDualDuel, "WIN_DUAL_DUEL", 5 },
	{ CSFastHostageRescue, "FAST_HOSTAGE_RESCUE", 5 },
	{ CSBreakWindows, "BREAK_WINDOWS", 5 },
//	{ CSBreakProps, "BREAK_PROPS", 5 },
	{ CSUnstoppableForce, "UNSTOPPABLE_FORCE", 5 },
	{ CSImmovableObject, "IMMOVABLE_OBJECT", 5 },
	{ CSHeadshotsInRound, "HEADSHOTS_IN_ROUND", 5 },
	{ CSKillWhileInAir, "KILL_WHILE_IN_AIR", 5 },
	{ CSKillEnemyInAir, "KILL_ENEMY_IN_AIR", 5 },
	{ CSKillerAndEnemyInAir, "KILLER_AND_ENEMY_IN_AIR", 5 },
	{ CSSilentWin, "SILENT_WIN", 5 },
	{ CSBloodlessVictory, "BLOODLESS_VICTORY", 5 },
	{ CSWinRoundsWithoutBuying, "WIN_ROUNDS_WITHOUT_BUYING", 5 },
	{ CSDefuseDefense, "DEFUSE_DEFENSE", 5 },
	{ CSKillBombPickup, "KILL_BOMB_PICKUP", 5 },
#if(ALL_WEARING_SAME_UNIFORM_ACHIEVEMENT)
	{ CSSameUniform, "SAME_UNIFORM", 5 },
#endif
	{ CSConcurrentDominations, "CONCURRENT_DOMINATIONS", 5 },
	{ CSDominationOverkillsMatch, "DOMINATION_OVERKILLS_MATCH", 5 },
	{ CSExtendedDomination, "EXTENDED_DOMINATION", 5 },
	{ CSCauseFriendlyFireWithFlashbang, "CAUSE_FRIENDLY_FIRE_WITH_FLASHBANG", 5 },

	{ CSGunGameKillKnifer, "GUN_GAME_KILL_KNIFER", 5 },
//	{ CSGunGameKnifeSuicide, "GUN_GAME_SELECT_SUICIDE_WITH_KNIFE", 5 },
	{ CSGunGameKnifeKillKnifer, "GUN_GAME_KNIFE_KILL_KNIFER", 5 },
	{ CSGunGameSMGKillKnifer, "GUN_GAME_SMG_KILL_KNIFER", 5 },
	{ CSGunGameProgressiveRampage, "GUN_GAME_RAMPAGE", 5 },
	{ CSGunGameFirstKill, "GUN_GAME_FIRST_KILL", 5 },
	{ CSKillEnemyTerrTeamBeforeBombPlant, "GUN_GAME_FIRST_THING_FIRST", 5 },
	{ CSKillEnemyCTTeamBeforeBombPlant, "GUN_GAME_TARGET_SECURED", 5 },
	{ CSFirstBulletKills, "ONE_SHOT_ONE_KILL", 5 },
	{ CSGunGameConservationist, "GUN_GAME_CONSERVATIONIST", 5 },
	{ CSSpawnCamper, "BASE_SCAMPER", 5 },
	{ CSBornReady, "BORN_READY", 5 },
	{ CSStillAlive, "STILL_ALIVE", 5 },
};
static auto g_ServerAwardedHelpers = RegisterAchievements< kServerAwarded, CreateServerAwarded >();

//-----------------------------------------------------------------------------
// Meta Achievements
//-----------------------------------------------------------------------------

//-----------------------------------------------------------------------------
// Purpose: Get all the pistol achievements
//-----------------------------------------------------------------------------
class CAchievementCS_PistolMaster : public CAchievement_Meta
{
	DECLARE_CLASS( CAchievementCS_PistolMaster, CAchievement_Meta );
public:
	void Init_Impl() 
	{
		BaseClass::Init_Impl();
		AddRequirement(CSEnemyKillsDeagle);
		AddRequirement(CSEnemyKillsGlock);
		AddRequirement(CSEnemyKillsElite);
		AddRequirement(CSEnemyKillsFiveSeven);
		AddRequirement(CSEnemyKillsTec9);
		AddRequirement(CSEnemyKillsHKP2000);
		AddRequirement(CSEnemyKillsP250);
	}
private:
};
static CBaseAchievementHelper g_CAchievementCS_PistolMaster_Helper( []() -> CBaseAchievement * { return NewAchievement< CAchievementCS_PistolMaster >( CSMetaPistol, "META_PISTOL", 10 ); } );

//-----------------------------------------------------------------------------
// Purpose: Get all the rifle achievements
//-----------------------------------------------------------------------------
class CAchievementCS_RifleMaster : public CAchievement_Meta
{
	DECLARE_CLASS( CAchievementCS_RifleMaster, CAchievement_Meta );
public:
	void Init_Impl() 
	{
		BaseClass::Init_Impl();
		AddRequirement(CSEnemyKillsAWP);
		AddRequirement(CSEnemyKillsAK47);
		AddRequirement(CSEnemyKillsM4A1);
		AddRequirement(CSEnemyKillsAUG);
		AddRequirement(CSEnemyKillsGALILAR);
		AddRequirement(CSEnemyKillsFAMAS);
		AddRequirement(CSEnemyKillsG3SG1);
		AddRequirement(CSEnemyKillsSCAR20);
		AddRequirement(CSEnemyKillsSG556);
		AddRequirement(CSEnemyKillsSSG08);
	}
private:
};
static CBaseAchievementHelper g_CAchievementCS_RifleMaster_Helper( []() -> CBaseAchievement * { return NewAchievement< CAchievementCS_RifleMaster >( CSMetaRifle, "META_RIFLE", 10 ); } );

//-----------------------------------------------------------------------------
// Purpose: Get all the SMG achievements
//-----------------------------------------------------------------------------
class CAchievementCS_SubMachineGunMaster : public CAchievement_Meta
{
	DECLARE_CLASS( CAchievementCS_SubMachineGunMaster, CAchievement_Meta );
public:
	void Init_Impl() 
	{
		BaseClass::Init_Impl();
		AddRequirement(CSEnemyKillsP90); 
		AddRequirement(CSEnemyKillsMAC10); 
		AddRequirement(CSEnemyKillsUMP45); 
		AddRequirement(CSEnemyKillsMP7); 
		AddRequirement(CSEnemyKillsMP9); 
		AddRequirement(CSEnemyKillsBizon);
	}
private:
};
static CBaseAchievementHelper g_CAchievementCS_SubMachineGunMaster_Helper( []() -> CBaseAchievement * { return NewAchievement< CAchievementCS_SubMachineGunMaster >( CSMetaSMG, "META_SMG", 10 ); } );

//-----------------------------------------------------------------------------
// Purpose: Get all the Shotgun achievements
//-----------------------------------------------------------------------------
class CAchievementCS_ShotgunMaster : public CAchievement_Meta
{
	DECLARE_CLASS( CAchievementCS_ShotgunMaster, CAchievement_Meta );
public:
	void Init_Impl() 
	{
		BaseClass::Init_Impl();
		AddRequirement(CSEnemyKillsXM1014);
		AddRequirement(CSEnemyKillsMag7);
		AddRequirement(CSEnemyKillsSawedoff); 
		AddRequirement(CSEnemyKillsNova);
	}
private:
};
static CBaseAchievementHelper g_CAchievementCS_ShotgunMaster_Helper( []() -> CBaseAchievement * { return NewAchievement< CAchievementCS_ShotgunMaster >( CSMetaShotgun, "META_SHOTGUN", 10 ); } );

//-----------------------------------------------------------------------------
// Purpose: Get every weapon achievement
//-----------------------------------------------------------------------------
class CAchievementCS_WeaponMaster : public CAchievement_Meta
{
	DECLARE_CLASS( CAchievementCS_WeaponMaster, CAchievement_Meta );
public:
	void Init_Impl() 
	{
		BaseClass::Init_Impl();
		AddRequirement(CSMetaPistol);	
		AddRequirement(CSMetaRifle);
		AddRequirement(CSMetaSMG);
		AddRequirement(CSMetaShotgun);
		AddRequirement(CSEnemyKillsM249);
		AddRequirement(CSEnemyKillsNegev);
		AddRequirement(CSEnemyKillsKnife);
		AddRequirement(CSEnemyKillsHEGrenade);
		AddRequirement(CSEnemyKillsMolotov);
		AddRequirement(CSEnemyKillsTaser);
	}
private:
};
static CBaseAchievementHelper g_CAchievementCS_WeaponMaster_Helper( []() -> CBaseAchievement * { return NewAchievement< CAchievementCS_WeaponMaster >( CSMetaWeaponMaster, "META_WEAPONMASTER", 50 ); } );

class CAchievementCS_KillWithAllWeapons : public CCSBaseAchievement
{
public:
	void Init_Impl() 
	{
		SetFlags( ACH_SAVE_GLOBAL );
		SetGoal( 1 );
	}
private:

public:
	void OnPlayerStatsUpdate_Impl( int nUserSlot )
	{
		const StatsCollection_t& stats = g_CSClientGameStats.GetLifetimeStats( nUserSlot );

		static CSStatType_t weaponKillStats[] = {
			CSSTAT_KILLS_DEAGLE,	
			//CSSTAT_KILLS_USP,					
			CSSTAT_KILLS_GLOCK,					
			//CSSTAT_KILLS_P228,		
			CSSTAT_KILLS_ELITE,		
			CSSTAT_KILLS_FIVESEVEN, 
			CSSTAT_KILLS_AWP,		
			CSSTAT_KILLS_AK47,		
			CSSTAT_KILLS_M4A1,		
			CSSTAT_KILLS_AUG,		
			//CSSTAT_KILLS_SG552,		
			//CSSTAT_KILLS_SG550,		
			CSSTAT_KILLS_GALILAR,	
			CSSTAT_KILLS_FAMAS,		
			//CSSTAT_KILLS_SCOUT,		
			CSSTAT_KILLS_G3SG1,		
			CSSTAT_KILLS_P90,		
			//CSSTAT_KILLS_MP5NAVY,	
			//CSSTAT_KILLS_TMP,					
			CSSTAT_KILLS_MAC10,		
			CSSTAT_KILLS_UMP45,		
			//CSSTAT_KILLS_M3,		
			CSSTAT_KILLS_XM1014,	
			CSSTAT_KILLS_M249,		
			//CSSTAT_KILLS_KNIFE,		
			//CSSTAT_KILLS_HEGRENADE, 
			//CSSTAT_KILLS_MOLOTOV,	
			//CSSTAT_KILLS_DECOY,		
			CSSTAT_KILLS_BIZON,		
			CSSTAT_KILLS_MAG7,		
			CSSTAT_KILLS_NEGEV,		
			CSSTAT_KILLS_SAWEDOFF,	
			CSSTAT_KILLS_TEC9,		
			CSSTAT_KILLS_TASER,		
			CSSTAT_KILLS_HKP2000,	
			CSSTAT_KILLS_MP7,		
			CSSTAT_KILLS_MP9,		
			CSSTAT_KILLS_NOVA,		
			CSSTAT_KILLS_P250,		
			//CSSTAT_KILLS_SCAR17,	
			CSSTAT_KILLS_SCAR20,	
			CSSTAT_KILLS_SG556,		
			CSSTAT_KILLS_SSG08,		
		};
		const int numKillStats = std::size( weaponKillStats );

		//Loop through all weapons we care about and make sure we got a kill with each.
		for (int i = 0; i < numKillStats; ++i)
		{

			CSStatType_t statId = weaponKillStats[i];

			if ( stats[statId] == 0)
			{
				return;
			}
		}

		//If we haven't bailed yet, award the achievement.		
		IncrementCount();
	}
private:
};
static CBaseAchievementHelper g_CAchievementCS_KillWithAllWeapons_Helper( []() -> CBaseAchievement * { return NewAchievement< CAchievementCS_KillWithAllWeapons >( CSKillWithEveryWeapon, "KILL_WITH_EVERY_WEAPON", 5 ); } );

class CAchievementCS_WinEveryGGMap : public CCSBaseAchievement
{
public:
	void Init_Impl() 
	{
		SetFlags( ACH_SAVE_GLOBAL );
		SetGoal( 1 );
	}
private:

public:
	void OnPlayerStatsUpdate_Impl( int nUserSlot )
	{
		CSStatType_t mapStatsID[] = {
									 CSSTAT_MAP_MATCHES_WON_BAGGAGE,
									 CSSTAT_MAP_MATCHES_WON_LAKE,
									 CSSTAT_MAP_MATCHES_WON_BANK,
									 CSSTAT_MAP_MATCHES_WON_SAFEHOUSE,
									 CSSTAT_MAP_MATCHES_WON_SUGARCANE,
									 CSSTAT_MAP_MATCHES_WON_STMARC,
									 CSSTAT_MAP_MATCHES_WON_SHOOTS,
									 CSSTAT_MAP_MATCHES_WON_SHORTTRAIN,
// DLC									 
//									 CSSTAT_MAP_MATCHES_WON_EMBASSY,
//									 CSSTAT_MAP_MATCHES_WON_DEPOT,
//									 CSSTAT_MAP_MATCHES_WON_MONASTERY,
//									 CSSTAT_MAP_MATCHES_WON_VERTIGO,
//									 CSSTAT_MAP_MATCHES_WON_BALKAN,

									 CSSTAT_MAX}; // just a stat type to indicate our end of list

		const StatsCollection_t& stats = g_CSClientGameStats.GetLifetimeStats( nUserSlot );

		//Loop through all maps we care about and make sure we got a round win
		for (int ii = 0; mapStatsID[ii] != CSSTAT_MAX; ++ii)
		{
			CSStatType_t statId = mapStatsID[ii];

			if ( stats[statId] == 0)
			{
				return;
			}
		}

		//If we haven't bailed yet, award the achievement.  We've won a round in all these levels!
		IncrementCount();
	}
private:
};
static CBaseAchievementHelper g_CAchievementCS_WinEveryGGMap_Helper( []() -> CBaseAchievement * { return NewAchievement< CAchievementCS_WinEveryGGMap >( CSWinEveryGGMap, "WIN_EVERY_GUNGAME_MAP", 5 ); } );

class CAchievementCS_PlayEveryGGMap : public CCSBaseAchievement
{
public:
	void Init_Impl() 
	{
		SetFlags( ACH_SAVE_GLOBAL );
		SetGoal( 1 );
	}
private:

public:
	void OnPlayerStatsUpdate_Impl( int nUserSlot )
	{
		CSStatType_t mapStatsID[] = {CSSTAT_MAP_ROUNDS_AR_BAGGAGE,
			CSSTAT_MAP_ROUNDS_DE_LAKE,
			CSSTAT_MAP_ROUNDS_DE_BANK,
			CSSTAT_MAP_ROUNDS_AR_SHOOTS,
			CSSTAT_MAP_ROUNDS_DE_SAFEHOUSE,
			CSSTAT_MAP_ROUNDS_DE_SHORTTRAIN, 
			CSSTAT_MAP_ROUNDS_DE_SUGARCANE,
			CSSTAT_MAP_ROUNDS_DE_STMARC,
//			CSSTAT_MAP_ROUNDS_DE_DEPOT,
//			CSSTAT_MAP_ROUNDS_DE_EMBASSY,
//			CSSTAT_MAP_ROUNDS_DE_MONASTERY,
			CSSTAT_MAX}; // just a stat type to indicate our end of list

		const StatsCollection_t& stats = g_CSClientGameStats.GetLifetimeStats( nUserSlot );

		//Loop through all maps we care about and make sure we got a round win
		for (int ii = 0; mapStatsID[ii] != CSSTAT_MAX; ++ii)
		{
			CSStatType_t statId = mapStatsID[ii];

			if ( stats[statId] == 0)
			{
				return;
			}
		}

		//If we haven't bailed yet, award the achievement.  We've won a round in all these levels!
		IncrementCount();
	}
private:
};

static CBaseAchievementHelper g_CAchievementCS_PlayEveryGGMap_Helper( []() -> CBaseAchievement * { return NewAchievement< CAchievementCS_PlayEveryGGMap >( CSPlayEveryGGMap, "PLAY_EVERY_GUNGAME_MAP", 5 ); } );

#if(ALL_WEARING_SAME_UNIFORM_ACHIEVEMENT)
class CAchievementCS_FriendsSameUniform : public CCSBaseAchievement
{
public:
	void Init_Impl()
	{
		SetFlags(ACH_SAVE_GLOBAL);
		SetGoal(1);
	}
private:

public:
	void ListenForEvents_Impl()
	{
		ListenForGameEvent( "round_start" );
	}
private:

public:
	void FireGameEvent_Internal_Impl( IGameEvent *event )
	{
		if ( V_strcmp( event->GetName(), "round_start" ) == 0 )
		{
			int localPlayerIndex = GetLocalPlayerIndex();
			CCSPlayer* pLocalPlayer = ToCSPlayer(UTIL_PlayerByIndex(localPlayerIndex));

			// Initialize all to 1, since the local player doesn't get counted as we loop.
			int numPlayersOnTeam = 1;
			int numFriendsOnTeam = 1;
			int numMatchingFriendsOnTeam = 1;

			if (pLocalPlayer)
			{    
				int localPlayerClass = pLocalPlayer->PlayerClass();
				int localPlayerTeam = pLocalPlayer->GetTeamNumber();
				for ( int i = 1; i <= gpGlobals->maxClients; i++ )
				{
					if ( i != localPlayerIndex)
					{
						CCSPlayer *pPlayer = (CCSPlayer*) UTIL_PlayerByIndex( i );

						if (pPlayer)
						{
							if (pPlayer->GetTeamNumber() == localPlayerTeam)
							{
								++numPlayersOnTeam;
								if ( pLocalPlayer->HasPlayerAsFriend( pPlayer ) )
								{
									++numFriendsOnTeam;
									if ( pPlayer->PlayerClass() == localPlayerClass )
										++numMatchingFriendsOnTeam;
								}
							}
						}
					}
				}

				if (numMatchingFriendsOnTeam >= AchievementConsts::FriendsSameUniform_MinPlayers )
				{
					AwardAchievement();
				}
			}
		}
	}
private:
};
static CBaseAchievementHelper g_CAchievementCS_FriendsSameUniform_Helper( []() -> CBaseAchievement * { return NewAchievement< CAchievementCS_FriendsSameUniform >( CSFriendsSameUniform, "FRIENDS_SAME_UNIFORM", 5 ); } );
#endif // #if(ALL_WEARING_SAME_UNIFORM_ACHIEVEMENT)

class CAchievementCS_AvengeFriend : public CCSBaseAchievement
{
public:
	void Init_Impl()
	{
		SetFlags(ACH_SAVE_GLOBAL);
		SetGoal(1);
	}
private:

public:
	void ListenForEvents_Impl()
	{
		ListenForGameEvent( "player_avenged_teammate" );
	}
private:

public:
	void FireGameEvent_Internal_Impl( IGameEvent *event )
	{
		if ( V_strcmp( event->GetName(), "player_avenged_teammate" ) == 0 )
		{
			int localPlayerIndex = GetLocalPlayerIndex();
			CCSPlayer* pLocalPlayer = ToCSPlayer(UTIL_PlayerByIndex(localPlayerIndex));

			//for debugging
			//int eventId = event->GetInt( "avenger_id" );
			//int localUserId = pLocalPlayer->GetUserID();

			if (pLocalPlayer && pLocalPlayer->GetUserID() == event->GetInt( "avenger_id" ))
			{
				int avengedPlayerIndex = engine->GetPlayerForUserID( event->GetInt( "avenged_player_id" ) );

				if ( avengedPlayerIndex > 0 )
				{
					CCSPlayer* pAvengedPlayer = ToCSPlayer( UTIL_PlayerByIndex( avengedPlayerIndex ) );
					CCS_PlayerResource *cs_PR = entity_cast<CCS_PlayerResource>( g_PR );
					if ( cs_PR && pAvengedPlayer )
					{
						XUID nOtherXUID = cs_PR->GetXuid( pAvengedPlayer->entindex() );
						if ( g_pMatchFramework->GetMatchSystem()->GetPlayerManager()->GetFriendByXUID( nOtherXUID ) )
						{
							AwardAchievement();
						}
					}
				}             
			}
		}
	}
private:
};
static CBaseAchievementHelper g_CAchievementCS_AvengeFriend_Helper( []() -> CBaseAchievement * { return NewAchievement< CAchievementCS_AvengeFriend >( CSAvengeFriend, "AVENGE_FRIEND", 5 ); } );

class CAchievementCS_Medalist : public CCSBaseAchievement
{
public:
	void Init_Impl()
	{
		SetFlags(ACH_SAVE_GLOBAL);
		SetGoal(1);
	}
private:

public:
	void ListenForEvents_Impl()
	{
		ListenForGameEvent( "achievement_earned_local" );
	}
private:

public:
	void FireGameEvent_Internal_Impl( IGameEvent *event )
	{
		if ( V_strcmp( event->GetName(), "achievement_earned_local" ) == 0 )
		{
			int splitScreenPlayer = event->GetInt( "splitscreenplayer" );

			int totalEarnedAchievements = 0;
			for ( const auto &[nID, pEntry] : g_AchievementMgrCS.GetAchievements( splitScreenPlayer ) )
			{
				CBaseAchievement *pAchievement = pEntry.get();
				if ( pAchievement && pAchievement->IsAchieved() )
					totalEarnedAchievements++;
			}

			if ( totalEarnedAchievements >= AchievementConsts::Num_Medalist_Required_Medals)
			{
				AwardAchievement();
			}

		}
	}
private:
};
static CBaseAchievementHelper g_CAchievementCS_Medalist_Helper( []() -> CBaseAchievement * { return NewAchievement< CAchievementCS_Medalist >( CSMedalist, "MEDALIST", 5 ); } );

// The closed set of achievement classes: the classes the create functions above make. CBaseAchievement's
// hooks dispatch over it.
static constexpr std::meta::info kAchievements[] = {
	^^CAchievement_StatGoal,
	^^CAchievementCS_ServerAwarded,
	^^CAchievementCS_PistolMaster,
	^^CAchievementCS_RifleMaster,
	^^CAchievementCS_SubMachineGunMaster,
	^^CAchievementCS_ShotgunMaster,
	^^CAchievementCS_WeaponMaster,
	^^CAchievementCS_KillWithAllWeapons,
	^^CAchievementCS_WinEveryGGMap,
	^^CAchievementCS_PlayEveryGGMap,
	^^CAchievementCS_AvengeFriend,
	^^CAchievementCS_Medalist,
};
using AchievementKinds = ks::closed_set< ^^CBaseAchievement, kAchievements >;

template < class T >
std::uint16_t AchievementKind()
{
	return AchievementKinds::kind_of< T >;
}

void CBaseAchievement::Init()
{
	AchievementKinds::dispatch< ^^CBaseAchievement::Init_Impl >( this, m_achievementKind );
}

void CBaseAchievement::ListenForEvents()
{
	AchievementKinds::dispatch< ^^CBaseAchievement::ListenForEvents_Impl >( this, m_achievementKind );
}

void CBaseAchievement::OnPlayerStatsUpdate( int nUserSlot )
{
	AchievementKinds::dispatch< ^^CBaseAchievement::OnPlayerStatsUpdate_Impl >( this, m_achievementKind, nUserSlot );
}

void CBaseAchievement::OnAchieved()
{
	AchievementKinds::dispatch< ^^CBaseAchievement::OnAchieved_Impl >( this, m_achievementKind );
}

void CBaseAchievement::OnAchievementAwarded()
{
	AchievementKinds::dispatch< ^^CBaseAchievement::OnAchievementAwarded_Impl >( this, m_achievementKind );
}

void CBaseAchievement::FireGameEvent_Internal( IGameEvent *event )
{
	AchievementKinds::dispatch< ^^CBaseAchievement::FireGameEvent_Internal_Impl >( this, m_achievementKind, event );
}

void CBaseAchievement::Delete::operator()( CBaseAchievement *p ) const
{
	AchievementKinds::visit( p->m_achievementKind, [p]< class T >()
	{
		if constexpr ( std::is_same_v< T, CBaseAchievement > )
			std::unreachable();
		else
			delete static_cast< T * >( p );
	} );
}

class CBasePlayer;
class CCSPlayer;

using namespace ::ks::reflect;

extern ConVar sv_gravity;

	extern ConVar spec_show_xray;
	extern ConVar sv_grenade_trajectory;
	extern ConVar sv_grenade_trajectory_time_spectator;
	extern ConVar sv_grenade_trajectory_thickness;
	extern ConVar sv_grenade_trajectory_dash;

IMPLEMENT_NETWORKCLASS_ALIASED( BaseCSGrenadeProjectile, DT_BaseCSGrenadeProjectile )

IMPLEMENT_REFLECT_TABLE( CBaseCSGrenadeProjectile, DT_BaseCSGrenadeProjectile );

	//-----------------------------------------------------------------------------
	// Purpose: 
	//-----------------------------------------------------------------------------
	CBaseCSGrenadeProjectile::~CBaseCSGrenadeProjectile()
	{
		flNextTrailLineTime = gpGlobals->curtime;
		CreateGrenadeTrail();
	}

	void CBaseCSGrenadeProjectile::PostDataUpdate_Impl( DataUpdateType_t type )
	{
		BaseClass::PostDataUpdate_Impl( type );

		//CCSPlayer *pLocalPlayer = CCSPlayer::GetLocalCSPlayer();
		if ( type == DATA_UPDATE_CREATED )
		{
			SetNextClientThink( gpGlobals->curtime );

			vecLastTrailLinePos = GetLocalOrigin();
			flNextTrailLineTime = gpGlobals->curtime + 0.1;

			// Now stick our initial velocity into the interpolation history 
			CInterpolatedVar< Vector > &interpolator = GetOriginInterpolator();
			
			interpolator.ClearHistory();
			float changeTime = GetLastChangeTime( LATCH_SIMULATION_VAR );

			// Add a sample 1 second back.
			Vector vCurOrigin = GetLocalOrigin() - m_vInitialVelocity;
			interpolator.AddToHead( changeTime - 1.0, &vCurOrigin, false );

			// Add the current sample.
			vCurOrigin = GetLocalOrigin();
			interpolator.AddToHead( changeTime, &vCurOrigin, false );

// 			IGameEvent * event = gameeventmanager->CreateEvent( "grenade_projectile_created" );
// 			CCSPlayer *pPlayer = entity_cast<CCSPlayer>( GetThrower() );
// 			if( event && pPlayer )
// 			{
// 				event->SetInt( "owneruserid", pPlayer ? pPlayer->GetUserID() : 0 );
// 				event->SetInt( "grenade", GetGrenadeType() );
// 				gameeventmanager->FireEvent( event );
// 			}

			//if ( pLocalPlayer )
			//	pLocalPlayer->NotifyPlayerOfThrownGrenade( this, GetThrower(), GetGrenadeType() );		
		}
		else
		{

		}		
	}

	void CBaseCSGrenadeProjectile::ClientThink_Impl( void )
	{
		BaseClass::ClientThink_Impl();

		SetNextClientThink( gpGlobals->curtime );

		if ( flNextTrailLineTime <= gpGlobals->curtime )
		{
			CreateGrenadeTrail();
		}
	}

	void CBaseCSGrenadeProjectile::CreateGrenadeTrail( void )
	{
		CCSPlayer *pLocalPlayer = CCSPlayer::GetLocalCSPlayer();
		if ( !pLocalPlayer )
			return;

		if ( flNextTrailLineTime <= gpGlobals->curtime )
		{
			bool bRenderForSpectator = CanSeeSpectatorOnlyTools() && spec_show_xray.GetInt();
			if ( sv_grenade_trajectory_time_spectator.GetFloat() > 0.0f && sv_grenade_trajectory.GetInt() == 0 && pLocalPlayer && ( bRenderForSpectator || ( !pLocalPlayer->IsAlive() && ( pLocalPlayer->GetObserverMode() > OBS_MODE_FREEZECAM ) ) ) )
			{
				bool bRender = false;

				if ( ( GetTeamNumber() == TEAM_CT ) && ( bRenderForSpectator || ( pLocalPlayer->GetTeamNumber() == TEAM_CT ) ) )
					bRender = true;
				else if ( ( GetTeamNumber() == TEAM_TERRORIST ) && ( bRenderForSpectator || ( pLocalPlayer->GetTeamNumber() == TEAM_TERRORIST ) ) )
					bRender = true;

				if ( bRender )
				{
					// Grenade trails for spectators
					//CInterpolatedVar< Vector > &interpolator = GetOriginInterpolator();

					QAngle angGrTrajAngles;
					Vector vec3tempOrientation = ( vecLastTrailLinePos - GetLocalOrigin() );
					VectorAngles( vec3tempOrientation, angGrTrajAngles );

					float flGrTraThickness = sv_grenade_trajectory_thickness.GetFloat();
					Vector vec3_GrTrajMin = Vector( 0, -flGrTraThickness, -flGrTraThickness );
					Vector vec3_GrTrajMax = Vector( vec3tempOrientation.Length(), flGrTraThickness, flGrTraThickness );
					bool bDotted = ( sv_grenade_trajectory_dash.GetInt() && ( std::fmod( gpGlobals->curtime, 0.1f ) < 0.05f ) );

					Color traceColor;
					if ( GetTeamNumber() == TEAM_CT )
					{
						traceColor[0] = 114;
						traceColor[1] = 155;
						traceColor[2] = 221;
					}
					else
					{
						traceColor[0] = 224;
						traceColor[1] = 175;
						traceColor[2] = 86;
					}

					if ( bDotted )
					{
						traceColor[0] /= 10;
						traceColor[1] /= 10;
						traceColor[2] /= 10;
					}

					//Add extruded box shapes to glow pass to build the arc
					GlowObjectManager().AddGlowBox( GetLocalOrigin(), angGrTrajAngles, vec3_GrTrajMin, vec3_GrTrajMax, traceColor, sv_grenade_trajectory_time_spectator.GetFloat() );

					//Make the grenade projectile itself glow
					if ( !m_GlowObject.IsRendering() )
					{
						m_GlowObject.SetColor( Vector( traceColor[0] / 255.0f, traceColor[1] / 255.0f, traceColor[2] / 255.0f ) );
						m_GlowObject.SetAlpha( 0.3f );
						m_GlowObject.SetGlowAlphaCappedByRenderAlpha( true );
						m_GlowObject.SetGlowAlphaFunctionOfMaxVelocity( 50.0f );
						m_GlowObject.SetGlowAlphaMax( 0.3f );
						m_GlowObject.SetRenderFlags( true, true );
					}
				}
			}

			vecLastTrailLinePos = GetLocalOrigin();
			flNextTrailLineTime = gpGlobals->curtime + 0.05;
		}
	}

	int CBaseCSGrenadeProjectile::DrawModel_Impl( int flags, const RenderableInstance_t &instance )
	{
		// During the first half-second of our life, don't draw ourselves if he's
		// still playing his throw animation.
		// (better yet, we could draw ourselves in his hand).
		if ( GetThrower() != CBasePlayer::GetLocalPlayer() )
		{
			if ( gpGlobals->curtime - m_flSpawnTime < 0.5 )
			{
				CCSPlayer *pPlayer = entity_cast<CCSPlayer>( GetThrower() );
				if ( pPlayer && pPlayer->m_PlayerAnimState->IsThrowingGrenade() )
				{
					return 0;
				}
			}
		}

		return BaseClass::DrawModel_Impl( flags, instance );
	}

	void CBaseCSGrenadeProjectile::Spawn_Impl()
	{
		m_flSpawnTime = gpGlobals->curtime;
		BaseClass::Spawn_Impl();
	}
