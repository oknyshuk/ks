// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2006 Valve Corporation

#include "BaseVSShader.h"
#include "prototype_helper.h"
#include "shader_classes.h"

DEFINE_FALLBACK_SHADER( Prototype, Prototype_dx9 )
BEGIN_VS_SHADER( Prototype_dx9, "Prototype" )
	
		SHADER_PARAM( BUMPMAP, SHADER_PARAM_TYPE_TEXTURE, "", "Normal map" )
		SHADER_PARAM( BUMPFRAME, SHADER_PARAM_TYPE_INTEGER, "0", "Frame number for $bumpmap" )
	END_SHADER_PARAMS

	void CShader::SetupVarsPrototype( PrototypeVars_t &info )
	{
		info.m_nBaseTexture = BASETEXTURE;
		info.m_nBaseTextureFrame = FRAME;
 
		info.m_nBumpmap = BUMPMAP;
		info.m_nBumpFrame = BUMPFRAME;
	}

	SHADER_INIT_PARAMS()
	{
		PrototypeVars_t info;
		SetupVarsPrototype( info );
		InitParamsPrototype( this, params, pMaterialName, info );
	}

	SHADER_FALLBACK
	{
		if ( ( g_pHardwareConfig->GetDXSupportLevel() < 90 ) || ( !g_pHardwareConfig->SupportsPixelShaders_2_b() ) )
		{
			return "Wireframe";
		}

		return 0;
	}

	SHADER_INIT
	{
		PrototypeVars_t info;
		SetupVarsPrototype( info );
		InitPrototype( this, params, info );
	}

	SHADER_DRAW
	{
		PrototypeVars_t info;
		SetupVarsPrototype( info );
		DrawPrototype( this, params, pShaderAPI, pShaderShadow, info, vertexCompression );
	}
END_SHADER
