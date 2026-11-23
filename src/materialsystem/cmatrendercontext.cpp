// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) Valve Corporation

import std;
import std.compat;


import ks.core.basetypes;
import ks.core.dbg;
import ks.core.mem;
import ks.core.platform;
import ks.core.types;
import ks.core.vprof;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.polyhedron;
import ks.math.ssemath;
import ks.math.vector;
import ks.math.vector2d;
import ks.math.vector4d;
import ks.math.vmatrix;
import ks.platform;
import ks.tier1.exprevaluator;
import ks.tier1.iappsystem;
import ks.tier1.interfaces;
import ks.tier1.memstack;
import ks.tier1.strtools;

#include "tier2/tier2.h"
#include "bitmap/imageformat.h"
#include "bitmap/tgawriter.h"
#include "bitmap/tgaloader.h"
#include "datacache/idatacache.h"
#include "filesystem.h"
#include "pixelwriter.h"

#include "materialsystem_global.h"
#include "materialsystem/imaterialvar.h"
#include "materialsystem/imesh.h"
#include "materialsystem/IColorCorrection.h"

#include "imaterialinternal.h"
#include "imaterialsysteminternal.h"


#include "cmatrendercontext.h"
#include "tier2/renderutils.h"
#include "tier2/fileutils.h"
#include "cmaterialsystem.h"
#include "occlusionquerymgr.h"
#include "texturemanager.h"
#include "IHardwareConfigInternal.h"

//#include "glmgr/glmdebug.h"

//-----------------------------------------------------------------------------

// FIXME: right now, always keeping shader API in sync, because debug overlays don't seem to work 100% with the delayed matrix loading

[[gnu::always_inline]] inline constexpr auto ShouldValidateMatrices() { return false; }

#define AllowLazyMatrixSync() false
#define ForceSync()	ForceSyncMatrix( m_MatrixMode )



void ValidateMatrices( const VMatrix &m1, const VMatrix &m2, float eps = .001 )
{
	if ( ShouldValidateMatrices() )
	{
		for ( int i = 0; i < 16; i++ )
		{
			contract_assert( fabs( m1.Base()[i] - ( m1.Base()[i] ) ) <= eps );
		}
	}
}


//-----------------------------------------------------------------------------
// The dirty disk error report function (NOTE: Could be called from any thread!)
//-----------------------------------------------------------------------------


void SpinPresent()
{
	while ( true )
	{
		g_pShaderAPI->ClearColor3ub( 0, 0, 0 );
		g_pShaderAPI->ClearBuffers( true, true, true, -1, -1 );
		g_pShaderDevice->Present();
	}
}

void ReportDirtyDisk()
{
}


//-----------------------------------------------------------------------------
// Install dirty disk error reporting function (call after SetMode)
//-----------------------------------------------------------------------------
void SetupDirtyDiskReportFunc()
{
	g_pFullFileSystem->InstallDirtyDiskReportFunc( ReportDirtyDisk );
}


//-----------------------------------------------------------------------------
// Globals
//-----------------------------------------------------------------------------
CMemoryStack IMatRenderContext::sm_RenderData[2];
int	IMatRenderContext::sm_nRenderLockCount = 0;
int	IMatRenderContext::sm_nRenderStack = 0;
MemoryStackMark_t IMatRenderContext::sm_nRenderCurrentAllocPoint = 0;
int	IMatRenderContext::sm_nInitializeCount = 0;


//-----------------------------------------------------------------------------
// Constructor
//-----------------------------------------------------------------------------
IMatRenderContext::IMatRenderContext( bool bQueued ) :
	m_bQueued( bQueued ), m_pMaterialSystem( nullptr ), m_MatrixMode( NUM_MATRIX_MODES )
{
	g_FrameNum = 0;
	m_pBatchIndices = nullptr;
	m_pBatchMesh = nullptr;
	m_pCurrentIndexBuffer = nullptr;
	m_pMorphRenderContext = nullptr;
	m_NonInteractiveMode = MATERIAL_NON_INTERACTIVE_MODE_NONE;

	int i;

	m_RenderTargetStack.reserve( 32 );
	m_ScissorRectStack.reserve( 32 );

	m_bDirtyViewState = true;

	// Put a special element at the top of the RT stack (indicating back buffer is current top of stack)
	// NULL indicates back buffer, -1 indicates full-size viewport
	RenderTargetStackElement_t initialElement = { {nullptr, nullptr, nullptr, nullptr}, nullptr, 0, 0, -1, -1 };

	m_RenderTargetStack.push_back( initialElement );

	for ( i = 0; i < MAX_FB_TEXTURES; i++ )
	{
		m_pCurrentFrameBufferCopyTexture[i] = nullptr;
	}

	m_pCurrentMaterial = nullptr;
	m_pCurrentProxyData = nullptr;
	m_pUserDefinedLightmap = nullptr;
	m_HeightClipMode = MATERIAL_HEIGHTCLIPMODE_DISABLE;
	m_HeightClipZ = 0.0f;
	m_bEnableClipping = true;
	m_bFlashlightEnable = false;
	m_bCascadedShadowMappingEnabled = false;
	m_bRenderingPaint = false;
	m_bFullFrameDepthIsValid = false;
	m_bCullingEnabledForSinglePassFlashlight = false;

	for ( i = 0; i < NUM_MATRIX_MODES; i++ )
	{
		m_MatrixStacks[i].emplace_back();
		m_MatrixStacks[i].back().matrix.Identity();
		m_MatrixStacks[i].back().flags |= ( MSF_DIRTY| MSF_IDENTITY );
	}
	m_pCurMatrixItem = &m_MatrixStacks[0].back();

	m_Viewport.Init( 0, 0, 0, 0 );

	m_LastSetToneMapScale = Vector(1,1,1);
}



//-----------------------------------------------------------------------------
// Init, shutdown
//-----------------------------------------------------------------------------
InitReturnVal_t IMatRenderContext::Init()
{
	if ( !sm_nInitializeCount )
	{
		int nSize = 2200 * 1024;
		int nCommitSize = 32 * 1024;

		if ( !V_stricmp( "infested", COM_GetModDirectory() ) )
		{
			nSize = 4400 * 1024;
		}
		else if ( !V_stricmp( "swarm", COM_GetModDirectory() ) )
		{
			nSize = 4400 * 1024;
		}
		else if ( !V_stricmp( "portal2", COM_GetModDirectory() ) )
		{
			nSize = 6600 * 1024;
		}
		else if ( !V_stricmp( "csgo", COM_GetModDirectory() ) )
		{
			nSize = 6600 * 1024;
		}

#ifdef DEDICATED
		nSize = nCommitSize = 1024;
#endif
		sm_RenderData[0].Init( "IMatRenderContext::sm_RenderData[0]", nSize, nCommitSize, 0, 32 );
		sm_RenderData[1].Init( "IMatRenderContext::sm_RenderData[1]", nSize, nCommitSize, 0, 32 );
		sm_nRenderStack = 0;
		sm_nRenderLockCount = 0;
		sm_nRenderCurrentAllocPoint = 0;
	}
	++sm_nInitializeCount;
	return INIT_OK;
}



void IMatRenderContext::CompactMemory()
{
	if ( sm_nRenderLockCount )
	{
		DevWarning( "IMatRenderContext: Trying to compact with render data still locked!\n" );
		sm_nRenderLockCount = 0;
	}
	sm_RenderData[0].FreeAll();
	sm_RenderData[1].FreeAll();
	if ( IsQueued() )
	{
		m_Vertices.FreeAll();
		m_Indices.FreeAll();
		return;
	}

}

void IMatRenderContext::MarkRenderDataUnused( bool bFrameBegin )
{
	if ( sm_nRenderLockCount )
	{
		DevWarning( "IMatRenderContext: Trying to clear render data with render data still locked (%d)!\n", sm_nRenderLockCount );
		sm_nRenderLockCount = 0;
	}

	if ( bFrameBegin )
	{
		// Switch stacks
		sm_nRenderStack = 1 - sm_nRenderStack;

		// Clear the new stack
#ifdef _DEBUG
		memset( sm_RenderData[sm_nRenderStack].GetBase(), 0xFF, RenderDataSizeUsed() );
#endif
		sm_RenderData[ sm_nRenderStack ].FreeAll( false );
		sm_nRenderCurrentAllocPoint = 0;
	}
	else
	{
		// Clear to the previous alloc point
#ifdef _DEBUG
		char *pClearFrom = (char*)sm_RenderData[sm_nRenderStack].GetBase() + sm_nRenderCurrentAllocPoint;
		int nSizeToClear = RenderDataSizeUsed() - sm_nRenderCurrentAllocPoint;
		memset( pClearFrom, 0xFF, nSizeToClear );
#endif
		sm_RenderData[sm_nRenderStack].FreeToAllocPoint( sm_nRenderCurrentAllocPoint, false );
	}
}

int IMatRenderContext::RenderDataSizeUsed() const
{
	return sm_RenderData[sm_nRenderStack].GetUsed();
}

bool IMatRenderContext::IsRenderData( const void *pData ) const
{
	intp nData = (intp)pData;
	intp nBaseAddress = (intp)sm_RenderData[sm_nRenderStack].GetBase();
	intp nLastAddress = nBaseAddress + RenderDataSizeUsed();
	return ( nData == 0 ) || ( nData >= nBaseAddress && nData < nLastAddress );
}


//-----------------------------------------------------------------------------
// debug logging - empty in base class
//-----------------------------------------------------------------------------








//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------

#define g_pShaderAPI Cannot_use_ShaderAPI_in_CMatRenderContextBase

void IMatRenderContext::InitializeFrom( IMatRenderContext *pInitialState )
{
	int i;

	m_pCurrentMaterial = pInitialState->m_pCurrentMaterial;
	m_pCurrentProxyData = pInitialState->m_pCurrentProxyData;
	m_lightmapPageID = pInitialState->m_lightmapPageID;
	m_pUserDefinedLightmap = pInitialState->m_pUserDefinedLightmap;
	m_pLocalCubemapTexture = pInitialState->m_pLocalCubemapTexture;

	std::memcpy( m_pCurrentFrameBufferCopyTexture, pInitialState->m_pCurrentFrameBufferCopyTexture, MAX_FB_TEXTURES * sizeof(ITexture *) );

	m_bEnableClipping = pInitialState->m_bEnableClipping;

	m_HeightClipMode = pInitialState->m_HeightClipMode;
	m_HeightClipZ = pInitialState->m_HeightClipZ;

	m_pBoundMorph = pInitialState->m_pBoundMorph; // not reference counted?

	m_RenderTargetStack = pInitialState->m_RenderTargetStack;
	m_ScissorRectStack = pInitialState->m_ScissorRectStack;


	m_MatrixMode = pInitialState->m_MatrixMode;
	for ( i = 0; i < NUM_MATRIX_MODES; i++ )
	{
		m_MatrixStacks[i] = pInitialState->m_MatrixStacks[i];
	}
	m_pCurMatrixItem = &m_MatrixStacks[m_MatrixMode].back();	// the copies may have reallocated

	m_bFlashlightEnable = pInitialState->m_bFlashlightEnable;
	m_bCascadedShadowMappingEnabled = pInitialState->m_bCascadedShadowMappingEnabled;
	m_bRenderingPaint = pInitialState->m_bRenderingPaint;
	m_LastSetToneMapScale = pInitialState->m_LastSetToneMapScale;
}









ITexture * IMatRenderContext::GetRenderTarget()
{
	if (!m_RenderTargetStack.empty())
	{
		return m_RenderTargetStack.back().m_pRenderTargets[0];
	}
	else
	{
		return nullptr; // should this be something else, since NULL indicates back buffer?
	}
}

ITexture * IMatRenderContext::GetRenderTargetEx( int nRenderTargetID )
{
	// Verify valid top of stack
	contract_assert( !m_RenderTargetStack.empty() );

	// Top of render target stack
	ITexture *pTexture = m_RenderTargetStack.back().m_pRenderTargets[ nRenderTargetID ];
	return pTexture;
}



ITexture * IMatRenderContext::GetFrameBufferCopyTexture( int textureIndex )
{
	if( textureIndex < 0 || textureIndex > MAX_FB_TEXTURES )
	{
		contract_assert( 0 );
		return nullptr; // FIXME!  This should return the error texture.
	}
	return m_pCurrentFrameBufferCopyTexture[textureIndex];
}




void IMatRenderContext::CurrentMatrixChanged()
{
	if ( m_MatrixMode == MATERIAL_VIEW )
	{
		m_bDirtyViewState = true;
		m_bDirtyViewProjState = true;
	}
	else if ( m_MatrixMode == MATERIAL_PROJECTION )
	{
		m_bDirtyViewProjState = true;
	}
}





































void IMatRenderContext::RecomputeViewState()
{
	if ( !m_bDirtyViewState )
		return;
	m_bDirtyViewState = false;

	// FIXME: Cache this off to make it less expensive?
	matrix3x4_t viewMatrix;
	GetMatrix( MATERIAL_VIEW, &viewMatrix );
	m_vecViewOrigin.x = 
		-( viewMatrix[0][3] * viewMatrix[0][0] + 
		viewMatrix[1][3] * viewMatrix[1][0] + 
		viewMatrix[2][3] * viewMatrix[2][0] );
	m_vecViewOrigin.y = 
		-( viewMatrix[0][3] * viewMatrix[0][1] + 
		viewMatrix[1][3] * viewMatrix[1][1] + 
		viewMatrix[2][3] * viewMatrix[2][1] );
	m_vecViewOrigin.z = 
		-( viewMatrix[0][3] * viewMatrix[0][2] + 
		viewMatrix[1][3] * viewMatrix[1][2] + 
		viewMatrix[2][3] * viewMatrix[2][2] );

	m_vecViewForward.Init( viewMatrix[2][0], viewMatrix[2][1], viewMatrix[2][2]);
	m_vecViewForward *= -1.0f;
	m_vecViewRight.Init( viewMatrix[0][0], viewMatrix[0][1], viewMatrix[0][2] );
	m_vecViewUp.Init( viewMatrix[1][0], viewMatrix[1][1], viewMatrix[1][2] );
}

void IMatRenderContext::GetWorldSpaceCameraPosition( Vector *pCameraPos )
{
	RecomputeViewState();
	VectorCopy( m_vecViewOrigin, *pCameraPos );
}

void IMatRenderContext::GetWorldSpaceCameraVectors( Vector *pVecForward, Vector *pVecRight, Vector *pVecUp )
{
	RecomputeViewState();

	if ( pVecForward )
	{
		VectorCopy( m_vecViewForward, *pVecForward );
	}
	if ( pVecRight )
	{				   
		VectorCopy( m_vecViewRight, *pVecRight );
	}
	if ( pVecUp )
	{
		VectorCopy( m_vecViewUp, *pVecUp );
	}
}

void * IMatRenderContext::LockRenderData( int nSizeInBytes )
{
	void *pDest = sm_RenderData[ sm_nRenderStack ].Alloc( nSizeInBytes, false );
	if ( !pDest )
	{
		ExecuteNTimes( 10, [&]{ Warning( "MaterialSystem: Out of memory in render data! (Attempted size = %d)\n", nSizeInBytes ); } );
		MemOutOfMemory(nSizeInBytes);
	}
	AddRefRenderData();
	return pDest;
}

void IMatRenderContext::UnlockRenderData( void *pData )
{
	ReleaseRenderData();
}

void IMatRenderContext::AddRefRenderData()
{
	++sm_nRenderLockCount;
}

void IMatRenderContext::ReleaseRenderData()
{
	--sm_nRenderLockCount;
	contract_assert( sm_nRenderLockCount >= 0 );
	if ( sm_nRenderLockCount == 0 )
	{
		OnRenderDataUnreferenced();
		// Keep track of the current allocation point for the current render data stack
		// in case the render context switches from IMatRenderContext to IMatRenderContext
		// Note that both render context mode write to the same render data stack
		// and OnRenderDataUnreferenced will have different implementation:
		//     * IMatRenderContext - render data stack keeps growing until the next BeginFrame
		//               where we switch to the next render data stack and clear the new one
		//     * IMatRenderContext - free render data previously allocated. Therefore ensure that
		//				 render data added by IMatRenderContext are not overwritten by only freeing
		//               up to the current allocation point
		sm_nRenderCurrentAllocPoint = sm_RenderData [sm_nRenderStack ].GetCurrentAllocPoint();
	}
}









void IMatRenderContext::SetHeightClipMode( enum MaterialHeightClipMode_t heightClipMode )
{
	if( m_HeightClipMode != heightClipMode  )
	{
		m_HeightClipMode = heightClipMode;
		UpdateHeightClipUserClipPlane();
		/*if ( HardwareConfig()->MaxUserClipPlanes() >= 1 && !HardwareConfig()->UseFastClipping())
		{
		UpdateHeightClipUserClipPlane();			
		}
		else
		{
		g_pShaderAPI->SetHeightClipMode( heightClipMode );
		}*/
	}
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, (void (IMatRenderContext::*)(MaterialHeightClipMode_t))&IMatRenderContext::SetHeightClipMode, heightClipMode );

}

void IMatRenderContext::SetHeightClipZ( float z )
{
	if( z != m_HeightClipZ )
	{
		m_HeightClipZ = z;
		UpdateHeightClipUserClipPlane();
	}

	// FIXME!  : Need to move user clip plane support back to pre-dx9 cards (all of the pixel shaders
	// have texkill in them. . blich.)

	/*if ( HardwareConfig()->MaxUserClipPlanes() >= 1 && !HardwareConfig()->UseFastClipping() )
	{
	UpdateHeightClipUserClipPlane();			
	}
	else
	{
	g_pShaderAPI->SetHeightClipZ( z );
	}*/
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, (void (IMatRenderContext::*)(float))&IMatRenderContext::SetHeightClipZ, z );

}

bool IMatRenderContext::EnableClippingCommon( bool bEnable )
{
	if( bEnable != m_bEnableClipping )
	{
		m_bEnableClipping = bEnable;
		ApplyCustomClipPlanes();		

		return !bEnable;
	}
	return bEnable;
}

bool IMatRenderContext::EnableClipping( bool bEnable )
{
	if ( IsQueued() )
	{
		m_queue.QueueCall( m_pHardwareContext, &IMatRenderContext::EnableClipping, bEnable );
		return EnableClippingCommon( bEnable );
	}
	return EnableClippingCommon( bEnable );
}




//-----------------------------------------------------------------------------
// This version will push the current rendertarget + current viewport onto the stack
//-----------------------------------------------------------------------------
void IMatRenderContext::PushRenderTargetAndViewport()
{
	// Necessary to push the stack top onto itself; realloc could happen otherwise
	m_RenderTargetStack.reserve( std::ssize( m_RenderTargetStack ) + 1 );
	m_RenderTargetStack.push_back( m_RenderTargetStack.back() );
	CommitRenderTargetAndViewport();
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, (void (IMatRenderContext::*)())&IMatRenderContext::PushRenderTargetAndViewport );

}


//-----------------------------------------------------------------------------
// Pushes a render target on the render target stack.  Without a specific
// viewport also being pushed, this function uses dummy values which indicate
// that the viewport should span the the full render target and pushes
// the RenderTargetStackElement_t onto the stack
//
// The push and pop methods also implicitly set the render target to the new top of stack
//
// NULL for pTexture indicates rendering to the back buffer
//-----------------------------------------------------------------------------
void IMatRenderContext::PushRenderTargetAndViewport( ITexture *pTexture )
{
	// Just blindly push the data on the stack with flags indicating full bounds
	RenderTargetStackElement_t element = { {pTexture, nullptr, nullptr, nullptr}, nullptr, 0, 0, -1, -1 };
	m_RenderTargetStack.push_back( element );
	CommitRenderTargetAndViewport();
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, (void (IMatRenderContext::*)(ITexture *))&IMatRenderContext::PushRenderTargetAndViewport, pTexture );

}


//-----------------------------------------------------------------------------
// Pushes a render target on the render target stack and sets the viewport
//
// NULL for pTexture indicates rendering to the back buffer
//
// The push and pop methods also implicitly set the render target to the new top of stack
//-----------------------------------------------------------------------------
void IMatRenderContext::PushRenderTargetAndViewport( ITexture *pTexture, int nViewX, int nViewY, int nViewW, int nViewH )
{
	// Queued, this records the six-argument push, which replays the same way
	PushRenderTargetAndViewport( pTexture, nullptr, nViewX, nViewY, nViewW, nViewH );
}


//-----------------------------------------------------------------------------
// Pushes a render target on the render target stack and sets the viewport
// The push and pop methods also implicitly set the render target to the new top of stack
//-----------------------------------------------------------------------------
void IMatRenderContext::PushRenderTargetAndViewport( ITexture *pTexture, ITexture *pDepthTexture, int nViewX, int nViewY, int nViewW, int nViewH )
{
	// Just blindly push the data on the stack
	RenderTargetStackElement_t element = { {pTexture, nullptr, nullptr, nullptr}, pDepthTexture, nViewX, nViewY, nViewW, nViewH };
	m_RenderTargetStack.push_back( element );
	CommitRenderTargetAndViewport();
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, (void (IMatRenderContext::*)(ITexture *, ITexture *, int, int, int, int))&IMatRenderContext::PushRenderTargetAndViewport, pTexture, pDepthTexture, nViewX, nViewY, nViewW, nViewH );

}


//-----------------------------------------------------------------------------
// Pops from the render target stack
// Also implicitly sets the render target to the new top of stack
//-----------------------------------------------------------------------------
void IMatRenderContext::PopRenderTargetAndViewportCommon()
{
	// Check for underflow
	if ( m_RenderTargetStack.empty() )
	{
		contract_assert( !"IMatRenderContext::PopRenderTargetAndViewport:  Stack is empty!!!" );
		return;
	}

	Flush();

	// Remove the top of stack
	m_RenderTargetStack.pop_back();
	CommitRenderTargetAndViewport();
}

void IMatRenderContext::PopRenderTargetAndViewport()
{
	if ( IsQueued() )
	{
		PopRenderTargetAndViewportCommon(); m_queue.QueueCall( m_pHardwareContext, (void (IMatRenderContext::*)())&IMatRenderContext::PopRenderTargetAndViewport );
		return;
	}
	PopRenderTargetAndViewportCommon();
}

void IMatRenderContext::RecomputeViewProjState()
{
	if ( m_bDirtyViewProjState )
	{
		VMatrix viewMatrix, projMatrix;

		// FIXME: Should consider caching this upon change for projection or view matrix.
		GetMatrix( MATERIAL_VIEW, &viewMatrix );
		GetMatrix( MATERIAL_PROJECTION, &projMatrix );
		m_viewProjMatrix = projMatrix * viewMatrix;
		m_bDirtyViewProjState = false;
	}
}

//-----------------------------------------------------------------------------
// This returns the diameter of the sphere in pixels based on 
// the current model, view, + projection matrices and viewport.
//-----------------------------------------------------------------------------
float IMatRenderContext::ComputePixelDiameterOfSphere( const Vector& vecAbsOrigin, float flRadius )
{
	RecomputeViewState();
	RecomputeViewProjState();
	// This is sort of faked, but it's faster that way
	// FIXME: Also, there's a much faster way to do this with similar triangles
	// but I want to make sure it exactly matches the current matrices, so
	// for now, I do it this conservative way
	Vector4D testPoint1, testPoint2;
	VectorMA( vecAbsOrigin, flRadius, m_vecViewUp, testPoint1.AsVector3D() );
	VectorMA( vecAbsOrigin, -flRadius, m_vecViewUp, testPoint2.AsVector3D() );
	testPoint1.w = testPoint2.w = 1.0f;

	Vector4D clipPos1, clipPos2;
	Vector4DMultiply( m_viewProjMatrix, testPoint1, clipPos1 );
	Vector4DMultiply( m_viewProjMatrix, testPoint2, clipPos2 );
	if (clipPos1.w >= 0.001f)
	{
		clipPos1.y /= clipPos1.w;
	}
	else
	{
		clipPos1.y *= 1000;
	}
	if (clipPos2.w >= 0.001f)
	{
		clipPos2.y /= clipPos2.w;
	}
	else
	{
		clipPos2.y *= 1000;
	}
	int vx, vy, vwidth, vheight;
	GetViewport( vx, vy, vwidth, vheight );

	// The divide-by-two here is because y goes from -1 to 1 in projection space
	return vheight * fabs( clipPos2.y - clipPos1.y ) / 2.0f;
}

Vector IMatRenderContext::GetToneMappingScaleLinear()
{
	if ( IsQueued() )
	{
		return m_LastSetToneMapScale;
	}
	if ( HardwareConfig()->GetHDRType() == HDR_TYPE_NONE )
		return Vector( 1.0f, 1.0f, 1.0f );
	else
		return m_LastSetToneMapScale;
}

#undef g_pShaderAPI

//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------

InitReturnVal_t IMatRenderContext::Init( CMaterialSystem *pMaterialSystem )
{
	InitReturnVal_t nRetVal = Init();
	if ( nRetVal != INIT_OK )
		return nRetVal;

	m_pMaterialSystem = pMaterialSystem;

	m_pBoundMorph = nullptr;

	// Create some lovely textures
	m_pLocalCubemapTexture = TextureManager()->ErrorTexture();
	m_pMorphRenderContext = g_pMorphMgr->AllocateRenderContext();

	return INIT_OK;
}

void IMatRenderContext::ShutdownCommon()
{
	contract_assert( sm_nInitializeCount >= 0 );
	if ( --sm_nInitializeCount == 0 )
	{
		sm_RenderData[0].Term();
		sm_RenderData[1].Term();
	}
}

void IMatRenderContext::Shutdown()
{
	if ( IsQueued() )
	{
		if ( !m_pHardwareContext )
			return;

		contract_assert( !m_pCurrentMaterial );

		delete m_pQueuedMesh;
		delete m_pQueuedFlexMesh;
		delete m_pQueuedIndexBuffer;
		m_pMaterialSystem = nullptr;
		m_pHardwareContext = nullptr;
		m_pQueuedMesh = nullptr;
		m_pQueuedFlexMesh = nullptr;
		m_pQueuedIndexBuffer = nullptr;

		m_Vertices.Term();
		m_Indices.Term();

		ShutdownCommon();
		contract_assert( m_queue.Count() == 0 );
		return;
	}
	if ( m_pUserDefinedLightmap )
	{
		m_pUserDefinedLightmap->DecrementReferenceCount();
		m_pUserDefinedLightmap = nullptr;
	}

	if ( m_pMorphRenderContext )
	{
		g_pMorphMgr->FreeRenderContext( m_pMorphRenderContext );
		m_pMorphRenderContext = nullptr;
	}

	ShutdownCommon();
}

void IMatRenderContext::OnReleaseShaderObjects()
{
	// alt-tab unbinds the morph
	m_pBoundMorph = nullptr;
}



IMaterial * IMatRenderContext::GetMaterialInternal( MaterialHandle_t h ) const
{
	return GetMaterialSystem()->GetMaterialInternal( h );
}

IMaterial * IMatRenderContext::GetDrawFlatMaterial()
{
	return GetMaterialSystem()->GetDrawFlatMaterial();
}

IMaterial * IMatRenderContext::GetBufferClearObeyStencil( int i )
{
	return GetMaterialSystem()->GetBufferClearObeyStencil( i );
}

IMaterial * IMatRenderContext::GetReloadZcullMaterial()
{
	return GetMaterialSystem()->GetReloadZcullMaterial();
}

ShaderAPITextureHandle_t IMatRenderContext::GetFullbrightLightmapTextureHandle() const
{
	return GetMaterialSystem()->GetFullbrightLightmapTextureHandle();
}

ShaderAPITextureHandle_t IMatRenderContext::GetFullbrightBumpedLightmapTextureHandle() const
{
	return GetMaterialSystem()->GetFullbrightBumpedLightmapTextureHandle();
}

ShaderAPITextureHandle_t IMatRenderContext::GetBlackTextureHandle() const
{
	return GetMaterialSystem()->GetBlackTextureHandle();
}

ShaderAPITextureHandle_t IMatRenderContext::GetBlackAlphaZeroTextureHandle() const
{
	return GetMaterialSystem()->GetBlackAlphaZeroTextureHandle();
}

ShaderAPITextureHandle_t IMatRenderContext::GetFlatNormalTextureHandle() const
{
	return GetMaterialSystem()->GetFlatNormalTextureHandle();
}

ShaderAPITextureHandle_t IMatRenderContext::GetFlatSSBumpTextureHandle() const
{
	return GetMaterialSystem()->GetFlatSSBumpTextureHandle();
}

ShaderAPITextureHandle_t IMatRenderContext::GetGreyTextureHandle() const
{
	return GetMaterialSystem()->GetGreyTextureHandle();
}

ShaderAPITextureHandle_t IMatRenderContext::GetGreyAlphaZeroTextureHandle() const
{
	return GetMaterialSystem()->GetGreyAlphaZeroTextureHandle();
}

ShaderAPITextureHandle_t IMatRenderContext::GetWhiteTextureHandle() const
{
	return GetMaterialSystem()->GetWhiteTextureHandle();
}

const CMatLightmaps * IMatRenderContext::GetLightmaps() const
{
	return GetMaterialSystem()->GetLightmaps();
}

CMatLightmaps * IMatRenderContext::GetLightmaps()
{
	return GetMaterialSystem()->GetLightmaps();
}


const CMatPaintmaps * IMatRenderContext::GetPaintmaps() const
{
	return GetMaterialSystem()->GetPaintmaps();
}

CMatPaintmaps * IMatRenderContext::GetPaintmaps()
{
	return GetMaterialSystem()->GetPaintmaps();
}


ShaderAPITextureHandle_t IMatRenderContext::GetMaxDepthTextureHandle() const
{
	return GetMaterialSystem()->GetMaxDepthTextureHandle();
}

void IMatRenderContext::BeginRender()
{
	if ( IsQueued() )
	{
		if ( ++m_iRenderDepth == 1 )
		{
			m_queue.QueueCall( m_pHardwareContext, &IMatRenderContext::BeginRender );
		}
		return;
	}
	if ( GetMaterialSystem()->GetThreadMode() != MATERIAL_SINGLE_THREADED )
	{
//		VPROF_INCREMENT_GROUP_COUNTER( "render/CMatBeginRender", COUNTER_GROUP_TELEMETRY, 1 );


		g_MatSysMutex.lock();
	}
}

void IMatRenderContext::EndRender()
{
	if ( IsQueued() )
	{
		// This can fail if someone holds a render context pointer over a video mode change.  Find it if you hit this.
		contract_assert( m_pHardwareContext );
		if ( --m_iRenderDepth == 0 )
		{
			m_queue.QueueCall( m_pHardwareContext, &IMatRenderContext::EndRender );
		}
		return;
	}
	if ( GetMaterialSystem()->GetThreadMode() != MATERIAL_SINGLE_THREADED )
	{
		g_MatSysMutex.unlock();
	}
}

void IMatRenderContext::Flush( bool flushHardware )
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, (void (IMatRenderContext::*)(bool))&IMatRenderContext::Flush, flushHardware );

}

bool IMatRenderContext::TestMatrixSync( MaterialMatrixMode_t mode )
{
	if ( !ShouldValidateMatrices() )
	{
		return true;
	}

	VMatrix transposeMatrix, matrix;
	g_pShaderAPI->GetMatrix( mode, (float*)transposeMatrix.m );
	MatrixTranspose( transposeMatrix, matrix );

	ValidateMatrices( matrix, m_MatrixStacks[mode].back().matrix );

	return true;
}

void IMatRenderContext::MatrixMode( MaterialMatrixMode_t mode )
{
	contract_assert( std::ssize( m_MatrixStacks[mode] ) );
	m_MatrixMode = mode;
	m_pCurMatrixItem = &m_MatrixStacks[mode].back();
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, &IMatRenderContext::MatrixMode, mode );
	g_pShaderAPI->MatrixMode( mode );
	if ( ShouldValidateMatrices() )
	{
		TestMatrixSync( mode );
	}
}
void IMatRenderContext::PushMatrixCommon()
{
	std::vector<MatrixStackItem_t> &curStack = m_MatrixStacks[ m_MatrixMode ];
	contract_assert( std::ssize( curStack ) );
	curStack.push_back( curStack.back() );
	m_pCurMatrixItem = &curStack.back();
	CurrentMatrixChanged();
}

void IMatRenderContext::PushMatrix()
{
	if ( IsQueued() )
	{
		PushMatrixCommon();
		m_queue.QueueCall( m_pHardwareContext, &IMatRenderContext::PushMatrix );
		return;
	}
	if ( ShouldValidateMatrices() )
	{
		TestMatrixSync( m_MatrixMode );
	}

	PushMatrixCommon();
	g_pShaderAPI->PushMatrix();

	if ( ShouldValidateMatrices() )
	{
		TestMatrixSync( m_MatrixMode );
	}
}

void IMatRenderContext::PopMatrixCommon()
{
	contract_assert( std::ssize( m_MatrixStacks[m_MatrixMode] ) > 1 );
	m_MatrixStacks[ m_MatrixMode ].pop_back();
	m_pCurMatrixItem = &m_MatrixStacks[m_MatrixMode].back();
	CurrentMatrixChanged();
}

void IMatRenderContext::PopMatrix()
{
	if ( IsQueued() )
	{
		PopMatrixCommon();
		m_queue.QueueCall( m_pHardwareContext, &IMatRenderContext::PopMatrix );
		return;
	}
	if ( ShouldValidateMatrices() )
	{
		TestMatrixSync( m_MatrixMode );
	}

	PopMatrixCommon();
	g_pShaderAPI->PopMatrix();

	if ( ShouldValidateMatrices() )
	{
		TestMatrixSync( m_MatrixMode );
	}
}

void IMatRenderContext::LoadMatrix( const VMatrix& matrix )
{
	m_pCurMatrixItem->matrix = matrix;
	m_pCurMatrixItem->flags = MSF_DIRTY; // clearing identity implicitly
	CurrentMatrixChanged();
	if ( IsQueued() )
	{
		QueueMatrixSync();
		return;
	}
	ForceSync();
	if ( ShouldValidateMatrices() )
	{
		VMatrix transposeMatrix;
		MatrixTranspose( matrix, transposeMatrix );
		g_pShaderAPI->LoadMatrix( transposeMatrix.Base() );
		TestMatrixSync( m_MatrixMode );
	}
}

void IMatRenderContext::LoadMatrix( const matrix3x4_t& matrix )
{
	m_pCurMatrixItem->matrix.Init( matrix );
	m_pCurMatrixItem->flags = MSF_DIRTY; // clearing identity implicitly
	CurrentMatrixChanged();
	if ( IsQueued() )
	{
		QueueMatrixSync();
		return;
	}
	ForceSync();
	if ( ShouldValidateMatrices() )
	{
		VMatrix transposeMatrix;
		MatrixTranspose( VMatrix(matrix), transposeMatrix );
		g_pShaderAPI->LoadMatrix( transposeMatrix.Base() );
		TestMatrixSync( m_MatrixMode );
	}
}

void IMatRenderContext::MultMatrixState( const VMatrix& matrix )
{
	VMatrix result;
	MatrixMultiply( matrix, m_pCurMatrixItem->matrix, result );
	m_pCurMatrixItem->matrix = result;
	m_pCurMatrixItem->flags = MSF_DIRTY; // clearing identity implicitly
	CurrentMatrixChanged();
}

void IMatRenderContext::MultMatrix( const VMatrix& matrix )
{
	MultMatrixState( matrix );
	if ( IsQueued() )
	{
		QueueMatrixSync();
		return;
	}
	ForceSync();
	if ( ShouldValidateMatrices() )
	{
		VMatrix transposeMatrix;
		MatrixTranspose( matrix, transposeMatrix );
		g_pShaderAPI->MultMatrix( transposeMatrix.Base() );
		TestMatrixSync( m_MatrixMode );
	}
}


void IMatRenderContext::MultMatrix( const matrix3x4_t& matrix )
{
	if ( IsQueued() )
	{
		MultMatrixState( VMatrix( matrix ) );
		QueueMatrixSync();
		return;
	}
	MultMatrixState( VMatrix( matrix ) );
	ForceSync();
	if ( ShouldValidateMatrices() )
	{
		VMatrix transposeMatrix;
		MatrixTranspose( VMatrix(matrix), transposeMatrix );
		g_pShaderAPI->MultMatrix( transposeMatrix.Base() );
		TestMatrixSync( m_MatrixMode );
	}
}

void IMatRenderContext::MultMatrixLocalState( const VMatrix& matrix )
{
	VMatrix result;
	MatrixMultiply( m_pCurMatrixItem->matrix, matrix, result );
	m_pCurMatrixItem->matrix = result;
	m_pCurMatrixItem->flags = MSF_DIRTY; // clearing identity implicitly
	CurrentMatrixChanged();
}

void IMatRenderContext::MultMatrixLocal( const VMatrix& matrix )
{
	MultMatrixLocalState( matrix );
	if ( IsQueued() )
	{
		QueueMatrixSync();
		return;
	}
	ForceSync();
	if ( ShouldValidateMatrices() )
	{
		VMatrix transposeMatrix;
		MatrixTranspose( matrix, transposeMatrix );
		g_pShaderAPI->MultMatrixLocal( transposeMatrix.Base() );
		TestMatrixSync( m_MatrixMode );
	}
}


void IMatRenderContext::MultMatrixLocal( const matrix3x4_t& matrix )
{
	if ( IsQueued() )
	{
		MultMatrixLocalState( VMatrix( matrix ) );
		QueueMatrixSync();
		return;
	}
	MultMatrixLocalState( VMatrix( matrix ) );
	ForceSync();
	if ( ShouldValidateMatrices() )
	{
		VMatrix transposeMatrix;
		MatrixTranspose( VMatrix(matrix), transposeMatrix );
		g_pShaderAPI->MultMatrixLocal( transposeMatrix.Base() );
		TestMatrixSync( m_MatrixMode );
	}
}

void IMatRenderContext::LoadIdentity()
{
	// FIXME: possibly track is identity so can call shader API LoadIdentity() later instead of LoadMatrix()?
	m_pCurMatrixItem->matrix.Identity();
	m_pCurMatrixItem->flags = ( MSF_DIRTY | MSF_IDENTITY );
	CurrentMatrixChanged();
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, &IMatRenderContext::LoadIdentity );
	ForceSync();
	if ( ShouldValidateMatrices() )
	{
		g_pShaderAPI->LoadIdentity();
		TestMatrixSync( m_MatrixMode );
	}
}

void IMatRenderContext::Ortho( double left, double top, double right, double bottom, double zNear, double zFar )
{
	MatrixOrtho( m_pCurMatrixItem->matrix, left, top, right, bottom, zNear, zFar );
	m_pCurMatrixItem->flags = MSF_DIRTY;
	if ( IsQueued() )
	{
		QueueMatrixSync();
		return;
	}
	ForceSync();
	if ( ShouldValidateMatrices() )
	{
		g_pShaderAPI->Ortho( left, top, right, bottom, zNear, zFar );
		TestMatrixSync( m_MatrixMode );
	}
}

void IMatRenderContext::PerspectiveX( double flFovX, double flAspect, double flZNear, double flZFar )
{
	MatrixPerspectiveX( m_pCurMatrixItem->matrix, flFovX, flAspect, flZNear, flZFar );
	m_pCurMatrixItem->flags = MSF_DIRTY;
	if ( IsQueued() )
	{
		QueueMatrixSync();
		return;
	}
	ForceSync();
	if ( ShouldValidateMatrices() )
	{
		g_pShaderAPI->PerspectiveX( flFovX, flAspect, flZNear, flZFar );
		TestMatrixSync( m_MatrixMode );
	}
}

void IMatRenderContext::PerspectiveOffCenterX( double flFovX, double flAspect, double flZNear, double flZFar, double bottom, double top, double left, double right )
{
	MatrixPerspectiveOffCenterX( m_pCurMatrixItem->matrix, flFovX, flAspect, flZNear, flZFar, bottom, top, left, right );
	m_pCurMatrixItem->flags = MSF_DIRTY;
	if ( IsQueued() )
	{
		QueueMatrixSync();
		return;
	}
	ForceSync();
	if ( ShouldValidateMatrices() )
	{
		g_pShaderAPI->PerspectiveOffCenterX( flFovX, flAspect, flZNear, flZFar, bottom, top, left, right );
		TestMatrixSync( m_MatrixMode );
	}
}

void IMatRenderContext::PickMatrix( int x, int y, int nWidth, int nHeight )
{
	int vx, vy, vwidth, vheight;
	GetViewport( vx, vy, vwidth, vheight );

	// Compute the location of the pick region in projection space...
	float px = 2.0 * (float)(x - vx) / (float)vwidth - 1;
	float py = 2.0 * (float)(y - vy)/ (float)vheight - 1;
	float pw = 2.0 * (float)nWidth / (float)vwidth;
	float ph = 2.0 * (float)nHeight / (float)vheight;

	// we need to translate (px, py) to the origin
	// and scale so (pw,ph) -> (2, 2)
	VMatrix mat;
	MatrixSetIdentity( mat );
	mat.m[0][0] = 2.0 / pw;
	mat.m[1][1] = 2.0 / ph;
	mat.m[0][3] = -2.0 * px / pw;
	mat.m[1][3] = -2.0 * py / ph;

	MultMatrixLocal( mat );
	if ( IsQueued() )
	{
		QueueMatrixSync();
		return;
	}
	ForceSync();
	if ( ShouldValidateMatrices() )
	{
		g_pShaderAPI->PickMatrix( x, y, nWidth, nHeight );
		TestMatrixSync( m_MatrixMode );
	}
}

void IMatRenderContext::Rotate( float flAngle, float x, float y, float z )
{
	MatrixRotate( m_pCurMatrixItem->matrix, Vector( x, y, z ), flAngle );
	m_pCurMatrixItem->flags = MSF_DIRTY;
	if ( IsQueued() )
	{
		QueueMatrixSync();
		return;
	}
	ForceSync();
	if ( ShouldValidateMatrices() )
	{
		g_pShaderAPI->Rotate( flAngle, x, y, z );
		TestMatrixSync( m_MatrixMode );
	}
}

void IMatRenderContext::Translate( float x, float y, float z )
{
	MatrixTranslate( m_pCurMatrixItem->matrix, Vector( x, y, z ) );
	m_pCurMatrixItem->flags = MSF_DIRTY;
	if ( IsQueued() )
	{
		QueueMatrixSync();
		return;
	}
	ForceSync();
	if ( ShouldValidateMatrices() )
	{
		g_pShaderAPI->Translate( x, y, z );
		TestMatrixSync( m_MatrixMode );
	}
}

void IMatRenderContext::Scale( float x, float y, float z )
{
	VMatrix mat;
	MatrixBuildScale( mat, x, y, z );
	MultMatrixLocal( mat );
	if ( IsQueued() )
	{
		QueueMatrixSync();
		return;
	}
	ForceSync();
	if ( ShouldValidateMatrices() )
	{
		g_pShaderAPI->Scale( x, y, z );
		TestMatrixSync( m_MatrixMode );
	}
}

void IMatRenderContext::GetMatrixCommon( MaterialMatrixMode_t matrixMode, VMatrix *pMatrix )
{
	std::vector<MatrixStackItem_t> &stack = m_MatrixStacks[ matrixMode ];

	if ( stack.empty() )
	{
		pMatrix->Identity();
		return;
	}

	*pMatrix = stack.back().matrix;
}

void IMatRenderContext::GetMatrix( MaterialMatrixMode_t matrixMode, VMatrix *pMatrix )
{
	if ( IsQueued() )
	{
		GetMatrixCommon( matrixMode, pMatrix );
		return;
	}
	GetMatrixCommon( matrixMode, pMatrix );

	ForceSync();
	if ( ShouldValidateMatrices() )
	{
		VMatrix testMatrix;
		VMatrix transposeMatrix;
		g_pShaderAPI->GetMatrix( matrixMode, (float*)transposeMatrix.m );
		MatrixTranspose( transposeMatrix, testMatrix );

		ValidateMatrices( testMatrix, *pMatrix );
	}
}

void IMatRenderContext::GetMatrixCommon( MaterialMatrixMode_t matrixMode, matrix3x4_t *pMatrix )
{
	std::vector<MatrixStackItem_t> &stack = m_MatrixStacks[ matrixMode ];

	if ( stack.empty() )
	{
		SetIdentityMatrix( *pMatrix );
		return;
	}

	*pMatrix = stack.back().matrix.As3x4();
}

void IMatRenderContext::GetMatrix( MaterialMatrixMode_t matrixMode, matrix3x4_t *pMatrix )
{
	if ( IsQueued() )
	{
		GetMatrixCommon( matrixMode, pMatrix );
		return;
	}
	if ( !ShouldValidateMatrices() )
	{
		GetMatrixCommon( matrixMode, pMatrix );
	}
	else
	{
		VMatrix matrix;
		GetMatrix( matrixMode, &matrix );
		*pMatrix = matrix.As3x4();
	}
}

void IMatRenderContext::SyncMatrices()
{
	if ( IsQueued() )
		return;
	if ( !ShouldValidateMatrices() && AllowLazyMatrixSync() )
	{
		for( int i = 0; i < NUM_MATRIX_MODES; i++ )
		{
			MatrixStackItem_t &top = m_MatrixStacks[i].back();
			if ( top.flags & MSF_DIRTY )
			{
				g_pShaderAPI->MatrixMode( (MaterialMatrixMode_t)i );
				if ( !( top.flags & MSF_IDENTITY ) )
				{
					VMatrix transposeTop;
					MatrixTranspose( top.matrix, transposeTop );
					g_pShaderAPI->LoadMatrix( transposeTop.Base() );
				}
				else
				{
					g_pShaderAPI->LoadIdentity();
				}

				top.flags &= ~MSF_DIRTY;
			}
		}
	}
}

void IMatRenderContext::ForceSyncMatrix( MaterialMatrixMode_t mode )
{
	MatrixStackItem_t &top = m_MatrixStacks[mode].back();
	if ( top.flags & MSF_DIRTY )
	{
		bool bSetMode = ( m_MatrixMode != mode );
		if ( bSetMode )
		{
			g_pShaderAPI->MatrixMode( (MaterialMatrixMode_t)mode );
		}

		if ( !( top.flags & MSF_IDENTITY ) )
		{
			VMatrix transposeTop;
			MatrixTranspose( top.matrix, transposeTop );
			g_pShaderAPI->LoadMatrix( transposeTop.Base() );
		}
		else
		{
			g_pShaderAPI->LoadIdentity();
		}

		if ( bSetMode )
		{
			g_pShaderAPI->MatrixMode( (MaterialMatrixMode_t)mode );
		}

		top.flags &= ~MSF_DIRTY;
	}
}

void IMatRenderContext::SyncMatrix( MaterialMatrixMode_t mode )
{
	if ( IsQueued() )
		return;
	if ( !ShouldValidateMatrices() && AllowLazyMatrixSync() )
	{
		ForceSyncMatrix( mode );
	}
}

ShaderAPITextureHandle_t IMatRenderContext::GetLightmapTexture( int nLightmapPage )
{
	if ( IsQueued() )
	{
		// Should never be called
		contract_assert( 0 );
		return INVALID_SHADERAPI_TEXTURE_HANDLE;
	}
	switch ( nLightmapPage )
	{
	default:
		contract_assert( ( nLightmapPage == 0 && GetLightmaps()->GetNumLightmapPages() == 0 ) || ( nLightmapPage >= 0 && nLightmapPage < GetLightmaps()->GetNumLightmapPages() ) );
		if( nLightmapPage >= 0 && nLightmapPage < GetLightmaps()->GetNumLightmapPages() )
			return GetLightmaps()->GetLightmapPageTextureHandle( nLightmapPage );
		return INVALID_SHADERAPI_TEXTURE_HANDLE;

	case MATERIAL_SYSTEM_LIGHTMAP_PAGE_USER_DEFINED:
		contract_assert( m_pUserDefinedLightmap );
		return m_pUserDefinedLightmap->GetTextureHandle( 0 );

	case MATERIAL_SYSTEM_LIGHTMAP_PAGE_WHITE:
		return GetFullbrightLightmapTextureHandle();

	case MATERIAL_SYSTEM_LIGHTMAP_PAGE_WHITE_BUMP:
		return GetFullbrightBumpedLightmapTextureHandle();

	case MATERIAL_SYSTEM_LIGHTMAP_PAGE_INVALID:
		return INVALID_SHADERAPI_TEXTURE_HANDLE;
	}
}


//-----------------------------------------------------------------------------
// Swap buffers
//-----------------------------------------------------------------------------

extern void OnFrameTimestampAvailableMST(float);
extern void OnGpuStartFrame(uint32 context);
extern void OnGpuEndFrame(uint32 context);

void IMatRenderContext::SwapBuffers()
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, (void (IMatRenderContext::*)())&IMatRenderContext::SwapBuffers);
	g_pMorphMgr->AdvanceFrame();
	g_pOcclusionQueryMgr->AdvanceFrame();



	g_pShaderDevice->Present();
}


//-----------------------------------------------------------------------------
// Clears the render data after we're done with it
//-----------------------------------------------------------------------------
void IMatRenderContext::OnRenderDataUnreferenced()
{
	if ( IsQueued() )
		return;
	MarkRenderDataUnused( false );
}


//-----------------------------------------------------------------------------
// Custom clip planes
//-----------------------------------------------------------------------------
void IMatRenderContext::PushCustomClipPlane( const float *pPlane )
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, &IMatRenderContext::PushCustomClipPlane, m_queue.CopyArray( pPlane, 4 ) );
	PlaneStackElement psePlane;
	std::memcpy( psePlane.fValues, pPlane, sizeof( float ) * 4 );
	psePlane.bHack_IsHeightClipPlane = false;
	m_CustomClipPlanes.push_back( psePlane ); //we're doing this as a UtlVector so height clip planes never change their cached index
	ApplyCustomClipPlanes();
}

void IMatRenderContext::PopCustomClipPlane()
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, (void (IMatRenderContext::*)())&IMatRenderContext::PopCustomClipPlane);
	contract_assert( std::ssize( m_CustomClipPlanes ) );

	//remove the endmost non-height plane found
	int i;
	for( i = std::ssize( m_CustomClipPlanes ); --i >= 0; )
	{
		if( m_CustomClipPlanes[i].bHack_IsHeightClipPlane == false )
		{
			m_CustomClipPlanes.erase( m_CustomClipPlanes.begin() + i );
			break;
		}
	}
	contract_assert( i != -1 ); //only the height clip plane was found, which means this pop had no associated push
	ApplyCustomClipPlanes();
}

void IMatRenderContext::ApplyCustomClipPlanes()
{
	if ( IsQueued() )
		return;

	int iMaxClipPlanes = HardwareConfig()->MaxUserClipPlanes();
	int iCustomPlanes;

	if( m_bEnableClipping )
		iCustomPlanes = std::ssize( m_CustomClipPlanes );
	else
		iCustomPlanes = 0;

	float fFakePlane[4];
	unsigned int iFakePlaneVal = 0xFFFFFFFF;
	fFakePlane[0] = fFakePlane[1] = fFakePlane[2] = fFakePlane[3] = *((float *)&iFakePlaneVal);

	SyncMatrices();

	if( iMaxClipPlanes >= 1 && !HardwareConfig()->UseFastClipping() )
	{
		//yay, we get to be the cool clipping club
		if( iMaxClipPlanes >= iCustomPlanes )
		{
			int i;
			for( i = 0; i < iCustomPlanes; ++i )
			{
				g_pShaderAPI->SetClipPlane( i, m_CustomClipPlanes[i].fValues );
				g_pShaderAPI->EnableClipPlane( i, true );
			}
			for( ; i < iMaxClipPlanes; ++i ) //disable unused planes
			{
				g_pShaderAPI->EnableClipPlane( i, false );
				g_pShaderAPI->SetClipPlane( i, fFakePlane );
			}
		}
		else
		{
			int iCustomPlaneOffset = iCustomPlanes - iMaxClipPlanes;

			//can't enable them all
			for( int i = iCustomPlaneOffset; i < iCustomPlanes; ++i )
			{
				g_pShaderAPI->SetClipPlane( i % iMaxClipPlanes, m_CustomClipPlanes[i].fValues );
				g_pShaderAPI->EnableClipPlane( i % iMaxClipPlanes, true );
			}
		}
	}
	else
	{
		//hmm, at most we can make 1 clip plane work
		if( iCustomPlanes == 0 )
		{
			//no planes at all
			g_pShaderAPI->EnableFastClip( false );
			g_pShaderAPI->SetFastClipPlane( fFakePlane );
		}
		else
		{
			//we have to wire the topmost plane into the fast clipping scheme
			g_pShaderAPI->EnableFastClip( true );
			g_pShaderAPI->SetFastClipPlane( m_CustomClipPlanes[iCustomPlanes - 1].fValues );
		}
	}
}


//-----------------------------------------------------------------------------
// Creates/destroys morph data associated w/ a particular material
//-----------------------------------------------------------------------------
IMorph * IMatRenderContext::CreateMorph( MorphFormat_t format, const char *pDebugName )
{
	if ( IsQueued() )
	{
			CannotSupport();
			return nullptr;
	}
	contract_assert( format != 0 );
	IMorph *pMorph = g_pMorphMgr->CreateMorph( );
	pMorph->Init( format, pDebugName );
	return pMorph;
}

void IMatRenderContext::DestroyMorph( IMorph *pMorph )
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, (void (IMatRenderContext::*)(IMorph *))&IMatRenderContext::DestroyMorph, pMorph );
	g_pMorphMgr->DestroyMorph( pMorph );
}

void IMatRenderContext::BindMorph( IMorph *pMorph )
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, (void (IMatRenderContext::*)(IMorph *))&IMatRenderContext::BindMorph, pMorph );
	IMorph *pMorphInternal = pMorph;

	if ( m_pBoundMorph != pMorphInternal )
	{
		m_pBoundMorph = pMorphInternal;

		bool bEnableHWMorph = false;
		if ( pMorphInternal == MATERIAL_MORPH_DECAL )
		{
			bEnableHWMorph = true;
		}
		else if ( pMorphInternal )
		{
			bEnableHWMorph = pMorphInternal->Bind( m_pMorphRenderContext );
		}
		g_pShaderAPI->EnableHWMorphing( bEnableHWMorph );
	}
}

IMesh* IMatRenderContext::GetDynamicMesh( bool buffered, IMesh* pVertexOverride, IMesh* pIndexOverride, IMaterial *pAutoBind )
{
	if ( IsQueued() )
	{
		return GetDynamicMeshEx( 0, buffered, pVertexOverride, pIndexOverride, pAutoBind );
	}
	CVProfScope _( "IMatRenderContext::GetDynamicMesh", 1, VPROF_BUDGETGROUP_OTHER_UNACCOUNTED, true, 0 );
	if( pAutoBind )
	{
		Bind( pAutoBind, nullptr );
	}

	if ( pVertexOverride )
	{
		if ( CompressionType( pVertexOverride->GetVertexFormat() ) != VERTEX_COMPRESSION_NONE )
		{
			// UNDONE: support compressed dynamic meshes if needed (pro: less VB memory, con: time spent compressing)
			DebuggerBreak();
			return nullptr;
		}
	}

	// For anything more than 1 bone, imply the last weight from the 1 - the sum of the others.
	int nCurrentBoneCount = GetCurrentNumBones();
	contract_assert( nCurrentBoneCount <= 4 );
	if ( nCurrentBoneCount > 1 )
	{
		--nCurrentBoneCount;
	}

	return g_pShaderAPI->GetDynamicMesh( GetCurrentMaterialInternal(), nCurrentBoneCount, 
		buffered, pVertexOverride, pIndexOverride);
}

IMesh* IMatRenderContext::GetDynamicMeshEx( VertexFormat_t vertexFormat, bool bBuffered, IMesh* pVertexOverride, IMesh* pIndexOverride, IMaterial *pAutoBind )
{
	if ( IsQueued() )
	{
		if( pAutoBind )
		{
			Bind( pAutoBind, nullptr );
		}

		if ( pVertexOverride && pIndexOverride )
		{
			// Use the new batch API
			DebuggerBreak();
			return nullptr;
		}

		if ( pVertexOverride )
		{
			if ( CompressionType( pVertexOverride->GetVertexFormat() ) != VERTEX_COMPRESSION_NONE )
			{
				// UNDONE: support compressed dynamic meshes if needed (pro: less VB memory, con: time spent compressing)
				DebuggerBreak();
				return nullptr;
			}
		}

		// For anything more than 1 bone, imply the last weight from the 1 - the sum of the others.
		int nCurrentBoneCount = GetCurrentNumBones();
		contract_assert( nCurrentBoneCount <= 4 );
		if ( nCurrentBoneCount > 1 )
		{
			--nCurrentBoneCount;
		}

		m_pQueuedMesh->OnGetDynamicMesh( vertexFormat, ( bBuffered ) ? MQM_BUFFERED : 0, pVertexOverride, pIndexOverride, GetCurrentMaterialInternal(), nCurrentBoneCount );
		return m_pQueuedMesh;
	}
	CVProfScope _( "IMatRenderContext::GetDynamicMesh", 1, VPROF_BUDGETGROUP_OTHER_UNACCOUNTED, true, 0 );
	if( pAutoBind )
	{
		Bind( pAutoBind, nullptr );
	}

	if ( pVertexOverride )
	{
		if ( CompressionType( pVertexOverride->GetVertexFormat() ) != VERTEX_COMPRESSION_NONE )
		{
			// UNDONE: support compressed dynamic meshes if needed (pro: less VB memory, con: time spent compressing)
			DebuggerBreak();
			return nullptr;
		}
	}

	// For anything more than 1 bone, imply the last weight from the 1 - the sum of the others.
	// FIXME: this seems wrong - in common_vs_fxc.h, we only infer the last weight if we have 3 (not 2)
	int nCurrentBoneCount = GetCurrentNumBones();
	contract_assert( nCurrentBoneCount <= 4 );
	if ( nCurrentBoneCount > 1 )
	{
		--nCurrentBoneCount;
	}

	return g_pShaderAPI->GetDynamicMeshEx( GetCurrentMaterialInternal(), vertexFormat, nCurrentBoneCount, 
		bBuffered, pVertexOverride, pIndexOverride );
}


//-----------------------------------------------------------------------------
// Deals with depth range
//-----------------------------------------------------------------------------
void IMatRenderContext::DepthRange( float zNear, float zFar )
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, (void (IMatRenderContext::*)(float, float))&IMatRenderContext::DepthRange, zNear, zFar );
	m_Viewport.m_flMinZ = zNear;
	m_Viewport.m_flMaxZ = zFar;
	g_pShaderAPI->SetViewports( 1, &m_Viewport );
}


//-----------------------------------------------------------------------------
// Private utility function to actually commit the top of the RT/Viewport stack
// to the device.  Only called by the push and pop routines above.
//-----------------------------------------------------------------------------
void IMatRenderContext::CommitRenderTargetAndViewport()
{
	if ( IsQueued() )
		return;
	contract_assert( !m_RenderTargetStack.empty() );

	const RenderTargetStackElement_t &element = m_RenderTargetStack.back();

	for( int rt=0; rt<NELEMS(element.m_pRenderTargets); rt++ )
	{
		// If we're dealing with the back buffer
		if ( element.m_pRenderTargets[rt] == nullptr )
		{
			g_pShaderAPI->SetRenderTargetEx(rt); // No texture parameter here indicates back buffer

			if (rt == 0)										// the first rt sets the viewport
			{
				contract_assert( ImageLoader::SizeInBytes(g_pShaderDevice->GetBackBufferFormat()) <= 4 );
				g_pShaderAPI->EnableLinearColorSpaceFrameBuffer(false);

				// If either dimension is negative, set to full bounds of back buffer
				if ( (element.m_nViewW < 0) || (element.m_nViewH < 0) )
				{
					m_Viewport.m_nTopLeftX = 0;
					m_Viewport.m_nTopLeftY = 0;
					g_pShaderAPI->GetBackBufferDimensions( m_Viewport.m_nWidth, m_Viewport.m_nHeight );
					g_pShaderAPI->SetViewports( 1, &m_Viewport );
				}
				else // use the bounds in the element
				{
					m_Viewport.m_nTopLeftX = element.m_nViewX;
					m_Viewport.m_nTopLeftY = element.m_nViewY;
					m_Viewport.m_nWidth = element.m_nViewW;
					m_Viewport.m_nHeight = element.m_nViewH;
					g_pShaderAPI->SetViewports( 1, &m_Viewport );
				}
			}
		}
		else // We're dealing with a texture
		{
			ITexture *pTexInt = static_cast<ITexture*>(element.m_pRenderTargets[rt]);
			pTexInt->SetRenderTarget( rt, element.m_pDepthTexture );

			if (rt == 0)
			{
				if( ( element.m_pRenderTargets[rt]->GetImageFormat() == IMAGE_FORMAT_RGBA16161616F ) ||
					( element.m_pRenderTargets[rt]->GetImageFormat() == IMAGE_FORMAT_RGBA32323232F )  ||
					( element.m_pRenderTargets[rt]->GetImageFormat() == IMAGE_FORMAT_R32F ) )
				{
					g_pShaderAPI->EnableLinearColorSpaceFrameBuffer( true );
				}
				else
				{
					g_pShaderAPI->EnableLinearColorSpaceFrameBuffer( false );
				}

				// If either dimension is negative, set to full bounds of target
				if ( (element.m_nViewW < 0) || (element.m_nViewH < 0) )
				{
					m_Viewport.m_nTopLeftX = 0;
					m_Viewport.m_nTopLeftY = 0;
					m_Viewport.m_nWidth = element.m_pRenderTargets[rt]->GetActualWidth();
					m_Viewport.m_nHeight = element.m_pRenderTargets[rt]->GetActualHeight();
					g_pShaderAPI->SetViewports( 1, &m_Viewport );
				}
				else // use the bounds passed in
				{
					m_Viewport.m_nTopLeftX = element.m_nViewX;
					m_Viewport.m_nTopLeftY = element.m_nViewY;
					m_Viewport.m_nWidth = element.m_nViewW;
					m_Viewport.m_nHeight = element.m_nViewH;
					g_pShaderAPI->SetViewports( 1, &m_Viewport );
				}
			}
		}
	}
}


void IMatRenderContext::SetFrameBufferCopyTextureCommon( ITexture *pTexture, int textureIndex )
{
	if( textureIndex < 0 || textureIndex > MAX_FB_TEXTURES )
	{
		contract_assert( 0 );
		return;
	}

	// FIXME: Do I need to increment/decrement ref counts here, or assume that the app is going to do it?
	m_pCurrentFrameBufferCopyTexture[textureIndex] = pTexture;
}

void IMatRenderContext::SetFrameBufferCopyTexture( ITexture *pTexture, int textureIndex )
{
	if ( IsQueued() )
	{
		SetFrameBufferCopyTextureCommon( pTexture, textureIndex ); m_queue.QueueCall( m_pHardwareContext, (void (IMatRenderContext::*)(ITexture *, int))&IMatRenderContext::SetFrameBufferCopyTexture, pTexture, textureIndex );
		return;
	}
	if( textureIndex < 0 || textureIndex > MAX_FB_TEXTURES )
	{
		contract_assert( 0 );
		return;
	}
	// FIXME: Do I need to increment/decrement ref counts here, or assume that the app is going to do it?
	m_pCurrentFrameBufferCopyTexture[textureIndex] = pTexture;
}

void IMatRenderContext::BindLocalCubemap( ITexture *pTexture )
{
	if( pTexture )
	{
		m_pLocalCubemapTexture = pTexture;
	}
	else
	{
		m_pLocalCubemapTexture = TextureManager()->ErrorTexture();
	}
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, (void (IMatRenderContext::*)(ITexture *))&IMatRenderContext::BindLocalCubemap, pTexture );
	if ( g_pShaderDevice->IsUsingGraphics() )
	{
		if( pTexture )
		{
			ITexture *pTextureInternal = static_cast<ITexture*>( pTexture );
			g_pShaderAPI->SetStandardTextureHandle( TEXTURE_LOCAL_ENV_CUBEMAP, pTextureInternal->GetTextureHandle( 0 ) ); 
		}
		else
		{
			g_pShaderAPI->SetStandardTextureHandle( TEXTURE_LOCAL_ENV_CUBEMAP, INVALID_SHADERAPI_TEXTURE_HANDLE ); 
		}
	}
}

void IMatRenderContext::SetNonInteractiveLogoTexture( ITexture *pTexture, float flNormalizedX, float flNormalizedY, float flNormalizedW, float flNormalizedH )
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, (void (IMatRenderContext::*)(ITexture *, float, float, float, float))&IMatRenderContext::SetNonInteractiveLogoTexture, pTexture, flNormalizedX, flNormalizedY, flNormalizedW, flNormalizedH );
	m_pNonInteractiveLogo.Init( pTexture );
	m_flLogoNormalizedX = flNormalizedX;
	m_flLogoNormalizedY = flNormalizedY;
	m_flLogoNormalizedW = flNormalizedW;
	m_flLogoNormalizedH = flNormalizedH;
}

void IMatRenderContext::SetNonInteractivePacifierTexture( ITexture *pTexture, float flNormalizedX, float flNormalizedY, float flNormalizedSize )
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, (void (IMatRenderContext::*)(ITexture *, float, float, float))&IMatRenderContext::SetNonInteractivePacifierTexture, pTexture, flNormalizedX, flNormalizedY, flNormalizedSize );
	m_pNonInteractivePacifier.Init( pTexture );
	m_flNormalizedX = flNormalizedX;
	m_flNormalizedY = flNormalizedY;
	m_flNormalizedSize = flNormalizedSize;
}

void IMatRenderContext::SetNonInteractiveTempFullscreenBuffer( ITexture *pTexture, MaterialNonInteractiveMode_t mode )
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, (void (IMatRenderContext::*)(ITexture *, MaterialNonInteractiveMode_t))&IMatRenderContext::SetNonInteractiveTempFullscreenBuffer, pTexture, mode );
	if ( mode != MATERIAL_NON_INTERACTIVE_MODE_NONE )
	{
		m_pNonInteractiveTempFullscreenBuffer[mode].Init( pTexture );
	}
}

void IMatRenderContext::RefreshFrontBufferNonInteractive()
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, (void (IMatRenderContext::*)())&IMatRenderContext::RefreshFrontBufferNonInteractive);
	g_pShaderDevice->RefreshFrontBufferNonInteractive();
}

void IMatRenderContext::EnableNonInteractiveMode( MaterialNonInteractiveMode_t mode )
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, (void (IMatRenderContext::*)(MaterialNonInteractiveMode_t))&IMatRenderContext::EnableNonInteractiveMode, mode );
	m_NonInteractiveMode = mode;
	if ( mode == MATERIAL_NON_INTERACTIVE_MODE_NONE )
	{
		g_pShaderDevice->EnableNonInteractiveMode( mode );
	}
	else
	{
		ShaderNonInteractiveInfo_t info;

		// background
		ITexture *pTexInternal = static_cast<ITexture*>( (ITexture*)m_pNonInteractiveTempFullscreenBuffer[mode] );
		info.m_hTempFullscreenTexture = pTexInternal ? pTexInternal->GetTextureHandle(0) : INVALID_SHADERAPI_TEXTURE_HANDLE;

		// logo
		info.m_flLogoNormalizedX = m_flLogoNormalizedX;
		info.m_flLogoNormalizedY = m_flLogoNormalizedY;
		info.m_flLogoNormalizedW = m_flLogoNormalizedW;
		info.m_flLogoNormalizedH = m_flLogoNormalizedH;

		ITexture *pTexLogoInternal = static_cast<ITexture*>( (ITexture*)m_pNonInteractiveLogo );
		info.m_hLogoTexture = pTexLogoInternal ? pTexLogoInternal->GetTextureHandle(0) : INVALID_SHADERAPI_TEXTURE_HANDLE;

		// pacifier
		info.m_flNormalizedX = m_flNormalizedX;
		info.m_flNormalizedY = m_flNormalizedY;
		info.m_flNormalizedSize = m_flNormalizedSize;

		ITexture *pTexPacifierInternal = static_cast<ITexture*>( (ITexture*)m_pNonInteractivePacifier );
		info.m_nPacifierCount = pTexPacifierInternal ? pTexPacifierInternal->GetNumAnimationFrames() : 0;
		for ( int i = 0; i < info.m_nPacifierCount; ++i )
		{
			info.m_pPacifierTextures[i] = pTexPacifierInternal->GetTextureHandle( i ); 
		}

		g_pShaderDevice->EnableNonInteractiveMode( mode, &info );
	}
}

void IMatRenderContext::SetRenderTargetExCommon( int nRenderTargetID, ITexture *pNewTarget )
{
	// Verify valid top of RT stack
	contract_assert( !m_RenderTargetStack.empty() );

	// Reset the top of stack to the new target with old viewport
	RenderTargetStackElement_t newTOS = m_RenderTargetStack.back();
	newTOS.m_pRenderTargets[nRenderTargetID] = pNewTarget;
	m_RenderTargetStack.pop_back();
	m_RenderTargetStack.push_back( newTOS );
}

void IMatRenderContext::SetRenderTargetEx( int nRenderTargetID, ITexture *pNewTarget )
{
	if ( IsQueued() )
	{
		SetRenderTargetExCommon( nRenderTargetID, pNewTarget );

		m_queue.QueueCall( m_pHardwareContext, &IMatRenderContext::SetRenderTargetEx, nRenderTargetID, pNewTarget );
		return;
	}
	// Verify valid top of RT stack
	contract_assert( !m_RenderTargetStack.empty() );

	// Grab the old target
	ITexture *pOldTarget = m_RenderTargetStack.back().m_pRenderTargets[nRenderTargetID];

	SetRenderTargetExCommon( nRenderTargetID, pNewTarget );

	// If we're actually changing render targets
	if( pNewTarget != pOldTarget )
	{
		// If we're going to render to the back buffer
		if ( pNewTarget == nullptr )
		{
			if ( nRenderTargetID == 0)						// reset viewport on set of rt 0
			{
				m_Viewport.m_nTopLeftX = 0;
				m_Viewport.m_nTopLeftY = 0;
				g_pShaderAPI->GetBackBufferDimensions( m_Viewport.m_nWidth, m_Viewport.m_nHeight ); 
				g_pShaderAPI->SetViewports( 1, &m_Viewport ); 
			}
			g_pShaderAPI->SetRenderTargetEx( nRenderTargetID ); // No parameter here indicates back buffer
		}
		else
		{
			// If we're going to render to a texture
			// Make sure the texture is a render target...
			bool reset = true;
			if ( nRenderTargetID == 0 )
			{
				// reset vp on change of rt#0
				m_Viewport.m_nTopLeftX = 0;
				m_Viewport.m_nTopLeftY = 0;
				m_Viewport.m_nWidth = pNewTarget->GetActualWidth();
				m_Viewport.m_nHeight = pNewTarget->GetActualHeight();
				g_pShaderAPI->SetViewports( 1, &m_Viewport ); 
			}

			ITexture *pTexInt = static_cast<ITexture*>(pNewTarget);
			if ( pTexInt )
			{
				reset = !pTexInt->SetRenderTarget( nRenderTargetID );
				if ( reset )
				{
					g_pShaderAPI->SetRenderTargetEx( nRenderTargetID );
				}
			}

			if ( pNewTarget && ( ( pNewTarget->GetImageFormat() == IMAGE_FORMAT_RGBA16161616F ) || 
				                 ( pNewTarget->GetImageFormat() == IMAGE_FORMAT_RGBA32323232F ) ) ||
								 ( pNewTarget->GetImageFormat() == IMAGE_FORMAT_R32F ) )
			{
				g_pShaderAPI->EnableLinearColorSpaceFrameBuffer( true );
			}
			else
			{
				g_pShaderAPI->EnableLinearColorSpaceFrameBuffer( false );
			}
		}
	}
	CommitRenderTargetAndViewport();
}


void IMatRenderContext::GetRenderTargetDimensions( int &width, int &height ) const
{
	if ( IsQueued() )
	{
		// Target at top of stack
		ITexture *pTOS = m_RenderTargetStack.back().m_pRenderTargets[0];

		// If top of stack isn't the back buffer, get dimensions from the texture
		if ( pTOS != nullptr )
		{
			width = pTOS->GetActualWidth();
			height = pTOS->GetActualHeight();
		}
		else // otherwise, get them from the shader API
		{
			width = m_WidthBackBuffer;
			height = m_HeightBackBuffer;
		}
		return;
	}
	// Target at top of stack
	ITexture *pTOS = m_RenderTargetStack.back().m_pRenderTargets[0];

	// If top of stack isn't the back buffer, get dimensions from the texture
	if ( pTOS != nullptr )
	{
		width = pTOS->GetActualWidth();
		height = pTOS->GetActualHeight();
	}
	else // otherwise, get them from the shader API
	{
		g_pShaderAPI->GetBackBufferDimensions( width, height );
	}
}


//-----------------------------------------------------------------------------
// What are the lightmap dimensions?
//-----------------------------------------------------------------------------
void IMatRenderContext::GetLightmapDimensions( int *w, int *h )
{
	if ( IsQueued() )
	{
		CannotSupport();
		return;
	}
	*w = GetMaterialSystem()->GetLightmapWidth( GetLightmapPage() );
	*h = GetMaterialSystem()->GetLightmapHeight( GetLightmapPage() );
}


//-----------------------------------------------------------------------------
// FIXME: This is a hack required for NVidia/XBox, can they fix in drivers?
//-----------------------------------------------------------------------------
void IMatRenderContext::DrawScreenSpaceQuad( IMaterial* pMaterial )
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, (void (IMatRenderContext::*)(IMaterial *))&IMatRenderContext::DrawScreenSpaceQuad, pMaterial );
	// This is required because the texture coordinates for NVidia reading
	// out of non-power-of-two textures is borked
	int w, h;

	GetRenderTargetDimensions( w, h );
	if ( ( w == 0 ) || ( h == 0 ) )
		return;

	// This is the size of the back-buffer we're reading from.
	int bw, bh;
	bw = w; bh = h;

	/* FIXME: Get this to work in hammer/engine integration
	if ( m_pRenderTargetTexture )
	{
	}
	else
	{
		MaterialVideoMode_t mode;
		GetDisplayMode( mode );
		if ( ( mode.m_Width == 0 ) || ( mode.m_Height == 0 ) )
			return;
		bw = mode.m_Width;
		bh = mode.m_Height;
	}
	*/

	float s0, t0;
	float s1, t1;

	float flOffsetS = (bw != 0.0f) ? 1.0f / bw : 0.0f;
	float flOffsetT = (bh != 0.0f) ? 1.0f / bh : 0.0f;
	s0 = 0.5f * flOffsetS;
	t0 = 0.5f * flOffsetT;
	s1 = (w-0.5f) * flOffsetS;
	t1 = (h-0.5f) * flOffsetT;

	Bind( pMaterial );
	IMesh* pMesh = GetDynamicMesh( true );

	MatrixMode( MATERIAL_VIEW );
	PushMatrix();
	LoadIdentity();

	MatrixMode( MATERIAL_PROJECTION );
	PushMatrix();
	LoadIdentity();

	CMeshBuilder meshBuilder;
	meshBuilder.Begin( pMesh, MATERIAL_QUADS, 1 );

	meshBuilder.Position3f( -1.0f, -1.0f, 0.0f );
	meshBuilder.TangentS3f( 0.0f, 1.0f, 0.0f );
	meshBuilder.TangentT3f( 1.0f, 0.0f, 0.0f );
	meshBuilder.Normal3f( 0.0f, 0.0f, 1.0f );
	meshBuilder.TexCoord2f( 0, s0, t1 );
	meshBuilder.AdvanceVertex();

	meshBuilder.Position3f( -1.0f, 1, 0.0f );
	meshBuilder.TangentS3f( 0.0f, 1.0f, 0.0f );
	meshBuilder.TangentT3f( 1.0f, 0.0f, 0.0f );
	meshBuilder.Normal3f( 0.0f, 0.0f, 1.0f );
	meshBuilder.TexCoord2f( 0, s0, t0 );
	meshBuilder.AdvanceVertex();

	meshBuilder.Position3f( 1, 1, 0.0f );
	meshBuilder.TangentS3f( 0.0f, 1.0f, 0.0f );
	meshBuilder.TangentT3f( 1.0f, 0.0f, 0.0f );
	meshBuilder.Normal3f( 0.0f, 0.0f, 1.0f );
	meshBuilder.TexCoord2f( 0, s1, t0 );
	meshBuilder.AdvanceVertex();

	meshBuilder.Position3f( 1, -1.0f, 0.0f );
	meshBuilder.TangentS3f( 0.0f, 1.0f, 0.0f );
	meshBuilder.TangentT3f( 1.0f, 0.0f, 0.0f );
	meshBuilder.Normal3f( 0.0f, 0.0f, 1.0f );
	meshBuilder.TexCoord2f( 0, s1, t1 );
	meshBuilder.AdvanceVertex();

	meshBuilder.End();
	pMesh->Draw();

	MatrixMode( MATERIAL_VIEW );
	PopMatrix();

	MatrixMode( MATERIAL_PROJECTION );
	PopMatrix();
}

void IMatRenderContext::DrawScreenSpaceRectangle( 
	IMaterial *pMaterial,
	int destx, int desty,
	int width, int height,
	float src_texture_x0, float src_texture_y0,			// which texel you want to appear at
	// destx/y
	float src_texture_x1, float src_texture_y1,			// which texel you want to appear at
	// destx+width-1, desty+height-1
	int src_texture_width, int src_texture_height,		// needed for fixup
	void *pClientRenderable,
	int nXDice, int nYDice )							// Amount to tessellate the quad
{
	if ( IsQueued() )
	{
		IMaterial *pRealTimeVersionMaterial = ((IMaterial *)pMaterial);
		pRealTimeVersionMaterial->CallBindProxy( pClientRenderable, &m_queue );
		m_queue.QueueCall( m_pHardwareContext, &IMatRenderContext::DrawScreenSpaceRectangle, pMaterial, destx, desty, width, height, src_texture_x0, src_texture_y0, src_texture_x1, src_texture_y1,	src_texture_width, src_texture_height, pClientRenderable, nXDice, nYDice );
		return;
	}

	pMaterial = ((IMaterial *)pMaterial);

	::DrawScreenSpaceRectangle( pMaterial, destx, desty, width, height, 
		src_texture_x0, src_texture_y0,	src_texture_x1, src_texture_y1,
		src_texture_width, src_texture_height, pClientRenderable, nXDice, nYDice );
	return;
}

static int CompareVertexFormats( VertexFormat_t Fmt1, VertexFormat_t Fmt2 )
{

	if ( Fmt1 != Fmt2 )
	{
		if ( Fmt1 > Fmt2 )
			return 1;
		else
			return -1;
	}
	else
		return 0;
}

int IMatRenderContext::CompareMaterialCombos( IMaterial *pMaterial1, IMaterial *pMaterial2, int lightMapID1, int lightMapID2 )
{
	if ( IsQueued() )
	{

			CannotSupport();
			return 0;
	}
	pMaterial1 = ((IMaterial *)pMaterial1); //always work with the real time version of materials internally.
	pMaterial2 = ((IMaterial *)pMaterial2); //always work with the real time version of materials internally.

	IMaterial *pMat1 = (IMaterial *)pMaterial1;
	IMaterial *pMat2 = (IMaterial *)pMaterial2;
	ShaderRenderState_t *pState1 = pMat1->GetRenderState();
	ShaderRenderState_t *pState2 = pMat2->GetRenderState();
	int dPass = pState2->m_pSnapshots->m_nPassCount - pState1->m_pSnapshots->m_nPassCount;
	if ( dPass )
		return dPass;

	if ( pState1->m_pSnapshots->m_nPassCount > 1 )
	{
		int dFormat = CompareVertexFormats( pMat1->GetVertexFormat(), pMat2->GetVertexFormat() );
		if ( dFormat )
			return dFormat;
	}

	for ( int i = 0; i < pState1->m_pSnapshots->m_nPassCount; i++ )
	{
		// UNDONE: Compare snapshots in the shaderapi?
		int dSnapshot = pState1->m_pSnapshots->m_Snapshot[i] - pState2->m_pSnapshots->m_Snapshot[i];
		if ( dSnapshot )
		{
			dSnapshot = g_pShaderAPI->CompareSnapshots( pState1->m_pSnapshots->m_Snapshot[i], pState2->m_pSnapshots->m_Snapshot[i] );
			if ( dSnapshot )
				return dSnapshot;
		}
	}

	int dFormat = CompareVertexFormats( pMat1->GetVertexFormat(), pMat2->GetVertexFormat() );
	if ( dFormat )
		return dFormat;

	IMaterialVar **pParams1 = pMat1->GetShaderParams();
	IMaterialVar **pParams2 = pMat2->GetShaderParams();

	if( pParams1[BASETEXTURE]->GetType() == MATERIAL_VAR_TYPE_TEXTURE ||
		pParams2[BASETEXTURE]->GetType() == MATERIAL_VAR_TYPE_TEXTURE )
	{
		if( pParams1[BASETEXTURE]->GetType() != pParams2[BASETEXTURE]->GetType() )
		{
			return pParams2[BASETEXTURE]->GetType() - pParams1[BASETEXTURE]->GetType();
		}
		int dBaseTexture = V_stricmp( pParams1[BASETEXTURE]->GetTextureValue()->GetName(), pParams2[BASETEXTURE]->GetTextureValue()->GetName() );
		if ( dBaseTexture )
			return dBaseTexture;
	}

	int dLightmap = lightMapID1 - lightMapID2;
	if ( dLightmap )
		return dLightmap;

	if ( pMat1 > pMat2 ) 
		return 1;
	if ( pMat1 < pMat2 )
		return -1;
	return 0;
}


void IMatRenderContext::BindCommon( IMaterial *pMaterial, void *proxyData )
{
	IMaterial *material = static_cast<IMaterial *>( pMaterial );

	if ( !material )
	{
		Warning( "Programming error: IMatRenderContext::Bind: NULL material\n" );
		material = static_cast<IMaterial *>( g_pErrorMaterial );
	}

	material = material; //always work with the real time versions of materials internally

	if ( m_pCurrentMaterial != material )
	{
		if( !material->IsPrecached() )
		{
			// This model is supposed to come in like this, skip the warning message
			if( V_strcmp(material->GetName(), "engine/preloadtexture" ) != 0 )
			{
				DevWarning( "Binding uncached material \"%s\", artificially incrementing refcount\n", material->GetName() );
			}

			material->ArtificialAddRef();
			material->Precache();
		}
		m_pCurrentMaterial = material;
	}

	m_pCurrentProxyData = proxyData;
}

void IMatRenderContext::Bind( IMaterial *pMaterial, void *proxyData )
{
	if ( IsQueued() )
	{
		if ( !pMaterial )
		{
			if( !g_pErrorMaterial )
				return;
			pMaterial = static_cast<IMaterial *>( g_pErrorMaterial );
		}
		else
		{
			pMaterial = static_cast< IMaterial*>( pMaterial ); //always work with the real time versions of materials internally
		}

		m_pCurrentMaterial = static_cast< IMaterial*>( pMaterial );
		m_pCurrentProxyData = proxyData;

		if ( !m_pCurrentMaterial->HasQueueFriendlyProxies() )
		{
			// We've always gotta call the bind proxy (assuming there is one)
			// so we can copy off the material vars at this point.
			// However in case the material must have proxies bound on QMS then we don't call bind proxies
			// now and rely on queued material bind to setup proxies on QMS.
			m_pCurrentMaterial->CallBindProxy( proxyData, &m_queue );
		}

		m_queue.QueueCall( m_pHardwareContext, &IMatRenderContext::Bind, pMaterial, proxyData );
		return;
	}
	IMaterial *material = static_cast<IMaterial *>( pMaterial );

	if ( !material )
	{
		if ( !g_pErrorMaterial )
			return;

		Warning( "Programming error: IMatRenderContext::Bind: NULL material\n" );
		material = static_cast<IMaterial *>( g_pErrorMaterial );
	}

	material = material; //always work with the real time versions of materials internally

	if (g_config.bDrawFlat && !material->NoDebugOverride())
	{
		material = static_cast<IMaterial *>( GetDrawFlatMaterial() );
	}

	BindCommon( pMaterial, proxyData );

	IMaterial* pMatInternal = GetCurrentMaterialInternal();
	contract_assert( pMatInternal );

	// We've always gotta call the bind proxy
	SyncMatrices();
	if ( GetMaterialSystem()->GetThreadMode() == MATERIAL_SINGLE_THREADED || pMatInternal->HasQueueFriendlyProxies() )
	{
		pMatInternal->CallBindProxy( proxyData, nullptr );
	}
	g_pShaderAPI->Bind( GetCurrentMaterialInternal() );
}

void IMatRenderContext::CopyRenderTargetToTextureEx( ITexture *pTexture, int nRenderTargetID, Rect_t *pSrcRect, Rect_t *pDstRect )
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, &IMatRenderContext::CopyRenderTargetToTextureEx, pTexture, nRenderTargetID, ( pSrcRect ) ? &m_queue.Copy(*pSrcRect) : nullptr, ( pDstRect ) ? &m_queue.Copy(*pDstRect) : nullptr );
	if ( !pTexture )
	{
		contract_assert( 0 );
		return;
	}

	GetMaterialSystem()->Flush( false );
	ITexture *pTextureInternal = (ITexture *)pTexture;

	pTextureInternal->CopyFrameBufferToMe( nRenderTargetID, pSrcRect, pDstRect );
}

void IMatRenderContext::CopyRenderTargetToTexture( ITexture *pTexture )
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, (void (IMatRenderContext::*)(ITexture *))&IMatRenderContext::CopyRenderTargetToTexture, pTexture );
	CopyRenderTargetToTextureEx( pTexture, 0, nullptr );
}


void IMatRenderContext::CopyTextureToRenderTargetEx( int nRenderTargetID, ITexture *pTexture, Rect_t *pSrcRect, Rect_t *pDstRect )
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, &IMatRenderContext::CopyTextureToRenderTargetEx, nRenderTargetID, pTexture, ks::envelope<Rect_t>(pSrcRect), ks::envelope<Rect_t>(pDstRect) );
	if ( !pTexture )
	{
		contract_assert( 0 );
		return;
	}

	GetMaterialSystem()->Flush( false );
	ITexture *pTextureInternal = (ITexture *)pTexture;

	pTextureInternal->CopyMeToFrameBuffer( nRenderTargetID, pSrcRect, pDstRect );
}


void IMatRenderContext::ClearBuffers( bool bClearColor, bool bClearDepth, bool bClearStencil )
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, (void (IMatRenderContext::*)(bool, bool, bool))&IMatRenderContext::ClearBuffers, bClearColor, bClearDepth, bClearStencil );
	// DXVK: Dx9Device()->Clear() depth-only clears are non-functional.
	// Route any depth clear through the fullscreen-quad path.
	if ( bClearDepth )
	{
		g_pShaderAPI->ClearBuffersObeyStencil( bClearColor, true );
		if ( bClearStencil )
		{
			int width, height;
			GetRenderTargetDimensions( width, height );
			g_pShaderAPI->ClearBuffers( false, false, true, width, height );
		}
		return;
	}
	int width, height;
	GetRenderTargetDimensions( width, height );
	g_pShaderAPI->ClearBuffers( bClearColor, bClearDepth, bClearStencil, width, height );
}

void IMatRenderContext::DrawClearBufferQuad( unsigned char r, unsigned char g, unsigned char b, unsigned char a, bool bClearColor, bool bClearAlpha, bool bClearDepth )
{
	if ( IsQueued() )
	{
		CannotSupport();
		return;
	}
	IMaterial *pClearMaterial = GetBufferClearObeyStencil( bClearColor + ( bClearAlpha << 1 ) + ( bClearDepth << 2 ) );
	Bind( pClearMaterial );

	IMesh* pMesh = GetDynamicMesh( true );

	MatrixMode( MATERIAL_MODEL );
	PushMatrix();
	LoadIdentity();

	MatrixMode( MATERIAL_VIEW );
	PushMatrix();
	LoadIdentity();

	MatrixMode( MATERIAL_PROJECTION );
	PushMatrix();
	LoadIdentity();

	float flDepth = GetMaterialSystem()->GetConfig().bReverseDepth ? 0.0f : 1.0f;

	CMeshBuilder meshBuilder;
	meshBuilder.Begin( pMesh, MATERIAL_QUADS, 1 );

	//1.1 instead of 1.0 to fix small borders around the edges in full screen with anti-aliasing enabled
	meshBuilder.Position3f( -1.1f, -1.1f, flDepth );
	meshBuilder.Color4ub( r, g, b, a );
	meshBuilder.AdvanceVertex();

	meshBuilder.Position3f( -1.1f, 1.1f, flDepth );
	meshBuilder.Color4ub( r, g, b, a );
	meshBuilder.AdvanceVertex();

	meshBuilder.Position3f( 1.1f, 1.1f, flDepth );
	meshBuilder.Color4ub( r, g, b, a );
	meshBuilder.AdvanceVertex();

	meshBuilder.Position3f( 1.1f, -1.1f, flDepth );
	meshBuilder.Color4ub( r, g, b, a );
	meshBuilder.AdvanceVertex();

	meshBuilder.End();
	pMesh->Draw();

	MatrixMode( MATERIAL_MODEL );
	PopMatrix();

	MatrixMode( MATERIAL_VIEW );
	PopMatrix();

	MatrixMode( MATERIAL_PROJECTION );
	PopMatrix();
}


//-----------------------------------------------------------------------------
// Should really be called SetViewport
//-----------------------------------------------------------------------------
void IMatRenderContext::Viewport( int x, int y, int width, int height )
{
	// Verify valid top of RT stack
	contract_assert( !m_RenderTargetStack.empty() );

	// Reset the top of stack to the new viewport
	RenderTargetStackElement_t newTOS;
	std::memcpy(&newTOS,&(m_RenderTargetStack.back()),sizeof(newTOS));
	newTOS.m_nViewX = x;
	newTOS.m_nViewY = y;
	newTOS.m_nViewW = width;
	newTOS.m_nViewH = height;

	m_RenderTargetStack.pop_back();
	m_RenderTargetStack.push_back( newTOS );
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, &IMatRenderContext::Viewport, x, y, width, height );
	// If either dimension is negative, set to full bounds of current target
	if ( (width < 0) || (height < 0) )
	{
		ITexture *pTarget = m_RenderTargetStack.back().m_pRenderTargets[0];

		// If target is the back buffer
		if ( pTarget == nullptr )
		{
			m_Viewport.m_nTopLeftX = 0;
			m_Viewport.m_nTopLeftY = 0;
			g_pShaderAPI->GetBackBufferDimensions( m_Viewport.m_nWidth, m_Viewport.m_nHeight );
			g_pShaderAPI->SetViewports( 1, &m_Viewport );
		}
		else // target is a texture
		{
			m_Viewport.m_nTopLeftX = 0;
			m_Viewport.m_nTopLeftY = 0;
			m_Viewport.m_nWidth = pTarget->GetActualWidth();
			m_Viewport.m_nHeight = pTarget->GetActualHeight();
			g_pShaderAPI->SetViewports( 1, &m_Viewport );
		}
	}
	else // use the bounds passed in
	{
		m_Viewport.m_nTopLeftX = x;
		m_Viewport.m_nTopLeftY = y;
		m_Viewport.m_nWidth = width;
		m_Viewport.m_nHeight = height;
		g_pShaderAPI->SetViewports( 1, &m_Viewport );
	}
}

void IMatRenderContext::GetViewport( int& x, int& y, int& width, int& height ) const
{
	if ( IsQueued() )
	{
		// Verify valid top of RT stack
		contract_assert( !m_RenderTargetStack.empty() );

		// Grab the top of stack
		const RenderTargetStackElement_t& element = m_RenderTargetStack.back();

		// If either dimension is negative, set to full bounds of current target
		if ( (element.m_nViewW < 0) || (element.m_nViewH < 0) )
		{
			// Viewport origin at target origin
			x = y = 0;

			// If target is back buffer
			if ( element.m_pRenderTargets[0] == nullptr )
			{
				width = m_WidthBackBuffer;
				height = m_HeightBackBuffer;
			}
			else // if target is texture
			{
				width = element.m_pRenderTargets[0]->GetActualWidth();
				height = element.m_pRenderTargets[0]->GetActualHeight();
			}
		}
		else // use the bounds from the stack directly
		{
			x = element.m_nViewX;
			y = element.m_nViewY;
			width = element.m_nViewW;
			height = element.m_nViewH;
		}
		return;
	}
	// Verify valid top of RT stack
	contract_assert( !m_RenderTargetStack.empty() );

	// Grab the top of stack
	const RenderTargetStackElement_t& element = m_RenderTargetStack.back();

	// If either dimension is not positive, set to full bounds of current target
	if ( (element.m_nViewW <= 0) || (element.m_nViewH <= 0) )
	{
		// Viewport origin at target origin
		x = y = 0;

		// If target is back buffer
		if ( element.m_pRenderTargets[0] == nullptr )
		{
			g_pShaderAPI->GetBackBufferDimensions( width, height );
		}
		else // if target is texture
		{
			width = element.m_pRenderTargets[0]->GetActualWidth();
			height = element.m_pRenderTargets[0]->GetActualHeight();
		}
	}
	else // use the bounds from the stack directly
	{
		x = element.m_nViewX;
		y = element.m_nViewY;
		width = element.m_nViewW;
		height = element.m_nViewH;
	}
}



//-----------------------------------------------------------------------------
// Methods related to user clip planes
//-----------------------------------------------------------------------------
void IMatRenderContext::UpdateHeightClipUserClipPlane()
{
	if ( IsQueued() )
		return;
	PlaneStackElement pse;
	pse.bHack_IsHeightClipPlane = true;

	int iExistingHeightClipPlaneIndex;
	for( iExistingHeightClipPlaneIndex = std::ssize( m_CustomClipPlanes ); --iExistingHeightClipPlaneIndex >= 0; )
	{
		if( m_CustomClipPlanes[iExistingHeightClipPlaneIndex].bHack_IsHeightClipPlane )
			break;
	}

	switch( m_HeightClipMode )
	{
	case MATERIAL_HEIGHTCLIPMODE_DISABLE:
		if( iExistingHeightClipPlaneIndex != -1 )
			m_CustomClipPlanes.erase( m_CustomClipPlanes.begin() + iExistingHeightClipPlaneIndex );
		break;
	case MATERIAL_HEIGHTCLIPMODE_RENDER_ABOVE_HEIGHT:
		pse.fValues[0] = 0.0f;
		pse.fValues[1] = 0.0f;
		pse.fValues[2] = 1.0f;
		pse.fValues[3] = m_HeightClipZ;
		if( iExistingHeightClipPlaneIndex != -1 )
		{
			std::memcpy( m_CustomClipPlanes.data() + iExistingHeightClipPlaneIndex, &pse, sizeof( PlaneStackElement ) );
		}
		else
		{
			m_CustomClipPlanes.push_back( pse );
		}
		break;
	case MATERIAL_HEIGHTCLIPMODE_RENDER_BELOW_HEIGHT:
		pse.fValues[0] = 0.0f;
		pse.fValues[1] = 0.0f;
		pse.fValues[2] = -1.0f;
		pse.fValues[3] = -m_HeightClipZ;
		if( iExistingHeightClipPlaneIndex != -1 )
		{
			std::memcpy( m_CustomClipPlanes.data() + iExistingHeightClipPlaneIndex, &pse, sizeof( PlaneStackElement ) );
		}
		else
		{
			m_CustomClipPlanes.push_back( pse );
		}
		break;
	};

	ApplyCustomClipPlanes();

	/*switch( m_HeightClipMode )
	{
	case MATERIAL_HEIGHTCLIPMODE_DISABLE:
		g_pShaderAPI->EnableClipPlane( 0, false );
		break;
	case MATERIAL_HEIGHTCLIPMODE_RENDER_ABOVE_HEIGHT:
		plane[0] = 0.0f;
		plane[1] = 0.0f;
		plane[2] = 1.0f;
		plane[3] = m_HeightClipZ;
		g_pShaderAPI->SetClipPlane( 0, plane );
		g_pShaderAPI->EnableClipPlane( 0, true );
		break;
	case MATERIAL_HEIGHTCLIPMODE_RENDER_BELOW_HEIGHT:
		plane[0] = 0.0f;
		plane[1] = 0.0f;
		plane[2] = -1.0f;
		plane[3] = -m_HeightClipZ;
		g_pShaderAPI->SetClipPlane( 0, plane );
		g_pShaderAPI->EnableClipPlane( 0, true );
		break;
	}*/
}


//-----------------------------------------------------------------------------
// Lightmap stuff
//-----------------------------------------------------------------------------
void IMatRenderContext::BindLightmapPageCommon( int lightmapPageID )
{
	m_lightmapPageID = lightmapPageID;
}

void IMatRenderContext::BindLightmapPage( int lightmapPageID )
{
	if ( IsQueued() )
	{
		BindLightmapPageCommon( lightmapPageID ); m_queue.QueueCall( m_pHardwareContext, (void (IMatRenderContext::*)(int))&IMatRenderContext::BindLightmapPage, lightmapPageID );
		return;
	}
	if ( m_lightmapPageID == lightmapPageID )
		return;

	if ( g_pShaderDevice->IsUsingGraphics() )
	{
		g_pShaderAPI->SetStandardTextureHandle( TEXTURE_LIGHTMAP, GetLightmapTexture( lightmapPageID ) ); 
		g_pShaderAPI->SetStandardTextureHandle( TEXTURE_PAINT, GetPaintmapTexture( lightmapPageID ) ); 
	}

	BindLightmapPageCommon( lightmapPageID );
}

void IMatRenderContext::BindLightmapTexture( ITexture *pLightmapTexture )
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, (void (IMatRenderContext::*)(ITexture *))&IMatRenderContext::BindLightmapTexture, pLightmapTexture );
	if ( ( m_lightmapPageID == MATERIAL_SYSTEM_LIGHTMAP_PAGE_USER_DEFINED ) && ( m_pUserDefinedLightmap == pLightmapTexture ) )
		return;

	if ( pLightmapTexture )
	{
		pLightmapTexture->IncrementReferenceCount();
	}
	if ( m_pUserDefinedLightmap )
	{
		m_pUserDefinedLightmap->DecrementReferenceCount();
	}
	m_pUserDefinedLightmap = static_cast<ITexture*>( pLightmapTexture );

	m_lightmapPageID = MATERIAL_SYSTEM_LIGHTMAP_PAGE_USER_DEFINED;
	if ( g_pShaderDevice->IsUsingGraphics() )
	{
		g_pShaderAPI->SetStandardTextureHandle( TEXTURE_LIGHTMAP, GetLightmapTexture( m_lightmapPageID ) ); 
		g_pShaderAPI->SetStandardTextureHandle( TEXTURE_PAINT, GetPaintmapTexture( m_lightmapPageID ) ); 
	}
}


void IMatRenderContext::BindLightmap( Sampler_t sampler, TextureBindFlags_t nBindFlags )
{
	g_pShaderAPI->BindTexture( sampler, nBindFlags, GetLightmapTexture( m_lightmapPageID ) );
}

ShaderAPITextureHandle_t IMatRenderContext::GetPaintmapTexture( int nLightmapPage )
{
	if ( IsQueued() )
	{
		// Should never be called
		contract_assert( 0 );
		return INVALID_SHADERAPI_TEXTURE_HANDLE;
	}
	if( !GetPaintmaps()->IsEnabled() )
	{
		return GetBlackAlphaZeroTextureHandle();
	}

	switch ( nLightmapPage ) //paint map pages match lightmap pages
	{
	case MATERIAL_SYSTEM_LIGHTMAP_PAGE_USER_DEFINED:
	case MATERIAL_SYSTEM_LIGHTMAP_PAGE_WHITE:
	case MATERIAL_SYSTEM_LIGHTMAP_PAGE_WHITE_BUMP:
		break;

	default:
		{
			int nNumLightmapPages = GetLightmaps()->GetNumLightmapPages();
			contract_assert( ( nLightmapPage == 0 && nNumLightmapPages == 0 ) || ( nLightmapPage >= 0 && nLightmapPage < nNumLightmapPages ) );
			if( nLightmapPage >= 0 && nLightmapPage < nNumLightmapPages )
				return GetPaintmaps()->GetPaintmapPageTextureHandle( nLightmapPage );
		}
		break;
	}

	return GetBlackAlphaZeroTextureHandle();
}

void IMatRenderContext::BindPaintTexture( Sampler_t sampler, TextureBindFlags_t nBindFlags )
{
	ShaderAPITextureHandle_t hPaintmap = GetPaintmapTexture( m_lightmapPageID );
	g_pShaderAPI->BindTexture( sampler, nBindFlags, hPaintmap );
}

void IMatRenderContext::BindBumpLightmap( Sampler_t sampler, TextureBindFlags_t nBindFlags )
{
	ShaderAPITextureHandle_t hLightmap = GetLightmapTexture( m_lightmapPageID );
	g_pShaderAPI->BindTexture( sampler, nBindFlags, hLightmap );
	g_pShaderAPI->BindTexture( (Sampler_t)(sampler+1), nBindFlags, hLightmap );
	g_pShaderAPI->BindTexture( (Sampler_t)(sampler+2), nBindFlags, hLightmap );
}

void IMatRenderContext::BindFullbrightLightmap( Sampler_t sampler, TextureBindFlags_t nBindFlags )
{
	g_pShaderAPI->BindTexture( sampler, nBindFlags, GetFullbrightLightmapTextureHandle() );
}

void IMatRenderContext::BindBumpedFullbrightLightmap( Sampler_t sampler, TextureBindFlags_t nBindFlags )
{
	g_pShaderAPI->BindTexture( sampler, nBindFlags, GetFullbrightBumpedLightmapTextureHandle() );
}


static void SafeTextureBind( ITexture *tex, Sampler_t sampler, TextureBindFlags_t nBindFlags ) 
{
	contract_assert( tex && "Tried to bind NULL texture.\n" );
	if ( tex )
		tex->Bind( sampler, nBindFlags );
}

//-----------------------------------------------------------------------------
// Bind standard textures
//-----------------------------------------------------------------------------

ShaderAPITextureHandle_t IMatRenderContext::GetStandardTexture( StandardTextureId_t id )
{
	switch ( id )
	{
	case TEXTURE_PAINT:
		return GetPaintmapTexture( m_lightmapPageID );

	case TEXTURE_LIGHTMAP:
		return GetLightmapTexture( m_lightmapPageID );

	case TEXTURE_LIGHTMAP_BUMPED:
		return GetLightmapTexture( m_lightmapPageID );

	case TEXTURE_LIGHTMAP_FULLBRIGHT:
		return GetFullbrightLightmapTextureHandle();

	case TEXTURE_LIGHTMAP_BUMPED_FULLBRIGHT:
		return GetFullbrightBumpedLightmapTextureHandle();

	case TEXTURE_WHITE:
		return GetWhiteTextureHandle();

	case TEXTURE_BLACK:
		return GetBlackTextureHandle();

	case TEXTURE_BLACK_ALPHA_ZERO:
		return GetBlackAlphaZeroTextureHandle();

	case TEXTURE_GREY:
		return GetGreyTextureHandle();

	case TEXTURE_GREY_ALPHA_ZERO:
		return GetGreyAlphaZeroTextureHandle();

	case TEXTURE_NORMALMAP_FLAT:
		return GetFlatNormalTextureHandle();

	case TEXTURE_SSBUMP_FLAT:
		return GetFlatSSBumpTextureHandle();

	case TEXTURE_NORMALIZATION_CUBEMAP:
		return TextureManager()->NormalizationCubemap()->GetTextureHandle(0);

	case TEXTURE_NORMALIZATION_CUBEMAP_SIGNED:
		return TextureManager()->SignedNormalizationCubemap()->GetTextureHandle(0);

	case TEXTURE_FRAME_BUFFER_FULL_TEXTURE_0:
	case TEXTURE_FRAME_BUFFER_FULL_TEXTURE_1:
		{
			int nTextureIndex = id - TEXTURE_FRAME_BUFFER_FULL_TEXTURE_0; 
			if( m_pCurrentFrameBufferCopyTexture[ nTextureIndex ] )
			{
				return ( ( ITexture * )m_pCurrentFrameBufferCopyTexture[ nTextureIndex ] )->GetTextureHandle(0);
			}
		}
		return INVALID_SHADERAPI_TEXTURE_HANDLE;

	case TEXTURE_COLOR_CORRECTION_VOLUME_0:
	case TEXTURE_COLOR_CORRECTION_VOLUME_1:
	case TEXTURE_COLOR_CORRECTION_VOLUME_2:
	case TEXTURE_COLOR_CORRECTION_VOLUME_3:
		{
			return TextureManager()->ColorCorrectionTexture( id - TEXTURE_COLOR_CORRECTION_VOLUME_0 )->GetTextureHandle(0);
		}

	case TEXTURE_SHADOW_NOISE_2D:
		return TextureManager()->ShadowNoise2D()->GetTextureHandle(0);

	case TEXTURE_SSAO_NOISE_2D:
		return TextureManager()->SSAONoise2D()->GetTextureHandle(0);

	case TEXTURE_IDENTITY_LIGHTWARP:
		return TextureManager()->IdentityLightWarp()->GetTextureHandle(0);

	case TEXTURE_MORPH_ACCUMULATOR:
		return g_pMorphMgr->MorphAccumulator()->GetTextureHandle(0);

	case TEXTURE_MORPH_WEIGHTS:
		return g_pMorphMgr->MorphWeights()->GetTextureHandle(0);

	case TEXTURE_FRAME_BUFFER_FULL_DEPTH:
		if( m_bFullFrameDepthIsValid && TextureManager()->FullFrameDepthTexture() )
			return TextureManager()->FullFrameDepthTexture()->GetTextureHandle(0);
		else
			return GetMaxDepthTextureHandle();

	case TEXTURE_LOCAL_ENV_CUBEMAP:
		{
			ITexture *pTextureInternal = static_cast<ITexture*>( m_pLocalCubemapTexture );
			return pTextureInternal->GetTextureHandle( 0 );
		}

	case TEXTURE_STEREO_PARAM_MAP:
		{
			return TextureManager()->StereoParamTexture()->GetTextureHandle( 0 );
		}

	default:
		contract_assert( 0 );
	}

	return INVALID_SHADERAPI_TEXTURE_HANDLE;
}

void IMatRenderContext::BindStandardTexture( Sampler_t sampler, TextureBindFlags_t nBindFlags, StandardTextureId_t id )
{
	if ( IsQueued() )
	{
		CannotSupport();
		return;
	}
	switch ( id )
	{
	case TEXTURE_PAINT:
		BindPaintTexture( sampler, nBindFlags );
		break;

	case TEXTURE_LIGHTMAP:
		BindLightmap( sampler, nBindFlags );
		return;

	case TEXTURE_LIGHTMAP_BUMPED:
		BindBumpLightmap( sampler, nBindFlags );
		return;

	case TEXTURE_LIGHTMAP_FULLBRIGHT:
		BindFullbrightLightmap( sampler, nBindFlags );
		return;

	case TEXTURE_LIGHTMAP_BUMPED_FULLBRIGHT:
		BindBumpedFullbrightLightmap( sampler, nBindFlags );
		return;

	case TEXTURE_WHITE:
		g_pShaderAPI->BindTexture( sampler, nBindFlags, GetWhiteTextureHandle() );
		return;

	case TEXTURE_BLACK:
		g_pShaderAPI->BindTexture( sampler, nBindFlags, GetBlackTextureHandle() );
		return;

	case TEXTURE_BLACK_ALPHA_ZERO:
		g_pShaderAPI->BindTexture( sampler, nBindFlags, GetBlackAlphaZeroTextureHandle() );
		return;

	case TEXTURE_GREY:
		g_pShaderAPI->BindTexture( sampler, nBindFlags, GetGreyTextureHandle() );
		return;

	case TEXTURE_GREY_ALPHA_ZERO:
		g_pShaderAPI->BindTexture( sampler, nBindFlags, GetGreyAlphaZeroTextureHandle() );
		return;

	case TEXTURE_NORMALMAP_FLAT:
		g_pShaderAPI->BindTexture( sampler, nBindFlags, GetFlatNormalTextureHandle() );
		return;

	case TEXTURE_SSBUMP_FLAT:
		g_pShaderAPI->BindTexture( sampler, nBindFlags, GetFlatSSBumpTextureHandle() );
		return;

	case TEXTURE_NORMALIZATION_CUBEMAP:
		SafeTextureBind( TextureManager()->NormalizationCubemap(), sampler, nBindFlags );
		return;

	case TEXTURE_NORMALIZATION_CUBEMAP_SIGNED:
		SafeTextureBind( TextureManager()->SignedNormalizationCubemap(), sampler, nBindFlags );
		return;

	case TEXTURE_FRAME_BUFFER_FULL_TEXTURE_0:
	case TEXTURE_FRAME_BUFFER_FULL_TEXTURE_1:
		{
			int nTextureIndex = id - TEXTURE_FRAME_BUFFER_FULL_TEXTURE_0; 
			if( m_pCurrentFrameBufferCopyTexture[ nTextureIndex ] )
			{
				( ( ITexture * )m_pCurrentFrameBufferCopyTexture[ nTextureIndex ] )->Bind( sampler, nBindFlags );
			}
		}
		return;

	case TEXTURE_COLOR_CORRECTION_VOLUME_0:
	case TEXTURE_COLOR_CORRECTION_VOLUME_1:
	case TEXTURE_COLOR_CORRECTION_VOLUME_2:
	case TEXTURE_COLOR_CORRECTION_VOLUME_3:
		{
			SafeTextureBind( TextureManager()->ColorCorrectionTexture( id - TEXTURE_COLOR_CORRECTION_VOLUME_0 ), sampler, nBindFlags );
		}
		return;

	case TEXTURE_SHADOW_NOISE_2D:
		SafeTextureBind( TextureManager()->ShadowNoise2D(), sampler, nBindFlags );
		return;

	case TEXTURE_SSAO_NOISE_2D:
		SafeTextureBind( TextureManager()->SSAONoise2D(), sampler, nBindFlags );
		return;

	case TEXTURE_IDENTITY_LIGHTWARP:
		SafeTextureBind( TextureManager()->IdentityLightWarp(), sampler, nBindFlags );
		return;

	case TEXTURE_MORPH_ACCUMULATOR:
		SafeTextureBind( g_pMorphMgr->MorphAccumulator(), sampler, nBindFlags );
		return;

	case TEXTURE_MORPH_WEIGHTS:
		SafeTextureBind( g_pMorphMgr->MorphWeights(), sampler, nBindFlags );
		return;

	case TEXTURE_FRAME_BUFFER_FULL_DEPTH:
		if( m_bFullFrameDepthIsValid && TextureManager()->FullFrameDepthTexture() )
			TextureManager()->FullFrameDepthTexture()->Bind( sampler, nBindFlags );
		else
			g_pShaderAPI->BindTexture( sampler, nBindFlags, GetMaxDepthTextureHandle() );
		return;

	case TEXTURE_LOCAL_ENV_CUBEMAP:
		{
			ITexture *pTextureInternal = static_cast<ITexture*>( m_pLocalCubemapTexture );
			g_pShaderAPI->BindTexture( sampler, nBindFlags, pTextureInternal->GetTextureHandle( 0 ) );
		}
		return;

	case TEXTURE_STEREO_PARAM_MAP:
		{
			SafeTextureBind( TextureManager()->StereoParamTexture(), sampler, nBindFlags );
		}
		return;

	default:
		contract_assert( 0 );
	}
}

void IMatRenderContext::BindStandardVertexTexture( VertexTextureSampler_t vtSampler, StandardTextureId_t id )
{
	switch ( id )
	{
	case TEXTURE_MORPH_ACCUMULATOR:
		g_pMorphMgr->MorphAccumulator()->BindVertexTexture( vtSampler );
		return;

	case TEXTURE_MORPH_WEIGHTS:
		g_pMorphMgr->MorphWeights()->BindVertexTexture( vtSampler );
		return;

	case TEXTURE_SUBDIVISION_PATCHES:
		// not supported
		contract_assert( 0 );
		return;

	case TEXTURE_BLACK:
		g_pShaderAPI->BindVertexTexture( vtSampler, GetBlackTextureHandle() );
		return;

	default:
		contract_assert( 0 );
	}
}

float IMatRenderContext::GetSubDHeight()
{
	// not supported
	contract_assert( 0 );
	return 0;
}

void IMatRenderContext::GetStandardTextureDimensions( int *pWidth, int *pHeight, StandardTextureId_t id )
{
	ITexture *pTexture = nullptr;
	switch ( id )
	{
	case TEXTURE_LIGHTMAP:
	case TEXTURE_LIGHTMAP_BUMPED:
	case TEXTURE_LIGHTMAP_FULLBRIGHT:
	case TEXTURE_LIGHTMAP_BUMPED_FULLBRIGHT:
		// NOTE: Doesn't exactly work since we may be in fullbright mode
//		GetLightmapDimensions( pWidth, pHeight );
//		break;

	case TEXTURE_WHITE:
	case TEXTURE_BLACK:
	case TEXTURE_BLACK_ALPHA_ZERO:
	case TEXTURE_GREY:
	case TEXTURE_GREY_ALPHA_ZERO:
	case TEXTURE_NORMALMAP_FLAT:
	case TEXTURE_SSBUMP_FLAT:
	default:
		contract_assert( 0 );
		Warning( "GetStandardTextureDimensions: still unimplemented for this type!\n" );
		*pWidth = *pHeight = -1;
		break;

	case TEXTURE_NORMALIZATION_CUBEMAP:
		pTexture = TextureManager()->NormalizationCubemap();
		break;

	case TEXTURE_NORMALIZATION_CUBEMAP_SIGNED:
		pTexture = TextureManager()->SignedNormalizationCubemap();
		break;

	case TEXTURE_FRAME_BUFFER_FULL_TEXTURE_0:
	case TEXTURE_FRAME_BUFFER_FULL_TEXTURE_1:
		{
			int nTextureIndex = id - TEXTURE_FRAME_BUFFER_FULL_TEXTURE_0; 
			pTexture = m_pCurrentFrameBufferCopyTexture[ nTextureIndex ];
		}
		break;

	case TEXTURE_COLOR_CORRECTION_VOLUME_0:
	case TEXTURE_COLOR_CORRECTION_VOLUME_1:
	case TEXTURE_COLOR_CORRECTION_VOLUME_2:
	case TEXTURE_COLOR_CORRECTION_VOLUME_3:
		pTexture = TextureManager()->ColorCorrectionTexture( id - TEXTURE_COLOR_CORRECTION_VOLUME_0 );
		break;

	case TEXTURE_SHADOW_NOISE_2D:
		pTexture = TextureManager()->ShadowNoise2D();
		break;

	case TEXTURE_SSAO_NOISE_2D:
		pTexture = TextureManager()->SSAONoise2D();
		break;

	case TEXTURE_IDENTITY_LIGHTWARP:
		pTexture = TextureManager()->IdentityLightWarp();
		return;

	case TEXTURE_MORPH_ACCUMULATOR:
		pTexture = g_pMorphMgr->MorphAccumulator();
		break;

	case TEXTURE_MORPH_WEIGHTS:
		pTexture = g_pMorphMgr->MorphWeights();
		break;

	case TEXTURE_STEREO_PARAM_MAP:
		pTexture = TextureManager()->StereoParamTexture();
		break;
	}

	if ( pTexture )
	{
		*pWidth = pTexture->GetActualWidth();
		*pHeight = pTexture->GetActualHeight();
	}
	else
	{
		Warning( "GetStandardTextureDimensions: Couldn't find the texture to get the dimensions!\n" );
		*pWidth = *pHeight = -1;
	}
}

void IMatRenderContext::FogColor3f( float r, float g, float b )
{
	if ( IsQueued() )
	{
		FogColor3ub( clamp( (int)(r * 255.0f), 0, 255 ), clamp( (int)(g * 255.0f), 0, 255 ), clamp( (int)(b * 255.0f), 0, 255 ) );
		return;
	}
	unsigned char fogColor[3];
	fogColor[0] = clamp( (int)(r * 255.0f), 0, 255 );
	fogColor[1] = clamp( (int)(g * 255.0f), 0, 255 );
	fogColor[2] = clamp( (int)(b * 255.0f), 0, 255 );
	g_pShaderAPI->SceneFogColor3ub( fogColor[0], fogColor[1], fogColor[2] );
}

void IMatRenderContext::FogColor3fv( const float* rgb )
{
	if ( IsQueued() )
	{
		FogColor3ub( clamp( (int)(rgb[0] * 255.0f), 0, 255 ), clamp( (int)(rgb[1] * 255.0f), 0, 255 ), clamp( (int)(rgb[2] * 255.0f), 0, 255 ) );
		return;
	}
	unsigned char fogColor[3];
	fogColor[0] = clamp( (int)(rgb[0] * 255.0f), 0, 255 );
	fogColor[1] = clamp( (int)(rgb[1] * 255.0f), 0, 255 );
	fogColor[2] = clamp( (int)(rgb[2] * 255.0f), 0, 255 );
	g_pShaderAPI->SceneFogColor3ub( fogColor[0], fogColor[1], fogColor[2] );
}



void IMatRenderContext::SetFlashlightMode( bool bEnable )
{
	if ( IsQueued() )
	{
			m_bFlashlightEnable = bEnable;
			m_queue.QueueCall( m_pHardwareContext, &IMatRenderContext::SetFlashlightMode, bEnable );
		return;
	}
	m_bFlashlightEnable = bEnable;
}

void IMatRenderContext::SetRenderingPaint( bool bEnable )
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, (void (IMatRenderContext::*)(bool))&IMatRenderContext::SetRenderingPaint, bEnable );
	m_bRenderingPaint = bEnable;
}

bool IMatRenderContext::GetFlashlightMode() const
{
	if ( IsQueued() )
	{
		return m_bFlashlightEnable;
	}
	return m_bFlashlightEnable;
}

bool IMatRenderContext::IsCullingEnabledForSinglePassFlashlight() const
{
	if ( IsQueued() )
	{
		return m_bCullingEnabledForSinglePassFlashlight;
	}
	return m_bCullingEnabledForSinglePassFlashlight;
}

void IMatRenderContext::EnableCullingForSinglePassFlashlight( bool bEnable )
{
	if ( IsQueued() )
	{

			m_bCullingEnabledForSinglePassFlashlight = bEnable; 
			m_queue.QueueCall( m_pHardwareContext, &IMatRenderContext::EnableCullingForSinglePassFlashlight, bEnable );
		return;
	}
	m_bCullingEnabledForSinglePassFlashlight = bEnable;
}

void IMatRenderContext::EnableSinglePassFlashlightMode( bool bEnable )
{
	if ( IsQueued() )
	{

			m_bSinglePassFlashlightMode = bEnable;
			m_queue.QueueCall( m_pHardwareContext, &IMatRenderContext::EnableSinglePassFlashlightMode, bEnable );
		return;
	}
	m_bSinglePassFlashlightMode = bEnable;
	g_pShaderAPI->EnableSinglePassFlashlightMode( bEnable );
}

bool IMatRenderContext::SinglePassFlashlightModeEnabled() const
{
	if ( IsQueued() )
	{
		return m_bSinglePassFlashlightMode;
	}
	return m_bSinglePassFlashlightMode;
}

void IMatRenderContext::SetFlashlightStateEx( const FlashlightState_t &state, const VMatrix &worldToTexture, ITexture *pFlashlightDepthTexture )
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, &IMatRenderContext::SetFlashlightStateEx, RefToVal( state ), RefToVal( worldToTexture ), pFlashlightDepthTexture );
	g_pShaderAPI->SetFlashlightStateEx( state, worldToTexture, pFlashlightDepthTexture );
}

void IMatRenderContext::SetCascadedShadowMappingState( const CascadedShadowMappingState_t &state, ITexture *pDepthTextureAtlas )
{
	if ( IsQueued() )
	{
			state, pDepthTextureAtlas;

			m_queue.QueueCall( m_pHardwareContext, &IMatRenderContext::SetCascadedShadowMappingState, RefToVal( state ), pDepthTextureAtlas );
		return;
	}
	g_pShaderAPI->SetCascadedShadowMappingState( state, pDepthTextureAtlas );
}

// This routine pushes a new scissor rect onto the top of the stack by intersecting with
// the current top before pushing.  This means the top is always the intersection of all
// rects on the stack and it makes popping the stack trivial
void IMatRenderContext::PushScissorRect( const int nLeft, const int nTop, const int nRight, const int nBottom )
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, &IMatRenderContext::PushScissorRect, nLeft, nTop, nRight, nBottom );
	// Really deep stack, overflow?
	if ( std::ssize( m_ScissorRectStack ) > 32 )
	{
		DevMsg( "Scissor Rect Stack overflow.  Too many Pushes?\n" );
	}

	// Necessary to push the stack top onto itself; realloc could happen otherwise
	m_ScissorRectStack.reserve( std::ssize( m_ScissorRectStack ) + 1 );

	int nNewLeft = nLeft;
	int nNewTop = nTop;
	int nNewRight = nRight;
	int nNewBottom = nBottom;

	// If there are already elements in the stack, intersect with them
	if ( !m_ScissorRectStack.empty() )
	{
		nNewLeft   = std::max( m_ScissorRectStack.back().nLeft, nLeft );
		nNewTop    = std::max( m_ScissorRectStack.back().nTop, nTop );
		nNewRight  = std::min( m_ScissorRectStack.back().nRight, nRight );
		nNewBottom = std::min( m_ScissorRectStack.back().nBottom, nBottom );
	}

	// If we have a negative width, just slam to a rect of zero width
	if ( nNewLeft > nNewRight )
	{
		nNewLeft = nNewRight;
	}

	// If we have a negative height, just slam to a rect of zero height
	if ( nNewTop > nNewBottom )
	{
		nNewTop = nNewBottom;
	}

	// Make sure we don't have a negative rect
	contract_assert( nNewRight >= nNewLeft );
	contract_assert( nNewBottom >= nNewTop );

	// Make an element and push it
	ScissorRectStackElement_t element = { nNewLeft, nNewTop, nNewRight, nNewBottom };
	m_ScissorRectStack.push_back( element );

	g_pShaderAPI->SetScissorRect( element.nLeft, element.nTop, element.nRight, element.nBottom, true );
}

void IMatRenderContext::PopScissorRect()
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, &IMatRenderContext::PopScissorRect );
	// Nothing on the stack.  Just disable scissoring and bail
	if ( std::ssize( m_ScissorRectStack ) <= 0 )
	{
		DevMsg( "Scissor Rect Stack underflow.  Too many Pops?\n" );

		g_pShaderAPI->SetScissorRect( -1, -1, -1, -1, false );
		return;
	}

	m_ScissorRectStack.pop_back();

	// If there is anything left on the stack, set the ShaderAPI rect to the top
	if ( !m_ScissorRectStack.empty() )
	{
		g_pShaderAPI->SetScissorRect( m_ScissorRectStack.back().nLeft, 
									  m_ScissorRectStack.back().nTop,
									  m_ScissorRectStack.back().nRight,
									  m_ScissorRectStack.back().nBottom, true );
	}
	else
	{
		// We popped the last element, turn off scissoring
		g_pShaderAPI->SetScissorRect( -1, -1, -1, -1, false );
	}
}

void IMatRenderContext::SetToneMappingScaleLinear( const Vector &vScale )
{
	if ( IsQueued() )
	{
			m_LastSetToneMapScale = vScale;
			m_queue.QueueCall( m_pHardwareContext, &IMatRenderContext::SetToneMappingScaleLinear, RefToVal( vScale ) );
		return;
	}
	// Keep a copy in IMatRenderContext since GetToneMappingScaleLinear() doesn't have access to ShaderAPI
	m_LastSetToneMapScale = vScale;

	// Call into ShaderAPI
	g_pShaderAPI->SetToneMappingScaleLinear( vScale );
}

void IMatRenderContext::BeginBatch( IMesh* pIndices )
{
	if ( IsQueued() )
	{
		contract_assert( pIndices == (IMesh *)m_pQueuedMesh );
		m_pQueuedMesh->InvalidateAuxMeshSet();
		m_queue.QueueCall( this, &IMatRenderContext::DeferredBeginBatch );
		return;
	}
	contract_assert( !m_pBatchMesh && !m_pBatchIndices );
	m_pBatchIndices = pIndices;
}

void IMatRenderContext::BindBatch( IMesh* pVertices, IMaterial *pAutoBind )
{
	if ( IsQueued() )
	{
		contract_assert( pVertices != (IMesh *)m_pQueuedMesh );
		m_queue.QueueCall( m_pHardwareContext, &IMatRenderContext::BindBatch, pVertices, pAutoBind );
		return;
	}
	m_pBatchMesh = GetDynamicMesh( false, pVertices, m_pBatchIndices, pAutoBind );
}

void IMatRenderContext::DrawBatch( MaterialPrimitiveType_t primType, int firstIndex, int numIndices )
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, &IMatRenderContext::DrawBatch, primType, firstIndex, numIndices );
	contract_assert( m_pBatchMesh );
	m_pBatchMesh->SetPrimitiveType( primType );
	m_pBatchMesh->Draw( firstIndex, numIndices );
}

void IMatRenderContext::EndBatch()
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, &IMatRenderContext::EndBatch );
	m_pBatchIndices = nullptr;
	m_pBatchMesh = nullptr;
}

bool IMatRenderContext::OnDrawMesh( IMesh *pMesh, int firstIndex, int numIndices )
{
	if ( IsQueued() )
	{
		contract_assert( pMesh != m_pQueuedMesh );
		void (IMesh::*pfnDraw)( int, int) = &IMesh::Draw; // need assignment to disambiguate overloaded function
		m_queue.QueueCall( pMesh, pfnDraw, firstIndex, numIndices );
		return false;
	}
	SyncMatrices();
	return true;
}

bool IMatRenderContext::OnDrawMesh( IMesh *pMesh, CPrimList *pLists, int nLists )
{
	if ( IsQueued() )
	{
		CMatRenderData< CPrimList > rdPrimList( this, nLists, pLists );
		m_queue.QueueCall( this, &IMatRenderContext::DeferredDrawPrimList, pMesh, rdPrimList.Base(), nLists );
		return false;
	}
	SyncMatrices();
	return true;
}

bool IMatRenderContext::OnDrawMeshModulated( IMesh *pMesh, const Vector4D& vecDiffuseModulation, int firstIndex, int numIndices )
{
	if ( IsQueued() )
	{
		contract_assert( pMesh != m_pQueuedMesh );
		m_queue.QueueCall( pMesh, &IMesh::DrawModulated, vecDiffuseModulation, firstIndex, numIndices );
		return false;
	}
	SyncMatrices();
	return true;
}


//-----------------------------------------------------------------------------
// Methods related to morph accumulation
//-----------------------------------------------------------------------------
void IMatRenderContext::BeginMorphAccumulation()
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, (void (IMatRenderContext::*)())&IMatRenderContext::BeginMorphAccumulation);
	g_pMorphMgr->BeginMorphAccumulation( m_pMorphRenderContext );
}

void IMatRenderContext::EndMorphAccumulation()
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, (void (IMatRenderContext::*)())&IMatRenderContext::EndMorphAccumulation);
	g_pMorphMgr->EndMorphAccumulation( m_pMorphRenderContext );
}

void IMatRenderContext::AccumulateMorph( IMorph* pMorph, int nMorphCount, const MorphWeight_t* pWeights )
{
	if ( IsQueued() )
	{

			contract_assert( 0 );
		return;
	}
	g_pMorphMgr->AccumulateMorph( m_pMorphRenderContext, pMorph, nMorphCount, pWeights );
}

bool IMatRenderContext::GetMorphAccumulatorTexCoord( Vector2D *pTexCoord, IMorph *pMorph, int nVertex )
{
	if ( IsQueued() )
	{


			contract_assert( 0 );
			pTexCoord->Init();
			return false;
	}
	return g_pMorphMgr->GetMorphAccumulatorTexCoord( m_pMorphRenderContext, pTexCoord, pMorph, nVertex );
}

int IMatRenderContext::GetSubDBufferWidth()
{
	if ( IsQueued() )
	{
			contract_assert( 0 );
			return 0;
	}
	// not supported
	contract_assert( 0 );
	return 0;
}

float * IMatRenderContext::LockSubDBuffer( int nNumRows )
{
	if ( IsQueued() )
	{
			contract_assert( 0 );
			return nullptr;
	}
	// not supported
	contract_assert( 0 );
	return nullptr;
}

void IMatRenderContext::UnlockSubDBuffer()
{
	if ( IsQueued() )
	{
		contract_assert( 0 );
		return;
	}
	// not supported
	contract_assert( 0 );
}


//-----------------------------------------------------------------------------
// Occlusion query support
//-----------------------------------------------------------------------------
OcclusionQueryObjectHandle_t IMatRenderContext::CreateOcclusionQueryObject()
{
	if ( IsQueued() )
	{
		OcclusionQueryObjectHandle_t h = g_pOcclusionQueryMgr->CreateOcclusionQueryObject();
		m_queue.QueueCall( g_pOcclusionQueryMgr, &COcclusionQueryMgr::OnCreateOcclusionQueryObject, h );
		return h;
	}
	OcclusionQueryObjectHandle_t h = g_pOcclusionQueryMgr->CreateOcclusionQueryObject();
	g_pOcclusionQueryMgr->OnCreateOcclusionQueryObject( h );
	return h;
}

int IMatRenderContext::OcclusionQuery_GetNumPixelsRendered( OcclusionQueryObjectHandle_t h )
{
	if ( IsQueued() )
	{
		m_queue.QueueCall( g_pOcclusionQueryMgr, &COcclusionQueryMgr::OcclusionQuery_IssueNumPixelsRenderedQuery, h );
		return g_pOcclusionQueryMgr->OcclusionQuery_GetNumPixelsRendered( h, false );
	}
	return g_pOcclusionQueryMgr->OcclusionQuery_GetNumPixelsRendered( h, true );
}




void IMatRenderContext::SetFullScreenDepthTextureValidityFlag( bool bIsValid )
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, (void (IMatRenderContext::*)(bool))&IMatRenderContext::SetFullScreenDepthTextureValidityFlag, bIsValid );
	m_bFullFrameDepthIsValid = bIsValid;
}

//-----------------------------------------------------------------------------
// Debug logging
//-----------------------------------------------------------------------------

void IMatRenderContext::PrintfVA( char *fmt, std::va_list vargs )
{
	if ( IsQueued() )
		return;
	#if GLMDEBUG
		g_pShaderAPI->PrintfVA( fmt, vargs );
	#endif
}

void IMatRenderContext::Printf( char *fmt, ... )
{
	if ( IsQueued() )
		return;
	#if GLMDEBUG
		va_list	vargs;

		__builtin_va_start(vargs, fmt);

		g_pShaderAPI->PrintfVA( fmt, vargs );

		__builtin_va_end( vargs );
	#endif
}

float IMatRenderContext::Knob( char *knobname, float *setvalue )
{
	if ( IsQueued() )
	{
		return 0.0f;
	}
	#if GLMDEBUG
		return g_pShaderAPI->Knob( knobname, setvalue );
	#else
		return 0.0f;
	#endif
}


// Members defined inline by the former render context classes

// Every context is a member of the material system; the count never reaches zero.
int IMatRenderContext::Release()
{
	int result = CRefMT::Decrement( &m_iRefs );
	contract_assert( result > 0 );
	return result;
}

int IMatRenderContext::AddRef()
{
	return CRefMT::Increment( &m_iRefs );
}

void IMatRenderContext::SetFrameTime( float frameTime )
{
	m_FrameTime = frameTime;
}

CMatCallQueue * IMatRenderContext::GetCallQueueInternal()
{
	if ( IsQueued() )
	{
		return &m_queue;
	}
	return nullptr;
}

IMaterial* IMatRenderContext::GetCurrentMaterialInternal() const
{
	return m_pCurrentMaterial;
}

void IMatRenderContext::SetCurrentMaterialInternal( IMaterial * a1 )
{
																												m_pCurrentMaterial = a1;
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, (void (IMatRenderContext::*)(IMaterial *))&IMatRenderContext::SetCurrentMaterialInternal, a1 );

}

IMaterial * IMatRenderContext::GetCurrentMaterial()
{
	return GetCurrentMaterialInternal();
}

void * IMatRenderContext::GetCurrentProxy()
{
	return m_pCurrentProxyData;
}

void IMatRenderContext::SetCurrentProxy( void * a1 )
{
 m_pCurrentProxyData = a1;
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, (void (IMatRenderContext::*)(void *))&IMatRenderContext::SetCurrentProxy, a1 );

}

const VMatrix & IMatRenderContext::AccessCurrentMatrix() const
{
	return m_pCurMatrixItem->matrix;
}

float IMatRenderContext::ComputePixelWidthOfSphere( const Vector& vecOrigin, float flRadius )
{
	return ComputePixelDiameterOfSphere( vecOrigin, flRadius ) * 2.0f;
}

void IMatRenderContext::SetRenderTarget( ITexture *pTexture_ )
{
	SetRenderTargetEx( 0, pTexture_ );
}

enum MaterialHeightClipMode_t IMatRenderContext::GetHeightClipMode()
{
	return m_HeightClipMode;
}

int IMatRenderContext::GetLightmapPage()
{
	if ( IsQueued() )
	{
			CannotSupport();
			return 0;
	}
	return m_lightmapPageID;
}

void IMatRenderContext::EvictManagedResources()
{
	if ( IsQueued() )
		return m_queue.QueueCall( g_pShaderAPI, (void (IShaderAPI::*)())&IShaderAPI::EvictManagedResources);
	(g_pShaderAPI)->EvictManagedResources();
}

void IMatRenderContext::DestroyStaticMesh( IMesh * a1 )
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, (void (IMatRenderContext::*)(IMesh *))&IMatRenderContext::DestroyStaticMesh, a1 );
	(g_pShaderDevice)->DestroyStaticMesh( a1 );
}

IVertexBuffer * IMatRenderContext::CreateStaticVertexBuffer( VertexFormat_t fmt, int nVertexCount, const char *pBudgetGroup )
{
	if ( IsQueued() )
	{
		return (m_pHardwareContext)->CreateStaticVertexBuffer( fmt, nVertexCount, pBudgetGroup );
	}
	return g_pShaderDevice->CreateVertexBuffer( SHADER_BUFFER_TYPE_STATIC, fmt, nVertexCount, pBudgetGroup );
}

IIndexBuffer * IMatRenderContext::CreateStaticIndexBuffer( MaterialIndexFormat_t fmt, int nIndexCount, const char *pBudgetGroup )
{
	if ( IsQueued() )
	{
		return (m_pHardwareContext)->CreateStaticIndexBuffer( fmt, nIndexCount, pBudgetGroup );
	}
	return g_pShaderDevice->CreateIndexBuffer( SHADER_BUFFER_TYPE_STATIC, fmt, nIndexCount, pBudgetGroup );
}

void IMatRenderContext::DestroyVertexBuffer( IVertexBuffer * a1 )
{
	if ( IsQueued() )
	{
		(m_pHardwareContext)->DestroyVertexBuffer( a1 );
		return;
	}
	(g_pShaderDevice)->DestroyVertexBuffer( a1 );
}

void IMatRenderContext::DestroyIndexBuffer( IIndexBuffer * a1 )
{
	if ( IsQueued() )
	{
		(m_pHardwareContext)->DestroyIndexBuffer( a1 );
		return;
	}
	(g_pShaderDevice)->DestroyIndexBuffer( a1 );
}

IVertexBuffer * IMatRenderContext::GetDynamicVertexBuffer( int a1, VertexFormat_t a2, bool a3 )
{
	if ( IsQueued() )
	{
		return (m_pHardwareContext)->GetDynamicVertexBuffer( a1, a2, a3 );
	}
	return (g_pShaderDevice)->GetDynamicVertexBuffer( a1, a2, a3 );
}

void IMatRenderContext::BindVertexBuffer( int a1, IVertexBuffer * a2, int a3, int a4, int a5, VertexFormat_t a6, int a7 )
{
	if ( IsQueued() )
	{
		(m_pHardwareContext)->BindVertexBuffer( a1, a2, a3, a4, a5, a6, a7 );
		return;
	}
	(g_pShaderAPI)->BindVertexBuffer( a1, a2, a3, a4, a5, a6, a7 );
}

void IMatRenderContext::BindIndexBuffer( IIndexBuffer * a1, int a2 )
{
	if ( IsQueued() )
	{
		(m_pHardwareContext)->BindIndexBuffer( a1, a2 );
		return;
	}
	(g_pShaderAPI)->BindIndexBuffer( a1, a2 );
}

void IMatRenderContext::Draw( MaterialPrimitiveType_t a1, int a2, int a3 )
{
	if ( IsQueued() )
	{
		(m_pHardwareContext)->Draw( a1, a2, a3 );
		return;
	}
	(g_pShaderAPI)->Draw( a1, a2, a3 );
}

void IMatRenderContext::OverrideDepthEnable( bool a1, bool a2, bool a3 )
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, (void (IMatRenderContext::*)(bool, bool, bool))&IMatRenderContext::OverrideDepthEnable, a1, a2, a3 );
	(g_pShaderAPI)->OverrideDepthEnable( a1, a2, a3 );
}

void IMatRenderContext::OverrideAlphaWriteEnable( bool a1, bool a2 )
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, (void (IMatRenderContext::*)(bool, bool))&IMatRenderContext::OverrideAlphaWriteEnable, a1, a2 );
	(g_pShaderAPI)->OverrideAlphaWriteEnable( a1, a2 );
}

void IMatRenderContext::OverrideColorWriteEnable( bool a1, bool a2 )
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, (void (IMatRenderContext::*)(bool, bool))&IMatRenderContext::OverrideColorWriteEnable, a1, a2 );
	(g_pShaderAPI)->OverrideColorWriteEnable( a1, a2 );
}

void IMatRenderContext::DisableAllLocalLights()
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, (void (IMatRenderContext::*)())&IMatRenderContext::DisableAllLocalLights);
	(g_pShaderAPI)->DisableAllLocalLights();
}

void IMatRenderContext::ClearColor3ub( unsigned char a1, unsigned char a2, unsigned char a3 )
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, (void (IMatRenderContext::*)(unsigned char, unsigned char, unsigned char))&IMatRenderContext::ClearColor3ub, a1, a2, a3 );
	(g_pShaderAPI)->ClearColor3ub( a1, a2, a3 );
}

void IMatRenderContext::ClearColor4ub( unsigned char a1, unsigned char a2, unsigned char a3, unsigned char a4 )
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, (void (IMatRenderContext::*)(unsigned char, unsigned char, unsigned char, unsigned char))&IMatRenderContext::ClearColor4ub, a1, a2, a3, a4 );
	(g_pShaderAPI)->ClearColor4ub( a1, a2, a3, a4 );
}

void IMatRenderContext::ClearBuffersObeyStencil( bool a1, bool a2 )
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, (void (IMatRenderContext::*)(bool, bool))&IMatRenderContext::ClearBuffersObeyStencil, a1, a2 );
	(g_pShaderAPI)->ClearBuffersObeyStencil( a1, a2 );
}

void IMatRenderContext::ClearBuffersObeyStencilEx( bool a1, bool a2, bool a3 )
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, (void (IMatRenderContext::*)(bool, bool, bool))&IMatRenderContext::ClearBuffersObeyStencilEx, a1, a2, a3 );
	(g_pShaderAPI)->ClearBuffersObeyStencilEx( a1, a2, a3 );
}

void IMatRenderContext::PerformFullScreenStencilOperation()
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, (void (IMatRenderContext::*)())&IMatRenderContext::PerformFullScreenStencilOperation);
	(g_pShaderAPI)->PerformFullScreenStencilOperation();
}





int IMatRenderContext::SelectionMode( bool a1 )
{
	if ( IsQueued() )
	{
			CannotSupport();
			return 0;
	}
	return (g_pShaderAPI)->SelectionMode( a1 );
}

void IMatRenderContext::SelectionBuffer( unsigned int * a1, int a2 )
{
	if ( IsQueued() )
	{
		CannotSupport();
		return;
	}
	(g_pShaderAPI)->SelectionBuffer( a1, a2 );
}

void IMatRenderContext::ClearSelectionNames()
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, (void (IMatRenderContext::*)())&IMatRenderContext::ClearSelectionNames);
	(g_pShaderAPI)->ClearSelectionNames();
}

void IMatRenderContext::LoadSelectionName( int a1 )
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, (void (IMatRenderContext::*)(int))&IMatRenderContext::LoadSelectionName, a1 );
	(g_pShaderAPI)->LoadSelectionName( a1 );
}

void IMatRenderContext::PushSelectionName( int a1 )
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, (void (IMatRenderContext::*)(int))&IMatRenderContext::PushSelectionName, a1 );
	(g_pShaderAPI)->PushSelectionName( a1 );
}

void IMatRenderContext::PopSelectionName()
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, (void (IMatRenderContext::*)())&IMatRenderContext::PopSelectionName);
	(g_pShaderAPI)->PopSelectionName();
}

void IMatRenderContext::CullMode( MaterialCullMode_t a1 )
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, (void (IMatRenderContext::*)(MaterialCullMode_t))&IMatRenderContext::CullMode, a1 );
	(g_pShaderAPI)->CullMode( a1 );
}

void IMatRenderContext::FlipCullMode()
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, (void (IMatRenderContext::*)())&IMatRenderContext::FlipCullMode);
	(g_pShaderAPI)->FlipCullMode();
}

void IMatRenderContext::BeginGeneratingCSMs()
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, (void (IMatRenderContext::*)())&IMatRenderContext::BeginGeneratingCSMs);
	(g_pShaderAPI)->BeginGeneratingCSMs();
}

void IMatRenderContext::EndGeneratingCSMs()
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, (void (IMatRenderContext::*)())&IMatRenderContext::EndGeneratingCSMs);
	(g_pShaderAPI)->EndGeneratingCSMs();
}

void IMatRenderContext::PerpareForCascadeDraw( int a1, float a2, float a3 )
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, (void (IMatRenderContext::*)(int, float, float))&IMatRenderContext::PerpareForCascadeDraw, a1, a2, a3 );
	(g_pShaderAPI)->PerpareForCascadeDraw( a1, a2, a3 );
}

void IMatRenderContext::SetFlexWeights( int a1, int a2, const MorphWeight_t* a3 )
{
	if ( IsQueued() )
	{
		contract_assert( 0 );
		return;
	}
	(g_pShaderAPI)->SetFlexWeights( a1, a2, a3 );
}

void IMatRenderContext::EnableUserClipTransformOverride( bool a1 )
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, (void (IMatRenderContext::*)(bool))&IMatRenderContext::EnableUserClipTransformOverride, a1 );
	(g_pShaderAPI)->EnableUserClipTransformOverride( a1 );
}

void IMatRenderContext::DestroyOcclusionQueryObject( OcclusionQueryObjectHandle_t a1 )
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, (void (IMatRenderContext::*)(OcclusionQueryObjectHandle_t))&IMatRenderContext::DestroyOcclusionQueryObject, a1 );
	(g_pOcclusionQueryMgr)->DestroyOcclusionQueryObject( a1 );
}

void IMatRenderContext::BeginOcclusionQueryDrawing( OcclusionQueryObjectHandle_t a1 )
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, (void (IMatRenderContext::*)(OcclusionQueryObjectHandle_t))&IMatRenderContext::BeginOcclusionQueryDrawing, a1 );
	(g_pOcclusionQueryMgr)->BeginOcclusionQueryDrawing( a1 );
}

void IMatRenderContext::EndOcclusionQueryDrawing( OcclusionQueryObjectHandle_t a1 )
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, (void (IMatRenderContext::*)(OcclusionQueryObjectHandle_t))&IMatRenderContext::EndOcclusionQueryDrawing, a1 );
	(g_pOcclusionQueryMgr)->EndOcclusionQueryDrawing( a1 );
}

void IMatRenderContext::ResetOcclusionQueryObject( OcclusionQueryObjectHandle_t a1 )
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, (void (IMatRenderContext::*)(OcclusionQueryObjectHandle_t))&IMatRenderContext::ResetOcclusionQueryObject, a1 );
	(g_pOcclusionQueryMgr)->ResetOcclusionQueryObject( a1 );
}

void IMatRenderContext::ForceDepthFuncEquals( bool a1 )
{
	if ( IsQueued() )
	{
		CannotSupport();
		return;
	}
	(g_pShaderAPI)->ForceDepthFuncEquals( a1 );
}

void IMatRenderContext::SetFloatRenderingParameter( int a1, float a2 )
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, (void (IMatRenderContext::*)(int, float))&IMatRenderContext::SetFloatRenderingParameter, a1, a2 );
	(g_pShaderAPI)->SetFloatRenderingParameter( a1, a2 );
}

void IMatRenderContext::SetIntRenderingParameter( int a1, int a2 )
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, (void (IMatRenderContext::*)(int, int))&IMatRenderContext::SetIntRenderingParameter, a1, a2 );
	(g_pShaderAPI)->SetIntRenderingParameter( a1, a2 );
}

void IMatRenderContext::SetTextureRenderingParameter( int a1, ITexture * a2 )
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, (void (IMatRenderContext::*)(int, ITexture *))&IMatRenderContext::SetTextureRenderingParameter, a1, a2 );
	(g_pShaderAPI)->SetTextureRenderingParameter( a1, a2 );
}

void IMatRenderContext::SetVectorRenderingParameter( int a1, const Vector & a2 )
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, &IMatRenderContext::SetVectorRenderingParameter, a1, RefToVal( a2 ) );
	(g_pShaderAPI)->SetVectorRenderingParameter( a1, a2 );
}

float IMatRenderContext::GetFloatRenderingParameter( int a1 ) const
{
	if ( IsQueued() )
	{
			CannotSupport();
			return 0;
	}
	return (g_pShaderAPI)->GetFloatRenderingParameter( a1 );
}

int IMatRenderContext::GetIntRenderingParameter( int a1 ) const
{
	if ( IsQueued() )
	{
			CannotSupport();
			return 0;
	}
	return (g_pShaderAPI)->GetIntRenderingParameter( a1 );
}

ITexture * IMatRenderContext::GetTextureRenderingParameter( int a1 ) const
{
	if ( IsQueued() )
	{
			CannotSupport();
			return 0;
	}
	return (g_pShaderAPI)->GetTextureRenderingParameter( a1 );
}

Vector IMatRenderContext::GetVectorRenderingParameter( int a1 ) const
{
	if ( IsQueued() )
	{
			CannotSupport();
			return Vector(0,0,0);
	}
	return (g_pShaderAPI)->GetVectorRenderingParameter( a1 );
}

void IMatRenderContext::SetStencilState( const ShaderStencilState_t & a1 )
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, &IMatRenderContext::SetStencilState, RefToVal( a1 ) );
	(g_pShaderAPI)->SetStencilState( a1 );
}

void IMatRenderContext::ClearStencilBufferRectangle( int a1, int a2, int a3, int a4, int a5 )
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, (void (IMatRenderContext::*)(int, int, int, int, int))&IMatRenderContext::ClearStencilBufferRectangle, a1, a2, a3, a4, a5 );
	(g_pShaderAPI)->ClearStencilBufferRectangle( a1, a2, a3, a4, a5 );
}

void IMatRenderContext::BeginPIXEvent( unsigned long a1, const char * a2 )
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, &IMatRenderContext::BeginPIXEvent, a1, m_queue.Copy( a2 ) );
	(g_pShaderAPI)->BeginPIXEvent( a1, a2 );
}

void IMatRenderContext::EndPIXEvent()
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, &IMatRenderContext::EndPIXEvent );
	(g_pShaderAPI)->EndPIXEvent();
}

void IMatRenderContext::SetPIXMarker( unsigned long a1, const char * a2 )
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, &IMatRenderContext::SetPIXMarker, a1, m_queue.Copy( a2 ) );
	(g_pShaderAPI)->SetPIXMarker( a1, a2 );
}

void IMatRenderContext::SetShadowDepthBiasFactors( float a1, float a2 )
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, (void (IMatRenderContext::*)(float, float))&IMatRenderContext::SetShadowDepthBiasFactors, a1, a2 );
	(g_pShaderAPI)->SetShadowDepthBiasFactors( a1, a2 );
}

void IMatRenderContext::ForceHardwareSync()
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, (void (IMatRenderContext::*)())&IMatRenderContext::ForceHardwareSync);
	(g_pShaderAPI)->ForceHardwareSync();
}

void IMatRenderContext::BeginFrame()
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, (void (IMatRenderContext::*)())&IMatRenderContext::BeginFrame);
	(g_pShaderAPI)->BeginFrame();
}

void IMatRenderContext::EndFrame()
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, (void (IMatRenderContext::*)())&IMatRenderContext::EndFrame);
	(g_pShaderAPI)->EndFrame();
}

void IMatRenderContext::PushDeformation( const DeformationBase_t * a1 )
{
	if ( IsQueued() )
	{
		CannotSupport();
		return;
	}
	(g_pShaderAPI)->PushDeformation( a1 );
}

void IMatRenderContext::PopDeformation()
{
	if ( IsQueued() )
	{
		CannotSupport();
		return;
	}
	(g_pShaderAPI)->PopDeformation();
}

int IMatRenderContext::GetNumActiveDeformations() const
{
	if ( IsQueued() )
	{
		return 0;
	}
	return (g_pShaderAPI)->GetNumActiveDeformations();
}

void IMatRenderContext::EnableColorCorrection( bool a1 )
{
	if ( IsQueued() )
		return m_queue.QueueCall( g_pColorCorrectionSystem, (void (IColorCorrectionSystem::*)(bool))&IColorCorrectionSystem::EnableColorCorrection, a1 );
	(g_pColorCorrectionSystem)->EnableColorCorrection( a1 );
}

void IMatRenderContext::SetLookupWeight( ColorCorrectionHandle_t a1, float a2 )
{
	if ( IsQueued() )
		return m_queue.QueueCall( g_pColorCorrectionSystem, (void (IColorCorrectionSystem::*)(ColorCorrectionHandle_t, float))&IColorCorrectionSystem::SetLookupWeight, a1, a2 );
	(g_pColorCorrectionSystem)->SetLookupWeight( a1, a2 );
}

void IMatRenderContext::ResetLookupWeights()
{
	if ( IsQueued() )
		return m_queue.QueueCall( g_pColorCorrectionSystem, (void (IColorCorrectionSystem::*)())&IColorCorrectionSystem::ResetLookupWeights);
	(g_pColorCorrectionSystem)->ResetLookupWeights();
}

void IMatRenderContext::SetResetable( ColorCorrectionHandle_t a1, bool a2 )
{
	if ( IsQueued() )
		return m_queue.QueueCall( g_pColorCorrectionSystem, (void (IColorCorrectionSystem::*)(ColorCorrectionHandle_t, bool))&IColorCorrectionSystem::SetResetable, a1, a2 );
	(g_pColorCorrectionSystem)->SetResetable( a1, a2 );
}

void IMatRenderContext::AntiAliasingHint( int a1 )
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, (void (IMatRenderContext::*)(int))&IMatRenderContext::AntiAliasingHint, a1 );
	(g_pShaderAPI)->AntiAliasingHint( a1 );
}

void IMatRenderContext::FlipCulling( bool a1 )
{
	if ( IsQueued() )
	{
		(g_pShaderAPI)->FlipCulling( a1 );
		return;
	}
	(g_pShaderAPI)->FlipCulling( a1 );
}

void IMatRenderContext::UpdateGameTime( float a1 )
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, (void (IMatRenderContext::*)(float))&IMatRenderContext::UpdateGameTime, a1 );
	(g_pShaderAPI)->UpdateGameTime( a1 );
}

void IMatRenderContext::RenderRocketHUD( void *cmdList )
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, (void (IMatRenderContext::*)(void *))&IMatRenderContext::RenderRocketHUD, cmdList );
	if (g_pRocketUI) g_pRocketUI->RenderHUDFrame(cmdList);
}

void IMatRenderContext::RenderRocketMenu( void *cmdList )
{
	if ( IsQueued() )
		return m_queue.QueueCall( m_pHardwareContext, (void (IMatRenderContext::*)(void *))&IMatRenderContext::RenderRocketMenu, cmdList );
	if (g_pRocketUI) g_pRocketUI->RenderMenuFrame(cmdList);
}

bool IMatRenderContext::InFlashlightMode() const
{
	if ( IsQueued() )
	{
			CannotSupport();
			return false;
	}
	return m_bFlashlightEnable;
}

bool IMatRenderContext::IsRenderingPaint() const
{
	if ( IsQueued() )
	{
			CannotSupport();
			return false;
	}
	return m_bRenderingPaint;
}

bool IMatRenderContext::IsCascadedShadowMapping() const
{
	if ( IsQueued() )
	{
			CannotSupport();
			return false;
	}
	return m_bCascadedShadowMappingEnabled;
}

void IMatRenderContext::SetCascadedShadowMapping( bool bEnable )
{
	if ( IsQueued() )
	{
			m_bCascadedShadowMappingEnabled = bEnable;
			m_queue.QueueCall( m_pHardwareContext, &IMatRenderContext::SetCascadedShadowMapping, bEnable );
		return;
	}
	m_bCascadedShadowMappingEnabled = bEnable;
}

ITexture * IMatRenderContext::GetLocalCubemap()
{
	if ( IsQueued() )
	{
		return m_pLocalCubemapTexture;
	}
	return m_pLocalCubemapTexture;
}

MorphFormat_t IMatRenderContext::GetBoundMorphFormat()
{
	if ( IsQueued() )
	{
			CannotSupport();
			return (MorphFormat_t)0;
	}
	return m_pBoundMorph ? m_pBoundMorph->GetMorphFormat() : 0;
}

IMesh* IMatRenderContext::CreateStaticMesh( VertexFormat_t vertexFormat, const char *pTextureBudgetGroup, IMaterial * pMaterial, VertexStreamSpec_t *pStreamSpec )
{
	if ( IsQueued() )
	{
		return (m_pHardwareContext)->CreateStaticMesh( vertexFormat, pTextureBudgetGroup, pMaterial, pStreamSpec );
	}
	return g_pShaderDevice->CreateStaticMesh( vertexFormat, pTextureBudgetGroup, pMaterial, pStreamSpec );
}

CMaterialSystem * IMatRenderContext::GetMaterialSystem() const
{
	return m_pMaterialSystem;
}

bool IMatRenderContext::IsInitialized() const
{
	return ( m_pHardwareContext != nullptr );
}

bool IMatRenderContext::GetUserClipTransform( VMatrix &worldToView )
{
		CannotSupport();
		return false;
}

CMemoryStack & IMatRenderContext::Vertices()
{
	return m_Vertices;
}

CMemoryStack & IMatRenderContext::Indices()
{
	return m_Indices;
}
