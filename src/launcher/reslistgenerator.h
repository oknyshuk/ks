#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

// Purpose: Defines the entry point for the application.

void ResListGenerator_Init( char const *pchBaseDir, char const *pchGameDir );
void ResListGenerator_Shutdown();
bool ResListGenerator_IsActive();
// Returns true if processing should continue, otherwise false
bool ResListGenerator_TickAndFixupCommandLine();
bool ResListGenerator_ShouldContinue();
