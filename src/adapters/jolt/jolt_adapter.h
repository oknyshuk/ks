#pragma once
// SPDX-License-Identifier: MIT
// Copyright (c) 2026 oknyshuk

// Purpose: the Jolt side of vphysics. Jolt's callback interfaces are virtual; the classes here are
// vphysics' only implementations of them. Each forwards to a vtable-free Source-side object through
// function pointers bound by its constructor template. All overrides (vtables) live in jolt_adapter.cpp.

#include <Jolt/Jolt.h>
#include <Jolt/Core/JobSystemWithBarrier.h>
#include <Jolt/Core/FixedSizeFreeList.h>
#include <Jolt/Physics/Body/Body.h>
#include <Jolt/Physics/Body/BodyFilter.h>
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/CollidePointResult.h>
#include <Jolt/Physics/Collision/CollideShape.h>
#include <Jolt/Physics/Collision/CollisionCollector.h>
#include <Jolt/Physics/Collision/ContactListener.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Collision/ShapeCast.h>
#include <Jolt/Physics/Collision/ShapeFilter.h>
#include <Jolt/Physics/StateRecorder.h>
#ifdef JPH_DEBUG_RENDERER
#include <Jolt/Renderer/DebugRendererSimple.h>
#endif
import std;

namespace ks::jolt
{
//-------------------------------------------------------------------------------------------------
// Collectors. The target has
//	void AddHit( JPH::XCollector &collector, const JPH::XCollector::ResultType &inResult );
// and may have
//	void Reset( JPH::XCollector &collector );	// called after the base collector's Reset
// The collector is passed so the target can use the early-out fraction API of the base.
//-------------------------------------------------------------------------------------------------
template < class Base >
struct CollectorFns
{
	using Result = typename Base::ResultType;
	void ( *pfnAddHit )( void *, Base &, const Result & ) = nullptr;
	void ( *pfnReset )( void *, Base & ) = nullptr;

	template < class T >
	static CollectorFns Bind()
	{
		CollectorFns fns;
		fns.pfnAddHit = []( void *p, Base &collector, const Result &inResult ) { static_cast< T * >( p )->AddHit( collector, inResult ); };
		if constexpr ( requires( T &t, Base &c ) { t.Reset( c ); } )
			fns.pfnReset = []( void *p, Base &collector ) { static_cast< T * >( p )->Reset( collector ); };
		return fns;
	}
};

class CastRayCollector final : public JPH::CastRayCollector
{
public:
	template < class T >
		requires ( !std::is_same_v< std::remove_cv_t< T >, CastRayCollector > )
	explicit CastRayCollector( T &target ) : m_pTarget( &target ), m_Fns( CollectorFns< JPH::CastRayCollector >::Bind< T >() ) {}

	void Reset() override;
	void AddHit( const ResultType &inResult ) override;

private:
	void *m_pTarget;
	CollectorFns< JPH::CastRayCollector > m_Fns;
};

class CollidePointCollector final : public JPH::CollidePointCollector
{
public:
	template < class T >
		requires ( !std::is_same_v< std::remove_cv_t< T >, CollidePointCollector > )
	explicit CollidePointCollector( T &target ) : m_pTarget( &target ), m_Fns( CollectorFns< JPH::CollidePointCollector >::Bind< T >() ) {}

	void Reset() override;
	void AddHit( const ResultType &inResult ) override;

private:
	void *m_pTarget;
	CollectorFns< JPH::CollidePointCollector > m_Fns;
};

class CastShapeCollector final : public JPH::CastShapeCollector
{
public:
	template < class T >
		requires ( !std::is_same_v< std::remove_cv_t< T >, CastShapeCollector > )
	explicit CastShapeCollector( T &target ) : m_pTarget( &target ), m_Fns( CollectorFns< JPH::CastShapeCollector >::Bind< T >() ) {}

	void Reset() override;
	void AddHit( const ResultType &inResult ) override;

private:
	void *m_pTarget;
	CollectorFns< JPH::CastShapeCollector > m_Fns;
};

class CollideShapeCollector final : public JPH::CollideShapeCollector
{
public:
	template < class T >
		requires ( !std::is_same_v< std::remove_cv_t< T >, CollideShapeCollector > )
	explicit CollideShapeCollector( T &target ) : m_pTarget( &target ), m_Fns( CollectorFns< JPH::CollideShapeCollector >::Bind< T >() ) {}

	void Reset() override;
	void AddHit( const ResultType &inResult ) override;

private:
	void *m_pTarget;
	CollectorFns< JPH::CollideShapeCollector > m_Fns;
};

//-------------------------------------------------------------------------------------------------
// Shape filter. The target has
//	bool ShouldCollide( const JPH::Shape *inShape2, const JPH::SubShapeID &inSubShapeID2 ) const;
//	bool ShouldCollide( const JPH::Shape *inShape1, const JPH::SubShapeID &inSubShapeID1, const JPH::Shape *inShape2, const JPH::SubShapeID &inSubShapeID2 ) const;
//-------------------------------------------------------------------------------------------------
class ShapeFilter final : public JPH::ShapeFilter
{
public:
	template < class T >
		requires ( !std::is_same_v< std::remove_cv_t< T >, ShapeFilter > )
	explicit ShapeFilter( const T &target )
		: m_pTarget( &target ),
		  m_pfnShouldCollide( []( const void *p, const JPH::Shape *inShape2, const JPH::SubShapeID &inSubShapeID2 ) -> bool
			{ return static_cast< const T * >( p )->ShouldCollide( inShape2, inSubShapeID2 ); } ),
		  m_pfnShouldCollidePair( []( const void *p, const JPH::Shape *inShape1, const JPH::SubShapeID &inSubShapeID1, const JPH::Shape *inShape2, const JPH::SubShapeID &inSubShapeID2 ) -> bool
			{ return static_cast< const T * >( p )->ShouldCollide( inShape1, inSubShapeID1, inShape2, inSubShapeID2 ); } )
	{
	}

	bool ShouldCollide( const JPH::Shape *inShape2, const JPH::SubShapeID &inSubShapeIDOfShape2 ) const override;
	bool ShouldCollide( const JPH::Shape *inShape1, const JPH::SubShapeID &inSubShapeIDOfShape1, const JPH::Shape *inShape2, const JPH::SubShapeID &inSubShapeIDOfShape2 ) const override;

private:
	const void *m_pTarget;
	bool ( *m_pfnShouldCollide )( const void *, const JPH::Shape *, const JPH::SubShapeID & );
	bool ( *m_pfnShouldCollidePair )( const void *, const JPH::Shape *, const JPH::SubShapeID &, const JPH::Shape *, const JPH::SubShapeID & );
};

//-------------------------------------------------------------------------------------------------
// Body filter. The target has
//	bool ShouldCollideLocked( const JPH::Body &inBody ) const;
// (ShouldCollide( BodyID ) keeps Jolt's default: true.)
//-------------------------------------------------------------------------------------------------
class BodyFilter final : public JPH::BodyFilter
{
public:
	template < class T >
		requires ( !std::is_same_v< std::remove_cv_t< T >, BodyFilter > )
	explicit BodyFilter( const T &target )
		: m_pTarget( &target ),
		  m_pfnShouldCollideLocked( []( const void *p, const JPH::Body &inBody ) -> bool { return static_cast< const T * >( p )->ShouldCollideLocked( inBody ); } )
	{
	}

	bool ShouldCollideLocked( const JPH::Body &inBody ) const override;

private:
	const void *m_pTarget;
	bool ( *m_pfnShouldCollideLocked )( const void *, const JPH::Body & );
};

//-------------------------------------------------------------------------------------------------
// State recorder. The target has
//	void WriteBytes( const void *inData, size_t inNumBytes );
//	void ReadBytes( void *outData, size_t inNumBytes );
//	bool IsEOF() const;
//	bool IsFailed() const;
//-------------------------------------------------------------------------------------------------
class StateRecorder final : public JPH::StateRecorder
{
public:
	template < class T >
		requires ( !std::is_same_v< std::remove_cv_t< T >, StateRecorder > )
	explicit StateRecorder( T &target )
		: m_pTarget( &target ),
		  m_pfnWriteBytes( []( void *p, const void *inData, size_t inNumBytes ) { static_cast< T * >( p )->WriteBytes( inData, inNumBytes ); } ),
		  m_pfnReadBytes( []( void *p, void *outData, size_t inNumBytes ) { static_cast< T * >( p )->ReadBytes( outData, inNumBytes ); } ),
		  m_pfnIsEOF( []( const void *p ) -> bool { return static_cast< const T * >( p )->IsEOF(); } ),
		  m_pfnIsFailed( []( const void *p ) -> bool { return static_cast< const T * >( p )->IsFailed(); } )
	{
	}

	void WriteBytes( const void *inData, size_t inNumBytes ) override;
	void ReadBytes( void *outData, size_t inNumBytes ) override;
	bool IsEOF() const override;
	bool IsFailed() const override;

private:
	void *m_pTarget;
	void ( *m_pfnWriteBytes )( void *, const void *, size_t );
	void ( *m_pfnReadBytes )( void *, void *, size_t );
	bool ( *m_pfnIsEOF )( const void * );
	bool ( *m_pfnIsFailed )( const void * );
};

//-------------------------------------------------------------------------------------------------
// Contact listener. The target has OnContactValidate, OnContactAdded, OnContactPersisted and
// OnContactRemoved with JPH::ContactListener's signatures.
//-------------------------------------------------------------------------------------------------
class ContactListener final : public JPH::ContactListener
{
public:
	template < class T >
		requires ( !std::is_same_v< std::remove_cv_t< T >, ContactListener > )
	explicit ContactListener( T &target )
		: m_pTarget( &target ),
		  m_pfnValidate( []( void *p, const JPH::Body &inBody1, const JPH::Body &inBody2, JPH::RVec3Arg inBaseOffset, const JPH::CollideShapeResult &inCollisionResult )
			{ return static_cast< T * >( p )->OnContactValidate( inBody1, inBody2, inBaseOffset, inCollisionResult ); } ),
		  m_pfnAdded( []( void *p, const JPH::Body &inBody1, const JPH::Body &inBody2, const JPH::ContactManifold &inManifold, JPH::ContactSettings &ioSettings )
			{ static_cast< T * >( p )->OnContactAdded( inBody1, inBody2, inManifold, ioSettings ); } ),
		  m_pfnPersisted( []( void *p, const JPH::Body &inBody1, const JPH::Body &inBody2, const JPH::ContactManifold &inManifold, JPH::ContactSettings &ioSettings )
			{ static_cast< T * >( p )->OnContactPersisted( inBody1, inBody2, inManifold, ioSettings ); } ),
		  m_pfnRemoved( []( void *p, const JPH::SubShapeIDPair &inSubShapePair ) { static_cast< T * >( p )->OnContactRemoved( inSubShapePair ); } )
	{
	}

	JPH::ValidateResult OnContactValidate( const JPH::Body &inBody1, const JPH::Body &inBody2, JPH::RVec3Arg inBaseOffset, const JPH::CollideShapeResult &inCollisionResult ) override;
	void OnContactAdded( const JPH::Body &inBody1, const JPH::Body &inBody2, const JPH::ContactManifold &inManifold, JPH::ContactSettings &ioSettings ) override;
	void OnContactPersisted( const JPH::Body &inBody1, const JPH::Body &inBody2, const JPH::ContactManifold &inManifold, JPH::ContactSettings &ioSettings ) override;
	void OnContactRemoved( const JPH::SubShapeIDPair &inSubShapePair ) override;

private:
	void *m_pTarget;
	JPH::ValidateResult ( *m_pfnValidate )( void *, const JPH::Body &, const JPH::Body &, JPH::RVec3Arg, const JPH::CollideShapeResult & );
	void ( *m_pfnAdded )( void *, const JPH::Body &, const JPH::Body &, const JPH::ContactManifold &, JPH::ContactSettings & );
	void ( *m_pfnPersisted )( void *, const JPH::Body &, const JPH::Body &, const JPH::ContactManifold &, JPH::ContactSettings & );
	void ( *m_pfnRemoved )( void *, const JPH::SubShapeIDPair & );
};

#ifdef JPH_DEBUG_RENDERER
//-------------------------------------------------------------------------------------------------
// Debug renderer. The target has
//	void DrawLine( JPH::RVec3Arg inFrom, JPH::RVec3Arg inTo, JPH::ColorArg inColor );
//	void DrawText3D( JPH::RVec3Arg inPosition, const std::string_view &inString, JPH::ColorArg inColor, float inHeight );
//-------------------------------------------------------------------------------------------------
class DebugRenderer final : public JPH::DebugRendererSimple
{
public:
	template < class T >
		requires ( !std::is_same_v< std::remove_cv_t< T >, DebugRenderer > )
	explicit DebugRenderer( T &target )
		: m_pTarget( &target ),
		  m_pfnDrawLine( []( void *p, JPH::RVec3Arg inFrom, JPH::RVec3Arg inTo, JPH::ColorArg inColor ) { static_cast< T * >( p )->DrawLine( inFrom, inTo, inColor ); } ),
		  m_pfnDrawText3D( []( void *p, JPH::RVec3Arg inPosition, const std::string_view &inString, JPH::ColorArg inColor, float inHeight )
			{ static_cast< T * >( p )->DrawText3D( inPosition, inString, inColor, inHeight ); } )
	{
	}

	void DrawLine( JPH::RVec3Arg inFrom, JPH::RVec3Arg inTo, JPH::ColorArg inColor ) override;
	void DrawText3D( JPH::RVec3Arg inPosition, const std::string_view &inString, JPH::ColorArg inColor, float inHeight ) override;

private:
	void *m_pTarget;
	void ( *m_pfnDrawLine )( void *, JPH::RVec3Arg, JPH::RVec3Arg, JPH::ColorArg );
	void ( *m_pfnDrawText3D )( void *, JPH::RVec3Arg, const std::string_view &, JPH::ColorArg, float );
};
#endif

//-------------------------------------------------------------------------------------------------
// Jolt on a host scheduler. JobSystemWithBarrier implements the barrier half of the interface;
// this keeps the job storage. The host says how many jobs can run at once and runs a queued job
// (pfnQueue returns false when it has nowhere to queue; the barrier then runs the job itself on
// the thread waiting for it, so every job has to be in a barrier, as PhysicsSystem::Update's are).
//-------------------------------------------------------------------------------------------------
class HostJobSystem final : public JPH::JobSystemWithBarrier
{
public:
	using MaxConcurrencyFn = int ( * )();
	using QueueFn = bool ( * )( std::move_only_function< void() > run );

	HostJobSystem( JPH::uint inMaxJobs, MaxConcurrencyFn pfnMaxConcurrency, QueueFn pfnQueue );

	JobHandle CreateJob( const char *inName, JPH::ColorArg inColor, const JobFunction &inJobFunction, JPH::uint32 inNumDependencies = 0 ) override;
	int GetMaxConcurrency() const override;

protected:
	void QueueJob( Job *inJob ) override;
	void QueueJobs( Job **inJobs, JPH::uint inNumJobs ) override;
	void FreeJob( Job *inJob ) override;

private:
	// The reference on a job that its queued host copy (Bridge) holds. Claimed exactly once, by whoever
	// finishes first: the copy (run or dropped) or the job itself once another thread has run it. It is
	// shared, so a late copy never touches a job that is already freed.
	struct Ticket
	{
		Job *m_pJob = nullptr;
		std::atomic< bool > m_bQueued = false;

		bool Claim() { return m_bQueued.exchange( false, std::memory_order_acq_rel ); }
	};
	struct HostJob : Job
	{
		HostJob( const char *inName, JPH::ColorArg inColor, JobSystem *inJobSystem, const JobFunction &inJobFunction, JPH::uint32 inNumDependencies, std::shared_ptr< Ticket > inTicket )
			: Job( inName, inColor, inJobSystem, inJobFunction, inNumDependencies ), m_pTicket( std::move( inTicket ) )
		{
		}

		std::shared_ptr< Ticket > m_pTicket;
	};
	struct Bridge;
	using AvailableJobs = JPH::FixedSizeFreeList< HostJob >;
	AvailableJobs m_Jobs;
	MaxConcurrencyFn m_pfnMaxConcurrency;
	QueueFn m_pfnQueue;
};
}
