// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

#define DISABLE_PROTECTED_THINGS
#include "togl/rendermechanism.h"
#include "shadershadowdx8.h"
#include "locald3dtypes.h"
#include "shaderapi/ishaderutil.h"
#include "shaderapidx8_global.h"
#include "shaderapidx8.h"
#include "materialsystem/imaterialsystemhardwareconfig.h"
#include "materialsystem/imaterialsystem.h"
#include "imeshdx8.h"
#include "materialsystem/materialsystem_config.h"
#include "vertexshaderdx8.h"

//-----------------------------------------------------------------------------
// The DX8 implementation of the shader setup interface
//-----------------------------------------------------------------------------
class CShaderShadowDX8 final : public IShaderShadowDX8
{
	friend IShaderShadow;
	friend IShaderShadowDX8;

public:
	// constructor, destructor
	CShaderShadowDX8( );
	~CShaderShadowDX8();

	// Initialize render state

	// Sets the default state

	// Methods related to depth buffering

	// Suppresses/activates color writing 

	// Methods related to alpha blending

	// Alpha testing

	// Wireframe/filled polygons

	// Back face culling
	
	// Convert from linear to gamma color space on writes to frame buffer.

	// Convert from gamma to linear on texture fetch.

	// Set up appropriate shadow filtering state (such as Fetch4 on ATI)
	//void SetShadowDepthFiltering( Sampler_t stage );

	// Computes the vertex format

	// Pixel and vertex shader methods

	// Per texture unit stuff

	// Last call to be make before snapshotting

	// Gets at the shadow state


	// Alpha to coverage


private:
	struct SamplerState_t
	{
		bool m_TextureEnable : 1;
	};

	// Computes the blend factor
	D3DBLEND BlendFuncValue( ShaderBlendFactor_t factor ) const;

	// Computes the blend op
	D3DBLENDOP BlendOpValue( ShaderBlendOp_t blendOp ) const;

	// Configures our texture indices
	void ConfigureTextureCoordinates( unsigned int flags );

	// returns true if we're using texture coordinates at a given stage
	bool IsUsingTextureCoordinates( Sampler_t stage ) const;

	// State needed to create the snapshots
	CHardwareConfig* m_pHardwareConfig;
	
	// Alpha blending...
	D3DBLEND	m_SrcBlend;
	D3DBLEND	m_DestBlend;
	D3DBLENDOP	m_BlendOp;

	// Separate alpha blending...
	D3DBLEND	m_SrcBlendAlpha;
	D3DBLEND	m_DestBlendAlpha;
	D3DBLENDOP	m_BlendOpAlpha;

	// Alpha testing
	D3DCMPFUNC	m_AlphaFunc;
	int			m_AlphaRef;

	// The current shadow state
	ShadowState_t m_ShadowState;
	ShadowShaderState_t m_ShadowShaderState;

	// State info stores with each sampler stage
	SamplerState_t m_SamplerState[MAX_SAMPLERS];
	SamplerState_t m_VertexSamplerState[MAX_VERTEX_SAMPLERS];
};


//-----------------------------------------------------------------------------
// Class factory
//-----------------------------------------------------------------------------
static CShaderShadowDX8 s_ShaderShadow;
IShaderShadowDX8 *g_pShaderShadowDx8 = &s_ShaderShadow;

// Every IShaderShadow in this program is the base of s_ShaderShadow, so the downcast is valid.
static CShaderShadowDX8 &Self( IShaderShadow *p ) { return static_cast<CShaderShadowDX8 &>( *p ); }
static const CShaderShadowDX8 &Self( const IShaderShadow *p ) { return static_cast<const CShaderShadowDX8 &>( *p ); }

import ks.core.dbg;
import ks.tier1.createinterface;

IShaderShadow *g_pShaderShadow = &s_ShaderShadow;

//-----------------------------------------------------------------------------
// Global instance
//-----------------------------------------------------------------------------
IShaderShadowDX8* ShaderShadow()
{
	return &s_ShaderShadow;
}


//-----------------------------------------------------------------------------
// Constructor, destructor
//-----------------------------------------------------------------------------
CShaderShadowDX8::CShaderShadowDX8( ) : m_pHardwareConfig(0)
{	
	std::memset( &m_ShadowState, 0, sizeof(m_ShadowState) );
}

CShaderShadowDX8::~CShaderShadowDX8()
{
}


//-----------------------------------------------------------------------------
// Initialize render state
//-----------------------------------------------------------------------------
void IShaderShadowDX8::Init( )
{
	auto &self = Self( this );
	self.m_pHardwareConfig = g_pHardwareConfigDx8;
	
	// Clear out the shadow state
	std::memset( &self.m_ShadowState, 0, sizeof(self.m_ShadowState) );

	self.m_ShadowState.m_FogAndMiscState.m_bDisableFogGammaCorrection = false;

	// Pixel + vertex shaders
	self.m_ShadowShaderState.m_VertexShader = INVALID_SHADER;
	self.m_ShadowShaderState.m_PixelShader = INVALID_SHADER;
	self.m_ShadowShaderState.m_nStaticPshIndex = 0;
	self.m_ShadowShaderState.m_nStaticVshIndex = 0;
	self.m_ShadowShaderState.m_VertexUsage = 0;

	self.m_ShadowState.m_nFetch4Enable = 0;

	for (int i = 0; i < MAX_SAMPLERS; ++i)
	{
		// A *real* measure if the texture stage is being used.
		// we sometimes have to set the shadow state to not mirror this.
		self.m_SamplerState[i].m_TextureEnable = false;
	}
}


//-----------------------------------------------------------------------------
// Sets the default state
//-----------------------------------------------------------------------------
void IShaderShadow::SetDefaultState()
{
	auto &self = Self( this );
	DepthFunc( SHADER_DEPTHFUNC_NEAREROREQUAL );
	EnableDepthWrites( true );
	EnableDepthTest( true );
	EnableColorWrites( true );
	EnableAlphaWrites( false );
	EnableAlphaTest( false );
	EnableBlending( false );
	BlendFunc( SHADER_BLEND_ZERO, SHADER_BLEND_ZERO );
	BlendOp( SHADER_BLEND_OP_ADD );
	EnableBlendingSeparateAlpha( false );
	BlendFuncSeparateAlpha( SHADER_BLEND_ZERO, SHADER_BLEND_ZERO );
	BlendOpSeparateAlpha( SHADER_BLEND_OP_ADD );
	AlphaFunc( SHADER_ALPHAFUNC_GEQUAL, 0.7f );
	PolyMode( SHADER_POLYMODEFACE_FRONT_AND_BACK, SHADER_POLYMODE_FILL );
	EnableCulling( true );
	EnableAlphaToCoverage( false );
	EnablePolyOffset( SHADER_POLYOFFSET_DISABLE );
	EnableSRGBWrite( false );
	SetVertexShader( nullptr, 0 );
	SetPixelShader( nullptr, 0 );
	FogMode( SHADER_FOGMODE_DISABLED, false );
	DisableFogGammaCorrection( false );
	self.m_ShadowShaderState.m_VertexUsage = 0;

	int i;
	int nSamplerCount = HardwareConfig()->GetSamplerCount();
	for( i = 0; i < nSamplerCount; i++ )
	{
		EnableTexture( (Sampler_t)i, false );
		EnableSRGBRead( (Sampler_t)i, false );
	}
}


//-----------------------------------------------------------------------------
// Gets at the shadow state
//-----------------------------------------------------------------------------
const ShadowState_t &IShaderShadowDX8::GetShadowState()
{
	auto &self = Self( this );
	return self.m_ShadowState;
}

const ShadowShaderState_t &IShaderShadowDX8::GetShadowShaderState()
{
	auto &self = Self( this );
	return self.m_ShadowShaderState;
}


//-----------------------------------------------------------------------------
// Depth functions...
//-----------------------------------------------------------------------------
void IShaderShadow::DepthFunc( ShaderDepthFunc_t depthFunc )
{
	auto &self = Self( this );
	D3DCMPFUNC zFunc;

	switch( depthFunc )
	{
	case SHADER_DEPTHFUNC_NEVER:
		zFunc = D3DCMP_NEVER;
		break;
	case SHADER_DEPTHFUNC_NEARER:
		zFunc = (ShaderUtil()->GetConfig().bReverseDepth ^ ReverseDepthOnX360()) ? D3DCMP_GREATER : D3DCMP_LESS;
		break;
	case SHADER_DEPTHFUNC_EQUAL:
		zFunc = D3DCMP_EQUAL;
		break;
	case SHADER_DEPTHFUNC_NEAREROREQUAL:
		zFunc = (ShaderUtil()->GetConfig().bReverseDepth ^ ReverseDepthOnX360()) ? D3DCMP_GREATEREQUAL : D3DCMP_LESSEQUAL;
		break;
	case SHADER_DEPTHFUNC_FARTHER:
		zFunc = (ShaderUtil()->GetConfig().bReverseDepth ^ ReverseDepthOnX360()) ? D3DCMP_LESS : D3DCMP_GREATER;
		break;
	case SHADER_DEPTHFUNC_NOTEQUAL:
		zFunc = D3DCMP_NOTEQUAL;
		break;
	case SHADER_DEPTHFUNC_FARTHEROREQUAL:
		zFunc = (ShaderUtil()->GetConfig().bReverseDepth ^ ReverseDepthOnX360()) ? D3DCMP_LESSEQUAL : D3DCMP_GREATEREQUAL;
		break;
	case SHADER_DEPTHFUNC_ALWAYS:
		zFunc = D3DCMP_ALWAYS;
		break;
	default:
		zFunc = D3DCMP_ALWAYS;
		Warning( "DepthFunc: invalid param\n" );
		break;
	}

	self.m_ShadowState.m_DepthTestState.m_ZFunc = zFunc;
}

void IShaderShadow::EnableDepthWrites( bool bEnable )
{
	auto &self = Self( this );
	self.m_ShadowState.m_DepthTestState.m_ZWriteEnable = bEnable;
}

void IShaderShadow::EnableDepthTest( bool bEnable )
{
	auto &self = Self( this );
	self.m_ShadowState.m_DepthTestState.m_ZEnable = bEnable ? D3DZB_TRUE : D3DZB_FALSE;
}

void IShaderShadow::EnablePolyOffset( PolygonOffsetMode_t nOffsetMode )
{
	auto &self = Self( this );
	self.m_ShadowState.m_DepthTestState.m_ZBias = nOffsetMode;
}

//-----------------------------------------------------------------------------
// Color write state
//-----------------------------------------------------------------------------
void IShaderShadow::EnableColorWrites( bool bEnable )
{
	auto &self = Self( this );
	if (bEnable)
	{
		self.m_ShadowState.m_DepthTestState.m_ColorWriteEnable |= D3DCOLORWRITEENABLE_BLUE |
							D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_RED;
	}
	else
	{
		self.m_ShadowState.m_DepthTestState.m_ColorWriteEnable &= ~( D3DCOLORWRITEENABLE_BLUE |
							D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_RED );
	}
}

void IShaderShadow::EnableAlphaWrites( bool bEnable )
{
	auto &self = Self( this );
	if (bEnable)
	{
		self.m_ShadowState.m_DepthTestState.m_ColorWriteEnable |= D3DCOLORWRITEENABLE_ALPHA;
	}
	else
	{
		self.m_ShadowState.m_DepthTestState.m_ColorWriteEnable &= ~D3DCOLORWRITEENABLE_ALPHA;
	}
}


//-----------------------------------------------------------------------------
// Alpha blending states
//-----------------------------------------------------------------------------
void IShaderShadow::EnableBlending( bool bEnable )
{
	auto &self = Self( this );
	self.m_ShadowState.m_AlphaBlendState.m_AlphaBlendEnable = bEnable;
	self.m_ShadowState.m_AlphaBlendState.m_AlphaBlendEnabledForceOpaque = false;
}

void IShaderShadow::EnableBlendingForceOpaque( bool bEnable )
{
	auto &self = Self( this );
	self.m_ShadowState.m_AlphaBlendState.m_AlphaBlendEnable = bEnable;
	self.m_ShadowState.m_AlphaBlendState.m_AlphaBlendEnabledForceOpaque = true;
}

// Separate alpha blending
void IShaderShadow::EnableBlendingSeparateAlpha( bool bEnable )
{
	auto &self = Self( this );
	self.m_ShadowState.m_AlphaBlendState.m_SeparateAlphaBlendEnable = bEnable;
}

void IShaderShadow::EnableAlphaTest( bool bEnable )
{
	auto &self = Self( this );
	self.m_ShadowState.m_AlphaTestAndMiscState.m_AlphaTestEnable = bEnable;
}

void IShaderShadow::AlphaFunc( ShaderAlphaFunc_t alphaFunc, float alphaRef /* [0-1] */ )
{
	auto &self = Self( this );
	D3DCMPFUNC d3dCmpFunc;

	switch( alphaFunc )
	{
	case SHADER_ALPHAFUNC_NEVER:
		d3dCmpFunc = D3DCMP_NEVER;
		break;
	case SHADER_ALPHAFUNC_LESS:
		d3dCmpFunc = D3DCMP_LESS;
		break;
	case SHADER_ALPHAFUNC_EQUAL:
		d3dCmpFunc = D3DCMP_EQUAL;
		break;
	case SHADER_ALPHAFUNC_LEQUAL:
		d3dCmpFunc = D3DCMP_LESSEQUAL;
		break;
	case SHADER_ALPHAFUNC_GREATER:
		d3dCmpFunc = D3DCMP_GREATER;
		break;
	case SHADER_ALPHAFUNC_NOTEQUAL:
		d3dCmpFunc = D3DCMP_NOTEQUAL;
		break;
	case SHADER_ALPHAFUNC_GEQUAL:
		d3dCmpFunc = D3DCMP_GREATEREQUAL;
		break;
	case SHADER_ALPHAFUNC_ALWAYS:
		d3dCmpFunc = D3DCMP_ALWAYS;
		break;
	default:
		Warning( "AlphaFunc: invalid param\n" );
		return;
	}

	self.m_AlphaFunc = d3dCmpFunc;
	self.m_AlphaRef = (int)(alphaRef * 255);
}

D3DBLEND CShaderShadowDX8::BlendFuncValue( ShaderBlendFactor_t factor ) const
{
	switch( factor )
	{
	case SHADER_BLEND_ZERO:
		return D3DBLEND_ZERO;

	case SHADER_BLEND_ONE:
		return D3DBLEND_ONE;

	case SHADER_BLEND_DST_COLOR:
		return D3DBLEND_DESTCOLOR;

	case SHADER_BLEND_ONE_MINUS_DST_COLOR:
		return D3DBLEND_INVDESTCOLOR;

	case SHADER_BLEND_SRC_ALPHA:
		return D3DBLEND_SRCALPHA;

	case SHADER_BLEND_ONE_MINUS_SRC_ALPHA:
		return D3DBLEND_INVSRCALPHA;

	case SHADER_BLEND_DST_ALPHA:
		return D3DBLEND_DESTALPHA;

	case SHADER_BLEND_ONE_MINUS_DST_ALPHA:
		return D3DBLEND_INVDESTALPHA;

	case SHADER_BLEND_SRC_ALPHA_SATURATE:
		return D3DBLEND_SRCALPHASAT;

	case SHADER_BLEND_SRC_COLOR:
		return D3DBLEND_SRCCOLOR;

	case SHADER_BLEND_ONE_MINUS_SRC_COLOR:
		return D3DBLEND_INVSRCCOLOR;
	}

	Warning( "BlendFunc: invalid factor\n" );
	return D3DBLEND_ONE;
}

D3DBLENDOP CShaderShadowDX8::BlendOpValue( ShaderBlendOp_t blendOp ) const
{
	switch( blendOp )
	{
	case SHADER_BLEND_OP_ADD:
		return D3DBLENDOP_ADD;

	case SHADER_BLEND_OP_SUBTRACT:
		return D3DBLENDOP_SUBTRACT;

	case SHADER_BLEND_OP_REVSUBTRACT:
		return D3DBLENDOP_REVSUBTRACT;

	case SHADER_BLEND_OP_MIN:
		return D3DBLENDOP_MIN;

	case SHADER_BLEND_OP_MAX:
		return D3DBLENDOP_MAX;
	}

	Warning( "BlendOp: invalid op\n" );
	return D3DBLENDOP_ADD;
}

void IShaderShadow::BlendFunc( ShaderBlendFactor_t srcFactor, ShaderBlendFactor_t dstFactor )
{
	auto &self = Self( this );
	D3DBLEND d3dSrcFactor = self.BlendFuncValue( srcFactor );
	D3DBLEND d3dDstFactor = self.BlendFuncValue( dstFactor );
	self.m_SrcBlend = d3dSrcFactor;
	self.m_DestBlend = d3dDstFactor;
}

// Separate alpha blending
void IShaderShadow::BlendFuncSeparateAlpha( ShaderBlendFactor_t srcFactor, ShaderBlendFactor_t dstFactor )
{
	auto &self = Self( this );
	D3DBLEND d3dSrcFactor = self.BlendFuncValue( srcFactor );
	D3DBLEND d3dDstFactor = self.BlendFuncValue( dstFactor );
	self.m_SrcBlendAlpha = d3dSrcFactor;
	self.m_DestBlendAlpha = d3dDstFactor;
}

void IShaderShadow::BlendOp( ShaderBlendOp_t blendOp )
{
	auto &self = Self( this );
	self.m_BlendOp = self.BlendOpValue( blendOp );
}

void IShaderShadow::BlendOpSeparateAlpha( ShaderBlendOp_t blendOp )
{
	auto &self = Self( this );
	self.m_BlendOpAlpha = self.BlendOpValue( blendOp );
}

//-----------------------------------------------------------------------------
// Polygon fill mode states
//-----------------------------------------------------------------------------
void IShaderShadow::PolyMode( ShaderPolyModeFace_t face, ShaderPolyMode_t polyMode )
{
	auto &self = Self( this );
	// DX8 can't handle different modes on front and back faces
// FIXME:	Assert( face == SHADER_POLYMODEFACE_FRONT_AND_BACK );
	if (face == SHADER_POLYMODEFACE_BACK)
		return;
	
	D3DFILLMODE fillMode;
	switch( polyMode )
	{
	case SHADER_POLYMODE_POINT:
		fillMode = D3DFILL_POINT;
		break;
	case SHADER_POLYMODE_LINE:
		fillMode =  D3DFILL_WIREFRAME;
		break;
	case SHADER_POLYMODE_FILL:
		fillMode =  D3DFILL_SOLID;
		break;
	default:
		Warning( "PolyMode: invalid poly mode\n" );
		return;
	}

	self.m_ShadowState.m_AlphaTestAndMiscState.m_FillMode = fillMode;
}


//-----------------------------------------------------------------------------
// Backface cull states
//-----------------------------------------------------------------------------
void IShaderShadow::EnableCulling( bool bEnable )
{
	auto &self = Self( this );
	self.m_ShadowState.m_AlphaTestAndMiscState.m_CullEnable = bEnable;
}


//-----------------------------------------------------------------------------
// Alpha to coverage
//-----------------------------------------------------------------------------
void IShaderShadow::EnableAlphaToCoverage( bool bEnable )
{
	auto &self = Self( this );
	self.m_ShadowState.m_AlphaTestAndMiscState.m_EnableAlphaToCoverage = bEnable;
}

//-----------------------------------------------------------------------------
// Enables auto-conversion from linear to gamma space on write to framebuffer.
//-----------------------------------------------------------------------------
void IShaderShadow::EnableSRGBWrite( bool bEnable )
{
	auto &self = Self( this );
	if ( self.m_pHardwareConfig->SupportsSRGB() )
	{
		self.m_ShadowState.m_FogAndMiscState.m_SRGBWriteEnable = bEnable;
	}
	else
	{
		self.m_ShadowState.m_FogAndMiscState.m_SRGBWriteEnable = false;
	}
}

void IShaderShadow::EnableTexture( Sampler_t sampler, bool bEnable )
{
	auto &self = Self( this );
	if ( sampler < self.m_pHardwareConfig->GetSamplerCount() )
	{
		self.m_SamplerState[sampler].m_TextureEnable = bEnable;
	}
	else
	{
		Warning( "Attempting to bind a texture to an invalid sampler (%d)!\n", sampler );
	}
}

void IShaderShadow::EnableVertexTexture( VertexTextureSampler_t vtSampler, bool bEnable )
{
	auto &self = Self( this );
	if ( vtSampler < self.m_pHardwareConfig->GetVertexSamplerCount() )
	{
		self.m_VertexSamplerState[vtSampler].m_TextureEnable = bEnable;
	}
	else
	{
		Warning( "Attempting to bind a texture to an invalid vertex sampler (%d)!\n", vtSampler );
	}
}


void IShaderShadow::EnableSRGBRead( Sampler_t sampler, bool bEnable )
{
}


//-----------------------------------------------------------------------------
// Compute the vertex format from vertex descriptor flags
//-----------------------------------------------------------------------------
void IShaderShadow::VertexShaderVertexFormat( unsigned int nFlags, 
	int nTexCoordCount, int* pTexCoordDimensions, int nUserDataSize )
{
	auto &self = Self( this );
	// Code that creates a Mesh should specify whether it contains bone weights+indices, *not* the shader.
	contract_assert( ( nFlags & VERTEX_BONE_INDEX ) == 0 );
	nFlags &= ~VERTEX_BONE_INDEX;

	// This indicates we're using a vertex shader
	self.m_ShadowShaderState.m_VertexUsage = MeshMgr()->ComputeVertexFormat( nFlags, nTexCoordCount, 
		pTexCoordDimensions, 0, nUserDataSize );

	// Avoid an error if vertex stream 0 is too narrow
	if ( CVertexBufferBase::VertexFormatSize( self.m_ShadowShaderState.m_VertexUsage ) <= 16 )
	{
		// FIXME: this is only necessary because we
		//          (a) put the flex normal/position stream in ALL vertex decls
		//          (b) bind stream 0's VB to stream 2 if there is no actual flex data
		//        ...it would be far more sensible to not add stream 2 to all vertex decls.
		static bool bComplained = false;
		if( !bComplained )
		{
			Warning( "ERROR: shader asking for a too-narrow vertex format - you will see errors if running with debug D3D DLLs!\n\tPadding the vertex format with extra texcoords\n\tWill not warn again.\n" );
			bComplained = true;
		}
		// All vertex formats should contain position...
		contract_assert( nFlags & VERTEX_POSITION );
		nFlags |= VERTEX_POSITION;
		// This error should occur only if we have zero texcoords, or if we have a single, 1-D texcoord
		contract_assert( ( nTexCoordCount == 0 ) ||
			    ( ( nTexCoordCount == 1 ) && pTexCoordDimensions && ( pTexCoordDimensions[0] == 1 ) ) );
		nTexCoordCount = 1;
		self.m_ShadowShaderState.m_VertexUsage = MeshMgr()->ComputeVertexFormat( nFlags, nTexCoordCount, nullptr, 0, nUserDataSize );
	}
}


//-----------------------------------------------------------------------------
// Pixel and vertex shader methods
//-----------------------------------------------------------------------------
void IShaderShadow::SetVertexShader( const char* pFileName, int nStaticVshIndex )
{
	auto &self = Self( this );
	char	debugLabel[500] = "";

	self.m_ShadowShaderState.m_VertexShader = ShaderManager()->CreateVertexShader( pFileName, nStaticVshIndex, debugLabel );
	self.m_ShadowShaderState.m_nStaticVshIndex = nStaticVshIndex;
}

void IShaderShadow::SetPixelShader( const char* pFileName, int nStaticPshIndex )
{
	auto &self = Self( this );
	char	debugLabel[500] = "";

	self.m_ShadowShaderState.m_PixelShader = ShaderManager()->CreatePixelShader( pFileName, nStaticPshIndex, debugLabel );
	self.m_ShadowShaderState.m_nStaticPshIndex = nStaticPshIndex;
}


//-----------------------------------------------------------------------------
// Returns the lightmap scale factor
//-----------------------------------------------------------------------------
float IShaderShadow::GetLightMapScaleFactor( void ) const
{
	return g_pHardwareConfigDx8->GetLightMapScaleFactor();
}


//-----------------------------------------------------------------------------
// Fog
//-----------------------------------------------------------------------------
void IShaderShadow::FogMode( ShaderFogMode_t fogMode, bool bVertexFog )
{
	auto &self = Self( this );
	contract_assert( fogMode >= 0 && fogMode < SHADER_FOGMODE_NUMFOGMODES );
	self.m_ShadowState.m_FogAndMiscState.m_FogMode = fogMode;
	self.m_ShadowState.m_FogAndMiscState.m_bVertexFogEnable = bVertexFog;
}

void IShaderShadow::DisableFogGammaCorrection( bool bDisable )
{
	auto &self = Self( this );
	self.m_ShadowState.m_FogAndMiscState.m_bDisableFogGammaCorrection = bDisable;
}


//-----------------------------------------------------------------------------
// NOTE: See Version 5 of this file for NVidia 8-stage shader stuff
//-----------------------------------------------------------------------------
inline bool CShaderShadowDX8::IsUsingTextureCoordinates( Sampler_t sampler ) const
{
	return m_SamplerState[sampler].m_TextureEnable;
}


//-----------------------------------------------------------------------------
// Computes shadow state based on bunches of other parameters
//-----------------------------------------------------------------------------
void IShaderShadowDX8::ComputeAggregateShadowState( )
{
	auto &self = Self( this );
	// Initialize the texture stage usage; this may get changed later
	int nEnableMask = 0;
	for (int i = 0; i < self.m_pHardwareConfig->GetSamplerCount(); ++i)
	{
		if ( self.IsUsingTextureCoordinates( (Sampler_t)i ) )
		{
			nEnableMask |= ( 1 << i );
		}
	}
	// Always use the same alpha src + dest if it's disabled
	// NOTE: This is essential for stateblocks to work
	if ( self.m_ShadowState.m_AlphaBlendState.m_AlphaBlendEnable )
	{
		self.m_ShadowState.m_AlphaBlendState.m_SrcBlend = self.m_SrcBlend;
		self.m_ShadowState.m_AlphaBlendState.m_DestBlend = self.m_DestBlend;
		self.m_ShadowState.m_AlphaBlendState.m_BlendOp = self.m_BlendOp;
	}
	else
	{
		self.m_ShadowState.m_AlphaBlendState.m_SrcBlend = D3DBLEND_ONE;
		self.m_ShadowState.m_AlphaBlendState.m_DestBlend = D3DBLEND_ZERO;
		self.m_ShadowState.m_AlphaBlendState.m_BlendOp = D3DBLENDOP_ADD;
	}

	// GR
	if (self.m_ShadowState.m_AlphaBlendState.m_SeparateAlphaBlendEnable)
	{
		self.m_ShadowState.m_AlphaBlendState.m_SrcBlendAlpha = self.m_SrcBlendAlpha;
		self.m_ShadowState.m_AlphaBlendState.m_DestBlendAlpha = self.m_DestBlendAlpha;
		self.m_ShadowState.m_AlphaBlendState.m_BlendOpAlpha = self.m_BlendOpAlpha;
	}
	else
	{
		self.m_ShadowState.m_AlphaBlendState.m_SrcBlendAlpha = D3DBLEND_ONE;
		self.m_ShadowState.m_AlphaBlendState.m_DestBlendAlpha = D3DBLEND_ZERO;
		self.m_ShadowState.m_AlphaBlendState.m_BlendOpAlpha = D3DBLENDOP_ADD;
	}

	// Use the same func if it's disabled
	if (self.m_ShadowState.m_AlphaTestAndMiscState.m_AlphaTestEnable)
	{
		// If alpha test is enabled, just use the values set
		self.m_ShadowState.m_AlphaTestAndMiscState.m_AlphaFunc = self.m_AlphaFunc;
		self.m_ShadowState.m_AlphaTestAndMiscState.m_AlphaRef = self.m_AlphaRef;
	}
	else
	{
		// A default value
		self.m_ShadowState.m_AlphaTestAndMiscState.m_AlphaFunc = D3DCMP_GREATEREQUAL;
		self.m_ShadowState.m_AlphaTestAndMiscState.m_AlphaRef = 0;

		// If not alpha testing and doing a standard alpha blend, force on alpha testing
		if ( self.m_ShadowState.m_AlphaBlendState.m_AlphaBlendEnable )
		{
			if ( ( self.m_ShadowState.m_AlphaBlendState.m_SrcBlend == D3DBLEND_SRCALPHA ) && ( self.m_ShadowState.m_AlphaBlendState.m_DestBlend == D3DBLEND_INVSRCALPHA ) )
			{
				self.m_ShadowState.m_AlphaTestAndMiscState.m_AlphaFunc = D3DCMP_GREATEREQUAL;
				self.m_ShadowState.m_AlphaTestAndMiscState.m_AlphaRef = 1;
			}
		}
	}

	// Alpha to coverage
	if ( self.m_ShadowState.m_AlphaTestAndMiscState.m_EnableAlphaToCoverage )
	{
		// Only allow this to be enabled if blending is disabled and testing is enabled
		if ( ( self.m_ShadowState.m_AlphaBlendState.m_AlphaBlendEnable == true ) || ( self.m_ShadowState.m_AlphaTestAndMiscState.m_AlphaTestEnable == false ) )
		{
			self.m_ShadowState.m_AlphaTestAndMiscState.m_EnableAlphaToCoverage = false;
		}
	}
}
