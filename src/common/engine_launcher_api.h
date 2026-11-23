#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

// engine/launcher interface

import std;
import ks.platform;
import ks.tier1.iappsystem;


struct StartupInfo_t
{
	void *m_pInstance;
	const char *m_pBaseDirectory;	// Executable directory ("c:/program files/half-life 2", for example)
	const char *m_pInitialMod;		// Mod name ("cstrike", for example)
	const char *m_pInitialGame;		// Root game name ("hl2", for example, in the case of cstrike)
	bool m_bTextMode;
};


//-----------------------------------------------------------------------------
// Return values from the initialization stage of the application framework
//-----------------------------------------------------------------------------
enum
{
	INIT_RESTART = INIT_LAST_VAL,
	RUN_FIRST_VAL,
};


//-----------------------------------------------------------------------------
// Return values from IEngineAPI::Run.
//-----------------------------------------------------------------------------
enum
{
	RUN_OK = RUN_FIRST_VAL,
	RUN_RESTART,
};


//-----------------------------------------------------------------------------
// Main engine interface to launcher + tools
//-----------------------------------------------------------------------------
// Main engine interface exposed to the launcher. The one object is g_EngineAPI (sys_dll2.cpp);
// the launcher calls its lifetime functions in order.
class CEngineAPI
{
public:
	// Lifetime
	bool Connect();
	void Disconnect();
	InitReturnVal_t Init();
	void Shutdown();

	// This function must be called before init
	bool SetStartupInfo( StartupInfo_t &info );

	// Run the engine
	int Run( );

	// Sets the engine to run in a particular editor window
	void SetEngineWindow( void *hWnd );

	// Posts a console command
	void PostConsoleCommand( const char *pConsoleCommand );

	// Are we running the simulation?
	bool IsRunningSimulation( ) const;

	// Start/stop running the simulation
	void ActivateSimulation( bool bActive );

	// Reset the map we're on
	void SetMap( const char *pMapName );

	bool MainLoop();

private:
	int RunListenServer();

	// Hooks a particular mod up to the registry
	void SetRegistryMod( const char *pModName );

	// One-time setup, based on the initially selected mod
	// FIXME: This should move into the launcher!
	bool OnStartup( void *pInstance, const char *pStartupModName );
	void OnShutdown();

	// Initialization, shutdown of a mod.
	bool ModInit( const char *pModName, const char *pGameDir );
	void ModShutdown();

	// Initializes, shuts down the registry
	bool InitRegistry( const char *pModName );
	void ShutdownRegistry();

	// Handles there being an error setting up the video mode
	InitReturnVal_t HandleSetModeError();

	// Purpose: Message pump when running stand-alone
	void PumpMessages();

	// Purpose: Message pump when running with the editor
	void PumpMessagesEditMode( bool &bIdle, long &lIdleCount );

	// Activate/deactivates edit mode shaders
	void ActivateEditModeShaders( bool bActive );

private:
	void *m_hEditorHWnd = nullptr;
	bool m_bRunningSimulation = false;
	StartupInfo_t m_StartupInfo = {};
};

extern CEngineAPI g_EngineAPI;
