// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2010 Valve Corporation
// Purpose: - defines the type fltx4 - Avoid cyclic includion.
// Copyright (c) 2026 oknyshuk

export module ks.math.fltx4;

import std;
import ks.platform;
import ks.simd;

export extern "C++" {

// The replacement for __m128 is C++26 std::simd::vec<float, 4>: same size and alignment, and
// bit_cast converts for free. It is not used yet: GCC 17 lacks the [simd.math] overloads (std::sqrt,
// std::abs), and ssemath.h needs them. Converting now would mix two representations in hot code.
// After that: fltx4/i32x4/u32x4 become std::simd::vec, Cmp*SIMD return std::simd::mask<float, 4>,
// MaskedAssign becomes std::simd::select, and Load/StoreAlignedSIMD become unchecked_load/store.

// I thought about defining a class/union for the SIMD packed floats instead of using fltx4,
// but decided against it because (a) the nature of SIMD code which includes comparisons is to blur
// the relationship between packed floats and packed integer types and (b) not sure that the
// compiler would handle generating good code for the intrinsics.

typedef __m128 fltx4;
typedef __m128 i32x4;
typedef __m128 u32x4;
typedef __m128i shortx8;
typedef fltx4 bi32x4;

}
