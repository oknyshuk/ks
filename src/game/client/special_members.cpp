// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

module;
#include <stdarg.h>
#include "bone_accessor.h"
#include "bone_setup.h"
#include "client_class.h"
#include "declare_class.h"
#include "dlight.h"
#include "icliententity.h"
#include "materialsystem/custommaterialowner.h"
#include "mathlib/softbody.h"
#include "model_types.h"
#include "mouthinfo.h"
#include "posedebugger.h"
#include "reflect_annotations.h"
#include "shaderapi/ishaderapi.h"
#include "soundinfo.h"
#include "tools/bonelist.h"
#include "utils/common/scriplib.h"
#include "vphysics/constraints.h"
#include "vscript/ivscript.h"
#include "client_thinklist.h"
#include "predictable_entity.h"
#include "reflect_predmap.h"
#include "reflect_recvtable.h"
#include "vscript_game.h"
#include "networkvar.h"
#include "vphysics_interface.h"
module ks.client;

import std;
import std.compat;
import ks.core.basetypes;
import ks.core.dbg;
import ks.core.numeric;
import ks.core.platform;
import ks.core.scratcharena;
import ks.core.threadtools;
import ks.core.types;
import ks.core.vprof;
import ks.math.aabb;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.ssemath;
import ks.math.transform;
import ks.math.vector;
import ks.math.vector2d;
import ks.math.vmatrix;
import ks.platform;
import ks.tier1.convar;
import ks.tier1.iconvar;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import ks.tier1.interpolatedvar;
import ks.tier1.keyvalues;
import ks.tier1.reflect_wirevar;
import ks.tier1.registry;
import ks.tier1.strtools;
import ks.tier1.tracked_ref;
import ks.tier1.vector_ops;
import ks.vstdlib.jobthread;
import ks.game.ai_activity;
import ks.game.shareddefs;
import ks.game.gamemovement;
import ks.game.mapentities_shared;
import ks.tier1.rangecheckedvar;
import :NextBot.NextBot;
import :achievementmgr;
import :achievements_and_stats_interface;
import :animating;
import :baseanimating;
import :baseanimatingoverlay;
import :basecombatweapon;
import :baseflex;
import :basetempentity;
import :brush;
import :clientmode;
import :clientmode_kinds;
import :clientshadowmgr;
import :clientsideeffects;
import :combat_character;
import :core_types;
import :cs_player_state;
import :cstrike15.Effects.chicken;
import :cstrike15.Effects.clientinferno;
import :cstrike15.RocketUI.rkconsole;
import :cstrike15.VGUI.counterstrikeviewport;
import :cstrike15.bot.bot;
import :cstrike15.buy_presets.buy;
import :cstrike15.cs_ammodef;
import :cstrike15.cs_gamestats;
import :cstrike15.cs_player_2;
import :cstrike15.cs_player_ents;
import :cstrike15.cs_player_shared;
import :cstrike15.cs_team;
import :cstrike15.cs_view_scene;
import :cstrike15.fx;
import :cstrike15.gamerules;
import :cstrike15.gameui.bonusmapsdatabase;
import :cstrike15.hud;
import :cstrike15.player;
import :cstrike15.stats;
import :cstrike15.weapon_guns;
import :cstrike15.weapon_misc;
import :cstrike15.weapons;
import :death;
import :detailobjectsystem;
import :dummyproxy;
import :econ.econ_item_schema_minimal;
import :effects;
import :entity;
import :entity_core;
import :entity_handle;
import :entity_kinds;
import :entity_list;
import :entitydatainstantiator;
import :env;
import :env_lighting;
import :eventlist;
import :flex;
import :func;
import :game;
import :game_controls.baseviewport;
import :game_system;
import :gamerules;
import :gamesystem_kinds;
import :gamevars_shared;
import :glow;
import :hud;
import :hud_core;
import :hud_kinds;
import :info;
import :material_proxy_kinds;
import :modelrendersystem;
import :particle;
import :particle_effect_kinds;
import :particlemgr_ents;
import :particles;
import :physics;
import :physicsprop;
import :player;
import :precache;
import :precache_ents;
import :props;
import :ragdoll;
import :reflect_fields;
import :render;
import :shared_defs;
import :smoke;
import :sprite;
import :te;
import :te_2;
import :team;
import :tempent_kinds;
import :triggers;
import :viewpostprocess;
import :voice;
import :vscript_glue;
import :weapon_info;

// gcc ice (GCC 17, -freflection -fmodules-ts). Three crashes shape this file and the classes in it.
//  1. module.cc assert_definition: an implicit special member of a class with `{ this }` net-var members
//     is read lazily from the module while a template in another partition is instantiated
//     (CreateEntityOfType< T >, a `new T` in a factory). Fix: declare the constructor and destructor in
//     the class and define them `= default` here, in one unit.
//  2. decl2.cc import_export_decl: reflection (members_of, nonstatic_data_members_of) marks every member
//     function used. A destructor without `noexcept` gets its exception specification deduced from all
//     bases and members, which lazily loads a function definition from a module and trips the assert.
//     Fix: declare every destructor `noexcept` and say so in the in-class declaration.
//  3. The same walk deduces the implicit copy operations. CBaseEntity deletes its copy operations, and a
//     class that is value-initialized from a template (CHandleTest, CFish) declares them `= delete` too.
// A new entity class that is created through a template needs none of this unless the build ICEs; then add
// its constructor and destructor here.

CBaseCSGrenade::~CBaseCSGrenade() noexcept = default;
CBeam::~CBeam() noexcept = default;
CMolotovProjectile::CMolotovProjectile() = default;
CMolotovProjectile::~CMolotovProjectile() noexcept = default;
CPhysBoxMultiplayer::CPhysBoxMultiplayer() = default;
CPhysBoxMultiplayer::~CPhysBoxMultiplayer() noexcept = default;
CPhysicsPropMultiplayer::CPhysicsPropMultiplayer() = default;
CPhysicsPropMultiplayer::~CPhysicsPropMultiplayer() noexcept = default;
CPlayerState::CPlayerState() = default;
CServerRagdoll::~CServerRagdoll() noexcept = default;
CSpriteTrail::~CSpriteTrail() noexcept = default;
CTEPlayerAnimEvent::CTEPlayerAnimEvent() = default;
CTEPlayerAnimEvent::~CTEPlayerAnimEvent() noexcept = default;
CTimeline::~CTimeline() noexcept = default;
CWeaponBaseItem::~CWeaponBaseItem() noexcept = default;
CWeaponCSBaseGun::~CWeaponCSBaseGun() noexcept = default;
CWeaponM3::~CWeaponM3() noexcept = default;
CWeaponNOVA::~CWeaponNOVA() noexcept = default;
CWeaponSawedoff::~CWeaponSawedoff() noexcept = default;
CWeaponXM1014::~CWeaponXM1014() noexcept = default;
CountdownTimer::CountdownTimer() = default;
CountdownTimer::~CountdownTimer() noexcept = default;
EntityParticleTrailInfo_t::~EntityParticleTrailInfo_t() noexcept = default;
IntervalTimer::IntervalTimer() = default;
IntervalTimer::~IntervalTimer() noexcept = default;
audioparams_t::audioparams_t() = default;
audioparams_t::~audioparams_t() noexcept = default;
fogparams_t::fogparams_t() = default;
fogparams_t::~fogparams_t() noexcept = default;
fogplayerparams_t::~fogplayerparams_t() noexcept = default;
sky3dparams_t::sky3dparams_t() = default;
sky3dparams_t::~sky3dparams_t() noexcept = default;
CBaseAnimatingOverlay::~CBaseAnimatingOverlay() noexcept = default;

// Base and member classes of the entity hierarchy that reflection (members_of) walks: /tmp/sf/special2_c.py.
CAddonModel::CAddonModel() = default;
CAddonModel::~CAddonModel() noexcept = default;
CBaseButton::~CBaseButton() noexcept = default;
CBaseToggle::CBaseToggle() = default;
CBaseToggle::~CBaseToggle() noexcept = default;
CBaseTrigger::CBaseTrigger() = default;
CBaseTrigger::~CBaseTrigger() noexcept = default;
CBaseVPhysicsTrigger::CBaseVPhysicsTrigger() = default;
CBaseVPhysicsTrigger::~CBaseVPhysicsTrigger() noexcept = default;
CBoneFollower::~CBoneFollower() noexcept = default;
CBreakableProp::~CBreakableProp() noexcept = default;
CBulletHitModel::CBulletHitModel() = default;
CBulletHitModel::~CBulletHitModel() noexcept = default;
CClientRagdoll::~CClientRagdoll() noexcept = default;
CDecoyProjectile::CDecoyProjectile() = default;
CDecoyProjectile::~CDecoyProjectile() noexcept = default;
CDynamicLight::~CDynamicLight() noexcept = default;
CEntityFreezing::CEntityFreezing() = default;
CEntityFreezing::~CEntityFreezing() noexcept = default;
CEnvParticleScript::~CEnvParticleScript() noexcept = default;
CEnvScreenEffect::CEnvScreenEffect() = default;
CEnvScreenEffect::~CEnvScreenEffect() noexcept = default;
CEnvScreenOverlay::CEnvScreenOverlay() = default;
CEnvScreenOverlay::~CEnvScreenOverlay() noexcept = default;
CEnvTonemapController::~CEnvTonemapController() noexcept = default;
CEnvWind::~CEnvWind() noexcept = default;
CFireFromAboveSprite::CFireFromAboveSprite() = default;
CFireFromAboveSprite::~CFireFromAboveSprite() noexcept = default;
CFireSprite::CFireSprite() = default;
CFireSprite::~CFireSprite() noexcept = default;
CFish::CFish() = default;
CFish::~CFish() noexcept = default;
CFogController::~CFogController() noexcept = default;
CFuncAreaPortalWindow::CFuncAreaPortalWindow() = default;
CFuncAreaPortalWindow::~CFuncAreaPortalWindow() noexcept = default;
CFuncBrush::CFuncBrush() = default;
CFuncBrush::~CFuncBrush() noexcept = default;
CFuncConveyor::~CFuncConveyor() noexcept = default;
CFuncMoveLinear::~CFuncMoveLinear() noexcept = default;
CFuncOccluder::CFuncOccluder() = default;
CFuncOccluder::~CFuncOccluder() noexcept = default;
CFuncRotating::~CFuncRotating() noexcept = default;
CFuncTrackTrain::CFuncTrackTrain() = default;
CFuncTrackTrain::~CFuncTrackTrain() noexcept = default;
CFunc_LOD::~CFunc_LOD() noexcept = default;
CHairball::~CHairball() noexcept = default;
CHandleTest::~CHandleTest() noexcept = default;
CHostageCarriableProp::~CHostageCarriableProp() noexcept = default;
CInfoLadderDismount::CInfoLadderDismount() = default;
CInfoLadderDismount::~CInfoLadderDismount() noexcept = default;
CInfoOverlayAccessor::~CInfoOverlayAccessor() noexcept = default;
CLightGlow::~CLightGlow() noexcept = default;
CLocalTempEntity::~CLocalTempEntity() noexcept = default;
CMaterialModifyControl::~CMaterialModifyControl() noexcept = default;
CPlasmaSprite::CPlasmaSprite() = default;
CPlasmaSprite::~CPlasmaSprite() noexcept = default;
CPlayerFootContactShadow::CPlayerFootContactShadow() = default;
CPlayerFootContactShadow::~CPlayerFootContactShadow() noexcept = default;
CPlayerLocalData::~CPlayerLocalData() noexcept = default;
CPoseController::CPoseController() = default;
CPoseController::~CPoseController() noexcept = default;
CProp_Hallucination::CProp_Hallucination() = default;
CProp_Hallucination::~CProp_Hallucination() noexcept = default;
CQuadraticBeam::CQuadraticBeam() = default;
CQuadraticBeam::~CQuadraticBeam() noexcept = default;
CRagdollManager::~CRagdollManager() noexcept = default;
CSensorGrenadeProjectile::CSensorGrenadeProjectile() = default;
CSensorGrenadeProjectile::~CSensorGrenadeProjectile() noexcept = default;
CServerRagdollAttached::~CServerRagdollAttached() noexcept = default;
CShadowControl::CShadowControl() = default;
CShadowControl::~CShadowControl() noexcept = default;
CSpatialEntity::CSpatialEntity() = default;
CSpatialEntity::~CSpatialEntity() noexcept = default;
CSpotlightEnd::~CSpotlightEnd() noexcept = default;
CSpriteOriented::CSpriteOriented() = default;
CSpriteOriented::~CSpriteOriented() noexcept = default;
CStartOfRoundAudioPlayback::~CStartOfRoundAudioPlayback() noexcept = default;
CSunGlowOverlay::~CSunGlowOverlay() noexcept = default;
CSunlightShadowControl::CSunlightShadowControl() = default;
CTesla::~CTesla() noexcept = default;
CUserMessageBinder::CUserMessageBinder() = default;
CUserMessageBinder::~CUserMessageBinder() noexcept = default;
CViewmodelAttachmentModel::CViewmodelAttachmentModel() = default;
CViewmodelAttachmentModel::~CViewmodelAttachmentModel() noexcept = default;
CWaterBullet::CWaterBullet() = default;
CWaterBullet::~CWaterBullet() noexcept = default;
CWaterLODControl::CWaterLODControl() = default;
CWaterLODControl::~CWaterLODControl() noexcept = default;
SlideMaterialList_t::SlideMaterialList_t() = default;
SlideMaterialList_t::~SlideMaterialList_t() noexcept = default;
VarMapping_t::~VarMapping_t() noexcept = default;

// Classes the server also gives out-of-line special members (/tmp/sf/cmpsm.py).
CAnimationLayer::~CAnimationLayer() noexcept = default;
CEnvAmbientLight::CEnvAmbientLight() = default;
CEnvAmbientLight::~CEnvAmbientLight() noexcept = default;
CTEParticleSystem::~CTEParticleSystem() noexcept = default;

// Every entity leaf (kClientEntities), NewEntity target and their bases: user-declared ctor and dtor (/tmp/sf/special3_c.py).
CCSGameRulesProxy::CCSGameRulesProxy() = default;
CCSGameRulesProxy::~CCSGameRulesProxy() noexcept = default;
CDEagle::~CDEagle() noexcept = default;
CDecoyGrenade::~CDecoyGrenade() noexcept = default;
CDefaultPlayerPickupVPhysics::CDefaultPlayerPickupVPhysics() = default;
CDefaultPlayerPickupVPhysics::~CDefaultPlayerPickupVPhysics() noexcept = default;
CFireCrackerBlast::CFireCrackerBlast() = default;
CFireCrackerBlast::~CFireCrackerBlast() noexcept = default;
CFlashbang::~CFlashbang() noexcept = default;
CHEGrenade::~CHEGrenade() noexcept = default;
CIncendiaryGrenade::~CIncendiaryGrenade() noexcept = default;
CItem_Healthshot::~CItem_Healthshot() noexcept = default;
CKnife::~CKnife() noexcept = default;
CKnifeGG::CKnifeGG() = default;
CKnifeGG::~CKnifeGG() noexcept = default;
CMolotovGrenade::~CMolotovGrenade() noexcept = default;
CPlayerAddonModel::CPlayerAddonModel() = default;
CPlayerAddonModel::~CPlayerAddonModel() noexcept = default;
CPropDoorRotating::CPropDoorRotating() = default;
CPropDoorRotating::~CPropDoorRotating() noexcept = default;
CSensorGrenade::~CSensorGrenade() noexcept = default;
CSmokeGrenade::~CSmokeGrenade() noexcept = default;
CSpriteRenderer::CSpriteRenderer() = default;
CSpriteRenderer::~CSpriteRenderer() noexcept = default;
CWeaponElite::~CWeaponElite() noexcept = default;
CWeaponSG552::~CWeaponSG552() noexcept = default;
CWeaponTaser::~CWeaponTaser() noexcept = default;
IBreakableWithPropData::IBreakableWithPropData() = default;
IBreakableWithPropData::~IBreakableWithPropData() noexcept = default;
ICSPlayerAnimStateHelpers::ICSPlayerAnimStateHelpers() = default;
ICSPlayerAnimStateHelpers::~ICSPlayerAnimStateHelpers() noexcept = default;
IHasOwner::IHasOwner() = default;
IHasOwner::~IHasOwner() noexcept = default;
IMultiplayerPhysics::IMultiplayerPhysics() = default;
IMultiplayerPhysics::~IMultiplayerPhysics() noexcept = default;
IParticleEffect::IParticleEffect() = default;
IPlayerPickupVPhysics::IPlayerPickupVPhysics() = default;
IPlayerPickupVPhysics::~IPlayerPickupVPhysics() noexcept = default;
IPrototypeAppEffect::IPrototypeAppEffect() = default;
