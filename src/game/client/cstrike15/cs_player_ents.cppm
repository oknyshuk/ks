// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

module;
#include <engine/IEngineSound.h>
#include "bone_setup.h"
#include "cdll_int.h"
#include "client_class.h"
#include "dlight.h"
#include "edict.h"
#include "engine/IEngineTrace.h"
#include "igameevents.h"
#include "inputsystem/iinputsystem.h"
#include "interpolatortypes.h"
#include "localize/ilocalize.h"
#include "materialsystem/itexture.h"
#include "networkvar.h"
#include "platforminputdevice.h"
#include "reflect_annotations.h"
#include "usermessages_schema.h"
#include "vphysics_interface.h"
#include "worldsize.h"
#include "../baseplayer.h"
#include "../user_message_register.h"
#include "../cdll_client_int.h"
#include "../reflect_predmap.h"
#include "../reflect_recvtable.h"
#include "../shareddefs.h"
#include "engine/ivmodelinfo.h"
#include "materialsystem/MaterialSystemUtil.h"
#include "../predictable_entity.h"
module ks.client:cstrike15.cs_player_ents;

import std;
import ks.tier1.closed_set;
import std.compat;
import ks.core.basetypes;
import ks.core.dbg;
import ks.core.random;
import ks.core.threadtools;
import ks.core.types;
import ks.core.vprof;
import ks.core.wchartypes;
import ks.game.beam_flags;
import ks.game.cstrike15.cs_player_rank_shared;
import ks.game.iplayeranimstate;
import ks.game.tempentity;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.ssemath;
import ks.math.transform;
import ks.math.vector;
import ks.math.vector2d;
import ks.math.vmatrix;
import ks.math.vplane;
import ks.platform;
import ks.tier1.convar;
import ks.tier1.exprevaluator;
import ks.tier1.iconvar;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import ks.tier1.interpolatedvar;
import ks.tier1.keyvalues;
import ks.tier1.reflect_wirevar;
import ks.tier1.registry;
import ks.tier1.strtools;
import ks.tier1.vector_ops;
import ks.game.ai_activity;
import ks.game.shareddefs;
import ks.game.gamemovement;
import ks.game.mapentities_shared;
import ks.tier1.tracked_ref;
import :achievements_and_stats_interface;
import :animating;
import :cs_player_state;
import :cstrike15.cs_player_shared;
import :cstrike15.cs_team;
import :cstrike15.gameui.bonusmapsdatabase;
import :cstrike15.player;
import :econ.econ_item_schema_minimal;
import :effects;
import :entity;
import :entity_core;
import :gamevars_shared;
import :precache;
import :props;
import :triggers;

// The entity classes of cs_player.cpp (a partition, so the closed set of entity kinds can see them).

extern bool SetImmediateEntityRemovesAllowed( bool bAllowed );

class CPlayerAddonModel : public CBreakableProp
{
	[[no_unique_address]] ks::kind_stamp< CPlayerAddonModel > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs (assert_definition, import_export_decl) declaring the
	// implicit special members of a module class lazily, e.g. under members_of() in the reflection emitters.
	CPlayerAddonModel();
	~CPlayerAddonModel() noexcept;
private:
public:
	const Vector& GetAbsOrigin_Impl( void ) const
	{
		// if the player carrying this addon is in lod state (meaning outside the camera frustum)
		// we don't need to set up all the player's attachment bones just to find out where exactly
		// the addon model wants to render. Just return the player's origin.

		CBaseEntity *pMoveParent = GetMoveParent();

		if ( pMoveParent && pMoveParent->IsPlayer() )
		{
			CCSPlayer *pCSPlayer = static_cast<CCSPlayer *>( pMoveParent );

			if ( pCSPlayer && ( pCSPlayer->IsAnimLODflagSet(ANIMLODFLAG_OUTSIDEVIEWFRUSTUM) || pCSPlayer->IsDormant() || !pCSPlayer->IsVisible() ) )
				return pCSPlayer->GetAbsOrigin();

		}

		return BaseClass::GetAbsOrigin_Impl();
	}

	bool ShouldDraw_Impl()
	{
		CBaseEntity *pMoveParent = GetMoveParent();
		if ( pMoveParent && pMoveParent->IsPlayer() )
		{
			CCSPlayer *pCSPlayer = static_cast<CCSPlayer *>( pMoveParent );
			if ( pCSPlayer && ( pCSPlayer->IsAnimLODflagSet(ANIMLODFLAG_OUTSIDEVIEWFRUSTUM) || pCSPlayer->IsDormant() || !pCSPlayer->IsVisible() ) )
				return false;
		}

		return BaseClass::ShouldDraw_Impl();
	}

	bool IsFollowingEntity_Impl()
	{
		// addon models are ALWAYS following players
		return true;
	}

};

class CPlayerFootContactShadow : public CBreakableProp
{
	[[no_unique_address]] ks::kind_stamp< CPlayerFootContactShadow > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs (assert_definition, import_export_decl) declaring the
	// implicit special members of a module class lazily, e.g. under members_of() in the reflection emitters.
	CPlayerFootContactShadow();
	~CPlayerFootContactShadow() noexcept;
private:
public:

	EHANDLE m_hParentPlayer;

	float *	GetRenderClipPlane( void )
	{
		CCSPlayer *pParentPlayer = ToCSPlayer( m_hParentPlayer.Get() );
		if ( pParentPlayer )
			return pParentPlayer->GetRenderClipPlane();

		return nullptr;
	}

	bool ShouldDraw_Impl()
	{

		SetAllowFastPath( false );

		if ( !m_hParentPlayer.IsValid() )
		{
			return true;
		}

		if ( GetAbsOrigin().LengthSqr() < 1 )
			return false;

		CCSPlayer *pParentPlayer = ToCSPlayer( m_hParentPlayer.Get() );
		if ( pParentPlayer )
		{
			if ( pParentPlayer->IsDormant() )
				return false;

			if ( pParentPlayer->m_hContactShadowLeft.Get() == this || pParentPlayer->m_hContactShadowRight.Get() == this )
			{
				return BaseClass::ShouldDraw_Impl() && pParentPlayer->ShouldDraw();
			}
		}

		bool bTemp = SetImmediateEntityRemovesAllowed( false );
		UTIL_Remove( this );
		SetImmediateEntityRemovesAllowed( bTemp );

		return false;
	}

};

class CTEPlayerAnimEvent : public CBaseTempEntity
{
public:
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	CTEPlayerAnimEvent();
	~CTEPlayerAnimEvent() noexcept;
private:
	[[= ks::reflect::NetTable{ .name = "DT_TEPlayerAnimEvent", .base = false } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CTEPlayerAnimEvent, CBaseTempEntity );
	DECLARE_CLIENTCLASS();

	void PostDataUpdate_Impl( DataUpdateType_t updateType )
	{
		// Create the effect.
		CCSPlayer *pPlayer = ToCSPlayer( m_hPlayer.Get() );
		if ( pPlayer && !pPlayer->IsDormant() )
		{
			pPlayer->DoAnimationEvent( (PlayerAnimEvent_t )m_iEvent.Get(), m_nData );
		}
	}

public:
	[[= ks::reflect::Net{} ]] ks::net::handle< CBasePlayer > m_hPlayer{ this };
	[[= ks::reflect::Net{} ]] ks::net::var< int > m_iEvent{ this };
	[[= ks::reflect::Net{} ]] ks::net::var< int > m_nData{ this };
};
