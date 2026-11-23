#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

import std;
import ks.math.compressed_vector;
import ks.math.vector;
import ks.platform;
import ks.core.basetypes;
import ks.core.dbg;
import ks.core.threadtools;
import ks.core.tslist;
#include "chain_pool.h"

//-----------------------------------------------------------------------------
// forward declarations
//-----------------------------------------------------------------------------

struct Ray_t;
class IHandleEntity;



//-----------------------------------------------------------------------------
// These are the various partition lists. Note some are server only, some
// are client only
//-----------------------------------------------------------------------------

enum
{
	PARTITION_ENGINE_SOLID_EDICTS		= (1 << 0),		// every edict_t that isn't SOLID_TRIGGER or SOLID_NOT (and static props)
	PARTITION_ENGINE_TRIGGER_EDICTS		= (1 << 1),		// every edict_t that IS SOLID_TRIGGER
	PARTITION_CLIENT_SOLID_EDICTS		= (1 << 2),
	PARTITION_CLIENT_RESPONSIVE_EDICTS	= (1 << 3),		// these are client-side only objects that respond to being forces, etc.
	PARTITION_ENGINE_NON_STATIC_EDICTS	= (1 << 4),		// everything in solid & trigger except the static props, includes SOLID_NOTs
	PARTITION_CLIENT_STATIC_PROPS		= (1 << 5),
	PARTITION_ENGINE_STATIC_PROPS		= (1 << 6),
	PARTITION_CLIENT_NON_STATIC_EDICTS	= (1 << 7),		// everything except the static props
	PARTITION_CLIENT_TRIGGER_ENTITIES   = (1 << 8),		// client side prediction related triggers
	PARTITION_CLIENT_IK_ATTACHMENT	    = (1 << 9),		// Can be used as an IK attachment
	PARTITION_ENGINE_PUSHABLE			= (1 << 10),	// everything with a movetype that can be pushed by MOVETYPE_PUSH ents
};

// Use this to look for all client edicts.
inline constexpr auto PARTITION_ALL_CLIENT_EDICTS = (		 	PARTITION_CLIENT_NON_STATIC_EDICTS |	 	PARTITION_CLIENT_STATIC_PROPS |			 	PARTITION_CLIENT_RESPONSIVE_EDICTS |	 	PARTITION_CLIENT_SOLID_EDICTS |			 	PARTITION_CLIENT_TRIGGER_ENTITIES  	);


// These are the only handles in the spatial partition that the game is controlling (everything but static props)
// These masks are used to handle updating the dirty spatial partition list in each game DLL
inline constexpr auto PARTITION_CLIENT_GAME_EDICTS = (PARTITION_ALL_CLIENT_EDICTS & ~PARTITION_CLIENT_STATIC_PROPS);
inline constexpr auto PARTITION_SERVER_GAME_EDICTS = (PARTITION_ENGINE_SOLID_EDICTS|PARTITION_ENGINE_TRIGGER_EDICTS|PARTITION_ENGINE_NON_STATIC_EDICTS);

//-----------------------------------------------------------------------------
// Clients that want to know about all elements within a particular
// volume must inherit from this
//-----------------------------------------------------------------------------

enum IterationRetval_t
{
	ITERATION_CONTINUE = 0,
	ITERATION_STOP,
};


typedef unsigned short SpatialPartitionHandle_t;

// A combination of the PARTITION_ flags above.
typedef int SpatialPartitionListMask_t;	

typedef int SpatialTempHandle_t;


//-----------------------------------------------------------------------------
// Any search in the ISpatialPartition must use this to filter out entities it doesn't want.
// You're forced to use listMasks because it can filter by listMasks really fast. Any other
// filtering can be done by EnumElement.
//-----------------------------------------------------------------------------

// The enumeration callback: a lambda (or any callable) passed to the ISpatialPartition::EnumerateElements*
// functions, or an object with EnumElement( IHandleEntity * ) through their pointer overloads.
using PartitionEnumFn = std::function_ref< IterationRetval_t( IHandleEntity *pHandleEntity ) >;


//-----------------------------------------------------------------------------
// Installs a callback to call right before a spatial partition query occurs
//-----------------------------------------------------------------------------
// A non-owning, optional handle to any object with (public)
//	void OnPreQuery( SpatialPartitionListMask_t listMask );
//	void OnPostQuery( SpatialPartitionListMask_t listMask );
// Two handles are equal when they refer to the same object.
class IPartitionQueryCallback
{
public:
	IPartitionQueryCallback() = default;
	IPartitionQueryCallback( std::nullptr_t ) {}

	template < class T >
		requires ( !std::is_same_v< std::remove_cv_t< T >, IPartitionQueryCallback > )
	IPartitionQueryCallback( T *pCallback )
	{
		if ( !pCallback )
			return;
		m_pCallback = pCallback;
		m_pfnOnPreQuery = []( void *p, SpatialPartitionListMask_t listMask ) { static_cast< T * >( p )->OnPreQuery( listMask ); };
		m_pfnOnPostQuery = []( void *p, SpatialPartitionListMask_t listMask ) { static_cast< T * >( p )->OnPostQuery( listMask ); };
	}

	explicit operator bool() const { return m_pCallback != nullptr; }
	bool operator==( const IPartitionQueryCallback &other ) const { return m_pCallback == other.m_pCallback; }

	void OnPreQuery( SpatialPartitionListMask_t listMask ) const { m_pfnOnPreQuery( m_pCallback, listMask ); }
	void OnPostQuery( SpatialPartitionListMask_t listMask ) const { m_pfnOnPostQuery( m_pCallback, listMask ); }

private:
	void *m_pCallback = nullptr;
	void ( *m_pfnOnPreQuery )( void *, SpatialPartitionListMask_t ) = nullptr;
	void ( *m_pfnOnPostQuery )( void *, SpatialPartitionListMask_t ) = nullptr;
};


//-----------------------------------------------------------------------------
// This is the spatial partition manager, groups objects into buckets
//-----------------------------------------------------------------------------
enum
{
	PARTITION_INVALID_HANDLE = (SpatialPartitionHandle_t)~0
};


class CVoxelHash;
class CIntersectSweptBox;

class ISpatialPartition
{
public:
	ISpatialPartition();
	~ISpatialPartition();
	ISpatialPartition( const ISpatialPartition& ) = delete;
	ISpatialPartition& operator=( const ISpatialPartition& ) = delete;

	// Create/destroy a handle for this dude in our system. Destroy
	// will also remove it from all lists it happens to be in
	SpatialPartitionHandle_t CreateHandle( IHandleEntity *pHandleEntity );

	// A fast method of creating a handle + inserting into the tree in the right place
	SpatialPartitionHandle_t CreateHandle( IHandleEntity *pHandleEntity,
		SpatialPartitionListMask_t listMask, const Vector& mins, const Vector& maxs ); 

	void DestroyHandle( SpatialPartitionHandle_t handle );

	// Adds, removes an handle from a particular spatial partition list
	// There can be multiple partition lists; each has a unique id
	void Insert( SpatialPartitionListMask_t listMask, 
		SpatialPartitionHandle_t handle );
	void Remove( SpatialPartitionListMask_t listMask, 
		SpatialPartitionHandle_t handle );

	// Same as calling Remove() then Insert(). For performance-sensitive areas where you want to save a call.
	void RemoveAndInsert( SpatialPartitionListMask_t removeMask, SpatialPartitionListMask_t insertMask, 
		SpatialPartitionHandle_t handle );

	// This will remove a particular handle from all lists
	void Remove( SpatialPartitionHandle_t handle );

	// Call this when an entity moves...
	void ElementMoved( SpatialPartitionHandle_t handle, 
		const Vector& mins, const Vector& maxs );

	// A fast method to insert + remove a handle from the tree...
	// This is used to suppress collision of a single model..
	SpatialTempHandle_t HideElement( SpatialPartitionHandle_t handle );
	void UnhideElement( SpatialPartitionHandle_t handle, SpatialTempHandle_t tempHandle );
	
	// Installs callbacks to get called right before a query occurs
	void InstallQueryCallback( IPartitionQueryCallback pCallback );
	void RemoveQueryCallback( IPartitionQueryCallback pCallback );

	// Gets all entities in a particular volume...
	// if coarseTest == true, it'll return all elements that are in
	// spatial partitions that intersect the box
	// if coarseTest == false, it'll return only elements that truly intersect
	void EnumerateElementsInBox(
		SpatialPartitionListMask_t listMask,  
		const Vector& mins, 
		const Vector& maxs, 
		bool coarseTest, 
		PartitionEnumFn pIterator 
		);

	void EnumerateElementsInSphere(
		SpatialPartitionListMask_t listMask, 
		const Vector& origin, 
		float radius, 
		bool coarseTest, 
		PartitionEnumFn pIterator 
		);

	void EnumerateElementsAlongRay(
		SpatialPartitionListMask_t listMask, 
		const Ray_t& ray, 
		bool coarseTest, 
		PartitionEnumFn pIterator 
		);

	void EnumerateElementsAtPoint( 
		SpatialPartitionListMask_t listMask, 
		const Vector& pt, 
		bool coarseTest, 
		PartitionEnumFn pIterator
		);

	// Any object with IterationRetval_t EnumElement( IHandleEntity * ) can be passed by pointer too.
#define KS_PE_REQ requires requires( T &t, IHandleEntity *e ) { { t.EnumElement( e ) } -> std::convertible_to< IterationRetval_t >; }
	template < class T > KS_PE_REQ
	void EnumerateElementsInBox( SpatialPartitionListMask_t listMask, const Vector& mins, const Vector& maxs, bool coarseTest, T *pIterator )
	{ EnumerateElementsInBox( listMask, mins, maxs, coarseTest, PartitionEnumFn( [pIterator]( IHandleEntity *e ) { return pIterator->EnumElement( e ); } ) ); }
	template < class T > KS_PE_REQ
	void EnumerateElementsInSphere( SpatialPartitionListMask_t listMask, const Vector& origin, float radius, bool coarseTest, T *pIterator )
	{ EnumerateElementsInSphere( listMask, origin, radius, coarseTest, PartitionEnumFn( [pIterator]( IHandleEntity *e ) { return pIterator->EnumElement( e ); } ) ); }
	template < class T > KS_PE_REQ
	void EnumerateElementsAlongRay( SpatialPartitionListMask_t listMask, const Ray_t& ray, bool coarseTest, T *pIterator )
	{ EnumerateElementsAlongRay( listMask, ray, coarseTest, PartitionEnumFn( [pIterator]( IHandleEntity *e ) { return pIterator->EnumElement( e ); } ) ); }
	template < class T > KS_PE_REQ
	void EnumerateElementsAtPoint( SpatialPartitionListMask_t listMask, const Vector& pt, bool coarseTest, T *pIterator )
	{ EnumerateElementsAtPoint( listMask, pt, coarseTest, PartitionEnumFn( [pIterator]( IHandleEntity *e ) { return pIterator->EnumElement( e ); } ) ); }
#undef KS_PE_REQ

	// For debugging.... suppress queries on particular lists
	void SuppressLists( SpatialPartitionListMask_t nListMask, bool bSuppress );
	SpatialPartitionListMask_t GetSuppressedLists();

	void RenderAllObjectsInTree( float flTime );
	void RenderObjectsInPlayerLeafs( const Vector &vecPlayerMin, const Vector &vecPlayerMax, float flTime );
	void RenderLeafsForRayTraceStart( float flTime ) {}
	void RenderLeafsForRayTraceEnd( void ) {}
	void RenderLeafsForHullTraceStart( float flTime ) {}
	void RenderLeafsForHullTraceEnd( void ) {}
	void RenderLeafsForBoxStart( float flTime ) {}
	void RenderLeafsForBoxEnd( void ) {}
	void RenderLeafsForSphereStart( float flTime ) {}
	void RenderLeafsForSphereEnd( void ) {}

	void RenderObjectsInBox( const Vector &vecMin, const Vector &vecMax, float flTime );
	void RenderObjectsInSphere( const Vector &vecCenter, float flRadius, float flTime );
	void RenderObjectsAlongRay( const Ray_t& ray, float flTime );

	void ReportStats( const char *pFileName );

	//-------------------------------------------------------------------------
	// Implementation (spatialpartition.cpp). Nested to keep these names out of game code.
	//-------------------------------------------------------------------------
	void Init( const Vector& worldmin, const Vector& worldmax );
	void Shutdown();
	void DrawDebugOverlays();

	static constexpr int MAX_QUERY_CALLBACK = 3;

	enum PartitionTrees_t
	{
		CLIENT_TREE,
		SERVER_TREE,
		NUM_TREES,
	};

	union Voxel_t
	{
		struct
		{
			unsigned int x:11;
			unsigned int y:11;
			unsigned int z:10;
		} bitsVoxel;
		unsigned int uiVoxel;  
	};

	enum EntityInfoFlags_t
	{
		ENTITY_HIDDEN	=	( 1 << 0 ),
		IN_CLIENT_TREE	=	( 1 << 1 ),
		IN_SERVER_TREE	=	( 1 << 2 ),
	};

	struct EntityInfo_t
	{
		Vector						m_vecMin;			// Min/Max of entity
		Voxel_t						m_voxelMin;
		Vector						m_vecMax;
		Voxel_t						m_voxelMax;
		IHandleEntity *				m_pHandleEntity;	// Entity handle.
		unsigned short				m_fList;			// Which lists is it in?
		uint8						m_flags;
		char						m_nLevel[NUM_TREES];	// Which level voxel tree is it in?
		unsigned short				m_nVisitBit[NUM_TREES];
		int							m_iLeafList[NUM_TREES];	// Head of the entity's leaf chain in the leaf pool (m_aLeafList).
	};

	struct LeafListData_t
	{
		std::pair< const unsigned int, int >	*m_pVoxel;	// Voxel the entity is in (nodes are stable).
		int						m_iEntity;	// Entity list index for voxel
	};

	typedef ks::chain_pool< LeafListData_t, int >	CLeafList;
	typedef std::vector< bool > CPartitionVisits;

	class CVoxelTree
	{
	public:
		// constructor, destructor
		CVoxelTree();
		~CVoxelTree();

		// Inherited from ISpatialPartition
		void Init(  ISpatialPartition *pOwner, int iTree, const Vector& worldmin, const Vector& worldmax );

		void ElementMoved( SpatialPartitionHandle_t handle, const Vector& mins, const Vector& maxs );
		void EnumerateElementsInBox( SpatialPartitionListMask_t listMask, const Vector& mins, const Vector& maxs, bool coarseTest, PartitionEnumFn pIterator );
		void EnumerateElementsInSphere( SpatialPartitionListMask_t listMask, const Vector& origin, float radius, bool coarseTest, PartitionEnumFn pIterator );
		void EnumerateElementsAlongRay( SpatialPartitionListMask_t listMask, const Ray_t& ray, bool coarseTest, PartitionEnumFn pIterator );
		void EnumerateElementsAtPoint( SpatialPartitionListMask_t listMask, const Vector& pt, bool coarseTest, PartitionEnumFn pIterator );

		void RenderAllObjectsInTree( float flTime );
		void RenderObjectsInPlayerLeafs( const Vector &vecPlayerMin, const Vector &vecPlayerMax, float flTime );

		void ReportStats( const char *pFileName );
		void DrawDebugOverlays();

		EntityInfo_t &EntityInfo( SpatialPartitionHandle_t hPartition );
		CLeafList &LeafList();

		int GetTreeId() const;

		CPartitionVisits *BeginVisit();
		CPartitionVisits *GetVisits();
		void EndVisit( CPartitionVisits * );

		// Shut down the allocated memory
		void Shutdown( void );

		// Insert into the appropriate tree
		void InsertIntoTree( SpatialPartitionHandle_t hPartition, const Vector& mins, const Vector& maxs, bool bReinsert );

		// Remove from appropriate tree
		void RemoveFromTree( SpatialPartitionHandle_t hPartition );
		void UpdateListMask( SpatialPartitionHandle_t hPartition );

		void LockForWrite()		{ m_lock.LockForWrite(); }
		void UnlockWrite()		{ m_lock.UnlockWrite(); }

		void LockForRead()		{ m_lock.LockForRead(); }
		void UnlockRead()		{ m_lock.UnlockRead(); }

		// Ray casting
		bool EnumerateElementsAlongRay_Ray( SpatialPartitionListMask_t listMask, const Ray_t &ray, const Vector &vecInvDelta, const Vector &vecEnd, PartitionEnumFn pIterator );
		bool EnumerateElementsAlongRay_ExtrudedRay( SpatialPartitionListMask_t listMask, 
			const Ray_t &ray, const Vector &vecInvDelta, const Vector &vecEnd, PartitionEnumFn pIterator );

		bool EnumerateRayStartVoxels( SpatialPartitionListMask_t listMask, PartitionEnumFn pIterator, CIntersectSweptBox &intersectSweptBox, int voxelBounds[4][2][3] );

		// Purpose:
		void ComputeSweptRayBounds( const Ray_t &ray, const Vector &vecStartMin, const Vector &vecStartMax, Vector *pVecMin, Vector *pVecMax );

	public:

		int									m_nLevelCount;
		CVoxelHash*							m_pVoxelHash;
		CLeafList							m_aLeafList;								// Pool - chain of leaves per entity (head in EntityInfo_t::m_iLeafList).
		int									m_TreeId;
		CPartitionVisits *                  m_pVisits[MAX_THREADS_SUPPORTED];
		ISpatialPartition *					m_pOwner;
		std::vector< unsigned short >			m_AvailableVisitBits;
		unsigned short						m_nNextVisitBit;
		CTSPool<CPartitionVisits>			m_FreeVisits;
		CThreadSpinRWLock					m_lock;
	};

	// Gets entity info (for enumerations).
	EntityInfo_t &EntityInfo( SpatialPartitionHandle_t hPartition );

	void InsertIntoTree( SpatialPartitionHandle_t hPartition, const Vector& mins, const Vector& maxs );
	void RemoveFromTree( SpatialPartitionHandle_t hPartition );

	CVoxelTree * VoxelTree( SpatialPartitionListMask_t listMask );
	CVoxelTree * VoxelTreeForHandle( SpatialPartitionHandle_t handle );

	void UpdateListMask( SpatialPartitionHandle_t hPartition, uint16 nListMask );
	// Invokes the pre-query callbacks.
	void InvokeQueryCallbacks( SpatialPartitionListMask_t listMask, bool = false );

	// Entity info per handle. Storage is reserved up front and never moves: enumerations on other threads
	// read entries while CreateHandle/DestroyHandle run under m_HandlesMutex. Freed handles are reused most-recent first.
	class CHandleList
	{
	public:
			static constexpr std::size_t MAX_HANDLES = PARTITION_INVALID_HANDLE;

		CHandleList()								{ Purge(); }
		void Purge()
		{
			std::vector< EntityInfo_t >().swap( m_Entries );
			std::vector< uint8 >().swap( m_bLive );
			m_Entries.reserve( MAX_HANDLES );
			m_bLive.reserve( MAX_HANDLES );
			m_Free.clear();
			m_nCount = 0;
		}
		SpatialPartitionHandle_t Alloc()
		{
			SpatialPartitionHandle_t h;
			if ( !m_Free.empty() )
			{
				h = m_Free.back();
				m_Free.pop_back();
				m_Entries[h] = EntityInfo_t();
			}
			else
			{
				if ( m_Entries.size() >= MAX_HANDLES )
					Error( "ISpatialPartition: out of handles (%d)\n", (int)MAX_HANDLES );
				h = SpatialPartitionHandle_t( m_Entries.size() );
				m_Entries.emplace_back();
				m_bLive.push_back( 0 );
			}
			m_bLive[h] = 1;
			++m_nCount;
			return h;
		}
		void Free( SpatialPartitionHandle_t h )		{ m_bLive[h] = 0; m_Free.push_back( h ); --m_nCount; }
		bool IsValidIndex( SpatialPartitionHandle_t h ) const	{ return h < m_bLive.size() && m_bLive[h]; }
		EntityInfo_t &operator[]( SpatialPartitionHandle_t h )	{ return m_Entries[h]; }
		int Count() const							{ return m_nCount; }

			std::vector< EntityInfo_t > m_Entries;
		std::vector< uint8 > m_bLive;
		std::vector< SpatialPartitionHandle_t > m_Free;
		int m_nCount;
	};


private:
	CHandleList												m_aHandles;  								// Stores all unique elements (1 per entity in tree).
	std::recursive_mutex										m_HandlesMutex;

	CVoxelTree												m_VoxelTrees[NUM_TREES];

	IPartitionQueryCallback									m_pQueryCallback[MAX_QUERY_CALLBACK];		// Query callbacks.
	int														m_nQueryCallbackCount;						// Number of query callbacks.

	// Debug!
	SpatialPartitionListMask_t								m_nSuppressedListMask;
};
