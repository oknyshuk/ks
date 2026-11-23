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

module ks.server:cstrike15.player;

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
import :cstrike15.gamerules;
import :cstrike15.nav;
import :cstrike15.weapons;
import :entity;
import :entity_core;
import :entity_handle;
import :player;
import :shared_defs;
import :weapon_info;

using namespace ::ks::reflect;

extern AutoBuyInfoStruct g_autoBuyInfo[];


// Message display history (CCSPlayer::m_iDisplayHistoryBits)
// These bits are set when hint messages are displayed, and cleared at
// different times, according to the DHM_xxx bitmasks that follow

inline constexpr auto DHF_ROUND_STARTED = ( 1 << 1 );

inline constexpr auto DHF_HOSTAGE_SEEN_FAR = ( 1 << 2 );

inline constexpr auto DHF_HOSTAGE_SEEN_NEAR = ( 1 << 3 );

inline constexpr auto DHF_HOSTAGE_USED = ( 1 << 4 );

inline constexpr auto DHF_HOSTAGE_INJURED = ( 1 << 5 );

inline constexpr auto DHF_HOSTAGE_KILLED = ( 1 << 6 );

inline constexpr auto DHF_FRIEND_SEEN = ( 1 << 7 );

inline constexpr auto DHF_ENEMY_SEEN = ( 1 << 8 );

inline constexpr auto DHF_FRIEND_INJURED = ( 1 << 9 );

inline constexpr auto DHF_FRIEND_KILLED = ( 1 << 10 );

inline constexpr auto DHF_ENEMY_KILLED = ( 1 << 11 );

inline constexpr auto DHF_BOMB_RETRIEVED = ( 1 << 12 );

inline constexpr auto DHF_AMMO_EXHAUSTED = ( 1 << 15 );

inline constexpr auto DHF_IN_TARGET_ZONE = ( 1 << 16 );

inline constexpr auto DHF_IN_RESCUE_ZONE = ( 1 << 17 );

inline constexpr auto DHF_IN_ESCAPE_ZONE = ( 1 << 18 ); // unimplemented

inline constexpr auto DHF_IN_VIPSAFETY_ZONE = ( 1 << 19 ); // unimplemented

inline constexpr auto DHF_NIGHTVISION = ( 1 << 20 );

inline constexpr auto DHF_HOSTAGE_CTMOVE = ( 1 << 21 );

inline constexpr auto DHF_SPEC_DUCK = ( 1 << 22 );

// DHF_xxx bits to clear when the round restarts

inline constexpr auto DHM_ROUND_CLEAR = ( DHF_ROUND_STARTED | DHF_HOSTAGE_KILLED | DHF_FRIEND_KILLED | DHF_BOMB_RETRIEVED );

// DHF_xxx bits to clear when the player is restored

inline constexpr auto DHM_CONNECT_CLEAR = ( DHF_HOSTAGE_SEEN_FAR | DHF_HOSTAGE_SEEN_NEAR | DHF_HOSTAGE_USED | DHF_HOSTAGE_INJURED | DHF_FRIEND_SEEN | DHF_ENEMY_SEEN | DHF_FRIEND_INJURED | DHF_ENEMY_KILLED | DHF_AMMO_EXHAUSTED | DHF_IN_TARGET_ZONE | DHF_IN_RESCUE_ZONE | DHF_IN_ESCAPE_ZONE | DHF_IN_VIPSAFETY_ZONE | DHF_HOSTAGE_CTMOVE | DHF_SPEC_DUCK );

extern const char *RadioEventName[ RADIO_NUM_EVENTS+1 ];

extern RadioType NameToRadioEvent( const char *name );

struct quest_data_t
{
public:
	const char * m_szQuestCalcExpression;
	const char * m_szQuestBonusCalcExpression;
	int m_nQuestID;
	int m_nQuestNormalPoints;
	int m_nQuestBonusPoints;
};

// Defined in cs_player.cpp: this partition cannot import :entity_kinds (entity_kinds imports it).
CCSPlayer *ToCSPlayer( CBaseEntity *pEntity );





// Purpose: CS's custom CPlayerResource

extern Vector g_vecDefuserPosition;

extern CBaseEntity* g_pDefuserEntity;

class CCSPlayerResource : public CPlayerResource
{
	[[no_unique_address]] ks::kind_stamp< CCSPlayerResource > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	~CCSPlayerResource();
private:
	[[= ks::reflect::NetTable{ .name = "DT_CSPlayerResource" } ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CCSPlayerResource, CPlayerResource );
	
public:
	DECLARE_SERVERCLASS();

	CCSPlayerResource();

	void UpdatePlayerData( void );
	void ResourceThink( void );
	void Spawn_Impl( void );

	const Vector	GetBombsiteAPosition();
	const Vector	GetBombsiteBPosition();

	const Vector	GetHostageRescuePosition( int index );

	bool			EndMatchNextMapAllVoted( void ) { return m_bEndMatchNextMapAllVoted; }

	int				GetCompTeammateColor( int iIndex );
	void			ResetPlayerTeammateColor( int index );
	void			ForcePlayersPickColors( void );
	void			SetPlayerTeammateColor( int index, bool bReset );

	bool			IsAssassinationTarget( int index ) const;
	void			UpdateAssassinationTargets( const CEconQuestDefinition * pQuest );

protected:

	[[= ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_iPlayerC4{ this };  // entity index of C4 carrier or 0
	[[= ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_iPlayerVIP{ this }; // entity index of VIP player or 0
	[[= ks::reflect::Net{} ]] ks::net::array< bool, MAX_HOSTAGES > m_bHostageAlive{ this };
	[[= ks::reflect::Net{} ]] ks::net::array< bool, MAX_HOSTAGES > m_isHostageFollowingSomeone{ this };
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_UNSIGNED } ]] ks::net::array< int, MAX_HOSTAGES > m_iHostageEntityIDs{ this };
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD } ]] ks::net::vec< Vector > m_bombsiteCenterA{ this };// Location of bombsite A
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD } ]] ks::net::vec< Vector > m_bombsiteCenterB{ this };// Location of bombsite B
	[[= ks::reflect::Net{ .bits = COORD_INTEGER_BITS+1 } ]] ks::net::array< int, MAX_HOSTAGE_RESCUES > m_hostageRescueX{ this };// Locations of all hostage rescue spots
	[[= ks::reflect::Net{ .bits = COORD_INTEGER_BITS+1 } ]] ks::net::array< int, MAX_HOSTAGE_RESCUES > m_hostageRescueY{ this };
	[[= ks::reflect::Net{ .bits = COORD_INTEGER_BITS+1 } ]] ks::net::array< int, MAX_HOSTAGE_RESCUES > m_hostageRescueZ{ this };

	[[= ks::reflect::Net{ .bits = COORD_INTEGER_BITS+1, .flags = SPROP_UNSIGNED } ]] ks::net::array< int, MAX_PLAYERS + 1 > m_iMVPs{ this };
	[[= ks::reflect::Net{ .bits = COORD_INTEGER_BITS+1, .flags = SPROP_UNSIGNED } ]] ks::net::array< int, MAX_PLAYERS + 1 > m_iArmor{ this };	
	[[= ks::reflect::Net{} ]] ks::net::array< bool, MAX_PLAYERS + 1 > m_bHasDefuser{ this };
	[[= ks::reflect::Net{} ]] ks::net::array< bool, MAX_PLAYERS + 1 > m_bHasHelmet{ this };
	[[= ks::reflect::Net{ .bits = 32 } ]] ks::net::array< int, MAX_PLAYERS + 1 > m_iScore{ this };	
	[[= ks::reflect::Net{ .bits = 32 } ]] ks::net::array< int, MAX_PLAYERS + 1 > m_iCompetitiveRanking{ this };
	[[= ks::reflect::Net{ .bits = 32 } ]] ks::net::array< int, MAX_PLAYERS + 1 > m_iCompetitiveWins{ this };
	[[= ks::reflect::Net{ .bits = 32 } ]] ks::net::array< int, MAX_PLAYERS + 1 > m_iCompTeammateColor{ this };

	[[= ks::reflect::Net{ .bits = 1, .flags = SPROP_UNSIGNED } ]] ks::net::array< int, MAX_PLAYERS+1 > m_bControllingBot{ this };
	[[= ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED } ]] ks::net::array< int, MAX_PLAYERS+1 > m_iControlledPlayer{ this };
	[[= ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED } ]] ks::net::array< int, MAX_PLAYERS+1 > m_iControlledByPlayer{ this };
	[[= ks::reflect::Net{ .bits = 32 } ]] ks::net::array< int, MAX_PLAYERS+1 > m_iBotDifficulty{ this };	// Difficulty level of a bot ( -1 if not applicable )
	[[= ks::reflect::Net{} ]] ks::net::array< string_t, MAX_PLAYERS+1 > m_szClan{ this };
	[[= ks::reflect::Net{ .bits = 32 } ]] ks::net::array< int, MAX_PLAYERS + 1 > m_iTotalCashSpent{ this };
	[[= ks::reflect::Net{ .bits = 32 } ]] ks::net::array< int, MAX_PLAYERS + 1 > m_iCashSpentThisRound{ this };
	[[= ks::reflect::Net{ .bits = 32 } ]] ks::net::array< int, MAX_PLAYERS + 1 > m_nEndMatchNextMapVotes{ this };
	[[= ks::reflect::Net{} ]] ks::net::var< bool > m_bEndMatchNextMapAllVoted{ this };

	[[= ks::reflect::Net{ .bits = 32 } ]] ks::net::array< int, MAX_PLAYERS + 1 > m_nActiveCoinRank{ this };
	[[= ks::reflect::Net{ .bits = 32 } ]] ks::net::array< int, MAX_PLAYERS + 1 > m_nMusicID{ this };
	ks::net::array< bool, MAX_PLAYERS + 1 > m_bIsAssassinationTarget{ this };
	
	[[= ks::reflect::Net{ .bits = 32 } ]] ks::net::array< int, MAX_PLAYERS + 1 > m_nPersonaDataPublicLevel{ this };
	[[= ks::reflect::Net{ .bits = 32 } ]] ks::net::array< int, MAX_PLAYERS + 1 > m_nPersonaDataPublicCommendsLeader{ this };
	[[= ks::reflect::Net{ .bits = 32 } ]] ks::net::array< int, MAX_PLAYERS + 1 > m_nPersonaDataPublicCommendsTeacher{ this };
	[[= ks::reflect::Net{ .bits = 32 } ]] ks::net::array< int, MAX_PLAYERS + 1 > m_nPersonaDataPublicCommendsFriendly{ this };

	bool m_nAttemptedToGetColor[MAX_PLAYERS + 1];

private:
	bool m_foundGoalPositions;
	bool m_bPreferencesAssigned_CT;
	bool m_bPreferencesAssigned_T;
};

inline CCSPlayerResource* CSPlayerResource()
{
	return static_cast<CCSPlayerResource*>(g_pPlayerResource);
}














// extern int  ClassnameToWeaponID( const char *classname );
extern CSWeaponID AliasToWeaponID( const char *alias );

extern const char *WeaponIDToAlias( int id );

extern const char *GetTranslatedWeaponAlias( const char *alias);

extern const char * GetWeaponAliasFromTranslated(const char *translatedAlias);

extern bool	IsPrimaryWeapon( CSWeaponID id );

extern bool IsSecondaryWeapon( CSWeaponID  id );

extern bool IsGrenadeWeapon( CSWeaponID id );

extern bool IsArmor( CSWeaponID id );

extern int GetShellForAmmoType( const char *ammoname );

inline constexpr const char *SHIELD_VIEW_MODEL = "models/weapons/v_shield.mdl";

inline constexpr const char *SHIELD_WORLD_MODEL = "models/weapons/w_shield.mdl";

// These are the names of the ammo types that go in the CAmmoDefs and that the 
// weapon script files reference.
inline constexpr const char *BULLET_PLAYER_50AE = "BULLET_PLAYER_50AE";

inline constexpr const char *BULLET_PLAYER_762MM = "BULLET_PLAYER_762MM";

inline constexpr const char *BULLET_PLAYER_556MM = "BULLET_PLAYER_556MM";

inline constexpr const char *BULLET_PLAYER_556MM_SMALL = "BULLET_PLAYER_556MM_SMALL";

inline constexpr const char *BULLET_PLAYER_556MM_BOX = "BULLET_PLAYER_556MM_BOX";

inline constexpr const char *BULLET_PLAYER_338MAG = "BULLET_PLAYER_338MAG";

inline constexpr const char *BULLET_PLAYER_9MM = "BULLET_PLAYER_9MM";

inline constexpr const char *BULLET_PLAYER_BUCKSHOT = "BULLET_PLAYER_BUCKSHOT";

inline constexpr const char *BULLET_PLAYER_45ACP = "BULLET_PLAYER_45ACP";

inline constexpr const char *BULLET_PLAYER_357SIG = "BULLET_PLAYER_357SIG";

inline constexpr const char *BULLET_PLAYER_357SIG_P250 = "BULLET_PLAYER_357SIG_P250";

inline constexpr const char *BULLET_PLAYER_357SIG_SMALL = "BULLET_PLAYER_357SIG_SMALL";

inline constexpr const char *BULLET_PLAYER_357SIG_MIN = "BULLET_PLAYER_357SIG_MIN";

inline constexpr const char *BULLET_PLAYER_57MM = "BULLET_PLAYER_57MM";

inline constexpr const char *AMMO_TYPE_HEGRENADE = "AMMO_TYPE_HEGRENADE";

inline constexpr const char *AMMO_TYPE_FLASHBANG = "AMMO_TYPE_FLASHBANG";

inline constexpr const char *AMMO_TYPE_SMOKEGRENADE = "AMMO_TYPE_SMOKEGRENADE";

inline constexpr const char *AMMO_TYPE_DECOY = "AMMO_TYPE_DECOY";

inline constexpr const char *AMMO_TYPE_MOLOTOV = "AMMO_TYPE_MOLOTOV";

inline constexpr const char *AMMO_TYPE_TASERCHARGE = "AMMO_TYPE_TASERCHARGE";

inline constexpr const char *AMMO_TYPE_HEALTHSHOT = "AMMO_TYPE_HEALTHSHOT";

inline constexpr const char *AMMO_TYPE_TAGRENADE = "AMMO_TYPE_TAGRENADE";

inline constexpr auto CROSSHAIR_CONTRACT_PIXELS_PER_SECOND = 7.0f;

// Given an ammo type (like from a weapon's GetPrimaryAmmoType()), this compares it
// against the ammo name you specify.
// MIKETODO: this should use indexing instead of searching and strcmp()'ing all the time.
bool IsAmmoType( int iAmmoType, const char *pAmmoName );

inline constexpr auto USE_ANIMLAYER_RAW_INDEX = false;

inline constexpr int s_animLayerOrderDefault[ANIMATION_LAYER_COUNT] = {	0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12 };

// animations can trigger the player to re-order their layers according to hardcoded presets, e.g.:
inline constexpr int s_animLayerOrderWeaponPost[ANIMATION_LAYER_COUNT] = {
	ANIMATION_LAYER_AIMMATRIX,
	ANIMATION_LAYER_WEAPON_ACTION_RECROUCH,
	ANIMATION_LAYER_ADJUST,
	ANIMATION_LAYER_MOVEMENT_JUMP_OR_FALL,
	ANIMATION_LAYER_MOVEMENT_LAND_OR_CLIMB,
	ANIMATION_LAYER_MOVEMENT_MOVE,
	ANIMATION_LAYER_MOVEMENT_STRAFECHANGE,
	ANIMATION_LAYER_WEAPON_ACTION,
	ANIMATION_LAYER_WHOLE_BODY,
	ANIMATION_LAYER_FLASHED,
	ANIMATION_LAYER_FLINCH,
	ANIMATION_LAYER_ALIVELOOP,
	ANIMATION_LAYER_LEAN,
};

inline constexpr auto MAX_ANIMSTATE_ANIMNAME_CHARS = 64;

inline constexpr auto ANIM_TRANSITION_WALK_TO_RUN = 0;

inline constexpr auto ANIM_TRANSITION_RUN_TO_WALK = 1;

//these correlate to the CSWeaponType enum
const char* const g_szWeaponPrefixLookupTable[] = {
	"knife",
	"pistol",
	"smg",
	"rifle",
	"shotgun",
	"sniper",
	"heavy",
	"c4",
	"grenade",
	"knife"
};

struct procedural_foot_t
{
	Vector m_vecPosAnim;
	Vector m_vecPosAnimLast;
	Vector m_vecPosPlant;
	Vector m_vecPlantVel;
	float m_flLockAmount;
	float m_flLastPlantTime;

	procedural_foot_t();

	void Init( Vector vecNew )
	{
		m_vecPosAnim = vecNew;
		m_vecPosAnimLast = vecNew;
		m_vecPosPlant = vecNew;
		m_vecPlantVel.Init();
		m_flLockAmount = 0;
		m_flLastPlantTime = gpGlobals->curtime;
	}
};

CCSGOPlayerAnimState *CreateCSGOPlayerAnimstate( CBaseAnimatingOverlay *pEntity );






struct HalloweenMaskModelStruct
{
	const char* model;
};

inline const HalloweenMaskModelStruct s_HalloweenMaskModels[] =
{
	{ "tf2" },
	{ "models/player/holiday/facemasks/facemask_hoxton.mdl" },
	{ "models/player/holiday/facemasks/porcelain_doll.mdl" },
	{ "models/player/holiday/facemasks/facemask_skull.mdl" },	
	{ "models/player/holiday/facemasks/facemask_samurai.mdl" },	
	{ "models/player/holiday/facemasks/evil_clown.mdl" },
	{ "tf2" },
	{ "models/player/holiday/facemasks/facemask_wolf.mdl" },
	{ "models/player/holiday/facemasks/facemask_sheep_model.mdl" },
	{ "models/player/holiday/facemasks/facemask_bunny_gold.mdl" },
	{ "models/player/holiday/facemasks/facemask_anaglyph.mdl" },
	{ "models/player/holiday/facemasks/facemask_porcelain_doll_kabuki.mdl" },
	{ "tf2" },
	{ "models/player/holiday/facemasks/facemask_dallas.mdl" },
	{ "models/player/holiday/facemasks/facemask_pumpkin.mdl" },
	{ "models/player/holiday/facemasks/facemask_sheep_bloody.mdl" },
	{ "models/player/holiday/facemasks/facemask_devil_plastic.mdl" },	
	{ "models/player/holiday/facemasks/facemask_boar.mdl" },	
	{ "tf2" },
	{ "models/player/holiday/facemasks/facemask_chains.mdl" },	
	{ "models/player/holiday/facemasks/facemask_tiki.mdl" },
	{ "models/player/holiday/facemasks/facemask_bunny.mdl" },
	{ "models/player/holiday/facemasks/facemask_sheep_gold.mdl" },
	{ "models/player/holiday/facemasks/facemask_zombie_fortune_plastic.mdl" },
	{ "models/player/holiday/facemasks/facemask_chicken.mdl" },
	{ "models/player/holiday/facemasks/facemask_skull_gold.mdl" },	
};

inline const HalloweenMaskModelStruct s_HalloweenMaskModelsCompetitive[] =
{
	{ "models/player/holiday/facemasks/facemask_samurai.mdl" },
	{ "models/player/holiday/facemasks/facemask_boar.mdl" },
	{ "models/player/holiday/facemasks/facemask_zombie_fortune_plastic.mdl" },
	{ "models/player/holiday/facemasks/facemask_porcelain_doll_kabuki.mdl" },
	{ "models/player/holiday/facemasks/facemask_pumpkin.mdl" },

	{ "models/player/holiday/facemasks/facemask_hoxton.mdl" },
	{ "models/player/holiday/facemasks/facemask_chains.mdl" },
	{ "models/player/holiday/facemasks/evil_clown.mdl" },
	{ "models/player/holiday/facemasks/facemask_dallas.mdl" },
	{ "models/player/holiday/facemasks/facemask_wolf.mdl" },
};

inline const HalloweenMaskModelStruct s_HalloweenMaskModelsTF2[] =
{
	{ "models/player/holiday/facemasks/facemask_tf2_demo_model.mdl" },
	{ "models/player/holiday/facemasks/facemask_tf2_engi_model.mdl" },
	{ "models/player/holiday/facemasks/facemask_tf2_heavy_model.mdl" },
	{ "models/player/holiday/facemasks/facemask_tf2_medic_model.mdl" },
	{ "models/player/holiday/facemasks/facemask_tf2_pyro_model.mdl" },
	{ "models/player/holiday/facemasks/facemask_tf2_scout_model.mdl" },
	{ "models/player/holiday/facemasks/facemask_tf2_sniper_model.mdl" },
	{ "models/player/holiday/facemasks/facemask_tf2_soldier_model.mdl" },
	{ "models/player/holiday/facemasks/facemask_tf2_spy_model.mdl" },
};
