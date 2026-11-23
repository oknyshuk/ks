// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2008 Valve Corporation
// Copyright (c) Valve Corporation

module;
#include <stdarg.h>
#include <stddef.h>
#include <bone_setup.h>
#include <vcollide_parse.h>
#include "datacache/iprecachesystem.h"
#include "datacache/iresourceaccesscontrol.h"
#include "filesystem.h"
#include "vphysics_interface.h"
#include "client_class.h"
#include "edict.h"
#include "predictable_entity.h"
#include "reflect_recvtable.h"
#include "declare_class.h"
#include "reflect_annotations.h"
#include "con_nprint.h"
#include "engine/ivmodelinfo.h"
#include "iclientnetworkable.h"
#include "cdll_client_int.h"
#include "prediction_private.h"
#include "predictioncopy.h"
#include "shareddefs.h"
#include "datamap.h"
#include "globalvars_base.h"
#include "iprediction.h"
#include "iclientrenderable.h"
#include "materialsystem/MaterialSystemUtil.h"
#include "model_types.h"
#include "networkvar.h"
#include "const.h"
#include "string_t.h"
#include "materialsystem/imaterial.h"
#include "materialsystem/imaterialproxy.h"
#include "imaterialproxydict.h"
#include "materialsystem/imaterialvar.h"
#include "materialsystem/itexture.h"
module ks.client:precache_ents;

import std;
import ks.tier1.closed_set;
import std.compat;
import ks.core.basetypes;
import ks.core.dbg;
import ks.platform;
import ks.tier1.interfaces;
import ks.tier1.keyvalues;
import ks.tier1.reflect_wirevar;
import ks.tier1.strtools;
import ks.game.mapentities_shared;
import ks.game.shareddefs;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.ssemath;
import ks.math.vector;
import ks.tier1.convar;
import ks.tier1.exprevaluator;
import ks.tier1.iconvar;
import ks.tier1.createinterface;
import ks.tier1.interpolatedvar;
import ks.tier1.registry;
import ks.game.gamemovement;
import ks.core.scratcharena;
import ks.core.vprof;
import ks.core.wchartypes;
import ks.math.transform;
import ks.core.platform;
import ks.core.types;
import ks.math.vmatrix;
import ks.tier1.fixed_pool;
import ks.tier1.tokenset;
import ks.tier1.vector_ops;
import ks.core.color;
import ks.tier1.fmtstr;
import ks.tier1.string_ops;
import ks.math.aabb;
import ks.core.random;
import ks.vstdlib.ikeyvaluessystem;
import ks.game.entity_cast;
import :achievements_and_stats_interface;
import :cstrike15.cs_player_shared;
import :econ.econ_item_schema_minimal;
import :effects;
import :entity;
import :entity_core;
import :precache;
import :props;

// The entity classes of precache.cpp (a partition, so the closed set of entity kinds can see them).

class CPhysBoxMultiplayer : public CPhysBox, public IMultiplayerPhysics
{
	[[no_unique_address]] ks::kind_stamp< CPhysBoxMultiplayer > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	CPhysBoxMultiplayer();
	~CPhysBoxMultiplayer() noexcept;
private:
	[[= ks::reflect::NetTable{ .name = "DT_PhysBoxMultiplayer" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CPhysBoxMultiplayer, CPhysBox );

	int GetMultiplayerPhysicsMode_Impl()
	{
		return m_iPhysicsMode;
	}

	float GetMass_Impl()
	{
		return m_fMass;
	}

	bool IsAsleep_Impl()
	{
		contract_assert( 0 );
		return true;
	}

	[[= ks::reflect::Net{} ]] ks::net::var< int > m_iPhysicsMode{ this };	// One of the PHYSICS_MULTIPLAYER_ defines.	
	[[= ks::reflect::Net{} ]] ks::net::var< float > m_fMass{ this };

	DECLARE_CLIENTCLASS();
};

class CPhysicsPropMultiplayer : public CPhysicsProp, public IMultiplayerPhysics
{
	[[no_unique_address]] ks::kind_stamp< CPhysicsPropMultiplayer > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	CPhysicsPropMultiplayer();
	~CPhysicsPropMultiplayer() noexcept;
private:
	template < std::meta::info, const auto & > friend struct ks::closed_set;
	[[= ks::reflect::NetTable{ .name = "DT_PhysicsPropMultiplayer" } ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CPhysicsPropMultiplayer, CPhysicsProp );

	int GetMultiplayerPhysicsMode_Impl()
	{
		contract_assert( m_iPhysicsMode != PHYSICS_MULTIPLAYER_CLIENTSIDE );
		contract_assert( m_iPhysicsMode != PHYSICS_MULTIPLAYER_AUTODETECT );
		return m_iPhysicsMode;
	}

	float GetMass_Impl()
	{
		return m_fMass;
	}

	bool IsAsleep_Impl()
	{
		return !m_bAwake;
	}

public:
	void ComputeWorldSpaceSurroundingBox_Impl( Vector *mins, Vector *maxs )
	{
		contract_assert( mins != nullptr && maxs != nullptr );
		if ( !mins || !maxs )
			return;

		// Take our saved collision bounds, and transform into world space
		TransformAABB( EntityToWorldTransform(), m_collisionMins, m_collisionMaxs, *mins, *maxs );
	}

private:
	[[= ks::reflect::Net{} ]] ks::net::var< int > m_iPhysicsMode{ this };	// One of the PHYSICS_MULTIPLAYER_ defines.	
	[[= ks::reflect::Net{} ]] ks::net::var< float > m_fMass{ this };
	[[= ks::reflect::Net{} ]] ks::net::vec< Vector > m_collisionMins{ this };
	[[= ks::reflect::Net{} ]] ks::net::vec< Vector > m_collisionMaxs{ this };

	DECLARE_CLIENTCLASS();
};

class CPropDoorRotating : public CBasePropDoor
{
	[[no_unique_address]] ks::kind_stamp< CPropDoorRotating > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs (assert_definition, import_export_decl) declaring the
	// implicit special members of a module class lazily, e.g. under members_of() in the reflection emitters.
	CPropDoorRotating();
	~CPropDoorRotating() noexcept;
private:
	[[= ks::reflect::NetTable{ .name = "DT_PropDoorRotating" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CPropDoorRotating, CBasePropDoor );
	DECLARE_CLIENTCLASS();
};

class CProp_Hallucination : public CBaseAnimating
{
	[[no_unique_address]] ks::kind_stamp< CProp_Hallucination > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs (assert_definition, import_export_decl) declaring the
	// implicit special members of a module class lazily, e.g. under members_of() in the reflection emitters.
	CProp_Hallucination();
	~CProp_Hallucination() noexcept;
private:
	[[= ks::reflect::NetTable{ .name = "DT_Prop_Hallucination" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CProp_Hallucination, CBaseAnimating );
	DECLARE_CLIENTCLASS();

	void	Spawn_Impl( void );
	void	UpdateOnRemove_Impl( void );
	//virtual bool	ShouldDraw( void );
	int		DrawModel_Impl( int flags, const RenderableInstance_t &instance );
	ShadowType_t ShadowCastType_Impl( void );
	void OnDataChanged_Impl( DataUpdateType_t type );
	
	COcclusionQuerySet m_OcclusionSet;
	int m_iLastDrawCallFrame;
	bool m_bVisibleInAnyViewLastFrame;
	//float m_fVisibilityRemaining; //an ill defined measure of how much longer we're visible. When it reaches 0 we no longer show the hallucination until it's recharged to 1. Being occluded before reaching 0 is going to be up in the air on what to do.
	double m_fLastStateChangeTime;
	bool m_bVisibleEligible;

	[[= ks::reflect::Net{} ]] bool m_bEnabled;
	[[= ks::reflect::Net{} ]] float m_fVisibleTime;
	[[= ks::reflect::Net{} ]] float m_fRechargeTime;

	static CMaterialReference sm_OcclusionProxyMaterial;
};

class [[= MaterialProxyName{ .name = "Health" } ]] CProxyHealth : public CResultProxy
{
public:
	bool Init_Impl( IMaterial *pMaterial, KeyValues *pKeyValues );
	void OnBind_Impl( void *pC_BaseEntity );

public:
	CFloatInput	m_Factor;
};

class [[= MaterialProxyName{ .name = "PlayerProximity" } ]] CPlayerProximityProxy : public CResultProxy
{
public:
	bool Init_Impl( IMaterial *pMaterial, KeyValues *pKeyValues );
	void OnBind_Impl( void *pC_BaseEntity );

public:
	float	m_Factor;
};

class [[= MaterialProxyName{ .name = "PlayerTeamMatch" } ]] CPlayerTeamMatchProxy : public CResultProxy
{
public:
	bool Init_Impl( IMaterial *pMaterial, KeyValues *pKeyValues );
	void OnBind_Impl( void *pC_BaseEntity );

public:
};

class [[= MaterialProxyName{ .name = "PlayerView" } ]] CPlayerViewProxy : public CResultProxy
{
public:
	bool Init_Impl( IMaterial *pMaterial, KeyValues *pKeyValues );
	void OnBind_Impl( void *pC_BaseEntity );

public:
	float	m_Factor;
};

class [[= MaterialProxyName{ .name = "PlayerSpeed" } ]] CPlayerSpeedProxy : public CResultProxy
{
public:
	bool Init_Impl( IMaterial *pMaterial, KeyValues *pKeyValues );
	void OnBind_Impl( void *pC_BaseEntity );

public:
	float	m_Factor;
};

class [[= MaterialProxyName{ .name = "PlayerPosition" } ]] CPlayerPositionProxy : public CResultProxy
{
public:
	bool Init_Impl( IMaterial *pMaterial, KeyValues *pKeyValues );
	void OnBind_Impl( void *pC_BaseEntity );

public:
	float	m_Factor;
};

class [[= MaterialProxyName{ .name = "EntitySpeed" } ]] CEntitySpeedProxy : public CResultProxy
{
public:
	void OnBind_Impl( void *pC_BaseEntity );
};

class [[= MaterialProxyName{ .name = "EntityRandom" } ]] CEntityRandomProxy : public CResultProxy
{
public:
	bool Init_Impl( IMaterial *pMaterial, KeyValues *pKeyValues );
	void OnBind_Impl( void *pC_BaseEntity );

public:
	CFloatInput	m_Factor;
};

class [[= MaterialProxyName{ .name = "StatTrakDigit" } ]] CStatTrakDigitProxy : public CResultProxy
{
public:
	bool Init_Impl( IMaterial *pMaterial, KeyValues *pKeyValues );
	// self is the most-derived class, which may replace HelperOnBindGetStatTrakScore.
	void OnBind( this auto &self, void *pC_BaseEntity )
	{
		self.OnBindImpl( pC_BaseEntity, [&]( void *pEntity, int *piScore ) { return self.HelperOnBindGetStatTrakScore( pEntity, piScore ); } );
	}
	void OnBindImpl( void *pC_BaseEntity, std::function_ref< bool( void *, int * ) > getScore );

	bool HelperOnBindGetStatTrakScore( void *pC_BaseEntity, int *piScore );

public:
	CFloatInput	m_flDisplayDigit; // the particular digit we want to display
	CFloatInput	m_flTrimZeros;
};

class [[= MaterialProxyName{ .name = "StatTrakDigitForModelWeaponPreview" } ]] CStatTrakDigitProxyForModelWeaponPreviewPanel : public CStatTrakDigitProxy
{
public:
	bool HelperOnBindGetStatTrakScore( void *pC_BaseEntity, int *puiScore )
	{
		/* Removed for partner depot */
		return false;
	}
};

class [[= MaterialProxyName{ .name = "IronSightAmount" } ]] CIronSightAmountProxy : public CResultProxy
{
public:
	bool Init_Impl(IMaterial *pMaterial, KeyValues *pKeyValues);
	void OnBind_Impl(void *pC_BaseEntity);
public:
	bool bInvert;
};

class [[= MaterialProxyName{ .name = "StatTrakIllum" } ]] CStatTrakIllumProxy : public CResultProxy
{
public:
	bool Init_Impl( IMaterial *pMaterial, KeyValues *pKeyValues );
	void OnBind_Impl( void *pC_BaseEntity );

public:
	CFloatInput	m_flMinVal;
	CFloatInput	m_flMaxVal;
};

class [[= MaterialProxyName{ .name = "WeaponLabelText" } ]] CWeaponLabelTextProxy : public CResultProxy
{
public:
	bool Init_Impl( IMaterial *pMaterial, KeyValues *pKeyValues );
	// self is the most-derived class, which may replace HelperOnBindGetLabel.
	void OnBind( this auto &self, void *pC_BaseEntity )
	{
		self.OnBindImpl( pC_BaseEntity, [&]( void *pEntity, const char **p_szLabel ) { return self.HelperOnBindGetLabel( pEntity, p_szLabel ); } );
	}
	void OnBindImpl( void *pC_BaseEntity, std::function_ref< bool( void *, const char ** ) > getLabel );
	bool HelperOnBindGetLabel( void *pC_BaseEntity, const char **p_szLabel );

public:
	CFloatInput	m_flDisplayDigit;
	IMaterialVar *m_pTextureOffsetVar;
};

class [[= MaterialProxyName{ .name = "WeaponLabelTextPreview" } ]] CWeaponLabelTextProxyForModelWeaponPreviewPanel : public CWeaponLabelTextProxy
{
public:
	bool HelperOnBindGetLabel( void *pC_BaseEntity, const char **p_szLabel )
	{
		/* Removed for partner depot */
		return false;
	}
};

class [[= MaterialProxyName{ .name = "StickerSelection" } ]] CStickerSelectionProxy : public CResultProxy
{
public:
	bool Init_Impl(IMaterial *pMaterial, KeyValues *pKeyValues);
	// self is the most-derived class, which may replace CheckMyGlobal.
	void OnBind( this auto &self, void *pC_BaseEntity )
	{
		self.OnBindImpl( pC_BaseEntity, [&] { self.CheckMyGlobal(); } );
	}
	void OnBindImpl( void *pC_BaseEntity, std::function_ref< void() > checkMyGlobal );
	void CheckMyGlobal( void );
	
	int m_nStickerIndex;
	float m_flSelectedness;
};

class [[= MaterialProxyName{ .name = "StickerPeel" } ]] CStickerPeelProxy : public CStickerSelectionProxy
{
public:
	void CheckMyGlobal( void );
};

class [[= MaterialProxyName{ .name = "CrossHairColor" } ]] CCrossHairColorProxy : public CResultProxy
{
public:
	bool Init_Impl(IMaterial *pMaterial, KeyValues *pKeyValues);
	void OnBind_Impl(void *pC_BaseEntity);

	Vector m_vecLocalCrossHairColor;
};

class [[= MaterialProxyName{ .name = "EconInspectPreviewTime" } ]] CEconInspectPreviewTimeProxy : public CResultProxy
{
public:
	bool Init_Impl( IMaterial *pMaterial, KeyValues *pKeyValues );
	void OnBind_Impl( void *pC_BaseEntity );
};

class [[= MaterialProxyName{ .name = "Pupil" } ]] CPupilProxy : public CEntityMaterialProxy
{
public:
	bool Init_Impl( IMaterial *pMaterial, KeyValues *pKeyValues );
	void OnBindEntity_Impl( CBaseEntity *pBaseEntity );
	IMaterial *GetMaterial_Impl();

public:
	IMaterialVar *m_pAnimatedTextureVar;
	IMaterialVar *m_pAnimatedTextureFrameNumVar;
	IMaterialVar *m_pLightingVar;

	CFloatInput m_flPupilCloseRate;
	CFloatInput m_flPupilOpenRate;
};
