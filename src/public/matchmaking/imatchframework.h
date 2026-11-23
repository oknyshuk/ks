#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2009 Valve Corporation

class IMatchFramework;
class IMatchSession;

import ks.core.types;
import ks.platform;
import ks.tier1.iappsystem;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import ks.tier1.keyvalues;

import std;

#include "inetchannel.h"

#include "imatchasync.h"
#include "imatchtitle.h"
#include "imatchnetworkmsg.h"
#include "imatchextensions.h"
#include "imatchevents.h"
#include "imatchsystem.h"
#include "iplayermanager.h"
#include "iplayer.h"
#include "imatchvoice.h"

typedef void (*RankedMatchStartCallback)( KeyValues *pSettings, uint32 volatile *pResult );

class IMatchFramework
{
public:
	//--------------------------------------------------------
	// Lifetime: the startup code calls Connect, Init, Shutdown, Disconnect in a fixed order.
	//--------------------------------------------------------
	bool Connect();
	void Disconnect();
	InitReturnVal_t Init();
	void Shutdown();

	// Run frame of the matchmaking framework
	void RunFrame();
	

	// Get matchmaking extensions
	IMatchExtensions * GetMatchExtensions();

	// Get events container
	IMatchEventsSubscription * GetEventsSubscription();

	// Get the matchmaking title interface
	IMatchTitle * GetMatchTitle();

	// Get the match session interface of the current match framework type
	IMatchSession * GetMatchSession();

	// Get the network msg encode/decode factory
	IMatchNetworkMsgController * GetMatchNetworkMsgController();

	// Get the match system
	IMatchSystem * GetMatchSystem();

	// Send the key values back to the server
	void ApplySettings( KeyValues* keyValues );

	// Entry point to create session
	void CreateSession( KeyValues *pSettings );

	// Entry point to match into a session
	void MatchSession( KeyValues *pSettings );

	// Close the session
	void CloseSession();
	
	// Checks to see if the current game is being played online ( as opposed to locally against bots )
	bool IsOnlineGame( void );

	// Called by the client to notify matchmaking that it should update matchmaking properties based
	// on player distribution among the teams.
	void UpdateTeamProperties( KeyValues *pTeamProperties );

	//
	// Match events, cracked internally before the external subscribers
	//
	void OnEvent( KeyValues *pEvent );

	// Additional matchmaking title-defined interface
public:
	IMatchTitleGameSettingsMgr * GetMatchTitleGameSettingsMgr();

public:
	void SetCurrentMatchSession( IMatchSession *pNewMatchSession );

public:
	IMatchFramework();
	~IMatchFramework();

protected:
	IMatchSession *m_pMatchSession;

	bool m_bJoinTeamSession;
	KeyValues *m_pTeamSessionSettings;

public:
	IMatchFramework( const IMatchFramework & ) = delete;
	IMatchFramework &operator=( const IMatchFramework & ) = delete;
};




// The offline session (the only kind: online sessions are not supported).
class IMatchSession
{
public:
	explicit IMatchSession( KeyValues *pSettings );
	~IMatchSession();
	IMatchSession( const IMatchSession & ) = delete;
	IMatchSession &operator=( const IMatchSession & ) = delete;

	// Get an internal pointer to session system-specific data
	KeyValues * GetSessionSystemData() { return nullptr; }

	// Get an internal pointer to session settings
	KeyValues * GetSessionSettings();

	// Update session settings, only changing keys and values need
	// to be passed and they will be updated
	void UpdateSessionSettings( KeyValues *pSettings );

	// Issue a session command
	void Command( KeyValues *pCommand );

	// Get the lobby or XSession ID
	uint64 GetSessionID();

	// Callback when team changes
	void UpdateTeamProperties( KeyValues *pTeamProperties );

	// Matchmaking-internal: match events, frame update, destruction (delete this), debug print
	void OnEvent( KeyValues *pEvent );
	void Update();
	void Destroy();
	void DebugPrint();
	bool IsAnotherSessionJoinable( char const *pszAnotherSessionInfo ) { return true; }

protected:
	void InitializeGameSettings();
	void OnGamePrepareLobbyForGame();

	KeyValues *m_pSettings;
	KeyValues::AutoDelete m_autodelete_pSettings;

	enum State_t
	{
		STATE_INIT,
		STATE_CONFIG,
		STATE_RUNNING
	};
	State_t m_eState;
	bool m_bExpectingServerReload;
};
