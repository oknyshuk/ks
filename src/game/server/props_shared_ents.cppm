// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

module;
#include <bone_setup.h>
#include <vcollide_parse.h>
#include "declare_class.h"
#include "eiface.h"
#include "networkvar.h"
#include "reflect.h"
#include "responserules/response_types.h"
#include "baseentity.h"
#include "reflect_datamap.h"
#include "util.h"
#include "const.h"
#include "string_t.h"
#include "vphysics_interface.h"
#include "props_shared.h"
module ks.server:props_shared_ents;

import std;
import ks.tier1.closed_set;
import ks.core.basetypes;
import ks.core.dbg;
import ks.core.platform;
import ks.core.random;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.vector;
import ks.math.vmatrix;
import ks.platform;
import ks.tier1.convar;
import ks.tier1.iconvar;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import ks.tier1.keyvalues;
import ks.tier1.reflect_wirevar;
import ks.tier1.registry;
import ks.tier1.strtools;
import ks.vstdlib.ikeyvaluessystem;
import ks.game.shareddefs;
import ks.game.gamemovement;
import ks.game.mapentities_shared;
import :animating;
import :breakable;
import :brush;
import :combat_character;
import :core_types;
import :cstrike15.bot.bot;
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

// The entity classes of props_shared.cpp (their members are defined there), visible to :entity_kinds.

class CGameGibManager : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CGameGibManager > m_kindStamp{ this };
	DECLARE_CLASS( CGameGibManager, CBaseEntity );
	DECLARE_DATADESC();

public:

	CGameGibManager();
	~CGameGibManager();

	void Activate_Impl( void );
	void AddGibToLRU( CBaseAnimating *pEntity );

	inline bool AllowedToSpawnGib( void );
	CGameGibManager		*m_pNext;

private:

	void UpdateMaxPieces();

	[[= ks::reflect::Input{ .name = "SetMaxPieces", .type = FIELD_INTEGER } ]] void InputSetMaxPieces( inputdata_t &inputdata );
	[[= ks::reflect::Input{ .name = "SetMaxPiecesDX8", .type = FIELD_INTEGER } ]] void InputSetMaxPiecesDX8( inputdata_t &inputdata );

	typedef CHandle<CBaseAnimating> CGibHandle;
	std::deque< CGibHandle > m_LRU; 

	[[= ks::reflect::Key{ .name = "allownewgibs" } ]] bool		m_bAllowNewGibs;

	int			m_iCurrentMaxPieces;
	[[= ks::reflect::Key{ .name = "maxpieces" } ]] int			m_iMaxPieces;
	int			m_iLastFrame;
};
