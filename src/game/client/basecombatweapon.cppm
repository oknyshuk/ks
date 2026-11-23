// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

module;
#include "cmodel.h"
#include "iclientnetworkable.h"
#include "iclientrenderable.h"
#include "cdll_client_int.h"
#include "client_class.h"
#include "edict.h"
#include "model_types.h"
#include "vphysics_interface.h"
#include "worldsize.h"
#include "ai_activity.h"
#include "basecombatweapon_shared.h"
#include "baseentity.h"
#include "predictable_entity.h"
#include "reflect_predmap.h"
#include "reflect_recvtable.h"
module ks.client:basecombatweapon;

import ks.core.vprof;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.vector;
import ks.math.vmatrix;
import ks.platform;
import ks.tier1.keyvalues;
import ks.tier1.reflect_wirevar;
import ks.game.shareddefs;
import ks.game.gamemovement;
import std;
import std.compat;
import ks.core.basetypes;
import ks.core.dbg;
import ks.core.numeric;
import ks.game.in_buttons;
import ks.tier1.convar;
import ks.tier1.interfaces;
import ks.tier1.strtools;
import ks.tier1.vector_ops;
import ks.game.ai_activity;
import ks.game.mapentities_shared;
import :achievements_and_stats_interface;
import :cstrike15.cs_player_shared;
import :econ.econ_item_schema_minimal;
import :entity_core;
import :entity_kinds;
import :game_system;
import :precache;

// The classes of basecombatweapon.cpp that a closed set lists (a partition, so the set can see them).

class CWeaponList : public CAutoGameSystem
{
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
