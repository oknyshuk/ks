// SPDX-License-Identifier: MIT
// Copyright (c) 2026 oknyshuk

module ks.server:improv_kinds;

import std;
import ks.tier1.closed_set;
import :cstrike15.Effects.chicken;
import :cstrike15.bot.bot;
import :cstrike15.hostage.cs_simple_hostage;
import :entity_core;

// The improvs (CImprovLocomotor is a non-primary base of each): the constructor of each sets
// m_improvKind, and the CImprovLocomotor methods run the M_Impl of the improv's class.
inline constexpr std::meta::info kImprovs[] = {
	^^CHostage,
	^^CChicken,
};

using ImprovKinds = ks::closed_set< ^^CImprovLocomotor, kImprovs >;
