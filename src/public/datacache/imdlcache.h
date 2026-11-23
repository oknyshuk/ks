#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1999 Valve Corporation

// Purpose: model loading and caching

import std;
import ks.core.basetypes;
import ks.core.types;
import ks.platform;
import ks.tier1.iappsystem;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import ks.core.threadtools;
import ks.core.tslist;
import ks.tier1.keyvalues;
import ks.tier1.map_ops;
import ks.tier1.slot_pool;

#include "filesystem.h"
#include "string_t.h"
#include "datacache/idatacache.h"

//-----------------------------------------------------------------------------
// Forward declarations
//-----------------------------------------------------------------------------
struct studiohdr_t;
struct studiohwdata_t;
struct vcollide_t;
struct virtualmodel_t;
struct vertexFileHeader_t;
class IDataCacheSection;
class IVTFTexture;
class CMDLCacheData;
struct studiodata_t;
struct TCombinedStudioData;

namespace OptimizedModel
{
	struct FileHeader_t;
}


//-----------------------------------------------------------------------------
// Reference to a loaded studiomdl 
//-----------------------------------------------------------------------------
typedef unsigned short MDLHandle_t;


inline MDLHandle_t VoidPtrToMDLHandle( void *ptr )
{
	return ( MDLHandle_t ) ( int ) ( intp ) ptr;
}

inline void* MDLHandleToVirtual( MDLHandle_t hndl )
{
	return (void*)(uintp)hndl;
}

enum
{
	MDLHANDLE_INVALID = (MDLHandle_t)~0 
};


//-----------------------------------------------------------------------------
// Cache data types
//-----------------------------------------------------------------------------
enum MDLCacheDataType_t
{
	MDLCACHE_NONE = -1,

	// Callbacks to get called when data is loaded or unloaded for these:
	MDLCACHE_STUDIOHDR = 0,
	MDLCACHE_STUDIOHWDATA,
	MDLCACHE_VCOLLIDE,

	// Callbacks NOT called when data is loaded or unloaded for these:
	MDLCACHE_ANIMBLOCK,
	MDLCACHE_VIRTUALMODEL,
	MDLCACHE_VERTEXES,
	MDLCACHE_DECODEDANIMBLOCK
};

class IMDLCacheNotify
{
public:

	// Called right after the data is loaded
	void OnDataLoaded( MDLCacheDataType_t type, MDLHandle_t handle );

	// Called right before combiner process data into cache
	void OnCombinerPreCache( MDLHandle_t OldHandle, MDLHandle_t NewHandle );

	// Called right before the data is unloaded
	void OnDataUnloaded( MDLCacheDataType_t type, MDLHandle_t handle );

	bool ShouldSupressLoadWarning( MDLHandle_t handle );
};


//-----------------------------------------------------------------------------
// Flags for flushing 
//-----------------------------------------------------------------------------
enum MDLCacheFlush_t
{
	MDLCACHE_FLUSH_STUDIOHDR		= 0x01,
	MDLCACHE_FLUSH_STUDIOHWDATA		= 0x02,
	MDLCACHE_FLUSH_VCOLLIDE			= 0x04,
	MDLCACHE_FLUSH_ANIMBLOCK		= 0x08,
	MDLCACHE_FLUSH_VIRTUALMODEL		= 0x10,
	MDLCACHE_FLUSH_AUTOPLAY         = 0x20,
	MDLCACHE_FLUSH_VERTEXES         = 0x40,
	MDLCACHE_FLUSH_COMBINED_DATA	= 0x80,

	MDLCACHE_FLUSH_IGNORELOCK       = 0x80000000,
	MDLCACHE_FLUSH_ALL              = 0xFFFFFFFF
};


//-----------------------------------------------------------------------------
// Combiner
//-----------------------------------------------------------------------------
inline constexpr auto COMBINER_MAX_MODELS = 15;
inline constexpr auto COMBINER_MAX_LODS = 8;
inline constexpr auto COMBINER_MAX_TEXTURES_PER_MATERIAL = 5;
inline constexpr auto COMBINER_MAX_ATLAS_GROUPS = 5;
inline constexpr auto COMBINER_MAX_MATERIALS_PER_INPUT_MODEL = 4;


enum ECombinedResult
{
	COMBINE_RESULT_FLAG_OK = 0,
	COMBINE_RESULT_FLAG_TOO_MANY_STRINGS,
	COMBINE_RESULT_FLAG_OUT_OF_MEMORY,
	COMBINE_RESULT_FLAG_TOO_MANY_BONES,
	COMBINE_RESULT_FLAG_UNSUPPORTED_FEATURE,	// Major feature of the formats that isn't supported.  You'll need to debug the specific cause of this.
	COMBINE_RESULT_FLAG_UNHANDLED_ISSUE,		// Minor section of the formats that wasn't expected.  You'll need to debug the specific cause of this.
	COMBINE_RESULT_FLAG_MISSING_ASSET_FILE,
	COMBINE_RESULT_FLAG_UNSUPPORTED_SHADER,
	COMBINE_RESULT_FLAG_FAILED_GOOD_PRACTICE,	// Not necessarily an error, but sanity checks to make sure we are doing good practices
	COMBINE_RESULT_FLAG_KEY_VALUE_FAILURE,
};


enum EDetailedError
{
	COMBINED_DETAIL_ERROR_NOT_SPECIFIED = 0,
	COMBINED_DETAIL_ERROR_TEXTURE_PACKER_NO_SPACE,
	COMBINED_DETAIL_ERROR_MODEL_PACKER_TOO_MANY_MATERIALS,
	COMBINED_DETAIL_ERROR_TEXTURE_COORDINATES_WRAP,
	COMBINED_DETAIL_ERROR_MODEL_LOWER_LOD_HIGHER_TRI_COUNT,
};


typedef struct SCombinedResults
{
	// individual model info
	int							m_nNumVerts[ COMBINER_MAX_MODELS ][ COMBINER_MAX_LODS ];
	int							m_nNumIndexes[ COMBINER_MAX_MODELS ][ COMBINER_MAX_LODS ];
	int							m_nBatches[ COMBINER_MAX_MODELS ][ COMBINER_MAX_LODS ];
	int							m_nNumLODs[ COMBINER_MAX_MODELS ];

	// cumulative combined info
	int							m_nCombinedNumVerts[ COMBINER_MAX_LODS ];
	int							m_nCombinedNumIndexes[ COMBINER_MAX_LODS ];
	int							m_nCombinedBatches[ COMBINER_MAX_LODS ];
	int							m_nCombinedNumLODs;
	int							m_nNumTexturePackIterations;
	unsigned int				m_nCombinedResults;
	char						m_szErrorMessage[ 256 ];
	char						m_szErrorDetails[ 4096 ];
	unsigned int				m_nDetailedError;
	float						m_flModelLoadDuration;
	float						m_flModelCombineDuration;
	float						m_flTextureLoadDuration;
	float						m_flTextureCombineDuration;
	float						m_flEngineProcessingDuration;
} TCombinedResults;


enum ECombinedAsset
{
	COMBINED_ASSET_MATERIAL	= 0,
	COMBINED_ASSET_TEXTURE,

	COMBINED_ASSET_MAX
};


enum ECombinerFlags
{
	COMBINER_FLAG_THREADING				= 0x00000001,
	COMBINER_FLAG_NO_DATA_PROCESSING	= 0x00000002,
};

struct STextureSubstitute_t
{
	STextureSubstitute_t()
		: m_iszMaterialParam( NULL_STRING )
		, m_pVTFTexture( nullptr )
	{
	}

	string_t	m_iszMaterialParam;
	IVTFTexture *m_pVTFTexture;
};

struct SCombinerModelInput_t
{
	SCombinerModelInput_t()
		: m_iszModelName( NULL_STRING )
		, m_nSkinFamily( 0 )
		, m_nBodyGroupSubModelSelection ( -1 )
	{
	}

	SCombinerModelInput_t( string_t iszModelName, int nSkinFamily = 0, int nBodyGroupSubModelSelection = -1 )
		: m_iszModelName( iszModelName )
		, m_nSkinFamily( nSkinFamily )
		, m_nBodyGroupSubModelSelection( nBodyGroupSubModelSelection )
	{
	}

	string_t				m_iszModelName;
	int						m_nSkinFamily;
	int						m_nBodyGroupSubModelSelection; // -1 means no selection, include all body part sub models
	STextureSubstitute_t	m_textureSubstitutes[ COMBINER_MAX_MATERIALS_PER_INPUT_MODEL ][ COMBINER_MAX_TEXTURES_PER_MATERIAL ];	// entries can have NULL contents, it means don't substitute (use the one the mdl says)
};

// Callback for the combining process
// pUserData: the pointer you optionally specified in the FinishedCombinedModel() call
// OldHandle: either the temporary model model returned by CreateCombinedModel() or MDLHANDLE_INVALID if reusing an existing handle
// NewHandle: the combined model handle, which may be your reused model handle specified in CreateCombinedModel()
// CombinedResults: various statistical and timing information about the model and combining process
typedef void (*CombinedModelLoadedCallback)( void *pUserData, MDLHandle_t OldHandle, MDLHandle_t NewHandle, TCombinedResults &CombinedResults );


//-----------------------------------------------------------------------------
// The main MDL cacher (also serves studiorender's vertex data cache)
//-----------------------------------------------------------------------------
class IMDLCache
{
public:	// implementation types (also used by mdlcache.cpp's file-local callbacks)
	struct AsyncInfo_t
	{
		AsyncInfo_t() : hControl( nullptr ), hModel( MDLHANDLE_INVALID ), type( MDLCACHE_NONE ), iAnimBlock( 0 ) {}

		FSAsyncControl_t	hControl;
		MDLHandle_t			hModel;
		MDLCacheDataType_t	type;
		int					iAnimBlock;
	};

	struct ModelParts_t
	{
		enum BufferType_t
		{
			BUFFER_MDL = 0,
			BUFFER_VTX = 1,
			BUFFER_VVD = 2,
			BUFFER_PHY = 3,
			BUFFER_MAXPARTS,
		};

		ModelParts_t()
		{
			nLoadedParts = 0;
			nExpectedParts = 0;
			hMDL = MDLHANDLE_INVALID;
		}

		// thread safe, only one thread will get a positive result
		bool DoFinalProcessing()
		{
			// indicates that all buffers have arrived
			// when all parts are present, returns true ( guaranteed once ), and marked as completed
			int expected = nExpectedParts;
			return nLoadedParts.compare_exchange_strong( expected, nExpectedParts | 0x80000000 );
		}

		struct Buffer_t
		{
			void	*pData = nullptr;
			int		nSize = 0;
		};

		Buffer_t		Buffers[BUFFER_MAXPARTS];
		MDLHandle_t		hMDL;

		// bit flags
		std::atomic<int>	nLoadedParts;
		int				nExpectedParts;
	};

	struct AsyncHardwareLoad_t
	{
		ModelParts_t	*m_pModelParts;
	};

	// Models by MDLHandle_t. Handles are slot indices, handed to other DLLs and folded into cache ids, so they stay
	// stable until the model's last reference goes; freed handles are reused most-recent first.
	class CMDLHandleTable
	{
	public:
		studiodata_t *&operator[]( MDLHandle_t h )				{ return m_Slots[h].pData; }
		studiodata_t *operator[]( MDLHandle_t h ) const			{ return m_Slots[h].pData; }
		studiodata_t *&Element( MDLHandle_t h )					{ return m_Slots[h].pData; }

		bool IsValidIndex( MDLHandle_t h ) const				{ return h < m_Slots.size() && m_Slots[h].bUsed; }
		int Count() const										{ return (int)m_ByName.size(); }
		const char *GetElementName( MDLHandle_t h ) const		{ return m_Slots[h].name.c_str(); }

		MDLHandle_t Find( const char *pName ) const
		{
			auto it = m_ByName.find( pName );
			return it == m_ByName.end() ? MDLHANDLE_INVALID : it->second;
		}

		MDLHandle_t Insert( const char *pName, studiodata_t *pData )
		{
			MDLHandle_t h;
			if ( !m_Free.empty() )
			{
				h = m_Free.back();
				m_Free.pop_back();
			}
			else
			{
				h = (MDLHandle_t)m_Slots.size();
				m_Slots.emplace_back();
			}
			m_Slots[h] = { pName, pData, true };
			m_ByName.emplace( m_Slots[h].name, h );
			return h;
		}

		void RemoveAt( MDLHandle_t h )
		{
			m_ByName.erase( m_Slots[h].name );
			m_Slots[h] = {};
			m_Free.push_back( h );
		}

		void Purge()
		{
			m_Slots.clear();
			m_Free.clear();
			m_ByName.clear();
		}

		// Handles in name order.
		auto Handles() const									{ return std::views::values( m_ByName ); }

	private:
		struct Slot
		{
			std::string name;
			studiodata_t *pData = nullptr;
			bool bUsed = false;
		};
		std::vector< Slot > m_Slots;
		std::vector< MDLHandle_t > m_Free;
		ks::idict< MDLHandle_t > m_ByName;
	};


	// Swaps out models based on GPU level (PC-only)
	class CModelSwapper
	{
	public:
		CModelSwapper();
		~CModelSwapper() { Cleanup(); }

		void LoadSubstitutionFile( const char *pSubstitutionDefinitionFile );
		void Cleanup() { m_ModelLookup.clear(); }
		const char *TranslateModelName( const char *pOriginalModelName );

		// We explicitly set and get the cached GPU level because
		// if it changes mid-level, bad things can happen to the model swapping logic.
		// Specifically, we'll try and re-load mesh data from the wrong models and
		// likely crash and/or corrupt memory.
		void LatchEffectiveGPULevel();
		int GetEffectiveGPULevel();

	private:
		struct ModelSubstitution_t
		{
			std::string substituteModelName;
			int nMaxGPULevel;
		};

		// original model name -> its substitute
		ks::ihash_map< ModelSubstitution_t > m_ModelLookup;
		int m_nMaxExtensionLength;
		int m_nGPULevel;
	};


public:

public:
	IMDLCache();
	IMDLCache( const IMDLCache & ) = delete;
	IMDLCache &operator=( const IMDLCache & ) = delete;

	//--------------------------------------------------------
	// Lifetime: the startup code calls Connect, Init, Shutdown, Disconnect in a fixed order.
	//--------------------------------------------------------
	bool Connect();
	void Disconnect();
	InitReturnVal_t Init();
	void Shutdown();

	// Studio render data (studiorender)
	bool VerifyHeaders( studiohdr_t *pStudioHdr );
	vertexFileHeader_t *CacheVertexData( studiohdr_t *pStudioHdr );

	MDLHandle_t FindMDL( const char *pMDLRelativePath );
	int AddRef( MDLHandle_t handle );
	int Release( MDLHandle_t handle );
	int GetRef( MDLHandle_t handle );
	void MarkAsLoaded(MDLHandle_t handle);

	studiohdr_t *GetStudioHdr( MDLHandle_t handle );
	studiohwdata_t *GetHardwareData( MDLHandle_t handle );
	vcollide_t *GetVCollide( MDLHandle_t handle ) { return GetVCollideEx( handle, true); }
	vcollide_t *GetVCollideEx( MDLHandle_t handle, bool synchronousLoad = true );
	unsigned char *GetAnimBlock( MDLHandle_t handle, int nBlock, bool preloadIfMissing );
	bool HasAnimBlockBeenPreloaded( MDLHandle_t handle, int nBlock );
	virtualmodel_t *GetVirtualModel( MDLHandle_t handle );
	virtualmodel_t *GetVirtualModelFast( const studiohdr_t *pStudioHdr, MDLHandle_t handle );
	int GetAutoplayList( MDLHandle_t handle, unsigned short **pOut );
	void TouchAllData( MDLHandle_t handle );
	void SetUserData( MDLHandle_t handle, void* pData );
	void *GetUserData( MDLHandle_t handle );
	bool IsErrorModel( MDLHandle_t handle );
	bool IsOverBudget( MDLHandle_t handle );
	void SetCacheNotify( IMDLCacheNotify *pNotify );
	vertexFileHeader_t *GetVertexData( MDLHandle_t handle );
	void Flush( MDLCacheFlush_t nFlushFlags = MDLCACHE_FLUSH_ALL );
	void Flush( MDLHandle_t handle, int nFlushFlags = MDLCACHE_FLUSH_ALL );
	const char *GetModelName( MDLHandle_t handle );

	IDataCacheSection *GetCacheSection( MDLCacheDataType_t type )
	{
		switch ( type )
		{
		case MDLCACHE_STUDIOHWDATA:
		case MDLCACHE_VERTEXES:
			// meshes and vertexes are isolated to their own section
			return m_pMeshCacheSection;

		case MDLCACHE_ANIMBLOCK:
			// anim blocks have their own section
			return m_pAnimBlocksCacheSection;

		default:
			// everybody else
			return m_pModelCacheSection;
		}
	}

	void *AllocData( MDLCacheDataType_t type, int size );
	void FreeData( MDLCacheDataType_t type, void *pData );
	void CacheData( DataCacheHandle_t *c, void *pData, int size, const char *name, MDLCacheDataType_t type, DataCacheClientID_t id = (DataCacheClientID_t)-1 );
	void *CheckData( DataCacheHandle_t c, MDLCacheDataType_t type );
	void *CheckDataNoTouch( DataCacheHandle_t c, MDLCacheDataType_t type );
	void UncacheData( DataCacheHandle_t c, MDLCacheDataType_t type, bool bLockedOk = false );

	void DisableAsync();

	void BeginLock();
	void EndLock();
	void BeginCoarseLock();
	void EndCoarseLock();
	int *GetFrameUnlockCounterPtrOLD();
	int *GetFrameUnlockCounterPtr( MDLCacheDataType_t type );

	void FinishPendingLoads();

	// Task switch
	void ReleaseMaterialSystemObjects( int nChangeFlags );
	void RestoreMaterialSystemObjects( int nChangeFlags );
	bool GetVCollideSize( MDLHandle_t handle, int *pVCollideSize );

	void BeginMapLoad();
	void EndMapLoad();

	void InitPreloadData( bool rebuild );
	void ShutdownPreloadData();

	bool IsDataLoaded( MDLHandle_t handle, MDLCacheDataType_t type );

	studiohdr_t *LockStudioHdr( MDLHandle_t handle );
	void UnlockStudioHdr( MDLHandle_t handle );

	void UnloadQueuedHardwareData( );

	bool PreloadModel( MDLHandle_t handle );
	void ResetErrorModelStatus( MDLHandle_t handle );

	void MarkFrame();

	// Queued loading
	void ProcessQueuedData( ModelParts_t *pModelParts );

	// combined models
	MDLHandle_t	CreateCombinedModel( const char *pszModelName );
	bool		CreateCombinedModel( MDLHandle_t handle );
	bool		SetCombineModels( MDLHandle_t handle, const std::vector< SCombinerModelInput_t > &vecModelsToCombine );
	bool		FinishCombinedModel( MDLHandle_t handle, CombinedModelLoadedCallback pFunc, void *pUserData = nullptr );
	bool		IsCombinedPlaceholder( MDLHandle_t handle );
	bool		IsCombinedModel( MDLHandle_t handle );
	int			GetNumCombinedSubModels( MDLHandle_t handle );
	void		GetCombinedSubModelFilename( MDLHandle_t handle, int nSubModelIndex, char *pszResult, int nResultSize );
	KeyValues	*GetCombinedMaterialKV( MDLHandle_t handle, int nAtlasGroup = 0 );	
	void		UpdateCombiner( );
	void		*GetCombinedInternalAsset( ECombinedAsset AssetType, const char *pszAssetID = nullptr, int *nSize = nullptr );
	void		SetCombinerFlags( unsigned nFlags );
	void		ClearCombinerFlags( unsigned nFlags );
	void		DebugCombinerInfo( );

	bool ReleaseAnimBlockAllocator();

	bool RestoreHardwareData( MDLHandle_t handle, FSAsyncControl_t *pAsyncVTXControl, FSAsyncControl_t *pAsyncVVDControl );
	bool ProcessPendingHardwareRestore();

	void OnAsyncHardwareDataComplete( ModelParts_t::BufferType_t bufferType, ModelParts_t *pContext, void *pData, int nNumReadBytes, FSAsyncStatus_t asyncStatus );

	void DumpDictionaryState();

public:	// implementation
	// Inits, shuts downs studiodata_t
	void InitStudioData( MDLHandle_t handle );
	void ShutdownStudioData( MDLHandle_t handle, bool bImmediate );

	// Returns the *actual* name of the model (could be an error model if the requested model didn't load)
	const char *GetActualModelName( MDLHandle_t handle );

	// Attempts to load a MDL file, validates that it's ok.
	bool ReadMDLFile( MDLHandle_t handle, const char *pMDLFileName, CMDLCacheData &cacheData );

	void FlushImmediate( studiodata_t *pStudioData, MDLCacheFlush_t nFlushFlags = MDLCACHE_FLUSH_ALL );
	void Flush( studiodata_t *pStudioData, MDLCacheFlush_t nFlushFlags = MDLCACHE_FLUSH_ALL );

	// Unserializes the VCollide file associated w/ models (the vphysics representation)
	void UnserializeVCollide( MDLHandle_t handle, bool bUseAsync, bool synchronousLoad );
	
	void LoadPhysics2Collision( MDLHandle_t handle, bool synchronousLoad );

	// Destroys the VCollide associated w/ models
	void DestroyVCollide( studiodata_t *pStudioData );

	// Unserializes the MDL
	studiohdr_t *UnserializeMDL( MDLHandle_t handle, CMDLCacheData &cacheData );

	// Unserializes an animation block from disk
	unsigned char *UnserializeAnimBlock( MDLHandle_t handle, bool bUseAsync, int nBlock );

	// Allocates/frees the anim blocks
	void AllocateAnimBlocks( studiodata_t *pStudioData, int nCount );
	void FreeAnimBlocks( studiodata_t *pStudioData );

	// Allocates/frees the model
	void AllocateVirtualModel( MDLHandle_t handle );
	void FreeVirtualModel( studiodata_t *pStudioData );

	// Purpose: Pulls all submodels/.ani file models into the cache
	void UnserializeAllVirtualModelsAndAnimBlocks( MDLHandle_t handle );

	// Loads/unloads the static meshes
	bool UnserializeHardwareData( MDLHandle_t handle, bool bUseAsync ); // returns false if not ready
	void UnloadHardwareData( studiodata_t *pStudioData );

	// Allocates/frees autoplay sequence list
	void AllocateAutoplaySequences( studiodata_t *pStudioData, int nCount );
	void FreeAutoplaySequences( studiodata_t *pStudioData );

	FSAsyncStatus_t LoadData( const char *pszFilename, const char *pszPathID, bool bAsync, FSAsyncControl_t *pControl, MDLHandle_t hModel ) { return LoadData( pszFilename, pszPathID, nullptr, 0, 0, bAsync, pControl, hModel ); }
	FSAsyncStatus_t LoadData( const char *pszFilename, const char *pszPathID, void *pDest, int nBytes, int nOffset, bool bAsync, FSAsyncControl_t *pControl, MDLHandle_t hModel );
	vertexFileHeader_t *LoadVertexData( studiohdr_t *pStudioHdr );
	vertexFileHeader_t *BuildAndCacheVertexData( studiohdr_t *pStudioHdr, CMDLCacheData &cacheData );
	bool BuildHardwareData( MDLHandle_t handle, studiodata_t *pStudioData, studiohdr_t *pStudioHdr, CMDLCacheData &cacheData );
	void ConvertFlexData( studiohdr_t *pStudioHdr );

	int ProcessPendingAsync( intp iAsync );
	void ProcessPendingAsyncs( MDLCacheDataType_t type = MDLCACHE_NONE );
	bool ClearAsync( MDLHandle_t handle, MDLCacheDataType_t type, int iAnimBlock, bool bAbort = false );

	const char *GetVTXExtension();

	bool HandleCacheNotification( const DataCacheNotification_t &notification  );
	bool GetItemName( DataCacheClientID_t clientId, const void *pItem, char *pDest, unsigned nMaxLen  );

	// Owner side of the cache sections: the data cache calls back into HandleCacheNotification and GetItemName
	IDataCacheClient m_CacheClient;

	bool GetAsyncLoad( MDLCacheDataType_t type );
	bool SetAsyncLoad( MDLCacheDataType_t type, bool bAsync );

	// Attempts to read the platform native file
	std::optional< std::vector< std::byte > > ReadFileNative( char *pFileName, const char *pPath, int nMaxBytes = 0 );

	// Creates a thin cache entry (to be used for model decals) from fat vertex data
	vertexFileHeader_t * CreateThinVertexes( vertexFileHeader_t * originalData, const studiohdr_t * pStudioHdr, int * cacheLength );

	// Creates a null cache entry (showing that vertex data has been loaded, turned into VBs/IBs, and discarded)
	vertexFileHeader_t * CreateNullVertexes( vertexFileHeader_t * originalData, const studiohdr_t * pStudioHdr, int * cacheLength );

	// Processes raw data (from an I/O source) into the cache. Sets the cache state as expected for bad data.
	bool ProcessDataIntoCache( MDLHandle_t handle, CMDLCacheData &cacheData, int iAnimBlock = 0 );

	void BreakFrameLock( bool bModels = true, bool bMesh = true, bool bAnimBlock = true );
	void RestoreFrameLock();

	void ReloadVCollide( MDLHandle_t handle );

	void DisableVCollideLoad( void ) {m_bDisableVCollideLoad = true;}
	void EnableVCollideLoad( void )  {m_bDisableVCollideLoad = false;}

	void DisableFileNotFoundWarnings( void ) {m_bFileNotFoundAllowed = true;}
	void EnableFileNotFoundWarnings( void ) {m_bFileNotFoundAllowed = false;}

	// combined models
	TCombinedStudioData	*GetCombinedData( MDLHandle_t handle );
	void				CheckCombinerFlagChanges( int nNewFlags );
	void				InitCombiner( );
	void				ShutdownCombiner( );
	void				CombinerThread( );
	static uintp		StaticCombinerThread( void *pParam );
	bool				UnserializeCombinedHardwareData( MDLHandle_t handle );
	void				FreeCombinedGeneratedData( studiodata_t *pStudioData );

private:
	IDataCacheSection *m_pModelCacheSection;
	IDataCacheSection *m_pMeshCacheSection;
	IDataCacheSection *m_pAnimBlocksCacheSection;

	int m_nModelCacheFrameLocks;
	int m_nMeshCacheFrameLocks;
	int m_nAnimBlockCacheFrameLocks;

	CMDLHandleTable m_MDLDict;

	IMDLCacheNotify *m_pCacheNotify;

	// Submission order; elements never move, so pointers taken under m_AsyncMutex outlive the lock.
	ks::linked_slot_pool< AsyncInfo_t, intp > m_PendingAsyncs;

	std::recursive_mutex m_QueuedLoadingMutex;
	std::recursive_mutex m_AsyncMutex;

	CTSQueue< studiodata_t * > m_UnloadHandles;

	// combined functionality
	CTSQueue< TCombinedStudioData * >		m_CombinerToBeCombined;
	bool									m_bCombinerReady;
	unsigned								m_nCombinerFlags;
	std::atomic<bool>						m_bCombinerShutdown;
	ThreadHandle_t							m_hCombinerThread;
	CThreadEvent							m_CombinerEvent;
	CThreadEvent							m_CombinerShutdownEvent;
	std::atomic< TCombinedStudioData * >	m_pToBeCombined;
	std::atomic< TCombinedStudioData * >	m_pCombinedCompleted;

	bool m_bLostVideoMemory : 1;
	bool m_bConnected : 1;
	bool m_bInitialized : 1;
	bool m_bDisableVCollideLoad : 1;
	bool m_bFileNotFoundAllowed : 1;

	CModelSwapper m_ModelSwapper;

	CTSQueue< AsyncHardwareLoad_t >	m_QueuedAsyncHardwareLoads;

	friend class CMDLCacheData; // Needs to access ReadFileNative
};

extern IMDLCache *g_pMDLCache;;


//-----------------------------------------------------------------------------
// Critical section helper code
//-----------------------------------------------------------------------------
class CMDLCacheCriticalSection
{
public:
	CMDLCacheCriticalSection( IMDLCache *pCache ) : m_pCache( pCache )
	{
		m_pCache->BeginLock();
	}

	~CMDLCacheCriticalSection()
	{
		m_pCache->EndLock();
	}

private:
	IMDLCache *m_pCache;
};

class CMDLCacheCoarseCriticalSection
{
public:
	CMDLCacheCoarseCriticalSection( IMDLCache *pCache ) : m_pCache( pCache )
	{
		m_pCache->BeginCoarseLock();
	}

	~CMDLCacheCoarseCriticalSection()
	{
		m_pCache->EndCoarseLock();
	}

private:
	IMDLCache *m_pCache;
};


#define MDLCACHE_CRITICAL_SECTION_( pCache ) CMDLCacheCriticalSection cacheCriticalSection(pCache)
#define MDLCACHE_COARSE_LOCK_( pCache ) CMDLCacheCoarseCriticalSection cacheCoarseCriticalSection(pCache)
#define MDLCACHE_CRITICAL_SECTION() MDLCACHE_CRITICAL_SECTION_(mdlcache)
#define MDLCACHE_COARSE_LOCK() MDLCACHE_COARSE_LOCK_(mdlcache)
