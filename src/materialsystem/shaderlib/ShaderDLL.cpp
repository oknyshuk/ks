// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

import ks.math.mathlib;
import ks.platform;
import ks.tier1.convar;
import ks.tier1.interfaces;
import ks.tier1.tier1;
#include "shaderlib/ShaderDLL.h"
#include "materialsystem/IShader.h"
#include "materialsystem/imaterialsystemhardwareconfig.h"
#include "materialsystem/materialsystem_config.h"
#include "materialsystem/ishadersystem.h"
#include "materialsystem/ishaderapi.h"
#include "shaderlib_cvar.h"
import std;
#include "tier2/tier2.h"

// Defined by the material system (cmaterialsystem.cpp, shadersystem.cpp)
extern MaterialSystem_Config_t g_config;
extern IShaderSystem *g_pShaderSystem;

//-----------------------------------------------------------------------------
// Global interfaces/structures
//-----------------------------------------------------------------------------
IMaterialSystemHardwareConfig* g_pHardwareConfig;
const MaterialSystem_Config_t *g_pConfig;


//-----------------------------------------------------------------------------
// Interfaces/structures local to shaderlib
//-----------------------------------------------------------------------------
IShaderSystem* g_pSLShaderSystem;


// Pattern necessary because shaders register themselves in global constructors
static IShaderDLLInternal *s_pShaderDLL;


//-----------------------------------------------------------------------------
// Global accessor
//-----------------------------------------------------------------------------
IShaderDLLInternal *GetShaderDLLInternal()
{
	// Pattern necessary because shaders register themselves in global constructors
	if ( !s_pShaderDLL )
	{
		s_pShaderDLL = new IShaderDLLInternal;
	}

	return s_pShaderDLL;
}

IShaderDLL *GetShaderDLL()
{
	return GetShaderDLLInternal();
}

//-----------------------------------------------------------------------------
// Connect, disconnect...
//-----------------------------------------------------------------------------
IShaderDLL::IShaderDLL()
{
	MathLib_Init( 2.2f, 2.2f, 0.0f, 2.0f );
}


//-----------------------------------------------------------------------------
// Connect, disconnect...
//-----------------------------------------------------------------------------
bool IShaderDLLInternal::Connect( bool bIsMaterialSystem )
{
	g_pHardwareConfig = g_pMaterialSystemHardwareConfig;
	g_pConfig = &g_config;
	g_pSLShaderSystem = g_pShaderSystem;

	if ( !bIsMaterialSystem )
	{
		InitShaderLibCVars();
	}

	return ( g_pConfig != nullptr ) && (g_pHardwareConfig != nullptr) && ( g_pSLShaderSystem != nullptr );
}

void IShaderDLLInternal::Disconnect( bool bIsMaterialSystem )
{
	if ( !bIsMaterialSystem )
	{
		ConVar_Unregister();
	}

	g_pHardwareConfig = nullptr;
	g_pConfig = nullptr;
	g_pSLShaderSystem = nullptr;
}

//-----------------------------------------------------------------------------
// Iterates over all shaders
//-----------------------------------------------------------------------------
int IShaderDLLInternal::ShaderCount() const
{
	return std::ssize( m_ShaderList );
}

IShader *IShaderDLLInternal::GetShader( int nShader ) 
{
	if ( ( nShader < 0 ) || ( nShader >= std::ssize( m_ShaderList ) ) )
		return nullptr;

	return m_ShaderList[nShader];
}


//-----------------------------------------------------------------------------
// Adds to the shader lists
//-----------------------------------------------------------------------------
void IShaderDLL::InsertShader( IShader *pShader )
{
	contract_assert( pShader );
	m_ShaderList.push_back( pShader );
}

//-----------------------------------------------------------------------------
// Iterates over all shader semantics
//-----------------------------------------------------------------------------
int IShaderDLLInternal::ShaderComboSemanticsCount() const
{
	return std::ssize( m_ShaderComboSemantics );
}

const ShaderComboSemantics_t *IShaderDLLInternal::GetComboSemantics( int n ) 
{
	if ( ( n < 0 ) || ( n >= std::ssize( m_ShaderComboSemantics ) ) )
		return nullptr;

	return m_ShaderComboSemantics[n];
}

//-----------------------------------------------------------------------------
// Adds to the shader combo semantics list
//-----------------------------------------------------------------------------
void IShaderDLL::AddShaderComboInformation( const ShaderComboSemantics_t *pSemantics )
{
	m_ShaderComboSemantics.push_back( pSemantics );
}
