// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

module;
#include "bone_setup.h"
#include "choreoactor.h"
#include "choreoscene.h"
#include "client_class.h"
#include "engine/ivmodelinfo.h"
#include "mouthinfo.h"
#include "sentence.h"
#include "soundinfo.h"
#include "reflect_predmap.h"
#include "reflect_recvtable.h"
#include "reflect_annotations.h"
#include "predictable_entity.h"
#include "edict.h"
#include "shake.h"
#include "vphysics_interface.h"
#include "baseentity.h"
module ks.client:baseflex;

import std;
import std.compat;
import ks.core.basetypes;
import ks.core.dbg;
import ks.core.memalloc;
import ks.core.numeric;
import ks.core.platform;
import ks.core.vprof;
import ks.core.wchartypes;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.transform;
import ks.math.vector;
import ks.platform;
import ks.tier1.convar;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import ks.tier1.interpolatedvar;
import ks.tier1.keyvalues;
import ks.tier1.reflect_wirevar;
import ks.tier1.registry;
import ks.tier1.strtools;
import ks.tier1.vector_ops;
import ks.game.mapentities_shared;
import ks.game.shareddefs;
import ks.game.gamemovement;
import :achievements_and_stats_interface;
import :entity_core;
import :entity_kinds;
import :flex;
import :game_system;
import :precache;
import :shared_defs;
import :weapon_info;

// The classes of baseflex.cpp that a closed set lists (a partition, so the set can see them).

class CFlexSceneFileManager : public CAutoGameSystem
{
public:

	CFlexSceneFileManager();

	bool InitRecursive( const char *pFolder )
	{
		if ( pFolder == nullptr )
		{
			pFolder = "expressions";

		}

		char directory[ MAX_PATH ];
		V_snprintf( directory, sizeof( directory ), "%s/*.*", pFolder );

		FileFindHandle_t fh;
		const char *fn;
		
		for (fn = g_pFullFileSystem->FindFirst( directory, &fh ); fn; fn = g_pFullFileSystem->FindNext( fh ) )
		{
			if ( !stricmp( fn, ".") || !stricmp( fn, "..") )
			{
				continue;
			}

			if ( g_pFullFileSystem->FindIsDirectory( fh ) )
			{
				char folderpath[MAX_PATH];
				V_snprintf( folderpath, sizeof( folderpath ), "%s/%s", pFolder, fn );

				InitRecursive( folderpath );
				continue;
			}

			const char *pExt = V_GetFileExtension( fn );
			if ( pExt && V_stricmp( pExt, "vfe" ) )
			{
				continue;
			}

			char fullFileName[MAX_PATH];
			V_snprintf( fullFileName, sizeof(fullFileName), "%s/%s", pFolder, fn );

			// strip default folder and extension
			int index = V_strlen( "expressions/" );
			char vfeName[ MAX_PATH ];
			V_StripExtension( &fullFileName[index], vfeName, sizeof( vfeName ) );
			V_FixSlashes( vfeName );

			FindSceneFile( nullptr, vfeName, true );
		}
		return true;
	}

	bool Init_Impl()
	{
		// Trakcer 16692:  Preload these at startup to avoid hitch first time we try to load them during actual gameplay
		FindSceneFile( nullptr, "phonemes", true );
		FindSceneFile( nullptr, "phonemes_weak", true );
		FindSceneFile(nullptr,  "phonemes_strong", true );

		InitRecursive( nullptr );
		return true;
	}

	// Tracker 14992:  We used to load 18K of .vfes for every CBaseFlex who lipsynced, but now we only load those files once globally.
	// Note, we could wipe these between levels, but they don't ever load more than the weak/normal/strong phoneme classes that I can tell
	//  so I'll just leave them loaded forever for now
	void Shutdown_Impl()
	{
		DeleteSceneFiles();
	}

	//-----------------------------------------------------------------------------
	// Purpose: Sets up translations
	// Input  : *instance - 
	//			*pSettinghdr - 
	// Output : 	void
	//-----------------------------------------------------------------------------
	void EnsureTranslations( CBaseFlex *instance, const flexsettinghdr_t *pSettinghdr )
	{
		// The only time instance is NULL is in Init_Impl() above, where we're just loading the .vfe files off of the hard disk.
		if ( instance )
		{
			instance->EnsureTranslations( pSettinghdr );
		}
	}

	const void *FindSceneFile( CBaseFlex *instance, const char *filename, bool allowBlockingIO )
	{
		char szFilename[MAX_PATH];
		V_strcpy( szFilename, filename );
		
		V_FixSlashes( szFilename );

		// See if it's already loaded
		int i;
		for ( i = 0; i < std::ssize( m_FileList ); i++ )
		{
			CFlexSceneFile *file = m_FileList[ i ];
			if ( file && !V_stricmp( file->filename, szFilename ) )
			{
				// Make sure translations (local to global flex controller) are set up for this instance
				EnsureTranslations( instance, ( const flexsettinghdr_t * )file->buffer );
				return file->buffer;
			}
		}
		
		if ( !allowBlockingIO )
		{
			return nullptr;
		}

		// Load file into memory
		void *buffer = nullptr;
		int len = filesystem->ReadFileEx( VarArgs( "expressions/%s.vfe", szFilename ), "GAME", &buffer );

		if ( !len )
			return nullptr;

		// Create scene entry
		CFlexSceneFile *pfile = new CFlexSceneFile;
		// Remember filename
		V_strncpy( pfile->filename, szFilename, sizeof( pfile->filename ) );
		// Remember data pointer
		pfile->buffer = buffer;
		// Add to list
		m_FileList.push_back( pfile );

		// Swap the entire file

		// Fill in translation table
		EnsureTranslations( instance, ( const flexsettinghdr_t * )pfile->buffer );

		// Return data
		return pfile->buffer;
	}

private:

	void DeleteSceneFiles()
	{
		while ( !m_FileList.empty() )
		{
			CFlexSceneFile *file = m_FileList[ 0 ];
			m_FileList.erase( m_FileList.begin() + 0 );
			delete[] ( byte * )file->buffer;
			delete file;
		}
	}

	std::vector< CFlexSceneFile * > m_FileList;
};
