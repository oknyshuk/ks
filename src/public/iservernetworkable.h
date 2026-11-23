#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

import ks.core.basetypes;
import ks.core.wchartypes;
import ks.platform;
#include "ihandleentity.h"
import std;
#include "const.h"
#include "bspfile.h"

// Entities can span this many clusters before we revert to a slower area checking algorithm
inline constexpr auto MAX_FAST_ENT_CLUSTERS = 4;
inline constexpr auto MAX_ENT_CLUSTERS = 64;
inline constexpr auto MAX_WORLD_AREAS = 8;


class ServerClass;
class SendTable;
struct edict_t;
class IServerUnknown;
class CSerialEntity;
class CBaseNetworkable;


class CCheckTransmitInfo
{
public:
	edict_t	*m_pClientEnt;	// pointer to receiver edict
	byte	m_PVS[PAD_NUMBER( MAX_MAP_CLUSTERS,8 ) / 8];
	int		m_nPVSSize;		// PVS size in bytes

	std::bitset<MAX_EDICTS>	*m_pTransmitEdict;	// entity n is already marked for transmission
	std::bitset<MAX_EDICTS>	*m_pTransmitAlways; // entity n is always sent even if not in PVS (HLTV and Replay only)
	
	int 	m_AreasNetworked; // number of networked areas 
	int		m_Areas[MAX_WORLD_AREAS]; // the areas
	
	// This is used to determine visibility, so if the previous state
	// is the same as the current state (along with pvs and areas networked),
	// then the parts of the map that the player can see haven't changed.
	byte	m_AreaFloodNums[MAX_MAP_AREAS];
	int		m_nMapAreas;
	void Reset()
	{
		m_nPVSSize = 0;
		m_pTransmitEdict = nullptr;
		m_pTransmitAlways = nullptr;
		m_AreasNetworked = 0;
		m_nMapAreas = 0;
	}
};

//-----------------------------------------------------------------------------
// Stores information necessary to perform PVS testing.
//-----------------------------------------------------------------------------
struct PVSInfo_t
{
	// headnode for the entity's bounding box
	short		m_nHeadNode;			

	// number of clusters or -1 if too many
	short		m_nClusterCount;		

	// cluster indices
	unsigned short *m_pClusters;	

	// For dynamic "area portals"
	short		m_nAreaNum;
	short		m_nAreaNum2;

	// current position
	float		m_vCenter[3];

private:
	unsigned short m_pClustersInline[MAX_FAST_ENT_CLUSTERS];

	friend class IVEngineServer;
};


// IServerNetworkable is the interface the engine uses for all networkable data.
class IServerNetworkable
{
// These functions are handled automatically by the server_class macros and CBaseNetworkable.
public:
	// Gets at the entity handle associated with the collideable
	[[gnu::weak]] IHandleEntity	*GetEntityHandle();

	// Tell the engine which class this object is.
	[[gnu::weak]] ServerClass*	GetServerClass();

	[[gnu::weak]] edict_t			*GetEdict() const;

	[[gnu::weak]] const char*		GetClassName() const;
	[[gnu::weak]] void			Release();

	[[gnu::weak]] int				AreaNum() const;

	// In place of a generic QueryInterface.
	[[gnu::weak]] CBaseNetworkable* GetBaseNetworkable();
	[[gnu::weak]] IServerUnknown*	GetBaseEntity(); // Only used by game code, which casts it to its entity class.
	[[gnu::weak]] PVSInfo_t*		GetPVSInfo(); // get current visibilty data
	// The address the entity's send table offsets are relative to (the entity object itself, which
	// need not be where its IServerUnknown subobject is).
	[[gnu::weak]] void*			GetDataTableBasePtr();

};
