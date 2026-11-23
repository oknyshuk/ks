#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

// Purpose: Keyframed animation header
//			shared between game and tools

import std;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.vector;
import ks.platform;

// Position interpolator. The interpolators are a closed set (Linear, CatmullRom, Rope in
// keyframe.cpp, PositionInterpolatorKinds): the members dispatch on m_kind, there is no vtable.
class IPositionInterpolator
{
public:
	IPositionInterpolator( const IPositionInterpolator & ) = delete;
	IPositionInterpolator &operator=( const IPositionInterpolator & ) = delete;

	// Frees interpolators that own state (Rope); a no-op for the shared Linear/CatmullRom ones.
	void		Release();

	void		GetDetails( char **outName, int *outMinKeyReq, int *outMaxKeyReq );
	void		SetKeyPosition( int keyNum, Vector const &vPos );
	void		InterpolatePosition( float time, Vector &vOut );
	
	// Returns true if the key causes a change that changes the interpolated positions.
	bool		ProcessKey( char const *pName, char const *pValue );

	// The implementations the members above dispatch to.
	void		Release_Impl() {}
	void		GetDetails_Impl( char **outName, int *outMinKeyReq, int *outMaxKeyReq ) = delete;
	void		SetKeyPosition_Impl( int keyNum, Vector const &vPos ) = delete;
	void		InterpolatePosition_Impl( float time, Vector &vOut ) = delete;
	bool		ProcessKey_Impl( char const *pName, char const *pValue ) { return false; }

protected:
	explicit IPositionInterpolator( std::uint16_t kind ) : m_kind( kind ) {}
	~IPositionInterpolator() = default;	// destroyed through Release()

private:
	std::uint16_t	m_kind;
};


// Time modifiers.
int Motion_GetNumberOfTimeModifiers( void );
bool Motion_GetTimeModifierDetails( int timeInterpNum, char **outName );
bool Motion_CalculateModifiedTime( float time, int timeModifierFuncNum, float *outNewTime );

// Position interpolators.
int Motion_GetNumberOfPositionInterpolators( void );
IPositionInterpolator* Motion_GetPositionInterpolator( int interpNum );

// Rotation interpolators.
int Motion_GetNumberOfRotationInterpolators( void );
bool Motion_GetRotationInterpolatorDetails( int rotInterpNum, char **outName, int *outMinKeyReq, int *outMaxKeyReq );
bool Motion_InterpolateRotation( float time, int interpFuncNum, Quaternion &outQuatRotation );
bool Motion_SetKeyAngles( int keyNum, Quaternion &quatAngles );
