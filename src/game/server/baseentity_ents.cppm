// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2009 Valve Corporation

module;
#include <ctype.h>
#include "cached_file_data.h"
#include "engine/IEngineTrace.h"
#include "collisionutils.h"
#include "coordsize.h"
#include "eiface.h"
#include "igameevents.h"
#include "irecipientfilter.h"
#include "model_types.h"
#include "networkvar.h"
#include "reflect.h"
#include "responserules/response_types.h"
#include "server_class.h"
#include "studio.h"
#include "videocfg/videocfg.h"
#include "vphysics/friction.h"
#include "vphysics_interface.h"
#include "vscript/ivscript.h"
#include "ai_criteria.h"
#include "baseentity.h"
#include "enginecallback.h"
#include "env_debughistory.h"
#include "reflect_datamap.h"
#include "reflect_sendtable.h"
#include "shareddefs.h"
#include "vscript_game.h"
#include "bittools.h"
#include "reflect_annotations.h"
#include "vcollide_parse.h"
#include "predictable_entity.h"
module ks.server:baseentity_ents;

import std;
import std.compat;
import ks.core.basetypes;
import ks.core.dbg;
import ks.core.logging;
import ks.core.memalloc;
import ks.core.platform;
import ks.core.random;
import ks.core.scratcharena;
import ks.core.threadtools;
import ks.core.types;
import ks.core.vprof;
import ks.game.cellcoord;
import ks.game.entity_cast;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.ssemath;
import ks.math.transform;
import ks.math.vector;
import ks.math.vmatrix;
import ks.platform;
import ks.tier1.convar;
import ks.tier1.fmtstr;
import ks.tier1.iconvar;
import ks.tier1.icvar;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import ks.tier1.keyvalues;
import ks.tier1.map_ops;
import ks.tier1.reflect_wirevar;
import ks.tier1.registry;
import ks.tier1.string_ops;
import ks.tier1.strtools;
import ks.tier1.vector_ops;
import ks.vstdlib.ikeyvaluessystem;
import ks.game.shareddefs;
import ks.game.gamemovement;
import ks.game.mapentities_shared;
import ks.core.wchartypes;
import ks.tier1.exprevaluator;
import ks.game.entitycore;
import :animating;
import :breakable;
import :brush;
import :combat_character;
import :cstrike15.bot.bot;
import :cstrike15.bot.cs_bot;
import :cstrike15.gamerules;
import :cstrike15.nav;
import :cstrike15.player;
import :cstrike15.stats;
import :cstrike15.weapons;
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

extern CCachedFileData< CModelSoundsCache > g_ModelSoundsCache;

// The classes of baseentity.cpp (their members are defined there), visible to the kind sets.

class CModelSoundsCacheSaver: public CAutoGameSystem
{
public:
	~CModelSoundsCacheSaver();
private:
public:
	CModelSoundsCacheSaver( const char *name );
	void LevelInitPostEntity_Impl()
	{

		if ( g_ModelSoundsCache.IsDirty() )
		{
			g_ModelSoundsCache.Save();
		}
	}
	void LevelShutdownPostEntity_Impl()
	{

		if ( g_ModelSoundsCache.IsDirty() )
		{
			g_ModelSoundsCache.Save();
		}
	}
};

class CModelPrecacheSystem : public CAutoGameSystem
{
public:
	~CModelPrecacheSystem();
private:
public:
	CModelPrecacheSystem();

	// Level init, shutdown
	void LevelShutdownPreEntity_Impl()
	{
		m_RepeatCounts.clear();
	}

	bool ShouldPrecache( int nModelIndex )
	{
		auto [it, bInserted] = m_RepeatCounts.try_emplace( nModelIndex, 0 );
		if ( !bInserted )
		{
			it->second++;
			return false;
		}

		return true;
	}

private:

	std::map< int, int > m_RepeatCounts;
};
