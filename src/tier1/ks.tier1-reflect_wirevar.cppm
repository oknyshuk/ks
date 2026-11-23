// SPDX-License-Identifier: MIT
// Copyright (c) 2026 oknyshuk

export module ks.tier1.reflect_wirevar;

import std;
import ks.platform;

export extern "C++" {

namespace ks::reflect
{

// The base of a network var wrapper, naming what crosses the wire. Empty, so the payload stays at the wrapper's
// address. Found through bases_of, so no reflection over members is needed.
// gcc ice: every special member is noexcept; a deduced exception specification can lazily load module clusters
// mid-reflection.
template <class Payload>
struct WireVar
{
	constexpr WireVar() noexcept = default;
	constexpr WireVar( const WireVar & ) noexcept = default;
	constexpr WireVar &operator=( const WireVar & ) noexcept = default;
	constexpr ~WireVar() noexcept = default;
};

} // namespace ks::reflect

}
