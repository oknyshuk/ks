#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

// File and pack file handles of the file system (filesystem sources only).

#include "filesystem_impl.h"
#include "vpklib/packedstore.h"
#include "zip_uncompressed.h"

class CFileHandle
{
public:
	CFileHandle( IFileSystem* fs );
	~CFileHandle();

	void	Init( IFileSystem* fs );

	int		GetSectorSize();
	bool	IsOK();
	void	Flush();
	void	SetBufferSize( int nBytes );

	int		Read( void* pBuffer, int nLength );
	int		Read( void* pBuffer, int nDestSize, int nLength );

	int		Write( const void* pBuffer, int nLength );
	int		Seek( int64 nOffset, int nWhence );
	int		Tell();
	int		Size();

	int64 AbsoluteBaseOffset();
	bool	EndOfFile();

	char *m_pszTrueFileName;
	char const *Name() const { return m_pszTrueFileName ? m_pszTrueFileName : ""; }

	void SetName( char const *pName )
	{
		contract_assert( pName );
		contract_assert( !m_pszTrueFileName );
		int len = V_strlen( pName );
		m_pszTrueFileName = new char[len + 1];
		std::memcpy( m_pszTrueFileName, pName, len + 1 );
	}

	CPackFileHandle		*m_pPackFileHandle;
	CPackedStoreFileHandle m_VPKHandle;
	int64				m_nLength;
	FileType_t			m_type;
	std::FILE				*m_pFile;

protected:
	IFileSystem		*m_fs;

	enum
	{
	    // lwss: fix compiler warning with multi-char character constants.
	    // tested and these were the same order, although still not portable.
		MAGIC = 0x43464861, // 'CFHa',
		FREE_MAGIC = 0x4672654D // 'FreM'
	};
	unsigned int	m_nMagic;

	bool IsValid() const;
};

// A pack file handle - essentially represents a file inside the pack file.  
// Note, there is no provision for compression here at the current time.
class CPackFileHandle
{
public:
	inline CPackFileHandle( CPackFile* pOwner, int64 nBase, unsigned int nLength, unsigned int nIndex = -1, unsigned int nFilePointer = 0 );
	inline ~CPackFileHandle();

	int				Read( void* pBuffer, int nDestSize, int nBytes );
	int				Seek( int nOffset, int nWhence );
	int				Tell() { return m_nFilePointer; }
	int				Size() { return m_nLength; }

	inline void		SetBufferSize( int nBytes );
	inline int		GetSectorSize();
	inline int64	AbsoluteBaseOffset();

protected:
	int64			m_nBase;			// Base offset of the file inside the pack file.
	unsigned int	m_nFilePointer;		// Current seek pointer (0 based from the beginning of the file).
	CPackFile*		m_pOwner;			// Pack file that owns this handle
	unsigned int	m_nLength;			// Length of this file.
	unsigned int	m_nIndex;			// Index into the pack's directory table
};

//-----------------------------------------------------------------------------

class CPackFile
{		
public:

	CPackFile( IFileSystem* fs, void *pSection = nullptr );
	~CPackFile();

	// Reference counting: a pack file is shared by the search paths and handles that use it. Starts at one.
	int AddRef() { return m_iRefs.fetch_add( 1 ) + 1; }
	int Release()
	{
		int result = m_iRefs.fetch_sub( 1 ) - 1;
		if ( !result )
			delete this;
		return result;
	}

	// The means by which you open files:
	CFileHandle *OpenFile( const char *pFileName, const char *pOptions = "rb" );

	// Loads the pack file
	bool Prepare( int64 fileLen = -1, int64 nFileOfs = 0 );
	bool FindFile( const char *pFilename, int &nIndex, int64 &nOffset, int &nLength );

	// This is the core IO routine for reading anything from a pack file, everything should go through here at some point
	int ReadFromPack( int nIndex, void* buffer, int nDestBytes, int nBytes, int64 nOffset );
	
	// Reads from the underlying file or VPK, without the preload data
	int ReadFromPackDirect( int nIndex, void* buffer, int nDestBytes, int nBytes, int64 nOffset );
	
	// Returns the filename for a given file in the pack. Returns true if a filename is found, otherwise buffer is filled with "unknown"
	bool IndexToFilename( int nIndex, char *pBuffer, int nBufferSize );

	inline int GetSectorSize();

	void SetupPreloadData();
	void DiscardPreloadData();
	int64 GetPackFileBaseOffset() { return m_nBaseOffset; }

	CRC32_t GetKVPoolKey();
	bool GetStringFromKVPool( unsigned int key, char *pOutBuff, int buflen );

	// Note: threading model for pack files assumes that data
	// is segmented into pack files that aggregate files
	// meant to be read in one thread. Performance characteristics
	// tuned for that case
	std::recursive_mutex	m_mutex;

	// Path management:
	void SetPath( std::string_view path ) { m_Path = path; }
	std::string_view GetPath() const	{ contract_assert( m_Path.data() ); return m_Path; }
	std::string_view	m_Path;

	// possibly embedded pack
	int64				m_nBaseOffset;

	std::string			m_ZipName;

	bool				m_bIsMapPath;
	long				m_lPackFileTime;

	int					m_refCount;
	int					m_nOpenFiles;

	std::FILE				*m_hPackFileHandleFS;
	CPackedStoreFileHandle m_hPackFileHandleVPK;
	bool				m_bIsExcluded;

	int					m_PackFileID;
protected:
	std::atomic<int>	m_iRefs;
	int64				m_FileLength;
	IFileSystem		*m_fs;

	friend class		CPackFileHandle;

protected:
	#pragma pack(1)

	typedef struct
	{
		char name[ 112 ];
		int64 filepos;
		int64 filelen;
	} packfile64_t;

	typedef struct
	{
		char id[ 4 ];
		int64 dirofs;
		int64 dirlen;
	} packheader64_t;

	typedef struct
	{
		char id[ 8 ];
		int64 packheaderpos;
		int64 originalfilesize;
	} packappenededheader_t;

	#pragma pack()

	// A Pack file directory entry:
	class CPackFileEntry
	{
	public:
		unsigned int		m_nPosition;
		unsigned int		m_nLength;
		unsigned int		m_HashName;
		unsigned short		m_nPreloadIdx;
		unsigned short		pad;
		FileNameHandle_t	m_hDebugFilename;
	};

	// Find a file inside a pack file:
	const CPackFileEntry* FindFile( const char* pFileName );

	// Entries to the individual files stored inside the pack file, sorted by m_HashName.
	// Positions are the entry indices handed out by FindFile.
	std::vector< CPackFileEntry > m_PackFiles;

	bool						GetOffsetAndLength( const char *FileName, int &nBaseIndex, int64 &nFileOffset, int &nLength );

	// Preload Support
	ZIP_PreloadDirectoryEntry*	GetPreloadEntry( int nEntryIndex );

	int64						m_nPreloadSectionOffset;
	unsigned int				m_nPreloadSectionSize;
	ZIP_PreloadHeader			*m_pPreloadHeader;
	unsigned short*				m_pPreloadRemapTable;
	ZIP_PreloadDirectoryEntry	*m_pPreloadDirectory;
	void*						m_pPreloadData;

	CRC32_t						m_KVPoolKey;
	ks::filename_table			m_KVStringPool;

	void						*m_pSection;
};

inline IFileSystem::CSearchPath::CPackFileRef::CPackFileRef( const CPackFileRef &src ) : m_p( src.m_p ) { if ( m_p ) m_p->AddRef(); }
inline IFileSystem::CSearchPath::CPackFileRef::~CPackFileRef() { if ( m_p ) m_p->Release(); }

inline bool IFileSystem::FilterByPathID( const CSearchPath *pSearchPath, std::string_view pathID )
{
	if ( !pathID.data() )
	{
		// They didn't specify a specific search path, so if this search path's path ID is by
		// request only, then ignore it.
		return pSearchPath->m_pPathIDInfo->m_bByRequestOnly;
	}
	else
	{
		// Bit of a hack, but specifying "BSP" as the search path will search in "GAME" for only the map/.bsp pack file path
		if ( pathID.data() == m_BSPPathID.data() )
		{
			if ( pSearchPath->GetPathID().data() != m_GamePathID.data() )
				return true;

			if ( !pSearchPath->GetPackFile() )
				return true;

			if ( !pSearchPath->GetPackFile()->m_bIsMapPath )
				return true;

			return false;
		}
		else
		{
			return (pSearchPath->GetPathID().data() != pathID.data());
		}
	}
}


// Pack file handle implementation:
                 
inline CPackFileHandle::CPackFileHandle( CPackFile* pOwner, int64 nBase, unsigned int nLength, unsigned int nIndex, unsigned int nFilePointer )
{
	m_pOwner = pOwner;
	m_nBase = nBase;
	m_nLength = nLength;
	m_nIndex = nIndex;
	m_nFilePointer = nFilePointer;
	pOwner->AddRef();
}

inline CPackFileHandle::~CPackFileHandle()
{
	m_pOwner->m_mutex.lock();
	--m_pOwner->m_nOpenFiles;
	if ( m_pOwner->m_nOpenFiles == 0 && m_pOwner->m_bIsMapPath )
	{
		if ( m_pOwner->m_hPackFileHandleFS )
		{
			m_pOwner->m_fs->Trace_FClose( m_pOwner->m_hPackFileHandleFS );
			m_pOwner->m_hPackFileHandleFS = nullptr;
		}
	}
	m_pOwner->Release();
	m_pOwner->m_mutex.unlock();
}

inline void CPackFileHandle::SetBufferSize( int nBytes ) 
{
	if ( m_pOwner->m_hPackFileHandleFS )
	{
		m_pOwner->m_fs->FS_setbufsize( m_pOwner->m_hPackFileHandleFS, nBytes );
	}
}

inline int CPackFileHandle::GetSectorSize() 
{ 
	return m_pOwner->GetSectorSize(); 
}

inline int64 CPackFileHandle::AbsoluteBaseOffset() 
{ 
	return m_pOwner->GetPackFileBaseOffset() + m_nBase;
}

// Pack file implementation:
inline int CPackFile::GetSectorSize()
{
	if ( m_hPackFileHandleFS )
	{
		return m_fs->FS_GetSectorSize( m_hPackFileHandleFS );
	}
	else if ( m_hPackFileHandleVPK )
	{
		return 2048;
	}
	else
	{
		return -1;
	}
}

