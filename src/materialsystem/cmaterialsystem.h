#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 2005 Valve Corporation

import ks.core.basetypes;
import ks.core.platform;
import ks.core.threadtools;
import ks.core.tslist;
import ks.core.types;
import ks.core.wchartypes;
import ks.math.vector4d;
import ks.platform;
import ks.tier1.convar;
import ks.tier1.iappsystem;
import ks.tier1.iconvar;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import ks.tier1.keyvalues;
import ks.vstdlib.jobthread;
import std;

#include "materialsystem_global.h"
#include "materialsystem/imaterialsystem.h"
#include "materialsystem/ishaderapi.h"
#include "imaterialinternal.h"
#include "imaterialsysteminternal.h"
#include "shaderapi/ishaderutil.h"
#include "materialsystem/deformations.h"

#include "cmaterialdict.h"
#include "cmatlightmaps.h"
#include "cmatpaintmaps.h"
#include "cmatrendercontext.h"
#include "cmatrendercontext.h"
#include "materialsystem_global.h"
#include "custom_material.h"
#include "composite_texture.h"

//-----------------------------------------------------------------------------

class CJob;
struct DeferredUpdateLightmapInfo_t;

// typedefs to allow use of delegation macros
typedef int LightmapOffset_t[2];

//-----------------------------------------------------------------------------

extern std::recursive_mutex g_MatSysMutex;

enum AsyncTextureLoadError_t
{
	ASYNCTEXTURE_LOADERROR_NONE     = 0,
	ASYNCTEXTURE_LOADERROR_FILEOPEN = -1,
	ASYNCTEXTRUE_LOADERROR_READING  = -2,
};

struct AsyncTextureLoad_t
{
	AsyncTextureContext_t		*m_pContext;
	void						*m_pData;
	int							m_nNumReadBytes;
	AsyncTextureLoadError_t		m_LoadError;
};

//-----------------------------------------------------------------------------
// The material system implementation
//-----------------------------------------------------------------------------

class CMaterialSystem final : public IMaterialSystem
{
public:
	using IMaterialSystem::ReloadTextures;
	using IMaterialSystem::ReloadMaterials;
	using IMaterialSystem::DebugPrintUsedMaterials;
	using IMaterialSystem::DebugPrintUsedTextures;

	CMaterialSystem();
	~CMaterialSystem();

	//---------------------------------------------------------
	// Initialization and shutdown
	//---------------------------------------------------------

	//
	// App system
	//


	// Call this to set an explicit shader version to use 
	// Must be called before Init().

	// Must be called before Init(), if you're going to call it at all...


private:
	// Method to get at interfaces supported by the SHADDERAPI

	// Initializes the color correction terms
	void									InitColorCorrection();

	// force the thread mode to single threaded, synchronizes with render thread if running
	void									ForceSingleThreaded();

	void									ThreadRelease( void );	// Tell QMS to release GL
	void									ThreadAcquire( void );	// Tell QMS to acquire GL

public:

	//---------------------------------------------------------
	// Component accessors
	//---------------------------------------------------------
	const CMatLightmaps *					GetLightmaps() const		{ return &m_Lightmaps; }
	CMatLightmaps *							GetLightmaps()				{ return &m_Lightmaps; }

	const CMatPaintmaps *							GetPaintmaps( void ) const	{ return &m_Paintmaps; }
	CMatPaintmaps *							GetPaintmaps( void ) { return &m_Paintmaps; }


	const IMatRenderContext *		GetRenderContextInternal() const	{ IMatRenderContext *pRenderContext = m_pRenderContext; return ( pRenderContext ) ? pRenderContext : &m_HardwareRenderContext; }
	IMatRenderContext *				GetRenderContextInternal()			{ IMatRenderContext *pRenderContext = m_pRenderContext; return ( pRenderContext ) ? pRenderContext : &m_HardwareRenderContext; }

	const CMaterialDict *					GetMaterialDict() const		{ return &m_MaterialDict; }
	CMaterialDict *							GetMaterialDict()			{ return &m_MaterialDict; }


public:
	//---------------------------------------------------------
	// Config management
	//---------------------------------------------------------

	// IMaterialSystem

	// Get the current config for this video card (as last set by control panel or the default if not)

	// Gets *recommended* configuration information associated with the display card and dxsupport.


private:
	//---------------------------------

	// This is called when the config changes
	void									GenerateConfigFromConfigKeyValues( MaterialSystem_Config_t *pConfig, bool bOverwriteCommandLineValues );

	// Read/write config into convars
	void									ReadConfigFromConVars( MaterialSystem_Config_t *pConfig );
	void									WriteConfigIntoConVars( const MaterialSystem_Config_t &config );

public:
	// -----------------------------------------------------------
	// Device methods
	// -----------------------------------------------------------

	// Returns the mode info for the current display device

	// Reports support for a given MSAA mode

	// Reports support for a given CSAA mode


	bool									UsesSRGBCorrectBlending() const;

	// Shadow depth bias factors
	void									SetShadowDepthBiasFactors( float fShadowSlopeScaleDepthBias, float fShadowDepthBias );

	void									FlipCulling( bool bFlipCulling );


	// Use this to spew information about the 3D layer 



	void PushDeformation( DeformationBase_t const * a1 )	{ (g_pShaderAPI)->PushDeformation( a1 ); };

	void PopDeformation()	{ (g_pShaderAPI)->PopDeformation(); };

	int GetNumActiveDeformations()	const { return (g_pShaderAPI)->GetNumActiveDeformations(); };

	// -----------------------------------------------------------
	// Window methods
	// -----------------------------------------------------------
	// Creates/ destroys a child window

	// Sets the view

	// -----------------------------------------------------------
	// Control flow
	// -----------------------------------------------------------

	// Flushes managed textures from the texture cacher


	// Recomputes a state snapshot
	void									RecomputeAllStateSnapshots();


	// -----------------------------------------------------------
	// Device loss/restore
	// -----------------------------------------------------------
	// Installs a function to be called when we need to release vertex buffers

	// Installs a function to be called when we need to restore vertex buffers

	// Called by the shader API when it's just about to lose video memory

	// Installs a function to be called when we need to delete objects at the end of the render frame

	// Gets called when the level is shuts down, will call the registered callback
	// Installs a function to be called when the level is shuts down

	// Installs a function to be called when we need to perform operation before next rendering context is started


	// Release temporary HW memory...

	// For dealing with device lost in cases where SwapBuffers isn't called all the time (Hammer)


	// -----------------------------------------------------------
	// Shaders
	// -----------------------------------------------------------

	// -----------------------------------------------------------
	// Material proxies
	// -----------------------------------------------------------


	// -----------------------------------------------------------
	// Refresh the spinner on load screens
	// -----------------------------------------------------------


	// -----------------------------------------------------------
	// Editor mode
	// -----------------------------------------------------------

	// Used to enable editor materials. Must be called before Init.


	// Can we use editor materials?



	//---------------------------------------------------------
	// Image formats
	//---------------------------------------------------------
	



	//---------------------------------------------------------
	// Debug support
	//---------------------------------------------------------
	void									CreateDebugMaterials();
	void									CleanUpDebugMaterials();
	void									CleanUpErrorMaterial();




	//---------------------------------------------------------
	// Misc features
	//---------------------------------------------------------

	//returns whether fast clipping is being used or not - needed to be exposed for better per-object clip behavior



	//---------------------------------------------------------
	// Standard material and textures
	//---------------------------------------------------------
	void									AllocateStandardTextures();
	void									ReleaseStandardTextures();

	IMaterial *						GetDrawFlatMaterial()									{ return m_pDrawFlatMaterial; }
	IMaterial *						GetBufferClearObeyStencil( int i )						{ return m_pBufferClearObeyStencil[i]; }
	IMaterial *						GetReloadZcullMaterial()								{ return m_pReloadZcullMaterial; }
	IMaterial *						GetRenderTargetBlitMaterial()							{ return m_pRenderTargetBlitMaterial; }

	ShaderAPITextureHandle_t				GetFullbrightLightmapTextureHandle() const				{ return m_FullbrightLightmapTextureHandle; }
	ShaderAPITextureHandle_t				GetFullbrightBumpedLightmapTextureHandle() const		{ return m_FullbrightBumpedLightmapTextureHandle; }
	ShaderAPITextureHandle_t				GetBlackTextureHandle() const							{ return m_BlackTextureHandle; }
	ShaderAPITextureHandle_t				GetBlackAlphaZeroTextureHandle() const					{ return m_BlackAlphaZeroTextureHandle; }
	ShaderAPITextureHandle_t				GetFlatNormalTextureHandle() const						{ return m_FlatNormalTextureHandle; }
	ShaderAPITextureHandle_t				GetFlatSSBumpTextureHandle() const						{ return m_FlatSSBumpTextureHandle; }
	ShaderAPITextureHandle_t				GetGreyTextureHandle() const							{ return m_GreyTextureHandle; }
	ShaderAPITextureHandle_t				GetGreyAlphaZeroTextureHandle() const					{ return m_GreyAlphaZeroTextureHandle; }
	ShaderAPITextureHandle_t				GetWhiteTextureHandle() const							{ return m_WhiteTextureHandle; }
	ShaderAPITextureHandle_t				GetLinearToGammaTableTextureHandle() const				{ return m_LinearToGammaTableTextureHandle; }
	ShaderAPITextureHandle_t				GetLinearToGammaIdentityTableTextureHandle() const		{ return m_LinearToGammaIdentityTableTextureHandle; }
	ShaderAPITextureHandle_t				GetMaxDepthTextureHandle() const						{ return m_MaxDepthTextureHandle; }

	//---------------------------------------------------------
	// Material and texture management
	//---------------------------------------------------------

	// Create new materials


	//---------------------------------

	IMaterial * GetMaterialInternal( MaterialHandle_t a1 )	const { return (&m_MaterialDict)->GetMaterialInternal( a1 ); };

	//---------------------------------





	// Creates a procedural texture



	//
	// Render targets
	//

	


	// Creates a texture for use as a render target






	// -----------------------------------------------------------
	


	// -----------------------------------------------------------
	// Lightmaps delegates
	// -----------------------------------------------------------





	// -----------------------------------------------------------
	// Paint map delegates
	// -----------------------------------------------------------

	// -----------------------------------------------------------
	// Stereo
	// -----------------------------------------------------------

	bool m_bStereoBoolsInitialized;
	bool m_bIsStereoSupported;
	bool m_bIsStereoActiveThisFrame;

	// -----------------------------------------------------------
	// Render context delegates
	// -----------------------------------------------------------

	// IMaterialSystem





	MorphFormat_t GetBoundMorphFormat()	{ return (&m_HardwareRenderContext)->GetBoundMorphFormat(); };




	// Get stats on GPU memory usage

	bool									IsLevelLoadingComplete() const;

	void									OnAsyncTextureDataComplete( AsyncTextureContext_t *pContext, void *pData, int nNumReadBytes, AsyncTextureLoadError_t loadError );

	// -----------------------------------------------------------
private:
	void DebugPrintUsedMaterials( const CCommand &args );
	CConCommandMemberAccessor< CMaterialSystem > m_DebugPrintUsedMaterials_register{ this, "mat_showmaterials", &CMaterialSystem::DebugPrintUsedMaterials, "Show materials.", 0 };
	void DebugPrintUsedMaterialsVerbose( const CCommand &args );
	CConCommandMemberAccessor< CMaterialSystem > m_DebugPrintUsedMaterialsVerbose_register{ this, "mat_showmaterialsverbose", &CMaterialSystem::DebugPrintUsedMaterialsVerbose, "Show materials (verbose version).", 0 };
	void DebugPrintUsedTextures( const CCommand &args );
	CConCommandMemberAccessor< CMaterialSystem > m_DebugPrintUsedTextures_register{ this, "mat_showtextures", &CMaterialSystem::DebugPrintUsedTextures, "Show used textures.", 0 };
	void ReloadAllMaterials( const CCommand &args );
	CConCommandMemberAccessor< CMaterialSystem > m_ReloadAllMaterials_register{ this, "mat_reloadallmaterials", &CMaterialSystem::ReloadAllMaterials, "Reloads all materials", FCVAR_CHEAT };
	void ReloadMaterials( const CCommand &args );
	CConCommandMemberAccessor< CMaterialSystem > m_ReloadMaterials_register{ this, "mat_reloadmaterial", &CMaterialSystem::ReloadMaterials, "Reloads a single material", FCVAR_CHEAT };
	void ReloadTextures( const CCommand &args );
	CConCommandMemberAccessor< CMaterialSystem > m_ReloadTextures_register{ this, "mat_reloadtextures", &CMaterialSystem::ReloadTextures, "Reloads all textures", FCVAR_CHEAT };
	void DebugPrintAspectRatioInfo( const CCommand &args );
	CConCommandMemberAccessor< CMaterialSystem > m_DebugPrintAspectRatioInfo_register{ this, "mat_showaspectratioinfo", &CMaterialSystem::DebugPrintAspectRatioInfo, "Spew info about the hardware aspect ratio", FCVAR_DEVELOPMENTONLY };


	friend class IMaterialSystem;
	friend void* InstantiateMaterialSystemV76Interface();
	friend CMaterialSystem *CMatLightmaps::GetMaterialSystem() const;
	friend CMaterialSystem *CMatPaintmaps::GetMaterialSystem() const;

	void ThreadExecuteQueuedContext( IMatRenderContext *pContext );

	IThreadPool * CreateMatQueueThreadPool();
	void DestroyMatQueueThreadPool();

	
	void									ServiceAsyncTextureLoads();
	void									ServiceEndFramePriorToNextContext();

	// -----------------------------------------------------------

	CMaterialDict							m_MaterialDict;
	CMatLightmaps							m_Lightmaps;
	CMatPaintmaps							m_Paintmaps;


	static thread_local IMatRenderContext * m_pRenderContext;
	IMatRenderContext						m_HardwareRenderContext;

	IMatRenderContext						m_QueuedRenderContexts[2] = { IMatRenderContext( true ), IMatRenderContext( true ) };
	int										m_iCurQueuedContext;

	MaterialThreadMode_t					m_ThreadMode;
	MaterialThreadMode_t					m_IdealThreadMode;
	int										m_nServiceThread;

	//---------------------------------

	char *									m_pShaderDLL;

	int										m_nAdapter;
	int										m_nAdapterFlags;
	int 									m_nConfigurationFlags; // MATCONFIG_FLAGS_xxxx
	ShaderDisplayMode_t						m_nAdapterInfo;

	//---------------------------------

	IMaterialProxyFactory *					m_pMaterialProxyFactory;
	
	//---------------------------------
	// Callback methods for releasing + restoring video memory
	std::vector< MaterialBufferReleaseFunc_t > m_ReleaseFunc;
	std::vector< MaterialBufferRestoreFunc_t > m_RestoreFunc;
	std::vector< EndFrameCleanupFunc_t > m_EndFrameCleanupFunc;
	class COnLevelShutdownFunc
	{
	public:
		COnLevelShutdownFunc( OnLevelShutdownFunc_t func, void * pUserData )
			:
			m_Func(func),
			m_pUserData(pUserData)
		{
			// Do nothing... Is there a CUtlPair class or something like that? 
		}
		bool operator==(const COnLevelShutdownFunc & other) const
		{
			return ( (m_Func == other.m_Func) && (m_pUserData == other.m_pUserData) );
		}
		OnLevelShutdownFunc_t	m_Func;
		void *					m_pUserData;
	};
	std::vector< COnLevelShutdownFunc > m_OnLevelShutdownFuncs;

	std::vector< EndFramePriorToNextContextFunc_t > m_EndFramePriorToNextContextFunc;

	//---------------------------------

	bool                                    m_bRequestedEditorMaterials;
	bool                                    m_bRequestedGBuffers;

	//---------------------------------

	// Store texids for various things
	ShaderAPITextureHandle_t				m_FullbrightLightmapTextureHandle;
	ShaderAPITextureHandle_t				m_FullbrightBumpedLightmapTextureHandle;
	ShaderAPITextureHandle_t 				m_BlackTextureHandle;
	ShaderAPITextureHandle_t				m_BlackAlphaZeroTextureHandle;
	ShaderAPITextureHandle_t				m_FlatNormalTextureHandle;
	ShaderAPITextureHandle_t				m_FlatSSBumpTextureHandle;
	ShaderAPITextureHandle_t				m_GreyTextureHandle;
	ShaderAPITextureHandle_t				m_GreyAlphaZeroTextureHandle;
	ShaderAPITextureHandle_t				m_WhiteTextureHandle;
	ShaderAPITextureHandle_t				m_LinearToGammaTableTextureHandle; //linear to gamma srgb conversion lookup for the current hardware
	ShaderAPITextureHandle_t				m_LinearToGammaIdentityTableTextureHandle; //An identity lookup for when srgb writes are off
	ShaderAPITextureHandle_t				m_MaxDepthTextureHandle; //a 1x1 texture with maximum depth values.

	// Have we allocated the standard lightmaps?
	bool									m_StandardTexturesAllocated;

	// Do we need to restore mananged resources next time RestoreShaderObjects is called
	bool									m_bRestoreManangedResources;

	// Deferred material reload ( so we don't call it when ALT-TABd
	bool									m_bDeferredMaterialReload;
	char									*m_pSubString; // allocated substring for deferred material reload

	//---------------------------------
	// Shared materials used for debugging....
	//---------------------------------

	enum BufferClearType_t //bClearColor + ( bClearAlpha << 1 ) + ( bClearDepth << 2 )
	{
		BUFFER_CLEAR_NONE,
		BUFFER_CLEAR_COLOR,
		BUFFER_CLEAR_ALPHA,
		BUFFER_CLEAR_COLOR_AND_ALPHA,
		BUFFER_CLEAR_DEPTH,
		BUFFER_CLEAR_COLOR_AND_DEPTH,
		BUFFER_CLEAR_ALPHA_AND_DEPTH,
		BUFFER_CLEAR_COLOR_AND_ALPHA_AND_DEPTH,

		BUFFER_CLEAR_TYPE_COUNT
	};

    IMaterial *						m_pBufferClearObeyStencil[BUFFER_CLEAR_TYPE_COUNT];
	IMaterial *						m_pReloadZcullMaterial;
	IMaterial *						m_pDrawFlatMaterial;
	IMaterial *						m_pRenderTargetBlitMaterial;
	IMaterial *						m_pBIKPreloadMaterial; // PORTAL2 - a dummy material which is used to ensure that the (~2 KB) bink shaders are always loaded

	//---------------------------------

	const char *							m_pForcedTextureLoadPathID;
	uint									m_nRenderThreadID;
	// nesting counter for render target allocation
	int	  								    m_nAllocatingRenderTargets;
	bool                                    m_bDisableRenderTargetAllocationForever;

	bool									m_bGeneratedConfig;
	bool									m_bInFrame;
	bool									m_bForcedSingleThreaded;
	bool									m_bAllowQueuedRendering;
	bool									m_bThreadHasOwnership;
	bool									m_bLevelLoadingComplete;

	CTSQueue< AsyncTextureLoad_t >			m_QueuedAsyncTextureLoads;
	AsyncTextureLoad_t						m_AsyncTextureLoad;
	AsyncTextureLoad_t *					m_pActiveAsyncTextureLoad;

	//---------------------------------

	CCustomMaterialManager					m_CustomMaterialManager;
	CCompositeTextureGenerator				m_CompositeTextureGenerator;


	CJob *									m_pActiveAsyncJob;
	std::vector< uint32 >						m_threadEvents;

	IThreadPool *							m_pMatQueueThreadPool;

	inline void InitializePS3Fonts(){};
};


//-----------------------------------------------------------------------------

inline CMaterialSystem *CMatLightmaps::GetMaterialSystem() const
{
	return ( ( CMaterialSystem * ) ( (uint8 *)this - __builtin_offsetof( CMaterialSystem, m_Lightmaps ) ) );
}

inline CMaterialSystem *CMatPaintmaps::GetMaterialSystem() const
{
	return ( ( CMaterialSystem * ) ( (uint8 *)this - __builtin_offsetof( CMaterialSystem, m_Paintmaps ) ) );
}

//-----------------------------------------------------------------------------
