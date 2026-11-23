// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 2005 Valve Corporation

import std;


import ks.core.basetypes;
import ks.core.color;
import ks.core.dbg;
import ks.core.platform;
import ks.core.threadtools;
import ks.core.types;
import ks.core.vprof;
import ks.core.wchartypes;
import ks.math.compressed_vector;
import ks.math.lightdesc;
import ks.math.mathlib;
import ks.math.polyhedron;
import ks.math.vector;
import ks.math.vector4d;
import ks.math.vmatrix;
import ks.platform;
import ks.tier1.convar;
import ks.tier1.envelope;
import ks.tier1.exprevaluator;
import ks.tier1.functors;
import ks.tier1.iconvar;
import ks.tier1.interfaces;
import ks.tier1.memstack;
import ks.vstdlib.callqueue;
import ks.vstdlib.jobthread;

#include "tier2/tier2.h"
#include "bitmap/imageformat.h"
#include "bitmap/tgawriter.h"
#include "bitmap/tgaloader.h"
#include "datacache/idatacache.h"
#include "filesystem.h"
#include "pixelwriter.h"

#include "materialsystem_global.h"
#include "materialsystem/imaterialvar.h"
#include "materialsystem/imesh.h"
#include "materialsystem/IColorCorrection.h"

#include "imaterialinternal.h"
#include "imaterialsysteminternal.h"

#include "itextureinternal.h"


#include "cmatrendercontext.h"
#include "cmatqueuedmesh.h"
#include "cmaterialsystem.h" // @HACKHACK

ConVar mat_report_queue_status( "mat_report_queue_status", "0", FCVAR_MATERIAL_SYSTEM_THREAD );


//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------


//-----------------------------------------------------------------------------
// Used for caching off the memory pointers, and vertex/index data info for a
// CMatQueuedMesh.
//-----------------------------------------------------------------------------
class CCachedPerFrameMeshData : public ICachedPerFrameMeshData
{
public:
	CMatQueuedMesh::MST_MeshInfo_t m_meshInfo;

	CCachedPerFrameMeshData()
	{
		m_meshInfo.m_pMaterial = nullptr;
	}

	~CCachedPerFrameMeshData()
	{
	}
};

// ICachedPerFrameMeshData is only ever a CCachedPerFrameMeshData
void ICachedPerFrameMeshData::Free()
{
	delete static_cast<CCachedPerFrameMeshData *>( this );
}

//----------------------------------------------------------------------------
// Static members
//----------------------------------------------------------------------------
unsigned short CMatQueuedMesh::gm_ScratchIndexBuffer;


//----------------------------------------------------------------------------
// Constructor
//----------------------------------------------------------------------------
CMatQueuedMesh::CMatQueuedMesh( IMatRenderContext *pOwner, IMatRenderContext *pHardwareContext, bool bFlexMesh )
 :	IMesh( QueuedVertexBufferKinds::kind_of< CMatQueuedMesh >, QueuedIndexBufferKinds::kind_of< CMatQueuedMesh > ),
	m_pLateBoundMesh( &m_pMSTActualMesh ),
	m_pOwner( pOwner ), 
	m_pCallQueue( pOwner->GetCallQueueInternal() ),
	m_pHardwareContext( pHardwareContext ),
	m_pVertexData( nullptr ),
	m_pIndexData( nullptr ),
	m_nVerts( 0 ),
	m_nIndices( 0 ),
	m_VertexSize( 0 ),
	m_Type( MATERIAL_TRIANGLES ),
	m_pVertexOverride( nullptr ),
	m_pIndexOverride ( nullptr ),
	m_pMSTActualMesh( nullptr ),
	m_nMSTActualVertexOffsetInBytes( 0 ),
	m_VertexFormat( 0 ),
	m_bFlexMesh( bFlexMesh ),
	m_bCanSetAuxMeshes( false ),
	m_nFlags( 0 ),
	m_bExternalIB( false ),
	m_bExternalVB( false )
{
}


//----------------------------------------------------------------------------
//
// Methods that run in the material system thread
//
//----------------------------------------------------------------------------


//----------------------------------------------------------------------------
// Gets the external mesh + points it at the already-allocated data
//----------------------------------------------------------------------------
IMesh *CMatQueuedMesh::MST_SetupExternalMesh( const MST_MeshInfo_t &info )
{
	return nullptr;
}


//-----------------------------------------------------------------------------
// Copies queued vertex buffer data into the actual dynamic buffer
//-----------------------------------------------------------------------------
[[gnu::always_inline]] inline void CMatQueuedMesh::MST_CopyDynamicVB( const MeshDesc_t &desc, const uint8 *pVertexData, std::size_t nSizeInBytes )
{
	void *pDest;
	if ( desc.m_VertexSize_Position != 0 )
	{
		pDest = desc.m_pPosition;
	}
	else
	{
#define FindMin( desc, pCurrent, tag )	( ( desc.m_VertexSize_##tag != 0 ) ? std::min( (void *)(pCurrent), (void *)(desc.m_p##tag) )  : (void *)(pCurrent) )

		pDest = (void *)((byte *)~0);

		pDest = FindMin( desc, pDest, BoneWeight );
		pDest = FindMin( desc, pDest, BoneMatrixIndex );
		pDest = FindMin( desc, pDest, Normal );
		pDest = FindMin( desc, pDest, Color );
		pDest = FindMin( desc, pDest, Specular );
		pDest = FindMin( desc, pDest, TangentS );
		pDest = FindMin( desc, pDest, TangentT );
		pDest = FindMin( desc, pDest, Wrinkle );

		for ( int i = 0; i < VERTEX_MAX_TEXTURE_COORDINATES; i++ )
		{
			if ( desc.m_VertexSize_TexCoord[i] && desc.m_pTexCoord[i] < pDest )
			{
				pDest = desc.m_pTexCoord[i];
			}
		}

#undef FindMin
	}

	contract_assert( pDest );
	if ( pDest )
	{
		std::memcpy( (byte *)pDest, pVertexData, nSizeInBytes );
	}
}


//-----------------------------------------------------------------------------
// Copies queued index buffer data into the actual dynamic buffer
//-----------------------------------------------------------------------------
[[gnu::always_inline]] inline void CMatQueuedMesh::MST_CopyDynamicIB( const MeshDesc_t &desc, const uint16 *pIndexData, int nIndices )
{
	if ( !desc.m_nFirstVertex )
	{
		// AssertMsg(desc.m_pIndices & 0x03 == 0,"desc.m_pIndices is misaligned in CMatQueuedMesh::ExecuteDefferedBuild\n");
		std::memcpy( (byte *)desc.m_pIndices, (const byte *)pIndexData, nIndices * sizeof(*pIndexData) );
		return;
	}

	uint16 tempIndices[16];

	int i = 0;
	if ( (std::size_t)desc.m_pIndices % 4 == 2 )
	{
		desc.m_pIndices[i] = pIndexData[i] + desc.m_nFirstVertex;
		i++;
	}
	while ( i < nIndices )
	{
		int nToCopy = std::min<std::common_type_t<long unsigned int, int>>( std::size( tempIndices ), nIndices - i );
		for ( int j = 0; j < nToCopy; j++ )
		{
			tempIndices[j] = pIndexData[i+j] + desc.m_nFirstVertex;
		}
		std::memcpy( (byte *)(desc.m_pIndices + i), (byte *)tempIndices, nToCopy * sizeof(uint16)  );
		i += nToCopy;
	}
}


//-----------------------------------------------------------------------------
// Gets the actual dynamic buffer (if necessary), and copies queued data into it
//-----------------------------------------------------------------------------
IMesh *CMatQueuedMesh::MST_SetupDynamicMesh( const MST_MeshInfo_t &info, IMesh *pExternalMesh )
{
	IMesh *pVertexOverride = info.m_pVertexOverride;
	IMesh *pIndexOverride = info.m_pIndexOverride;

	int nVerticesToLock = info.m_nVertexCount;
	int nIndicesToLock = info.m_nIndexCount;

	// Gets the dynamic mesh
	IMesh *pDynamicMesh;
	if ( !m_bFlexMesh )
	{
		pDynamicMesh = m_pHardwareContext->GetDynamicMeshEx( info.m_VertexFormat, ( ( info.m_nFlags & MQM_BUFFERED ) != 0 ), pVertexOverride, pIndexOverride, info.m_pMaterial );
	}
	else
	{
		pDynamicMesh = m_pHardwareContext->GetFlexMesh();
	}

	// Copies the buffers into the actual dynamic mesh
	if ( !nVerticesToLock && !nIndicesToLock )
		return pDynamicMesh;

	// Primitive type doesn't get sent down until the draw call.  
	// Because we lock based upon the primitive type (whether we're points or instanced quads), we
	// don't have a valid primitive type for our dynamic mesh, so set it here.  This will get
	// redundantly set on the draw call.
	pDynamicMesh->SetPrimitiveType( info.m_nPrimitiveType );

	MeshDesc_t desc;
	pDynamicMesh->LockMesh( nVerticesToLock, nIndicesToLock, desc );
	m_nMSTActualVertexOffsetInBytes = desc.m_nFirstVertex * desc.m_ActualVertexSize;
	if ( nVerticesToLock && desc.m_ActualVertexSize ) // if !desc.m_ActualVertexSize, device lost
	{
		MST_CopyDynamicVB( desc, info.m_pVertexData, info.m_nVertexCount * info.m_nVertexSizeInBytes );
	}

	if ( nIndicesToLock && ( info.m_pIndexData != &gm_ScratchIndexBuffer ) && desc.m_nIndexSize )
	{
		MST_CopyDynamicIB( desc, info.m_pIndexData, info.m_nIndexCount );
	}

	pDynamicMesh->UnlockMesh( nVerticesToLock, nIndicesToLock, desc );
	return pDynamicMesh;
}


//-----------------------------------------------------------------------------
// Main entry point for setting up the dynamic buffers on the material thread
//-----------------------------------------------------------------------------
void CMatQueuedMesh::MST_BuildDynamicBuffers( const MST_MeshInfo_t &info )
{
	// Think about the 4 cases each for VB and IB:
	// 1) External, 2) Dynamic, 3) Override, 4) Empty
	// We identify them this way:
	//		if info.m_pVertex/IndexOverride, it's an override
	//		else if info.m_nVertex/IndexCount == 0 it's empty
	//		else if info.m_bExternalIB/VB, it's external
	//		else it's dynamic
	// In general, any time we encounter an external buffer, we always have to make one.
	// Any time we encounter a dynamic buffer, we have to make one.
	// The strange cases are 
	//	* one is ext, the other is dynamic. 
	//		In that case, we make both and pass the external as an override to the dynamic.
	//	* Both are overrides, or one is an override and the other is empty
	//		In that case, we make only a dynamic and use the override(s)
	//	* Both are empty
	//		This is an illegal case.

	// We need data at least *somewhere* for this to make sense.
	contract_assert( info.m_pVertexOverride || info.m_nVertexCount || info.m_pIndexOverride || info.m_nIndexCount );

	// First, see if we need any external buffers. Then see if we need
	// dynamic buffers also
	IMesh *pExternalMesh = MST_SetupExternalMesh( info );
	m_pMSTActualMesh = MST_SetupDynamicMesh( info, pExternalMesh );

	// At this point, we're done with the data. We can free it.
	if ( info.m_pVertexData && !info.m_bExternalVB )
	{
		m_pOwner->FreeVertices( info.m_pVertexData, info.m_nVertexCount, info.m_nVertexSizeInBytes );
	}
	if ( info.m_pIndexData && !info.m_bExternalIB && ( info.m_pIndexData != &gm_ScratchIndexBuffer ) )
	{
		m_pOwner->FreeIndices( (uint8*)info.m_pIndexData, info.m_nIndexCount, sizeof(uint16) );
	}

	if ( info.m_pMaterial )
	{
		info.m_pMaterial->DecrementReferenceCountImmediate();
	}
}


//-----------------------------------------------------------------------------
// Main entry point for calling draw
//-----------------------------------------------------------------------------
void CMatQueuedMesh::MST_Draw( const MST_DrawInfo_t &info )
{
	m_pMSTActualMesh->SetPrimitiveType( info.m_Type );
	m_pMSTActualMesh->Draw( info.m_nFirstIndex, info.m_nIndexCount );
}


//-----------------------------------------------------------------------------
// Main entry point for calling draw modulated
//-----------------------------------------------------------------------------
void CMatQueuedMesh::MST_DrawModulated( const MST_DrawModulatedInfo_t &info )
{
	m_pMSTActualMesh->SetPrimitiveType( info.m_Type );
	m_pMSTActualMesh->DrawModulated( info.m_vecDiffuseModulation, info.m_nFirstIndex, info.m_nIndexCount );
}


//-----------------------------------------------------------------------------
//
// Methods called by the main (client) thread
//
//-----------------------------------------------------------------------------
bool CMatQueuedMesh::OnGetDynamicMesh( VertexFormat_t vertexFormat, unsigned flags, IMesh* pVertexOverride, IMesh* pIndexOverride, IMaterial *pMaterial, int nHWSkinBoneCount )
{
	FreeBuffers();

	m_pVertexOverride = pVertexOverride;
	m_pIndexOverride = pIndexOverride;
	m_nFlags = flags;

	if ( !m_bFlexMesh )
	{
		if ( pVertexOverride )
		{
			m_VertexFormat = pVertexOverride->GetVertexFormat();
		}
		else
		{
			// Remove VERTEX_FORMAT_COMPRESSED from the material's format (dynamic meshes don't
			// support compression, and all materials should support uncompressed verts too)
			VertexFormat_t materialFormat = pMaterial->GetVertexFormat() & ~VERTEX_FORMAT_COMPRESSED;
			m_VertexFormat = ( vertexFormat != 0 ) ? vertexFormat : materialFormat;

			if ( vertexFormat != 0 )
			{
				int nVertexFormatBoneWeights = NumBoneWeights( vertexFormat );
				if ( nHWSkinBoneCount < nVertexFormatBoneWeights )
				{
					nHWSkinBoneCount = nVertexFormatBoneWeights;
				}
			}
			// Force the requested number of bone weights
			m_VertexFormat &= ~VERTEX_BONE_WEIGHT_MASK;
			m_VertexFormat |= VERTEX_BONEWEIGHT( nHWSkinBoneCount );
			if ( nHWSkinBoneCount > 0 )
			{
				m_VertexFormat |= VERTEX_BONE_INDEX;
			}
		}
	}
	else
	{
		m_VertexFormat = VERTEX_POSITION | VERTEX_NORMAL | VERTEX_FORMAT_USE_EXACT_FORMAT;
		if ( g_pMaterialSystemHardwareConfig->GetDXSupportLevel() >= 92 )
		{
			m_VertexFormat |= VERTEX_WRINKLE;
		}
	}

	m_VertexSize = g_pShaderAPI->VertexFormatSize( m_VertexFormat );
	return true;
}

int CMatQueuedMesh::VertexCount_Impl() const
{
	return m_VertexSize ? m_nVerts : 0;
}

int CMatQueuedMesh::IndexCount_Impl() const
{
	return m_nIndices;
}

void CMatQueuedMesh::SetPrimitiveType_Impl( MaterialPrimitiveType_t type )
{
	// NOTE: Have to just hold onto the type here. We might not actually
	// have our meshes set up in the material system thread at this point
	// because we don't know if it's an external or a dynamic mesh
	// until unlock.
	m_Type = type;
//		m_pCallQueue->QueueCall( m_pLateBoundMesh, &IMesh::SetPrimitiveType, type );
}

void CMatQueuedMesh::LockMesh_Impl( int numVerts, int numIndices, MeshDesc_t& desc, MeshBuffersAllocationSettings_t *pSettings )
{
	if ( m_pVertexOverride )
	{
		numVerts = 0;
	}
	if ( m_pIndexOverride )
	{
		numIndices = 0;
	}

	m_nVerts = numVerts;
	m_nIndices = numIndices;

	if( numVerts > 0 )
	{
		contract_assert( m_VertexSize );
		contract_assert( !m_pVertexData );
		m_pVertexData = (byte *)m_pOwner->AllocVertices( numVerts, m_VertexSize, &m_bExternalVB );
		contract_assert( (uintp)m_pVertexData % 16 == 0 );

		// Compute the vertex index..
		desc.m_nFirstVertex = 0;
		static_cast< VertexDesc_t* >( &desc )->m_nOffset = 0;
		// Set up the mesh descriptor
		g_pShaderAPI->ComputeVertexDescription( m_pVertexData, m_VertexFormat, desc );
	}
	else
	{
		m_bExternalVB = false;
		desc.m_nFirstVertex = 0;
		static_cast< VertexDesc_t* >( &desc )->m_nOffset = 0;
		// Set up the mesh descriptor
		g_pShaderAPI->ComputeVertexDescription( 0, 0, desc );
	}

	if ( m_Type != MATERIAL_POINTS && numIndices > 0 )
	{
		contract_assert( !m_pIndexData );
		m_pIndexData = (uint16*)m_pOwner->AllocIndices( numIndices, sizeof(uint16), &m_bExternalIB );
		desc.m_pIndices = m_pIndexData;
		desc.m_nIndexSize = 1;
		desc.m_nFirstIndex = 0;
		static_cast< IndexDesc_t* >( &desc )->m_nOffset = 0;
	}
	else
	{
		m_bExternalIB = false;
		desc.m_pIndices = &gm_ScratchIndexBuffer;
		desc.m_nIndexSize = 0;
		desc.m_nFirstIndex = 0;
		static_cast< IndexDesc_t* >( &desc )->m_nOffset = 0;
	}
}

void CMatQueuedMesh::UnlockMesh_Impl( int numVerts, int numIndices, MeshDesc_t& desc )
{
	if ( m_pVertexData && numVerts < m_nVerts )
	{
		m_pVertexData = m_pOwner->ReallocVertices( m_pVertexData, m_nVerts, numVerts, m_VertexSize, m_bExternalVB );
		m_nVerts = numVerts;
	}

	if ( m_pIndexData && numIndices < m_nIndices )
	{
		m_pIndexData = (uint16*)m_pOwner->ReallocIndices( (byte*)m_pIndexData, m_nIndices, numIndices, sizeof(uint16), m_bExternalIB );
		m_nIndices = numIndices;
	}

	// Once we've unlocked the mesh, fire it off to the materialsystem thread.
	// The rules of mesh locking is that once Lock() is called, there's no
	// guarantee that any of the previous mesh still exists. However, since
	// flex meshes + dynamic meshes are separate concepts, the *flex* mesh can
	// remain if the dynamic mesh is locked, hence the queued mat render context
	// maintains two queued meshes, one for the flex, one for normal.
	QueueBuild( );
}


//-----------------------------------------------------------------------------
// Queues the buffers up to be 
//-----------------------------------------------------------------------------
void CMatQueuedMesh::QueueBuild( )
{
	if ( !m_pVertexOverride && !m_nVerts && !m_pIndexOverride && !m_nIndices )
		return;

	MST_MeshInfo_t info;
	info.m_pMaterial = m_pOwner->GetCurrentMaterialInternal();
	info.m_nFlags = 0; //m_nFlags;

	info.m_pVertexData = m_pVertexData;
	info.m_nVertexCount = m_nVerts;
	info.m_VertexFormat = m_VertexFormat;
	info.m_nVertexSizeInBytes = m_VertexSize;
	info.m_pVertexOverride = m_pVertexOverride;
	info.m_bExternalVB = m_bExternalVB;

	info.m_pIndexData = m_pIndexData;
	info.m_nIndexCount = m_nIndices;
	info.m_bExternalIB = m_bExternalIB;
	info.m_pIndexOverride = m_pIndexOverride;
	info.m_nPrimitiveType = m_Type;
	contract_assert( info.m_pIndexData || ( m_nIndices == 0 ) );
					  
	if ( info.m_pMaterial )
	{
		info.m_pMaterial->IncrementReferenceCount();
	}

	m_pCallQueue->QueueCall( this, &CMatQueuedMesh::MST_BuildDynamicBuffers, info );
	m_bCanSetAuxMeshes = true;
}


//-----------------------------------------------------------------------------
// Associates flex/color meshes with the dynamic mesh.
//-----------------------------------------------------------------------------
void CMatQueuedMesh::SetColorMesh_Impl( IMesh *pColorMesh, int nVertexOffset )
{
	// This only works on the main dynamic mesh
	contract_assert( !m_bFlexMesh );

	// This cannot be called in between the call to GetDynamicMesh + UnlockMesh;
	// the late bound mesh is in an indeterminant state during that point
	contract_assert( m_bCanSetAuxMeshes );
	m_pCallQueue->QueueCall( m_pLateBoundMesh, &IMesh::SetColorMesh, pColorMesh, nVertexOffset );
}

void CMatQueuedMesh::SetFlexMesh_Impl( IMesh *pMesh, int nVertexOffset )
{
	// This only works on the main dynamic mesh
	contract_assert( !m_bFlexMesh );

	// This cannot be called in between the call to GetDynamicMesh + UnlockMesh;
	// the late bound mesh is in an indeterminant state during that point
	contract_assert( m_bCanSetAuxMeshes );
	m_pCallQueue->QueueCall( m_pLateBoundMesh, &IMesh::SetFlexMesh, pMesh, nVertexOffset );
}

void CMatQueuedMesh::DisableFlexMesh_Impl()
{
	// This only works on the color mesh
	contract_assert( !m_bFlexMesh );

	// This cannot be called in between the call to GetDynamicMesh + UnlockMesh;
	// the late bound mesh is in an indeterminant state during that point
	contract_assert( m_bCanSetAuxMeshes );
	m_pCallQueue->QueueCall( m_pLateBoundMesh, &IMesh::DisableFlexMesh );
}

void CMatQueuedMesh::Draw_Impl( int firstIndex, int numIndices )
{
	if ( ( !m_nVerts && !m_pVertexOverride ) && ( !m_nIndices && !m_pIndexOverride ) )
	{
		MarkAsDrawn();
		return;
	}

	if ( ( m_Type == MATERIAL_INSTANCED_QUADS ) || ( m_Type == MATERIAL_POINTS ) )
	{
		if ( !m_nVerts && !m_pVertexOverride )
		{
			MarkAsDrawn();
			return;
		}
	}

	MST_DrawInfo_t info;
	info.m_Type = m_Type;
	info.m_nFirstIndex = firstIndex;
	info.m_nIndexCount = numIndices;

	m_pCallQueue->QueueCall( this, &CMatQueuedMesh::MST_Draw, info );
}

void CMatQueuedMesh::DrawModulated_Impl( const Vector4D &vecDiffuseModulation, int firstIndex, int numIndices )
{
	if ( ( !m_nVerts && !m_pVertexOverride ) && ( !m_nIndices && !m_pIndexOverride ) )
	{
		MarkAsDrawn();
		return;
	}

	if ( ( m_Type == MATERIAL_INSTANCED_QUADS ) || ( m_Type == MATERIAL_POINTS ) )
	{
		if ( !m_nVerts && !m_pVertexOverride )
		{
			MarkAsDrawn();
			return;
		}
	}

	MST_DrawModulatedInfo_t info;
	info.m_Type = m_Type;
	info.m_vecDiffuseModulation = vecDiffuseModulation;
	info.m_nFirstIndex = firstIndex;
	info.m_nIndexCount = numIndices;

	m_pCallQueue->QueueCall( this, &CMatQueuedMesh::MST_DrawModulated, info );
}

ICachedPerFrameMeshData *CMatQueuedMesh::GetCachedPerFrameMeshData_Impl()
{
	// Short-circuit if we have no vertices
	if ( m_nVerts == 0 )
		return nullptr;

	CCachedPerFrameMeshData *pNewPerFrameData = new CCachedPerFrameMeshData();

	MST_MeshInfo_t &info = pNewPerFrameData->m_meshInfo;
	info.m_pMaterial = m_pOwner->GetCurrentMaterialInternal();
	info.m_nFlags = 0;

	info.m_pVertexData = m_pVertexData;
	info.m_nVertexCount = m_nVerts;
	info.m_VertexFormat = m_VertexFormat;
	info.m_nVertexSizeInBytes = m_VertexSize;
	info.m_pVertexOverride = m_pVertexOverride;
	info.m_bExternalVB = m_bExternalVB;

	info.m_pIndexData = m_pIndexData;
	info.m_nIndexCount = m_nIndices;
	info.m_bExternalIB = m_bExternalIB;
	info.m_pIndexOverride = m_pIndexOverride;
	info.m_nPrimitiveType = m_Type;
	contract_assert( info.m_pIndexData || ( m_nIndices == 0 ) );

	return pNewPerFrameData;
}

void CMatQueuedMesh::ReconstructFromCachedPerFrameMeshData_Impl( ICachedPerFrameMeshData *pData )
{
	CCachedPerFrameMeshData *pCachedData = (CCachedPerFrameMeshData*)pData;

	m_pVertexData = pCachedData->m_meshInfo.m_pVertexData;
	m_nVerts = pCachedData->m_meshInfo.m_nVertexCount;
	m_VertexFormat = pCachedData->m_meshInfo.m_VertexFormat;
	m_pVertexOverride = pCachedData->m_meshInfo.m_pVertexOverride;
	m_bExternalVB = pCachedData->m_meshInfo.m_bExternalVB;

	m_pIndexData = pCachedData->m_meshInfo.m_pIndexData;
	m_nIndices = pCachedData->m_meshInfo.m_nIndexCount;
	m_bExternalIB = pCachedData->m_meshInfo.m_bExternalIB;
	m_pIndexOverride = pCachedData->m_meshInfo.m_pIndexOverride;
	m_Type = pCachedData->m_meshInfo.m_nPrimitiveType;

	if( pCachedData->m_meshInfo.m_pVertexOverride || pCachedData->m_meshInfo.m_nVertexCount || pCachedData->m_meshInfo.m_pIndexOverride || pCachedData->m_meshInfo.m_nIndexCount )
	{
		if ( pCachedData->m_meshInfo.m_pMaterial )
		{
			pCachedData->m_meshInfo.m_pMaterial->IncrementReferenceCount();
		}

		m_pCallQueue->QueueCall( this, &CMatQueuedMesh::MST_BuildDynamicBuffers, pCachedData->m_meshInfo );
		m_bCanSetAuxMeshes = true;
	}
}

void CMatQueuedMesh::MarkAsDrawn_Impl()
{
	if ( m_bCanSetAuxMeshes )
	{
		m_pCallQueue->QueueCall( m_pLateBoundMesh, &IMesh::MarkAsDrawn );
	}
	FreeBuffers();
}

void CMatQueuedMesh::FreeBuffers()
{
	if ( m_pIndexData && ( m_pIndexData != &gm_ScratchIndexBuffer ) )
	{
		m_pOwner->FreeIndices( (byte*)m_pIndexData, m_nIndices, sizeof(uint16) );
	}
	m_nIndices = 0;
	m_pIndexData = nullptr;

	if ( m_pVertexData )
	{
		m_pOwner->FreeVertices( m_pVertexData, m_nVerts, m_VertexSize );
	}

	m_nVerts = 0;
	m_VertexFormat = 0;
	m_VertexSize = 0;
	m_pVertexData = nullptr;
	m_bCanSetAuxMeshes = false;
	m_nFlags = 0;
	m_bExternalIB = false;
	m_bExternalVB = false;
}

VertexFormat_t CMatQueuedMesh::GetVertexFormat_Impl() const
{
	return m_VertexFormat;
}


//-----------------------------------------------------------------------------
// Queued index buffer
//-----------------------------------------------------------------------------
//----------------------------------------------------------------------------
// Constructor, destructor
//----------------------------------------------------------------------------
CMatQueuedIndexBuffer::CMatQueuedIndexBuffer( IMatRenderContext *pOwner, IMatRenderContext *pHardwareContext ) :
	IIndexBuffer( QueuedIndexBufferKinds::kind_of< CMatQueuedIndexBuffer > ),
	m_pOwner( pOwner ), 
	m_pCallQueue( pOwner->GetCallQueueInternal() ),
	m_pHardwareContext( pHardwareContext ),
	m_pIndexData( nullptr ),
	m_nIndices( 0 ),
	m_nIndexFormat( MATERIAL_INDEX_FORMAT_UNKNOWN ),
	m_nRTStartIndex( -1 ),
	m_pRTDynamicIndexBuffer( 0 ),
	m_bExternalIB( false )
{
}

CMatQueuedIndexBuffer::~CMatQueuedIndexBuffer()
{
	if ( m_pIndexData )
	{
		FreeIndexData( m_nIndices, m_nIndexFormat, m_pIndexData );
		m_pIndexData = nullptr;
		m_nIndices = 0;
	}
}

const void *CMatQueuedIndexBuffer::GetIndexData() const
{ 
	return m_pIndexData; 
}

int CMatQueuedIndexBuffer::IndexCount_Impl() const
{
	return m_nIndices;
}

MaterialIndexFormat_t CMatQueuedIndexBuffer::IndexFormat_Impl() const
{
	return m_nIndexFormat;
}

bool CMatQueuedIndexBuffer::IsDynamic_Impl() const
{
	// Queued index buffers are only interesting for dynamic index buffers
	// static ones need not use this
	return true;
}

void CMatQueuedIndexBuffer::IndexBeginCastBuffer_Impl( MaterialIndexFormat_t format )
{
	// Recasting this buffer has the effect of causing us to not need this index data any more
	ReleaseBuffer();
	m_nIndexFormat = format;
}

void CMatQueuedIndexBuffer::EndCastBuffer_Impl()
{
	ReleaseBuffer();
	m_nIndexFormat = MATERIAL_INDEX_FORMAT_UNKNOWN;
}

// Returns the number of indices that can still be written into the buffer
int CMatQueuedIndexBuffer::GetRoomRemaining_Impl() const
{
	return m_pOwner->GetMaxIndicesToRender() - m_nIndices;
}

int CMatQueuedIndexBuffer::RT_GetIndexStart() const
{
	return m_nRTStartIndex;
}

IIndexBuffer* CMatQueuedIndexBuffer::RT_GetDynamicIndexBuffer()
{
	return m_pRTDynamicIndexBuffer;
}


void CMatQueuedIndexBuffer::FreeIndexData( int nIndexCount, MaterialIndexFormat_t fmt, void *pIndexData )
{
	if ( pIndexData )
	{
		contract_assert( fmt != MATERIAL_INDEX_FORMAT_UNKNOWN );
		int nIndexSize = ( fmt == MATERIAL_INDEX_FORMAT_16BIT ) ? sizeof(uint16) : sizeof(uint32);
		m_pOwner->FreeIndices( (byte*)pIndexData, nIndexCount, nIndexSize );
	}
}

void CMatQueuedIndexBuffer::RT_CopyIndexData( int nIndexCount, MaterialIndexFormat_t fmt, void *pIndexData, bool bIsExternal )
{

	IndexDesc_t desc;
	contract_assert( !m_pRTDynamicIndexBuffer );
	m_pRTDynamicIndexBuffer = m_pHardwareContext->GetDynamicIndexBuffer();
	if ( !m_pRTDynamicIndexBuffer->Lock( nIndexCount, false, desc ) )
	{
		m_pRTDynamicIndexBuffer = nullptr;
		m_nRTStartIndex = -1;
		return;
	}

	int nIndexSize = sizeof( uint16 ) * desc.m_nIndexSize;
	m_nRTStartIndex = desc.m_nOffset / nIndexSize;
	if ( pIndexData && desc.m_nIndexSize )
	{
		std::memcpy( (byte *)desc.m_pIndices, (byte *)pIndexData, nIndexCount * nIndexSize );
	}
	m_pRTDynamicIndexBuffer->Unlock( nIndexCount, desc );
}

void CMatQueuedIndexBuffer::RT_FreeIndexData( int nIndexCount, MaterialIndexFormat_t fmt, void *pIndexData )
{
	FreeIndexData( nIndexCount, fmt, pIndexData );
	m_pRTDynamicIndexBuffer = nullptr;
	m_nRTStartIndex = -1;
}

void CMatQueuedIndexBuffer::ReleaseBuffer()
{
	if ( m_pIndexData )
	{
		m_pCallQueue->QueueCall( this, &CMatQueuedIndexBuffer::RT_FreeIndexData, m_nIndices, m_nIndexFormat, m_pIndexData );
		m_pIndexData = 0;
		m_nIndices = 0;
		m_bExternalIB = false;
	}
}

bool CMatQueuedIndexBuffer::IndexLock_Impl( int nMaxIndexCount, bool bAppend, IndexDesc_t &desc )
{
	// Locking this buffer has the effect of causing us to not need this index data any more
	ReleaseBuffer();

	// Append mode is not supported. We need to kill it altogether.
	if ( bAppend )
		return false;

	m_nIndices = nMaxIndexCount;
	int nIndexSize = ( m_nIndexFormat == MATERIAL_INDEX_FORMAT_16BIT ) ? sizeof(uint16) : sizeof(uint32);
	m_pIndexData = m_pOwner->AllocIndices( nMaxIndexCount, nIndexSize, &m_bExternalIB );
	desc.m_pIndices = (uint16*)m_pIndexData;
	desc.m_nIndexSize = nIndexSize >> 1;
	desc.m_nFirstIndex = 0;
	desc.m_nOffset = 0;
	return ( m_pIndexData != 0 );
}

void CMatQueuedIndexBuffer::IndexUnlock_Impl( int nWrittenIndexCount, IndexDesc_t &desc )
{
	if ( m_pIndexData && nWrittenIndexCount < m_nIndices )
	{
		m_pIndexData = m_pOwner->ReallocIndices( (byte*)m_pIndexData, m_nIndices, nWrittenIndexCount, desc.m_nIndexSize * sizeof(uint16), m_bExternalIB );
	}
	m_nIndices = nWrittenIndexCount;

	// Unlocking this buffer has the effect of queuing a call to 
	// write these indices into the dynamic indexbuffer, caching off the
	// base index it was written into
	if ( m_pIndexData )
	{
		m_pCallQueue->QueueCall( this, &CMatQueuedIndexBuffer::RT_CopyIndexData, m_nIndices, m_nIndexFormat, m_pIndexData, m_bExternalIB );
	}
}

void CMatQueuedIndexBuffer::IndexModifyBegin_Impl( bool bReadOnly, int nFirstIndex, int nIndexCount, IndexDesc_t& desc )
{
	CannotSupport();
}

void CMatQueuedIndexBuffer::IndexModifyEnd_Impl( IndexDesc_t& desc )
{
	CannotSupport();
}

void CMatQueuedIndexBuffer::IndexSpew_Impl( int nIndexCount, const IndexDesc_t &desc  )
{
}

void CMatQueuedIndexBuffer::IndexValidateData_Impl( int nIndexCount, const IndexDesc_t &desc )
{
}



//-----------------------------------------------------------------------------
//
// MatQueuedRenderContext starts here
//
//-----------------------------------------------------------------------------

void AllocateScratchRSXMemory()
{
}

void IMatRenderContext::Init( CMaterialSystem *pMaterialSystem, IMatRenderContext *pHardwareContext )
{
	Init();

	m_pMaterialSystem = pMaterialSystem;
	m_pHardwareContext = pHardwareContext;

	m_pQueuedMesh = new CMatQueuedMesh( this, pHardwareContext, false );
	m_pQueuedFlexMesh = new CMatQueuedMesh( this, pHardwareContext, true );
	m_pQueuedIndexBuffer = new CMatQueuedIndexBuffer( this, pHardwareContext );


	unsigned int vertSize	= 16 * 1024 * 1024;
	unsigned int indSize	= 16 * 1024 * 1024;

	m_Vertices.Init( "IMatRenderContext::m_Vertices", vertSize, 128 * 1024 );
	m_Indices.Init( "IMatRenderContext::m_Indices",  indSize, 128 * 1024 );
}


//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------



//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------



//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
void IMatRenderContext::CycleDynamicBuffers()
{

}

void IMatRenderContext::BeginQueue( IMatRenderContext *pInitialState )
{
	if ( !pInitialState )
	{
		pInitialState = m_pHardwareContext;
	}

	CycleDynamicBuffers();

	InitializeFrom( static_cast<IMatRenderContext *>( pInitialState ) );
	g_pShaderAPI->GetBackBufferDimensions( m_WidthBackBuffer, m_HeightBackBuffer );
	m_FogMode = pInitialState->GetFogMode();
	m_nBoneCount = pInitialState->GetCurrentNumBones();
	pInitialState->GetFogDistances( &m_flFogStart, &m_flFogEnd, &m_flFogZ );
}


//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
void IMatRenderContext::EndQueue( bool bCallQueued )
{
	if ( bCallQueued )
	{
		CallQueued();
	}
	int i;

	if ( m_pCurrentMaterial )
	{
		m_pCurrentMaterial = nullptr;
	}

	if ( m_pUserDefinedLightmap )
	{
		m_pUserDefinedLightmap = nullptr;
	}

	if ( m_pLocalCubemapTexture )
	{
		m_pLocalCubemapTexture = nullptr;
	}

	for ( i = 0; i < MAX_FB_TEXTURES; i++ )
	{
		if ( m_pCurrentFrameBufferCopyTexture[i] )
		{
			m_pCurrentFrameBufferCopyTexture[i] = nullptr;
		}
	}

	for ( i = 0; i < std::ssize( m_RenderTargetStack ); i++ )
	{
		for ( int j = 0; j < MAX_RENDER_TARGETS; j++ )
		{
			if ( m_RenderTargetStack[i].m_pRenderTargets[j] )
			{
				m_RenderTargetStack[i].m_pRenderTargets[j] = nullptr;
			}
		}
	}

	m_RenderTargetStack.clear();

	m_ScissorRectStack.clear();
}





//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------


//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------


//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
void IMatRenderContext::CallQueued( bool bTermAfterCall )
{
	if ( mat_report_queue_status.GetBool() )
	{
		Msg( "%d calls queued for %d bytes in parameters and overhead, %d bytes verts, %d bytes indices, %d bytes other\n", 
			m_queue.Count(), (int)m_queue.GetMemoryUsed(), Vertices().GetUsed(), Indices().GetUsed(), RenderDataSizeUsed() );
	}

	m_queue.CallQueued();


	m_Vertices.FreeAll( false );
	m_Indices.FreeAll( false );

	if ( bTermAfterCall )
	{
		Shutdown();
	}
}

//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
void IMatRenderContext::FlushQueued()
{
	m_queue.Flush();
}

//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
ICallQueue * IMatRenderContext::GetCallQueue()
{
	if ( IsQueued() )
	{
		return &m_queue;
	}
	return nullptr;
}

//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------


//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------


//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------


//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
void IMatRenderContext::SetLights( int nCount, const LightDesc_t *pLights )
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, &IMatRenderContext::SetLights, nCount, m_queue.CopyArray( pLights, nCount ) );
	(g_pShaderAPI)->SetLights( nCount, pLights );
}

void IMatRenderContext::SetLightingState( const MaterialLightingState_t &state )
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, &IMatRenderContext::SetLightingState, RefToVal( state ) );
	(g_pShaderAPI)->SetLightingState( state );
}

//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
void IMatRenderContext::SetLightingOrigin( Vector vLightingOrigin )
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, &IMatRenderContext::SetLightingOrigin, vLightingOrigin );
	(g_pShaderAPI)->SetLightingOrigin( vLightingOrigin );
}

//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
void IMatRenderContext::SetAmbientLightCube( LightCube_t cube )
{
	if ( IsQueued() )
	{
		// FIXME: does compiler do the right thing, is envelope needed?
		m_queue.QueueCall( m_pHardwareContext, &IMatRenderContext::SetAmbientLightCube, m_queue.CopyArray( &cube[0], 6 ) );
		return;
	}
	(g_pShaderAPI)->SetAmbientLightCube( cube );
}

//-----------------------------------------------------------------------------
// Bone count
//-----------------------------------------------------------------------------
void IMatRenderContext::SetNumBoneWeights( int nBoneCount )
{
	if ( IsQueued() )
	{
		m_nBoneCount = nBoneCount;
		m_queue.QueueCall( m_pHardwareContext, &IMatRenderContext::SetNumBoneWeights, nBoneCount );
		return;
	}
	(g_pShaderAPI)->SetNumBoneWeights( nBoneCount );
}

int IMatRenderContext::GetCurrentNumBones() const
{
	if ( IsQueued() )
	{
		return m_nBoneCount;
	}
	return g_pShaderAPI->GetCurrentNumBones();
}


//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
void IMatRenderContext::FogMode( MaterialFogMode_t fogMode )
{
	if ( IsQueued() )
	{
		m_FogMode = fogMode;
		m_queue.QueueCall( m_pHardwareContext, &IMatRenderContext::FogMode, fogMode );
		return;
	}
	g_pShaderAPI->SceneFogMode( fogMode );
}

void IMatRenderContext::FogStart( float fStart )
{
	if ( IsQueued() )
	{
		m_flFogStart = fStart;
		m_queue.QueueCall( m_pHardwareContext, &IMatRenderContext::FogStart, fStart );
		return;
	}
	(g_pShaderAPI)->FogStart( fStart );
}

void IMatRenderContext::FogEnd( float fEnd )
{
	if ( IsQueued() )
	{
		m_flFogEnd = fEnd;
		m_queue.QueueCall( m_pHardwareContext, &IMatRenderContext::FogEnd, fEnd );
		return;
	}
	(g_pShaderAPI)->FogEnd( fEnd );
}

void IMatRenderContext::FogMaxDensity( float flMaxDensity )
{
	if ( IsQueued() )
	{
		m_flFogMaxDensity = flMaxDensity;
		m_queue.QueueCall( m_pHardwareContext, &IMatRenderContext::FogMaxDensity, flMaxDensity );
		return;
	}
	g_pShaderAPI->FogMaxDensity( flMaxDensity );
}

void IMatRenderContext::SetFogZ( float fogZ )
{
	if ( IsQueued() )
	{
		m_flFogZ = fogZ;
		m_queue.QueueCall( m_pHardwareContext, &IMatRenderContext::SetFogZ, fogZ );
		return;
	}
	(g_pShaderAPI)->SetFogZ( fogZ );
}

MaterialFogMode_t IMatRenderContext::GetFogMode()
{
	if ( IsQueued() )
	{
		return m_FogMode;
	}
	return g_pShaderAPI->GetSceneFogMode();
}





void IMatRenderContext::FogColor3ub( unsigned char r, unsigned char g, unsigned char b )
{
	if ( IsQueued() )
	{
		m_FogColor.r = r;
		m_FogColor.g = g;
		m_FogColor.b = b;
		m_queue.QueueCall( m_pHardwareContext, &IMatRenderContext::FogColor3ub, r, g, b );
		return;
	}
	g_pShaderAPI->SceneFogColor3ub( r, g, b );
}

void IMatRenderContext::FogColor3ubv( unsigned char const* rgb )
{
	if ( IsQueued() )
	{
		FogColor3ub( rgb[0], rgb[1], rgb[2] );
		return;
	}
	g_pShaderAPI->SceneFogColor3ub( rgb[0], rgb[1], rgb[2] );
}

void IMatRenderContext::GetFogColor( unsigned char *rgb )
{
	if ( IsQueued() )
	{
		rgb[0] = m_FogColor.r;
		rgb[1] = m_FogColor.g;
		rgb[2] = m_FogColor.b;
		return;
	}
	g_pShaderAPI->GetSceneFogColor( rgb );
}

void IMatRenderContext::GetFogDistances( float *fStart, float *fEnd, float *fFogZ )
{
	if ( IsQueued() )
	{
		if( fStart )
			*fStart = m_flFogStart;

		if( fEnd )
			*fEnd = m_flFogEnd;

		if( fFogZ )
			*fFogZ = m_flFogZ;
		return;
	}
	(g_pShaderAPI)->GetFogDistances( fStart, fEnd, fFogZ );
}


//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------


//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
void IMatRenderContext::SyncToken( const char *pToken )
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, &IMatRenderContext::SyncToken, m_queue.Copy( pToken ) );
	if ( g_pShaderAPI )
	{
		g_pShaderAPI->SyncToken( pToken );
	}
}


//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
IIndexBuffer* IMatRenderContext::GetDynamicIndexBuffer()
{
	if ( IsQueued() )
	{
		return m_pQueuedIndexBuffer;
	}
	return (g_pShaderDevice)->GetDynamicIndexBuffer();
}


//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------





//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
int IMatRenderContext::GetMaxVerticesToRender( IMaterial *pMaterial )
{
	if ( IsQueued() )
	{
		pMaterial = ((IMaterial *)pMaterial); //always work with the real time version of materials internally.

		// Be conservative, assume no compression (in here, we don't know if the caller will used a compressed VB or not)
		// FIXME: allow the caller to specify which compression type should be used to compute size from the vertex format
		//        (this can vary between multiple VBs/Meshes using the same material)
		VertexFormat_t materialFormat = pMaterial->GetVertexFormat() & ~VERTEX_FORMAT_COMPRESSED;
		int nVertexFormatSize = g_pShaderAPI->VertexFormatSize( materialFormat );
		if ( nVertexFormatSize == 0 )
		{
			Warning( "bad vertex size for material %s\n", pMaterial->GetName() );
			return 65535;
		}

		int nDynamicVBSize = g_pShaderAPI->GetCurrentDynamicVBSize();
		int maxVerts = nDynamicVBSize / nVertexFormatSize;
		if ( maxVerts > 65535 )
		{
			maxVerts = 65535;
		}
		return maxVerts;
	}
	return (g_pShaderAPI)->GetMaxVerticesToRender( pMaterial );
}

int IMatRenderContext::GetMaxIndicesToRender()
{
	if ( IsQueued() )
	{
		return INDEX_BUFFER_SIZE;
	}
	return (g_pShaderAPI)->GetMaxIndicesToRender();
}


//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
void IMatRenderContext::GetMaxToRender( IMesh *pMesh, bool bMaxUntilFlush, int *pMaxVerts, int *pMaxIndices )
{
	if ( IsQueued() )
	{
		contract_assert( !bMaxUntilFlush );

		int nDynamicVBSize = g_pShaderAPI->GetCurrentDynamicVBSize();
		int nDynamicIBSize = INDEX_BUFFER_SIZE * sizeof(uint16);

		*pMaxVerts = nDynamicVBSize / m_pQueuedMesh->GetVertexSize();
		if ( *pMaxVerts > 65535 )
		{
			*pMaxVerts = 65535;
		}
		*pMaxIndices = nDynamicIBSize / sizeof(uint16);
		return;
	}
	(g_pShaderAPI)->GetMaxToRender( pMesh, bMaxUntilFlush, pMaxVerts, pMaxIndices );
}

//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
IMesh * IMatRenderContext::GetFlexMesh()
{
	if ( IsQueued() )
	{
		m_pQueuedFlexMesh->OnGetDynamicMesh( 0, 0, nullptr, nullptr, nullptr, 0 );
		return m_pQueuedFlexMesh;
	}
	return (g_pShaderAPI)->GetFlexMesh();
}


//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------





//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
void IMatRenderContext::SetFlashlightState( const FlashlightState_t &state, const VMatrix &worldToTexture )
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, &IMatRenderContext::SetFlashlightState, RefToVal( state ), RefToVal( worldToTexture ) );
	SetFlashlightStateEx( state, worldToTexture, nullptr );
}

//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------


//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
void IMatRenderContext::UserClipTransform( const VMatrix &m )
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, &IMatRenderContext::UserClipTransform, RefToVal( m ) );
	(g_pShaderAPI)->UserClipTransform( m );
}

//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
void IMatRenderContext::GetWindowSize( int &width, int &height ) const
{
	if ( IsQueued() )
	{
		width = m_WidthBackBuffer;
		height = m_HeightBackBuffer;
		return;
	}
	(g_pShaderDevice)->GetWindowSize( width, height );
}

//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------

//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
void IMatRenderContext::LoadBoneMatrix( int boneIndex, const matrix3x4_t& matrix )
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, &IMatRenderContext::LoadBoneMatrix, boneIndex, RefToVal( matrix ) );
	g_pShaderAPI->LoadBoneMatrix( boneIndex, matrix.Base() );
}

//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------


//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------



//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------


//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------


//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------



void IMatRenderContext::DeferredDrawPrimList( IMesh *pMesh, CPrimList *pLists, int nLists )
{
	contract_assert( pMesh != m_pQueuedMesh );
	pMesh->Draw( pLists, nLists );
}


//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
void IMatRenderContext::DeferredSetFlexMesh( IMesh *pStaticMesh, int nVertexOffsetInBytes )
{
	pStaticMesh->SetFlexMesh( m_pQueuedFlexMesh->MST_GetActualMesh(), m_pQueuedFlexMesh->MST_GetActualVertexOffsetInBytes() );
}

bool IMatRenderContext::OnSetFlexMesh( IMesh *pStaticMesh, IMesh *pMesh, int nVertexOffsetInBytes )
{
	if ( IsQueued() )
	{
		contract_assert( pMesh == m_pQueuedFlexMesh || !pMesh );
		if ( pMesh )
		{
			m_queue.QueueCall( this, &IMatRenderContext::DeferredSetFlexMesh, pStaticMesh, nVertexOffsetInBytes );
		}
		else
		{
			m_queue.QueueCall( pStaticMesh, &IMesh::SetFlexMesh, (IMesh *)nullptr, 0 );
		}
		return false;
	}
	return true;
}

//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
bool IMatRenderContext::OnSetColorMesh( IMesh *pStaticMesh, IMesh *pMesh, int nVertexOffsetInBytes )
{
	if ( IsQueued() )
	{
		contract_assert( pStaticMesh != m_pQueuedMesh && pStaticMesh != m_pQueuedFlexMesh );
		m_queue.QueueCall( pStaticMesh, &IMesh::SetColorMesh, pMesh, nVertexOffsetInBytes );
		return false;
	}
	return true;
}

//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
bool IMatRenderContext::OnSetPrimitiveType( IMesh *pMesh, MaterialPrimitiveType_t type )
{
	if ( IsQueued() )
	{
		contract_assert( pMesh != m_pQueuedMesh && pMesh != m_pQueuedFlexMesh );
		m_queue.QueueCall( pMesh, &IMesh::SetPrimitiveType, type );
		return false;
	}
	return true;
}


//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
void IMatRenderContext::QueueMatrixSync()
{
	void (IMatRenderContext::*pfnLoadMatrix)( const VMatrix & ) = &IMatRenderContext::LoadMatrix; // need assignment to disambiguate overloaded function
	m_queue.QueueCall( m_pHardwareContext, pfnLoadMatrix, RefToVal( AccessCurrentMatrix() ) );
}











































void IMatRenderContext::DeferredBeginBatch()
{
	m_pHardwareContext->BeginBatch( m_pQueuedMesh->MST_DetachActualMesh() );
}


//-----------------------------------------------------------------------------
// Memory allocation calls for queued mesh, et. al.
//-----------------------------------------------------------------------------
byte * IMatRenderContext::AllocVertices( int nVerts, int nVertexSize, bool *pExternalVB )
{
	std::size_t nSizeInBytes = nVerts * nVertexSize;
	byte *pMemory = ( byte * )Vertices().Alloc( nSizeInBytes, false );

	*pExternalVB = false;

	contract_assert( pMemory );
	return pMemory;
}

byte * IMatRenderContext::AllocIndices( int nIndices, int nIndexSize, bool *pExternalIB )
{
	std::size_t nSizeInBytes = nIndices * nIndexSize;
	byte *pMemory = ( byte * )Indices().Alloc( nSizeInBytes, false );

	*pExternalIB = false;

	contract_assert( pMemory );
	return pMemory;
}

byte * IMatRenderContext::ReallocVertices( byte *pVerts, int nVertsOld, int nVertsNew, int nVertexSize, bool bExternalMemory )
{
	contract_assert( nVertsNew <= nVertsOld );

	if ( nVertsNew < nVertsOld )
	{
		unsigned nBytes = ( ( nVertsOld - nVertsNew ) * nVertexSize );
		CMemoryStack &stack = Vertices();
		stack.FreeToAllocPoint( stack.GetCurrentAllocPoint() - nBytes, false ); // memstacks 128 bit aligned
	}
	return pVerts;
}

byte * IMatRenderContext::ReallocIndices( byte *pIndices, int nIndicesOld, int nIndicesNew, int nIndexSize, bool bExternalMemory )
{
	contract_assert( nIndicesNew <= nIndicesOld );
	if ( nIndicesNew < nIndicesOld )
	{
		unsigned nBytes = ( ( nIndicesOld - nIndicesNew ) * nIndexSize );
		CMemoryStack &stack = Indices();
		stack.FreeToAllocPoint( stack.GetCurrentAllocPoint() - nBytes, false ); // memstacks 128 bit aligned
	}
	return pIndices;
}

void IMatRenderContext::FreeVertices( byte *pVerts, int nVerts, int nVertexSize )
{
	// free at end of call dispatch
}

void IMatRenderContext::FreeIndices( byte *pIndices, int nIndices, int nIndexSize )
{
	// free at end of call dispatch
}


//------------------------------------------------------------------------------
// Called from rendering thread, fixes up dynamic buffers
//------------------------------------------------------------------------------
void IMatRenderContext::DeferredDrawInstances( int nInstanceCount, const MeshInstanceData_t *pConstInstance )
{
	MeshInstanceData_t *pInstance = const_cast<MeshInstanceData_t*>( pConstInstance );

	// Adjust the instances pointing to the dynamic index buffer
	IIndexBuffer *pDynamicIndexBuffer = m_pQueuedIndexBuffer->RT_GetDynamicIndexBuffer();
	int nStartIndex = m_pQueuedIndexBuffer->RT_GetIndexStart();
	if ( ( nStartIndex < 0 ) || !pDynamicIndexBuffer )
		return;

	for ( int i = 0; i < nInstanceCount; ++i )
	{
		MeshInstanceData_t &instance = pInstance[i];

		// FIXME: Make dynamic vertex buffers work!
		contract_assert( !instance.m_pVertexBuffer->IsDynamic() );
		if ( !instance.m_pIndexBuffer->IsDynamic() )
			continue;

		instance.m_pIndexBuffer = pDynamicIndexBuffer;
		instance.m_nIndexOffset += nStartIndex;
	}

	m_pHardwareContext->DrawInstances( nInstanceCount, pConstInstance );
}


//------------------------------------------------------------------------------
// Draws instances with different meshes
//------------------------------------------------------------------------------
void IMatRenderContext::DrawInstances( int nInstanceCount, const MeshInstanceData_t *pInstance )
{
	if ( IsQueued() )
	{
		CMatRenderData< MeshInstanceData_t > renderData( this );
		if ( !IsRenderData( pInstance ) )
		{
			renderData.Lock( nInstanceCount );
			std::memcpy( renderData.Base(), pInstance, nInstanceCount * sizeof(MeshInstanceData_t) );
			pInstance = renderData.Base();
		}

	#ifdef _DEBUG
		for ( int i = 0; i < nInstanceCount; ++i )
		{
			contract_assert( !pInstance[i].m_pPoseToWorld || IsRenderData( pInstance[i].m_pPoseToWorld ) );
			contract_assert( !pInstance[i].m_pLightingState || IsRenderData( pInstance[i].m_pLightingState ) );
			contract_assert( !pInstance[i].m_pBoneRemap || IsRenderData( pInstance[i].m_pBoneRemap ) );
			contract_assert( !pInstance[i].m_pStencilState || IsRenderData( pInstance[i].m_pStencilState ) );
		}
	#endif

		m_queue.QueueCall( this, &IMatRenderContext::DeferredDrawInstances, nInstanceCount, pInstance );
		return;
	}
	(g_pShaderAPI)->DrawInstances( nInstanceCount, pInstance );
}


//------------------------------------------------------------------------------
// Color correction related methods
//------------------------------------------------------------------------------
ColorCorrectionHandle_t IMatRenderContext::AddLookup( const char *pName )
{
	if ( IsQueued() )
	{
		MaterialLock_t hLock = m_pMaterialSystem->Lock();
		ColorCorrectionHandle_t hCC = ColorCorrectionSystem()->AddLookup( pName );
		m_pMaterialSystem->Unlock( hLock );
		return hCC;
	}
	return (g_pColorCorrectionSystem)->AddLookup( pName );
}

bool IMatRenderContext::RemoveLookup( ColorCorrectionHandle_t handle )
{
	if ( IsQueued() )
	{
		MaterialLock_t hLock = m_pMaterialSystem->Lock();
		bool bRemoved = ColorCorrectionSystem()->RemoveLookup( handle );
		m_pMaterialSystem->Unlock( hLock );
		return bRemoved;
	}
	return (g_pColorCorrectionSystem)->RemoveLookup( handle );
}

ColorCorrectionHandle_t IMatRenderContext::FindLookup( const char *pName )
{
	if ( IsQueued() )
	{
		MaterialLock_t hLock = m_pMaterialSystem->Lock();
		ColorCorrectionHandle_t hCC = ColorCorrectionSystem()->FindLookup( pName );
		m_pMaterialSystem->Unlock( hLock );
		return hCC;
	}
	return (g_pColorCorrectionSystem)->FindLookup( pName );
}


void IMatRenderContext::LockLookup( ColorCorrectionHandle_t handle )
{
	if ( IsQueued() )
	{
		MaterialLock_t hLock = m_pMaterialSystem->Lock();
		ColorCorrectionSystem()->LockLookup( handle );
		m_pMaterialSystem->Unlock( hLock );
		return;
	}
	(g_pColorCorrectionSystem)->LockLookup( handle );
}

void IMatRenderContext::LoadLookup( ColorCorrectionHandle_t handle, const char *pLookupName )
{
	if ( IsQueued() )
	{
		MaterialLock_t hLock = m_pMaterialSystem->Lock();
		ColorCorrectionSystem()->LoadLookup( handle, pLookupName );
		m_pMaterialSystem->Unlock( hLock );
		return;
	}
	(g_pColorCorrectionSystem)->LoadLookup( handle, pLookupName );
}

void IMatRenderContext::UnlockLookup( ColorCorrectionHandle_t handle )
{
	if ( IsQueued() )
	{
		MaterialLock_t hLock = m_pMaterialSystem->Lock();
		ColorCorrectionSystem()->UnlockLookup( handle );
		m_pMaterialSystem->Unlock( hLock );
		return;
	}
	(g_pColorCorrectionSystem)->UnlockLookup( handle );
}

// NOTE: These are synchronous calls!  The rendering thread is stopped, the current queue is drained and the pixels are read
// NOTE: We should also have a queued read pixels in the API for doing mid frame reads (as opposed to screenshots)
void IMatRenderContext::ReadPixels( int x, int y, int width, int height, unsigned char *data, ImageFormat dstFormat, ITexture *pRenderTargetTexture )
{
	if ( IsQueued() )
	{
		MaterialLock_t hLock = m_pMaterialSystem->Lock();
		g_pShaderAPI->ReadPixels( x, y, width, height, data, dstFormat, pRenderTargetTexture );
		m_pMaterialSystem->Unlock( hLock );
		return;
	}
	(g_pShaderAPI)->ReadPixels( x, y, width, height, data, dstFormat, pRenderTargetTexture );
}

void IMatRenderContext::ReadPixelsAsync( int x, int y, int width, int height, unsigned char *data, ImageFormat dstFormat, ITexture *pRenderTargetTexture, CThreadEvent *pPixelsReadEvent )
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, &IMatRenderContext::ReadPixelsAsync, x, y, width, height, data, dstFormat, pRenderTargetTexture, pPixelsReadEvent );
	(g_pShaderAPI)->ReadPixelsAsync( x, y, width, height, data, dstFormat, pRenderTargetTexture, pPixelsReadEvent );
}

void IMatRenderContext::ReadPixelsAsyncGetResult( int x, int y, int width, int height, unsigned char *data, ImageFormat dstFormat, CThreadEvent *pGetResultEvent )
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, &IMatRenderContext::ReadPixelsAsyncGetResult, x, y, width, height, data, dstFormat, pGetResultEvent );
	(g_pShaderAPI)->ReadPixelsAsyncGetResult( x, y, width, height, data, dstFormat, pGetResultEvent );
}

void IMatRenderContext::ReadPixelsAndStretch( Rect_t *pSrcRect, Rect_t *pDstRect, unsigned char *pBuffer, ImageFormat dstFormat, int nDstStride )
{
	if ( IsQueued() )
	{
		MaterialLock_t hLock = m_pMaterialSystem->Lock();
		g_pShaderAPI->ReadPixels( pSrcRect, pDstRect, pBuffer, dstFormat, nDstStride );
		m_pMaterialSystem->Unlock( hLock );
		return;
	}
	g_pShaderAPI->ReadPixels( pSrcRect, pDstRect, pBuffer, dstFormat, nDstStride );
}
