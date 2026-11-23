// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2008 Valve Corporation

module;
#include <wchar.h>
#include "client_class.h"
#include "declare_class.h"
#include "reflect_annotations.h"
#include "reflect_recvtable.h"
#include "materialsystem/imaterial.h"
#include "materialsystem/imaterialproxy.h"
#include "imaterialproxydict.h"
#include "studio.h"
#include "igameevents.h"
#include "cdll_client_int.h"
#include "materialsystem/imaterialvar.h"
#include "edict.h"
#include "materialsystem/itexture.h"
#include "localize/ilocalize.h"
#include "usermessages_schema.h"
#include "hud_element_helper.h"
#include "hud_macros.h"
#include "datacache/imdlcache.h"
module ks.client:info;

import ks.platform;
import ks.tier1.reflect_wirevar;
import ks.game.mapentities_shared;
import ks.game.shareddefs;
import ks.tier1.keyvalues;
import std;
import ks.tier1.closed_set;
import std.compat;
import ks.core.basetypes;
import ks.core.dbg;
import ks.core.numeric;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.ssemath;
import ks.math.transform;
import ks.math.vector;
import ks.math.vector2d;
import ks.math.vmatrix;
import ks.tier1.convar;
import ks.tier1.exprevaluator;
import ks.tier1.iconvar;
import ks.tier1.createinterface;
import ks.tier1.registry;
import ks.tier1.strtools;
import ks.game.gamemovement;
import ks.core.random;
import ks.game.sun_shared;
import ks.core.vprof;
import ks.game.entity_cast;
import ks.tier1.interfaces;
import ks.math.ssequaternion;
import ks.tier1.map_ops;
import :achievements_and_stats_interface;
import :core_types;
import :effects;
import :entity_core;
import :entity_list;
import :env_lighting;
import :game_system;
import :hud_kinds;
import :precache;
import :render;

// The entity classes of info.cpp (a partition, so the closed set of entity kinds can see them).

void RecvProxy_HDRColorScale( const CRecvProxyData *pData, void *pStruct, void *pOut );
class CLightGlowOverlay : public CGlowOverlay
{
public:

	CLightGlowOverlay();

	void CalcSpriteColorAndSize_Impl( float flDot, CGlowSprite *pSprite, float *flHorzSize, float *flVertSize, Vector *vColor )
	{
		*flHorzSize = pSprite->m_flHorzSize;
		*flVertSize = pSprite->m_flVertSize;
		
		Vector viewDir = ( CurrentViewOrigin() - m_vecOrigin );
		float distToViewer = VectorNormalize( viewDir );

		if ( m_bOneSided )
		{
			if ( DotProduct( viewDir, m_vecDirection ) < 0.0f )
			{
				*vColor = Vector(0,0,0);
				return;
			}
		}

		float fade;

		// See if we're in the outer fade distance range
		if ( m_nOuterMaxDist > m_nMaxDist && distToViewer > m_nMaxDist )
		{
			fade = RemapValClamped( distToViewer, m_nMaxDist, m_nOuterMaxDist, 1.0f, 0.0f );
		}
		else
		{
			fade = RemapValClamped( distToViewer, m_nMinDist, m_nMaxDist, 0.0f, 1.0f );
		}
		
		*vColor = pSprite->m_vColor * fade * m_flGlowObstructionScale;
	}

	void SetOrigin( const Vector &origin ) { m_vecOrigin = origin; }
	
	void SetFadeDistances( int minDist, int maxDist, int outerMaxDist )
	{
		m_nMinDist = minDist;
		m_nMaxDist = maxDist;
		m_nOuterMaxDist = outerMaxDist;
	}

	void SetOneSided( bool state = true ) { m_bOneSided = state; }
	void SetModulateByDot( bool state = true ) { m_bModulateByDot = state; }

	void SetDirection( const Vector &dir ) { m_vecDirection = dir; VectorNormalize( m_vecDirection ); }

protected:

	Vector	m_vecOrigin;
	Vector	m_vecDirection;
	int		m_nMinDist;
	int		m_nMaxDist;
	int		m_nOuterMaxDist;
	bool	m_bOneSided;
	bool	m_bModulateByDot;
};
inline constexpr auto MATERIAL_MODIFY_STRING_SIZE = 255;
enum MaterialModifyMode_t
{
	MATERIAL_MODIFY_MODE_NONE = 0,
	MATERIAL_MODIFY_MODE_SETVAR = 1,
	MATERIAL_MODIFY_MODE_ANIM_SEQUENCE = 2,
	MATERIAL_MODIFY_MODE_FLOAT_LERP = 3,
};
struct materialanimcommands_t
{
	int iFrameStart;
	int iFrameEnd;
	bool bWrap;
	float flFrameRate;
};
struct materialfloatlerpcommands_t
{
	int flStartValue;
	int flEndValue;
	float flTransitionTime;
};

class CInfoOverlayAccessor : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CInfoOverlayAccessor > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs (assert_definition, import_export_decl) declaring the
	// implicit special members of a module class lazily, e.g. under members_of() in the reflection emitters.
	~CInfoOverlayAccessor() noexcept;
private:
	[[= ks::reflect::NetTable{ .name = "DT_InfoOverlayAccessor", .base = false } ]]
	[[= ks::reflect::From<"m_iTextureFrameIndex", ks::reflect::Net{}>{} ]]
	static constexpr bool ks_class = true;

public:

	DECLARE_CLASS( CInfoOverlayAccessor, CBaseEntity );
	DECLARE_CLIENTCLASS();

	CInfoOverlayAccessor();

	void OnDataChanged_Impl( DataUpdateType_t updateType );

private:

	[[= ks::reflect::Net{} ]] int		m_iOverlayID;
};

class CLightGlow : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CLightGlow > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs (assert_definition, import_export_decl) declaring the
	// implicit special members of a module class lazily, e.g. under members_of() in the reflection emitters.
	~CLightGlow() noexcept;
private:
	[[= ks::reflect::NetTable{ .name = "DT_LightGlow", .base = false } ]]
	[[= ks::reflect::From<"m_clrRender", ks::reflect::Net{}, RecvProxy_Int32ToColor32>{} ]]
	[[= ks::reflect::From<"m_vecNetworkOrigin", ks::reflect::Net{ .wire = "m_vecOrigin" }>{} ]]
	[[= ks::reflect::From<"m_angNetworkAngles", ks::reflect::Net{ .wire = "m_angRotation" }>{} ]]
	[[= ks::reflect::From<"m_hNetworkMoveParent",
	ks::reflect::Net{ .enc = ks::reflect::WireEnc::Int, .wire = "moveparent" },
	RecvProxy_IntToMoveParent>{} ]]
	[[= ks::reflect::Bare<"HDRColorScale",
	ks::reflect::Net{ .enc = ks::reflect::WireEnc::Float }, RecvProxy_HDRColorScale>{} ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CLightGlow, CBaseEntity );
	DECLARE_CLIENTCLASS();

	CLightGlow();

// CBaseEntity overrides.
public:

	void	OnDataChanged_Impl( DataUpdateType_t updateType );
	bool	Simulate_Impl( void );
	void	ClientThink_Impl( void );

public:
	
	[[= ks::reflect::Net{} ]] int					m_nHorizontalSize;
	[[= ks::reflect::Net{} ]] int					m_nVerticalSize;
	[[= ks::reflect::Net{} ]] int					m_nMinDist;
	[[= ks::reflect::Net{} ]] int					m_nMaxDist;
	[[= ks::reflect::Net{} ]] int					m_nOuterMaxDist;
	[[= ks::reflect::Net{} ]] int					m_spawnflags;
	CLightGlowOverlay	m_Glow;

	[[= ks::reflect::Net{} ]] float				m_flGlowProxySize;
};

class CMaterialModifyControl : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CMaterialModifyControl > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs (assert_definition, import_export_decl) declaring the
	// implicit special members of a module class lazily, e.g. under members_of() in the reflection emitters.
	~CMaterialModifyControl() noexcept;
private:
	[[= ks::reflect::NetTable{ .name = "DT_MaterialModifyControl" } ]]
	static constexpr bool ks_class = true;

public:

	DECLARE_CLASS( CMaterialModifyControl, CBaseEntity );

	CMaterialModifyControl();

	void OnPreDataChanged_Impl( DataUpdateType_t updateType );
	void OnDataChanged_Impl( DataUpdateType_t updateType );
	bool ShouldDraw_Impl();

	IMaterial *GetMaterial( void )					{ return m_pMaterial; }
	const char *GetMaterialVariableName( void )		{ return m_szMaterialVar; }
	const char *GetMaterialVariableValue( void )	{ return m_szMaterialVarValue; }

	DECLARE_CLIENTCLASS();

	// Animated texture and Float Lerp usage
	bool	HasNewAnimationCommands( void )			{ return m_bHasNewAnimationCommands; }
	void	ClearAnimationCommands( void )			{ m_bHasNewAnimationCommands = false; }

	// Animated texture usage
	void	GetAnimationCommands( materialanimcommands_t *pCommands );

	// FloatLerp usage
	void	GetFloatLerpCommands( materialfloatlerpcommands_t *pCommands );

	void	SetAnimationStartTime( float flTime )
	{
		m_flAnimationStartTime = flTime;
	}
	float	GetAnimationStartTime( void ) const
	{
		return m_flAnimationStartTime;
	}

	MaterialModifyMode_t GetModifyMode( void ) const
	{
		return ( MaterialModifyMode_t)m_nModifyMode;
	}
private:

	[[= ks::reflect::Net{} ]] char m_szMaterialName[MATERIAL_MODIFY_STRING_SIZE];
	[[= ks::reflect::Net{} ]] char m_szMaterialVar[MATERIAL_MODIFY_STRING_SIZE];
	[[= ks::reflect::Net{} ]] char m_szMaterialVarValue[MATERIAL_MODIFY_STRING_SIZE];
	IMaterial		*m_pMaterial;

	bool	m_bHasNewAnimationCommands;

	// Animation commands from the server
	[[= ks::reflect::Net{} ]] int		m_iFrameStart;
	[[= ks::reflect::Net{} ]] int		m_iFrameEnd;
	[[= ks::reflect::Net{} ]] bool	m_bWrap;
	[[= ks::reflect::Net{} ]] float	m_flFramerate;
	[[= ks::reflect::Net{} ]] bool	m_bNewAnimCommandsSemaphore;
	bool	m_bOldAnimCommandsSemaphore;

	// Float lerp commands from the server
	[[= ks::reflect::Net{} ]] float	m_flFloatLerpStartValue;
	[[= ks::reflect::Net{} ]] float	m_flFloatLerpEndValue;
	[[= ks::reflect::Net{} ]] float	m_flFloatLerpTransitionTime;
	[[= ks::reflect::Net{} ]] bool	m_bFloatLerpWrap;
	float	m_flAnimationStartTime;

	[[= ks::reflect::Net{} ]] int		m_nModifyMode;
};

class [[= MaterialProxyName{ .name = "IsNPC" } ]] CProxyIsNPC : public CResultProxy
{
public:
	bool Init_Impl( IMaterial *pMaterial, KeyValues *pKeyValues );
	void OnBind_Impl( void *pC_BaseEntity );

public:
	CFloatInput	m_Factor;
};

class [[= MaterialProxyName{ .name = "lampbeam" } ]] CLampBeamProxy : public CEntityMaterialProxy
{
public:
						CLampBeamProxy( void );
	~CLampBeamProxy() noexcept;
	bool		Init_Impl( IMaterial *pMaterial, KeyValues* pKeyValues );
	void		OnBindEntity_Impl( CBaseEntity *pC_BaseEntity );

	IMaterial *	GetMaterial_Impl();

public:
	IMaterialVar		*m_pFadeValue;
};

class [[= MaterialProxyName{ .name = "lamphalo" } ]] CLampHaloProxy : public CEntityMaterialProxy
{
public:
						CLampHaloProxy( void );
	~CLampHaloProxy() noexcept;
	bool		Init_Impl( IMaterial *pMaterial, KeyValues *pKeyValues );
	void		OnBindEntity_Impl( CBaseEntity *pC_BaseEntity );

	IMaterial *	GetMaterial_Impl();

public:
	IMaterialVar		*m_pFadeValue;
};

class [[= MaterialProxyName{ .name = "MaterialModify" } ]] CMaterialModifyProxy : public CBaseAnimatedTextureProxy
{
public:
	CMaterialModifyProxy();
	~CMaterialModifyProxy() noexcept;
	bool Init_Impl( IMaterial *pMaterial, KeyValues *pKeyValues );
	void OnBind_Impl( void *pEntity );
	IMaterial *GetMaterial_Impl();

public:
	void OnBindSetVar( CMaterialModifyControl *pControl );
	void OnBindAnimatedTexture( CMaterialModifyControl *pControl );
	void OnBindFloatLerp( CMaterialModifyControl *pControl );
	float GetAnimationStartTime( void* pArg );
	void AnimationWrapped( void* pArg );

	IMaterial	*m_pMaterial;
	
	// texture animation stuff
	int			m_iFrameStart;
	int			m_iFrameEnd;
	bool		m_bReachedEnd;
	bool		m_bCustomWrap;
	float		m_flCustomFramerate;

	// float lerp stuff
	IMaterialVar *m_pMaterialVar;
	int			m_flStartValue;
	int			m_flEndValue;
	float		m_flStartTime;
	float		m_flTransitionTime;
};

class [[= MaterialProxyName{ .name = "MaterialModifyAnimated" } ]] CMaterialModifyAnimatedProxy : public CBaseAnimatedTextureProxy
{
public:
	CMaterialModifyAnimatedProxy() {};
	~CMaterialModifyAnimatedProxy() {};
	bool Init_Impl( IMaterial *pMaterial, KeyValues *pKeyValues );
	void OnBind_Impl( void *pEntity );

	float GetAnimationStartTime( void* pBaseEntity );
	void AnimationWrapped( void* pC_BaseEntity );

public:
	IMaterial	*m_pMaterial;
	int			m_iFrameStart;
	int			m_iFrameEnd;
	bool		m_bReachedEnd;
	float		m_flStartTime;
	bool		m_bCustomWrap;
	float		m_flCustomFramerate;
};

class [[= MaterialProxyName{ .name = "Add" } ]] CAddProxy : public CFunctionProxy
{
public:
	bool Init_Impl( IMaterial *pMaterial, KeyValues *pKeyValues );
	void OnBind_Impl( void *pC_BaseEntity );
};

class [[= MaterialProxyName{ .name = "Modulo" } ]] CModProxy : public CFunctionProxy
{
public:
	bool Init_Impl( IMaterial *pMaterial, KeyValues *pKeyValues );
	void OnBind_Impl( void *pC_BaseEntity );
};

class [[= MaterialProxyName{ .name = "Subtract" } ]] CSubtractProxy : public CFunctionProxy
{
public:
	bool Init_Impl( IMaterial *pMaterial, KeyValues *pKeyValues );
	void OnBind_Impl( void *pC_BaseEntity );
};

class [[= MaterialProxyName{ .name = "Multiply" } ]] CMultiplyProxy : public CFunctionProxy
{
public:
	bool Init_Impl( IMaterial *pMaterial, KeyValues *pKeyValues );
	void OnBind_Impl( void *pC_BaseEntity );
};

class [[= MaterialProxyName{ .name = "Divide" } ]] CDivideProxy : public CFunctionProxy
{
public:
	bool Init_Impl( IMaterial *pMaterial, KeyValues *pKeyValues );
	void OnBind_Impl( void *pC_BaseEntity );
};

class [[= MaterialProxyName{ .name = "Clamp" } ]] CClampProxy : public CFunctionProxy
{
public:
	bool Init_Impl( IMaterial *pMaterial, KeyValues *pKeyValues );
	void OnBind_Impl( void *pC_BaseEntity );

public:
	CFloatInput m_Min;
	CFloatInput m_Max;
};

class [[= MaterialProxyName{ .name = "Sine" } ]] CSineProxy : public CResultProxy
{
public:
	bool Init_Impl( IMaterial *pMaterial, KeyValues *pKeyValues );
	void OnBind_Impl( void *pC_BaseEntity );

public:
	CFloatInput m_SinePeriod;
	CFloatInput m_SineMax;
	CFloatInput m_SineMin;
	CFloatInput m_SineTimeOffset;
};

class [[= MaterialProxyName{ .name = "Equals" } ]] CEqualsProxy : public CFunctionProxy
{
public:
	void OnBind_Impl( void *pC_BaseEntity );
};

class [[= MaterialProxyName{ .name = "Frac" } ]] CFracProxy : public CFunctionProxy
{
public:
	void OnBind_Impl( void *pC_BaseEntity );
};

class [[= MaterialProxyName{ .name = "Int" } ]] CIntProxy : public CFunctionProxy
{
public:
	void OnBind_Impl( void *pC_BaseEntity );
};

class [[= MaterialProxyName{ .name = "LinearRamp" } ]] CLinearRampProxy : public CResultProxy
{
public:
	bool Init_Impl( IMaterial *pMaterial, KeyValues *pKeyValues );
	void OnBind_Impl( void *pC_BaseEntity );

public:
	CFloatInput m_Rate;
	CFloatInput m_InitialValue;
};

class [[= MaterialProxyName{ .name = "UniformNoise" } ]] CUniformNoiseProxy : public CResultProxy
{
public:
	bool Init_Impl( IMaterial *pMaterial, KeyValues *pKeyValues );
	void OnBind_Impl( void *pC_BaseEntity );

public:
	CFloatInput	m_flMinVal;
	CFloatInput	m_flMaxVal;
};

class [[= MaterialProxyName{ .name = "GaussianNoise" } ]] CGaussianNoiseProxy : public CResultProxy
{
public:
	bool Init_Impl( IMaterial *pMaterial, KeyValues *pKeyValues );
	void OnBind_Impl( void *pC_BaseEntity );

public:
	CFloatInput m_Mean;
	CFloatInput m_StdDev;
	CFloatInput	m_flMinVal;
	CFloatInput	m_flMaxVal;
};

class [[= MaterialProxyName{ .name = "Exponential" } ]] CExponentialProxy : public CFunctionProxy
{
public:
	bool Init_Impl( IMaterial *pMaterial, KeyValues *pKeyValues );
	void OnBind_Impl( void *pC_BaseEntity );

public:
	CFloatInput	m_Scale;
	CFloatInput	m_Offset;
	CFloatInput	m_flMinVal;
	CFloatInput	m_flMaxVal;
};

class [[= MaterialProxyName{ .name = "Abs" } ]] CAbsProxy : public CFunctionProxy
{
public:
	void OnBind_Impl( void *pC_BaseEntity );
};

class [[= MaterialProxyName{ .name = "Empty" } ]] CEmptyProxy : public IMaterialProxy
{
public:
	CEmptyProxy() {}
	~CEmptyProxy() {}
	bool Init_Impl( IMaterial *pMaterial, KeyValues *pKeyValues ) { return true; }
	void OnBind_Impl( void *pC_BaseEntity ) {}
	IMaterial *GetMaterial_Impl() { return nullptr; }
};

class [[= MaterialProxyName{ .name = "LessOrEqual" } ]] CLessOrEqualProxy : public CFunctionProxy
{
public:
	bool Init_Impl( IMaterial *pMaterial, KeyValues *pKeyValues );
	void OnBind_Impl( void *pC_BaseEntity );

public:
	IMaterialVar *m_pLessVar;
	IMaterialVar *m_pGreaterVar;
};

class [[= MaterialProxyName{ .name = "WrapMinMax" } ]] CWrapMinMaxProxy : public CFunctionProxy
{
public:
	bool Init_Impl( IMaterial *pMaterial, KeyValues *pKeyValues );
	void OnBind_Impl( void *pC_BaseEntity );

public:
	CFloatInput	m_flMinVal;
	CFloatInput	m_flMaxVal;
};

class [[= MaterialProxyName{ .name = "RemapValClamp" } ]] CRemapValClampedProxy : public CFunctionProxy
{
public:
	bool Init_Impl( IMaterial *pMaterial, KeyValues *pKeyValues );
	void OnBind_Impl( void *pC_BaseEntity );

public:
	CFloatInput m_RangeInMin;
	CFloatInput m_RangeInMax;
	CFloatInput m_RangeOutMin;
	CFloatInput m_RangeOutMax;
};

class [[= MaterialProxyName{ .name = "TextureTransform" } ]] CTextureTransformProxy : public CResultProxy
{
public:
	bool Init_Impl( IMaterial *pMaterial, KeyValues *pKeyValues );
	void OnBind_Impl( void *pC_BaseEntity );

public:
	IMaterialVar *m_pCenterVar;
	IMaterialVar *m_pScaleVar;
	IMaterialVar *m_pRotateVar;
	IMaterialVar *m_pTranslateVar;
};

class [[= MaterialProxyName{ .name = "MatrixRotate" } ]] CMatrixRotateProxy : public CResultProxy
{
public:
	bool Init_Impl( IMaterial *pMaterial, KeyValues *pKeyValues );
	void OnBind_Impl( void *pC_BaseEntity );

public:
	CFloatInput	m_Angle;
	IMaterialVar *m_pAxisVar;
};

enum combine_result_t
{
	COMBINE_NOT_STARTED,
	COMBINE_IN_PROCESS,
	COMBINE_SUCCEEDED,
	COMBINE_FAILED,
};

struct model_combine_t
{
	model_combine_t& operator=( const model_combine_t& src )
	{
		if ( this == &src )
		{
			return *this;
		}

		nCombinedModelIndex = src.nCombinedModelIndex;
		vecModelsToCombine = src.vecModelsToCombine;
		pRequesterCallbackList = src.pRequesterCallbackList;
		iCombineRequestIndex = src.iCombineRequestIndex;
		iCombineResult = src.iCombineResult;

		return *this;
	}

	bool operator==( const model_combine_t &val ) const 
	{ 
		if ( std::ssize( vecModelsToCombine ) != std::ssize( val.vecModelsToCombine ) )
		{
			return false;
		}
		for ( int i = 0; i < std::ssize( vecModelsToCombine ); i++ )
		{
			if ( ( vecModelsToCombine[ i ].m_iszModelName != val.vecModelsToCombine[i].m_iszModelName ) ||
				 ( vecModelsToCombine[ i ].m_nBodyGroupSubModelSelection != val.vecModelsToCombine[i].m_nBodyGroupSubModelSelection ) )
			{
				return false;
			}
			for ( int j = 0; j < COMBINER_MAX_MATERIALS_PER_INPUT_MODEL; j++ )
			{
				for ( int k = 0; k < COMBINER_MAX_TEXTURES_PER_MATERIAL; k++ )
				{
					if ( ( vecModelsToCombine[ i ].m_textureSubstitutes[ j ][ k ].m_iszMaterialParam != val.vecModelsToCombine[ i ].m_textureSubstitutes[ j ][ k ].m_iszMaterialParam ) ||
						 ( vecModelsToCombine[ i ].m_textureSubstitutes[ j ][ k ].m_pVTFTexture != val.vecModelsToCombine[ i ].m_textureSubstitutes[ j ][ k ].m_pVTFTexture ) )
					{
						return false;
					}
				}
			}
		}

		return true; 
	}

	int														nCombinedModelIndex;
	std::vector< SCombinerModelInput_t >				vecModelsToCombine;
	std::vector< IModelCombinerRequesterInterface* >	pRequesterCallbackList;
	int														iCombineRequestIndex;
	combine_result_t										iCombineResult;
};

class CModelCombiner : public CAutoGameSystem
{
public:
	CModelCombiner();

	// Request a combined model to be created for the base model and the attached additional models.
	// The requester it must derive from IModelCombinerRequesterInterface. The ModelCombineFinished
	// function will be called with the result of the combine request.
	bool	CombineModel( IModelCombinerRequesterInterface *pRequester, const char *pszBaseModel, std::vector< const char * > *vecAdditionalModels );
	bool	CombineModel( IModelCombinerRequesterInterface *pRequester, const std::vector< SCombinerModelInput_t > &vecModelsToCombine );

	// Call this when you're being destroyed. It'll remove you from any pending callback lists.
	void	AbortCombineModelFor( IModelCombinerRequesterInterface *pRequester );

public:
	model_combine_t	*FindCombineRequestForIndex( int iCombineIndex );
	void	LevelShutdownPostEntity_Impl( void );
	void	DumpStats( void );

private:
	void	FillOutCombineRequest( model_combine_t *pRequest, IModelCombinerRequesterInterface *pRequester, const char *pszBaseModel, std::vector< const char * > *vecAdditionalModels );
	void	FillOutCombineRequest( model_combine_t *pRequest, IModelCombinerRequesterInterface *pRequester, const std::vector< SCombinerModelInput_t > &vecModelsToCombine );
	bool	CombineRequestExists( model_combine_t *pRequest, combine_result_t *iResult, int *iIndex );
	void	AddRequesterToCallbackList( int iIndex, IModelCombinerRequesterInterface *pRequester );

private:
	std::vector< std::unique_ptr< model_combine_t > >	m_vecCombines;
	int									m_nNextCombineIndex;
};
