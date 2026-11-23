#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2009 Valve Corporation

import std;
import ks.core.threadtools;
import ks.core.types;
import ks.platform;
import ks.tier1.bitbuf;
import ks.tier1.iappsystem;
import ks.tier1.keyvalues;
import ks.tier1.netadr;
import ks.tier1.ns_address;
#include "inetchannel.h"
#include "inetmsghandler.h"
#include "matchmaking/imatchasync.h"


// The one implementation (engine/net_support.cpp).
class CNetSupport
{
public:
	enum NetworkConsts_t
	{
		NC_MAX_ROUTABLE_PAYLOAD = 1200,
	};

	enum NetworkSocket_t
	{
		NS_SOCK_CLIENT = 0,	// client socket
		NS_SOCK_SERVER,		// server socket
	};

	struct ServerInfo_t
	{
		netadr_t m_netAdr;
		netadr_t m_netAdrOnline;
		uint16	m_nPort;

		bool m_bActive;		// sv.IsActive
		bool m_bDedicated;	// sv.IsDedicated
		bool m_bLobbyExclusive;	// Exclusive to lobby connections
		bool m_bGroupExclusive;	// Exclusive to group
		bool m_bInMainMenuBkgnd; // Server is in a background map

		char const *m_szServerName;
		char const *m_szMapName;
		char const *m_szMapGroupName;

		int m_numMaxHumanPlayers;
		int m_numHumanPlayers;
	};

	struct ClientInfo_t
	{
		int m_nSignonState;	// client signon state
		int m_nSocket;		// client socket
		INetChannel *m_pNetChannel;

		int m_numHumanPlayers;	// Number of human players on the server
	};

public:
	// Get engine build number
	int GetEngineBuildNumber();

	// Get server info
	void GetServerInfo( ServerInfo_t *pServerInfo );

	// Get client info
	void GetClientInfo( ClientInfo_t *pClientInfo );

	// Update a local server reservation
	void UpdateServerReservation( uint64 uiReservation );

	// Update a client reservation before connecting to a server
	void UpdateClientReservation( uint64 uiReservation, uint64 uiMachineIdHost );

	// Submit a server reservation packet
	void ReserveServer(
		const ns_address &netAdrPublic, const ns_address &netAdrPrivate,
		uint64 nServerReservationCookie, KeyValues *pKVGameSettings,
		IMatchAsyncOperationCallback *pCallback, IMatchAsyncOperation **ppAsyncOperation );

	// Check server reservation cookie matches cookie held by client
	bool CheckServerReservation( 
		const ns_address &netAdrPublic, uint64 nServerReservationCookie, uint32 uiReservationStage,
		IMatchAsyncOperationCallback *pCallback, IMatchAsyncOperation **ppAsyncOperation );

	bool ServerPing( const ns_address &netAdrPublic,
		IMatchAsyncOperationCallback *pCallback, IMatchAsyncOperation **ppAsyncOperation );

	// When client event is fired
	void OnMatchEvent( KeyValues *pEvent );

	// Send a network packet
	int SendPacket (
		INetChannel *chan, int sock,  const netadr_t &to,
		const void *data, int length );
};

// The one net support object (engine/net_support.cpp)
extern CNetSupport g_NetSupport;

// Key of the net support object in the matchmaking extension table
inline constexpr const char *INETSUPPORT_VERSION_STRING = "INETSUPPORT_003";
