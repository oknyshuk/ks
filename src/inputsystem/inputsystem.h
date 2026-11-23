#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

import ks.core.basetypes;
import ks.core.platform;
import ks.core.platwindow;
import ks.core.types;
import ks.core.wchartypes;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.vector;
import ks.platform;
import ks.tier1.appinstance;
import ks.tier1.iappsystem;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import ks.tier1.map_ops;
#include "appframework/ilaunchermgr.h"

#include "inputsystem/iinputsystem.h"
#include "tier2/tier2.h"
import ks.tier1.convar;

#include "inputsystem/ButtonCode.h"
#include "inputsystem/AnalogCode.h"
import std;
#include "input_device.h"

// Should we generate UI events?
inline bool IInputSystem::ShouldGenerateUIEvents() const
{
	return m_nUIEventClientCount > 0;
}
