// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2006 Valve Corporation

module;
#include "edict.h"
#include "engine/IClientLeafSystem.h"
#include "iclientrenderable.h"
#include "model_types.h"
#include "particles/particles.h"
#include "view_shared.h"
#include "cdll_client_int.h"
#include "datacache/iresourceaccesscontrol.h"
#include "declare_class.h"
#include "materialsystem/imaterial.h"
#include "materialsystem/imaterialvar.h"
#include "cmodel.h"
#include "collisionutils.h"
#include "tier3/mdlutils.h"
#include "vphysics_interface.h"
#include "client_class.h"
#include "const.h"
#include "reflect_recvtable.h"
module ks.client:particlemgr_ents;

import std;
import std.compat;
import ks.core.basetypes;
import ks.core.dbg;
import ks.core.memalloc;
import ks.core.numeric;
import ks.core.platform;
import ks.core.scratcharena;
import ks.core.types;
import ks.core.vprof;
import ks.math.aabb;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.vector;
import ks.math.vector2d;
import ks.math.vmatrix;
import ks.platform;
import ks.simd;
import ks.tier1.convar;
import ks.tier1.iconvar;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import ks.tier1.map_ops;
import ks.tier1.reflect_wirevar;
import ks.tier1.registry;
import ks.tier1.small_vector;
import ks.tier1.vector_ops;
import ks.vstdlib.jobthread;
import ks.game.shareddefs;
import ks.game.mapentities_shared;
import ks.tier1.intrusive_list;
import ks.tier1.intrusive_ptr;
import ks.game.entity_cast;
import ks.game.gamemovement;
import ks.math.vector4d;
import ks.tier1.exprevaluator;
import ks.tier1.tracked_ref;
import ks.math.vplane;
import ks.core.color;
import ks.core.tslist;
import ks.math.fltx4;
import ks.math.ssemath;
import ks.math.transform;
import ks.tier1.strtools;
import :achievements_and_stats_interface;
import :entity_kinds;
import :game_system;
import :precache;

// The classes of particlemgr.cpp that a closed set lists (a partition, so the set can see them).

class CEZParticleInit : public CAutoGameSystem
{
public:
	CEZParticleInit();

	template< class T >
	ks::intrusive_ptr<T> InitSingleton( ks::intrusive_ptr<T> pEmitter )
	{
		if ( !pEmitter )
		{
			Error( "InitSingleton: pEmitter is NULL" );
		}
	
		pEmitter->GetBinding().SetDrawThruLeafSystem( false );				// Draw in DrawSingletons instead.
		pEmitter->SetSortOrigin( Vector( 0, 0, 0 ) );

		// Since we draw manually in DrawSingletons, we don't care about
		// the bbox, so don't waste cycles inserting it into the leaf system
		// when it's not going to draw through that anyway.
		// (TODO: SetDrawThruLeafSystem(false) should trigger this automatically
		// in CParticleMgr).
		pEmitter->GetBinding().SetBBox( Vector( 0, 0, 0 ), Vector( 0, 0, 0 ) );
		return pEmitter;
	}

	void LevelInitPreEntity_Impl();

	void LevelShutdownPreEntity_Impl();
};
