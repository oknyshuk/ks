// SPDX-License-Identifier: MIT
// Copyright (c) 2026 oknyshuk

module ks.client:particle_effect_kinds;

import std;
import ks.tier1.closed_set;
import :brush;
import :dummyproxy;
import :effects;
import :entity_core;
import :entity_kinds;
import :particles;
import :smoke;

// The closed set of particle effects: the classes an IParticleEffect is made as. The particle
// entities (CBaseParticleEntity's classes, CEnvParticleScript) come from the entity set; the others
// are made by their Create functions (and CFunc_Dust's member CDustEffect). IParticleEffect's and
// CSimpleEmitter's former virtuals dispatch over it (particle_effect_dispatch.cpp).
inline constexpr std::meta::info kNonEntityParticleEffects[] = {
	^^AshDebrisEffect,
	^^CBloodSprayEmitter,
	^^CDustEffect,
	^^CDustFollower,
	^^CEmberEffect,
	^^CEmberEmitter,
	^^CExplosionParticle,
	^^CFireParticle,
	^^CFireSmokeEffect,
	^^CFleckParticles,
	^^CLocalSpaceEmitter,
	^^CNewParticleEffect,
	^^CRocketTrailParticle,
	^^CSimple3DEmitter,
	^^CSimpleEmitter,
	^^CSimpleGlowEmitter,
	^^CSmokeEmitter,
	^^CSmokeParticle,
	^^CSplashParticle,
	^^CTEParticleRenderer,
	^^CTrailParticles,
	^^CWaterExplosionParticle,
	^^SnowFallEffect,
	^^SporeEffect,
};

consteval std::vector< std::meta::info > ParticleEffectLeaves()
{
	std::vector< std::meta::info > out = EntitiesDeriving( ^^IParticleEffect );
	out.append_range( kNonEntityParticleEffects );
	return out;
}
inline constexpr auto kParticleEffectLeaves = std::define_static_array( ParticleEffectLeaves() );
using ParticleEffectKinds = ks::closed_set< ^^IParticleEffect, kParticleEffectLeaves >;

// Gives a newly made (non-entity) effect the kind of its class; returns it.
template < class T >
T *StampParticleKind( T *p )
{
	p->m_particleKind = ParticleEffectKinds::kind_of< T >;
	return p;
}
