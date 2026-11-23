// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2006 Valve Corporation

#pragma once

// The particle operator classes of builtin_particle_ops.cpp (their members are defined there). They are a part of
// the closed set ParticleOperatorKinds (particle_operator_kinds.h).

import std.compat;
import ks.core.basetypes;
import ks.core.color;
import ks.core.numeric;
import ks.core.types;
import ks.core.vprof;
import ks.math.compressed_vector;
import ks.math.fltx4;
import ks.math.lightdesc;
import ks.math.mathlib;
import ks.math.ssemath;
import ks.math.ssequaternion;
import ks.math.vector;
import ks.math.vmatrix;
import ks.platform;
import ks.simd;
#include "particles/particles.h"
#include "tier2/renderutils.h"
#include "studio.h"
#include "bspflags.h"



class C_OP_BasicMovement : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_BasicMovement );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	void Operate_Impl( CParticleCollection *pParticles, float flStrength,  void *pContext ) const;

	Vector m_Gravity;
	float m_fDrag;
	int m_nMaxConstraintPasses;
};

class C_OP_FadeAndKill : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_FadeAndKill );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint32 GetReadInitialAttributes_Impl( void ) const;

	uint32 GetFilter_Impl( void ) const;

	void InitParams_Impl( CParticleSystemDefinition *pDef );
	void Operate_Impl( CParticleCollection *pParticles, float flStrength,  void *pContext ) const;

	float	m_flStartFadeInTime;
	float	m_flEndFadeInTime;
	float	m_flStartFadeOutTime;
	float	m_flEndFadeOutTime;
	float	m_flStartAlpha;
	float	m_flEndAlpha;
};

class C_OP_FadeAndKillForTracers : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_FadeAndKillForTracers );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint32 GetReadInitialAttributes_Impl( void ) const;

	uint32 GetFilter_Impl( void ) const;

	void InitParams_Impl( CParticleSystemDefinition *pDef );
	void Operate_Impl( CParticleCollection *pParticles, float flStrength,  void *pContext ) const;

	float	m_flStartFadeInTime;
	float	m_flEndFadeInTime;
	float	m_flStartFadeOutTime;
	float	m_flEndFadeOutTime;
	float	m_flStartAlpha;
	float	m_flEndAlpha;
};

class C_OP_FadeIn : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_FadeIn );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint32 GetReadInitialAttributes_Impl( void ) const;

	template<bool bRandom> [[gnu::always_inline]] inline void OperateInternal( CParticleCollection *pParticles, float flStrength,  void *pContext ) const;
	template<bool bRandom, bool bProportional> [[gnu::always_inline]] inline void OperateInternal( CParticleCollection *pParticles, float flStrength,  void *pContext ) const;
	void Operate_Impl( CParticleCollection *pParticles, float flStrength,  void *pContext ) const;

	float	m_flFadeInTimeMin;
	float	m_flFadeInTimeMax;
	float	m_flFadeInTimeExp;
	bool    m_bProportional;
};

class C_OP_FadeOut : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_FadeOut );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint32 GetReadInitialAttributes_Impl( void ) const;

	void Operate_Impl( CParticleCollection *pParticles, float flStrength,  void *pContext ) const;

	template<bool bRandomize, bool bProportional, bool bApplyBias> void OperateInternal( CParticleCollection *pParticles, float flStrength,  void *pContext ) const;
	template<bool bRandomize> void OperateInternal( CParticleCollection *pParticles, float flStrength,  void *pContext ) const;
	template<bool bRandomize, bool bProportional> void OperateInternal( CParticleCollection *pParticles, float flStrength,  void *pContext ) const;

	void InitParams_Impl( CParticleSystemDefinition *pDef );

	float	m_flFadeOutTimeMin;
	float	m_flFadeOutTimeMax;
	float	m_flFadeOutTimeExp;
	float	m_flFadeBias;
	fltx4	m_fl4BiasParam;
	bool    m_bProportional;
	bool	m_bEaseInAndOut;
	bool    m_bRandomize;

	typedef void ( C_OP_FadeOut::*OPERATE_FUNCTION )( CParticleCollection *pParticles, float flStrength,  void *pContext ) const;

	OPERATE_FUNCTION m_pOpFunction;


	
};

class C_OP_FadeInSimple : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_FadeInSimple );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint32 GetReadInitialAttributes_Impl( void ) const;

	void Operate_Impl( CParticleCollection *pParticles, float flStrength,  void *pContext ) const;

	float	m_flFadeInTime;
};

class C_OP_FadeOutSimple : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_FadeOut );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint32 GetReadInitialAttributes_Impl( void ) const;

	void Operate_Impl( CParticleCollection *pParticles, float flStrength,  void *pContext ) const;

	float	m_flFadeOutTime;
};

class C_OP_ClampScalar : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_ClampScalar );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint32 GetFilter_Impl( void ) const;

	void Operate_Impl( CParticleCollection *pParticles, float flStrength,  void *pContext ) const;

	int		m_nFieldOutput;
	float	m_flOutputMin;
	float	m_flOutputMax;
};

class C_OP_ClampVector : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_ClampVector );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint32 GetFilter_Impl( void ) const;

	void Operate_Impl( CParticleCollection *pParticles, float flStrength,  void *pContext ) const;

	int		m_nFieldOutput;
	Vector	m_vecOutputMin;
	Vector	m_vecOutputMax;
};

class C_OP_OscillateScalar : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_OscillateScalar );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint32 GetFilter_Impl( void ) const;

	void Operate_Impl( CParticleCollection *pParticles, float flStrength,  void *pContext ) const;

	float	m_RateMin;
	float	m_RateMax;
	float	m_FrequencyMin;
	float	m_FrequencyMax;
	int		m_nField;
	bool    m_bProportional, m_bProportionalOp;
	float	m_flStartTime_min;
	float	m_flStartTime_max;
	float	m_flEndTime_min;
	float	m_flEndTime_max;
	float	m_flOscMult;
	float	m_flOscAdd;
};

class C_OP_OscillateScalarSimple : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_OscillateScalarSimple );

	float	m_Rate;
	float	m_Frequency;
	int		m_nField;
	float	m_flOscMult;
	float	m_flOscAdd;
	fltx4	m_fl4MinCmp, m_fl4MaxCmp;

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint32 GetFilter_Impl( void ) const;

	void InitParams_Impl(CParticleSystemDefinition *pDef );

	void Operate_Impl( CParticleCollection *pParticles, float flStrength,  void *pContext ) const;


};

class C_OP_OscillateVector : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_OscillateVector );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint32 GetFilter_Impl( void ) const;

	void Operate_Impl( CParticleCollection *pParticles, float flStrength,  void *pContext ) const;
	
	Vector	m_RateMin;
	Vector	m_RateMax;
	Vector	m_FrequencyMin;
	Vector	m_FrequencyMax;
	int		m_nField;
	bool    m_bProportional, m_bProportionalOp;
	bool	m_bAccelerator;
	float	m_flStartTime_min;
	float	m_flStartTime_max;
	float	m_flEndTime_min;
	float	m_flEndTime_max;
	float	m_flOscMult;
	float	m_flOscAdd;
};

class C_OP_OscillateVectorSimple : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_OscillateVectorSimple );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint32 GetFilter_Impl( void ) const;

	void Operate_Impl( CParticleCollection *pParticles, float flStrength,  void *pContext ) const;

	Vector	m_Rate;
	Vector	m_Frequency;
	int		m_nField;
	float	m_flOscMult;
	float	m_flOscAdd;
};

class C_OP_DifferencePreviousParticle : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_DifferencePreviousParticle );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint32 GetFilter_Impl( void ) const;

	void Operate_Impl( CParticleCollection *pParticles, float flStrength,  void *pContext ) const;

	int		m_nFieldInput;
	int		m_nFieldOutput;
	float	m_flInputMin;
	float	m_flInputMax;
	float	m_flOutputMin;
	float	m_flOutputMax;
	bool	m_bScaleInitialRange;
	bool	m_bActiveRange;
	bool	m_bSetPreviousParticle;
};

class C_OP_RemapScalar : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_RemapScalar );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint32 GetFilter_Impl( void ) const;

	void Operate_Impl( CParticleCollection *pParticles, float flStrength,  void *pContext ) const;

	int		m_nFieldInput;
	int		m_nFieldOutput;
	float	m_flInputMin;
	float	m_flInputMax;
	float	m_flOutputMin;
	float	m_flOutputMax;
};

class C_OP_LerpScalar : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_LerpScalar );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint32 GetReadInitialAttributes_Impl( void ) const;

	uint32 GetFilter_Impl( void ) const;

	void Operate_Impl( CParticleCollection *pParticles, float flStrength,  void *pContext ) const;

	int		m_nFieldOutput;
	float	m_flOutput;
	float	m_flStartTime;
	float	m_flEndTime;
};

class C_OP_LerpEndCapScalar : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_LerpEndCapScalar );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint32 GetReadInitialAttributes_Impl( void ) const;

	uint32 GetFilter_Impl( void ) const;

	void InitializeContextData_Impl( CParticleCollection *pParticles, void *pContext ) const;

	std::size_t GetRequiredContextBytes_Impl( void ) const;

	void Operate_Impl( CParticleCollection *pParticles, float flStrength,  void *pContext ) const;

	int		m_nFieldOutput;
	float	m_flOutput;
	float	m_flLerpTime;
};

class C_OP_LerpEndCapVector : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_LerpEndCapVector );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint32 GetReadInitialAttributes_Impl( void ) const;

	uint32 GetFilter_Impl( void ) const;

	void InitializeContextData_Impl( CParticleCollection *pParticles, void *pContext ) const;

	std::size_t GetRequiredContextBytes_Impl( void ) const;

	void Operate_Impl( CParticleCollection *pParticles, float flStrength,  void *pContext ) const;

	int		m_nFieldOutput;
	Vector	m_vecOutput;
	float	m_flLerpTime;
};

class C_OP_LerpVector : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_LerpVector );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint32 GetReadInitialAttributes_Impl( void ) const;

	uint32 GetFilter_Impl( void ) const;

	void Operate_Impl( CParticleCollection *pParticles, float flStrength,  void *pContext ) const;

	int		m_nFieldOutput;
	Vector	m_vecOutput;
	float	m_flStartTime;
	float	m_flEndTime;
};

class C_OP_RemapSpeed : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_RemapSpeed );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint32 GetReadInitialAttributes_Impl( void ) const;

	uint32 GetFilter_Impl( void ) const;

	void InitParams_Impl(CParticleSystemDefinition *pDef );

	void Operate_Impl( CParticleCollection *pParticles, float flStrength,  void *pContext ) const;

	int		m_nFieldOutput;
	float	m_flInputMin;
	float	m_flInputMax;
	float	m_flOutputMin;
	float	m_flOutputMax;
	bool	m_bScaleInitialRange;
	bool	m_bScaleCurrent;
};

class C_OP_RemapSpeedtoCP : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_RemapSpeedtoCP );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint32 GetFilter_Impl( void ) const;

	uint64 GetReadControlPointMask_Impl() const;

	bool ShouldRunBeforeEmitters_Impl( void ) const;
	void InitParams_Impl(CParticleSystemDefinition *pDef );

	void Operate_Impl( CParticleCollection *pParticles, float flStrength,  void *pContext ) const;

	int		m_nInControlPointNumber;
	int		m_nOutControlPointNumber;
	int		m_nField;
	float	m_flInputMin;
	float	m_flInputMax;
	float	m_flOutputMin;
	float	m_flOutputMax;
};

class C_OP_RemapModelVolumetoCP : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_RemapModelVolumetoCP );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint32 GetFilter_Impl( void ) const;

	uint64 GetReadControlPointMask_Impl() const;

	bool ShouldRunBeforeEmitters_Impl( void ) const;
	void InitParams_Impl(CParticleSystemDefinition *pDef );

	void Operate_Impl( CParticleCollection *pParticles, float flStrength,  void *pContext ) const;

	int		m_nInControlPointNumber;
	int		m_nOutControlPointNumber;
	float	m_flInputMin;
	float	m_flInputMax;
	float	m_flOutputMin;
	float	m_flOutputMax;
};

class C_OP_RemapBoundingVolumetoCP : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_RemapBoundingVolumetoCP );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint32 GetFilter_Impl( void ) const;

	uint64 GetReadControlPointMask_Impl() const;

	bool ShouldRunBeforeEmitters_Impl( void ) const;

	void Operate_Impl( CParticleCollection *pParticles, float flStrength,  void *pContext ) const;

	int		m_nOutControlPointNumber;
	float	m_flInputMin;
	float	m_flInputMax;
	float	m_flOutputMin;
	float	m_flOutputMax;
};

class C_OP_RemapAverageScalarValuetoCP : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_RemapAverageScalarValuetoCP );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint32 GetFilter_Impl( void ) const;

	uint64 GetReadControlPointMask_Impl() const;

	bool ShouldRunBeforeEmitters_Impl( void ) const;

	void Operate_Impl( CParticleCollection *pParticles, float flStrength,  void *pContext ) const;

	int		m_nOutControlPointNumber;
	int		m_nField;
	float	m_flInputMin;
	float	m_flInputMax;
	float	m_flOutputMin;
	float	m_flOutputMax;
};

class C_OP_RampScalarLinear : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_RampScalarLinear );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint32 GetFilter_Impl( void ) const;

	void InitParams_Impl(CParticleSystemDefinition *pDef );


	void Operate_Impl( CParticleCollection *pParticles, float flStrength,  void *pContext ) const;

	float	m_RateMin;
	float	m_RateMax;
	float	m_flStartTime_min;
	float	m_flStartTime_max;
	float	m_flEndTime_min;
	float	m_flEndTime_max;
	fltx4	m_fl4MinCmp;
	fltx4	m_fl4MaxCmp;
	int		m_nField;
	bool    m_bProportionalOp;
	bool	m_bUsesStartEnd;
};

class C_OP_RampScalarSpline : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_RampScalarSpline );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint32 GetFilter_Impl( void ) const;

	void InitParams_Impl(CParticleSystemDefinition *pDef );

	void Operate_Impl( CParticleCollection *pParticles, float flStrength,  void *pContext ) const;

	float	m_RateMin;
	float	m_RateMax;
	float	m_flStartTime_min;
	float	m_flStartTime_max;
	float	m_flEndTime_min;
	float	m_flEndTime_max;
	float	m_flBias;
	fltx4	m_fl4MinCmp;
	fltx4	m_fl4MaxCmp;
	int		m_nField;
	bool    m_bProportionalOp;
	bool	m_bEaseOut;
};

class C_OP_RampScalarLinearSimple : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_RampScalarLinearSimple );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint32 GetFilter_Impl( void ) const;

	void InitParams_Impl(CParticleSystemDefinition *pDef );

	void Operate_Impl( CParticleCollection *pParticles, float flStrength,  void *pContext ) const;

	float	m_Rate;
	float	m_flStartTime;
	float	m_flEndTime;
	fltx4	m_fl4MinCmp;
	fltx4	m_fl4MaxCmp;
	int		m_nField;
};

class C_OP_RampScalarSplineSimple : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_RampScalarSplineSimple );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint32 GetFilter_Impl( void ) const;

	void InitParams_Impl(CParticleSystemDefinition *pDef );

	void Operate_Impl( CParticleCollection *pParticles, float flStrength,  void *pContext ) const;

	float	m_Rate;
	float	m_flStartTime;
	float	m_flEndTime;
	fltx4	m_fl4MinCmp;
	fltx4	m_fl4MaxCmp;
	int		m_nField;
	bool	m_bEaseOut;
};

class C_OP_Noise : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_Noise );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint32 GetFilter_Impl( void ) const;

	void Operate_Impl( CParticleCollection *pParticles, float flStrength,  void *pContext ) const;

	int m_nFieldOutput;
	float	m_flOutputMin;
	float	m_flOutputMax;
	fltx4 m_fl4NoiseScale;
	bool m_bAdditive;
};

class C_OP_VectorNoise : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_VectorNoise );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint32 GetFilter_Impl( void ) const;

	void Operate_Impl( CParticleCollection *pParticles, float flStrength,  void *pContext ) const;

	int m_nFieldOutput;
	Vector	m_vecOutputMin;
	Vector	m_vecOutputMax;
	fltx4 m_fl4NoiseScale;
	bool m_bAdditive;
};

class C_OP_Decay : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_Decay );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint32 GetFilter_Impl( void ) const;

	void Operate_Impl( CParticleCollection *pParticles, float flStrength,  void *pContext ) const;

};

class C_OP_VelocityDecay : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_VelocityDecay );
	
	float m_flMinVelocity;

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint32 GetFilter_Impl( void ) const;

	void InitParams_Impl(CParticleSystemDefinition *pDef );

	void Operate_Impl( CParticleCollection *pParticles, float flStrength,  void *pContext ) const;

};

class C_OP_AlphaDecay : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_AlphaDecay );

	float m_flMinAlpha;

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint32 GetFilter_Impl( void ) const;

	void InitParams_Impl(CParticleSystemDefinition *pDef );

	void Operate_Impl( CParticleCollection *pParticles, float flStrength,  void *pContext ) const;

};

class C_OP_RadiusDecay : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_RadiusDecay );

	float m_flMinRadius;

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint32 GetFilter_Impl( void ) const;

	void Operate_Impl( CParticleCollection *pParticles, float flStrength,  void *pContext ) const;

};

class C_OP_DecayMaintainCount : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_DecayMaintainCount );

	struct C_OP_MaintainCountContext_t
	{
		int m_nPendingDecay;
	};

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint32 GetFilter_Impl( void ) const;

	void InitParams_Impl(CParticleSystemDefinition *pDef );

	std::size_t GetRequiredContextBytes_Impl( void ) const;

	void InitializeContextData_Impl( CParticleCollection *pParticles, void *pContext ) const;

	void Operate_Impl( CParticleCollection *pParticles, float flStrength,  void *pContext ) const;
	
	int m_nParticlesToMaintain;
	int m_nScaleControlPoint;
	int m_nScaleControlPointField;
	float m_flDecayDelay;
};

class C_OP_Cull : public CParticleOperatorInstance
{
	float m_flCullPerc;
	float m_flCullStart;
	float m_flCullEnd;
	float m_flCullExp;

	DECLARE_PARTICLE_OPERATOR( C_OP_Cull );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetFilter_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	void Operate_Impl( CParticleCollection *pParticles, float flStrength,  void *pContext ) const;

};

template < int ATTRIBUTE_TO_SPIN >
class CGeneralSpin : public CParticleOperatorInstance
{
	template < std::meta::info, const auto & > friend struct ks::closed_set;
protected:

	uint32 GetWrittenAttributes_Impl( void ) const
	{
		if ( m_nSpinRateDegrees != 0.0 )
			return (1 << ATTRIBUTE_TO_SPIN );
		return 0;
	}

	uint32 GetReadAttributes_Impl( void ) const
	{
		return PARTICLE_ATTRIBUTE_CREATION_TIME_MASK | PARTICLE_ATTRIBUTE_LIFE_DURATION_MASK;
	}

	void InitParams_Impl( CParticleSystemDefinition *pDef )
	{
		m_fSpinRateRadians = (float) m_nSpinRateDegrees * ( std::numbers::pi / 180.0f );
		m_fSpinRateMinRadians = (float) m_nSpinRateMinDegrees * ( std::numbers::pi / 180.0f );
	}

	void Operate_Impl( CParticleCollection *pParticles, float flStrength,  void *pContext ) const;

	int	m_nSpinRateDegrees;
	int m_nSpinRateMinDegrees;
	float m_fSpinRateRadians;
	float m_fSpinRateStopTime;
	float m_fSpinRateMinRadians;
};

template < int ATTRIBUTE_TO_SPIN >
void CGeneralSpin< ATTRIBUTE_TO_SPIN >::Operate_Impl( CParticleCollection *pParticles, float flStrength,  void *pContext ) const
{
	float fCurSpinRate = m_fSpinRateRadians * flStrength;

	if ( fCurSpinRate == 0.0 )
		return;

	bool bIsInterpolating = pParticles->IsUsingInterpolatedRendering();
	float dt = pParticles->m_flDt;
	float drot = dt * fabs( fCurSpinRate * 2.0f * std::numbers::pi );
	if ( m_fSpinRateStopTime == 0.0f )
	{
		drot = std::fmod( drot, (float)(2.0f * std::numbers::pi) );
	}
	if ( fCurSpinRate < 0.0f )
	{
		drot = -drot;
	}
	fltx4 Rot_Add = ReplicateX4( drot );
	fltx4 Pi_2 = ReplicateX4( 2.0*std::numbers::pi );
	fltx4 nPi_2 = ReplicateX4( -2.0*std::numbers::pi );

	// FIXME: This is wrong
	fltx4 minSpeedRadians = ReplicateX4( dt * fabs( m_fSpinRateMinRadians * 2.0f * std::numbers::pi ) );

	fltx4 now = pParticles->m_fl4CurTime;
	fltx4 SpinRateStopTime = ReplicateX4( m_fSpinRateStopTime ); 

	CM128AttributeIterator pCreationTimeStamp( PARTICLE_ATTRIBUTE_CREATION_TIME, pParticles );
	
	CM128AttributeIterator pLifeDuration( PARTICLE_ATTRIBUTE_LIFE_DURATION, pParticles );

	CM128AttributeWriteIterator pRot( ATTRIBUTE_TO_SPIN, pParticles );
		
	int nActive = pParticles->m_nActiveParticles;
	for( int i=0; i < nActive; i+=4 )
	{
		// HACK: Rather than redo this, I'm simply remapping the stop time into the percentage of lifetime, rather than seconds
		fltx4 LifeSpan = *pLifeDuration;
		fltx4 SpinFadePerc = Four_Zeros;
		fltx4 OOSpinFadeRate = Four_Zeros;
		if ( m_fSpinRateStopTime )
		{
			SpinFadePerc = MulSIMD( LifeSpan, SpinRateStopTime );
			OOSpinFadeRate = DivSIMD( Four_Ones,  SpinFadePerc );
		}
		
		fltx4 Age = SubSIMD( now, *pCreationTimeStamp );
		fltx4 RScale = MaxSIMD( Four_Zeros, 
								  SubSIMD( Four_Ones, MulSIMD( Age, OOSpinFadeRate ) ) );

		// Cap the rotation at a minimum speed
		fltx4 deltaRot = MulSIMD( Rot_Add, RScale );
		bi32x4 Tooslow = CmpLeSIMD( deltaRot, minSpeedRadians );
		deltaRot = OrSIMD( AndSIMD( Tooslow, minSpeedRadians ), AndNotSIMD( Tooslow, deltaRot ) );
		fltx4 NewRot = AddSIMD( *pRot, deltaRot );

		if ( ! bIsInterpolating )
		{
			// if we are interpolating, wrapping the angle around will cause interpolation errors.
			// I don't think we actually need to wrap, but I'll only avoid it when interpolation
			// (not a default) is on for safety's sake.

			//now, cap at +/- 2*pi
			bi32x4 Toobig = CmpGeSIMD( NewRot, Pi_2 );
			bi32x4 Toosmall = CmpLeSIMD( NewRot, nPi_2 );
			
			NewRot = OrSIMD( AndSIMD( Toobig, SubSIMD( NewRot, Pi_2 ) ),
							 AndNotSIMD( Toobig, NewRot ) );
			
			NewRot = OrSIMD( AndSIMD( Toosmall, AddSIMD( NewRot, Pi_2 ) ),
							 AndNotSIMD( Toosmall, NewRot ) );
			
		}
		*( pRot )= NewRot;

		++pRot;
		++pCreationTimeStamp;
		++pLifeDuration;
	}
}

template < int ATTRIBUTE_TO_SPIN, int SPIN_SPEED_ATTRIBUTE >
class CSpinUpdateBase : public CParticleOperatorInstance
{
	template < std::meta::info, const auto & > friend struct ks::closed_set;
protected:

	uint32 GetWrittenAttributes_Impl( void ) const
	{
		return (1 << ATTRIBUTE_TO_SPIN );
	}

	uint32 GetReadAttributes_Impl( void ) const
	{
		return ( 1 << ATTRIBUTE_TO_SPIN ) | ( 1 << SPIN_SPEED_ATTRIBUTE ) |
			PARTICLE_ATTRIBUTE_CREATION_TIME_MASK;
	}

	uint32 GetFilter_Impl( void ) const
	{
		return FILTER_ROTATION_MASK;
	}

	void Operate_Impl( CParticleCollection *pParticles, float flStrength, void *pContext ) const;
};

template < int ATTRIBUTE_TO_SPIN, int SPIN_SPEED_ATTRIBUTE >
void CSpinUpdateBase< ATTRIBUTE_TO_SPIN, SPIN_SPEED_ATTRIBUTE >::Operate_Impl( CParticleCollection *pParticles, float flStrength, void *pContext ) const
{
	CM128AttributeIterator pCreationTimeStamp( PARTICLE_ATTRIBUTE_CREATION_TIME, pParticles );
	CM128AttributeIterator pRotationSpeed( SPIN_SPEED_ATTRIBUTE, pParticles );
	CM128AttributeWriteIterator pRot( ATTRIBUTE_TO_SPIN, pParticles );

	fltx4 fl4CurTime = pParticles->m_fl4CurTime;
	fltx4 fl4Dt = ReplicateX4( pParticles->m_flDt );
	fltx4 fl4ScaleFactor = ReplicateX4( flStrength );

	int nActive = pParticles->m_nActiveParticles;
	for( int i=0; i < nActive; i += 4 )
	{
		fltx4 fl4SimTime = MinSIMD( fl4Dt, SubSIMD( fl4CurTime, *pCreationTimeStamp ) );
		fl4SimTime = MulSIMD( fl4SimTime, fl4ScaleFactor );
		*pRot = MaddSIMD( fl4SimTime, *pRotationSpeed, *pRot );

		++pRot;
		++pRotationSpeed;
		++pCreationTimeStamp;
	}
}

class C_OP_Spin : public CGeneralSpin< PARTICLE_ATTRIBUTE_ROTATION >
{
	DECLARE_PARTICLE_OPERATOR( C_OP_Spin );
};

class C_OP_SpinUpdate : public CSpinUpdateBase< PARTICLE_ATTRIBUTE_ROTATION, PARTICLE_ATTRIBUTE_ROTATION_SPEED >
{
	DECLARE_PARTICLE_OPERATOR( C_OP_SpinUpdate );
};

class C_OP_SpinYaw : public CGeneralSpin< PARTICLE_ATTRIBUTE_YAW >
{
	DECLARE_PARTICLE_OPERATOR( C_OP_SpinYaw );
};

class C_OP_InterpolateRadius : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_InterpolateRadius );

	uint32 GetReadInitialAttributes_Impl( void ) const;

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	void Operate_Impl( CParticleCollection *pParticles, float flStrength,  void *pContext ) const;

	void InitParams_Impl( CParticleSystemDefinition *pDef );

	float m_flStartTime;
	float m_flEndTime;
	float m_flStartScale;
	float m_flEndScale;
	bool m_bEaseInAndOut;
	float m_flBias;
	fltx4 m_fl4BiasParam;
};

class C_OP_ColorInterpolate : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_ColorInterpolate );

	uint32 GetReadInitialAttributes_Impl( void ) const;

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	void InitParams_Impl( CParticleSystemDefinition *pDef );

	void Operate_Impl( CParticleCollection *pParticles, float flStrength,  void *pContext ) const;

	Color	m_ColorFade;
	float	m_flColorFade[3];
	float	m_flFadeStartTime;
	float	m_flFadeEndTime;
	int m_nFieldOutput;
	bool	m_bEaseInOut;
};

class C_OP_PositionLock : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_PositionLock );

	struct C_OP_PositionLockContext_t
	{
		Vector m_vPrevPosition;
		matrix3x4_t m_matPrevTransform;
	};
	
	int m_nControlPointNumber;
	Vector m_vPrevPosition;
	float m_flStartTime_min;
	float m_flStartTime_max;
	float m_flStartTime_exp;
	float m_flEndTime_min;
	float m_flEndTime_max;
	float m_flEndTime_exp;
	float m_flRange;
	bool  m_bLockRot;

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint64 GetReadControlPointMask_Impl() const;

	void InitParams_Impl( CParticleSystemDefinition *pDef );

	std::size_t GetRequiredContextBytes_Impl( void ) const;

	void InitializeContextData_Impl( CParticleCollection *pParticles, void *pContext ) const;

	void Operate_Impl( CParticleCollection *pParticles, float flStrength, void *pContext ) const;

};

class C_OP_ControlpointLight : public CParticleOperatorInstance
{
	float			m_flScale;
	LightDesc_t		m_LightNode1, m_LightNode2, m_LightNode3, m_LightNode4;
	int				m_nControlPoint1, m_nControlPoint2, m_nControlPoint3, m_nControlPoint4;
	Vector			m_vecCPOffset1, m_vecCPOffset2, m_vecCPOffset3, m_vecCPOffset4;
	float			m_LightFiftyDist1, m_LightZeroDist1, m_LightFiftyDist2, m_LightZeroDist2, 
					m_LightFiftyDist3, m_LightZeroDist3, m_LightFiftyDist4, m_LightZeroDist4;
	Color			m_LightColor1, m_LightColor2, m_LightColor3, m_LightColor4;
	bool			m_bLightType1, m_bLightType2, m_bLightType3, m_bLightType4, m_bLightDynamic1, 
					m_bLightDynamic2, m_bLightDynamic3, m_bLightDynamic4, m_bUseNormal, m_bUseHLambert, 
					m_bLightActive1, m_bLightActive2, m_bLightActive3, m_bLightActive4, 
					m_bClampLowerRange, m_bClampUpperRange;

	DECLARE_PARTICLE_OPERATOR( C_OP_ControlpointLight );

	uint32 GetReadInitialAttributes_Impl( void ) const;

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;
	
	uint64 GetReadControlPointMask_Impl() const;

	void InitParams_Impl( CParticleSystemDefinition *pDef );

	void RenderDebug_Impl( CParticleCollection *pParticles ) const;

	void Operate_Impl( CParticleCollection *pParticles, float flStrength,  void *pContext ) const;

};

class C_OP_SetChildControlPoints : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_SetChildControlPoints );

	int m_nChildGroupID;
	int m_nFirstControlPoint;
	int m_nNumControlPoints;
	int m_nFirstSourcePoint;
	bool m_bSetOrientation;

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint32 GetFilter_Impl( void ) const;

	void Operate_Impl( CParticleCollection *pParticles, float flStrength,  void *pContext ) const;

};

class C_OP_SetControlPointsToParticle : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_SetControlPointsToParticle );

	int m_nChildGroupID;
	int m_nFirstControlPoint;
	int m_nNumControlPoints;
	int m_nFirstSourcePoint;
	bool m_bSetOrientation;

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint32 GetFilter_Impl( void ) const;

	void Operate_Impl( CParticleCollection *pParticles, float flStrength,  void *pContext ) const;

};

class C_OP_SetPerChildControlPoint : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_SetPerChildControlPoint );

	int m_nChildGroupID;
	int m_nFirstControlPoint;
	int m_nNumControlPoints;
	int m_nFirstSourcePoint;
	int m_nSkip;
	bool m_bSetOrientation;


	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint32 GetFilter_Impl( void ) const;

	void Operate_Impl( CParticleCollection *pParticles, float flStrength,  void *pContext ) const;

};

class C_OP_SetControlPointPositions : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_SetControlPointPositions );

	bool m_bUseWorldLocation;
	int m_nCP1, m_nCP1Parent;
	int m_nCP2, m_nCP2Parent;
	int m_nCP3, m_nCP3Parent;
	int m_nCP4, m_nCP4Parent;
	Vector m_vecCP1Pos, m_vecCP2Pos, m_vecCP3Pos, m_vecCP4Pos;
	int m_nHeadLocation;

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint32 GetFilter_Impl( void ) const;

	bool ShouldRunBeforeEmitters_Impl( void ) const;

	void Operate_Impl( CParticleCollection *pParticles, float flStrength,  void *pContext ) const;

	uint64 GetReadControlPointMask_Impl() const;


};

class C_OP_DampenToCP : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_DampenToCP );

	int m_nControlPointNumber;
	float m_flRange, m_flScale;

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint64 GetReadControlPointMask_Impl() const;

	void InitParams_Impl( CParticleSystemDefinition *pDef );

	void Operate_Impl( CParticleCollection *pParticles, float flStrength, void *pContext ) const;

};

class C_OP_DistanceBetweenCPs : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_DistanceBetweenCPs );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;
	uint32 GetReadInitialAttributes_Impl( void ) const;

	uint32 GetFilter_Impl( void ) const;

	uint64 GetReadControlPointMask_Impl() const;

	void InitParams_Impl( CParticleSystemDefinition *pDef );

	void Operate_Impl( CParticleCollection *pParticles, float flStrength,  void *pContext ) const;

	int		m_nFieldOutput;
	int		m_nStartCP;
	int		m_nEndCP;
	int		m_nCollisionGroupNumber;
	float	m_flInputMin;
	float	m_flInputMax;
	float	m_flOutputMin;
	float	m_flOutputMax;
	float	m_flMaxTraceLength;
	float	m_flLOSScale;
	char	m_CollisionGroupName[128];
	bool	m_bLOS;
	bool	m_bScaleInitialRange;
	bool	m_bScaleCurrent;
};

class C_OP_DistanceBetweenCPsToCP : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_DistanceBetweenCPsToCP );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint32 GetFilter_Impl( void ) const;

	uint64 GetReadControlPointMask_Impl() const;

	void InitParams_Impl( CParticleSystemDefinition *pDef );

	bool ShouldRunBeforeEmitters_Impl( void ) const;

	void Operate_Impl( CParticleCollection *pParticles, float flStrength,  void *pContext ) const;

	int		m_nStartCP;
	int		m_nEndCP;
	int		m_nOutputCP;
	int		m_nOutputCPField;
	int		m_nCollisionGroupNumber;
	float	m_flInputMin;
	float	m_flInputMax;
	float	m_flOutputMin;
	float	m_flOutputMax;
	float	m_flMaxTraceLength;
	float	m_flLOSScale;
	bool	m_bLOS;
	char	m_CollisionGroupName[128];
};

class C_OP_PercentageBetweenCPs : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_PercentageBetweenCPs );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;
	uint32 GetReadInitialAttributes_Impl( void ) const;

	uint32 GetFilter_Impl( void ) const;

	uint64 GetReadControlPointMask_Impl() const;

	void InitParams_Impl( CParticleSystemDefinition *pDef );

	void Operate_Impl( CParticleCollection *pParticles, float flStrength,  void *pContext ) const;

	int		m_nFieldOutput;
	float	m_flInputMin;
	float	m_flInputMax;
	float	m_flOutputMin;
	float	m_flOutputMax;
	int		m_nStartCP;
	int		m_nEndCP;
	bool	m_bScaleInitialRange;
	bool	m_bScaleCurrent;
	bool	m_bActiveRange;
	bool	m_bRadialCheck;
};

class C_OP_PercentageBetweenCPsVector : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_PercentageBetweenCPsVector );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;
	uint32 GetReadInitialAttributes_Impl( void ) const;

	uint32 GetFilter_Impl( void ) const;

	uint64 GetReadControlPointMask_Impl() const;

	void InitParams_Impl( CParticleSystemDefinition *pDef );

	void Operate_Impl( CParticleCollection *pParticles, float flStrength,  void *pContext ) const;

	int		m_nFieldOutput;
	float	m_flInputMin;
	float	m_flInputMax;
	Vector	m_vecOutputMin;
	Vector	m_vecOutputMax;
	int		m_nStartCP;
	int		m_nEndCP;
	bool	m_bScaleInitialRange;
	bool	m_bScaleCurrent;
	bool	m_bActiveRange;
	bool	m_bRadialCheck;
};

class C_OP_DistanceToCP : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_DistanceToCP );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint32 GetReadInitialAttributes_Impl( void ) const;
	
	uint32 GetFilter_Impl( void ) const;

	uint64 GetReadControlPointMask_Impl() const;

	void InitParams_Impl( CParticleSystemDefinition *pDef );

	void Operate_Impl( CParticleCollection *pParticles, float flStrength,  void *pContext ) const;

	int		m_nFieldOutput;
	float	m_flInputMin;
	float	m_flInputMax;
	float	m_flOutputMin;
	float	m_flOutputMax;
	int		m_nStartCP;
	bool	m_bLOS;
	char	m_CollisionGroupName[128];
	int		m_nCollisionGroupNumber;
	float	m_flMaxTraceLength;
	float	m_flLOSScale;
	bool	m_bScaleInitialRange;
	bool	m_bScaleCurrent;
	bool	m_bActiveRange;
};

class C_OP_SetControlPointToPlayer : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_SetControlPointToPlayer );

	int m_nCP1;
	Vector m_vecCP1Pos;
	bool m_bOrientToEyes;

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint32 GetFilter_Impl( void ) const;

	void InitParams_Impl( CParticleSystemDefinition *pDef );

	bool ShouldRunBeforeEmitters_Impl( void ) const;

	void Operate_Impl( CParticleCollection *pParticles, float flStrength,  void *pContext ) const;


};

class C_OP_MoveToHitbox : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_MoveToHitbox );

	int m_nControlPointNumber;
	int m_nControlPointNumberOverride;
	float m_flLifeTimeLerpStart;
	float m_flLifeTimeLerpEnd;
	char m_HitboxSetName[128];

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint64 GetReadControlPointMask_Impl() const;

	void InitParams_Impl( CParticleSystemDefinition *pDef );

	void Operate_Impl( CParticleCollection *pParticles, float flStrength, void *pContext ) const;

};

class C_OP_LockToBone : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_LockToBone );

	int m_nControlPointNumber;
	float m_flLifeTimeFadeStart;
	float m_flLifeTimeFadeEnd;
	char m_HitboxSetName[128];

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint64 GetReadControlPointMask_Impl() const;

	void InitParams_Impl( CParticleSystemDefinition *pDef );

	void Operate_Impl( CParticleCollection *pParticles, float flStrength, void *pContext ) const;

};

class C_OP_CPOffsetToPercentageBetweenCPs : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_CPOffsetToPercentageBetweenCPs );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;
	uint32 GetReadInitialAttributes_Impl( void ) const;

	uint32 GetFilter_Impl( void ) const;

	uint64 GetReadControlPointMask_Impl() const;

	void InitParams_Impl( CParticleSystemDefinition *pDef );

	void Operate_Impl( CParticleCollection *pParticles, float flStrength,  void *pContext ) const;

	float	m_flInputMin;
	float	m_flInputMax;
	float	m_flInputBias;
	int		m_nStartCP;
	int		m_nEndCP;
	int		m_nOffsetCP;
	int		m_nOuputCP;
	int		m_nInputCP;
	bool	m_bRadialCheck;
	bool	m_bScaleOffset;
	Vector	m_vecOffset;
};

class C_OP_PlaneCull : public CParticleOperatorInstance
{
	int m_nPlaneControlPoint;
	Vector m_vecPlaneDirection;
	float m_flPlaneOffset;

	DECLARE_PARTICLE_OPERATOR( C_OP_PlaneCull );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint32 GetFilter_Impl( void ) const;


	uint64 GetReadControlPointMask_Impl() const;

	void Operate_Impl( CParticleCollection *pParticles, float flStrength,  void *pContext ) const;

};

class C_OP_DistanceCull : public CParticleOperatorInstance
{
	int m_nControlPoint;
	Vector m_vecPointOffset;
	float m_flDistance;
	bool m_bCullInside;

	DECLARE_PARTICLE_OPERATOR( C_OP_DistanceCull );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint32 GetFilter_Impl( void ) const;


	uint64 GetReadControlPointMask_Impl() const;

	void RenderDebug_Impl( CParticleCollection *pParticles ) const;

	void Operate_Impl( CParticleCollection *pParticles, float flStrength,  void *pContext ) const;

};

class C_OP_ModelCull : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_ModelCull );

	int m_nControlPointNumber;
	bool m_bBoundBox;
	bool m_bCullOutside;
	char m_HitboxSetName[128];

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint32 GetFilter_Impl( void ) const;

	void InitParams_Impl( CParticleSystemDefinition *pDef );

	void Operate_Impl( CParticleCollection *pParticles, float flStrength, void *pContext ) const;

};

class C_OP_SetControlPointToCenter : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_SetControlPointToCenter );

	int m_nCP1;

	Vector m_vecCP1Pos;

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint32 GetFilter_Impl( void ) const;


	void InitParams_Impl( CParticleSystemDefinition *pDef );

	bool ShouldRunBeforeEmitters_Impl( void ) const;

	void Operate_Impl( CParticleCollection *pParticles, float flStrength,  void *pContext ) const;


};

class C_OP_VelocityMatchingForce : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_VelocityMatchingForce );

	float m_flDirScale;
	float m_flSpdScale;
	int	m_nCPBroadcast;

	struct VelocityMatchingForceContext_t
	{
		Vector	m_vecAvgVelocity;
		float	m_flAvgSpeed;
	};

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	void InitializeContextData_Impl( CParticleCollection *pParticles, void *pContext ) const;

	std::size_t GetRequiredContextBytes_Impl( void ) const;

	void Operate_Impl( CParticleCollection *pParticles, float flStrength, void *pContext ) const;

};

class C_OP_MovementMaintainOffset : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_MovementMaintainOffset );

	Vector m_vecOffset;
	int	m_nCP;
	bool m_bRadiusScale;

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	void Operate_Impl( CParticleCollection *pParticles, float flStrength, void *pContext ) const;

};

class C_OP_MovementPlaceOnGround : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_MovementPlaceOnGround );

	struct PlaceOnGroundContext_t
	{
		Vector	m_vecPrevPos1;
		Vector	m_vecPrevPos2;
		Vector	m_vecPrevPosLerp;
		float	m_flLerpTime;
	};

	float m_flOffset;
	float m_flMaxTraceLength;
	float m_flTolerance;
	float m_flTraceOffset;
	float m_flLerpRate;
	char m_CollisionGroupName[128];
	int m_nCollisionGroupNumber;
	int m_nRefCP1;
	int m_nRefCP2;
	int m_nLerpCP;
	unsigned int m_CollisionMask;
	bool m_bKill;
	bool m_bIncludeWater;
	bool m_bUsesCPs;
	bool m_bUsesLerp;
	//bool m_bSetNormal;

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint64 GetReadControlPointMask_Impl() const;

	void InitParams_Impl( CParticleSystemDefinition *pDef );

	void InitializeContextData_Impl( CParticleCollection *pParticles, void *pContext ) const;

	std::size_t GetRequiredContextBytes_Impl( void ) const;

	void Operate_Impl( CParticleCollection *pParticles, float flStrength, void *pContext ) const;

};

class C_OP_InheritFromParentParticles : public CParticleInitializerOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_InheritFromParentParticles );

	struct ParentParticlesContext_t
	{
		int		m_nCurrentParentParticle;
	};

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint32 GetFilter_Impl( void ) const;

	void InitializeContextData_Impl( CParticleCollection *pParticles, void *pContext ) const;

	std::size_t GetRequiredContextBytes_Impl( void ) const;

	void Operate_Impl( CParticleCollection *pParticles, float flStrength, void *pContext ) const;

	float m_flScale;
	int m_nFieldOutput;
	int m_nIncrement;
	bool  m_bRandomDistribution;
};

class C_OP_OrientTo2dDirection : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_OrientTo2dDirection );

	float m_flRotOffset;
	float m_flSpinStrength;
	int m_nFieldOutput;

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	void Operate_Impl( CParticleCollection *pParticles, float flStrength, void *pContext ) const;

};

class C_OP_RestartAfterDuration : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_RestartAfterDuration );

	float m_flDurationMin;
	float m_flDurationMax;
	int m_nCP;
	int m_nCPField;
	int m_nChildGroupID;
	bool m_bOnlyChildren;

	struct RestartAfterDurationContext_t
	{
		float m_flLastRestart;
		float m_flRestartDuration;
	};

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint64 GetReadControlPointMask_Impl() const;

	void InitParams_Impl(CParticleSystemDefinition *pDef );

	void InitializeContextData_Impl( CParticleCollection *pParticles, void *pContext ) const;

	std::size_t GetRequiredContextBytes_Impl( void ) const;

	void Operate_Impl( CParticleCollection *pParticles, float flStrength, void *pContext ) const;
};

class C_OP_StopAfterCPDuration : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_StopAfterCPDuration );

	float m_flDuration;
	int m_nCP;
	int m_nCPField;
	bool m_bDestroyImmediately;
	bool m_bPlayEndCap;

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint64 GetReadControlPointMask_Impl() const;

	void InitParams_Impl(CParticleSystemDefinition *pDef );

	void Operate_Impl( CParticleCollection *pParticles, float flStrength, void *pContext ) const;
};

class C_OP_Orient2DRelToCP : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_Orient2DRelToCP );

	float m_flRotOffset;
	float m_flSpinStrength;
	int m_nCP;
	int m_nFieldOutput;

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint64 GetReadControlPointMask_Impl() const;

	void Operate_Impl( CParticleCollection *pParticles, float flStrength, void *pContext ) const;

};

class C_OP_SetControlPointRotation : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_SetControlPointRotation );

	Vector m_vecRotAxis;
	float m_flRotRate;
	int m_nCP;
	int m_nLocalCP;

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint64 GetReadControlPointMask_Impl() const;

	bool ShouldRunBeforeEmitters_Impl( void ) const;

	void InitParams_Impl( CParticleSystemDefinition *pDef );

	void Operate_Impl( CParticleCollection *pParticles, float flStrength, void *pContext ) const;

};

class C_OP_MovementRotateParticleAroundAxis : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_MovementRotateParticleAroundAxis );

	Vector m_vecRotAxis;
	float m_flRotRate;
	int m_nCP;
	bool m_bLocalSpace;

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint64 GetReadControlPointMask_Impl() const;

	void InitParams_Impl( CParticleSystemDefinition *pDef );

	void Operate_Impl( CParticleCollection *pParticles, float flStrength, void *pContext ) const;

};

class C_OP_RotateVector : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_RotateVector );

	int	m_nFieldOutput;
	Vector m_vecRotAxisMin;
	Vector m_vecRotAxisMax;
	float m_flRotRateMin;
	float m_flRotRateMax;
	bool m_bNormalize;

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint64 GetReadControlPointMask_Impl() const;

	void InitParams_Impl( CParticleSystemDefinition *pDef );

	void Operate_Impl( CParticleCollection *pParticles, float flStrength, void *pContext ) const;

};

class C_OP_MaxVelocity : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_MaxVelocity );

	float m_flMaxVelocity;
	int m_nOverrideCP;
	int m_nOverrideCPField;

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint64 GetReadControlPointMask_Impl() const;

	void InitParams_Impl( CParticleSystemDefinition *pDef );

	void Operate_Impl( CParticleCollection *pParticles, float flStrength, void *pContext ) const;

};

class C_OP_LagCompensation : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_LagCompensation );

	int m_nDesiredVelocityCP;
	int m_nLatencyCP;
	int m_nLatencyCPField;
	int m_nDesiredVelocityCPField;

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint64 GetReadControlPointMask_Impl() const;

	void InitParams_Impl( CParticleSystemDefinition *pDef );

	void Operate_Impl( CParticleCollection *pParticles, float flStrength, void *pContext ) const;

};

class C_OP_MaintainSequentialPath : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_MaintainSequentialPath );

	float m_fMaxDistance;
	float m_flNumToAssign;
	float m_flCohesionStrength;
	float m_flTolerance;
	bool m_bLoop;
	bool m_bUseParticleCount;
	struct CPathParameters m_PathParams;

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint64 GetReadControlPointMask_Impl() const;

	void InitializeContextData_Impl( CParticleCollection *pParticles, void *pContext ) const;

	void InitParams_Impl( CParticleSystemDefinition *pDef );

	std::size_t GetRequiredContextBytes_Impl( void ) const;

	void Operate_Impl( CParticleCollection *pParticles, float flStrength, void *pContext ) const;

};

class C_OP_LockToSavedSequentialPath : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_LockToSavedSequentialPath );

	int m_nPathCount;
	float m_flFadeStart;
	float m_flFadeEnd;
	float m_flTolerance;
	bool m_bCPPairs;
	struct CPathParameters m_PathParams;

	struct LockPathPositionContext_t
	{
		Vector m_vecPrevStartPnt[MAX_PARTICLE_CONTROL_POINTS];
		Vector m_vecPrevMidP[MAX_PARTICLE_CONTROL_POINTS];
		Vector m_vecPrevEndPnt[MAX_PARTICLE_CONTROL_POINTS];
	};

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint64 GetReadControlPointMask_Impl() const;

	void InitParams_Impl( CParticleSystemDefinition *pDef );

	std::size_t GetRequiredContextBytes_Impl( void ) const;

	void InitializeContextData_Impl( CParticleCollection *pParticles, void *pContext ) const;

	void Operate_Impl( CParticleCollection *pParticles, float flStrength, void *pContext ) const;

};

class C_OP_RemapDotProductToScalar : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_RemapDotProductToScalar );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint32 GetReadInitialAttributes_Impl( void ) const;

	uint32 GetFilter_Impl( void ) const;

	uint64 GetReadControlPointMask_Impl() const;

	void Operate_Impl( CParticleCollection *pParticles, float flStrength,  void *pContext ) const;

	int		m_nInputCP1;
	int		m_nInputCP2;
	int		m_nFieldOutput;
	float	m_flInputMin;
	float	m_flInputMax;
	float	m_flOutputMin;
	float	m_flOutputMax;
	bool	m_bUseParticleVelocity;
	bool	m_bScaleInitialRange;
	bool	m_bScaleCurrent;
	bool	m_bActiveRange;
};

class C_OP_RemapCPtoScalar : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_RemapCPtoScalar );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint32 GetReadInitialAttributes_Impl( void ) const;

	uint32 GetFilter_Impl( void ) const;

	uint64 GetReadControlPointMask_Impl() const;

	void InitParams_Impl( CParticleSystemDefinition *pDef );

	void Operate_Impl( CParticleCollection *pParticles, float flStrength,  void *pContext ) const;

	int		m_nCPInput;                                                             
	int		m_nFieldOutput;
	int		m_nField;
	float	m_flInputMin;
	float	m_flInputMax;
	float	m_flOutputMin;
	float	m_flOutputMax;
	float	m_flStartTime;
	float	m_flEndTime;
	bool	m_bScaleInitialRange;
	bool	m_bScaleCurrent;
};

class C_OP_NormalLock : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_NormalLock );

	struct C_OP_NormalLockContext_t
	{
		matrix3x4_t m_matPrevTransform;
	};

	int m_nControlPointNumber;

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint64 GetReadControlPointMask_Impl() const;

	void InitParams_Impl( CParticleSystemDefinition *pDef );

	std::size_t GetRequiredContextBytes_Impl( void ) const;

	void InitializeContextData_Impl( CParticleCollection *pParticles, void *pContext ) const;

	void Operate_Impl( CParticleCollection *pParticles, float flStrength, void *pContext ) const;

};

class C_OP_SetControlPointToImpactPoint : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_SetControlPointToImpactPoint );

	int m_nCPOut;
	int m_nCPIn;
	int m_nCollisionGroupNumber;
	float m_flUpdateRate;
	float m_flTraceLength;
	float m_flOffset;
	Vector m_vecTraceDir;
	char	m_CollisionGroupName[128];

	struct C_OP_SetCPToImpactPointContext_t
	{
		float m_flNextUpdateTime;
	};

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	bool ShouldRunBeforeEmitters_Impl( void ) const;

	void InitParams_Impl( CParticleSystemDefinition *pDef );

	std::size_t GetRequiredContextBytes_Impl( void ) const;

	void InitializeContextData_Impl( CParticleCollection *pParticles, void *pContext ) const;

	void Operate_Impl( CParticleCollection *pParticles, float flStrength,  void *pContext ) const;


};

class C_OP_RemapCPtoVector : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_RemapCPtoVector );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint32 GetReadInitialAttributes_Impl( void ) const;

	uint64 GetReadControlPointMask_Impl() const;

	void Operate_Impl( CParticleCollection *pParticles, float flStrength,  void *pContext ) const;

	int		m_nCPInput;                                                             
	int		m_nFieldOutput;
	int		m_nField;
	int		m_nLocalSpaceCP;
	Vector	m_vInputMin;
	Vector	m_vInputMax;
	Vector	m_vOutputMin;
	Vector	m_vOutputMax;
	float	m_flStartTime;
	float	m_flEndTime;
	bool	m_bScaleInitialRange;
	bool	m_bScaleCurrent;
	bool	m_bOffset;
	bool	m_bAccelerate;
};

class C_OP_RemapVelocityToVector : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_RemapVelocityToVector );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	void Operate_Impl( CParticleCollection *pParticles, float flStrength,  void *pContext ) const;

	int		m_nFieldOutput;
	float m_flScale;
	bool m_bNormalize;
};

class C_OP_RemapCPVelocityToVector : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_RemapCPVelocityToVector );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint64 GetReadControlPointMask_Impl() const;


	void Operate_Impl( CParticleCollection *pParticles, float flStrength,  void *pContext ) const;

	int		m_nControlPoint;
	int		m_nFieldOutput;
	float m_flScale;
	bool m_bNormalize;
};

class C_OP_SetCPOrientationToDirection : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_SetCPOrientationToDirection );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint64 GetReadControlPointMask_Impl() const;

	void Operate_Impl( CParticleCollection *pParticles, float flStrength,  void *pContext ) const;

	int		m_nInputControlPoint;
	int		m_nOutputControlPoint;
};

class C_OP_RemapDirectionToCPToVector : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_RemapDirectionToCPToVector );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint64 GetReadControlPointMask_Impl() const;

	void Operate_Impl( CParticleCollection *pParticles, float flStrength,  void *pContext ) const;

	int		m_nCP;
	int		m_nFieldOutput;
	float m_flScale;
	float m_flOffsetRot;
	Vector m_vecOffsetAxis;
	bool m_bNormalize;
};

class C_OP_NormalizeVector : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_NormalizeVector );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	void Operate_Impl( CParticleCollection *pParticles, float flStrength,  void *pContext ) const;

	int	m_nFieldOutput;
	float m_flScale;
};

class C_OP_RemapControlPointDirectionToVector : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_RemapControlPointDirectionToVector );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint64 GetReadControlPointMask_Impl() const;

	void Operate_Impl( CParticleCollection *pParticles, float flStrength,  void *pContext ) const;

	int		m_nFieldOutput;
	float m_flScale;
	int m_nControlPointNumber;
};
