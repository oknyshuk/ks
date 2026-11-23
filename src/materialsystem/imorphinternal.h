#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2004 Valve Corporation

#include "materialsystem/imorph.h"
#include "shaderapi/shareddefs.h"
#include "materialsystem/imaterialsystem.h"
import ks.math.compressed_vector;
import ks.math.vector2d;

//-----------------------------------------------------------------------------
// Forward declarations
//-----------------------------------------------------------------------------
class ITexture;
class IMaterial;
class IMatRenderContext;


//-----------------------------------------------------------------------------
// Render context for morphs
//-----------------------------------------------------------------------------
class IMorphMgrRenderContext
{
public:
};


//-----------------------------------------------------------------------------
// Morph manager class
//-----------------------------------------------------------------------------
class IMorphMgr
{
public:
	IMorphMgr();
	IMorphMgr( const IMorphMgr & ) = delete;
	IMorphMgr &operator=( const IMorphMgr & ) = delete;

	// Allocate,free scratch textures + materials
	bool ShouldAllocateScratchTextures();
	void AllocateScratchTextures();
	void FreeScratchTextures();
	void AllocateMaterials();
	void FreeMaterials();

	// Returns the morph accumulator scratch texture
	ITexture *MorphAccumulator();
	ITexture *MorphWeights();

	// Class factory
	IMorph *CreateMorph();
	void DestroyMorph( IMorph *pMorphData );

	// Max morphs between Begin/End
	int MaxHWMorphBatchCount() const;

	// Begin, end morph accumulation phase
	void BeginMorphAccumulation( IMorphMgrRenderContext *pRenderContext );
	void EndMorphAccumulation( IMorphMgrRenderContext *pRenderContext );

	// Accumulate a morph
	void AccumulateMorph( IMorphMgrRenderContext *pRenderContext, IMorph* pMorph, int nMorphCount, const MorphWeight_t* pWeights );

	// Advances frame count (for debugging)
	void AdvanceFrame();

	// Returns the location of a particular vertex in the morph accumulator
	bool GetMorphAccumulatorTexCoord( IMorphMgrRenderContext *pRenderContext, Vector2D *pTexCoord, IMorph *pMorph, int nVertex );

	// Allocate, free morph mgr render context data.
	IMorphMgrRenderContext *AllocateRenderContext();
	void FreeRenderContext( IMorphMgrRenderContext *pRenderContext );

	// Other public methods
public:
	// Computes texel offsets for the upper corner of the morph accumulator for a particular block
	void ComputeAccumulatorSubrect( int *pXOffset, int *pYOffset, int *pWidth, int *pHeight, int nMorphAccumBlockId );
	void GetAccumulatorSubrectDimensions( int *pWidth, int *pHeight );
	int GetAccumulator4TupleCount() const;

	// Computes texel offsets for the upper corner of the morph weight texture for a particular block
	void ComputeWeightSubrect( int *pXOffset, int *pYOffset, int *pWidth, int *pHeight, int nMorphAccumBlockId );

	// Used to compute stats of memory used
	void RegisterMorphSizeInBytes( int nSizeInBytes );
	int GetTotalMemoryUsage() const;

	// Are we using the constant register method?
	bool IsUsingConstantRegisters() const { return m_bUsingConstantRegisters; }

private:
	// Displays 32bit float texture data
	void Display32FTextureData( float *pBuf, int nTexelID, int *pSubRect, ITexture *pTexture, int n4TupleCount );

	// A debugging utility to display the morph accumulator
	void DebugMorphAccumulator( IMatRenderContext *pRenderContext );

	// A debugging utility to display the morph weights
	void DebugMorphWeights( IMatRenderContext *pRenderContext );

	// Draws the morph accumulator + morph weights
	void DrawMorphTempTexture( IMatRenderContext *pRenderContext, IMaterial *pMaterial, ITexture *pTexture );

private:
	enum
	{
		MAX_MORPH_ACCUMULATOR_VERTICES = 32768,
		MORPH_ACCUMULATOR_4TUPLES = 2,	// 1 for pos + wrinkle, 1 for normal
	};

	int m_nAccumulatorWidth;
	int m_nAccumulatorHeight;
	int m_nSubrectVerticalCount;
	int m_nWeightWidth;
	int m_nWeightHeight;
	int m_nFrameCount;
	int m_nTotalMorphSizeInBytes;
	IMaterial *m_pPrevMaterial;
	void *m_pPrevProxy;
	int m_nPrevBoneCount;
	MaterialHeightClipMode_t m_nPrevClipMode;
	bool m_bPrevClippingEnabled;
	bool m_bUsingConstantRegisters;
	bool m_bFlashlightMode;

	ITexture *m_pMorphAccumTexture;
	ITexture *m_pMorphWeightTexture;
	IMaterial *m_pVisualizeMorphAccum;
	IMaterial *m_pVisualizeMorphWeight;
	IMaterial *m_pRenderMorphWeight; 
};

extern IMorphMgr *g_pMorphMgr;
