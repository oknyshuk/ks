#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation
// Copyright (c) 2026 oknyshuk

// Purpose: The dedicated server front end

import ks.tier1.interfaces;

//-----------------------------------------------------------------------------
// Forward declarations 
//-----------------------------------------------------------------------------
class CDedicatedServerAPI;


//-----------------------------------------------------------------------------
// Singleton interfaces 
//-----------------------------------------------------------------------------
extern CDedicatedServerAPI *engine;


// main server entry point after init
void RunServer( bool bSupressStdIOBecauseWeAreAForkedChild );

void RunServerSubProcesses( int nNumChildInstances );

// modify the command line, replacing all occurrences of ## with nIndex
void PerformCommandLineSubstitutions( int nIndex );


// forked subprocess index. 0 for master or not forked mode
extern int g_nSubProcessId;
