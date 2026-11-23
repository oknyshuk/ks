// SPDX-License-Identifier: None
// Copyright (c) 2007 Turtle Rock Studios, Inc. - All Rights Reserved
// Copyright 2005 Turtle Rock Studios, Inc.

module;
#include "collisionutils.h"
#include "eiface.h"
#include "networkvar.h"
#include "reflect.h"
#include "responserules/response_types.h"
#include "studio.h"
#include "vphysics_interface.h"
#include "baseentity.h"
#include "reflect_datamap.h"
#include "util.h"
#include "edict.h"
#include "filesystem.h"
#include "declare_class.h"
module ks.server:fogvolume_ents;

import std;
import ks.tier1.closed_set;
import ks.math.compressed_vector;
import ks.math.vector;
import ks.platform;
import ks.tier1.convar;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import ks.tier1.reflect_wirevar;
import ks.tier1.registry;
import ks.tier1.vector_ops;
import ks.game.shareddefs;
import ks.game.gamemovement;
import ks.game.mapentities_shared;
import ks.core.dbg;
import ks.core.platform;
import ks.math.mathlib;
import ks.tier1.fmtstr;
import ks.tier1.iconvar;
import ks.tier1.keyvalues;
import ks.tier1.map_ops;
import ks.tier1.strtools;
import ks.core.random;
import :animating;
import :breakable;
import :brush;
import :combat_character;
import :core_types;
import :cstrike15.bot.bot;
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

enum EntFinderMethod_t
{
	ENT_FIND_METHOD_NEAREST = 0,
	ENT_FIND_METHOD_FARTHEST,
	ENT_FIND_METHOD_RANDOM,
};

// The entity classes of fogvolume.cpp (their members are defined there), visible to :entity_kinds.

class CPointEntityFinder : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CPointEntityFinder > m_kindStamp{ this };
public:
	~CPointEntityFinder();
private:
	public: void Activate_Impl( void );
	private:

	DECLARE_CLASS( CPointEntityFinder, CBaseEntity );

private:

	EHANDLE						m_hEntity;
	[[= ks::reflect::Key{ .name = "filtername" } ]] string_t					m_iFilterName;
	CHandle<class CBaseFilter>	m_hFilter;
	[[= ks::reflect::Key{ .name = "referencename" } ]] string_t					m_iRefName;
	EHANDLE						m_hReference;

	[[= ks::reflect::Key{ .name = "method" } ]] EntFinderMethod_t			m_FindMethod;

	void FindEntity( void );
	void FindByDistance( void );
	void FindByRandom( void );

	// Input handlers
	[[= ks::reflect::Input{ .name = "FindEntity", .type = FIELD_VOID } ]] void InputFindEntity( inputdata_t &inputdata );

	// Output handlers
	[[= ks::reflect::Key{ .name = "OnFoundEntity" } ]] COutputEvent m_OnFoundEntity;

	DECLARE_DATADESC();
};
