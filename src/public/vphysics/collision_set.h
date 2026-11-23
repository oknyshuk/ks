#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

import std;
import ks.core.types;

// A set of collision rules
// NOTE: Defaults to all indices disabled
class IPhysicsCollisionSet
{
public:
	~IPhysicsCollisionSet() {}

	void EnableCollisions( int index0, int index1 )
	{
		m_Bits[ index0 ] |= 1u << index1;
		m_Bits[ index1 ] |= 1u << index0;
	}

	void DisableCollisions( int index0, int index1 )
	{
		m_Bits[ index0 ] &= ~( 1u << index1 );
		m_Bits[ index1 ] &= ~( 1u << index0 );
	}

	bool ShouldCollide( int index0, int index1 )
	{
		return !!( m_Bits[ index0 ] & ( 1u << index1 ) );
	}

private:
	std::array< uint32, 32 > m_Bits = {};
};
