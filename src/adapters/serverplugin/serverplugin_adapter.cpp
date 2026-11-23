// SPDX-License-Identifier: MIT
// Copyright (c) 2026 oknyshuk

// Third-party server plugin ABI: adapter TU. A plugin gets this object from the engine factory and
// calls it through its vtable; it forwards to CServerPlugin (vtable-free). IServerPluginCallbacks is only declared.

#include "iserverplugin_abi.h"
#include "sv_plugin.h"

import ks.tier1.createinterface;
import ks.tier1.interfaces;

namespace
{
class ServerPluginHelpersAdapter : public IServerPluginHelpers
{
public:
	void CreateMessage( edict_t *pEntity, DIALOG_TYPE type, KeyValues *data, IServerPluginCallbacks *plugin ) override
	{
		g_pServerPluginHandler->CreateMessage( pEntity, type, data, plugin );
	}
	void ClientCommand( edict_t *pEntity, const char *cmd ) override
	{
		g_pServerPluginHandler->ClientCommand( pEntity, cmd );
	}
	QueryCvarCookie_t StartQueryCvarValue( edict_t *pEntity, const char *pName ) override
	{
		return g_pServerPluginHandler->StartQueryCvarValue( pEntity, pName );
	}
};

ServerPluginHelpersAdapter s_Adapter;
InterfaceReg s_Reg_ServerPluginHelpers( []() -> void * { return static_cast<IServerPluginHelpers *>( &s_Adapter ); }, INTERFACEVERSION_ISERVERPLUGINHELPERS );
}
