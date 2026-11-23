// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2011 Valve Corporation
// Copyright (c) Valve Corporation

module;
#include "eiface.h"
#include "networkvar.h"
#include "reflect_annotations.h"
#include "server_class.h"
#include "../predictable_entity.h"
#include "bspfile.h"
#include "const.h"
#include "edict.h"
#include "engine/IEngineTrace.h"
#include "igameevents.h"
#include "usermessages_schema.h"
#include "cs_gamerules.h"
#include "declare_class.h"
#include "reflect.h"
#include "csgo_limits.h"
#include "responserules/response_types.h"
#include "studio.h"
#include "vphysics_interface.h"
#include "../ai_criteria.h"
#include "coordsize.h"
#include "string_t.h"
#include "datamap.h"
#include "csgo_playeranimstate.h"
// headers the original (pre-split) context of these declarations included
#include <stddef.h>
#include "animation.h"
#include "bone_setup.h"
#include "vscript/ivscript.h"
#include "baseentity.h"
#include "vscript_game.h"
#include "gamestringpool.h"
#include "vphysics/constraints.h"
#include "props_shared.h"
#include "bone_accessor.h"
#include "vcollide_parse.h"
#include "materialsystem/imaterial.h"

module ks.server:cstrike15.nav;

import ks.math.compressed_vector;
import ks.math.vector;
import ks.platform;
import ks.tier1.reflect_wirevar;
import ks.game.shareddefs;
import std;
import std.compat;
import ks.core.basetypes;
import ks.tier1.createinterface;
import ks.core.wchartypes;
import ks.core.platform;
import ks.core.types;
import ks.game.cstrike15.cstrike15_gcconstants;
import ks.tier1.convar;
import ks.tier1.keyvalues;
import ks.tier1.playerid;
import ks.tier1.strtools;
import ks.game.igamemovement;
import ks.core.threadtools;
import ks.game.cstrike15.cs_player_rank_shared;
import ks.game.iplayeranimstate;
import ks.tier1.icvar;
import ks.tier1.map_ops;
import ks.game.ai_activity;
import :entity;
import :entity_list;
import :nav;

using namespace ::ks::reflect;

























// Purpose: Player for HL1.

// the SENDPROP_*_PRIORITY constants the Net annotations below name


inline constexpr auto MENU_MSG_TEXTCHUNK_SIZE = 50;

inline constexpr const char *CS_FORCE_TEAM_THINK_CONTEXT = "CSForceTeamThink";

extern ConVar bot_mimic;
