#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

import ks.core.basetypes;
import ks.core.types;
import ks.math.aabb;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.vector;
import ks.platform;
#include "basehandle.h"
import std;
#include "bspflags.h"

class IHandleEntity;
struct Ray_t;
class CGameTrace;
typedef CGameTrace trace_t;
class ICollideable;
class ITraceListData;
class CPhysCollide;
struct virtualmeshlist_t;
struct studiohdr_t;
class CCommand;
class CAsyncOcclusionQuery;

//-----------------------------------------------------------------------------
// The standard trace filter... NOTE: Most normal traces inherit from CTraceFilter!!!
//-----------------------------------------------------------------------------
enum TraceType_t
{
	TRACE_EVERYTHING = 0,
	TRACE_WORLD_ONLY,				// NOTE: This does *not* test static props!!!
	TRACE_ENTITIES_ONLY,			// NOTE: This version will *not* test static props
	TRACE_EVERYTHING_FILTER_PROPS,	// NOTE: This version will pass the IHandleEntity for props through the filter, unlike all other filters
};

//-----------------------------------------------------------------------------
// A trace filter: any object with ShouldHitEntity( IHandleEntity *, int ) and GetTraceType().
// Filters are plain classes (no common base); a derived filter's ShouldHitEntity hides its base's.
template < class T >
concept TraceFilterObject = requires( T &t, IHandleEntity *e, int m )
{
	{ t.ShouldHitEntity( e, m ) } -> std::convertible_to< bool >;
	{ t.GetTraceType() } -> std::convertible_to< TraceType_t >;
};

//-----------------------------------------------------------------------------
// What the trace functions take: the filter's trace type and its ShouldHitEntity as a non-owning
// std::function_ref. Pass a pointer to a filter object (its ShouldHitEntity is the one of the pointer's
// static type, so pass the filter as its own type, never through a base pointer; null hits everything),
// or a trace type and a callable lvalue. The filter must outlive the view.
//   auto hit = [&]( IHandleEntity *pEnt, int contentsMask ) { return ...; };
//   enginetrace->TraceRay( ray, mask, TraceFilterView( TRACE_EVERYTHING, hit ), &tr );
//-----------------------------------------------------------------------------
class TraceFilterView
{
public:
	using HitFn = std::function_ref< bool( IHandleEntity *, int ) >;

	TraceFilterView( std::nullptr_t ) {}

	template < TraceFilterObject T >
	TraceFilterView( T *pFilter )
		: m_Hit( pFilter ? HitFn( std::cw< &T::ShouldHitEntity >, *pFilter ) : HitFn( std::cw< &TraceFilterView::HitEverything > ) ),
		  m_Type( pFilter ? TraceType_t( pFilter->GetTraceType() ) : TRACE_EVERYTHING ),
		  m_bFilters( pFilter != nullptr )
	{
	}

	// A callable bool( IHandleEntity *, int ) and the trace type it stands for
	template < class F > requires std::is_invocable_r_v< bool, F &, IHandleEntity *, int >
	TraceFilterView( TraceType_t type, F &fn ) : m_Hit( fn ), m_Type( type ), m_bFilters( true ) {}

	bool ShouldHitEntity( IHandleEntity *pEntity, int contentsMask ) const { return m_Hit( pEntity, contentsMask ); }
	TraceType_t GetTraceType() const { return m_Type; }

	// false for the null filter (which hits everything)
	explicit operator bool() const { return m_bFilters; }

private:
	static bool HitEverything( IHandleEntity *, int ) { return true; }

	HitFn			m_Hit{ std::cw< &TraceFilterView::HitEverything > };
	TraceType_t		m_Type = TRACE_EVERYTHING;
	bool			m_bFilters = false;
};

struct OcclusionTestResults_t
{
	VectorAligned vEndMin, vEndMax; // the bounding box enclosing the end of the occlusion test, to be used to extend the bounding box of an object shadow 
};

//-----------------------------------------------------------------------------
// Classes are expected to inherit these + implement the ShouldHitEntity method
//-----------------------------------------------------------------------------

// This is the one most normal traces will inherit from
class CTraceFilter
{
public:
	TraceType_t	GetTraceType() const
	{
		return TRACE_EVERYTHING;
	}
};

class CTraceFilterEntitiesOnly
{
public:
	TraceType_t	GetTraceType() const
	{
		return TRACE_ENTITIES_ONLY;
	}
};


//-----------------------------------------------------------------------------
// Classes need not inherit from these
//-----------------------------------------------------------------------------
class CTraceFilterWorldOnly
{
public:
	bool ShouldHitEntity( IHandleEntity *pServerEntity, int contentsMask )
	{
		return false;
	}
	TraceType_t	GetTraceType() const
	{
		return TRACE_WORLD_ONLY;
	}
};

class CTraceFilterWorldAndPropsOnly
{
public:
	bool ShouldHitEntity( IHandleEntity *pServerEntity, int contentsMask )
	{
		return false;
	}
	TraceType_t	GetTraceType() const
	{
		return TRACE_EVERYTHING;
	}
};

class CTraceFilterHitAll : public CTraceFilter
{
public:
	bool ShouldHitEntity( IHandleEntity *pServerEntity, int contentsMask )
	{ 
		return true; 
	}
};


enum DebugTraceCounterBehavior_t
{
	kTRACE_COUNTER_SET = 0,
	kTRACE_COUNTER_INC,
};


struct BrushSideInfo_t
{
	cplane_t plane;			// The plane of the brush side
	unsigned short bevel;	// Bevel plane?
	unsigned short thin;	// Thin?
};

//something we can easily create on the stack while easily maintaining our data release contract with IEngineTrace
class CBrushQuery
{
public:
	CBrushQuery( void )
	{
		m_iCount = 0;
		m_pBrushes = nullptr;
		m_iMaxBrushSides = 0;
		m_pReleaseFunc = nullptr;
		m_pData = nullptr;
	}		
	~CBrushQuery( void )
	{
		ReleasePrivateData();
	}
	void ReleasePrivateData( void )
	{
		if( m_pReleaseFunc )
		{
			m_pReleaseFunc( this );
		}

		m_iCount = 0;
		m_pBrushes = nullptr;
		m_iMaxBrushSides = 0;
		m_pReleaseFunc = nullptr;
		m_pData = nullptr;
	}

	inline int Count( void ) const { return m_iCount; }
	inline uint32 *Base( void ) { return m_pBrushes; }
	inline uint32 operator[]( int iIndex ) const { return m_pBrushes[iIndex]; }	
	inline uint32 GetBrushNumber( int iIndex ) const { return m_pBrushes[iIndex]; }	

	//maximum number of sides of any 1 brush in the query results
	inline int MaxBrushSides( void ) const { return m_iMaxBrushSides; }

protected:
	int m_iCount;
	uint32 *m_pBrushes;
	int m_iMaxBrushSides; 
	void (*m_pReleaseFunc)(CBrushQuery *); //release function is almost always in a different dll than calling code
	void *m_pData;
};

//-----------------------------------------------------------------------------
// Interface the engine exposes to the game DLL
//-----------------------------------------------------------------------------
class IEngineTrace
{
public:
	enum class kind_t : unsigned char { server, client };
	explicit IEngineTrace( kind_t kind ) : m_kind( kind ) {}
	IEngineTrace( const IEngineTrace & ) = delete;
	IEngineTrace &operator=( const IEngineTrace & ) = delete;

	// Returns the contents mask + entity at a particular world-space position
	int		GetPointContents( const Vector &vecAbsPosition, int contentsMask = MASK_ALL, IHandleEntity** ppEntity = nullptr );
	
	// Returns the contents mask of the world only @ the world-space position (static props are ignored)
	int		GetPointContents_WorldOnly( const Vector &vecAbsPosition, int contentsMask = MASK_ALL );

	// Get the point contents, but only test the specific entity. This works
	// on static props and brush models.
	//
	// If the entity isn't a static prop or a brush model, it returns CONTENTS_EMPTY and sets
	// bFailed to true if bFailed is non-null.
	int		GetPointContents_Collideable( ICollideable *pCollide, const Vector &vecAbsPosition );

	// Traces a ray against a particular entity
	void	ClipRayToEntity( const Ray_t &ray, unsigned int fMask, IHandleEntity *pEnt, trace_t *pTrace );

	// Traces a ray against a particular entity
	void	ClipRayToCollideable( const Ray_t &ray, unsigned int fMask, ICollideable *pCollide, trace_t *pTrace );

	// A version that simply accepts a ray (can work as a traceline or tracehull)
	void	TraceRay( const Ray_t &ray, unsigned int fMask, TraceFilterView pTraceFilter, trace_t *pTrace );

	// A version that sets up the leaf and entity lists and allows you to pass those in for collision.
	void	SetupLeafAndEntityListRay( const Ray_t &ray, ITraceListData *pTraceData );
	void    SetupLeafAndEntityListBox( const Vector &vecBoxMin, const Vector &vecBoxMax, ITraceListData *pTraceData );
	void	TraceRayAgainstLeafAndEntityList( const Ray_t &ray, ITraceListData *pTraceData, unsigned int fMask, TraceFilterView pTraceFilter, trace_t *pTrace );

	// A version that sweeps a collideable through the world
	// abs start + abs end represents the collision origins you want to sweep the collideable through
	// vecAngles represents the collision angles of the collideable during the sweep
	void	SweepCollideable( ICollideable *pCollide, const Vector &vecAbsStart, const Vector &vecAbsEnd, 
		const QAngle &vecAngles, unsigned int fMask, TraceFilterView pTraceFilter, trace_t *pTrace );

	// Enumerates over all entities along a ray
	// If triggers == true, it enumerates all triggers along a ray
	// pEnumerator: any object with bool EnumEntity( IHandleEntity * )
	template < class T > requires requires( T &t, IHandleEntity *e ) { { t.EnumEntity( e ) } -> std::convertible_to< bool >; }
	void	EnumerateEntities( const Ray_t &ray, bool triggers, T *pEnumerator )
	{ EnumerateEntities( ray, triggers, std::function_ref< bool( IHandleEntity * ) >( [pEnumerator]( IHandleEntity *e ) { return pEnumerator->EnumEntity( e ); } ) ); }
	void	EnumerateEntities( const Ray_t &ray, bool triggers, std::function_ref< bool( IHandleEntity * ) > fn );

	// Same thing, but enumerate entitys within a box
	template < class T > requires requires( T &t, IHandleEntity *e ) { { t.EnumEntity( e ) } -> std::convertible_to< bool >; }
	void	EnumerateEntities( const Vector &vecAbsMins, const Vector &vecAbsMaxs, T *pEnumerator )
	{ EnumerateEntities( vecAbsMins, vecAbsMaxs, std::function_ref< bool( IHandleEntity * ) >( [pEnumerator]( IHandleEntity *e ) { return pEnumerator->EnumEntity( e ); } ) ); }
	void	EnumerateEntities( const Vector &vecAbsMins, const Vector &vecAbsMaxs, std::function_ref< bool( IHandleEntity * ) > fn );

	// Convert a handle entity to a collideable.  Useful inside enumer
	ICollideable *GetCollideable( IHandleEntity *pEntity );

	// HACKHACK: Temp for performance measurments
	int GetStatByIndex( int index, bool bClear );


	//finds brushes in an AABB, prone to some false positives
	void GetBrushesInAABB( const Vector &vMins, const Vector &vMaxs, CBrushQuery &BrushQuery, int iContentsMask = 0xFFFFFFFF, int cmodelIndex = 0 );

	//Creates a CPhysCollide out of all displacements wholly or partially contained in the specified AABB
	CPhysCollide* GetCollidableFromDisplacementsInAABB( const Vector& vMins, const Vector& vMaxs );

	// gets the number of displacements in the world
	int GetNumDisplacements( );

	// gets a specific diplacement mesh
	void GetDisplacementMesh( int nIndex, virtualmeshlist_t *pMeshTriList );
	
	//retrieve brush planes and contents, returns zero if the brush doesn't exist, 
	//returns positive number of sides filled out if the array can hold them all, negative number of slots needed to hold info if the array is too small
	int GetBrushInfo( int iBrush, int &ContentsOut, BrushSideInfo_t *pBrushSideInfoOut, int iBrushSideInfoArraySize );

	bool PointOutsideWorld( const Vector &ptTest ); //Tests a point to see if it's outside any playable area

	// Walks bsp to find the leaf containing the specified point
	int GetLeafContainingPoint( const Vector &ptTest );

	ITraceListData *AllocTraceListData();
	void FreeTraceListData(ITraceListData *);

	/// Used only in debugging: get/set/clear/increment the trace debug counter. See comment below for details.
	int GetSetDebugTraceCounter( int value, DebugTraceCounterBehavior_t behavior );

	//Similar to GetCollidableFromDisplacementsInAABB(). But returns the intermediate mesh data instead of a collideable
	int GetMeshesFromDisplacementsInAABB( const Vector& vMins, const Vector& vMaxs, virtualmeshlist_t *pOutputMeshes, int iMaxOutputMeshes );

	void GetBrushesInCollideable( ICollideable *pCollideable, CBrushQuery &BrushQuery );

	bool IsFullyOccluded( int nOcclusionKey, const AABB_t &aabb1, const AABB_t &aabb2, const Vector &vShadow );

	void SuspendOcclusionTests();
	void ResumeOcclusionTests();
	class CAutoSuspendOcclusionTests
	{
		IEngineTrace *m_pEngineTrace;
	public:
		CAutoSuspendOcclusionTests( IEngineTrace *pEngineTrace ) : m_pEngineTrace( pEngineTrace ) { pEngineTrace->SuspendOcclusionTests(); }
		~CAutoSuspendOcclusionTests() { m_pEngineTrace->ResumeOcclusionTests(); }
	};

	void FlushOcclusionQueries();

	// Server / client specific parts, selected by m_kind
	ICollideable *HandleEntityToCollideable( IHandleEntity *pHandleEntity );
	ICollideable *GetWorldCollideable();
	const char *GetDebugName( IHandleEntity *pHandleEntity );
	void SetTraceEntity( ICollideable *pCollideable, trace_t *pTrace );
	int SpatialPartitionMask() const;
	int SpatialPartitionTriggerMask() const;

	// Figure out point contents for entities at a particular position
	int EntityContents( const Vector &vecAbsPosition );
	bool ShouldPerformCustomRayTest( const Ray_t& ray, ICollideable *pCollideable ) const;
	bool ClipRayToCustom( const Ray_t& ray, unsigned int fMask, ICollideable *pCollideable, trace_t* pTrace );
	bool ClipRayToVPhysics( const Ray_t &ray, unsigned int fMask, ICollideable *pCollideable, studiohdr_t *pStudioHdr, trace_t *pTrace );
	bool ClipRayToHitboxes( const Ray_t& ray, unsigned int fMask, ICollideable *pCollideable, trace_t* pTrace );
	bool ClipRayToBSP( const Ray_t &ray, unsigned int fMask, ICollideable *pCollideable, trace_t *pTrace );
	bool ClipRayToBBox( const Ray_t &ray, unsigned int fMask, ICollideable *pCollideable, trace_t *pTrace );
	bool ClipRayToOBB( const Ray_t &ray, unsigned int fMask, ICollideable *pEntity, trace_t *pTrace );
	bool ClipTraceToTrace( trace_t &clipTrace, trace_t *pFinalTrace );

	enum { TRACE_STAT_COUNTER_TRACERAY = 0, TRACE_STAT_COUNTER_POINTCONTENTS, TRACE_STAT_COUNTER_ENUMERATE, NUM_TRACE_STAT_COUNTER };
	int m_traceStatCounters[NUM_TRACE_STAT_COUNTER];
	int m_nOcclusionTestsSuspended = 0;
	// Note: occlusion key MUST be evenly distributed for this to work well. Fortunately, it's just player ids, they're distributed perfectly well
	std::unordered_map< int, CAsyncOcclusionQuery* > m_OcclusionQueryMap; // std::hash<int> is the identity

	friend void RayBench( const CCommand &args );
	friend void RayBatchBench( const CCommand &args );

protected:
	kind_t m_kind;
};

/// IEngineTrace::GetSetDebugTraceCounter
/// SET to a negative number to disable. SET to a positive number to reset the counter; it'll tick down by
/// one for each trace, and break into the debugger on hitting zero. INC lets you add or subtract from the 
/// counter. In each case it will return the value of the counter BEFORE you set or incremented it. INC 0 
/// to query.  This end-around approach is necessary for security: because only the engine knows when we
/// are in a trace, and only the server knows when we are in a think, data must somehow be shared between
/// them. Simply returning a pointer to an address inside the engine in a retail build is unacceptable,
/// and in the PC there is no way to distinguish between retail and non-retail builds at compile time
/// (there is no #define for it).
/// This may seem redundant with the VPROF_INCREMENT_COUNTER( "TraceRay" ), but it's not, because while
/// that's readable across DLLs, there's no way to trap on its exceeding a certain value, nor can we reset
/// it for each think. 
