#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2013 Valve Corporation

// Purpose: Provide custom texture generation (compositing)

import std;
#include "materialsystem/MaterialSystemUtil.h"
#include "materialsystem/itexture.h"
#include "materialsystem/icompositetexturegenerator.h"
import ks.core.basetypes;
import ks.core.platform;
import ks.core.threadtools;
import ks.tier1.interfaces;
import ks.tier1.keyvalues;
import ks.tier1.refcount;

class ITexture;

//
// Render Targets for Custom Materials
//

class IMaterialSystem;
class IMaterialSystemHardwareConfig;

struct SCompositeTextureRTData_t
{
	const char* pName;
	int nSize;
	bool bSRGB;
	bool bAvailable;	// true if the RT was created and can be used.
	IVTFTexture *pScratch;
};

// this should match the s_compositeTextureRTData array in composite_texture.cpp
enum CompositeTextureRTSizes_t
{
	COMPOSITE_TEXTURE_RT_2048,
	COMPOSITE_TEXTURE_RT_1024,
	COMPOSITE_TEXTURE_RT_512,
	COMPOSITE_TEXTURE_RT_256,
	COMPOSITE_TEXTURE_RT_128,
	COMPOSITE_TEXTURE_RT_COUNT
};





//
// Composite Texture Generator
//
//  This is the class that the game talks to in order to make composite textures
//

class CCompositeTextureGenerator : public ICompositeTextureGenerator
{
public:
	CCompositeTextureGenerator( void );
	~CCompositeTextureGenerator( void );

	bool Init( void );
	void Shutdown( void );

	bool Process_Impl( void );
	bool ForceRegenerate_Impl( ICompositeTexture *pTexture );

private:
	std::vector< ICompositeTexture * > m_pCompositeTextures;
	std::vector< ICompositeTexture * > m_pPendingCompositeTextures;

	void DestroyTextures( void );

	void GenerateThread(); // never call this directly, it's running as another thread
	void CreateGenerateThread();
	void DestroyGenerateThread();

	std::deque< ICompositeTexture * > m_pGenerateQueue;
	std::recursive_mutex m_GenerateQueueMutex;
	ThreadHandle_t m_hGenerateThread;
	bool m_bGenerateThreadExit;

	CTextureReference m_CompositeTextureManagerRTs[COMPOSITE_TEXTURE_RT_COUNT]; 

	ITexture* m_pGunGrimeTexture;
	ITexture* m_pPaintWearTexture;
};
