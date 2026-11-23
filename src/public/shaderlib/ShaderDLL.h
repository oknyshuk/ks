#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

#include <materialsystem/IShader.h>
#include "shaderlib/shadercombosemantics.h"
import ks.tier1.cvar;
import std;

//-----------------------------------------------------------------------------
// forward declarations
//-----------------------------------------------------------------------------
class IShader;
class ICvar;
struct ShaderComboInformation_t;

//-----------------------------------------------------------------------------
// The shader DLL: the list of shaders and shader combo semantics it defines.
// IShaderDLLInternal derives from it; the one instance is an IShaderDLLInternal.
//-----------------------------------------------------------------------------
class IShaderDLL
{
public:
	IShaderDLL();
	IShaderDLL( const IShaderDLL & ) = delete;
	IShaderDLL &operator=( const IShaderDLL & ) = delete;

	// Adds a shader to the list of shaders
	void InsertShader( IShader *pShader );

	void AddShaderComboInformation( const ShaderComboSemantics_t *pSemantics );

protected:
	std::vector< IShader * >	m_ShaderList;
	std::vector< const ShaderComboSemantics_t * > m_ShaderComboSemantics;
};


//-----------------------------------------------------------------------------
// Singleton interface
//-----------------------------------------------------------------------------
IShaderDLL *GetShaderDLL();

//-----------------------------------------------------------------------------
// Singleton interface for CVars
//-----------------------------------------------------------------------------
ICvar *GetCVar();
