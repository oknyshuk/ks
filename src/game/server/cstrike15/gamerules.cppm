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

// headers the original (pre-split) context of these declarations included
#include "BaseAnimatingOverlay.h"
#include "choreoactor.h"
#include "choreoscene.h"
#include "irecipientfilter.h"
#include "baseplayer_shared.h"
#include "shattersurfacetypes.h"
#include "modelentities.h"
#include "cached_file_data.h"
#include "datamodel/dmattributetypes.h"
#include "vote_controller.h"
#include "dt_recv.h"
#include "basecombatweapon_shared.h"
#include "env_debughistory.h"
#include "eventlist.h"
#include "ispsharedmemory.h"
#include "stringregistry.h"
#include "vphysics/vehicles.h"
#include "tier2/resourceprecacher.h"
#include "trains.h"
#include <ihltv.h>
#include <ihltvdirector.h>
#include "ai_speech.h"
#include "baseentity_shared.h"
#include "game/server/iplayerinfo.h"
#include "input_device.h"
#include "vphysics/player_controller.h"
#include "shareddefs.h"
#include "isaverestore.h"
#include "reflect_datamap.h"
#include "dt_utlvector_common.h"
#include "reflect_sendtable.h"
#include "vphysics/object_hash.h"
#include "rope_shared.h"
#include "videocfg/videocfg.h"

module ks.server:cstrike15.gamerules;

import ks.math.compressed_vector;
import ks.math.vector;
import ks.platform;
import ks.tier1.reflect_wirevar;
import ks.game.shareddefs;
import std;
import ks.tier1.closed_set;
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
import :cstrike15.nav;
import :entity;
import :entity_core;
import :entity_handle;
import :entity_io;
import :entity_list;
import :game_system;
import :gamerules;
import :nav;
import :player;
import :shared_defs;
import :triggers;
import :weapon_info;

using namespace ::ks::reflect;


// Purpose: Holds defintion for game ammo types

struct blackmarket_items_t
{
	const char		*pClassname;
	int				iDefaultPrice;
};

extern blackmarket_items_t blackmarket_items[];

void BlackMarketAddWeapon( const char *pWeaponName, CCSPlayer *pBuyer );

class CBlackMarketElement
{
public:
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	~CBlackMarketElement();
private:
public:

	DECLARE_CLASS_NOBASE( CBlackMarketElement );

	// For the ks::net vars below. No instance of this class is networked (nothing holds one in a
	// send table any more), so a change has no owner to mark: these are no-ops.
	void NetworkStateChanged() {}
	void NetworkStateChanged( void * ) {}

	CBlackMarketElement()
	{
		m_iPrice = 0;
		m_iTimesBought = 0;
		m_iWeaponID = 0;
	}

	ks::net::var< int > m_iPrice{ this };
	ks::net::var< int > m_iWeaponID{ this };

	int  m_iTimesBought;
};



void respawn( CBaseEntity *pEdict, bool fCopyCorpse );

void FinishClientPutInServer( CCSPlayer *pPlayer );





// Purpose: A game system for tracking and updating entity spot state


class CCSEntitySpotting : public CAutoGameSystemPerFrame
{
public:
	enum SpottingRules_T
	{
		SPOT_RULE_ENEMY					= ( 1<<0 ),  // spotted when seen by an enemy
		SPOT_RULE_CT					= ( 1<<1 ),  // spotted when seen by CT
		SPOT_RULE_T						= ( 1<<2 ),  // spotted when seen by T
		SPOT_RULE_ALWAYS_SEEN_BY_FRIEND	= ( 1<<3 ),  // always visible to friend
		SPOT_RULE_ALWAYS_SEEN_BY_CT		= ( 1<<4 ),  // always visible to CT
		SPOT_RULE_ALWAYS_SEEN_BY_T		= ( 1<<5 ),  // always visible to T
	};

	CCSEntitySpotting( const char * szName );
	~CCSEntitySpotting( void ) {}
	
	bool Init_Impl( void );
	char const *Name_Impl() { return "CCSEntitySpotting"; }
	void FrameUpdatePostEntityThink_Impl( void );

	void UpdateSpottedEntities( void );
	
protected:
	float m_fLastUpdate;
};

extern CCSEntitySpotting * g_EntitySpotting;

//===========================================================
// - GatherNonPVSSpottedEntitiesFunctor -
//
// Given a player, generate a list of spotted entities that
// exist outside of that player's PVS.
// Query GetSpotted for result
//===========================================================
class GatherNonPVSSpottedEntitiesFunctor
{
public:
	GatherNonPVSSpottedEntitiesFunctor( CCSPlayer * pPlayer );

	bool operator()( CBaseEntity * pEntity );

	const std::bitset<MAX_EDICTS> & GetSpotted( void )
	{
		return m_EntitySpotted;
	}

private:
	CCSPlayer          *m_pPlayer;
	int					m_nSourceTeam;
	std::bitset<MAX_EDICTS> m_EntitySpotted;
	byte				m_pSourcePVS[MAX_MAP_LEAFS/8];
	bool				m_bForceSpot;
};




















// Purpose: The TF Game rules object


//#define DEBUG_QUESTS_IN_CLIENT


inline constexpr auto WINNER_NONE = 0;

inline constexpr auto WINNER_DRAW = 1;

inline constexpr auto WINNER_TER = TEAM_TERRORIST;

inline constexpr auto WINNER_CT = TEAM_CT;

inline constexpr auto CUSTOM_BOT_DIFFICULTY_NOBOTS = 0;

inline constexpr auto CUSTOM_BOT_DIFFICULTY_DUMB = 1;

inline constexpr auto CUSTOM_BOT_DIFFICULTY_EASY = 2;

inline constexpr auto CUSTOM_BOT_DIFFICULTY_MEDIUM = 3;

inline constexpr auto CUSTOM_BOT_DIFFICULTY_HARD = 4;

inline constexpr auto CUSTOM_BOT_DIFFICULTY_EXPERT = 5;

inline constexpr auto CUSTOM_BOT_MIN_DIFFICULTY_FOR_AWARDS_PROGRESS = CUSTOM_BOT_DIFFICULTY_EASY;

inline constexpr auto MAX_WEAPON_NAME_POPUP_RANGE = 128.0;

extern ConVar mp_startmoney;

extern ConVar mp_maxmoney;

extern ConVar mp_afterroundmoney;

extern ConVar mp_playercashawards;

extern ConVar mp_teamcashawards;

extern ConVar mp_tkpunish;

extern ConVar mp_c4timer;

extern ConVar mp_buytime;

extern ConVar mp_freezetime;

extern ConVar mp_playerid;

extern ConVar mp_defuser_allocation;

extern ConVar mp_death_drop_gun;

extern ConVar mp_death_drop_grenade;

extern ConVar mp_death_drop_defuser;

extern ConVar mp_hostages_moveable;

extern ConVar ammo_grenade_limit_total;

extern ConVar sv_competitive_official_5v5;

namespace DefuserAllocation
{
	enum Type
	{
		None = 0,
		Random = 1,
		All = 2,
	};
};

namespace RoundResult
{
	enum Reason
	{
		UNDEFINED = 0,
		CT_WIN_ELIMINATION,
		CT_WIN_RESCUE,
		CT_WIN_DEFUSE,
		CT_WIN_TIME,
		T_WIN_ELIMINATION,
		T_WIN_BOMB,
		T_WIN_TIME,

		COUNT,

		UNKNOWN
	};

};

//--------------------------------------------------------------------------------------------------------------
struct GGWeaponAliasName
{
	CSWeaponID id;
	const char *aliasName;
};

inline constexpr auto GGLIST_RIFLES_TOTAL = 7;

inline constexpr auto GGLIST_MGS_TOTAL = 2;

inline constexpr auto GGLIST_SGS_TOTAL = 4;

inline constexpr auto GGLIST_SMGS_TOTAL = 6;

inline constexpr auto GGLIST_SNIPERS_TOTAL = 3;

inline constexpr auto GGLIST_RIFLES_START = GGLIST_PISTOLS_LAST+1;

inline constexpr auto GGLIST_RIFLES_LAST = (GGLIST_RIFLES_START+GGLIST_RIFLES_TOTAL-1);

inline constexpr auto GGLIST_MGS_START = GGLIST_RIFLES_LAST+1;

inline constexpr auto GGLIST_MGS_LAST = (GGLIST_MGS_START+GGLIST_MGS_TOTAL-1);

inline constexpr auto GGLIST_SGS_START = GGLIST_MGS_LAST+1;

inline constexpr auto GGLIST_SGS_LAST = (GGLIST_SGS_START+GGLIST_SGS_TOTAL-1);

inline constexpr auto GGLIST_SMGS_START = GGLIST_SGS_LAST+1;

inline constexpr auto GGLIST_SMGS_LAST = (GGLIST_SMGS_START+GGLIST_SMGS_TOTAL-1);

inline constexpr auto GGLIST_SNIPERS_START = GGLIST_SMGS_LAST+1;

inline constexpr auto GGLIST_SNIPERS_LAST = (GGLIST_SNIPERS_START+GGLIST_SNIPERS_TOTAL-1);

//--------------------------------------------------------------------------------------------------------------
// NOTE: Array must be NULL-terminated
inline GGWeaponAliasName ggWeaponAliasNameList[] =
{
	//pistols
	{ WEAPON_DEAGLE, "deagle" },
	{ WEAPON_DEAGLE, "revolver" },
	{ WEAPON_ELITE, "elite" },
	{ WEAPON_FIVESEVEN, "fiveseven" },
	{ WEAPON_GLOCK, "glock" },
	{ WEAPON_TEC9, "tec9" },
	{ WEAPON_HKP2000, "hkp2000" },
	{ WEAPON_HKP2000, "usp_silencer" },
	{ WEAPON_P250, "p250" },

	//rifles
	{ WEAPON_AK47, "ak47" },
	{ WEAPON_AUG, "aug" },
	{ WEAPON_FAMAS, "famas" },
	{ WEAPON_GALILAR, "galilar" },
	{ WEAPON_M4A1, "m4a1" },
	{ WEAPON_M4A1, "m4a1_silencer" },
	{ WEAPON_SG556, "sg556" },

	//mgs
	{ WEAPON_M249, "m249" },
	{ WEAPON_NEGEV, "negev" },

	//shotguns
	{ WEAPON_XM1014, "xm1014" },
	{ WEAPON_MAG7, "mag7" },
	{ WEAPON_SAWEDOFF, "sawedoff" },
	{ WEAPON_NOVA, "nova" },

	//smgs
	{ WEAPON_MAC10, "mac10" },
	{ WEAPON_P90, "p90" },
	{ WEAPON_UMP45, "ump45" },
	{ WEAPON_BIZON, "bizon" },
	{ WEAPON_MP7, "mp7" },
	{ WEAPON_MP9, "mp9" },

	//snipers
	//	{ WEAPON_SSG08, "ssg08" },
	{ WEAPON_SCAR20, "scar20" },
	{ WEAPON_G3SG1, "g3sg1" },
	{ WEAPON_AWP, "awp" },

	{ WEAPON_NONE, "" }
};

	extern ConVar mp_autoteambalance;

// forward declare GC message

int ScramblePlayersSort( CCSPlayer* const *p1, CCSPlayer* const *p2 );


bool EconEntity_OnOwnerKillEaterEvent( CEconItemView *pEconItemView, CCSPlayer *pOwner, CCSPlayer *pVictim, kill_eater_event_t eEventType, int iAmount = 1, uint32 *pNewValue = nullptr );

inline constexpr auto IGNORE_SPECTATORS = false;

inline constexpr auto IGNORE_UNASSIGNED = true;

int UTIL_HumansInGame( bool ignoreSpectators = false, bool ignoreUnassigned = false );

int UTIL_SpectatorsInGame( void );

//-----------------------------------------------------------------------------
// Music Selection
//-----------------------------------------------------------------------------

enum CsMusicType_t
{
	CSMUSIC_NONE = 0,
	CSMUSIC_STARTGG,
	CSMUSIC_START,
	CSMUSIC_ACTION,
	CSMUSIC_DEATHCAM,
	CSMUSIC_BOMB,
	CSMUSIC_BOMBTEN,
	CSMUSIC_ROUNDTEN,
	CSMUSIC_WONROUND,
	CSMUSIC_LOSTROUND,
	CSMUSIC_HOSTAGE,
	CSMUSIC_MVP,
	CSMUSIC_SELECTION,
	CSMUSIC_HALFTIME

};

inline constexpr auto CSMUSIC_NOPACK = 0;

//-----------------------------------------------------------------------------
// Purpose: Useful utility functions
//-----------------------------------------------------------------------------
	

	CTFTeam *GetOpposingTeam( CTeam *pTeam );

	bool EntityPlacementTest( CBaseEntity *pMainEnt, const Vector &vOrigin, Vector &outPos, bool bDropToGround, unsigned int mask = MASK_SOLID, TraceFilterView pFilter = nullptr );

// Assassination quest helper funcs
bool IsAssassinationQuest( const CEconQuestDefinition *pQuest );

bool IsAssassinationQuest( uint32 questID );

bool IsAssassinationQuestActive( const CEconQuestDefinition *pQuest );

extern const float g_flWarmupToFreezetimeDelay;


// Purpose: Container that allows client & server access to data in player inventories & loadouts

inline constexpr auto LOADOUT_SLOT_USE_BASE_ITEM = 0;

//===============================================================================================================
// POSITION HANDLING
//===============================================================================================================
// Items at this position have been found, but not presented to the player
inline constexpr auto BACKEND_POSITION_FOR_NEW_ITEM = 0;

inline constexpr auto MAX_BACKPACK_SLOTS = 50;

inline uint32 GetBackendPositionFor( int iBag, int iSlot )
{
	uint32 iPos = iSlot | (iBag << 16);
	return iPos;
}

inline int ExtractBagFromBackendPosition( uint32 iBackendPosition )
{
	int iHighbits = iBackendPosition >> 16;
	return iHighbits;
}

inline int ExtractBagSlotFromBackendPosition( uint32 iBackendPosition )
{
	int iLowbits = iBackendPosition & 0xFFFF;
	return iLowbits;
}

CCSInventoryManager *CSInventoryManager( void );



const float BotRadius = 10.0f;				///< circular extent that contains bot




// nav_area.h
// Navigation areas
// Author: Michael S. Booth (mike@turtlerockstudios.com), January 2003

// The Navigation Mesh interface
// Author: Michael S. Booth (mike@turtlerockstudios.com), January 2003

//
// Author: Michael S. Booth (mike@turtlerockstudios.com), 2003
//
// NOTE: The Navigation code uses Doxygen-style comments. If you run Doxygen over this code, it will 
// auto-generate documentation.  Visit www.doxygen.org to download the system for free.
//







// Purpose: No defuse area ent

class CNoDefuseArea : public CBaseTrigger
{
	[[no_unique_address]] ks::kind_stamp< CNoDefuseArea > m_kindStamp{ this };
public:
	DECLARE_CLASS( CNoDefuseArea, CBaseTrigger );

	void Spawn_Impl();
	void NoDefuseAreaTouch( CBaseEntity* pOther );
};



// This runs on both the client and the server.
// On the server, it only does the damage calculations.
// On the client, it does all the effects.
void FX_FireBullets( 
	int	iPlayer,
	uint16 nItemDefIndex,
	const Vector &vOrigin,
	const QAngle &vAngles,
	CSWeaponID iWeaponID,
	int	iMode,
	int iSeed,
	float fInaccuracy,
	float fSpread,
	float fAccuracyFishtail,
	float flSoundTime/* = 0.0f*/,
	WeaponSound_t sound_type/* = SINGLE*/,
	float flRecoilIndex/* = 0.0f*/
	);

class CInfoViewParameters : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CInfoViewParameters > m_kindStamp{ this };
public:
	DECLARE_CLASS( CInfoViewParameters, CBaseEntity );
	DECLARE_DATADESC();

	[[= ks::reflect::Key{ .name = "ViewMode" } ]] int m_nViewMode;
};




class CMapInfo : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CMapInfo > m_kindStamp{ this };
public :

	DECLARE_DATADESC();
	DECLARE_CLASS( CMapInfo, CPointEntity );
	
	CMapInfo();
	~CMapInfo();

	using BaseClass::KeyValue_Impl;
	bool KeyValue_Impl( const char *szKeyName, const char *szValue );
	void Spawn_Impl();

	[[= ks::reflect::Input{ .name = "FireWinCondition", .type = FIELD_INTEGER } ]] void InputFireWinCondition( inputdata_t &inputdata );

public:
	int m_iBuyingStatus;
	float m_flBombRadius;
	[[= ks::reflect::Key{ .name = "petpopulation" } ]] int m_iPetPopulation;
	[[= ks::reflect::Key{ .name = "usenormalspawnsfordm" } ]] bool m_bUseNormalSpawnsForDM;
	[[= ks::reflect::Key{ .name = "disableautogenerateddmspawns" } ]] bool m_bDisableAutoGeneratedDMSpawns;
	[[= ks::reflect::Key{ .name = "botmaxvisiondistance" } ]] float m_flBotMaxVisionDistance;
	[[= ks::reflect::Key{ .name = "hostagecount" } ]] int m_iHostageCount;
};

// The info_map_parameters entity in this map (only one is allowed for).
extern CMapInfo *g_pMapInfo;







class CPointHidingSpot : public CServerOnlyPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CPointHidingSpot > m_kindStamp{ this };
	DECLARE_CLASS( CPointHidingSpot, CServerOnlyPointEntity )
public:
	CPointHidingSpot();
	DECLARE_DATADESC();

	void Activate_Impl();
	void UpdateOnRemove_Impl();
	void PostActivateSetupThink();
	void DetachFromHidingSpot();
protected:
	CNavArea *m_pNavArea;		// nav our hiding spot is associated with
	HidingSpot *m_pSpot;
};







// Purpose: Bomb Target Area ent

//#include "cs_player_resource.h"

class CBombTarget : public CBaseTrigger
{
	[[no_unique_address]] ks::kind_stamp< CBombTarget > m_kindStamp{ this };
public:
	DECLARE_CLASS( CBombTarget, CBaseTrigger );
	DECLARE_DATADESC();

	CBombTarget();

	void Spawn_Impl();
	void ReInitOnRoundStart( void );
	void BombTargetTouch( CBaseEntity* pOther );
	void BombTargetUse( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );

	[[= ks::reflect::Input{ .name = "BombExplode", .type = FIELD_VOID } ]] void OnBombExplode( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "BombPlanted", .type = FIELD_VOID } ]] void OnBombPlanted( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "BombDefused", .type = FIELD_VOID } ]] void OnBombDefused( inputdata_t &inputdata );

	bool	IsHeistBombTarget( void ) { return m_bIsHeistBombTarget; }
	const char *GetBombMountTarget( void ){ return STRING( m_szMountTarget ); }

private:
	[[= ks::reflect::Key{ .name = "BombExplode" } ]] COutputEvent m_OnBombExplode;	//Fired when the bomb explodes
	[[= ks::reflect::Key{ .name = "BombPlanted" } ]] COutputEvent m_OnBombPlanted;	//Fired when the bomb is planted
	[[= ks::reflect::Key{ .name = "BombDefused" } ]] COutputEvent m_OnBombDefused;	//Fired when the bomb is defused

	[[= ks::reflect::Key{ .name = "heistbomb" } ]] bool		m_bIsHeistBombTarget;
	bool		m_bBombPlantedHere;
	[[= ks::reflect::Key{ .name = "bomb_mount_target" } ]] string_t	m_szMountTarget;
	EHANDLE		m_hInstructorHint;		// Hint that's used by the instructor system
};

//-----------------------------------------------------------------------------
// Purpose: A generic target entity that gets replicated to the client for displaying a hint for the CS bomb targets
//-----------------------------------------------------------------------------
class CInfoInstructorHintBombTargetA : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CInfoInstructorHintBombTargetA > m_kindStamp{ this };
public:
	DECLARE_CLASS( CInfoInstructorHintBombTargetA, CPointEntity );

	void Spawn_Impl( void );
	int UpdateTransmitState_Impl( void )	// set transmit filter to transmit always
	{
		return SetTransmitState( FL_EDICT_ALWAYS );
	}

};

//-----------------------------------------------------------------------------
// Purpose: A generic target entity that gets replicated to the client for displaying a hint for the CS bomb targets
//-----------------------------------------------------------------------------
class CInfoInstructorHintBombTargetB : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CInfoInstructorHintBombTargetB > m_kindStamp{ this };
public:
	DECLARE_CLASS( CInfoInstructorHintBombTargetB, CPointEntity );

	void Spawn_Impl( void );
	int UpdateTransmitState_Impl( void )	// set transmit filter to transmit always
	{
		return SetTransmitState( FL_EDICT_ALWAYS );
	}

};





class CHostageRescueZone : public CBaseTrigger
{
	[[no_unique_address]] ks::kind_stamp< CHostageRescueZone > m_kindStamp{ this };
public:
	DECLARE_CLASS( CHostageRescueZone, CBaseTrigger );

	void CHostageRescue();
	void Spawn_Impl();
	void ReInitOnRoundStart( void );

	void HostageRescueTouch( CBaseEntity* pOther );

	EHANDLE		m_hInstructorHint;		// Hint that's used by the instructor system
};

//-----------------------------------------------------------------------------
// Purpose: A generic target entity that gets replicated to the client for displaying a hint for the hostage rescue zone
//-----------------------------------------------------------------------------
class CInfoInstructorHintHostageRescueZone : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CInfoInstructorHintHostageRescueZone > m_kindStamp{ this };
public:
	DECLARE_CLASS( CInfoInstructorHintHostageRescueZone, CPointEntity );

	void Spawn_Impl( void );
	int UpdateTransmitState_Impl( void )	// set transmit filter to transmit always
	{
		return SetTransmitState( FL_EDICT_ALWAYS );
	}

};

// Purpose: Team management class. Contains all the details for a specific team

//-----------------------------------------------------------------------------
// Purpose: Team Manager
//-----------------------------------------------------------------------------
class CCSTeam : public CTeam
{
	[[no_unique_address]] ks::kind_stamp< CCSTeam > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_CSTeam" } ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CCSTeam, CTeam );
public:
	CCSTeam();
	~CCSTeam( void );

	DECLARE_SERVERCLASS();

	// Initialization
	void Init_Impl( const char *pName, int iNumber );
	
	void Precache_Impl( void );
	void Think_Impl( void );

	void OnRoundPreStart( void );

	//-----------------------------------------------------------------------------
	// Players
	//-----------------------------------------------------------------------------
	void AddPlayer_Impl( CBasePlayer *pPlayer );
	void RemovePlayer_Impl( CBasePlayer *pPlayer );

	//-----------------------------------------------------------------------------
	// Utility funcs
	//-----------------------------------------------------------------------------
	CCSTeam*		GetEnemyTeam();

private:

	// Used to distribute resources to a team
	float	m_flNextResourceTime;

	int		m_iLastUpdateSentAt;
};

extern CCSTeam *GetGlobalCSTeam( int iIndex );

bool BlackMarket_DownloadPrices( void );

inline constexpr auto MED_BUFFER_SIZE = 1024;

inline constexpr auto SMALL_BUFFER_SIZE = 255;

inline constexpr auto MAX_DNS_NAME = 255;

inline constexpr auto PRICE_BLOB_VERSION = 1;

inline constexpr const char *PRICE_BLOB_NAME = "weeklyprices.dat";

struct weeklyprice_t
{
	short iVersion;
	short iPreviousPrice[WEAPON_MAX];
	short iCurrentPrice[WEAPON_MAX];
};






// Purpose: CS-specific things to vote on


//=============================================================================

// do not re-order, stored in DB
enum
{
	kVoteKickBanPlayerReason_Other,
	kVoteKickBanPlayerReason_Cheating,
	kVoteKickBanPlayerReason_Idle,
	kVoteKickBanPlayerReason_Scamming,
};

uint32 GetKickBanPlayerReason( const char *pReasonString );

//=============

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CBaseCSIssue : public CBaseIssue
{
	// Overrides to BaseIssue standard to this mod.
public:
	CBaseCSIssue( const char *typeString, CVoteController *pVoteController ) : CBaseIssue( typeString, pVoteController )
	{
	}

	int			GetVoteIssue_Impl( void ) { return VOTEISSUE_UNDEFINED; }
	const char *GetOtherTeamDisplayString_Impl() { return "#SFUI_otherteam_vote_unimplemented"; }
};

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CRestartGameIssue : public CBaseCSIssue
{
public:
	CRestartGameIssue( CVoteController *pVoteController ) : CBaseCSIssue( VOTEISSUE_NAME_RESTARTGAME, pVoteController )
	{
	}
	void		ExecuteCommand_Impl( void );
	bool		IsEnabled_Impl( void );
	bool		CanCallVote_Impl( int iEntIndex, const char *pszTypeString, const char *pszDetails, vote_create_failed_t &nFailCode, int &nTime );
	const char *GetDisplayString_Impl();
	void		ListIssueDetails_Impl( CBasePlayer *forWhom );
	bool		IsAllyRestrictedVote_Impl( void ){ return false; }
	const char *GetVotePassedString_Impl();
	int			GetVoteIssue_Impl( void ) { return VOTEISSUE_RESTARTGAME; }
};

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CKickIssue : public CBaseCSIssue
{
public:
	CKickIssue( CVoteController *pVoteController ) : CBaseCSIssue( VOTEISSUE_NAME_KICK, pVoteController ), m_bPlayerCrashed( false )
	{
	}

	void		ExecuteCommand_Impl( void );
	bool		IsEnabled_Impl( void );
	bool		CanCallVote_Impl( int iEntIndex, const char *pszTypeString, const char *pszDetails, vote_create_failed_t &nFailCode, int &nTime );
	const char *GetDisplayString_Impl( void );
	void		ListIssueDetails_Impl( CBasePlayer *pForWhom );
	const char *GetVotePassedString_Impl( void );
	bool		IsAllyRestrictedVote_Impl( void ) { return true; }
	void		OnVoteFailed_Impl( void );
	void		OnVoteStarted_Impl( void );
	const char *GetDetailsString_Impl( void );
	const char *GetOtherTeamDisplayString_Impl();
	int			GetVoteIssue_Impl( void ) { return VOTEISSUE_KICK; }
	bool		IsEnabledInQueuedMatchmaking_Impl( void ) { return true; } // Query if the issue is supported in queued matchmaking mode

private:
	void				ExtractDataFromDetails( const char *pszDetails, CCSPlayer **pSubject, uint32 *pReason = nullptr );
	void				NotifyGC( CCSPlayer *pSubject, bool bKickedSuccessfully, uint32 unReason );

	CPlayerId			m_playerIDVoteCaller;
	CPlayerId			m_playerIDtoBan;
	bool				m_bPlayerCrashed;
};

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CLoadBackupIssue : public CBaseCSIssue
{
public:
	CLoadBackupIssue( CVoteController *pVoteController );

	void		ExecuteCommand_Impl( void );
	bool		IsEnabled_Impl( void );
	bool		CanCallVote_Impl( int iEntIndex, const char *pszTypeString, const char *pszDetails, vote_create_failed_t &nFailCode, int &nTime );
	const char *GetDisplayString_Impl( void );
	void		ListIssueDetails_Impl( CBasePlayer *pForWhom );
	const char *GetVotePassedString_Impl( void );
	bool		IsAllyRestrictedVote_Impl( void ) { return false; }
	void		OnVoteFailed_Impl( void );
	const char *GetDetailsString_Impl( void );
	float		GetFailedVoteLockOutTime_Impl( void ) { return 1.0; }
	bool		IsEnabledInQueuedMatchmaking_Impl( void ) { return true; } // Query if the issue is supported in queued matchmaking mode
	int			GetVoteIssue_Impl( void ) { return VOTEISSUE_LOADBACKUP; }

private:

	std::vector< char const * > m_arrStrings;

	char				m_szPrevDetailsString[MAX_PATH];
	char				m_szNiceName[MAX_PATH];

};

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CChangeLevelIssue : public CBaseCSIssue
{
public:
	CChangeLevelIssue( CVoteController *pVoteController ) : CBaseCSIssue( VOTEISSUE_NAME_CHANGELEVEL, pVoteController )
	{
	}
	void		ExecuteCommand_Impl( void );
	bool		IsAllyRestrictedVote_Impl( void ){ return false; }
	bool		IsEnabled_Impl( void );
	bool		CanTeamCallVote_Impl( int iTeam ) const;		// Can someone on the given team call this vote?
	bool		CanCallVote_Impl( int iEntIndex, const char *pszTypeString, const char *pszDetails, vote_create_failed_t &nFailCode, int &nTime );
	const char *GetDisplayString_Impl( void );
	void		ListIssueDetails_Impl( CBasePlayer *pForWhom );
	const char *GetVotePassedString_Impl( void );
	const char *GetDetailsString_Impl( void );
	bool		IsYesNoVote_Impl( void );
	int			GetVoteIssue_Impl( void ) { return VOTEISSUE_CHANGELEVEL; }
};

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CNextLevelIssue : public CBaseCSIssue
{
public:
	CNextLevelIssue( CVoteController *pVoteController ) : CBaseCSIssue( VOTEISSUE_NAME_NEXTLEVEL, pVoteController )
	{
	}
	void		ExecuteCommand_Impl( void );
	bool		IsAllyRestrictedVote_Impl( void ){ return false; }
	bool		IsEnabled_Impl( void );
	bool		CanTeamCallVote_Impl( int iTeam ) const;		// Can someone on the given team call this vote?
	bool		CanCallVote_Impl( int iEntIndex, const char *pszTypeString, const char *pszDetails, vote_create_failed_t &nFailCode, int &nTime );
	const char *GetDisplayString_Impl( void );
	void		ListIssueDetails_Impl( CBasePlayer *pForWhom );
	const char *GetVotePassedString_Impl( void );
	const char *GetDetailsString_Impl( void );
	bool		IsYesNoVote_Impl( void );
	int			GetNumberVoteOptions_Impl( void );
	int			GetVoteIssue_Impl( void ) { return VOTEISSUE_NEXTLEVEL; }

private:
	std::vector< const char * > m_IssueOptions;
};

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CScrambleTeams : public CBaseCSIssue
{
public:
	CScrambleTeams( CVoteController *pVoteController ) : CBaseCSIssue( VOTEISSUE_NAME_SCRAMBLE, pVoteController )
	{
	}
	void		ExecuteCommand_Impl( void );
	bool		IsEnabled_Impl( void );
	bool		CanCallVote_Impl( int iEntIndex, const char *pszTypeString, const char *pszDetails, vote_create_failed_t &nFailCode, int &nTime );
	const char *GetDisplayString_Impl( void );
	void		ListIssueDetails_Impl( CBasePlayer *pForWhom );
	bool		IsAllyRestrictedVote_Impl( void ){ return false; }
	const char *GetVotePassedString_Impl( void );
	int			GetVoteIssue_Impl( void ) { return VOTEISSUE_SCRAMBLE; }
};

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CSwapTeams : public CBaseCSIssue
{
public:
	CSwapTeams( CVoteController *pVoteController ) : CBaseCSIssue( VOTEISSUE_NAME_SWAPTEAMS, pVoteController )
	{
	}
	void		ExecuteCommand_Impl( void );
	bool		IsEnabled_Impl( void );
	bool		CanCallVote_Impl( int iEntIndex, const char *pszTypeString, const char *pszDetails, vote_create_failed_t &nFailCode, int &nTime );
	const char *GetDisplayString_Impl( void );
	void		ListIssueDetails_Impl( CBasePlayer *pForWhom );
	bool		IsAllyRestrictedVote_Impl( void ){ return false; }
	const char *GetVotePassedString_Impl( void );
	int			GetVoteIssue_Impl( void ) { return VOTEISSUE_SWAPTEAMS; }
};

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CPauseMatchIssue : public CBaseCSIssue
{
public:
	CPauseMatchIssue( CVoteController *pVoteController ) : CBaseCSIssue( VOTEISSUE_NAME_PAUSEMATCH, pVoteController )
	{
	}
	void		ExecuteCommand_Impl( void );
	bool		IsEnabled_Impl( void );
	bool		CanCallVote_Impl( int iEntIndex, const char *pszTypeString, const char *pszDetails, vote_create_failed_t &nFailCode, int &nTime );
	const char *GetDisplayString_Impl( void );
	bool		ShouldIgnoreCreationTimer_Impl( void ) { return true; }
	void		ListIssueDetails_Impl( CBasePlayer *pForWhom );
	int			GetVotesRequiredToPass_Impl( void ){ return 1; }
	const char *GetVotePassedString_Impl( void );
	float		GetCommandDelay_Impl( void ) { return 0.0; }
	bool		IsEnabledDuringWarmup_Impl( void )	{ return true; } // Can this vote be called during warmup?
	float		GetFailedVoteLockOutTime_Impl( void ) { return 1.0; }
	bool		IsEnabledInQueuedMatchmaking_Impl( void ) { return true; } // Query if the issue is supported in queued matchmaking mode
	int			GetVoteIssue_Impl( void ) { return VOTEISSUE_PAUSEMATCH; }

};

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CUnpauseMatchIssue : public CBaseCSIssue
{
public:
	CUnpauseMatchIssue( CVoteController *pVoteController ) : CBaseCSIssue( VOTEISSUE_NAME_UNPAUSEMATCH, pVoteController )
	{
	}
	void		ExecuteCommand_Impl( void );
	bool		IsEnabled_Impl( void );
	bool		CanCallVote_Impl( int iEntIndex, const char *pszTypeString, const char *pszDetails, vote_create_failed_t &nFailCode, int &nTime );
	const char *GetDisplayString_Impl( void );
	void		ListIssueDetails_Impl( CBasePlayer *pForWhom );
	bool		ShouldIgnoreCreationTimer_Impl( void ) { return true; }
	bool		IsUnanimousVoteToPass_Impl( void ) { return true; }	// Requires all potential voters to pass
	bool		IsEnabledDuringWarmup_Impl( void )	{ return true; } // Can this vote be called during warmup?
	bool		IsVoteCallExclusiveToSpectators_Impl( void ) { return true; }		// Whether only spectators can call the vote
	const char *GetVotePassedString_Impl( void );
	float		GetFailedVoteLockOutTime_Impl( void ) { return 1.0; }
	bool		IsEnabledInQueuedMatchmaking_Impl( void ) { return true; } // Query if the issue is supported in queued matchmaking mode
	int			GetVoteIssue_Impl( void ) { return VOTEISSUE_UNPAUSEMATCH; }
};

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CReadyForMatchIssue : public CBaseCSIssue
{
public:
	CReadyForMatchIssue( CVoteController *pVoteController ) : CBaseCSIssue( VOTEISSUE_NAME_READYFORMATCH, pVoteController )
	{
	}
	void		ExecuteCommand_Impl( void );
	bool		IsEnabled_Impl( void );
	bool		CanCallVote_Impl( int iEntIndex, const char *pszTypeString, const char *pszDetails, vote_create_failed_t &nFailCode, int &nTime );
	const char *GetDisplayString_Impl( void );
	void		ListIssueDetails_Impl( CBasePlayer *pForWhom );
	bool		ShouldIgnoreCreationTimer_Impl( void ) { return true; }
	bool		IsUnanimousVoteToPass_Impl( void )	{ return true; }	// Requires all potential voters to pass
	bool		IsEnabledDuringWarmup_Impl( void )	{ return true; } // Can this vote be called during warmup?
	bool		IsVoteCallExclusiveToSpectators_Impl( void ) { return true; }		// Whether only spectators can call the vote
	const char *GetVotePassedString_Impl( void );
	float		GetFailedVoteLockOutTime_Impl( void ) { return 1.0; }
	bool		IsEnabledInQueuedMatchmaking_Impl( void ) { return true; } // Query if the issue is supported in queued matchmaking mode
	int			GetVoteIssue_Impl( void ) { return VOTEISSUE_READYFORMATCH; }
};

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CNotReadyForMatchIssue : public CBaseCSIssue
{
public:
	CNotReadyForMatchIssue( CVoteController *pVoteController ) : CBaseCSIssue( VOTEISSUE_NAME_NOTREADYFORMATCH, pVoteController )
	{
	}
	void		ExecuteCommand_Impl( void );
	bool		IsEnabled_Impl( void );
	bool		CanCallVote_Impl( int iEntIndex, const char *pszTypeString, const char *pszDetails, vote_create_failed_t &nFailCode, int &nTime );
	const char *GetDisplayString_Impl( void );
	void		ListIssueDetails_Impl( CBasePlayer *pForWhom );
	int			GetVotesRequiredToPass_Impl( void ){ return 1; }
	float		GetCommandDelay_Impl( void ) { return 0.0; }
	bool		ShouldIgnoreCreationTimer_Impl( void ) { return true; }
	bool		IsEnabledDuringWarmup_Impl( void )	{ return true; } // Can this vote be called during warmup?
	const char *GetVotePassedString_Impl( void );
	float		GetFailedVoteLockOutTime_Impl( void ) { return 1.0; }
	bool		IsEnabledInQueuedMatchmaking_Impl( void ) { return true; } // Query if the issue is supported in queued matchmaking mode
	int			GetVoteIssue_Impl( void ) { return VOTEISSUE_NOTREADYFORMATCH; }
};

class CStartTimeOutIssue : public CBaseCSIssue
{
public:
	CStartTimeOutIssue( CVoteController *pVoteController ) : CBaseCSIssue( VOTEISSUE_NAME_STARTTIMEOUT, pVoteController )
	{
	}
	void		ExecuteCommand_Impl( void );
	bool		IsEnabled_Impl( void );
	bool		CanCallVote_Impl( int iEntIndex, const char *pszTypeString, const char *pszDetails, vote_create_failed_t &nFailCode, int &nTime );
	bool		CanTeamCallVote_Impl( int iTeam ) const;		// Can someone on the given team call this vote?
	const char *GetDisplayString_Impl( void );
	void		ListIssueDetails_Impl( CBasePlayer *pForWhom );
	bool		IsAllyRestrictedVote_Impl( void ) { return true; }
	const char *GetVotePassedString_Impl( void );
	const char *GetOtherTeamDisplayString_Impl( ) { return "#SFUI_otherteam_vote_timeout"; }
	bool		IsEnabledInQueuedMatchmaking_Impl( void ) { return true; } // Query if the issue is supported in queued matchmaking mode
	int			GetVoteIssue_Impl( void ) { return VOTEISSUE_STARTTIMEOUT; }
	vote_create_failed_t MakeVoteFailErrorCodeForClients_Impl( vote_create_failed_t eDefaultFailCode );
};

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CSurrender : public CBaseCSIssue
{
public:
	CSurrender( CVoteController *pVoteController ) : CBaseCSIssue( VOTEISSUE_NAME_SURRENDER, pVoteController )
	{
	}
	void		ExecuteCommand_Impl( void );
	bool		IsEnabled_Impl( void );
	bool		CanCallVote_Impl( int iEntIndex, const char *pszTypeString, const char *pszDetails, vote_create_failed_t &nFailCode, int &nTime );
	bool		CanTeamCallVote_Impl( int iTeam ) const;
	const char *GetDisplayString_Impl( void );
	const char *GetOtherTeamDisplayString_Impl();
	void		ListIssueDetails_Impl( CBasePlayer *pForWhom );
	bool		IsAllyRestrictedVote_Impl( void ){ return true; }
	const char *GetVotePassedString_Impl( void );
	bool		IsEnabledInQueuedMatchmaking_Impl( void ) { return true; } // Query if the issue is supported in queued matchmaking mode
	int			GetVoteIssue_Impl( void ) { return VOTEISSUE_SURRENDER; }
	bool		IsUnanimousVoteToPass_Impl( void ) {return true; }	// Requires all potential voters to pass
	vote_create_failed_t MakeVoteFailErrorCodeForClients_Impl( vote_create_failed_t eDefaultFailCode )
	{
		switch ( eDefaultFailCode )
		{
		case VOTE_FAILED_WAITINGFORPLAYERS:
		case VOTE_FAILED_TEAM_CANT_CALL:
			return VOTE_FAILED_TOO_EARLY_SURRENDER;
		default:
			return eDefaultFailCode;
		}
	}
};


class CCSGameRulesProxy : public CGameRulesProxy
{
	[[no_unique_address]] ks::kind_stamp< CCSGameRulesProxy > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_CSGameRulesProxy" } ]]
	[[= ks::reflect::SubTable<"cs_gamerules_data", &DT_CSGameRules::g_SendTable, SendProxy_CSGameRules, true>{} ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CCSGameRulesProxy, CGameRulesProxy );
	DECLARE_NETWORKCLASS();
};