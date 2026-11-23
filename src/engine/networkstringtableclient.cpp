// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

#include "networkstringtable.h"
#include "client.h"
import ks.tier1.createinterface;

 	static INetworkStringTableContainer s_NetworkStringTableClient;
	INetworkStringTableContainer *networkStringTableContainerClient = &s_NetworkStringTableClient;

#include "engine_entry.h"
INetworkStringTableContainer &ks::eng::string_tables_client() { return s_NetworkStringTableClient; }

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CL_PrintStringTables( void )
{
#ifndef DEDICATED
	if ( GetBaseLocalClient().m_StringTableContainer )
	{
		GetBaseLocalClient().m_StringTableContainer->Dump();
	}
#endif
}
