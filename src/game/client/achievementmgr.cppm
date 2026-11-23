// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

module;
#include "edict.h"
#include "iachievementmgr.h"
#include "igameevents.h"
#include "matchmaking/imatchframework.h"
#include "studio.h"
#include "tier2/fileutils.h"
#include "usermessages_schema.h"
#include "cdll_client_int.h"
#include "filesystem.h"
#include "stringregistry.h"
#include "activitylist.h"
#include "iclientrenderable.h"
#include "materialsystem/imaterialproxy.h"
#include "imaterialproxydict.h"
#include "materialsystem/imaterial.h"
#include "bone_setup.h"
#include "ai_activity.h"
module ks.client:achievementmgr;

import std;
import ks.core.dbg;
import ks.core.platform;
import ks.core.threadtools;
import ks.core.types;
import ks.core.vprof;
import ks.game.cstrike15.cs_achievementdefs;
import ks.platform;
import ks.tier1.convar;
import ks.tier1.cvar;
import ks.tier1.iconvar;
import ks.tier1.icvar;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import ks.tier1.keyvalues;
import ks.tier1.reflect_wirevar;
import ks.tier1.registry;
import ks.tier1.strtools;
import ks.tier1.vector_ops;
import ks.game.shareddefs;
import ks.game.gamemovement;
import ks.game.mapentities_shared;
import ks.tier1.map_ops;
import ks.game.ai_activity;
import ks.game.entity_cast;
import ks.tier1.string_ops;
import ks.core.basetypes;
import ks.core.random;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.vector;
import ks.math.vmatrix;
import :achievements_and_stats_interface;
import :cstrike15.cs_player_shared;
import :effects;
import :precache;

// The classes of achievementmgr.cpp that a closed set lists (a partition, so the set can see them).

class [[= MaterialProxyName{ .name = "AnimatedEntityTexture" } ]] CAnimatedEntityTextureProxy : public CBaseAnimatedTextureProxy
{
public:
	CAnimatedEntityTextureProxy() {}
	~CAnimatedEntityTextureProxy() {}

	float GetAnimationStartTime( void* pBaseEntity );
	void AnimationWrapped( void* pC_BaseEntity );

};

class [[= MaterialProxyName{ .name = "AnimatedOffsetTexture" } ]] CAnimatedOffsetTextureProxy : public CBaseAnimatedTextureProxy
{
public:
	CAnimatedOffsetTextureProxy() : m_flFrameOffset( 0.0f ) {}

	~CAnimatedOffsetTextureProxy() {}

	float GetAnimationStartTime( void* pBaseEntity );
	void OnBind_Impl( void *pBaseEntity );

public:

	float	m_flFrameOffset;
};

class [[= MaterialProxyName{ .name = "AnimatedTexture" } ]] CAnimatedTextureProxy : public CBaseAnimatedTextureProxy
{
public:
	CAnimatedTextureProxy() {}
	~CAnimatedTextureProxy() {}
	float GetAnimationStartTime( void* pBaseEntity );
};

class [[= MaterialProxyName{ .name = "AnimateSpecificTexture" } ]] CAnimateSpecificTexture : public CBaseAnimatedTextureProxy
{
public:
	std::string m_OnlyAnimateOnTexture;
public:
	float GetAnimationStartTime( void* pBaseEntity ) { return 0; }
	bool Init_Impl( IMaterial *pMaterial, KeyValues *pKeyValues );
	void OnBind_Impl( void *pC_BaseEntity );
};
