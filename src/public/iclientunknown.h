#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

import ks.platform;
#include "ihandleentity.h"
#include "client_objects.h"

class IClientNetworkable;
class IClientRenderable;
class ICollideable;
class IClientEntity;
class IClientThinkable;
class IClientModelRenderable;
class CClientAlphaProperty;



// This is the client's version of IUnknown. We may want to use a QueryInterface-like
// mechanism if this gets big.
class IClientUnknown : public IHandleEntity
{
public:
	// the methods are functions of the engine (client_objects.h)
	KS_CLIENT_UNKNOWN_METHODS( KS_CLIENT_OBJ_DECLARE )

	ClientObjKind m_unknownKind = ClientObjKind::None;
};
