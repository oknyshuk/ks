// SPDX-License-Identifier: MIT
// Copyright (c) 2026 oknyshuk

// gcc ice: GCC 17 routes every contract check under `observe` through __tu_has_violation and
// __tu_has_violation_exception. At -O1 and above it calls them but never emits the definitions, so
// linking fails. Defined once here; remove when GCC emits them again. The parameter class mirrors
// std::contracts::contract_violation (checked below). Report through handle_contract_violation(),
// then terminate unless the semantic is `observe`.

#include <contracts>
#include <cstring>
#include <exception>

void handle_contract_violation( const std::contracts::contract_violation &violation );

struct __builtin_contract_violation_type
{
	alignas( void * ) unsigned char bytes[ 32 ];
};
static_assert( sizeof( __builtin_contract_violation_type ) == sizeof( std::contracts::contract_violation ) );
static_assert( alignof( __builtin_contract_violation_type ) == alignof( std::contracts::contract_violation ) );

namespace
{
constexpr unsigned short kSemanticObserve = static_cast<unsigned short>( std::contracts::evaluation_semantic::observe );
constexpr unsigned short kModeEvaluationException = static_cast<unsigned short>( std::contracts::detection_mode::evaluation_exception );
// contract_violation: version, assertion_kind, evaluation_semantic, detection_mode (u16 each), then pointers.
constexpr std::size_t kDetectionModeOffset = 3 * sizeof( unsigned short );
}

void __tu_has_violation( const __builtin_contract_violation_type &violation, unsigned short semantic )
{
	handle_contract_violation( reinterpret_cast<const std::contracts::contract_violation &>( violation ) );
	if ( semantic != kSemanticObserve )
		std::terminate();
}

void __tu_has_violation_exception( const __builtin_contract_violation_type &violation, unsigned short semantic )
{
	__builtin_contract_violation_type copy = violation;
	std::memcpy( copy.bytes + kDetectionModeOffset, &kModeEvaluationException, sizeof( unsigned short ) );
	handle_contract_violation( reinterpret_cast<const std::contracts::contract_violation &>( copy ) );
	if ( semantic != kSemanticObserve )
		std::terminate();
}
