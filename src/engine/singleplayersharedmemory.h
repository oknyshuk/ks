#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2007 Valve Corporation

import std;
import ks.platform;
#include "ispsharedmemory.h"

class ISPSharedMemory;

class CSPSharedMemoryManager
{
public:
	ISPSharedMemory *GetSharedMemory( const char *handle, int ent_num );
	~CSPSharedMemoryManager( void );

private:
	std::vector< ISPSharedMemory * > m_SharedSpaces;
	friend class ISPSharedMemory;
};

extern CSPSharedMemoryManager *g_pSinglePlayerSharedMemoryManager;
