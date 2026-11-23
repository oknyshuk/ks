#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

#include <inetmessage.h>
#include <const.h>
#include "qlimits.h"
#include <soundflags.h>
#include <inetchannel.h>
#include "protocol.h"
#include <inetmsghandler.h>
#include <igameevents.h>
#include "networksystem/inetworksystem.h"
#include <engine/iserverplugin.h>
import ks.core.basetypes;
import ks.core.dbg;
import ks.core.scratcharena;
import ks.core.tslist;
import ks.core.types;
import ks.core.wchartypes;
import ks.platform;
import ks.tier1.bitbuf;
import ks.tier1.keyvalues;
import std;
#include "netmessages_signon.h"

// eliminates a conflict with TYPE_BOOL in OSX
#ifdef TYPE_BOOL
#undef TYPE_BOOL
#endif

// lwss - eliminates a conflict with "Status" in protobuf
#ifdef Status
#undef Status
#endif
// lwss end

#include "netmessages_schema.h"
#include "proto_types.h"

// The schema keeps its own namespace: protobuf's classes of the same names are still
// reachable through the user-message headers, which reference two of these types.

// The message body is the schema struct itself; this adds the framing the net channel
// needs around it.
template< int msgType, typename PB_OBJECT_TYPE, int groupType = INetChannel::GENERIC, bool bReliable = true >
class CNetMessagePB;

// The closed set of message classes and the kind of each one
#include "netmessage_list.h"

enum class net_message_kind : unsigned char
{
#define X( Final, ... ) Final,
	KS_NET_MESSAGE_CLASSES( X )
#undef X
	count
};

template< class T > struct net_msg_index;
#define X( Final, ... ) template<> struct net_msg_index< __VA_ARGS__ > { static constexpr unsigned char value = static_cast< unsigned char >( net_message_kind::Final ); };
KS_NET_MESSAGE_CLASSES( X )
#undef X

template< int msgType, typename PB_OBJECT_TYPE, int groupType, bool bReliable >
class CNetMessagePB : public INetMessage, public PB_OBJECT_TYPE
{
public:
	typedef CNetMessagePB< msgType, PB_OBJECT_TYPE, groupType, bReliable > MyType_t;
	typedef PB_OBJECT_TYPE PBType_t;
	static constexpr int sk_Type = msgType;

	CNetMessagePB() : INetMessage( net_msg_index< MyType_t >::value, msgType, groupType, bReliable ) {}

	bool ReadFromBuffer( bf_read &buffer )
	{
		const int size = buffer.ReadVarInt32();
		if ( size < 0 || size > NET_MAX_PAYLOAD || size > buffer.GetNumBytesLeft() )
			return false;

		// A byte-aligned buffer can be parsed in place.
		if ( ( buffer.GetNumBitsRead() % 8 ) == 0 )
		{
			const bool ok = ks::proto::read_bytes( body(),
				buffer.GetBasePointer() + buffer.GetNumBytesRead(), size );
			buffer.SeekRelative( size * 8 );
			return ok;
		}

		ks::ScratchArena<> scratch;
		void *shifted = scratch.AllocBytes( size );
		return buffer.ReadBytes( shifted, size ) &&
		       ks::proto::read_bytes( body(), shifted, size );
	}

	bool WriteToBuffer( bf_write &buffer ) const
	{
		const int size = int( ks::proto::byte_size( body() ) );

		if ( ( buffer.GetNumBitsWritten() % 8 ) == 0 )
		{
			const int framed = size + 1 + buffer.ByteSizeVarInt32( GetType() ) +
			                   buffer.ByteSizeVarInt32( size );
			if ( buffer.GetNumBytesLeft() < framed )
				return false;

			buffer.WriteVarInt32( GetType() );
			buffer.WriteVarInt32( size );
			ks::proto::write( body(), (std::byte *)buffer.GetData() + buffer.GetNumBytesWritten() );
			buffer.SeekToBit( buffer.GetNumBitsWritten() + size * 8 );
			return true;
		}

		ks::ScratchArena<> scratch;
		void *shifted = scratch.AllocBytes( size );
		ks::proto::write( body(), (std::byte *)shifted );
		buffer.WriteVarInt32( GetType() );
		buffer.WriteVarInt32( size );
		return buffer.WriteBytes( shifted, size );
	}

	const char *ToString() const
	{
		m_toString = ks::proto::to_text( body() );
		return m_toString.c_str();
	}

	std::size_t GetSize() const { return sizeof( *this ); }
	const char *GetName() const { return ks::proto::type_name<PBType_t>(); }

	PBType_t &body() { return *this; }
	const PBType_t &body() const { return *this; }

	void Clear() { body() = PBType_t{}; }
	void CopyFrom( const PBType_t &o ) { body() = o; }

protected:
	mutable std::string m_toString;
};



///////////////////////////////////////////////////////////////////////////////////////
// bidirectional net messages:
///////////////////////////////////////////////////////////////////////////////////////

class CNETMsg_Tick_t : public CNetMessagePB< ks::net::net_Tick, ks::net::CNETMsg_Tick >
{
public:
	static float FrametimeToFloat( uint32 frametime ) { return ( float )frametime / 1000000.0f; }

	CNETMsg_Tick_t() = default;	// a received message (CNetMessageBinder::Bind)
	CNETMsg_Tick_t( int tick, float host_computationtime, float host_computationtime_stddeviation, float host_framestarttime_std_deviation )
	{
		SetReliable( false );
		this->tick = tick;
		this->host_computationtime = std::min( ( uint32 )( 1000000.0 * host_computationtime ), 1000000u );
		this->host_computationtime_std_deviation = std::min( ( uint32 )( 1000000.0 * host_computationtime_stddeviation ), 1000000u );
		this->host_framestarttime_std_deviation = std::min( ( uint32 )( 1000000.0 * host_framestarttime_std_deviation ), 1000000u );
	}
};

class CNETMsg_StringCmd_t : public CNetMessagePB< ks::net::net_StringCmd, ks::net::CNETMsg_StringCmd, INetChannel::STRINGCMD >
{
public:
	CNETMsg_StringCmd_t() = default;	// a received message (CNetMessageBinder::Bind)
	CNETMsg_StringCmd_t( const char *command )
	{
		this->command = command;
	}
};

class CNETMsg_PlayerAvatarData_t : public CNetMessagePB< ks::net::net_PlayerAvatarData, ks::net::CNETMsg_PlayerAvatarData, INetChannel::PAINTMAP >
{
	// 12 KB player avatar 64x64 rgb only no alpha
	// WARNING-WARNING-WARNING
	// This message is extremely large for our net channels
	// and must be pumped through special fragmented waiting list
	// via chunk-based ack mechanism!
	// See: INetChannel::EnqueueVeryLargeAsyncTransfer
	// WARNING-WARNING-WARNING
public:
	CNETMsg_PlayerAvatarData_t() {}
	CNETMsg_PlayerAvatarData_t( uint32 unAccountID, void const *pvData, uint32 cbData )
	{
		accountid = unAccountID;
		rgb = std::string( ( const char * ) pvData, cbData );
	}
};

class CNETMsg_SignonState_t : public CNetMessagePB< ks::net::net_SignonState, ks::net::CNETMsg_SignonState, INetChannel::SIGNON >
{
public:
	CNETMsg_SignonState_t() = default;	// a received message (CNetMessageBinder::Bind)
	CNETMsg_SignonState_t( int state, int spawncount )
	{
		signon_state = state;
		spawn_count = spawncount;
		num_server_players = 0;
	}
};

inline void NetMsgSetCVarUsingDictionary( ks::net::CMsg_CVars::CVar *convar, char const * name, char const * value )
{
	convar->value = value;

	if ( 0 ) ( void ) 0;
	/** Removed for partner depot **/
	else
	{
#ifdef _DEBUG
		DevWarning( "Missing dictionary entry for cvar '%s'\n", name );
#endif
		convar->name = name;
	}
}

inline void NetMsgExpandCVarUsingDictionary( ks::net::CMsg_CVars::CVar *convar )
{
	if ( convar->name.has_value() )
		return;
	switch ( convar->dictionary_name )
	{
	case 0: return;
	/** Removed for partner depot **/
	default:
		DevWarning( "Invalid dictionary entry for cvar # %d\n", uint32( convar->dictionary_name ) );
		convar->name = "undefined";
		break;
	}
}

inline const char * NetMsgGetCVarUsingDictionary( ks::net::CMsg_CVars::CVar const &convar )
{
	if ( convar.name.has_value() )
		return convar.name->c_str();
	switch ( convar.dictionary_name )
	{
	case 0: return "";
	/** Removed for partner depot **/
default:
	DevWarning( "Invalid dictionary entry for cvar # %d\n", uint32( convar.dictionary_name ) );
	return "undefined";
	}
}

class CNETMsg_SetConVar_t : public CNetMessagePB< ks::net::net_SetConVar, ks::net::CNETMsg_SetConVar, INetChannel::STRINGCMD >
{
public:
	CNETMsg_SetConVar_t() {}
	CNETMsg_SetConVar_t( const char * name, const char * value )
	{
		AddToTail( name, value );
	}
	void AddToTail( const char * name, const char * value )
	{
		NetMsgSetCVarUsingDictionary( &convars.mut().cvars.emplace_back(), name, value );
	}
};

typedef CNetMessagePB< ks::net::net_NOP, ks::net::CNETMsg_NOP >											CNETMsg_NOP_t;
typedef CNetMessagePB< ks::net::net_Disconnect, ks::net::CNETMsg_Disconnect >								CNETMsg_Disconnect_t;
typedef CNetMessagePB< ks::net::net_File, ks::net::CNETMsg_File >											CNETMsg_File_t;
typedef CNetMessagePB< ks::net::net_SplitScreenUser, ks::net::CNETMsg_SplitScreenUser >					CNETMsg_SplitScreenUser_t;

///////////////////////////////////////////////////////////////////////////////////////
// Client messages: Sent from the client to the server
///////////////////////////////////////////////////////////////////////////////////////

typedef CNetMessagePB< ks::net::clc_SplitPlayerConnect, ks::net::CCLCMsg_SplitPlayerConnect >							CCLCMsg_SplitPlayerConnect_t;
typedef CNetMessagePB< ks::net::clc_Move, ks::net::CCLCMsg_Move, INetChannel::MOVE, false >						CCLCMsg_Move_t;
typedef CNetMessagePB< ks::net::clc_ClientInfo, ks::net::CCLCMsg_ClientInfo > 										CCLCMsg_ClientInfo_t;
typedef CNetMessagePB< ks::net::clc_VoiceData, ks::net::CCLCMsg_VoiceData, INetChannel::VOICE, false >			CCLCMsg_VoiceData_t;
typedef CNetMessagePB< ks::net::clc_BaselineAck, ks::net::CCLCMsg_BaselineAck >										CCLCMsg_BaselineAck_t;
typedef CNetMessagePB< ks::net::clc_ListenEvents, ks::net::CCLCMsg_ListenEvents >										CCLCMsg_ListenEvents_t;
typedef CNetMessagePB< ks::net::clc_RespondCvarValue, ks::net::CCLCMsg_RespondCvarValue >								CCLCMsg_RespondCvarValue_t;
typedef CNetMessagePB< ks::net::clc_LoadingProgress, ks::net::CCLCMsg_LoadingProgress >								CCLCMsg_LoadingProgress_t;
typedef CNetMessagePB< ks::net::clc_CmdKeyValues, ks::net::CCLCMsg_CmdKeyValues >										CCLCMsg_CmdKeyValues_t;
typedef CNetMessagePB< ks::net::clc_HltvReplay, ks::net::CCLCMsg_HltvReplay >											CCLCMsg_HltvReplay_t;

class CCLCMsg_FileCRCCheck_t : public CNetMessagePB< ks::net::clc_FileCRCCheck, ks::net::CCLCMsg_FileCRCCheck >
{
public:
	// Warning: These routines may use the va() function...
	static void SetPath( ks::net::CCLCMsg_FileCRCCheck& msg, const char *path );
	static const char *GetPath( const ks::net::CCLCMsg_FileCRCCheck& msg );
	static void SetFileName( ks::net::CCLCMsg_FileCRCCheck& msg, const char *fileName );
	static const char *GetFileName( const ks::net::CCLCMsg_FileCRCCheck& msg );
};

///////////////////////////////////////////////////////////////////////////////////////
// Server messages: Sent from the server to the client
///////////////////////////////////////////////////////////////////////////////////////

typedef CNetMessagePB< ks::net::svc_ServerInfo, ks::net::CSVCMsg_ServerInfo, INetChannel::SIGNON >					CSVCMsg_ServerInfo_t;
typedef CNetMessagePB< ks::net::svc_ClassInfo, ks::net::CSVCMsg_ClassInfo, INetChannel::SIGNON >						CSVCMsg_ClassInfo_t;
typedef CNetMessagePB< ks::net::svc_SendTable, ks::net::CSVCMsg_SendTable, INetChannel::SIGNON >					    CSVCMsg_SendTable_t;
typedef CNetMessagePB< ks::net::svc_Print, ks::net::CSVCMsg_Print, INetChannel::GENERIC, false >						CSVCMsg_Print_t;
typedef CNetMessagePB< ks::net::svc_SetPause, ks::net::CSVCMsg_SetPause >													CSVCMsg_SetPause_t;
typedef CNetMessagePB< ks::net::svc_SetView, ks::net::CSVCMsg_SetView >												    CSVCMsg_SetView_t;
typedef CNetMessagePB< ks::net::svc_CreateStringTable, ks::net::CSVCMsg_CreateStringTable, INetChannel::SIGNON >	    CSVCMsg_CreateStringTable_t;
typedef CNetMessagePB< ks::net::svc_UpdateStringTable, ks::net::CSVCMsg_UpdateStringTable, INetChannel::STRINGTABLE >	CSVCMsg_UpdateStringTable_t;
typedef CNetMessagePB< ks::net::svc_VoiceInit, ks::net::CSVCMsg_VoiceInit, INetChannel::SIGNON >						CSVCMsg_VoiceInit_t;
typedef CNetMessagePB< ks::net::svc_VoiceData, ks::net::CSVCMsg_VoiceData, INetChannel::VOICE, false >				CSVCMsg_VoiceData_t;
typedef CNetMessagePB< ks::net::svc_FixAngle, ks::net::CSVCMsg_FixAngle, INetChannel::GENERIC, false >			    CSVCMsg_FixAngle_t;
typedef CNetMessagePB< ks::net::svc_Prefetch, ks::net::CSVCMsg_Prefetch, INetChannel::SOUNDS >					    CSVCMsg_Prefetch_t;
typedef CNetMessagePB< ks::net::svc_CrosshairAngle, ks::net::CSVCMsg_CrosshairAngle >									    CSVCMsg_CrosshairAngle_t;
typedef CNetMessagePB< ks::net::svc_BSPDecal, ks::net::CSVCMsg_BSPDecal >												    CSVCMsg_BSPDecal_t;
typedef CNetMessagePB< ks::net::svc_SplitScreen, ks::net::CSVCMsg_SplitScreen >										    CSVCMsg_SplitScreen_t;
typedef CNetMessagePB< ks::net::svc_GetCvarValue, ks::net::CSVCMsg_GetCvarValue >										    CSVCMsg_GetCvarValue_t;
typedef CNetMessagePB< ks::net::svc_Menu, ks::net::CSVCMsg_Menu, INetChannel::GENERIC, false >					    CSVCMsg_Menu_t;
typedef CNetMessagePB< ks::net::svc_UserMessage, ks::net::CSVCMsg_UserMessage, INetChannel::USERMESSAGES, false >		CSVCMsg_UserMessage_t;
typedef CNetMessagePB< ks::net::svc_PaintmapData, ks::net::CSVCMsg_PaintmapData, INetChannel::PAINTMAP >			    CSVCMsg_PaintmapData_t;
typedef CNetMessagePB< ks::net::svc_GameEvent, ks::net::CSVCMsg_GameEvent, INetChannel::EVENTS >					    CSVCMsg_GameEvent_t;
typedef CNetMessagePB< ks::net::svc_GameEventList, ks::net::CSVCMsg_GameEventList >									    CSVCMsg_GameEventList_t;
typedef CNetMessagePB< ks::net::svc_TempEntities, ks::net::CSVCMsg_TempEntities, INetChannel::TEMPENTS, false >	    CSVCMsg_TempEntities_t;
typedef CNetMessagePB< ks::net::svc_PacketEntities, ks::net::CSVCMsg_PacketEntities, INetChannel::ENTITIES >		    CSVCMsg_PacketEntities_t;
typedef CNetMessagePB< ks::net::svc_Sounds, ks::net::CSVCMsg_Sounds, INetChannel::SOUNDS >							CSVCMsg_Sounds_t;
typedef CNetMessagePB< ks::net::svc_EntityMessage, ks::net::CSVCMsg_EntityMsg, INetChannel::ENTMESSAGES, false >		CSVCMsg_EntityMsg_t;
typedef CNetMessagePB< ks::net::svc_CmdKeyValues, ks::net::CSVCMsg_CmdKeyValues >											CSVCMsg_CmdKeyValues_t;
typedef CNetMessagePB< ks::net::svc_EncryptedData, ks::net::CSVCMsg_EncryptedData, INetChannel::ENCRYPTED >			CSVCMsg_EncryptedData_t;
typedef CNetMessagePB< ks::net::svc_HltvReplay, ks::net::CSVCMsg_HltvReplay, INetChannel::ENTITIES >					CSVCMsg_HltvReplay_t;
typedef CNetMessagePB< ks::net::svc_Broadcast_Command, ks::net::CSVCMsg_Broadcast_Command, INetChannel::STRINGCMD >	CSVCMsg_Broadcast_Command_t;


///////////////////////////////////////////////////////////////////////////////////////
// Utility classes
///////////////////////////////////////////////////////////////////////////////////////

class CmdKeyValuesHelper
{
public:

	static void CLCMsg_SetKeyValues( ks::net::CCLCMsg_CmdKeyValues& msg, const KeyValues *keyValues );
	static KeyValues* CLCMsg_GetKeyValues ( const ks::net::CCLCMsg_CmdKeyValues& msg );

	static void SVCMsg_SetKeyValues( ks::net::CSVCMsg_CmdKeyValues& msg, const KeyValues *keyValues );
	static KeyValues *SVCMsg_GetKeyValues ( const ks::net::CSVCMsg_CmdKeyValues& msg );
};

class INetChannel;
class CmdEncryptedDataMessageCodec
{
public:
	static bool SVCMsg_EncryptedData_EncryptMessage( CSVCMsg_EncryptedData_t &msgEncryptedResult, INetMessage *pMsgPlaintextInput, char const *key );
	static bool SVCMsg_EncryptedData_Process( ks::net::CSVCMsg_EncryptedData const &msgEncryptedInput, INetChannel *pProcessingChannel, char const *key );
};

//////////////////////////////////////////////////////////////////////////
// Helper class to share network buffers in the entire process
//////////////////////////////////////////////////////////////////////////

class net_scratchbuffer_t
{
public:
	net_scratchbuffer_t()
	{
		m_pBufferNetMaxMessage = sm_NetScratchBuffers.Get();
		if ( !m_pBufferNetMaxMessage )
			m_pBufferNetMaxMessage = new buffer_t;
	}
	~net_scratchbuffer_t()
	{
		sm_NetScratchBuffers.PutObject( m_pBufferNetMaxMessage );
	}
	byte * GetBuffer() const
	{
		return m_pBufferNetMaxMessage->buf;
	}
	int Size() const
	{
		return NET_MAX_MESSAGE;
	}

private:
	struct buffer_t { byte buf[ NET_MAX_MESSAGE ]; };
	buffer_t *m_pBufferNetMaxMessage;	// buffer that is allocated and returned to shared pool

private:
	net_scratchbuffer_t( const net_scratchbuffer_t& );				// FORBID
	net_scratchbuffer_t& operator=( const net_scratchbuffer_t& );	// FORBID
	static CTSPool< buffer_t > sm_NetScratchBuffers;
};
