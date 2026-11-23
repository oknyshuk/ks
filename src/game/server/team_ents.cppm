// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

module;
#include "eiface.h"
#include "igameevents.h"
#include "networkvar.h"
#include "responserules/response_types.h"
#include "server_class.h"
#include "studio.h"
#include "usermessages_schema.h"
#include "vphysics_interface.h"
#include "ai_criteria.h"
#include "reflect_sendtable.h"
#include "util.h"
#include "reflect.h"
#include "reflect_datamap.h"
#include "edict.h"
#include "entitydefs.h"
#include "baseentity.h"
#include "enginecallback.h"
#include "reflect_annotations.h"
#include "const.h"
#include "declare_class.h"
#include "worldsize.h"
#include "filesystem.h"
#include "tier2/tier2_logging.h"
module ks.server:team_ents;

import std;
import ks.tier1.closed_set;
import std.compat;
import ks.core.basetypes;
import ks.core.types;
import ks.platform;
import ks.tier1.convar;
import ks.tier1.interfaces;
import ks.tier1.reflect_wirevar;
import ks.tier1.strtools;
import ks.tier1.vector_ops;
import ks.game.shareddefs;
import ks.game.gamemovement;
import ks.game.mapentities_shared;
import ks.core.dbg;
import ks.core.platform;
import ks.tier1.iconvar;
import ks.tier1.createinterface;
import ks.tier1.registry;
import ks.core.memalloc;
import ks.core.vprof;
import ks.tier1.keyvalues;
import ks.tier1.map_ops;
import ks.core.random;
import ks.math.compressed_vector;
import ks.math.vector;
import ks.core.wchartypes;
import ks.core.threadtools;
import :animating;
import :breakable;
import :brush;
import :combat_character;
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

class CTest_ProxyToggle_Networkable;
namespace DT_ProxyToggle_ProxiedData { extern SendTable g_SendTable; }
void *SendProxy_TestProxyToggle( const SendProp *pProp, const void *pStruct,
    const void *pVarData, CSendProxyRecipients *pRecipients,
    int objectID );
extern CTest_ProxyToggle_Networkable *g_pTestObj;

void Templates_RemoveAll(void);

// The entity classes of team.cpp (their members are defined there), visible to :entity_kinds.

	class CHandleTest : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CHandleTest > m_kindStamp{ this };
public:
	~CHandleTest();
private:
	[[= ks::reflect::NetTable{ .name = "DT_HandleTest" } ]]
	static constexpr bool ks_class = true;

	public:
		DECLARE_CLASS( CHandleTest, CBaseEntity );
		DECLARE_SERVERCLASS();

		CHandleTest()
		{
			m_bSendHandle = false;
		}
		
		 int UpdateTransmitState_Impl()
		{
			// ALWAYS transmit to all clients.
			return SetTransmitState( FL_EDICT_ALWAYS );
		}

		 void SetTransmit_Impl( CCheckTransmitInfo *pInfo, bool bAlways )
		{
			if ( (*pInfo->m_pTransmitEdict)[ entindex() ] )
				return;

			BaseClass::SetTransmit_Impl( pInfo, bAlways );
			
			// Force the thing we're pointing at to be sent too?
			if ( m_bSendHandle )
				m_Handle->SetTransmit( pInfo, bAlways );
		}

		[[= ks::reflect::Net{} ]] ks::net::handle< CBaseEntity > m_Handle{ this };
		[[= ks::reflect::Net{ .bits = -1 } ]] ks::net::var< bool > m_bSendHandle{ this };
	};

	class CHandleDummy : public CBaseEntity
	{
	[[no_unique_address]] ks::kind_stamp< CHandleDummy > m_kindStamp{ this };
public:
	~CHandleDummy();
private:
		DECLARE_CLASS( CHandleDummy, CBaseEntity );
	public:
	};

class CTest_ProxyToggle_Networkable : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CTest_ProxyToggle_Networkable > m_kindStamp{ this };
	[[= ks::reflect::NetTable{ .name = "DT_ProxyToggle_ProxiedData", .base = false } ]]
	[[= ks::reflect::NetTable{ .name = "DT_ProxyToggle" } ]]
	[[= ks::reflect::SubTable<"blah", &DT_ProxyToggle_ProxiedData::g_SendTable, SendProxy_TestProxyToggle, true>{} ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTest_ProxyToggle_Networkable, CBaseEntity );
	DECLARE_SERVERCLASS();

			CTest_ProxyToggle_Networkable()
			{
				m_WithProxy = 1241;
				g_pTestObj = this;
			}

			~CTest_ProxyToggle_Networkable()
			{
				g_pTestObj = nullptr;
			}

	int UpdateTransmitState_Impl()
	{
		return SetTransmitState( FL_EDICT_ALWAYS );
	}

	[[= ks::reflect::Net{ .bits = -1, .table = "DT_ProxyToggle_ProxiedData" } ]] ks::net::var< int > m_WithProxy{ this };
};

class CTestTraceline : public CPointEntity
{
	[[no_unique_address]] ks::kind_stamp< CTestTraceline > m_kindStamp{ this };
public:
	~CTestTraceline();
private:
	[[= ks::reflect::NetTable{ .name = "DT_TestTraceline", .base = false } ]]
	[[= ks::reflect::From<"m_clrRender", ks::reflect::Net{ .bits = 32, .flags = SPROP_UNSIGNED }, SendProxy_Color32ToInt32>{} ]]
	[[= ks::reflect::From<"m_vecOrigin", ks::reflect::Net{ .bits = 19, .low = MIN_COORD_INTEGER, .high = MAX_COORD_INTEGER, .enc = ks::reflect::WireEnc::Vector }>{} ]]
	[[= ks::reflect::From<"m_angRotation", ks::reflect::Net{ .bits = 19, .low = MIN_COORD_INTEGER, .high = MAX_COORD_INTEGER, .enc = ks::reflect::WireEnc::Float, .index = 0 }>{} ]]
	[[= ks::reflect::From<"m_angRotation", ks::reflect::Net{ .bits = 19, .low = MIN_COORD_INTEGER, .high = MAX_COORD_INTEGER, .enc = ks::reflect::WireEnc::Float, .index = 1 }>{} ]]
	[[= ks::reflect::From<"m_angRotation", ks::reflect::Net{ .bits = 19, .low = MIN_COORD_INTEGER, .high = MAX_COORD_INTEGER, .enc = ks::reflect::WireEnc::Float, .index = 2 }>{} ]]
	[[= ks::reflect::From<"m_hMoveParent", ks::reflect::Net{ .wire = "moveparent" }>{} ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTestTraceline, CPointEntity );

	void	Spawn_Impl( void );
	int  	UpdateTransmitState_Impl();

	DECLARE_SERVERCLASS();

private:
	void	Spin( void );
};

class CTemplatesHook : public CAutoGameSystem
{
public:
	~CTemplatesHook();
private:
public:
	CTemplatesHook( char const *name );

	void LevelShutdownPostEntity_Impl( void )
	{
		Templates_RemoveAll();
	}
};
