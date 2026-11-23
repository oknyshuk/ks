// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 2008 Valve Corporation

module;
#include "bitmap/tgawriter.h"
#include "edict.h"
#include "engine/ivmodelinfo.h"
#include "iclientrenderable.h"
#include "materialsystem/imaterialproxy.h"
#include "materialsystem/imaterialvar.h"
#include "materialsystem/imesh.h"
#include "model_types.h"
#include "renderparm.h"
#include "shaderapi/ishaderapi.h"
#include "view_shared.h"
#include "cdll_client_int.h"
#include "imaterialproxydict.h"
module ks.client:viewpostprocess;

import std;
import std.compat;
import ks.core.basetypes;
import ks.core.dbg;
import ks.core.memalloc;
import ks.core.numeric;
import ks.core.platform;
import ks.core.types;
import ks.core.wchartypes;
import ks.game.postprocess_shared;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.ssemath;
import ks.math.vector;
import ks.math.vector2d;
import ks.math.vector4d;
import ks.math.vmatrix;
import ks.platform;
import ks.tier1.byte_writer;
import ks.tier1.convar;
import ks.tier1.iconvar;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import ks.tier1.keyvalues;
import ks.tier1.kvpacker;
import ks.tier1.reflect_wirevar;
import ks.tier1.registry;
import ks.tier1.strtools;
import ks.tier1.timeutils;
import ks.tier1.uniqueid;
import ks.vstdlib.callqueue;
import ks.vstdlib.jobthread;
import ks.game.shareddefs;
import ks.game.gamemovement;
import ks.game.mapentities_shared;
import :achievements_and_stats_interface;
import :cstrike15.cs_player_shared;
import :effects;
import :entity_core;
import :precache;

// The classes of viewpostprocess.cpp that a closed set lists (a partition, so the set can see them).

extern ConVar cl_teamid;

class [[= MaterialProxyName{ .name = "LumCompare" } ]] CLumCompareMaterialProxy : public CEntityMaterialProxy
{
public:
	CLumCompareMaterialProxy();
	~CLumCompareMaterialProxy() {};
	bool Init_Impl( IMaterial *pMaterial, KeyValues *pKeyValues );
	void OnBindEntity_Impl( CBaseEntity *pEntity );
	IMaterial *GetMaterial_Impl();

	static IMaterial *GetLumCompareMaterial( IMaterialSystem * materials );
	static void SetupLumCompareMaterial( float flTestRangeMin, float flTestRangeMax );

public:
	static IMaterialVar	*s_pMaterialParam_C0_X;
	static IMaterialVar	*s_pMaterialParam_C0_Y;

	static float		s_C0_X;
	static float		s_C0_Y;

	static IMaterial	*s_pLumCompareMaterial;
};

class [[= MaterialProxyName{ .name = "no_pixel_write" } ]] CLumCompareStencilMaterialProxy : public CEntityMaterialProxy
{
public:
	CLumCompareStencilMaterialProxy();
	~CLumCompareStencilMaterialProxy() {};
	bool Init_Impl( IMaterial *pMaterial, KeyValues *pKeyValues );
	void OnBindEntity_Impl( CBaseEntity *pEntity );
	IMaterial *GetMaterial_Impl();

public:

public:
 	static IMaterial *GetLumCompareStencilMaterial( IMaterialSystem * materials );

public:

	static IMaterial *s_pLumCompareStencilMaterial;
};

class [[= MaterialProxyName{ .name = "downsample_non_hdr" } ]] CDownsampleMaterialProxy : public CEntityMaterialProxy
{
public:
	CDownsampleMaterialProxy();
	~CDownsampleMaterialProxy() {};
	bool Init_Impl( IMaterial *pMaterial, KeyValues *pKeyValues );
	void OnBindEntity_Impl( CBaseEntity *pEntity );
	IMaterial *GetMaterial_Impl();

public:
	static IMaterial *GetDownsampleMaterial( IMaterialSystem * materials );
	static void	SetupDownsampleMaterial( float flBloomExponent, float flBloomSaturation );

public:
	static IMaterialVar	*s_pMaterialParam_bloomexp;
	static IMaterialVar	*s_pMaterialParam_bloomsaturation;

	static float		s_bloomexp;
	static float		s_bloomsaturation;

	static IMaterial	*s_pDownsampleMaterial;
};

class [[= MaterialProxyName{ .name = "blurfilterx" } ]] CXBlurMaterialProxy : public CEntityMaterialProxy
{
public:
	CXBlurMaterialProxy();
	~CXBlurMaterialProxy() {};
	bool Init_Impl( IMaterial *pMaterial, KeyValues *pKeyValues );
	void OnBindEntity_Impl( CBaseEntity *pEntity );
	IMaterial *GetMaterial_Impl();

public:

public:
 	static IMaterial *GetXBlurMaterial( IMaterialSystem * materials );

public:

	static IMaterial	*s_pXBlurMaterial;
};

class [[= MaterialProxyName{ .name = "blurfiltery" } ]] CYBlurMaterialProxy : public CEntityMaterialProxy
{
public:
	CYBlurMaterialProxy();
	~CYBlurMaterialProxy() {};
	bool Init_Impl( IMaterial *pMaterial, KeyValues *pKeyValues );
	void OnBindEntity_Impl( CBaseEntity *pEntity );
	IMaterial *GetMaterial_Impl();

public:

public:
	static IMaterial *GetYBlurMaterial( IMaterialSystem * materials );

public:

	static IMaterial	*s_pYBlurMaterial;
};

class [[= MaterialProxyName{ .name = "BloomAdd" } ]] CBloomAddMaterialProxy : public CEntityMaterialProxy
{
public:
	CBloomAddMaterialProxy();
	~CBloomAddMaterialProxy() {}
	bool Init_Impl( IMaterial *pMaterial, KeyValues *pKeyValues );
	void OnBindEntity_Impl( CBaseEntity *pEntity );
	IMaterial *GetMaterial_Impl();

public:
	IMaterialVar *m_pMaterialParam_BloomAmount;

public:
	static void SetBloomAmount( float flBloomAmount ) { s_flBloomAmount = flBloomAmount; }

public:
	static float s_flBloomAmount;
};

class [[= MaterialProxyName{ .name = "engine_post" } ]] CEnginePostMaterialProxy : public CEntityMaterialProxy
{
public:
	CEnginePostMaterialProxy();
	~CEnginePostMaterialProxy() noexcept;
	bool Init_Impl( IMaterial *pMaterial, KeyValues *pKeyValues );
	void OnBindEntity_Impl( CBaseEntity *pEntity );
	IMaterial *GetMaterial_Impl();

public:
	IMaterialVar *m_pMaterialParam_FXAAValuesC;
	IMaterialVar *m_pMaterialParam_FXAAValuesQ;
	IMaterialVar *m_pMaterialParam_AAValues;
	IMaterialVar *m_pMaterialParam_AAValues2;
	IMaterialVar *m_pMaterialParam_BloomEnable;
	IMaterialVar *m_pMaterialParam_BloomAmount;
	IMaterialVar *m_pMaterialParam_BloomUVTransform;
	IMaterialVar *m_pMaterialParam_ColCorrectEnable;
	IMaterialVar *m_pMaterialParam_ColCorrectNumLookups;
	IMaterialVar *m_pMaterialParam_ColCorrectDefaultWeight;
	IMaterialVar *m_pMaterialParam_ColCorrectLookupWeights;
	IMaterialVar *m_pMaterialParam_LocalContrastStrength;
	IMaterialVar *m_pMaterialParam_LocalContrastEdgeStrength;
	IMaterialVar *m_pMaterialParam_VignetteStart;
	IMaterialVar *m_pMaterialParam_VignetteEnd;
	IMaterialVar *m_pMaterialParam_VignetteBlurEnable;
	IMaterialVar *m_pMaterialParam_VignetteBlurStrength;
	IMaterialVar *m_pMaterialParam_FadeToBlackStrength;
	IMaterialVar *m_pMaterialParam_DepthBlurFocalDistance;
	IMaterialVar *m_pMaterialParam_DepthBlurStrength;
	IMaterialVar *m_pMaterialParam_ScreenBlurStrength;
	IMaterialVar *m_pMaterialParam_FilmGrainStrength;
	IMaterialVar *m_pMaterialParam_VomitEnable;
	IMaterialVar *m_pMaterialParam_VomitColor1;
	IMaterialVar *m_pMaterialParam_VomitColor2;
	IMaterialVar *m_pMaterialParam_FadeColor;
	IMaterialVar *m_pMaterialParam_FadeType;

public:
	static void SetupEnginePostMaterial( const Vector4D & fullViewportBloomUVs, const Vector4D & fullViewportFBUVs, const Vector2D & destTexSize,
										 bool bPerformSoftwareAA, bool bPerformBloom, bool bPerformColCorrect, float flAAStrength, float flBloomAmount );
	static void SetupEnginePostMaterialAA( bool bPerformSoftwareAA, float flAAStrength );
	static void SetupEnginePostMaterialTextureTransform( const Vector4D & fullViewportBloomUVs, const Vector4D & fullViewportFBUVs, Vector2D destTexSize );

public:
	static float s_vBloomAAValues[4];
	static float s_vBloomAAValues2[4];
	static float s_vFXAAValuesC[4];
	static float s_vFXAAValuesQ[4];
	static float s_vBloomUVTransform[4];
	static int   s_PostBloomEnable;
	static float s_PostBloomAmount;

};

class [[= MaterialProxyName{ .name = "MotionBlur" } ]] CMotionBlurMaterialProxy : public CEntityMaterialProxy
{
public:
	CMotionBlurMaterialProxy();
	~CMotionBlurMaterialProxy() noexcept;
	bool Init_Impl( IMaterial *pMaterial, KeyValues *pKeyValues );
	void OnBindEntity_Impl( CBaseEntity *pEntity );
	IMaterial *GetMaterial_Impl();

public:
	IMaterialVar *m_pMaterialParam;
	IMaterialVar *m_pMaterialParamViewport;

};

class [[= MaterialProxyName{ .name = "TeamIdMaterialProxy" } ]] CTeamIdMaterialProxy : public CEntityMaterialProxy
{
public:
	CTeamIdMaterialProxy()
	{
		m_pMaterial = nullptr;
		m_pVar = nullptr;
	}

	~CTeamIdMaterialProxy()
	{
	}

	bool Init_Impl( IMaterial *pMaterial, KeyValues *pKeyValues )
	{
		m_pMaterial = pMaterial;
		bool found;
		m_pVar = m_pMaterial->FindVar( "$SelfIllumFresnelEnabledThisFrame", &found );
		if ( !found )
		{
			m_pVar = nullptr;
			return false;
		}
		return true;
	}

	void OnBindEntity_Impl( CBaseEntity *pC_BaseEntity )
	{
		if ( cl_teamid.GetInt() == 0 )
		{
			m_pVar->SetIntValue( 0 );
			return;
		}

		if ( pC_BaseEntity->InLocalTeam() )
		{
			m_pVar->SetIntValue( 1 );
		}
		else
		{
			m_pVar->SetIntValue( 0 );
		}
	}

	IMaterial *GetMaterial_Impl()
	{
		return m_pMaterial;
	}

public:
	IMaterial *m_pMaterial;
	IMaterialVar *m_pVar;
};
