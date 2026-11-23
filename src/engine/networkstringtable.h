#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

import ks.core.platform;
import ks.platform;
import ks.tier1.bitbuf;
import ks.tier1.byte_reader;
import ks.tier1.checksum_crc;
#include "networkstringtabledefs.h"
#include "networkstringtableitem.h"
import std;
#include "netmessages.h"

class SVC_CreateStringTable;
class CBaseClient;

class INetworkStringDict
{
public:
	INetworkStringDict( const INetworkStringDict & ) = delete;
	INetworkStringDict &operator=( const INetworkStringDict & ) = delete;
	INetworkStringDict( bool bUseDictionary );

	~INetworkStringDict();

	unsigned int Count();

	void Purge();

	const char *String( int index );

	bool IsValidIndex( int index );

	int Insert( const char *pString );

	int Find( const char *pString );

	CNetworkStringTableItem	&Element( int index );

	const CNetworkStringTableItem &Element( int index ) const;

	void UpdateDictionary( int index );

	int DictionaryIndex( int index );

public:
	bool	m_bUseDictionary;

	// We use this type of item to avoid having two copies of the strings in memory --
	//  either we have a dictionary slot and point to that, or we have a m_Name std::string that gets
	//  wiped between levels
	class CTableItem
	{
	public:

		CTableItem() : m_DictionaryIndex( -1 ), m_StringHash( 0u )
		{
		}

		char const *GetName() const
		{
			return m_Name.c_str();
		}

		void Update();

		int GetDictionaryIndex() const
		{
			return m_DictionaryIndex;
		}

		void SetName( bool bUseDictionary, char const *pString );

		CRC32_t GetHash() const
		{
			return m_StringHash;
		}
		
	public:

		void					ComputeHash();

		int						m_DictionaryIndex;
		std::string				m_Name;
		CRC32_t					m_StringHash;
	};
	struct Entry
	{
		CTableItem key;
		CNetworkStringTableItem value;
	};
	std::deque< Entry > m_Items;					// index = network string number; deque: items never move
	std::multimap< CRC32_t, int > m_ItemsByHash;
};

class INetworkStringTableDictionaryMananger
{
public:
	INetworkStringTableDictionaryMananger( const INetworkStringTableDictionaryMananger & ) = delete;
	INetworkStringTableDictionaryMananger &operator=( const INetworkStringTableDictionaryMananger & ) = delete;

	INetworkStringTableDictionaryMananger();

	// INetworkStringTableDictionaryMananger
	bool OnLevelLoadStart( char const *pchMapName, CRC32_t *pStringTableCRC );
	void OnBSPFullyUnloaded();
	CRC32_t GetCRC();

	// Returns -1 if string can't be found in db
	int	 Find( char const *pchString ) const;
	char const *Lookup( int index ) const;

	int		GetEncodeBits() const;
	bool	ShouldRecreateDictionary( char const *pchMapName );
	bool	IsValid() const;
	void	ProcessBuffer( ks::byte_reader &buf );
	void	SetLoadedFallbacks( bool bLoadedFromFallbacks );

	bool	WriteDictionaryToBSP( char const *pchMapName, std::span< const std::byte > buf, bool bCreatingFor360 );
	void	CacheNewStringTableForWriteToBSPOnLevelShutdown( char const *pchMapName, std::span< const std::byte > buf, bool bCreatingFor360 );

public:

	void LoadMapStrings( char const *pchMapName, bool bServer );
	void Clear();
	std::optional< std::vector< std::byte > > LoadDictionaryFile( char const *pchMapName );

	CRC32_t HashStringCaselessIgnoreSlashes( char const *pString ) const;

	std::string							m_sCurrentMap;

	// NOTE NOTE:  These need to be 'persistent' objects since our code stores off raw ptrs to these strings when 
	//  precaching, etc.  Can't be constructed on stack buffer or with va( "%s", xxx ), etc.!!!!!
	// Otherwise we could use FileNameHandle_t type stuff.

	// Raw strings in order from the data file
	std::vector< std::string >			m_Strings;
	// Mapping of string back to index in CUtlVector
	std::map< CRC32_t, int >				m_StringHashToIndex;
	CRC32_t								m_CRC;
	int									m_nEncodeBits;
	bool								m_bForceRebuildDictionaries;
	bool								m_bLoadedFallbacks;

	struct CStringTableDictionaryCache
	{
		CStringTableDictionaryCache() 
		{ 
			Reset();
		}

		void Reset()
		{
			m_bActive = false;
			m_sBSPName = "";
			m_bCreatingForX360 = false;
			m_Buffer.clear();
		}

		bool		m_bActive;
		std::string	m_sBSPName;
		std::vector< std::byte >	m_Buffer;
		bool		m_bCreatingForX360;
	};

	CStringTableDictionaryCache		m_BuildStringTableDictionaryCache;
};

extern INetworkStringTableDictionaryMananger *g_pStringTableDictionary;


