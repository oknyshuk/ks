#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

// Purpose: Handles all the functions for implementing remote access to the engine

import ks.core.basetypes;
import ks.platform;
import ks.tier1.byte_writer;
import ks.tier1.keyvalues;
import ks.tier1.kvpacker;
import ks.tier1.netadr;
import ks.tier1.strtools;
import ks.tier1.text_writer;
import ks.tier1.timeutils;
import ks.tier1.uniqueid;
#include "igameserverdata.h"
import std;

class CRConServer;




extern IGameServerData g_ServerRemoteAccess;
extern "C" void NotifyDedicatedServerUI(const char *message);
