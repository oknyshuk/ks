#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

import std;
import ks.platform;
import ks.tier1.interfaces;

class IFileSystem;

// The map-pack tool. It lives in the external "bsppack" module, so its ABI is a vtable that only
// adapters/bsppack/ knows; the engine uses this concrete wrapper.
class IBSPPack
{
public:
	// Wraps what the bsppack module's factory returned (null in, null out)
	static IBSPPack *Wrap( void *pAbiObject );

	void LoadBSPFile( IFileSystem *pFileSystem, char *filename );
	void WriteBSPFile( char *filename );
	void ClearPackFile( void );
	void AddFileToPack( const char *relativename, const char *fullpath );
	void AddBufferToPack( const char *relativename, void *data, int length, bool bTextMode );
	void SetHDRMode( bool bHDR );

	// populates list of files that bsp owns, i.e. world/cubmap materials, statis props, etc
	bool GetBSPDependants( IFileSystem *pFileSystem, const char *pBSPFilename, std::vector< std::string > *pList );

	// This is here to avoid having things like the runtime engine.dll have to statically link to LZMA for the encoder!!!
	void AddBufferToPackAndLZMACompress( const char *relativename, void *data, int length );
	void RemoveFileFromPack( char const *relativename );

private:
	void *m_pAbi = nullptr;
};

// Bumped when the vtable changes. The engine fetches this exact name, so a stale bsppack module is
// rejected by the factory rather than handed over with a vtable that no longer matches.
inline constexpr const char *IBSPPACK_VERSION_STRING = "IBSPPACK004";
