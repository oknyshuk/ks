// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation
// Copyright (c) 2026 oknyshuk

import ks.core.basetypes;
import ks.core.dbg;
import ks.core.platform;
import ks.core.threadtools;
import ks.core.types;
import ks.math.compressed_vector;
import ks.math.lightdesc;
import ks.math.vector;
import ks.math.vector4d;
import ks.math.vmatrix;
import ks.platform;
import ks.tier1.exprevaluator;
import ks.tier1.iappsystem;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import ks.tier1.keyvalues;
import ks.tier1.strtools;
#include "materialsystem/imaterialsystem.h"
#include "IHardwareConfigInternal.h"
#include "shadersystem.h"
#include "shaderapi/ishaderutil.h"
#include "shaderapi/ishaderapi.h"
#include "materialsystem/imesh.h"
import std;
#include "materialsystem/idebugtextureinfo.h"
#include "materialsystem/ivballoctracker.h"
#include "materialsystem/deformations.h"
#include "../cmatqueuedmesh.h"

//-----------------------------------------------------------------------------
// The empty mesh
//-----------------------------------------------------------------------------
class CEmptyMesh : public IMesh
{
	template < std::meta::info, const auto & > friend struct ks::closed_set;
public:
	friend class IVertexBuffer;
	friend class IIndexBuffer;
	friend class IMesh;
	CEmptyMesh( bool bIsDynamic );
	~CEmptyMesh();

	// FIXME: Make this work! Unsupported methods of IIndexBuffer + IVertexBuffer
	bool IndexLock_Impl( int nMaxIndexCount, bool bAppend, IndexDesc_t& desc );
	void IndexUnlock_Impl( int nWrittenIndexCount, IndexDesc_t& desc );
	void IndexModifyBegin_Impl( bool bReadOnly, int nFirstIndex, int nIndexCount, IndexDesc_t& desc );
	void IndexModifyEnd_Impl( IndexDesc_t& desc );
	void IndexSpew_Impl( int nIndexCount, const IndexDesc_t & desc );
	void IndexValidateData_Impl( int nIndexCount, const IndexDesc_t &desc );
	bool Lock_Impl( int nVertexCount, bool bAppend, VertexDesc_t &desc );
	void Unlock_Impl( int nVertexCount, VertexDesc_t &desc );
	void Spew_Impl( int nVertexCount, const VertexDesc_t &desc );
	void ValidateData_Impl( int nVertexCount, const VertexDesc_t & desc );
	bool IsDynamic_Impl() const { return m_bIsDynamic; }
	void BeginCastBuffer_Impl( VertexFormat_t format ) {}
	void IndexBeginCastBuffer_Impl( MaterialIndexFormat_t format ) {}
	void EndCastBuffer_Impl( ) {}
	int GetRoomRemaining_Impl() const { return 0; }
	MaterialIndexFormat_t IndexFormat_Impl() const { return MATERIAL_INDEX_FORMAT_UNKNOWN; }

	void LockMesh_Impl( int numVerts, int numIndices, MeshDesc_t& desc, MeshBuffersAllocationSettings_t *pSettings = 0 );
	void UnlockMesh_Impl( int numVerts, int numIndices, MeshDesc_t& desc );

	void ModifyBeginEx_Impl( bool bReadOnly, int firstVertex, int numVerts, int firstIndex, int numIndices, MeshDesc_t& desc );
	void MeshModifyBegin_Impl( int firstVertex, int numVerts, int firstIndex, int numIndices, MeshDesc_t& desc );
	void MeshModifyEnd_Impl( MeshDesc_t& desc );

	// returns the # of vertices (static meshes only)
	int  VertexCount_Impl() const;

	// Sets the primitive type
	void SetPrimitiveType_Impl( MaterialPrimitiveType_t type );
	 
	// Draws the entire mesh
	void Draw_Impl(int firstIndex, int numIndices);
	void DrawModulated_Impl( const Vector4D &vecDiffuseModulation, int firstIndex, int numIndices) {}

	void Draw_Impl(CPrimList *pPrims, int nPrims);

	// Copy verts and/or indices to a mesh builder. This only works for temp meshes!
	void CopyToMeshBuilder_Impl( 
		int iStartVert,		// Which vertices to copy.
		int nVerts, 
		int iStartIndex,	// Which indices to copy.
		int nIndices, 
		int indexOffset,	// This is added to each index.
		CMeshBuilder &builder );

	// Spews the mesh data
	void MeshSpew_Impl( int numVerts, int numIndices, const MeshDesc_t & desc );

	void MeshValidateData_Impl( int numVerts, int numIndices, const MeshDesc_t & desc );

	// gets the associated material
	IMaterial* GetMaterial();

	void SetColorMesh_Impl( IMesh *pColorMesh, int nVertexOffset )
	{
	}


	int IndexCount_Impl() const
	{
		return 0;
	}

	void SetFlexMesh_Impl( IMesh *pMesh, int nVertexOffset ) {}

	void DisableFlexMesh_Impl() {}

	void MarkAsDrawn_Impl() {}

	VertexFormat_t GetVertexFormat_Impl() const { return VERTEX_POSITION; }

	IMesh *GetMesh_Impl()
	{
		return this;
	}

	unsigned int ComputeMemoryUsed_Impl() { return 0; }

	void * AccessRawHardwareDataStream_Impl( uint8 nRawStreamIndex, uint32 numBytes, uint32 uiFlags, void *pvContext ) { return nullptr; }

	ICachedPerFrameMeshData *GetCachedPerFrameMeshData_Impl() { return nullptr; }
	void ReconstructFromCachedPerFrameMeshData_Impl( ICachedPerFrameMeshData *pData ) {}

private:
	enum
	{
		VERTEX_BUFFER_SIZE = 1024 // * 1024
	};

	unsigned char* m_pVertexMemory;
	bool m_bIsDynamic;
};

// The closed sets of vertex and index buffers of this shader API; the material system's queued
// classes come first, so their kinds are the ones it gives them (cmatqueuedmesh.h).
inline constexpr std::meta::info kVertexBuffers[] = { ^^CMatQueuedMesh, ^^CEmptyMesh };
using VertexBufferKinds = ks::closed_set< ^^IVertexBuffer, kVertexBuffers >;
inline constexpr std::meta::info kIndexBuffers[] = { ^^CMatQueuedIndexBuffer, ^^CMatQueuedMesh, ^^CEmptyMesh };
using IndexBufferKinds = ks::closed_set< ^^IIndexBuffer, kIndexBuffers >;
static_assert( VertexBufferKinds::kind_of< CMatQueuedMesh > == QueuedVertexBufferKinds::kind_of< CMatQueuedMesh > );
static_assert( IndexBufferKinds::kind_of< CMatQueuedMesh > == QueuedIndexBufferKinds::kind_of< CMatQueuedMesh > );
static_assert( IndexBufferKinds::kind_of< CMatQueuedIndexBuffer > == QueuedIndexBufferKinds::kind_of< CMatQueuedIndexBuffer > );

#include "../imesh_dispatch.h"


//-----------------------------------------------------------------------------
// The empty shader shadow
//-----------------------------------------------------------------------------
class CShaderShadowEmpty final : public IShaderShadow
{
	friend IShaderShadow;

public:
	CShaderShadowEmpty();
	~CShaderShadowEmpty();

	// Sets the default *shadow* state

	// Methods related to depth buffering

	// Suppresses/activates color writing 

	// Methods related to alpha blending

	// Alpha testing

	// Wireframe/filled polygons

	// Back face culling
	
	// Indicates the vertex format for use with a vertex shader
	// The flags to pass in here come from the VertexFormatFlags_t enum
	// If pTexCoordDimensions is *not* specified, we assume all coordinates
	// are 2-dimensional
	
	// Per texture unit stuff

	// Separate alpha blending

	// Sets the vertex and pixel shaders

	// Convert from linear to gamma color space on writes to frame buffer.




	void ExecuteCommandBuffer( uint8 *pBuf ) 
	{
	}
	
	// Alpha to coverage
	
	void SetShadowDepthFiltering( Sampler_t stage )
	{
	}




	bool m_IsTranslucent;
	bool m_ForceOpaque;
	bool m_IsAlphaTested;
	bool m_bIsDepthWriteEnabled;
	bool m_bUsesVertexAndPixelShaders;
};

// Every IShaderShadow in this program is s_ShaderShadow, so the downcast is valid.
static CShaderShadowEmpty &Self( IShaderShadow *p ) { return static_cast<CShaderShadowEmpty &>( *p ); }
static const CShaderShadowEmpty &Self( const IShaderShadow *p ) { return static_cast<const CShaderShadowEmpty &>( *p ); }

void IShaderShadow::EnableTexture( Sampler_t stage, bool bEnable )
{
	
}

void IShaderShadow::EnableVertexTexture( VertexTextureSampler_t stage, bool bEnable )
{
	
}

void IShaderShadow::EnableSRGBWrite( bool bEnable )
{
	}

void IShaderShadow::EnableSRGBRead( Sampler_t stage, bool bEnable )
{
	}

void IShaderShadow::FogMode( ShaderFogMode_t fogMode, bool bVertexFog )
{
	}

void IShaderShadow::DisableFogGammaCorrection( bool bDisable )
{
	}

void IShaderShadow::BlendOp( ShaderBlendOp_t blendOp )
{
	}

void IShaderShadow::BlendOpSeparateAlpha( ShaderBlendOp_t blendOp )
{
	}

float IShaderShadow::GetLightMapScaleFactor( void ) const
{
		return 1.0;
	}



//-----------------------------------------------------------------------------
// The DX8 implementation of the shader device
//-----------------------------------------------------------------------------
class CShaderDeviceEmpty final : public IShaderDevice
{
	friend IShaderDevice;

public:
	CShaderDeviceEmpty() : m_DynamicMesh( true ), m_Mesh( false ) {}

	// Methods of IShaderDevice


private:
	CEmptyMesh m_Mesh;
	CEmptyMesh m_DynamicMesh;
};

// Every IShaderDevice in this program is s_ShaderDeviceEmpty, so the downcast is valid.
static CShaderDeviceEmpty &Self( IShaderDevice *p ) { return static_cast<CShaderDeviceEmpty &>( *p ); }
static const CShaderDeviceEmpty &Self( const IShaderDevice *p ) { return static_cast<const CShaderDeviceEmpty &>( *p ); }

int IShaderDevice::GetCurrentAdapter() const
{
	return 0;
}

bool IShaderDevice::IsUsingGraphics() const
{
	return false;
}

ImageFormat IShaderDevice::GetBackBufferFormat() const
{
	return IMAGE_FORMAT_RGB888;
}

const AspectRatioInfo_t &IShaderDevice::GetAspectRatioInfo( void ) const
{
		static AspectRatioInfo_t dummy;
		return dummy;
	}

int IShaderDevice::StencilBufferBits() const
{
	return 0;
}

bool IShaderDevice::IsAAEnabled() const
{
	return false;
}

void IShaderDevice::Present( )
{
	
}

IShaderBuffer*IShaderDevice::CompileShader( const char *pProgram, std::size_t nBufLen, const char *pShaderVersion )
{
	return nullptr;
}

VertexShaderHandle_t IShaderDevice::CreateVertexShader( IShaderBuffer* pShaderBuffer )
{
	return VERTEX_SHADER_HANDLE_INVALID;
}

void IShaderDevice::DestroyVertexShader( VertexShaderHandle_t hShader )
{
	
}

GeometryShaderHandle_t IShaderDevice::CreateGeometryShader( IShaderBuffer* pShaderBuffer )
{
	return GEOMETRY_SHADER_HANDLE_INVALID;
}

void IShaderDevice::DestroyGeometryShader( GeometryShaderHandle_t hShader )
{
	
}

PixelShaderHandle_t IShaderDevice::CreatePixelShader( IShaderBuffer* pShaderBuffer )
{
	return PIXEL_SHADER_HANDLE_INVALID;
}

void IShaderDevice::DestroyPixelShader( PixelShaderHandle_t hShader )
{
	
}

void IShaderDevice::SetHardwareGammaRamp( float fGamma, float fGammaTVRangeMin, float fGammaTVRangeMax, float fGammaTVExponent, bool bTVEnabled )
{
	
}

void IShaderDevice::EnableNonInteractiveMode( MaterialNonInteractiveMode_t mode, ShaderNonInteractiveInfo_t *pInfo )
{
	
}

void IShaderDevice::RefreshFrontBufferNonInteractive( )
{
	
}

void IShaderDevice::HandleThreadEvent( uint32 threadEvent )
{
	
}

void IShaderDevice::OnDebugEvent( const char *pEvent)
{
	
}


static CShaderDeviceEmpty s_ShaderDeviceEmpty;


//-----------------------------------------------------------------------------
// The DX8 implementation of the shader device
//-----------------------------------------------------------------------------
// Stateless; the members of IShaderDeviceMgr are defined below and further down.
class CShaderDeviceMgrEmpty final : public IShaderDeviceMgr
{
};

void IShaderDeviceMgr::AddModeChangeCallback( ShaderModeChangeCallbackFunc_t func )
{
	
}

void IShaderDeviceMgr::RemoveModeChangeCallback( ShaderModeChangeCallbackFunc_t func )
{
	
}

void IShaderDeviceMgr::AddDeviceDependentObject( IShaderDeviceDependentObject *pObject )
{
	
}

void IShaderDeviceMgr::RemoveDeviceDependentObject( IShaderDeviceDependentObject *pObject )
{
	
}


static CShaderDeviceMgrEmpty s_ShaderDeviceMgrEmpty;


//-----------------------------------------------------------------------------
// The DX8 implementation of the shader API
//-----------------------------------------------------------------------------
class CShaderAPIEmpty final : public IShaderAPI, public IDebugTextureInfo
{
	friend IShaderDynamicAPI;
	friend IShaderAPI;
	friend IDebugTextureInfo;

public:
	// constructor, destructor
	CShaderAPIEmpty( );
	~CShaderAPIEmpty();

	// IDebugTextureInfo implementation.
public:

	KeyValues* GetDebugTextureList() { return nullptr; }

	// Methods of IShaderDynamicAPI


	// Get the dimensions of the current render target

	// Get the current viewport


	// Methods of IShaderAPI
public:
	void ClearBuffersEx( bool bClearRed, bool bClearGreen, bool bClearBlue, bool bClearAlpha,
		unsigned char r, unsigned char g, unsigned char b, unsigned char a );	


	// Used to clear the transition table when we know it's become invalid.

	// Sets the mode...


	// Called when the dx support level has changed


	// Sets the default *dynamic* state

	// Returns the snapshot id for the shader state

	// Returns true if the state snapshot is transparent

	// Gets the vertex format for a set of snapshot ids

	// Gets the vertex format for a set of snapshot ids

	// Begins a rendering pass that uses a state snapshot

	// Uses a state snapshot
	void UseSnapshot( StateSnapshot_t snapshot );

	// Use this to get the mesh builder that allows us to modify vertex data
	CMeshBuilder* GetVertexModifyBuilder();

	// Sets the lights




	// Set the number of bone weights

	// Gets the dynamic mesh; note that you've got to render the mesh
	// before calling this function a second time. Clients should *not*
	// call DestroyStaticMesh on the mesh returned by this call.


	// Renders a single pass of a material

	// stuff related to matrix stacks

	// Fog methods...
	void FogMode( MaterialFogMode_t fogMode );
	void FogColor3f( float r, float g, float b );
	void FogColor3fv( float const* rgb );
	void FogColor3ub( unsigned char r, unsigned char g, unsigned char b );
	void FogColor3ubv( unsigned char const* rgb );




	
	// We use smaller dynamic VBs during level transitions, to free up memory

	// Get stats on GPU memory usage

	// Sets the vertex and pixel shaders

	// Sets the constant register for vertex and pixel shaders


	// Gamma<->Linear conversions according to the video hardware we're running on

	//Set's the linear->gamma conversion textures to use for this hardware for both srgb writes enabled and disabled(identity)

	// Cull mode

	// Force writes only when z matches. . . useful for stenciling things out
	// by rendering the desired Z values ahead of time.

	// Forces Z buffering on or off

	// Sets the shade mode

	// Binds a particular material to render with

	// Returns the nearest supported format

	// Sets the texture state




	// Indicates we're going to be modifying this texture
	// TexImage2D, TexSubImage2D, TexWrap, TexMinFilter, and TexMagFilter
	// all use the texture specified by this function.

	// Texture management methods

	



	// These are bound to the texture, not the texture environment

	// Create a multi-frame texture (equivalent to calling "CreateTexture" multiple times, but more efficient)

	// stuff that isn't to be used from within a shader

	// Selection mode methods



	// Can we download textures?

	// Board-independent calls, here to unify how shaders set state
	// Implementations should chain back to IMaterialSystem->BindTexture(), etc.

	// Use this to begin and end the frame

	// returns current time

	// Get the current camera position in world space.

	// Members of IMaterialSystemHardwareConfig
	bool HasDestAlphaBuffer() const;
	bool HasStencilBuffer() const;
	bool SupportsCompressedTextures() const;




	int  GetTextureStageCount() const;
	int	 NumBooleanVertexShaderConstants() const;
	int	 NumIntegerVertexShaderConstants() const;
	bool SupportsHardwareLighting() const;
	int	 MaxBlendMatrices() const;
	int	 MaxBlendMatrixIndices() const;


	// This is the max dx support level supported by the card

	

	void RecordString( const char *pStr );


	// Gets the lightmap dimensions


	// Setup standard vertex shader constants (that don't change)
	// This needs to be called anytime that overbright changes.
	
	// Level of anisotropic filtering

	bool SupportsColorOnSecondStream() const
	{
		return false;
	}
	bool SupportsStaticPlusDynamicLighting() const
	{
		return false;
	}
	void SetDefaultDynamicState()
	{
	}
	void CommitPixelShaderLighting( int pshReg )
	{
	}













	// Binds a standard texture






	
	
	void SetCascadedShadowMapping( bool bEnable )
	{
		bEnable;
	}





	





	int GetVertexTextureCount() const
	{
		return 0;
	}



	// Sets morph target factors

	// NOTE: Stuff after this is added after shipping HL2.



	// For dealing with device lost in cases where SwapBuffers isn't called all the time (Hammer)


	// Lets the shader know about the full-screen texture so it can 







	// Methods related to stencil



	// Returns the max possible vertices + indices to render in a single draw call





	// Hooks for firing PIX events from outside the Material System...








// ------------ New Vertex/Index Buffer interface ----------------------------
// ------------ End ----------------------------

	int  GetVertexBufferCompression( void ) const { return 0; };

	bool IsDX10Card() const { return false; };




	// for shaders to set vertex shader constants. returns a packed state which can be used to set the dynamic combo




	

	

	void Printf( char *fmt, ... ) {}
	
	void SpinPresent( uint nFrames ){}



private:
	enum
	{
		TRANSLUCENT = 0x1,
		ALPHATESTED = 0x2,
		VERTEX_AND_PIXEL_SHADERS = 0x4,
		DEPTHWRITE = 0x8,
	};

	CEmptyMesh m_Mesh;




};

// Every IShaderDynamicAPI / IDebugTextureInfo in this program is a base of g_ShaderAPIEmpty, so the downcasts are valid.
static CShaderAPIEmpty &Self( IShaderDynamicAPI *p ) { return static_cast<CShaderAPIEmpty &>( *p ); }
static const CShaderAPIEmpty &Self( const IShaderDynamicAPI *p ) { return static_cast<const CShaderAPIEmpty &>( *p ); }
static CShaderAPIEmpty &Self( IDebugTextureInfo *p ) { return static_cast<CShaderAPIEmpty &>( *p ); }

bool IDebugTextureInfo::IsDebugTextureListFresh( int numFramesAllowed)
{
	return false;
}

bool IDebugTextureInfo::SetDebugTextureRendering( bool bEnable )
{
	return false;
}

void IDebugTextureInfo::EnableDebugTextureList( bool bEnable )
{
	
}

void IDebugTextureInfo::EnableGetAllTextures( bool bEnable )
{
	
}

KeyValues*IDebugTextureInfo::LockDebugTextureList( void )
{
	return nullptr;
}

void IDebugTextureInfo::UnlockDebugTextureList( void )
{
	
}

int IDebugTextureInfo::GetTextureMemoryUsed( IDebugTextureInfo::TextureMemoryType eTextureMemory )
{
	return 0;
}

void IShaderDynamicAPI::SetVertexShaderViewProj()
{
	
}

void IShaderDynamicAPI::UpdateVertexShaderMatrix( int m )
{
	
}

void IShaderDynamicAPI::SetVertexShaderModelViewProjAndModelView()
{
	
}

void IShaderDynamicAPI::SetVertexShaderCameraPos()
{
	
}

bool IShaderDynamicAPI::SetSkinningMatrices( const MeshInstanceData_t &instance )
{
	return false;
}

void IShaderAPI::BeginGeneratingCSMs()
{
	
}

void IShaderAPI::EndGeneratingCSMs()
{
	
}

void IShaderAPI::PerpareForCascadeDraw( int cascade, float fShadowSlopeScaleDepthBias, float fShadowDepthBias )
{
	
}

void IShaderDynamicAPI::GetBackBufferDimensions( int& width, int& height ) const
{
		s_ShaderDeviceEmpty.GetBackBufferDimensions( width, height );
	}

const AspectRatioInfo_t &IShaderDynamicAPI::GetAspectRatioInfo( void ) const
{
		static AspectRatioInfo_t dummy;
		return dummy;
	}

void IShaderDynamicAPI::GetCurrentRenderTargetDimensions( int& nWidth, int& nHeight ) const
{
		s_ShaderDeviceEmpty.GetBackBufferDimensions( nWidth, nHeight );
	}

void IShaderDynamicAPI::GetCurrentViewport( int& nX, int& nY, int& nWidth, int& nHeight ) const
{
		nX = 0;
		nY = 0;
		s_ShaderDeviceEmpty.GetBackBufferDimensions( nWidth, nHeight );
	}

void IShaderDynamicAPI::GetCurrentColorCorrection( ShaderColorCorrectionInfo_t* pInfo )
{
		pInfo->m_bIsEnabled = false;
		pInfo->m_nLookupCount = 0;
		pInfo->m_flDefaultWeight = 0.0f;
	}

void IShaderAPI::BindVertexShader( VertexShaderHandle_t hVertexShader )
{
	
}

void IShaderAPI::BindGeometryShader( GeometryShaderHandle_t hGeometryShader )
{
	
}

void IShaderAPI::BindPixelShader( PixelShaderHandle_t hPixelShader )
{
	
}

void IShaderAPI::SetRasterState( const ShaderRasterState_t& state )
{
	
}

void IShaderDynamicAPI::MarkUnusedVertexFields( unsigned int nFlags, int nTexCoordCount, bool *pUnusedTexCoords )
{
	
}

bool IShaderAPI::OwnGPUResources( bool bEnable )
{
	return false;
}

void IShaderAPI::OnPresent( void )
{
	
}

bool IShaderAPI::SetMode( void* hwnd, int nAdapter, const ShaderDeviceInfo_t &info )
{
		return true;
	}

void IShaderAPI::ChangeVideoMode( const ShaderDeviceInfo_t &info )
{
	}

void IShaderAPI::DXSupportLevelChanged( int nDXLevel )
{
	
}

void IShaderAPI::EnableUserClipTransformOverride( bool bEnable )
{
	
}

void IShaderAPI::UserClipTransform( const VMatrix &worldToView )
{
	
}

void IShaderAPI::SetLightingState( const MaterialLightingState_t &state )
{
	
}

void IShaderAPI::CopyRenderTargetToTexture( ShaderAPITextureHandle_t texID )
{
	
}

void IShaderAPI::CopyRenderTargetToTextureEx( ShaderAPITextureHandle_t texID, int nRenderTargetID, Rect_t *pSrcRect, Rect_t *pDstRect )
{
	
}

void IShaderAPI::CopyTextureToRenderTargetEx( int nRenderTargetID, ShaderAPITextureHandle_t textureHandle, Rect_t *pSrcRect, Rect_t *pDstRect )
{
	}

void IShaderAPI::LoadBoneMatrix( int boneIndex, const float *m )
{
	
}

void IShaderAPI::SetRenderTarget( ShaderAPITextureHandle_t colorTextureHandle, ShaderAPITextureHandle_t depthTextureHandle )
{
	}

void IShaderAPI::SetRenderTargetEx( int nRenderTargetID, ShaderAPITextureHandle_t colorTextureHandle, ShaderAPITextureHandle_t depthTextureHandle )
{
	}

void*IShaderAPI::GetD3DTexturePtr( ShaderAPITextureHandle_t hTexture )
{
	return nullptr;
}

bool IShaderDynamicAPI::IsStandardTextureHandleValid( StandardTextureId_t textureId )
{
	return false;
}

void IShaderAPI::SetStandardVertexShaderConstants( float fOverbright )
{
	}

ShaderAPIOcclusionQuery_t IShaderAPI::CreateOcclusionQueryObject( void )
{
		return INVALID_SHADERAPI_OCCLUSION_QUERY_HANDLE;
	}

void IShaderAPI::DestroyOcclusionQueryObject( ShaderAPIOcclusionQuery_t handle )
{
	}

void IShaderAPI::BeginOcclusionQueryDrawing( ShaderAPIOcclusionQuery_t handle )
{
	}

void IShaderAPI::EndOcclusionQueryDrawing( ShaderAPIOcclusionQuery_t handle )
{
	}

int IShaderAPI::OcclusionQuery_GetNumPixelsRendered( ShaderAPIOcclusionQuery_t handle, bool bFlush )
{
		return 0;
	}

void IShaderAPI::AcquireThreadOwnership()
{
	
}

void IShaderAPI::ReleaseThreadOwnership()
{
	
}

void IShaderAPI::EnableBuffer2FramesAhead( bool bEnable )
{
	
}

void IShaderDynamicAPI::SetDepthFeatheringShaderConstants( int iConstant, float fDepthBlendScale )
{
	
}

TessellationMode_t IShaderDynamicAPI::GetTessellationMode() const
{
	return TESSELLATION_MODE_DISABLED;
}

void IShaderDynamicAPI::SetPixelShaderFogParams( int reg )
{
	
}

bool IShaderDynamicAPI::InFlashlightMode() const
{
		return false;
	}

bool IShaderDynamicAPI::IsRenderingPaint() const
{
		return false;
	}

bool IShaderDynamicAPI::InEditorMode() const
{
		return false;
	}

void IShaderDynamicAPI::BindStandardTexture( Sampler_t stage, TextureBindFlags_t nBindFlags, StandardTextureId_t id )
{
	}

void IShaderDynamicAPI::BindStandardVertexTexture( VertexTextureSampler_t stage, StandardTextureId_t id )
{
	}

void IShaderDynamicAPI::GetStandardTextureDimensions( int *pWidth, int *pHeight, StandardTextureId_t id )
{
		*pWidth = *pHeight = 0;
	}

float IShaderDynamicAPI::GetSubDHeight()
{
		return 0.0f;
	}

bool IShaderDynamicAPI::IsStereoActiveThisFrame() const
{
		return false;
	}

void IShaderAPI::SetFlashlightState( const FlashlightState_t &state, const VMatrix &worldToTexture )
{
	}

void IShaderAPI::SetFlashlightStateEx( const FlashlightState_t &state, const VMatrix &worldToTexture, ITexture *pFlashlightDepthTexture )
{
	}

bool IShaderDynamicAPI::IsCascadedShadowMapping() const
{
		return false;
	}

void IShaderAPI::SetCascadedShadowMappingState( const CascadedShadowMappingState_t &state, ITexture *pDepthTextureAtlas )
{
		state, pDepthTextureAtlas;
	}

const CascadedShadowMappingState_t &IShaderDynamicAPI::GetCascadedShadowMappingState( ITexture **pDepthTextureAtlas, bool bLightMapScale) const
{
		static CascadedShadowMappingState_t dummyState;
		return dummyState;
	}

const FlashlightState_t &IShaderDynamicAPI::GetFlashlightState( VMatrix &worldToTexture ) const
{
		static FlashlightState_t  blah;
		return blah;
	}

const FlashlightState_t &IShaderDynamicAPI::GetFlashlightStateEx( VMatrix &worldToTexture, ITexture **pFlashlightDepthTexture ) const
{
		static FlashlightState_t  blah;
		return blah;
	}

void IShaderDynamicAPI::GetFlashlightShaderInfo( bool *pShadowsEnabled, bool *pUberLight ) const
{
		*pShadowsEnabled = false;
		*pUberLight = false;
	}

float IShaderDynamicAPI::GetFlashlightAmbientOcclusion( ) const
{
	return 1.0f;
}

void IShaderAPI::ClearVertexAndPixelShaderRefCounts()
{
	}

void IShaderAPI::PurgeUnusedVertexAndPixelShaders()
{
	}

void IShaderAPI::DrawInstances( int nCount, const MeshInstanceData_t *pInstanceData )
{
	
}

void IShaderAPI::SetFlexWeights( int nFirstWeight, int nCount, const MorphWeight_t* pWeights )
{
	}

ITexture *IShaderDynamicAPI::GetRenderTargetEx( int nRenderTargetID ) const
{
		return nullptr;
	}

void IShaderDynamicAPI::SetToneMappingScaleLinear( const Vector &scale )
{
	}

const Vector &IShaderDynamicAPI::GetToneMappingScaleLinear( void ) const
{
		static Vector dummy;
		return dummy;
	}

void IShaderAPI::HandleDeviceLost()
{
	}

void IShaderAPI::EnableLinearColorSpaceFrameBuffer( bool bEnable )
{
	}

void IShaderAPI::SetFullScreenTextureHandle( ShaderAPITextureHandle_t h )
{
	}

void IShaderDynamicAPI::SetFloatRenderingParameter(int parm_number, float value)
{
	}

void IShaderDynamicAPI::SetIntRenderingParameter(int parm_number, int value)
{
	}

void IShaderAPI::SetTextureRenderingParameter(int parm_number, ITexture *pTexture)
{
	}

void IShaderDynamicAPI::SetVectorRenderingParameter(int parm_number, Vector const &value)
{
	}

float IShaderDynamicAPI::GetFloatRenderingParameter(int parm_number) const
{
		return 0;
	}

int IShaderDynamicAPI::GetIntRenderingParameter(int parm_number) const
{
		return 0;
	}

ITexture *IShaderDynamicAPI::GetTextureRenderingParameter(int parm_number) const
{
		return nullptr;
	}

Vector IShaderDynamicAPI::GetVectorRenderingParameter(int parm_number) const
{
		return Vector(0,0,0);
	}

void IShaderAPI::SetStencilState( const ShaderStencilState_t &state )
{
	}

void IShaderAPI::ClearStencilBufferRectangle( int xmin, int ymin, int xmax, int ymax,int value)
{
	}

void IShaderAPI::GetMaxToRender( IMesh *pMesh, bool bMaxUntilFlush, int *pMaxVerts, int *pMaxIndices )
{
		*pMaxVerts = 32768;
		*pMaxIndices = 32768;
	}

int IShaderAPI::GetMaxVerticesToRender( IMaterial *pMaterial )
{
		return 32768;
	}

int IShaderAPI::GetMaxIndicesToRender( )
{
		return 32768;
	}

int IShaderAPI::CompareSnapshots( StateSnapshot_t snapshot0, StateSnapshot_t snapshot1 )
{
	return 0;
}

void IShaderAPI::DisableAllLocalLights()
{
	
}

bool IShaderAPI::SupportsMSAAMode( int nMSAAMode )
{
	return false;
}

bool IShaderAPI::SupportsCSAAMode( int nNumSamples, int nQualityLevel )
{
	return false;
}

void IShaderAPI::BeginPIXEvent( unsigned long color, const char *szName )
{
	
}

void IShaderAPI::EndPIXEvent()
{
	
}

void IShaderAPI::SetPIXMarker( unsigned long color, const char *szName )
{
	
}

void IShaderAPI::ComputeVertexDescription( unsigned char* pBuffer, VertexFormat_t vertexFormat, MeshDesc_t& desc ) const
{
	
}

int IShaderAPI::VertexFormatSize( VertexFormat_t vertexFormat ) const
{
	return 0;
}

void IShaderAPI::SetShadowDepthBiasFactors( float fShadowSlopeScaleDepthBias, float fShadowDepthBias )
{
	
}

void IShaderAPI::SetDisallowAccess( bool )
{
	
}

void IShaderAPI::EnableShaderShaderMutex( bool )
{
	
}

void IShaderAPI::ShaderLock()
{
	
}

void IShaderAPI::ShaderUnlock()
{
	
}

void IShaderAPI::BindVertexBuffer( int streamID, IVertexBuffer *pVertexBuffer, int nOffsetInBytes, int nFirstVertex, int nVertexCount, VertexFormat_t fmt, int nRepetitions1 )
{
	}

void IShaderAPI::BindIndexBuffer( IIndexBuffer *pIndexBuffer, int nOffsetInBytes )
{
	}

void IShaderAPI::Draw( MaterialPrimitiveType_t primitiveType, int firstIndex, int numIndices )
{
	}

bool IShaderDynamicAPI::ShouldWriteDepthToDestAlpha( void ) const
{
	return false;
}

void IShaderDynamicAPI::PushDeformation( const DeformationBase_t *pDeformation )
{
	}

void IShaderDynamicAPI::PopDeformation( )
{
	}

int IShaderDynamicAPI::GetNumActiveDeformations( ) const
{
		return 0;
	}

int IShaderDynamicAPI::GetPackedDeformationInformation( int nMaskOfUnderstoodDeformations,
										 float *pConstantValuesOut,
										 int nBufferSize,
										 int nMaximumDeformations,
										 int *pNumDefsOut ) const
{
		*pNumDefsOut = 0;
		return 0;
	}

void IShaderAPI::SetStandardTextureHandle(StandardTextureId_t,ShaderAPITextureHandle_t)
{
	}

void IShaderDynamicAPI::ExecuteCommandBuffer( uint8 *pData )
{
	}

void IShaderDynamicAPI::SetTextureFilterMode( Sampler_t sampler, TextureFilterMode_t nMode )
{
	}

void IShaderDynamicAPI::SetScreenSizeForVPOS( int pshReg )
{
	
}

void IShaderDynamicAPI::SetVSNearAndFarZ( int vshReg )
{
	
}

float IShaderDynamicAPI::GetFarZ()
{
	return 1000.0f;
}

void IShaderAPI::EnableSinglePassFlashlightMode( bool bEnable )
{
	
}

bool IShaderDynamicAPI::SinglePassFlashlightModeEnabled( void )
{
	return false;
}

void IShaderAPI::FlipCulling( bool bFlipCulling )
{
	
}

void IShaderAPI::UpdateGameTime( float flTime )
{
	
}

bool IShaderAPI::IsStereoSupported() const
{
	return false;
}

void IShaderAPI::UpdateStereoTexture( ShaderAPITextureHandle_t texHandle, bool *pStereoActiveThisFrame )
{
	
}

void IShaderAPI::SetSRGBWrite( bool bState )
{
	
}

void IShaderAPI::PrintfVA( char *fmt, std::va_list vargs )
{
	
}

float IShaderAPI::Knob( char *knobname, float *setvalue)
{
	return 0.0f;
}

void IShaderAPI::AddShaderComboInformation( const ShaderComboSemantics_t *pSemantics )
{
	
}

void IShaderAPI::AntiAliasingHint( int nHint )
{
	
}

void IShaderAPI::EnableAlphaToCoverage()
{
	
}

void IShaderAPI::DisableAlphaToCoverage()
{
	
}

float IShaderAPI::GetLightMapScaleFactor() const
{
	return 1.0f;
}

ShaderAPITextureHandle_t IShaderAPI::FindTexture( const char *pDebugName )
{
	return INVALID_SHADERAPI_TEXTURE_HANDLE;
}

void IShaderAPI::GetTextureDimensions( ShaderAPITextureHandle_t hTexture, int &nWidth, int &nHeight, int &nDepth )
{
	
}

ShaderAPITextureHandle_t IShaderAPI::GetStandardTextureHandle(StandardTextureId_t id)
{
	return INVALID_SHADERAPI_TEXTURE_HANDLE;
}


// The hardware config of the empty shader API holds no state; its members are defined below.
static class HardwareConfigEmpty final : public IHardwareConfigInternal {} s_HardwareConfig;

float IMaterialSystemHardwareConfig::GetLightMapScaleFactor() const
{
	return 1.0f;
}

void IMaterialSystemHardwareConfig::OverrideStreamOffsetSupport( bool bOverrideEnabled, bool bEnableSupport )
{
	
}

int IMaterialSystemHardwareConfig::GetMinDXSupportLevel() const
{
	return 90;
}





const char *IMaterialSystemHardwareConfig::GetShaderDLLName() const
{
		return "UNKNOWN";
	}

bool IMaterialSystemHardwareConfig::UseFastClipping() const
{
		return false;
	}

bool IMaterialSystemHardwareConfig::NeedsAAClamp() const
{
		return false;
	}

int IMaterialSystemHardwareConfig::MaxHWMorphBatchCount() const
{
	return 0;
}

bool IMaterialSystemHardwareConfig::SupportsHDR() const
{
		return false;
	}

HDRType_t IMaterialSystemHardwareConfig::GetHDRType() const
{
		return HDR_TYPE_NONE;
	}

HDRType_t IMaterialSystemHardwareConfig::GetHardwareHDRType() const
{
		return HDR_TYPE_NONE;
	}

bool IMaterialSystemHardwareConfig::NeedsATICentroidHack() const
{
		return false;
	}

bool IMaterialSystemHardwareConfig::SupportsStreamOffset() const
{
		return false;
	}

bool IMaterialSystemHardwareConfig::SupportsBorderColor() const
{
	return false;
}


float IMaterialSystemHardwareConfig::GetShadowDepthBias() const
{
	return 0.0f;
}

float IMaterialSystemHardwareConfig::GetShadowSlopeScaleDepthBias() const
{
	return 0.0f;
}

bool IMaterialSystemHardwareConfig::PreferZPrepass() const
{
	return false;
}

bool IMaterialSystemHardwareConfig::SuppressPixelShaderCentroidHackFixup() const
{
	return true;
}

bool IMaterialSystemHardwareConfig::PreferTexturesInHWMemory() const
{
	return false;
}

bool IMaterialSystemHardwareConfig::PreferHardwareSync() const
{
	return false;
}

bool IMaterialSystemHardwareConfig::IsUnsupported() const
{
	return false;
}

bool IMaterialSystemHardwareConfig::IsAAEnabled() const
{
		return false;
	}

int IMaterialSystemHardwareConfig::GetMaxVertexTextureDimension() const
{
		return 0;
	}

int IMaterialSystemHardwareConfig::MaxTextureDepth() const
{
		return 0;
	}

bool IMaterialSystemHardwareConfig::SupportsShadowDepthTextures() const
{
	return false;
}

bool IMaterialSystemHardwareConfig::SupportsFetch4() const
{
	return false;
}

int IMaterialSystemHardwareConfig::NeedsShaderSRGBConversion(void) const
{
	return 0;
}

bool IMaterialSystemHardwareConfig::UsesSRGBCorrectBlending() const
{
	return false;
}

bool IMaterialSystemHardwareConfig::HasFastVertexTextures() const
{
	return false;
}

bool IMaterialSystemHardwareConfig::ActualHasFastVertexTextures() const
{
	return false;
}

bool IMaterialSystemHardwareConfig::SupportsHDRMode( HDRType_t nMode ) const
{
	return false;
}

bool IMaterialSystemHardwareConfig::GetHDREnabled( void ) const
{
	return true;
}

void IMaterialSystemHardwareConfig::SetHDREnabled( bool bEnable )
{
	
}

bool IMaterialSystemHardwareConfig::SupportsCascadedShadowMapping() const
{
	return true;
}

CSMQualityMode_t IMaterialSystemHardwareConfig::GetCSMQuality() const
{
	return CSMQUALITY_VERY_LOW;
}

bool IMaterialSystemHardwareConfig::SupportsBilinearPCFSampling() const
{
	return true;
}

CSMShaderMode_t IMaterialSystemHardwareConfig::GetCSMShaderMode( CSMQualityMode_t nQualityLevel ) const
{
	nQualityLevel; return CSMSHADERMODE_LOW_OR_VERY_LOW;
}

void IMaterialSystemHardwareConfig::SetCSMAccurateBlending( bool bEnable )
{
	
}

bool IMaterialSystemHardwareConfig::GetCSMAccurateBlending() const
{
	return true;
}

bool IMaterialSystemHardwareConfig::SupportsResolveDepth() const
{
	return false;
}

bool IMaterialSystemHardwareConfig::HasFullResolutionDepthTexture() const
{
	return false;
}

ImageFormat IMaterialSystemHardwareConfig::GetShadowDepthTextureFormat() const
{
	return IMAGE_FORMAT_UNKNOWN;
}

ImageFormat IMaterialSystemHardwareConfig::GetHighPrecisionShadowDepthTextureFormat() const
{
	return IMAGE_FORMAT_UNKNOWN;
}

ImageFormat IMaterialSystemHardwareConfig::GetNullTextureFormat() const
{
	return IMAGE_FORMAT_UNKNOWN;
}



//-----------------------------------------------------------------------------
// Class Factory
//-----------------------------------------------------------------------------

static CShaderAPIEmpty g_ShaderAPIEmpty;
static CShaderShadowEmpty s_ShaderShadow;


//-----------------------------------------------------------------------------
// The main GL Shader util interface
//-----------------------------------------------------------------------------
extern IMaterialSystem* g_pShaderUtil;


// The empty shader API has no IVBAllocTracker (g_VBAllocTracker is null; callers check for it); these definitions
// only satisfy the linker.
void IVBAllocTracker::CountVB( void *, bool, int, int, VertexFormat_t ) {}
void IVBAllocTracker::UnCountVB( void * ) {}
bool IVBAllocTracker::TrackMeshAllocations( const char * ) { return false; }

IShaderDevice *g_pShaderDevice = &s_ShaderDeviceEmpty;
IShaderAPI *g_pShaderAPI = &g_ShaderAPIEmpty;
IShaderShadow *g_pShaderShadow = &s_ShaderShadow;
IShaderDeviceMgr *g_pShaderDeviceMgr = &s_ShaderDeviceMgrEmpty;
IHardwareConfigInternal *g_pHWConfig = &s_HardwareConfig;
IMaterialSystemHardwareConfig *g_pMaterialSystemHardwareConfig = &s_HardwareConfig;
IDebugTextureInfo *g_pMaterialSystemDebugTextureInfo = &g_ShaderAPIEmpty;
IVBAllocTracker *g_VBAllocTracker = nullptr;


//-----------------------------------------------------------------------------
//
// CShaderDeviceMgrEmpty
//
//-----------------------------------------------------------------------------
bool IShaderDeviceMgr::Connect()
{
	return true;
}

void IShaderDeviceMgr::Disconnect()
{
}

InitReturnVal_t IShaderDeviceMgr::Init()
{
	return INIT_OK;
}

void IShaderDeviceMgr::Shutdown()
{

}

// Sets the adapter
bool IShaderDeviceMgr::SetAdapter( int nAdapter, int nFlags )
{
	return true;
}

// FIXME: Is this a public interface? Might only need to be private to shaderapi
bool IShaderDeviceMgr::SetMode( void *hWnd, int nAdapter, const ShaderDeviceInfo_t& mode ) 
{
	return true;
}

// Gets the number of adapters...
int	 IShaderDeviceMgr::GetAdapterCount() const
{
	return 0;
}

bool IShaderDeviceMgr::GetRecommendedVideoConfig( int nAdapter, KeyValues *pKeyValues ) 
{
	return true;
}

bool IShaderDeviceMgr::GetRecommendedConfigurationInfo( int nAdapter, int nDXLevel, KeyValues *pKeyValues ) 
{
	return true;
}

// Returns info about each adapter
void IShaderDeviceMgr::GetAdapterInfo( int adapter, MaterialAdapterInfo_t& info ) const
{
	std::memset( &info, 0, sizeof( info ) );
	info.m_nDXSupportLevel = 90;
}

// Returns the number of modes
int	 IShaderDeviceMgr::GetModeCount( int nAdapter ) const
{
	return 0;
}

// Returns mode information..
void IShaderDeviceMgr::GetModeInfo( ShaderDisplayMode_t *pInfo, int nAdapter, int nMode ) const
{
}

void IShaderDeviceMgr::GetCurrentModeInfo( ShaderDisplayMode_t* pInfo, int nAdapter ) const
{
}


//-----------------------------------------------------------------------------
//
// Shader device empty
//
//-----------------------------------------------------------------------------
void IShaderDevice::GetWindowSize( int &width, int &height ) const
{
	width = 0;
	height = 0;
}

void IShaderDevice::GetBackBufferDimensions( int& width, int& height ) const
{
	width = 1024;
	height = 768;
}

// Use this to spew information about the 3D layer 
void IShaderDevice::SpewDriverInfo() const
{
	Warning("Empty shader\n");
}

// Creates/ destroys a child window
bool IShaderDevice::AddView( void* hwnd )
{
	return true;
}

void IShaderDevice::RemoveView( void* hwnd )
{
}

// Activates a view
void IShaderDevice::SetView( void* hwnd )
{
}

void IShaderDevice::ReleaseResources( bool bReleaseManagedResources /*= true*/ )
{
}

void IShaderDevice::ReacquireResources()
{
}

// Creates/destroys Mesh
IMesh* IShaderDevice::CreateStaticMesh( VertexFormat_t fmt, const char *pTextureBudgetGroup, IMaterial * pMaterial, VertexStreamSpec_t *pStreamSpec )
{
	auto &self = Self( this );
	return &self.m_Mesh;
}

void IShaderDevice::DestroyStaticMesh( IMesh* mesh )
{
}

// Creates/destroys static vertex + index buffers
IVertexBuffer *IShaderDevice::CreateVertexBuffer( ShaderBufferType_t type, VertexFormat_t fmt, int nVertexCount, const char *pTextureBudgetGroup )
{
	auto &self = Self( this );
	return ( type == SHADER_BUFFER_TYPE_STATIC || type == SHADER_BUFFER_TYPE_STATIC_TEMP ) ? &self.m_Mesh : &self.m_DynamicMesh;
}

void IShaderDevice::DestroyVertexBuffer( IVertexBuffer *pVertexBuffer )
{

}

IIndexBuffer *IShaderDevice::CreateIndexBuffer( ShaderBufferType_t bufferType, MaterialIndexFormat_t fmt, int nIndexCount, const char *pTextureBudgetGroup )
{
	auto &self = Self( this );
	switch( bufferType )
	{
	case SHADER_BUFFER_TYPE_STATIC:
	case SHADER_BUFFER_TYPE_STATIC_TEMP:
		return &self.m_Mesh;
	default:
		contract_assert( 0 );
	case SHADER_BUFFER_TYPE_DYNAMIC:
	case SHADER_BUFFER_TYPE_DYNAMIC_TEMP:
		return &self.m_DynamicMesh;
	}
}

void IShaderDevice::DestroyIndexBuffer( IIndexBuffer *pIndexBuffer )
{

}

IVertexBuffer *IShaderDevice::GetDynamicVertexBuffer( int streamID, VertexFormat_t vertexFormat, bool bBuffered )
{
	auto &self = Self( this );
	return &self.m_DynamicMesh;
}

IIndexBuffer *IShaderDevice::GetDynamicIndexBuffer()
{
	auto &self = Self( this );
	return &self.m_Mesh;
}



//-----------------------------------------------------------------------------
//
// The empty mesh...
//
//-----------------------------------------------------------------------------
CEmptyMesh::CEmptyMesh( bool bIsDynamic ) : IMesh( VertexBufferKinds::kind_of< CEmptyMesh >, IndexBufferKinds::kind_of< CEmptyMesh > ), m_bIsDynamic( bIsDynamic )
{
	m_pVertexMemory = new unsigned char[VERTEX_BUFFER_SIZE];
}

CEmptyMesh::~CEmptyMesh()
{
	delete[] m_pVertexMemory;
}

bool CEmptyMesh::IndexLock_Impl( int nMaxIndexCount, bool bAppend, IndexDesc_t& desc )
{
	static int s_BogusIndex;
	desc.m_pIndices = (unsigned short*)&s_BogusIndex;
	desc.m_nIndexSize = 0;
	desc.m_nFirstIndex = 0;
	desc.m_nOffset = 0;
	return true;
}

void CEmptyMesh::IndexUnlock_Impl( int nWrittenIndexCount, IndexDesc_t& desc )
{
}

void CEmptyMesh::IndexModifyBegin_Impl( bool bReadOnly, int nFirstIndex, int nIndexCount, IndexDesc_t& desc )
{
	IndexLock_Impl( nIndexCount, false, desc );
}

void CEmptyMesh::IndexModifyEnd_Impl( IndexDesc_t& desc )
{
}

void CEmptyMesh::IndexSpew_Impl( int nIndexCount, const IndexDesc_t & desc )
{
}

void CEmptyMesh::IndexValidateData_Impl( int nIndexCount, const IndexDesc_t &desc )
{
}

bool CEmptyMesh::Lock_Impl( int nVertexCount, bool bAppend, VertexDesc_t &desc )
{
	// Who cares about the data?
	desc.m_pPosition = (float*)m_pVertexMemory;
	desc.m_pNormal = (float*)m_pVertexMemory;
	desc.m_pColor = m_pVertexMemory;

	int i;
	for ( i = 0; i < VERTEX_MAX_TEXTURE_COORDINATES; ++i)
	{
		desc.m_pTexCoord[i] = (float*)m_pVertexMemory;
	}

	desc.m_pBoneWeight = (float*)m_pVertexMemory;
	desc.m_pBoneMatrixIndex = (unsigned char*)m_pVertexMemory;
	desc.m_pTangentS = (float*)m_pVertexMemory;
	desc.m_pTangentT = (float*)m_pVertexMemory;
	desc.m_pUserData = (float*)m_pVertexMemory;
	desc.m_pSpecular = m_pVertexMemory;
	desc.m_pWrinkle  = (float*)m_pVertexMemory;
	desc.m_NumBoneWeights = 2;

	desc.m_VertexSize_Position = 0;
	desc.m_VertexSize_BoneWeight = 0;
	desc.m_VertexSize_BoneMatrixIndex = 0;
	desc.m_VertexSize_Normal = 0;
	desc.m_VertexSize_Color = 0;
	for( i=0; i < VERTEX_MAX_TEXTURE_COORDINATES; i++ )
	{
		desc.m_VertexSize_TexCoord[i] = 0;
	}
	desc.m_VertexSize_TangentS = 0;
	desc.m_VertexSize_TangentT = 0;
	desc.m_VertexSize_UserData = 0;
	desc.m_VertexSize_Specular = 0;
	desc.m_VertexSize_Wrinkle = 0;
	desc.m_ActualVertexSize = 0;	// Size of the vertices.. Some of the m_VertexSize_ elements above

	desc.m_nFirstVertex = 0;
	desc.m_nOffset = 0;
	return true;
}

void CEmptyMesh::Unlock_Impl( int nVertexCount, VertexDesc_t &desc )
{
}

void CEmptyMesh::Spew_Impl( int nVertexCount, const VertexDesc_t &desc ) 
{
}

void CEmptyMesh::ValidateData_Impl( int nVertexCount, const VertexDesc_t & desc )
{
}

void CEmptyMesh::LockMesh_Impl( int numVerts, int numIndices, MeshDesc_t& desc, MeshBuffersAllocationSettings_t *pSettings )
{
	Lock_Impl( numVerts, false, *static_cast<VertexDesc_t*>( &desc ) );
	IndexLock_Impl( numIndices, false, *static_cast<IndexDesc_t*>( &desc ) );
}

void CEmptyMesh::UnlockMesh_Impl( int numVerts, int numIndices, MeshDesc_t& desc )
{
}

void CEmptyMesh::ModifyBeginEx_Impl( bool bReadOnly, int firstVertex, int numVerts, int firstIndex, int numIndices, MeshDesc_t& desc )
{
	Lock_Impl( numVerts, false, *static_cast<VertexDesc_t*>( &desc ) );
	IndexLock_Impl( numIndices, false, *static_cast<IndexDesc_t*>( &desc ) );
}

void CEmptyMesh::MeshModifyBegin_Impl( int firstVertex, int numVerts, int firstIndex, int numIndices, MeshDesc_t& desc )
{
	ModifyBeginEx( false, firstVertex, numVerts, firstIndex, numIndices, desc );
}

void CEmptyMesh::MeshModifyEnd_Impl( MeshDesc_t& desc )
{
}

// returns the # of vertices (static meshes only)
int CEmptyMesh::VertexCount_Impl() const
{
	return 0;
}

// Sets the primitive type
void CEmptyMesh::SetPrimitiveType_Impl( MaterialPrimitiveType_t type )
{
}

// Draws the entire mesh
void CEmptyMesh::Draw_Impl( int firstIndex, int numIndices )
{
}

void CEmptyMesh::Draw_Impl(CPrimList *pPrims, int nPrims)
{
}

// Copy verts and/or indices to a mesh builder. This only works for temp meshes!
void CEmptyMesh::CopyToMeshBuilder_Impl( 
	int iStartVert,		// Which vertices to copy.
	int nVerts, 
	int iStartIndex,	// Which indices to copy.
	int nIndices, 
	int indexOffset,	// This is added to each index.
	CMeshBuilder &builder )
{
}

// Spews the mesh data
void CEmptyMesh::MeshSpew_Impl( int numVerts, int numIndices, const MeshDesc_t & desc )
{
}

void CEmptyMesh::MeshValidateData_Impl( int numVerts, int numIndices, const MeshDesc_t & desc )
{
}

// gets the associated material
IMaterial* CEmptyMesh::GetMaterial()
{
	// umm. this don't work none
	contract_assert( 0 );
	return 0;
}

//-----------------------------------------------------------------------------
// The shader shadow interface
//-----------------------------------------------------------------------------
CShaderShadowEmpty::CShaderShadowEmpty()
{
	m_IsTranslucent = false;
	m_ForceOpaque = false;
	m_IsAlphaTested = false;
	m_bIsDepthWriteEnabled = true;
	m_bUsesVertexAndPixelShaders = false;
}

CShaderShadowEmpty::~CShaderShadowEmpty()
{
}

// Sets the default *shadow* state
void IShaderShadow::SetDefaultState()
{
	auto &self = Self( this );
	self.m_IsTranslucent = false;
	self.m_ForceOpaque = false;
	self.m_IsAlphaTested = false;
	self.m_bIsDepthWriteEnabled = true;
	self.m_bUsesVertexAndPixelShaders = false;
}

// Methods related to depth buffering
void IShaderShadow::DepthFunc( ShaderDepthFunc_t depthFunc )
{
}

void IShaderShadow::EnableDepthWrites( bool bEnable )
{
	auto &self = Self( this );
	self.m_bIsDepthWriteEnabled = bEnable;
}

void IShaderShadow::EnableDepthTest( bool bEnable )
{
}

void IShaderShadow::EnablePolyOffset( PolygonOffsetMode_t nOffsetMode )
{
}

// Suppresses/activates color writing 
void IShaderShadow::EnableColorWrites( bool bEnable )
{
}

// Suppresses/activates alpha writing 
void IShaderShadow::EnableAlphaWrites( bool bEnable )
{
}

// Methods related to alpha blending
void IShaderShadow::EnableBlending( bool bEnable )
{
	auto &self = Self( this );
	self.m_IsTranslucent = bEnable;
	self.m_ForceOpaque = false;
}

void IShaderShadow::EnableBlendingForceOpaque( bool bEnable )
{
	auto &self = Self( this );
	self.m_IsTranslucent = bEnable;
	self.m_ForceOpaque = true;
}

void IShaderShadow::BlendFunc( ShaderBlendFactor_t srcFactor, ShaderBlendFactor_t dstFactor )
{
}

// Alpha testing
void IShaderShadow::EnableAlphaTest( bool bEnable )
{
	auto &self = Self( this );
	self.m_IsAlphaTested = bEnable;
}

void IShaderShadow::AlphaFunc( ShaderAlphaFunc_t alphaFunc, float alphaRef /* [0-1] */ )
{
}


// Wireframe/filled polygons
void IShaderShadow::PolyMode( ShaderPolyModeFace_t face, ShaderPolyMode_t polyMode )
{
}


// Back face culling
void IShaderShadow::EnableCulling( bool bEnable )
{
}


// Alpha to coverage
void IShaderShadow::EnableAlphaToCoverage( bool bEnable )
{
}

// Indicates the vertex format for use with a vertex shader
// The flags to pass in here come from the VertexFormatFlags_t enum
// If pTexCoordDimensions is *not* specified, we assume all coordinates
// are 2-dimensional
void IShaderShadow::VertexShaderVertexFormat( unsigned int nFlags, 
												   int nTexCoordCount,
												   int* pTexCoordDimensions,
												   int nUserDataSize )
{
}

// Sets the vertex and pixel shaders
void IShaderShadow::SetVertexShader( const char *pShaderName, int vshIndex )
{
	auto &self = Self( this );
	self.m_bUsesVertexAndPixelShaders = ( pShaderName != nullptr );
}

void IShaderShadow::EnableBlendingSeparateAlpha( bool bEnable )
{
}
void IShaderShadow::SetPixelShader( const char *pShaderName, int pshIndex )
{
	auto &self = Self( this );
	self.m_bUsesVertexAndPixelShaders = ( pShaderName != nullptr );
}

void IShaderShadow::BlendFuncSeparateAlpha( ShaderBlendFactor_t srcFactor, ShaderBlendFactor_t dstFactor )
{
}



//-----------------------------------------------------------------------------
//
// Shader API Empty
//
//-----------------------------------------------------------------------------

//-----------------------------------------------------------------------------
// Constructor, destructor
//-----------------------------------------------------------------------------

CShaderAPIEmpty::CShaderAPIEmpty()  : m_Mesh( false )
{
}

CShaderAPIEmpty::~CShaderAPIEmpty()
{
}


bool IShaderAPI::DoRenderTargetsNeedSeparateDepthBuffer() const
{
	return false;
}

// Can we download textures?
bool IShaderAPI::CanDownloadTextures() const
{
	return false;
}

// Used to clear the transition table when we know it's become invalid.
void IShaderAPI::ClearSnapshots()
{
}

// Members of IMaterialSystemHardwareConfig
bool CShaderAPIEmpty::HasDestAlphaBuffer() const
{
	return false;
}

bool CShaderAPIEmpty::HasStencilBuffer() const
{
	return false;
}

int IMaterialSystemHardwareConfig::MaxViewports() const
{
	return 1;
}

ShadowFilterMode_t IMaterialSystemHardwareConfig::GetShadowFilterMode( bool bForceLowQualityShadows, bool bPS30 ) const
{
	bForceLowQualityShadows;
	bPS30;
	return SHADOWFILTERMODE_DEFAULT;
}

int IMaterialSystemHardwareConfig::StencilBufferBits() const
{
	return 0;
}

int IMaterialSystemHardwareConfig::GetFrameBufferColorDepth() const
{
	return 0;
}

int  IMaterialSystemHardwareConfig::GetSamplerCount() const
{
	return 4;
}


int IMaterialSystemHardwareConfig::GetVertexSamplerCount() const
{
	return 0;
}


bool IMaterialSystemHardwareConfig::HasSetDeviceGammaRamp() const
{
	return false;
}

bool CShaderAPIEmpty::SupportsCompressedTextures() const
{
	return false;
}

bool IMaterialSystemHardwareConfig::SupportsStaticControlFlow() const
{
	return true;
}

VertexCompressionType_t IMaterialSystemHardwareConfig::SupportsCompressedVertices() const
{
	return VERTEX_COMPRESSION_NONE;
}

int  IMaterialSystemHardwareConfig::MaximumAnisotropicLevel() const
{
	return 0;
}

void IShaderAPI::SetAnisotropicLevel( int nAnisotropyLevel )
{
}

int  IMaterialSystemHardwareConfig::MaxTextureWidth() const
{
	// Should be big enough to cover all cases
	return 16384;
}

int  IMaterialSystemHardwareConfig::MaxTextureHeight() const
{
	// Should be big enough to cover all cases
	return 16384;
}

int  IMaterialSystemHardwareConfig::MaxTextureAspectRatio() const
{
	// Should be big enough to cover all cases
	return 16384;
}


int	 IMaterialSystemHardwareConfig::TextureMemorySize() const
{
	// fake it
	return 1024 * 1024 * 1024;
}

int  IMaterialSystemHardwareConfig::GetDXSupportLevel() const 
{
	return 95; 
}

bool IMaterialSystemHardwareConfig::SupportsMipmappedCubemaps() const
{
	return true;
}

int	 IMaterialSystemHardwareConfig::NumVertexShaderConstants() const
{
	return 128;
}

int	 CShaderAPIEmpty::NumBooleanVertexShaderConstants() const
{
	return 0;
}

int	 CShaderAPIEmpty::NumIntegerVertexShaderConstants() const
{
	return 0;
}

int	 IMaterialSystemHardwareConfig::NumPixelShaderConstants() const
{
	return 8;
}

int	 IMaterialSystemHardwareConfig::MaxNumLights() const
{
	return 4;
}

// This is the max dx support level supported by the card
int	IMaterialSystemHardwareConfig::GetMaxDXSupportLevel() const
{
	return 90;
}

int	 IMaterialSystemHardwareConfig::MaxVertexShaderBlendMatrices() const
{
	return 0;
}

int	IMaterialSystemHardwareConfig::MaxUserClipPlanes() const
{
	return 0;
}

bool IMaterialSystemHardwareConfig::SpecifiesFogColorInLinearSpace() const
{
	return false;
}

bool IMaterialSystemHardwareConfig::SupportsSRGB() const
{
	return false;
}

bool IMaterialSystemHardwareConfig::FakeSRGBWrite() const
{
	return false;
}

bool IMaterialSystemHardwareConfig::CanDoSRGBReadFromRTs() const
{
	return true;
}

bool IMaterialSystemHardwareConfig::SupportsGLMixedSizeTargets() const
{
	return false;
}

const char *IHardwareConfigInternal::GetHWSpecificShaderDLLName() const
{
	return 0;
}

// Sets the default *dynamic* state
void IShaderDynamicAPI::SetDefaultState()
{
}


// Returns the snapshot id for the shader state
StateSnapshot_t	 IShaderAPI::TakeSnapshot( )
{
	auto &self = Self( this );
	StateSnapshot_t id = 0;
	if (s_ShaderShadow.m_IsTranslucent && !s_ShaderShadow.m_ForceOpaque)
		id |= self.TRANSLUCENT;
	if (s_ShaderShadow.m_IsAlphaTested)
		id |= self.ALPHATESTED;
	if (s_ShaderShadow.m_bUsesVertexAndPixelShaders)
		id |= self.VERTEX_AND_PIXEL_SHADERS;
	if (s_ShaderShadow.m_bIsDepthWriteEnabled)
		id |= self.DEPTHWRITE;
	return id;
}

// Returns true if the state snapshot is transparent
bool IShaderAPI::IsTranslucent( StateSnapshot_t id ) const
{
	auto &self = Self( this );
	return (id & self.TRANSLUCENT) != 0; 
}

bool IShaderAPI::IsAlphaTested( StateSnapshot_t id ) const
{
	auto &self = Self( this );
	return (id & self.ALPHATESTED) != 0; 
}

bool IShaderAPI::IsDepthWriteEnabled( StateSnapshot_t id ) const
{
	auto &self = Self( this );
	return (id & self.DEPTHWRITE) != 0; 
}

bool IShaderAPI::UsesVertexAndPixelShaders( StateSnapshot_t id ) const
{
	auto &self = Self( this );
	return (id & self.VERTEX_AND_PIXEL_SHADERS) != 0; 
}

// Gets the vertex format for a set of snapshot ids
VertexFormat_t IShaderAPI::ComputeVertexFormat( int numSnapshots, StateSnapshot_t* pIds ) const
{
	return 0;
}

// Gets the vertex format for a set of snapshot ids
VertexFormat_t IShaderAPI::ComputeVertexUsage( int numSnapshots, StateSnapshot_t* pIds ) const
{
	return 0;
}

// Uses a state snapshot
void CShaderAPIEmpty::UseSnapshot( StateSnapshot_t snapshot )
{
}

// The shade mode
void IShaderAPI::ShadeMode( ShaderShadeMode_t mode )
{
}

// Binds a particular material to render with
void IShaderAPI::Bind( IMaterial* pMaterial )
{
}

// Cull mode
void IShaderAPI::CullMode( MaterialCullMode_t cullMode )
{
}

void IShaderAPI::FlipCullMode( void )
{
}

void IShaderAPI::ForceDepthFuncEquals( bool bEnable )
{
}

// Forces Z buffering on or off
void IShaderAPI::OverrideDepthEnable( bool bEnable, bool bDepthWriteEnable, bool bDepthTestEnable )
{
}

void IShaderAPI::OverrideAlphaWriteEnable( bool bOverrideEnable, bool bAlphaWriteEnable )
{
}

void IShaderAPI::OverrideColorWriteEnable( bool bOverrideEnable, bool bColorWriteEnable )
{
}

//legacy fast clipping linkage
void IShaderAPI::SetHeightClipZ( float z )
{
}

void IShaderAPI::SetHeightClipMode( enum MaterialHeightClipMode_t heightClipMode )
{
}

// Sets the lights
void IShaderAPI::SetLights( int nCount, const LightDesc_t *pDesc )
{
}

// Sets lighting origin for the current model
void IShaderAPI::SetLightingOrigin( Vector vLightingOrigin )
{
}

void IShaderAPI::SetAmbientLightCube( Vector4D cube[6] )
{
}

// Gets the lightmap dimensions
void IShaderDynamicAPI::GetLightmapDimensions( int *w, int *h )
{
	g_pShaderUtil->GetLightmapDimensions( w, h );
}

// Gets the dynamic mesh; note that you've got to render the mesh
// before calling this function a second time. Clients should *not*
// call DestroyStaticMesh on the mesh returned by this call.
IMesh* IShaderAPI::GetDynamicMesh( IMaterial* pMaterial, int nHWSkinBoneCount, bool buffered, IMesh* pVertexOverride, IMesh* pIndexOverride )
{
	auto &self = Self( this );
	return &self.m_Mesh;
}

IMesh* IShaderAPI::GetDynamicMeshEx( IMaterial* pMaterial, VertexFormat_t fmt, int nHWSkinBoneCount, bool buffered, IMesh* pVertexOverride, IMesh* pIndexOverride )
{
	auto &self = Self( this );
	return &self.m_Mesh;
}

IMesh* IShaderAPI::GetFlexMesh()
{
	auto &self = Self( this );
	return &self.m_Mesh;
}

// Begins a rendering pass that uses a state snapshot
void IShaderAPI::BeginPass( StateSnapshot_t snapshot  )
{
}

// Renders a single pass of a material
void IShaderAPI::RenderPass( const unsigned char *pInstanceCommandBuffer, int nPass, int nPassCount )
{
}

// stuff related to matrix stacks
void IShaderAPI::MatrixMode( MaterialMatrixMode_t matrixMode )
{
}

void IShaderAPI::PushMatrix()
{
}

void IShaderAPI::PopMatrix()
{
}

void IShaderAPI::LoadMatrix( float *m )
{
}

void IShaderAPI::MultMatrix( float *m )
{
}

void IShaderAPI::MultMatrixLocal( float *m )
{
}

void IShaderDynamicAPI::GetActualProjectionMatrix( float *pMatrix )
{
}

void IShaderDynamicAPI::GetMatrix( MaterialMatrixMode_t matrixMode, float *dst )
{
}

void IShaderAPI::LoadIdentity( void )
{
}

void IShaderAPI::LoadCameraToWorld( void )
{
}

void IShaderAPI::Ortho( double left, double top, double right, double bottom, double zNear, double zFar )
{
}

void IShaderAPI::PerspectiveX( double fovx, double aspect, double zNear, double zFar )
{
}

void IShaderAPI::PerspectiveOffCenterX( double fovx, double aspect, double zNear, double zFar, double bottom, double top, double left, double right )
{
}

void IShaderAPI::PickMatrix( int x, int y, int width, int height )
{
}

void IShaderAPI::Rotate( float angle, float x, float y, float z )
{
}

void IShaderAPI::Translate( float x, float y, float z )
{
}

void IShaderAPI::Scale( float x, float y, float z )
{
}

void IShaderAPI::ScaleXY( float x, float y )
{
}

// Fog methods...
void CShaderAPIEmpty::FogMode( MaterialFogMode_t fogMode )
{
}

void IShaderAPI::FogStart( float fStart )
{
}

void IShaderAPI::FogEnd( float fEnd )
{
}

void IShaderAPI::SetFogZ( float fogZ )
{
}
	
void IShaderAPI::FogMaxDensity( float flMaxDensity )
{
}

void IShaderAPI::GetFogDistances( float *fStart, float *fEnd, float *fFogZ )
{
}


void IShaderAPI::SceneFogColor3ub( unsigned char r, unsigned char g, unsigned char b )
{
}


void IShaderAPI::SceneFogMode( MaterialFogMode_t fogMode )
{
}

void IShaderDynamicAPI::GetSceneFogColor( unsigned char *rgb )
{
}

MaterialFogMode_t IShaderDynamicAPI::GetSceneFogMode( )
{
	return MATERIAL_FOG_NONE;
}

int IShaderDynamicAPI::GetPixelFogCombo( )
{
	return 0;
}

void CShaderAPIEmpty::FogColor3f( float r, float g, float b )
{
}

void CShaderAPIEmpty::FogColor3fv( float const* rgb )
{
}

void CShaderAPIEmpty::FogColor3ub( unsigned char r, unsigned char g, unsigned char b )
{
}

void CShaderAPIEmpty::FogColor3ubv( unsigned char const* rgb )
{
}

void IShaderAPI::SetViewports( int nCount, const ShaderViewport_t* pViewports, bool setImmediately /* = false*/ )
{
}

int IShaderAPI::GetViewports( ShaderViewport_t* pViewports, int nMax ) const
{
	return 1;
}

// Sets the vertex and pixel shaders
void IShaderDynamicAPI::SetVertexShaderIndex( int vshIndex )
{
}

void IShaderDynamicAPI::SetPixelShaderIndex( int pshIndex )
{
}

// Sets the constant registers for vertex and pixel shaders
void IShaderDynamicAPI::SetVertexShaderConstant( int var, float const* pVec, int numConst, bool bForce )
{
}

void IShaderDynamicAPI::SetBooleanVertexShaderConstant( int var, BOOL const* pVec, int numConst, bool bForce )
{
}

void IShaderDynamicAPI::SetIntegerVertexShaderConstant( int var, int const* pVec, int numConst, bool bForce )
{
}

void IShaderDynamicAPI::SetPixelShaderConstant( int var, float const* pVec, int numConst, bool bForce )
{
}

void IShaderDynamicAPI::SetBooleanPixelShaderConstant( int var, BOOL const* pVec, int numBools, bool bForce )
{
}

void IShaderDynamicAPI::SetIntegerPixelShaderConstant( int var, int const* pVec, int numIntVecs, bool bForce )
{
}

void IShaderAPI::InvalidateDelayedShaderConstants( void )
{
}

float IShaderAPI::GammaToLinear_HardwareSpecific( float fGamma ) const
{
	return 0.0f;
}

float IShaderAPI::LinearToGamma_HardwareSpecific( float fLinear ) const
{
	return 0.0f;
}

void IShaderAPI::SetLinearToGammaConversionTextures( ShaderAPITextureHandle_t hSRGBWriteEnabledTexture, ShaderAPITextureHandle_t hIdentityTexture )
{
}


// Returns the nearest supported format
ImageFormat IShaderAPI::GetNearestSupportedFormat( ImageFormat fmt, bool bFilteringRequired /* = true */ ) const
{
	return fmt;
}

ImageFormat IShaderAPI::GetNearestRenderTargetFormat( ImageFormat fmt ) const
{
	return fmt;
}

// Sets the texture state
void IShaderDynamicAPI::BindTexture( Sampler_t stage, TextureBindFlags_t nBindFlags, ShaderAPITextureHandle_t textureHandle )
{
}

void IShaderAPI::BindVertexTexture( VertexTextureSampler_t vtSampler, ShaderAPITextureHandle_t textureHandle )
{
}

void IShaderAPI::ClearColor3ub( unsigned char r, unsigned char g, unsigned char b )
{
}

void IShaderAPI::ClearColor4ub( unsigned char r, unsigned char g, unsigned char b, unsigned char a )
{
}

// Indicates we're going to be modifying this texture
// TexImage2D, TexSubImage2D, TexWrap, TexMinFilter, and TexMagFilter
// all use the texture specified by this function.
void IShaderAPI::ModifyTexture( ShaderAPITextureHandle_t textureHandle )
{
}

// Texture management methods
void IShaderAPI::TexImage2D( int level, int cubeFace, ImageFormat dstFormat, int zOffset, int width, int height, 
						 ImageFormat srcFormat, bool bSrcIsTiled, void *imageData )
{
}

void IShaderAPI::TexSubImage2D( int level, int cubeFace, int xOffset, int yOffset, int zOffset, int width, int height,
						 ImageFormat srcFormat, int srcStride, bool bSrcIsTiled, void *imageData )
{
}

bool IShaderAPI::TexLock( int level, int cubeFaceID, int xOffset, int yOffset, 
								int width, int height, CPixelWriter& writer )
{
	return false;
}

void IShaderAPI::TexUnlock( )
{
}

void IShaderAPI::UpdateTexture( int xOffset, int yOffset, int w, int h, ShaderAPITextureHandle_t hDstTexture, ShaderAPITextureHandle_t hSrcTexture )
{
}
void *IShaderAPI::LockTex( ShaderAPITextureHandle_t hTexture )
{
	return nullptr;
}
void IShaderAPI::UnlockTex( ShaderAPITextureHandle_t hTexture )
{
}

// These are bound to the texture, not the texture environment
void IShaderAPI::TexMinFilter( ShaderTexFilterMode_t texFilterMode )
{
}

void IShaderAPI::TexMagFilter( ShaderTexFilterMode_t texFilterMode )
{
}

void IShaderAPI::TexWrap( ShaderTexCoordComponent_t coord, ShaderTexWrapMode_t wrapMode )
{
}

void IShaderAPI::TexSetPriority( int priority )
{
}

ShaderAPITextureHandle_t IShaderAPI::CreateTexture( 
	int width, 
	int height,
	int depth,
	ImageFormat dstImageFormat, 
	int numMipLevels, 
	int numCopies, 
	int flags, 
	const char *pDebugName,
	const char *pTextureGroupName )
{
	return 0;
}

// Create a multi-frame texture (equivalent to calling "CreateTexture" multiple times, but more efficient)
void IShaderAPI::CreateTextures( 
							ShaderAPITextureHandle_t *pHandles,
							int count,
							int width, 
							int height,
							int depth,
							ImageFormat dstImageFormat, 
							int numMipLevels, 
							int numCopies, 
							int flags, 
							const char *pDebugName,
							const char *pTextureGroupName )
{
	for ( int k = 0; k < count; ++ k )
		pHandles[ k ] = 0;
}


ShaderAPITextureHandle_t IShaderAPI::CreateDepthTexture( ImageFormat renderFormat, int width, int height, const char *pDebugName, bool bTexture, bool bAliasDepthTextureOverSceneDepthX360 )
{
	return 0;
}

void IShaderAPI::DeleteTexture( ShaderAPITextureHandle_t textureHandle )
{
}

bool IShaderAPI::IsTexture( ShaderAPITextureHandle_t textureHandle )
{
	return true;
}

bool IShaderAPI::IsTextureResident( ShaderAPITextureHandle_t textureHandle )
{
	return false;
}

// stuff that isn't to be used from within a shader
void IShaderAPI::ClearBuffers( bool bClearColor, bool bClearDepth, bool bClearStencil, int renderTargetWidth, int renderTargetHeight )
{
}

void CShaderAPIEmpty::ClearBuffersEx( bool bClearRed, bool bClearGreen, bool bClearBlue, bool bClearAlpha,
									unsigned char r, unsigned char g, unsigned char b, unsigned char a )
{

}

void IShaderAPI::ClearBuffersObeyStencil( bool bClearColor, bool bClearDepth )
{
}

void IShaderAPI::ClearBuffersObeyStencilEx( bool bClearColor, bool bClearAlpha, bool bClearDepth )
{
}

void IShaderAPI::PerformFullScreenStencilOperation( void )
{
}

void IShaderAPI::SetScissorRect( const int nLeft, const int nTop, const int nRight, const int nBottom, const bool bEnableScissor )
{
}

void IShaderAPI::ReadPixels( int x, int y, int width, int height, unsigned char *data, ImageFormat dstFormat, ITexture *pRenderTargetTexture )
{
}

void IShaderAPI::ReadPixelsAsync( int x, int y, int width, int height, unsigned char *data, ImageFormat dstFormat, ITexture *pRenderTargetTexture, CThreadEvent *pPixelsReadEvent )
{
}

void IShaderAPI::ReadPixelsAsyncGetResult( int x, int y, int width, int height, unsigned char *data, ImageFormat dstFormat, CThreadEvent *pGetResultEvent )
{
}

void IShaderAPI::ReadPixels( Rect_t *pSrcRect, Rect_t *pDstRect, unsigned char *data, ImageFormat dstFormat, int nDstStride )
{
}

void IShaderAPI::FlushHardware()
{
}

void IShaderAPI::ResetRenderState( bool bFullReset )
{
}

// Set the number of bone weights
void IShaderAPI::SetNumBoneWeights( int numBones )
{
}

void IShaderAPI::EnableHWMorphing( bool bEnable )
{
}

// Selection mode methods
int IShaderAPI::SelectionMode( bool selectionMode )
{
	return 0;
}

void IShaderAPI::SelectionBuffer( unsigned int* pBuffer, int size )
{
}

void IShaderAPI::ClearSelectionNames( )
{
}

void IShaderAPI::LoadSelectionName( int name )
{
}

void IShaderAPI::PushSelectionName( int name )
{
}

void IShaderAPI::PopSelectionName()
{
}


// Use this to get the mesh builder that allows us to modify vertex data
CMeshBuilder* CShaderAPIEmpty::GetVertexModifyBuilder()
{
	return 0;
}

// Board-independent calls, here to unify how shaders set state
// Implementations should chain back to IMaterialSystem->BindTexture(), etc.

// Use this to begin and end the frame
void IShaderAPI::BeginFrame()
{
}

void IShaderAPI::EndFrame()
{
}

// returns the current time in seconds....
double IShaderDynamicAPI::CurrentTime() const
{
	return Plat_FloatTime();
}

// Get the current camera position in world space.
void IShaderDynamicAPI::GetWorldSpaceCameraPosition( float* pPos ) const
{
}

void IShaderDynamicAPI::GetWorldSpaceCameraDirection( float* pDir ) const
{
}

void IShaderAPI::ForceHardwareSync( void )
{
}

void IShaderAPI::SetClipPlane( int index, const float *pPlane )
{
}

void IShaderAPI::EnableClipPlane( int index, bool bEnable )
{
}

void IShaderAPI::SetFastClipPlane( const float *pPlane )
{
}

void IShaderAPI::EnableFastClip( bool bEnable )
{
}

int IShaderDynamicAPI::GetCurrentNumBones( void ) const
{
	return 0;
}

bool IShaderDynamicAPI::IsHWMorphingEnabled( void ) const
{
	return false;
}

void IShaderDynamicAPI::GetDX9LightState( LightState_t *state ) const
{
	state->m_nNumLights = 0;
	state->m_bAmbientLight = false;
	state->m_bStaticLight = false;
	state->m_bStaticLightIndirectOnly = false;
}

MaterialFogMode_t IShaderDynamicAPI::GetCurrentFogType( void ) const
{
	contract_assert( 0 ); // deprecated
	return MATERIAL_FOG_NONE;
}

void CShaderAPIEmpty::RecordString( const char *pStr )
{
}

bool IMaterialSystemHardwareConfig::ReadPixelsFromFrontBuffer() const
{
	return true;
}

bool IMaterialSystemHardwareConfig::PreferDynamicTextures() const
{
	return false;
}

int  IShaderAPI::GetCurrentDynamicVBSize( void )
{
	return 0;
}

void IShaderAPI::DestroyVertexBuffers( bool bExitingLevel )
{
}

void IShaderAPI::EvictManagedResources()
{
}

void IShaderAPI::GetGPUMemoryStats( GPUMemoryStats &stats )
{
}

void IShaderAPI::SyncToken( const char *pToken )
{
}
