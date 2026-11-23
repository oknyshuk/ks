#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

import std;
import ks.core.types;
import ks.platform;
import ks.tier1.fmtstr;
import ks.tier1.interfaces;


//=============================================================================
// HPE_BEGIN
// [sbodenbender] UI info to be serialized to profile
//=============================================================================

// [sbodenbender] This is not a good place for this; we can move this later
// for a better connection between gameui and client when we have time; for now, this works

// This class holds the UI screen information to be serialized to the profile
struct UIProfileInfo
{
	// keeping these public so the UI elements can have easy access
	// medals
	int						m_GameType;
	int						m_GameMode;
	int						m_Map;
	bool					m_IsPublic;			// false means a private game; true is public game
	int						m_BotDifficulty;

	// leaderboards
	int						m_LeaderboardType;
	int						m_LeaderboardMode;
	int						m_LeaderboardFilter;
};

//=============================================================================
// HPE_END
//=============================================================================

// flags for IAchievement::GetFlags

inline constexpr auto ACH_LISTEN_KILL_EVENTS = 0x0001;
inline constexpr auto ACH_LISTEN_MAP_EVENTS = 0x0002;
inline constexpr auto ACH_LISTEN_COMPONENT_EVENTS = 0x0004;
inline constexpr auto ACH_HAS_COMPONENTS = 0x0020;
inline constexpr auto ACH_SAVE_WITH_GAME = 0x0040;
inline constexpr auto ACH_SAVE_GLOBAL = 0x0080;
inline constexpr auto ACH_FILTER_ATTACKER_IS_PLAYER = 0x0100;
inline constexpr auto ACH_FILTER_VICTIM_IS_PLAYER_ENEMY = 0x0200;
inline constexpr auto ACH_FILTER_FULL_ROUND_ONLY = 0x0400;
inline constexpr auto ACH_FILTER_LOCAL_PLAYER_EVENTS = 0x0800; // Evaluate player-specific events only

inline constexpr auto ACH_LISTEN_PLAYER_KILL_ENEMY_EVENTS = ACH_LISTEN_KILL_EVENTS | ACH_FILTER_ATTACKER_IS_PLAYER | ACH_FILTER_VICTIM_IS_PLAYER_ENEMY;
inline constexpr auto ACH_LISTEN_KILL_ENEMY_EVENTS = ACH_LISTEN_KILL_EVENTS | ACH_FILTER_VICTIM_IS_PLAYER_ENEMY;

// Update this for changes in either abstract class in this file
inline constexpr const char *ACHIEVEMENTMGR_INTERFACE_VERSION = "ACHIEVEMENTMGR_INTERFACE_VERSION001";

#define ACHIEVEMENT_LOCALIZED_NAME_FROM_STR( name ) \
	( g_pLocalize->FindSafe( CFmtStr( "#%s_NAME", name ) ) )

#define ACHIEVEMENT_LOCALIZED_NAME( pAchievement ) \
	( ACHIEVEMENT_LOCALIZED_NAME_FROM_STR( pAchievement->GetName() ) )

#define ACHIEVEMENT_LOCALIZED_DESC_FROM_STR( name ) \
	( g_pLocalize->FindSafe( CFmtStr( "#%s_DESC", name ) ) )

#define ACHIEVEMENT_LOCALIZED_DESC( pAchievement ) \
	( ACHIEVEMENT_LOCALIZED_DESC_FROM_STR( pAchievement->GetName() ) )


// Special slot designations
inline constexpr int SINGLE_PLAYER_SLOT = 0;
