// SPDX-License-Identifier: MIT
// Copyright 2022 Joshua Ashton and Josh Dowell (Slartibarty)


#pragma once


#include <Jolt/Jolt.h>
#include <Jolt/Physics/PhysicsSystem.h>
import std;
#include "vphysics_interface.h"

#ifdef JPH_DEBUG_RENDERER

#include <Jolt/Renderer/DebugRendererSimple.h>
#include "../adapters/jolt/jolt_adapter.h"

// The engine's physics debug overlay draws lines and text, nothing else. DebugRendererSimple
// reduces everything Jolt asks for -- shapes, arrows, markers, coordinate frames -- to those
// two primitives, so those are the only calls we have to implement. Jolt draws through Jolt(),
// the adapter (adapters/jolt) that forwards them here.
class JoltPhysicsDebugRenderer final
{
public:
	JoltPhysicsDebugRenderer() = default;
	JoltPhysicsDebugRenderer( const JoltPhysicsDebugRenderer & ) = delete;
	JoltPhysicsDebugRenderer &operator=( const JoltPhysicsDebugRenderer & ) = delete;

	JPH::DebugRenderer &Jolt() { return m_Jolt; }

	void DrawLine( JPH::RVec3Arg inFrom, JPH::RVec3Arg inTo, JPH::ColorArg inColor );
	void DrawText3D( JPH::RVec3Arg inPosition, const std::string_view &inString, JPH::ColorArg inColor, float inHeight );

	void RenderPhysicsSystem( JPH::PhysicsSystem &physicsSystem );

	static JoltPhysicsDebugRenderer &GetInstance();
	static IVPhysicsDebugOverlay *GetDebugOverlay();

private:
	ks::jolt::DebugRenderer m_Jolt{ *this };
};

#endif
