// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

// Purpose: baseclientstate.cpp: implementation of the CClientState class.

// main precompiled header for client files

import ks.core.basetypes;
import ks.core.cmdline;
import ks.core.color;
import ks.core.dbg;
import ks.core.platform;
import ks.core.random;
import ks.core.threadtools;
import ks.core.types;
import ks.core.vprof;
import ks.core.wchartypes;
import ks.math.mathlib;
import ks.math.ssemath;
import ks.platform;
import ks.tier1.bitbuf;
import ks.tier1.byte_reader;
import ks.tier1.byte_writer;
import ks.tier1.checksum_crc;
import ks.tier1.convar;
import ks.tier1.cvar;
import ks.tier1.iconvar;
import ks.tier1.icvar;
import ks.tier1.interfaces;
import ks.tier1.keyvalues;
import ks.tier1.kvpacker;
import ks.tier1.map_ops;
import ks.tier1.netadr;
import ks.tier1.ns_address;
import ks.tier1.string_ops;
import ks.tier1.strtools;
import ks.tier1.timeutils;
import ks.tier1.uniqueid;
import ks.tier1.vector_ops;

#include "common.h"

#include "cmd.h"
#include "protocol.h"
#include "render.h"


#include "screen.h"


#include "cdll_engine_int.h"
#include "client_class.h"
#include "client.h"
#include "cl_main.h"

#include "demo.h"
#include "host_state.h"
#include "host.h"
#include "filesystem.h"
#include "filesystem_engine.h"

#ifndef DEDICATED
#include "engineui.h"
#include "localize/ilocalize.h"
#endif
#include "baseclientstate.h"
#include "inetchannel.h"
#include "netmessages.h"
#include "proto_oob.h"
#include "dt_recv_eng.h"
#include "host_cmd.h"
#include "GameEventManager.h"
#include "cl_rcon.h"
#ifndef DEDICATED
#include "cl_pluginhelpers.h"
#include "cdll_engine_int.h"
#endif
#include "snd_audio_source.h"
#include "server.h"
#include "serializedentity.h"
#include "checksum_engine.h"

#include "matchmaking/imatchframework.h"
#include "mathlib/IceKey.H"
#include "hltvserver.h"
import std;
import std.compat;

#include "eiface.h"
#include "modelloader.h"
#include "cl_demo.h"


ConVar cl_teammate_color_1( "cl_teammate_color_1", "240 243 32" );
ConVar cl_teammate_color_2( "cl_teammate_color_2", "150 34 223" );
ConVar cl_teammate_color_3( "cl_teammate_color_3", "0 165 90" );
ConVar cl_teammate_color_4( "cl_teammate_color_4", "92 168 255" );
ConVar cl_teammate_color_5( "cl_teammate_color_5", "255 155 37" );


extern IVEngineClient *engineClient;
// ---------------------------------------------------------------------------------------- //
static void SendClanTag( const char *pTag, const char *pName )
{
	KeyValues *kv = new KeyValues( "ClanTagChanged" );
	kv->SetString( "tag", pTag );
	kv->SetString( "name", pName );
	engineClient->ServerCmdKeyValues( kv );
}

// ---------------------------------------------------------------------------------------- //
void CL_ClanIdChanged( ConVar *pConVar, const char *pOldString, float flOldValue )
{
	// Get the clan ID we're trying to select
	ConVarRef var( pConVar );
	uint32 newId = var.GetInt();
	if ( newId == 0 )
	{
		// Default value, equates to no tag
		SendClanTag( "", "" );
		return;
	}


	// Couldn't validate the ID, so clear to the default (no tag)
	var.SetValue( 0 );
}

ConVar	cl_resend	( "cl_resend", "2", FCVAR_RELEASE, "Delay in seconds before the client will resend the 'connect' attempt", true, CL_MIN_RESEND_TIME, true, CL_MAX_RESEND_TIME );
ConVar	cl_resend_timeout	( "cl_resend_timeout", "60", FCVAR_RELEASE, "Total time allowed for the client to resend the 'connect' attempt", true, CL_MIN_RESEND_TIME, true, 1000 * CL_MAX_RESEND_TIME );
ConVar	cl_name		( "name","unnamed", FCVAR_ARCHIVE | FCVAR_USERINFO | FCVAR_SS | FCVAR_PRINTABLEONLY | FCVAR_SERVER_CAN_EXECUTE, "Current user name" );
ConVar	password	( "password", "", FCVAR_ARCHIVE | FCVAR_SERVER_CANNOT_QUERY | FCVAR_DONTRECORD, "Current server access password" );
static ConVar cl_interpolate( "cl_interpolate", "1", FCVAR_RELEASE, "Enables or disables interpolation on listen servers or during demo playback" );
ConVar  cl_clanid( "cl_clanid", "0", FCVAR_ARCHIVE | FCVAR_USERINFO | FCVAR_HIDDEN, "Current clan ID for name decoration", CL_ClanIdChanged );
ConVar  cl_color( "cl_color", "0", FCVAR_ARCHIVE | FCVAR_USERINFO, "Preferred teammate color", true, 0, true, 4 );
ConVar  cl_decryptdata_key( "cl_decryptdata_key", "", FCVAR_RELEASE, "Key to decrypt encrypted GOTV messages" );
ConVar  cl_decryptdata_key_pub( "cl_decryptdata_key_pub", "", FCVAR_RELEASE, "Key to decrypt public encrypted GOTV messages" );
ConVar	cl_hideserverip( "cl_hideserverip", "0", FCVAR_RELEASE, "If set to 1, server IPs will be hidden in the console (except when you type 'status')" );


static ConVar cl_failremoteconnections( "cl_failremoteconnections", "0", FCVAR_DEVELOPMENTONLY, "Force connection attempts to time out" );

static uint32 GetPrivateIPDelayMsecs()
{
	// Lesser of 1/2 cl_resend interval or 1000 msecs
	float flSeconds = clamp( cl_resend.GetFloat() * 0.5f, 0.0f, 1.0f );

	return (uint32)( flSeconds * 1000.0f );
}

// ---------------------------------------------------------------------------------------- //
// C_ServerClassInfo implementation.
// ---------------------------------------------------------------------------------------- //

C_ServerClassInfo::C_ServerClassInfo()
{
	m_ClassName = nullptr;
	m_DatatableName = nullptr;
	m_InstanceBaselineIndex = INVALID_STRING_INDEX;
}

C_ServerClassInfo::~C_ServerClassInfo()
{
	delete [] m_ClassName;
	delete [] m_DatatableName;
}

// ---------------------------------------------------------------------------------------- //
// Server messaging helpers
// ---------------------------------------------------------------------------------------- //

CServerMsg::CServerMsg( Kind_t kind, CClientState *pParent, IMatchAsyncOperationCallback *pCallback, 
	const ns_address& serverAdr, int socket, uint32 maxAttempts, double timeout ):
	IMatchAsyncOperation( kind ), m_pParent( pParent )
{
	m_eState = AOS_RUNNING;
	m_pCallback = pCallback;
	m_serverAdr = serverAdr;
	m_socket = socket;
	m_lastMsgSendTime = 0.0;
	m_timeOut = timeout;
	m_maxAttempts = maxAttempts;
	m_numAttempts = 0;
	m_result = 0;
}

void CServerMsg::Update()
{
	if ( m_eState != AOS_RUNNING )
	{
		return;
	}

	double dt = net_time - m_lastMsgSendTime;

	if ( dt < m_timeOut )
	{
		return;
	}

	if ( m_numAttempts >= m_maxAttempts )
	{
		// Failed to receive a reply
		m_eState = AOS_FAILED;
		(*m_pCallback)( this );
	}
	else
	{
		m_lastToken = RandomInt( std::numeric_limits<int>::min(), std::numeric_limits<int>::max() );
		SendMsg( m_serverAdr, m_socket, m_lastToken );
		m_lastMsgSendTime = net_time;
		m_numAttempts++;
	}
}

bool CServerMsg::IsValidResponse( const ns_address&  from, uint32 token )
{
	if ( GetState() != AOS_RUNNING )
	{
		// We are not expecting any responses
		return false;
	}

	if ( !from.CompareAdr(GetServerAddr()) )
	{
		// Not expecting a response from this address
		return false;
	}

	if ( token != GetLastToken() )
	{
		// This response is not for the last message sent
		return false;
	}

	return true;
}

void CServerMsg::ResponseReceived( uint64 result )
{
	if ( GetState() == AOS_RUNNING )
	{
		m_eState = AOS_SUCCEEDED;
		m_result = result;
		(*m_pCallback)( this );
	}
}

extern ConVar			sv_mmqueue_reservation_timeout;
extern ConVar			sv_mmqueue_reservation_extended_timeout;

CServerMsg_CheckReservation::CServerMsg_CheckReservation( CClientState *pParent, IMatchAsyncOperationCallback *pCallback, 
	const ns_address &serverAdr, int socket, uint64 reservationCookie, uint32 uiReservationStage ) :
	CServerMsg( KIND_CHECK_RESERVATION, pParent, pCallback, serverAdr, socket, (uiReservationStage > 1) ? sv_mmqueue_reservation_extended_timeout.GetInt() : sv_mmqueue_reservation_timeout.GetInt(), 1.0 )	// Try as many times as server reservation seconds
{
	m_reservationCookie = reservationCookie;
	m_uiReservationStage = uiReservationStage;
}

void CServerMsg_CheckReservation::ReleaseImpl()
{
	if ( m_pParent )
		ks::swap_erase_first( m_pParent->m_arrSvReservationCheck, this );
	delete this;
}

void CServerMsg_CheckReservation::SendMsgImpl( const ns_address &serverAdr, int socket, uint32 token )
{

	// send the reservation message
	char	buffer[64];
	bf_write msg(buffer,sizeof(buffer));

	msg.WriteLong( CONNECTIONLESS_HEADER );
	msg.WriteByte( A2S_RESERVE_CHECK );
	msg.WriteLong( GetHostVersion() );
	msg.WriteLong( token );
	msg.WriteLong( m_uiReservationStage );
	msg.WriteLongLong( m_reservationCookie );
	msg.WriteLongLong( 0ull );

	NET_SendPacket( nullptr, socket, serverAdr, msg.GetData(), msg.GetNumBytesWritten() );
}

void CServerMsg_CheckReservation::ResponseReceived( const ns_address &from, bf_read &msg, int32 hostVersion, uint32 token )
{
	if ( hostVersion != GetHostVersion() )
		return;

	if ( !IsValidResponse( from, token ) )
		return;

	uint32 uiReservationStage = msg.ReadLong();
	int numPlayersAwaiting = msg.ReadByte();
	if ( numPlayersAwaiting == 0 )
	{
		DevMsg( "Server confirmed all players reservation%u\n", uiReservationStage );
		CServerMsg::ResponseReceived( numPlayersAwaiting );
	}
	else
	{
		DevMsg( "Server reservation%u is awaiting %d\n", uiReservationStage, numPlayersAwaiting );

		if ( 0x7F == numPlayersAwaiting )
		{
			// Failed to receive a reply
			m_eState = AOS_FAILED;
			(*m_pCallback)( this );
		}
		else
		{
			m_result = numPlayersAwaiting;
			(*m_pCallback)( this ); // we remain in AOS_RUNNING, just notify the callback
		}
	}
}

CServerMsg_Ping::CServerMsg_Ping( CClientState *pParent, IMatchAsyncOperationCallback *pCallback, const ns_address &serverAdr, int socket ) :
	CServerMsg( KIND_SERVER_PING, pParent, pCallback, serverAdr, socket, 3, 5.0 )
{
	m_timeLastMsgSent = 0.0;
}

void CServerMsg_Ping::ReleaseImpl()
{
	if ( m_pParent )
		ks::swap_erase_first( m_pParent->m_arrSvPing, this );
	delete this;
}

void CServerMsg_Ping::SendMsgImpl( const ns_address &serverAdr, int socket, uint32 token )
{
	m_timeLastMsgSent = net_time;

	char	buffer[64];
	bf_write msg(buffer,sizeof(buffer));

	msg.WriteLong( CONNECTIONLESS_HEADER );
	msg.WriteByte( A2S_PING );
	msg.WriteLong( GetHostVersion() );
	msg.WriteLong( token );

	DevMsg( "Pinging %s\n", ns_address_render( serverAdr ).String() );
	NET_SendPacket( nullptr, socket, serverAdr, msg.GetData(), msg.GetNumBytesWritten() );
}

void CServerMsg_Ping::ResponseReceived( const ns_address& from, bf_read &msg, int32 hostVersion, uint32 token )
{
	if ( hostVersion != GetHostVersion() )
		return;

	if ( !IsValidResponse( from, token ) )
		return;

	double dt = net_time - m_timeLastMsgSent;
	uint64 result = (uint64)( dt * 1000 );
	CServerMsg::ResponseReceived( result );
}

// ---------------------------------------------------------------------------------------- //
// C_ServerClassInfo implementation.
// ---------------------------------------------------------------------------------------- //

CClientState::CClientState( state_kind_t kind, CHLTVServer *pHltvServer )
	: m_state_kind( kind )
{
	m_bSplitScreenUser = false;
	m_Socket = NS_CLIENT;
	m_pServerClasses = nullptr;
	m_StringTableContainer = nullptr;
	m_NetChannel = nullptr;
	m_nSignonState = SIGNONSTATE_NONE;
	m_nChallengeNr = 0;
	m_flConnectTime = 0;
	m_nRetryNumber = 0;
	m_nRetryMax = CL_CONNECTION_RETRIES;
	m_nServerCount = 0;
	m_nCurrentSequence = 0;
	m_nDeltaTick = 0;
	m_bPaused = 0;
	m_nViewEntity = 0;
	m_nPlayerSlot = 0;
	m_nSplitScreenSlot = 0;
	m_nMaxClients = 0;
	m_nNumPlayersToConnect = 1;
	V_memset( m_pEntityBaselines, 0, sizeof( m_pEntityBaselines ) );
	m_nServerClasses = 0;
	m_nServerClassBits = 0;
	m_flNextCmdTime = -1.0f;
	V_memset( m_szLevelName, 0, sizeof( m_szLevelName ) );
	V_memset( m_szLevelNameShort, 0, sizeof( m_szLevelNameShort ) );
	V_memset( m_szLastLevelNameShort, 0, sizeof( m_szLevelNameShort ) );
	m_iEncryptionKeySize = 0;
	V_memset( m_szEncryptionKey, 0, sizeof( m_szEncryptionKey ) );

	m_bRestrictServerCommands = true;
	m_bRestrictClientCommands = true;
	m_bServerConnectionRedirect = false;
	m_bServerInfoProcessed = false;
	m_nServerProtocolVersion = 0;
	m_nServerInfoMsgProtocol = 0;

	m_pServerReservationOperation = nullptr;
	m_pServerReservationCallback = nullptr;
	m_flReservationMsgSendTime = 0;
	m_nReservationMsgRetryNumber = 0;
	m_bEnteredPassword = false;
	m_bWaitingForPassword = false;
	m_nServerReservationCookie = 0;
	m_pKVGameSettings = nullptr;

	if ( kind == state_kind_t::hltv )
		hltv_Init( pHltvServer );
	else
		game_Init();
}

CClientState::~CClientState()
{
	if ( m_state_kind == state_kind_t::game )
		game_Destroy();

	if ( m_pKVGameSettings )
	{
		m_pKVGameSettings->deleteThis();
		m_pKVGameSettings = nullptr;
	}

	for ( auto &[index, handle] : m_BaselineHandles )
	{
		g_pSerializedEntities->ReleaseSerializedEntity( handle );
	}
	m_BaselineHandles.clear();
}

void CClientState::ClearBase( void )
{
	m_nServerCount = -1;
	m_nDeltaTick = -1;
	
	m_ClockDriftMgr.Clear();

	m_nCurrentSequence = 0;
	m_nServerClasses = 0;
	m_nServerClassBits = 0;
	m_nPlayerSlot = 0;
	m_nSplitScreenSlot = 0;
	m_szLevelName[0] = 0;
	m_nMaxClients = 0;
	// m_nNumPlayersToConnect = 1; <-- when clearing state we need to preserve num players to properly "reconnect" to the server

	// Need to cache off the name of the current map before clearing it so we can use when doing a memory flush.
	if ( m_szLevelNameShort[0] )
	{
		V_strncpy( m_szLastLevelNameShort, m_szLevelNameShort, sizeof( m_szLastLevelNameShort ) );
	}
	m_szLevelNameShort[ 0 ] = 0;

	if ( m_pServerClasses )
	{
		delete[] m_pServerClasses;
		m_pServerClasses = nullptr;
	}

	if ( m_StringTableContainer  )
	{
		m_StringTableContainer->RemoveAllTables();
	
		m_StringTableContainer = nullptr;
	}

	FreeEntityBaselines();

	if ( !m_bSplitScreenUser )
	{
		RecvTable_Term( false );
	}

	if ( m_NetChannel ) 
		m_NetChannel->Reset();
	
	m_bPaused = 0;
	m_nViewEntity = 0;
	m_nChallengeNr = 0;
	m_flConnectTime = 0.0f;

	m_bServerInfoProcessed = false;
	m_nServerProtocolVersion = 0;
	m_nServerInfoMsgProtocol = 0;

	// Free all avatar data
	m_mapPlayerAvatarData.clear();
}

void CClientState::FileReceivedBase( const char * fileName, unsigned int transferID, bool bIsReplayDemoFile )
{
	ConMsg( "CClientState::FileReceived: %s.\n", fileName );
}

void CClientState::FileDeniedBase(const char *fileName, unsigned int transferID, bool bIsReplayDemoFile )
{
	ConMsg( "CClientState::FileDenied: %s.\n", fileName );
}

void CClientState::FileRequestedBase(const char *fileName, unsigned int transferID, bool bIsReplayDemoFile )
{
	ConMsg( "File '%s' requested from %s.\n", fileName, m_NetChannel->GetAddress() );

	m_NetChannel->SendFile( fileName, transferID, bIsReplayDemoFile ); // CClientState always sends file
}

void CClientState::FileSent(const char *fileName, unsigned int transferID, bool bIsReplayDemoFile )
{
	ConMsg( "File '%s' sent.\n", fileName );
}


void CClientState::ConnectionStartBase(INetChannel *chan)
{
	m_NETMsgTick.Bind< CNETMsg_Tick_t >( chan, std::bind_front( &CClientState::NETMsg_Tick, this ) );
	m_NETMsgStringCmd.Bind< CNETMsg_StringCmd_t >( chan, std::bind_front( &CClientState::NETMsg_StringCmd, this ) );
	m_NETMsgSignonState.Bind< CNETMsg_SignonState_t >( chan, std::bind_front( &CClientState::NETMsg_SignonState, this ) );
	m_NETMsgSetConVar.Bind< CNETMsg_SetConVar_t >( chan, std::bind_front( &CClientState::NETMsg_SetConVar, this ) );
	m_NETMsgPlayerAvatarData.Bind< CNETMsg_PlayerAvatarData_t >( chan, std::bind_front( &CClientState::NETMsg_PlayerAvatarData, this ) );
	
	m_SVCMsgServerInfo.Bind< CSVCMsg_ServerInfo_t >( chan, std::bind_front( &CClientState::SVCMsg_ServerInfo, this ) );
	m_SVCMsgClassInfo.Bind< CSVCMsg_ClassInfo_t >( chan, std::bind_front( &CClientState::SVCMsg_ClassInfo, this ) );
	m_SVCMsgSendTable.Bind< CSVCMsg_SendTable_t >( chan, std::bind_front( &CClientState::SVCMsg_SendTable, this ) );
	m_SVCMsgCmdKeyValues.Bind< CSVCMsg_CmdKeyValues_t>( chan, std::bind_front( &CClientState::SVCMsg_CmdKeyValues, this ) );
	m_SVCMsg_EncryptedData.Bind< CSVCMsg_EncryptedData_t>( chan, std::bind_front( &CClientState::SVCMsg_EncryptedData, this ) );
	m_SVCMsgPrint.Bind< CSVCMsg_Print_t >( chan, std::bind_front( &CClientState::SVCMsg_Print, this ) );
	m_SVCMsgSetPause.Bind< CSVCMsg_SetPause_t >( chan, std::bind_front( &CClientState::SVCMsg_SetPause, this ) );
	m_SVCMsgSetView.Bind< CSVCMsg_SetView_t >( chan, std::bind_front( &CClientState::SVCMsg_SetView, this ) );
	m_SVCMsgCreateStringTable.Bind< CSVCMsg_CreateStringTable_t >( chan, std::bind_front( &CClientState::SVCMsg_CreateStringTable, this ) );
	m_SVCMsgUpdateStringTable.Bind< CSVCMsg_UpdateStringTable_t >( chan, std::bind_front( &CClientState::SVCMsg_UpdateStringTable, this ) );
	m_SVCMsgVoiceInit.Bind< CSVCMsg_VoiceInit_t >( chan, std::bind_front( &CClientState::SVCMsg_VoiceInit, this ) );
	m_SVCMsgVoiceData.Bind< CSVCMsg_VoiceData_t >( chan, std::bind_front( &CClientState::SVCMsg_VoiceData, this ) );	
	m_SVCMsgFixAngle.Bind< CSVCMsg_FixAngle_t >( chan, std::bind_front( &CClientState::SVCMsg_FixAngle, this ) );
	m_SVCMsgPrefetch.Bind< CSVCMsg_Prefetch_t >( chan, std::bind_front( &CClientState::SVCMsg_Prefetch, this ) );
	m_SVCMsgCrosshairAngle.Bind< CSVCMsg_CrosshairAngle_t >( chan, std::bind_front( &CClientState::SVCMsg_CrosshairAngle, this ) );
	m_SVCMsgBSPDecal.Bind< CSVCMsg_BSPDecal_t >( chan, std::bind_front( &CClientState::SVCMsg_BSPDecal, this ) );
	m_SVCMsgSplitScreen.Bind< CSVCMsg_SplitScreen_t >( chan, std::bind_front( &CClientState::SVCMsg_SplitScreen, this ) );
	m_SVCMsgGetCvarValue.Bind< CSVCMsg_GetCvarValue_t >( chan, std::bind_front( &CClientState::SVCMsg_GetCvarValue, this ) );
	m_SVCMsgMenu.Bind< CSVCMsg_Menu_t >( chan, std::bind_front( &CClientState::SVCMsg_Menu, this ) );
	m_SVCMsgUserMessage.Bind< CSVCMsg_UserMessage_t >( chan, std::bind_front( &CClientState::SVCMsg_UserMessage, this ) );
	m_SVCMsgPaintmapData.Bind< CSVCMsg_PaintmapData_t >( chan, std::bind_front( &CClientState::SVCMsg_PaintmapData, this ) );
	m_SVCMsgGameEvent.Bind< CSVCMsg_GameEvent_t >( chan, std::bind_front( &CClientState::SVCMsg_GameEvent, this ) );
	m_SVCMsgGameEventList.Bind< CSVCMsg_GameEventList_t >( chan, std::bind_front( &CClientState::SVCMsg_GameEventList, this ) );
	m_SVCMsgTempEntities.Bind< CSVCMsg_TempEntities_t >( chan, std::bind_front( &CClientState::SVCMsg_TempEntities, this ) );
	m_SVCMsgPacketEntities.Bind< CSVCMsg_PacketEntities_t >( chan, std::bind_front( &CClientState::SVCMsg_PacketEntities, this ) );
	m_SVCMsgSounds.Bind< CSVCMsg_Sounds_t >( chan, std::bind_front( &CClientState::SVCMsg_Sounds, this ) );
	m_SVCMsgEntityMsg.Bind< CSVCMsg_EntityMsg_t >( chan, std::bind_front( &CClientState::SVCMsg_EntityMsg, this ) );	
}

void CClientState::ConnectionStopBase( )
{
	m_NETMsgTick.Unbind();
	m_NETMsgStringCmd.Unbind();
	m_NETMsgSignonState.Unbind();
	m_NETMsgSetConVar.Unbind();
	m_NETMsgPlayerAvatarData.Unbind();

	m_SVCMsgServerInfo.Unbind();
	m_SVCMsgClassInfo.Unbind();
	m_SVCMsgSendTable.Unbind();
	m_SVCMsgCmdKeyValues.Unbind();
	m_SVCMsg_EncryptedData.Unbind();
	m_SVCMsgPrint.Unbind();
	m_SVCMsgSetPause.Unbind();
	m_SVCMsgSetView.Unbind();
	m_SVCMsgCreateStringTable.Unbind();
	m_SVCMsgUpdateStringTable.Unbind();
	m_SVCMsgVoiceInit.Unbind();
	m_SVCMsgVoiceData.Unbind();
	m_SVCMsgFixAngle.Unbind();
	m_SVCMsgPrefetch.Unbind();
	m_SVCMsgCrosshairAngle.Unbind();
	m_SVCMsgBSPDecal.Unbind();
	m_SVCMsgSplitScreen.Unbind();
	m_SVCMsgGetCvarValue.Unbind();
	m_SVCMsgMenu.Unbind();
	m_SVCMsgUserMessage.Unbind();
	m_SVCMsgPaintmapData.Unbind();
	m_SVCMsgGameEvent.Unbind();
	m_SVCMsgGameEventList.Unbind();
	m_SVCMsgTempEntities.Unbind();
	m_SVCMsgPacketEntities.Unbind();
	m_SVCMsgSounds.Unbind();
	m_SVCMsgEntityMsg.Unbind();
}
void CClientState::ConnectionClosingBase( const char *reason )
{
	ConMsg( "Disconnect: %s.\n", reason?reason:"unknown reason" );
	Disconnect();
}

//-----------------------------------------------------------------------------
// Purpose: A svc_signonnum has been received, perform a client side setup
// Output : void CL_SignonReply
//-----------------------------------------------------------------------------
bool CClientState::SetSignonStateBase ( int state, int count, const ks::net::CNETMsg_SignonState *msg )
{
	//	ConDMsg ("CL_SignonReply: %i\n", GetBaseLocalClient().signon);

	if ( state < SIGNONSTATE_NONE || state > SIGNONSTATE_CHANGELEVEL )
	{
		ConMsg ("Received signon %i when at %i\n", state, m_nSignonState );
		contract_assert( 0 );
		return false;
	}

	if ( (state > SIGNONSTATE_CONNECTED) &&	(state <= m_nSignonState) && !m_NetChannel->IsPlayback() )
	{
		ConMsg ("Received signon %i when at %i\n", state, m_nSignonState);
		contract_assert( 0 );
		return false;
	}

	if ( (count != m_nServerCount) && (count != -1) && (m_nServerCount != -1) && !m_NetChannel->IsPlayback() )
	{
		ConMsg ("Received wrong spawn count %i when at %i\n", count, m_nServerCount );
		contract_assert( 0 );
		return false;
	}

	if ( m_nSignonState < SIGNONSTATE_CONNECTED && state >= SIGNONSTATE_CONNECTED )
	{
		// Reset direct connect lobby once client is in game
		m_DirectConnectLobby = DirectConnectLobby_t();

	}

	m_nSignonState = state;
	return true;
}

//-----------------------------------------------------------------------------
// Purpose: called by CL_Connect and CL_CheckResend
// If we are in ca_connecting state and we have gotten a challenge
//   response before the timeout, send another "connect" request.
// Output : void CL_SendConnectPacket
//-----------------------------------------------------------------------------
void CClientState::SendConnectPacket ( const ns_address &netAdrRemote, int challengeNr, int authProtocol )
{
	COM_TimestampedLog( "SendConnectPacket" );

	if ( !netAdrRemote.IsLoopback() )
	{
		bool bFound = m_Remote.IsAddressInList( netAdrRemote );
		if ( !bFound )
		{
			Warning( "Sending connect packet to unexpected address %s\n", ns_address_render( netAdrRemote ).String() );
		}
	}

	const char *CDKey = "NOCDKEY";
	
	char		msg_buffer[MAX_ROUTABLE_PAYLOAD * 2];
	bf_write	msg( msg_buffer, sizeof(msg_buffer) );

	msg.WriteLong( CONNECTIONLESS_HEADER );
	msg.WriteByte( C2S_CONNECT );
	msg.WriteLong( m_nServerProtocolVersion ? m_nServerProtocolVersion : GetHostVersion() ); // fake to the server as the client with matching version, validate later
	msg.WriteLong( authProtocol );
	msg.WriteLong( challengeNr );
	// msg.WriteString( GetClientName() );	// Name
	msg.WriteString( "" );	// Server can find the name in FCVAR_USERINFO block, save on connectionless packet size
	msg.WriteString( password.GetString() );		// password

	//Send player info for main player and split screen players
	msg.WriteByte( m_nNumPlayersToConnect );
	int numBytesPacketHeader = msg.GetNumBytesWritten();
	for( int playerCount = 0; playerCount < m_nNumPlayersToConnect; ++playerCount )
	{
		CCLCMsg_SplitPlayerConnect_t splitMsg;
		Host_BuildUserInfoUpdateMessage( playerCount, &splitMsg.convars.mut(), false );
		if ( m_state_kind == state_kind_t::hltv )
		{
			SetLocalInfoConvarsForUpstreamConnection( splitMsg.convars.mut(), true );
		}
#ifdef _DEBUG
		for ( int ii = 0; ii < splitMsg.convars->cvars.size(); ++ ii )
		{
			ks::net::CMsg_CVars::CVar cvinfo( splitMsg.convars->cvars[ ii ] );
			NetMsgExpandCVarUsingDictionary( &cvinfo );
			DevMsg( "[NET] connect user info: '%s' = '%s'\n", cvinfo.name->c_str(), cvinfo.value->c_str() );
		}
#endif
		splitMsg.WriteToBuffer( msg );
	}
	int numBytesFcvarUserInfo = msg.GetNumBytesWritten() - numBytesPacketHeader;

	// Track cookie and certificate
	int numBytesCookie = msg.GetNumBytesWritten();

	// add the low violence setting
	msg.WriteOneBit( g_bLowViolence );

	// add the server reservation cookie, if we have one
	msg.WriteLongLong( m_nServerReservationCookie );

	msg.WriteByte( (uint8)CROSSPLAYPLATFORM_THISPLATFORM );

	numBytesCookie = msg.GetNumBytesWritten() - numBytesCookie;
	int numBytesAuth = msg.GetNumBytesWritten();
	switch ( authProtocol )
	{
		// Fall through, bogus protocol type, use CD key hash.
		case PROTOCOL_HASHEDCDKEY:	CDKey = GetCDKeyHash();
									msg.WriteString( CDKey );		// cdkey
									break;

		default: 					Host_Error( "Unexepected authentication protocol %i!\n", authProtocol );
									return;
	}
	numBytesAuth = msg.GetNumBytesWritten() - numBytesAuth;

	// Mark time of this attempt for retransmit requests
	m_flConnectTime = net_time;

	// the challenge becomes the net channel session
	m_nChallengeNr = challengeNr;

	// Send protocol and challenge value
	if ( msg.GetNumBytesWritten() > 896 )
	{
		Warning( "[NET] Client connect packet too large for %s, total size %u bytes ( %u header, %u info, %u cookie, %u auth )\n", ns_address_render( netAdrRemote ).String(), msg.GetNumBytesWritten(),
			numBytesPacketHeader, numBytesFcvarUserInfo, numBytesCookie, numBytesAuth );
		contract_assert( 0 );
	}
	else
	{
		DevMsg( "[NET] Sending client connect packet to %s, total size %u bytes ( %u header, %u info, %u cookie, %u auth )\n", ns_address_render( netAdrRemote ).String(), msg.GetNumBytesWritten(),
			numBytesPacketHeader, numBytesFcvarUserInfo, numBytesCookie, numBytesAuth );
	}
	NET_SendPacket( nullptr, m_Socket, netAdrRemote, msg.GetData(), msg.GetNumBytesWritten() );
}





bool Remote_t::Resolve()
{
	// The engine treats a literal "localhost" as the in-process local game (see
	// CL_Connect) while a numeric 127.0.0.1 is a separate process such as srcds.
	// SetFromString() rewrites "localhost" to 127.0.0.1 and loses that
	// distinction, so resolve it to NA_LOOPBACK here instead.
	if ( StringHasPrefixCaseSensitive( m_szRetryAddress.c_str(), "localhost" ) )
	{
		m_adrRemote.SetAddrType( NSAT_NETADR );
		m_adrRemote.m_adr.SetType( NA_LOOPBACK );
		return true;
	}

	if ( !m_adrRemote.SetFromString( m_szRetryAddress.c_str() ) )
	{
		return false;
	}

	if ( m_adrRemote.IsType<netadr_t>() && m_adrRemote.AsType<netadr_t>().GetPort() == 0 )
	{
		m_adrRemote.AsType<netadr_t>().SetPort( PORT_SERVER );
	}

	return true;
}

bool CAddressList::IsRemoteInList( char const *pchAdrCheck ) const
{
	for ( int i = 0; i < std::ssize( m_List ); ++i )
	{
		if ( !V_stricmp( pchAdrCheck, Get( i ).m_szRetryAddress.c_str() ) )
			return true;
	}
	return false;
}

bool CAddressList::IsAddressInList( const ns_address &adr ) const
{
	for ( int i = 0; i < std::ssize( m_List ); ++i )
	{
		if ( adr.CompareAdr( Get( i ).m_adrRemote ) )
			return true;
	}
	return false;
}

void CAddressList::RemoveAll()
{
	m_List.clear();
}

void CAddressList::Describe( std::string &str )
{
	for ( int i = 0; i < std::ssize( m_List ); ++i )
	{
		str += va( "%s(%s) ", Get( i ).m_szAlias.c_str(), ns_address_render( Get( i ).m_adrRemote ).String() );
	}
}

int	CAddressList::Count() const
{
	return std::ssize( m_List );
}

Remote_t &CAddressList::Get( int index )
{
	contract_assert( index >= 0 && index < std::ssize( m_List ) );
	return m_List[ index ];
}

const Remote_t &CAddressList::Get( int index ) const
{
	contract_assert( index >= 0 && index < std::ssize( m_List ) );
	return m_List[ index ];
}

void CAddressList::AddRemote( char const *pchAddress, char const *pchAlias )
{
	if ( IsRemoteInList( pchAddress ) )
		return;

	Remote_t remote;
	remote.m_szRetryAddress = ks::nz( pchAddress );
	remote.m_szAlias = ks::nz( pchAlias );
	remote.Resolve();

	m_List.push_back( remote );
}


void CClientState::ConnectInternal( const char *pchPublicAddress, char const *pchPrivateAddress, int numPlayers, const char* szJoinType )
{

	m_Remote.RemoveAll();
	m_Remote.AddRemote( pchPublicAddress, "public" );
	m_Remote.AddRemote( pchPrivateAddress, "private" );

	if ( ShouldUseDirectConnectAddress( m_Remote ) )
	{
		ConColorMsg( Color( 0, 255, 0, 255 ), "Adding direct connect address to connection %s\n",  ns_address_render( m_DirectConnectLobby.m_adrRemote ).String() );
		m_Remote.AddRemote( ns_address_render( m_DirectConnectLobby.m_adrRemote ).String(), "direct" );
	}

	//standard connect always connects one players.
	m_nNumPlayersToConnect = numPlayers;

	// For the check for resend timer to fire a connection / getchallenge request.
	SetSignonState( SIGNONSTATE_CHALLENGE, -1, nullptr );

	// Force connection request to fire.
	m_flConnectTime = -std::numeric_limits<float>::max();  

	m_nRetryNumber = 0;

	// Retry for up to timeout seconds
	m_nRetryMax =  cl_resend_timeout.GetFloat() / cl_resend.GetFloat();	

#if !defined ( DEDICATED )
	if ( szJoinType && g_ClientDLL )
		g_ClientDLL->RecordUIEvent( szJoinType );
#endif
}

void CClientState::Connect( const char *pchPublicAddress, char const *pchPrivateAddress, const char* szJoinType )
{
	ConnectInternal( pchPublicAddress, pchPrivateAddress, 1, szJoinType );
}

void CClientState::ConnectSplitScreen( const char *pchPublicAddress, char const *pchPrivateAddress, int numPlayers, const char* szJoinType )
{
	ConnectInternal( pchPublicAddress, pchPrivateAddress, numPlayers, szJoinType );
}

INetworkStringTable *CClientState::GetStringTable( const char * name ) const
{
	if ( !m_StringTableContainer )
	{
		contract_assert( m_StringTableContainer );
		return nullptr;
	}

	return m_StringTableContainer->FindTable( name );
}

void CClientState::ForceFullUpdate( char const *pchReason )
{
	if ( m_nDeltaTick == -1 )
		return;

	FreeEntityBaselines();
	m_nDeltaTick = -1;
	DevMsg( "Requesting full game update (%s)...\n", pchReason );
}

void CClientState::FullConnectBase( const ns_address &adr )
{
	// Initiate the network channel

	COM_TimestampedLog( "CClientState::FullConnect" );

	m_NetChannel = NET_CreateNetChannel( m_Socket, &adr, "CLIENT", this, m_nChallengeNr, false );

	contract_assert( m_NetChannel );
	
	// Bump connection time to now so we don't resend a connection
	// Request	
	m_flConnectTime = net_time; 

	// We'll request a full delta from the baseline
	m_nDeltaTick = -1;

	// We can send a cmd right away
	m_flNextCmdTime = net_time;

	// If we used a server reservation cookie to connect, clear it
	m_nServerReservationCookie = 0;

	// Mark client as connected
	SetSignonState( SIGNONSTATE_CONNECTED, -1, nullptr );
#if !defined(DEDICATED)
	ns_address rconAdr = m_NetChannel->GetRemoteAddress();
	if ( rconAdr.IsType<netadr_t>() )
	{
		RCONClient().SetAddress( rconAdr.AsType<netadr_t>() );
	}
#endif
}

void CClientState::ConnectionCrashedBase(const char *reason)
{
	ConMsg( "Connection lost: %s.\n", reason?reason:"unknown reason" );
	Disconnect();
}

void CClientState::DisconnectBase( bool bShowMainMenu )
{
	m_DeferredConnection.m_bActive = false;
	m_bWaitingForPassword = false;
	m_bEnteredPassword = false;
	m_flConnectTime = -std::numeric_limits<float>::max();
	m_nRetryNumber = 0;

	if ( m_nSignonState == SIGNONSTATE_NONE )
		return;

	SetSignonState( SIGNONSTATE_NONE, -1, nullptr );
	// Don't clear cookie here as this can get called as part of connection process if changing to new server, etc.
	// m_nServerReservationCookie = 0;		

	if ( m_NetChannel )
	{
		m_NetChannel->Shutdown( "Disconnect" );
		m_NetChannel = nullptr;
	}


#ifndef DEDICATED
	if ( m_bSplitScreenUser &&
		splitscreen->IsValidSplitScreenSlot( m_nSplitScreenSlot ) )
	{
		splitscreen->RemoveSplitScreenUser( m_nSplitScreenSlot, m_nPlayerSlot + 1 );
	}
#endif // DEDICATED
}

void CClientState::RunFrameBase (void)
{
	CVProfScope _( "CClientState::RunFrame", 1, VPROF_BUDGETGROUP_OTHER_UNACCOUNTED, false, 0 );
	if ( (m_nSignonState > SIGNONSTATE_NEW) && m_NetChannel && g_GameEventManager.HasClientListenersChanged() )
	{
		// assemble a list of all events we listening to and tell the server
		CCLCMsg_ListenEvents_t msg;
		g_GameEventManager.WriteListenEventList( &msg );
		m_NetChannel->SendNetMsg( msg );
	}

	if ( m_nSignonState == SIGNONSTATE_CHALLENGE )
	{
		CheckForResend();
	}

	CheckForReservationResend();

	for ( int i = 0; i < std::ssize( m_arrSvReservationCheck ); ++ i )
	{
		CServerMsg_CheckReservation *pSv = m_arrSvReservationCheck[ i ];
		contract_assert( pSv );
		if ( pSv )
		{
			pSv->Update();
			// Calling "Update" will potentially call handlers' interface async operation
			// finished callback which can release "pSv" object and modify
			// contents of our clientstate m_arrSvPing array. Always must check
			// it again for being in array before attempting to dereference it.
			// Also, it is ok to skip update on some ping objects when array changes
			// since update is only responsible for re-sends of the pings
		}
	}
	for ( int i = 0; i < std::ssize( m_arrSvReservationCheck ); ++ i )
	{
		CServerMsg_CheckReservation *pSv = m_arrSvReservationCheck[ i ];
		contract_assert( pSv );
		if ( pSv && pSv->IsFinished() )
		{
			// delete pSvPing; -- client will release
			ks::swap_remove( m_arrSvReservationCheck, i -- );
		}
	}

	for ( int iSvPing = 0; iSvPing < std::ssize( m_arrSvPing ); ++ iSvPing )
	{
		CServerMsg_Ping *pSvPing = m_arrSvPing[ iSvPing ];
		contract_assert( pSvPing );
		if ( pSvPing )
		{
			pSvPing->Update();
			// Calling "Update" will potentially call handlers' interface async operation
			// finished callback which can release "pSvPing" object and modify
			// contents of our clientstate m_arrSvPing array. Always must check
			// it again for being in array before attempting to dereference it.
			// Also, it is ok to skip update on some ping objects when array changes
			// since update is only responsible for re-sends of the pings
		}
	}
	for ( int iSvPing = 0; iSvPing < std::ssize( m_arrSvPing ); ++ iSvPing )
	{
		CServerMsg_Ping *pSvPing = m_arrSvPing[ iSvPing ];
		contract_assert( pSvPing );
		if ( pSvPing && pSvPing->IsFinished() )
		{
			// delete pSvPing; -- client will release
			ks::swap_remove( m_arrSvPing, iSvPing -- );
		}
	}
}

/*
=================
ResetConnectionRetries

Reset the resend state so that the next call to CheckForResend()
will try.
=================
*/
void CClientState::ResetConnectionRetries()
{
	m_flConnectTime = -std::numeric_limits<float>::max();
	m_nRetryNumber = 0;
}

/*
=================
CL_CheckForResend

Resend a connect message if the last one has timed out
=================
*/
void CClientState::CheckForResend ( bool bForceResendNow /* = false */ )
{
	// resend if we haven't gotten a reply yet
	// We only resend during the connection process.
	if ( m_nSignonState != SIGNONSTATE_CHALLENGE )
		return;

	if ( m_bWaitingForPassword )
		return;

	// Wait at least the resend # of seconds.
	if ( !bForceResendNow && ( ( net_time - m_flConnectTime ) < cl_resend.GetFloat() ) )
		return;

	// No addresses in list!
	if ( m_Remote.Count() <= 0 )
	{
		contract_assert( 0 );
		return;
	}

	for ( int i = 0; i < m_Remote.Count(); ++i )
	{
		if ( !m_Remote.Get( i ).Resolve() )
		{
			ConMsg( "Bad server address %s(%s)\n", m_Remote.Get( i ).m_szAlias.c_str(), m_Remote.Get( i ).m_szRetryAddress.c_str() );
			Disconnect();
			return;
		}
	}

	// Only retry so many times before failure.
	if ( m_nRetryNumber >= GetConnectionRetryNumber() )
	{
		COM_ExplainDisconnection( true, "Connection failed after %i retries.\n", GetConnectionRetryNumber() );
		// Host_Disconnect();
		Disconnect();
		return;
	}
	
	// Mark time of this attempt.
	m_flConnectTime = net_time;	// for retransmit requests

	// Display appropriate message
	if ( !StringHasPrefix( m_Remote.Get( 0 ).m_szRetryAddress.c_str(), "localhost" ) )
	{
		std::string desc;
		m_Remote.Describe( desc );
		ConMsg ("%s %s...\n", m_nRetryNumber == 0 ? "Connecting to" : "Retrying", desc.c_str() );
	}


	char payload[ 128 ];
	V_snprintf( payload, sizeof( payload ), "%cconnect0x%08X", A2S_GETCHALLENGE, m_DeferredConnection.m_nChallenge );

	// Request another challenge value.
	for ( int i = 0; i < m_Remote.Count(); ++i )
	{
		const Remote_t &remote = m_Remote.Get( i );
		const char *pszProtocol = "[unknown protocol]";
		char szAddress[128];
		V_strcpy_safe( szAddress, ns_address_render( remote.m_adrRemote ).String() );
		switch ( remote.m_adrRemote.GetAddressType() )
		{
			default:
				contract_assert( false );
				break;
			case NSAT_NETADR:
				pszProtocol = "UDP";
				if ( cl_hideserverip.GetInt()>0 )
					V_sprintf_safe( szAddress, "<hidden>" );
				break;
		}
		if ( developer.GetInt() != 0 )
		{
			ConColorMsg( Color( 0, 255, 0, 255 ), "%.3f:  Sending connect to %s address %s via %s\n", net_time, remote.m_szAlias.c_str(), szAddress, pszProtocol );
		}
		
		NET_OutOfBandDelayedPrintf( m_Socket, remote.m_adrRemote, GetPrivateIPDelayMsecs() * i, payload, V_strlen( payload ) + 1 );
	}

	++m_nRetryNumber;
}

void CClientState::ResendGameDetailsRequest( const ns_address &adr )
{
#ifndef DEDICATED
	g_pMatchFramework->GetEventsSubscription()->BroadcastEvent( new KeyValues(
		"Client::ResendGameDetailsRequest", "to", ns_address_render( adr ).String() ) );
#endif
}

static void Read_S2A_INFO_SRC( const ns_address &from, bf_read *msg )
{
	char str[ 1024 ];

	Msg( "Responder   : %s\n", ns_address_render( from ).String() );

	// read protocol version
	Msg( "Protocol    : %d\n", (int)msg->ReadByte() );

	msg->ReadString( str, sizeof( str ) );
	Msg( "Hostname    : %s\n", str );

	msg->ReadString( str, sizeof( str ) );
	Msg( "Map         : %s\n", str );

	msg->ReadString( str, sizeof( str ) );
	Msg( "Game        : %s\n", str );

	msg->ReadString( str, sizeof( str ) );
	Msg( "Description : %s\n", str );

	Msg( "AppID       : %u\n", (unsigned int)msg->ReadShort() );

	Msg( "Players      : %u\n", (unsigned int)msg->ReadByte() );
	Msg( "MaxPlayers   : %u\n", (unsigned int)msg->ReadByte() );
	Msg( "Bots         : %u\n", (unsigned int)msg->ReadByte() );

	char const *sType = "???";
	switch ( msg->ReadByte() )
	{
	default:
		break;
	case 'd':
		sType = "dedicated";
		break;
	case 'p':
		sType = "proxy";
		break;
	case 'l':
		sType = "listen";
		break;
	}
	Msg( "Server Type  : %s\n", sType );

	char const *osType = "???";
	switch ( msg->ReadByte() )
	{
	default:
		break;
	case 'l':
		osType = "Linux";
		break;
	case 'w':
		osType = "Windows";
		break;
	}

	Msg( "OS    Type   : %s\n", osType );

	Msg( "Password     : %s\n", msg->ReadByte() > 0 ? "yes" : "no" );
	Msg( "Secure       : %s\n", msg->ReadByte() > 0 ? "yes" : "no" );

	msg->ReadString( str, sizeof( str ) );
	Msg( "Version      : %s\n", str );

	if ( msg->GetNumBytesLeft() <= 0 )
		return;

	unsigned char infoByte = msg->ReadByte();
	if ( infoByte & S2A_EXTRA_DATA_HAS_GAME_PORT )
	{
		Msg( "Game Port    : %u\n", (unsigned short)msg->ReadShort() );
	}

	if ( infoByte & S2A_EXTRA_DATA_HAS_SPECTATOR_DATA )
	{
		Msg( "Spectator Port: %u\n", (unsigned short)msg->ReadShort() );
		msg->ReadString( str, sizeof( str ) );
		Msg( "SpectatorName : %s\n", str );
	}

	if ( infoByte & S2A_EXTRA_DATA_HAS_GAMETAG_DATA )
	{
		msg->ReadString( str, sizeof( str ) );
		Msg( "Public Tags   : %s\n", str );
	}
}

bool CClientState::ProcessConnectionlessPacketBase( netpacket_t *packet )
{
	CVProfScope _( "ProcessConnectionlessPacket", 1, VPROF_BUDGETGROUP_OTHER_UNACCOUNTED, false, 0 );

	contract_assert( packet );

	// NOTE: msg is a reference to packet->message, so reading
	// from "msg" will also advance read-pointer in "packet->message"!!!
	// ... and vice-versa, hence passing "packet" to a nested function
	// will make that function receive a modified message with advanced
	// read pointer.
	// [ this differs from server-side connectionless packet processing ]

	bf_read &msg = packet->message;	// handy shortcut 
	bf_read msgOriginal = packet->message;

	int c = msg.ReadByte();

	char string[MAX_ROUTABLE_PAYLOAD];

	// FIXME:  For some of these, we should confirm that the sender of 
	// the message is what we think the server is...

	switch ( c )
	{
		
	case S2C_CONNECTION:	
		if ( ( m_nSignonState == SIGNONSTATE_CHALLENGE ) &&
			( packet->from.CompareAdr(m_DeferredConnection.m_adrServerAddress, true ) ) )
		{
			// server accepted our connection request
			FullConnect( packet->from );
		}
		break;
		
	case S2C_CHALLENGE:		
		// Response from getchallenge we sent to the server we are connecting to

		if ( packet->from.IsLocalhost() || packet->from.IsLoopback() || !cl_failremoteconnections.GetBool() )
		{
			DeferredConnection_t &dc = m_DeferredConnection;

			dc.m_bActive = false;
			dc.m_adrServerAddress = packet->from;
			dc.m_nChallenge = msg.ReadLong();
			dc.m_nAuthprotocol = msg.ReadLong();

			if ( msg.IsOverflowed() )
			{
				Msg( "Invalid challenge packet.\n" );
				Disconnect();
				return false;
			}

			char context[ 256 ] = { 0 };
			msg.ReadString( context, sizeof( context ) );

			if ( StringHasPrefix( context, "reserve" ) )
			{
				HandleReserveServerChallengeResponse( m_DeferredConnection.m_nChallenge );
			}
			else if ( StringHasPrefix( context, "connect" ) )
			{
				// Blow it off if we are not connected.
				if ( m_nSignonState != SIGNONSTATE_CHALLENGE )
				{
					return false;
				}

				dc.m_bActive = true;

				int nProto = msg.ReadLong();
				m_nServerProtocolVersion = nProto;
 				if ( nProto > GetHostVersion() ) // server is running newer version
				{
					Msg( "Server is running a newer version, client version %d, server version %d\n", GetHostVersion(), nProto );
					Disconnect();
					return false;
				}
				if ( nProto < GetHostVersion() ) // server is running older version
				{
					Msg( "Server is running an older version, client version %d, server version %d\n", GetHostVersion(), nProto );
					Disconnect();
					return false;
				}

				msg.ReadString( dc.m_chLobbyType, std::size( dc.m_chLobbyType ) - 1 );
				dc.m_bRequiresPassword = ( msg.ReadByte() != 0 );
				dc.m_unLobbyID = msg.ReadLongLong();
				dc.m_bDCFriendsReqd =  (msg.ReadByte() != 0);
				dc.m_bOfficialValveServer = ( msg.ReadByte() != 0 );

				Msg( "Server using '%s' lobbies, requiring pw %s, lobby id %llx\n",
					dc.m_chLobbyType[0] ? dc.m_chLobbyType : "<none>",
					dc.m_bRequiresPassword ? "yes" : "no",
					dc.m_unLobbyID );

				if ( !dc.m_chLobbyType[0] && !dc.m_unLobbyID && dc.m_bRequiresPassword &&
					( !password.GetString()[ 0 ] ) )
				{
					// Stop resending challenges while PW dialog is up
					m_bWaitingForPassword = true;
					// Show PW UI with current string
#ifndef DEDICATED
					SCR_EndLoadingPlaque();
					EngineUI()->ShowPasswordUI( password.GetString() );
#endif
				}
				else if ( dc.m_chLobbyType[0] && !sv.IsActive() && !dc.m_unLobbyID &&
					m_nServerReservationCookie )
				{
					// Server protocol violation - client has reserved this server, but server
					// replies that it requires lobbies and doesn't yet have a lobby ID
					Warning( "Server error - failed to handle reservation request.\n" );
					Disconnect();
					return false;
				}
				else if ( StringHasPrefix( context, "connect-retry" ) &&
						  dc.m_chLobbyType[0] && !sv.IsActive() && !dc.m_unLobbyID )
						  // Server tells us that we need to issue another "connect" with a valid
						  // challenge, then it will reserve itself for a brief period to
						  // let us create the required lobby
				{
					Msg( "Grace request retry for unreserved server...\n" );
					CheckForResend( true );	// force a resend with the correct challenge nr
				}
				else if ( StringHasPrefix( context, "connect-matchmaking-only" ) )
					// This response is sent by Valve CS:GO servers - we cannot 
					// direct-connect and need to go via matchmaking instead
				{
					COM_ExplainDisconnection( true, "You must use matchmaking to connect to this CS:GO server.\n" );
					Disconnect();
					break;
				}
				else if ( StringHasPrefix( context, "connect-lan-only" ) )
					// This response is sent by anonymous community servers - we cannot 
					// direct-connect unless we are on the same LAN network
				{
					COM_ExplainDisconnection( true, "You cannot connect to this CS:GO server because it is restricted to LAN connections only.\n" );
					Disconnect();
					break;
				}
				else if ( !StringHasPrefix( context, "connect-granted" ) &&
						  dc.m_chLobbyType[0] && !sv.IsActive() && !dc.m_unLobbyID )
						  // Server requires lobbies, but is unreserved at the moment, so
						  // we should keep waiting for "connect-granted" response before we
						  // proceed and create a lobby
				{
					Msg( "Server did not approve grace request, retrying...\n" );
					CheckForResend( true );	// force a resend with the correct challenge nr
				}
				else
				{
					if ( dc.m_chLobbyType[0] && !sv.IsActive() && !dc.m_unLobbyID )
					{
						Msg( "Server approved grace request...\n" );
					}

					HandleDeferredConnection();
				}

			}
		}
		break;

	case A2A_PRINT:			
		if ( msg.ReadString( string, sizeof(string) ) )
		{
			ConMsg ( "%s\n", string );
		}
		break;

	case S2C_CONNREJECT:	
		if ( m_nSignonState == SIGNONSTATE_CHALLENGE )
		{
			msg.ReadString( string, sizeof(string) );
			// Check if the connection is rejected with a redirect address
			if ( char const *szRedirectAddress = StringAfterPrefix( string, "ConnectRedirectAddress:" ) )
			{
				m_Remote.RemoveAll();
				m_Remote.AddRemote( szRedirectAddress, "public" );

				// For the check for resend timer to fire a connection / getchallenge request.
				SetSignonState( SIGNONSTATE_CHALLENGE, -1, nullptr );

				// Force connection request to fire.
				m_flConnectTime = -std::numeric_limits<float>::max();

				m_nRetryNumber = 0;

				// Retry for up to timeout seconds
				m_nRetryMax = cl_resend_timeout.GetFloat() / cl_resend.GetFloat();

				break;
			}
			// Force failure dialog to come up now.
			COM_ExplainDisconnection( true, "%s", string );
			Disconnect();
			// Host_Disconnect();
		}
		break;

	case A2A_PING:			
		NET_OutOfBandPrintf( m_Socket, packet->from, "%c00000000000000", A2A_ACK );
		break;

	case A2A_ACK:			
		ConMsg ("A2A_ACK from %s\n", ns_address_render( packet->from ).String() );

		break;

	case A2A_CUSTOM:
		break;	// TODO fire local game event

	case S2A_RESERVE_RESPONSE: 
		if ( msg.ReadLong() == GetHostVersion() )
		{
			ReservationResponseReply_t reply;
			reply.m_adrFrom = packet->from;
			reply.m_uiResponse = msg.ReadByte();
			reply.m_bValveDS = msg.ReadOneBit() ? true : false;
			reply.m_numGameSlots = msg.ReadLong();
			HandleReservationResponse( reply );
		}
		break;

	case S2A_RESERVE_CHECK_RESPONSE:
		{
			int32 hostVersion = msg.ReadLong();
			uint32 token = msg.ReadLong();
			for ( int i = 0; i < std::ssize( m_arrSvReservationCheck ); ++ i )
			{
				CServerMsg_CheckReservation *pSv = m_arrSvReservationCheck[ i ];
				if ( pSv && pSv->m_serverAdr.CompareAdr( packet->from ) )
				{
					pSv->ResponseReceived( packet->from, msg, hostVersion, token );
				}
			}
		}

		break;

	case S2A_PING_RESPONSE:
		{
			int32 hostVersion = msg.ReadLong();
			uint32 token = msg.ReadLong();
			for ( int iSvPing = 0; iSvPing < std::ssize( m_arrSvPing ); ++ iSvPing )
			{
				CServerMsg_Ping *pSvPing = m_arrSvPing[ iSvPing ];
				if ( pSvPing && pSvPing->m_serverAdr.CompareAdr( packet->from ) )
				{
					pSvPing->ResponseReceived( packet->from, msg, hostVersion, token );
				}
			}
		}

		break;

#ifndef DEDICATED
	case 0:
		{
			// Feed into matchmaking
			packet->message = msgOriginal;
			KeyValues *notify = new KeyValues( "OnNetLanConnectionlessPacket" );
			notify->SetPtr( "rawpkt", packet );

			g_pMatchFramework->GetEventsSubscription()->BroadcastEvent( notify );
		}
		return true;
#endif


	case S2A_INFO_SRC:
		{
			// Handle pingserver response
			Read_S2A_INFO_SRC( packet->from, &msg );
		}
		return true;
	// Unknown?
	default:			
		// Otherwise, don't do anything.
		ConDMsg( "Bad connectionless packet ( CL '%c') from %s.\n", c, ns_address_render( packet->from ).String() );
		return false;
	}

	return true;
}

void CClientState::OnEvent( KeyValues *pEvent )
{
}

void CClientState::SetConnectionPassword( char const *pchCurrentPW )
{
	if ( !pchCurrentPW || !*pchCurrentPW )
	{
		m_bWaitingForPassword = false;
		m_bEnteredPassword = false;

		Msg( "Connection to %s failed, server requires a password\n", ns_address_render( m_DeferredConnection.m_adrServerAddress ).String() );
		Disconnect();
		return;
	}

#ifndef DEDICATED
	SCR_BeginLoadingPlaque();
#endif

	m_bWaitingForPassword = false;
	m_bEnteredPassword = true;
	password.SetValue( pchCurrentPW );
	HandleDeferredConnection();
}

void CClientState::RememberIPAddressForLobby( uint64 unLobbyID, const ns_address &adrRemote )
{
	ConColorMsg( Color( 0, 255, 0, 255 ), "RememberIPAddressForLobby: lobby %llx from address %s\n", unLobbyID, ( cl_hideserverip.GetInt()>0 && adrRemote.IsType<netadr_t>() ) ? "<ip hidden>" : ns_address_render( adrRemote ).String() );

	m_DirectConnectLobby.m_unLobbyID = unLobbyID;
	m_DirectConnectLobby.m_adrRemote = adrRemote;
	// Keep valid for 1 minute
	m_DirectConnectLobby.m_flEndTime = realtime + 60.0f;
}

void CClientState::HandleDeferredConnection()
{
	DeferredConnection_t &dc = m_DeferredConnection;
	if ( !dc.m_bActive )
		return;
	dc.m_bActive = false;

#ifndef DEDICATED
	// If we started a listen server then we should connect no matter what
	if ( ( dc.m_chLobbyType[0] || dc.m_unLobbyID ) && !sv.IsActive() )
	{
		bool bCanSendConnectPacketRightNow = false;
		
		// Always allow to connect if we have a reservation in m_nServerReservationCookie
		if ( m_nServerReservationCookie )
			bCanSendConnectPacketRightNow = true;

		// Always allow to connect from dedicated or ValveDS or GOTV relay
		if ( IsClientStateTv() || NET_IsDedicated() || sv.IsDedicated() || ( serverGameDLL && serverGameDLL->IsValveDS() ) )
			bCanSendConnectPacketRightNow = true;

		if ( !bCanSendConnectPacketRightNow )
		{
			static const bool s_bAllowLanWhitelist = !CommandLine()->FindParm( "-ignorelanwhitelist" );
			bCanSendConnectPacketRightNow = // only allow LAN servers
				dc.m_adrServerAddress.IsLocalhost() || dc.m_adrServerAddress.IsLoopback()		// localhost/loopback
				|| ( s_bAllowLanWhitelist && dc.m_adrServerAddress.IsReservedAdr() )			// LAN RFC 1918
				;
		}
		
		// If we determined that client is good to go then just follow up with a real connect packet
		if ( bCanSendConnectPacketRightNow )
		{
			SendConnectPacket( dc.m_adrServerAddress, dc.m_nChallenge, dc.m_nAuthprotocol );
			return;
		}

		Disconnect( true ); // cannot retry this attempt
		COM_ExplainDisconnection( true, "You cannot connect to this CS:GO server because it is restricted to LAN connections only.\n" );
		return;
	}
#endif
	SendConnectPacket ( dc.m_adrServerAddress, dc.m_nChallenge, dc.m_nAuthprotocol );
}


bool CClientState::NETMsg_TickBase( const ks::net::CNETMsg_Tick& msg )
{
	CVProfScope _( "ProcessTick", 1, VPROF_BUDGETGROUP_OTHER_UNACCOUNTED, false, 0 );

	m_NetChannel->SetRemoteFramerate(
		CNETMsg_Tick_t::FrametimeToFloat( msg.host_computationtime ),
		CNETMsg_Tick_t::FrametimeToFloat( msg.host_computationtime_std_deviation ),
		CNETMsg_Tick_t::FrametimeToFloat( msg.host_framestarttime_std_deviation ) );

	// Note: CClientState separates the client and server clock states and drifts
	// the client's clock to match the server's, but right here, we keep the two clocks in sync.
	SetClientTickCount( msg.tick );
	SetServerTickCount( msg.tick );

	if ( m_StringTableContainer )
	{
		m_StringTableContainer->SetTick( GetServerTickCount() );
	}
	return true;// (GetServerTickCount()>0);
}

void CClientState::SendStringCmd(const char * command)
{
	if ( m_NetChannel) 
	{
		CNETMsg_StringCmd_t stringCmd( command );
		m_NetChannel->SendNetMsg( stringCmd );

		if ( std::strstr( command, "disconnect" ) )
		{
			// When client requests a disconnect this is last moment to
			// push any data into secure network, forcefully transmit netchannel
			m_NetChannel->Transmit();
		}
	}
}

bool CClientState::NETMsg_StringCmdBase( const ks::net::CNETMsg_StringCmd& msg )
{
	CVProfScope _( "ProcessStringCmd", 1, VPROF_BUDGETGROUP_OTHER_UNACCOUNTED, false, 0 );

	return InternalProcessStringCmd( msg );
}


bool CClientState::InternalProcessStringCmd( const ks::net::CNETMsg_StringCmd& msg )
{
	const char *command = msg.command->c_str();

	// Don't restrict commands from the server in single player or if cl_restrict_stuffed_commands is 0.
	if ( !m_bRestrictServerCommands || sv.IsActive() )
	{
		Cbuf_AddText ( Cbuf_GetCurrentPlayer(), command, kCommandSrcCode ); // FIXME: Should this be kCommandSrcNetServer and we push the m_bRestrictServerCommands into the server check?
		return true;
	}

	CCommand args;
	args.Tokenize( command );

	if ( args.ArgC() <= 0 )
		return true;

	// Run the command, but make sure the command parser knows to only execute commands marked with FCVAR_SERVER_CAN_EXECUTE.
	Cbuf_AddText( Cbuf_GetCurrentPlayer(), command, kCommandSrcNetServer );

	return true;
}


bool CClientState::NETMsg_PlayerAvatarDataBase( const ks::net::CNETMsg_PlayerAvatarData& msg )
{
	auto pClientDataCopy = std::make_unique< CNETMsg_PlayerAvatarData_t >();
	pClientDataCopy->CopyFrom( msg );
	uint32 accountid = pClientDataCopy->accountid;
	m_mapPlayerAvatarData.insert_or_assign( accountid, std::move( pClientDataCopy ) );

	return true;
}

bool CClientState::NETMsg_SetConVarBase( const ks::net::CNETMsg_SetConVar& msg )
{
	CVProfScope _( "ProcessSetConVar", 1, VPROF_BUDGETGROUP_OTHER_UNACCOUNTED, false, 0 );

	// Never process on local client, since the ConVar is directly linked here
	if ( m_NetChannel->IsLoopback() )
		return true;

	for ( int i=0; i<msg.convars->cvars.size(); i++ )
	{
		const char *name = NetMsgGetCVarUsingDictionary( msg.convars->cvars[ i ] );
		const char *value = msg.convars->cvars[ i ].value->c_str();

		// De-constify
		ConVarRef var( name );

		if ( !var.IsValid() )
		{
			ConMsg( "SetConVar: No such cvar ( %s set to %s), skipping\n",
				name, value );
			continue; 
		}

		// Make sure server is only setting replicated game ConVars
		if ( !var.IsFlagSet( FCVAR_REPLICATED ) )
		{
			ConMsg( "SetConVar: Can't set server cvar %s to %s, not marked as FCVAR_REPLICATED on client\n",
				name, value );
			continue;
		}

		// Set value directly ( don't call through cv->DirectSet!!! )
		if ( !sv.IsActive() )
		{
			var.SetValue( value );
			DevMsg( "SetConVar: %s = \"%s\"\n", name, value );
		}
	}

	return true;
}

bool CClientState::NETMsg_SignonState( const ks::net::CNETMsg_SignonState& msg )
{
	CVProfScope _( "ProcessSignonState", 1, VPROF_BUDGETGROUP_OTHER_UNACCOUNTED, false, 0 );

	return SetSignonState( msg.signon_state, msg.spawn_count, &msg ) ;	
}

bool CClientState::SVCMsg_Print( const ks::net::CSVCMsg_Print& msg )
{
	CVProfScope _( "SVCMsg_Print", 1, VPROF_BUDGETGROUP_OTHER_UNACCOUNTED, false, 0 );

	ConMsg( "%s", msg.text->c_str() );
	return true;
}

bool CClientState::SVCMsg_MenuBase( const ks::net::CSVCMsg_Menu& msg )
{
	CVProfScope _( "SVCMsg_Menu", 1, VPROF_BUDGETGROUP_OTHER_UNACCOUNTED, false, 0 );

#if !defined(DEDICATED)
	PluginHelpers_Menu( msg );	
#endif
	return true;
}

bool CClientState::SVCMsg_ServerInfoBase( const ks::net::CSVCMsg_ServerInfo& msg )
{
	CVProfScope _( "SVCMsg_ServerInfo", 1, VPROF_BUDGETGROUP_OTHER_UNACCOUNTED, false, 0 );

#ifndef DEDICATED
	EngineUI()->UpdateProgressBar(PROGRESS_PROCESSSERVERINFO);
#endif

	COM_TimestampedLog( " CBaseClient::SVCMsg_ServerInfo" );
	
	if ( msg.protocol != GetHostVersion() )
	{
#if !defined( DEDICATED )
		if ( demoplayer && demoplayer->IsPlayingBack() )
		{
			ConMsg ( "WARNING: Server demo version %i, client version %i.\n", (int)msg.protocol, GetHostVersion() );
		}
		else
#endif
		{
			ConMsg ( "WARNING: Server version %i, client version %i.\n", (int)msg.protocol, GetHostVersion() );
		}
	}

	// Parse servercount (i.e., # of servers spawned since server .exe started)
	// So that we can detect new server startup during download, etc.
	m_nServerCount = msg.server_count;

	m_nMaxClients = msg.max_clients;

	m_nServerClasses = msg.max_classes;
	m_nServerClassBits = Q_log2( m_nServerClasses ) + 1;
	
	if ( m_nMaxClients < 1 || m_nMaxClients > ABSOLUTE_PLAYER_LIMIT )
	{
		ConMsg ("Bad maxclients (%u) from server.\n", m_nMaxClients);
		return false;
	}

	if ( m_nServerClasses < 1 || m_nServerClasses > MAX_SERVER_CLASSES )
	{
		ConMsg ("Bad maxclasses (%u) from server.\n", m_nServerClasses);
		return false;
	}

#ifndef DEDICATED
	if ( !sv.IsActive() && 
		!( m_NetChannel->IsLoopback() || m_NetChannel->IsNull() || m_NetChannel->GetRemoteAddress().IsLocalhost() ) 
	)
	{
		// reset server enforced cvars
		g_pCVar->RevertFlaggedConVars( FCVAR_REPLICATED );	

		extern void RevertAllModifiedLocalState();
		RevertAllModifiedLocalState();
	}
#endif

	// clear all baselines still around from last game
	FreeEntityBaselines();

	// force changed flag to being reset
	g_GameEventManager.HasClientListenersChanged( true );
	
#ifndef DEDICATED
	splitscreen->AddBaseUser( 0, msg.player_slot + 1 );
#endif
	m_nPlayerSlot = msg.player_slot;
	m_nViewEntity = msg.player_slot + 1; 
	
	if ( msg.tick_interval < MINIMUM_TICK_INTERVAL ||
		 msg.tick_interval > MAXIMUM_TICK_INTERVAL )
	{
		ConMsg ("Interval_per_tick %f out of range [%f to %f]\n",
			(float)msg.tick_interval, MINIMUM_TICK_INTERVAL, MAXIMUM_TICK_INTERVAL );
		return false;
	}
	
	if ( !COM_CheckGameDirectory( msg.game_dir->c_str() ) )
	{
		return false;
	}

	V_snprintf( m_szLevelName, sizeof( m_szLevelName ), "maps/%s%s.bsp", msg.map_name->c_str(), GetPlatformExt() );
	V_FixSlashes( m_szLevelName );
	V_strncpy( m_szLevelNameShort, msg.map_name->c_str(), sizeof( m_szLevelNameShort ) );
	V_strncpy( m_szMapGroupName, msg.map_group_name->c_str(), sizeof( m_szMapGroupName ) );

#if !defined(DEDICATED)
	EngineUI()->SetProgressLevelName( m_szLevelNameShort );
	audiosourcecache->LevelInit( m_szLevelNameShort );
#endif

	ConVarRef skyname( "sv_skyname" );
	if ( skyname.IsValid() )
	{
		skyname.SetValue( msg.sky_name->c_str() );
	}

	m_nDeltaTick = -1;	// no valid snapshot for this game yet
	
	// fire a client side event about server data
	IGameEvent *pEvent = g_GameEventManager.CreateEvent( "server_spawn" );
	if ( pEvent )
	{
		pEvent->SetString( "hostname", msg.host_name->c_str() );

		ns_address adr = m_NetChannel->GetRemoteAddress();
		if ( adr.IsType<netadr_t>() )
		{
			pEvent->SetString( "address", CNetAdrRender( adr.AsType<netadr_t>(), true ).String() );
			pEvent->SetInt(    "port", adr.GetPort() );
		}
		else
		{
			pEvent->SetString( "address", ns_address_render( adr ).String() );
		}

		pEvent->SetString( "game", msg.game_dir->c_str() );
		pEvent->SetString( "mapname", msg.map_name->c_str() );
		pEvent->SetInt(    "maxplayers", msg.max_clients );
		pEvent->SetInt(	   "password", 0 );				// TODO
		pEvent->SetString( "os", V_strupr( va("%c", (int)msg.c_os ) ) );
		pEvent->SetBool(    "dedicated", msg.is_dedicated );
		pEvent->SetBool(    "official", msg.is_official_valve_server );

		g_GameEventManager.FireEventClientSide( pEvent );
	}

	// Verify that the client doesn't play on the server with mismatching version
	if ( m_nServerProtocolVersion && ( GetHostVersion() > m_nServerProtocolVersion ) )
	{
		if ( !msg.is_hltv && !msg.is_redirecting_to_proxy_relay )
		{
			// Newer client attempts to play on an older server which is not GOTV, bail here
			Warning( "Failed to connect to a gameserver, client version %d, server version %d\n", GetHostVersion(), m_nServerProtocolVersion );
			Disconnect();
			return false;
		}
	}

	// must be set BEFORE loading bsp which indicates above dependent code has completed
	m_bServerInfoProcessed = true;
	m_nServerInfoMsgProtocol = msg.protocol;

	if ( !sv.IsActive() && ( !msg.is_hltv || !msg.is_redirecting_to_proxy_relay ) )
	{
		// For a non-local connection, the bsp needs to be loaded first, BEFORE any server string table
		// callbacks occur.  These occur after this function and before the SIGNONSTATE_NEW,
		// causing unexpected out of order issues. The server material string table of precached
		// materials has bsp dependencies (i.e. due to cubemap patching) so bsp load must be first.
		// This also lets (fixes) the queued loader batch fast load the resources instead of the callbacks
		// loading them via the slower synchronous method.

		SV_CheckForFlushMemory( m_szLastLevelNameShort, m_szLevelNameShort );
		SV_FlushMemoryIfMarked();

		// A map is about to be loaded into memory
		HostState_Pre_LoadMapIntoMemory();

		// CSGO custom map detection
		bool bClientHasMap = true;

		bool bIsRelay = false;
		for ( CHltvServerIterator hltv; hltv; hltv.Next() )
		{
			if ( hltv->IsTVRelay() )
			{
				bIsRelay = true;
				break;
			}
		}
		if ( !bIsRelay ) // not a single one of the hltv servers is relay
		{
			char bspModelName[ MAX_PATH ];
			V_snprintf( bspModelName, sizeof( bspModelName ), "maps/%s.bsp", msg.map_name->c_str() );

#if !defined( DEDICATED )
			bool bCrcClientMapValid = false;
			CRC32_t crcClientMap;
			CRC32_Init( &crcClientMap );

			// Compute CRC of client map on disk
			{
				FileHandle_t mapfile = g_pFileSystem->OpenEx( bspModelName, "rb", 0, "GAME" );
				if ( mapfile != FILESYSTEM_INVALID_HANDLE )
				{
					g_pFileSystem->Close( mapfile );

					bCrcClientMapValid = CRC_MapFile( &crcClientMap, bspModelName );
				}
			}

			if ( !bCrcClientMapValid )
				bClientHasMap = false;
#endif

		if ( bClientHasMap )
			modelloader->GetModelForName( bspModelName, IModelLoader::FMODELLOADER_CLIENT );
	} // not a relay

	// If we connect to a dedicated server, we need to load up the dictionary file
	CRC32_t crc = CRC32_ConvertFromUnsignedLong( msg.string_table_crc );
	if ( !g_pStringTableDictionary->OnLevelLoadStart( bClientHasMap ? m_szLevelNameShort : nullptr, &crc ) )
	{
		// Allow us to continue with a mismatch string table
		// this can occur with slighty different versisons
		Warning( "***String table CRC mismatch, may need to rebuild bsp if model oddities occur!\n" );
	}

	// Client needs an opportunity to write all profile information
	g_pMatchFramework->GetEventsSubscription()->BroadcastEvent( new KeyValues(
		"OnProfilesWriteOpportunity", "reason", "checkpoint"
		) );
	}

	COM_TimestampedLog( "CBaseClient::ProcessServerInfo(done)" );

	return true;
}

bool CClientState::SVCMsg_SendTable( const ks::net::CSVCMsg_SendTable& msg )
{
	CVProfScope _( "SVCMsg_SendTable", 1, VPROF_BUDGETGROUP_OTHER_UNACCOUNTED, false, 0 );

	if ( !RecvTable_RecvClassInfos( msg ) )
	{
		Host_EndGame(true, "ProcessSendTable: RecvTable_RecvClassInfos failed.\n" );
		return false;
	}

	return true;
}

bool CClientState::SVCMsg_ClassInfoBase( const ks::net::CSVCMsg_ClassInfo& msg )
{
	CVProfScope _( "SVCMsg_ClassInfo", 1, VPROF_BUDGETGROUP_OTHER_UNACCOUNTED, false, 0 );

	COM_TimestampedLog( " CBaseClient::SVCMsg_ClassInfo" );

	if ( msg.create_on_client )
	{
		ConMsg ( "Can't create class tables.\n");
		contract_assert( 0 );
		return false;
	}

	if( m_pServerClasses )
	{
		delete [] m_pServerClasses;
	}

	m_nServerClasses = msg.classes.size();
	m_pServerClasses = new C_ServerClassInfo[ m_nServerClasses ];

	if ( !m_pServerClasses )
	{
		Host_EndGame(true, "SVCMsg_ClassInfo: can't allocate %d C_ServerClassInfos.\n", m_nServerClasses);
		return false;
	}

	// copy class names and class IDs from message to CClientState
	for (int i=0; i<m_nServerClasses; i++)
	{
		const ks::net::CSVCMsg_ClassInfo::class_t& svclass = msg.classes[ i ];

		if( svclass.class_id >= m_nServerClasses )
		{
			Host_EndGame(true, "SVCMsg_ClassInfo: invalid class index (%d).\n", (int)svclass.class_id);
			return false;
		}

		C_ServerClassInfo * svclassinfo = &m_pServerClasses[svclass.class_id];

		int len = V_strlen(svclass.class_name->c_str()) + 1;
		svclassinfo->m_ClassName = new char[ len ];
		V_strncpy( svclassinfo->m_ClassName, svclass.class_name->c_str(), len );
		len = V_strlen(svclass.data_table_name->c_str()) + 1;
		svclassinfo->m_DatatableName = new char[ len ];
		V_strncpy( svclassinfo->m_DatatableName,svclass.data_table_name->c_str(), len );
	}

	COM_TimestampedLog( " CBaseClient::SVCMsg_ClassInfo(done)" );

	return LinkClasses();	// link server and client classes
}

bool CClientState::SVCMsg_SetPauseBase( const ks::net::CSVCMsg_SetPause& msg )
{
	CVProfScope _( "SVCMsg_SetPause", 1, VPROF_BUDGETGROUP_OTHER_UNACCOUNTED, false, 0 );

	m_bPaused = msg.paused;
	return true;
}


bool CClientState::SVCMsg_CreateStringTable( const ks::net::CSVCMsg_CreateStringTable &msg )
{
	CVProfScope _( "SVCMsg_CreateStringTable", 1, VPROF_BUDGETGROUP_OTHER_UNACCOUNTED, false, 0 );

#ifndef DEDICATED
	EngineUI()->UpdateProgressBar(PROGRESS_PROCESSSTRINGTABLE);
#endif

	COM_TimestampedLog( " CBaseClient::ProcessCreateStringTable(%s)", msg.name->c_str() );
	m_StringTableContainer->AllowCreation( true );

	INetworkStringTable *table = m_StringTableContainer->CreateStringTable( msg.name->c_str(), msg.max_entries, msg.user_data_size, msg.user_data_size_bits, msg.flags );

	contract_assert( table );

	table->SetTick( GetServerTickCount() ); // set creation tick

	HookClientStringTable( msg.name->c_str() );
	
	bf_read data( msg.string_data->data(), msg.string_data->size() );
	table->ParseUpdate( data, msg.num_entries );

	m_StringTableContainer->AllowCreation( false );

	COM_TimestampedLog( " CBaseClient::ProcessCreateStringTable(%s)-done", msg.name->c_str() );
	return true;
}

bool CClientState::SVCMsg_UpdateStringTable( const ks::net::CSVCMsg_UpdateStringTable &msg )
{
	CVProfScope _( "ProcessUpdateStringTable", 1, VPROF_BUDGETGROUP_OTHER_UNACCOUNTED, false, 0 );

	//m_StringTableContainer is NULL on level transitions, Seems to be caused by a UpdateStringTable packet comming in before the ServerInfo packet
	//  I'm not sure this is safe, but at least we won't crash. The realy odd thing is this can happen on the server as well.//tmauer
	if(m_StringTableContainer != nullptr)
	{
		INetworkStringTable *table = m_StringTableContainer->GetTable( msg.table_id );

		bf_read data( msg.string_data->data(), msg.string_data->size() );
		table->ParseUpdate( data, msg.num_changed_entries );
	}
	else
	{
		Warning("m_StringTableContainer is NULL in CClientState::ProcessUpdateStringTable\n");
	}

	return true;
}

bool CClientState::SVCMsg_SetViewBase( const ks::net::CSVCMsg_SetView& msg )
{

	m_nViewEntity = msg.entity_index;
	return true;
}

bool CClientState::SVCMsg_PacketEntitiesBase( const ks::net::CSVCMsg_PacketEntities &msg )
{
	CVProfScope _( "ProcessPacketEntities", 1, VPROF_BUDGETGROUP_OTHER_UNACCOUNTED, false, 0 );

	// First update is the final signon stage where we actually receive an entity (i.e., the world at least)

	if ( m_nSignonState < SIGNONSTATE_SPAWN )
	{
		ConMsg("Received packet entities while connecting!\n");
		return false;
	}

	if ( m_nSignonState == SIGNONSTATE_SPAWN )
	{
		if ( !msg.is_delta )
		{
			// We are done with signon sequence.
			SetSignonState( SIGNONSTATE_FULL, m_nServerCount, nullptr );
		}
		else
		{
			ConMsg("Received delta packet entities while spawing!\n");
			return false;
		}
	}

	// overwrite a -1 delta_tick only if packet was uncompressed
	if ( (m_nDeltaTick >= 0) || !msg.is_delta )
	{
		// we received this snapshot successfully, now this is our delta reference
		m_nDeltaTick = GetServerTickCount();
	}

	return true;
}



//-----------------------------------------------------------------------------
// Purpose: 
// Input  : *pHead - 
//			*pClassName - 
// Output : static ClientClass*
//-----------------------------------------------------------------------------
ClientClass* CClientState::FindClientClass(const char *pClassName)
{
	for(ClientClass *pCur=ClientDLL_GetAllClasses(); pCur; pCur=pCur->m_pNext)
	{
		if( V_stricmp(pCur->m_pNetworkName, pClassName) == 0)
			return pCur;
	}

	return nullptr;
}


bool CClientState::LinkClasses()
{
	// Verify that we have received info about all classes.
	for ( int i=0; i < m_nServerClasses; i++ )
	{
		if ( !m_pServerClasses[i].m_DatatableName )
		{
			Host_EndGame(true, "CL_ParseClassInfo_EndClasses: class %d not initialized.\n", i);
			return false;
		}
	}

	// Match the server classes to the client classes.
	for ( int i=0; i < m_nServerClasses; i++ )
	{
		C_ServerClassInfo *pServerClass = &m_pServerClasses[i];

		// (this can be null in which case we just use default behavior).
		pServerClass->m_pClientClass = FindClientClass(pServerClass->m_ClassName);

		if ( pServerClass->m_pClientClass )
		{
			// If the class names match, then their datatables must match too.
			// It's ok if the client is missing a class that the server has. In that case,
			// if the server actually tries to use it, the client will bomb out.
			const char *pServerName = pServerClass->m_DatatableName;
			const char *pClientName = pServerClass->m_pClientClass->m_pRecvTable->GetName();

			if ( V_stricmp( pServerName, pClientName ) != 0 )
			{
				Host_EndGame( true, "CL_ParseClassInfo_EndClasses: server and client classes for '%s' use different datatables (server: %s, client: %s)",
					pServerClass->m_ClassName, pServerName, pClientName );
				
				return false;
			}

			// copy class ID
			pServerClass->m_pClientClass->m_ClassID = i;
		}
		else
		{
			Msg( "Client missing DT class %s\n", pServerClass->m_ClassName );
		}
	}

	return true;
}

PackedEntity *CClientState::GetEntityBaseline(int iBaseline, int nEntityIndex)
{
	contract_assert( (iBaseline == 0) || (iBaseline == 1) );
	return m_pEntityBaselines[iBaseline][nEntityIndex];
}

void CClientState::FreeEntityBaselines()
{
	for ( int i=0; i<2; i++ )
	{
		for ( int j=0; j<MAX_EDICTS; j++ )
		if ( m_pEntityBaselines[i][j] )
		{
			delete m_pEntityBaselines[i][j];
			m_pEntityBaselines[i][j] = nullptr;
		}
	}
}

void CClientState::SetEntityBaseline(int iBaseline, ClientClass *pClientClass, int index, SerializedEntityHandle_t handle)
{
	contract_assert( index >= 0 && index < MAX_EDICTS );
	contract_assert( pClientClass );
	contract_assert( (iBaseline == 0) || (iBaseline == 1) );

	PackedEntity *entitybl = m_pEntityBaselines[iBaseline][index];

	if ( !entitybl )
	{
		entitybl = m_pEntityBaselines[iBaseline][index] = new PackedEntity();
	}

	entitybl->m_pClientClass = pClientClass;
	entitybl->m_nEntityIndex = index;
	entitybl->m_pServerClass = nullptr;

	// Copy out the data we just decoded.
	entitybl->SetPackedData( handle );
}

void CClientState::CopyEntityBaseline( int iFrom, int iTo )
{
	contract_assert( iFrom != iTo );
	

	for ( int i=0; i<MAX_EDICTS; i++ )
	{
		PackedEntity *blfrom = m_pEntityBaselines[iFrom][i];
		PackedEntity *blto = m_pEntityBaselines[iTo][i];

		if( !blfrom )
		{
			// make sure blto doesn't exists
			if ( blto )
			{
				// ups, we already had this entity but our ack got lost
				// we have to remove it again to stay in sync
				delete m_pEntityBaselines[iTo][i];
				m_pEntityBaselines[iTo][i] = nullptr;
			}
			continue;
		}

		if ( !blto )
		{
			// create new to baseline if none existed before
			blto = m_pEntityBaselines[iTo][i] = new PackedEntity();
			blto->m_pClientClass = nullptr;
			blto->m_pServerClass = nullptr;
			blto->m_ReferenceCount = 0;
		}

		contract_assert( blfrom->m_nEntityIndex == i );

		blto->m_nEntityIndex	= blfrom->m_nEntityIndex; 
		blto->m_pClientClass	= blfrom->m_pClientClass;
		blto->m_pServerClass	= blfrom->m_pServerClass;
		blto->CopyPackedData( blfrom->GetPackedData() );
	}
}

ClientClass *CClientState::GetClientClass( int index )
{
	contract_assert( index < m_nServerClasses );
	return m_pServerClasses[index].m_pClientClass;
}


void CClientState::UpdateInstanceBaseline( int nStringNumber )
{
	auto nSlot = m_BaselineHandles.find( nStringNumber );
	if ( nSlot != m_BaselineHandles.end() )
	{
		// Release old
		g_pSerializedEntities->ReleaseSerializedEntity( nSlot->second );
		nSlot->second = SERIALIZED_ENTITY_HANDLE_INVALID;
	}
	else
	{
		m_BaselineHandles.emplace( nStringNumber, SERIALIZED_ENTITY_HANDLE_INVALID );
	}
}

bool CClientState::GetClassBaseline( int iClass, SerializedEntityHandle_t *pHandle )
{
	if ( !( iClass >= 0 && iClass < m_nServerClasses ) ) Error("GetDynamicBaseline: invalid class index '%d'", iClass);

	// We lazily update these because if you connect to a server that's already got some dynamic baselines,
	// you'll get the baselines BEFORE you get the class descriptions.
	C_ServerClassInfo *pInfo = &m_pServerClasses[iClass];

	INetworkStringTable *pBaselineTable = GetStringTable( INSTANCE_BASELINE_TABLENAME );

	if ( !( pBaselineTable != nullptr ) ) Error("GetDynamicBaseline: NULL baseline table" );

	if ( pInfo->m_InstanceBaselineIndex == INVALID_STRING_INDEX )
	{
		// The key is the class index string.
		char str[64];
		V_snprintf( str, sizeof( str ), "%d", iClass );

		pInfo->m_InstanceBaselineIndex = pBaselineTable->FindStringIndex( str );

		if ( !( pInfo->m_InstanceBaselineIndex != INVALID_STRING_INDEX ) ) Error("GetDynamicBaseline: FindStringIndex(%s-%s) failed.", str, pInfo->m_ClassName );;
	}

	auto slot = m_BaselineHandles.find( pInfo->m_InstanceBaselineIndex );
	contract_assert( slot != m_BaselineHandles.end() );

	*pHandle = slot->second;
	if ( *pHandle == SERIALIZED_ENTITY_HANDLE_INVALID )
	{
		SerializedEntityHandle_t handle = g_pSerializedEntities->AllocateSerializedEntity( __FILE__, __LINE__ );

		int nLength = 0;
		const void *pData = pBaselineTable->GetStringUserData( pInfo->m_InstanceBaselineIndex, &nLength );

		bf_read readbuf( "UpdateInstanceBaseline", pData, nLength );

		RecvTable_ReadFieldList( pInfo->m_pClientClass->m_pRecvTable, readbuf, handle, -1, false );

		*pHandle = slot->second = handle;
	}

	return *pHandle != SERIALIZED_ENTITY_HANDLE_INVALID;
}

bool CClientState::SVCMsg_GameEventListBase( const ks::net::CSVCMsg_GameEventList& msg )
{
	CVProfScope _( "SVCMsg_GameEventList", 1, VPROF_BUDGETGROUP_OTHER_UNACCOUNTED, false, 0 );

	return g_GameEventManager.ParseEventList( msg );
}

bool CClientState::SVCMsg_GetCvarValue( const ks::net::CSVCMsg_GetCvarValue& msg )
{
	CVProfScope _( "SVCMsg_GetCvarValue", 1, VPROF_BUDGETGROUP_OTHER_UNACCOUNTED, false, 0 );

	// Prepare the response.
	CCLCMsg_RespondCvarValue_t returnMsg;

	returnMsg.cookie = msg.cookie;
	returnMsg.name = msg.cvar_name->c_str();
	returnMsg.value = "";
	returnMsg.status_code = eQueryCvarValueStatus_CvarNotFound;

	char tempValue[256];

	// Does any ConCommand exist with this name?
	const ConVar *pVar = g_pCVar->FindVar( msg.cvar_name->c_str() );
	if ( pVar )
	{
		if ( pVar->IsFlagSet( FCVAR_SERVER_CANNOT_QUERY ) )
		{
			// The server isn't allowed to query this.
			returnMsg.status_code = eQueryCvarValueStatus_CvarProtected;
		}
		else
		{
			returnMsg.status_code = eQueryCvarValueStatus_ValueIntact;

			if ( pVar->IsFlagSet( FCVAR_NEVER_AS_STRING ) )
			{
				// The cvar won't store a string, so we have to come up with a string for it ourselves.
				if ( fabs( pVar->GetFloat() - pVar->GetInt() ) < 0.001f )
				{
					V_snprintf( tempValue, sizeof( tempValue ), "%d", pVar->GetInt() );
				}
				else
				{
					V_snprintf( tempValue, sizeof( tempValue ), "%f", pVar->GetFloat() );
				}
				returnMsg.value = tempValue;
			}
			else
			{
				// The easy case..
				returnMsg.value = pVar->GetString();
			}
		}				
	}
	else
	{
		if ( g_pCVar->FindCommand( msg.cvar_name->c_str() ) )
			returnMsg.status_code = eQueryCvarValueStatus_NotACvar; // It's a command, not a cvar.
		else
			returnMsg.status_code = eQueryCvarValueStatus_CvarNotFound;
	}

	// Send back.
	m_NetChannel->SendNetMsg( returnMsg );
	return true;
}

bool CClientState::SVCMsg_SplitScreen( const ks::net::CSVCMsg_SplitScreen& msg )
{
#ifndef DEDICATED
	switch ( msg.type )
	{
	default:
		contract_assert( 0 );
		break;
	case ks::net::MSG_SPLITSCREEN_ADDUSER:
		{
			splitscreen->AddSplitScreenUser( msg.slot, msg.player_index );
		}
		break;
	case ks::net::MSG_SPLITSCREEN_REMOVEUSER:
		{
			splitscreen->RemoveSplitScreenUser( msg.slot, msg.player_index );
		}
		break;
	}
#endif

	return true;
}

bool CClientState::ChangeSplitscreenUser( int nSplitScreenUserSlot )
{
#ifndef DEDICATED
	contract_assert( splitscreen->IsValidSplitScreenSlot( nSplitScreenUserSlot ) );
	if ( !splitscreen->IsValidSplitScreenSlot( nSplitScreenUserSlot ) )
		return true;

	// Msg( "Networking changing slot to %d\n", msg->m_nSlot );
	splitscreen->SetActiveSplitScreenPlayerSlot( nSplitScreenUserSlot );
#endif
	return true;
}

bool CClientState::SVCMsg_CmdKeyValues( const ks::net::CSVCMsg_CmdKeyValues& msg )
{
#ifndef DEDICATED
	KeyValues *pMsgKeyValues = CmdKeyValuesHelper::SVCMsg_GetKeyValues( msg );
	KeyValues::AutoDelete autodelete_pMsgKeyValues( pMsgKeyValues );
	char const *szName = pMsgKeyValues->GetName();
	if ( !V_strcmp( szName, "dsp_player" ) )
	{
		extern void dsp_player_set( int val );
		dsp_player_set( pMsgKeyValues->GetInt() );
		return true;
	}

	KeyValues *pEvent = new KeyValues( "Client::CmdKeyValues" );
	pEvent->AddSubKey( autodelete_pMsgKeyValues.Detach() );
	pEvent->SetInt( "slot", m_nSplitScreenSlot );
	g_pMatchFramework->GetEventsSubscription()->BroadcastEvent( pEvent );

#endif
	return true;
}

bool CClientState::SVCMsg_EncryptedDataBase( const ks::net::CSVCMsg_EncryptedData& msg )
{
#ifndef DEDICATED
	// Decrypt the message and process embedded data
	char const *szKey = "";
	switch ( msg.key_type )
	{
	case kEncryptedMessageKeyType_Private:
		szKey = cl_decryptdata_key.GetString();
		break;
	case kEncryptedMessageKeyType_Public:
		szKey = cl_decryptdata_key_pub.GetString();
		break;
	}
	return CmdEncryptedDataMessageCodec::SVCMsg_EncryptedData_Process( msg, m_NetChannel, szKey );
#else
	return true;
#endif
}

int CClientState::GetViewEntity()
{
	return m_nViewEntity;
}


bool CClientState::ShouldUseDirectConnectAddress( const CAddressList &list ) const
{
	// Expired?
	if ( realtime > m_DirectConnectLobby.m_flEndTime )
		return false;
	// No server IP?
	if ( m_DirectConnectLobby.m_adrRemote.IsType<netadr_t>() && !m_DirectConnectLobby.m_adrRemote.AsType<netadr_t>().GetIPHostByteOrder() )
		return false;
	// Either joining unreserved server or same lobby ID
	if ( m_DirectConnectLobby.m_unLobbyID != 0ull && m_DirectConnectLobby.m_unLobbyID != m_nServerReservationCookie )
		return false;
	// Already in list
	if ( list.IsAddressInList( m_DirectConnectLobby.m_adrRemote ) )											
		return false;
	return true;
}


// ---------------------------------------------------------------------------------------- //
// IMatchAsyncOperation: dispatch on the operation kind
// ---------------------------------------------------------------------------------------- //

void CServerMsg::SendMsg( const ns_address &serverAdr, int socket, uint32 token )
{
	if ( m_kind == KIND_CHECK_RESERVATION )
		static_cast<CServerMsg_CheckReservation *>( this )->SendMsgImpl( serverAdr, socket, token );
	else
		static_cast<CServerMsg_Ping *>( this )->SendMsgImpl( serverAdr, socket, token );
}

uint64 IMatchAsyncOperation::GetResult()
{
	if ( m_kind == KIND_RESERVE_SERVER )
		return static_cast<CClientState::CAsyncOperation_ReserveServer *>( this )->GetResultImpl();
	return static_cast<CServerMsg *>( this )->m_result;
}

uint64 IMatchAsyncOperation::GetResultExtraInfo()
{
	if ( m_kind == KIND_RESERVE_SERVER )
		return static_cast<CClientState::CAsyncOperation_ReserveServer *>( this )->m_numGameSlotsForReservation;
	return 0;
}

void IMatchAsyncOperation::Abort()
{
	if ( m_kind != KIND_RESERVE_SERVER )
		m_eState = AOS_ABORTED;
}

void IMatchAsyncOperation::Release()
{
	switch ( m_kind )
	{
	case KIND_SERVER_PING: static_cast<CServerMsg_Ping *>( this )->ReleaseImpl(); break;
	case KIND_CHECK_RESERVATION: static_cast<CServerMsg_CheckReservation *>( this )->ReleaseImpl(); break;
	case KIND_RESERVE_SERVER: static_cast<CClientState::CAsyncOperation_ReserveServer *>( this )->ReleaseImpl(); break;
	}
}

void CClientState::CAsyncOperation_ReserveServer::ReleaseImpl()
{
	if ( m_pParent && m_pParent->m_pServerReservationOperation == this )
	{
		m_pParent->m_pServerReservationOperation = nullptr;
		m_pParent->m_pServerReservationCallback = nullptr;
	}
	delete this;
}

uint64 CClientState::CAsyncOperation_ReserveServer::GetResultImpl() {
	if ( m_eState != AOS_SUCCEEDED )
		return 0;
	static char buf[64];
	V_strcpy_safe( buf, ns_address_render( m_adr ).String() );
	return reinterpret_cast<uintp>( buf );
}

//-----------------------------------------------------------------------------
// Purpose: Sends a message to game server to reserve it for members of our
//			lobby for a short time to ensure everyone in lobby will be able to join.  
//			Server will send response accepting or denying reservation.  It will only
//			accept if it is empty and unreserved.
//-----------------------------------------------------------------------------
void CClientState::ReserveServer( const ns_address &netAdrPublic, const ns_address &netAdrPrivate, uint64 nServerReservationCookie,
									  KeyValues *pKVGameSettings, IMatchAsyncOperationCallback *pCallback, IMatchAsyncOperation **ppAsyncOperation )
{
	NET_SetMultiplayer( true );

	// Should not already have a reservation in progress -- should only attempt one reservation at a time
	contract_assert( !m_pServerReservationCallback );
	if ( m_pServerReservationCallback )
	{
		ReservationResponseReply_t reply;
		reply.m_adrFrom = m_netadrReserveServer.Get( 0 ).m_adrRemote;
		HandleReservationResponse( reply );
	}

	if ( ppAsyncOperation )
	{
		m_pServerReservationOperation = new CAsyncOperation_ReserveServer( this );
		*ppAsyncOperation = m_pServerReservationOperation;
	}

	m_pServerReservationCallback = pCallback;
	m_nServerReservationCookie = nServerReservationCookie;
	m_pKVGameSettings = pKVGameSettings->MakeCopy();
	
	m_flReservationMsgSendTime = std::numeric_limits<float>::min();
	m_nReservationMsgRetryNumber = 0;
	m_bEnteredPassword = false;
	m_netadrReserveServer.RemoveAll();
	m_netadrReserveServer.AddRemote( ns_address_render( netAdrPublic ).String(), "public" );

	if ( !netAdrPrivate.IsNull() )	// if we have a valid private address specified
		m_netadrReserveServer.AddRemote( ns_address_render( netAdrPrivate ).String(), "private" );

	if ( ShouldUseDirectConnectAddress( m_netadrReserveServer ) )
	{
		ConColorMsg( Color( 0, 255, 0, 255 ), "Adding direct connect address to reservation %s\n", ns_address_render( m_DirectConnectLobby.m_adrRemote ).String() );
		m_netadrReserveServer.AddRemote( ns_address_render( m_DirectConnectLobby.m_adrRemote ).String(), "direct" );
	}

	// send the reservation message
	SendReserveServerMsg();
}

bool CClientState::CheckServerReservation( const ns_address &netAdrPublic, uint64 nServerReservationCookie, uint32 uiReservationStage,
	IMatchAsyncOperationCallback *pCallback, IMatchAsyncOperation **ppAsyncOperation )
{
	contract_assert( ppAsyncOperation );
	if ( !ppAsyncOperation )
		return false;

	NET_SetMultiplayer( true );

	CServerMsg_CheckReservation *pSvReservationCheck = new CServerMsg_CheckReservation( this, pCallback, netAdrPublic, 
		m_Socket, nServerReservationCookie, uiReservationStage );
	*ppAsyncOperation = pSvReservationCheck;
	m_arrSvReservationCheck.push_back( pSvReservationCheck );

	return true;
}

bool CClientState::ServerPing( const ns_address &netAdrPublic,
	IMatchAsyncOperationCallback *pCallback, IMatchAsyncOperation **ppAsyncOperation )
{
	contract_assert( ppAsyncOperation );
	if ( !ppAsyncOperation )
		return false;

	NET_SetMultiplayer( true );

	CServerMsg_Ping *pSvPing = new CServerMsg_Ping( this, pCallback, netAdrPublic, m_Socket );
	*ppAsyncOperation = pSvPing;
	m_arrSvPing.push_back( pSvPing );

	return true;
}

//-----------------------------------------------------------------------------
// Purpose: Handles response from game server to reservation request
//-----------------------------------------------------------------------------
void CClientState::HandleReservationResponse( const ReservationResponseReply_t &reply )
{
	// Is this the address we expect?  (It might not if this is a very delayed response
	// from an earlier game server we tried to reserve on and subsequently gave up on.)
	bool bAddressMatches = ( reply.m_adrFrom.IsLoopback() || m_netadrReserveServer.IsAddressInList( reply.m_adrFrom ) );
	if ( !bAddressMatches )
		return;

	IMatchAsyncOperationCallback *pCallback = m_pServerReservationCallback;
	if ( reply.m_uiResponse != 2 )
	{
		m_pServerReservationCallback = nullptr;

		if ( m_pKVGameSettings )
		{
			m_pKVGameSettings->deleteThis();
			m_pKVGameSettings = nullptr;
		}
	}

	if ( !pCallback )
		return;

	// If we are expecting a response (have a callback to call) and the address matches what 
	// we expect, call the callback then clear it.

	if ( m_pServerReservationOperation )
	{
		if ( reply.m_uiResponse == 2 )
		{
			// Reservation pending response, reset retry counter
			m_nReservationMsgRetryNumber = 0;
			DevMsg( "[MM] Server %s reservation pending response waiting...\n", ns_address_render( reply.m_adrFrom ).String() );
			return;
		}

		m_pServerReservationOperation->m_eState = reply.m_uiResponse ? AOS_SUCCEEDED : AOS_FAILED;
		m_pServerReservationOperation->m_adr = reply.m_adrFrom;
		m_pServerReservationOperation->m_numGameSlotsForReservation = reply.m_numGameSlots;
	}

	(*pCallback)( m_pServerReservationOperation );
}

//-----------------------------------------------------------------------------
// Purpose: Resend a server reservation request if necessary
//-----------------------------------------------------------------------------
void CClientState::CheckForReservationResend()
{
	const float RESERVATION_RESEND_INTERVAL=3.0f;
	const float MAX_RESERVATION_RETRIES=2;

	if ( m_bWaitingForPassword )
		return;

	// do we have a reservation in progress?
	if ( !m_pServerReservationCallback )
		return;

	// is it time to resend?
	if ( ( net_time - m_flReservationMsgSendTime ) < RESERVATION_RESEND_INTERVAL ) 
		return;

	// fail if too many resends
	if ( m_nReservationMsgRetryNumber >= MAX_RESERVATION_RETRIES )
	{
		std::string desc;
		m_netadrReserveServer.Describe( desc );
		Msg( "[MM] Attempt to reserve server %s failed; timed out after %d attempts\n", desc.c_str(), m_nReservationMsgRetryNumber + 1 );
		
		ReservationResponseReply_t reply;
		reply.m_adrFrom = m_netadrReserveServer.Get( 0 ).m_adrRemote;
		HandleReservationResponse( reply );
		return;
	}

	m_nReservationMsgRetryNumber++;

	SendReserveServerMsg();
}

void CClientState::SendReserveServerChallenge()
{
	// Send to master asking for a challenge #
	for ( int i = 0; i < m_netadrReserveServer.Count(); ++i )
	{
		Msg( "[MM] Sending reservation request to %s\n", ns_address_render( m_netadrReserveServer.Get( i ).m_adrRemote ).String() );
		NET_OutOfBandDelayedPrintf( m_Socket, m_netadrReserveServer.Get( i ).m_adrRemote, GetPrivateIPDelayMsecs() * i, "%creserve0000000", A2S_GETCHALLENGE );
	}

	// Mark time of this attempt.
	m_flReservationMsgSendTime = net_time;	// for retransmit requests
}

void CClientState::HandleReserveServerChallengeResponse( int nChallengeNr )
{
	if ( !m_pServerReservationCallback )
		return;

	char	buffer[MAX_OOB_KEYVALUES+128];
	bf_write msg(buffer,sizeof(buffer));

	msg.WriteLong( CONNECTIONLESS_HEADER );
	msg.WriteByte( A2S_RESERVE );
	msg.WriteLong( GetHostVersion() );

	BuildReserveServerPayload( msg, nChallengeNr );

	for ( int i = 0; i < m_netadrReserveServer.Count(); ++i )
	{
		NET_SendPacket( nullptr, m_Socket, m_netadrReserveServer.Get( i ).m_adrRemote, msg.GetData(), msg.GetNumBytesWritten() );
	}
}

//-----------------------------------------------------------------------------
// Purpose: encrypts an 8-byte sequence
//-----------------------------------------------------------------------------
inline void Encrypt8ByteSequence( IceKey& cipher, const unsigned char *plainText, unsigned char *cipherText)
{
	cipher.encrypt(plainText, cipherText);
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void EncryptBuffer( IceKey& cipher, unsigned char *bufData, uint bufferSize)
{
	unsigned char *cipherText = bufData;
	unsigned char *plainText = bufData;
	uint bytesEncrypted = 0;

	while (bytesEncrypted < bufferSize)
	{
		// encrypt 8 byte section
		Encrypt8ByteSequence( cipher, plainText, cipherText);
		bytesEncrypted += 8;
		cipherText += 8;
		plainText += 8;
	}
}

void CClientState::BuildReserveServerPayload( bf_write &msg, int nChallengeNr )
{
	char	buffer[MAX_OOB_KEYVALUES+128];
	bf_write payload(buffer,sizeof(buffer));

	// Magic # to ensure icey decrypt worked
	payload.WriteLong( 0xfeedbeef );

	// send the cookie that everyone in the joining party will provide to let them into the reserved server
	payload.WriteLongLong( m_nServerReservationCookie );

	int nSettingsLength = 0;
	ks::byte_writer buf;
	// binary keyvalues are written in the platform-native byte order
	if ( m_pKVGameSettings )
	{
		// if we have KeyValues with game settings, convert to binary blob
		m_pKVGameSettings->WriteAsBinary( buf );
		nSettingsLength = buf.size();
		// make sure it's not going to overflow one UDP packet
		contract_assert( nSettingsLength <= MAX_OOB_KEYVALUES );
		if ( nSettingsLength > MAX_OOB_KEYVALUES )
		{
			ReservationResponseReply_t reply;
			reply.m_adrFrom = m_netadrReserveServer.Get( 0 ).m_adrRemote;
			HandleReservationResponse( reply );
			return;
		}
	}

	// write # of bytes in game settings keyvalues
	payload.WriteLong( nSettingsLength );
	if ( nSettingsLength > 0 )
	{
		// write game setting keyvalues
		payload.WriteBytes( buf.data(), nSettingsLength );
	}

	// Pad it to multiple of 8 bytes
	while ( payload.GetNumBytesWritten() % 8 )
	{
		payload.WriteByte( 0 );
	}

	IceKey cipher(1); /* medium encryption level */
	unsigned char ucEncryptionKey[8] = { 0 };
	*( int * )&ucEncryptionKey[ 0 ] = ( nChallengeNr ^ 0x5ef8ce12 );
	*( int * )&ucEncryptionKey[ 4 ] = ( nChallengeNr ^ 0xaa98e42c );

	cipher.set( ucEncryptionKey );

	EncryptBuffer( cipher, (byte *)payload.GetBasePointer(), payload.GetNumBytesWritten() );
	msg.WriteLong( payload.GetNumBytesWritten() );

	msg.WriteBytes( payload.GetBasePointer(), payload.GetNumBytesWritten() );
}

//-----------------------------------------------------------------------------
// Purpose: Sends a server reservation request
//-----------------------------------------------------------------------------
void CClientState::SendReserveServerMsg()
{
	// The PC uses a more complicated challenge response system to prevent DDoS style attacks
	SendReserveServerChallenge();
	return;
}

#ifndef DEDICATED
CSetActiveSplitScreenPlayerGuard::CSetActiveSplitScreenPlayerGuard( char const *pchContext, int nLine, int slot )
{
	m_pchContext = pchContext;
	m_nLine = nLine;
	m_nSaveSlot = splitscreen->SetActiveSplitScreenPlayerSlot( slot );
	m_bResolvable = splitscreen->SetLocalPlayerIsResolvable( pchContext, nLine, true );
}

CSetActiveSplitScreenPlayerGuard::~CSetActiveSplitScreenPlayerGuard()
{
	splitscreen->SetActiveSplitScreenPlayerSlot( m_nSaveSlot );
	splitscreen->SetLocalPlayerIsResolvable( m_pchContext, m_nLine, m_bResolvable );
}
#endif

//-----------------------------------------------------------------------------
// Members whose implementation depends on the client state kind (game / HLTV relay)
//-----------------------------------------------------------------------------
void CClientState::Clear()
{
	if ( m_state_kind == state_kind_t::hltv )
		hltv_Clear();
	else
		game_Clear();
}

void CClientState::ConnectionClosing( const char *reason )
{
	if ( m_state_kind == state_kind_t::hltv )
		hltv_ConnectionClosing( reason );
	else
		game_ConnectionClosing( reason );
}

void CClientState::ConnectionCrashed( const char *reason )
{
	if ( m_state_kind == state_kind_t::hltv )
		hltv_ConnectionCrashed( reason );
	else
		game_ConnectionCrashed( reason );
}

void CClientState::ConnectionStart( INetChannel *chan )
{
	if ( m_state_kind == state_kind_t::hltv )
		ConnectionStartBase( chan );
	else
		game_ConnectionStart( chan );
}

void CClientState::ConnectionStop()
{
	if ( m_state_kind == state_kind_t::hltv )
		ConnectionStopBase();
	else
		game_ConnectionStop();
}

void CClientState::Disconnect( bool bShowMainMenu )
{
	if ( m_state_kind == state_kind_t::hltv )
		hltv_Disconnect( bShowMainMenu );
	else
		game_Disconnect( bShowMainMenu );
}

void CClientState::FileDenied( const char *fileName, unsigned int transferID, bool isReplayDemoFile )
{
	if ( m_state_kind == state_kind_t::hltv )
		FileDeniedBase( fileName, transferID, isReplayDemoFile );
	else
		game_FileDenied( fileName, transferID, isReplayDemoFile );
}

void CClientState::FileReceived( const char *fileName, unsigned int transferID, bool isReplayDemoFile )
{
	if ( m_state_kind == state_kind_t::hltv )
		FileReceivedBase( fileName, transferID, isReplayDemoFile );
	else
		game_FileReceived( fileName, transferID, isReplayDemoFile );
}

void CClientState::FileRequested( const char *fileName, unsigned int transferID, bool isReplayDemoFile )
{
	if ( m_state_kind == state_kind_t::hltv )
		FileRequestedBase( fileName, transferID, isReplayDemoFile );
	else
		game_FileRequested( fileName, transferID, isReplayDemoFile );
}

void CClientState::FullConnect( const ns_address &adr )
{
	if ( m_state_kind == state_kind_t::hltv )
		FullConnectBase( adr );
	else
		game_FullConnect( adr );
}

const char * CClientState::GetCDKeyHash()
{
	return m_state_kind == state_kind_t::hltv ? hltv_GetCDKeyHash() : game_GetCDKeyHash();
}

const char * CClientState::GetClientName()
{
	return m_state_kind == state_kind_t::hltv ? hltv_GetClientName() : GetClientNameBase();
}

int CClientState::GetConnectionRetryNumber() const
{
	return m_state_kind == state_kind_t::hltv ? hltv_GetConnectionRetryNumber() : GetConnectionRetryNumberBase();
}

bool CClientState::HookClientStringTable( char const *tableName )
{
	return m_state_kind == state_kind_t::hltv ? hltv_HookClientStringTable( tableName ) : game_HookClientStringTable( tableName );
}

void CClientState::InstallStringTableCallback( char const *tableName )
{
	if ( m_state_kind == state_kind_t::hltv )
		hltv_InstallStringTableCallback( tableName );
	else
		game_InstallStringTableCallback( tableName );
}

bool CClientState::IsClientStateTv() const
{
	return m_state_kind == state_kind_t::hltv ? hltv_IsClientStateTv() : IsClientStateTvBase();
}

bool CClientState::NETMsg_PlayerAvatarData( const ks::net::CNETMsg_PlayerAvatarData& msg )
{
	return m_state_kind == state_kind_t::hltv ? hltv_NETMsg_PlayerAvatarData( msg ) : NETMsg_PlayerAvatarDataBase( msg );
}

bool CClientState::NETMsg_SetConVar( const ks::net::CNETMsg_SetConVar& msg )
{
	return m_state_kind == state_kind_t::hltv ? hltv_NETMsg_SetConVar( msg ) : NETMsg_SetConVarBase( msg );
}

bool CClientState::NETMsg_StringCmd( const ks::net::CNETMsg_StringCmd& msg )
{
	return m_state_kind == state_kind_t::hltv ? hltv_NETMsg_StringCmd( msg ) : game_NETMsg_StringCmd( msg );
}

bool CClientState::NETMsg_Tick( const ks::net::CNETMsg_Tick& msg )
{
	return m_state_kind == state_kind_t::hltv ? NETMsg_TickBase( msg ) : game_NETMsg_Tick( msg );
}

void CClientState::PacketEnd()
{
	if ( m_state_kind == state_kind_t::hltv )
		hltv_PacketEnd();
	else
		game_PacketEnd();
}

void CClientState::PacketStart( int incoming_sequence, int outgoing_acknowledged )
{
	if ( m_state_kind == state_kind_t::hltv )
		PacketStartBase( incoming_sequence, outgoing_acknowledged );
	else
		game_PacketStart( incoming_sequence, outgoing_acknowledged );
}

bool CClientState::ProcessConnectionlessPacket( struct netpacket_s *packet )
{
	return m_state_kind == state_kind_t::hltv ? ProcessConnectionlessPacketBase( packet ) : game_ProcessConnectionlessPacket( packet );
}

void CClientState::ReadPacketEntities( CEntityReadInfo &u )
{
	if ( m_state_kind == state_kind_t::hltv )
		hltv_ReadPacketEntities( u );
	else
		game_ReadPacketEntities( u );
}

void CClientState::RunFrame()
{
	if ( m_state_kind == state_kind_t::hltv )
		hltv_RunFrame();
	else
		game_RunFrame();
}

bool CClientState::SVCMsg_BSPDecal( const ks::net::CSVCMsg_BSPDecal& msg )
{
	return m_state_kind == state_kind_t::hltv ? hltv_SVCMsg_BSPDecal( msg ) : game_SVCMsg_BSPDecal( msg );
}

bool CClientState::SVCMsg_ClassInfo( const ks::net::CSVCMsg_ClassInfo& msg )
{
	return m_state_kind == state_kind_t::hltv ? hltv_SVCMsg_ClassInfo( msg ) : game_SVCMsg_ClassInfo( msg );
}

bool CClientState::SVCMsg_CrosshairAngle( const ks::net::CSVCMsg_CrosshairAngle& msg )
{
	return m_state_kind == state_kind_t::hltv ? hltv_SVCMsg_CrosshairAngle( msg ) : game_SVCMsg_CrosshairAngle( msg );
}

bool CClientState::SVCMsg_EncryptedData( const ks::net::CSVCMsg_EncryptedData& msg )
{
	return m_state_kind == state_kind_t::hltv ? hltv_SVCMsg_EncryptedData( msg ) : SVCMsg_EncryptedDataBase( msg );
}

bool CClientState::SVCMsg_EntityMsg( const ks::net::CSVCMsg_EntityMsg& msg )
{
	return m_state_kind == state_kind_t::hltv ? hltv_SVCMsg_EntityMsg( msg ) : game_SVCMsg_EntityMsg( msg );
}

bool CClientState::SVCMsg_FixAngle( const ks::net::CSVCMsg_FixAngle& msg )
{
	return m_state_kind == state_kind_t::hltv ? hltv_SVCMsg_FixAngle( msg ) : game_SVCMsg_FixAngle( msg );
}

bool CClientState::SVCMsg_GameEvent( const ks::net::CSVCMsg_GameEvent& msg )
{
	return m_state_kind == state_kind_t::hltv ? hltv_SVCMsg_GameEvent( msg ) : game_SVCMsg_GameEvent( msg );
}

bool CClientState::SVCMsg_GameEventList( const ks::net::CSVCMsg_GameEventList &msg )
{
	return m_state_kind == state_kind_t::hltv ? hltv_SVCMsg_GameEventList( msg ) : SVCMsg_GameEventListBase( msg );
}

bool CClientState::SVCMsg_Menu( const ks::net::CSVCMsg_Menu& msg )
{
	return m_state_kind == state_kind_t::hltv ? hltv_SVCMsg_Menu( msg ) : SVCMsg_MenuBase( msg );
}

bool CClientState::SVCMsg_PacketEntities( const ks::net::CSVCMsg_PacketEntities& msg )
{
	return m_state_kind == state_kind_t::hltv ? hltv_SVCMsg_PacketEntities( msg ) : game_SVCMsg_PacketEntities( msg );
}

bool CClientState::SVCMsg_PaintmapData( const ks::net::CSVCMsg_PaintmapData& msg )
{
	return m_state_kind == state_kind_t::hltv ? hltv_SVCMsg_PaintmapData( msg ) : game_SVCMsg_PaintmapData( msg );
}

bool CClientState::SVCMsg_Prefetch( const ks::net::CSVCMsg_Prefetch& msg )
{
	return m_state_kind == state_kind_t::hltv ? hltv_SVCMsg_Prefetch( msg ) : game_SVCMsg_Prefetch( msg );
}

bool CClientState::SVCMsg_ServerInfo( const ks::net::CSVCMsg_ServerInfo& msg )
{
	return m_state_kind == state_kind_t::hltv ? hltv_SVCMsg_ServerInfo( msg ) : game_SVCMsg_ServerInfo( msg );
}

bool CClientState::SVCMsg_SetPause( const ks::net::CSVCMsg_SetPause& msg )
{
	return m_state_kind == state_kind_t::hltv ? SVCMsg_SetPauseBase( msg ) : game_SVCMsg_SetPause( msg );
}

bool CClientState::SVCMsg_SetView( const ks::net::CSVCMsg_SetView& msg )
{
	return m_state_kind == state_kind_t::hltv ? hltv_SVCMsg_SetView( msg ) : SVCMsg_SetViewBase( msg );
}

bool CClientState::SVCMsg_Sounds( const ks::net::CSVCMsg_Sounds& msg )
{
	return m_state_kind == state_kind_t::hltv ? hltv_SVCMsg_Sounds( msg ) : game_SVCMsg_Sounds( msg );
}

bool CClientState::SVCMsg_TempEntities( const ks::net::CSVCMsg_TempEntities& msg )
{
	return m_state_kind == state_kind_t::hltv ? hltv_SVCMsg_TempEntities( msg ) : game_SVCMsg_TempEntities( msg );
}

bool CClientState::SVCMsg_UserMessage( const ks::net::CSVCMsg_UserMessage& msg )
{
	return m_state_kind == state_kind_t::hltv ? hltv_SVCMsg_UserMessage( msg ) : game_SVCMsg_UserMessage( msg );
}

bool CClientState::SVCMsg_VoiceData( const ks::net::CSVCMsg_VoiceData& msg )
{
	return m_state_kind == state_kind_t::hltv ? hltv_SVCMsg_VoiceData( msg ) : game_SVCMsg_VoiceData( msg );
}

bool CClientState::SVCMsg_VoiceInit( const ks::net::CSVCMsg_VoiceInit& msg )
{
	return m_state_kind == state_kind_t::hltv ? hltv_SVCMsg_VoiceInit( msg ) : game_SVCMsg_VoiceInit( msg );
}

bool CClientState::SetSignonState( int state, int count, const ks::net::CNETMsg_SignonState *msg )
{
	return m_state_kind == state_kind_t::hltv ? hltv_SetSignonState( state, count, msg ) : game_SetSignonState( state, count, msg );
}
