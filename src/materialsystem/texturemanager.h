#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

#include "itextureinternal.h"
import std;
import ks.tier1.map_ops;
class ITexture;
class IVTFTexture;
class CSolidTexture;

enum
{
	COLOR_CORRECTION_MAX_TEXTURES = 4,
	COLOR_CORRECTION_TEXTURE_SIZE = 32
};



//-----------------------------------------------------------------------------
// Texture manager interface
//-----------------------------------------------------------------------------
class ITextureManager
{
public:
	ITextureManager();
	ITextureManager( const ITextureManager & ) = delete;
	ITextureManager &operator=( const ITextureManager & ) = delete;

	// Initialization + shutdown
	void Init( int nFlags );
	void Shutdown();

	// Allocate, free standard render target textures
	void AllocateStandardRenderTargets( );
	void FreeStandardRenderTargets();

	//Some render targets are managed by code outside of the materialsystem but are used by the materialsystem all the time.
	void CacheExternalStandardRenderTargets();

	// Creates a procedural texture
	// NOTE: Passing in NULL as a texture name will cause it to not
	// be able to be looked up by name using FindOrLoadTexture.
	// NOTE: Using compressed textures is not allowed; also 
	// Also, you may not get a texture with the requested size or format;
	// you'll get something close though.
	ITexture *CreateProceduralTexture( 
		const char			*pTextureName, 
		const char			*pTextureGroupName,
		int					w,
		int					h, 
		int					d,
		ImageFormat			fmt,
		int					nFlags );

	// Creates a texture which is a render target
	ITexture *CreateRenderTargetTexture( 
		const char				*pRTName,	// NULL for auto-generated name
		int						w, 
		int						h, 
		RenderTargetSizeMode_t	sizeMode, 
		ImageFormat				fmt, 
		RenderTargetType_t		type, 
		unsigned int			textureFlags,
		unsigned int			renderTargetFlags,
		bool					bMultipleTargets );

	// Loads a texture from disk
	ITexture *FindOrLoadTexture( const char *pTextureName, const char *pTextureGroupName, int nAdditionalCreationFlags = 0 );

	// Call this to reset the filtering state
	void ResetTextureFilteringState();

	// Reload all textures
	void ReloadTextures( void );

	// These two are used when we lose our video memory due to a mode switch etc
	void ReleaseTextures( bool bReleaseManaged = true );
	void RestoreRenderTargets( void );
	void RestoreNonRenderTargetTextures( void );

	// delete any texture that has a refcount <= 0
	void RemoveUnusedTextures( void );
	void DebugPrintUsedTextures( void );

	// Request a texture ID
	int	RequestNextTextureID();

	// Get at a couple standard textures
	ITexture *ErrorTexture();
	ITexture *NormalizationCubemap();
	ITexture *SignedNormalizationCubemap();
	ITexture *ColorCorrectionTexture( int index );
	ITexture *ShadowNoise2D();
	ITexture *SSAONoise2D();	
	ITexture *IdentityLightWarp();
	ITexture *FullFrameDepthTexture();
	ITexture *StereoParamTexture(); 

	// Generates an error texture pattern
	void GenerateErrorTexture( ITexture *pTexture, IVTFTexture *pVTFTexture );

	// Updates the color correction state
	void SetColorCorrectionTexture( int i, ITexture *pTexture );

	void ForceAllTexturesIntoHardware( void );

	bool IsTextureLoaded( const char *pTextureName );
	
	bool GetTextureInformation( char const *szTextureName, MaterialTextureInfo_t &info );

	void RemoveTexture( ITexture *pTexture );

	void AddTextureAlias( const char *pAlias, const char *pRealName );
	void RemoveTextureAlias( const char *pAlias );

	void SetExcludedTextures( const char *pScriptName, bool bUsingWeaponModelCache );
	void UpdateExcludedTextures( void );
	void ClearForceExcludes( void );

	//Releases texture memory bits for temporary render targets, does NOT destroy the CTexture entirely
	void ReleaseTempRenderTargetBits( void );

	// See CL_HandlePureServerWhitelist for a description of the pure server stuff.
	void ReloadFilesInList( IFileList *pFilesToReload );

protected:
	ITexture *FindTexture( const char *textureName );
	ITexture *LoadTexture( const char *textureName, const char *pTextureGroupName, int nAdditionalCreationFlags = 0 );

	// Restores a single texture
	void RestoreTexture( ITexture* pTex );

	// Names may repeat (procedural textures); every texture must stay tracked.
	std::multimap< std::string, ITexture *, ks::iless > m_TextureList;
	ks::idict< std::string > m_TextureAliases;
	ks::idict< int > m_TextureExcludes;	

	bool m_bUsingWeaponModelCache;

	int m_iNextTexID;
	int m_nFlags;

	ITexture *m_pErrorTexture;
	ITexture *m_pBlackTexture;
	ITexture *m_pWhiteTexture;
	ITexture *m_pGreyTexture;
	ITexture *m_pGreyAlphaZeroTexture;
	ITexture *m_pNormalizationCubemap;
	ITexture *m_pFullScreenTexture;
	ITexture *m_pSignedNormalizationCubemap;
	ITexture *m_pShadowNoise2D;
	ITexture *m_pSSAONoise2D;
	ITexture *m_pIdentityLightWarp;
	ITexture *m_pColorCorrectionTextures[ COLOR_CORRECTION_MAX_TEXTURES ];
	ITexture *m_pFullScreenDepthTexture;
	ITexture *m_pStereoParamTexture;

	// Used to generate various error texture patterns when necessary
	CSolidTexture *m_pErrorRegen;

private:
	bool ParseTextureExcludeScript( const char *pScriptName );
};


//-----------------------------------------------------------------------------
// Singleton instance
//-----------------------------------------------------------------------------
inline ITextureManager *TextureManager()
{
	extern ITextureManager *g_pTextureManager;
	return g_pTextureManager;
}
