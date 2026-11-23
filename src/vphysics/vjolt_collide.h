// SPDX-License-Identifier: MIT
// Copyright 2022 Joshua Ashton and Josh Dowell (Slartibarty)

//=================================================================================================
//
// CPhysCollide and friends!
//
//=================================================================================================

#pragma once

//-------------------------------------------------------------------------------------------------

// Dummy helper class to go back and forth.
// Does not and will not contain *any* data.
#include <Jolt/Jolt.h>
#include <Jolt/Physics/Collision/Shape/Shape.h>
#include <Jolt/Physics/Collision/Shape/ConvexShape.h>
import ks.core.types;
import ks.math.compressed_vector;
import ks.math.polyhedron;
import ks.math.vector;
import ks.platform;
import ks.tier1.interfaces;
#include "vphysics_interface.h"
import std;

class CPhysCollide
{
	~CPhysCollide() = delete;

public:
	JPH::Shape* ToShape()
	{
		return reinterpret_cast<JPH::Shape*>(this);
	}

	const JPH::Shape *ToShape() const
	{
		return reinterpret_cast< const JPH::Shape * >( this );
	}

	//-------------------------------------------------------------------------------------------------

	static CPhysCollide *FromShape( JPH::Shape *pCollide )
	{
		return reinterpret_cast< CPhysCollide * >( pCollide );
	}

	static const CPhysCollide *FromShape( const JPH::Shape *pCollide )
	{
		return reinterpret_cast< const CPhysCollide * >( pCollide );
	}
};

//-------------------------------------------------------------------------------------------------

// Dummy helper class to go back and forth.
// Does not and will not contain *any* data.
class CPhysConvex
{
	~CPhysConvex() = delete;

public:
	JPH::ConvexShape* ToConvexShape()
	{
		return reinterpret_cast< JPH::ConvexShape* >( this );
	}

	const JPH::ConvexShape *ToConvexShape() const
	{
		return reinterpret_cast< const JPH::ConvexShape * >( this );
	}

	//-------------------------------------------------------------------------------------------------

	static CPhysConvex *FromConvexShape( JPH::ConvexShape *pCollide )
	{
		return reinterpret_cast< CPhysConvex * >( pCollide );
	}

	static const CPhysConvex *FromConvexShape( const JPH::ConvexShape *pCollide )
	{
		return reinterpret_cast< const CPhysConvex * >( pCollide );
	}

	//-------------------------------------------------------------------------------------------------

	CPhysCollide *ToPhysCollide()
	{
		return reinterpret_cast< CPhysCollide * >( this );
	}
};

//-------------------------------------------------------------------------------------------------

class CPhysPolysoup
{
public:
	JPH::TriangleList Triangles;
};

//-------------------------------------------------------------------------------------------------


const JPH::Shape *CreateCOMOverrideShape( const JPH::Shape* pShape, JPH::Vec3Arg comOverride );
