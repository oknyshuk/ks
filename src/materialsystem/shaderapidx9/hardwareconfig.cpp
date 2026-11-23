// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

#define DISABLE_PROTECTED_THINGS
import ks.core.cmdline;
import ks.core.dbg;
import ks.math.mathlib;
import ks.platform;
import ks.tier1.convar;
import ks.tier1.iconvar;
import ks.tier1.createinterface;
import ks.tier1.interfaces;
#include "togl/rendermechanism.h"
#include "hardwareconfig.h"
#include "shaderapi/ishaderutil.h"
#include "shaderapi_global.h"
#include "materialsystem/materialsystem_config.h"
import std;
#include "shaderdevicebase.h"


extern ConVar mat_slopescaledepthbias_shadowmap;
extern ConVar mat_depthbias_shadowmap;
static ConVar developer( "developer", "0", FCVAR_MATERIAL_SYSTEM_THREAD | FCVAR_RELEASE, "Set developer message level" ); 

//-----------------------------------------------------------------------------
//
// Hardware Config!
//
//-----------------------------------------------------------------------------
static CHardwareConfig s_HardwareConfig;
CHardwareConfig *g_pHardwareConfigDx8 = &s_HardwareConfig;
IHardwareConfigInternal *g_pHWConfig = &s_HardwareConfig;
IMaterialSystemHardwareConfig *g_pMaterialSystemHardwareConfig = &s_HardwareConfig;

// Every IMaterialSystemHardwareConfig in this program is the base of s_HardwareConfig, so the downcast is valid.
static CHardwareConfig &Self( IMaterialSystemHardwareConfig *p ) { return static_cast<CHardwareConfig &>( *p ); }
static const CHardwareConfig &Self( const IMaterialSystemHardwareConfig *p ) { return static_cast<const CHardwareConfig &>( *p ); }


CHardwareConfig::CHardwareConfig()
{
	std::memset( &m_Caps, 0, sizeof( HardwareCaps_t ) );
	memset( &m_ActualCaps, 0, sizeof( HardwareCaps_t ) );
	memset( &m_UnOverriddenCaps, 0, sizeof( HardwareCaps_t ) );

	m_bHDREnabled = false;

	// FIXME: This is kind of a hack to deal with DX8 worldcraft startup.
	// We can at least have this much texture 
	m_Caps.m_MaxTextureWidth = m_Caps.m_MaxTextureHeight = m_Caps.m_MaxTextureDepth = 256;
}


//-----------------------------------------------------------------------------

bool IMaterialSystemHardwareConfig::GetHDREnabled( void ) const
{
	auto &self = Self( this );
//	printf("\n CHardwareConfig::GetHDREnabled returning m_bHDREnabled value of %s on %8x", m_bHDREnabled?"true":"false", this );
	return self.m_bHDREnabled;
}

void IMaterialSystemHardwareConfig::SetHDREnabled( bool bEnable )
{
	auto &self = Self( this );
//	printf("\n CHardwareConfig::SetHDREnabled setting m_bHDREnabled to value of %s on %8x", bEnable?"true":"false",  this );
	self.m_bHDREnabled = bEnable;
}


//-----------------------------------------------------------------------------
// Gets the recommended configuration associated with a particular dx level
//-----------------------------------------------------------------------------
void CHardwareConfig::ForceCapsToDXLevel( HardwareCaps_t *pCaps, int nDxLevel, const HardwareCaps_t &actualCaps )
{
	if ( nDxLevel > 100 )
		return;

	pCaps->m_nDXSupportLevel = nDxLevel;
	switch( nDxLevel )
	{
	case 90:
		pCaps->m_NumVertexSamplers = 0;
		pCaps->m_nMaxVertexTextureDimension = 0;
		pCaps->m_bSupportsVertexTextures = false;
		pCaps->m_bSupportsBorderColor = false;

		// 2b gets four lights, 2.0 gets two...
		pCaps->m_SupportsPixelShaders_2_b = false;
		pCaps->m_SupportsShaderModel_3_0 = false;
		pCaps->m_MaxNumLights = 2;
		pCaps->m_nMaxViewports = 1;
		pCaps->m_NumPixelShaderConstants = 32;
		pCaps->m_nMaxVertexTextureDimension = 0;
		pCaps->m_bDX10Card = false;
		pCaps->m_bDX10Blending = false;
		pCaps->m_MaxVertexShader30InstructionSlots = 0;
		pCaps->m_MaxPixelShader30InstructionSlots  = 0;
		pCaps->m_bSupportsCascadedShadowMapping = false;
		pCaps->m_nCSMQuality = 0;
		break;

	case 92:
		pCaps->m_NumVertexSamplers = 0;
		pCaps->m_nMaxVertexTextureDimension = 0;
		pCaps->m_bSupportsVertexTextures = false;
		pCaps->m_bSupportsBorderColor = false;

		// 2b gets four lights (iff supports static control flow otherwise 2), 2.0 gets two...
		pCaps->m_SupportsShaderModel_3_0 = false;
		pCaps->m_MaxNumLights = MAX_NUM_LIGHTS;

		pCaps->m_nMaxViewports = 1;
		pCaps->m_NumPixelShaderConstants = 32;
		pCaps->m_nMaxVertexTextureDimension = 0;
		pCaps->m_bDX10Card = false;
		pCaps->m_bDX10Blending = false;
		pCaps->m_MaxVertexShader30InstructionSlots = 0;
		pCaps->m_MaxPixelShader30InstructionSlots  = 0;
        pCaps->m_bSupportsCascadedShadowMapping = false;
		pCaps->m_nCSMQuality = 0;
		break;

	case 95:
		pCaps->m_bDX10Card = false;
		pCaps->m_bDX10Blending = false;
		pCaps->m_nMaxViewports = 1;
		pCaps->m_bSupportsBorderColor = false;
		pCaps->m_MaxNumLights = MAX_NUM_LIGHTS;
		break;

	case 100:
		pCaps->m_MaxNumLights = MAX_NUM_LIGHTS;
		break;

	default:
		contract_assert( 0 );
		break;
	}

}


//-----------------------------------------------------------------------------
// Sets up the hardware caps given the specified DX level
//-----------------------------------------------------------------------------
void CHardwareConfig::SetupHardwareCaps( int nDXLevel, const HardwareCaps_t &actualCaps )
{
	contract_assert( nDXLevel != 0 );

	if ( nDXLevel < actualCaps.m_nMinDXSupportLevel )
	{
		Warning( "Trying to set dxlevel (%d) which is lower than the card can support (%d)!\n", nDXLevel, actualCaps.m_nMinDXSupportLevel );
	}
	if ( nDXLevel > actualCaps.m_nMaxDXSupportLevel )
	{
		Warning( "Trying to set dxlevel (%d) which is higher than the card can support (%d)!\n", nDXLevel, actualCaps.m_nMaxDXSupportLevel );
	}

	std::memcpy( &m_Caps, &actualCaps, sizeof(HardwareCaps_t) );
	memcpy( &m_UnOverriddenCaps, &actualCaps, sizeof(HardwareCaps_t) );

	// Don't bother with fallbacks for DX10 or consoles
	if ( nDXLevel >= 100 )
		return;

	// Don't bother with fallbacks for consoles.

	int nForceDXLevel = CommandLine()->ParmValue( "-maxdxlevel", 0 );
	if ( nForceDXLevel >= 90 )
	{
		nDXLevel = nForceDXLevel;
	}
	else 
	{
		// Don't bother with fallbacks for DX10 or consoles
		if ( ( nDXLevel >= 100 ) )
			return;
	}
	
	// Slam the support level to what we were requested
	m_Caps.m_nDXSupportLevel = nDXLevel;
	{
		// We're falling back to some other dx level
		ForceCapsToDXLevel( &m_Caps, m_Caps.m_nDXSupportLevel, m_ActualCaps );
	}

	// Read dxsupport.cfg which has config overrides for particular cards.
	g_pShaderDeviceMgrBase->ReadHardwareCaps( m_Caps, m_Caps.m_nDXSupportLevel );

	// This is the spot to validate read in caps versus actual caps.
	if ( m_Caps.m_MaxUserClipPlanes > m_ActualCaps.m_MaxUserClipPlanes )
	{
		m_Caps.m_MaxUserClipPlanes = m_ActualCaps.m_MaxUserClipPlanes;
	}
	if ( m_Caps.m_MaxUserClipPlanes == 0 )
	{
		m_Caps.m_UseFastClipping = true;
	}

	// 2b supports more lights than just 2.0
	if ( ( m_Caps.m_SupportsPixelShaders_2_b ) && ( m_Caps.m_nDXSupportLevel >= 92 ) )
	{
		m_Caps.m_MaxNumLights = MAX_NUM_LIGHTS;
	}
	else
	{
		m_Caps.m_MaxNumLights = MAX_NUM_LIGHTS-2;
	}

	m_Caps.m_MaxNumLights = std::min<int>( m_Caps.m_MaxNumLights, MAX_NUM_LIGHTS );

	memcpy( &m_UnOverriddenCaps, &m_Caps, sizeof(HardwareCaps_t) );
}


//-----------------------------------------------------------------------------
// Sets up the hardware caps given the specified DX level
//-----------------------------------------------------------------------------
void CHardwareConfig::SetupHardwareCaps( const ShaderDeviceInfo_t& mode, const HardwareCaps_t &actualCaps )
{
	std::memcpy( &m_ActualCaps, &actualCaps, sizeof(HardwareCaps_t) );
	SetupHardwareCaps( mode.m_nDXLevel, actualCaps );
}


void IMaterialSystemHardwareConfig::OverrideStreamOffsetSupport( bool bOverrideEnabled, bool bEnableSupport )
{
	auto &self = Self( this );
	if ( bOverrideEnabled )
	{
		self.m_Caps.m_bSupportsStreamOffset = bEnableSupport;
		if ( !self.m_ActualCaps.m_bSupportsStreamOffset )
		{
			self.m_Caps.m_bSupportsStreamOffset = false;
		}
	}
	else
	{
		// Go back to default
		self.m_Caps.m_bSupportsStreamOffset = self.m_UnOverriddenCaps.m_bSupportsStreamOffset;
	}
}


//-----------------------------------------------------------------------------
// Implementation of IMaterialSystemHardwareConfig
//-----------------------------------------------------------------------------
bool CHardwareConfig::HasStencilBuffer() const
{
	return StencilBufferBits() > 0;
}

int	 IMaterialSystemHardwareConfig::GetFrameBufferColorDepth() const
{
	if ( !g_pShaderDeviceBase )
		return 0;
	return ShaderUtil()->ImageFormatInfo( g_pShaderDeviceBase->GetBackBufferFormat() ).m_nNumBytes;
}

int IMaterialSystemHardwareConfig::GetSamplerCount() const
{
	auto &self = Self( this );
	return self.m_Caps.m_NumSamplers;
}

int IMaterialSystemHardwareConfig::GetVertexSamplerCount() const
{
	auto &self = Self( this );
	return self.m_Caps.m_NumVertexSamplers;
}

bool IMaterialSystemHardwareConfig::HasSetDeviceGammaRamp() const
{
	auto &self = Self( this );
	return self.m_Caps.m_HasSetDeviceGammaRamp;
}

VertexCompressionType_t IMaterialSystemHardwareConfig::SupportsCompressedVertices() const
{
	auto &self = Self( this );
	return self.m_Caps.m_SupportsCompressedVertices;
}

bool IMaterialSystemHardwareConfig::SupportsBorderColor() const
{
	auto &self = Self( this );
	return self.m_Caps.m_bSupportsBorderColor;
}

bool IMaterialSystemHardwareConfig::SupportsFetch4() const
{
	auto &self = Self( this );
	return self.m_Caps.m_bSupportsFetch4;
}

float IMaterialSystemHardwareConfig::GetShadowDepthBias() const
{
	// FIXME: Should these not use convars?
	return mat_depthbias_shadowmap.GetFloat();
}

float IMaterialSystemHardwareConfig::GetShadowSlopeScaleDepthBias() const
{
	// FIXME: Should these not use convars?
	return mat_slopescaledepthbias_shadowmap.GetFloat();
}

bool IMaterialSystemHardwareConfig::PreferZPrepass() const
{
	auto &self = Self( this );
	return self.m_Caps.m_bPreferZPrepass;
}

bool IMaterialSystemHardwareConfig::SuppressPixelShaderCentroidHackFixup() const
{
	auto &self = Self( this );
	return self.m_Caps.m_bSuppressPixelShaderCentroidHackFixup;
}

bool IMaterialSystemHardwareConfig::PreferTexturesInHWMemory() const
{
	auto &self = Self( this );
	return self.m_Caps.m_bPreferTexturesInHWMemory;
}

bool IMaterialSystemHardwareConfig::PreferHardwareSync() const
{
	auto &self = Self( this );
	return self.m_Caps.m_bPreferHardwareSync;
}

bool IMaterialSystemHardwareConfig::SupportsStaticControlFlow() const
{
	auto &self = Self( this );
	return self.m_Caps.m_bSupportsStaticControlFlow;
}

bool IMaterialSystemHardwareConfig::IsUnsupported() const
{
	auto &self = Self( this );
	return self.m_Caps.m_bUnsupported;
}

ShadowFilterMode_t IMaterialSystemHardwareConfig::GetShadowFilterMode( bool bForceLowQualityShadows, bool bPS30 ) const
{
	auto &self = Self( this );
	static ConVarRef gpu_level( "gpu_level" );
	int nGPULevel = gpu_level.GetInt();
	
    const bool bUseLowQualityShadows = ( nGPULevel < 2 ) || ( bForceLowQualityShadows );
	
	// Currently Mac or PS3
	if ( !self.m_Caps.m_bSupportsShadowDepthTextures )
		return SHADOWFILTERMODE_DEFAULT;


	return SHADOWFILTERMODE_DEFAULT;
}

static ConVar r_shader_srgb( "r_shader_srgb", "0", FCVAR_MATERIAL_SYSTEM_THREAD, "-1 = use hardware caps. 0 = use hardware srgb. 1 = use shader srgb(software lookup)" );		// -1=use caps 0=off 1=on
static ConVar r_shader_srgbread( "r_shader_srgbread", "0", FCVAR_MATERIAL_SYSTEM_THREAD, "1 = use shader srgb texture reads, 0 = use HW" );

int IMaterialSystemHardwareConfig::NeedsShaderSRGBConversion() const
{
	auto &self = Self( this );


	int cValue = r_shader_srgb.GetInt();
	switch( cValue )
	{
		case 0:
			return false;

		case 1:
			return true;

		default:
			return self.m_ActualCaps.m_bDX10Blending;			// !!! change to return false after portal depot built!!!!!
	}
}

bool IMaterialSystemHardwareConfig::UsesSRGBCorrectBlending() const
{
	auto &self = Self( this );
	int cValue = r_shader_srgb.GetInt();
	return ( cValue == 0 ) && ( self.m_ActualCaps.m_bDX10Blending );
}

static ConVar mat_disablehwmorph( "mat_disablehwmorph", "0", FCVAR_MATERIAL_SYSTEM_THREAD | FCVAR_DEVELOPMENTONLY, "Disables HW morphing for particular mods" );
static int s_bEnableFastVertexTextures = -1;
static bool s_bDisableHWMorph = false;
bool IMaterialSystemHardwareConfig::HasFastVertexTextures() const
{
	// NOTE: This disallows you to change mat_disablehwmorph on the fly
	if ( s_bEnableFastVertexTextures < 0 )
	{
		s_bEnableFastVertexTextures = 1;
		if ( CommandLine()->FindParm( "-disallowhwmorph" ) )
		{
			s_bEnableFastVertexTextures = 0;
		}
		s_bDisableHWMorph = ( mat_disablehwmorph.GetInt() != 0 );
	}

	return ( s_bEnableFastVertexTextures != 0 ) && ( !s_bDisableHWMorph ) && ( GetDXSupportLevel() >= 100 );
}

bool IMaterialSystemHardwareConfig::ActualHasFastVertexTextures() const
{
	// NOTE: This disallows you to change mat_disablehwmorph on the fly
	if ( s_bEnableFastVertexTextures < 0 )
	{
		s_bEnableFastVertexTextures = 1;
		if ( CommandLine()->FindParm( "-disallowhwmorph" ) )
		{
			s_bEnableFastVertexTextures = 0;
		}
		s_bDisableHWMorph = ( mat_disablehwmorph.GetInt() != 0 );
	}

	return ( s_bEnableFastVertexTextures != 0 ) && ( !s_bDisableHWMorph ) && ( GetMaxDXSupportLevel() >= 100 );
}

int IMaterialSystemHardwareConfig::MaxHWMorphBatchCount() const
{
	return ShaderUtil()->MaxHWMorphBatchCount();
}

int IMaterialSystemHardwareConfig::MaximumAnisotropicLevel() const
{
	auto &self = Self( this );
	return self.m_Caps.m_nMaxAnisotropy;
}

int IMaterialSystemHardwareConfig::MaxTextureWidth() const
{
	auto &self = Self( this );
	return self.m_Caps.m_MaxTextureWidth;
}

int IMaterialSystemHardwareConfig::MaxTextureHeight() const
{
	auto &self = Self( this );
	return self.m_Caps.m_MaxTextureHeight;
}

int	IMaterialSystemHardwareConfig::TextureMemorySize() const
{
	auto &self = Self( this );
	return self.m_Caps.m_TextureMemorySize;
}

bool IMaterialSystemHardwareConfig::SupportsMipmappedCubemaps() const
{
	auto &self = Self( this );
	return self.m_Caps.m_SupportsMipmappedCubemaps;
}

int	 IMaterialSystemHardwareConfig::NumVertexShaderConstants() const
{
	auto &self = Self( this );
	return self.m_Caps.m_NumVertexShaderConstants;
}

int	 CHardwareConfig::NumBooleanVertexShaderConstants() const
{
	return m_Caps.m_NumBooleanVertexShaderConstants;
}

int	 CHardwareConfig::NumIntegerVertexShaderConstants() const
{
	return m_Caps.m_NumIntegerVertexShaderConstants;
}

int	 IMaterialSystemHardwareConfig::NumPixelShaderConstants() const
{
	auto &self = Self( this );
	return self.m_Caps.m_NumPixelShaderConstants;
}

int	 CHardwareConfig::NumBooleanPixelShaderConstants() const
{
	return m_Caps.m_NumBooleanPixelShaderConstants;
}

int	 CHardwareConfig::NumIntegerPixelShaderConstants() const
{
	return m_Caps.m_NumIntegerPixelShaderConstants;
}

int	 IMaterialSystemHardwareConfig::MaxNumLights() const
{
	auto &self = Self( this );
	return self.m_Caps.m_MaxNumLights;
}

int IMaterialSystemHardwareConfig::MaxTextureAspectRatio() const
{
	auto &self = Self( this );
	return self.m_Caps.m_MaxTextureAspectRatio;
}

int	 IMaterialSystemHardwareConfig::MaxVertexShaderBlendMatrices() const
{
	auto &self = Self( this );
	return self.m_Caps.m_MaxVertexShaderBlendMatrices;
}

// Useful for testing fastclip on Windows
extern ConVar mat_fastclip;

int IMaterialSystemHardwareConfig::MaxUserClipPlanes() const
{
	auto &self = Self( this );
	if ( mat_fastclip.GetBool() )
		return 0;

	return self.m_Caps.m_MaxUserClipPlanes;
}

bool IMaterialSystemHardwareConfig::UseFastClipping() const
{
	auto &self = Self( this );
	// rbarris broke this up for easier view of outcome in debugger
	bool fastclip = mat_fastclip.GetBool();
	
	bool result = self.m_Caps.m_UseFastClipping || fastclip;
	
	return result;
}

int IMaterialSystemHardwareConfig::MaxTextureDepth() const
{
	auto &self = Self( this );
	return self.m_Caps.m_MaxTextureDepth;
}

int IMaterialSystemHardwareConfig::GetDXSupportLevel() const
{
	auto &self = Self( this );
	return self.m_Caps.m_nDXSupportLevel;
}

const char *IMaterialSystemHardwareConfig::GetShaderDLLName() const
{
	auto &self = Self( this );
	return ( self.m_Caps.m_pShaderDLL && self.m_Caps.m_pShaderDLL[0] ) ? self.m_Caps.m_pShaderDLL : "DEFAULT";
}

bool IMaterialSystemHardwareConfig::ReadPixelsFromFrontBuffer() const
{

	// GR - in DX 9.0a can blit from MSAA back buffer
	return false;
}

bool IMaterialSystemHardwareConfig::PreferDynamicTextures() const
{
	auto &self = Self( this );

	return self.m_Caps.m_PreferDynamicTextures;
}

bool IMaterialSystemHardwareConfig::SupportsHDR() const
{
	// This is a deprecated function. . use GetHDRType instead.  For shipping HL2, this always being false is correct.
	contract_assert( 0 );
	return false;
}

bool IMaterialSystemHardwareConfig::SupportsHDRMode( HDRType_t nHDRType ) const
{
	auto &self = Self( this );
	switch( nHDRType )
	{
		case HDR_TYPE_NONE:
			return true;

		case HDR_TYPE_INTEGER:
			return ( self.m_Caps.m_MaxHDRType == HDR_TYPE_INTEGER ) || ( self.m_Caps.m_MaxHDRType == HDR_TYPE_FLOAT );

		case HDR_TYPE_FLOAT:
			return ( self.m_Caps.m_MaxHDRType == HDR_TYPE_FLOAT );
			
	}
	return false;

}

bool IMaterialSystemHardwareConfig::NeedsAAClamp() const
{
	return false;
}

bool IMaterialSystemHardwareConfig::NeedsATICentroidHack() const
{
	auto &self = Self( this );
	return self.m_Caps.m_bNeedsATICentroidHack;
}

// This is the max dx support level supported by the card
int IMaterialSystemHardwareConfig::GetMaxDXSupportLevel() const
{
	auto &self = Self( this );
	return self.m_ActualCaps.m_nMaxDXSupportLevel;
}

int	IMaterialSystemHardwareConfig::GetMinDXSupportLevel() const
{
	auto &self = Self( this );
	return ( developer.GetInt() > 0 ) ? 90 : self.m_ActualCaps.m_nMinDXSupportLevel;
}

bool IMaterialSystemHardwareConfig::SpecifiesFogColorInLinearSpace() const
{
	auto &self = Self( this );
	return self.m_Caps.m_bFogColorSpecifiedInLinearSpace;
}

bool IMaterialSystemHardwareConfig::SupportsSRGB() const
{
	auto &self = Self( this );
	return self.m_Caps.m_SupportsSRGB;
}

bool IMaterialSystemHardwareConfig::FakeSRGBWrite() const
{
	auto &self = Self( this );
	return self.m_Caps.m_FakeSRGBWrite;
}

bool IMaterialSystemHardwareConfig::CanDoSRGBReadFromRTs() const
{
	auto &self = Self( this );
	return self.m_Caps.m_CanDoSRGBReadFromRTs;
}

bool IMaterialSystemHardwareConfig::SupportsGLMixedSizeTargets() const
{
	auto &self = Self( this );
	return self.m_Caps.m_bSupportsGLMixedSizeTargets;
}

bool IMaterialSystemHardwareConfig::IsAAEnabled() const
{
	return g_pShaderDeviceBase ? g_pShaderDeviceBase->IsAAEnabled() : false;
//	bool bAntialiasing = ( m_PresentParameters.MultiSampleType != D3DMULTISAMPLE_NONE );
//	return bAntialiasing;
}

int IMaterialSystemHardwareConfig::GetMaxVertexTextureDimension() const
{
	auto &self = Self( this );
	return self.m_Caps.m_nMaxVertexTextureDimension;
}

HDRType_t IMaterialSystemHardwareConfig::GetHDRType() const
{
	auto &self = Self( this );
	// On MacOS / Linux, this value comes down from the engine, which read it from the registry...which doesn't exist, so we're slamming to true here
	g_pHardwareConfigDx8->SetHDREnabled( true );

	bool enabled = self.m_bHDREnabled;
	int dxlev = GetDXSupportLevel();
	int dxsupp = dxlev >= 90;
	HDRType_t caps_hdr = self.m_Caps.m_HDRType;
	HDRType_t result = HDR_TYPE_NONE;
	
	//printf("\nCHardwareConfig::GetHDRType...");
	if (enabled)
	{
		//printf("-> enabled...");
		if (dxsupp)
		{
			//printf("-> supported...");
			result = caps_hdr;
		}
	}
	
	//printf("-> result is %d.\n", result);
	return result;

/*
	if ( m_bHDREnabled && ( GetDXSupportLevel() >= 90 ) )
		return m_Caps.m_HDRType;
	return HDR_TYPE_NONE;
*/
}

float IMaterialSystemHardwareConfig::GetLightMapScaleFactor( void ) const
{
	switch( GetHDRType() )
	{
	case HDR_TYPE_FLOAT:
		return 1.0;
		break;

	case HDR_TYPE_INTEGER:
		return 16.0;

	case HDR_TYPE_NONE:
	default:
		return GammaToLinearFullRange( 2.0 );	// light map scale
	}
}

HDRType_t IMaterialSystemHardwareConfig::GetHardwareHDRType() const
{
	auto &self = Self( this );
	return self.m_Caps.m_HDRType;
}

bool IMaterialSystemHardwareConfig::SupportsStreamOffset() const
{
	auto &self = Self( this );
	return self.m_Caps.m_bSupportsStreamOffset;
}

int IMaterialSystemHardwareConfig::StencilBufferBits() const
{
	return g_pShaderDeviceBase ? g_pShaderDeviceBase->StencilBufferBits() : 0;
}

int IMaterialSystemHardwareConfig::MaxViewports() const
{
	auto &self = Self( this );
	return self.m_Caps.m_nMaxViewports;
}

int CHardwareConfig::GetActualSamplerCount() const
{
	return m_ActualCaps.m_NumSamplers;
}

int CHardwareConfig::GetActualVertexSamplerCount() const
{
	return m_ActualCaps.m_NumVertexSamplers;
}

const char *IHardwareConfigInternal::GetHWSpecificShaderDLLName()	const
{
	auto &self = Self( this );
	return self.m_Caps.m_pShaderDLL && self.m_Caps.m_pShaderDLL[0] ? self.m_Caps.m_pShaderDLL : nullptr;
}

bool IMaterialSystemHardwareConfig::SupportsShadowDepthTextures( void ) const
{
	auto &self = Self( this );
	return self.m_Caps.m_bSupportsShadowDepthTextures;
}

ImageFormat IMaterialSystemHardwareConfig::GetShadowDepthTextureFormat( void ) const
{
	auto &self = Self( this );
	return self.m_Caps.m_ShadowDepthTextureFormat;
}

ImageFormat IMaterialSystemHardwareConfig::GetHighPrecisionShadowDepthTextureFormat( void ) const
{
	auto &self = Self( this );
	return self.m_Caps.m_HighPrecisionShadowDepthTextureFormat;
}

ImageFormat IMaterialSystemHardwareConfig::GetNullTextureFormat( void ) const
{
	auto &self = Self( this );
	return self.m_Caps.m_NullTextureFormat;
}

bool IMaterialSystemHardwareConfig::SupportsCascadedShadowMapping( void ) const
{
	auto &self = Self( this );
    return self.m_Caps.m_bSupportsCascadedShadowMapping && ( GetDXSupportLevel() >= 95 );
}

CSMQualityMode_t IMaterialSystemHardwareConfig::GetCSMQuality( void ) const
{
	auto &self = Self( this );
	return (CSMQualityMode_t)self.m_Caps.m_nCSMQuality;
}

bool IMaterialSystemHardwareConfig::SupportsBilinearPCFSampling() const
{
	auto &self = Self( this );
	return true;

	if ( ( self.m_Caps.m_VendorID == VENDORID_NVIDIA ) || ( self.m_Caps.m_VendorID == VENDORID_INTEL ) )
		return true;
	
	static bool bForceATIFetch4 = CommandLine()->CheckParm( "-forceatifetch4" ) ? true : false;
	if ( bForceATIFetch4 )
		return false;

	// Non-DX10 class ATI cards (pre-X2000) don't support bilinear PCF in hardware.
	if ( ( self.m_Caps.m_VendorID == VENDORID_ATI ) && ( self.m_Caps.m_bDX10Card ) )
		return true;

	return false;
}

// Returns the CSM static combo to select given the current card's capablities and the configured CSM quality level.
CSMShaderMode_t IMaterialSystemHardwareConfig::GetCSMShaderMode( CSMQualityMode_t nQualityLevel ) const
{

	// Special case for ATI DX9-class (pre ATI HD 2xxx) cards that don't support NVidia-style PCF filtering - always set to CSMSHADERMODE_ATIFETCH4.
	if ( !SupportsBilinearPCFSampling() )
		return CSMSHADERMODE_ATIFETCH4;

	int nMode = nQualityLevel - 1;
	if ( nMode < CSMSHADERMODE_LOW_OR_VERY_LOW )
		nMode = CSMSHADERMODE_LOW_OR_VERY_LOW;
	else if ( nMode > CSMSHADERMODE_HIGH )
		nMode = CSMSHADERMODE_HIGH;

	return static_cast< CSMShaderMode_t >( nMode );
}

bool IMaterialSystemHardwareConfig::GetCSMAccurateBlending( void ) const
{
	auto &self = Self( this );
	return self.m_bCSMAccurateBlending;
}

void IMaterialSystemHardwareConfig::SetCSMAccurateBlending( bool bEnable )
{
	auto &self = Self( this );
	self.m_bCSMAccurateBlending = bEnable;
}

bool IMaterialSystemHardwareConfig::SupportsResolveDepth( void ) const
{
	static ConVarRef mat_resolveFullFrameDepth( "mat_resolveFullFrameDepth" );
	static ConVarRef gpu_level( "gpu_level" );

	if ( ( gpu_level.GetInt() >= 2 ) &&
		 ( mat_resolveFullFrameDepth.GetInt() == 1 ) )
	{
		{
			return true;
		}
	}
	else
	{
		return false;
	}
}

bool IMaterialSystemHardwareConfig::HasFullResolutionDepthTexture(void) const
{
	static ConVarRef mat_resolveFullFrameDepth( "mat_resolveFullFrameDepth" );

	if ( SupportsResolveDepth() || ( mat_resolveFullFrameDepth.GetInt() == 2 ) )
	{
		return true;
	}
	else
	{
		return false;
	}
}
