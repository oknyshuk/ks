#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

// Purpose: Exposes interfaces to the engine which allow the client to setup their own render targets
//			during the proper period of material system's init.

import std;
import ks.platform;
import ks.tier1.interfaces;

class IMaterialSystem;
class IMaterialSystemHardwareConfig;

//---------------------------------------------------------------------------------------------------
// Purpose: Exposes interfaces to the engine which allow the client to setup their own render targets
//			during the proper period of material system's init.
//---------------------------------------------------------------------------------------------------
// The client's one implementation derives from it and passes std::type_identity< itself >; its
// methods of the same names (public, non-virtual) are called through function pointers, so the
// engine links without the client and the class has no vtable.
class IClientRenderTargets
{
public:
	// Pass the material system interface to the client-- Their Material System singleton has not been created
	// at the time they receive this call.
	void InitClientRenderTargets( IMaterialSystem* pMaterialSystem, IMaterialSystemHardwareConfig* pHardwareConfig ) { m_pfnInit( this, pMaterialSystem, pHardwareConfig ); }

	// Call shutdown on every created refrence-- Clients keep track of this themselves
	// and should add shutdown code to this function whenever they add a new render target.
	void ShutdownClientRenderTargets( void ) { m_pfnShutdown( this ); }

protected:
	template < class T >
	explicit IClientRenderTargets( std::type_identity< T > )
		: m_pfnInit( []( IClientRenderTargets *p, IMaterialSystem *pMaterialSystem, IMaterialSystemHardwareConfig *pHardwareConfig )
			{ static_cast< T * >( p )->InitClientRenderTargets( pMaterialSystem, pHardwareConfig ); } ),
		  m_pfnShutdown( []( IClientRenderTargets *p ) { static_cast< T * >( p )->ShutdownClientRenderTargets(); } )
	{
	}

private:
	void ( *m_pfnInit )( IClientRenderTargets *, IMaterialSystem *, IMaterialSystemHardwareConfig * );
	void ( *m_pfnShutdown )( IClientRenderTargets * );
};


extern IClientRenderTargets * g_pClientRenderTargets;
