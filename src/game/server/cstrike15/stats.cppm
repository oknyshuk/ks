// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2011 Valve Corporation
// Copyright (c) Valve Corporation

module;
#include "eiface.h"
#include "networkvar.h"
#include "reflect_annotations.h"
#include "server_class.h"
#include "../predictable_entity.h"
#include "bspfile.h"
#include "const.h"
#include "edict.h"
#include "engine/IEngineTrace.h"
#include "igameevents.h"
#include "usermessages_schema.h"
#include "cs_gamerules.h"
#include "declare_class.h"
#include "reflect.h"
#include "csgo_limits.h"
#include "responserules/response_types.h"
#include "studio.h"
#include "vphysics_interface.h"
#include "../ai_criteria.h"
#include "coordsize.h"
#include "string_t.h"
#include "datamap.h"
#include "csgo_playeranimstate.h"
// headers the original (pre-split) context of these declarations included
#include <stddef.h>
#include "animation.h"
#include "bone_setup.h"
#include "vscript/ivscript.h"
#include "baseentity.h"
#include "vscript_game.h"
#include "gamestringpool.h"
#include "vphysics/constraints.h"
#include "props_shared.h"
#include "bone_accessor.h"
#include "vcollide_parse.h"
#include "materialsystem/imaterial.h"

module ks.server:cstrike15.stats;

import ks.math.compressed_vector;
import ks.math.vector;
import ks.platform;
import ks.tier1.reflect_wirevar;
import ks.game.shareddefs;
import std;
import std.compat;
import ks.core.basetypes;
import ks.tier1.createinterface;
import ks.core.wchartypes;
import ks.core.platform;
import ks.core.types;
import ks.game.cstrike15.cstrike15_gcconstants;
import ks.tier1.convar;
import ks.tier1.keyvalues;
import ks.tier1.playerid;
import ks.tier1.strtools;
import ks.game.igamemovement;
import ks.core.threadtools;
import ks.game.cstrike15.cs_player_rank_shared;
import ks.game.iplayeranimstate;
import ks.tier1.icvar;
import ks.tier1.map_ops;
import ks.game.ai_activity;
import :core_types;
import :cstrike15.player;
import :cstrike15.weapons;
import :entity_core;
import :game_system;
import :gamerules;
import :shared_defs;
import :weapon_info;

using namespace ::ks::reflect;

//=============================================================================
// Helper class for simple manipulation of bit arrays.
// Used for server->client packets containing delta stats
//=============================================================================

template <int BitLength>
class BitArray
{
	enum { ByteLength = (BitLength + 7) / 8 };
public:
	BitArray() { ClearAll(); }

	void SetBit(int n) { m_bytes[n / 8] |= 1 << (n & 7); }
	void ClearBit(int n) { m_bytes[n / 8] &= (~(1 << (n & 7))); }
	bool IsBitSet(int n) const { return (m_bytes[n / 8] & (1 << (n & 7))) != 0;}

	void ClearAll() { V_memset(m_bytes, 0, sizeof(m_bytes)); }
	int NumBits() { return BitLength; }
	int NumBytes() { return ByteLength; }

	byte* RawPointer() { return m_bytes; }

private:
	byte m_bytes[ByteLength];
};

//=============================================================================
//
// CS Game Stats Enums
//
// approprate location.

enum CSStatType_t
{
	CSSTAT_UNDEFINED = -1,
	CSSTAT_SHOTS_HIT,
	CSSTAT_SHOTS_FIRED,
	CSSTAT_KILLS,
	CSSTAT_DEATHS,
	CSSTAT_DAMAGE,
	CSSTAT_NUM_BOMBS_PLANTED,
	CSSTAT_NUM_BOMBS_DEFUSED,
	CSSTAT_TR_NUM_BOMBS_PLANTED,
	CSSTAT_TR_NUM_BOMBS_DEFUSED,
	CSSTAT_PLAYTIME,
	CSSTAT_ROUNDS_WON,
	CSSTAT_T_ROUNDS_WON,
	CSSTAT_CT_ROUNDS_WON,
	CSSTAT_ROUNDS_PLAYED,
	CSSTAT_PISTOLROUNDS_WON,
	CSTAT_GUNGAME_ROUNDS_WON,
	CSTAT_GUNGAME_ROUNDS_PLAYED,
	CSSTAT_MONEY_EARNED,
	CSSTAT_OBJECTIVES_COMPLETED,
	CSSTAT_BOMBS_DEFUSED_WITHKIT,

	CSSTAT_KILLS_DEAGLE,
	CSSTAT_KILLS_USP,
	CSSTAT_KILLS_GLOCK,
	CSSTAT_KILLS_P228,
	CSSTAT_KILLS_ELITE,
	CSSTAT_KILLS_FIVESEVEN,
	CSSTAT_KILLS_AWP,
	CSSTAT_KILLS_AK47,
	CSSTAT_KILLS_M4A1,
	CSSTAT_KILLS_AUG,
	CSSTAT_KILLS_SG552,
	CSSTAT_KILLS_SG550,
	CSSTAT_KILLS_GALIL,
	CSSTAT_KILLS_GALILAR,
	CSSTAT_KILLS_FAMAS,
	CSSTAT_KILLS_SCOUT,
	CSSTAT_KILLS_G3SG1,
	CSSTAT_KILLS_P90,
	CSSTAT_KILLS_MP5NAVY,
	CSSTAT_KILLS_TMP,
	CSSTAT_KILLS_MAC10,
	CSSTAT_KILLS_UMP45,
	CSSTAT_KILLS_M3,
	CSSTAT_KILLS_XM1014,
	CSSTAT_KILLS_M249,
	CSSTAT_KILLS_KNIFE,
	CSSTAT_KILLS_HEGRENADE,
	CSSTAT_KILLS_MOLOTOV,
	CSSTAT_KILLS_DECOY,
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
	CSSTAT_KILLS_SCAR17,
	CSSTAT_KILLS_SCAR20,
	CSSTAT_KILLS_SG556,
	CSSTAT_KILLS_SSG08,

	CSSTAT_SHOTS_DEAGLE,
	CSSTAT_SHOTS_USP,
	CSSTAT_SHOTS_GLOCK,
	CSSTAT_SHOTS_P228,
	CSSTAT_SHOTS_ELITE,
	CSSTAT_SHOTS_FIVESEVEN,
	CSSTAT_SHOTS_AWP,
	CSSTAT_SHOTS_AK47,
	CSSTAT_SHOTS_M4A1,
	CSSTAT_SHOTS_AUG,
	CSSTAT_SHOTS_SG552,
	CSSTAT_SHOTS_SG550,
	CSSTAT_SHOTS_GALIL,
	CSSTAT_SHOTS_GALILAR,
	CSSTAT_SHOTS_FAMAS,
	CSSTAT_SHOTS_SCOUT,
	CSSTAT_SHOTS_G3SG1,
	CSSTAT_SHOTS_P90,
	CSSTAT_SHOTS_MP5NAVY,
	CSSTAT_SHOTS_TMP,
	CSSTAT_SHOTS_MAC10,
	CSSTAT_SHOTS_UMP45,
	CSSTAT_SHOTS_M3,
	CSSTAT_SHOTS_XM1014,
	CSSTAT_SHOTS_M249,
	CSSTAT_SHOTS_BIZON,
	CSSTAT_SHOTS_MAG7,
	CSSTAT_SHOTS_NEGEV,
	CSSTAT_SHOTS_SAWEDOFF,
	CSSTAT_SHOTS_TEC9,
	CSSTAT_SHOTS_TASER,
	CSSTAT_SHOTS_HKP2000,
	CSSTAT_SHOTS_MP7,
	CSSTAT_SHOTS_MP9,
	CSSTAT_SHOTS_NOVA,
	CSSTAT_SHOTS_P250,
	CSSTAT_SHOTS_SCAR17,
	CSSTAT_SHOTS_SCAR20,
	CSSTAT_SHOTS_SG556,
	CSSTAT_SHOTS_SSG08,

	CSSTAT_HITS_DEAGLE,
	CSSTAT_HITS_USP,
	CSSTAT_HITS_GLOCK,
	CSSTAT_HITS_P228,
	CSSTAT_HITS_ELITE,
	CSSTAT_HITS_FIVESEVEN,
	CSSTAT_HITS_AWP,
	CSSTAT_HITS_AK47,
	CSSTAT_HITS_M4A1,
	CSSTAT_HITS_AUG,
	CSSTAT_HITS_SG552,
	CSSTAT_HITS_SG550,
	CSSTAT_HITS_GALIL,
	CSSTAT_HITS_GALILAR,
	CSSTAT_HITS_FAMAS,
	CSSTAT_HITS_SCOUT,
	CSSTAT_HITS_G3SG1,
	CSSTAT_HITS_P90,
	CSSTAT_HITS_MP5NAVY,
	CSSTAT_HITS_TMP,
	CSSTAT_HITS_MAC10,
	CSSTAT_HITS_UMP45,
	CSSTAT_HITS_M3,
	CSSTAT_HITS_XM1014,
	CSSTAT_HITS_M249,
	CSSTAT_HITS_BIZON,
	CSSTAT_HITS_MAG7,
	CSSTAT_HITS_NEGEV,
	CSSTAT_HITS_SAWEDOFF,
	CSSTAT_HITS_TEC9,
	CSSTAT_HITS_TASER,
	CSSTAT_HITS_HKP2000,
	CSSTAT_HITS_MP7,
	CSSTAT_HITS_MP9,
	CSSTAT_HITS_NOVA,
	CSSTAT_HITS_P250,
	CSSTAT_HITS_SCAR17,
	CSSTAT_HITS_SCAR20,
	CSSTAT_HITS_SG556,
	CSSTAT_HITS_SSG08,

	CSSTAT_DAMAGE_DEAGLE,
	CSSTAT_DAMAGE_USP,
	CSSTAT_DAMAGE_GLOCK,
	CSSTAT_DAMAGE_P228,
	CSSTAT_DAMAGE_ELITE,
	CSSTAT_DAMAGE_FIVESEVEN,
	CSSTAT_DAMAGE_AWP,
	CSSTAT_DAMAGE_AK47,
	CSSTAT_DAMAGE_M4A1,
	CSSTAT_DAMAGE_AUG,
	CSSTAT_DAMAGE_SG552,
	CSSTAT_DAMAGE_SG550,
	CSSTAT_DAMAGE_GALIL,
	CSSTAT_DAMAGE_GALILAR,
	CSSTAT_DAMAGE_FAMAS,
	CSSTAT_DAMAGE_SCOUT,
	CSSTAT_DAMAGE_G3SG1,
	CSSTAT_DAMAGE_P90,
	CSSTAT_DAMAGE_MP5NAVY,
	CSSTAT_DAMAGE_TMP,
	CSSTAT_DAMAGE_MAC10,
	CSSTAT_DAMAGE_UMP45,
	CSSTAT_DAMAGE_M3,
	CSSTAT_DAMAGE_XM1014,
	CSSTAT_DAMAGE_M249,
	CSSTAT_DAMAGE_BIZON,
	CSSTAT_DAMAGE_MAG7,
	CSSTAT_DAMAGE_NEGEV,
	CSSTAT_DAMAGE_SAWEDOFF,
	CSSTAT_DAMAGE_TEC9,
	CSSTAT_DAMAGE_TASER,
	CSSTAT_DAMAGE_HKP2000,
	CSSTAT_DAMAGE_MP7,
	CSSTAT_DAMAGE_MP9,
	CSSTAT_DAMAGE_NOVA,
	CSSTAT_DAMAGE_P250,
	CSSTAT_DAMAGE_SCAR17,
	CSSTAT_DAMAGE_SCAR20,
	CSSTAT_DAMAGE_SG556,
	CSSTAT_DAMAGE_SSG08,

	CSSTAT_KILLS_HEADSHOT,
	CSSTAT_KILLS_ENEMY_BLINDED,
	CSSTAT_KILLS_WHILE_BLINDED,
	CSSTAT_KILLS_WITH_LAST_ROUND,
	CSSTAT_KILLS_ENEMY_WEAPON,
	CSSTAT_KILLS_KNIFE_FIGHT,
	CSSTAT_KILLS_WHILE_DEFENDING_BOMB,
	CSSTAT_KILLS_WITH_STATTRAK_WEAPON,

	CSSTAT_DECAL_SPRAYS,
	CSSTAT_TOTAL_JUMPS,
	CSSTAT_KILLS_WHILE_LAST_PLAYER_ALIVE,
	CSSTAT_KILLS_ENEMY_WOUNDED,
	CSSTAT_FALL_DAMAGE,

	CSSTAT_NUM_HOSTAGES_RESCUED,

	CSSTAT_NUM_BROKEN_WINDOWS,
	CSSTAT_PROPSBROKEN_ALL,
	CSSTAT_PROPSBROKEN_MELON,
	CSSTAT_PROPSBROKEN_OFFICEELECTRONICS,
	CSSTAT_PROPSBROKEN_OFFICERADIO,
	CSSTAT_PROPSBROKEN_OFFICEJUNK,
	CSSTAT_PROPSBROKEN_ITALY_MELON,

	CSSTAT_KILLS_AGAINST_ZOOMED_SNIPER,

	CSSTAT_WEAPONS_DONATED,

	CSSTAT_ITEMS_PURCHASED,
	CSSTAT_MONEY_SPENT,

	CSSTAT_DOMINATIONS,
	CSSTAT_DOMINATION_OVERKILLS,
	CSSTAT_REVENGES,

	CSSTAT_MVPS,
	CSSTAT_CONTRIBUTION_SCORE,
	CSSTAT_GG_PROGRESSIVE_CONTRIBUTION_SCORE,

	CSSTAT_GRENADE_DAMAGE,
	CSSTAT_GRENADE_POSTHUMOUSKILLS,
	CSSTAT_GRENADES_THROWN,

	CSTAT_ITEMS_DROPPED_VALUE,

	//Map win stats
	CSSTAT_MAP_WINS_CS_MILITIA,
	CSSTAT_MAP_WINS_CS_ASSAULT,
	CSSTAT_MAP_WINS_CS_ITALY,
	CSSTAT_MAP_WINS_CS_OFFICE,
	CSSTAT_MAP_WINS_DE_AZTEC,
	CSSTAT_MAP_WINS_DE_CBBLE,  
	CSSTAT_MAP_WINS_DE_DUST2,
	CSSTAT_MAP_WINS_DE_DUST,
	CSSTAT_MAP_WINS_DE_INFERNO,
	CSSTAT_MAP_WINS_DE_NUKE,
	CSSTAT_MAP_WINS_DE_PIRANESI,  
	CSSTAT_MAP_WINS_DE_PRODIGY,  
	CSSTAT_MAP_WINS_DE_LAKE,
	CSSTAT_MAP_WINS_DE_SAFEHOUSE,
	CSSTAT_MAP_WINS_DE_SHORTTRAIN,
	CSSTAT_MAP_WINS_DE_TRAIN,
	CSSTAT_MAP_WINS_DE_SUGARCANE,
	CSSTAT_MAP_WINS_DE_STMARC,
	CSSTAT_MAP_WINS_DE_BANK,
	CSSTAT_MAP_WINS_DE_EMBASSY,
	CSSTAT_MAP_WINS_DE_DEPOT,
	CSSTAT_MAP_WINS_DE_VERTIGO,
	CSSTAT_MAP_WINS_DE_BALKAN,
	CSSTAT_MAP_WINS_AR_MONASTERY,
	CSSTAT_MAP_WINS_AR_SHOOTS,
	CSSTAT_MAP_WINS_AR_BAGGAGE,

	CSSTAT_MAP_ROUNDS_CS_MILITIA,
	CSSTAT_MAP_ROUNDS_CS_ASSAULT,
	CSSTAT_MAP_ROUNDS_CS_ITALY,
	CSSTAT_MAP_ROUNDS_CS_OFFICE,
	CSSTAT_MAP_ROUNDS_DE_AZTEC,
	CSSTAT_MAP_ROUNDS_DE_CBBLE,
	CSSTAT_MAP_ROUNDS_DE_DUST2,
	CSSTAT_MAP_ROUNDS_DE_DUST,
	CSSTAT_MAP_ROUNDS_DE_INFERNO,
	CSSTAT_MAP_ROUNDS_DE_NUKE,
	CSSTAT_MAP_ROUNDS_DE_PIRANESI,
	CSSTAT_MAP_ROUNDS_DE_PRODIGY,
	CSSTAT_MAP_ROUNDS_DE_LAKE,
	CSSTAT_MAP_ROUNDS_DE_SAFEHOUSE,
	CSSTAT_MAP_ROUNDS_DE_SHORTTRAIN,
	CSSTAT_MAP_ROUNDS_DE_TRAIN,
	CSSTAT_MAP_ROUNDS_DE_SUGARCANE,
	CSSTAT_MAP_ROUNDS_DE_STMARC,
	CSSTAT_MAP_ROUNDS_DE_BANK,
	CSSTAT_MAP_ROUNDS_DE_EMBASSY,
	CSSTAT_MAP_ROUNDS_DE_DEPOT,
	CSSTAT_MAP_ROUNDS_DE_VERTIGO,
	CSSTAT_MAP_ROUNDS_DE_BALKAN,
	CSSTAT_MAP_ROUNDS_AR_MONASTERY,
	CSSTAT_MAP_ROUNDS_AR_SHOOTS,
	CSSTAT_MAP_ROUNDS_AR_BAGGAGE,

	CSSTAT_MAP_MATCHES_WON_SHOOTS,
	CSSTAT_MAP_MATCHES_WON_BAGGAGE,
	CSSTAT_MAP_MATCHES_WON_LAKE,
	CSSTAT_MAP_MATCHES_WON_SUGARCANE,
	CSSTAT_MAP_MATCHES_WON_STMARC,
	CSSTAT_MAP_MATCHES_WON_BANK,
	CSSTAT_MAP_MATCHES_WON_EMBASSY,
	CSSTAT_MAP_MATCHES_WON_DEPOT,
	CSSTAT_MAP_MATCHES_WON_SAFEHOUSE,
	CSSTAT_MAP_MATCHES_WON_SHORTTRAIN,
	CSSTAT_MAP_MATCHES_WON_TRAIN,

	CSSTAT_MATCHES_WON,
	CSSTAT_MATCHES_DRAW,
	CSSTAT_MATCHES_PLAYED,
	CSSTAT_GUN_GAME_MATCHES_WON,
	CSSTAT_GUN_GAME_MATCHES_PLAYED,
	CSSTAT_GUN_GAME_PROGRESSIVE_MATCHES_WON,
	CSSTAT_GUN_GAME_SELECT_MATCHES_WON,
	CSSTAT_GUN_GAME_TRBOMB_MATCHES_WON,

	CSSTAT_LASTMATCH_CONTRIBUTION_SCORE,
	CSSTAT_LASTMATCH_GG_PROGRESSIVE_CONTRIBUTION_SCORE,
	CSSTAT_LASTMATCH_T_ROUNDS_WON,
	CSSTAT_LASTMATCH_CT_ROUNDS_WON,
	CSSTAT_LASTMATCH_ROUNDS_WON,
	CSTAT_LASTMATCH_ROUNDS_PLAYED,
	CSSTAT_LASTMATCH_KILLS,
	CSSTAT_LASTMATCH_DEATHS,
	CSSTAT_LASTMATCH_MVPS,
	CSSTAT_LASTMATCH_DAMAGE,
	CSSTAT_LASTMATCH_MONEYSPENT,
	CSSTAT_LASTMATCH_DOMINATIONS,
	CSSTAT_LASTMATCH_REVENGES,
	CSSTAT_LASTMATCH_MAX_PLAYERS,
	CSSTAT_LASTMATCH_FAVWEAPON_ID,
	CSSTAT_LASTMATCH_FAVWEAPON_SHOTS,
	CSSTAT_LASTMATCH_FAVWEAPON_HITS,
	CSSTAT_LASTMATCH_FAVWEAPON_KILLS,

	CSSTAT_MAX	//Must be last entry.
};

inline constexpr auto CSSTAT_FIRST = (CSSTAT_UNDEFINED+1);

inline constexpr auto CSSTAT_LAST = (CSSTAT_MAX-1);

//
// CS Game Stats Flags
//
inline constexpr auto CSSTAT_PRIORITY_MASK = 0x000F;

inline constexpr auto CSSTAT_PRIORITY_NEVER = 0x0000; // not sent to client

inline constexpr auto CSSTAT_PRIORITY_ENDROUND = 0x0001; // sent at end of round

inline constexpr auto CSSTAT_PRIORITY_LOW = 0x0002; // sent every 2500ms

inline constexpr auto CSSTAT_PRIORITY_HIGH = 0x0003; // sent every 250ms

struct CSStatProperty
{
	const char*	szLocalizationToken;	// localization token for the stat
	uint flags;							// priority flags for sending to client
};

extern CSStatProperty CSStatProperty_Table[];

//=============================================================================
//
// CS Player Round Stats
//
struct StatsCollection_t
{
	StatsCollection_t() { Reset(); }

	void Reset();

	int operator[] ( int index ) const
	{
		contract_assert( index >= 0 && index < std::size( m_iValue ) );
		return m_iValue[index];
	}

	int& operator[] ( int index )
	{
		contract_assert( index >= 0 && index < std::size( m_iValue ) );
		return m_iValue[index];
	}

	void Aggregate( const StatsCollection_t& other );

private:
	int m_iValue[CSSTAT_MAX];
};

struct RoundStatsDirectAverage_t
{
	float m_fStat[CSSTAT_MAX];

	RoundStatsDirectAverage_t()
	{
		Reset();
	}

	void Reset();

	RoundStatsDirectAverage_t& operator +=( const StatsCollection_t &other )
	{
		for ( int i = 0; i < std::size( m_fStat ); i++ )
		{
			m_fStat[i] += other[i];
		}
		return *this;
	}

	RoundStatsDirectAverage_t& operator /=( const float &divisor)
	{
		if (divisor > 0)
		{
			for ( int i = 0; i < std::size( m_fStat ); i++ )
			{
				m_fStat[i] /= divisor;
			}
		}
		return *this;
	}

	RoundStatsDirectAverage_t& operator *=( const float &divisor)
	{
		for ( int i = 0; i < std::size( m_fStat ); i++ )
		{
			m_fStat[i] *= divisor;
		}
		return *this;
	}
};

struct RoundStatsRollingAverage_t
{
	float m_fStat[CSSTAT_MAX];
	int m_numberOfDataSets;

	RoundStatsRollingAverage_t()
	{
		Reset();
	}

	void Reset();

	RoundStatsRollingAverage_t& operator +=( const RoundStatsRollingAverage_t &other )
	{
		for ( int i = 0; i < std::size( m_fStat ); i++ )
		{
			m_fStat[i] += other.m_fStat[i];
		}
		return *this;
	}

    RoundStatsRollingAverage_t& operator +=( const StatsCollection_t &other )
	{
		for ( int i = 0; i < std::size( m_fStat ); i++ )
		{
            m_fStat[i] += other[i];
		}
		return *this;
	}

	RoundStatsRollingAverage_t& operator /=( const float &divisor)
	{
		if (divisor > 0)
		{
			for ( int i = 0; i < std::size( m_fStat ); i++ )
			{
				m_fStat[i] /= divisor;
			}
		}
		return *this;
	}

	void RollDataSetIntoAverage ( const RoundStatsRollingAverage_t &other );
};

enum CSGameStatsVersions_t
{
	CS_GAMESTATS_FILE_VERSION = 006,
	CS_GAMESTATS_MAGIC = 0xDEADBEEF
};

struct CS_Gamestats_Version_t
{
	int m_iMagic;			// always CS_GAMESTATS_MAGIC
	int m_iVersion;
};

struct KillStats_t
{
	KillStats_t() { Reset(); }

	void Reset();

	int iNumKilled[MAX_PLAYERS+1];					// how many times this player has killed each other player
	int iNumKilledBy[MAX_PLAYERS+1];				// how many times this player has been killed by each other player
	int iNumKilledByUnanswered[MAX_PLAYERS+1];		// how many unanswered kills this player has been dealt by each other player
};

//=============================================================================
//
// CS Player Stats
//
struct PlayerStats_t
{
	PlayerStats_t()
	{
		Reset();
	}

	void Reset();

	PlayerStats_t( const PlayerStats_t &other );

	StatsCollection_t	statsDelta;
	StatsCollection_t	statsCurrentRound;
	StatsCollection_t	statsCurrentMatch;
	KillStats_t		statsKills;
};

struct WeaponName_StatId
{
	CSWeaponID   weaponId;
	CSStatType_t killStatId;
	CSStatType_t shotStatId;
	CSStatType_t hitStatId;
	CSStatType_t damageStatId;
};

struct MapName_MapStatId
{
	const char* szMapName;
	CSStatType_t statWinsId;
	CSStatType_t statRoundsId;
	CSStatType_t matchesWonId;
};

extern const MapName_MapStatId MapName_StatId_Table[];

//A mapping from weapon names to weapon stat IDs
extern const WeaponName_StatId WeaponName_StatId_Table[];

//Used to look up the appropriate entry by the ID of the actual weapon
const WeaponName_StatId& GetWeaponTableEntryFromWeaponId(CSWeaponID id);









// Purpose: The CS game stats header

// forward declares

const float cDisseminationTimeHigh = 0.25f;		// Time interval for high priority stats sent to the player

const float cDisseminationTimeLow = 2.5f;	// Time interval for medium priority stats sent to the player

int GetCSLevelIndex( const char *pLevelName );

typedef struct
{
	char szGameName[8];
	byte iVersion;
	char szMapName[32];
	char ipAddr[4];
	short port;
	int serverid;
} gamestats_header_t;

typedef struct
{
	gamestats_header_t	header;
	short	iMinutesPlayed;

	short	iTerroristVictories[CS_NUM_LEVELS];
	short	iCounterTVictories[CS_NUM_LEVELS];
	short	iBlackMarketPurchases[WEAPON_MAX];

	short	iAutoBuyPurchases;
	short	iReBuyPurchases;
	short	iAutoBuyM4A1Purchases;
	short	iAutoBuyAK47Purchases;
	short	iAutoBuyFamasPurchases;
	short	iAutoBuyGalilPurchases;
	short	iAutoBuyGalilARPurchases;
	short	iAutoBuyVestHelmPurchases;
	short	iAutoBuyVestPurchases;

} cs_gamestats_t;

struct WeaponStats
{
	int shots;
	int hits;
	int kills;
	int damage;
};

//=============================================================================
//
// CS Game Stats Class
//
class CCSGameStats : public CBaseGameStats, public CGameEventListener, public CAutoGameSystemPerFrame
{
public:

	// Constructor/Destructor.
	CCSGameStats( void );
	~CCSGameStats( void );

	void Clear( void );
	bool Init_Impl();
	void PreClientUpdate_Impl();
	
	// Overridden events
	void Event_LevelInit( void );
	void Event_LevelShutdown( float flElapsed );
	void Event_ShotFired( CBasePlayer *pPlayer, CBaseCombatWeapon* pWeapon );
	void Event_ShotHit( CBasePlayer *pPlayer, const CTakeDamageInfo &info );
	void Event_PlayerKilled( CBasePlayer *pPlayer, const CTakeDamageInfo &info );
	void Event_PlayerKilled_PreWeaponDrop( CBasePlayer *pPlayer, const CTakeDamageInfo &info );
	void Event_PlayerConnected( CBasePlayer *pPlayer );
	void Event_PlayerDisconnected( CBasePlayer *pPlayer );
	void Event_WindowShattered( CBasePlayer *pPlayer );
	void Event_PlayerDamage( CBasePlayer *pBasePlayer, const CTakeDamageInfo &info );
	void Event_PlayerKilledOther( CBasePlayer *pAttacker, CBaseEntity *pVictim, const CTakeDamageInfo &info );

	// CSS specific events
    void Event_BombPlanted( CCSPlayer *pPlayer );
    void Event_BombDefused( CCSPlayer *pPlayer );
	void Event_BombExploded( CCSPlayer *pPlayer );
	void Event_MoneyEarned( CCSPlayer *pPlayer, int moneyEarned );
	void Event_MoneySpent( CCSPlayer* pPlayer, int moneySpent, const char *pItemName );
    void Event_HostageRescued( CCSPlayer *pPlayer );
    void Event_PlayerSprayedDecal( CCSPlayer*pPlayer );
	void Event_AllHostagesRescued();
	void Event_BreakProp( CCSPlayer *pPlayer, CBreakableProp *pProp );
	void Event_PlayerDonatedWeapon (CCSPlayer* pPlayer);
	void Event_PlayerDominatedOther( CCSPlayer* pAttacker, CCSPlayer* pVictim);
	void Event_PlayerRevenge( CCSPlayer* pAttacker );
	void Event_PlayerAvengedTeammate( CCSPlayer* pAttacker, CCSPlayer* pAvengedPlayer );
	void Event_MVPEarned( CCSPlayer* pPlayer );	
	void Event_KnifeUse( CCSPlayer* pPlayer, bool bStab, int iDamage );

	void FireGameEvent( IGameEvent *event );

	void UpdatePlayerRoundStats(int winner);
	void DumpMatchWeaponMetrics();

	const PlayerStats_t&		FindPlayerStats( CBasePlayer *pPlayer ) const;
	void						ResetPlayerStats( CBasePlayer *pPlayer );
	void						ResetKillHistory( CBasePlayer *pPlayer );
	void						ResetRoundStats();
	void						ResetPlayerClassMatchStats();

	const StatsCollection_t&	GetTeamStats( int iTeamIndex ) const;
	void						ResetAllTeamStats();
	void						ResetAllStats();
	void						ResetWeaponStats();
 	void						IncrementTeamStat( int iTeamIndex, int iStatIndex, int iAmount );
	void                        CalcDominationAndRevenge( CCSPlayer *pAttacker, CCSPlayer *pVictim, int *piDeathFlags );
    void                        CalculateOverkill(CCSPlayer* pAttacker, CCSPlayer* pVictim);
	void						PlayerKilled( CBasePlayer *pVictim, const CTakeDamageInfo &info );

	void						IncrementStat( CCSPlayer* pPlayer, CSStatType_t statId, int iValue, bool bPlayerOnly = false, bool bIncludeBotController = false );

	void						SendStatsToPlayer( CCSPlayer * pPlayer, int iMinStatPriority );

protected:	
	void						SetStat( CCSPlayer *pPlayer, CSStatType_t statId, int iValue );
	void						TrackKillStats( CCSPlayer *pAttacker, CCSPlayer *pVictim );

private:
	PlayerStats_t				m_aPlayerStats[MAX_PLAYERS+1];	// List of stats for each player for current life - reset after each death    
	StatsCollection_t			m_aTeamStats[TEAM_MAXCOUNT - FIRST_GAME_TEAM];

	float						m_fDisseminationTimerLow;		// how long since last medium priority stat update
	float						m_fDisseminationTimerHigh;		// how long since last high priority stat update

	int							m_numberOfRoundsForDirectAverages;
	int							m_numberOfTerroristEntriesForDirectAverages;
	int							m_numberOfCounterTerroristEntriesForDirectAverages;

	ks::idict< CSStatType_t >	m_PropStatTable;

	WeaponStats					m_weaponStats[WEAPON_MAX][WeaponMode_MAX];
};

extern CCSGameStats CCS_GameStats;
extern CCSGameStats *gamestats; // == &CCS_GameStats

typedef FunFactEvaluator* (*funfactCreateFunc) (void);

class CFunFactHelper
{
public:
	CFunFactHelper ( funfactCreateFunc createFunc );
	funfactCreateFunc m_pfnCreate;
	CFunFactHelper *m_pNext;
	static CFunFactHelper *s_pFirst;
};

