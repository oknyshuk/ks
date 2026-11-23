// SPDX-License-Identifier: MIT
// Copyright (c) 2026 oknyshuk

// The operations of IParticleEffect and CSimpleEmitter's per-particle hooks, dispatched over the closed set of
// particle effects (particle_effect_kinds.cppm), and the Create functions of effects declared in partitions.

module ks.client;
import :particle_effect_kinds;

import std;
import ks.tier1.closed_set;
import ks.math.vector;
import ks.math.vmatrix;
import :dummyproxy;
import :animating;
import :brush;
import :clientmode;
import :combat_character;
import :core_types;
import :cstrike15.gamerules;
import :cstrike15.hud;
import :cstrike15.player;
import :cstrike15.stats;
import :cstrike15.weapons;
import :effects;
import :entity;
import :entity_core;
import :entity_handle;
import :entity_list;
import :env_lighting;
import :flex;
import :game_system;
import :gamerules;
import :hud_core;
import :particles;
import :player;
import :props;
import :reflect_fields;
import :render;
import :shared_defs;
import :vscript_glue;
import :weapon_info;

void IParticleEffect::Update( float fTimeDelta )
{
	ParticleEffectKinds::dispatch< ^^IParticleEffect::Update_Impl >( this, m_particleKind, fTimeDelta );
}

void IParticleEffect::StartRender( VMatrix &effectMatrix )
{
	ParticleEffectKinds::dispatch< ^^IParticleEffect::StartRender_Impl >( this, m_particleKind, effectMatrix );
}

bool IParticleEffect::ShouldSimulate() const
{
	return ParticleEffectKinds::dispatch< ^^IParticleEffect::ShouldSimulate_Impl >( this, m_particleKind );
}

void IParticleEffect::SetShouldSimulate( bool bSim )
{
	ParticleEffectKinds::dispatch< ^^IParticleEffect::SetShouldSimulate_Impl >( this, m_particleKind, bSim );
}

void IParticleEffect::SimulateParticles( CParticleSimulateIterator *pIterator )
{
	ParticleEffectKinds::dispatch< ^^IParticleEffect::SimulateParticles_Impl >( this, m_particleKind, pIterator );
}

void IParticleEffect::RenderParticles( CParticleRenderIterator *pIterator )
{
	ParticleEffectKinds::dispatch< ^^IParticleEffect::RenderParticles_Impl >( this, m_particleKind, pIterator );
}

void IParticleEffect::NotifyRemove()
{
	ParticleEffectKinds::dispatch< ^^IParticleEffect::NotifyRemove_Impl >( this, m_particleKind );
}

void IParticleEffect::NotifyDestroyParticle( Particle *pParticle )
{
	ParticleEffectKinds::dispatch< ^^IParticleEffect::NotifyDestroyParticle_Impl >( this, m_particleKind, pParticle );
}

const Vector &IParticleEffect::GetSortOrigin()
{
	return ParticleEffectKinds::dispatch< ^^IParticleEffect::GetSortOrigin_Impl >( this, m_particleKind );
}

const char *IParticleEffect::GetEffectName()
{
	return ParticleEffectKinds::dispatch< ^^IParticleEffect::GetEffectName_Impl >( this, m_particleKind );
}

void IParticleEffect::DeleteThis()
{
	ParticleEffectKinds::visit( m_particleKind, [this]< class T >()
	{
		if constexpr ( std::is_base_of_v< CBaseEntity, T > || std::is_same_v< T, IParticleEffect > )
			std::unreachable();	// an entity is deleted as an entity
		else
			delete static_cast< T * >( this );
	} );
}

float CSimpleEmitter::UpdateAlpha( const SimpleParticle *pParticle )
{
	return ParticleEffectKinds::dispatch< ^^CSimpleEmitter::UpdateAlpha_Impl >( this, m_particleKind, pParticle );
}

float CSimpleEmitter::UpdateRoll( SimpleParticle *pParticle, float timeDelta )
{
	return ParticleEffectKinds::dispatch< ^^CSimpleEmitter::UpdateRoll_Impl >( this, m_particleKind, pParticle, timeDelta );
}

void CSimpleEmitter::UpdateVelocity( SimpleParticle *pParticle, float timeDelta )
{
	ParticleEffectKinds::dispatch< ^^CSimpleEmitter::UpdateVelocity_Impl >( this, m_particleKind, pParticle, timeDelta );
}

Vector CSimpleEmitter::UpdateColor( const SimpleParticle *pParticle )
{
	return ParticleEffectKinds::dispatch< ^^CSimpleEmitter::UpdateColor_Impl >( this, m_particleKind, pParticle );
}

SnowFallEffect *SnowFallEffect::Create( const char *pDebugName )
{
	return StampParticleKind( new SnowFallEffect( pDebugName ) );
}

CDustFollower *CDustFollower::Create( const char *pDebugName )
{
	return StampParticleKind( new CDustFollower( pDebugName ) );
}

CBloodSprayEmitter *CBloodSprayEmitter::Create( const char *pDebugName )
{
	return StampParticleKind( new CBloodSprayEmitter( pDebugName ) );
}

CSplashParticle *CSplashParticle::Create( const char *pDebugName )
{
	return StampParticleKind( new CSplashParticle( pDebugName ) );
}

CTrailParticles *CTrailParticles::Create( const char *pDebugName )
{
	return StampParticleKind( new CTrailParticles( pDebugName ) );
}
