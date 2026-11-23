#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2007 Valve Corporation


import std;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.vector;
import ks.platform;

class IClientNetworkable;
class CStudioHdr;
class CIKContext;

// A non-owning, optional handle to a pose debugger: any object with (public)
//	void StartBlending( IClientNetworkable *pEntity, const CStudioHdr *pStudioHdr );
//	void AccumulatePose( const CStudioHdr *pStudioHdr, CIKContext *pIKContext, Vector pos[], Quaternion q[],
//		int sequence, float cycle, const float poseParameter[], int boneMask, float flWeight, float flTime );
class IPoseDebugger
{
public:
	IPoseDebugger() = default;
	IPoseDebugger( std::nullptr_t ) {}

	template < class T >
		requires ( !std::is_same_v< std::remove_cv_t< T >, IPoseDebugger > )
	IPoseDebugger( T *pDebugger )
	{
		if ( !pDebugger )
			return;
		m_pDebugger = pDebugger;
		m_pfnStartBlending = []( void *p, IClientNetworkable *pEntity, const CStudioHdr *pStudioHdr ) { static_cast< T * >( p )->StartBlending( pEntity, pStudioHdr ); };
		m_pfnAccumulatePose = []( void *p, const CStudioHdr *pStudioHdr, CIKContext *pIKContext, Vector pos[], Quaternion q[],
			int sequence, float cycle, const float poseParameter[], int boneMask, float flWeight, float flTime )
		{
			static_cast< T * >( p )->AccumulatePose( pStudioHdr, pIKContext, pos, q, sequence, cycle, poseParameter, boneMask, flWeight, flTime );
		};
	}

	explicit operator bool() const { return m_pDebugger != nullptr; }

	void StartBlending( IClientNetworkable *pEntity, const CStudioHdr *pStudioHdr ) const { m_pfnStartBlending( m_pDebugger, pEntity, pStudioHdr ); }

	void AccumulatePose(
		const CStudioHdr *pStudioHdr,
		CIKContext *pIKContext,
		Vector pos[], 
		Quaternion q[], 
		int sequence, 
		float cycle,
		const float poseParameter[],
		int boneMask,
		float flWeight,
		float flTime
		) const
	{
		m_pfnAccumulatePose( m_pDebugger, pStudioHdr, pIKContext, pos, q, sequence, cycle, poseParameter, boneMask, flWeight, flTime );
	}

private:
	void *m_pDebugger = nullptr;
	void ( *m_pfnStartBlending )( void *, IClientNetworkable *, const CStudioHdr * ) = nullptr;
	void ( *m_pfnAccumulatePose )( void *, const CStudioHdr *, CIKContext *, Vector[], Quaternion[], int, float, const float[], int, float, float ) = nullptr;
};
