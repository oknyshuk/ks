#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

// Purpose: Model loading / unloading interface

#include "overlay_handles.h"
#include "gl_model_private.h"
#include "chain_pool.h"
#include "ivrenderview.h"
#include "materialsystem/imesh.h"
import ks.core.basetypes;
import ks.math.mathlib;
import ks.math.vector;
import ks.math.vector2d;
import ks.tier1.slot_pool;
import std;

class IMatRenderContext;
class IMaterial;
class IMesh;
class CMeshReader;

//-----------------------------------------------------------------------------
// Structures used to represent the overlay
//-----------------------------------------------------------------------------
enum
{
	NUM_OVERLAY_TEXCOORDS = 2,
};

struct overlayvert_t
{
	Vector		pos;
	Vector		normal;
	Vector2D	texCoord[NUM_OVERLAY_TEXCOORDS];	// texcoord 0 = the mapped tex coord from worldcraft
													// texcoord 1 is used for alpha and maps the whole texture into the whole overlay
	Vector2D	tmpDispUV;

	float		lightCoord[2];
	int			packedColor;

	overlayvert_t()
	{
		pos.Init();
		normal.Init();
		texCoord[0].Init();
		texCoord[1].Init();
		tmpDispUV.Init();
		lightCoord[0] = lightCoord[1] = 0.0f;
		packedColor = 0xFFFFFFFF;
	}
};

struct moverlayfragment_t
{
	int						m_nRenderFrameID;	// So we only render a fragment once a frame!
	SurfaceHandle_t			m_SurfId;			// Surface Id
	int						m_iOverlay;			// Overlay Id
	OverlayFragmentHandle_t	m_hNextRender;
	unsigned short			m_nMaterialSortID;
	std::vector< overlayvert_t >	m_aPrimVerts;
	float					decalOffset;
	int						m_iMesh;			// Mesh Id
	int						m_nVertexBufferIndex;
	bool					m_bFaded;
};

// this draws in the unlit pass
constexpr auto FOVERLAY_DRAW_UNLIT = 0x0001;

struct moverlay_t
{
	int				m_nId;
	short			m_nTexInfo;
	short			m_nRenderOrder;	// 0 - MAX_OVERLAY_RENDER_ORDERS
	OverlayFragmentList_t m_hFirstFragment;
	unsigned short	m_nFlags;
	std::vector< SurfaceHandle_t >	m_aFaces;
	float			m_flU[2];
	float			m_flV[2];
	Vector			m_vecUVPoints[4];
	Vector			m_vecOrigin;
	Vector			m_vecBasis[3];		// 0 = u, 1 = v, 2 = normal
	void			*m_pBindProxy;		// client renderable for an overlay's material proxy to bind to
	float			m_flFadeDistMinSq;	// Distance from the overlay's origin at which we start fading (-1 = use max dist)
	float			m_flFadeDistMaxSq;	// Distance from the overlay's origin at which we fade out completely
	float			m_flInvFadeRangeSq;	// Precomputed 1.0f / ( m_flFadeDistMaxSq - m_flFadeDistMinSq )
	float			m_flRadius;			// max distance of an overlay vertex from the origin
	byte			m_nMinCPULevel;
	byte			m_nMaxCPULevel;
	byte			m_nMinGPULevel;
	byte			m_nMaxGPULevel;

	// TODO: Probably want to clear out some other stuff, but this is the only add for now!
	moverlay_t()
	{
		m_nMinCPULevel = 0;
		m_nMaxCPULevel = 0;
		m_nMinGPULevel = 0;
		m_nMaxGPULevel = 0;
	}

	bool ShouldDraw( int nCPULevel, int nGPULevel )
	{
		bool bDraw = true;
		if ( m_nMinCPULevel != 0 )
		{
			bDraw = nCPULevel >= ( m_nMinCPULevel - 1 );
		}

		if ( bDraw && m_nMaxCPULevel != 0 )
		{
			bDraw = nCPULevel <= ( m_nMaxCPULevel - 1 );
		}

		if ( bDraw && m_nMinGPULevel != 0 )
		{
			bDraw = nGPULevel >= ( m_nMinGPULevel - 1 );
		}

		if ( bDraw && m_nMaxGPULevel != 0 )
		{
			bDraw = nGPULevel <= ( m_nMaxGPULevel - 1 );
		}

		return bDraw;
	}
};

//=============================================================================
//
// Overlay Manager Interface
//
class IOverlayMgr
{
public:
	IOverlayMgr();
	~IOverlayMgr();
	IOverlayMgr( const IOverlayMgr& ) = delete;
	IOverlayMgr& operator=( const IOverlayMgr& ) = delete;

	// Memory allocation/de-allocation.
	bool	LoadOverlays( );
	void	UnloadOverlays( );

	void	CreateFragments( void );

	void	ReSortMaterials( void );

	// Drawing
	// clears all
	void	ClearRenderLists();
	// clears a particular sort group
	void	ClearRenderLists( int nSortGroup );
	void	AddFragmentListToRenderList( int nSortGroup, OverlayFragmentHandle_t iFragment, bool bDisp );
	void	RenderOverlays( IMatRenderContext *pRenderContext, int nSortGroup );

	// Sets the client renderable for an overlay's material proxy to bind to
	void	SetOverlayBindProxy( int iOverlayID, void *pBindProxy );

	void	UpdateOverlayRenderLevels( int nCPULevel, int nGPULevel );
	void	RenderAllUnlitOverlays( IMatRenderContext *pRenderContext, int nSortGroup );

private:
	typedef std::vector< moverlayfragment_t* > OverlayFragmentVector_t;

	void				RenderOverlaysBatch( IMatRenderContext *pRenderContext, int nSortGroup );

	// Create, destroy material sort order ids...
	int					GetMaterialSortID( IMaterial* pMaterial, int nLightmapPage );
	void				CleanupMaterial( unsigned short nSortOrder );

	moverlay_t			*GetOverlay( int iOverlay );
	moverlayfragment_t	*GetOverlayFragment( OverlayFragmentHandle_t iFragment );

	// Surfaces
	void				Surf_CreateFragments( moverlay_t *pOverlay, SurfaceHandle_t surfID );
	bool				Surf_PreClipFragment( moverlay_t *pOverlay, moverlayfragment_t &overlayFrag, SurfaceHandle_t surfID, moverlayfragment_t &surfaceFrag );
	void				Surf_PostClipFragment( moverlay_t *pOverlay, moverlayfragment_t &overlayFrag, SurfaceHandle_t surfID );
	void				Surf_ClipFragment( moverlay_t *pOverlay, moverlayfragment_t &overlayFrag, SurfaceHandle_t surfID, moverlayfragment_t &surfaceFrag );

	// Displacements
	void				Disp_CreateFragments( moverlay_t *pOverlay, SurfaceHandle_t surfID );
	bool				Disp_PreClipFragment( moverlay_t *pOverlay, OverlayFragmentVector_t &aDispFragments, SurfaceHandle_t surfID );
	void				Disp_PostClipFragment( IDispInfo *pDisp, CMeshReader *pReader, moverlay_t *pOverlay, OverlayFragmentVector_t &aDispFragments, SurfaceHandle_t surfID );
	void				Disp_ClipFragment( IDispInfo *pDisp, OverlayFragmentVector_t &aDispFragments );
	void				Disp_DoClip( IDispInfo *pDisp, OverlayFragmentVector_t &aCurrentFragments, cplane_t &clipPlane, 
									 float clipDistStart, int nInterval, int nLoopStart, int nLoopEnd, int nLoopInc );

	// Utility
	OverlayFragmentHandle_t AddFragmentToFragmentList( int nSize );
	OverlayFragmentHandle_t AddFragmentToFragmentList( moverlayfragment_t *pSrc );

	bool FadeOverlayFragmentGlobal( moverlayfragment_t *pFragment );
	bool FadeOverlayFragment( moverlay_t *pOverlay, moverlayfragment_t *pFragment );

	moverlayfragment_t *CreateTempFragment( int nSize );
	moverlayfragment_t *CopyTempFragment( moverlayfragment_t *pSrc );
	void				DestroyTempFragment( moverlayfragment_t *pFragment );

	void				BuildClipPlanes( SurfaceHandle_t surfID, moverlayfragment_t &surfaceFrag, const Vector &vecBasisNormal, std::vector< cplane_t > &m_ClipPlanes );
	void				DoClipFragment( moverlayfragment_t *pFragment, cplane_t *pClipPlane, moverlayfragment_t **ppFront, moverlayfragment_t **ppBack );

	void				InitTexCoords( moverlay_t *pOverlay, moverlayfragment_t &overlayFrag );

	void				BuildStaticBuffers();
	void				DestroyStaticBuffers();
	int					FindOrdAddMesh( IMaterial* pMaterial, int vertCount );

	void				DrawBatches( IMatRenderContext *pRenderContext, IMesh* pIndices, bool bWireframe );
	void				DrawFadedFragments( IMatRenderContext *pRenderContext, int nSortGroup, bool bWireframe );

	enum
	{
		RENDER_QUEUE_INVALID = 0xFFFF
	};
	
	// Structures used to assign sort order handles
	struct RenderQueueInfo_t
	{
		OverlayFragmentHandle_t m_hFirstFragment;
		unsigned short m_nNextRenderQueue;	// Index of next queue that has stuff to render
		unsigned short m_nVertexCount;
		unsigned short m_nIndexCount;
	};

	struct RenderQueueHead_t
	{
		IMaterial *m_pMaterial;
		int m_nLightmapPage;

		RenderQueueInfo_t m_Queue[MAX_MAT_SORT_GROUPS];

		unsigned short m_nRefCount;
	};

	struct RenderBatch_t
	{
		int				m_iMesh;
		unsigned short	m_nFirstIndex;
		unsigned short	m_nNumIndex;
		IMaterial *		m_pMaterial;
		void *			m_pBindProxy;
		int				m_nLightmapPage;

		RenderBatch_t() : m_iMesh(0), m_nFirstIndex(0), m_nNumIndex(0), m_pMaterial(nullptr), m_pBindProxy(nullptr), m_nLightmapPage(0)
		{}
	};

	struct RenderMesh_t
	{
		IMesh*			m_pMesh;
		IMaterial *		m_pMaterial;
		int				m_nVertCount;
		VertexFormat_t	m_VertexFormat;
	};

	// First render queue to render
	unsigned short m_nFirstRenderQueue[MAX_MAT_SORT_GROUPS];

	// Used to assign sort order handles (moverlayfragment_t::m_nMaterialSortID)
	ks::slot_pool< RenderQueueHead_t, unsigned short > m_RenderQueue;

	// All overlays
	std::vector< moverlay_t > m_aOverlays;

	// List of all overlay fragments. Chains link the fragments on a *surface* (MSurf_OverlayFragmentList)
	ks::chain_pool< moverlayfragment_t, OverlayFragmentHandle_t > m_aFragments;

	// Used to find all fragments associated with a particular overlay (moverlay_t::m_hFirstFragment)
	ks::chain_pool< OverlayFragmentHandle_t, OverlayFragmentList_t > m_OverlayFragments;

	// list of batches used to render overlays - static VB and dynamic IB
	std::vector< RenderBatch_t > m_RenderBatchList;

	// list of faded fragments - dynamic VB and dynamic IB
	std::vector< OverlayFragmentHandle_t > m_RenderFadedFragments;

	// List of static VB
	std::vector< RenderMesh_t > m_RenderMeshes;

	// Fade parameters.
	float m_flFadeMin2;
	float m_flFadeMax2;
	float m_flFadeDelta2;

	// Cache the gpu/cpu levels.
	int	  m_nCPULevel;
	int	  m_nGPULevel;
};


//-----------------------------------------------------------------------------
// Overlay manager singleton
//-----------------------------------------------------------------------------
IOverlayMgr *OverlayMgr();
