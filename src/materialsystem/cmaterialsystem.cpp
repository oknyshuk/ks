// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) Valve Corporation

import std;
import std.compat;



import ks.core.basetypes;
import ks.core.cmdline;
import ks.core.color;
import ks.core.dbg;
import ks.core.logging;
import ks.core.memalloc;
import ks.core.perfstats;
import ks.core.platform;
import ks.core.scratcharena;
import ks.core.threadtools;
import ks.core.types;
import ks.core.vprof;
import ks.core.wchartypes;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.vector;
import ks.math.vector4d;
import ks.platform;
import ks.tier1.convar;
import ks.tier1.cvar;
import ks.tier1.filename_table;
import ks.tier1.functors;
import ks.tier1.iappsystem;
import ks.tier1.iconvar;
import ks.tier1.icvar;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import ks.tier1.keyvalues;
import ks.tier1.refcount;
import ks.tier1.strtools;
import ks.tier1.tier1;
import ks.tier1.vector_ops;
import ks.vstdlib.jobthread;
#include "tier2/tier2.h"
#include "bitmap/imageformat.h"
#include "bitmap/tgawriter.h"
#include "bitmap/tgaloader.h"
#include "filesystem.h"
#include "pixelwriter.h"

#include "materialsystem_global.h"
#include "materialsystem/imaterialvar.h"
#include "materialsystem/imesh.h"
#include "materialsystem/IColorCorrection.h"

#include "imaterialinternal.h"
#include "imaterialsysteminternal.h"


#include "cmaterialsystem.h"

#include "colorspace.h"
#include "materialsystem/materialsystem_config.h"
#include "materialsystem/imaterialproxyfactory.h"
#include "IHardwareConfigInternal.h"
#include "shadersystem.h"
#include "texturemanager.h"
#include "shaderlib/ShaderDLL.h"
#include "datacache/iresourceaccesscontrol.h"
#include "cdll_int.h"


// this is hooked into the engines convar
ConVar mat_debugalttab( "mat_debugalttab", "0", FCVAR_MATERIAL_SYSTEM_THREAD | FCVAR_CHEAT );
ConVar gpu_level( "gpu_level", "3", 0, "GPU Level - Default: High" );
ConVar mat_force_vertexfog( "mat_force_vertexfog", "0", FCVAR_DEVELOPMENTONLY );
static ConVar mat_forcemanagedtextureintohardware( "mat_forcemanagedtextureintohardware", "1", FCVAR_CHEAT | FCVAR_DEVELOPMENTONLY );
ConVar mat_supportflashlight( "mat_supportflashlight", "-1", FCVAR_CHEAT | FCVAR_DEVELOPMENTONLY, "0 - do not support flashlight (don't load flashlight shader combos), 1 - flashlight is supported" );
// Default this to zero for the press playtest!
static ConVar mat_forcehardwaresync( "mat_forcehardwaresync", /* true ? "1" : */ "0" );

// Make sure this convar gets created before videocfg.lib is initialized, so it can be driven by dxsupport.cfg
static ConVar mat_tonemapping_occlusion_use_stencil( "mat_tonemapping_occlusion_use_stencil", "0", FCVAR_DEVELOPMENTONLY );
static ConVar mat_dxlevel( "mat_dxlevel", "0", FCVAR_DEVELOPMENTONLY );

ConVar mat_queue_mode( "mat_queue_mode", "-1", FCVAR_RELEASE, "The queue/thread mode the material system should use: -1=default, 0=synchronous single thread, 1=queued single thread, 2=queued multithreaded" );

ConVar mat_queue_report( "mat_queue_report", "0", FCVAR_ARCHIVE, "Report thread stalls.  Positive number will filter by stalls >= time in ms.  -1 reports all locks." );
ConVar mat_queue_mode_force_allow( "mat_queue_mode_force_allow", "0", FCVAR_DEVELOPMENTONLY, "Whether QMS can be enabled on single threaded CPU" );
ConVar mat_queue_priority("mat_queue_priority", "1", FCVAR_RELEASE);

// FIXME: Would like to remove these, but what the hey.
static ConVar cpu_level( "cpu_level", "2", 0, "CPU Level - Default: High" );
static ConVar mem_level( "mem_level", "2", 0, "Memory Level - Default: High" );
static ConVar gpu_mem_level( "gpu_mem_level", "2", 0, "Memory Level - Default: High" );

static ConVar mat_picmip( "mat_picmip", "0", FCVAR_NONE, "", true, -10, true, 4 );

ConVar csm_quality_level( "csm_quality_level", "0", FCVAR_ARCHIVE, "Cascaded shadow map quality level, [0,3], 0=VERY_LOW, 3=HIGHEST", true, 0, true, 3 );

// Moving this here (instead of in viewpostprocess.cpp) so videocfg.cpp can modify its value early during init based off whatever setting is in video.txt
ConVar mat_software_aa_strength( "mat_software_aa_strength", "-1.0", 0, "Software AA - perform a software anti-aliasing post-process (an alternative/supplement to MSAA). This value sets the strength of the effect: (0.0 - off), (1.0 - full)" );

ConVar mat_async_tex_maxtime_ms( "mat_async_tex_maxtime_ms", "0.5", FCVAR_DEVELOPMENTONLY, "Cutoff time (in ms) spent in ServiceAsyncTextureLoads" );

// Material system console channel
static void Register_LOG_MaterialSystemConsole_Tags();
LoggingChannelID_t LOG_MaterialSystemConsole = LoggingSystem_RegisterLoggingChannel( "MaterialSystemConsole", Register_LOG_MaterialSystemConsole_Tags, LCF_CONSOLE_ONLY );
void Register_LOG_MaterialSystemConsole_Tags()
{
LoggingSystem_AddTagToCurrentChannel( "Console" );
};

IMaterial *g_pErrorMaterial = nullptr;


thread_local IMatRenderContext * CMaterialSystem::m_pRenderContext;

//#define PERF_TESTING 1


//-----------------------------------------------------------------------------
// Implementational structures
//-----------------------------------------------------------------------------

constexpr auto MATERIAL_MAX_TREE_DEPTH = 256;


//-----------------------------------------------------------------------------
// Singleton instance exposed to the engine
//-----------------------------------------------------------------------------

CMaterialSystem g_MaterialSystem;


// Every IMaterialSystem object is the base of g_MaterialSystem, so these downcasts are valid.
static CMaterialSystem &Self( IMaterialSystem *p ) { return static_cast<CMaterialSystem &>( *p ); }
static const CMaterialSystem &Self( const IMaterialSystem *p ) { return static_cast<const CMaterialSystem &>( *p ); }

void IMaterialSystem::GetBackBufferDimensions( int & a1, int & a2 )	const
{ (g_pShaderDevice)->GetBackBufferDimensions( a1, a2 ); }

ImageFormat IMaterialSystem::GetBackBufferFormat()	const
{ return (g_pShaderDevice)->GetBackBufferFormat(); }

const AspectRatioInfo_t & IMaterialSystem::GetAspectRatioInfo()	const
{ return (g_pShaderAPI)->GetAspectRatioInfo(); }

const char *							IMaterialSystem::GetForcedTextureLoadPathID()
{
	auto &self = Self( this ); return self.m_pForcedTextureLoadPathID; }

MaterialHandle_t IMaterialSystem::FirstMaterial()	const
{
	auto &self = Self( this ); return (&self.m_MaterialDict)->FirstMaterial(); }

MaterialHandle_t IMaterialSystem::NextMaterial( MaterialHandle_t a1 )	const
{
	auto &self = Self( this ); return (&self.m_MaterialDict)->NextMaterial( a1 ); }

MaterialHandle_t IMaterialSystem::InvalidMaterial()	const
{
	auto &self = Self( this ); return (&self.m_MaterialDict)->InvalidMaterial(); }

IMaterial * IMaterialSystem::GetMaterial( MaterialHandle_t a1 )	const
{
	auto &self = Self( this ); return (&self.m_MaterialDict)->GetMaterial( a1 ); }

int IMaterialSystem::GetNumMaterials()	const
{
	auto &self = Self( this ); return (&self.m_MaterialDict)->GetNumMaterials(); }

void IMaterialSystem::AddMaterialToMaterialList( IMaterial * a1 )
{
	auto &self = Self( this ); (&self.m_MaterialDict)->AddMaterialToMaterialList( a1 ); }

void IMaterialSystem::RemoveMaterial( IMaterial * a1 )
{
	auto &self = Self( this ); (&self.m_MaterialDict)->RemoveMaterial( a1 ); }

void IMaterialSystem::RemoveMaterialSubRect( IMaterial * a1 )
{
	auto &self = Self( this ); (&self.m_MaterialDict)->RemoveMaterialSubRect( a1 ); }

bool IMaterialSystem::OnSetFlexMesh( IMesh * a1, IMesh * a2, int a3 )
{
	auto &self = Self( this ); return (self.GetRenderContextInternal())->OnSetFlexMesh( a1, a2, a3 ); }

bool IMaterialSystem::OnSetColorMesh( IMesh * a1, IMesh * a2, int a3 )
{
	auto &self = Self( this ); return (self.GetRenderContextInternal())->OnSetColorMesh( a1, a2, a3 ); }

bool IMaterialSystem::OnSetPrimitiveType( IMesh * a1, MaterialPrimitiveType_t a2 )
{
	auto &self = Self( this ); return (self.GetRenderContextInternal())->OnSetPrimitiveType( a1, a2 ); }

void IMaterialSystem::SyncMatrices()
{
	auto &self = Self( this ); (self.GetRenderContextInternal())->SyncMatrices(); }

void IMaterialSystem::SyncMatrix( MaterialMatrixMode_t a1 )
{
	auto &self = Self( this ); (self.GetRenderContextInternal())->SyncMatrix( a1 ); }

ShaderAPITextureHandle_t IMaterialSystem::GetLightmapTexture( ShaderAPITextureHandle_t a1 )
{
	auto &self = Self( this ); return (self.GetRenderContextInternal())->GetLightmapTexture( a1 ); }

ShaderAPITextureHandle_t IMaterialSystem::GetPaintmapTexture( ShaderAPITextureHandle_t a1 )
{
	auto &self = Self( this ); return (self.GetRenderContextInternal())->GetPaintmapTexture( a1 ); }

void IMaterialSystem::BeginLightmapAllocation()
{
	auto &self = Self( this ); (&self.m_Lightmaps)->BeginLightmapAllocation(); }

void IMaterialSystem::EndLightmapAllocation()
{
	auto &self = Self( this );
		self.GetLightmaps()->EndLightmapAllocation();
		self.AllocateStandardTextures();
	}

void IMaterialSystem::CleanupLightmaps()
{
	auto &self = Self( this );
		self.GetLightmaps()->CleanupLightmaps();
	}

int IMaterialSystem::AllocateLightmap( int a1, int a2, LightmapOffset_t a3, IMaterial * a4 )
{
	auto &self = Self( this ); return (&self.m_Lightmaps)->AllocateLightmap( a1, a2, a3, a4 ); }

int IMaterialSystem::AllocateWhiteLightmap( IMaterial * a1 )
{
	auto &self = Self( this ); return (&self.m_Lightmaps)->AllocateWhiteLightmap( a1 ); }

int IMaterialSystem::AllocateDynamicLightmap( LightmapOffset_t a1, int * a2, int a3 )
{
	auto &self = Self( this ); return (&self.m_Lightmaps)->AllocateDynamicLightmap( a1, a2, a3 ); }

int IMaterialSystem::GetNumSortIDs()
{
	auto &self = Self( this ); return (&self.m_Lightmaps)->GetNumSortIDs(); }

void IMaterialSystem::GetSortInfo( MaterialSystem_SortInfo_t * a1 )
{
	auto &self = Self( this ); (&self.m_Lightmaps)->GetSortInfo( a1 ); }

void IMaterialSystem::GetLightmapPageSize( int a1, int * a2, int * a3 )	const
{
	auto &self = Self( this ); (&self.m_Lightmaps)->GetLightmapPageSize( a1, a2, a3 ); }

void IMaterialSystem::ResetMaterialLightmapPageInfo()
{
	auto &self = Self( this ); (&self.m_Lightmaps)->ResetMaterialLightmapPageInfo(); }

int IMaterialSystem::GetNumLightmapPages()	const
{
	auto &self = Self( this ); return (&self.m_Lightmaps)->GetNumLightmapPages(); }

int IMaterialSystem::GetLightmapWidth( int a1 )	const
{
	auto &self = Self( this ); return (&self.m_Lightmaps)->GetLightmapWidth( a1 ); }

int IMaterialSystem::GetLightmapHeight( int a1 )	const
{
	auto &self = Self( this ); return (&self.m_Lightmaps)->GetLightmapHeight( a1 ); }

void IMaterialSystem::BeginUpdateLightmaps()
{
	auto &self = Self( this ); (&self.m_Lightmaps)->BeginUpdateLightmaps(); }

void IMaterialSystem::EndUpdateLightmaps()
{
	auto &self = Self( this ); (&self.m_Lightmaps)->EndUpdateLightmaps(); }

void IMaterialSystem::RegisterPaintmapDataManager( IPaintmapDataManager * a1 )
{
	auto &self = Self( this ); return (&self.m_Paintmaps)->RegisterPaintmapDataManager( a1 ); }

void IMaterialSystem::BeginUpdatePaintmaps()
{
	auto &self = Self( this ); (&self.m_Paintmaps)->BeginUpdatePaintmaps(); }

void IMaterialSystem::EndUpdatePaintmaps()
{
	auto &self = Self( this ); (&self.m_Paintmaps)->EndUpdatePaintmaps(); }

void IMaterialSystem::ClearBuffers( bool a1, bool a2, bool a3 )
{
	auto &self = Self( this ); (self.GetRenderContextInternal())->ClearBuffers( a1, a2, a3 ); }

IMaterial * IMaterialSystem::GetCurrentMaterial()
{
	auto &self = Self( this ); return (self.GetRenderContextInternal())->GetCurrentMaterial(); }

int IMaterialSystem::GetLightmapPage()
{
	auto &self = Self( this ); return (self.GetRenderContextInternal())->GetLightmapPage(); }

ITexture * IMaterialSystem::GetLocalCubemap()
{
	auto &self = Self( this ); return (self.GetRenderContextInternal())->GetLocalCubemap(); }

void IMaterialSystem::ForceDepthFuncEquals( bool a1 )
{
	auto &self = Self( this ); (self.GetRenderContextInternal())->ForceDepthFuncEquals( a1 ); }

MaterialHeightClipMode_t IMaterialSystem::GetHeightClipMode()
{
	auto &self = Self( this ); return (self.GetRenderContextInternal())->GetHeightClipMode(); }

bool IMaterialSystem::InFlashlightMode()	const
{
	auto &self = Self( this ); return (self.GetRenderContextInternal())->InFlashlightMode(); }

bool IMaterialSystem::IsRenderingPaint()	const
{
	auto &self = Self( this ); return (self.GetRenderContextInternal())->IsRenderingPaint(); }

bool IMaterialSystem::IsCascadedShadowMapping()	const
{
	auto &self = Self( this ); return (self.GetRenderContextInternal())->IsCascadedShadowMapping(); }

void IMaterialSystem::BindStandardTexture( Sampler_t a1, TextureBindFlags_t a2, StandardTextureId_t a3 )
{
	auto &self = Self( this ); (&self.m_HardwareRenderContext)->BindStandardTexture( a1, a2, a3 ); }

ShaderAPITextureHandle_t IMaterialSystem::GetStandardTexture( StandardTextureId_t a1 )
{
	auto &self = Self( this ); return (&self.m_HardwareRenderContext)->GetStandardTexture( a1 ); }

void IMaterialSystem::BindStandardVertexTexture( VertexTextureSampler_t a1, StandardTextureId_t a2 )
{
	auto &self = Self( this ); (&self.m_HardwareRenderContext)->BindStandardVertexTexture( a1, a2 ); }

void IMaterialSystem::GetLightmapDimensions( int * a1, int * a2 )
{
	auto &self = Self( this ); (&self.m_HardwareRenderContext)->GetLightmapDimensions( a1, a2 ); }

void IMaterialSystem::GetStandardTextureDimensions( int * a1, int * a2, StandardTextureId_t a3 )
{
	auto &self = Self( this ); (&self.m_HardwareRenderContext)->GetStandardTextureDimensions( a1, a2, a3 ); }

float IMaterialSystem::GetSubDHeight()
{
	auto &self = Self( this ); return (&self.m_HardwareRenderContext)->GetSubDHeight(); }

ITexture * IMaterialSystem::GetRenderTargetEx( int a1 )
{
	auto &self = Self( this ); return (&self.m_HardwareRenderContext)->GetRenderTargetEx( a1 ); }

void IMaterialSystem::DrawClearBufferQuad( unsigned char a1, unsigned char a2, unsigned char a3, unsigned char a4, bool a5, bool a6, bool a7 )
{
	auto &self = Self( this ); (&self.m_HardwareRenderContext)->DrawClearBufferQuad( a1, a2, a3, a4, a5, a6, a7 ); }

int IMaterialSystem::MaxHWMorphBatchCount()	const
{ return (g_pMorphMgr)->MaxHWMorphBatchCount(); }

void IMaterialSystem::GetCurrentColorCorrection( ShaderColorCorrectionInfo_t* a1 )
{ (g_pColorCorrectionSystem)->GetCurrentColorCorrection( a1 ); }

uint									IMaterialSystem::GetRenderThreadId() const
{
	auto &self = Self( this ); return self.m_nRenderThreadID; }

IMaterialSystem *g_pMaterialSystem = &g_MaterialSystem;
IMaterialSystem *materials = &g_MaterialSystem;

MaterialSystem_Config_t g_config;

//-----------------------------------------------------------------------------

std::recursive_mutex g_MatSysMutex;

//-----------------------------------------------------------------------------
// Purpose: additional materialsystem information, internal use only
//-----------------------------------------------------------------------------
struct MaterialSystem_Config_Internal_t
{
	int gpu_level;
};
MaterialSystem_Config_Internal_t g_config_internal;



//-----------------------------------------------------------------------------
// Accessor to get at the material system
//-----------------------------------------------------------------------------
IMaterialSystem *g_pInternalMaterialSystem = &g_MaterialSystem;
IMaterialSystem *g_pShaderUtil = &g_MaterialSystem;


#include "appframework/ilaunchermgr.h"






//-----------------------------------------------------------------------------
// Creates the debugging materials
//-----------------------------------------------------------------------------
void CMaterialSystem::CreateDebugMaterials()
{
	if ( !m_pDrawFlatMaterial )
	{
		KeyValues *pVMTKeyValues = new KeyValues( "UnlitGeneric" );
		pVMTKeyValues->SetInt( "$model", 1 );
		pVMTKeyValues->SetFloat( "$decalscale", 0.05f );
		pVMTKeyValues->SetString( "$basetexture", "error" );	// This is the "error texture"
		pVMTKeyValues->SetInt( "$gammacolorread", 1 );
		pVMTKeyValues->SetInt( "$linearwrite", 1 );
		g_pErrorMaterial = static_cast<IMaterial*>(CreateMaterial( "___error.vmt", pVMTKeyValues ));

		pVMTKeyValues = new KeyValues( "UnlitGeneric" );
		pVMTKeyValues->SetInt( "$flat", 1 );
		pVMTKeyValues->SetInt( "$vertexcolor", 1 );
		pVMTKeyValues->SetInt( "$gammacolorread", 1 );
		pVMTKeyValues->SetInt( "$linearwrite", 1 );
		m_pDrawFlatMaterial = static_cast<IMaterial*>(CreateMaterial( "___flat.vmt", pVMTKeyValues ));

		pVMTKeyValues = new KeyValues( "BufferClearObeyStencil" );
		pVMTKeyValues->SetInt( "$nocull", 1 );
		m_pBufferClearObeyStencil[BUFFER_CLEAR_NONE] = static_cast<IMaterial*>(CreateMaterial( "___buffer_clear_obey_stencil0.vmt", pVMTKeyValues ));

		pVMTKeyValues = new KeyValues( "BufferClearObeyStencil" );
		pVMTKeyValues->SetInt( "$nocull", 1 );
		pVMTKeyValues->SetInt( "$clearcolor", 1 );
		pVMTKeyValues->SetInt( "$vertexcolor", 1 );
		m_pBufferClearObeyStencil[BUFFER_CLEAR_COLOR] = static_cast<IMaterial*>(CreateMaterial( "___buffer_clear_obey_stencil1.vmt", pVMTKeyValues ));

		pVMTKeyValues = new KeyValues( "BufferClearObeyStencil" );
		pVMTKeyValues->SetInt( "$nocull", 1 );
		pVMTKeyValues->SetInt( "$clearalpha", 1 );
		pVMTKeyValues->SetInt( "$vertexcolor", 1 );
		m_pBufferClearObeyStencil[BUFFER_CLEAR_ALPHA] = static_cast<IMaterial*>(CreateMaterial( "___buffer_clear_obey_stencil2.vmt", pVMTKeyValues ));

		pVMTKeyValues = new KeyValues( "BufferClearObeyStencil" );
		pVMTKeyValues->SetInt( "$nocull", 1 );
		pVMTKeyValues->SetInt( "$clearcolor", 1 );
		pVMTKeyValues->SetInt( "$clearalpha", 1 );
		pVMTKeyValues->SetInt( "$vertexcolor", 1 );
		m_pBufferClearObeyStencil[BUFFER_CLEAR_COLOR_AND_ALPHA] = static_cast<IMaterial*>(CreateMaterial( "___buffer_clear_obey_stencil3.vmt", pVMTKeyValues ));

		pVMTKeyValues = new KeyValues( "BufferClearObeyStencil" );
		pVMTKeyValues->SetInt( "$nocull", 1 );
		pVMTKeyValues->SetInt( "$cleardepth", 1 );
		m_pBufferClearObeyStencil[BUFFER_CLEAR_DEPTH] = static_cast<IMaterial*>(CreateMaterial( "___buffer_clear_obey_stencil4.vmt", pVMTKeyValues ));

		pVMTKeyValues = new KeyValues( "BufferClearObeyStencil" );
		pVMTKeyValues->SetInt( "$nocull", 1 );
		pVMTKeyValues->SetInt( "$cleardepth", 1 );
		pVMTKeyValues->SetInt( "$clearcolor", 1 );
		pVMTKeyValues->SetInt( "$vertexcolor", 1 );
		m_pBufferClearObeyStencil[BUFFER_CLEAR_COLOR_AND_DEPTH] = static_cast<IMaterial*>(CreateMaterial( "___buffer_clear_obey_stencil5.vmt", pVMTKeyValues ));

		pVMTKeyValues = new KeyValues( "BufferClearObeyStencil" );
		pVMTKeyValues->SetInt( "$nocull", 1 );
		pVMTKeyValues->SetInt( "$cleardepth", 1 );
		pVMTKeyValues->SetInt( "$clearalpha", 1 );
		pVMTKeyValues->SetInt( "$vertexcolor", 1 );
		m_pBufferClearObeyStencil[BUFFER_CLEAR_ALPHA_AND_DEPTH] = static_cast<IMaterial*>(CreateMaterial( "___buffer_clear_obey_stencil6.vmt", pVMTKeyValues ));

		pVMTKeyValues = new KeyValues( "BufferClearObeyStencil" );
		pVMTKeyValues->SetInt( "$nocull", 1 );
		pVMTKeyValues->SetInt( "$cleardepth", 1 );
		pVMTKeyValues->SetInt( "$clearcolor", 1 );
		pVMTKeyValues->SetInt( "$clearalpha", 1 );
		pVMTKeyValues->SetInt( "$vertexcolor", 1 );
		m_pBufferClearObeyStencil[BUFFER_CLEAR_COLOR_AND_ALPHA_AND_DEPTH] = static_cast<IMaterial*>(CreateMaterial( "___buffer_clear_obey_stencil7.vmt", pVMTKeyValues ));


		// PORTAL2 - hack to make sure BINK shaders are always precached to avoid hitches at runtime

		ShaderSystem()->CreateDebugMaterials();
	}
}


//-----------------------------------------------------------------------------
// Deletes the debugging materials
//-----------------------------------------------------------------------------
void CMaterialSystem::CleanUpDebugMaterials()
{
	if ( m_pDrawFlatMaterial )
	{
		m_pDrawFlatMaterial->DecrementReferenceCountImmediate();

		RemoveMaterial( m_pDrawFlatMaterial );

		m_pDrawFlatMaterial = nullptr;

		for ( int i = BUFFER_CLEAR_NONE; i < BUFFER_CLEAR_TYPE_COUNT; ++i )
		{
			m_pBufferClearObeyStencil[i]->DecrementReferenceCountImmediate();
			RemoveMaterial( m_pBufferClearObeyStencil[i] );
			m_pBufferClearObeyStencil[i] = nullptr;
		}


		// PORTAL2 - clean up preloaded bink shader

		ShaderSystem()->CleanUpDebugMaterials();
	}
}

void CMaterialSystem::CleanUpErrorMaterial()
{
	// Destruction of g_pErrorMaterial is deferred until after CMaterialDict::Shutdown.
	// The global g_pErrorMaterial is set to NULL so that IMaterial::DestroyMaterial will delete it.
	IMaterial *pErrorMaterial = g_pErrorMaterial;
	g_pErrorMaterial = nullptr;
	pErrorMaterial->DecrementReferenceCountImmediate();
	IMaterial::DestroyMaterial( pErrorMaterial );
}

//-----------------------------------------------------------------------------
// Constructor
//-----------------------------------------------------------------------------
CMaterialSystem::CMaterialSystem()
{
	m_nRenderThreadID = 0xFFFFFFFF;
	m_pMaterialProxyFactory = nullptr;
	m_nAdapter = 0;
	m_nAdapterFlags = 0;
	m_bRequestedEditorMaterials = false;
	m_bRequestedGBuffers = false;
	m_StandardTexturesAllocated = false;
	m_bRestoreManangedResources = true;
	m_bInFrame = false;
	m_bThreadHasOwnership = false;


	m_pShaderDLL = nullptr;
	m_FullbrightLightmapTextureHandle = INVALID_SHADERAPI_TEXTURE_HANDLE;
	m_FullbrightBumpedLightmapTextureHandle = INVALID_SHADERAPI_TEXTURE_HANDLE;
	m_BlackTextureHandle = INVALID_SHADERAPI_TEXTURE_HANDLE;
	m_BlackAlphaZeroTextureHandle = INVALID_SHADERAPI_TEXTURE_HANDLE;
	m_FlatNormalTextureHandle = INVALID_SHADERAPI_TEXTURE_HANDLE;
	m_FlatSSBumpTextureHandle = INVALID_SHADERAPI_TEXTURE_HANDLE;
	m_GreyTextureHandle = INVALID_SHADERAPI_TEXTURE_HANDLE;
	m_GreyAlphaZeroTextureHandle = INVALID_SHADERAPI_TEXTURE_HANDLE;
	m_WhiteTextureHandle = INVALID_SHADERAPI_TEXTURE_HANDLE;
	m_LinearToGammaTableTextureHandle = INVALID_SHADERAPI_TEXTURE_HANDLE;
	m_LinearToGammaIdentityTableTextureHandle = INVALID_SHADERAPI_TEXTURE_HANDLE;
	m_MaxDepthTextureHandle = INVALID_SHADERAPI_TEXTURE_HANDLE;

	m_pForcedTextureLoadPathID = nullptr;
	m_bDisableRenderTargetAllocationForever = false;
	m_nAllocatingRenderTargets = false;
	m_pRenderContext = &m_HardwareRenderContext;
	m_iCurQueuedContext = 0;
	m_bGeneratedConfig = false;
	m_pMatQueueThreadPool = nullptr;

	m_pActiveAsyncTextureLoad = nullptr;

	m_pActiveAsyncJob = nullptr;
	m_IdealThreadMode = m_ThreadMode = MATERIAL_SINGLE_THREADED;
	m_nServiceThread = 0;

	m_nConfigurationFlags = 0;
	m_bForcedSingleThreaded = true;
	m_bAllowQueuedRendering = false;

	m_bStereoBoolsInitialized = false;
	m_bIsStereoSupported = false;
	m_bIsStereoActiveThisFrame = false;

	m_bLevelLoadingComplete = false;

	m_pSubString = nullptr;
	m_bDeferredMaterialReload = false;
}

CMaterialSystem::~CMaterialSystem()
{
	if (m_pShaderDLL)
	{
		delete[] m_pShaderDLL;
	}

	if ( m_pSubString )
	{
		g_pMemAlloc->Free( m_pSubString );
		m_pSubString = nullptr;
	}
}


//-----------------------------------------------------------------------------
// Sets which shader we should be using. Has to be done before connect!
// The shader API is selected when the executable is linked (shaderapidx9 for srceng,
// shaderapiempty for srcds); the name is only used to report it.
//-----------------------------------------------------------------------------
void IMaterialSystem::SetShaderAPI( char const *pShaderAPIDLL )
{
	auto &self = Self( this );

	if ( self.m_pShaderDLL )
	{
		Warning( "Cannot set the shader API twice!\n" );
		return;
	}

	if ( !pShaderAPIDLL )
	{
		pShaderAPIDLL = "shaderapidx9";
	}

	// self.m_pShaderDLL is needed to spew driver info
	contract_assert( pShaderAPIDLL );
	int len = V_strlen( pShaderAPIDLL ) + 1;
	self.m_pShaderDLL = new char[len];
	std::memcpy( self.m_pShaderDLL, pShaderAPIDLL, len );
}
	

//-----------------------------------------------------------------------------
// Connect/disconnect
//-----------------------------------------------------------------------------
bool IMaterialSystem::Connect()
{
	if ( !g_pFullFileSystem )
	{
		Warning( "The material system requires the filesystem to run!\n" );
		return false;
	}

	// The shader API objects (g_pShaderDeviceMgr, g_pHWConfig, g_pShaderAPI, g_pShaderDevice,
	// g_pShaderShadow) are the ones of the linked shader API.
	return g_pShaderDeviceMgr->Connect();
}

void IMaterialSystem::Disconnect()
{
	g_pShaderDeviceMgr->Disconnect();
}


//-----------------------------------------------------------------------------
// Used to enable editor materials. Must be called before Init.
//-----------------------------------------------------------------------------
void IMaterialSystem::EnableEditorMaterials()
{
	auto &self = Self( this );
	self.m_bRequestedEditorMaterials = true;
}

void IMaterialSystem::EnableGBuffers()
{
	auto &self = Self( this );
	self.m_bRequestedGBuffers = true;
}


//-----------------------------------------------------------------------------
// Must be called before Init(), if you're going to call it at all...
//-----------------------------------------------------------------------------
void IMaterialSystem::SetAdapter( int nAdapter, int nAdapterFlags )
{
	auto &self = Self( this );
	self.m_nAdapter = nAdapter;
	self.m_nAdapterFlags = nAdapterFlags;
	g_pShaderDeviceMgr->GetCurrentModeInfo( &self.m_nAdapterInfo, self.m_nAdapter );
}

	
//-----------------------------------------------------------------------------
// Initializes the color correction terms
//-----------------------------------------------------------------------------
void CMaterialSystem::InitColorCorrection( )
{
	if ( ColorCorrectionSystem() )
	{
		ColorCorrectionSystem()->Init();
	}
}


//-----------------------------------------------------------------------------
// Initialization + shutdown of the material system
//-----------------------------------------------------------------------------
void AllocateScratchRSXMemory();

InitReturnVal_t IMaterialSystem::Init()
{
	auto &self = Self( this );
	if ( g_pCVar )
	{
		ConVar_Register( 0 );
	}

	// NOTE! : Overbright is 1.0 so that Hammer will work properly with the white bumped and unbumped lightmaps.
	MathLib_Init( 2.2f, 2.2f, 0.0f, OVERBRIGHT );

	g_pShaderDeviceMgr->SetAdapter( self.m_nAdapter, self.m_nAdapterFlags );
	if ( g_pShaderDeviceMgr->Init( ) != INIT_OK )
	{
		return INIT_FAILED;
	}

	mat_forcemanagedtextureintohardware.SetValue( HardwareConfig()->PreferTexturesInHWMemory() );
	mat_forcehardwaresync.SetValue( HardwareConfig()->PreferHardwareSync() );
	mat_dxlevel.SetValue( HardwareConfig()->GetDXSupportLevel() );

	// Texture manager...
	TextureManager()->Init( self.m_nAdapterFlags );

	// Shader system!
	ShaderSystem()->Init();


	self.m_nConfigurationFlags = 0;
	if ( self.m_bRequestedEditorMaterials )
	{
		self.m_nConfigurationFlags |= MATCONFIG_FLAGS_SUPPORT_EDITOR;
	}
	if ( self.m_bRequestedGBuffers )
	{
		self.m_nConfigurationFlags |= MATCONFIG_FLAGS_SUPPORT_GBUFFER;
	}

	self.InitColorCorrection();

	// Set up debug materials...
	self.CreateDebugMaterials();	


	// Set up a default material system config
//	self.GenerateConfigFromConfigKeyValues( &g_config, false );
//	UpdateConfig( false );

	// JAY: Added (&self) command line parameter to force creating <32x32 mips
	// to test for reported performance regressions on some systems
	if ( CommandLine()->FindParm("-forceallmips") )
	{
		extern bool g_bForceTextureAllMips;
		g_bForceTextureAllMips = true;
	}

	BeginRenderTargetAllocation();
	self.m_CompositeTextureGenerator.Init();
	EndRenderTargetAllocation();
	self.m_CustomMaterialManager.Init();

	return self.m_HardwareRenderContext.Init( (&self) );
}

void IMaterialSystem::Shutdown( )
{
	auto &self = Self( this );
	self.DestroyMatQueueThreadPool();

	self.m_CustomMaterialManager.Shutdown();
	self.m_CompositeTextureGenerator.Shutdown();

	self.m_HardwareRenderContext.Shutdown();

	// Clean up standard textures
	self.ReleaseStandardTextures();

	// Clean up the debug materials
	self.CleanUpDebugMaterials();

	g_pMorphMgr->FreeMaterials();
	g_pOcclusionQueryMgr->FreeOcclusionQueryObjects();

	self.GetLightmaps()->Shutdown();

	// Release any materials that only have our own reference before destroying them
	// This helps reduce warnings about non-zero reference counts during shutdown
	UncacheUnusedMaterials( true );

	self.m_MaterialDict.Shutdown();

	self.CleanUpErrorMaterial();

	// Shader system!
	ShaderSystem()->Shutdown();

	// Texture manager...
	TextureManager()->Shutdown();

	if (g_pShaderDeviceMgr)
	{
		g_pShaderDeviceMgr->Shutdown();
	}

	if ( g_pCVar )
	{
		ConVar_Unregister();
	}
}

void IMaterialSystem::ModInit()
{
	auto &self = Self( this );
	// Set up a default material system config
	self.GenerateConfigFromConfigKeyValues( &g_config, false );
	UpdateConfig( false );

	// Shader system!
	ShaderSystem()->ModInit();
}

void IMaterialSystem::ModShutdown()
{
	auto &self = Self( this );
	// Shader system!
	ShaderSystem()->ModShutdown();

	// HACK - (&self) is here to unhook ourselves from the client interface, since we're not actually notified when it happens
	self.m_pMaterialProxyFactory = nullptr;
}

//-----------------------------------------------------------------------------
// Returns the current adapter in use
//-----------------------------------------------------------------------------
IMaterialSystemHardwareConfig *IMaterialSystem::GetHardwareConfig( const char *pVersion, int *returnCode )
{
	if ( returnCode )
		*returnCode = 0;
	return g_pMaterialSystemHardwareConfig;
}


//-----------------------------------------------------------------------------
// Returns the current adapter in use
//-----------------------------------------------------------------------------
int IMaterialSystem::GetCurrentAdapter() const
{
	return g_pShaderDevice->GetCurrentAdapter();
}


//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
void IMaterialSystem::SetThreadMode( MaterialThreadMode_t nextThreadMode, int nServiceThread ) 
{
	auto &self = Self( this );
	self.m_IdealThreadMode = nextThreadMode;
	self.m_nServiceThread = nServiceThread;
}

MaterialThreadMode_t IMaterialSystem::GetThreadMode()
{
	auto &self = Self( this ); 
	return self.m_ThreadMode; 
}


bool IMaterialSystem::IsRenderThreadSafe( )
{
	auto &self = Self( this );
	return	( self.m_ThreadMode != MATERIAL_QUEUED_THREADED && ThreadInMainThread() ) ||
		( self.m_ThreadMode == MATERIAL_QUEUED_THREADED && self.m_nRenderThreadID == ThreadGetCurrentId() );
}

void IMaterialSystem::OnDebugEvent( const char * pEvent )
{
	g_pShaderDevice->OnDebugEvent( pEvent );
}

bool IMaterialSystem::AllowThreading( bool bAllow, int nServiceThread )
{
	auto &self = Self( this );
	if ( CommandLine()->ParmValue( "-threads", 2 ) < 2 ) // if -threads specified on command line to restrict all the pools then obey and not turn on QMS
		bAllow = false;

	bool bOldAllow = self.m_bAllowQueuedRendering;

	if ( GetCPUInformation().m_nPhysicalProcessors >= 2 || mat_queue_mode_force_allow.GetBool() )
	{
		self.m_bAllowQueuedRendering = bAllow;
		bool bQueued = self.m_IdealThreadMode != MATERIAL_SINGLE_THREADED;
		if ( bAllow && !bQueued )
		{
			// go into queued mode
			DevMsg( "Queued Material System: ENABLED!\n" );
			OnDebugEvent( "Allow Threading");
			SetThreadMode( MATERIAL_QUEUED_THREADED, nServiceThread );
		}
		else if ( !bAllow && bQueued )
		{
			// disabling queued mode just needs to stop the queuing of drawing
			// but still allow other threaded access to the Material System
			// flush the queue
			DevMsg( "Queued Material System: DISABLED!\n" );
			self.ForceSingleThreaded();
			MaterialLock_t hMaterialLock = Lock();
			SetThreadMode( MATERIAL_SINGLE_THREADED, -1 );
			Unlock( hMaterialLock );
			OnDebugEvent( "Disallow Threading" );
		}
	}
	else
	{
		self.m_bAllowQueuedRendering = false;
	}

	return bOldAllow;
}

void IMaterialSystem::ExecuteQueued() 
{
}

//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
IMatRenderContext *IMaterialSystem::GetRenderContext()
{
	auto &self = Self( this ); 
	IMatRenderContext *pResult = self.m_pRenderContext;
	if ( !pResult )
	{
		pResult = &self.m_HardwareRenderContext;
		self.m_pRenderContext = &self.m_HardwareRenderContext;
	}
	return RetAddRef( pResult ); 
}

//-----------------------------------------------------------------------------
// Get/Set Material proxy factory
//-----------------------------------------------------------------------------
IMaterialProxyFactory* IMaterialSystem::GetMaterialProxyFactory()
{
	auto &self = Self( this ); 
	return self.m_pMaterialProxyFactory; 
}

void IMaterialSystem::SetMaterialProxyFactory( IMaterialProxyFactory* pFactory )
{
	auto &self = Self( this );
	// Changing the factory requires an uncaching of all materials
	// since the factory may contain different proxies
	UncacheAllMaterials();

	self.m_pMaterialProxyFactory = pFactory; 
}


void IMaterialSystem::RefreshFrontBufferNonInteractive()
{
	if ( !ThreadInMainThread() )
		return;

	CMatRenderContextPtr pRenderContext( materials );
	pRenderContext->RefreshFrontBufferNonInteractive();
}

uint32 IMaterialSystem::GetFrameTimestamps( ApplicationPerformanceCountersInfo_t &apci, ApplicationInstantCountersInfo_t & aici )
{
	return 0;
}

bool IMaterialSystem::CanDownloadTextures() const
{
	return g_pShaderAPI->CanDownloadTextures();
}

int IMaterialSystem::GetConfigurationFlags( void ) const
{
	auto &self = Self( this );
	return self.m_nConfigurationFlags;
}

//-----------------------------------------------------------------------------
// Can we use editor materials?
//-----------------------------------------------------------------------------
bool IMaterialSystem::CanUseEditorMaterials( void ) const
{
	return GetConfigurationFlags() & MATCONFIG_FLAGS_SUPPORT_EDITOR;
}

//-----------------------------------------------------------------------------
// Methods related to mode setting...
//-----------------------------------------------------------------------------

// Gets the number of adapters...
int	 IMaterialSystem::GetDisplayAdapterCount() const
{
	return g_pShaderDeviceMgr->GetAdapterCount( );
}

// Returns info about each adapter
void IMaterialSystem::GetDisplayAdapterInfo( int adapter, MaterialAdapterInfo_t& info ) const
{
	g_pShaderDeviceMgr->GetAdapterInfo( adapter, info );
}

// Returns the number of modes
int	 IMaterialSystem::GetModeCount( int adapter ) const
{
	return g_pShaderDeviceMgr->GetModeCount( adapter );
}


//-----------------------------------------------------------------------------
// Compatability function, should go away eventually
//-----------------------------------------------------------------------------
static void ConvertModeStruct( ShaderDeviceInfo_t *pMode, const MaterialSystem_Config_t &config ) 
{
	pMode->m_DisplayMode.m_nWidth = config.m_VideoMode.m_Width;					
	pMode->m_DisplayMode.m_nHeight = config.m_VideoMode.m_Height;
	pMode->m_DisplayMode.m_Format = config.m_VideoMode.m_Format;			
	pMode->m_DisplayMode.m_nRefreshRateNumerator = config.m_VideoMode.m_RefreshRate;	
	pMode->m_DisplayMode.m_nRefreshRateDenominator = config.m_VideoMode.m_RefreshRate ? 1 : 0;	
	pMode->m_nBackBufferCount = ( config.m_bWantTripleBuffered && config.WaitForVSync() && !config.Windowed() ) ? 2 : 1; // Only used in ShaderAPIDX10
	pMode->m_nAASamples = config.m_nAASamples;
	pMode->m_nAAQuality = config.m_nAAQuality;
	pMode->m_nDXLevel = config.dxSupportLevel;					
	pMode->m_nWindowedSizeLimitWidth = (int)config.m_WindowedSizeLimitWidth;	
	pMode->m_nWindowedSizeLimitHeight = (int)config.m_WindowedSizeLimitHeight;

	pMode->m_bWindowed = config.Windowed();
	pMode->m_bResizing = config.Resizing();			
	pMode->m_bUseStencil = config.Stencil();
	pMode->m_bLimitWindowedSize = config.LimitWindowedSize();	
	pMode->m_bWaitForVSync = config.WaitForVSync();	
	pMode->m_bScaleToOutputResolution = config.ScaleToOutputResolution();
	pMode->m_bUsingMultipleWindows = config.UsingMultipleWindows();
}

static void ConvertModeStruct( MaterialVideoMode_t *pMode, const ShaderDisplayMode_t &info ) 
{
	pMode->m_Width = info.m_nWidth;					
	pMode->m_Height = info.m_nHeight;
	pMode->m_Format = info.m_Format;			
	pMode->m_RefreshRate = info.m_nRefreshRateNumerator / info.m_nRefreshRateDenominator;
}


//-----------------------------------------------------------------------------
// Returns mode information..
//-----------------------------------------------------------------------------
void IMaterialSystem::GetModeInfo( int nAdapter, int nMode, MaterialVideoMode_t& info ) const
{
	ShaderDisplayMode_t shaderInfo;
	g_pShaderDeviceMgr->GetModeInfo( &shaderInfo, nAdapter, nMode );
	ConvertModeStruct( &info, shaderInfo );
}


//-----------------------------------------------------------------------------
// Returns the mode info for the current display device
//-----------------------------------------------------------------------------
void IMaterialSystem::GetDisplayMode( MaterialVideoMode_t& info ) const
{
	auto &self = Self( this );
	ShaderDisplayMode_t shaderInfo;
	g_pShaderDeviceMgr->GetCurrentModeInfo( &shaderInfo, self.m_nAdapter );
	ConvertModeStruct( &info, shaderInfo );
}


void CMaterialSystem::ForceSingleThreaded()
{
	if ( !ThreadInMainThread() )
	{
		Error("Can't force single thread from within thread!\n");
	}
	if ( GetThreadMode() != MATERIAL_SINGLE_THREADED )
	{
		if ( m_pActiveAsyncJob && !m_pActiveAsyncJob->IsFinished() )
		{
			m_pActiveAsyncJob->WaitForFinish();
		}
		SafeRelease( m_pActiveAsyncJob );

		g_pShaderAPI->AcquireThreadOwnership();
		g_pShaderAPI->EnableShaderShaderMutex( false );
		m_pRenderContext =  &m_HardwareRenderContext;
		for ( int i = 0; i < std::size( m_QueuedRenderContexts ); i++ )
		{
			contract_assert( m_QueuedRenderContexts[i].IsInitialized() );

			m_QueuedRenderContexts[i].EndQueue(true);

			m_QueuedRenderContexts[i].Shutdown();
		}
		if( mat_debugalttab.GetBool() )
		{
			Warning("Forcing queued mode off!\n");
		}

		// NOTE: Must happen after EndQueue or proxies get bound again, which is bad.
		m_ThreadMode = MATERIAL_SINGLE_THREADED;

		m_bForcedSingleThreaded = true;
	}
}
//-----------------------------------------------------------------------------
// Sets the mode...
//-----------------------------------------------------------------------------
bool IMaterialSystem::SetMode( void* hwnd, const MaterialSystem_Config_t &config )
{
	auto &self = Self( this );
	contract_assert( self.m_bGeneratedConfig );

	self.ForceSingleThreaded();

	ShaderDeviceInfo_t info;
	ConvertModeStruct( &info, config );

	bool bPreviouslyUsingGraphics = g_pShaderDevice->IsUsingGraphics();
	bool bOk = g_pShaderAPI->SetMode( hwnd, self.m_nAdapter, info );
	if ( !bOk )
		return false;

	AllocateScratchRSXMemory();

	TextureManager()->FreeStandardRenderTargets();
	TextureManager()->AllocateStandardRenderTargets();

	// FIXME: There's gotta be a better way of doing (&self)?
	// After the first mode set, make sure to download any textures created
	// before the first mode set. After the first mode set, all textures
	// will be reloaded via the reaquireresources call. Same goes for procedural materials
	if ( !bPreviouslyUsingGraphics )
	{
		TextureManager()->RestoreRenderTargets();
		TextureManager()->RestoreNonRenderTargetTextures();
		if ( MaterialSystem()->CanUseEditorMaterials() )
		{
			// We are in Hammer.  Allocate these here since we aren't going to allocate
			// lightmaps.
			// HACK!
			// NOTE! : Overbright is 1.0 so that Hammer will work properly with the white bumped and unbumped lightmaps.
			MathLib_Init( 2.2f, 2.2f, 0.0f, OVERBRIGHT );
			self.AllocateStandardTextures();
		}

	}

	g_pShaderDevice->SetHardwareGammaRamp( config.m_fMonitorGamma, config.m_fGammaTVRangeMin, config.m_fGammaTVRangeMax, 
		config.m_fGammaTVExponent, config.m_bGammaTVEnabled );

	// Copy over that state which isn't stored currently in convars
	g_config.m_VideoMode = config.m_VideoMode;
	g_config.SetFlag( MATSYS_VIDCFG_FLAGS_WINDOWED, config.Windowed() );
	g_config.SetFlag( MATSYS_VIDCFG_FLAGS_STENCIL, config.Stencil() );
	self.WriteConfigIntoConVars( config );

	extern void SetupDirtyDiskReportFunc(); 
	SetupDirtyDiskReportFunc();

	return true;
}

// Creates/ destroys a child window
bool IMaterialSystem::AddView( void* hwnd )
{
	return g_pShaderDevice->AddView( hwnd );
}

void IMaterialSystem::RemoveView( void* hwnd )
{
	g_pShaderDevice->RemoveView( hwnd );
}

// Activates a view
void IMaterialSystem::SetView( void* hwnd )
{
	g_pShaderDevice->SetView( hwnd );
}


//-----------------------------------------------------------------------------
// Installs a function to be called when we need to release vertex buffers
//-----------------------------------------------------------------------------
void IMaterialSystem::AddReleaseFunc( MaterialBufferReleaseFunc_t func )
{
	auto &self = Self( this );
	// Shouldn't have two copies in our list
	contract_assert( ks::find_index( self.m_ReleaseFunc, func ) == -1 );
	self.m_ReleaseFunc.push_back( func );
}

void IMaterialSystem::RemoveReleaseFunc( MaterialBufferReleaseFunc_t func )
{
	auto &self = Self( this );
	int i = ks::find_index( self.m_ReleaseFunc, func );
	if( i != -1 )
		self.m_ReleaseFunc.erase( self.m_ReleaseFunc.begin() + i );
}


//-----------------------------------------------------------------------------
// Installs a function to be called when we need to restore vertex buffers
//-----------------------------------------------------------------------------
void IMaterialSystem::AddRestoreFunc( MaterialBufferRestoreFunc_t func )
{
	auto &self = Self( this );
	// Shouldn't have two copies in our list
	contract_assert( ks::find_index( self.m_RestoreFunc, func ) == -1 );
	self.m_RestoreFunc.push_back( func );
}

void IMaterialSystem::RemoveRestoreFunc( MaterialBufferRestoreFunc_t func )
{
	auto &self = Self( this );
	int i = ks::find_index( self.m_RestoreFunc, func );
	if( i != -1 )
		self.m_RestoreFunc.erase( self.m_RestoreFunc.begin() + i );
}


//-----------------------------------------------------------------------------
// Installs a function to be called when we need to release vertex buffers
//-----------------------------------------------------------------------------
void IMaterialSystem::AddEndFrameCleanupFunc( EndFrameCleanupFunc_t func )
{
	auto &self = Self( this );
	// Shouldn't have two copies in our list
	contract_assert( ks::find_index( self.m_EndFrameCleanupFunc, func ) == -1 );
	self.m_EndFrameCleanupFunc.push_back( func );
}

void IMaterialSystem::RemoveEndFrameCleanupFunc( EndFrameCleanupFunc_t func )
{
	auto &self = Self( this );
	int i = ks::find_index( self.m_EndFrameCleanupFunc, func );
	if( i != -1 )
	{
		self.m_EndFrameCleanupFunc.erase( self.m_EndFrameCleanupFunc.begin() + i );
	}
}

// Gets called when the level is shuts down, will call the registered callback
void IMaterialSystem::OnLevelShutdown()
{
	auto &self = Self( this );
	// changing contexts away from gameplay
	self.m_bLevelLoadingComplete = false;

	int nSize = std::ssize( self.m_OnLevelShutdownFuncs );
	for (int i = 0 ; i < nSize ; ++i)
	{
		CMaterialSystem::COnLevelShutdownFunc & instance = self.m_OnLevelShutdownFuncs[i];
		instance.m_Func(instance.m_pUserData);
	}
}

// Installs a function to be called when the level is shuts down
bool IMaterialSystem::AddOnLevelShutdownFunc( OnLevelShutdownFunc_t func, void * pUserData )
{
	auto &self = Self( this );
	CMaterialSystem::COnLevelShutdownFunc instance(func, pUserData);
	int i = ks::find_index( self.m_OnLevelShutdownFuncs, instance );
	if (i != -1)
	{
		return false;
	}
	self.m_OnLevelShutdownFuncs.push_back( instance );
	return true;
}

bool IMaterialSystem::RemoveOnLevelShutdownFunc( OnLevelShutdownFunc_t func, void * pUserData )
{
	auto &self = Self( this );
	CMaterialSystem::COnLevelShutdownFunc instance(func, pUserData);
	int i = ks::find_index( self.m_OnLevelShutdownFuncs, instance );
	if (i == -1)
	{
		return false;
	}
	self.m_OnLevelShutdownFuncs.erase( self.m_OnLevelShutdownFuncs.begin() + i );
	return true;
}

//-----------------------------------------------------------------------------
// // Installs a function to be called when we need to perform operation before next rendering context is started
//-----------------------------------------------------------------------------
void IMaterialSystem::AddEndFramePriorToNextContextFunc( EndFramePriorToNextContextFunc_t func )
{
	auto &self = Self( this );
	// Shouldn't have two copies in our list
	contract_assert( ks::find_index( self.m_EndFramePriorToNextContextFunc, func ) == -1 );
	self.m_EndFramePriorToNextContextFunc.push_back( func );
}

void IMaterialSystem::RemoveEndFramePriorToNextContextFunc( EndFramePriorToNextContextFunc_t func )
{
	auto &self = Self( this );
	int i = ks::find_index( self.m_EndFramePriorToNextContextFunc, func );
	if( i != -1 )
	{
		self.m_EndFramePriorToNextContextFunc.erase( self.m_EndFramePriorToNextContextFunc.begin() + i );
	}
}

ICustomMaterialManager *IMaterialSystem::GetCustomMaterialManager()
{
	auto &self = Self( this );
	return &self.m_CustomMaterialManager;
}

ICompositeTextureGenerator *IMaterialSystem::GetCompositeTextureGenerator()
{
	auto &self = Self( this );
	return &self.m_CompositeTextureGenerator;
}

void IMaterialSystem::OnLevelLoadingComplete()
{
	auto &self = Self( this );
	// called from engine when level has loaded and gameplay is expected to commence
	self.m_bLevelLoadingComplete = true;
}

//-----------------------------------------------------------------------------
// Called by the shader API when it's just about to lose video memory
//-----------------------------------------------------------------------------
void IMaterialSystem::ReleaseShaderObjects( int nChangeFlags )
{
	auto &self = Self( this );	
	if( mat_debugalttab.GetBool() )
	{
		Warning( "mat_debugalttab: CMaterialSystem::ReleaseShaderObjects\n" );
	}

	Flush( false );

	self.m_HardwareRenderContext.OnReleaseShaderObjects();

	if ( ( nChangeFlags & MATERIAL_RESTORE_VERTEX_FORMAT_CHANGED ) == 0 ) 
	{
		g_pOcclusionQueryMgr->FreeOcclusionQueryObjects();

		// If we're in an alt+tab event don't release managed resources
		bool bReleaseManaged = ( nChangeFlags & MATERIAL_RESTORE_RELEASE_MANAGED_RESOURCES ) ? true : false;
		self.m_bRestoreManangedResources = bReleaseManaged;

		TextureManager()->ReleaseTextures( bReleaseManaged );
		self.ReleaseStandardTextures();
		if ( bReleaseManaged )
		{
			self.GetLightmaps()->ReleaseLightmapPages();
		}
	}
	for (int i = 0; i < std::ssize( self.m_ReleaseFunc ); ++i)
	{
		self.m_ReleaseFunc[i]( nChangeFlags );
	}
}

void IMaterialSystem::RestoreShaderObjects( int nChangeFlags )
{
	auto &self = Self( this );

	for( MaterialHandle_t i = self.m_MaterialDict.FirstMaterial(); i != self.m_MaterialDict.InvalidMaterial(); i = self.m_MaterialDict.NextMaterial( i ) )
	{
		IMaterial *pMat = self.m_MaterialDict.GetMaterialInternal( i );
		if ( pMat )
		{
			pMat->ReportVarChanged( nullptr );
		}
	}

	if ( mat_debugalttab.GetBool() )
	{
		Warning( "mat_debugalttab: CMaterialSystem::RestoreShaderObjects\n" );
	}

	// Shader API sets (&self) to the max value the card supports when it resets
	// the state, so restore (&self) value.
	g_pShaderAPI->SetAnisotropicLevel( GetCurrentConfigForVideoCard().m_nForceAnisotropicLevel );

	if ( ( nChangeFlags & MATERIAL_RESTORE_VERTEX_FORMAT_CHANGED ) == 0 ) 
	{
		// NOTE: render targets must be restored first, then vb/ibs, then managed textures
		// FIXME: Gotta restore lightmap pages + standard textures before restore funcs are called
		// because they use them both.
		TextureManager()->RestoreRenderTargets();
		self.AllocateStandardTextures();
		if ( self.m_bRestoreManangedResources )
		{
			self.GetLightmaps()->RestoreLightmapPages();
		}
		g_pOcclusionQueryMgr->AllocOcclusionQueryObjects();
	}

	for (int i = 0; i < std::ssize( self.m_RestoreFunc ); ++i)
	{
		self.m_RestoreFunc[i]( nChangeFlags );
	}

	if ( ( nChangeFlags & MATERIAL_RESTORE_VERTEX_FORMAT_CHANGED ) == 0 && self.m_bRestoreManangedResources ) 
	{
		TextureManager()->RestoreNonRenderTargetTextures();

		// Reset the restore to true in the odd case that we get a RestoreShaderObjects without a ReleaseShaderObjects
		self.m_bRestoreManangedResources = true;
	}

}


//-----------------------------------------------------------------------------
// Use this to spew information about the 3D layer 
//-----------------------------------------------------------------------------
void IMaterialSystem::SpewDriverInfo() const
{
	auto &self = Self( this );
	Warning( "ShaderAPI: %s\n", self.m_pShaderDLL );
	g_pShaderDevice->SpewDriverInfo();
}


//-----------------------------------------------------------------------------
// Color converting blitter
//-----------------------------------------------------------------------------

bool IMaterialSystem::ConvertImageFormat( unsigned char *src, enum ImageFormat srcImageFormat,
						unsigned char *dst, enum ImageFormat dstImageFormat, 
						int width, int height, int srcStride, int dstStride )
{
	return ImageLoader::ConvertImageFormat( src, srcImageFormat, 
		dst, dstImageFormat, width, height, srcStride, dstStride );
}

//-----------------------------------------------------------------------------
// Figures out the amount of memory needed by a bitmap
//-----------------------------------------------------------------------------
int IMaterialSystem::GetMemRequired( int width, int height, int depth, ImageFormat format, bool mipmap )
{
	return ImageLoader::GetMemRequired( width, height, depth, format, mipmap );
}


ShaderAPITextureHandle_t IMaterialSystem::GetShaderAPITextureBindHandle( ITexture *pTexture, int nFrameVar, int nTextureChannel )
{
	return ShaderSystem()->GetShaderAPITextureBindHandle( pTexture, nFrameVar, nTextureChannel );
}


//-----------------------------------------------------------------------------
// Method to allow clients access to the MaterialSystem_Config
//-----------------------------------------------------------------------------
MaterialSystem_Config_t& IMaterialSystem::GetConfig()
{
	auto &self = Self( this );
	contract_assert( self.m_bGeneratedConfig );
	return g_config;
}


//-----------------------------------------------------------------------------
// Gets image format info
//-----------------------------------------------------------------------------
ImageFormatInfo_t const& IMaterialSystem::ImageFormatInfo( ImageFormat fmt) const
{
	return ImageLoader::ImageFormatInfo(fmt);
}


//-----------------------------------------------------------------------------
// Reads keyvalues for information
//-----------------------------------------------------------------------------
static void ReadInt( KeyValues *pGroup, const char *pName, int nDefaultVal, int nUndefinedVal, int *pDest )
{
	*pDest = pGroup->GetInt( pName, nDefaultVal );
//	Warning( "\t%s = %d\n", pName, *pDest );
	contract_assert( *pDest != nUndefinedVal );
}

static void ReadFlt( KeyValues *pGroup, const char *pName, float flDefaultVal, float flUndefinedVal, float *pDest )
{
	*pDest = pGroup->GetFloat( pName, flDefaultVal );
//	Warning( "\t%s = %f\n", pName, *pDest );
	contract_assert( *pDest != flUndefinedVal );
}

static void LoadFlags( KeyValues *pGroup, const char *pName, bool bDefaultValue, unsigned int nFlag, unsigned int *pFlags )
{
	int nValue = pGroup->GetInt( pName, bDefaultValue ? 1 : 0 );
//	Warning( "\t%s = %s\n", pName, nValue ? "true" : "false" );
	if ( nValue )
	{
		*pFlags |= nFlag;
	}
}


//-----------------------------------------------------------------------------
// This is called when the config changes
//-----------------------------------------------------------------------------
void CMaterialSystem::GenerateConfigFromConfigKeyValues( MaterialSystem_Config_t *pConfig, bool bOverwriteCommandLineValues )
{
	KeyValues *pKeyValues = new KeyValues( "config" );
	if ( !pKeyValues )
		return;

	if ( !GetRecommendedVideoConfig( pKeyValues ) ) 
	{
		pKeyValues->deleteThis();
		return;
	}

	float flAspectRatio;
	pConfig->m_Flags = 0;
	ReadInt( pKeyValues, "setting.defaultres", 640, -1, &pConfig->m_VideoMode.m_Width );
	ReadInt( pKeyValues, "setting.defaultresheight", 480, -1, &pConfig->m_VideoMode.m_Height );
	ReadFlt( pKeyValues, "setting.aspectratio", ( 4.0f / 3.0f ), -1, &flAspectRatio );
	
	int nUnsupported = 0;
	ReadInt( pKeyValues, "setting.unsupported", 0, -1, &nUnsupported );
	pConfig->SetFlag( MATSYS_VIDCFG_FLAGS_UNSUPPORTED, nUnsupported != 0 );


	// Destroy the keys.
	pKeyValues->deleteThis();

	m_bGeneratedConfig = true;
}


//-----------------------------------------------------------------------------
// If mat_proxy goes to 0, we need to reload all materials, because their shader
// params might have been messed with.
//-----------------------------------------------------------------------------
static void MatProxyCallback( ConVar *pConVar, const char *old, float flOldValue )
{
	ConVarRef var( pConVar );
	int oldVal = (int)flOldValue;
	if ( var.GetInt() == 0 && oldVal != 0 )
	{
		g_MaterialSystem.ReloadMaterials();
	}
}


//-----------------------------------------------------------------------------
// Convars that control the config record
//-----------------------------------------------------------------------------

// Texture-related
static ConVar mat_forceaniso( "mat_forceaniso", "1" ); // 0 = Bilinear, 1 = Trilinear, 2+ = Aniso
static ConVar mat_filterlightmaps(	"mat_filterlightmaps", "1" );
static ConVar mat_filtertextures(	"mat_filtertextures", "1" );
static ConVar mat_mipmaptextures(	"mat_mipmaptextures", "1" );

static void mat_showmiplevels_Callback_f( ConVar *var, const char *pOldValue, float flOldValue )
{
	// turn off texture filtering if we are showing mip levels.
	mat_filtertextures.SetValue( ( ( ConVar * )var )->GetInt() == 0 );
}
// Debugging textures
static ConVar mat_showmiplevels(	"mat_showmiplevels", "0", FCVAR_CHEAT, "color-code miplevels 2: normalmaps, 1: everything else", mat_showmiplevels_Callback_f );

static ConVar mat_specular(			"mat_specular", "1", 0, "Enable/Disable specularity for perf testing.  Will cause a material reload upon change." );
static ConVar mat_bumpmap(			"mat_bumpmap", "1" );
static ConVar mat_detail_tex(		"mat_detail_tex", "1" );
static ConVar mat_phong(			"mat_phong", "1" );
static ConVar mat_parallaxmap(		"mat_parallaxmap", "1" );
static ConVar mat_reducefillrate(	"mat_reducefillrate", "0" );

// moved up: static ConVar mat_picmip(			"mat_picmip", "0", FCVAR_NONE, "", true, -10, true, 4 );

static ConVar mat_monitorgamma(		"mat_monitorgamma", "2.2", FCVAR_ARCHIVE | FCVAR_ARCHIVE_GAMECONSOLE, "monitor gamma (typically 2.2 for CRT and 1.7 for LCD)", true, 1.6f, true, 2.6f  );
static ConVar mat_monitorgamma_tv_range_min( "mat_monitorgamma_tv_range_min", "16" );
static ConVar mat_monitorgamma_tv_range_max( "mat_monitorgamma_tv_range_max", "235" );
// TV's generally have a 2.5 gamma, so we need to convert our 2.2 frame buffer into a 2.5 frame buffer for display on a TV
static ConVar mat_monitorgamma_tv_exp( "mat_monitorgamma_tv_exp", "2.5", 0, "", true, 1.0f, true, 4.0f );

static ConVar mat_monitorgamma_tv_enabled( "mat_monitorgamma_tv_enabled", false ? "1" : "0", FCVAR_ARCHIVE | FCVAR_ARCHIVE_GAMECONSOLE, "" );

static ConVar mat_triplebuffered(   "mat_triplebuffered", "0", 0, "This means we want triple buffering if we are fullscreen and vsync'd" );
static ConVar mat_antialias(		"mat_antialias", "0" );
static ConVar mat_aaquality(		"mat_aaquality", "0" );
static ConVar mat_diffuse(			"mat_diffuse", "1" );
static ConVar mat_showlowresimage(	"mat_showlowresimage", "0", FCVAR_CHEAT );
static ConVar mat_fullbright(		"mat_fullbright","0", FCVAR_CHEAT );
static ConVar mat_normalmaps(		"mat_normalmaps", "0", FCVAR_CHEAT );
static ConVar mat_measurefillrate(	"mat_measurefillrate", "0", FCVAR_CHEAT );
static ConVar mat_fillrate(			"mat_fillrate", "0", FCVAR_CHEAT );
static ConVar mat_reversedepth(		"mat_reversedepth", "0", FCVAR_CHEAT );
static ConVar mat_bufferprimitives( "mat_bufferprimitives", "0" );	// I'm not seeing any benefit speed wise for buffered primitives on GLM/POSIX (checked via TF2 timedemo) - default to zero
static ConVar mat_drawflat(			"mat_drawflat","0", FCVAR_CHEAT );
static ConVar mat_softwarelighting( "mat_softwarelighting", "0" );
static ConVar mat_proxy(			"mat_proxy", "0", FCVAR_CHEAT, "", MatProxyCallback );
static ConVar mat_norendering(		"mat_norendering", "0", FCVAR_CHEAT );
static ConVar mat_compressedtextures(  "mat_compressedtextures", "1" );
static ConVar mat_fastspecular(		"mat_fastspecular", "1", 0, "Enable/Disable specularity for visual testing.  Will not reload materials and will not affect perf." );
static ConVar mat_fastnobump(		"mat_fastnobump", "0", FCVAR_CHEAT ); // Binds 1-texel normal map for quick internal testing
static ConVar mat_drawgray(			"mat_drawgray","0", FCVAR_CHEAT );

// These are not controlled by the material system, but are limited by settings in the material system
static ConVar r_shadowrendertotexture(		"r_shadowrendertotexture", "0" );
static ConVar r_flashlightdepthtexture(		"r_flashlightdepthtexture", "1" );
// On non-gameconsoles mat_motion_blur_enabled now comes from video.txt/videodefaults.txt
static ConVar mat_motion_blur_enabled( "mat_motion_blur_enabled", false ? "1" : "0" );

static ConVar mat_paint_enabled( "mat_paint_enabled", "0" );


uint32 g_nDebugVarsSignature = 0;


//-----------------------------------------------------------------------------
// This is called when the config changes
//-----------------------------------------------------------------------------
void CMaterialSystem::ReadConfigFromConVars( MaterialSystem_Config_t *pConfig )
{
	if ( !g_pCVar )
		return;

	// video panel config items
	// Vsync is not optional: presenting unsynced cannot tear under a compositor that
	// lacks wp_tearing_control_v1, and it would disable dxvk's refresh-rate pacing.
	// See CShaderDeviceDx8::SetPresentParameters.
	pConfig->SetFlag( MATSYS_VIDCFG_FLAGS_NO_WAIT_FOR_VSYNC, false );
	pConfig->SetFlag( MATSYS_VIDCFG_FLAGS_DISABLE_SPECULAR, !mat_specular.GetBool() );
	pConfig->SetFlag( MATSYS_VIDCFG_FLAGS_DISABLE_BUMPMAP, !mat_bumpmap.GetBool() );
	pConfig->SetFlag( MATSYS_VIDCFG_FLAGS_DISABLE_DETAIL, !mat_detail_tex.GetBool() );
	pConfig->SetFlag( MATSYS_VIDCFG_FLAGS_DISABLE_PHONG, !mat_phong.GetBool() );
	pConfig->SetFlag( MATSYS_VIDCFG_FLAGS_ENABLE_PARALLAX_MAPPING, mat_parallaxmap.GetBool() );
	pConfig->m_nForceAnisotropicLevel = std::max( mat_forceaniso.GetInt(), 1 );

	// special handling for mat_dxlevel since it must be clamped to allowable values
	int nDxLevel = clamp( mat_dxlevel.GetInt(), g_pMaterialSystemHardwareConfig->GetMinDXSupportLevel(), g_pMaterialSystemHardwareConfig->GetMaxDXSupportLevel() );
	pConfig->dxSupportLevel = nDxLevel;
	mat_dxlevel.SetValue( nDxLevel );

	pConfig->skipMipLevels = mat_picmip.GetInt();

	pConfig->m_fMonitorGamma = mat_monitorgamma.GetFloat();
	pConfig->m_fGammaTVRangeMin = mat_monitorgamma_tv_range_min.GetFloat();
	pConfig->m_fGammaTVRangeMax = mat_monitorgamma_tv_range_max.GetFloat();
	pConfig->m_fGammaTVExponent = mat_monitorgamma_tv_exp.GetFloat();
	pConfig->m_bGammaTVEnabled = mat_monitorgamma_tv_enabled.GetBool();

	pConfig->m_bWantTripleBuffered = mat_triplebuffered.GetBool();
	pConfig->m_nAASamples = mat_antialias.GetInt();
	pConfig->m_nAAQuality = mat_aaquality.GetInt();
	pConfig->bShowDiffuse = mat_diffuse.GetBool();	
//	pConfig->bAllowCheats = false; // hack
	pConfig->bShowNormalMap = mat_normalmaps.GetBool();
	pConfig->bShowLowResImage = mat_showlowresimage.GetBool();
	pConfig->bMeasureFillRate = mat_measurefillrate.GetBool();
	pConfig->bVisualizeFillRate = mat_fillrate.GetBool();
	pConfig->bFilterLightmaps = mat_filterlightmaps.GetBool();
	pConfig->bFilterTextures = mat_filtertextures.GetBool();
	pConfig->bMipMapTextures = mat_mipmaptextures.GetBool();
	pConfig->nShowMipLevels = mat_showmiplevels.GetInt();
	pConfig->bReverseDepth = mat_reversedepth.GetBool();
	pConfig->bBufferPrimitives = mat_bufferprimitives.GetBool();
	pConfig->bDrawFlat = mat_drawflat.GetBool();
	pConfig->bSoftwareLighting = mat_softwarelighting.GetBool();
	pConfig->proxiesTestMode = mat_proxy.GetInt();
	pConfig->m_bSuppressRendering = mat_norendering.GetBool();
	pConfig->bCompressedTextures = mat_compressedtextures.GetBool();
	pConfig->bShowSpecular = mat_fastspecular.GetBool();
	pConfig->nFullbright = mat_fullbright.GetInt();
	pConfig->m_bFastNoBump = mat_fastnobump.GetBool();
	pConfig->m_bMotionBlur = mat_motion_blur_enabled.GetBool();
	pConfig->m_bSupportFlashlight = mat_supportflashlight.GetBool();
	pConfig->m_bShadowDepthTexture = r_flashlightdepthtexture.GetBool();
	pConfig->bDrawGray = mat_drawgray.GetBool();
	
	// PAINT
	pConfig->m_bPaintInGame = mat_paint_enabled.GetBool();
	pConfig->m_bPaintInMap = GetPaintmaps()->IsEnabled();

	ConVarRef csm_quality_level( "csm_quality_level" );
	pConfig->m_nCSMQuality = (CSMQualityMode_t)clamp( csm_quality_level.GetInt(), CSMQUALITY_VERY_LOW, (int)CSMQUALITY_TOTAL_MODES - 1 );

	pConfig->SetFlag( MATSYS_VIDCFG_FLAGS_ENABLE_HDR, HardwareConfig() && HardwareConfig()->GetHDREnabled() );
}


//-----------------------------------------------------------------------------
// This is called when the config changes
//-----------------------------------------------------------------------------
void CMaterialSystem::WriteConfigIntoConVars( const MaterialSystem_Config_t &config )
{
	if ( !g_pCVar )
		return;

	mat_specular.SetValue( config.UseSpecular() );
	mat_bumpmap.SetValue( config.UseBumpmapping() );
	mat_detail_tex.SetValue( config.UseDetailTexturing() );
	mat_parallaxmap.SetValue( config.UseParallaxMapping() );
	mat_forceaniso.SetValue( config.m_nForceAnisotropicLevel );
	mat_dxlevel.SetValue( config.dxSupportLevel );
	mat_picmip.SetValue( config.skipMipLevels );
	mat_phong.SetValue( config.UsePhong() );

	mat_monitorgamma.SetValue( config.m_fMonitorGamma );
	mat_monitorgamma_tv_range_min.SetValue( config.m_fGammaTVRangeMin );
	mat_monitorgamma_tv_range_max.SetValue( config.m_fGammaTVRangeMax );
	mat_monitorgamma_tv_exp.SetValue( config.m_fGammaTVExponent );
	mat_monitorgamma_tv_enabled.SetValue( config.m_bGammaTVEnabled );

	mat_triplebuffered.SetValue( config.m_bWantTripleBuffered ? 1 : 0 );
	mat_antialias.SetValue( config.m_nAASamples );
	mat_aaquality.SetValue( config.m_nAAQuality );
	mat_diffuse.SetValue( config.bShowDiffuse ? 1 : 0 );	
//	config.bAllowCheats = false; // hack
	mat_normalmaps.SetValue( config.bShowNormalMap ? 1 : 0 );
	mat_showlowresimage.SetValue( config.bShowLowResImage ? 1 : 0 );
	mat_measurefillrate.SetValue( config.bMeasureFillRate ? 1 : 0 );
	mat_fillrate.SetValue( config.bVisualizeFillRate ? 1 : 0 );
	mat_filterlightmaps.SetValue( config.bFilterLightmaps ? 1 : 0 );
	mat_filtertextures.SetValue( config.bFilterTextures ? 1 : 0 );
	mat_mipmaptextures.SetValue( config.bMipMapTextures ? 1 : 0 );
	mat_showmiplevels.SetValue( config.nShowMipLevels );
	mat_reversedepth.SetValue( config.bReverseDepth ? 1 : 0 );
	mat_bufferprimitives.SetValue( config.bBufferPrimitives ? 1 : 0 );
	mat_drawflat.SetValue( config.bDrawFlat ? 1 : 0 );
	mat_softwarelighting.SetValue( config.bSoftwareLighting ? 1 : 0 );
	mat_proxy.SetValue( config.proxiesTestMode );
	mat_norendering.SetValue( config.m_bSuppressRendering ? 1 : 0 );
	mat_compressedtextures.SetValue( config.bCompressedTextures ? 1 : 0 );
	mat_fastspecular.SetValue( config.bShowSpecular ? 1 : 0 );
	mat_fullbright.SetValue( config.nFullbright );
	mat_fastnobump.SetValue( config.m_bFastNoBump ? 1 : 0 );
	bool hdre = config.HDREnabled();
	HardwareConfig()->SetHDREnabled( hdre );
	r_flashlightdepthtexture.SetValue( config.m_bShadowDepthTexture ? 1 : 0 );
	mat_motion_blur_enabled.SetValue( config.m_bMotionBlur ? 1 : 0 );
	mat_supportflashlight.SetValue( config.m_bSupportFlashlight ? 1 : 0 );
	mat_drawgray.SetValue( config.bDrawGray ? 1 : 0 );

	ConVarRef csm_quality_level( "csm_quality_level" );
	csm_quality_level.SetValue( clamp<int>( config.m_nCSMQuality, CSMQUALITY_VERY_LOW, CSMQUALITY_TOTAL_MODES - 1 ) );
}


//-----------------------------------------------------------------------------
// This is called constantly to catch for config changes
//-----------------------------------------------------------------------------
bool IMaterialSystem::OverrideConfig( const MaterialSystem_Config_t &_config, bool forceUpdate )
{
	auto &self = Self( this );
	contract_assert( self.m_bGeneratedConfig );
	// internal config settings

	MaterialSystem_Config_Internal_t config_internal;
	config_internal.gpu_level = gpu_level.GetInt();

	if (
		!std::memcmp( &_config, &g_config, sizeof(_config) )
		&& !memcmp( &config_internal, &g_config_internal, sizeof(config_internal) )
		)
		return false;

	MaterialLock_t hLock = Lock();
	MaterialSystem_Config_t config = _config;

	// It's illegal to create a window larger than the screen resolution
	if ( config.Windowed() )
	{
		config.m_VideoMode.m_Width = clamp( config.m_VideoMode.m_Width, 0, self.m_nAdapterInfo.m_nWidth );
		config.m_VideoMode.m_Height = clamp( config.m_VideoMode.m_Height, 0, self.m_nAdapterInfo.m_nHeight );
	}

	bool bRedownloadLightmaps = false;
	bool bRedownloadTextures = false;
	bool recomputeSnapshots = false;
	bool bReloadMaterials = false;
	bool bResetAnisotropy = false;
	bool bSetStandardVertexShaderConstants = false;
	bool bMonitorGammaChanged = false;
	bool bVideoModeChange = false;
	bool bResetTextureFilter = false;
	bool bForceAltTab = false;

	if ( !g_pShaderDevice->IsUsingGraphics() )
	{
		g_config = config;

		g_config_internal = config_internal;

		// Shouldn't call (&self) more than once.
		ColorSpace::SetGamma( 2.2f, 2.2f, OVERBRIGHT, g_config.bAllowCheats, false );
		Unlock( hLock );
		return bRedownloadLightmaps;
	}

	// set the default state since we might be changing the number of
	// texture units, etc. (i.e. we don't want to leave unit 2 in overbright mode
	// if it isn't going to be reset upon each SetDefaultState because there is
	// effectively only one texture unit.)
	g_pShaderAPI->SetDefaultState();
	
	// toggle dx emulation level
	if ( config.dxSupportLevel != g_config.dxSupportLevel )
	{
		if ( mat_debugalttab.GetBool() )
		{
			Warning( "mat_debugalttab: Setting bReloadMaterials because new dxlevel = %d and old dxlevel = %d\n",
				( int )config.dxSupportLevel, g_config.dxSupportLevel );
		}

		// Necessary for DXSupportLevelChanged to work 
		g_config.dxSupportLevel = config.dxSupportLevel;

		// This will reset config to match whatever the dxlevel wants
		g_pShaderAPI->DXSupportLevelChanged( config.dxSupportLevel );
		bReloadMaterials = true;
	}

	if ( config.m_nCSMQuality != g_config.m_nCSMQuality )
	{
		//forceUpdate = true;
		bReloadMaterials = true;
		recomputeSnapshots = true;
	}

	if ( config.HDREnabled() != g_config.HDREnabled() )
	{
		if ( mat_debugalttab.GetBool() )
		{
			Warning( "mat_debugalttab: Setting forceUpdate, bReloadMaterials, and bForceAltTab because new hdr level = %d and old hdr level = %d\n",
				( int )config.HDREnabled(), g_config.HDREnabled() );
		}

		forceUpdate = true;
		bReloadMaterials = true;
		bForceAltTab = true;
	}

	if ( config.ShadowDepthTexture() != g_config.ShadowDepthTexture() )
	{
		if ( mat_debugalttab.GetBool() )
		{
			Warning( "mat_debugalttab: Setting forceUpdate, bReloadMaterials and recomputeSnapshots (ShadowDepthTexture changed: %d -> %d)\n",
				g_config.ShadowDepthTexture() ? 1 : 0, config.ShadowDepthTexture() ? 1 : 0 );
		}

		// On the 360, we don't actually destroy or recreate any render targets when r_shadowdepthtexture changes,
		// so we don't have to do any of (&self) stuff
		forceUpdate = true;
		bReloadMaterials = true;
		recomputeSnapshots = true;
	}

	if ( forceUpdate )
	{
		if ( mat_debugalttab.GetBool() )
		{
			Warning( "mat_debugalttab: forceUpdate is true, therefore setting recomputeSnapshots, bRedownloadLightmaps, bRedownloadTextures, bResetAnisotropy, and bSetStandardVertexShaderConstants\n" );
		}
		self.GetLightmaps()->EnableLightmapFiltering( config.bFilterLightmaps );
		recomputeSnapshots = true;
		bRedownloadLightmaps = true;
		bRedownloadTextures = true;
		bResetAnisotropy = true;
		bSetStandardVertexShaderConstants = true;
	}

	// toggle bump mapping
	if ( config.UseBumpmapping() != g_config.UseBumpmapping() )
	{
		if( mat_debugalttab.GetBool() )
		{
			Warning( "mat_debugalttab: forceUpdate is true, therefore setting recomputeSnapshots, bRedownloadLightmaps, bRedownloadTextures, bResetAnisotropy, and bSetStandardVertexShaderConstants\n" );
		}
		recomputeSnapshots = true;
		bReloadMaterials = true;
		bResetAnisotropy = true;
	}

	// toggle detail texturing
	if ( config.UseDetailTexturing() != g_config.UseDetailTexturing() )
	{
		if( mat_debugalttab.GetBool() )
		{
			Warning( "mat_debugalttab: forceUpdate is true, therefore setting recomputeSnapshots, bRedownloadLightmaps, bRedownloadTextures, bResetAnisotropy, and bSetStandardVertexShaderConstants\n" );
		}
		recomputeSnapshots = true;
		bReloadMaterials = true;
		bResetAnisotropy = true;
	}

	// toggle specularity
	if ( config.UseSpecular() != g_config.UseSpecular() )
	{
		if( mat_debugalttab.GetBool() )
		{
			Warning( "mat_debugalttab: new usespecular=%d, old usespecular=%d, setting recomputeSnapshots, bReloadMaterials, and bResetAnisotropy\n", 
				( int )config.UseSpecular(), ( int )g_config.UseSpecular() );
		}
		recomputeSnapshots = true;
		bReloadMaterials = true;
		bResetAnisotropy = true;
	}
	
	// toggle parallax mapping
	if ( config.UseParallaxMapping() != g_config.UseParallaxMapping() )
	{
		if ( mat_debugalttab.GetBool() )
		{
			Warning( "mat_debugalttab: new UseParallaxMapping=%d, old UseParallaxMapping=%d, setting bReloadMaterials\n",
				( int )config.UseParallaxMapping(), ( int )g_config.UseParallaxMapping() );
		}
		bReloadMaterials = true;
	}

	// toggle phong
	if ( config.UsePhong() != g_config.UsePhong() )
	{
		if ( mat_debugalttab.GetBool() )
		{
			Warning( "mat_debugalttab: new UsePhong=%d, old UsePhong=%d, setting bReloadMaterials\n",
				( int )config.UsePhong(), ( int )g_config.UsePhong() );
		}
		bReloadMaterials = true;
	}

	// toggle reverse depth
	if ( config.bReverseDepth != g_config.bReverseDepth )
	{
		if( mat_debugalttab.GetBool() )
		{
			Warning( "mat_debugalttab: new ReduceFillrate=%d, old ReduceFillrate=%d, setting bReloadMaterials\n",
				( int )config.bReverseDepth, ( int )g_config.bReverseDepth );
		}
		recomputeSnapshots = true;
		bResetAnisotropy = true;
	}

	// toggle no transparency
	if ( config.bNoTransparency != g_config.bNoTransparency )
	{
		if ( mat_debugalttab.GetBool() )
		{
			Warning( "mat_debugalttab: new bNoTransparency=%d, old bNoTransparency=%d, setting recomputeSnapshots and bResetAnisotropy\n",
				( int )config.bNoTransparency, ( int )g_config.bNoTransparency );
		}
		recomputeSnapshots = true;
		bResetAnisotropy = true;
	}

	// toggle lightmap filtering
	if ( config.bFilterLightmaps != g_config.bFilterLightmaps )
	{
		if ( mat_debugalttab.GetBool() )
		{
			Warning( "mat_debugalttab: new bFilterLightmaps=%d, old bFilterLightmaps=%d, setting EnableLightmapFiltering\n",
				( int )config.bFilterLightmaps, ( int )g_config.bFilterLightmaps );
		}
		self.GetLightmaps()->EnableLightmapFiltering( config.bFilterLightmaps );
	}
	
	// toggle software lighting
	if ( config.bSoftwareLighting != g_config.bSoftwareLighting )
	{
		if( mat_debugalttab.GetBool() )
		{
			Warning( "mat_debugalttab: new bSoftwareLighting=%d, old bSoftwareLighting=%d, setting bReloadMaterials\n",
				( int )config.bFilterLightmaps, ( int )g_config.bFilterLightmaps );
		}
		bReloadMaterials = true;
	}

	if ( config_internal.gpu_level != g_config_internal.gpu_level )
	{
		if ( mat_debugalttab.GetBool() )
		{
			Warning( "mat_debugalttab: new gpu_level=%d, old gpu_level=%d, setting bReloadMaterials\n",
				( int )config_internal.gpu_level, ( int )g_config_internal.gpu_level );
		}
		bReloadMaterials = true;
	}

	// generic things that cause us to redownload lightmaps
	if ( config.bAllowCheats != g_config.bAllowCheats )
	{
		if ( mat_debugalttab.GetBool() )
		{
			Warning( "mat_debugalttab: new bAllowCheats=%d, old bAllowCheats=%d, setting bRedownloadLightmaps\n",
				( int )config.bAllowCheats, ( int )g_config.bAllowCheats );
		}
		bRedownloadLightmaps = true;
	}

	// generic things that cause us to redownload textures
	if ( config.bAllowCheats != g_config.bAllowCheats ||
		config.skipMipLevels != g_config.skipMipLevels  ||
		config.nShowMipLevels != g_config.nShowMipLevels  ||
		( config.bCompressedTextures != g_config.bCompressedTextures ) ||
		config.bShowLowResImage != g_config.bShowLowResImage ||
		config.bDrawGray != g_config.bDrawGray
		)
	{
		if ( mat_debugalttab.GetBool() )
		{
			Warning( "mat_debugalttab: setting bRedownloadTextures, recomputeSnapshots, and bResetAnisotropy\n" );
		}
		bRedownloadTextures = true;
		recomputeSnapshots = true;
		bResetAnisotropy = true;
	}		

	if ( config.m_nForceAnisotropicLevel != g_config.m_nForceAnisotropicLevel )
	{
		if( mat_debugalttab.GetBool() )
		{
			Warning( "mat_debugalttab: new m_nForceAnisotropicLevel: %d, old m_nForceAnisotropicLevel: %d, setting bResetAnisotropy and bResetTextureFilter\n",
				( int )config.m_nForceAnisotropicLevel, ( int )g_config.m_nForceAnisotropicLevel );
		}
		bResetAnisotropy = true;
		bResetTextureFilter = true;
	}

	if ( config.m_fMonitorGamma != g_config.m_fMonitorGamma || config.m_fGammaTVRangeMin != g_config.m_fGammaTVRangeMin ||
		config.m_fGammaTVRangeMax != g_config.m_fGammaTVRangeMax ||	config.m_fGammaTVExponent != g_config.m_fGammaTVExponent ||
		config.m_bGammaTVEnabled != g_config.m_bGammaTVEnabled )
	{
		if( mat_debugalttab.GetBool() )
		{
			Warning( "mat_debugalttab: new monitorgamma: %f, old monitorgamma: %f, setting bMonitorGammaChanged\n",
				config.m_fMonitorGamma, g_config.m_fMonitorGamma );
		}
		bMonitorGammaChanged = true;
	}

	if ( config.m_VideoMode.m_Width != g_config.m_VideoMode.m_Width ||
		config.m_VideoMode.m_Height != g_config.m_VideoMode.m_Height ||
		config.m_VideoMode.m_RefreshRate != g_config.m_VideoMode.m_RefreshRate ||
		config.m_nAASamples != g_config.m_nAASamples ||
		config.m_nAAQuality != g_config.m_nAAQuality ||
		config.Windowed() != g_config.Windowed() ||
		config.NoWindowBorder() != g_config.NoWindowBorder() ||
		config.Stencil() != g_config.Stencil() )
	{
		if( mat_debugalttab.GetBool() )
		{
			Warning( "mat_debugalttab: video mode changed for one of various reasons\n" );
		}
		bVideoModeChange = true;
	}

	// Toggle triple buffering
	if ( config.m_bWantTripleBuffered != g_config.m_bWantTripleBuffered )
	{
		// Only force a video mode change if we are fullscreen and vsync'd
		if ( ( !config.Windowed() ) && ( config.WaitForVSync() ) )
		{
			if ( mat_debugalttab.GetBool() )
			{
				Warning( "mat_debugalttab: video mode changed because triple buffering changed\n" );
			}
			bVideoModeChange = true;
		}
	}

	// toggle wait for vsync
	if ( ( !config.Windowed() ) && (config.WaitForVSync() != g_config.WaitForVSync()) )
	{
		if ( mat_debugalttab.GetBool() )
		{
			Warning( "mat_debugalttab: video mode changed due to toggle of wait for vsync\n" );
		}
		bVideoModeChange = true;
	}


	g_config = config;
	g_config_internal = config_internal;

	if ( bRedownloadTextures || bRedownloadLightmaps )
	{
		// Get rid of (&self)?
		ColorSpace::SetGamma( 2.2f, 2.2f, OVERBRIGHT, g_config.bAllowCheats, false );
	}

	// 360 does not support various configuration changes and cannot reload materials
	if ( bResetAnisotropy || recomputeSnapshots || bRedownloadLightmaps ||
		bRedownloadTextures || bResetAnisotropy || bVideoModeChange ||
		bSetStandardVertexShaderConstants || bResetTextureFilter )
	{
		Unlock( hLock );
		self.ForceSingleThreaded();
		hLock = Lock();
	}
	if ( bReloadMaterials )
	{
		if ( mat_debugalttab.GetBool() )
		{
			Warning( "mat_debugalttab: ReloadMaterials\n" );
		}
		ReloadMaterials();
	}

	// 360 does not support various configuration changes and cannot reload textures
	// 360 has no reason to reload textures, it's unnecessary and massively expensive
	// 360 does not use (&self) path as an init affect to get its textures into memory
	if ( bRedownloadTextures )
	{
		if ( mat_debugalttab.GetBool() )
		{
			Warning( "mat_debugalttab: redownloading textures\n" );
		}

		if ( CanDownloadTextures() )
		{
			TextureManager()->RestoreRenderTargets();
			TextureManager()->RestoreNonRenderTargetTextures();
		}
	}
	else if ( bResetTextureFilter )
	{
		if( mat_debugalttab.GetBool() )
		{
			Warning( "mat_debugalttab: ResetTextureFilteringState\n" );
		}
		TextureManager()->ResetTextureFilteringState();
	}

	// Recompute all state snapshots
	if ( recomputeSnapshots )
	{
		if( mat_debugalttab.GetBool() )
		{
			Warning( "mat_debugalttab: RecomputeAllStateSnapshots\n" );
		}
		self.RecomputeAllStateSnapshots();
	}

	if ( bResetAnisotropy )
	{
		if( mat_debugalttab.GetBool() )
		{
			Warning( "mat_debugalttab: SetAnisotropicLevel\n" );
		}
		g_pShaderAPI->SetAnisotropicLevel( config.m_nForceAnisotropicLevel );
	}

	if ( bSetStandardVertexShaderConstants )
	{
		if ( mat_debugalttab.GetBool() )
		{
			Warning( "mat_debugalttab: SetStandardVertexShaderConstants\n" );
		}
		g_pShaderAPI->SetStandardVertexShaderConstants( OVERBRIGHT );
	}

	if ( bMonitorGammaChanged )
	{
		if( mat_debugalttab.GetBool() )
		{
			Warning( "mat_debugalttab: SetHardwareGammaRamp\n" );
		}
		g_pShaderDevice->SetHardwareGammaRamp( config.m_fMonitorGamma, config.m_fGammaTVRangeMin, config.m_fGammaTVRangeMax, 
			config.m_fGammaTVExponent, config.m_bGammaTVEnabled );
	}

	if ( bVideoModeChange )
	{
		if ( mat_debugalttab.GetBool() )
		{
			Warning( "mat_debugalttab: ChangeVideoMode\n" );
		}
		ShaderDeviceInfo_t info;
		ConvertModeStruct( &info, config );
		g_pShaderAPI->ChangeVideoMode( info );
	}

	if ( bForceAltTab )
	{
		// Simulate an Alt-Tab
//		g_pShaderAPI->ReleaseResources();
//		g_pShaderAPI->ReacquireResources();
	}

	Unlock( hLock );
	if ( bVideoModeChange )
	{
		self.ForceSingleThreaded();
	}
	return bRedownloadLightmaps;
}


//-----------------------------------------------------------------------------
// This is called when the config changes
//-----------------------------------------------------------------------------
bool IMaterialSystem::UpdateConfig( bool forceUpdate )
{
	auto &self = Self( this );
	int nUpdateFlags = 0;
	if ( g_pCVar && g_pCVar->HasQueuedMaterialThreadConVarSets() )
	{
		self.ForceSingleThreaded();
		nUpdateFlags = g_pCVar->ProcessQueuedMaterialThreadConVarSets();
	}

	MaterialSystem_Config_t config = g_config;
#ifndef DEDICATED
	self.ReadConfigFromConVars( &config );
#endif
	return OverrideConfig( config, forceUpdate );
}



void IMaterialSystem::ReleaseResources()
{
	if ( mat_debugalttab.GetBool() )
	{
		Warning( "mat_debugalttab: CMaterialSystem::ReleaseResources\n" );
	}
	g_pShaderDevice->ReleaseResources();
}

void IMaterialSystem::ReacquireResources()
{
	if ( mat_debugalttab.GetBool() )
	{
		Warning( "mat_debugalttab: CMaterialSystem::ReacquireResources\n" );
	}
	g_pShaderDevice->ReacquireResources();
}


//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
bool IMaterialSystem::OnDrawMesh( IMesh *pMesh, int firstIndex, int numIndices )
{
	auto &self = Self( this );
	return self.GetRenderContextInternal()->OnDrawMesh( pMesh, firstIndex, numIndices );
}

bool IMaterialSystem::OnDrawMesh( IMesh *pMesh, CPrimList *pLists, int nLists )
{
	auto &self = Self( this );
	return self.GetRenderContextInternal()->OnDrawMesh( pMesh, pLists, nLists );
}

bool IMaterialSystem::OnDrawMeshModulated( IMesh *pMesh, const Vector4D &diffuseModulation, int firstIndex, int numIndices )
{
	auto &self = Self( this );
	return self.GetRenderContextInternal()->OnDrawMeshModulated( pMesh, diffuseModulation, firstIndex, numIndices );
}

void IMaterialSystem::OnThreadEvent( uint32 threadEvent )
{
	auto &self = Self( this );
	self.m_threadEvents.push_back( threadEvent );
}


//-----------------------------------------------------------------------------
// Creates a procedural texture
//-----------------------------------------------------------------------------
ITexture *IMaterialSystem::CreateProceduralTexture( 
	const char			*pTextureName, 
	const char			*pTextureGroupName, 
	int					w, 
	int					h, 
	ImageFormat			fmt, 
	int					nFlags )
{
	ITexture* pTex = TextureManager()->CreateProceduralTexture( pTextureName, pTextureGroupName, w, h, 1, fmt, nFlags );
	return pTex;
}

	
//-----------------------------------------------------------------------------
// Create new materials	(currently only used by the editor!)
//-----------------------------------------------------------------------------
IMaterial *IMaterialSystem::CreateMaterial( const char *pMaterialName, KeyValues *pVMTKeyValues )
{
	// For not, just create a material with no default settings
	IMaterial* pMaterial = IMaterial::CreateMaterial( pMaterialName, TEXTURE_GROUP_OTHER, pVMTKeyValues );
	pMaterial->IncrementReferenceCount();
	AddMaterialToMaterialList( pMaterial );
	return pMaterial;
}


//-----------------------------------------------------------------------------
// Finds or creates a procedural material
//-----------------------------------------------------------------------------
IMaterial *IMaterialSystem::FindProceduralMaterial( const char *pMaterialName, const char *pTextureGroupName, KeyValues *pVMTKeyValues )
{
	auto &self = Self( this );
	ks::ScratchArena<> scratch;
	// We need lower-case symbols for (&self) to work
	int nLen = V_strlen( pMaterialName ) + 1;
	char *pTemp = (char*)scratch.AllocBytes( nLen );
	V_strncpy( pTemp, pMaterialName, nLen );
	V_strlower( pTemp );
	V_FixSlashes( pTemp, '/' );

	// 'true' causes the search to find procedural materials
	IMaterial *pMaterial = self.m_MaterialDict.FindMaterial( pTemp, true );
	if ( pMaterial )
	{
		if ( pVMTKeyValues != nullptr )
		{
			pVMTKeyValues->deleteThis();
		}
	}
	else
	{
		if ( pVMTKeyValues != nullptr )
		{
			pMaterial = IMaterial::CreateMaterial( pMaterialName, pTextureGroupName, pVMTKeyValues );
			AddMaterialToMaterialList( static_cast<IMaterial*>( pMaterial ) );
		}
		else
		{
			pMaterial = g_pErrorMaterial;
		}
	}

	return pMaterial;
}


//-----------------------------------------------------------------------------
// Search by name
//-----------------------------------------------------------------------------
IMaterial* IMaterialSystem::FindMaterial( char const *pMaterialName, const char *pTextureGroupName, bool bComplain, const char *pComplainPrefix )
{
	auto &self = Self( this );
	ks::ScratchArena<> scratch;
	if ( g_pResourceAccessControl )
	{
		if ( !g_pResourceAccessControl->IsAccessAllowed( RESOURCE_MATERIAL, pMaterialName ) )
			return g_pErrorMaterial;
	}

	if ( !pMaterialName )
	{
		return g_pErrorMaterial;
	}

	// We need lower-case symbols for (&self) to work
	int nLen = V_strlen( pMaterialName ) + 1;
	char *pFixedNameTemp = (char*)scratch.AllocBytes( nLen );
	char *pTemp = (char*)scratch.AllocBytes( nLen );
	V_strncpy( pFixedNameTemp, pMaterialName, nLen );
	V_strlower( pFixedNameTemp );
	// strip extensions needs correct slashing for the OS, so fix it up early for Posix
	V_FixSlashes( pFixedNameTemp, '/' );
	V_StripExtension( pFixedNameTemp, pTemp, nLen );
	
	contract_assert( nLen >= V_strlen( pTemp ) + 1 );

	IMaterial *pExistingMaterial = self.m_MaterialDict.FindMaterial( pTemp, false );	// 'false' causes the search to find only file-created materials

	if ( pExistingMaterial )
		return pExistingMaterial;

//	if ( !self.m_MaterialDict.IsMissing(pTemp) )
	{
		// It hasn't been seen yet, so let's check to see if it's in the filesystem.
		nLen = V_strlen( "materials/" ) + V_strlen( pTemp ) + V_strlen( ".vmt" ) + 1;
		char *vmtName = (char *)scratch.AllocBytes( nLen );

		// Check to see if (&self) is a UNC-specified material name
		bool bIsUNC = pTemp[0] == '/' && pTemp[1] == '/' && pTemp[2] != '/';
		if ( !bIsUNC )
		{
			V_strncpy( vmtName, "materials/", nLen );
			V_strncat( vmtName, pTemp, nLen, COPY_ALL_CHARACTERS );
		}
		else
		{
			V_strncpy( vmtName, pTemp, nLen );
		}

		//V_strncat( vmtName, ".vmt", nLen, COPY_ALL_CHARACTERS );
		contract_assert( nLen >= (int)V_strlen( vmtName ) + 1 );

		std::vector< FileNameHandle_t > includes;
		KeyValues *pKeyValues = new KeyValues("vmt");
		KeyValues *pPatchKeyValues = new KeyValues( "vmt_patches" );
		if ( !LoadVMTFile( *pKeyValues, *pPatchKeyValues, vmtName, true, &includes ) )
		{
			pKeyValues->deleteThis();
			pKeyValues = nullptr;
			pPatchKeyValues->deleteThis();
			pPatchKeyValues = nullptr;
		}
		else
		{
			char *matNameWithExtension;
			nLen = V_strlen( pTemp ) + V_strlen( ".vmt" ) + 1;
			matNameWithExtension = (char *)scratch.AllocBytes( nLen );
			V_strncpy( matNameWithExtension, pTemp, nLen );
			V_strncat( matNameWithExtension, ".vmt", nLen, COPY_ALL_CHARACTERS );

			IMaterial *pMat = nullptr;
			if ( !V_stricmp( pKeyValues->GetName(), "subrect" ) )
			{
				pMat = self.m_MaterialDict.AddMaterialSubRect( matNameWithExtension, pTextureGroupName, pKeyValues, pPatchKeyValues );
			}
			else
			{
				pMat = self.m_MaterialDict.AddMaterial( matNameWithExtension, pTextureGroupName );
				if ( g_pShaderDevice->IsUsingGraphics() )
				{
					if ( !bIsUNC )
					{
						self.m_pForcedTextureLoadPathID = "GAME";
					}
					pMat->PrecacheVars( pKeyValues, pPatchKeyValues, &includes );
					self.m_pForcedTextureLoadPathID = nullptr;
				}
			}
			pKeyValues->deleteThis();
			pPatchKeyValues->deleteThis();
			return pMat;
		}

		if ( bComplain )
		{
			contract_assert( pTemp );

			// convert to lowercase
			nLen = V_strlen(pTemp) + 1 ;
			char *name = (char*)scratch.AllocBytes( nLen );
			V_strncpy( name, pTemp, nLen );
			V_strlower( name );

			if ( self.m_MaterialDict.NoteMissing( name ) )
			{
				if ( pComplainPrefix )
				{
					DevWarning( "%s", pComplainPrefix );
				}
				DevWarning( "material \"%s\" not found.\n", name );
			}
		}
	}

	return g_pErrorMaterial;
}

bool IMaterialSystem::LoadKeyValuesFromVMTFile( KeyValues &vmtKeyValues, const char *pMaterialName, bool bUsesUNCFilename )
{
	std::vector< FileNameHandle_t > includes;
	KeyValues *pPatchKeyValues = new KeyValues( "vmt_patches" );

	bool bResult = LoadVMTFile( vmtKeyValues, *pPatchKeyValues, pMaterialName, bUsesUNCFilename, &includes );

	// we don't need these, they were applied to vmtKeyValues
	pPatchKeyValues->deleteThis();
	pPatchKeyValues = nullptr;

	return bResult;
}

static char const *TextureAliases[] = 
{
	// this table is only here for backwards compatibility where a render target change was made,
	// and we wish to redirect an existing old client.dll for hl2 to reference this texture. It's
	// not meant as a general texture aliasing system.
	"_rt_FullFrameFB1", "_rt_FullScreen"
};

ITexture *IMaterialSystem::FindTexture( char const *pTextureName, const char *pTextureGroupName, bool bComplain /* = false */, int nAdditionalCreationFlags /* = 0 */ )
{
	ITexture *pTexture = TextureManager()->FindOrLoadTexture( pTextureName, pTextureGroupName, nAdditionalCreationFlags );
	contract_assert( pTexture );
	if ( pTexture->IsError() && !CommandLine()->HasParm( "-textmode" ) )
	{
		for ( int i=0; i<NELEMS( TextureAliases ); i+=2 )
		{
			if ( !V_stricmp( pTextureName, TextureAliases[i] ) )
			{
				return FindTexture( TextureAliases[i+1], pTextureGroupName, bComplain, nAdditionalCreationFlags );
			}
		}
		if ( bComplain )
		{
			DevWarning( "Texture '%s' not found.\n", pTextureName );
		}
	}

	return pTexture;
}

bool IMaterialSystem::IsTextureLoaded( char const* pTextureName ) const
{
	return TextureManager()->IsTextureLoaded( pTextureName );
}

bool IMaterialSystem::GetTextureInformation( char const *szTextureName, MaterialTextureInfo_t &info ) const
{
	return TextureManager()->GetTextureInformation( szTextureName, info );
}

void IMaterialSystem::AddTextureAlias( const char *pAlias, const char *pRealName )
{
	TextureManager()->AddTextureAlias( pAlias, pRealName );
}

void IMaterialSystem::RemoveTextureAlias( const char *pAlias )
{
	TextureManager()->RemoveTextureAlias( pAlias );
}

void IMaterialSystem::SetExcludedTextures( const char *pScriptName, bool bUsingWeaponModelCache )
{
	TextureManager()->SetExcludedTextures( pScriptName, bUsingWeaponModelCache );
}

void IMaterialSystem::UpdateExcludedTextures( void )
{
	auto &self = Self( this );
	TextureManager()->UpdateExcludedTextures();

	// Have to re-setup the representative textures since they may have been removed out from under us by the queued loader.
	for ( MaterialHandle_t i = FirstMaterial(); i != InvalidMaterial(); i = NextMaterial( i ) )
	{
		self.GetMaterialInternal( i )->FindRepresentativeTexture();
		self.GetMaterialInternal( i )->PrecacheMappingDimensions();
	}
}

void IMaterialSystem::ClearForceExcludes( void )
{
	TextureManager()->ClearForceExcludes();
}

//-----------------------------------------------------------------------------
// Recomputes state snapshots for all materials
//-----------------------------------------------------------------------------
void CMaterialSystem::RecomputeAllStateSnapshots()
{
	g_pShaderAPI->ClearSnapshots();
	for (MaterialHandle_t i = FirstMaterial(); i != InvalidMaterial(); i = NextMaterial(i) )
	{
		GetMaterialInternal(i)->RecomputeStateSnapshotsImmediate();
	}
	g_pShaderAPI->ResetRenderState();
}


//-----------------------------------------------------------------------------
// Uncache all materials
//-----------------------------------------------------------------------------
void IMaterialSystem::UncacheAllMaterials()
{
	auto &self = Self( this );
	MaterialLock_t hLock = Lock();
	Flush( true );

	for ( MaterialHandle_t i = FirstMaterial(); i != InvalidMaterial(); i = NextMaterial( i ) )
	{
		contract_assert( self.GetMaterialInternal(i)->GetReferenceCount() >= 0 );
		self.GetMaterialInternal(i)->Uncache();
	}
	TextureManager()->RemoveUnusedTextures();
	Unlock( hLock );
}


//-----------------------------------------------------------------------------
// Uncache unused materials
//-----------------------------------------------------------------------------
void IMaterialSystem::UncacheUnusedMaterials( bool bRecomputeStateSnapshots )
{
	auto &self = Self( this );
	MaterialLock_t hLock = Lock();
	Flush( true );

	// We need two loops to make sure we don't reset the snapshots if nothing got removed,
	// otherwise the snapshot recomputation is expensive and avoided at load time
	bool bDidUncacheMaterial = false;
	for ( MaterialHandle_t i = FirstMaterial(); i != InvalidMaterial(); i = NextMaterial(i) )
	{
		IMaterial *pMatInternal = self.GetMaterialInternal( i );
		contract_assert( pMatInternal->GetReferenceCount() >= 0 );
		if ( pMatInternal->GetReferenceCount() <= 0 )
		{
			bDidUncacheMaterial = true;
			pMatInternal->Uncache();
		}
	}


	if ( bDidUncacheMaterial && bRecomputeStateSnapshots )
	{
		// Clear the state snapshots since we are going to rebuild all of them.
		g_pShaderAPI->ClearSnapshots();
		g_pShaderAPI->ClearVertexAndPixelShaderRefCounts();

		for ( MaterialHandle_t i = FirstMaterial(); i != InvalidMaterial(); i = NextMaterial(i) )
		{
			IMaterial *pMatInternal = self.GetMaterialInternal(i);
			if ( pMatInternal->GetReferenceCount() > 0 )
			{
				// Recompute the state snapshots for the materials that we are keeping
				// since we blew all of them away above.
				pMatInternal->RecomputeStateSnapshotsImmediate();
			}
		}
		g_pShaderAPI->PurgeUnusedVertexAndPixelShaders();
	}

	if ( bRecomputeStateSnapshots )
	{
		// kick out all per material context datas
		for( MaterialHandle_t i = self.m_MaterialDict.FirstMaterial(); i != self.m_MaterialDict.InvalidMaterial(); i = self.m_MaterialDict.NextMaterial( i ) )
		{
			self.GetMaterialInternal(i)->ClearContextData();
		}
	}

	TextureManager()->RemoveUnusedTextures();
	Unlock( hLock );
}


//-----------------------------------------------------------------------------
// Release temporary HW memory...
//-----------------------------------------------------------------------------
void IMaterialSystem::ResetTempHWMemory( bool bExitingLevel )
{
	g_pShaderAPI->DestroyVertexBuffers( bExitingLevel );
	TextureManager()->ReleaseTempRenderTargetBits();
}

//-----------------------------------------------------------------------------
// Get GPU memory usage stats
//-----------------------------------------------------------------------------
void IMaterialSystem::GetGPUMemoryStats( GPUMemoryStats &stats )
{
	g_pShaderAPI->GetGPUMemoryStats( stats );
}

bool CMaterialSystem::IsLevelLoadingComplete() const
{
	return m_bLevelLoadingComplete;
}

void CMaterialSystem::OnAsyncTextureDataComplete( AsyncTextureContext_t *pContext, void *pData, int nNumReadBytes, AsyncTextureLoadError_t loadError )
{
	// queue the async loaded texture data, cannot deal with update the texture data until end-of-frame on the main thread
	AsyncTextureLoad_t textureLoad;
	textureLoad.m_pContext = pContext;
	textureLoad.m_pData = pData;
	textureLoad.m_nNumReadBytes = nNumReadBytes;
	textureLoad.m_LoadError = loadError;
	m_QueuedAsyncTextureLoads.PushItem( textureLoad ); 
}

void CMaterialSystem::ServiceAsyncTextureLoads()
{
	if ( !m_QueuedAsyncTextureLoads.Count() && !m_pActiveAsyncTextureLoad )
	{
		// nothing to do
		return;
	}

	// We don't necessarily process all the elements in the queue in order to avoid
	// large spikes on the main thread
	// Spreading the cost of creating the async textures across multiple frames

	double flStartTime = Plat_FloatTime();
	float flRemainingMaxTimeMs = mat_async_tex_maxtime_ms.GetFloat();


	// Resume FinishAsyncDownload() that was interrupted on the previous frame
	// Need to do it first (before processing any other async textures from the queue)
	// otherwise the VTF texture created on the previous frame will be invalid !
	if ( m_pActiveAsyncTextureLoad )
	{
		m_pActiveAsyncTextureLoad->m_pContext->m_pTexture->FinishAsyncDownload(
			m_pActiveAsyncTextureLoad->m_pContext,
			m_pActiveAsyncTextureLoad->m_pData,
			m_pActiveAsyncTextureLoad->m_nNumReadBytes,
			!m_bLevelLoadingComplete || (m_pActiveAsyncTextureLoad->m_LoadError != ASYNCTEXTURE_LOADERROR_NONE),
			flRemainingMaxTimeMs );

		m_pActiveAsyncTextureLoad = nullptr;

		// Limit the amount of time spent creating D3D resources
		float flElapsedMs = (Plat_FloatTime() - flStartTime) * 1000.0f;
		flRemainingMaxTimeMs = mat_async_tex_maxtime_ms.GetFloat() - flElapsedMs;
		if (flRemainingMaxTimeMs < 0.0f)
		{
			return;
		}
	}

	// async texture loads are only valid AFTER the level has completed loading
	// abort data incorrectly delivered during loading or on any data error
	while ( m_QueuedAsyncTextureLoads.PopItem( &m_AsyncTextureLoad ) )
	{		
		bool bDownloadCompleted = m_AsyncTextureLoad.m_pContext->m_pTexture->FinishAsyncDownload( 
			m_AsyncTextureLoad.m_pContext,
			m_AsyncTextureLoad.m_pData, 
			m_AsyncTextureLoad.m_nNumReadBytes, 
			!m_bLevelLoadingComplete || ( m_AsyncTextureLoad.m_LoadError != ASYNCTEXTURE_LOADERROR_NONE ),
			flRemainingMaxTimeMs );

		if ( !bDownloadCompleted )
		{
			// FinishAsyncDownload has been interrupted and need to resume at the next frame
			m_pActiveAsyncTextureLoad = &m_AsyncTextureLoad;
			break;
		}
		else
		{
			m_pActiveAsyncTextureLoad = nullptr;
		}

		// Limit the amount of time spent creating D3D resources
		float flElapsedMs = ( Plat_FloatTime() - flStartTime ) * 1000.0f;
		flRemainingMaxTimeMs = mat_async_tex_maxtime_ms.GetFloat() - flElapsedMs;
		if ( flRemainingMaxTimeMs < 0.0f )
		{
			break;
		}
	}
}

//#define SPEW_SERVICE_END_FRAME_TIME
void CMaterialSystem::ServiceEndFramePriorToNextContext()
{

	// All these callers are highly specialized handlers aware of
	// this precise calling state. These handlers all need to perform some
	// operation that must be on the main thread while no rendering
	// is concurrent.
	bool bDataProcessed = false;

	volatile int nLastCallIndex;
	volatile EndFramePriorToNextContextFunc_t pLastCallSite;

	for ( int i = 0; i < std::ssize( m_EndFramePriorToNextContextFunc ); ++i )
	{
		nLastCallIndex = i;
		pLastCallSite = m_EndFramePriorToNextContextFunc[ i ];

		bDataProcessed |= m_EndFramePriorToNextContextFunc[ i ]();
	}

	if ( !bDataProcessed )
	{
		// Because this is at the main thread frame boundary, the async texture loading can simply be delayed until the next frame,
		// to lighten the amount of a burst of main thread work. The async texture loading is tolerant of getting delayed because
		// it's only driving a resident texture to a higher/lower resolution. This is more of a specific assist because the above caller
		// is known to be the modelloader handling of weapon meshes eviction/restore.
		ServiceAsyncTextureLoads();
	}

	bool bDeviceReady = g_pShaderAPI->CanDownloadTextures();

	if ( m_bDeferredMaterialReload && bDeviceReady)
	{
		m_bDeferredMaterialReload = false;
		char *pReloadSubString = m_pSubString;
		m_pSubString = nullptr;
		ReloadMaterials( pReloadSubString );
		if ( pReloadSubString )
		{
			g_pMemAlloc->Free( pReloadSubString );
		}
	}


}

//-----------------------------------------------------------------------------
// Cache used materials
//-----------------------------------------------------------------------------
void IMaterialSystem::CacheUsedMaterials( )
{
	auto &self = Self( this );
	IMatRenderContext *pRenderContext = self.GetRenderContextInternal();
	pRenderContext->EvictManagedResources();

	for (MaterialHandle_t i = FirstMaterial(); i != InvalidMaterial(); i = NextMaterial(i) )
	{
		IMaterial* pMat = self.GetMaterialInternal(i);
		contract_assert( pMat->GetReferenceCount() >= 0 );


		if( pMat->GetReferenceCount() > 0 )
		{
			pMat->Precache();
		}
	}
	if( mat_forcemanagedtextureintohardware.GetBool() )
	{
		TextureManager()->ForceAllTexturesIntoHardware();
	}
}

//-----------------------------------------------------------------------------
// Reloads textures + materials
//-----------------------------------------------------------------------------
void IMaterialSystem::ReloadTextures( void )
{
	auto &self = Self( this );
	self.ForceSingleThreaded();
	// 360 should not have gotten here

	TextureManager()->RestoreRenderTargets();
	TextureManager()->RestoreNonRenderTargetTextures();
}

void IMaterialSystem::ReloadMaterials( const char *pSubString )
{
	auto &self = Self( this );
	bool bDeviceReady = g_pShaderAPI->CanDownloadTextures();

	if ( !bDeviceReady )
	{
		if ( self.m_bDeferredMaterialReload && !self.m_pSubString )
			return;	// ignore request, all materials already pending a reload (otherwise malicious user can request only a subset of materials to reload)

		if ( self.m_pSubString )
		{
			g_pMemAlloc->Free( self.m_pSubString );
			self.m_pSubString = nullptr;
		}
		if ( pSubString )
		{
			self.m_pSubString = MemAlloc_StrDup( pSubString );
		}
		self.m_bDeferredMaterialReload = true;
		return;
	}

	self.ForceSingleThreaded();
	bool bVertexFormatChanged = false;
	if( pSubString == nullptr )
	{
		bVertexFormatChanged = true;
		UncacheAllMaterials();
		CacheUsedMaterials();
	}
	else
	{
		Flush( false );
	
		char const chMultiDelim = '*';
		std::vector< char > arrSearchSubString;
		std::vector< char const * > arrSearchItems;

		if ( std::strchr( pSubString, chMultiDelim ) )
		{
			arrSearchSubString.assign( std::strlen( pSubString ) + 1, {} );
			std::strcpy( arrSearchSubString.data(), pSubString );
			for ( char * pch = arrSearchSubString.data(); pch; )
			{
				char *pchEnd = strchr( pch, chMultiDelim );
				pchEnd ? *( pchEnd ++ ) = 0 : 0;
				arrSearchItems.push_back( pch );
				pch = pchEnd;
			}
		}

		for (MaterialHandle_t i = FirstMaterial(); i != InvalidMaterial(); i = NextMaterial(i) )
		{
			if( self.GetMaterialInternal(i)->GetReferenceCount() <= 0 )
				continue;

			char const *szMatName = self.GetMaterialInternal(i)->GetName();
			
			if ( std::ssize( arrSearchItems ) > 1 )
			{
				bool bMatched = false;
				
				for ( int k = 0; !bMatched && ( k < std::ssize( arrSearchItems ) ); ++ k )
					if( V_stristr( szMatName, arrSearchItems[k] ) )
						bMatched = true;
				
				if ( !bMatched )
					continue;
			}
			else
			{
				if( !V_stristr( szMatName, pSubString ) )
					continue;
			}

			if ( !self.GetMaterialInternal(i)->IsPrecached() )
			{
				if ( self.GetMaterialInternal(i)->IsPrecachedVars() )
				{
					self.GetMaterialInternal(i)->Uncache( );
				}
			}
			else
			{
				VertexFormat_t oldVertexFormat = self.GetMaterialInternal(i)->GetVertexFormat();
				self.GetMaterialInternal(i)->Uncache();
				self.GetMaterialInternal(i)->Precache();
				self.GetMaterialInternal(i)->ReloadTextures();
				if( self.GetMaterialInternal(i)->GetVertexFormat() != oldVertexFormat )
				{
					bVertexFormatChanged = true;
				}
			}
		}
	}

	if( bVertexFormatChanged )
	{
		// Reloading materials could cause a vertex format change, so
		// we need to release and restore
		// NOTE: Not calling ReleaseShaderObjects/RestoreShaderObjects
		// because we don't want to free anything other than vbs
		// FIXME: Should I add a flags to the release func? Probably.
		ReleaseShaderObjects( MATERIAL_RESTORE_VERTEX_FORMAT_CHANGED );
		RestoreShaderObjects( MATERIAL_RESTORE_VERTEX_FORMAT_CHANGED );
	}
}

constexpr auto NOMINAL_LIGHTMAP = 1.0f;
//-----------------------------------------------------------------------------
// Allocates the standard textures used by the material system
//-----------------------------------------------------------------------------
void CMaterialSystem::AllocateStandardTextures()
{
	if ( m_StandardTexturesAllocated )
		return;

	m_StandardTexturesAllocated = true;

	// This texture is where subdivision patch list goes

	float nominal_lightmap_value = NOMINAL_LIGHTMAP;
	if ( HardwareConfig()->GetHDRType() == HDR_TYPE_INTEGER )
	{
		nominal_lightmap_value = NOMINAL_LIGHTMAP/16.0;
	}

	unsigned char texel[4];
	texel[3] = 255;

	// using a pixel writer to hide platform endian issues
	// the PC passes through, the 360 has endian swapped formats
	// NOTE: the IMAGE_FORMAT_BGRA8888 is used when expecting a IMAGE_FORMAT_BGRX8888 to ensure the alpha component gets converted/swapped
	CPixelWriter pixelWriter;
	unsigned char outTexel[4];

	int tcFlags = TEXTURE_CREATE_MANAGED;
	int tcFlagsSRGB = TEXTURE_CREATE_MANAGED | TEXTURE_CREATE_SRGB;

	// allocate a black single texel texture
	m_BlackTextureHandle = g_pShaderAPI->CreateTexture( 1, 1, 1, IMAGE_FORMAT_BGRX8888, 1, 1, tcFlags, "[BLACK_TEXID]", TEXTURE_GROUP_OTHER );
	g_pShaderAPI->ModifyTexture( m_BlackTextureHandle );
	g_pShaderAPI->TexMinFilter( SHADER_TEXFILTERMODE_LINEAR );
	g_pShaderAPI->TexMagFilter( SHADER_TEXFILTERMODE_LINEAR );
	texel[0] = texel[1] = texel[2] = 0;
	pixelWriter.SetPixelMemory( IMAGE_FORMAT_BGRA8888, outTexel, 0 );
	pixelWriter.WritePixelNoAdvance( texel[0], texel[1], texel[2], texel[3] );
	g_pShaderAPI->TexImage2D( 0, 0, IMAGE_FORMAT_BGRX8888, 0, 1, 1, IMAGE_FORMAT_BGRX8888, false, outTexel );
	g_pShaderAPI->SetStandardTextureHandle( TEXTURE_BLACK, m_BlackTextureHandle );

	// allocate a fully white single texel texture
	m_WhiteTextureHandle = g_pShaderAPI->CreateTexture( 1, 1, 1, IMAGE_FORMAT_BGRX8888, 1, 1, tcFlags, "[WHITE_TEXID]", TEXTURE_GROUP_OTHER );
	g_pShaderAPI->ModifyTexture( m_WhiteTextureHandle );
	g_pShaderAPI->TexMinFilter( SHADER_TEXFILTERMODE_LINEAR );
	g_pShaderAPI->TexMagFilter( SHADER_TEXFILTERMODE_LINEAR );
	texel[0] = texel[1] = texel[2] = 255;
	pixelWriter.SetPixelMemory( IMAGE_FORMAT_BGRA8888, outTexel, 0 );
	pixelWriter.WritePixelNoAdvance( texel[0], texel[1], texel[2], texel[3] );
	g_pShaderAPI->TexImage2D( 0, 0, IMAGE_FORMAT_BGRX8888, 0, 1, 1, IMAGE_FORMAT_BGRX8888, false, outTexel );
	g_pShaderAPI->SetStandardTextureHandle( TEXTURE_WHITE, m_WhiteTextureHandle );

	// allocate a grey single texel texture with an alpha of zero (for mat_fullbright 2)
	m_GreyTextureHandle = g_pShaderAPI->CreateTexture( 1, 1, 1, IMAGE_FORMAT_BGRX8888, 1, 1, tcFlagsSRGB, "[GREY_TEXID]", TEXTURE_GROUP_OTHER );
	g_pShaderAPI->ModifyTexture( m_GreyTextureHandle );
	g_pShaderAPI->TexMinFilter( SHADER_TEXFILTERMODE_LINEAR );
	g_pShaderAPI->TexMagFilter( SHADER_TEXFILTERMODE_LINEAR );
	texel[0] = texel[1] = texel[2] = 128;
	texel[3] = 255; // needs to be 255 so that mat_fullbright 2 stuff isn't translucent.
	pixelWriter.SetPixelMemory( IMAGE_FORMAT_BGRA8888, outTexel, 0 );
	pixelWriter.WritePixelNoAdvance( texel[0], texel[1], texel[2], texel[3] );
	g_pShaderAPI->TexImage2D( 0, 0, IMAGE_FORMAT_BGRX8888, 0, 1, 1, IMAGE_FORMAT_BGRX8888, false, outTexel );
	g_pShaderAPI->SetStandardTextureHandle( TEXTURE_GREY, m_GreyTextureHandle );

	// allocate a grey single texel texture with an alpha of zero (for mat_fullbright 2)
	m_GreyAlphaZeroTextureHandle = g_pShaderAPI->CreateTexture( 1, 1, 1, IMAGE_FORMAT_RGBA8888, 1, 1, tcFlagsSRGB, "[GREYALPHAZERO_TEXID]", TEXTURE_GROUP_OTHER );
	g_pShaderAPI->ModifyTexture( m_GreyAlphaZeroTextureHandle );
	g_pShaderAPI->TexMinFilter( SHADER_TEXFILTERMODE_LINEAR );
	g_pShaderAPI->TexMagFilter( SHADER_TEXFILTERMODE_LINEAR );
	texel[0] = texel[1] = texel[2] = 128;
	texel[3] = 0; // needs to be 0 so that self-illum doens't affect mat_fullbright 2
	pixelWriter.SetPixelMemory( IMAGE_FORMAT_BGRA8888, outTexel, 0 );
	pixelWriter.WritePixelNoAdvance( texel[0], texel[1], texel[2], texel[3] );
	g_pShaderAPI->TexImage2D( 0, 0, IMAGE_FORMAT_BGRX8888, 0, 1, 1, IMAGE_FORMAT_RGBA8888, false, outTexel );
	texel[3] = 255; // set back to default value so we don't affect the rest of this code.
	g_pShaderAPI->SetStandardTextureHandle( TEXTURE_GREY_ALPHA_ZERO, m_GreyAlphaZeroTextureHandle );

	// allocate a black single texel texture with an alpha of zero ( for paintmap not allocated or not enabled )
	m_BlackAlphaZeroTextureHandle = g_pShaderAPI->CreateTexture( 1, 1, 1, IMAGE_FORMAT_RGBA8888, 1, 1, tcFlags, "[BLACKALPHAZERO_TEXID]", TEXTURE_GROUP_OTHER );
	g_pShaderAPI->ModifyTexture( m_BlackAlphaZeroTextureHandle );
	g_pShaderAPI->TexMinFilter( SHADER_TEXFILTERMODE_LINEAR );
	g_pShaderAPI->TexMagFilter( SHADER_TEXFILTERMODE_LINEAR );
	texel[0] = texel[1] = texel[2] = texel[3] = 0;
	pixelWriter.SetPixelMemory( IMAGE_FORMAT_BGRA8888, outTexel, 0 );
	pixelWriter.WritePixelNoAdvance( texel[0], texel[1], texel[2], texel[3] );
	g_pShaderAPI->TexImage2D( 0, 0, IMAGE_FORMAT_BGRX8888, 0, 1, 1, IMAGE_FORMAT_RGBA8888, false, outTexel );
	texel[3] = 255; // set back to default value so we don't affect the rest of this code.
	g_pShaderAPI->SetStandardTextureHandle( TEXTURE_GREY_ALPHA_ZERO, m_BlackAlphaZeroTextureHandle );

	// allocate a white, single texel texture for the fullbright lightmap
	// note: make sure and redo this when changing gamma, etc.
	// don't mipmap lightmaps
	// 360 expects RGBE encoded lightmaps, PC does not
	ImageFormat targetFormat  = false ? IMAGE_FORMAT_BGRA8888 : IMAGE_FORMAT_BGRX8888;
	m_FullbrightLightmapTextureHandle = g_pShaderAPI->CreateTexture( 1, 1, 1, targetFormat, 1, 1, tcFlagsSRGB, "[FULLBRIGHT_LIGHTMAP_TEXID]", TEXTURE_GROUP_LIGHTMAP );
	g_pShaderAPI->ModifyTexture( m_FullbrightLightmapTextureHandle );
	g_pShaderAPI->TexMinFilter( SHADER_TEXFILTERMODE_LINEAR );
	g_pShaderAPI->TexMagFilter( SHADER_TEXFILTERMODE_LINEAR );
	pixelWriter.SetPixelMemory( IMAGE_FORMAT_BGRA8888, outTexel, 0 );
	if ( HardwareConfig()->GetHDREnabled() )
	{
		// We use 4.12 fixed point lightmaps on all platforms currently.
		// Since we are using an eight-bit texture, here, the closest representation to one is:
		// ~( 1.0/16.0 * 255 )
		texel[0] = texel[1] = texel[2] = clamp( 256.0f / g_pShaderAPI->GetLightMapScaleFactor(), 0, 255 );
	}
	else
	{
		float tmpVect[3] = { nominal_lightmap_value, nominal_lightmap_value, nominal_lightmap_value };
		ColorSpace::LinearToLightmap( texel, tmpVect );
	}
	pixelWriter.WritePixelNoAdvance( texel[0], texel[1], texel[2], texel[3] );
	g_pShaderAPI->TexImage2D( 0, 0, targetFormat, 0, 1, 1, targetFormat, false, outTexel );

	// allocate a single texel flat normal texture
	m_FlatNormalTextureHandle = g_pShaderAPI->CreateTexture( 1, 1, 1, IMAGE_FORMAT_BGRX8888, 1, 1, tcFlags, "[FLAT_NORMAL_TEXTURE]", TEXTURE_GROUP_OTHER );
	g_pShaderAPI->ModifyTexture( m_FlatNormalTextureHandle );
	g_pShaderAPI->TexMinFilter( SHADER_TEXFILTERMODE_LINEAR );
	g_pShaderAPI->TexMagFilter( SHADER_TEXFILTERMODE_LINEAR );
	texel[0] = 127; // R
	texel[1] = 127; // G
	texel[2] = 255; // B
	// using pixel writer to hide platform endian issues
	pixelWriter.SetPixelMemory( IMAGE_FORMAT_BGRA8888, outTexel, 0 );
	pixelWriter.WritePixelNoAdvance( texel[0], texel[1], texel[2], texel[3] );
	g_pShaderAPI->TexImage2D( 0, 0, IMAGE_FORMAT_BGRX8888, 0, 1, 1, IMAGE_FORMAT_BGRX8888, false, outTexel );
	g_pShaderAPI->SetStandardTextureHandle( TEXTURE_NORMALMAP_FLAT, m_FlatNormalTextureHandle );

	// allocate a single texel flat normal ssbump texture
	m_FlatSSBumpTextureHandle = g_pShaderAPI->CreateTexture( 1, 1, 1, IMAGE_FORMAT_BGRX8888, 1, 1, tcFlags, "[FLAT_SSBUMP_TEXTURE]", TEXTURE_GROUP_OTHER );
	g_pShaderAPI->ModifyTexture( m_FlatSSBumpTextureHandle );
	g_pShaderAPI->TexMinFilter( SHADER_TEXFILTERMODE_LINEAR );
	g_pShaderAPI->TexMagFilter( SHADER_TEXFILTERMODE_LINEAR );
	texel[0] = 85; // 1/3*255
	texel[1] = 85; // 1/3*255
	texel[2] = 85; // 1/3*255
	// using pixel writer to hide platform endian issues
	pixelWriter.SetPixelMemory( IMAGE_FORMAT_BGRA8888, outTexel, 0 );
	pixelWriter.WritePixelNoAdvance( texel[0], texel[1], texel[2], texel[3] );
	g_pShaderAPI->TexImage2D( 0, 0, IMAGE_FORMAT_BGRX8888, 0, 1, 1, IMAGE_FORMAT_BGRX8888, false, outTexel );
	g_pShaderAPI->SetStandardTextureHandle( TEXTURE_SSBUMP_FLAT, m_FlatSSBumpTextureHandle );

	// allocate a single texel fullbright 1 lightmap for use with bump textures
	targetFormat = false ? IMAGE_FORMAT_BGRA8888 : IMAGE_FORMAT_BGRX8888;
	m_FullbrightBumpedLightmapTextureHandle = g_pShaderAPI->CreateTexture( 1, 1, 1, targetFormat, 1, 1, tcFlags, "[FULLBRIGHT_BUMPED_LIGHTMAP_TEXID]", TEXTURE_GROUP_LIGHTMAP );
	g_pShaderAPI->ModifyTexture( m_FullbrightBumpedLightmapTextureHandle );
	g_pShaderAPI->TexMinFilter( SHADER_TEXFILTERMODE_LINEAR );
	g_pShaderAPI->TexMagFilter( SHADER_TEXFILTERMODE_LINEAR );
	// using pixel writer to hide platform endian issues
	if ( HardwareConfig()->GetHDREnabled() )
	{
		// We use 4.12 fixed point lightmaps on all platforms currently.
		// Since we are using an eight-bit texture, here, the closest representation to one is:
		// ~( 1.0/16.0 * 255 )
		texel[0] = texel[1] = texel[2] = clamp( 256.0f / g_pShaderAPI->GetLightMapScaleFactor(), 0, 255 );
	}
	else
	{
		float linearColor[3] = { nominal_lightmap_value, nominal_lightmap_value, nominal_lightmap_value };
		unsigned char dummy[3];
		ColorSpace::LinearToBumpedLightmap( linearColor, linearColor, linearColor, linearColor,
			dummy, texel, dummy, dummy );	
	}
	pixelWriter.SetPixelMemory( IMAGE_FORMAT_BGRA8888, outTexel, 0 );
	pixelWriter.WritePixelNoAdvance( texel[0], texel[1], texel[2], texel[3] );
	g_pShaderAPI->TexImage2D( 0, 0, targetFormat, 0, 1, 1, targetFormat, false, outTexel );
	g_pShaderAPI->SetStandardTextureHandle( TEXTURE_LIGHTMAP_BUMPED_FULLBRIGHT, m_FullbrightBumpedLightmapTextureHandle );

	// create the maximum depth texture
	m_MaxDepthTextureHandle = g_pShaderAPI->CreateTexture( 1, 1, 1, IMAGE_FORMAT_RGBA8888, 1, 1, tcFlags, "[MAXDEPTH_TEXID]", TEXTURE_GROUP_OTHER );
	g_pShaderAPI->ModifyTexture( m_MaxDepthTextureHandle );
	g_pShaderAPI->TexMinFilter( SHADER_TEXFILTERMODE_LINEAR );
	g_pShaderAPI->TexMagFilter( SHADER_TEXFILTERMODE_LINEAR );
	// 360 gets depth out of the red channel (which doubles as depth in D24S8) and may be 0/1 depending on REVERSE_DEPTH_ON_X360
	// PC gets depth out of the alpha channel
	texel[0] = texel[1] = texel[2] = ReverseDepthOnX360() ? 0 : 255;
	texel[3] = 255;
	pixelWriter.SetPixelMemory( IMAGE_FORMAT_RGBA8888, outTexel, 0 );
	pixelWriter.WritePixelNoAdvance( texel[0], texel[1], texel[2], texel[3] );
	g_pShaderAPI->TexImage2D( 0, 0, IMAGE_FORMAT_RGBA8888, 0, 1, 1, IMAGE_FORMAT_RGBA8888, false, outTexel );
}

void CMaterialSystem::ReleaseStandardTextures()
{
	if ( m_StandardTexturesAllocated )
	{
		g_pShaderAPI->DeleteTexture( m_WhiteTextureHandle );
		g_pShaderAPI->DeleteTexture( m_BlackTextureHandle );
		g_pShaderAPI->DeleteTexture( m_BlackAlphaZeroTextureHandle );
		g_pShaderAPI->DeleteTexture( m_GreyTextureHandle );
		g_pShaderAPI->DeleteTexture( m_GreyAlphaZeroTextureHandle );

		g_pShaderAPI->DeleteTexture( m_FullbrightLightmapTextureHandle );
		g_pShaderAPI->DeleteTexture( m_FlatNormalTextureHandle );
		g_pShaderAPI->DeleteTexture( m_FlatSSBumpTextureHandle );
		g_pShaderAPI->DeleteTexture( m_FullbrightBumpedLightmapTextureHandle );

		g_pShaderAPI->DeleteTexture( m_MaxDepthTextureHandle );

		m_StandardTexturesAllocated = false;
	}
}


//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
void IMaterialSystem::BeginFrame( float frameTime )
{
	auto &self = Self( this );
	// Safety measure (calls should only come from the main thread, also check correct pairing)
	if ( !ThreadInMainThread() || IsInFrame() )
		return;

	// check debug vars. we will use these to setup g_nDebugVarsSignature so that materials will
	// rebuild their draw lists when debug modes changed.
	g_nDebugVarsSignature = ( 
		(mat_specular.GetInt() != 0 ) + ( mat_normalmaps.GetInt() << 1 ) +
		( mat_fullbright.GetInt() << 2 ) + ( mat_fastnobump.GetInt() << 4 ) + ( mat_fastspecular.GetInt() << 5 ) ) << 24;
	
	contract_assert( self.m_bGeneratedConfig );

	CVProfScope _( "CMaterialSystem::BeginFrame", 0, VPROF_BUDGETGROUP_SWAP_BUFFERS, false, BUDGETFLAG_OTHER );

	IMatRenderContext *pRenderContext = self.GetRenderContextInternal();
	if ( mat_forcehardwaresync.GetBool() )
	{
		pRenderContext->ForceHardwareSync();
	}

	pRenderContext->MarkRenderDataUnused( true );
	pRenderContext->BeginFrame();
	pRenderContext->SetFrameTime( frameTime );
	pRenderContext->SetToneMappingScaleLinear( Vector( 1,1,1) );

	//g_pMDLCache->UpdateCombiner();

	contract_assert( !self.m_bInFrame );
	self.m_bInFrame = true;
}

bool IMaterialSystem::IsInFrame( ) const
{
	auto &self = Self( this );
	return self.m_bInFrame;
}


void CMaterialSystem::ThreadExecuteQueuedContext( IMatRenderContext *pContext )
{
	m_nRenderThreadID = ThreadGetCurrentId(); 
	IMatRenderContext* pSavedRenderContext = m_pRenderContext;
	m_pRenderContext =  &m_HardwareRenderContext;
	pContext->EndQueue( true );

	for (int i = 0; i < std::ssize( m_EndFrameCleanupFunc ); ++i)
	{
		m_EndFrameCleanupFunc[ i ]();
	}

	m_pRenderContext =  pSavedRenderContext;
	m_nRenderThreadID = 0xFFFFFFFF; 
}

IThreadPool *CMaterialSystem::CreateMatQueueThreadPool()
{
	if( !m_pMatQueueThreadPool )
	{
		ThreadPoolStartParams_t startParams;

		startParams.nThreads = 1;
		startParams.nStackSize = 256*1024;
		startParams.fDistribute = TRS_TRUE;

		// The rendering thread has the GL context and the main thread is coming in and
		//  "helping" finish jobs - that breaks OpenGL, which requires TLS. This flag states 
		//  that only the threadpool threads should execute these jobs.
		startParams.bExecOnThreadPoolThreadsOnly = true;

		m_pMatQueueThreadPool = CreateNewThreadPool();
		m_pMatQueueThreadPool->Start( startParams, "MatQueue" );
	}

	return m_pMatQueueThreadPool;
}

void CMaterialSystem::DestroyMatQueueThreadPool()
{	
	if( m_pMatQueueThreadPool )
	{
		m_pMatQueueThreadPool->Stop();
		delete m_pMatQueueThreadPool;
		m_pMatQueueThreadPool = nullptr;
	}
}


//
// On OSX, Forced Single Threaded needs to last for more frames than windows that the window resizing/switch to 
// and from fullscreen don't force GL calls at the same time as the render thread.
//


void IMaterialSystem::EndFrame( void )
{
	auto &self = Self( this );


	// Safety measure (calls should only come from the main thread, also check correct pairing)
	if ( !ThreadInMainThread() || !IsInFrame() )
		return;

	contract_assert( self.m_bGeneratedConfig );
	CVProfScope _( "CMaterialSystem::EndFrame", 0, VPROF_BUDGETGROUP_SWAP_BUFFERS, false, BUDGETFLAG_OTHER );

	self.GetRenderContextInternal()->EndFrame();
		
	//-------------------------------------------------------------

	UpdateConfig( false );

	int iConVarThreadMode = mat_queue_mode.GetInt();
	MaterialThreadMode_t nextThreadMode = ( iConVarThreadMode >= 0 ) ? (MaterialThreadMode_t)iConVarThreadMode : self.m_IdealThreadMode;
	// note: This is a hack because there is no explicit query for the device being deactivated due to device lost.
	// however, that is all the current implementation of CanDownloadTextures actually does.
	bool bDeviceReady = g_pShaderAPI->CanDownloadTextures();
	if ( !bDeviceReady || !self.m_bAllowQueuedRendering )
	{
		nextThreadMode = MATERIAL_SINGLE_THREADED;
	}

	if ( self.m_bForcedSingleThreaded )
	{
		nextThreadMode = MATERIAL_SINGLE_THREADED;
		self.m_bForcedSingleThreaded = false;
	}


	switch ( self.m_ThreadMode )
	{
	case MATERIAL_SINGLE_THREADED:
		self.ServiceEndFramePriorToNextContext();
		break;

	case MATERIAL_QUEUED_THREADED:
		{
			CVProfScope _( "Mat_ThreadedEndframe", 0, "Mat_ThreadedEndframe", false, BUDGETFLAG_OTHER );
			{
				CPerfStatsScope _perfStatsScope1269( "Endframe_Wait", PERF_STATS_SLOT_END_FRAME );

			while ( self.m_pActiveAsyncJob && !self.m_pActiveAsyncJob->IsFinished() )
			{
				// [jason]
				// Potential fix for a deadlock on threaded rendering: we were occasionally seeing deadlocks on the main thread, 
				// waiting for work to be completed on the rendering job threads.  Every time we break into (&self) with the debugger,
				// there are no job threads that are stalled - everything is waiting for new work to be sent down.  I suspect that 
				// in the gap between the main thread determining there is still outstanding work and the main thread locking, we 
				// occasionally get a context switch to the job thread that completes its work.  When we switch back to the main
				// thread, we begin to wait on a thread that will never signal (because it's already done working) so we deadlock.  
				// The fix is to break (&self) infinite wait into a busy loop of 1/2 second waits - either the worker thread will signal 
				// and we'll resume processing, or at worst we'll wait 1/2 second and then double-check there is actually work running 
				// on the job queue and find there is nothing left to wait for.

					// [Michael Dorgan]
					// Alas, the thread system ignores the timeout value passed in right now and always does a Sleep(0)
					// Still, a Sleep(0) yield does seem to fix (&self), so removed the 500 param.

					self.m_pActiveAsyncJob->WaitForFinish();

					if ( !self.m_pActiveAsyncJob->IsFinished() )
						DevMsg( "CMaterialSystem::EndFrame - waiting on additional threaded work for MatQueuedThreaded.\n" );
//lwss: ifdef out (&self) console check
//lwss end
				}
			}
			SafeRelease( self.m_pActiveAsyncJob );


			self.ServiceEndFramePriorToNextContext();
	
			IMatRenderContext *pPrevContext = &self.m_QueuedRenderContexts[self.m_iCurQueuedContext];

			self.m_QueuedRenderContexts[self.m_iCurQueuedContext].GetCallQueueInternal()->QueueCall( g_pShaderAPI, &IShaderAPI::ReleaseThreadOwnership );
			self.m_iCurQueuedContext = ( ( self.m_iCurQueuedContext + 1 ) % std::size( self.m_QueuedRenderContexts ) );
			self.m_QueuedRenderContexts[self.m_iCurQueuedContext].BeginQueue( pPrevContext );
			self.m_QueuedRenderContexts[self.m_iCurQueuedContext].GetCallQueueInternal()->QueueCall( g_pShaderAPI, &IShaderAPI::AcquireThreadOwnership );
			self.m_pRenderContext =  &self.m_QueuedRenderContexts[self.m_iCurQueuedContext];

			self.m_pActiveAsyncJob = new CJob( CreateFunctor( (&self), &CMaterialSystem::ThreadExecuteQueuedContext, pPrevContext ) );
			if ( mat_queue_priority.GetBool() )
			{
				self.m_pActiveAsyncJob->SetFlags( self.m_pActiveAsyncJob->GetFlags() | JF_QUEUE );
			}
			IThreadPool *pThreadPool = g_pThreadPool;
			pThreadPool->AddJob( self.m_pActiveAsyncJob );
			break;
		}

	case MATERIAL_QUEUED_SINGLE_THREADED:
		{
			CVProfScope _( "Mat_ThreadedEndframe", 0, "Mat_QueuedEndframe", false, BUDGETFLAG_OTHER );

			g_pShaderAPI->SetDisallowAccess( false );
			self.m_pRenderContext = &self.m_HardwareRenderContext;
			self.m_QueuedRenderContexts[self.m_iCurQueuedContext].CallQueued();

			// Set up for next frame, we don't cycle through self.m_iCurQueuedContext though
			self.m_QueuedRenderContexts[self.m_iCurQueuedContext].CycleDynamicBuffers();
			self.m_pRenderContext =  &self.m_QueuedRenderContexts[self.m_iCurQueuedContext];
			g_pShaderAPI->SetDisallowAccess( true );
			self.ServiceEndFramePriorToNextContext();
				break;
		}
	}

	// Tick perfstats. We measure the main thread time from the point just after we finish waiting
	// for the render thread.
	g_PerfStats.Tick();


	bool bRelease = false;
	if ( !bDeviceReady )
	{
		if ( nextThreadMode != MATERIAL_SINGLE_THREADED )
		{
			contract_assert( nextThreadMode == MATERIAL_SINGLE_THREADED );
			bRelease = true;
			nextThreadMode = MATERIAL_SINGLE_THREADED;
			if( mat_debugalttab.GetBool() )
			{
				Warning("Handling alt-tab in queued mode!\n");
			}
		}
	}

	if ( !self.m_threadEvents.empty() )
	{
		nextThreadMode = MATERIAL_SINGLE_THREADED;
	}

	if ( self.m_ThreadMode != nextThreadMode )
	{
		// Shut down the current mode & set new mode
		switch ( self.m_ThreadMode )
		{
		case MATERIAL_SINGLE_THREADED:
			break;

		case MATERIAL_QUEUED_THREADED:
			{
				if ( self.m_pActiveAsyncJob )
				{
					self.m_pActiveAsyncJob->WaitForFinish();
					SafeRelease( self.m_pActiveAsyncJob );
				}
				// We have a queued context set here, need hardware to flush the queue if the job isn't active
				self.m_pRenderContext = &self.m_HardwareRenderContext;

				self.m_QueuedRenderContexts[self.m_iCurQueuedContext].EndQueue( true );
				g_pShaderAPI->AcquireThreadOwnership();
			}
			break;

		case MATERIAL_QUEUED_SINGLE_THREADED:
			{
				g_pShaderAPI->SetDisallowAccess( false );
				// We have a queued context set here, need hardware to flush the queue if the job isn't active
				self.m_pRenderContext = &self.m_HardwareRenderContext;
				self.m_QueuedRenderContexts[self.m_iCurQueuedContext].EndQueue( true );
				break;
			}
		}

		self.m_ThreadMode = nextThreadMode;

		g_pShaderAPI->EnableShaderShaderMutex( self.m_ThreadMode != MATERIAL_SINGLE_THREADED ); // use mutex even for queued to allow "disalow access" to function properly
		g_pShaderAPI->EnableBuffer2FramesAhead( true );

		switch ( self.m_ThreadMode )
		{
		case MATERIAL_SINGLE_THREADED:
			self.m_pRenderContext =  &self.m_HardwareRenderContext;
			for ( int i = 0; i < std::size( self.m_QueuedRenderContexts ); i++ )
			{
				contract_assert( self.m_QueuedRenderContexts[i].IsInitialized() );
				self.m_QueuedRenderContexts[i].Shutdown();
			}
			break;

		case MATERIAL_QUEUED_SINGLE_THREADED:
		case MATERIAL_QUEUED_THREADED:
			for ( int i = 0; i < std::size( self.m_QueuedRenderContexts ); i++ )
			{
				if ( !self.m_QueuedRenderContexts[i].IsInitialized() )
				{
					self.m_QueuedRenderContexts[i].Init( (&self), &self.m_HardwareRenderContext );
				}
			}
			self.m_iCurQueuedContext = 0;
			self.m_QueuedRenderContexts[self.m_iCurQueuedContext].BeginQueue( &self.m_HardwareRenderContext );
			self.m_pRenderContext = &self.m_QueuedRenderContexts[self.m_iCurQueuedContext];
			if ( self.m_ThreadMode == MATERIAL_QUEUED_SINGLE_THREADED )
			{
				g_pShaderAPI->SetDisallowAccess( true );
			}
			else
			{
				g_pShaderAPI->ReleaseThreadOwnership();
				self.m_QueuedRenderContexts[self.m_iCurQueuedContext].GetCallQueueInternal()->QueueCall( g_pShaderAPI, &IShaderAPI::AcquireThreadOwnership );
			}
			break;
		}
	}

	if ( self.m_ThreadMode == MATERIAL_SINGLE_THREADED )
	{
		for ( int i = 0; i < std::ssize( self.m_threadEvents ); i++ )
		{
			g_pShaderDevice->HandleThreadEvent(self.m_threadEvents[i]);
		}
		self.m_threadEvents.clear();
	}

	if ( self.m_ThreadMode == MATERIAL_SINGLE_THREADED || self.m_ThreadMode == MATERIAL_QUEUED_SINGLE_THREADED )
	{
		for (int i = 0; i < std::ssize( self.m_EndFrameCleanupFunc ); ++i)
		{
			self.m_EndFrameCleanupFunc[ i ]();
		}
	}

	contract_assert( self.m_bInFrame );
	self.m_bInFrame = false;
}

void IMaterialSystem::Flush( bool flushHardware )
{
	auto &self = Self( this );
	self.GetRenderContextInternal()->Flush( flushHardware );
}

uint32 IMaterialSystem::GetCurrentFrameCount()
{
	return g_FrameNum;
}


//-----------------------------------------------------------------------------
// Flushes managed textures from the texture cacher
//-----------------------------------------------------------------------------
void IMaterialSystem::EvictManagedResources()
{
	g_pShaderAPI->EvictManagedResources();
}

int MaterialNameCompareFunc( const void *elem1, const void *elem2 )
{
	IMaterial *pMaterialA = g_MaterialSystem.GetMaterialInternal( *(MaterialHandle_t *)elem1 );
	IMaterial *pMaterialB = g_MaterialSystem.GetMaterialInternal( *(MaterialHandle_t *)elem2 );

	// case insensitive to group similar named materials
	return stricmp( pMaterialA->GetName(), pMaterialB->GetName() );
}

void IMaterialSystem::DebugPrintUsedMaterials( const char *pSearchSubString, bool bVerbose )
{
	auto &self = Self( this );
	ks::ScratchArena<> scratch;
	MaterialHandle_t	h;
	int					i;
	int					nNumCached;
	int					nRefCount;
	int					nSortedMaterials;
	int					nNumErrors;
	
	// build a mapping to sort the material names
	MaterialHandle_t *pSorted = scratch.Alloc<MaterialHandle_t>( GetNumMaterials() );
	nSortedMaterials = 0;
	for (h = FirstMaterial(); h != InvalidMaterial(); h = NextMaterial(h) )
	{
		pSorted[nSortedMaterials++] = h;
	}
	std::qsort( pSorted, nSortedMaterials, sizeof(MaterialHandle_t), MaterialNameCompareFunc );

	nNumCached = 0;
	nNumErrors = 0;
	for (i = 0; i < nSortedMaterials; i++)
	{
		// iterate using sort mapping
		IMaterial *pMaterial = self.GetMaterialInternal(pSorted[i]);

		nRefCount = pMaterial->GetReferenceCount();
		
		if ( nRefCount < 0 )
		{
			nNumErrors++;
			continue;
		}
		
		if (!nRefCount)
		{
			if (pMaterial->IsPrecached() || pMaterial->IsPrecachedVars())
			{
				nNumErrors++;
			}
			continue;
		}

		// nonzero reference count
		// tally the valid ones
		nNumCached++;

		if( pSearchSubString )
		{
			if( !V_stristr( pMaterial->GetName(), pSearchSubString ) &&
				(!pMaterial->GetShader() || !V_stristr( pMaterial->GetShader()->GetName(), pSearchSubString )) )
			{
				continue;
			}
		}

		DevMsg( "%s (shader: %s) refCount: %d.\n", pMaterial->GetName(), 
			pMaterial->GetShader() ? pMaterial->GetShader()->GetName() : "unknown\n", nRefCount );

		if( !bVerbose )
			continue;

		if( !pMaterial->IsPrecached() )
			continue;

		if( !pMaterial->GetShader() )
			continue;

		for( int j = 0; j < pMaterial->GetShader()->GetParamCount(); j++ )
		{
			IMaterialVar *var;
			var = pMaterial->GetShaderParams()[j];
			
			if( !var )
				continue;

			switch( var->GetType() )
			{
			case MATERIAL_VAR_TYPE_TEXTURE:
				{
					ITexture *texture = static_cast<ITexture *>( var->GetTextureValue() );
					if( !texture )
					{
						DevWarning( "Programming error: CMaterialSystem::DebugPrintUsedMaterialsCallback: NULL texture\n" );
						continue;
					}
					
					if( IsTextureInternalEnvCubemap( texture ) )
					{
						DevMsg( "    \"%s\" \"env_cubemap\"\n", var->GetName() );
					}
					else
					{
						DevMsg( "    \"%s\" \"%s\"\n", 
							var->GetName(),
							texture->GetName() );
						DevMsg( "        %dx%d refCount: %d numframes: %d\n", texture->GetActualWidth(), texture->GetActualHeight(), 
							texture->GetReferenceCount(), texture->GetNumAnimationFrames() );
					}
				}
				break;
			case MATERIAL_VAR_TYPE_UNDEFINED:
				break;
			default:
				DevMsg( "    \"%s\" \"%s\"\n", var->GetName(), var->GetStringValue() );
				break;
			}
		}
	}

	// list the critical errors after, otherwise the console log scrolls them away
	if (nNumErrors)
	{
		for (i = 0; i < nSortedMaterials; i++)
		{
			// iterate using sort mapping
			IMaterial *pMaterial = self.GetMaterialInternal(pSorted[i]);

			nRefCount = pMaterial->GetReferenceCount();

			if ( nRefCount < 0 )
			{
				// reference counts should not be negative
				DevWarning( "DebugPrintUsedMaterials: refCount (%d) < 0 for material: \"%s\"\n",
					nRefCount, pMaterial->GetName() );
			}
			else if (!nRefCount)
			{
				// ensure that it stayed uncached after the post loading uncache
				// (&self) is effectively a coding bug thats needs to be fixed
				// a material is being precached without incrementing its reference
				if (pMaterial->IsPrecached() || pMaterial->IsPrecachedVars())
				{
					DevWarning( "DebugPrintUsedMaterials: material: \"%s\" didn't unache\n",
						pMaterial->GetName() );
				}
			}
		}
		DevWarning( "%d Errors\n", nNumErrors );
	}

	if (!pSearchSubString)
	{
		DevMsg( "%d Cached, %d Total Materials\n", nNumCached, GetNumMaterials() );
	}
}

void IMaterialSystem::DebugPrintUsedTextures( void )
{
	TextureManager()->DebugPrintUsedTextures();
}

void IMaterialSystem::ToggleSuppressMaterial( char const* pMaterialName )
{
	auto &self = Self( this );
	/*
	// This version suppresses all but the material
	IMaterial *pMaterial = GetFirstMaterial();
	while (pMaterial)
	{
		if (stricmp(pMaterial->GetName(), pMaterialName))
		{
			IMaterial* pMatInt = static_cast<IMaterial*>(pMaterial);
			pMatInt->ToggleSuppression();
		}
		pMaterial = GetNextMaterial();
	}
	*/

	// Note: if we use (&self) function a lot, we'll want to do something else, like have them
	// pass in a texture group or reuse whatever texture group the material already had.
	// As it is, (&self) is rarely used, so if it's not in TEXTURE_GROUP_OTHER, it'll go in 
	// TEXTURE_GROUP_SHARED.
	IMaterial* pMaterial = FindMaterial( pMaterialName, TEXTURE_GROUP_OTHER, true, nullptr );
	if ( !IsErrorMaterial( pMaterial ) )
	{
		IMaterial* pMatInt = static_cast<IMaterial*>(pMaterial);
		pMatInt = pMatInt; //always work with the realtime material internally
		pMatInt->ToggleSuppression();
	}
}

void IMaterialSystem::ToggleDebugMaterial( char const* pMaterialName )
{
	auto &self = Self( this );
	// Note: if we use (&self) function a lot, we'll want to do something else, like have them
	// pass in a texture group or reuse whatever texture group the material already had.
	// As it is, (&self) is rarely used, so if it's not in TEXTURE_GROUP_OTHER, it'll go in 
	// TEXTURE_GROUP_SHARED.
	IMaterial* pMaterial = FindMaterial( pMaterialName, TEXTURE_GROUP_OTHER, false, nullptr );
	if ( !IsErrorMaterial( pMaterial ) )
	{
		IMaterial* pMatInt = static_cast<IMaterial*>(pMaterial);
		pMatInt = pMatInt; //always work with the realtime material internally
		pMatInt->ToggleDebugTrace();
	}
	else
	{
		Warning("Unknown material %s\n", pMaterialName );
	}
}


//-----------------------------------------------------------------------------
// Used to iterate over all shaders for editing purposes
//-----------------------------------------------------------------------------
int IMaterialSystem::ShaderCount() const
{
	return ShaderSystem()->ShaderCount();
}

int IMaterialSystem::GetShaders( int nFirstShader, int nMaxCount, IShader **ppShaderList ) const
{
	return ShaderSystem()->GetShaders( nFirstShader, nMaxCount, ppShaderList );
}


//-----------------------------------------------------------------------------
// FIXME: Is there a better way of doing this?
// Returns shader flag names for editors to be able to edit them
//-----------------------------------------------------------------------------
int IMaterialSystem::ShaderFlagCount() const
{
	return ShaderSystem()->ShaderStateCount( );
}

const char *IMaterialSystem::ShaderFlagName( int nIndex ) const
{
	return ShaderSystem()->ShaderStateString( nIndex );
}


//-----------------------------------------------------------------------------
// Returns the currently active shader fallback for a particular shader
//-----------------------------------------------------------------------------
void IMaterialSystem::GetShaderFallback( const char *pShaderName, char *pFallbackShader, int nFallbackLength )
{
	ks::ScratchArena<> scratch;
	// FIXME: This is pretty much a hack. We need a better way for the
	// editor to get ahold of shader fallbacks
	int nCount = ShaderCount();
	IShader** ppShaderList = (IShader**)scratch.AllocBytes( nCount * sizeof(IShader) );
	GetShaders( 0, nCount, ppShaderList );

	do
	{
		int i;
		for ( i = 0; i < nCount; ++i )
		{
			if ( !V_stricmp( pShaderName, ppShaderList[i]->GetName() ) )
				break;
		}

		// Didn't find a match!
		if ( i == nCount )
		{
			V_strncpy( pFallbackShader, "wireframe", nFallbackLength );
			return;
		}

		// Found a match
		// FIXME: Theoretically, getting fallbacks should require a param list
		// In practice, it looks rare or maybe even neved done
		const char *pFallback = ppShaderList[i]->GetFallbackShader( nullptr );
		if ( !pFallback )
		{
			V_strncpy( pFallbackShader, pShaderName, nFallbackLength );
			return;
		}
		else
		{
			pShaderName = pFallback;
		}
	} while (true);
}

//-----------------------------------------------------------------------------
// Triggers OpenGL shader preloading at game startup
//-----------------------------------------------------------------------------

	
void IMaterialSystem::SwapBuffers( void )
{
	auto &self = Self( this );
	CVProfScope _( "CMaterialSystem::SwapBuffers", 0, VPROF_BUDGETGROUP_SWAP_BUFFERS, false, BUDGETFLAG_OTHER );
	self.GetRenderContextInternal()->SwapBuffers();
	g_FrameNum++;
}

bool IMaterialSystem::InEditorMode() const
{
	auto &self = Self( this );
	contract_assert( self.m_bGeneratedConfig );
	return g_config.bEditMode && CanUseEditorMaterials();
}

void IMaterialSystem::NoteAnisotropicLevel( int currentLevel )
{
	auto &self = Self( this );
	contract_assert( self.m_bGeneratedConfig );
	g_config.m_nForceAnisotropicLevel = currentLevel;
}

// Get the current config for this video card (as last set by control panel or the default if not)
const MaterialSystem_Config_t &IMaterialSystem::GetCurrentConfigForVideoCard() const
{
	auto &self = Self( this );
	contract_assert( self.m_bGeneratedConfig );
	return g_config;
}

// Does the device support the given MSAA level?
bool IMaterialSystem::SupportsMSAAMode( int nNumSamples )
{
	return g_pShaderAPI->SupportsMSAAMode( nNumSamples );
}

void IMaterialSystem::ReloadFilesInList( IFileList *pFilesToReload )
{
	auto &self = Self( this );
	// We have to flush the materials in 2 steps because they have recursive dependencies. The problem case
	// is if you have two materials, A and B, that depend on C. You tell A to reload and it also reloads C. Then
	// the filesystem thinks C doesn't need to be reloaded anymore. So when you get to B, it decides not to reload 
	// either since C doesn't need to be reloaded. To fix (&self), we ask all materials if they want to reload in
	// one stage, then in the next stage we actually reload the appropriate ones.
	MaterialHandle_t hNext;
	for ( MaterialHandle_t h=self.m_MaterialDict.FirstMaterial(); h != self.m_MaterialDict.InvalidMaterial(); h=hNext )
	{
		hNext = self.m_MaterialDict.NextMaterial( h );
		IMaterial *pMat = self.m_MaterialDict.GetMaterialInternal( h );

		pMat->DecideShouldReloadFromWhitelist( pFilesToReload );
	}

	// Now reload the materials that wanted to be reloaded.
	for ( MaterialHandle_t h=self.m_MaterialDict.FirstMaterial(); h != self.m_MaterialDict.InvalidMaterial(); h=hNext )
	{
		hNext = self.m_MaterialDict.NextMaterial( h );
		IMaterial *pMat = self.m_MaterialDict.GetMaterialInternal( h );

		pMat->ReloadFromWhitelistIfMarked();
	}

	// Flush out necessary textures.
	TextureManager()->ReloadFilesInList( pFilesToReload );
}

// Does the device support the given CSAA level?
bool IMaterialSystem::SupportsCSAAMode( int nNumSamples, int nQualityLevel )
{
	return g_pShaderAPI->SupportsCSAAMode( nNumSamples, nQualityLevel );
}

void CMaterialSystem::SetShadowDepthBiasFactors( float fShadowSlopeScaleDepthBias, float fShadowDepthBias ) 
{
	g_pShaderAPI->SetShadowDepthBiasFactors( fShadowSlopeScaleDepthBias, fShadowDepthBias );
}

void CMaterialSystem::FlipCulling( bool bFlipCulling ) 
{
	g_pShaderAPI->FlipCulling( bFlipCulling );
}

bool IMaterialSystem::SupportsHDRMode( HDRType_t nHDRMode )
{
	return HardwareConfig()->SupportsHDRMode( nHDRMode );
}

bool CMaterialSystem::UsesSRGBCorrectBlending( void ) const
{
	return HardwareConfig()->UsesSRGBCorrectBlending();
}

// Get video card identitier
const MaterialSystemHardwareIdentifier_t &IMaterialSystem::GetVideoCardIdentifier( void ) const
{
	static MaterialSystemHardwareIdentifier_t foo;
	contract_assert( 0 );
	return foo;
}

void IMaterialSystem::AddModeChangeCallBack( ModeChangeCallbackFunc_t func )
{
	g_pShaderDeviceMgr->AddModeChangeCallback( func );
}

void IMaterialSystem::RemoveModeChangeCallBack( ModeChangeCallbackFunc_t func )
{
	g_pShaderDeviceMgr->RemoveModeChangeCallback( func );
}

//-----------------------------------------------------------------------------
// Gets configuration information associated with the display card.
// It will return a list of key values to set.
//-----------------------------------------------------------------------------
bool IMaterialSystem::GetRecommendedVideoConfig( KeyValues *pKeyValues )
{
	auto &self = Self( this );
	MaterialLock_t hLock = Lock();
	bool bResult = g_pShaderDeviceMgr->GetRecommendedVideoConfig( self.m_nAdapter, pKeyValues );
	Unlock( hLock );
	return bResult;
}

//-----------------------------------------------------------------------------
// Gets configuration information associated with a particular DX level.
// It will return a list of key values to set.
//-----------------------------------------------------------------------------
bool IMaterialSystem::GetRecommendedConfigurationInfo( int nDXLevel, KeyValues *pKeyValues )
{
	auto &self = Self( this );
	MaterialLock_t hLock = Lock();
	bool bResult = g_pShaderDeviceMgr->GetRecommendedConfigurationInfo( self.m_nAdapter, nDXLevel, pKeyValues );
	Unlock( hLock );
	return bResult;
}

//-----------------------------------------------------------------------------
// For dealing with device lost in cases where SwapBuffers isn't called all the time (Hammer)
//-----------------------------------------------------------------------------
void IMaterialSystem::HandleDeviceLost()
{

	g_pShaderAPI->HandleDeviceLost();
}
	
bool IMaterialSystem::UsingFastClipping( void )
{
	return (HardwareConfig()->UseFastClipping() || (HardwareConfig()->MaxUserClipPlanes() < 1));
};

int IMaterialSystem::StencilBufferBits( void )
{
	return HardwareConfig()->StencilBufferBits();
}

ITexture* IMaterialSystem::CreateRenderTargetTexture( 
	int w, 
	int h, 
	RenderTargetSizeMode_t sizeMode,	// Controls how size is generated (and regenerated on video mode change).
	ImageFormat format, 
	MaterialRenderTargetDepth_t depth )
{
	return CreateNamedRenderTargetTextureEx( nullptr, w, h, sizeMode, format, depth, TEXTUREFLAGS_CLAMPS|TEXTUREFLAGS_CLAMPT, 0 );
}

ITexture* IMaterialSystem::CreateNamedRenderTargetTexture( 
	const char *pRTName, 
	int w, 
	int h, 
	RenderTargetSizeMode_t sizeMode,	// Controls how size is generated (and regenerated on video mode change).
	ImageFormat format, 
	MaterialRenderTargetDepth_t depth,
	bool bClampTexCoords, 
	bool bAutoMipMap )
{
	unsigned int textureFlags = 0;
	if ( bClampTexCoords )
	{
		textureFlags |= TEXTUREFLAGS_CLAMPS | TEXTUREFLAGS_CLAMPT;
	}

	unsigned int renderTargetFlags = 0;
	if ( bAutoMipMap )
	{
		renderTargetFlags |= CREATERENDERTARGETFLAGS_AUTOMIPMAP;
	}

	return CreateNamedRenderTargetTextureEx( pRTName, w, h, sizeMode, format, depth, textureFlags, renderTargetFlags );
}

inline RenderTargetType_t DepthTypeToRenderTargetType( MaterialRenderTargetDepth_t depth )
{
	// GR - determine RT type based on depth buffer requirements
	switch ( depth )
	{
	case MATERIAL_RT_DEPTH_SEPARATE:
		// using own depth buffer
		return RENDER_TARGET_WITH_DEPTH;

	case MATERIAL_RT_DEPTH_NONE:
		// no depth buffer
		return RENDER_TARGET_NO_DEPTH;

	case MATERIAL_RT_DEPTH_ONLY:
		// only depth buffer
		return RENDER_TARGET_ONLY_DEPTH;

	case MATERIAL_RT_DEPTH_SHARED:
	default:
		// using shared depth buffer
		return RENDER_TARGET;
	}
}

ITexture* IMaterialSystem::CreateNamedRenderTargetTextureEx( 
	const char *pRTName, 
	int w, 
	int h, 
	RenderTargetSizeMode_t sizeMode,	// Controls how size is generated (and regenerated on video mode change).
	ImageFormat format, 
	MaterialRenderTargetDepth_t depth,
	unsigned int textureFlags, 
	unsigned int renderTargetFlags )
{
	auto &self = Self( this );
	if ( !self.m_nAllocatingRenderTargets )
	{
		Warning( "Tried to create render target outside of CMaterialSystem::BeginRenderTargetAllocation/EndRenderTargetAllocation block\n" );
		return nullptr;
	}

	RenderTargetType_t rtType = DepthTypeToRenderTargetType( depth );

	
	ITexture* pTex = TextureManager()->CreateRenderTargetTexture( pRTName, w, h, sizeMode, format, rtType, textureFlags, renderTargetFlags, false );
	pTex->IncrementReferenceCount();


	return pTex;
}

//-----------------------------------------------------------------------------------------------------
// New version which must be called inside BeginRenderTargetAllocation-EndRenderTargetAllocation block
//-----------------------------------------------------------------------------------------------------
ITexture *IMaterialSystem::CreateNamedRenderTargetTextureEx2(
	const char *pRTName, 
	int w, 
	int h, 
	RenderTargetSizeMode_t sizeMode,	// Controls how size is generated (and regenerated on video mode change).
	ImageFormat format, 
	MaterialRenderTargetDepth_t depth,
	unsigned int textureFlags, 
	unsigned int renderTargetFlags )
{
	auto &self = Self( this );
	// Only proceed if we are between BeginRenderTargetAllocation and EndRenderTargetAllocation
	if ( !self.m_nAllocatingRenderTargets )
	{
		Warning( "Tried to create render target outside of CMaterialSystem::BeginRenderTargetAllocation/EndRenderTargetAllocation block\n" );
		return nullptr;
	}

	ITexture* pTexture = CreateNamedRenderTargetTextureEx( pRTName, w, h, sizeMode, format, depth, textureFlags, renderTargetFlags );

	pTexture->DecrementReferenceCount(); // Follow the same convention as ITextureManager::LoadTexture (return refcount of 0).
	return pTexture;
}



ITexture *IMaterialSystem::CreateNamedMultiRenderTargetTexture(
	const char *pRTName, 
	int w, 
	int h, 
	RenderTargetSizeMode_t sizeMode,	// Controls how size is generated (and regenerated on video mode change).
	ImageFormat format, 
	MaterialRenderTargetDepth_t depth,
	unsigned int textureFlags, 
	unsigned int renderTargetFlags )
{
	auto &self = Self( this );
	// Only proceed if we are between BeginRenderTargetAllocation and EndRenderTargetAllocation
	if ( !self.m_nAllocatingRenderTargets )
	{
		Warning( "Tried to create render target outside of CMaterialSystem::BeginRenderTargetAllocation/EndRenderTargetAllocation block\n" );
		return nullptr;
	}

	RenderTargetType_t rtType = DepthTypeToRenderTargetType( depth );

	ITexture* pTex =TextureManager()->CreateRenderTargetTexture( pRTName, w, h, sizeMode, format, rtType, textureFlags, renderTargetFlags, true );	



	return pTex; //ref count is 0
}



void IMaterialSystem::BeginRenderTargetAllocation( void )
{
	auto &self = Self( this );
	if ( self.m_bDisableRenderTargetAllocationForever )
	{
		Warning( "Tried BeginRenderTargetAllocation after game startup. If I let you do (&self), all users would suffer.\n" );
		return;
	}
	self.m_nAllocatingRenderTargets++;
}

void IMaterialSystem::EndRenderTargetAllocation( void )
{
	auto &self = Self( this );
	if ( self.m_bDisableRenderTargetAllocationForever )
		return;
	self.m_nAllocatingRenderTargets--;

	if ( ! self.m_nAllocatingRenderTargets )
	{
		if ( CanDownloadTextures() )
		{
			// Simulate an Alt-Tab...will cause RTs to be allocated first
			g_pShaderDevice->ReleaseResources();
			g_pShaderDevice->ReacquireResources();
		}
		TextureManager()->CacheExternalStandardRenderTargets();
	}
}

void IMaterialSystem::FinishRenderTargetAllocation( void )
{
	auto &self = Self( this );
	// disable all future render target allocation to prevent re-load bugs from creeping in.
	if (
		( CommandLine()->CheckParm( "-tools" ) == nullptr ) && 
		( ! self.m_bRequestedEditorMaterials ) )
	{
		self.m_bDisableRenderTargetAllocationForever = true;
	}
}
	
void IMaterialSystem::ReEnableRenderTargetAllocation_IRealizeIfICallThisAllTexturesWillBeUnloadedAndLoadTimeWillSufferHorribly( void )
{
	auto &self = Self( this );
	self.m_bDisableRenderTargetAllocationForever = false;
}


//-----------------------------------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------------------------------
void IMaterialSystem::UpdateLightmap( int lightmapPageID, int lightmapSize[2],
										int offsetIntoLightmapPage[2], 
										float *pFloatImage, float *pFloatImageBump1,
										float *pFloatImageBump2, float *pFloatImageBump3 )
{
	auto &self = Self( this );
	CMatCallQueue *pCallQueue = GetRenderCallQueue();
	if ( !pCallQueue )
	{
		self.m_Lightmaps.UpdateLightmap( lightmapPageID, lightmapSize, offsetIntoLightmapPage, pFloatImage, pFloatImageBump1, pFloatImageBump2, pFloatImageBump3 );
	}
	else
	{
		ExecuteOnce( [&]{ DebuggerBreakIfDebugging(); } );
	}
}


void IMaterialSystem::UpdatePaintmap( int paintmap, BYTE* pPaintData, int numRects, Rect_t* pRects )
{
	auto &self = Self( this );
	CMatCallQueue *pCallQueue = GetRenderCallQueue();
	if ( !pCallQueue )
	{
		self.m_Paintmaps.UpdatePaintmap( paintmap, pPaintData, numRects, pRects );
	}
	else
	{
		ExecuteOnce( [&]{ DebuggerBreakIfDebugging(); } );
	}
}


//-----------------------------------------------------------------------------------------------------
// NVIDIA stereo
//-----------------------------------------------------------------------------------------------------
void IMaterialSystem::NVStereoUpdate()
{
	auto &self = Self( this );
	g_pShaderAPI->UpdateStereoTexture( TextureManager()->StereoParamTexture()->GetTextureHandle( 0 ), &self.m_bIsStereoActiveThisFrame );
}

bool IMaterialSystem::IsStereoSupported()
{
	auto &self = Self( this );
	if ( !self.m_bStereoBoolsInitialized )
	{
		self.m_bIsStereoSupported = g_pShaderAPI->IsStereoSupported();
		self.m_bStereoBoolsInitialized = true;
	}

	return self.m_bIsStereoSupported;
}

bool IMaterialSystem::IsStereoActiveThisFrame() const
{
	auto &self = Self( this );
	// NOTE: This is updated in NVStereoUpdate above
	return self.m_bIsStereoActiveThisFrame;
}


//-----------------------------------------------------------------------------------------------------
// 360 TTF Font Support
//-----------------------------------------------------------------------------------------------------

//-----------------------------------------------------------------------------------------------------
// 360 Back Buffer access. Due to hardware, RT data must be blitted from EDRAM
// and converted.
//-----------------------------------------------------------------------------------------------------




//-----------------------------------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------------------------------
void CMaterialSystem::ThreadRelease( )
{
	if ( !m_bThreadHasOwnership )
	{
		return;
	}

	double flStartTime, flEndThreadRelease, flEndTime;

	if ( mat_queue_report.GetInt() )
	{
		flStartTime = Plat_FloatTime();
	}

	CJob		*pActiveAsyncJob = new CJob( []() { g_pShaderAPI->ReleaseThreadOwnership(); } );
	CreateMatQueueThreadPool()->AddJob( pActiveAsyncJob );
	pActiveAsyncJob->WaitForFinish();

	SafeRelease( pActiveAsyncJob );

	if ( mat_queue_report.GetInt() )
	{
		flEndThreadRelease = Plat_FloatTime();
	}

	g_pShaderAPI->AcquireThreadOwnership();

	m_bThreadHasOwnership = false;

	if ( mat_queue_report.GetInt() )
	{
		flEndTime = Plat_FloatTime();
		double flResult = ( flEndTime - flStartTime ) * 1000.0;

		if ( mat_queue_report.GetInt() == -1 || flResult > mat_queue_report.GetFloat() )
		{
			Color red(  200,  20,  20, 255 );
			ConColorMsg( red, "CMaterialSystem::ThreadRelease: %0.2fms = Release:%0.2fms + Acquire:%0.2fms\n", flResult, ( flEndThreadRelease - flStartTime ) * 1000.0, ( flEndTime - flEndThreadRelease ) * 1000.0 );
		}
	}
}

void CMaterialSystem::ThreadAcquire( )
{
	double flStartTime, flEndTime;

	if ( mat_queue_report.GetInt() )
	{
		flStartTime = Plat_FloatTime();
	}

	g_pShaderAPI->ReleaseThreadOwnership();

	CJob		*pActiveAsyncJob = new CJob( []() { g_pShaderAPI->AcquireThreadOwnership(); } );
	CreateMatQueueThreadPool()->AddJob( pActiveAsyncJob );
	//	while we could wait for this job to finish, there's no reason too
	//	pActiveAsyncJob->WaitForFinish();

	SafeRelease( pActiveAsyncJob );

	m_bThreadHasOwnership = true;

	if ( mat_queue_report.GetInt() )
	{
		flEndTime = Plat_FloatTime();
		double flResult = ( flEndTime - flStartTime ) * 1000.0;

		if ( mat_queue_report.GetInt() == -1 || flResult > mat_queue_report.GetFloat() )
		{
			Color red(  200,  20,  20, 255 );
			ConColorMsg( red, "CMaterialSystem::ThreadAcquire: %0.2fms\n", flResult );
		}
	}
}


//-----------------------------------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------------------------------
MaterialLock_t IMaterialSystem::Lock()
{
	auto &self = Self( this );
	IMatRenderContext *pCurContext = self.GetRenderContextInternal();

	if ( pCurContext != &self.m_HardwareRenderContext && self.m_pActiveAsyncJob )
	{
		self.m_pActiveAsyncJob->WaitForFinishAndRelease();
		self.m_pActiveAsyncJob = nullptr;
	}

	g_MatSysMutex.lock();

	MaterialLock_t hMaterialLock = (MaterialLock_t)pCurContext;
	self.m_pRenderContext = &self.m_HardwareRenderContext;

	if ( self.m_ThreadMode != MATERIAL_SINGLE_THREADED )
	{
		g_pShaderAPI->SetDisallowAccess( false );
		if ( pCurContext->GetCallQueueInternal() )
		{
			g_pShaderAPI->AcquireThreadOwnership();
		}
	}

	g_pShaderAPI->ShaderLock();

	return hMaterialLock;
}

//-----------------------------------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------------------------------
void IMaterialSystem::Unlock( MaterialLock_t hMaterialLock )
{
	auto &self = Self( this );
	IMatRenderContext *pRenderContext = (IMatRenderContext *)hMaterialLock;
	self.m_pRenderContext =  pRenderContext ;
	g_pShaderAPI->ShaderUnlock();

	if ( self.m_ThreadMode == MATERIAL_QUEUED_SINGLE_THREADED )
	{
		g_pShaderAPI->SetDisallowAccess( true );
	}
	else if ( self.m_ThreadMode == MATERIAL_QUEUED_THREADED )
	{
		if ( pRenderContext->GetCallQueueInternal() )
		{
			g_pShaderAPI->ReleaseThreadOwnership();
		}
	}
	g_MatSysMutex.unlock();
}

//-----------------------------------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------------------------------
CMatCallQueue *IMaterialSystem::GetRenderCallQueue()
{
	auto &self = Self( this );
	IMatRenderContext *pRenderContext = self.m_pRenderContext;
	return pRenderContext ? pRenderContext->GetCallQueueInternal() : nullptr;
}

void IMaterialSystem::UnbindMaterial( IMaterial *pMaterial )
{
	auto &self = Self( this );
	if ( self.m_HardwareRenderContext.GetCurrentMaterial() == pMaterial )
	{
		self.m_HardwareRenderContext.Bind( g_pErrorMaterial, nullptr );
	}
}

//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
void IMaterialSystem::CompactMemory()
{
	auto &self = Self( this );
	for ( int i = 0; i < std::size( self.m_QueuedRenderContexts ); i++)
	{
		self.m_QueuedRenderContexts[i].CompactMemory();
	}
}

//-----------------------------------------------------------------------------
// Material + texture related commands
//-----------------------------------------------------------------------------
void CMaterialSystem::DebugPrintUsedMaterials( const CCommand &args )
{
	if( args.ArgC() == 1 )
	{
		DebugPrintUsedMaterials( nullptr, false );
	}
	else
	{
		DebugPrintUsedMaterials( args[ 1 ], false );
	}
}

void CMaterialSystem::DebugPrintUsedMaterialsVerbose( const CCommand &args )
{
	if( args.ArgC() == 1 )
	{
		DebugPrintUsedMaterials( nullptr, true );
	}
	else
	{
		DebugPrintUsedMaterials( args[ 1 ], true );
	}
}

void CMaterialSystem::DebugPrintAspectRatioInfo( const CCommand &args )
{
	int width, height;
	GetBackBufferDimensions( width, height );

	const AspectRatioInfo_t &aspectRatioInfo = GetAspectRatioInfo();

	DevMsg( "========================\n" );
	DevMsg( "m_bIsWidescreen: %s\n", aspectRatioInfo.m_bIsWidescreen ? "true" : "false" );
	DevMsg( "m_bIsHidef: %s\n", aspectRatioInfo.m_bIsHidef ? "true" : "false" );
	DevMsg( "m_flFrameBufferAspectRatio: %f\n", aspectRatioInfo.m_flFrameBufferAspectRatio );
	DevMsg( "m_flPhysicalAspectRatio: %f\n", aspectRatioInfo.m_flPhysicalAspectRatio );
	DevMsg( "m_flFrameBuffertoPhysicalScalar: %f\n", aspectRatioInfo.m_flFrameBuffertoPhysicalScalar );
	DevMsg( "fb width: %d fb height: %d\n", width, height );
	DevMsg( "========================\n" );
}

void CMaterialSystem::DebugPrintUsedTextures( const CCommand &args )
{
	DebugPrintUsedTextures();
}

void CMaterialSystem::ReloadAllMaterials( const CCommand &args )
{
	ReloadMaterials( nullptr );
}

void CMaterialSystem::ReloadMaterials( const CCommand &args )
{
	if( args.ArgC() != 2 )
	{
		Log_Warning( LOG_MaterialSystemConsole, "Usage: mat_reloadmaterial material_name_substring\n"
					"   or  mat_reloadmaterial substring1*substring2*...*substringN\n" );
		return;
	}
	ReloadMaterials( args[ 1 ] );
}

void CMaterialSystem::ReloadTextures( const CCommand &args )
{
	ReloadTextures();
}


void IMaterialSystem::SpinPresent( uint nFrames )
{
	auto &self = Self( this );
	for( uint i = 0; i < nFrames; ++i )
	{
		// BeginScene(); // do we need (&self)?
		g_pShaderAPI->ClearColor3ub( 0, 0, 0 );
		g_pShaderAPI->ClearBuffers( true, true, true, -1, -1 );
		g_pShaderDevice->Present();
		// EndScene(); // do we need (&self)?
	}
}


static void mat_hdr_enabled( const CCommand &args );
static ConCommand mat_hdr_enabled_command( "mat_hdr_enabled", mat_hdr_enabled, "Report if HDR is enabled for debugging" );
static void mat_hdr_enabled( const CCommand &args )
{
	if( HardwareConfig() && HardwareConfig()->GetHDREnabled() )
	{
		Log_Warning( LOG_MaterialSystemConsole, "HDR Enabled\n" );
	}
	else
	{
		Log_Warning( LOG_MaterialSystemConsole, "HDR Disabled\n" );
	}
}
