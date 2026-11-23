// SPDX-License-Identifier: None
// Copyright 2007 Turtle Rock Studios, Inc.
// Copyright (c) 2007 Turtle Rock Studios, Inc. - All Rights Reserved

module;
#include "edict.h"
#include "networkvar.h"
#include "reflect_annotations.h"
#include "server_class.h"
#include "string_t.h"
#include "declare_class.h"
// headers the original (pre-split) context of these declarations included
#include <stddef.h>
#include "studio.h"
#include "animation.h"
#include "bone_setup.h"
#include "datacache/idatacache.h"
#include "eiface.h"
#include "responserules/response_types.h"
#include "vscript/ivscript.h"
#include "baseentity.h"
#include "predictable_entity.h"
#include "vscript_game.h"
#include "igameevents.h"
#include "gamestringpool.h"
#include "vphysics/constraints.h"
#include "vphysics_interface.h"
#include "props_shared.h"
#include "bone_accessor.h"
#include "vcollide_parse.h"
#include "filesystem.h"
#include "materialsystem/imaterial.h"

module ks.server:functors;

import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.ssemath;
import ks.math.vector;
import ks.platform;
import ks.tier1.reflect_wirevar;
import ks.core.basetypes;
import ks.core.types;
import ks.game.shareddefs;
import ks.core.platform;
import std;
import ks.tier1.keyvalues;
import :combat_character;
import :core_types;
import :entity;
import :entity_core;
import :player;
import :shared_defs;

using namespace ::ks::reflect;

//------------------------------------------------------------------------------------------
enum WhoType
{
	ANYONE,
	ONLY_FRIENDS,
	ONLY_ENEMIES
};

template < typename Functor >
bool ForEachEntity( Functor &func )
{
	CBaseEntity *entity = gEntList.FirstEnt();
	while ( entity )
	{
		if ( func( entity ) == false )
			return false;

		entity = gEntList.NextEnt( entity );
	}

	return true;
}

//--------------------------------------------------------------------------------------------------------------
//--------------------------------------------------------------------------------------------------------------
class FindInViewConeFunctor
{
public:
	FindInViewConeFunctor( CBasePlayer *me, WhoType who, float tolerance, CBaseEntity *ignore = nullptr )
	{
		m_me = me;
		m_who = who;
		m_tolerance = tolerance;
		m_target = nullptr;
		m_range = 9999999.9f;
		m_ignore = ignore;

		me->EyeVectors(&m_dir, nullptr, nullptr);
		m_origin = me->GetAbsOrigin() + me->GetViewOffset();
	}

	bool operator() ( CBasePlayer *player )
	{
		if (player != m_me && player != m_ignore && player->IsAlive())
		{
			if (m_who == ONLY_FRIENDS && m_me->GetTeamNumber() != player->GetTeamNumber() )
				return true;

			if (m_who == ONLY_ENEMIES && m_me->GetTeamNumber() == player->GetTeamNumber() )
				return true;

			Vector to = player->WorldSpaceCenter() - m_origin;
			float range = to.NormalizeInPlace();

			if (DotProduct( to, m_dir ) > m_tolerance && range < m_range)
			{
				if ( m_me->IsLineOfSightClear( player ) )
				{
					m_target = player;
					m_range = range;			
				}
			}
		}

		return true;
	}

	CBasePlayer *m_me;
	WhoType m_who;
	float m_tolerance;
	CBaseEntity *m_ignore;

	Vector m_origin;
	Vector m_dir;

	CBasePlayer *m_target;
	float m_range;
};

inline CBasePlayer *GetClosestPlayerInViewCone( CBasePlayer *me, WhoType who, float tolerance = 0.95f, float *range = nullptr, CBaseEntity *ignore = nullptr )
{
	// choke the victim we are pointing at
	FindInViewConeFunctor checkCone( me, who, tolerance, ignore );

	ForEachPlayer( checkCone );

	if (range)
		*range = checkCone.m_range;

	return checkCone.m_target;
}

extern CBasePlayer *GetPlayerClosestToRay( CBasePlayer *me, WhoType who, const Vector &start, const Vector &end, float *offset = nullptr );

inline bool ClosestPointOnRay( const Vector &pos, const Vector &rayStart, const Vector &rayEnd, Vector *pointOnRay )
{
	Vector to = pos - rayStart;
	Vector dir = rayEnd - rayStart;
	float length = dir.NormalizeInPlace();

	float rangeAlong = DotProduct( dir, to );

	if (rangeAlong < 0.0f)
	{
		// off start point
		*pointOnRay = rayStart;
		return false;
	}
	else if (rangeAlong > length)
	{
		// off end point
		*pointOnRay = rayEnd;
		return false;
	}
	else // within ray bounds
	{
		Vector onRay = rayStart + rangeAlong * dir;
		*pointOnRay = onRay;
		return true;
	}
}

class ClosestToRayFunctor
{
public:
	ClosestToRayFunctor( CBasePlayer *ignore, WhoType who = ANYONE )
	{
		m_ignore = ignore;
		m_who = who;
		m_closestPlayer = nullptr;
		m_closestPlayerRange = 999999999.9f;
	}

	bool operator() ( CBasePlayer *player, float rangeToRay )
	{
		if (player == m_ignore)
			return true;

		if (!player->IsAlive())
			return true;

		if (m_who == ONLY_FRIENDS && m_ignore->GetTeamNumber() != player->GetTeamNumber() )
			return true;

		if (m_who == ONLY_ENEMIES && m_ignore->GetTeamNumber() == player->GetTeamNumber() )
			return true;

		// keep the player closest to the ray
		if (rangeToRay < m_closestPlayerRange)
		{
			m_closestPlayerRange = rangeToRay;
			m_closestPlayer = player;
		}	

		return true;
	}

	CBasePlayer *m_ignore;
	WhoType m_who;
	CBasePlayer *m_closestPlayer;
	float m_closestPlayerRange;
};

template < typename Functor >
bool ForEachPlayerNearRay( Functor &func, const Vector &start, const Vector &end, float maxRadius )
{
    for( int i=1; i<=gpGlobals->maxClients; ++i )
    {
        CBasePlayer *player = static_cast<CBasePlayer *>( UTIL_PlayerByIndex( i ) );

        if (player == nullptr)
			continue;

        if (FNullEnt( player->edict() ))
			continue;

        if (!player->IsPlayer())
			continue;

        if (!player->IsAlive())
			continue;

		float range = DistanceToRay( player->WorldSpaceCenter(), start, end );

		if (range < 0.0f || range > maxRadius)
			continue;

        if (func( player, range ) == false)
			return false;
    }

    return true;
}

template < typename Functor >
bool ForEachPlayerNearSphere( Functor &func, const Vector &origin, float radius )
{
    for( int i=1; i<=gpGlobals->maxClients; ++i )
    {
        CBasePlayer *player = static_cast<CBasePlayer *>( UTIL_PlayerByIndex( i ) );

        if (player == nullptr)
			continue;

        if (FNullEnt( player->edict() ))
			continue;

        if (!player->IsPlayer())
			continue;

        if (!player->IsAlive())
			continue;

		Vector to = player->WorldSpaceCenter() - origin;
		float range = to.Length();
		if (range > radius)
			continue;

        if (func( player, range ) == false)
			return false;
    }

    return true;
}

inline Vector VectorReflect( const Vector &in, const Vector &unitNormal )
{
	// compute the unit vector out of the plane of 'in' and 'unitNormal'
	Vector lat = CrossProduct( in, unitNormal );
	Vector forward = CrossProduct( unitNormal, lat );
	forward.NormalizeInPlace();

	Vector forwardComponent = forward * DotProduct( in, forward );	
	Vector normalComponent = unitNormal * DotProduct( in, unitNormal );

	return forwardComponent - normalComponent;
}




// CEnvAmbientLight lives in sharedvar.cppm, next to its base class (see there).





class LivePlayerCounter
{
public:
	static const bool EXCLUDE_BOTS = false;
	LivePlayerCounter( int team, bool includeBots = true )
	{
		m_team = team;
		m_includeBots = includeBots;
		m_count = 0;
	}

	bool operator() ( CBasePlayer *player )
	{
		if (player->IsAlive() && (m_team == TEAM_ANY || player->GetTeamNumber() == m_team))
		{
			if (m_includeBots || !player->IsBot())
			{
				++m_count;
			}
		}
		return true;
	}

	int GetCount( void ) const
	{
		return m_count;
	}

	int m_team;
	bool m_includeBots;
	int m_count;
};

class DeadPlayerCounter
{
public:
	static const bool EXCLUDE_BOTS = false;
	DeadPlayerCounter( int team, bool includeBots = true )
	{
		m_team = team;
		m_includeBots = includeBots;
		m_count = 0;
	}

	bool operator() ( CBasePlayer *player )
	{
		if (!player->IsAlive() && (m_team == TEAM_ANY || player->GetTeamNumber() == m_team))
		{
			if (m_includeBots || !player->IsBot())
			{
				++m_count;
			}
		}
		return true;
	}

	int GetCount( void ) const
	{
		return m_count;
	}

	int m_team;
	bool m_includeBots;
	int m_count;
};

class PlayerCounter
{
public:
	static const bool EXCLUDE_BOTS = false;
	PlayerCounter( int team, int lifeState = -1, bool includeBots = true )
	{
		m_team = team;
		m_includeBots = includeBots;
		m_count = 0;
		m_lifeState = lifeState;
	}

	bool operator() ( CBasePlayer *player )
	{
		if ((player->m_lifeState == m_lifeState || m_lifeState == -1) && (m_team == TEAM_ANY || player->GetTeamNumber() == m_team))
		{
			if (m_includeBots || !player->IsBot())
			{
				++m_count;
			}
		}
		return true;
	}

	int GetCount( void ) const
	{
		return m_count;
	}

	int m_lifeState;
	int m_team;
	bool m_includeBots;
	int m_count;
};

class ClosestPlayerScan
{
public:
	static const bool EXCLUDE_BOTS = false;
	ClosestPlayerScan( const Vector &spot, int team, float maxRange = 0.0f, CBasePlayer *ignore = nullptr, bool includeBots = true )
	{
		m_spot = spot;
		m_team = team;
		m_includeBots = includeBots;
		m_close = nullptr;
		
		if ( maxRange > 0.0f )
		{
			m_closeRangeSq = maxRange * maxRange;
		}
		else
		{
			m_closeRangeSq = 999999999.9f;
		}
		
		m_ignore = ignore;
	}
	
	bool operator() ( CBasePlayer *player )
	{
		if (player == m_ignore)
			return true;
			
		if (player->IsAlive() && (m_team == TEAM_ANY || player->GetTeamNumber() == m_team))
		{
			if ( !m_includeBots && player->IsBot() )
				return true;

			Vector to = player->WorldSpaceCenter() - m_spot;
			float rangeSq = to.LengthSqr();
			if (rangeSq < m_closeRangeSq)
			{
				m_closeRangeSq = rangeSq;
				m_close = player;
			}
		}
		return true;
	}
	
	CBasePlayer *GetPlayer( void ) const
	{
		return m_close;
	}
	
	bool IsCloserThan( float range )
	{
		return (m_closeRangeSq < (range * range));
	}

	bool IsFartherThan( float range )
	{
		return (m_closeRangeSq > (range * range));
	}
	
	Vector m_spot;
	int m_team;
	bool m_includeBots;
	CBasePlayer *m_close;
	float m_closeRangeSq;
	CBasePlayer *m_ignore;
};

class ClosestActorScan
{
public:
	ClosestActorScan( const Vector &spot, int team, float maxRange = 0.0f, CBaseCombatCharacter *ignore = nullptr )
	{
		m_spot = spot;
		m_team = team;
		m_close = nullptr;

		if ( maxRange > 0.0f )
		{
			m_closeRangeSq = maxRange * maxRange;
		}
		else
		{
			m_closeRangeSq = 999999999.9f;
		}

		m_ignore = ignore;
	}

	bool operator() ( CBaseCombatCharacter *actor )
	{
		if (actor == m_ignore)
			return true;

		if (actor->IsAlive() && (m_team == TEAM_ANY || actor->GetTeamNumber() == m_team))
		{
			Vector to = actor->WorldSpaceCenter() - m_spot;
			float rangeSq = to.LengthSqr();
			if (rangeSq < m_closeRangeSq)
			{
				m_closeRangeSq = rangeSq;
				m_close = actor;
			}
		}
		return true;
	}

	CBaseCombatCharacter *GetClosestActor( void ) const
	{
		return m_close;
	}

	bool IsClosestActorCloserThan( float range )
	{
		return (m_closeRangeSq < (range * range));
	}

	bool IsClosestActorFartherThan( float range )
	{
		return (m_closeRangeSq > (range * range));
	}

	Vector m_spot;
	int m_team;
	CBaseCombatCharacter *m_close;
	float m_closeRangeSq;
	CBaseCombatCharacter *m_ignore;
};

//--------------------------------------------------------------------------------------------------------
class CShowViewportPanel
{
	int m_team;
	const char *m_panelName;
	bool m_show;
	KeyValues *m_data;

public:
	CShowViewportPanel( int team, const char *panelName, bool show, KeyValues *data = nullptr )
	{
		m_team = team;
		m_panelName = panelName;
		m_show = show;
		m_data = data;
	}

	bool operator() ( CBasePlayer *player )
	{
		if ( m_team != TEAM_ANY && m_team != player->GetTeamNumber() )
			return true;

		player->ShowViewPortPanel( m_panelName, m_show, m_data );
		return true;
	}
};

template < typename Functor >
inline bool ForEachActor( Functor &func )
{
	// iterate all non-bot players
	for( int i=1; i<=gpGlobals->maxClients; ++i )
	{
		CBasePlayer *player = UTIL_PlayerByIndex( i );

		if ( player == nullptr )
			continue;

		if ( FNullEnt( player->edict() ) )
			continue;

		if ( !player->IsPlayer() )
			continue;

		if ( !player->IsConnected() )
			continue;

		if ( func( player ) == false )
		{
			return false;
		}
	}

	return true;
}

//--------------------------------------------------------------------------------------------------------
class CTraceFilterOnlyClassname : public CTraceFilterSimple
{
public:
	CTraceFilterOnlyClassname( const IHandleEntity *passentity, const char *pchClassname, int collisionGroup );

	bool ShouldHitEntity( IHandleEntity *pHandleEntity, int contentsMask )
	{
		CBaseEntity *pEntity = EntityFromEntityHandle( pHandleEntity );
		if ( !pEntity )
			return false;

		return FClassnameIs( pEntity, m_pchClassname ) && CTraceFilterSimple::ShouldHitEntity( pHandleEntity, contentsMask );
	}

private:

	const char *m_pchClassname;
};
