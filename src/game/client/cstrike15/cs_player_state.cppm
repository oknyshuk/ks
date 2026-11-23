// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

module;
#include <engine/IEngineSound.h>
#include "bone_setup.h"
#include "cdll_int.h"
#include "client_class.h"
#include "dlight.h"
#include "edict.h"
#include "engine/IEngineTrace.h"
#include "igameevents.h"
#include "inputsystem/iinputsystem.h"
#include "interpolatortypes.h"
#include "localize/ilocalize.h"
#include "materialsystem/itexture.h"
#include "networkvar.h"
#include "platforminputdevice.h"
#include "reflect_annotations.h"
#include "usermessages_schema.h"
#include "vphysics_interface.h"
#include "worldsize.h"
#include "../baseplayer.h"
#include "../user_message_register.h"
#include "../cdll_client_int.h"
#include "../reflect_predmap.h"
#include "../reflect_recvtable.h"
#include "../shareddefs.h"
#include "engine/ivmodelinfo.h"
#include "materialsystem/MaterialSystemUtil.h"
#include "../predictable_entity.h"
// headers the original (pre-split) context of these declarations included
#include "materialsystem/imaterialproxy.h"
#include "imaterialproxydict.h"
#include "collisionutils.h"
#include "raytrace.h"
#include "tier2/resourceprecacher.h"
#include "materialsystem/imaterialvar.h"

module ks.client:cs_player_state;

import std;
import std.compat;
import ks.math.vector;
import ks.tier1.convar;
import ks.tier1.iconvar;
import ks.tier1.registry;
import :cstrike15.player;
import :entity_core;
import :entity_list;
import :reflect_fields;
import :shared_defs;

// ---------------------------------------------------------------------------
// ConVar callbacks. They are an implementation detail of the ConVars below, so
// they stay internal to this partition.
// ---------------------------------------------------------------------------

void BorrowMusicKitChangeCallback( ConVar *var, const char *pOldValue, float flOldValue )
{
}

static void Spec_Show_Xray_Callback( ConVar *pConVar, const char *pOldString, float flOldValue )
{
	CCSPlayer *pLocalPlayer = CCSPlayer::GetLocalCSPlayer();
	if ( pLocalPlayer )
		pLocalPlayer->UpdateGlowsForAllPlayers();
}

static void Hud_Radar_Scale_Callback( ConVar *pConVar, const char *pOldString, float flOldValue )
{
	// refresh here
}

// ---------------------------------------------------------------------------
// Half-extents of the hull used for the trace to the third-person view camera.
// WALL_OFFSET comes from ../baseplayer.h, as it always did.
// ---------------------------------------------------------------------------
Vector WALL_MIN(-WALL_OFFSET,-WALL_OFFSET,-WALL_OFFSET );
Vector WALL_MAX(WALL_OFFSET,WALL_OFFSET,WALL_OFFSET );

// ---------------------------------------------------------------------------
// Client ConVars of the player (registration order is preserved).
// ---------------------------------------------------------------------------
ConVar cl_foot_contact_shadows( side_registry(), "cl_foot_contact_shadows", "1", FCVAR_CLIENTDLL | FCVAR_RELEASE, "" );

ConVar spec_freeze_cinematiclight_r( side_registry(), "spec_freeze_cinematiclight_r", "1.5", FCVAR_CHEAT );
ConVar spec_freeze_cinematiclight_g( side_registry(), "spec_freeze_cinematiclight_g", "1.2", FCVAR_CHEAT  );
ConVar spec_freeze_cinematiclight_b( side_registry(), "spec_freeze_cinematiclight_b", "1.0", FCVAR_CHEAT  );
ConVar spec_freeze_cinematiclight_scale( side_registry(), "spec_freeze_cinematiclight_scale", "2.0", FCVAR_CHEAT  );

ConVar spec_glow_silent_factor( side_registry(), "spec_glow_silent_factor", "0.6", FCVAR_CLIENTDLL | FCVAR_RELEASE, "Lurking player xray glow scaling.", true, 0.0f, true, 1.0f );
ConVar spec_glow_spike_factor( side_registry(), "spec_glow_spike_factor", "1.2", FCVAR_CLIENTDLL | FCVAR_RELEASE, "Noisy player xray glow scaling (pop when noise is made).  Make >1 to add a 'spike' to noise-making players", true, 1.0f, true, 3.0f );

ConVar spec_glow_full_time( side_registry(), "spec_glow_full_time", "1.0", FCVAR_CLIENTDLL | FCVAR_RELEASE, "Noisy players stay at full brightness for this long.", true, 0.0f, false, 0.0f );
ConVar spec_glow_decay_time( side_registry(), "spec_glow_decay_time", "2.0", FCVAR_CLIENTDLL | FCVAR_RELEASE, "Time to decay glow from 1.0 to spec_glow_silent_factor after spec_glow_full_time.", true, 0.0f, false, 0.0f );
ConVar spec_glow_spike_time( side_registry(), "spec_glow_spike_time", "0.0", FCVAR_CLIENTDLL | FCVAR_RELEASE, "Time for noisy player glow 'spike' to show that they made noise very recently.", true, 0.0f, false, 0.0f );

ConVar cl_crosshair_sniper_width( side_registry(), "cl_crosshair_sniper_width", "1", FCVAR_CLIENTDLL | FCVAR_ARCHIVE | FCVAR_SS, "If >1 sniper scope cross lines gain extra width (1 for single-pixel hairline)" );

ConVar cl_borrow_music_from_player_index( side_registry(), "cl_borrow_music_from_player_index", "0", FCVAR_CLIENTDLL,
	"", false, false, false, false, BorrowMusicKitChangeCallback );

ConVar spec_show_xray(side_registry(), "spec_show_xray", "0", FCVAR_ARCHIVE | FCVAR_RELEASE, "If set to 1, you can see player outlines and name IDs through walls - who you can see depends on your team and mode", Spec_Show_Xray_Callback );

ConVar cl_ragdoll_physics_enable( side_registry(), "cl_ragdoll_physics_enable", "1", 0, "Enable/disable ragdoll physics." );

ConVar cl_minmodels( side_registry(), "cl_minmodels", "0", 0, "Uses one player model for each team.  Set this value to -1 to allow unapproved / in progress player models to be used." );
ConVar cl_min_ct( side_registry(), "cl_min_ct", "1", 0, "Controls which CT model is used when cl_minmodels is set to 1." );
ConVar cl_min_t( side_registry(), "cl_min_t", "1", 0, "Controls which Terrorist model is used when cl_minmodels is set to 1." );

// [jason] Adjusts the safe extents of the camera placement for the freeze cam to prevent it from penetrating the killer's geometry
ConVar cl_freeze_cam_penetration_tolerance( side_registry(), "cl_freeze_cam_penetration_tolerance", "0", 0, "If the freeze cam gets closer to target than this distance, we snap to death cam instead (0 = use character bounds instead, -1 = disable this safety check" );

ConVar cl_ragdoll_crumple( side_registry(), "cl_ragdoll_crumple", "1" );

ConVar cl_teamid_overhead( side_registry(), "cl_teamid_overhead", "1", FCVAR_ARCHIVE | FCVAR_SS, "Shows teamID over player's heads.  0 = off, 1 = on" );
ConVar cl_teamid_overhead_maxdist( side_registry(), "cl_teamid_overhead_maxdist", "3000", FCVAR_ARCHIVE | FCVAR_SS, "max distance at which the overhead team id icons will show" );
ConVar cl_teamid_overhead_maxdist_spec( side_registry(), "cl_teamid_overhead_maxdist_spec", "2000", FCVAR_ARCHIVE | FCVAR_SS, "max distance at which the overhead team id icons will show when a spectator" );
ConVar cl_show_equipment_value( side_registry(), "cl_show_equipment_value", "0" );

ConVar cl_show_clan_in_death_notice(side_registry(), "cl_show_clan_in_death_notice", "1", FCVAR_CLIENTDLL | FCVAR_RELEASE | FCVAR_ARCHIVE, "Is set, the clan name will show next to player names in the death notices.");

ConVar cl_violent_ragdolls( side_registry(), "cl_violent_ragdolls", "1", FCVAR_RELEASE, "Allows ragdolls to bleed out and react to gun shots.");

ConVar cl_dm_buyrandomweapons( side_registry(), "cl_dm_buyrandomweapons", "1", FCVAR_CLIENTDLL | FCVAR_RELEASE | FCVAR_ARCHIVE, "Player will automatically receive a random weapon on spawn in deathmatch if this is set to 1 (otherwise, they will receive the last weapon)" );

ConVar cl_teammate_colors_show( side_registry(), "cl_teammate_colors_show", "1", FCVAR_CLIENTDLL | FCVAR_RELEASE | FCVAR_ARCHIVE, "In competitive, 1 = show teammates as separate colors in the radar, scoreboard, etc., 2 = show colors and letters" );
ConVar cl_hud_playercount_pos( side_registry(), "cl_hud_playercount_pos", "0", FCVAR_CLIENTDLL | FCVAR_RELEASE | FCVAR_ARCHIVE, "0 = default (top), 1 = bottom" );
ConVar cl_hud_playercount_showcount( side_registry(), "cl_hud_playercount_showcount", "0", FCVAR_CLIENTDLL | FCVAR_RELEASE | FCVAR_ARCHIVE, "0 = show player avatars (default), 1 = just show count number (no avatars)" );
ConVar cl_hud_color( side_registry(), "cl_hud_color", "0", FCVAR_CLIENTDLL | FCVAR_RELEASE | FCVAR_ARCHIVE, "0 = default, 1 = light blue, 2 = orange, 3 = green, 4 = purple, 5 = white." );

ConVar cl_hud_radar_scale( side_registry(), "cl_hud_radar_scale", "1", FCVAR_CLIENTDLL | FCVAR_RELEASE | FCVAR_ARCHIVE, "", true, 0.8, true, 1.3, Hud_Radar_Scale_Callback );
ConVar cl_hud_bomb_under_radar( side_registry(), "cl_hud_bomb_under_radar", "1", FCVAR_CLIENTDLL | FCVAR_RELEASE | FCVAR_ARCHIVE, "" );
ConVar cl_hud_background_alpha( side_registry(), "cl_hud_background_alpha", "0.5", FCVAR_CLIENTDLL | FCVAR_RELEASE | FCVAR_ARCHIVE, "", true, 0.0f, true, 1.0f );
ConVar cl_hud_healthammo_style( side_registry(), "cl_hud_healthammo_style", "0", FCVAR_CLIENTDLL | FCVAR_RELEASE | FCVAR_ARCHIVE, "" );

ConVar cl_spec_follow_grenade_key( side_registry(), "cl_spec_follow_grenade_key", "0", FCVAR_CLIENTDLL | FCVAR_RELEASE | FCVAR_ARCHIVE, "0 = LALT, 1 = LSHIFT, 2 = +reload" );

ConVar cl_freezecameffects_showholiday( side_registry(), "cl_freezecameffects_showholiday", "0", FCVAR_CLIENTDLL | FCVAR_RELEASE, "Happy holidays from the CS:GO team and Valve!" );

ConVar cl_camera_height_restriction_debug( side_registry(), "cl_camera_height_restriction_debug", "0", FCVAR_CHEAT | FCVAR_REPLICATED, "" );

// ---------------------------------------------------------------------------
// File-scope constants used by the second player TU.
// ---------------------------------------------------------------------------
inline constexpr auto FREEZECAM_LONGCAM_DIST = 320; // over this amount, the camera will zoom close on target

inline constexpr auto sv_magazine_drop_physics = 1;
inline constexpr auto sv_magazine_drop_time = 15;
inline constexpr auto sv_magazine_drop_debug = 0;

// ---------------------------------------------------------------------------
// Smoke grenade bookkeeping. g_SmokeGrenadeHandles is also reached from
// cs_playeranimstate.cpp and dummyproxy.cpp through their own extern
// declarations; the module symbol is unchanged by living in this partition.
// ---------------------------------------------------------------------------
std::vector< EHANDLE > g_SmokeGrenadeHandles;
std::vector< clientSmokeGrenadeRecord_t > g_SmokeGrenades;

// ---------------------------------------------------------------------------
// The trace filter used by both update-ID-target and targeted-weapon code: its
// full definition is needed by cs_player.cpp (weapon clipping) and by
// cs_player_update.cpp (ID target), so it lives here instead of in either.
// ---------------------------------------------------------------------------
class CTraceFilterOmitPlayers : public CTraceFilterSimple
{
public:
	CTraceFilterOmitPlayers( const IHandleEntity *passentity = nullptr, int collisionGroup = MASK_SHOT );

	bool ShouldHitEntity( IHandleEntity *pHandleEntity, int contentsMask )
	{
		CBaseEntity *pEntity = EntityFromEntityHandle( pHandleEntity );
		if ( !pEntity )
			return false;

		if ( pEntity->IsPlayer() )
			return false;

		// Honor BlockLOS - this lets us see through partially-broken doors, etc
		if ( !pEntity->BlocksLOS() )
			return false;

		return CTraceFilterSimple::ShouldHitEntity( pHandleEntity, contentsMask );
	}
};
