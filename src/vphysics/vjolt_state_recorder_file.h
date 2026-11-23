// SPDX-License-Identifier: MIT
// Copyright 2022 Joshua Ashton and Josh Dowell (Slartibarty)


#pragma once


import std;

// A file to save Jolt state to or restore it from; Jolt streams it through ks::jolt::StateRecorder.
class JoltStateRecorderFile final
{
public:
	JoltStateRecorderFile( const char* pszPath, bool input )
		: m_Stream( pszPath, std::ios::binary | ( input ? std::ios::in : std::ios::out ) )
	{
	}

	JoltStateRecorderFile( JoltStateRecorderFile &&other )
		: m_Stream( std::move( other.m_Stream ) )
	{
	}

	void WriteBytes( const void* inData, size_t inNumBytes )
	{
		m_Stream.write( reinterpret_cast< const char * >( inData ), inNumBytes );
	}

	void ReadBytes( void* outData, size_t inNumBytes )
	{
		m_Stream.read( reinterpret_cast< char * >( outData ), inNumBytes );
	}

	bool IsEOF() const		{ return m_Stream.eof(); }
	bool IsFailed() const	{ return m_Stream.fail(); }

	bool IsValid() const			{ return !m_Stream.bad(); }

private:
	std::fstream m_Stream;
};
