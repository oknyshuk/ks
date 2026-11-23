// SPDX-License-Identifier: MIT
// Copyright (c) 2026 oknyshuk

module ks.client:tempent_kinds;

import std;
import ks.tier1.closed_set;
import :cstrike15.cs_player_ents;
import :cstrike15.fx;
import :effects;
import :func;
import :hud;
import :te;
import :te_2;

// The closed set of client temp entity classes (one singleton each, made by the IMPLEMENT_*_CLIENTCLASS_EVENT
// macros, which give it its kind). CBaseTempEntity's former virtual methods dispatch over it.
inline constexpr std::meta::info kClientTempEnts[] = {
	^^CTEArmorRicochet,
	^^CTEBeamEntPoint,
	^^CTEBeamEnts,
	^^CTEBeamFollow,
	^^CTEBeamLaser,
	^^CTEBeamPoints,
	^^CTEBeamRing,
	^^CTEBeamRingPoint,
	^^CTEBeamSpline,
	^^CTEBloodSprite,
	^^CTEBloodStream,
	^^CTEBreakModel,
	^^CTEBSPDecal,
	^^CTEBubbles,
	^^CTEBubbleTrail,
	^^CTEClientProjectile,
	^^CTEDecal,
	^^CTEDust,
	^^CTEDynamicLight,
	^^CTEEffectDispatch,
	^^CTEEnergySplash,
	^^CTEExplosion,
	^^CTEFireBullets,
	^^CTEFizz,
	^^CTEFootprintDecal,
	^^CTEGaussExplosion,
	^^CTEGlowSprite,
	^^CTEImpact,
	^^CTEKillPlayerAttachments,
	^^CTELargeFunnel,
	^^CTEMetalSparks,
	^^CTEMuzzleFlash,
	^^CTEPhysicsProp,
	^^CTEPlantBomb,
	^^CTEPlayerAnimEvent,
	^^CTEPlayerDecal,
	^^CTEProjectedDecal,
	^^CTERadioIcon,
	^^CTEShatterSurface,
	^^CTEShowLine,
	^^CTESmoke,
	^^CTESparks,
	^^CTESprite,
	^^CTESpriteSpray,
	^^CTEWorldDecal,
};

using TempEntKinds = ks::closed_set< ^^CBaseTempEntity, kClientTempEnts >;
