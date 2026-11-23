#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2012 Valve Corporation

// Purpose: Provide custom texture generation (compositing) for use on weapons and clothing

import ks.platform;
import ks.tier1.convar;
import ks.tier1.iconvar;
import ks.tier1.keyvalues;
import ks.tier1.refcount;
#include "materialsystem/MaterialSystemUtil.h"
#include "materialsystem/icustommaterialmanager.h"
import std;

//#define DISABLE_CUSTOM_MATERIAL_GENERATION



class CCustomMaterialManager : public ICustomMaterialManager
{
public:
	CCustomMaterialManager();
	~CCustomMaterialManager();

	bool Init();
	void Shutdown();

	bool Process_Impl();

	int DebugGetNumActiveCustomMaterials_Impl();
	bool GetVMTKeyValues_Impl( const char *pszVMTName, KeyValues **ppVMTKeyValues );

private:
	void ReloadAllMaterials( const CCommand &args );
	CConCommandMemberAccessor< CCustomMaterialManager > m_ReloadAllMaterials_register{ this, "mat_reloadallcustommaterials", &CCustomMaterialManager::ReloadAllMaterials, "Reloads all custom materials", FCVAR_CHEAT | FCVAR_CLIENTDLL };
	void Usage( const CCommand &args );
	CConCommandMemberAccessor< CCustomMaterialManager > m_Usage_register{ this, "mat_custommaterialusage", &CCustomMaterialManager::Usage, "Show memory usage for custom weapon materials.", FCVAR_CLIENTDLL };
	void ReloadVmtCache( const CCommand &args );
	CConCommandMemberAccessor< CCustomMaterialManager > m_ReloadVmtCache_register{ this, "mat_reloadvmtcache", &CCustomMaterialManager::ReloadVmtCache, "Reload vmts from vmtcache.txt.", FCVAR_CHEAT | FCVAR_CLIENTDLL | FCVAR_DEVELOPMENTONLY };

	void DestroyMaterials();

	std::vector< ICustomMaterial * > m_pCustomMaterials;
	std::map< std::string, std::unique_ptr< KeyValues > > m_mapVMTKeyValues;
};
