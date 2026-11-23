// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

module;
#include "edict.h"
#include "studio.h"
#include "bspflags.h"
#include "const.h"
#include "vphysics_interface.h"
module ks.client:death;

import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.vector;
import ks.platform;
import ks.tier1.reflect_wirevar;
import ks.game.ai_activity;
import std;
import ks.core.basetypes;
import ks.core.types;
import ks.math.ssemath;
import ks.math.vector2d;
import ks.math.vmatrix;
import ks.tier1.exprevaluator;
import ks.tier1.interfaces;
import ks.tier1.strtools;
import ks.game.gamemovement;
import ks.game.mapentities_shared;
import ks.game.shareddefs;
import ks.core.dbg;
import ks.core.vprof;
import ks.tier1.intern_pool;
import ks.tier1.keyvalues;
import ks.tier1.map_ops;
import :achievements_and_stats_interface;
import :game_system;
import :precache;
import :shared_defs;

// The classes of death.cpp that a closed set lists (a partition, so the set can see them).

class CDecalEmitterSystem : public IDecalEmitterSystem, public CAutoGameSystem
{
public:
	CDecalEmitterSystem( char const *name );

	bool		Init_Impl();
	void		Shutdown_Impl();
	void		LevelInitPreEntity_Impl();

	// Public interface
	int			GetDecalIndexForName_Impl( char const *decalname );
	char const *TranslateDecalForGameMaterial_Impl( char const *decalName, unsigned char gamematerial );

private:
	char const		*ImpactDecalForGameMaterial( int gamematerial );
	void			LoadDecalsFromScript( char const *filename );
	void			Clear();

	struct DecalListEntry
	{
		DecalListEntry()
		{
			precache_index	= -1;
			weight			= 1.0f;
		}

		std::string_view	name;	// view into m_DecalFileNames
		int			precache_index;
		float		weight;
	};

	struct DecalEntry
	{
		DecalEntry()
		{
		}

		DecalEntry( const DecalEntry& src )
		{
			int c = std::ssize( src.indices );
			for ( int i = 0; i < c; i++ )
			{
				indices.push_back( src.indices[ i ] );
			}
		}

		DecalEntry& operator = ( const DecalEntry& src )
		{
			if ( this == &src )
				return *this;

			int c = std::ssize( src.indices );
			for ( int i = 0; i < c; i++ )
			{
				indices.push_back( src.indices[ i ] );
			}

			return *this;
		}

		std::vector< int >	indices;
	};

	std::vector< DecalListEntry >	m_AllDecals;
	ks::idict< DecalEntry >			m_Decals;
	ks::intern_pool					m_DecalFileNames;
	// Game material -> its decal in m_Decals; both are only cleared together.
	ks::idict< ks::idict< DecalEntry >::const_iterator >	m_GameMaterialTranslation;
};
