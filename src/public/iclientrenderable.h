#pragma once
// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

import std;
import ks.core.basetypes;
import ks.core.types;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.vector;
import ks.platform;
#include "iclientunknown.h"
#include "client_render_handle.h"
#include "engine/ivmodelrender.h"

struct model_t;

extern void DefaultRenderBoundsWorldspace( IClientRenderable *pRenderable, Vector &absMins, Vector &absMaxs );
// What DefaultRenderBoundsWorldspace() does is up to the game client, which installs it here.
extern void (*g_pfnClientRenderBoundsWorldspace)( IClientRenderable *pRenderable, Vector &absMins, Vector &absMaxs );

//-----------------------------------------------------------------------------
// Handles to a client shadow
//-----------------------------------------------------------------------------
typedef unsigned short ClientShadowHandle_t;

enum
{
	CLIENTSHADOW_INVALID_HANDLE = (ClientShadowHandle_t)~0
};

//-----------------------------------------------------------------------------
// What kind of shadows to render?
//-----------------------------------------------------------------------------
enum ShadowType_t
{
	SHADOWS_NONE = 0,
	SHADOWS_SIMPLE,
	SHADOWS_RENDER_TO_TEXTURE,
	SHADOWS_RENDER_TO_TEXTURE_DYNAMIC,	// the shadow is always changing state
	SHADOWS_RENDER_TO_DEPTH_TEXTURE,
	SHADOWS_RENDER_TO_TEXTURE_DYNAMIC_CUSTOM,	// changing, and entity uses custom rendering code for shadow
};


// This provides a way for entities to know when they've entered or left the PVS.
// Normally, server entities can use NotifyShouldTransmit to get this info, but client-only
// entities can use this. Store a CPVSNotifyInfo in your 
//
// When bInPVS=true, it's being called DURING rendering. It might be after rendering any
// number of views.
//
// If no views had the entity, then it is called with bInPVS=false after rendering.
// Its one implementor is the client's ragdoll; the method is defined by the client (baseanimating.cpp).
class IPVSNotify
{
public:
	void OnPVSStatusChanged( bool bInPVS );
};
// defined by the client
extern "C++" void ClientRagdollPVSStatusChanged( IPVSNotify *pNotify, bool bInPVS );
inline void IPVSNotify::OnPVSStatusChanged( bool bInPVS ) { ClientRagdollPVSStatusChanged( this, bInPVS ); }


//-----------------------------------------------------------------------------
// Information needed to draw a model
//-----------------------------------------------------------------------------
struct RenderableInstance_t
{
	uint8 m_nAlpha;
};


// client renderable frame buffer usage flags
inline constexpr auto ERENDERFLAGS_NEEDS_POWER_OF_TWO_FB = 1; // needs refract texture
inline constexpr auto ERENDERFLAGS_NEEDS_FULL_FB = 2; // needs full framebuffer texture
inline constexpr auto ERENDERFLAGS_REFRACT_ONLY_ONCE_PER_FRAME = 4; // even if it needs a the refract texture, don't update it >once/ frame

//-----------------------------------------------------------------------------
// Purpose: All client entities must implement this interface.
//-----------------------------------------------------------------------------
class IClientRenderable
{
public:
	// the methods are functions of the engine (client_objects.h)
	KS_CLIENT_RENDERABLE_METHODS( KS_CLIENT_OBJ_DECLARE )

	ClientObjKind m_renderableKind = ClientObjKind::None;
};

enum RenderableLightingModel_t
{
	LIGHTING_MODEL_NONE = -1,
	LIGHTING_MODEL_STANDARD = 0,
	LIGHTING_MODEL_STATIC_PROP,
	LIGHTING_MODEL_PHYSICS_PROP,

	LIGHTING_MODEL_COUNT,
};

enum ModelDataCategory_t
{
	MODEL_DATA_LIGHTING_MODEL,	// data type returned is a RenderableLightingModel_t
	MODEL_DATA_STENCIL,			// data type returned is a ShaderStencilState_t

	MODEL_DATA_CATEGORY_COUNT,
};


class IClientModelRenderable
{
public:
	KS_CLIENT_MODELRENDERABLE_METHODS( KS_CLIENT_OBJ_DECLARE )

	ClientObjKind m_modelRenderableKind = ClientObjKind::None;
};


// This class can be used to implement default versions of some of the 
// functions of IClientRenderable.
class CDefaultClientRenderable : public IClientUnknown, public IClientRenderable
{
public:
	CDefaultClientRenderable()
	{
		m_hRenderHandle = INVALID_CLIENT_RENDER_HANDLE;
	}

	void SetObjKind( ClientObjKind kind ) { m_unknownKind = m_renderableKind = kind; }

	void					OnThreadedDrawSetup() {}
	int                     GetRenderFlags( void ) { return 0; }

	ClientShadowHandle_t	GetShadowHandle() const
	{
		return CLIENTSHADOW_INVALID_HANDLE;
	}

	ClientRenderHandle_t&	RenderHandle()
	{
		return m_hRenderHandle;
	}

	int						GetBody() { return 0; }
	int						GetSkin() { return 0; }
	bool					UsesFlexDelayedWeights() { return false; }

	const model_t*			GetModel( ) const		{ return nullptr; }
	int						DrawModel( int flags, const RenderableInstance_t &instance )	{ return 0; }
	bool					LODTest()				{ return true; }
	bool					SetupBones( matrix3x4a_t *pBoneToWorldOut, int nMaxBones, int boneMask, float currentTime )	{ return true; }
	void					SetupWeights( const matrix3x4_t *pBoneToWorld, int nFlexWeightCount, float *pFlexWeights, float *pFlexDelayedWeights ) {}
	void					DoAnimationEvents( void )						{}
	IPVSNotify*				GetPVSNotifyInterface() { return nullptr; }
	void					GetRenderBoundsWorldspace( Vector& absMins, Vector& absMaxs ) { DefaultRenderBoundsWorldspace( this, absMins, absMaxs ); }

	// Determine the color modulation amount
	void	GetColorModulation( float* color )
	{
		contract_assert( color );
		color[0] = color[1] = color[2] = 1.0f;
	}

	// Should this object be able to have shadows cast onto it?
	bool	ShouldReceiveProjectedTextures( int flags ) 
	{
		return false;
	}

	// These methods return true if we want a per-renderable shadow cast direction + distance
	bool	GetShadowCastDistance( float *pDist, ShadowType_t shadowType ) const			{ return false; }
	bool	GetShadowCastDirection( Vector *pDirection, ShadowType_t shadowType ) const	{ return false; }

	void	GetShadowRenderBounds( Vector &mins, Vector &maxs, ShadowType_t shadowType )
	{
		GetRenderBounds( mins, maxs );
	}

	bool IsShadowDirty( )			     { return false; }
	void MarkShadowDirty( bool bDirty )  {}
	IClientRenderable *GetShadowParent() { return nullptr; }
	IClientRenderable *FirstShadowChild(){ return nullptr; }
	IClientRenderable *NextShadowPeer()  { return nullptr; }
	ShadowType_t ShadowCastType()		 { return SHADOWS_NONE; }

	void CreateModelInstance()			 {}
	ModelInstanceHandle_t GetModelInstance() { return MODEL_INSTANCE_INVALID; }

	// Attachments
	int LookupAttachment( const char *pAttachmentName ) { return -1; }
	bool GetAttachment( int number, Vector &origin, QAngle &angles ) { return false; }
	bool GetAttachment( int number, matrix3x4_t &matrix ) {	return false; }
	bool ComputeLightingOrigin( int nAttachmentIndex, Vector modelLightingCenter, const matrix3x4_t &matrix, Vector &transformedLightingCenter ) { return false; }

	// Rendering clip plane, should be 4 floats, return value of NULL indicates a disabled render clip plane
	float *GetRenderClipPlane() { return nullptr; }

	void RecordToolMessage() {}

	bool	ShouldDrawForSplitScreenUser( int nSlot ) { return true; }
	uint8	OverrideAlphaModulation( uint8 nAlpha ) { return nAlpha; }
	uint8	OverrideShadowAlphaModulation( uint8 nAlpha ) { return nAlpha; }
	IClientModelRenderable*	GetClientModelRenderable()	{ return 0; }

// IClientUnknown implementation.
public:
	IClientUnknown*		GetIClientUnknown()		{ return this; }
	ICollideable*		GetCollideable()		{ return 0; }
	IClientRenderable*	GetClientRenderable()	{ return this; }
	IClientNetworkable*	GetClientNetworkable()	{ return 0; }
	IClientEntity*		GetIClientEntity()		{ return 0; }
	IClientUnknown*		GetBaseEntity()			{ return 0; }
	IClientThinkable*	GetClientThinkable()	{ return 0; }
	CClientAlphaProperty*	GetClientAlphaProperty() { return 0; }

public:
	ClientRenderHandle_t m_hRenderHandle;
};
