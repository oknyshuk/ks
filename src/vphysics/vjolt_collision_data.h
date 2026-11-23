// SPDX-License-Identifier: MIT
// Copyright (c) 2026 oknyshuk

// IPhysicsCollisionData and vcollisionevent_t, which JoltPhysicsContactListener records by value.
// Public: module ks.vphysics.jolt exports them, and vphysics_interface.h imports that module.

#pragma once

#include <Jolt/Jolt.h>
#include <Jolt/Physics/Collision/ContactListener.h>
import ks.math.vector;

class IPhysicsObject;

class IPhysicsCollisionData
{
public:
	void GetSurfaceNormal( Vector &out ) { out = m_SurfaceNormal; }	// normal points toward second object (object index 1)
	void GetContactPoint( Vector &out ) { out = m_ContactPoint; }	// contact point of collision (in world space)
	void GetContactSpeed( Vector &out ) { out = m_ContactSpeed; }	// speed of surface 1 relative to surface 0 (in world space)

	// vphysics: recorded by JoltPhysicsContactListener (vjolt_listener_contact.h).
	IPhysicsCollisionData( IPhysicsObject *pObject1, IPhysicsObject *pObject2 ) : m_pObject1( pObject1 ), m_pObject2( pObject2 ) {}
	IPhysicsCollisionData( IPhysicsObject *pObject1, IPhysicsObject *pObject2, const JPH::ContactManifold &inManifold );

private:
	friend class JoltPhysicsContactListener;

	IPhysicsObject *m_pObject1 = nullptr;
	IPhysicsObject *m_pObject2 = nullptr;

	Vector m_SurfaceNormal { 0.0f, 0.0f, 0.0f };
	Vector m_ContactPoint  { 0.0f, 0.0f, 0.0f };
	Vector m_ContactSpeed  { 0.0f, 0.0f, 0.0f };

	// Pre-collision linear velocities of the two bodies, in Jolt units.
	Vector m_Velocity0 { 0.0f, 0.0f, 0.0f };
	Vector m_Velocity1 { 0.0f, 0.0f, 0.0f };
};


struct vcollisionevent_t
{
	IPhysicsObject	*pObjects[2];
	int				surfaceProps[2];
	bool			isCollision;
	bool			isShadowCollision;
	float			deltaCollisionTime;

	float			collisionSpeed;				// only valid at postCollision
	IPhysicsCollisionData *pInternalData;		// may change pre/post collision
};

