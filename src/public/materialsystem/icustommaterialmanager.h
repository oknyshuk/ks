#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2013 Valve Corporation
import ks.platform;
import ks.tier1.keyvalues;

// Purpose: Provide interface to custom material manager

#include "materialsystem/icustommaterial.h"
#include "materialsystem/icompositetexturegenerator.h"


class ICustomMaterialManager
{
public:
	bool Process(  );
	bool Process_Impl() = delete;

	// get or create a custom material with the given attributes

	int DebugGetNumActiveCustomMaterials(  );
	int DebugGetNumActiveCustomMaterials_Impl() = delete;
	bool GetVMTKeyValues( const char *pszVMTName, KeyValues **ppVMTKeyValues );
	bool GetVMTKeyValues_Impl( const char *pszVMTName, KeyValues **ppVMTKeyValues ) = delete;
};
