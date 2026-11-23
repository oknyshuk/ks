#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2007 Valve Corporation

// Purpose: This file contains a little interface to deal with pooled vertex buffer allocations
// (which is used to allow multiple meshes to own sub-ranges within a single vertex buffer)

//-----------------------------------------------------------------------------
// Pooled VB allocator abstract base class
//-----------------------------------------------------------------------------
#include "materialsystem/imesh.h"
import ks.math.polyhedron;

class IPooledVBAllocator
{
public:
	IPooledVBAllocator( const IPooledVBAllocator & ) = delete;
	IPooledVBAllocator &operator=( const IPooledVBAllocator & ) = delete;

	IPooledVBAllocator();
	~IPooledVBAllocator();

	// Allocate the shared mesh (vertex buffer)
	bool			Init( VertexFormat_t format, int numVerts );
	// Free the shared mesh (after Deallocate is called for all sub-allocs)
	void			Clear();

	// Get the shared mesh (vertex buffer) from which sub-allocations are made
	IMesh			*GetSharedMesh();

	// Get a pointer to the start of the vertex buffer data
	void			*GetVertexBufferBase();
	int				GetNumVertsAllocated(); 

	// Allocate a sub-range of 'numVerts' from free space in the shared vertex buffer
	// (returns the byte offset from the start of the VB to the new allocation)
	int				Allocate( int numVerts );
	// Deallocate an existing allocation
	void			Deallocate( int offset, int numVerts );

public:

	// Assert/warn that the allocator is in a clear/empty state (returns false if not)
	bool					CheckIsClear( void );

	IMesh		*m_pMesh;				// The shared mesh (vertex buffer) from which sub-allocations are made
	void		*m_pVertexBufferBase;	// A pointer to the start of the vertex buffer data
	int			m_totalVerts;			// The number of verts in the shared vertex buffer
	int			m_vertexSize;			// The stride of the shared vertex buffer

	int			m_numAllocations;		// The number of extant allocations
	int			m_numVertsAllocated;	// The number of vertices in extant allocations
	int			m_nextFreeOffset;		// The offset to be returned by the next call to Allocate()
	// (incremented as a simple stack)
	bool		m_bStartedDeallocation;	// This is set when Deallocate() is called for the first time,
	// at which point Allocate() cannot be called again until all
	// extant allocations have been deallocated.
};
