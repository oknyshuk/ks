#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

import std;
import ks.core.types;
import ks.platform;
import ks.tier1.byte_writer;
import ks.tier1.keyvalues;
import ks.tier1.kvpacker;
import ks.tier1.timeutils;
import ks.tier1.uniqueid;

class CZipFile;

// Zip archive. One concrete implementation; CZipFile is defined in zip_utils.cpp.
class IZip
{
public:
	IZip( const char *pDiskCacheWritePath, bool bSortByName );
	~IZip();
	IZip( const IZip & ) = delete;
	IZip &operator=( const IZip & ) = delete;

	void			Reset();

	// Add a single file to a zip - maintains the zip's previous alignment state
	void			AddFileToZip		( const char *relativename, const char *fullpath );

	// Whether a file is contained in a zip - maintains alignment
	bool			FileExistsInZip		( const char *pRelativeName );

	// Reads a file from the zip - maintains alignement
	// bTextMode converts CRLF to LF
	std::optional< std::vector< std::byte > >	ReadFileFromZip		( const char *pRelativeName, bool bTextMode );

	// Removes a single file from the zip - maintains alignment
	void			RemoveFileFromZip	( const char *relativename );

	// Gets next filename in zip, for walking the directory - maintains alignment
	int				GetNextFilename		( int id, char *pBuffer, int bufferSize, int &fileSize );

	// Prints the zip's contents - maintains alignment
	void			PrintDirectory		( void );

	// Estimate the size of the Zip (including header, padding, etc.)
	unsigned int	EstimateSize		( void );

	// Add buffer to zip as a file with given name - uses current alignment size, default 0 (no alignment)
	void			AddBufferToZip		( const char *relativename, void *data, int length, bool bTextMode );

	// Writes out zip file to a buffer - uses current alignment size 
	// (set by file's previous alignment, or a call to ForceAlignment)
	void			SaveToBuffer		( ks::byte_writer &outbuf );

	// Writes out zip file to a filestream - uses current alignment size 
	// (set by file's previous alignment, or a call to ForceAlignment)
	void			SaveToDisk			( std::FILE *fout );
	
	// Reads a zip file from a buffer into memory - sets current alignment size to 
	// the file's alignment size, unless overridden by a ForceAlignment call)
	void			ParseFromBuffer		( void *buffer, int bufferlength );

	// Mounts a zip file from the disk
	// Only ReadFileFromZip() is supported because the zip file could be >2GB

	// Forces a specific alignment size for all subsequent file operations, overriding files' previous alignment size.
	// Return to using files' individual alignment sizes by passing false.
	void			ForceAlignment		( bool aligned, bool bCompatibleFormat, unsigned int alignmentSize=0 );

	unsigned int	GetAlignment();

	// Create/Release additional instances
	// Disk Caching is necessary for large zips
	static IZip *CreateZip( const char *pDiskCacheWritePath = nullptr, bool bSortByName = false );
	static void ReleaseZip( IZip *zip );

private:
	std::unique_ptr<CZipFile> m_pZipFile;
};
