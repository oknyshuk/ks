// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

module;
#include <stdarg.h>
#include "bone_accessor.h"
#include "bone_setup.h"
#include "client_class.h"
#include "declare_class.h"
#include "dlight.h"
#include "icliententity.h"
#include "materialsystem/custommaterialowner.h"
#include "mathlib/softbody.h"
#include "model_types.h"
#include "mouthinfo.h"
#include "posedebugger.h"
#include "reflect_annotations.h"
#include "shaderapi/ishaderapi.h"
#include "soundinfo.h"
#include "tools/bonelist.h"
#include "utils/common/scriplib.h"
#include "vphysics/constraints.h"
#include "vscript/ivscript.h"
#include "client_thinklist.h"
#include "predictable_entity.h"
#include "reflect_predmap.h"
#include "reflect_recvtable.h"
#include "vscript_game.h"
#include "networkvar.h"
#include "vphysics_interface.h"
module ks.client:baseanimating;

import std;
import ks.tier1.closed_set;
import std.compat;
import ks.core.basetypes;
import ks.core.dbg;
import ks.core.numeric;
import ks.core.platform;
import ks.core.scratcharena;
import ks.core.threadtools;
import ks.core.types;
import ks.core.vprof;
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
import ks.tier1.interpolatedvar;
import ks.tier1.keyvalues;
import ks.tier1.reflect_wirevar;
import ks.tier1.registry;
import ks.tier1.strtools;
import ks.tier1.tracked_ref;
import ks.tier1.vector_ops;
import ks.vstdlib.jobthread;
import ks.game.ai_activity;
import ks.game.shareddefs;
import ks.game.gamemovement;
import ks.game.mapentities_shared;
import ks.tier1.rangecheckedvar;
import :achievements_and_stats_interface;
import :entity_core;
import :entity_list;
import :entitydatainstantiator;
import :game_system;
import :precache;
import :shared_defs;

// The entity classes of baseanimating.cpp (a partition, so the closed set of entity kinds can see them).

class CBoneFollower : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CBoneFollower > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs (assert_definition, import_export_decl) declaring the
	// implicit special members of a module class lazily, e.g. under members_of() in the reflection emitters.
	~CBoneFollower() noexcept;
private:
	[[= ks::reflect::NetTable{ .name = "DT_BoneFollower" } ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CBoneFollower, CBaseEntity );
	DECLARE_CLIENTCLASS();
public:
	CBoneFollower( void )
	{
	}

	bool	ShouldDraw_Impl( void );
	int		DrawModel_Impl( int flags, const RenderableInstance_t &instance );
	bool	TestCollision_Impl( const Ray_t &ray, unsigned int mask, trace_t& trace );

private:
	[[= ks::reflect::Net{} ]] int m_modelIndex;
	[[= ks::reflect::Net{} ]] int m_solidIndex;
};

extern unsigned long g_iPreviousBoneCounter;

extern std::vector< CBaseAnimating * > g_PreviousBoneSetups;

class CBaseAnimatingGameSystem : public CAutoGameSystem
{
public:
	CBaseAnimatingGameSystem();

	void LevelShutdownPostEntity_Impl()
	{
		g_iPreviousBoneCounter = (unsigned)-1;
		if ( !g_PreviousBoneSetups.empty() )
		{
			Msg( "%d entities in bone setup array. Should have been cleaned up by now\n", (int)std::ssize( g_PreviousBoneSetups ) );
			g_PreviousBoneSetups.clear();
		}
	}
} g_BaseAnimatingGameSystem;

class CTraceFilterSkipNPCsAndPlayers : public CTraceFilterSimple
{
public:
	CTraceFilterSkipNPCsAndPlayers( const IHandleEntity *passentity, int collisionGroup );

	bool ShouldHitEntity( IHandleEntity *pServerEntity, int contentsMask )
	{
		if ( CTraceFilterSimple::ShouldHitEntity(pServerEntity, contentsMask) )
		{
			CBaseEntity *pEntity = EntityFromEntityHandle( pServerEntity );
			if ( !pEntity )
				return true;

			do
			{
				if ( pEntity->IsNPC() || pEntity->IsPlayer() )
				{
					return false;
				}
			} while ( ( pEntity = pEntity->GetMoveParent() ) != nullptr );

			return true;
		}
		return false;
	}
};
