// SPDX-License-Identifier: MIT
// Copyright (c) 2026 oknyshuk

#pragma once

// The interfaces an entity class can implement next to its entity class (mixins). At construction the
// entity stores the address of each interface subobject, so getting from the entity to the interface
// does not need RTTI (mixin_cast in entity_kinds). To add a mixin: an entry here, a mixin_of<> mapping
// in each side's entity_kinds module, and a stamp in StampEntityMixinKinds.
//
// Kept free of standard headers: this is included in the global module fragment of the entity units,
// where the C++ standard library comes from `import std`.
enum class EntityMixin : unsigned char
{
	Breakable,
	PlayerPickup,
	MultiplayerPhysics,
	AnimStateHelpers,
	HasOwner,
	RotorWash,
	PrototypeAppEffect,
	Watcher,
	Count
};

inline constexpr unsigned kEntityMixinCount = static_cast<unsigned>( EntityMixin::Count );
