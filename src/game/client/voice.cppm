// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2008 Valve Corporation

module;
#include <stddef.h>
#include "const.h"
#include "filesystem.h"
#include "con_nprint.h"
#include "eiface.h"
#include "iclientnetworkable.h"
#include "materialsystem/imesh.h"
#include "usermessages_schema.h"
#include "cdll_client_int.h"
#include "hud_macros.h"
#include "client_class.h"
#include "edict.h"
#include "engine/ivmodelinfo.h"
#include "igameevents.h"
#include "reflect_recvtable.h"
#include "vscript/ivscript.h"
#include "tier2/resourceprecacher.h"
#include "declare_class.h"
#include "reflect_annotations.h"
#include "materialsystem/imaterial.h"
#include "materialsystem/imaterialproxy.h"
#include "materialsystem/imaterialvar.h"
#include "imaterialproxydict.h"
#include "datamap.h"
#include "string_t.h"
#include "inputsystem/ButtonCode.h"
#include "hud_element_helper.h"
#include "cdll_int.h"
#include "shake.h"
module ks.client:voice;

import std;
import ks.tier1.closed_set;
import std.compat;
import ks.game.entity_cast;
import ks.tier1.keyvalues;
import ks.core.basetypes;
import ks.core.dbg;
import ks.core.types;
import ks.math.compressed_vector;
import ks.math.ssemath;
import ks.math.vector;
import ks.platform;
import ks.tier1.bit_ops;
import ks.tier1.convar;
import ks.tier1.iconvar;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import ks.tier1.reflect_wirevar;
import ks.tier1.registry;
import ks.tier1.strtools;
import ks.game.shareddefs;
import ks.game.gamemovement;
import ks.core.wchartypes;
import ks.core.cmdline;
import ks.core.logging;
import ks.tier1.fmtstr;
import ks.game.mapentities_shared;
import ks.tier1.byte_reader;
import ks.core.mem;
import ks.core.threadtools;
import ks.tier1.vector_ops;
import ks.core.platform;
import ks.game.in_buttons;
import ks.core.vprof;
import ks.tier1.map_ops;
import :achievements_and_stats_interface;
import :cstrike15.cs_player_shared;
import :econ.econ_item_schema_minimal;
import :entity_core;
import :game_system;
import :precache;

// The entity classes of voice.cpp (a partition, so the closed set of entity kinds can see them).

class CWaterLODControl : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CWaterLODControl > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs (assert_definition, import_export_decl) declaring the
	// implicit special members of a module class lazily, e.g. under members_of() in the reflection emitters.
	CWaterLODControl();
	~CWaterLODControl() noexcept;
private:
	[[= ks::reflect::NetTable{ .name = "DT_WaterLODControl" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CWaterLODControl, CBaseEntity );

	DECLARE_CLIENTCLASS();

	void OnDataChanged_Impl(DataUpdateType_t updateType);
	bool ShouldDraw_Impl();

private:
	[[= ks::reflect::Net{} ]] float m_flCheapWaterStartDistance;
	[[= ks::reflect::Net{} ]] float m_flCheapWaterEndDistance;
};

class [[= MaterialProxyName{ .name = "WaterLOD" } ]] CWaterLODMaterialProxy : public IMaterialProxy
{
public:
	CWaterLODMaterialProxy();
	~CWaterLODMaterialProxy() noexcept;
	bool Init_Impl( IMaterial *pMaterial, KeyValues *pKeyValues );
	void OnBind_Impl( void *pC_BaseEntity );
	IMaterial *GetMaterial_Impl();

public:
	IMaterialVar *m_pCheapWaterStartDistanceVar;
	IMaterialVar *m_pCheapWaterEndDistanceVar;
};

class [[= MaterialProxyName{ .name = "WorldDims" } ]] CWorldDimsProxy : public IMaterialProxy
{
public:
	CWorldDimsProxy();
	~CWorldDimsProxy() noexcept;
	bool Init_Impl( IMaterial *pMaterial, KeyValues *pKeyValues );
	void OnBind_Impl( void *pC_BaseEntity );
	IMaterial *GetMaterial_Impl();

public:
	IMaterialVar *m_pMinsVar;
	IMaterialVar *m_pMaxsVar;
};

class CVScriptGameSystem : public CAutoGameSystemPerFrame
{
public:
	CVScriptGameSystem();

public:
	void LevelInitPreEntity_Impl( void );

	void LevelInitPostEntity_Impl( void );

	void LevelShutdownPostEntity_Impl( void );

	void FrameUpdatePostEntityThink();

	bool m_bAllowEntityCreationInScripts;
};
