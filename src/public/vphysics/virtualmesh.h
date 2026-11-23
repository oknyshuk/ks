#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

// NOTE: These are fixed length to make it easy to fill these out without memory allocation or storage
import std;
import ks.core.basetypes;
import ks.core.wchartypes;
import ks.math.compressed_vector;
import ks.math.vector;
import ks.platform;

const int MAX_VIRTUAL_TRIANGLES = 1024;
struct dphysdisp_t;

struct virtualmeshlist_t
{
	Vector			*pVerts;
	int				indexCount;
	int				triangleCount;
	int				vertexCount;
	int				surfacePropsIndex;
	byte			*pHull;
	unsigned short	indices[MAX_VIRTUAL_TRIANGLES*3];
};

struct virtualmeshtrianglelist_t
{
	int				triangleCount;
	unsigned short	triangleIndices[MAX_VIRTUAL_TRIANGLES*3];
};

class IVirtualMeshEvent
{
public:
	IVirtualMeshEvent( const IVirtualMeshEvent & ) = delete;
	IVirtualMeshEvent &operator=( const IVirtualMeshEvent & ) = delete;
	IVirtualMeshEvent();
	// Fill out the meshlist for this terrain patch
	void GetVirtualMesh( void *userData, virtualmeshlist_t *pList );
	// returns the bounds for the terrain patch
	void GetWorldspaceBounds( void *userData, Vector *pMins, Vector *pMaxs );
	// Query against the AABB tree to find the list of triangles for this patch in a sphere
	void GetTrianglesInSphere( void *userData, const Vector &center, float radius, virtualmeshtrianglelist_t *pList );
	void LevelInit( dphysdisp_t *pLump, int lumpSize );
	void LevelShutdown();

public:
	byte			*m_pDispHullData;
	std::vector< int > m_dispHullOffset;
};
struct virtualmeshparams_t
{
	IVirtualMeshEvent	*pMeshEventHandler;
	void				*userData;
	bool				buildOuterHull;
};
