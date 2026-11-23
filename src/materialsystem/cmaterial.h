#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

import ks.core.types;
import ks.core.vprof;
import ks.math.compressed_vector;
import ks.math.vector;
import ks.platform;
import ks.tier1.convar;
import ks.tier1.filename_table;
import ks.tier1.fixed_pool;
import ks.tier1.keyvalues;
import ks.vstdlib.callqueue;
#include "imaterialinternal.h"
import std;
#include "materialsystem/imaterialvar.h"
#include "materialsystem/itexture.h"
#include "materialsystem_global.h"
#include "shaderapi/ishaderapi.h"
#include "shadersystem.h"
#include "itextureinternal.h"

//-----------------------------------------------------------------------------
// Material implementation
//-----------------------------------------------------------------------------
