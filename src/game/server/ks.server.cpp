// SPDX-License-Identifier: MIT
// Copyright (c) 2026 oknyshuk

module ks.server;
import ks.platform;
import ks.tier1.convar;
import ks.tier1.createinterface;
import ks.tier1.registry;
import :shared_defs;
import :reflect_fields;
import :entity_io;
import :entity;
import :gamerules;

namespace
{
	// Constant-initialized, so the statics of every unit can register with it.
	constinit ks::registry s_registry;
}

ks::registry &side_registry() { return s_registry; }

