#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation
import ks.core.basetypes;
import ks.math.compressed_vector;
import ks.math.vector;
import ks.platform;
import ks.tier1.exprevaluator;
import ks.tier1.strtools;

#include "materialsystem/itexture.h"
#include "shaderapi/ishaderapi.h"

inline bool IsTextureInternalEnvCubemap( const ITexture *pTexture )
{
	return ( pTexture == ( ITexture * )-1 );
}

//-----------------------------------------------------------------------------
// Ensures that caller provided names are consistent to the dictionary
//-----------------------------------------------------------------------------
inline char *NormalizeTextureName( const char *pName, char *pOutName, int nOutNameSize )
{
	// hdr textures have an ldr version and need to resolve correctly
	int nLen = V_strlen( pName ) + 1;
	if ( nLen <= 5 || V_stricmp( pName + nLen - 5, ".hdr" ) )
	{
		// strip any non .hdr extension
		V_StripExtension( pName, pOutName, nOutNameSize ); 
	}
	else
	{
		// keep .hdr extension
		V_strncpy( pOutName, pName, nOutNameSize );
	}

	V_strlower( pOutName );
	V_FixSlashes( pOutName, '/' );

	return pOutName;
}
