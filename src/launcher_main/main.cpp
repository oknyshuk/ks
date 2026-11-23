// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

// Purpose: Entry point of srceng. The engine, game server and game client are linked into
// this executable, so there is nothing to locate or load: call straight into the launcher.

import ks.platform;

// Both game sides are linked into this executable; they define the entry points of game_entry.h.
import ks.server;
import ks.client;

// srceng is not a dedicated server: the engine never calls these.
#include "idedicatedexports.h"
void DedicatedExports_Sys_Printf( const char * ) {}
void DedicatedExports_RunServer() {}
bool DedicatedExports_IsGuiDedicatedServer() { return false; }

extern "C" int LauncherMain( int argc, char **argv );

int main( int argc, char *argv[] )
{
	return LauncherMain( argc, argv );
}
