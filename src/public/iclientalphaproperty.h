#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

import std;
import ks.core.types;
import ks.platform;
#include "iclientunknown.h"
#include "const.h"

enum ClientAlphaDistanceFadeMode_t
{
	CLIENT_ALPHA_DISTANCE_FADE_USE_CENTER = 0,
	CLIENT_ALPHA_DISTANCE_FADE_USE_NEAREST_BBOX,

	CLIENT_ALPHA_DISTANCE_FADE_MODE_COUNT,
};



inline constexpr auto CLIENT_ALPHA_DISTANCE_FADE_MODE_BIT_COUNT = 1;

typedef unsigned short ClientShadowHandle_t;

//-----------------------------------------------------------------------------
// The translucency state of one client renderable (an entity, a static prop, a detail model).
// Allocated and freed by Create/Destroy; defined by the engine, used by the engine and the client.
// NOTE: Be careful if you add data to this class: it is meant to stay within 32 bytes.
//-----------------------------------------------------------------------------
class CClientAlphaProperty
{
public:
	CClientAlphaProperty();

	// Class factory
	static CClientAlphaProperty *Create( IClientUnknown *pUnk );
	static void Destroy( CClientAlphaProperty *pAlphaProperty );

	// Gets at the containing class...
	IClientUnknown *GetIClientUnknown() { return m_pOuter; }

	// Sets a constant alpha modulation value
	void SetAlphaModulation( uint8 a ) { m_nAlpha = a; }

	// Sets an FX function
	// NOTE: kRenderFxFadeSlow, kRenderFxFadeFast, kRenderFxSolidSlow, kRenderFxSolidFast all need a start time only.
	// kRenderFxFadeIn/kRenderFxFadeOut needs start time + duration
	// All other render fx require no parameters
	void SetRenderFX( RenderFx_t nRenderFx, RenderMode_t nRenderMode, float flStartTime = std::numeric_limits<float>::max(), float flDuration = 0.0f );

	// Sets fade parameters
	void SetFade( float flGlobalFadeScale, float flDistFadeStart, float flDistFadeEnd );

	// Sets desync offset, used to make sine waves not match
	void SetDesyncOffset( int nOffset ) { m_nDesyncOffset = nOffset; }

	// Allows the owner to override alpha.
	// IClientRenderable::OverrideAlphaModulation is called to let the owner return a different alpha modulation
	void EnableAlphaModulationOverride( bool bEnable ) { m_bAlphaOverride = bEnable; }

	// Allows the owner to override projected shadow alpha (IClientRenderable::OverrideShadowAlphaModulation)
	void EnableShadowAlphaModulationOverride( bool bEnable ) { m_bShadowAlphaOverride = bEnable; }

	// Sets the distance fade mode
	void SetDistanceFadeMode( ClientAlphaDistanceFadeMode_t nFadeMode )
	{
		static_assert( CLIENT_ALPHA_DISTANCE_FADE_MODE_COUNT <= ( 1 << CLIENT_ALPHA_DISTANCE_FADE_MODE_BIT_COUNT ) );
		m_nDistanceFadeMode = nFadeMode;
	}

	void Init( IClientUnknown *pUnk ) { m_pOuter = pUnk; }

	// NOTE: Only the client shadow manager should ever call this method!
	void SetShadowHandle( ClientShadowHandle_t hShadowHandle ) { m_hShadowHandle = hShadowHandle; }

	// Returns the current alpha modulation (no fades or render FX taken into account)
	uint8 GetAlphaModulation() const { return m_nAlpha; }

	// Compute the render alpha (after fades + render FX are applied)
	uint8 ComputeRenderAlpha() const;

	float GetMinFadeDist() const { return m_nDistFadeStart; }
	float GetMaxFadeDist() const { return m_nDistFadeEnd; }
	float GetGlobalFadeScale() const { return m_flFadeScale; }

	// Should this ignore the Z buffer?
	bool IgnoresZBuffer() const { return m_nRenderMode == kRenderGlow || m_nRenderMode == kRenderWorldGlow; }

	int ComputeRenderEffectBlend( int nRenderEffect ) const;

	IClientUnknown *m_pOuter;

	ClientShadowHandle_t m_hShadowHandle;
	uint16 m_nRenderFX : 5;
	uint16 m_nRenderMode : 4;
	uint16 m_bAlphaOverride : 1;
	uint16 m_bShadowAlphaOverride : 1;
	uint16 m_nDistanceFadeMode : CLIENT_ALPHA_DISTANCE_FADE_MODE_BIT_COUNT;
	uint16 m_nReserved : 4;

	uint16 m_nDesyncOffset;
	uint8 m_nAlpha;
	uint8 m_nReserved2;

	uint16 m_nDistFadeStart;
	uint16 m_nDistFadeEnd;

	float m_flFadeScale;
	float m_flRenderFxStartTime;
	float m_flRenderFxDuration;
};
