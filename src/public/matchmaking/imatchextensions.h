#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2009 Valve Corporation

import std;
import ks.tier1.map_ops;

class ILocalize;
class CNetSupport;
class IEngineVoice;
class IVEngineClient;
class IVEngineServer;
class IServerGameDLL;
class CGameEventManager;
using IGameEventManager2 = CGameEventManager;
class IBaseClientDLL;

// Key of the localize object in the extension table
inline constexpr const char *LOCALIZE_INTERFACE_VERSION = "Localize_001";

class IMatchExtensions
{
public:
	// Registers an extension interface
	void RegisterExtensionInterface( char const *szInterfaceString, void *pvInterface );

	// Unregisters an extension interface
	void UnregisterExtensionInterface( char const *szInterfaceString, void *pvInterface );

	// Gets a pointer to a registered extension interface
	void * GetRegisteredExtensionInterface( char const *szInterfaceString );

public:
	IMatchExtensions();
	~IMatchExtensions();

protected:
	struct RegisteredInterface_t
	{
		void *m_pvInterface;
		int m_nRefCount;

		RegisteredInterface_t() : m_nRefCount( 0 ), m_pvInterface( 0 ) {}
	};
	typedef ks::idict< RegisteredInterface_t > InterfaceMap_t;
	InterfaceMap_t m_mapRegisteredInterfaces;

protected:
	void OnExtensionInterfaceUpdated( char const *szInterfaceString, void *pvInterface );

public:
	ILocalize * GetILocalize() { return m_exts.m_pILocalize; }
	CNetSupport * GetINetSupport() { return m_exts.m_pINetSupport; }
	IEngineVoice * GetIEngineVoice() { return m_exts.m_pIEngineVoice; }
	IVEngineClient * GetIVEngineClient() { return m_exts.m_pIVEngineClient; }
	IVEngineServer * GetIVEngineServer() { return m_exts.m_pIVEngineServer; }
	IServerGameDLL * GetIServerGameDLL() { return m_exts.m_pIServerGameDLL; }
	IGameEventManager2 * GetIGameEventManager2() { return m_exts.m_pIGameEventManager2; }
	IBaseClientDLL * GetIBaseClientDLL() { return m_exts.m_pIBaseClientDLL; }

protected:
	// Known extension interfaces
	struct Exts_t
	{
		inline Exts_t() { std::memset( this, 0, sizeof( *this ) ); }

		ILocalize *m_pILocalize;
		CNetSupport *m_pINetSupport;
		IEngineVoice *m_pIEngineVoice;
		IVEngineClient *m_pIVEngineClient;
		IVEngineServer *m_pIVEngineServer;
		IServerGameDLL *m_pIServerGameDLL;
		IGameEventManager2 *m_pIGameEventManager2;
		IBaseClientDLL *m_pIBaseClientDLL;
	}
	m_exts;

public:
	IMatchExtensions( const IMatchExtensions & ) = delete;
	IMatchExtensions &operator=( const IMatchExtensions & ) = delete;
};
