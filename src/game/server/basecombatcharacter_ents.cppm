// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

module;
#include "eiface.h"
#include "igameevents.h"
#include "networkvar.h"
#include "reflect.h"
#include "server_class.h"
#include "studio.h"
#include "vphysics_interface.h"
#include "ai_activity.h"
#include "basecombatweapon_shared.h"
#include "reflect_datamap.h"
#include "reflect_sendtable.h"
#include "engine/IEngineTrace.h"
#include "iservernetworkable.h"
#include "reflect_annotations.h"
#include "string_t.h"
#include "predictable_entity.h"
module ks.server:basecombatcharacter_ents;

import std;
import std.compat;
import ks.core.basetypes;
import ks.core.dbg;
import ks.core.threadtools;
import ks.core.vprof;
import ks.game.rumble_shared;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.ssemath;
import ks.math.transform;
import ks.math.vector;
import ks.math.vector2d;
import ks.math.vmatrix;
import ks.platform;
import ks.tier1.convar;
import ks.tier1.exprevaluator;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import ks.tier1.reflect_wirevar;
import ks.tier1.registry;
import ks.tier1.strtools;
import ks.tier1.vector_ops;
import ks.game.ai_activity;
import ks.game.shareddefs;
import ks.game.gamemovement;
import ks.game.mapentities_shared;
import ks.core.types;
import ks.core.wchartypes;
import ks.core.random;
import :animating;
import :breakable;
import :brush;
import :combat_character;
import :core_types;
import :cstrike15.bot.bot;
import :econ.econ_item_schema_minimal;
import :effects;
import :entity;
import :entity_core;
import :entity_handle;
import :entity_io;
import :entity_list;
import :env;
import :flex;
import :functors;
import :game_system;
import :gamerules;
import :logic;
import :nav;
import :phys_objects;
import :physics;
import :player;
import :props;
import :reflect_fields;
import :shared_defs;
import :sharedvar;
import :sound;
import :tempent;
import :triggers;
import :vscript_glue;
import :weapon_info;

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
private:
public:
	~CCombatCharVisCache();
private:
public:
	void FrameUpdatePreEntityThink_Impl();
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
	~CTraceFilterNoCombatCharacters();
private:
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
