// SPDX-License-Identifier: MIT
// Copyright 2022 Joshua Ashton and Josh Dowell (Slartibarty)


#pragma once

#include <Jolt/Jolt.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/Physics/Collision/ContactListener.h>
import std;
import ks.core.types;
import ks.math.vector;
#include "vjolt_collision_data.h"
#include "../adapters/jolt/jolt_adapter.h"

class IPhysicsObject;
class IPhysicsCollisionEvent;
class IPhysicsCollisionSolver;

struct JoltPhysicsContactPair
{
	JoltPhysicsContactPair( IPhysicsObject *pObject1, IPhysicsObject *pObject2 )
		: pObject1(pObject1), pObject2(pObject2)
	{
	}

	IPhysicsObject *pObject1 = nullptr;
	IPhysicsObject *pObject2 = nullptr;
};

enum VPhysicsGameFlags : uint32
{
	FVPHYSICS_DMG_SLICE				= 0x0001,
	FVPHYSICS_CONSTRAINT_STATIC		= 0x0002,
	FVPHYSICS_PLAYER_HELD			= 0x0004,
	FVPHYSICS_PART_OF_RAGDOLL		= 0x0008,
	FVPHYSICS_MULTIOBJECT_ENTITY	= 0x0010,
	FVPHYSICS_HEAVY_OBJECT			= 0x0020,
	FVPHYSICS_PENETRATING			= 0x0040,
	FVPHYSICS_NO_PLAYER_PICKUP		= 0x0080,
	FVPHYSICS_WAS_THROWN			= 0x0100,
	FVPHYSICS_DMG_DISSOLVE			= 0x0200,
	FVPHYSICS_NO_IMPACT_DMG			= 0x0400,
	FVPHYSICS_NO_NPC_IMPACT_DMG		= 0x0800,
	FVPHYSICS_PUSH_PLAYER			= 0x1000,
	FVPHYSICS_NO_SELF_COLLISIONS	= 0x8000,
};

// Jolt calls it through Jolt(), the adapter (adapters/jolt) that forwards its virtual callbacks here.
class JoltPhysicsContactListener final
{
public:
	JoltPhysicsContactListener( JPH::PhysicsSystem &physicsSystem );
	JoltPhysicsContactListener( const JoltPhysicsContactListener & ) = delete;
	JoltPhysicsContactListener &operator=( const JoltPhysicsContactListener & ) = delete;

	JPH::ContactListener *Jolt() { return &m_JoltListener; }

	JPH::ValidateResult OnContactValidate( const JPH::Body &inBody1, const JPH::Body &inBody2, JPH::Vec3Arg inBaseOffset, const JPH::CollideShapeResult &inCollisionResult );

	void OnContactAdded( const JPH::Body &inBody1, const JPH::Body &inBody2, const JPH::ContactManifold &inManifold, JPH::ContactSettings &ioSettings );

	void OnContactPersisted( const JPH::Body &inBody1, const JPH::Body &inBody2, const JPH::ContactManifold &inManifold, JPH::ContactSettings &ioSettings );

	void OnContactRemoved( const JPH::SubShapeIDPair &inSubShapePair );

	// Decides whether a contact gets a physical response; if not, reports it as a sensor contact so the game still
	// gets its StartTouch/EndTouch pair. Returns whether the two objects collide.
	//
	// Jolt sets mIsSensor from Body::IsSensor on both bodies and forbids clearing it. When it is set, the answer is
	// decided and the game is not asked: that question takes a lock and calls non-thread-safe game code.
	bool ResolveSensorContact( IPhysicsObject *pObject0, IPhysicsObject *pObject1, JPH::ContactSettings &ioSettings );

	bool ShouldCollide( IPhysicsObject *pObject0, IPhysicsObject *pObject1 );

	bool PreEmptGameShouldCollide( IPhysicsObject *pObject0, IPhysicsObject *pObject1 );

	bool ShouldFrictionCallback( IPhysicsObject *pObject1, IPhysicsObject *pObject2 );

	bool ShouldTouchCallback( IPhysicsObject *pObject1, IPhysicsObject *pObject2 );

	IPhysicsCollisionEvent *GetGameListener();

	void SetGameListener( IPhysicsCollisionEvent *pListener );

	IPhysicsCollisionSolver *GetGameSolver();

	void SetGameSolver( IPhysicsCollisionSolver *pSolver );

	void FlushCallbacks();

	void PostSimulationFrame();

private:

	// Number of distinct threads that can accumulate physics events at once.
	// Bounded by m_Mask being a single uint64 in JoltPhysicsEventTracker, and by the
	// width of the engine's global pool, which is what now runs physics jobs.
	static constexpr uint32 kMaxEventThreads = 64;

	static uint32 GetThreadId();

	// Bitmask of currently unused event slots; bit N set means slot N is free.
	static std::atomic< uint64_t > &FreeThreadSlots();

	static uint32 AllocThreadSlot();

	static void FreeThreadSlot( uint32 nIndex );

	const JPH::PhysicsSystem &m_PhysicsSystem;

	ks::jolt::ContactListener m_JoltListener{ *this };

	IPhysicsCollisionEvent	*m_pGameListener = nullptr;
	IPhysicsCollisionSolver *m_pGameSolver = nullptr;

	std::mutex m_ShouldCollideLock;

	class JoltPhysicsCollisionEvent
	{
	public:
		JoltPhysicsCollisionEvent( const IPhysicsCollisionData &info );

		JoltPhysicsCollisionEvent( const JoltPhysicsCollisionEvent &other )
			: m_Event( other.m_Event )
			, m_Data ( other.m_Data )
		{
			// Re-target the event's internal data pointer to our own structure.
			m_Event.pInternalData = &m_Data;
		}

		JoltPhysicsCollisionEvent( JoltPhysicsCollisionEvent &&other )
			: m_Event( std::move( other.m_Event ) )
			, m_Data ( std::move( other.m_Data ) )
		{
			// Re-target the event's internal data pointer to our own structure.
			m_Event.pInternalData = &m_Data;
		}

		static bool IsCollision( IPhysicsObject *pObject1, IPhysicsObject *pObject2 );
		static bool IsShadowCollision( IPhysicsObject *pObject1, IPhysicsObject *pObject2 );
		static float GetCollisionSpeed( IPhysicsObject *pObject1, IPhysicsObject *pObject2, Vector vecNormal );

		vcollisionevent_t			m_Event = {};
		IPhysicsCollisionData	m_Data;
	};

	template < typename Data >
	struct JoltPhysicsEventTracker
	{
	public:
		template < typename... T >
		void EmplaceBack( uint32 uThreadId, T&&... val)
		{
			m_Mask |= 1ull << uThreadId;
			m_Events[ uThreadId ].emplace_back( std::forward< T >( val )... );
		}

		template < bool bClear, typename FuncType >
		void ForEach( FuncType func )
		{
			for ( uint32 thread = m_Mask; thread; thread &= thread - 1 )
			{
				const uint32 i = JPH::CountTrailingZeros( thread );
				for ( auto &event : m_Events[ i ] )
					func( event );

				if constexpr ( bClear )
					m_Events[ i ].clear();
			}

			if constexpr ( bClear )
				m_Mask = 0ull;
		}

	private:
		static constexpr uint32 kMaxThreads = kMaxEventThreads;
		std::atomic< uint64_t >	m_Mask = { 0ull };
		std::vector< Data >		m_Events[ kMaxThreads ];
	};

	// The maximum number of sent collision events to send per-frame.
	// This is used to play stuff like sounds and physics fx.
	// This is quite expensive to do so, we rate-limit this quite aggressively.
	static constexpr uint32_t MaxCollisionEvents = 4;
	std::atomic< uint32 > m_GlobalCollisionEventCount = { 0u };

	JoltPhysicsEventTracker< JoltPhysicsCollisionEvent >	m_CollisionEvents;

	JoltPhysicsEventTracker< IPhysicsCollisionData >		m_StartTouchEvents;
	JoltPhysicsEventTracker< IPhysicsCollisionData >		m_EndTouchEvents;

	JoltPhysicsEventTracker< JoltPhysicsContactPair >		m_EnterTriggerEvents;
	JoltPhysicsEventTracker< JoltPhysicsContactPair >		m_LeaveTriggerEvents;

	// For the fluid events:
	//   Object1 = the fluid
	//   Object2 = the object
	JoltPhysicsEventTracker< JoltPhysicsContactPair >		m_FluidStartTouchEvents;
	JoltPhysicsEventTracker< JoltPhysicsContactPair >		m_FluidEndTouchEvents;

};
