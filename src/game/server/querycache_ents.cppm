// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2009 Valve Corporation

module;
#include <stddef.h>
#include "eiface.h"
#include "networkvar.h"
#include "reflect.h"
#include "responserules/response_types.h"
#include "server_class.h"
#include "studio.h"
#include "vphysics_interface.h"
#include "baseentity.h"
#include "reflect_datamap.h"
#include "reflect_sendtable.h"
#include "util.h"
#include "bone_accessor.h"
#include "bone_setup.h"
#include "vcollide_parse.h"
#include "vphysics/collision_set.h"
#include "vphysics/constraints.h"
#include "edict.h"
#include "SoundEmitterSystem/isoundemittersystembase.h"
#include "const.h"
#include "irecipientfilter.h"
#include "rope_shared.h"
module ks.server:querycache_ents;

import std;
import ks.tier1.closed_set;
import std.compat;
import ks.core.dbg;
import ks.core.platform;
import ks.core.tslist;
import ks.core.types;
import ks.math.compressed_vector;
import ks.math.vector;
import ks.platform;
import ks.tier1.convar;
import ks.tier1.iconvar;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import ks.tier1.intrusive_list;
import ks.tier1.reflect_wirevar;
import ks.tier1.registry;
import ks.vstdlib.jobthread;
import ks.game.shareddefs;
import ks.game.mapentities_shared;
import ks.tier1.strtools;
import ks.game.gamemovement;
import ks.core.basetypes;
import ks.core.numeric;
import ks.core.vprof;
import ks.core.wchartypes;
import ks.math.mathlib;
import ks.math.vmatrix;
import ks.tier1.bit_ops;
import ks.tier1.small_vector;
import ks.tier1.vector_ops;
import ks.game.rope_helpers;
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

// The entity classes of querycache.cpp (their members are defined there), visible to :entity_kinds.

class CRagdollManager : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CRagdollManager > m_kindStamp{ this };
public:
	~CRagdollManager();
private:
	[[= ks::reflect::NetTable{ .name = "DT_RagdollManager", .base = false } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CRagdollManager, CBaseEntity );
	DECLARE_SERVERCLASS();
	DECLARE_DATADESC();

	CRagdollManager();

	void	Activate_Impl();
	int		UpdateTransmitState_Impl();

	[[= ks::reflect::Input{ .name = "SetMaxRagdollCount", .type = FIELD_INTEGER } ]] void InputSetMaxRagdollCount(inputdata_t &data);

	int DrawDebugTextOverlays_Impl(void);

public:

	void UpdateCurrentMaxRagDollCount();

	[[= ks::reflect::Net{ .bits = 6 } ]] ks::net::var< int > m_iCurrentMaxRagdollCount{ this };

	[[= ks::reflect::Key{ .name = "MaxRagdollCount" } ]] int m_iMaxRagdollCount;

	[[= ks::reflect::Key{ .name = "SaveImportant" } ]] bool m_bSaveImportant;
};
