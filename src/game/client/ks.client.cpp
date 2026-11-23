// SPDX-License-Identifier: MIT
// Copyright (c) 2026 oknyshuk

module;
#include "game_entry.h"
module ks.client;
import ks.platform;
import ks.tier1.convar;
import ks.tier1.createinterface;
import ks.tier1.registry;
import :animating;
import :brush;
import :clientmode;
import :combat_character;
import :core_types;
import :cstrike15.gamerules;
import :cstrike15.hud;
import :cstrike15.player;
import :cstrike15.stats;
import :cstrike15.weapons;
import :effects;
import :entity;
import :entity_core;
import :entity_handle;
import :entity_list;
import :env_lighting;
import :flex;
import :game_system;
import :gamerules;
import :hud_core;
import :particles;
import :player;
import :props;
import :reflect_fields;
import :render;
import :shared_defs;
import :vscript_glue;
import :weapon_info;

namespace
{
	// Constant-initialized, so the statics of every unit can register with it.
	constinit ks::registry s_registry;
}

ks::registry &side_registry() { return s_registry; }

extern "C++" {
namespace ks::client { bool linked() { return true; } }
}
