// SPDX-License-Identifier: MIT
// Copyright (c) 2026 oknyshuk

module ks.server:nav_obstacle_kinds;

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
import :nav_ents;
import :phys_objects;
import :physics;
import :props;
import :shared_defs;

// The entities that can obstruct nav areas (INavAvoidanceObstacle is a non-primary base of each):
// the constructor of each sets m_obstacleKind, and the INavAvoidanceObstacle methods run the
// M_Impl of the obstacle's class.
inline constexpr std::meta::info kNavObstacles[] = {
	^^CPhysicsProp,
	^^CFuncNavObstruction,
};

using NavObstacleKinds = ks::closed_set< ^^INavAvoidanceObstacle, kNavObstacles >;
