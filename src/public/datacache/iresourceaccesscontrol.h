#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

import std;
import ks.platform;
import ks.tier1.iappsystem;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
#include "tier2/resourceprecacher.h"

//-----------------------------------------------------------------------------
// Resource access control API
//-----------------------------------------------------------------------------

//-----------------------------------------------------------------------------
// IResourceAccessControl
// Purpose: Maintains lists of resources to use them as filters to prevent access
// to ensure proper precache behavior in game code
//-----------------------------------------------------------------------------
class IResourceAccessControl
{
public:
	//--------------------------------------------------------
	// Lifetime: the startup code calls Connect, Init, Shutdown, Disconnect in a fixed order.
	//--------------------------------------------------------
	bool Connect();
	void Disconnect();
	InitReturnVal_t Init();
	void Shutdown();

	// Creates, destroys a resource list
	ResourceList_t CreateResourceList( const char *pDebugName );
	void DestroyAllResourceLists( );

	// Adds a resource to a resource list
	void AddResource( ResourceList_t hResourceList, ResourceTypeOld_t nType, const char *pResourceName );

	// Prevents access to anything except the specified resource list
	// Pass RESOURCE_LIST_INVALID to allow access to all resources
	void LimitAccess( ResourceList_t hResourceList );

	// Is access to this resource allowed?
	bool IsAccessAllowed( ResourceTypeOld_t nType, const char *pResource );

	IResourceAccessControl();
	IResourceAccessControl( const IResourceAccessControl & ) = delete;
	IResourceAccessControl &operator=( const IResourceAccessControl & ) = delete;

private:
	enum
	{
		MAX_THREADS = 16
	};

	struct ResourceInfo_t
	{
		std::string m_DebugName;
		std::vector< std::string > m_Resources[RESOURCE_TYPE_OLD_COUNT]; 
	};

	bool ContainsResource( ResourceList_t hResourceList, ResourceTypeOld_t nType, const char *pResourceName );
	int FindOrAddCurrentThreadID();
	void FixupResourceName( const char *pResourceName, char *pBuf, int nBufLen );

	std::vector< ResourceInfo_t > m_ResourceLists;
	int m_pLimitAccess[MAX_THREADS];
	unsigned long m_pThread[MAX_THREADS];
	int m_nThreadCount;
	std::recursive_mutex m_Mutex;
};
