// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2013 Valve Corporation

module;
#include <stddef.h>
#include "bone_accessor.h"
#include "bone_setup.h"
#include "client_class.h"
#include "edict.h"
#include "networkvar.h"
#include "reflect.h"
#include "vphysics/constraints.h"
#include "reflect_datamap.h"
#include "reflect_recvtable.h"
#include "declare_class.h"
#include "reflect_annotations.h"
#include "engine/ivmodelinfo.h"
#include "iclientnetworkable.h"
#include "vcollide_parse.h"
#include "vphysics/collision_set.h"
#include "cdll_client_int.h"
#include "basehandle.h"
#include "dt_recv.h"
#include "irendertorthelperobject.h"
#include "istudiorender.h"
#include "renderparm.h"
#include "materialsystem/MaterialSystemUtil.h"
#include "collisionutils.h"
#include "engine/IEngineTrace.h"
#include "materialsystem/imesh.h"
#include "rope_shared.h"
#include "simple_physics.h"
#include "tier2/resourceprecacher.h"
#include "videocfg/videocfg.h"
#include "vphysics_interface.h"
#include "te_effect_dispatch.h"
#include "choreoactor.h"
#include "choreoscene.h"
#include "networkstringtabledefs.h"
#include "soundflags.h"
#include "studio.h"
module ks.client:ragdoll;

import std;
import ks.tier1.closed_set;
import std.compat;
import ks.core.basetypes;
import ks.core.dbg;
import ks.core.vprof;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.ssemath;
import ks.math.transform;
import ks.math.vector;
import ks.math.vmatrix;
import ks.platform;
import ks.tier1.convar;
import ks.tier1.iconvar;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import ks.tier1.interpolatedvar;
import ks.tier1.reflect_wirevar;
import ks.tier1.registry;
import ks.tier1.vector_ops;
import ks.game.shareddefs;
import ks.game.mapentities_shared;
import ks.core.numeric;
import ks.core.platform;
import ks.core.wchartypes;
import ks.tier1.strtools;
import ks.game.gamemovement;
import ks.core.random;
import ks.core.tslist;
import ks.core.types;
import ks.game.rope_helpers;
import ks.math.vector4d;
import ks.tier1.bitbuf;
import ks.tier1.keyvalues;
import ks.vstdlib.callqueue;
import ks.vstdlib.jobthread;
import ks.game.rumble_shared;
import ks.math.vector2d;
import ks.tier1.exprevaluator;
import ks.core.threadtools;
import ks.tier1.byte_reader;
import ks.tier1.kvpacker;
import ks.tier1.timeutils;
import ks.tier1.uniqueid;
import :achievements_and_stats_interface;
import :core_types;
import :entity_core;
import :entitydatainstantiator;
import :precache;

// The entity classes of ragdoll.cpp (a partition, so the closed set of entity kinds can see them).

inline int GetHighestBit( int flags )
{
	for ( int i = 31; i >= 0; --i )
	{
		if ( flags & (1<<i) )
			return (1<<i);
	}

	return 0;
}
inline constexpr auto ATTACH_INTERP_TIME = 0.2;

class CRagdollManager : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CRagdollManager > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs (assert_definition, import_export_decl) declaring the
	// implicit special members of a module class lazily, e.g. under members_of() in the reflection emitters.
	~CRagdollManager() noexcept;
private:
	[[= ks::reflect::NetTable{ .name = "DT_RagdollManager", .base = false } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CRagdollManager, CBaseEntity );
	DECLARE_CLIENTCLASS();

	CRagdollManager();

// CBaseEntity overrides.
public:

	void	OnDataChanged_Impl( DataUpdateType_t updateType );

public:

	[[= ks::reflect::Net{} ]] int		m_iCurrentMaxRagdollCount;
};

class CServerRagdoll : public CBaseAnimating
{
	[[no_unique_address]] ks::kind_stamp< CServerRagdoll > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs reading an implicit special member of a class with
	// { this } member initializers lazily from the module (assert_definition).
	~CServerRagdoll() noexcept;
private:
	[[= ks::reflect::NetTable{ .name = "DT_Ragdoll" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CServerRagdoll, CBaseAnimating );
	DECLARE_CLIENTCLASS();

	CServerRagdoll( void );

	// Inherited from IClientUnknown
public:
	IClientModelRenderable*	GetClientModelRenderable_Impl();

	void PostDataUpdate_Impl( DataUpdateType_t updateType );

	int InternalDrawModel_Impl( int flags, const RenderableInstance_t &instance );
	CStudioHdr *OnNewModel_Impl( void );
	void	SetupWeights_Impl( const matrix3x4_t *pBoneToWorld, int nFlexWeightCount, float *pFlexWeights, float *pFlexDelayedWeights );

	void GetRenderBounds_Impl( Vector& theMins, Vector& theMaxs );
	bool Simulate_Impl( void );
	void AccumulateLayers_Impl( IBoneSetup &boneSetup, BoneVector pos[], BoneQuaternion q[], float currentTime );
	void BuildTransformations_Impl( CStudioHdr *pStudioHdr, BoneVector *pos, BoneQuaternion q[], const matrix3x4_t &cameraTransform, int boneMask, CBoneBitList &boneComputed );
	IPhysicsObject *GetElement( int elementNum );
	void UpdateOnRemove_Impl();
	float LastBoneChangedTime_Impl();

	// Incoming from network
	[[= ks::reflect::Net{ .varlen = true } ]] Vector		m_ragPos[RAGDOLL_MAX_ELEMENTS];
	[[= ks::reflect::Net{ .varlen = true } ]] QAngle		m_ragAngles[RAGDOLL_MAX_ELEMENTS];

	CInterpolatedVarArray< Vector, RAGDOLL_MAX_ELEMENTS >	m_iv_ragPos;
	CInterpolatedVarArray< QAngle, RAGDOLL_MAX_ELEMENTS >	m_iv_ragAngles;

	int			m_elementCount;
	int			m_boneIndex[RAGDOLL_MAX_ELEMENTS];

private:
	CServerRagdoll( const CServerRagdoll &src );

	typedef CHandle<CBaseAnimating> CBaseAnimatingHandle;
	[[= ks::reflect::Net{} ]] ks::net::var< CBaseAnimatingHandle > m_hUnragdoll{ this };
	[[= ks::reflect::Net{} ]] ks::net::var< float > m_flBlendWeight{ this };
	float m_flBlendWeightCurrent;
	[[= ks::reflect::Net{} ]] ks::net::var< int > m_nOverlaySequence{ this };
	float m_flLastBoneChangeTime;
};

class CServerRagdollAttached : public CServerRagdoll
{
	[[no_unique_address]] ks::kind_stamp< CServerRagdollAttached > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs (assert_definition, import_export_decl) declaring the
	// implicit special members of a module class lazily, e.g. under members_of() in the reflection emitters.
	~CServerRagdollAttached() noexcept;
private:
	[[= ks::reflect::NetTable{ .name = "DT_Ragdoll_Attached" } ]]
	static constexpr bool ks_class = true;

	DECLARE_CLASS( CServerRagdollAttached, CServerRagdoll );
public:
	CServerRagdollAttached( void ) 
	{
		m_bHasParent = false;
		m_vecOffset.Init();
	}
	DECLARE_CLIENTCLASS();
	bool SetupBones_Impl( matrix3x4a_t *pBoneToWorldOut, int nMaxBones, int boneMask, float currentTime )
	{
		if ( GetMoveParent() )
		{
			// HACKHACK: Force the attached bone to be set up
			int index = m_boneIndex[m_ragdollAttachedObjectIndex];
			int boneFlags = GetModelPtr()->boneFlags(index);
			if ( !(boneFlags & boneMask) )
			{
				// BUGBUG: The attached bone is required and this call is going to skip it, so force it
				// HACKHACK: Assume the highest bit numbered bone flag is the minimum bone set
				boneMask |= GetHighestBit( boneFlags );
			}
		}
		return BaseClass::SetupBones_Impl( pBoneToWorldOut, nMaxBones, boneMask, currentTime );
	}

	void BuildTransformations_Impl( CStudioHdr *hdr, BoneVector *pos, BoneQuaternion q[], const matrix3x4_t& cameraTransform, int boneMask, CBoneBitList &boneComputed )
	{
		CVProfScope _( "CServerRagdollAttached::SetupBones", 0, VPROF_BUDGETGROUP_CLIENT_ANIMATION, false, BUDGETFLAG_OTHER );

		if ( !hdr )
			return;

		float frac = RemapVal( gpGlobals->curtime, m_parentTime, m_parentTime+ATTACH_INTERP_TIME, 0, 1 );
		frac = clamp( frac, 0, 1 );
		// interpolate offset over some time
		Vector offset = m_vecOffset * (1-frac);

		CBaseAnimating *parent = static_cast< CBaseAnimating* >( GetMoveParent() );
		Vector worldOrigin;
		worldOrigin.Init();

		if ( parent )
		{
			contract_assert( parent != this );
			parent->SetupBones( nullptr, -1, BONE_USED_BY_ANYTHING, gpGlobals->curtime );

			matrix3x4_t boneToWorld;
			parent->GetCachedBoneMatrix( m_boneIndexAttached, boneToWorld );
			VectorTransform( m_attachmentPointBoneSpace, boneToWorld, worldOrigin );
		}
		BaseClass::BuildTransformations_Impl( hdr, pos, q, cameraTransform, boneMask, boneComputed );

		if ( parent )
		{
			int index = m_boneIndex[m_ragdollAttachedObjectIndex];
			const matrix3x4_t &matrix = GetBone( index );
			Vector ragOrigin;
			VectorTransform( m_attachmentPointRagdollSpace, matrix, ragOrigin );
			offset = worldOrigin - ragOrigin;
			// fixes culling
			SetAbsOrigin( worldOrigin );
			m_vecOffset = offset;
		}

		for ( int i = 0; i < hdr->numbones(); i++ )
		{
			if ( !( hdr->boneFlags( i ) & boneMask ) )
				continue;

			Vector pos;
			matrix3x4_t &matrix = GetBoneForWrite( i );
			MatrixGetColumn( matrix, 3, pos );
			pos += offset;
			MatrixSetColumn( pos, 3, matrix );
		}
	}
	void OnDataChanged_Impl( DataUpdateType_t updateType );
	float LastBoneChangedTime_Impl() { return std::numeric_limits<float>::max(); }

	[[= ks::reflect::Net{} ]] Vector		m_attachmentPointBoneSpace;
	Vector		m_vecOffset;
	[[= ks::reflect::Net{} ]] Vector		m_attachmentPointRagdollSpace;
	[[= ks::reflect::Net{} ]] int			m_ragdollAttachedObjectIndex;
	[[= ks::reflect::Net{} ]] int			m_boneIndexAttached;
	float		m_parentTime;
	bool		m_bHasParent;
private:
	CServerRagdollAttached( const CServerRagdollAttached & );
};

class CShadowControl : public CBaseEntity
{
	[[no_unique_address]] ks::kind_stamp< CShadowControl > m_kindStamp{ this };
public:
	// Out of line (special_members.cpp): GCC ICEs (assert_definition, import_export_decl) declaring the
	// implicit special members of a module class lazily, e.g. under members_of() in the reflection emitters.
	CShadowControl();
	~CShadowControl() noexcept;
private:
	[[= ks::reflect::NetTable{ .name = "DT_ShadowControl" } ]]
	static constexpr bool ks_class = true;

public:
	DECLARE_CLASS( CShadowControl, CBaseEntity );

	DECLARE_CLIENTCLASS();

	void OnDataChanged_Impl(DataUpdateType_t updateType);
	bool ShouldDraw_Impl();

private:
	[[= ks::reflect::Net{} ]] Vector m_shadowDirection;
	[[= ks::reflect::Net{} ]] [[= ks::reflect::Proxy<RecvProxy_Int32ToColor32, ks::reflect::WireSide::Recv>{} ]] color32 m_shadowColor;
	[[= ks::reflect::Net{} ]] float m_flShadowMaxDist;
	[[= ks::reflect::Net{} ]] bool m_bDisableShadows;
	[[= ks::reflect::Net{} ]] bool m_bEnableLocalLightShadows;
};
