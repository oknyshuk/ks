// SPDX-License-Identifier: MIT
// Copyright (c) 2026 oknyshuk

module ks.server:gamesystem_kinds;

import std;
import ks.tier1.closed_set;
import :activitylist_ents;
import :animating;
import :basecombatcharacter_ents;
import :basecombatweapon_ents;
import :baseentity_ents;
import :baseflex_ents;
import :breakable;
import :brush;
import :coerciblevariant_ents;
import :combat_character;
import :cstrike15.basecsgrenade_ents;
import :cstrike15.cs_gamestats_ents;
import :cstrike15.gamerules;
import :cstrike15.nav;
import :cstrike15.player;
import :cstrike15.stats;
import :cstrike15.weapons;
import :doors_ents;
import :effects;
import :entity;
import :entity_core;
import :entity_handle;
import :entity_io;
import :entity_list;
import :env;
import :env_ents;
import :flex;
import :functors;
import :game_ents;
import :game_system;
import :gamerules;
import :gamerules_ents;
import :hltvdirector_ents;
import :logic;
import :nav;
import :ndebugoverlay_ents;
import :physics;
import :physics_2_ents;
import :physics_ents;
import :player;
import :playerlocaldata_ents;
import :props;
import :props_ents;
import :sceneentity_ents;
import :sendproxy_ents;
import :shared_defs;
import :sharedvar;
import :sound;
import :soundent_ents;
import :team_ents;
import :tempent;
import :triggers;
import :util_ents;
import :variant_ents;
import :vscript_glue;
import :weapon_info;

// The closed set of the server's game systems (IGameSystem). The constructor of each class sets
// IGameSystem::m_kind = GameSystemKinds::kind_of< T >; the former virtuals of the systems (and of the
// game rules, which are a game system) dispatch on it.
inline constexpr std::meta::info kGameSystems[] = {
	^^CAnchorList,
	^^CBaseGameStats_Driver,
	^^CBreakModelsPrecached,
	^^CCSEntitySpotting,
	^^CCSEventLog,
	^^CCSFunFactMgr,
	^^CCSGameRules,
	^^CCSGameStats,
	^^CCSHLTVDirector,
	^^CCSMLightManager,
	^^CCheckClient,
	^^CCleanupDefaultRelationShips,
	^^CColorCorrectionSystem,
	^^CCombatCharVisCache,
	^^CDataObjectAccessSystem,
	^^CDecalEmitterSystem,
	^^CDefaultResponseSystem,
	^^CDevShotSystem,
	^^CDirtySpatialPartitionEntityList,
	^^CEntityListSystem,
	^^CFlexSceneFileManager,
	^^CFogSystem,
	^^CGameStringPool,
	^^CGameTimescale,
	^^CGlobalEventLog,
	^^CGlobalState,
	^^CLagCompensationManager,
	^^CMemoryLog,
	^^CModelPrecacheSystem,
	^^CModelSoundsCacheSaver,
	^^CPhysicsHook,
	^^CPlayerVoiceListener,
	^^CPointTemplatePrecacher,
	^^CPostProcessSystem,
	^^CPrecacheOtherList,
	^^CPrecacheRegister,
	^^CPropData,
	^^CRagdollLRURetirement,
	^^CRemarkableEntityList,
	^^CResponseQueueManager,
	^^CScenePrecacheSystem,
	^^CSoundEnvelopeController,
	^^CSoundEmitterSystem,
	^^CSoundscapeSystem,
	^^CTemplatesHook,
	^^CTonemapSystem,
	^^CVScriptGameSystem,
	^^CVisibilityMonitor,
	^^CWeaponDatabase,
	^^CWeaponList,
};

using GameSystemKinds = ks::closed_set< ^^IGameSystem, kGameSystems >;

inline constexpr ks::closed_set_kinds kGameSystemKinds = ks::closed_set_kinds::make( ^^IGameSystem, kGameSystems );
using GameSystemKindIds = ks::kind_set< kGameSystemKinds >;
