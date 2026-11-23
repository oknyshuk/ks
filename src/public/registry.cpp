// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

import ks.platform;
import ks.tier1.strtools;
#include "iregistry.h"
import std;

//-----------------------------------------------------------------------------
// Purpose: Exposes registry interface to rest of launcher
// Creates it and calls Init
IRegistry *InstanceRegistry( char const *subDirectoryUnderValve )
{
	IRegistry *instance = new IRegistry();
	instance->DirectInit( subDirectoryUnderValve );
	return instance;
}

// Calls Shutdown and deletes it
void ReleaseInstancedRegistry( IRegistry *reg )
{
	if ( !reg )
	{
		contract_assert( !"ReleaseInstancedRegistry( reg == NULL )!" );
		return;
	}

	reg->Shutdown();
	delete reg;
}

// Expose to launcher
static IRegistry g_Registry;
IRegistry *registry = &g_Registry;

//-----------------------------------------------------------------------------
// Read/write helper methods
//-----------------------------------------------------------------------------
int IRegistry::ReadInt( const char *pKeyBase, const char *pKey, int defaultValue )
{
	int nLen = std::strlen( pKeyBase );
	int nKeyLen = std::strlen( pKey );
	char *pFullKey = (char*)__builtin_alloca( nLen + nKeyLen + 2 );
	V_snprintf( pFullKey, nLen + nKeyLen + 2, "%s\\%s", pKeyBase, pKey );
	return ReadInt( pFullKey, defaultValue );
}

void IRegistry::WriteInt( const char *pKeyBase, const char *pKey, int value )
{
	int nLen = std::strlen( pKeyBase );
	int nKeyLen = std::strlen( pKey );
	char *pFullKey = (char*)__builtin_alloca( nLen + nKeyLen + 2 );
	V_snprintf( pFullKey, nLen + nKeyLen + 2, "%s\\%s", pKeyBase, pKey );
	WriteInt( pFullKey, value );
}

const char *IRegistry::ReadString( const char *pKeyBase, const char *pKey, const char *defaultValue )
{
	int nLen = std::strlen( pKeyBase );
	int nKeyLen = std::strlen( pKey );
	char *pFullKey = (char*)__builtin_alloca( nLen + nKeyLen + 2 );
	V_snprintf( pFullKey, nLen + nKeyLen + 2, "%s\\%s", pKeyBase, pKey );
	return ReadString( pFullKey, defaultValue );
}

void IRegistry::WriteString( const char *pKeyBase, const char *pKey, const char *value )
{
	int nLen = std::strlen( pKeyBase );
	int nKeyLen = std::strlen( pKey );
	char *pFullKey = (char*)__builtin_alloca( nLen + nKeyLen + 2 );
	V_snprintf( pFullKey, nLen + nKeyLen + 2, "%s\\%s", pKeyBase, pKey );
	WriteString( pFullKey, value );
}







//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
IRegistry::IRegistry( void )
{
	// Assume failure
	m_bValid	= false;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------


//-----------------------------------------------------------------------------
// Purpose: Read integer from registry
// Input  : *key - 
//			defaultValue - 
// Output : int
//-----------------------------------------------------------------------------
int IRegistry::ReadInt( const char *key, int defaultValue /*= 0*/ )
{
	return 0;
}

//-----------------------------------------------------------------------------
// Purpose: Save integer to registry
// Input  : *key - 
//			value - 
//-----------------------------------------------------------------------------
void IRegistry::WriteInt( const char *key, int value )
{
}

//-----------------------------------------------------------------------------
// Purpose: Read string value from registry
// Input  : *key - 
//			*defaultValue - 
// Output : const char
//-----------------------------------------------------------------------------
const char *IRegistry::ReadString( const char *key, const char *defaultValue /* = NULL */ )
{
	return 0;
}

//-----------------------------------------------------------------------------
// Purpose: Save string to registry
// Input  : *key - 
//			*value - 
//-----------------------------------------------------------------------------
void IRegistry::WriteString( const char *key, const char *value )
{
}



bool IRegistry::DirectInit( const char *subDirectoryUnderValve )
{

	return true;
}

//-----------------------------------------------------------------------------
// Purpose: Open default launcher key based on game directory
//-----------------------------------------------------------------------------
bool IRegistry::Init( const char *platformName )
{
	char subDir[ 512 ];
	std::snprintf( subDir, sizeof(subDir), "%s\\Settings", platformName );
	return DirectInit( subDir );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void IRegistry::Shutdown( void )
{
	if ( !m_bValid )
		return;

	// Make invalid
	m_bValid = false;
}
