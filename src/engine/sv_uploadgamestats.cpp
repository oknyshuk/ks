// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation


import ks.core.cmdline;
import ks.core.platform;
import ks.platform;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import ks.tier1.strtools;
#include "eiface.h"
#include "materialsystem/imaterialsystemhardwareconfig.h"
#include "sv_uploadgamestats.h"

bool IUploadGameStats::UploadGameStats( char const *mapname,
		unsigned int blobversion, unsigned int blobsize, const void *pvBlobData )
{
	return false;
}

void IUploadGameStats::InitConnection( void )
{
}

void IUploadGameStats::UpdateConnection( void )
{
}

bool IUploadGameStats::IsGameStatsLoggingEnabled()
{
	return !CommandLine()->FindParm( "-nogamestats" );
}

void IUploadGameStats::GetPseudoUniqueId( char *buf, std::size_t bufsize )
{
	V_memset( buf, 0, bufsize );
	V_strncpy( buf, "unknown", bufsize );
}

bool IUploadGameStats::IsCyberCafeUser( void )
{
	return false;
}

bool IUploadGameStats::IsHDREnabled( void )
{
#if defined( DEDICATED )
	return false;
#else
	return g_pMaterialSystemHardwareConfig->GetHDREnabled();
#endif
}




static IUploadGameStats g_UploadGameStats;
IUploadGameStats *g_pUploadGameStats = &g_UploadGameStats;
#include "engine_entry.h"
IUploadGameStats &ks::eng::upload_game_stats() { return g_UploadGameStats; }

void AsyncUpload_QueueData( char const *szMapName, uint uiBlobVersion, uint uiBlobSize, const void *pvBlob )
{
}
