// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) Valve Corporation
// Copyright (c) 1996-2005 Valve Corporation

module;
#include "igameevents.h"
#include "matchmaking/imatchframework.h"
#include "client_class.h"
#include "declare_class.h"
#include "edict.h"
#include "gametypes.h"
#include "inputsystem/iinputsystem.h"
#include "irecipientfilter.h"
#include "platforminputdevice.h"
#include "reflect_annotations.h"
#include "vphysics_interface.h"
#include "../cdll_client_int.h"
#include "../reflect_recvtable.h"
module ks.client:cstrike15.cs_player_2;

import std;
import ks.tier1.closed_set;
import std.compat;
import ks.core.dbg;
import ks.core.threadtools;
import ks.game.cstrike15.cs_achievementdefs;
import ks.game.cstrike15.cs_player_rank_shared;
import ks.platform;
import ks.tier1.convar;
import ks.tier1.fmtstr;
import ks.tier1.iconvar;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import ks.tier1.keyvalues;
import ks.tier1.reflect_wirevar;
import ks.tier1.registry;
import ks.tier1.strtools;
import ks.game.gamemovement;
import ks.core.basetypes;
import ks.core.platform;
import ks.core.types;
import ks.core.vprof;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.ssemath;
import ks.math.vector;
import ks.math.vector2d;
import ks.tier1.cvar;
import ks.tier1.exprevaluator;
import ks.tier1.icvar;
import ks.tier1.vector_ops;
import ks.game.ai_activity;
import ks.game.shareddefs;
import ks.game.mapentities_shared;
import :achievements_and_stats_interface;
import :cstrike15.cs_player_shared;
import :cstrike15.cs_team;
import :econ.econ_item_schema_minimal;
import :gamevars_shared;
import :precache;
import :triggers;

// The entity classes of cs_player_2.cpp (a partition, so the closed set of entity kinds can see them).

inline constexpr auto MATERIAL_NAME_LENGTH = 16;

class CFootstepControl : public CBaseTrigger
{
	[[no_unique_address]] ks::kind_stamp< CFootstepControl > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_FootstepControl" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CFootstepControl, CBaseTrigger );
	DECLARE_CLIENTCLASS();

	CFootstepControl( void );
	~CFootstepControl() noexcept;

	[[= ks::reflect::Net{} ]] char m_source[MATERIAL_NAME_LENGTH];
	[[= ks::reflect::Net{} ]] char m_destination[MATERIAL_NAME_LENGTH];
};
