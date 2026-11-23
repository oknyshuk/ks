#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation
//
// Mesh, vertex and index buffer classes of the dx9 shader API; private to shaderapidx9.

import ks.core.basetypes;
import ks.core.dbg;
import ks.core.types;
import ks.math.vector;
import ks.math.vector2d;
import ks.math.vector4d;
import ks.platform;
import ks.tier1.convar;
import std;
#include "locald3dtypes.h"
#include "meshbase.h"
#include "shaderapidx8_global.h"
#include "materialsystem/IShader.h"
#include "dynamicib.h"
#include "dynamicvb.h"
#include "shaderapi/ishaderapi.h"
#include "imaterialinternal.h"
#include "imaterialsysteminternal.h"
#include "shaderapidx8.h"
#include "shaderapi/ishaderutil.h"
#include "materialsystem/imaterialsystemhardwareconfig.h"
#include "materialsystem/ivballoctracker.h"
#include "shaderdevicedx8.h"
#include "../cmatqueuedmesh.h"

// fixme - stick this in a header file.
#if defined( _DEBUG )
// define this if you want to range check all indices when drawing
#define CHECK_INDICES
#endif
#ifdef CHECK_INDICES
#define CHECK_INDICES_MAX_NUM_STREAMS 2
#endif




void FailedLock( const char *pszMsg );

constexpr auto MAX_DX8_STREAMS = 16;

constexpr auto VERTEX_FORMAT_INVALID = 0xFFFFFFFFFFFFFFFFull;

// this is hooked into the engines convar
extern ConVar mat_debugalttab;



//-----------------------------------------------------------------------------
// Important enumerations
//-----------------------------------------------------------------------------
enum
{
	VERTEX_BUFFER_SIZE = 32768,
	MAX_QUAD_INDICES = 16384,
	MAX_TESS_DIVISIONS_PER_SIDE = 16,	// We can put any arbitrary number here, but we should tie it to the max that HW tessellators can do
};


//-----------------------------------------------------------------------------
//
// Code related to vertex buffers start here
//
//-----------------------------------------------------------------------------
class CVertexBufferDx8 : public CVertexBufferBase
{
	template < std::meta::info, const auto & > friend struct ks::closed_set;
	friend class IVertexBuffer;
	typedef CVertexBufferBase BaseClass;

	// Methods of IVertexBuffer
public:
	int VertexCount_Impl() const;
	VertexFormat_t GetVertexFormat_Impl() const;
	bool IsDynamic_Impl() const;
	void BeginCastBuffer_Impl( VertexFormat_t format );
	void EndCastBuffer_Impl( );
	int GetRoomRemaining_Impl() const;
	bool Lock_Impl( int nVertexCount, bool bAppend, VertexDesc_t &desc );
	void Unlock_Impl( int nVertexCount, VertexDesc_t &desc );

public:
	// constructor
	CVertexBufferDx8( ShaderBufferType_t type, VertexFormat_t fmt, int nVertexCount, const char *pBudgetGroupName );
	~CVertexBufferDx8();

	// Allocates, deallocates the index buffer
	bool Allocate( );
	void Free();

	// Returns the vertex size
	int VertexSize() const;

	// Only used by dynamic buffers, indicates the next lock should perform a discard.
	void Flush();

	// Returns the D3D buffer
	IDirect3DVertexBuffer9* GetDx9Buffer();

	// Used to measure how much static buffer memory is touched each frame 
	void HandlePerFrameTextureStats( int nFrame );

protected:
	IDirect3DVertexBuffer9 *m_pVertexBuffer;
	VertexFormat_t m_VertexFormat;
	int m_nVertexCount;
	int m_nBufferSize;
	int m_nFirstUnwrittenOffset;	// Used only for dynamic buffers, indicates where it's safe to write (nooverwrite)

	// Is it locked?
	bool m_bIsLocked : 1;
	bool m_bIsDynamic : 1;
	bool m_bFlush : 1;				// Used only for dynamic buffers, indicates to discard the next time

	int m_nVProfFrame;
	int	*m_pFrameCounter;
	int	*m_pGlobalCounter;

#ifdef _DEBUG
	static int s_nBufferCount;
#endif
};


//-----------------------------------------------------------------------------
//
// Code related to index buffers start here
//
//-----------------------------------------------------------------------------
class CIndexBufferDx8 : public CIndexBufferBase
{
	template < std::meta::info, const auto & > friend struct ks::closed_set;
	friend class IIndexBuffer;
	typedef CIndexBufferBase BaseClass;

	// Methods of IIndexBuffer
public:
	int IndexCount_Impl( ) const;
	MaterialIndexFormat_t IndexFormat_Impl() const;
	int GetRoomRemaining_Impl() const;
	bool IndexLock_Impl( int nIndexCount, bool bAppend, IndexDesc_t &desc );
	void IndexUnlock_Impl( int nIndexCount, IndexDesc_t &desc );
	void IndexBeginCastBuffer_Impl( MaterialIndexFormat_t format );
	void EndCastBuffer_Impl( );
	bool IsDynamic_Impl() const;
	void IndexModifyBegin_Impl( bool bReadOnly, int nFirstIndex, int nIndexCount, IndexDesc_t& desc ) { contract_assert( 0 ); }
	void IndexModifyEnd_Impl( IndexDesc_t& desc ) { contract_assert( 0 ); }

public:
	// constructor
	CIndexBufferDx8( ShaderBufferType_t bufferType, MaterialIndexFormat_t fmt, int nIndexCount, const char *pBudgetGroupName );
	~CIndexBufferDx8();

	// Allocates, deallocates the index buffer
	bool Allocate( );
	void Free();

	// Returns the index size
	int IndexSize() const;

	// Only used by dynamic buffers, indicates the next lock should perform a discard.
	void Flush();

	// Returns the D3D buffer
	IDirect3DIndexBuffer9* GetDx9Buffer();

	// Used to measure how much static buffer memory is touched each frame 
	void HandlePerFrameTextureStats( int nFrame );

	void SetIndexStreamState( int nFirstVertexIdx );

	bool IsExternal() const { return false; }

#ifdef CHECK_INDICES
	unsigned short GetShadowIndex( int i ) const;
#endif

	IDirect3DIndexBuffer9 *m_pIndexBuffer;

private:
	
	MaterialIndexFormat_t m_IndexFormat;
	int m_nIndexCount;
	int m_nBufferSize;
	int m_nFirstUnwrittenOffset;	// Used only for dynamic buffers, indicates where it's safe to write (nooverwrite)

	// Is it locked?
	bool m_bIsLocked : 1;
	bool m_bIsDynamic : 1;
	bool m_bFlush : 1;				// Used only for dynamic buffers, indicates to discard the next time

#ifdef CHECK_INDICES
	unsigned char *m_pShadowIndices;
	void *m_pLockIndexBuffer;
	int m_nLockIndexBufferSize;
	int m_nLockIndexOffset;
#endif

	int m_nVProfFrame;

#ifdef _DEBUG
	static int s_nBufferCount;
#endif

	friend class CExternalIndexBufferDx8;
};


//-----------------------------------------------------------------------------
//
// Backward compat mesh code; will go away soon
//
//-----------------------------------------------------------------------------
class CBaseMeshDX8 : public CMeshBase
{
	template < std::meta::info, const auto & > friend struct ks::closed_set;
	friend class IVertexBuffer;
	friend class IIndexBuffer;
	friend class IMesh;
	friend class CMeshBase;
public:
	// constructor, destructor
	CBaseMeshDX8( std::uint16_t vertexBufferKind, std::uint16_t indexBufferKind );
	~CBaseMeshDX8();

	// FIXME: Make this work! Unsupported methods of IIndexBuffer + IVertexBuffer
	bool IndexLock_Impl( int nMaxIndexCount, bool bAppend, IndexDesc_t& desc ) { contract_assert( 0 ); return false; }
	void IndexUnlock_Impl( int nWrittenIndexCount, IndexDesc_t& desc ) { contract_assert( 0 ); }
	void IndexModifyBegin_Impl( bool bReadOnly, int nFirstIndex, int nIndexCount, IndexDesc_t& desc ) { contract_assert( 0 ); }
	void IndexModifyEnd_Impl( IndexDesc_t& desc ) { contract_assert( 0 ); }
	void IndexSpew_Impl( int nIndexCount, const IndexDesc_t & desc ) { contract_assert( 0 ); }
	void IndexValidateData_Impl( int nIndexCount, const IndexDesc_t &desc ) { contract_assert( 0 ); }
	bool Lock_Impl( int nVertexCount, bool bAppend, VertexDesc_t &desc ) { contract_assert( 0 ); return false; }
	void Unlock_Impl( int nVertexCount, VertexDesc_t &desc ) { contract_assert( 0 ); }
	void Spew_Impl( int nVertexCount, const VertexDesc_t &desc ) { contract_assert( 0 ); }
	void ValidateData_Impl( int nVertexCount, const VertexDesc_t & desc ) { contract_assert( 0 ); }

	// Locks mesh for modifying
	void ModifyBeginEx_Impl( bool bReadOnly, int nFirstVertex, int nVertexCount, int nFirstIndex, int nIndexCount, MeshDesc_t& desc );
	void MeshModifyBegin_Impl( int nFirstVertex, int nVertexCount, int nFirstIndex, int nIndexCount, MeshDesc_t& desc );
	void MeshModifyEnd_Impl( MeshDesc_t& desc );

	// Sets/gets the vertex format
	// Dispatch on the kind of mesh (meshdx8.cpp); SetVertexFormat_Impl is what a mesh that does not
	// override it, and the ones that extend it, do
	void SetVertexFormat( VertexFormat_t format, bool bHasVertexOverride, bool bHasIndexOverride );
	void SetVertexFormat_Impl( VertexFormat_t format, bool bHasVertexOverride, bool bHasIndexOverride );
	VertexFormat_t GetVertexFormat_Impl() const;

	// Sets/gets the morph format
	// Am I using morph data?
	bool IsUsingVertexID_Impl() const 
	{ 
		return ShaderAPI()->GetBoundMaterial()->IsUsingVertexID();
	}

	bool IsExternal() const { return false; }

	// Sets the material
	void SetMaterial( IMaterial* pMaterial );

	// returns the # of vertices (static meshes only)
	int VertexCount_Impl() const { return 0; }

	void SetColorMesh_Impl( IMesh *pColorMesh, int nVertexOffsetInBytes )
	{
		contract_assert( 0 );
	}

	void GetColorMesh( const IVertexBuffer** pMesh, int *pMeshVertexOffsetInBytes ) const;	// dispatches
	void GetColorMesh_Impl( const IVertexBuffer** pMesh, int *pMeshVertexOffsetInBytes ) const { *pMesh = 0; *pMeshVertexOffsetInBytes = 0; }

	void SetFlexMesh_Impl( IMesh *pMesh, int nVertexOffsetInBytes )
	{
		contract_assert( pMesh == nullptr && nVertexOffsetInBytes == 0 );
	}

	void DisableFlexMesh_Impl( )
	{
		contract_assert( 0 );
	}

	void MarkAsDrawn_Impl() {}

	bool HasColorMesh_Impl( ) const { return false; }
	bool HasFlexMesh_Impl( ) const { return false; }
	VertexStreamSpec_t *GetVertexStreamSpec_Impl() const { return nullptr; }
	
	// Draws the mesh
	void DrawMesh( const Vector4D *pVecDiffuseModulation );

	// Begins a pass
	void BeginPass_Impl( );

	// Spews the mesh data
	void MeshSpew_Impl( int nVertexCount, int nIndexCount, const MeshDesc_t & desc );

	// Call this in debug mode to make sure our data is good.
	void MeshValidateData_Impl( int nVertexCount, int nIndexCount, const MeshDesc_t & desc );

	void HandleLateCreation( );

	void Draw_Impl( CPrimList *pLists, int nLists );

	// Copy verts and/or indices to a mesh builder. This only works for temp meshes!
	void CopyToMeshBuilder_Impl( 
		int iStartVert,		// Which vertices to copy.
		int nVerts, 
		int iStartIndex,	// Which indices to copy.
		int nIndices, 
		int indexOffset,	// This is added to each index.
		CMeshBuilder &builder );

	// returns the primitive type
	MaterialPrimitiveType_t GetPrimitiveType() const;

	// Returns the number of indices in a mesh..
	int IndexCount_Impl( ) const = delete;	// abstract (formerly pure virtual)

	// FIXME: Make this work!
	MaterialIndexFormat_t IndexFormat_Impl() const { return MATERIAL_INDEX_FORMAT_16BIT; }

	// NOTE: For dynamic index buffers only!
	// Casts the memory of the dynamic index buffer to the appropriate type
	void IndexBeginCastBuffer_Impl( MaterialIndexFormat_t format ) { contract_assert( 0 ); }
	void BeginCastBuffer_Impl( VertexFormat_t format ) { contract_assert( 0 ); }
	void EndCastBuffer_Impl( ) { contract_assert( 0 ); }
	int GetRoomRemaining_Impl() const { contract_assert( 0 ); return 0; }

	// returns a static vertex buffer... (dispatch; a mesh without one has none)
	CVertexBuffer *GetVertexBuffer();
	CIndexBuffer *GetIndexBuffer();
	CVertexBuffer *GetVertexBuffer_Impl() { return nullptr; }
	CIndexBuffer *GetIndexBuffer_Impl() { return nullptr; }

	// Do I need to reset the vertex format?
	bool NeedsVertexFormatReset( VertexFormat_t fmt ) const;

	// Do I have enough room?
	bool HasEnoughRoom( int nVertexCount, int nIndexCount ) const;

	// Operation to do pre-lock
	void PreLock() {}

	unsigned int ComputeMemoryUsed_Impl();

	bool m_bMeshLocked;

protected:
	bool DebugTrace() const;
	
	// The vertex format we're using...
	VertexFormat_t m_VertexFormat;
	
};

//-----------------------------------------------------------------------------
// Implementation of the mesh
//-----------------------------------------------------------------------------
class CMeshDX8 : public CBaseMeshDX8
{
	template < std::meta::info, const auto & > friend struct ks::closed_set;
	friend class IVertexBuffer;
	friend class IIndexBuffer;
	friend class IMesh;
	friend class CMeshBase;
public:
	// The index buffer versions of Lock, ModifyBegin and ModifyEnd are the ones of CBaseMeshDX8
	// constructor
	explicit CMeshDX8( const char *pTextureGroupName );
protected:
	CMeshDX8( const char *pTextureGroupName, std::uint16_t vertexBufferKind, std::uint16_t indexBufferKind );
public:
	~CMeshDX8();

	// Locks/unlocks the mesh
	void LockMesh_Impl( int nVertexCount, int nIndexCount, MeshDesc_t& desc, MeshBuffersAllocationSettings_t *pSettings = 0 );
	void UnlockMesh_Impl( int nVertexCount, int nIndexCount, MeshDesc_t& desc );

	// Locks mesh for modifying
	void ModifyBeginEx_Impl( bool bReadOnly, int nFirstVertex, int nVertexCount, int nFirstIndex, int nIndexCount, MeshDesc_t& desc );
	void MeshModifyBegin_Impl( int nFirstVertex, int nVertexCount, int nFirstIndex, int nIndexCount, MeshDesc_t& desc );
	void MeshModifyEnd_Impl( MeshDesc_t& desc );

	// returns the # of vertices (static meshes only)
	int VertexCount_Impl() const;

	// returns the # of indices 
	int IndexCount_Impl( ) const;

	// Sets up the vertex and index buffers
	void UseIndexBuffer( CIndexBuffer* pBuffer );
	void UseVertexBuffer( CVertexBuffer* pBuffer );

	// returns a static vertex buffer...
	CVertexBuffer *GetVertexBuffer_Impl() { return m_pVertexBuffer; }
	CIndexBuffer *GetIndexBuffer_Impl() { return m_pIndexBuffer; }

	void SetColorMesh_Impl( IMesh *pColorMesh, int nVertexOffsetInBytes );
	void GetColorMesh_Impl( const IVertexBuffer** pMesh, int *pMeshVertexOffsetInBytes ) const;
	void SetFlexMesh_Impl( IMesh *pMesh, int nVertexOffsetInBytes );
	void DisableFlexMesh_Impl();

	void HandleLateCreation( );

	bool HasColorMesh_Impl( ) const;
	bool HasFlexMesh_Impl( ) const;
	
	VertexStreamSpec_t *GetVertexStreamSpec_Impl() const;
	void SetVertexStreamSpec( VertexStreamSpec_t *pStreamSpec );

	void * AccessRawHardwareDataStream_Impl( uint8 nRawStreamIndex, uint32 numBytes, uint32 uiFlags, void *pvContext );

	// Draws the mesh
	void Draw_Impl( int nFirstIndex, int nIndexCount );
	void DrawModulated_Impl( const Vector4D &diffuseModulation, int nFirstIndex, int nIndexCount );
	void Draw_Impl( CPrimList *pLists, int nLists );
	void DrawInternal( const Vector4D *pDiffuseModulation, CPrimList *pLists, int nLists );

	void DrawPrims_Impl( const unsigned char *pInstanceCommandBuffer );
	
	// Draws a single pass
	void RenderPass_Impl( const unsigned char *pInstanceCommandBuffer );
	void RenderPassForInstances( const unsigned char *pInstanceCommandBuffer );

	// Sets the primitive type
	void SetPrimitiveType_Impl( MaterialPrimitiveType_t type );
	MaterialPrimitiveType_t GetPrimitiveType() const;

	// Is it using tessellation
	TessellationMode_t GetTessellationType() const { return TESSELLATION_MODE_DISABLED; }

	// Is it using vertexID for morphs or subdivision surfaces?
	bool IsUsingVertexID_Impl() const;

	bool IsDynamic_Impl() const { return false; }

protected:
	// Sets the render state.
	bool SetRenderState( int nVertexOffsetInBytes, int nFirstVertexIdx, int nIDOffsetBytes = 0, VertexFormat_t vertexFormat = VERTEX_FORMAT_INVALID );

	// Locks/ unlocks the vertex buffer
	bool Lock_Impl( int nVertexCount, bool bAppend, VertexDesc_t &desc );
	void Unlock_Impl( int nVertexCount, VertexDesc_t &desc );

	// Locks/unlocks the index buffer
	// Pass in nFirstIndex=-1 to lock wherever the index buffer is. Pass in a value 
	// >= 0 to specify where to lock.
	int  LockIndices( bool bReadOnly, int nFirstIndex, int nIndexCount, IndexDesc_t &pIndices, MeshBuffersAllocationSettings_t *pSettings = 0 );
	void IndexUnlock_Impl( int nIndexCount, IndexDesc_t &desc );

	// computes how many primitives we've got
	int NumPrimitives( int nVertexCount, int nIndexCount ) const;
	int NumPrimitives( MaterialPrimitiveType_t type, int nIndexCount ) const;

	// Debugging output...
	void SpewMaterialVerts( );

	// Stream source setting methods
	void SetVertexIDStreamState( int nIDOffsetBytes );
	void SetTessellationStreamState( int nVertOffsetInBytes, int iSubdivLevel );
	void SetColorStreamState_Internal( CVertexBuffer *pColorVB, int nVertOffset );
	inline void SetColorStreamState( );
	void SetCustomStreamsState( );
	void SetVertexStreamState( int nVertOffsetInBytes, bool bIsRenderingInstances );
	void SetIndexStreamState( int firstVertexIdx );

	void CheckIndices( CPrimList *pPrim, int numPrimitives );
	void CheckIndices( int nFirstIndex, int numPrimitives );

	// The vertex and index buffers
	CVertexBuffer* m_pVertexBuffer;
	CIndexBuffer* m_pIndexBuffer;

	// The current color mesh (to be bound to stream 1)
	// The vertex offset allows use of a global, shared color mesh VB
	CMeshDX8 *	m_pColorMesh;
	int			m_nColorMeshVertOffsetInBytes;

	VertexFormat_t m_fmtStreamSpec;
	std::unique_ptr< VertexStreamSpec_t[] > m_pVertexStreamSpec;
	CVertexBuffer *m_pVbTexCoord1;
	LPDIRECT3DVERTEXBUFFER m_arrRawHardwareDataStreams[1];

	CVertexBuffer *m_pFlexVertexBuffer;

	bool   m_bHasRawHardwareDataStreams;
	bool   m_bHasFlexVerts;
	int	   m_nFlexVertOffsetInBytes;
	int m_flexVertCount;

	// Primitive type
	MaterialPrimitiveType_t m_Type;

	// Primitive mode
	D3DPRIMITIVETYPE m_Mode;

	// Number of primitives
	unsigned int m_NumIndices;
	unsigned short m_NumVertices;

	// Is it locked?
	bool m_IsVBLocked;
	bool m_IsIBLocked;

	// Used in rendering sub-parts of the mesh
	static CPrimList *s_pPrims;
	static int s_nPrims;
	static unsigned int s_FirstVertex; // Gets reset during CMeshDX8::DrawInternal
	static unsigned int s_NumVertices;
	int	m_FirstIndex;

#if defined( RECORDING ) || defined( CHECK_INDICES )
	void *m_LockIndexBuffer;
	int	m_LockIndexBufferSize;
#endif
	const char *m_pTextureGroupName;

	friend class IMeshMgr; // MESHFIXME
	friend void CheckIndices( D3DPRIMITIVETYPE nMode, int nFirstVertex, int nVertexCount, int nBaseIndex, int nFirstIndex, int numPrimitives );
};


//-----------------------------------------------------------------------------
// A little extra stuff for the dynamic version
//-----------------------------------------------------------------------------
class CDynamicMeshDX8 : public CMeshDX8
{
	template < std::meta::info, const auto & > friend struct ks::closed_set;
	friend class IVertexBuffer;
	friend class IIndexBuffer;
	friend class IMesh;
	friend class CMeshBase;
public:
	using CMeshDX8::Draw;
	// constructor, destructor
	CDynamicMeshDX8();
	~CDynamicMeshDX8();

	// Initializes the dynamic mesh
	void Init( int nBufferId );

	// Sets the vertex format
	void SetVertexFormat_Impl( VertexFormat_t format, bool bHasVertexOverride, bool bHasIndexOverride );

	// Resets the state in case of a task switch
	void Reset();

	// Do I have enough room in the buffer?
	bool HasEnoughRoom( int nVertexCount, int nIndexCount ) const;

	// returns the # of indices
	int IndexCount_Impl( ) const;

	// Locks the mesh
	void LockMesh_Impl( int nVertexCount, int nIndexCount, MeshDesc_t& desc, MeshBuffersAllocationSettings_t *pSettings = 0 );

	// Unlocks the mesh
	void UnlockMesh_Impl( int nVertexCount, int nIndexCount, MeshDesc_t& desc );

	// Override vertex + index buffer
	void OverrideVertexBuffer( CVertexBuffer *pStaticVertexBuffer );
	void OverrideIndexBuffer( CIndexBuffer *pStaticIndexBuffer );

	// Do I need to reset the vertex format?
	bool NeedsVertexFormatReset(VertexFormat_t fmt) const;

	// Draws it						   
	void Draw_Impl( int nFirstIndex, int nIndexCount );
	void DrawModulated_Impl( const Vector4D &diffuseModulation, int nFirstIndex, int nIndexCount );
	void MarkAsDrawn_Impl() { m_HasDrawn = true; }
	// Simply draws what's been buffered up immediately, without state change 
	void DrawSinglePassImmediately();

	// Operation to do pre-lock
	void PreLock();

	bool IsDynamic_Impl() const { return true; }

private:
	// Resets buffering state
	void ResetVertexAndIndexCounts();

	void DrawInternal( const Vector4D *pVecDiffuseModulation, int nFirstIndex, int nIndexCount );

	// Buffer Id
	int m_nBufferId;

	// total queued vertices
	int m_TotalVertices;
	int	m_TotalIndices;

	// the first vertex and index since the last draw
	int m_nFirstVertex;
	int m_FirstIndex;

	// Have we drawn since the last lock?
	bool m_HasDrawn;

	// Any overrides?
	bool m_VertexOverride;
	bool m_IndexOverride;
};


//-----------------------------------------------------------------------------
// A mesh that stores temporary vertex data in the correct format (for modification)
//-----------------------------------------------------------------------------
class CTempMeshDX8 : public CBaseMeshDX8
{
	template < std::meta::info, const auto & > friend struct ks::closed_set;
	friend class IVertexBuffer;
	friend class IIndexBuffer;
	friend class IMesh;
	friend class CMeshBase;
public:
	using CBaseMeshDX8::Draw;
	using CBaseMeshDX8::ModifyBegin;
	using CBaseMeshDX8::ModifyEnd;
	// constructor, destructor
	CTempMeshDX8( bool isDynamic );
	~CTempMeshDX8();

	// Sets the material
	void SetVertexFormat_Impl( VertexFormat_t format, bool bHasVertexOverride, bool bHasIndexOverride );

	// Locks/unlocks the mesh
	void LockMesh_Impl( int nVertexCount, int nIndexCount, MeshDesc_t &desc, MeshBuffersAllocationSettings_t *pSettings = 0 );
	void UnlockMesh_Impl( int nVertexCount, int nIndexCount, MeshDesc_t &desc );

	// Locks mesh for modifying
	void ModifyBeginEx_Impl( bool bReadOnly, int nFirstVertex, int nVertexCount, int nFirstIndex, int nIndexCount, MeshDesc_t& desc );
	void MeshModifyBegin_Impl( int nFirstVertex, int nVertexCount, int nFirstIndex, int nIndexCount, MeshDesc_t& desc );
	void MeshModifyEnd_Impl( MeshDesc_t& desc );

	// Number of indices + vertices
	int VertexCount_Impl() const;
	int IndexCount_Impl() const;
	bool IsDynamic_Impl() const;

	// Sets the primitive type
	void SetPrimitiveType_Impl( MaterialPrimitiveType_t type );
	MaterialPrimitiveType_t GetPrimitiveType() const;

	// Using tessellation for subd surfaces?
	TessellationMode_t GetTessellationType() const { return TESSELLATION_MODE_DISABLED; }

	// Begins a pass
	void BeginPass_Impl( );

	void DrawPrims_Impl( const unsigned char *pInstanceCommandBuffer ) {}

	// Draws a single pass
	void RenderPass_Impl( const unsigned char *pInstanceCommandBuffer );

	void HandleLateCreation() 
	{ 
		contract_assert( !"TBD - CTempMeshDX8::HandleLateCreation()" ); 
	}

	// Draws the entire beast
	void Draw_Impl( int nFirstIndex, int nIndexCount );
	void DrawModulated_Impl( const Vector4D &diffuseModulation, int nFirstIndex, int nIndexCount );

	void CopyToMeshBuilder_Impl( 
		int iStartVert,		// Which vertices to copy.
		int nVerts, 
		int iStartIndex,	// Which indices to copy.
		int nIndices, 
		int indexOffset,	// This is added to each index.
		CMeshBuilder &builder );
private:
	// Selection mode 
	void TestSelection( );
	void ClipTriangle( D3DXVECTOR3 **ppVert, float zNear, D3DXMATRIX &proj );
	void DrawInternal( const Vector4D *pVecDiffuseModulation, int nFirstIndex, int nIndexCount );

	CDynamicMeshDX8 *GetDynamicMesh();

	ks::aligned_vector< unsigned char, 32 > m_VertexData;
	std::vector< unsigned short > m_IndexData;

	unsigned short m_VertexSize;
	MaterialPrimitiveType_t m_Type;
	int m_LockedVerts;
	int m_LockedIndices;
	bool m_IsDynamic;

	// Used in rendering sub-parts of the mesh
	static unsigned int s_NumIndices;
	static unsigned int s_FirstIndex;

};


