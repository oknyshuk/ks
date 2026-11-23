// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) Valve Corporation

import std;
import std.compat;

// HACK: Need ShellExecute for PSD updates

import ks.core.basetypes;
import ks.core.dbg;
import ks.core.mem;
import ks.core.memalloc;
import ks.core.platform;
import ks.core.scratcharena;
import ks.core.threadtools;
import ks.core.types;
import ks.core.vprof;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.polyhedron;
import ks.math.ssequaternion;
import ks.math.vector;
import ks.platform;
import ks.tier1.byte_reader;
import ks.tier1.convar;
import ks.tier1.exprevaluator;
import ks.tier1.iconvar;
import ks.tier1.interfaces;
import ks.tier1.intern_pool;
import ks.tier1.keyvalues;
import ks.tier1.kvpacker;
import ks.tier1.map_ops;
import ks.tier1.string_ops;
import ks.tier1.strtools;
import ks.tier1.timeutils;
import ks.tier1.uniqueid;
import ks.vstdlib.callqueue;
import ks.vstdlib.jobthread;
#include "shaderapi/ishaderapi.h"
#include "materialsystem_global.h"
#include "itextureinternal.h"
#include "bitmap/imageformat.h"
#include "bitmap/tgaloader.h"
#include "bitmap/tgawriter.h"
#include "colorspace.h"
#include "IHardwareConfigInternal.h"
#include "filesystem.h"
#include "vtf/vtf.h"
#include "materialsystem/materialsystem_config.h"
#include "texturemanager.h"
#include "pixelwriter.h"
#include "tier2/fileutils.h"
#include "filesystem.h"
#include "tier2/tier2.h"
#include "ifilelist.h"
#include "datacache/imdlcache.h"


#include "cmaterialsystem.h"

// this allows the command line to force the "all mips" flag to on for all textures
bool g_bForceTextureAllMips = false;

inline constexpr char TEXTURE_FNAME_EXTENSION[] = ".vtf";
inline constexpr char TEXTURE_FNAME_EXTENSION_NORMAL[] = "_normal"".vtf";
inline constexpr auto TEXTURE_FNAME_EXTENSION_LEN = ( sizeof( TEXTURE_FNAME_EXTENSION ) - 1 );

ConVar mat_spewalloc( "mat_spewalloc", "0", FCVAR_ARCHIVE );

ConVar mat_exclude_async_update( "mat_exclude_async_update", "1" );

extern CMaterialSystem g_MaterialSystem;

//-----------------------------------------------------------------------------
// Internal texture flags
//-----------------------------------------------------------------------------
enum InternalTextureFlags
{
	TEXTUREFLAGSINTERNAL_ERROR				= 0x00000001,
	TEXTUREFLAGSINTERNAL_ALLOCATED			= 0x00000002,
	TEXTUREFLAGSINTERNAL_PRELOADED			= 0x00000004, // CONSOLE:	textures that went through the preload process
	TEXTUREFLAGSINTERNAL_QUEUEDLOAD			= 0x00000008, // CONSOLE:	load using the queued loader
	TEXTUREFLAGSINTERNAL_EXCLUDED			= 0x00000020, // actual exclusion state
	TEXTUREFLAGSINTERNAL_SHOULDEXCLUDE		= 0x00000040, // desired exclusion state
	TEXTUREFLAGSINTERNAL_TEMPRENDERTARGET	= 0x00000080, // 360:		should only allocate texture bits upon first resolve, destroy at level end
	TEXTUREFLAGSINTERNAL_CACHEABLE			= 0x00000100, // 360:		candidate for cacheing
	TEXTUREFLAGSINTERNAL_REDUCED            = 0x00000200, // CONSOLE: true dimensions forced smaller (i.e. exclusion)
	TEXTUREFLAGSINTERNAL_TEMPEXCLUDED		= 0x00000400, // actual temporary exclusion state
	TEXTUREFLAGSINTERNAL_SHOULDTEMPEXCLUDE	= 0x00000800, // desired temporary exclusion state	
	TEXTUREFLAGSINTERNAL_TEMPEXCLUDE_UPDATE = 0x00001000, // private state bit used by temp exclusions
	TEXTUREFLAGSINTERNAL_FORCED_TO_EXCLUDE  = 0x00002000, // private state bit used to track/undo an artifical exclusion
	TEXTUREFLAGSINTERNAL_ASYNC_DONE			= 0x00004000, // async download for texture is done
};

//-----------------------------------------------------------------------------
// Use Warning to show texture flags.
//-----------------------------------------------------------------------------
static void PrintFlags( unsigned int flags )
{
	if ( flags & TEXTUREFLAGS_NOMIP )
	{
		Warning( "TEXTUREFLAGS_NOMIP|" );
	}
	if ( flags & TEXTUREFLAGS_NOLOD )
	{
		Warning( "TEXTUREFLAGS_NOLOD|" );
	}
	if ( flags & TEXTUREFLAGS_POINTSAMPLE )
	{
		Warning( "TEXTUREFLAGS_POINTSAMPLE|" );
	}
	if ( flags & TEXTUREFLAGS_TRILINEAR )
	{
		Warning( "TEXTUREFLAGS_TRILINEAR|" );
	}
	if ( flags & TEXTUREFLAGS_CLAMPS )
	{
		Warning( "TEXTUREFLAGS_CLAMPS|" );
	}
	if ( flags & TEXTUREFLAGS_CLAMPT )
	{
		Warning( "TEXTUREFLAGS_CLAMPT|" );
	}
	if ( flags & TEXTUREFLAGS_HINT_DXT5 )
	{
		Warning( "TEXTUREFLAGS_HINT_DXT5|" );
	}
	if ( flags & TEXTUREFLAGS_ANISOTROPIC )
	{
		Warning( "TEXTUREFLAGS_ANISOTROPIC|" );
	}
	if ( flags & TEXTUREFLAGS_PROCEDURAL )
	{
		Warning( "TEXTUREFLAGS_PROCEDURAL|" );
	}
	if ( flags & TEXTUREFLAGS_ALL_MIPS )
	{
		Warning( "TEXTUREFLAGS_ALL_MIPS|" );
	}
	if ( flags & TEXTUREFLAGS_MOST_MIPS )
	{
		Warning( "TEXTUREFLAGS_MOST_MIPS|" );
	}
	if ( flags & TEXTUREFLAGS_SINGLECOPY )
	{
		Warning( "TEXTUREFLAGS_SINGLECOPY|" );
	}
}


namespace TextureLodOverride
{
	struct OverrideInfo
	{
		OverrideInfo() : x( 0 ), y( 0 ) {}
		OverrideInfo( int8 x_, int8 y_ ) : x( x_ ), y( y_ ) {}
		int8 x, y;
	};

	// Override map
	typedef ks::idict< OverrideInfo > OverrideMap_t;
	OverrideMap_t s_OverrideMap;

	// Retrieves the override info adjustments
	OverrideInfo Get( char const *szName )
	{
		if ( const OverrideInfo *pInfo = ks::find_ptr( s_OverrideMap, szName ) )
			return *pInfo;
		else
			return OverrideInfo();
	}

	// Combines the existing override info adjustments with the given one
	void Add( char const *szName, OverrideInfo oi )
	{
		OverrideInfo oiex = Get( szName );
		oiex.x += oi.x;
		oiex.y += oi.y;
		s_OverrideMap[ szName ] = oiex;
	}

}; // end namespace TextureLodOverride


namespace TextureLodExclude
{
	typedef ks::idict< int > ExcludeMap_t;
	ExcludeMap_t s_ExcludeMap;

	int Get( char const *szName )
	{
		if ( const int *pExclude = ks::find_ptr( s_ExcludeMap, szName ) )
		{
			return *pExclude;
		}
		else
		{
			return -1;
		}
	}

	void Add( char const *szName, int iOverride )
	{
		s_ExcludeMap[ szName ] = iOverride;
	}
}; // end namespace TextureLodExclude





//-----------------------------------------------------------------------------
// Fixed-size allocator
//-----------------------------------------------------------------------------
//DEFINE_FIXEDSIZE_ALLOCATOR( ITexture, 1024, true );


//-----------------------------------------------------------------------------
// Static instance of VTF texture
//-----------------------------------------------------------------------------
static IVTFTexture *s_pVTFTexture = nullptr;
static IVTFTexture *s_pVTFAsyncTexture = nullptr;

static void *s_pOptimalReadBuffer = nullptr;
static int s_nOptimalReadBufferSize = 0;

//-----------------------------------------------------------------------------
// Class factory methods
//-----------------------------------------------------------------------------
ITexture *ITexture::CreateFileTexture( const char *pFileName, const char *pTextureGroupName )
{
	ITexture *pTex = new ITexture;
	pTex->InitFileTexture( pFileName, pTextureGroupName );
	return pTex;
}

ITexture *ITexture::CreateReferenceTextureFromHandle(
	const char *pTextureName,
	const char *pTextureGroupName,
	ShaderAPITextureHandle_t hTexture )
{
	ITexture *pTex = new ITexture;
	pTex->InitFromHandle( pTextureName, pTextureGroupName, hTexture );
	return pTex;
}

ITexture *ITexture::CreateProceduralTexture( 
	const char			*pTextureName, 
	const char			*pTextureGroupName, 
	int					w, 
	int					h, 
	int					d,
	ImageFormat			fmt, 
	int					nFlags )
{
	ITexture *pTex = new ITexture;
	pTex->InitProceduralTexture( pTextureName, pTextureGroupName, w, h, d, fmt, nFlags );
	pTex->IncrementReferenceCount();
	return pTex;
}

// GR - named RT
ITexture *ITexture::CreateRenderTarget( 
	const char *pRTName, 
	int w, 
	int h, 
	RenderTargetSizeMode_t sizeMode, 
	ImageFormat fmt, 
	RenderTargetType_t type, 
	unsigned int textureFlags, 
	unsigned int renderTargetFlags,
	bool bMultipleTargets )
{
	ITexture *pTex = new ITexture;
	pTex->m_bMultiTarget = bMultipleTargets;
	pTex->InitRenderTarget( pRTName, w, h, sizeMode, fmt, type, textureFlags, renderTargetFlags );

	return pTex;
}

//-----------------------------------------------------------------------------
// Rebuild and exisiting render target in place.
//-----------------------------------------------------------------------------
void ITexture::ChangeRenderTarget( 
	ITexture *pTex,
	int w,
	int	h,
	RenderTargetSizeMode_t sizeMode, 
	ImageFormat fmt, 
	RenderTargetType_t type, 
	unsigned int textureFlags, 
	unsigned int renderTargetFlags )
{
	pTex->ReleaseMemory();
	static_cast< ITexture * >(pTex)->InitRenderTarget( pTex->GetName(), w, h, sizeMode, fmt, type, textureFlags, renderTargetFlags );
}

//-----------------------------------------------------------------------------
// Constructor, destructor
//-----------------------------------------------------------------------------
ITexture::ITexture() : m_ImageFormat( IMAGE_FORMAT_UNKNOWN )
{
	m_nActualMipCount = 0;
	m_nMappingWidth = 0;
	m_nMappingHeight = 0;
	m_nMappingDepth = 1;
	m_nActualWidth = 0;
	m_nActualHeight = 0;
	m_nActualDepth = 1;
	m_nRefCount = 0;
	m_nFlags = 0;
	m_nInternalFlags = 0;
	m_pTextureHandles = nullptr;
	m_pTempTextureHandles = nullptr;
	m_nFrameCount = 0;
	VectorClear( m_vecReflectivity );
	m_pTextureRegenerator = nullptr;
	m_nOriginalRenderTargetType = NO_RENDER_TARGET;
	m_RenderTargetSizeMode = RT_SIZE_NO_CHANGE;
	m_nOriginalRTWidth = m_nOriginalRTHeight = 1;

	m_LowResImageWidth = 0;
	m_LowResImageHeight = 0;
	m_pLowResImage = nullptr;

	m_nDesiredDimensionLimit = 0;
	m_nDesiredTempDimensionLimit = 0;
	m_nActualDimensionLimit = 0;	
	m_hAsyncControl = nullptr;

	m_nMipSkipCount = 0;

#ifdef _DEBUG
	m_pDebugName = nullptr;
#endif
}

ITexture::~ITexture()
{
#ifdef _DEBUG
	if ( m_nRefCount != 0 )
	{
		Warning( "Reference Count(%d) != 0 in ~ITexture for texture \"%s\"\n", (int)m_nRefCount, m_Name.data() );
	}
	if ( m_pDebugName )
	{
		delete [] m_pDebugName;
	}
#endif

	Shutdown();
}


//-----------------------------------------------------------------------------
// Initializes the texture
//-----------------------------------------------------------------------------
void ITexture::Init( int w, int h, int d, ImageFormat fmt, int iFlags, int iFrameCount )
{
	contract_assert( iFrameCount > 0 );

	// This is necessary to prevent blowing away the allocated state,
	// which is necessary for the ReleaseTextureHandles call below to work.
	m_nInternalFlags &= ~TEXTUREFLAGSINTERNAL_ERROR;

	// free and release previous data
	// cannot change to new intialization parameters yet
	FreeShaderAPITextures();
	ReleaseTextureHandles();

	// update to new initialization parameters
	// these are the *desired* new values
	m_nMappingWidth = w;
	m_nMappingHeight = h;
	m_nMappingDepth = d;
	m_ImageFormat = fmt;
	m_nFrameCount = iFrameCount;
	// We don't know the actual width and height until we get it ready to render
	m_nActualWidth = m_nActualHeight = 0;
	m_nActualDepth = 1;
	m_nActualMipCount = 0;
	m_nFlags = iFlags;
	m_nMipSkipCount = 0;

	AllocateTextureHandles();
}


//-----------------------------------------------------------------------------
// Shuts down the texture
//-----------------------------------------------------------------------------
void ITexture::Shutdown()
{
	if ( m_bReference )
		return;
	// Clean up the low-res texture
	delete[] m_pLowResImage;
	m_pLowResImage = 0;

	FreeResourceData();

	// Frees the texture regen class
	if ( m_pTextureRegenerator )
	{
		m_pTextureRegenerator->Release();
		m_pTextureRegenerator = nullptr;
	}

	// This deletes the textures
	FreeShaderAPITextures();
	ReleaseTextureHandles();
}

void ITexture::ReleaseMemory()
{
	if ( m_bReference )
		return;
	FreeShaderAPITextures();
}

IVTFTexture *ITexture::GetScratchVTFTexture()
{
	if ( !s_pVTFTexture )
	{
		s_pVTFTexture = CreateVTFTexture();
	}
	return s_pVTFTexture;
}

IVTFTexture *ITexture::GetScratchVTFAsyncTexture()
{
	if (!s_pVTFAsyncTexture)
	{
		s_pVTFAsyncTexture = CreateVTFTexture();
	}
	return s_pVTFAsyncTexture;
}

//-----------------------------------------------------------------------------
// Get an optimal read buffer, persists and avoids excessive allocations
//-----------------------------------------------------------------------------
int ITexture::GetOptimalReadBuffer( FileHandle_t hFile, int nSize, std::span< std::byte > &optimalBuffer )
{
	// get an optimal read buffer, only resize if necessary
	int minSize = false ? 0 : 2 * 1024 * 1024;	// 360 has no min, PC uses 2MB min to avoid fragmentation
	nSize = std::max(nSize, minSize);
	int nBytesOptimalRead = g_pFullFileSystem->GetOptimalReadSize( hFile, nSize );
	if ( nBytesOptimalRead > s_nOptimalReadBufferSize )
	{
		FreeOptimalReadBuffer( 0 );

		s_nOptimalReadBufferSize = nBytesOptimalRead;
		s_pOptimalReadBuffer = g_pFullFileSystem->AllocOptimalReadBuffer( hFile, nSize );
		if ( mat_spewalloc.GetBool() )
		{
			Msg( "Allocated optimal read buffer of %d bytes @ 0x%p\n", s_nOptimalReadBufferSize, s_pOptimalReadBuffer );
		}
	}

	optimalBuffer = std::span< std::byte >( static_cast< std::byte * >( s_pOptimalReadBuffer ), s_nOptimalReadBufferSize );

	// return the optimal read size
	return nBytesOptimalRead;
}

//-----------------------------------------------------------------------------
// Free the optimal read buffer if it grows too large
//-----------------------------------------------------------------------------
void ITexture::FreeOptimalReadBuffer( int nMaxSize )
{
	if ( s_pOptimalReadBuffer && s_nOptimalReadBufferSize >= nMaxSize )
	{
		if ( mat_spewalloc.GetBool() )
		{
			Msg( "Freeing optimal read buffer of %d bytes @ 0x%p\n", s_nOptimalReadBufferSize, s_pOptimalReadBuffer );
		}
		g_pFullFileSystem->FreeOptimalReadBuffer( s_pOptimalReadBuffer );
		s_pOptimalReadBuffer = nullptr;
		s_nOptimalReadBufferSize = 0;
	}
}
//-----------------------------------------------------------------------------
//
// Various initialization methods
//
//-----------------------------------------------------------------------------


void ITexture::ApplyRenderTargetSizeMode( int &width, int &height, ImageFormat fmt )
{
	width = m_nOriginalRTWidth;
	height = m_nOriginalRTHeight;

	switch ( m_RenderTargetSizeMode )
	{
		case RT_SIZE_FULL_FRAME_BUFFER:
		{
			MaterialSystem()->GetBackBufferDimensions( width, height );
		}
		break;

		case RT_SIZE_FULL_FRAME_BUFFER_ROUNDED_UP:
		{
			MaterialSystem()->GetBackBufferDimensions( width, height );
		}
		break;

		case RT_SIZE_PICMIP:
		{
			int fbWidth, fbHeight;
			MaterialSystem()->GetBackBufferDimensions( fbWidth, fbHeight );
			int picmip = g_config.skipMipLevels;
			while( picmip > 0 )
			{
				width >>= 1;
				height >>= 1;
				picmip--;
			}

			while( width > fbWidth )
			{
				width >>= 1;
			}
			while( height > fbHeight )
			{
				height >>= 1;
			}
		}
		break;

		case RT_SIZE_DEFAULT:
		{
			// Assume that the input is pow2.
			contract_assert( ( width & ( width - 1 ) ) == 0 );
			contract_assert( ( height & ( height - 1 ) ) == 0 );
			int fbWidth, fbHeight;
			MaterialSystem()->GetBackBufferDimensions( fbWidth, fbHeight );
			while( width > fbWidth )
			{
				width >>= 1;
			}
			while( height > fbHeight )
			{
				height >>= 1;
			}
		}
		break;

		case RT_SIZE_HDR:
		{
			MaterialSystem()->GetBackBufferDimensions( width, height );
			width = width / 4;
			height = height / 4;
		}
		break;

		case RT_SIZE_OFFSCREEN:
		{
			int fbWidth, fbHeight;
			MaterialSystem()->GetBackBufferDimensions( fbWidth, fbHeight );

			// Shrink the buffer if it's bigger than back buffer.  Otherwise, don't mess with it.
			while( (width > fbWidth) || (height > fbHeight) )
			{
				width >>= 1;
				height >>= 1;
			}

		}
		break;

		default:
		{
			contract_assert( m_RenderTargetSizeMode == RT_SIZE_NO_CHANGE );
			
			// Cannot use RT_SIZE_NO_CHANGE if they are sharing the depth buffer.
			contract_assert( m_nOriginalRenderTargetType != RENDER_TARGET );
		}
		break;
	}
}



//-----------------------------------------------------------------------------
// Creates named render target texture
//-----------------------------------------------------------------------------
void ITexture::InitRenderTarget( 
	const char *pRTName, 
	int w, 
	int h, 
	RenderTargetSizeMode_t sizeMode, 
	ImageFormat fmt, 
	RenderTargetType_t type, 
	unsigned int textureFlags,
	unsigned int renderTargetFlags )
{
	if ( pRTName )
	{
		SetName( pRTName );
	}
	else
	{
		static int id = 0;
		char pName[128];
		V_snprintf( pName, sizeof( pName ), "__render_target_%d", id );
		++id;
		SetName( pName );
	}

	if ( renderTargetFlags & CREATERENDERTARGETFLAGS_HDR )
	{
		if ( HardwareConfig()->GetHDRType() == HDR_TYPE_FLOAT )
		{
			// slam the format
			fmt = IMAGE_FORMAT_RGBA16161616F;
		}
	}

	int nFrameCount = 1;

	int nFlags = TEXTUREFLAGS_NOMIP | TEXTUREFLAGS_RENDERTARGET;
	nFlags |= textureFlags;

	if ( type == RENDER_TARGET_NO_DEPTH )
	{
		nFlags |= TEXTUREFLAGS_NODEPTHBUFFER;
	}
	else if ( type == RENDER_TARGET_WITH_DEPTH || type == RENDER_TARGET_ONLY_DEPTH || g_pShaderAPI->DoRenderTargetsNeedSeparateDepthBuffer() ) 
	{
		nFlags |= TEXTUREFLAGS_DEPTHRENDERTARGET;
		++nFrameCount;
	}


	if ( renderTargetFlags & CREATERENDERTARGETFLAGS_TEMP )
	{
		m_nInternalFlags |= TEXTUREFLAGSINTERNAL_TEMPRENDERTARGET;
	}

	m_nOriginalRenderTargetType = type;
	m_RenderTargetSizeMode = sizeMode;
	m_nOriginalRTWidth = w;
	m_nOriginalRTHeight = h;

	if ( ImageLoader::ImageFormatInfo(fmt).m_nNumAlphaBits > 1 )
	{
		nFlags  |= TEXTUREFLAGS_EIGHTBITALPHA;
	}
	else if ( ImageLoader::ImageFormatInfo(fmt).m_nNumAlphaBits == 1 )
	{
		nFlags  |= TEXTUREFLAGS_ONEBITALPHA;
	}

	ApplyRenderTargetSizeMode( w, h, fmt );

	Init( w, h, 1, fmt, nFlags, nFrameCount );
	m_TextureGroupName = TEXTURE_GROUP_RENDER_TARGET;
}


void ITexture::OnRestore()
{ 
	if ( m_bReference )
		return;
	// May have to change whether or not we have a depth buffer.
	// Are we a render target?
	if ( ( m_nFlags & TEXTUREFLAGS_RENDERTARGET ) )
	{
		// Did they not ask for a depth buffer?
		if ( m_nOriginalRenderTargetType == RENDER_TARGET )
		{
			// But, did we force them to have one, or should we force them to have one this time around?
			bool bShouldForce = g_pShaderAPI->DoRenderTargetsNeedSeparateDepthBuffer();
			bool bDidForce = ((m_nFlags & TEXTUREFLAGS_DEPTHRENDERTARGET) != 0);
			if ( bShouldForce != bDidForce )
			{
				int nFlags = m_nFlags;
				int iFrameCount = m_nFrameCount;
				if ( bShouldForce )
				{
					contract_assert( !( nFlags & TEXTUREFLAGS_DEPTHRENDERTARGET ) );
					iFrameCount = 2;
					nFlags |= TEXTUREFLAGS_DEPTHRENDERTARGET;
				}
				else
				{
					contract_assert( ( nFlags & TEXTUREFLAGS_DEPTHRENDERTARGET ) );
					iFrameCount = 1;
					nFlags &= ~TEXTUREFLAGS_DEPTHRENDERTARGET;
				}

				Shutdown();
				
				int newWidth, newHeight;
				ApplyRenderTargetSizeMode( newWidth, newHeight, m_ImageFormat );
				
				Init( newWidth, newHeight, 1, m_ImageFormat, nFlags, iFrameCount );
				return;
			}
		}

		// If we didn't recreate it up above, then we may need to resize it anyway if the framebuffer
		// got smaller than we are.
		int newWidth, newHeight;
		ApplyRenderTargetSizeMode( newWidth, newHeight, m_ImageFormat );
		if ( newWidth != m_nMappingWidth || newHeight != m_nMappingHeight )
		{
			Shutdown();
			Init( newWidth, newHeight, 1, m_ImageFormat, m_nFlags, m_nFrameCount );
			return;
		}
	}
}


//-----------------------------------------------------------------------------
// Creates a procedural texture
//-----------------------------------------------------------------------------
void ITexture::InitProceduralTexture( const char *pTextureName, const char *pTextureGroupName, int w, int h, int d, ImageFormat fmt, int nFlags )
{
	// Compressed textures aren't allowed for procedural textures, except the runtime ones
	contract_assert( !ImageLoader::IsCompressed( fmt ) || ImageLoader::IsRuntimeCompressed( fmt ) );

	// We shouldn't be asking for render targets here
	contract_assert( (nFlags & (TEXTUREFLAGS_RENDERTARGET | TEXTUREFLAGS_DEPTHRENDERTARGET)) == 0 );

	SetName( pTextureName );

	// Eliminate flags that are inappropriate...
	nFlags &= ~TEXTUREFLAGS_HINT_DXT5 | TEXTUREFLAGS_ONEBITALPHA | TEXTUREFLAGS_EIGHTBITALPHA | 
		TEXTUREFLAGS_RENDERTARGET | TEXTUREFLAGS_DEPTHRENDERTARGET;

	// Insert required flags
	nFlags |= TEXTUREFLAGS_PROCEDURAL;
	int nAlphaBits = ImageLoader::ImageFormatInfo(fmt).m_nNumAlphaBits;
	if (nAlphaBits > 1)
	{
		nFlags |= TEXTUREFLAGS_EIGHTBITALPHA;
	}
	else if (nAlphaBits == 1)
	{
		nFlags |= TEXTUREFLAGS_ONEBITALPHA;
	}
	
	// Procedural textures are always one frame only
	Init( w, h, d, fmt, nFlags, 1 );

	m_TextureGroupName = ks::global_symbols().intern( ks::nz( pTextureGroupName ) );
}


//-----------------------------------------------------------------------------
// Creates a file texture
//-----------------------------------------------------------------------------
void ITexture::InitFileTexture( const char *pTextureFile, const char *pTextureGroupName )
{
	// For files, we only really know about the file name
	// At any time, the file contents could change, and we could have
	// a different size, number of frames, etc.
	SetName( pTextureFile );
	m_TextureGroupName = ks::global_symbols().intern( ks::nz( pTextureGroupName ) );
}

//-----------------------------------------------------------------------------
// Assigns/releases texture IDs for our animation frames
//-----------------------------------------------------------------------------
void ITexture::AllocateTextureHandles()
{
	contract_assert( !m_pTextureHandles );

	if ( m_nFrameCount <= 0 )
	{
		contract_assert( false && "ITexture::AllocateTextureHandles attempted to allocate 0 frames of texture handles!" );
		Warning( "ITexture::AllocateTextureHandles \"%s\" attempted to allocate 0 frames of texture handles!", GetName() );
		m_nFrameCount = 1;
	}

	m_pTextureHandles = new ShaderAPITextureHandle_t[m_nFrameCount];

	if ( m_pTextureHandles == nullptr )
	{
		MemOutOfMemory( sizeof(ShaderAPITextureHandle_t) * m_nFrameCount );
	}
	else
	{
		for( int i = 0; i != m_nFrameCount; ++i )
		{
			m_pTextureHandles[i] = INVALID_SHADERAPI_TEXTURE_HANDLE;
		}
	}
}

void ITexture::ReleaseTextureHandles()
{
	if ( m_pTextureHandles )
	{
		delete[] m_pTextureHandles;
		m_pTextureHandles = nullptr;
	}
}

int GetCreationFlags( int iTextureFlags, int iInternalTextureFlags, ImageFormat fmt )
{
	int nCreateFlags = 0;
	if ( iTextureFlags & TEXTUREFLAGS_ENVMAP )
	{
		nCreateFlags |= TEXTURE_CREATE_CUBEMAP;
	}

	bool bIsFloat = ( fmt == IMAGE_FORMAT_RGBA16161616F ) || ( fmt == IMAGE_FORMAT_R32F ) || 
					( fmt == IMAGE_FORMAT_RGB323232F ) || ( fmt == IMAGE_FORMAT_RGBA32323232F );
	
	// Don't do sRGB on floating point textures
	if ( ( iTextureFlags & TEXTUREFLAGS_SRGB ) && !bIsFloat )
	{
		nCreateFlags |= TEXTURE_CREATE_SRGB;	// for Posix/GL only
	}
	
	if ( iTextureFlags & TEXTUREFLAGS_ANISOTROPIC )
	{
		nCreateFlags |= TEXTURE_CREATE_ANISOTROPIC;	// for Posix/GL only
	}
	

	if ( iTextureFlags & TEXTUREFLAGS_RENDERTARGET )
	{
		nCreateFlags |= TEXTURE_CREATE_RENDERTARGET;
	}
	else
	{
		// If it's not a render target, use the texture manager in dx
		nCreateFlags |= TEXTURE_CREATE_MANAGED;
	}

	if ( iTextureFlags & TEXTUREFLAGS_DEFAULT_POOL ) 
	{
		// Needs to be created in default pool, and be marked as dynamic.
		nCreateFlags &= ~TEXTURE_CREATE_MANAGED;
		nCreateFlags |= TEXTURE_CREATE_DYNAMIC;
	}

	if ( iTextureFlags & TEXTUREFLAGS_POINTSAMPLE )
	{
		nCreateFlags |= TEXTURE_CREATE_UNFILTERABLE_OK;
	}

	if ( iTextureFlags & TEXTUREFLAGS_VERTEXTEXTURE )
	{
		nCreateFlags |= TEXTURE_CREATE_VERTEXTEXTURE;
	}


	return nCreateFlags;
}


//-----------------------------------------------------------------------------
// Creates the texture
//-----------------------------------------------------------------------------
bool ITexture::AllocateShaderAPITextures()
{
	contract_assert( !m_bMultiTarget || materials->GetRenderContext()->GetCallQueue() == nullptr );
	if ( !AllocateFrameTextures() )
		return false;

	if ( m_Targets.empty() )
		return true;

	int nCreateFlags = GetCreationFlags( m_nFlags, m_nInternalFlags, m_ImageFormat );

	// For depth only render target: adjust texture width/height
	// Currently we just leave it the same size, will update with further testing
	int nShaderApiCreateTextureDepth = ( ( m_nFlags & TEXTUREFLAGS_DEPTHRENDERTARGET ) && ( m_nOriginalRenderTargetType == RENDER_TARGET_ONLY_DEPTH ) ) ? 1 : m_nActualDepth;

	for ( SubTarget_t &target : m_Targets )
	{
		// Create all animated texture frames in a single call
		g_pShaderAPI->CreateTextures(
			&target.handle, 1,
			m_nActualWidth / target.iDownSizePow2, m_nActualHeight / target.iDownSizePow2, nShaderApiCreateTextureDepth, m_ImageFormat, m_nActualMipCount,
			1, nCreateFlags, GetName(), GetTextureGroupName() );

		// Create the depth render target buffer
		if ( target.bHasSeparateDepth )
		{
			char debugName[128];
			std::sprintf( debugName, "%s_ZBuffer", GetName() );

			target.depthHandle = g_pShaderAPI->CreateDepthTexture(
				m_ImageFormat,
				m_nActualWidth / target.iDownSizePow2,
				m_nActualHeight / target.iDownSizePow2,
				debugName,
				( m_nOriginalRenderTargetType == RENDER_TARGET_ONLY_DEPTH ) );
		}
	}

	return true;
}

bool ITexture::AllocateFrameTextures()
{
	contract_assert( !HasBeenAllocated() );

	if ( !g_pShaderAPI->CanDownloadTextures() )
		return false;

	int nCreateFlags = GetCreationFlags( m_nFlags, m_nInternalFlags, m_ImageFormat );

	int nCount = m_nFrameCount;
	if ( m_nFlags & TEXTUREFLAGS_RENDERTARGET )
	{
		// This here is simply so we can use a different call to
		// create the depth texture below	
		// nCount must be 2 on pc/ps3, must be 3 on 360
		if ( ( m_nFlags & TEXTUREFLAGS_DEPTHRENDERTARGET ) &&
			 ( nCount == 2 ) )
		{
			--nCount;
		}
	}
	

	int nCopies = 1;
	if ( IsProcedural() )
	{
		// This is sort of hacky... should we store the # of copies in the VTF?
		if ( !( m_nFlags & TEXTUREFLAGS_SINGLECOPY ) )
		{
			// FIXME: That 6 there is heuristically what I came up with what I
			// need to get eyes not to stall on map alyx3. We need a better way
			// of determining how many copies of the texture we should store.
			nCopies = 6;
		}
	}

								   
	// For depth only render target: adjust texture width/height
	// Currently we just leave it the same size, will update with further testing
	int nShaderApiCreateTextureDepth = ( ( m_nFlags & TEXTUREFLAGS_DEPTHRENDERTARGET ) && ( m_nOriginalRenderTargetType == RENDER_TARGET_ONLY_DEPTH ) ) ? 1 : m_nActualDepth;

	if ( m_pTempTextureHandles )
	{
		// send the prior handles (should be available) for expected reuse
		nCreateFlags |= TEXTURE_CREATE_REUSEHANDLES;
		for ( int i = 0; i < m_nFrameCount; i++ )
		{
			m_pTextureHandles[i] = m_pTempTextureHandles[i];
		}
	}

	// Create all animated texture frames in a single call
	g_pShaderAPI->CreateTextures(
		m_pTextureHandles, nCount,
		m_nActualWidth, m_nActualHeight, nShaderApiCreateTextureDepth, m_ImageFormat, m_nActualMipCount,
		nCopies, nCreateFlags, GetName(), GetTextureGroupName() );

	// Create the depth render target buffer
	if ( m_nFlags & TEXTUREFLAGS_DEPTHRENDERTARGET )
	{
		contract_assert( nCount == 1 );

		char debugName[128];
		std::sprintf( debugName, "%s_ZBuffer", GetName() );

		m_pTextureHandles[1] = g_pShaderAPI->CreateDepthTexture(
				m_ImageFormat,
				m_nActualWidth,
				m_nActualHeight,
				debugName,
				( m_nOriginalRenderTargetType == RENDER_TARGET_ONLY_DEPTH ),
				false );
	}

	m_nInternalFlags |= TEXTUREFLAGSINTERNAL_ALLOCATED;
	return true;
}


//-----------------------------------------------------------------------------
// Releases the texture's hardware memory
//-----------------------------------------------------------------------------
void ITexture::FreeShaderAPITextures()
{
	contract_assert( !m_bMultiTarget || materials->GetRenderContext()->GetCallQueue() == nullptr );
	for ( SubTarget_t &target : m_Targets )
	{
		if ( g_pShaderAPI->IsTexture( target.handle ) )
		{
			g_pShaderAPI->DeleteTexture( target.handle );
			target.handle = INVALID_SHADERAPI_TEXTURE_HANDLE;
		}

		if ( g_pShaderAPI->IsTexture( target.depthHandle ) )
		{
			g_pShaderAPI->DeleteTexture( target.depthHandle );
			target.depthHandle = INVALID_SHADERAPI_TEXTURE_HANDLE;
		}
	}

	if ( m_pTextureHandles && HasBeenAllocated() )
	{
		// Release the frames
		for ( int i = m_nFrameCount; --i >= 0; )
		{
			if ( g_pShaderAPI->IsTexture( m_pTextureHandles[i] ) )
			{
				g_pShaderAPI->DeleteTexture( m_pTextureHandles[i] );
				m_pTextureHandles[i] = INVALID_SHADERAPI_TEXTURE_HANDLE;
			}
		}
	}
	m_nInternalFlags &= ~TEXTUREFLAGSINTERNAL_ALLOCATED;
}


//-----------------------------------------------------------------------------
// Computes the actual format of the texture
//-----------------------------------------------------------------------------
ImageFormat ITexture::ComputeActualFormat( ImageFormat srcFormat )
{
	ImageFormat dstFormat;
	bool bIsCompressed = ImageLoader::IsCompressed( srcFormat );
	if ( g_config.bCompressedTextures && bIsCompressed )
	{
		// for the runtime compressed formats the srcFormat won't equal the dstFormat, and we need to return srcFormat here
		if ( ImageLoader::IsRuntimeCompressed( srcFormat ) )
		{
			return srcFormat;
		}

		// don't do anything since we are already in a compressed format.
		dstFormat = g_pShaderAPI->GetNearestSupportedFormat( srcFormat );
		contract_assert( dstFormat == srcFormat );
		return dstFormat;
	}


	// NOTE: Below this piece of code is only called when compressed textures are
	// turned off, or if the source texture is not compressed.


	// We use the TEXTUREFLAGS_EIGHTBITALPHA and TEXTUREFLAGS_ONEBITALPHA flags
	// to decide how many bits of alpha we need; vtex checks the alpha channel
	// for all white, etc.
	if( (srcFormat == IMAGE_FORMAT_UVWQ8888) || ( srcFormat == IMAGE_FORMAT_UV88 ) || 
		( srcFormat == IMAGE_FORMAT_UVLX8888 ) || ( srcFormat == IMAGE_FORMAT_RGBA16161616 ) ||
		( srcFormat == IMAGE_FORMAT_RGBA16161616F ) || ( srcFormat == IMAGE_FORMAT_RGBA32323232F ) ||
		( srcFormat == IMAGE_FORMAT_R32F ) )
	{
		dstFormat = g_pShaderAPI->GetNearestSupportedFormat( srcFormat, true );  // Stupid HACK!
	} 
	else if ( m_nFlags & ( TEXTUREFLAGS_EIGHTBITALPHA | TEXTUREFLAGS_ONEBITALPHA ) )
	{
		dstFormat = g_pShaderAPI->GetNearestSupportedFormat( IMAGE_FORMAT_BGRA8888 );
	}
	else if ( srcFormat == IMAGE_FORMAT_I8 )
	{
		dstFormat = g_pShaderAPI->GetNearestSupportedFormat( IMAGE_FORMAT_I8 );
	}
	else
	{
		dstFormat = g_pShaderAPI->GetNearestSupportedFormat( IMAGE_FORMAT_BGR888 );
	}
	return dstFormat;
}

//-----------------------------------------------------------------------------
// Compute the actual mip count based on the actual size
//-----------------------------------------------------------------------------
int ITexture::ComputeActualMipCount() const
{
	bool bForceTextureAllMips = g_bForceTextureAllMips; // Init with global set from -forceallmips on the command line

	// If the current hardware doesn't support mipped cubemaps, return 1
	if ( ( m_nFlags & TEXTUREFLAGS_ENVMAP ) && ( !HardwareConfig()->SupportsMipmappedCubemaps() ) )
	{
		return 1;
	}

	// "nomip 1" - If the artists requested no mips in the .txt file of their source art, return 1
	if ( m_nFlags & TEXTUREFLAGS_NOMIP )
	{
		return 1;
	}

	// "allmips 1" - If the artists requested all mips in the .txt file of their source art, load all mips on all platforms
	if ( m_nFlags & TEXTUREFLAGS_ALL_MIPS )
	{
		bForceTextureAllMips = true;
	}

	// "mostmips 1" - If the artists requested most mips in the .txt file of their source art, don't load the bottom mips, ever
	bool bMostMips = false;
	if ( m_nFlags & TEXTUREFLAGS_MOST_MIPS )
	{
		bMostMips = true;
	}

	// If on the PC and running a newer OS than WinXP, then don't drop mips.
	// XP can crash if we run out of paged pool memory since each mip consumes ~1kb of paged pool memory.


	// If we are not loading all mips, then count the number of mips we want to load
	if ( !bForceTextureAllMips || bMostMips )
	{
		// Stop loading mips when width or height is < 32
		int nMaxMipSize = 32; // Default for windows XP

		if ( bMostMips )
		{
			// !!! This overrides all other settings !!!
			nMaxMipSize = 32;
		}

		int nNumMipLevels = 1;
		int h = m_nActualWidth;
		int w = m_nActualHeight;
		while (	std::min( w, h ) > nMaxMipSize )
		{
			nNumMipLevels++;
			
			w >>= 1;
			h >>= 1;
		}
		return nNumMipLevels;
	}
	else
	{
		// Load all mips
		return ImageLoader::GetNumMipMapLevels( m_nActualWidth, m_nActualHeight, m_nActualDepth );
	}
}

//-----------------------------------------------------------------------------
// Calculates info about whether we can make the texture smaller and by how much
//-----------------------------------------------------------------------------
int ITexture::ComputeActualSize( bool bIgnorePicmip, IVTFTexture *pVTFTexture )
{
	// Must skip mip levels if the texture is too large for our board to handle
	m_nActualWidth = m_nMappingWidth;
	m_nActualHeight = m_nMappingHeight;
	m_nActualDepth = m_nMappingDepth;

	int nClampX = m_nActualWidth;	// no clamping (clamp to texture dimensions)
	int nClampY = m_nActualHeight;
	int nClampZ = m_nActualDepth;

	//
	// PC:
	// Fetch clamping dimensions from special LOD control settings block
	// or runtime texture lod override.
	//
	// Fetch LOD settings from the VTF if available
	TextureLODControlSettings_t lcs;
	std::memset( &lcs, 0, sizeof( lcs ) );
	TextureLODControlSettings_t const *pLODInfo = nullptr;
	if ( pVTFTexture )
	{
		pLODInfo = reinterpret_cast<TextureLODControlSettings_t const *> (
				pVTFTexture->GetResourceData( VTF_RSRC_TEXTURE_LOD_SETTINGS, nullptr ) );
		if ( pLODInfo )
			lcs = *pLODInfo;
	}

	// Prepare the default LOD settings (that essentially result in no clamping)
	TextureLODControlSettings_t default_lod_settings;
	memset( &default_lod_settings, 0, sizeof( default_lod_settings ) );
	{
		for ( int w = m_nActualWidth; w > 1; w >>= 1 )
			  ++ default_lod_settings.m_ResolutionClampX;
		for ( int h = m_nActualHeight; h > 1; h >>= 1 )
			  ++ default_lod_settings.m_ResolutionClampY;
	}

	// Check for LOD control override
	{
		TextureLodOverride::OverrideInfo oi = TextureLodOverride::Get( GetName() );
		
		if ( oi.x && oi.y && !pLODInfo )	// If overriding texture that doesn't have lod info yet, then use default
			lcs = default_lod_settings;

		lcs.m_ResolutionClampX += oi.x;
		lcs.m_ResolutionClampY += oi.y;
		if ( int8( lcs.m_ResolutionClampX ) < 0 )
			lcs.m_ResolutionClampX = 0;
		if ( int8( lcs.m_ResolutionClampY ) < 0 )
			lcs.m_ResolutionClampY = 0;
	}

	// Compute the requested mip0 dimensions
	if ( lcs.m_ResolutionClampX && lcs.m_ResolutionClampY )
	{
		nClampX = (1 << lcs.m_ResolutionClampX );
		nClampY = (1 << lcs.m_ResolutionClampY );
	}

	// Check for exclude settings
	{
		int iExclude = TextureLodExclude::Get( GetName() );
		if ( iExclude > 0 )
		{
			// Mip request by exclude rules
			nClampX = std::min( iExclude, nClampX );
			nClampY = std::min( iExclude, nClampY );
		}
		else if ( iExclude == 0 )
		{
			// Texture should be excluded completely
			// we cannot actually exclude it, we need
			// to clamp it down to 4x4 for dxt to work.
			// The texture will never be loaded when honoring
			// the real exclude list rules.
			nClampX = std::min( 4, nClampX );
			nClampY = std::min( 4, nClampY );
		}
	}

	// In case clamp values exceed texture dimensions, then fix up
	// the clamping values
	nClampX = std::min<std::common_type_t<int, short unsigned int>>( nClampX, m_nActualWidth );
	nClampY = std::min<std::common_type_t<int, short unsigned int>>( nClampY, m_nActualHeight );

	//
	// Honor dimension limit restrictions
	//
	int nDimensionLimit = 0;
	if ( m_nInternalFlags & TEXTUREFLAGSINTERNAL_SHOULDTEMPEXCLUDE )
	{
		nDimensionLimit = m_nDesiredTempDimensionLimit;
	}
	else
	{
		nDimensionLimit = m_nDesiredDimensionLimit;
	}
	if ( nDimensionLimit < 0 )
	{
		nDimensionLimit = 0;
	}


	// Special case: If the top mipmap level is <= 128KB, and the width is really wide (2048), and its height is <= 64, and we know it's mipmapped, then allow one axis to be > 1024, otherwise just restrict to 1024.
	// This purposely convoluted logic is useful on things like the confetti particle effect's texture (used in sp_a2_column_blocker), which is 2048x64, and is very noticeable when it's cut down to 1024x32.
	if ( nDimensionLimit == 1024 )
	{
		if ( ( ImageLoader::GetMemRequired( m_nActualWidth, m_nActualHeight, 1, m_ImageFormat, false ) <= 128 * 1024 ) &&
			( m_nActualWidth == 2048 ) && ( m_nActualHeight <= 64 ) && 
			( pVTFTexture ) && ( pVTFTexture->MipCount() > 1 ) )
		{
			nDimensionLimit = 2048;
		}
	}

	//
	// Unless ignoring picmip, reflect the global picmip level in clamp dimensions
	//
	if ( !bIgnorePicmip )
	{
		// If picmip requests texture degradation, then honor it
		// for loddable textures only
		if ( !( m_nFlags & TEXTUREFLAGS_NOLOD ) &&
			  ( g_config.skipMipLevels > 0 ) )
		{
			for ( int iDegrade = 0; iDegrade < g_config.skipMipLevels; ++ iDegrade )
			{
				// don't go lower than 4, or dxt textures won't work properly
				if ( nClampX > 4 &&
					 nClampY > 4 )
				{
					nClampX >>= 1;
					nClampY >>= 1;
				}
			}
		}

		// If picmip requests quality upgrade, then always honor it
		if ( g_config.skipMipLevels < 0 )
		{
			for ( int iUpgrade = 0; iUpgrade < - g_config.skipMipLevels; ++ iUpgrade )
			{
				if ( nClampX < m_nActualWidth &&
					 nClampY < m_nActualHeight )
				{
					nClampX <<= 1;
					nClampY <<= 1;
				}
				else
					break;
			}
		}
	}

	// honor dimension limit after picmip downgrade/upgrade
	if ( nDimensionLimit > 0 )
	{
		while ( nClampX > nDimensionLimit ||
				nClampY > nDimensionLimit )
		{
			nClampX >>= 1;
			nClampY >>= 1;
		}
	}

	//
	// Now use hardware settings to clamp our "clamping dimensions"
	//
	int iHwWidth = HardwareConfig()->MaxTextureWidth();
	int iHwHeight = HardwareConfig()->MaxTextureHeight();
	int iHwDepth = HardwareConfig()->MaxTextureDepth();

	nClampX = std::min( nClampX, std::max( iHwWidth, 4 ) );
	nClampY = std::min( nClampY, std::max( iHwHeight, 4 ) );
	nClampZ = std::min( nClampZ, std::max( iHwDepth, 1 ) );

	contract_assert( nClampZ >= 1 );

	// In case clamp values exceed texture dimensions, then fix up
	// the clamping values.
	nClampX = std::min<std::common_type_t<int, short unsigned int>>( nClampX, m_nActualWidth );
	nClampY = std::min<std::common_type_t<int, short unsigned int>>( nClampY, m_nActualHeight );
	nClampZ = std::min<std::common_type_t<int, short unsigned int>>( nClampZ, m_nActualDepth );
	
	//
	// Clamp to the determined dimensions
	//
	int numMipsSkipped = 0; // will compute now when clamping how many mips we drop
	while ( ( m_nActualWidth  > nClampX ) ||
		    ( m_nActualHeight > nClampY ) ||
			( m_nActualDepth  > nClampZ ) )
	{
		m_nActualWidth  >>= 1;
		m_nActualHeight >>= 1;
		m_nActualDepth  >>= 1;
		if ( m_nActualDepth < 1 )
			m_nActualDepth = 1;

		++ numMipsSkipped;
	}

	contract_assert( m_nActualWidth > 0 && m_nActualHeight > 0 && m_nActualDepth > 0 );

	// Now that we've got the actual size, we can figure out the mip count
	m_nActualMipCount = ComputeActualMipCount();

	// Returns the number we skipped
	return numMipsSkipped;
}


//-----------------------------------------------------------------------------
// Used to modify the texture bits (procedural textures only)
//-----------------------------------------------------------------------------
void ITexture::SetTextureRegenerator( ITextureRegenerator *pTextureRegen, bool releaseExisting )
{
	if ( m_bReference )
		return;
	// NOTE: These can only be used by procedural textures
	contract_assert( IsProcedural() );

	if ( m_pTextureRegenerator && releaseExisting )
	{
		m_pTextureRegenerator->Release();
	}
	m_pTextureRegenerator = pTextureRegen; 
}


//-----------------------------------------------------------------------------
// Gets us modifying a particular frame of our texture
//-----------------------------------------------------------------------------
void ITexture::Modify( int iFrame )
{
	contract_assert( iFrame >= 0 && iFrame < m_nFrameCount );
	contract_assert( HasBeenAllocated() );

	g_pShaderAPI->ModifyTexture( m_pTextureHandles[iFrame] );
}


//-----------------------------------------------------------------------------
// Sets the texture clamping state on the currently modified frame
//-----------------------------------------------------------------------------
void ITexture::SetWrapState( )
{
	// Border clamp applies to all texture coordinates
	if ( m_nFlags & TEXTUREFLAGS_BORDER )
	{
		g_pShaderAPI->TexWrap( SHADER_TEXCOORD_S, SHADER_TEXWRAPMODE_BORDER );
		g_pShaderAPI->TexWrap( SHADER_TEXCOORD_T, SHADER_TEXWRAPMODE_BORDER );
		g_pShaderAPI->TexWrap( SHADER_TEXCOORD_U, SHADER_TEXWRAPMODE_BORDER );
		return;
	}

	// Clamp mode in S
	if ( m_nFlags & TEXTUREFLAGS_CLAMPS )
	{
		g_pShaderAPI->TexWrap( SHADER_TEXCOORD_S, SHADER_TEXWRAPMODE_CLAMP );
	}
	else
	{
		g_pShaderAPI->TexWrap( SHADER_TEXCOORD_S, SHADER_TEXWRAPMODE_REPEAT );
	}

	// Clamp mode in T
	if ( m_nFlags & TEXTUREFLAGS_CLAMPT )
	{
		g_pShaderAPI->TexWrap( SHADER_TEXCOORD_T, SHADER_TEXWRAPMODE_CLAMP );
	}
	else
	{
		g_pShaderAPI->TexWrap( SHADER_TEXCOORD_T, SHADER_TEXWRAPMODE_REPEAT );
	}

	// Clamp mode in U
	if ( m_nFlags & TEXTUREFLAGS_CLAMPU )
	{
		g_pShaderAPI->TexWrap( SHADER_TEXCOORD_U, SHADER_TEXWRAPMODE_CLAMP );
	}
	else
	{
		g_pShaderAPI->TexWrap( SHADER_TEXCOORD_U, SHADER_TEXWRAPMODE_REPEAT );
	}
}


//-----------------------------------------------------------------------------
// Sets the texture filtering state on the currently modified frame
//-----------------------------------------------------------------------------
void ITexture::SetFilterState()
{
	// Turns off filtering when we're point sampling
	if( m_nFlags & TEXTUREFLAGS_POINTSAMPLE )
	{
		g_pShaderAPI->TexMinFilter( SHADER_TEXFILTERMODE_NEAREST );
		g_pShaderAPI->TexMagFilter( SHADER_TEXFILTERMODE_NEAREST );
		return;
	}

	// NOTE: config.bMipMapTextures and config.bFilterTextures is handled in ShaderAPIDX8
	bool bEnableMipmapping = ( m_nFlags & TEXTUREFLAGS_NOMIP ) ? false : true;
	if( !bEnableMipmapping )
	{
		g_pShaderAPI->TexMinFilter( SHADER_TEXFILTERMODE_LINEAR );
		g_pShaderAPI->TexMagFilter( SHADER_TEXFILTERMODE_LINEAR );
		return;
	}

	// Determing the filtering mode
	bool bIsAnisotropic = false; bool bIsTrilinear = false;
	if ( (g_config.m_nForceAnisotropicLevel > 1) && (HardwareConfig()->MaximumAnisotropicLevel() > 1) )
	{
		bIsAnisotropic = true;
	}
	else
	{
		bIsAnisotropic = (( m_nFlags & TEXTUREFLAGS_ANISOTROPIC ) != 0) && (HardwareConfig()->MaximumAnisotropicLevel() > 1);
		bIsTrilinear = ( g_config.m_nForceAnisotropicLevel == 1 ) || ( ( m_nFlags & TEXTUREFLAGS_TRILINEAR ) != 0 );
	}

	if ( bIsAnisotropic )
	{		    
		g_pShaderAPI->TexMinFilter( SHADER_TEXFILTERMODE_ANISOTROPIC );
		g_pShaderAPI->TexMagFilter( SHADER_TEXFILTERMODE_ANISOTROPIC );
	}
	else
	{
		if ( bIsTrilinear )
		{
			g_pShaderAPI->TexMinFilter( SHADER_TEXFILTERMODE_LINEAR_MIPMAP_LINEAR );
			g_pShaderAPI->TexMagFilter( SHADER_TEXFILTERMODE_LINEAR );
		}
		else
		{
			g_pShaderAPI->TexMinFilter( SHADER_TEXFILTERMODE_LINEAR_MIPMAP_NEAREST );
			g_pShaderAPI->TexMagFilter( SHADER_TEXFILTERMODE_LINEAR );
		}
	}
}


//-----------------------------------------------------------------------------
// Download bits main entry point!!
//-----------------------------------------------------------------------------
void ITexture::DownloadTexture( Rect_t *pRect, void *pSourceData, int nSourceDataSize )
{
	// No downloading necessary if there's no graphics
	if ( !g_pShaderDevice->IsUsingGraphics() )
		return;

	if ( m_nInternalFlags & ( TEXTUREFLAGSINTERNAL_SHOULDTEMPEXCLUDE|TEXTUREFLAGSINTERNAL_TEMPEXCLUDED|TEXTUREFLAGSINTERNAL_TEMPEXCLUDE_UPDATE ) )
	{
		// temp exclusions are allowed to occur anytime during gameplay
		// for expected stability, the ShaderAPITextureHandle_t must stay as-is
		// store them off prior to their expected release, so they can be sent back down as a hint to the allocator for the expected re-allocation
		// this allows the underlying d3d bits to be changed, but other system that have stored off the prior handles need not be aware
		if ( m_nFrameCount > 0 )
		{
			m_pTempTextureHandles = new ShaderAPITextureHandle_t[m_nFrameCount];
			for ( int i = 0; i != m_nFrameCount; ++i )
			{
				m_pTempTextureHandles[i] = m_pTextureHandles[i];
			}
		}
	}

	// We don't know the actual size of the texture at this stage...
	if ( !pRect )
	{
		ReconstructTexture( pSourceData, nSourceDataSize );
	}
	else
	{
		ReconstructPartialTexture( pRect );
	}

	// Iterate over all the frames and set the appropriate wrapping + filtering state
	SetFilteringAndClampingMode();

	// texture bits have been updated, update the exclusion state
	if ( m_nInternalFlags & TEXTUREFLAGSINTERNAL_SHOULDEXCLUDE )
	{
		m_nInternalFlags |= TEXTUREFLAGSINTERNAL_EXCLUDED;
	}
	else
	{
		m_nInternalFlags &= ~TEXTUREFLAGSINTERNAL_EXCLUDED;
	}

	// texture bits have been picmipped, update the picmip state
	if ( m_nInternalFlags & TEXTUREFLAGSINTERNAL_SHOULDTEMPEXCLUDE )
	{
		m_nInternalFlags |= TEXTUREFLAGSINTERNAL_TEMPEXCLUDED;
		m_nActualDimensionLimit = m_nDesiredTempDimensionLimit;
	}
	else
	{
		m_nInternalFlags &= ~TEXTUREFLAGSINTERNAL_TEMPEXCLUDED;
		m_nActualDimensionLimit = m_nDesiredDimensionLimit;
	}

	// any possible temp exclude update is finished
	m_nInternalFlags &= ~TEXTUREFLAGSINTERNAL_TEMPEXCLUDE_UPDATE;

	if ( m_pTempTextureHandles )
	{
		// check for handle stability
		// the handles MUST stay the same across a ReconstructTexture(), various threaded systems have already cached/queued off the handles
		for ( int i = 0; i < m_nFrameCount; i++ )
		{
			if ( m_pTextureHandles[i] != m_pTempTextureHandles[i] )
			{
				// crash will be imminent, the handles have changed and they should not have
				// shaderapi will crash on next texture access because stored handles reference the freed texture handles, not the valid allocated ones
				contract_assert( 0 );
				Warning( "ERROR! - Crash Expected. DownloadTexture(): Texture Handle Difference: %d expected:0x%8.8x actual:0x%8.8x\n", i, m_pTempTextureHandles[i], m_pTextureHandles[i] );
			}
		}

		delete[] m_pTempTextureHandles;
		m_pTempTextureHandles = nullptr;
	}
}

//-----------------------------------------------------------------------------
// Download bits main entry point for async textures (based on ITexture::DownloadTexture)
// Very controlled environment: no procedural textures, no render target, console not supported
// The download is done is 2 parts:
//		* Generating the VTF
//		* Using VTF to create the shader api texture (effectively the corresponding d3d resource)
// In order to reduce spikes on the main thread (cf CMaterialSystem::ServiceAsyncTextureLoads), the flMaxTimeMs
// limit has been introduced =>  you can safely exit after generating the VTF and resume it at a later date
// Note that async textures are sharing the same scratch VTF therefore, if the download of an async texture
// has been interuped, it is important not to start downloading a new async texture (that would effectively invalidate
// the VTF of the other texture) - Done in CMaterialSystem::ServiceAsyncTextureLoads)
// Returns true if the download has been completed (ie interrupted after generating the VTF), false otherwise
//-----------------------------------------------------------------------------
bool ITexture::DownloadAsyncTexture( AsyncTextureContext_t *pContext, void *pSourceData, int nSourceDataSize, float flMaxTimeMs )
{
	// No downloading necessary if there's no graphics
	if (!g_pShaderDevice->IsUsingGraphics())
		return true;
	
	contract_assert( m_nFlags & TEXTUREFLAGS_ASYNC_DOWNLOAD );
	contract_assert( !IsRenderTarget() );
	contract_assert( !IsTempRenderTarget() );
	contract_assert( !IsProcedural() );

	if ( !pContext->m_pVTFTexture )
	{
		double flStartTime = Plat_FloatTime();

		int oldWidth = m_nActualWidth;
		int oldHeight = m_nActualHeight;
		int oldDepth = m_nActualDepth;
		int oldMipCount = m_nActualMipCount;
		int oldFrameCount = m_nFrameCount;

		pContext->m_pVTFTexture = LoadTexttureBitsFromFileOrData( pSourceData, nSourceDataSize, nullptr );

		if (!HasBeenAllocated() ||
			m_nActualWidth != oldWidth ||
			m_nActualHeight != oldHeight ||
			m_nActualDepth != oldDepth ||
			m_nActualMipCount != oldMipCount ||
			m_nFrameCount != oldFrameCount)
		{
			if (HasBeenAllocated())
			{
				// This is necessary for the reload case, we may discover there
				// are more frames of a texture animation, for example, which means
				// we can't rely on having the same number of texture frames.
				FreeShaderAPITextures();
			}

			// Create the shader api textures
			if (!AllocateShaderAPITextures())
				return true;
		}

		// Safe point to interrupt teh texture download
		float flElapsedMs = (Plat_FloatTime() - flStartTime) * 1000.0f;
		if (flElapsedMs > flMaxTimeMs)
		{
			// Running out of time - the shader api texture will be created later (most probably on the next frame)
			return false;
		}
	}

	// Blit down the texture faces, frames, and mips into the board memory
	int nFirstFace, nFaceCount;
	GetDownloadFaceCount( nFirstFace, nFaceCount );

	WriteDataToShaderAPITexture( m_nFrameCount, nFaceCount, nFirstFace, m_nActualMipCount, pContext->m_pVTFTexture, m_ImageFormat );

	// Iterate over all the frames and set the appropriate wrapping + filtering state
	SetFilteringAndClampingMode();

	pContext->m_pVTFTexture = nullptr;

	return true;
}

void ITexture::Download( Rect_t *pRect, int nAdditionalCreationFlags /* = 0 */ )
{
	if ( m_bReference )
		return;
	if ( nAdditionalCreationFlags & TEXTUREFLAGS_ASYNC_DOWNLOAD )
	{
		m_nFlags |= nAdditionalCreationFlags;
		if ( ScheduleAsyncDownload() )
		{
			return;
		}
		else
		{
			// failed to find file so remove async download flag
			m_nFlags &= ~TEXTUREFLAGS_ASYNC_DOWNLOAD;
			// and intentionally fall through to normal Download() which will use the error texture
		}
	}

	if ( g_pShaderAPI->CanDownloadTextures() ) // Only download the bits if we can...
	{
		MaterialLock_t hLock = MaterialSystem()->Lock();
		m_nFlags |= nAdditionalCreationFlags; // Path to let stdshaders drive settings like sRGB-ness at creation time
		DownloadTexture( pRect );
		MaterialSystem()->Unlock( hLock );
	}
}


void ITexture::Bind( Sampler_t sampler, TextureBindFlags_t nBindFlags )
{
	if ( m_nActiveTarget >= 0 )
	{
		contract_assert( materials->GetRenderContext()->GetCallQueue() == nullptr );
		contract_assert( m_nActiveTarget < std::ssize( m_Targets ) );
		g_pShaderAPI->BindTexture( sampler, nBindFlags, m_nActiveTarget < std::ssize( m_Targets ) ? m_Targets[m_nActiveTarget].handle : INVALID_SHADERAPI_TEXTURE_HANDLE );
		return;
	}
	Bind( sampler, nBindFlags, 0 );
}

//-----------------------------------------------------------------------------
// Binds a particular texture
//-----------------------------------------------------------------------------
void ITexture::Bind( Sampler_t sampler1, TextureBindFlags_t nBindFlags, int nFrame, Sampler_t sampler2 /* = -1 */ )
{
	if ( m_bReference || m_nActiveTarget >= 0 )
	{
		contract_assert( m_bReference || materials->GetRenderContext()->GetCallQueue() == nullptr );
		contract_assert( m_nActiveTarget < std::ssize( m_Targets ) );
		if ( g_pShaderDevice->IsUsingGraphics() )
			g_pShaderAPI->BindTexture( sampler1, nBindFlags, m_bReference ? m_hReferenceHandle
				: m_nActiveTarget < std::ssize( m_Targets ) ? m_Targets[m_nActiveTarget].handle : INVALID_SHADERAPI_TEXTURE_HANDLE );
		return;
	}
	if ( g_pShaderDevice->IsUsingGraphics() )
	{
		if ( nFrame < 0 || nFrame >= m_nFrameCount )
		{
			// FIXME: Use the well-known 'error' id instead of frame 0
			nFrame = 0;
			//			Assert(0);
		}

		// Make sure we've actually allocated the texture handle
		if ( HasBeenAllocated() )
		{
			g_pShaderAPI->BindTexture( sampler1, nBindFlags, m_pTextureHandles[nFrame] );
		}
		else
		{
			Warning( "Trying to bind texture %s, but texture handles are not valid. Binding a white texture!", GetName() );
			g_pShaderAPI->BindStandardTexture( sampler1, nBindFlags, TEXTURE_WHITE );
		}
	}
}



void ITexture::BindVertexTexture( VertexTextureSampler_t sampler, int nFrame )
{
	if ( m_bReference )
	{
		if ( g_pShaderDevice->IsUsingGraphics() )
			g_pShaderAPI->BindVertexTexture( sampler, m_hReferenceHandle );
		return;
	}
	if ( g_pShaderDevice->IsUsingGraphics() )
	{
		if ( nFrame < 0 || nFrame >= m_nFrameCount )
		{
			// FIXME: Use the well-known 'error' id instead of frame 0
			nFrame = 0;
			//			Assert(0);
		}

		// Make sure we've actually allocated the texture
		contract_assert( HasBeenAllocated() );

		g_pShaderAPI->BindVertexTexture( sampler, m_pTextureHandles[nFrame] );
	}
}


//-----------------------------------------------------------------------------
// Set this texture as a render target
//-----------------------------------------------------------------------------
bool ITexture::SetRenderTarget( int nRenderTargetID )
{
	return SetRenderTarget( nRenderTargetID, nullptr );
}

//-----------------------------------------------------------------------------
// Set this texture as a render target
// Optionally bind pDepthTexture as depth buffer
//-----------------------------------------------------------------------------
bool ITexture::SetRenderTarget( int nRenderTargetID, ITexture *pDepthTexture )
{
	if ( m_nActiveTarget >= 0 && m_nActiveTarget < std::ssize( m_Targets ) )
	{
		contract_assert( materials->GetRenderContext()->GetCallQueue() == nullptr );
		if ( ( m_nFlags & TEXTUREFLAGS_RENDERTARGET ) == 0 )
			return false;

		// Make sure we've actually allocated the texture handles
		contract_assert( HasBeenAllocated() );

		const SubTarget_t &target = m_Targets[m_nActiveTarget];
		ShaderAPITextureHandle_t depthTextureHandle = (unsigned int)SHADER_RENDERTARGET_DEPTHBUFFER;
		if ( target.bHasSeparateDepth )
			depthTextureHandle = target.depthHandle;
		else if ( m_nFlags & TEXTUREFLAGS_NODEPTHBUFFER )
			depthTextureHandle = (unsigned int)SHADER_RENDERTARGET_NONE; // GR - render target without depth buffer

		if ( pDepthTexture )
			depthTextureHandle = static_cast<ITexture *>(pDepthTexture)->GetTextureHandle(0);

		g_pShaderAPI->SetRenderTargetEx( nRenderTargetID, target.handle, depthTextureHandle );
		return true;
	}
	if ( ( m_nFlags & TEXTUREFLAGS_RENDERTARGET ) == 0 )
		return false;

	// Make sure we've actually allocated the texture handles
	contract_assert( HasBeenAllocated() );

	ShaderAPITextureHandle_t textureHandle;
	textureHandle = m_pTextureHandles[0];

	ShaderAPITextureHandle_t depthTextureHandle = (ShaderAPITextureHandle_t)SHADER_RENDERTARGET_DEPTHBUFFER;

	if ( m_nFlags & TEXTUREFLAGS_DEPTHRENDERTARGET )
	{
		contract_assert( m_nFrameCount >= 2 );
		depthTextureHandle = m_pTextureHandles[1];
	} 
	else if ( m_nFlags & TEXTUREFLAGS_NODEPTHBUFFER )
	{
		// GR - render target without depth buffer	
		depthTextureHandle = (ShaderAPITextureHandle_t)SHADER_RENDERTARGET_NONE;
	}

	if ( pDepthTexture)
	{
		depthTextureHandle = static_cast<ITexture *>(pDepthTexture)->GetTextureHandle(0);
	}

	g_pShaderAPI->SetRenderTargetEx( nRenderTargetID, textureHandle, depthTextureHandle );
	return true;
}


//-----------------------------------------------------------------------------
// Reference counting
//-----------------------------------------------------------------------------
void ITexture::IncrementReferenceCount( void )
{
	++m_nRefCount;
}

void ITexture::DecrementReferenceCount( void )
{
	--m_nRefCount;

	/* FIXME: Probably have to remove this from the texture manager too..?
	if (IsProcedural() && (m_nRefCount < 0))
		delete this;
	*/
}

int ITexture::GetReferenceCount() const
{
	return m_nRefCount;
}


//-----------------------------------------------------------------------------
// Various accessor methods
//-----------------------------------------------------------------------------
const char* ITexture::GetName( ) const
{
	return m_Name.data();
}

const char* ITexture::GetTextureGroupName( ) const
{
	return m_TextureGroupName.data();
}

void ITexture::SetName( const char* pName )
{
	// normalize and convert to a symbol
	char szCleanName[MAX_PATH];
	m_Name = ks::global_symbols().intern( NormalizeTextureName( pName, szCleanName, sizeof( szCleanName ) ) );

#ifdef _DEBUG
	if ( m_pDebugName )
	{
		delete [] m_pDebugName;
	}
	int nLen = V_strlen( szCleanName ) + 1;
	m_pDebugName = new char[nLen];
	V_memcpy( m_pDebugName, szCleanName, nLen );
#endif
}

ImageFormat ITexture::GetImageFormat()	const
{
	return m_ImageFormat;
}

int ITexture::GetMappingWidth()	const
{
	return m_nMappingWidth;
}

int ITexture::GetMappingHeight() const
{
	return m_nMappingHeight;
}

int ITexture::GetMappingDepth() const
{
	return m_nMappingDepth;
}

int ITexture::GetActualWidth() const
{
	return m_nActualWidth / ActiveSubTargetDownSize();
}

int ITexture::GetActualHeight() const
{
	return m_nActualHeight / ActiveSubTargetDownSize();
}

int ITexture::GetActualDepth()	const
{
	return m_nActualDepth;
}

int ITexture::GetNumAnimationFrames() const
{
	return m_nFrameCount;
}

void ITexture::GetReflectivity( Vector& reflectivity )
{
	Precache();
	VectorCopy( m_vecReflectivity, reflectivity );
}

//-----------------------------------------------------------------------------
// Little helper polling methods
//-----------------------------------------------------------------------------
bool ITexture::IsTranslucent() const
{
	return ( m_nFlags & (TEXTUREFLAGS_ONEBITALPHA | TEXTUREFLAGS_EIGHTBITALPHA) ) != 0;
}

bool ITexture::IsNormalMap( void ) const
{
	return ( ( m_nFlags & TEXTUREFLAGS_NORMAL ) != 0 );
}

bool ITexture::IsCubeMap( void ) const
{
	return ( ( m_nFlags & TEXTUREFLAGS_ENVMAP ) != 0 );
}

bool ITexture::IsRenderTarget( void ) const
{
	return ( ( m_nFlags & TEXTUREFLAGS_RENDERTARGET ) != 0 );
}

bool ITexture::IsTempRenderTarget( void ) const
{
	return ( ( m_nInternalFlags & TEXTUREFLAGSINTERNAL_TEMPRENDERTARGET ) != 0 );
}

bool ITexture::IsProcedural() const
{
	return m_bReference || ( m_nFlags & TEXTUREFLAGS_PROCEDURAL ) != 0;
}

bool ITexture::IsMipmapped() const
{
	return !m_bReference && ( m_nFlags & TEXTUREFLAGS_NOMIP ) == 0;
}

unsigned int ITexture::GetFlags() const
{
	return m_nFlags;
}

void ITexture::ForceLODOverride( int iNumLodsOverrideUpOrDown )
{
	if ( m_bReference )
		return;

	TextureLodOverride::OverrideInfo oi( iNumLodsOverrideUpOrDown, iNumLodsOverrideUpOrDown );
	TextureLodOverride::Add( GetName(), oi );
	Download( nullptr );
}

void ITexture::ForceExcludeOverride( int iExcludeOverride )
{
	if ( m_bReference )
		return;

	TextureLodExclude::Add( GetName(), iExcludeOverride );
	Download( nullptr );
}


bool ITexture::IsError() const
{
	return ( (m_nInternalFlags & TEXTUREFLAGSINTERNAL_ERROR) != 0 );
}

bool ITexture::IsDefaultPool() const
{
	return ( ( m_nFlags & TEXTUREFLAGS_DEFAULT_POOL ) != 0 );
}

bool ITexture::HasBeenAllocated() const
{
	return ( (m_nInternalFlags & TEXTUREFLAGSINTERNAL_ALLOCATED) != 0 );
}

bool ITexture::IsVolumeTexture() const
{
	return (m_nMappingDepth > 1);
}

//-----------------------------------------------------------------------------
// Sets the filtering + clamping modes on the texture
//-----------------------------------------------------------------------------
void ITexture::SetFilteringAndClampingMode()
{
	if( !HasBeenAllocated() )
		return;

	int nCount = m_nFrameCount;

	for ( int iFrame = 0; iFrame < nCount; ++iFrame )
	{
		Modify( iFrame );			// Indicate we're changing state with respect to a particular frame
		SetWrapState();				// Send the appropriate wrap/clamping modes to the shaderapi.
		SetFilterState();			// Set the filtering mode for the texture after downloading it.
									// NOTE: Apparently, the filter state cannot be set until after download
	}
}

//-----------------------------------------------------------------------------
// Loads up the non-fallback information about the texture 
//-----------------------------------------------------------------------------
void ITexture::Precache()
{
	if ( m_bReference )
		return;
	int nHackExtraFlags = 0;

	// We only have to do something in the case of a file texture
	if ( IsRenderTarget() || IsProcedural() )
		return;

	if ( HasBeenAllocated() )
		return;

	// Blow off env_cubemap too...
	if ( !V_strnicmp( m_Name.data(), "env_cubemap", 12 ))
		return;
	

	IVTFTexture *pVTFTexture = GetScratchVTFTexture();

	// The texture name doubles as the relative file name
	// It's assumed to have already been set by this point
	// Compute the cache name
	char pCacheFileName[MATERIAL_MAX_PATH];
	V_snprintf( pCacheFileName, sizeof( pCacheFileName ), ks::Concat( "materials/%s", TEXTURE_FNAME_EXTENSION ).c_str(), m_Name.data() );

	int nVersion = VTF_MAJOR_VERSION;

	int nHeaderSize = VTFFileHeaderSize( nVersion );
	auto header = g_pFullFileSystem->ReadFile( pCacheFileName, nullptr, nHeaderSize );
	if ( !header )
	{
		goto precacheFailed;
	}

	// Unserialize the header only
	{
		ks::byte_reader headerReader( *header );
		if ( !pVTFTexture->Unserialize( headerReader, true ) )
		{
			Warning( "Error reading material \"%s\"\n", pCacheFileName );
			goto precacheFailed;
		}
	}

	// FIXME: Hack for L4D
	if ( !V_strnicmp( pCacheFileName, "materials/graffiti/", 19 ) )
	{
		nHackExtraFlags = TEXTUREFLAGS_NOLOD; 
	}

	// NOTE: Don't set the image format in case graphics are active
	VectorCopy( pVTFTexture->Reflectivity(), m_vecReflectivity );
	m_nMappingWidth = pVTFTexture->Width();
	m_nMappingHeight = pVTFTexture->Height();
	m_nMappingDepth = pVTFTexture->Depth();
	m_nFlags = pVTFTexture->Flags() | nHackExtraFlags;
	m_nFrameCount = pVTFTexture->FrameCount();

	return;

precacheFailed:
	m_vecReflectivity.Init( 0, 0, 0 );
	m_nMappingWidth = 32;
	m_nMappingHeight = 32;
	m_nMappingDepth = 1;
	m_nFlags = TEXTUREFLAGS_NOMIP;
	m_nInternalFlags |= TEXTUREFLAGSINTERNAL_ERROR;
	m_nFrameCount = 1;
}



//-----------------------------------------------------------------------------
// Loads the low-res image from the texture
//-----------------------------------------------------------------------------
void ITexture::LoadLowResTexture( IVTFTexture *pTexture )
{
	delete [] m_pLowResImage;
	m_pLowResImage = nullptr;

	if ( pTexture->LowResWidth() == 0 || pTexture->LowResHeight() == 0 )
	{
		m_LowResImageWidth = m_LowResImageHeight = 0;
		return;
	}

	m_LowResImageWidth = pTexture->LowResWidth();
	m_LowResImageHeight = pTexture->LowResHeight();

	m_pLowResImage = new unsigned char[m_LowResImageWidth * m_LowResImageHeight * 3];
#ifdef _DEBUG
	bool retVal =
#endif
		ImageLoader::ConvertImageFormat( pTexture->LowResImageData(), pTexture->LowResFormat(),
			m_pLowResImage, IMAGE_FORMAT_RGB888, m_LowResImageWidth, m_LowResImageHeight );
#ifdef _DEBUG
	contract_assert( retVal );
#endif
}

void *ITexture::GetResourceData( uint32 eDataType, std::size_t *pnumBytes ) const
{
	for ( DataChunk const *pDataChunk = m_arrDataChunks.data(),
		  *pDataChunkEnd = pDataChunk + std::ssize( m_arrDataChunks );
		  pDataChunk < pDataChunkEnd; ++pDataChunk )
	{
		if ( ( pDataChunk->m_eType & ~RSRCF_MASK ) == eDataType )
		{
			if ( ( pDataChunk->m_eType & RSRCF_HAS_NO_DATA_CHUNK ) == 0 )
			{
				if ( pnumBytes)
					*pnumBytes = pDataChunk->m_numBytes;
				return pDataChunk->m_pvData;
			}
			else
			{
				if ( pnumBytes )
					*pnumBytes = sizeof( pDataChunk->m_numBytes );

				return ( void *)( &pDataChunk->m_numBytes );
			}
		}
	}
	if ( pnumBytes )
		pnumBytes = 0;
	return nullptr;
}

void ITexture::FreeResourceData()
{
	// Clean up the resources data
	for ( DataChunk const *pDataChunk = m_arrDataChunks.data(),
		*pDataChunkEnd = pDataChunk + std::ssize( m_arrDataChunks );
		pDataChunk < pDataChunkEnd; ++pDataChunk )
	{
		pDataChunk->Deallocate();
	}
	m_arrDataChunks.clear();
}

void ITexture::LoadResourceData( IVTFTexture *pVTFTexture )
{
	ks::ScratchArena<> scratch;
	// purge any prior resource data
	FreeResourceData();

	// Load the resources
	if ( unsigned int uiRsrcCount = pVTFTexture->GetResourceTypes( nullptr, 0 ) )
	{
		uint32 *arrRsrcTypes = ( uint32 * )scratch.AllocBytes( uiRsrcCount * sizeof( unsigned int ) );
		pVTFTexture->GetResourceTypes( arrRsrcTypes, uiRsrcCount );

		m_arrDataChunks.reserve( uiRsrcCount );
		for ( uint32 *arrRsrcTypesEnd = arrRsrcTypes + uiRsrcCount;
			arrRsrcTypes < arrRsrcTypesEnd; ++arrRsrcTypes )
		{
			switch ( *arrRsrcTypes )
			{
			case VTF_LEGACY_RSRC_LOW_RES_IMAGE:
			case VTF_LEGACY_RSRC_IMAGE:
				// These stock types use specific load routines
				continue;

			default:
				{
					DataChunk dc;
					dc.m_eType = *arrRsrcTypes;
					dc.m_eType &= ~RSRCF_MASK;

					std::size_t numBytes;
					if ( void *pvData = pVTFTexture->GetResourceData( dc.m_eType, &numBytes ) )
					{
						contract_assert( numBytes >= sizeof( uint32 ) );
						if ( numBytes == sizeof( dc.m_numBytes ) )
						{
							dc.m_eType |= RSRCF_HAS_NO_DATA_CHUNK;
							dc.m_pvData = nullptr;
							std::memcpy( &dc.m_numBytes, pvData, numBytes );
						}
						else
						{
							dc.Allocate( numBytes );
							std::memcpy( dc.m_pvData, pvData, numBytes );
						}

						m_arrDataChunks.push_back( dc );
					}
				}
			}
		}
	}
}

#pragma pack(1)

struct DXTColBlock
{
	unsigned short col0;
	unsigned short col1;

	// no bit fields - use bytes
	unsigned char row[4];
};

struct DXTAlphaBlock3BitLinear
{
	unsigned char alpha0;
	unsigned char alpha1;

	unsigned char stuff[6];
};

#pragma pack()

static void FillCompressedTextureWithSingleColor( int red, int green, int blue, int alpha, unsigned char *pImageData, 
												 int width, int height, int depth, ImageFormat imageFormat )
{
	contract_assert( ( width < 4 ) || !( width % 4 ) );
	contract_assert( ( height < 4 ) || !( height % 4 ) );
	contract_assert( ( depth < 4 ) || !( depth % 4 ) );

	if ( width < 4 && width > 0 )
	{
		width = 4;
	}
	if ( height < 4 && height > 0 )
	{
		height = 4;
	}
	if ( depth < 4 && depth > 1 )
	{
		depth = 4;
	}
	int numBlocks = ( width * height ) >> 4;
	numBlocks *= depth;
	
	DXTColBlock colorBlock;
	std::memset( &colorBlock, 0, sizeof( colorBlock ) );
	( ( BGR565_t * )&( colorBlock.col0 ) )->Set( red, green, blue );
	( ( BGR565_t * )&( colorBlock.col1 ) )->Set( red, green, blue );

	switch( imageFormat )
	{
	case IMAGE_FORMAT_DXT1:
	case IMAGE_FORMAT_ATI1N:	// Invalid block data, but correct memory footprint
		{
			int i;
			for( i = 0; i < numBlocks; i++ )
			{
				std::memcpy( pImageData + i * 8, &colorBlock, sizeof( colorBlock ) );
			}
		}
		break;
	case IMAGE_FORMAT_DXT5:
	case IMAGE_FORMAT_ATI2N:
		{
			int i;
			for( i = 0; i < numBlocks; i++ )
			{
//				memset( pImageData + i * 16, 0, 16 );
				std::memcpy( pImageData + i * 16 + 8, &colorBlock, sizeof( colorBlock ) );
//				memset( pImageData + i * 16 + 8, 0xffff, 8 ); // alpha block
			}
		}
		break;
	default:
		contract_assert( 0 );
		break;
	}
}

//-----------------------------------------------------------------------------
// Generate a gray texture
//-----------------------------------------------------------------------------
void ITexture::GenerateGrayTexture( IVTFTexture *pTexture )
{
	if( pTexture->FaceCount() > 1 )
		return;

	if( pTexture->IsCubeMap() )
		return;

	switch( pTexture->Format() )
	{
		// These are formats that we don't bother with
	case IMAGE_FORMAT_RGBA16161616F:
	case IMAGE_FORMAT_R32F:
	case IMAGE_FORMAT_RGB323232F:
	case IMAGE_FORMAT_RGBA32323232F:
	case IMAGE_FORMAT_UV88:
		break;
	default:
		for (int iFrame = 0; iFrame < pTexture->FrameCount(); ++iFrame )
		{
			for (int iFace = 0; iFace < pTexture->FaceCount(); ++iFace )
			{
				for (int iMip = 0; iMip < pTexture->MipCount(); ++iMip )
				{
					int green  =	128;
					int red	   =	128;
					int blue   =	128;

					int nWidth, nHeight, nDepth;
					pTexture->ComputeMipLevelDimensions( iMip, &nWidth, &nHeight, &nDepth );
					if( pTexture->Format() == IMAGE_FORMAT_DXT1  || pTexture->Format() == IMAGE_FORMAT_DXT5 ||
						pTexture->Format() == IMAGE_FORMAT_ATI1N || pTexture->Format() == IMAGE_FORMAT_ATI2N )
					{
						unsigned char *pImageData = pTexture->ImageData( iFrame, iFace, iMip, 0, 0, 0 );
						FillCompressedTextureWithSingleColor( red, green, blue, 255, pImageData, nWidth, nHeight, nDepth, pTexture->Format() );
					}
					else
					{
						for ( int z = 0; z < nDepth; ++z )
						{
							CPixelWriter pixelWriter;
							pixelWriter.SetPixelMemory( pTexture->Format(), 
								pTexture->ImageData( iFrame, iFace, iMip, 0, 0, z ), pTexture->RowSizeInBytes( iMip ) );

							for (int y = 0; y < nHeight; ++y)
							{
								pixelWriter.Seek( 0, y );
								for (int x = 0; x < nWidth; ++x)
								{
									pixelWriter.WritePixel( red, green, blue, 255 );
								}
							}
						}
					}
				}
			}
		}
		break;
	}
}

//-----------------------------------------------------------------------------
// Generate a texture that shows the various mip levels
//-----------------------------------------------------------------------------
void ITexture::GenerateShowMipLevelsTextures( IVTFTexture *pTexture )
{
	if( pTexture->FaceCount() > 1 )
		return;

	switch( pTexture->Format() )
	{
	// These are formats that we don't bother with for generating mip level textures.
	case IMAGE_FORMAT_RGBA16161616F:
	case IMAGE_FORMAT_R32F:
	case IMAGE_FORMAT_RGB323232F:
	case IMAGE_FORMAT_RGBA32323232F:
	case IMAGE_FORMAT_UV88:
		break;
	default:
		for (int iFrame = 0; iFrame < pTexture->FrameCount(); ++iFrame )
		{
			for (int iFace = 0; iFace < pTexture->FaceCount(); ++iFace )
			{
				for (int iMip = 0; iMip < pTexture->MipCount(); ++iMip )
				{
					int green  =	( ( iMip + 1 ) & 1 ) ? 255 : 0;
					int red	   =	( ( iMip + 1 ) & 2 ) ? 255 : 0;
					int blue   =	( ( iMip + 1 ) & 4 ) ? 255 : 0;

					int nWidth, nHeight, nDepth;
					pTexture->ComputeMipLevelDimensions( iMip, &nWidth, &nHeight, &nDepth );
					if( pTexture->Format() == IMAGE_FORMAT_DXT1  || pTexture->Format() == IMAGE_FORMAT_DXT5 ||
					    pTexture->Format() == IMAGE_FORMAT_ATI1N || pTexture->Format() == IMAGE_FORMAT_ATI2N )
					{
						unsigned char *pImageData = pTexture->ImageData( iFrame, iFace, iMip, 0, 0, 0 );
						int alpha = 255;
						FillCompressedTextureWithSingleColor( red, green, blue, alpha, pImageData, nWidth, nHeight, nDepth, pTexture->Format() );
					}
					else
					{
						for ( int z = 0; z < nDepth; ++z )
						{
							CPixelWriter pixelWriter;
							pixelWriter.SetPixelMemory( pTexture->Format(), 
								pTexture->ImageData( iFrame, iFace, iMip, 0, 0, z ), pTexture->RowSizeInBytes( iMip ) );

							for (int y = 0; y < nHeight; ++y)
							{
								pixelWriter.Seek( 0, y );
								for (int x = 0; x < nWidth; ++x)
								{
									pixelWriter.WritePixel( red, green, blue, 255 );
								}
							}
						}
					}
				}
			}
		}
		break;
	}
}


//-----------------------------------------------------------------------------
// Generate a texture that shows the various mip levels
//-----------------------------------------------------------------------------
void ITexture::CopyLowResImageToTexture( IVTFTexture *pTexture )
{
	int nFlags = pTexture->Flags();
	nFlags |= TEXTUREFLAGS_NOMIP | TEXTUREFLAGS_POINTSAMPLE;
	nFlags &= ~(TEXTUREFLAGS_TRILINEAR | TEXTUREFLAGS_ANISOTROPIC | TEXTUREFLAGS_HINT_DXT5);
	nFlags &= ~(TEXTUREFLAGS_NORMAL | TEXTUREFLAGS_ENVMAP);
	nFlags &= ~(TEXTUREFLAGS_ONEBITALPHA | TEXTUREFLAGS_EIGHTBITALPHA);

	contract_assert( pTexture->FrameCount() == 1 );

	Init( pTexture->Width(), pTexture->Height(), 1, IMAGE_FORMAT_BGR888, nFlags, 1 );
	pTexture->Init( m_LowResImageWidth, m_LowResImageHeight, 1, IMAGE_FORMAT_BGR888, nFlags, 1 );

	// Don't bother computing the actual size; it's actually equal to the low-res size
	// With only one mip level
	m_nActualWidth = m_LowResImageWidth;
	m_nActualHeight = m_LowResImageHeight;
	m_nActualDepth = 1;
	m_nActualMipCount = 1;

	// Copy the row-res image into the VTF Texture
	CPixelWriter pixelWriter;
	pixelWriter.SetPixelMemory( pTexture->Format(),
		pTexture->ImageData( 0, 0, 0 ), pTexture->RowSizeInBytes( 0 ) );

	unsigned char *pLowResImage = m_pLowResImage;
	for ( int y = 0; y < m_LowResImageHeight; ++y )
	{
		pixelWriter.Seek( 0, y );
		for ( int x = 0; x < m_LowResImageWidth; ++x )
		{
			int red = pLowResImage[0];
			int green = pLowResImage[1];
			int blue = pLowResImage[2];
			pLowResImage += 3;

			pixelWriter.WritePixel( red, green, blue, 255 );
		}
	}
}

//-----------------------------------------------------------------------------
// Sets up debugging texture bits, if appropriate
//-----------------------------------------------------------------------------
bool ITexture::SetupDebuggingTextures( IVTFTexture *pVTFTexture )
{

	if ( pVTFTexture->Flags() & TEXTUREFLAGS_NODEBUGOVERRIDE )
		return false;

	if ( g_config.bDrawGray )
	{
		GenerateGrayTexture( pVTFTexture );
		return true;
	}

	if ( g_config.nShowMipLevels )
	{
		// mat_showmiplevels 1 means don't do normal maps
		if ( ( g_config.nShowMipLevels == 1 ) && ( pVTFTexture->Flags() & ( TEXTUREFLAGS_NORMAL | TEXTUREFLAGS_SSBUMP ) ) )
			return false;

		// mat_showmiplevels 2 means don't do base textures
		if ( ( g_config.nShowMipLevels == 2 ) && !( pVTFTexture->Flags() & ( TEXTUREFLAGS_NORMAL | TEXTUREFLAGS_SSBUMP ) ) )
			return false;

		// This mode shows the mip levels as different colors
		GenerateShowMipLevelsTextures( pVTFTexture );
		return true;
	}
	else if ( g_config.bShowLowResImage && pVTFTexture->FrameCount() == 1 && 
		pVTFTexture->FaceCount() == 1 && ((pVTFTexture->Flags() & TEXTUREFLAGS_NORMAL) == 0) &&
		m_LowResImageWidth != 0 && m_LowResImageHeight != 0 )
	{
		// This mode just uses the low res texture
		CopyLowResImageToTexture( pVTFTexture );
		return true;
	}

	return false;
}

//-----------------------------------------------------------------------------
// Converts the texture to the actual format
// Returns true if conversion applied, false otherwise
//-----------------------------------------------------------------------------
bool ITexture::ConvertToActualFormat( IVTFTexture *pVTFTexture )
{
	if ( !g_pShaderDevice->IsUsingGraphics() )
		return false;

	bool bConverted = false;

	ImageFormat fmt = m_ImageFormat;
	ImageFormat dstFormat = ComputeActualFormat( pVTFTexture->Format() );
	if ( fmt != dstFormat )
	{
		pVTFTexture->ConvertImageFormat( dstFormat, false );
		m_ImageFormat = dstFormat;
		bConverted = true;
	}
	// No reason to do this conversion on PS3
	else if ( HardwareConfig()->GetHDRType() == HDR_TYPE_INTEGER &&
		     fmt == dstFormat && dstFormat == IMAGE_FORMAT_RGBA16161616F )
	{
		// This is to force at most the precision of int16 for fp16 texture when running the integer path.
		pVTFTexture->ConvertImageFormat( IMAGE_FORMAT_RGBA16161616, false );
		pVTFTexture->ConvertImageFormat( IMAGE_FORMAT_RGBA16161616F, false );
		bConverted = true;
	}

	return bConverted;
}

void ITexture::GetFilename( char *pOut, int maxLen ) const
{
	const char *pName = m_Name.data();
	bool bIsUNCName = ( pName[0] == '/' && pName[1] == '/' && pName[2] != '/' );

	if ( !bIsUNCName )
	{
		V_snprintf( pOut, maxLen, 
			ks::Concat( "materials/%s", TEXTURE_FNAME_EXTENSION ).c_str(), pName );
	}
	else
	{
		V_snprintf( pOut, maxLen, ks::Concat( "%s", TEXTURE_FNAME_EXTENSION ).c_str(), pName );
	}
}


void ITexture::ReloadFilesInList( IFileList *pFilesToReload )
{
	if ( m_bReference )
		return;
	if ( IsProcedural() || IsRenderTarget() )
		return;

	char filename[MAX_PATH];
	GetFilename( filename, sizeof( filename ) );
	if ( pFilesToReload->IsFileInList( filename ) )
	{
		Download();
	}
}


//-----------------------------------------------------------------------------
// Loads the texture bits from a file or data.
//-----------------------------------------------------------------------------
IVTFTexture *ITexture::LoadTexttureBitsFromFileOrData( void *pSourceData, int nSourceDataSize, char **pResolvedFilename )
{
	char pCacheFileName[MATERIAL_MAX_PATH] = { 0 };
	const char *pName;
	if (m_nInternalFlags & TEXTUREFLAGSINTERNAL_SHOULDEXCLUDE)
	{
		// excluded texture should not be visible, want these to be found during testing
		// use the green checkerboard
		pName = "dev/dev_exclude_error";
	}
	else if ((m_nInternalFlags & TEXTUREFLAGSINTERNAL_SHOULDTEMPEXCLUDE) && m_nDesiredTempDimensionLimit <= 0)
	{
		pName = "dev/dev_temp_exclude";
	}
	else
	{
		pName = m_Name.data();
	}

	bool bIsUNCName = (pName[0] == '/' && pName[1] == '/' && pName[2] != '/');
	if (!bIsUNCName)
	{
		V_snprintf( pCacheFileName, sizeof( pCacheFileName ), ks::Concat( "materials/%s", TEXTURE_FNAME_EXTENSION ).c_str(), pName );
	}
	else
	{
		V_snprintf( pCacheFileName, sizeof( pCacheFileName ), ks::Concat( "%s", TEXTURE_FNAME_EXTENSION ).c_str(), pName );
	}

	if (!pSourceData || !nSourceDataSize)
	{
		// Get the data from disk...
		// NOTE: Reloading the texture bits can cause the texture size, frames, format, pretty much *anything* can change.
		return LoadTextureBitsFromFile( pCacheFileName, pResolvedFilename );
	}
	else
	{
		// use the data provided
		return LoadTextureBitsFromData( pCacheFileName, pSourceData, nSourceDataSize );
	}
}

//-----------------------------------------------------------------------------
// Loads the texture bits from a file.
//-----------------------------------------------------------------------------
IVTFTexture *ITexture::LoadTextureBitsFromFile( char *pCacheFileName, char **ppResolvedFilename )
{
	int nHeaderSize;
	int	nFileSize;

	IVTFTexture *pVTFTexture = ( m_nFlags & TEXTUREFLAGS_ASYNC_DOWNLOAD ) ? GetScratchVTFAsyncTexture() : GetScratchVTFTexture();

	bool bIsCombinedImage = ( pCacheFileName[ 0 ] == '!' ) && g_pMDLCache != nullptr;

	std::span< const std::byte > data;
	std::span< std::byte > optimalBuffer;
	FileHandle_t fileHandle = FILESYSTEM_INVALID_HANDLE;
	int nBytesOptimalRead;	// GCC needs this extra newline due to goto
	int nBytesRead;			// GCC needs this extra newline due to goto

	if ( bIsCombinedImage )
	{
		int		nSize;
		void	*pBuffer = g_pMDLCache->GetCombinedInternalAsset( COMBINED_ASSET_TEXTURE, pCacheFileName, &nSize );

		data = ks::byte_view( pBuffer, nSize );
	}
	else
	{
		while ( fileHandle == FILESYSTEM_INVALID_HANDLE )			// run until found a file or out of rules
		{
			fileHandle = g_pFullFileSystem->OpenEx( pCacheFileName, "rb", 0, MaterialSystem()->GetForcedTextureLoadPathID(), ppResolvedFilename );
			if ( fileHandle == FILESYSTEM_INVALID_HANDLE )
			{
				// try any fallbacks.
				char *pHdrExt = V_stristr( pCacheFileName, ks::Concat( ".hdr", TEXTURE_FNAME_EXTENSION ).c_str() );
				if ( pHdrExt )
				{
					//DevWarning( "A custom HDR cubemap \"%s\": cannot be found on disk.\n"
					//			"This really should have a HDR version, trying a fall back to a non-HDR version.\n", pCacheFileName );
					std::strcpy( pHdrExt, TEXTURE_FNAME_EXTENSION );
				}
				else
				{
					// no more fallbacks
					break;
				}
			}
		}
	
		if ( fileHandle == FILESYSTEM_INVALID_HANDLE )
		{
			if ( !StringHasPrefix( m_Name.data(), "env_cubemap" ) )
			{
				DevWarning( "\"%s\": can't be found on disk\n", pCacheFileName );
			}
			return HandleFileLoadFailedTexture( pVTFTexture );
		}

		int nVersion = VTF_MAJOR_VERSION;

		nHeaderSize = VTFFileHeaderSize( nVersion );

		// restrict read to the header only!
		// header provides info to avoid reading the entire file
		nBytesOptimalRead = GetOptimalReadBuffer( fileHandle, nHeaderSize, optimalBuffer );
		nBytesRead = g_pFullFileSystem->ReadEx( optimalBuffer.data(), nBytesOptimalRead, Min( nHeaderSize, (int)g_pFullFileSystem->Size(fileHandle) ), fileHandle ); // only read as much as the file has
		nBytesRead = nHeaderSize = ((VTFFileBaseHeader_t *)optimalBuffer.data())->headerSize;
		g_pFullFileSystem->Seek( fileHandle, nHeaderSize, FILESYSTEM_SEEK_HEAD );
		data = optimalBuffer.first( std::min< std::size_t >( nBytesRead, optimalBuffer.size() ) );
	}

	// Unserialize the header only
	// need the header first to determine remainder of data
	{
		ks::byte_reader headerReader( data );
		if ( !pVTFTexture->Unserialize( headerReader, true ) )
		{
			Warning( "Error reading texture header \"%s\"\n", pCacheFileName );
			g_pFullFileSystem->Close( fileHandle );
			return HandleFileLoadFailedTexture( pVTFTexture );
		}
	}

	// FIXME: Hack for L4D
	int nHackExtraFlags = 0;
	if ( !V_strnicmp( pCacheFileName, "materials/graffiti/", 19 ) )
	{
		nHackExtraFlags = TEXTUREFLAGS_NOLOD; 
	}
	
	// OSX hackery
	if ( m_nFlags & TEXTUREFLAGS_SRGB )
	{
		nHackExtraFlags |= TEXTUREFLAGS_SRGB; 		
	}

	// Set from stdshaders cpp code
	if ( m_nFlags & TEXTUREFLAGS_ANISOTROPIC )
	{
		nHackExtraFlags |= TEXTUREFLAGS_ANISOTROPIC;
	}

	// Initialize the texture class with vtf header data before operations
	Init(
		pVTFTexture->Width(),
		pVTFTexture->Height(),
		pVTFTexture->Depth(),
		pVTFTexture->Format(),
		pVTFTexture->Flags() | nHackExtraFlags,
		pVTFTexture->FrameCount() );

	VectorCopy( pVTFTexture->Reflectivity(), m_vecReflectivity );

	// Compute the actual texture dimensions
	int nMipSkipCount = ComputeActualSize( false, pVTFTexture );

	m_nMipSkipCount = nMipSkipCount;

	// Determine how much of the file to read in
	nFileSize = pVTFTexture->FileSize( nMipSkipCount );

	// Read only the portion of the file that we care about
	g_pFullFileSystem->Seek( fileHandle, 0, FILESYSTEM_SEEK_HEAD );
	nBytesOptimalRead = GetOptimalReadBuffer( fileHandle, nFileSize, optimalBuffer );
	nBytesRead = g_pFullFileSystem->ReadEx( optimalBuffer.data(), nBytesOptimalRead, nFileSize, fileHandle );
	g_pFullFileSystem->Close( fileHandle );
	data = optimalBuffer.first( std::min< std::size_t >( nBytesRead, optimalBuffer.size() ) );

	// NOTE: Skipping mip levels here will cause the size to be changed...
	ks::byte_reader reader( data );
	if ( !pVTFTexture->Unserialize( reader, false, nMipSkipCount ) )
	{
		Warning( "Error reading material data \"%s\"\n", pCacheFileName );
		return HandleFileLoadFailedTexture( pVTFTexture );
	}

	// Build the low-res texture
	LoadLowResTexture( pVTFTexture );

	// load resources
	LoadResourceData( pVTFTexture );

	// Try to set up debugging textures, if we're in a debugging mode
	if ( !IsProcedural() )
	{
		SetupDebuggingTextures( pVTFTexture );
	}

	ConvertToActualFormat( pVTFTexture );

	return pVTFTexture;
}

//-----------------------------------------------------------------------------
// Loads the texture bits from provided data.
//-----------------------------------------------------------------------------
IVTFTexture *ITexture::LoadTextureBitsFromData( char *pCacheFileName, void *pSourceData, int nSourceDataSize )
{
	IVTFTexture *pVTFTexture = ( m_nFlags & TEXTUREFLAGS_ASYNC_DOWNLOAD ) ? GetScratchVTFAsyncTexture() : GetScratchVTFTexture();

	const std::span< const std::byte > data = ks::byte_view( pSourceData, nSourceDataSize );

	int nVersion = VTF_MAJOR_VERSION;

	int nHeaderSize = VTFFileHeaderSize( nVersion );
	if ( nSourceDataSize < nHeaderSize )
	{
		Warning( "Error reading texture header \"%s\"\n", pCacheFileName );
		return HandleFileLoadFailedTexture( pVTFTexture );
	}

	// Unserialize the header only
	// need the header first to determine remainder of data
	{
		ks::byte_reader headerReader( data );
		if ( !pVTFTexture->Unserialize( headerReader, true ) )
		{
			Warning( "Error reading texture header \"%s\"\n", pCacheFileName );
			return HandleFileLoadFailedTexture( pVTFTexture );
		}
	}

	// FIXME: Hack for L4D
	int nHackExtraFlags = 0;
	if ( !V_strnicmp( pCacheFileName, "materials/graffiti/", 19 ) )
	{
		nHackExtraFlags = TEXTUREFLAGS_NOLOD; 
	}

	// OSX hackery
	if ( m_nFlags & TEXTUREFLAGS_SRGB )
	{
		nHackExtraFlags |= TEXTUREFLAGS_SRGB; 		
	}

	// Set from stdshaders cpp code
	if ( m_nFlags & TEXTUREFLAGS_ANISOTROPIC )
	{
		nHackExtraFlags |= TEXTUREFLAGS_ANISOTROPIC;
	}

	if ( m_nFlags & TEXTUREFLAGS_ASYNC_DOWNLOAD )
	{
		nHackExtraFlags |= TEXTUREFLAGS_ASYNC_DOWNLOAD;
	}

	// Initialize the texture class with vtf header data before operations
	Init(
		pVTFTexture->Width(),
		pVTFTexture->Height(),
		pVTFTexture->Depth(),
		pVTFTexture->Format(),
		pVTFTexture->Flags() | nHackExtraFlags,
		pVTFTexture->FrameCount() );

	VectorCopy( pVTFTexture->Reflectivity(), m_vecReflectivity );

	// Compute the actual texture dimensions
	int nMipSkipCount = ComputeActualSize( false, pVTFTexture );

	m_nMipSkipCount = nMipSkipCount;

	// NOTE: Skipping mip levels here will cause the size to be changed...
	ks::byte_reader reader( data );
	if ( !pVTFTexture->Unserialize( reader, false, nMipSkipCount ) )
	{
		Warning( "Error reading texture data \"%s\"\n", pCacheFileName );
		return HandleFileLoadFailedTexture( pVTFTexture );
	}

	// Build the low-res texture
	LoadLowResTexture( pVTFTexture );

	// Load the resources
	LoadResourceData( pVTFTexture );

	// Try to set up debugging textures, if we're in a debugging mode
	if ( !IsProcedural() )
	{
		SetupDebuggingTextures( pVTFTexture );
	}

	ConvertToActualFormat( pVTFTexture );

	return pVTFTexture;
}

IVTFTexture *ITexture::HandleFileLoadFailedTexture( IVTFTexture *pVTFTexture )
{
	// This will make a checkerboard texture to indicate failure
	pVTFTexture->Init( 32, 32, 1, IMAGE_FORMAT_BGRA8888, m_nFlags, 1 );
	Init( pVTFTexture->Width(), pVTFTexture->Height(), pVTFTexture->Depth(), pVTFTexture->Format(), 
		  pVTFTexture->Flags(), pVTFTexture->FrameCount() );
	m_vecReflectivity.Init( 0.5f, 0.5f, 0.5f );

	// NOTE: For mat_picmip to work, we must use the same size (32x32)
	// Which should work since every card can handle textures of that size
	m_nActualWidth = pVTFTexture->Width();
	m_nActualHeight = pVTFTexture->Height();
	m_nActualMipCount = 1;

	// generate the checkerboard
	TextureManager()->GenerateErrorTexture( this, pVTFTexture );
	ConvertToActualFormat( pVTFTexture );

	// Deactivate procedural texture...
	m_nFlags &= ~TEXTUREFLAGS_PROCEDURAL;
	m_nInternalFlags |= TEXTUREFLAGSINTERNAL_ERROR;

	return pVTFTexture;
}

//-----------------------------------------------------------------------------
// Computes subrect for a particular miplevel
//-----------------------------------------------------------------------------
void ITexture::ComputeMipLevelSubRect( const Rect_t* pSrcRect, int nMipLevel, Rect_t *pSubRect )
{
	if (nMipLevel == 0)
	{
		*pSubRect = *pSrcRect;
		return;
	}

	float flInvShrink = 1.0f / (float)(1 << nMipLevel);
	pSubRect->x = pSrcRect->x * flInvShrink;
	pSubRect->y = pSrcRect->y * flInvShrink;
	pSubRect->width = (int)std::ceil( (pSrcRect->x + pSrcRect->width) * flInvShrink ) - pSubRect->x;
	pSubRect->height = (int)ceil( (pSrcRect->y + pSrcRect->height) * flInvShrink ) - pSubRect->y;
}


//-----------------------------------------------------------------------------
// Computes the face count + first face
//-----------------------------------------------------------------------------
void ITexture::GetDownloadFaceCount( int &nFirstFace, int &nFaceCount )
{
	nFaceCount = 1;
	nFirstFace = 0;
	if ( IsCubeMap() )
	{
		nFaceCount = CUBEMAP_FACE_COUNT;
	}
}


//-----------------------------------------------------------------------------
// Generates the procedural bits
//-----------------------------------------------------------------------------
IVTFTexture *ITexture::ReconstructPartialProceduralBits( const Rect_t *pRect, Rect_t *pActualRect )
{
	// Figure out the actual size for this texture based on the current mode
	ComputeActualSize();

	// Figure out how many mip levels we're skipping...
	int nSizeFactor = 1;
	int nWidth = ITexture::GetActualWidth();
	if ( nWidth != 0 )
	{
		nSizeFactor = GetMappingWidth() / nWidth;
	}
	int nMipSkipCount = 0;
	while (nSizeFactor > 1)
	{
		nSizeFactor >>= 1;
		++nMipSkipCount;
	}

	// Determine a rectangle appropriate for the actual size...
	// It must bound all partially-covered pixels..
	ComputeMipLevelSubRect( pRect, nMipSkipCount, pActualRect );


	
	// Create the texture
	IVTFTexture *pVTFTexture = GetScratchVTFTexture();

	// Initialize the texture
	pVTFTexture->Init( m_nActualWidth, m_nActualHeight, m_nActualDepth,
		ComputeActualFormat( m_ImageFormat ), m_nFlags, m_nFrameCount );

	// Generate the bits from the installed procedural regenerator
	if ( m_pTextureRegenerator )
	{
		m_pTextureRegenerator->RegenerateTextureBits( this, pVTFTexture, pActualRect );
	}
	else
	{
		// In this case, we don't have one, so just use a checkerboard...
		TextureManager()->GenerateErrorTexture( this, pVTFTexture );
	}

	return pVTFTexture;
}


//-----------------------------------------------------------------------------
// Regenerates the bits of a texture within a particular rectangle
//-----------------------------------------------------------------------------
void ITexture::ReconstructPartialTexture( const Rect_t *pRect )
{
	// FIXME: for now, only procedural textures can handle sub-rect specification.
	contract_assert( IsProcedural() );

	// Also, we need procedural textures that have only a single copy!!
	// Otherwise this partial upload will not occur on all copies
	contract_assert( m_nFlags & TEXTUREFLAGS_SINGLECOPY );

	Rect_t vtfRect;
	IVTFTexture *pVTFTexture = ReconstructPartialProceduralBits( pRect, &vtfRect );

	// FIXME: for now, depth textures do not work with this.
	contract_assert( pVTFTexture->Depth() == 1 );

	// Make sure we've allocated the API textures
	if ( !HasBeenAllocated() )
	{
		if ( !AllocateShaderAPITextures() )
			return;
	}


	int nFaceCount, nFirstFace;
	GetDownloadFaceCount( nFirstFace, nFaceCount );
	
	// Blit down portions of the various VTF frames into the board memory
	int nStride;
	Rect_t mipRect;
	for ( int iFrame = 0; iFrame < m_nFrameCount; ++iFrame )
	{
		Modify( iFrame );

		for ( int iFace = 0; iFace < nFaceCount; ++iFace )
		{
			for ( int iMip = 0; iMip < m_nActualMipCount;  ++iMip )
			{
				pVTFTexture->ComputeMipLevelSubRect( &vtfRect, iMip, &mipRect );
				nStride = pVTFTexture->RowSizeInBytes( iMip );
				unsigned char *pBits = pVTFTexture->ImageData( iFrame, iFace + nFirstFace, iMip, mipRect.x, mipRect.y, 0 );
				g_pShaderAPI->TexSubImage2D(
					iMip,
					iFace,
					mipRect.x,
					mipRect.y,
					0,
					mipRect.width,
					mipRect.height,
					pVTFTexture->Format(),
					nStride,
					false,
					pBits );
			}
		}
	}
}


//-----------------------------------------------------------------------------
// Generates the procedural bits
//-----------------------------------------------------------------------------
IVTFTexture *ITexture::ReconstructProceduralBits()
{
	// Figure out the actual size for this texture based on the current mode
	ComputeActualSize();


	// Create the texture
	IVTFTexture *pVTFTexture = GetScratchVTFTexture();

	// Initialize the texture
	pVTFTexture->Init( m_nActualWidth, m_nActualHeight, m_nActualDepth,
		ComputeActualFormat( m_ImageFormat ), m_nFlags, m_nFrameCount );

	// Generate the bits from the installed procedural regenerator
	if ( m_pTextureRegenerator )
	{
		Rect_t rect;
		rect.x = 0; rect.y = 0;
		rect.width = m_nActualWidth; 
		rect.height = m_nActualHeight; 
		m_pTextureRegenerator->RegenerateTextureBits( this, pVTFTexture, &rect );
	}
	else if ( !ImageLoader::IsFloatFormat( m_ImageFormat ) && !ImageLoader::IsRuntimeCompressed( m_ImageFormat ) )
	{
		// In this case, we don't have one, so just use a checkerboard...
		TextureManager()->GenerateErrorTexture( this, pVTFTexture );
	}

	return pVTFTexture;
}

void ITexture::WriteDataToShaderAPITexture( int nFrameCount, int nFaceCount, int nFirstFace, int nMipCount, IVTFTexture *pVTFTexture, ImageFormat fmt )
{
	for ( int iFrame = 0; iFrame < m_nFrameCount; ++iFrame )
	{
		Modify( iFrame );

		for ( int iFace = 0; iFace < nFaceCount; ++iFace )
		{
			for ( int iMip = 0; iMip < nMipCount; ++iMip )
			{
				unsigned char *pBits;
				int nWidth, nHeight, nDepth;
				pVTFTexture->ComputeMipLevelDimensions( iMip, &nWidth, &nHeight, &nDepth );
				for ( int z = 0; z < nDepth; ++z )
				{
					pBits = pVTFTexture->ImageData( iFrame, iFace + nFirstFace, iMip, 0, 0, z );

					g_pShaderAPI->TexImage2D( iMip, iFace, fmt, z, nWidth, nHeight, pVTFTexture->Format(), false, pBits );
				}
			}
		}
	}
}

bool ITexture::IsDepthTextureFormat( ImageFormat fmt )
{
	return ( ( m_ImageFormat == IMAGE_FORMAT_D16_SHADOW  ) || 
			 ( m_ImageFormat == IMAGE_FORMAT_D24X8_SHADOW ) ||
			 ( m_ImageFormat == IMAGE_FORMAT_D24S8 ) );
}


//-----------------------------------------------------------------------------
// Sets or updates the texture bits
//-----------------------------------------------------------------------------
void ITexture::ReconstructTexture( void *pSourceData, int nSourceDataSize )
{
	int oldWidth = m_nActualWidth;
	int oldHeight = m_nActualHeight;
	int oldDepth = m_nActualDepth;
	int oldMipCount = m_nActualMipCount;
	int oldFrameCount = m_nFrameCount;

	// FIXME: Should RenderTargets be a special case of Procedural?
	char *pResolvedFilename = nullptr;
	IVTFTexture *pVTFTexture = nullptr;

	if ( IsProcedural() )
	{
		// This will call the installed texture bit regeneration interface
		pVTFTexture = ReconstructProceduralBits();
	}
	else if ( IsRenderTarget() )
	{
		// Compute the actual size + format based on the current mode
		ComputeActualSize( true );
	}
	else
	{
		pVTFTexture = LoadTexttureBitsFromFileOrData( pSourceData, nSourceDataSize, &pResolvedFilename );
	}

	if ( !HasBeenAllocated() ||
		m_nActualWidth != oldWidth ||
		m_nActualHeight != oldHeight ||
		m_nActualDepth != oldDepth ||
		m_nActualMipCount != oldMipCount ||
		m_nFrameCount != oldFrameCount )
	{
		if ( HasBeenAllocated() )
		{
			// This is necessary for the reload case, we may discover there
			// are more frames of a texture animation, for example, which means
			// we can't rely on having the same number of texture frames.
			FreeShaderAPITextures();
		}

		// Create the shader api textures, except temp render targets on 360.
		if ( !AllocateShaderAPITextures() )
			return;
	}

	// Render Targets just need to be cleared, they have no upload
	if ( IsRenderTarget() )
	{
		// Clear the render target to opaque black
		// Only clear if we're not a depth-stencil texture
		if ( !IsDepthTextureFormat( m_ImageFormat ) )
		{
			CMatRenderContextPtr pRenderContext( MaterialSystem() );
			ITexture *pThisTexture = GetEmbeddedTexture( 0 );
			pRenderContext->PushRenderTargetAndViewport( pThisTexture );						// Push this texture on the stack
			g_pShaderAPI->ClearColor4ub( 0, 0, 0, 0xFF );										// Set the clear color to opaque black
			g_pShaderAPI->ClearBuffers( true, false, false, m_nActualWidth, m_nActualHeight );	// Clear the target
			pRenderContext->PopRenderTargetAndViewport();										// Pop back to previous target
		}
		// no upload
		return;
	}

	// Blit down the texture faces, frames, and mips into the board memory
	int nFirstFace, nFaceCount;
	GetDownloadFaceCount( nFirstFace, nFaceCount );

	WriteDataToShaderAPITexture( m_nFrameCount, nFaceCount, nFirstFace, m_nActualMipCount, pVTFTexture, m_ImageFormat );

	//lwss - This is actually done with MemAlloc_Alloc(). Goes through about 15 function calls, unsure where exactly but it was flagged by ASAN
	//delete [] pResolvedFilename;
	g_pMemAlloc->Free( pResolvedFilename );
	//lwss end

	// the 360 does not persist a large buffer
	// the pc can afford to persist a large buffer
	FreeOptimalReadBuffer( false ? 32*1024 : 6*1024*1024 );
}

// Get the shaderapi texture handle associated w/ a particular frame
ShaderAPITextureHandle_t ITexture::GetTextureHandle( int nFrame, int nTextureChannel )
{
	if ( m_nActiveTarget >= 0 )
	{
		contract_assert( materials->GetRenderContext()->GetCallQueue() == nullptr );
		contract_assert( m_nActiveTarget < std::ssize( m_Targets ) );
		return m_nActiveTarget < std::ssize( m_Targets ) ? m_Targets[m_nActiveTarget].handle : INVALID_SHADERAPI_TEXTURE_HANDLE;
	}
	if ( m_bReference )
		return m_hReferenceHandle;
	if ( nFrame < 0 )
	{
		nFrame = 0;
		Warning( "ITexture::GetTextureHandle(): nFrame is < 0!\n" );
	}
	if ( nFrame >= m_nFrameCount )
	{
		// NOTE: This can happen during alt-tab.  If you alt-tab while loading a level then the first local cubemap bind will do this, for example.
		contract_assert( nFrame < m_nFrameCount );
		return INVALID_SHADERAPI_TEXTURE_HANDLE;
	}
	contract_assert( nTextureChannel < 2 );

	// Make sure we've actually allocated the texture handles
	contract_assert( HasBeenAllocated() );
	if ( m_pTextureHandles == nullptr || !HasBeenAllocated() )
	{
		return INVALID_SHADERAPI_TEXTURE_HANDLE;
	}

	return m_pTextureHandles[nFrame];
}

void ITexture::GetLowResColorSample( float s, float t, float *color ) const
{
	if ( m_bReference )
		return;
	if ( m_LowResImageWidth <= 0 || m_LowResImageHeight <= 0 )
	{
//		Warning( "Programming error: GetLowResColorSample \"%s\": %dx%d\n", m_pName, ( int )m_LowResImageWidth, ( int )m_LowResImageHeight );
		return;
	}

	// force s and t into [0,1)
	if ( s < 0.0f )
	{
		s = ( 1.0f - ( float )( int )s ) + s;
	}
	if ( t < 0.0f )
	{
		t = ( 1.0f - ( float )( int )t ) + t;
	}
	s = s - ( float )( int )s;
	t = t - ( float )( int )t;

	s *= m_LowResImageWidth;
	t *= m_LowResImageHeight;

	int wholeS, wholeT;
	wholeS = ( int )s;
	wholeT = ( int )t;
	float fracS, fracT;
	fracS = s - ( float )( int )s;
	fracT = t - ( float )( int )t;

	// filter twice in the s dimension.
	float sColor[2][3];
	int wholeSPlusOne = ( wholeS + 1 ) % m_LowResImageWidth;
	int wholeTPlusOne = ( wholeT + 1 ) % m_LowResImageHeight;
	sColor[0][0] = ( 1.0f - fracS ) * ( m_pLowResImage[( wholeS + wholeT * m_LowResImageWidth ) * 3 + 0] * ( 1.0f / 255.0f ) );
	sColor[0][1] = ( 1.0f - fracS ) * ( m_pLowResImage[( wholeS + wholeT * m_LowResImageWidth ) * 3 + 1] * ( 1.0f / 255.0f ) );
	sColor[0][2] = ( 1.0f - fracS ) * ( m_pLowResImage[( wholeS + wholeT * m_LowResImageWidth ) * 3 + 2] * ( 1.0f / 255.0f ) );
	sColor[0][0] += fracS * ( m_pLowResImage[( wholeSPlusOne + wholeT * m_LowResImageWidth ) * 3 + 0] * ( 1.0f / 255.0f ) );
	sColor[0][1] += fracS * ( m_pLowResImage[( wholeSPlusOne + wholeT * m_LowResImageWidth ) * 3 + 1] * ( 1.0f / 255.0f ) );
	sColor[0][2] += fracS * ( m_pLowResImage[( wholeSPlusOne + wholeT * m_LowResImageWidth ) * 3 + 2] * ( 1.0f / 255.0f ) );

	sColor[1][0] = ( 1.0f - fracS ) * ( m_pLowResImage[( wholeS + wholeTPlusOne * m_LowResImageWidth ) * 3 + 0] * ( 1.0f / 255.0f ) );
	sColor[1][1] = ( 1.0f - fracS ) * ( m_pLowResImage[( wholeS + wholeTPlusOne * m_LowResImageWidth ) * 3 + 1] * ( 1.0f / 255.0f ) );
	sColor[1][2] = ( 1.0f - fracS ) * ( m_pLowResImage[( wholeS + wholeTPlusOne * m_LowResImageWidth ) * 3 + 2] * ( 1.0f / 255.0f ) );
	sColor[1][0] += fracS * ( m_pLowResImage[( wholeSPlusOne + wholeTPlusOne * m_LowResImageWidth ) * 3 + 0] * ( 1.0f / 255.0f ) );
	sColor[1][1] += fracS * ( m_pLowResImage[( wholeSPlusOne + wholeTPlusOne * m_LowResImageWidth ) * 3 + 1] * ( 1.0f / 255.0f ) );
	sColor[1][2] += fracS * ( m_pLowResImage[( wholeSPlusOne + wholeTPlusOne * m_LowResImageWidth ) * 3 + 2] * ( 1.0f / 255.0f ) );

	color[0] = sColor[0][0] * ( 1.0f - fracT ) + sColor[1][0] * fracT;
	color[1] = sColor[0][1] * ( 1.0f - fracT ) + sColor[1][1] * fracT;
	color[2] = sColor[0][2] * ( 1.0f - fracT ) + sColor[1][2] * fracT;
}

int ITexture::GetApproximateVidMemBytes( void ) const
{
	if ( m_bReference )
		return 32;
	ImageFormat format = GetImageFormat();
	int width = GetActualWidth();
	int height = GetActualHeight();
	int depth = GetActualDepth();
	int numFrames = GetNumAnimationFrames();
	bool isMipmapped = IsMipmapped();

	return numFrames * ImageLoader::GetMemRequired( width, height, depth, format, isMipmapped );
}

void ITexture::CopyFrameBufferToMe( int nRenderTargetID, Rect_t *pSrcRect, Rect_t *pDstRect )
{
	if ( m_bReference )
		return;
	if ( m_nActiveTarget >= 0 && m_nActiveTarget < std::ssize( m_Targets ) )
	{
		contract_assert( materials->GetRenderContext()->GetCallQueue() == nullptr );
		contract_assert( m_pTextureHandles && m_nFrameCount >= 1 );
		if ( m_pTextureHandles && m_nFrameCount >= 1 )
			g_pShaderAPI->CopyRenderTargetToTextureEx( m_Targets[m_nActiveTarget].handle, nRenderTargetID, pSrcRect, pDstRect );
		return;
	}
	contract_assert( m_pTextureHandles && m_nFrameCount >= 1 );

	if ( m_pTextureHandles && m_nFrameCount >= 1 )
	{
		g_pShaderAPI->CopyRenderTargetToTextureEx( m_pTextureHandles[0], nRenderTargetID, pSrcRect, pDstRect );
	}
}

void ITexture::CopyMeToFrameBuffer( int nRenderTargetID, Rect_t *pSrcRect, Rect_t *pDstRect )
{
	if ( m_bReference )
		return;
	contract_assert( m_pTextureHandles && m_nFrameCount >= 1 );

	if ( m_pTextureHandles && m_nFrameCount >= 1 )
	{
		g_pShaderAPI->CopyTextureToRenderTargetEx( nRenderTargetID, m_pTextureHandles[0], pSrcRect, pDstRect );
	}
}

ITexture *ITexture::GetEmbeddedTexture( int nIndex )
{
	return ( nIndex == 0 ) ? this : nullptr;
}

void ITexture::InitFromHandle( const char *pTextureName, const char *pTextureGroupName, ShaderAPITextureHandle_t hTexture )
{
	m_bReference = true;
	SetName( pTextureName );
	m_TextureGroupName = ks::global_symbols().intern( ks::nz( pTextureGroupName ) );
	m_hReferenceHandle = hTexture;
	m_nMappingWidth = m_nMappingHeight = 1;
	m_nFrameCount = 1;
	int w, h, d;
	g_pShaderAPI->GetTextureDimensions( hTexture, w, h, d );
	m_nActualWidth = w;
	m_nActualHeight = h;
}

int ITexture::ActiveSubTargetDownSize() const
{
	if ( m_Targets.empty() )
		return 1;

	int nTarget = m_nActiveTarget;
	if ( materials->GetRenderContext()->GetCallQueue() )
		nTarget = m_nQueuedActiveTarget;
	contract_assert( nTarget < std::ssize( m_Targets ) );
	return nTarget >= 0 && nTarget < std::ssize( m_Targets ) ? m_Targets[nTarget].iDownSizePow2 : 1;
}

void ITexture::AddDownsizedSubTarget( const char *szName, int iDownsizePow2, MaterialRenderTargetDepth_t depth )
{
	if ( !m_bMultiTarget )
		return;

	// normalize and convert to a symbol
	char szCleanName[MAX_PATH];
	contract_assert( HasBeenAllocated() );
	m_Targets.push_back( {
		.name = NormalizeTextureName( szName, szCleanName, sizeof( szCleanName ) ),
		.iDownSizePow2 = iDownsizePow2,
		.handle = INVALID_SHADERAPI_TEXTURE_HANDLE,
		.depthHandle = INVALID_SHADERAPI_TEXTURE_HANDLE,
		.bHasSeparateDepth = ( depth == MATERIAL_RT_DEPTH_SEPARATE ) || ( depth == MATERIAL_RT_DEPTH_ONLY ),
	} );
}

void ITexture::SetActiveSubTarget( const char *szName )
{
	if ( !m_bMultiTarget )
		return;

	ICallQueue *pCallQueue = materials->GetRenderContext()->GetCallQueue();
	int &nTarget = pCallQueue ? m_nQueuedActiveTarget : m_nActiveTarget;
	nTarget = -1;
	if ( szName )
	{
		char szCleanName[MAX_PATH];
		NormalizeTextureName( szName, szCleanName, sizeof( szCleanName ) );
		auto it = std::ranges::find( m_Targets, std::string_view( szCleanName ), &SubTarget_t::name );
		if ( it != m_Targets.end() )
			nTarget = int( it - m_Targets.begin() );
	}

	if ( pCallQueue )
		pCallQueue->QueueCall( this, &ITexture::SetActiveSubTarget, szName );
}

void ITexture::DeleteIfUnreferenced()
{
	if ( m_nRefCount > 0 )
		return;

	TextureManager()->RemoveTexture( this );
}

//Swap everything about a texture except the name. Created to support Portal mod's need for swapping out water render targets in recursive stencil views
void ITexture::SwapContents( ITexture *pOther )
{
	ks::ScratchArena<> scratch;
	if( (pOther == nullptr) || (pOther == this) || m_bReference )
		return;

	ICallQueue *pCallQueue = materials->GetRenderContext()->GetCallQueue();
	if ( pCallQueue )
	{
		pCallQueue->QueueCall( this, &ITexture::SwapContents, pOther );
		return;
	}


	ITexture *pOtherAsCTexture = pOther;
	contract_assert( !pOtherAsCTexture->m_bReference && "Texture swapping broken" );

	ITexture *pTemp = (ITexture *)scratch.AllocBytes( sizeof( ITexture ) );
	
	//swap everything
	std::memcpy( (void *)pTemp, (void *)this, sizeof( ITexture ) );
	memcpy( (void *)this, (void *)pOtherAsCTexture, sizeof( ITexture ) );
	memcpy( (void *)pOtherAsCTexture, (void *)pTemp, sizeof( ITexture ) );

	//we have the other's name, give it back
	pOtherAsCTexture->m_Name = m_Name;

	//pTemp still has our name
	m_Name = pTemp->m_Name;
}

void ITexture::MarkAsPreloaded( bool bSet )
{
	if ( m_bReference )
		return;
	if ( bSet )
	{
		m_nInternalFlags |= TEXTUREFLAGSINTERNAL_PRELOADED;
	}
	else
	{
		m_nInternalFlags &= ~TEXTUREFLAGSINTERNAL_PRELOADED;
	}
}

bool ITexture::IsPreloaded() const
{
	if ( m_bReference )
		return true;
	return ( ( m_nInternalFlags & TEXTUREFLAGSINTERNAL_PRELOADED ) != 0 );
}

void ITexture::MarkAsExcluded( bool bSet, int nDimensionsLimit, bool bMarkAsTrumpedExclude )
{
	if ( m_bReference )
		return;
	if ( bSet )
	{
		// exclusion trumps picmipping
		m_nInternalFlags |= TEXTUREFLAGSINTERNAL_SHOULDEXCLUDE;
		// unique exclusion state to identify maximum exclusion
		m_nDesiredDimensionLimit = -1;
	}
	else
	{
		// not excluding, but can optionally picmip
		m_nInternalFlags &= ~TEXTUREFLAGSINTERNAL_SHOULDEXCLUDE;
		m_nDesiredDimensionLimit = nDimensionsLimit;
	}

	if ( !bSet && nDimensionsLimit > 0 && bMarkAsTrumpedExclude )
	{
		m_nInternalFlags |= TEXTUREFLAGSINTERNAL_FORCED_TO_EXCLUDE;
	}
}

bool ITexture::IsTempExcluded() const
{
	return ( ( m_nInternalFlags & ( TEXTUREFLAGSINTERNAL_SHOULDTEMPEXCLUDE | TEXTUREFLAGSINTERNAL_TEMPEXCLUDED ) ) != 0 );
}

bool ITexture::CanBeTempExcluded() const
{
	return ( m_nRefCount == 1 && 
		m_nFrameCount == 1 && 
		!IsError() && 
		!IsRenderTarget() && 
		!IsProcedural() && 
		!IsCubeMap() );
}

bool ITexture::MarkAsTempExcluded( bool bSet, int nExcludedDimensionLimit )
{
	if ( !CanBeTempExcluded() )
	{
		// not possible to temp exclude these
		return false;
	}

	if ( bSet )
	{
		// temp exclusion can drive the texture to a smaller footprint
		m_nInternalFlags |= TEXTUREFLAGSINTERNAL_SHOULDTEMPEXCLUDE;
		// unique exclusion state to identify exclusion
		m_nDesiredTempDimensionLimit = nExcludedDimensionLimit > 0 ? nExcludedDimensionLimit : -1;
	}
	else
	{
		// no longer temp excluding, default to expected normal exclusion limit
		m_nInternalFlags &= ~TEXTUREFLAGSINTERNAL_SHOULDTEMPEXCLUDE;
		m_nDesiredTempDimensionLimit = m_nDesiredDimensionLimit;
	}

	// temp excludes need to be tracked from normal excludes
	m_nInternalFlags |= TEXTUREFLAGSINTERNAL_TEMPEXCLUDE_UPDATE;

	return true;
}

bool ITexture::UpdateExcludedState()
{
	if ( m_bReference )
		return true;
	bool bRequiresDownload = false;

	// temp excludes
	bool bDesiredTempExclude = ( m_nInternalFlags & TEXTUREFLAGSINTERNAL_SHOULDTEMPEXCLUDE ) != 0;
	bool bActualTempExclude = ( m_nInternalFlags & TEXTUREFLAGSINTERNAL_TEMPEXCLUDED ) != 0;

	if ( bDesiredTempExclude || bActualTempExclude )
	{
		if ( m_nActualDimensionLimit != m_nDesiredTempDimensionLimit )
		{
			bRequiresDownload = true;
		}
		else
		{
			// temp excludes trump any normal exclude, and normal excludes are ignored until the temp state is cleared
			return false;
		}
	}
	
	// normal excludes
	if ( m_nActualDimensionLimit != m_nDesiredDimensionLimit )
	{
		bRequiresDownload = true;
	}

	if ( m_nInternalFlags & TEXTUREFLAGSINTERNAL_QUEUEDLOAD )
	{
		// already scheduled by the queued loader, the QL wins
		// a fixup will occur later once the QL finishes
		return false;
	}

	if ( bRequiresDownload )
	{
		if ( ( m_nInternalFlags & TEXTUREFLAGSINTERNAL_TEMPEXCLUDE_UPDATE ) && g_MaterialSystem.IsLevelLoadingComplete() && mat_exclude_async_update.GetBool() )
		{
			// temp excludes are async downloaded ONLY in the middle of gameplay, otherwise they do the normal sync download
			// the async download path is !!!ONLY!!! wired for highly constrained temp exclusions, not for general purpose texture downloading
			ScheduleExcludeAsyncDownload();
		}
		else
		{
			// force the texture to re-download, causes the texture bits to match its desired exclusion state
			Download();
		}
	}

	return bRequiresDownload;
}

bool ITexture::IsForceExcluded() const
{
	return ( ( m_nInternalFlags & TEXTUREFLAGSINTERNAL_FORCED_TO_EXCLUDE ) != 0 );
}

bool ITexture::ClearForceExclusion()
{
	if ( !IsForceExcluded() )
		return false;

	// clear the forced exclusion state
	m_nInternalFlags &= ~TEXTUREFLAGSINTERNAL_FORCED_TO_EXCLUDE;
	m_nDesiredDimensionLimit = 0;

	return UpdateExcludedState();
}

bool ITexture::IsAsyncDone() const
{
	// we only check for async completion on textures that were async downloaded
	// this function gets called on textures that might be loaded normally sometimes, so it needs to handle that case
	if ( m_nFlags & TEXTUREFLAGS_ASYNC_DOWNLOAD )
	{
		return ( ( m_nInternalFlags & TEXTUREFLAGSINTERNAL_ASYNC_DONE ) != 0 );
	}

	return true;
}

static void IOAsyncCallbackTexture( const FileAsyncRequest_t &asyncRequest, int numReadBytes, FSAsyncStatus_t asyncStatus )
{
	// interpret the async error
	AsyncTextureLoadError_t loaderError;
	switch ( asyncStatus )
	{
	case FSASYNC_OK:
		loaderError = ASYNCTEXTURE_LOADERROR_NONE;
		break;
	case FSASYNC_ERR_FILEOPEN:
		loaderError = ASYNCTEXTURE_LOADERROR_FILEOPEN;
		break;
	default:
		loaderError = ASYNCTEXTRUE_LOADERROR_READING;
	}

	g_MaterialSystem.OnAsyncTextureDataComplete( (AsyncTextureContext_t *)asyncRequest.pContext, asyncRequest.pData, numReadBytes, loaderError );
}

bool ITexture::ScheduleAsyncDownload()
{
	if ( !( m_nFlags & TEXTUREFLAGS_ASYNC_DOWNLOAD ) )
	{
		// only textures flagged of Async Download can be Async downloaded
		contract_assert( 0 );
		return false;
	}

	if ( m_hAsyncControl )
	{
		// already scheduled
		// this atomically marks when it can be rescheduled
		return false;
	}

	const char *pName;
	pName = m_Name.data();

	char cacheFileName[MATERIAL_MAX_PATH];
	// resolve the relative texture filename to its absolute path
	bool bIsUNCName = ( pName[0] == '/' && pName[1] == '/' && pName[2] != '/' );
	if ( !bIsUNCName )
	{
		V_snprintf( cacheFileName, sizeof( cacheFileName ), ks::Concat( "materials/%s", TEXTURE_FNAME_EXTENSION ).c_str(), pName );
	}
	else
	{
		V_snprintf( cacheFileName, sizeof( cacheFileName ), ks::Concat( "%s", TEXTURE_FNAME_EXTENSION ).c_str(), pName );
	}

	bool bExists = g_pFullFileSystem->FileExists( cacheFileName, MaterialSystem()->GetForcedTextureLoadPathID() );
	if ( !bExists )
	{
		// unexpected failure, file should have existed and was pre-qualified
		// this texture cannot be async downloaded
		return false;
	}

	pName = cacheFileName;
	m_ResolvedFileName = ks::global_symbols().intern( cacheFileName );

	// send down a context that identifies the texture state
	// a texture can only have one outstanding async download operation in flight
	AsyncTextureContext_t *pContext = new AsyncTextureContext_t;
	pContext->m_pTexture = this;
	pContext->m_nInternalFlags = m_nInternalFlags;
	pContext->m_nDesiredTempDimensionLimit = m_nActualDimensionLimit;
	pContext->m_nActualDimensionLimit = m_nActualDimensionLimit;
	pContext->m_pVTFTexture = nullptr;

	// schedule the async using what should be the absolute path to the file
	FileAsyncRequest_t asyncRequest;
	asyncRequest.pszFilename = pName;
	asyncRequest.priority = -1;
	asyncRequest.flags = FSASYNC_FLAGS_ALLOCNOFREE;
	asyncRequest.pContext = (void *)pContext;
	asyncRequest.pfnCallback = IOAsyncCallbackTexture;
	g_pFullFileSystem->AsyncRead( asyncRequest, &m_hAsyncControl );

	return true;
}

bool ITexture::ScheduleExcludeAsyncDownload()
{
	if ( !( m_nInternalFlags & TEXTUREFLAGSINTERNAL_TEMPEXCLUDE_UPDATE ) )
	{
		// NOOOOO!!!!! This cannot be used for any textures except highly constrained temp excludes that have been properly qualified.
		// It cannot be re-purposed into pushing textures in.
		contract_assert( 0 );
		return false;
	}

	if ( m_hAsyncControl )
	{
		// already scheduled
		// this atomically marks when it can be rescheduled
		// the data delivery will adhere to the current desired exclude state (that may change before the data arrives multiple times)
		return false;
	}

	// want to use the prior resolved absolute filename, this causes an i/o penalty hitch once the first time the filesystem search path resolves
	// each additional operation avoids the SP penalty
	const char *pName;
	bool bResolved = false;
	bool bExcluding = false;
	if ( ( m_nInternalFlags & TEXTUREFLAGSINTERNAL_SHOULDEXCLUDE ) ||
		( ( m_nInternalFlags & TEXTUREFLAGSINTERNAL_SHOULDTEMPEXCLUDE ) && m_nDesiredTempDimensionLimit <= 0 ) )
	{
		bExcluding = true;
		if ( m_ExcludedResolvedFileName.data() )
		{
			pName = m_ExcludedResolvedFileName.data();
			bResolved = true;
		}
		else
		{
			// The replacement texture for an excluded resource is solid black.
			// The better thing would be to have unique 8x8 representations.
			// Can cheap out on this because a temp excluded resource (weapon) is not supposed to be rendering
			// for any more than a few frames before it's restored data appears.
			pName = "dev/dev_temp_exclude";
		}
	}
	else
	{
		if ( m_ResolvedFileName.data() )
		{
			pName = m_ResolvedFileName.data();
			bResolved = true;
		}
		else
		{
			pName = m_Name.data();
		}
	}

	char fullPath[MAX_PATH];
	char cacheFileName[MATERIAL_MAX_PATH];
	if ( !bResolved )
	{
		// resolve the relative texture filename to its absolute path
		bool bIsUNCName = ( pName[0] == '/' && pName[1] == '/' && pName[2] != '/' );
		if ( !bIsUNCName )
		{
			V_snprintf( cacheFileName, sizeof( cacheFileName ), ks::Concat( "materials/%s", TEXTURE_FNAME_EXTENSION ).c_str(), pName );
		}
		else
		{
			V_snprintf( cacheFileName, sizeof( cacheFileName ), ks::Concat( "%s", TEXTURE_FNAME_EXTENSION ).c_str(), pName );
		}

		// all 360 files are expected to be in zip, no need to search outside of zip
		g_pFullFileSystem->RelativePathToFullPath( cacheFileName, MaterialSystem()->GetForcedTextureLoadPathID(), fullPath, sizeof( fullPath ), ( false ? FILTER_CULLNONPACK : FILTER_NONE ) );
		bool bExists = V_IsAbsolutePath( fullPath );
		if ( !bExists )
		{
			// unexpected failure, file should have existed and was pre-qualified
			// this texture cannot be async downloaded
			return false;
		}

		pName = fullPath;
		if ( bExcluding )
		{
			m_ExcludedResolvedFileName = ks::global_symbols().intern( fullPath );
		}
		else
		{
			m_ResolvedFileName = ks::global_symbols().intern( fullPath );
		}
	}

	// send down a context that identifies the texture state
	// the latent async delivery will need to match the state that may have changed
	// a texture can only have one outstanding async download operation in flight
	// although the texture state may thrash, the actual i/o will not
	AsyncTextureContext_t *pContext = new AsyncTextureContext_t;
	pContext->m_pTexture = this;
	pContext->m_nInternalFlags = m_nInternalFlags;
	pContext->m_nDesiredTempDimensionLimit = m_nDesiredTempDimensionLimit;
	pContext->m_nActualDimensionLimit = m_nActualDimensionLimit;
	pContext->m_pVTFTexture = nullptr;

	// schedule the async using what should be the absolute path to the file
	FileAsyncRequest_t asyncRequest;
	asyncRequest.pszFilename = pName;
	asyncRequest.priority = -1;
	asyncRequest.flags = FSASYNC_FLAGS_ALLOCNOFREE;
	asyncRequest.pContext = (void *)pContext;
	asyncRequest.pfnCallback = IOAsyncCallbackTexture;
	g_pFullFileSystem->AsyncRead( asyncRequest, &m_hAsyncControl );

	return true;
}


//-----------------------------------------------------------------------------
// Note for async texture:
// -----------------------
//   The download is done is 2 parts:
//		* Generating the VTF
//		* Using VTF to create the shader api texture (effectively the corresponding d3d resource)
//   In order to reduce spikes on the main thread (cf CMaterialSystem::ServiceAsyncTextureLoads), the flMaxTimeMs
//   limit has been introduced =>  you can safely exit after generating the VTF and resume it at a later date
//-----------------------------------------------------------------------------
bool ITexture::FinishAsyncDownload( AsyncTextureContext_t *pContext, void *pData, int nNumReadBytes, bool bAbort, float flMaxTimeMs )
{
	if ( m_bReference )
		return true;
	// The temp exclusions/restores are expected/desgined to be serviced at the only safe interval at the end of the frame
	// and end of any current QMS jobs before QMS queues and start on it's next frame. Texture downloading is not thead safe
	// and does not need to be made so. Instead, while the texture access pattens are quiescent and stable, the download
	// (expected to be few in number) is deferred to this safe interval.
	contract_assert( ThreadInMainThread() );

	// For non-exclude async downloads, never abort
	if ( m_nFlags & TEXTUREFLAGS_ASYNC_DOWNLOAD )
	{
		bAbort = false;
	}

	// aborting just discards the data
	// whatever state the texture bits were in, they stay that way
	bool bDownloadCompleted = true;
	if ( !bAbort && g_pShaderAPI->CanDownloadTextures() )
	{
		// the delayed async nature of this download may have invalidated the original/expected state at the moment of queuing
		// prevent an update of the texture to the wrong state
		// the temp exclusion monitor is responsible for rescheduling
		if ( ( m_nFlags & TEXTUREFLAGS_ASYNC_DOWNLOAD ) || // general async download (non-exclude)
			( ( ( pContext->m_nInternalFlags & TEXTUREFLAGSINTERNAL_SHOULDTEMPEXCLUDE ) == ( m_nInternalFlags & TEXTUREFLAGSINTERNAL_SHOULDTEMPEXCLUDE ) ) &&
			  ( pContext->m_nDesiredTempDimensionLimit == m_nDesiredTempDimensionLimit ) ) )
		{
			// the download will put the texture in the expected state
			MaterialLock_t hLock = MaterialSystem()->Lock();
			if ( m_nFlags & TEXTUREFLAGS_ASYNC_DOWNLOAD )
			{
				bDownloadCompleted = DownloadAsyncTexture( pContext, pData, nNumReadBytes, flMaxTimeMs );
			}
			else
			{
				DownloadTexture( nullptr, pData, nNumReadBytes );
			}
			MaterialSystem()->Unlock( hLock );
		}
		else
		{
			// the texture wants to be in a different state than this download can achieve
			bool bDesiredTempExclude = ( m_nInternalFlags & TEXTUREFLAGSINTERNAL_SHOULDTEMPEXCLUDE ) != 0;
			bool bActualTempExclude = ( m_nInternalFlags & TEXTUREFLAGSINTERNAL_TEMPEXCLUDED ) != 0;
			if ( bDesiredTempExclude == bActualTempExclude && m_nDesiredTempDimensionLimit == m_nActualDimensionLimit )
			{
				// the current desired temp exclude state now matches the actual
				// the discarded download does not need to happen
				m_nInternalFlags &= ~TEXTUREFLAGSINTERNAL_TEMPEXCLUDE_UPDATE;
			}
		}
	}

	if ( bDownloadCompleted )
	{
		// ownership of the data is expected to have been handed off
		g_pFullFileSystem->FreeOptimalReadBuffer( pData );
		g_pFullFileSystem->AsyncRelease( m_hAsyncControl );
		// texture can be rescheduled
		m_hAsyncControl = nullptr;

		delete pContext;

		if (m_nFlags & TEXTUREFLAGS_ASYNC_DOWNLOAD)
		{
			m_nInternalFlags |= TEXTUREFLAGSINTERNAL_ASYNC_DONE; // signal we're done
			m_nFlags &= ~TEXTUREFLAGS_ASYNC_DOWNLOAD; // no longer want this flag
		}
	}

	return bDownloadCompleted;
}


//////////////////////////////////////////////////////////////////////////
//
// Saving all the texture LOD modifications to content
//
//////////////////////////////////////////////////////////////////////////




bool CTextureImpl_GetTextureInformation( char const *szTextureName, MaterialTextureInfo_t &info )
{

	return false;

}
