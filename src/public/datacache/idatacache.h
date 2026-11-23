#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

import std;
import ks.core.basetypes;
import ks.core.threadtools;
import ks.core.tslist;
import ks.core.types;
import ks.core.vprof;
import ks.math.ssequaternion;
import ks.platform;
import ks.tier1.datamanager;
import ks.tier1.fixed_pool;
import ks.tier1.iappsystem;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
#include "tier3/tier3.h"

class IDataCache;

//-----------------------------------------------------------------------------
//
// Shared Data Cache API
//
//-----------------------------------------------------------------------------

//-----------------------------------------------------------------------------
// Support types and enums
//-----------------------------------------------------------------------------

//---------------------------------------------------------
// Unique (per section) identifier for a cache item defined by client
//---------------------------------------------------------
typedef uintp DataCacheClientID_t;


//---------------------------------------------------------
// Cache-defined handle for a cache item
//---------------------------------------------------------
struct memhandle_t__;
using memhandle_t = memhandle_t__ *;
typedef memhandle_t DataCacheHandle_t;
inline constexpr auto DC_INVALID_HANDLE = ((DataCacheHandle_t)0);

//---------------------------------------------------------
// Cache Limits
//---------------------------------------------------------
struct DataCacheLimits_t
{
	DataCacheLimits_t( unsigned _nMaxBytes = (unsigned)-1, unsigned _nMaxItems = (unsigned)-1, unsigned _nMinBytes = 0, unsigned _nMinItems = 0 )
		: nMaxBytes(_nMaxBytes), 
		nMaxItems(_nMaxItems), 
		nMinBytes(_nMinBytes),
		nMinItems(_nMinItems)
	{
	}

	// Maximum levels permitted
	unsigned nMaxBytes;
	unsigned nMaxItems;

	// Minimum levels permitted
	unsigned nMinBytes;
	unsigned nMinItems;
};

//---------------------------------------------------------
// Cache status
//---------------------------------------------------------
struct DataCacheStatus_t
{
	// Current state of the cache
	unsigned nBytes;
	unsigned nItems;

	unsigned nBytesLocked;
	unsigned nItemsLocked;

	// Diagnostics
	unsigned nFindRequests;
	unsigned nFindHits;
};

//---------------------------------------------------------
// Cache options
//---------------------------------------------------------
enum DataCacheOptions_t
{
	DC_TRACE_ACTIVITY		= (1 << 0),
	DC_FORCE_RELOCATE		= (1 << 1),
	DC_ALWAYS_MISS			= (1 << 2),
	DC_VALIDATE				= (1 << 3),
	DC_NO_USER_FORCE_FLUSH	= (1 << 4)
};


//---------------------------------------------------------
// Cache report types
//---------------------------------------------------------
enum DataCacheReportType_t
{
	DC_SUMMARY_REPORT,
	DC_DETAIL_REPORT,
	DC_DETAIL_REPORT_LRU,
	DC_DETAIL_REPORT_VXCONSOLE,
};


//---------------------------------------------------------
// Notifications to section clients on cache events
//---------------------------------------------------------
enum DataCacheNotificationType_t
{
	// Used internally to prohibit notifications
	DC_NONE,

	// Item is falling off the LRU and should be deleted, return false to block
	DC_AGE_DISCARD,

	// Item is being explicitly flushed and should be deleted, return false to block
	DC_FLUSH_DISCARD,

	// Item is being explicitly removed and should be deleted. Failure is not an option
	DC_REMOVED,

	// Cache is requesting item be relocated for debugging purposes
	DC_RELOCATE,

	// Item info should be output to console, return false to accept default handling 
	DC_PRINT_INF0,
};

//-------------------------------------

struct DataCacheNotification_t
{
	DataCacheNotificationType_t type;
	const char *				pszSectionName;
	DataCacheClientID_t			clientId;
	const void *				pItemData;
	unsigned					nItemSize;
};

//---------------------------------------------------------

const int DC_MAX_CLIENT_NAME = 15;
const int DC_MAX_ITEM_NAME = 511;

//---------------------------------------------------------
// Result codes
//---------------------------------------------------------
enum DataCacheRemoveResult_t
{
	DC_OK,
	DC_NOT_FOUND,
	DC_LOCKED,
};

//---------------------------------------------------------
// Add flags
//---------------------------------------------------------
enum DataCacheAddFlags_t
{
	DCAF_LOCK		= ( 1 << 0 ),
	DCAF_DEFAULT	= 0,
};



class IDataCacheSection;
class IDataCacheClient;

//-----------------------------------------------------------------------------

struct DataCacheItemData_t
{
	const void *		pItemData;
	unsigned			size;
	DataCacheClientID_t	clientId;
	IDataCacheSection *	pSection;
};

//-------------------------------------

inline constexpr auto DC_MAX_THREADS_FRAMELOCKED = 6;


struct DataCacheItem_t : DataCacheItemData_t, public ks::pooled< DataCacheItem_t >
{
	DataCacheItem_t( const DataCacheItemData_t &data ) 
	  : DataCacheItemData_t( data ),
		hLRU( INVALID_MEMHANDLE )
	{
		std::memset( pNextFrameLocked, 0xff, sizeof(pNextFrameLocked) );
	}

	static DataCacheItem_t *CreateResource( const DataCacheItemData_t &data )	{ return new DataCacheItem_t(data); }
	static unsigned int EstimatedSize( const DataCacheItemData_t &data )		{ return data.size; }
	void DestroyResource();
	DataCacheItem_t *GetData()													{ return this; }
	unsigned int Size()															{ return size; }

	memhandle_t		 hLRU;
	DataCacheItem_t *pNextFrameLocked[DC_MAX_THREADS_FRAMELOCKED];

	private:
		static ks::fixed_pool_mt s_Allocator;
		friend class ks::pooled< DataCacheItem_t >;
};
inline DataCacheItem_t *const DC_NO_NEXT_LOCKED = reinterpret_cast<DataCacheItem_t *>( static_cast<std::intptr_t>( -1 ) );


//-------------------------------------

typedef CDataManager<DataCacheItem_t, DataCacheItemData_t, DataCacheItem_t *, std::recursive_mutex> CDataCacheLRU;

//-----------------------------------------------------------------------------
// IDataCacheSection
//
// Purpose: Implements a sub-section of the global cache. Subsections are
//			areas of the cache with thier own memory constraints and common
//			management.
//-----------------------------------------------------------------------------
class IDataCacheSection
{
public:
	//--------------------------------------------------------

	IDataCache *GetSharedCache();
	const char *GetName();

	//--------------------------------------------------------
	// Purpose: Controls cache size & options
	//--------------------------------------------------------
	void SetLimits( const DataCacheLimits_t &limits );
	void SetOptions( unsigned options );


	//--------------------------------------------------------
	// Purpose: Get the current state of the section
	//--------------------------------------------------------
	void GetStatus( DataCacheStatus_t *pStatus, DataCacheLimits_t *pLimits = nullptr );


	//--------------------------------------------------------
	// Purpose: Add an item to the cache.  Purges old items if over budget, returns false if item was already in cache.
	//--------------------------------------------------------
	void EnsureCapacity( unsigned nBytes, unsigned nItems = 1 );


	//--------------------------------------------------------
	// Purpose: Add an item to the cache.  Purges old items if over budget, returns false if item was already in cache.
	//--------------------------------------------------------
	bool Add( DataCacheClientID_t clientId, const void *pItemData, unsigned size, DataCacheHandle_t *pHandle );

	//--------------------------------------------------------
	// Purpose: Finds an item in the cache, returns NULL if item is not in cache. Not a cheap operation if section not configured for fast find.
	//--------------------------------------------------------
	DataCacheHandle_t Find( DataCacheClientID_t clientId );


	//--------------------------------------------------------
	// Purpose: Get an item out of the cache and remove it. No callbacks are executed unless explicity specified.
	//--------------------------------------------------------
	DataCacheRemoveResult_t Remove( DataCacheHandle_t handle, const void **ppItemData, unsigned *pItemSize = nullptr, bool bNotify = false );
	DataCacheRemoveResult_t Remove( DataCacheHandle_t handle, bool bNotify = false )	{ return Remove( handle, nullptr, nullptr, bNotify ); }


	//--------------------------------------------------------
	// Purpose: Returns if the data is currently in memory, but does *not* change its location in the LRU
	//--------------------------------------------------------
	bool IsPresent( DataCacheHandle_t handle );


	//--------------------------------------------------------
	// Purpose: Lock an item in the cache, returns NULL if item is not in the cache.
	//--------------------------------------------------------
	void *Lock( DataCacheHandle_t handle );


	//--------------------------------------------------------
	// Purpose: Unlock a previous lock.
	//--------------------------------------------------------
	int Unlock( DataCacheHandle_t handle );


	//--------------------------------------------------------
	// Purpose: Get an item without locking it, returns NULL if item is not in the cache. Use with care!
	//--------------------------------------------------------
	void *Get( DataCacheHandle_t handle, bool bFrameLock = false );
	void *GetNoTouch( DataCacheHandle_t handle, bool bFrameLock = false );

	//--------------------------------------------------------
	// Purpose: "Frame locking" (not game frame). A crude way to manage locks over relatively 
	//			short periods. Does not affect normal locks/unlocks
	//--------------------------------------------------------
	int BeginFrameLocking();
	bool IsFrameLocking();
	void *FrameLock( DataCacheHandle_t handle );
	int EndFrameLocking();
	int *GetFrameUnlockCounterPtr();


	//--------------------------------------------------------
	// Purpose: Lock management, not for the feint of heart
	//--------------------------------------------------------
	int GetLockCount( DataCacheHandle_t handle );
	int BreakLock( DataCacheHandle_t handle );


	//--------------------------------------------------------
	// Purpose: Explicitly mark an item as "recently used"
	//--------------------------------------------------------
	bool Touch( DataCacheHandle_t handle );


	//--------------------------------------------------------
	// Purpose: Explicitly mark an item as "least recently used". 
	//--------------------------------------------------------
	bool Age( DataCacheHandle_t handle );


	//--------------------------------------------------------
	// Purpose: Empty the cache. Returns bytes released, will remove locked items if force specified
	//--------------------------------------------------------
	unsigned Flush( bool bUnlockedOnly = true, bool bNotify = true );


	//--------------------------------------------------------
	// Purpose: Dump the oldest items to free the specified amount of memory. Returns amount actually freed
	//--------------------------------------------------------
	unsigned Purge( unsigned nBytes );

	//--------------------------------------------------------
	// Purpose: Output the state of the section
	//--------------------------------------------------------
	void OutputReport( DataCacheReportType_t reportType = DC_SUMMARY_REPORT );

	//--------------------------------------------------------
	// Purpose: Updates the size used by a specific item (locks the item, kicks
	//  other items out to make room as necessary, unlocks the item).
	//--------------------------------------------------------
	void UpdateSize( DataCacheHandle_t handle, unsigned int nNewSize );


	//--------------------------------------------------------
	// Purpose: Access to the mutex. More explicit control during get-then-lock sequences
	// to ensure object stays valid during "then"
	//--------------------------------------------------------
	void LockMutex();
	void UnlockMutex();

	//--------------------------------------------------------
	// Purpose: Add an item to the cache.  Purges old items if over budget, returns false if item was already in cache.
	//--------------------------------------------------------
	bool AddEx( DataCacheClientID_t clientId, const void *pItemData, unsigned size, unsigned flags, DataCacheHandle_t *pHandle );

	unsigned int GetOptions();

	// Batch oriented get/lock
	void GetAndLockMultiple( void **ppData, int nCount, DataCacheHandle_t *pHandles );

	IDataCacheSection( IDataCache *pSharedCache, IDataCacheClient *pClient, const char *pszName, bool bSupportFastFind = false );
	~IDataCacheSection();
	IDataCacheSection( const IDataCacheSection & ) = delete;
	IDataCacheSection &operator=( const IDataCacheSection & ) = delete;

	IDataCacheClient *GetClient()	{ return m_pClient; }
	const DataCacheLimits_t &GetLimits();

	inline unsigned GetNumBytes()			{ return m_status.nBytes; }
	inline unsigned GetNumItems()			{ return m_status.nItems; }

	inline unsigned GetNumBytesLocked()		{ return m_status.nBytesLocked; }
	inline unsigned GetNumItemsLocked()		{ return m_status.nItemsLocked; }

	inline unsigned GetNumBytesUnlocked()	{ return m_status.nBytes - m_status.nBytesLocked; }
	inline unsigned GetNumItemsUnlocked()	{ return m_status.nItems - m_status.nItemsLocked; }

	unsigned PurgeItems( unsigned nItems );

	int			m_nFrameUnlockCounter;

private:
	friend void DataCacheItem_t::DestroyResource();

	// A section is either an LRU only (DoFind scans it) or, with fast find, also tracks its items by
	// client id so that clients can look them up efficiently (a true cache, not just an LRU).
	void OnAdd( DataCacheClientID_t clientId, DataCacheHandle_t hCacheItem );
	DataCacheHandle_t DoFind( DataCacheClientID_t clientId );
	DataCacheHandle_t DoFindScan( DataCacheClientID_t clientId );
	void OnRemove( DataCacheClientID_t clientId );

	memhandle_t GetFirstUnlockedItem();
	memhandle_t GetFirstLockedItem();
	memhandle_t GetNextItem( memhandle_t );
	DataCacheItem_t *AccessItem( memhandle_t hCurrent );
	bool DiscardItem( memhandle_t hItem, DataCacheNotificationType_t type );
	bool DiscardItemData( DataCacheItem_t *pItem, DataCacheNotificationType_t type );
	void NoteAdd( int size );
	void NoteRemove( int size );
	void NoteLock( int size );
	void NoteUnlock( int size );
	void NoteSizeChanged( int oldSize, int newSize );

	// for debugging only, under user cvar enabling, causes datacache stress flushing
	void ForceFlushDebug( bool bFlush );

	struct FrameLock_t
	{
		int				m_iLock;
		DataCacheItem_t *m_pFirst;
		int				m_iThread;
	};
	//typedef CThreadLocal<FrameLock_t *> CThreadFrameLock;

	CDataCacheLRU &		m_LRU;
	FrameLock_t *       m_FrameLocks[MAX_THREADS_SUPPORTED];
	DataCacheStatus_t	m_status;
	DataCacheLimits_t	m_limits;
	IDataCacheClient *	m_pClient;
	bool				m_bFastFind;
	std::unordered_map<DataCacheClientID_t, DataCacheHandle_t> m_Handles;	// fast find sections only
	unsigned			m_options;
	IDataCache *		m_pSharedCache;
	char				szName[DC_MAX_CLIENT_NAME + 1];
	CTSSimpleList<FrameLock_t> m_FreeFrameLocks;

protected:
	std::recursive_mutex &	m_mutex;
};


//-----------------------------------------------------------------------------
// IDataCacheClient
//
// Purpose: Connection between the cache and the owner of a cache section. The owner holds one
//			and passes it to AddSection; the two operations are callables (the owner is not
//			derived from anything). Without a callable the default applies: notifications
//			other than the informational ones are an error, and items have no name.
//
//-----------------------------------------------------------------------------
class IDataCacheClient
{
public:
	using HandleCacheNotification_t = std::move_only_function< bool( const DataCacheNotification_t & ) >;
	using GetItemName_t = std::move_only_function< bool( DataCacheClientID_t, const void *, char *, unsigned ) >;

	IDataCacheClient() = default;
	IDataCacheClient( HandleCacheNotification_t pfnHandleCacheNotification, GetItemName_t pfnGetItemName = nullptr )
		: m_pfnHandleCacheNotification( std::move( pfnHandleCacheNotification ) ),
		  m_pfnGetItemName( std::move( pfnGetItemName ) )
	{
	}
	IDataCacheClient( const IDataCacheClient & ) = delete;
	IDataCacheClient &operator=( const IDataCacheClient & ) = delete;

	//--------------------------------------------------------
	// 
	//--------------------------------------------------------
	bool HandleCacheNotification( const DataCacheNotification_t &notification  )
	{
		if ( m_pfnHandleCacheNotification )
			return m_pfnHandleCacheNotification( notification );
		return DefaultHandleCacheNotification( notification );
	}

	//--------------------------------------------------------
	// 
	//--------------------------------------------------------
	bool GetItemName( DataCacheClientID_t clientId, const void *pItem, char *pDest, unsigned nMaxLen  )
	{
		if ( m_pfnGetItemName )
			return m_pfnGetItemName( clientId, pItem, pDest, nMaxLen );
		return false;
	}

	// What a client without its own handler does (and the fallback of one that handles only some notifications)
	static bool DefaultHandleCacheNotification( const DataCacheNotification_t &notification  )
	{
		switch ( notification.type )
		{
		case DC_AGE_DISCARD:
		case DC_FLUSH_DISCARD:
		case DC_REMOVED:
		default:
			contract_assert( 0 );
			return false;
        case DC_NONE:
        case DC_RELOCATE:
        case DC_PRINT_INF0:
			return false;
		}
		return false;
	}

private:
	HandleCacheNotification_t m_pfnHandleCacheNotification;
	GetItemName_t m_pfnGetItemName;
};


//-----------------------------------------------------------------------------
// IDataCache
//
// Purpose: The global shared cache. Manages sections and overall budgets.
//
//-----------------------------------------------------------------------------
class IDataCache
{
public:
	//--------------------------------------------------------
	// Lifetime: the startup code calls Connect, Init, Shutdown, Disconnect in a fixed order.
	//--------------------------------------------------------
	bool Connect();
	void Disconnect();
	InitReturnVal_t Init();
	void Shutdown();

	//--------------------------------------------------------
	// Purpose: Controls cache size.
	//--------------------------------------------------------
	void SetSize( int nMaxBytes );
	void SetOptions( unsigned options );
	void SetSectionLimits( const char *pszSectionName, const DataCacheLimits_t &limits );


	//--------------------------------------------------------
	// Purpose: Get the current state of the cache
	//--------------------------------------------------------
	void GetStatus( DataCacheStatus_t *pStatus, DataCacheLimits_t *pLimits = nullptr );


	//--------------------------------------------------------
	// Purpose: Add a section to the cache
	//--------------------------------------------------------
	IDataCacheSection *AddSection( IDataCacheClient *pClient, const char *pszSectionName, const DataCacheLimits_t &limits = DataCacheLimits_t(), bool bSupportFastFind = false );


	//--------------------------------------------------------
	// Purpose: Remove a section from the cache
	//--------------------------------------------------------
	void RemoveSection( const char *pszClientName, bool bCallFlush = true );
	void RemoveSection( IDataCacheSection *pSection, bool bCallFlush = true )	{ if ( pSection) RemoveSection( pSection->GetName() ); }


	//--------------------------------------------------------
	// Purpose: Find a section of the cache
	//--------------------------------------------------------
	IDataCacheSection *FindSection( const char *pszClientName );

	//--------------------------------------------------------
	// Purpose: Dump the oldest items to free the specified amount of memory. Returns amount actually freed
	//--------------------------------------------------------
	unsigned Purge( unsigned nBytes );


	//--------------------------------------------------------
	// Purpose: Empty the cache. Returns bytes released, will remove locked items if force specified
	//--------------------------------------------------------
	unsigned Flush( bool bUnlockedOnly = true, bool bNotify = true );


	//--------------------------------------------------------
	// Purpose: Output the state of the cache
	//--------------------------------------------------------
	void OutputReport( DataCacheReportType_t reportType = DC_SUMMARY_REPORT, const char *pszSection = nullptr );

	int GetSectionCount();
	const char *GetSectionName( int iIndex );

	IDataCache();
	IDataCache( const IDataCache & ) = delete;
	IDataCache &operator=( const IDataCache & ) = delete;

	void EnsureCapacity( unsigned nBytes );

	inline unsigned GetNumBytes()			{ return m_status.nBytes; }
	inline unsigned GetNumItems()			{ return m_status.nItems; }

	inline unsigned GetNumBytesLocked()		{ return m_status.nBytesLocked; }
	inline unsigned GetNumItemsLocked()		{ return m_status.nItemsLocked; }

	inline unsigned GetNumBytesUnlocked()	{ return m_status.nBytes - m_status.nBytesLocked; }
	inline unsigned GetNumItemsUnlocked()	{ return m_status.nItems - m_status.nItemsLocked; }

private:
	//-----------------------------------------------------

	friend class IDataCacheSection;

	//-----------------------------------------------------

	DataCacheItem_t *AccessItem( memhandle_t hCurrent );

	bool IsInFlush()						{ return m_bInFlush; }
	int FindSectionIndex( const char *pszSection );

	// Utilities used by the data cache report
	void OutputItemReport( memhandle_t hItem, void *pXboxData = nullptr );
	static bool SortMemhandlesBySizeLessFunc( const memhandle_t& lhs, const memhandle_t& rhs );

	//-----------------------------------------------------

	CDataCacheLRU					m_LRU;
	DataCacheStatus_t				m_status;
	std::vector< IDataCacheSection * >	m_Sections;
	bool							m_bInFlush;
	std::recursive_mutex &				m_mutex;
};

inline DataCacheItem_t *IDataCache::AccessItem( memhandle_t hCurrent ) 
{ 
	return m_LRU.GetResource_NoLockNoLRUTouch( hCurrent ); 
}

//-----------------------------------------------------------------------------

inline DataCacheItem_t *IDataCacheSection::AccessItem( memhandle_t hCurrent ) 
{ 
	return m_pSharedCache->AccessItem( hCurrent ); 
}

// Note: if status updates are moved out of a mutexed section, will need to change these to use interlocked instructions

inline void IDataCacheSection::NoteSizeChanged( int oldSize, int newSize )
{
	int nBytes = ( newSize - oldSize );

	m_status.nBytes += nBytes;
	m_status.nBytesLocked += nBytes;
	std::atomic_ref<unsigned>( m_pSharedCache->m_status.nBytes ).fetch_add( nBytes );
	std::atomic_ref<unsigned>( m_pSharedCache->m_status.nBytesLocked ).fetch_add( nBytes );
}

inline void IDataCacheSection::NoteAdd( int size )
{
	m_status.nBytes += size;
	m_status.nItems++;

	std::atomic_ref<unsigned>( m_pSharedCache->m_status.nBytes ).fetch_add( size );
	++std::atomic_ref<unsigned>( m_pSharedCache->m_status.nItems );
}

inline void IDataCacheSection::NoteRemove( int size )
{
	m_status.nBytes -= size;
	m_status.nItems--;

	std::atomic_ref<unsigned>( m_pSharedCache->m_status.nBytes ).fetch_add( -size );
	--std::atomic_ref<unsigned>( m_pSharedCache->m_status.nItems );
}

inline void IDataCacheSection::NoteLock( int size )
{
	m_status.nBytesLocked += size;
	m_status.nItemsLocked++;

	std::atomic_ref<unsigned>( m_pSharedCache->m_status.nBytesLocked ).fetch_add( size );
	++std::atomic_ref<unsigned>( m_pSharedCache->m_status.nItemsLocked );
}

inline void IDataCacheSection::NoteUnlock( int size )
{
	m_status.nBytesLocked -= size;
	m_status.nItemsLocked--;

	std::atomic_ref<unsigned>( m_pSharedCache->m_status.nBytesLocked ).fetch_add( -size );
	--std::atomic_ref<unsigned>( m_pSharedCache->m_status.nItemsLocked );

	// something has been unlocked, assume cached pointers are now invalid
	m_nFrameUnlockCounter++;
}

//-----------------------------------------------------------------------------

//-----------------------------------------------------------------------------
// Helper class to support usage pattern similar to CDataManager
//-----------------------------------------------------------------------------

template< class STORAGE_TYPE, class CREATE_PARAMS, class LOCK_TYPE = STORAGE_TYPE * >
class CManagedDataCacheClient
{
public:
	typedef CManagedDataCacheClient<STORAGE_TYPE, CREATE_PARAMS, LOCK_TYPE> CCacheClientBaseClass;

	CManagedDataCacheClient()
		: m_pCache( nullptr ),
		  m_Client( [this]( const DataCacheNotification_t &notification ) { return HandleCacheNotification( notification ); } )
	{
	}

	void Init( IDataCache *pSharedCache, const char *pszSectionName, const DataCacheLimits_t &limits = DataCacheLimits_t(), bool bSupportFastFind = false )
	{
		if ( !m_pCache )
		{
			m_pCache = pSharedCache->AddSection( &m_Client, pszSectionName, limits, bSupportFastFind );
		}
	}

	void Shutdown()
	{
		if ( m_pCache )
		{
			m_pCache->GetSharedCache()->RemoveSection( m_pCache );
			m_pCache = nullptr;
		}
	}

	LOCK_TYPE CacheGet( DataCacheHandle_t handle, bool bFrameLock = true )
	{ 
		return (LOCK_TYPE)(((STORAGE_TYPE *)m_pCache->Get( handle, bFrameLock ))->GetData()); 
	}

	void CacheGetAndLockMultiple( LOCK_TYPE *pData, int nCount, DataCacheHandle_t *pHandles )
	{ 
		m_pCache->GetAndLockMultiple( (void**)pData, nCount, pHandles );
		for ( int i = 0; i < nCount; ++i )
		{
			STORAGE_TYPE *pTypedData = pData[i];
			if ( pTypedData )
			{
				pData[i] = (LOCK_TYPE)( pTypedData->GetData() ); 
			}
		}
	}

	LOCK_TYPE CacheGetNoTouch( DataCacheHandle_t handle )	
	{ 
		return (LOCK_TYPE)(((STORAGE_TYPE *)m_pCache->GetNoTouch( handle ))->GetData()); 
	}

	LOCK_TYPE CacheLock( DataCacheHandle_t handle )				
	{ 
		return (LOCK_TYPE)(((STORAGE_TYPE *)m_pCache->Lock( handle ))->GetData()); 
	}

	int CacheUnlock( DataCacheHandle_t handle )
	{ 
		return m_pCache->Unlock( handle ); 
	}

	void CacheTouch( DataCacheHandle_t handle )
	{ 
		m_pCache->Touch( handle ); 
	}

	void CacheRemove( DataCacheHandle_t handle, bool bNotify = true )
	{ 
		m_pCache->Remove( handle, bNotify ); 
	}

	void CacheFlush()
	{ 
		m_pCache->Flush(); 
	}

	DataCacheHandle_t CacheCreate( const CREATE_PARAMS &createParams, unsigned flags = DCAF_DEFAULT )
	{
		m_pCache->EnsureCapacity(STORAGE_TYPE::EstimatedSize(createParams));
		STORAGE_TYPE *pStore = STORAGE_TYPE::CreateResource( createParams );
		if ( !pStore )
		{
			return DC_INVALID_HANDLE;
		}
		DataCacheHandle_t handle;
		m_pCache->AddEx( (DataCacheClientID_t)pStore, pStore, pStore->Size(), flags, &handle);
		return handle;
	}

	void CacheLockMutex()
	{
		m_pCache->LockMutex();
	}

	void CacheUnlockMutex()
	{
		m_pCache->UnlockMutex();
	}

	bool HandleCacheNotification( const DataCacheNotification_t &notification )
	{
		switch ( notification.type )
		{
		case DC_AGE_DISCARD:
		case DC_FLUSH_DISCARD:
		case DC_REMOVED:
			{
				STORAGE_TYPE *p = (STORAGE_TYPE *)notification.clientId;
				p->DestroyResource();
				return true;
			}
			break;

		case DC_NONE:
		case DC_RELOCATE:
		case DC_PRINT_INF0:
			break;
		}

		return IDataCacheClient::DefaultHandleCacheNotification( notification );
	}


	~CManagedDataCacheClient()
	{
		Shutdown();
	}
	CManagedDataCacheClient( const CManagedDataCacheClient& ) = delete;
	CManagedDataCacheClient& operator=( const CManagedDataCacheClient& ) = delete;

	IDataCacheSection *GetCacheSection()
	{
		return m_pCache;
	}

private:
	IDataCacheSection *m_pCache;
	IDataCacheClient m_Client;

};

//-----------------------------------------------------------------------------
