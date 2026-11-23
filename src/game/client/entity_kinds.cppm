// SPDX-License-Identifier: MIT
// Copyright (c) 2026 oknyshuk

module;
#include "entity_mixins.h"
#include "tier2/tier2_logging.h"

module ks.client:entity_kinds;

import std;
import ks.tier1.closed_set;
import :NextBot.NextBot;
import :animating;
import :baseanimating;
import :basetempentity;
import :brush;
import :clientsideeffects;
import :combat_character;
import :cstrike15.Effects.chicken;
import :cstrike15.Effects.clientinferno;
import :cstrike15.cs_gamestats;
import :cstrike15.cs_player_2;
import :cstrike15.cs_player_ents;
import :cstrike15.cs_team;
import :cstrike15.player;
import :cstrike15.weapon_guns;
import :cstrike15.weapon_misc;
import :cstrike15.weapons;
import :dummyproxy;
import :effects;
import :entity;
import :entity_core;
import :entitydatainstantiator;
import :env;
import :env_lighting;
import :eventlist;
import :func;
import :gamerules;
import :glow;
import :info;
import :modelrendersystem;
import :particle;
import :particles;
import :physicsprop;
import :player;
import :precache;
import :precache_ents;
import :props;
import :ragdoll;
import :render;
import :shared_defs;
import :smoke;
import :sprite;
import :te_2;
import :team;
import :triggers;
import :voice;

// The closed set of client entity classes: the classes NewEntity makes (and the classes between them and
// CBaseEntity, which closed_set finds). The former virtual methods of CBaseEntity dispatch over it
// (CBaseEntity::M in baseentity.cpp: EntityKinds::dispatch< ^^CBaseEntity::M_Impl >), and is_a/entity_cast
// replace dynamic_cast on entities.
inline constexpr std::meta::info kClientEntities[] = {
	^^CBaseEntity,
	^^CParticlePerformanceMonitor,
	^^CSunlightShadowControl,
	^^CPlasma,
	^^CFuncAreaPortalWindow,
	^^CFuncConveyor,
	^^CFunc_LOD,
	^^CFuncOccluder,
	^^CFuncRotating,
	^^CFuncTrackTrain,
	^^CBeamSpotLight,
	^^CEnvDOFController,
	^^CEnvScreenOverlay,
	^^CEnvScreenEffect,
	^^CEnvTonemapController,
	^^CBoneFollower,
	^^CSpotlightEnd,
	^^CHandleTest,
	^^CTest_ProxyToggle_Networkable,
	^^CTestTraceline,
	^^CParticleSystem,
	^^CDynamicLight,
	^^CEnvWind,
	^^CEmbers,
	^^CQuadraticBeam,
	^^CSnowFallManager,
	^^CWaterLODControl,
	^^CFEPlayerDecal,
	^^CInfoOverlayAccessor,
	^^CLightGlow,
	^^CMaterialModifyControl,
	^^CHairball,
	^^CRagdollManager,
	^^CShadowControl,
	^^CEntityDissolve,
	^^CEntityFlame,
	^^CEntityFreezing,
	^^CBaseParticleEntity,
	^^CSteamJet,
	^^CFuncSmokeVolume,
	^^CSporeTrail,
	^^CSmokeStack,
	^^CMovieExplosion,
	^^CParticleFire,
	^^CParticleSmokeGrenade,
	^^CEntityParticleTrail,
	^^CSmokeTrail,
	^^CRocketTrail,
	^^CSporeExplosion,
	^^CDustTrail,
	^^CParticleTrail,
	^^CFireTrail,
	^^CGameRulesProxy,
	^^CCSGameRulesProxy,
	^^CPhysBox,
	^^CPhysBoxMultiplayer,
	^^CRopeKeyframe,
	^^CViewAngleAnimation,
	^^CVoteController,
	^^CWorld,
	^^CBaseVPhysicsTrigger,
	^^CSlideshowDisplay,
	^^CFireSmoke,
	^^CMovieDisplay,
	^^CTeam,
	^^CCSTeam,
	^^CTesla,
	^^CBreakableSurface,
	^^CFuncBrush,
	^^CFuncReflectiveGlass,
	^^CFunc_Dust,
	^^CInfoLadderDismount,
	^^CFuncLadder,
	^^CBeam,
	^^CPrecipitationBlocker,
	^^CClient_Precipitation,
	^^CPlayerResource,
	^^CCS_PlayerResource,
	^^CPointCamera,
	^^CPoseController,
	^^CPostProcessController,
	^^CSprite,
	^^CPlasmaSprite,
	^^CFireSprite,
	^^CFireFromAboveSprite,
	^^CSpriteOriented,
	^^CSpriteTrail,
	^^CSun,
	^^CBaseToggle,
	^^CFuncMoveLinear,
	^^CBaseTrigger,
	^^CTriggerPlayerMovement,
	^^CTriggerSoundOperator,
	^^CColorCorrectionVolume,
	^^CFootstepControl,
	^^CBaseDoor,
	^^CBaseButton,
	^^CBaseAnimating,
	^^CPhysMagnet,
	^^CProp_Hallucination,
	^^CEnvParticleScript,
	^^CFish,
	^^CServerRagdoll,
	^^CServerRagdollAttached,
	^^CLowViolenceHostageDeathModel,
	^^CLocalTempEntity,
	^^CBreakableProp,
	^^CWaterBullet,
	^^CPlayerFootContactShadow,
	^^CPlayerAddonModel,
	^^CPhysicsProp,
	^^CPhysicsPropMultiplayer,
	^^CStatueProp,
	^^CDynamicProp,
	^^CBasePropDoor,
	^^CPropDoorRotating,
	^^CCChicken,
	^^CPhysPropClientside,
	^^CViewmodelAttachmentModel,
	^^CBaseViewModel,
	^^CPredictedViewModel,
	^^CBaseCombatWeapon,
	^^CWeaponCSBase,
	^^CWeaponM3,
	^^CWeaponNOVA,
	^^CWeaponSawedoff,
	^^CWeaponXM1014,
	^^CBaseCSGrenade,
	^^CDecoyGrenade,
	^^CFlashbang,
	^^CHEGrenade,
	^^CMolotovGrenade,
	^^CIncendiaryGrenade,
	^^CSensorGrenade,
	^^CSmokeGrenade,
	^^CWeaponBaseItem,
	^^CItem_Healthshot,
	^^CC4,
	^^CWeaponCSBaseGun,
	^^CDEagle,
	^^CWeaponElite,
	^^CWeaponSG552,
	^^CWeaponTaser,
	^^CAK47,
	^^CWeaponAug,
	^^CWeaponAWP,
	^^CWeaponBizon,
	^^CWeaponFamas,
	^^CWeaponFiveSeven,
	^^CWeaponG3SG1,
	^^CWeaponGalil,
	^^CWeaponGalilAR,
	^^CWeaponGlock,
	^^CWeaponHKP2000,
	^^CWeaponM4A1,
	^^CWeaponMAC10,
	^^CWeaponMag7,
	^^CWeaponMP5Navy,
	^^CWeaponMP7,
	^^CWeaponMP9,
	^^CWeaponNegev,
	^^CWeaponP228,
	^^CWeaponP250,
	^^CWeaponP90,
	^^CSCAR17,
	^^CWeaponSCAR20,
	^^CWeaponScout,
	^^CWeaponSG550,
	^^CWeaponSG556,
	^^CWeaponSSG08,
	^^CWeaponTec9,
	^^CWeaponTMP,
	^^CWeaponUMP45,
	^^CWeaponM249,
	^^CWeaponUSP,
	^^CKnife,
	^^CKnifeGG,
	^^CWeaponCycler,
	^^CWeaponCubemap,
	^^CClientRagdoll,
	^^CBaseAnimatingOverlay,
	^^CBaseWeaponWorldModel,
	^^CBaseFlex,
	^^CBaseCombatCharacter,
	^^CBasePlayer,
	^^CCSPlayer,
	^^CCHostage,
	^^CNextBotCombatCharacter,
	^^CCSRagdoll,
	^^CBaseGrenade,
	^^CBaseCSGrenadeProjectile,
	^^CDecoyProjectile,
	^^CMolotovProjectile,
	^^CSensorGrenadeProjectile,
	^^CSmokeGrenadeProjectile,
	^^CBulletHitModel,
	^^CHostageCarriableProp,
	^^CPlantedC4,
	^^CSceneEntity,
	^^CColorCorrection,
	^^CCascadeLight,
	^^CEnvDetailController,
	^^CFogController,
	^^CEnvProjectedTexture,
	^^CSpatialEntity,
	^^CEnvAmbientLight,
	^^CInferno,
	^^CFireCrackerBlast,
};

using EntityKinds = ks::closed_set< ^^CBaseEntity, kClientEntities >;

// The numeric view of the same set, for TUs that only need a kind or a cast: NewEntity and
// entity_cast. It does not import the classes, so those TUs stay cheap.
inline constexpr ks::closed_set_kinds kEntityKinds = ks::closed_set_kinds::make( ^^CBaseEntity, kClientEntities );
using EntityKindIds = ks::kind_set< kEntityKinds >;
// Cover a root, an intermediate class, a template specialization (no identifier) and a leaf.
static_assert( EntityKindIds::kind_of< CBaseEntity > < EntityKindIds::count );
static_assert( EntityKindIds::kind_of< CBaseAnimating > < EntityKindIds::count );
static_assert( EntityKindIds::kind_of< CSpatialEntityTemplate< Vector > > < EntityKindIds::count );
static_assert( EntityKindIds::kind_of< CInferno > < EntityKindIds::count );
static_assert( EntityKindIds::is_a< CBaseEntity >( EntityKindIds::kind_of< CInferno > ) );
static_assert( !EntityKindIds::is_a< CInferno >( EntityKindIds::kind_of< CBaseEntity > ) );

// The interfaces that entity classes implement next to CBaseEntity (mixins): each is a closed set over the
// entity classes deriving from it, taken from the entity set by reflection. Its kind is in the interface
// (m_mixinKind), given by StampMixinKinds when the entity is made.
consteval std::vector< std::meta::info > EntitiesDeriving( std::meta::info iface )
{
	std::vector< std::meta::info > out;
	for ( std::meta::info e : kClientEntities )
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
inline constexpr auto kPrototypeAppEffectKinds = std::define_static_array( EntitiesDeriving( ^^IPrototypeAppEffect ) );
inline constexpr auto kPositionWatcherKinds = std::define_static_array( EntitiesDeriving( ^^IPositionWatcher ) );
using PositionWatcherKinds = ks::closed_set< ^^IPositionWatcher, kPositionWatcherKinds >;
inline constexpr auto kVPhysicsWatcherKinds = std::define_static_array( EntitiesDeriving( ^^IVPhysicsWatcher ) );
using VPhysicsWatcherKinds = ks::closed_set< ^^IVPhysicsWatcher, kVPhysicsWatcherKinds >;
using PrototypeAppEffectKinds = ks::closed_set< ^^IPrototypeAppEffect, kPrototypeAppEffectKinds >;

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
	: std::is_same_v< I, IPrototypeAppEffect > ? EntityMixin::PrototypeAppEffect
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

// Every entity class below CBaseEntity carries a ks::kind_stamp as its first data member.
static_assert( ks::every_class_stamped< ^^CBaseEntity, kClientEntities >() );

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
	clear.template operator()< IPrototypeAppEffect >();
	clear.template operator()< IWatcherCallback >();
}

// Every heap client entity is made by NewEntity<C>, like the server's factory: the kind_stamps of C's
// classes give it its kind during construction, and this gives its mixins theirs after. An entity held by
// value is an EmbeddedEntity<C> (initialised from embedded_entity_kind<C> below); the pool-built temp
// entities are stamped the same way in TempEntAlloc. A class that is not an entity (a temp entity) is just
// made. C must be a listed class (a leaf), or this does not compile.
template < class C, class... Args >
C *NewEntity( Args &&...args )
{
	if constexpr ( std::is_base_of_v< CBaseEntity, C > )
		static_assert( EntityKindIds::leaf_kind_of< C > < EntityKindIds::count );
	C *pEnt = new C( std::forward< Args >( args )... );
	if constexpr ( std::is_base_of_v< CBaseEntity, C > )
		contract_assert( pEnt->m_kind == EntityKindIds::leaf_kind_of< C > );
	if constexpr ( std::is_base_of_v< CBaseEntity, C > )
		StampEntityMixinKinds( pEnt );
	return pEnt;
}

// The initialiser of an EmbeddedEntity<C> member: `m_member( embedded_entity_kind< C > )`.
template < class C >
inline constexpr EmbeddedEntityKind< C > embedded_entity_kind{ EntityKindIds::leaf_kind_of< C > };

// The initialiser of a std::array< EmbeddedEntity< C >, N > member: `m_members( embedded_entities< C, N >() )`.
template < class C, std::size_t N >
std::array< EmbeddedEntity< C >, N > embedded_entities()
{
	const auto one = []( std::size_t ) { return EmbeddedEntity< C >( embedded_entity_kind< C > ); };
	return [&]< std::size_t... I >( std::index_sequence< I... > )
	{
		return std::array< EmbeddedEntity< C >, N >{ { one( I )... } };
	}( std::make_index_sequence< N >{} );
}

// The checked cast from an entity base pointer to a class of the set: nullptr when the entity is not a T.
// Accepts null. Replaces dynamic_cast<T *>( pEntity ).
template < class T, class E >
inline T *entity_cast( E *pEntity )
{
	return ( pEntity && EntityKindIds::is_a< std::remove_const_t< T > >( pEntity->m_kind ) ) ? static_cast< T * >( pEntity ) : nullptr;
}

template < class T, class E >
inline const T *entity_cast( const E *pEntity )
{
	return ( pEntity && EntityKindIds::is_a< std::remove_const_t< T > >( pEntity->m_kind ) ) ? static_cast< const T * >( pEntity ) : nullptr;
}

template < class T >
T *_CreateEntity( T *newClass, const char *className )
{
	T *newEnt = entity_cast< T >( CreateEntityByName( className ) );
	if ( !newEnt )
	{
		Warning( "classname %s used to create wrong class type\n", className );
		contract_assert( 0 );
	}
	return newEnt;
}
