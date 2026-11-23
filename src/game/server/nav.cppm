// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2009 Valve Corporation
// Copyright (c) Valve Corporation

module;
#include "basehandle.h"
#include "string_t.h"
#include "bspfile.h"
#include "filesystem.h"
#include "tier2/tier2_logging.h"
#include "declare_class.h"
#include "edict.h"
#include "entity_mixins.h"
#include "server_class.h"
#include "activitylist.h"
#include "datamap.h"
#include "dt_recv.h"
#include "dt_send.h"
#include "eiface.h"
#include "iclientunknown.h"
#include "networkvar.h"
#include "reflect_annotations.h"
#include "vphysics_interface.h"
#include "predictable_entity.h"
#include "choreoactor.h"
#include "choreoscene.h"
#include "iscenetokenprocessor.h"
#include "studio.h"
#include "SoundEmitterSystem/isoundemittersystembase.h"
#include "bittools.h"
#include "worldsize.h"
#include "shareddefs.h"
#include "engine/IEngineSound.h"
#include "engine/IEngineTrace.h"
#include "engine/IStaticPropMgr.h"
#include "engine/ivdebugoverlay.h"
#include "igameevents.h"
#include "ivoiceserver.h"
#include "proto_types.h"
#include "vscript/ivscript.h"
#include "enginecallback.h"
#include "irecipientfilter.h"
#include "shake.h"
#include "util.h"
#include "vscript_game.h"
#include "responserules/response_types.h"
#include "vcollide_parse.h"
#include "videocfg/videocfg.h"
#include "ai_criteria.h"
#include "baseentity.h"
#include "bone_setup.h"
#include "BaseAnimatingOverlay.h"
#include "iservernetworkable.h"
#include "baseplayer_shared.h"
#include "localflexcontroller.h"
#include "shattersurfacetypes.h"
#include "modelentities.h"
#include "cached_file_data.h"
#include "ihandleentity.h"
#include "datamodel/dmattributetypes.h"
#include "vote_controller.h"
#include "cmodel.h"
#include "ispatialpartition.h"
#include "vphysics/object_hash.h"
#include "vphysics/constraints.h"
#include "const.h"
#include "rope_shared.h"
// headers the original (pre-split) context of these declarations included
#include <stddef.h>
#include "animation.h"
#include "gamestringpool.h"
#include "props_shared.h"
#include "bone_accessor.h"

module ks.server:nav;

import ks.tier1.createinterface;
import ks.core.basetypes;
import ks.math.vector;
import std;
import ks.tier1.closed_set;
import std.compat;
import ks.core.types;
import ks.core.wchartypes;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.platform;
import ks.core.platform;
import ks.tier1.interfaces;
import ks.tier1.keyvalues;
import ks.core.threadtools;
import ks.tier1.reflect_wirevar;
import ks.core.vprof;
import ks.game.ai_activity;
import ks.math.ssequaternion;
import ks.core.dbg;
import ks.tier1.convar;
import ks.core.random;
import ks.math.ssemath;
import ks.math.vplane;
import ks.tier1.exprevaluator;
import ks.game.shareddefs;
import ks.core.color;
import ks.math.vmatrix;
import ks.tier1.icvar;
import ks.tier1.playerid;
import ks.game.entity_cast;
import ks.tier1.strtools;
import ks.game.entitycore;
import ks.game.mapentities_shared;
import ks.game.iplayeranimstate;
import ks.math.vector2d;
import ks.tier1.byte_reader;
import ks.tier1.byte_writer;
import ks.tier1.kvpacker;
import ks.tier1.timeutils;
import ks.tier1.uniqueid;
import ks.game.igamemovement;
import ks.game.postprocess_shared;
import ks.tier1.memstack;
import ks.tier1.generichash;
import ks.tier1.vector_ops;
import ks.tier1.bitbuf;
import ks.tier1.registry;
import ks.math.pfns;
import ks.vstdlib.callqueue;
import :brush;
import :combat_character;
import :core_types;
import :entity;
import :entity_core;
import :entity_handle;
import :game_system;
import :gamerules;
import :shared_defs;

using namespace ::ks::reflect;

//-----------------------------------------------------------------------------
// Send a user message
//-----------------------------------------------------------------------------
// Serializes and hands the engine bytes, so the interface carries no schema.
template < class T >
void SendUserMessage( IRecipientFilter &filter, int message, const T &msg )
{
	std::string data( ks::proto::byte_size( msg ), '\0' );
	ks::proto::write( msg, ( std::byte * ) data.data() );
	engine->SendUserMessage( filter, message, data.data(), int( data.size() ) );
}

extern NavAttributeType NameToNavAttribute( const char *name );

//--------------------------------------------------------------------------------------------------------------
inline NavDirType OppositeDirection( NavDirType dir )
{
	switch( dir )
	{
		case NORTH: return SOUTH;
		case SOUTH: return NORTH;
		case EAST:	return WEST;
		case WEST:	return EAST;
	}

	return NORTH;
}

//--------------------------------------------------------------------------------------------------------------
inline NavDirType DirectionLeft( NavDirType dir )
{
	switch( dir )
	{
		case NORTH: return WEST;
		case SOUTH: return EAST;
		case EAST:	return NORTH;
		case WEST:	return SOUTH;
	}

	return NORTH;
}

//--------------------------------------------------------------------------------------------------------------
inline NavDirType DirectionRight( NavDirType dir )
{
	switch( dir )
	{
		case NORTH: return EAST;
		case SOUTH: return WEST;
		case EAST:	return SOUTH;
		case WEST:	return NORTH;
	}

	return NORTH;
}

//--------------------------------------------------------------------------------------------------------------
inline void AddDirectionVector( Vector *v, NavDirType dir, float amount )
{
	switch( dir )
	{
		case NORTH: v->y -= amount; return;
		case SOUTH: v->y += amount; return;
		case EAST:  v->x += amount; return;
		case WEST:  v->x -= amount; return;
	}
}

//--------------------------------------------------------------------------------------------------------------
inline float DirectionToAngle( NavDirType dir )
{
	switch( dir )
	{
		case NORTH:	return 270.0f;
		case SOUTH:	return 90.0f;
		case EAST:	return 0.0f;
		case WEST:	return 180.0f;
	}

	return 0.0f;
}

//--------------------------------------------------------------------------------------------------------------
inline NavDirType AngleToDirection( float angle )
{
	while( angle < 0.0f )
		angle += 360.0f;

	while( angle > 360.0f )
		angle -= 360.0f;

	if (angle < 45 || angle > 315)
		return EAST;

	if (angle >= 45 && angle < 135)
		return SOUTH;

	if (angle >= 135 && angle < 225)
		return WEST;

	return NORTH;
}

//--------------------------------------------------------------------------------------------------------------
inline void DirectionToVector2D( NavDirType dir, Vector2D *v )
{
	switch( dir )
	{
		case NORTH: v->x =  0.0f; v->y = -1.0f; break;
		case SOUTH: v->x =  0.0f; v->y =  1.0f; break;
		case EAST:  v->x =  1.0f; v->y =  0.0f; break;
		case WEST:  v->x = -1.0f; v->y =  0.0f; break;
	}
}

//--------------------------------------------------------------------------------------------------------------
inline void CornerToVector2D( NavCornerType dir, Vector2D *v )
{
	switch( dir )
	{
		case NORTH_WEST: v->x = -1.0f; v->y = -1.0f; break;
		case NORTH_EAST: v->x =  1.0f; v->y = -1.0f; break;
		case SOUTH_EAST: v->x =  1.0f; v->y =  1.0f; break;
		case SOUTH_WEST: v->x = -1.0f; v->y =  1.0f; break;
	}

	v->NormalizeInPlace();
}

//--------------------------------------------------------------------------------------------------------------
// Gets the corner types that surround the given direction
inline void GetCornerTypesInDirection( NavDirType dir, NavCornerType *first, NavCornerType *second )
{
	switch ( dir )
	{
	case NORTH:
		*first = NORTH_WEST;
		*second = NORTH_EAST;
		break;
	case SOUTH:
		*first = SOUTH_WEST;
		*second = SOUTH_EAST;
		break;
	case EAST:
		*first = NORTH_EAST;
		*second = SOUTH_EAST;
		break;
	case WEST:
		*first = NORTH_WEST;
		*second = SOUTH_WEST;
		break;
	}
}

//--------------------------------------------------------------------------------------------------------------
inline float RoundToUnits( float val, float unit )
{
	val = val + ((val < 0.0f) ? -unit*0.5f : unit*0.5f);
	return (float)( unit * ( ((int)val) / (int)unit ) );
}

inline constexpr auto WALK_THRU_PROP_DOORS = 0x01;

inline constexpr auto WALK_THRU_FUNC_DOORS = 0x02;

inline constexpr auto WALK_THRU_DOORS = (WALK_THRU_PROP_DOORS | WALK_THRU_FUNC_DOORS);

inline constexpr auto WALK_THRU_BREAKABLES = 0x04;

inline constexpr auto WALK_THRU_TOGGLE_BRUSHES = 0x08;

inline constexpr auto WALK_THRU_EVERYTHING = (WALK_THRU_DOORS | WALK_THRU_BREAKABLES | WALK_THRU_TOGGLE_BRUSHES);

extern ConVar nav_solid_props;

inline bool IsEntityWalkable( CBaseEntity *entity, unsigned int flags )
{
	if (FClassnameIs( entity, "worldspawn" ))
		return false;

	if (FClassnameIs( entity, "player" ))
		return false;

	// if we hit a door, assume its walkable because it will open when we touch it
	if (FClassnameIs( entity, "func_door*" ))
		return (flags & WALK_THRU_FUNC_DOORS) ? true : false;

	if (FClassnameIs( entity, "prop_door*" ))
		return (flags & WALK_THRU_PROP_DOORS) ? true : false;

	// if we hit a clip brush, ignore it if it is not BRUSHSOLID_ALWAYS
	if (FClassnameIs( entity, "func_brush" ))
	{
		CFuncBrush *brush = (CFuncBrush *)entity;
		switch ( brush->m_iSolidity )
		{
		case CFuncBrush::BRUSHSOLID_ALWAYS:
			return false;
		case CFuncBrush::BRUSHSOLID_NEVER:
			return true;
		case CFuncBrush::BRUSHSOLID_TOGGLE:
			return (flags & WALK_THRU_TOGGLE_BRUSHES) ? true : false;
		}
	}

	// if we hit a breakable object, assume its walkable because we will shoot it when we touch it
	if (FClassnameIs( entity, "func_breakable" ) && entity->GetHealth() && entity->m_takedamage == DAMAGE_YES)
		return (flags & WALK_THRU_BREAKABLES) ? true : false;

	if (FClassnameIs( entity, "func_breakable_surf" ) && entity->m_takedamage == DAMAGE_YES)
		return (flags & WALK_THRU_BREAKABLES) ? true : false;

	if ( FClassnameIs( entity, "func_playerinfected_clip" ) == true )
		return true;

	if ( nav_solid_props.GetBool() && FClassnameIs( entity, "prop_*" ) )
		return true;

	return false;
}

class CTraceFilterWalkableEntities : public CTraceFilterNoNPCsOrPlayer
{
public:
	CTraceFilterWalkableEntities( const IHandleEntity *passentity, int collisionGroup, unsigned int flags );

	bool ShouldHitEntity( IHandleEntity *pServerEntity, int contentsMask )
	{
		if ( CTraceFilterNoNPCsOrPlayer::ShouldHitEntity(pServerEntity, contentsMask) )
		{
			CBaseEntity *pEntity = EntityFromEntityHandle( pServerEntity );
			return ( !IsEntityWalkable( pEntity, m_flags ) );
		}
		return false;
	}

private:
	unsigned int m_flags;
};

extern bool IsWalkableTraceLineClear( const Vector &from, const Vector &to, unsigned int flags = 0 );

extern bool IsWalkableTraceHullClear( const Vector &from, const Vector &to, const Vector &mins, const Vector &maxs, unsigned int flags );











// nav_area.h
// Navigation areas
// Author: Michael S. Booth (mike@turtlerockstudios.com), January 2003



class CNavVectorNoEditAllocator
{
public:
	CNavVectorNoEditAllocator();

	static void Reset();
	static void *Alloc( std::size_t nSize );
	static void *Realloc( void *pMem, std::size_t nSize );
	static void Free( void *pMem );
	static std::size_t GetSize( void *pMem );

private:
	static CMemoryStack m_memory;
	static void *m_pCurrent;
	static int m_nBytesCurrent;
};

extern std::vector< std::unique_ptr< HidingSpot > > TheHidingSpots;	// owns every spot; areas only observe

bool DestroyHidingSpot( HidingSpot *spot );	// the one way to delete a spot

extern HidingSpot *GetHidingSpotByID( unsigned int id );











// nav_mesh.h
// The Navigation Mesh interface
// Author: Michael S. Booth (mike@turtlerockstudios.com), January 2003

//
// Author: Michael S. Booth (mike@turtlerockstudios.com), 2003
//
// NOTE: The Navigation code uses Doxygen-style comments. If you run Doxygen over this code, it will 
// auto-generate documentation.  Visit www.doxygen.org to download the system for free.
//

extern ConVar nav_edit;

extern ConVar nav_quicksave;

extern ConVar nav_show_approach_points;

extern ConVar nav_show_danger;

//--------------------------------------------------------------------------------------------------------
class NavAreaCollector
{
	bool m_checkForDuplicates;
public:
	NavAreaCollector( bool checkForDuplicates = false )
	{
		m_checkForDuplicates = checkForDuplicates;
	}

	bool operator() ( CNavArea *area )
	{
		if ( m_checkForDuplicates && ks::contains( m_area, area ) )
			return true;

		m_area.push_back( area );
		return true;
	}
	std::vector< CNavArea * > m_area;
};

//--------------------------------------------------------------------------------------------------------
class EditDestroyNotification
{
	CNavArea *m_deadArea;

public:
	EditDestroyNotification( CNavArea *deadArea )
	{
		m_deadArea = deadArea;
	}

	bool operator()( CBaseCombatCharacter *actor )
	{
		actor->OnNavAreaRemoved( m_deadArea );
		return true;
	}
};

//--------------------------------------------------------------------------------------------------------
class NavAttributeClearer
{
public:
	NavAttributeClearer( NavAttributeType attribute )
	{
		m_attribute = attribute;
	}

	bool operator() ( CNavArea *area )
	{
		area->SetAttributes( area->GetAttributes() & (~m_attribute) );

		return true;
	}

	NavAttributeType m_attribute;
};

//--------------------------------------------------------------------------------------------------------
class NavAttributeSetter
{
public:
	NavAttributeSetter( NavAttributeType attribute )
	{
		m_attribute = attribute;
	}

	bool operator() ( CNavArea *area )
	{
		area->SetAttributes( area->GetAttributes() | m_attribute );

		return true;
	}

	NavAttributeType m_attribute;
};

//--------------------------------------------------------------------------------------------------------
class NavAttributeToggler
{
public:
	NavAttributeToggler( NavAttributeType attribute )
	{
		m_attribute = attribute;
	}

	bool operator() ( CNavArea *area );

	NavAttributeType m_attribute;
};

//--------------------------------------------------------------------------------------------------------
struct NavAttributeLookup
{
	const char *name;
	NavAttributeType attribute;	
};

extern NavAttributeLookup TheNavAttributeTable[];

//--------------------------------------------------------------------------------------------------------
class SelectOverlappingAreas
{
public:
	bool operator()( CNavArea *area );
};

//--------------------------------------------------------------------------------------------------------
// for nav mesh visibilty computation
struct NavVisPair_t
{
	void SetPair( CNavArea *pArea1, CNavArea *pArea2 );

	bool operator==( const NavVisPair_t & ) const = default;

	CNavArea *pAreas[2];
};

// for nav mesh visibilty computation
struct CVisPairHashFuncs
{
	std::size_t operator()( const NavVisPair_t &item ) const
	{
		static_assert( sizeof(CNavArea *) == sizeof( intp ) );
		intp key[2] = { (intp)item.pAreas[0] + item.pAreas[1]->GetID(), (intp)item.pAreas[1] + item.pAreas[0]->GetID() };
		if ( sizeof( key ) >= 16 )
		{
			return Hash16( key );
		}
		else
		{
			return Hash8( key );
		}
	}
};

using NavVisPairSet = std::unordered_set< NavVisPair_t, CVisPairHashFuncs >;

//--------------------------------------------------------------------------------------------------------------
//
// The 'place directory' is used to save and load places from
// nav files in a size-efficient manner that also allows for the 
// order of the place ID's to change without invalidating the
// nav files.
//
// The place directory is stored in the nav file as a list of 
// place name strings.  Each nav area then contains an index
// into that directory, or zero if no place has been assigned to 
// that area.
//
class PlaceDirectory
{
public:
	typedef unsigned short IndexType;	// Loaded/Saved as UnsignedShort.  Change this and you'll have to version.

	PlaceDirectory( void );
	void Reset( void );
	bool IsKnown( Place place ) const;						/// return true if this place is already in the directory
	IndexType GetIndex( Place place ) const;				/// return the directory index corresponding to this Place (0 = no entry)
	void AddPlace( Place place );							/// add the place to the directory if not already known
	Place IndexToPlace( IndexType entry ) const;			/// given an index, return the Place
	void Save( ks::byte_writer &fileBuffer );					/// store the directory
	void Load( ks::byte_reader &fileBuffer, int version );		/// load the directory
	const std::vector< Place > *GetPlaces( void ) const
	{
		return &m_directory;
	}

	bool HasUnnamedPlaces( void ) const 
	{
		return m_hasUnnamedAreas;
	}

private:
	std::vector< Place > m_directory;
	bool m_hasUnnamedAreas;
};

extern PlaceDirectory placeDirectory;

// factory for creating the Navigation Mesh
extern CNavMesh *NavMeshFactory( void );

//--------------------------------------------------------------------------------------------------------------
//
// Function prototypes
//

extern void ApproachAreaAnalysisPrep( void );

extern void CleanupApproachAreaAnalysisPrep( void );

extern bool IsHeightDifferenceValid( float test, float other1, float other2, float other3 );

// This is the hash key type, but it could just as easily be and int or void *

//-----------------------------------------------------------------------------
// Purpose: the data objects of one type T by entity (CDataObjectAccessSystem holds one per
// DataObjectType_t). T is erased into its create/destroy functions: CEntityDataInstantiator::Make< T >().
//-----------------------------------------------------------------------------
class CEntityDataInstantiator
{
public:
	template < class T >
	static CEntityDataInstantiator *Make()
	{
		return new CEntityDataInstantiator(
			[]() -> void *
			{
				T *pObject = new T();
				// Zero-fill legacy POD data objects; types owning resources construct themselves
				if constexpr ( std::is_trivially_destructible_v<T> )
					V_memset( pObject, 0, sizeof( T ) );
				return pObject;
			},
			[]( void *pObject ) { delete static_cast< T * >( pObject ); } );
	}

	~CEntityDataInstantiator();

	void *GetDataObject( const CBaseEntity *instance )
	{
		auto it = m_HashTable.find( instance );
		if ( it != m_HashTable.end() )
		{
			return it->second.get();
		}

		return nullptr;
	}

	void *CreateDataObject( const CBaseEntity *instance )
	{
		// Create it if not already present
		auto [it, bInserted] = m_HashTable.try_emplace( instance, nullptr, m_pfnDestroy );
		if ( bInserted )
		{
			it->second.reset( m_pfnCreate() );
		}

		return it->second.get();
	}

	void DestroyDataObject( const CBaseEntity *instance )
	{
		m_HashTable.erase( instance );
	}

private:
	CEntityDataInstantiator( void *( *pfnCreate )(), void ( *pfnDestroy )( void * ) );

	void *( *m_pfnCreate )();
	void ( *m_pfnDestroy )( void * );
	std::unordered_map< const CBaseEntity *, std::unique_ptr< void, void ( * )( void * ) > > m_HashTable;
};





// Purpose: Expose things from GameInterface.cpp. Mostly the engine interfaces.


extern INetworkStringTable *g_pStringTableInfoPanel;

// Colors used for nav editing

//--------------------------------------------------------------------------------------------------------------

enum NavEditColor
{
	// Degenerate area colors
	NavDegenerateFirstColor = 0,
	NavDegenerateSecondColor,

	// Place painting color
	NavSamePlaceColor,
	NavDifferentPlaceColor,
	NavNoPlaceColor,

	// Normal colors
	NavSelectedColor,
	NavMarkedColor,
	NavNormalColor,
	NavCornerColor,
	NavBlockedByDoorColor,
	NavBlockedByFuncNavBlockerColor,

	// Hiding spot colors
	NavIdealSniperColor,
	NavGoodSniperColor,
	NavGoodCoverColor,
	NavExposedColor,
	NavApproachPointColor,

	// Connector colors
	NavConnectedTwoWaysColor,
	NavConnectedOneWayColor,
	NavConnectedContiguous,
	NavConnectedNonContiguous,

	// Editing colors
	NavCursorColor,
	NavSplitLineColor,
	NavCreationColor,
	NavInvalidCreationColor,
	NavGridColor,
	NavDragSelectionColor,

	// Nav attribute colors
	NavAttributeCrouchColor,
	NavAttributeJumpColor,
	NavAttributePreciseColor,
	NavAttributeNoJumpColor,
	NavAttributeStopColor,
	NavAttributeRunColor,
	NavAttributeWalkColor,
	NavAttributeAvoidColor,
	NavAttributeStairColor,
};

//--------------------------------------------------------------------------------------------------------------

void NavDrawLine( const Vector& from, const Vector& to, NavEditColor navColor );

void NavDrawTriangle( const Vector& point1, const Vector& point2, const Vector& point3, NavEditColor navColor );

void NavDrawFilledTriangle( const Vector& point1, const Vector& point2, const Vector& point3, NavEditColor navColor, bool dark );

void NavDrawHorizontalArrow( const Vector& from, const Vector& to, float width, NavEditColor navColor );

void NavDrawDashedLine( const Vector& from, const Vector& to, NavEditColor navColor );

void NavDrawVolume( const Vector &vMin, const Vector &vMax, int zMidline, NavEditColor navColor );

//--------------------------------------------------------------------------------------------------------------






class CFuncNavBlocker : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CFuncNavBlocker > m_kindStamp{ this };
	DECLARE_DATADESC();
	DECLARE_CLASS( CFuncNavBlocker, CBaseEntity );

public:
	void Spawn_Impl();
	void UpdateOnRemove_Impl( void );

	[[= ks::reflect::Input{ .name = "BlockNav", .type = FIELD_VOID } ]] void InputBlockNav( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "UnblockNav", .type = FIELD_VOID } ]] void InputUnblockNav( inputdata_t &inputdata );

	inline bool IsBlockingNav( int teamNumber ) const
	{
		if ( teamNumber == TEAM_ANY )
		{
			bool isBlocked = false;
			for ( int i=0; i<MAX_NAV_TEAMS; ++i )
			{
				isBlocked |= m_isBlockingNav[ i ];
			}

			return isBlocked;
		}

		teamNumber = teamNumber % MAX_NAV_TEAMS;
		return m_isBlockingNav[ teamNumber ];
	}

	int DrawDebugTextOverlays_Impl( void );

	bool operator()( CNavArea *area );	// functor that blocks areas in our extent

	static bool CalculateBlocked( bool *pResultByTeam, const Vector &vecMins, const Vector &vecMaxs );

private:

	void UpdateBlocked();

	static std::vector<CFuncNavBlocker *> gm_NavBlockers;

	void BlockNav( void );
	void UnblockNav( void );
	bool m_isBlockingNav[MAX_NAV_TEAMS];
	[[= ks::reflect::Key{ .name = "teamToBlock" } ]] int m_blockedTeamNumber;
	[[= ks::reflect::Key{ .name = "StartDisabled" } ]] bool m_bDisabled;
	Vector m_CachedMins, m_CachedMaxs;

};



class ShortestPathCost
{
public:
	float operator() ( CNavArea *area, CNavArea *fromArea, const CNavLadder *ladder, const CFuncElevator *elevator, float length )
	{
		if ( fromArea == nullptr )
		{
			// first area in path, no cost
			return 0.0f;
		}
		else
		{
			// compute distance traveled along path so far
			float dist;

			if ( ladder )
			{
				dist = ladder->m_length;
			}
			else if ( length > 0.0 )
			{
				dist = length;
			}
			else
			{
				dist = ( area->GetCenter() - fromArea->GetCenter() ).Length();
			}

			float cost = dist + fromArea->GetCostSoFar();

			// if this is a "crouch" area, add penalty
			if ( area->GetAttributes() & NAV_MESH_CROUCH )
			{
				const float crouchPenalty = 20.0f;		// 10
				cost += crouchPenalty * dist;
			}

			// if this is a "jump" area, add penalty
			if ( area->GetAttributes() & NAV_MESH_JUMP )
			{
				const float jumpPenalty = 5.0f;
				cost += jumpPenalty * dist;
			}

			// if this is a 'damaging' area (Fire for example), add penalty
			if ( area->IsDamaging() )
			{
				const float damagingPenalty = 100.0f;
				cost += damagingPenalty * dist;
			}

			return cost;
		}
	}
};

inline constexpr auto IGNORE_NAV_BLOCKERS = true;

// helper function
inline void AddAreaToOpenList( CNavArea *area, CNavArea *parent, const Vector &startPos, float maxRange )
{
	if (area == nullptr)
		return;

	if (!area->IsMarked())
	{
		area->Mark();
		area->SetTotalCost( 0.0f );
		area->SetParent( parent );

		if (maxRange > 0.0f)
		{
			// make sure this area overlaps range
			Vector closePos;
			area->GetClosestPointOnArea( startPos, &closePos );
			if ((closePos - startPos).AsVector2D().IsLengthLessThan( maxRange ))
			{
				// compute approximate distance along path to limit travel range, too
				float distAlong = parent->GetCostSoFar();
				distAlong += (area->GetCenter() - parent->GetCenter()).Length();
				area->SetCostSoFar( distAlong );

				// allow for some fudge due to large size areas
				if (distAlong <= 1.5f * maxRange)
					area->AddToOpenList();
			}
		}
		else
		{
			// infinite range
			area->AddToOpenList();
		}
	}
}

inline constexpr auto INCLUDE_INCOMING_CONNECTIONS = 0x1;

inline constexpr auto INCLUDE_BLOCKED_AREAS = 0x2;

inline constexpr auto EXCLUDE_OUTGOING_CONNECTIONS = 0x4;

inline constexpr auto EXCLUDE_ELEVATORS = 0x8;

template < typename Functor >
void SearchSurroundingAreas( CNavArea *startArea, const Vector &startPos, Functor &func, float maxRange = -1.0f, unsigned int options = 0, int teamID = TEAM_ANY )
{
	if (startArea == nullptr)
		return;

	CNavArea::MakeNewMarker();
	CNavArea::ClearSearchLists();

	startArea->AddToOpenList();
	startArea->SetTotalCost( 0.0f );
	startArea->SetCostSoFar( 0.0f );
	startArea->SetParent( nullptr );
	startArea->Mark();

	while( !CNavArea::IsOpenListEmpty() )
	{
		// get next area to check
		CNavArea *area = CNavArea::PopOpenList();

		// don't use blocked areas
		if ( area->IsBlocked( teamID ) && !(options & INCLUDE_BLOCKED_AREAS) )
			continue;

		// invoke functor on area
		if (func( area ))
		{
			// explore adjacent floor areas
			for( int dir=0; dir<NUM_DIRECTIONS; ++dir )
			{
				int count = area->GetAdjacentCount( (NavDirType)dir );
				for( int i=0; i<count; ++i )
				{
					CNavArea *adjArea = area->GetAdjacentArea( (NavDirType)dir, i );
					if ( options & EXCLUDE_OUTGOING_CONNECTIONS )
					{
						if ( !adjArea->IsConnected( area, NUM_DIRECTIONS ) )
						{
							continue;	// skip this outgoing connection
						}
					}
					
					AddAreaToOpenList( adjArea, area, startPos, maxRange );
				}
			}
			
			// potentially include areas that connect TO this area via a one-way link
			if (options & INCLUDE_INCOMING_CONNECTIONS)
			{
				for( int dir=0; dir<NUM_DIRECTIONS; ++dir )
				{
					const NavConnectVector *list = area->GetIncomingConnections( (NavDirType)dir );

					for ( NavConnect connect : *list )
					{
						AddAreaToOpenList( connect.area, area, startPos, maxRange );
					}
				}
			}

			// explore adjacent areas connected by ladders

			// check up ladders
			const NavLadderConnectVector *ladderList = area->GetLadders( CNavLadder::LADDER_UP );
			if (ladderList)
			{
				for ( const NavLadderConnect &ladderConnect : *ladderList )
				{
					const CNavLadder *ladder = ladderConnect.ladder;

					// do not use BEHIND connection, as its very hard to get to when going up a ladder
					AddAreaToOpenList( ladder->m_topForwardArea, area, startPos, maxRange );
					AddAreaToOpenList( ladder->m_topLeftArea, area, startPos, maxRange );
					AddAreaToOpenList( ladder->m_topRightArea, area, startPos, maxRange );
				}
			}

			// check down ladders
			ladderList = area->GetLadders( CNavLadder::LADDER_DOWN );
			if (ladderList)
			{
				for ( const NavLadderConnect &ladderConnect : *ladderList )
				{
					const CNavLadder *ladder = ladderConnect.ladder;

					AddAreaToOpenList( ladder->m_bottomArea, area, startPos, maxRange );
				}
			}
		}
	}
}

class ISearchSurroundingAreasFunctor
{
public:
	// return true if 'adjArea' should be included in the ongoing search
	bool ShouldSearch( CNavArea *adjArea, CNavArea *currentArea, float travelDistanceSoFar ) 
	{
		return !adjArea->IsBlocked( TEAM_ANY );
	}

	/**
	 * Collect adjacent areas to continue the search by calling 'IncludeInSearch' on each
	 */
	void IterateAdjacentAreas( CNavArea *area, CNavArea *priorArea, float travelDistanceSoFar ) 
	{
		// search adjacent outgoing connections
		for( int dir=0; dir<NUM_DIRECTIONS; ++dir )
		{
			int count = area->GetAdjacentCount( (NavDirType)dir );
			for( int i=0; i<count; ++i )
			{
				CNavArea *adjArea = area->GetAdjacentArea( (NavDirType)dir, i );

				if ( ShouldSearch( adjArea, area, travelDistanceSoFar ) )
				{
					IncludeInSearch( adjArea, area );
				}
			}
		}
	}

	// Invoked after the search has completed
	void PostSearch( void ) { }

	// consider 'area' in upcoming search steps
	void IncludeInSearch( CNavArea *area, CNavArea *priorArea ) 
	{
		if ( area == nullptr )
			return;

		if ( !area->IsMarked() )
		{
			area->Mark();
			area->SetTotalCost( 0.0f );
			area->SetParent( priorArea );

			// compute approximate travel distance from start area of search
			if ( priorArea )
			{
				float distAlong = priorArea->GetCostSoFar();
				distAlong += ( area->GetCenter() - priorArea->GetCenter() ).Length();
				area->SetCostSoFar( distAlong );
			}
			else
			{
				area->SetCostSoFar( 0.0f );
			}

			// adding an area to the open list also marks it
			area->AddToOpenList();
		}
	}
};

template < typename Functor >
inline void SearchSurroundingAreas( CNavArea *startArea, Functor &func )
{
	if ( startArea )
	{
		CNavArea::MakeNewMarker();
		CNavArea::ClearSearchLists();

		startArea->AddToOpenList();
		startArea->SetTotalCost( 0.0f );
		startArea->SetCostSoFar( 0.0f );
		startArea->SetParent( nullptr );
		startArea->Mark();

		std::vector< CNavArea * > adjVector;

		while( !CNavArea::IsOpenListEmpty() )
		{
			// get next area to check
			CNavArea *area = CNavArea::PopOpenList();

			if ( func( area, area->GetParent(), area->GetCostSoFar() ) )
			{
				func.IterateAdjacentAreas( area, area->GetParent(), area->GetCostSoFar() );
			}
			else
			{
				// search aborted
				break;
			}
		}
	}

	func.PostSearch();
}

class FarAwayFunctor
{
public:
	float operator() ( CNavArea *area, CNavArea *fromArea, const CNavLadder *ladder )
	{
		if (area == fromArea)
			return 9999999.9f;

		return 1.0f/(fromArea->GetCenter() - area->GetCenter()).Length();
	}
};

class FarAwayFromPositionFunctor 
{
public:
	FarAwayFromPositionFunctor( const Vector &pos ) : m_pos( pos )
	{
	}

	float operator() ( CNavArea *area, CNavArea *fromArea, const CNavLadder *ladder )
	{
		return 1.0f/(m_pos - area->GetCenter()).Length();
	}

private:
	const Vector &m_pos;
};

template< typename CostFunctor >
CNavArea *FindMinimumCostArea( CNavArea *startArea, CostFunctor &costFunc )
{
	const float minSize = 150.0f;

	// collect N low-cost areas of a decent size
	enum { NUM_CHEAP_AREAS = 32 };
	struct 
	{
		CNavArea *area;
		float cost;
	}
	cheapAreaSet[ NUM_CHEAP_AREAS ];
	int cheapAreaSetCount = 0;

	for ( CNavArea *area : TheNavAreas )
	{
		// skip the small areas
		if ( area->GetSizeX() < minSize || area->GetSizeY() < minSize)
			continue;

		// compute cost of this area

		// HPE_FIX[pfreese]: changed this to only pass three parameters, in accord with the two functors above
		float cost = costFunc( area, startArea, nullptr );

		if (cheapAreaSetCount < NUM_CHEAP_AREAS)
		{
			cheapAreaSet[ cheapAreaSetCount ].area = area;
			cheapAreaSet[ cheapAreaSetCount++ ].cost = cost;
		}
		else
		{
			// replace most expensive cost if this is cheaper
			int expensive = 0;
			for( int i=1; i<NUM_CHEAP_AREAS; ++i )
				if (cheapAreaSet[i].cost > cheapAreaSet[expensive].cost)
					expensive = i;

			if (cheapAreaSet[expensive].cost > cost)
			{
				cheapAreaSet[expensive].area = area;
				cheapAreaSet[expensive].cost = cost;
			}
		}
	}

	if (cheapAreaSetCount)
	{
		// pick one of the areas at random
		return cheapAreaSet[ RandomInt( 0, cheapAreaSetCount-1 ) ].area;
	}
	else
	{
		// degenerate case - no decent sized areas - pick a random area
		int numAreas = std::ssize( TheNavAreas );
		int which = RandomInt( 0, numAreas-1 );

		for ( CNavArea *area : TheNavAreas )
		{
			if (which-- == 0)
				return area;
		}

	}
	return cheapAreaSet[ RandomInt( 0, cheapAreaSetCount-1 ) ].area;
}








//--------------------------------------------------------------------------------------------------------------

bool IsPushableEntity( CBaseEntity *pEnt );

//--------------------------------------------------------------------------------------------------------------
bool IsBreakableEntity( CBaseEntity *pEnt );
