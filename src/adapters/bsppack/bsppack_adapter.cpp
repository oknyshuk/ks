// SPDX-License-Identifier: MIT
// Copyright (c) 2026 oknyshuk

// Purpose: the engine side of the external bsppack module ABI. The module's factory hands back
// an object with this vtable layout; IBSPPack (public/ibsppack.h) forwards to it. Only declared here.

#include "ibsppack.h"

namespace
{
class IBSPPackAbi
{
public:
	virtual void LoadBSPFile( IFileSystem *pFileSystem, char *filename ) = 0;
	virtual void WriteBSPFile( char *filename ) = 0;
	virtual void ClearPackFile( void ) = 0;
	virtual void AddFileToPack( const char *relativename, const char *fullpath ) = 0;
	virtual void AddBufferToPack( const char *relativename, void *data, int length, bool bTextMode ) = 0;
	virtual void SetHDRMode( bool bHDR ) = 0;
	virtual bool GetBSPDependants( IFileSystem *pFileSystem, const char *pBSPFilename, std::vector< std::string > *pList ) = 0;
	virtual void AddBufferToPackAndLZMACompress( const char *relativename, void *data, int length ) = 0;
	virtual void RemoveFileFromPack( char const *relativename ) = 0;
};

IBSPPack s_Wrapper;
}

IBSPPack *IBSPPack::Wrap( void *pAbiObject )
{
	s_Wrapper.m_pAbi = pAbiObject;
	return pAbiObject ? &s_Wrapper : nullptr;
}

#define ABI static_cast< IBSPPackAbi * >( m_pAbi )

void IBSPPack::LoadBSPFile( IFileSystem *pFileSystem, char *filename ) { ABI->LoadBSPFile( pFileSystem, filename ); }
void IBSPPack::WriteBSPFile( char *filename ) { ABI->WriteBSPFile( filename ); }
void IBSPPack::ClearPackFile( void ) { ABI->ClearPackFile(); }
void IBSPPack::AddFileToPack( const char *relativename, const char *fullpath ) { ABI->AddFileToPack( relativename, fullpath ); }
void IBSPPack::AddBufferToPack( const char *relativename, void *data, int length, bool bTextMode ) { ABI->AddBufferToPack( relativename, data, length, bTextMode ); }
void IBSPPack::SetHDRMode( bool bHDR ) { ABI->SetHDRMode( bHDR ); }
bool IBSPPack::GetBSPDependants( IFileSystem *pFileSystem, const char *pBSPFilename, std::vector< std::string > *pList ) { return ABI->GetBSPDependants( pFileSystem, pBSPFilename, pList ); }
void IBSPPack::AddBufferToPackAndLZMACompress( const char *relativename, void *data, int length ) { ABI->AddBufferToPackAndLZMACompress( relativename, data, length ); }
void IBSPPack::RemoveFileFromPack( char const *relativename ) { ABI->RemoveFileFromPack( relativename ); }
