// SPDX-License-Identifier: MIT
// Copyright (c) 2026 oknyshuk

// External vtex module ABI: adapter TU. The module's factory returns an object with this vtable layout;
// IVTex (public/ivtex.h) forwards to it. The ABI class is only declared here.

#include "ivtex.h"

namespace
{
class IVTexAbi
{
public:
	// For use by command-line tools
	virtual int VTex( int argc, char **argv ) = 0;

	// For use by engine
	virtual int VTex( CreateInterfaceFn filesystemFactory, const char *pGameDir, int argc, const char **argv ) = 0;
};

IVTex s_Wrapper;
}

IVTex *IVTex::Wrap( void *pAbiObject )
{
	s_Wrapper.m_pAbi = pAbiObject;
	return pAbiObject ? &s_Wrapper : nullptr;
}

int IVTex::VTex( int argc, char **argv )
{
	return static_cast< IVTexAbi * >( m_pAbi )->VTex( argc, argv );
}

int IVTex::VTex( CreateInterfaceFn filesystemFactory, const char *pGameDir, int argc, const char **argv )
{
	return static_cast< IVTexAbi * >( m_pAbi )->VTex( filesystemFactory, pGameDir, argc, argv );
}
