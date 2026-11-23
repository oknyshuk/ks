// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

module;
#include "coordsize.h"
#include "eiface.h"
#include "networkvar.h"
#include "shake.h"
#include "vcollide_parse.h"
#include "vphysics/collision_set.h"
#include "vphysics/constraints.h"
#include "vphysics/friction.h"
#include "vphysics/object_hash.h"
#include "vphysics/performance.h"
#include "vphysics/vehicles.h"
#include "vphysics2_interface_flags.h"
#include "shareddefs.h"
#include "iservernetworkable.h"
#include "string_t.h"
#include "bone_setup.h"
#include "reflect.h"
#include "responserules/response_types.h"
#include "server_class.h"
#include "baseentity.h"
#include "reflect_datamap.h"
#include "reflect_sendtable.h"
#include "util.h"
#include "collisionutils.h"
#include "studio.h"
#include "vphysics_interface.h"
#include "declare_class.h"
#include "reflect_annotations.h"
#include "bspflags.h"
#include "edict.h"
#include "vphysics/player_controller.h"
#include "engine/IEngineTrace.h"
#include "engine/thinktracecounter.h"
module ks.server:physics_ents;

import std;
import ks.tier1.closed_set;
import std.compat;
import ks.core.basetypes;
import ks.core.dbg;
import ks.core.platform;
import ks.core.scratcharena;
import ks.core.threadtools;
import ks.core.vprof;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.ssemath;
import ks.math.transform;
import ks.math.vector;
import ks.platform;
import ks.tier1.convar;
import ks.tier1.fmtstr;
import ks.tier1.functors;
import ks.tier1.iconvar;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import ks.tier1.reflect_wirevar;
import ks.tier1.registry;
import ks.tier1.strtools;
import ks.tier1.vector_ops;
import ks.vstdlib.callqueue;
import ks.vstdlib.jobthread;
import ks.game.shareddefs;
import ks.game.gamemovement;
import ks.game.mapentities_shared;
import ks.math.vmatrix;
import ks.math.pfns;
import ks.game.vphysicsupdateai;
import :animating;
import :breakable;
import :brush;
import :combat_character;
import :cstrike15.bot.bot;
import :cstrike15.gamerules;
import :cstrike15.nav;
import :cstrike15.player;
import :cstrike15.stats;
import :cstrike15.weapons;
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

// The entity classes of physics.cpp (their members are defined there), visible to :entity_kinds.

class CPhysicsEntitySolver : public CLogicalEntity//, public IMotionEvent
{
	[[no_unique_address]] ks::kind_stamp< CPhysicsEntitySolver > m_kindStamp{ this };
public:
	~CPhysicsEntitySolver();
private:
	DECLARE_CLASS( CPhysicsEntitySolver, CLogicalEntity );
public:
	void Init( CBaseEntity *pMovingEntity, CBaseEntity *pPhysicsBlocker, float separationTime );
	static CPhysicsEntitySolver *Create( CBaseEntity *pMovingEntity, CBaseEntity *pPhysicsBlocker, float separationTime );

	// CBaseEntity
	void Spawn_Impl();
	void UpdateOnRemove_Impl();
	void Think_Impl();

	// IMotionEvent
	//virtual simresult_e	Simulate( IPhysicsMotionController *pController, IPhysicsObject *pObject, float deltaTime, Vector &linear, AngularImpulse &angular );

private:
	// locals
	void ResetCancelTime();
	void BecomePenetrationSolver();
	//bool IsIntersecting();
	//bool IsTouching();

	EHANDLE						m_hMovingEntity;
	EHANDLE						m_hPhysicsBlocker;
	//IPhysicsMotionController	*m_pController;
	float						m_separationDuration;
	float						m_cancelTime;
	int							m_savedCollisionGroup;
};

class CPhysicsHook : public CBaseGameSystemPerFrame
{
public:
	CPhysicsHook();
private:
public:
	~CPhysicsHook();
private:
public:
	const char *Name_Impl() { return "CPhysicsHook"; }

	bool Init_Impl();
	void LevelInitPreEntity_Impl();
	void LevelInitPostEntity_Impl();
	void LevelShutdownPreEntity_Impl();
	void LevelShutdownPostEntity_Impl();
	void FrameUpdatePostEntityThink_Impl();
	void PreClientUpdate_Impl();


	bool ShouldSimulate()
	{
		return (physenv && !m_bPaused) ? true : false;
	}

	physicssound::soundlist_t m_impactSounds;
	std::vector< physicssound::breaksound_t > m_breakSounds;

	std::vector< masscenteroverride_t >	m_massCenterOverrides;

	float		m_impactSoundTime;
	bool		m_bPaused;
	bool		m_isFinalTick;
};

class CTraceFilterPushFinal : public CTraceFilterSimple
{
public:
	~CTraceFilterPushFinal();
private:
	DECLARE_CLASS( CTraceFilterPushFinal, CTraceFilterSimple );

	CBaseEntity *m_pOrigEntity;
	bool m_bIgnoreTeammates;

public:
	CTraceFilterPushFinal( CBaseEntity *pEntity, int nCollisionGroup, bool bIgnoreTeammates );

	bool ShouldHitEntity( IHandleEntity *pHandleEntity, int contentsMask )
	{
		CBaseEntity *pTestEntity = static_cast<CBaseEntity*>(pHandleEntity);

		if ( m_bIgnoreTeammates )
		{
			contract_assert( pTestEntity && m_pOrigEntity );
			if ( pTestEntity->IsPlayer() && pTestEntity->GetTeamNumber() == m_pOrigEntity->GetTeamNumber() ) 
				return false;
		}

		// UNDONE: This should really filter to just the pushing entities
		if ( pTestEntity->GetMoveType() == MOVETYPE_VPHYSICS && 
			pTestEntity->VPhysicsGetObject() && pTestEntity->VPhysicsGetObject()->IsMoveable() )
			return false;

		return BaseClass::ShouldHitEntity( pHandleEntity, contentsMask );
	}

};
