#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation


import ks.core.basetypes;
import ks.platform;

enum ScriptPathMode_t
{
	SCRIPT_USE_ABSOLUTE_PATH,
	SCRIPT_USE_RELATIVE_PATH
};


// scriplib.h

inline constexpr auto MAXTOKEN = 1024;

extern	char	token[MAXTOKEN];
//extern	char	*scriptbuffer,*script_p,*scriptend_p;
extern	int		grabbed;
extern	int		scriptline;
extern	qboolean	endofscript;


// If pathMode is SCRIPT_USE_ABSOLUTE_PATH, then it uses ExpandPath() on the filename before
// trying to open it. Otherwise, it passes the filename straight into the filesystem
// (so you can leave it as a relative path).
void LoadScriptFile (char *filename, ScriptPathMode_t pathMode=SCRIPT_USE_ABSOLUTE_PATH);
void ParseFromMemory (char *buffer, int size);

qboolean GetToken (qboolean crossline);
qboolean GetExprToken (qboolean crossline);
void UnGetToken (void);
qboolean TokenAvailable (void);
qboolean GetTokenizerStatus( char **pFilename, int *pLine );

// SCRIPT_LOADED_CALLBACK:
//	Is called after the contents of a file is loaded.
//	pFilenameLoaded			is the path of a file that got loaded.
//	pIncludedFromFileName	is the name of the parent file or NULL if loaded because of "LoadScriptFile" toplevel call.
//	nIncludeLineNumber		is the number of the line in the parent file with $include statement or 0 in case of "LoadScriptFile"
typedef void ( * SCRIPT_LOADED_CALLBACK )( char const *pFilenameLoaded, char const *pIncludedFromFileName, int nIncludeLineNumber );

// SetScriptLoadedCallback:
//	Sets the new callback for script loading.
//	Returns the previous callback function.
SCRIPT_LOADED_CALLBACK SetScriptLoadedCallback( SCRIPT_LOADED_CALLBACK pfnNewScriptLoadedCallback );

import std;

enum DiskWriteMode_t
{
	WRITE_TO_DISK_NEVER,	
	WRITE_TO_DISK_ALWAYS,
	WRITE_TO_DISK_UPDATE,	// file must exist
};

struct fileList_t
{
	std::string	fileName;
	std::time_t		timeWrite;
};

class CScriptLib
{
public:
	std::optional< std::vector< std::byte > > ReadFileToBuffer( const char *pSourceName, bool bNoOpenFailureWarning = false );
	bool WriteBufferToFile( const char *pTargetName, std::span< const std::byte > data, DiskWriteMode_t writeMode );
	int	FindFiles( char* pFileMask, bool bRecurse, std::vector< fileList_t > &fileList );
	char *MakeTemporaryFilename( char const *pchModPath, char *pPath, int pathSize );
	void DeleteTemporaryFiles( const char *pFileMask );
	int CompareFileTime( const char *pFilenameA, const char *pFilenameB );
	bool DoesFileExist( const char *pFilename );

private:
	int GetFileList( const char* pDirPath, const char* pPattern, std::vector< fileList_t > &fileList );
	void RecurseFileTree_r( const char* pDirPath, int depth, std::vector< std::string > &dirList );
};

extern CScriptLib *scriptlib;
extern CScriptLib *g_pScriptLib;
