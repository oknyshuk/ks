// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2006 Valve Corporation

module;
#include "materialsystem/imaterial.h"
#include "materialsystem/imaterialproxy.h"
#include "imaterialproxydict.h"
#include "client_class.h"
#include "declare_class.h"
#include "dlight.h"
#include "edict.h"
#include "reflect_annotations.h"
#include "vphysics_interface.h"
#include "reflect_recvtable.h"
#include "basehandle.h"
#include "dt_recv.h"
#include "iclientrenderable.h"
#include "collisionutils.h"
#include "engine/ivmodelinfo.h"
#include "materialsystem/imesh.h"
#include "raytrace.h"
#include "tier2/resourceprecacher.h"
#include "worldsize.h"
#include "cdll_client_int.h"
#include "shareddefs.h"
#include "materialsystem/imaterialvar.h"
#include "cmodel.h"
#include "string_t.h"
module ks.client:dummyproxy;

import ks.core.dbg;
import ks.platform;
import ks.simd;
import ks.tier1.keyvalues;
import ks.core.basetypes;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.vector;
import ks.tier1.reflect_wirevar;
import ks.game.mapentities_shared;
import ks.game.shareddefs;
import std;
import ks.tier1.closed_set;
import std.compat;
import ks.core.random;
import ks.core.time;
import ks.core.vprof;
import ks.game.precipitation_shared;
import ks.math.fltx4;
import ks.math.ssemath;
import ks.math.vector2d;
import ks.math.vmatrix;
import ks.tier1.convar;
import ks.tier1.iconvar;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import ks.tier1.intrusive_ptr;
import ks.tier1.registry;
import ks.tier1.vector_ops;
import ks.game.gamemovement;
import ks.core.types;
import ks.game.tempentity;
import ks.math.aabb;
import :achievements_and_stats_interface;
import :core_types;
import :cstrike15.cs_player_shared;
import :cstrike15.weapons;
import :effects;
import :entity;
import :entity_core;
import :entitydatainstantiator;
import :game_system;
import :particles;
import :player;
import :precache;
import :vscript_glue;

// The entity classes of dummyproxy.cpp (a partition, so the closed set of entity kinds can see them).

extern ConVar r_SnowWindScale;
bool IsInAir( const Vector &position );

class CEmberEmitter : public CSimpleEmitter
{
public:
	explicit 				CEmberEmitter( const char *pDebugName );
	static ks::intrusive_ptr<CEmberEmitter>	Create( const char *pDebugName );
	void			UpdateVelocity_Impl( SimpleParticle *pParticle, float timeDelta );
	Vector			UpdateColor_Impl( const SimpleParticle *pParticle );

private:
							CEmberEmitter( const CEmberEmitter & );
};
class SnowFallEffect : public CSimpleEmitter
{
public:

	explicit SnowFallEffect( const char *pDebugName ) : CSimpleEmitter( pDebugName ) {}
	static SnowFallEffect* Create( const char *pDebugName );	// particle_effect_dispatch.cpp

	void UpdateVelocity_Impl( SimpleParticle *pParticle, float timeDelta )
	{
		float flSpeed = VectorNormalize( pParticle->m_vecVelocity );
		flSpeed -= timeDelta;

		int randomVelocityValue = RandomInt( 0, 65536 );
		float velX = ((128 - (randomVelocityValue / 256)) / 128.0f) * 0.025f;
		float velY = ((128 - (randomVelocityValue % 256)) / 128.0f) * 0.025f;
		VectorNormalize( pParticle->m_vecVelocity );

		pParticle->m_vecVelocity.x += velX;
		pParticle->m_vecVelocity.y += velY;

		VectorNormalize( pParticle->m_vecVelocity );

		pParticle->m_vecVelocity *= flSpeed;

		Vector vecWindVelocity;
		GetWindspeedAtTime( gpGlobals->curtime, vecWindVelocity );
		pParticle->m_vecVelocity += ( vecWindVelocity * r_SnowWindScale.GetFloat() );
	}

	void SimulateParticles_Impl( CParticleSimulateIterator *pIterator )
	{
		float timeDelta = pIterator->GetTimeDelta();
	
		SimpleParticle *pParticle = (SimpleParticle*)pIterator->GetFirst();
		while ( pParticle )
		{
			//Update velocity
			UpdateVelocity( pParticle, timeDelta );
			pParticle->m_Pos += pParticle->m_vecVelocity * timeDelta;

			//Should this particle die?
			pParticle->m_flLifetime += timeDelta;
			UpdateRoll( pParticle, timeDelta );

			if ( pParticle->m_flLifetime >= pParticle->m_flDieTime )
			{
				pIterator->RemoveParticle( pParticle );
			}
			else if ( !IsInAir( pParticle->m_Pos ) )
			{
				pIterator->RemoveParticle( pParticle );
			}

			pParticle = (SimpleParticle*)pIterator->GetNext();
		}
	}

	int	GetParticleCount( void )
	{	
		return GetBinding().GetNumActiveParticles(); 
	}

	void SetBounds( const Vector &vecMin, const Vector &vecMax )
	{
		GetBinding().SetBBox( vecMin, vecMax, true );
	}

	RenderableTranslucencyType_t ComputeTranslucencyType( void ) { return RENDERABLE_IS_OPAQUE; }

private:
	SnowFallEffect( const SnowFallEffect & );
};

class CDynamicLight : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CDynamicLight > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs (assert_definition, import_export_decl) declaring the
	// implicit special members of a module class lazily, e.g. under members_of() in the reflection emitters.
	~CDynamicLight() noexcept;
private:
	[[= ks::reflect::NetTable{ .name = "DT_DynamicLight" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CDynamicLight, CBaseEntity );
	DECLARE_CLIENTCLASS();

	CDynamicLight();

public:
	void	OnDataChanged_Impl(DataUpdateType_t updateType);
	bool	ShouldDraw_Impl();
	void	ClientThink_Impl( void );
	void	Release_Impl( void );

	[[= ks::reflect::Net{} ]] unsigned char	m_Flags;
	[[= ks::reflect::Net{} ]] unsigned char	m_LightStyle;

	[[= ks::reflect::Net{} ]] float	m_Radius;
	[[= ks::reflect::Net{} ]] int		m_Exponent;
	[[= ks::reflect::Net{} ]] float	m_InnerAngle;
	[[= ks::reflect::Net{} ]] float	m_OuterAngle;
	[[= ks::reflect::Net{} ]] float	m_SpotRadius;

private:
	dlight_t*	m_pDynamicLight;
	dlight_t*	m_pSpotlightEnd;

	inline bool ShouldBeElight() { return (m_Flags & DLIGHT_NO_WORLD_ILLUMINATION); }
};

class CEmbers : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CEmbers > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_Embers" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLIENTCLASS();
	DECLARE_CLASS( CEmbers, CBaseEntity );

					CEmbers();
					~CEmbers() noexcept;

	void	Start( void );

	void	OnDataChanged_Impl( DataUpdateType_t updateType );
	bool	ShouldDraw_Impl( void );
	bool	Simulate_Impl( void );

	//Server-side
	[[= ks::reflect::Net{} ]] int		m_nDensity;
	[[= ks::reflect::Net{} ]] int		m_nLifetime;
	[[= ks::reflect::Net{} ]] int		m_nSpeed;
	[[= ks::reflect::Net{} ]] bool	m_bEmit;

protected:

	void	SpawnEmber( void );

	PMaterialHandle		m_hMaterial;
	TimedEvent			m_tParticleSpawn;
	ks::intrusive_ptr<CEmberEmitter> m_pEmitter;

};

class CEntityParticleTrail : public CBaseParticleEntity
{
	[[no_unique_address]] ks::kind_stamp< CEntityParticleTrail > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_EntityParticleTrail" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLIENTCLASS();
	DECLARE_CLASS( CEntityParticleTrail, CBaseParticleEntity );

	CEntityParticleTrail( );
	~CEntityParticleTrail() noexcept;

// CBaseEntity
	void OnDataChanged_Impl( DataUpdateType_t updateType );

// IParticleEffect
	void Update_Impl( float fTimeDelta );
	void RenderParticles_Impl( CParticleRenderIterator *pIterator );
	void SimulateParticles_Impl( CParticleSimulateIterator *pIterator );

private:

	CEntityParticleTrail( const CEntityParticleTrail & ); // not defined, not accessible

	void Start( );
	void AddParticle( float flInitialDeltaTime, const Vector &vecMins, const Vector &vecMaxs, const matrix3x4_t &boxToWorld );

	[[= ks::reflect::Net{} ]] int		m_iMaterialName;
	[[= ks::reflect::Net{} ]] EntityParticleTrailInfo_t	m_Info;
	[[= ks::reflect::Net{} ]] EHANDLE m_hConstraintEntity;

	PMaterialHandle		m_hMaterial;
	TimedEvent			m_teParticleSpawn;
};

class CEnvWind : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CEnvWind > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs (assert_definition, import_export_decl) declaring the
	// implicit special members of a module class lazily, e.g. under members_of() in the reflection emitters.
	~CEnvWind() noexcept;
private:
	[[= ks::reflect::NetTable{ .name = "DT_EnvWind" } ]]
	static constexpr bool ks_class = true;

public:
	CEnvWind();

	DECLARE_CLIENTCLASS();
	DECLARE_CLASS( CEnvWind, CBaseEntity );

	void	OnDataChanged_Impl( DataUpdateType_t updateType );
	bool	ShouldDraw_Impl( void ) { return false; }

	void	ClientThink_Impl( );

private:
	CEnvWind( const CEnvWind & );

	[[= ks::reflect::Net{} ]] CEnvWindShared m_EnvWindShared;
};

class CQuadraticBeam : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CQuadraticBeam > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs (assert_definition, import_export_decl) declaring the
	// implicit special members of a module class lazily, e.g. under members_of() in the reflection emitters.
	CQuadraticBeam();
	~CQuadraticBeam() noexcept;
private:
	[[= ks::reflect::NetTable{ .name = "DT_QuadraticBeam" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLIENTCLASS();
	DECLARE_CLASS( CQuadraticBeam, CBaseEntity );

	//virtual void	OnDataChanged( DataUpdateType_t updateType );
	bool	ShouldDraw_Impl( void ) { return true; }
	int		DrawModel_Impl( int, const RenderableInstance_t &instance );

	void	GetRenderBounds_Impl( Vector& mins, Vector& maxs )
	{
		ClearBounds( mins, maxs );
		AddPointToBounds( vec3_origin, mins, maxs );
		AddPointToBounds( m_targetPosition, mins, maxs );
		AddPointToBounds( m_controlPosition, mins, maxs );
		mins -= GetRenderOrigin();
		maxs -= GetRenderOrigin();
	}

protected:

	[[= ks::reflect::Net{} ]] Vector		m_targetPosition;
	[[= ks::reflect::Net{} ]] Vector		m_controlPosition;
	[[= ks::reflect::Net{} ]] float		m_scrollRate;
	[[= ks::reflect::Net{} ]] float		m_flWidth;
};

class CSnowFallManager : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CSnowFallManager > m_kindStamp{ this };
public:

	CSnowFallManager();
	~CSnowFallManager() noexcept;

	bool CreateEmitter( void );

	void SpawnClientEntity_Impl( void );
	void ClientThink_Impl();

	void AddSnowFallEntity( CClient_Precipitation *pSnowEntity );

	// Snow Effect
	enum
	{
		SNOWFALL_NONE = 0,
		SNOWFALL_AROUND_PLAYER,
		SNOWFALL_IN_ENTITY,
	};

	RenderableTranslucencyType_t ComputeTranslucencyType_Impl( void ) { return RENDERABLE_IS_OPAQUE; }
	void	SetSplitScreenPlayerSlot( int nSlot );

private:
	bool CreateSnowFallEmitter( void );
	void CreateSnowFall( void );
	void CreateSnowFallParticles( float flCurrentTime, float flRadius, const Vector &vecEyePos, const Vector &vecForward, float flZoomScale, CBasePlayer *pLocalPlayer );
	void CreateOutsideVolumeSnowParticles( float flCurrentTime, float flRadius, float flZoomScale, CBasePlayer *pLocalPlayer );
	void CreateInsideVolumeSnowParticles( float flCurrentTime, float flRadius, const Vector &vecEyePos, const Vector &vecForward, float flZoomScale, CBasePlayer *pLocalPlayer );
	void CreateSnowParticlesSphere( float flRadius, CBasePlayer *pLocalPlayer );
	void CreateSnowParticlesRay( float flRadius, const Vector &vecEyePos, const Vector &vecForward, CBasePlayer *pLocalPlayer );
	void CreateSnowFallParticle( const Vector &vecParticleSpawn, int iBBox, CBasePlayer *pLocalPlayer );

	int StandingInSnowVolume( Vector &vecPoint );
	void FindSnowVolumes( Vector const &vecCenter, float flRadius, Vector const &vecEyePos, Vector const &vecForward );

	void UpdateBounds( const Vector &vecSnowMin, const Vector &vecSnowMax );

private:

	enum { MAX_SNOW_PARTICLES = 500 };
	enum { MAX_SNOW_LIST = 32 };

	TimedEvent						m_tSnowFallParticleTimer;
	TimedEvent						m_tSnowFallParticleTraceTimer;

	int								m_iSnowFallArea;
	ks::intrusive_ptr<SnowFallEffect>		m_pSnowFallEmitter;
	Vector							m_vecSnowFallEmitOrigin;
	float							m_flSnowRadius;

	Vector							m_vecMin;
	Vector							m_vecMax;

	int								m_nActiveSnowCount;
	int								m_aActiveSnow[MAX_SNOW_LIST];

	bool							m_bRayParticles;

	struct SnowFall_t
	{
		PMaterialHandle				m_hMaterial;
		CClient_Precipitation		*m_pEntity;
		ks::intrusive_ptr<SnowFallEffect>	m_pEffect;
		Vector						m_vecMin;
		Vector						m_vecMax;
	};

	std::vector< SnowFall_t >		m_aSnow;
	int								m_nSplitScreenPlayerSlot;
};

class [[= MaterialProxyName{ .name = "Dummy" } ]] CDummyMaterialProxy : public IMaterialProxy
{
public:
	CDummyMaterialProxy();
	~CDummyMaterialProxy() noexcept;
	bool Init_Impl( IMaterial *pMaterial, KeyValues *pKeyValues );
	void OnBind_Impl( void *pC_BaseEntity );
	IMaterial *GetMaterial_Impl() { return nullptr; }
};

class [[= MaterialProxyName{ .name = "EntityOrigin" } ]] CEntityOriginMaterialProxy : public CEntityMaterialProxy
{
public:
	CEntityOriginMaterialProxy()
	{
		m_pMaterial = nullptr;
		m_pOriginVar = nullptr;
	}
	~CEntityOriginMaterialProxy()
	{
	}
	bool Init_Impl( IMaterial *pMaterial, KeyValues *pKeyValues )
	{
		m_pMaterial = pMaterial;
		bool found;
		m_pOriginVar = m_pMaterial->FindVar( "$entityorigin", &found );
		if( !found )
		{
			m_pOriginVar = nullptr;
			return false;
		}
		return true;
	}
	void OnBindEntity_Impl( CBaseEntity *pC_BaseEntity )
	{
		const Vector &origin = pC_BaseEntity->GetAbsOrigin();
		m_pOriginVar->SetVecValue( origin.x, origin.y, origin.z );
	}

	IMaterial *GetMaterial_Impl()
	{
		return m_pMaterial;
	}

public:
	IMaterial *m_pMaterial;
	IMaterialVar *m_pOriginVar;
};

extern std::vector< EHANDLE > g_SmokeGrenadeHandles;
inline constexpr auto SMOKE_PROXY_RADIUS_SQUARED = 30000; //approx smoke radius ^2
extern ConVar cl_debug_smoke_proxy;

class [[= MaterialProxyName{ .name = "SmokeOrigin" } ]] CSmokeOriginMaterialProxy : public CEntityMaterialProxy
{
public:
	CSmokeOriginMaterialProxy()
	{
		m_pMaterial = nullptr;
		m_pOriginVar = nullptr;

	}
	~CSmokeOriginMaterialProxy()
	{
	}
	bool Init_Impl( IMaterial *pMaterial, KeyValues *pKeyValues )
	{
		m_pMaterial = pMaterial;
		bool found;
		m_pOriginVar = m_pMaterial->FindVar( "$BlendWithSmokeGrenadePosEntity", &found );
		if( !found )
		{
			m_pOriginVar = nullptr;
			return false;
		}
		m_pSmokeOriginVar = m_pMaterial->FindVar( "$BlendWithSmokeGrenadePosSmoke", &found );
		if( !found )
		{
			m_pSmokeOriginVar = nullptr;
			return false;
		}
		return true;
	}
	void OnBindEntity_Impl( CBaseEntity *pC_BaseEntity )
	{
		if ( !std::ssize( g_SmokeGrenadeHandles ) )
		{
			m_pSmokeOriginVar->SetVecValue( 0, 0, 0 );
			return;
		}

		CBaseAnimating *pBaseAnimating = pC_BaseEntity ? pC_BaseEntity->GetBaseAnimating() : nullptr;
		if ( pBaseAnimating )
		{
			CStudioHdr *pHdr = pBaseAnimating->GetModelPtr();
			if ( pHdr )
			{
				matrix3x4_t matTemp;
				AngleMatrix( pC_BaseEntity->GetAbsAngles(), matTemp );

				Vector vecWorldRelativeIllumPos;
				VectorRotate( pHdr->illumposition(), matTemp, vecWorldRelativeIllumPos );

				Vector origin = pC_BaseEntity->GetAbsOrigin() + vecWorldRelativeIllumPos;
				m_pOriginVar->SetVecValue( origin.x, origin.y, origin.z );

				Vector vecClosestGrenadePos;
				vecClosestGrenadePos.Init();

				//find closest smoke grenade
				float flClosestDist = SMOKE_PROXY_RADIUS_SQUARED;
				for ( int i = 0; i < std::ssize( g_SmokeGrenadeHandles ); i++ )
				{
					CBaseCSGrenadeProjectile *pGrenade = static_cast< CBaseCSGrenadeProjectile* >( g_SmokeGrenadeHandles[i].Get() );

					if ( !pGrenade )
						continue;

					float flTemp = pGrenade->GetAbsOrigin().DistToSqr( origin - Vector(0,0,69) );
					if ( flTemp < flClosestDist )
					{
						flClosestDist = flTemp;
						vecClosestGrenadePos = pGrenade->GetAbsOrigin() + Vector(0,0,69);
					}
				}

				m_pSmokeOriginVar->SetVecValue( vecClosestGrenadePos.x, vecClosestGrenadePos.y, vecClosestGrenadePos.z );

				if ( cl_debug_smoke_proxy.GetBool() )
				{
					debugoverlay->AddBoxOverlay( origin, Vector(-1,-1,-1), Vector(1,1,1), QAngle(0,0,0), 255,0,0,0, 0 );
					if ( flClosestDist < SMOKE_PROXY_RADIUS_SQUARED )
					{
						debugoverlay->AddLineOverlay( origin, vecClosestGrenadePos, 255,0,0, true, 0 );
					}
				}
			}
		}
	}

	IMaterial *GetMaterial_Impl()
	{
		return m_pMaterial;
	}

public:
	IMaterial *m_pMaterial;
	IMaterialVar *m_pOriginVar;
	IMaterialVar *m_pSmokeOriginVar;
};

class [[= MaterialProxyName{ .name = "EntityOriginAlyx" } ]] CEntityOriginAlyxMaterialProxy : public CEntityMaterialProxy
{
public:
	CEntityOriginAlyxMaterialProxy()
	{
		m_pMaterial = nullptr;
		m_pOriginVar = nullptr;
	}
	~CEntityOriginAlyxMaterialProxy()
	{
	}
	bool Init_Impl( IMaterial *pMaterial, KeyValues *pKeyValues )
	{
		m_pMaterial = pMaterial;
		bool found;
		m_pOriginVar = m_pMaterial->FindVar( "$entityorigin", &found );
		if( !found )
		{
			m_pOriginVar = nullptr;
			return false;
		}
		return true;
	}
	void OnBindEntity_Impl( CBaseEntity *pC_BaseEntity )
	{
		const Vector &origin = pC_BaseEntity->GetAbsOrigin();
		m_pOriginVar->SetVecValue( origin.x - 15.0f, origin.y, origin.z );
	}

	IMaterial *GetMaterial_Impl()
	{
		return m_pMaterial;
	}

public:
	IMaterial *m_pMaterial;
	IMaterialVar *m_pOriginVar;
};

class [[= MaterialProxyName{ .name = "Ep1IntroVortRefract" } ]] CEp1IntroVortRefractMaterialProxy : public CEntityMaterialProxy
{
public:
	CEp1IntroVortRefractMaterialProxy()
	{
		m_pMaterial = nullptr;
		m_pOriginVar = nullptr;
	}
	~CEp1IntroVortRefractMaterialProxy()
	{
	}
	bool Init_Impl( IMaterial *pMaterial, KeyValues *pKeyValues )
	{
		m_pMaterial = pMaterial;
		bool found;
		m_pOriginVar = m_pMaterial->FindVar( "$refractamount", &found );
		if( !found )
		{
			m_pOriginVar = nullptr;
			return false;
		}
		return true;
	}
	void OnBindEntity_Impl( CBaseEntity *pC_BaseEntity )
	{
		if ( m_pOriginVar != nullptr)
		{
			float flTmp = ( 1.0f - m_pOriginVar->GetFloatValue() );
			flTmp *= flTmp;
			flTmp *= flTmp;
			flTmp = ( 1.0f - flTmp ) * 0.25f;
			m_pOriginVar->SetFloatValue( flTmp );
		}
	}

	IMaterial *GetMaterial_Impl()
	{
		return m_pMaterial;
	}

public:
	IMaterial *m_pMaterial;
	IMaterialVar *m_pOriginVar;
};

extern ConVar r_RainHack;

extern CHandle<CClient_Precipitation> g_pPrecipHackEnt;

class CPrecipHack : public CAutoGameSystemPerFrame
{
public:
	explicit CPrecipHack( char const *name );

	void LevelInitPostEntity_Impl();
	
	void LevelShutdownPreEntity_Impl()
	{
		if ( r_RainHack.GetInt() && g_pPrecipHackEnt )
		{
			UTIL_Remove( g_pPrecipHackEnt );
		}
		m_bLevelInitted = false;
	}

	void Update_Impl( float frametime )
	{
		// Handle changes to the cvar at runtime.
		if ( m_bLevelInitted )
		{
			if ( r_RainHack.GetInt() && !g_pPrecipHackEnt )
				LevelInitPostEntity();
			else if ( !r_RainHack.GetInt() && g_pPrecipHackEnt )
				LevelShutdownPreEntity();
		}
	}

	bool m_bLevelInitted;
};
