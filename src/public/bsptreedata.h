#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

// Purpose: The BSP tree leaf data system

import ks.core.types;
import ks.math.compressed_vector;
import ks.math.vector;
import ks.platform;
import std;


//-----------------------------------------------------------------------------
// Forward declarations
//-----------------------------------------------------------------------------

struct Ray_t;


//-----------------------------------------------------------------------------
// BSP leaf queries (the engine's world tree). Enumerators are called with each
// leaf that passes the test; return true to continue enumerating, false to stop.
//-----------------------------------------------------------------------------

using SpatialLeafFn = std::function_ref< bool ( int leaf ) >;

class ISpatialQuery
{
public:
	// Returns the number of leaves
	int LeafCount() const;

	// Enumerates the leaves along a ray, box, etc.
	bool EnumerateLeavesAtPoint( const Vector& pt, SpatialLeafFn fn );
	bool EnumerateLeavesInBox( const Vector& mins, const Vector& maxs, SpatialLeafFn fn );
	bool EnumerateLeavesInSphere( const Vector& center, float radius, SpatialLeafFn fn );
	bool EnumerateLeavesAlongRay( Ray_t const& ray, SpatialLeafFn fn );
	bool EnumerateLeavesInSphereWithFlagSet( const Vector& center, float radius, SpatialLeafFn fn, int nFlagsCheck );
	int ListLeavesInBox( const Vector& mins, const Vector& maxs, unsigned short *pList, int listMax );

	// Used to determine which leaves passed in (specified by leafcount, pLeafs, and nLeafStride ) 
	// are within radius flRadius of vecCenter and have the flag set.
	// The result is placed in the pLeafsInSphere array, which specifies _indices_ into the original pLeafs array
	// The number of leaves found within the sphere is the return value.
	// The caller is expected to have allocated at least nLeafCount pLeafsInSphere to place the results into
	int ListLeavesInSphereWithFlagSet( int *pLeafsInSphere, const Vector& vecCenter, float flRadius, int nLeafCount, const uint16 *pLeafs, int nLeafStride = sizeof(uint16), int nFlagsCheck = 0xFFFFFFFF );
};
