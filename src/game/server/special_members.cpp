// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation
// Copyright (c) Valve Corporation

module;
#include "eiface.h"
#include "networkvar.h"
#include "responserules/response_types.h"
#include "studio.h"
#include "vphysics_interface.h"
#include "ai_criteria.h"
#include "util.h"
#include "declare_class.h"
#include "edict.h"
#include "igameevents.h"
#include "tier2/tier2_logging.h"
module ks.server;

import std;
import std.compat;
import ks.core.basetypes;
import ks.core.random;
import ks.core.wchartypes;
import ks.game.in_buttons;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.ssemath;
import ks.math.vector;
import ks.platform;
import ks.tier1.exprevaluator;
import ks.tier1.generichash;
import ks.tier1.interfaces;
import ks.tier1.reflect_wirevar;
import ks.game.shareddefs;
import ks.game.gamemovement;
import ks.game.mapentities_shared;
import ks.core.vprof;
import ks.core.dbg;
import ks.core.platform;
import ks.tier1.convar;
import ks.tier1.keyvalues;
import ks.tier1.strtools;
import :activitylist_ents;
import :animating;
import :baseanimating_ents;
import :basecombatcharacter_ents;
import :basecombatweapon_ents;
import :baseentity_ents;
import :baseentity_shared_ents;
import :baseflex_ents;
import :basetempentity_ents;
import :breakable;
import :brush;
import :buttons_ents;
import :coerciblevariant_ents;
import :combat_character;
import :core_types;
import :cs_player_state;
import :cstrike15.Effects.chicken;
import :cstrike15.basecsgrenade_ents;
import :cstrike15.bot.bot;
import :cstrike15.bot.cs_bot;
import :cstrike15.cs_gamerules_ents;
import :cstrike15.cs_gamestats_ents;
import :cstrike15.cs_player_2_ents;
import :cstrike15.cs_player_ents;
import :cstrike15.decoy_ents;
import :cstrike15.gamerules;
import :cstrike15.hostage.cs_simple_hostage;
import :cstrike15.nav;
import :cstrike15.player;
import :cstrike15.point_ents;
import :cstrike15.stats;
import :cstrike15.weapon_3_ents;
import :cstrike15.weapon_guns_ents;
import :cstrike15.weapon_misc_ents;
import :cstrike15.weapons;
import :doors_ents;
import :econ.econ_item_schema_minimal;
import :effects;
import :entity;
import :entity_core;
import :entity_handle;
import :entity_io;
import :entity_kinds;
import :entity_list;
import :env;
import :env_ents;
import :envmicrophone_ents;
import :flex;
import :fogvolume_ents;
import :func_ents;
import :functors;
import :game_ents;
import :game_system;
import :gamerules;
import :gamerules_ents;
import :gamesystem_kinds;
import :hltvdirector_ents;
import :improv_kinds;
import :logic;
import :logicrelay_ents;
import :movie_ents;
import :nav;
import :nav_2_ents;
import :nav_ents;
import :nav_obstacle_kinds;
import :ndebugoverlay_ents;
import :phys_objects;
import :physics;
import :physics_2_ents;
import :physics_ents;
import :physobj_ents;
import :player;
import :player_ents;
import :playerlocaldata_ents;
import :props;
import :props_ents;
import :props_shared_ents;
import :pushaway_kinds;
import :querycache_ents;
import :reflect_fields;
import :sceneentity_ents;
import :sendproxy_ents;
import :shared_defs;
import :sharedvar;
import :sound;
import :soundent_ents;
import :subs_ents;
import :te_ents;
import :team_ents;
import :tempent;
import :tempent_kinds;
import :trains_ents;
import :triggers;
import :triggers_ents;
import :util_ents;
import :variant_ents;
import :vscript_glue;
import :weapon_info;
import :world_ents;

// gcc ice: module.cc assert_definition. An implicit special member of a class with `{ this }` net-var
// members is read lazily from the module while a template in another partition is instantiated
// (CreateEntityOfType< T >). Declare the constructor and destructor in the class and define them
// `= default` here, in one unit. The client has two more rules of the same family: see
// client/special_members.cpp. If a new class makes the build ICE, add its members here.

CAnimationLayer::~CAnimationLayer() = default;
CBaseCSGrenade::~CBaseCSGrenade() = default;
CBaseDoor::CBaseDoor() = default;
CBaseDoor::~CBaseDoor() = default;
CBaseToggle::~CBaseToggle() = default;
CBaseVPhysicsTrigger::CBaseVPhysicsTrigger() = default;
CBaseVPhysicsTrigger::~CBaseVPhysicsTrigger() = default;
CBeam::~CBeam() = default;
CBlackMarketElement::~CBlackMarketElement() = default;
CBoneFollower::CBoneFollower() = default;
CBoneFollower::~CBoneFollower() = default;
CBreakableSurface::CBreakableSurface() = default;
CBreakableSurface::~CBreakableSurface() = default;
CCSPlayerResource::~CCSPlayerResource() = default;
CCSRagdoll::CCSRagdoll() = default;
CCSRagdoll::~CCSRagdoll() = default;
CColorCorrection::~CColorCorrection() = default;
CDynamicLight::CDynamicLight() = default;
CEmbers::CEmbers() = default;
CEntityFlame::~CEntityFlame() = default;
CEntityFreezing::CEntityFreezing() = default;
CEntityFreezing::~CEntityFreezing() = default;
CEntityParticleTrail::CEntityParticleTrail() = default;
CEntityParticleTrail::~CEntityParticleTrail() = default;
CEnvAmbientLight::CEnvAmbientLight() = default;
CEnvAmbientLight::~CEnvAmbientLight() = default;
CEnvDOFController::CEnvDOFController() = default;
CEnvDOFController::~CEnvDOFController() = default;
CEnvProjectedTexture::~CEnvProjectedTexture() = default;
CEnvQuadraticBeam::CEnvQuadraticBeam() = default;
CEnvQuadraticBeam::~CEnvQuadraticBeam() = default;
CFireTrail::CFireTrail() = default;
CFireTrail::~CFireTrail() = default;
CFootstepControl::CFootstepControl() = default;
CFuncMoveLinear::CFuncMoveLinear() = default;
CFuncMoveLinear::~CFuncMoveLinear() = default;
CInfoOverlayAccessor::CInfoOverlayAccessor() = default;
CMolotovProjectile::CMolotovProjectile() = default;
CMolotovProjectile::~CMolotovProjectile() = default;
CParticleFire::~CParticleFire() = default;
CParticlePerformanceMonitor::CParticlePerformanceMonitor() = default;
CParticleSystem::~CParticleSystem() = default;
CPhysBoxMultiplayer::CPhysBoxMultiplayer() = default;
CPlayerLocalData::~CPlayerLocalData() = default;
CPlayerResource::CPlayerResource() = default;
CPlayerResource::~CPlayerResource() = default;
CPlayerState::CPlayerState() = default;
CPlayerState::~CPlayerState() = default;
CPoseController::CPoseController() = default;
CPoseController::~CPoseController() = default;
CSlideshowDisplay::CSlideshowDisplay() = default;
CSmokeGrenadeProjectile::CSmokeGrenadeProjectile() = default;
CSmokeGrenadeProjectile::~CSmokeGrenadeProjectile() = default;
CSmokeStackLightInfo::CSmokeStackLightInfo() = default;
CSmokeStackLightInfo::~CSmokeStackLightInfo() = default;
CSpatialEntity::~CSpatialEntity() = default;
CSpotlightEnd::CSpotlightEnd() = default;
CSpotlightEnd::~CSpotlightEnd() = default;
CSpriteTrail::~CSpriteTrail() = default;
CStatueProp::~CStatueProp() = default;
CSteamJet::~CSteamJet() = default;
CTEParticleSystem::~CTEParticleSystem() = default;
CTEPlayerAnimEvent::~CTEPlayerAnimEvent() = default;
CTEShatterSurface::~CTEShatterSurface() = default;
CTesla::~CTesla() = default;
CTimeline::~CTimeline() = default;
CTriggerSoundOperator::CTriggerSoundOperator() = default;
CVoteController::CVoteController() = default;
CWeaponBaseItem::~CWeaponBaseItem() = default;
CWeaponCSBaseGun::~CWeaponCSBaseGun() = default;
CountdownTimer::CountdownTimer() = default;
CountdownTimer::~CountdownTimer() = default;
DustTrail::~DustTrail() = default;
EntityParticleTrailInfo_t::~EntityParticleTrailInfo_t() = default;
IntervalTimer::IntervalTimer() = default;
IntervalTimer::~IntervalTimer() = default;
RocketTrail::~RocketTrail() = default;
SmokeTrail::~SmokeTrail() = default;
SporeExplosion::~SporeExplosion() = default;
SporeTrail::~SporeTrail() = default;
audioparams_t::audioparams_t() = default;
audioparams_t::~audioparams_t() = default;
fogparams_t::fogparams_t() = default;
fogparams_t::~fogparams_t() = default;
sky3dparams_t::sky3dparams_t() = default;
sky3dparams_t::~sky3dparams_t() = default;
