// SPDX-License-Identifier: MIT
// Copyright 2022 Joshua Ashton and Josh Dowell (Slartibarty)


#include "vjolt_jolt.h"
#include <Jolt/Jolt.h>
#include <Jolt/RegisterTypes.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Core/JobSystemWithBarrier.h>
#include <Jolt/Core/FixedSizeFreeList.h>
#include <Jolt/Core/Factory.h>
#include <Jolt/Skeleton/Skeleton.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/Physics/PhysicsScene.h>
#include <Jolt/Physics/Body/Body.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/CollidePointResult.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/Collision/Shape/MeshShape.h>
#include <Jolt/Physics/Collision/Shape/StaticCompoundShape.h>
#include <Jolt/Physics/Collision/Shape/ConvexHullShape.h>
#include <Jolt/Physics/Collision/Shape/EmptyShape.h>
#include <Jolt/Physics/Collision/Shape/RotatedTranslatedShape.h>
#include <Jolt/Physics/Collision/Shape/OffsetCenterOfMassShape.h>
#include <Jolt/Physics/Ragdoll/Ragdoll.h>
#include <Jolt/Physics/Collision/ShapeCast.h>
#include <Jolt/Physics/Collision/CollisionDispatch.h>
#include <Jolt/Physics/Collision/CollisionCollectorImpl.h>
#include <Jolt/Physics/Collision/GroupFilter.h>
#include <Jolt/Physics/Collision/GroupFilterTable.h>
#include <Jolt/Physics/Constraints/ConeConstraint.h>
#include <Jolt/Physics/Constraints/PointConstraint.h>
#include <Jolt/Physics/Constraints/HingeConstraint.h>
#include <Jolt/Physics/Constraints/SwingTwistConstraint.h>
#include <Jolt/Physics/Constraints/FixedConstraint.h>
#include <Jolt/Physics/Constraints/SixDOFConstraint.h>
#include <Jolt/Physics/Constraints/DistanceConstraint.h>
#include <Jolt/Physics/Constraints/SliderConstraint.h>
#include <Jolt/Physics/Vehicle/VehicleConstraint.h>
#include <Jolt/Physics/Vehicle/VehicleCollisionTester.h>
#include <Jolt/Physics/Vehicle/WheeledVehicleController.h>
#include "compat/branch_overrides.h"
#include "bspfile.h"
#include "cmodel.h"
#include "vphysics/collision_set.h"
#include "vphysics/constraints.h"
#include "vphysics/performance.h"
#include "vphysics/player_controller.h"
#include "vjolt_util.h"
#include "../adapters/jolt/jolt_adapter.h"

#include "vjolt_layers.h"

#include <Jolt/Physics/Collision/InternalEdgeRemovingCollector.h>
import std;
import ks.core.basetypes;
import ks.core.types;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.vector;
import ks.platform;
import ks.tier1.convar;

#include "vjolt_controller_player.h"

//-------------------------------------------------------------------------------------------------

static ConVar vjolt_player_collision_tolerance( "vjolt_player_collision_tolerance", "0.05" );


//-------------------------------------------------------------------------------------------------

IPhysicsPlayerController::IPhysicsPlayerController( IPhysicsObject *pObject )
{
	SetObjectInternal( pObject );
}

IPhysicsPlayerController::~IPhysicsPlayerController()
{
	SetObjectInternal( nullptr );
	SetGround( nullptr );
}

//-------------------------------------------------------------------------------------------------

void IPhysicsPlayerController::Update( const Vector &position, const Vector &velocity, float secondsToArrival, bool onground, IPhysicsObject *ground )
{
	// timeOffset == secondsToArrival

	const JPH::Vec3 targetPosition = SourceToJolt::Distance( position );

	if ( targetPosition.IsClose( SourceToJolt::Unitless( m_targetPosition ) ) )
		return;

	const JPH::Vec3 targetVelocity = SourceToJolt::Distance( velocity );

	m_targetPosition = JoltToSource::Unitless( targetPosition );
	m_targetVelocity = JoltToSource::Unitless( targetVelocity );
	m_secondsToArrival = secondsToArrival;

	// Bogus assertion: onground can be true and ground can be null when touching the world. That is okay
	//Assert( ( onground && ground ) || ( !onground && !ground ) );

	SetGround( ground );
}

void IPhysicsPlayerController::SetEventHandler( IPhysicsPlayerControllerEvent handler )
{
	m_pHandler = handler;
}

bool IPhysicsPlayerController::IsInContact()
{
	uint32 nState = GetContactState( 0 );
	return !!( nState & PLAYER_CONTACT_PHYSICS );
}

void IPhysicsPlayerController::MaxSpeed( const Vector &velocity )
{
	// Do we have to care about this? IVP used a rigid body for the player shadow because it didn't
	// have the concept of kinematic objects, our Jolt shadow follows the player exactly and
	// is kinematic so if the game follows this max speed limit we don't need to care.
}

//-------------------------------------------------------------------------------------------------

void IPhysicsPlayerController::SetObject( IPhysicsObject *pObject )
{
	SetObjectInternal( pObject );
}

//-------------------------------------------------------------------------------------------------

int IPhysicsPlayerController::GetShadowPosition( Vector *position, QAngle *angles )
{
	return m_pObject->GetShadowPosition( position, angles );
}

void IPhysicsPlayerController::StepUp( float height )
{
	if ( height == 0.0f )
		return;

	// Since the player is a kinematic object that slides around the world using velocity, when
	// stepping up onto a platform we need to go there instantly, AddToPosition does that.

	m_pObject->AddToPosition( JPH::Vec3( 0.0f, 0.0f, SourceToJolt::Distance( height ) ) );
}

void IPhysicsPlayerController::Jump()
{
	// This does nothing in VPhysics.
}

void IPhysicsPlayerController::GetShadowVelocity( Vector *velocity )
{
	if ( !velocity )
		return;

	JPH::Vec3 jphVelocity = m_pObject->GetBody()->GetLinearVelocity();
	if ( m_pGround )
	{
		jphVelocity -= m_pGround->GetBody()->GetPointVelocity( SourceToJolt::Unitless( m_groundPos ) );
	}

	*velocity = JoltToSource::Distance( jphVelocity );
}

IPhysicsObject *IPhysicsPlayerController::GetObject()
{
	return m_pObject;
}

void IPhysicsPlayerController::GetLastImpulse( Vector *pOut )
{
	VectorClear( *pOut );
}

//-------------------------------------------------------------------------------------------------

void IPhysicsPlayerController::SetPushMassLimit( float maxPushMass )
{
	m_flPushableMassLimit = maxPushMass;
}

void IPhysicsPlayerController::SetPushSpeedLimit( float maxPushSpeed )
{
	m_flPushableSpeedLimit = maxPushSpeed;
}

//-------------------------------------------------------------------------------------------------

float IPhysicsPlayerController::GetPushMassLimit()
{
	return m_flPushableMassLimit;
}

float IPhysicsPlayerController::GetPushSpeedLimit()
{
	return m_flPushableSpeedLimit;
}

//-------------------------------------------------------------------------------------------------

bool IPhysicsPlayerController::WasFrozen()
{
	// I think here the code is referring to IVP freezing objects after inactivity (sleeping),
	// our objects are forced to never sleep, so we don't need to care?
	return false;
}

//-------------------------------------------------------------------------------------------------

static void CheckCollision( IPhysicsObject *pObject, JPH::CollideShapeCollector &ioCollector, JPH::BodyFilter &ioFilter )
{
	JPH::PhysicsSystem *pSystem = pObject->GetEnvironment()->GetPhysicsSystem();

	// TODO(Josh): Make a PLAYER ONLY layer that will only collide with MOVING ONLY annd
	// NOTHING ELSE tomorrow.

	// Create query broadphase layer filter
	JPH::DefaultBroadPhaseLayerFilter broadphase_layer_filter = pSystem->GetDefaultBroadPhaseLayerFilter( Layers::MOVING );

	// Create query object layer filter
	JPH::DefaultObjectLayerFilter object_layer_filter = pSystem->GetDefaultLayerFilter( Layers::MOVING );

	// Determine position to test
	JPH::Vec3 position;
	JPH::Quat rotation;
	JPH::BodyInterface &bi = pSystem->GetBodyInterfaceNoLock();
	bi.GetPositionAndRotation( pObject->GetBodyID(), position, rotation );
	JPH::Mat44 query_transform = JPH::Mat44::sRotationTranslation( rotation, position + rotation * pObject->GetBody()->GetShape()->GetCenterOfMass() );

	// Settings for collide shape
	JPH::CollideShapeSettings settings;
	settings.mActiveEdgeMode = JPH::EActiveEdgeMode::CollideOnlyWithActive;
	settings.mActiveEdgeMovementDirection = bi.GetLinearVelocity( pObject->GetBodyID() );
	settings.mBackFaceMode = JPH::EBackFaceMode::IgnoreBackFaces;
	settings.mMaxSeparationDistance = vjolt_player_collision_tolerance.GetFloat();

	// Collect every contact and its faces, then drop those from internal edges. This costs more than skipping inactive
	// edges, but the query then returns one consistent normal instead of several that disagree, and the caller uses
	// them to decide what the player stands on. On ridged geometry 32 contacts (spread 0.03) become 8 that agree.
	settings.mActiveEdgeMode = JPH::EActiveEdgeMode::CollideWithAll;
	settings.mCollectFacesMode = JPH::ECollectFacesMode::CollectFaces;

	// Its inline buffers are ~38 KB of stack frame, so it lives only as long as the query.
	JPH::InternalEdgeRemovingCollector filtered( ioCollector, settings.mInternalEdgeRemovalVertexToleranceSq );
	pSystem->GetNarrowPhaseQueryNoLock().CollideShape( pObject->GetBody()->GetShape(), JPH::Vec3::sReplicate( 1.0f ), query_transform, settings, JPH::Vec3::sZero(), filtered, broadphase_layer_filter, object_layer_filter, ioFilter );
	filtered.Flush();
}

// Slart: This is a version of CheckCollision that projects the player by their velocity, to attempt to push objects that we'll walk into soon

template <bool MoveablesOnly>
class SourceHitFilter
{
public:
	SourceHitFilter( JPH::PhysicsSystem* pPhysicsSystem, IPhysicsObject* pSelfObject )
		: m_pPhysicsSystem( pPhysicsSystem )
		, m_pSelfObject( pSelfObject )
	{
	}

	bool ShouldCollideLocked( const JPH::Body &inBody ) const
	{
		IPhysicsObject* pObject = reinterpret_cast<IPhysicsObject*>( inBody.GetUserData() );

		// Ignore self if specified. This can be nullptr if you don't want this.
		if ( pObject == m_pSelfObject )
			return false;

		if constexpr ( MoveablesOnly )
		{
			if ( pObject->IsTrigger() || !pObject->IsMoveable() )
				return false;
		}

		if ( !pObject->GetEnvironment()->GetContactListener()->ShouldCollide( m_pSelfObject, pObject ) )
			return false;

		return true;
	}

private:
	JPH::PhysicsSystem	*m_pPhysicsSystem;
	IPhysicsObject	*m_pSelfObject;
};

class NormalWeightedCollector
{
public:
	NormalWeightedCollector( JPH::PhysicsSystem *pPhysicsSystem )
		: m_pPhysicsSystem( pPhysicsSystem )
	{
	}

	void Reset( JPH::CollideShapeCollector & )
	{
		m_bHadHit = false;
		m_flLowestNormalZ = 1.0f;
	}

	void AddHit( JPH::CollideShapeCollector &, const JPH::CollideShapeResult &inResult )
	{
		JPH::BodyLockRead lock( m_pPhysicsSystem->GetBodyLockInterfaceNoLock(), inResult.mBodyID2 );
		const JPH::Body &body = lock.GetBody();

		JPH::Vec3 normal = body.GetWorldSpaceSurfaceNormal( inResult.mSubShapeID2, inResult.mContactPointOn2 );
		m_flLowestNormalZ = Min( m_flLowestNormalZ, -normal.GetZ() );

		m_Hit = inResult;
		m_bHadHit = true;
	}

	inline bool HadHit() const
	{
		return m_bHadHit;
	}

	float m_flLowestNormalZ = 1.0f;

	JPH::CollideShapeCollector::ResultType m_Hit;

private:
	JPH::PhysicsSystem		*m_pPhysicsSystem;
	bool					m_bHadHit = false;
};

uint32 IPhysicsPlayerController::GetContactState( uint16 nGameFlags )
{
	// This does not seem to affect much, we should aspire to have our physics be as 1:1 to brush collisions as possible anyway
#ifdef GAME_PORTAL2_OR_NEWER
	if ( !m_pObject->IsCollisionEnabled() )
		return 0;

	// Collector that finds the hit with the normal that is the most 'up'
	class ContactStateCollector
	{
	public:
		ContactStateCollector( JPH::PhysicsSystem *pPhysicsSystem, IPhysicsObject *pPlayerObject, uint16 nGameFlags )
			: m_pPhysicsSystem( pPhysicsSystem )
			, m_pPlayerObject( pPlayerObject )
			, m_nGameFlags( nGameFlags )
		{
		}

		void Reset( JPH::CollideShapeCollector & )
		{
			m_nFlagsOut = 0;
		}

		void AddHit( JPH::CollideShapeCollector &, const JPH::CollideShapeResult &inResult )
		{
			JPH::BodyLockRead lock( m_pPhysicsSystem->GetBodyLockInterfaceNoLock(), inResult.mBodyID2 );
			const JPH::Body &body = lock.GetBody();

			IPhysicsObject *pObject = reinterpret_cast<IPhysicsObject *>( body.GetUserData() );

			if ( !pObject->IsControlledByGame() )
				m_nFlagsOut |= PLAYER_CONTACT_PHYSICS;

			if ( pObject->GetGameFlags() & m_nGameFlags )
				m_nFlagsOut |= PLAYER_CONTACT_GAMEOBJECT;
		}

		uint32					m_nFlagsOut = 0;

	private:
		JPH::PhysicsSystem		*m_pPhysicsSystem;
		IPhysicsObject		*m_pPlayerObject;
		uint16					m_nGameFlags;
	};

	JPH::PhysicsSystem *pSystem = m_pObject->GetEnvironment()->GetPhysicsSystem();
	ContactStateCollector collector( pSystem, m_pObject, nGameFlags );
	ks::jolt::CollideShapeCollector joltCollector( collector );
	SourceHitFilter<true> filter( pSystem, m_pObject );
	ks::jolt::BodyFilter joltFilter( filter );
	CheckCollision( m_pObject, joltCollector, joltFilter );

	return collector.m_nFlagsOut;
#else
	return 0;
#endif
}

//-------------------------------------------------------------------------------------------------

void IPhysicsPlayerController::OnPreSimulate( float flDeltaTime )
{
	contract_assert( ( m_pObject->GetBody()->GetMotionType() == JPH::EMotionType::Kinematic ) && "Shadow controllers must be kinematic!" );

	/*if ( m_pGround )
	{
		JPH::Mat44 matrix = JPH::Mat44::sRotationTranslation( m_pObject->GetBody()->GetRotation(), m_pObject->GetBody()->GetPosition() ).Transposed3x3();
		JPH::Vec3 groundPos = -matrix.Multiply3x3( m_targetPosition );
		int g = 5;
		m_targetPosition = matrix * groundPos;
	}*/

	// Apply downwards force to the ground
	// This code mimics JoltObject::ApplyForceOffset but without Source > Jolt conversions
	/*if ( m_pGround && m_pGround->IsMoveable() )
	{
		JPH::PhysicsSystem *pPhysicsSystem = m_pGround->GetEnvironment()->GetPhysicsSystem();

		JPH::BodyInterface &bodyInterface = pPhysicsSystem->GetBodyInterfaceNoLock();
		bodyInterface.AddImpulse( m_pGround->GetBodyID(), pPhysicsSystem->GetGravity() * m_pObject->GetMass() * flDeltaTime, m_pObject->GetBody()->GetPosition() );
	}*/

	JPH::PhysicsSystem *pPhysicsSystem = m_pObject->GetEnvironment()->GetPhysicsSystem();
	JPH::BodyInterface &bodyInterface = pPhysicsSystem->GetBodyInterfaceNoLock();

	// Project ourselves towards our velocity
	NormalWeightedCollector collector( pPhysicsSystem );
	ks::jolt::CollideShapeCollector joltCollector( collector );
	SourceHitFilter<true> filter( pPhysicsSystem, m_pObject );
	ks::jolt::BodyFilter joltFilter( filter );
	CheckCollision( m_pObject, joltCollector, joltFilter );
	
	// Source typically uses -0.7 for ground.
	if ( collector.HadHit() && collector.m_flLowestNormalZ < -0.7f )
	{
		JPH::BodyID otherID = collector.m_Hit.mBodyID2;

		//bodyInterface.AddImpulse( otherID, m_pObject->GetMass() * m_targetVelocity * flDeltaTime, m_pObject->GetBody()->GetPosition() );
		bodyInterface.AddImpulse( otherID, m_pObject->GetMass() * pPhysicsSystem->GetGravity() * flDeltaTime, m_pObject->GetBody()->GetPosition());
	}

	if ( m_secondsToArrival > 0.0f )
		bodyInterface.MoveKinematic( m_pObject->GetBodyID(), SourceToJolt::Unitless( m_targetPosition ), JPH::Quat::sIdentity(), m_secondsToArrival );
	else
	{
		bodyInterface.SetPositionAndRotation( m_pObject->GetBodyID(), SourceToJolt::Unitless( m_targetPosition ), JPH::Quat::sIdentity(), JPH::EActivation::Activate );
		bodyInterface.SetLinearAndAngularVelocity( m_pObject->GetBodyID(), JPH::Vec3::sZero(), JPH::Vec3::sZero() );
	}

	m_secondsToArrival = Max( m_secondsToArrival - flDeltaTime, 0.0f );
}

void IPhysicsPlayerController::OnJoltPhysicsObjectDestroyed( IPhysicsObject *pObject )
{
	if ( pObject == m_pObject )
	{
		SetObjectInternal( nullptr );
	}
	if ( pObject == m_pGround )
	{
		SetGround( nullptr );
	}
}

//-------------------------------------------------------------------------------------------------

void IPhysicsPlayerController::SetObjectInternal( IPhysicsObject *pObject )
{
	if ( m_pObject == pObject )
		return;

	// Reset the last object
	if ( m_pObject )
	{
		// Don't bother resetting kinematic or sleep state, it does not matter because
		// any object tied to a player controller was created to be a player object
		m_pObject->RemoveListener( this );
		m_pObject->RemoveCallbackFlags( CALLBACK_IS_PLAYER_CONTROLLER );
	}

	// Set our new object
	m_pObject = pObject;

	// Adjust the new object
	if ( m_pObject )
	{
		// Set kinematic
		m_pObject->GetBody()->SetMotionType( JPH::EMotionType::Kinematic );
		m_pObject->GetBody()->SetAllowSleeping( false );

		m_pObject->AddListener( this );
		m_pObject->AddCallbackFlags( CALLBACK_IS_PLAYER_CONTROLLER );
	}
}

void IPhysicsPlayerController::SetGround( IPhysicsObject *pGround )
{
	if ( m_pGround == pGround )
		return;

	if ( m_pGround )
	{
		m_pGround->RemoveListener( this );
	}

	// Set our new ground
	m_pGround = pGround;

	if ( m_pGround )
	{
		m_pGround->AddListener( this );
	}
}

//-------------------------------------------------------------------------------------------------
