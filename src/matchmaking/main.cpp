// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2007 Valve Corporation

import std;

#include "mm_framework.h"
#include "engine_entry.h"
#include "engine/inetsupport.h"
import ks.math.mathlib;
import ks.tier1.convar;
import ks.tier1.interfaces;
import ks.tier1.strtools;
import ks.tier1.tier1;

// GCSDK uses the console log channel

void LinkMatchmakingLib()
{
	// This function is required for the linker to include IMatchFramework
}

static IMatchFramework g_MatchFramework;
IMatchFramework *g_pMMF = &g_MatchFramework;
IMatchFramework *g_pMatchFramework = &g_MatchFramework;

//
// Lifetime
//

namespace
{

// The extension objects the match framework gives to its extension table (by their table keys)
struct MatchExtInterface_t
{
	char const *m_szName;
	void *m_pvInterface;
	bool m_bConnected;
};

MatchExtInterface_t s_table[] =
{
	{ LOCALIZE_INTERFACE_VERSION,			nullptr, false },
	{ INETSUPPORT_VERSION_STRING,			nullptr, false },
	{ VENGINE_CLIENT_INTERFACE_VERSION,		nullptr, false },
	{ INTERFACEVERSION_VENGINESERVER,		nullptr, false },
	{ INTERFACEVERSION_GAMEEVENTSMANAGER2,	nullptr, false },
};

}

bool IMatchFramework::Connect()
{
	ConVar_Register();

	s_table[0].m_pvInterface = g_pLocalize;
	s_table[1].m_pvInterface = &g_NetSupport;
	s_table[2].m_pvInterface = &ks::eng::engine_client();
	s_table[3].m_pvInterface = &ks::eng::engine_server();
	s_table[4].m_pvInterface = &ks::eng::game_events();

	// Give our extension objects to the extension table
	for ( MatchExtInterface_t &ext : s_table )
	{
		if ( !ext.m_bConnected && ext.m_pvInterface )
		{
			g_pMatchExtensions->RegisterExtensionInterface( ext.m_szName, ext.m_pvInterface );
			ext.m_bConnected = true;
		}
	}

	MathLib_Init( 2.2f, 2.2f, 0.0f, 2.0f );

	return true;
}

void IMatchFramework::Disconnect()
{
	for ( MatchExtInterface_t &ext : s_table )
	{
		if ( ext.m_bConnected )
		{
			g_pMatchExtensions->UnregisterExtensionInterface( ext.m_szName, ext.m_pvInterface );
			ext.m_bConnected = false;
		}
	}

	ConVar_Unregister();
}

bool IsLocalClientConnectedToServer()
{
	return
		( g_pMatchExtensions &&
		  g_pMatchExtensions->GetIVEngineClient() &&
		  ( g_pMatchExtensions->GetIVEngineClient()->IsConnected() ||
		    g_pMatchExtensions->GetIVEngineClient()->IsDrawingLoadingImage() ||
			g_pMatchExtensions->GetIVEngineClient()->IsTransitioningToLoad() ) );
}
