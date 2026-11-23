#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

import ks.core.basetypes;
import ks.core.types;
import ks.platform;
import ks.tier1.iappsystem;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import ks.tier1.keyvalues;
import ks.tier1.map_ops;
import ks.tier1.strtools;
import std;


//-----------------------------------------------------------------------------
// Purpose: Handles localization of text
//			looks up string names and returns the localized unicode text
//-----------------------------------------------------------------------------
// direct references to localized strings
typedef uint32 LocalizeStringIndex_t;
const uint32 LOCALIZE_INVALID_STRING_INDEX = (LocalizeStringIndex_t)-1;

class ILocalize
{
public:
	//--------------------------------------------------------
	// Lifetime: the startup code calls Connect, Init, Shutdown, Disconnect in a fixed order.
	//--------------------------------------------------------
	ILocalize();
	~ILocalize();
	ILocalize( const ILocalize & ) = delete;
	ILocalize &operator=( const ILocalize & ) = delete;

	bool Connect();
	void Disconnect();
	InitReturnVal_t Init();
	void Shutdown();

	// adds the contents of a file to the localization table
	bool AddFile( const char *fileName, const char *pPathID = nullptr, bool bIncludeFallbackSearchPaths = false );

	// Remove all strings from the table
	void RemoveAll();

	// Finds the localized text for tokenName. Returns NULL if none is found.
	wchar_t *Find(const char *tokenName);

	// Like Find(), but as a failsafe, returns an error message instead of NULL if the string isn't found.  
	const wchar_t *FindSafe(const char *tokenName);

	// converts an english string to unicode
	// returns the number of wchar_t in resulting string, including null terminator
	int ConvertANSIToUnicode(const char *ansi, wchar_t *unicode, int unicodeBufferSizeInBytes);

	// converts an unicode string to an english string
	// unrepresentable characters are converted to system default
	// returns the number of characters in resulting string, including null terminator
	int ConvertUnicodeToANSI(const wchar_t *unicode, char *ansi, int ansiBufferSize);

	// finds the index of a token by token name, INVALID_STRING_INDEX if not found
	LocalizeStringIndex_t FindIndex(const char *tokenName);

	// gets the values by the string index
	const char *GetNameByIndex(LocalizeStringIndex_t index);
	wchar_t *GetValueByIndex(LocalizeStringIndex_t index);

	///////////////////////////////////////////////////////////////////
	// the following functions should only be used by localization editors

	// iteration functions
	LocalizeStringIndex_t GetFirstStringIndex();
	// returns the next index, or INVALID_STRING_INDEX if no more strings available
	LocalizeStringIndex_t GetNextStringIndex(LocalizeStringIndex_t index);

	// adds a single name/unicode string pair to the table
	void AddString( const char *tokenName, wchar_t *unicodeString, const char *fileName );

	// changes the value of a string
	void SetValueByIndex(LocalizeStringIndex_t index, wchar_t *newValue);

	// saves the entire contents of the token tree to the file
	bool SaveToFile( const char *fileName );

	// iterates the filenames
	int GetLocalizationFileCount();
	const char *GetLocalizationFileName(int index);

	// returns the name of the file the specified localized string is stored in
	const char *GetFileNameByIndex(LocalizeStringIndex_t index);

	// for development only, reloads localization files
	void ReloadLocalizationFiles( );

	// need to replace the existing ConstructString with this
	void ConstructString(wchar_t *unicodeOutput, int unicodeBufferSizeInBytes, const char *tokenName, KeyValues *localizationVariables);
	void ConstructString(wchar_t *unicodeOutput, int unicodeBufferSizeInBytes, LocalizeStringIndex_t unlocalizedTextSymbol, KeyValues *localizationVariables);

	wchar_t* GetAsianFrequencySequence( const char * pLanguage );

	const char *FindAsUTF8( const char *pchTokenName );

	// builds a localized formatted string
	// uses the format strings first: %s1, %s2, ...  unicode strings (wchar_t *)
	template < typename T >
	void ConstructString(T *unicodeOuput, int unicodeBufferSizeInBytes, const T *formatString, int numFormatParameters, ...)
	{
		std::va_list argList;
		__builtin_va_start( argList, numFormatParameters );

		ConstructStringVArgsInternal( unicodeOuput, unicodeBufferSizeInBytes, formatString, numFormatParameters, argList );

		__builtin_va_end( argList );
	}

	template < typename T >
	void ConstructStringVArgs(T *unicodeOuput, int unicodeBufferSizeInBytes, const T *formatString, int numFormatParameters, std::va_list argList)
	{
		ConstructStringVArgsInternal( unicodeOuput, unicodeBufferSizeInBytes, formatString, numFormatParameters, argList );
	}

	template < typename T >
	void ConstructString(T *unicodeOutput, int unicodeBufferSizeInBytes, const T *formatString, KeyValues *localizationVariables)
	{
		ConstructStringKeyValuesInternal( unicodeOutput, unicodeBufferSizeInBytes, formatString, localizationVariables );
	}

private:
	void ConstructStringVArgsInternal(char *unicodeOutput, int unicodeBufferSizeInBytes, const char *formatString, int numFormatParameters, std::va_list argList);
	void ConstructStringVArgsInternal(wchar_t *unicodeOutput, int unicodeBufferSizeInBytes, const wchar_t *formatString, int numFormatParameters, std::va_list argList);

	void ConstructStringKeyValuesInternal(char *unicodeOutput, int unicodeBufferSizeInBytes, const char *formatString, KeyValues *localizationVariables);
	void ConstructStringKeyValuesInternal(wchar_t *unicodeOutput, int unicodeBufferSizeInBytes, const wchar_t *formatString, KeyValues *localizationVariables);

public:
	// returns whether a file has already been loaded
	bool LocalizationFileIsLoaded( const char *name );

private:
	struct localizedstring_t
	{
		LocalizeStringIndex_t nameIndex;
		LocalizeStringIndex_t valueIndex;
		const char *filename;	// in ks::global_symbols(), so equal names share a pointer; null if none
	};

	struct LocalizationFileInfo_t
	{
		std::string	symName;
		std::string	symPathID;
		bool		bIncludeFallbacks;

		static bool LessFunc( const LocalizationFileInfo_t& lhs, const LocalizationFileInfo_t& rhs )
		{
			int iresult = V_stricmp( lhs.symPathID.c_str(), rhs.symPathID.c_str() );
			if ( iresult != 0 )
			{
				return iresult == -1;
			}

			return V_stricmp( lhs.symName.c_str(), rhs.symName.c_str() ) < 0;
		}
	};

	// Orders value indices by their text in m_Values.
	struct FastValueLess
	{
		using is_transparent = void;
		const std::vector< wchar_t > *m_pValues;
		const wchar_t *Str( int i ) const { return &( *m_pValues )[ i ]; }
		bool operator()( int a, int b ) const { return std::wcscmp( Str( a ), Str( b ) ) < 0; }
		bool operator()( int a, const wchar_t *b ) const { return std::wcscmp( Str( a ), b ) < 0; }
		bool operator()( const wchar_t *a, int b ) const { return std::wcscmp( a, Str( b ) ) < 0; }
	};

	bool AddAllLanguageFiles( const char *baseFileName );
	void BuildFastValueLookup();
	void DiscardFastValueLookup();
	int FindExistingValueIndex( const wchar_t *value );
	bool ReadLocalizationFile( const char *pRelativePath, const char *pPathID );
	int ConvertANSIToUCS2(const char *ansi, ucs2 *unicode, int unicodeBufferSizeInBytes);
	int ConvertUCS2ToANSI(const ucs2 *unicode, char *ansi, int ansiBufferSize);
	void AddString(const char *tokenName, ucs2 *unicodeString, const char *fileName);
	char m_szLanguage[64];
	bool m_bUseOnlyLongestLanguageString;

	// Stores the symbol lookup. String indices are handles given out through ILocalize: stable
	// until RemoveAll, so they index this vector; m_LookupByName orders them by name. A multimap:
	// FindIndex strips '#' but AddString doesn't, so a '#' token can be added twice.
	std::vector< localizedstring_t > m_Lookup;
	std::multimap< std::string, LocalizeStringIndex_t, ks::iless > m_LookupByName;
	
	// stores the string data
	std::vector< char > m_Names;
	std::vector< wchar_t > m_Values;
	const char *m_CurrentFile = nullptr;	// in ks::global_symbols()
	std::vector< LocalizationFileInfo_t > m_LocalizationFiles;
	std::multiset< int, FastValueLess >	m_FastValueLookup{ FastValueLess{ &m_Values } };
	static ILocalize *s_pTable;

	std::vector< std::byte > m_AsianFrequencySequence;
	bool m_bAsianFrequencySequenceLoaded;
};
