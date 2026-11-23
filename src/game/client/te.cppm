// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

module;
#include "const.h"
#include "irecipientfilter.h"
#include "shattersurfacetypes.h"
#include "client_class.h"
#include "declare_class.h"
#include "reflect_annotations.h"
#include "reflect_recvtable.h"
#include "cmodel.h"
#include "vphysics_interface.h"
#include "dlight.h"
#include "edict.h"
#include "datacache/iprecachesystem.h"
#include "networkstringtabledefs.h"
#include "te_effect_dispatch.h"
#include "engine/ivmodelinfo.h"
#include "tier2/resourceprecacher.h"
module ks.client:te;

import ks.core.basetypes;
import ks.core.types;
import ks.math.compressed_vector;
import ks.math.vector;
import ks.platform;
import ks.tier1.exprevaluator;
import ks.tier1.keyvalues;
import ks.tier1.reflect_wirevar;
import ks.game.mapentities_shared;
import ks.game.shareddefs;
import ks.core.vprof;
import ks.game.tempentity;
import ks.core.dbg;
import ks.core.color;
import ks.game.gamemovement;
import ks.math.mathlib;
import ks.tier1.intrusive_ptr;
import ks.core.platform;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import ks.tier1.map_ops;
import std;
import std.compat;
import ks.core.wchartypes;
import ks.tier1.convar;
import ks.tier1.registry;
import :achievements_and_stats_interface;
import :core_types;
import :effects;
import :entity_core;
import :entity_kinds;
import :precache;
import :shared_defs;

// The classes of te.cpp that a closed set lists (a partition, so the set can see them).

inline constexpr auto MAX_SPLINE_POINTS = 16;

class CTEMetalSparks : public CBaseTempEntity
{
	[[= ks::reflect::NetTable{ .name = "DT_TEMetalSparks", .base = false } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLIENTCLASS();

					CTEMetalSparks( void );
	~CTEMetalSparks() noexcept;

	void	PostDataUpdate_Impl( DataUpdateType_t updateType );

	void	Precache_Impl( void );

public:
	[[= ks::reflect::Net{} ]] Vector			m_vecPos;
	[[= ks::reflect::Net{} ]] Vector			m_vecDir;

	const struct model_t *m_pModel;
};

class CTEArmorRicochet : public CTEMetalSparks
{
	[[= ks::reflect::NetTable{ .name = "DT_TEArmorRicochet" } ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CTEArmorRicochet, CTEMetalSparks );
public:
	DECLARE_CLIENTCLASS();
	void	PostDataUpdate_Impl( DataUpdateType_t updateType );
};

class CTEBeamEntPoint : public CTEBaseBeam
{
	[[= ks::reflect::NetTable{ .name = "DT_TEBeamEntPoint" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTEBeamEntPoint, CTEBaseBeam );
	DECLARE_CLIENTCLASS();

					CTEBeamEntPoint( void );
	~CTEBeamEntPoint() noexcept;

	void	PostDataUpdate_Impl( DataUpdateType_t updateType );

public:
	[[= ks::reflect::Net{} ]] int				m_nStartEntity;
	[[= ks::reflect::Net{} ]] int				m_nEndEntity;
	[[= ks::reflect::Net{} ]] Vector			m_vecStartPoint;
	[[= ks::reflect::Net{} ]] Vector			m_vecEndPoint;
};

class CTEBeamEnts : public CTEBaseBeam
{
	[[= ks::reflect::NetTable{ .name = "DT_TEBeamEnts" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTEBeamEnts, CTEBaseBeam );
	DECLARE_CLIENTCLASS();

					CTEBeamEnts( void );
	~CTEBeamEnts() noexcept;

	void	PostDataUpdate_Impl( DataUpdateType_t updateType );

public:
	[[= ks::reflect::Net{} ]] int				m_nStartEntity;
	[[= ks::reflect::Net{} ]] int				m_nEndEntity;
};

class CTEBeamFollow : public CTEBaseBeam
{
	[[= ks::reflect::NetTable{ .name = "DT_TEBeamFollow" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTEBeamFollow, CTEBaseBeam );
	DECLARE_CLIENTCLASS();

					CTEBeamFollow( void );
	~CTEBeamFollow() noexcept;

	void	PostDataUpdate_Impl( DataUpdateType_t updateType );
	
public:

	[[= ks::reflect::Net{} ]] int m_iEntIndex;
};

class CTEBeamLaser : public CTEBaseBeam
{
	[[= ks::reflect::NetTable{ .name = "DT_TEBeamLaser" } ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CTEBeamLaser, CTEBaseBeam );
public:
	DECLARE_CLIENTCLASS();

	CTEBeamLaser( void );
	~CTEBeamLaser() noexcept;

	void	PostDataUpdate_Impl( DataUpdateType_t updateType );

public:
	[[= ks::reflect::Net{} ]] int				m_nStartEntity;
	[[= ks::reflect::Net{} ]] int				m_nEndEntity;
};

class CTEBeamPoints : public CTEBaseBeam
{
	[[= ks::reflect::NetTable{ .name = "DT_TEBeamPoints" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTEBeamPoints, CTEBaseBeam );
	DECLARE_CLIENTCLASS();

					CTEBeamPoints( void );
	~CTEBeamPoints() noexcept;

	void	PostDataUpdate_Impl( DataUpdateType_t updateType );

public:
	[[= ks::reflect::Net{} ]] Vector			m_vecStartPoint;
	[[= ks::reflect::Net{} ]] Vector			m_vecEndPoint;
};

class CTEBeamRing : public CTEBaseBeam
{
	[[= ks::reflect::NetTable{ .name = "DT_TEBeamRing" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTEBeamRing, CTEBaseBeam );
	DECLARE_CLIENTCLASS();

					CTEBeamRing( void );
	~CTEBeamRing() noexcept;

	void	PostDataUpdate_Impl( DataUpdateType_t updateType );

public:
	[[= ks::reflect::Net{} ]] int				m_nStartEntity;
	[[= ks::reflect::Net{} ]] int				m_nEndEntity;
};

class CTEBeamRingPoint : public CTEBaseBeam
{
	[[= ks::reflect::NetTable{ .name = "DT_TEBeamRingPoint" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTEBeamRingPoint, CTEBaseBeam );
	DECLARE_CLIENTCLASS();

					CTEBeamRingPoint( void );
	~CTEBeamRingPoint() noexcept;

	void	PostDataUpdate_Impl( DataUpdateType_t updateType );

public:
	[[= ks::reflect::Net{} ]] Vector			m_vecCenter;
	[[= ks::reflect::Net{} ]] float			m_flStartRadius;
	[[= ks::reflect::Net{} ]] float			m_flEndRadius;
};

class CTEBeamSpline : public CBaseTempEntity
{
	[[= ks::reflect::NetTable{ .name = "DT_TEBeamSpline", .base = false } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTEBeamSpline, CBaseTempEntity );
	DECLARE_CLIENTCLASS();

					CTEBeamSpline( void );
	~CTEBeamSpline() noexcept;

	void	PostDataUpdate_Impl( DataUpdateType_t updateType );

public:
	[[= ks::reflect::Net{ .varlen = true } ]] Vector			m_vecPoints[ MAX_SPLINE_POINTS ];
	[[= ks::reflect::Net{} ]] int				m_nPoints;
};

class CTEBloodSprite : public CBaseTempEntity
{
	[[= ks::reflect::NetTable{ .name = "DT_TEBloodSprite", .base = false } ]]
	[[= ks::reflect::From<"r", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"g", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"b", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"a", ks::reflect::Net{}>{} ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTEBloodSprite, CBaseTempEntity );
	DECLARE_CLIENTCLASS();

					CTEBloodSprite( void );
	~CTEBloodSprite() noexcept;

	void	PostDataUpdate_Impl( DataUpdateType_t updateType );

public:
	[[= ks::reflect::Net{} ]] Vector			m_vecOrigin;
	[[= ks::reflect::Net{} ]] Vector			m_vecDirection;
	int				r, g, b, a;
	[[= ks::reflect::Net{} ]] int				m_nDropModel;
	[[= ks::reflect::Net{} ]] int				m_nSprayModel;
	[[= ks::reflect::Net{} ]] int				m_nSize;
};

class CTEBloodStream : public CTEParticleSystem
{
	[[= ks::reflect::NetTable{ .name = "DT_TEBloodStream" } ]]
	[[= ks::reflect::From<"r", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"g", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"b", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"a", ks::reflect::Net{}>{} ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTEBloodStream, CTEParticleSystem );
	DECLARE_CLIENTCLASS();

					CTEBloodStream( void );
	~CTEBloodStream() noexcept;

	void	PostDataUpdate_Impl( DataUpdateType_t updateType );

public:
	[[= ks::reflect::Net{} ]] Vector			m_vecDirection;
	int				r, g, b, a;
	[[= ks::reflect::Net{} ]] int				m_nAmount;
};

class CTEBreakModel : public CBaseTempEntity
{
	[[= ks::reflect::NetTable{ .name = "DT_TEBreakModel" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTEBreakModel, CBaseTempEntity );
	DECLARE_CLIENTCLASS();

					CTEBreakModel( void );
	~CTEBreakModel() noexcept;

	void	PostDataUpdate_Impl( DataUpdateType_t updateType );

public:
	[[= ks::reflect::Net{} ]] Vector			m_vecOrigin;
	[[= ks::reflect::Net{ .index = 2 } ]] [[= ks::reflect::Net{ .index = 1 } ]] [[= ks::reflect::Net{ .index = 0 } ]] QAngle			m_angRotation;
	[[= ks::reflect::Net{} ]] Vector			m_vecSize;
	[[= ks::reflect::Net{} ]] Vector			m_vecVelocity;
	[[= ks::reflect::Net{} ]] int				m_nRandomization;
	[[= ks::reflect::Net{} ]] int				m_nModelIndex;
	[[= ks::reflect::Net{} ]] int				m_nCount;
	[[= ks::reflect::Net{} ]] float			m_fTime;
	[[= ks::reflect::Net{} ]] int				m_nFlags;
};

class CTEBSPDecal : public CBaseTempEntity
{
	[[= ks::reflect::NetTable{ .name = "DT_TEBSPDecal" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTEBSPDecal, CBaseTempEntity );
	DECLARE_CLIENTCLASS();

					CTEBSPDecal( void );
	~CTEBSPDecal() noexcept;

	void	PostDataUpdate_Impl( DataUpdateType_t updateType );

	void	Precache_Impl( void );

public:
	[[= ks::reflect::Net{} ]] Vector			m_vecOrigin;
	[[= ks::reflect::Net{} ]] int				m_nEntity;
	[[= ks::reflect::Net{} ]] int				m_nIndex;
};

class CTEBubbles : public CBaseTempEntity
{
	[[= ks::reflect::NetTable{ .name = "DT_TEBubbles" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTEBubbles, CBaseTempEntity );
	DECLARE_CLIENTCLASS();

					CTEBubbles( void );
	~CTEBubbles() noexcept;

	void	PostDataUpdate_Impl( DataUpdateType_t updateType );

public:
	[[= ks::reflect::Net{} ]] Vector			m_vecMins;
	[[= ks::reflect::Net{} ]] Vector			m_vecMaxs;
	[[= ks::reflect::Net{} ]] float			m_fHeight;
	[[= ks::reflect::Net{} ]] int				m_nModelIndex;
	[[= ks::reflect::Net{} ]] int				m_nCount;
	[[= ks::reflect::Net{} ]] float			m_fSpeed;
};

class CTEBubbleTrail : public CBaseTempEntity
{
	[[= ks::reflect::NetTable{ .name = "DT_TEBubbleTrail" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTEBubbleTrail, CBaseTempEntity );
	DECLARE_CLIENTCLASS();

					CTEBubbleTrail( void );
	~CTEBubbleTrail() noexcept;

	void	PostDataUpdate_Impl( DataUpdateType_t updateType );

public:
	[[= ks::reflect::Net{} ]] Vector			m_vecMins;
	[[= ks::reflect::Net{} ]] Vector			m_vecMaxs;
	[[= ks::reflect::Net{} ]] float			m_flWaterZ;
	[[= ks::reflect::Net{} ]] int				m_nModelIndex;
	[[= ks::reflect::Net{} ]] int				m_nCount;
	[[= ks::reflect::Net{} ]] float			m_fSpeed;
};

class CTEClientProjectile : public CBaseTempEntity
{
	[[= ks::reflect::NetTable{ .name = "DT_TEClientProjectile" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTEClientProjectile, CBaseTempEntity );
	DECLARE_CLIENTCLASS();

	CTEClientProjectile( void );
	~CTEClientProjectile() noexcept;

	void	PostDataUpdate_Impl( DataUpdateType_t updateType );

public:
	[[= ks::reflect::Net{} ]] Vector m_vecOrigin;
	[[= ks::reflect::Net{} ]] Vector m_vecVelocity;
	[[= ks::reflect::Net{} ]] int m_nModelIndex;
	[[= ks::reflect::Net{} ]] int m_nLifeTime;
	[[= ks::reflect::Net{} ]] EHANDLE m_hOwner;
};

class CTEDecal : public CBaseTempEntity
{
	[[= ks::reflect::NetTable{ .name = "DT_TEDecal" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTEDecal, CBaseTempEntity );
	DECLARE_CLIENTCLASS();

					CTEDecal( void );
	~CTEDecal() noexcept;

	void	PostDataUpdate_Impl( DataUpdateType_t updateType );

	void	Precache_Impl( void );

public:
	[[= ks::reflect::Net{} ]] Vector			m_vecOrigin;
	[[= ks::reflect::Net{} ]] Vector			m_vecStart;
	[[= ks::reflect::Net{} ]] int				m_nEntity;
	[[= ks::reflect::Net{} ]] int				m_nHitbox;
	[[= ks::reflect::Net{} ]] int				m_nIndex;
};

class CTEDynamicLight : public CBaseTempEntity
{
	[[= ks::reflect::NetTable{ .name = "DT_TEDynamicLight" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTEDynamicLight, CBaseTempEntity );
	DECLARE_CLIENTCLASS();

					CTEDynamicLight( void );
	~CTEDynamicLight() noexcept;

	void	PostDataUpdate_Impl( DataUpdateType_t updateType );

public:
	[[= ks::reflect::Net{} ]] Vector			m_vecOrigin;
	[[= ks::reflect::Net{} ]] float			m_fRadius;
	[[= ks::reflect::Net{} ]] int				r;
	[[= ks::reflect::Net{} ]] int				g;
	[[= ks::reflect::Net{} ]] int				b;
	[[= ks::reflect::Net{} ]] int				exponent;
	[[= ks::reflect::Net{} ]] float			m_fTime;
	[[= ks::reflect::Net{} ]] float			m_fDecay;
};

class CTEEffectDispatch : public CBaseTempEntity
{
	[[= ks::reflect::NetTable{ .name = "DT_TEEffectDispatch" } ]]
	[[= ks::reflect::FromTable<"m_EffectData", &REFERENCE_RECV_TABLE( DT_EffectData )>{} ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTEEffectDispatch, CBaseTempEntity );
	DECLARE_CLIENTCLASS();

					CTEEffectDispatch( void );
	~CTEEffectDispatch() noexcept;

	void	PostDataUpdate_Impl( DataUpdateType_t updateType );

public:
CEffectData m_EffectData;
};

class CTEEnergySplash : public CBaseTempEntity
{
	[[= ks::reflect::NetTable{ .name = "DT_TEEnergySplash", .base = false } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLIENTCLASS();

					CTEEnergySplash( void );
	~CTEEnergySplash() noexcept;

	void	PostDataUpdate_Impl( DataUpdateType_t updateType );

	void	Precache_Impl( void );

public:
	[[= ks::reflect::Net{} ]] Vector			m_vecPos;
	[[= ks::reflect::Net{} ]] Vector			m_vecDir;
	[[= ks::reflect::Net{} ]] bool			m_bExplosive;

	const struct model_t *m_pModel;
};

class CTEExplosion : public CTEParticleSystem
{
	[[= ks::reflect::NetTable{ .name = "DT_TEExplosion" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTEExplosion, CTEParticleSystem );
	DECLARE_CLIENTCLASS();

					CTEExplosion( void );
	~CTEExplosion() noexcept;

	void	PostDataUpdate_Impl( DataUpdateType_t updateType );
	void RenderParticles( CParticleRenderIterator *pIterator );
	void SimulateParticles( CParticleSimulateIterator *pIterator );

public:
	void			AffectRagdolls( void );

	[[= ks::reflect::Net{} ]] int				m_nModelIndex;
	[[= ks::reflect::Net{} ]] float			m_fScale;
	[[= ks::reflect::Net{} ]] int				m_nFrameRate;
	[[= ks::reflect::Net{} ]] int				m_nFlags;
	[[= ks::reflect::Net{} ]] Vector			m_vecNormal;
	[[= ks::reflect::Net{} ]] char			m_chMaterialType;
	[[= ks::reflect::Net{} ]] int				m_nRadius;
	[[= ks::reflect::Net{} ]] int				m_nMagnitude;

	//CParticleCollision	m_ParticleCollision;
	CParticleMgr		*m_pParticleMgr;
	PMaterialHandle		m_MaterialHandle;
	bool			m_bShouldAffectRagdolls;
};

class CTEFizz : public CBaseTempEntity
{
	[[= ks::reflect::NetTable{ .name = "DT_TEFizz" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTEFizz, CBaseTempEntity );
	DECLARE_CLIENTCLASS();

					CTEFizz( void );
	~CTEFizz() noexcept;

	void	PostDataUpdate_Impl( DataUpdateType_t updateType );

public:
	[[= ks::reflect::Net{} ]] int				m_nEntity;
	[[= ks::reflect::Net{} ]] int				m_nModelIndex;
	[[= ks::reflect::Net{} ]] int				m_nDensity;
	[[= ks::reflect::Net{} ]] int				m_nCurrent;
};

class CTEFootprintDecal : public CBaseTempEntity
{
	[[= ks::reflect::NetTable{ .name = "DT_TEFootprintDecal" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTEFootprintDecal, CBaseTempEntity );
	DECLARE_CLIENTCLASS();

					CTEFootprintDecal( void );
	~CTEFootprintDecal() noexcept;

	void	PostDataUpdate_Impl( DataUpdateType_t updateType );

	void	Precache_Impl( void );

public:
	[[= ks::reflect::Net{} ]] Vector			m_vecOrigin;
	[[= ks::reflect::Net{} ]] Vector			m_vecDirection;
	Vector			m_vecStart;
	[[= ks::reflect::Net{} ]] int				m_nEntity;
	[[= ks::reflect::Net{} ]] int				m_nIndex;
	[[= ks::reflect::Net{} ]] char			m_chMaterialType;
};

class CTEShatterSurface : public CBaseTempEntity
{
	[[= ks::reflect::NetTable{ .name = "DT_TEShatterSurface" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTEShatterSurface, CBaseTempEntity );
	DECLARE_CLIENTCLASS();

	CTEShatterSurface( void );
	~CTEShatterSurface() noexcept;

	void	PostDataUpdate_Impl( DataUpdateType_t updateType );

public:
	[[= ks::reflect::Net{} ]] Vector					m_vecOrigin;
	[[= ks::reflect::Net{} ]] QAngle					m_vecAngles;
	[[= ks::reflect::Net{} ]] Vector					m_vecForce;
	[[= ks::reflect::Net{} ]] Vector					m_vecForcePos;
	[[= ks::reflect::Net{} ]] float					m_flWidth;
	[[= ks::reflect::Net{} ]] float					m_flHeight;
	[[= ks::reflect::Net{} ]] float					m_flShardSize;
	PMaterialHandle			m_pMaterialHandle;
	[[= ks::reflect::Net{} ]] int						m_nSurfaceType;
	[[= ks::reflect::Net{ .index = 2 } ]] [[= ks::reflect::Net{ .index = 1 } ]] [[= ks::reflect::Net{ .index = 0 } ]] byte					m_uchFrontColor[3];
	[[= ks::reflect::Net{ .index = 2 } ]] [[= ks::reflect::Net{ .index = 1 } ]] [[= ks::reflect::Net{ .index = 0 } ]] byte					m_uchBackColor[3];
};

class CTEGlowSprite : public CBaseTempEntity
{
	[[= ks::reflect::NetTable{ .name = "DT_TEGlowSprite" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTEGlowSprite, CBaseTempEntity );
	DECLARE_CLIENTCLASS();

					CTEGlowSprite( void );
	~CTEGlowSprite() noexcept;

	void	PostDataUpdate_Impl( DataUpdateType_t updateType );

public:
	[[= ks::reflect::Net{} ]] Vector			m_vecOrigin;
	[[= ks::reflect::Net{} ]] int				m_nModelIndex;
	[[= ks::reflect::Net{} ]] float			m_fScale;
	[[= ks::reflect::Net{} ]] float			m_fLife;
	[[= ks::reflect::Net{} ]] int				m_nBrightness;
};

class CTEImpact : public CBaseTempEntity
{
	[[= ks::reflect::NetTable{ .name = "DT_TEImpact" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTEImpact, CBaseTempEntity );
	
	DECLARE_CLIENTCLASS();

	CTEImpact( void );
	~CTEImpact() noexcept;

	void	PostDataUpdate_Impl( DataUpdateType_t updateType );
	void	Precache_Impl( void );

	void	PlayImpactSound( trace_t &tr );
	void	PerformCustomEffects( trace_t &tr, Vector &shotDir );
public:
	[[= ks::reflect::Net{} ]] Vector			m_vecOrigin;
	[[= ks::reflect::Net{} ]] Vector			m_vecNormal;
	[[= ks::reflect::Net{} ]] int				m_iType;
	[[= ks::reflect::Net{} ]] byte			m_ucFlags;
};

class CTEKillPlayerAttachments : public CBaseTempEntity
{
	[[= ks::reflect::NetTable{ .name = "DT_TEKillPlayerAttachments" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTEKillPlayerAttachments, CBaseTempEntity );
	DECLARE_CLIENTCLASS();

					CTEKillPlayerAttachments( void );
	~CTEKillPlayerAttachments() noexcept;

	void	PostDataUpdate_Impl( DataUpdateType_t updateType );

public:
	[[= ks::reflect::Net{} ]] int				m_nPlayer;
};

class CTELargeFunnel : public CTEParticleSystem
{
	[[= ks::reflect::NetTable{ .name = "DT_TELargeFunnel" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTELargeFunnel, CTEParticleSystem );
	DECLARE_CLIENTCLASS();

					CTELargeFunnel( void );
	~CTELargeFunnel() noexcept;

	void	PostDataUpdate_Impl( DataUpdateType_t updateType );

public:
	void			CreateFunnel( void );

	[[= ks::reflect::Net{} ]] int				m_nModelIndex;
	[[= ks::reflect::Net{} ]] int				m_nReversed;
};
