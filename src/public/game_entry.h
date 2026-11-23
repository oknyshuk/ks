#pragma once
// SPDX-License-Identifier: MIT
// Copyright (c) 2026 oknyshuk

// The entry points of the game sides that are linked into this executable. Each side defines them in
// its module purview with extern "C++" linkage, next to the object it hands out, so the engine calls a
// side directly, without a factory or an interface name. The main entry classes (IServerGameDLL,
// IBaseClientDLL, ...) are the stateless ServerGameDLLEntry / BaseClientDLLEntry objects of eiface.h /
// cdll_int.h, whose members the side defines.
//
// srcds has no client: dedicated_main/main.cpp defines the ks::client functions, linked() returns false
// and the others are never called.

#include "ihltvdirector.h"
#include "icliententitylist.h"
#include "engine/IClientLeafSystem.h"
#include "game/client/iclientrendertargets.h"
#include "GameUI/IGameUI.h"

namespace ks::server
{
	IHLTVDirector &hltv_director();
}

namespace ks::client
{
	bool linked();							// false in an executable without client
	IClientEntityList &entity_list();
	IClientLeafSystemEngine &leaf_system();
	IClientRenderTargets &render_targets();
	GameUIHooks &game_ui_hooks();
}
