// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

module;
#include "edict.h"
#include "networkvar.h"
#include "vphysics_interface.h"
#include "../shareddefs.h"
#include "engine/IEngineTrace.h"
#include "filesystem.h"
#include "localize/ilocalize.h"
module ks.client:cstrike15.cs_ammodef;

import std;
import std.compat;
import ks.platform;
import ks.tier1.reflect_wirevar;
import ks.core.basetypes;
import ks.core.dbg;
import ks.game.in_buttons;
import ks.game.iplayeranimstate;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.vector;
import ks.math.vector2d;
import ks.tier1.convar;
import ks.tier1.iconvar;
import ks.tier1.createinterface;
import ks.tier1.registry;
import ks.game.gamemovement;
import ks.game.shareddefs;
import ks.game.mapentities_shared;
import ks.core.random;
import ks.core.types;
import ks.tier1.interfaces;
import ks.tier1.keyvalues;
import ks.tier1.strtools;
import :achievements_and_stats_interface;
import :cstrike15.cs_player_shared;
import :econ.econ_item_schema_minimal;
import :entity_core;
import :entity_list;
import :gamesystem_kinds;
import :precache;
import :shared_defs;
import :triggers;

// The classes of cs_ammodef.cpp that a closed set lists (a partition, so the set can see them).

class CTraceFilterSkipTwoEntitiesAndCheckTeamMask : public CTraceFilterSkipTwoEntities
{
public:
	CTraceFilterSkipTwoEntitiesAndCheckTeamMask( const IHandleEntity *passentity = nullptr, const IHandleEntity *passentity2 = nullptr, int collisionGroup = COLLISION_GROUP_NONE );

	bool ShouldHitEntity( IHandleEntity *pHandleEntity, int contentsMask )
	{
		CBaseEntity *pEntity = EntityFromEntityHandle( pHandleEntity );
		if ( !pEntity )
			return false;

		const CBaseEntity *pSelf = EntityFromEntityHandle( GetPassEntity() );
		if ( !pSelf )
			return false;

		if ( GetCollisionGroup() == COLLISION_GROUP_PLAYER_MOVEMENT )
		{
			if ( pEntity->GetCollisionGroup() == COLLISION_GROUP_PROJECTILE && pSelf->GetTeamNumber() == pEntity->GetTeamNumber() )
				return false;

			unsigned int myTeamMask = ( pSelf->PhysicsSolidMaskForEntity() & ( CONTENTS_TEAM1 | CONTENTS_TEAM2 ) );
			unsigned int otherTeamMask = ( pEntity->PhysicsSolidMaskForEntity() & ( CONTENTS_TEAM1 | CONTENTS_TEAM2 ) );
		
			// See if we have a team and we're on the same team.
			// If we are on the same team, then don't collide.
			if ( myTeamMask != 0x0 && myTeamMask == otherTeamMask  )
			{
				return false;
			}
		}

		return CTraceFilterSkipTwoEntities::ShouldHitEntity( pHandleEntity, contentsMask );
	}
};
