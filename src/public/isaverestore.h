#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

// Purpose: The keyvalue parse hook for FIELD_CUSTOM datamap entries. The save/restore system is gone;
// only the method datamap_keyvalue.cpp calls remains.

#include "datamap.h"

struct SaveRestoreFieldInfo_t
{
	void *			   pField;

	// Note that it is legal for the following two fields to be NULL,
	// though it may be disallowed by implementors of ISaveRestoreOps
	void *			   pOwner;
	typedescription_t *pTypeDesc;
};

// The custom field operations of a typedescription_t: a parser of a field's text value.
struct ISaveRestoreOps
{
	bool ( *pfnParse )( const SaveRestoreFieldInfo_t &fieldInfo, char const* szValue );

	bool Parse( const SaveRestoreFieldInfo_t &fieldInfo, char const* szValue ) const { return pfnParse( fieldInfo, szValue ); }
};


//=============================================================================
