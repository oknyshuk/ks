#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

import std;
import ks.core.basetypes;
import ks.core.wchartypes;
import ks.math.compressed_vector;
import ks.math.vector;
import ks.math.vmatrix;
import ks.platform;

// render.h -- public interface to refresh functions

extern float r_blend; // Global blending factor for the current entity
extern float r_colormod[3]; // Global color modulation for the current entity
extern bool g_bIsBlendingOrModulating;

#ifndef DEDICATED
#include "cl_splitscreen.h" // ISplitScreen
#endif

//-----------------------------------------------------------------------------
// Current view
//-----------------------------------------------------------------------------
inline const Vector &CurrentViewOrigin()
{
	extern Vector g_CurrentViewOrigin;
#ifndef DEDICATED
	extern bool g_bCanAccessCurrentView;
	contract_assert( g_bCanAccessCurrentView );
	ASSERT_LOCAL_PLAYER_RESOLVABLE();
#endif
	return g_CurrentViewOrigin;
}

inline const Vector &CurrentViewForward()
{
	extern Vector g_CurrentViewForward;
	extern Vector g_CurrentViewOrigin;
#ifndef DEDICATED
	extern bool g_bCanAccessCurrentView;
	contract_assert( g_bCanAccessCurrentView );
	ASSERT_LOCAL_PLAYER_RESOLVABLE();
#endif
	return g_CurrentViewForward;
}

inline const Vector &CurrentViewRight()
{
	extern Vector g_CurrentViewRight;
#ifndef DEDICATED
	extern bool g_bCanAccessCurrentView;
	contract_assert( g_bCanAccessCurrentView );
	ASSERT_LOCAL_PLAYER_RESOLVABLE();
#endif
	return g_CurrentViewRight;
}

inline const Vector &CurrentViewUp()
{
	extern Vector g_CurrentViewUp;
#ifndef DEDICATED
	extern bool g_bCanAccessCurrentView;
	contract_assert( g_bCanAccessCurrentView );
	ASSERT_LOCAL_PLAYER_RESOLVABLE();
#endif
	return g_CurrentViewUp;
}


extern Vector g_MainViewOrigin[ MAX_SPLITSCREEN_CLIENTS ];
extern Vector g_MainViewForward[ MAX_SPLITSCREEN_CLIENTS ];
extern Vector g_MainViewRight[ MAX_SPLITSCREEN_CLIENTS ];
extern Vector g_MainViewUp[ MAX_SPLITSCREEN_CLIENTS ];

//-----------------------------------------------------------------------------
// Main view
//-----------------------------------------------------------------------------
inline const Vector &MainViewOrigin( int nSlot = -1 )
{
#ifdef DEDICATED
	nSlot = 0;
#else
	if ( nSlot == -1 )
	{
		ASSERT_LOCAL_PLAYER_RESOLVABLE();
		nSlot = GET_ACTIVE_SPLITSCREEN_SLOT();
	}
#endif
	return g_MainViewOrigin[ nSlot ];
}

inline const Vector &MainViewForward( int nSlot = -1 )
{
#ifdef DEDICATED
	nSlot = 0;
#else
	if ( nSlot == -1 )
	{
		ASSERT_LOCAL_PLAYER_RESOLVABLE();
		nSlot = GET_ACTIVE_SPLITSCREEN_SLOT();
	}
#endif
	return g_MainViewForward[ nSlot ];
}

inline const Vector &MainViewRight( int nSlot = -1 )
{
#ifdef DEDICATED
	nSlot = 0;
#else
	if ( nSlot == -1 )
	{
		ASSERT_LOCAL_PLAYER_RESOLVABLE();
		nSlot = GET_ACTIVE_SPLITSCREEN_SLOT();
	}
#endif
	return g_MainViewRight[ nSlot ];
}

inline const Vector &MainViewUp( int nSlot = -1 )
{
#ifdef DEDICATED
	nSlot = 0;
#else
	if ( nSlot == -1 )
	{
		ASSERT_LOCAL_PLAYER_RESOLVABLE();
		nSlot = GET_ACTIVE_SPLITSCREEN_SLOT();
	}
#endif
	return g_MainViewUp[ nSlot ];
}


void R_Init (void);
void R_LevelInit(void);
void R_LevelShutdown(void);

// Loads world geometry. Called when map changes or dx level changes
void R_LoadWorldGeometry( bool bDXChange = false );

#include "view_shared.h"
#include "ivrenderview.h"


class IRender
{
public:
	IRender( const IRender & ) = delete;
	IRender &operator=( const IRender & ) = delete;
	IRender();

	void FrameBegin( void );
	void FrameEnd( void );

	void ViewSetupVis( bool novis, int numorigins, const Vector origin[] );
	void ViewSetupVisEx( bool novis, int numorigins, const Vector origin[], unsigned int &returnFlags );

	void ViewEnd( void );

	void ViewDrawFade( byte *color, IMaterial* pMaterial, bool mapFullTextureToScreen = true );

	IWorldRenderList * CreateWorldList();
	void BuildWorldLists_Epilogue( IWorldRenderList *pList, WorldListInfo_t* pInfo, bool bShadowDepth );

	void BuildWorldLists( IWorldRenderList *pList, WorldListInfo_t* pInfo, int iForceViewLeaf, const VisOverrideData_t* pVisData, bool bShadowDepth, float *pWaterReflectionHeight );
	void DrawWorldLists( IMatRenderContext *pRenderContext, IWorldRenderList *pList, unsigned long flags, float waterZAdjust );

	void DrawSceneBegin( void );
	void DrawSceneEnd( void );

	// utility functions
	void ExtractMatrices( void );
	void ExtractFrustumPlanes( Frustum frustumPlanes );
	void OrthoExtractFrustumPlanes( Frustum frustumPlanes );
	void OverrideViewFrustum( Frustum custom );

	void SetViewport( int x, int y, int w, int h );
	// UNDONE: these are temporary functions that will end up on the other
	// side of this interface
	const Vector &ViewOrigin( );
	const QAngle &ViewAngles( );
	const CViewSetup &ViewGetCurrent( void );
	const VMatrix &ViewMatrix( void );
	const VMatrix &WorldToScreenMatrix( void );

	float	GetFramerate( void );
	float	GetZNear( void );
	float	GetZFar( void );

	// Query current fov and view model fov
	float	GetFov( void );
	float	GetFovY( void );
	float	GetFovViewmodel( void );

	bool	ClipTransform( const Vector& point, Vector* pClip );
	bool	ScreenTransform( const Vector& point, Vector* pScreen );

	void Push3DView( IMatRenderContext *pRenderContext, const CViewSetup &view, int nFlags, ITexture* pRenderTarget, Frustum frustumPlanes );
	void Push3DView( IMatRenderContext *pRenderContext, const CViewSetup &view, int nFlags, ITexture* pRenderTarget, Frustum frustumPlanes, ITexture* pDepthTexture );
	void Push2DView( IMatRenderContext *pRenderContext, const CViewSetup &view, int nFlags, ITexture* pRenderTarget, Frustum frustumPlanes );
	void PopView( IMatRenderContext *pRenderContext, Frustum frustumPlanes );
	void SetMainView( const Vector &vecOrigin, const QAngle &angles );

	void UpdateBrushModelLightmap( model_t *model, IClientRenderable *Renderable );
	void BeginUpdateLightmaps( void );
	void EndUpdateLightmaps( void );
	bool InLightmapUpdate( void ) const;

public:
	// Called when a particular view becomes active
	void OnViewActive( Frustum frustumPlanes );

	// Clear the view (assumes the render target has already been pushed)
	void ClearView( IMatRenderContext *pRenderContext, CViewSetup &view, int nFlags, ITexture* pRenderTarget, ITexture* pDepthTexture = nullptr );

	const CViewSetup &CurrentView() const;
	CViewSetup &CurrentView();

	// Stack of view info
	struct ViewStack_t
	{
		CViewSetup m_View;

		// matrices
		VMatrix	m_matrixView;
		VMatrix	m_matrixProjection;
		VMatrix	m_matrixWorldToScreen;

		bool m_bIs2DView;
		bool m_bNoDraw;
	};


	// Y field of view, calculated from X FOV and screen aspect ratio.
	float			m_yFOV;

	// timing
	float		m_framerate;

	float		m_zNear;
	float		m_zFar;
	
	// matrices
	VMatrix		m_matrixView;
	VMatrix		m_matrixProjection;
	VMatrix		m_matrixWorldToScreen;

	std::vector< ViewStack_t > m_ViewStack;
	int m_iLightmapUpdateDepth;
};

void R_PushDlights (void);

// UNDONE Remove this - pass this around to functions/systems that need it.
extern IRender *g_EngineRenderer;
