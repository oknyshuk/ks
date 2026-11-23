// SPDX-License-Identifier: MIT
// Copyright (c) 2026 oknyshuk

module ks.client:gamesystem_kinds;

import std;
import ks.tier1.closed_set;
import :animating;
import :baseanimating;
import :baseanimatingoverlay;
import :basecombatweapon;
import :baseflex;
import :clientsideeffects;
import :cstrike15.fx;
import :cstrike15.gamerules;
import :cstrike15.player;
import :cstrike15.stats;
import :death;
import :detailobjectsystem;
import :dummyproxy;
import :entity_list;
import :env_lighting;
import :game;
import :game_system;
import :gamerules;
import :glow;
import :info;
import :modelrendersystem;
import :particlemgr_ents;
import :physics;
import :physicsprop;
import :precache;
import :props;
import :render;
import :smoke;
import :team;
import :voice;
import :weapon_info;

// The closed set of client game systems. IGameSystem's (and IGameSystemPerFrame's) former virtual methods
// dispatch over it; each class of the set sets m_kind to its own kind first thing in its constructor.
inline constexpr std::meta::info kGameSystems[] = {
	^^CAchievementMgr,
	^^CBaseAnimatingGameSystem,
	^^CBaseGameStats_Driver,
	^^CBulletWhizTimer,
	^^CCSClientGameStats,
	^^CCSCustomMaterialSwapManager,
	^^CCSGameRules,
	^^CCSGameplayHints,
	^^CCascadeLightManager,
	^^CClientLeafSystem,
	^^CClientShadowMgr,
	^^CClientThinkList,
	^^CColorCorrectionMgr,
	^^CCombatCharVisCache,
	^^CDataObjectAccessSystem,
	^^CDecalEmitterSystem,
	^^CDetailObjectSystem,
	^^CDirtySpatialPartitionEntityList,
	^^CEZParticleInit,
	^^CFlexSceneFileManager,
	^^CGameInstructor,
	^^CGameStringPool,
	^^CGameTimescale,
	^^CGlowOverlaySystem,
	^^CHolidayLightManager,
	^^CKeyValueSaver,
	^^CModelCombiner,
	^^CModelRenderSystem,
	^^CMultiplayRules,
	^^CMumbleSystem,
	^^CPerfVisualBenchmark,
	^^CPhysicsSystem,
	^^CPixelVisibilitySystem,
	^^CPlayerRankManager,
	^^CPrecacheRegister,
	^^CPrecipHack,
	^^CPropData,
	^^CRadioStatus,
	^^CRagdollLRURetirement,
	^^CSoftbodyProcess,
	^^CSoundEnvelopeController,
	^^CSoundEmitterSystem,
	^^CSoundscapeSystem,
	^^CSpatialEntityMgr,
	^^CVScriptGameSystem,
	^^CViewportClientSystem,
	^^CWeaponDatabase,
	^^CWeaponList,
};

using GameSystemKinds = ks::closed_set< ^^IGameSystem, kGameSystems >;

inline constexpr ks::closed_set_kinds kGameSystemKinds = ks::closed_set_kinds::make( ^^IGameSystem, kGameSystems );
using GameSystemKindIds = ks::kind_set< kGameSystemKinds >;
