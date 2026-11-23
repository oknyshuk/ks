// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) Valve Corporation

// main precompiled header for client files


#include <sys/unistd.h>
#include "modelloader.h"

import std;
import std.compat;
import ks.core.basetypes;
import ks.core.cmdline;
import ks.core.dbg;
import ks.core.memalloc;
import ks.core.perfstats;
import ks.core.platform;
import ks.core.scratcharena;
import ks.core.types;
import ks.core.wchartypes;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.ssemath;
import ks.math.vector;
import ks.platform;
import ks.tier1.bitbuf;
import ks.tier1.characterset;
import ks.tier1.convar;
import ks.tier1.cvar;
import ks.tier1.fmtstr;
import ks.tier1.iconvar;
import ks.tier1.icvar;
import ks.tier1.interfaces;
import ks.tier1.keyvalues;
import ks.tier1.netadr;
import ks.tier1.ns_address;
import ks.tier1.playerid;
import ks.tier1.string_ops;
import ks.tier1.strtools;
import ks.tier1.vector_ops;

#include "common.h"
#include "qlimits.h"
#include "iprediction.h"
#include "icliententitylist.h"

#include "sysexternal.h"
#include "cmd.h"
#include "protocol.h"
#include "render.h"


#include "screen.h"

#include "gl_shader.h"

#include "cdll_engine_int.h"
#include "client_class.h"
#include "client.h"
#include "cl_main.h"

#include "con_nprint.h"
#include "demo.h"
#include "host_state.h"
#include "host.h"
#include "filesystem.h"
#include "filesystem_engine.h"

#include "engineui.h"
#include "localize/ilocalize.h"
#include "enginestats.h"
#include "iprediction.h"
#include "cl_demo.h"
#include "cl_demoactionmanager.h"

#include "baseautocompletefilelist.h"
#include "demofile/demoformat.h"
#include "gl_matsysiface.h"
#include "materialsystem/imaterialsystemhardwareconfig.h"
#include "vengineserver_impl.h"
#include "console.h"
#include "dt_common_eng.h"
#include "gl_model_private.h"
#include "decal.h"
#include "icliententitylist.h"
#include "icliententity.h"
#include "materialsystem/materialsystem_config.h"
#include "con_nprint.h"
#include "host_cmd.h"
#include "matchmaking/imatchframework.h"
#include "GameEventManager.h"
#include "net_chan.h"
#include "hltvserver.h"

#include "sound.h"




static ConVar demo_recordcommands( "demo_recordcommands", "1", FCVAR_CHEAT, "Record commands typed at console into .dem files." );
static ConVar demo_quitafterplayback( "demo_quitafterplayback", "0", 
	0,
	"Quits game after demo playback." 
);
ConVar demo_debug( "demo_debug", "0", 0, "Demo debug info." );
static ConVar demo_interpolateview( "demo_interpolateview", "1", 0, "Do view interpolation during dem playback." );
static ConVar demo_pauseatservertick( "demo_pauseatservertick", "0", 0, "Pauses demo playback at server tick" );
static ConVar demo_enabledemos( "demo_enabledemos", true ? "1" : "0", 0, "Enable recording demos (must be set true before loading a map)" );
extern ConVar demo_strict_validation;

// singeltons:
static char g_pStatsFile[MAX_OSPATH] = {};
static bool s_bBenchframe = false;

static CDemoRecorder s_ClientDemoRecorder;
CDemoRecorder *g_pClientDemoRecorder = &s_ClientDemoRecorder;
CDemoRecorder *demorecorder = g_pClientDemoRecorder;

static CDemoPlayer s_ClientDemoPlayer;
CDemoPlayer *g_pClientDemoPlayer = &s_ClientDemoPlayer;
CDemoPlayer *const demoplayer = g_pClientDemoPlayer;

CDemoFile *CDemoPlayer::GetDemoStream()
{
	return m_pHltvSource ? m_pHltvSource->GetDemoStream() : &m_DemoFile;
}

extern INetworkStringTableContainer *networkStringTableContainerClient;
std::vector< RegisteredDemoCustomDataCallbackPair_t > g_RegisteredDemoCustomDataCallbacks;

// This is the number of units under which we are allowed to interpolate, otherwise pop.
// This fixes problems with in-level transitions.
static ConVar demo_interplimit( "demo_interplimit", "4000", 0, "How much origin velocity before it's considered to have 'teleported' causing interpolation to reset." );
static ConVar demo_avellimit( "demo_avellimit", "2000", 0, "Angular velocity limit before eyes considered snapped for demo playback." );

inline constexpr const char *DEMO_HEADER_FILE = "demoheader.tmp";

// Fast forward convars
static ConVar demo_fastforwardstartspeed( "demo_fastforwardstartspeed", "2", 0, "Go this fast when starting to hold FF button." );
static ConVar demo_fastforwardfinalspeed( "demo_fastforwardfinalspeed", "20", 0, "Go this fast when starting to hold FF button." );
static ConVar demo_fastforwardramptime( "demo_fastforwardramptime", "5", 0, "How many seconds it takes to get to full FF speed." );

// highlight convars
static ConVar demo_highlight_timebefore( "demo_highlight_timebefore", "6", 0, "How many seconds before highlight event to stop fast forwarding." );
static ConVar demo_highlight_timeafter( "demo_highlight_timeafter", "4", 0, "How many seconds after highlight event to start fast forwarding." );
static ConVar demo_highlight_fastforwardspeed( "demo_highlight_fastforwardspeed", "10", 0, "Speed to use when fast forwarding to highlights." );
static ConVar demo_highlight_skipthreshold( "demo_highlight_skipthreshold", "10", 0, "Number of seconds between previous highlight event and round start that will fast forward instead of skipping." );

float scr_demo_override_fov = 0.0f;

// Defined in engine
static ConVar cl_interpolate( "cl_interpolate", "1", FCVAR_RELEASE, "Enables or disables interpolation on listen servers or during demo playback" );

void SetPlaybackParametersLockFirstPersonAccountID( uint32 nAccountID );
void CL_ScanDemoDone( const char *pszMode );

//-----------------------------------------------------------------------------
// Purpose: Implements IDemo and handles demo file i/o
// Demos are more or less driven off of network traffic, but there are a few
//  other kinds of data items that are also included in the demo file:  specifically
//  commands that the client .dll itself issued to the engine are recorded, though they
//  probably were not the result of network traffic.
// At the start of a connection to a map/server, all of the signon, etc. network packets
//  are buffered.  This allows us to actually decide to start recording the demo at a later
//  time.  Once we actually issue the recording command, we don't actually start recording 
//  network traffic, but instead we ask the server for an "uncompressed" packet (otherwise
//  we wouldn't be able to deal with the incoming packets during playback because we'd be missing the
//  data to delta from ) and go into a waiting state.  Once an uncompressed packet is received, 
//  we unset the waiting state and start recording network packets from that point forward.
// Demo's record the elapsed time based on the current client clock minus the time the demo was started
// During playback, the elapsed time for playback ( based on the host_time, which is subject to the
//  host_frametime cvar ) is compared with the elapsed time on the message from the demo file.  
// If it's not quite time for the message yet, the demo input stream is rewound
// The demo system sits at the point where the client is checking to see if any network messages
//  have arrived from the server.  If the message isn't ready for processing, the demo system
//  just responds that there are no messages waiting and the client continues on
// Once a true network message with entity data is read from the demo stream, a couple of other
//  actions occur.  First, the timestamp in the demo file and the view origin/angles corresponding
//  to the message are cached off.  Then, we search ahead (into the future) to find out the next true network message
//  we are going to read from the demo file.  We store of it's elapsed time and view origin/angles
// Every frame that the client is rendering, even if there is no data from the demo system,
//  the engine asks the demo system to compute an interpolated origin and view angles.  This
//  is done by taking the current time on the host and figuring out how far that puts us between
//  the last read origin from the demo file and the time when we'll actually read out and use the next origin
// We use Quaternions to avoid gimbel lock on interpolating the view angles
// To make a movie recorded at a fixed frame rate you would simply set the host_framerate to the
//  desired playback fps ( e.g., 0.02 == 50 fps ), then issue the startmovie command, and then
//  play the demo.  The demo system will think that the engine is running at 50 fps and will pull
//  messages accordingly, even though movie recording kills the actually framerate.
// It will also render frames with render origin/angles interpolated in-between the previous and next origins
//  even if the recording framerate was not 50 fps or greater.  The interpolation provides a smooth visual playback 
//  of the demo information to the client without actually adding latency to the view position (because we are
//  looking into the future for the position, not buffering the past data ).
//-----------------------------------------------------------------------------

bool IsControlCommand( unsigned char cmd )
{
	return ( (cmd == dem_signon) || (cmd == dem_stop) ||
			 (cmd == dem_synctick) || (cmd == dem_datatables ) ||
			 (cmd == dem_stringtables) );
}


// Puts a flashing overlay on the screen during demo recording/playback
static ConVar cl_showdemooverlay( "cl_showdemooverlay", "0", 0, "How often to flash demo recording/playback overlay (0 - disable overlay, -1 - show always)" );

class DemoOverlay
{
public:
	DemoOverlay();
	~DemoOverlay();

public:
	void Tick();
	void DrawOverlay( float fSetting );

protected:
	float m_fLastTickTime;
	float m_fLastTickOverlay;
	enum Overlay { OVR_NONE = 0, OVR_REC = 1 << 1, OVR_PLAY = 1 << 2 };
	bool m_bTick;
	int m_maskDrawnOverlay;
} g_DemoOverlay;

DemoOverlay::DemoOverlay() :
	m_fLastTickTime( 0.f ), m_fLastTickOverlay( 0.f ), m_bTick( false ), m_maskDrawnOverlay( OVR_NONE )
{
}

DemoOverlay::~DemoOverlay()
{
}

void DemoOverlay::Tick()
{
	if ( !m_bTick )
	{
		m_bTick = true;

		float const fRealTime = Plat_FloatTime();
		if ( m_fLastTickTime != fRealTime )
		{
			m_fLastTickTime = fRealTime;

			float const fDelta = m_fLastTickTime - m_fLastTickOverlay;
			float const fSettingDelta = cl_showdemooverlay.GetFloat();

			if ( fSettingDelta <= 0.f ||
				fDelta >= fSettingDelta )
			{
				m_fLastTickOverlay = m_fLastTickTime;
				DrawOverlay( fSettingDelta );
			}
		}

		m_bTick = false;
	}
}

void DemoOverlay::DrawOverlay( float fSetting )
{
	int maskDrawnOverlay = OVR_NONE;

	if ( fSetting < 0.f )
	{
		// Keep drawing
		maskDrawnOverlay =
			( demorecorder->IsRecording() ? OVR_REC : 0 ) |
			( demoplayer->IsPlayingBack() ? OVR_PLAY : 0 );
	}
	else if ( fSetting == 0.f )
	{
		// None
		maskDrawnOverlay = OVR_NONE;
	}
	else
	{
		// Flash
		maskDrawnOverlay = ( !m_maskDrawnOverlay ) ? (
			( demorecorder->IsRecording() ? OVR_REC : 0 ) |
			( demoplayer->IsPlayingBack() ? OVR_PLAY : 0 )
			) : OVR_NONE;
	}

	int const idx = 1;

	if ( OVR_NONE == maskDrawnOverlay &&
		 OVR_NONE != m_maskDrawnOverlay )
	{
		con_nprint_s xprn;
		std::memset( &xprn, 0, sizeof( xprn ) );
		xprn.index = idx;
		xprn.time_to_live = -1;
		Con_NXPrintf( &xprn, "" );
	}
	
	if ( OVR_PLAY & maskDrawnOverlay )
	{
		con_nprint_s xprn;
		std::memset( &xprn, 0, sizeof( xprn ) );
		xprn.index = idx;
		xprn.color[0] = 0.f;
		xprn.color[1] = 1.f;
		xprn.color[2] = 0.f;
		xprn.fixed_width_font = true;
		xprn.time_to_live = ( fSetting > 0.f ) ? fSetting : 1.f;
		Con_NXPrintf( &xprn, "  PLAY   " );
	}
	
	if ( OVR_REC & maskDrawnOverlay )
	{
		con_nprint_s xprn;
		std::memset( &xprn, 0, sizeof( xprn ) );
		xprn.index = idx;
		xprn.color[0] = 1.f;
		xprn.color[1] = 0.f;
		xprn.color[2] = 0.f;
		xprn.fixed_width_font = true;
		xprn.time_to_live = ( fSetting > 0.f ) ? fSetting : 1.f;
		Con_NXPrintf( &xprn, "   REC   " );
	}

	m_maskDrawnOverlay = maskDrawnOverlay;
}
			

//-----------------------------------------------------------------------------
// Purpose: Mark whether we are waiting for the first uncompressed update packet
// Input  : waiting - 
//-----------------------------------------------------------------------------
void CDemoRecorder::SetSignonState(SIGNONSTATE state)
{
	if ( demoplayer->IsPlayingBack() )
		return;

	if ( !demo_enabledemos.GetBool() )
		return;

	if ( state == SIGNONSTATE_NEW )
	{
		if ( m_DemoFile.IsOpen() )
		{
			// we are already recording a demo file
			CloseDemoFile();

			// prepare for recording next demo
			m_nDemoNumber++; 
		}

		StartupDemoHeader();
	}
	else if ( state == SIGNONSTATE_SPAWN )
	{
		// close demo file header when this packet is finished
		m_bCloseDemoFile = true;
	}
	else if ( state == SIGNONSTATE_FULL )
	{
		if ( m_bRecording )
		{
			StartupDemoFile();
		}
	}
}

int CDemoRecorder::GetRecordingTick( void )
{
	if ( GetBaseLocalClient().m_nMaxClients > 1 )
	{
		return TIME_TO_TICKS( net_time ) - m_nStartTick;
	}
	else
	{
		return GetBaseLocalClient().GetClientTickCount() - m_nStartTick;
	}
}

void CDemoRecorder::ResyncDemoClock()
{
	if ( GetBaseLocalClient().m_nMaxClients > 1 )
	{
		m_nStartTick = TIME_TO_TICKS( net_time );
	}
	else
	{
		m_nStartTick = GetBaseLocalClient().GetClientTickCount();
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : info - 
//-----------------------------------------------------------------------------
void CDemoRecorder::GetClientCmdInfo( democmdinfo_t& cmdInfo )
{
	for ( int hh = 0; hh < host_state.max_splitscreen_players; ++hh )
	{
		ACTIVE_SPLITSCREEN_PLAYER_GUARD( hh );
		democmdinfo_t::Split_t &info = cmdInfo.u[ hh ];

		info.flags		= FDEMO_NORMAL;

	if( m_bResetInterpolation )
	{
		info.flags |= FDEMO_NOINTERP;
		m_bResetInterpolation = false;
	}

		g_pClientSidePrediction->GetViewOrigin( info.viewOrigin );
		info.viewAngles = GetLocalClient().viewangles;
		g_pClientSidePrediction->GetLocalViewAngles( info.localViewAngles );

		// Nothing by default
		info.viewOrigin2.Init();
		info.viewAngles2.Init();
		info.localViewAngles2.Init();
	}

	m_bResetInterpolation = false;
}

void CDemoRecorder::WriteSplitScreenPlayers()
{
	char		data[NET_MAX_PAYLOAD];
	bf_write	msg;

	msg.StartWriting( data, NET_MAX_PAYLOAD );
	msg.SetDebugName( "DemoFileWriteSplitScreenPlayers" );

	FOR_EACH_VALID_SPLITSCREEN_PLAYER( i )
	{
		if ( i == 0 )
			continue;

		CSVCMsg_SplitScreen_t ss;
		ss.type = ks::net::MSG_SPLITSCREEN_ADDUSER;
		ss.slot = i;
		ss.player_index = splitscreen->GetSplitScreenPlayerEntity( i );

		ss.WriteToBuffer( msg );
	}

	WriteMessages( msg );
}

void CDemoRecorder::WriteBSPDecals()
{
	decallist_t	*decalList = (decallist_t*)MemAlloc_Alloc( sizeof(decallist_t) * Draw_DecalMax() );
	
	int decalcount = DecalListCreate( decalList );

	char		data[NET_MAX_PAYLOAD];
	bf_write	msg;

	msg.StartWriting( data, NET_MAX_PAYLOAD );
	msg.SetDebugName( "DemoFileWriteBSPDecals" );

	for ( int i = 0; i < decalcount; i++ )
	{
		decallist_t *entry = &decalList[ i ];

		CSVCMsg_BSPDecal_t decal;

		bool found = false;

		IClientEntity *clientEntity = entitylist->GetClientEntity( entry->entityIndex );

		if ( !clientEntity )
			continue;

		
		const model_t * pModel = clientEntity->GetModel();

		decal.pos.mut().x = entry->position.x;
		decal.pos.mut().y = entry->position.y;
		decal.pos.mut().z = entry->position.z;
		decal.entity_index = entry->entityIndex;
		decal.decal_texture_index = Draw_DecalIndexFromName( entry->name, &found );
		decal.model_index = pModel ? GetBaseLocalClient().LookupModelIndex( modelloader->GetName( pModel ) ) : 0;
		decal.WriteToBuffer( msg );
	}

	WriteMessages( msg );
	
	g_pMemAlloc->Free( decalList );
}

void CDemoRecorder::RecordServerClasses( ServerClass *pClasses )
{

	if ( !m_DemoFile.IsOpen() )
		return;

	int buffSize = DEMO_RECORD_BUFFER_SIZE;
	// keep temp large allocations off of stack
	std::vector< std::byte > bigBuff( buffSize );
	char *pBigBuffer = reinterpret_cast< char * >( bigBuff.data() );

	bf_write buf( "CDemoRecorder::RecordServerClasses", pBigBuffer, buffSize );

	// Send SendTable info.
	DataTable_WriteSendTablesBuffer( pClasses, &buf );

	// Send class descriptions.
	DataTable_WriteClassInfosBuffer( pClasses, &buf );

	if ( buf.GetNumBitsLeft() <= 0 )
	{
		Sys_Error( "unable to record server classes\n" );
	}

	// Now write the buffer into the demo file
	m_DemoFile.WriteNetworkDataTables( &buf, GetRecordingTick() );
}

void CDemoRecorder::RecordStringTables()
{

	if ( !m_DemoFile.IsOpen() )
		return;

	int buffSize = DEMO_RECORD_BUFFER_SIZE;
	// keep temp large allocations off of stack
	std::vector< std::byte > bigBuff( buffSize );
	char *pBigBuffer = reinterpret_cast< char * >( bigBuff.data() );

	bf_write buf( pBigBuffer, buffSize );

	networkStringTableContainerClient->WriteStringTables( buf );

	if ( buf.GetNumBitsLeft() <= 0 )
	{
		Sys_Error( "unable to record server classes\n" );
	}

	// Now write the buffer into the demo file
	m_DemoFile.WriteStringTables( &buf, GetRecordingTick() );
}

void CDemoRecorder::RecordCustomData( int iCallbackIndex, const void *pData, size_t iDataLength )
{
	if ( !m_DemoFile.IsOpen() )
		return;

	m_DemoFile.WriteCustomData( iCallbackIndex, pData, iDataLength, GetRecordingTick() );
}


void CDemoRecorder::RecordUserInput( int cmdnumber )
{
	if ( !m_DemoFile.IsOpen() )
		return;

	char buffer[256];
	bf_write msg( "CDemo::WriteUserCmd", buffer, sizeof(buffer) );

	ASSERT_LOCAL_PLAYER_RESOLVABLE();
	int nSlot = GET_ACTIVE_SPLITSCREEN_SLOT();

	g_ClientDLL->EncodeUserCmdToBuffer( nSlot, msg, cmdnumber );

	m_DemoFile.WriteUserCmd( cmdnumber, buffer, msg.GetNumBytesWritten(), GetRecordingTick(), nSlot );
}

void CDemoRecorder::ResetDemoInterpolation( void )
{
	m_bResetInterpolation = true;
}


//-----------------------------------------------------------------------------
// Purpose: saves all cvars falgged with FVAR_DEMO to demo file
//-----------------------------------------------------------------------------
void CDemoRecorder::WriteDemoCvars()
{
	if ( !m_DemoFile.IsOpen() )
		return;

	ICvar::Iterator iter( g_pCVar );
	for ( iter.SetFirst() ; iter.IsValid() ; iter.Next() )
	{
		ConCommandBase *var = iter.Get();
		if ( var->IsCommand() )
			continue;

		const ConVar *cvar = ( const ConVar * )var;

		if ( !cvar->IsFlagSet( FCVAR_DEMO ) )
			continue;

		char cvarcmd[MAX_OSPATH];

		V_sprintf_safe( cvarcmd,"%s \"%s\"", cvar->GetName(), Host_CleanupConVarStringValue( cvar->GetString() ) );

		m_DemoFile.WriteConsoleCommand( cvarcmd, GetRecordingTick(), 0 );
	}
}



//-----------------------------------------------------------------------------
// Purpose: 
// Input  : *cmdname - 
//-----------------------------------------------------------------------------
void CDemoRecorder::RecordCommand( const char *cmdstring )
{
	if ( !IsRecording() )
		return;

	if ( !cmdstring || !cmdstring[0] )
		return;

	if ( !demo_recordcommands.GetInt() )
		return;

	ASSERT_LOCAL_PLAYER_RESOLVABLE();
	m_DemoFile.WriteConsoleCommand( cmdstring, GetRecordingTick(), GET_ACTIVE_SPLITSCREEN_SLOT() );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CDemoRecorder::StartupDemoHeader( void )
{
	CloseDemoFile();	// make sure it's closed

	// Note: this is replacing tmpfile()
	if ( !m_DemoFile.Open( DEMO_HEADER_FILE, false ) )
	{
		ConDMsg ("ERROR: couldn't open temporary header file.\n");
		return;
	}

	m_bIsDemoHeader = true;


	// setup writing data buffer
	m_MessageData.StartWriting( new unsigned char[NET_MAX_PAYLOAD], NET_MAX_PAYLOAD );
	m_MessageData.SetDebugName( "DemoHeaderWriteBuffer" );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CDemoRecorder::StartupDemoFile( void )
{
	ks::ScratchArena<> scratch;
	if ( !m_bRecording )
		return;

	// Already recording!!!
	if ( m_DemoFile.IsOpen() )
		return;

	if ( !demo_enabledemos.GetBool() )
	{
		Warning( "DEMO: cannot start recording a demo (set 'demo_enabledemos' to 1 and restart the map to enable demos)\n" );
		return;
	}

	char demoFileName[MAX_OSPATH];

	if ( m_nDemoNumber <= 1 )
	{
		V_sprintf_safe( demoFileName, "%s.dem", m_szDemoBaseName );
	}
	else
	{
		V_sprintf_safe( demoFileName, "%s_%i.dem", m_szDemoBaseName, m_nDemoNumber );
	}

	if ( !m_DemoFile.Open( demoFileName, false ) )
		return;

	// open demo header file containing sigondata
	FileHandle_t hDemoHeader = g_pFileSystem->OpenEx( DEMO_HEADER_FILE, "rb", 0 );
	if ( hDemoHeader == FILESYSTEM_INVALID_HANDLE )
	{
		ConMsg ("StartupDemoFile: couldn't open demo file header.\n");
		return;
	}


	// setup writing data buffer
	m_MessageData.StartWriting( new unsigned char[NET_MAX_PAYLOAD], NET_MAX_PAYLOAD );
	m_MessageData.SetDebugName( "DemoFileWriteBuffer" );

	// fill demo header info
	demoheader_t *dh = &m_DemoFile.m_DemoHeader;
	V_memset(dh, 0, sizeof(demoheader_t));

	dh->demoprotocol = DEMO_PROTOCOL;
	dh->networkprotocol = GetHostVersion();
	V_strcpy_safe(dh->demofilestamp, DEMO_HEADER_ID );

	V_FileBase( modelloader->GetName( host_state.worldmodel ), dh->mapname, sizeof( dh->mapname ) );

	char szGameDir[MAX_OSPATH];
	V_strcpy_safe(szGameDir, com_gamedir );
	V_FileBase( szGameDir, dh->gamedirectory, sizeof( dh->gamedirectory ) );

	V_strcpy_safe( dh->servername, GetBaseLocalClient().m_Remote.Get( 0 ).m_szRetryAddress.c_str() );
	V_strcpy_safe( dh->clientname, cl_name.GetString() );

	
	// goto end	of demo header 
	g_pFileSystem->Seek(hDemoHeader, 0, FILESYSTEM_SEEK_TAIL);
	// get size	signon data size
	dh->signonlength = g_pFileSystem->Tell(hDemoHeader);
	// go back to start
	g_pFileSystem->Seek(hDemoHeader, 0, FILESYSTEM_SEEK_HEAD);
	
	// write demo file header info
	m_DemoFile.WriteDemoHeader();
	
	// copy signon data from header file to demo file
	m_DemoFile.WriteFileBytes( hDemoHeader, dh->signonlength );

	// close but keep header file, we might need it for a second record
	g_pFileSystem->Close( hDemoHeader );
	
	m_nFrameCount = 0;
	m_bIsDemoHeader = false;
		
	ResyncDemoClock(); // reset demo clock
		
	// tell client to sync demo clock too 
	m_DemoFile.WriteCmdHeader( dem_synctick, 0, 0 );

	//write out the custom data callback table if we have any entries
	int iCustomDataCallbacks = std::ssize( g_RegisteredDemoCustomDataCallbacks );
	if( iCustomDataCallbacks != 0 )
	{
		size_t iCombinedStringLength = 0;
		for( int i = 0; i != iCustomDataCallbacks; ++i )
		{
			iCombinedStringLength += V_strlen( STRING( g_RegisteredDemoCustomDataCallbacks[i].szSaveID ) ) + 1;
		}

		size_t iTotalDataSize = iCombinedStringLength + sizeof( int );
		uint8 *pWriteBuffer = (uint8 *)scratch.AllocBytes( iTotalDataSize );
		uint8 *pWrite = pWriteBuffer;

		iCustomDataCallbacks = ( iCustomDataCallbacks );
		*(int *)pWrite = iCustomDataCallbacks;
		pWrite += sizeof( int );
		for( int i = 0; i != iCustomDataCallbacks; ++i )
		{
			size_t iStringLength = V_strlen( STRING( g_RegisteredDemoCustomDataCallbacks[i].szSaveID ) ) + 1;
			std::memcpy( pWrite, STRING( g_RegisteredDemoCustomDataCallbacks[i].szSaveID ), iStringLength );
			pWrite += iStringLength;
		}

		contract_assert( pWrite == (pWriteBuffer + iTotalDataSize) );

		m_DemoFile.WriteCustomData( -1, pWriteBuffer, iTotalDataSize, 0 );
	}
	
	RecordStringTables();

	// Demo playback should read this as an incoming message.
	WriteDemoCvars(); // save all cvars marked with FCVAR_DEMO

	WriteBSPDecals();

	// Dump all accumulated avatar data messages into the starting portion of the demo file
	for ( auto &[accountid, pData] : GetBaseLocalClient().m_mapPlayerAvatarData )
	{
		CNETMsg_PlayerAvatarData_t &msgPlayerAvatarData = *pData;

		byte		buffer[ NET_MAX_PAYLOAD ];
		bf_write	bfWrite( "CDemoRecorder::NETMsg_PlayerAvatarData", buffer, sizeof( buffer ) );
		msgPlayerAvatarData.WriteToBuffer( bfWrite );

		WriteMessages( bfWrite );
	}

	g_ClientDLL->HudReset();

	if ( splitscreen->GetNumSplitScreenPlayers() > 1 )
	{
		WriteSplitScreenPlayers();
	}

	//  tell server that we started recording a demo
	GetBaseLocalClient().SendStringCmd( "demorestart" );

	ConMsg ("Recording to %s...\n", demoFileName);
}

CDemoRecorder::CDemoRecorder()
{
}

CDemoRecorder::~CDemoRecorder()
{
	CloseDemoFile();	
}

CDemoFile *CDemoRecorder::GetDemoFile()
{
	return &m_DemoFile;
}

void CDemoRecorder::ResumeRecording()
{

}

void CDemoRecorder::PauseRecording()
{

}


void CDemoRecorder::CloseDemoFile()
{
	if ( m_DemoFile.IsOpen())
	{
		if ( !m_bIsDemoHeader )
		{
			// Demo playback should read this as an incoming message.
			m_DemoFile.WriteCmdHeader( dem_stop, GetRecordingTick(), 0 );

			// update demo header infos
			m_DemoFile.m_DemoHeader.playback_ticks	= GetRecordingTick();
			m_DemoFile.m_DemoHeader.playback_time	= host_state.interval_per_tick * GetRecordingTick();
			m_DemoFile.m_DemoHeader.playback_frames = m_nFrameCount;

			// go back to header and write demoHeader with correct time and #frame again
			m_DemoFile.WriteDemoHeader();

			ConMsg ("Completed demo, recording time %.1f, game frames %i.\n", 
				m_DemoFile.m_DemoHeader.playback_time, m_DemoFile.m_DemoHeader.playback_frames );
		}

		if ( demo_debug.GetInt() )
		{
			ConMsg ("Closed demo file, %i bytes.\n", m_DemoFile.GetSize() );
		}

		m_DemoFile.Close();
	}

	m_bCloseDemoFile = false;
	m_bIsDemoHeader = false;

	// clear writing data buffer
	if ( m_MessageData.GetBasePointer() )
	{
		delete [] m_MessageData.GetBasePointer();
		m_MessageData.StartWriting( nullptr, 0 );
	}
}

void CDemoRecorder::RecordMessages(bf_read &data, int bits)
{
	if ( m_MessageData.GetBasePointer() && (bits>0) )
	{
		// One netchannel packet can carry more than a demo packet holds: split it.
		if ( bits + 8 > m_MessageData.GetNumBitsLeft() )
		{
			WriteMessages( m_MessageData );
			m_MessageData.Reset();
		}
		if ( bits + 8 > m_MessageData.GetNumBitsLeft() )
		{
			Warning( "CDemoRecorder::RecordMessages: %d bits don't fit a demo packet, skipped\n", bits );
			return;
		}

		m_MessageData.WriteBitsFromBuffer( &data, bits );
	}
}

void CDemoRecorder::RecordPacket()
{
	WriteMessages( m_MessageData );

	m_MessageData.Reset(); // clear message buffer
	
	if ( m_bCloseDemoFile )
	{
		CloseDemoFile();
	}
}

void CDemoRecorder::WriteMessages( bf_write &message )
{
	if ( !m_DemoFile.IsOpen() )
		return;

	int len = message.GetNumBytesWritten();

	if (len <= 0)
		return;

	// fill last bits in last byte with NOP if necessary
	int nRemainingBits = message.GetNumBitsWritten() % 8;
	if ( nRemainingBits > 0 &&  nRemainingBits <= (8-NETMSG_TYPE_BITS) )
	{
		CNETMsg_NOP_t nop;
		nop.WriteToBuffer( message );
	}

	contract_assert( len < NET_MAX_MESSAGE );

	// if signondata read as fast as possible, no rewind
	// and wait for packet time
	unsigned char cmd = m_bIsDemoHeader ? dem_signon : dem_packet;

	if ( cmd == dem_packet )
	{
		m_nFrameCount++;
	}

	// write command & time
	m_DemoFile.WriteCmdHeader( cmd, GetRecordingTick(), 0 ); 
	
	democmdinfo_t info;
	// Snag current info
	GetClientCmdInfo( info );
		
	// Store it
	m_DemoFile.WriteCmdInfo( info );
		
	// write network channel sequencing infos
	int nOutSequenceNr, nInSequenceNr, nOutSequenceNrAck;
	GetBaseLocalClient().m_NetChannel->GetSequenceData( nOutSequenceNr, nInSequenceNr, nOutSequenceNrAck );
	m_DemoFile.WriteSequenceInfo( nInSequenceNr, nOutSequenceNrAck );
	
	// Output the messge buffer.
	m_DemoFile.WriteRawData( (char*) message.GetBasePointer(), len );

	if ( demo_debug.GetInt() >= 1 )
	{
		Msg( "Writing demo message %i bytes at file pos %i\n", len, m_DemoFile.GetCurPos( false ) );
	}
}

//-----------------------------------------------------------------------------
// Purpose: stop recording a demo
//-----------------------------------------------------------------------------
void CDemoRecorder::StopRecording( const CGameInfo *pGameInfo )
{
	if ( !IsRecording() )
	{
		return;
	}

	if ( m_MessageData.GetBasePointer() )
	{
		delete[] m_MessageData.GetBasePointer();
		m_MessageData.StartWriting( nullptr, 0);
	}

	CloseDemoFile();
	
	m_bRecording = false;
	m_nDemoNumber = 0;

	g_DemoOverlay.Tick();
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : *name - 
//			track - 
//-----------------------------------------------------------------------------
void CDemoRecorder::StartRecording( const char *name, bool bContinuously )
{
	V_strcpy_safe( m_szDemoBaseName, name );
	
	m_bRecording		 = true;
	m_nDemoNumber		 = 1;
	m_bResetInterpolation = false;


	g_DemoOverlay.Tick();

	// request a full game update from server 
	GetBaseLocalClient().ForceFullUpdate( "recording demo" );
}

//-----------------------------------------------------------------------------
// Purpose: 
// Output : Returns true on success, false on failure.
//-----------------------------------------------------------------------------
bool CDemoRecorder::IsRecording( void )
{
	g_DemoOverlay.Tick();

	return m_bRecording;
}



//
// Demo highlight helpers
//

struct DemoUserInfo_t
{
	DemoUserInfo_t()
		: userID( -1 )
		, name( nullptr )
	{
	}
	int userID;
	char *name;
	CPlayerId playerUID;
};

std::vector< DemoUserInfo_t > s_demoUserInfo;

void Callback_DemoScanUserInfoChanged( void *object, INetworkStringTable *stringTable, int stringNumber, const char *newString, const void *newData )
{
	// stringnumber == player slot

	player_info_t *player = (player_info_t*)newData;

	if ( !player )
	{
		if ( std::ssize( s_demoUserInfo ) > stringNumber )
		{
			// clear out the entry in our user info array
			s_demoUserInfo[ stringNumber ].userID = -1;
			s_demoUserInfo[ stringNumber ].name = nullptr;
			s_demoUserInfo[ stringNumber ].playerUID.SetFromUint64( 0 );
		}
		return; // player left the game
	}

	if ( std::ssize( s_demoUserInfo ) <= stringNumber )
	{
		s_demoUserInfo.resize( stringNumber + 1 );
	}

	DemoUserInfo_t &entry = s_demoUserInfo[ stringNumber ];

	entry.userID = player->userID;
	entry.name = player->name;
	entry.playerUID.SetFromUint64( player->xuid );
}

void GetExtraDeathEventInfo( KeyValues *pKeys )
{
	int nAttackerID = pKeys->GetInt( "attacker" );
	int nVictimID = pKeys->GetInt( "userid" );
	int nAssisterID = pKeys->GetInt( "assister" );

	for ( const auto &userInfo : s_demoUserInfo )
	{
		if ( nAttackerID == userInfo.userID )
		{
			pKeys->SetString( "attacker_name", userInfo.name );
			pKeys->SetUint64( "attacker_xuid", userInfo.playerUID.ConvertToUint64() );
		}
		else if ( nVictimID == userInfo.userID )
		{
			pKeys->SetString( "victim_name", userInfo.name );
			pKeys->SetUint64( "victim_xuid", userInfo.playerUID.ConvertToUint64() );
		}
		else if ( nAssisterID == userInfo.userID )
		{
			pKeys->SetString( "assister_name", userInfo.name );
			pKeys->SetUint64( "assister_xuid", userInfo.playerUID.ConvertToUint64() );
		}
	}
}

void GetExtraEventInfo( KeyValues *pKeys )
{
	int nUserID = pKeys->GetInt( "userid" );
	for ( const auto &userInfo : s_demoUserInfo )
	{
		if ( nUserID == userInfo.userID )
		{
			pKeys->SetString( "player_name", userInfo.name );
			pKeys->SetUint64( "player_xuid", userInfo.playerUID.ConvertToUint64() );
		}
	}
}

static int s_nMaxViewers = 0;
static int s_nMaxExternalTotal = 0;
static int s_nMaxExternalLinked = 0;
static int s_nMaxCombinedViewers = 0;

void GetEventInfoForScan( const char *pszMode, KeyValues *pKeys )
{
	if ( V_strcasecmp( pszMode, "hltv_status" ) == 0 )
	{
		int nClients = pKeys->GetInt( "clients", -1 );
		int nProxies = pKeys->GetInt( "proxies", -1 );
		int nExternalTotal = pKeys->GetInt( "externaltotal", -1 );
		int nExternalLinked = pKeys->GetInt( "externallinked", -1 );

		Msg( " GOTV Viewers: %d  External Viewers: %d  Linked: %d Combined Viewers: %d \n", nClients - nProxies, nExternalTotal, nExternalLinked, ( nClients - nProxies ) + nExternalTotal );

		if ( ( nClients - nProxies ) > s_nMaxViewers )
		{
			s_nMaxViewers = nClients - nProxies;
		}
		if ( nExternalTotal > s_nMaxExternalTotal )
		{
			s_nMaxExternalTotal = nExternalTotal;
		}
		if ( nExternalLinked > s_nMaxExternalLinked )
		{
			s_nMaxExternalLinked = nExternalLinked;
		}
		if ( ( ( nClients - nProxies ) + nExternalTotal ) > s_nMaxCombinedViewers )
		{
			s_nMaxCombinedViewers = ( nClients - nProxies ) + nExternalTotal;
		}
	}
}


bool CheckKeyXuid( const CPlayerId &playerUID, KeyValues *pKeys, const char* pKeyWithXuid )
{
	CPlayerId playerPlayerID( pKeys->GetUint64( pKeyWithXuid ) );
	if ( playerUID.GetAccountID() == playerPlayerID.GetAccountID() )
	{
		return true;
	}

	return false;
}

int GetPlayerIndex( const CPlayerId &playerUID )
{
	for ( int i = 0; i < std::ssize( s_demoUserInfo ); i++ )
	{
		if ( s_demoUserInfo[ i ].playerUID.GetAccountID() == playerUID.GetAccountID() )
		{
			return i + 1;
		}
	}

	return -1;
}


//-----------------------------------------------------------------------------
// Purpose: Called when a demo file runs out, or the user starts a game
// Output : void CDemo::StopPlayback
//-----------------------------------------------------------------------------
void CDemoPlayer::StopPlayback( void )
{
	if ( m_pHltvSource )
		return;

	if ( !IsPlayingBack() )
		return;

	demoaction->StopPlaying();

	m_DemoFile.Close();
	m_bPlayingBack = false;
	m_bPlaybackPaused = false;
	m_flAutoResumeTime = 0.0f;

	if ( m_bTimeDemo )
	{
		g_EngineStats.EndRun();

		if ( !s_bBenchframe )
		{
			WriteTimeDemoResults();
		}
		else
		{
			mat_norendering.SetValue( 0 );
		}

		m_bTimeDemo = false;
	}
	else
	{
		int framecount = host_framecount - m_nTimeDemoStartFrame;
		float demotime = Plat_FloatTime() - m_flTimeDemoStartTime;

		if ( demotime > 0.0f )
		{
			DevMsg( "Demo playback finished ( %.1f seconds, %i render frames, %.2f fps).\n", demotime, framecount, framecount/demotime);
		}

	}
	
	m_flPlaybackRateModifier = 1.0f;

	delete[] m_DemoPacket.data;
	m_DemoPacket.data = nullptr;

	scr_demo_override_fov = 0.0f;

	if ( demo_quitafterplayback.GetBool() )
	{
		Cbuf_AddText( Cbuf_GetCurrentPlayer(), "quit\n" );
	}

	g_ClientDLL->OnDemoPlaybackStop();

	for ( const auto &importantTick : m_ImportantTicks )
	{
		if ( importantTick.pKeys )
		{
			importantTick.pKeys->deleteThis();
		}
	}
	m_ImportantTicks.clear();
	m_ImportantGameEvents.clear();
	m_highlights.clear();
	m_nCurrentHighlight = -1;
	m_highlightPlayerID.SetFromUint64( 0 );
	m_nHighlightPlayerIndex = -1;
	m_bScanMode = false;
	m_szScanMode[0] = 0;
}





#define SKIP_TO_TICK_FLAG	uint32( uint32( 0x88 ) << 24 )

bool CDemoPlayer::IsSkipping( void )const
{
	if ( m_pHltvSource )
		return false;

	return m_bPlayingBack && ( ( m_nSkipToTick != -1 ) || g_ClientDLL->ShouldSkipEvidencePlayback( m_pPlaybackParameters ) );
}

int CDemoPlayer::GetTotalTicks(void)
{
	return m_DemoFile.m_DemoHeader.playback_ticks; // == m_DemoFile.GetTotalTicks();		
}

void CDemoPlayer::SetPacketReadSuspended( bool bSuspendPacketReading )
{
	if ( m_pHltvSource )
		return;

	if ( m_bPacketReadSuspended == bSuspendPacketReading )
		return; // same state

	m_bPacketReadSuspended = bSuspendPacketReading;
	if ( !m_bPacketReadSuspended )
		ResyncDemoClock(); // Make sure we resync demo clock when we resume packet reading
}

void CDemoPlayer::SkipToTick( int tick, bool bRelative, bool bPause )
{
	if ( m_pHltvSource )
		return;

	if ( m_bPacketReadSuspended )
		return; // demo ticks and host ticks aren't resync'd when packet read is suspended

	if ( bRelative )
	{
		tick = GetPlaybackTick() + tick;
	}

	if ( tick < 0 )
		return;

	if ( tick < GetPlaybackTick() )
	{
		if ( m_pPlaybackParameters && m_pPlaybackParameters->m_bAnonymousPlayerIdentity )
		{
			Msg( "Going backwards not available in Overwatch!\n" );
			return;
		}
		RestartPlayback();

	}

	if ( tick != GetPlaybackTick() )
	{
		m_nSkipToTick = tick;
	}

	if ( bPause || m_bPlaybackPaused )
	{
		int nTicksPerFrame = m_DemoFile.GetTicksPerFrame( );
		m_nTickToPauseOn = tick + nTicksPerFrame;
		m_bSavedInterpolateState = cl_interpolate.GetBool();
		cl_interpolate.SetValue( 0 );
		ResumePlayback();
	}
}

void CDemoPlayer::SkipToImportantTick( const DemoImportantTick_t *pTick )
{
	if ( m_pHltvSource )
		return;

	if ( m_bPacketReadSuspended )
		return; // demo ticks and host ticks aren't resync'd when packet read is suspended

	int nStartTick = GetPlaybackTick();
	int nTargetTick = pTick->nPreviousTick;

	int nTicksBeforeEvent = m_ImportantGameEvents[ pTick->nImportanGameEventIndex ].flSeekTimeBefore / host_state.interval_per_tick;
	if ( nTicksBeforeEvent > 0 )
	{
		int nTargetTick = pTick->nTick - nTicksBeforeEvent;

		// handle case where desired next tick is close to where we already are and going to 'ticks before event' would cause us to seek backwards.
		// instead we won't skip at all
		if ( pTick->nTick >= nStartTick && nTargetTick < nStartTick )
		{
			nTargetTick = nStartTick;
		}

		if ( nTargetTick < 0 )
		{
			nTargetTick = 0;
		}
	}

	if ( nTargetTick < nStartTick )
	{
		if ( m_pPlaybackParameters && m_pPlaybackParameters->m_bAnonymousPlayerIdentity )
		{
			Msg( "Going backwards not available in Overwatch!\n" );
			return;
		}
		RestartPlayback();
	}

	if ( nTargetTick != nStartTick )
	{
		m_nSkipToTick = nTargetTick;
	}

	if ( m_bPlaybackPaused )
	{
		// this code sets things up so that we will pause once we reach the tick.
		int nTicksPerFrame = m_DemoFile.GetTicksPerFrame();
		m_nTickToPauseOn = pTick->nTick + nTicksPerFrame;
		// turn interpolation off for the time between seeking and playing until pause state
		m_bSavedInterpolateState = cl_interpolate.GetBool();
		cl_interpolate.SetValue( 0 );
		ResumePlayback();
	}
}

//-----------------------------------------------------------------------------
// Purpose: Read in next demo message and send to local client over network channel, if it's time.
// Output : bool 
//-----------------------------------------------------------------------------
bool CDemoPlayer::ParseAheadForInterval( int curtick, int intervalticks )
{
	int			tick = 0;
	int			dummy;
	byte		cmd = dem_stop;

	democmdinfo_t	nextinfo;

	long		starting_position = m_DemoFile.GetCurPos( true );

	// remove all entrys older than 32 ticks
	while ( !m_DestCmdInfo.empty() )
	{
		DemoCommandQueue& entry = m_DestCmdInfo[ 0 ];

		if ( entry.tick >= (curtick - 32)  )
			break;

		if ( entry.filepos >= starting_position )
			break;

		 m_DestCmdInfo.erase( m_DestCmdInfo.begin() + 0 );
	}

	if ( m_bTimeDemo ) 
		return false;

	while ( true )
	{
		// skip forward to the next dem_packet or dem_signon
		bool swallowmessages = true;
		do
		{
			int nPlayerSlot = 0;
			m_DemoFile.ReadCmdHeader( cmd, tick, nPlayerSlot );

			// COMMAND HANDLERS
			switch ( cmd )
			{
			case dem_synctick:
			case dem_stop:
				{
					m_DemoFile.SeekTo( starting_position, true );
					return false;
				}
				break;
			case dem_consolecmd:
				{
					ACTIVE_SPLITSCREEN_PLAYER_GUARD( nPlayerSlot );
					m_DemoFile.ReadConsoleCommand();
				}
				break;
			case dem_datatables:
				{
					m_DemoFile.ReadNetworkDataTables( nullptr );
				}
				break;
			case dem_usercmd:
				{
					ACTIVE_SPLITSCREEN_PLAYER_GUARD( nPlayerSlot );
					m_DemoFile.ReadUserCmd( nullptr, dummy );
				}
				break;
			case dem_customdata:
				{
					m_DemoFile.ReadCustomData( nullptr, nullptr );
				}
				break;			
			case dem_stringtables:
				{
					m_DemoFile.ReadStringTables( nullptr );
				}
				break;
			default:
				{
					swallowmessages = false;
				}
				break;
			}
		}
		while ( swallowmessages );

		int curpos = m_DemoFile.GetCurPos( true );

		// we read now a dem_packet
		m_DemoFile.ReadCmdInfo( nextinfo );
		m_DemoFile.ReadSequenceInfo( dummy, dummy ); 
		m_DemoFile.ReadRawData( nullptr, 0 );

		DemoCommandQueue entry;
		entry.info = nextinfo;
		entry.tick = tick;
		entry.filepos = curpos;

		int i = 0;
		int c =  std::ssize( m_DestCmdInfo );
		for ( ; i < c; ++i )
		{
			if (  m_DestCmdInfo[ i ].filepos == entry.filepos )
				break; // cmdinfo is already in list
		}

		if ( i >= c )
		{
			// add cmdinfo to list
			if ( c > 0 )
			{
				if (  m_DestCmdInfo[ c - 1 ].tick > tick )
				{
					 m_DestCmdInfo.clear();
				}
			}

			m_DestCmdInfo.push_back( entry );
		}

		if ( ( tick - curtick ) > intervalticks )
			break;
	}

	m_DemoFile.SeekTo( starting_position, true );

	return true;
}

//-----------------------------------------------------------------------------
// Purpose: Read in next demo message and send to local client over network channel, if it's time.
// Output : bool 
//-----------------------------------------------------------------------------
netpacket_t *CDemoPlayer::ReadPacket( void )
{
	if ( m_pHltvSource )
		return nullptr;

	int			tick = 0;
	byte		cmd = dem_signon;
	long		curpos = 0;

	if ( ! m_DemoFile.IsOpen() )
	{
		m_bPlayingBack = false;
		Host_EndGame( true, "Tried to read a demo message with no demo file\n" );
		return nullptr;
	}

	// If game is still shutting down, then don't read any demo messages from file quite yet
	if ( HostState_IsGameShuttingDown() )
	{
		return nullptr;
	}

	contract_assert( IsPlayingBack() );

	if ( m_nTimeDemoCurrentFrame >= 0 )
	{
		// don't scan when doing overwatch
		if ( !m_pPlaybackParameters || !m_pPlaybackParameters->m_bAnonymousPlayerIdentity )
		{	
			GetImportantGameEventIDs();
			ScanForImportantTicks();
			if ( m_bScanMode && std::ssize( m_ImportantTicks ) > 0 )
			{
				CL_ScanDemoDone( m_szScanMode );
				return nullptr;
			}
			if ( m_bDoHighlightScan )
			{
				BuildHighlightList();
			}
		}
	}

	// External editor has paused playback
	if ( CheckPausedPlayback() )
		return nullptr;

	// handle highlights
	if ( m_nCurrentHighlight != -1 && !IsSkipping() )
	{
		int nCurrentTick = GetPlaybackTick();

		if ( nCurrentTick >= m_highlights[ m_nCurrentHighlight ].nPlayToTick )
		{
			m_nCurrentHighlight++;
			if ( m_nCurrentHighlight >= std::ssize( m_highlights ) )
			{
				m_nCurrentHighlight = -1;
				SetPlaybackTimeScale( 1.0f );
				g_ClientDLL->ShowHighlightSkippingMessage( false );
				m_pPlaybackParameters = nullptr;
				return nullptr;
			}
		}

		const DemoHighlightEntry_t &highlight = m_highlights[ m_nCurrentHighlight ];

		SetPlaybackParametersLockFirstPersonAccountID( highlight.unAccountID );
		
		// deal with skipping and fast forwarding
		if ( highlight.nSeekToTick != -1 && nCurrentTick < highlight.nSeekToTick )
		{
			g_ClientDLL->ShowHighlightSkippingMessage( true, nCurrentTick, highlight.nSeekToTick, highlight.nPlayToTick );
			m_nSkipToTick = highlight.nSeekToTick;
		}
		else
		{
			if ( nCurrentTick < highlight.nFastForwardToTick )
			{
				g_ClientDLL->ShowHighlightSkippingMessage( true, nCurrentTick, highlight.nSeekToTick, highlight.nPlayToTick );
				SetPlaybackTimeScale( demo_highlight_fastforwardspeed.GetFloat() );
			}
			else
			{
				SetPlaybackTimeScale( 1.0f );
				g_ClientDLL->ShowHighlightSkippingMessage( false, nCurrentTick, highlight.nSeekToTick, highlight.nPlayToTick );
			}
		}
	}

	bool bStopReading = false;
	
	while ( !bStopReading )
	{
		curpos = m_DemoFile.GetCurPos( true );

		int nPlayerSlot = 0;
		m_DemoFile.ReadCmdHeader( cmd, tick, nPlayerSlot );

		m_nPacketTick = tick;

		if ( m_nTickToPauseOn != -1 && tick >= m_nTickToPauseOn )
		{
			m_nTickToPauseOn = -1;
			PausePlayback( -1 );
			cl_interpolate.SetValue( m_bSavedInterpolateState ? 1 : 0 );
		}

		if ( m_nCurrentHighlight != -1 && IsSkipping() )
		{
			if ( m_highlights[ m_nCurrentHighlight ].nSeekToTick != -1 && tick >= m_highlights[ m_nCurrentHighlight ].nSeekToTick )
			{
				m_nSkipToTick = -1;
			}
		}

		// always read control commands 
		if ( !IsControlCommand( cmd ) )
		{
			int playbacktick = GetPlaybackTick();

			if ( !m_bTimeDemo )
			{
				// Time demo ignores clocks and tries to synchronize frames to what was recorded
				//  I.e., while frame is the same, read messages, otherwise, skip out.
				// If we're still signing on, then just parse messages until fully connected no matter what
				if ( GetBaseLocalClient().IsActive() &&
					(tick > playbacktick) && !IsSkipping() )
				{
					// is not time yet
					bStopReading = true;
				}
			}
			else
			{
				if ( m_nTimeDemoCurrentFrame == host_framecount )
				{
					if ( !IsSkipping() )
					{
						// If we are playing back a timedemo, and we've already passed on a 
						//  frame update for this host_frame tag, then we'll just skip this mess
						bStopReading = true;
					}
				}
			}

			if ( bStopReading )
			{
				demoaction->Update( false, playbacktick, TICKS_TO_TIME( playbacktick )  );
				m_DemoFile.SeekTo( curpos, true ); // go back to start of current demo command
				return nullptr;   // Not time yet, dont return packet data.
			}
		}

		// COMMAND HANDLERS
		switch ( cmd )
		{
		case dem_synctick:
			{
				if ( demo_debug.GetBool() )
				{
					Msg( "%d dem_synctick\n", tick );
				}

				ResyncDemoClock();
				m_nRestartFilePos = m_DemoFile.GetCurPos( true );

				// Once demo clock got resync-ed we can go ahead and
				// perform skipping logic normally
				if ( ( m_nSkipToTick != -1 ) &&
					 ( ( m_nSkipToTick & SKIP_TO_TICK_FLAG ) == SKIP_TO_TICK_FLAG ) )
				{
					m_nSkipToTick &= ~SKIP_TO_TICK_FLAG;
				}
			}
			break;
		case dem_stop:
			{
				if ( demo_debug.GetBool() )
				{
					Msg( "%d dem_stop\n", tick );
				}

				if ( g_pMatchFramework )
				{
					g_pMatchFramework->GetEventsSubscription()->BroadcastEvent( new KeyValues( "OnDemoFileEndReached" ) );
				}

				FOR_EACH_VALID_SPLITSCREEN_PLAYER( hh )
				{
					ACTIVE_SPLITSCREEN_PLAYER_GUARD( hh );
					GetBaseLocalClient().Disconnect(true);
				}
				return nullptr;
			}
			break;
		case dem_consolecmd:
			{
				ACTIVE_SPLITSCREEN_PLAYER_GUARD( nPlayerSlot );
				const char * command = m_DemoFile.ReadConsoleCommand();

				if ( demo_debug.GetBool() )
				{
					Msg( "%d dem_consolecmd [%s]\n", tick, command );
				}

				Cbuf_AddText( Cbuf_GetCurrentPlayer(), command, kCommandSrcDemoFile );
				Cbuf_Execute();
			}
			break;
		case dem_datatables:
			{
				if ( demo_debug.GetBool() )
				{
					Msg( "%d dem_datatables\n", tick );
				}

				void *data = MemAlloc_Alloc( DEMO_RECORD_BUFFER_SIZE ); // X360TBD: How much memory is really needed here?
				bf_read buf( "dem_datatables", data, DEMO_RECORD_BUFFER_SIZE );
				m_DemoFile.ReadNetworkDataTables( &buf );
				buf.Seek( 0 );								// re-read data

				// support for older engine demos
				if ( !DataTable_LoadDataTablesFromBuffer( &buf, m_DemoFile.m_DemoHeader.demoprotocol ) )
				{
					Host_Error( "Error parsing network data tables during demo playback." );
				}
				g_pMemAlloc->Free( data );
			}
			break;
		case dem_stringtables:
			{
				void *data = MemAlloc_Alloc( DEMO_RECORD_BUFFER_SIZE ); // X360TBD: How much memory is really needed here?
				bf_read buf( "dem_stringtables", data, DEMO_RECORD_BUFFER_SIZE );
				m_DemoFile.ReadStringTables( &buf );
				buf.Seek( 0 );
								
				if ( !networkStringTableContainerClient->ReadStringTables( buf ) )
				{
					Host_Error( "Error parsing string tables during demo playback." );
				}
				g_pMemAlloc->Free( data );

			}
			break;
		case dem_usercmd:
			{

				ACTIVE_SPLITSCREEN_PLAYER_GUARD( nPlayerSlot );
				if ( demo_debug.GetBool() )
				{
					Msg( "%d dem_usercmd\n", tick );
				}

				char buffer[256];
				int  length = sizeof(buffer);
				int outgoing_sequence = m_DemoFile.ReadUserCmd( buffer, length );

				// put it into a bitbuffer 
				bf_read msg( "CDemo::ReadUserCmd", buffer, length );

				g_ClientDLL->DecodeUserCmdFromBuffer( nPlayerSlot, msg, outgoing_sequence );

				// Note, we need to have the current outgoing sequence correct so we can do prediction
				//  correctly during playback
				GetBaseLocalClient().lastoutgoingcommand = outgoing_sequence;		
			}
			break;
		case dem_customdata:
			{
				int iCallbackIndex;
				uint8 *pData;
				int iSize = m_DemoFile.ReadCustomData( &iCallbackIndex, &pData );

				if( iCallbackIndex == -1 )
				{
					//special handler, this is the data that fills in the rest of the data
					uint8 *pParse = pData;
					int iTableEntries = *(int *)pParse;
					pParse += sizeof( int );
					iTableEntries = ( iTableEntries );
					m_CustomDataCallbackMap.assign( iTableEntries, {} );

					for( int i = 0; i != iTableEntries; ++i )
					{
						m_CustomDataCallbackMap[i].name = ks::nz( (const char *)pParse );
						pParse += V_strlen( (char *)pParse ) + 1;

						//now that we have the name, map that to a registered callback function
						int j;
						for( j = 0; j != std::ssize( g_RegisteredDemoCustomDataCallbacks ); ++j )
						{
							if( V_stricmp( m_CustomDataCallbackMap[i].name.data(), STRING( g_RegisteredDemoCustomDataCallbacks[j].szSaveID ) ) == 0 )
							{
								//match
								m_CustomDataCallbackMap[i].pCallback = g_RegisteredDemoCustomDataCallbacks[j].pCallback;
								break;
							}
						}
						contract_assert( j != std::ssize( g_RegisteredDemoCustomDataCallbacks ) ); //found a match
					}
					contract_assert( pParse == (pData + iSize) ); //properly parsed the table
				}
				else
				{
					//send it off
					contract_assert( iCallbackIndex < std::ssize( m_CustomDataCallbackMap ) );
					contract_assert( m_CustomDataCallbackMap[iCallbackIndex].pCallback != nullptr );

					if( m_CustomDataCallbackMap[iCallbackIndex].pCallback != nullptr )
						m_CustomDataCallbackMap[iCallbackIndex].pCallback( pData, iSize );
					else
						Warning( "Unable to decode custom demo data, callback \"%s\" not found.\n", m_CustomDataCallbackMap[iCallbackIndex].name.data() );
				}
			}
			break;
		default:
			{
				bStopReading = true;

				if ( IsSkipping() )
				{
					// adjust playback host_tickcount when skipping
					m_nStartTick = host_tickcount - tick;
				}
			}
			break;
		}
	}

	if ( cmd == dem_packet )
	{
		// remember last frame we read a dem_packet update
		m_nTimeDemoCurrentFrame = host_framecount;
	}
	
	int inseq, outseqack, outseq = 0;

	m_DemoFile.ReadCmdInfo( m_LastCmdInfo );

	m_DemoFile.ReadSequenceInfo( inseq, outseqack );
	GetBaseLocalClient().m_NetChannel->SetSequenceData( outseq, inseq, outseqack );

	int length = m_DemoFile.ReadRawData( (char*)m_DemoPacket.data,  NET_MAX_PAYLOAD );

	if ( demo_debug.GetBool() )
	{
		Msg( "%d network packet [%d]\n", tick, length );
	}

	if ( length > 0 )
	{
		// succsessfully read new demopacket
		m_DemoPacket.received = realtime;
		m_DemoPacket.size = length;
		m_DemoPacket.message.StartReading( m_DemoPacket.data,  m_DemoPacket.size );
	
		if ( demo_debug.GetInt() >= 1 )
		{
			Msg( "Demo message, tick %i, %i bytes\n", GetPlaybackTick(), length );
		}
	}

	// Try and jump ahead one frame
	m_bInterpolateView = ParseAheadForInterval( tick, 8 );

	// ConMsg( "Reading message for %i : %f skip %i\n", m_nFrameCount, fElapsedTime, forceskip ? 1 : 0 );

	// Skip a few ticks before doing any timing
	if ( (m_nTimeDemoStartFrame < 0) && GetPlaybackTick() > 100 )
	{
		m_nTimeDemoStartFrame = host_framecount;
		m_flTimeDemoStartTime = Plat_FloatTime();
		m_flTotalFPSVariability = 0.0f;

		if ( m_bTimeDemo )
		{
			g_EngineStats.BeginRun();

			g_PerfStats.Reset();
		}
	}

	if ( m_nSnapshotTick > 0 && m_nSnapshotTick <= GetPlaybackTick() )
	{
		const char *filename = "benchframe";

		if ( m_SnapshotFilename[0] )
			filename = m_SnapshotFilename;

		CL_TakeScreenshot( filename ); // take a screenshot
		m_nSnapshotTick = 0;

		if ( s_bBenchframe )
		{
			Cbuf_AddText( Cbuf_GetCurrentPlayer(), "stopdemo\n" );
		}
	}

	return &m_DemoPacket;
}

void CDemoPlayer::InterpolateDemoCommand( int nSlot, int targettick, DemoCommandQueue& prev, DemoCommandQueue& next )
{
	std::vector< DemoCommandQueue >& list = m_DestCmdInfo;
	int c = std::ssize( list );

	prev.info.Reset();
	next.info.Reset();

	if ( c < 2 )
	{
		// we need at least two entries to interpolate
		return; 
	}

	int i = 0;
	int savedI = -1;

	DemoCommandQueue *entry1 = &list[ i ];
	DemoCommandQueue *entry2 = &list[ i+1 ];

	while ( true )
	{
		if ( (entry1->tick <= targettick) && (entry2->tick > targettick) )
		{
			// Means we hit a FDEMO_NOINTERP along the way to now
			if ( savedI != -1 )
			{
				prev = list[ savedI ];
				next = list[ savedI + 1 ];
			}
			else
			{
				prev = *entry1;
				next = *entry2;
			}
			return;
		}

		// If any command between the previous target and now has the FDEMO_NOINTERP, we need to stop at the command just before that (entry), so we save off the I
		// We can't just return since we need to see if we actually get to a spanning pair (though we always should).  Also, we only latch this final interp spot on
		///  the first FDEMO_NOINTERP we see
		if ( savedI == -1 &&
			 entry2->tick > m_nPreviousTick &&
			 entry2->tick <= targettick &&
			 entry2->info.u[ nSlot ].flags & FDEMO_NOINTERP )
		{
			savedI = i;
		}

		if ( i+2 == c )
			break;

		i++;
		entry1 = &list[ i ];
		entry2 = &list[ i+1 ];
	}	
}

static ConVar demo_legacy_rollback( "demo_legacy_rollback", "1", 0, "Use legacy view interpolation rollback amount in demo playback." );

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CDemoPlayer::InterpolateViewpoint( void )
{
	if ( m_pHltvSource )
		return;

	if ( !IsPlayingBack() )
		return;

	democmdinfo_t outinfo;
	outinfo.Reset();

	FOR_EACH_VALID_SPLITSCREEN_PLAYER( hh )
	{
		ACTIVE_SPLITSCREEN_PLAYER_GUARD( hh );

		bool bHasValidData =
			 m_LastCmdInfo.u[ hh ].viewOrigin != vec3_origin ||
			 m_LastCmdInfo.u[ hh ].viewAngles != vec3_angle ||
			 m_LastCmdInfo.u[ hh ].localViewAngles != vec3_angle ||
			 m_LastCmdInfo.u[ hh ].flags != 0;

		int nTargetTick = GetPlaybackTick();

		// Player view needs to be one tick interval in the past like the client DLL entities
		if ( GetBaseLocalClient().m_nMaxClients == 1 )
		{
			if ( demo_legacy_rollback.GetBool() )
			{
				nTargetTick -= TIME_TO_TICKS( GetBaseLocalClient().GetClientInterpAmount() ) + 1;
			}
			else
			{
				nTargetTick -= 1;
			}
		}

		float vel = 0.0f;
		float angVel = 0.0f; 
		if ( m_bInterpolateView && demo_interpolateview.GetBool() && bHasValidData )
		{
			DemoCommandQueue prev, next;
			float frac = 0.0f;

			prev.info = m_LastCmdInfo;
			prev.tick = -1;
			next.info = m_LastCmdInfo;
			next.tick = -1;

			// Determine current time slice
			
			InterpolateDemoCommand( hh, nTargetTick, prev, next );

			float dt = TICKS_TO_TIME(next.tick-prev.tick);

			frac = (TICKS_TO_TIME(nTargetTick-prev.tick)+GetBaseLocalClient().m_tickRemainder)/dt;

			frac = clamp( frac, 0.0f, 1.0f );

			// Now interpolate
			Vector delta;

			Vector startorigin = prev.info.u[ hh ].GetViewOrigin();
			Vector destorigin = next.info.u[ hh ].GetViewOrigin();

			// check for teleporting - since there can be multiple cmd packets between a game frame,
			// we need to check from the last actually ran command to see if there was a teleport
			VectorSubtract( destorigin, m_LastCmdInfo.u[ hh ].GetViewOrigin(), delta );
			float distmoved = delta.Length();
			
			if ( dt > 0.0f )
			{
				vel = distmoved / dt;
			}

			if ( dt > 0.0f )
			{
				QAngle startang = prev.info.u[ hh ].GetLocalViewAngles();
				QAngle destang = next.info.u[ hh ].GetLocalViewAngles();
		
				for ( int i = 0; i < 3; ++i )
				{
					float dAng = AngleNormalizePositive( destang[ i ] ) - AngleNormalizePositive( startang[ i ] );
					dAng = AngleNormalize( dAng );
					float aVel = fabs( dAng ) / dt;
					if ( aVel > angVel )
					{
						angVel = aVel;
					}
				}
			}

			// FIXME: This should be velocity based maybe?
			if ( (vel > demo_interplimit.GetFloat()) || 
				 (angVel > demo_avellimit.GetFloat() ) ||
				m_bResetInterpolation )
			{
				m_bResetInterpolation = false;

				// it's a teleport, just let it happen naturally next frame
				// setting frac to 1.0 (like it was previously) would just mean that we
				// are teleporting a frame ahead of when we should
				outinfo.u[ hh ].viewOrigin = m_LastCmdInfo.u[ hh ].GetViewOrigin();
				outinfo.u[ hh ].viewAngles = m_LastCmdInfo.u[ hh ].GetViewAngles();
				outinfo.u[ hh ].localViewAngles = m_LastCmdInfo.u[ hh ].GetLocalViewAngles();
			}
			else
			{
				outinfo.u[ hh ].viewOrigin = startorigin + frac * ( destorigin - startorigin );

				Quaternion src, dest;
				Quaternion result;

				AngleQuaternion( prev.info.u[ hh ].GetViewAngles(), src );
				AngleQuaternion( next.info.u[ hh ].GetViewAngles(), dest );
				QuaternionSlerp( src, dest, frac, result );

				QuaternionAngles( result, outinfo.u[ hh ].viewAngles );

				AngleQuaternion( prev.info.u[ hh ].GetLocalViewAngles(), src );
				AngleQuaternion( next.info.u[ hh ].GetLocalViewAngles(), dest );
				QuaternionSlerp( src, dest, frac, result );

				QuaternionAngles( result, outinfo.u[ hh ].localViewAngles );
			}
		}
		else if ( bHasValidData )
		{
			// don't interpolate, just copy values
			outinfo.u[ hh ].viewOrigin = m_LastCmdInfo.u[ hh ].GetViewOrigin();
			outinfo.u[ hh ].viewAngles = m_LastCmdInfo.u[ hh ].GetViewAngles();
			outinfo.u[ hh ].localViewAngles = m_LastCmdInfo.u[ hh ].GetLocalViewAngles();
		}

		m_nPreviousTick = nTargetTick;

		// let any demo system override view ( drive, editor, smoother etc)
		bHasValidData |= OverrideView( outinfo );

		if ( !bHasValidData )
			continue; // no validate data & no override, exit

		g_pClientSidePrediction->SetViewOrigin( outinfo.u[ hh ].viewOrigin );
		g_pClientSidePrediction->SetViewAngles( outinfo.u[ hh ].viewAngles );
		g_pClientSidePrediction->SetLocalViewAngles( outinfo.u[ hh ].localViewAngles );
		VectorCopy( outinfo.u[ hh ].viewAngles, GetLocalClient().viewangles );
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
// Output : Returns true on success, false on failure.
//-----------------------------------------------------------------------------
bool CDemoPlayer::IsPlayingTimeDemo( void )const
{
	if ( m_pHltvSource )
		return false;

	return m_bTimeDemo && m_bPlayingBack;
}

//-----------------------------------------------------------------------------
// Purpose: 
// Output : Returns true on success, false on failure.
//-----------------------------------------------------------------------------
bool CDemoPlayer::IsPlayingBack( void )const 
{
	if ( m_pHltvSource )
		return m_pHltvSource->IsPlayingBack();

	return m_bPlayingBack;
}

CDemoPlayer::CDemoPlayer()
{
	m_flAutoResumeTime = 0.0f;
	m_flPlaybackRateModifier = 1.0f;
	m_bTimeDemo = false;	
	m_nTimeDemoStartFrame = -1;	
	m_flTimeDemoStartTime = 0.0f;	
	m_flTotalFPSVariability = 0.0f;
	m_nTimeDemoCurrentFrame = -1; 
	m_nPacketTick = 0; // pulling together with broadcast
	m_bPlayingBack = false;
	m_bPlaybackPaused = false;
	m_nSkipToTick = -1;
	m_nSnapshotTick = 0;
	m_SnapshotFilename[0] = 0;
	m_bResetInterpolation = false;
	m_nPreviousTick = 0;
	m_pPlaybackParameters = nullptr;
	m_bPacketReadSuspended = false;
	m_nRestartFilePos = -1;
	m_pImportantEventData = nullptr;
	m_nTickToPauseOn = -1;
	m_bSavedInterpolateState = true;
	m_highlightPlayerID.SetFromUint64( 0 );
	m_nHighlightPlayerIndex = -1;
	m_bDoHighlightScan = false;
	m_nCurrentHighlight = -1;
	m_bLowlightsMode = false;
	m_bScanMode = false;
	m_szScanMode[0] = 0;
}

CDemoPlayer::~CDemoPlayer()
{
	StopPlayback();
	if ( g_ClientDLL )
	{
		g_ClientDLL->OnDemoPlaybackStop();
	}
}

CDemoPlaybackParameters_t const * CDemoPlayer::GetDemoPlaybackParameters()
{
	if ( m_pHltvSource )
		return nullptr;

	return m_bPlayingBack ? m_pPlaybackParameters : nullptr;
}

//-----------------------------------------------------------------------------
// Purpose: Start's demo playback
// Input  : *name - 
//-----------------------------------------------------------------------------
bool CDemoPlayer::StartPlayback( const char *filename, bool bAsTimeDemo, CDemoPlaybackParameters_t const *pPlaybackParameters, int nStartingTick )
{
	m_pPlaybackParameters = pPlaybackParameters;
	m_bPacketReadSuspended = false;
	SCR_BeginLoadingPlaque();

	// Disconnect from server or stop running one
	int oldn = GetBaseLocalClient().demonum;
	GetBaseLocalClient().demonum = -1;
	Host_Disconnect( false );
	GetBaseLocalClient().demonum = oldn;

	m_bPlayingBack = true;
	if ( !m_DemoFile.Open( filename, true ) )
	{
		m_bPlayingBack = false;
		GetBaseLocalClient().demonum = -1;		// stop demo loop
		return false;
	}

	// Read in the m_DemoHeader
	demoheader_t *dh = m_DemoFile.ReadDemoHeader( pPlaybackParameters );
	if ( !dh )
	{
		m_bPlayingBack = false;
		ConMsg( "Failed to read demo header.\n" );
		m_DemoFile.Close();
		GetBaseLocalClient().demonum = -1;
		return false;
	}

	if ( dh->playback_frames == 0 && dh->playback_ticks == 0 && dh->playback_time == 0 )
	{
		ConMsg( "Demo %s is incomplete\n", filename );
	}
	else
	{
		ConMsg( "Playing demo from %s.\n", filename );
	}

	for ( const auto &importantTick : m_ImportantTicks )
	{
		if ( importantTick.pKeys )
		{
			importantTick.pKeys->deleteThis();
		}
	}
	m_ImportantTicks.clear();
	m_ImportantGameEvents.clear();
	m_highlights.clear();
	m_nCurrentHighlight = -1;

	// Now read in the directory structure.
	m_nSkipToTick = nStartingTick; // reset skip-to-tick, otherwise it remains stale from old skipping
	if ( nStartingTick != -1 )
	{
		m_nSkipToTick |= SKIP_TO_TICK_FLAG;
	}
	GetBaseLocalClient().m_nSignonState= SIGNONSTATE_CONNECTED;

	ResyncDemoClock(); 

	// create a fake channel with a NULL address
	GetBaseLocalClient().m_NetChannel = NET_CreateNetChannel( NS_CLIENT, nullptr, "DEMO", &GetBaseLocalClient(), 0, false );

	if ( !GetBaseLocalClient().m_NetChannel )
	{
		ConMsg ("CDemo::Play: failed to create demo net channel\n" );
		m_DemoFile.Close();
		GetBaseLocalClient().demonum = -1;		// stop demo loop
		Host_Disconnect(true);
		return false;
	}
	
	GetBaseLocalClient().m_NetChannel->SetTimeout( -1.0f );	// never timeout
	
	V_memset( &m_DemoPacket, 0, sizeof(m_DemoPacket) );

	// setup demo packet data buffer
	m_DemoPacket.data = new unsigned char[ NET_MAX_PAYLOAD ];
	m_DemoPacket.from.SetAddrType( NSAT_NETADR );
	m_DemoPacket.from.m_adr.SetType( NA_LOOPBACK );
		
	GetBaseLocalClient().chokedcommands = 0;
	GetBaseLocalClient().lastoutgoingcommand = -1;
	GetBaseLocalClient().m_flNextCmdTime = net_time;

	m_bTimeDemo = bAsTimeDemo;
	m_nTimeDemoCurrentFrame = -1;
	m_nTimeDemoStartFrame = -1;
	m_nPacketTick = 0;

	if ( m_bTimeDemo )
	{
		SeedRandomNumberGenerator( true );
	}

	demoaction->StartPlaying( filename );

	// m_bFastForwarding = false;
	m_flAutoResumeTime = 0.0f;
	m_flPlaybackRateModifier = 1.0f;
	SetHltvSource( nullptr );

	scr_demo_override_fov = 0.0f;

	return true;
}


 


bool CDemoPlayer::ScanDemo( const char *filename, const char* pszMode )
{
	if ( m_pHltvSource )
		return false;

	m_bScanMode = true;
	V_strcpy_safe( m_szScanMode, pszMode );

	return StartPlayback( filename, false, nullptr );
}

void CDemoPlayer::RestartPlayback( void )
{
	if ( m_nRestartFilePos != -1 )
	{
		m_DemoFile.SeekTo( m_nRestartFilePos, true );
		ResyncDemoClock();

		GetBaseLocalClient().DeleteClientFrames( -1 );
		GetBaseLocalClient().SetFrameTime( 0 );
		GetBaseLocalClient().chokedcommands = 0;
		GetBaseLocalClient().lastoutgoingcommand = -1;
		GetBaseLocalClient().m_flNextCmdTime = net_time;
		GetBaseLocalClient().events.clear();

		S_StopAllSounds( true );
		g_ClientDLL->OnDemoPlaybackRestart();
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : flCurTime - 
//-----------------------------------------------------------------------------
void CDemoPlayer::MarkFrame( float flFPSVariability )
{
	m_flTotalFPSVariability += flFPSVariability;
}

void ComputeTimedemoResultsFilename( CFmtStr &fileName, CFmtStr &dateString )
{
	// Write the results to a CSV file.
	// If specified on the command-line, write to a specific benchmark path.
	// Include the GPU name and host computer name for convenient sorting in Explorer.


	// Compute a date+time string
	struct tm time;
	Plat_GetLocalTime( &time );
	dateString.sprintf( "%04d_%02d_%02d__%02d_%02d_%02d", time.tm_year+1900, time.tm_mon+1, time.tm_mday, time.tm_hour, time.tm_min, time.tm_sec );

	// Compute prettified GPU name
	MaterialAdapterInfo_t info;
	materials->GetDisplayAdapterInfo( materials->GetCurrentAdapter(), info );
	std::string gpuName( ks::nz( info.m_pDriverName ) );
	const char *pVendors[] = { "nvidia", "ati" };
	for ( int i = 0; i < std::size( pVendors ); i++ )
	{
		const char *pVendor = V_stristr( gpuName.data(), pVendors[i] );
		if ( pVendor )
		{
			int nVendorLen = V_strlen( pVendors[i] );
			if ( pVendor[nVendorLen] == ' ' ) nVendorLen++;
			std::string tail = pVendor + nVendorLen;
			gpuName.resize( pVendor - gpuName.data() );
			gpuName += tail;
			break;
		}
	}
	// Now replace any non-alphanumerics with an underscore
	char *pGPUName = gpuName.data();
	for ( int i = 0; i < std::ssize( gpuName ); i++ )
	{
		if ( !V_isalnum( pGPUName[i] ) )
			pGPUName[i] = '_';
	}

	// Compute the local computer's name
	char host[256] = "";
	DWORD length = sizeof( host ) - 1;
	if ( gethostname( host, length ) < 0 )
	{
		// Use dateString as a fallback, if we can't get the host name
		V_strncpy( host, dateString.Access(), length );
	}
	host[ length ] = '\0';

	// Get the destination path (default to the gamedir)
	std::string benchmarkPath = ks::nz( CommandLine()->ParmValue( "-benchmark_path" ) );
	if ( !benchmarkPath.empty() )  // Don't bother on Mac, we can't write to an smb share trivially
	{
		if ( benchmarkPath.back() == '\\' || benchmarkPath.back() == '/' )
			benchmarkPath.pop_back();
		V_FixSlashes( benchmarkPath.data() );
	}
	else
	{
		benchmarkPath = ".";
	}

	// Slap it all together
	fileName.sprintf( "%s%sSourceBench_%s_%s.csv", benchmarkPath.data(), CORRECT_PATH_SEPARATOR_S, gpuName.data(), host );
}

void CDemoPlayer::WriteTimeDemoResults( void )
{
	int frames = std::max( 1, ( (host_framecount - m_nTimeDemoStartFrame) - 1 ) );
	float time = std::max<std::common_type_t<int, double>>( 1, ( Plat_FloatTime() - m_flTimeDemoStartTime ) );
	float flVariability = m_flTotalFPSVariability / (float)frames;
	ConMsg( "%i frames %5.3f seconds %5.2f fps (%5.2f ms/f) %5.3f fps variability\n", frames, time, frames/time, 1000*time/frames, flVariability );


	// Open the file (write the CSV to a benchmark path, if specified on the command-line, and name after the GPU and host computer)
	CFmtStr fileName, dateString;
	ComputeTimedemoResultsFilename( fileName, dateString );
	bool bEmptyFile = !g_pFileSystem->FileExists( fileName.Access() );
	FileHandle_t fileHandle = g_pFileSystem->Open( fileName.Access(), "a+" );
	if ( fileHandle == FILESYSTEM_INVALID_HANDLE )
	{
		Warning( "DEMO: Failed to open %s!\n", fileName.Access() );
		return;
	}
	bEmptyFile = !g_pFileSystem->Size( fileHandle );

	// Write the header line when starting a new file
	if( bEmptyFile )
	{
		g_pFileSystem->FPrintf( fileHandle, "Benchmark Results\n\n" );
		g_pFileSystem->FPrintf( fileHandle, "demofile," );
		g_pFileSystem->FPrintf( fileHandle, "frame data csv," );
		g_pFileSystem->FPrintf( fileHandle, "fps," );
		g_pFileSystem->FPrintf( fileHandle, "fps variability," );
		g_pFileSystem->FPrintf( fileHandle, "total sec," );
		g_pFileSystem->FPrintf( fileHandle, "avg ms," );
		for ( int lp = 0; lp < PERF_STATS_SLOT_MAX; ++lp )
		{
			g_pFileSystem->FPrintf( fileHandle, "%s (avg ms),", g_PerfStats.m_Slots[lp].m_pszName );
		}
		g_pFileSystem->FPrintf( fileHandle, "width," );
		g_pFileSystem->FPrintf( fileHandle, "height," );
		g_pFileSystem->FPrintf( fileHandle, "msaa," );
		g_pFileSystem->FPrintf( fileHandle, "aniso," );
		g_pFileSystem->FPrintf( fileHandle, "picmip," );
		g_pFileSystem->FPrintf( fileHandle, "numframes," );
		g_pFileSystem->FPrintf( fileHandle, "dxlevel," );
		g_pFileSystem->FPrintf( fileHandle, "backbuffer," );
		g_pFileSystem->FPrintf( fileHandle, "cmdline," );
		g_pFileSystem->FPrintf( fileHandle, "driver," );
		g_pFileSystem->FPrintf( fileHandle, "vendor id," );
		g_pFileSystem->FPrintf( fileHandle, "device id," );
		//g_pFileSystem->FPrintf( fileHandle, "subsys id," );
		//g_pFileSystem->FPrintf( fileHandle, "revision," );
		//g_pFileSystem->FPrintf( fileHandle, "shaderdll," );
		g_pFileSystem->FPrintf( fileHandle, "sound," );
		g_pFileSystem->FPrintf( fileHandle, "vsync," );
		g_pFileSystem->FPrintf( fileHandle, "gpu_level," );
		g_pFileSystem->FPrintf( fileHandle, "cpu_level," );
		g_pFileSystem->FPrintf( fileHandle, "date," );
		g_pFileSystem->FPrintf( fileHandle, "csm enabled," );
		g_pFileSystem->FPrintf( fileHandle, "csm quality," );
		g_pFileSystem->FPrintf( fileHandle, "fxaa," );
		g_pFileSystem->FPrintf( fileHandle, "motionblur," );
		g_pFileSystem->FPrintf( fileHandle, "\n" );
	}


	// Append a new line of data
	static ConVarRef gpu_level( "gpu_level" );
	static ConVarRef cpu_level( "cpu_level" );
	static ConVarRef mat_antialias( "mat_antialias" );
	static ConVarRef mat_forceaniso( "mat_forceaniso" );
	static ConVarRef mat_picmip( "mat_picmip" );
	static ConVarRef cl_csm_enabled( "cl_csm_enabled" );
	static ConVarRef csm_quality_level( "csm_quality_level" );
	static ConVarRef mat_software_aa_strength( "mat_software_aa_strength" );
	static ConVarRef mat_motion_blur_enabled( "mat_motion_blur_enabled" );
	
	int width, height;
	MaterialAdapterInfo_t info;
	CMatRenderContextPtr pRenderContext( materials );
	pRenderContext->GetWindowSize( width, height );
	ImageFormat backBufferFormat = materials->GetBackBufferFormat();
	materials->GetDisplayAdapterInfo( materials->GetCurrentAdapter(), info );

	g_pFileSystem->Seek( fileHandle, 0, FILESYSTEM_SEEK_TAIL );
	g_pFileSystem->FPrintf( fileHandle, "%s,", m_DemoFile.m_szFileName );
	g_pFileSystem->FPrintf( fileHandle, "%s,", g_pStatsFile );
	g_pFileSystem->FPrintf( fileHandle, "%5.1f,", frames/time );
	g_pFileSystem->FPrintf( fileHandle, "%5.1f,", flVariability );
	g_pFileSystem->FPrintf( fileHandle, "%5.1f,", time );
	g_pFileSystem->FPrintf( fileHandle, "%5.3f,", 1000*time/frames );
	for ( int lp = 0; lp < PERF_STATS_SLOT_MAX; ++lp )
	{
		g_pFileSystem->FPrintf( fileHandle, "%6.3f,", g_PerfStats.m_Slots[lp].m_AccTotalTime.GetMillisecondsF() / g_PerfStats.m_nFrames );
	}
	g_pFileSystem->FPrintf( fileHandle, "%i,", width );
	g_pFileSystem->FPrintf( fileHandle, "%i,", height );
	g_pFileSystem->FPrintf( fileHandle, "%i,", std::max( 1, mat_antialias.GetInt() ) );
	g_pFileSystem->FPrintf( fileHandle, "%i,", mat_forceaniso.GetInt() );
	g_pFileSystem->FPrintf( fileHandle, "%i,", mat_picmip.GetInt() );
	g_pFileSystem->FPrintf( fileHandle, "%i,", frames );
	g_pFileSystem->FPrintf( fileHandle, "%s,", COM_DXLevelToString( g_pMaterialSystemHardwareConfig->GetDXSupportLevel() ) );
	g_pFileSystem->FPrintf( fileHandle, "%s,", ImageLoader::GetName( backBufferFormat ) );
	g_pFileSystem->FPrintf( fileHandle, "%s,", CommandLine()->GetCmdLine() );
	g_pFileSystem->FPrintf( fileHandle, "%s,", info.m_pDriverName );
	g_pFileSystem->FPrintf( fileHandle, "0x%x,", info.m_VendorID );
	g_pFileSystem->FPrintf( fileHandle, "0x%x,", info.m_DeviceID );
	//g_pFileSystem->FPrintf( fileHandle, "0x%x,", info.m_SubSysID );
	//g_pFileSystem->FPrintf( fileHandle, "0x%x,", info.m_Revision );
	//g_pFileSystem->FPrintf( fileHandle, "%s,", g_pMaterialSystemHardwareConfig->GetShaderDLLName() );
	g_pFileSystem->FPrintf( fileHandle, "%s,", CommandLine()->CheckParm( "-nosound" ) ? "disabled" : "enabled" );
	g_pFileSystem->FPrintf( fileHandle, "%s,", "enabled" );  // vsync is always on
	g_pFileSystem->FPrintf( fileHandle, "%d,", gpu_level.GetInt() );
	g_pFileSystem->FPrintf( fileHandle, "%d,", cpu_level.GetInt() );
	g_pFileSystem->FPrintf( fileHandle, "%s,", dateString.Access() );
	g_pFileSystem->FPrintf( fileHandle, "%i,", cl_csm_enabled.GetInt() );
	g_pFileSystem->FPrintf( fileHandle, "%i,", csm_quality_level.GetInt() );
	g_pFileSystem->FPrintf( fileHandle, "%i,", mat_software_aa_strength.GetInt() );
	g_pFileSystem->FPrintf( fileHandle, "%i,", mat_motion_blur_enabled.GetInt() );
	g_pFileSystem->FPrintf( fileHandle, "\n" );
	g_pFileSystem->Close( fileHandle );
}


void CDemoPlayer::PausePlayback( float seconds  )
{
	if ( m_pHltvSource )
		return;

	m_bPlaybackPaused = true;
	
	if ( seconds > 0.0f )
	{
		// Use true clock since everything else is frozen
		m_flAutoResumeTime = Plat_FloatTime() + seconds;
	}
	else
	{
		m_flAutoResumeTime = 0.0f;
	}
}

void CDemoPlayer::ResumePlayback()
{
	if ( m_pHltvSource )
		return;

	m_bPlaybackPaused = false;
	m_flAutoResumeTime = 0.0f;
}

bool CDemoPlayer::CheckPausedPlayback()
{
	if ( m_bPacketReadSuspended )
		return true; // When packet reading is suspended it trumps all other states

	if ( demo_pauseatservertick.GetInt() > 0 )
	{
		if ( GetBaseLocalClient().GetServerTickCount() >= demo_pauseatservertick.GetInt() )
		{
			PausePlayback( -1 );
			m_nSkipToTick = -1;
			demo_pauseatservertick.SetValue( 0 );
			Msg( "Demo paused at server tick %i\n", GetBaseLocalClient().GetServerTickCount() );
		}
	}
	
	if ( IsSkipping() )
	{
		if ( ( m_nSkipToTick > GetPlaybackTick() ) ||
			 ( ( m_nSkipToTick & SKIP_TO_TICK_FLAG ) == SKIP_TO_TICK_FLAG ) )
		{
			// we are skipping
			return false;
		}
		else
		{
			// we can't skip back (or finished skipping), so disable skipping
			m_nSkipToTick = -1;
		}
	}

	if ( !IsPlaybackPaused() )
		return false;

	if ( m_bPlaybackPaused )
	{
		if ( (m_flAutoResumeTime > 0.0f) &&
			 (Plat_FloatTime() >= m_flAutoResumeTime) )
		{
			// it's time to unpause replay
			ResumePlayback();
		}
	}

	return m_bPlaybackPaused;
}

bool CDemoPlayer::IsPlaybackPaused()const
{
	if ( m_pHltvSource )
		return m_pHltvSource->IsPlaybackPaused();

	if ( !IsPlayingBack() )
		return false;

	// never pause while reading signon data
	if ( m_nTimeDemoCurrentFrame < 0 )
		return false;

	// If skipping then do not pretend paused
	if ( IsSkipping() )
		return false;
	
	return m_bPlaybackPaused;
}

int CDemoPlayer::GetPlaybackStartTick( void )
{
	if ( m_pHltvSource )
		return m_pHltvSource->GetPlaybackStartTick();

	return m_nStartTick;
}

int CDemoPlayer::GetPlaybackTick( void )
{
	if ( m_pHltvSource )
		return m_pHltvSource->GetPlaybackTick();

	return host_tickcount - m_nStartTick;
}

int CDemoPlayer::GetPlaybackDeltaTick( void )
{
	return host_tickcount - m_nStartTick;
}

int CDemoPlayer::GetPacketTick()
{
	return m_nPacketTick;
}

void CDemoPlayer::ResyncDemoClock()
{
	m_nStartTick = host_tickcount;
	m_nPreviousTick = m_nStartTick;
}

float CDemoPlayer::GetPlaybackTimeScale()
{
	if ( m_pHltvSource )
		return m_pHltvSource->GetPlaybackTimeScale();

	return m_flPlaybackRateModifier;
}

void CDemoPlayer::SetPlaybackTimeScale(float timescale)
{
	if ( m_pHltvSource )
	{
		m_pHltvSource->SetPlaybackTimeScale( timescale );
		return;
	}

	m_flPlaybackRateModifier = timescale;
}

void CDemoPlayer::SetBenchframe( int tick, const char *filename )
{
	m_nSnapshotTick = tick;

	if ( filename )
	{
		V_strcpy_safe( m_SnapshotFilename, filename );
	}
}

void CDemoPlayer::SetImportantEventData( const KeyValues *pData )
{
	if ( m_pHltvSource )
		return;

	m_pImportantEventData = pData->MakeCopy();
}

void CDemoPlayer::GetImportantGameEventIDs()
{
	if ( m_ImportantGameEvents.empty() )
	{
		KeyValues *pCurrentEvent = m_pImportantEventData->GetFirstSubKey();
		while( pCurrentEvent != nullptr )
		{
			const char *pEventName = pCurrentEvent->GetName();
			CGameEventDescriptor *descriptor = g_GameEventManager.GetEventDescriptor( pEventName );
			
			if ( descriptor )
			{
				DemoImportantGameEvent_t event;
				event.nEventID = descriptor->eventid;
				event.pszEventName = pEventName;
				event.pszUIName = pCurrentEvent->GetString( "uiname" );
				event.flSeekTimeBefore = pCurrentEvent->GetFloat( "seek_time_before", 0.0f );
				event.flSeekForwardOffset = pCurrentEvent->GetFloat( "seek_back_offset", 0.0f );
				event.flSeekBackwardOffset = pCurrentEvent->GetFloat( "seek_forward_offset", 0.0f );
				event.bScanOnly = pCurrentEvent->GetBool( "scanonly" );
				m_ImportantGameEvents.push_back( event );
			}
			else
			{
				Msg( "GetImportantGameEventIDs: Couldn't get descriptor for %s\n", pEventName );
			}

			pCurrentEvent = pCurrentEvent->GetNextKey();
		}
	}
}

void CDemoPlayer::SetHighlightXuid( uint64 xuid, bool bLowlights )
{
	if ( m_pHltvSource )
		return;

	m_highlightPlayerID.SetFromUint64( xuid );
	if ( xuid != 0 )
	{
		m_bDoHighlightScan = true;
		m_bLowlightsMode = bLowlights;
	}
	g_ClientDLL->SetDemoPlaybackHighlightXuid( xuid, bLowlights );
}

void ParseEventKeys( CSVCMsg_GameEvent_t *msg, CGameEventDescriptor *pDescriptor, const char *pszEventName, KeyValues **ppKeys )
{
	int nKeyCount = msg->keys.size();
	if ( nKeyCount > 0 )
	{
		// build proper key values from descriptor plus message keys
		*ppKeys = new KeyValues( pszEventName );
		if ( *ppKeys )
		{
			KeyValues *pDescriptorKey =	pDescriptor->keys->GetFirstSubKey();
			for( int nKey = 0; nKey < nKeyCount; nKey++ )
			{
				const ks::net::CSVCMsg_GameEvent::key_t& KeyValue = msg->keys[ nKey ];
				if( KeyValue.val_string.has_value() )
				{
					(*ppKeys)->SetString( pDescriptorKey->GetName(), KeyValue.val_string->c_str() );
				}
				else if( KeyValue.val_float.has_value() )
				{
					(*ppKeys)->SetFloat( pDescriptorKey->GetName(), KeyValue.val_float );
				}
				else if( KeyValue.val_long.has_value() )
				{
					(*ppKeys)->SetInt( pDescriptorKey->GetName(), KeyValue.val_long );
				}
				else if( KeyValue.val_short.has_value() )
				{
					(*ppKeys)->SetInt( pDescriptorKey->GetName(), KeyValue.val_short );
				}
				else if( KeyValue.val_byte.has_value() )
				{
					(*ppKeys)->SetInt( pDescriptorKey->GetName(), KeyValue.val_byte );
				}
				else if( KeyValue.val_bool.has_value() )
				{
					(*ppKeys)->SetBool( pDescriptorKey->GetName(), KeyValue.val_bool );
				}
				else if( KeyValue.val_uint64.has_value() )
				{
					(*ppKeys)->SetUint64( pDescriptorKey->GetName(), KeyValue.val_uint64 );
				}

				pDescriptorKey = pDescriptorKey->GetNextKey();
			}
		}
	}
	else
	{
		(*ppKeys) = nullptr;
	}
}

void CDemoPlayer::ScanForImportantTicks()
{
	if ( !m_ImportantTicks.empty() || std::ssize( m_ImportantGameEvents ) == 0 )
		return;

	s_demoUserInfo.clear();

	// setup a string table for use while scanning
	INetworkStringTableContainer demoScanStringTables;
	demoScanStringTables.AllowCreation( true );
	
	int numTables = networkStringTableContainerClient->GetNumTables();
	for ( int i =0; i<numTables; i++)
	{
		// iterate through server tables
		INetworkStringTable *serverTable = 
			networkStringTableContainerClient->GetTable( i );

		if ( !serverTable )
			continue;

		// get matching client table
		INetworkStringTable *demoTable = 
			demoScanStringTables.CreateStringTable(
				serverTable->GetTableName(),
				serverTable->GetMaxStrings(),
				serverTable->GetUserDataSize(),
				serverTable->GetUserDataSizeBits(),
				serverTable->IsUsingDictionary() ? NSF_DICTIONARY_ENABLED : NSF_NONE
				);

		if ( !demoTable )
		{
			DevMsg("CDemoPlayer::ScanForImportantTicks: failed to create table \"%s\".\n ", serverTable->GetTableName() );
			continue;
		}

		if ( V_strcasecmp( demoTable->GetTableName(), USER_INFO_TABLENAME ) == 0 )
		{
			demoTable->SetStringChangedCallback( nullptr, Callback_DemoScanUserInfoChanged );
		}

		// make demo scan table an exact copy of server table
		demoTable->CopyStringTable( serverTable ); 
	}

	demoScanStringTables.AllowCreation( false );

	m_nHighlightPlayerIndex = GetPlayerIndex( m_highlightPlayerID );

	democmdinfo_t	info;
	int				dummy;
	char			buf[ NET_MAX_PAYLOAD ];

	long			starting_position = m_DemoFile.GetCurPos( true );

	m_DemoFile.SeekTo( 0, true );

	// Read in the m_DemoHeader
	demoheader_t *dh = m_DemoFile.ReadDemoHeader( m_pPlaybackParameters );
	if ( !dh )
	{
		ConMsg( "Failed to read demo header while scanning for important ticks.\n" );
		m_DemoFile.SeekTo( starting_position, true );
		return;
	}
 
	int previousTick = 0, nDemoPackets = 0;
	bool demofinished = false;
	while ( !demofinished )
	{
		int			tick = 0;
		byte		cmd;

		bool swallowmessages = true;
		do
		{
			int nPlayerSlot = 0;
			m_DemoFile.ReadCmdHeader( cmd, tick, nPlayerSlot );

			// COMMAND HANDLERS
			switch ( cmd )
			{
			case dem_synctick:
				break;
			case dem_stop:
				{
					swallowmessages = false;
					demofinished = true;
				}
				break;
			case dem_consolecmd:
				{
					ACTIVE_SPLITSCREEN_PLAYER_GUARD( nPlayerSlot );
					m_DemoFile.ReadConsoleCommand();
				}
				break;
			case dem_datatables:
				{
					m_DemoFile.ReadNetworkDataTables( nullptr );
				}
				break;
			case dem_stringtables:
				{
					void *data = MemAlloc_Alloc( DEMO_RECORD_BUFFER_SIZE );
					bf_read buf( "dem_stringtables", data, DEMO_RECORD_BUFFER_SIZE );
					m_DemoFile.ReadStringTables( &buf );
					buf.Seek( 0 );
								
					if ( !demoScanStringTables.ReadStringTables( buf ) )
					{
						Host_Error( "Error parsing string tables during demo scan." );
					}
					g_pMemAlloc->Free( data );
				}
				break;
			case dem_usercmd:
				{
					ACTIVE_SPLITSCREEN_PLAYER_GUARD( nPlayerSlot );
					m_DemoFile.ReadUserCmd( nullptr, dummy );
					
				}
				break;
			case dem_packet:
				nDemoPackets++;
				// fall through
			default:
				{
					swallowmessages = false;
				}
				break;
			}
		}
		while ( swallowmessages );

		if ( demofinished )
		{
			break;
		}

		m_DemoFile.ReadCmdInfo( info );
		m_DemoFile.ReadSequenceInfo( dummy, dummy ); 

		int length = m_DemoFile.ReadRawData( buf,  NET_MAX_PAYLOAD );

		if ( length > 0 )
		{
			bf_read message;
			message.StartReading( buf,  length );

			INetChannel *pNetChannel = GetBaseLocalClient().m_NetChannel;

			while ( true )
			{
				if ( message.IsOverflowed() )
				{
					Msg( "Packet message is overflowed while scanning for important ticks!\n" );
					break;
				}	

				// Are we at the end?
				if ( message.GetNumBitsLeft() < 8 ) // Minimum bits for message header encoded using VarInt32
				{
					break;
				}

				// see if we have a registered message object for this type
				unsigned char cmd = message.ReadVarInt32();
				INetMessageBinder *pMsgBind = pNetChannel->FindMessageBinder( cmd, 0 );
				if ( pMsgBind )
				{
					INetMessage	*netmsg = pMsgBind->CreateFromBuffer( message );
					if ( netmsg && netmsg->GetType() == ks::net::svc_GameEvent ) // only care about game events
					{
						CSVCMsg_GameEvent_t *msg = static_cast< CSVCMsg_GameEvent_t * >( netmsg );

						CGameEventDescriptor *pDescriptor = g_GameEventManager.GetEventDescriptor( msg->eventid );
						for ( int nEvent = 0; nEvent < std::ssize( m_ImportantGameEvents ); nEvent++ )
						{
							if ( msg->eventid == m_ImportantGameEvents[ nEvent ].nEventID )
							{
								DemoImportantTick_t importantTick;
								importantTick.nTick = tick;
								importantTick.nPreviousTick = previousTick;
								importantTick.nImportanGameEventIndex = nEvent;
								importantTick.bCanDirectSeek = false;
								importantTick.pKeys = nullptr;
								bool bIgnore = false;

								ParseEventKeys( msg, pDescriptor, m_ImportantGameEvents[ nEvent ].pszEventName, &importantTick.pKeys );

								if ( !m_ImportantGameEvents[ nEvent ].bScanOnly )
								{
									if ( V_strcasecmp( m_ImportantGameEvents[ nEvent ].pszEventName, "player_death" ) == 0 )
									{
										GetExtraDeathEventInfo( importantTick.pKeys );
									}
									else if ( V_strcasecmp( m_ImportantGameEvents[ nEvent ].pszEventName, "bomb_defused" ) == 0 ||
											  V_strcasecmp( m_ImportantGameEvents[ nEvent ].pszEventName, "bomb_planted" ) == 0 )
									{
										if ( m_bLowlightsMode )
											bIgnore = true;
										else
											GetExtraEventInfo( importantTick.pKeys );
									}

									if ( !bIgnore )
										m_ImportantTicks.push_back( importantTick );
								}
								else
								{
									if ( m_bScanMode && V_strcasecmp( m_ImportantGameEvents[nEvent].pszEventName, m_szScanMode ) == 0 )
									{
										GetEventInfoForScan( m_szScanMode, importantTick.pKeys );
									}
									importantTick.pKeys->deleteThis(); // cleanup keys since we aren't saving this tick
								}
								break;
							}
						}
					}
					else if ( netmsg && netmsg->GetType() == ks::net::svc_UpdateStringTable )
					{
						CSVCMsg_UpdateStringTable_t *msg = static_cast< CSVCMsg_UpdateStringTable_t * >( netmsg );

						INetworkStringTable *table = demoScanStringTables.GetTable( msg->table_id );

						bf_read data( msg->string_data->data(), msg->string_data->size() );
						table->ParseUpdate( data, msg->num_changed_entries );
					}
					netmsg->DeleteThis();
				}
			}
		}
		previousTick = tick;
	}

	demoScanStringTables.RemoveAllTables();

	m_DemoFile.SeekTo( starting_position, true );

	if ( m_DemoFile.m_DemoHeader.playback_time == 0.0f && m_DemoFile.m_DemoHeader.playback_ticks == 0 && m_DemoFile.m_DemoHeader.playback_frames == 0 )
	{
		// this is a corrupt/incomplete file
		if ( !demo_strict_validation.GetInt() && previousTick > 1 && nDemoPackets > 1 )
		{
			m_DemoFile.m_DemoHeader.playback_ticks = previousTick;
			if ( m_nTickToPauseOn == -1 )
			{
				m_nTickToPauseOn = previousTick;
			}
			m_DemoFile.m_DemoHeader.playback_frames = nDemoPackets - 1;
			m_DemoFile.m_DemoHeader.playback_time = previousTick * host_state.interval_per_tick;

			// and we are allowed to "heal" it
			Msg( "Attempting to heal incomplete demo file: assuming %d ticks, %d frames, %.2f seconds @%.0fHz\n", m_DemoFile.m_DemoHeader.playback_ticks, m_DemoFile.m_DemoHeader.playback_frames, m_DemoFile.m_DemoHeader.playback_time, 1.0f / host_state.interval_per_tick );
		}
	}
}

void CDemoPlayer::BuildHighlightList()
{
	if ( m_bDoHighlightScan && m_highlightPlayerID.ConvertToUint64() != 0 )
	{
		m_highlights.clear();

		DemoHighlightEntry_t entry;
		int nTicksAfterEvent = demo_highlight_timeafter.GetFloat() / host_state.interval_per_tick;
		int nTicksBeforeEvent = demo_highlight_timebefore.GetFloat() / host_state.interval_per_tick;

		const char *szKeyToCheck = m_bLowlightsMode ? "victim_xuid" : "attacker_xuid";

		int nImportantTickIndex = FindNextImportantTickByXuid( 0, m_highlightPlayerID );
		while ( nImportantTickIndex != -1 )
		{
			if ( CheckKeyXuid( m_highlightPlayerID, m_ImportantTicks[ nImportantTickIndex ].pKeys, szKeyToCheck ) ||
				 CheckKeyXuid( m_highlightPlayerID, m_ImportantTicks[ nImportantTickIndex ].pKeys, "player_xuid" ) )
			{
				entry.nSeekToTick = 
				entry.nFastForwardToTick = Max( m_ImportantTicks[ nImportantTickIndex ].nPreviousTick - nTicksBeforeEvent, 0 ); // no need to play before the beginning of the stream
				entry.nPlayToTick = m_ImportantTicks[ nImportantTickIndex ].nTick + nTicksAfterEvent;
				entry.nActualFirstEventTick = entry.nActualLastEventTick = m_ImportantTicks[ nImportantTickIndex ].nTick;
				entry.nNumEvents = 1;

				if ( m_bLowlightsMode )
				{
					CPlayerId attackerPlayerID( m_ImportantTicks[ nImportantTickIndex ].pKeys->GetUint64( "attacker_xuid" ) );
					entry.unAccountID = attackerPlayerID.GetAccountID();
				}
				else
				{
					entry.unAccountID = m_highlightPlayerID.GetAccountID();
				}

				// check if next event is close enough to this one to just include in this highlight entry
				int nNextImportantTickIndex = FindNextImportantTickByXuid( m_ImportantTicks[ nImportantTickIndex ].nTick + 1, m_highlightPlayerID );
				while ( nNextImportantTickIndex != -1 )
				{
					if ( CheckKeyXuid( m_highlightPlayerID, m_ImportantTicks[ nNextImportantTickIndex ].pKeys, szKeyToCheck ) ||
						 CheckKeyXuid( m_highlightPlayerID, m_ImportantTicks[ nNextImportantTickIndex ].pKeys, "player_xuid" ) )
					{
						if ( m_ImportantTicks[ nNextImportantTickIndex ].nPreviousTick - nTicksBeforeEvent <= entry.nPlayToTick )
						{
							entry.nPlayToTick = m_ImportantTicks[ nNextImportantTickIndex ].nTick + nTicksAfterEvent;
							entry.nActualLastEventTick = m_ImportantTicks[ nNextImportantTickIndex ].nTick;
							entry.nNumEvents++;
							nImportantTickIndex = nNextImportantTickIndex;
						}
						else
						{
							break;
						}
					}
					nNextImportantTickIndex = FindNextImportantTickByXuid( m_ImportantTicks[ nNextImportantTickIndex ].nTick + 1, m_highlightPlayerID );
				}
			
				m_highlights.push_back( entry );
			}

			nImportantTickIndex = FindNextImportantTickByXuid( m_ImportantTicks[ nImportantTickIndex ].nTick + 1, m_highlightPlayerID );
		}

		// when we cross a round start between highlights, we include the round start in the highlight
		// the playback will fast forward from the round start until nearby the highlight
		if ( 0 )
		for ( int i = 1; i < std::ssize( m_highlights ); i++ )
		{
			int nTicksSkipToRoundThreshold = demo_highlight_skipthreshold.GetFloat() / host_state.interval_per_tick;
			int nRoundTick = FindPreviousImportantTick( m_highlights[ i ].nFastForwardToTick, "round_start" );
			if ( nRoundTick != -1 && ( m_ImportantTicks[ nRoundTick ].nTick - m_highlights[ i - 1 ].nPlayToTick ) > nTicksSkipToRoundThreshold )
			{
				m_highlights[ i ].nSeekToTick = m_ImportantTicks[ nRoundTick ].nPreviousTick;
			}
		}

		if ( !m_highlights.empty() )
		{
			// add on a seek to the end of the match and play from their to the end of the demo, this will show the scoreboard
			int nEndMatchTickIndex = demoplayer->FindPreviousImportantTick( m_DemoFile.m_DemoHeader.playback_ticks, "announce_phase_end" );
			if ( nEndMatchTickIndex != -1 )
			{
				int nTicksBeforeMatchEnd = 1.0f / host_state.interval_per_tick;
				entry.nSeekToTick = m_ImportantTicks[ nEndMatchTickIndex ].nPreviousTick - nTicksBeforeMatchEnd;
				entry.nFastForwardToTick = m_ImportantTicks[ nEndMatchTickIndex ].nPreviousTick - nTicksBeforeMatchEnd;
				entry.nPlayToTick = m_ImportantTicks[ nEndMatchTickIndex ].nTick;
				entry.nActualFirstEventTick = entry.nActualLastEventTick = m_ImportantTicks[ nEndMatchTickIndex ].nTick;
				entry.nNumEvents = 0;
				entry.unAccountID = m_highlightPlayerID.GetAccountID();

				m_highlights.push_back( entry );
			}

			m_nCurrentHighlight = 0;
		}
		else
		{
			// didn't find any highlights, so kill the parameters so the demo will play normally
			m_pPlaybackParameters = nullptr;
		}
		m_bDoHighlightScan = false;
	}
}

int CDemoPlayer::FindNextImportantTick( int nCurrentTick, const char *pEventName /* = NULL */ )
{
	if ( m_pHltvSource )
		return -1;

	for ( int i = 0; i < std::ssize( m_ImportantTicks ); i++ )
	{
		if ( m_ImportantTicks[ i ].nTick > nCurrentTick )
		{
			if ( pEventName == nullptr || V_stricmp( m_ImportantGameEvents[ m_ImportantTicks[ i ].nImportanGameEventIndex ].pszEventName, pEventName ) == 0 )
			{
				return i;
			}
		}
	}

	return -1;
}

int CDemoPlayer::FindPreviousImportantTick( int nCurrentTick, const char *pEventName /* = NULL */ )
{
	if ( m_pHltvSource )
		return -1;

	for ( int i = (int)std::ssize( m_ImportantTicks ) - 1; i >= 0; i-- )
	{
		if ( m_ImportantTicks[ i ].nTick < nCurrentTick )
		{
			if ( pEventName == nullptr || V_stricmp( m_ImportantGameEvents[ m_ImportantTicks[ i ].nImportanGameEventIndex ].pszEventName, pEventName ) == 0 )
			{
				return i;
			}
		}
	}

	return -1;
}

int CDemoPlayer::FindNextImportantTickByXuidAndEvent( int nCurrentTick, const CPlayerId &playerUID, const char *pKeyWithXuid, const char *pEventName /* = NULL */ )
{
	for ( int i = 0; i < std::ssize( m_ImportantTicks ); i++ )
	{
		if ( m_ImportantTicks[ i ].nTick > nCurrentTick )
		{
			CPlayerId comparePlayerID( m_ImportantTicks[ i ].pKeys->GetUint64( pKeyWithXuid ) );
			if ( ( playerUID.GetAccountID() == comparePlayerID.GetAccountID() ) && ( pEventName == nullptr || V_stricmp( m_ImportantGameEvents[ m_ImportantTicks[ i ].nImportanGameEventIndex ].pszEventName, pEventName ) == 0 ) )
			{
				return i;
			}
		}
	}

	return -1;
}

int CDemoPlayer::FindNextImportantTickByXuid( int nCurrentTick, const CPlayerId &playerUID )
{
	for ( int i = 0; i < std::ssize( m_ImportantTicks ); i++ )
	{
		if ( m_ImportantTicks[ i ].nTick > nCurrentTick )
		{
			CPlayerId playerPlayerID( m_ImportantTicks[ i ].pKeys->GetUint64( "player_xuid" ) );
			if ( playerUID.GetAccountID() == playerPlayerID.GetAccountID() )
			{
				return i;
			}
			CPlayerId attackerPlayerID( m_ImportantTicks[ i ].pKeys->GetUint64( "attacker_xuid" ) );
			if ( playerUID.GetAccountID() == attackerPlayerID.GetAccountID() )
			{
				return i;
			}
			CPlayerId victimPlayerID( m_ImportantTicks[ i ].pKeys->GetUint64( "victim_xuid" ) );
			if ( playerUID.GetAccountID() == victimPlayerID.GetAccountID() )
			{
				return i;
			}
		}
	}

	return -1;
}

int CDemoPlayer::FindPreviousImportantTickByXuidAndEvent( int nCurrentTick, const CPlayerId &playerUID, const char *pKeyWithXuid, const char *pEventName /* = NULL */ )
{
	for ( int i = (int)std::ssize( m_ImportantTicks ) - 1; i >= 0; i-- )
	{
		if ( m_ImportantTicks[ i ].nTick < nCurrentTick )
		{
			CPlayerId comparePlayerID( m_ImportantTicks[ i ].pKeys->GetUint64( pKeyWithXuid ) );
			if ( ( playerUID.GetAccountID() == comparePlayerID.GetAccountID() ) && ( pEventName == nullptr || V_stricmp( m_ImportantGameEvents[ m_ImportantTicks[ i ].nImportanGameEventIndex ].pszEventName, pEventName ) == 0 ) )
			{
				return i;
			}
		}
	}

	return -1;
}

const DemoImportantTick_t *CDemoPlayer::GetImportantTick( int nIndex )
{
	if ( m_pHltvSource )
		return nullptr;

	if ( ks::is_valid_index( m_ImportantTicks, nIndex ) )
	{
		return &m_ImportantTicks[ nIndex ];
	}

	return nullptr;
}

const DemoImportantGameEvent_t *CDemoPlayer::GetImportantGameEvent( const char *pszEventName )
{
	if ( m_pHltvSource )
		return nullptr;

	for ( const auto &importantEvent : m_ImportantGameEvents )
	{
		if ( V_strcasecmp( importantEvent.pszEventName, pszEventName ) == 0 )
		{
			return &importantEvent;
		}
	}

	return nullptr;
}

void CDemoPlayer::ListImportantTicks()
{
	if ( m_pHltvSource )
		return;

	Msg( "Important Ticks in demo:\n" );
	for ( const auto &importantTick : m_ImportantTicks )
	{
		if ( V_strcasecmp( m_ImportantGameEvents[ importantTick.nImportanGameEventIndex ].pszEventName, "player_death" ) == 0 )
		{
			if ( importantTick.pKeys->GetBool( "headshot" ) )
			{
				Msg( "Tick: %d : %s killed %s with a headshot using a %s\n", importantTick.nTick, importantTick.pKeys->GetString( "attacker_name" ), 
					importantTick.pKeys->GetString( "victim_name" ), importantTick.pKeys->GetString( "weapon" ) );
			}
			else
			{
				Msg( "Tick: %d : %s killed %s using a %s\n", importantTick.nTick, importantTick.pKeys->GetString( "attacker_name" ), 
					importantTick.pKeys->GetString( "victim_name" ), importantTick.pKeys->GetString( "weapon" ) );
			}
		}
		else
		{
			Msg( "Tick: %d  Event: %s \n", importantTick.nTick, m_ImportantGameEvents[ importantTick.nImportanGameEventIndex ].pszEventName );
		}
	}
}

void CDemoPlayer::ListHighlightData()
{
	if ( m_pHltvSource )
		return;

	if ( !m_highlights.empty() )
	{
		Msg( "Highlights in demo:\n" );
		for ( const auto &highlight : m_highlights )
		{
			Msg( "highlight: %d >> %d -> %d (%d) (%d,%d)\n", highlight.nSeekToTick, highlight.nFastForwardToTick,  highlight.nPlayToTick, 
				highlight.nNumEvents, highlight.nActualFirstEventTick, highlight.nActualLastEventTick );
		}
	}
	else
	{
		Msg( "No Highlights.\n" );
	}
}

static bool ComputeNextIncrementalDemoFilename( char *name, int namesize )
{
	FileHandle_t test;
	
	test = g_pFileSystem->Open( name, "rb" );
	if ( FILESYSTEM_INVALID_HANDLE == test )
	{
		// file doesn't exist, so we can use that 
		return true;
	}
	g_pFileSystem->Close( test );

	char basename[ MAX_OSPATH ];

	V_StripExtension( name, basename, sizeof( basename ) );

	// Start looking for a valid name
	int i = 0;
	for ( i = 0; i < 1000; i++ )
	{
		char newname[ MAX_OSPATH ];
		V_sprintf_safe( newname, "%s%03i.dem", basename, i );

		test = g_pFileSystem->Open( newname, "rb" );
		if ( FILESYSTEM_INVALID_HANDLE == test )
		{
			V_strncpy( name, newname, namesize );
			return true;
		}
		g_pFileSystem->Close( test );
	}

	ConMsg( "Unable to find a valid incremental demo filename for %s, try clearing the directory of %snnn.dem\n", name, basename );
	return false;
}

//-----------------------------------------------------------------------------
// Purpose: List the contents of a demo file.
//-----------------------------------------------------------------------------
void CL_ListDemo_f( const CCommand &args )
{
	// Find the file
	char name[MAX_OSPATH];

	V_sprintf_safe(name, "%s", args[1]);
	
	V_DefaultExtension( name, ".dem", sizeof( name ) );

	ConMsg ("Demo contents for %s:\n", name);

	CDemoFile demofile;

	if ( !demofile.Open( name, true ) )
	{
		ConMsg ("ERROR: couldn't open.\n");
		return;
	}

	demofile.ReadDemoHeader( nullptr );

	demoheader_t *header = &demofile.m_DemoHeader;

	if ( !header )
	{
		ConMsg( "Failed reading demo header.\n" );
		demofile.Close();
		return;
	}
	
	if ( V_strcmp( header->demofilestamp, DEMO_HEADER_ID ) )
	{
		ConMsg( "%s is not a valid demo file\n", name);
		return;
	}

	ConMsg("Network protocol: %i\n", header->networkprotocol);
	ConMsg("Demo version    : %i\n", header->demoprotocol);
	ConMsg("Server name     : %s\n", header->servername);
	ConMsg("Map name        : %s\n", header->mapname);
	ConMsg("Game            : %s\n", header->gamedirectory);
	ConMsg("Player name     : %s\n", header->clientname);
	ConMsg("Time            : %.1f\n", header->playback_time);
	ConMsg("Ticks           : %i\n", header->playback_ticks);
	ConMsg("Frames          : %i\n", header->playback_frames);
	ConMsg("Signon size     : %i\n", header->signonlength);
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
static void stop( const CCommand &args );
static ConCommand stop_command( "stop", stop, "Finish recording demo." );
static void stop( const CCommand &args )
{
	if ( !demorecorder->IsRecording() )
	{
		ConDMsg ("Not recording a demo.\n");
		return;
	}

	char name[ MAX_OSPATH ] = "Cannot stop recording now";

	if ( !g_ClientDLL->CanStopRecordDemo( name, sizeof( name ) ) )
	{
		ConMsg( "%s\n", name );	// re-use name as the error string if the client prevents us from stopping the demo
		return;
	}

	demorecorder->StopRecording();

	// Notify the client
	g_ClientDLL->OnDemoRecordStop();
}

static void DemoRecord( char const *pchDemoFileName, bool incremental )
{
	if ( g_ClientDLL == nullptr )
	{
		ConMsg( "Can't record on dedicated server.\n" );
		return;
	}	

	if ( demorecorder->IsRecording() )
	{
		ConMsg ("Already recording.\n");
		return;
	}

	if ( demoplayer->IsPlayingBack() )
	{
		ConMsg ("Can't record during demo playback.\n");
		return;
	}

	// check path first
	if ( !COM_IsValidPath( pchDemoFileName ) )
	{
		ConMsg( "record %s: invalid path.\n", pchDemoFileName );
		return;
	}

	char name[ MAX_OSPATH ] = "Cannot record now";

	if ( !g_ClientDLL->CanRecordDemo( name, sizeof( name ) ) )
	{
		ConMsg( "%s\n", name );	// re-use name as the error string if the client prevents us from starting a demo
		return;
	}

	// remove .dem extentsion if user added it
	V_StripExtension( pchDemoFileName, name, sizeof( name ) );

	if ( incremental )
	{
		// If file exists, construct a better name
		if ( !ComputeNextIncrementalDemoFilename( name, sizeof( name ) ) )
		{
			return;
		}
	}

	// Notify polisher of record
	g_ClientDLL->OnDemoRecordStart( name );

	// Record it
	demorecorder->StartRecording( name, incremental );
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
static void record( const CCommand &args );
static ConCommand record_command( "record", record, "Record a demo.", FCVAR_DONTRECORD );
static void record( const CCommand &args )
{
	if ( args.ArgC() != 2 && args.ArgC() != 3 )
	{
		ConMsg ("record <demoname> [incremental]\n");
		return;
	}

	bool incremental = false;
	if ( args.ArgC() == 3 )
	{
		if ( !V_stricmp( args[2], "incremental" ) )
		{
			incremental = true;
		}
	}
	
	DemoRecord( args[ 1 ], incremental );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
static void _record( const CCommand &args );
static ConCommand _record_command( "_record", _record, "Record a demo incrementally.", FCVAR_DONTRECORD );
static void _record( const CCommand &args )
{
	if ( g_ClientDLL == nullptr )
	{
		ConMsg ("Can't record on dedicated server.\n");
		return;
	}	

	if ( args.ArgC() != 2 )
	{
		ConMsg ("_record <demoname>\n");
		return;
	}

	DemoRecord( args[ 1 ], true );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
static CDemoPlaybackParameters_t s_DemoPlaybackParams; // make sure these parameters are available throughout demo playback
void SetPlaybackParametersLockFirstPersonAccountID( uint32 nAccountID )
{
	s_DemoPlaybackParams.m_uiLockFirstPersonAccountID = nAccountID;
}


void CL_PlayDemo_f( const CCommand &passed_args )
{
	demoplayer->StopPlayback();
	
	// disconnect before loading demo, to avoid sometimes loading into game instead of demo
	GetBaseLocalClient().Disconnect( false );

	// need to re-tokenize the args without the default breakset
	// the default splits out and of {}(): into separate args along with splitting on spaces
	// that makes it impossible to rebuild a file path that has a mixture of those characters in them
	characterset_t breakset;
	CharacterSetBuild( &breakset, "" );
	CCommand args;
	args.Tokenize( passed_args.GetCommandString(), passed_args.Source(), &breakset );

	if ( args.ArgC() < 2 )
	{
		ConMsg ("playdemo <demoname> <steamid>: plays a demo file. If steamid is given, then play highlights of that player \n");
		return;
	}

	if ( !net_time && !NET_IsMultiplayer() )
	{
		ConMsg( "Deferring playdemo command!\n" );
		return;
	}

	int nEndNameArg = args.ArgC() - 1;

	int nStartRound = 0;
	const char *szCurArg = args[ nEndNameArg ];
	const char *szStartRoundPrefix = "startround:";
	if ( char* szStartRoundParam = V_strstr( szCurArg, szStartRoundPrefix ) )
	{
		szStartRoundParam += std::strlen( szStartRoundPrefix );
		nStartRound = V_atoi( szStartRoundParam );
		nEndNameArg--;
	}

	// first check if last arg is "lowlights" and set flag
	bool bLowlights = false;
	if ( V_stricmp( args[ nEndNameArg ], "lowlights" ) == 0 )
	{
		bLowlights = true;
		nEndNameArg--;
	}

	// then check the last (or next to last if last was lowlights) to get the player ID
	// player IDs  are numbers only, we just check for digits in all of it
	int nPlayerIDArg = nEndNameArg;

	for ( int i = 0; i < V_strlen( args[ nPlayerIDArg ] ); i++ )
	{
		if ( !V_isdigit( args[ nPlayerIDArg ][ 0 ] ) )
		{
			nPlayerIDArg = -1;
			break;
		}
	}
	if ( nPlayerIDArg != -1 )
	{
		nEndNameArg--;
	}
	else if ( bLowlights )
	{
		ConMsg( "Warning: lowlights argument given without valid player id, ignoring.\n" );
		bLowlights = false;
	}

	// now take all remaining args and build them back into a path (will be multiple args if it has spaces or contains a ':'
	char name[ MAX_OSPATH ];
	if ( nEndNameArg > 1 )
	{
		V_strcpy_safe( name, args[ 1 ] );
		for ( int i = 2; i <= nEndNameArg; i++ )
		{
			V_strcat_safe( name, " " );
			V_strcat_safe( name, args[ i ] );
		}
	}
	else
	{
		V_strcpy_safe( name, args[ 1 ] );
	}

	// see if there is a starting tick attached to the filename (filename@####)
	int nStartingTick = -1;
	char *pTemp = V_strstr( name, "@" );
	if ( pTemp != nullptr )
	{
		contract_assert( nStartRound == 0 ); // Don't specify both of these, start round will stomp
		nStartingTick = V_atoi(&pTemp[ 1 ]);
		if ( nStartingTick <= 0 )
		{
			nStartingTick = -1;
		}
		pTemp[0] = 0;
	}

	// set current demo player to client demo player
	g_pClientDemoPlayer->SetHltvSource( nullptr );

	if ( demoplayer->IsPlayingBack() )
	{
		demoplayer->StopPlayback();
	}

	// disconnect before loading demo, to avoid sometimes loading into game instead of demo
	GetBaseLocalClient().Disconnect( false );

	CDemoPlaybackParameters_t *pParams = nullptr;

	if ( nPlayerIDArg != -1 )
	{
		CPlayerId playerUID = CPlayerId( args[ nPlayerIDArg ] );
		demoplayer->SetHighlightXuid( playerUID.ConvertToUint64(), bLowlights );

		V_memset( &s_DemoPlaybackParams, 0, sizeof( s_DemoPlaybackParams ) );

		s_DemoPlaybackParams.m_uiHeaderPrefixLength = 0;
		s_DemoPlaybackParams.m_bAnonymousPlayerIdentity = false;
		s_DemoPlaybackParams.m_uiLockFirstPersonAccountID = playerUID.GetAccountID();
		s_DemoPlaybackParams.m_numRoundSkip = 0;
		s_DemoPlaybackParams.m_numRoundStop = 999;
		s_DemoPlaybackParams.m_bSkipWarmup = false;
		pParams = &s_DemoPlaybackParams;
	}
	else if ( nStartRound > 0 )
	{
		s_DemoPlaybackParams.m_uiHeaderPrefixLength = 0;
		s_DemoPlaybackParams.m_bAnonymousPlayerIdentity = false;
		s_DemoPlaybackParams.m_uiLockFirstPersonAccountID = 0;
		s_DemoPlaybackParams.m_numRoundSkip = nStartRound - 1; 
		s_DemoPlaybackParams.m_numRoundStop = 999;
		s_DemoPlaybackParams.m_bSkipWarmup = true;
		pParams = &s_DemoPlaybackParams;
		demoplayer->SetHighlightXuid( 0, false );
	}
	else
	{
		demoplayer->SetHighlightXuid( 0, false );
	}

	//
	// open the demo file
	//
	V_DefaultExtension( name, ".dem", sizeof( name ) );

	if ( g_pClientDemoPlayer->HasHltvSource() )
	{
		demoplayer->StopPlayback();
		g_pClientDemoPlayer->SetHltvSource( nullptr );
	}

	if ( g_pClientDemoPlayer->StartPlayback( name, false, pParams, nStartingTick ) )
	{
		// Remove extension
		char basename[ MAX_OSPATH ];
		V_StripExtension( name, basename, sizeof( basename ) );
		g_ClientDLL->OnDemoPlaybackStart( basename );
	}
	else
	{
		SCR_EndLoadingPlaque();
	}
}

void CL_ScanDemo_f(const CCommand &args)
{
	if (args.ArgC() < 2)
	{
		ConMsg("scandemo <demoname>: scans a demo file.\n");
		return;
	}

	// set current demo player to client demo player
	g_pClientDemoPlayer->SetHltvSource( nullptr );

	if (demoplayer->IsPlayingBack())
	{
		demoplayer->StopPlayback();
	}

	// disconnect before loading demo, to avoid sometimes loading into game instead of demo
	GetBaseLocalClient().Disconnect(false);

	demoplayer->SetHighlightXuid( 0, false );

	//
	// open the demo file
	//
	char name[MAX_OSPATH];
	V_strcpy_safe( name, args[ 1 ] );
	V_DefaultExtension( name, ".dem", sizeof( name ) );

	s_nMaxViewers = 0;
	s_nMaxExternalTotal = 0;
	s_nMaxExternalLinked = 0;
	s_nMaxCombinedViewers = 0;

	if ( demoplayer->ScanDemo( name, "hltv_status" ) )
	{
		// Remove extension
		char basename[ MAX_OSPATH ];
		V_StripExtension( name, basename, sizeof( basename ) );
		g_ClientDLL->OnDemoPlaybackStart( basename );
	}
	else
	{
		SCR_EndLoadingPlaque();
	}
}

void CL_ScanDemoDone( const char *pszMode )
{
	if ( V_strcasecmp( pszMode, "hltv_status" ) == 0 )
	{
		Msg( "Max GOTV Viewers: %d  Max External Viewers: %d  Max External Linked: %d Max Combined Viewers: %d \n", s_nMaxViewers, s_nMaxExternalTotal, s_nMaxExternalLinked, s_nMaxCombinedViewers );
	}

	demoplayer->StopPlayback();
	GetBaseLocalClient().Disconnect( false );
}

void CL_PlayOverwatchEvidence_f( const CCommand &args )
{
	if ( args.ArgC() != 3 )
	{
		DevMsg( "playoverwatchevidence syntax error.\n" );
		return;
	}

	//
	// Validate the header
	//
	char const *szCaseKey = args[1];
	char name[ MAX_OSPATH ];
	V_strcpy_safe( name, args[2] );

	if ( !g_pFullFileSystem->FileExists( name ) )
	{
		DevMsg( "playoverwatchevidence no file.\n" );
		return;
	}

	auto bufHeader = g_pFullFileSystem->ReadFile( name, nullptr, 128 );
	if ( !bufHeader )
	{
		DevMsg( "playoverwatchevidence read file error.\n" );
		return;
	}
	if ( bufHeader->size() != 128 )
	{
		DevMsg( "playoverwatchevidence header of invalid size.\n" );
		return;
	}

	static CDemoPlaybackParameters_t params; // make sure these parameters are available throughout demo playback
	V_memset( &params, 0, sizeof( params ) );
	params.m_uiHeaderPrefixLength = 128;
	if ( !g_ClientDLL->ValidateSignedEvidenceHeader( szCaseKey, bufHeader->data(), &params ) )
		return;

	// set current demo player to client demo player
	g_pClientDemoPlayer->SetHltvSource( nullptr );
	//
	// open the demo file
	//
	if ( g_pClientDemoPlayer->StartPlayback( name, false, &params ) )
	{
		// Remove extension
		char basename[ MAX_OSPATH ];
		V_StripExtension( name, basename, sizeof( basename ) );
		g_ClientDLL->OnDemoPlaybackStart( basename );
	}
	else
	{
		SCR_EndLoadingPlaque();
	}
}


void CL_TimeDemo_Helper( const char *pDemoName, const char *pStatsFileName, const char *pVProfStatsFileName )
{
	V_strncpy( g_pStatsFile, pStatsFileName ? pStatsFileName : "UNKNOWN", sizeof( g_pStatsFile ) );

	// set current demo player to client demo player
	g_pClientDemoPlayer->SetHltvSource( nullptr );

	// open the demo file
	char name[ MAX_OSPATH ];
	V_strcpy_safe(name, pDemoName );
	V_DefaultExtension( name, ".dem", sizeof( name ) );

	if( pVProfStatsFileName )
	{
		g_EngineStats.EnableVProfStatsRecording( pVProfStatsFileName );
	}

	if ( !g_pClientDemoPlayer->StartPlayback( name, true, nullptr ) )
	{
		SCR_EndLoadingPlaque();
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CL_TimeDemo_f( const CCommand &args )
{
	if ( args.ArgC() < 2 || args.ArgC() > 3 )
	{
		ConMsg ("timedemo <demoname> <optional stats.txt> : gets demo speeds, writing perf resutls to the optional stats.txt\n");
		return;
	}
	CL_TimeDemo_Helper( args[1], ( args.ArgC() >= 3 ) ? args[2] : nullptr, nullptr );
}

void CL_TimeDemo_VProfRecord_f( const CCommand &args )
{
	if ( args.ArgC() != 3  )
	{
		ConMsg ("timedemo_vprofrecord <demoname> <vprof stats filename> : gets demo speeds, recording perf data to a vprof stats file\n");
		return;
	}
	CL_TimeDemo_Helper( args[1], nullptr, args[2] );
}

void CL_TimeDemoQuit_f( const CCommand &args )
{
	demo_quitafterplayback.SetValue( 1 );
	CL_TimeDemo_f( args );
}

void CL_BenchFrame_f( const CCommand &args )
{
	if ( args.ArgC() != 4 )
	{
		ConMsg ("benchframe <demoname> <frame> <tgafilename>: takes a snapshot of a particular frame in a demo\n");
		return;
	}

	g_pClientDemoPlayer->SetBenchframe( std::max( 0, std::atoi( args[2] ) ), args[3] );

	s_bBenchframe = true;

	mat_norendering.SetValue( 1 );
	
	// set current demo player to client demo player
	g_pClientDemoPlayer->SetHltvSource( nullptr );
	
	// open the demo file
	char name[ MAX_OSPATH ];
	V_strcpy_safe(name, args[1] );
	V_DefaultExtension( name, ".dem", sizeof( name ) );

	if ( !g_pClientDemoPlayer->StartPlayback( name, true, nullptr ) )
	{
		SCR_EndLoadingPlaque();
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
static void vtune( const CCommand &args );
static ConCommand vtune_command( "vtune", vtune, "Controls VTune's sampling." );
static void vtune( const CCommand &args )
{
	if ( args.ArgC() != 2 )
	{
		ConMsg ("vtune \"pause\" | \"resume\" : Suspend or resume VTune's sampling.\n");
		return;
	}
	
	if( !V_strcasecmp( args[1], "pause" ) )
	{
		if(!vtune(false))
		{
			ConMsg("Failed to find \"VTPause()\" in \"vtuneapi.dll\".\n");
			return;
		}

		ConMsg("VTune sampling paused.\n");
	}

	else if( !V_strcasecmp( args[1], "resume" ) )
	{
		if(!vtune(true))
		{
			ConMsg("Failed to find \"VTResume()\" in \"vtuneapi.dll\".\n");
			return;
		}
		
		ConMsg("VTune sampling resumed.\n");
	}

	else
	{
		ConMsg("Unknown vtune option.\n");
	}

}


static int g_playdemo_CompletionFunc( const char *partial, char commands[ COMMAND_COMPLETION_MAXITEMS ][ COMMAND_COMPLETION_ITEM_LENGTH ] )
{
	static CBaseAutoCompleteFileList playdemoComplete( "playdemo", nullptr, "dem" );
	return playdemoComplete.AutoCompletionFunc( partial, commands );
}
static ConCommand playdemo_command( "playdemo", CL_PlayDemo_f, "Play a recorded demo file (.dem ).", 0, g_playdemo_CompletionFunc );
static int g_scandemo_CompletionFunc( const char *partial, char commands[ COMMAND_COMPLETION_MAXITEMS ][ COMMAND_COMPLETION_ITEM_LENGTH ] )
{
	static CBaseAutoCompleteFileList scandemoComplete( "scandemo", nullptr, "dem" );
	return scandemoComplete.AutoCompletionFunc( partial, commands );
}
static ConCommand scandemo_command( "scandemo", CL_ScanDemo_f, "Scan a recorded demo file (.dem ) for specific game events and dump data.", 0, g_scandemo_CompletionFunc );
void CL_PlayOverwatchEvidence_f( const CCommand &args );
static ConCommand playoverwatchevidence_command( "playoverwatchevidence", CL_PlayOverwatchEvidence_f, "Play evidence for an overwatch case.", FCVAR_HIDDEN );
void CL_PlayOverwatchEvidence_f( const CCommand &args );
static int g_timedemo_CompletionFunc( const char *partial, char commands[ COMMAND_COMPLETION_MAXITEMS ][ COMMAND_COMPLETION_ITEM_LENGTH ] )
{
	static CBaseAutoCompleteFileList timedemoComplete( "timedemo", nullptr, "dem" );
	return timedemoComplete.AutoCompletionFunc( partial, commands );
}
static ConCommand timedemo_command( "timedemo", CL_TimeDemo_f, "Play a demo and report performance info.", 0, g_timedemo_CompletionFunc );
static int g_timedemoquit_CompletionFunc( const char *partial, char commands[ COMMAND_COMPLETION_MAXITEMS ][ COMMAND_COMPLETION_ITEM_LENGTH ] )
{
	static CBaseAutoCompleteFileList timedemoquitComplete( "timedemoquit", nullptr, "dem" );
	return timedemoquitComplete.AutoCompletionFunc( partial, commands );
}
static ConCommand timedemoquit_command( "timedemoquit", CL_TimeDemoQuit_f, "Play a demo, report performance info, and then exit", 0, g_timedemoquit_CompletionFunc );
static int g_listdemo_CompletionFunc( const char *partial, char commands[ COMMAND_COMPLETION_MAXITEMS ][ COMMAND_COMPLETION_ITEM_LENGTH ] )
{
	static CBaseAutoCompleteFileList listdemoComplete( "listdemo", nullptr, "dem" );
	return listdemoComplete.AutoCompletionFunc( partial, commands );
}
static ConCommand listdemo_command( "listdemo", CL_ListDemo_f, "List demo file contents.", 0, g_listdemo_CompletionFunc );
static int g_benchframe_CompletionFunc( const char *partial, char commands[ COMMAND_COMPLETION_MAXITEMS ][ COMMAND_COMPLETION_ITEM_LENGTH ] )
{
	static CBaseAutoCompleteFileList benchframeComplete( "benchframe", nullptr, "dem" );
	return benchframeComplete.AutoCompletionFunc( partial, commands );
}
static ConCommand benchframe_command( "benchframe", CL_BenchFrame_f, "Takes a snapshot of a particular frame in a time demo.", 0, g_benchframe_CompletionFunc );
static int g_timedemo_vprofrecord_CompletionFunc( const char *partial, char commands[ COMMAND_COMPLETION_MAXITEMS ][ COMMAND_COMPLETION_ITEM_LENGTH ] )
{
	static CBaseAutoCompleteFileList timedemo_vprofrecordComplete( "timedemo_vprofrecord", nullptr, "dem" );
	return timedemo_vprofrecordComplete.AutoCompletionFunc( partial, commands );
}
static ConCommand timedemo_vprofrecord_command( "timedemo_vprofrecord", CL_TimeDemo_VProfRecord_f, "Play a demo and report performance info.  Also record vprof data for the span of the demo", 0, g_timedemo_vprofrecord_CompletionFunc );


static void demo_pause( const CCommand &args );
static ConCommand demo_pause_command( "demo_pause", demo_pause, "Pauses demo playback." );
static void demo_pause( const CCommand &args )
{
	float seconds = -1.0;

	if ( args.ArgC() == 2 )
	{
		seconds = std::atof( args[1] );
	}

	demoplayer->PausePlayback( seconds );
}

static void demo_resume( const CCommand &args );
static ConCommand demo_resume_command( "demo_resume", demo_resume, "Resumes demo playback." );
static void demo_resume( const CCommand &args )
{
	demoplayer->ResumePlayback();
}

static void demo_togglepause( const CCommand &args );
static ConCommand demo_togglepause_command( "demo_togglepause", demo_togglepause, "Toggles demo playback." );
static void demo_togglepause( const CCommand &args )
{
	if ( !demoplayer->IsPlayingBack() )
		return;
	
	if ( demoplayer->IsPlaybackPaused() )
	{
		demoplayer->ResumePlayback();
	}
	else
	{
		demoplayer->PausePlayback( -1 );
	}
}

static void demo_goto( const CCommand &args );
static ConCommand demo_goto_command( "demo_goto", demo_goto, "Skips to location in demo." );
static void demo_goto( const CCommand &args )
{
	bool bRelative = false;
	bool bPause = false;

	if ( args.ArgC() < 2 )
	{
		Msg( "Syntax: demo_goto <tick> [relative] [pause]\n" );
		Msg( "  eg: 'demo_gototick 6666' or 'demo_gototick 25%' or 'demo_gototick 42min'\n" );

		if ( demoplayer && demoplayer->IsPlayingBack() )
		{
			CDemoFile *pDemoStream = demoplayer->GetDemoStream();
			float flTotalTime = TICKS_TO_TIME( pDemoStream->GetTotalTicks() ) / 60.0f;

			Msg( "  Currently playing %d of %d ticks. Minutes:%.2f File:%s\n",
				demoplayer->GetPlaybackTick(), pDemoStream->GetTotalTicks(),
				flTotalTime, pDemoStream->GetUrl() );
		}
		return;
	}

	int iArg = 1;
	const char *strTick = args[ iArg++ ];
	int nTick = std::atoi( strTick );

	// If they gave us "50%" or "50 %", then head to percentage of the file.
	bool bIsPct = !!std::strchr( strTick, '%' );
	bool bIsMinutes = !!strchr( strTick, 'm' );
	if ( !bIsPct && ( args[ iArg ][ 0 ] == '%' ) )
	{
		iArg++;
		bIsPct = true;
	}
	else if ( !bIsMinutes && ( args[ iArg ][ 0 ] == 'm' ) )
	{
		iArg++;
		bIsMinutes = true;
	}

	if ( bIsPct )
	{
		nTick = Clamp( nTick, 0, 100 ) * demoplayer->GetDemoStream()->GetTotalTicks() / 100;
	}
	else if ( bIsMinutes )
	{
		nTick = Clamp( 60 * TIME_TO_TICKS( nTick ), 0, demoplayer->GetDemoStream()->GetTotalTicks() - 100 );
	}

	for ( ; iArg < args.ArgC(); iArg++ )
	{
		switch ( std::toupper( args[ iArg ][ 0 ] ) )
		{
		case 'R':
			bRelative = true;
			break;
		case 'P':
			bPause = true;
			break;
		}
	}

	demoplayer->SkipToTick( nTick, bRelative, bPause );
}

static void demo_gototick( const CCommand &args );
static ConCommand demo_gototick_command( "demo_gototick", demo_gototick, "Skips to a tick in demo." );
static void demo_gototick( const CCommand &args )
{
	demo_goto( args );
}

static void demo_info( const CCommand &args );
static ConCommand demo_info_command( "demo_info", demo_info, "Print information about currently playing demo." );
static void demo_info( const CCommand &args )
{
	if ( !demoplayer->IsPlayingBack() )
	{
		Msg( "Error - Not currently playing back a demo.\n" );
		return;
	}

	ConMsg("Demo contents for %s:\n", demoplayer->GetDemoStream()->GetUrl());
}
static void demo_timescale( const CCommand &args );
static ConCommand demo_timescale_command( "demo_timescale", demo_timescale, "Sets demo replay speed." );
static void demo_timescale( const CCommand &args )
{
	float fScale = 1.0f;

	if ( args.ArgC() == 2 )
	{
		fScale = std::atof( args[1] );
		fScale = clamp( fScale, 0.0f, 100.0f );
	}

	demoplayer->SetPlaybackTimeScale( fScale );
}

static void demo_listimportantticks( const CCommand &args );
static ConCommand demo_listimportantticks_command( "demo_listimportantticks", demo_listimportantticks, "List all important ticks in the demo." );
static void demo_listimportantticks( const CCommand &args )
{
	demoplayer->ListImportantTicks();
}

static void demo_listhighlights( const CCommand &args );
static ConCommand demo_listhighlights_command( "demo_listhighlights", demo_listhighlights, "List all highlights data for the demo." );
static void demo_listhighlights( const CCommand &args )
{
	demoplayer->ListHighlightData();
}

bool CDemoPlayer::OverrideView( democmdinfo_t& info )
{
	return false;
}

void CDemoPlayer::ResetDemoInterpolation( void )
{
	if ( m_pHltvSource )
		return;

	m_bResetInterpolation = true;
}
