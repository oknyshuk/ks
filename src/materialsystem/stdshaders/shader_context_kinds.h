// SPDX-License-Identifier: MIT
// Copyright (c) 2026 oknyshuk

#pragma once

// The closed set of per-material context types. Each context's constructor (in its helper .cpp)
// passes its kind_of to CBasePerMaterialContextData; DestroyShaderContextData (shader_dispatch.cpp)
// deletes a context as its own type.

#include "shader_contexts.h"
import std;
import ks.tier1.closed_set;

inline constexpr std::meta::info kShaderContexts[] = {
	^^CCustomWeapon_DX9_Context,
	^^CLightmapped_4WayBlend_DX9_Context,
	^^CLightmappedGeneric_DX9_Context,
	^^CPhong_DX9_Context,
	^^CSolidEnergy_DX9_Context,
	^^CVertexLitGeneric_DX9_Context,
	^^CWeaponDecal_DX9_Context,
};

using ShaderContextKinds = ks::closed_set< ^^CBasePerMaterialContextData, kShaderContexts >;
static_assert( ShaderContextKinds::kind_of< CBasePerMaterialContextData > == 0, "CBasePerMaterialContextData's default kind" );
