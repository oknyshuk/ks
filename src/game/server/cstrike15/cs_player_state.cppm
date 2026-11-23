// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2011 Valve Corporation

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

module ks.server:cs_player_state;

import std;
import ks.tier1.closed_set;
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
import ks.game.ai_activity;
import ks.game.shareddefs;
import ks.game.gamemovement;
import ks.game.mapentities_shared;
import ks.tier1.map_ops;
import :animating;
import :breakable;
import :brush;
import :combat_character;
import :core_types;
import :cstrike15.Effects.chicken;
import :cstrike15.bot.bot;
import :cstrike15.bot.cs_bot;
import :cstrike15.gamerules;
import :cstrike15.hostage.cs_simple_hostage;
import :cstrike15.nav;
import :cstrike15.player;
import :cstrike15.stats;
import :cstrike15.weapons;
import :econ.econ_item_schema_minimal;
import :effects;
import :entity;
import :entity_core;
import :entity_handle;
import :entity_io;
import :entity_list;
import :env;
import :flex;
import :functors;
import :game_system;
import :gamerules;
import :logic;
import :nav;
import :phys_objects;
import :physics;
import :player;
import :props;
import :props_ents;
import :reflect_fields;
import :shared_defs;
import :sharedvar;
import :sound;
import :tempent;
import :triggers;
import :vscript_glue;
import :weapon_info;

// The MVP callback is an implementation detail of sv_nomvp, so it keeps internal
// linkage and stays inside this TU.
static void SvNoMVPChangeCallback( ConVar *pConVar, const char *pOldValue, float flOldValue )
{
	ConVarRef var( pConVar );
	if ( var.IsValid() && var.GetBool() )
	{
		// Clear the MVPs of all players when MVP is turned off.
		for ( int i = 1; i <= MAX_PLAYERS; i++ )
		{
			CCSPlayer *pPlayer = ToCSPlayer( UTIL_PlayerByIndex( i ) );

			if ( pPlayer )
			{
				pPlayer->SetNumMVPs( 0 );
			}
		}
	}
}

// ---------------------------------------------------------------------------
// File-scope state that used to sit at the top of cs_player.cpp.
// ---------------------------------------------------------------------------
inline constexpr auto CS_COMMAND_MAX_RATE = 0.3;

const char *g_pszHeavyPhoenixModel = "models/player/custom_player/legacy/tm_phoenix_heavy.mdl";

inline constexpr float CycleLatchInterval = 0.2f;

inline constexpr int cGunGameSelectMaxAmmoAmount = 250;

inline constexpr auto SPOTTED_ENTITY_UPDATE_INTERVAL = 0.5f;
inline constexpr auto SPOTTED_ENTITY_COUNT_MESSAGE_MAX = 40;

inline constexpr const char *CS_PUSHAWAY_THINK_CONTEXT = "CSPushawayThink";

extern ConVar mp_maxrounds;
ConVar cs_ShowStateTransitions( side_registry(), "cs_ShowStateTransitions", "-2", FCVAR_CHEAT, "cs_ShowStateTransitions <ent index or -1 for all>. Show player state transitions." );
ConVar sv_max_usercmd_future_ticks( side_registry(), "sv_max_usercmd_future_ticks", "8", 0, "Prevents clients from running usercmds too far in the future. Prevents speed hacks." );
ConVar mp_logmoney( side_registry(), "mp_logmoney", "0", FCVAR_RELEASE, "Enables money logging.  Values are: 0=off, 1=on", true, 0.0f, true, 1.0f );
extern ConVar cs_AssistDamageThreshold;
extern ConVar mp_spawnprotectiontime;
extern ConVar mp_td_spawndmgthreshold;
extern ConVar mp_td_dmgtowarn;
extern ConVar mp_td_dmgtokick;
extern ConVar sv_kick_ban_duration;
extern ConVar dev_reportmoneychanges;
extern ConVar mp_randomspawn;
extern ConVar mp_dm_bonus_percent;
extern ConVar mp_respawn_on_death_t;
extern ConVar mp_respawn_on_death_ct;
extern ConVar mp_ct_default_melee;
extern ConVar mp_ct_default_secondary;
extern ConVar mp_ct_default_primary;
extern ConVar mp_ct_default_grenades;
extern ConVar mp_t_default_melee;
extern ConVar mp_t_default_secondary;
extern ConVar mp_t_default_primary;
extern ConVar mp_t_default_grenades;
extern ConVar mp_damage_scale_ct_body;
extern ConVar mp_damage_scale_ct_head;
extern ConVar mp_damage_scale_t_body;
extern ConVar mp_damage_scale_t_head;
extern ConVar mp_randomspawn_los;
extern ConVar mp_randomspawn_dist;
extern ConVar mp_use_respawn_waves;
extern ConVar cash_player_respawn_amount;
extern ConVar cash_player_get_killed;
extern ConVar mp_death_drop_c4;
extern ConVar mp_buy_anywhere;
extern ConVar sv_staminamax;
extern ConVar sv_coaching_enabled;
extern ConVar mp_coop_force_join_ct;
extern ConVar mp_guardian_special_weapon_needed;
extern ConVar mp_guardian_player_dist_min;
extern ConVar mp_guardian_player_dist_max;
extern ConVar mp_guardian_target_site;
extern ConVar mp_player_healthbuffer_decay_rate;

// friendly fire damage scalers
extern ConVar ff_damage_reduction_grenade;
extern ConVar ff_damage_reduction_grenade_self;
extern ConVar ff_damage_reduction_bullets;
extern ConVar ff_damage_reduction_other;

ConVar phys_playerscale( side_registry(), "phys_playerscale", "10.0", FCVAR_REPLICATED, "This multiplies the bullet impact impuse on players for more dramatic results when players are shot." );
ConVar phys_headshotscale( side_registry(), "phys_headshotscale", "1.3", FCVAR_REPLICATED, "Modifier for the headshot impulse hits on players" );

ConVar sv_damage_print_enable( side_registry(), "sv_damage_print_enable", "1", FCVAR_REPLICATED | FCVAR_RELEASE, "Turn this off to disable the player's damage feed in the console after getting killed.");

ConVar sv_spawn_afk_bomb_drop_time( side_registry(), "sv_spawn_afk_bomb_drop_time", "15", FCVAR_REPLICATED | FCVAR_RELEASE, "Players that have never moved since they spawned will drop the bomb after this amount of time." );
extern ConVar spec_replay_winddown_time;

ConVar mp_drop_knife_enable( side_registry(), "mp_drop_knife_enable", "0", FCVAR_RELEASE, "Allows players to drop knives." );
ConVar mp_drop_grenade_enable( side_registry(), "mp_drop_grenade_enable", "0", FCVAR_RELEASE, "Allows players to drop grenades." );

ConVar tv_relayradio( side_registry(), "tv_relayradio", "0", FCVAR_RELEASE, "Relay team radio commands to TV: 0=off, 1=on" );

// [Jason] Allow us to turn down the frequency of the damage notification
ConVar CS_WarnFriendlyDamageInterval( side_registry(), "CS_WarnFriendlyDamageInterval", "3.0", FCVAR_CHEAT, "Defines how frequently the server notifies clients that a player damaged a friend" );

const char* g_pszLootModelName = "models/props/props_gameplay/money_bag.mdl";

ConVar sv_guardian_min_wave_for_heavy( side_registry(), "sv_guardian_min_wave_for_heavy", "0", FCVAR_RELEASE | FCVAR_GAMEDLL );
ConVar sv_guardian_max_wave_for_heavy( side_registry(), "sv_guardian_max_wave_for_heavy", "0", FCVAR_RELEASE | FCVAR_GAMEDLL );
ConVar sv_guardian_heavy_count( side_registry(), "sv_guardian_heavy_count", "0", FCVAR_RELEASE | FCVAR_GAMEDLL );
ConVar sv_guardian_heavy_all( side_registry(), "sv_guardian_heavy_all", "0", FCVAR_RELEASE | FCVAR_GAMEDLL );

// ---------------------------------------------------------------------------
// Remaining top-of-file state.
// ---------------------------------------------------------------------------

// [Forrest] Allow MVP to be turned off for a server
// [Forrest] Allow freezecam to be turned off for a server
// [Forrest] Allow win panel to be turned off for a server
ConVar sv_nomvp( side_registry(), "sv_nomvp", "0", 0, "Disable MVP awards.", SvNoMVPChangeCallback );
ConVar sv_disablefreezecam( side_registry(), "sv_disablefreezecam", "0", FCVAR_REPLICATED, "Turn on/off freezecam on server" );
ConVar sv_nowinpanel( side_registry(), "sv_nowinpanel", "0", 0, "Turn on/off win panel on server" );

ConVar sv_show_voip_indicator_for_enemies( side_registry(), "sv_show_voip_indicator_for_enemies", "0", FCVAR_REPLICATED | FCVAR_RELEASE, "Makes it so the voip icon is shown over enemies as well as allies when they are talking" );

ConVar bot_mimic( side_registry(), "bot_mimic", "0", FCVAR_CHEAT );
ConVar bot_freeze( side_registry(), "bot_freeze", "0", FCVAR_CHEAT );
ConVar bot_crouch( side_registry(), "bot_crouch", "0", FCVAR_CHEAT );
ConVar bot_mimic_yaw_offset( side_registry(), "bot_mimic_yaw_offset", "180", FCVAR_CHEAT );

ConVar bot_chatter_use_rr( side_registry(), "bot_chatter_use_rr", "1", FCVAR_DEVELOPMENTONLY, "0 = Use old bot chatter system, 1 = Use response rules" );
// [jpaquin] allow buy zones to refill carried ammo automatically
inline constexpr auto SECONDS_BETWEEN_AUTOAMMOBUY_CHECKS = .5f;
ConVar sv_autobuyammo( side_registry(), "sv_autobuyammo", "0", FCVAR_REPLICATED | FCVAR_NOTIFY | FCVAR_RELEASE, "Enable automatic ammo purchase when inside buy zones during buy periods" );

ConVar gg_knife_kill_demotes( side_registry(), "gg_knife_kill_demotes", "1", FCVAR_REPLICATED, "0 = knife kill in gungame has no effect on player level, 1 = knife kill demotes player by one level" );

// [mlowrance] allow adjustment of velocitymodifier based on dmg_burn (molotov )
// ConVar sv_velocitymod_dmgtype_burn( "sv_velocitymod_dmgtype_burn", "0.7", FCVAR_REPLICATED, "Sets the players speed modifier when hit by Damagetype DMG_BURN" );

// [jhail] adjusting the UI tint based on gameplay/team mode
inline constexpr int g_CT_Tint			= 1;
inline constexpr int g_T_Tint			= 2;
inline constexpr int g_KnifeLevelTint	= 4;

extern ConVar mp_autokick;
extern ConVar spec_freeze_time;
extern ConVar spec_freeze_time_lock;
extern ConVar spec_freeze_traveltime;
extern ConVar spec_freeze_deathanim_time;
extern ConVar spec_allow_roaming;

ConVar cs_hostage_near_rescue_music_distance( side_registry(), "cs_hostage_near_rescue_music_distance", "2000", FCVAR_CHEAT );

// players don't need physics boxes in csgo, but maybe in mods?
ConVar cs_enable_player_physics_box( side_registry(), "cs_enable_player_physics_box", "0", FCVAR_RELEASE );

ConVar mp_deathcam_skippable( side_registry(), "mp_deathcam_skippable", "1", FCVAR_REPLICATED | FCVAR_RELEASE, "Determines whether a player can early-out of the deathcam." );

inline constexpr auto THROWGRENADE_COUNTER_BITS = 3;

EHANDLE g_pLastCTSpawn;
EHANDLE g_pLastTerroristSpawn;

// ---------------------------------------------------------------------------
// Later file-scope state, moved down from the middle of cs_player.cpp.
// ---------------------------------------------------------------------------
ConVar sv_runcmds( side_registry(), "sv_runcmds", "1" );

ConVar mp_tagging_scale( side_registry(), "mp_tagging_scale", "1.0", FCVAR_REPLICATED | FCVAR_CHEAT | FCVAR_DEVELOPMENTONLY, "Scalar for player tagging modifier when hit. Lower values for greater tagging." );

std::vector< CCSPlayer::ITakeDamageListener * > s_arrTakeDamageListeners;

ConVar mp_flinch_punch_scale( side_registry(), "mp_flinch_punch_scale", "3", FCVAR_REPLICATED | FCVAR_CHEAT | FCVAR_DEVELOPMENTONLY, "Scalar for first person view punch when getting hit." );

const char *RadioEventName[ RADIO_NUM_EVENTS+1 ] =
{
	"RADIO_INVALID",

	"EVENT_START_RADIO_1",

	"EVENT_RADIO_GO_GO_GO",
	"EVENT_RADIO_TEAM_FALL_BACK",
	"EVENT_RADIO_STICK_TOGETHER_TEAM",
	"EVENT_RADIO_HOLD_THIS_POSITION",
	"EVENT_RADIO_FOLLOW_ME",

	"EVENT_START_RADIO_2",

	"EVENT_RADIO_AFFIRMATIVE",
	"EVENT_RADIO_NEGATIVE",
	"EVENT_RADIO_CHEER",
	"EVENT_RADIO_COMPLIMENT",
	"EVENT_RADIO_THANKS",

	"EVENT_START_RADIO_3",

	"EVENT_RADIO_ENEMY_SPOTTED",
	"EVENT_RADIO_NEED_BACKUP",
	"EVENT_RADIO_YOU_TAKE_THE_POINT",
	"EVENT_RADIO_SECTOR_CLEAR",
	"EVENT_RADIO_IN_POSITION",

	// unused
	"EVENT_RADIO_COVER_ME",
	"EVENT_RADIO_REGROUP_TEAM",
	"EVENT_RADIO_TAKING_FIRE",
	"EVENT_RADIO_REPORT_IN_TEAM",
	"EVENT_RADIO_REPORTING_IN",
	"EVENT_RADIO_GET_OUT_OF_THERE",
	"EVENT_RADIO_ENEMY_DOWN",
	"EVENT_RADIO_STORM_THE_FRONT",

	"EVENT_RADIO_END",

	nullptr		// must be NULL-terminated
};

uint32 s_BulletGroupCounter = 0;


// ---------------------------------------------------------------------------
// The ragdoll entity: its full definition is needed by cs_player.cpp
// (spawn/death cleanup) and by cs_player_game.cpp (StopControllingBot), so it
// lives here instead of in either of them.
// ---------------------------------------------------------------------------
class CCSRagdoll : public CBaseAnimatingOverlay
{
	[[no_unique_address]] ks::kind_stamp< CCSRagdoll > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	CCSRagdoll();
	~CCSRagdoll();
private:
	[[= ks::reflect::NetTable{ .name = "DT_CSRagdoll", .base = false } ]]
	[[= ks::reflect::From<"m_vecOrigin", ks::reflect::Net{ .bits = -1, .low = 0.0f, .high = kHighDefault, .flags = SPROP_COORD|SPROP_CHANGES_OFTEN, .enc = ks::reflect::WireEnc::Vector }, SendProxy_Origin>{} ]]
	[[= ks::reflect::From<"m_nModelIndex", ks::reflect::Net{ .enc = ks::reflect::WireEnc::ModelIndex }>{} ]]
	[[= ks::reflect::From<"m_nForceBone", ks::reflect::Net{ .bits = 8 }>{} ]]
	[[= ks::reflect::From<"m_vecForce", ks::reflect::Net{ .bits = 32, .flags = SPROP_NOSCALE, .enc = ks::reflect::WireEnc::Vector }>{} ]]
	[[= ks::reflect::From<"m_iTeamNum", ks::reflect::Net{ .bits = TEAMNUM_NUM_BITS }>{} ]]
	[[= ks::reflect::From<"m_bClientSideAnimation", ks::reflect::Net{ .bits = 1, .flags = SPROP_UNSIGNED }>{} ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CCSRagdoll, CBaseAnimatingOverlay );
	DECLARE_SERVERCLASS();

	// Transmit ragdolls to everyone.
	int UpdateTransmitState_Impl()
	{
		return SetTransmitState( FL_EDICT_ALWAYS );
	}

	void Init( void )
	{
		CBasePlayer *pPlayer = static_cast< CBasePlayer* >( m_hPlayer.Get() );

		SetSolid( SOLID_BBOX );
		SetMoveType( MOVETYPE_STEP );
		SetFriction( 1.0f );
		SetCollisionBounds( VEC_DUCK_HULL_MIN, VEC_DUCK_HULL_MAX );
		m_takedamage = DAMAGE_NO;
 		SetCollisionGroup( COLLISION_GROUP_DEBRIS );
		SetAbsAngles( QAngle( 0, m_flAbsYaw, 0 ) );
		SetAbsOrigin( pPlayer->GetAbsOrigin() );
		SetAbsVelocity( pPlayer->GetAbsVelocity() );
		AddSolidFlags( FSOLID_NOT_SOLID );
		ChangeTeam( pPlayer->GetTeamNumber() );
		UseClientSideAnimation();
	}

public:
	// In case the client has the player entity, we transmit the player index.
	// In case the client doesn't have it, we transmit the player's model index, origin, and angles
	// so they can create a ragdoll in the right place.
	[[= ks::reflect::Net{} ]] ks::net::handle< CBaseEntity > m_hPlayer{ this };	// networked entity handle
	[[= ks::reflect::Net{ .bits = 32, .flags = SPROP_NOSCALE, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_vecRagdollVelocity{ this };
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_vecRagdollOrigin{ this };
	[[= ks::reflect::Net{ .bits = ANIMATION_SEQUENCE_BITS, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_iDeathPose{ this };
	[[= ks::reflect::Net{ .bits = 5 } ]] ks::net::var< int > m_iDeathFrame{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_flDeathYaw{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] ks::net::var< float > m_flAbsYaw{ this };
};

IMPLEMENT_REFLECT_SERVERCLASS( CCSRagdoll, DT_CSRagdoll )

