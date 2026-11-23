// SPDX-License-Identifier: MIT
// Copyright 2022 Joshua Ashton and Josh Dowell (Slartibarty)

//=================================================================================================
//
// Interface to a physics scene
//
//=================================================================================================

#pragma once

#include <Jolt/Jolt.h>
#include <Jolt/Core/Reference.h>
#include <Jolt/Physics/Body/Body.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/Physics/StateRecorder.h>
#include <Jolt/Physics/Constraints/Constraint.h>
#include <Jolt/Physics/Collision/Shape/Shape.h>
#include <Jolt/Physics/Collision/Shape/ConvexShape.h>
#include <Jolt/Physics/Collision/Shape/DecoratedShape.h>
#include <Jolt/Physics/Collision/Shape/StaticCompoundShape.h>
#include <Jolt/Geometry/AABox.h>
#include <Jolt/Core/Color.h>
import std;
import ks.core.types;
import ks.math.compressed_vector;
import ks.math.vector;
import ks.platform;
import ks.tier1.byte_reader;
import ks.tier1.byte_writer;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
import ks.tier1.keyvalues;
import ks.tier1.kvpacker;
import ks.tier1.timeutils;
import ks.tier1.uniqueid;
#include "vjolt_interface.h"
#include "vjolt_object.h"
#include "vjolt_constraints.h"
#include "vjolt_listener_contact.h"
#include "vphysics/performance.h"

// A fixed buffer to save Jolt state to or restore it from; Jolt streams it through ks::jolt::StateRecorder.
class VJoltStateRecorder final
{
public:
	struct read_only_t {};
	static constexpr read_only_t read_only{};

	VJoltStateRecorder( void* pBuffer, size_t bufferSize ) : m_Writer( pBuffer, bufferSize ) {}
	VJoltStateRecorder( const void* pBuffer, size_t bufferSize, read_only_t ) : m_Reader( pBuffer, bufferSize ) {}

	// StreamIn
	void ReadBytes( void* outData, size_t inNumBytes )
	{
		if ( m_Reader.ok() )
			m_Reader.read_bytes( outData, inNumBytes );
	}

	bool IsEOF() const { return false; }

	// StreamOut
	void WriteBytes( const void* inData, size_t inNumBytes )
	{
		if ( m_Writer.ok() )
			m_Writer.write_bytes( inData, inNumBytes );
	}

	// Both
	bool IsFailed() const { return false; }

private:
	ks::byte_writer m_Writer;
	ks::byte_reader m_Reader;
};

