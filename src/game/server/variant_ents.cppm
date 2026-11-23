// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2008 Valve Corporation

module;
#include <stddef.h>
#include "datamap.h"
#include "edict.h"
#include "ivoiceserver.h"
#include "networkvar.h"
#include "usermessages_schema.h"
#include "datamodel/dmattributetypes.h"
#include "eiface.h"
#include "igameevents.h"
#include "responserules/response_types.h"
#include "server_class.h"
#include "studio.h"
#include "vphysics_interface.h"
#include "ai_criteria.h"
#include "baseentity.h"
#include "reflect_sendtable.h"
#include "util.h"
#include "vote_controller.h"
#include "vscript/ivscript.h"
#include "vscript_game.h"
#include "reflect.h"
#include "reflect_datamap.h"
#include "declare_class.h"
#include "editor_sendcommand.h"
#include "model_types.h"
#include "worldsize.h"
#include "filesystem.h"
#include "string_t.h"
#include "tier2/tier2_logging.h"
#include "shareddefs.h"
module ks.server:variant_ents;








import ks.game.mapentities_shared;
import ks.game.shareddefs;
import std;
import ks.tier1.closed_set;
import std.compat;
import ks.core.dbg;
import ks.core.platform;
import ks.platform;
import ks.tier1.bit_ops;
import ks.tier1.convar;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import ks.tier1.reflect_wirevar;
import ks.tier1.registry;
import ks.game.gamemovement;
import ks.core.types;
import ks.tier1.iconvar;
import ks.tier1.strtools;
import ks.tier1.vector_ops;
import ks.core.cmdline;
import ks.core.logging;
import ks.core.tslist;
import ks.core.vprof;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.vector;
import ks.tier1.fmtstr;
import ks.tier1.keyvalues;
import ks.game.ai_activity;
import ks.tier1.byte_reader;
import ks.tier1.intern_pool;
import ks.core.mem;
import ks.core.threadtools;
import :animating;
import :breakable;
import :brush;
import :combat_character;
import :core_types;
import :cstrike15.bot.bot;
import :cstrike15.bot.cs_bot;
import :cstrike15.gamerules;
import :cstrike15.hostage.cs_simple_hostage;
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

bool VScriptServerInit();

void VScriptServerTerm();

// The entity classes of variant.cpp (their members are defined there), visible to :entity_kinds.

class CWaterLODControl : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CWaterLODControl > m_kindStamp{ this };
public:
	~CWaterLODControl();
private:
	[[= ks::reflect::NetTable{ .name = "DT_WaterLODControl", .base = false } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CWaterLODControl, CBaseEntity );

	CWaterLODControl();

	void Spawn_Impl( void );
	using BaseClass::KeyValue_Impl;
	bool KeyValue_Impl( const char *szKeyName, const char *szValue );
	int  UpdateTransmitState_Impl();
	void SetCheapWaterStartDistance( inputdata_t &inputdata );
	void SetCheapWaterEndDistance( inputdata_t &inputdata );

	int	ObjectCaps_Impl( void ) { return BaseClass::ObjectCaps_Impl() & ~FCAP_ACROSS_TRANSITION; }

	DECLARE_SERVERCLASS();
	DECLARE_DATADESC();

private:
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Key{ .name = "cheapwaterstartdistance" } ]] [[= ks::reflect::Key{ .name = "SetCheapWaterStartDistance", .input = true } ]] ks::net::var< float > m_flCheapWaterStartDistance{ this };
	[[= ks::reflect::Net{ .bits = 0, .flags = SPROP_NOSCALE } ]] [[= ks::reflect::Key{ .name = "cheapwaterenddistance" } ]] [[= ks::reflect::Key{ .name = "SetCheapWaterEndDistance", .input = true } ]] ks::net::var< float > m_flCheapWaterEndDistance{ this };
};

class CWC_UpdateIgnoreList : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CWC_UpdateIgnoreList > m_kindStamp{ this };
public:
	~CWC_UpdateIgnoreList();
private:
public:
	DECLARE_CLASS( CWC_UpdateIgnoreList, CBaseEntity );

	enum { MAX_IGNORELIST_NAMES = 16 }; ///< the number of names in the array below

	inline const string_t &GetName( int x ) const { return m_nIgnoredEntityNames[x]; } 

protected:
	// the list of names to ignore
	[[= ks::reflect::Key{ .name = "IgnoredName16", .index = 15 } ]] [[= ks::reflect::Key{ .name = "IgnoredName15", .index = 14 } ]] [[= ks::reflect::Key{ .name = "IgnoredName14", .index = 13 } ]] [[= ks::reflect::Key{ .name = "IgnoredName13", .index = 12 } ]] [[= ks::reflect::Key{ .name = "IgnoredName12", .index = 11 } ]] [[= ks::reflect::Key{ .name = "IgnoredName11", .index = 10 } ]] [[= ks::reflect::Key{ .name = "IgnoredName10", .index = 9 } ]] [[= ks::reflect::Key{ .name = "IgnoredName09", .index = 8 } ]] [[= ks::reflect::Key{ .name = "IgnoredName08", .index = 7 } ]] [[= ks::reflect::Key{ .name = "IgnoredName07", .index = 6 } ]] [[= ks::reflect::Key{ .name = "IgnoredName06", .index = 5 } ]] [[= ks::reflect::Key{ .name = "IgnoredName05", .index = 4 } ]] [[= ks::reflect::Key{ .name = "IgnoredName04", .index = 3 } ]] [[= ks::reflect::Key{ .name = "IgnoredName03", .index = 2 } ]] [[= ks::reflect::Key{ .name = "IgnoredName02", .index = 1 } ]] [[= ks::reflect::Key{ .name = "IgnoredName01", .index = 0 } ]] string_t m_nIgnoredEntityNames[MAX_IGNORELIST_NAMES]; 

public:
	DECLARE_DATADESC();
};

class CWeightButton : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CWeightButton > m_kindStamp{ this };
public:
	~CWeightButton();
private:
public:

	DECLARE_DATADESC();
	DECLARE_CLASS( CWeightButton, CBaseEntity ); 

	void Spawn_Impl( void );
	bool CreateVPhysics_Impl( void );

	[[= ks::reflect::Key{ .name = "OnPressed" } ]] COutputEvent m_OnPressed;				// After threshold weight has been reached
	[[= ks::reflect::Key{ .name = "OnReleased" } ]] COutputEvent m_OnReleased;				// After weight has been removed to go below weight threshold

	[[= ks::reflect::Key{ .name = "WeightToActivate" } ]] float m_fStressToActivate;				// Amount of weight required to activate
	bool m_bHasBeenPressed;					// Once the button has been pressed, fire one 
											// output until the weight is reduced below the threshold

	void TriggerThink ( void );

};

class CVScriptGameSystem : public CAutoGameSystemPerFrame
{
public:
	CVScriptGameSystem();
private:
public:
	~CVScriptGameSystem();
private:
public:
	// Inherited from IAutoServerSystem
	void LevelInitPreEntity_Impl( void )
	{
		// <sergiy> Note: we may need script VM garbage collection at this point in the future. Currently, VM does not persist 
		//          across level boundaries. GC is not necessary because our scripts are supposed to never create circular references
		//          and everything else is handled with ref counting. For the case of bugs creating circular references, the plan is to add
		//          diagnostics that detects such loops and warns the developer.
		
		m_bAllowEntityCreationInScripts = true;
		VScriptServerInit();
	}

	void LevelInitPostEntity_Impl( void )
	{
		m_bAllowEntityCreationInScripts = false;
	}

	void LevelShutdownPostEntity_Impl( void )
	{
		VScriptServerTerm();
	}

	void FrameUpdatePostEntityThink_Impl() 
	{ 
		if ( g_pScriptVM )
			g_pScriptVM->Frame( gpGlobals->frametime );
	}

	bool m_bAllowEntityCreationInScripts;
};
