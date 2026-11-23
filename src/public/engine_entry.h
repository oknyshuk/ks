#pragma once
// SPDX-License-Identifier: MIT
// Copyright (c) 2026 oknyshuk

// The engine objects the game sides use. The engine defines each accessor next to its object
// (src/engine), so a side reaches the engine by a direct call, without a factory or a name.

#include "cdll_int.h"
#include "eiface.h"
#include "IGameUIFuncs.h"
#include "iefx.h"
#include "iengineui.h"
#include "igameevents.h"
#include "ispatialpartition.h"
#include "ivoiceserver.h"
#include "ivrenderview.h"
#include "networkstringtabledefs.h"
#include "engine/IEngineSound.h"
#include "engine/IEngineTrace.h"
#include "engine/IStaticPropMgr.h"
#include "engine/iblackbox.h"
#include "engine/ishadowmgr.h"
#include "engine/ivdebugoverlay.h"
#include "engine/ivmodelinfo.h"
#include "engine/ivmodelrender.h"
#include "tier2/tier2_logging.h"
#include "vphysics_interface.h"

namespace ks::eng
{
	// Shared by both sides.
	ISpatialPartition &spatial_partition();
	IStaticPropMgr &static_props();
	CFileLoggingListener &file_logging_listener();
	IGameEventManager2 &game_events();
	IBlackBox &black_box();
	IUploadGameStats &upload_game_stats();
	IVPhysicsDebugOverlay &physics_debug_overlay();

	// For the server.
	IVEngineServer &engine_server();
	IVoiceServer &voice_server();
	INetworkStringTableContainer &string_tables_server();
	IEngineSound &sound_server();
	IVModelInfo &model_info_server();
	IEngineTrace &trace_server();

	// For the client.
	IVEngineClient &engine_client();
	IVModelRender &model_render();
	IVEfx &efx();
	IEngineTrace &trace_client();
	IVRenderView &render_view();
	IVDebugOverlay &debug_overlay();
	IVModelInfoClient &model_info_client();
	IEngineUI &engine_ui();
	INetworkStringTableContainer &string_tables_client();
	IShadowMgr &shadow_mgr();
	IEngineSound &sound_client();
	IGameUIFuncs &game_ui_funcs();
}
