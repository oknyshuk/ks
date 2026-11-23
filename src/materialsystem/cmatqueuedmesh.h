#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 2005 Valve Corporation

// The meshes and index buffer a queued render context hands out.  The shader API libraries dispatch
// to them as they do to their own meshes (see materialsystem/imesh.h): every shader API's sets of
// buffers list them first, so their kinds there are the ones of the sets below.

import ks.core.basetypes;
import ks.core.dbg;
import ks.core.platform;
import ks.core.types;
import ks.core.vprof;
import ks.core.wchartypes;
import ks.math.vector4d;
import ks.platform;
import ks.tier1.functors;
import std;
import ks.tier1.closed_set;
#include "materialsystem/imesh.h"
#include "materialsystem/imaterialsystem.h"
#include "materialsystem/imesh.h"
#include "imaterialsysteminternal.h"

class IMatRenderContext;
class IMaterial;

#define Unsupported( funcName ) ExecuteOnce( [&]{ Msg( "IMatRenderContext: %s is unsupported\n", #funcName ); } )
#define FATAL_QUEUE 1

#ifdef FATAL_QUEUE
#define CannotSupport() ExecuteOnce( [&]{ Msg( "Called function that cannot be supported\n" ); } ); ExecuteOnce( [&]{ DebuggerBreakIfDebugging(); } )
#else
#define CannotSupport() ExecuteOnce( [&]{ Msg( "Called function that cannot be supported\n" ); } )
#endif

//-----------------------------------------------------------------------------
class CMatQueuedMesh : public IMesh
{
	template < std::meta::info, const auto & > friend struct ks::closed_set;
	friend class IVertexBuffer;
	friend class IIndexBuffer;
	friend class IMesh;
	// Methods of IVertexBuffer, called from the main (client) thread
public:
	int VertexCount_Impl() const;
	VertexFormat_t GetVertexFormat_Impl() const;
	bool IsDynamic_Impl() const												{ return true; } 
	void BeginCastBuffer_Impl( VertexFormat_t format )						{ CannotSupport(); }
	void EndCastBuffer_Impl( )												{ CannotSupport(); }
	int GetRoomRemaining_Impl() const										{ CannotSupport(); return 0; }
	void * AccessRawHardwareDataStream_Impl( uint8 nRawStreamIndex, uint32 numBytes, uint32 uiFlags, void *pvContext ) {	CannotSupport(); return nullptr; }
	bool Lock_Impl( int nVertexCount, bool bAppend, VertexDesc_t &desc )		{ CannotSupport(); return false; }
	void Unlock_Impl( int nVertexCount, VertexDesc_t &desc )					{ CannotSupport(); }
	void Spew_Impl( int nVertexCount, const VertexDesc_t &desc )				{ }
	void ValidateData_Impl( int nVertexCount, const VertexDesc_t & desc )	{ }

	// Methods of IIndexBuffer, called from the main (client) thread
public:
	int IndexCount_Impl() const;
	MaterialIndexFormat_t IndexFormat_Impl() const												{ CannotSupport(); return MATERIAL_INDEX_FORMAT_16BIT; }
	void IndexBeginCastBuffer_Impl( MaterialIndexFormat_t format )									{ CannotSupport(); }
	bool IndexLock_Impl( int nMaxIndexCount, bool bAppend, IndexDesc_t& desc )						{ CannotSupport(); return false; }
	void IndexUnlock_Impl( int nWrittenIndexCount, IndexDesc_t& desc )								{ CannotSupport(); }
	void IndexModifyBegin_Impl( bool bReadOnly, int nFirstIndex, int nIndexCount, IndexDesc_t& desc )	{ CannotSupport(); }
	void IndexModifyEnd_Impl( IndexDesc_t& desc )														{ CannotSupport(); }
	void IndexSpew_Impl( int nIndexCount, const IndexDesc_t & desc )									{ }
	void IndexValidateData_Impl( int nIndexCount, const IndexDesc_t &desc )							{ }
	IMesh *GetMesh_Impl()																		{ return this; }

	// Methods of IMesh, called from the main (client) thread
public:
	void SetPrimitiveType_Impl( MaterialPrimitiveType_t type );
	void Draw_Impl( int firstIndex = -1, int numIndices = 0 );
	void SetColorMesh_Impl( IMesh *pColorMesh, int nVertexOffset );
	void Draw_Impl( CPrimList *pLists, int nLists )																					{ CannotSupport(); }
	void CopyToMeshBuilder_Impl( int iStartVert, int nVerts, int iStartIndex, int nIndices, int indexOffset, CMeshBuilder &builder )	{ CannotSupport(); }
	void MeshSpew_Impl( int numVerts, int numIndices, const MeshDesc_t & desc )															{ }
	void MeshValidateData_Impl( int numVerts, int numIndices, const MeshDesc_t & desc )													{ }
	void LockMesh_Impl( int numVerts, int numIndices, MeshDesc_t& desc, MeshBuffersAllocationSettings_t *pSettings = 0 );
	void MeshModifyBegin_Impl( int firstVertex, int numVerts, int firstIndex, int numIndices, MeshDesc_t& desc )							{ CannotSupport(); }
	void MeshModifyEnd_Impl( MeshDesc_t& desc )																							{ CannotSupport(); }
	void UnlockMesh_Impl( int numVerts, int numIndices, MeshDesc_t& desc );
	void ModifyBeginEx_Impl( bool bReadOnly, int firstVertex, int numVerts, int firstIndex, int numIndices, MeshDesc_t& desc )		{ CannotSupport(); }
	void SetFlexMesh_Impl( IMesh *pMesh, int nVertexOffset );
	void DisableFlexMesh_Impl();
	void MarkAsDrawn_Impl();
	void DrawModulated_Impl( const Vector4D &vecDiffuseModulation, int firstIndex = -1, int numIndices = 0 );
	unsigned int ComputeMemoryUsed_Impl() { return 0; }
	ICachedPerFrameMeshData *GetCachedPerFrameMeshData_Impl();
	void ReconstructFromCachedPerFrameMeshData_Impl( ICachedPerFrameMeshData *pData );

	// Other methods called from the main (client) thread
public:
	CMatQueuedMesh( IMatRenderContext *pOwner, IMatRenderContext *pHardwareContext, bool bFlexMesh );
	byte *GetVertexData()				{ return m_pVertexData; }
	uint16 *GetIndexData()				{ return m_pIndexData; }
	void InvalidateAuxMeshSet()			{ m_bCanSetAuxMeshes = false; }
	int GetVertexSize()					{ return m_VertexSize; }
	bool OnGetDynamicMesh( VertexFormat_t vertexFormat, unsigned flags, IMesh* pVertexOverride, IMesh* pIndexOverride, IMaterial *pMaterial, int nHWSkinBoneCount );
	void QueueBuild( );
	void FreeBuffers();

	// These methods are called from the material system thread
	// Using the prefix MST_ to indicate this.
public:
	struct MST_MeshInfo_t
	{
		IMaterial *m_pMaterial;
		VertexFormat_t m_VertexFormat;
		uint8 m_nFlags;
		bool m_bExternalVB : 1;
		bool m_bExternalIB : 1;
		IMesh* m_pVertexOverride;
		IMesh* m_pIndexOverride;
		uint8 *m_pVertexData;
		int m_nVertexCount;
		int m_nVertexSizeInBytes;
		uint16 *m_pIndexData;
		int m_nIndexCount;
		MaterialPrimitiveType_t m_nPrimitiveType;
	};

	struct MST_DrawInfo_t
	{
		MaterialPrimitiveType_t m_Type;
		int m_nFirstIndex;
		int m_nIndexCount;
	};

	struct MST_DrawModulatedInfo_t
	{
		MaterialPrimitiveType_t m_Type;
		Vector4D m_vecDiffuseModulation;
		int m_nFirstIndex;
		int m_nIndexCount;
	};

	IMesh *MST_DetachActualMesh()		{ IMesh *p = m_pMSTActualMesh; m_pMSTActualMesh = nullptr; return p; }
	IMesh *MST_GetActualMesh()			{ return m_pMSTActualMesh; }
	IMesh *MST_SetupExternalMesh( const MST_MeshInfo_t &info );
	IMesh *MST_SetupDynamicMesh( const MST_MeshInfo_t &info, IMesh *pExternalMesh );
	int MST_GetActualVertexOffsetInBytes() const { return m_nMSTActualVertexOffsetInBytes; }
	void MST_CopyDynamicVB( const MeshDesc_t &desc, const uint8 *pVertexData, std::size_t nSizeInBytes );
	void MST_CopyDynamicIB( const MeshDesc_t &desc, const uint16 *pIndexData, int nIndices );
	void MST_BuildDynamicBuffers( const MST_MeshInfo_t &info );
	void MST_Draw( const MST_DrawInfo_t &info );
	void MST_DrawModulated( const MST_DrawModulatedInfo_t &info );

	// Member variables accessible from the material thread
private:
	int m_nMSTActualVertexOffsetInBytes;
	IMesh *m_pMSTActualMesh;

	// Member variables accessible from the main thread
private:

	CLateBoundPtr<IMesh> m_pLateBoundMesh;

	IMatRenderContext *m_pOwner;
	CMatCallQueue *m_pCallQueue;
	IMatRenderContext *m_pHardwareContext;

	// The vertex format we're using...
	VertexFormat_t m_VertexFormat;

	byte *m_pVertexData;
	uint16 *m_pIndexData;

	int m_nVerts;
	int m_nIndices;

	unsigned short m_VertexSize;
	uint8 m_nFlags;
	bool m_bExternalVB;
	bool m_bExternalIB;
	bool m_bFlexMesh;
	bool m_bCanSetAuxMeshes;
	MaterialPrimitiveType_t m_Type;

	IMesh *m_pVertexOverride;
	IMesh *m_pIndexOverride;

	static unsigned short gm_ScratchIndexBuffer;
};

enum MatQueuedMeshFlags_t
{
	MQM_BUFFERED	= ( 1 << 0 ),
};

//-----------------------------------------------------------------------------
class CMatQueuedIndexBuffer : public IIndexBuffer
{
	template < std::meta::info, const auto & > friend struct ks::closed_set;
	friend class IIndexBuffer;
	// Inherited from IIndexBuffer
public:
	int IndexCount_Impl() const;
	MaterialIndexFormat_t IndexFormat_Impl() const;
	bool IsDynamic_Impl() const;
	void IndexBeginCastBuffer_Impl( MaterialIndexFormat_t format );
	void EndCastBuffer_Impl();
	int GetRoomRemaining_Impl() const;
	bool IndexLock_Impl( int nMaxIndexCount, bool bAppend, IndexDesc_t &desc );
	void IndexUnlock_Impl( int nWrittenIndexCount, IndexDesc_t &desc );
	void IndexModifyBegin_Impl( bool bReadOnly, int nFirstIndex, int nIndexCount, IndexDesc_t& desc );
	void IndexModifyEnd_Impl( IndexDesc_t& desc );
	void IndexSpew_Impl( int nIndexCount, const IndexDesc_t &desc );
	void IndexValidateData_Impl( int nIndexCount, const IndexDesc_t &desc );
	IMesh *GetMesh_Impl() { return nullptr; }
	
	// Other public methods, accessible from the main thread
public:
	CMatQueuedIndexBuffer( IMatRenderContext *pOwner, IMatRenderContext *pHardwareContext );
	~CMatQueuedIndexBuffer();
	const void *GetIndexData() const;

	// These methods are expected to only be accessed from the render thread
public:
	int RT_GetIndexStart() const;
	IIndexBuffer* RT_GetDynamicIndexBuffer();

private:
	void ReleaseBuffer();
	void FreeIndexData( int nIndexCount, MaterialIndexFormat_t fmt, void *pIndexData );

	// These methods run in the render thread
	void RT_CopyIndexData( int nIndexCount, MaterialIndexFormat_t fmt, void *pIndexData, bool bIsExternal );
	void RT_FreeIndexData( int nIndexCount, MaterialIndexFormat_t fmt, void *pIndexData );

	IMatRenderContext *m_pOwner;
	CMatCallQueue *m_pCallQueue;
	IMatRenderContext *m_pHardwareContext;
	void *m_pIndexData;
	int m_nIndices;
	bool m_bExternalIB;
	MaterialIndexFormat_t m_nIndexFormat;

	// This must only be accessed from the render thread
	int m_nRTStartIndex;
	IIndexBuffer *m_pRTDynamicIndexBuffer;
};

// The kinds the queued classes have in every shader API's sets of buffers (which list them first).
inline constexpr std::meta::info kQueuedVertexBuffers[] = { ^^CMatQueuedMesh };
using QueuedVertexBufferKinds = ks::closed_set< ^^IVertexBuffer, kQueuedVertexBuffers >;
inline constexpr std::meta::info kQueuedIndexBuffers[] = { ^^CMatQueuedIndexBuffer, ^^CMatQueuedMesh };
using QueuedIndexBufferKinds = ks::closed_set< ^^IIndexBuffer, kQueuedIndexBuffers >;
