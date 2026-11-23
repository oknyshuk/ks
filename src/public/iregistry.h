#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

import ks.platform;


//-----------------------------------------------------------------------------
// Purpose: Interface to registry
//-----------------------------------------------------------------------------
class IRegistry
{
public:
	IRegistry();

	// Init/shutdown
	bool			Init( const char *platformName );
	bool			DirectInit( const char *subDirectoryUnderValve );
	void			Shutdown( void );

	// Read/write integers
	int				ReadInt( const char *key, int defaultValue = 0 );
	void			WriteInt( const char *key, int value );

	// Read/write strings
	const char		*ReadString( const char *key, const char *defaultValue = 0 );
	void			WriteString( const char *key, const char *value );

	// Read/write helper methods
	int				ReadInt( const char *pKeyBase, const char *pKey, int defaultValue = 0 );
	void			WriteInt( const char *pKeyBase, const char *key, int value );
	const char		*ReadString( const char *pKeyBase, const char *key, const char *defaultValue );
	void			WriteString( const char *pKeyBase, const char *key, const char *value );

private:
	bool			m_bValid;
};

extern IRegistry *registry;

// Creates it and calls Init
IRegistry *InstanceRegistry( char const *subDirectoryUnderValve );
// Calls Shutdown and deletes it
void ReleaseInstancedRegistry( IRegistry *reg );
