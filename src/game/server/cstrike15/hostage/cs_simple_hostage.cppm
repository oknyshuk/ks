// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

module;
#include "eiface.h"
#include "networkvar.h"
#include "reflect_annotations.h"
#include "responserules/response_types.h"
#include "server_class.h"
#include "vscript/ivscript.h"
#include "../../ai_criteria.h"
#include "cs_simple_hostage.h"
#include "../../predictable_entity.h"
#include "../../vscript_game.h"
// headers the original (pre-split) context of these declarations included
#include <stddef.h>
#include "studio.h"
#include "animation.h"
#include "bone_setup.h"
#include "baseentity.h"
#include "igameevents.h"
#include "gamestringpool.h"
#include "vphysics/constraints.h"
#include "vphysics_interface.h"
#include "props_shared.h"
#include "bone_accessor.h"
#include "vcollide_parse.h"
#include "materialsystem/imaterial.h"

module ks.server:cstrike15.hostage.cs_simple_hostage;

import std;
import ks.tier1.closed_set;
import ks.core.basetypes;
import ks.core.types;
import ks.game.iplayeranimstate;
import ks.math.compressed_vector;
import ks.math.vector;
import ks.platform;
import ks.tier1.reflect_wirevar;
import ks.game.shareddefs;
import :animating;
import :breakable;
import :brush;
import :combat_character;
import :core_types;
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
import :sound;
import :tempent;
import :triggers;
import :vscript_glue;
import :weapon_info;


using namespace ::ks::reflect;

class CHostageCarriableProp : public CBaseAnimating
{
	[[no_unique_address]] ks::kind_stamp< CHostageCarriableProp > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_HostageCarriableProp" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CHostageCarriableProp, CBaseAnimating );
	DECLARE_SERVERCLASS();
	DECLARE_PREDICTABLE();
};

//--------------------------------------------------------------------------------------------------------------
/**
 * Functor used with NavAreaBuildPath() for building Hostage paths.
 * Once we hook up crouching and ladders, this can be removed and ShortestPathCost() can be used instead.
 */
class HostagePathCost
{
public:
	float operator() ( CNavArea *area, CNavArea *fromArea, const CNavLadder *ladder, const CFuncElevator *elevator, float length )
	{
		if (fromArea == nullptr)
		{
			// first area in path, no cost
			return 0.0f;
		}
		else
		{
			// if this area isn't available to hostages, skip it
			if ( area->GetAttributes() & NAV_MESH_NO_HOSTAGES )
			{
				return -1.0f;
			}

			// compute distance travelled along path so far
			float dist;

			if (ladder)
			{
				// can't traverse ladders
				return -1.0f;
			}
			else
			{
				dist = (area->GetCenter() - fromArea->GetCenter()).Length();
			}

			float cost = dist + fromArea->GetCostSoFar();

			if (area->GetAttributes() & NAV_MESH_CROUCH) //  && !(area->GetAttributes() & NAV_MESH_JUMP))
			{
				// can't traverse areas that require crouching
				return -1.0f;
			}

			// if this is a "jump" area, add penalty
			if (area->GetAttributes() & NAV_MESH_JUMP)
			{
				const float jumpPenalty = 5.0f;
				cost += jumpPenalty * dist;
			}

			return cost;
		}
	}
};

//--------------------------------------------------------------------------------------------------------------
// All the hostage entities.
extern std::vector< CHostage * > g_Hostages;

//--------------------------------------------------------------------------------------------------------------
/**
 * Iterate over all active hostages in the game, invoking functor on each.
 * If functor returns false, stop iteration and return false.
 */
template < typename Functor >
bool ForEachHostage( Functor &func )
{
	for( int i=0; i<std::ssize( g_Hostages ); ++i )
	{
		CHostage *hostage = g_Hostages[i];

		if ( hostage == nullptr || !hostage->IsValid() )
			continue;

		if ( func( hostage ) == false )
			return false;
	}

	return true;
}
