// SPDX-License-Identifier: LicenseRef-Valve-Source-1-SDK
// Copyright (c) 1996-2005 Valve Corporation

module;
#include "cmodel.h"
#include "inputsystem/ButtonCode.h"
#include "iclientnetworkable.h"
#include "iclientrenderable.h"
#include "cdll_client_int.h"
#include "client_class.h"
#include "edict.h"
#include "model_types.h"
#include "vphysics_interface.h"
#include "worldsize.h"
#include "ai_activity.h"
#include "basecombatweapon_shared.h"
#include "baseentity.h"
#include "predictable_entity.h"
#include "reflect_predmap.h"
#include "reflect_recvtable.h"
module ks.client;
import :gamesystem_kinds;
import :basecombatweapon;


import :entity_kinds;
import ks.core.vprof;
import ks.math.compressed_vector;
import ks.math.mathlib;
import ks.math.vector;
import ks.math.vmatrix;
import ks.platform;
import ks.tier1.keyvalues;
import ks.tier1.reflect_wirevar;
import :animating;
import :brush;
import :clientmode;
import :combat_character;
import :core_types;
import :cstrike15.gamerules;
import :cstrike15.hud;
import :cstrike15.player;
import :cstrike15.stats;
import :cstrike15.weapons;
import :effects;
import :entity;
import :entity_core;
import :entity_handle;
import :entity_list;
import :env_lighting;
import :flex;
import :game_system;
import :gamerules;
import :hud_core;
import :particles;
import :player;
import :reflect_fields;
import :render;
import :shared_defs;
import :vscript_glue;
import :weapon_info;
import :precache;
import ks.game.shareddefs;
import :achievements_and_stats_interface;
import :cstrike15.cs_player_shared;
import :econ.econ_item_schema_minimal;
import ks.game.gamemovement;
import std;
import std.compat;
import ks.core.basetypes;
import ks.core.dbg;
import ks.core.numeric;
import ks.game.in_buttons;
import ks.tier1.convar;
import ks.tier1.interfaces;
import ks.tier1.strtools;
import ks.tier1.vector_ops;
import ks.game.ai_activity;
import ks.game.mapentities_shared;

class CBaseHudWeaponSelection;
class CBaseAnimating;
class CBaseCombatCharacter;
class CBaseCombatWeapon;
class CBasePlayer;
class CBaseViewModel;
class CBaseWeaponWorldModel;
class CCSPlayer;
class CEconItemView;

using namespace ::ks::reflect;

// Purpose: Client side implementation of CBaseCombatWeapon.

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CBaseCombatWeapon::SetDormant_Impl( bool bDormant )
{
	// If I'm going from active to dormant and I'm carried by another player, holster me.
	if ( !IsDormant() && bDormant && GetOwner() && !IsCarriedByLocalPlayer() )
	{
		Holster( nullptr );
	}

	BaseClass::SetDormant_Impl( bDormant );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CBaseCombatWeapon::NotifyShouldTransmit_Impl( ShouldTransmitState_t state )
{
	BaseClass::NotifyShouldTransmit_Impl(state);

	if (state == SHOULDTRANSMIT_END)
	{
		if (m_iState == WEAPON_IS_ACTIVE)
		{
			m_iState = WEAPON_IS_CARRIED_BY_PLAYER;
		}
	}
	else if( state == SHOULDTRANSMIT_START )
	{
		// We don't check the value of m_iState because if the weapon is active, we need the state to match reguardless
		// of what it was.
		if( GetOwner() && GetOwner()->GetActiveWeapon() == this )
		{
			// Restore the Activeness of the weapon if we client-twiddled it off in the first case above.
			m_iState = WEAPON_IS_ACTIVE;
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose: To wrap PORTAL mod specific functionality into one place
//-----------------------------------------------------------------------------
static inline bool ShouldDrawLocalPlayer( CBasePlayer *pl )
{
	contract_assert( pl );
	return pl->ShouldDrawLocalPlayer();
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CBaseCombatWeapon::OnRestore_Impl()
{
	BaseClass::OnRestore_Impl();

	// if the player is holding this weapon, 
	// mark it as just restored so it won't show as a new pickup
	if ( CBasePlayer::IsLocalPlayer( GetOwner() ) )
	{
		m_bJustRestored = true;
	}
}

void CBaseCombatWeapon::UpdateOnRemove_Impl( void )
{
	BaseClass::UpdateOnRemove_Impl();
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : bnewentity - 
//-----------------------------------------------------------------------------
void CBaseCombatWeapon::OnDataChanged_Impl( DataUpdateType_t updateType )
{
	// Must update visibility prior to calling OnDataChanged so that
	// shadows are dealt with correctly.
	UpdateVisibility();

	BaseClass::OnDataChanged_Impl( updateType );

	// let the world model know we're updating, in case it wants to as well
	CBaseWeaponWorldModel *pWeaponWorldModel = GetWeaponWorldModel();
	if ( pWeaponWorldModel )
	{
		pWeaponWorldModel->OnDataChanged( updateType );
	}

	// If it's being carried by the *local* player, on the first update,
	// find the registered weapon for this ID

	CBaseCombatCharacter *pOwner = GetOwner();
	CBasePlayer *pPlayer = ToBasePlayer( pOwner );

	CCSPlayer *pObservedPlayer = GetHudPlayer();
	// check if weapon was dropped by local player or the player we are observing
	if ( pObservedPlayer == pPlayer && pObservedPlayer->State_Get() == STATE_ACTIVE )
	{
		ACTIVE_SPLITSCREEN_PLAYER_GUARD( CBasePlayer::GetSplitScreenSlotForPlayer( pPlayer ) );

		// If I was just picked up, or created & immediately carried, add myself to this client's list of weapons
		if ( m_iState != WEAPON_NOT_CARRIED && m_iOldState == WEAPON_NOT_CARRIED )
		{
			// Tell the HUD this weapon's been picked up
			if ( ShouldDrawPickup() )
			{
				CBaseHudWeaponSelection *pHudSelection = GetHudWeaponSelection();
				if ( pHudSelection )
				{
					pHudSelection->OnWeaponPickup( this );
				}
			}
		}
	}
	
	UpdateVisibility();

	m_iOldState = m_iState;

	m_bJustRestored = false;

}

//-----------------------------------------------------------------------------
// Is anyone carrying it?
//-----------------------------------------------------------------------------
bool CBaseCombatWeapon::IsBeingCarried() const
{
	return ( m_hOwner.Get() != nullptr );
}

//-----------------------------------------------------------------------------
// Is the carrier alive?
//-----------------------------------------------------------------------------
bool CBaseCombatWeapon::IsCarrierAlive() const
{
	if ( !m_hOwner.Get() )
		return false;

	return m_hOwner.Get()->GetHealth() > 0;
}

//-----------------------------------------------------------------------------
// Should this object cast shadows?
//-----------------------------------------------------------------------------
ShadowType_t CBaseCombatWeapon::ShadowCastType_Impl()
{
	if ( IsEffectActive( /*EF_NODRAW |*/ EF_NOSHADOW ) )
		return SHADOWS_NONE;

	if (!IsBeingCarried())
		return SHADOWS_RENDER_TO_TEXTURE;

	if (IsCarriedByLocalPlayer())
		return SHADOWS_NONE;

	return (m_iState != WEAPON_IS_CARRIED_BY_PLAYER) ? SHADOWS_RENDER_TO_TEXTURE : SHADOWS_NONE;
}

//-----------------------------------------------------------------------------
// Purpose: This weapon is the active weapon, and it should now draw anything
//			it wants to. This gets called every frame.
//-----------------------------------------------------------------------------
void CBaseCombatWeapon::Redraw()
{
	if ( GetClientMode()->ShouldDrawCrosshair() )
	{
		DrawCrosshair();
	}

	// ammo drawing has been moved into hud_ammo.cpp
}
//-----------------------------------------------------------------------------
// Purpose: Draw the weapon's crosshair
//-----------------------------------------------------------------------------
void CBaseCombatWeapon::DrawCrosshair_Impl()
{
}
//-----------------------------------------------------------------------------
// Purpose: This weapon is the active weapon, and the viewmodel for it was just drawn.
//-----------------------------------------------------------------------------
void CBaseCombatWeapon::ViewModelDrawn( int nFlags, CBaseViewModel *pViewModel )
{
}

//-----------------------------------------------------------------------------
// Purpose: Returns true if this client's carrying this weapon
//-----------------------------------------------------------------------------
bool CBaseCombatWeapon::IsCarriedByLocalPlayer( void )
{
	if ( !GetOwner() )
		return false;

	return ( CBasePlayer::IsLocalPlayer( GetOwner() ) );
}

//-----------------------------------------------------------------------------
// Purpose: Returns true if this weapon is the local client's currently wielded weapon
//-----------------------------------------------------------------------------
bool CBaseCombatWeapon::IsActiveByLocalPlayer( void )
{
	if ( IsCarriedByLocalPlayer() )
	{
		return (m_iState == WEAPON_IS_ACTIVE);
	}

	return false;
}

bool CBaseCombatWeapon::GetShootPosition( Vector &vOrigin, QAngle &vAngles )
{
	// Get the entity because the weapon doesn't have the right angles.
	CBaseCombatCharacter *pEnt = ToBaseCombatCharacter( GetOwner() );
	if ( pEnt )
	{
		if ( pEnt == CBasePlayer::GetLocalPlayer() )
		{
			vAngles = pEnt->EyeAngles();
		}
		else
		{
			vAngles = pEnt->GetRenderAngles();	
		}
	}
	else
	{
		vAngles.Init();
	}

	CBasePlayer *player = ToBasePlayer( pEnt );
	bool bUseViewModel = false;
	if ( CBasePlayer::IsLocalPlayer( pEnt ) )
	{
		ACTIVE_SPLITSCREEN_PLAYER_GUARD_ENT( pEnt );
		bUseViewModel = !player->ShouldDrawLocalPlayer();
	}

	QAngle vDummy;
	if ( IsActiveByLocalPlayer() && bUseViewModel )
	{
		CBaseViewModel *vm = player ? player->GetViewModel( 0 ) : nullptr;
		if ( vm )
		{
			int iAttachment = vm->LookupAttachment( "muzzle" );
			if ( vm->GetAttachment( iAttachment, vOrigin, vDummy ) )
			{
				return true;
			}
		}
	}
	else
	{
		// Thirdperson
		int iAttachment = LookupAttachment( "muzzle" );
		if ( GetAttachment( iAttachment, vOrigin, vDummy ) )
		{
			return true;
		}
	}

	vOrigin = GetRenderOrigin();
	return false;
}

bool CBaseCombatWeapon::ShouldSuppressForSplitScreenPlayer_Impl( int nSlot )
{
	if ( BaseClass::ShouldSuppressForSplitScreenPlayer_Impl( nSlot ) )
	{
		return true;
	}
	
	CBaseCombatCharacter *pOwner = GetOwner();
	
	// If the owner of this weapon is not allowed to draw in this split screen slot, then don't draw the weapon either.
	if ( pOwner && pOwner->ShouldSuppressForSplitScreenPlayer( nSlot ) )
	{
		return true;
	}
	
	CBasePlayer *pLocalPlayer = CBasePlayer::GetLocalPlayer( nSlot );

	// Carried by local player?
	// Only draw the weapon if we're in some kind of 3rd person mode because the viewmodel will do that otherwise.
	if ( pOwner == pLocalPlayer && !pLocalPlayer->ShouldDrawLocalPlayer() )
	{
		return true;
	}
	
	return false;
}

//-----------------------------------------------------------------------------
// Purpose: 
// Output : Returns true on success, false on failure.
//-----------------------------------------------------------------------------
bool CBaseCombatWeapon::ShouldDraw_Impl( void )
{

	if ( IsEffectActive( EF_NODRAW ) )
		return false;

	// weapon has no owner, always draw it
	if ( !GetOwner() && !IsViewModel() )
	{
		return true;
	}
	else
	{
		CBaseWeaponWorldModel *pWeaponWorldModel = GetWeaponWorldModel();
		if ( pWeaponWorldModel )
		{
			return false; // the weapon world model will render in our place if it exists
		}
		else
		{
			// render only if equipped. The holstered model will render for weapons that aren't equipped
			return ( GetOwner() && GetOwner()->GetActiveWeapon() == this );
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose: Return true if a weapon-pickup icon should be displayed when this weapon is received
//-----------------------------------------------------------------------------
bool CBaseCombatWeapon::ShouldDrawPickup( void )
{
	if ( GetWeaponFlags() & ITEM_FLAG_NOITEMPICKUP )
		return false;

	if ( m_bJustRestored )
		return false;

	return true;
}

bool CBaseCombatWeapon::IsFirstPersonSpectated( void )
{
	// check if local player chases owner of this weapon in first person
	CBasePlayer *localplayer = CBasePlayer::GetLocalPlayer();
	if ( localplayer && localplayer->IsObserver() && GetOwner() )
	{
		// don't draw weapon if chasing this guy as spectator
		// we don't check that in ShouldDraw() since this may change
		// without notification 
		if ( localplayer->GetObserverMode() == OBS_MODE_IN_EYE &&
			localplayer->GetObserverTarget() == GetOwner() &&
			localplayer->GetObserverInterpState() != CBasePlayer::OBSERVER_INTERP_TRAVELING ) 
			return true;
	}

	return false;
}
		   
//----------------------------------------------------------------------------
// Hooks into the fast path render system
//----------------------------------------------------------------------------
IClientModelRenderable*	CBaseCombatWeapon::GetClientModelRenderable_Impl()
{
	if ( !m_bReadyToDraw )
		return 0;

	if( IsFirstPersonSpectated() )
		return nullptr;

	VerifyAndSetContextSensitiveWeaponModel();

	return BaseClass::GetClientModelRenderable_Impl();
}

//-----------------------------------------------------------------------------
// Purpose: Render the weapon. Draw the Viewmodel if the weapon's being carried
//			by this player, otherwise draw the worldmodel.
//-----------------------------------------------------------------------------
int CBaseCombatWeapon::DrawModel_Impl( int flags, const RenderableInstance_t &instance )
{
	CVProfScope _( "CBaseCombatWeapon::DrawModel", 0, VPROF_BUDGETGROUP_MODEL_RENDERING, false, BUDGETFLAG_OTHER );
	if ( !m_bReadyToDraw )
		return 0;

	if ( !IsVisible() )
		return 0;

	if( IsFirstPersonSpectated() )
		return 0;

	return BaseClass::DrawModel_Impl( flags, instance );
}

void CBaseCombatWeapon::ApplyThirdPersonStickers( CBaseAnimating *pWeaponModelTargetOverride )
{

	if ( !IsAbsQueriesValid() )
		return;

	CEconItemView *pItem = GetEconItemView();
	if (!pItem)
		return;

	if ( pItem->GetNumSupportedStickerSlots() == 0 )
		return;
	
	CBaseAnimating *pTargetModel = pWeaponModelTargetOverride ? pWeaponModelTargetOverride : this;

	if ( !pTargetModel->ShouldDraw() )
		return;
	
	MDLCACHE_CRITICAL_SECTION();

	pTargetModel->CreateModelInstance();
	if ( pTargetModel->GetModelInstance() != MODEL_INSTANCE_INVALID )
	{
		if ( modelrender->ModelHasDecals( pTargetModel->GetModelInstance() ) &&
			pItem->ItemHasAnyStickersApplied() )
		{
			return; //decals are already applied
		}
		modelrender->RemoveAllDecals( pTargetModel->GetModelInstance() );
	}
	else
	{
		return; //no model instance
	}

	matrix3x4_t weaponBoneTransform;
	
	const char* const szStickerBoneLookupTable[] = {
		"sticker_a",
		"sticker_b",
		"sticker_c",
		"sticker_d",
		"sticker_e"
	};

	for (int i=0; i<pItem->GetNumSupportedStickerSlots(); i++ )
	{
		IMaterial *pStickerMaterialThirdPerson = pItem->GetStickerIMaterialBySlotIndex(i, true);

		if ( !pStickerMaterialThirdPerson )
		{
			continue; //sticker material is not valid
		}

		//if the weapon model has world model sticker projection points, use those
		//otherwise use schema values
		
		Vector vecWorldRayOrigin, vecWorldRayDirection;

		bool bWeaponProvidedStickerAttachments = false;

		int nStickerAttachmentBoneIndex = pTargetModel->LookupBone( szStickerBoneLookupTable[i] );
		if ( nStickerAttachmentBoneIndex != -1 )
		{
			pTargetModel->GetBoneTransform( nStickerAttachmentBoneIndex, weaponBoneTransform );
			MatrixPosition( weaponBoneTransform, vecWorldRayOrigin );
			Vector a,b;
			MatrixVectors( weaponBoneTransform, &vecWorldRayDirection, &a, &b );
			bWeaponProvidedStickerAttachments = true;
		}
		else
		{

			int nBIndex = pTargetModel->LookupBone( pItem->GetStickerWorldModelBoneParentNameBySlotIndex(i) );
			if ( nBIndex == -1 )
				continue; //couldn't find the parent bone this sticker slot wanted

			pTargetModel->GetBoneTransform( nBIndex, weaponBoneTransform );

			Ray_t stickerRayLocal;
			stickerRayLocal.Init( pItem->GetStickerSlotWorldProjectionStartBySlotIndex( i ), 
									pItem->GetStickerSlotWorldProjectionEndBySlotIndex( i ) );

			VectorTransform( stickerRayLocal.m_Start, weaponBoneTransform, vecWorldRayOrigin );
			VectorRotate( stickerRayLocal.m_Delta, weaponBoneTransform, vecWorldRayDirection );

		}

		Ray_t stickerRayWorld;
		stickerRayWorld.Init( vecWorldRayOrigin, vecWorldRayOrigin + (3*vecWorldRayDirection) );

		VMatrix vmatrix_weaponBoneTransform( weaponBoneTransform );

		Vector vecStickerUp = vmatrix_weaponBoneTransform.GetLeft();
		if ( bWeaponProvidedStickerAttachments )
		{
			//content defined sticker attachments are z-up
			vecStickerUp = -vmatrix_weaponBoneTransform.GetUp();
		}

		pTargetModel->GetBaseEntity()->AddStudioMaterialDecal( stickerRayWorld, pStickerMaterialThirdPerson, 1.2f, vecStickerUp );
		
	}

	//Msg( "Applied stickers to: %s\n", this->GetName() );
	
}

//-----------------------------------------------------------------------------
// tool recording
//-----------------------------------------------------------------------------
void CBaseCombatWeapon::GetToolRecordingState_Impl( KeyValues *msg )
{
	if ( !ToolsEnabled() )
		return;

	contract_assert( false );
}

class CHudTexture;
class CBaseCombatCharacter;
class CBaseCombatWeapon;
class CBaseEntity;
class CBasePlayer;
class CBaseViewModel;
class CBaseWeaponWorldModel;

using namespace ::ks::reflect;

// The minimum time a hud hint for a weapon should be on screen. If we switch away before
// this, then teh hud hint counter will be deremented so the hint will be shown again, as
// if it had never been seen. The total display time for a hud hint is specified in client
// script HudAnimations.txt (which I can't read here). 
static constexpr auto MIN_HUDHINT_DISPLAY_TIME = 7.0f;

inline constexpr const char *HIDEWEAPON_THINK_CONTEXT = "BaseCombatWeapon_HideThink";

extern bool UTIL_ItemCanBeTouchedByPlayer( CBaseEntity *pItem, CBasePlayer *pPlayer );

	void RecvProxy_EffectFlagsWeaponWorldmodel( const CRecvProxyData *pData, void *pStruct, void *pOut );
	extern void RecvProxy_IntToMoveParent( const CRecvProxyData *pData, void *pStruct, void *pOut );
	void RecvProxy_WeaponWorldmodel( const CRecvProxyData *pData, void *pStruct, void *pOut );
	void RecvProxy_WeaponWorldmodelCosmetics( const CRecvProxyData *pData, void *pStruct, void *pOut );

IMPLEMENT_NETWORKCLASS_ALIASED( BaseWeaponWorldModel, DT_BaseWeaponWorldModel )
LINK_ENTITY_TO_CLASS_ALIASED( weaponworldmodel, BaseWeaponWorldModel );

IMPLEMENT_REFLECT_TABLE( CBaseWeaponWorldModel, DT_BaseWeaponWorldModel );

IMPLEMENT_REFLECT_PREDMAP( CBaseWeaponWorldModel );

void RecvProxy_EffectFlagsWeaponWorldmodel( const CRecvProxyData *pData, void *pStruct, void *pOut )
{
	CBaseWeaponWorldModel *pWeaponWorldModel = (CBaseWeaponWorldModel *) pStruct;
	if ( pWeaponWorldModel )
	{
		if ( pWeaponWorldModel->GetEffects() != pData->m_Value.m_Int )
		{
			pWeaponWorldModel->SetEffects( pData->m_Value.m_Int );
		}
	}
}

void RecvProxy_WeaponWorldmodel( const CRecvProxyData *pData, void *pStruct, void *pOut )
{
	CBaseWeaponWorldModel *model = (CBaseWeaponWorldModel *)pStruct;
	if ( model )
	{
		int nOldModelIndex = model->GetModelIndex();

		MDLCACHE_CRITICAL_SECTION();
		model->SetModelByIndex( pData->m_Value.m_Int );

		if ( nOldModelIndex != model->GetModelIndex() )
			model->ResetCachedBoneIndices();
	}
}

void RecvProxy_WeaponWorldmodelCosmetics( const CRecvProxyData *pData, void *pStruct, void *pOut )
{
	RecvProxy_IntToEHandle( pData, pStruct, pOut );
	
	CBaseWeaponWorldModel *pWeaponWorldModel = (CBaseWeaponWorldModel *) pStruct;
	if ( pWeaponWorldModel )
	{
		pWeaponWorldModel->ApplyCustomMaterialsAndStickers();
	}
}

int CBaseWeaponWorldModel::DrawModel_Impl( int flags, const RenderableInstance_t &instance )
{
	if ( (flags & STUDIO_RENDER) && ( IsEffectActive(EF_NODRAW) || !ShouldDraw() ) )
		return 0;

	return BaseClass::DrawModel_Impl( flags, instance );
}

void CBaseWeaponWorldModel::OnDataChanged_Impl( DataUpdateType_t type )
{
	// make sure world model custom materials and stickers are up-to-date
	CBaseCombatWeapon *pWeaponParent = m_hCombatWeaponParent->Get();
	if ( pWeaponParent )
	{
		if ( IsVisible() && GetCustomMaterialCount() != pWeaponParent->GetCustomMaterialCount() )
		{
			ApplyCustomMaterialsAndStickers();
		}

		// extra sticker application check
		if ( IsVisible() && ShouldDraw() && !m_bStickersApplied && pWeaponParent )
		{
			m_bStickersApplied = true;
			pWeaponParent->ApplyThirdPersonStickers( this );
		}

		if ( !pWeaponParent->GetOwner() )
		{
			pWeaponParent->ApplyThirdPersonStickers( pWeaponParent );
		}
	}

	if ( type == DATA_UPDATE_CREATED )
	{
		ResetCachedBoneIndices();
	}

	BaseClass::OnDataChanged_Impl( type );

	ValidateParent();

	SetAllowFastPath( false ); // so it can control exactly when to render

	UpdateVisibility();
}

float *CBaseWeaponWorldModel::GetRenderClipPlane( void )
{
	// world model weapons inherit their clip planes from their move parents when the parent is a player
	if ( GetMoveParent() && GetMoveParent()->IsPlayer() )
	{
		return GetMoveParent()->GetRenderClipPlane();
	}
	else
	{
		return nullptr;
	}
}

bool CBaseWeaponWorldModel::SetupBones_Impl( matrix3x4a_t *pBoneToWorldOut, int nMaxBones, int boneMask, float currentTime )
{
	if ( GetMoveParent() && GetMoveParent()->IsPlayer() )
	{

		if ( boneMask == BONE_USED_BY_ATTACHMENT )
		{
			// fixme: weapons set up more bones than necessary when asking for attachments. Particles request attachment positions
			// often and cause computation down more bone chains than they actually need. There's perf to be gained here.
			// For now, requests for attachments only are allowed through.
		}
		else
		{
			// This is a hacky special case. A better way to do this would be to add more granularity in content bone flags.
			// CBaseWeaponWorldModels have a bunch of bones that drive the player's bones when the player sets up,
			// BUT they are not necessary to compute when rendering the weapon itself.

			// So the gross assumption being made here is that if we don't want an attachment (like for particle system
			// attaching or sticker projection, etc) then we actually only care about vertex-weighted bones. And this
			// saves a bunch of bone setup we'll never use, like on the weapons 'legs' bones, which never drive the
			// mechanical parts of the gun.

			boneMask = BONE_USED_BY_VERTEX_LOD0;
		}

		return BaseClass::SetupBones_Impl( pBoneToWorldOut, nMaxBones, boneMask, currentTime );
	}

	//AssertMsgOnce( false, "Attempted to SetupBones on a dropped weapon world model with no player parent!\n" );
	return false;
}

void CBaseWeaponWorldModel::ValidateParent( void )
{
	CBaseCombatWeapon *pWeaponParent = m_hCombatWeaponParent->Get();
	if ( pWeaponParent )
	{
		CBaseEntity *pIdealParent = pWeaponParent;
		CBaseCombatCharacter *pWeaponParentOwner = pWeaponParent->GetOwner();
		
		if ( pWeaponParentOwner && pWeaponParentOwner->IsPlayer() )
			pIdealParent = pWeaponParentOwner;

		if ( GetMoveParent() != pIdealParent ) // reconnect ourselves if the parent is wrong
			FollowEntity( pIdealParent, pIdealParent->IsPlayer() );

		AddEffects( EF_BONEMERGE_FASTCULL );
	}
}

CBaseWeaponWorldModel::CBaseWeaponWorldModel( void )
{
	m_nHoldsPlayerAnims = WEAPON_PLAYER_ANIMS_UNKNOWN;
	m_nLeftHandAttachBoneIndex = -1;
	m_nRightHandAttachBoneIndex = -1;
	m_nMuzzleAttachIndex = -1;
	m_nMuzzleBoneIndex = -1;
	m_bStickersApplied = false;
	m_bMaintainSequenceTransitions = false; // disabled for perf - world model weapons do not transition their sequences
	RenderWithViewModels( false );

	SetUseParentLightingOrigin( true ); // don't set up bones when asked for lighting origin, just use parent's one (in this case player)
}

CBaseWeaponWorldModel::~CBaseWeaponWorldModel() noexcept
{
}

bool CBaseWeaponWorldModel::HasDormantOwner( void )
{
	CBaseCombatWeapon *pWeaponParent = m_hCombatWeaponParent->Get();
	if ( pWeaponParent && pWeaponParent->GetOwner() && pWeaponParent->GetOwner()->IsDormant() )
		return true;
	return false;
}

void CBaseWeaponWorldModel::ResetCachedBoneIndices( void )
{
	m_nLeftHandAttachBoneIndex = -1;
	m_nRightHandAttachBoneIndex = -1;
}

int CBaseWeaponWorldModel::GetLeftHandAttachBoneIndex( void )
{
	if ( m_nLeftHandAttachBoneIndex == -1 )
		m_nLeftHandAttachBoneIndex = LookupBone( "left_hand_attach" );

	return m_nLeftHandAttachBoneIndex;
}

int CBaseWeaponWorldModel::GetRightHandAttachBoneIndex( void )
{
	if ( m_nRightHandAttachBoneIndex == -1 )
		m_nRightHandAttachBoneIndex = LookupBone( "weapon_hand_R" );

	return m_nRightHandAttachBoneIndex;
}

int CBaseWeaponWorldModel::GetMuzzleAttachIndex( void )
{
	if ( m_nMuzzleAttachIndex == -1 )
		m_nMuzzleAttachIndex = LookupAttachment( "muzzle_flash" );

	return m_nMuzzleAttachIndex;
}

int CBaseWeaponWorldModel::GetMuzzleBoneIndex( void )
{
	if ( m_nMuzzleBoneIndex == -1 )
		m_nMuzzleBoneIndex = LookupBone( "weapon_muzzle" );

	return m_nMuzzleBoneIndex;
}

void CBaseWeaponWorldModel::SetOwningWeapon( CBaseCombatWeapon *pWeaponParent )
{
	if ( !pWeaponParent )
		return;

	if ( m_hCombatWeaponParent->Get() != pWeaponParent )
	{
		// assume the parent weapon world model
		SetModel( pWeaponParent->GetWorldModel() );

		ResetCachedBoneIndices();

		// determine if this world model holds player animations		
		HoldsPlayerAnimations();

		//keep a handle to this weapon
		m_hCombatWeaponParent.Set( pWeaponParent );

		//follow our parent asap
		FollowEntity( pWeaponParent, false );

		//set initial visibility
		CBaseCombatCharacter *pWeaponParentOwner = pWeaponParent->GetOwner();
		bool bInitialVisible = ( pWeaponParentOwner && pWeaponParentOwner->GetActiveWeapon() == pWeaponParent );
		ShowWorldModel( bInitialVisible );

	}

	ValidateParent();
}

void CBaseWeaponWorldModel::ShowWorldModel( bool bVisible )
{
	ValidateParent();

	if ( bVisible )
	{
		RemoveEffects( EF_NODRAW );
	}
	else
	{
		AddEffects( EF_NODRAW );
	}
}

bool CBaseWeaponWorldModel::HoldsPlayerAnimations( void )
{
	// TODO: weapon world models need a better way to claim they hold player animations
	if ( m_nHoldsPlayerAnims == WEAPON_PLAYER_ANIMS_UNKNOWN )
	{
		m_nHoldsPlayerAnims = ( GetModelPtr() && GetModelPtr()->GetNumSeq() > 2 ) ? WEAPON_PLAYER_ANIMS_AVAILABLE : WEAPON_PLAYER_ANIMS_NOT_AVAILABLE;
	}
	return ( m_nHoldsPlayerAnims == WEAPON_PLAYER_ANIMS_AVAILABLE );
}

void CBaseWeaponWorldModel::FireEvent_Impl( const Vector& origin, const QAngle& angles, int event, const char *options )
{
	if ( event == AE_CL_EJECT_MAG )
	{
		CBaseCombatWeapon *pWeaponParent = m_hCombatWeaponParent->Get();
		if ( pWeaponParent )
		{
			CBaseCombatCharacter *pPlayer = pWeaponParent->GetOwner();
			if ( pPlayer )
			{
				pPlayer->DropPhysicsMag( options );
			}
		}
	}
}

bool CBaseWeaponWorldModel::ShouldDraw_Impl( void )
{
	CBaseCombatWeapon *pWeaponParent = m_hCombatWeaponParent->Get();
	if ( !pWeaponParent )
		return false; // don't draw if we don't have a parent weapon

	CBaseCombatCharacter *pWeaponParentOwner = pWeaponParent->GetOwner();
	if ( !pWeaponParentOwner || !pWeaponParentOwner->IsPlayer() || !pWeaponParent->GetOwner()->ShouldDraw() || HasDormantOwner() )
		return false; // don't draw if our parent weapon is unheld, or held by a dormant or invisible player

	// <sergiy> 2016/01/05 - there was a bug here, where (at least in replay, possibly in other spectator type situations) the weapon owner would substitute his active weapon with the active weapon of the observer target. 
	//                       This is seemingly done to simplify the code that deals with local player's active weapon (e.g. ironsight and effects rendering): GetLocalPlayer()->GetActiveWeapon(), when in the In-Eye mode, will always return the weapon to use for local effects (the one in the hands of the observer target).
	CBaseCombatWeapon *pParentWeaponPlayerPrimary;
	if ( g_HltvReplaySystem.GetHltvReplayDelay() )
		pParentWeaponPlayerPrimary = pWeaponParentOwner->CBaseCombatCharacter::GetActiveWeapon_Impl(); // the ACTUAL active weapon, not a substitute from another player
	else
		pParentWeaponPlayerPrimary = pWeaponParentOwner->GetActiveWeapon();

	if ( !pParentWeaponPlayerPrimary || pParentWeaponPlayerPrimary != pWeaponParent )
	{
		return false; // don't draw if it's not the primary weapon
	}

	CBasePlayer * player = CBasePlayer::GetLocalPlayer();
	if ( player && 
		 player->IsObserver() &&
		 player->GetObserverMode() == OBS_MODE_IN_EYE &&
		 player->GetObserverTarget() == pWeaponParentOwner &&
		 !input->CAM_IsThirdPerson() &&
		 player->GetObserverInterpState() != 1 )
	{
		return false; // don't draw if we're spectating the parent player owner in first-person
	}

	if ( IsEffectActive(EF_NODRAW) && ( pWeaponParent->m_flNextPrimaryAttack > gpGlobals->curtime || pWeaponParent->m_flNextSecondaryAttack > gpGlobals->curtime ) )
	{
		return false; // only respect nodraw if we also can't fire (presumably deploying)
	}
	
	return true;
}

void CBaseWeaponWorldModel::ApplyCustomMaterialsAndStickers( void )
{
	CBaseCombatWeapon *pWeaponParent = m_hCombatWeaponParent->Get();
	if ( !pWeaponParent )
		return;

	// inherit custom materials
	if ( pWeaponParent->GetCustomMaterialCount() != GetCustomMaterialCount() )
	{
		ClearCustomMaterials();
		for ( int i = 0; i < pWeaponParent->GetCustomMaterialCount(); i++ )
		{
			SetCustomMaterial( pWeaponParent->GetCustomMaterial( i ), i );
		}
		SetAllowFastPath( false );
	}

	// apply stickers
	pWeaponParent->ApplyThirdPersonStickers( this );
}

void CBaseCombatWeapon::UpdateVisibility_Impl( void )
{
	CBaseWeaponWorldModel *pWeaponWorldModel = GetWeaponWorldModel();
	if ( pWeaponWorldModel )
	{
		pWeaponWorldModel->UpdateVisibility();
	}
	BaseClass::UpdateVisibility_Impl();
}

CEconItemView *CBaseCombatWeapon::GetEconItemView( void )
{
	return EntityKinds::dispatch< ^^CBaseCombatWeapon::GetEconItemView_Impl >( this, m_kind );
}

CBaseCombatWeapon::CBaseCombatWeapon()
{
	// Constructor must call this
	// CONSTRUCT_PREDICTABLE( CBaseCombatWeapon );

	// Some default values.  There should be set in the particular weapon classes
	m_fMinRange1		= 65;
	m_fMinRange2		= 65;
	m_fMaxRange1		= 1024;
	m_fMaxRange2		= 1024;

	m_bReloadsSingly	= false;

	// Defaults to zero
	m_nViewModelIndex	= 0;

	m_bFlipViewModel	= false;

	m_iState = WEAPON_NOT_CARRIED;
	m_iOldState = m_iState;
	m_iClip1 = -1;
	m_iClip2 = -1;
	m_iPrimaryAmmoType = -1;
	m_iSecondaryAmmoType = -1;
	m_flWeaponTauntHideTimeout = 0.0f;

	m_iWeaponModule = MODULAR_BODYGROUPS_DEFAULT_NONE_SET;

	m_hWeaponFileInfo = GetInvalidWeaponInfoHandle();

	m_WeaponModelClassification = WEAPON_MODEL_IS_UNCLASSIFIED;
}

//-----------------------------------------------------------------------------
// Purpose: Destructor
//-----------------------------------------------------------------------------
CBaseCombatWeapon::~CBaseCombatWeapon() noexcept
{

	CBaseWeaponWorldModel *pWeaponWorldModel = GetWeaponWorldModel();
	if ( pWeaponWorldModel )
	{
		UTIL_Remove( pWeaponWorldModel );
	}

	// Even though CBaseAnimating calls 'InvalidateMdlCache', it will *NOT* call
	// the virtual CBaseCombatWeapon override. This is because the CBaseAnimating
	// destructor is called AFTER the CBaseCombatWeapon destructor has run, by
	// which time the object has reverted to the base type, so derived virtual
	// overrides are no longer in effect.
	// This matters because otherwise m_pWorldStudioHdr will leak memory!
	InvalidateMdlCache();
}

void CBaseCombatWeapon::Activate_Impl( void )
{
	BaseClass::Activate_Impl();

}

void CBaseCombatWeapon::GiveDefaultAmmo( void )
{
	// If I use clips, set my clips to the default
	if ( UsesClipsForAmmo1() )
	{
		m_iClip1 = GetDefaultClip1();
	}
	else
	{
		SetPrimaryAmmoCount( GetDefaultClip1() );
		m_iClip1 = WEAPON_NOCLIP;
	}
	if ( UsesClipsForAmmo2() )
	{
		m_iClip2 = GetDefaultClip2();
	}
	else
	{
		SetSecondaryAmmoCount( GetDefaultClip2() );
		m_iClip2 = WEAPON_NOCLIP;
	}
}

//-----------------------------------------------------------------------------
// Purpose: Set mode to world model and start falling to the ground
//-----------------------------------------------------------------------------
void CBaseCombatWeapon::Spawn_Impl( void )
{
	Precache();

	SetSolid( SOLID_BBOX );
	m_flNextEmptySoundTime = 0.0f;

	// Weapons won't show up in trace calls if they are being carried...
	RemoveEFlags( EFL_USE_PARTITION_WHEN_NOT_SOLID );

	m_iState = WEAPON_NOT_CARRIED;
	SetGlobalFadeScale( 0.0f );

	// Assume 
	m_nViewModelIndex = 0;

	m_iWeaponModule = MODULAR_BODYGROUPS_DEFAULT_NONE_SET;

	GiveDefaultAmmo();

	VerifyAndSetContextSensitiveWeaponModel();

	// Bloat the box for player pickup
	CollisionProp()->UseTriggerBounds( true, 36 );

	// Use more efficient bbox culling on the client. Otherwise, it'll setup bones for most
	// characters even when they're not in the frustum.
	AddEffects( EF_BONEMERGE_FASTCULL );

	m_iReloadHudHintCount = 0;
	m_iAltFireHudHintCount = 0;
	m_flHudHintMinDisplayTime = 0;
	m_iReloadActivityIndex = ACT_VM_RELOAD;

	m_iNumEmptyAttacks = 0;
	m_iPrimaryReserveAmmoCount = 0;		// amount of reserve ammo. This used to be on the player ( m_iAmmo ) but we're moving it to the weapon.
	m_iSecondaryReserveAmmoCount = 0;	// amount of reserve ammo. This used to be on the player ( m_iAmmo ) but we're moving it to the weapon.

}

//-----------------------------------------------------------------------------
// Purpose: get this game's encryption key for decoding weapon kv files
// Output : virtual const unsigned char
//-----------------------------------------------------------------------------
const unsigned char *CBaseCombatWeapon::GetEncryptionKey( void ) 
{ 
	return g_pGameRules->GetEncryptionKey(); 
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void CBaseCombatWeapon::Precache_Impl( void )
{
	m_iPrimaryAmmoType = m_iSecondaryAmmoType = -1;

	// Add this weapon to the weapon registry, and get our index into it
	// Get weapon data from script file
	m_hWeaponFileInfo = LookupWeaponInfoSlot( GetClassname() );
	if ( m_hWeaponFileInfo != GetInvalidWeaponInfoHandle() )
	{
		// Get the ammo indexes for the ammo's specified in the data file
		if ( GetWpnData().GetPrimaryAmmo( GetEconItemView() )[0] )
		{
			m_iPrimaryAmmoType = GetAmmoDef()->Index( GetWpnData().GetPrimaryAmmo( GetEconItemView() ) );
			if (m_iPrimaryAmmoType == -1)
			{
				Msg("ERROR: Weapon (%s) using undefined primary ammo type (%s)\n",GetClassname(), GetWpnData().GetPrimaryAmmo( GetEconItemView() ) );
			}
		}
		if ( GetWpnData().szAmmo2[0] )
		{
			m_iSecondaryAmmoType = GetAmmoDef()->Index( GetWpnData().szAmmo2 );
			if (m_iSecondaryAmmoType == -1)
			{
				Msg("ERROR: Weapon (%s) using undefined secondary ammo type (%s)\n",GetClassname(),GetWpnData().szAmmo2);
			}

		}
		gWR.LoadWeaponSprites( GetWeaponFileInfoHandle() );
		// Precache models (preload to avoid hitch)
		m_iViewModelIndex = 0;
		m_iWorldModelIndex = 0;
		m_iWorldDroppedModelIndex = 0;
		m_iWeaponModule = MODULAR_BODYGROUPS_DEFAULT_NONE_SET;
		if ( GetViewModel() && GetViewModel()[0] )
		{
			g_pMDLCache->DisableVCollideLoad();
			m_iViewModelIndex = CBaseEntity::PrecacheModel( GetViewModel() );
			g_pMDLCache->EnableVCollideLoad();
		}
		if ( GetWorldModel() && GetWorldModel()[0] )
		{
			m_iWorldModelIndex = CBaseEntity::PrecacheModel( GetWorldModel() );
		}
		if ( GetWorldDroppedModel() && GetWorldDroppedModel()[0] )
		{
			m_iWorldDroppedModelIndex = CBaseEntity::PrecacheModel( GetWorldDroppedModel() );
		}

		// Precache sounds, too
		for ( int i = 0; i < NUM_SHOOT_SOUND_TYPES; ++i )
		{
			const char *shootsound = GetShootSound( i );
			if ( shootsound && shootsound[0] )
			{
				CBaseEntity::PrecacheScriptSound( shootsound );
			}
		}
	}
	else
	{
		// Couldn't read data file, remove myself
		Warning( "Error reading weapon data file for: %s\n", GetClassname() );
	//	Remove( );	//don't remove, this gets released soon!
	}

	const char *pszTracerName = GetTracerType();
	if ( pszTracerName && pszTracerName[0] )
	{
		PrecacheEffect( pszTracerName );
	}

	PrecacheEffect( "ParticleTracer" );
	PrecacheParticleSystem( "weapon_tracers" );
}

//-----------------------------------------------------------------------------
// Purpose: Get my data in the file weapon info array
//-----------------------------------------------------------------------------
const CCSWeaponInfo &CBaseCombatWeapon::GetWpnData( void ) const
{
	return *GetFileWeaponInfoFromHandle( m_hWeaponFileInfo );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
const char *CBaseCombatWeapon::GetViewModel_Impl( int /*viewmodelindex = 0 -- this is ignored in the base class here*/ ) const
{
	return GetWpnData().GetViewModel( GetEconItemView(), (
		( GetOwner() != nullptr && GetOwner()->IsPlayer() ) ? GetOwner()->GetTeamNumber() : 0
		) );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
const char *CBaseCombatWeapon::GetWorldModel_Impl( void ) const
{
	return GetWpnData().GetWorldModel( GetEconItemView(), (
		( GetOwner() != nullptr && GetOwner()->IsPlayer() ) ? GetOwner()->GetTeamNumber() : 0 
		) );
}

const char *CBaseCombatWeapon::GetWorldDroppedModel( void ) const
{
	const char *szWorldDroppedModel = GetWpnData().GetWorldDroppedModel( GetEconItemView(), (
		( GetOwner() != nullptr && GetOwner()->IsPlayer() ) ? GetOwner()->GetTeamNumber() : 0 
		) );

	// world dropped model path is optional, but always built. Make sure the model exists before returning it.
	// (defense-in-depth: also reject an empty string so a dropped weapon never ends up with model index 0 / invisible.)
	if ( szWorldDroppedModel && szWorldDroppedModel[0] )
	{
		MDLHandle_t modelHandle = g_pMDLCache->FindMDL( szWorldDroppedModel );
		if ( !g_pMDLCache->IsErrorModel( modelHandle ) )
			return szWorldDroppedModel;
	}

	return GetWorldModel();
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
const char *CBaseCombatWeapon::GetAnimPrefix( void ) const
{
	return GetWpnData().szAnimationPrefix;
}

//-----------------------------------------------------------------------------
// Purpose: 
// Output : char const
//-----------------------------------------------------------------------------
const char *CBaseCombatWeapon::GetPrintName( void ) const
{
	if ( GetEconItemView( ) )
		return GetEconItemView( )->GetItemDefinition()->GetItemBaseName();
	else
		return GetWpnData().szPrintName;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
bool CBaseCombatWeapon::UsesClipsForAmmo1( void ) const
{
	return ( GetMaxClip1() != WEAPON_NOCLIP );
}

bool CBaseCombatWeapon::IsMeleeWeapon() const
{
	return GetWpnData().m_bMeleeWeapon;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
bool CBaseCombatWeapon::UsesClipsForAmmo2( void ) const
{
	return ( GetMaxClip2() != WEAPON_NOCLIP );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
int CBaseCombatWeapon::GetWeight( void ) const
{
	return GetWpnData().iWeight;
}

//-----------------------------------------------------------------------------
// Purpose: Whether this weapon can be autoswitched to when the player runs out
//			of ammo in their current weapon or they pick this weapon up.
//-----------------------------------------------------------------------------
bool CBaseCombatWeapon::AllowsAutoSwitchTo( void ) const
{
	return GetWpnData().bAutoSwitchTo;
}

//-----------------------------------------------------------------------------
// Purpose: Whether this weapon can be autoswitched away from when the player
//			runs out of ammo in this weapon or picks up another weapon or ammo.
//-----------------------------------------------------------------------------
bool CBaseCombatWeapon::AllowsAutoSwitchFrom( void ) const
{
	return GetWpnData().bAutoSwitchFrom;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
int CBaseCombatWeapon::GetWeaponFlags( void ) const
{
	return GetWpnData().iFlags;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
int CBaseCombatWeapon::GetSlot( void ) const
{
	return GetWpnData().iSlot;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
int CBaseCombatWeapon::GetPosition( void ) const
{
	return GetWpnData().iPosition;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
const char *CBaseCombatWeapon::GetName_Impl( void ) const
{
	return GetWpnData().szClassName;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CHudTexture const *CBaseCombatWeapon::GetSpriteActive( void ) const
{
	return GetWpnData().iconActive;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CHudTexture const *CBaseCombatWeapon::GetSpriteInactive( void ) const
{
	return GetWpnData().iconInactive;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CHudTexture const *CBaseCombatWeapon::GetSpriteAmmo( void ) const
{
	return GetWpnData().iconAmmo;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CHudTexture const *CBaseCombatWeapon::GetSpriteAmmo2( void ) const
{
	return GetWpnData().iconAmmo2;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CHudTexture const *CBaseCombatWeapon::GetSpriteCrosshair( void ) const
{
	return GetWpnData().iconCrosshair;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CHudTexture const *CBaseCombatWeapon::GetSpriteAutoaim( void ) const
{
	return GetWpnData().iconAutoaim;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CHudTexture const *CBaseCombatWeapon::GetSpriteZoomedCrosshair( void ) const
{
	return GetWpnData().iconZoomedCrosshair;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CHudTexture const *CBaseCombatWeapon::GetSpriteZoomedAutoaim( void ) const
{
	return GetWpnData().iconZoomedAutoaim;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
const char *CBaseCombatWeapon::GetShootSound_Impl( int iIndex ) const
{
	return GetWpnData().aShootSounds[ iIndex ];
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
int CBaseCombatWeapon::GetRumbleEffect() const
{
	return GetWpnData().iRumbleEffect;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CBaseCombatCharacter	*CBaseCombatWeapon::GetOwner() const
{
	return ToBaseCombatCharacter( m_hOwner.Get() );
}	

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : BaseCombatCharacter - 
//-----------------------------------------------------------------------------
void CBaseCombatWeapon::SetOwner( CBaseCombatCharacter *owner )
{
	if ( !owner )
	{ 

		// make sure we clear out our HideThink if we have one pending
		SetContextThink( nullptr, 0, HIDEWEAPON_THINK_CONTEXT );
	}

	m_hOwner = owner;
	
	UpdateVisibility();
}

//-----------------------------------------------------------------------------
// Purpose: Return false if this weapon won't let the player switch away from it
//-----------------------------------------------------------------------------
bool CBaseCombatWeapon::IsAllowedToSwitch( void )
{
	return true;
}

//-----------------------------------------------------------------------------
// Purpose: Return true if this weapon can be selected via the weapon selection
//-----------------------------------------------------------------------------
bool CBaseCombatWeapon::CanBeSelected_Impl( void )
{
	if ( !VisibleInWeaponSelection() )
		return false;

	return HasAmmo();
}

//-----------------------------------------------------------------------------
// Purpose: Return true if this weapon has some ammo
//-----------------------------------------------------------------------------
bool CBaseCombatWeapon::HasAmmo( void )
{
	// Weapons with no ammo types can always be selected
	if ( m_iPrimaryAmmoType == -1 && m_iSecondaryAmmoType == -1  )
		return true;
	if ( GetWeaponFlags() & ITEM_FLAG_SELECTONEMPTY )
		return true;

	CBasePlayer *player = ToBasePlayer( GetOwner() );
	if ( !player )
		return false;
	return ( m_iClip1 > 0 || GetReserveAmmoCount( AMMO_POSITION_PRIMARY ) || m_iClip2 > 0 || GetReserveAmmoCount( AMMO_POSITION_SECONDARY ) );
}

//-----------------------------------------------------------------------------
// Purpose: Return true if this weapon should be seen, and hence be selectable, in the weapon selection
//-----------------------------------------------------------------------------
bool CBaseCombatWeapon::VisibleInWeaponSelection( void )
{
	return true;
}

//-----------------------------------------------------------------------------
// Purpose: 
// Output : Returns true on success, false on failure.
//-----------------------------------------------------------------------------
bool CBaseCombatWeapon::HasWeaponIdleTimeElapsed( void )
{
	if ( gpGlobals->curtime > m_flTimeWeaponIdle )
		return true;

	return false;
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : time - 
//-----------------------------------------------------------------------------
void CBaseCombatWeapon::SetWeaponIdleTime( float time )
{
	m_flTimeWeaponIdle = time;
}

//-----------------------------------------------------------------------------
// Purpose: 
// Output : float
//-----------------------------------------------------------------------------
float CBaseCombatWeapon::GetWeaponIdleTime( void )
{
	return m_flTimeWeaponIdle;
}

//-----------------------------------------------------------------------------
// Purpose: Drop/throw the weapon with the given velocity.
//-----------------------------------------------------------------------------
void CBaseCombatWeapon::Drop_Impl( const Vector &vecVelocity )
{
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : *pPicker - 
//-----------------------------------------------------------------------------
void CBaseCombatWeapon::OnPickedUp_Impl( CBaseCombatCharacter *pNewOwner )
{
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : &vecTracerSrc - 
//			&tr - 
//			iTracerType - 
//-----------------------------------------------------------------------------
void CBaseCombatWeapon::MakeTracer_Impl( const Vector &vecTracerSrc, const trace_t &tr, int iTracerType )
{
	CBaseEntity *pOwner = GetOwner();

	if ( pOwner == nullptr )
	{
		BaseClass::MakeTracer_Impl( vecTracerSrc, tr, iTracerType );
		return;
	}

	const char *pszTracerName = GetTracerType();
	if ( !pszTracerName )
	{
		 pszTracerName = "weapon_tracers";
	}

	Vector vNewSrc = vecTracerSrc;
	int iEntIndex = pOwner->entindex();

	if ( g_pGameRules->IsMultiplayer() )
	{
		iEntIndex = entindex();
		CBasePlayer *player = ToBasePlayer( pOwner );
		if ( CBasePlayer::IsLocalPlayer( player ) )
		{
			CBaseEntity *vm = player->GetViewModel();
			if ( vm )
			{
				iEntIndex = vm->entindex();
			}
		}
	}

	int iAttachment = GetTracerAttachment();

	UTIL_ParticleTracer( pszTracerName, vNewSrc, tr.endpos, iEntIndex, iAttachment, true );
}

void CBaseCombatWeapon::GiveTo( CBaseEntity *pOther )
{
	DefaultTouch( pOther );
}

//-----------------------------------------------------------------------------
// Purpose: Default Touch function for player picking up a weapon (not AI)
// Input  : pOther - the entity that touched me
// Output :
//-----------------------------------------------------------------------------
void CBaseCombatWeapon::DefaultTouch_Impl( CBaseEntity *pOther )
{
}

//---------------------------------------------------------
// It's OK for base classes to override this completely 
// without calling up. (sjb)
//---------------------------------------------------------
bool CBaseCombatWeapon::ShouldDisplayAltFireHUDHint()
{
	if( m_iAltFireHudHintCount >= WEAPON_RELOAD_HUD_HINT_COUNT )
		return false;

	if( UsesSecondaryAmmo() && HasSecondaryAmmo() )
	{
		return true;
	}

	if( !UsesSecondaryAmmo() && HasPrimaryAmmo() )
	{
		return true;
	}

	return false;
}

//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
void CBaseCombatWeapon::DisplayAltFireHudHint()
{
}

//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
void CBaseCombatWeapon::RescindAltFireHudHint()
{
}

//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
bool CBaseCombatWeapon::ShouldDisplayReloadHUDHint()
{
	if( m_iReloadHudHintCount >= WEAPON_RELOAD_HUD_HINT_COUNT )
		return false;

	CBaseCombatCharacter *pOwner = GetOwner();

	if( pOwner != nullptr && pOwner->IsPlayer() && UsesClipsForAmmo1() && m_iClip1 < (GetMaxClip1() / 2) )
	{
		// I'm owned by a player, I use clips, I have less then half a clip loaded. Now, does the player have more ammo?
		if ( GetReserveAmmoCount( AMMO_POSITION_PRIMARY ) > 0 ) 
			return true;
	}

	return false;
}
//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
void CBaseCombatWeapon::DisplayReloadHudHint()
{
}
//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
void CBaseCombatWeapon::RescindReloadHudHint()
{
}

void CBaseCombatWeapon::SetPickupTouch( void )
{
}

//-----------------------------------------------------------------------------
// Purpose: Become a child of the owner (MOVETYPE_FOLLOW)
//			disables collisions, touch functions, thinking
// Input  : *pOwner - new owner/operator
//-----------------------------------------------------------------------------
void CBaseCombatWeapon::Equip( CBaseCombatCharacter *pOwner )
{
	// Attach the weapon to an owner
	SetAbsVelocity( vec3_origin );
	RemoveSolidFlags( FSOLID_TRIGGER );
	FollowEntity( pOwner );
	SetOwner( pOwner );
	SetOwnerEntity( pOwner );

	// Break any constraint I might have to the world.
	RemoveEffects( EF_ITEM_BLINK );

	m_flNextPrimaryAttack		= gpGlobals->curtime;
	m_flNextSecondaryAttack		= gpGlobals->curtime;
	SetTouch( nullptr );
	SetThink( nullptr );

	m_flNextPrimaryAttack = gpGlobals->curtime;
	m_flNextSecondaryAttack = gpGlobals->curtime;
	
	VerifyAndSetContextSensitiveWeaponModel();
}

CStudioHdr* CBaseCombatWeapon::OnNewModel_Impl()
{
	ClassifyWeaponModel();
	return BaseClass::OnNewModel_Impl();
}

void CBaseCombatWeapon::ClassifyWeaponModel( void )
{
	// I don't like this either, but the model's aren't tagged in content,
	// nor are they tagged coming in from multiple years of legacy demos in
	// their various forms. Game code pushes new models by raw path all over
	// the place, and I just need a way to verify and set the model as the
	// appropriate kind without doing an expensive string comparison or
	// model loop up by string each time.

	const char *pszModelName = nullptr;
	if ( GetModel() )
		pszModelName = modelinfo->GetModelName(GetModel());

	if ( !pszModelName || pszModelName[0] == 0 )
	{
		m_WeaponModelClassification = WEAPON_MODEL_IS_UNCLASSIFIED;
	}
	else if ( V_stristr( pszModelName, "models/weapons/v_" ) )
	{
		m_WeaponModelClassification = WEAPON_MODEL_IS_VIEWMODEL;
	}
	else if ( V_stristr( pszModelName, "models/weapons/w_" ) )
	{
		if ( V_stristr( pszModelName, "_dropped.mdl" ) )
		{
			m_WeaponModelClassification = WEAPON_MODEL_IS_DROPPEDMODEL;
		}
		else
		{
			m_WeaponModelClassification = WEAPON_MODEL_IS_WORLDMODEL;
		}
	}
	else
	{
		// valid path, just didn't match anything we were looking for.
		m_WeaponModelClassification = WEAPON_MODEL_IS_UNRECOGNIZED;
	}
}

void CBaseCombatWeapon::VerifyAndSetContextSensitiveWeaponModel( void )
{
	// Check that the weapon model is the right kind (viewmodel, worldmodel, etc )
	// Using a fast, non-string comparison check. If it's the wrong type,
	// set the model to the correct version, then update the record so
	// future checks are fast and don't need to continuously re-set the
	// model unnecessarily.

	WeaponModelClassification_t tClassification = GetWeaponModelClassification();

	if ( tClassification == WEAPON_MODEL_IS_UNCLASSIFIED )
	{
		if ( GetOwner() )
		{
			SetModel( GetWorldModel() );
		}
		else
		{
			SetModel( GetWorldDroppedModel() );
		}
	}
	else if ( tClassification == WEAPON_MODEL_IS_VIEWMODEL )
	{
		if ( !GetOwner() )
		{
			SetModel( GetWorldDroppedModel() );
		}
		else if ( GetOwner()->ShouldDraw() )
		{
			SetModel( GetWorldModel() );
		}
	}
}

WeaponModelClassification_t	CBaseCombatWeapon::GetWeaponModelClassification( void )
{
	if ( m_WeaponModelClassification == WEAPON_MODEL_IS_UNCLASSIFIED )
	{
		ClassifyWeaponModel();
	}
	return m_WeaponModelClassification;
}

void CBaseCombatWeapon::SetActivity( Activity act, float duration ) 
{ 	
	int sequence = SelectWeightedSequence( act ); 
	
	// FORCE IDLE on sequences we don't have (which should be many)
	if ( sequence == ACTIVITY_NOT_AVAILABLE )
		sequence = SelectWeightedSequence( ACT_VM_IDLE );

	if ( sequence != ACTIVITY_NOT_AVAILABLE )
	{
		SetSequence( sequence );
		SetActivity( act ); 
		SetCycle( 0 );
		ResetSequenceInfo( );

		if ( duration > 0 )
		{
			// FIXME: does this even make sense in non-shoot animations?
			m_flPlaybackRate = SequenceDuration( sequence ) / duration;
			m_flPlaybackRate = fpmin( m_flPlaybackRate, 12.0f);  // FIXME; magic number!, network encoding range
			contract_assert( IsFinite( m_flPlaybackRate ) );
		}
		else
		{
			m_flPlaybackRate = 1.0;
		}
	}
}

//====================================================================================
// WEAPON CLIENT HANDLING
//====================================================================================
int CBaseCombatWeapon::UpdateClientData( CBasePlayer *pPlayer )
{
	int iNewState = WEAPON_IS_CARRIED_BY_PLAYER;

	if ( pPlayer->GetActiveWeapon() == this || IsAlwaysActive() )
	{
		iNewState = WEAPON_IS_ACTIVE;
	}
	else
	{
		iNewState = WEAPON_IS_CARRIED_BY_PLAYER;
	}

	if ( m_iState != iNewState )
	{
		m_iState = iNewState;
	}
	return 1;
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : index - 
//-----------------------------------------------------------------------------
void CBaseCombatWeapon::SetViewModelIndex( int index )
{
	contract_assert( index >= 0 && index < MAX_VIEWMODELS );
	m_nViewModelIndex = index;
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : iActivity - 
//-----------------------------------------------------------------------------
void CBaseCombatWeapon::SendViewModelAnim_Impl( int nSequence )
{
	if ( !IsPredicted() )
		return;
	
	if ( nSequence < 0 )
		return;

	CBasePlayer *pOwner = ToBasePlayer( GetOwner() );
	
	if ( pOwner == nullptr )
		return;
	
	CBaseViewModel *vm = pOwner->GetViewModel( m_nViewModelIndex );
	
	if ( vm == nullptr )
		return;

	SetViewModel();
	contract_assert( vm->ViewModelIndex() == m_nViewModelIndex );
	vm->SendViewModelMatchingSequence( nSequence );
}

float CBaseCombatWeapon::GetViewModelSequenceDuration()
{
	CBasePlayer *pOwner = ToBasePlayer( GetOwner() );
	if ( pOwner == nullptr )
	{
		contract_assert( false );
		return 0;
	}
	
	CBaseViewModel *vm = pOwner->GetViewModel( m_nViewModelIndex );
	if ( vm == nullptr )
	{
		contract_assert( false );
		return 0;
	}

	SetViewModel();
	contract_assert( vm->ViewModelIndex() == m_nViewModelIndex );
	return vm->SequenceDuration();
}

bool CBaseCombatWeapon::IsViewModelSequenceFinished( void )
{
	// These are not valid activities and always complete immediately
	if ( GetActivity() == ACT_RESET || GetActivity() == ACT_INVALID )
		return true;

	CBasePlayer *pOwner = ToBasePlayer( GetOwner() );
	if ( pOwner == nullptr )
	{
		contract_assert( false );
		return false;
	}
	
	CBaseViewModel *vm = pOwner->GetViewModel( m_nViewModelIndex );
	if ( vm == nullptr )
	{
		contract_assert( false );
		return false;
	}

	return vm->IsSequenceFinished();
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CBaseCombatWeapon::SetViewModel()
{
	CBasePlayer *pOwner = ToBasePlayer( GetOwner() );
	if ( pOwner == nullptr )
		return;
	CBaseViewModel *vm = pOwner->GetViewModel( m_nViewModelIndex );
	if ( vm == nullptr )
		return;
	contract_assert( vm->ViewModelIndex() == m_nViewModelIndex );
	vm->SetWeaponModel( GetViewModel( m_nViewModelIndex ), this );
//#ifndef CLIENT_DLL
//	SetWeaponModules();
//#endif
}

//-----------------------------------------------------------------------------
// Purpose: Set the desired activity for the weapon and its viewmodel counterpart
// Input  : iActivity - activity to play
//-----------------------------------------------------------------------------
bool CBaseCombatWeapon::SendWeaponAnim_Impl( int iActivity )
{
    iActivity = TranslateViewmodelHandActivity( (Activity)iActivity );
	//For now, just set the ideal activity and be done with it
	return SetIdealActivity( (Activity) iActivity );
}

//====================================================================================
// WEAPON SELECTION
//====================================================================================

//-----------------------------------------------------------------------------
// Purpose: Returns true if the weapon currently has ammo or doesn't need ammo
// Output :
//-----------------------------------------------------------------------------
bool CBaseCombatWeapon::HasAnyAmmo( void )
{
	// If I don't use ammo of any kind, I can always fire
	if ( !UsesPrimaryAmmo() && !UsesSecondaryAmmo() )
		return true;

	// Otherwise, I need ammo of either type
	return ( HasPrimaryAmmo() || HasSecondaryAmmo() );
}

//-----------------------------------------------------------------------------
// Purpose: Returns true if the weapon currently has ammo or doesn't need ammo
// Output :
//-----------------------------------------------------------------------------
bool CBaseCombatWeapon::HasPrimaryAmmo_Impl( void )
{
	// If I use a clip, and have some ammo in it, then I have ammo
	if ( UsesClipsForAmmo1() )
	{
		if ( m_iClip1 > 0 )
			return true;
	}

	// Otherwise, I have ammo if I have some in my ammo counts

	if ( GetReserveAmmoCount( AMMO_POSITION_PRIMARY ) > 0 )
		return true;

	return false;
}

//-----------------------------------------------------------------------------
// Purpose: Returns true if the weapon currently has ammo or doesn't need ammo
// Output :
//-----------------------------------------------------------------------------
bool CBaseCombatWeapon::HasSecondaryAmmo( void )
{
	// If I use a clip, and have some ammo in it, then I have ammo
	if ( UsesClipsForAmmo2() )
	{
		if ( m_iClip2 > 0 )
			return true;
	}

	// Otherwise, I have ammo if I have some in my ammo counts
	if ( GetReserveAmmoCount( AMMO_POSITION_SECONDARY ) > 0 )
		return true;
	
	return false;
}

//-----------------------------------------------------------------------------
// Purpose: returns true if the weapon actually uses primary ammo
//-----------------------------------------------------------------------------
bool CBaseCombatWeapon::UsesPrimaryAmmo( void )
{
	if ( m_iPrimaryAmmoType < 0 )
		return false;
	return true;
}

//-----------------------------------------------------------------------------
// Purpose: returns true if the weapon actually uses secondary ammo
//-----------------------------------------------------------------------------
bool CBaseCombatWeapon::UsesSecondaryAmmo( void )
{
	if ( m_iSecondaryAmmoType < 0 )
		return false;
	return true;
}

//-----------------------------------------------------------------------------
// Purpose: Show/hide weapon and corresponding view model if any
// Input  : visible - 
//-----------------------------------------------------------------------------
void CBaseCombatWeapon::SetWeaponVisible( bool visible )
{
	CBaseViewModel *vm = nullptr;

	CBasePlayer *pOwner = ToBasePlayer( GetOwner() );
	if ( pOwner )
	{
		vm = pOwner->GetViewModel( m_nViewModelIndex );
	}

	if ( pOwner )
	{
		AddEffects( EF_NODRAW ); // The combatweapon hides when held by a player. The weaponworldmodel renders instead.
	}
	else
	{
		if ( visible )
		{
			RemoveEffects( EF_NODRAW );
		}
		else
		{
			AddEffects( EF_NODRAW );
		}
	}

	// viewmodel
	if ( vm )
	{
		if ( visible )
		{
			vm->RemoveEffects( EF_NODRAW );
		}
		else
		{
			vm->AddEffects( EF_NODRAW );
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
bool CBaseCombatWeapon::IsWeaponVisible( void )
{
	CBaseViewModel *vm = nullptr;
	CBasePlayer *pOwner = ToBasePlayer( GetOwner() );
	if ( pOwner )
	{
		vm = pOwner->GetViewModel( m_nViewModelIndex );
		if ( vm )
		{
			return !vm->IsDormant() && !vm->IsEffectActive(EF_NODRAW);
		}
	}

	return false;
}

//-----------------------------------------------------------------------------
// Purpose: If the current weapon has more ammo, reload it. Otherwise, switch 
//			to the next best weapon we've got. Returns true if it took any action.
//-----------------------------------------------------------------------------
bool CBaseCombatWeapon::ReloadOrSwitchWeapons( void )
{
	CBasePlayer *pOwner = ToBasePlayer( GetOwner() );
	contract_assert( pOwner );

	m_bFireOnEmpty = false;

	// If we don't have any ammo, switch to the next best weapon
	if ( !HasAnyAmmo() && m_flNextPrimaryAttack < gpGlobals->curtime && m_flNextSecondaryAttack < gpGlobals->curtime )
	{
		// weapon isn't useable, switch.
		if ( ( (GetWeaponFlags() & ITEM_FLAG_NOAUTOSWITCHEMPTY) == false ) && ( g_pGameRules->SwitchToNextBestWeapon( pOwner, this ) ) )
		{
			m_flNextPrimaryAttack = gpGlobals->curtime + 0.3;
			return true;
		}
	}
	else
	{
		// Weapon is useable. Reload if empty and weapon has waited as long as it has to after firing
		if ( UsesClipsForAmmo1() && 
			 (m_iClip1 == 0) && 
			 (GetWeaponFlags() & ITEM_FLAG_NOAUTORELOAD) == false && 
			 m_flNextPrimaryAttack < gpGlobals->curtime && 
			 m_flNextSecondaryAttack < gpGlobals->curtime )
		{
			// if we're successfully reloading, we're done
			if ( Reload() )
			{
				return true;
			}
		}
	}

	return false;
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : *szViewModel - 
//			*szWeaponModel - 
//			iActivity - 
//			*szAnimExt - 
// Output : Returns true on success, false on failure.
//-----------------------------------------------------------------------------
bool CBaseCombatWeapon::DefaultDeploy_Impl( char *szViewModel, char *szWeaponModel, int iActivity, char *szAnimExt )
{
	// Msg( "deploy %s at %f\n", GetClassname(), gpGlobals->curtime );

	// Weapons that don't autoswitch away when they run out of ammo 
	// can still be deployed when they have no ammo.
	if ( !HasAnyAmmo() && AllowsAutoSwitchFrom() )
		return false;

	CBasePlayer *pOwner = ToBasePlayer( GetOwner() );
	if ( pOwner )
	{
		// Dead men deploy no weapons
		if ( pOwner->IsAlive() == false )
			return false;

		pOwner->SetAnimationExtension( szAnimExt );

		SetViewModel();
		SendWeaponAnim( iActivity );

		pOwner->SetNextAttack( gpGlobals->curtime + SequenceDuration() );
	}

	// Can't shoot again until we've finished deploying
	m_flNextPrimaryAttack	= gpGlobals->curtime + SequenceDuration();
	m_flNextSecondaryAttack	= gpGlobals->curtime + SequenceDuration();
	m_flHudHintMinDisplayTime = 0;

	m_bAltFireHudHintDisplayed = false;
	m_bReloadHudHintDisplayed = false;
	m_flHudHintPollTime = gpGlobals->curtime + 5.0f;
	
	SetWeaponVisible( true );

/*

This code is disabled for now, because moving through the weapons in the carousel 
selects and deploys each weapon as you pass it. (sjb)

*/

	SetContextThink( nullptr, 0, HIDEWEAPON_THINK_CONTEXT );

	return true;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
bool CBaseCombatWeapon::Deploy_Impl( )
{
	MDLCACHE_CRITICAL_SECTION();

	return DefaultDeploy( (char*)GetViewModel(), (char*)GetWorldModel(), GetDrawActivity(), (char*)GetAnimPrefix() );
}

Activity CBaseCombatWeapon::GetDrawActivity( void )
{
	CBaseCombatCharacter *pOwner = GetOwner();
	if (pOwner)
	{
		if ( GetReserveAmmoCount( AMMO_POSITION_PRIMARY ) <= 0 && LookupActivity( "ACT_VM_EMPTY_DRAW" ) > 0 )
		{
			return ACT_VM_EMPTY_DRAW;
		}
	}
	return ACT_VM_DRAW;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
bool CBaseCombatWeapon::Holster_Impl( CBaseCombatWeapon *pSwitchingTo )
{ 
	MDLCACHE_CRITICAL_SECTION();

	// cancel any reload in progress.
	m_bInReload = false; 

	// kill any think functions
	SetThink(nullptr);

	// Send holster animation
	SendWeaponAnim( ACT_VM_HOLSTER );

	// Some weapon's don't have holster anims yet, so detect that
	float flSequenceDuration = 0;
	if ( GetActivity() == ACT_VM_HOLSTER )
	{
		flSequenceDuration = SequenceDuration();
	}

	CBaseCombatCharacter *pOwner = GetOwner();
	if (pOwner)
	{
		pOwner->SetNextAttack( gpGlobals->curtime + flSequenceDuration );
	}

	// If we don't have a holster anim, hide immediately to avoid timing issues
	if ( !flSequenceDuration )
	{
		SetWeaponVisible( false );
	}
	else
	{
		// Hide the weapon when the holster animation's finished
		SetContextThink( &CBaseCombatWeapon::HideThink, gpGlobals->curtime + flSequenceDuration, HIDEWEAPON_THINK_CONTEXT );
	}

	// if we were displaying a hud hint, squelch it.
	if (m_flHudHintMinDisplayTime && gpGlobals->curtime < m_flHudHintMinDisplayTime)
	{
		if( m_bAltFireHudHintDisplayed )
			RescindAltFireHudHint();

		if( m_bReloadHudHintDisplayed )
			RescindReloadHudHint();
	}

	return true;
}

	void CBaseCombatWeapon::BoneMergeFastCullBloat_Impl( Vector &localMins, Vector &localMaxs, const Vector &thisEntityMins, const Vector &thisEntityMaxs ) const
	{
		// The default behavior pushes it out by BONEMERGE_FASTCULL_BBOX_EXPAND in all directions, but we can do better
		// since we know the weapon will never point behind him.

		localMaxs.x += 20;	// Leaves some space in front for long weapons.
		
		localMins.y -= 20;	// Fatten it to his left and right since he can rotate that way.
		localMaxs.y += 20;	

		localMaxs.z += 15;	// Leave some space at the top.
	}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CBaseCombatWeapon::HideThink( void )
{
	// Only hide if we're still the active weapon. If we're not the active weapon
	if ( GetOwner() && GetOwner()->GetActiveWeapon() == this )
	{
		SetWeaponVisible( false );
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CBaseCombatWeapon::ItemPreFrame_Impl( void )
{
	MaintainIdealActivity();
}

//====================================================================================
// WEAPON BEHAVIOUR
//====================================================================================
void CBaseCombatWeapon::ItemPostFrame_Impl( void )
{
	CBasePlayer *pOwner = ToBasePlayer( GetOwner() );
	if (!pOwner)
		return;

	//Track the duration of the fire
	//FIXME: Check for IN_ATTACK2 as well?
	//FIXME: What if we're calling ItemBusyFrame?
	m_fFireDuration = ( pOwner->m_nButtons & IN_ATTACK ) ? ( m_fFireDuration + gpGlobals->frametime ) : 0.0f;

	if ( UsesClipsForAmmo1() )
	{
		CheckReload();
	}

	bool bFired = false;

	// Secondary attack has priority
	if ((pOwner->m_nButtons & IN_ATTACK2) && (m_flNextSecondaryAttack <= gpGlobals->curtime))
	{
		if (UsesSecondaryAmmo() && GetReserveAmmoCount( AMMO_POSITION_SECONDARY ) <= 0 )
		{
			if (m_flNextEmptySoundTime < gpGlobals->curtime)
			{
				WeaponSound(EMPTY);
				m_flNextSecondaryAttack = m_flNextEmptySoundTime = gpGlobals->curtime + 0.5;
			}
		}
		else if (pOwner->GetWaterLevel() == WL_Eyes && m_bAltFiresUnderwater == false)
		{
			// This weapon doesn't fire underwater
			WeaponSound(EMPTY);
			m_flNextPrimaryAttack = gpGlobals->curtime + 0.2;
			return;
		}
		else
		{
			// FIXME: This isn't necessarily true if the weapon doesn't have a secondary fire!
			// For instance, the crossbow doesn't have a 'real' secondary fire, but it still 
			// stops the crossbow from firing on the 360 if the player chooses to hold down their
			// zoom button. (sjb) Orange Box 7/25/2007
			bFired = ShouldBlockPrimaryFire();

			SecondaryAttack();

			// Secondary ammo doesn't have a reload animation
			if ( UsesClipsForAmmo2() )
			{
				// reload clip2 if empty
				if (m_iClip2 < 1)
				{
					GiveReserveAmmo( AMMO_POSITION_SECONDARY, -1 );
					m_iClip2 = m_iClip2 + 1;
				}
			}
		}
	}
	
	if ( !bFired && (pOwner->m_nButtons & IN_ATTACK) && (m_flNextPrimaryAttack <= gpGlobals->curtime))
	{
		// Clip empty? Or out of ammo on a no-clip weapon?
		if ( !IsMeleeWeapon() &&  
			(( UsesClipsForAmmo1() && m_iClip1 <= 0) || ( !UsesClipsForAmmo1() && GetReserveAmmoCount( AMMO_POSITION_PRIMARY ) <= 0 )) )
		{
			HandleFireOnEmpty();
		}
		else if (pOwner->GetWaterLevel() == WL_Eyes && m_bFiresUnderwater == false)
		{
			// This weapon doesn't fire underwater
			WeaponSound(EMPTY);
			m_flNextPrimaryAttack = gpGlobals->curtime + 0.2;
			return;
		}
		else
		{
			//NOTENOTE: There is a bug with this code with regards to the way machine guns catch the leading edge trigger
			//			on the player hitting the attack key.  It relies on the gun catching that case in the same frame.
			//			However, because the player can also be doing a secondary attack, the edge trigger may be missed.
			//			We really need to hold onto the edge trigger and only clear the condition when the gun has fired its
			//			first shot.  Right now that's too much of an architecture change -- jdw
			
			// If the firing button was just pressed, or the alt-fire just released, reset the firing time
			if ( ( pOwner->m_afButtonPressed & IN_ATTACK ) || ( pOwner->m_afButtonReleased & IN_ATTACK2 ) || ( pOwner->m_afButtonReleased & IN_ZOOM ) )
			{
				 m_flNextPrimaryAttack = gpGlobals->curtime;
			}

			PrimaryAttack();
			pOwner->SetFiredWeapon( true );
		}
	}

	// -----------------------
	//  Reload pressed / Clip Empty
	// -----------------------
	if ( (pOwner->m_nButtons & IN_RELOAD) && UsesClipsForAmmo1() && !m_bInReload ) 
	{
		// reload when reload is pressed, or if no buttons are down and weapon is empty.
		Reload();
		m_fFireDuration = 0.0f;
	}

	// -----------------------
	//  No buttons down
	// -----------------------
	if (!((pOwner->m_nButtons & IN_ATTACK) || (pOwner->m_nButtons & IN_ATTACK2) || ( pOwner->m_nButtons & IN_ZOOM) || ( CanReload() && pOwner->m_nButtons & IN_RELOAD )))
	{
		// no fire buttons down or reloading
		if ( ( m_bInReload == false ) && !ReloadOrSwitchWeapons() )
		{
			WeaponIdle();
		}
	}
}

void CBaseCombatWeapon::HandleFireOnEmpty()
{
	// If we're already firing on empty, reload if we can
	if ( m_bFireOnEmpty )
	{
		ReloadOrSwitchWeapons();
		m_fFireDuration = 0.0f;
	}
	else
	{
		if (m_flNextEmptySoundTime < gpGlobals->curtime)
		{
			WeaponSound(EMPTY);
			m_flNextEmptySoundTime = gpGlobals->curtime + 0.5;
		}
		m_bFireOnEmpty = true;
	}
}

//-----------------------------------------------------------------------------
// Purpose: Called each frame by the player PostThink, if the player's not ready to attack yet
//-----------------------------------------------------------------------------
void CBaseCombatWeapon::ItemBusyFrame_Impl( void )
{
}

//-----------------------------------------------------------------------------
// Purpose: Base class default for getting bullet type
// Input  :
// Output :
//-----------------------------------------------------------------------------
int CBaseCombatWeapon::GetBulletType( void )
{
	return 0;
}

//-----------------------------------------------------------------------------
// Purpose: Base class default for getting spread
// Input  :
// Output :
//-----------------------------------------------------------------------------
const Vector& CBaseCombatWeapon::GetBulletSpread( void )
{
	static Vector cone = VECTOR_CONE_15DEGREES;
	return cone;
}

//-----------------------------------------------------------------------------
const WeaponProficiencyInfo_t *CBaseCombatWeapon::GetProficiencyValues()
{
	static WeaponProficiencyInfo_t defaultWeaponProficiencyTable[] =
	{
		{ 1.0, 1.0	},
		{ 1.0, 1.0	},
		{ 1.0, 1.0	},
		{ 1.0, 1.0	},
		{ 1.0, 1.0	},
	};

	static_assert( std::size( defaultWeaponProficiencyTable ) == WEAPON_PROFICIENCY_PERFECT + 1 );
	return defaultWeaponProficiencyTable;
}

//-----------------------------------------------------------------------------
// Purpose: Base class default for getting firerate
// Input  :
// Output :
//-----------------------------------------------------------------------------
float CBaseCombatWeapon::GetFireRate( void )
{
	return 0;
}

//-----------------------------------------------------------------------------
// Purpose: Base class default for playing shoot sound
// Input  :
// Output :
//-----------------------------------------------------------------------------
void CBaseCombatWeapon::WeaponSound( WeaponSound_t sound_type, float soundtime /* = 0.0f */ )
{
	// If we have some sounds from the weapon classname.txt file, play a random one of them
	const char *shootsound = GetShootSound( sound_type );
	if ( !shootsound || !shootsound[0] )
		return;

	CSoundParameters params;
	
	if ( !GetParametersForSound( shootsound, params, nullptr ) )
		return;

	if ( params.play_to_owner_only )
	{
		// Am I only to play to my owner?
		if ( GetOwner() && GetOwner()->IsPlayer() )
		{
			CSingleUserRecipientFilter filter( ToBasePlayer( GetOwner() ) );
			if ( IsPredicted() && CBaseEntity::GetPredictionPlayer() )
			{
				filter.UsePredictionRules();
			}
			EmitSound( filter, GetOwner()->entindex(), shootsound, nullptr, soundtime );
		}
	}
	else
	{
		// Play weapon sound from the owner
		if ( GetOwner() )
		{
			CBroadcastRecipientFilter filter;
			EmitSound( filter, GetOwner()->entindex(), shootsound, nullptr, soundtime ); 

		}
		// If no owner play from the weapon (this is used for thrown items)
		else
		{
			CBroadcastRecipientFilter filter;
			EmitSound( filter, entindex(), shootsound, nullptr, soundtime ); 
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose: Stop a sound played by this weapon.
//-----------------------------------------------------------------------------
void CBaseCombatWeapon::StopWeaponSound( WeaponSound_t sound_type )
{
	//if ( IsPredicted() )
	//	return;

	// If we have some sounds from the weapon classname.txt file, play a random one of them
	const char *shootsound = GetShootSound( sound_type );
	if ( !shootsound || !shootsound[0] )
		return;
	
	CSoundParameters params;
	if ( !GetParametersForSound( shootsound, params, nullptr ) )
		return;

	// Am I only to play to my owner?
	if ( params.play_to_owner_only )
	{
		if ( GetOwner() )
		{
			StopSound( GetOwner()->entindex(), shootsound );
		}
	}
	else
	{
		// Play weapon sound from the owner
		if ( GetOwner() )
		{
			StopSound( GetOwner()->entindex(), shootsound );
		}
		// If no owner play from the weapon (this is used for thrown items)
		else
		{
			StopSound( entindex(), shootsound );
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
bool CBaseCombatWeapon::DefaultReload( int iClipSize1, int iClipSize2, int iActivity )
{
	CBaseCombatCharacter *pOwner = GetOwner();
	if (!pOwner)
		return false;

	// If I don't have any spare ammo, I can't reload
	if ( GetReserveAmmoCount( AMMO_POSITION_PRIMARY ) <= 0 )
		return false;

	bool bReload = false;

	// If you don't have clips, then don't try to reload them.
	if ( UsesClipsForAmmo1() )
	{
		// need to reload primary clip?
		int primary	= std::min(iClipSize1 - m_iClip1, GetReserveAmmoCount( AMMO_POSITION_PRIMARY ) );
		if ( primary != 0 )
		{
			bReload = true;
		}
	}

	if ( UsesClipsForAmmo2() )
	{
		// need to reload secondary clip?
		int secondary = std::min(iClipSize2 - m_iClip2, GetReserveAmmoCount( AMMO_POSITION_SECONDARY ) );
		if ( secondary != 0 )
		{
			bReload = true;
		}
	}

	if ( !bReload )
		return false;

	// Play reload
	WeaponSound( RELOAD );
	SendWeaponAnim( iActivity );

	// Play the player's reload animation
	if ( pOwner->IsPlayer() )
	{
		( ( CBasePlayer * )pOwner)->SetAnimation( PLAYER_RELOAD );
	}

	MDLCACHE_CRITICAL_SECTION();
	float flSequenceEndTime = gpGlobals->curtime + SequenceDuration();
	pOwner->SetNextAttack( flSequenceEndTime );
	m_flNextPrimaryAttack = m_flNextSecondaryAttack = flSequenceEndTime;

	m_bInReload = true;

	return true;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
bool CBaseCombatWeapon::Reload_Impl( void )
{
	return DefaultReload( GetMaxClip1(), GetMaxClip2(), m_iReloadActivityIndex );
}

//=========================================================
void CBaseCombatWeapon::WeaponIdle_Impl( void )
{
	//Idle again if we've finished
	if ( HasWeaponIdleTimeElapsed() )
	{
		SendWeaponAnim( ACT_VM_IDLE );
	}
}

//=========================================================
Activity CBaseCombatWeapon::GetPrimaryAttackActivity( void )
{
	return ACT_VM_PRIMARYATTACK;
}

//=========================================================
Activity CBaseCombatWeapon::GetSecondaryAttackActivity( void )
{
	return ACT_VM_SECONDARYATTACK;
}

//-----------------------------------------------------------------------------
// Purpose: Adds in view kick and weapon accuracy degradation effect
//-----------------------------------------------------------------------------
void CBaseCombatWeapon::AddViewKick( void )
{
	//NOTENOTE: By default, weapon will not kick up (defined per weapon)
}

//-----------------------------------------------------------------------------
// Purpose: Get the string to print death notices with
//-----------------------------------------------------------------------------
const char *CBaseCombatWeapon::GetDeathNoticeName( void )
{
	return "GetDeathNoticeName not implemented on client yet";
}

//====================================================================================
// WEAPON RELOAD TYPES
//====================================================================================
void CBaseCombatWeapon::CheckReload( void )
{
	if ( m_bReloadsSingly )
	{
		CBasePlayer *pOwner = ToBasePlayer( GetOwner() );
		if ( !pOwner )
			return;

		if ((m_bInReload) && (m_flNextPrimaryAttack <= gpGlobals->curtime))
		{
			if ( pOwner->m_nButtons & (IN_ATTACK | IN_ATTACK2 | IN_ZOOM ) && m_iClip1 > 0 )
			{
				m_bInReload = false;
				return;
			}

			// If out of ammo end reload
			if ( GetReserveAmmoCount( AMMO_POSITION_PRIMARY ) <=0 )
			{
				FinishReload();
				return;
			}
			// If clip not full reload again
			else if (m_iClip1 < GetMaxClip1())
			{
				// Add them to the clip
				m_iClip1 += 1;
				GiveReserveAmmo( AMMO_POSITION_PRIMARY, - 1 );

				Reload();
				return;
			}
			// Clip full, stop reloading
			else
			{
				FinishReload();
				m_flNextPrimaryAttack	= gpGlobals->curtime;
				m_flNextSecondaryAttack = gpGlobals->curtime;
				return;
			}
		}
	}
	else
	{
		if ( (m_bInReload) && (m_flNextPrimaryAttack <= gpGlobals->curtime))
		{
			FinishReload();
			m_flNextPrimaryAttack	= gpGlobals->curtime;
			m_flNextSecondaryAttack = gpGlobals->curtime;
			m_bInReload = false;
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose: Reload has finished.
//-----------------------------------------------------------------------------
void CBaseCombatWeapon::FinishReload( void )
{
	CBaseCombatCharacter *pOwner = GetOwner();

	if (pOwner)
	{
		// If I use primary clips, reload primary
		if ( UsesClipsForAmmo1() )
		{
			int primary	= std::min( GetMaxClip1() - m_iClip1, GetReserveAmmoCount( AMMO_POSITION_PRIMARY ) );	
			m_iClip1 += primary;
			GiveReserveAmmo( AMMO_POSITION_PRIMARY, -primary );
		}

		// If I use secondary clips, reload secondary
		if ( UsesClipsForAmmo2() )
		{
			int secondary = std::min( GetMaxClip2() - m_iClip2, GetReserveAmmoCount( AMMO_POSITION_SECONDARY ) );
			m_iClip2 += secondary;
			GiveReserveAmmo( AMMO_POSITION_SECONDARY, -secondary );
		}

		if ( m_bReloadsSingly )
		{
			m_bInReload = false;
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose: Abort any reload we have in progress
//-----------------------------------------------------------------------------
void CBaseCombatWeapon::AbortReload( void )
{
	StopWeaponSound( RELOAD ); 
	m_bInReload = false;
}

//-----------------------------------------------------------------------------
// Purpose: Primary fire button attack
//-----------------------------------------------------------------------------
void CBaseCombatWeapon::PrimaryAttack_Impl( void )
{
	// If my clip is empty (and I use clips) start reload
	if ( UsesClipsForAmmo1() && !m_iClip1 ) 
	{
		m_iNumEmptyAttacks++;
		Reload();
		return;
	}

	// Only the player fires this way so we can cast
	CBasePlayer *pPlayer = ToBasePlayer( GetOwner() );

	if (!pPlayer)
	{
		return;
	}

	pPlayer->DoMuzzleFlash();

	SendWeaponAnim( GetPrimaryAttackActivity() );

	// player "shoot" animation
	pPlayer->SetAnimation( PLAYER_ATTACK1 );

	FireBulletsInfo_t info;
	info.m_vecSrc	 = pPlayer->Weapon_ShootPosition( );
	
	info.m_vecDirShooting = pPlayer->GetAutoaimVector( AUTOAIM_SCALE_DEFAULT );

	float flFishtail = GetAccuracyFishtail();
	if ( flFishtail != 0.0f )
	{
		QAngle angShootAngles;
		VectorAngles( info.m_vecDirShooting, angShootAngles );
		angShootAngles.y += flFishtail;
		AngleVectors( angShootAngles, &info.m_vecDirShooting );
	}

	// To make the firing framerate independent, we may have to fire more than one bullet here on low-framerate systems, 
	// especially if the weapon we're firing has a really fast rate of fire.
	info.m_iShots = 0;
	float fireRate = GetFireRate();

	while ( m_flNextPrimaryAttack <= gpGlobals->curtime )
	{
		// MUST call sound before removing a round from the clip of a CMachineGun
		WeaponSound(SINGLE, m_flNextPrimaryAttack);
		m_flNextPrimaryAttack = m_flNextPrimaryAttack + fireRate;
		info.m_iShots++;
		if ( !fireRate )
			break;
	}

	// Make sure we don't fire more than the amount in the clip
	if ( UsesClipsForAmmo1() )
	{
		info.m_iShots = std::min( info.m_iShots, m_iClip1.Get() );
		m_iClip1 -= info.m_iShots;
	}
	else
	{
		info.m_iShots = std::min( info.m_iShots, GetReserveAmmoCount( AMMO_POSITION_PRIMARY ) );
		GiveReserveAmmo( AMMO_POSITION_PRIMARY, -info.m_iShots );
	}

	info.m_flDistance = MAX_TRACE_LENGTH;
	info.m_iAmmoType = m_iPrimaryAmmoType;
	info.m_iTracerFreq = 2;

	//!!!HACKHACK - what does the client want this function for? 
	info.m_vecSpread = pPlayer->GetActiveWeapon()->GetBulletSpread();

	pPlayer->FireBullets( info );

	if (!m_iClip1 && GetReserveAmmoCount( AMMO_POSITION_PRIMARY ) <= 0 )
	{
		// HEV suit - indicate out of ammo condition
		pPlayer->SetSuitUpdate("!HEV_AMO0", false, 0); 
	}

	//Add our view kick in
	AddViewKick();
}

void CBaseCombatWeapon::BaseForceFire( CBaseCombatCharacter *pOperator, CBaseEntity *pTarget )
{
	// Ensure we have enough rounds in the clip
	m_iClip1++;

	// If my clip is empty (and I use clips) start reload
	if ( UsesClipsForAmmo1() && !m_iClip1 ) 
	{
		Reload();
		return;
	}

	pOperator->DoMuzzleFlash();

	SendWeaponAnim( GetPrimaryAttackActivity() );

	// player "shoot" animation
	//pOperator->SetAnimation( PLAYER_ATTACK1 );

	FireBulletsInfo_t info;

	QAngle	angShootDir;
	GetAttachment( LookupAttachment( "muzzle" ), info.m_vecSrc, angShootDir );

	if ( pTarget )
	{
		info.m_vecDirShooting = pTarget->WorldSpaceCenter() - info.m_vecSrc;
		VectorNormalize( info.m_vecDirShooting );
	}
	else
	{
		AngleVectors( angShootDir, &info.m_vecDirShooting );
	}

	// To make the firing framerate independent, we may have to fire more than one bullet here on low-framerate systems, 
	// especially if the weapon we're firing has a really fast rate of fire.
	info.m_iShots = 0;
	float fireRate = GetFireRate();

	while ( m_flNextPrimaryAttack <= gpGlobals->curtime )
	{
		// MUST call sound before removing a round from the clip of a CMachineGun
		WeaponSound(SINGLE, m_flNextPrimaryAttack);
		m_flNextPrimaryAttack = m_flNextPrimaryAttack + fireRate;
		info.m_iShots++;
		if ( !fireRate )
			break;
	}

	// Make sure we don't fire more than the amount in the clip
	if ( UsesClipsForAmmo1() )
	{
		info.m_iShots = Min( info.m_iShots, m_iClip1.Get() );
		m_iClip1 -= info.m_iShots;
	}
	else
	{
		info.m_iShots = Min( info.m_iShots, GetReserveAmmoCount( AMMO_POSITION_PRIMARY ) );
		GiveReserveAmmo( AMMO_POSITION_PRIMARY, -info.m_iShots );
	}

	info.m_flDistance = MAX_TRACE_LENGTH;
	info.m_iAmmoType = m_iPrimaryAmmoType;
	info.m_iTracerFreq = 2;

	//!!!HACKHACK - what does the client want this function for? 
	info.m_vecSpread = GetBulletSpread();

	pOperator->FireBullets( info );
}

//-----------------------------------------------------------------------------
// Purpose: Called every frame to check if the weapon is going through transition animations
//-----------------------------------------------------------------------------
void CBaseCombatWeapon::MaintainIdealActivity( void )
{
	// Must be transitioning
	if ( GetActivity() != ACT_TRANSITION )
		return;

	// Must not be at our ideal already 
	if ( ( GetActivity() == m_IdealActivity ) && ( GetSequence() == m_nIdealSequence ) )
		return;
	
	// Must be finished with the current animation
	if ( IsViewModelSequenceFinished() == false )
		return;

	// Move to the next animation towards our ideal
	SendWeaponAnim( m_IdealActivity );
}

//-----------------------------------------------------------------------------
// Purpose: Sets the ideal activity for the weapon to be in, allowing for transitional animations in between
// Input  : ideal - activity to end up at, ideally
//-----------------------------------------------------------------------------
bool CBaseCombatWeapon::SetIdealActivity( Activity ideal )
{
	MDLCACHE_CRITICAL_SECTION();
	int	idealSequence = SelectWeightedSequence( ideal );

	if ( idealSequence == -1 )
		return false;

	//Take the new activity
	m_IdealActivity	 = ideal;
	m_nIdealSequence = idealSequence;

	//Find the next sequence in the potential chain of sequences leading to our ideal one
	int nextSequence = FindTransitionSequence( GetSequence(), m_nIdealSequence, nullptr );

	// Don't use transitions when we're deploying
	if ( ideal != ACT_VM_DRAW && ideal != ACT_VM_EMPTY_DRAW && IsWeaponVisible() && nextSequence != m_nIdealSequence )
	{
		//Set our activity to the next transitional animation
		SetActivity( ACT_TRANSITION );
		SetSequence( nextSequence );	
		SendViewModelAnim( nextSequence );
	}
	else
	{
		//Set our activity to the ideal
		SetActivity( m_IdealActivity );
		SetSequence( m_nIdealSequence );	
		SendViewModelAnim( m_nIdealSequence );
	}

	//Set the next time the weapon will idle
	SetWeaponIdleTime( gpGlobals->curtime + SequenceDuration() );
	return true;
}

//-----------------------------------------------------------------------------
// Returns information about the various control panels
//-----------------------------------------------------------------------------
void CBaseCombatWeapon::GetControlPanelInfo( int nPanelIndex, const char *&pPanelName )
{
	pPanelName = nullptr;
}

//-----------------------------------------------------------------------------
// Returns information about the various control panels
//-----------------------------------------------------------------------------
void CBaseCombatWeapon::GetControlPanelClassName( int nPanelIndex, const char *&pPanelName )
{
	pPanelName = "vgui_screen";
}

//-----------------------------------------------------------------------------
// Locking a weapon is an exclusive action. If you lock a weapon, that means 
// you are preventing others from doing so for themselves.
//-----------------------------------------------------------------------------
void CBaseCombatWeapon::Lock( float lockTime, CBaseEntity *pLocker )
{
	m_flUnlockTime = gpGlobals->curtime + lockTime;
	m_hLocker.Set( pLocker );
}

//-----------------------------------------------------------------------------
// If I'm still locked for a period of time, tell everyone except the person
// that locked me that I'm not available. 
//-----------------------------------------------------------------------------
bool CBaseCombatWeapon::IsLocked( CBaseEntity *pAsker )
{
	return ( m_flUnlockTime > gpGlobals->curtime && m_hLocker != pAsker );
}

//-----------------------------------------------------------------------------
// Purpose:
// Input  :
// Output :
//-----------------------------------------------------------------------------
Activity CBaseCombatWeapon::ActivityOverride( Activity baseAct, bool *pRequired )
{
	acttable_t *pTable = ActivityList();
	int actCount = ActivityListCount();

	for ( int i = 0; i < actCount; i++, pTable++ )
	{
		if ( baseAct == pTable->baseAct )
		{
			if (pRequired)
			{
				*pRequired = pTable->required;
			}
			return (Activity)pTable->weaponAct;
		}
	}
	return baseAct;
}


CWeaponList g_WeaponList( "CWeaponList" );

std::vector< CBaseCombatWeapon * >& CBaseCombatWeapon::GetWeaponList( void )
{
	return g_WeaponList.m_list;
}

IMPLEMENT_REFLECT_PREDMAP( CBaseCombatWeapon );

// Special hack since we're aliasing the name CBaseCombatWeapon with a macro on the client
IMPLEMENT_NETWORKCLASS_ALIASED( BaseCombatWeapon, DT_BaseCombatWeapon )

//-----------------------------------------------------------------------------
// Purpose: Propagation data for weapons. Only sent when a player's holding it.
//-----------------------------------------------------------------------------
IMPLEMENT_REFLECT_TABLE_IN( CBaseCombatWeapon, DT_LocalActiveWeaponData );
//-----------------------------------------------------------------------------
// Purpose: Propagation data for weapons. Only sent when a player's holding it.
//-----------------------------------------------------------------------------
IMPLEMENT_REFLECT_TABLE_IN( CBaseCombatWeapon, DT_LocalWeaponData );

void RecvProxy_State( const CRecvProxyData *pData, void *pStruct, void *pOut )
{
	*(int *)pOut = pData->m_Value.m_Int;
	( (CBaseEntity*) pStruct )->UpdateVisibility();
}

IMPLEMENT_REFLECT_TABLE( CBaseCombatWeapon, DT_BaseCombatWeapon );

// float CBaseCombatWeapon::GetAttributeFloat( const char* szAttribClassName ) const
// {
// 	return GetWpnData().GetAttributeFloat( szAttribClassName, GetEconItemView() );
// }
// 
// int CBaseCombatWeapon::GetAttributeInt( const char* szAttribClassName ) const
// {
// 	return GetWpnData().GetAttributeInt( szAttribClassName, GetEconItemView() );
// }
// 
// bool CBaseCombatWeapon::GetAttributeBool( const char* szAttribClassName ) const
// {
// 	return GetWpnData().GetAttributeBool( szAttribClassName, GetEconItemView() );
// }

int CBaseCombatWeapon::GetReserveAmmoCount( AmmoPosition_t nAmmoPosition, CBaseCombatCharacter * pForcedOwner/* = NULL*/  )
{
	// LEGACY SUPPORT HERE 
	// Except for exhaustible weapons ( i.e. grenades ) we now store ammo on the weapon and not the player

	bool bForceSetAmmoOnPlayer = pForcedOwner ? true : false;

	CBaseCombatCharacter * pPlayer = pForcedOwner ? pForcedOwner : GetOwner();
	if ( pPlayer )
	{
		int nAmmoType = -1;

		switch ( nAmmoPosition )
		{
		case AMMO_POSITION_PRIMARY: nAmmoType = GetPrimaryAmmoType(); break;
		case AMMO_POSITION_SECONDARY: nAmmoType = GetSecondaryAmmoType(); break;
		}

		if ( nAmmoType > -1 )
		{
			if ( pPlayer->GetAmmoCount( nAmmoType ) || bForceSetAmmoOnPlayer )
				return pPlayer->GetAmmoCount( nAmmoType );
		}
	}
	// /LEGACY
	
	switch( nAmmoPosition ) 
	 { 
		case AMMO_POSITION_PRIMARY: return m_iPrimaryReserveAmmoCount; 
		case AMMO_POSITION_SECONDARY: return m_iSecondaryReserveAmmoCount; 
		default: return -1; 
	 }
}

int CBaseCombatWeapon::SetReserveAmmoCount( AmmoPosition_t nAmmoPosition, int nCount, bool bSuppressSound /* = false */, CBaseCombatCharacter * pForcedOwner/* = NULL*/ )
{
	int iAdd = 0;

	// LEGACY SUPPORT HERE 
	// Except for exhaustible weapons ( i.e. grenades ) we now store ammo on the weapon and not the player

	bool bForceSetAmmoOnPlayer = pForcedOwner ? true : false;
	CBaseCombatCharacter * pPlayer = pForcedOwner ? pForcedOwner : GetOwner();
	if ( pPlayer )
	{
		int nAmmoType = -1;

		switch ( nAmmoPosition )
		{
		case AMMO_POSITION_PRIMARY: nAmmoType = GetPrimaryAmmoType(); break;
		case AMMO_POSITION_SECONDARY: nAmmoType = GetSecondaryAmmoType(); break;
		}

		if ( nAmmoType > -1 )
		{
			// use player ammo if a player entity was passed in or if there already is ammo in this position
			if ( pPlayer->GetAmmoCount( nAmmoType ) || bForceSetAmmoOnPlayer )
			{
				int iMax = GetAmmoDef()->MaxCarry( nAmmoType, pPlayer );
				iAdd = std::min( nCount, iMax - pPlayer->GetAmmoCount( nAmmoType ) );
				int iTotal = std::min( nCount, iMax );

				pPlayer->SetAmmoCount( iTotal, nAmmoType );
				return iAdd;
			}
		}
	}
	// /LEGACY

	iAdd = std::min( nCount, GetReserveAmmoMax( nAmmoPosition ) - GetReserveAmmoCount( nAmmoPosition ) );

	 switch( nAmmoPosition ) 
	 { 
		case AMMO_POSITION_PRIMARY: m_iPrimaryReserveAmmoCount = std::min( nCount, GetReserveAmmoMax( AMMO_POSITION_PRIMARY ) ); break;
		case AMMO_POSITION_SECONDARY: m_iSecondaryReserveAmmoCount = std::min( nCount, GetReserveAmmoMax( AMMO_POSITION_SECONDARY ) ); break;
		default: return 0; 
	 }

	 // Ammo pickup sound
	 if ( !bSuppressSound )
	 {
		 EmitSound( "BaseCombatCharacter.AmmoPickup" );
	 }

	 return iAdd;
}

extern ConVar sv_infinite_ammo;
int CBaseCombatWeapon::GiveReserveAmmo( AmmoPosition_t nAmmoPosition, int nCount, bool bSuppressSound /* = false */, CBaseCombatCharacter * pForcedOwner/* = NULL*/ )
{
	if ( nCount <= 0 )
	{
		if ( sv_infinite_ammo.GetInt() == 2 ) // infinite total ammo but magazine reloads are still required.
			return 0;

		// supress ammo pickup sound when we're depleting ammo
		bSuppressSound = true;
	}

	return SetReserveAmmoCount( nAmmoPosition, GetReserveAmmoCount( nAmmoPosition, pForcedOwner ) + nCount, bSuppressSound, pForcedOwner );
}

int CBaseCombatWeapon::GetReserveAmmoMax( AmmoPosition_t nAmmoPosition ) const
{
	// LEGACY SUPPORT HERE 
	// Except for exhaustible weapons ( i.e. grenades ) we now store ammo on the weapon and not the player
	CBaseCombatCharacter * pPlayer = GetOwner();
	if ( pPlayer )
	{
		int nAmmoType = -1;

		switch ( nAmmoPosition )
		{
		case AMMO_POSITION_PRIMARY: nAmmoType = GetPrimaryAmmoType(); break;
		case AMMO_POSITION_SECONDARY: nAmmoType = GetSecondaryAmmoType(); break;
		}

		if ( nAmmoType > -1 )
		{
			// use player ammo if there already is ammo in this position
			if ( pPlayer->GetAmmoCount( nAmmoType ) )
			{
				return GetAmmoDef()->MaxCarry( nAmmoType, pPlayer );
			}
		}
	}

	switch( nAmmoPosition )
	{
	case AMMO_POSITION_PRIMARY: return GetWpnData().GetPrimaryReserveAmmoMax( GetEconItemView() );
	case AMMO_POSITION_SECONDARY: return GetWpnData().GetSecondaryReserveAmmoMax( GetEconItemView() );
	default: contract_assert( 0 ); return 0;
	}
}

CWeaponList::CWeaponList( char const *name ) : CAutoGameSystem( name )
{
	m_kind = GameSystemKindIds::kind_of< CWeaponList >;
}

// the former virtuals of CBaseCombatWeapon, dispatched over the entity kinds (entity_kinds.cppm)
auto CBaseCombatWeapon::AddViewmodelBob( CBaseViewModel *viewmodel, Vector &origin, QAngle &angles ) -> void
{
	return EntityKinds::dispatch< ^^CBaseCombatWeapon::AddViewmodelBob_Impl >( this, m_kind, viewmodel, origin, angles );
}

auto CBaseCombatWeapon::CalcViewmodelBob(  ) -> float
{
	return EntityKinds::dispatch< ^^CBaseCombatWeapon::CalcViewmodelBob_Impl >( this, m_kind );
}

auto CBaseCombatWeapon::CanBeSelected(  ) -> bool
{
	return EntityKinds::dispatch< ^^CBaseCombatWeapon::CanBeSelected_Impl >( this, m_kind );
}

auto CBaseCombatWeapon::CanDeploy(  ) -> bool
{
	return EntityKinds::dispatch< ^^CBaseCombatWeapon::CanDeploy_Impl >( this, m_kind );
}

auto CBaseCombatWeapon::DefaultDeploy( char *szViewModel, char *szWeaponModel, int iActivity, char *szAnimExt ) -> bool
{
	return EntityKinds::dispatch< ^^CBaseCombatWeapon::DefaultDeploy_Impl >( this, m_kind, szViewModel, szWeaponModel, iActivity, szAnimExt );
}

auto CBaseCombatWeapon::DefaultTouch( CBaseEntity *pOther ) -> void
{
	return EntityKinds::dispatch< ^^CBaseCombatWeapon::DefaultTouch_Impl >( this, m_kind, pOther );
}

auto CBaseCombatWeapon::Deploy(  ) -> bool
{
	return EntityKinds::dispatch< ^^CBaseCombatWeapon::Deploy_Impl >( this, m_kind );
}

auto CBaseCombatWeapon::DrawCrosshair(  ) -> void
{
	return EntityKinds::dispatch< ^^CBaseCombatWeapon::DrawCrosshair_Impl >( this, m_kind );
}

auto CBaseCombatWeapon::Drop( const Vector &vecVelocity ) -> void
{
	return EntityKinds::dispatch< ^^CBaseCombatWeapon::Drop_Impl >( this, m_kind, vecVelocity );
}

auto CBaseCombatWeapon::GetName(  ) const -> char const *
{
	return EntityKinds::dispatch< ^^CBaseCombatWeapon::GetName_Impl >( this, m_kind );
}

auto CBaseCombatWeapon::GetOriginalOwnerXuid(  ) const -> uint64
{
	return EntityKinds::dispatch< ^^CBaseCombatWeapon::GetOriginalOwnerXuid_Impl >( this, m_kind );
}

auto CBaseCombatWeapon::GetShootSound( int iIndex ) const -> char const *
{
	return EntityKinds::dispatch< ^^CBaseCombatWeapon::GetShootSound_Impl >( this, m_kind, iIndex );
}

auto CBaseCombatWeapon::GetViewModel( int viewmodelindex ) const -> const char *
{
	return EntityKinds::dispatch< ^^CBaseCombatWeapon::GetViewModel_Impl >( this, m_kind, viewmodelindex );
}

auto CBaseCombatWeapon::GetWeaponID(  ) const -> int
{
	return EntityKinds::dispatch< ^^CBaseCombatWeapon::GetWeaponID_Impl >( this, m_kind );
}

auto CBaseCombatWeapon::GetWorldModel(  ) const -> const char *
{
	return EntityKinds::dispatch< ^^CBaseCombatWeapon::GetWorldModel_Impl >( this, m_kind );
}

auto CBaseCombatWeapon::HasPrimaryAmmo(  ) -> bool
{
	return EntityKinds::dispatch< ^^CBaseCombatWeapon::HasPrimaryAmmo_Impl >( this, m_kind );
}

auto CBaseCombatWeapon::Holster( CBaseCombatWeapon *pSwitchingTo ) -> bool
{
	return EntityKinds::dispatch< ^^CBaseCombatWeapon::Holster_Impl >( this, m_kind, pSwitchingTo );
}

auto CBaseCombatWeapon::IsPredicted(  ) const -> bool
{
	return EntityKinds::dispatch< ^^CBaseCombatWeapon::IsPredicted_Impl >( this, m_kind );
}

auto CBaseCombatWeapon::IsZoomed(  ) const -> bool
{
	return EntityKinds::dispatch< ^^CBaseCombatWeapon::IsZoomed_Impl >( this, m_kind );
}

auto CBaseCombatWeapon::ItemBusyFrame(  ) -> void
{
	return EntityKinds::dispatch< ^^CBaseCombatWeapon::ItemBusyFrame_Impl >( this, m_kind );
}

auto CBaseCombatWeapon::ItemPostFrame(  ) -> void
{
	return EntityKinds::dispatch< ^^CBaseCombatWeapon::ItemPostFrame_Impl >( this, m_kind );
}

auto CBaseCombatWeapon::ItemPreFrame(  ) -> void
{
	return EntityKinds::dispatch< ^^CBaseCombatWeapon::ItemPreFrame_Impl >( this, m_kind );
}

auto CBaseCombatWeapon::OnFireEvent( CBaseViewModel *pViewModel, const Vector& origin, const QAngle& angles, int event, const char *options ) -> bool
{
	return EntityKinds::dispatch< ^^CBaseCombatWeapon::OnFireEvent_Impl >( this, m_kind, pViewModel, origin, angles, event, options );
}

auto CBaseCombatWeapon::OnPickedUp( CBaseCombatCharacter *pNewOwner ) -> void
{
	return EntityKinds::dispatch< ^^CBaseCombatWeapon::OnPickedUp_Impl >( this, m_kind, pNewOwner );
}

auto CBaseCombatWeapon::PrimaryAttack(  ) -> void
{
	return EntityKinds::dispatch< ^^CBaseCombatWeapon::PrimaryAttack_Impl >( this, m_kind );
}

auto CBaseCombatWeapon::Reload(  ) -> bool
{
	return EntityKinds::dispatch< ^^CBaseCombatWeapon::Reload_Impl >( this, m_kind );
}

auto CBaseCombatWeapon::SecondaryAttack(  ) -> void
{
	return EntityKinds::dispatch< ^^CBaseCombatWeapon::SecondaryAttack_Impl >( this, m_kind );
}

auto CBaseCombatWeapon::SendViewModelAnim( int nSequence ) -> void
{
	return EntityKinds::dispatch< ^^CBaseCombatWeapon::SendViewModelAnim_Impl >( this, m_kind, nSequence );
}

auto CBaseCombatWeapon::SendWeaponAnim( int iActivity ) -> bool
{
	return EntityKinds::dispatch< ^^CBaseCombatWeapon::SendWeaponAnim_Impl >( this, m_kind, iActivity );
}

auto CBaseCombatWeapon::SetOriginalOwnerXuid( uint32 _a0, uint32 _a1 ) -> void
{
	return EntityKinds::dispatch< ^^CBaseCombatWeapon::SetOriginalOwnerXuid_Impl >( this, m_kind, _a0, _a1 );
}

auto CBaseCombatWeapon::WeaponIdle(  ) -> void
{
	return EntityKinds::dispatch< ^^CBaseCombatWeapon::WeaponIdle_Impl >( this, m_kind );
}

