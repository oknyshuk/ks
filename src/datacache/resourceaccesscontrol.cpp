// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

import std;
import ks.core.dbg;
import ks.core.platform;
import ks.core.threadtools;
import ks.core.types;
import ks.platform;
import ks.tier1.convar;
import ks.tier1.iappsystem;
import ks.tier1.interfaces;
import ks.tier1.string_ops;
import ks.tier1.strtools;
#include "datacache/iresourceaccesscontrol.h"
#include "tier2/tier2.h"

//-----------------------------------------------------------------------------
// NOTE: Necessary until we have all our resources wrangled.
//-----------------------------------------------------------------------------
static ConVar res_restrict_access( "res_restrict_access", "0" );


//-----------------------------------------------------------------------------
// Lifetime
//-----------------------------------------------------------------------------
bool IResourceAccessControl::Connect() { return true; }
void IResourceAccessControl::Disconnect() {}
InitReturnVal_t IResourceAccessControl::Init() { ConVar_Register(); return INIT_OK; }


//-----------------------------------------------------------------------------
// Singleton
//-----------------------------------------------------------------------------
IResourceAccessControl g_ResourceAccessControl;

IResourceAccessControl *g_pResourceAccessControl = &g_ResourceAccessControl;


//-----------------------------------------------------------------------------
// Resource type names
//-----------------------------------------------------------------------------
static const char *s_pResourceTypeName[] = 
{
	"vgui panel",		// .res file
	"material",			// .vmt file
	"model",			// .mdl file
	"particle system",	// particle system
	"game sound",		// game sound
};


//-----------------------------------------------------------------------------
// Constructor, destructor
//-----------------------------------------------------------------------------
IResourceAccessControl::IResourceAccessControl()
{
	m_nThreadCount = 0;
	std::memset( m_pLimitAccess, 0xFF, sizeof(m_pLimitAccess) );
	std::memset( m_pThread, 0, sizeof(m_pThread) );
}


//-----------------------------------------------------------------------------
// Shutdown
//-----------------------------------------------------------------------------
void IResourceAccessControl::Shutdown()
{
	DestroyAllResourceLists();
	std::memset( m_pLimitAccess, 0xFF, sizeof(m_pLimitAccess) );
	ConVar_Unregister();
}


//-----------------------------------------------------------------------------
// Creates a resource list
//-----------------------------------------------------------------------------
int IResourceAccessControl::FindOrAddCurrentThreadID()
{
	unsigned long nThreadId = ThreadGetCurrentId();
	for ( int i = 0; i < m_nThreadCount; ++i )
	{
		if ( m_pThread[i] == nThreadId )
			return i;
	}

	if ( m_nThreadCount >= MAX_THREADS )
	{
		Error( "Exceeded maximum number of unique threads (%d) attempting to access datacache.\n", MAX_THREADS );
		return -1;
	}

	m_Mutex.lock();
	int nIndex = m_nThreadCount;
	m_pThread[m_nThreadCount++] = nThreadId;
	m_Mutex.unlock();
	return nIndex;
}


//-----------------------------------------------------------------------------
// Fixes up the asset name
//-----------------------------------------------------------------------------
void IResourceAccessControl::FixupResourceName( const char *pResourceName, char *pBuf, int nBufLen )
{
	V_StripExtension( pResourceName, pBuf, nBufLen );
	V_FixSlashes( pBuf, '/' );
	V_RemoveDotSlashes( pBuf, '/' );
}


//-----------------------------------------------------------------------------
// Creates a resource list
//-----------------------------------------------------------------------------
ResourceList_t IResourceAccessControl::CreateResourceList( const char *pDebugName )
{
	int nIndex = std::ssize( m_ResourceLists ); m_ResourceLists.emplace_back();
	m_ResourceLists[nIndex].m_DebugName.assign( ks::nz( pDebugName ) );
	return (ResourceList_t)(intp)nIndex;
}

void IResourceAccessControl::DestroyAllResourceLists( )
{
	m_ResourceLists.clear(); m_ResourceLists.shrink_to_fit();
	std::memset( m_pLimitAccess, 0xFF, sizeof(m_pLimitAccess) );
}

bool IResourceAccessControl::ContainsResource( ResourceList_t hResourceList, ResourceTypeOld_t nType, const char *pResourceName )
{
	char pBuf[MAX_PATH];
	FixupResourceName( pResourceName, pBuf, sizeof(pBuf) );

	int nIndex = size_cast< int >( (intp)hResourceList );
	std::vector< std::string > &list = m_ResourceLists[nIndex].m_Resources[nType];
	int nCount = std::ssize( list );
	for ( int i = 0; i < nCount; ++i )
	{
		if ( !V_stricmp( pBuf, list[i].data() ) )
			return true;
	}
	return false;
}

void IResourceAccessControl::AddResource( ResourceList_t hResourceList, ResourceTypeOld_t nType, const char *pResourceName )
{
	if ( ContainsResource( hResourceList, nType, pResourceName ) )
		return;

	int nIndex = size_cast< int >( (intp)hResourceList );
	int nSubIndex = std::ssize( m_ResourceLists[nIndex].m_Resources[nType] ); m_ResourceLists[nIndex].m_Resources[nType].emplace_back();

	char pBuf[MAX_PATH];
	FixupResourceName( pResourceName, pBuf, sizeof(pBuf) );
	m_ResourceLists[nIndex].m_Resources[nType][nSubIndex].assign( ks::nz( pBuf ) );
}

void IResourceAccessControl::LimitAccess( ResourceList_t hResourceList )
{
	if ( !res_restrict_access.GetInt() )
		return;

	int nIndex = FindOrAddCurrentThreadID();
	if ( ( m_pLimitAccess[nIndex] >= 0 ) && ( hResourceList != RESOURCE_LIST_INVALID ) )
	{
		Warning( "Attempted to limit access while already limiting access!\n" );
		return;
	}

	m_pLimitAccess[nIndex] = size_cast< int >( (intp)hResourceList );
}

bool IResourceAccessControl::IsAccessAllowed( ResourceTypeOld_t nType, const char *pResourceName )
{
	int nIndex = FindOrAddCurrentThreadID();
	if ( m_pLimitAccess[nIndex] < 0 )
		return true;

	int hResourceList = m_pLimitAccess[nIndex];
	if ( ContainsResource( (ResourceList_t)( intp )hResourceList, nType, pResourceName ) )
		return true;

	static_assert( std::size( s_pResourceTypeName ) == RESOURCE_TYPE_OLD_COUNT );
	Warning( "Access to %s resource \"%s\" denied. Missing precache in %s?\n",
		s_pResourceTypeName[nType], pResourceName, m_ResourceLists[hResourceList].m_DebugName.data() );

	return false;
}
