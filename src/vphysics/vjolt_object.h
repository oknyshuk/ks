// SPDX-License-Identifier: MIT
// Copyright 2022 Joshua Ashton and Josh Dowell (Slartibarty)

//=================================================================================================
//
// A physics object
//
//=================================================================================================

#pragma once

#include <Jolt/Jolt.h>
#include <Jolt/Physics/Body/Body.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/Physics/StateRecorder.h>
import ks.core.platform;
import ks.core.types;
import ks.core.wchartypes;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.vector;
import ks.platform;
#include "vphysics_interface.h"
import std;
#include "bspflags.h"

class IPhysicsFluidController;
class IPhysicsEnvironment;

// IPhysicsObject members that pass Jolt values (declared in vphysics_interface.h).
inline JPH::BodyID IPhysicsObject::GetBodyID() { return m_pBody->GetID(); }

inline JPH::Vec3 IPhysicsObject::FakeJoltLinearVelocity( JPH::Vec3 fakeVelocity )
{
	if ( m_pBody->IsStatic() )
		return JPH::Vec3::sZero();

	JPH::Vec3 oldVel = m_pBody->GetLinearVelocity();
	// The velocity recorded for the event can exceed the body's speed limit (it is the contact
	// velocity, not one Jolt integrated), which SetLinearVelocity rejects; the clamped form is
	// what Jolt provides for an arbitrary velocity.
	m_pBody->GetMotionProperties()->SetLinearVelocityClamped( fakeVelocity );
	return oldVel;
}

inline void IPhysicsObject::RestoreJoltLinearVelocity( JPH::Vec3 realVelocity )
{
	if ( m_pBody->IsStatic() )
		return;

	m_pBody->SetLinearVelocity( realVelocity );
}

// Josh: This doesn't handle mass change and is kind of a hack and sliightly wrong.
// Would be nice to just specify spring constant directly in Jolt.
inline float GetInvEffectiveMass( IPhysicsObject *pObject0, IPhysicsObject *pObject1 )
{
	return ( pObject0->IsStatic() ? 0.0f : pObject0->GetInvMass() ) + ( pObject1->IsStatic() ? 0.0f : pObject1->GetInvMass() );
}

