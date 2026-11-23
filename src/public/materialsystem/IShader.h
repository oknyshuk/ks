#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

//==================================================================================================
// **this goes into both platforms which run the translator, either the real Mac client or
// the Windows client running with r_emulategl mode **
//

// user clip plane 0 goes in DXABSTRACT_VS_CLIP_PLANE_BASE... plane 1 goes in the slot after that
// dxabstract uses these constants to check plane index limit and to deliver planes to shader for DP4 -> oCLP[n]

//==================================================================================================

#include "materialsystem/imaterialsystem.h"
#include "materialsystem/ishaderapi.h"
import ks.core.basetypes;
import ks.core.types;
import ks.core.wchartypes;

//-----------------------------------------------------------------------------
// forward declarations
//-----------------------------------------------------------------------------
class IMaterialVar;
class IShaderShadow;
class IShaderDynamicAPI;
class IShaderSystem;
class CBasePerMaterialContextData;


//-----------------------------------------------------------------------------
// Shader flags
//-----------------------------------------------------------------------------
enum ShaderFlags_t
{
	SHADER_NOT_EDITABLE = 0x1
};


//-----------------------------------------------------------------------------
// Shader parameter flags
//-----------------------------------------------------------------------------
enum ShaderParamFlags_t
{
	SHADER_PARAM_NOT_EDITABLE = 0x1
};


//-----------------------------------------------------------------------------
// Information about each shader parameter
//-----------------------------------------------------------------------------
struct ShaderParamInfo_t
{
	const char *m_pName;
	const char *m_pHelp;
	ShaderParamType_t m_Type;
	const char *m_pDefaultValue;
	int m_nFlags;
};



//-----------------------------------------------------------------------------
// shaders can keep per material data in classes descended from this
//-----------------------------------------------------------------------------
// A per-material context is one of the closed set ShaderContextKinds (stdshaders/shader_context_kinds.h);
// m_Kind is its kind there, 0 for a plain CBasePerMaterialContextData (the root of the set).
class CBasePerMaterialContextData
{
public:
	uint32 m_nVarChangeID;
	bool m_bMaterialVarsChanged;							// set by mat system when material vars change. shader should rehtink and then clear the var
	uint16 m_Kind;

	[[gnu::always_inline]] inline explicit CBasePerMaterialContextData( uint16 kind = 0 )
		: m_Kind( kind )
	{
		m_bMaterialVarsChanged = true;
		m_nVarChangeID = 0xffffffff;
	}
};

// Destroys a per-material context of any kind (deletes the concrete type).
void DestroyShaderContextData( CBasePerMaterialContextData *pContextData );


//-----------------------------------------------------------------------------
// shaders keep per instance data (the instance command buffer) in this
//-----------------------------------------------------------------------------
class CBasePerInstanceContextData
{
public:
	CBasePerInstanceContextData() : m_pCommandBuffer( nullptr ), m_nSize( 0 ) {}
	CBasePerInstanceContextData( const CBasePerInstanceContextData & ) = delete;
	CBasePerInstanceContextData &operator=( const CBasePerInstanceContextData & ) = delete;
	~CBasePerInstanceContextData()
	{
		delete[] m_pCommandBuffer;
	}

	unsigned char* GetInstanceCommandBuffer()
	{
		return m_pCommandBuffer;
	}

	unsigned char *m_pCommandBuffer;
	int m_nSize;
};


//-----------------------------------------------------------------------------
// Standard vertex shader constants
//-----------------------------------------------------------------------------
enum
{
	// Standard vertex shader constants
	VERTEX_SHADER_MATH_CONSTANTS0 = 0,
	VERTEX_SHADER_MATH_CONSTANTS1 = 1,
	VERTEX_SHADER_CAMERA_POS = 2,
	VERTEX_SHADER_LIGHT_INDEX = 3,
	VERTEX_SHADER_MODELVIEWPROJ = 4,
	VERTEX_SHADER_VIEWPROJ = 8,
	VERTEX_SHADER_SHADER_SPECIFIC_CONST_12 = 12,
	VERTEX_SHADER_FLEXSCALE = 13,
	VERTEX_SHADER_SHADER_SPECIFIC_CONST_10 = 14,
	VERTEX_SHADER_SHADER_SPECIFIC_CONST_11 = 15,
	VERTEX_SHADER_FOG_PARAMS = 16,
	VERTEX_SHADER_VIEWMODEL = 17,
	VERTEX_SHADER_AMBIENT_LIGHT = 21,
	VERTEX_SHADER_LIGHTS = 27,
	VERTEX_SHADER_LIGHT0_POSITION = 29,
	VERTEX_SHADER_MODULATION_COLOR = 47,
	VERTEX_SHADER_SHADER_SPECIFIC_CONST_0 = 48,
	VERTEX_SHADER_SHADER_SPECIFIC_CONST_1 = 49,
	VERTEX_SHADER_SHADER_SPECIFIC_CONST_2 = 50,
	VERTEX_SHADER_SHADER_SPECIFIC_CONST_3 = 51,
	VERTEX_SHADER_SHADER_SPECIFIC_CONST_4 = 52,
	VERTEX_SHADER_SHADER_SPECIFIC_CONST_5 = 53,
	VERTEX_SHADER_SHADER_SPECIFIC_CONST_6 = 54,
	VERTEX_SHADER_SHADER_SPECIFIC_CONST_7 = 55,
	VERTEX_SHADER_SHADER_SPECIFIC_CONST_8 = 56,
	VERTEX_SHADER_SHADER_SPECIFIC_CONST_9 = 57,
	VERTEX_SHADER_MODEL = 58,
	//
	// We reserve up through 217 for the 53 bones supported on DX9
	//
	VERTEX_SHADER_SHADER_SPECIFIC_CONST_CSM = 37,	// to match the define in common_vs_fxc.h

    VERTEX_SHADER_SHADER_SPECIFIC_CONST_13 = 217,
	VERTEX_SHADER_SHADER_SPECIFIC_CONST_14 = 219,
	VERTEX_SHADER_SHADER_SPECIFIC_CONST_15 = 221,
	VERTEX_SHADER_SHADER_SPECIFIC_CONST_16 = 223,

    // 254		ClipPlane0				|------ OpenGL will jam clip planes into these two
    // 255		ClipPlane1				|
    
	VERTEX_SHADER_FLEX_WEIGHTS = 1024,
	VERTEX_SHADER_MAX_FLEX_WEIGHT_COUNT = 512,
};

template <typename T1> [[gnu::always_inline]] inline auto VERTEX_SHADER_BONE_TRANSFORM( T1 k ) { return ( VERTEX_SHADER_MODEL + 3 * (k) ); }

//-----------------------------------------------------------------------------
// Standard vertex shader constants
//-----------------------------------------------------------------------------
enum
{
	// Standard vertex shader constants
	VERTEX_SHADER_LIGHT_ENABLE_BOOL_CONST = 0,
	VERTEX_SHADER_LIGHT_ENABLE_BOOL_CONST_COUNT = 4,

	VERTEX_SHADER_SHADER_SPECIFIC_BOOL_CONST_0 = 4,
	VERTEX_SHADER_SHADER_SPECIFIC_BOOL_CONST_1 = 5,
	VERTEX_SHADER_SHADER_SPECIFIC_BOOL_CONST_2 = 6,
	VERTEX_SHADER_SHADER_SPECIFIC_BOOL_CONST_3 = 7,
	VERTEX_SHADER_SHADER_SPECIFIC_BOOL_CONST_4 = 8,
	VERTEX_SHADER_SHADER_SPECIFIC_BOOL_CONST_5 = 9,
	VERTEX_SHADER_SHADER_SPECIFIC_BOOL_CONST_6 = 10,
	VERTEX_SHADER_SHADER_SPECIFIC_BOOL_CONST_7 = 11,
};


//-----------------------------------------------------------------------------
// The public methods exposed by each shader. IShader is the root of the closed set of shaders
// (ShaderKinds, stdshaders/shader_dispatch.cpp, where these are defined): each method runs the
// M_Impl of the shader of kind m_Kind nearest to it (CBaseShader has the defaults).
//-----------------------------------------------------------------------------
class IShader
{
public:
	IShader() = default;
	IShader( const IShader & ) = delete;
	IShader &operator=( const IShader & ) = delete;

	// Returns the shader name
	char const* GetName( ) const;

	// returns the shader fallbacks
	char const* GetFallbackShader( IMaterialVar** params ) const;

	// Shader parameters
	int GetParamCount( ) const;
	const ShaderParamInfo_t& GetParamInfo( int paramIndex ) const;

	void InitShaderParams( IMaterialVar** ppParams, const char *pMaterialName );
	void InitShaderInstance( IMaterialVar** ppParams, IShaderSystem *pShaderInit, const char *pMaterialName, const char *pTextureGroupName );
	void DrawElements( IMaterialVar **params, int nModulationFlags,
		IShaderShadow* pShaderShadow, IShaderDynamicAPI* pShaderAPI,
		VertexCompressionType_t vertexCompression, CBasePerMaterialContextData **pContextDataPtr, CBasePerInstanceContextData** pInstanceDataPtr );

	void ExecuteFastPath( int * vsDynIndex, int *psDynIndex, IMaterialVar** params,
		IShaderDynamicAPI * pShaderAPI, VertexCompressionType_t vertexCompression, CBasePerMaterialContextData **pContextDataPtr,
		BOOL bCSMEnabled );

	// FIXME: Figure out a better way to do this?
	int ComputeModulationFlags( IMaterialVar** params, IShaderDynamicAPI* pShaderAPI );
	bool NeedsPowerOfTwoFrameBufferTexture( IMaterialVar **params, bool bCheckSpecificToThisFrame = true ) const;
	bool NeedsFullFrameBufferTexture( IMaterialVar **params, bool bCheckSpecificToThisFrame = true ) const;
	bool IsTranslucent( IMaterialVar **params ) const;

	int GetFlags() const;

	void SetPPParams( IMaterialVar **params );
	void SetModulationFlags( int modulationFlags );

	// The shader's kind in ShaderKinds; set when it is registered.
	uint16 m_Kind = 0;
};


//-----------------------------------------------------------------------------
// Shader dictionaries defined in DLLs
//-----------------------------------------------------------------------------
enum PrecompiledShaderType_t
{
	PRECOMPILED_VERTEX_SHADER = 0,
	PRECOMPILED_PIXEL_SHADER,

	PRECOMPILED_SHADER_TYPE_COUNT,
};


//-----------------------------------------------------------------------------
// Flags field of PrecompiledShader_t
//-----------------------------------------------------------------------------
enum
{
	// runtime flags
	SHADER_IS_ASM = 0x1,
	SHADER_FAILED_LOAD = 0x2,
};

// size of the VS register bank in ARB / GLSL we expose
inline constexpr auto DXABSTRACT_VS_PARAM_SLOTS = 256;
inline constexpr auto DXABSTRACT_VS_FIRST_BONE_SLOT = VERTEX_SHADER_MODEL;
inline constexpr auto DXABSTRACT_VS_LAST_BONE_SLOT = ( VERTEX_SHADER_SHADER_SPECIFIC_CONST_13 - 1 );
inline constexpr auto DXABSTRACT_VS_CLIP_PLANE_BASE = (DXABSTRACT_VS_PARAM_SLOTS-2);
