#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

import ks.core.threadtools;
import ks.core.tslist;
import ks.math.ssequaternion;
import ks.platform;
import ks.tier1.convar;
import ks.tier1.datamanager;
import ks.tier1.fixed_pool;
import ks.tier1.iappsystem;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import std;
#include "datacache_common.h"
#include "tier3/tier3.h"
#include "datacache/idatacache.h"

//---------------------------------------------------------

extern IDataCache g_DataCache;
