// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2008 Valve Corporation

// Purpose: Manager for texture containing subd data

#include "isubdinternal.h"
#include "materialsystem_global.h"
#include "studio.h"

constexpr auto SUBD_TEXTURE_WIDTH = 30;
constexpr auto SUBD_TEXTURE_HEIGHT = 8192; // If we need more than 8192 patches, we may be in trouble

//-----------------------------------------------------------------------------
// Singleton
//-----------------------------------------------------------------------------
static ISubDMgr s_SubDMgr;
ISubDMgr *g_pSubDMgr = &s_SubDMgr;


//-----------------------------------------------------------------------------
// Constructor
//-----------------------------------------------------------------------------
ISubDMgr::ISubDMgr()
{
	m_nRowsLocked = 0;
	m_nOffsetGeometry = 0;
	m_nOffsetTangents = 0;
	m_hSysMem = INVALID_SHADERAPI_TEXTURE_HANDLE;
	m_hDefaultPool = INVALID_SHADERAPI_TEXTURE_HANDLE;
}

bool ISubDMgr::ShouldAllocateTextures()
{
	return true;
//	return g_pMaterialSystemHardwareConfig->SupportsSubdivisionSurfaces(); 
}

int ISubDMgr::GetWidth()
{
	return SUBD_TEXTURE_WIDTH;
}

int ISubDMgr::GetHeight()
{
	return SUBD_TEXTURE_HEIGHT;
}

int ISubDMgr::GetOffsetGeometry()
{
	return m_nOffsetGeometry;
}

int ISubDMgr::GetOffsetTangents()
{
	return m_nOffsetTangents;
}

void ISubDMgr::AllocateTextures()
{
	ReacquireResources();
}

void ISubDMgr::FreeTextures()
{
	ReleaseResources();
}

void ISubDMgr::ReleaseResources()
{
	if ( g_pShaderAPI->IsTexture( m_hSysMem ) )
	{
		g_pShaderAPI->DeleteTexture( m_hSysMem );
		m_hSysMem = INVALID_SHADERAPI_TEXTURE_HANDLE;
	}

	if ( g_pShaderAPI->IsTexture( m_hDefaultPool ) )
	{
		g_pShaderAPI->DeleteTexture( m_hDefaultPool );
		m_hDefaultPool = INVALID_SHADERAPI_TEXTURE_HANDLE;
	}
}

void ISubDMgr::ReacquireResources()
{
	contract_assert( m_hSysMem == INVALID_SHADERAPI_TEXTURE_HANDLE );
	contract_assert( m_hDefaultPool == INVALID_SHADERAPI_TEXTURE_HANDLE );

	// These scratch textures are ~4mb (30*8192*16 bytes) and can
	// accommodate data for 8192 patches
	g_pShaderAPI->CreateTextures( &m_hSysMem, 1, SUBD_TEXTURE_WIDTH, SUBD_TEXTURE_HEIGHT, 0, IMAGE_FORMAT_RGBA32323232F, 1, 1, TEXTURE_CREATE_SYSMEM, "_SubDSysMemTexture", "SubD Textures" );

	g_pShaderAPI->CreateTextures( &m_hDefaultPool, 1, SUBD_TEXTURE_WIDTH, SUBD_TEXTURE_HEIGHT, 0, IMAGE_FORMAT_RGBA32323232F, 1, 1, TEXTURE_CREATE_DEFAULT_POOL | TEXTURE_CREATE_VERTEXTEXTURE, "_SubDVidMemTexture", "SubD Textures" );
	g_pShaderAPI->ModifyTexture( m_hDefaultPool );
	g_pShaderAPI->TexMinFilter( SHADER_TEXFILTERMODE_NEAREST );
	g_pShaderAPI->TexMagFilter( SHADER_TEXFILTERMODE_NEAREST );
}

float *ISubDMgr::Lock( int nRows )
{
	m_nRowsLocked = nRows;
	return (float *) g_pShaderAPI->LockTex( m_hSysMem );
}

void ISubDMgr::Unlock()
{
	g_pShaderAPI->UnlockTex( m_hSysMem );
	g_pShaderAPI->UpdateTexture( 0, 0, SUBD_TEXTURE_WIDTH, m_nRowsLocked, m_hDefaultPool, m_hSysMem );
}

ShaderAPITextureHandle_t ISubDMgr::SubDTexture()
{
	return m_hDefaultPool;
}
