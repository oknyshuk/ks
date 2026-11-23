// SPDX-License-Identifier: MIT
// Copyright (c) 2026 oknyshuk

// The Jolt types the public vphysics headers name or hold by value, and the vphysics types
// IPhysicsEnvironment holds that derive from or contain them, without Jolt's macros.

module;

#include "vjolt_jolt.h"

export module ks.vphysics.jolt;

export namespace JPH
{
using JPH::TempAllocator;
using JPH::JobSystem;
using JPH::PhysicsSystem;
using JPH::StateRecorder;
using JPH::Body;
using JPH::BodyID;
using JPH::BodyIDVector;
using JPH::Vec3;
using JPH::ContactListener;
using JPH::ContactManifold;
using JPH::Shape;
using JPH::Constraint;
using JPH::DistanceConstraint;
using JPH::VehicleConstraint;
using JPH::VehicleConstraintSettings;
using JPH::VehicleCollisionTester;
using JPH::WheeledVehicleController;
using JPH::WheeledVehicleControllerSettings;
}

export
{
using ::IPhysicsCollisionData;
using ::vcollisionevent_t;
using ::JoltPhysicsContactListener;
using ::IPhysicsObject;
using ::IPhysicsCollisionEvent;
using ::IPhysicsCollisionSolver;
}
