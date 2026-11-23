// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

module;
#include <stddef.h>
#include "bsptreedata.h"
#include "collisionutils.h"
#include "edict.h"
#include "ivrenderview.h"
#include "iclientalphaproperty.h"
#include "materialsystem/imaterialproxy.h"
#include "materialsystem/imaterialvar.h"
#include "materialsystem/imesh.h"
#include "model_types.h"
#include "toolframework/itoolentity.h"
#include "view_shared.h"
#include "cdll_client_int.h"
#include "cliententitylist.h"
#include "imaterialproxydict.h"
module ks.client:clientshadowmgr;

import std;
import std.compat;
import ks.core.basetypes;
import ks.core.cmdline;
import ks.core.dbg;
import ks.core.scratcharena;
import ks.core.types;
import ks.core.vprof;
import ks.game.entity_cast;
import ks.math.aabb;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.ssemath;
import ks.math.transform;
import ks.math.vector;
import ks.math.vector2d;
import ks.math.vmatrix;
import ks.platform;
import ks.tier1.convar;
import ks.tier1.iconvar;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import ks.tier1.keyvalues;
import ks.tier1.reflect_wirevar;
import ks.tier1.registry;
import ks.tier1.slot_pool;
import ks.tier1.small_vector;
import ks.tier1.strtools;
import ks.tier1.vector_ops;
import ks.game.shareddefs;
import ks.game.gamemovement;
import ks.game.mapentities_shared;
import :achievements_and_stats_interface;
import :precache;

// The classes of clientshadowmgr.cpp that a closed set lists (a partition, so the set can see them).

class [[= MaterialProxyName{ .name = "Shadow" } ]] CShadowProxy : public IMaterialProxy
{
public:
	CShadowProxy();
	~CShadowProxy() noexcept;
	bool Init_Impl( IMaterial *pMaterial, KeyValues *pKeyValues );
	void OnBind_Impl( void *pProxyData );
	IMaterial *GetMaterial_Impl();

public:
	IMaterialVar* m_BaseTextureVar;
	IMaterialVar* m_MaxFalloffAmountVar;
};

class [[= MaterialProxyName{ .name = "ShadowModel" } ]] CShadowModelProxy : public IMaterialProxy
{
public:
	CShadowModelProxy();
	~CShadowModelProxy() noexcept;
	bool Init_Impl( IMaterial *pMaterial, KeyValues *pKeyValues );
	void OnBind_Impl( void *pProxyData );
	IMaterial *GetMaterial_Impl();

public:
	IMaterialVar* m_BaseTextureVar;
	IMaterialVar* m_BaseTextureOffsetVar;
	IMaterialVar* m_BaseTextureScaleVar;
	IMaterialVar* m_BaseTextureMatrixVar;
	IMaterialVar* m_FalloffOffsetVar;
	IMaterialVar* m_FalloffDistanceVar;
	IMaterialVar* m_FalloffAmountVar;
};
