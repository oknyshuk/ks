#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2009 Valve Corporation

//-----------------------------------------------------------------------------
// Includes
//-----------------------------------------------------------------------------
import std;
import ks.core.basetypes;
import ks.core.types;
import ks.platform;
import ks.tier1.byte_writer;
#include "demofile/demoformat.h"
#include "filesystem.h"

struct CDemoPlaybackParameters_t;

//-----------------------------------------------------------------------------
struct DemoBufferInitParams_t
{
	enum class kind_t : unsigned char { stream, memory };
	explicit DemoBufferInitParams_t( kind_t kind ) : m_kind( kind ) {}

	kind_t m_kind;
};

struct StreamDemoBufferInitParams_t : public DemoBufferInitParams_t
{
	StreamDemoBufferInitParams_t( char const* filename, char const* path, bool readOnly, int openfileflags ) : DemoBufferInitParams_t( kind_t::stream ), pFilename( filename ), pszPath( path ), bReadOnly( readOnly ), nOpenFileFlags( openfileflags ) {}
	char const*	pFilename;
	char const*	pszPath;
	bool		bReadOnly;
	int			nOpenFileFlags;
};

struct MemoryDemoBufferInitParams_t : public DemoBufferInitParams_t
{
	MemoryDemoBufferInitParams_t( int maxsize ) : DemoBufferInitParams_t( kind_t::memory ), nMaxSize( maxsize ) {}
	int			nMaxSize;	// TODO: make use of this parameter
};


//-----------------------------------------------------------------------------
// Demo buffer interface - allows for one implementation of the demo format
// (demofile.cpp) with a common interface for writing to disk or writing to
// a buffer in memory.
//-----------------------------------------------------------------------------
class IDemoBuffer
{
public:
	IDemoBuffer() = default;
	IDemoBuffer( const IDemoBuffer & ) = delete;
	IDemoBuffer &operator=( const IDemoBuffer & ) = delete;
	~IDemoBuffer();

	bool Init( DemoBufferInitParams_t const& params );

	void NotifySignonComplete();

	void WriteHeader( void const *pData, int nSize );

	void				NotifyBeginFrame();
	void				NotifyEndFrame();

	void				PutChar( char c );
	void				PutUnsignedChar( unsigned char uc );
	void				PutInt( int i );

	void				WriteTick( int nTick );

	char				GetChar();
	unsigned char		GetUnsignedChar();
	int					GetInt();

	void				Get( void* pMem, int size );

	void				Put( const void* pMem, int size );

	bool				IsValid() const;
	bool				IsInitialized() const;

	// Change where I'm writing (put)/reading (get)
	void				SeekPut( bool bAbsolute, int offset );

	void				SeekGet( bool bAbsolute, int offset );

	// Where am I writing (put)/reading (get)?
	int					TellPut( ) const;
	int					TellGet( ) const;

	int					TellMaxPut( ) const;

	void				UpdateStartTick( int& nStartTick ) const;
	void				DumpToFile( char const* pFilename, const demoheader_t &header ) const;

public:
	static constexpr int		READ_CHUNK_SIZE = 1024 * 1024;

	bool IsWritable() const;

	void Close();

	bool FlushPending( int nBytes );

	bool GetRaw( void *pMem, int size );

#ifndef DEDICATED
	void GetDecoded( void *pMem, int size );
#endif

	FileHandle_t m_hFile = FILESYSTEM_INVALID_HANDLE;
	bool m_bReadOnly = false;
	bool m_bGetFailed = false;
	bool m_bPutFailed = false;

	// playback: file window
	int m_nGet = 0;
	int m_nMaxPut = 0;
	int m_nWindowStart = 0;
	std::vector< std::byte > m_window;

	// recording: bytes not yet committed; m_nOffset is the file position of the first of them
	ks::byte_writer m_pending;
	int m_nPut = 0;
	int m_nOffset = 0;
	int m_nPendingCapacity = 16 * 1024;

	std::vector< std::byte > m_decoded;
	int m_nDecodedOffset = -1;
	CDemoPlaybackParameters_t const *m_pPlaybackParams = nullptr;
};

IDemoBuffer *CreateDemoBuffer( bool bMemoryBuffer, const DemoBufferInitParams_t &params );
void DestroyDemoBuffer( IDemoBuffer *pBuffer );
