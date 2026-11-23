#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2009 Valve Corporation

import ks.core.platform;
import ks.platform;
#include "mm_framework.h"

import std;

enum PacketTargetType
{
	PTT_PLAYER = 0,
	PTT_GAME,
};

bool IsValidXNKID( XNKID xnkid );



extern IMatchSystem *g_pMatchSystem;
