// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2008 Valve Corporation

module;
#include <stdarg.h>
#include "engine/ivmodelinfo.h"
#include "client_class.h"
#include "declare_class.h"
#include "edict.h"
#include "vphysics_interface.h"
#include "../reflect_recvtable.h"
#include "networkvar.h"
#include "reflect_annotations.h"
#include "cdll_int.h"
#include "engine/IEngineSound.h"
#include "localize/ilocalize.h"
#include "usermessages_schema.h"
#include "../hud_element_helper.h"
#include "gametypes.h"
module ks.client:cstrike15.cs_gamestats;

import std;
import ks.tier1.closed_set;
import std.compat;
import ks.platform;
import ks.tier1.reflect_wirevar;
import ks.game.gamemovement;
import ks.core.basetypes;
import ks.core.platform;
import ks.core.wchartypes;
import ks.tier1.strtools;
import ks.game.shareddefs;
import ks.core.random;
import ks.game.iplayeranimstate;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.vector;
import ks.tier1.convar;
import ks.tier1.cvar;
import ks.tier1.icvar;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import ks.tier1.registry;
import ks.tier1.vector_ops;
import ks.game.mapentities_shared;
import ks.core.color;
import ks.tier1.playerid;
import ks.core.dbg;
import :achievements_and_stats_interface;
import :cstrike15.cs_player_shared;
import :cstrike15.player;
import :econ.econ_item_schema_minimal;
import :entity_core;
import :hud_kinds;
import :precache;

// The entity classes of cs_gamestats.cpp (a partition, so the closed set of entity kinds can see them).

class CLowViolenceHostageDeathModel : public CBaseAnimating
{
	[[no_unique_address]] ks::kind_stamp< CLowViolenceHostageDeathModel > m_kindStamp{ this };
public:
	DECLARE_CLASS( CLowViolenceHostageDeathModel, CBaseAnimating );
	
	CLowViolenceHostageDeathModel();
	~CLowViolenceHostageDeathModel() noexcept;

	bool SetupLowViolenceModel( CCHostage *pHostage );

	// fading out
	void ClientThink_Impl( void );

private:

	void Interp_Copy( VarMapping_t *pDest, CBaseEntity *pSourceEntity, VarMapping_t *pSrc );

	float m_flFadeOutStart;
};
