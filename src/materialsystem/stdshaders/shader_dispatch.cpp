// SPDX-License-Identifier: MIT
// Copyright (c) 2026 oknyshuk

// The closed set of shaders (every shader class of shader_classes.h) and IShader's methods over it.
// The shaders are registered from here: one instance of each, with its kind.

#include "shader_classes.h"
#include "shader_context_kinds.h"
#include "shaderlib/ShaderDLL.h"
import std;
import ks.tier1.closed_set;

namespace
{
inline constexpr std::meta::info kShaders[] = {
	^^accumbuff4sample::CShader,
	^^accumbuff5sample::CShader,
	^^Aftershock::CShader,
	^^Aftershock_dx9::CShader,
	^^Bik::CShader,
	^^Black::CShader,
	^^Bloom::CShader,
	^^BlurFilterX::CShader,
	^^BlurFilterY::CShader,
	^^BufferClearObeyStencil::CShader,
	^^BufferClearObeyStencil_DX9::CShader,
	^^Cable::CShader,
	^^Cable_DX9::CShader,
	^^Character::CShader,
	^^CharacterSSAO::CShader,
	^^Cloak::CShader,
	^^Cloak_DX90::CShader,
	^^ColorCorrection::CShader,
	^^ColorOut::CShader,
	^^CustomCharacter::CShader,
	^^CustomClothing::CShader,
	^^CustomWeapon::CShader,
	^^CustomWeapon_dx9::CShader,
	^^DebugDepth::CShader,
	^^DebugDrawEnvmapMask::CShader,
	^^DebugLuxels::CShader,
	^^DebugMRTTexture::CShader,
	^^DebugNormalMap::CShader,
	^^DebugTangentSpace::CShader,
	^^DebugTextureView::CShader,
	^^DebugTextureView_dx9::CShader,
	^^DecalModulate::CShader,
	^^DecalModulate_dx9::CShader,
	^^DepthOfField::CShader,
	^^DepthOfField_dx9::CShader,
	^^DepthWrite::CShader,
	^^Downsample::CShader,
	^^Downsample_nohdr::CShader,
	^^Embroider::CShader,
	^^Engine_Post::CShader,
	^^Engine_Post_dx9::CShader,
	^^EyeGlint::CShader,
	^^EyeGlint_dx9::CShader,
	^^EyeRefract::CShader,
	^^EyeRefract_dx9::CShader,
	^^eyes::CShader,
	^^Eyes_dx9::CShader,
	^^Fillrate::CShader,
	^^FilmDust::CShader,
	^^FilmGrain::CShader,
	^^floatcombine::CShader,
	^^floatcombine_autoexpose::CShader,
	^^floattoscreen::CShader,
	^^floattoscreen_vanilla::CShader,
	^^GAMECONTROLS::CShader,
	^^Grass::CShader,
	^^HDRCombineTo16Bit::CShader,
	^^HDRSelectRange::CShader,
	^^hsl_filmgrain_pass1::CShader,
	^^hsl_filmgrain_pass2::CShader,
	^^HSV::CShader,
	^^IntroScreenSpaceEffect::CShader,
	^^Lightmapped_4WayBlend::CShader,
	^^LightmappedGeneric::CShader,
	^^LightmappedReflective::CShader,
	^^LightmappedReflective_DX90::CShader,
	^^Modulate::CShader,
	^^Modulate_DX9::CShader,
	^^MonitorScreen::CShader,
	^^MonitorScreen_DX9::CShader,
	^^MotionBlur::CShader,
	^^MotionBlur_dx9::CShader,
	^^ObjectMotionBlur::CShader,
	^^Occlusion::CShader,
	^^Occlusion_DX9::CShader,
	^^paintblob::CShader,
	^^paintblob_dx9::CShader,
	^^ParticleLitGeneric_DX9::CShader,
	^^ParticleSphere::CShader,
	^^ParticleSphere_DX9::CShader,
	^^Portal::CShader,
	^^Portal_DX90::CShader,
	^^PortalRefract::CShader,
	^^PortalRefract_dx9::CShader,
	^^PortalStaticOverlay::CShader,
	^^ProtoIce::CShader,
	^^ProtoIce_dx9::CShader,
	^^Prototype::CShader,
	^^Prototype_dx9::CShader,
	^^Refract::CShader,
	^^Refract_DX90::CShader,
	^^Sample4x4::CShader,
	^^Sample4x4_Blend::CShader,
	^^screenspace_general::CShader,
	^^screenspace_general_dx9::CShader,
	^^Shadow::CShader,
	^^ShadowBuild::CShader,
	^^ShadowBuild_DX9::CShader,
	^^ShadowModel::CShader,
	^^ShadowModel_DX9::CShader,
	^^ShatteredGlass::CShader,
	^^showz::CShader,
	^^Sky::CShader,
	^^Sky_HDR_DX9::CShader,
	^^SolidEnergy::CShader,
	^^SolidEnergy_dx9::CShader,
	^^SplineRope::CShader,
	^^Sprite::CShader,
	^^Sprite_DX9::CShader,
	^^Spritecard::CShader,
	^^Teeth::CShader,
	^^Teeth_DX9::CShader,
	^^TreeLeaf::CShader,
	^^UnlitGeneric::CShader,
	^^UnlitTwoTexture::CShader,
	^^UnlitTwoTexture_DX9::CShader,
	^^UnLitWorld_ScreenSample::CShader,
	^^VertexLitGeneric::CShader,
	^^VolumeClouds::CShader,
	^^VolumeClouds_dx9::CShader,
	^^VortWarp::CShader,
	^^VortWarp_DX9::CShader,
	^^Water::CShader,
	^^Water_DX90::CShader,
	^^Water_DX90::Water_DX9_HDR::CShader,
	^^WeaponDecal::CShader,
	^^WeaponDecal_dx9::CShader,
	^^WindowImposter::CShader,
	^^WindowImposter_DX90::CShader,
	^^Wireframe::CShader,
	^^Wireframe_DX9::CShader,
	^^worldimposter::CShader,
	^^WorldTwoTextureBlend::CShader,
	^^WorldVertexTransition::CShader,
	^^WorldVertexTransition_DX9::CShader,
	^^WriteStencil::CShader,
	^^WriteStencil_DX9::CShader,
	^^WriteZ::CShader,
	^^WriteZ_DX9::CShader,
};

using ShaderKinds = ks::closed_set< ^^IShader, kShaders >;

template < class T >
constinit T s_Shader{};

const bool s_bShadersRegistered = []
{
	template for ( constexpr std::size_t i : std::views::iota( std::size_t{ 0 }, std::size( kShaders ) ) )
	{
		using T = typename[:kShaders[i]:];
		s_Shader< T >.m_Kind = ShaderKinds::kind_of< T >;
		GetShaderDLL()->InsertShader( &s_Shader< T > );
	}
	return true;
}();

CBaseShader *Base( IShader *p ) { return static_cast< CBaseShader * >( p ); }
}

char const* IShader::GetName() const
{
	return ShaderKinds::dispatch< ^^CBaseShader::GetName_Impl >( this, m_Kind );
}

char const* IShader::GetFallbackShader( IMaterialVar** params ) const
{
	return ShaderKinds::dispatch< ^^CBaseShader::GetFallbackShader_Impl >( this, m_Kind, params );
}

int IShader::GetParamCount() const
{
	return ShaderKinds::dispatch< ^^CBaseShader::GetParamCount_Impl >( this, m_Kind );
}

const ShaderParamInfo_t& IShader::GetParamInfo( int paramIndex ) const
{
	return ShaderKinds::dispatch< ^^CBaseShader::GetParamInfo_Impl >( this, m_Kind, paramIndex );
}

void IShader::InitShaderParams( IMaterialVar** ppParams, const char *pMaterialName )
{
	Base( this )->BeginInitShaderParams( ppParams );
	ShaderKinds::dispatch< ^^CBaseShader::OnInitShaderParams_Impl >( this, m_Kind, ppParams, pMaterialName );
	Base( this )->EndInitShaderParams();
}

void IShader::InitShaderInstance( IMaterialVar** ppParams, IShaderSystem *pShaderInit, const char *pMaterialName, const char *pTextureGroupName )
{
	Base( this )->BeginInitShaderInstance( ppParams, pShaderInit, pTextureGroupName );
	ShaderKinds::dispatch< ^^CBaseShader::OnInitShaderInstance_Impl >( this, m_Kind, ppParams, pShaderInit, pMaterialName );
	Base( this )->EndInitShaderInstance();
}

void IShader::DrawElements( IMaterialVar **params, int nModulationFlags, IShaderShadow* pShaderShadow, IShaderDynamicAPI* pShaderAPI,
	VertexCompressionType_t vertexCompression, CBasePerMaterialContextData **pContextDataPtr, CBasePerInstanceContextData** pInstanceDataPtr )
{
	Base( this )->BeginDrawElements( params, nModulationFlags, pShaderShadow, pShaderAPI, pInstanceDataPtr );
	ShaderKinds::dispatch< ^^CBaseShader::OnDrawElements_Impl >( this, m_Kind, params, pShaderShadow, pShaderAPI, vertexCompression, pContextDataPtr );
	Base( this )->EndDrawElements();
}

void IShader::ExecuteFastPath( int *vsDynIndex, int *psDynIndex, IMaterialVar** params, IShaderDynamicAPI *pShaderAPI,
	VertexCompressionType_t vertexCompression, CBasePerMaterialContextData **pContextDataPtr, BOOL bCSMEnabled )
{
	ShaderKinds::dispatch< ^^CBaseShader::ExecuteFastPath_Impl >( this, m_Kind, vsDynIndex, psDynIndex, params, pShaderAPI, vertexCompression, pContextDataPtr, bCSMEnabled );
}

int IShader::ComputeModulationFlags( IMaterialVar** params, IShaderDynamicAPI* pShaderAPI )
{
	return ShaderKinds::dispatch< ^^CBaseShader::ComputeModulationFlags_Impl >( this, m_Kind, params, pShaderAPI );
}

bool IShader::NeedsPowerOfTwoFrameBufferTexture( IMaterialVar **params, bool bCheckSpecificToThisFrame ) const
{
	return ShaderKinds::dispatch< ^^CBaseShader::NeedsPowerOfTwoFrameBufferTexture_Impl >( this, m_Kind, params, bCheckSpecificToThisFrame );
}

bool IShader::NeedsFullFrameBufferTexture( IMaterialVar **params, bool bCheckSpecificToThisFrame ) const
{
	return ShaderKinds::dispatch< ^^CBaseShader::NeedsFullFrameBufferTexture_Impl >( this, m_Kind, params, bCheckSpecificToThisFrame );
}

bool IShader::IsTranslucent( IMaterialVar **params ) const
{
	return ShaderKinds::dispatch< ^^CBaseShader::IsTranslucent_Impl >( this, m_Kind, params );
}

int IShader::GetFlags() const
{
	return ShaderKinds::dispatch< ^^CBaseShader::GetFlags_Impl >( this, m_Kind );
}

void IShader::SetPPParams( IMaterialVar **params )
{
	ShaderKinds::dispatch< ^^CBaseShader::SetPPParams_Impl >( this, m_Kind, params );
}

void IShader::SetModulationFlags( int modulationFlags )
{
	ShaderKinds::dispatch< ^^CBaseShader::SetModulationFlags_Impl >( this, m_Kind, modulationFlags );
}

void DestroyShaderContextData( CBasePerMaterialContextData *pContextData )
{
	ShaderContextKinds::visit( pContextData->m_Kind, [&]< class T >() { delete static_cast< T * >( pContextData ); } );
}
