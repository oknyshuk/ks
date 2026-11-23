#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

import ks.core.perfstats;
import ks.core.platform;
import ks.platform;
import ks.tier1.fmtstr;
import ks.tier1.interfaces;
import ks.vstdlib.callqueue;
#include "materialsystem/imaterialsystem.h"
import std;


class IMaterial;


inline constexpr auto MATCONFIG_FLAGS_SUPPORT_EDITOR = ( 1 << 0 );
inline constexpr auto MATCONFIG_FLAGS_SUPPORT_GBUFFER = ( 1 << 1 );
