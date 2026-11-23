#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2009 Valve Corporation

//
// Describes possible states of an async operation
//
import ks.core.types;
import std;
import ks.platform;
enum AsyncOperationState_t
{
	AOS_RUNNING,
	AOS_ABORTING,
	AOS_ABORTED,
	AOS_FAILED,
	AOS_SUCCEEDED,
};

//
// An async operation. One concrete type: the engine's operations (server ping, reservation check,
// server reservation) derive from it without virtuals and dispatch on m_kind; the operation
// members are defined by the engine.
//
class IMatchAsyncOperation
{
public:
	enum Kind_t { KIND_SERVER_PING, KIND_CHECK_RESERVATION, KIND_RESERVE_SERVER };

	// Poll if operation has completed
	bool IsFinished() { return m_eState > AOS_ABORTING; }

	// Operation state
	AsyncOperationState_t GetState() { return m_eState; }

	// Retrieve a generic completion result for simple operations
	// that return simple results upon success,
	// results are operation-specific, may result in undefined behavior
	// if operation is still in progress.
	uint64 GetResult();
	uint64 GetResultExtraInfo();

	// Request operation to be aborted
	void Abort();

	// Release the operation interface and all resources
	// associated with the operation. Operation callbacks
	// will not be called after Release. Operation object
	// cannot be accessed after Release.
	void Release();

	AsyncOperationState_t m_eState = AOS_RUNNING;

protected:
	explicit IMatchAsyncOperation( Kind_t kind ) : m_kind( kind ) {}
	Kind_t m_kind;
};

// Signals when operation has finished
using IMatchAsyncOperationCallback = std::move_only_function< void( IMatchAsyncOperation *pOperation ) >;
