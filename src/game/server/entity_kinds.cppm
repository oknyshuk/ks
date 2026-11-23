// SPDX-License-Identifier: MIT
// Copyright (c) 2026 oknyshuk

module;
#include "entity_mixins.h"
#include "tier2/tier2_logging.h"

module ks.server:entity_kinds;

import std;
import ks.tier1.closed_set;
import :animating;
import :basetempentity_ents;
import :breakable;
import :brush;
import :buttons_ents;
import :coerciblevariant_ents;
import :combat_character;
import :core_types;
import :cs_player_state;
import :cstrike15.Effects.chicken;
import :cstrike15.bot.cs_bot;
import :cstrike15.cs_gamerules_ents;
import :cstrike15.cs_gamestats_ents;
import :cstrike15.cs_player_2_ents;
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
import :effects;
import :entity;
import :entity_core;
import :entity_handle;
import :entity_io;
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
import :hltvdirector_ents;
import :logic;
import :logicrelay_ents;
import :movie_ents;
import :nav;
import :nav_ents;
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
import :trains_ents;
import :triggers;
import :triggers_ents;
import :variant_ents;
import :vscript_glue;
import :weapon_info;
import :world_ents;

// The closed set of server entity classes: every class an entity can be made as (a LINK_ENTITY_TO_CLASS or
// CREATE_UNSAVED_ENTITY class). The classes between them and CBaseEntity are found by ks::closed_set.
// The factories give an entity EntityKinds::kind_of< T > (CBaseEntity::m_kind), the former virtuals of
// the entity classes dispatch on it, and entity_cast replaces dynamic_cast on entities.
inline constexpr std::meta::info kServerEntities[] = {
	^^CBaseEntity,
	^^CBaseFlex,
	^^CCSPlayer,
	^^CCSBot,
	^^CHostage,
	^^CPhysicsCannister,
	^^CGenericFlexCycler,
	^^CBaseWeaponWorldModel,
	^^CCSRagdoll,
	^^CWeaponCSBase,
	^^CBaseCSGrenade,
	^^CDecoyGrenade,
	^^CFlashbang,
	^^CHEGrenade,
	^^CMolotovGrenade,
	^^CIncendiaryGrenade,
	^^CSensorGrenade,
	^^CSmokeGrenade,
	^^CC4,
	^^CKnife,
	^^CKnifeGG,
	^^CItem_Healthshot,
	^^CWeaponCSBaseGun,
	^^CAK47,
	^^CDEagle,
	^^CSCAR17,
	^^CWeaponAWP,
	^^CWeaponAug,
	^^CWeaponBizon,
	^^CWeaponElite,
	^^CWeaponFamas,
	^^CWeaponFiveSeven,
	^^CWeaponG3SG1,
	^^CWeaponGalil,
	^^CWeaponGalilAR,
	^^CWeaponGlock,
	^^CWeaponHKP2000,
	^^CWeaponM249,
	^^CWeaponM4A1,
	^^CWeaponMAC10,
	^^CWeaponMP5Navy,
	^^CWeaponMP7,
	^^CWeaponMP9,
	^^CWeaponMag7,
	^^CWeaponNegev,
	^^CWeaponP228,
	^^CWeaponP250,
	^^CWeaponP90,
	^^CWeaponSCAR20,
	^^CWeaponSG550,
	^^CWeaponSG552,
	^^CWeaponSG556,
	^^CWeaponSSG08,
	^^CWeaponScout,
	^^CWeaponTMP,
	^^CWeaponTaser,
	^^CWeaponTec9,
	^^CWeaponUMP45,
	^^CWeaponUSP,
	^^CWeaponM3,
	^^CWeaponNOVA,
	^^CWeaponSawedoff,
	^^CWeaponXM1014,
	^^CBaseGrenade,
	^^CDecoyProjectile,
	^^CFlashbangProjectile,
	^^CHEGrenadeProjectile,
	^^CMolotovProjectile,
	^^CSensorGrenadeProjectile,
	^^CSmokeGrenadeProjectile,
	^^CBaseProjectile,
	^^CDynamicProp,
	^^CPropDoorRotatingBreakable,
	^^CChicken,
	^^CCoopBonusCoin,
	^^COrnamentProp,
	^^CPhysicsProp,
	^^CCSPropExplodingBarrel,
	^^CPhysSphere,
	^^CPhysicsPropMultiplayer,
	^^CPhysicsPropRespawnable,
	^^CStatueProp,
	^^CSimplePhysicsProp,
	^^CBaseViewModel,
	^^CPredictedViewModel,
	^^CEnvEffectsScript,
	^^CEnvParticleScript,
	^^CFish,
	^^CGib,
	^^CHostageCarriableProp,
	^^CItemAmmo338MAG,
	^^CItemAmmo357SIG,
	^^CItemAmmo357SIG_MIN,
	^^CItemAmmo357SIG_P250,
	^^CItemAmmo357SIG_SMALL,
	^^CItemAmmo45ACP,
	^^CItemAmmo50AE,
	^^CItemAmmo556MM,
	^^CItemAmmo556MM_BOX,
	^^CItemAmmo556MM_SMALL,
	^^CItemAmmo57MM,
	^^CItemAmmo762MM,
	^^CItemAmmo9MM,
	^^CItemAmmoBuckshot,
	^^CItemAssaultSuit,
	^^CItemHeavyAssaultSuit,
	^^CItemDefuser,
	^^CItemKevlar,
	^^CItemNvgs,
	^^CItemSoda,
	^^CPhysMagnet,
	^^CPlantedC4,
	^^CPlantedC4Training,
	^^CProp_Hallucination,
	^^CRagGib,
	^^CRagdollProp,
	^^CRagdollPropAttached,
	^^CWaterBullet,
	^^CWindowPane,
	^^CWorldItem,
	^^CFireSmoke,
	^^CPlasma,
	^^CEntityParticleTrail,
	^^CFireTrail,
	^^CFuncSmokeVolume,
	^^CParticleFire,
	^^CSmokeStack,
	^^CSteamJet,
	^^DustTrail,
	^^MovieExplosion,
	^^ParticleSmokeGrenade,
	^^RocketTrail,
	^^SmokeTrail,
	^^SporeExplosion,
	^^SporeTrail,
	^^CBaseButton,
	^^CRotButton,
	^^CMomentaryRotButton,
	^^CBaseDoor,
	^^CRotDoor,
	^^CFuncPlat,
	^^CFuncPlatRot,
	^^CFuncTrackChange,
	^^CFuncTrackAuto,
	^^CFuncTrain,
	^^CBaseTrigger,
	^^CBombTarget,
	^^CBuyZone,
	^^CChangeLevel,
	^^CColorCorrectionVolume,
	^^CFogTrigger,
	^^CFootstepControl,
	^^CHostageRescueZone,
	^^CNoDefuseArea,
	^^CServerRagdollTrigger,
	^^CTonemapTrigger,
	^^CTriggerAutoCrouch,
	^^CTriggerBombReset,
	^^CTriggerCDAudio,
	^^CTriggerCallback,
	^^CTriggerGravity,
	^^CTriggerHurt,
	^^CTriggerMultiple,
	^^CTriggerHierarchy,
	^^CTriggerImpact,
	^^CTriggerOnce,
	^^CTriggerLook,
	^^CTriggerPlayerMovement,
	^^CTriggerProximity,
	^^CTriggerPush,
	^^CTriggerRemove,
	^^CTriggerSave,
	^^CTriggerSoftBarrier,
	^^CTriggerSoundOperator,
	^^CTriggerSoundscape,
	^^CTriggerTeleport,
	^^CTriggerToggleSave,
	^^CFuncMoveLinear,
	^^CGunTarget,
	^^CTriggerVPhysicsMotion,
	^^CTriggerWind,
	^^CBeam,
	^^CEnvBeam,
	^^CEnvLaser,
	^^CBeamSpotlight,
	^^CBoneFollower,
	^^CBreakable,
	^^CBreakableSurface,
	^^CPhysBox,
	^^CPhysBoxMultiplayer,
	^^CPushable,
	^^CBubbling,
	^^CCascadeLight,
	^^CColorCorrection,
	^^CDebugHistory,
	^^CDynamicLight,
	^^CEmbers,
	^^CEnableMotionFixup,
	^^CEntityBlocker,
	^^CEntityDissolve,
	^^CEntityFlame,
	^^CEntityFreezing,
	^^CEnvBeverage,
	^^CEnvDetailController,
	^^CEnvEntityIgniter,
	^^CEnvFireSensor,
	^^CEnvFireSource,
	^^CEnvFunnel,
	^^CEnvWind,
	^^CFEPlayerDecal,
	^^CFire,
	^^CFishPool,
	^^CFogController,
	^^CAreaPortal,
	^^CFuncAreaPortalWindow,
	^^CFuncBrush,
	^^CFuncBlockDMSpawns,
	^^CFuncReflectiveGlass,
	^^CFuncIllusionary,
	^^CFuncInstanceIoProxy,
	^^CFuncLadder,
	^^CFuncLadderEndPoint,
	^^CFuncNavBlocker,
	^^CFuncNavObstruction,
	^^CFuncOccluder,
	^^CFuncRotating,
	^^CFuncTrackTrain,
	^^CFuncTankTrain,
	^^CFuncTrainControls,
	^^CFuncVPhysicsClip,
	^^CFuncVehicleClip,
	^^CFuncWall,
	^^CFuncConveyor,
	^^CFuncWallToggle,
	^^CFunc_DustCloud,
	^^CFunc_DustMotes,
	^^CFunc_LOD,
	^^CGameGibManager,
	^^CCSGameRulesProxy,
	^^CGameUI,
	^^CGameWeaponManager,
	^^CGibShooter,
	^^CEnvShooter,
	^^CRotorWashShooter,
	^^CHandleDummy,
	^^CHandleTest,
	^^CInferno,
	^^CFireCrackerBlast,
	^^CInfoLadderDismount,
	^^CInfoViewParameters,
	^^CLightGlow,
	^^CLogicAuto,
	^^CMaterialModifyControl,
	^^CTriggerCameraMultiplayer,
	^^CMovieDisplay,
	^^CNullEntity,
	^^CParticleSystem,
	^^CPhysicsSpring,
	^^CPhysicsWire,
	^^CPlatTrigger,
	^^CPlayerResource,
	^^CCSPlayerResource,
	^^CPointCamera,
	^^CPointDevShotCamera,
	^^CPointEntity,
	^^CAISound,
	^^CAmbientGeneric,
	^^CBaseDMStart,
	^^CBlood,
	^^CBloodSplat,
	^^CConstraintAnchor,
	^^CCredits,
	^^CDecal,
	^^CEnvDOFController,
	^^CEnvDustPuff,
	^^CEnvEntityMaker,
	^^CEnvExplosion,
	^^CEnvGunfire,
	^^CEnvHudHint,
	^^CEnvInstructorHint,
	^^CEnvMicrophone,
	^^CEnvMuzzleFlash,
	^^CEnvPlayerSurfaceTrigger,
	^^CEnvProjectedTexture,
	^^CEnvQuadraticBeam,
	^^CEnvScreenEffect,
	^^CEnvScreenOverlay,
	^^CEnvShake,
	^^CEnvSpark,
	^^CEnvSplash,
	^^CEnvTilt,
	^^CEnvTonemapController,
	^^CEnvTracer,
	^^CEnvViewPunch,
	^^CEnvZoom,
	^^CInfoGameEventProxy,
	^^CInfoInstructorHintBombTargetA,
	^^CInfoInstructorHintBombTargetB,
	^^CInfoInstructorHintHostageRescueZone,
	^^CInfoInstructorHintTarget,
	^^CInfoIntermission,
	^^CInfoMassCenter,
	^^CInfoOverlayAccessor,
	^^CInfoRemarkable,
	^^CInfoTarget,
	^^CKeepUpright,
	^^CLight,
	^^CEnvLight,
	^^CLogicScript,
	^^CMapInfo,
	^^CMessage,
	^^CMessageEntity,
	^^CMovementSpeedMod,
	^^COuttroStats,
	^^CParticlePerformanceMonitor,
	^^CPathCorner,
	^^CPathCornerCrash,
	^^CPhysExplosion,
	^^CPhysThruster,
	^^CPhysTorque,
	^^CPhysImpact,
	^^CPointAngleSensor,
	^^CPointAngularVelocitySensor,
	^^CPointBonusMapsAccessor,
	^^CPointBroadcastClientCommand,
	^^CPointClientCommand,
	^^CPointGamestatsCounter,
	^^CPointGiveAmmo,
	^^CPointHurt,
	^^CPointProximitySensor,
	^^CPointServerCommand,
	^^CPointSpotlight,
	^^CPointVelocitySensor,
	^^CProjectedDecal,
	^^CRagdollMagnet,
	^^CRevertSaved,
	^^CSceneEntity,
	^^CInstancedSceneEntity,
	^^CShower,
	^^CSoundEnt,
	^^CStripWeapons,
	^^CSurroundTest,
	^^CTankTargetChange,
	^^CTankTrainAI,
	^^CTargetCDAudioRep,
	^^CTargetChangeGravity,
	^^CTeamSpawnPoint,
	^^CTeamVehicleSpawnPoint,
	^^CTempEntTester,
	^^CTestTraceline,
	^^CTextureToggle,
	^^CTriggerVolume,
	^^CPointEntityFinder,
	^^CPointPlayerMoveConstraint,
	^^CPointTeleport,
	^^CPoseController,
	^^CPostProcessController,
	^^CPrecipitation,
	^^CPrecipitationBlocker,
	^^CRagdollBoogie,
	^^CRagdollManager,
	^^CRopeKeyframe,
	^^CGamePlayerZone,
	^^CGameCoopMissionManager,
	^^CGameEnd,
	^^CGameMoney,
	^^CGamePlayerEquip,
	^^CGamePlayerTeam,
	^^CGameRoundEnd,
	^^CGameScore,
	^^CGameText,
	^^CSceneManager,
	^^CDetailBlocker,
	^^CEnvSoundscape,
	^^CEnvSoundscapeProxy,
	^^CEnvSoundscapeTriggerable,
	^^CFogVolume,
	^^CBaseFilter,
	^^CFilterClass,
	^^CFilterContext,
	^^CFilterEnemy,
	^^CFilterMassGreater,
	^^CFilterModel,
	^^CFilterMultiple,
	^^CFilterName,
	^^FilterDamageType,
	^^FilterTeam,
	^^CEnvFade,
	^^CEnvGlobal,
	^^CEventQueueSaveLoadProxy,
	^^CInfoCameraLink,
	^^CLogicAutosave,
	^^CLogicActiveAutosave,
	^^CLogicBranch,
	^^CLogicBranchList,
	^^CLogicCase,
	^^CLogicCollisionPair,
	^^CLogicCompare,
	^^CLogicCompareInteger,
	^^CLogicEventListener,
	^^CLogicEventListenerItemEquip,
	^^CLogicLineToEntity,
	^^CLogicMeasureMovement,
	^^CLogicNavigation,
	^^CLogicPlayMovie,
	^^CLogicPlayerProxy,
	^^CLogicRandomOutputs,
	^^CLogicRegisterActivator,
	^^CLogicRelay,
	^^CMathColorBlend,
	^^CMathCounter,
	^^CMathRemap,
	^^CMultiSource,
	^^CPathKeyFrame,
	^^CBaseMoveBehavior,
	^^CPhysBallSocket,
	^^CPhysFixed,
	^^CPhysHinge,
	^^CPhysLength,
	^^CPhysPulley,
	^^CPhysSlideConstraint,
	^^CRagdollConstraint,
	^^CPhysConstraintSystem,
	^^CPhysConvert,
	^^CPhysMotor,
	^^CPhysicsEntitySolver,
	^^CPointTemplate,
	^^CSceneListManager,
	^^CSkyCamera,
	^^CTimerEntity,
	^^CParticleLight,
	^^CPathTrack,
	^^CPointHidingSpot,
	^^CSkyboxSwapper,
	^^SpawnPoint,
	^^SpawnPointCoopEnemy,
	^^CShadowControl,
	^^CSimplePhysicsBrush,
	^^CSlideshowDisplay,
	^^CEnvAmbientLight,
	^^CSpotlightEnd,
	^^CSprite,
	^^CSpriteOriented,
	^^CSpriteTrail,
	^^CSun,
	^^CSunlightShadowControl,
	^^CTeam,
	^^CCSTeam,
	^^CTesla,
	^^CTestEffect,
	^^CTest_ProxyToggle_Networkable,
	^^CTriggerBrush,
	^^CTriggerCamera,
	^^CTriggerViewProxy,
	^^CVoteController,
	^^CWC_UpdateIgnoreList,
	^^CWaterLODControl,
	^^CWeightButton,
	^^CWorld,
};

using EntityKinds = ks::closed_set< ^^CBaseEntity, kServerEntities >;

// The numeric view of the same set, for TUs that only need a kind or a cast: factory registrations
// (the macros below) and entity_cast. It does not import the classes, so those TUs stay cheap.
inline constexpr ks::closed_set_kinds kEntityKinds = ks::closed_set_kinds::make( ^^CBaseEntity, kServerEntities );
using EntityKindIds = ks::kind_set< kEntityKinds >;
// Cover a root, an intermediate class and a leaf.
static_assert( EntityKindIds::kind_of< CBaseEntity > < EntityKindIds::count );
static_assert( EntityKindIds::kind_of< CBaseFlex > < EntityKindIds::count );
static_assert( EntityKindIds::kind_of< CWorld > < EntityKindIds::count );
static_assert( EntityKindIds::is_a< CBaseEntity >( EntityKindIds::kind_of< CWorld > ) );
static_assert( !EntityKindIds::is_a< CWorld >( EntityKindIds::kind_of< CBaseEntity > ) );

// The interfaces that entity classes implement next to CBaseEntity (mixins): each is a closed set over the
// entity classes deriving from it, taken from the entity set by reflection. Its kind is in the interface
// (m_mixinKind), given by StampMixinKinds when the entity is made.
consteval std::vector< std::meta::info > EntitiesDeriving( std::meta::info iface )
{
	std::vector< std::meta::info > out;
	for ( std::meta::info e : kServerEntities )
		if ( std::meta::is_base_of_type( iface, e ) )
			out.push_back( e );
	return out;
}
inline constexpr auto kBreakableKinds = std::define_static_array( EntitiesDeriving( ^^IBreakableWithPropData ) );
using BreakableKinds = ks::closed_set< ^^IBreakableWithPropData, kBreakableKinds >;
inline constexpr auto kPlayerPickupKinds = std::define_static_array( EntitiesDeriving( ^^IPlayerPickupVPhysics ) );
using PlayerPickupKinds = ks::closed_set< ^^IPlayerPickupVPhysics, kPlayerPickupKinds >;
inline constexpr auto kMultiplayerPhysicsKinds = std::define_static_array( EntitiesDeriving( ^^IMultiplayerPhysics ) );
using MultiplayerPhysicsKinds = ks::closed_set< ^^IMultiplayerPhysics, kMultiplayerPhysicsKinds >;
inline constexpr auto kAnimStateHelperKinds = std::define_static_array( EntitiesDeriving( ^^ICSPlayerAnimStateHelpers ) );
using AnimStateHelperKinds = ks::closed_set< ^^ICSPlayerAnimStateHelpers, kAnimStateHelperKinds >;
inline constexpr auto kHasOwnerKinds = std::define_static_array( EntitiesDeriving( ^^IHasOwner ) );
using HasOwnerKinds = ks::closed_set< ^^IHasOwner, kHasOwnerKinds >;
inline constexpr auto kRotorWashShooterKinds = std::define_static_array( EntitiesDeriving( ^^IRotorWashShooter ) );
using RotorWashShooterKinds = ks::closed_set< ^^IRotorWashShooter, kRotorWashShooterKinds >;
inline constexpr auto kPositionWatcherKinds = std::define_static_array( EntitiesDeriving( ^^IPositionWatcher ) );
using PositionWatcherKinds = ks::closed_set< ^^IPositionWatcher, kPositionWatcherKinds >;
inline constexpr auto kVPhysicsWatcherKinds = std::define_static_array( EntitiesDeriving( ^^IVPhysicsWatcher ) );
using VPhysicsWatcherKinds = ks::closed_set< ^^IVPhysicsWatcher, kVPhysicsWatcherKinds >;

// The interface subobject of a mixin the entity implements, or nullptr when it does not: what a
// dynamic_cast to the interface returned, without RTTI. The entity stores the subobject at construction
// (StampEntityMixinKinds); this is a compile-time name to slot mapping and one load.
template < class I >
inline constexpr EntityMixin mixin_of =
	std::is_same_v< I, IBreakableWithPropData > ? EntityMixin::Breakable
	: std::is_same_v< I, IPlayerPickupVPhysics > ? EntityMixin::PlayerPickup
	: std::is_same_v< I, IMultiplayerPhysics > ? EntityMixin::MultiplayerPhysics
	: std::is_same_v< I, ICSPlayerAnimStateHelpers > ? EntityMixin::AnimStateHelpers
	: std::is_same_v< I, IHasOwner > ? EntityMixin::HasOwner
	: std::is_same_v< I, IRotorWashShooter > ? EntityMixin::RotorWash
	: std::is_same_v< I, IWatcherCallback > ? EntityMixin::Watcher
	: EntityMixin::Count;

template < class I, class E >
inline I *mixin_cast( E *pEntity )
{
	static_assert( mixin_of< I > != EntityMixin::Count, "mixin_cast: not a mixin interface" );
	return pEntity ? static_cast< I * >( const_cast< void * >( pEntity->GetMixin( mixin_of< I > ) ) ) : nullptr;
}

template < class I, class E >
inline const I *mixin_cast( const E *pEntity )
{
	static_assert( mixin_of< I > != EntityMixin::Count, "mixin_cast: not a mixin interface" );
	return pEntity ? static_cast< const I * >( pEntity->GetMixin( mixin_of< I > ) ) : nullptr;
}

// Gives the mixin interfaces of an entity their kinds, from its entity kind (baseentity.cpp; the body
// is out of line: an inline visit here breaks the module file).
void StampEntityMixinKinds( CBaseEntity *pEnt );

// Every entity class below CBaseEntity carries a ks::kind_stamp as its first data member.
static_assert( ks::every_class_stamped< ^^CBaseEntity, kServerEntities >() );

// The stores of ks::kind_stamp (declared before CBaseEntity, entity_core.cppm). Entering T: the entity is a
// T. Leaving T (T's body and members are destroyed): it is T's parent again, and the mixin interfaces T
// brought (subobjects destroyed next) are no longer reachable.
template < class T >
	requires std::is_base_of_v< CBaseEntity, T >
void ks_kind_enter( T *pEnt ) noexcept
{
	static_cast< CBaseEntity * >( pEnt )->m_kind = EntityKindIds::kind_of< T >;
}

template < class T >
	requires std::is_base_of_v< CBaseEntity, T >
void ks_kind_leave( T *pEnt ) noexcept
{
	using P = typename[:ks::closed_set_detail::parent_toward( ^^T, ^^CBaseEntity ):];
	CBaseEntity *pBase = static_cast< CBaseEntity * >( pEnt );
	pBase->m_kind = EntityKindIds::kind_of< P >;
	const auto clear = [pBase]< class I >()
	{
		if constexpr ( std::is_base_of_v< I, T > && !std::is_base_of_v< I, P > )
			pBase->SetMixin( mixin_of< I >, nullptr );
	};
	clear.template operator()< IBreakableWithPropData >();
	clear.template operator()< IPlayerPickupVPhysics >();
	clear.template operator()< IMultiplayerPhysics >();
	clear.template operator()< ICSPlayerAnimStateHelpers >();
	clear.template operator()< IHasOwner >();
	clear.template operator()< IRotorWashShooter >();
	clear.template operator()< IWatcherCallback >();
}

// The checked cast from an entity base pointer: nullptr when the entity is not a T. Accepts null.
template < class T, class E >
inline T *entity_cast( E *pEntity )
{
	return ( pEntity && EntityKindIds::is_a< std::remove_const_t< T > >( pEntity->GetKind() ) ) ? static_cast< T * >( pEntity ) : nullptr;
}

template < class T, class E >
inline const T *entity_cast( const E *pEntity )
{
	return ( pEntity && EntityKindIds::is_a< std::remove_const_t< T > >( pEntity->GetKind() ) ) ? static_cast< const T * >( pEntity ) : nullptr;
}

template < class T >
T *CGlobalEntityList::NextEntByClass( T *start )
{
	for ( CBaseEntity *x = NextEnt( start ); x; x = NextEnt( x ) )
	{
		start = entity_cast< T >( x );
		if ( start )
			return start;
	}
	return nullptr;
}

template < class T >
T *_CreateEntity( T *newClass, const char *className )
{
	T *newEnt = entity_cast< T >( CreateEntityByName( className, -1 ) );
	if ( !newEnt )
	{
		Warning( "classname %s used to create wrong class type\n", className );
		contract_assert( 0 );
	}
	return newEnt;
}
