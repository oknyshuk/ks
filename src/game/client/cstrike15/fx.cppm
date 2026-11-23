// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2009 Valve Corporation

module;
#include "tier2/resourceprecacher.h"
#include "../te_effect_dispatch.h"
#include "edict.h"
#include "iclientrenderable.h"
#include "vphysics_interface.h"
#include "const.h"
#include "irecipientfilter.h"
#include "soundflags.h"
#include "client_class.h"
#include "../predictable_entity.h"
#include "../reflect_predmap.h"
#include "../reflect_recvtable.h"
#include "engine/IEngineSound.h"
#include "rope_shared.h"
#include "networkvar.h"
#include "reflect_annotations.h"
#include "igameevents.h"
#include "iclientnetworkable.h"
#include "materialsystem/imesh.h"
#include "declare_class.h"
module ks.client:cstrike15.fx;

import std;
import std.compat;
import ks.core.basetypes;
import ks.core.types;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.vector;
import ks.platform;
import ks.tier1.convar;
import ks.tier1.cvar;
import ks.tier1.exprevaluator;
import ks.tier1.iconvar;
import ks.tier1.icvar;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import ks.tier1.intrusive_ptr;
import ks.tier1.reflect_wirevar;
import ks.tier1.registry;
import ks.game.entity_cast;
import ks.game.shareddefs;
import ks.game.gamemovement;
import ks.core.color;
import ks.core.random;
import ks.game.mapentities_shared;
import ks.core.dbg;
import ks.core.platform;
import ks.game.iplayeranimstate;
import ks.game.rumble_shared;
import ks.tier1.strtools;
import ks.game.ai_activity;
import ks.tier1.vector_ops;
import ks.math.ssemath;
import :achievements_and_stats_interface;
import :core_types;
import :cstrike15.Effects.clientinferno;
import :cstrike15.cs_player_shared;
import :econ.econ_item_schema_minimal;
import :effects;
import :entity_kinds;
import :game_system;
import :precache;
import :shared_defs;
import :weapon_info;

// The classes of fx.cpp that a closed set lists (a partition, so the set can see them).

class CTERadioIcon : public CBaseTempEntity
{
	[[= ks::reflect::NetTable{ .name = "DT_TERadioIcon" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTERadioIcon, CBaseTempEntity );
	DECLARE_CLIENTCLASS();

					CTERadioIcon( void );
	~CTERadioIcon() noexcept;

	void	PostDataUpdate_Impl( DataUpdateType_t updateType );

public:
	[[= ks::reflect::Net{} ]] int m_iAttachToClient;
};

class CTEFireBullets : public CBaseTempEntity
{
	[[= ks::reflect::NetTable{ .name = "DT_TEFireBullets", .base = false } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTEFireBullets, CBaseTempEntity );
	DECLARE_CLIENTCLASS();

	CTEFireBullets();

	void	PostDataUpdate_Impl( DataUpdateType_t updateType );

public:
	[[= ks::reflect::Net{} ]] int				m_iPlayer;
	[[= ks::reflect::Net{} ]] uint16			m_nItemDefIndex;
	[[= ks::reflect::Net{} ]] Vector			m_vecOrigin;
	[[= ks::reflect::Net{ .index = 1 } ]] [[= ks::reflect::Net{ .index = 0 } ]] QAngle			m_vecAngles;
	[[= ks::reflect::Net{} ]] CSWeaponID		m_iWeaponID;
	[[= ks::reflect::Net{} ]] int				m_iMode;
	[[= ks::reflect::Net{} ]] int				m_iSeed;
	[[= ks::reflect::Net{} ]] float			m_fInaccuracy;
	[[= ks::reflect::Net{} ]] float			m_flRecoilIndex;
	[[= ks::reflect::Net{} ]] float			m_fSpread;
	[[= ks::reflect::Net{} ]] WeaponSound_t	m_iSoundType;
};

class CTEPlantBomb : public CBaseTempEntity
{
	[[= ks::reflect::NetTable{ .name = "DT_TEPlantBomb", .base = false } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTEPlantBomb, CBaseTempEntity );
	DECLARE_CLIENTCLASS();

	void	PostDataUpdate_Impl( DataUpdateType_t updateType );

public:
	[[= ks::reflect::Net{} ]] int		m_iPlayer;
	[[= ks::reflect::Net{} ]] Vector	m_vecOrigin;
	[[= ks::reflect::Net{} ]] PlantBombOption_t	m_option;
};

struct HolidayLightData_t
{
	Vector vOrigin;
	int nID;
	int nSubID;
	float fScale;
};

class CHolidayLightManager : public CAutoGameSystemPerFrame
{
public:
	explicit CHolidayLightManager( char const *name );

	// Methods of IGameSystem
	void Update_Impl( float frametime );

	void LevelInitPostEntity_Impl( void );
	void LevelShutdownPreEntity_Impl();

	void AddHolidayLight( const CEffectData &data );

private:

	std::vector< HolidayLightData_t > m_PendingLightData;
};
