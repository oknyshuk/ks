// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

import ks.core.dbg;
import ks.core.scratcharena;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.vector2d;
import ks.math.vmatrix;
import ks.platform;
import ks.tier1.convar;
import ks.tier1.filename_table;
import ks.tier1.fixed_pool;
import ks.tier1.intern_pool;
import ks.tier1.keyvalues;
import ks.tier1.string_ops;
import ks.tier1.strtools;
#include "imaterialinternal.h"
#include "bitmap/tgaloader.h"
#include "colorspace.h"
#include "materialsystem/imaterialvar.h"
#include "materialsystem/itexture.h"
import std;
import std.compat;
#include "materialsystem_global.h"
#include "shaderapi/ishaderapi.h"
#include "materialsystem/imaterialproxy.h"							   
#include "shadersystem.h"
#include "IHardwareConfigInternal.h"
#include "filesystem.h"
#include "shaderapi/ishaderutil.h"
#include "vtf/vtf.h"
#include "texturemanager.h"
#include "itextureinternal.h"

static IMaterialVar *CreateMaterialVarFromKeyValue( IMaterial* pMaterial, KeyValues* pKeyValue );




// NOTE: This must be the last file included


//-----------------------------------------------------------------------------
// Purpose: Static create method for material subrect.
//-----------------------------------------------------------------------------
IMaterial* IMaterial::CreateMaterialSubRect( char const* pMaterialName, const char *pTextureGroupName, 
															 KeyValues *pVMTKeyValues, KeyValues *pPatchKeyValues, bool bAssumeCreateFromFile )
{
	return new IMaterial( pMaterialName, pTextureGroupName, pVMTKeyValues, pPatchKeyValues, bAssumeCreateFromFile );
}

//-----------------------------------------------------------------------------
// Purpose: Static destroy method for material subrect.
//-----------------------------------------------------------------------------
void IMaterial::DestroyMaterialSubRect( IMaterial* pMaterial )
{
	if ( pMaterial )
	{
		IMaterial* pMat = static_cast<IMaterial*>( pMaterial );
		delete pMat;
	}
}

//-----------------------------------------------------------------------------
// Purpose: Constructor
//-----------------------------------------------------------------------------
IMaterial::IMaterial( const char *pMaterialName, const char *pTextureGroupName,
								    KeyValues *pVMTKeyValues, KeyValues *pPatchKeyValues, bool bAssumeCreateFromFile ) :
	m_bSubRect( true )
{
	ks::ScratchArena<> scratch;

	// Name with extension stripped off.
	int len = V_strlen( pMaterialName );
	char* pTemp = ( char* ) scratch.AllocBytes( len + 1 );
	V_strncpy( pTemp, pMaterialName, len + 1 );
	V_strlower( pTemp );
	pTemp[ len - 4 ] = '\0';
	m_symName = ks::global_symbols().intern( pTemp );

#ifdef _DEBUG
	m_pSubRectDebugName = new char[V_strlen( pTemp ) + 1];
	V_strncpy( m_pSubRectDebugName, pTemp, V_strlen( pTemp ) + 1 );
#endif

	m_pMaterialPage = nullptr;
	m_pModelMaterialPage = nullptr;
	m_iEnumID = 0;
	m_symTextureGroupName = ks::global_symbols().intern( ks::nz( pTextureGroupName ) );
	m_vecOffset.Init();
	m_vecScale.Init();
	m_vecSize.Init();
	m_nRefCount = 0;
	m_fLocal = 0;
	m_aMaterialVars.clear(); m_aMaterialVars.shrink_to_fit();

	if ( pTemp[0] == '/' && pTemp[1] == '/' && pTemp[2] != '/' )
	{
		m_fLocal |= MATERIALSUBRECT_USES_UNC_FILENAME;
	}
	if ( !bAssumeCreateFromFile )
	{
		m_pSubRectVMTKeyValues = pVMTKeyValues;
		if (m_pSubRectVMTKeyValues)
		{
			m_fLocal |= MATERIALSUBRECT_IS_MANUALLY_CREATED; 
		}
		// Precache immediately.  We need the material page immediately.
		Precache();
	}
	else
	{
		m_pSubRectVMTKeyValues = nullptr;
		PrecacheVars( pVMTKeyValues, pPatchKeyValues );
		Precache();
	}

	contract_assert( m_pMaterialPage );

	// Increment the material page usage counter.
	m_pMaterialPage->IncrementReferenceCount();
	if ( m_pModelMaterialPage )
	{
		m_pModelMaterialPage->IncrementReferenceCount();
	}
}

//-----------------------------------------------------------------------------
// Purpose: Deconstructor
//-----------------------------------------------------------------------------

//-----------------------------------------------------------------------------
// Sets new VMT shader parameters for the material
//-----------------------------------------------------------------------------



//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------


//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------


//-----------------------------------------------------------------------------
// Purpose: Return the size of the subrect not the texture page size (width).
//-----------------------------------------------------------------------------


//-----------------------------------------------------------------------------
// Purpose: Return the size of the subrect not the texture page size (height).
//-----------------------------------------------------------------------------


//-----------------------------------------------------------------------------
// Purpose: Return the texture offset into the texture page.
//-----------------------------------------------------------------------------


//-----------------------------------------------------------------------------
// Purpose: Return the texture scale (size) within the texture page.
//-----------------------------------------------------------------------------


//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------


//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------


//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------



//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
bool IMaterial::IsPrecached() const
{
	if ( m_bSubRect )
		return ( m_fLocal & MATERIALSUBRECT_IS_PRECACHED ) != 0;
	return IsPrecached_Inline();
}


//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
bool IMaterial::IsPrecachedVars() const
{
	if ( m_bSubRect )
		return ( m_fLocal & MATERIALSUBRECT_VARS_IS_PRECACHED ) != 0;
	return IsPrecachedVars_Inline();
}


//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------



//-----------------------------------------------------------------------------
// Do we use a UNC-specified materal name?
//-----------------------------------------------------------------------------



//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void IMaterial::Precache()
{
	if ( m_bSubRect )
	{
		// Are we already precached?
		if ( IsPrecached() )
			return;

		// Load data from the .vmt file.
		if ( !PrecacheVars() )
			return;

		SyncPendingModulation();

		// Precached.
		m_fLocal |= MATERIALSUBRECT_IS_PRECACHED;
		return;
	}
	Precache_Inline();
}
		  

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
bool IMaterial::PrecacheVars( KeyValues *pVMTKeyValues, KeyValues *pPatchKeyValues, std::vector< FileNameHandle_t > *pIncludes )
{
	if ( m_bSubRect )
	{
		// FIXME:  Should call through to the parent material for all of this???
		// We should get both parameters or neither
		contract_assert( ( pVMTKeyValues == nullptr ) ? ( pPatchKeyValues == nullptr ) : ( pPatchKeyValues != nullptr ) );

		// Are we already precached?
		if( IsPrecachedVars() )
			return true;

		// load data from the vmt file
		bool bOk = false;
		KeyValues *vmtKeyValues = nullptr;
		KeyValues *patchKeyValues = nullptr;
		if ( m_pSubRectVMTKeyValues )
		{
			// Use the procedural KeyValues
			vmtKeyValues = m_pSubRectVMTKeyValues;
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
			// load data from the vmt file
			vmtKeyValues = new KeyValues( "vmt" );
			patchKeyValues = new KeyValues( "vmt_patches" );
			if( !LoadVMTFile( *vmtKeyValues, *patchKeyValues, GetName(), UsesUNCFileName(), nullptr ) )
			{
				Warning( "IMaterial::PrecacheVars: error loading vmt file for %s\n", GetName() );
				goto precacheVarsDone;
			}
		}

		// Get the "Subrect" material vars.
		ParseMaterialVars( *vmtKeyValues );

		// Setup the "Subrect" material vars.
		SetupMaterialVars();

		// Vars are precached.
		m_fLocal |= MATERIALSUBRECT_VARS_IS_PRECACHED;
		bOk = true;

	precacheVarsDone:
		// Clean up
		if ( ( vmtKeyValues != m_pSubRectVMTKeyValues ) && ( vmtKeyValues != pVMTKeyValues ) )
		{
			vmtKeyValues->deleteThis();
		}
		if ( patchKeyValues != pPatchKeyValues )
		{
			patchKeyValues->deleteThis();
		}

		return bOk;
	}
	return PrecacheVars_Inline( pVMTKeyValues, pPatchKeyValues, pIncludes );
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void IMaterial::ParseMaterialVars( KeyValues &keyValues )
{
	KeyValues *pKeyValues = &keyValues;

	// I'm not quite sure how this can happen, but we'll see... 
	const char *pShaderName = pKeyValues->GetName();
	if ( !pShaderName )
	{
		DevWarning( 1, "IMaterial::InitializeShader: Shader not specified in material %s.\n", GetName() );
		contract_assert( 0 );
		pShaderName = true ? "Wireframe_DX6" : "Wireframe_DX9";
	}

	// Verify we have the correct "shader."  There is only one type.
	// Needs to be case insensitive because we can't guarantee case specified in VMTs
	if ( !V_stricmp( pShaderName, "subrect" ) )
	{
		KeyValues *pVar = pKeyValues->GetFirstSubKey();
		while ( pVar )
		{
			if ( !V_stricmp( pVar->GetName(), "$Pos" ) )
			{
				std::sscanf( pVar->GetString(), "%f %f", &m_vecOffset.x, &m_vecOffset.y );
			}
			else if ( !V_stricmp( pVar->GetName(), "$Size" ) )
			{
				std::sscanf( pVar->GetString(), "%f %f", &m_vecSize.x, &m_vecSize.y );
			}
			else if ( !V_stricmp( pVar->GetName(), "$Material" ) )
			{
				m_pMaterialPage = static_cast<IMaterial*>( MaterialSystem()->FindMaterial( pVar->GetString(), TEXTURE_GROUP_DECAL ) );
				m_pMaterialPage = m_pMaterialPage; //always work with the realtime material internally
			}
			else if ( !V_stricmp( pVar->GetName(), "$ModelMaterial" ) )
			{
				IMaterial *pMaterial = static_cast<IMaterial*>( MaterialSystem()->FindMaterial( pVar->GetString(), TEXTURE_GROUP_DECAL ) );
				pMaterial = pMaterial; //always work with the realtime material internally
				if ( !pMaterial->IsErrorMaterial() )
				{
					m_pModelMaterialPage = pMaterial;
				}
			}
//			else if ( !V_stricmp( pVar->GetName(), "$decalscale" ) )
//			{
//				m_flDecalScale = pVar->GetFloat();
//			}

			// Add var to list.
			IMaterialVar *pNewVar = CreateMaterialVarFromKeyValue( this, pVar );
			if ( pNewVar )
			{
				m_aMaterialVars.push_back( pNewVar );		
			}

			// Continue getting the keys until they are all found.
			pVar = pVar->GetNextKey();
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void IMaterial::SetupMaterialVars()
{
	if ( !m_pMaterialPage )
	{
		DevWarning( 1, "IMaterial::SetupMaterialVars: Invalid Material Page!\n" );
		return;
	}

	// Ask the material page for its size, causes precache to occur
	int nMaterialPageWidth = m_pMaterialPage->GetMappingWidth();
	int nMaterialPageHeight = m_pMaterialPage->GetMappingHeight();

	if ( m_pModelMaterialPage )
	{
		// a subrect optionally supports a redirection for a model material
		// precache this now, same as the subrect's material page
		// otherwise, runtime load hitch when model rendering accesses
		m_pModelMaterialPage->GetMappingWidth();
	}

	// Normalize the offset and scale.
	float flOOWidth = 1.0f / static_cast<float>( nMaterialPageWidth );
	float flOOHeight = 1.0f / static_cast<float>( nMaterialPageHeight );

	// Add 0.5f to push the image "in" by 1/2 a texel, and subtract 1.0f to push it
	// "in" by 1/2 a texel on the other side.
	m_vecOffset.x += 1.0f;
	m_vecOffset.y += 1.0f;
	m_vecOffset.x *= flOOWidth;
	m_vecOffset.y *= flOOHeight;
	m_vecScale.x = ( m_vecSize.x - 2.0f ) * flOOWidth;
	m_vecScale.y = ( m_vecSize.y - 2.0f ) * flOOHeight;
}

//-----------------------------------------------------------------------------
// Purpose: Look through 
//-----------------------------------------------------------------------------
 



//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
IMaterialVar * IMaterial::GetDummyMaterialVar()
{
	static IMaterialVar* pDummyVar = 0;
	if ( !pDummyVar )
		pDummyVar = IMaterialVar::Create( 0, "$dummyVar", 0 );

	return pDummyVar;
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------


//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------


//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------


//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------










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
// Creates a vector material var
//-----------------------------------------------------------------------------
static IMaterialVar* CreateVectorMaterialVarFromKeyValue( IMaterial* pMaterial, KeyValues* pKeyValue )
{
	float vecVal[4];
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
					"Did you forget to surround the vector with \"s?\n", pMaterial->GetName(), pKeyValue->GetName() );
			}

			// allow for vec2's, etc.
			vecVal[i] = 0.0f;
			break;
		}

		char* pEnd;

		vecVal[i] = std::strtod( pScan, &pEnd );
		if (pScan == pEnd)
		{
			Warning( "Error in .VMT file: error parsing vector element \"%s\" in \"%s\"\n", pKeyValue->GetName(), pMaterial->GetName() );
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
	
	// Create the variable!
	return IMaterialVar::Create( pMaterial, pKeyValue->GetName(), vecVal, i );
}

//-----------------------------------------------------------------------------
// Creates a vector material var
//-----------------------------------------------------------------------------
static IMaterialVar* CreateMatrixMaterialVarFromKeyValue( IMaterial* pMaterial, KeyValues* pKeyValue )
{
	char const* pScan = pKeyValue->GetString();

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
		return IMaterialVar::Create( pMaterial, pKeyValue->GetName(), mat );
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

		return IMaterialVar::Create( pMaterial, pKeyValue->GetName(), mat );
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
	return IMaterialVar::Create( pMaterial, pKeyValue->GetName(), mat );
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
static IMaterialVar *CreateMaterialVarFromKeyValue( IMaterial* pMaterial, KeyValues* pKeyValue )
{
	switch( pKeyValue->GetDataType() )
	{
	case KeyValues::TYPE_INT:
		{
			return IMaterialVar::Create( pMaterial, pKeyValue->GetName(), pKeyValue->GetInt() );
		}

	case KeyValues::TYPE_FLOAT:
		{
			return IMaterialVar::Create( pMaterial, pKeyValue->GetName(), pKeyValue->GetFloat() );
		}

	case KeyValues::TYPE_STRING:
		{
			char const* pString = pKeyValue->GetString();
			if (!pString || !pString[0])
				return 0;

			// Look for matrices
			IMaterialVar *pMatrixVar = CreateMatrixMaterialVarFromKeyValue( pMaterial, pKeyValue );
			if ( pMatrixVar )
				return pMatrixVar;

			// Look for vectors
			if ( !IsVector( pString ) )
				return IMaterialVar::Create( pMaterial, pKeyValue->GetName(), pString );

			// Parse the string as a vector...
			return CreateVectorMaterialVarFromKeyValue( pMaterial, pKeyValue );
		}
	}

	return 0;
}


