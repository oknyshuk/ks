// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2006 Valve Corporation

#pragma once

// The particle operator classes of builtin_particle_emitters.cpp (their members are defined there). They are a part of
// the closed set ParticleOperatorKinds (particle_operator_kinds.h).

import ks.core.basetypes;
import ks.core.numeric;
import ks.core.platform;
import ks.core.types;
import ks.math.compressed_vector;
import ks.math.fltx4;
import ks.math.mathlib;
import ks.math.ssemath;
import ks.math.vector;
import ks.platform;
import ks.simd;
#include "particles/particles.h"

struct InstantaneousEmitterContext_t;
struct MaintainEmitterContext_t;


class C_OP_InstantaneousEmitter : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_InstantaneousEmitter );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint64 GetReadControlPointMask_Impl() const;

	uint64 GetNonPositionalControlPointMask_Impl() const;

	uint32 Emit_Impl( CParticleCollection *pParticles, float flCurStrength, 
						 void *pContext ) const;

	// unpack structure will be applied by creator. add extra initialization needed here
	void InitParams_Impl( CParticleSystemDefinition *pDef );

	void StopEmission_Impl( CParticleCollection *pParticles, void *pContext, bool bInfiniteOnly ) const;

	void StartEmission_Impl( CParticleCollection *pParticles, void *pContext, bool bInfiniteOnly ) const;

	// Called when the SFM wants to skip forward in time
	void SkipToTime_Impl( float flTime, CParticleCollection *pParticles, void *pContext ) const;

	void InitializeContextData_Impl( CParticleCollection *pParticles, void *pContext ) const;

	void Restart_Impl( CParticleCollection *pParticles, void *pContext );

	std::size_t GetRequiredContextBytes_Impl( void ) const;

	bool MayCreateMoreParticles_Impl( CParticleCollection const *pParticles, void *pContext ) const;

	void UpdateActualParticlesToEmit( CParticleCollection *pParticles, InstantaneousEmitterContext_t *pCtx, bool bForceUpdate = false ) const;

	int m_nParticlesToEmit;
	int m_nMinParticlesToEmit;
	float m_flStartTime;
	float m_flStartTimeMax;
	int m_nMaxEmittedPerFrame;
	int m_nScaleControlPoint;
	int m_nScaleControlPointField;
	int m_nSnapshotControlPoint;
};

class C_OP_ContinuousEmitter : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_ContinuousEmitter );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint64 GetReadControlPointMask_Impl() const;

	uint64 GetNonPositionalControlPointMask_Impl() const;

	void InitParams_Impl( CParticleSystemDefinition *pDef );

	uint32 Emit_Impl( CParticleCollection *pParticles, float flCurStrength,
						 void *pContext ) const ;

	inline bool IsInfinitelyEmitting() const;

	void StopEmission_Impl( CParticleCollection *pParticles, void *pContext, bool bInfiniteOnly ) const;
	void StartEmission_Impl( CParticleCollection *pParticles, void *pContext, bool bInfiniteOnly ) const;

	void InitializeContextData_Impl( CParticleCollection *pParticles, void *pContext ) const;

	void Restart_Impl( CParticleCollection *pParticles, void *pContext );

	// Called when the SFM wants to skip forward in time
	// Currently hacked for save/load pre-sim - correct solution is to serialize rather 
	// than skip-to-time and simulate
	void SkipToTime_Impl( float flTime, CParticleCollection *pParticles, void *pContext ) const;

	std::size_t GetRequiredContextBytes_Impl( void ) const;

	bool MayCreateMoreParticles_Impl( CParticleCollection const *pParticles, void *pContext ) const;

	bool ShouldRun_Impl( bool bApplyingParentKillList ) const;

	float m_flEmissionDuration;
	float m_flStartTime;
	float m_flEmitRate;
	float m_flTimePerEmission;
	float m_flEmissionScale;
	int	  m_nScaleControlPoint;
	int   m_nScaleControlPointField;
	bool  m_bScalePerParticle;
	bool  m_bInitFromKilledParentParticles;
};

class C_OP_NoiseEmitter : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_NoiseEmitter );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	void InitParams_Impl( CParticleSystemDefinition *pDef );

	uint32 Emit_Impl( CParticleCollection *pParticles, float flCurStrength,
		void *pContext ) const ;

	inline bool IsInfinitelyEmitting() const;

	void StopEmission_Impl( CParticleCollection *pParticles, void *pContext, bool bInfiniteOnly ) const;
	void StartEmission_Impl( CParticleCollection *pParticles, void *pContext, bool bInfiniteOnly ) const;
	 
	void InitializeContextData_Impl( CParticleCollection *pParticles, void *pContext ) const;

	void Restart_Impl( CParticleCollection *pParticles, void *pContext );

	// Called when the SFM wants to skip forward in time
	void SkipToTime_Impl( float flTime, CParticleCollection *pParticles, void *pContext ) const;

	std::size_t GetRequiredContextBytes_Impl( void ) const;

	bool MayCreateMoreParticles_Impl( CParticleCollection const *pParticles, void *pContext ) const;

	float	m_flEmissionDuration;
	float	m_flStartTime;
	float	m_flTimePerEmission;
	float	m_flEmissionScale;
	bool	m_bAbsVal, m_bAbsValInv;
	float	m_flOffset;
	float	m_flOutputMin;
	float	m_flOutputMax;
	float	m_flNoiseScale, m_flNoiseScaleLoc;
	Vector  m_vecOffsetLoc;
	float   m_flWorldTimeScale;
};

class C_OP_MaintainEmitter : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_MaintainEmitter );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint64 GetReadControlPointMask_Impl() const;

	uint64 GetNonPositionalControlPointMask_Impl() const;

	uint32 Emit_Impl( CParticleCollection *pParticles, float flCurStrength, 
		void *pContext ) const;

	// unpack structure will be applied by creator. add extra initialization needed here
	void InitParams_Impl( CParticleSystemDefinition *pDef );

	void InitializeContextData_Impl( CParticleCollection *pParticles, void *pContext ) const;

	void StartEmission_Impl( CParticleCollection *pParticles, void *pContext, bool bInfiniteOnly ) const;

	void StopEmission_Impl( CParticleCollection *pParticles, void *pContext, bool bInfiniteOnly ) const;

	void Restart_Impl( CParticleCollection *pParticles, void *pContext );

	bool MayCreateMoreParticles_Impl( CParticleCollection const *pParticles, void *pContext ) const;

	std::size_t GetRequiredContextBytes_Impl( void ) const;

	void UpdateActualParticlesToMaintain( CParticleCollection *pParticles, MaintainEmitterContext_t *pCtx ) const;

	int m_nParticlesToMaintain;
	float m_flStartTime;
	int m_nScaleControlPoint;
	int m_nScaleControlPointField;
	int m_nSnapshotControlPoint;
};
