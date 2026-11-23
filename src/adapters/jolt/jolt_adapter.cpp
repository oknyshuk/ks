// SPDX-License-Identifier: MIT
// Copyright (c) 2026 oknyshuk

// Purpose: the overrides of the Jolt adapters (jolt_adapter.h), so their vtables live in this TU
// alone. Every one forwards to the vphysics object it was built on.

#include "jolt_adapter.h"

namespace ks::jolt
{
void CastRayCollector::Reset()
{
	JPH::CastRayCollector::Reset();
	if ( m_Fns.pfnReset )
		m_Fns.pfnReset( m_pTarget, *this );
}
void CastRayCollector::AddHit( const ResultType &inResult ) { m_Fns.pfnAddHit( m_pTarget, *this, inResult ); }

void CollidePointCollector::Reset()
{
	JPH::CollidePointCollector::Reset();
	if ( m_Fns.pfnReset )
		m_Fns.pfnReset( m_pTarget, *this );
}
void CollidePointCollector::AddHit( const ResultType &inResult ) { m_Fns.pfnAddHit( m_pTarget, *this, inResult ); }

void CastShapeCollector::Reset()
{
	JPH::CastShapeCollector::Reset();
	if ( m_Fns.pfnReset )
		m_Fns.pfnReset( m_pTarget, *this );
}
void CastShapeCollector::AddHit( const ResultType &inResult ) { m_Fns.pfnAddHit( m_pTarget, *this, inResult ); }

void CollideShapeCollector::Reset()
{
	JPH::CollideShapeCollector::Reset();
	if ( m_Fns.pfnReset )
		m_Fns.pfnReset( m_pTarget, *this );
}
void CollideShapeCollector::AddHit( const ResultType &inResult ) { m_Fns.pfnAddHit( m_pTarget, *this, inResult ); }

bool ShapeFilter::ShouldCollide( const JPH::Shape *inShape2, const JPH::SubShapeID &inSubShapeIDOfShape2 ) const
{
	return m_pfnShouldCollide( m_pTarget, inShape2, inSubShapeIDOfShape2 );
}
bool ShapeFilter::ShouldCollide( const JPH::Shape *inShape1, const JPH::SubShapeID &inSubShapeIDOfShape1, const JPH::Shape *inShape2, const JPH::SubShapeID &inSubShapeIDOfShape2 ) const
{
	return m_pfnShouldCollidePair( m_pTarget, inShape1, inSubShapeIDOfShape1, inShape2, inSubShapeIDOfShape2 );
}

bool BodyFilter::ShouldCollideLocked( const JPH::Body &inBody ) const { return m_pfnShouldCollideLocked( m_pTarget, inBody ); }

void StateRecorder::WriteBytes( const void *inData, size_t inNumBytes ) { m_pfnWriteBytes( m_pTarget, inData, inNumBytes ); }
void StateRecorder::ReadBytes( void *outData, size_t inNumBytes ) { m_pfnReadBytes( m_pTarget, outData, inNumBytes ); }
bool StateRecorder::IsEOF() const { return m_pfnIsEOF( m_pTarget ); }
bool StateRecorder::IsFailed() const { return m_pfnIsFailed( m_pTarget ); }

JPH::ValidateResult ContactListener::OnContactValidate( const JPH::Body &inBody1, const JPH::Body &inBody2, JPH::RVec3Arg inBaseOffset, const JPH::CollideShapeResult &inCollisionResult )
{
	return m_pfnValidate( m_pTarget, inBody1, inBody2, inBaseOffset, inCollisionResult );
}
void ContactListener::OnContactAdded( const JPH::Body &inBody1, const JPH::Body &inBody2, const JPH::ContactManifold &inManifold, JPH::ContactSettings &ioSettings )
{
	m_pfnAdded( m_pTarget, inBody1, inBody2, inManifold, ioSettings );
}
void ContactListener::OnContactPersisted( const JPH::Body &inBody1, const JPH::Body &inBody2, const JPH::ContactManifold &inManifold, JPH::ContactSettings &ioSettings )
{
	m_pfnPersisted( m_pTarget, inBody1, inBody2, inManifold, ioSettings );
}
void ContactListener::OnContactRemoved( const JPH::SubShapeIDPair &inSubShapePair ) { m_pfnRemoved( m_pTarget, inSubShapePair ); }

#ifdef JPH_DEBUG_RENDERER
void DebugRenderer::DrawLine( JPH::RVec3Arg inFrom, JPH::RVec3Arg inTo, JPH::ColorArg inColor ) { m_pfnDrawLine( m_pTarget, inFrom, inTo, inColor ); }
void DebugRenderer::DrawText3D( JPH::RVec3Arg inPosition, const std::string_view &inString, JPH::ColorArg inColor, float inHeight )
{
	m_pfnDrawText3D( m_pTarget, inPosition, inString, inColor, inHeight );
}
#endif

//-------------------------------------------------------------------------------------------------

// The host's queued copy of a physics job (see QueueJob). Job::Execute is idempotent, so a job the
// waiting thread already ran is a no-op if a worker reaches the copy later. The Ticket returns the
// copy's reference exactly once (run here, run elsewhere, or discarded unrun).
struct HostJobSystem::Bridge
{
	explicit Bridge( std::shared_ptr< Ticket > inTicket ) : m_pTicket( std::move( inTicket ) ) {}
	Bridge( Bridge && ) noexcept = default;
	~Bridge()
	{
		if ( m_pTicket && m_pTicket->Claim() )
			m_pTicket->m_pJob->Release();
	}

	void operator()()
	{
		if ( m_pTicket->Claim() )
		{
			Job *pJob = m_pTicket->m_pJob;
			pJob->Execute();
			pJob->Release();
		}
	}

	std::shared_ptr< Ticket > m_pTicket;
};

HostJobSystem::HostJobSystem( JPH::uint inMaxJobs, MaxConcurrencyFn pfnMaxConcurrency, QueueFn pfnQueue )
	: m_pfnMaxConcurrency( pfnMaxConcurrency ), m_pfnQueue( pfnQueue )
{
	Init( JPH::cMaxPhysicsBarriers );
	m_Jobs.Init( inMaxJobs, inMaxJobs );
}

HostJobSystem::JobHandle HostJobSystem::CreateJob( const char *inName, JPH::ColorArg inColor, const JobFunction &inJobFunction, JPH::uint32 inNumDependencies )
{
	auto pTicket = std::make_shared< Ticket >();
	const JobFunction run = [inJobFunction, pTicket]
	{
		inJobFunction();
		// The barrier's waiting thread ran the job first: return the copy's reference now. It is never the
		// last one, because the barrier holds its own across Execute.
		if ( pTicket->Claim() )
			pTicket->m_pJob->Release();
	};

	const JPH::uint32 iJob = m_Jobs.ConstructObject( inName, inColor, this, run, inNumDependencies, pTicket );
	if ( iJob == AvailableJobs::cInvalidObjectIndex )
	{
		// cMaxPhysicsJobs is a hard ceiling: running out means jobs leaked, not that the caller
		// should cope (or spin, which deadlocks when the caller is a pool worker).
		JPH::Trace( "Jolt: no physics jobs available" );
		std::abort();
	}

	Job *pJob = &m_Jobs.Get( iJob );
	pTicket->m_pJob = pJob;

	// Takes a reference of its own; the job may complete as soon as it is queued.
	JobHandle handle( pJob );
	if ( inNumDependencies == 0 )
	{
		QueueJob( pJob );
	}

	return handle;
}

int HostJobSystem::GetMaxConcurrency() const
{
	return m_pfnMaxConcurrency();
}

void HostJobSystem::QueueJob( Job *inJob )
{
	const std::shared_ptr< Ticket > &pTicket = static_cast< HostJob * >( inJob )->m_pTicket;
	inJob->AddRef();
	pTicket->m_bQueued.store( true, std::memory_order_release );

	// false: the host has no pool workers to queue it. The bridge died unrun and returned the reference;
	// the job runs on the thread waiting for its barrier. Not run inline here, because Jolt queues jobs
	// from inside jobs and that would nest them on one thread (see QueueEngineJob in vjolt_interface.cpp).
	[[maybe_unused]] const bool bQueued = m_pfnQueue( Bridge( pTicket ) );
	JPH_ASSERT( bQueued || !pTicket->m_bQueued.load( std::memory_order_relaxed ) );
}

void HostJobSystem::QueueJobs( Job **inJobs, JPH::uint inNumJobs )
{
	for ( JPH::uint i = 0; i < inNumJobs; ++i )
	{
		QueueJob( inJobs[i] );
	}
}

void HostJobSystem::FreeJob( Job *inJob )
{
	m_Jobs.DestructObject( static_cast< HostJob * >( inJob ) );
}
}
