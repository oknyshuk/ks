#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation
import ks.core.basetypes;
import ks.core.cmdline;
import ks.core.random;
import ks.core.wchartypes;
import ks.platform;
import ks.tier1.interfaces;
import ks.tier1.keyvalues;

// Purpose: Core types for the response rules -- criteria, responses, rules, and matchers.

#include "filesystem.h"

namespace ResponseRules
{
	// FUNCTIONS YOU MUST IMPLEMENT IN THE HOST EXECUTABLE:
	// These are functions that are mentioned in the header, but need their bodies implemented
	// in the .dll that links against this lib.
	// This is to wrap functions that previously came from the engine interface
	// back when the response rules were inside the server.dll . Now that the rules
	// are included into a standalone editor, we don't necessarily have an engine around,
	// so there needs to be some other implementation. 
	class IEngineEmulator
	{
	public:
		/// Given an input text buffer data pointer, parses a single token into the variable token and returns the new
		///  reading position
		const char			*ParseFile( const char *data, char *token, int maxlen );

		/// Return a pointer to an IFileSystem we can use to read and process scripts.
		IFileSystem *GetFilesystem();

		/// Return a pointer to an instance of a CUniformRandomStream
		CUniformRandomStream *GetRandomStream();

		/// Return a pointer to a tier0 ICommandLine
		ICommandLine *GetCommandLine();

		/// Emulates the server's UTIL_LoadFileForMe
		byte *LoadFileForMe( const char *filename, int *pLength );

		/// Emulates the server's UTIL_FreeFile
		void  FreeFile( byte *buffer );


		/// The singleton; the host executable defines the member functions above.
		static IEngineEmulator *Get();
	};
};
