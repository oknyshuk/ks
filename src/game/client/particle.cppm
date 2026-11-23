// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation
// Copyright (c) Valve Corporation

module;
#include "bspflags.h"
#include "const.h"
#include "vphysics_interface.h"
#include "client_class.h"
#include "declare_class.h"
#include "reflect_annotations.h"
#include "reflect_recvtable.h"
#include "irecipientfilter.h"
#include "particles/particles.h"
#include "string_t.h"
#include "dt_recv.h"
#include "edict.h"
#include "iclientrenderable.h"
#include "cdll_client_int.h"
#include "reflect_predmap.h"
#include "networkvar.h"
#include "predictable_entity.h"
#include "materialsystem/imaterial.h"
#include "materialsystem/imaterialproxy.h"
#include "materialsystem/imaterialvar.h"
#include "imaterialproxydict.h"
#include "dlight.h"
#include "iefx.h"
#include "smoke_fog_overlay.h"
#include "datacache/iprecachesystem.h"
#include "te_effect_dispatch.h"
module ks.client:particle;

import ks.core.dbg;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.ssemath;
import ks.math.vector;
import ks.platform;
import ks.tier1.reflect_wirevar;
import ks.game.gamemovement;
import std;
import ks.tier1.closed_set;
import std.compat;
import ks.core.random;
import ks.core.vprof;
import ks.tier1.convar;
import ks.game.mapentities_shared;
import ks.game.shareddefs;
import ks.math.vmatrix;
import ks.tier1.createinterface;
import ks.tier1.registry;
import ks.tier1.strtools;
import ks.tier1.intrusive_ptr;
import ks.tier1.keyvalues;
import ks.core.basetypes;
import ks.core.platform;
import ks.tier1.exprevaluator;
import ks.tier1.vector_ops;
import ks.core.types;
import ks.tier1.fmtstr;
import ks.tier1.interfaces;
import ks.tier1.tracked_ref;
import :achievements_and_stats_interface;
import :core_types;
import :cstrike15.cs_player_shared;
import :effects;
import :entity;
import :entity_core;
import :game_system;
import :particles;
import :precache;

// The entity classes of particle.cpp (a partition, so the closed set of entity kinds can see them).

inline constexpr auto MAX_FIRE_EMITTERS = 128;

class CParticleFire : public CBaseParticleEntity, public IPrototypeAppEffect
{
	[[no_unique_address]] ks::kind_stamp< CParticleFire > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_ParticleFire", .base = false } ]]
	[[= ks::reflect::From<"m_vOrigin", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_vDirection", ks::reflect::Net{}>{} ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CParticleFire, CBaseParticleEntity );
	DECLARE_CLIENTCLASS();					

					CParticleFire();
					~CParticleFire() noexcept;

	class FireEmitter
	{
	public:
		Vector			m_Pos;
		TimedEvent		m_SpawnEvent;
		float			m_Lifetime;			// How long it's been emitting.
		unsigned char	m_DirectionsTested;	// 1 bit for each of g_Offsets.
	};

	class FireParticle : public Particle
	{
	public:
		Vector			m_StartPos;		// The particle moves from m_StartPos to (m_StartPos+m_Direction) over its lifetime.
		Vector			m_Direction;
		
		float			m_Lifetime;
		float			m_SpinAngle;
		unsigned char	m_iRamp;		// Which fire ramp are we using?
	};

// CBaseEntity.
public:

	void	OnDataChanged_Impl( DataUpdateType_t updateType );

// IPrototypeAppEffect.
public:
	void	Start_Impl(CParticleMgr *pParticleMgr, IPrototypeArgAccess *pArgs);

// IParticleEffect.
public:
	void	Update_Impl(float fTimeDelta);
	void RenderParticles_Impl( CParticleRenderIterator *pIterator );
	void SimulateParticles_Impl( CParticleSimulateIterator *pIterator );

public:
	CParticleMgr		*m_pParticleMgr;
	PMaterialHandle	m_MaterialHandle;

	// Controls where the initial fire goes.
	Vector			m_vOrigin;
	Vector			m_vDirection;

	TimedEvent		m_EmitterSpawn;
	FireEmitter		m_Emitters[MAX_FIRE_EMITTERS];
	int				m_nEmitters;

private:
					CParticleFire( const CParticleFire & );
};

class CParticleSmokeGrenade : public CBaseParticleEntity, public IPrototypeAppEffect
{
	[[no_unique_address]] ks::kind_stamp< CParticleSmokeGrenade > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_ParticleSmokeGrenade" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CParticleSmokeGrenade, CBaseParticleEntity );
	DECLARE_CLIENTCLASS();

					CParticleSmokeGrenade();
					~CParticleSmokeGrenade() noexcept;

private:
	
	class SmokeGrenadeParticle : public Particle
	{
	public:
		float				m_RotationSpeed;
		float				m_CurRotation;
		float				m_FadeAlpha;		// Set as it moves around.
		unsigned char		m_ColorInterp;		// Amount between min and max colors.
		unsigned char		m_Color[4];
	};

public:

	// Optional call. It will use defaults if you don't call this.
	void			SetParams(
		);

	// Call this to move the source..
	void			SetPos(const Vector &pos);

// CBaseEntity.
public:
	void	OnDataChanged_Impl( DataUpdateType_t updateType );

// IPrototypeAppEffect.
public:
	void	Start_Impl(CParticleMgr *pParticleMgr, IPrototypeArgAccess *pArgs);

// IParticleEffect.
public:
	void	Update_Impl(float fTimeDelta);
	void	RenderParticles_Impl( CParticleRenderIterator *pIterator );
	void	SimulateParticles_Impl( CParticleSimulateIterator *pIterator );
	void	NotifyRemove_Impl();
	void	GetParticlePosition( Particle *pParticle, Vector& worldpos );
	void	ClientThink_Impl();

// Proxies.
public:

	static void		RecvProxy_CurrentStage(  const CRecvProxyData *pData, void *pStruct, void *pOut );

private:

	// The SmokeEmitter represents a grid in 3D space.
	class SmokeParticleInfo
	{
	public:
		SmokeGrenadeParticle	*m_pParticle;
		int						m_TradeIndex;		// -1 if not exchanging yet.
		float					m_TradeClock;		// How long since they started trading.
		float					m_TradeDuration;	// How long the trade will take to finish.
		float					m_FadeAlpha;		// Calculated from nearby world geometry.
		unsigned char			m_Color[4];
	};

	void ApplyDynamicLight( const Vector &vParticlePos, Vector &color );
	void UpdateDynamicLightList( const Vector &vMins, const Vector &vMaxs );

	void UpdateSmokeTrail( float fTimeDelta );
	
	void UpdateParticleAndFindTrade( int iParticle, float fTimeDelta );
	void UpdateParticleDuringTrade( int iParticle, float flTimeDelta );

	inline int					GetSmokeParticleIndex(int x, int y, int z)	{return z*m_xCount*m_yCount+y*m_yCount+x;}
	inline SmokeParticleInfo*	GetSmokeParticleInfo(int x, int y, int z)	{return &m_SmokeParticleInfos[GetSmokeParticleIndex(x,y,z)];}
	inline void					GetParticleInfoXYZ(int index, int &x, int &y, int &z)
	{
		z = index / (m_xCount*m_yCount);
		int zIndex = z*m_xCount*m_yCount;
		y = (index - zIndex) / m_yCount;
		int yIndex = y*m_yCount;
		x = index - zIndex - yIndex;
	}

	inline bool					IsValidXYZCoords(int x, int y, int z)
	{
		return x >= 0 && y >= 0 && z >= 0 && x < m_xCount && y < m_yCount && z < m_zCount;
	}

	inline Vector				GetSmokeParticlePos(int x, int y, int z)	
	{
		return m_SmokeBasePos + 
			Vector( ((float)x / (m_xCount-1)) * m_SpacingRadius * 2 - m_SpacingRadius,
				((float)y / (m_yCount-1)) * m_SpacingRadius * 2 - m_SpacingRadius,
				((float)z / (m_zCount-1)) * m_SpacingRadius * 2 - m_SpacingRadius);
	}

	inline Vector				GetSmokeParticlePosIndex(int index)
	{
		int x, y, z;
		GetParticleInfoXYZ(index, x, y, z);
		return GetSmokeParticlePos(x, y, z);
	}

	inline const Vector&		GetPos()	{ return GetAbsOrigin(); }

	// Start filling the smoke volume (and stop the smoke trail).
	void						FillVolume();

// State variables from server.
public:
	
	[[= ks::reflect::Net{} ]]
	[[= ks::reflect::Proxy<RecvProxy_CurrentStage, ks::reflect::WireSide::Recv>{} ]] unsigned char		m_CurrentStage;
	Vector				m_SmokeBasePos;

	// What time the effect was initially created
	[[= ks::reflect::As{ FIELD_TIME } ]] [[= ks::reflect::Net{} ]] float				m_flSpawnTime;

	// It will fade out during this time.
	[[= ks::reflect::Net{} ]] float				m_FadeStartTime;
	[[= ks::reflect::Net{} ]] float				m_FadeEndTime;
	float				m_FadeAlpha;	// Calculated from the fade start/end times each frame.

	// Color driven by grenade weapon description.
	[[= ks::reflect::Net{} ]] Vector				m_MinColor;
	[[= ks::reflect::Net{} ]] Vector				m_MaxColor;

	// Used during rendering.. active dlights.
	class CActiveLight
	{
	public:
		Vector m_vColor;
		Vector m_vOrigin;
		float m_flRadiusSqr;
	};
	CActiveLight		m_ActiveLights[MAX_DLIGHTS];
	int					m_nActiveLights;

private:
						CParticleSmokeGrenade( const CParticleSmokeGrenade & );

	bool				m_bStarted;
	bool				m_bVolumeFilled;
	PMaterialHandle		m_MaterialHandles[NUM_MATERIAL_HANDLES];

	SmokeParticleInfo	m_SmokeParticleInfos[NUM_PARTICLES_PER_DIMENSION*NUM_PARTICLES_PER_DIMENSION*NUM_PARTICLES_PER_DIMENSION];
	int					m_xCount, m_yCount, m_zCount;
	float				m_SpacingRadius;

	float				m_ExpandTimeCounter;	// How long since we started expanding.	
	float				m_ExpandRadius;			// How large is our radius.

	EmbeddedEntity< CSmokeTrail >	m_SmokeTrail;
};

class CParticleSystem : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CParticleSystem > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_ParticleSystem", .base = false } ]]
	[[= ks::reflect::From<"m_vecNetworkOrigin", ks::reflect::Net{ .wire = "m_vecOrigin" }>{} ]]
	[[= ks::reflect::From<"m_fEffects", ks::reflect::Net{}, RecvProxy_EffectFlags>{} ]]
	[[= ks::reflect::From<"m_hOwnerEntity", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_hNetworkMoveParent", ks::reflect::Net{ .wire = "moveparent" }, RecvProxy_IntToMoveParent>{} ]]
	[[= ks::reflect::From<"m_iParentAttachment", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_angNetworkAngles", ks::reflect::Net{ .enc = ks::reflect::WireEnc::QAngles, .wire = "m_angRotation" }>{} ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CParticleSystem, CBaseEntity );
public:
	DECLARE_CLIENTCLASS();

	CParticleSystem( void );

	void PreDataUpdate_Impl( DataUpdateType_t updateType );
	void PostDataUpdate_Impl( DataUpdateType_t updateType );
	void ClientThink_Impl( void );

public:
	~CParticleSystem() noexcept;	// public: DestroyEntity deletes it as its own class
protected:

	[[= ks::reflect::Net{} ]] int			m_iEffectIndex;
	[[= ks::reflect::Net{} ]] int			m_nStopType;
	[[= ks::reflect::Net{} ]] bool		m_bActive;
	bool		m_bOldActive;
	[[= ks::reflect::Net{} ]] float		m_flStartTime;	// Time at which the effect started
	[[= ks::reflect::Net{} ]] char		m_szSnapshotFileName[ MAX_PATH ];

	//server controlled control points (variables in particle effects instead of literal follow points)
	[[= ks::reflect::Net{} ]] Vector		m_vServerControlPoints[4];
	[[= ks::reflect::Net{} ]] uint8		m_iServerControlPointAssignments[4];

	ks::tracked_ref< CNewParticleEffect > m_pEffect;
	CParticleSnapshot *m_pSnapshot;

	enum { kMAXCONTROLPOINTS = 63 }; ///< actually one less than the total number of cpoints since 0 is assumed to be me

	// stop types
	enum 
	{
		STOP_NORMAL = 0,
		STOP_DESTROY_IMMEDIATELY,
		STOP_PLAY_ENDCAP,
		NUM_STOP_TYPES
	};
	
	[[= ks::reflect::Net{} ]] EHANDLE		m_hControlPointEnts[kMAXCONTROLPOINTS];
	//	SendPropArray3( SENDINFO_ARRAY3(m_iControlPointParents), SendPropInt( SENDINFO_ARRAY(m_iControlPointParents), 3, SPROP_UNSIGNED ) ),
	[[= ks::reflect::Net{} ]] unsigned char m_iControlPointParents[kMAXCONTROLPOINTS];
};

class [[= MaterialProxyName{ .name = "ParticleSphereProxy" } ]] ParticleSphereProxy : public IMaterialProxy
{
// IMaterialProxy overrides.
public:
	ParticleSphereProxy()
	{
	}

	~ParticleSphereProxy() 
	{
	}
	
	bool Init_Impl( IMaterial *pMaterial, KeyValues *pKeyValues )
	{
		m_pLightPosition = pMaterial->FindVar( "$light_position", nullptr, false );
		m_pLightColor = pMaterial->FindVar( "$light_color", nullptr, false );
		return true;
	}

	void OnBind_Impl( void *pvParticleMgr )
	{
		if( !pvParticleMgr )
			return;

		CParticleMgr *pMgr = (CParticleMgr*)pvParticleMgr;
		CParticleLightInfo info;
		pMgr->GetDirectionalLightInfo( info );

		// Transform the light into camera space.
		Vector vTransformedPos = pMgr->GetModelView() * info.m_vPos;
		if ( m_pLightPosition )
			m_pLightPosition->SetVecValue( vTransformedPos.Base(), 3 );

		if ( m_pLightColor )
		{
			Vector vTotalColor = info.m_vColor * info.m_flIntensity;
			m_pLightColor->SetVecValue( vTotalColor.Base(), 3 );
		}
	}


	IMaterial *GetMaterial_Impl()
	{
		IMaterialVar *pVar = m_pLightPosition ? m_pLightPosition : m_pLightColor;
		if ( !pVar )
			return nullptr;
		return pVar->GetOwningMaterial();
	}

public:

	IMaterialVar	*m_pLightPosition;
	IMaterialVar	*m_pLightColor;
};
