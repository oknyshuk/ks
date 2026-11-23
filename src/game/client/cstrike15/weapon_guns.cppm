// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2009 Valve Corporation

module;
#include "client_class.h"
#include "edict.h"
#include "../predictable_entity.h"
#include "../reflect_predmap.h"
#include "../reflect_recvtable.h"
#include "networkvar.h"
#include "reflect_annotations.h"
#include "tier2/resourceprecacher.h"
#include "vphysics_interface.h"
#include "engine/ivmodelinfo.h"
#include "inputsystem/iinputsystem.h"
#include "irecipientfilter.h"
#include "platforminputdevice.h"
#include "../cdll_client_int.h"
#include "../cdll_util.h"
#include "../shareddefs.h"
#include "declare_class.h"
#include "materialsystem/imaterialvar.h"
#include "shaderapi/ishaderapi.h"
#include "view_shared.h"
#include "../baseentity_shared.h"
#include "../weapon__stubs.h"
// headers the original (pre-split) context of these declarations included
#include "activitylist.h"
#include "animation.h"
#include "bittools.h"
#include "worldsize.h"
#include "engine/IEngineSound.h"
#include "engine/IEngineTrace.h"
#include "iclientalphaproperty.h"
#include "icliententity.h"
#include "mouthinfo.h"
#include "soundinfo.h"
#include "toolframework/itoolentity.h"
#include "utils/common/scriplib.h"
#include "vcollide_parse.h"
#include "vscript/ivscript.h"
#include "baseentity.h"
#include "vscript_game.h"
#include "entity_mixins.h"

module ks.client:cstrike15.weapon_guns;

import ks.core.platform;
import ks.game.in_buttons;
import ks.game.rumble_shared;
import ks.math.mathlib;
import ks.platform;
import ks.tier1.reflect_wirevar;
import ks.game.ai_activity;
import ks.game.gamemovement;
import ks.game.mapentities_shared;
import ks.game.shareddefs;
import ks.game.iplayeranimstate;
import ks.tier1.convar;
import ks.core.basetypes;
import ks.math.compressed_vector;
import ks.math.vector;
import ks.tier1.strtools;
import std;
import ks.tier1.closed_set;
import std.compat;
import ks.core.dbg;
import ks.core.types;
import ks.math.vector2d;
import ks.tier1.bit_ops;
import ks.tier1.exprevaluator;
import ks.tier1.fmtstr;
import ks.tier1.iconvar;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import ks.tier1.registry;
import ks.tier1.vector_ops;
import ks.core.random;
import ks.math.vmatrix;
import :achievements_and_stats_interface;
import :cstrike15.cs_player_shared;
import :cstrike15.player;
import :econ.econ_item_schema_minimal;
import :entity_core;
import :precache;

// The gun classes (a partition, so the closed set of entity kinds can see them).

using namespace ::ks::reflect;
DECLARE_CLASS_SIMPLE_DERIVED( AK47, WeaponCSBaseGun, DT_WeaponAK47 )
DECLARE_CLASS_SIMPLE_DERIVED( WeaponAug, WeaponCSBaseGun, DT_WeaponAug )
DECLARE_CLASS_SIMPLE_DERIVED( WeaponAWP, WeaponCSBaseGun, DT_WeaponAWP )
DECLARE_CLASS_SIMPLE_DERIVED( WeaponBizon, WeaponCSBaseGun, DT_WeaponBizon )
DECLARE_CLASS_SIMPLE_DERIVED( WeaponFamas, WeaponCSBaseGun, DT_WeaponFamas )
DECLARE_CLASS_SIMPLE_DERIVED( WeaponFiveSeven, WeaponCSBaseGun, DT_WeaponFiveSeven )
DECLARE_CLASS_SIMPLE_DERIVED( WeaponG3SG1, WeaponCSBaseGun, DT_WeaponG3SG1 )
DECLARE_CLASS_SIMPLE_DERIVED( WeaponGalil, WeaponCSBaseGun, DT_WeaponGalil )
DECLARE_CLASS_SIMPLE_DERIVED( WeaponGalilAR, WeaponCSBaseGun, DT_WeaponGalilAR )
DECLARE_CLASS_SIMPLE_DERIVED( WeaponGlock, WeaponCSBaseGun, DT_WeaponGlock )
DECLARE_CLASS_SIMPLE_DERIVED( WeaponHKP2000, WeaponCSBaseGun, DT_WeaponHKP2000 )
DECLARE_CLASS_SIMPLE_DERIVED( WeaponM4A1, WeaponCSBaseGun, DT_WeaponM4A1 )
DECLARE_CLASS_SIMPLE_DERIVED( WeaponMAC10, WeaponCSBaseGun, DT_WeaponMAC10 )
DECLARE_CLASS_SIMPLE_DERIVED( WeaponMag7, WeaponCSBaseGun, DT_WeaponMag7 )
DECLARE_CLASS_SIMPLE_DERIVED( WeaponMP5Navy, WeaponCSBaseGun, DT_WeaponMP5Navy )
DECLARE_CLASS_SIMPLE_DERIVED( WeaponMP7, WeaponCSBaseGun, DT_WeaponMP7 )
DECLARE_CLASS_SIMPLE_DERIVED( WeaponMP9, WeaponCSBaseGun, DT_WeaponMP9 )
DECLARE_CLASS_SIMPLE_DERIVED( WeaponNegev, WeaponCSBaseGun, DT_WeaponNegev )
DECLARE_CLASS_SIMPLE_DERIVED( WeaponP228, WeaponCSBaseGun, DT_WeaponP228 )
DECLARE_CLASS_SIMPLE_DERIVED( WeaponP250, WeaponCSBaseGun, DT_WeaponP250 )
DECLARE_CLASS_SIMPLE_DERIVED( WeaponP90, WeaponCSBaseGun, DT_WeaponP90 )
DECLARE_CLASS_SIMPLE_DERIVED( SCAR17, WeaponCSBaseGun, DT_WeaponSCAR17 )
DECLARE_CLASS_SIMPLE_DERIVED( WeaponSCAR20, WeaponCSBaseGun, DT_WeaponSCAR20 )
DECLARE_CLASS_SIMPLE_DERIVED( WeaponScout, WeaponCSBaseGun, DT_WeaponScout )
DECLARE_CLASS_SIMPLE_DERIVED( WeaponSG550, WeaponCSBaseGun, DT_WeaponSG550 )
DECLARE_CLASS_SIMPLE_DERIVED( WeaponSG556, WeaponCSBaseGun, DT_WeaponSG556 )
DECLARE_CLASS_SIMPLE_DERIVED( WeaponSSG08, WeaponCSBaseGun, DT_WeaponSSG08 )
DECLARE_CLASS_SIMPLE_DERIVED( WeaponTec9, WeaponCSBaseGun, DT_WeaponTec9 )
DECLARE_CLASS_SIMPLE_DERIVED( WeaponTMP, WeaponCSBaseGun, DT_WeaponTMP )
DECLARE_CLASS_SIMPLE_DERIVED( WeaponUMP45, WeaponCSBaseGun, DT_WeaponUMP45 )
DECLARE_CLASS_SIMPLE_DERIVED( WeaponM249, WeaponCSBaseGun, DT_WeaponM249 )
DECLARE_CLASS_SIMPLE_DERIVED( WeaponUSP, WeaponCSBaseGun, DT_WeaponUSP )

// the stub weapons (registered in clientmode_csnormal.cpp)
DECLARE_STUB_WEAPON_CLASS( WeaponCycler, CBaseCombatWeapon )
DECLARE_STUB_WEAPON_CLASS( WeaponCubemap, CBaseCombatWeapon )
