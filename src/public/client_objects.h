#pragma once
// SPDX-License-Identifier: MIT
// Copyright (c) 2026 oknyshuk

// The client's engine-visible object interfaces (IClientUnknown, IClientRenderable, ...) are plain classes. A method
// is an engine function (engine/staticpropmgr.cpp) that runs engine-owned objects (static props) itself and calls
// the client hook (g_pClientObjectHooks, game/client/client_hooks.cpp) for every client object; the hook finds the
// concrete class by ClientObjKind. The interface classes, hook struct, forwarders and hooks are generated from the
// method lists below.

enum class ClientObjKind : unsigned char
{
	None = 0,
	StaticProp,		// engine
	Entity,			// the client's CBaseEntity and everything derived from it
	DetailModel,
	ParticleBinding,
	NewParticleEffect,
	Beam,
	TempEntity,
};

// E( Interface, Id, Ret, Name, Const, Params, Args )

#define KS_CLIENT_UNKNOWN_METHODS( E ) \
	E( IClientUnknown, Unknown_GetCollideable, ICollideable *, GetCollideable, , (), () ) \
	E( IClientUnknown, Unknown_GetClientNetworkable, IClientNetworkable *, GetClientNetworkable, , (), () ) \
	E( IClientUnknown, Unknown_GetClientRenderable, IClientRenderable *, GetClientRenderable, , (), () ) \
	E( IClientUnknown, Unknown_GetIClientEntity, IClientEntity *, GetIClientEntity, , (), () ) \
	E( IClientUnknown, Unknown_GetBaseEntity, IClientUnknown *, GetBaseEntity, , (), () ) \
	E( IClientUnknown, Unknown_GetClientThinkable, IClientThinkable *, GetClientThinkable, , (), () ) \
	E( IClientUnknown, Unknown_GetClientAlphaProperty, CClientAlphaProperty *, GetClientAlphaProperty, , (), () )

#define KS_CLIENT_RENDERABLE_METHODS( E ) \
	E( IClientRenderable, Renderable_GetIClientUnknown, IClientUnknown *, GetIClientUnknown, , (), () ) \
	E( IClientRenderable, Renderable_GetRenderOrigin, Vector const &, GetRenderOrigin, , (), () ) \
	E( IClientRenderable, Renderable_GetRenderAngles, QAngle const &, GetRenderAngles, , (), () ) \
	E( IClientRenderable, Renderable_ShouldDraw, bool, ShouldDraw, , (), () ) \
	E( IClientRenderable, Renderable_GetRenderFlags, int, GetRenderFlags, , (), () ) \
	E( IClientRenderable, Renderable_GetShadowHandle, ClientShadowHandle_t, GetShadowHandle, const, (), () ) \
	E( IClientRenderable, Renderable_RenderHandle, ClientRenderHandle_t &, RenderHandle, , (), () ) \
	E( IClientRenderable, Renderable_GetModel, const model_t *, GetModel, const, (), () ) \
	E( IClientRenderable, Renderable_DrawModel, int, DrawModel, , ( int flags, const RenderableInstance_t &instance ), ( flags, instance ) ) \
	E( IClientRenderable, Renderable_GetBody, int, GetBody, , (), () ) \
	E( IClientRenderable, Renderable_GetColorModulation, void, GetColorModulation, , ( float *color ), ( color ) ) \
	E( IClientRenderable, Renderable_LODTest, bool, LODTest, , (), () ) \
	E( IClientRenderable, Renderable_SetupBones, bool, SetupBones, , ( matrix3x4a_t *pBoneToWorldOut, int nMaxBones, int boneMask, float currentTime ), ( pBoneToWorldOut, nMaxBones, boneMask, currentTime ) ) \
	E( IClientRenderable, Renderable_SetupWeights, void, SetupWeights, , ( const matrix3x4_t *pBoneToWorld, int nFlexWeightCount, float *pFlexWeights, float *pFlexDelayedWeights ), ( pBoneToWorld, nFlexWeightCount, pFlexWeights, pFlexDelayedWeights ) ) \
	E( IClientRenderable, Renderable_DoAnimationEvents, void, DoAnimationEvents, , (), () ) \
	E( IClientRenderable, Renderable_GetPVSNotifyInterface, IPVSNotify *, GetPVSNotifyInterface, , (), () ) \
	E( IClientRenderable, Renderable_GetRenderBounds, void, GetRenderBounds, , ( Vector &mins, Vector &maxs ), ( mins, maxs ) ) \
	E( IClientRenderable, Renderable_GetRenderBoundsWorldspace, void, GetRenderBoundsWorldspace, , ( Vector &mins, Vector &maxs ), ( mins, maxs ) ) \
	E( IClientRenderable, Renderable_GetShadowRenderBounds, void, GetShadowRenderBounds, , ( Vector &mins, Vector &maxs, ShadowType_t shadowType ), ( mins, maxs, shadowType ) ) \
	E( IClientRenderable, Renderable_ShouldReceiveProjectedTextures, bool, ShouldReceiveProjectedTextures, , ( int flags ), ( flags ) ) \
	E( IClientRenderable, Renderable_GetShadowCastDistance, bool, GetShadowCastDistance, const, ( float *pDist, ShadowType_t shadowType ), ( pDist, shadowType ) ) \
	E( IClientRenderable, Renderable_GetShadowCastDirection, bool, GetShadowCastDirection, const, ( Vector *pDirection, ShadowType_t shadowType ), ( pDirection, shadowType ) ) \
	E( IClientRenderable, Renderable_IsShadowDirty, bool, IsShadowDirty, , (), () ) \
	E( IClientRenderable, Renderable_MarkShadowDirty, void, MarkShadowDirty, , ( bool bDirty ), ( bDirty ) ) \
	E( IClientRenderable, Renderable_GetShadowParent, IClientRenderable *, GetShadowParent, , (), () ) \
	E( IClientRenderable, Renderable_FirstShadowChild, IClientRenderable *, FirstShadowChild, , (), () ) \
	E( IClientRenderable, Renderable_NextShadowPeer, IClientRenderable *, NextShadowPeer, , (), () ) \
	E( IClientRenderable, Renderable_ShadowCastType, ShadowType_t, ShadowCastType, , (), () ) \
	E( IClientRenderable, Renderable_CreateModelInstance, void, CreateModelInstance, , (), () ) \
	E( IClientRenderable, Renderable_GetModelInstance, ModelInstanceHandle_t, GetModelInstance, , (), () ) \
	E( IClientRenderable, Renderable_RenderableToWorldTransform, const matrix3x4_t &, RenderableToWorldTransform, , (), () ) \
	E( IClientRenderable, Renderable_LookupAttachment, int, LookupAttachment, , ( const char *pAttachmentName ), ( pAttachmentName ) ) \
	E( IClientRenderable, Renderable_GetAttachmentAngles, bool, GetAttachment, , ( int number, Vector &origin, QAngle &angles ), ( number, origin, angles ) ) \
	E( IClientRenderable, Renderable_GetAttachmentMatrix, bool, GetAttachment, , ( int number, matrix3x4_t &matrix ), ( number, matrix ) ) \
	E( IClientRenderable, Renderable_ComputeLightingOrigin, bool, ComputeLightingOrigin, , ( int nAttachmentIndex, Vector modelLightingCenter, const matrix3x4_t &matrix, Vector &transformedLightingCenter ), ( nAttachmentIndex, modelLightingCenter, matrix, transformedLightingCenter ) ) \
	E( IClientRenderable, Renderable_GetRenderClipPlane, float *, GetRenderClipPlane, , (), () ) \
	E( IClientRenderable, Renderable_GetSkin, int, GetSkin, , (), () ) \
	E( IClientRenderable, Renderable_OnThreadedDrawSetup, void, OnThreadedDrawSetup, , (), () ) \
	E( IClientRenderable, Renderable_UsesFlexDelayedWeights, bool, UsesFlexDelayedWeights, , (), () ) \
	E( IClientRenderable, Renderable_RecordToolMessage, void, RecordToolMessage, , (), () ) \
	E( IClientRenderable, Renderable_ShouldDrawForSplitScreenUser, bool, ShouldDrawForSplitScreenUser, , ( int nSlot ), ( nSlot ) ) \
	E( IClientRenderable, Renderable_OverrideAlphaModulation, uint8, OverrideAlphaModulation, , ( uint8 nAlpha ), ( nAlpha ) ) \
	E( IClientRenderable, Renderable_OverrideShadowAlphaModulation, uint8, OverrideShadowAlphaModulation, , ( uint8 nAlpha ), ( nAlpha ) ) \
	E( IClientRenderable, Renderable_GetClientModelRenderable, IClientModelRenderable *, GetClientModelRenderable, , (), () )

#define KS_CLIENT_MODELRENDERABLE_METHODS( E ) \
	E( IClientModelRenderable, ModelRenderable_GetRenderData, bool, GetRenderData, , ( void *pData, ModelDataCategory_t nCategory ), ( pData, nCategory ) )

#define KS_CLIENT_NETWORKABLE_METHODS( E ) \
	E( IClientNetworkable, Networkable_GetIClientUnknown, IClientUnknown *, GetIClientUnknown, , (), () ) \
	E( IClientNetworkable, Networkable_Release, void, Release, , (), () ) \
	E( IClientNetworkable, Networkable_GetClientClass, ClientClass *, GetClientClass, , (), () ) \
	E( IClientNetworkable, Networkable_NotifyShouldTransmit, void, NotifyShouldTransmit, , ( ShouldTransmitState_t state ), ( state ) ) \
	E( IClientNetworkable, Networkable_OnPreDataChanged, void, OnPreDataChanged, , ( DataUpdateType_t updateType ), ( updateType ) ) \
	E( IClientNetworkable, Networkable_OnDataChanged, void, OnDataChanged, , ( DataUpdateType_t updateType ), ( updateType ) ) \
	E( IClientNetworkable, Networkable_PreDataUpdate, void, PreDataUpdate, , ( DataUpdateType_t updateType ), ( updateType ) ) \
	E( IClientNetworkable, Networkable_PostDataUpdate, void, PostDataUpdate, , ( DataUpdateType_t updateType ), ( updateType ) ) \
	E( IClientNetworkable, Networkable_OnDataUnchangedInPVS, void, OnDataUnchangedInPVS, , (), () ) \
	E( IClientNetworkable, Networkable_IsDormant, bool, IsDormant, const, (), () ) \
	E( IClientNetworkable, Networkable_entindex, int, entindex, const, (), () ) \
	E( IClientNetworkable, Networkable_ReceiveMessage, void, ReceiveMessage, , ( int classID, bf_read &msg ), ( classID, msg ) ) \
	E( IClientNetworkable, Networkable_GetDataTableBasePtr, void *, GetDataTableBasePtr, , (), () ) \
	E( IClientNetworkable, Networkable_SetDestroyedOnRecreateEntities, void, SetDestroyedOnRecreateEntities, , (), () )

#define KS_CLIENT_THINKABLE_METHODS( E ) \
	E( IClientThinkable, Thinkable_GetIClientUnknown, IClientUnknown *, GetIClientUnknown, , (), () ) \
	E( IClientThinkable, Thinkable_ClientThink, void, ClientThink, , (), () ) \
	E( IClientThinkable, Thinkable_GetThinkHandle, ClientThinkHandle_t, GetThinkHandle, , (), () ) \
	E( IClientThinkable, Thinkable_SetThinkHandle, void, SetThinkHandle, , ( ClientThinkHandle_t hThink ), ( hThink ) ) \
	E( IClientThinkable, Thinkable_Release, void, Release, , (), () )

#define KS_CLIENT_ENTITY_METHODS( E ) \
	E( IClientEntity, Entity_Release, void, Release, , (), () ) \
	E( IClientEntity, Entity_GetAbsOrigin, const Vector &, GetAbsOrigin, const, (), () ) \
	E( IClientEntity, Entity_GetAbsAngles, const QAngle &, GetAbsAngles, const, (), () ) \
	E( IClientEntity, Entity_GetMouth, CMouthInfo *, GetMouth, , (), () ) \
	E( IClientEntity, Entity_GetSoundSpatialization, bool, GetSoundSpatialization, , ( SpatializationInfo_t &info ), ( info ) ) \
	E( IClientEntity, Entity_IsBlurred, bool, IsBlurred, , (), () )

// all the lists
#define KS_CLIENT_OBJECT_METHODS( E ) \
	KS_CLIENT_UNKNOWN_METHODS( E ) \
	KS_CLIENT_RENDERABLE_METHODS( E ) \
	KS_CLIENT_MODELRENDERABLE_METHODS( E ) \
	KS_CLIENT_NETWORKABLE_METHODS( E ) \
	KS_CLIENT_THINKABLE_METHODS( E ) \
	KS_CLIENT_ENTITY_METHODS( E )

// declaration of one method in its interface class
#define KS_CLIENT_OBJ_DECLARE( Iface, Id, Ret, Name, Const, Params, Args ) \
	Ret Name Params Const;
