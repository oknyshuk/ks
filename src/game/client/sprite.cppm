// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2007 Valve Corporation

module;
#include "const.h"
#include "icliententity.h"
#include "materialsystem/imaterialvar.h"
#include "materialsystem/imesh.h"
#include "model_types.h"
#include "utils/common/scriplib.h"
#include "client_class.h"
#include "edict.h"
#include "engine/ivmodelinfo.h"
#include "baseentity.h"
#include "predictable_entity.h"
#include "reflect_predmap.h"
#include "reflect_recvtable.h"
#include "declare_class.h"
#include "reflect_annotations.h"
#include "reflect.h"
#include "tier2/beamsegdraw.h"
#include "reflect_datamap.h"
#include "filesystem.h"
#include "engine/IEngineSound.h"
#include "iclientrenderable.h"
#include "tier2/resourceprecacher.h"
#include "vphysics/constraints.h"
#include "te_effect_dispatch.h"
#include "materialsystem/MaterialSystemUtil.h"
#include "cdll_client_int.h"
#include "vphysics_interface.h"
#include "datamap.h"
// headers the original (pre-split) context of these declarations included
#include "ivrenderview.h"
#include "materialsystem/imaterialproxy.h"
#include "shattersurfacetypes.h"
#include "imaterialproxydict.h"
#include "shareddefs.h"
#include "networkvar.h"
#include "view_shared.h"
#include "soundinfo.h"

module ks.client:sprite;

import std;
import ks.tier1.closed_set;
import std.compat;
import ks.core.basetypes;
import ks.core.dbg;
import ks.core.types;
import ks.core.vprof;
import ks.game.entity_cast;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.vector;
import ks.math.vector2d;
import ks.platform;
import ks.tier1.convar;
import ks.tier1.exprevaluator;
import ks.tier1.iconvar;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import ks.tier1.keyvalues;
import ks.tier1.reflect_wirevar;
import ks.tier1.registry;
import ks.tier1.strtools;
import ks.game.mapentities_shared;
import ks.game.gamemovement;
import ks.game.shareddefs;
import ks.tier1.vector_ops;
import ks.core.platform;
import ks.core.numeric;
import ks.math.vector4d;
import ks.math.vmatrix;
import :achievements_and_stats_interface;
import :core_types;
import :effects;
import :entity_core;
import :game_system;
import :particles;
import :precache;

// The entity classes of sprite.cpp (a partition, so the closed set of entity kinds can see them).

inline constexpr auto STEAMJET_NUMRAMPS = 5;
inline constexpr auto SF_EMISSIVE = 0x00000001;

class CParticlePerformanceMonitor : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CParticlePerformanceMonitor > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_ParticlePerformanceMonitor" } ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CParticlePerformanceMonitor, CBaseEntity );
public:
	DECLARE_CLIENTCLASS();

	CParticlePerformanceMonitor();
	~CParticlePerformanceMonitor() noexcept;
	void	OnDataChanged_Impl( DataUpdateType_t updateType );

private:
	[[= ks::reflect::Net{} ]] bool m_bDisplayPerf;
	[[= ks::reflect::Net{} ]] bool m_bMeasurePerf;
private:
	CParticlePerformanceMonitor( const CParticlePerformanceMonitor & );
};

class CSteamJet : public CBaseParticleEntity, public IPrototypeAppEffect
{
	[[no_unique_address]] ks::kind_stamp< CSteamJet > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_SteamJet" } ]]
	[[= ks::reflect::From<"m_SpreadSpeed", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_Speed", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_StartSize", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_EndSize", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_Rate", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_JetLength", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_bEmit", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_bFaceLeft", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_nType", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_spawnflags", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_flRollSpeed", ks::reflect::Net{}>{} ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLIENTCLASS();
	DECLARE_CLASS( CSteamJet, CBaseParticleEntity );

	CSteamJet();
	~CSteamJet() noexcept;

	class SteamJetParticle : public Particle
	{
	public:
		Vector			m_Velocity;
		float			m_flRoll;
		float			m_flRollDelta;
		float			m_Lifetime;
		float			m_DieTime;
		unsigned char	m_uchStartSize;
		unsigned char	m_uchEndSize;
	};

	int IsEmissive( void ) { return ( m_spawnflags & SF_EMISSIVE ); }

//CBaseEntity
public:

	void	OnDataChanged_Impl( DataUpdateType_t updateType );

//IPrototypeAppEffect
public:
	void		Start_Impl(CParticleMgr *pParticleMgr, IPrototypeArgAccess *pArgs);
	bool		GetPropEditInfo_Impl(RecvTable **ppTable, void **ppObj);

//IParticleEffect
public:
	void	Update_Impl(float fTimeDelta);
	void RenderParticles_Impl( CParticleRenderIterator *pIterator );
	void SimulateParticles_Impl( CParticleSimulateIterator *pIterator );

//Stuff from the datatable
public:

	float			m_SpreadSpeed;
	float			m_Speed;
	float			m_StartSize;
	float			m_EndSize;
	float			m_Rate;
	float			m_JetLength;	// Length of the jet. Lifetime is derived from this.

	int				m_bEmit;		// Emit particles?
	int				m_nType;		// Type of particles to emit
	bool			m_bFaceLeft;	// For support of legacy env_steamjet entity, which faced left instead of forward.

	int				m_spawnflags;
	float			m_flRollSpeed;

private:

	void			UpdateLightingRamp();

private:

	// Stored the last time it updates the lighting ramp, so it can cache the values.
	Vector			m_vLastRampUpdatePos;
	QAngle			m_vLastRampUpdateAngles;

	float			m_Lifetime;		// Calculated from m_JetLength / m_Speed;

	// We sample the world to get these colors and ramp the particles.
	Vector			m_Ramps[STEAMJET_NUMRAMPS];

	CParticleMgr		*m_pParticleMgr;
	PMaterialHandle	m_MaterialHandle;
	TimedEvent		m_ParticleSpawn;

private:
					CSteamJet( const CSteamJet & );
};

class CSunlightShadowControl : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CSunlightShadowControl > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs (assert_definition, import_export_decl) declaring the
	// implicit special members of a module class lazily, e.g. under members_of() in the reflection emitters.
	CSunlightShadowControl();
private:
	[[= ks::reflect::NetTable{ .name = "DT_SunlightShadowControl" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CSunlightShadowControl, CBaseEntity );

	DECLARE_CLIENTCLASS();

	~CSunlightShadowControl() noexcept;

	void OnDataChanged_Impl( DataUpdateType_t updateType );
	void Spawn_Impl();
	bool ShouldDraw_Impl();

	void ClientThink_Impl();

private:
	[[= ks::reflect::Net{} ]] Vector m_shadowDirection;
	[[= ks::reflect::Net{} ]] bool m_bEnabled;
	[[= ks::reflect::Net{} ]] char m_TextureName[ MAX_PATH ];
	CTextureReference m_SpotlightTexture;
	[[= ks::reflect::Net{} ]] [[= ks::reflect::Proxy<RecvProxy_Int32ToColor32, ks::reflect::WireSide::Recv>{} ]] color32	m_LightColor;
	Vector m_CurrentLinearFloatLightColor;
	float m_flCurrentLinearFloatLightAlpha;
	[[= ks::reflect::Net{} ]] float m_flColorTransitionTime;
	[[= ks::reflect::Net{} ]] float m_flSunDistance;
	[[= ks::reflect::Net{} ]] float m_flFOV;
	[[= ks::reflect::Net{} ]] float m_flNearZ;
	[[= ks::reflect::Net{} ]] float m_flNorthOffset;
	[[= ks::reflect::Net{} ]] bool m_bEnableShadows;
	bool m_bOldEnableShadows;

	static ClientShadowHandle_t m_LocalFlashlightHandle;
};
