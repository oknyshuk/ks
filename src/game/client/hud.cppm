// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2008 Valve Corporation

module;
#include <stdarg.h>
#include <wchar.h>
#include <stddef.h>
#include "usermessages_schema.h"
#include "cdll_client_int.h"
#include "cdll_int.h"
#include "edict.h"
#include "engine/IEngineSound.h"
#include "igameevents.h"
#include "localize/ilocalize.h"
#include "tier2/resourceprecacher.h"
#include "datacache/imdlcache.h"
#include "client_class.h"
#include "declare_class.h"
#include "engine/ICollideable.h"
#include "engine/ivmodelinfo.h"
#include "irecipientfilter.h"
#include "reflect_annotations.h"
#include "vphysics_interface.h"
#include "te_effect_dispatch.h"
#include "reflect_recvtable.h"
module ks.client:hud;

import std;
import std.compat;
import ks.core.color;
import ks.core.dbg;
import ks.core.platform;
import ks.game.in_buttons;
import ks.platform;
import ks.tier1.convar;
import ks.tier1.fixed_pool;
import ks.tier1.iconvar;
import ks.tier1.createinterface;
import ks.tier1.keyvalues;
import ks.tier1.reflect_wirevar;
import ks.tier1.registry;
import ks.tier1.strtools;
import ks.tier1.vector_ops;
import ks.game.shareddefs;
import ks.game.gamemovement;
import ks.tier1.exprevaluator;
import ks.tier1.map_ops;
import ks.core.vprof;
import ks.tier1.bitbuf;
import ks.tier1.interfaces;
import ks.game.mapentities_shared;
import ks.core.types;
import ks.math.ssequaternion;
import ks.core.basetypes;
import ks.core.wchartypes;
import ks.math.compressed_vector;
import ks.math.vector;
import ks.tier1.intrusive_ptr;
import :achievements_and_stats_interface;
import :cstrike15.RocketUI.rkconsole;
import :cstrike15.cs_player_shared;
import :econ.econ_item_schema_minimal;
import :effects;
import :entity_kinds;
import :hud_kinds;
import :precache;
import :triggers;

// The classes of hud.cpp that a closed set lists (a partition, so the set can see them).

class CTEGaussExplosion : public CTEParticleSystem
{
	[[= ks::reflect::NetTable{ .name = "DT_TEGaussExplosion" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTEGaussExplosion, CTEParticleSystem );
	DECLARE_CLIENTCLASS();

				CTEGaussExplosion();
	~CTEGaussExplosion() noexcept;

public:
	void	PostDataUpdate_Impl( DataUpdateType_t updateType );
	bool	ShouldDraw() { return true; }

public:

	[[= ks::reflect::Net{} ]] int			m_nType;
	[[= ks::reflect::Net{} ]] Vector		m_vecDirection;
};
