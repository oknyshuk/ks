// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2006 Valve Corporation

#pragma once

// The particle operator classes of builtin_initializers.cpp (their members are defined there). They are a part of
// the closed set ParticleOperatorKinds (particle_operator_kinds.h).

import std.compat;
import ks.core.basetypes;
import ks.core.color;
import ks.core.dbg;
import ks.core.numeric;
import ks.core.platform;
import ks.core.types;
import ks.core.vprof;
import ks.math.compressed_vector;
import ks.math.fltx4;
import ks.math.mathlib;
import ks.math.ssemath;
import ks.math.ssequaternion;
import ks.math.transform;
import ks.math.vector;
import ks.math.vector2d;
import ks.math.vmatrix;
import ks.platform;
import ks.simd;
import ks.tier1.convar;
import ks.tier1.utlsoacontainer;
import ks.tier1.vector_ops;
#include "particles/particles.h"
#include "tier2/renderutils.h"
#include "dmxloader/dmxelement.h"
#include "bitmap/psheet.h"
#include "bspflags.h"
#include "particles_internal.h"



class C_INIT_RingWave : public CParticleInitializerOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_INIT_RingWave );

	int m_nControlPointNumber;
	int m_nOverrideCP;
	int m_nOverrideCP2;
	float m_flParticlesPerOrbit;
	float m_flInitialRadius;
	float m_flThickness;
	float m_flInitialSpeedMin;
	float m_flInitialSpeedMax;
	float m_flRoll;
	float m_flPitch;
	float m_flYaw;
	bool  m_bEvenDistribution;
	bool  m_bXYVelocityOnly;

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint64 GetReadControlPointMask_Impl() const;

	struct RingWaveContext_t
	{
		unsigned int m_nCurrentCount;
	};

	std::size_t GetRequiredContextBytes_Impl( void ) const;

	void InitializeContextData_Impl( CParticleCollection *pParticles, void *pContext ) const;


	void InitParams_Impl( CParticleSystemDefinition *pDef );

	void InitNewParticlesScalar_Impl( CParticleCollection *pParticles, int start_p,
		int nParticleCount, int nAttributeWriteMask,
		void *pContext) const;
};

class C_INIT_CreateInEpitrochoid : public CParticleInitializerOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_INIT_CreateInEpitrochoid );

	int m_nComponent1;
	int m_nComponent2;
	int m_nControlPointNumber;
	int m_nScaleCP;
	float m_flParticleDensity;
	float m_flOffset;
	float m_flRadius1;
	float m_flRadius2;
	bool m_bUseCount;
	bool m_bUseLocalCoords;
	bool m_bOffsetExistingPos;

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint64 GetReadControlPointMask_Impl() const;

	uint64 GetNonPositionalControlPointMask_Impl() const;

	struct CreateInEpitrochoidContext_t
	{
		unsigned int m_nCurrentCount;
	};

	std::size_t GetRequiredContextBytes_Impl( void ) const;

	void InitializeContextData_Impl( CParticleCollection *pParticles, void *pContext ) const;

	bool InitMultipleOverride_Impl( void );

	void InitParams_Impl( CParticleSystemDefinition *pDef );

	void InitNewParticlesScalar_Impl( CParticleCollection *pParticles, int start_p,
		int nParticleCount, int nAttributeWriteMask,
		void *pContext) const;
};

class C_INIT_CreateOnModel : public CParticleInitializerOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_INIT_CreateOnModel );

	int m_nControlPointNumber;
	int m_nForceInModel;
	int m_nDesiredHitbox;
	float m_flHitBoxScale;
	Vector m_vecDirectionBias;
	char m_HitboxSetName[128];

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint64 GetReadControlPointMask_Impl() const;

	void InitNewParticlesScalar_Impl( CParticleCollection *pParticles, int start_p,
								 int nParticleCount, int nAttributeWriteMask,
								 void *pContext) const;
};

class C_INIT_SetHitboxToClosest : public CParticleInitializerOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_INIT_SetHitboxToClosest );

	int m_nControlPointNumber;
	int m_nForceInModel;
	int m_nDesiredHitbox;
	float m_flHitBoxScale;
	char m_HitboxSetName[128];

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;


	uint64 GetReadControlPointMask_Impl() const;

	void InitNewParticlesScalar_Impl( CParticleCollection *pParticles, int start_p,
		int nParticleCount, int nAttributeWriteMask,
		void *pContext) const;
};

class C_INIT_SetHitboxToModel : public CParticleInitializerOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_INIT_SetHitboxToModel );

	int m_nControlPointNumber;
	int m_nForceInModel;
	int m_nDesiredHitbox;
	float m_flHitBoxScale;
	Vector m_vecDirectionBias;
	bool m_bMaintainHitbox;
	char m_HitboxSetName[128];


	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint64 GetReadControlPointMask_Impl() const;

	void InitNewParticlesScalar_Impl( CParticleCollection *pParticles, int start_p,
		int nParticleCount, int nAttributeWriteMask,
		void *pContext) const;
};

class C_INIT_CreateWithinSphere : public CParticleInitializerOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_INIT_CreateWithinSphere );

	float m_fRadiusMin;
	float m_fRadiusMax;
	Vector m_vecDistanceBias, m_vecDistanceBiasAbs;
	int m_nControlPointNumber;
	int m_nScaleCP;
	float m_fSpeedMin;
	float m_fSpeedMax;
	float m_fSpeedRandExp;
	bool m_bLocalCoords;
	bool m_bDistanceBiasAbs;
	bool m_bUseHighestEndCP;
	bool m_bDistanceBias;
	float m_flEndCPGrowthTime;
	
	Vector m_LocalCoordinateSystemSpeedMin;
	Vector m_LocalCoordinateSystemSpeedMax;

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint64 GetReadControlPointMask_Impl() const;

	void InitNewParticlesScalar_Impl( CParticleCollection *pParticles, int start_p,
								 int nParticleCount, int nAttributeWriteMask,
								 void *pContext) const;

	void InitNewParticlesBlock_Impl( CParticleCollection *pParticles, 
										int start_block, int n_blocks, int nAttributeWriteMask,
										void *pContext ) const;

	void InitParams_Impl( CParticleSystemDefinition *pDef );

	void RenderDebug_Impl( CParticleCollection *pParticles ) const;
};

class C_INIT_CreateWithinBox : public CParticleInitializerOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_INIT_CreateWithinBox );

	Vector m_vecMin;
	Vector m_vecMax;
	int m_nControlPointNumber;
	bool m_bLocalSpace;

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint64 GetReadControlPointMask_Impl() const;

	void InitNewParticlesScalar_Impl( CParticleCollection *pParticles, int start_p,
								 int nParticleCount, int nAttributeWriteMask,
								 void *pContext) const;

	void RenderDebug_Impl( CParticleCollection *pParticles ) const;
};

class C_INIT_PositionOffset : public CParticleInitializerOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_INIT_PositionOffset );

	Vector m_OffsetMin;
	Vector m_OffsetMax;
	int m_nControlPointNumber;
	bool m_bLocalCoords;
	bool m_bProportional;

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint64 GetReadControlPointMask_Impl() const;

	void InitNewParticlesScalar_Impl( CParticleCollection *pParticles, int start_p,
								 int nParticleCount, int nAttributeWriteMask,
								 void *pContext) const;

	void InitParams_Impl( CParticleSystemDefinition *pDef );

	bool InitMultipleOverride_Impl( void );

	void RenderDebug_Impl( CParticleCollection *pParticles ) const;
};

class C_INIT_PositionPlaceOnGround : public CParticleInitializerOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_INIT_PositionPlaceOnGround );

	float m_flOffset;
	float m_flMaxTraceLength;
	char m_CollisionGroupName[128];
	int m_nCollisionGroupNumber;
	unsigned int m_CollisionMask;
	bool m_bKill;
	bool m_bIncludeWater;
	bool m_bSetNormal;

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	void InitParams_Impl( CParticleSystemDefinition *pDef );

	void InitNewParticlesScalar_Impl( CParticleCollection *pParticles, int start_p,
		int nParticleCount, int nAttributeWriteMask,
		void *pContext) const;

	bool InitMultipleOverride_Impl( void );

};

class C_INIT_VelocityRandom : public CParticleInitializerOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_INIT_VelocityRandom );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint64 GetReadControlPointMask_Impl() const;

	bool InitMultipleOverride_Impl();

	void InitNewParticlesScalar_Impl( CParticleCollection *pParticles, int start_p,
								 int nParticleCount, int nAttributeWriteMask,
								 void *pContext) const;

	void InitParams_Impl( CParticleSystemDefinition *pDef );

private:
	int m_nControlPointNumber;
	float m_fSpeedMin;
	float m_fSpeedMax;
	Vector m_LocalCoordinateSystemSpeedMin;
	Vector m_LocalCoordinateSystemSpeedMax;
	bool m_bHasLocalSpeed;
};

class C_INIT_InitialVelocityNoise : public CParticleInitializerOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_INIT_InitialVelocityNoise );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;
	
	uint64 GetReadControlPointMask_Impl() const;

	void InitNewParticlesScalar_Impl( CParticleCollection *pParticles, int start_p,
								 int nParticleCount, int nAttributeWriteMask,
								 void *pContext) const;	

	void InitNewParticlesBlock_Impl( CParticleCollection *pParticles, 
		int start_block, int n_blocks, int nAttributeWriteMask,
		void *pContext ) const;

	void InitParams_Impl( CParticleSystemDefinition *pDef );

	bool InitMultipleOverride_Impl();

	Vector	m_vecAbsVal, m_vecAbsValInv, m_vecOffsetLoc;
	float	m_flOffset;
	Vector	m_vecOutputMin;
	Vector	m_vecOutputMax;
	float	m_flNoiseScale, m_flNoiseScaleLoc;
	int		nRemainingBlocks, m_nControlPointNumber;
	bool	m_bLocalSpace;
};

class C_INIT_RandomLifeTime : public CParticleInitializerOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_INIT_RandomLifeTime );

	float m_fLifetimeMin;
	float m_fLifetimeMax;
	float m_fLifetimeRandExponent;

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	void InitNewParticlesScalar_Impl( CParticleCollection *pParticles, int start_p,
								 int nParticleCount, int nAttributeWriteMask, void *pContext ) const;

	void InitNewParticlesBlock_Impl( CParticleCollection *pParticles, 
										int start_block, int n_blocks, int nAttributeWriteMask,
										void *pContext ) const;

};

class C_INIT_RandomScalar : public CParticleInitializerOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_INIT_RandomScalar );

	float m_flMin;
	float m_flMax;
	float m_flExponent;
	int m_nFieldOutput;

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	void InitNewParticlesScalar_Impl( CParticleCollection *pParticles, int start_p,
		int nParticleCount, int nAttributeWriteMask, void *pContext ) const;

	void InitNewParticlesBlock_Impl( CParticleCollection *pParticles, 
		int start_block, int n_blocks, int nAttributeWriteMask,
		void *pContext ) const;

};

class C_INIT_RandomVector : public CParticleInitializerOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_INIT_RandomVector );

	Vector m_vecMin;
	Vector m_vecMax;
	int m_nFieldOutput;

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	void InitNewParticlesScalar_Impl( CParticleCollection *pParticles, int start_p,
		int nParticleCount, int nAttributeWriteMask, void *pContext ) const;
};

class C_INIT_RandomVectorComponent : public CParticleInitializerOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_INIT_RandomVectorComponent );

	float m_flMin;
	float m_flMax;
	int m_nFieldOutput;
	int m_nComponent;

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	void InitParams_Impl( CParticleSystemDefinition *pDef );

	bool InitMultipleOverride_Impl( void );

	void InitNewParticlesScalar_Impl( CParticleCollection *pParticles, int start_p,
		int nParticleCount, int nAttributeWriteMask, void *pContext ) const;
};

class C_INIT_RandomRadius : public CParticleInitializerOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_INIT_RandomRadius );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	void InitNewParticlesScalar_Impl( CParticleCollection *pParticles, int start_p,
								 int nParticleCount, int nAttributeWriteMask, void *pContext ) const;

	void InitNewParticlesBlock_Impl( CParticleCollection *pParticles, 
										int start_block, int n_blocks, int nAttributeWriteMask,
										void *pContext ) const;

	float m_flRadiusMin;
	float m_flRadiusMax;
	float m_flRadiusRandExponent;
};

class C_INIT_RandomAlpha : public CParticleInitializerOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_INIT_RandomAlpha );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	void InitParams_Impl( CParticleSystemDefinition *pDef );

	void InitNewParticlesBlock_Impl( CParticleCollection *pParticles, 
		int start_block, int n_blocks, int nAttributeWriteMask,
		void *pContext ) const;

	void InitNewParticlesScalar_Impl( CParticleCollection *pParticles, int start_p, int nParticleCount, int nAttributeWriteMask, void *pContext ) const;

	int m_nAlphaMin;
	int m_nAlphaMax;
	float m_flAlphaMin;
	float m_flAlphaMax;
	float m_flAlphaRandExponent;
};

template < int ATTRIBUTE_TO_INIT >
class CGeneralRandomRotation : public CParticleInitializerOperatorInstance
{
	template < std::meta::info, const auto & > friend struct ks::closed_set;
protected:

	uint32 GetWrittenAttributes_Impl( void ) const
	{
		return (1 << ATTRIBUTE_TO_INIT );
	}

	uint32 GetReadAttributes_Impl( void ) const
	{
		return 0;
	}

	void InitParams_Impl( CParticleSystemDefinition *pDef )
	{
		m_flRadians = m_flDegrees * ( std::numbers::pi / 180.0f );
		m_flRadiansMin = m_flDegreesMin * ( std::numbers::pi / 180.0f );
		m_flRadiansMax = m_flDegreesMax * ( std::numbers::pi / 180.0f );
	}

	void InitNewParticlesBlock_Impl( CParticleCollection *pParticles, 
		int start_block, int n_blocks, int nAttributeWriteMask,
		void *pContext ) const
	{
		InitScalarAttributeRandomRangeExpBlock(  ATTRIBUTE_TO_INIT,
												 m_flRadiansMin, m_flRadiansMax, m_flRotationRandExponent,
												 pParticles, start_block, n_blocks, m_bRandomlyFlipDirection );
	}

	void InitNewParticlesScalar_Impl( CParticleCollection *pParticles, int start_p, int nParticleCount, int nAttributeWriteMask, void *pContext ) const
	{
		if ( !m_bRandomlyFlipDirection )
		{
			for( ; nParticleCount--; start_p++ )
			{
				float *pAttr = pParticles->GetFloatAttributePtrForWrite( ATTRIBUTE_TO_INIT, start_p );
				*pAttr = m_flRadians + pParticles->RandomFloatExp( m_flRadiansMin, m_flRadiansMax, m_flRotationRandExponent );
			}
		}
		else
		{
			for( ; nParticleCount--; start_p++ )
			{
				float *pAttr = pParticles->GetFloatAttributePtrForWrite( ATTRIBUTE_TO_INIT, start_p );
				float  flRot = m_flRadians + pParticles->RandomFloatExp( m_flRadiansMin, m_flRadiansMax, m_flRotationRandExponent );
				*pAttr = ( pParticles->RandomFloat( -1.0f, 1.0f ) >= 0.0f ) ? +flRot : -flRot;
			}
		}
	}

	// User-specified range
	float m_flDegreesMin;
	float m_flDegreesMax;
	float m_flDegrees;

	// Converted range
	float m_flRadiansMin;
	float m_flRadiansMax;
	float m_flRadians;
	float m_flRotationRandExponent;
	bool  m_bRandomlyFlipDirection;
};

class C_INIT_RandomRotation : public CGeneralRandomRotation< PARTICLE_ATTRIBUTE_ROTATION >
{
	DECLARE_PARTICLE_OPERATOR( C_INIT_RandomRotation );
};

class C_INIT_RandomRotationSpeed : public CGeneralRandomRotation< PARTICLE_ATTRIBUTE_ROTATION_SPEED >
{
	DECLARE_PARTICLE_OPERATOR( C_INIT_RandomRotationSpeed );
};

class C_INIT_RandomYaw : public CGeneralRandomRotation< PARTICLE_ATTRIBUTE_YAW >
{
	DECLARE_PARTICLE_OPERATOR( C_INIT_RandomYaw );
};

class C_INIT_RandomColor : public CParticleInitializerOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_INIT_RandomColor );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	struct C_OP_RandomColorContext_t
	{
		Vector m_vPrevPosition;
	};

	std::size_t GetRequiredContextBytes_Impl( void ) const;

	void InitializeContextData_Impl( CParticleCollection *pParticles, void *pContext ) const;

	void InitParams_Impl( CParticleSystemDefinition *pDef );

	void InitNewParticlesScalar_Impl( CParticleCollection *pParticles, int start_p, int nParticleCount, int nAttributeWriteMask, void *pContext ) const;

	void InitNewParticlesBlock_Impl( CParticleCollection *pParticles, 
		int start_block, int n_blocks, int nAttributeWriteMask,
		void *pContext ) const;

	uint64 GetReadControlPointMask_Impl() const;

	float	m_flNormColorMin[3];
	float	m_flNormColorMax[3];
	Color	m_ColorMin;
	Color	m_ColorMax;
	Color	m_TintMin;
	Color	m_TintMax;
	float	m_flTintPerc;
	float	m_flUpdateThreshold;
	int		m_nTintCP;
	int		m_nFieldOutput;
	int		m_nTintBlendMode;
	float	m_flLightAmplification;

};

class C_INIT_ColorLitPerParticle : public CParticleInitializerOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_INIT_ColorLitPerParticle );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	void InitParams_Impl( CParticleSystemDefinition *pDef );

	void InitNewParticlesScalar_Impl( CParticleCollection *pParticles, int start_p, int nParticleCount, int nAttributeWriteMask, void *pContext ) const;

	float	m_flNormColorMin[3];
	float	m_flNormColorMax[3];
	Color	m_ColorMin;
	Color	m_ColorMax;
	Color	m_TintMin;
	Color	m_TintMax;
	float	m_flTintPerc;
	int		m_nTintBlendMode;
	float	m_flLightAmplification;
};

class C_INIT_RandomTrailLength : public CParticleInitializerOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_INIT_RandomTrailLength );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	void InitParams_Impl( CParticleSystemDefinition *pDef );

	void InitNewParticlesBlock_Impl( CParticleCollection *pParticles, 
		int start_block, int n_blocks, int nAttributeWriteMask,
		void *pContext ) const;

	void InitNewParticlesScalar_Impl( CParticleCollection *pParticles, int start_p, int nParticleCount, int nAttributeWriteMask, void *pContext ) const;

	float m_flMinLength;
	float m_flMaxLength;
	float m_flLengthRandExponent;
};

class C_INIT_RandomSequence : public CParticleInitializerOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_INIT_RandomSequence );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	void InitParams_Impl( CParticleSystemDefinition *pDef );


	struct SequenceContext_t
	{
		int nCurrent;
		int nList[64];
	};

	void InitializeContextData_Impl( CParticleCollection *pParticles, void *pContext ) const;

	std::size_t GetRequiredContextBytes_Impl( void ) const;
/*
	void InitNewParticlesBlock_Impl( CParticleCollection *pParticles, 
		int start_block, int n_blocks, int nAttributeWriteMask,
		void *pContext ) const
	{
		InitScalarAttributeRandomRangeBlock( PARTICLE_ATTRIBUTE_SEQUENCE_NUMBER,
			m_nSequenceMin, m_nSequenceMax,
			pParticles, start_block, n_blocks );
	}
*/
	void InitNewParticlesScalar_Impl( CParticleCollection *pParticles, int start_p, int nParticleCount, int nAttributeWriteMask, void *pContext ) const;

	int m_nSequenceMin;
	int m_nSequenceMax;
	bool m_bShuffle;
	bool m_bLinear;
};

class C_INIT_SequenceFromCP : public CParticleInitializerOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_INIT_SequenceFromCP );

	bool m_bKillUnused;
	bool m_bRadiusScale;
	int m_nCP;
	Vector m_vecOffset;

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint64 GetReadControlPointMask_Impl() const;

	bool InitMultipleOverride_Impl( void );

	void InitNewParticlesScalar_Impl( CParticleCollection *pParticles, int start_p,
		int nParticleCount, int nAttributeWriteMask,
		void *pContext) const;

};

class C_INIT_PositionWarp : public CParticleInitializerOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_INIT_PositionOffset );

	Vector m_vecWarpMin;
	Vector m_vecWarpMax;
	int m_nControlPointNumber;
	float m_flWarpTime, m_flWarpStartTime;
	bool m_bInvertWarp;
	bool m_bUseCount;

	struct PositionWarpContext_t
	{
		float m_flStartTime;
		int m_nStartCount;
		unsigned int m_nCurrentCount;
	};

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint64 GetReadControlPointMask_Impl() const;

	void InitNewParticlesScalar_Impl( CParticleCollection *pParticles, int start_p,
								 int nParticleCount, int nAttributeWriteMask,
								 void *pContext) const;

	void InitializeContextData_Impl( CParticleCollection *pParticles, void *pContext ) const;

	std::size_t GetRequiredContextBytes_Impl( void ) const;

	void Restart_Impl( CParticleCollection *pParticles, void *pContext );

	void InitParams_Impl( CParticleSystemDefinition *pDef );

	bool InitMultipleOverride_Impl( void );

};

class C_INIT_CreationNoise : public CParticleInitializerOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_INIT_CreationNoise );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint32 GetFilter_Impl( void ) const;

	void InitNewParticlesScalar_Impl( CParticleCollection *pParticles, int start_p,
								 int nParticleCount, int nAttributeWriteMask,
								 void *pContext) const;

	void InitNewParticlesBlock_Impl( CParticleCollection *pParticles, 
		int start_block, int n_blocks, int nAttributeWriteMask,
		void *pContext ) const;

	bool IsScrubSafe_Impl();
	int		m_nFieldOutput;
	bool	m_bAbsVal, m_bAbsValInv;
	float	m_flOffset;
	float	m_flOutputMin;
	float	m_flOutputMax;
	float	m_flNoiseScale, m_flNoiseScaleLoc;
	Vector  m_vecOffsetLoc;
	float   m_flWorldTimeScale;
};

class C_INIT_CreateAlongPath : public CParticleInitializerOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_INIT_CreateAlongPath );

	float m_fMaxDistance;
	struct CPathParameters m_PathParams;
	bool m_bUseRandomCPs;

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint64 GetReadControlPointMask_Impl() const;

	void InitParams_Impl( CParticleSystemDefinition *pDef );

	void InitNewParticlesScalar_Impl( CParticleCollection *pParticles, int start_p,
								 int nParticleCount, int nAttributeWriteMask,
								 void *pContext) const;

};

class C_INIT_MoveBetweenPoints : public CParticleInitializerOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_INIT_MoveBetweenPoints );

	float m_flSpeedMin, m_flSpeedMax;
	float m_flEndSpread;
	float m_flStartOffset;
	float m_flEndOffset;
	int m_nEndControlPointNumber;
	bool m_bTrailBias;

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint64 GetReadControlPointMask_Impl() const;

	bool InitMultipleOverride_Impl( void );

	void InitNewParticlesScalar_Impl( CParticleCollection *pParticles, int start_p,
								 int nParticleCount, int nAttributeWriteMask,
								 void *pContext) const;

};

class C_INIT_RemapScalar : public CParticleInitializerOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_INIT_RemapScalar );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint32 GetFilter_Impl( void ) const;

	void InitParams_Impl( CParticleSystemDefinition *pDef );

	bool InitMultipleOverride_Impl( void );
	
	void InitNewParticlesScalar_Impl( CParticleCollection *pParticles, int start_p,
		int nParticleCount, int nAttributeWriteMask,
		void *pContext) const;

	int		m_nFieldInput;
	int		m_nFieldOutput;
	float	m_flInputMin;
	float	m_flInputMax;
	float	m_flOutputMin;
	float	m_flOutputMax;
	float	m_flStartTime;
	float	m_flEndTime;
	bool	m_bScaleInitialRange;
	bool	m_bActiveRange;
};

class C_INIT_RemapParticleCountToScalar : public CParticleInitializerOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_INIT_RemapParticleCountToScalar );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint32 GetFilter_Impl( void ) const;

	void InitializeContextData_Impl( CParticleCollection *pParticles, void *pContext ) const;

	void Restart_Impl( CParticleCollection *pParticles, void *pContext );

	std::size_t GetRequiredContextBytes_Impl( void ) const;

	void InitParams_Impl( CParticleSystemDefinition *pDef );

	bool InitMultipleOverride_Impl( void );

	void InitNewParticlesScalar_Impl( CParticleCollection *pParticles, int start_p,
		int nParticleCount, int nAttributeWriteMask,
		void *pContext) const;

	int		m_nFieldInput;
	int		m_nFieldOutput;
	int		m_nInputMin;
	int		m_nInputMax;
	float	m_flOutputMin;
	float	m_flOutputMax;
	bool	m_bScaleInitialRange;
	bool	m_bActiveRange;
};

class C_INIT_InheritVelocity : public CParticleInitializerOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_INIT_InheritVelocity );

	int m_nControlPointNumber;
	float m_flVelocityScale;

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint64 GetReadControlPointMask_Impl() const;

	void InitNewParticlesScalar_Impl( CParticleCollection *pParticles, int start_p,
		int nParticleCount, int nAttributeWriteMask,
		void *pContext) const;

	void InitParams_Impl( CParticleSystemDefinition *pDef );

	bool InitMultipleOverride_Impl( void );

};

class C_INIT_VelocityFromCP : public CParticleInitializerOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_INIT_VelocityFromCP );

	int m_nControlPoint;
	int m_nControlPointCompare;
	int m_nControlPointLocal;
	float m_flVelocityScale;
	bool m_bDirectionOnly;

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint64 GetReadControlPointMask_Impl() const;

	void InitNewParticlesScalar_Impl( CParticleCollection *pParticles, int start_p,
		int nParticleCount, int nAttributeWriteMask,
		void *pContext) const;

	bool InitMultipleOverride_Impl( void );

};

class C_INIT_AgeNoise : public CParticleInitializerOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_INIT_AgeNoise );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	void InitNewParticlesScalar_Impl( CParticleCollection *pParticles, int start_p,
		int nParticleCount, int nAttributeWriteMask,
		void *pContext) const;

	bool InitMultipleOverride_Impl( void );

	bool	m_bAbsVal, m_bAbsValInv;
	float	m_flOffset;
	float	m_flAgeMin;
	float	m_flAgeMax;
	float	m_flNoiseScale, m_flNoiseScaleLoc;
	Vector  m_vecOffsetLoc;
};

class C_INIT_SequenceLifeTime : public CParticleInitializerOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_INIT_SequenceLifeTime );

	float m_flFramerate;

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	bool InitMultipleOverride_Impl( void );

	void InitNewParticlesScalar_Impl( CParticleCollection *pParticles, int start_p,
		int nParticleCount, int nAttributeWriteMask, void *pContext ) const;

};

class C_INIT_CreateInHierarchy : public CParticleInitializerOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_INIT_CreateInHierarchy );

	float m_fMaxDistance;
	float m_flGrowthTime;
	//float m_flTraceDist; 
	float m_flDesiredMidPoint;
	int m_nOrientation;
	float m_flBulgeFactor;
	int m_nDesiredEndPoint;
	int m_nDesiredStartPoint;
	bool m_bUseHighestEndCP;
	Vector m_vecDistanceBias, m_vecDistanceBiasAbs;
	bool m_bDistanceBias, m_bDistanceBiasAbs;

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint64 GetReadControlPointMask_Impl() const;

	void InitParams_Impl( CParticleSystemDefinition *pDef );

	void InitNewParticlesScalar_Impl( CParticleCollection *pParticles, int start_p,
								 int nParticleCount, int nAttributeWriteMask,
								 void *pContext) const;

};

class C_INIT_RemapScalarToVector : public CParticleInitializerOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_INIT_RemapScalarToVector );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint32 GetFilter_Impl( void ) const;

	uint64 GetReadControlPointMask_Impl() const;

	bool InitMultipleOverride_Impl( void );

	void InitNewParticlesScalar_Impl( CParticleCollection *pParticles, int start_p,
		int nParticleCount, int nAttributeWriteMask,
		void *pContext) const;

	int		m_nFieldInput;
	int		m_nFieldOutput;
	float	m_flInputMin;
	float	m_flInputMax;
	Vector	m_vecOutputMin;
	Vector	m_vecOutputMax;
	float	m_flStartTime;
	float	m_flEndTime;
	bool	m_bScaleInitialRange;
	int		m_nControlPointNumber;
	bool	m_bLocalCoords;
};

class C_INIT_OffsetVectorToVector : public CParticleInitializerOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_INIT_OffsetVectorToVector );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint32 GetFilter_Impl( void ) const;

	uint64 GetReadControlPointMask_Impl() const;

	bool InitMultipleOverride_Impl( void );

	void InitNewParticlesScalar_Impl( CParticleCollection *pParticles, int start_p,
		int nParticleCount, int nAttributeWriteMask,
		void *pContext) const;

	int		m_nFieldInput;
	int		m_nFieldOutput;
	float	m_flInputMin;
	float	m_flInputMax;
	Vector	m_vecOutputMin;
	Vector	m_vecOutputMax;
	float	m_flStartTime;
	float	m_flEndTime;
	int		m_nControlPointNumber;
};

class C_INIT_CreateSequentialPath : public CParticleInitializerOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_INIT_CreateSequentialPath );

	float m_fMaxDistance;
	float m_flNumToAssign;
	bool m_bLoop;
	bool m_bCPPairs;
	bool m_bSaveOffset;
	struct CPathParameters m_PathParams;

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint64 GetReadControlPointMask_Impl() const;

	void InitializeContextData_Impl( CParticleCollection *pParticles, void *pContext ) const;

	void Restart_Impl( CParticleCollection *pParticles, void *pContext );

	void InitParams_Impl( CParticleSystemDefinition *pDef );

	std::size_t GetRequiredContextBytes_Impl( void ) const;

	void InitNewParticlesScalar_Impl( CParticleCollection *pParticles, int start_p,
		int nParticleCount, int nAttributeWriteMask,
		void *pContext) const;

};

class C_INIT_InitialRepulsionVelocity : public CParticleInitializerOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_INIT_InitialRepulsionVelocity );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint64 GetReadControlPointMask_Impl() const;

	uint64 GetNonPositionalControlPointMask_Impl() const;

	void InitNewParticlesScalar_Impl( CParticleCollection *pParticles, int start_p,
		int nParticleCount, int nAttributeWriteMask,
		void *pContext) const;	

	void InitParams_Impl( CParticleSystemDefinition *pDef );

	bool InitMultipleOverride_Impl( void );

	char m_CollisionGroupName[128];
	int m_nCollisionGroupNumber;
	Vector	m_vecOutputMin;
	Vector	m_vecOutputMax;
	int		nRemainingBlocks;
	int		m_nControlPointNumber;
	bool	m_bPerParticle;
	bool	m_bTranslate;
	bool	m_bProportional;
	float	m_flTraceLength;
	bool	m_bPerParticleTR;
	bool	m_bInherit;
	int		m_nChildCP;
	int		m_nChildGroupID;
};

class C_INIT_RandomYawFlip : public CParticleInitializerOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_INIT_RandomYawFlip );
	
	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	bool InitMultipleOverride_Impl( void );

	void InitNewParticlesScalar_Impl( CParticleCollection *pParticles, int start_p,
		int nParticleCount, int nAttributeWriteMask, void *pContext ) const;

	float m_flPercent;

};

class C_INIT_RandomSecondSequence : public CParticleInitializerOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_INIT_RandomSecondSequence );
 
	uint32 GetWrittenAttributes_Impl( void ) const;
 
	uint32 GetReadAttributes_Impl( void ) const;
 
	void InitParams_Impl( CParticleSystemDefinition *pDef );


	void InitNewParticlesScalar_Impl( CParticleCollection *pParticles, int start_p, int nParticleCount, int nAttributeWriteMask, void *pContext ) const;
 
	int m_nSequenceMin;
	int m_nSequenceMax;
};

class C_INIT_RemapCPtoScalar : public CParticleInitializerOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_INIT_RemapCPtoScalar );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint32 GetFilter_Impl( void ) const;

	uint64 GetReadControlPointMask_Impl() const;

	uint64 GetNonPositionalControlPointMask_Impl() const;

	bool InitMultipleOverride_Impl( void );

	void InitNewParticlesScalar_Impl( CParticleCollection *pParticles, int start_p,
		int nParticleCount, int nAttributeWriteMask,
		void *pContext) const;

	void InitParams_Impl( CParticleSystemDefinition *pDef );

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
};

class C_INIT_RemapCPtoVector : public CParticleInitializerOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_INIT_RemapCPtoVector );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint32 GetFilter_Impl( void ) const;

	uint64 GetReadControlPointMask_Impl() const;

	bool InitMultipleOverride_Impl( void );

	void InitNewParticlesScalar_Impl( CParticleCollection *pParticles, int start_p,
		int nParticleCount, int nAttributeWriteMask,
		void *pContext) const;

	int		m_nCPInput;                                                             
	int		m_nFieldOutput;
	Vector	m_vInputMin;
	Vector	m_vInputMax;
	Vector	m_vOutputMin;
	Vector	m_vOutputMax;
	float	m_flStartTime;
	float	m_flEndTime;
	bool	m_bScaleInitialRange;
	bool	m_bOffset;
	bool	m_bAccelerate;
	int		m_nLocalSpaceCP;
};

class C_INIT_ChaoticAttractor : public CParticleInitializerOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_INIT_ChaoticAttractor );

	struct AttractorContext_t
	{
		Vector m_vecLastPosition;
	};

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint64 GetReadControlPointMask_Impl() const;

	void InitializeContextData_Impl( CParticleCollection *pParticles, void *pContext ) const;

	std::size_t GetRequiredContextBytes_Impl( void ) const;

	void InitNewParticlesScalar_Impl( CParticleCollection *pParticles, int start_p,
		int nParticleCount, int nAttributeWriteMask,
		void *pContext) const;

	float m_flAParm;
	float m_flBParm;
	float m_flCParm;
	float m_flDParm;
	float m_flScale;
	float m_flSpeedMin;
	float m_flSpeedMax;
	int m_nBaseCP;
	bool m_bUniformSpeed;
};

class C_INIT_CreateFromParentParticles : public CParticleInitializerOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_INIT_CreateFromParentParticles );

	struct ParentParticlesContext_t
	{
		int		m_nCurrentParentParticle;
	};

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	void InitializeContextData_Impl( CParticleCollection *pParticles, void *pContext ) const;

	std::size_t GetRequiredContextBytes_Impl( void ) const;

	void InitNewParticlesScalar_Impl( CParticleCollection *pParticles, int start_p,
		int nParticleCount, int nAttributeWriteMask,
		void *pContext) const;

	float m_flVelocityScale;
	bool  m_bRandomDistribution;
	int m_nIncrement;
};

class C_INIT_InheritFromParentParticles : public CParticleInitializerOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_INIT_InheritFromParentParticles );

	struct ParentParticlesContext_t
	{
		int		m_nCurrentParentParticle;
	};

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint32 GetFilter_Impl( void ) const;

	void InitializeContextData_Impl( CParticleCollection *pParticles, void *pContext ) const;

	std::size_t GetRequiredContextBytes_Impl( void ) const;

	bool InitMultipleOverride_Impl( void );

	void InitNewParticlesScalar_Impl( CParticleCollection *pParticles, int start_p,
		int nParticleCount, int nAttributeWriteMask,
		void *pContext) const;

	float m_flScale;
	int m_nFieldOutput;
	int m_nIncrement;
	bool  m_bRandomDistribution;
};

class C_INIT_DistanceToCPInit : public CParticleInitializerOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_INIT_DistanceToCPInit );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint32 GetFilter_Impl( void ) const;

	uint64 GetReadControlPointMask_Impl() const;

	bool InitMultipleOverride_Impl( void );

	void InitParams_Impl( CParticleSystemDefinition *pDef );

	void InitNewParticlesScalar_Impl( CParticleCollection *pParticles, int start_p,
		int nParticleCount, int nAttributeWriteMask,
		void *pContext) const;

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
	bool	m_bActiveRange;
};

class C_INIT_LifespanFromVelocity : public CParticleInitializerOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_INIT_LifespanFromVelocity );

	Vector m_vecComponentScale;
	float m_flTraceOffset;
	float m_flMaxTraceLength;
	float m_flTraceTolerance;
	int m_nCollisionGroupNumber;
	int m_nMaxPlanes;
	int m_nAllowedPlanes;
	char	m_CollisionGroupName[128];
	unsigned int m_CollisionMask;
	bool m_bIncludeWater;

	

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	void InitializeContextData_Impl( CParticleCollection *pParticles,
		void *pContext ) const;

	std::size_t GetRequiredContextBytes_Impl( ) const;

	bool InitMultipleOverride_Impl( void );

	void InitParams_Impl( CParticleSystemDefinition *pDef );

	void InitNewParticlesScalar_Impl( CParticleCollection *pParticles, int start_p,
		int nParticleCount, int nAttributeWriteMask,
		void *pContext) const;

	void InitNewParticlesBlock_Impl( CParticleCollection *pParticles, 
		int start_block, int n_blocks, int nAttributeWriteMask,
		void *pContext ) const;

};

class C_INIT_CreateFromPlaneCache : public CParticleInitializerOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_INIT_CreateFromPlaneCache );

	Vector m_vecOffsetMin;
	Vector m_vecOffsetMax;
	bool bLocalOffset;
	bool m_bUseNormal;

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	std::size_t GetRequiredContextBytes_Impl( ) const;

	void InitParams_Impl( CParticleSystemDefinition *pDef );

	void InitNewParticlesScalar_Impl( CParticleCollection *pParticles, int start_p,
		int nParticleCount, int nAttributeWriteMask,
		void *pContext) const;
};

class C_INIT_ModelCull : public CParticleInitializerOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_INIT_ModelCull );

	int m_nControlPointNumber;
	bool m_bBoundBox;
	bool m_bCullOutside;
	char m_HitboxSetName[128];

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint64 GetReadControlPointMask_Impl() const;

	void InitParams_Impl( CParticleSystemDefinition *pDef );

	bool InitMultipleOverride_Impl( void );

	void InitNewParticlesScalar_Impl( CParticleCollection *pParticles, int start_p,
		int nParticleCount, int nAttributeWriteMask,
		void *pContext) const;
};

class C_INIT_RtEnvCull : public CParticleInitializerOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_INIT_RtEnvCull );

	Vector m_vecTestDir;
	Vector m_vecTestNormal;
	int m_nRtEnvNumber;
	bool m_bUseVelocity;
	bool m_bCullOnMiss;
	bool m_bLifeAdjust;
	char m_RtEnvName[128];

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	void InitParams_Impl( CParticleSystemDefinition *pDef );

	bool InitMultipleOverride_Impl( void );

	void InitNewParticlesScalar_Impl( CParticleCollection *pParticles, int start_p,
		int nParticleCount, int nAttributeWriteMask,
		void *pContext) const;

	void InitNewParticlesBlock_Impl( CParticleCollection *pParticles, 
		int start_block, int n_blocks, int nAttributeWriteMask,
		void *pContext ) const;
};

class C_INIT_NormalAlignToCP : public CParticleInitializerOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_INIT_NormalAlignToCP );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint64 GetReadControlPointMask_Impl() const;

	void InitNewParticlesScalar_Impl( CParticleCollection *pParticles, int start_p,
		int nParticleCount, int nAttributeWriteMask,
		void *pContext) const;

	void InitParams_Impl( CParticleSystemDefinition *pDef );

private:
	int m_nControlPointNumber;
	Vector m_vOffsetMin;
	Vector m_vOffsetMax;

};

class C_INIT_NormalOffset : public CParticleInitializerOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_INIT_NormalOffset );

	Vector m_OffsetMin;
	Vector m_OffsetMax;
	int m_nControlPointNumber;
	bool m_bLocalCoords;
	bool m_bProportional;
	bool m_bNormalize;

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint64 GetReadControlPointMask_Impl() const;

	void InitNewParticlesScalar_Impl( CParticleCollection *pParticles, int start_p,
		int nParticleCount, int nAttributeWriteMask,
		void *pContext) const;

	void InitParams_Impl( CParticleSystemDefinition *pDef );

	bool InitMultipleOverride_Impl( void );
};

class C_INIT_RemapSpeedToScalar : public CParticleInitializerOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_INIT_RemapSpeedToScalar );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint32 GetFilter_Impl( void ) const;

	void InitParams_Impl(CParticleSystemDefinition *pDef );

	bool InitMultipleOverride_Impl( void );

	void InitNewParticlesBlock_Impl( CParticleCollection *pParticles, 
		int start_block, int n_blocks, int nAttributeWriteMask,
		void *pContext ) const;

	void InitNewParticlesScalar_Impl( CParticleCollection *pParticles, int start_p,
		int nParticleCount, int nAttributeWriteMask,
		void *pContext) const;


	int		m_nFieldOutput;
	int		m_nControlPointNumber;
	float	m_flStartTime;
	float	m_flEndTime;
	float	m_flInputMin;
	float	m_flInputMax;
	float	m_flOutputMin;
	float	m_flOutputMax;
	bool	m_bScaleInitialRange;
	bool	m_bPerParticle;
};

class C_INIT_InitFromCPSnapshot : public CParticleInitializerOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_INIT_InitFromCPSnapshot );

	int m_nControlPointNumber;
	int m_nAttributeToRead;
	int m_nAttributeToWrite;
	int m_nLocalSpaceCP;

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint64 GetReadControlPointMask_Impl() const;

	// NOTE: InitNewParticlesBlock is not implemented, because InitNewParticlesScalar is just as efficient in this case
	void InitNewParticlesScalar_Impl( CParticleCollection *pParticles, int start_p,
		int nParticleCount, int nAttributeWriteMask,
		void *pContext) const;
};

class C_INIT_InitFromParentKilled : public CParticleInitializerOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_INIT_InitFromParentKilled );

	int m_nAttributeToCopy;
	char m_AttributeCopyName[128];

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	bool ShouldRun_Impl( bool bApplyingParentKillList ) const;

	// TODO: implement InitNewParticlesBlock (requires 'gather' memory reads, though)
	void InitNewParticlesScalar_Impl( CParticleCollection *pParticles, int start_p,
		int nParticleCount, int nAttributeWriteMask,
		void *pContext) const;
};

class C_INIT_RemapInitialDirectionToCPToVector : public CParticleInitializerOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_INIT_RemapInitialDirectionToCPToVector );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint64 GetReadControlPointMask_Impl() const;

	void InitNewParticlesScalar_Impl( CParticleCollection *pParticles, int start_p,
		int nParticleCount, int nAttributeWriteMask,
		void *pContext) const;

	void InitNewParticlesBlock_Impl( CParticleCollection *pParticles, 
		int start_block, int n_blocks, int nAttributeWriteMask,
		void *pContext ) const;


	int		m_nCP;
	int		m_nFieldOutput;
	float m_flScale;
	float m_flOffsetRot;
	Vector m_vecOffsetAxis;
	bool m_bNormalize;
};

class C_INIT_RemapInitialCPDirectionToRotation : public CParticleInitializerOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_INIT_RemapInitialCPDirectionToRotation );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	void InitParams_Impl( CParticleSystemDefinition *pDef );


	void InitNewParticlesScalar_Impl( CParticleCollection *pParticles, int start_p,
		int nParticleCount, int nAttributeWriteMask,
		void *pContext) const;

	int		m_nCP;
	int		m_nFieldOutput;
	int		m_nAxis;
	float m_flScale;
	float m_flOffsetRot;
	int		m_nComponent1;
	int		m_nComponent2;

};
