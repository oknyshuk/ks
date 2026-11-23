// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

module;
#include "declare_class.h"
#include "eiface.h"
#include "networkvar.h"
#include "reflect.h"
#include "responserules/response_types.h"
#include "studio.h"
#include "vphysics_interface.h"
#include "../baseentity.h"
#include "../reflect_datamap.h"
#include "../util.h"
#include "igameevents.h"
#include "server_class.h"
#include "tier2/resourceprecacher.h"
#include "../ai_criteria.h"
#include "../reflect_sendtable.h"
#include "irecipientfilter.h"
#include "reflect_annotations.h"
module ks.server:cstrike15.point_ents;

import ks.tier1.closed_set;
import ks.platform;
import ks.tier1.convar;
import ks.tier1.cvar;
import ks.tier1.icvar;
import ks.tier1.interfaces;
import ks.tier1.reflect_wirevar;
import ks.game.shareddefs;
import ks.game.gamemovement;
import ks.game.mapentities_shared;
import ks.core.random;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.pfns;
import ks.math.ssemath;
import ks.math.transform;
import ks.math.vector;
import ks.core.basetypes;
import ks.core.wchartypes;
import ks.core.types;
import :animating;
import :breakable;
import :brush;
import :combat_character;
import :cstrike15.Effects.chicken;
import :cstrike15.bot.bot;
import :cstrike15.bot.cs_bot;
import :cstrike15.gamerules;
import :cstrike15.nav;
import :cstrike15.player;
import :cstrike15.stats;
import :cstrike15.weapons;
import :econ.econ_item_schema_minimal;
import :effects;
import :entity;
import :entity_core;
import :entity_handle;
import :entity_io;
import :entity_list;
import :env;
import :flex;
import :functors;
import :game_system;
import :gamerules;
import :logic;
import :nav;
import :phys_objects;
import :physics;
import :player;
import :props;
import :reflect_fields;
import :shared_defs;
import :sharedvar;
import :sound;
import :tempent;
import :triggers;
import :vscript_glue;
import :weapon_info;

// The entity classes of point.cpp (their members are defined there), visible to :entity_kinds.

inline constexpr auto NUM_BULLET_SEED_BITS = 8;

class CSurroundTest : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CSurroundTest > m_kindStamp{ this };
public:
	~CSurroundTest();
private:
public:
	DECLARE_CLASS( CSurroundTest, CPointEntity );

	[[= ks::reflect::Input{ .name = "FireCorrectOutput", .type = FIELD_VOID } ]] void	FireCorrectOutput( inputdata_t &inputdata );
	void	Spawn_Impl( void );

private:
	
	[[= ks::reflect::Key{ .name = "On2Speakers" } ]] COutputEvent m_On2Speakers;
	[[= ks::reflect::Key{ .name = "On4Speakers" } ]] COutputEvent m_On4Speakers;
	[[= ks::reflect::Key{ .name = "On51Speakers" } ]] COutputEvent m_On51Speakers;

	DECLARE_DATADESC();
};

class CTERadioIcon : public CBaseTempEntity
{
	[[= ks::reflect::NetTable{ .name = "DT_TERadioIcon" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTERadioIcon, CBaseTempEntity );

					CTERadioIcon( const char *name );
	~CTERadioIcon( void );

	void Precache( void );
	
	DECLARE_SERVERCLASS_NONVIRTUAL();

public:

	[[= ks::reflect::Net{ .bits = 8, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_iAttachToClient{ this };
};

class CTEFireBullets : public CBaseTempEntity
{
	[[= ks::reflect::NetTable{ .name = "DT_TEFireBullets", .base = false } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTEFireBullets, CBaseTempEntity );
	DECLARE_SERVERCLASS_NONVIRTUAL();

					CTEFireBullets( const char *name );
	~CTEFireBullets( void );

public:
	[[= ks::reflect::Net{ .bits = 6, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_iPlayer{ this };
	[[= ks::reflect::Net{ .bits = 16, .flags = SPROP_UNSIGNED } ]] ks::net::var< uint16 > m_nItemDefIndex{ this };
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_vecOrigin{ this };
	[[= ks::reflect::Net{ .bits = 13, .index = 1 } ]]  [[= ks::reflect::Net{ .bits = 13, .index = 0 } ]] ks::net::vec< QAngle > m_vecAngles{ this };
	[[= ks::reflect::Net{ .bits = 6, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_iWeaponID{ this };
	[[= ks::reflect::Net{ .bits = 1, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_iMode{ this };
	[[= ks::reflect::Net{ .bits = NUM_BULLET_SEED_BITS, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_iSeed{ this };
	[[= ks::reflect::Net{ .bits = 10, .low = 0, .high = 1 } ]] ks::net::var< float > m_fInaccuracy{ this };
	[[= ks::reflect::Net{ .bits = 10, .low = 0, .high = 1000 } ]] ks::net::var< float > m_flRecoilIndex{ this };
	[[= ks::reflect::Net{ .bits = 8, .low = 0, .high = 0.1f } ]] ks::net::var< float > m_fSpread{ this };
	[[= ks::reflect::Net{ .bits = 6, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_iSoundType{ this };
};

class CTEPlantBomb : public CBaseTempEntity
{
	[[= ks::reflect::NetTable{ .name = "DT_TEPlantBomb", .base = false } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTEPlantBomb, CBaseTempEntity );
	DECLARE_SERVERCLASS_NONVIRTUAL();

					CTEPlantBomb( const char *name );
	~CTEPlantBomb( void );

public:
	[[= ks::reflect::Net{ .bits = 6, .flags = SPROP_UNSIGNED } ]] ks::net::var< int > m_iPlayer{ this };
	[[= ks::reflect::Net{ .bits = -1, .flags = SPROP_COORD, .enc = ks::reflect::WireEnc::Vector } ]] ks::net::vec< Vector > m_vecOrigin{ this };
	[[= ks::reflect::Net{ .bits = 1, .flags = SPROP_UNSIGNED } ]] ks::net::var< PlantBombOption_t > m_option{ this };
};
