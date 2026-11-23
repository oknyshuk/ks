// SPDX-License-Identifier: MIT
// Copyright (c) 2026 oknyshuk

#pragma once

// The per-material context types of the shaders, the closed set ShaderContextKinds
// (shader_context_kinds.h). Each constructor is in its shader's helper .cpp.

#include "materialsystem/IShader.h"
#include "shaderlib/commandbuilder.h"
import ks.core.basetypes;

class CCustomWeapon_DX9_Context : public CBasePerMaterialContextData
{
public:
	CCustomWeapon_DX9_Context();
	CCommandBufferBuilder< CFixedCommandStorageBuffer< 800 > > m_SemiStaticCmdsOut;
};

class CLightmapped_4WayBlend_DX9_Context : public CBasePerMaterialContextData
{
public:
	uint8 *m_pStaticCmds;
	CCommandBufferBuilder< CFixedCommandStorageBuffer< 900 > > m_SemiStaticCmdsOut;

	bool m_bVertexShaderFastPath;
	bool m_bPixelShaderFastPath;
	bool m_bFullyOpaque;
	bool m_bFullyOpaqueWithoutAlphaTest;

	void ResetStaticCmds( void )
	{
		if ( m_pStaticCmds )
		{
			delete[] m_pStaticCmds;
			m_pStaticCmds = nullptr;
		}
	}

	CLightmapped_4WayBlend_DX9_Context();

	~CLightmapped_4WayBlend_DX9_Context( void )
	{
		ResetStaticCmds();
	}
};

class CLightmappedGeneric_DX9_Context : public CBasePerMaterialContextData
{
public:
	uint8 *m_pStaticCmds;
	CCommandBufferBuilder< CFixedCommandStorageBuffer< 900 > > m_SemiStaticCmdsOut;

	bool m_bVertexShaderFastPath;
	bool m_bPixelShaderFastPath;
	bool m_bFullyOpaque;
	bool m_bFullyOpaqueWithoutAlphaTest;

	void ResetStaticCmds( void )
	{
		if ( m_pStaticCmds )
		{
			delete[] m_pStaticCmds;
			m_pStaticCmds = nullptr;
		}
	}

	CLightmappedGeneric_DX9_Context();

	~CLightmappedGeneric_DX9_Context( void )
	{
		ResetStaticCmds();
	}
};

class CPhong_DX9_Context : public CBasePerMaterialContextData
{
public:
	CPhong_DX9_Context();
	CCommandBufferBuilder< CFixedCommandStorageBuffer< 800 > > m_SemiStaticCmdsOut;
};

class CSolidEnergy_DX9_Context : public CBasePerMaterialContextData
{
public:
	CSolidEnergy_DX9_Context();
	CCommandBufferBuilder< CFixedCommandStorageBuffer< 800 > > m_SemiStaticCmdsOut;
};

class CVertexLitGeneric_DX9_Context : public CBasePerMaterialContextData
{
public:
	CVertexLitGeneric_DX9_Context();
	CCommandBufferBuilder< CFixedCommandStorageBuffer< 800 > > m_SemiStaticCmdsOut;
};

class CWeaponDecal_DX9_Context : public CBasePerMaterialContextData
{
public:
	CWeaponDecal_DX9_Context();
	CCommandBufferBuilder< CFixedCommandStorageBuffer< 800 > > m_SemiStaticCmdsOut;
};
