#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

import std;
import ks.platform;

class CBaseClient;
class CPerClientLogoInfo;	// (private to this module)
class CServerLogoInfo;

// Create per-client logo info.
// CPerClientLogoInfo* SV_LogoFile_CreatePerClientLogoInfo();
// void SV_LogoFile_DeletePerClientLogoInfo( CPerClientLogoInfo *pInfo );

// Called when a client's netchan is going away.
// void SV_LogoFile_HandleClientDisconnect( CBaseClient *pClient );

// Register whatever messages the logo files use.
// void SV_LogoFile_NewConnection( INetChannel *chan, CBaseClient *pGameClient );

// Called when the client connects. The client sends its logo file CRC to the server. If the server
// already has it, then it's fine.
// void SV_LogoFile_OnConnect( CBaseClient *pClient, bool bValid, CRC32_t crcValue );
