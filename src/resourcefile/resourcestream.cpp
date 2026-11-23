// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2008 Valve Corporation

// Purpose: Implementation of various variants of resource stream

import ks.core.basetypes;
import ks.core.dbg;
import ks.core.platform;
import ks.core.types;
import ks.platform;
import ks.tier1.strtools;
#include "resourcefile/resourcestream.h"
import std;
import ks.tier1.closed_set;

inline constexpr std::meta::info kResourceStreams[] = {
	^^CResourceStreamVM,
	^^CResourceStreamFixed,
	^^CResourceStreamGrowable,
};
using ResourceStreamKinds = ks::closed_set< ^^CResourceStream, kResourceStreams >;

CResourceStream::CResourceStream( std::uint16_t kind )
{
	m_kind = kind;
	m_pData = nullptr;
	m_nCommitted = 0;
	m_nUsed = 0;
	m_nAlignBits = 3;
	m_nMaxAlignment = 4;
}

void CResourceStream::Commit( uint nNewCommit )
{
	ResourceStreamKinds::dispatch< ^^CResourceStream::Commit_Impl >( this, m_kind, nNewCommit );
}

CResourceStreamVM::CResourceStreamVM( uint nReserveSize )
	: CResourceStream( ResourceStreamKinds::kind_of< CResourceStreamVM > )
{
	m_pData = nullptr;
	m_nReserved = 0;
	ReserveVirtualMemory( nReserveSize );
	m_nAlignBits = 3;			// alignment 4 is default
	m_nMaxAlignment = 4;
	m_nUsed = 0;
	m_nCommitted = 0;
}

CResourceStreamVM::~CResourceStreamVM( )
{
	ReleaseVirtualMemory( );
}



CResourceStreamFixed::CResourceStreamFixed( void *pPreallocatedData, uint nPreallocatedDataSize ):
	CResourceStream( ResourceStreamKinds::kind_of< CResourceStreamFixed > ),
	m_bOwnMemory( false )
{
	m_pData = ( uint8* )pPreallocatedData;
	m_nCommitted = nPreallocatedDataSize;
	// pre-initialized stream; the memory passed to this function may not be initialized to zero, and resource stream assumes it to be, so clear it
	contract_assert( pPreallocatedData == m_pData );
	V_memset( pPreallocatedData, 0, nPreallocatedDataSize );
}


CResourceStreamFixed::CResourceStreamFixed( uint nPreallocatedDataSize ):
	CResourceStream( ResourceStreamKinds::kind_of< CResourceStreamFixed > ),
	m_bOwnMemory( true )
{
	m_pData = new uint8[ nPreallocatedDataSize ];
	m_nCommitted = nPreallocatedDataSize;
	// pre-initialized stream; the memory passed to this function may not be initialized to zero, and resource stream assumes it to be, so clear it
	V_memset( m_pData, 0, nPreallocatedDataSize );
}

CResourceStreamFixed::~CResourceStreamFixed()
{
	// prevent the parent class from trying to deallocate the buffer that doesn't belong to it
	m_pData = nullptr;
	m_nCommitted = 0;
}

void CResourceStreamFixed::Commit_Impl( uint nNewCommit )
{
	if ( nNewCommit > m_nCommitted )
	{
		Plat_FatalError( "CResourceStreamFixed: trying to write past the end of allocated memory (new commit %u, allocated %u)\n", nNewCommit, m_nCommitted );
	}
}


CResourceStreamGrowable::CResourceStreamGrowable( uint nReserveDataSize )
	: CResourceStream( ResourceStreamKinds::kind_of< CResourceStreamGrowable > )
{
	m_pData = nReserveDataSize ? new uint8[ nReserveDataSize ] : nullptr;
	m_nCommitted = nReserveDataSize;
}


CResourceStreamGrowable::~CResourceStreamGrowable( )
{
	delete[] m_pData;
}


void CResourceStreamGrowable::Commit_Impl( uint nNewCommit )
{
	if ( nNewCommit > m_nCommitted )
	{
		uint nPaddedCommit = ( nNewCommit * 2 + 63 ) & ~63;
		uint8 *pNewData = new uint8[ nPaddedCommit ];
		V_memcpy( pNewData, m_pData, m_nUsed );
		contract_assert( !( ( ( uintp ) pNewData ) & 0xF ) );
		delete[]m_pData;
		m_pData = pNewData;
		m_nCommitted = nPaddedCommit;
	}
}



void CResourceStreamVM::ReserveVirtualMemory( uint nAddressSize )
{
	contract_assert( m_pData == nullptr );

	nAddressSize = ( nAddressSize + COMMIT_STEP - 1 ) & ~( COMMIT_STEP - 1 );
	m_nReserved = std::max<int>( nAddressSize, COMMIT_STEP );
	for ( ;; )
	{
		m_pMapping = ks::platform::reserve_virtual( m_nReserved );
		if ( m_pMapping == nullptr )
		{
			m_nReserved /= 2;
			if ( m_nReserved < COMMIT_STEP )
			{
				Plat_FatalError( "Cannot allocate virtual address space in CResourceStreamVM::ReserveVirtualMemory\n" );
			}
		}
		else
		{
			m_pData = ( uint8* )ks::platform::virtual_base( m_pMapping );
			return;
		}
	}
}


void CResourceStreamVM::ReleaseVirtualMemory()
{
	if ( m_pMapping != nullptr )
	{
		ks::platform::release_virtual( m_pMapping );
		m_pMapping = nullptr;
	}

	m_pData = nullptr;	
	m_nReserved = 0;
	m_nUsed = 0;
	m_nCommitted = 0;
}


void CResourceStreamVM::CloneStream( CResourceStreamVM& copyFromStream )
{
	// see if we need to reinitialize
	if ( m_nReserved != copyFromStream.m_nReserved )
	{
		ReleaseVirtualMemory();
		ReserveVirtualMemory( copyFromStream.m_nReserved );
	}
	else
	{
		if ( m_nUsed > 0) 
		{
			std::memset( m_pData, 0, m_nUsed );
		}
		m_nUsed = 0;	
	}
	
	contract_assert( m_nReserved >= copyFromStream.m_nUsed );
	
	std::memcpy ( AllocateBytes( copyFromStream.m_nUsed ), copyFromStream.m_pData, copyFromStream.m_nUsed );
	
	m_nAlignBits = copyFromStream.m_nAlignBits;
	m_nMaxAlignment = copyFromStream.m_nMaxAlignment;
	
}


void* CResourceStream::AllocateBytes( uint numBytes )
{
	EnsureAvailable( numBytes );
	void *pBlock = m_pData + m_nUsed;
	m_nUsed += numBytes;
	return pBlock;
}


void CResourceStreamVM::Commit_Impl( uint nNewCommit )
{
	if ( nNewCommit > m_nReserved )
	{
		Warning( "--------------------WARNING----------------------\n" );
		Warning( "--------------------WARNING----------------------\n" );
		Warning( "--------------------WARNING----------------------\n" );
		Warning( "--  Increase the size of the resource stream   --\n" );
		Warning( "--  Need %d bytes, but only have %d bytes\n", nNewCommit, m_nReserved );
		Warning( "--------------------WARNING----------------------\n" );
		Warning( "--------------------WARNING----------------------\n" );
		Warning( "--------------------WARNING----------------------\n" );

		Plat_FatalError( "Failed trying to Commit %u bytes, used %u bytes, reserved %u bytes\n", nNewCommit, m_nUsed, m_nReserved );
	}
	else if ( nNewCommit > m_nCommitted )
	{
		nNewCommit = ( nNewCommit + COMMIT_STEP - 1 ) & ~( COMMIT_STEP - 1 );
		// expensive call. Not to be called frequently
		ks::platform::commit_virtual( m_pMapping, m_nCommitted, nNewCommit - m_nCommitted );
		m_nCommitted = nNewCommit;
	}
}






void CResourceStream::Align( uint nAlignment, int nOffset )
{
	m_nMaxAlignment = std::max( m_nMaxAlignment, nAlignment );
	if ( uintp( m_pData ) & ( nAlignment - 1 ) )
	{
		Plat_FatalError( "You can't align data in resource stream more than its memory buffer. Please allocate the memory aligned." );
	}
	else if ( nAlignment & ( nAlignment - 1 ) )
	{
		Plat_FatalError( "Wrong alignment %d\n", nAlignment );
	}
	else
	{
		int padSize = ( nOffset - m_nUsed ) & ( nAlignment - 1 );
		if ( padSize > 0 )
		{
			// Extend the buffer to align and fill the hole with a constant value
			void *pBuffer = AllocateBytes( padSize );
			V_memset( pBuffer, 0, padSize );
		}
	}
}



void CResourceStream::PrintStats()
{
	Msg( "ResourceFile: %d/%d @%p align %u\n", m_nUsed, m_nCommitted, m_pData, m_nAlignBits );
}

void CResourceStream::ClearStats()
{
}
