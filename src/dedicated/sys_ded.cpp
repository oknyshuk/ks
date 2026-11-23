// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation
// Copyright (c) 2026 oknyshuk


#include <cstdio>
import std;
import ks.core.cmdline;
import ks.core.logging;
import ks.core.platform;
import ks.core.types;
import ks.core.wchartypes;
import ks.math.mathlib;
import ks.platform;
import ks.tier1.cvar;
import ks.tier1.icvar;
import ks.tier1.interfaces;
import ks.tier1.strtools;
#include "isys.h"
#include "dedicated.h"
#include "engine_hlds_api.h"
#include "idedicatedexports.h"
#include "appframework/AppFramework.h"
#include "filesystem_init.h"
#include "tier2/tier2.h"
#include "dedicated.h"
#include "istudiorender.h"
#include "datacache/imdlcache.h"
#include "vphysics_interface.h"
#include "vscript/ivscript.h"
#include "SoundEmitterSystem/isoundemittersystembase.h"
#include "materialsystem/imaterialsystem.h"
#include "datacache/idatacache.h"

bool InitInstance( );
void Cvar_InstallEngineHooks( ICvar *pCVar );
void Cvar_RemoveEngineHooks();
void ProcessConsoleInput( void );
const char *UTIL_GetExecutableDir( );
const char *UTIL_GetBaseDir( void );

const char *g_gameName = "csgo";

#include "console/TextConsoleUnix.h"
CTextConsoleUnix console;

CDedicatedServerAPI *engine = &g_DedicatedServerAPI;

int g_nSubProcessId = 0;

extern char g_szEXEName[ 256 ];

class CDedicatedServerLoggingListener : public ILoggingListener
{
public:
	CDedicatedServerLoggingListener() : ILoggingListener( [this]( const LoggingContext_t *pContext, const tchar *pMessage ) { Log( pContext, pMessage ); } ) {}

	void Log( const LoggingContext_t *pContext, const tchar *pMessage )
	{
		if ( sys )
		{
			if ( g_nSubProcessId )
			{
				sys->Printf( " #%0x2d:%s", g_nSubProcessId, pMessage );
			}
			else
			{
				sys->Printf( "#%s", pMessage );
			}
		}

		if ( pContext->m_Severity == LS_ERROR )
		{
			std::fflush(stdout);
			Plat_ExitProcess(1);
		}
	}
};


#define MAX_LINUX_CMDLINE 2048
static char linuxCmdline[ MAX_LINUX_CMDLINE + 1 ];

void BuildCmdLine( int argc, char **argv )
{
	int len;
	int i;
	
	for (len = 0, i = 0; i < argc; i++)
	{
		len += std::strlen(argv[i]);
	}
	
	if ( len > MAX_LINUX_CMDLINE )
	{
		std::printf( "command line too long, %i max\n", MAX_LINUX_CMDLINE );
		std::exit(-1);
		return;
	}
	
	linuxCmdline[0] = '\0';
	for ( i = 0; i < argc; i++ )
	{
		if ( i > 0 )
		{
			std::strcat( linuxCmdline, " " );
		}
		std::strcat( linuxCmdline, argv[ i ] );
	}
}

char *GetCommandLine()
{
	return linuxCmdline;
}

static CNonFatalLoggingResponsePolicy s_NonFatalLoggingResponsePolicy;
static CDedicatedServerLoggingListener s_DedicatedServerLoggingListener;

bool RunServerIteration( bool bSupressStdIOBecauseWeAreAForkedChild )
{
	bool bDone = false;

	if (! bSupressStdIOBecauseWeAreAForkedChild )
	{
		// Calling ProcessConsoleInput can cost about a tenth of a millisecond.
		// We used to call it up to 1,000 times a second. Even calling it once
		// a frame is wasteful since the console hardly needs that level of
		// responsiveness, and calling it too frequently is a waste of CPU time
		// and power.
		static int s_nProcessCount;
		// Don't set this too high since the users keystrokes are not reflected
		// until this ProcessConsoleInput is called.
		const int nConsoleInputFrames = 5;
		++s_nProcessCount;
		if ( s_nProcessCount > nConsoleInputFrames )
		{
			s_nProcessCount = 0;
			ProcessConsoleInput();
		}
	}

	if ( !engine->RunFrame() )
	{
		bDone = true;
	}

	sys->UpdateStatus( 0  /* don't force */ );

	return bDone;
}

//-----------------------------------------------------------------------------
//
//  Server loop
//
//-----------------------------------------------------------------------------
void RunServer( bool bSupressStdIOBecauseWeAreAForkedChild )
{
	// run 2 engine frames first to get the engine to load its resources
	if ( !engine->RunFrame() )
	{
		return;
	}

	if ( !engine->RunFrame() )
	{
		return;
	}

	bool bDone = false;
	while ( ! bDone )
	{
		bDone = RunServerIteration( bSupressStdIOBecauseWeAreAForkedChild );
	}
}

//-----------------------------------------------------------------------------
//
// initialize the console
//
//-----------------------------------------------------------------------------
bool ConsoleStartup()
{
	return console.Init();
}


//-----------------------------------------------------------------------------
// Restores the default logging state after the systems shut down
//-----------------------------------------------------------------------------
static void ResetLoggingState()
{
	LoggingSystem_ResetCurrentLoggingState();
	LoggingSystem_RegisterLoggingListener( g_pDefaultLoggingListener );
}


//-----------------------------------------------------------------------------
// The dedicated server systems, in their init order. Connect and Init go forward
// through the list; Shutdown and Disconnect go backward.
//-----------------------------------------------------------------------------
static bool ConnectDedicatedSystems()
{
	if ( !g_pMaterialSystem->Connect() ) { Warning( "System (material system) failed to connect\n" ); return false; }
	if ( !g_pStudioRender->Connect() ) { Warning( "System (studio render) failed to connect\n" ); return false; }
	if ( !IPhysics::GetInstance().Connect() ) { Warning( "System (physics) failed to connect\n" ); return false; }
	if ( !g_pDataCache->Connect() ) { Warning( "System (data cache) failed to connect\n" ); return false; }
	if ( !g_pMDLCache->Connect() ) { Warning( "System (model cache) failed to connect\n" ); return false; }
	if ( !g_pSoundEmitterSystem->Connect() ) { Warning( "System (sound emitter) failed to connect\n" ); return false; }
	if ( !g_ScriptManager.Connect() ) { Warning( "System (script manager) failed to connect\n" ); return false; }
	if ( !g_DedicatedServerAPI.Connect() ) { Warning( "System (engine) failed to connect\n" ); return false; }
	return true;
}

static void DisconnectDedicatedSystems()
{
	g_DedicatedServerAPI.Disconnect();
	g_ScriptManager.Disconnect();
	g_pSoundEmitterSystem->Disconnect();
	g_pMDLCache->Disconnect();
	g_pDataCache->Disconnect();
	IPhysics::GetInstance().Disconnect();
	g_pStudioRender->Disconnect();
	g_pMaterialSystem->Disconnect();
}

// Shuts down the first nInitialized systems, in reverse order.
static void ShutdownDedicatedSystems( int nInitialized )
{
	if ( nInitialized > 7 ) g_DedicatedServerAPI.Shutdown();
	if ( nInitialized > 6 ) g_ScriptManager.Shutdown();
	if ( nInitialized > 5 ) g_pSoundEmitterSystem->Shutdown();
	if ( nInitialized > 4 ) g_pMDLCache->Shutdown();
	if ( nInitialized > 3 ) g_pDataCache->Shutdown();
	if ( nInitialized > 2 ) IPhysics::GetInstance().Shutdown();
	if ( nInitialized > 1 ) g_pStudioRender->Shutdown();
	if ( nInitialized > 0 ) g_pMaterialSystem->Shutdown();
}

// Returns true when all systems initialized. On a failure, the systems that
// initialized are shut down again.
static bool InitDedicatedSystems()
{
	int n = 0;
	const char *pFailed = nullptr;
	if ( g_pMaterialSystem->Init() != INIT_OK ) pFailed = "material system";
	else if ( ++n, g_pStudioRender->Init() != INIT_OK ) pFailed = "studio render";
	else if ( ++n, IPhysics::GetInstance().Init() != INIT_OK ) pFailed = "physics";
	else if ( ++n, g_pDataCache->Init() != INIT_OK ) pFailed = "data cache";
	else if ( ++n, g_pMDLCache->Init() != INIT_OK ) pFailed = "model cache";
	else if ( ++n, g_pSoundEmitterSystem->Init() != INIT_OK ) pFailed = "sound emitter";
	else if ( ++n, g_ScriptManager.Init() != INIT_OK ) pFailed = "script manager";
	else if ( ++n, g_DedicatedServerAPI.Init() != INIT_OK ) pFailed = "engine";

	if ( pFailed )
	{
		ShutdownDedicatedSystems( n );
		Warning( "System (%s) failed during stage INITIALIZATION\n", pFailed );
		return false;
	}
	return true;
}


//-----------------------------------------------------------------------------
// Work between Connect and Init: cvars, file system search paths, console window
//-----------------------------------------------------------------------------
static bool PreInitDedicated()
{
	ConVar_Register( 0 );

	CFSSetupInfo setupInfo;
	setupInfo.m_pDirectoryName = nullptr;
	setupInfo.m_bOnlyUseDirectoryName = false;
	if ( FileSystem_SetupEnvironment( setupInfo ) != FS_OK )
		return false;

	if ( FileSystem_SetBasePaths( g_pFullFileSystem ) != FS_OK )
		return false;

	// Needs to be done prior to init material system config
	CFSSearchPathsInit initInfo;

	initInfo.m_pFileSystem = g_pFullFileSystem;
	initInfo.m_pDirectoryName = CommandLine()->ParmValue( "-game", g_gameName );

	// Load gameinfo.txt and setup all the search paths, just like the tools do.
	FileSystem_LoadSearchPaths( initInfo );

	if ( !sys->CreateConsoleWindow() )
		return false;

	return true;
}

static int RunDedicated()
{
	if ( !ConsoleStartup() )
		return -1;

	// Set up mod information
	ModInfo_t info;
	info.m_pInstance = GetAppInstance();
	info.m_pBaseDirectory = UTIL_GetBaseDir();
	info.m_pInitialMod = CommandLine()->ParmValue( "-game", g_gameName );
	info.m_pInitialGame = CommandLine()->ParmValue( "-defaultgamedir", g_gameName );
	info.m_bTextMode = CommandLine()->CheckParm( "-textmode" ) ? true : false;

	if ( engine->ModInit( info ) )
	{
		engine->ModShutdown();
	} // if engine->ModInit

	return 0;
}

static void PostShutdownDedicated()
{
	Cvar_RemoveEngineHooks();
	sys->DestroyConsoleWindow();
	console.ShutDown();
	ConVar_Unregister();
}


//-----------------------------------------------------------------------------
// The startup sequence, the server run and the shutdown sequence.
// The cvar and file systems come first and go last; the server systems are in between.
//-----------------------------------------------------------------------------
static int RunDedicatedSystems()
{
	// Cvar and file system
	FileSystem_SetErrorMode( FS_ERRORMODE_NONE );

	if ( !g_pCVar->Connect() || !g_pFullFileSystem->Connect() )
	{
		ResetLoggingState();
		return -1;
	}
	Tier2_RegisterPrecachers();

	if ( g_pCVar->Init() != INIT_OK )
	{
		g_pFullFileSystem->Disconnect();
		g_pCVar->Disconnect();
		ResetLoggingState();
		return -1;
	}
	if ( g_pFullFileSystem->Init() != INIT_OK )
	{
		g_pCVar->Shutdown();
		g_pFullFileSystem->Disconnect();
		g_pCVar->Disconnect();
		ResetLoggingState();
		return -1;
	}

	// Server systems
	// Hook the debug output stuff (override the default spew func)
	LoggingSystem_PushLoggingState();
	LoggingSystem_SetLoggingResponsePolicy( &s_NonFatalLoggingResponsePolicy );
	LoggingSystem_RegisterLoggingListener( &s_DedicatedServerLoggingListener );

	// Install the engine's ConVar linkage rules before any other system connects
	Cvar_InstallEngineHooks( g_pCVar );

	int nRetVal = -1;
	if ( sys->LoadModules() && ConnectDedicatedSystems() )
	{
		if ( PreInitDedicated() && InitDedicatedSystems() )
		{
			nRetVal = RunDedicated();

			ShutdownDedicatedSystems( 8 );
			PostShutdownDedicated();
		}
		DisconnectDedicatedSystems();
	}
	ResetLoggingState();
	LoggingSystem_PopLoggingState();

	// Cvar and file system, in reverse order
	g_pFullFileSystem->Shutdown();
	g_pCVar->Shutdown();
	g_pFullFileSystem->Disconnect();
	g_pCVar->Disconnect();
	ResetLoggingState();

	return nRetVal;
}


//-----------------------------------------------------------------------------
// Gets the executable name
//-----------------------------------------------------------------------------
static bool GetExecutableName( char *out, int nMaxLen )
{
	V_strncpy( out, g_szEXEName, nMaxLen );
	return true;
}


//-----------------------------------------------------------------------------
// Purpose: Return the directory where this .exe is running from
// Output : char
//-----------------------------------------------------------------------------
void UTIL_ComputeBaseDir( char *pBaseDir, int nMaxLen )
{
	int j;
	char *pBuffer = nullptr;

	pBaseDir[ 0 ] = 0;

	if ( GetExecutableName( pBaseDir, nMaxLen ) )
	{
		pBuffer = std::strrchr( pBaseDir, CORRECT_PATH_SEPARATOR );
		if ( pBuffer && *pBuffer )
		{
			*(pBuffer+1) = '\0';
		}

		j = std::strlen( pBaseDir );
		if (j > 0)
		{
			if ( ( pBaseDir[ j-1 ] == '\\' ) || 
				 ( pBaseDir[ j-1 ] == '/' ) )
			{
				pBaseDir[ j-1 ] = 0;
			}
		}
	}

	char const *pOverrideDir = CommandLine()->CheckParm( "-basedir" );
	if ( pOverrideDir )
	{
		std::strcpy( pBaseDir, pOverrideDir );
	}

	V_strlower( pBaseDir );
	V_FixSlashes( pBaseDir );
}


static bool s_GameInfoSuggestFN( CFSSetupInfo const *pFsSetupInfo, char *pchPathBuffer, int nBufferLength, bool *pbBubbleDirectories )
{
	V_strncpy( pchPathBuffer, g_gameName, nBufferLength );
	return true;
}




//-----------------------------------------------------------------------------
//
// Main entry point for dedicated server, shared between win32 and linux
//
//-----------------------------------------------------------------------------

int DedicatedServerMain(int argc, char **argv)
{
	SetupFPUControlWord();

	std::strcpy(g_szEXEName, *argv);
	// Store off command line for argument searching
	BuildCmdLine(argc, argv);

	MathLib_Init( 2.2f, 2.2f, 0.0f, 2.0f );

	// Store off command line for argument searching
	CommandLine()->CreateCmdLine( GetCommandLine() );
	Plat_SetCommandLine( CommandLine()->GetCmdLine() );

	// Figure out the directory the executable is running from
	// and make that be the current working directory
	char pBasedir[ MAX_PATH ];
	UTIL_ComputeBaseDir( pBasedir, MAX_PATH );
	_chdir( pBasedir );

	// Rehook the command line.
	CommandLine()->CreateCmdLine( GetCommandLine() );

	if ( !InitInstance() )
		return -1;

	SetSuggestGameInfoDirFn( s_GameInfoSuggestFN );
	int nRet = RunDedicatedSystems();

	return nRet;
}
