// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

import ks.core.dbg;
import ks.core.platform;
import ks.core.threadtools;
import ks.core.types;
import ks.core.vprof;
import ks.platform;
import ks.tier1.convar;
import ks.tier1.iconvar;
import ks.tier1.ns_address;
import ks.tier1.vector_ops;
#include "net_ws_headers.h"
import std;
#include "net_ws_queued_packet_sender.h"


ConVar net_queued_packet_thread( "net_queued_packet_thread", "1", 0, "Use a high priority thread to send queued packets out instead of sending them each frame." );
ConVar net_queue_trace( "net_queue_trace", "0", FCVAR_ACCESSIBLE_FROM_THREADS );

bool IQueuedPacketSender::IsRunning()
{ return CThread::IsAlive(); }




static IQueuedPacketSender g_QueuedPacketSender;
IQueuedPacketSender *g_pQueuedPackedSender = &g_QueuedPacketSender;


IQueuedPacketSender::IQueuedPacketSender() :
	CThread( [this] { return Run(); } )
{
	SetName( "QueuedPacketSender" );
	m_bThreadShouldExit = false;
}

IQueuedPacketSender::~IQueuedPacketSender()
{
	Shutdown();
}

bool IQueuedPacketSender::Setup()
{
	return Start();
}

bool IQueuedPacketSender::Start( unsigned nBytesStack )
{
	Shutdown();

	if ( CThread::Start( nBytesStack ) )
	{
		// Ahhh the perfect cross-platformness of the threads library.
		//SetPriority( PRIORITY_MAX );

		m_bThreadShouldExit = false;

		return true;
	}
	else
	{
		return false;
	}
}

void IQueuedPacketSender::Shutdown()
{
	if ( !IsAlive() )
		return;
		

	m_bThreadShouldExit = true;
	m_hThreadEvent.Set();
	
	Join(); // Wait for the thread to exit.

	m_QueuedPackets.clear();
	m_QueuedPackets.shrink_to_fit();
}

void IQueuedPacketSender::ClearQueuedPacketsForChannel( INetChannel *pChan )
{
	std::scoped_lock lock( m_QueuedPacketsCS );

	for ( int i = std::ssize( m_QueuedPackets )-1; i >= 0; i-- )
	{
		if ( m_QueuedPackets[ i ]->m_pChannel == pChan )
		{
			ks::heap_erase( m_QueuedPackets, i, CQueuedPacket::LessFunc );
		}
	}
}

bool IQueuedPacketSender::HasQueuedPackets( const INetChannel *pChan ) const
{
	std::scoped_lock lock( m_QueuedPacketsCS );

	for ( const auto &p : m_QueuedPackets )
	{
		if ( p->m_pChannel == pChan )
		{
			return true;
		}
	}

	return false;
}

void IQueuedPacketSender::QueuePacket( INetChannel *pChan, SOCKET s, const char  *buf, int len, const ns_address &to, uint32 msecDelay )
{
	std::scoped_lock lock( m_QueuedPacketsCS );

	// We'll pull all packets we should have sent by now and send them out right away
	uint32 msNow = Plat_MSTime();

	int nMaxQueuedPackets = 1024;
	if ( std::ssize( m_QueuedPackets ) < nMaxQueuedPackets )
	{
		// Add this packet to the queue.
		auto pPacket = std::make_unique< CQueuedPacket >();
		pPacket->m_unSendTime = msNow + msecDelay;
		pPacket->m_Socket = s;
		pPacket->m_pChannel = pChan;
		pPacket->buf.assign( ( (char*)buf ), ( (char*)buf ) + len );
		pPacket->to = to;
		ks::heap_push( m_QueuedPackets, std::move( pPacket ), CQueuedPacket::LessFunc );
	}
	else
	{
		static int nWarnings = 5;
		if ( --nWarnings > 0 )
		{
			Warning( "CQueuedPacketSender: num queued packets >= nMaxQueuedPackets. Not queueing anymore.\n" );
		}
	}

	// Tell the thread that we have a queued packet.
	m_hThreadEvent.Set();
}

extern int NET_SendToImpl( SOCKET s, const char  * buf, int len, const ns_address &to );

int IQueuedPacketSender::Run()
{
	 // Normally TT_INFINITE but we wakeup every 500ms just in case.
	uint32 waitIntervalNoPackets = 500;
	uint32 waitInterval = waitIntervalNoPackets;
	while ( 1 )
	{
		m_hThreadEvent.Wait( waitInterval );
		{
			// Someone signaled the thread. Either we're being told to exit or 
			// we're being told that a packet was just queued.
			if ( m_bThreadShouldExit )
				return 0;
		}

		// Assume nothing to do and that we'll sleep again
		waitInterval = waitIntervalNoPackets;

		// OK, now send a packet.
		{
			std::scoped_lock lock( m_QueuedPacketsCS );
		
			// We'll pull all packets we should have sent by now and send them out right away
			uint32 msNow = Plat_MSTime();

			bool bTrace = net_queue_trace.GetInt() == NET_QUEUED_PACKET_THREAD_DEBUG_VALUE;

			while ( !m_QueuedPackets.empty() )
			{
				CQueuedPacket *pPacket = m_QueuedPackets.front().get();
				if ( pPacket->m_unSendTime > msNow )
				{
					// Sleep until next we need this packet
					waitInterval = pPacket->m_unSendTime - msNow;
					if ( bTrace )
					{
						Warning( "SQ:  sleeping for %u msecs at %f\n", waitInterval, Plat_FloatTime() );
					}
					break;
				}

				// If it's a bot, don't do anything. Note: we DO want this code deep here because bots only
				// try to send packets when sv_stressbots is set, in which case we want it to act as closely
				// as a real player as possible.
				if ( !pPacket->to.IsNull() )
				{		
					if ( bTrace )
					{
						Warning( "SQ:  sending %d bytes at %f\n", (int)std::ssize( pPacket->buf ), Plat_FloatTime() );
					}

					NET_SendToImpl( pPacket->m_Socket, pPacket->buf.data(), std::ssize( pPacket->buf ), pPacket->to );
				}	
				
				ks::heap_pop( m_QueuedPackets, CQueuedPacket::LessFunc );
			}
		}
	}
}
