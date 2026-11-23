// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 2005 Valve Corporation

// Purpose: A higher level link library for general use in the game and tools.

#include <tier2/tier2.h>
#include <filesystem_init.h>
import ks.platform;
import ks.tier1.iappsystem;
import ks.tier1.interfaces;


void InitDefaultFileSystem( void )
{
	if ( !g_pFullFileSystem->Connect() )
	{
		std::exit(0);
	}

	if ( g_pFullFileSystem->Init() != INIT_OK )
	{
		std::exit(0);
	}

	g_pFullFileSystem->RemoveAllSearchPaths();
	g_pFullFileSystem->AddSearchPath( "", "LOCAL", PATH_ADD_TO_HEAD );
	g_pFullFileSystem->AddSearchPath( "", "DEFAULT_WRITE_PATH", PATH_ADD_TO_HEAD );
}

void ShutdownDefaultFileSystem(void)
{
	g_pFullFileSystem->Shutdown();
	g_pFullFileSystem->Disconnect();
}
