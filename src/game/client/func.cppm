// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

module;
#include "client_class.h"
#include "declare_class.h"
#include "engine/ivmodelinfo.h"
#include "ivrenderview.h"
#include "model_types.h"
#include "reflect_annotations.h"
#include "reflect_recvtable.h"
#include "icliententity.h"
#include "materialsystem/imaterialproxy.h"
#include "materialsystem/imaterialvar.h"
#include "materialsystem/imesh.h"
#include "materialsystem/itexture.h"
#include "shattersurfacetypes.h"
#include "imaterialproxydict.h"
#include "edict.h"
#include "irecipientfilter.h"
#include "const.h"
#include "reflect.h"
#include "predictable_entity.h"
#include "reflect_datamap.h"
#include "shareddefs.h"
#include "networkvar.h"
#include "view_shared.h"
#include "bspflags.h"
#include "vphysics_interface.h"
#include "cdll_client_int.h"
#include "soundinfo.h"
module ks.client:func;

import ks.math.mathlib;
import ks.platform;
import ks.tier1.reflect_wirevar;
import ks.game.gamemovement;
import ks.game.mapentities_shared;
import ks.game.shareddefs;
import ks.core.dbg;
import ks.math.compressed_vector;
import ks.math.vector;
import ks.math.vector2d;
import ks.tier1.convar;
import ks.tier1.interfaces;
import ks.tier1.keyvalues;
import ks.tier1.strtools;
import std;
import ks.tier1.closed_set;
import std.compat;
import ks.core.basetypes;
import ks.game.entity_cast;
import ks.math.vmatrix;
import ks.core.random;
import ks.core.vprof;
import ks.game.func_dust_shared;
import ks.tier1.vector_ops;
import ks.math.ssemath;
import ks.tier1.createinterface;
import ks.core.platform;
import :achievements_and_stats_interface;
import :brush;
import :core_types;
import :effects;
import :entity;
import :entity_core;
import :entity_list;
import :particles;
import :precache;
import :sprite;

// The entity classes of func.cpp (a partition, so the closed set of entity kinds can see them).


class CFuncAreaPortalWindow : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CFuncAreaPortalWindow > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs (assert_definition, import_export_decl) declaring the
	// implicit special members of a module class lazily, e.g. under members_of() in the reflection emitters.
	CFuncAreaPortalWindow();
	~CFuncAreaPortalWindow() noexcept;
private:
	[[= ks::reflect::NetTable{ .name = "DT_FuncAreaPortalWindow" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLIENTCLASS();
	DECLARE_CLASS( CFuncAreaPortalWindow, CBaseEntity );

// Overrides.
public:
	RenderableTranslucencyType_t ComputeTranslucencyType_Impl( void );
	int		DrawModel_Impl( int flags, const RenderableInstance_t &instance );
	bool	ShouldReceiveProjectedTextures_Impl( int flags );

private:

	float			GetDistanceBlend();

public:
	[[= ks::reflect::Net{} ]] float			m_flFadeStartDist;	// Distance at which it starts fading (when <= this, alpha=m_flTranslucencyLimit).
	[[= ks::reflect::Net{} ]] float			m_flFadeDist;		// Distance at which it becomes solid.

	// 0-1 value - minimum translucency it's allowed to get to.
	[[= ks::reflect::Net{} ]] float			m_flTranslucencyLimit;

	[[= ks::reflect::Net{} ]] int				m_iBackgroundModelIndex;
};

class CFuncConveyor : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CFuncConveyor > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs (assert_definition, import_export_decl) declaring the
	// implicit special members of a module class lazily, e.g. under members_of() in the reflection emitters.
	~CFuncConveyor() noexcept;
private:
	[[= ks::reflect::NetTable{ .name = "DT_FuncConveyor" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CFuncConveyor, CBaseEntity );
	DECLARE_CLIENTCLASS();

	CFuncConveyor();

	float GetConveyorSpeed() { return m_flConveyorSpeed; }

private:
	[[= ks::reflect::Net{} ]] float m_flConveyorSpeed;
};

class CFunc_LOD : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CFunc_LOD > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs (assert_definition, import_export_decl) declaring the
	// implicit special members of a module class lazily, e.g. under members_of() in the reflection emitters.
	~CFunc_LOD() noexcept;
private:
	[[= ks::reflect::NetTable{ .name = "DT_Func_LOD" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CFunc_LOD, CBaseEntity );
	DECLARE_CLIENTCLASS();

					CFunc_LOD();

// CBaseEntity overrides.
public:

	void	OnDataChanged_Impl( DataUpdateType_t type );

public:
// Replicated vars from the server.
// These are documented in the server-side entity.
public:
	[[= ks::reflect::Net{} ]] int m_nDisappearMinDist;
	[[= ks::reflect::Net{} ]] int m_nDisappearMaxDist;
};

class CFuncMoveLinear: public CBaseToggle
{
	[[no_unique_address]] ks::kind_stamp< CFuncMoveLinear > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs (assert_definition, import_export_decl) declaring the
	// implicit special members of a module class lazily, e.g. under members_of() in the reflection emitters.
	~CFuncMoveLinear() noexcept;
private:
	[[= ks::reflect::NetTable{ .name = "DT_FuncMoveLinear" } ]]
	[[= ks::reflect::From<"m_vecVelocity", ks::reflect::Net{}, RecvProxy_LocalVelocity>{} ]]
	[[= ks::reflect::From<"m_fFlags", ks::reflect::Net{}>{} ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CFuncMoveLinear, CBaseToggle );
	DECLARE_CLIENTCLASS();


	CFuncMoveLinear();
	void OnDataChanged_Impl( DataUpdateType_t type );
};

class CFuncOccluder : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CFuncOccluder > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs (assert_definition, import_export_decl) declaring the
	// implicit special members of a module class lazily, e.g. under members_of() in the reflection emitters.
	CFuncOccluder();
	~CFuncOccluder() noexcept;
private:
	[[= ks::reflect::NetTable{ .name = "DT_FuncOccluder" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLIENTCLASS();
	DECLARE_CLASS( CFuncOccluder, CBaseEntity );

// Overrides.
public:
	bool	ShouldDraw_Impl();
	int		DrawModel_Impl( int flags, const RenderableInstance_t &instance );
	void	OnDataChanged_Impl( DataUpdateType_t updateType );

private:
	[[= ks::reflect::Net{} ]] int m_nOccluderIndex;
	[[= ks::reflect::Net{} ]] bool m_bActive;
};

class CFuncReflectiveGlass : public CFuncBrush
{
	[[no_unique_address]] ks::kind_stamp< CFuncReflectiveGlass > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_FuncReflectiveGlass" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CFuncReflectiveGlass, CFuncBrush );
	DECLARE_CLIENTCLASS();

// CBaseEntity.
public:
	CFuncReflectiveGlass();
	~CFuncReflectiveGlass() noexcept;

	bool	ShouldDraw_Impl();

	CFuncReflectiveGlass	*m_pNext;
};

class CFuncRotating : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CFuncRotating > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs (assert_definition, import_export_decl) declaring the
	// implicit special members of a module class lazily, e.g. under members_of() in the reflection emitters.
	~CFuncRotating() noexcept;
private:
	[[= ks::reflect::NetTable{ .name = "DT_FuncRotating" } ]]
	[[= ks::reflect::From<"m_vecNetworkOrigin", ks::reflect::Net{ .wire = "m_vecOrigin" }>{} ]]
	[[= ks::reflect::From<"m_angNetworkAngles", ks::reflect::Net{ .wire = "m_angRotation", .index = 0 }>{} ]]
	[[= ks::reflect::From<"m_flSimulationTime", ks::reflect::Net{ .enc = ks::reflect::WireEnc::Int }, RecvProxy_SimulationTime>{} ]]
	[[= ks::reflect::From<"m_angNetworkAngles", ks::reflect::Net{ .wire = "m_angRotation", .index = 1 }>{} ]]
	[[= ks::reflect::From<"m_angNetworkAngles", ks::reflect::Net{ .wire = "m_angRotation", .index = 2 }>{} ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CFuncRotating, CBaseEntity );
	DECLARE_CLIENTCLASS();

	CFuncRotating();

private:
};

class CFuncSmokeVolume : public CBaseParticleEntity, public IPrototypeAppEffect
{
	[[no_unique_address]] ks::kind_stamp< CFuncSmokeVolume > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_FuncSmokeVolume" } ]]
	[[= ks::reflect::From<"m_Color1", ks::reflect::Net{}, RecvProxy_Int32ToColor32>{} ]]
	[[= ks::reflect::From<"m_Color2", ks::reflect::Net{}, RecvProxy_Int32ToColor32>{} ]]
	[[= ks::reflect::From<"m_MaterialName", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_ParticleDrawWidth", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_ParticleSpacingDistance", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_DensityRampSpeed", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_RotationSpeed", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_MovementSpeed", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_Density", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_maxDrawDistance", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_spawnflags", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_Collision", ks::reflect::Net{}>{} ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CFuncSmokeVolume, CBaseParticleEntity );
	DECLARE_CLIENTCLASS();

	CFuncSmokeVolume();
	~CFuncSmokeVolume() noexcept;

	int IsEmissive( void ) { return ( m_spawnflags & SF_EMISSIVE ); }

private:
	class SmokeGrenadeParticle : public Particle
	{
	public:
		float				m_RotationFactor;
		float				m_CurRotation;
		float				m_FadeAlpha;		// Set as it moves around.
		unsigned char		m_ColorInterp;		// Amount between min and max colors.
		unsigned char		m_Color[4];
	};

// CBaseEntity.
public:
	void	OnDataChanged_Impl( DataUpdateType_t updateType );
	
// IPrototypeAppEffect.
public:
	void	Start_Impl( CParticleMgr *pParticleMgr, IPrototypeArgAccess *pArgs );

// IParticleEffect.
public:
	void	Update_Impl(float fTimeDelta);
	void RenderParticles_Impl( CParticleRenderIterator *pIterator );
	void SimulateParticles_Impl( CParticleSimulateIterator *pIterator );
	void	NotifyRemove_Impl();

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

	inline int GetSmokeParticleIndex(int x, int y, int z)	
	{
		return z*m_xCount*m_yCount+y*m_xCount+x;
	}

	inline SmokeParticleInfo *GetSmokeParticleInfo(int x, int y, int z)	
	{
		return &m_pSmokeParticleInfos[GetSmokeParticleIndex(x,y,z)];
	}

	inline void	GetParticleInfoXYZ(int index, int &x, int &y, int &z)
	{
		contract_assert( index >= 0 && index < m_xCount * m_yCount * m_zCount );
		z = index / (m_xCount*m_yCount);
		int zIndex = z*m_xCount*m_yCount;
		y = (index - zIndex) / m_xCount;
		int yIndex = y*m_xCount;
		x = index - zIndex - yIndex;
	}

	inline bool IsValidXYZCoords(int x, int y, int z)
	{
		return x >= 0 && y >= 0 && z >= 0 && x < m_xCount && y < m_yCount && z < m_zCount;
	}

	inline Vector GetSmokeParticlePos(int x, int y, int z )	
	{
		return WorldAlignMins() + 
			Vector( x * m_SpacingRadius * 2 + m_SpacingRadius,
				    y * m_SpacingRadius * 2 + m_SpacingRadius,
				    z * m_SpacingRadius * 2 + m_SpacingRadius );
	}

	inline Vector GetSmokeParticlePosIndex(int index)
	{
		int x, y, z;
		GetParticleInfoXYZ(index, x, y, z);
		return GetSmokeParticlePos(x, y, z);
	}

	// Start filling the smoke volume
	void FillVolume();

private:
// State variables from server.
	color32 m_Color1;
	color32 m_Color2;
	char m_MaterialName[255];
	float m_ParticleDrawWidth;
	float m_ParticleSpacingDistance;
	float m_DensityRampSpeed;
	float m_RotationSpeed;
	float m_MovementSpeed;
	float m_Density;
	float m_maxDrawDistance;
	int	  m_spawnflags;

private:
	CFuncSmokeVolume( const CFuncSmokeVolume & );

	float				m_CurrentDensity;
	float				m_ParticleRadius;
	bool				m_bStarted;

	PMaterialHandle		m_MaterialHandle;

	SmokeParticleInfo	*m_pSmokeParticleInfos;
	int					m_xCount, m_yCount, m_zCount;
	float				m_SpacingRadius;

	Vector				m_MinColor;
	Vector				m_MaxColor;

	Vector m_vLastOrigin;
	QAngle m_vLastAngles;
	bool m_bFirstUpdate;
};

class CFuncTrackTrain : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CFuncTrackTrain > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs (assert_definition, import_export_decl) declaring the
	// implicit special members of a module class lazily, e.g. under members_of() in the reflection emitters.
	CFuncTrackTrain();
	~CFuncTrackTrain() noexcept;
private:
	[[= ks::reflect::NetTable{ .name = "DT_FuncTrackTrain" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CFuncTrackTrain, CBaseEntity );
	DECLARE_CLIENTCLASS();

public:
	void OnDataChanged_Impl( DataUpdateType_t updateType );
	bool GetSoundSpatialization_Impl( SpatializationInfo_t& info );

	bool IsBaseTrain_Impl( void ) const { return true; }

private:
	int m_nLongAxis;
	float m_flRadius;
	float m_flLineLength;
};

class CTEDust: public CTEParticleSystem
{
	[[= ks::reflect::NetTable{ .name = "DT_TEDust" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTEDust, CTEParticleSystem );
	DECLARE_CLIENTCLASS();

				CTEDust();
	~CTEDust() noexcept;

public:
	void	PostDataUpdate_Impl( DataUpdateType_t updateType );
	bool	ShouldDraw() { return true; }

public:

	[[= ks::reflect::Net{} ]] float		m_flSize;
	[[= ks::reflect::Net{} ]] float		m_flSpeed;
	[[= ks::reflect::Net{} ]] Vector		m_vecDirection;

protected:
	void		GetDustColor( Vector &color );
};

class [[= MaterialProxyName{ .name = "ConveyorScroll" } ]] CConveyorMaterialProxy : public IMaterialProxy
{
public:
	CConveyorMaterialProxy();
	~CConveyorMaterialProxy() noexcept;

	bool Init_Impl( IMaterial *pMaterial, KeyValues *pKeyValues );
	void OnBind_Impl( void *pC_BaseEntity );
	IMaterial *GetMaterial_Impl();

public:
	CBaseEntity *BindArgToEntity( void *pArg );

	IMaterialVar *m_pTextureScrollVar;
};
