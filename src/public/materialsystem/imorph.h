#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1999 Valve Corporation

// Purpose: Interface used to construct morph buffers

import std;
import ks.core.numeric;
import ks.math.compressed_vector;
import ks.math.vector;
import ks.platform;
#include "materialsystem/imaterial.h"
#include "materialsystem/itexture.h"
#include "materialsystem/MaterialSystemUtil.h"

//-----------------------------------------------------------------------------
// Single morph data
//-----------------------------------------------------------------------------
struct MorphVertexInfo_t
{
	int m_nVertexId;		// What vertex is this going to affect?
	int m_nMorphTargetId;	// What morph did it come from?
	Vector m_PositionDelta;	// Positional morph delta
	Vector m_NormalDelta;	// Normal morph delta
	float m_flWrinkleDelta;	// Wrinkle morph delta
	float m_flSpeed;
	float m_flSide;
};


//-----------------------------------------------------------------------------
// Morph weight data
//-----------------------------------------------------------------------------
enum MorphWeightType_t
{
	MORPH_WEIGHT = 0,
	MORPH_WEIGHT_LAGGED,
	MORPH_WEIGHT_STEREO,
	MORPH_WEIGHT_STEREO_LAGGED,

	MORPH_WEIGHT_COUNT,
};

struct MorphWeight_t
{
	float m_pWeight[MORPH_WEIGHT_COUNT];
};


//-----------------------------------------------------------------------------
// Interface to the morph
//-----------------------------------------------------------------------------
class CPixelWriter;
class IMaterial;
class IMatRenderContext;
class IMesh;
class IMorphMgrRenderContext;
class ITexture;
class IVTFTexture;

//-----------------------------------------------------------------------------
//
// Morph data class 
//
//-----------------------------------------------------------------------------
class IMorph
{
public:
	// Constructor, destructor
	IMorph();
	~IMorph();
	IMorph( const IMorph & ) = delete;
	IMorph &operator=( const IMorph & ) = delete;

	void Lock( float flFloatToFixedScale = 1.0f );
	void AddMorph( const MorphVertexInfo_t &info );
	void Unlock(  );

	void Init( MorphFormat_t format, const char *pDebugName );
	bool Bind( IMorphMgrRenderContext *pRenderContext );
	MorphFormat_t GetMorphFormat() const;

	// Other public methods
	bool RenderMorphWeights( IMatRenderContext *pRenderContext, int nRenderId, int nWeightCount, const MorphWeight_t* pWeights );
	void AccumulateMorph( int nRenderId );

private:
	// A list of all morphs affecting a particular vertex
	// Assume that consecutive morphs are stored under each other in V coordinates
	// both in the src texture and destination texture (which is the morph accumulation texture).
	struct MorphSegment_t
	{
		unsigned int m_nFirstSrc;
		unsigned short m_nFirstDest;
		unsigned short m_nCount;
	};

	struct MorphQuad_t
	{
		unsigned int m_nFirstSrc;
		unsigned short m_nFirstDest;
		unsigned short m_nCount;
		unsigned short m_nQuadIndex;
	};

	enum MorphTextureId_t
	{
		MORPH_TEXTURE_POS_NORMAL_DELTA = 0,
		MORPH_TEXTURE_SPEED_SIDE_MAP,

		MORPH_TEXTURE_COUNT
	};

	typedef void (IMorph::*MorphPixelWriter_t)( CPixelWriter &pixelWriter, int x, int y, const MorphVertexInfo_t &info );

	typedef std::vector< MorphSegment_t > MorphSegmentList_t;
	typedef std::vector< MorphQuad_t > MorphQuadList_t;

public:
	// Called by m_Regenerator
	void RegenerateTextureBits( ITexture *pTexture, IVTFTexture *pVTFTexture, Rect_t *pRect );

private:
	ITextureRegenerator m_Regenerator{ *this };

	// Packs all morph data in the dictionary into a vertex texture layout
	void PackMorphData( );

	// Builds the list of segments to render, returns total # of src texels to read from
	void BuildSegmentList( std::vector< MorphSegmentList_t > &morphSegments );

	// Builds the list of quads to render
	void BuildQuadList( const std::vector< MorphSegmentList_t > &morphSegments );

	// Computes the vertex texture width
	void ComputeTextureDimensions( const std::vector< MorphSegmentList_t > &morphSegments );

	// Writes a morph delta into the texture
	void WriteDeltaPositionNormalToTexture( CPixelWriter &pixelWriter, int x, int y, const MorphVertexInfo_t &info );
	void WriteSideSpeedToTexture( CPixelWriter &pixelWriter, int x, int y, const MorphVertexInfo_t &info );

	// Computes the morph target 4tuple count
	int Get4TupleCount( MorphFormat_t format ) const;

	// Cleans up vertex textures
	void CleanUp( );

	// Is the morph locked?
	bool IsLocked() const;

	// Creates a material for use to do the morph accumulation
	void CreateAccumulatorMaterial( int nMaterialIndex );

	// Renders to the morph accumulator texture
	void RenderMorphQuads( IMatRenderContext *pRenderContext, int nRenderId, int nTotalQuadCount, int nWeightCount, int *pWeightLookup, const MorphWeight_t* pWeights );

	// Displays static morph data statistics
	void DisplayMorphStats();

	// Dynamic stat data
	void ClearMorphStats();
	void AccumulateMorphStats( int nActiveMorphCount, int nQuadsRendered, int nTexelsRendered );
	void ReportMorphStats( );
	void HandleMorphStats( int nActiveMorphCount, int nQuadsRendered, int nTexelsRendered );

	// Computes morph texture size in bytes
	int ComputeMorphTextureSizeInBytes( ) const;

	// Counts the total number of vertices to place in the static mesh
	int CountStaticMeshVertices() const;

	// Determines mesh vertex format
	VertexFormat_t ComputeVertexFormat( IMaterial * pMaterial ) const;

	// Builds the list of quads to render
	void CreateStaticMesh();

	// Builds a list of non-zero morph targets
	int BuildNonZeroMorphList( int *pWeightIndices, int nWeightCount, const MorphWeight_t* pWeights );

	// Determines the total number of deltas
	int DetermineTotalDeltaCount( const std::vector< MorphSegmentList_t > &morphSegments ) const;

	// Binds the morph weight texture
	void BindMorphWeight( int nRenderId );

private:
	// Used to compile the morph data into a vertex texture
	class CVertexMorphDict
	{
	public:
		CVertexMorphDict();

		// Adds a morph to the dictionary
		void AddMorph( const MorphVertexInfo_t &info );

		// Sets up, cleans up the morph information
		void Setup( );
		void CleanUp();

		// Gets at morph info
		int MorphCount() const;
		int GetMorphTargetId( int nMorphTargetIndex ) const;
		int GetMorphVertexCount( int nMorphTargetIndex ) const;
		const MorphVertexInfo_t &GetMorphVertexInfo( int nMorphTargetIndex, int nIndex ) const;

		// Sorts deltas by destination vertex
		void SortDeltas();

	private:
		// A list of all vertices affecting a particular morph target; sorted by vertex by SortDeltas
		struct MorphVertexList_t
		{
			int m_nMorphTargetId;
			std::vector< MorphVertexInfo_t > m_MorphInfo;
		};

		// For each morph, store all target vertex indices 
		// List of all morphs affecting all vertices, used for constructing the morph only
		// Sorted by m_nMorphTargetId; morph target indices are positions in it.
		std::vector< MorphVertexList_t > m_MorphLists;
	};

	// Used when constructing the morph targets
	CVertexMorphDict m_MorphDict;
	bool m_bLocked;

	// The morph format
	MorphFormat_t m_Format;

	// The compiled vertex textures
	ITexture *m_pMorphTexture[MORPH_TEXTURE_COUNT];
	
	// The compiled vertex streams
	IMesh* m_pMorphBuffer;

	// Describes all morph line segments required to draw a particular morph
	std::vector< MorphQuadList_t > m_MorphQuads;
	std::vector< int > m_MorphTargetIdToQuadIndex;

	// Caches off the morph weights when in the middle of performing morph accumulation
	int m_nMaxMorphTargetCount;
	MorphWeight_t *m_pRenderMorphWeight;

	CMaterialReference m_MorphAccumulationMaterial;

	// Float->fixed scale
	float m_flFloatToFixedScale;

	// Morph input texture size
	int m_nTextureWidth;
	int m_nTextureHeight;

#ifdef _DEBUG
	std::string m_pDebugName;
#endif

	// Used to unique-ify morph texture names
	static int s_nUniqueId;
};



//-----------------------------------------------------------------------------
// Morph builders
//-----------------------------------------------------------------------------
class CMorphBuilder
{
public:
	CMorphBuilder();
	~CMorphBuilder();

	// Start building the morph
	void Begin( IMorph *pMorph, float flFloatToFixedScale = 1.0f );

	// End building the morph
	void End();

	void PositionDelta3fv( const float *pDelta );
	void PositionDelta3f( float dx, float dy, float dz );
	void PositionDelta3( const Vector &vec );

	void NormalDelta3fv( const float *pDelta );
	void NormalDelta3f( float dx, float dy, float dz );
	void NormalDelta3( const Vector &vec );

	void WrinkleDelta1f( float flWrinkle );

	// Both are 0-1 values indicating which morph target to use (for stereo morph targets)
	// and how much to blend between using lagged weights vs actual weights
	// Speed: 0 - use lagged, 1 - use actual
	void Speed1f( float flSpeed );
	void Side1f( float flSide );

	void AdvanceMorph( int nSourceVertex, int nMorphTargetId );

private:
	MorphVertexInfo_t m_Info;
	IMorph *m_pMorph;
};


//-----------------------------------------------------------------------------
// Constructor, destructor
//-----------------------------------------------------------------------------
inline CMorphBuilder::CMorphBuilder()
{
	m_pMorph = nullptr;
}

inline CMorphBuilder::~CMorphBuilder()
{
	// You forgot to call End()!
	contract_assert( !m_pMorph );
}


//-----------------------------------------------------------------------------
// Start building the morph
//-----------------------------------------------------------------------------
inline void CMorphBuilder::Begin( IMorph *pMorph, float flFloatToFixedScale )
{
	contract_assert( pMorph && !m_pMorph );
	m_pMorph = pMorph;
	m_pMorph->Lock( flFloatToFixedScale );

#ifdef _DEBUG
	m_Info.m_PositionDelta.Init( VEC_T_NAN, VEC_T_NAN, VEC_T_NAN );
	m_Info.m_NormalDelta.Init( VEC_T_NAN, VEC_T_NAN, VEC_T_NAN );
	m_Info.m_flWrinkleDelta = VEC_T_NAN;
	m_Info.m_flSpeed = VEC_T_NAN;
	m_Info.m_flSide = VEC_T_NAN;
#endif
}

// End building the morph
inline void CMorphBuilder::End()
{
	contract_assert( m_pMorph );
	m_pMorph->Unlock();
	m_pMorph = nullptr;
}


//-----------------------------------------------------------------------------
// Set position delta
//-----------------------------------------------------------------------------
inline void CMorphBuilder::PositionDelta3fv( const float *pDelta )
{
	contract_assert( m_pMorph );
	m_Info.m_PositionDelta.Init( pDelta[0], pDelta[1], pDelta[2] );
}

inline void CMorphBuilder::PositionDelta3f( float dx, float dy, float dz )
{
	contract_assert( m_pMorph );
	m_Info.m_PositionDelta.Init( dx, dy, dz );
}

inline void CMorphBuilder::PositionDelta3( const Vector &vec )
{
	contract_assert( m_pMorph );
	m_Info.m_PositionDelta = vec;
}


//-----------------------------------------------------------------------------
// Set normal delta
//-----------------------------------------------------------------------------
inline void CMorphBuilder::NormalDelta3fv( const float *pDelta )
{
	contract_assert( m_pMorph );
	m_Info.m_NormalDelta.Init( pDelta[0], pDelta[1], pDelta[2] );
}

inline void CMorphBuilder::NormalDelta3f( float dx, float dy, float dz )
{
	contract_assert( m_pMorph );
	m_Info.m_NormalDelta.Init( dx, dy, dz );
}

inline void CMorphBuilder::NormalDelta3( const Vector &vec )
{
	contract_assert( m_pMorph );
	m_Info.m_NormalDelta = vec;
}


//-----------------------------------------------------------------------------
// Set wrinkle delta
//-----------------------------------------------------------------------------
inline void CMorphBuilder::WrinkleDelta1f( float flWrinkle )
{
	contract_assert( m_pMorph );
	m_Info.m_flWrinkleDelta = flWrinkle;
}


//-----------------------------------------------------------------------------
// Set speed,side data
//-----------------------------------------------------------------------------
inline void CMorphBuilder::Speed1f( float flSpeed )
{
	contract_assert( m_pMorph );
	m_Info.m_flSpeed = flSpeed;
}

inline void CMorphBuilder::Side1f( float flSide )
{
	contract_assert( m_pMorph );
	m_Info.m_flSide = flSide;
}


//-----------------------------------------------------------------------------
// Advance morph
//-----------------------------------------------------------------------------
inline void CMorphBuilder::AdvanceMorph( int nSourceVertex, int nMorphTargetId )
{
	contract_assert( m_pMorph );

	m_Info.m_nVertexId = nSourceVertex;
	m_Info.m_nMorphTargetId = nMorphTargetId;

	m_pMorph->AddMorph( m_Info );

#ifdef _DEBUG
	m_Info.m_PositionDelta.Init( VEC_T_NAN, VEC_T_NAN, VEC_T_NAN );
	m_Info.m_NormalDelta.Init( VEC_T_NAN, VEC_T_NAN, VEC_T_NAN );
	m_Info.m_flWrinkleDelta = VEC_T_NAN;
	m_Info.m_flSpeed = VEC_T_NAN;
	m_Info.m_flSide = VEC_T_NAN;
#endif
}
