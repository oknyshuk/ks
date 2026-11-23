#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

import std;
import ks.core.basetypes;
import ks.core.types;
import ks.platform;
import ks.tier1.bitbuf;
import ks.tier1.keyvalues;

#include "net.h"
#include "demofile/demoformat.h"
#include "netmessages_signon.h"

class CDemoFile;
class ServerClass;
class CGameInfo;
struct CDemoPlaybackParameters_t;
struct DemoImportantTick_t;
struct DemoImportantGameEvent_t;
class CDemoFile;


class CDemoRecorder;



class CDemoPlayer;


#if !defined( DEDICATED )
extern CDemoPlayer *const demoplayer;	// reference to current demo player
extern CDemoRecorder *demorecorder; // reference to current demo recorder
#endif
