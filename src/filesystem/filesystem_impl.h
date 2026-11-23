#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

// The file system's state and private types behind module ks.filesystem.
// gcc ice: GCC 17 rejects a class defined textually after its module was imported, so include this
// header before anything imports ks.filesystem (public/filesystem.h).

import ks.core.basetypes;
import ks.core.platform;
import ks.core.types;
import ks.core.threadtools;
import ks.core.tslist;
import ks.core.vprof;
import ks.platform;
import ks.tier1.appinstance;
import ks.tier1.checksum_crc;
import ks.tier1.checksum_md5;
import ks.tier1.convar;
import ks.tier1.filename_table;
import ks.tier1.iappsystem;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import ks.tier1.intern_pool;
import ks.tier1.keyvalues;
import ks.tier1.map_ops;
import ks.tier1.slot_pool;
import ks.tier1.string_ops;
import ks.tier1.strtools;
import ks.tier1.vector_ops;
import ks.vstdlib.jobthread;
import std;

#include "platform/linux/linux_support.h"
#include "filesystem_types.h"
#include "threadsaferefcountedobject.h"

#define INVALID_HANDLE_VALUE (void *)-1


#define CORRECT_PATH_SEPARATOR '/'
#define INCORRECT_PATH_SEPARATOR '\\'

#define PATHSEPARATOR(c) ((c) == '/')

#define MAX_FILEPATH 512


// Case-insensitive pool of paths and path IDs. Views from it compare by data(); a null data() is "none".
extern ks::intern_pool_mt g_PathIDTable;
inline std::string_view PathIDSymbol( const char *p ) { return p ? g_PathIDTable.intern( p ) : std::string_view(); }

struct DLCCorrupt_t
{
	XCONTENT_DATA	m_ContentData;
};

struct DLCContent_t
{
	XCONTENT_DATA	m_ContentData;
	DWORD			m_LicenseMask;
	int				m_nController;
	char			m_szVolume[8];
	bool			m_bMounted;
	bool			m_bCorrupt;
};

struct CDLCLess
{
	bool operator()( const DLCContent_t& lhs, const DLCContent_t& rhs ) const
	{
		return ( ( lhs.m_LicenseMask & 0xFFFF0000 ) < ( rhs.m_LicenseMask & 0xFFFF0000 ) );
	}
};

enum FileMode_t
{
	FM_BINARY,
	FM_TEXT
};

enum FileType_t
{
	FT_NORMAL,
	FT_PACK_BINARY,
	FT_PACK_TEXT,
};

class IThreadPool;
class CAsyncJobFuliller;
class CBlockingFileItemList;
class CCompiledKeyValuesReader;
class IFileSystem;
class CPackFileHandle;
class CPackFile;
class IFileList;
class CPackedStore;
class CPackedStoreFileHandle;
struct ZIP_PreloadHeader;
struct ZIP_PreloadDirectoryEntry;
class CFileOpenInfo;
class CFileHandleTimer;

class CWhitelistSpecs
{
public:
	IFileList	*m_pWantCRCList;
	IFileList	*m_pAllowFromDiskList;
};
typedef CThreadSafeRefCountedObject<CWhitelistSpecs*> CWhitelistHolder;

//-----------------------------------------------------------------------------

class CIODelayAlarmThread;




class CFileHandle;


enum EFileFlags
{
	k_eFileFlags_None					= 0x0000,

	k_eFileFlagsHasCRC					= 0x0002,	// m_CRC represents the most recently-loaded version of the file. This might be 
													// unset but m_CRC (and k_eFileFlagsGotCRCOnce) could be set, signifying that
													// the file has been opened since last time we calculated the CRC but we didn't
													// calculate a CRC for that file version.
	
	k_eFileFlagsGotCRCOnce				= 0x0008,	// This is set if we EVER had k_eFileFlagsHasCRC set.. m_CRC will still be set in that case,
													// but it'll be the last CRC we calculated and not necessarily 
	
	k_eFileFlagsFailedToLoadLastTime	= 0x0010	// This is used if we had a record of the file and the game tried to open it, but
													// it couldn't be opened. This will happen if the file was loaded from disk, then
													// sv_pure is turned on and the file is forced to not come from disk, but there is no
													// other version. In that case, the game should be told to retry the file
													// next time sv_pure is changed because if sv_pure goes back to 0 it -would- load
													// the file legitimately.
};


class CPathIDFileList;


class CFileInfo
{
public:
	CFileInfo();
	~CFileInfo();
	
	const char* GetFilename();
	const char* GetPathIDString();
	
public:	

	unsigned short	m_Flags;	// This is a combination of EFileFlags.
	CRC32_t			m_CRC;		// The CRC for this file.
	
	CPathIDFileList	*m_pPathIDFileList;
	const char		*m_pFilename;		// Our key in m_pPathIDFileList->m_Files
	
	int				m_iNeedsVerificationListIndex;	// Index into m_NeedsVerificationList or -1 if not in the list.
};


// This tracks a list of files for the specified path ID.
class CPathIDFileList
{
public:
	CPathIDFileList();
	~CPathIDFileList();
	CFileInfo*		FindFileInfo( const char *pFilename );
	CFileInfo*		AddFileInfo( const char *pFilename );

public:
	std::string						m_PathID;				// "" for a null path ID.
	std::map< std::string, std::unique_ptr< CFileInfo >, ks::path_iless >	m_Files;
};


//-----------------------------------------------------------------------------
// This tracks the files that have been opened by the filesystem.
// It remembers that they were loaded off-disk.
// If the filesystem is tracking CRCs, then it will calculate a CRC
// for each file that came off disk.
//
// TODO: This is similar to IFileSystem::m_OpenedFiles - it could probably
// manage both sets of files in the same list. Having 2 separate lists might
// be confusing.
//-----------------------------------------------------------------------------
class CFileTracker
{
public:
	CFileTracker( IFileSystem *pFileSystem );
	~CFileTracker();

	// If this is true, then we'll calculate CRCs for each file that came off disk.
	void	SetWantFileCRCs( bool bWantCRCs );

	// As files are opened, if it is calculating CRCs, it will add those files and their
	// CRCs to the "unverified CRC" list. The client can then ask the server to verify
	// those CRCs to make sure the client is "pure".
	void	MarkAllCRCsUnverified();
	void	MarkAllCRCsVerified( bool bLockMutex=true );

	// Cache a file's CRC. Loads the file and calculates the CRC if we don't have it yet.
	void			CacheFileCRC( const char *pPathID, const char *pRelativeFilename );
	EFileCRCStatus	CheckCachedFileCRC( const char *pPathID, const char *pRelativeFilename, CRC32_t *pCRC );

	// This is like CacheFileCRC, but it assumes that the same file would be found by pPathIDToCopyFrom, so it just
	// copies the CRC record from that path ID into the one in pPathID and avoids a redundant CRC calculation.
	void			CacheFileCRC_Copy( const char *pPathID, const char *pRelativeFilename, const char *pPathIDToCopyFrom );

	// When we don't have a whitelist, it loads files without bothering to calculate their CRCs (we'd only
	// need them on a pure server), but when we get a whitelist, we'll want the CRCs, so it goes back, opens those
	// files, and calculates the CRCs for them.
	void	CalculateMissingCRCs( IFileList *pForceMatchList );

	int		GetUnverifiedCRCFiles( CUnverifiedCRCFile *pFiles, int nMaxFiles );

	// Note that we just opened this file and calculate a CRC for it.
	void	NoteFileLoadedFromDisk( const char *pFilename, const char *pPathID, FileHandle_t fp );
	void	NoteFileFailedToLoad( const char *pFilename, const char *pPathID );
	
	// Get a file info from a specific path ID.
	CFileInfo*	GetFileInfo( const char *pFilename, const char *pPathID );
	
	// Get all file infos with the specified filename (i.e. in all path IDs).
	int			GetFileInfos( CFileInfo **ppFileInfos, int nMaxFileInfos, const char *pFilename );

	// Clear everything.
	void	Clear();

private:
	void					CalculateMissingCRC( const char *pFilename, const char *pPathID );
	CPathIDFileList*		GetPathIDFileList( const char *pPathID, bool bAutoAdd=true );

	CRC32_t					CalculateCRCForFile( FileHandle_t fp );

	void AddToNeedsVerificationList( CFileInfo *pInfo )
	{
		pInfo->m_iNeedsVerificationListIndex = (int)m_NeedsVerificationList.size();
		m_NeedsVerificationList.push_back( pInfo );
	}

private:
	std::vector< CFileInfo * >		m_NeedsVerificationList;	// The list of files that need CRCs verified.
	ks::idict< std::unique_ptr< CPathIDFileList > >	m_PathIDs;
	IFileSystem					*m_pFileSystem;
	std::recursive_mutex				m_Mutex;	// Threads call into here, so we need to be safe.
};


inline const char* CFileInfo::GetFilename()
{
	return m_pFilename;
}

inline const char* CFileInfo::GetPathIDString()
{
	return m_pPathIDFileList->m_PathID.c_str();
}


struct TrackedFile_t
{
	TrackedFile_t()
	{
		m_nFileFraction = 0;
		m_nFilePos = 0;
		m_nLength = 0;
		m_cubSequentialRead = 0;
		m_PackFileID = 0;
		m_nPackFileNumber = 0;
		m_bPackOrVPKFile = false;
		m_bFileInVPK = false;
		m_cubTotalRead = 0;
		m_bInRecentFileList = false;
	}
	CRC32_t m_crcIdentifier;
	std::string m_filename;
	std::string m_path;
	int m_nFileFraction;

	MD5Context_t m_md5ctx;
	FileHash_t m_filehashFinal;
	FileHash_t m_filehashInProgress;
	int m_cubTotalRead;

	int64 m_nFilePos;
	int64 m_nLength;
	int64 m_cubSequentialRead;
	bool m_bInRecentFileList;	// queued in CFileTracker2::m_RecentFileList (or popped without a path)
	int m_PackFileID;
	int m_nPackFileNumber;
	bool m_bPackOrVPKFile;
	bool m_bFileInVPK;

	void RebuildFileName( const char *pFilename, const char *pPathID )
	{
		m_filename = ks::nz( pFilename );
		m_path = ks::nz( pPathID );

		CRC32_t crcFilename;
		CRC32_Init( &crcFilename );
		CRC32_ProcessBuffer( &crcFilename, pFilename, V_strlen( pFilename ) );
		if ( pPathID )
			CRC32_ProcessBuffer( &crcFilename, pPathID, V_strlen( pPathID ) );
		CRC32_Final( &crcFilename );
		m_crcIdentifier = crcFilename;
	}
	static bool Less( const TrackedFile_t& lhs, const TrackedFile_t& rhs )
	{
		if ( lhs.m_crcIdentifier < rhs.m_crcIdentifier )
			return true;
		if ( lhs.m_crcIdentifier > rhs.m_crcIdentifier )
			return false;
		if ( lhs.m_nFileFraction < rhs.m_nFileFraction )
			return true;
		if ( lhs.m_nFileFraction > rhs.m_nFileFraction )
			return false;
		int nCmp = V_strcmp( lhs.m_filename.c_str(), rhs.m_filename.c_str() );
		if ( nCmp < 0 )
			return true;
		if ( nCmp > 0 )
			return false;
		nCmp = V_strcmp( lhs.m_path.c_str(), rhs.m_path.c_str() );
		if ( nCmp < 0 )
			return true;
		return false;
	}
	bool GetCRCValues( FileHash_t *pFileHash );

	void ProcessFileRead( void *dest, std::size_t nBytesRead );


};


struct FileInVPK_t
{
	FileInVPK_t()
	{
		m_PackFileID = 0;
		m_nPackFileNumber = 0;
		m_nFileOffset = 0;
	}
	int m_PackFileID;
	int m_nPackFileNumber;
	int m_nFileOffset;
	int m_idxAllOpenedFiles;

	struct Less
	{
		bool operator()( const FileInVPK_t& lhs, const FileInVPK_t& rhs ) const
		{
			if ( lhs.m_nFileOffset < rhs.m_nFileOffset )
				return true;
			if ( lhs.m_nFileOffset > rhs.m_nFileOffset )
				return false;
			if ( lhs.m_nPackFileNumber < rhs.m_nPackFileNumber )
				return true;
			if ( lhs.m_nPackFileNumber > rhs.m_nPackFileNumber )
				return false;
			if ( lhs.m_PackFileID < rhs.m_PackFileID )
				return true;
			if ( lhs.m_PackFileID > rhs.m_PackFileID )
				return false;
			return false;
		}
	};

};


struct TrackedVPKFile_t
{
	TrackedVPKFile_t()
	{
		m_PackFileID = 0;
		m_nPackFileNumber = 0;
	}
	int m_PackFileID;
	int m_nPackFileNumber;
	int m_nFileFraction;
	int m_idxAllOpenedFiles;

	struct Less
	{
		bool operator()( const TrackedVPKFile_t& lhs, const TrackedVPKFile_t& rhs ) const
		{
			if ( lhs.m_nPackFileNumber < rhs.m_nPackFileNumber )
				return true;
			if ( lhs.m_nPackFileNumber > rhs.m_nPackFileNumber )
				return false;
			if ( lhs.m_nFileFraction < rhs.m_nFileFraction )
				return true;
			if ( lhs.m_nFileFraction > rhs.m_nFileFraction )
				return false;
			if ( lhs.m_PackFileID < rhs.m_PackFileID )
				return true;
			if ( lhs.m_PackFileID > rhs.m_PackFileID )
				return false;
			return false;
		}
	};

};

class StuffToMD5_t
{
public:
	uint8 *m_pubBuffer;
	int m_cubBuffer;
	MD5Value_t m_md5Value;
	int m_PackFileID;
	int m_nPackFileNumber;
	int m_nPackFileFraction;
	int m_idxListSubmittedJobs;
};

class SubmittedMd5Job_t
{
public:
	bool m_bFinished;
	MD5Value_t m_md5Value;
};

class CFileTracker2
{
public:
	CFileTracker2( IFileSystem *pFileSystem );
	~CFileTracker2();
	void InitAsyncThread();
	void ShutdownAsync();

	void MarkAllCRCsUnverified();
	int	GetUnverifiedFileHashes( CUnverifiedFileHash *pFiles, int nMaxFiles );
	EFileCRCStatus CheckCachedFileHash( const char *pPathID, const char *pRelativeFilename, int nFileFraction, FileHash_t *pFileHash );

	unsigned ThreadedProcessMD5Requests();
	int SubmitThreadedMD5Request( uint8 *pubBuffer, int cubBuffer, int PackFileID, int nPackFileNumber, int nPackFileFraction );
	bool			BlockUntilMD5RequestComplete( int iRequest, MD5Value_t *pMd5ValueOut );
	bool			IsMD5RequestComplete( int iRequest, MD5Value_t *pMd5ValueOut );

	int NotePackFileOpened( const char *pRawFileName, const char *pFilename, const char *pPathID, int64 nLength );
	void NotePackFileAccess( const char *pFilename, const char *pPathID, CPackedStoreFileHandle &VPKHandle );
	void NotePackFileRead( CPackedStoreFileHandle &VPKHandle, void *pBuffer, int nReadLength );
	void AddFileHashForVPKFile( int nPackFileNumber, int nFileFraction, int cbFileLen, MD5Value_t &md5, CPackedStoreFileHandle &fhandle );

	void NoteFileLoadedFromDisk( const char *pFilename, const char *pPathID, std::FILE *fp, int64 nLength );
	void RecordFileSeek( std::FILE *fp, int64 pos, int seekType );
	void RecordFileClose( std::FILE *fp );
	void RecordFileRead( void *dest, std::size_t nBytesRead, std::size_t nBytesRequested, std::FILE *fp );
	int ListOpenedFiles( bool bListAll, const char *pchFilenameFind, bool bListRecentFiles );

private:
	int IdxFileFromName( const char *pFilename, const char *pPathID, int nFileFraction, int64 nLength, bool bPackOrVPKFile, bool bRecordInRecentList );

	static const int k_nFileFractionSize = 0x00100000; // 1 MB
	static const int k_nFileFractionMask = 0xFFF00000; // 1 MB

	// Orders file indices by their TrackedFile_t; also accepts a probe TrackedFile_t.
	struct OpenedFileLess
	{
		using is_transparent = void;
		const std::deque< TrackedFile_t > *m_pFiles;
		const TrackedFile_t &At( int i ) const					{ return (*m_pFiles)[i]; }
		const TrackedFile_t &At( const TrackedFile_t &f ) const	{ return f; }
		template < class A, class B >
		bool operator()( const A &a, const B &b ) const			{ return TrackedFile_t::Less( At( a ), At( b ) ); }
	};

	int FindOpenedFile( const TrackedFile_t &probe ) const
	{
		auto it = m_OpenedFilesByName.find( probe );
		return it == m_OpenedFilesByName.end() ? -1 : *it;
	}
	int InsertOpenedFile( const TrackedFile_t &file )
	{
		int idx = (int)m_AllOpenedFiles.size();
		m_AllOpenedFiles.push_back( file );
		m_OpenedFilesByName.insert( idx );
		return idx;
	}

	// Index + 1 is the VPK m_PackFileID that goes over the network; files are never removed.
	std::deque< TrackedFile_t > m_AllOpenedFiles;
	std::set< int, OpenedFileLess > m_OpenedFilesByName{ OpenedFileLess{ &m_AllOpenedFiles } };
	std::map< std::FILE *, int > m_mapAllOpenFiles; // points into m_AllOpenedFiles

	std::set< FileInVPK_t, FileInVPK_t::Less > m_treeFileInVPK;

	std::set< TrackedVPKFile_t, TrackedVPKFile_t::Less > m_treeTrackedVPKFiles;

	std::deque< int > m_RecentFileList; // points into m_AllOpenedFiles
	int m_cMissedReads;
	IFileSystem					*m_pFileSystem;
	std::recursive_mutex				m_Mutex;	// Threads call into here, so we need to be safe.

	bool m_bComputeFileHashes;
	CThreadEvent m_threadEventWorkToDo;
	CThreadEvent m_threadEventWorkCompleted;
	std::atomic<bool> m_bThreadShouldRun;
	ThreadHandle_t m_hWorkThread;

	CTSQueue< StuffToMD5_t >				m_PendingJobs;
	CTSQueue< StuffToMD5_t >				m_CompletedJobs;
	ks::slot_pool< SubmittedMd5Job_t >		m_SubmittedJobs;	// handle + 1 is the request id handed out

	// just stats
	int m_cThreadBlocks;
};

class CFileLoadInfo
{
public:
	bool	m_bDiskLoadDisallowed;		// If this is true, then the file may not be loaded off disk.
};


//-----------------------------------------------------------------------------


//-----------------------------------------------------------------------------

class IFileSystem
{

	friend class CPackFileHandle;
	friend class CPackFile;
	friend class CXZipPackFile;	
	friend class CFileHandle;
	friend class CFileTracker;
	friend class CFileTracker2;
	friend class CFileOpenInfo;

public:

	int				Read( void* pOutput, int size, FileHandle_t file );
	int				Write( void const* pInput, int size, FileHandle_t file );

	// if pathID is NULL, all paths will be searched for the file
	FileHandle_t	Open( const char *pFileName, const char *pOptions, const char *pathID = 0 );
	void			Close( FileHandle_t file );


	void			Seek( FileHandle_t file, int pos, FileSystemSeek_t seekType );
	unsigned int	Tell( FileHandle_t file );
	unsigned int	Size( FileHandle_t file );
	unsigned int	Size( const char *pFileName, const char *pPathID = 0 );

	void			Flush( FileHandle_t file );
	bool			Precache( const char *pFileName, const char *pPathID = 0 );

	bool			FileExists( const char *pFileName, const char *pPathID = 0 );
	bool			IsFileWritable( char const *pFileName, const char *pPathID = 0 );
	bool			SetFileWritable( char const *pFileName, bool writable, const char *pPathID = 0 );

	long			GetFileTime( const char *pFileName, const char *pPathID = 0 );

	//--------------------------------------------------------
	// Reads/writes files to utlbuffers. Use this for optimal read performance when doing open/read/close
	//--------------------------------------------------------
	std::optional< std::vector< std::byte > >	ReadFile( const char *pFileName, const char *pPath, int nMaxBytes = 0, int nStartingByte = 0 );
	bool			WriteFile( const char *pFileName, const char *pPath, std::span< const std::byte > data );
	bool			UnzipFile( const char *pFileName, const char *pPath, const char *pDestination );


	//--------------------------------------------------------
	// Lifetime: the startup code calls Connect, Init, Shutdown, Disconnect in a fixed order.
	//--------------------------------------------------------
	bool			Connect();
	void			Disconnect();
	InitReturnVal_t	Init();
	void			Shutdown();

	//--------------------------------------------------------
	// Search path manipulation
	//--------------------------------------------------------

	// Add paths in priority order (mod dir, game dir, ....)
	// If one or more .pak files are in the specified directory, then they are
	//  added after the file system path
	// If the path is the relative path to a .bsp file, then any previous .bsp file 
	//  override is cleared and the current .bsp is searched for an embedded PAK file
	//  and this file becomes the highest priority search path ( i.e., it's looked at first
	//   even before the mod's file system path ).
	void			AddSearchPath( const char *pPath, const char *pathID, SearchPathAdd_t addType = PATH_ADD_TO_TAIL );
	bool			RemoveSearchPath( const char *pPath, const char *pathID = 0 );

	// Remove all search paths (including write path?)
	void			RemoveAllSearchPaths( void );

	// Remove search paths associated with a given pathID
	void			RemoveSearchPaths( const char *szPathID );

	// This is for optimization. If you mark a path ID as "by request only", then files inside it
	// will only be accessed if the path ID is specifically requested. Otherwise, it will be ignored.
	// If there are currently no search paths with the specified path ID, then it will still
	// remember it in case you add search paths with this path ID.
	void			MarkPathIDByRequestOnly( const char *pPathID, bool bRequestOnly );

	bool			IsFileInReadOnlySearchPath(const char *pPath, const char *pathID = 0);

	// converts a partial path into a full path
	const char		*RelativePathToFullPath( const char *pFileName, const char *pPathID, char *pLocalPath, int localPathBufferSize, PathTypeFilter_t pathFilter = FILTER_NONE, PathTypeQuery_t *pPathType = nullptr );
	// Returns the search path, each path is separated by ;s. Returns the length of the string returned
	int				GetSearchPath( const char *pathID, bool bGetPackFiles, char *pPath, int nMaxLen );

	// interface for custom pack files > 4Gb
	bool			AddPackFile( const char *fullpath, const char *pathID );

	//--------------------------------------------------------
	// File manipulation operations
	//--------------------------------------------------------

	// Deletes a file (on the WritePath)
	void			RemoveFile( char const* pRelativePath, const char *pathID = 0 );

	// Renames a file (on the WritePath)
	bool			RenameFile( char const *pOldPath, char const *pNewPath, const char *pathID = 0 );

	// create a local directory structure
	void			CreateDirHierarchy( const char *path, const char *pathID = 0 );

	// File I/O and info
	bool			IsDirectory( const char *pFileName, const char *pathID = 0 );

	void			FileTimeToString( char* pStrip, int maxCharsIncludingTerminator, long fileTime );

	//--------------------------------------------------------
	// Open file operations
	//--------------------------------------------------------

	void			SetBufferSize( FileHandle_t file, unsigned nBytes );

	bool			IsOk( FileHandle_t file );

	bool			EndOfFile( FileHandle_t file );

	char			*ReadLine( char *pOutput, int maxChars, FileHandle_t file );
	// Don't let SWIG see the attribute or it will complain.
	[[gnu::format(printf, 3, 4)]] int				FPrintf( FileHandle_t file, const char *pFormat, ... );

	//--------------------------------------------------------
	// Dynamic library operations
	//--------------------------------------------------------

	// load/unload modules
	CSysModule 		*LoadModule( const char *pFileName, const char *pPathID = 0, bool bValidatedDllOnly = true );
	void			UnloadModule( CSysModule *pModule );

	//--------------------------------------------------------
	// File searching operations
	//--------------------------------------------------------

	// FindFirst/FindNext. Also see FindFirstEx.
	const char		*FindFirst( const char *pWildCard, FileFindHandle_t *pHandle );
	const char		*FindNext( FileFindHandle_t handle );
	bool			FindIsDirectory( FileFindHandle_t handle );
	void			FindClose( FileFindHandle_t handle );

	// Same as FindFirst, but you can filter by path ID, which can make it faster.
	const char		*FindFirstEx( 
		const char *pWildCard, 
		const char *pPathID,
		FileFindHandle_t *pHandle
		);

	// Searches for a file in all paths and results absolute path names for the file, works in pack files (zip and vpk) too
	// Lets you search for something like sound/sound.cache and get a list of every sound cache
	void			FindFileAbsoluteList( std::vector< std::string > &outAbsolutePathNames, const char *pWildCard, const char *pPathID );

	//--------------------------------------------------------
	// File name and directory operations
	//--------------------------------------------------------

	// FIXME: This method is obsolete! Use RelativePathToFullPath instead!
	// converts a partial path into a full path
	const char		*GetLocalPath( const char *pFileName, char *pLocalPath, int localPathBufferSize );

	// Returns true on success ( based on current list of search paths, otherwise false if 
	//  it can't be resolved )
	bool			FullPathToRelativePath( const char *pFullpath, char *pRelative, int maxlen );

	// Gets the current working directory
	bool			GetCurrentDirectory( char* pDirectory, int maxlen );

	//--------------------------------------------------------
	// Filename dictionary operations
	//--------------------------------------------------------

	FileNameHandle_t	FindOrAddFileName( char const *pFileName );
	bool				String( const FileNameHandle_t& handle, char *buf, int buflen );

	//--------------------------------------------------------
	// Asynchronous file operations
	//--------------------------------------------------------

	//------------------------------------
	// Global operations
	//------------------------------------
			FSAsyncStatus_t	AsyncRead( const FileAsyncRequest_t &request, FSAsyncControl_t *phControl = nullptr )	{ return AsyncReadMultiple( &request, 1, phControl ); 	}
	FSAsyncStatus_t	AsyncReadMultiple( const FileAsyncRequest_t *pRequests, int nRequests,  FSAsyncControl_t *phControls = nullptr );
	FSAsyncStatus_t	AsyncAppend(const char *pFileName, const void *pSrc, int nSrcBytes, bool bFreeMemory, FSAsyncControl_t *pControl = nullptr ) { return AsyncWrite( pFileName, pSrc, nSrcBytes, bFreeMemory, true, pControl ); }
	FSAsyncStatus_t	AsyncAppendFile(const char *pAppendToFileName, const char *pAppendFromFileName, FSAsyncControl_t *pControl = nullptr );
	void			AsyncFinishAll( int iToPriority = 0 );
	void			AsyncFinishAllWrites();
	FSAsyncStatus_t	AsyncFlush();
	bool			AsyncSuspend();
	bool			AsyncResume();

	//------------------------------------
	// Functions to hold a file open if planning on doing mutiple reads. Use is optional,
	// and is taken only as a hint
	//------------------------------------
	FSAsyncStatus_t	AsyncBeginRead( const char *pszFile, FSAsyncFile_t *phFile );
	FSAsyncStatus_t	AsyncEndRead( FSAsyncFile_t hFile );

	//------------------------------------
	// Request management
	//------------------------------------
	FSAsyncStatus_t	AsyncFinish( FSAsyncControl_t hControl, bool wait = true );
	FSAsyncStatus_t	AsyncGetResult( FSAsyncControl_t hControl, void **ppData, int *pSize );
	FSAsyncStatus_t	AsyncAbort( FSAsyncControl_t hControl );
	FSAsyncStatus_t	AsyncStatus( FSAsyncControl_t hControl );
	// set a new priority for a file already in the queue
	FSAsyncStatus_t	AsyncSetPriority(FSAsyncControl_t hControl, int newPriority);
	void			AsyncAddRef( FSAsyncControl_t hControl );
	void			AsyncRelease( FSAsyncControl_t hControl );

	//--------------------------------------------------------
	// Remote resource management
	//--------------------------------------------------------

	// starts waiting for resources to be available
	// returns FILESYSTEM_INVALID_HANDLE if there is nothing to wait on
	WaitForResourcesHandle_t WaitForResources( const char *resourcelist );
	// get progress on waiting for resources; progress is a float [0, 1], complete is true on the waiting being done
	// returns false if no progress is available
	// any calls after complete is true or on an invalid handle will return false, 0.0f, true
	bool			GetWaitForResourcesProgress( WaitForResourcesHandle_t handle, float *progress /* out */ , bool *complete /* out */ );
	// cancels a progress call
	void			CancelWaitForResources( WaitForResourcesHandle_t handle );

	// hints that a set of files will be loaded in near future
	// HintResourceNeed() is not to be confused with resource precaching.
	int				HintResourceNeed( const char *hintlist, int forgetEverything );
	// returns true if a file is on disk
	bool			IsFileImmediatelyAvailable(const char *pFileName);
	
	// copies file out of pak/bsp onto disk (to be accessible by third-party code)
	void			GetLocalCopy( const char *pFileName );

	//--------------------------------------------------------
	// Debugging operations
	//--------------------------------------------------------

	// Dump to printf/OutputDebugString the list of files that have not been closed
	void			PrintOpenedFiles( void );
	void			PrintSearchPaths( void );

	// output
	void			SetWarningFunc( void (*pfnWarning)( const char *fmt, ... ) );
	void			SetWarningLevel( FileWarningLevel_t level );
	void			AddLoggingFunc( void (*pfnLogFunc)( const char *fileName, const char *accessType ) );
	void			RemoveLoggingFunc( FileSystemLoggingFunc_t logFunc );

	// Returns the file system statistics retreived by the implementation.  Returns NULL if not supported.
	const FileSystemStatistics *GetFilesystemStatistics();

	//--------------------------------------------------------
	// Start of new functions after Lost Coast release (7/05)
	//--------------------------------------------------------

	FileHandle_t	OpenEx( const char *pFileName, const char *pOptions, unsigned flags = 0, const char *pathID = 0, char **ppszResolvedFilename = nullptr );

	// Extended version of read provides more context to allow for more optimal reading
	int				ReadEx( void* pOutput, int sizeDest, int size, FileHandle_t file );
	int				ReadFileEx( const char *pFileName, const char *pPath, void **ppBuf, bool bNullTerminate = false, bool bOptimalAlloc = false, int nMaxBytes = 0, int nStartingByte = 0, FSAllocFunc_t pfnAlloc = nullptr );

	FileNameHandle_t	FindFileName( char const *pFileName );

	void SetupPreloadData();
	void DiscardPreloadData();

	// Fixme, we could do these via a string embedded into the compiled data, etc...
	enum KeyValuesPreloadType_t
	{
		TYPE_VMT,
		TYPE_SOUNDEMITTER,
		TYPE_SOUNDSCAPE,
		TYPE_SOUNDOPERATORS,
		NUM_PRELOAD_TYPES
	};

	// If the "PreloadedData" hasn't been purged, then this'll try and instance the KeyValues using the fast path of compiled keyvalues loaded during startup.
	// Otherwise, it'll just fall through to the regular KeyValues loading routines
	KeyValues	*LoadKeyValues( KeyValuesPreloadType_t type, char const *filename, char const *pPathID = 0 );
	bool		LoadKeyValues( KeyValues& head, KeyValuesPreloadType_t type, char const *filename, char const *pPathID = 0 );

	FSAsyncStatus_t	AsyncWrite(const char *pFileName, const void *pSrc, int nSrcBytes, bool bFreeMemory, bool bAppend = false, FSAsyncControl_t *pControl = nullptr );
	// Async read functions with memory blame
	FSAsyncStatus_t			AsyncReadCreditAlloc( const FileAsyncRequest_t &request, const char *pszFile, int line, FSAsyncControl_t *phControl = nullptr )	{ return AsyncReadMultipleCreditAlloc( &request, 1, pszFile, line, phControl ); 	}
	FSAsyncStatus_t	AsyncReadMultipleCreditAlloc( const FileAsyncRequest_t *pRequests, int nRequests, const char *pszFile, int line, FSAsyncControl_t *phControls = nullptr );

	FSAsyncStatus_t AsyncDirectoryScan( const char* pSearchSpec, bool recurseFolders,  void* pContext, FSAsyncScanAddFunc_t pfnAdd, FSAsyncScanCompleteFunc_t pfnDone, FSAsyncControl_t *pControl = nullptr );

	bool			GetFileTypeForFullPath( char const *pFullPath, wchar_t *buf, std::size_t bufSizeInBytes );

	//--------------------------------------------------------
	//--------------------------------------------------------
	std::optional< std::vector< std::byte > >	ReadToVector( FileHandle_t hFile, int nMaxBytes = 0 );

	//--------------------------------------------------------
	// Optimal IO operations
	//--------------------------------------------------------
	bool		GetOptimalIOConstraints( FileHandle_t hFile, unsigned *pOffsetAlign, unsigned *pSizeAlign, unsigned *pBufferAlign );
	unsigned	GetOptimalReadSize( FileHandle_t hFile, unsigned nLogicalSize )
	{
		unsigned align;
		if ( GetOptimalIOConstraints( hFile, &align, nullptr, nullptr ) )
			return AlignValue( nLogicalSize, align );
		else
			return nLogicalSize;
	}
	void		*AllocOptimalReadBuffer( FileHandle_t hFile, unsigned nSize = 0, unsigned nOffset = 0 );
	void		FreeOptimalReadBuffer( void * );

	//--------------------------------------------------------
	//
	//--------------------------------------------------------
	void		BeginMapAccess();
	void		EndMapAccess();

	// Returns true on success, otherwise false if it can't be resolved
	bool		FullPathToRelativePathEx( const char *pFullpath, const char *pPathId, char *pRelative, int maxlen );

	int			GetPathIndex( const FileNameHandle_t &handle );
	long		GetPathTime( const char *pPath, const char *pPathID );


	//--------------------------------------------------------
	// Whitelisting for pure servers.
	//--------------------------------------------------------

	// This should be called ONCE at startup. Multiplayer games (gameinfo.txt does not contain singleplayer_only)
	// want to enable this so sv_pure works.
	void			EnableWhitelistFileTracking( bool bEnable, bool bCacheAllVPKHashes, bool bRecalculateAndCheckHashes );

	// File hashes only matter to a pure server we are connected to. While we host the game ourselves,
	// hashing every file read is pure cost, so the engine pauses tracking for a local server.
	// Files loaded meanwhile have no hash.
	void			PauseWhitelistFileTracking( bool bPause ) { m_bWhitelistTrackingPaused = bPause; }

	// This is called when the client connects to a server using a pure_server_whitelist.txt file.
	//
	// Files listed in pWantCRCList will have CRCs calculated for them IF they come off disk
	// (and those CRCs will come out of GetUnverifiedCRCFiles).
	//
	// Files listed in pAllowFromDiskList will be allowed to load from disk. All other files will
	// be forced to not come from disk.
	//
	// The filesystem hangs onto the whitelists you pass in here, and it will Release() them when it closes down
	// or when you call this function again.
	//
	// NOTE: The whitelists you pass in here will be accessed from multiple threads, so make sure the 
	//       IsFileInList function is thread safe.
	//
	// If pFilesToReload is non-null, the filesystem will hand back a list of files that should be reloaded because they
	// are now "dirty". For example, if you were on a non-pure server and you loaded a certain model, and then you connected
	// to a pure server that said that model could not come from disk, then pFilesToReload would specify that model
	// and the engine should reload it.
	//
	// Be sure to call Release() on pFilesToReload.
	void			RegisterFileWhitelist( IFileList *pWantCRCList, IFileList *pAllowFromDiskList, IFileList **pFilesToReload );

	// Called when the client logs onto a server. Any files that came off disk should be marked as 
	// unverified because this server may have a different set of files it wants to guarantee.
	void			MarkAllCRCsUnverified();

	// As the server loads whitelists when it transitions maps, it calls this to calculate CRCs for any files marked
	// with check_crc.   Then it calls CheckCachedFileCRC later when it gets client requests to verify CRCs.
	void			CacheFileCRCs( const char *pPathname, ECacheCRCType eType, IFileList *pFilter );
	EFileCRCStatus	CheckCachedFileHash( const char *pPathID, const char *pRelativeFilename, int nFileFraction, FileHash_t *pFileHash );

	// Fills in the list of files that have been loaded off disk and have not been verified.
	// Returns the number of files filled in (between 0 and nMaxFiles).
	//
	// This also removes any files it's returning from the unverified CRC list, so they won't be
	// returned from here again.
	// The client sends batches of these to the server to verify.
	int				GetUnverifiedFileHashes( CUnverifiedFileHash *pFiles, int nMaxFiles );
	
	// Control debug message output.
	// Pass a combination of WHITELIST_SPEW_ flags.
	int				GetWhitelistSpewFlags();
	void			SetWhitelistSpewFlags( int flags );

	// Installs a callback used to display a dirty disk dialog
	void			InstallDirtyDiskReportFunc( FSDirtyDiskReportFunc_t func );


	int				GetSearchPathID( char *pPath, int nMaxLen );
	bool			FixupSearchPathsAfterInstall();
	

	void AddVPKFile( char const *pszName, SearchPathAdd_t addType = PATH_ADD_TO_TAIL );
	void RemoveVPKFile( char const *pszName );
	void GetVPKFileNames( std::vector< std::string > &destVector );
	void			RemoveAllMapSearchPaths();
	void			SyncDvdDevCache();

	bool			GetStringFromKVPool( CRC32_t poolKey, unsigned int key, char *pOutBuff, int buflen );

	bool			DiscoverDLC( int iController );
	int				IsAnyDLCPresent( bool *pbDLCSearchPathMounted = nullptr );
	bool			GetAnyDLCInfo( int iDLC, unsigned int *pLicenseMask, wchar_t *pTitleBuff, int nOutTitleSize );
	int				IsAnyCorruptDLC();
	bool			GetAnyCorruptDLCInfo( int iCorruptDLC, wchar_t *pTitleBuff, int nOutTitleSize );
	bool			AddDLCSearchPaths();
	bool			IsSpecificDLCPresent( unsigned int nDLCPackage );
	
	// call this to look for CPU-hogs during loading processes. When you set this, a breakpoint
	// will be issued whenever the indicated # of seconds go by without an i/o request.  Passing
	// 0.0 will turn off the functionality.
	void            SetIODelayAlarm( float flThreshhold );

	bool			AddXLSPUpdateSearchPath( const void *pData, int nSize );
	
	IIoStats		*GetIoStats();

	void			CacheAllVPKFileHashes( bool bCacheAllVPKHashes, bool bRecalculateAndCheckHashes );
	bool			CheckVPKFileHash( int PackFileID, int nPackFileNumber, int nFileFraction, MD5Value_t &md5Value );

	void			GetVPKFileStatisticsKV( KeyValues *pKV );

	// Whether the game should reload a file, given the whitelist now in force (see RegisterFileWhitelist)
	bool			ShouldGameReloadFile( const char *pFilename );


	//--------------------------------------------------------
	// Implementation
	//--------------------------------------------------------
public:
	IFileSystem();
	~IFileSystem();
	IFileSystem( const IFileSystem & ) = delete;
	IFileSystem &operator=( const IFileSystem & ) = delete;


	void						InitAsync();
	void						ShutdownAsync();

	void						ParsePathID( const char* &pFilename, const char* &pPathID, char tempPathID[MAX_PATH] );

	// file handling

 
	int							FVPrintf( FileHandle_t file, const char *pFormat, std::va_list args );

	// Reads/writes whole files

	// Optimal buffer

	// Remote resources: everything is local

	// Gets the current working directory


	// returns true if the file is a directory

	// path info

	// removes a file from disk


	// Purpose: Removes all search paths for a given pathID, such as all "GAME" paths.

	// STUFF FROM IFileSystem



	




	
	void						CacheFileCRCs_R( const char *pPathname, ECacheCRCType eType, IFileList *pFilter, std::set< std::string, ks::iless > &searchPathNames );


	// Returns the file system statistics retreived by the implementation.  Returns NULL if not supported.
	
	// GetVPKFileStatisticsKV

	// Load dlls

	//--------------------------------------------------------
	// asynchronous file loading
	//--------------------------------------------------------


	//--------------------------------------------------------
	// pack files
	//--------------------------------------------------------
	bool						AddPackFileFromPath( const char *pPath, const char *pakfile, bool bCheckForAppendedPack, const char *pathID );

	// converts a partial path into a full path
	// can be filtered to restrict path types and can provide info about resolved path
	// Returns the search path, each path is separated by ;s. Returns the length of the string returned



	FSAsyncStatus_t				SyncRead( const FileAsyncRequest_t &request );
	FSAsyncStatus_t				SyncWrite(const char *pszFilename, const void *pSrc, int nSrcBytes, bool bFreeMemory, bool bAppend );
	FSAsyncStatus_t				SyncAppendFile(const char *pAppendToFileName, const char *pAppendFromFileName );
	FSAsyncStatus_t				SyncGetFileSize( const FileAsyncRequest_t &request );
	void						DoAsyncCallback( const FileAsyncRequest_t &request, void *pData, int nBytesRead, FSAsyncStatus_t result );


	// If the "PreloadedData" hasn't been purged, then this'll try and instance the KeyValues using the fast path of compiled keyvalues loaded during startup.
	// Otherwise, it'll just fall through to the regular KeyValues loading routines

	bool				IsLaunchedFromXboxHDD() { return m_bLaunchedFromXboxHDD; }
	bool				IsInstalledToXboxHDDCache() { return m_bFoundXboxImageInCache; }
	bool				IsDVDHosted() { return m_bDVDHosted; }
	bool				IsInstallAllowed() { return m_bAllowXboxInstall; }

	FSDirtyDiskReportFunc_t		GetDirtyDiskReportFunc() { return m_DirtyDiskReportFunc; }



	void						BuildExcludeList();
	bool						FixupFATXFilename( const char *pFilename, char *pOutFilename, int nOutSize );

	void						PrintDLCInfo();


public:
	//------------------------------------
	// Synchronous path for file operations
	//------------------------------------
	class CPathIDInfo
	{
	public:
		std::string_view GetPathID() const;
		const char* GetPathIDString() const;
		void SetPathID( std::string_view id );

	public:
		// See MarkPathIDByRequestOnly.
		bool m_bByRequestOnly;

	private:
		std::string_view m_PathID;
		const char *m_pDebugPathID;
	};

	////////////////////////////////////////////////
	// IMPLEMENTATION DETAILS FOR IFileSystem //
	////////////////////////////////////////////////

	class CSearchPath
	{
		// One counted reference to a pack file: copies AddRef, moves transfer.
		class CPackFileRef
		{
		public:
			CPackFileRef() = default;
			CPackFileRef( const CPackFileRef &src );
			CPackFileRef( CPackFileRef &&src ) noexcept : m_p( std::exchange( src.m_p, nullptr ) ) {}
			CPackFileRef &operator=( CPackFileRef src ) noexcept { std::swap( m_p, src.m_p ); return *this; }
			~CPackFileRef();

			void Adopt( CPackFile *p ) { *this = CPackFileRef(); m_p = p; }	// takes over the caller's reference
			CPackFile *Get() const { return m_p; }

		private:
			CPackFile *m_p = nullptr;
		};

	public:
							CSearchPath( void );

		const char* GetPathString() const;
		
		// Path ID ("game", "mod", "gamebin") accessors.
		std::string_view GetPathID() const;
		const char* GetPathIDString() const;

		// Search path (c:\hl2\hl2) accessors.
		void SetPath( std::string_view id );
		std::string_view GetPath() const;

		void SetPackFile(CPackFile *pPackFile) { m_pPackFile.Adopt( pPackFile ); }
		CPackFile *GetPackFile() const { return m_pPackFile.Get(); }

		int					m_storeId;

		// Used to track if its search 
		CPathIDInfo			*m_pPathIDInfo;

		bool				m_bIsDvdDevPath;

	private:
		std::string_view	m_Path;
		const char			*m_pDebugPath;
		CPackFileRef		m_pPackFile;
	public:
		bool				m_bIsLocalizedPath;
	};

	static void MarkLocalizedPath( CSearchPath *sp );

	class CSearchPathsVisits
	{
	public:
		void Reset()
		{
			m_Visits.clear();
		}

		bool MarkVisit( const CSearchPath &searchPath )
		{
			if ( ks::find_index( m_Visits, searchPath.m_storeId ) == -1 )
			{
				m_Visits.push_back( searchPath.m_storeId );
				return false;
			}
			return true;
		}

	private:
		std::vector< int > m_Visits;	// This is a copy of IDs for the search paths we've visited, so 
	};

	class CSearchPathsIterator
	{
	public:
		CSearchPathsIterator( IFileSystem *pFileSystem, const char **ppszFilename, const char *pszPathID, PathTypeFilter_t pathTypeFilter = FILTER_NONE )
		  : m_iCurrent( -1 ),
			m_PathTypeFilter( pathTypeFilter ),
			m_bExcluded( false )
		{
			char tempPathID[MAX_PATH];
			if ( *ppszFilename && (*ppszFilename)[0] == '/' && (*ppszFilename)[1] == '/' ) // ONLY '//' (and not '\\') for our special format
			{
				// Allow for UNC-type syntax to specify the path ID.
				pFileSystem->ParsePathID( *ppszFilename, pszPathID, tempPathID );
			}
			if ( pszPathID )
			{
				m_pathID = PathIDSymbol( pszPathID );
			}

			if ( *ppszFilename && !V_IsAbsolutePath( *ppszFilename ) )
			{
				// Copy paths to minimize mutex lock time
				pFileSystem->m_SearchPathsMutex.lock();
				CopySearchPaths( pFileSystem->m_SearchPaths );
				pFileSystem->m_SearchPathsMutex.unlock();
				V_strncpy( m_Filename, *ppszFilename, sizeof( m_Filename ) );
				V_FixSlashes( m_Filename );
			}
			else
			{
				// If it's an absolute path, it isn't worth using the paths at all. Simplify
				// client logic by pretending there's a search path of 1
				m_EmptyPathIDInfo.m_bByRequestOnly = false;
				m_EmptySearchPath.m_pPathIDInfo = &m_EmptyPathIDInfo;
				m_EmptySearchPath.SetPath( m_pathID );
				m_EmptySearchPath.m_storeId = -1;
				m_Filename[0] = '\0';
			}
		}

		CSearchPathsIterator( IFileSystem *pFileSystem, const char *pszPathID, PathTypeFilter_t pathTypeFilter = FILTER_NONE )
		  : m_iCurrent( -1 ),
			m_PathTypeFilter( pathTypeFilter ),
			m_bExcluded( false )
		{
			if ( pszPathID ) 
			{
				m_pathID =  PathIDSymbol( pszPathID );
			}
			// Copy paths to minimize mutex lock time
			pFileSystem->m_SearchPathsMutex.lock();
			CopySearchPaths( pFileSystem->m_SearchPaths );
			pFileSystem->m_SearchPathsMutex.unlock();
			m_Filename[0] = '\0';
		}

		CSearchPath *GetFirst();
		CSearchPath *GetNext();

	private:
		CSearchPathsIterator( const  CSearchPathsIterator & );
		void operator=(const CSearchPathsIterator &);
		void CopySearchPaths( const std::vector< CSearchPath >	&searchPaths )
		{
			m_SearchPaths = searchPaths;	// each copy AddRefs its pack file
		}

		int							m_iCurrent;
		std::string_view			m_pathID;
		std::vector< CSearchPath > 	m_SearchPaths;
		CSearchPathsVisits			m_visits;
		CSearchPath					m_EmptySearchPath;
		CPathIDInfo					m_EmptyPathIDInfo;
		PathTypeFilter_t			m_PathTypeFilter;
		char						m_Filename[MAX_PATH];	// set for relative names only
		bool						m_bExcluded;
	};

	friend class CSearchPathsIterator;

	struct FindData_t
	{
		WIN32_FIND_DATA		findData;
		int					currentSearchPathID;
		std::vector< char >	wildCardString;
		HANDLE				findHandle;
		CSearchPathsVisits	m_VisitedSearchPaths;	// This is a copy of IDs for the search paths we've visited, so avoids searching duplicate paths.
		int					m_CurrentStoreID;		// CSearchPath::m_storeId of the current search path.
		
		std::string_view	m_FilterPathID;			// What path ID are we looking at? Ignore all others. (Only set by FindFirstEx).
		
		std::set< std::string, ks::iless >	m_VisitedFiles;			// We go through the search paths in priority order, and we use this to make sure
													// that we don't return the same file more than once.
		std::vector< std::string >		m_fileMatchesFromVPK;
		std::vector< std::string >		m_dirMatchesFromVPK;
	};

	friend class CSearchPath;

	CWhitelistHolder	m_FileWhitelist;
	int					m_WhitelistSpewFlags; // Combination of WHITELIST_SPEW_ flags.

	// logging functions
	std::vector< FileSystemLoggingFunc_t > m_LogFuncs;

	std::recursive_mutex m_SearchPathsMutex;
	std::vector< CSearchPath > m_SearchPaths;
	std::vector< std::unique_ptr< CPathIDInfo > > m_PathIDInfos;
	ks::slot_pool< FindData_t, FileFindHandle_t > m_FindData;

	std::vector< CFileHandleTimer* > m_FileHandleTimers;				// Used to debug approximate times for each file read
	std::recursive_mutex m_FileHandleTimersMutex;

	int m_iMapLoad;

	// Global list of pack file handles
	std::vector< CPackFile * > m_ZipFiles;

	std::FILE *m_pLogFile;
	bool m_bOutputDebugString;

	IThreadPool *	m_pThreadPool;

	// Statistics:
	FileSystemStatistics m_Stats;

	float m_flDelayLimit;
	float m_flLastIOTime;

	
	[[gnu::always_inline]] inline void NoteIO( void )
	{
		if ( m_pDelayThread )
		{
			m_flLastIOTime = Plat_FloatTime();
		}
	}
	
	CIODelayAlarmThread *m_pDelayThread;


	CFileTracker2	m_FileTracker2;

protected:
	//----------------------------------------------------------------------------
	// Purpose: Functions implementing basic file system behavior.
	//----------------------------------------------------------------------------
	std::FILE *FS_fopen( const char *filename, const char *options, unsigned flags, int64 *size, CFileLoadInfo *pInfo );
	void FS_setbufsize( std::FILE *fp, unsigned nBytes );
	void FS_fclose( std::FILE *fp );
	void FS_fseek( std::FILE *fp, int64 pos, int seekType );
	long FS_ftell( std::FILE *fp );
	int FS_feof( std::FILE *fp );
	std::size_t FS_fread( void *dest, std::size_t size, std::FILE *fp ) { return FS_fread( dest, (std::size_t)-1, size, fp ); }
	std::size_t FS_fread( void *dest, std::size_t destSize, std::size_t size, std::FILE *fp );
    std::size_t FS_fwrite( const void *src, std::size_t size, std::FILE *fp );
	bool FS_setmode( std::FILE *fp, FileMode_t mode );
	std::size_t FS_vfprintf( std::FILE *fp, const char *fmt, std::va_list list );
	int FS_ferror( std::FILE *fp );
	int FS_fflush( std::FILE *fp );
	char *FS_fgets( char *dest, int destSize, std::FILE *fp );
	int FS_stat( const char *path, ks::platform::file_info *buf );
	bool FS_setwritable( const char *path, bool writable );
	HANDLE FS_FindFirstFile( const char *findname, WIN32_FIND_DATA *dat);
	bool FS_FindNextFile(HANDLE handle, WIN32_FIND_DATA *dat);
	bool FS_FindClose(HANDLE handle);
	int FS_GetSectorSize( std::FILE * );

	void GetFileNameForHandle( FileHandle_t handle, char *buf, std::size_t buflen );

protected:
	//-----------------------------------------------------------------------------
	// Purpose: For tracking unclosed files
	// NOTE:  The symbol table could take up memory that we don't want to eat here.
	// In that case, we shouldn't store them in a table, or we should store them as locally allocates stings
	//  so we can control the size
	//-----------------------------------------------------------------------------
	class COpenedFile
	{
	public:
		bool operator==( const COpenedFile& src ) const { return src.m_pFile == m_pFile; }

		void		SetName( char const *name ) { m_Name = name; }
		char const	*GetName( void ) const { return m_Name.empty() ? "???" : m_Name.c_str(); }

		std::FILE		*m_pFile = nullptr;
		std::string	m_Name;
	};

	std::recursive_mutex m_OpenedFilesMutex;
	std::vector< COpenedFile >	m_OpenedFiles;
	ks::idict< bool >			m_NonexistingFilesExtensions;

	FileWarningLevel_t			m_fwLevel;
	void						(*m_pfnWarning)( const char *fmt, ... );

	std::FILE						*Trace_FOpen( const char *filename, const char *options, unsigned flags, int64 *size, CFileLoadInfo *pInfo=nullptr );
	void						Trace_FClose( std::FILE *fp );
	void						Trace_FRead( int size, std::FILE* file );
	void						Trace_FWrite( int size, std::FILE* file );

	void						Trace_DumpUnclosedFiles( void );

public:
	void						LogAccessToFile( char const *accesstype, char const *fullpath, char const *options );
	void						FileSystemWarning( FileWarningLevel_t level, const char *fmt, ... );

protected:
	// Note: if pFoundStoreID is passed in, then it will set that to the CSearchPath::m_storeId value of the search path it found the file in.
	const char*					FindFirstHelper( const char *pWildCard, const char *pPathID, FileFindHandle_t *pHandle, int *pFoundStoreID );
	bool						FindNextFileHelper( FindData_t *pFindData, int *pFoundStoreID );

	void 						FindFileAbsoluteListHelper( std::vector< std::string > &outAbsolutePathNames, FindData_t &findData, const char *pAbsoluteFindName );

	void						AddMapPackFile( const char *pPath, const char *pPathID, SearchPathAdd_t addType );
	void						AddPackFiles( const char *pPath, std::string_view pathID, SearchPathAdd_t addType, int iForceInsertIndex = 0 );
	bool						PreparePackFile( CPackFile &packfile, int offsetofpackinmetafile, int64 filelen );


	// Goes through all the search paths (or just the one specified) and calls FindFile on them. Returns the first successful result, if any.
	FileHandle_t				FindFileInSearchPaths( const char *pFileName, const char *pOptions, const char *pathID, unsigned flags, char **ppszResolvedFilename = nullptr, bool bTrackCRCs=false );

	bool						HandleOpenFromZipFile( CFileOpenInfo &openInfo );
	void		 				HandleOpenFromPackFile( CPackFile *pPackFile, CFileOpenInfo &openInfo );
	void						HandleOpenRegularFile( CFileOpenInfo &openInfo, bool bIsAbsolutePath );

	FileHandle_t				FindFile( const CSearchPath *path, const char *pFileName, const char *pOptions, unsigned flags, char **ppszResolvedFilename = nullptr, bool bTrackCRCs=false );
	int							FastFindFile( const CSearchPath *path, const char *pFileName );
	long						FastFileTime( const CSearchPath *path, const char *pFileName );

	const char					*GetWritePath( const char *pFilename, const char *pathID );

	// Computes a full write path
	void						ComputeFullWritePath( char* pDest, int maxlen, const char *pWritePathID, char const *pRelativePath );

	void						AddSearchPathInternal( const char *pPath, const char *pathID, SearchPathAdd_t addType, bool bAddPackFiles, int iForceInsertIndex = 0 );

	// Opens a file for read or write
	FileHandle_t OpenForRead( const char *pFileName, const char *pOptions, unsigned flags, const char *pathID, char **ppszResolvedFilename = nullptr );
	FileHandle_t OpenForWrite( const char *pFileName, const char *pOptions, const char *pathID );
	CSearchPath *FindWritePath( const char *pFilename, const char *pathID );

	// Helper function for fs_log file logging
	void LogFileAccess( const char *pFullFileName );

	bool LookupKeyValuesRootKeyName( char const *filename, char const *pPathID, char *rootName, std::size_t bufsize );

	// If bByRequestOnly is -1, then it will default to false if it doesn't already exist, and it 
	// won't change it if it does already exist. Otherwise, it will be set to the value of bByRequestOnly.
	CPathIDInfo*				FindOrAddPathIDInfo( std::string_view id, int bByRequestOnly );
	static bool					FilterByPathID( const CSearchPath *pSearchPath, std::string_view pathID );	// defined in packfile.h

	// Global/shared filename/path table
	ks::filename_table			m_FileNames;

	// This manages most of the info we use for pure servers (whether files came from off-disk, their CRCs, which ones are unverified, etc).
	CFileTracker	m_FileTracker;
	bool			m_bWhitelistTrackingPaused = false;
	int				m_WhitelistFileTrackingEnabled;	// -1 if unset, 0 if disabled (single player), 1 if enabled (multiplayer).
	FSDirtyDiskReportFunc_t m_DirtyDiskReportFunc;

	static std::string_view		m_GamePathID;
	static std::string_view		m_BSPPathID;

	static bool					m_bFoundXboxImageInCache;
	static bool					m_bLaunchedFromXboxHDD;
	static bool					m_bDVDHosted;
	static bool					m_bAllowXboxInstall;
	static bool					m_bSearchPathsPatchedAfterInstall;

	// Pack exclude paths are strictly for 360 to allow holes in search paths and pack files
	// which fall through to support new or dynamic data on the host pc.
	struct ExcludeFilePath_t
	{
		FileNameHandle_t m_hName;
		FileNameHandle_t m_hFixedName;
	};
	static std::vector< FileNameHandle_t > m_ExcludeFilePaths;
	std::vector< CPackedStore * > m_VPKFiles;
	std::set< std::string, ks::iless > m_VPKDirectories;
	CPackedStoreFileHandle FindFileInVPKs( const char *pFileName );

	static std::flat_multiset< DLCContent_t, CDLCLess > m_DLCContents;
	static std::vector< DLCCorrupt_t > m_CorruptDLC;
};

inline std::string_view IFileSystem::CPathIDInfo::GetPathID() const
{
	return m_PathID;
}


inline const char* IFileSystem::CPathIDInfo::GetPathIDString() const
{
	return ks::nz( m_PathID.data() );
}


inline const char* IFileSystem::CSearchPath::GetPathString() const
{
	return ks::nz( m_Path.data() );
}


inline void IFileSystem::CPathIDInfo::SetPathID( std::string_view sym )
{
	m_PathID = sym;
	m_pDebugPathID = GetPathIDString();
}


inline std::string_view IFileSystem::CSearchPath::GetPathID() const
{
	return m_pPathIDInfo->GetPathID();
}


inline const char* IFileSystem::CSearchPath::GetPathIDString() const
{
	return m_pPathIDInfo->GetPathIDString();
}


inline void IFileSystem::CSearchPath::SetPath( std::string_view id )
{
	m_Path = id;
	m_pDebugPath = ks::nz( m_Path.data() );
	MarkLocalizedPath( this );
}


inline std::string_view IFileSystem::CSearchPath::GetPath() const
{
	return m_Path;
}








// singleton accessor
IFileSystem *BaseFileSystem();
