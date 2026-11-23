#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

import ks.core.basetypes;
import ks.core.types;
import ks.math.compressed_vector;
import ks.math.ssemath;
import ks.math.vector;
import ks.math.vector2d;
import ks.math.vmatrix;
import ks.platform;
import ks.simd;
import std;
import ks.tier1.slot_pool;
import ks.tier1.bidirectional_set;
#include "surfacehandle.h"
#include "MaterialBuckets.h"
#include "chain_pool.h"
#include "cmodel.h"
#include "materialsystem/imaterialsystem.h"

//-----------------------------------------------------------------------------
// forward declarations
//-----------------------------------------------------------------------------

class IMaterial;
struct model_t;
typedef unsigned short ModelInstanceHandle_t;
class IClientRenderable;
class ITexture;
struct FlashlightInstance_t;
struct FlashlightState_t;

// change this when the new version is incompatable with the old


//-----------------------------------------------------------------------------
// Flags for the creation method
//-----------------------------------------------------------------------------
enum ShadowFlags_t
{
	SHADOW_FLAGS_FLASHLIGHT				= (1 << 0),
	SHADOW_FLAGS_SHADOW					= (1 << 1),
	SHADOW_FLAGS_SIMPLE_PROJECTION		= (1 << 2),

	// Update this if you add flags
	SHADOW_FLAGS_LAST_FLAG				= SHADOW_FLAGS_SIMPLE_PROJECTION
};

inline constexpr auto SHADOW_FLAGS_PROJECTED_TEXTURE_TYPE_MASK = ( SHADOW_FLAGS_FLASHLIGHT | SHADOW_FLAGS_SHADOW | SHADOW_FLAGS_SIMPLE_PROJECTION );


//-----------------------------------------------------------------------------
//
// Shadow-related functionality exported by the engine
//
//-----------------------------------------------------------------------------


//-----------------------------------------------------------------------------
// This is a handle	to shadows, clients can create as many as they want
//-----------------------------------------------------------------------------
typedef unsigned short ShadowHandle_t;

enum
{
	SHADOW_HANDLE_INVALID = (ShadowHandle_t)~0
};


//-----------------------------------------------------------------------------
// Used for the creation Flags field of CreateShadow
//-----------------------------------------------------------------------------
enum ShadowCreateFlags_t
{
	SHADOW_CACHE_VERTS			= ( 1 << 0 ),
	SHADOW_FLASHLIGHT			= ( 1 << 1 ),
	SHADOW_SIMPLE_PROJECTION	= ( 1 << 2 ),
	SHADOW_ANY_SPLITSCREEN_SLOT = ( 1 << 3 ),

	SHADOW_LAST_FLAG = SHADOW_SIMPLE_PROJECTION,
};


//-----------------------------------------------------------------------------
// Information about a particular shadow
//-----------------------------------------------------------------------------
struct ShadowInfo_t
{
	// Transforms from world space into texture space of the shadow
	VMatrix		m_WorldToShadow;

	// The shadow should no longer be drawn once it's further than MaxDist
	// along z in shadow texture coordinates.
	float			m_FalloffOffset;
	float			m_MaxDist;
	float			m_FalloffAmount;	// how much to lighten the shadow maximally
	Vector2D		m_TexOrigin;
	Vector2D		m_TexSize;
	unsigned char	m_FalloffBias;
};

typedef void (*ShadowDrawCallbackFn_t)( void * );

//-----------------------------------------------------------------------------
// The engine's interface to the shadow manager
class IDispInfo;
class CMeshBuilder;
class IMatRenderContext;
struct mleaf_t;

//-----------------------------------------------------------------------------
// Handle to shadows on displacements
//-----------------------------------------------------------------------------
typedef unsigned short DispShadowHandle_t;

enum
{
	DISP_SHADOW_HANDLE_INVALID = (DispShadowHandle_t)~0
};

//-----------------------------------------------------------------------------
// Shadow decals are applied to a single surface
//-----------------------------------------------------------------------------
typedef unsigned short ShadowDecalHandle_t;

enum
{
	SHADOW_DECAL_HANDLE_INVALID = (ShadowDecalHandle_t)~0
};


//-----------------------------------------------------------------------------
// This structure contains the vertex information for shadows
//-----------------------------------------------------------------------------
struct ShadowVertex_t
{
	Vector	m_Position;
	Vector	m_ShadowSpaceTexCoord;
};

enum
{
	SHADOW_VERTEX_TEMP_COUNT = 48
};

//-----------------------------------------------------------------------------
// Used to clip the shadow decals
//-----------------------------------------------------------------------------
struct ShadowClipState_t
{
	int m_CurrVert;
	int	m_TempCount;
	int	m_ClipCount;
	ShadowVertex_t	m_pTempVertices[SHADOW_VERTEX_TEMP_COUNT];
	ShadowVertex_t*	__restrict__ m_ppClipVertices[2][SHADOW_VERTEX_TEMP_COUNT];
};


//-----------------------------------------------------------------------------
// This structure contains info to accelerate shadow darkness computation
//-----------------------------------------------------------------------------
struct ShadowDecalRenderInfo_t
{
	Vector2D m_vTexOrigin;
	Vector2D m_vTexSize;
	float m_flFalloffOffset;
	float m_flOOZFalloffDist;
	float m_flFalloffAmount;
	float m_flFalloffBias;
	Vector m_vShadowFalloffParams;	// params munged for use in the shader
};




//-----------------------------------------------------------------------------
class IShadowMgr
{
public:
	IShadowMgr();
	IShadowMgr( const IShadowMgr& ) = delete;
	IShadowMgr& operator=( const IShadowMgr& ) = delete;

	// Max number of vertices per shadow decal
	static constexpr int SHADOW_VERTEX_SMALL_CACHE_COUNT = 8;
	static constexpr int SHADOW_VERTEX_LARGE_CACHE_COUNT = 32;
	static constexpr int MAX_CLIP_PLANE_COUNT = 4;
	static constexpr int SURFACE_BOUNDS_CACHE_COUNT = 1024;
	// [smessick] Cache size for the shadow decals. This used to be on the stack.
	static constexpr int SHADOW_DECAL_CACHE_COUNT = 16*1024;
	static constexpr int MAX_SHADOW_DECAL_CACHE_COUNT = 64*1024;

	// Create, destroy shadows (see ShadowCreateFlags_t for creationFlags)
	ShadowHandle_t CreateShadow( IMaterial* pMaterial, IMaterial* pModelMaterial, void* pBindProxy, int creationFlags );
	void DestroyShadow( ShadowHandle_t handle );

	// Resets the shadow material (useful for shadow LOD.. doing blobby at distance) 
	void SetShadowMaterial( ShadowHandle_t handle, IMaterial* pMaterial, IMaterial* pModelMaterial, void* pBindProxy );

	// Shadow opacity
//	virtual void SetShadowOpacity( ShadowHandle_t handle, float alpha ) = 0;
//	virtual float GetShadowOpacity( ShadowHandle_t handle ) const = 0;

	// Project a shadow into the world
	// The two points specify the upper left coordinate and the lower-right
	// coordinate of the shadow specified in a shadow "viewplane". The
	// projection matrix is a shadow viewplane->world transformation,
	// and can be orthographic orperspective.

	// I expect that the client DLL will call this method any time the shadow
	// changes because the light changes, or because the entity casting the
	// shadow moves

	// Note that we can't really control the shadows from the engine because
	// the engine only knows about pevs, which don't exist on the client

	// The shadow matrix specifies a world-space transform for the shadow
	// the shadow is projected down the z direction, and the origin of the
	// shadow matrix is the origin of the projection ray. The size indicates
	// the shadow size measured in the space of the shadow matrix; the
	// shadow goes from +/- size.x/2 along the x axis of the shadow matrix
	// and +/- size.y/2 along the y axis of the shadow matrix.
	void ProjectShadow( ShadowHandle_t handle, const Vector &origin, 
		const Vector& projectionDir, const VMatrix& worldToShadow, const Vector2D& size,
		int nLeafCount, const int *pLeafList,
		float maxHeight, float falloffOffset, float falloffAmount, const Vector &vecCasterOrigin );

	void ProjectFlashlight( ShadowHandle_t handle, const VMatrix &worldToShadow, int nLeafCount, const int *pLeafList );

	// Gets at information about a particular shadow
	const ShadowInfo_t &GetInfo( ShadowHandle_t handle );

	const Frustum_t &GetFlashlightFrustum( ShadowHandle_t handle );

	// Methods related to shadows on brush models
	void AddShadowToBrushModel( ShadowHandle_t handle, 
		model_t* pModel, const Vector& origin, const QAngle& angles );

	// Removes all shadows from a brush model
	void RemoveAllShadowsFromBrushModel( model_t* pModel );

	// Sets the texture coordinate range for a shadow...
	void SetShadowTexCoord( ShadowHandle_t handle, float x, float y, float w, float h );

	// Methods related to shadows on studio models
	void AddShadowToModel( ShadowHandle_t shadow, ModelInstanceHandle_t instance );
	void RemoveAllShadowsFromModel( ModelInstanceHandle_t instance );

	// Set extra clip planes related to shadows...
	// These are used to prevent pokethru and back-casting
	void ClearExtraClipPlanes( ShadowHandle_t shadow );
	void AddExtraClipPlane( ShadowHandle_t shadow, const Vector& normal, float dist );

	// Allows us to disable particular shadows
	void EnableShadow( ShadowHandle_t shadow, bool bEnable );

	// Set the darkness falloff bias
	void SetFalloffBias( ShadowHandle_t shadow, unsigned char ucBias );

	// Update the state for a flashlight.
	void UpdateFlashlightState( ShadowHandle_t shadowHandle, const FlashlightState_t &lightState );

	void DrawFlashlightDepthTexture( );

	ShadowHandle_t CreateShadowEx( IMaterial* pMaterial, IMaterial* pModelMaterial, void* pBindProxy, int creationFlags, int nEntIndex );

	void SetFlashlightDepthTexture( ShadowHandle_t shadowHandle, ITexture *pFlashlightDepthTexture, unsigned char ucShadowStencilBit );

	const FlashlightState_t &GetFlashlightState( ShadowHandle_t handle );

	void SetFlashlightRenderState( ShadowHandle_t handle );

	void DrawVolumetrics();

	int GetNumShadowsOnModel( ModelInstanceHandle_t instance );
	int GetShadowsOnModel( ModelInstanceHandle_t instance, ShadowHandle_t* pShadowArray, bool bNormalShadows, bool bFlashlightShadows );

	void FlashlightDrawCallback( ShadowDrawCallbackFn_t pCallback, void *pData ); //used to draw each additive flashlight pass. The callback is called once per flashlight state for an additive pass.

	//Way for the client to determine which flashlight to use in single-pass modes. Does not actually enable the flashlight in any way.
	void SetSinglePassFlashlightRenderState( ShadowHandle_t handle );

	//Enable/Disable the flashlight state set with SetSinglePassFlashlightRenderState.
	void PushSinglePassFlashlightStateEnabled( bool bEnable );
	void PopSinglePassFlashlightStateEnabled( void );

	bool SinglePassFlashlightModeEnabled( void );

	// Determine a unique list of flashlights which hit at least one of the specified models
	// Accepts an instance count and an array of ModelInstanceHandle_ts.
	// Returns the number of FlashlightInstance_ts it's found that affect the models.
	// Also fills in a mask of which flashlights affect each ModelInstanceHandle_t
	// There can be at most MAX_FLASHLIGHTS_PER_INSTANCE_DRAW_CALL pFlashlights,
	// and the size of the pModelUsageMask array must be nInstanceCount.
	int SetupFlashlightRenderInstanceInfo( ShadowHandle_t *pUniqueFlashlights, uint32 *pModelUsageMask, int nUsageStride, int nInstanceCount, const ModelInstanceHandle_t *pInstance );

	// Returns the flashlight state for multiple flashlights
	void GetFlashlightRenderInfo( FlashlightInstance_t *pFlashlightState, int nCount, const ShadowHandle_t *pHandles );

	void RemoveAllDecalsFromShadow( ShadowHandle_t handle );

	void SkipShadowForEntity( int nEntIndex );

	//designed for portal usage. Recursive drawing leaves the scissor rect in a bad state for translucents
	void PushFlashlightScissorBounds( void );
	void PopFlashlightScissorBounds( void );

	// Disables projected shadows
	void DisableDropShadows();

	// Engine-internal
	void LevelInit( int nSurfCount );
	void LevelShutdown();

	// This surface has been rendered; and we'll want to render the shadows
	// on this surface
	void AddShadowsOnSurfaceToRenderList( ShadowDecalHandle_t decalHandle );

	// This will render all shadows that were previously added using
	// AddShadowsOnSurfaceToRenderList. If there's a model to world transform
	// for the shadow receiver, then send it in!
	// NOTE: This draws both shadows and projected textures.
	void RenderProjectedTextures( IMatRenderContext *pRenderContext, VMatrix const* pModelToWorld = 0 );

	// NOTE: This draws shadows
	void RenderShadows( IMatRenderContext *pRenderContext, VMatrix const* pModelToWorld = 0 );

	// NOTE: This draws flashlights
	void RenderFlashlights( bool bDoMasking, bool bDoSimpleProjections, VMatrix const* pModelToWorld = 0 );

	// Clears the list of shadows to render 
	void ClearShadowRenderList();

	// Projects + clips shadows
	// count + ppPosition describe an array of pointers to vertex positions
	// of the unclipped shadow
	// ppOutVertex is pointed to the head of an array of pointers to
	// clipped vertices the function returns the number of clipped vertices
	int ProjectAndClipVertices( ShadowHandle_t handle, int count, 
		Vector** ppPosition, ShadowVertex_t*** ppOutVertex );

	// Computes information for rendering
	void ComputeRenderInfo( ShadowDecalRenderInfo_t* pInfo, ShadowHandle_t handle ) const;

	// Shadow state...
	unsigned short InvalidShadowIndex( );
	void SetModelShadowState( ModelInstanceHandle_t instance );

	void SetNumWorldMaterialBuckets( int numMaterialSortBins );

	void DrawFlashlightDecals( IMatRenderContext *pRenderContext, int sortGroup, bool bDoMasking, float flFade = 1.0f );

	void DrawFlashlightDecalsOnSurfaceList( IMatRenderContext *pRenderContext, SurfaceHandle_t *pList, int listCount, bool bDoMasking );

	void DrawFlashlightOverlays( IMatRenderContext *pRenderContext, int nSortGroup, bool bDoMasking );


	void DrawFlashlightDecalsOnDisplacements( IMatRenderContext *pRenderContext, int sortGroup, IDispInfo **visibleDisps, int nVisibleDisps, bool bDoMasking );

	void SetFlashlightStencilMasks( bool bDoMasking );
	bool ModelHasShadows( ModelInstanceHandle_t instance );

	int ProjectAndClipVerticesEx( ShadowHandle_t handle, int count, 
		Vector** ppPosition, ShadowVertex_t*** ppOutVertex, ShadowClipState_t& clip );

	// Gets the first model associated with a shadow
	unsigned short& FirstModelInShadow( ShadowHandle_t h );

private:
	enum
	{
		SHADOW_DISABLED = (SHADOW_LAST_FLAG << 1),
	};

	typedef int ShadowSurfaceIndex_t;

	struct SurfaceBounds_t
	{
		fltx4 m_vecMins;
		fltx4 m_vecMaxs;
		Vector m_vecCenter;
		float m_flRadius;
		int m_nSurfaceIndex;
	};

	struct ShadowVertexSmallList_t
	{
		ShadowVertex_t	m_Verts[SHADOW_VERTEX_SMALL_CACHE_COUNT];
	};

	struct ShadowVertexLargeList_t
	{
		ShadowVertex_t	m_Verts[SHADOW_VERTEX_LARGE_CACHE_COUNT];
	};

	// A cache entries' worth of vertices....
	struct ShadowVertexCache_t
	{
		unsigned short	m_Count;
		ShadowHandle_t	m_Shadow;
		unsigned short	m_CachedVerts;
		ShadowVertex_t*	m_pVerts;
	};

	typedef unsigned short FlashlightHandle_t;

	// Shadow state
	struct Shadow_t : public ShadowInfo_t
	{
		Vector			m_ProjectionDir;
		IMaterial*		m_pMaterial;		// material for rendering surfaces
		IMaterial*		m_pModelMaterial;	// material for rendering models
		void*			m_pBindProxy;
		unsigned short	m_Flags;
		unsigned short	m_SortOrder;
		float			m_flSphereRadius;	// Radius of sphere surrounding the shadow
		Ray_t			m_Ray;				// NOTE: Ray needs to be on 16-byte boundaries.
		Vector			m_vecSphereCenter;	// Sphere surrounding the shadow

		FlashlightHandle_t m_FlashlightHandle;
		ITexture		  *m_pFlashlightDepthTexture;

		// Extra clip planes
		unsigned short	m_ClipPlaneCount;
		Vector			m_ClipPlane[MAX_CLIP_PLANE_COUNT];
		float			m_ClipDist[MAX_CLIP_PLANE_COUNT];
		
		// First shadow decal the shadow has
		ShadowSurfaceIndex_t m_FirstDecal;

		// First model the shadow is projected onto
		unsigned short	m_FirstModel;
		
		// Stencil bit used to mask this shadow
		unsigned char	m_ucShadowStencilBit;

		int				m_nEntIndex;
	};

	// Each surface has one of these, they reference the main shadow
	// projector and cached off shadow decals.
	struct ShadowDecal_t
	{
		SurfaceHandle_t		m_SurfID;
		ShadowSurfaceIndex_t m_ShadowListIndex;
		ShadowHandle_t		m_Shadow;
		DispShadowHandle_t	m_DispShadow;
		unsigned short		m_ShadowVerts;

		// This is a handle of the next shadow decal to be rendered
		ShadowDecalHandle_t	m_NextRender;
	};

	// This structure is used when building new shadow information
	struct ShadowBuildInfo_t
	{
		ShadowHandle_t	m_Shadow;
		Vector			m_RayStart;
		Vector			m_ProjectionDirection;
		Vector			m_vecSphereCenter;	// Sphere surrounding the shadow
		float			m_flSphereRadius;	// Radius of sphere surrounding the shadow
		const byte		*m_pVis;				// Vis from the ray start
	};

	// This structure contains rendering information
	struct ShadowRenderInfo_t
	{
		int		m_VertexCount;
		int		m_IndexCount;
		int		m_nMaxVertices;
		int		m_nMaxIndices;
		int		m_Count;
		int*	m_pCache;
		int		m_DispCount;
		const VMatrix* m_pModelToWorld;
		VMatrix m_WorldToModel;
		DispShadowHandle_t*	m_pDispCache;
	};

	// Structures used to assign sort order handles
	struct SortOrderInfo_t
	{
		intp	m_MaterialEnum;
		int	m_RefCount;
	};

	typedef void (*ShadowDebugFunc_t)( ShadowHandle_t shadowHandle, const Vector &vecCentroid );

	// m_FlashlightWorldMaterialBuckets is where surfaces are stored per flashlight each frame.
	typedef std::vector< FlashlightHandle_t > WorldMaterialBuckets_t;

#pragma pack(16)
	struct FlashlightInfo_t
	{
		Frustum_t m_Frustum;
		FlashlightState_t m_FlashlightState;
		unsigned short m_Shadow;
		CMaterialsBuckets<SurfaceHandle_t> m_MaterialBuckets;
		CMaterialsBuckets<SurfaceHandle_t> m_OccluderBuckets;

		int m_nSplitscreenOwner;
	};
#pragma pack()

	struct DispDecalWorkItem_t
	{
		ShadowDecalHandle_t h;
		bool bKeepShadow;
		int vertCount;
		int indexCount;
	};

	// Applies a flashlight to all surfaces in the leaf
	// Applies a projected texture to all surfaces in the leaf
	void AddShadowToLeaf( int leaf, ShadowBuildInfo_t* pBuild );
	void ApplyFlashlightToLeaf( const Shadow_t &shadow, mleaf_t* pLeaf, ShadowBuildInfo_t* pBuild );

	// Applies a shadow to all surfaces in the leaf
	void ApplyShadowToLeaf( const Shadow_t &shadow, mleaf_t* __restrict__ pLeaf, ShadowBuildInfo_t* __restrict__ pBuild );

	// These functions deal with creation of render sort ids
	void SetMaterial( Shadow_t& shadow, IMaterial* pMaterial, IMaterial* pModelMaterial, void* pBindProxy );
	void CleanupMaterial( Shadow_t& shadow );

	// These functions add/remove shadow decals to surfaces
	ShadowDecalHandle_t AddShadowDecalToSurface( SurfaceHandle_t surfID, ShadowHandle_t handle );
	void RemoveShadowDecalFromSurface( SurfaceHandle_t surfID, ShadowDecalHandle_t decalHandle );

	// Adds the surface to the list for this shadow
	bool AddDecalToShadowList( ShadowHandle_t handle, ShadowDecalHandle_t decalHandle );

	// Removes the shadow to the list of surfaces
	void RemoveDecalFromShadowList( ShadowHandle_t handle, ShadowDecalHandle_t decalHandle );

	// These functions hook/unhook shadows up to surfaces + vice versa
	int ProjectAndClipVertices( const Shadow_t& shadow, const VMatrix& worldToShadow, 
		const VMatrix *pWorldToModel, int count, Vector** ppPosition, ShadowVertex_t*** ppOutVertex, ShadowClipState_t& clip );
	void AddSurfaceToShadow( ShadowHandle_t handle, SurfaceHandle_t surfID );
	void RemoveSurfaceFromShadow( ShadowHandle_t handle, SurfaceHandle_t surfID );
	void RemoveAllSurfacesFromShadow( ShadowHandle_t handle );
	void RemoveAllShadowsFromSurface( SurfaceHandle_t surfID );

	// Deals with model shadow management
	void RemoveAllModelsFromShadow( ShadowHandle_t handle );

	// Applies the shadow to a surface
	void ApplyShadowToSurface( ShadowBuildInfo_t& build, SurfaceHandle_t surfID );

	// Applies the shadow to a displacement
	void ApplyShadowToDisplacement( ShadowBuildInfo_t& build, IDispInfo *pDispInfo, bool bIsFlashlight );

	// Renders shadows that all share a material enumeration
	void RenderShadowList( IMatRenderContext *pRenderContext, ShadowDecalHandle_t decalHandle, const VMatrix* pModelToWorld );

	// Should we cache vertices?
	bool ShouldCacheVertices( const ShadowDecal_t& decal );

	// Generates a list displacement shadow vertices to render
	bool GenerateDispShadowRenderInfo( ShadowDecal_t& decal, ShadowRenderInfo_t& info );

	// Generates a list shadow vertices to render
	bool GenerateNormalShadowRenderInfo( IMatRenderContext *pRenderContext, ShadowDecal_t& decal, ShadowRenderInfo_t& info );

	// Adds normal shadows to the mesh builder
	int AddNormalShadowsToMeshBuilder( CMeshBuilder& meshBuilder, ShadowRenderInfo_t& info );

	// Adds displacement shadows to the mesh builder
	int AddDisplacementShadowsToMeshBuilder( CMeshBuilder& meshBuilder, 
									ShadowRenderInfo_t& info, int baseIndex );

	// Does the actual work of computing shadow vertices
	bool ComputeShadowVertices( ShadowDecal_t& decal, const VMatrix* pModelToWorld, const VMatrix* pWorldToModel, ShadowVertexCache_t* pVertexCache );

	// Project vertices into shadow space
	bool ProjectVerticesIntoShadowSpace( const VMatrix * __restrict__ modelToShadow, 
		float maxDist, int count, Vector** __restrict__ ppPosition, ShadowClipState_t& clip );

	// Copies vertex info from the clipped vertices
	void CopyClippedVertices( int count, ShadowVertex_t** ppSrcVert, ShadowVertex_t* pDstVert, const Vector &vToAdd );

	// Allocate, free vertices
	ShadowVertex_t* AllocateVertices( ShadowVertexCache_t& cache, int count );
	void FreeVertices( ShadowVertexCache_t& cache );

	// Gets at cache entry...
	ShadowVertex_t* GetCachedVerts( const ShadowVertexCache_t& cache );

	// Clears out vertices in the temporary cache
	void ClearTempCache( );

	// Renders debugging information
	void RenderDebuggingInfo( const ShadowRenderInfo_t &info, ShadowDebugFunc_t func );

	// Methods for dealing with world material buckets for flashlights.
	void ClearAllFlashlightMaterialBuckets( void );
	void AddSurfaceToFlashlightMaterialBuckets( ShadowHandle_t handle, SurfaceHandle_t surfID );
	void AllocFlashlightMaterialBuckets( FlashlightHandle_t flashlightID );

	void SetStencilAndScissor( IMatRenderContext *pRenderContext, FlashlightInfo_t &flashlightInfo, bool bUseStencil );

	void EnableStencilAndScissorMasking( IMatRenderContext *pRenderContext, const FlashlightInfo_t &flashlightInfo, bool bDoMasking );

	void DisableStencilAndScissorMasking( IMatRenderContext *pRenderContext, const FlashlightInfo_t &flashlightInfo, bool bDoMasking );

	// Generates a list shadow vertices to render
	void GenerateShadowRenderInfo( IMatRenderContext *pRenderContext, ShadowDecalHandle_t decalHandle, ShadowRenderInfo_t& info );
	void GenerateShadowRenderInfoThreaded( IMatRenderContext *pRenderContext, ShadowDecalHandle_t decalHandle, ShadowRenderInfo_t& info );

	void ProcessDispDecalWorkItem( DispDecalWorkItem_t& wi );

	// Methods related to the surface bounds cache
	void ComputeSurfaceBounds( SurfaceBounds_t* pBounds, SurfaceHandle_t nSurfID );
	const SurfaceBounds_t* GetSurfaceBounds( SurfaceHandle_t nSurfID );
	bool IsShadowNearSurface( ShadowHandle_t h, SurfaceHandle_t nSurfID, const VMatrix* pModelToWorld, const VMatrix* pWorldToModel );

	// List of all shadows (one per cast shadow)
	// Align it so the Ray in the Shadow_t is aligned
	ks::slot_pool< Shadow_t, ShadowHandle_t > m_Shadows;
	
	// List of all shadow decals (one per surface hit by a shadow), chained per surface (MSurf_ShadowDecals)
	ks::chain_pool< ShadowDecal_t, ShadowDecalHandle_t > m_ShadowDecals;

	// List of all shadow decals associated with a particular shadow, chained per shadow (Shadow_t::m_FirstDecal)
	ks::chain_pool< ShadowDecalHandle_t, ShadowSurfaceIndex_t > m_ShadowSurfaces;

	// List of queued decals waiting to be rendered....
	std::vector< ShadowDecalHandle_t >	m_RenderQueue;

	// Used to assign sort order handles (they index m_RenderQueue)
	ks::slot_pool< SortOrderInfo_t, unsigned short >	m_SortOrderIds;

	// A cache of shadow vertex data...
	ks::slot_pool< ShadowVertexCache_t, unsigned short >	m_VertexCache;

	// This is temporary, not saved off....
	std::vector< ShadowVertexCache_t >	m_TempVertexCache;

	// Vertex data
	ks::slot_pool< ShadowVertexSmallList_t, unsigned short >	m_SmallVertexList;
	ks::slot_pool< ShadowVertexLargeList_t, unsigned short >	m_LargeVertexList;

	// Model-shadow association
	ks::bidirectional_set< ModelInstanceHandle_t, ShadowHandle_t, unsigned short >	m_ShadowsOnModels;

	// Cache of information for surface bounds; full, it recycles the oldest entry (FIFO ring)
	typedef unsigned short SurfaceBoundsCacheIndex_t;
	static constexpr SurfaceBoundsCacheIndex_t SURFACE_BOUNDS_INVALID = 0xFFFF;
	std::array< SurfaceBounds_t, SURFACE_BOUNDS_CACHE_COUNT > m_SurfaceBoundsCache;
	int m_nSurfaceBoundsCount;	// Entries in use
	int m_nSurfaceBoundsNext;	// Next entry to fill once full
	SurfaceBoundsCacheIndex_t *m_pSurfaceBounds;

	// The number of decals we're gonna need to render
	int	m_DecalsToRender;

	// Walked in creation order; handles are stored in Shadow_t::m_FlashlightHandle
	ks::linked_slot_pool< FlashlightInfo_t, FlashlightHandle_t > m_FlashlightStates;
	int m_NumWorldMaterialBuckets;
	bool m_bInitialized;

	//=============================================================================
	// HPE_BEGIN:
	// [smessick] These used to be dynamically allocated on the stack.
	//=============================================================================
	std::vector<int> m_ShadowDecalCache;
	std::vector<DispShadowHandle_t> m_DispShadowDecalCache;
	//=============================================================================
	// HPE_END
	//=============================================================================
	
	ShadowHandle_t	m_hSinglePassFlashlightState;
	bool			m_bSinglePassFlashlightStateEnabled;
	bool			m_bShadowsDisabled;
	std::vector<bool> m_bStack_SinglePassFlashlightStateEnabled;

	int m_nSkipShadowForEntIndex;

	struct FlashLightScissorStateBackup_t
	{
		int m_nLeft;
		int m_nTop;
		int m_nRight;
		int m_nBottom;
		bool m_bScissor;
	};

	std::vector< FlashLightScissorStateBackup_t > m_ScissorStateBackups;
	std::vector< int > m_ScissorStateEntryStart;

};
