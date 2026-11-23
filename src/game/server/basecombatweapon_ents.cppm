// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

module;
#include "declare_class.h"
#include "eiface.h"
#include "networkvar.h"
#include "studio.h"
#include "tier2/resourceprecacher.h"
#include "vphysics/constraints.h"
#include "ai_activity.h"
#include "baseentity.h"
#include "collisionutils.h"
#include "reflect.h"
#include "responserules/response_types.h"
#include "server_class.h"
#include "vphysics_interface.h"
#include "worldsize.h"
#include "basecombatweapon_shared.h"
#include "predictable_entity.h"
#include "reflect_datamap.h"
#include "reflect_sendtable.h"
#include "util.h"
module ks.server:basecombatweapon_ents;

import std;
import std.compat;
import ks.core.dbg;
import ks.core.random;
import ks.core.threadtools;
import ks.platform;
import ks.tier1.convar;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import ks.tier1.reflect_wirevar;
import ks.tier1.registry;
import ks.tier1.strtools;
import ks.game.shareddefs;
import ks.game.gamemovement;
import ks.game.mapentities_shared;
import ks.core.basetypes;
import ks.core.numeric;
import ks.game.in_buttons;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.vector;
import ks.tier1.fmtstr;
import ks.tier1.vector_ops;
import ks.game.ai_activity;
import :animating;
import :breakable;
import :brush;
import :combat_character;
import :cstrike15.bot.bot;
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

// The classes of basecombatweapon.cpp (their members are defined there), visible to the kind sets.

class CWeaponList : public CAutoGameSystem
{
public:
	~CWeaponList();
private:
public:
	CWeaponList( char const *name );

	void LevelShutdownPostEntity_Impl()  
	{ 
		m_list.clear();
	}

	void AddWeapon( CBaseCombatWeapon *pWeapon )
	{
		m_list.push_back( pWeapon );
	}

	void RemoveWeapon( CBaseCombatWeapon *pWeapon )
	{
		ks::erase_first( m_list, pWeapon );
	}
	std::vector< CBaseCombatWeapon * > m_list;
};
