#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) Valve Corporation

// Purpose: Custom materials for entities that use them (implemented by the material system)

import std;
import ks.platform;
import ks.tier1.keyvalues;
import ks.tier1.refcount;
#include "materialsystem/MaterialSystemUtil.h"
#include "materialsystem/icompositetexture.h"

class IMaterial;

//
// Custom Materials
//
// This handles making a material to contain composite textures,
// and it will be used during rendering of the model(s)
//

class ICustomMaterial : public CRefCounted<ICustomMaterial>
{
public:
	ICustomMaterial( KeyValues *pKeyValues );
	~ICustomMaterial();


	// returns the actual end result material to be used for drawing the model
	IMaterial *GetMaterial() { return m_Material; }  // the material reference converts itself into an IMaterial
	void AddTexture( ICompositeTexture *pTexture );
	ICompositeTexture *GetTexture( int nIndex );
	bool IsValid() const { return m_bValid;	}
	bool CheckRegenerate( int nSize );
	const char* GetBaseMaterialName( void ) { return m_szBaseMaterialName; }
	
	// ----


	void SetBaseMaterialName( const char* szNmae );

	void Shutdown();
	void SetValid( bool bState ) { m_bValid = bState; }
	void Usage( int& nTextures, int& nMaterials );
	bool TexturesReady() const;
	void RegenerateTextures();
	bool ShouldRelease();


	// actually creates the internal material that references the textures (which need to be finalized before calling this)
	void Finalize();

private:
	void CreateProceduralMaterial( const char *pMaterialName, KeyValues *pKeyValues );
	void DestroyProceduralMaterial();

	CMaterialReference m_Material;
 	std::vector< ICompositeTexture * > m_pTextures;

	bool m_bValid;
	int m_nModelMaterialIndex;
	KeyValues *m_pVMTKeyValues;
	const char *m_szBaseMaterialName;

	static int m_nMaterialCount;
};
