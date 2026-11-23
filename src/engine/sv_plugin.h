#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

#include "eiface.h"
#include "engine/iserverplugin.h"
#include "iserverplugin_abi.h"
import std;
import ks.core.basetypes;
import ks.core.types;
import ks.core.wchartypes;
import ks.tier1.convar;
import ks.tier1.createinterface;
import ks.tier1.keyvalues;

//---------------------------------------------------------------------------------
// Purpose: a single plugin
//---------------------------------------------------------------------------------
class CPlugin
{
public:
	CPlugin();
	~CPlugin();

	const char *GetName();
	bool Load( const char *fileName );
	void Unload();
	void Disable( bool state );
	bool IsDisabled() { return m_bDisable; }
	int GetPluginInterfaceVersion() const { return m_iPluginInterfaceVersion; }

	IServerPluginCallbacks *GetCallback();

private:
	void SetName( const char *name );
	char m_szName[128];
	bool m_bDisable;
	
	IServerPluginCallbacks *m_pPlugin;
	int m_iPluginInterfaceVersion;	// Tells if we got INTERFACEVERSION_ISERVERPLUGINCALLBACKS or an older version.
	
	CSysModule		*m_pPluginModule;
};

//---------------------------------------------------------------------------------
// Purpose: implenents passthroughs for plugins and their special helper functions
//---------------------------------------------------------------------------------
class CServerPlugin
{
public:
	CServerPlugin();
	~CServerPlugin();

	// management functions
	void LoadPlugins();
	void UnloadPlugins();
	bool UnloadPlugin( int index );
	bool LoadPlugin( const char *fileName );

	void DisablePlugins();
	void DisablePlugin( int index );

	void EnablePlugins();
	void EnablePlugin( int index );

	void PrintDetails();

	// multiplex the passthroughs
	void			LevelInit( char const *pMapName, 
									char const *pMapEntities, char const *pOldLevel, 
									char const *pLandmarkName, bool loadGame, bool background );
	void			ServerActivate( edict_t *pEdictList, int edictCount, int clientMax );
	void			GameFrame( bool simulating );
	void			LevelShutdown( void );

	void			ClientActive( edict_t *pEntity, bool bLoadGame );
	void			ClientFullyConnect( edict_t *pEntity );
	void			ClientDisconnect( edict_t *pEntity );
	void			ClientPutInServer( edict_t *pEntity, char const *playername );
	void			SetCommandClient( int index );
	void			ClientSettingsChanged( edict_t *pEdict );
	bool			ClientConnect( edict_t *pEntity, const char *pszName, const char *pszAddress, char *reject, int maxrejectlen );
	void			ClientCommand( edict_t *pEntity, const CCommand &args );
	void			NetworkIDValidated( const char *pszUserName, const char *pszNetworkID );
	void			OnQueryCvarValueFinished( QueryCvarCookie_t iCookie, edict_t *pPlayerEntity, EQueryCvarValueStatus eStatus, const char *pCvarName, const char *pCvarValue );


	// implement helpers
	void CreateMessage( edict_t *pEntity, DIALOG_TYPE type, KeyValues *data, IServerPluginCallbacks *plugin );
	void ClientCommand( edict_t *pEntity, const char *cmd );
	QueryCvarCookie_t StartQueryCvarValue( edict_t *pEntity, const char *pName );

private:
	std::vector< std::unique_ptr< CPlugin > >	m_Plugins;
	IPluginHelpersCheck		*m_PluginHelperCheck;

public:
	//New plugin interface callbacks
	void			OnEdictAllocated( edict_t *edict );
	void			OnEdictFreed( const edict_t *edict  ); 

};

extern CServerPlugin *g_pServerPluginHandler;

class CBaseClient;
QueryCvarCookie_t SendCvarValueQueryToClient( CBaseClient *client, const char *pCvarName, bool bPluginQuery );
