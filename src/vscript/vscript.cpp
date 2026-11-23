// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 2008 Valve Corporation

import std;
import ks.core.random;
import ks.core.vprof;
import ks.platform;
import ks.tier1.iappsystem;
import ks.tier1.interfaces;
#include "vscript/ivscript.h"
import ks.tier1.convar;
#include "vsquirrel/vsquirrel.h"

//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
// Lifetime
bool IScriptManager::Connect() { return true; }
void IScriptManager::Disconnect() {}
InitReturnVal_t IScriptManager::Init() { ConVar_Register(); return INIT_OK; }
void IScriptManager::Shutdown() { ConVar_Unregister(); }

IScriptVM *IScriptManager::CreateVM( ScriptLanguage_t language )
{
	IScriptVM *pVM = nullptr;

	if ( language == SL_SQUIRREL )
	{
		pVM = ScriptCreateSquirrelVM();
	}

	contract_assert( pVM && "Unknown script language\n" );
	if ( pVM )
	{
		pVM->Init();
		ScriptRegisterFunction( pVM, RandomFloat, "Generate a random floating point number within a range, inclusive" );
		ScriptRegisterFunction( pVM, RandomInt, "Generate a random integer within a range, inclusive" );
	}
	return pVM;
}

void IScriptManager::DestroyVM( IScriptVM *p )
{
	if ( p )
	{
		p->Shutdown();
		if ( p->GetLanguage() == SL_SQUIRREL )
		{
			ScriptDestroySquirrelVM( p );
		}
		else
			contract_assert( false && "Unknown script language\n" );
	}
}

//-----------------------------------------------------------------------------
// Singleton
//-----------------------------------------------------------------------------
IScriptManager g_ScriptManager;

