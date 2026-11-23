#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

import std;
import ks.platform;
import ks.tier1.convar;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import ks.tier1.keyvalues;

class CCommand;

enum ESystemNotify
{
	SYSTEMNOTIFY_STORAGEDEVICES_CHANGED,
	SYSTEMNOTIFY_USER_SIGNEDIN,
	SYSTEMNOTIFY_USER_SIGNEDOUT,
	SYSTEMNOTIFY_XLIVE_LOGON_ESTABLISHED,      // we are logged into live service
	SYSTEMNOTIFY_XLIVE_LOGON_CLOSED,		   // no longer logged into live - either from natural (signed out) or unnatural (e.g. severed net connection) causes	
	SYSTEMNOTIFY_XUIOPENING,
	SYSTEMNOTIFY_XUICLOSED,
	SYSTEMNOTIFY_INVITE_SHUTDOWN,				// Cross-game invite is causing us to shutdown
	SYSTEMNOTIFY_MUTECHANGED,					// Player changed mute settings
	SYSTEMNOTIFY_INPUTDEVICESCHANGED,			// Input device has changed (used for controller disconnection)
	SYSTEMNOTIFY_PROFILE_UNAVAILABLE,			// Profile failed to read or write
};

// these are used to show the modal message box on different slots
enum ECommandMsgBoxSlot
{
	CMB_SLOT_FULL_SCREEN = -1,
	CMB_SLOT_PLAYER_0,
	CMB_SLOT_PLAYER_1,
};

//-----------------------------------------------------------------------------
// Purpose: the GameUI entry points the engine calls. CGameUI is a concrete class inside the
// client; the client installs one static GameUIHooks (returned by ks::client::game_ui_hooks(), see
// game_entry.h) and the engine calls through it.
//-----------------------------------------------------------------------------
struct GameUIHooks
{
	// initialization/shutdown
	void ( *Initialize )( CreateInterfaceFn appFactory );
	void ( *PostInit )();

	// connect to other interfaces at the same level (client.dll/server.dll)
	void ( *Connect )( CreateInterfaceFn gameFactory );

	void ( *Start )();
	void ( *Shutdown )();
	void ( *RunFrame )();

	// notifications
	void ( *OnGameUIActivated )();
	void ( *OnGameUIHidden )();

	void ( *OnLevelLoadingStarted )( const char *levelName, bool bShowProgressDialog );
	void ( *OnLevelLoadingFinished )( bool bError, const char *failureReason, const char *extendedReason );
	void ( *StartLoadingScreenForCommand )( const char *command );
	void ( *StartLoadingScreenForKeyValues )( KeyValues *keyValues );

	// level loading progress, returns true if the screen needs updating
	bool ( *UpdateProgressBar )( float progress, const char *statusText, bool showDialog );
	// Shows progress desc, returns previous setting... (used with custom progress bars )
	bool ( *SetShowProgressText )( bool show );
	bool ( *UpdateSecondaryProgressBar )( float progress, const wchar_t *desc );

	void ( *OnConnectToServer2 )( const char *game, int IP, int connectionPort );
	void ( *OnDisconnectFromServer )();

	void ( *NeedConnectionProblemWaitScreen )();

	bool ( *LoadingProgressWantsIsolatedRender )( bool bContextValid );

	bool ( *IsPlayingFullScreenVideo )();
};

