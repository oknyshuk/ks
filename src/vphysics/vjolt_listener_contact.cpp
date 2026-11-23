// SPDX-License-Identifier: MIT
// Copyright 2022 Joshua Ashton and Josh Dowell (Slartibarty)

#include "vjolt_jolt.h"
#include <Jolt/Physics/Body/BodyLockInterface.h>
import std;
import ks.core.basetypes;
import ks.core.dbg;
import ks.core.types;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.vector;
import ks.platform;
#include "vjolt_controller_fluid.h"
#include "vjolt_object.h"
#include "vjolt_util.h"
#include "vjolt_listener_contact.h"

IPhysicsCollisionData::IPhysicsCollisionData( IPhysicsObject *pObject1, IPhysicsObject *pObject2, const JPH::ContactManifold &inManifold )
	: m_pObject1( pObject1 ), m_pObject2( pObject2 )
	// Slart: Note this negated vector, it is important, Portal 2 bouncy paint needs it negated otherwise things fly into the surface they hit
	, m_SurfaceNormal( -Vector( inManifold.mWorldSpaceNormal.GetX(), inManifold.mWorldSpaceNormal.GetY(), inManifold.mWorldSpaceNormal.GetZ() ) )
	, m_ContactPoint( JoltToSource::Distance( inManifold.GetWorldSpaceContactPointOn1( 0 ) ) )
	// Unused...
	, m_ContactSpeed( vec3_origin )
	, m_Velocity0( JoltToSource::Unitless( pObject1->GetBody()->GetLinearVelocity() ) )
	, m_Velocity1( JoltToSource::Unitless( pObject2->GetBody()->GetLinearVelocity() ) )
{
}

JoltPhysicsContactListener::JoltPhysicsCollisionEvent::JoltPhysicsCollisionEvent( const IPhysicsCollisionData &info )
	: m_Data{ info }
{
	IPhysicsObject *pObject1 = m_Data.m_pObject1;
	IPhysicsObject* pObject2 = m_Data.m_pObject2;

	m_Event.pObjects[0]			= pObject1;
	m_Event.pObjects[1]			= pObject2;
	m_Event.surfaceProps[0]		= pObject1->GetMaterialIndex();
	m_Event.surfaceProps[1]		= pObject2->GetMaterialIndex();
	m_Event.isCollision			= IsCollision( pObject1, pObject2 );
	m_Event.isShadowCollision	= IsShadowCollision( pObject1, pObject2 );
	m_Event.deltaCollisionTime	= 100.0f;
	m_Event.collisionSpeed		= GetCollisionSpeed( pObject1, pObject2, info.m_SurfaceNormal );
	m_Event.pInternalData		= &m_Data;
}

bool JoltPhysicsContactListener::JoltPhysicsCollisionEvent::IsCollision( IPhysicsObject *pObject1, IPhysicsObject *pObject2 )
{
	bool bIsCollision = ( pObject1->GetCallbackFlags() & pObject2->GetCallbackFlags() ) & CALLBACK_GLOBAL_COLLISION;

	if ( pObject1->IsStatic() && !( pObject2->GetCallbackFlags() & CALLBACK_GLOBAL_COLLIDE_STATIC ) )
		bIsCollision = false;
	if ( pObject2->IsStatic() && !( pObject1->GetCallbackFlags() & CALLBACK_GLOBAL_COLLIDE_STATIC ) )
		bIsCollision = false;

	return bIsCollision;
}

bool JoltPhysicsContactListener::JoltPhysicsCollisionEvent::IsShadowCollision( IPhysicsObject *pObject1, IPhysicsObject *pObject2 )
{
	return ( pObject1->GetCallbackFlags() ^ pObject2->GetCallbackFlags() ) & CALLBACK_SHADOW_COLLISION;
}

float JoltPhysicsContactListener::JoltPhysicsCollisionEvent::GetCollisionSpeed( IPhysicsObject *pObject1, IPhysicsObject *pObject2, Vector vecNormal )
{
	const Vector vecCollisionSpeed = pObject1->GetVelocity() - pObject2->GetVelocity();
	return fabsf( vecCollisionSpeed.Dot( vecNormal ) );
}

JoltPhysicsContactListener::JoltPhysicsContactListener( JPH::PhysicsSystem &physicsSystem )
	: m_PhysicsSystem( physicsSystem )
{
}

JPH::ValidateResult JoltPhysicsContactListener::OnContactValidate( const JPH::Body &inBody1, const JPH::Body &inBody2, JPH::Vec3Arg inBaseOffset, const JPH::CollideShapeResult &inCollisionResult )
{
	return JPH::ValidateResult::AcceptAllContactsForThisBodyPair;
}

void JoltPhysicsContactListener::OnContactAdded( const JPH::Body &inBody1, const JPH::Body &inBody2, const JPH::ContactManifold &inManifold, JPH::ContactSettings &ioSettings )
{	
	IPhysicsObject* pObject1 = reinterpret_cast<IPhysicsObject*>( inBody1.GetUserData() );
	IPhysicsObject* pObject2 = reinterpret_cast<IPhysicsObject*>( inBody2.GetUserData() );

	const bool bShouldCollide = ResolveSensorContact( pObject1, pObject2, ioSettings );

	if ( !m_pGameListener )
		return;

	if ( pObject1->IsFluid() || pObject2->IsFluid() )
	{
		const uint32 uThreadId = GetThreadId();

		if ( pObject1->IsFluid() && ( pObject2->GetCallbackFlags() & CALLBACK_FLUID_TOUCH ) )
			m_FluidStartTouchEvents.EmplaceBack( uThreadId, pObject1, pObject2 );

		if ( pObject2->IsFluid() && ( pObject1->GetCallbackFlags() & CALLBACK_FLUID_TOUCH ) )
			m_FluidStartTouchEvents.EmplaceBack( uThreadId, pObject2, pObject1 );

		return;
	}

	if ( pObject1->IsTrigger() || pObject2->IsTrigger() )
	{
		const uint32 uThreadId = GetThreadId();

		if ( pObject1->IsTrigger() )
			m_EnterTriggerEvents.EmplaceBack( uThreadId, pObject1, pObject2 );
	
		if ( pObject2->IsTrigger() )
			m_EnterTriggerEvents.EmplaceBack( uThreadId, pObject2, pObject1 );

		return;
	}

	const bool bIsCollision			= bShouldCollide && JoltPhysicsCollisionEvent::IsCollision		( pObject1, pObject2 );
	const bool bIsShadowCollision	= bShouldCollide && JoltPhysicsCollisionEvent::IsShadowCollision( pObject1, pObject2 );

	if ( bIsCollision || bIsShadowCollision )
	{
		// Josh:
		// We know ahead of time what this is used for (playing sounds and such)
		// and it is not easily threadable
		// (unlike the StartTouch objects which we can get away as long as the objects themselves aren't concurrent it seems)
		// To avoid this causing locks and therefore lagging with many objects,
		// we can just know ahead of time what is going to cause a sound to play, which is
		// hardcoded at speed > 70.0f and deltaTime < 0.05 (the latter of which we don't track)
		// So we can just avoid sending these PreCollision in this case.

		const Vector vecCollideNormal = Vector( inManifold.mWorldSpaceNormal.GetX(), inManifold.mWorldSpaceNormal.GetY(), inManifold.mWorldSpaceNormal.GetZ() );
		const float flCollisionSpeed = JoltPhysicsCollisionEvent::GetCollisionSpeed( pObject1, pObject2, vecCollideNormal );

		const bool bHasSound =
			flCollisionSpeed >= 70.0f &&
			pObject1->GetGameMaterialAllowsSounds() &&
			pObject2->GetGameMaterialAllowsSounds();

		const bool bSane = m_GlobalCollisionEventCount < MaxCollisionEvents;

		const bool bSendCollisionCallback = ( bHasSound && bSane ) || bIsShadowCollision;

		if ( bSendCollisionCallback )
		{
			m_CollisionEvents.EmplaceBack( GetThreadId(), IPhysicsCollisionData( pObject1, pObject2, inManifold ) );
			m_GlobalCollisionEventCount++;
		}
	}

	if ( ShouldTouchCallback( pObject1, pObject2 ) )
		m_StartTouchEvents.EmplaceBack( GetThreadId(), IPhysicsCollisionData( pObject1, pObject2, inManifold ) );
}

void JoltPhysicsContactListener::OnContactPersisted( const JPH::Body &inBody1, const JPH::Body &inBody2, const JPH::ContactManifold &inManifold, JPH::ContactSettings &ioSettings )
{
	IPhysicsObject* pObject1 = reinterpret_cast<IPhysicsObject*>( inBody1.GetUserData() );
	IPhysicsObject* pObject2 = reinterpret_cast<IPhysicsObject*>( inBody2.GetUserData() );

	ResolveSensorContact( pObject1, pObject2, ioSettings );

	if ( !m_pGameListener )
		return;

	// TODO(Josh): Need a way to calculate the energy to send friction callbacks.
	// 
	//IPhysicsObject *pObject1 = reinterpret_cast< IPhysicsObject * >( inBody1.GetUserData() );
	//IPhysicsObject *pObject2 = reinterpret_cast< IPhysicsObject * >( inBody2.GetUserData() );
	//
	//if ( !ShouldFrictionCallback( pObject1, pObject2 ) )
	//	return;
	//
	//IPhysicsCollisionData data( inManifold );
	//std::unique_lock lock( m_CallbackMutex );
	//m_pGameListener->Friction( pObject1, 15500.0f, pObject1->GetMaterialIndex(), pObject2->GetMaterialIndex(), &data );
	//m_pGameListener->Friction( pObject2, 15500.0f, pObject2->GetMaterialIndex(), pObject1->GetMaterialIndex(), &data );
}

void JoltPhysicsContactListener::OnContactRemoved( const JPH::SubShapeIDPair &inSubShapePair )
{
	if ( !m_pGameListener )
		return;

	// This is always called with all bodies locked.
	const JPH::BodyLockInterfaceNoLock &bodyInterface = m_PhysicsSystem.GetBodyLockInterfaceNoLock();

	JPH::Body *pBody1 = bodyInterface.TryGetBody( inSubShapePair.GetBody1ID() );
	JPH::Body *pBody2 = bodyInterface.TryGetBody( inSubShapePair.GetBody2ID() );

	// One of the bodies may have been deleted.
	// TODO(Josh): Handle calling end touch when we delete a body.
	if ( !pBody1 || !pBody2 )
		return;

	IPhysicsObject *pObject1 = reinterpret_cast< IPhysicsObject * >( pBody1->GetUserData() );
	IPhysicsObject *pObject2 = reinterpret_cast< IPhysicsObject * >( pBody2->GetUserData() );

	if ( pObject1->IsFluid() || pObject2->IsFluid() )
	{
		const uint32 uThreadId = GetThreadId();

		if ( pObject1->IsFluid() && ( pObject2->GetCallbackFlags() & CALLBACK_FLUID_TOUCH ) )
			m_FluidEndTouchEvents.EmplaceBack( uThreadId, pObject1, pObject2 );

		if ( pObject2->IsFluid() && ( pObject1->GetCallbackFlags() & CALLBACK_FLUID_TOUCH ) )
			m_FluidEndTouchEvents.EmplaceBack( uThreadId, pObject2, pObject1 );

		return;
	}

	if ( pObject1->IsTrigger() || pObject2->IsTrigger() )
	{
		const uint32 uThreadId = GetThreadId();

		if ( pObject1->IsTrigger() )
			m_LeaveTriggerEvents.EmplaceBack( uThreadId, pObject1, pObject2 );
	
		if ( pObject2->IsTrigger() )
			m_LeaveTriggerEvents.EmplaceBack( uThreadId, pObject2, pObject1 );

		return;
	}

	if ( !ShouldTouchCallback( pObject1, pObject2 ) )
		return;

	const uint32 uThreadId = GetThreadId();

	// Josh:
	// We don't have any collision data here
	// and caching it would be annoying and expensive.
	// 
	// Lucky for us though, the game simply just calls the stuff
	// to retrieve the contact point and normal, then just never uses it
	// so we can return anything we want and it will change *nothing*!
	m_EndTouchEvents.EmplaceBack( uThreadId, IPhysicsCollisionData( pObject1, pObject2 ) );
}

bool JoltPhysicsContactListener::ResolveSensorContact( IPhysicsObject *pObject0, IPhysicsObject *pObject1, JPH::ContactSettings &ioSettings )
{
	if ( ioSettings.mIsSensor )
		return false;

	const bool bShouldCollide = ShouldCollide( pObject0, pObject1 );
	ioSettings.mIsSensor = !bShouldCollide;
	return bShouldCollide;
}

bool JoltPhysicsContactListener::ShouldCollide( IPhysicsObject *pObject0, IPhysicsObject *pObject1 )
{
	contract_assert( pObject0 != pObject1 );

	if ( !pObject0 || !pObject1 )
		return false;

	if ( ( pObject0->GetCallbackFlags() & CALLBACK_ENABLING_COLLISION ) && ( pObject1->GetCallbackFlags() & CALLBACK_MARKED_FOR_DELETE ) )
		return false;

	if ( ( pObject1->GetCallbackFlags() & CALLBACK_ENABLING_COLLISION ) && ( pObject0->GetCallbackFlags() & CALLBACK_MARKED_FOR_DELETE ) )
		return false;

	if ( !m_pGameSolver )
		return true;

	// Josh:
	// Do some work the game does ahead of time to
	// avoid needless locking.
	if ( !PreEmptGameShouldCollide( pObject0, pObject1 ) )
		return false;

	// Actually ask the game now, locking both bodies so they cannot have
	// concurrent ShouldCollide calls.
	//JoltPhysicsObjectPairLock lock( pObject0->GetCollisionTestLock(), pObject1->GetCollisionTestLock() );
	std::unique_lock lock( m_ShouldCollideLock );
	return m_pGameSolver->ShouldCollide( pObject0, pObject1, pObject0->GetGameData(), pObject1->GetGameData() );
}

bool JoltPhysicsContactListener::PreEmptGameShouldCollide( IPhysicsObject *pObject0, IPhysicsObject *pObject1 )
{
	// This function pre-empts the result of the
	// game's ShouldCollide implementation to avoid needless locking.

	// Check if the entities are the same and self-collisions are disabled.
	if ( pObject0->GetGameData() == pObject1->GetGameData() )
	{
		if ( ( pObject0->GetGameFlags() | pObject1->GetGameFlags() ) & FVPHYSICS_NO_SELF_COLLISIONS )
			return false;
	}

	// If both of these are constrained to the world, they shouldn't collide.
	if ( pObject0->GetGameFlags() & pObject1->GetGameFlags() & FVPHYSICS_CONSTRAINT_STATIC )
		return false;

	// We do wheels separately, the IS_VEHICLE_WHEEL is just to have some dummy object to return to the game.
	if ( ( pObject0->GetCallbackFlags() & CALLBACK_IS_VEHICLE_WHEEL ) || ( pObject1->GetCallbackFlags() & CALLBACK_IS_VEHICLE_WHEEL ) )
		return false;

	// Two shadow controlled objects should not collide.
	if ( pObject0->GetShadowController() && pObject1->GetShadowController() )
		return false;

	return true;
}

bool JoltPhysicsContactListener::ShouldFrictionCallback( IPhysicsObject *pObject1, IPhysicsObject *pObject2 )
{
	if ( !( pObject1->GetCallbackFlags() & CALLBACK_GLOBAL_FRICTION ) )
		return false;

	if ( !( pObject2->GetCallbackFlags() & CALLBACK_GLOBAL_FRICTION ) )
		return false;

	return true;
}

bool JoltPhysicsContactListener::ShouldTouchCallback( IPhysicsObject *pObject1, IPhysicsObject *pObject2 )
{
	uint32 uFlags = 0;
	uFlags |= pObject1->GetCallbackFlags();
	uFlags |= pObject2->GetCallbackFlags();

	if ( !( uFlags & CALLBACK_GLOBAL_TOUCH ) )
		return false;

	if ( !( uFlags & CALLBACK_GLOBAL_TOUCH_STATIC ) && ( pObject1->IsStatic() || pObject2->IsStatic() ) )
		return false;

	return true;
}

IPhysicsCollisionEvent *JoltPhysicsContactListener::GetGameListener()
{
	return m_pGameListener;
}

void JoltPhysicsContactListener::SetGameListener( IPhysicsCollisionEvent *pListener )
{
	m_pGameListener = pListener;
}

IPhysicsCollisionSolver *JoltPhysicsContactListener::GetGameSolver()
{
	return m_pGameSolver;
}

void JoltPhysicsContactListener::SetGameSolver( IPhysicsCollisionSolver *pSolver )
{
	m_pGameSolver = pSolver;
}

void JoltPhysicsContactListener::FlushCallbacks()
{
	if ( !m_pGameListener )
		return;

	// Send PreCollision events
	// 
	// Don't clear the collision events the first time around as we have
	// the post-collisde event to send too!
	m_CollisionEvents.ForEach< false >( [ this ]( JoltPhysicsCollisionEvent& event )
	{
		// Fake the velocities for the objects during the PreCollision callback so
		// we get a proper delta velocity between Pre/Post for damage callbacks to work.
		JPH::Vec3 object1Vel = event.m_Data.m_pObject1->FakeJoltLinearVelocity( SourceToJolt::Unitless( event.m_Data.m_Velocity0 ) );
		JPH::Vec3 object2Vel = event.m_Data.m_pObject2->FakeJoltLinearVelocity( SourceToJolt::Unitless( event.m_Data.m_Velocity1 ) );
		m_pGameListener->PreCollision( &event.m_Event );
		event.m_Data.m_pObject1->RestoreJoltLinearVelocity( object1Vel );
		event.m_Data.m_pObject2->RestoreJoltLinearVelocity( object2Vel );
	});

	// Send StartTouch events
	m_StartTouchEvents.ForEach< true >( [ this ]( IPhysicsCollisionData& event )
	{
		m_pGameListener->StartTouch( event.m_pObject1, event.m_pObject2, &event );
	});

	// Send EnterTrigger events
	m_EnterTriggerEvents.ForEach< true >( [ this ]( JoltPhysicsContactPair& event )
	{
		m_pGameListener->ObjectEnterTrigger( event.pObject1, event.pObject2 );
	});

	// Send FluidStartTouch events
	m_FluidStartTouchEvents.ForEach< true >( [ this ]( JoltPhysicsContactPair& event )
	{
		m_pGameListener->FluidStartTouch( event.pObject2, event.pObject1->GetFluidController() );
	});

	// Send PostCollision events
	//
	// Clear it this time as we are done with these!
	m_CollisionEvents.ForEach< true >( [ this ]( JoltPhysicsCollisionEvent& event )
	{
		m_pGameListener->PostCollision( &event.m_Event );
	});

	// Send EndTouch events
	m_EndTouchEvents.ForEach< true >( [ this ]( IPhysicsCollisionData& event )
	{
		m_pGameListener->EndTouch( event.m_pObject1, event.m_pObject2, &event );
	});

	// Send LeaveTrigger events
	m_LeaveTriggerEvents.ForEach< true >( [ this ]( JoltPhysicsContactPair& event )
	{
		m_pGameListener->ObjectLeaveTrigger( event.pObject1, event.pObject2 );
	});

	// Send FluidEndTouch events
	m_FluidEndTouchEvents.ForEach< true >( [ this ]( JoltPhysicsContactPair& event )
	{
		m_pGameListener->FluidEndTouch( event.pObject2, event.pObject1->GetFluidController() );
	});

	// Reset the collision event counter.
	m_GlobalCollisionEventCount = 0u;
}

void JoltPhysicsContactListener::PostSimulationFrame()
{
	if ( m_pGameListener )
		m_pGameListener->PostSimulationFrame();
}

uint32 JoltPhysicsContactListener::GetThreadId()
{
	// Hands the calling thread a stable slot in [0, kMaxEventThreads), released
	// when the thread exits so slots are reused.
	//
	// This used to be a bare monotonic counter, which was safe only because
	// physics owned a private pool whose threads were created once. Physics now
	// runs on the engine's shared pool, which can be stopped and restarted; a
	// non-recycling counter would consume a slot per pool generation and walk
	// off the end of m_Events / past bit 63 of m_Mask.
	struct Slot
	{
		Slot()  { m_nIndex = AllocThreadSlot(); }
		~Slot() { FreeThreadSlot( m_nIndex ); }
		uint32 m_nIndex;
	};

	static thread_local Slot s_Slot;
	return s_Slot.m_nIndex;
}

std::atomic< uint64_t > &JoltPhysicsContactListener::FreeThreadSlots()
{
	static std::atomic< uint64_t > s_FreeSlots{ ~0ull };
	return s_FreeSlots;
}

uint32 JoltPhysicsContactListener::AllocThreadSlot()
{
	uint64_t nFree = FreeThreadSlots().load( std::memory_order_relaxed );
	while ( nFree != 0ull )
	{
		const uint32 nIndex = JPH::CountTrailingZeros( nFree );
		const uint64_t nClaimed = nFree & ~( 1ull << nIndex );
		if ( FreeThreadSlots().compare_exchange_weak( nFree, nClaimed, std::memory_order_acquire, std::memory_order_relaxed ) )
			return nIndex;
	}

	// More than 64 threads touching physics events (-threads can ask for that) exceed this bound.
	// Sharing the last slot races but stays in bounds.
	contract_assert( !"Ran out of physics event thread slots" );
	return kMaxEventThreads - 1;
}

void JoltPhysicsContactListener::FreeThreadSlot( uint32 nIndex )
{
	if ( nIndex < kMaxEventThreads )
	{
		FreeThreadSlots().fetch_or( 1ull << nIndex, std::memory_order_release );
	}
}
