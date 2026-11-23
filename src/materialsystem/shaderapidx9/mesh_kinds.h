// SPDX-License-Identifier: MIT
// Copyright (c) 2026 oknyshuk

#pragma once

// The closed sets of vertex buffers and index buffers of this shader API (a mesh is in both), over
// which IVertexBuffer, IIndexBuffer, IMesh (imesh_dispatch.h) and CMeshBase, CBaseMeshDX8
// (meshdx8.cpp) dispatch. The material system's queued classes come first, so their kinds are the
// ones it gives them (cmatqueuedmesh.h).

#include "meshdx8.h"
#include "../cmatqueuedmesh.h"
import std;
import ks.tier1.closed_set;

inline constexpr std::meta::info kVertexBuffers[] = {
	^^CMatQueuedMesh,
	^^CVertexBufferDx8,
	^^CMeshDX8,
	^^CDynamicMeshDX8,
	^^CTempMeshDX8,
};
using VertexBufferKinds = ks::closed_set< ^^IVertexBuffer, kVertexBuffers >;

inline constexpr std::meta::info kIndexBuffers[] = {
	^^CMatQueuedIndexBuffer,
	^^CMatQueuedMesh,
	^^CIndexBufferDx8,
	^^CMeshDX8,
	^^CDynamicMeshDX8,
	^^CTempMeshDX8,
};
using IndexBufferKinds = ks::closed_set< ^^IIndexBuffer, kIndexBuffers >;

static_assert( VertexBufferKinds::kind_of< CMatQueuedMesh > == QueuedVertexBufferKinds::kind_of< CMatQueuedMesh > );
static_assert( IndexBufferKinds::kind_of< CMatQueuedMesh > == QueuedIndexBufferKinds::kind_of< CMatQueuedMesh > );
static_assert( IndexBufferKinds::kind_of< CMatQueuedIndexBuffer > == QueuedIndexBufferKinds::kind_of< CMatQueuedIndexBuffer > );
