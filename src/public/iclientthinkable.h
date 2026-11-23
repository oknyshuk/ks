#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

#include "iclientunknown.h"

class CClientThinkHandlePtr;
typedef CClientThinkHandlePtr* ClientThinkHandle_t;


// Entities that implement this interface can be put into the client think list.
class IClientThinkable
{
public:
	KS_CLIENT_THINKABLE_METHODS( KS_CLIENT_OBJ_DECLARE )

	ClientObjKind m_thinkableKind = ClientObjKind::None;
};
