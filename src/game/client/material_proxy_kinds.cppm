// SPDX-License-Identifier: MIT
// Copyright (c) 2026 oknyshuk

module;
#include "materialsystem/imaterialproxy.h"
module ks.client:material_proxy_kinds;

import std;
import ks.tier1.closed_set;
import :achievementmgr;
import :basetempentity;
import :clientshadowmgr;
import :clientsideeffects;
import :dummyproxy;
import :effects;
import :func;
import :game_system;
import :info;
import :particle;
import :precache_ents;
import :te_2;
import :team;
import :viewpostprocess;
import :voice;

// The closed set of client material proxies: the classes with a MaterialProxyName (imaterialproxydict.h).
// IMaterialProxy's operations dispatch over it (material_proxy_dispatch.cpp).
inline constexpr std::meta::info kMaterialProxies[] = {
	^^CAbsProxy,
	^^CAddProxy,
	^^CAnimateSpecificTexture,
	^^CAnimatedEntityTextureProxy,
	^^CAnimatedOffsetTextureProxy,
	^^CAnimatedTextureProxy,
	^^CBaseToggleTextureProxy,
	^^CBloomAddMaterialProxy,
	^^CBreakableSurfaceProxy,
	^^CCamoMaterialProxy,
	^^CClampProxy,
	^^CConVarMaterialProxy,
	^^CConveyorMaterialProxy,
	^^CCrossHairColorProxy,
	^^CCycleMaterialProxy,
	^^CDivideProxy,
	^^CDownsampleMaterialProxy,
	^^CDummyMaterialProxy,
	^^CEconInspectPreviewTimeProxy,
	^^CEmptyProxy,
	^^CEnginePostMaterialProxy,
	^^CEntityOriginAlyxMaterialProxy,
	^^CEntityOriginMaterialProxy,
	^^CEntityRandomProxy,
	^^CEntitySpeedProxy,
	^^CEp1IntroVortRefractMaterialProxy,
	^^CEqualsProxy,
	^^CExponentialProxy,
	^^CFracProxy,
	^^CGaussianNoiseProxy,
	^^CIntProxy,
	^^CIronSightAmountProxy,
	^^CLampBeamProxy,
	^^CLampHaloProxy,
	^^CLessOrEqualProxy,
	^^CLinearRampProxy,
	^^CLumCompareMaterialProxy,
	^^CLumCompareStencilMaterialProxy,
	^^CMaterialModifyAnimatedProxy,
	^^CMaterialModifyProxy,
	^^CMatrixRotateProxy,
	^^CModProxy,
	^^CMotionBlurMaterialProxy,
	^^CMultiplyProxy,
	^^CPlayerLogoProxy,
	^^CPlayerLogoProxyForModelWeaponPreviewPanel,
	^^CPlayerPositionProxy,
	^^CPlayerProximityProxy,
	^^CPlayerSpeedProxy,
	^^CPlayerTeamMatchProxy,
	^^CPlayerViewProxy,
	^^CProxyHealth,
	^^CProxyIsNPC,
	^^CPupilProxy,
	^^CRemapValClampedProxy,
	^^CShadowModelProxy,
	^^CShadowProxy,
	^^CSineProxy,
	^^CSmokeOriginMaterialProxy,
	^^CStatTrakDigitProxy,
	^^CStatTrakDigitProxyForModelWeaponPreviewPanel,
	^^CStatTrakIllumProxy,
	^^CStickerPeelProxy,
	^^CStickerSelectionProxy,
	^^CSubtractProxy,
	^^CTeamIdMaterialProxy,
	^^CTextureScrollMaterialProxy,
	^^CTextureTransformProxy,
	^^CTimeMaterialProxy,
	^^CUniformNoiseProxy,
	^^CWaterLODMaterialProxy,
	^^CWeaponLabelTextProxy,
	^^CWeaponLabelTextProxyForModelWeaponPreviewPanel,
	^^CWorldDimsProxy,
	^^CWrapMinMaxProxy,
	^^CXBlurMaterialProxy,
	^^CYBlurMaterialProxy,
	^^ParticleSphereProxy,
};

using ProxyKinds = ks::closed_set< ^^IMaterialProxy, kMaterialProxies >;
