// SPDX-License-Identifier: MIT
// Copyright (c) 2026 oknyshuk

module ks.server:pushaway_kinds;

import std;
import ks.tier1.closed_set;
import :animating;
import :brush;
import :effects;
import :entity_core;
import :entity_list;
import :flex;
import :game_system;
import :gamerules;
import :nav;
import :phys_objects;
import :physics;
import :props;
import :shared_defs;

// The push-away enumerators (passed around as CPushAwayEnumerator *): the constructor of each sets
// CPushAwayEnumerator::m_kind, and EnumElement runs the EnumElement_Impl of the enumerator's class.
inline constexpr std::meta::info kPushAwayEnumerators[] = {
	^^CPushAwayEnumerator,
	^^CBotBreakableEnumerator,
	^^CBotDoorEnumerator,
};

using PushAwayKinds = ks::closed_set< ^^CPushAwayEnumerator, kPushAwayEnumerators >;
