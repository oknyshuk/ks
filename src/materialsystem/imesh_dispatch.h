// SPDX-License-Identifier: MIT
// Copyright (c) 2026 oknyshuk

#pragma once

// The members of IVertexBuffer, IIndexBuffer and IMesh: dispatch over the closed sets of buffers and
// meshes of a shader API. Included once by each shader API, after it defines VertexBufferKinds and
// IndexBufferKinds over its classes (IMesh dispatches through its IVertexBuffer kind).

// IVertexBuffer
int IVertexBuffer::VertexCount() const
{
	return VertexBufferKinds::dispatch< ^^IVertexBuffer::VertexCount_Impl >( this, m_Kind );
}
VertexFormat_t IVertexBuffer::GetVertexFormat() const
{
	return VertexBufferKinds::dispatch< ^^IVertexBuffer::GetVertexFormat_Impl >( this, m_Kind );
}
bool IVertexBuffer::IsDynamic() const
{
	return VertexBufferKinds::dispatch< ^^IVertexBuffer::IsDynamic_Impl >( this, m_Kind );
}
void IVertexBuffer::BeginCastBuffer( VertexFormat_t format )
{
	VertexBufferKinds::dispatch< ^^IVertexBuffer::BeginCastBuffer_Impl >( this, m_Kind, format );
}
void IVertexBuffer::EndCastBuffer()
{
	VertexBufferKinds::dispatch< ^^IVertexBuffer::EndCastBuffer_Impl >( this, m_Kind );
}
int IVertexBuffer::GetRoomRemaining() const
{
	return VertexBufferKinds::dispatch< ^^IVertexBuffer::GetRoomRemaining_Impl >( this, m_Kind );
}
bool IVertexBuffer::Lock( int nVertexCount, bool bAppend, VertexDesc_t &desc )
{
	return VertexBufferKinds::dispatch< ^^IVertexBuffer::Lock_Impl >( this, m_Kind, nVertexCount, bAppend, desc );
}
void IVertexBuffer::Unlock( int nVertexCount, VertexDesc_t &desc )
{
	VertexBufferKinds::dispatch< ^^IVertexBuffer::Unlock_Impl >( this, m_Kind, nVertexCount, desc );
}
void IVertexBuffer::Spew( int nVertexCount, const VertexDesc_t &desc )
{
	VertexBufferKinds::dispatch< ^^IVertexBuffer::Spew_Impl >( this, m_Kind, nVertexCount, desc );
}
void IVertexBuffer::ValidateData( int nVertexCount, const VertexDesc_t & desc )
{
	VertexBufferKinds::dispatch< ^^IVertexBuffer::ValidateData_Impl >( this, m_Kind, nVertexCount, desc );
}

// IIndexBuffer
int IIndexBuffer::IndexCount() const
{
	return IndexBufferKinds::dispatch< ^^IIndexBuffer::IndexCount_Impl >( this, m_Kind );
}
MaterialIndexFormat_t IIndexBuffer::IndexFormat() const
{
	return IndexBufferKinds::dispatch< ^^IIndexBuffer::IndexFormat_Impl >( this, m_Kind );
}
bool IIndexBuffer::IsDynamic() const
{
	return IndexBufferKinds::dispatch< ^^IIndexBuffer::IsDynamic_Impl >( this, m_Kind );
}
void IIndexBuffer::BeginCastBuffer( MaterialIndexFormat_t format )
{
	IndexBufferKinds::dispatch< ^^IIndexBuffer::IndexBeginCastBuffer_Impl >( this, m_Kind, format );
}
void IIndexBuffer::EndCastBuffer()
{
	IndexBufferKinds::dispatch< ^^IIndexBuffer::EndCastBuffer_Impl >( this, m_Kind );
}
int IIndexBuffer::GetRoomRemaining() const
{
	return IndexBufferKinds::dispatch< ^^IIndexBuffer::GetRoomRemaining_Impl >( this, m_Kind );
}
bool IIndexBuffer::Lock( int nMaxIndexCount, bool bAppend, IndexDesc_t &desc )
{
	return IndexBufferKinds::dispatch< ^^IIndexBuffer::IndexLock_Impl >( this, m_Kind, nMaxIndexCount, bAppend, desc );
}
void IIndexBuffer::Unlock( int nWrittenIndexCount, IndexDesc_t &desc )
{
	IndexBufferKinds::dispatch< ^^IIndexBuffer::IndexUnlock_Impl >( this, m_Kind, nWrittenIndexCount, desc );
}
void IIndexBuffer::ModifyBegin( bool bReadOnly, int nFirstIndex, int nIndexCount, IndexDesc_t& desc )
{
	IndexBufferKinds::dispatch< ^^IIndexBuffer::IndexModifyBegin_Impl >( this, m_Kind, bReadOnly, nFirstIndex, nIndexCount, desc );
}
void IIndexBuffer::ModifyEnd( IndexDesc_t& desc )
{
	IndexBufferKinds::dispatch< ^^IIndexBuffer::IndexModifyEnd_Impl >( this, m_Kind, desc );
}
void IIndexBuffer::Spew( int nIndexCount, const IndexDesc_t &desc )
{
	IndexBufferKinds::dispatch< ^^IIndexBuffer::IndexSpew_Impl >( this, m_Kind, nIndexCount, desc );
}
void IIndexBuffer::ValidateData( int nIndexCount, const IndexDesc_t &desc )
{
	IndexBufferKinds::dispatch< ^^IIndexBuffer::IndexValidateData_Impl >( this, m_Kind, nIndexCount, desc );
}
IMesh* IIndexBuffer::GetMesh()
{
	return IndexBufferKinds::dispatch< ^^IIndexBuffer::GetMesh_Impl >( this, m_Kind );
}

// IMesh
void IMesh::SetPrimitiveType( MaterialPrimitiveType_t type )
{
	VertexBufferKinds::dispatch< ^^IMesh::SetPrimitiveType_Impl >( this, IVertexBuffer::m_Kind, type );
}
void IMesh::Draw( int nFirstIndex, int nIndexCount )
{
	VertexBufferKinds::dispatch_overload< ^^IMesh, "Draw", void(int, int) >( this, IVertexBuffer::m_Kind, nFirstIndex, nIndexCount );
}
void IMesh::SetColorMesh( IMesh *pColorMesh, int nVertexOffset )
{
	VertexBufferKinds::dispatch< ^^IMesh::SetColorMesh_Impl >( this, IVertexBuffer::m_Kind, pColorMesh, nVertexOffset );
}
void IMesh::Draw( CPrimList *pLists, int nLists )
{
	VertexBufferKinds::dispatch_overload< ^^IMesh, "Draw", void(CPrimList *, int) >( this, IVertexBuffer::m_Kind, pLists, nLists );
}
void IMesh::CopyToMeshBuilder( int iStartVert, int nVerts, int iStartIndex, int nIndices, int indexOffset, CMeshBuilder &builder )
{
	VertexBufferKinds::dispatch< ^^IMesh::CopyToMeshBuilder_Impl >( this, IVertexBuffer::m_Kind, iStartVert, nVerts, iStartIndex, nIndices, indexOffset, builder );
}
void IMesh::Spew( int nVertexCount, int nIndexCount, const MeshDesc_t &desc )
{
	VertexBufferKinds::dispatch< ^^IMesh::MeshSpew_Impl >( this, IVertexBuffer::m_Kind, nVertexCount, nIndexCount, desc );
}
void IMesh::ValidateData( int nVertexCount, int nIndexCount, const MeshDesc_t &desc )
{
	VertexBufferKinds::dispatch< ^^IMesh::MeshValidateData_Impl >( this, IVertexBuffer::m_Kind, nVertexCount, nIndexCount, desc );
}
void IMesh::LockMesh( int nVertexCount, int nIndexCount, MeshDesc_t &desc, MeshBuffersAllocationSettings_t *pSettings )
{
	VertexBufferKinds::dispatch< ^^IMesh::LockMesh_Impl >( this, IVertexBuffer::m_Kind, nVertexCount, nIndexCount, desc, pSettings );
}
void IMesh::ModifyBegin( int nFirstVertex, int nVertexCount, int nFirstIndex, int nIndexCount, MeshDesc_t& desc )
{
	VertexBufferKinds::dispatch< ^^IMesh::MeshModifyBegin_Impl >( this, IVertexBuffer::m_Kind, nFirstVertex, nVertexCount, nFirstIndex, nIndexCount, desc );
}
void IMesh::ModifyEnd( MeshDesc_t& desc )
{
	VertexBufferKinds::dispatch< ^^IMesh::MeshModifyEnd_Impl >( this, IVertexBuffer::m_Kind, desc );
}
void IMesh::UnlockMesh( int nVertexCount, int nIndexCount, MeshDesc_t &desc )
{
	VertexBufferKinds::dispatch< ^^IMesh::UnlockMesh_Impl >( this, IVertexBuffer::m_Kind, nVertexCount, nIndexCount, desc );
}
void IMesh::ModifyBeginEx( bool bReadOnly, int nFirstVertex, int nVertexCount, int nFirstIndex, int nIndexCount, MeshDesc_t &desc )
{
	VertexBufferKinds::dispatch< ^^IMesh::ModifyBeginEx_Impl >( this, IVertexBuffer::m_Kind, bReadOnly, nFirstVertex, nVertexCount, nFirstIndex, nIndexCount, desc );
}
void IMesh::SetFlexMesh( IMesh *pMesh, int nVertexOffset )
{
	VertexBufferKinds::dispatch< ^^IMesh::SetFlexMesh_Impl >( this, IVertexBuffer::m_Kind, pMesh, nVertexOffset );
}
void IMesh::DisableFlexMesh()
{
	VertexBufferKinds::dispatch< ^^IMesh::DisableFlexMesh_Impl >( this, IVertexBuffer::m_Kind );
}
void IMesh::MarkAsDrawn()
{
	VertexBufferKinds::dispatch< ^^IMesh::MarkAsDrawn_Impl >( this, IVertexBuffer::m_Kind );
}
void IMesh::DrawModulated( const Vector4D &diffuseModulation, int nFirstIndex, int nIndexCount )
{
	VertexBufferKinds::dispatch< ^^IMesh::DrawModulated_Impl >( this, IVertexBuffer::m_Kind, diffuseModulation, nFirstIndex, nIndexCount );
}
unsigned int IMesh::ComputeMemoryUsed()
{
	return VertexBufferKinds::dispatch< ^^IMesh::ComputeMemoryUsed_Impl >( this, IVertexBuffer::m_Kind );
}
void * IMesh::AccessRawHardwareDataStream( uint8 nRawStreamIndex, uint32 numBytes, uint32 uiFlags, void *pvContext )
{
	return VertexBufferKinds::dispatch< ^^IMesh::AccessRawHardwareDataStream_Impl >( this, IVertexBuffer::m_Kind, nRawStreamIndex, numBytes, uiFlags, pvContext );
}
ICachedPerFrameMeshData * IMesh::GetCachedPerFrameMeshData()
{
	return VertexBufferKinds::dispatch< ^^IMesh::GetCachedPerFrameMeshData_Impl >( this, IVertexBuffer::m_Kind );
}
void IMesh::ReconstructFromCachedPerFrameMeshData( ICachedPerFrameMeshData *pData )
{
	VertexBufferKinds::dispatch< ^^IMesh::ReconstructFromCachedPerFrameMeshData_Impl >( this, IVertexBuffer::m_Kind, pData );
}

