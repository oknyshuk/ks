#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

import std;
import ks.platform;
import ks.tier1.iappsystem;


struct ModInfo_t
{
	void *m_pInstance;
	const char *m_pBaseDirectory;	// Executable directory ("c:/program files/half-life 2", for example)
	const char *m_pInitialMod;		// Mod name ("cstrike", for example)
	const char *m_pInitialGame;		// Root game name ("hl2", for example, in the case of cstrike)
	bool m_bTextMode;
};


//-----------------------------------------------------------------------------
// Purpose: This is the interface exported by the engine.dll to allow a dedicated server front end
//  application to host it.
//-----------------------------------------------------------------------------
// The dedicated server's engine interface. The one object is g_DedicatedServerAPI (sys_dll2.cpp);
// the dedicated server calls its lifetime functions in order.
class CDedicatedServerAPI
{
public:
	// Lifetime
	bool Connect();
	void Disconnect();
	InitReturnVal_t Init();
	void Shutdown();

	// Initialize the engine with the specified base directory and interface factories
	bool		ModInit( ModInfo_t &info );
	// Shutdown the engine
	void		ModShutdown( void );
	// Run a frame
	bool		RunFrame( void );
	// Insert text into console
	void		AddConsoleText( char *text );
	// Get current status to display in the hlds UI (console window title bar, e.g. )
	void		UpdateStatus(float *fps, int *nActive, int *nMaxPlayers, char *pszMap, int maxlen );
	// Get current Hostname to display in the hlds UI (console window title bar, e.g. )
	void		UpdateHostname(char *pszHostname, int maxlen);

	// for the multi-processed fork() server, set the server instance number (1..)
	void        SetSubProcessID( int nID, ks::platform::socket *pSocketToParent );

	static void PreMinidumpCallback( void *pvContext );
	void PreMinidumpCallbackImpl();

private:
	int BuildMapCycleListHints( char **hints );
};

extern CDedicatedServerAPI g_DedicatedServerAPI;
