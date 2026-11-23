// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

#pragma once

import std;
import ks.core.dbg;
import ks.platform;
import ks.tier1.strtools;

//-----------------------------------------------------------------------------
// Purpose: Helper for parsing scene data files. One concrete type; the tokenizer
// (the engine's ParseFile on each game side) is supplied as a function pointer.
//-----------------------------------------------------------------------------
class ISceneTokenProcessor
{
public:
	// Returns the new buffer position and writes the token
	using ParseFn = const char *(*)( const char *data, char *token, int maxLen );

	explicit ISceneTokenProcessor( ParseFn parse ) : m_pParse( parse ) {}

	const char	*CurrentToken( void ) { return m_szToken; }

	bool		GetToken( bool crossline )
	{
		// NOTE: crossline is ignored here, may need to implement if needed
		m_pBuffer = m_pParse( m_pBuffer, m_szToken, sizeof( m_szToken ) );
		return true;
	}

	bool		TokenAvailable( void )
	{
		char const *search_p = m_pBuffer;

		while ( *search_p <= 32)
		{
			if (*search_p == '\n')
				return false;
			search_p++;
			if ( !*search_p )
				return false;
		}

		if (*search_p == ';' || *search_p == '#' ||		 // semicolon and # is comment field
			(*search_p == '/' && *((search_p)+1) == '/')) // also make // a comment field
			return false;

		return true;
	}

	void		Error( const char *fmt, ... )
	{
		char string[ 2048 ];
		std::va_list argptr;
		__builtin_va_start( argptr, fmt );
		V_vsnprintf( string, sizeof(string), fmt, argptr );
		__builtin_va_end( argptr );

		Warning( "%s", string );
		contract_assert( 0 );
	}

	void		SetBuffer( char *buffer ) { m_pBuffer = buffer; }

private:
	ParseFn		m_pParse;
	const char	*m_pBuffer = nullptr;
	char		m_szToken[ 1024 ] = {};
};
