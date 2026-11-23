// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

module;
#include "bone_setup.h"
#include "eiface.h"
#include "igameevents.h"
#include "model_types.h"
#include "networkvar.h"
#include "reflect.h"
#include "responserules/response_types.h"
#include "server_class.h"
#include "vphysics_interface.h"
#include "vscript/ivscript.h"
#include "ai_activity.h"
#include "baseentity.h"
#include "reflect_datamap.h"
#include "reflect_sendtable.h"
#include "vscript_game.h"
#include "datacache/idatacache.h"
#include "reflect_annotations.h"
#include "predictable_entity.h"
module ks.server:baseanimating_ents;

import std;
import std.compat;
import ks.core.basetypes;
import ks.core.dbg;
import ks.core.random;
import ks.core.threadtools;
import ks.core.types;
import ks.core.vprof;
import ks.math.aabb;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.ssemath;
import ks.math.transform;
import ks.math.vector;
import ks.math.vmatrix;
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
import ks.game.ai_activity;
import ks.game.shareddefs;
import ks.game.mapentities_shared;
import ks.tier1.datamanager;
import :animating;
import :breakable;
import :brush;
import :combat_character;
import :effects;
import :entity;
import :entity_core;
import :entity_handle;
import :entity_io;
import :entity_list;
import :env;
import :flex;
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

// The classes of baseanimating.cpp (their members are defined there), visible to the kind sets.

class CTraceFilterSkipNPCs : public CTraceFilterSimple
{
public:
	~CTraceFilterSkipNPCs();
private:
public:
	CTraceFilterSkipNPCs( const IHandleEntity *passentity, int collisionGroup );

	bool ShouldHitEntity( IHandleEntity *pServerEntity, int contentsMask )
	{
		if ( CTraceFilterSimple::ShouldHitEntity(pServerEntity, contentsMask) )
		{
			CBaseEntity *pEntity = EntityFromEntityHandle( pServerEntity );
			

			return true;
		}
		return false;
	}
};
