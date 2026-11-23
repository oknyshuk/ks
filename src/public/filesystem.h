#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

#include "filesystem_types.h"
import ks.filesystem;

//-----------------------------------------------------------------------------
// Async memory tracking
//-----------------------------------------------------------------------------

#if defined(_DEBUG)
#define AsyncRead( a, b ) AsyncReadCreditAlloc( a, __FILE__, __LINE__, b )
template <typename T1, typename T2, typename T3>
inline auto AsyncReadMutiple( T1 a, T2 b, T3 c, std::source_location loc = std::source_location::current() )
{
	return AsyncReadMultipleCreditAlloc( a, b, loc.file_name(), static_cast<int>( loc.line() ), c );
}
#endif
