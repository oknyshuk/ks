// SPDX-License-Identifier: MIT
// Copyright (c) 2026 oknyshuk

// One game side as a named module. The same rules hold for ks.server and ks.client.
//
// Layout: a header is an internal partition (x.cppm), a source is an implementation unit (x.cpp). A unit
// includes the engine headers it uses in its global module fragment and imports the partitions it uses.
// Only the entry points are exported; everything else has module linkage, so the two sides may define the
// same names (CBaseEntity, its statics) as distinct entities. Game code shared by both sides is ks.game
// (game/shared) and depends on neither side. Macros cannot be exported: x.h exists only for the macros
// other files use.
//
// Rules for partitions (each one is a GCC 17 bug):
//  - A class is declared and defined in one partition. A forward declaration or a duplicate typedef/using/
//    extern/enum/function declaration of it in another partition corrupts the module ("Bad file data",
//    "recursive lazy load"). A header that only needs a pointer imports the partition or does not name the
//    class at all.
//  - Do not forward-declare an engine class in a partition: it would declare a second, module-attached
//    class. Include the engine header in the global module fragment.
//  - Inline and template member definitions sit in the partition of the class or an earlier one.
//  - No namespace-scope `static` in a partition (it is TU-local). A name declared in a public header and
//    defined by a side cannot be a side entity: make it a hook the side installs or move it into the side.
//  - A namespace-scope static_assert or consteval check in a partition is re-evaluated by every importer;
//    validate inside the builder instead.
//  - entity_core is one big partition on purpose: the entity classes form a dependency cycle through free
//    functions and constants. Split it only by cutting those edges.
//  - Class types with `{ this }` net vars and every destructor: see special_members.cpp (gcc ice notes).
//
// No first-party vtables: no `virtual`, no dynamic_cast/typeid (the tree builds with -fno-rtti). Entity
// downcasts are entity_cast<T> (kind range check). Polymorphism is ks::closed_set (tier1/
// ks.tier1-closed_set.cppm), a concrete type, a std::variant for a small set, or function_ref. Third-party
// virtual APIs (Jolt, RmlUi, plugins) are implemented once in an adapter TU under adapters/.
//
// Library state that must be per side is an explicit ks::registry (side_registry()): the
// ConVar/ConCommand list. The engine reaches a side only through the entry points of public/game_entry.h
// (ks::server::*, ks::client::*) and the stateless entry objects of eiface.h / cdll_int.h, whose members the
// side defines. They are global-module (extern "C++") functions defined in the side's purview, so this
// interface exports nothing. A side reaches the engine through the accessors of public/engine_entry.h.

export module ks.server;

import ks.tier1.convar;
import ks.tier1.createinterface;
import ks.tier1.registry;

