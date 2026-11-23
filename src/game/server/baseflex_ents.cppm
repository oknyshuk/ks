// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

module;
#include "choreoactor.h"
#include "choreoscene.h"
#include "eiface.h"
#include "irecipientfilter.h"
#include "networkvar.h"
#include "reflect.h"
#include "responserules/response_types.h"
#include "server_class.h"
#include "studio.h"
#include "vphysics_interface.h"
#include "vscript/ivscript.h"
#include "ai_criteria.h"
#include "reflect_datamap.h"
#include "reflect_sendtable.h"
#include "util.h"
#include "vscript_game.h"
#include "reflect_annotations.h"
#include "predictable_entity.h"
#include "shake.h"
#include "baseentity.h"
#include "edict.h"
#include "igameevents.h"
#include "usermessages_schema.h"
#include "declare_class.h"
#include "engine/IEngineTrace.h"
#include "vphysics/player_controller.h"
#include "baseplayer_shared.h"
#include "shareddefs.h"
module ks.server:baseflex_ents;

import std;
import std.compat;
import ks.core.basetypes;
import ks.core.dbg;
import ks.core.platform;
import ks.core.time;
import ks.core.vprof;
import ks.core.wchartypes;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.ssemath;
import ks.math.vector;
import ks.platform;
import ks.tier1.convar;
import ks.tier1.exprevaluator;
import ks.tier1.iconvar;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import ks.tier1.keyvalues;
import ks.tier1.reflect_wirevar;
import ks.tier1.registry;
import ks.tier1.strtools;
import ks.tier1.vector_ops;
import ks.game.ai_activity;
import ks.game.shareddefs;
import ks.game.gamemovement;
import ks.game.mapentities_shared;
import ks.game.tempentity;
import ks.core.types;
import ks.tier1.playerid;
import ks.core.scratcharena;
import ks.game.in_buttons;
import ks.math.transform;
import ks.math.vector2d;
import :animating;
import :breakable;
import :brush;
import :combat_character;
import :cstrike15.bot.bot;
import :cstrike15.bot.cs_bot;
import :cstrike15.gamerules;
import :cstrike15.hostage.cs_simple_hostage;
import :cstrike15.nav;
import :cstrike15.player;
import :cstrike15.stats;
import :cstrike15.weapons;
import :econ.econ_item_schema_minimal;
import :effects;
import :entity;
import :entity_core;
import :entity_handle;
import :entity_io;
import :entity_list;
import :env;
import :flex;
import :functors;
import :game_system;
import :gamerules;
import :logic;
import :nav;
import :phys_objects;
import :physics;
import :player;
import :props;
import :reflect_fields;
import :shared_defs;
import :sharedvar;
import :sound;
import :tempent;
import :triggers;
import :vscript_glue;
import :weapon_info;

// The classes of baseflex.cpp (their members are defined there), visible to the kind sets.

class CFlexSceneFileManager : public CAutoGameSystem
{
public:
	~CFlexSceneFileManager();
private:
public:

	CFlexSceneFileManager( char const *name );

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
		FindSceneFile( nullptr, "phonemes_strong", true );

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
		// The only time instance is NULL is in Init() above, where we're just loading the .vfe files off of the hard disk.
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
		int len = filesystem->ReadFileEx( UTIL_VarArgs( "expressions/%s.vfe", szFilename ), "GAME", &buffer, false, true );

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
			filesystem->FreeOptimalReadBuffer( file->buffer );
			delete file;
		}
	}

	std::vector< CFlexSceneFile * > m_FileList;
};
