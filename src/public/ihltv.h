#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

import std;
import ks.platform;

class IHLTVDirector;
class CGameEvent;
using IGameEvent = CGameEvent;
class CGameInfo;
struct netadr_s;



//-----------------------------------------------------------------------------
// Interface the HLTV module exposes to the engine
//-----------------------------------------------------------------------------
inline constexpr const char *INTERFACEVERSION_HLTVSERVER = "HLTVServer001";

class CHLTVServer;
class CBaseClient;

// Public view of the HLTV server (CHLTVServer is its only derived class)
class IHLTVServer
{
public:
	IHLTVDirector *GetDirector() { return m_Director; }	// get director interface
	int		GetHLTVSlot() { return m_nPlayerSlot; } // return entity index-1 of HLTV in game
	float	GetOnlineTime(); // seconds since broadcast started
	void	GetLocalStats( int &proxies, int &slots, int &specs );
	void	GetGlobalStats( int &proxies, int &slots, int &specs );

	const netadr_s *GetRelayAddress(); // returns relay address

	bool	IsMasterProxy() { return m_MasterClient != nullptr; } // true, if this is the HLTV master proxy
	bool	IsDemoPlayback() { return false; } // true if this is a HLTV demo

	void	BroadcastEvent( IGameEvent *event ); // send a director command to all specs

	bool		IsRecording();
	const char* GetRecordingDemoFilename();
	void		StartAutoRecording();
	void		StopRecording( const CGameInfo *pGameInfo = nullptr );

	CBaseClient		*m_MasterClient = nullptr;	// if != NULL, this is the master HLTV
	IHLTVDirector	*m_Director = nullptr;	// HTLV director exported by game.dll
	int				m_nPlayerSlot = 0;	// slot of HLTV client on game server
	float			m_flStartTime = 0;

private:
	CHLTVServer &self();
};
