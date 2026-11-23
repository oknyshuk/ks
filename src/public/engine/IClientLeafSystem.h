#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

// Purpose: This file contains code to allow us to associate client data with bsp leaves.

import ks.core.types;
import ks.platform;
import std;
#include "client_render_handle.h"
#include "engine/ivmodelinfo.h"




enum RenderableModelType_t
{
	RENDERABLE_MODEL_UNKNOWN_TYPE = -1,
	RENDERABLE_MODEL_ENTITY = 0,
	RENDERABLE_MODEL_STUDIOMDL,
	RENDERABLE_MODEL_STATIC_PROP,
	RENDERABLE_MODEL_BRUSH,
};


//-----------------------------------------------------------------------------
// The client leaf system
//-----------------------------------------------------------------------------
// The engine's view of the client's leaf system. The client's one implementation derives from it
// and passes std::type_identity< itself >; its methods of the same names (public, non-virtual)
// are then called through function pointers, so the engine (also the dedicated server, which has
// no client) links without the client and the class has no vtable.
class IClientLeafSystemEngine
{
public:
	// Adds and removes renderables from the leaf lists
	// CreateRenderableHandle stores the handle inside pRenderable.
	void CreateRenderableHandle( IClientRenderable* pRenderable, bool bRenderWithViewModels, RenderableTranslucencyType_t nType, RenderableModelType_t nModelType, uint32 nSplitscreenEnabled = 0xFFFFFFFF )
	{
		m_pfnCreateRenderableHandle( this, pRenderable, bRenderWithViewModels, nType, nModelType, nSplitscreenEnabled );
	}
	void RemoveRenderable( ClientRenderHandle_t handle ) { m_pfnRemoveRenderable( this, handle ); }
	void AddRenderableToLeaves( ClientRenderHandle_t renderable, int nLeafCount, unsigned short *pLeaves ) { m_pfnAddRenderableToLeaves( this, renderable, nLeafCount, pLeaves ); }
	void SetTranslucencyType( ClientRenderHandle_t handle, RenderableTranslucencyType_t nType ) { m_pfnSetTranslucencyType( this, handle, nType ); }
	void RenderInFastReflections( ClientRenderHandle_t handle, bool bRenderInFastReflections ) { m_pfnRenderInFastReflections( this, handle, bRenderInFastReflections ); }
	void DisableShadowDepthRendering( ClientRenderHandle_t handle, bool bDisable ) { m_pfnDisableShadowDepthRendering( this, handle, bDisable ); }
	void DisableCSMRendering( ClientRenderHandle_t handle, bool bDisable ) { m_pfnDisableCSMRendering( this, handle, bDisable ); }

protected:
	template < class T >
	explicit IClientLeafSystemEngine( std::type_identity< T > )
		: m_pfnCreateRenderableHandle( []( IClientLeafSystemEngine *p, IClientRenderable *pRenderable, bool bRenderWithViewModels, RenderableTranslucencyType_t nType, RenderableModelType_t nModelType, uint32 nSplitscreenEnabled )
			{ static_cast< T * >( p )->CreateRenderableHandle( pRenderable, bRenderWithViewModels, nType, nModelType, nSplitscreenEnabled ); } ),
		  m_pfnRemoveRenderable( []( IClientLeafSystemEngine *p, ClientRenderHandle_t handle ) { static_cast< T * >( p )->RemoveRenderable( handle ); } ),
		  m_pfnAddRenderableToLeaves( []( IClientLeafSystemEngine *p, ClientRenderHandle_t renderable, int nLeafCount, unsigned short *pLeaves ) { static_cast< T * >( p )->AddRenderableToLeaves( renderable, nLeafCount, pLeaves ); } ),
		  m_pfnSetTranslucencyType( []( IClientLeafSystemEngine *p, ClientRenderHandle_t handle, RenderableTranslucencyType_t nType ) { static_cast< T * >( p )->SetTranslucencyType( handle, nType ); } ),
		  m_pfnRenderInFastReflections( []( IClientLeafSystemEngine *p, ClientRenderHandle_t handle, bool b ) { static_cast< T * >( p )->RenderInFastReflections( handle, b ); } ),
		  m_pfnDisableShadowDepthRendering( []( IClientLeafSystemEngine *p, ClientRenderHandle_t handle, bool b ) { static_cast< T * >( p )->DisableShadowDepthRendering( handle, b ); } ),
		  m_pfnDisableCSMRendering( []( IClientLeafSystemEngine *p, ClientRenderHandle_t handle, bool b ) { static_cast< T * >( p )->DisableCSMRendering( handle, b ); } )
	{
	}

private:
	void ( *m_pfnCreateRenderableHandle )( IClientLeafSystemEngine *, IClientRenderable *, bool, RenderableTranslucencyType_t, RenderableModelType_t, uint32 );
	void ( *m_pfnRemoveRenderable )( IClientLeafSystemEngine *, ClientRenderHandle_t );
	void ( *m_pfnAddRenderableToLeaves )( IClientLeafSystemEngine *, ClientRenderHandle_t, int, unsigned short * );
	void ( *m_pfnSetTranslucencyType )( IClientLeafSystemEngine *, ClientRenderHandle_t, RenderableTranslucencyType_t );
	void ( *m_pfnRenderInFastReflections )( IClientLeafSystemEngine *, ClientRenderHandle_t, bool );
	void ( *m_pfnDisableShadowDepthRendering )( IClientLeafSystemEngine *, ClientRenderHandle_t, bool );
	void ( *m_pfnDisableCSMRendering )( IClientLeafSystemEngine *, ClientRenderHandle_t, bool );
};
