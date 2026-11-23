#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

import ks.platform;
import ks.tier1.keyvalues;
#include "bitmap/imageformat.h" //ImageFormat enum definition
#include "materialsystem/imaterialsystem.h"  // RenderTargetSizeMode_t and MaterialRenderTargetDepth_t definition
#include "materialsystem/itexture.h"
import std;
//-----------------------------------------------------------------------------
// Forward declarations
//-----------------------------------------------------------------------------
class IMaterial;



//-----------------------------------------------------------------------------
// Little utility class to deal with material references
//-----------------------------------------------------------------------------
class CMaterialReference
{
public:
	// constructor, destructor
	CMaterialReference( char const* pMaterialName = 0, const char *pTextureGroupName = 0, bool bComplain = true );
	~CMaterialReference();

	// Attach to a material
	void Init( const char* pMaterialName, const char *pTextureGroupName, bool bComplain = true );
	void Init( const char *pMaterialName, KeyValues *pVMTKeyValues );
	void Init( IMaterial* pMaterial );
	void Init( CMaterialReference& ref );
	void Init( const char *pMaterialName, const char *pTextureGroupName, KeyValues *pVMTKeyValues );

	// Detach from a material
	void Shutdown( bool bDeleteIfUnreferenced = false );
	bool IsValid() const { return m_pMaterial != 0; }

	// Automatic casts to IMaterial
	operator IMaterial*() { return m_pMaterial; }
	operator const IMaterial *() const { return m_pMaterial; }
	IMaterial* operator->() { return m_pMaterial; }

	// Copies take a reference; moves transfer it.
	CMaterialReference( const CMaterialReference &ref ) : m_pMaterial( nullptr ) { Init( ref.m_pMaterial ); }
	CMaterialReference( CMaterialReference &&ref ) : m_pMaterial( std::exchange( ref.m_pMaterial, nullptr ) ) {}
	const CMaterialReference& operator=( const CMaterialReference &ref );
	CMaterialReference &operator=( CMaterialReference &&ref )
	{
		if ( this != &ref )
		{
			Shutdown();
			m_pMaterial = std::exchange( ref.m_pMaterial, nullptr );
		}
		return *this;
	}

private:
	IMaterial* m_pMaterial;
};

