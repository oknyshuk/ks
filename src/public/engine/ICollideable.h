#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

import ks.core.platform;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.vector;
import ks.platform;
#include "const.h"
import std;
class IHandleEntity;
struct Ray_t;
struct model_t;
class CGameTrace;
typedef CGameTrace trace_t;
class IClientUnknown;
class IPhysicsObject;

// Who owns the object behind an ICollideable. The methods are functions of the engine (engine/staticpropmgr.cpp):
// the engine's own collideables (the static props) run them there, those of a side's entity through the hooks
// that side installed at load (one global hook struct per side; a dedicated server has only the server's).
enum class CollideableKind : unsigned char
{
	None = 0,
	StaticProp,	// engine
	Client,		// the client's CCollisionProperty
	Server,		// the server's CCollisionProperty
};

// E( Id, Ret, Name, Const, Params, Args )
#define KS_COLLIDEABLE_METHODS( E ) \
	E( Collideable_GetEntityHandle, IHandleEntity *, GetEntityHandle, , (), () ) \
	E( Collideable_OBBMins, const Vector &, OBBMins, const, (), () ) \
	E( Collideable_OBBMaxs, const Vector &, OBBMaxs, const, (), () ) \
	E( Collideable_WorldSpaceTriggerBounds, void, WorldSpaceTriggerBounds, const, ( Vector *pVecWorldMins, Vector *pVecWorldMaxs ), ( pVecWorldMins, pVecWorldMaxs ) ) \
	E( Collideable_TestCollision, bool, TestCollision, , ( const Ray_t &ray, unsigned int fContentsMask, trace_t &tr ), ( ray, fContentsMask, tr ) ) \
	E( Collideable_TestHitboxes, bool, TestHitboxes, , ( const Ray_t &ray, unsigned int fContentsMask, trace_t &tr ), ( ray, fContentsMask, tr ) ) \
	E( Collideable_GetCollisionModelIndex, int, GetCollisionModelIndex, , (), () ) \
	E( Collideable_GetCollisionModel, const model_t *, GetCollisionModel, , (), () ) \
	E( Collideable_GetCollisionOrigin, const Vector &, GetCollisionOrigin, const, (), () ) \
	E( Collideable_GetCollisionAngles, const QAngle &, GetCollisionAngles, const, (), () ) \
	E( Collideable_CollisionToWorldTransform, const matrix3x4_t &, CollisionToWorldTransform, const, (), () ) \
	E( Collideable_GetSolid, SolidType_t, GetSolid, const, (), () ) \
	E( Collideable_GetSolidFlags, int, GetSolidFlags, const, (), () ) \
	E( Collideable_GetIClientUnknown, IClientUnknown *, GetIClientUnknown, , (), () ) \
	E( Collideable_GetCollisionGroup, int, GetCollisionGroup, const, (), () ) \
	E( Collideable_WorldSpaceSurroundingBounds, void, WorldSpaceSurroundingBounds, , ( Vector *pVecMins, Vector *pVecMaxs ), ( pVecMins, pVecMaxs ) ) \
	E( Collideable_GetRequiredTriggerFlags, uint, GetRequiredTriggerFlags, const, (), () ) \
	E( Collideable_GetRootParentToWorldTransform, const matrix3x4_t *, GetRootParentToWorldTransform, const, (), () ) \
	E( Collideable_GetVPhysicsObject, IPhysicsObject *, GetVPhysicsObject, const, (), () )

// ", a, b" for the parameters ( a, b ), nothing for ( )
#define KS_COLLIDEABLE_TAIL( ... ) __VA_OPT__( , ) __VA_ARGS__

class ICollideable;

#define KS_COLLIDEABLE_HOOK_MEMBER( Id, Ret, Name, Const, Params, Args ) \
	Ret ( *Id )( Const ICollideable *pSelf KS_COLLIDEABLE_TAIL Params );

struct CollideableHooks
{
	KS_COLLIDEABLE_METHODS( KS_COLLIDEABLE_HOOK_MEMBER )
};

// installed by each side when it is loaded; null for a side that is not in the image
extern const CollideableHooks *g_pClientCollideableHooks;
extern const CollideableHooks *g_pServerCollideableHooks;

// Encapsulates collision representation for an entity
class ICollideable
{
public:
#define KS_COLLIDEABLE_DECLARE( Id, Ret, Name, Const, Params, Args ) Ret Name Params Const;
	KS_COLLIDEABLE_METHODS( KS_COLLIDEABLE_DECLARE )
#undef KS_COLLIDEABLE_DECLARE

	CollideableKind m_collideableKind = CollideableKind::None;
};
