#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

// Purpose: Local header for the IVTFTexture implementation - allows platform-specific
//			implementation to be placed in separate cpp files.

#include "s3tc_decode.h"
#include "vtf/vtf.h"
#include "filesystem.h"
import ks.core.basetypes;
import ks.core.types;
import ks.math.compressed_vector;
import ks.math.vector;
import ks.tier1.byte_reader;
import ks.tier1.byte_writer;
import ks.tier1.keyvalues;
import ks.tier1.kvpacker;
import ks.tier1.serialization;
import ks.tier1.timeutils;
import ks.tier1.uniqueid;
