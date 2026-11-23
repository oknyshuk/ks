#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2009 Valve Corporation


import std;


import ks.core.threadtools;
import ks.platform;
import ks.tier1.iappsystem;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import ks.tier1.keyvalues;
#include "const.h"

#include "inetmsghandler.h"
#include "matchmaking/imatchframework.h"
#include "igameevents.h"

#include "tier2/tier2.h"

#include "extkeyvalues.h"


class IMatchFramework;


#include "mm_extensions.h"
#include "mm_events.h"
#include "mm_voice.h"
#include "mm_session.h"
#include "mm_netmgr.h"

#include "matchsystem.h"
#include "playermanager.h"



extern IMatchFramework *g_pMMF;

extern const char *COM_GetModDirectory();
extern bool IsLocalClientConnectedToServer();
