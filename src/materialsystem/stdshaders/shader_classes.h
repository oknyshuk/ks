// SPDX-License-Identifier: MIT
// Copyright (c) 2026 oknyshuk

#pragma once

// The shaders of stdshader_dx9, declared where the closed set of shaders (shader_dispatch.cpp) sees
// them. Statics, parameters and member bodies are in each .cpp (BEGIN_SHADER, shaderlib/cshader.h).
// A member that was a virtual of the shader interface is named M_Impl.

#include "BaseVSShader.h"

struct AftershockVars_t;
struct CloakBlendedPassVars_t;
struct Cloak_DX9_Vars_t;
struct CustomWeaponVars_t;
struct EmissiveScrollBlendedPassVars_t;
struct Eye_Refract_Vars_t;
struct Eyes_DX8_DX9_Vars_t;
struct FleshInteriorBlendedPassVars_t;
struct LightmappedGeneric_DX9_Vars_t;
struct Lightmapped_4WayBlend_DX9_Vars_t;
struct PaintBlobVars_t;
struct ParticleLitGeneric_DX9_Vars_t;
struct PortalRefractVars_t;
struct ProtoIceVars_t;
struct PrototypeVars_t;
struct Refract_DX9_Vars_t;
struct SolidEnergyVars_t;
struct VertexLitGeneric_DX9_Vars_t;
struct VolumeCloudsVars_t;
struct VortWarp_DX9_Vars_t;
struct WeaponDecalVars_t;

// AccumBuff4Sample.cpp
namespace accumbuff4sample
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_FALLBACK_MEMBER
};
}

// accumbuff5sample.cpp
namespace accumbuff5sample
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_FALLBACK_MEMBER
};
}

// aftershock.cpp
namespace Aftershock
{
class CShader : public CBaseShader
{
public:
	SHADER_MEMBERS
	SHADER_FALLBACK_MEMBER
};
}

// aftershock.cpp
namespace Aftershock_dx9
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
	void SetupVarsAftershock( AftershockVars_t &info );
};
}

// bik_dx90.cpp
namespace Bik
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
};
}

// black.cpp
namespace Black
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
};
}

// Bloom.cpp
namespace Bloom
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_FALLBACK_MEMBER
};
}

// BlurFilterX.cpp
namespace BlurFilterX
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
};
}

// BlurFilterY.cpp
namespace BlurFilterY
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
};
}

// BufferClearObeyStencil_dx9.cpp
namespace BufferClearObeyStencil
{
class CShader : public CBaseShader
{
public:
	SHADER_MEMBERS
	SHADER_FALLBACK_MEMBER
};
}

// BufferClearObeyStencil_dx9.cpp
namespace BufferClearObeyStencil_DX9
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
};
}

// cable_dx9.cpp
namespace Cable
{
class CShader : public CBaseShader
{
public:
	SHADER_MEMBERS
	SHADER_FALLBACK_MEMBER
};
}

// cable_dx9.cpp
namespace Cable_DX9
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_FALLBACK_MEMBER
};
}

// character.cpp
namespace Character
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
};
}

// character_ssao.cpp
namespace CharacterSSAO
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
	void DrawCharacterSSAO( IMaterialVar **params, IShaderShadow* pShaderShadow, IShaderDynamicAPI* pShaderAPI, int vertexCompression );
};
}

// cloak.cpp
namespace Cloak
{
class CShader : public CBaseShader
{
public:
	SHADER_MEMBERS
	SHADER_FALLBACK_MEMBER
};
}

// cloak.cpp
namespace Cloak_DX90
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
	void SetupVars( Cloak_DX9_Vars_t& info );
	bool NeedsPowerOfTwoFrameBufferTexture_Impl( IMaterialVar **params, bool bCheckSpecificToThisFrame ) const;
	bool IsTranslucent_Impl( IMaterialVar **params ) const;
};
}

// colorcorrection.cpp
namespace ColorCorrection
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
};
}

// colorout.cpp
namespace ColorOut
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
};
}

// customcharacter.cpp
namespace CustomCharacter
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
};
}

// customclothing.cpp
namespace CustomClothing
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
	void DrawCustomClothing( IMaterialVar **params, IShaderShadow* pShaderShadow, IShaderDynamicAPI* pShaderAPI, int vertexCompression );
	void ExecuteFastPath_Impl( int *dynVSIdx, int *dynPSIdx, IMaterialVar** params, IShaderDynamicAPI * pShaderAPI, VertexCompressionType_t vertexCompression, CBasePerMaterialContextData **pContextDataPtr, BOOL bCSMEnabled );
	bool IsTranslucent_Impl( IMaterialVar **params ) const;
};
}

// customweapon_dx9.cpp
namespace CustomWeapon
{
class CShader : public CBaseShader
{
public:
	SHADER_MEMBERS
	SHADER_FALLBACK_MEMBER
};
}

// customweapon_dx9.cpp
namespace CustomWeapon_dx9
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
	void SetupVarsCustomWeapon( CustomWeaponVars_t &info );
};
}

// debugdepth.cpp
namespace DebugDepth
{
class CShader : public CBaseShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
};
}

// DebugDrawEnvmapMask.cpp
namespace DebugDrawEnvmapMask
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
};
}

// debugluxel.cpp
namespace DebugLuxels
{
class CShader : public CBaseShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
};
}

// debugmrttexture.cpp
namespace DebugMRTTexture
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
};
}

// debugnormalmap.cpp
namespace DebugNormalMap
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
};
}

// debugtangentspace.cpp
namespace DebugTangentSpace
{
class CShader : public CBaseShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
};
}

// DebugTextureView.cpp
namespace DebugTextureView
{
class CShader : public CBaseShader
{
public:
	SHADER_MEMBERS
	SHADER_FALLBACK_MEMBER
};
}

// DebugTextureView.cpp
namespace DebugTextureView_dx9
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_FALLBACK_MEMBER
};
}

// DecalModulate_dx9.cpp
namespace DecalModulate
{
class CShader : public CBaseShader
{
public:
	SHADER_MEMBERS
	SHADER_FALLBACK_MEMBER
};
}

// DecalModulate_dx9.cpp
namespace DecalModulate_dx9
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
};
}

// DepthOfField_dx9.cpp
namespace DepthOfField
{
class CShader : public CBaseShader
{
public:
	SHADER_MEMBERS
	SHADER_FALLBACK_MEMBER
};
}

// DepthOfField_dx9.cpp
namespace DepthOfField_dx9
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
};
}

// depthwrite.cpp
namespace DepthWrite
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
	void ExecuteFastPath_Impl( int *dynVSIdx, int *dynPSIdx, IMaterialVar** params, IShaderDynamicAPI * pShaderAPI, VertexCompressionType_t vertexCompression, CBasePerMaterialContextData **pContextDataPtr, BOOL bCSMEnabled );
};
}

// Downsample.cpp
namespace Downsample
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_FALLBACK_MEMBER
};
}

// downsample_nohdr.cpp
namespace Downsample_nohdr
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
};
}

// embroider.cpp
namespace Embroider
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
};
}

// Engine_Post_dx9.cpp
namespace Engine_Post
{
class CShader : public CBaseShader
{
public:
	SHADER_MEMBERS
	SHADER_FALLBACK_MEMBER
};
}

// Engine_Post_dx9.cpp
namespace Engine_Post_dx9
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
};
}

// eyeglint_dx9.cpp
namespace EyeGlint
{
class CShader : public CBaseShader
{
public:
	SHADER_MEMBERS
	SHADER_FALLBACK_MEMBER
};
}

// eyeglint_dx9.cpp
namespace EyeGlint_dx9
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_FALLBACK_MEMBER
};
}

// eye_refract.cpp
namespace EyeRefract
{
class CShader : public CBaseShader
{
public:
	SHADER_MEMBERS
	SHADER_FALLBACK_MEMBER
};
}

// eye_refract.cpp
namespace EyeRefract_dx9
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
	void SetupVarsEyeRefract( Eye_Refract_Vars_t &info );
	void SetupVarsCloakBlendedPass( CloakBlendedPassVars_t &info );
	bool NeedsPowerOfTwoFrameBufferTexture_Impl( IMaterialVar **params, bool bCheckSpecificToThisFrame ) const;
	bool IsTranslucent_Impl( IMaterialVar **params ) const;
	void SetupVarsEmissiveScrollBlendedPass( EmissiveScrollBlendedPassVars_t &info );
};
}

// eyes_dx9.cpp
namespace eyes
{
class CShader : public CBaseShader
{
public:
	SHADER_MEMBERS
	SHADER_FALLBACK_MEMBER
};
}

// eyes_dx9.cpp
namespace Eyes_dx9
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
	void SetupVars( Eyes_DX8_DX9_Vars_t &info );
};
}

// fillrate.cpp
namespace Fillrate
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
};
}

// filmdust.cpp
namespace FilmDust
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
};
}

// filmgrain.cpp
namespace FilmGrain
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
};
}

// floatcombine.cpp
namespace floatcombine
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_FALLBACK_MEMBER
};
}

// floatcombine_autoexpose.cpp
namespace floatcombine_autoexpose
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_FALLBACK_MEMBER
};
}

// floattoscreen.cpp
namespace floattoscreen
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_FALLBACK_MEMBER
};
}

// floattoscreen_vanilla.cpp
namespace floattoscreen_vanilla
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_FALLBACK_MEMBER
};
}

// gamecontrols.cpp
namespace GAMECONTROLS
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
};
}

// cs_grass.cpp
namespace Grass
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
	void SetCSGrassCommonShadowState( unsigned int shaderFlags, IMaterialVar **params );
	void SetCSGrassCommonDynamicState( unsigned int shaderFlags );
};
}

// HDRCombineTo16Bit.cpp
namespace HDRCombineTo16Bit
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_FALLBACK_MEMBER
};
}

// HDRSelectRange.cpp
namespace HDRSelectRange
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_FALLBACK_MEMBER
};
}

// hsl_filmgrain_pass1.cpp
namespace hsl_filmgrain_pass1
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_FALLBACK_MEMBER
};
}

// hsl_filmgrain_pass2.cpp
namespace hsl_filmgrain_pass2
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_FALLBACK_MEMBER
};
}

// hsv.cpp
namespace HSV
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
};
}

// introscreenspaceeffect.cpp
namespace IntroScreenSpaceEffect
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
};
}

// lightmapped_4wayblend.cpp
namespace Lightmapped_4WayBlend
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
	void SetupVars( Lightmapped_4WayBlend_DX9_Vars_t& info );
	void ExecuteFastPath_Impl( int *dynVSIdx, int *dynPSIdx, IMaterialVar** params, IShaderDynamicAPI * pShaderAPI, VertexCompressionType_t vertexCompression, CBasePerMaterialContextData **pContextDataPtr, BOOL bCSMEnabled );
};
}

// lightmappedgeneric_dx9.cpp
namespace LightmappedGeneric
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
	void SetupVars( LightmappedGeneric_DX9_Vars_t& info );
	void ExecuteFastPath_Impl( int *dynVSIdx, int *dynPSIdx, IMaterialVar** params, IShaderDynamicAPI * pShaderAPI, VertexCompressionType_t vertexCompression, CBasePerMaterialContextData **pContextDataPtr, BOOL bCSMEnabled );
};
}

// lightmappedreflective.cpp
namespace LightmappedReflective
{
class CShader : public CBaseShader
{
public:
	SHADER_MEMBERS
	SHADER_FALLBACK_MEMBER
};
}

// lightmappedreflective.cpp
namespace LightmappedReflective_DX90
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
	void DrawReflectionRefraction( IMaterialVar **params, IShaderShadow *pShaderShadow, IShaderDynamicAPI *pShaderAPI, bool bReflection, bool bRefraction );
};
}

// modulate_dx9.cpp
namespace Modulate
{
class CShader : public CBaseShader
{
public:
	SHADER_MEMBERS
	SHADER_FALLBACK_MEMBER
};
}

// modulate_dx9.cpp
namespace Modulate_DX9
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
	void SetupVarsCloakBlendedPass( CloakBlendedPassVars_t &info );
	bool NeedsPowerOfTwoFrameBufferTexture_Impl( IMaterialVar **params, bool bCheckSpecificToThisFrame ) const;
	bool IsTranslucent_Impl( IMaterialVar **params ) const;
};
}

// MonitorScreen_dx9.cpp
namespace MonitorScreen
{
class CShader : public CBaseShader
{
public:
	SHADER_MEMBERS
	SHADER_FALLBACK_MEMBER
};
}

// MonitorScreen_dx9.cpp
namespace MonitorScreen_DX9
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
};
}

// motion_blur_dx9.cpp
namespace MotionBlur
{
class CShader : public CBaseShader
{
public:
	SHADER_MEMBERS
	SHADER_FALLBACK_MEMBER
};
}

// motion_blur_dx9.cpp
namespace MotionBlur_dx9
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
};
}

// object_motion_blur_dx9.cpp
namespace ObjectMotionBlur
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_FALLBACK_MEMBER
};
}

// occlusion_dx9.cpp
namespace Occlusion
{
class CShader : public CBaseShader
{
public:
	SHADER_MEMBERS
	SHADER_FALLBACK_MEMBER
};
}

// occlusion_dx9.cpp
namespace Occlusion_DX9
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
};
}

// paintblob_dx9.cpp
namespace paintblob
{
class CShader : public CBaseShader
{
public:
	SHADER_MEMBERS
	SHADER_FALLBACK_MEMBER
};
}

// paintblob_dx9.cpp
namespace paintblob_dx9
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
	void SetupVarsIceSurface( PaintBlobVars_t &info );
};
}

// particlelitgeneric_dx9.cpp
namespace ParticleLitGeneric_DX9
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
	void SetupVars( ParticleLitGeneric_DX9_Vars_t& info );
};
}

// particlesphere_dx9.cpp
namespace ParticleSphere
{
class CShader : public CBaseShader
{
public:
	SHADER_MEMBERS
	SHADER_FALLBACK_MEMBER
};
}

// particlesphere_dx9.cpp
namespace ParticleSphere_DX9
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
};
}

// portal.cpp
namespace Portal
{
class CShader : public CBaseShader
{
public:
	SHADER_MEMBERS
	SHADER_FALLBACK_MEMBER
};
}

// portal.cpp
namespace Portal_DX90
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
};
}

// portal_refract.cpp
namespace PortalRefract
{
class CShader : public CBaseShader
{
public:
	SHADER_MEMBERS
	SHADER_FALLBACK_MEMBER
};
}

// portal_refract.cpp
namespace PortalRefract_dx9
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
	void SetupVarsPortalRefract( PortalRefractVars_t &info );
	bool NeedsPowerOfTwoFrameBufferTexture_Impl( IMaterialVar **params, bool bCheckSpecificToThisFrame ) const;
};
}

// portalstaticoverlay.cpp
namespace PortalStaticOverlay
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
};
}

// proto_ice.cpp
namespace ProtoIce
{
class CShader : public CBaseShader
{
public:
	SHADER_MEMBERS
	SHADER_FALLBACK_MEMBER
};
}

// proto_ice.cpp
namespace ProtoIce_dx9
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
	void SetupVarsProtoIce( ProtoIceVars_t &info );
};
}

// prototype.cpp
namespace Prototype
{
class CShader : public CBaseShader
{
public:
	SHADER_MEMBERS
	SHADER_FALLBACK_MEMBER
};
}

// prototype.cpp
namespace Prototype_dx9
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
	void SetupVarsPrototype( PrototypeVars_t &info );
};
}

// refract.cpp
namespace Refract
{
class CShader : public CBaseShader
{
public:
	SHADER_MEMBERS
	SHADER_FALLBACK_MEMBER
};
}

// refract.cpp
namespace Refract_DX90
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
	void SetupVars( Refract_DX9_Vars_t& info );
};
}

// sample4x4.cpp
namespace Sample4x4
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_FALLBACK_MEMBER
};
}

// sample4x4_blend.cpp
namespace Sample4x4_Blend
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_FALLBACK_MEMBER
};
}

// screenspace_general.cpp
namespace screenspace_general
{
class CShader : public CBaseShader
{
public:
	SHADER_MEMBERS
	SHADER_FALLBACK_MEMBER
};
}

// screenspace_general.cpp
namespace screenspace_general_dx9
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
};
}

// shadow.cpp
namespace Shadow
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
};
}

// shadowbuild_dx9.cpp
namespace ShadowBuild
{
class CShader : public CBaseShader
{
public:
	SHADER_MEMBERS
	SHADER_FALLBACK_MEMBER
};
}

// shadowbuild_dx9.cpp
namespace ShadowBuild_DX9
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
};
}

// shadowmodel_dx9.cpp
namespace ShadowModel
{
class CShader : public CBaseShader
{
public:
	SHADER_MEMBERS
	SHADER_FALLBACK_MEMBER
};
}

// shadowmodel_dx9.cpp
namespace ShadowModel_DX9
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
};
}

// shatteredglass.cpp
namespace ShatteredGlass
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
};
}

// showz.cpp
namespace showz
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
};
}

// sky_hdr_dx9.cpp
namespace Sky
{
class CShader : public CBaseShader
{
public:
	SHADER_MEMBERS
	SHADER_FALLBACK_MEMBER
};
}

// sky_hdr_dx9.cpp
namespace Sky_HDR_DX9
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
};
}

// solidenergy_dx9.cpp
namespace SolidEnergy
{
class CShader : public CBaseShader
{
public:
	SHADER_MEMBERS
	SHADER_FALLBACK_MEMBER
};
}

// solidenergy_dx9.cpp
namespace SolidEnergy_dx9
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
	void SetupVarsSolidEnergy( SolidEnergyVars_t &info );
};
}

// splinerope.cpp
namespace SplineRope
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
	void ExecuteFastPath_Impl( int *dynVSIdx, int *dynPSIdx, IMaterialVar** params, IShaderDynamicAPI * pShaderAPI, VertexCompressionType_t vertexCompression, CBasePerMaterialContextData **pContextDataPtr,BOOL bCSMEnabled );
};
}

// sprite_dx9.cpp
namespace Sprite
{
class CShader : public CBaseShader
{
public:
	SHADER_MEMBERS
	SHADER_FALLBACK_MEMBER
};
}

// sprite_dx9.cpp
namespace Sprite_DX9
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
	void SetSpriteCommonShadowState( unsigned int shaderFlags, IMaterialVar **params );
	void SetSpriteCommonDynamicState( unsigned int shaderFlags );
};
}

// spritecard.cpp
namespace Spritecard
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
};
}

// teeth.cpp
namespace Teeth
{
class CShader : public CBaseShader
{
public:
	SHADER_MEMBERS
	SHADER_FALLBACK_MEMBER
};
}

// teeth.cpp
namespace Teeth_DX9
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
	void DrawUsingVertexShader( IMaterialVar** params, IShaderDynamicAPI *pShaderAPI, IShaderShadow* pShaderShadow, VertexCompressionType_t vertexCompression );
	void DrawFlashlight( IMaterialVar** params, IShaderDynamicAPI *pShaderAPI, IShaderShadow* pShaderShadow, VertexCompressionType_t vertexCompression );
};
}

// TreeLeaf.cpp
namespace TreeLeaf
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
};
}

// unlitgeneric_dx9.cpp
namespace UnlitGeneric
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
	void SetupVars( VertexLitGeneric_DX9_Vars_t& info );
	void ExecuteFastPath_Impl( int *dynVSIdx, int *dynPSIdx, IMaterialVar** params, IShaderDynamicAPI * pShaderAPI, VertexCompressionType_t vertexCompression, CBasePerMaterialContextData **pContextDataPtr, BOOL bCSMEnabled );
};
}

// unlittwotexture_dx9.cpp
namespace UnlitTwoTexture
{
class CShader : public CBaseShader
{
public:
	SHADER_MEMBERS
	SHADER_FALLBACK_MEMBER
};
}

// unlittwotexture_dx9.cpp
namespace UnlitTwoTexture_DX9
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
	void SetupVarsCloakBlendedPass( CloakBlendedPassVars_t &info );
	bool NeedsPowerOfTwoFrameBufferTexture_Impl( IMaterialVar **params, bool bCheckSpecificToThisFrame ) const;
	bool IsTranslucent_Impl( IMaterialVar **params ) const;
};
}

// unlitworld_screensample.cpp
namespace UnLitWorld_ScreenSample
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
	void DrawUnLitWorld_ScreenSample( IMaterialVar **params, IShaderShadow* pShaderShadow, IShaderDynamicAPI* pShaderAPI, int vertexCompression );
	bool IsTranslucent_Impl( IMaterialVar **params ) const;
};
}

// vertexlitgeneric_dx9.cpp
namespace VertexLitGeneric
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
	void SetupVars( VertexLitGeneric_DX9_Vars_t& info );
	void SetupVarsCloakBlendedPass( CloakBlendedPassVars_t &info );
	bool NeedsPowerOfTwoFrameBufferTexture_Impl( IMaterialVar **params, bool bCheckSpecificToThisFrame ) const;
	bool IsTranslucent_Impl( IMaterialVar **params ) const;
	void SetupVarsEmissiveScrollBlendedPass( EmissiveScrollBlendedPassVars_t &info );
	void SetupVarsFleshInteriorBlendedPass( FleshInteriorBlendedPassVars_t &info );
	void ExecuteFastPath_Impl( int *dynVSIdx, int *dynPSIdx, IMaterialVar** params, IShaderDynamicAPI * pShaderAPI, VertexCompressionType_t vertexCompression, CBasePerMaterialContextData **pContextDataPtr, BOOL bCSMEnabled );
};
}

// volume_clouds.cpp
namespace VolumeClouds
{
class CShader : public CBaseShader
{
public:
	SHADER_MEMBERS
	SHADER_FALLBACK_MEMBER
};
}

// volume_clouds.cpp
namespace VolumeClouds_dx9
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
	void SetupVarsVolumeClouds( VolumeCloudsVars_t &info );
};
}

// vortwarp_dx9.cpp
namespace VortWarp
{
class CShader : public CBaseShader
{
public:
	SHADER_MEMBERS
	SHADER_FALLBACK_MEMBER
};
}

// vortwarp_dx9.cpp
namespace VortWarp_DX9
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
	void SetupVars( VortWarp_DX9_Vars_t& info );
};
}

// water.cpp
namespace Water
{
class CShader : public CBaseShader
{
public:
	SHADER_MEMBERS
	SHADER_FALLBACK_MEMBER
};
}

// water.cpp
namespace Water_DX90
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
	void GetVecParam( int constantVar, float *val );
	void DrawReflectionRefraction( IMaterialVar **params, IShaderShadow* pShaderShadow, IShaderDynamicAPI* pShaderAPI, bool bReflection, bool bRefraction );
	void DrawCheapWater( IMaterialVar **params, IShaderShadow* pShaderShadow, IShaderDynamicAPI* pShaderAPI, bool bBlend, bool bRefraction );
};
}

// water.cpp
namespace Water_DX90::Water_DX9_HDR
{
class CShader : public Water_DX90::CShader
{
public:
	INHERITED_SHADER_MEMBERS
	SHADER_FALLBACK_MEMBER
};
}

// weapondecal_dx9.cpp
namespace WeaponDecal
{
class CShader : public CBaseShader
{
public:
	SHADER_MEMBERS
	SHADER_FALLBACK_MEMBER
};
}

// weapondecal_dx9.cpp
namespace WeaponDecal_dx9
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
	void SetupVarsWeaponDecal( WeaponDecalVars_t &info );
};
}

// windowimposter_dx90.cpp
namespace WindowImposter
{
class CShader : public CBaseShader
{
public:
	SHADER_MEMBERS
	SHADER_FALLBACK_MEMBER
};
}

// windowimposter_dx90.cpp
namespace WindowImposter_DX90
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
};
}

// wireframe_dx9.cpp
namespace Wireframe
{
class CShader : public CBaseShader
{
public:
	SHADER_MEMBERS
	SHADER_FALLBACK_MEMBER
};
}

// wireframe_dx9.cpp
namespace Wireframe_DX9
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
};
}

// worldimposter.cpp
namespace worldimposter
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
};
}

// worldtwotextureblend.cpp
namespace WorldTwoTextureBlend
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
	void DrawPass( IMaterialVar** params, IShaderDynamicAPI *pShaderAPI, IShaderShadow* pShaderShadow, bool hasFlashlight, VertexCompressionType_t vertexCompression );
};
}

// worldvertextransition.cpp
namespace WorldVertexTransition
{
class CShader : public CBaseShader
{
public:
	SHADER_MEMBERS
	SHADER_FALLBACK_MEMBER
};
}

// worldvertextransition.cpp
namespace WorldVertexTransition_DX9
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
	void SetupVars( LightmappedGeneric_DX9_Vars_t& info );
};
}

// writestencil_dx9.cpp
namespace WriteStencil
{
class CShader : public CBaseShader
{
public:
	SHADER_MEMBERS
	SHADER_FALLBACK_MEMBER
};
}

// writestencil_dx9.cpp
namespace WriteStencil_DX9
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
};
}

// writez_dx9.cpp
namespace WriteZ
{
class CShader : public CBaseShader
{
public:
	SHADER_MEMBERS
	SHADER_FALLBACK_MEMBER
};
}

// writez_dx9.cpp
namespace WriteZ_DX9
{
class CShader : public CBaseVSShader
{
public:
	SHADER_MEMBERS
	SHADER_INIT_PARAMS_MEMBER
	SHADER_FALLBACK_MEMBER
	void ExecuteFastPath_Impl( int *dynVSIdx, int *dynPSIdx, IMaterialVar** params, IShaderDynamicAPI * pShaderAPI, VertexCompressionType_t vertexCompression, CBasePerMaterialContextData **pContextDataPtr, BOOL bCSMEnabled );
};
}
