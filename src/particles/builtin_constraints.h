// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2006 Valve Corporation

#pragma once

// The particle operator classes of builtin_constraints.cpp (their members are defined there). They are a part of
// the closed set ParticleOperatorKinds (particle_operator_kinds.h).

import std.compat;
import ks.core.numeric;
import ks.core.types;
import ks.math.compressed_vector;
import ks.math.fltx4;
import ks.math.mathlib;
import ks.math.ssemath;
import ks.math.ssequaternion;
import ks.math.vector;
import ks.platform;
import ks.simd;
#include "particles/particles.h"
#include "bspflags.h"
#include "const.h"
#include "particles_internal.h"



class C_OP_ConstrainDistance : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_ConstrainDistance );


	uint32 GetWrittenAttributes_Impl( void ) const;
									   
	uint32 GetReadAttributes_Impl( void ) const;

	uint64 GetReadControlPointMask_Impl() const;

	bool EnforceConstraint_Impl( int nStartBlock,
							int nEndBlock,
							CParticleCollection *pParticles,
							void *pContext,
							int nNumValidParticlesInLastChunk ) const;

	float m_fMinDistance, m_fMaxDistance;
	int m_nControlPointNumber;
	Vector m_CenterOffset;
	bool m_bGlobalCenter;

};

class C_OP_ConstrainDistanceToPath : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_ConstrainDistanceToPath );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint64 GetReadControlPointMask_Impl() const;

	bool EnforceConstraint_Impl( int nStartBlock,
							int nEndBlock,
							CParticleCollection *pParticles,
							void *pContext, int nNumValidParticlesInLastChunk ) const;

	float m_fMinDistance;

	float m_flMaxDistance0, m_flMaxDistanceMid, m_flMaxDistance1;
	CPathParameters m_PathParameters;

	float m_flTravelTime;

};

class C_OP_PlanarConstraint : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_PlanarConstraint );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint64 GetReadControlPointMask_Impl() const;

	bool EnforceConstraint_Impl( int nStartBlock,
							int nEndBlock,
							CParticleCollection *pParticles,
							void *pContext, int nNumValidParticlesInLastChunk ) const;

	Vector m_PointOnPlane;
	Vector m_PlaneNormal;
	int m_nControlPointNumber;
	bool m_bGlobalOrigin;
	bool m_bGlobalNormal;

};

class C_OP_WorldCollideConstraint : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_WorldCollideConstraint );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint64 GetReadControlPointMask_Impl() const;

	std::size_t GetRequiredContextBytes_Impl( ) const;

	bool EnforceConstraint_Impl( int nStartBlock,
							int nEndBlock,
							CParticleCollection *pParticles,
							void *pContext, int nNumValidParticlesInLastChunk ) const;

	void SetupConstraintPerFrameData_Impl( CParticleCollection *pParticles,
									  void *pContext ) const;
};

class C_OP_WorldTraceConstraint : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_WorldTraceConstraint );

	uint32 GetWrittenAttributes_Impl( void ) const;

	uint32 GetReadAttributes_Impl( void ) const;

	uint64 GetReadControlPointMask_Impl() const;

	Vector m_vecCpOffset;
	int m_nCollisionMode;
	float m_flBounceAmount;
	float m_flSlideAmount;
	float m_flRadiusScale;
	float m_flCpMovementTolerance;
	float m_flTraceTolerance;
	float m_flMinSpeed;

	bool m_bKillonContact;
	bool m_bConfirmCollision;

	bool IsFinalConstaint_Impl( void ) const;

	void InitializeContextData_Impl( CParticleCollection *pParticles,
								void *pContext ) const;

	char m_CollisionGroupName[128];
	int m_nCollisionGroupNumber;
	bool m_bBrushOnly;

	void InitParams_Impl( CParticleSystemDefinition *pDef );

	bool EnforceConstraint_Impl( int nStartBlock,
							int nEndBlock,
							CParticleCollection *pParticles,
							void *pContext,
							int nNumValidParticlesInLastChunk ) const;
	template<bool bKillOnContact, bool bCached> bool EnforceConstraintInternal( int nStartBlock,
																				int nEndBlock,
																				CParticleCollection *pParticles,
																				void *pContext, int nNumValidParticlesInLastChunk ) const;
};

class C_OP_BoxConstraint : public CParticleOperatorInstance
{
	DECLARE_PARTICLE_OPERATOR( C_OP_BoxConstraint );


	uint32 GetWrittenAttributes_Impl( void ) const;
									   
	uint32 GetReadAttributes_Impl( void ) const;

	bool EnforceConstraint_Impl( int nStartBlock,
							int nEndBlock,
							CParticleCollection *pParticles,
							void *pContext,
							int nNumValidParticlesInLastChunk ) const;

	Vector m_vecMin;
	Vector m_vecMax;

};
