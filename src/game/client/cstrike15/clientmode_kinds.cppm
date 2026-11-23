// SPDX-License-Identifier: MIT
// Copyright (c) 2026 oknyshuk

module ks.client:clientmode_kinds;

import std;
import ks.tier1.closed_set;
import :clientmode;
import :cstrike15.hud;

// The client modes; ClientModeShared's and ClientModeCSNormal's former virtuals dispatch over these.
inline constexpr std::meta::info kClientModes[] = {
	^^ClientModeCSNormal,
	^^ClientModeCSFullscreen,
};

using ClientModeKinds = ks::closed_set< ^^ClientModeShared, kClientModes >;
