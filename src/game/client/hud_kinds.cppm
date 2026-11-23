// SPDX-License-Identifier: MIT
// Copyright (c) 2026 oknyshuk

module ks.client:hud_kinds;

import std;
import ks.tier1.closed_set;
import :clientmode;
import :cstrike15.RocketUI.rkconsole;
import :cstrike15.hud;
import :hud_core;

// The HUD elements DECLARE_HUDELEMENT creates; the classes between them and CHudElement
// (CBaseHudChat, RkHudDocument, ...) are found from these.
inline constexpr std::meta::info kHudElements[] = {
	^^CHudChat,
	^^CHudMenu,
	^^CHudWeaponSelection,
	^^RkHudBuyMenu,
	^^RkHudChat,
	^^RkHudCrosshair,
	^^RkHudInfoBar,
	^^RkHudKillfeed,
	^^RkHudRadar,
	^^RkHudRoundTimer,
	^^RkHudScope,
	^^RkHudScoreboard,
};

using HudKinds = ks::closed_set< ^^CHudElement, kHudElements >;
