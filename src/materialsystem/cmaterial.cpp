// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

// Purpose: Implementation of a material

import ks.core.basetypes;
import ks.core.dbg;
import ks.core.memalloc;
import ks.core.platform;
import ks.core.scratcharena;
import ks.core.types;
import ks.core.vprof;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.vector;
import ks.math.vector2d;
import ks.math.vmatrix;
import ks.platform;
import ks.tier1.byte_reader;
import ks.tier1.convar;
import ks.tier1.filename_table;
import ks.tier1.fixed_pool;
import ks.tier1.interfaces;
import ks.tier1.intern_pool;
import ks.tier1.keyvalues;
import ks.tier1.kvpacker;
import ks.tier1.string_ops;
import ks.tier1.strtools;
import ks.tier1.timeutils;
import ks.tier1.uniqueid;
import ks.vstdlib.callqueue;
import ks.vstdlib.jobthread;
#include "imaterialinternal.h"
import std;
import std.compat;
#include "bitmap/tgaloader.h"
#include "colorspace.h"
#include "materialsystem/imaterialvar.h"
#include "materialsystem/itexture.h"
#include "materialsystem_global.h"
#include "shaderapi/ishaderapi.h"
#include "materialsystem/imaterialproxy.h"							   
#include "shadersystem.h"
#include "materialsystem/imaterialproxyfactory.h"
#include "IHardwareConfigInternal.h"
#include "filesystem.h"
#include "shaderapi/ishaderutil.h"
#include "vtf/vtf.h"
#include "texturemanager.h"
#include "itextureinternal.h"
#include "ifilelist.h"

//static ConVar mat_debug_material_reference_name( "mat_debug_material_reference_name", "", FCVAR_RELEASE, "Substring to debug material references (e.g., 'particle/' to trace particle materials)" );

#include "cmaterial.h"



// NOTE: This must be the last file included

static ConVar mat_processtoolvars( "mat_processtoolvars", "0" ); // 0 = Ignore tool material variables (e.g. %foo) at runtime (default)
                                                                 // 1 = Process tool material variables at runtime (required for dynamic level builds via VBSP2LIB)
// Forward decls of helper functions for dealing with patch vmts.
static void ApplyPatchKeyValues( KeyValues &keyValues, KeyValues &patchKeyValues );
static bool AccumulateRecursiveVmtPatches( KeyValues &patchKeyValuesOut, KeyValues **ppBaseKeyValuesOut,
										   const KeyValues& keyValues, const char *pPathID, std::vector< FileNameHandle_t > *pIncludes );


//-----------------------------------------------------------------------------
// Parser utilities
//-----------------------------------------------------------------------------
static inline bool IsWhitespace( char c )
{
	return c == ' ' || c == '\t';
}

static inline bool IsEndline( char c )
{
	return c == '\n' || c == '\0';
}

static inline bool IsVector( char const* v )
{
	while (IsWhitespace(*v))
	{
		++v;
		if (IsEndline(*v))
			return false;
	}
	return *v == '[' || *v == '{';
}


//-----------------------------------------------------------------------------
// Methods to create state snapshots
//-----------------------------------------------------------------------------

struct EditorRenderStateList_t : public ks::pooled< EditorRenderStateList_t >
{
	// Store combo of alpha, color, fixed-function baked lighting, flashlight, editor mode
	RenderPassList_t m_Snapshots[SNAPSHOT_COUNT_GBUFFER];

	private:
		static ks::fixed_pool s_Allocator;
		friend class ks::pooled< EditorRenderStateList_t >;
};

struct StandardRenderStateList_t : public ks::pooled< StandardRenderStateList_t >
{
	// Store combo of alpha, color, fixed-function baked lighting, flashlight
	RenderPassList_t m_Snapshots[SNAPSHOT_COUNT_NORMAL];

	private:
		static ks::fixed_pool s_Allocator;
		friend class ks::pooled< StandardRenderStateList_t >;
};

ks::fixed_pool EditorRenderStateList_t::s_Allocator( sizeof(EditorRenderStateList_t), 256, ks::fixed_pool::grow::fast, "EditorRenderStateList_t pool", alignof(EditorRenderStateList_t) );
ks::fixed_pool StandardRenderStateList_t::s_Allocator( sizeof(StandardRenderStateList_t), 256, ks::fixed_pool::grow::fast, "StandardRenderStateList_t pool", alignof(StandardRenderStateList_t) );


//-----------------------------------------------------------------------------
// class factory methods
//-----------------------------------------------------------------------------
ks::fixed_pool IMaterial::s_Allocator( sizeof(IMaterial), 256, ks::fixed_pool::grow::fast, "IMaterial pool", alignof(IMaterial) );

IMaterial* IMaterial::CreateMaterial( char const* pMaterialName, const char *pTextureGroupName, KeyValues *pVMTKeyValues )
{
	MaterialLock_t hMaterialLock = MaterialSystem()->Lock();
	IMaterial *pResult = new IMaterial( pMaterialName, pTextureGroupName, pVMTKeyValues );
	MaterialSystem()->Unlock( hMaterialLock );
	return pResult;
}

void IMaterial::DestroyMaterial( IMaterial* pMaterial )
{
	MaterialLock_t hMaterialLock = MaterialSystem()->Lock();
	if (pMaterial)
	{
		IMaterial* pMatImp = static_cast<IMaterial*>(pMaterial);
		// deletion of the error material is deferred until after all other materials have been deleted.
		if ( !pMatImp->IsErrorMaterial() )
		{
			delete pMatImp;
		}
	}
	MaterialSystem()->Unlock( hMaterialLock );
}

//-----------------------------------------------------------------------------
// constructor, destructor
//-----------------------------------------------------------------------------
IMaterial::IMaterial( char const* materialName, const char *pTextureGroupName, KeyValues *pKeyValues )
{
	ks::ScratchArena<> scratch;
	m_Reflectivity.Init( 0.2f, 0.2f, 0.2f );
	int len = V_strlen(materialName);
	char* pTemp = (char*)scratch.AllocBytes( len + 1 );

	// Strip off the extension
	V_StripExtension( materialName, pTemp, len+1 );
	V_strlower( pTemp );


	// Convert it to a symbol
	m_Name = ks::global_symbols().intern( pTemp );

#ifdef _DEBUG
	m_pDebugName = new char[strlen(pTemp) + 1];
	V_strncpy( m_pDebugName, pTemp, strlen(pTemp) + 1 );
#endif

	m_bShouldReloadFromWhitelist = false;
	m_Flags = 0;
	m_pShader = nullptr;
	m_pShaderParams = nullptr;
	m_RefCount = 0;
	m_representativeTexture = nullptr;
	m_ppProxies = nullptr;
	m_ProxyCount = 0;
	m_VarCount = 0;
	m_MappingWidth = m_MappingHeight = 0;
	m_iEnumerationID = 0;
	m_minLightmapPageID = m_maxLightmapPageID = 0;
	m_TextureGroupName = ks::global_symbols().intern( ks::nz( pTextureGroupName ) );
	m_pVMTKeyValues = pKeyValues;
	if (m_pVMTKeyValues)
	{
		m_Flags |= MATERIAL_IS_MANUALLY_CREATED; 
	}

	if ( pTemp[0] == '/' && pTemp[1] == '/' && pTemp[2] != '/' )
	{
		m_Flags |= MATERIAL_USES_UNC_FILENAME;
	}

	// Initialize the renderstate to something indicating nothing should be drawn
	m_ShaderRenderState.m_Flags = 0;
	m_ShaderRenderState.m_VertexFormat = m_ShaderRenderState.m_VertexUsage = 0;
	m_ShaderRenderState.m_pSnapshots = CreateRenderPassList(); 
	m_ChangeID = 0;

}

IMaterial::~IMaterial()
{
	if ( m_bSubRect )
	{
		Uncache( );

		const bool s_bTextMode = false;

		if( m_nRefCount != 0 && !s_bTextMode )
		{
			DevWarning( 1, "Reference Count for Material %s (%d) != 0\n", GetName(), m_nRefCount );
		}

		if ( m_pMaterialPage )
		{
			m_pMaterialPage->DecrementReferenceCountImmediate();
			m_pMaterialPage = nullptr;
		}

		if ( m_pModelMaterialPage )
		{
			m_pModelMaterialPage->DecrementReferenceCountImmediate();
			m_pModelMaterialPage = nullptr;
		}

		if ( m_pSubRectVMTKeyValues )
		{
			m_pSubRectVMTKeyValues->deleteThis();
			m_pSubRectVMTKeyValues = nullptr;
		}

	#ifdef _DEBUG
		if ( m_pSubRectDebugName )
		{
			delete[] m_pSubRectDebugName;
			m_pSubRectDebugName = nullptr;
		}
	#endif
		return;
	}

	MaterialSystem()->UnbindMaterial( this );

	Uncache();

	const bool s_bTextMode = false;

	if ( m_RefCount != 0 && !s_bTextMode )
	{
	    DevWarning( 1, "Reference Count for Material %s (%d) != 0\n", GetName(), (int) m_RefCount );
	}

	if ( m_pVMTKeyValues )
	{
		m_pVMTKeyValues->deleteThis();
		m_pVMTKeyValues = nullptr;
	}

	DestroyRenderPassList( m_ShaderRenderState.m_pSnapshots ); 

	m_representativeTexture = nullptr;

#ifdef _DEBUG
	delete[] m_pDebugName;
#endif

}


void IMaterial::ClearContextData()
{
	if ( m_bSubRect )
		return;

	int nSnapshotCount = SnapshotTypeCount();
	for( int i = 0 ; i < nSnapshotCount ; i++ )
	{
		RenderPassList_t &renderPassList = m_ShaderRenderState.m_pSnapshots[i];
		for( int j = 0 ; j < renderPassList.m_nPassCount; j++ )
		{
			if ( renderPassList.m_pContextData[j] )
			{
				DestroyShaderContextData( renderPassList.m_pContextData[j] );
				renderPassList.m_pContextData[j] = nullptr;
			}
		}
	}
}

//-----------------------------------------------------------------------------
// Sets new VMT shader parameters for the material
//-----------------------------------------------------------------------------
void IMaterial::SetShaderAndParams( KeyValues *pKeyValues )
{
	if ( m_bSubRect )
	{
		Uncache();

		if ( m_pSubRectVMTKeyValues )
		{
			m_pSubRectVMTKeyValues->deleteThis();
			m_pSubRectVMTKeyValues = nullptr;
		}

		m_pSubRectVMTKeyValues = pKeyValues ? pKeyValues->MakeCopy() : nullptr;
		if (m_pSubRectVMTKeyValues)
		{
			m_fLocal |= MATERIALSUBRECT_IS_MANUALLY_CREATED; 
		}

		if ( g_pShaderDevice->IsUsingGraphics() )
		{
			Precache();
		}
		return;
	}
	Uncache();

	if ( m_pVMTKeyValues )
	{
		m_pVMTKeyValues->deleteThis();
		m_pVMTKeyValues = nullptr;
	}

	m_pVMTKeyValues = pKeyValues ? pKeyValues->MakeCopy() : nullptr;
	if ( m_pVMTKeyValues )
	{
		m_Flags |= MATERIAL_IS_MANUALLY_CREATED; 
	}

	// Apply patches
	const char *pMaterialName = GetName();
	char pFileName[MAX_PATH];
	const char *pPathID = "GAME";
	if ( !UsesUNCFileName() )
	{
		V_snprintf( pFileName, sizeof( pFileName ), "materials/%s.vmt", pMaterialName );
	}
	else
	{
		V_snprintf( pFileName, sizeof( pFileName ), "%s.vmt", pMaterialName );
		if ( pMaterialName[0] == '/' && pMaterialName[1] == '/' && pMaterialName[2] != '/' )
		{
			// UNC, do full search
			pPathID = nullptr;
		}
	}

	KeyValues *pLoadedKeyValues = new KeyValues( "vmt" );
	if ( pLoadedKeyValues->LoadFromFile( g_pFullFileSystem, pFileName, pPathID ) )
	{
		// Load succeeded, check if it's a patch file
		if ( V_stricmp( pLoadedKeyValues->GetName(), "patch" ) == 0 )
		{
			// it's a patch file, recursively build up patch keyvalues
			KeyValues *pPatchKeyValues = new KeyValues( "vmt_patch" );
			bool bSuccess = AccumulateRecursiveVmtPatches( *pPatchKeyValues, nullptr, *pLoadedKeyValues, pPathID, nullptr );
			if ( bSuccess )
			{
				// Apply accumulated patches to final vmt
				ApplyPatchKeyValues( *m_pVMTKeyValues, *pPatchKeyValues );
			}
			pPatchKeyValues->deleteThis();
		}
	}
	pLoadedKeyValues->deleteThis();

	if ( g_pShaderDevice->IsUsingGraphics() )
	{
		Precache();
	}
}


//-----------------------------------------------------------------------------
// Creates, destroys snapshots
//-----------------------------------------------------------------------------
RenderPassList_t * IMaterial::CreateRenderPassList()
{
	RenderPassList_t *pRenderPassList;
	if ( !( MaterialSystem()->GetConfigurationFlags() & 
			( MATCONFIG_FLAGS_SUPPORT_GBUFFER | MATCONFIG_FLAGS_SUPPORT_EDITOR ) ) )
	{
		StandardRenderStateList_t *pList = new StandardRenderStateList_t;
		pRenderPassList = (RenderPassList_t*)pList->m_Snapshots;
	}
	else
	{
		EditorRenderStateList_t *pList = new EditorRenderStateList_t;
		pRenderPassList = (RenderPassList_t*)pList->m_Snapshots;
	}

	int nSnapshotCount = SnapshotTypeCount();
	std::memset( pRenderPassList, 0, nSnapshotCount * sizeof(RenderPassList_t) );
	return pRenderPassList;
}

void IMaterial::DestroyRenderPassList( RenderPassList_t *pPassList )
{
	if ( !pPassList )
		return;

	int nSnapshotCount = SnapshotTypeCount();
	for( int i = 0 ; i < nSnapshotCount ; i++ )
	{
		for( int j = 0 ; j < pPassList[i].m_nPassCount; j++ )
		{
			if ( pPassList[i].m_pContextData[j] )
			{
				DestroyShaderContextData( pPassList[i].m_pContextData[j] );
				pPassList[i].m_pContextData[j] = nullptr;
			}
			if ( pPassList[i].m_pInstanceData[j] )
			{
				delete pPassList[i].m_pInstanceData[j];
				pPassList[i].m_pInstanceData[j] = nullptr;
			}
		}
	}
	if ( !( MaterialSystem()->GetConfigurationFlags() & 
			( MATCONFIG_FLAGS_SUPPORT_GBUFFER | MATCONFIG_FLAGS_SUPPORT_EDITOR ) ) )
	{
		StandardRenderStateList_t *pList = (StandardRenderStateList_t*)pPassList;
		delete pList;
	}
	else
	{
		EditorRenderStateList_t *pList = (EditorRenderStateList_t*)pPassList;
		delete pList;
	}
}

	
//-----------------------------------------------------------------------------
// Gets the renderstate
//-----------------------------------------------------------------------------
ShaderRenderState_t * IMaterial::GetRenderState()
{
	if ( m_bSubRect )
		return m_pMaterialPage->GetRenderState();
	Precache_Inline();
	return &m_ShaderRenderState;
}


//-----------------------------------------------------------------------------
// Returns a dummy material variable
//-----------------------------------------------------------------------------
IMaterialVar* IMaterial::GetDummyVariable()
{
	static IMaterialVar* pDummyVar = 0;
	if (!pDummyVar)
		pDummyVar = IMaterialVar::Create( 0, "$dummyVar", 0 );

	return pDummyVar;
}


//-----------------------------------------------------------------------------
// Cleans up shader parameters
//-----------------------------------------------------------------------------
void IMaterial::CleanUpShaderParams()
{
	if( m_pShaderParams )
	{
		for (int i = 0; i < m_VarCount; ++i)
		{
			IMaterialVar::Destroy( m_pShaderParams[i] );
		}

		g_pMemAlloc->Free( m_pShaderParams );
		m_pShaderParams = 0;
	}
	m_VarCount = 0;
}


//-----------------------------------------------------------------------------
// Initializes the material proxy
//-----------------------------------------------------------------------------
void IMaterial::InitializeMaterialProxy( KeyValues* pFallbackKeyValues )
{
	IMaterialProxyFactory *pMaterialProxyFactory;
	pMaterialProxyFactory = MaterialSystem()->GetMaterialProxyFactory();	
	if( !pMaterialProxyFactory )
		return;

	// See if we've got a proxy section; obey fallbacks
	KeyValues* pProxySection = pFallbackKeyValues->FindKey("Proxies");
	if (!pProxySection)
		return;

	// Iterate through the section + create all of the proxies
	int proxyCount = 0;
	IMaterialProxy* ppProxies[256];
	KeyValues* pProxyKey = pProxySection->GetFirstSubKey();
	for ( ; pProxyKey; pProxyKey = pProxyKey->GetNextKey() )
	{
		// Each of the proxies should themselves be databases
		IMaterialProxy* pProxy = pMaterialProxyFactory->CreateProxy( pProxyKey->GetName() );
		if (!pProxy)
		{
			Warning( "Error: Material \"%s\" : proxy \"%s\" not found!\n", GetName(), pProxyKey->GetName() );
			continue;
		}

		if (!pProxy->Init( this, pProxyKey ))
		{
			pMaterialProxyFactory->DeleteProxy( pProxy );
			Warning( "Error: Material \"%s\" : proxy \"%s\" unable to initialize!\n", GetName(), pProxyKey->GetName() );
		}
		else
		{
			ppProxies[proxyCount] = pProxy;
			++proxyCount;
			if ( proxyCount >= std::size( ppProxies ) )
			{
				Warning( "Error: Material \"%s\" has more than %lu proxies!\n", GetName(), ( unsigned long )std::size( ppProxies ) );
				break;
			}
		}
	}

	// Allocate space for the number of proxies we successfully made...
	m_ProxyCount = proxyCount;
	if (proxyCount)
	{
		m_ppProxies = (IMaterialProxy**)MemAlloc_Alloc( proxyCount * sizeof(IMaterialProxy*) );
		std::memcpy( m_ppProxies, ppProxies, proxyCount * sizeof(IMaterialProxy*) );
	}
	else
	{
		m_ppProxies = 0;
	}
}


//-----------------------------------------------------------------------------
// Cleans up the material proxy
//-----------------------------------------------------------------------------
void IMaterial::CleanUpMaterialProxy()
{
	if ( !m_ProxyCount )
		return;

	IMaterialProxyFactory *pMaterialProxyFactory;
	pMaterialProxyFactory = MaterialSystem()->GetMaterialProxyFactory();	
	if ( !pMaterialProxyFactory )
		return;

	// Clean up material proxies
	for ( int i = m_ProxyCount; --i >= 0; )
	{
		pMaterialProxyFactory->DeleteProxy( m_ppProxies[i] );
	}
	g_pMemAlloc->Free( m_ppProxies );

	m_ppProxies = nullptr;
	m_ProxyCount = 0;
}


static char const *GetVarName( KeyValues *pVar )
{
	char const *pVarName = pVar->GetName();
	char const *pQuestion = std::strchr( pVarName, '?' );
	if (! pQuestion )
		return pVarName;
	else
		return pQuestion + 1;
}

//-----------------------------------------------------------------------------
// Finds the index of the material var associated with a var
//-----------------------------------------------------------------------------
static int FindMaterialVar( IShader* pShader, char const* pVarName )
{
	if ( !pShader )
		return -1;

	// Strip preceeding spaces
	pVarName += std::strspn( pVarName, " \t" );

	for (int i = pShader->GetParamCount(); --i >= 0; )
	{
		// Makes the parser a little more lenient.. strips off bogus spaces in the var name.
		const char *pParamName = pShader->GetParamInfo(i).m_pName;
		const char *pFound = V_stristr( pVarName, pParamName );

		// The found string had better start with the first non-whitespace character
		if ( pFound != pVarName )
			continue;

		// Strip spaces at the end
		int nLen = V_strlen( pParamName );
		pFound += nLen;
		while ( true )
		{
			if ( !pFound[0] )
				return i;

			if ( !IsWhitespace( pFound[0] ) )
				break;

			++pFound;
		}
	}
	return -1;
}


//-----------------------------------------------------------------------------
// Creates a vector material var
//-----------------------------------------------------------------------------
int ParseVectorFromKeyValueString( KeyValues *pKeyValue, const char *pMaterialName, float vecVal[4] )
{
	char const* pScan = pKeyValue->GetString();
	bool divideBy255 = false;

	// skip whitespace
	while( IsWhitespace(*pScan) )
	{
		++pScan;
	}

	if( *pScan == '{' )
	{
		divideBy255 = true;
	}
	else
	{
		contract_assert( *pScan == '[' );
	}
	
	// skip the '['
	++pScan;
	int i;
	for( i = 0; i < 4; i++ )
	{
		// skip whitespace
		while( IsWhitespace(*pScan) )
		{
			++pScan;
		}

		if( IsEndline(*pScan) || *pScan == ']' || *pScan == '}' )
		{
			if (*pScan != ']' && *pScan != '}')
			{
				Warning( "Warning in .VMT file (%s): no ']' or '}' found in vector key \"%s\".\n"
					"Did you forget to surround the vector with \"s?\n", pMaterialName, pKeyValue->GetName() );
			}

			// allow for vec2's, etc.
			vecVal[i] = 0.0f;
			break;
		}

		char* pEnd;

		vecVal[i] = std::strtod( pScan, &pEnd );
		if (pScan == pEnd)
		{
			Warning( "Error in .VMT file: error parsing vector element \"%s\" in \"%s\"\n", pKeyValue->GetName(), pMaterialName );
			return 0;
		}

		pScan = pEnd;
	}

	if( divideBy255 )
	{
		vecVal[0] *= ( 1.0f / 255.0f );
		vecVal[1] *= ( 1.0f / 255.0f );
		vecVal[2] *= ( 1.0f / 255.0f );
		vecVal[3] *= ( 1.0f / 255.0f );
	}

	return i;
}

static IMaterialVar* CreateVectorMaterialVarFromKeyValue( IMaterial* pMaterial, KeyValues* pKeyValue )
{
	char const *pszName = GetVarName( pKeyValue );
	float vecVal[4];
	int nDim = ParseVectorFromKeyValueString( pKeyValue, pszName, vecVal );
	if ( nDim == 0 )
		return nullptr;

	// Create the variable!
	return IMaterialVar::Create( pMaterial, pszName, vecVal, nDim );
}

//-----------------------------------------------------------------------------
// Creates a vector material var
//-----------------------------------------------------------------------------
static IMaterialVar* CreateMatrixMaterialVarFromKeyValue( IMaterial* pMaterial, KeyValues* pKeyValue )
{
	char const* pScan = pKeyValue->GetString();
	char const *pszName = GetVarName( pKeyValue );

	// Matrices can be specified one of two ways:
	// [ # # # #  # # # #  # # # #  # # # # ]
	// or
	// center # # scale # # rotate # translate # #

	VMatrix mat;
	int count = std::sscanf( pScan, " [ %f %f %f %f  %f %f %f %f  %f %f %f %f  %f %f %f %f ]",
		&mat.m[0][0], &mat.m[0][1], &mat.m[0][2], &mat.m[0][3],
		&mat.m[1][0], &mat.m[1][1], &mat.m[1][2], &mat.m[1][3],
		&mat.m[2][0], &mat.m[2][1], &mat.m[2][2], &mat.m[2][3],
		&mat.m[3][0], &mat.m[3][1], &mat.m[3][2], &mat.m[3][3] );
	if (count == 16)
	{
		return IMaterialVar::Create( pMaterial, pszName, mat );
	}

	Vector2D scale, center;
	float angle;
	Vector2D translation;

	//scan for pre-rotation scale and translation with assumed center syntax
	count = sscanf( pScan, " scale %f %f translate %f %f rotate %f",
		&scale.x, &scale.y, &translation.x, &translation.y, &angle );
	if (count == 5)
	{
		VMatrix temp;

		MatrixBuildTranslation( mat, translation.x - 0.5, translation.y - 0.5, 0.0f );
		MatrixBuildScale( temp, scale.x, scale.y, 1.0f );
		MatrixMultiply( mat, temp, mat );
		MatrixBuildRotateZ( temp, angle );
		MatrixMultiply( mat, temp, mat );

		Vector2D vOffset;
		vOffset.Init( 0.5f / ( scale.x != 0 ? scale.x : 1.0 ), 0.5f / ( scale.y != 0 ? scale.y : 1.0 ) );
		Vector2DRotate( vOffset, -angle, vOffset );

		MatrixBuildTranslation( temp, vOffset.x, vOffset.y, 0.0f );
		MatrixMultiply( mat, temp, mat );

		return IMaterialVar::Create( pMaterial, pszName, mat );
	}

	count = sscanf( pScan, " center %f %f scale %f %f rotate %f translate %f %f",
		&center.x, &center.y, &scale.x, &scale.y, &angle, &translation.x, &translation.y );
	if (count != 7)
		return nullptr;

	VMatrix temp;
	MatrixBuildTranslation( mat, -center.x, -center.y, 0.0f );
	MatrixBuildScale( temp, scale.x, scale.y, 1.0f );
	MatrixMultiply( temp, mat, mat );
	MatrixBuildRotateZ( temp, angle );
	MatrixMultiply( temp, mat, mat );
	MatrixBuildTranslation( temp, center.x + translation.x, center.y + translation.y, 0.0f );
	MatrixMultiply( temp, mat, mat );

	// Create the variable!
	return IMaterialVar::Create( pMaterial, pszName, mat );
}


//-----------------------------------------------------------------------------
// Creates a material var from a key value
//-----------------------------------------------------------------------------

static IMaterialVar* CreateMaterialVarFromKeyValue( IMaterial* pMaterial, KeyValues* pKeyValue )
{
	char const *pszName = GetVarName( pKeyValue );
	switch( pKeyValue->GetDataType() )
	{
		case KeyValues::TYPE_INT:
			return IMaterialVar::Create( pMaterial, pszName, pKeyValue->GetInt() );
			
		case KeyValues::TYPE_FLOAT:
			return IMaterialVar::Create( pMaterial, pszName, pKeyValue->GetFloat() );
			
		case KeyValues::TYPE_STRING:
		{
			char const* pString = pKeyValue->GetString();
			if (!pString || !pString[0])
				return 0;
			
			// Look for matrices
			IMaterialVar *pMatrixVar = CreateMatrixMaterialVarFromKeyValue( pMaterial, pKeyValue );
			if (pMatrixVar)
				return pMatrixVar;
			
			// Look for vectors
			if (!IsVector(pString))
				return IMaterialVar::Create( pMaterial, pszName, pString );
			
			// Parse the string as a vector...
			return CreateVectorMaterialVarFromKeyValue( pMaterial, pKeyValue );
		}
	}
	
	return 0;
}


//-----------------------------------------------------------------------------
// Reads out common flags, prevents them from becoming material vars
//-----------------------------------------------------------------------------
int IMaterial::FindMaterialVarFlag( char const* pFlagName ) const
{
	// Strip preceeding spaces
	while ( pFlagName[0] )
	{
		if ( !IsWhitespace( pFlagName[0] ) )
			break;

		++pFlagName;
	}

	for( int i = 0; *ShaderSystem()->ShaderStateString(i); ++i )
	{
		const char *pStateString = ShaderSystem()->ShaderStateString(i);
		const char *pFound = V_stristr( pFlagName, pStateString );

		// The found string had better start with the first non-whitespace character
		if ( pFound != pFlagName )
			continue;

		// Strip spaces at the end
		int nLen = V_strlen( pStateString );
		pFound += nLen;
		while ( true )
		{
			if ( !pFound[0] )
				return (1 << i);

			if ( !IsWhitespace( pFound[0] ) )
				break;

			++pFound;
		}
	}
	return 0;
}


//-----------------------------------------------------------------------------
// Print material flags
//-----------------------------------------------------------------------------
void IMaterial::PrintMaterialFlags( int flags, int flagsDefined )
{
	int i;
	for( i = 0; *ShaderSystem()->ShaderStateString(i); i++ )
	{
		if( flags & ( 1<<i ) )
		{
			Warning( "%s|", ShaderSystem()->ShaderStateString(i) );
		}
	}
	Warning( "\n" );
}


//-----------------------------------------------------------------------------
// Parses material flags
//-----------------------------------------------------------------------------
bool IMaterial::ParseMaterialFlag( KeyValues* pParseValue, IMaterialVar* pFlagVar, IMaterialVar* pFlagDefinedVar, bool parsingOverrides, int& flagMask, int& overrideMask )
{
	// See if the var is a flag...
	int flagbit = FindMaterialVarFlag( GetVarName( pParseValue ) );
	if (!flagbit)
		return false;

	// Allow for flag override
	int testMask = parsingOverrides ? overrideMask : flagMask;
	if (testMask & flagbit)
	{
		Warning("Error! Flag \"%s\" is multiply defined in material \"%s\"!\n", pParseValue->GetName(), GetName() );
		return true;
	}

	// Make sure overrides win
	if (overrideMask & flagbit)
		return true;

	if (parsingOverrides)
		overrideMask |= flagbit;
	else
		flagMask |= flagbit;

	// If so, then set the flag bit
	if (pParseValue->GetInt())
		pFlagVar->SetIntValue( pFlagVar->GetIntValue() | flagbit );
	else
		pFlagVar->SetIntValue( pFlagVar->GetIntValue() & (~flagbit) );

	// Mark the flag as being defined
	pFlagDefinedVar->SetIntValue( pFlagDefinedVar->GetIntValue() | flagbit );

/*
	if( stristr( m_pDebugName, "glasswindow064a" ) )
	{
		Warning( "flags\n" );
		PrintMaterialFlags( pFlagVar->GetIntValue(), pFlagDefinedVar->GetIntValue() );
	}
*/
	
	return true;
}


ConVar mat_reduceparticles( "mat_reduceparticles",  "0" );

extern ConVar gpu_level;
bool IMaterial::ShouldSkipVar( KeyValues *pVar, bool *pWasConditional )
{
	char const *pVarName = pVar->GetName();
	char const *pQuestion = std::strchr( pVarName, '?' );
	if ( ( ! pQuestion ) || (pQuestion == pVarName ) )
	{
		*pWasConditional = false;							// unconditional var
		return false;
	}
	else
	{
		bool bShouldSkip = true;
		*pWasConditional = true;
		// parse the conditional part
		char pszConditionName[256];
		V_strncpy( pszConditionName, pVarName, 1+pQuestion-pVarName );
		char const *pCond = pszConditionName;
		bool bToggle = false;
		if ( pCond[0] == '!' )
		{
			pCond++;
			bToggle = true;
		}

		if ( ! stricmp( pCond, "lowfill" ) )
		{
			bShouldSkip = !mat_reduceparticles.GetBool();
		}
		else if ( ! stricmp( pCond, "hdr" ) )
		{
			bShouldSkip = ( HardwareConfig()->GetHDRType() == HDR_TYPE_NONE );
		}
		else if ( ! stricmp( pCond, "srgb" ) )
		{
			bShouldSkip = ( !HardwareConfig()->UsesSRGBCorrectBlending() );
		}
		else if ( ! stricmp( pCond, "srgb_gameconsole" ) )
		{
			bShouldSkip = true;
		}
		else if ( ! stricmp( pCond, "srgb_pc" ) )
		{
			bShouldSkip = !HardwareConfig()->UsesSRGBCorrectBlending();
		}
		else if ( ! stricmp( pCond, "ldr" ) )
		{
			bShouldSkip = ( HardwareConfig()->GetHDRType() != HDR_TYPE_NONE );
		}
		else if ( ! stricmp( pCond, "GPU>=3" ) )
		{
			bShouldSkip = gpu_level.GetInt() < 3;
		}
		else if ( ! stricmp( pCond, "GPU>=2" ) )
		{
			bShouldSkip = gpu_level.GetInt() < 2;
		}
		else if ( ! stricmp( pCond, "GPU>=1" ) )
		{
			bShouldSkip = gpu_level.GetInt() < 1;
		}
		else if ( ! stricmp( pCond, "GPU<2" ) )
		{
			bShouldSkip = gpu_level.GetInt() >= 2;
		}
		else if ( ! stricmp( pCond, "GPU<3" ) )
		{
			bShouldSkip = gpu_level.GetInt() >= 3;
		}
		else if ( ! stricmp( pCond, "GPU<1" ) )
		{
			bShouldSkip = gpu_level.GetInt() >= 1;
		}
		else if ( ! stricmp( pCond, "360" ) )
		{
			bShouldSkip = true;
		}
		else if ( ! stricmp( pCond, "SonyPS3" ) )
		{
			bShouldSkip = true;
		}
		else if ( ! stricmp( pCond, "gameconsole" ) )
		{
			bShouldSkip = true;
		}
		else if ( ! stricmp( pCond, "LowQualityCSM" ) )
		{
			bShouldSkip = HardwareConfig()->SupportsBilinearPCFSampling() && ( materials->GetCurrentConfigForVideoCard().GetCSMQualityMode() > CSMQUALITY_LOW );
		}
		else if ( ! stricmp( pCond, "HighQualityCSM" ) )
		{
			bShouldSkip = !HardwareConfig()->SupportsBilinearPCFSampling() || ( materials->GetCurrentConfigForVideoCard().GetCSMQualityMode() < CSMQUALITY_HIGH );
		}
		else
		{
			Warning( "unrecognized conditional test %s in %s\n", pVarName, GetName() );
		}

		return bShouldSkip ^ bToggle;
	}
}


//-----------------------------------------------------------------------------
// Computes the material vars for the shader
//-----------------------------------------------------------------------------
int IMaterial::ParseMaterialVars( IShader* pShader, KeyValues& keyValues, KeyValues* pOverrideKeyValues, bool modelDefault, IMaterialVar** ppVars )
{
	IMaterialVar* pNewVar;
	bool pOverride[256];
	bool bWasConditional[256];
	int overrideMask = 0;
	int flagMask = 0;

	std::memset( ppVars, 0, 256 * sizeof(IMaterialVar*) );
	memset( pOverride, 0, sizeof( pOverride ) );
	memset( bWasConditional, 0, sizeof( bWasConditional ) );

	// Create the flag var...
	// Set model mode if we fell back from a model mode shader
	int modelFlag = modelDefault ? MATERIAL_VAR_MODEL : 0;
	ppVars[FLAGS] = IMaterialVar::Create( this, "$flags", modelFlag );
	ppVars[FLAGS_DEFINED] = IMaterialVar::Create( this, "$flags_defined", modelFlag );
	ppVars[FLAGS2] = IMaterialVar::Create( this, "$flags2", 0 );
	ppVars[FLAGS_DEFINED2] = IMaterialVar::Create( this, "$flags_defined2", 0 );

	int numParams = pShader ? pShader->GetParamCount() : 0;
	int varCount = numParams;

	bool parsingOverrides = (pOverrideKeyValues != 0);
	KeyValues* pVar = pOverrideKeyValues ? pOverrideKeyValues->GetFirstSubKey() : keyValues.GetFirstSubKey();
	while( pVar )
	{
		bool bProcessThisOne = true;

		bool bIsConditionalVar;
		
		// See if the var is a flag...
		if ( 
			ShouldSkipVar( pVar, &bIsConditionalVar ) ||	// should skip?
			( ( pVar->GetName()[0] == '%' ) && ( g_pShaderDevice->IsUsingGraphics() ) && ( !MaterialSystem()->CanUseEditorMaterials() ) && !mat_processtoolvars.GetInt() ) || // is an editor var?
			ParseMaterialFlag( pVar, ppVars[FLAGS], ppVars[FLAGS_DEFINED], parsingOverrides, flagMask, overrideMask ) || // is a flag?
			ParseMaterialFlag( pVar, ppVars[FLAGS2], ppVars[FLAGS_DEFINED2], parsingOverrides, flagMask, overrideMask )
			)
			bProcessThisOne = false;

		if ( bProcessThisOne )
		{
			// See if the var is one of the shader params
			int varIdx = FindMaterialVar( pShader, GetVarName( pVar ) );
			
			// Check for multiply defined or overridden
			if (varIdx >= 0)
			{
				if (ppVars[varIdx] && (! bIsConditionalVar ) )
				{
					if ( !pOverride[varIdx] || parsingOverrides )
					{
						Warning("Error! Variable \"%s\" is multiply defined in material \"%s\"!\n", pVar->GetName(), GetName() );
					}
					goto nextVar;
				}
			}
			else
			{
				int i;
				for ( i = numParams; i < varCount; ++i)
				{
					contract_assert( ppVars[i] );
					if (!stricmp( ppVars[i]->GetName(), pVar->GetName() ))
						break;
				}
				if (i != varCount)
				{
					if ( !pOverride[i] || parsingOverrides )
					{
						Warning("Error! Variable \"%s\" is multiply defined in material \"%s\"!\n", pVar->GetName(), GetName() );
					}
					goto nextVar;
				}
			}

			// Create a material var for this dudely dude; could be zero...
			pNewVar = CreateMaterialVarFromKeyValue( this, pVar );
			if (!pNewVar) 
				goto nextVar;

			if (varIdx < 0)
			{
				varIdx = varCount++;
			}
			if ( ppVars[varIdx] )
			{
				IMaterialVar::Destroy( ppVars[varIdx] );
			}
			ppVars[varIdx] = pNewVar;
			if (parsingOverrides)
				pOverride[varIdx] = true;
			bWasConditional[varIdx] = bIsConditionalVar;

		}

nextVar:
		pVar = pVar->GetNextKey();
		if (!pVar && parsingOverrides)
		{
			pVar = keyValues.GetFirstSubKey();
			parsingOverrides = false;
		}
	}

	// Create undefined vars for all the actual material vars
	for (int i = 0; i < numParams; ++i)
	{
		if (!ppVars[i])
			ppVars[i] = IMaterialVar::Create( this, pShader->GetParamInfo(i).m_pName );
	}

	return varCount;
}


static KeyValues *CheckConditionalFakeShaderName( char const *pShaderName, char const *pSuffixName,
												  KeyValues *pKeyValues )
{
	KeyValues *pFallbackSection = pKeyValues->FindKey( pSuffixName );
	if (pFallbackSection)
		return pFallbackSection;

	char nameBuf[256];
	V_snprintf( nameBuf, sizeof(nameBuf), "%s_%s", pShaderName, pSuffixName );
	pFallbackSection = pKeyValues->FindKey( nameBuf );

	if (pFallbackSection)
		return pFallbackSection;

	return nullptr;
}


static KeyValues *FindBuiltinFallbackBlock( char const *pShaderName, KeyValues *pKeyValues )
{
	// handle "fake" shader fallbacks which are conditional upon mode. like _hdr_dx9, etc
	int nGPULevel = gpu_level.GetInt();
	if ( nGPULevel < 1 )
	{
		KeyValues *pRet = CheckConditionalFakeShaderName( pShaderName,"GPU<1", pKeyValues );
		if ( pRet )
			return pRet;
	}
	if ( nGPULevel < 2 )
	{
		KeyValues *pRet = CheckConditionalFakeShaderName( pShaderName,"GPU<2", pKeyValues );
		if ( pRet )
			return pRet;
	}
	if ( nGPULevel >= 1 )
	{
		KeyValues *pRet = CheckConditionalFakeShaderName( pShaderName,"GPU>=1", pKeyValues );
		if ( pRet )
			return pRet;
	}
	if ( nGPULevel >= 2 )
	{
		KeyValues *pRet = CheckConditionalFakeShaderName( pShaderName,"GPU>=2", pKeyValues );
		if ( pRet )
			return pRet;
	}
	if ( HardwareConfig()->GetDXSupportLevel() < 90 )
	{
		KeyValues *pRet = CheckConditionalFakeShaderName( pShaderName,"<DX90", pKeyValues );
		if ( pRet )
			return pRet;
	}
	if ( HardwareConfig()->GetDXSupportLevel() < 95 )
	{
		KeyValues *pRet = CheckConditionalFakeShaderName( pShaderName,"<DX95", pKeyValues );
		if ( pRet )
			return pRet;
	}
	if ( HardwareConfig()->GetDXSupportLevel() < 92 )
	{
		KeyValues *pRet = CheckConditionalFakeShaderName( pShaderName,"<DX90_20b", pKeyValues );
		if ( pRet )
			return pRet;
	}
	if ( HardwareConfig()->GetDXSupportLevel() >= 92 )
	{
		KeyValues *pRet = CheckConditionalFakeShaderName( pShaderName,">=DX90_20b", pKeyValues );
		if ( pRet )
			return pRet;
	}
	if ( HardwareConfig()->GetDXSupportLevel() <= 90 )
	{
		KeyValues *pRet = CheckConditionalFakeShaderName( pShaderName,"<=DX90", pKeyValues );
		if ( pRet )
			return pRet;
	}
	if ( HardwareConfig()->GetDXSupportLevel() >= 90 )
	{
		KeyValues *pRet = CheckConditionalFakeShaderName( pShaderName,">=DX90", pKeyValues );
		if ( pRet )
			return pRet;
	}
	if ( HardwareConfig()->GetDXSupportLevel() > 90 )
	{
		KeyValues *pRet = CheckConditionalFakeShaderName( pShaderName,">DX90", pKeyValues );
		if ( pRet )
			return pRet;
	}
	if ( HardwareConfig()->GetHDRType() != HDR_TYPE_NONE )
	{
		KeyValues *pRet = CheckConditionalFakeShaderName( pShaderName,"hdr_dx9", pKeyValues );
		if ( pRet )
			return pRet;
		pRet = CheckConditionalFakeShaderName( pShaderName,"hdr", pKeyValues );
		if ( pRet )
			return pRet;
	}
	else
	{
		KeyValues *pRet = CheckConditionalFakeShaderName( pShaderName,"ldr", pKeyValues );
		if ( pRet )
			return pRet;
	}
	if ( HardwareConfig()->UsesSRGBCorrectBlending() )
	{
		KeyValues *pRet = CheckConditionalFakeShaderName( pShaderName,"srgb", pKeyValues );
		if ( pRet )
			return pRet;
	}
	if ( HardwareConfig()->GetDXSupportLevel() >= 90 )
	{
		KeyValues *pRet = CheckConditionalFakeShaderName( pShaderName,"dx9", pKeyValues );
		if ( pRet )
			return pRet;
	}
	return nullptr;
}

//-----------------------------------------------------------------------------
// Hooks up the shader
//-----------------------------------------------------------------------------
KeyValues* IMaterial::InitializeShader( KeyValues &keyValues, KeyValues &patchKeyValues )
{
	MaterialLock_t hMaterialLock = MaterialSystem()->Lock();

	KeyValues* pCurrentFallback = &keyValues;
	KeyValues* pFallbackSection = 0;

	char szShaderName[MAX_PATH];
	char const* pShaderName = pCurrentFallback->GetName();
	if ( !pShaderName )
	{
		// I'm not quite sure how this can happen, but we'll see... 
		Warning( "Shader not specified in material %s\nUsing wireframe instead...\n", GetName() );
		contract_assert( 0 );
		pShaderName = "Wireframe_DX9";
	}
	else
	{
		// can't pass a stable reference to the key values name around
		// naive leaf functions can cause KV system to re-alloc
		V_strncpy( szShaderName, pShaderName, sizeof( szShaderName ) );
		pShaderName = szShaderName;
	}

	IShader* pShader;
	IMaterialVar* ppVars[256];
	char pFallbackShaderNameBuf[256];
	char pFallbackMaterialNameBuf[256];
	int varCount = 0;
	bool modelDefault = false;

	// Keep going until there's no more fallbacks...
	while( true )
	{
		// Find the shader for this material. Note that this may not be
		// the actual shader we use due to fallbacks...
		pShader = ShaderSystem()->FindShader( pShaderName );
		if ( !pShader )
		{
			if ( g_pShaderDevice->IsUsingGraphics() )
			{
				Warning( "Error: Material \"%s\" uses unknown shader \"%s\"\n", GetName(), pShaderName );
				//hushed Assert( 0 );
			}

			pShaderName = "Wireframe_DX9";
			pShader = ShaderSystem()->FindShader( pShaderName );

			contract_assert( pShader );
		}

#ifndef DEDICATED
		if ( !pShader ) 
		{
			MaterialSystem()->Unlock( hMaterialLock );
			return nullptr;
		}
#endif

		bool bHasBuiltinFallbackBlock = false;
		if ( !pFallbackSection )
		{
			pFallbackSection = FindBuiltinFallbackBlock( pShaderName, &keyValues );
			if( pFallbackSection )
			{
				bHasBuiltinFallbackBlock = true;
				pFallbackSection->ChainKeyValue( &keyValues );
				pCurrentFallback = pFallbackSection;
			}
		}

		// Here we must set up all flags + material vars that the shader needs
		// because it may look at them when choosing shader fallback.
		varCount = ParseMaterialVars( pShader, keyValues, pFallbackSection, modelDefault, ppVars );

		if ( !pShader )
			break;

		// Make sure we set default values before the fallback is looked for
		ShaderSystem()->InitShaderParameters( pShader, ppVars, GetName() );

		// Now that the material vars are parsed, see if there's a fallback
		// But only if we're not in the tools
/*
		if (!g_pShaderAPI->IsUsingGraphics())
			break;
*/

		// Check for a fallback; if not, we're done
		pShaderName = pShader->GetFallbackShader( ppVars );
		if (!pShaderName)
		{
			break;
		}
		// Copy off the shader name, as it may be in a materialvar in the shader
		// because we're about to delete all materialvars
		V_strncpy( pFallbackShaderNameBuf, pShaderName, 256 );
		pShaderName = pFallbackShaderNameBuf;

		// Remember the model flag if we're on dx7 or higher...
		modelDefault = ( ppVars[FLAGS]->GetIntValue() & MATERIAL_VAR_MODEL ) != 0;

		// Try to get the section associated with the fallback shader
		// Then chain it to the base data so it can override the 
		// values if it wants to
		if( !bHasBuiltinFallbackBlock )
		{
			pFallbackSection = keyValues.FindKey( pShaderName );
			if (pFallbackSection)
			{
				pFallbackSection->ChainKeyValue( &keyValues );
				pCurrentFallback = pFallbackSection;
			}
		}

		// Now, blow away all of the material vars + try again...
		for (int i = 0; i < varCount; ++i)
		{
			contract_assert( ppVars[i] );
			IMaterialVar::Destroy( ppVars[i] );
		}

		// Check the KeyValues for '$fallbackmaterial'
		// Note we have to do this *after* we chain the keyvalues 
		// based on the fallback shader	since the names of the fallback material
		// must lie within the shader-specific block usually.
		const char *pFallbackMaterial = pCurrentFallback->GetString( "$fallbackmaterial" );
		if ( pFallbackMaterial[0] )
		{
			// Don't fallback to ourselves
			if ( V_stricmp( GetName(), pFallbackMaterial ) )
			{
				// Gotta copy it off; clearing the keyvalues will blow the string away
				V_strncpy( pFallbackMaterialNameBuf, pFallbackMaterial, 256 );
				keyValues.Clear();
				if( !LoadVMTFile( keyValues, patchKeyValues, pFallbackMaterialNameBuf, UsesUNCFileName(), nullptr ) )
				{
					Warning( "IMaterial::PrecacheVars: error loading vmt file %s for %s\n", pFallbackMaterialNameBuf, GetName() );
					keyValues = *(((IMaterial *)g_pErrorMaterial)->m_pVMTKeyValues);
				}
			}
			else
			{
				Warning( "IMaterial::PrecacheVars: fallback material for vmt file %s is itself!\n", GetName() );
				keyValues = *(((IMaterial *)g_pErrorMaterial)->m_pVMTKeyValues);
			}

			pCurrentFallback = &keyValues;
			pFallbackSection = nullptr;

			// I'm not quite sure how this can happen, but we'll see... 
			pShaderName = pCurrentFallback->GetName();
			if (!pShaderName)
			{
				Warning("Shader not specified in material %s (fallback %s)\nUsing wireframe instead...\n", GetName(), pFallbackMaterialNameBuf );
				pShaderName = "Wireframe_DX9";
			}
		}
	}

	// Store off the shader
	m_pShader = pShader;

	// Store off the material vars + flags
	m_VarCount = varCount;
	m_pShaderParams = (IMaterialVar**)MemAlloc_Alloc( varCount * sizeof(IMaterialVar*) );
	std::memcpy( m_pShaderParams, ppVars, varCount * sizeof(IMaterialVar*) );

#ifdef _DEBUG
	for (int i = 0; i < varCount; ++i)
	{
		contract_assert( ppVars[i] );
	}
#endif

	MaterialSystem()->Unlock( hMaterialLock );
	return pCurrentFallback;
}

//-----------------------------------------------------------------------------
// Gets the texturemap size
//-----------------------------------------------------------------------------

void IMaterial::PrecacheMappingDimensions()
{
	if ( m_bSubRect )
	{
		m_pMaterialPage->PrecacheMappingDimensions();
		return;
	}
	// Adding support for mapping width override.  To be used sparingly.
	bool bFound;
	IMaterialVar *pMappingWidthVar = FindVar( "$mappingwidth", &bFound, false );
	if ( bFound && pMappingWidthVar->GetIntValue() > 0 )
	{
		IMaterialVar *pMappingHeightVar = FindVar( "$mappingheight", &bFound, false );
		if ( bFound && pMappingHeightVar->GetIntValue() > 0 )
		{
			m_MappingWidth = pMappingWidthVar->GetIntValue();
			m_MappingHeight = pMappingHeightVar->GetIntValue();
			return;
		}
	}

	// Cache mapping width and mapping height
	if (!m_representativeTexture)
	{
		m_MappingWidth = 64;
		m_MappingHeight = 64;
	}
	else
	{
		m_MappingWidth = m_representativeTexture->GetMappingWidth();
		m_MappingHeight = m_representativeTexture->GetMappingHeight();
	}
}


//-----------------------------------------------------------------------------
// Initialize the state snapshot
//-----------------------------------------------------------------------------
bool IMaterial::InitializeStateSnapshots()
{
	if (IsPrecached())
	{
		// Default state
		CleanUpStateSnapshots();

		if ( m_pShader && !ShaderSystem()->InitRenderState( m_pShader, m_VarCount, m_pShaderParams, &m_ShaderRenderState, GetName() ))
		{
			m_Flags &= ~MATERIAL_VALID_RENDERSTATE;
			return false;
		}

		m_Flags |= MATERIAL_VALID_RENDERSTATE; 
	}

	return true;
}

void IMaterial::CleanUpStateSnapshots()
{
	if (IsValidRenderState())
	{
		ShaderSystem()->CleanupRenderState(&m_ShaderRenderState);
		// -- THIS CANNOT BE HERE: m_Flags &= ~MATERIAL_VALID_RENDERSTATE;
		// -- because it will cause a crash when main thread asks for material
		// -- sort group it can temporarily see material in invalid render state
		// -- and crash in DecalSurfaceAdd(msurface2_t*, int)
	}
}


//-----------------------------------------------------------------------------
// This sets up a debugging/error shader...
//-----------------------------------------------------------------------------
void IMaterial::SetupErrorShader()
{
	// Preserve the model flags
	int flags = 0;
	if ( m_pShaderParams && m_pShaderParams[FLAGS] )
	{
		flags = (m_pShaderParams[FLAGS]->GetIntValue() & MATERIAL_VAR_MODEL);
	}

	CleanUpShaderParams();
	CleanUpMaterialProxy();

	// We had a failure; replace it with a valid shader...

	m_pShader = ShaderSystem()->FindShader( "Wireframe_DX9" );
	contract_assert( m_pShader );

	// Create undefined vars for all the actual material vars
	m_VarCount = m_pShader->GetParamCount();
	m_pShaderParams = (IMaterialVar**)MemAlloc_Alloc( m_VarCount * sizeof(IMaterialVar*) );

	for (int i = 0; i < m_VarCount; ++i)
	{
		m_pShaderParams[i] = IMaterialVar::Create( this, m_pShader->GetParamInfo(i).m_pName );
	}

	// Store the model flags
	SetMaterialVarFlags( flags, true );

	// Set the default values
	ShaderSystem()->InitShaderParameters( m_pShader, m_pShaderParams, "Error" );

	// Invokes the SHADER_INIT block in the various shaders,
	ShaderSystem()->InitShaderInstance( m_pShader, m_pShaderParams, "Error", GetTextureGroupName() );

		InitializeStateSnapshots();

	SyncPendingModulation();
}


//-----------------------------------------------------------------------------
// This computes the state snapshots for this material
//-----------------------------------------------------------------------------
void IMaterial::RecomputeStateSnapshotsImmediate()
{
	if ( m_bSubRect )
	{
		m_pMaterialPage->RecomputeStateSnapshotsImmediate();
		return;
	}
	CMatCallQueue *pCallQueue = MaterialSystem()->GetRenderCallQueue();
	if ( pCallQueue )
	{
		pCallQueue->QueueCall( this, &IMaterial::RecomputeStateSnapshots );
		return;
	}

	bool ok = InitializeStateSnapshots();

	// compute the state snapshots
	if (!ok)
	{
		SetupErrorShader();
	}
}


//-----------------------------------------------------------------------------
// Are we valid
//-----------------------------------------------------------------------------
bool IMaterial::IsValidRenderState() const
{
	return (m_Flags & MATERIAL_VALID_RENDERSTATE) != 0;
}


//-----------------------------------------------------------------------------
// Gets/sets material var flags
//-----------------------------------------------------------------------------
int IMaterial::GetMaterialVarFlags() const
{
	if ( m_pShaderParams && m_pShaderParams[FLAGS] )
	{
		return m_pShaderParams[FLAGS]->GetIntValueFast();
	}
	else
	{
		return 0;
	}
}

void IMaterial::SetMaterialVarFlags( int flags, bool on )
{
	if (on)
		m_pShaderParams[FLAGS]->SetIntValue( GetMaterialVarFlags() | flags );
	else
		m_pShaderParams[FLAGS]->SetIntValue( GetMaterialVarFlags() & (~flags) );

	// Mark it as being defined...
	m_pShaderParams[FLAGS_DEFINED]->SetIntValue( 
		m_pShaderParams[FLAGS_DEFINED]->GetIntValueFast() | flags );
}

int IMaterial::GetMaterialVarFlags2() const
{
	if ( m_pShaderParams && m_VarCount > FLAGS2 && m_pShaderParams[FLAGS2] )
	{
		return m_pShaderParams[FLAGS2]->GetIntValueFast();
	}
	else
	{
		return 0;
	}
}

void IMaterial::SetMaterialVarFlags2( int flags, bool on )
{
	if ( m_pShaderParams && m_VarCount > FLAGS2 && m_pShaderParams[FLAGS2] )
	{
		if (on)
			m_pShaderParams[FLAGS2]->SetIntValue( GetMaterialVarFlags2() | flags );
		else
			m_pShaderParams[FLAGS2]->SetIntValue( GetMaterialVarFlags2() & (~flags) );
	}

	if ( m_pShaderParams && m_VarCount > FLAGS_DEFINED2 && m_pShaderParams[FLAGS_DEFINED2] )
	{
		// Mark it as being defined...
		m_pShaderParams[FLAGS_DEFINED2]->SetIntValue( 
			m_pShaderParams[FLAGS_DEFINED2]->GetIntValueFast() | flags );
	}
}


//-----------------------------------------------------------------------------
// Gets the vertex format
//-----------------------------------------------------------------------------
VertexFormat_t IMaterial::GetVertexFormat() const
{
	if ( m_bSubRect )
		return m_pMaterialPage->GetVertexFormat();
	contract_assert( IsValidRenderState() );
	return m_ShaderRenderState.m_VertexFormat;
}

VertexFormat_t IMaterial::GetVertexUsage() const
{
	if ( m_bSubRect )
		return m_pMaterialPage->GetVertexUsage();
	contract_assert( IsValidRenderState() );
	return m_ShaderRenderState.m_VertexUsage;
}

bool IMaterial::PerformDebugTrace() const
{
	if ( m_bSubRect )
		return m_pMaterialPage->PerformDebugTrace();
	return IsValidRenderState() && ((GetMaterialVarFlags() & MATERIAL_VAR_DEBUG ) != 0);
}


//-----------------------------------------------------------------------------
// Are we suppressed?
//-----------------------------------------------------------------------------
bool IMaterial::IsSuppressed() const
{
	if ( m_bSubRect )
		return m_pMaterialPage->IsSuppressed();
	if ( !IsValidRenderState() )
		return true;

	return ((GetMaterialVarFlags() & MATERIAL_VAR_NO_DRAW) != 0);
}

void IMaterial::ToggleSuppression()
{
	if ( m_bSubRect )
	{
		m_pMaterialPage->ToggleSuppression();
		return;
	}
	if (IsValidRenderState())
	{
		if ((GetMaterialVarFlags() & MATERIAL_VAR_NO_DEBUG_OVERRIDE) != 0)
			return;

		SetMaterialVarFlags( MATERIAL_VAR_NO_DRAW, 
			(GetMaterialVarFlags() & MATERIAL_VAR_NO_DRAW) == 0 );
	}
}

void IMaterial::ToggleDebugTrace()
{
	if ( m_bSubRect )
	{
		m_pMaterialPage->ToggleDebugTrace();
		return;
	}
	if (IsValidRenderState())
	{
		SetMaterialVarFlags( MATERIAL_VAR_DEBUG, 
			(GetMaterialVarFlags() & MATERIAL_VAR_DEBUG) == 0 );
	}
}

//-----------------------------------------------------------------------------
// Can we override this material in debug?
//-----------------------------------------------------------------------------

bool IMaterial::NoDebugOverride() const
{
	if ( m_bSubRect )
		return m_pMaterialPage->NoDebugOverride();
	return IsValidRenderState() && (GetMaterialVarFlags() & MATERIAL_VAR_NO_DEBUG_OVERRIDE) != 0;
}


//-----------------------------------------------------------------------------
// Material Var flags
//-----------------------------------------------------------------------------
void IMaterial::SetMaterialVarFlagImmediate( MaterialVarFlags_t flag, bool on )
{
	if ( m_bSubRect )
	{
		m_pMaterialPage->SetMaterialVarFlagImmediate( flag, on );
		return;
	}
	CMatCallQueue *pCallQueue = MaterialSystem()->GetRenderCallQueue();
	if ( pCallQueue )
	{
		pCallQueue->QueueCall( this, &IMaterial::SetMaterialVarFlag, flag, on );
		return;
	}

	bool oldOn = (GetMaterialVarFlags( ) & flag) != 0;
	if (oldOn != on)
	{
		SetMaterialVarFlags( flag, on );

		// This is going to be called from client code; recompute snapshots!
		RecomputeStateSnapshotsImmediate();
	}
}

bool IMaterial::GetMaterialVarFlag( MaterialVarFlags_t flag ) const
{
	if ( m_bSubRect )
		return m_pMaterialPage->GetMaterialVarFlag( flag );
	return (GetMaterialVarFlags() & flag) != 0;
}


//-----------------------------------------------------------------------------
// Do we use the env_cubemap entity to get cubemaps from the level?
//-----------------------------------------------------------------------------
bool IMaterial::UsesEnvCubemap()
{
	if ( m_bSubRect )
		return m_pMaterialPage->UsesEnvCubemap();
	Precache_Inline();

	contract_assert( m_pShader );	
	if( !m_pShader )
	{
		return false;
	}

	contract_assert( m_pShaderParams );
	return IsFlag2Set( m_pShaderParams, MATERIAL_VAR2_USES_ENV_CUBEMAP );
}


//-----------------------------------------------------------------------------
// Do we need a tangent space at the vertex level?
//-----------------------------------------------------------------------------
bool IMaterial::NeedsTangentSpace()
{
	if ( m_bSubRect )
		return m_pMaterialPage->NeedsTangentSpace();
	Precache_Inline();
	contract_assert( m_pShader );
	if( !m_pShader )
	{
		return false;
	}

	contract_assert( m_pShaderParams );
	return IsFlag2Set( m_pShaderParams, MATERIAL_VAR2_NEEDS_TANGENT_SPACES );
}

bool IMaterial::NeedsPowerOfTwoFrameBufferTexture( bool bCheckSpecificToThisFrame )
{
	if ( m_bSubRect )
		return m_pMaterialPage->NeedsPowerOfTwoFrameBufferTexture( bCheckSpecificToThisFrame );
	Precache_Inline();
	contract_assert( m_pShader );
	if( !m_pShader )
	{
		return false;
	}

	contract_assert( m_pShaderParams );
	return m_pShader->NeedsPowerOfTwoFrameBufferTexture( m_pShaderParams, bCheckSpecificToThisFrame );
}

bool IMaterial::NeedsFullFrameBufferTexture( bool bCheckSpecificToThisFrame )
{
	if ( m_bSubRect )
		return m_pMaterialPage->NeedsFullFrameBufferTexture( bCheckSpecificToThisFrame );
	Precache_Inline();
	contract_assert( m_pShader );
	if( !m_pShader )
	{
		return false;
	}

	contract_assert( m_pShaderParams );
	return m_pShader->NeedsFullFrameBufferTexture( m_pShaderParams, bCheckSpecificToThisFrame );
}

// GR - Is lightmap alpha needed?
bool IMaterial::NeedsLightmapBlendAlpha()
{
	if ( m_bSubRect )
		return m_pMaterialPage->NeedsLightmapBlendAlpha();
	Precache_Inline();
	return (GetMaterialVarFlags2() & MATERIAL_VAR2_BLEND_WITH_LIGHTMAP_ALPHA ) != 0;
}

//-----------------------------------------------------------------------------
// Do we need software skinning?
//-----------------------------------------------------------------------------
bool IMaterial::NeedsSoftwareSkinning()
{
	if ( m_bSubRect )
		return m_pMaterialPage->NeedsSoftwareSkinning();
	Precache_Inline();
	contract_assert( m_pShader );
	if( !m_pShader )
	{
		return false;
	}

	contract_assert( m_pShaderParams );
	return IsFlagSet( m_pShaderParams, MATERIAL_VAR_NEEDS_SOFTWARE_SKINNING );
}


//-----------------------------------------------------------------------------
// Do we need software lighting?
//-----------------------------------------------------------------------------
bool IMaterial::NeedsSoftwareLighting()
{
	if ( m_bSubRect )
		return m_pMaterialPage->NeedsSoftwareLighting();
	Precache_Inline();
	contract_assert( m_pShader );
	if( !m_pShader )
	{
		return false;
	}
	contract_assert( m_pShaderParams );
	return IsFlag2Set( m_pShaderParams, MATERIAL_VAR2_NEEDS_SOFTWARE_LIGHTING );
}

//-----------------------------------------------------------------------------
// Alpha/color modulation
//-----------------------------------------------------------------------------
void IMaterial::AlphaModulateImmediate( float alpha )
{
	if ( m_bSubRect )
	{
		m_pMaterialPage->AlphaModulateImmediate( alpha );
		return;
	}
	PrecacheVars_Inline();
	if ( m_VarCount > ALPHA )
		m_pShaderParams[ALPHA]->SetFloatValue(alpha);
}

void IMaterial::ColorModulateImmediate( float r, float g, float b )
{
	if ( m_bSubRect )
	{
		m_pMaterialPage->ColorModulateImmediate( r, g, b );
		return;
	}
	PrecacheVars_Inline();
	if ( m_VarCount > COLOR )
		m_pShaderParams[COLOR]->SetVecValue( r, g, b );
}

float IMaterial::GetAlphaModulationImmediate()
{
	if ( m_bSubRect )
		return m_pMaterialPage->GetAlphaModulationImmediate( );
	PrecacheVars_Inline();
	if ( m_VarCount > ALPHA )
		return m_pShaderParams[ALPHA]->GetFloatValue();
	return 0.0f;
}

void IMaterial::GetColorModulationImmediate( float *r, float *g, float *b )
{
	if ( m_bSubRect )
	{
		m_pMaterialPage->GetColorModulationImmediate( r, g, b );
		return;
	}
	PrecacheVars_Inline();

	float pColor[3] = { 0.0f, 0.0f, 0.0f };
	if ( m_VarCount > COLOR )
		m_pShaderParams[COLOR]->GetVecValue( pColor, 3 );
	*r = pColor[0];
	*g = pColor[1];
	*b = pColor[2];
}


//-----------------------------------------------------------------------------
// Do we use fog?
//-----------------------------------------------------------------------------
bool IMaterial::UseFog() const
{
	if ( m_bSubRect )
		return m_pMaterialPage->UseFog();
	contract_assert( m_VarCount > 0 );
	return IsValidRenderState() && ((GetMaterialVarFlags() & MATERIAL_VAR_NOFOG) == 0);
}


//-----------------------------------------------------------------------------
// diffuse bump?
//-----------------------------------------------------------------------------
bool IMaterial::IsUsingDiffuseBumpedLighting() const
{
	return (GetMaterialVarFlags2() & MATERIAL_VAR2_LIGHTING_BUMPED_LIGHTMAP ) != 0;
}


//-----------------------------------------------------------------------------
// lightmap?
//-----------------------------------------------------------------------------
bool IMaterial::IsUsingLightmap() const
{
	return (GetMaterialVarFlags2() & MATERIAL_VAR2_LIGHTING_LIGHTMAP ) != 0;
}

bool IMaterial::IsManuallyCreated() const
{
	if ( m_bSubRect )
		return ( m_fLocal & MATERIALSUBRECT_IS_MANUALLY_CREATED ) != 0;
	return (m_Flags & MATERIAL_IS_MANUALLY_CREATED) != 0;
}

bool IMaterial::UsesUNCFileName() const
{
	if ( m_bSubRect )
		return ( m_fLocal & MATERIALSUBRECT_USES_UNC_FILENAME ) != 0;
	return (m_Flags & MATERIAL_USES_UNC_FILENAME) != 0;
}


void IMaterial::DecideShouldReloadFromWhitelist( IFileList *pFilesToReload )
{
	if ( m_bSubRect )
	{
		m_pMaterialPage->DecideShouldReloadFromWhitelist( pFilesToReload );
		return;
	}
	m_bShouldReloadFromWhitelist = false;
	if ( IsManuallyCreated() || !IsPrecached() )
		return;

	// Materials loaded with an absolute pathname are usually debug materials.
	if ( V_IsAbsolutePath( GetName() ) )
		return;

	char vmtFilename[MAX_PATH];
	V_ComposeFileName( "materials", GetName(), vmtFilename, sizeof( vmtFilename ) );
	V_strncat( vmtFilename, ".vmt", sizeof( vmtFilename ) );

	// Check if either this file or any of the files it included need to be reloaded.
	bool bShouldReload = pFilesToReload->IsFileInList( vmtFilename );
	if ( !bShouldReload )
	{
		for ( int i=0; i < std::ssize( m_VMTIncludes ); i++ )
		{
			g_pFullFileSystem->String( m_VMTIncludes[i], vmtFilename, sizeof( vmtFilename ) );
			bShouldReload = pFilesToReload->IsFileInList( vmtFilename );
			if ( bShouldReload )
				break;
		}
	}

	m_bShouldReloadFromWhitelist = bShouldReload;
}

void IMaterial::ReloadFromWhitelistIfMarked()
{
	if ( m_bSubRect )
		return m_pMaterialPage->ReloadFromWhitelistIfMarked();
	if ( !m_bShouldReloadFromWhitelist )
		return;

	Uncache();
	Precache_Inline();
	if ( !GetShader() )
	{
		// We can get in here if we previously loaded this material off disk and now the whitelist 
		// says to not load it off disk but it's not available otherwise. So just setup a wireframe thingy
		// to draw the material with.
		m_Flags |= MATERIAL_IS_PRECACHED | MATERIAL_VARS_IS_PRECACHED;
		
		SetupErrorShader();
	}
}

bool IMaterial::WasReloadedFromWhitelist()
{
	if ( m_bSubRect )
		return m_pMaterialPage->WasReloadedFromWhitelist();
	return m_bShouldReloadFromWhitelist;
}

//-----------------------------------------------------------------------------
// Loads the material vars
//-----------------------------------------------------------------------------
bool IMaterial::PrecacheVars_Internal( KeyValues *pVMTKeyValues, KeyValues *pPatchKeyValues, std::vector< FileNameHandle_t > *pIncludes )
{
	if ( pIncludes )
		m_VMTIncludes = *pIncludes;
	else
		m_VMTIncludes.clear();

	MaterialLock_t hMaterialLock = MaterialSystem()->Lock();

	bool bOk = false;
	bool bError = false;
	KeyValues *vmtKeyValues = nullptr;
	KeyValues *patchKeyValues = nullptr;
	if ( m_pVMTKeyValues )
	{
		// Use the procedural KeyValues
		vmtKeyValues = m_pVMTKeyValues;
		patchKeyValues = new KeyValues( "vmt_patches" );

		// The caller should not be passing in KeyValues if we have procedural ones
		contract_assert( ( pVMTKeyValues == nullptr ) && ( pPatchKeyValues == nullptr ) );
	}
	else if ( pVMTKeyValues )
	{
		// Use the passed-in (already-loaded) KeyValues
		vmtKeyValues = pVMTKeyValues;
		patchKeyValues = pPatchKeyValues;
	}
	else
	{
		m_VMTIncludes.clear(); m_VMTIncludes.shrink_to_fit();

		// load data from the vmt file
		vmtKeyValues = new KeyValues( "vmt" );
		patchKeyValues = new KeyValues( "vmt_patches" );
		if( !LoadVMTFile( *vmtKeyValues, *patchKeyValues, GetName(), UsesUNCFileName(), &m_VMTIncludes ) )
		{
			Warning( "IMaterial::PrecacheVars: error loading vmt file for %s\n", GetName() );
			bError = true;
		}
	}

	if ( ! bError )
	{
		// Needed to prevent re-entrancy
		m_Flags |= MATERIAL_VARS_IS_PRECACHED;

		// Create shader and the material vars...
		KeyValues *pFallbackKeyValues = InitializeShader( *vmtKeyValues, *patchKeyValues );
		if ( pFallbackKeyValues )
		{
			// Gotta initialize the proxies too, using the fallback proxies
			InitializeMaterialProxy(pFallbackKeyValues);
			bOk = true;
		}
	}

	// Clean up
	if ( ( vmtKeyValues != m_pVMTKeyValues ) && ( vmtKeyValues != pVMTKeyValues ) )
	{
		vmtKeyValues->deleteThis();
	}
	if ( patchKeyValues != pPatchKeyValues )
	{
		patchKeyValues->deleteThis();
	}

	if ( m_pShaderParams )
	{
		SyncPendingModulation();
	}

	MaterialSystem()->Unlock( hMaterialLock );

	return bOk;
}


//-----------------------------------------------------------------------------
// Loads the material info from the VMT file
//-----------------------------------------------------------------------------
void IMaterial::Precache_Internal()
{
	MaterialLock_t hMaterialLock = MaterialSystem()->Lock();

	m_Flags |= MATERIAL_IS_PRECACHED;

	// Invokes the SHADER_INIT block in the various shaders,
	if ( m_pShader ) 
	{
#ifdef _DEBUG
		if ( GetMaterialVarFlags() & MATERIAL_VAR_DEBUG )
		{
			// Putcher breakpoint here to catch the rendering of a material
			// marked for debugging ($debug = 1 in a .vmt file) SHADER_INIT version
			int x = 0;
			(void)x;
		}
#endif
		ShaderSystem()->InitShaderInstance( m_pShader, m_pShaderParams, GetName(), GetTextureGroupName() );
	}

	// compute the state snapshots
	RecomputeStateSnapshotsImmediate();

	FindRepresentativeTexture();

	// Reads in the texture width and height from the material var
	PrecacheMappingDimensions();

	contract_assert( IsValidRenderState() );

	MaterialSystem()->Unlock( hMaterialLock );
}


//-----------------------------------------------------------------------------
// Unloads the material data from memory
//-----------------------------------------------------------------------------
void IMaterial::Uncache( bool bPreserveVars )
{
	if ( m_bSubRect )
	{
		MaterialLock_t hMaterialLock = MaterialSystem()->Lock();

		// Don't bother if we're not cached
		if ( IsPrecached() )
		{		
			m_fLocal &= ~MATERIALSUBRECT_IS_PRECACHED;
		}

		if ( !bPreserveVars )
		{
			if ( IsPrecachedVars() )
			{
				for ( int i = 0; i < std::ssize( m_aMaterialVars ); ++i )
				{
					IMaterialVar::Destroy( m_aMaterialVars[i] );
				}
				m_aMaterialVars.clear(); m_aMaterialVars.shrink_to_fit();

				m_fLocal &= ~MATERIALSUBRECT_VARS_IS_PRECACHED;
			}
		}

		MaterialSystem()->Unlock( hMaterialLock );
		return;
	}
	MaterialLock_t hMaterialLock = MaterialSystem()->Lock();

	// Don't bother if we're not cached
	if ( IsPrecached() )
	{		
		// Clean up the state snapshots
		CleanUpStateSnapshots();
		m_Flags &= ~MATERIAL_VALID_RENDERSTATE;
		m_Flags &= ~MATERIAL_IS_PRECACHED;
	}

	if ( !bPreserveVars )
	{
		if ( IsPrecachedVars() )
		{
			// Clean up the shader + params
			CleanUpShaderParams();
			m_pShader = 0;

			// Clean up the material proxy
			CleanUpMaterialProxy();

			m_Flags &= ~MATERIAL_VARS_IS_PRECACHED;
		}
	}

	MaterialSystem()->Unlock( hMaterialLock );
}

//-----------------------------------------------------------------------------
// reload all textures used by this materals
//-----------------------------------------------------------------------------
void IMaterial::ReloadTextures()
{
	if ( m_bSubRect )
	{
		m_pMaterialPage->ReloadTextures();
		return;
	}
	Precache_Inline();
	int i;
	int nParams = ShaderParamCount();
	IMaterialVar **ppVars = GetShaderParams();
	for( i = 0; i < nParams; i++ )
	{
		if( ppVars[i] )		
		{
			if( ppVars[i]->IsTexture() )
			{
				ITexture *pTexture = ( ITexture * )ppVars[i]->GetTextureValue();
				if( !IsTextureInternalEnvCubemap( pTexture ) )
				{
					pTexture->Download();
				}
			}
		}
	}
}


//-----------------------------------------------------------------------------
// Meant to be used with materials created using CreateMaterial
// It updates the materials to reflect the current values stored in the material vars
//-----------------------------------------------------------------------------
void IMaterial::Refresh()
{
	if ( m_bSubRect )
	{
		m_pMaterialPage->Refresh();
		return;
	}
	if ( g_pShaderDevice->IsUsingGraphics() )
	{
		Uncache();
		Precache();
	}
}

void IMaterial::RefreshPreservingMaterialVars()
{
	if ( m_bSubRect )
	{
		m_pMaterialPage->RefreshPreservingMaterialVars();
		return;
	}
	if ( g_pShaderDevice->IsUsingGraphics() )
	{
		Uncache( true );
		Precache();
	}
}

//-----------------------------------------------------------------------------
// Gets the material name
//-----------------------------------------------------------------------------
char const* IMaterial::GetName() const
{
	if ( m_bSubRect )
		return m_symName.data();
	return m_Name.data();
}


char const* IMaterial::GetTextureGroupName() const
{
	if ( m_bSubRect )
		return m_symTextureGroupName.data();
	return m_TextureGroupName.data();
}


//-----------------------------------------------------------------------------
// Material dimensions
//-----------------------------------------------------------------------------
int IMaterial::GetMappingWidth()
{
	if ( m_bSubRect )
		return int( m_vecSize.x );
	Precache_Inline();
	return m_MappingWidth;
}

int IMaterial::GetMappingHeight()
{
	if ( m_bSubRect )
		return int( m_vecSize.y );
	Precache_Inline();
	return m_MappingHeight;
}


//-----------------------------------------------------------------------------
// Animated material info
//-----------------------------------------------------------------------------

int IMaterial::GetNumAnimationFrames()
{
	if ( m_bSubRect )
		return m_pMaterialPage->GetNumAnimationFrames();
	Precache_Inline();
	if( m_representativeTexture )
	{
		return m_representativeTexture->GetNumAnimationFrames();
	}
	else
	{
		return 1;
	}
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void IMaterial::GetMaterialOffset( float *pOffset )
{
	if ( m_bSubRect )
	{
		pOffset[0] = m_vecOffset.x;
		pOffset[1] = m_vecOffset.y;
		return;
	}
	// Identity.
	pOffset[0] = 0.0f;
	pOffset[1] = 0.0f;
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void IMaterial::GetMaterialScale( float *pScale )
{
	if ( m_bSubRect )
	{
		pScale[0] = m_vecScale.x;
		pScale[1] = m_vecScale.y;
		return;
	}
	// Identity.
	pScale[0] = 1.0f;
	pScale[1] = 1.0f;
}

//-----------------------------------------------------------------------------
// Reference count
//-----------------------------------------------------------------------------
void IMaterial::IncrementReferenceCount()
{
	if ( m_bSubRect )
	{
		++m_nRefCount;
		return;
	}
	++m_RefCount;
}

void IMaterial::DecrementReferenceCountImmediate()
{
	if ( m_bSubRect )
	{
		--m_nRefCount;
		return;
	}
	--m_RefCount;
}

int IMaterial::GetReferenceCount() const
{
	if ( m_bSubRect )
		return m_nRefCount;
	return m_RefCount;
}

//-----------------------------------------------------------------------------
// Sets the shader associated with the material
//-----------------------------------------------------------------------------
void IMaterial::SetShader( const char *pShaderName )
{
	if ( m_bSubRect )
	{
		m_pMaterialPage->SetShader( pShaderName );
		return;
	}
	contract_assert( pShaderName );

	int i;
	IShader* pShader;
	IMaterialVar* ppVars[256];
	int iVarCount = 0;

	// Clean up existing state
	Uncache();

	// Keep going until there's no more fallbacks...
	while( true )
	{
		// Find the shader for this material. Note that this may not be
		// the actual shader we use due to fallbacks...
		pShader = ShaderSystem()->FindShader( pShaderName );
		if (!pShader)
		{
			// Couldn't find the shader we wanted to use; it's not defined...
			Warning( "SetShader: Couldn't find shader %s for material %s!\n", pShaderName, GetName() );
			pShaderName = "Wireframe_DX9";
			pShader = ShaderSystem()->FindShader( pShaderName );
			contract_assert( pShader );
		}

		// Create undefined vars for all the actual material vars
		iVarCount = pShader->GetParamCount();
		for (i = 0; i < iVarCount; ++i)
		{
			ppVars[i] = IMaterialVar::Create( this, pShader->GetParamInfo(i).m_pName );
		}

		// Make sure we set default values before the fallback is looked for
		ShaderSystem()->InitShaderParameters( pShader, ppVars, pShaderName );

		// Now that the material vars are parsed, see if there's a fallback
		// But only if we're not in the tools
		if (!g_pShaderDevice->IsUsingGraphics())
			break;

		// Check for a fallback; if not, we're done
		pShaderName = pShader->GetFallbackShader( ppVars );
		if (!pShaderName)
			break;

		// Now, blow away all of the material vars + try again...
		for (i = 0; i < iVarCount; ++i)
		{
			contract_assert( ppVars[i] );
			IMaterialVar::Destroy( ppVars[i] );
		}
	}

	// Store off the shader
	m_pShader = pShader;

	// Store off the material vars + flags
	m_VarCount = iVarCount;
	m_pShaderParams = (IMaterialVar**)MemAlloc_Alloc( iVarCount * sizeof(IMaterialVar*) );
	std::memcpy( m_pShaderParams, ppVars, iVarCount * sizeof(IMaterialVar*) );

	// Invokes the SHADER_INIT block in the various shaders,
	ShaderSystem()->InitShaderInstance( m_pShader, m_pShaderParams, GetName(), GetTextureGroupName() );

	// Precache our initial state...
	// NOTE: What happens here for textures???

	// Pretend that we precached our material vars; we certainly don't have any!
	m_Flags |= MATERIAL_VARS_IS_PRECACHED;

	// NOTE: The caller has to call 'Refresh' for the shader to be ready...
}

const char * IMaterial::GetShaderName() const
{
	if ( m_bSubRect )
		return m_pMaterialPage->GetShaderName();
	return (m_pShader) ? m_pShader->GetName() : "";
}


//-----------------------------------------------------------------------------
// Enumeration ID
//-----------------------------------------------------------------------------
int IMaterial::GetEnumerationID() const
{
	if ( m_bSubRect )
		return m_iEnumID;
	return m_iEnumerationID;
}

void IMaterial::SetEnumerationID( int id )
{
	if ( m_bSubRect )
	{
		m_iEnumID = id;
		return;
	}
	m_iEnumerationID = id;
}

//-----------------------------------------------------------------------------
// Preview image
//-----------------------------------------------------------------------------
char const* IMaterial::GetPreviewImageName()
{
	PrecacheVars_Inline();

	bool found;
	IMaterialVar *pRepresentativeTextureVar;
	
	FindVar( "%noToolTexture", &found, false );
	if (found)
		return nullptr;

	pRepresentativeTextureVar = FindVar( "%toolTexture", &found, false );
	if( found )
	{
		if (pRepresentativeTextureVar->GetType() == MATERIAL_VAR_TYPE_STRING )
			return pRepresentativeTextureVar->GetStringValue();
		if (pRepresentativeTextureVar->GetType() == MATERIAL_VAR_TYPE_TEXTURE )
			return pRepresentativeTextureVar->GetTextureValue()->GetName();
	}
	pRepresentativeTextureVar = FindVar( "$baseTexture", &found, false );
	if( found )
	{
		if (pRepresentativeTextureVar->GetType() == MATERIAL_VAR_TYPE_STRING )
			return pRepresentativeTextureVar->GetStringValue();
		if (pRepresentativeTextureVar->GetType() == MATERIAL_VAR_TYPE_TEXTURE )
			return pRepresentativeTextureVar->GetTextureValue()->GetName();
	}
	return GetName();
}

char const* IMaterial::GetPreviewImageFileName() const
{
	char const* pName = const_cast<IMaterial*>(this)->GetPreviewImageName();
	if( !pName )
		return nullptr;

	static char vtfFilename[MATERIAL_MAX_PATH];
	if( V_strlen( pName ) >= MATERIAL_MAX_PATH - 5 )
	{
		Warning( "MATERIAL_MAX_PATH to short for %s.vtf\n", pName );
		return nullptr;
	}

	if ( !UsesUNCFileName() )
	{
		V_snprintf( vtfFilename, sizeof( vtfFilename ), "materials/%s.vtf", pName );
	}
	else
	{
		V_snprintf( vtfFilename, sizeof( vtfFilename ), "%s.vtf", pName );
	}

	return vtfFilename;
}

PreviewImageRetVal_t IMaterial::GetPreviewImageProperties( int *width, int *height, ImageFormat *imageFormat, bool* isTranslucent ) const
{
	if ( m_bSubRect )
		return m_pMaterialPage->GetPreviewImageProperties( width, height, imageFormat, isTranslucent );
	
	char const* pFileName = GetPreviewImageFileName();
	if ( !pFileName )
	{
		*width = *height = 0;
		*imageFormat = IMAGE_FORMAT_RGBA8888;
		*isTranslucent = false;
		return MATERIAL_NO_PREVIEW_IMAGE;
	}

	int nHeaderSize = VTFFileHeaderSize( VTF_MAJOR_VERSION );
	auto header = g_pFullFileSystem->ReadFile( pFileName, nullptr, nHeaderSize );
	if( !header )
	{
		Warning( "\"%s\" - \"%s\": cached version doesn't exist\n", GetName(), pFileName );
		return MATERIAL_PREVIEW_IMAGE_BAD;
	}
	
	IVTFTexture *pVTFTexture = CreateVTFTexture();
	ks::byte_reader headerReader( *header );
	if (!pVTFTexture->Unserialize( headerReader, true ))
	{
		Warning( "Error reading material \"%s\"\n", pFileName );
		DestroyVTFTexture( pVTFTexture );
		return MATERIAL_PREVIEW_IMAGE_BAD;
	}

	*width = pVTFTexture->Width();
	*height = pVTFTexture->Height();
	*imageFormat = pVTFTexture->Format();
	*isTranslucent = (pVTFTexture->Flags() & (TEXTUREFLAGS_ONEBITALPHA | TEXTUREFLAGS_EIGHTBITALPHA)) != 0;
	DestroyVTFTexture( pVTFTexture );
	return MATERIAL_PREVIEW_IMAGE_OK;
}

PreviewImageRetVal_t IMaterial::GetPreviewImage( unsigned char *pData, int width, int height, ImageFormat imageFormat ) const
{
	if ( m_bSubRect )
		return m_pMaterialPage->GetPreviewImage( pData, width, height, imageFormat );
	std::vector< std::byte > buf;
	int nHeaderSize;
	int nImageOffset, nImageSize;

	char const* pFileName = GetPreviewImageFileName();
	if ( !pFileName )
	{
		return MATERIAL_NO_PREVIEW_IMAGE;
	}

	IVTFTexture *pVTFTexture = CreateVTFTexture();
	FileHandle_t fileHandle = g_pFullFileSystem->Open( pFileName, "rb" );
	if( !fileHandle )
	{
		Warning( "\"%s\": cached version doesn't exist\n", pFileName );
		goto fail;
	}

	nHeaderSize = VTFFileHeaderSize( VTF_MAJOR_VERSION );
	buf.resize( nHeaderSize );
	
	// read the header first.. it's faster!!
	int nBytesRead; // GCC won't let this be initialized right away
	nBytesRead = g_pFullFileSystem->Read( buf.data(), nHeaderSize, fileHandle );
	buf.resize( nBytesRead );
		
	// Unserialize the header
	{
		ks::byte_reader headerReader( buf );
		if (!pVTFTexture->Unserialize( headerReader, true ))
		{
			Warning( "Error reading material \"%s\"\n", pFileName );
			goto fail;
		}
	}
		
	// FIXME: Make sure the preview image size requested is the same
	// size as mip level 0 of the texture
	contract_assert( (width == pVTFTexture->Width()) && (height == pVTFTexture->Height()) );
		
	// Determine where in the file to start reading (frame 0, face 0, mip 0)
	pVTFTexture->ImageFileInfo( 0, 0, 0, &nImageOffset, &nImageSize );

	if ( nImageSize == 0 )
	{
		Warning( "Couldn't determine offset and size of material \"%s\"\n", pFileName );
		goto fail;
	}
		
	buf.resize( nImageSize );
		
	// Read in the bits at the specified location
	g_pFullFileSystem->Seek( fileHandle, nImageOffset, FILESYSTEM_SEEK_HEAD );
	g_pFullFileSystem->Read( buf.data(), nImageSize, fileHandle );
	g_pFullFileSystem->Close( fileHandle );
		
	// Convert from the format read in to the requested format
	ImageLoader::ConvertImageFormat( (unsigned char*)buf.data(), pVTFTexture->Format(), 
		pData, imageFormat, width, height );

	DestroyVTFTexture( pVTFTexture );
	return MATERIAL_PREVIEW_IMAGE_OK;

fail:
	if( fileHandle )
	{
		g_pFullFileSystem->Close( fileHandle );
	}
	int nSize = ImageLoader::GetMemRequired( width, height, 1, imageFormat, false );
	std::memset( pData, 0xff, nSize );
	DestroyVTFTexture( pVTFTexture );
	return MATERIAL_PREVIEW_IMAGE_BAD;
}

//-----------------------------------------------------------------------------
// Material variables
//-----------------------------------------------------------------------------
IMaterialVar * IMaterial::FindVar( char const *pVarName, bool *pFound, bool complain )
{
	if ( m_bSubRect )
	{

		// Look for the var in the material page - it has precedence.
		IMaterialVar *pVar = m_pMaterialPage->FindVar( pVarName, pFound, false );
		if ( *pFound )
			return pVar;

		// Look for the var in the local list of vars.
		MaterialVarSym_t symVar = IMaterialVar::FindSymbol( pVarName );
		if ( symVar != INVALID_MATERIAL_VAR_SYMBOL )
		{
			int nVarCount = std::ssize( m_aMaterialVars );
			for ( int iVar = 0; iVar < nVarCount; ++iVar )
			{
				if ( m_aMaterialVars[iVar]->GetNameAsSymbol() == symVar )
				{
					*pFound = true;
					return m_aMaterialVars[iVar];
				}
			}
		}

		// Not pFound!
		if( complain )
		{
			static int complainCount = 0;
			if( complainCount < 100 )
			{
				DevWarning( 1, "No such variable \"%s\" for material \"%s\"\n", pVarName, GetName() );
				complainCount++;
			}
		}

		return GetDummyMaterialVar();
	}
	PrecacheVars_Inline();

	// FIXME: Could look for flags here too...

	MaterialVarSym_t sym = IMaterialVar::FindSymbol(pVarName);
	if ( sym != INVALID_MATERIAL_VAR_SYMBOL )
	{
		for (int i = m_VarCount; --i >= 0; )
		{
			if (m_pShaderParams[i]->GetNameAsSymbol() == sym)
			{
				if( pFound )
					*pFound = true;					  
				return m_pShaderParams[i];
			}
		}
	}

	if( pFound )
		*pFound = false;

	if( complain )
	{
		static int complainCount = 0;
		if( complainCount < 100 )
		{
			Warning( "No such variable \"%s\" for material \"%s\"\n", pVarName, GetName() );
			complainCount++;
		}
	}
	return GetDummyVariable();
}

IMaterialVar * IMaterial::FindVarFast( char const *pVarName, unsigned int *pCacheData )
{
	if ( m_bSubRect )
	{
		tokencache_t *pToken = reinterpret_cast<tokencache_t *>(pCacheData);
		PrecacheVars();

		int nVarCount = std::ssize( m_aMaterialVars );
		if ( pToken->cached && pToken->subrect )
		{
			if ( pToken->varIndex < nVarCount && m_aMaterialVars[pToken->varIndex]->GetNameAsSymbol() == pToken->symbol )
				return m_aMaterialVars[pToken->varIndex];
		}

		// Look for the var in the material page - it has precedence.
		IMaterialVar *pVar = m_pMaterialPage->FindVarFast( pVarName, pCacheData );
		if ( pVar )
			return pVar;

		contract_assert( pToken->cached );

		if ( pToken->symbol != INVALID_MATERIAL_VAR_SYMBOL )
		{
			for ( int iVar = 0; iVar < nVarCount; ++iVar )
			{
				if ( m_aMaterialVars[iVar]->GetNameAsSymbol() == pToken->symbol )
				{
					pToken->varIndex = iVar;
					pToken->subrect = true;
					return m_aMaterialVars[iVar];
				}
			}
		}

		return nullptr;
	}
	tokencache_t *pToken = reinterpret_cast<tokencache_t *>(pCacheData);
	PrecacheVars_Inline();

	if ( pToken->cached )
	{
		if ( !pToken->subrect && ( pToken->varIndex < m_VarCount ) && ( m_pShaderParams[pToken->varIndex]->GetNameAsSymbol() == pToken->symbol ) )
			return m_pShaderParams[pToken->varIndex];
		// FIXME: Could look for flags here too...
		if ( !IMaterialVar::SymbolMatches(pVarName, pToken->symbol) )
		{
			pToken->symbol = IMaterialVar::FindSymbol(pVarName);
		}
	}
	else
	{
		pToken->cached = true;
		pToken->symbol = IMaterialVar::FindSymbol(pVarName);
	}

	if ( pToken->symbol != INVALID_MATERIAL_VAR_SYMBOL )
	{
		for (int i = m_VarCount; --i >= 0; )
		{
			if (m_pShaderParams[i]->GetNameAsSymbol() == pToken->symbol)
			{
				pToken->varIndex = i;
				pToken->subrect = false;
				return m_pShaderParams[i];
			}
		}
	}
	return nullptr;
}

//-----------------------------------------------------------------------------
// Lovely material properties
//-----------------------------------------------------------------------------
void IMaterial::GetReflectivity( Vector& reflect )
{
	if ( m_bSubRect )
	{
		m_pMaterialPage->GetReflectivity( reflect );
		return;
	}
	Precache_Inline();

	reflect = m_Reflectivity;
}


bool IMaterial::GetPropertyFlag( MaterialPropertyTypes_t type )
{
	if ( m_bSubRect )
		return m_pMaterialPage->GetPropertyFlag( type );
	Precache_Inline();

	if (!IsValidRenderState())
		return false;

	switch( type )
	{
	case MATERIAL_PROPERTY_NEEDS_LIGHTMAP:
		return IsUsingLightmap();

	case MATERIAL_PROPERTY_NEEDS_BUMPED_LIGHTMAPS:
		return IsUsingDiffuseBumpedLighting();
	}

	return false;
}


//-----------------------------------------------------------------------------
// Is the material visible from both sides?
//-----------------------------------------------------------------------------
bool IMaterial::IsTwoSided()
{
	if ( m_bSubRect )
		return m_pMaterialPage->IsTwoSided();
	PrecacheVars_Inline();
	return GetMaterialVarFlag(MATERIAL_VAR_NOCULL);
}


//-----------------------------------------------------------------------------
// Are we translucent?
//-----------------------------------------------------------------------------
bool IMaterial::IsTranslucentImmediate()
{
	if ( m_bSubRect )
		return m_pMaterialPage->IsTranslucentImmediate();
	Precache_Inline();
	if ( m_VarCount > ALPHA )
		return IsTranslucentInternal( m_pShaderParams? m_pShaderParams[ALPHA]->GetFloatValue() : 0.0  );
	return false;
}


bool IMaterial::IsTranslucentInternal( float fAlphaModulation ) const
{
	if ( m_bSubRect )
		return m_pMaterialPage->IsTranslucentInternal( fAlphaModulation );
	if (m_pShader && IsValidRenderState())
	{
		// If alpha is modified by the proxy, then we are translucent
		// Dramatically simplifies game code to make this assumption
		int nMyMaterialVarFlags = GetMaterialVarFlags();
		if ( nMyMaterialVarFlags & MATERIAL_VAR_ALPHA_MODIFIED_BY_PROXY )
			return true;

		const int nPseudoTranslucentMaterialRenderingInOpaquePass = MATERIAL_VAR_TRANSLUCENT | MATERIAL_VAR_PSEUDO_TRANSLUCENT;
		if ( (nMyMaterialVarFlags & nPseudoTranslucentMaterialRenderingInOpaquePass) == nPseudoTranslucentMaterialRenderingInOpaquePass )
			return false;

		// I have to check for alpha modulation here because it isn't
		// factored into the shader's notion of whether or not it's transparent
		return ::IsTranslucent(&m_ShaderRenderState) || 
			(fAlphaModulation < 1.0f) ||
			m_pShader->IsTranslucent( m_pShaderParams );
	}
	return false;
}

// Is this translucent even without alpha modulation?
bool IMaterial::IsTranslucentUnderModulation( float fAlphaModulation ) const
{
	if ( m_bSubRect )
		return m_pMaterialPage->IsTranslucentUnderModulation( fAlphaModulation );
	const_cast< IMaterial* >( this )->Precache_Inline();
	return IsTranslucentInternal( fAlphaModulation );
}


//-----------------------------------------------------------------------------
// Are we alphatested?
//-----------------------------------------------------------------------------
bool IMaterial::IsAlphaTested()
{
	if ( m_bSubRect )
		return m_pMaterialPage->IsAlphaTested();
	Precache_Inline();
	if (m_pShader && IsValidRenderState())
	{
		return ::IsAlphaTested(&m_ShaderRenderState) || 
				GetMaterialVarFlag( MATERIAL_VAR_ALPHATEST );
	}
	return false;
}


//-----------------------------------------------------------------------------
// Are we vertex lit?
//-----------------------------------------------------------------------------
bool IMaterial::IsVertexLit()
{
	if ( m_bSubRect )
		return m_pMaterialPage->IsVertexLit();
	Precache_Inline();
	if (IsValidRenderState())
	{
		return ( GetMaterialVarFlags2() & MATERIAL_VAR2_LIGHTING_VERTEX_LIT ) != 0;
	}
	return false;
}


//-----------------------------------------------------------------------------
// Is the shader a sprite card shader?
//-----------------------------------------------------------------------------
bool IMaterial::IsSpriteCard()
{
	if ( m_bSubRect )
		return m_pMaterialPage->IsSpriteCard();
	Precache_Inline();
	if (IsValidRenderState())
	{
		return ( GetMaterialVarFlags2() & MATERIAL_VAR2_IS_SPRITECARD ) != 0;
	}
	return false;
}


//-----------------------------------------------------------------------------
// Proxies
//-----------------------------------------------------------------------------
void IMaterial::CallBindProxy( void *proxyData, ICallQueue *pCallQueue )
{
	if ( m_bSubRect )
	{
		m_pMaterialPage->CallBindProxy( proxyData, pCallQueue );
		return;
	}
	bool bIsThreaded = ( pCallQueue != nullptr );
	switch (g_config.proxiesTestMode)
	{
	case 0:
		{
			// Make sure we call the proxies in the order in which they show up
			// in the .vmt file
			if ( m_ProxyCount )
			{
				if ( bIsThreaded )
				{
					EnableThreadedMaterialVarAccess( true, m_pShaderParams, m_VarCount );
				}

				for( int i = 0; i < m_ProxyCount; ++i )
				{
					m_ppProxies[i]->OnBind( proxyData );
				}

				if ( bIsThreaded )
				{
					EnableThreadedMaterialVarAccess( false, m_pShaderParams, m_VarCount );
				}
			}
		}
		break;

	case 2:
		// alpha mod all....
		{
			float value = ( std::sin( 2.0f * std::numbers::pi * Plat_FloatTime() / 10.0f ) * 0.5f ) + 0.5f;
			m_pShaderParams[ALPHA]->SetFloatValue( value );
		}
		break;

	case 3:
		// color mod all...
		{
			float value = ( std::sin( 2.0f * std::numbers::pi * Plat_FloatTime() / 10.0f ) * 0.5f ) + 0.5f;
			m_pShaderParams[COLOR]->SetVecValue( value, 1.0f, 1.0f );
		}
		break;
	}
}

bool IMaterial::HasProxy() const
{
	if ( m_bSubRect )
		return m_pMaterialPage->HasProxy();
	const_cast< IMaterial* >( this )->PrecacheVars_Inline();
	return (m_ProxyCount > 0);
}


//-----------------------------------------------------------------------------
// Main draw method
//-----------------------------------------------------------------------------


StateSnapshot_t IMaterial::GetSnapshotId( int modulation, int renderPass )
{
	if ( m_bSubRect )
		return (StateSnapshot_t)-1;
	return m_ShaderRenderState.m_pSnapshots[modulation].m_Snapshot[renderPass];
}

unsigned char* IMaterial::GetInstanceCommandBuffer( int modulation )
{
	if ( m_bSubRect )
		return nullptr;
	CBasePerInstanceContextData *pInstanceData = m_ShaderRenderState.m_pSnapshots[modulation].m_pInstanceData[0];
	return pInstanceData->GetInstanceCommandBuffer();
}

void IMaterial::DrawMesh( VertexCompressionType_t vertexCompression, bool bIsAlphaModulating, bool bRenderingPreTessPatchMesh )
{
	if ( m_bSubRect )
	{
		m_pMaterialPage->DrawMesh( vertexCompression, bIsAlphaModulating, bRenderingPreTessPatchMesh );
		return;
	}
	if ( m_pShader )
	{
#ifdef _DEBUG
		if ( GetMaterialVarFlags() & MATERIAL_VAR_DEBUG )
		{
			// Putcher breakpoint here to catch the rendering of a material
			// marked for debugging ($debug = 1 in a .vmt file) dynamic state version
			int x = 0;
		}
#endif
		if ((GetMaterialVarFlags() & MATERIAL_VAR_NO_DRAW) == 0)
		{
			ShaderSystem()->DrawElements( m_pShader, m_pShaderParams, &m_ShaderRenderState, vertexCompression,
				m_ChangeID ^ g_nDebugVarsSignature, bIsAlphaModulating ? SHADER_USING_ALPHA_MODULATION : 0, bRenderingPreTessPatchMesh );
		}
	}
	else
	{
		Warning( "IMaterial::DrawElements: No bound shader\n" );
	}
}


IShader * IMaterial::GetShader() const
{
	if ( m_bSubRect )
		return m_pMaterialPage->GetShader();
	return m_pShader;
}

IMaterialVar * IMaterial::GetShaderParam( int id )
{
	return m_pShaderParams[id];
}


//-----------------------------------------------------------------------------
// Adds a material variable to the material
//-----------------------------------------------------------------------------
void IMaterial::AddMaterialVar( IMaterialVar *pMaterialVar )
{
	if ( m_bSubRect )
	{
		m_aMaterialVars.push_back( pMaterialVar );
		return;
	}
	++m_VarCount;
	m_pShaderParams = (IMaterialVar**)g_pMemAlloc->Realloc( m_pShaderParams, m_VarCount * sizeof( IMaterialVar*) );
	m_pShaderParams[m_VarCount-1] = pMaterialVar;
}


bool IMaterial::IsErrorMaterial() const
{
	if ( m_bSubRect )
		return false;
	extern IMaterial *g_pErrorMaterial;
	const IMaterial *pThis = this;
	return g_pErrorMaterial == pThis;
}


void IMaterial::FindRepresentativeTexture()
{
	if ( m_bSubRect )
	{
		m_pMaterialPage->FindRepresentativeTexture();
		return;
	}
	Precache_Inline();
	
	// First try to find the base texture...
	bool found;
	IMaterialVar *textureVar = FindVar( "$baseTexture", &found, false );
	if( found && textureVar->GetType() == MATERIAL_VAR_TYPE_TEXTURE )
	{
		ITexture *pTexture = ( ITexture * )textureVar->GetTextureValue();
		if( pTexture )
		{
			pTexture->GetReflectivity( m_Reflectivity );
		}
	}
	if( !found || textureVar->GetType() != MATERIAL_VAR_TYPE_TEXTURE )
	{
		// Try the flowmap for water
		textureVar = FindVar( "$flowmap", &found, false );
		if( !found || textureVar->GetType() != MATERIAL_VAR_TYPE_TEXTURE )
		{
			// Try the env map mask if the base texture doesn't work...
			// this is needed for specular decals
			textureVar = FindVar( "$envmapmask", &found, false );
			if( !found || textureVar->GetType() != MATERIAL_VAR_TYPE_TEXTURE )
			{
				// Try the bumpmap
				textureVar = FindVar( "$bumpmap", &found, false );
				if( !found || textureVar->GetType() != MATERIAL_VAR_TYPE_TEXTURE )
				{
					textureVar = FindVar( "$dudvmap", &found, false );
					if( !found || textureVar->GetType() != MATERIAL_VAR_TYPE_TEXTURE )
					{
						textureVar = FindVar( "$normalmap", &found, false );
						if( !found || textureVar->GetType() != MATERIAL_VAR_TYPE_TEXTURE )
						{
							//				Warning( "Can't find representative texture for material \"%s\"\n",	GetName() );
							m_representativeTexture = TextureManager()->ErrorTexture();
							return;
						}
					}
				}
			}
		}
	}

	m_representativeTexture = static_cast<ITexture *>( textureVar->GetTextureValue() );
	if (m_representativeTexture)
	{
		m_representativeTexture->Precache();
	}
	else
	{
		m_representativeTexture = TextureManager()->ErrorTexture();
		contract_assert( m_representativeTexture );
	}
}


void IMaterial::GetLowResColorSample( float s, float t, float *color ) const
{
	if ( m_bSubRect )
	{
		m_pMaterialPage->GetLowResColorSample( s, t, color );
		return;
	}
	if( !m_representativeTexture )
	{
		return;
	}
	m_representativeTexture->GetLowResColorSample( s, t, color);
}


//-----------------------------------------------------------------------------
// Lightmap-related methods
//-----------------------------------------------------------------------------

void IMaterial::SetMinLightmapPageID( int pageID )
{
	if ( m_bSubRect )
	{
		m_pMaterialPage->SetMinLightmapPageID( pageID );
		return;
	}
	m_minLightmapPageID = pageID;
}

void IMaterial::SetMaxLightmapPageID( int pageID )
{
	if ( m_bSubRect )
	{
		m_pMaterialPage->SetMaxLightmapPageID( pageID );
		return;
	}
	m_maxLightmapPageID = pageID;
}

int IMaterial::GetMinLightmapPageID() const
{
	if ( m_bSubRect )
		return m_pMaterialPage->GetMinLightmapPageID();
	return m_minLightmapPageID;
}

int IMaterial::GetMaxLightmapPageID() const
{
	if ( m_bSubRect )
		return m_pMaterialPage->GetMaxLightmapPageID();
	return m_maxLightmapPageID;
}

void IMaterial::SetNeedsWhiteLightmap( bool val )
{
	if ( m_bSubRect )
	{
		m_pMaterialPage->SetNeedsWhiteLightmap( val );
		return;
	}
	if ( val )
		m_Flags |= MATERIAL_NEEDS_WHITE_LIGHTMAP;
	else
		m_Flags &= ~MATERIAL_NEEDS_WHITE_LIGHTMAP;
}

bool IMaterial::GetNeedsWhiteLightmap() const
{
	if ( m_bSubRect )
		return m_pMaterialPage->GetNeedsWhiteLightmap();
	return (m_Flags & MATERIAL_NEEDS_WHITE_LIGHTMAP) != 0;
}

void IMaterial::MarkAsPreloaded( bool bSet )
{
	if ( m_bSubRect )
	{
		if ( bSet )
		{
			m_fLocal |= MATERIALSUBRECT_IS_PRELOADED;
		}
		else
		{
			m_fLocal &= ~MATERIALSUBRECT_IS_PRELOADED;
		}
		return;
	}
	if ( bSet )
	{
		m_Flags |= MATERIAL_IS_PRELOADED;
	}
	else
	{
		m_Flags &= ~MATERIAL_IS_PRELOADED;
	}
}

bool IMaterial::IsPreloaded() const
{
	if ( m_bSubRect )
		return ( m_fLocal & MATERIALSUBRECT_IS_PRELOADED ) != 0;
	return ( m_Flags & MATERIAL_IS_PRELOADED ) != 0;
}

void IMaterial::ArtificialAddRef()
{
	if ( m_bSubRect )
	{
		if ( m_fLocal & MATERIALSUBRECT_ARTIFICIAL_REFCOUNT )
		{
			// already done
			return;
		}

		m_fLocal |= MATERIALSUBRECT_ARTIFICIAL_REFCOUNT;
		m_nRefCount++;
		return;
	}
	if ( m_Flags & MATERIAL_ARTIFICIAL_REFCOUNT )
	{
		// already done
		return;
	}

	m_Flags |= MATERIAL_ARTIFICIAL_REFCOUNT;
	m_RefCount++;
}

void IMaterial::ArtificialRelease()
{
	if ( m_bSubRect )
	{
		if ( !( m_fLocal & MATERIALSUBRECT_ARTIFICIAL_REFCOUNT ) )
		{
			return;
		}

		m_fLocal &= ~MATERIALSUBRECT_ARTIFICIAL_REFCOUNT;
		m_nRefCount--;
		return;
	}
	if ( !( m_Flags & MATERIAL_ARTIFICIAL_REFCOUNT ) )
	{
		return;
	}

	m_Flags &= ~MATERIAL_ARTIFICIAL_REFCOUNT;
	m_RefCount--;
}

//-----------------------------------------------------------------------------
// Return the shader params
//-----------------------------------------------------------------------------
IMaterialVar ** IMaterial::GetShaderParams()
{
	if ( m_bSubRect )
		return m_pMaterialPage->GetShaderParams();
	return m_pShaderParams;
}

int IMaterial::ShaderParamCount() const
{
	if ( m_bSubRect )
		return m_pMaterialPage->ShaderParamCount();
	return m_VarCount;
}


//-----------------------------------------------------------------------------
// VMT parser
//-----------------------------------------------------------------------------
void InsertKeyValues( KeyValues& dst, KeyValues& src, bool bCheckForExistence )
{
	KeyValues *pSrcVar = src.GetFirstSubKey();
	while( pSrcVar )
	{
		if ( !bCheckForExistence || dst.FindKey( pSrcVar->GetName() ) )
		{
			switch( pSrcVar->GetDataType() )
			{
			case KeyValues::TYPE_STRING:
				dst.SetString( pSrcVar->GetName(), pSrcVar->GetString() );
				break;
			case KeyValues::TYPE_INT:
				dst.SetInt( pSrcVar->GetName(), pSrcVar->GetInt() );
				break;
			case KeyValues::TYPE_FLOAT:
				dst.SetFloat( pSrcVar->GetName(), pSrcVar->GetFloat() );
				break;
			case KeyValues::TYPE_PTR:
				dst.SetPtr( pSrcVar->GetName(), pSrcVar->GetPtr() );
				break;
			}
		}
		pSrcVar = pSrcVar->GetNextKey();
	}

	if( bCheckForExistence )
	{
		for( KeyValues *pScan = dst.GetFirstTrueSubKey(); pScan; pScan = pScan->GetNextTrueSubKey() )
		{
			KeyValues *pTmp = src.FindKey( pScan->GetName() );
			if( !pTmp )
				continue;
			// make sure that this is a subkey.
			if( pTmp->GetDataType() != KeyValues::TYPE_NONE )
				continue;
			InsertKeyValues( *pScan, *pTmp, bCheckForExistence );
		}
	}
}

void WriteKeyValuesToFile( const char *pFileName, KeyValues& keyValues )
{
	keyValues.SaveToFile( g_pFullFileSystem, pFileName );
}

void ApplyPatchKeyValues( KeyValues &keyValues, KeyValues &patchKeyValues )
{
	KeyValues *pInsertSection = patchKeyValues.FindKey( "insert" );
	KeyValues *pReplaceSection = patchKeyValues.FindKey( "replace" );

	if ( pInsertSection )
	{
		InsertKeyValues( keyValues, *pInsertSection, false );
	}

	if ( pReplaceSection )
	{
		InsertKeyValues( keyValues, *pReplaceSection, true );
	}

	// Could add other commands here, like "delete", "rename", etc.
}

//-----------------------------------------------------------------------------
// Adds keys from srcKeys to destKeys, overwriting any keys that are already
// there. Doesn't work recursively.
//-----------------------------------------------------------------------------
void MergeKeyValues( KeyValues &srcKeys, KeyValues &destKeys )
{
	for( KeyValues *pKV = srcKeys.GetFirstValue(); pKV; pKV = pKV->GetNextValue() )
	{
		switch( pKV->GetDataType() )
		{
		case KeyValues::TYPE_STRING:
			destKeys.SetString( pKV->GetName(), pKV->GetString() );
			break;
		case KeyValues::TYPE_INT:
			destKeys.SetInt( pKV->GetName(), pKV->GetInt() );
			break;
		case KeyValues::TYPE_FLOAT:
			destKeys.SetFloat( pKV->GetName(), pKV->GetFloat() );
			break;
		case KeyValues::TYPE_PTR:
			destKeys.SetPtr( pKV->GetName(), pKV->GetPtr() );
			break;
		}
	}
}

//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
void AccumulatePatchKeyValues( KeyValues &srcKeyValues, KeyValues &patchKeyValues )
{
	KeyValues *pDestInsertSection = patchKeyValues.FindKey( "insert" );
	if ( pDestInsertSection == nullptr )
	{
		pDestInsertSection = new KeyValues( "insert" );
		patchKeyValues.AddSubKey( pDestInsertSection );
	}

	KeyValues *pDestReplaceSection = patchKeyValues.FindKey( "replace" );
	if ( pDestReplaceSection == nullptr )
	{
		pDestReplaceSection = new KeyValues( "replace" );
		patchKeyValues.AddSubKey( pDestReplaceSection );
	}

	KeyValues *pSrcInsertSection = srcKeyValues.FindKey( "insert" );
	if ( pSrcInsertSection )
	{
		MergeKeyValues( *pSrcInsertSection, *pDestInsertSection );
	}

	KeyValues *pSrcReplaceSection = srcKeyValues.FindKey( "replace" );
	if ( pSrcReplaceSection )
	{
		MergeKeyValues( *pSrcReplaceSection, *pDestReplaceSection );
	}
}

//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
bool AccumulateRecursiveVmtPatches( KeyValues &patchKeyValuesOut, KeyValues **ppBaseKeyValuesOut, const KeyValues& keyValues, const char *pPathID, std::vector< FileNameHandle_t > *pIncludes )
{
	if ( pIncludes )
	{
		pIncludes->clear(); pIncludes->shrink_to_fit();
	}

	patchKeyValuesOut.Clear();

	if ( V_stricmp( keyValues.GetName(), "patch" ) != 0 )
	{
		// Not a patch file, nothing to do
		if ( ppBaseKeyValuesOut )
		{
			// flag to the caller that the passed in keyValues are in fact final non-patch values
			*ppBaseKeyValuesOut = nullptr;
		}
		return true;
	}

	KeyValues *pCurrentKeyValues = keyValues.MakeCopy();

	// Recurse down through all patch files:
	int nCount = 0;
	while( ( nCount < 10 ) && ( V_stricmp( pCurrentKeyValues->GetName(), "patch" ) == 0 ) )
	{
		// Accumulate the new patch keys from this file
		AccumulatePatchKeyValues( *pCurrentKeyValues, patchKeyValuesOut );
		
		// Load the included file
		const char *pIncludeFileName = pCurrentKeyValues->GetString( "include" );

		if ( pIncludeFileName == nullptr )
		{
			// A patch file without an $include key? Not good...
			Warning( "VMT patch file has no $include key - invalid!\n" );
			contract_assert( pIncludeFileName );
			break;
		}

		std::string includeFileName( ks::nz( pIncludeFileName ) ); // copy off the string before we clear the keyvalues it lives in
		pCurrentKeyValues->Clear();
		bool bSuccess = pCurrentKeyValues->LoadFromFile( g_pFullFileSystem, includeFileName.c_str(), pPathID );
		if( bSuccess )
		{
			if ( pIncludes )
			{
				// Remember that we included this file for the pure server stuff.
				pIncludes->push_back( g_pFullFileSystem->FindOrAddFileName( includeFileName.c_str() ) );
			}
		}
		else
		{
			pCurrentKeyValues->deleteThis();
			#ifndef DEDICATED
			{
				Warning( "Failed to load $include VMT file (%s)\n", includeFileName.data() );
			}
			#endif
			contract_assert( bSuccess );
			return false;
		}

		nCount++;
	}

	if ( ppBaseKeyValuesOut )
	{
		*ppBaseKeyValuesOut = pCurrentKeyValues;
	}
	else
	{
		pCurrentKeyValues->deleteThis();
	}

	if( nCount >= 10 )
	{
		Warning( "Infinite recursion in patch file?\n" );
	}
	return true;
}

//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
void ExpandPatchFile( KeyValues& keyValues, KeyValues &patchKeyValues, const char *pPathID, std::vector< FileNameHandle_t > *pIncludes )
{
	KeyValues *pNonPatchKeyValues = nullptr;
	bool bSuccess = AccumulateRecursiveVmtPatches( patchKeyValues, &pNonPatchKeyValues, keyValues, pPathID, pIncludes );
	if ( !bSuccess )
	{
		return;
	}

	if ( pNonPatchKeyValues != nullptr )
	{
		// We're dealing with a patch file. Apply accumulated patches to final vmt
		ApplyPatchKeyValues( *pNonPatchKeyValues, patchKeyValues );
		keyValues = *pNonPatchKeyValues;
		pNonPatchKeyValues->deleteThis();
	}
}

//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
bool LoadVMTFile( KeyValues &vmtKeyValues, KeyValues &patchKeyValues, const char *pMaterialName, bool bAbsolutePath, std::vector< FileNameHandle_t > *pIncludes )
{
	char pFileName[MAX_PATH];
	const char *pPathID = "GAME";
	if ( !bAbsolutePath )
	{
		V_snprintf( pFileName, sizeof( pFileName ), "materials/%s.vmt", pMaterialName );
	}
	else
	{
		V_snprintf( pFileName, sizeof( pFileName ), "%s.vmt", pMaterialName );
		if ( pMaterialName[0] == '/' && pMaterialName[1] == '/' && pMaterialName[2] != '/' )
		{
			// UNC, do full search
			pPathID = nullptr;
		}
	}

	if ( !vmtKeyValues.LoadFromFile( g_pFullFileSystem, pFileName, pPathID ) )
	{
		return false;
	}
	ExpandPatchFile( vmtKeyValues, patchKeyValues, pPathID, pIncludes );

	return true;
}

int IMaterial::GetNumPasses()
{
	if ( m_bSubRect )
		return m_pMaterialPage->GetNumPasses();
	Precache_Inline();
//	int mod = m_ShaderRenderState.m_Modulation;
	int mod = 0;
	return m_ShaderRenderState.m_pSnapshots[mod].m_nPassCount;
}

int IMaterial::GetTextureMemoryBytes()
{
	if ( m_bSubRect )
		return m_pMaterialPage->GetTextureMemoryBytes();
	Precache_Inline();
	int bytes = 0;
	int i;
	for( i = 0; i < m_VarCount; i++ )
	{
		IMaterialVar *pVar = m_pShaderParams[i];
		if( pVar->GetType() == MATERIAL_VAR_TYPE_TEXTURE )
		{
			ITexture *pTexture = pVar->GetTextureValue();
			if( pTexture && pTexture != ( ITexture * )0xffffffff )
			{
				bytes += pTexture->GetApproximateVidMemBytes();
			}
		}
	}
	return bytes;
}

bool IMaterial::NeedsFixedFunctionFlashlight() const
{
	if ( m_bSubRect )
		return m_pMaterialPage->NeedsFixedFunctionFlashlight();
	return ( GetMaterialVarFlags2() & MATERIAL_VAR2_NEEDS_FIXED_FUNCTION_FLASHLIGHT ) &&
		MaterialSystem()->InFlashlightMode();
}

bool IMaterial::IsUsingVertexID() const
{
	if ( m_bSubRect )
		return m_pMaterialPage->IsUsingVertexID();
	return ( GetMaterialVarFlags2() & MATERIAL_VAR2_USES_VERTEXID ) != 0;
}

void IMaterial::DeleteIfUnreferencedImmediate()
{
	if ( m_bSubRect )
	{
		if ( m_nRefCount > 0 )
			return;
		MaterialSystem()->RemoveMaterialSubRect( this );
		return;
	}
	if ( m_RefCount > 0 )
		return;
	IMaterialVar::DeleteUnreferencedTextures( true );
	MaterialSystem()->RemoveMaterial( this );
	IMaterialVar::DeleteUnreferencedTextures( false );
}

void IMaterial::CompactMaterialVars()
{
	if ( m_bSubRect )
	{
		::CompactMaterialVars( m_aMaterialVars.data(), std::ssize( m_aMaterialVars ) );
		return;
	}
	if ( m_ProxyCount == 0)
	{
		::CompactMaterialVars( GetShaderParams(), ShaderParamCount() );
	}
}

bool IMaterial::HasQueueFriendlyProxies() const
{
	if ( m_bSubRect )
		return m_pMaterialPage->HasQueueFriendlyProxies();
	if ( !HasProxy() )
		return false;
	
	bool anyAsync = false;
	bool allAsync = true;
	for  ( int i = 0; i < m_ProxyCount; ++i )
	{
		const bool isAsync = m_ppProxies[ i ]->CanBeCalledAsync();
		anyAsync = anyAsync || isAsync;
		allAsync = allAsync && isAsync;
	}
	
	// The code doesn't currently handle this, it would need to be updated.
	contract_assert( anyAsync == allAsync );

	return anyAsync;
}


bool IMaterial::SetTempExcluded( bool bSet, int nExcludedDimensionLimit )
{
	if ( m_bSubRect )
		return false;
	// iterate all texture variables
	for ( int i = 0; i < m_VarCount; i++ )
	{
		// there are some texture which we will absolutely not temp exclude
		if ( i == FLASHLIGHTTEXTURE )
			continue;

		IMaterialVar *pVar = m_pShaderParams[i];
		if ( !pVar || 
			pVar->GetType() != MATERIAL_VAR_TYPE_TEXTURE || 
			pVar->IsTextureValueInternalEnvCubemap() )
		{
			// not possible to temp exclude these
			continue;
		}

		ITexture *pTexture = pVar->GetTextureValue();
		if ( pTexture && ((ITexture*)pTexture)->MarkAsTempExcluded( bSet, nExcludedDimensionLimit ) )
		{
			DevMsg( "SetTempExcluded: %s: %s (%d)\n", bSet ? "Excluding" : "Restoring", pTexture->GetName(), ((ITexture*)pTexture)->GetReferenceCount() );
			((ITexture*)pTexture)->UpdateExcludedState();
		}
	}

	return true;
}


// Members defined inline by the former material classes

IMaterialVar** IMaterial::GetVars()
{
	return m_pShaderParams;
}

bool IMaterial::IsPrecached_Inline() const
{
	return (m_Flags & MATERIAL_IS_PRECACHED) != 0;
}

bool IMaterial::IsPrecachedVars_Inline() const
{
	return (m_Flags & MATERIAL_VARS_IS_PRECACHED) != 0;
}

bool IMaterial::InMaterialPage()
{
	if ( m_bSubRect )
		return true;
	return false;
}

IMaterial	* IMaterial::GetMaterialPage()
{
	if ( m_bSubRect )
		return m_pMaterialPage;
	return nullptr;
}

CBasePerMaterialContextData ** IMaterial::GetContextData( int modulationFlags )
{
	if ( m_bSubRect )
		return nullptr;
	return &(m_ShaderRenderState.m_pSnapshots[modulationFlags].m_pContextData[0]);
}

bool IMaterial::PrecacheVars_Inline( KeyValues *pKeyValues, KeyValues *pPatchKeyValues, std::vector< FileNameHandle_t > *pIncludes )
{
		
		contract_assert( !!pKeyValues == !!pPatchKeyValues );

		
		if( IsPrecachedVars_Inline() )
			return true;

		return PrecacheVars_Internal( pKeyValues, pPatchKeyValues, pIncludes );
}

void IMaterial::Precache_Inline()
{
		
		if ( IsPrecached_Inline() )
			return;

		
		if ( !PrecacheVars_Inline() )
			return;

		Precache_Internal();
}

void IMaterial::ReportVarChanged( IMaterialVar *pVar )
{
	if ( m_bSubRect )
	{
		m_pMaterialPage->ReportVarChanged(pVar);
		return;
	}
	
		m_ChangeID++;
}

uint32 IMaterial::GetChangeID() const
{
	if ( m_bSubRect )
		return m_pMaterialPage->GetChangeID();
	return m_ChangeID;
}

uint32 IMaterial::GetChangeTimestamp() const
{
	return m_ChangeID ^ g_nDebugVarsSignature;
}





//-----------------------------------------------------------------------------
// Game and engine code calls these on the material; while the calling thread records a call
// queue (mat_queue_mode) they are queued for the render thread, which applies them immediately.
// The modulation getters return the values as they will be once the queue has run.
//-----------------------------------------------------------------------------
static ICallQueue *CurrentCallQueue()
{
	return materials->GetRenderContext()->GetCallQueue();
}

void IMaterial::DecrementReferenceCount()
{
	if ( ICallQueue *pCallQueue = CurrentCallQueue() )
		pCallQueue->QueueCall( this, &IMaterial::DecrementReferenceCountImmediate );
	else
		DecrementReferenceCountImmediate();
}

void IMaterial::DeleteIfUnreferenced()
{
	if ( ICallQueue *pCallQueue = CurrentCallQueue() )
		pCallQueue->QueueCall( this, &IMaterial::DeleteIfUnreferencedImmediate );
	else
		DeleteIfUnreferencedImmediate();
}

void IMaterial::RecomputeStateSnapshots()
{
	if ( ICallQueue *pCallQueue = CurrentCallQueue() )
		pCallQueue->QueueCall( this, &IMaterial::RecomputeStateSnapshotsImmediate );
	else
		RecomputeStateSnapshotsImmediate();
}

void IMaterial::SetMaterialVarFlag( MaterialVarFlags_t flag, bool on )
{
	if ( ICallQueue *pCallQueue = CurrentCallQueue() )
		pCallQueue->QueueCall( this, &IMaterial::SetMaterialVarFlagImmediate, flag, on );
	else
		SetMaterialVarFlagImmediate( flag, on );
}

void IMaterial::AlphaModulate( float alpha )
{
	if ( ICallQueue *pCallQueue = CurrentCallQueue() )
		pCallQueue->QueueCall( this, &IMaterial::AlphaModulateImmediate, alpha );
	else
		AlphaModulateImmediate( alpha );
	m_flPendingAlphaModulation = alpha;
}

void IMaterial::ColorModulate( float r, float g, float b )
{
	if ( ICallQueue *pCallQueue = CurrentCallQueue() )
		pCallQueue->QueueCall( this, &IMaterial::ColorModulateImmediate, r, g, b );
	else
		ColorModulateImmediate( r, g, b );
	m_vecPendingColorModulation.Init( r, g, b );
}

float IMaterial::GetAlphaModulation()
{
	return m_flPendingAlphaModulation;
}

void IMaterial::GetColorModulation( float *r, float *g, float *b )
{
	*r = m_vecPendingColorModulation.x;
	*g = m_vecPendingColorModulation.y;
	*b = m_vecPendingColorModulation.z;
}

//TODO: need to base this as if the queued state is 100% up to date
bool IMaterial::IsTranslucent()
{
	return IsTranslucentInternal( m_flPendingAlphaModulation );
}

void IMaterial::SyncPendingModulation()
{
	m_flPendingAlphaModulation = GetAlphaModulationImmediate();
	GetColorModulationImmediate( &m_vecPendingColorModulation.x, &m_vecPendingColorModulation.y, &m_vecPendingColorModulation.z );
}
