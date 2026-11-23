#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

import std;
import ks.platform;
import ks.tier1.createinterface;
import ks.tier1.interfaces;

// The texture compiler. It lives in the external "vtex_dll" module, so its ABI is a vtable that
// only adapters/vtex/ knows; the engine uses this concrete wrapper.
class IVTex
{
public:
	// Wraps what the vtex module's factory returned (null in, null out)
	static IVTex *Wrap( void *pAbiObject );

	// For use by command-line tools
	int VTex( int argc, char **argv );

	// For use by engine
	int VTex( CreateInterfaceFn filesystemFactory, const char *pGameDir, int argc, const char **argv );

private:
	void *m_pAbi = nullptr;
};

inline constexpr const char *IVTEX_VERSION_STRING = "VTEX_003";
