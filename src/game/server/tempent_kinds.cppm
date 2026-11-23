// SPDX-License-Identifier: MIT
// Copyright (c) 2026 oknyshuk

module ks.server:tempent_kinds;

import std;
import ks.tier1.closed_set;
import :animating;
import :breakable;
import :brush;
import :combat_character;
import :cstrike15.cs_player_ents;
import :cstrike15.point_ents;
import :effects;
import :entity_handle;
import :entity_io;
import :env;
import :flex;
import :func_ents;
import :game_system;
import :gamerules;
import :logic;
import :nav;
import :physics;
import :player;
import :shared_defs;
import :te_ents;
import :tempent;

// The closed set of the server's temp entity classes (one global instance each). Their constructors set
// CBaseTempEntity::m_kind = TempEntKinds::kind_of< T >; TestDispatch / PrecacheDispatch visit it.
inline constexpr std::meta::info kTempEnts[] = {
	^^CTEDust,
	^^CTEMetalSparks,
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
	^^CTEDynamicLight,
	^^CTEEffectDispatch,
	^^CTEEnergySplash,
	^^CTEExplosion,
	^^CTEFizz,
	^^CTEFootprintDecal,
	^^CTEShatterSurface,
	^^CTEGlowSprite,
	^^CTEImpact,
	^^CTEKillPlayerAttachments,
	^^CTELargeFunnel,
	^^CTEMuzzleFlash,
	^^CTEPhysicsProp,
	^^CTEPlayerDecal,
	^^CTEProjectedDecal,
	^^CTEShowLine,
	^^CTESmoke,
	^^CTESparks,
	^^CTESprite,
	^^CTESpriteSpray,
	^^CTEWorldDecal,
	^^CTERadioIcon,
	^^CTEFireBullets,
	^^CTEPlantBomb,
	^^CTEPlayerAnimEvent,
};

using TempEntKinds = ks::closed_set< ^^CBaseTempEntity, kTempEnts >;
