#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

import ks.math.compressed_vector;
import ks.math.vector;
import ks.math.vector2d;
import ks.math.vmatrix;
import ks.platform;
#include "engine/ishadowmgr.h"
import std;
#include "surfacehandle.h"
class IMatRenderContext;

//-----------------------------------------------------------------------------
// Forward declarations
//-----------------------------------------------------------------------------
class IDispInfo;


//-----------------------------------------------------------------------------
// Singleton
//-----------------------------------------------------------------------------
#ifndef DEDICATED
extern IShadowMgr* g_pShadowMgr;
#endif
