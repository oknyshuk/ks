// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

module;
#include "bone_setup.h"
#include "client_class.h"
#include "edict.h"
#include "reflect_predmap.h"
#include "reflect_recvtable.h"
#include "declare_class.h"
#include "reflect_annotations.h"
#include "predictable_entity.h"
#include "game/client/iclientrendertargets.h"
#include "materialsystem/imaterialsystem.h"
#include "materialsystem/itexture.h"
#include "networkvar.h"
#include "vphysics_interface.h"
module ks.client:baseanimatingoverlay;

import std;
import std.compat;
import ks.core.basetypes;
import ks.core.dbg;
import ks.core.numeric;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.ssemath;
import ks.math.vector;
import ks.platform;
import ks.tier1.convar;
import ks.tier1.interpolatedvar;
import ks.tier1.lerp_functions;
import ks.tier1.rangecheckedvar;
import ks.tier1.reflect_wirevar;
import ks.game.ai_activity;
import ks.game.shareddefs;
import ks.game.mapentities_shared;
import ks.core.cmdline;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import ks.tier1.registry;
import ks.game.gamemovement;
import ks.core.random;
import ks.math.vector2d;
import :achievements_and_stats_interface;
import :core_types;
import :cstrike15.cs_player_shared;
import :econ.econ_item_schema_minimal;
import :entity_core;
import :entity_kinds;
import :entity_list;
import :game_system;
import :precache;
import :shared_defs;

// The classes of baseanimatingoverlay.cpp that a closed set lists (a partition, so the set can see them).

enum VisCacheResult_t
{
	VISCACHE_UNKNOWN = 0,
	VISCACHE_IS_VISIBLE,
	VISCACHE_IS_NOT_VISIBLE,
};

class CCombatCharVisCache : public CAutoGameSystemPerFrame
{
public:
	CCombatCharVisCache();

public:
	void FrameUpdatePreEntityThink();
	void LevelShutdownPreEntity_Impl();

private:
	struct VisCacheKey_t
	{
		CHandle< CBaseCombatCharacter >	m_hEntity1;
		CHandle< CBaseCombatCharacter >	m_hEntity2;
	};

	struct CVisCacheKeyLess
	{
		bool operator()( const VisCacheKey_t &lhs, const VisCacheKey_t &rhs ) const
		{
			return ( std::memcmp( &lhs, &rhs, sizeof( VisCacheKey_t ) ) < 0 );
		}
	};

	struct VisCacheEntry_t
	{
		float							m_flTime;
		bool							m_bEntity1CanSeeEntity2;
		bool							m_bEntity2CanSeeEntity1;
	};

	using VisCacheMap_t = std::map< VisCacheKey_t, VisCacheEntry_t, CVisCacheKeyLess >;

public:
	// An entry, and whether the caller's pair is stored the other way round.
	struct VisCacheRef_t
	{
		VisCacheMap_t::iterator	m_it;
		bool					m_bValid;
		bool					m_bReverse;
	};

	VisCacheRef_t LookupVisibility( const CBaseCombatCharacter *pChar1, CBaseCombatCharacter *pChar2 );
	VisCacheResult_t HasVisibility( const VisCacheRef_t &ref ) const;
	void RegisterVisibility( const VisCacheRef_t &ref, bool bChar1SeesChar2, bool bChar2SeesChar1 );

private:
	VisCacheMap_t m_VisCache;

	mutable int m_nTestCount;
	mutable int m_nHitCount;
};

class CTraceFilterNoCombatCharacters : public CTraceFilterSimple
{
public:
	CTraceFilterNoCombatCharacters( const IHandleEntity *passentity = nullptr, int collisionGroup = COLLISION_GROUP_NONE );

	bool ShouldHitEntity( IHandleEntity *pHandleEntity, int contentsMask )
	{
		if ( CTraceFilterSimple::ShouldHitEntity( pHandleEntity, contentsMask ) )
		{
			CBaseEntity *pEntity = EntityFromEntityHandle( pHandleEntity );
			if ( !pEntity )
				return false;

			if ( pEntity->MyCombatCharacterPointer() || pEntity->MyCombatWeaponPointer() )
				return false;

			// Honor BlockLOS - this lets us see through partially-broken doors, etc
			if ( !pEntity->BlocksLOS() )
				return false;

			return true;
		}

		return false;
	}
};
