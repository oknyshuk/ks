#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

import std;
import ks.core.basetypes;
import ks.core.types;
import ks.core.vprof;
import ks.math.vector;
import ks.platform;
#include "bitmap/imageformat.h" // ImageFormat defn.
#include "materialsystem/imaterialsystem.h"

class IVTFTexture;
class ITexture;
class IFileList;
struct FSAsyncControl_t__;
using FSAsyncControl_t = FSAsyncControl_t__ *;
typedef void *FileHandle_t;

enum RenderTargetType_t
{
	NO_RENDER_TARGET = 0,
	// GR - using shared depth buffer
	RENDER_TARGET = 1,
	// GR - using own depth buffer
	RENDER_TARGET_WITH_DEPTH = 2,
	// GR - no depth buffer
	RENDER_TARGET_NO_DEPTH = 3,
	// only cares about depth buffer
	RENDER_TARGET_ONLY_DEPTH = 4,
};


struct AsyncTextureContext_t
{
	ITexture		*m_pTexture;

	// snapshot at the point of async start
	// used to resolve disparity at moment of latent async arrival
	unsigned int	m_nInternalFlags;
	int				m_nDesiredTempDimensionLimit;
	int				m_nActualDimensionLimit;

	// Keeps track of the VTF texture in case the shader api texture gets
	// created the next frame. Generating the texture from the file can 
	// then be split in multiple parts across frames.
	IVTFTexture		*m_pVTFTexture;
};

//-----------------------------------------------------------------------------
// This will get called on procedural textures to re-fill the textures
// with the appropriate bit pattern. Calling Download() will also
// cause this interface to be called. It will also be called upon
// mode switch, or on other occasions where the bits are discarded.
//-----------------------------------------------------------------------------
class ITextureRegenerator
{
public:
	// Wraps a regenerator object that outlives the texture it is set on (a member or a static).
	// It provides
	//	void RegenerateTextureBits( ITexture *pTexture, IVTFTexture *pVTFTexture, Rect_t *pRect );
	// which is called when the texture bits need to be regenerated.  Use the VTFTexture interface,
	// which has been set up with the appropriate texture size + format.  The rect specifies which
	// part of the texture needs to be updated; you can choose to update all of the bits if you prefer.
	// A Release() of the object, if it has one, is called when the texture lets go of the regenerator.
	template < class T >
		requires ( !std::is_same_v< std::remove_cvref_t< T >, ITextureRegenerator > )
	explicit ITextureRegenerator( T &regenerator )
		: m_Regenerate( [&regenerator]( ITexture *pTexture, IVTFTexture *pVTFTexture, Rect_t *pRect ) { regenerator.RegenerateTextureBits( pTexture, pVTFTexture, pRect ); } )
	{
		if constexpr ( requires { regenerator.Release(); } )
			m_Release = [&regenerator] { regenerator.Release(); };
	}

	// A regenerator that owns the object it calls; Release() destroys both.
	template < class T >
	static ITextureRegenerator *Owned( T regenerator )
	{
		auto *pRegen = new ITextureRegenerator( std::move( regenerator ), OwnedTag{} );
		pRegen->m_bOwned = true;
		return pRegen;
	}

	ITextureRegenerator( const ITextureRegenerator & ) = delete;
	ITextureRegenerator &operator=( const ITextureRegenerator & ) = delete;

	void RegenerateTextureBits( ITexture *pTexture, IVTFTexture *pVTFTexture, Rect_t *pRect ) { m_Regenerate( pTexture, pVTFTexture, pRect ); }

	// This will be called when the regenerator needs to be deleted
	// which will happen when the texture is destroyed
	void Release()
	{
		if ( m_bOwned )
			delete this;
		else if ( m_Release )
			m_Release();
	}

private:
	struct OwnedTag {};
	template < class T >
	ITextureRegenerator( T &&regenerator, OwnedTag )
		: m_Regenerate( [r = std::forward< T >( regenerator )]( ITexture *pTexture, IVTFTexture *pVTFTexture, Rect_t *pRect ) mutable { r.RegenerateTextureBits( pTexture, pVTFTexture, pRect ); } )
	{
	}

	std::move_only_function< void( ITexture *, IVTFTexture *, Rect_t * ) > m_Regenerate;
	std::move_only_function< void() > m_Release;
	bool m_bOwned = false;
};

class ITexture
{
public:
	// Creates a new texture
	static ITexture *CreateFileTexture( const char *pFileName, const char *pTextureGroupName );
	static ITexture *CreateProceduralTexture( const char *pTextureName, const char *pTextureGroupName,
		int w, int h, int d, ImageFormat fmt, int nFlags );
	static ITexture *CreateRenderTarget(
		const char *pRTName, // NULL for an auto-generated name.
		int w, int h, RenderTargetSizeMode_t sizeMode, ImageFormat fmt, RenderTargetType_t type,
		unsigned int textureFlags, unsigned int renderTargetFlags, bool bMultipleTargets );
	// Rebuild an exisiting render target in place.
	static void ChangeRenderTarget( ITexture *pTexture, int w, int h, RenderTargetSizeMode_t sizeMode,
		ImageFormat fmt, RenderTargetType_t type, unsigned int textureFlags, unsigned int renderTargetFlags );
	static ITexture *CreateReferenceTextureFromHandle( const char *pTextureName, const char *pTextureGroupName,
		ShaderAPITextureHandle_t hTexture );

	ITexture();
	~ITexture();
	ITexture( const ITexture & ) = delete;
	ITexture &operator=( const ITexture & ) = delete;

	const char *GetName( void ) const;
	const char *GetTextureGroupName( void ) const;

	// Stats about the texture itself
	ImageFormat GetImageFormat() const;
	int GetMappingWidth() const;
	int GetMappingHeight() const;
	int GetActualWidth() const;
	int GetActualHeight() const;
	int GetNumAnimationFrames() const;
	bool IsTranslucent() const;
	void GetReflectivity( Vector& reflectivity );

	// Reference counting
	void IncrementReferenceCount( );
	void DecrementReferenceCount( );
	int GetReferenceCount() const;
	void AddRef() { IncrementReferenceCount(); }
	void Release() { DecrementReferenceCount(); }

	// Used to modify the texture bits (procedural textures only)
	void SetTextureRegenerator( ITextureRegenerator *pTextureRegen, bool releaseExisting = true );

	// Little helper polling methods
	bool IsNormalMap( ) const;
	bool IsCubeMap( void ) const;
	bool IsRenderTarget( ) const;
	bool IsTempRenderTarget( void ) const;
	bool IsProcedural() const;
	bool IsMipmapped() const;
	bool IsError() const;
	bool IsDefaultPool() const;

	// For volume textures
	bool IsVolumeTexture() const;
	int GetMappingDepth() const;
	int GetActualDepth() const;

	// Various ways of initializing the texture
	void InitFileTexture( const char *pTextureFile, const char *pTextureGroupName );
	void InitProceduralTexture( const char *pTextureName, const char *pTextureGroupName, int w, int h, int d, ImageFormat fmt, int nFlags );

	// Releases the texture's hw memory
	void ReleaseMemory();

	void OnRestore();

	// Sets the filtering modes on the texture we're modifying
	void SetFilteringAndClampingMode();
	void Download( Rect_t *pRect = nullptr, int nAdditionalCreationFlags = 0 );

	// Loads up information about the texture 
	void Precache();

	// FIXME: Bogus methods... can we please delete these?
	void GetLowResColorSample( float s, float t, float *color ) const;

	// Gets texture resource data of the specified type.
	// Params:
	//		eDataType		type of resource to retrieve.
	//		pnumBytes		on return is the number of bytes available in the read-only data buffer or is undefined
	// Returns:
	//		pointer to the resource data, or NULL. Note that the data from this pointer can disappear when
	// the texture goes away - you want to copy this data!
	void *GetResourceData( uint32 eDataType, std::size_t *pNumBytes ) const;

	int GetApproximateVidMemBytes( void ) const;

	// Stretch blit the framebuffer into this texture.
	void CopyFrameBufferToMe( int nRenderTargetID = 0, Rect_t *pSrcRect = nullptr, Rect_t *pDstRect = nullptr );
	void CopyMeToFrameBuffer( int nRenderTargetID = 0, Rect_t *pSrcRect = nullptr, Rect_t *pDstRect = nullptr );

	ITexture *GetEmbeddedTexture( int nIndex );

	// Get the shaderapi texture handle associated w/ a particular frame
	ShaderAPITextureHandle_t GetTextureHandle( int nFrame, int nChannel = 0 );

	// Sets the texture as the render target
	void Bind( Sampler_t sampler, TextureBindFlags_t nBindFlags );
	void Bind( Sampler_t sampler1, TextureBindFlags_t nBindFlags, int nFrame, Sampler_t sampler2 = SHADER_SAMPLER_INVALID );
	void BindVertexTexture( VertexTextureSampler_t stage, int nFrame = 0 );

	// Set this texture as a render target	
	bool SetRenderTarget( int nRenderTargetID );

	// Set this texture as a render target (optionally set depth texture as depth buffer as well)
	bool SetRenderTarget( int nRenderTargetID, ITexture *pDepthTexture);

	void MarkAsPreloaded( bool bSet );
	bool IsPreloaded() const;

	void MarkAsExcluded( bool bSet, int nDimensionsLimit, bool bMarkAsTrumpedExclude = false );
	bool UpdateExcludedState();

	// Retrieve the vtf flags mask
	unsigned int GetFlags( void ) const;

	void ForceLODOverride( int iNumLodsOverrideUpOrDown );
	void ForceExcludeOverride( int iExcludeOverride );

	// Sub-targets of a multiple render target (to support recursive water in portal); empty otherwise
	void AddDownsizedSubTarget( const char *pName, int iDownsizePow2, MaterialRenderTargetDepth_t depth );
	void SetActiveSubTarget( const char *pName );

	void GetFilename( char *pOut, int maxLen ) const;
	void ReloadFilesInList( IFileList *pFilesToReload );

	bool MarkAsTempExcluded( bool bSet, int nExcludedDimensionLimit );

	bool IsTempExcluded() const;
	bool CanBeTempExcluded() const;

	bool FinishAsyncDownload( AsyncTextureContext_t *pContext, void *pData, int nNumReadBytes, bool bAbort, float flMaxTimeMs );

	bool IsForceExcluded() const;
	bool ClearForceExclusion();

	bool IsAsyncDone() const;

protected:
	bool IsDepthTextureFormat( ImageFormat fmt );
	void ReconstructTexture( void *pSourceData = nullptr, int nSourceDataSize = 0 );
	void ReconstructPartialTexture( const Rect_t *pRect );
	bool HasBeenAllocated() const;
	void WriteDataToShaderAPITexture( int nFrameCount, int nFaceCount, int nFirstFace, int nMipCount, IVTFTexture *pVTFTexture, ImageFormat fmt );

	// Initializes/shuts down the texture
	void Init( int w, int h, int d, ImageFormat fmt, int iFlags, int iFrameCount );
	void Shutdown();

	// Sets the texture name
	void SetName( const char* pName );

	// Assigns/releases texture IDs for our animation frames
	void AllocateTextureHandles();
	void ReleaseTextureHandles();

	// Calculates info about whether we can make the texture smaller and by how much
	// Returns the number of skipped mip levels
	int ComputeActualSize( bool bIgnorePicmip = false, IVTFTexture *pVTFTexture = nullptr );

	// Computes the actual format of the texture given a desired src format
	ImageFormat ComputeActualFormat( ImageFormat srcFormat );

	// Compute the actual mip count based on the actual size
	int ComputeActualMipCount( ) const;

	// Creates/releases the shader api texture
	bool AllocateShaderAPITextures();
	void FreeShaderAPITextures();
	bool AllocateFrameTextures();

	// Download bits
	void DownloadTexture( Rect_t *pRect, void *pSourceData = nullptr, int nSourceDataSize = 0 );
	bool DownloadAsyncTexture( AsyncTextureContext_t *pContext, void *pSourceData, int nSourceDataSize, float flMaxTimeMs );
	void ReconstructTextureBits( Rect_t *pRect );

	// Gets us modifying a particular frame of our texture
	void Modify( int iFrame );

	// Sets the texture clamping state on the currently modified frame
	void SetWrapState( );

	// Sets the texture filtering state on the currently modified frame
	void SetFilterState();

	// Loads the texture bits from a file. Optionally provides absolute path
	IVTFTexture *LoadTexttureBitsFromFileOrData( void *pSourceData, int nSourceDataSize, char **pResolvedFilename );
	IVTFTexture *LoadTextureBitsFromFile( char *pCacheFileName, char **pResolvedFilename );
	IVTFTexture *LoadTextureBitsFromData( char *pCacheFileName, void *pSourceData, int nSourceDataSize );
	IVTFTexture *HandleFileLoadFailedTexture( IVTFTexture *pVTFTexture );

	// Generates the procedural bits
	IVTFTexture *ReconstructProceduralBits( );
	IVTFTexture *ReconstructPartialProceduralBits( const Rect_t *pRect, Rect_t *pActualRect );

	// Sets up debugging texture bits, if appropriate
	bool SetupDebuggingTextures( IVTFTexture *pTexture );

	// Generate a texture that shows the various mip levels
	void GenerateShowMipLevelsTextures( IVTFTexture *pTexture );

	// Generate a RGBA 128 128 128 255 gray texture
	void GenerateGrayTexture( IVTFTexture *pTexture );

	void Cleanup( void );

	// Converts a source image read from disk into its actual format
	bool ConvertToActualFormat( IVTFTexture *pTexture );

	// Builds the low-res image from the texture 
	void LoadLowResTexture( IVTFTexture *pTexture );
	void CopyLowResImageToTexture( IVTFTexture *pTexture );
	
	void GetDownloadFaceCount( int &nFirstFace, int &nFaceCount );
	void ComputeMipLevelSubRect( const Rect_t* pSrcRect, int nMipLevel, Rect_t *pSubRect );

	IVTFTexture *GetScratchVTFTexture();
	IVTFTexture *GetScratchVTFAsyncTexture();

	int GetOptimalReadBuffer( FileHandle_t hFile, int nFileSize, std::span< std::byte > &optimalBuffer );
	void FreeOptimalReadBuffer( int nMaxSize );

	void ApplyRenderTargetSizeMode( int &width, int &height, ImageFormat fmt );
	int ActiveSubTargetDownSize() const;

public:
	bool IsMultiRenderTarget( void ) { return m_bMultiTarget; }
	// A reference texture wraps a shader api texture handle it doesn't own (lightmap pages)
	void InitFromHandle( const char *pTextureName, const char *pTextureGroupName, ShaderAPITextureHandle_t hTexture );
protected:

	void LoadResourceData( IVTFTexture *pTexture );
	void FreeResourceData();

protected:
#ifdef _DEBUG
	char *m_pDebugName;
#endif

	// Reflectivity vector
	Vector m_vecReflectivity;

	// Views into ks::global_symbols(): SwapContents memcpys whole textures. Resolved names are null until set.
	std::string_view m_Name = "";

	std::string_view m_ExcludedResolvedFileName;
	std::string_view m_ResolvedFileName;
	FSAsyncControl_t m_hAsyncControl;

	// What texture group this texture is in (winds up setting counters based on the group name,
	// then the budget panel views the counters).
	std::string_view m_TextureGroupName = "";

	unsigned int m_nFlags;
	unsigned int m_nInternalFlags;

	std::atomic<int> m_nRefCount;

	// This is the *desired* image format, which may or may not represent reality
	ImageFormat m_ImageFormat;

	// mappingWidth/Height and actualWidth/Height only differ 
	// if g_config.skipMipLevels != 0, or if the card has a hard limit
	// on the maximum texture size
	// This is the iWidth/iHeight for the data that m_pImageData points to.
	unsigned short m_nMappingWidth;
	unsigned short m_nMappingHeight;
	unsigned short m_nMappingDepth;

	// This is the iWidth/iHeight for whatever is downloaded to the card.
	unsigned short m_nActualWidth;		// needed for procedural
	unsigned short m_nActualHeight;		// needed for procedural
	unsigned short m_nActualDepth;

	unsigned short m_nActualMipCount;	// Mip count when it's actually used
	unsigned short m_nFrameCount;

	unsigned short m_nOriginalRTWidth;	// The values they initially specified. We generated a different width
	unsigned short m_nOriginalRTHeight;	// and height based on screen size and the flags they specify.

	unsigned char m_LowResImageWidth;
	unsigned char m_LowResImageHeight;

	short m_nDesiredDimensionLimit;			// part of texture exclusion
	short m_nDesiredTempDimensionLimit;
	short m_nActualDimensionLimit;			// value not necessarily accurate, but mismatch denotes dirty state
	unsigned short m_nMipSkipCount;

	// The set of texture ids for each animation frame
	ShaderAPITextureHandle_t *m_pTextureHandles;

	// a temporary copy of the texture handles used to support the temporary exclude feature
	ShaderAPITextureHandle_t *m_pTempTextureHandles;

	// lowresimage info - used for getting color data from a texture
	// without having a huge system mem overhead.
	// FIXME: We should keep this in compressed form. .is currently decompressed at load time.
	unsigned char *m_pLowResImage;

	ITextureRegenerator *m_pTextureRegenerator;

	// Used to help decide whether or not to recreate the render target if AA changes.
	RenderTargetType_t m_nOriginalRenderTargetType;
	RenderTargetSizeMode_t m_RenderTargetSizeMode;

	// Fixed-size allocator
//	DECLARE_FIXEDSIZE_ALLOCATOR( CTexture );
public:
	void InitRenderTarget( const char *pRTName, int w, int h, RenderTargetSizeMode_t sizeMode, 
		ImageFormat fmt, RenderTargetType_t type, unsigned int textureFlags,
		unsigned int renderTargetFlags );
	
	void DeleteIfUnreferenced();


	void SwapContents( ITexture *pOther );

protected:
	// private data, generally from VTF resource extensions
	struct DataChunk
	{
		void Allocate( unsigned int numBytes ) 
		{
			m_pvData = new unsigned char[ numBytes ];
			m_numBytes = numBytes;
		}
		void Deallocate() const { delete [] m_pvData; }
		
		unsigned int m_eType;
		unsigned int m_numBytes;
		unsigned char *m_pvData;
	};
	std::vector< DataChunk > m_arrDataChunks;

	struct SubTarget_t
	{
		std::string name;
		int iDownSizePow2;
		ShaderAPITextureHandle_t handle;
		ShaderAPITextureHandle_t depthHandle;
		bool bHasSeparateDepth;
	};
	std::vector< SubTarget_t > m_Targets;
	int m_nActiveTarget = -1;
	int m_nQueuedActiveTarget = -1;
	bool m_bMultiTarget = false;

	bool m_bReference = false;
	ShaderAPITextureHandle_t m_hReferenceHandle{}; // INVALID_SHADERAPI_TEXTURE_HANDLE

private:
	bool ScheduleExcludeAsyncDownload();
	bool ScheduleAsyncDownload();
};


inline bool IsErrorTexture( ITexture *pTex )
{
	return !pTex || pTex->IsError();
}
