#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

import std;
import ks.math.compressed_vector;
import ks.math.vector;
import ks.platform;

// CSimplePhysics is a framework for simplified physics simulation.
// It simulates at a fixed timestep and uses the Verlet integrator.
//
// To use it, create your nodes and implement your constraints and
// forces in an IHelper, then call Simulate each frame. 
// CSimplePhysics will figure out how many timesteps to run and will
// provide predicted positions of things for you.
class CSimplePhysics
{
public:

	class CNode
	{
	public:
		
		// Call this when initializing the nodes with their starting positions.
		void		Init( const Vector &vPos )
		{
			m_vPos = m_vPrevPos = m_vPredicted = vPos;
		}
		
		Vector		m_vPos;			// At time t
		Vector		m_vPrevPos;		// At time t - m_flTimeStep
		Vector		m_vPredicted;	// Predicted position
	};

	// Callbacks bound to the derived object's non-virtual GetNodeForces/ApplyConstraints.
	// A helper is constructed with IHelper( this ) from the derived class; it must not be
	// copied or moved (the callbacks refer to the object).
	class IHelper
	{
	public:
		template <class T>
		explicit IHelper( T *self ) :
			GetNodeForces( std::cw<&T::GetNodeForces>, *self ),
			ApplyConstraints( std::cw<&T::ApplyConstraints>, *self )
		{
		}
		IHelper( const IHelper & ) = delete;
		IHelper &operator=( const IHelper & ) = delete;

		std::function_ref<void( CNode *pNodes, int iNode, Vector *pAccel )>	GetNodeForces;
		std::function_ref<void( CNode *pNodes, int nNodes )>				ApplyConstraints;
	};


public:

				CSimplePhysics();
	
	void		Init( float flTimeStep );
	
	void		Simulate( 
		CNode *pNodes, 
		int nNodes, 
		IHelper *pHelper, 
		float dt,
		float flDamp );


private:

	double		GetCurTime()		{ return m_flTimeStep * m_iCurTimeStep; }


private:

	double		m_flPredictedTime;	// (GetCurTime()-m_flTimeStep) <= m_flPredictedTime <= GetCurTime()
	int			m_iCurTimeStep;
	
	float		m_flTimeStep;
	float		m_flTimeStepMul;	// dt*dt*0.5
};
