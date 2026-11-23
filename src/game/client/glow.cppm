// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) Valve Corporation
// Copyright (c) 1996-2005 Valve Corporation

module;
#include <igameevents.h>
#include "edict.h"
#include "iclientrenderable.h"
#include "materialsystem/imaterialvar.h"
#include "model_types.h"
#include "shaderapi/ishaderapi.h"
#include "tier2/renderutils.h"
#include "view_shared.h"
#include "materialsystem/imesh.h"
#include "tier2/resourceprecacher.h"
#include "vphysics_interface.h"
#include "worldsize.h"
#include "declare_class.h"
#include "engine/ivmodelinfo.h"
#include "simple_physics.h"
#include "tier2/beamsegdraw.h"
#include "cdll_int.h"
#include "game/client/viewport_panel_names.h"
#include "igameevents.h"
#include "localize/ilocalize.h"
#include "matchmaking/imatchframework.h"
#include "hud_element_helper.h"
#include "shareddefs.h"
#include "netmessages.h"
module ks.client:glow;

import std;
import ks.tier1.closed_set;
import std.compat;
import ks.core.basetypes;
import ks.core.types;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.vector;
import ks.platform;
import ks.tier1.convar;
import ks.tier1.iconvar;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import ks.tier1.reflect_wirevar;
import ks.tier1.registry;
import ks.tier1.vector_ops;
import ks.game.gamemovement;
import ks.game.mapentities_shared;
import ks.game.shareddefs;
import ks.core.color;
import ks.tier1.bitbuf;
import ks.tier1.intrusive_list;
import ks.tier1.intrusive_ptr;
import ks.tier1.keyvalues;
import ks.tier1.map_ops;
import ks.tier1.tracked_ref;
import ks.core.vprof;
import ks.game.sun_shared;
import ks.math.vector2d;
import ks.core.random;
import ks.math.ssemath;
import ks.math.vmatrix;
import ks.core.time;
import ks.tier1.icvar;
import ks.core.dbg;
import ks.game.in_buttons;
import ks.tier1.cvar;
import ks.tier1.exprevaluator;
import ks.tier1.fmtstr;
import ks.tier1.playerid;
import ks.tier1.strtools;
import ks.core.memalloc;
import ks.core.threadtools;
import ks.math.pfns;
import :achievements_and_stats_interface;
import :cstrike15.cs_player_shared;
import :econ.econ_item_schema_minimal;
import :entity_core;
import :env_lighting;
import :game_controls.baseviewport;
import :game_system;
import :precache;
import :triggers;

// The entity classes of glow.cpp (a partition, so the closed set of entity kinds can see them).

class CHairball : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CHairball > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs (assert_definition, import_export_decl) declaring the
	// implicit special members of a module class lazily, e.g. under members_of() in the reflection emitters.
	~CHairball() noexcept;
private:
	DECLARE_CLASS( CHairball, CBaseEntity );
private:

	class CHairballDelegate : public CSimplePhysics::IHelper
	{
	public:
		CHairballDelegate() : CSimplePhysics::IHelper( this ), m_pParent( nullptr ) {}
		void	GetNodeForces( CSimplePhysics::CNode *pNodes, int iNode, Vector *pAccel );
		void	ApplyConstraints( CSimplePhysics::CNode *pNodes, int nNodes );
	
		CHairball		*m_pParent;
	};

public:
	
						CHairball();

	void				Init();

// IClientThinkable.
public:
	
	void		ClientThink_Impl();

// IClientRenderable.
public:

	int			DrawModel_Impl( int flags, const RenderableInstance_t &instance );
	RenderableTranslucencyType_t ComputeTranslucencyType_Impl();

public:

	float								m_flSphereRadius;

	int									m_nHairs;
	int									m_nNodesPerHair;
	float								m_flSpringDist;				// = hair length / (m_nNodesPerHair-1)

	std::vector< CSimplePhysics::CNode >	m_Nodes;					// This is m_nHairs * m_nNodesPerHair large.
	std::vector< Vector >					m_HairPositions;			// Untransformed base hair positions, distributed on the sphere.
	std::vector< Vector >					m_TransformedHairPositions;	// Transformed base hair positions, distributed on the sphere.

	CHairballDelegate					m_Delegate;
	CSimplePhysics						m_Physics;

	IMaterial							*m_pMaterial;

	// Super sophisticated AI.
	float m_flSitStillTime;
	Vector m_vMoveDir;

	float	m_flSpinDuration;
	float	m_flCurSpinTime;
	float	m_flSpinRateX, m_flSpinRateY;
	
	bool	m_bFirstThink;
};

class CGlowOverlaySystem : public CAutoGameSystem
{
public:
	CGlowOverlaySystem();
	// Level init, shutdown
	void LevelInitPreEntity_Impl() {}

	void LevelShutdownPostEntity_Impl()
	{
		// each overlay's destructor unlinks itself
		while ( !m_GlowOverlays.empty() )
		{
			m_GlowOverlays.front()->DeleteThis();
		}
	}

	std::list<CGlowOverlay*>::iterator AddToOverlayList( CGlowOverlay *pGlow )
	{
		return m_GlowOverlays.insert( m_GlowOverlays.end(), pGlow );
	}
	void RemoveFromOverlayList( std::list<CGlowOverlay*>::iterator it )
	{
		m_GlowOverlays.erase( it );
	}
	std::list<CGlowOverlay*> m_GlowOverlays;
};
