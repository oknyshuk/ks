#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

// Purpose: An interface that should not ever be accessed directly from shaders
// but instead is visible only to shaderlib.

#include <materialsystem/IShader.h>
#include <materialsystem/ishadersystem_declarations.h>
import std;
import ks.platform;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import ks.core.logging;
import ks.tier1.map_ops;
import ks.tier1.tier1_logging;
#include "shaderlib/shadercombosemantics.h"
#include "shaderlib/ShaderDLL.h"
#include "shaderapi/ishaderapi.h"

//-----------------------------------------------------------------------------
// Forward declarations
//-----------------------------------------------------------------------------
enum Sampler_t;
class ITexture;
class IShader;
struct ShaderComboSemantics_t;

//-----------------------------------------------------------------------------
// The Shader system interface version
//-----------------------------------------------------------------------------



//-----------------------------------------------------------------------------
// The shader system (a singleton). Shaders see it from their SHADER_INIT blocks;
// shaderlib and the material system use the rest.
//-----------------------------------------------------------------------------
class CSysModule;
class IMaterial;
class IMaterialVar;
class IShaderDLLInternal;
struct ShaderRenderState_t;

class IShaderSystem
{
public:
	IShaderSystem();
	IShaderSystem( const IShaderSystem & ) = delete;
	IShaderSystem &operator=( const IShaderSystem & ) = delete;

	ShaderAPITextureHandle_t GetShaderAPITextureBindHandle( ITexture *pTexture, int nFrameVar, int nTextureChannel = 0 );

	void		BindTexture( Sampler_t sampler1, TextureBindFlags_t nBindFlags, ITexture *pTexture, int nFrame = 0 );
	void		BindTexture( Sampler_t sampler1, Sampler_t sampler2, TextureBindFlags_t nBindFlags, ITexture *pTexture, int nFrame = 0 );
	void		BindVertexTexture( VertexTextureSampler_t vtSampler, ITexture *pTexture, int nFrame = 0 );

	void		TakeSnapshot( );
	void		DrawSnapshot( const unsigned char *pInstanceCommandBuffer, bool bMakeActualDrawCall = true );
	bool		IsUsingGraphics() const;

	void		Init();
	void		Shutdown();
	void		ModInit();
	void		ModShutdown();

	bool		LoadShaderDLL( const char *pFullPath );
	bool		LoadShaderDLL( const char *pFullPath, const char *pPathID, bool bModShaderDLL );
	void		UnloadShaderDLL( const char *pFullPath );

	IShader*	FindShader( char const* pShaderName );
	void		CreateDebugMaterials();
	void		CleanUpDebugMaterials();
	char const* ShaderStateString( int i ) const;
	int			ShaderStateCount( ) const;

	void		InitShaderParameters( IShader *pShader, IMaterialVar **params, const char *pMaterialName );
	void		InitShaderInstance( IShader *pShader, IMaterialVar **params, const char *pMaterialName, const char *pTextureGroupName );
	bool		InitRenderState( IShader *pShader, int numParams, IMaterialVar **params, ShaderRenderState_t* pRenderState, char const* pMaterialName );
	void		CleanupRenderState( ShaderRenderState_t* pRenderState );
	void		DrawElements( IShader *pShader, IMaterialVar **params, ShaderRenderState_t* pShaderState, VertexCompressionType_t vertexCompression, uint32 nVarChangeID, uint32 nModulationFlags, bool bRenderingPreTessPatchMesh );

	// Used to iterate over all shaders for editing purposes
	int			ShaderCount() const;
	int			GetShaders( int nFirstShader, int nMaxCount, IShader **ppShaderList ) const;

	// Called from the SHADER_INIT blocks of shaders
	void		LoadTexture( IMaterialVar *pTextureVar, const char *pTextureGroupName, int nAdditionalCreationFlags = 0 );
	void		LoadBumpMap( IMaterialVar *pTextureVar, const char *pTextureGroupName, int nAdditionalCreationFlags = 0 );
	void		LoadCubeMap( IMaterialVar **ppParams, IMaterialVar *pTextureVar, int nAdditionalCreationFlags = 0 );

	bool CanUseEditorMaterials() const;

	void AddShaderComboInformation( const ShaderComboSemantics_t *pSemantics );

private:
	struct ShaderDLLInfo_t
	{
		char *m_pFileName;
		CSysModule *m_hInstance;
		IShaderDLLInternal *m_pShaderDLL;
		ShaderDLL_t m_hShaderDLL;
		
		// True if this is a mod's shader DLL, in which case it's not allowed to 
		// override any existing shader names.
		bool m_bModShaderDLL;
		ks::idict< IShader * >	m_ShaderDict; 
	};

private:
	// Load up the shader DLLs...
	void LoadAllShaderDLLs();

	// Load the "mshader_" DLLs.
	void LoadModShaderDLLs( int dxSupportLevel );

	// Unload all the shader DLLs...
	void UnloadAllShaderDLLs();

	// Sets up the shader dictionary.
	void SetupShaderDictionary( int nShaderDLLIndex );

	// Cleans up the shader dictionary.
	void CleanupShaderDictionary( int nShaderDLLIndex );

	// Finds an already loaded shader DLL
	int FindShaderDLL( const char *pFullPath );

	// Unloads a particular shader DLL
	void UnloadShaderDLL( int nShaderDLLIndex );

	// Sets up the current ShaderState_t for rendering
	void PrepForShaderDraw( IShader *pShader, IMaterialVar** ppParams, 
		ShaderRenderState_t* pRenderState, int modulation );
	void DoneWithShaderDraw();

	// Initializes state snapshots
	void InitStateSnapshots( IShader *pShader, IMaterialVar **params, ShaderRenderState_t* pRenderState );

	// Compute snapshots for all combinations of alpha + color modulation
	void InitRenderStateFlags( ShaderRenderState_t* pRenderState, int numParams, IMaterialVar **params );

	// Computes flags from a particular snapshot
	void ComputeRenderStateFlagsFromSnapshot( ShaderRenderState_t* pRenderState );

	// Computes vertex format + usage from a particular snapshot
	bool ComputeVertexFormatFromSnapshot( IMaterialVar **params, ShaderRenderState_t* pRenderState );

	// Gets at the current snapshot
	StateSnapshot_t CurrentStateSnapshot();

	// Draws using a particular material..
	void DrawUsingMaterial( IMaterial *pMaterial, VertexCompressionType_t vertexCompression );

	// Copies material vars
	void CopyMaterialVarToDebugShader( IMaterial *pDebugMaterial, IShader *pShader, IMaterialVar **ppParams, const char *pSrcVarName, const char *pDstVarName = nullptr );

	// Debugging draw methods...
	void DrawMeasureFillRate( ShaderRenderState_t* pRenderState, int mod, VertexCompressionType_t vertexCompression );
	void DrawNormalMap( IShader *pShader, IMaterialVar **ppParams, VertexCompressionType_t vertexCompression );
	bool DrawEnvmapMask( IShader *pShader, IMaterialVar **ppParams, ShaderRenderState_t* pRenderState, VertexCompressionType_t vertexCompression );

	int GetModulationSnapshotCount( IMaterialVar **params );

private:
	// List of all DLLs containing shaders
	std::vector< ShaderDLLInfo_t > m_ShaderDLLs;

	// Used to prevent re-entrant rendering from warning messages.
	CBufferedLoggingListener m_BufferedLoggingListener;
	// Causes Log_Error() to break into debugger instead of exiting.
	CNonFatalLoggingResponsePolicy m_NonFatalLoggingResponsePolicy;

	// Render state we're drawing with
	ShaderRenderState_t* m_pRenderState;
	unsigned short m_hShaderDLL;
	unsigned char m_nModulation;
	unsigned char m_nRenderPass;

	// Debugging materials
	// If you add to this, add to the list of debug shader names (s_pDebugShaderName) below
	enum
	{
		MATERIAL_FILL_RATE = 0,
		MATERIAL_DEBUG_NORMALMAP,
		MATERIAL_DEBUG_ENVMAPMASK,
		MATERIAL_DEBUG_DEPTH,
		MATERIAL_DEBUG_DEPTH_DECAL,
		MATERIAL_DEBUG_WIREFRAME,

		MATERIAL_DEBUG_COUNT,
	};

	IMaterial* m_pDebugMaterials[MATERIAL_DEBUG_COUNT];
	static const char *s_pDebugShaderName[MATERIAL_DEBUG_COUNT];

	bool			m_bForceUsingGraphicsReturnTrue;
};


//-----------------------------------------------------------------------------
// The Shader interface versions
//-----------------------------------------------------------------------------
class IShaderDLLInternal : public IShaderDLL
{
public:
	// Here's where the app systems get to learn about each other 
	bool Connect( bool bIsMaterialSystem );
	void Disconnect( bool bIsMaterialSystem );

	// Returns the number of shaders defined in this DLL
	int ShaderCount() const;

	// Returns information about each shader defined in this DLL
	IShader *GetShader( int nShader );

	// Deals with all of the shader combo semantics from inc files.
	int ShaderComboSemanticsCount() const;
	const ShaderComboSemantics_t *GetComboSemantics( int n );
};


//-----------------------------------------------------------------------------
// Singleton interface
//-----------------------------------------------------------------------------
IShaderDLLInternal *GetShaderDLLInternal();
