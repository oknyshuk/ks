#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

import ks.platform;
import ks.tier1.bitbuf;
import ks.tier1.ns_address;
#include "inetmessage.h"
import ks.core.basetypes;
import ks.core.dbg;
inline constexpr int FLOW_OUTGOING = 0;
inline constexpr int FLOW_INCOMING = 1;
#define MAX_FLOWS		2		// in & out

import std;

class	CDemoRecorder;
class	CHLTVDemoRecorder;

// The demo recorder a channel feeds: the client demo or an HLTV relay recording
using net_demo_recorder = std::variant< CDemoRecorder *, CHLTVDemoRecorder * >;
class	INetMessage;
class	CBaseClient;
class	CClientState;

// Who registers and processes the messages of a channel: a server-side client or a client state
using net_handler = std::variant< CBaseClient *, CClientState * >;
class	INetMessageBinder;
typedef struct netpacket_s netpacket_t;

#ifndef NET_PACKET_ST_DEFINED
#define NET_PACKET_ST_DEFINED
typedef struct netpacket_s
{
	ns_address		from;		// sender address
	int				source;		// received source 
	double			received;	// received time
	unsigned char	*data;		// pointer to raw packet data
	bf_read			message;	// easy bitbuf data access
	int				size;		// size in bytes
	int				wiresize;   // size in bytes on the wire
	struct netpacket_s *pNext;	// for internal use, should be NULL in public
} netpacket_t;
#endif // NET_PACKET_ST_DEFINED


// Handler registration of one net message type on a net channel. The typed parts (how to
// parse the message, what to do with it) are callables supplied by CNetMessageBinder::Bind.
class INetMessageBinder
{
public:
	INetMessageBinder( INetChannel *pNetChannel, int type,
		std::move_only_function< INetMessage *( bf_read & ) > create,
		std::move_only_function< bool( const INetMessage & ) > process );

	~INetMessageBinder();

	INetMessageBinder( const INetMessageBinder & ) = delete;
	INetMessageBinder &operator=( const INetMessageBinder & ) = delete;

	int GetType( void ) const { return m_nType; } // returns module specific header tag eg svc_serverinfo

	void SetNetChannel( INetChannel *netchan ); // netchannel this message is from/for

	INetMessage *CreateFromBuffer( bf_read &buffer ) { return m_Create( buffer ); }
	bool Process( const INetMessage &src ) { return m_Process( src ); }

private:
	INetChannel	*m_NetChannel;	// netchannel this message is from/for
	int m_nType;
	std::move_only_function< INetMessage *( bf_read & ) > m_Create;
	std::move_only_function< bool( const INetMessage & ) > m_Process;
};


class CNetMessageBinder
{
public:
	CNetMessageBinder() = default;

	template< class _N >
	void Bind( INetChannel *pNetChannel, std::move_only_function< bool ( const typename _N::PBType_t & obj ) > handler )
	{
		auto create = []( bf_read &buffer ) -> INetMessage *
		{
			// The class of the message itself (a subclass of its CNetMessagePB for some): its kind
			// names _N, and DeleteThis and every dispatch cast to _N.
			INetMessage *pMsg = new _N;
			if ( !pMsg->ReadFromBuffer( buffer ) )
			{
				pMsg->DeleteThis();
				return nullptr;
			}
			return pMsg;
		};

		auto process = [handler = std::move( handler )]( const INetMessage &src ) mutable -> bool
		{
			const _N &typedSrc = static_cast< const _N & >( src );

			contract_assert( handler );
			if( handler )
			{
				return handler( static_cast< typename _N::PBType_t const & >( typedSrc ) );
			}
			return false;
		};

		m_pBind.reset();
		m_pBind = std::make_unique< INetMessageBinder >( pNetChannel, _N::sk_Type, std::move( create ), std::move( process ) );
	}

	void Unbind()
	{
		m_pBind.reset();
	}

	bool IsBound() const
	{
		return m_pBind != nullptr;
	}

private:
	std::unique_ptr< INetMessageBinder > m_pBind;
};

typedef void * FileHandle_t;
namespace ks::net { struct Channel; struct FileRecord; struct CNETMsg_NOP; struct CNETMsg_Disconnect; struct CNETMsg_File; struct CNETMsg_SplitScreenUser; }

// How fast to converge flow estimates
inline constexpr auto FLOW_AVG = ( 3.0 / 4.0 );
 // Don't compute more often than this
inline constexpr auto FLOW_INTERVAL = 0.25;


inline constexpr auto NET_FRAMES_BACKUP = 128; // must be power of 2
inline constexpr auto NET_FRAMES_MASK = (NET_FRAMES_BACKUP-1);

class INetChannel
{
public:
	INetChannel();
	~INetChannel();
	INetChannel( const INetChannel& ) = delete;
	INetChannel& operator=( const INetChannel& ) = delete;

	enum {
		GENERIC = 0,	// must be first and is default group
		LOCALPLAYER,	// bytes for local player entity update
		OTHERPLAYERS,	// bytes for other players update
		ENTITIES,		// all other entity bytes
		SOUNDS,			// game sounds
		EVENTS,			// event messages
		TEMPENTS,		// temp entities
		USERMESSAGES,	// user messages
		ENTMESSAGES,	// entity messages
		VOICE,			// voice data
		STRINGTABLE,	// a stringtable update
		MOVE,			// client move cmds
		STRINGCMD,		// string command
		SIGNON,			// various signondata
		PAINTMAP,			// paintmap data
		ENCRYPTED,		// encrypted data
		TOTAL,			// must be last and is not a real group
	};

	enum ENetworkEventType_t
	{
		k_ENetworkEventType_Generic = 0,		// Generic network event
		k_ENetworkEventType_TimedOut = 1,		// Network connection timed out
	};
	
	const char  *GetName( void ) const;	// get channel name
	const char  *GetAddress( void ) const; // get channel IP address as string
	float		GetTime( void ) const;	// current net time
	float		GetTimeConnected( void ) const;	// get connection time in seconds
	int			GetBufferSize( void ) const;	// netchannel packet history size
	int			GetDataRate( void ) const; // send data rate in byte/sec
	
	bool		IsLoopback( void ) const;	// true if loopback channel
	bool		IsTimingOut( void ) const;	// true if timing out
	bool		IsPlayback( void ) const;	// true if demo playback

	float		GetLatency( int flow ) const;	 // current latency (RTT), more accurate but jittering
	float		GetAvgLatency( int flow ) const; // average packet latency in seconds
	float		GetAvgLoss( int flow ) const;	 // avg packet loss[0..1]
	float		GetAvgChoke( int flow ) const;	 // avg packet choke[0..1]
	float		GetAvgData( int flow ) const;	 // data flow in bytes/sec
	float		GetAvgPackets( int flow ) const; // avg packets/sec
	int			GetTotalData( int flow ) const;	 // total flow in/out in bytes
	int			GetTotalPackets( int flow ) const;
	int			GetSequenceNr( int flow ) const;	// last send seq number
	bool		IsValidPacket( int flow, int frame_number ) const; // true if packet was not lost/dropped/chocked/flushed
	float		GetPacketTime( int flow, int frame_number ) const; // time when packet was send
	int			GetPacketBytes( int flow, int frame_number, int group ) const; // group size of this packet
	bool		GetStreamProgress( int flow, int *received, int *total ) const;  // incoming file transfer progress
	float		GetCommandInterpolationAmount( int flow, int frame_number ) const;
	void		GetPacketResponseLatency( int flow, int frame_number, int *pnLatencyMsecs, int *pnChoke ) const;
	void		GetRemoteFramerate( float *pflFrameTime, float *pflFrameTimeStdDeviation, float *pflFrameStartTimeStdDeviation ) const;

	float		GetTimeoutSeconds() const;


	void	SetDataRate(float rate);

	bool	RegisterMessage(INetMessageBinder *msg);
	bool	UnregisterMessage(INetMessageBinder *msg);

	void	SetTimeout(float seconds, bool bForceExact = false);
	void	SetDemoRecorder( net_demo_recorder recorder );
	
	void	Reset( void );
	void	Clear( void );
	void	Shutdown(const char *reason);
	
	void	ProcessPlayback( void );
	void	ProcessPacket( struct netpacket_s* packet );
	void	ProcessPayload( bf_read &msg );
			
	bool	SendNetMsg(INetMessage &msg, bool bForceReliable = false, bool bVoice = false );
	[[gnu::always_inline]] inline bool SendNetMsg(INetMessage const &msg, bool bForceReliable = false, bool bVoice = false ) { return SendNetMsg( *( (INetMessage *) &msg ), bForceReliable, bVoice ); }
	bool	SendData(bf_write &msg, bool bReliable = true);
	bool	SendFile(const char *filename, unsigned int transferID, bool bIsReplayDemoFile );
	void	DenyFile(const char *filename, unsigned int transferID, bool bIsReplayDemoFile );
	void	SetChoked( void );
	int		SendDatagram(bf_write *data);		
	bool	Transmit(bool onlyReliable = false);

	const ns_address &GetRemoteAddress( void ) const;
	void		HandlerConnectionCrashed( const char *reason ); // notify the message handler of a network error
	int				GetDropNumber( void ) const;
	int				GetSocket( void ) const;
	void			GetSequenceData( int &nOutSequenceNr, int &nInSequenceNr, int &nOutSequenceNrAck );
	void			SetSequenceData( int nOutSequenceNr, int nInSequenceNr, int nOutSequenceNrAck );
		
	void	UpdateMessageStats( int msggroup, int bits);
	bool	CanPacket( void ) const;
	bool	IsOverflowed( void ) const;
	bool	IsTimedOut( void ) const;
	bool	HasPendingReliableData( void );

	void	SetFileTransmissionMode(bool bBackgroundMode);
	unsigned int RequestFile(const char *filename, bool bIsReplayDemoFile );
	float	GetTimeSinceLastReceived( void ) const;	// get time since last received packet in seconds

	void	SetMaxBufferSize(bool bReliable, int nBytes, bool bVoice = false );

	bool	IsNull() const;
	int		GetNumBitsWritten( bool bReliable );
	void	SetInterpolationAmount( float flInterpolationAmount );
	void	SetRemoteFramerate( float flFrameTime, float flFrameTimeStdDeviation, float flFrameStartTimeStdDeviation );

	// Max # of payload bytes before we must split/fragment the packet
	void	SetMaxRoutablePayloadSize( int nSplitSize );
	int		GetMaxRoutablePayloadSize();

	// For routing messages to a different handler
	bool	SetActiveChannel( INetChannel *pNewChannel );
	void	AttachSplitPlayer( int nSplitPlayerSlot, INetChannel *pChannel );
	void	DetachSplitPlayer( int nSplitPlayerSlot );

	bool	IsRemoteDisconnected() const;

	bool	WasLastMessageReliable() const; // True if the last (or currently processing) message was sent via the reliable channel

	bool	EnqueueVeryLargeAsyncTransfer( INetMessage &msg );	// Enqueues a message for a large async transfer
	INetMessageBinder* FindMessageBinder( int type, int index );

// netchan structures

	// Client's now store the command they sent to the server and the entire results set of
	//  that command. 
	typedef struct netframe_header_s
	{
		// Data received from server
		float			time;			// net_time received/send
		int				size;			// total size in bytes
		short			choked;			// number of previously chocked packets
		bool			valid;			// false if dropped, lost, flushed
		float			latency;		// raw ping for this packet, not cleaned. set when acknowledged otherwise -1.
	} netframe_header_t;

	typedef struct netframe_s
	{
		// Data received from server
		int				dropped;
		float			avg_latency;	// averaged ping for this packet
		float			m_flInterpolationAmount;
		unsigned short	msggroups[TOTAL];	// received bytes for each message group
	} netframe_t;

	typedef struct
	{
		float		nextcompute;	// Time when we should recompute k/sec data
		float		avgbytespersec;	// average bytes/sec
		float		avgpacketspersec;// average packets/sec
		float		avgloss;		// average packet loss [0..1]
		float		avgchoke;		// average packet choke [0..1]
		float		avglatency;		// average ping, not cleaned
		float		latency;		// current ping, more accurate also more jittering
		int			totalpackets;	// total processed packets
		int			totalbytes;		// total processed bytes
		int			currentindex;		// current frame index
		netframe_header_t frame_headers[ NET_FRAMES_BACKUP ]; // frame history
		netframe_t	frames[ NET_FRAMES_BACKUP ]; // frame history
		netframe_t	*currentframe;	// current frame
	} netflow_t;

public:

	static bool	IsValidFileForTransfer( const char *pFilename );

	void		Setup( int sock, const ns_address &adr, const char * name, net_handler handler, unsigned int challenge );
	// Send queue management
	void		IncrementQueuedPackets();
	void		DecrementQueuedPackets();
	bool		HasQueuedPackets() const;

	enum EBufType
	{
		BUF_RELIABLE = 0,
		BUF_UNRELIABLE,
		BUF_VOICE
	};

	bf_write &GetBuffer( EBufType eBufType );

public:
	struct SplitPlayer_t
	{
		SplitPlayer_t() : m_nSlot( -1 ), m_pChannel( nullptr ) {}
		int			m_nSlot;
		INetChannel *m_pChannel;

		struct Less
		{
			bool operator()( const SplitPlayer_t &lhs, const SplitPlayer_t &rhs ) const
			{
				return lhs.m_nSlot < rhs.m_nSlot;
			}
		};
	};
	
	void	FlowReset( void );
	void	FlowUpdate( int flow, int addbytes  );
	void	FlowNewPacket(int flow, int seqnr, int acknr, int nChoked, int nDropped, int nSize );
	
	bool	ProcessMessages( bf_read &buf, bool wasReliable );
	bool	_ProcessMessages( bf_read &buf, bool wasReliable );

	bool	QueueFile( const char *filename, unsigned int transferID, bool isReplayDemoFile );
	void	SendOverflow( const char *what );
	bool	ReceivedFile( const ks::net::FileRecord &file );

	char const *GetBufferDebugName( EBufType eBufType );

	// If we have "slave" channels with data, this adds the appropriate NET_SplitScreenUser guards and combines the payloads
	void	SplitUserCombineForSending();
	void	MergeSplitUserBuffers( EBufType eBufType, bf_write &outbuf );
	void	MaybeAppendBuffer( EBufType eBufType, bf_write &out, const SplitPlayer_t &sp, bf_write &src, int *pnCurrentSlot );
	void	ChangeSplitUser( bf_write &out, int slot );

public:

	bool NETMsg_NOP( const ks::net::CNETMsg_NOP& msg );
	bool NETMsg_Disconnect( const ks::net::CNETMsg_Disconnect& msg );
	bool NETMsg_File( const ks::net::CNETMsg_File& msg );
	bool NETMsg_SplitScreenUser( const ks::net::CNETMsg_SplitScreenUser& msg );

	CNetMessageBinder m_NETMsgNOP;
	CNetMessageBinder m_NETMsgDisconnect;
	CNetMessageBinder m_NETMsgFile;
	CNetMessageBinder m_NETMsgSplitScreenUser;

public:

	bool		m_bProcessingMessages;
	bool		m_bShouldDelete;
	bool		m_bStopProcessing;

	// last send outgoing sequence number
	int			m_nOutSequenceNr;
	// last received incoming sequnec number
	int			m_nInSequenceNr;
	// last received acknowledge outgoing sequnce number
	int			m_nOutSequenceNrAck;
	
	int			m_nChokedPackets;	//number of choked packets
	
		
	// Reliable data buffer, queued to the packet layer with each packet
	bf_write	m_StreamReliable;
	std::vector<byte> m_ReliableDataBuffer;

	// unreliable message buffer, cleared which each packet
	bf_write	m_StreamUnreliable;
	std::vector<byte> m_UnreliableDataBuffer;

	bf_write	m_StreamVoice;
	std::vector<byte> m_VoiceDataBuffer;

// don't use any vars below this (only in net_ws.cpp)

	int			m_Socket;   // NS_SERVER or NS_CLIENT index, depending on channel.

	unsigned int m_MaxReliablePayloadSize;	// max size of reliable payload in a single packet	
	bool		m_bWasLastMessageReliable;

	// Address this channel is talking to.
	ns_address	remote_address;
	char		m_szRemoteAddressName[64];

	// For timeouts.  Time last message was received.
	float		last_received;		
	// Time when channel was connected.
	double      connect_time;       

	// Bandwidth choke
	// Bytes per second
	int			m_Rate;				
	// If realtime > cleartime, free to send next packet
	double		m_fClearTime;

	struct ChannelDrop { void operator()( ks::net::Channel *chan ) const; };	// frees the rust::Box
	std::unique_ptr< ks::net::Channel, ChannelDrop >	m_Chan;	// the packet layer, made anew by Setup
	void	ResetChannel( unsigned int session, bool loopback );
	std::vector<byte>	m_RecvBuffer;	// reliable records and unreliable payload being processed

	unsigned int	m_FileRequestCounter;	// increasing counter with each file request

	// packet history
	netflow_t		m_DataFlow[ MAX_FLOWS ];  
	int				m_MsgStats[TOTAL];	// total bytes for each message group


	int				m_PacketDrop;	// packets lost before getting last update (was global net_drop)

	char			m_Name[32];		// channel name
	
	float		m_Timeout;		// in seconds 

	net_handler				m_MessageHandler{};	// who registers and processes messages
	template< class F > decltype( auto ) Handler( F &&f );	// calls f( handler& ), defined in net_chan.cpp
	bool					HasHandler() const;
	std::vector< std::vector< INetMessageBinder * > >	m_NetMessages;		// list of registered message

	net_demo_recorder			m_DemoRecorder{};			// if != NULL points to a recording/playback demo object
	int							m_nQueuedPackets;

	float						m_flInterpolationAmount;
	float						m_flRemoteFrameTime;
	float						m_flRemoteFrameTimeStdDeviation;
	float						m_flRemoteFrameStartTimeStdDeviation;
	int							m_nMaxRoutablePayloadSize;

	// For split screen support, if we get a message saying we're focusing on another client, then we need to switch to the appropriate handler objects
	INetChannel					*m_pActiveChannel;


	std::set< SplitPlayer_t, SplitPlayer_t::Less >	m_SplitPlayers;
};

inline INetMessageBinder::INetMessageBinder( INetChannel *pNetChannel, int type,
	std::move_only_function< INetMessage *( bf_read & ) > create,
	std::move_only_function< bool( const INetMessage & ) > process )
	: m_NetChannel( pNetChannel )
	, m_nType( type )
	, m_Create( std::move( create ) )
	, m_Process( std::move( process ) )
{
	if ( m_NetChannel )
	{
		m_NetChannel->RegisterMessage( this );
	}
}

inline INetMessageBinder::~INetMessageBinder()
{
	if ( m_NetChannel )
	{
		m_NetChannel->UnregisterMessage( this );
	}
}

inline void INetMessageBinder::SetNetChannel( INetChannel *netchan )
{
	if( m_NetChannel != netchan )
	{
		if( m_NetChannel )
			m_NetChannel->UnregisterMessage( this );

		m_NetChannel = netchan;

		if( m_NetChannel )
			m_NetChannel->RegisterMessage( this );
	}
}

