// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

module;
#include <stdarg.h>
#include "client_class.h"
#include "reflect_recvtable.h"
#include "edict.h"
#include "iclientnetworkable.h"
#include "inputsystem/iinputsystem.h"
#include "model_types.h"
#include "platforminputdevice.h"
#include "toolframework/itoolentity.h"
#include "view_shared.h"
#include "cdll_client_int.h"
#include "shareddefs.h"
#include "predictable_entity.h"
#include "reflect_predmap.h"
#include "engine/ivmodelinfo.h"
#include "vphysics_interface.h"
#include "cdll_util.h"
#include "networkvar.h"
#include "reflect_annotations.h"
#include "beam_shared.h"
#include "baseentity.h"
#include "iclientrenderable.h"
#include "materialsystem/imaterialvar.h"
#include "materialsystem/imesh.h"
#include "tier2/beamsegdraw.h"
#include "declare_class.h"
#include "dlight.h"
#include "engine/iblackbox.h"
#include "bone_setup.h"
#include "studio.h"
#include "cam_thirdperson.h"
#include "bitmap/tgaloader.h"
#include "materialsystem/imaterial.h"
#include "materialsystem/imaterialproxy.h"
#include "materialsystem/itexture.h"
#include "worldsize.h"
#include "imaterialproxydict.h"
module ks.client:basetempentity;

import ks.platform;
import ks.tier1.bitbuf;
import ks.tier1.convar;
import ks.tier1.createinterface;
import ks.tier1.reflect_wirevar;
import std;
import ks.tier1.closed_set;
import std.compat;
import ks.core.basetypes;
import ks.core.dbg;
import ks.core.types;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.transform;
import ks.math.vector;
import ks.tier1.bit_ops;
import ks.tier1.iconvar;
import ks.tier1.interfaces;
import ks.tier1.interpolatedvar;
import ks.tier1.keyvalues;
import ks.tier1.playerid;
import ks.tier1.registry;
import ks.game.shareddefs;
import ks.game.gamemovement;
import ks.tier1.exprevaluator;
import ks.game.mapentities_shared;
import ks.game.beam_flags;
import ks.core.vprof;
import ks.math.ssemath;
import ks.math.vector2d;
import ks.tier1.strtools;
import ks.math.vmatrix;
import ks.tier1.cvar;
import ks.tier1.icvar;
import :achievements_and_stats_interface;
import :core_types;
import :cstrike15.cs_player_shared;
import :econ.econ_item_schema_minimal;
import :effects;
import :entity_core;
import :player;
import :precache;

// The entity classes of basetempentity.cpp (a partition, so the closed set of entity kinds can see them).

class CSpotlightTraceCacheEntry
{
public:
	CSpotlightTraceCacheEntry()
	{
		m_origin.Init();
		m_radius = -1.0f;
	}
	bool IsValidFor( const Vector &origin )
	{
		if ( m_radius > 0 && m_origin.DistToSqr(origin) < 1.0f )
			return true;
		return false;
	}
	void Cache( const Vector &origin, const trace_t &tr )
	{
		m_radius = (tr.endpos - origin).Length();
		m_origin = origin;
	}

	Vector	m_origin;
	float	m_radius;
};

class CBeamSpotLight : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CBeamSpotLight > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_BeamSpotlight" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CBeamSpotLight, CBaseEntity );
	DECLARE_CLIENTCLASS();

	CBeamSpotLight();
	~CBeamSpotLight() noexcept;

	bool ShouldDraw_Impl();
	void ClientThink_Impl( void );
	void OnDataChanged_Impl( DataUpdateType_t updateType );
	void Release_Impl( void );

private:

	Vector SpotlightCurrentPos(void);
	void SpotlightCreate(void);
	void SpotlightDestroy(void);

	// Computes render info for a spotlight
	void ComputeRenderInfo();

private:

	[[= ks::reflect::Net{} ]] int		m_nHaloIndex;
	[[= ks::reflect::Net{} ]] int		m_nRotationAxis;
	[[= ks::reflect::Net{} ]] float	m_flRotationSpeed;
	
	[[= ks::reflect::Net{} ]] bool m_bSpotlightOn;
	[[= ks::reflect::Net{} ]] bool m_bHasDynamicLight;

	[[= ks::reflect::Net{} ]] float m_flSpotlightMaxLength;
	[[= ks::reflect::Net{} ]] float m_flSpotlightGoalWidth;
	[[= ks::reflect::Net{} ]] float m_flHDRColorScale;

	Vector	m_vSpotlightTargetPos;
	Vector	m_vSpotlightCurrentPos;
	Vector	m_vSpotlightDir;

	CHandle<CBeam>	m_hSpotlight;
	
	float	m_flSpotlightCurLength;

	float	m_flLightScale;

	dlight_t*	m_pDynamicLight;

	float m_lastTime;
	CSpotlightTraceCacheEntry *m_pCache;
};

class CCamoMaterialProxy;

class CCamoTextureRegen
{
public:
	CCamoTextureRegen( CCamoMaterialProxy *pProxy ) : m_pProxy(pProxy) {} 
	void RegenerateTextureBits( ITexture *pTexture, IVTFTexture *pVTFTexture, Rect_t *pSubRect );

private:
	CCamoMaterialProxy *m_pProxy;
};

class [[= MaterialProxyName{ .name = "Camo" } ]] CCamoMaterialProxy : public CEntityMaterialProxy
{
public:
	CCamoMaterialProxy();
	~CCamoMaterialProxy() noexcept;
	bool Init_Impl( IMaterial *pMaterial, KeyValues *pKeyValues );
	void OnBindEntity_Impl(CBaseEntity *pC_BaseEntity );
	IMaterial *GetMaterial_Impl();

	// Procedurally generates the camo texture...
	void GenerateCamoTexture( ITexture* pTexture, IVTFTexture *pVTFTexture );

public:

public:
	void LoadCamoPattern( void );
	void GenerateRandomPointsInNormalizedCube( void );
	void GetColors( Vector &lighting, Vector &base, int index, 
						  const Vector &boxMin, const Vector &boxExtents, 
						  const Vector &forward, const Vector &right, const Vector &up,
						  const Vector& entityPosition );
	// this needs to go in a base class

public:
	
	unsigned char *m_pCamoPatternImage;

	IMaterial *m_pMaterial;
	IMaterialVar *m_pCamoTextureVar;
	IMaterialVar *m_pCamoPatternTextureVar;
	Vector *m_pointsInNormalizedBox; // [m_CamoPatternNumColors]

	int m_CamoPatternNumColors;
	int m_CamoPatternWidth;
	int m_CamoPatternHeight;
	unsigned char m_CamoPalette[256][3];
	// these represent that part of the entitiy's bounding box that we 
	// want to cast rays through to get colors for the camo
	Vector m_SubBoundingBoxMin; // normalized
	Vector m_SubBoundingBoxMax; // normalized

	CCamoTextureRegen m_TextureRegen;
	CBaseEntity *m_pEnt;
};
