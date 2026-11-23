#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

import std;
import ks.platform;

class IClientEntity;
class ClientClass;
class IClientNetworkable;
class CBaseHandle;
class IClientUnknown;

// Cached info for networked entities.
// NOTE: Changing this changes the interface between engine & client
struct EntityCacheInfo_t
{
	// Cached off because GetClientNetworkable is called a *lot*
	IClientNetworkable *m_pNetworkable;
	unsigned short m_BaseEntitiesIndex;	// Index into m_BaseEntities (or m_BaseEntities.InvalidIndex() if none).
	unsigned short m_bDormant;	// cached dormant state - this is only a bit
};

//-----------------------------------------------------------------------------
// Purpose: Exposes IClientEntity's to engine
//-----------------------------------------------------------------------------
// Stateless: the methods are defined by the client (classmap.cpp) and run on its CClientEntityList.
class IClientEntityList
{
public:
	// Get IClientNetworkable interface for specified entity
	[[gnu::weak]] IClientNetworkable*	GetClientNetworkable( int entnum );
	[[gnu::weak]] IClientNetworkable*	GetClientNetworkableFromHandle( CBaseHandle hEnt );
	[[gnu::weak]] IClientUnknown*		GetClientUnknownFromHandle( CBaseHandle hEnt );

	// NOTE: This function is only a convenience wrapper.
	// It returns GetClientNetworkable( entnum )->GetIClientEntity().
	[[gnu::weak]] IClientEntity*		GetClientEntity( int entnum );
	[[gnu::weak]] IClientEntity*		GetClientEntityFromHandle( CBaseHandle hEnt );

	// Returns number of entities currently in use
	[[gnu::weak]] int					NumberOfEntities( bool bIncludeNonNetworkable );

	// Returns highest index actually used
	[[gnu::weak]] int					GetHighestEntityIndex( void );

	// Sizes entity list to specified size
	[[gnu::weak]] void				SetMaxEntities( int maxents );
	[[gnu::weak]] int					GetMaxEntities( );
	[[gnu::weak]] EntityCacheInfo_t	*GetClientNetworkableArray();
};

extern IClientEntityList *entitylist;

