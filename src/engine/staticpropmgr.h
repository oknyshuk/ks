#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

// Purpose: This file contains a little interface to deal with static prop collisions

import std;
import ks.core.basetypes;
import ks.core.logging;
import ks.core.wchartypes;
import ks.platform;
#include "engine/IStaticPropMgr.h"

// FIXME: Remove! Only here for the test against old code
#include "enginetrace.h"

//-----------------------------------------------------------------------------
// foward declarations
//-----------------------------------------------------------------------------
class ICollideable;
struct LightCacheHandle_t__;
using LightCacheHandle_t = LightCacheHandle_t__ *;
class IPooledVBAllocator;

extern LoggingChannelID_t LOG_StaticPropManager;;

//-----------------------------------------------------------------------------
// The engine's static prop manager
//-----------------------------------------------------------------------------


//-----------------------------------------------------------------------------
// Singleton access
//-----------------------------------------------------------------------------
IStaticPropMgr* StaticPropMgr();
