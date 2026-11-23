// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

module;
#include <stddef.h>
#include "filesystem.h"
#include "stringregistry.h"
#include "activitylist.h"
#include "networkvar.h"
#include "reflect.h"
#include "reflect_datamap.h"
#include "edict.h"
#include "irecipientfilter.h"
#include "responserules/response_types.h"
#include "scenefilecache/ISceneFileCache.h"
#include "ai_criteria.h"
#include "datamap.h"
#include "bspfile.h"
#include "responserules/response_types_internal.h"
#include "worldsize.h"
#include "ai_speech.h"
module ks.server:activitylist_ents;

import std;
import std.compat;
import ks.core.dbg;
import ks.core.platform;
import ks.platform;
import ks.tier1.interfaces;
import ks.tier1.keyvalues;
import ks.tier1.map_ops;
import ks.game.ai_activity;
import ks.tier1.reflect_wirevar;
import ks.game.shareddefs;
import ks.game.gamemovement;
import ks.core.vprof;
import ks.tier1.convar;
import ks.tier1.iconvar;
import ks.tier1.createinterface;
import ks.tier1.registry;
import ks.tier1.strtools;
import ks.game.mapentities_shared;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.ssequaternion;
import ks.math.vector;
import ks.core.basetypes;
import ks.core.cmdline;
import ks.core.random;
import ks.core.wchartypes;
import ks.tier1.characterset;
import ks.tier1.fmtstr;
import ks.core.numeric;
import ks.tier1.vector_ops;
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

using namespace ResponseRules;

// The classes of activitylist.cpp (their members are defined there), visible to the kind sets.
class CGameResponseSystem : public CResponseSystem
{
public:
	~CGameResponseSystem();
private:
public:
	CGameResponseSystem();

	void Precache();
};


class CDefaultResponseSystem : public CGameResponseSystem, public CAutoGameSystem
{
public:
	~CDefaultResponseSystem();
private:
	typedef CAutoGameSystem BaseClass;

public:
	CDefaultResponseSystem();

	const char *GetScriptFile( void ) 
	{
		return "scripts/talker/response_rules.txt";
	}

	// CAutoServerSystem
	bool Init_Impl();
	void Shutdown_Impl();

	void LevelInitPostEntity_Impl()
	{
	}

	void LevelInitPreEntity_Impl()
	{
		// This will precache the default system

		// FIXME:  This is SLOW the first time you run the engine (can take 3 - 10 seconds!!!)
		if ( ShouldPrecache() )
		{
			Precache();
		}

		ResetResponseGroups();
	}

	void ReloadAllResponseSystems()
	{
		Clear();
		Init();

		// precache sounds in case we added new ones
		Precache();

	}

	friend void CC_RR_DumpHashInfo( const CCommand &args );
};

