// SPDX-License-Identifier: MIT
// Copyright 2022 Joshua Ashton and Josh Dowell (Slartibarty)

//=================================================================================================
//
// The base physics DLL interface
//
//=================================================================================================

#include "vjolt_jolt.h"
#include <Jolt/Jolt.h>
#ifdef __SANITIZE_ADDRESS__
#include <sanitizer/common_interface_defs.h>
#endif
#include <Jolt/RegisterTypes.h>
#include <Jolt/Core/JobSystemWithBarrier.h>
#include <Jolt/Core/FixedSizeFreeList.h>
#include <Jolt/Core/Factory.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/Physics/PhysicsScene.h>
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
#include <Jolt/Physics/Collision/CollisionDispatch.h>
#include <Jolt/Physics/Collision/CollisionCollectorImpl.h>
#include <Jolt/Physics/Collision/GroupFilterTable.h>
#include <Jolt/Physics/Constraints/ConeConstraint.h>
#include <Jolt/Physics/Constraints/PointConstraint.h>
#include <Jolt/Physics/Constraints/HingeConstraint.h>
#include <Jolt/Physics/Constraints/SwingTwistConstraint.h>
#include <Jolt/Physics/Constraints/FixedConstraint.h>
#include <Jolt/Physics/Constraints/DistanceConstraint.h>
import std;
import ks.core.basetypes;
import ks.core.color;
import ks.core.logging;
import ks.core.memalloc;
import ks.core.platform;
import ks.core.threadtools;
import ks.math.mathlib;
import ks.platform;
import ks.tier1.iappsystem;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import ks.tier1.strtools;
import ks.vstdlib.jobthread;
#include "bspfile.h"
#include "cmodel.h"
#include "vcollide_parse.h"
#include "vphysics/collision_set.h"
#include "vphysics/constraints.h"
#include "vphysics/object_hash.h"
#include "vphysics/performance.h"
#include "vjolt_interface.h"
#include "../adapters/jolt/jolt_adapter.h"
#include "vjolt_util.h"

#include "vjolt_environment.h"
#include "vphysics/object_hash.h"

#include "vjolt_interface.h"


//-------------------------------------------------------------------------------------------------

// Slart:
// Pre-allocate 64 megabytes for physics allocations.
// I don't think we've tuned this value. It's just a big number that we probably won't ever hit.
static constexpr uint kTempAllocSize = 64 * 1024 * 1024;

LoggingChannelID_t LOG_VJolt = LoggingSystem_RegisterLoggingChannel( "VJolt", nullptr, 0, LS_MESSAGE, Color( 205, 142, 212, 255 ) );;
LoggingChannelID_t LOG_JoltInternal = LoggingSystem_RegisterLoggingChannel( "Jolt", nullptr );;

IPhysics IPhysics::s_PhysicsInterface;

//-------------------------------------------------------------------------------------------------

// Route every Jolt allocation through tier0, so physics memory is visible to the engine's allocator and leak
// tracking. Reallocate calls g_pMemAlloc directly (memalloc.h has no MemAlloc_Realloc); it must accept a null block.
static void InstallJoltAllocator()
{
	JPH::Allocate        = []( size_t size )                         { return MemAlloc_Alloc( size ); };
	JPH::Reallocate      = []( void *block, size_t, size_t newSize ) { return g_pMemAlloc->Realloc( block, newSize ); };
	JPH::Free            = []( void *block )                         { MemAlloc_Free( block ); };
	JPH::AlignedAllocate = []( size_t size, size_t alignment )       { return MemAlloc_AllocAlignedUnattributed( size, alignment ); };
	JPH::AlignedFree     = []( void *block )                         { MemAlloc_FreeAligned( block ); };
}

//-------------------------------------------------------------------------------------------------
//
// Jolt on the engine's thread pool.
//
// JobSystemThreadPool starts and sizes its own workers, so physics and the engine's global pool
// each sized themselves against the whole machine and had to be reconciled by hand: vphysics
// subtracted GetGlobalThreadPoolWidth() from hardware_concurrency(), arithmetic that had to be
// kept in step with DefaultGlobalWorkerCount() in vstdlib.
//
// JobSystemWithBarrier is Jolt's supported hook for a host scheduler (ks::jolt::HostJobSystem in
// the Jolt adapter). It implements the barrier half of the interface and keeps the job storage,
// leaving only the queueing to us, so physics can ride g_pThreadPool and the process has exactly
// one worker count.
//
static int EngineJobConcurrency()
{
	// The barrier's waiting thread runs jobs too. With no pool running this is 1 and the
	// barrier executes every job itself, so physics still progresses, just unthreaded.
	return ( g_pThreadPool != nullptr ? Max( 1, g_pThreadPool->NumThreads() ) : 1 ) + 1;
}

static bool QueueEngineJob( std::move_only_function< void() > run )
{
	// Nowhere to queue it; the barrier will run it on the thread waiting for it.
	if ( g_pThreadPool == nullptr || g_pThreadPool->NumThreads() == 0 )
	{
		return false;
	}

	// The pool job owns the physics job's queued reference (see ks::jolt::HostJobSystem::Bridge)
	// until it runs the job, the job runs elsewhere, or the pool job is destroyed unrun.
	CJob *pBridge = new CJob( std::move( run ) );

	// Never run it inline on this stack: AddJob would do that when no worker is idle, but Jolt queues jobs from inside
	// other jobs, and an inline run nests them on one thread, tripping the per-thread BodyAccess checks and recursing
	// without bound. The waiting thread of the barrier still runs what the workers have not reached.
	pBridge->SetFlags( JF_QUEUE );
	g_pThreadPool->AddJob( pBridge );

	// AddJob does not consume the caller's reference; the queue holds its own.
	pBridge->Release();
	return true;
}

//-------------------------------------------------------------------------------------------------

bool IPhysics::Connect()
{
	return true;
}

void IPhysics::Disconnect()
{
}

InitReturnVal_t IPhysics::Init()
{
	ConVar_Register();

	MathLib_Init();

	// Install callbacks. The allocator has to be in place before anything else touches Jolt.
	InstallJoltAllocator();
	JPH::Trace = IPhysics::OnTrace;
	JPH_IF_ENABLE_ASSERTS( JPH::AssertFailed = IPhysics::OnAssert; )

	// Create a factory
	JPH::Factory::sInstance = new JPH::Factory();

	// Register all Jolt physics types
	JPH::RegisterTypes();

	// Create an allocator for temporary allocations during physics simulations
	m_pTempAllocator = new JPH::TempAllocatorImpl( kTempAllocSize );

	// Physics jobs run on the engine's global worker pool rather than on a pool of their own, so
	// the two cannot each size themselves against the whole machine. See QueueEngineJob above.
	m_pJobSystem = new ks::jolt::HostJobSystem( JPH::cMaxPhysicsJobs, EngineJobConcurrency, QueueEngineJob );

	Log_Msg( LOG_VJolt, "Physics job system: engine global pool (%d workers, %d concurrent jobs)\n",
		g_pThreadPool != nullptr ? g_pThreadPool->NumThreads() : 0, m_pJobSystem->GetMaxConcurrency() );

	return INIT_OK;
}

void IPhysics::Shutdown()
{
	delete m_pJobSystem;
	delete m_pTempAllocator;
	delete JPH::Factory::sInstance;

	ConVar_Unregister();
}

//-------------------------------------------------------------------------------------------------

IPhysicsEnvironment *IPhysics::CreateEnvironment()
{
	return new IPhysicsEnvironment();
}

void IPhysics::DestroyEnvironment( IPhysicsEnvironment *pEnvironment )
{
	delete pEnvironment;
}

IPhysicsEnvironment *IPhysics::GetActiveEnvironmentByIndex( int index )
{
	// Josh: Nothing uses this... ever.
	return nullptr;
}

//-------------------------------------------------------------------------------------------------

IPhysicsObjectPairHash *IPhysics::CreateObjectPairHash()
{
	return new IPhysicsObjectPairHash;
}

void IPhysics::DestroyObjectPairHash( IPhysicsObjectPairHash *pHash )
{
	delete pHash;
}

//-------------------------------------------------------------------------------------------------

IPhysicsCollisionSet *IPhysics::FindOrCreateCollisionSet( uintptr_t id, int maxElementCount )
{
	if ( maxElementCount > 32 )
		return nullptr;

	if ( IPhysicsCollisionSet *pSet = FindCollisionSet( id ) )
		return pSet;

	auto result = m_CollisionSets.emplace( id, IPhysicsCollisionSet{} );
	return &result.first->second;
}

IPhysicsCollisionSet *IPhysics::FindCollisionSet( uintptr_t id )
{
	auto iter = m_CollisionSets.find( id );
	if ( iter != m_CollisionSets.end() )
		return &iter->second;

	return nullptr;
}

void IPhysics::DestroyAllCollisionSets()
{
	m_CollisionSets.clear();
}

//-------------------------------------------------------------------------------------------------

void IPhysics::OnTrace( const char *fmt, ... )
{
	va_list args;
	char msg[MAX_LOGGING_MESSAGE_LENGTH];

	__builtin_va_start( args, fmt );
	V_vsnprintf( msg, sizeof( msg ), fmt, args );
	__builtin_va_end( args );

	Log_Msg( LOG_JoltInternal, "%s\n", msg );
}

bool IPhysics::OnAssert( const char *inExpression, const char *inMessage, const char *inFile, uint inLine )
{
	// Say which Jolt assertion fired (the contract handler below only knows this line), once per
	// location: some fire every step. Returning false lets Jolt carry on instead of breaking.
	static std::mutex s_ReportedMutex;
	static std::set<std::pair<const char *, uint>> s_Reported;
	{
		std::lock_guard lock( s_ReportedMutex );
		if ( !s_Reported.emplace( inFile, inLine ).second )
			return false;
	}

	Log_Warning( LOG_JoltInternal, "Jolt assert: %s%s%s (%s:%u)\n", inExpression ? inExpression : "?",
		inMessage ? " - " : "", inMessage ? inMessage : "", inFile ? inFile : "?", inLine );
#ifdef __SANITIZE_ADDRESS__
	__sanitizer_print_stack_trace();
#endif
	contract_assert( false );
	return false;
}

//-------------------------------------------------------------------------------------------------
