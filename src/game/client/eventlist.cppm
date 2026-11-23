// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

module;
#include "stringregistry.h"
#include "eventlist.h"
#include "client_class.h"
#include "const.h"
#include "ispatialpartition.h"
#include "tier2/resourceprecacher.h"
#include "reflect_recvtable.h"
#include "declare_class.h"
#include "reflect_annotations.h"
#include "fire_smoke.h"
#include "edict.h"
#include "engine/IEngineTrace.h"
#include "iclientrenderable.h"
#include "materialsystem/itexture.h"
#include "vphysics_interface.h"
#include "cdll_client_int.h"
#include "materialsystem/MaterialSystemUtil.h"
module ks.client:eventlist;

import std;
import ks.tier1.closed_set;
import std.compat;
import ks.core.dbg;
import ks.core.threadtools;
import ks.platform;
import ks.core.basetypes;
import ks.tier1.reflect_wirevar;
import ks.game.gamemovement;
import ks.game.sun_shared;
import ks.math.compressed_vector;
import ks.math.vector;
import ks.math.vplane;
import ks.tier1.tracked_ref;
import ks.core.random;
import ks.core.types;
import ks.tier1.convar;
import ks.tier1.iconvar;
import ks.tier1.createinterface;
import ks.tier1.registry;
import ks.core.vprof;
import ks.math.mathlib;
import ks.math.ssemath;
import ks.tier1.interfaces;
import ks.tier1.strtools;
import ks.game.shareddefs;
import ks.game.mapentities_shared;
import :achievements_and_stats_interface;
import :entity_core;
import :entity_list;
import :precache;

// The entity classes of eventlist.cpp (a partition, so the closed set of entity kinds can see them).

void RecvProxy_FishOriginX( const CRecvProxyData *pData, void *pStruct, void *pOut );
void RecvProxy_FishOriginY( const CRecvProxyData *pData, void *pStruct, void *pOut );

class CFish : public CBaseAnimating
{
	[[no_unique_address]] ks::kind_stamp< CFish > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs (assert_definition, import_export_decl) declaring the
	// implicit special members of a module class lazily, e.g. under members_of() in the reflection emitters.
	CFish();
	~CFish() noexcept;
	CFish( const CFish & ) = delete;
	CFish &operator=( const CFish & ) = delete;
private:
	[[= ks::reflect::NetTable{ .name = "DT_CFish", .base = false } ]]
	[[= ks::reflect::From<"m_actualPos.x", ks::reflect::Net{ .wire = "m_x" }, RecvProxy_FishOriginX>{} ]]
	[[= ks::reflect::From<"m_actualPos.y", ks::reflect::Net{ .wire = "m_y" }, RecvProxy_FishOriginY>{} ]]
	[[= ks::reflect::From<"m_actualPos.z", ks::reflect::Net{ .wire = "m_z" }>{} ]]
	[[= ks::reflect::From<"m_actualAngles.y", ks::reflect::Net{ .wire = "m_angle" }>{} ]]
	[[= ks::reflect::From<"m_nModelIndex", ks::reflect::Net{}>{} ]]
	[[= ks::reflect::From<"m_lifeState", ks::reflect::Net{}>{} ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CFish, CBaseAnimating );
	DECLARE_CLIENTCLASS();

	void Spawn_Impl( void );
	void ClientThink_Impl();

	void OnDataChanged_Impl( DataUpdateType_t type );

private:
	friend void RecvProxy_FishOriginX( const CRecvProxyData *pData, void *pStruct, void *pOut );
	friend void RecvProxy_FishOriginY( const CRecvProxyData *pData, void *pStruct, void *pOut );

	Vector m_pos;						///< local position
	Vector m_vel;						///< local velocity
	QAngle m_angles;					///< local angles

	int m_localLifeState;				///< our version of m_lifeState

	float m_deathDepth;					///< water depth when we died
	float m_deathAngle;					///< angle to float at when dead
	float m_buoyancy;					///< so each fish floats at a different rate when dead

	CountdownTimer m_wiggleTimer;		///< for simulating swimming motions
	float m_wigglePhase;				///< where in the wiggle sinusoid we are
	float m_wiggleRate;					///< the speed of our wiggling

	Vector m_actualPos;					///< position from server
	QAngle m_actualAngles;				///< angles from server

	[[= ks::reflect::Net{} ]] Vector m_poolOrigin;
	[[= ks::reflect::Net{} ]] float m_waterLevel;					///< Z coordinate of water surface

	bool m_gotUpdate;					///< true after we have received a network update

	enum { MAX_ERROR_HISTORY = 20 };
	float m_errorHistory[ MAX_ERROR_HISTORY ];	///< error history samples
	int m_errorHistoryIndex;
	int m_errorHistoryCount;
	float m_averageError;
};
