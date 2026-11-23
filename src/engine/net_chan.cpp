// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2010 Valve Corporation

// Purpose: net_chan.cpp: implementation of the CNetChan_t struct.

import std;
import std.compat;
import ks.core.basetypes;
import ks.core.color;
import ks.core.dbg;
import ks.core.platform;
import ks.core.types;
import ks.core.vprof;
import ks.core.wchartypes;
import ks.platform;
import ks.tier1.bitbuf;
import ks.tier1.convar;
import ks.tier1.cvar;
import ks.tier1.iconvar;
import ks.tier1.icvar;
import ks.tier1.interfaces;
import ks.tier1.keyvalues;
import ks.tier1.netadr;
import ks.tier1.ns_address;
import ks.tier1.strtools;
import ks.tier1.vector_ops;
#include "net_chan.h"
#include "engine/net/ffi.rs.h"
#include "filesystem_engine.h"
#include "demo.h"
#include "cl_demo.h"
#include "hltvdemo.h"
#include "protocol.h"
#include "inetmsghandler.h"
#include "host.h"
#include "netmessages.h"
#include "datacache/imdlcache.h"
#include "net_ws_headers.h"									// need SOCKET
#include "net_ws_queued_packet_sender.h"
#include "filesystem_init.h"
#include "baseclient.h"
#include "baseclientstate.h"


static constexpr auto kMaxRoutablePayload = ks::IntToString<MAX_ROUTABLE_PAYLOAD>();


ConVar net_showudp( "net_showudp", "0", FCVAR_RELEASE, "Dump UDP packets summary to console" );
ConVar net_showudp_oob( "net_showudp_oob", "0", FCVAR_RELEASE, "Dump OOB UDP packets summary to console" );
ConVar net_showudp_remoteonly( "net_showudp_remoteonly", "0", FCVAR_RELEASE, "Dump non-loopback udp only" );

ConVar net_blocksize( "net_maxfragments", kMaxRoutablePayload.c_str(), 0, "Max reliable bytes per packet", true, 256, true, MAX_ROUTABLE_PAYLOAD );

static ConVar net_showmsg( "net_showmsg", "0", FCVAR_DEVELOPMENTONLY, "Show incoming message: <0|1|name>" );
static ConVar net_showfragments( "net_showfragments", "0", 0, "Show file requests and transfers: <1|2>" );
static ConVar net_showpeaks( "net_showpeaks", "0", 0, "Show messages for large packets only: <size>" );
static ConVar net_blockmsg( "net_blockmsg", "0", FCVAR_CHEAT, "Discards incoming message: <0|1|name>" ); // "none" here is bad, causes superfluous strcmp on every net message
static ConVar net_showdrop( "net_showdrop", "0", FCVAR_DEVELOPMENTONLY, "Show dropped packets in console" );
static ConVar net_chokeloopback( "net_chokeloop", "0", FCVAR_DEVELOPMENTONLY, "Apply bandwidth choke to loopback packets" );
static ConVar net_maxfilesize( "net_maxfilesize", "16", 0, "Maximum allowed file size for uploading in MB", true, 0, true, 63 );
static ConVar net_maxcleartime( "net_maxcleartime", "4.0", 0, "Max # of seconds we can wait for next packets to be sent based on rate setting (0 == no limit)." );
static ConVar net_droponsendoverflow( "net_droponsendoverflow", "0", FCVAR_RELEASE, "If enabled, channel will drop client when sending too much data causes buffer overrun" );

extern ConVar net_maxroutable;
extern ConVar sv_maxroutable;

// If the network connection hasn't been active in this many seconds, display some warning text.
constexpr auto CONNECTION_PROBLEM_TIME = 4.0f; // assume network problem after this time

// FileRecord flags
constexpr std::uint8_t FILE_REPLAY_DEMO = 1;

template< class F > decltype( auto ) INetChannel::Handler( F &&f )
{
	return std::visit( [&]( auto *h ) -> decltype( auto ) { return f( *h ); }, m_MessageHandler );
}

bool INetChannel::HasHandler() const
{
	return std::visit( []( auto *h ) { return h != nullptr; }, m_MessageHandler );
}

bool INetChannel::IsLoopback() const
{
	return remote_address.IsLoopback();		
}

bool INetChannel::IsNull() const
{
	return remote_address.IsNull();
}

void INetChannel::Clear()
{
	m_Chan->clear();
	m_bStopProcessing = true;
	Reset();
}

unsigned int INetChannel::RequestFile(const char *filename, bool bIsReplayDemoFile	)
{
	m_FileRequestCounter++;

	if ( net_showfragments.GetInt() == 2 )
	{
		DevMsg("RequestFile: %s (ID %i)\n", filename, m_FileRequestCounter );
	}

	CNETMsg_File_t file;
	file.transfer_id = m_FileRequestCounter;
	file.file_name = filename;
	file.is_replay_demo_file = bIsReplayDemoFile;
	file.deny = 0;
	file.WriteToBuffer( m_StreamReliable );

	return m_FileRequestCounter;
}

void INetChannel::DenyFile(const char *filename, unsigned int transferID, bool bIsReplayDemoFile )
{
	if ( net_showfragments.GetInt() == 2 )
	{
		DevMsg("DenyFile: %s (ID %i)\n", filename, transferID );
	}

	CNETMsg_File_t file;
	file.transfer_id = transferID;
	file.file_name = filename;
	file.is_replay_demo_file = bIsReplayDemoFile;
	file.deny = 1;
	file.WriteToBuffer( m_StreamReliable );
}

bool INetChannel::SendFile(const char *filename, unsigned int transferID, bool bIsReplayDemoFile )
{
	if ( IsNull() )
		return true;

	if ( !filename )
		return false;

	const char *sendfile = filename;
	while( sendfile[0] && PATHSEPARATOR( sendfile[0] ) )
	{
		sendfile = sendfile + 1;
	}

	// Don't transfer exe, vbs, com, bat-type files.
	if ( !IsValidFileForTransfer( sendfile ) )
		return false;

	if ( !QueueFile( sendfile, transferID, bIsReplayDemoFile ) )
	{
		DenyFile( sendfile, transferID, bIsReplayDemoFile ); // send host a deny message
		return false;
	}

	if ( net_showfragments.GetInt() == 2 )
	{
		DevMsg("SendFile: %s (ID %i)\n", sendfile, transferID );
	}

	return true;
}

bool INetChannel::QueueFile( const char *filename, unsigned int transferID, bool bIsReplayDemoFile )
{
	const char *pPathID = "GAME";

	FileHandle_t file = g_pFileSystem->Open( filename, "rb", pPathID );
	if ( file == FILESYSTEM_INVALID_HANDLE )
	{
		ConMsg( "SendFile: couldn't open '%s'.\n", filename );
		return false;
	}

	const int totalBytes = g_pFileSystem->Size( file );
	if ( totalBytes < 0 || totalBytes >= net_maxfilesize.GetInt() * 1024 * 1024 )
	{
		ConMsg( "SendFile: '%s' size exceeds net_maxfilesize limit (%i MB).\n", filename, net_maxfilesize.GetInt() );
		g_pFileSystem->Close( file );
		return false;
	}

	std::vector<byte> data( totalBytes );
	const bool bRead = g_pFileSystem->Read( data.data(), totalBytes, file ) == totalBytes;
	g_pFileSystem->Close( file );
	if ( !bRead )
	{
		ConMsg( "SendFile: couldn't read '%s'.\n", filename );
		return false;
	}

	if ( !m_Chan->queue_file( transferID, { (const uint8_t *)filename, std::strlen( filename ) }, bIsReplayDemoFile ? FILE_REPLAY_DEMO : 0, { data.data(), data.size() } ) )
	{
		ConMsg( "SendFile: couldn't queue '%s' (name too long or send queue full).\n", filename );
		return false;
	}
	return true;
}

bool INetChannel::EnqueueVeryLargeAsyncTransfer( INetMessage &msg )
{
	if ( IsNull() )
		return true;

	std::vector<byte> buffer( NET_MAX_PAYLOAD );
	bf_write bufWrite( buffer.data(), NET_MAX_PAYLOAD );
	if ( !msg.WriteToBuffer( bufWrite ) )
	{
		Warning( "EnqueueVeryLargeAsyncTransfer %s: buffer overflow (maxsize = %d)!\n", GetAddress(), NET_MAX_PAYLOAD );
		contract_assert( 0 );

		if ( net_droponsendoverflow.GetBool() )
		{
			Handler( [&]( auto &h ) { return h.ConnectionCrashed( "Buffer overflow in EnqueueVeryLargeAsyncTransfer" ); } );
		}

		return false;
	}

	if ( !bufWrite.GetNumBytesWritten() )
		return false;

	if ( net_showfragments.GetInt() == 2 )
	{
		DevMsg( "EnqueueVeryLargeAsyncTransfer: %s (%d bytes)\n", msg.GetName(), bufWrite.GetNumBytesWritten() );
	}

	if ( !m_Chan->queue_file( 0, {}, 0, { buffer.data(), std::size_t( bufWrite.GetNumBytesWritten() ) } ) )
	{
		SendOverflow( "EnqueueVeryLargeAsyncTransfer" );
		return false;
	}
	return true;
}

// The packet layer's send queue is full: warn, and drop the connection if net_droponsendoverflow.
void INetChannel::SendOverflow( const char *what )
{
	Warning( "%s %s: send queue full!\n", what, GetAddress() );
	if ( net_droponsendoverflow.GetBool() )
		Handler( [&]( auto &h ) { return h.ConnectionCrashed( "Send queue overflow" ); } );
}

void INetChannel::Shutdown(const char *pReason)
{
	// send discconect

	if ( m_Socket < 0 )
		return;

	Clear(); // free all buffers (reliable & unreliable)

	if ( pReason )
	{
		// send disconnect message
		CNETMsg_Disconnect_t disconnect;
		disconnect.text = pReason;
		disconnect.WriteToBuffer( m_StreamUnreliable );
		Transmit();	// push message out
	}

	// signals that netchannel isn't valid anymore
	m_Socket = -1; 
	remote_address.Clear();
	m_szRemoteAddressName[0] = '\0';

	if ( HasHandler() )
	{
		Handler( [&]( auto &h ) { return h.ConnectionClosing( pReason ); } );
		m_MessageHandler = {};
	}

	// free net messages
	for ( int i = 0; i < std::ssize( m_NetMessages ); i++ )
	{
		std::vector< INetMessageBinder * >& Messages = m_NetMessages[ i ];

		for( int j = std::ssize( Messages ) - 1; j >= 0; j-- )
		{
			Messages[ j ]->SetNetChannel( nullptr );
		}
	}

	m_NetMessages.clear(); m_NetMessages.shrink_to_fit();


	m_DemoRecorder = {};

	if ( m_bProcessingMessages )
	{
		NET_RemoveNetChannel( this, false );	// Delay the deletion or it'll crash in the message-processing loop.
		m_bShouldDelete = true;
	}
	else
	{
		NET_RemoveNetChannel( this, true );
	}
}

INetChannel::INetChannel()
{
	m_pActiveChannel = this;
	m_nMaxRoutablePayloadSize = MAX_ROUTABLE_PAYLOAD;
	m_bProcessingMessages = false;
	m_bShouldDelete = false;
	m_bStopProcessing = false;
	m_Socket = -1; // invalid
	remote_address.Clear();
	m_szRemoteAddressName[0] = '\0';
	last_received = 0;
	connect_time = 0;
	
	V_strncpy( m_Name, "", sizeof(m_Name) ); 

	m_MessageHandler = {};
	m_DemoRecorder = {};

	m_StreamUnreliable.SetDebugName( "netchan_t::unreliabledata" );
	m_StreamReliable.SetDebugName( "netchan_t::reliabledata" );

	m_Rate		= DEFAULT_RATE;
	m_Timeout	= SIGNON_TIME_OUT;

	m_nOutSequenceNr = 1;
	m_nInSequenceNr = 0;
	m_nOutSequenceNrAck = 0;

	ResetChannel( 0, true );	// a placeholder until Setup, so Clear/Shutdown are always safe

	m_MaxReliablePayloadSize = 	NET_MAX_PAYLOAD;

	m_FileRequestCounter = 0;
	m_nQueuedPackets = 0;

	m_flRemoteFrameTime = 0;
	m_flRemoteFrameTimeStdDeviation = 0;
	m_flRemoteFrameStartTimeStdDeviation = 0;

	m_bWasLastMessageReliable = false;

	FlowReset();
}

INetChannel::~INetChannel()
{
	Shutdown("NetChannel removed.");
}

void INetChannel::ChannelDrop::operator()( ks::net::Channel *chan ) const
{
	rust::Box<ks::net::Channel>::from_raw( chan );
}

void INetChannel::ResetChannel( unsigned int session, bool loopback )
{
	m_Chan.reset( ks::net::new_channel( session, loopback ).into_raw() );
	m_Chan->set_file_cap( std::size_t( net_maxfilesize.GetInt() ) << 20 );
}

/*
==============
INetChannel::Setup

called to open a channel to a remote system
==============
*/
void INetChannel::Setup( int sock, const ns_address &adr, const char * name, net_handler handler, unsigned int challenge )
{
	contract_assert( name ); 
	contract_assert( std::visit( []( auto *h ) { return h != nullptr; }, handler ) );

	m_Socket = sock;

	remote_address = adr;
	V_strcpy_safe( m_szRemoteAddressName, ns_address_render( remote_address ).String() );

	last_received		= net_time;
	connect_time		= net_time;
	
	V_strncpy( m_Name, name, sizeof(m_Name) ); 

	m_MessageHandler = handler;

	m_DemoRecorder = {};


	SetMaxBufferSize( false, NET_MAX_DATAGRAM_PAYLOAD );

	SetMaxBufferSize( false, NET_MAX_DATAGRAM_PAYLOAD, true ); //Set up voice buffer

	SetMaxBufferSize( true, NET_MAX_PAYLOAD );

	m_Rate		= DEFAULT_RATE;
	m_Timeout	= SIGNON_TIME_OUT;

	m_nOutSequenceNr = 1;
	m_nInSequenceNr = 0;
	m_nOutSequenceNrAck = 0;
	m_nChokedPackets = 0;
	m_fClearTime = 0.0;

	ResetChannel( challenge, IsLoopback() || !NET_IsMultiplayer() );
	
	if ( NET_IsMultiplayer() )
	{
		m_MaxReliablePayloadSize = 	net_blocksize.GetInt();
	}
	else
	{
		m_MaxReliablePayloadSize = 	NET_MAX_PAYLOAD;
	}

	FlowReset();

	// NOPs pad recorded demo packets
	m_NETMsgNOP.Bind< CNETMsg_NOP_t >( this, std::bind_front( &INetChannel::NETMsg_NOP, this ) );
	m_NETMsgDisconnect.Bind< CNETMsg_Disconnect_t >( this, std::bind_front( &INetChannel::NETMsg_Disconnect, this ) );
	m_NETMsgFile.Bind< CNETMsg_File_t >( this, std::bind_front( &INetChannel::NETMsg_File, this ) );
	m_NETMsgSplitScreenUser.Bind< CNETMsg_SplitScreenUser_t >( this, std::bind_front( &INetChannel::NETMsg_SplitScreenUser, this ) );

	// tell message handler to register known netmessages
	Handler( [&]( auto &h ) { return h.ConnectionStart( this ); } );
}

void INetChannel::GetSequenceData( int &nOutSequenceNr, int &nInSequenceNr, int &nOutSequenceNrAck )
{
	nOutSequenceNr = m_nOutSequenceNr;
	nInSequenceNr = m_nInSequenceNr;
	nOutSequenceNrAck = m_nOutSequenceNrAck;
}

void INetChannel::SetSequenceData( int nOutSequenceNr, int nInSequenceNr, int nOutSequenceNrAck )
{
	contract_assert( IsPlayback() );

	m_nOutSequenceNr = nOutSequenceNr;
	m_nInSequenceNr = nInSequenceNr;
	m_nOutSequenceNrAck = nOutSequenceNrAck;
}

void INetChannel::SetDemoRecorder( net_demo_recorder recorder )
{
	m_DemoRecorder = recorder;
}

void INetChannel::SetTimeout(float seconds, bool bForceExact /*= false*/)
{
	m_Timeout = seconds;

	// Exact setting doesn't require validation
	if ( bForceExact )
		return;

	if ( m_Timeout > 3600.0f )
	{
		m_Timeout = 3600.0f; // 1 hour maximum
	} 
	else if ( m_Timeout <= 0.0f )
	{
		m_Timeout = -1.0f;	// never time out (demo files)
	}
	else if ( m_Timeout < CONNECTION_PROBLEM_TIME )
	{
		m_Timeout = CONNECTION_PROBLEM_TIME; // allow at least this minimum
	}
}

void INetChannel::SetMaxBufferSize(bool bReliable, int nBytes, bool bVoice )
{
	// force min/max sizes 4-96kB
	nBytes = clamp( nBytes, NET_MAX_DATAGRAM_PAYLOAD, NET_MAX_PAYLOAD );

	bf_write *stream;
	std::vector<byte> *buffer;

	if ( bReliable )
	{
		stream = &m_StreamReliable;
		buffer = &m_ReliableDataBuffer;
	}
	else if ( bVoice == true )
	{
		stream = &m_StreamVoice;
		buffer = &m_VoiceDataBuffer;
	}
	else
	{
		stream = &m_StreamUnreliable;
		buffer = &m_UnreliableDataBuffer;
	}

	if ( std::ssize( *buffer ) == nBytes )
		return;

	byte	*copybuf = nullptr;
	int		copybits = stream->GetNumBitsWritten();
	int		copybytes = Bits2Bytes( copybits );

	if ( copybytes >= nBytes )
	{
		ConMsg("INetChannel::SetMaxBufferSize: cant preserve exiting data %i>%i.\n", copybytes, nBytes );
		return;
	}

	if ( copybits > 0 )
	{
		copybuf = new byte[ copybytes ];
		V_memcpy( copybuf, buffer->data(), copybytes );
	}

	buffer->assign( nBytes, 0 );

	if ( copybits > 0 )
	{
		V_memcpy( buffer->data(), copybuf, copybytes );
		delete [] copybuf;
		copybuf = nullptr;
	}

	stream->StartWriting( buffer->data(), nBytes, copybits );
	
}

void INetChannel::SetFileTransmissionMode( bool bBackgroundMode )
{
	m_Chan->set_background( bBackgroundMode );
}

void INetChannel::SetDataRate(float rate)
{
	m_Rate = clamp( rate, MIN_RATE, MAX_RATE );
}

const char * INetChannel::GetName() const
{
	return m_Name;
}

const char * INetChannel::GetAddress() const
{
	return m_szRemoteAddressName;
}


int INetChannel::GetDropNumber() const
{
	return m_PacketDrop;
}

/*
===============
INetChannel::CanPacket

Returns true if the bandwidth choke isn't active
================
*/
bool INetChannel::CanPacket () const
{
	// Never choke loopback packets.
	if ( !net_chokeloopback.GetInt() && remote_address.IsLoopback() )
	{
		return true;
	}

	if ( HasQueuedPackets() )
	{
		return false;
	}

	return m_fClearTime < net_time;
}

bool INetChannel::IsPlayback( void ) const
{
#if !defined(DEDICATED)
	return demoplayer->IsPlayingBack();
#else
	return false;
#endif
}

void INetChannel::FlowReset( void )
{
	V_memset( m_DataFlow, 0, sizeof( m_DataFlow ) );
	V_memset( m_MsgStats, 0, sizeof( m_MsgStats ) );
}

void INetChannel::FlowNewPacket(int flow, int seqnr, int acknr, int nChoked, int nDropped, int nSize )
{
	netflow_t * pflow = &m_DataFlow[ flow ];
	
	// if frame_number != ( current + 1 ) mark frames between as invalid

	netframe_header_t *pframeheader = nullptr;
	netframe_t *pframe = nullptr;

	if ( seqnr > pflow->currentindex )
	{
		//
		// The following loop must execute no more than NET_FRAMES_BACKUP times
		// since that's the amount of storage in frame_headers & frames arrays,
		// a malformed client packet pushing "seqnr" by 1,000,000 can cause this
		// loop to watchdog.
		//
		for ( int i = pflow->currentindex + 1, numPacketFramesOverflow = 0;
			( i <= seqnr ) && ( numPacketFramesOverflow < NET_FRAMES_BACKUP );
			++ i, ++ numPacketFramesOverflow )
		{
			int nBackTrack = seqnr - i;
			
			pframeheader = &pflow->frame_headers[ i & NET_FRAMES_MASK ];
			pframe = &pflow->frames[ i & NET_FRAMES_MASK ];

			pframeheader->time = net_time;	// now
			pframeheader->valid = false;
			pframeheader->size = 0;
			pframeheader->latency = -1.0f; // not acknowledged yet
			pframe->avg_latency = GetAvgLatency( FLOW_OUTGOING );
			pframeheader->choked = 0; // not acknowledged yet
			pframe->dropped = 0;
			pframe->m_flInterpolationAmount = 0.0f;
			V_memset( &pframe->msggroups, 0, sizeof(pframe->msggroups) );

			if ( nBackTrack < ( nChoked + nDropped ) )
			{
				if ( nBackTrack < nChoked )
				{
					pframeheader->choked = 1;
				}
				else
				{
					pframe->dropped = 1;
				}
			}
		}

		pframe->dropped = nDropped;
		pframeheader->choked = nChoked;
		pframeheader->size = nSize;
		pframeheader->valid = true;
		pframe->avg_latency = GetAvgLatency( FLOW_OUTGOING );
		pframe->m_flInterpolationAmount = m_flInterpolationAmount;
	}
	else
	{
#ifdef DEDICATED
		contract_assert( seqnr > pflow->currentindex );
#else
		contract_assert( demoplayer->IsPlayingBack() || seqnr > pflow->currentindex );
#endif
	}

	pflow->totalpackets++;
	pflow->currentindex = seqnr;
	pflow->currentframe = pframe;

	// updated ping for acknowledged packet

	int aflow = (flow==FLOW_OUTGOING) ? FLOW_INCOMING : FLOW_OUTGOING;

	if ( acknr <= (m_DataFlow[aflow].currentindex - NET_FRAMES_BACKUP) )
		return;	// acknowledged packet isn't in backup buffer anymore
	
	netframe_header_t * aframe = &m_DataFlow[aflow].frame_headers[ acknr & NET_FRAMES_MASK ];

	if ( aframe->valid && aframe->latency == -1.0f )
	{
		// update ping for acknowledged packet, if not already acknowledged before
		
		aframe->latency = net_time - aframe->time;

		if ( aframe->latency < 0.0f )
			aframe->latency = 0.0f;
	}
	
}

void INetChannel::FlowUpdate(int flow, int addbytes)
{
	netflow_t * pflow = &m_DataFlow[ flow ];
	pflow->totalbytes += addbytes;

	if ( pflow->nextcompute > net_time )
		return;

	pflow->nextcompute = net_time + FLOW_INTERVAL;

	int		totalvalid = 0;
	int		totalinvalid = 0;
	int		totalbytes = 0;
	float	totallatency = 0.0f;
	int		totallatencycount = 0;
	int		totalchoked = 0;

	float   starttime = std::numeric_limits<float>::max();
	float	endtime = 0.0f;
	netframe_header_t * pcurr;

	for ( int i = 0; i < NET_FRAMES_BACKUP; i++ )
	{
		// Most recent message then backward from there
		pcurr = &pflow->frame_headers[ i ];

		if ( pcurr->valid )
		{
			if ( pcurr->time < starttime )
				starttime = pcurr->time;

			if ( pcurr->time > endtime )
				endtime = pcurr->time;
		
			totalvalid++;
			totalchoked += pcurr->choked;
			totalbytes += pcurr->size;

			if ( pcurr->latency > -1.0f  )
			{
				totallatency += pcurr->latency; 
				totallatencycount++;
			}
		}
		else
		{
			totalinvalid++;
		}
	}

	float totaltime = endtime - starttime;

	if ( totaltime > 0.0f )
	{
		pflow->avgbytespersec *= FLOW_AVG;
		pflow->avgbytespersec += ( 1.0f - FLOW_AVG ) * ((float)totalbytes / totaltime);

		pflow->avgpacketspersec *= FLOW_AVG;
		pflow->avgpacketspersec += ( 1.0f - FLOW_AVG ) * ((float)totalvalid / totaltime);
	}

	int totalPackets = totalvalid + totalinvalid;
			
	if ( totalPackets > 0 )
	{
		pflow->avgloss *= FLOW_AVG;
		pflow->avgloss += ( 1.0f - FLOW_AVG ) * ((float)(totalinvalid-totalchoked)/totalPackets);
		if ( totalinvalid-totalchoked <= 0 )
			pflow->avgloss = 0; // snap loss to zero if nothing lost over last 128 ticks
		
		pflow->avgchoke *= FLOW_AVG;
		pflow->avgchoke += ( 1.0f - FLOW_AVG ) * ((float)totalchoked/totalPackets);
		if ( totalchoked <= 0 )
			pflow->avgchoke = 0; // snap choke to zero if nothing lost over last 128 ticks
	}
	else
	{
		pflow->avgloss = 0;
		pflow->avgchoke = 0;
	}
	
	if ( totallatencycount>0 )
	{
		float newping = totallatency / totallatencycount ;
		pflow->latency = newping;
		pflow->avglatency*= FLOW_AVG;
		pflow->avglatency += ( 1.0f - FLOW_AVG ) * newping;
	}
}

void INetChannel::SetChoked( void )
{
	if ( IsNull() )
		m_nOutSequenceNr++;
	else if ( const std::uint32_t seq = m_Chan->choke() )
		m_nOutSequenceNr = seq + 1;
	else
		return;	// out of sequence numbers; the next SendDatagram fails too
	m_nChokedPackets++;
}

bool INetChannel::Transmit(bool onlyReliable )
{
	if ( onlyReliable )
		m_StreamUnreliable.Reset();

	return (SendDatagram( nullptr ) != 0);
}

/*
===============
INetChannel::SendDatagram

Queues the reliable stream and sends one packet with the unreliable data; the packet layer
handles acks, retransmission of the reliable data and fragmentation.

A 0 length will still generate a packet and deal with the reliable messages.
================
*/
int INetChannel::SendDatagram(bf_write *datagram)
{
	CVProfScope _( "INetChannel::SendDatagram", 1, VPROF_BUDGETGROUP_OTHER_UNACCOUNTED, false, 0 );

	// Make sure for the client that the max routable payload size is up to date
	if ( m_Socket == NS_CLIENT )
	{
		if ( net_maxroutable.GetInt() != GetMaxRoutablePayloadSize() )
		{
			SetMaxRoutablePayloadSize( net_maxroutable.GetInt() );
		}
	}

	// check, if fake client, then fake send also
	if ( remote_address.IsNull() )	
	{
		// this is a demo channel, fake sending all data
		m_fClearTime = 0.0;		// no bandwidth delay
		m_nChokedPackets = 0;	// Reset choke state
		m_StreamReliable.Reset();		// clear current reliable buffer
		m_StreamUnreliable.Reset();		// clear current unrelaible buffer
		m_nOutSequenceNr++;
		return m_nOutSequenceNr-1;
	}
	// If we have "split" users hanging off of us, we need to merge their data in now
	SplitUserCombineForSending();

	if ( m_StreamReliable.IsOverflowed() )
	{
		ConMsg ("%s:send reliable stream overflow\n" , GetAddress() );
		return 0;
	}
	else if ( m_StreamReliable.GetNumBitsWritten() > 0 )
	{
		if ( !m_Chan->queue_message( { m_StreamReliable.GetData(), std::size_t( m_StreamReliable.GetNumBytesWritten() ) }, m_StreamReliable.GetNumBitsWritten() ) )
			SendOverflow( "SendDatagram" );
		m_StreamReliable.Reset();
	}

	m_Chan->set_mtu( clamp( GetMaxRoutablePayloadSize(), MIN_USER_MAXROUTABLE_SIZE, std::min( sv_maxroutable.GetInt(), MAX_ROUTABLE_PAYLOAD ) ) );
	m_Chan->set_reliable_budget( m_MaxReliablePayloadSize );

	// Snapshots are sent in parallel: per-thread buffers. The payload is limited to what one packet
	// can always carry, which keeps the datagram all-or-nothing below.
	static thread_local std::vector<byte> s_Payload( NET_MAX_PAYLOAD ), s_Out;
	bf_write send( "INetChannel::SendDatagram", s_Payload.data(), NET_MAX_PAYLOAD, int( m_Chan->unreliable_capacity() * 8 ) );

	// Is there room for given datagram data. the datagram data 
	// is somewhat more important than the normal unreliable data
	// this is done to allow some kind of snapshot behavior
	// weather all data in datagram is transmitted or none.
	if ( datagram )
	{
		if( datagram->GetNumBitsWritten() < send.GetNumBitsLeft() )
		{
			send.WriteBits( datagram->GetData(), datagram->GetNumBitsWritten() );
		}
		else
		{
			ConDMsg("INetChannel::SendDatagram:  data would overfow, ignoring\n");
		}
	}

	// Is there room for the unreliable payload?
	if ( m_StreamUnreliable.GetNumBitsWritten() < send.GetNumBitsLeft() )
	{
		send.WriteBits(m_StreamUnreliable.GetData(), m_StreamUnreliable.GetNumBitsWritten() );
	}
	else
	{
		ConDMsg("INetChannel::SendDatagram:  Unreliable would overfow, ignoring\n");
	}

	m_StreamUnreliable.Reset();	// clear unreliable data buffer

	if ( m_StreamVoice.GetNumBitsWritten() > 0 && m_StreamVoice.GetNumBitsWritten() < send.GetNumBitsLeft() )
	{
		send.WriteBits(m_StreamVoice.GetData(), m_StreamVoice.GetNumBitsWritten() );
	}
	m_StreamVoice.Reset();

	s_Out.resize( m_Chan->write_capacity() );
	std::uint32_t lens[ 255 ];
	const ks::net::Sent sent = m_Chan->write( net_time, { send.GetData(), std::size_t( send.GetNumBytesWritten() ) }, send.GetNumBitsWritten(),
		{ s_Out.data(), s_Out.size() }, { lens, std::size( lens ) } );
	if ( !sent.seq )
	{
		ConMsg( "%s: couldn't build a packet (out of sequence numbers)\n", GetAddress() );
		return 0;
	}
	contract_assert( sent.unreliable );

	for ( std::uint32_t i = 0, at = 0; i < sent.datagrams; at += lens[ i++ ] )
		NET_SendPacket( this, m_Socket, remote_address, s_Out.data() + at, lens[ i ] );

	if ( net_showudp.GetInt() && net_showudp.GetInt() != 2 &&
		( !net_showudp_remoteonly.GetBool() || !( remote_address.IsLocalhost() || remote_address.IsLoopback() ) ) )
	{
		char desc[ 128 ];
		Color clr( 0, 200, 255, 255 );
		V_snprintf( desc, sizeof( desc ), "%12.12s %21.21s", GetName(), GetAddress() );

		ConColorMsg ( clr, "UDP -> %s: sz=%5u n=%3u seq=%5u ack=%5i tm=%8.3f\n"
			, desc
			, sent.bytes
			, sent.datagrams
			, sent.seq & 63
			, m_nInSequenceNr & 63
			, (float)net_time );
	}

	// update stats

	int nTotalSize = sent.bytes + sent.datagrams * UDP_HEADER_SIZE;

	FlowNewPacket( FLOW_OUTGOING, sent.seq, m_nInSequenceNr, m_nChokedPackets, 0, nTotalSize );

	FlowUpdate( FLOW_OUTGOING, nTotalSize );
	
	if ( m_fClearTime < net_time )
	{
		m_fClearTime = net_time;
	}

	// calculate net_time when channel will be ready for next packet (throttling)
	double fAddTime = (float)nTotalSize / (float)m_Rate;

	m_fClearTime += fAddTime;

	if ( net_maxcleartime.GetFloat() > 0.0f )
	{
		double m_flLatestClearTime = net_time + net_maxcleartime.GetFloat();
		if ( m_fClearTime > m_flLatestClearTime )
		{
			m_fClearTime = m_flLatestClearTime;
		}
	}
	
	m_nChokedPackets = 0;
	m_nOutSequenceNr = sent.seq + 1;

	return sent.seq;
}

bool INetChannel::NETMsg_NOP( const ks::net::CNETMsg_NOP& msg )
{
	return true;
}

bool INetChannel::NETMsg_Disconnect( const ks::net::CNETMsg_Disconnect& msg )
{
#ifdef DEDICATED
	Handler( [&]( auto &h ) { return h.ConnectionClosing( "Disconnect" ); } );
#else
	Handler( [&]( auto &h ) { return h.ConnectionClosing( msg.text->c_str() ); } );
#endif
	return false;
}

bool INetChannel::NETMsg_File( const ks::net::CNETMsg_File& msg )
{
	const char *string = msg.file_name->c_str();

	if ( !msg.deny && IsValidFileForTransfer( string ) )
	{
		Handler( [&]( auto &h ) { return h.FileRequested( string, msg.transfer_id, msg.is_replay_demo_file ); } );
	}
	else
	{
		Handler( [&]( auto &h ) { return h.FileDenied( string, msg.transfer_id, msg.is_replay_demo_file ); } );
	}

	return true;
}

bool INetChannel::NETMsg_SplitScreenUser( const ks::net::CNETMsg_SplitScreenUser& msg )
{
	return Handler( [&]( auto &h ) { return h.ChangeSplitscreenUser( msg.slot ); } );
}

bool INetChannel::WasLastMessageReliable() const
{
	return m_bWasLastMessageReliable;
}

bool INetChannel::ProcessMessages( bf_read &buf, bool wasReliable  )
{
	MDLCACHE_CRITICAL_SECTION( );

	// For split screen support
	m_pActiveChannel = this;
	return _ProcessMessages( buf, wasReliable );
	// Can't safely put code here because delete this could have occurred!!!
}

bool INetChannel::_ProcessMessages( bf_read &buf, bool wasReliable  )
{
	CVProfScope _( "INetChannel::ProcessMessages", 1, VPROF_BUDGETGROUP_OTHER_UNACCOUNTED, false, 0 );
	m_bStopProcessing = false;

	const char * showmsgname = net_showmsg.GetString();
	const char * blockmsgname = net_blockmsg.GetString();

	if ( showmsgname[ 0 ] == '0' )
	{
		showmsgname = nullptr;	// dont do strcmp all the time
	}

	if ( blockmsgname[ 0 ] == '0' )
	{
		blockmsgname = nullptr;	// dont do strcmp all the time
	}

	if ( net_showpeaks.GetInt() > 0 && net_showpeaks.GetInt() < buf.GetNumBytesLeft() )
	{
		showmsgname = "1";	// show messages for this packet only
	}

	bf_read democopy = buf; // create a copy of reading buffer state for demo recording
	
	m_bWasLastMessageReliable = wasReliable;

	int startbit = buf.GetNumBitsRead();
	
	while ( true )
	{
		if ( buf.IsOverflowed() )
		{
			Warning( "ProcessMessages %s: incoming buffer overflow!\n", GetAddress() );
			Handler( [&]( auto &h ) { return h.ConnectionCrashed( "Buffer overflow in net message" ); } );
			return false;
		}	

		// Are we at the end?
		if ( buf.GetNumBitsLeft() < 8 ) // Minimum bits for message header encoded using VarInt32
		{
			break;
		}

		unsigned char cmd = buf.ReadVarInt32();

		// see if we have a registered message object for this type
		INetMessageBinder *pMsgBind = (m_pActiveChannel)->FindMessageBinder( cmd, 0 );
		if ( pMsgBind )
		{
			int startbit = buf.GetNumBitsRead();
				
			INetMessage	* netmsg = pMsgBind->CreateFromBuffer( buf );
			if ( !netmsg )
			{
				Msg( "Netchannel: failed reading message %d from %s.\n", cmd, GetAddress() );
				contract_assert( 0 );
				return false;
			}

			netmsg->SetReliable( wasReliable );

			UpdateMessageStats( netmsg->GetGroup(), buf.GetNumBitsRead() - startbit );

			if ( showmsgname )
			{
				if ( (*showmsgname == '1') || !V_stricmp(showmsgname, netmsg->GetName() ) )
				{
					Msg("Msg from %s: %s\n", GetAddress(), netmsg->GetName() );
					Msg("%s\n", netmsg->ToString() );
				}
			}

			if ( blockmsgname )
			{
				if ( (*blockmsgname== '1') || !V_stricmp(blockmsgname, netmsg->GetName() ) )
				{
					Msg("Blocking message %s\n", netmsg->ToString() );
					continue;
				}
			}

			int iMsgHandler = 1;
			do
			{
				// netmessage calls the Process function that was registered by it's MessageHandler
				m_bProcessingMessages = true;
				bool bRet = pMsgBind->Process( *netmsg );
				m_bProcessingMessages = false;

				// This means we were deleted during the processing of that message.
				if ( m_bShouldDelete )
				{
					netmsg->DeleteThis();
					delete this;
					return false;
				}

				// This means our message buffer was freed or invalidated during the processing of that message.
				if ( m_bStopProcessing )
				{
					netmsg->DeleteThis();
					return false;
				}

				if ( !bRet )
				{
					ConDMsg( "Netchannel: failed processing message %s.\n", netmsg->GetName() );
					contract_assert( 0 );
					netmsg->DeleteThis();
					return false;
				}

				if ( IsOverflowed() )
				{
					netmsg->DeleteThis();
					return false;
				}

				// Because we are moving to another net message, we have to clone it
				pMsgBind = ( m_pActiveChannel )->FindMessageBinder( cmd, iMsgHandler++ );
			} while( pMsgBind );

			netmsg->DeleteThis();
		}
		else
		{
			ConMsg( "Netchannel: unknown net message (%i) from %s.\n", cmd, GetAddress() );
			contract_assert( 0 );
			return false;
		}
	}

#if !defined(DEDICATED)
	// all messages could be parsed, write packet to demo file
	if ( std::visit( []( auto *r ) { return r != nullptr; }, m_DemoRecorder ) && !demoplayer->IsPlayingBack() )
	{
		// only record if any message was paresd
		std::visit( [&]( auto *r ) { r->RecordMessages( democopy, buf.GetNumBitsRead() - startbit ); }, m_DemoRecorder );
	}
#endif

	return true; // ok fine
}

bool INetChannel::SetActiveChannel( INetChannel *pNewChannel )
{
	m_pActiveChannel = pNewChannel;
	contract_assert( m_pActiveChannel );
	return m_pActiveChannel ? true : false;
}

void INetChannel::ProcessPlayback( void )
{
#if !defined(DEDICATED)
	netpacket_t * packet;

	while ( ( packet = demoplayer->ReadPacket() ) != nullptr )
	{
		// Update data flow stats
		FlowNewPacket( FLOW_INCOMING, m_nInSequenceNr, m_nOutSequenceNrAck, 0, 0, packet->wiresize );

		last_received = net_time;

		Handler( [&]( auto &h ) { return h.PacketStart( m_nInSequenceNr, m_nOutSequenceNrAck ); } );
		
		if ( ProcessMessages( packet->message, true ) )
		{
			Handler( [&]( auto &h ) { return h.PacketEnd(); } );
		}
		else
		{
			break;
		}
	}
#endif
}

// Returns false if this channel was deleted by the handler.
bool INetChannel::ReceivedFile( const ks::net::FileRecord &file )
{
	const std::string name( file.name.begin(), file.name.end() );
	const bool isReplayDemo = ( file.flags & FILE_REPLAY_DEMO ) != 0;

	static ConVar *s_pAllowUpload = nullptr;

	if ( !s_pAllowUpload )
	{
		s_pAllowUpload = g_pCVar->FindVar( "sv_allowupload" );
	}

	if ( !s_pAllowUpload || !s_pAllowUpload->GetBool() )
	{
		// We won't create the file if 'sv_allowupload' is not enabled
		ConMsg("Download file '%s' ignored. File uploads are disabled!\n", name.c_str() );
		return true;
	}

	// Make sure that this file is not being written to a location above the current directory, isn't in 
	// writing to any locations we don't want, isn't an unsupported 
	if ( !INetChannel::IsValidFileForTransfer( name.c_str() ) )
	{
		ConMsg("Download file '%s' has invalid path or extension!\n", name.c_str() );
		return true;
	}

	// CSGO: FileExists will fail with an invalid write path, but writing files will default to the game dir, which 
	// lets servers stomp existing files. Use default write path for the below calls (this is the same as the fastdl path done in
	// download.h/cpp
	const char *pszPathID = nullptr;

	if ( g_pFileSystem->FileExists( name.c_str(), pszPathID ) )
	{
		// don't overwrite existing files
		ConMsg("Download file '%s' already exists!\n", name.c_str() );
		return true;
	}

	// Make sure path exists
	char szParentDir[ MAX_PATH ];
	if ( !V_ExtractFilePath( name.c_str(), szParentDir, sizeof(szParentDir) ) )
	{
		szParentDir[0] = '\0';
	}
	g_pFileSystem->CreateDirHierarchy( szParentDir, pszPathID );

	FileHandle_t handle = g_pFileSystem->Open( name.c_str(), "wb", pszPathID );
	if ( FILESYSTEM_INVALID_HANDLE == handle )
	{
		ConMsg("Failed to write received file '%s'!\n", name.c_str() );
		return true;
	}

	g_pFileSystem->Write( file.data.data(), file.data.size(), handle );
	g_pFileSystem->Close( handle );

	if ( net_showfragments.GetInt() == 2 )
	{
		DevMsg("FileReceived: %s, %zu bytes (ID %u)\n", name.c_str(), file.data.size(), file.id );
	}

	m_bProcessingMessages = true;
	Handler( [&]( auto &h ) { return h.FileReceived( name.c_str(), file.id, isReplayDemo ); } );
	m_bProcessingMessages = false;
	if ( m_bShouldDelete )
	{
		delete this;
		return false;
	}
	return true;
}

/*
=================
INetChannel::ProcessPacket

called when a new datagram has arrived for this netchannel; once a packet is complete its
reliable records and then its unreliable payload are processed
=================
*/
void INetChannel::ProcessPacket( netpacket_t * packet )
{
	CVProfScope _( "INetChannel::ProcessPacket", 1, VPROF_BUDGETGROUP_OTHER_UNACCOUNTED, false, 0 );

	contract_assert( packet );

	if ( remote_address.IsValid() && !packet->from.CompareAdr ( remote_address ) )
	{
		return;
	}

	const ks::net::Recv r = m_Chan->read( net_time, { packet->data, std::size_t( packet->size ) } );
	if ( r.status == ks::net::RecvStatus::Drop )
	{
		if ( net_showdrop.GetInt() )
		{
			static const char *const reasons[] = { "none", "malformed", "wrong session", "stale", "bad fragment", "bad ack" };
			ConMsg( "%s: dropped datagram (%s) at %i\n", GetAddress(), reasons[ int( r.discard ) ], m_nInSequenceNr );
		}
		return;
	}

	// Update data flow stats
	FlowUpdate( FLOW_INCOMING, packet->wiresize + UDP_HEADER_SIZE );
	last_received = net_time;

	if ( r.header )
	{
		m_PacketDrop = r.dropped;
		if ( m_PacketDrop > 0 && net_showdrop.GetInt() )
			ConMsg ("%s:Dropped %i packets at %u\n", GetAddress(), m_PacketDrop, r.seq );

		m_nInSequenceNr = r.seq;
		m_nOutSequenceNrAck = r.ack;
		FlowNewPacket( FLOW_INCOMING, m_nInSequenceNr, m_nOutSequenceNrAck, r.choked, m_PacketDrop, packet->wiresize + UDP_HEADER_SIZE );
	}

	if ( net_showudp.GetInt() && net_showudp.GetInt() != 3 &&
		( !net_showudp_remoteonly.GetBool() || !( remote_address.IsLocalhost() || remote_address.IsLoopback() ) ) )
	{
		char desc[ 128 ];
		Color clr( 0, 200, 255, 255 );
		V_snprintf( desc, sizeof( desc ), "%12.12s %21.21s", GetName(), GetAddress() );
		ConColorMsg( clr, "UDP <- %s: sz=%5i seq=%5i ack=%5i done=%1i tm=%8.3f\n"
			, desc
			, packet->size
			, m_nInSequenceNr & 63
			, m_nOutSequenceNrAck & 63 
			, r.status == ks::net::RecvStatus::Packet ? 1 : 0
			, net_time );
	}

	// Reliable records are applied with a packet's header (fragment 0), its unreliable payload
	// once complete; each is processed between its own PacketStart and PacketEnd.
	const bool complete = r.status == ks::net::RecvStatus::Packet;
	if ( !r.header && !complete )
		return;

	m_bStopProcessing = false;
	bool started = false;
	const auto start = [&] {
		if ( !std::exchange( started, true ) )
			Handler( [&]( auto &h ) { return h.PacketStart( m_nInSequenceNr, m_nOutSequenceNrAck ); } );
	};

	m_RecvBuffer.resize( NET_MAX_PAYLOAD );
	const rust::Slice<std::uint8_t> scratch{ m_RecvBuffer.data(), m_RecvBuffer.size() };

	for ( std::int64_t bits; ( bits = m_Chan->take_message( scratch ) ) >= 0; )
	{
		start();
		bf_read msg( m_RecvBuffer.data(), int( ( bits + 7 ) / 8 ), int( bits ) );
		if ( !ProcessMessages( msg, true ) )
			return;	// disconnect, error, or this channel was deleted
	}

	for ( ks::net::FileRecord file = m_Chan->take_file(); file.valid; file = m_Chan->take_file() )
	{
		start();
		if ( file.name.empty() )
		{
			bf_read msg( file.data.data(), int( file.data.size() ) );
			if ( !ProcessMessages( msg, true ) )
				return;
		}
		else if ( !ReceivedFile( file ) )
			return;

		if ( m_bStopProcessing )
			return;
	}

	if ( m_Chan->overflowed() )
	{
		Handler( [&]( auto &h ) { return h.ConnectionCrashed( "Reliable stream overflow" ); } );
		return;
	}

	if ( complete )
	{
		start();
		const std::int64_t bits = m_Chan->copy_unreliable( scratch );
		if ( bits > 0 )
		{
			bf_read msg( m_RecvBuffer.data(), int( ( bits + 7 ) / 8 ), int( bits ) );
			if ( !ProcessMessages( msg, false ) )
				return;	// disconnect or error
		}
	}

	if ( !started )
		return;
	
// tell message handler that packet is completely parsed
	Handler( [&]( auto &h ) { return h.PacketEnd(); } );

#if !defined(DEDICATED)
// tell demo system that packet is completely parsed
	if ( std::visit( []( auto *r ) { return r != nullptr; }, m_DemoRecorder ) && !demoplayer->IsPlayingBack() )
	{
		std::visit( []( auto *r ) { r->RecordPacket(); }, m_DemoRecorder );
	}
#endif
}

// HLTV demo playback: one recorded packet payload, no packet layer.
void INetChannel::ProcessPayload( bf_read &msg )
{
	last_received = net_time;

	Handler( [&]( auto &h ) { return h.PacketStart( m_nInSequenceNr, m_nOutSequenceNrAck ); } );

	if ( msg.GetNumBitsLeft() > 0 && !ProcessMessages( msg, false ) )
		return;

	Handler( [&]( auto &h ) { return h.PacketEnd(); } );
}

int INetChannel::GetNumBitsWritten( bool bReliable )
{
	bf_write *pStream = &m_StreamUnreliable;
	if ( bReliable )
	{
		pStream = &m_StreamReliable;
	}
	return pStream->GetNumBitsWritten();
}

bool INetChannel::SendNetMsg( INetMessage &msg, bool bForceReliable, bool bVoice )
{
	if ( remote_address.IsNull() )
		return true;

	bf_write *pStream = &m_StreamUnreliable;
	
	if ( msg.IsReliable() || bForceReliable )
	{
		pStream = &m_StreamReliable;
	}

	if ( bVoice )
	{
		pStream = &m_StreamVoice;
	}

	bool bResult = msg.WriteToBuffer( *pStream );
	if ( !bResult )
	{
		Warning( "SendNetMsg %s: stream[%s] buffer overflow (maxsize = %d)!\n", GetAddress(), pStream->GetDebugName(), (pStream->GetMaxNumBits()+7)/8 );
		contract_assert( 0 );

		if ( net_droponsendoverflow.GetBool() )
		{
			Handler( [&]( auto &h ) { return h.ConnectionCrashed( "Buffer overflow in send net message" ); } );
			return false;
		}
	}
	return bResult;
}

INetMessageBinder *INetChannel::FindMessageBinder( int type, int index )
{
	if ( !ks::is_valid_index( m_NetMessages, type )  )
	{
		return nullptr;
	}

	if( index < std::ssize( m_NetMessages[ type ] ) )
	{
		return m_NetMessages[ type ][ index ];
	}
	return nullptr;
}

bool INetChannel::RegisterMessage(INetMessageBinder *msg)
{
	int Type = msg->GetType();


	ks::ensure_size( m_NetMessages, Type + 1 );

	m_NetMessages[ Type ].push_back( msg );
	msg->SetNetChannel( this );
	return true;
}

bool INetChannel::UnregisterMessage(INetMessageBinder *msg)
{
	std::vector< INetMessageBinder * >& Messages = m_NetMessages[ msg->GetType() ];
	int numtypes = std::ssize( Messages );

	for( int i = 0; i < numtypes; i++ )
	{
		if ( Messages[ i ] == msg )
		{
			Messages.erase( Messages.begin() + i );
			return true;
		}
	}

	return false;
}

bool INetChannel::SendData( bf_write &msg, bool bReliable )
{
	// Always queue any pending reliable data ahead of the fragmentation buffer

	if ( remote_address.IsNull() )
		return true;

	if ( msg.GetNumBitsWritten() <= 0 )
		return true;

	if ( msg.IsOverflowed() && !bReliable )
		return true;

	bf_write * buf = bReliable ? &m_StreamReliable : &m_StreamUnreliable;


	if ( msg.GetNumBitsWritten() > buf->GetNumBitsLeft() )
	{
		if (  bReliable )
		{
			ConMsg( "ERROR! SendData reliabe data too big (%i)", msg.GetNumBytesWritten() );
		}

		return false;
	}

	return buf->WriteBits( msg.GetData(), msg.GetNumBitsWritten() );
}

int INetChannel::GetDataRate() const
{
	return m_Rate;
}

bool INetChannel::HasPendingReliableData( void )
{
	return m_StreamReliable.GetNumBitsWritten() > 0 || m_Chan->pending();
}

float INetChannel::GetTimeConnected() const
{
	float t = net_time - connect_time;
	return (t>0.0f) ? t : 0.0f ;
}

const ns_address &INetChannel::GetRemoteAddress() const
{
	return remote_address;
}

void INetChannel::HandlerConnectionCrashed( const char *reason )
{
	Handler( [&]( auto &h ) { h.ConnectionCrashed( reason ); } );
}

bool INetChannel::IsTimedOut() const
{
	if ( m_Timeout == -1.0f )
		return false;
	else
		return (last_received + m_Timeout) < net_time;
}

bool INetChannel::IsTimingOut() const
{
	if ( m_Timeout == -1.0f )
		return false;
	else
		return (last_received + CONNECTION_PROBLEM_TIME) < net_time;
}

float INetChannel::GetTimeoutSeconds() const
{
	return m_Timeout;
}

float INetChannel::GetTimeSinceLastReceived() const
{
	float t = net_time - last_received;
	return (t>0.0f) ? t : 0.0f ;
}

bool INetChannel::IsOverflowed() const
{
	return m_StreamReliable.IsOverflowed() || m_Chan->overflowed();
}

void INetChannel::Reset()
{
	// FlowReset();
	m_StreamUnreliable.Reset();  // clear any pending unreliable data messages
	m_StreamReliable.Reset();	 // clear any pending reliable data messages
	m_fClearTime = 0.0;			 // ready to send
}

int INetChannel::GetSocket() const
{
	return m_Socket;
}

float INetChannel::GetAvgData( int flow ) const
{
	return m_DataFlow[flow].avgbytespersec;
}

float INetChannel::GetAvgPackets( int flow ) const
{
	return m_DataFlow[flow].avgpacketspersec;
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : *chan - 
//-----------------------------------------------------------------------------
int INetChannel::GetTotalData(int flow ) const
{
	return m_DataFlow[flow].totalbytes;
}

int	INetChannel::GetTotalPackets( int flow ) const
{
	return m_DataFlow[flow].totalpackets;
}

int	INetChannel::GetSequenceNr( int flow ) const
{
	if ( flow == FLOW_OUTGOING )
	{
		return m_nOutSequenceNr;
	}
	else if ( flow == FLOW_INCOMING )
	{
		return m_nInSequenceNr;
	}
	
	return 0;
}

int	INetChannel::GetBufferSize( void ) const
{
	return NET_FRAMES_BACKUP;
}

bool INetChannel::IsValidPacket( int flow, int frame_number ) const 
{
	return m_DataFlow[flow].frame_headers[ frame_number & NET_FRAMES_MASK ].valid;
}

float INetChannel::GetPacketTime( int flow, int frame_number ) const
{
	return m_DataFlow[flow].frame_headers[ frame_number & NET_FRAMES_MASK ].time;
}

void INetChannel::GetPacketResponseLatency( int flow, int frame_number, int *pnLatencyMsecs, int *pnChoke ) const
{
	const netframe_header_t &nfh = m_DataFlow[flow].frame_headers[ frame_number & NET_FRAMES_MASK ];
	const netframe_t &nf = m_DataFlow[flow].frames[ frame_number & NET_FRAMES_MASK ];
	if ( pnLatencyMsecs )
	{
		if ( nf.dropped )
		{
			*pnLatencyMsecs = 9999;
		}
		else 
		{
			*pnLatencyMsecs = (int)( 1000.0f * nf.avg_latency );
		}
	}
	if ( pnChoke )
	{
		*pnChoke = nfh.choked;
	}
}

void INetChannel::GetRemoteFramerate( float *pflFrameTime, float *pflRemoteFrameTimeStdDeviation, float *pflFrameStartTimeStdDeviation ) const
{
	if ( pflFrameTime )
	{
		*pflFrameTime = m_flRemoteFrameTime;
	}
	if ( pflRemoteFrameTimeStdDeviation )
	{
		*pflRemoteFrameTimeStdDeviation = m_flRemoteFrameTimeStdDeviation;
	}
	if ( pflFrameStartTimeStdDeviation )
	{
		*pflFrameStartTimeStdDeviation = m_flRemoteFrameStartTimeStdDeviation;
	}
}


float INetChannel::GetLatency( int flow ) const
{
	return m_DataFlow[flow].latency;
}

float INetChannel::GetAvgChoke( int flow ) const
{
	return m_DataFlow[flow].avgchoke;
}

float INetChannel::GetAvgLatency( int flow ) const
{
	return m_DataFlow[flow].avglatency;	
}

float INetChannel::GetAvgLoss( int flow ) const
{
	return m_DataFlow[flow].avgloss;
}

float INetChannel::GetTime( void ) const
{
	return net_time;
}

bool INetChannel::GetStreamProgress( int flow, int *received, int *total ) const
{
	std::uint64_t r = 0, t = 0;
	const bool active = flow == FLOW_INCOMING && m_Chan->progress( ks::net::Lane::File, r, t );
	*received = int( r );
	*total = int( t );
	return active;
}

float INetChannel::GetCommandInterpolationAmount( int flow, int frame_number ) const
{
	return m_DataFlow[ flow ].frames[ frame_number & NET_FRAMES_MASK ].m_flInterpolationAmount;
}

int	INetChannel::GetPacketBytes( int flow, int frame_number, int group ) const
{
	if ( group >= INetChannel::TOTAL )
	{
		return m_DataFlow[flow].frame_headers[ frame_number & NET_FRAMES_MASK ].size;
	}
	else
	{
		return Bits2Bytes( m_DataFlow[flow].frames[ frame_number & NET_FRAMES_MASK ].msggroups[group] );
	}
}

void INetChannel::UpdateMessageStats( int msggroup, int bits)
{
	netflow_t * pflow = &m_DataFlow[ FLOW_INCOMING ];
	netframe_t *pframe = pflow->currentframe;

	contract_assert( (msggroup >= INetChannel::GENERIC) && (msggroup < INetChannel::TOTAL) );

	m_MsgStats[msggroup] += bits;

	if ( pframe )
		pframe->msggroups[msggroup] +=bits;
		
}

void INetChannel::IncrementQueuedPackets()
{
	++m_nQueuedPackets;
}

void INetChannel::DecrementQueuedPackets()
{
	--m_nQueuedPackets;
	contract_assert( m_nQueuedPackets >= 0 );
	if ( m_nQueuedPackets < 0 )
		m_nQueuedPackets = 0;
}

bool INetChannel::HasQueuedPackets() const
{
	if ( g_pQueuedPackedSender->HasQueuedPackets( this ) )
	{
		return true;
	}

	return m_nQueuedPackets > 0;
}

void INetChannel::SetInterpolationAmount( float flInterpolationAmount )
{
	m_flInterpolationAmount = flInterpolationAmount;
}

void INetChannel::SetRemoteFramerate( float flFrameTime, float flFrameTimeStdDeviation, float flFrameStartTimeStdDeviation )
{
	m_flRemoteFrameTime = flFrameTime;
	m_flRemoteFrameTimeStdDeviation = flFrameTimeStdDeviation;
	m_flRemoteFrameStartTimeStdDeviation = flFrameStartTimeStdDeviation;
}

// Max # of payload bytes before we must split/fragment the packet
void INetChannel::SetMaxRoutablePayloadSize( int nSplitSize )
{
	if ( m_nMaxRoutablePayloadSize != nSplitSize )
	{
		DevMsg( "Setting max routable payload size from %d to %d for %s\n",
			m_nMaxRoutablePayloadSize, nSplitSize, GetName() );
	}
	m_nMaxRoutablePayloadSize = nSplitSize;
}

int INetChannel::GetMaxRoutablePayloadSize()
{
	return m_nMaxRoutablePayloadSize;
}

bool INetChannel::IsValidFileForTransfer( const char *pszFilename )
{
	if ( !pszFilename || !pszFilename[0] )
		return false;

	// No absolute paths or weaseling up the tree with ".." allowed.
	if ( !COM_IsValidPath( pszFilename ) || V_IsAbsolutePath( pszFilename ) )
		return false;

	char szTemp[MAX_PATH];
	int l = V_strlen( pszFilename );
	if ( l >= sizeof(szTemp) )
		return false;
	V_strcpy_safe( szTemp, pszFilename );
	V_FixSlashes( szTemp, '/' );
	if ( szTemp[l-1] == '/' )
		return false;

	if (
		V_stristr( pszFilename, "lua/" )
		|| V_stristr( pszFilename, "gamemodes/" )
		|| V_stristr( pszFilename, "scripts/" )
		|| V_stristr( pszFilename, "addons/" )
		|| V_stristr( pszFilename, "cfg/" )
		|| V_stristr( pszFilename, "~/" )
		|| V_stristr( pszFilename, "gamemodes.txt" )
		)
		return false;

	// Allow only bsp and nav file transfers to not overwrite any assets in maps directory
	if ( V_stristr( pszFilename, "maps/" ) &&
		!V_stristr( pszFilename, ".bsp" ) &&
		!V_stristr( pszFilename, ".ain" ) &&
		!V_stristr( pszFilename, ".nav" ) )
		return false;

	const char *extension = V_strrchr( pszFilename, '.' );
	if ( !extension )
		return false;

	int baseLen = V_strlen( extension );
	if ( baseLen > 4 || baseLen < 3 )
		return false;

	// are there any spaces in the extension? (windows exploit)
	const char *pChar = extension;
	while ( *pChar )
	{
		if ( V_isspace( *pChar ) )
		{
			return false;
		}

		++pChar;
	}

	if ( !V_strcasecmp( extension, ".cfg" ) ||
		!V_strcasecmp( extension, ".lst" ) ||
		!V_strcasecmp( extension, ".lmp" ) ||
		!V_strcasecmp( extension, ".exe" ) ||
		!V_strcasecmp( extension, ".vbs" ) ||
		!V_strcasecmp( extension, ".com" ) ||
		!V_strcasecmp( extension, ".bat" ) ||
		!V_strcasecmp( extension, ".dll" ) ||
		!V_strcasecmp( extension, ".ini" ) ||
		!V_strcasecmp( extension, ".log" ) ||
		!V_strcasecmp( extension, ".lua" ) ||
		!V_strcasecmp( extension, ".nut" ) ||
		!V_strcasecmp( extension, ".vdf" ) ||
		!V_strcasecmp( extension, ".smx" ) ||
		!V_strcasecmp( extension, ".gcf" ) ||
		!V_strcasecmp( extension, ".sys" ) )
	{
		return false;
	}

	return true;
}


void INetChannel::AttachSplitPlayer( int nSplitPlayerSlot, INetChannel *pChannel )
{
	SplitPlayer_t search;
	search.m_nSlot = nSplitPlayerSlot;
	search.m_pChannel = pChannel;
	m_SplitPlayers.insert( search );
}

void INetChannel::DetachSplitPlayer( int nSplitPlayerSlot )
{
	SplitPlayer_t search;
	search.m_nSlot = nSplitPlayerSlot;
	m_SplitPlayers.erase( search );
}

void INetChannel::ChangeSplitUser( bf_write &out, int slot )
{
	// Msg( "Changing to slot %d on %s\n", slot, GetName() );
	CNETMsg_SplitScreenUser_t SplitScreenUser;
	SplitScreenUser.slot = slot;
	SplitScreenUser.WriteToBuffer( out );
}

void INetChannel::MaybeAppendBuffer( EBufType eBufType, bf_write &out, const SplitPlayer_t &sp, bf_write &src, int *pnCurrentSlot )
{
	if ( src.GetNumBitsWritten() <= 0 )
		return;

	if ( sp.m_nSlot != *pnCurrentSlot )
	{
		*pnCurrentSlot = sp.m_nSlot;
		ChangeSplitUser( out, sp.m_nSlot );
	}

	out.WriteBits( src.GetData(), src.GetNumBitsWritten() );

	//Msg( "Wrote %d [%.3f] bits to buffer %s\n",
	//	src.GetNumBitsWritten(), (float)src.GetNumBitsWritten() / 8.0f, GetBufferDebugName( eBufType ) );

	src.Reset();
}

bf_write &INetChannel::GetBuffer( EBufType eBufType )
{
	switch ( eBufType )
	{
	default:
		break;
	case BUF_RELIABLE:
		return m_StreamReliable;
	case BUF_UNRELIABLE:
		return m_StreamUnreliable;
	case BUF_VOICE:
		return m_StreamVoice;
	}

	contract_assert( 0 );
	return m_StreamReliable;
}

char const *INetChannel::GetBufferDebugName( EBufType eBufType )
{
	switch ( eBufType )
	{
	default:
		break;
	case BUF_RELIABLE:
		return "m_StreamReliable";
	case BUF_UNRELIABLE:
		return "m_StreamUnreliable";
	case BUF_VOICE:
		return "m_StreamVoice";
	}

	contract_assert( 0 );
	return "???";
}

void INetChannel::MergeSplitUserBuffers( EBufType eBufType, bf_write &outbuf )
{
	int nCurrentSlot = 0;

	for ( const SplitPlayer_t &sp : m_SplitPlayers )
	{
		INetChannel *chan = sp.m_pChannel;
		if ( !chan )
			continue;

		bf_write &src = chan->GetBuffer( eBufType );
		// This might change the user
		MaybeAppendBuffer( eBufType, outbuf, sp, src, &nCurrentSlot );
	}

	if ( nCurrentSlot != 0 )
	{
		ChangeSplitUser( outbuf, 0 );
	}
}

void INetChannel::SplitUserCombineForSending()
{
	// Nothing to do?
	if ( m_SplitPlayers.empty() )
		return;

	MergeSplitUserBuffers( BUF_RELIABLE, m_StreamReliable );
	// FIXME:  datagram payload?
	MergeSplitUserBuffers( BUF_UNRELIABLE, m_StreamUnreliable );
	MergeSplitUserBuffers( BUF_VOICE, m_StreamVoice );
}

bool INetChannel::IsRemoteDisconnected() const
{
	return false;
}
