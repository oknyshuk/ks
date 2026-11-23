// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

module;
#include "client_class.h"
#include "reflect_recvtable.h"
module ks.client;


import :entity_kinds;
import ks.platform;
import ks.tier1.reflect_wirevar;
import :animating;
import :brush;
import :clientmode;
import :combat_character;
import :core_types;
import :cstrike15.gamerules;
import :cstrike15.hud;
import :cstrike15.player;
import :cstrike15.stats;
import :cstrike15.weapons;
import :effects;
import :entity;
import :entity_core;
import :entity_handle;
import :entity_list;
import :env_lighting;
import :flex;
import :game_system;
import :gamerules;
import :hud_core;
import :particles;
import :player;
import :reflect_fields;
import :render;
import :shared_defs;
import :vscript_glue;
import :weapon_info;
import :precache;

using namespace ::ks::reflect;

IMPLEMENT_REFLECT_CLIENTCLASS( CBaseDoor, DT_BaseDoor, CBaseDoor )

CBaseDoor::CBaseDoor( void )
{
	m_flWaveHeight = 0.0f;
}

CBaseDoor::~CBaseDoor() noexcept
{
}
