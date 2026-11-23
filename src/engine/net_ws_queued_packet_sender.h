#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

// Used to match against certain debug values of cvars.
#include "net_ws_headers.h"
import ks.core.types;
import ks.core.vprof;
import ks.tier1.convar;
import ks.tier1.ns_address;

inline constexpr auto NET_QUEUED_PACKET_THREAD_DEBUG_VALUE = 581304;

class INetChannel;

class IQueuedPacketSender : public CThread
{
public:
	IQueuedPacketSender( const IQueuedPacketSender & ) = delete;
	IQueuedPacketSender &operator=( const IQueuedPacketSender & ) = delete;
	IQueuedPacketSender();
	~IQueuedPacketSender();

	// IQueuedPacketSender

	bool Setup();
	void Shutdown();
	bool IsRunning();

	void ClearQueuedPacketsForChannel( INetChannel *pChan );
	void QueuePacket( INetChannel *pChan, SOCKET s, const char  *buf, int len, const ns_address &to, uint32 msecDelay );
	bool HasQueuedPackets( const INetChannel *pChan ) const;
public:

	bool Start( unsigned int nBytesStack = 0 );
	int Run();

public:

	class CQueuedPacket
	{
	public:
		uint32				m_unSendTime;
		const void 			*m_pChannel;  // We don't actually use the channel
		SOCKET				m_Socket;
		ns_address			to;
		std::vector< char >	buf;

		// We want the list sorted in ascending order, so note that we return > rather than <
		static bool LessFunc( const std::unique_ptr< CQueuedPacket > &lhs, const std::unique_ptr< CQueuedPacket > &rhs )
		{
			return lhs->m_unSendTime > rhs->m_unSendTime;
		}
	};

	std::vector< std::unique_ptr< CQueuedPacket > > m_QueuedPackets;	// heap by LessFunc (ks::heap_*)
	mutable std::recursive_mutex m_QueuedPacketsCS;
	CThreadEvent m_hThreadEvent;
	std::atomic<bool> m_bThreadShouldExit;
};

extern IQueuedPacketSender *g_pQueuedPackedSender;
extern ConVar net_queued_packet_thread;
