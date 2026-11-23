#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

#include "ihandleentity.h"

class ICollideable;
class IServerNetworkable;


// This is the server's version of IUnknown. We may want to use a QueryInterface-like
// mechanism if this gets big.
class IServerUnknown : public IHandleEntity
{
public:
	// Gets the interface to the collideable + networkable representation of the entity
	// the methods are defined by the server (CBaseEntity is the one implementor; game/server/baseentity.cpp)
	[[gnu::weak]] ICollideable*		GetCollideable();
	[[gnu::weak]] IServerNetworkable*	GetNetworkable();
	// The game's entity object; the game casts it to its entity class.
	[[gnu::weak]] IServerUnknown*		GetBaseEntity();
};
