// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

module;
#include <wchar.h>
#include "collisionutils.h"
#include "eiface.h"
#include "engine/IEngineTrace.h"
#include "inetchannel.h"
#include "irecipientfilter.h"
#include "networkvar.h"
#include "shake.h"
#include "studio.h"
#include "usermessages_schema.h"
#include "worldsize.h"
#include "shareddefs.h"
#include "declare_class.h"
#include "dt_send.h"
#include "mathlib/IceKey.H"
#include "model_types.h"
#include "vphysics/object_hash.h"
#include "reflect_sendtable.h"
#include "reflect_annotations.h"
module ks.server:util_ents;

import std;
import std.compat;
import ks.core.basetypes;
import ks.core.color;
import ks.core.dbg;
import ks.core.platform;
import ks.core.tslist;
import ks.core.types;
import ks.core.vprof;
import ks.core.wchartypes;
import ks.game.entity_cast;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.ssemath;
import ks.math.transform;
import ks.math.vector;
import ks.math.vector2d;
import ks.math.vmatrix;
import ks.platform;
import ks.tier1.convar;
import ks.tier1.cvar;
import ks.tier1.exprevaluator;
import ks.tier1.iconvar;
import ks.tier1.icvar;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import ks.tier1.intern_pool;
import ks.tier1.keyvalues;
import ks.tier1.map_ops;
import ks.tier1.playerid;
import ks.tier1.reflect_wirevar;
import ks.tier1.registry;
import ks.tier1.strtools;
import ks.tier1.vector_ops;
import ks.game.shareddefs;
import ks.game.gamemovement;
import ks.game.mapentities_shared;
import ks.core.cmdline;
import ks.core.random;
import ks.core.scratcharena;
import ks.math.vplane;
import ks.tier1.checksum_crc;
import ks.math.ssequaternion;
import :animating;
import :breakable;
import :brush;
import :combat_character;
import :cstrike15.bot.bot;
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

// The classes of util.cpp (their members are defined there), visible to the kind sets.

class CPrecacheOtherList : public CAutoGameSystem
{
public:
	~CPrecacheOtherList();
private:
public:
	CPrecacheOtherList( char const *name );
	void LevelInitPreEntity_Impl();
	void LevelShutdownPostEntity_Impl();

	bool AddOrMarkPrecached( const char *pClassname );

private:
	ks::intern_pool		m_list;
};

class CCheckClient : public CAutoGameSystem
{
public:
	~CCheckClient();
private:
public:
	CCheckClient( char const *name );

	void LevelInitPreEntity_Impl()
	{
		m_checkCluster = -1;
		m_lastcheck = 1;
		m_lastchecktime = -1;
		m_bClientPVSIsExpanded = false;
	}

	byte	m_checkPVS[MAX_MAP_LEAFS/8];
	byte	m_checkVisibilityPVS[MAX_MAP_LEAFS/8];
	int		m_checkCluster;
	int		m_lastcheck;
	float	m_lastchecktime;
	bool	m_bClientPVSIsExpanded;
};

class CTraceFilterEntity : public CTraceFilterSimple
{
public:
	~CTraceFilterEntity();
private:
	DECLARE_CLASS( CTraceFilterEntity, CTraceFilterSimple );

public:
	CTraceFilterEntity( CBaseEntity *pEntity, int nCollisionGroup );

	bool ShouldHitEntity( IHandleEntity *pHandleEntity, int contentsMask )
	{
		CBaseEntity *pEntity = EntityFromEntityHandle( pHandleEntity );
		if ( !pEntity )
			return false;

		// Check parents against each other
		// NOTE: Don't let siblings/parents collide.
		if ( UTIL_EntityHasMatchingRootParent( m_pRootParent, pEntity ) )
			return false;

		if ( m_checkHash )
		{
			if ( g_EntityCollisionHash->IsObjectPairInHash( m_pEntity, pEntity ) )
				return false;
		}

		

		return BaseClass::ShouldHitEntity( pHandleEntity, contentsMask );
	}

private:

	CBaseEntity *m_pRootParent;
	CBaseEntity *m_pEntity;
	bool		m_checkHash;
};

class CTraceFilterEntityIgnoreOther : public CTraceFilterEntity
{
public:
	~CTraceFilterEntityIgnoreOther();
private:
	DECLARE_CLASS( CTraceFilterEntityIgnoreOther, CTraceFilterEntity );
public:
	CTraceFilterEntityIgnoreOther( CBaseEntity *pEntity, const IHandleEntity *pIgnore, int nCollisionGroup );

	bool ShouldHitEntity( IHandleEntity *pHandleEntity, int contentsMask )
	{
		if ( pHandleEntity == m_pIgnoreOther )
			return false;

		return BaseClass::ShouldHitEntity( pHandleEntity, contentsMask );
	}

private:
	const IHandleEntity *m_pIgnoreOther;
};
