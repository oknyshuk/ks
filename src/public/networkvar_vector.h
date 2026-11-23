#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) Valve Corporation

// Purpose: Included by networkvar.h

#include "networkvar.h"
import ks.math.compressed_vector;
import ks.math.vector;

// Network vector wrappers, for Vector and QAngle:
//   vec       one change offset; send it with SendPropVector/QAngle (CNetworkVector, CNetworkQAngle)
//   vec_xyz   a change offset per component, for SendPropFloat on each (CNetworkVectorXYZ)
//   vec_xy_z  one for XY and one for Z, for SendPropVectorXY plus SendPropFloat (XY_SeparateZ)
namespace ks::net
{

// The common base is shared between all network vectors.
// It includes everything but the Set() and operator=() functions,
// because the behavior of each of those is different for each vector type.
template < class T, class Policy = always >
class vec_common : public var< T, Policy >
{
	using base = var< T, Policy >;

public:
	using base::base;
	vec_common( const vec_common & ) noexcept = default;
	vec_common &operator=( const vec_common & ) noexcept = default;
	~vec_common() noexcept = default;

	[[gnu::always_inline]] inline void Init( float ix = 0, float iy = 0, float iz = 0 )
	{
		base::Set( T( ix, iy, iz ) );
	}

	[[gnu::always_inline]] inline float GetX() const { return this->m_Value.x; }
	[[gnu::always_inline]] inline float GetY() const { return this->m_Value.y; }
	[[gnu::always_inline]] inline float GetZ() const { return this->m_Value.z; }
	[[gnu::always_inline]] inline float operator[]( int i ) const { return this->m_Value[i]; }

	[[gnu::always_inline]] inline bool operator==( const T &val ) const { return this->m_Value == val; }
	[[gnu::always_inline]] inline bool operator!=( const T &val ) const { return this->m_Value != val; }

	[[gnu::always_inline]] inline const T operator+( const T &val ) const { return this->m_Value + val; }
	[[gnu::always_inline]] inline const T operator-( const T &val ) const { return this->m_Value - val; }
	[[gnu::always_inline]] inline const T operator*( const T &val ) const { return this->m_Value * val; }
	[[gnu::always_inline]] inline const T &operator*=( float val ) { return base::Set( this->m_Value * val ); }
	[[gnu::always_inline]] inline const T operator*( float val ) const { return this->m_Value * val; }
	[[gnu::always_inline]] inline const T operator/( const T &val ) const { return this->m_Value / val; }

protected:
	[[gnu::always_inline]] inline void DetectChange( float &out, float in )
	{
		if ( out != in )
		{
			this->state_changed();
			out = in;
		}
	}

	// The address of one component, which is what a per-component change reports.
	[[gnu::always_inline]] inline float *component( int i ) { return &this->m_Value[i]; }
};


// This is for a network vector that only generates one change offset.
// It should only ever be used with SendPropVector/QAngle.
//
// Single-component things like SendPropFloat should never refer to it because
// they require the network var to report an offset for each component.
template < class T, class Policy = always >
class vec : public vec_common< T, Policy >
{
	using base = var< T, Policy >;

public:
	using vec_common< T, Policy >::vec_common;
	vec( const vec & ) noexcept = default;
	~vec() noexcept = default;

	static constexpr int GetNetworkVarFlags() { return NETWORKVAR_IS_A_VECTOR; }

	[[gnu::always_inline]] inline const T &operator=( const T &val ) { return base::Set( val ); }
	[[gnu::always_inline]] inline const T &operator=( const vec &val ) { return base::Set( val.m_Value ); }

	using base::Set;
	[[gnu::always_inline]] inline void SetX( float val ) { this->DetectChange( this->m_Value.x, val ); }
	[[gnu::always_inline]] inline void SetY( float val ) { this->DetectChange( this->m_Value.y, val ); }
	[[gnu::always_inline]] inline void SetZ( float val ) { this->DetectChange( this->m_Value.z, val ); }
	[[gnu::always_inline]] inline void Set( int i, float val ) { this->DetectChange( this->m_Value[i], val ); }

	[[gnu::always_inline]] inline const T &operator*=( float val ) { return base::Set( this->m_Value * val ); }
};


// This variant of a network vector should be used if you want to use SendPropFloat
// on each individual component of the vector.
template < class T, class Policy = always >
class vec_xyz : public vec_common< T, Policy >
{
public:
	using vec_common< T, Policy >::vec_common;
	vec_xyz( const vec_xyz & ) noexcept = default;
	~vec_xyz() noexcept = default;

	static constexpr int GetNetworkVarFlags() { return NETWORKVAR_IS_A_VECTOR | NETWORKVAR_VECTOR_XYZ_FLAG; }

	[[gnu::always_inline]] inline const T &operator=( const T &val ) { return Set( val ); }
	[[gnu::always_inline]] inline const T &operator=( const vec_xyz &val ) { return Set( val.m_Value ); }

	[[gnu::always_inline]] inline const T &Set( const T &val )
	{
		SetX( val.x );
		SetY( val.y );
		SetZ( val.z );
		return this->m_Value;
	}

	[[gnu::always_inline]] inline T &GetForModify()
	{
		this->state_changed( this->component( 0 ) );
		this->state_changed( this->component( 1 ) );
		this->state_changed( this->component( 2 ) );
		return this->m_Value;
	}

	[[gnu::always_inline]] inline const T &SetDirect( const T &val )
	{
		GetForModify() = val;
		return this->m_Value;
	}

	[[gnu::always_inline]] inline void SetX( float val ) { DetectChange( 0, val ); }
	[[gnu::always_inline]] inline void SetY( float val ) { DetectChange( 1, val ); }
	[[gnu::always_inline]] inline void SetZ( float val ) { DetectChange( 2, val ); }
	[[gnu::always_inline]] inline void Set( int i, float val ) { DetectChange( i, val ); }

	[[gnu::always_inline]] inline const T &operator+=( const T &val ) { return Set( this->m_Value + val ); }
	[[gnu::always_inline]] inline const T &operator-=( const T &val ) { return Set( this->m_Value - val ); }
	[[gnu::always_inline]] inline const T &operator*=( float val ) { return Set( this->m_Value * val ); }
	[[gnu::always_inline]] inline const T &operator/=( float val ) { return Set( this->m_Value / val ); }

private:
	[[gnu::always_inline]] inline void DetectChange( int nComponent, float in )
	{
		float *pVar = this->component( nComponent );
		if ( *pVar != in )
		{
			if ( nComponent != 0 )
				this->state_changed( this->component( 0 ) ); // Always mark the start of the vector as changed
			this->state_changed( pVar );
			*pVar = in;
		}
	}
};


// This variant of a network vector should be used if you want to use SendPropVectorXY
// for the XY components and SendPropFloat for the Z component.
template < class T, class Policy = always >
class vec_xy_z : public vec_common< T, Policy >
{
public:
	using vec_common< T, Policy >::vec_common;
	vec_xy_z( const vec_xy_z & ) noexcept = default;
	~vec_xy_z() noexcept = default;

	static constexpr int GetNetworkVarFlags() { return NETWORKVAR_IS_A_VECTOR | NETWORKVAR_VECTOR_XY_SEPARATEZ_FLAG; }

	[[gnu::always_inline]] inline const T &operator=( const T &val ) { return Set( val ); }
	[[gnu::always_inline]] inline const T &operator=( const vec_xy_z &val ) { return Set( val.m_Value ); }

	[[gnu::always_inline]] inline const T &Set( const T &val )
	{
		SetX( val.x );
		SetY( val.y );
		SetZ( val.z );
		return this->m_Value;
	}

	[[gnu::always_inline]] inline T &GetForModify()
	{
		this->state_changed( this->component( 0 ) ); // Mark the offset of our XY SendProp as changed.
		this->state_changed( this->component( 2 ) ); // Mark the offset of our Z SendProp as changed.
		return this->m_Value;
	}

	[[gnu::always_inline]] inline const T &SetDirect( const T &val )
	{
		GetForModify() = val;
		return this->m_Value;
	}

	[[gnu::always_inline]] inline void SetX( float val ) { DetectChange( 0, val ); }
	[[gnu::always_inline]] inline void SetY( float val ) { DetectChange( 1, val ); }
	[[gnu::always_inline]] inline void SetZ( float val ) { DetectChange( 2, val ); }
	[[gnu::always_inline]] inline void Set( int i, float val ) { DetectChange( i, val ); }

	[[gnu::always_inline]] inline const T &operator+=( const T &val ) { return Set( this->m_Value + val ); }
	[[gnu::always_inline]] inline const T &operator-=( const T &val ) { return Set( this->m_Value - val ); }
	[[gnu::always_inline]] inline const T &operator*=( float val ) { return Set( this->m_Value * val ); }
	[[gnu::always_inline]] inline const T &operator/=( float val ) { return Set( this->m_Value / val ); }

private:
	[[gnu::always_inline]] inline void DetectChange( int nComponent, float in )
	{
		float *pVar = this->component( nComponent );
		if ( *pVar != in )
		{
			this->state_changed( this->component( 0 ) ); // Mark the offset of our XY SendProp as changed.
			this->state_changed( this->component( 2 ) ); // Mark the offset of our Z SendProp as changed.
			*pVar = in;
		}
	}
};

} // namespace ks::net
