#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

#include "materialsystem/imaterialsystemhardwareconfig.h"
import ks.tier1.interfaces;

//-----------------------------------------------------------------------------
// Material system configuration
//-----------------------------------------------------------------------------
class IHardwareConfigInternal : public IMaterialSystemHardwareConfig
{
protected:
	// Only the backend object of this program derives from it (and its members downcast to that object).
	IHardwareConfigInternal() = default;

public:
	// Gets at the HW specific shader DLL name
	const char *GetHWSpecificShaderDLLName() const;
};
