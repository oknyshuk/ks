// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

module;
#include <stdarg.h>
#include "choreoactor.h"
#include "choreochannel.h"
#include "choreoscene.h"
#include "eiface.h"
#include "ichoreoeventcallback.h"
#include "irecipientfilter.h"
#include "networkvar.h"
#include "reflect.h"
#include "responserules/response_types.h"
#include "scenefilecache/ISceneFileCache.h"
#include "server_class.h"
#include "studio.h"
#include "usermessages_schema.h"
#include "vphysics_interface.h"
#include "vscript/ivscript.h"
#include "worldsize.h"
#include "ai_criteria.h"
#include "env_debughistory.h"
#include "reflect_datamap.h"
#include "reflect_sendtable.h"
#include "util.h"
#include "vscript_game.h"
#include "ai_debug_shared.h"
#include "edict.h"
module ks.server:sceneentity_ents;

import std;
import ks.core.basetypes;
import ks.core.cmdline;
import ks.core.dbg;
import ks.core.platform;
import ks.core.random;
import ks.core.time;
import ks.core.types;
import ks.core.vprof;
import ks.core.wchartypes;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.vector;
import ks.platform;
import ks.tier1.byte_reader;
import ks.tier1.convar;
import ks.tier1.generichash;
import ks.tier1.iconvar;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import ks.tier1.intern_pool;
import ks.tier1.keyvalues;
import ks.tier1.kvpacker;
import ks.tier1.reflect_wirevar;
import ks.tier1.registry;
import ks.tier1.strtools;
import ks.tier1.timeutils;
import ks.tier1.uniqueid;
import ks.tier1.vector_ops;
import ks.game.ai_activity;
import ks.game.shareddefs;
import ks.game.gamemovement;
import ks.game.mapentities_shared;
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

class CScenePrecacheSystem : public CAutoGameSystem
{
public:
	~CScenePrecacheSystem();
private:
public:
	CScenePrecacheSystem();

	// Level init, shutdown
	void LevelShutdownPreEntity_Impl()
	{
		m_RepeatCounts.clear();
	}

	bool ShouldPrecache( char const *pszScene )
	{
		int hash = HashStringCaselessConventional( pszScene );

		auto [it, bInserted] = m_RepeatCounts.try_emplace( hash, 0 );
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
