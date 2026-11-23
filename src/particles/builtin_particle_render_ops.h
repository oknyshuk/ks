// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2006 Valve Corporation

#pragma once

// The particle operator classes of builtin_particle_render_ops.cpp (their members are defined there). They are a part of
// the closed set ParticleOperatorKinds (particle_operator_kinds.h).

import ks.core.basetypes;
import ks.core.dbg;
import ks.core.numeric;
import ks.core.types;
import ks.math.compressed_vector;
import ks.math.fltx4;
import ks.math.mathlib;
import ks.math.pfns;
import ks.math.polyhedron;
import ks.math.ssemath;
import ks.math.vector;
import ks.math.vector2d;
import ks.math.vector4d;
import ks.math.vmatrix;
import ks.platform;
import ks.simd;
import ks.tier1.interfaces;
import ks.tier1.strtools;
#include "particles/particles.h"
#include "filesystem.h"
#include "tier2/tier2.h"
#include "tier2/fileutils.h"
#include "tier2/renderutils.h"
#include "tier2/beamsegdraw.h"
import std;
import std.compat;
#include "materialsystem/imesh.h"
#include "materialsystem/itexture.h"
#include "materialsystem/imaterial.h"
#include "materialsystem/imaterialvar.h"
#include "bitmap/psheet.h"
#include "particles_internal.h"
#ifdef USE_BLOBULATOR
#endif

struct SpriteRenderInfo_t;
struct SpriteTrailRenderInfo_t;
struct FastSpriteTrailVertex_t;

struct CullSystemByControlPointData_t
{
	int m_nCullControlPoint;		// Control point who's position and orientation we use for culling (-1 for no culling)
	int m_nViewRecursionDepthStart; // Start culling at this view recursion depth (-1 for no culling)
};
constexpr auto MAX_MODEL_CHOICES = 1;

class C_OP_RenderPoints : public CParticleRenderOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_RenderPoints );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint64 GetReadControlPointMask_Impl() const;

	void Render_Impl( IMatRenderContext *pRenderContext, CParticleCollection *pParticles, const Vector4D &vecDiffuseModulation, void *pContext, int nViewRecursionDepth ) const;

	struct C_OP_RenderPointsContext_t
	{
		CParticleVisibilityData m_VisibilityData;
		int		m_nQueryHandle;
	};

	std::size_t GetRequiredContextBytes_Impl( void ) const;

	void InitializeContextData_Impl( CParticleCollection *pParticles, void *pContext ) const;
};

class C_OP_RenderSprites : public C_OP_RenderPoints
{
	DECLARE_PARTICLE_OPERATOR( C_OP_RenderSprites );

	struct C_OP_RenderSpritesContext_t
	{
		unsigned int m_nOrientationVarToken;
		unsigned int m_nOrientationMatrixVarToken;
		CParticleVisibilityData m_VisibilityData;
		int		m_nQueryHandle;
		bool	m_bDidPerfWarning;
		bool	m_bPerParticleGlow;
		
	};

	std::size_t GetRequiredContextBytes_Impl( void ) const;

	void InitializeContextData_Impl( CParticleCollection *pParticles, void *pContext ) const;

	uint64 GetReadControlPointMask_Impl() const;

	uint32 GetReadAttributes_Impl( void ) const;

	int GetParticlesToRender_Impl( CParticleCollection *pParticles, void *pContext, int nFirstParticle, int nRemainingVertices, int nRemainingIndices, int *pVertsUsed, int *pIndicesUsed ) const;
	void Render_Impl( IMatRenderContext *pRenderContext, CParticleCollection *pParticles, const Vector4D &vecDiffuseModulation, void *pContext, int nViewRecursionDepth ) const;
	void RenderUnsorted_Impl( CParticleCollection *pParticles, void *pContext, IMatRenderContext *pRenderContext, CMeshBuilder &meshBuilder, int nVertexOffset, int nFirstParticle, int nParticleCount ) const;
	void RenderSpriteCard( CMeshBuilder &meshBuilder, SpriteRenderInfo_t& info, int hParticle, ParticleRenderData_t const *pSortList ) const;
	template<bool bPerParticleOutline, bool bDoNormals, class T> void RenderSpriteCardNew( CMeshBuilder &meshBuilder, SpriteRenderInfo_t& info, T const *pSortList ) const;
	void RenderTwoSequenceSpriteCardNew(  CMeshBuilder &meshBuilder, SpriteRenderInfo_t& info, ParticleFullRenderData_Scalar_View const *pSortList ) const;


	void RenderNonSpriteCardCameraFacingOld( CParticleCollection *pParticles, const Vector4D &vecDiffuseModulation, void *pContext, IMatRenderContext *pRenderContext, IMaterial *pMaterial ) const;
	void RenderNonSpriteCardCameraFacing( CParticleCollection *pParticles, const Vector4D &vecDiffuseModulation, void *pContext, IMatRenderContext *pRenderContext, IMaterial *pMaterial ) const;

	void RenderNonSpriteCardZRotating( CMeshBuilder &meshBuilder, SpriteRenderInfo_t& info, int hParticle, const Vector& vecCameraPos, ParticleRenderData_t const *pSortList ) const;
	void RenderNonSpriteCardZRotating( CParticleCollection *pParticles, const Vector4D &vecDiffuseModulation, void *pContext, IMatRenderContext *pRenderContext, IMaterial *pMaterial ) const;
	void RenderUnsortedNonSpriteCardZRotating( CParticleCollection *pParticles, void *pContext, IMatRenderContext *pRenderContext, CMeshBuilder &meshBuilder, int nVertexOffset, int nFirstParticle, int nParticleCount ) const;
	void RenderUnsortedNonSpriteCardZRotatingOld( CParticleCollection *pParticles, void *pContext, IMatRenderContext *pRenderContext, CMeshBuilder &meshBuilder, int nVertexOffset, int nFirstParticle, int nParticleCount ) const;

	void RenderNonSpriteCardOriented( CMeshBuilder &meshBuilder, SpriteRenderInfo_t& info, int hParticle, const Vector& vecCameraPos, ParticleRenderData_t const *pSortList ) const;
	void RenderNonSpriteCardOriented( CParticleCollection *pParticles, const Vector4D &vecDiffuseModulation, void *pContext, IMatRenderContext *pRenderContext, IMaterial *pMaterial ) const;
	void RenderUnsortedNonSpriteCardOriented( CParticleCollection *pParticles, void *pContext, IMatRenderContext *pRenderContext, CMeshBuilder &meshBuilder, int nVertexOffset, int nFirstParticle, int nParticleCount ) const;

	// cycles per second
	float	m_flAnimationRate;
	float	m_flAnimationRate2;
	bool	m_bFitCycleToLifetime;
	bool	m_bAnimateInFPS;
	int		m_nOrientationType;
	int		m_nOrientationControlPoint;
	CullSystemByControlPointData_t m_cullData;
};

class C_OP_RenderSpritesTrail : public CParticleRenderOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_RenderSpritesTrail );

	struct C_OP_RenderSpriteTrailContext_t
	{
		CParticleVisibilityData m_VisibilityData;
		int		m_nQueryHandle;
	};

	uint64 GetReadControlPointMask_Impl() const;

	std::size_t GetRequiredContextBytes_Impl( void ) const;

	void InitializeContextData_Impl( CParticleCollection *pParticles, void *pContext ) const;

	uint32 GetWrittenAttributes_Impl( void ) const;

	void InitParams_Impl( CParticleSystemDefinition *pDef );

	uint32 GetReadAttributes_Impl( void ) const;

	int GetParticlesToRender_Impl( CParticleCollection *pParticles, void *pContext, int nFirstParticle, int nRemainingVertices, int nRemainingIndices, int *pVertsUsed, int *pIndicesUsed ) const ;
	void Render_Impl( IMatRenderContext *pRenderContext, CParticleCollection *pParticles, const Vector4D &vecDiffuseModulation, void *pContext, int nViewRecursionDepth ) const;
	void RenderUnsorted_Impl( CParticleCollection *pParticles, void *pContext, IMatRenderContext *pRenderContext, CMeshBuilder &meshBuilder, int nVertexOffset, int nFirstParticle, int nParticleCount ) const;

	bool RenderSpriteTrail( CMeshBuilder &meshBuilder, 
							int nCurrentVertex, int nCurrentIndex,
							SpriteTrailRenderInfo_t& info, int hParticle,
							const Vector &vecCameraPos, float flOODt, ParticleRenderData_t const *pSortList ) const;

	template <bool bFastPath>
	bool RenderSpriteTrailSpriteCard( CMeshBuilder &meshBuilder, int nCurrentVertex, // Slow method params
							FastSpriteTrailVertex_t *__restrict__ pVertices, uint32 *__restrict__ pIndices, int nIndexOffset,	// Fast method params
							SpriteTrailRenderInfo_t& info, int hParticle, 
							float flOODt, ParticleRenderData_t const *pSortlist ) const;

	Vector4D m_FadeColor;
	float m_flAnimationRate;
	float m_flLengthFadeInTime;
	float m_flMaxLength;
	float m_flMinLength;
	bool m_bConstrainRadius;
	bool m_bIgnoreDT;
	CullSystemByControlPointData_t m_cullData;
};

class C_OP_RenderRope : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_RenderRope );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	void InitializeContextData_Impl( CParticleCollection *pParticles, void *pContext ) const;

	std::size_t GetRequiredContextBytes_Impl( void ) const;

	void InitParams_Impl( CParticleSystemDefinition *pDef );

	uint64 GetReadControlPointMask_Impl() const;

	bool IsOrderImportant_Impl() const;

	int GetParticlesToRender_Impl( CParticleCollection *pParticles, void *pContext, int nFirstParticle, int nRemainingVertices, int nRemainingIndices, int *pVertsUsed, int *pIndicesUsed ) const;
	void Render_Impl( IMatRenderContext *pRenderContext, CParticleCollection *pParticles, const Vector4D &vecDiffuseModulation, void *pContext, int nViewRecursionDepth ) const;
	void RenderSpriteCard( CParticleCollection *pParticles, const Vector4D &vecDiffuseModulation, void *pContext, IMaterial *pMaterial ) const;
	void RenderUnsorted_Impl( CParticleCollection *pParticles, void *pContext, IMatRenderContext *pRenderContext, CMeshBuilder &meshBuilder, int nVertexOffset, int nFirstParticle, int nParticleCount ) const;

	template< class T >
	void RenderSpriteCard_Internal( T *pVertices, CCachedParticleBatches *pCachedBatches, IMesh *pMesh, CMeshBuilder &meshBuilder, 
		int nSegmentsAvailableInBuffer, int nNumSegmentsIWillRenderPerBatch, float flMaterialMappingHeight,
		CParticleCollection *pParticles, const Vector4D &vecDiffuseModulation ) const;

	int		m_nSubdivCount;
	int		m_nScaleCP1;
	int		m_nScaleCP2;

	float	m_flTexelSizeInUnits;
	float	m_flTextureScale;
	float	m_flTextureScrollRate;
	float	m_flTextureOffset;
	float	m_flTStep;

	bool	m_bScaleByControlPointDistance;
	bool	m_bScaleScrollByControlPointDistance;
	bool	m_bScaleOffsetByControlPointDistance;
	bool	m_bUsesCPScaling;

	CullSystemByControlPointData_t m_cullData;
};

class C_OP_RenderScreenVelocityRotate : public CParticleRenderOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_RenderScreenVelocityRotate );

	float m_flRotateRateDegrees;
	float m_flForwardDegrees;

	struct C_OP_RenderScreenVelocityRotateContext_t
	{
		CParticleVisibilityData m_VisibilityData;
		int		m_nQueryHandle;
	};

	std::size_t GetRequiredContextBytes_Impl( void ) const;

	uint64 GetReadControlPointMask_Impl() const;

	void InitializeContextData_Impl( CParticleCollection *pParticles, void *pContext ) const;
	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	void Render_Impl( IMatRenderContext *pRenderContext, CParticleCollection *pParticles, const Vector4D &vecDiffuseModulation, void *pContext, int nViewRecursionDepth ) const;
};

class C_OP_RenderModels : public CParticleRenderOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_RenderModels );


	uint32 GetReadAttributes_Impl( void ) const;

	uint32 GetWrittenAttributes_Impl( void ) const;

	bool IsBatchable_Impl() const;

	void Render_Impl( IMatRenderContext *pRenderContext, CParticleCollection *pParticles, const Vector4D &vecDiffuseModulation, void *pContext, int nViewRecursionDepth ) const;

	void Precache_Impl( void );
	char m_ActivityName[256];
	char m_pszModelNames[ MAX_MODEL_CHOICES ][256];
	void *m_pModels[ MAX_MODEL_CHOICES ];
	bool m_bOrientZ;
	bool m_bScaleAnimationRate;
	int m_nAnimationScaleField;
	int m_nSkin;
	int m_nActivity;
	float m_flAnimationRate;

};

class C_OP_RenderProjected : public CParticleRenderOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_RenderProjected );

	uint32 GetReadAttributes_Impl( void ) const;

	uint32 GetWrittenAttributes_Impl( void ) const;

	void InitializeContextData_Impl( CParticleCollection *pParticles, void *pContext ) const;

	std::size_t GetRequiredContextBytes_Impl( void ) const;

	void PostSimulate_Impl( CParticleCollection *pParticles, void *pContext ) const;

	void Render_Impl( IMatRenderContext *pRenderContext, CParticleCollection *pParticles, const Vector4D &vecDiffuseModulation, void *pContext, int nViewRecursionDepth ) const;
};
