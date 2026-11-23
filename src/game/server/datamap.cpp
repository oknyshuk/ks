// SPDX-License-Identifier: MIT
// Copyright (c) 2026 oknyshuk

module;
#include "isaverestore.h"
#include "networkvar.h"
#include "string_t.h"
#include "eiface.h"
#include "netmessages.h"
#include "responserules/response_types.h"
#include "studio.h"
#include "vphysics_interface.h"
#include "baseentity.h"
#include "datamap.h"
#include "bspfile.h"
#include "dt_utlvector_send.h"
#include "reflect.h"
module ks.server;

import std;
import std.compat;
import ks.core.basetypes;
import ks.core.dbg;
import ks.core.platform;
import ks.platform;
import ks.tier1.reflect_wirevar;
import ks.tier1.strtools;
import :shared_defs;
import :vscript_glue;
import :game_system;
import :weapon_info;
import :entity_list;
import :physics;
import :animating;
import :combat_character;
import :breakable;
import :props;
import :triggers;
import :env;
import :effects;
import :logic;
import :player;
import :gamerules;
import :entity_handle;
import :entity_io;
import :flex;
import :brush;
import :tempent;
import :nav;
import :entity;
import :sharedvar;
import :sound;
import :reflect_fields;
import ks.game.shareddefs;
import :phys_objects;
import ks.tier1.interfaces;
import :cstrike15.Effects.chicken;
import :cstrike15.weapons;
import :cstrike15.gamerules;
import :cstrike15.nav;
import :cstrike15.player;
import :cstrike15.stats;
import :cstrike15.bot.cs_bot;
import :cstrike15.hostage.cs_simple_hostage;
import :functors;
import :cstrike15.bot.bot;
import ks.game.gamemovement;
import ks.game.mapentities_shared;
import ks.core.wchartypes;
import :entity_kinds;

using namespace ::ks::reflect;

//-----------------------------------------------------------------------------
// Purpose: iterates through a typedescript data block, so it can insert key/value data into the block
// Input  : *pObject - pointer to the struct or class the data is to be insterted into
//			*pFields - description of the data
//			iNumFields - number of fields contained in pFields
//			char *szKeyName - name of the variable to look for
//			char *szValue - value to set the variable to
// Output : Returns true if the variable is found and set, false if the key is not found.
//-----------------------------------------------------------------------------
bool ParseKeyvalue( void *pObject, typedescription_t *pFields, int iNumFields, const char *szKeyName, const char *szValue )
{
	int i;
	typedescription_t 	*pField;

	for ( i = 0; i < iNumFields; i++ )
	{
		pField = &pFields[i];

		int fieldOffset = pField->fieldOffset;

		// Check the nested classes, but only if they aren't in array form.
		if ((pField->fieldType == FIELD_EMBEDDED) && (pField->fieldSize == 1))
		{
			for ( datamap_t *dmap = pField->td; dmap != nullptr; dmap = dmap->baseMap )
			{
				void *pEmbeddedObject = (void*)((char*)pObject + fieldOffset);
				if ( ParseKeyvalue( pEmbeddedObject, dmap->dataDesc, dmap->dataNumFields, szKeyName, szValue) )
					return true;
			}
		}

		if ( (pField->flags & FTYPEDESC_KEY) && !stricmp(pField->externalName, szKeyName) )
		{
			switch( pField->fieldType )
			{
			case FIELD_MODELNAME:
			case FIELD_SOUNDNAME:
			case FIELD_STRING:
				(*(string_t *)((char *)pObject + fieldOffset)) = AllocPooledString( szValue );
				return true;

			case FIELD_TIME:
			case FIELD_FLOAT:
				(*(float *)((char *)pObject + fieldOffset)) = std::atof( szValue );
				return true;

			case FIELD_BOOLEAN:
				(*(bool *)((char *)pObject + fieldOffset)) = (bool)(std::atoi( szValue ) != 0);
				return true;

			case FIELD_CHARACTER:
				(*(char *)((char *)pObject + fieldOffset)) = (char)atoi( szValue );
				return true;

			case FIELD_SHORT:
				(*(short *)((char *)pObject + fieldOffset)) = (short)atoi( szValue );
				return true;

			case FIELD_INTEGER:
			case FIELD_TICK:
				(*(int *)((char *)pObject + fieldOffset)) = atoi( szValue );
				return true;

			case FIELD_POSITION_VECTOR:
			case FIELD_VECTOR:
				UTIL_StringToVector( (float *)((char *)pObject + fieldOffset), szValue );
				return true;

			case FIELD_VMATRIX:
			case FIELD_VMATRIX_WORLDSPACE:
				UTIL_StringToFloatArray( (float *)((char *)pObject + fieldOffset), 16, szValue );
				return true;

			case FIELD_MATRIX3X4_WORLDSPACE:
				UTIL_StringToFloatArray( (float *)((char *)pObject + fieldOffset), 12, szValue );
				return true;

			case FIELD_COLOR32:
				V_StringToColor32( (color32 *) ((char *)pObject + fieldOffset), szValue );
				return true;

			case FIELD_CUSTOM:
			{
				SaveRestoreFieldInfo_t fieldInfo =
				{
					(char *)pObject + fieldOffset,
					pObject,
					pField
				};
				pField->pSaveRestoreOps->Parse( fieldInfo, szValue );
				return true;
			}

			default:
			case FIELD_INTERVAL: // Fixme, could write this if needed
			case FIELD_CLASSPTR:
			case FIELD_MODELINDEX:
			case FIELD_MATERIALINDEX:
			case FIELD_EDICT:
				Warning( "Bad field in entity!!\n" );
				contract_assert( false && "Bad field type %d for %s in entity %.16s!!\n" );
				break;
			}
		}
	}

	return false;
}

//-----------------------------------------------------------------------------
// Purpose: iterates through a typedescript data block, so it can insert key/value data into the block
// Input  : *pObject - pointer to the struct or class the data is to be insterted into
//			*pFields - description of the data
//			iNumFields - number of fields contained in pFields
//			char *szKeyName - name of the variable to look for
//			char *szValue - value to set the variable to
// Output : Returns true if the variable is found and set, false if the key is not found.
//-----------------------------------------------------------------------------
bool ExtractKeyvalue( void *pObject, typedescription_t *pFields, int iNumFields, const char *szKeyName, char *szValue, int iMaxLen )
{
	int i;
	typedescription_t 	*pField;

	for ( i = 0; i < iNumFields; i++ )
	{
		pField = &pFields[i];

		int fieldOffset = pField->fieldOffset;

		// Check the nested classes, but only if they aren't in array form.
		if ((pField->fieldType == FIELD_EMBEDDED) && (pField->fieldSize == 1))
		{
			for ( datamap_t *dmap = pField->td; dmap != nullptr; dmap = dmap->baseMap )
			{
				void *pEmbeddedObject = (void*)((char*)pObject + fieldOffset);
				if ( ExtractKeyvalue( pEmbeddedObject, dmap->dataDesc, dmap->dataNumFields, szKeyName, szValue, iMaxLen ) )
					return true;
			}
		}

		if ( (pField->flags & FTYPEDESC_KEY) && !stricmp(pField->externalName, szKeyName) )
		{
			switch( pField->fieldType )
			{
			case FIELD_MODELNAME:
			case FIELD_SOUNDNAME:
			case FIELD_STRING:
				V_strncpy( szValue, ((char *)pObject + fieldOffset), iMaxLen );
				return true;

			case FIELD_TIME:
			case FIELD_FLOAT:
				V_snprintf( szValue, iMaxLen, "%f", (*(float *)((char *)pObject + fieldOffset)) );
				return true;

			case FIELD_BOOLEAN:
				V_snprintf( szValue, iMaxLen, "%d", (*(bool *)((char *)pObject + fieldOffset)) != 0);
				return true;

			case FIELD_CHARACTER:
				V_snprintf( szValue, iMaxLen, "%d", (*(char *)((char *)pObject + fieldOffset)) );
				return true;

			case FIELD_SHORT:
				V_snprintf( szValue, iMaxLen, "%d", (*(short *)((char *)pObject + fieldOffset)) );
				return true;

			case FIELD_INTEGER:
			case FIELD_TICK:
				V_snprintf( szValue, iMaxLen, "%d", (*(int *)((char *)pObject + fieldOffset)) );
				return true;

			case FIELD_POSITION_VECTOR:
			case FIELD_VECTOR:
				V_snprintf( szValue, iMaxLen, "%f %f %f", 
							( (float *)((char *)pObject + fieldOffset) )[0],
					        ( (float *)((char *)pObject + fieldOffset) )[1],
							( (float *)((char *)pObject + fieldOffset) )[2] );
				return true;

			case FIELD_VMATRIX:
			case FIELD_VMATRIX_WORLDSPACE:
				//UTIL_StringToFloatArray( (float *)((char *)pObject + fieldOffset), 16, szValue );
				return false;

			case FIELD_MATRIX3X4_WORLDSPACE:
				//UTIL_StringToFloatArray( (float *)((char *)pObject + fieldOffset), 12, szValue );
				return false;

			case FIELD_COLOR32:
				V_snprintf( szValue, iMaxLen, "%d %d %d %d", 
							( (int *)((char *)pObject + fieldOffset) )[0],
							( (int *)((char *)pObject + fieldOffset) )[1],
							( (int *)((char *)pObject + fieldOffset) )[2],
							( (int *)((char *)pObject + fieldOffset) )[3] );
				return true;

			case FIELD_CUSTOM:
			{
				/*
				SaveRestoreFieldInfo_t fieldInfo =
				{
					(char *)pObject + fieldOffset,
					pObject,
					pField
				};
				pField->pSaveRestoreOps->Parse( fieldInfo, szValue );
				*/
				return false;
			}

			default:
			case FIELD_INTERVAL: // Fixme, could write this if needed
			case FIELD_CLASSPTR:
			case FIELD_MODELINDEX:
			case FIELD_MATERIALINDEX:
			case FIELD_EDICT:
				Warning( "Bad field in entity!!\n" );
				contract_assert( 0 );
				break;
			}
		}
	}

	return false;
}

class CBaseEntity;

using namespace ::ks::reflect;

[[noreturn]] void EntityKindFailure( const char *pszWhat, const char *pszClassname, int nKind )
{
	Error( "entity kind contract violated: %s (entity '%s', kind %d): entities must be made by the entity factory (_CreateEntityTemplate)\n",
		pszWhat, pszClassname, nKind );
	__builtin_trap();
}

// The dispatchers of the former virtuals of the entity classes: each runs the M_Impl of the entity's
// class (ks::closed_set over EntityKinds, entity_kinds.cppm).
datamap_t* CBaseEntity::GetDataDescMap() { return EntityKinds::dispatch< ^^CBaseEntity::GetDataDescMap_Impl >( this, m_kind ); }
ServerClass* CBaseEntity::GetServerClass() { return EntityKinds::dispatch< ^^CBaseEntity::GetServerClass_Impl >( this, m_kind ); }
void CBaseEntity::Spawn() { return EntityKinds::dispatch< ^^CBaseEntity::Spawn_Impl >( this, m_kind ); }
// Entities have no vtable; the interface subobjects must stay at the start of every entity.
static_assert( !std::is_polymorphic_v< CBaseEntity > );
void CBaseEntity::Precache() { return EntityKinds::dispatch< ^^CBaseEntity::Precache_Impl >( this, m_kind ); }
void CBaseEntity::Activate() { return EntityKinds::dispatch< ^^CBaseEntity::Activate_Impl >( this, m_kind ); }
void CBaseEntity::OnRestore() { return EntityKinds::dispatch< ^^CBaseEntity::OnRestore_Impl >( this, m_kind ); }
void CBaseEntity::UpdateOnRemove() { return EntityKinds::dispatch< ^^CBaseEntity::UpdateOnRemove_Impl >( this, m_kind ); }
bool CBaseEntity::CreateVPhysics() { return EntityKinds::dispatch< ^^CBaseEntity::CreateVPhysics_Impl >( this, m_kind ); }
int CBaseEntity::ObjectCaps() { return EntityKinds::dispatch< ^^CBaseEntity::ObjectCaps_Impl >( this, m_kind ); }
int CBaseEntity::DrawDebugTextOverlays() { return EntityKinds::dispatch< ^^CBaseEntity::DrawDebugTextOverlays_Impl >( this, m_kind ); }
int CBaseEntity::UpdateTransmitState() { return EntityKinds::dispatch< ^^CBaseEntity::UpdateTransmitState_Impl >( this, m_kind ); }
int CBaseEntity::ShouldTransmit( const CCheckTransmitInfo *pInfo ) { return EntityKinds::dispatch< ^^CBaseEntity::ShouldTransmit_Impl >( this, m_kind, pInfo ); }
void CBaseEntity::SetTransmit( CCheckTransmitInfo *pInfo, bool bAlways ) { return EntityKinds::dispatch< ^^CBaseEntity::SetTransmit_Impl >( this, m_kind, pInfo, bAlways ); }
bool CBaseEntity::KeyValue( const char *szKeyName, const char *szValue ) { return EntityKinds::dispatch_overload< ^^CBaseEntity, "KeyValue", bool( const char *szKeyName, const char *szValue ) >( this, m_kind, szKeyName, szValue ); }
bool CBaseEntity::KeyValue( const char *szKeyName, float flValue ) { return EntityKinds::dispatch_overload< ^^CBaseEntity, "KeyValue", bool( const char *szKeyName, float flValue ) >( this, m_kind, szKeyName, flValue ); }
bool CBaseEntity::KeyValue( const char *szKeyName, int nValue ) { return EntityKinds::dispatch_overload< ^^CBaseEntity, "KeyValue", bool( const char *szKeyName, int nValue ) >( this, m_kind, szKeyName, nValue ); }
bool CBaseEntity::KeyValue( const char *szKeyName, const Vector &vecValue ) { return EntityKinds::dispatch_overload< ^^CBaseEntity, "KeyValue", bool( const char *szKeyName, const Vector &vecValue ) >( this, m_kind, szKeyName, vecValue ); }
bool CBaseEntity::GetKeyValue( const char *szKeyName, char *szValue, int iMaxLen ) { return EntityKinds::dispatch< ^^CBaseEntity::GetKeyValue_Impl >( this, m_kind, szKeyName, szValue, iMaxLen ); }
Class_T CBaseEntity::Classify() { return EntityKinds::dispatch< ^^CBaseEntity::Classify_Impl >( this, m_kind ); }
void CBaseEntity::TraceAttack( const CTakeDamageInfo &info, const Vector &vecDir, trace_t *ptr ) { return EntityKinds::dispatch< ^^CBaseEntity::TraceAttack_Impl >( this, m_kind, info, vecDir, ptr ); }
int CBaseEntity::OnTakeDamage( const CTakeDamageInfo &info ) { return EntityKinds::dispatch< ^^CBaseEntity::OnTakeDamage_Impl >( this, m_kind, info ); }
int CBaseEntity::TakeHealth( float flHealth, int bitsDamageType ) { return EntityKinds::dispatch< ^^CBaseEntity::TakeHealth_Impl >( this, m_kind, flHealth, bitsDamageType ); }
void CBaseEntity::Event_Killed( const CTakeDamageInfo &info ) { return EntityKinds::dispatch< ^^CBaseEntity::Event_Killed_Impl >( this, m_kind, info ); }
void CBaseEntity::Think() { return EntityKinds::dispatch< ^^CBaseEntity::Think_Impl >( this, m_kind ); }
void CBaseEntity::Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value ) { return EntityKinds::dispatch< ^^CBaseEntity::Use_Impl >( this, m_kind, pActivator, pCaller, useType, value ); }
void CBaseEntity::StartTouch( CBaseEntity *pOther ) { return EntityKinds::dispatch< ^^CBaseEntity::StartTouch_Impl >( this, m_kind, pOther ); }
void CBaseEntity::Touch( CBaseEntity *pOther ) { return EntityKinds::dispatch< ^^CBaseEntity::Touch_Impl >( this, m_kind, pOther ); }
void CBaseEntity::EndTouch( CBaseEntity *pOther ) { return EntityKinds::dispatch< ^^CBaseEntity::EndTouch_Impl >( this, m_kind, pOther ); }
void CBaseEntity::Blocked( CBaseEntity *pOther ) { return EntityKinds::dispatch< ^^CBaseEntity::Blocked_Impl >( this, m_kind, pOther ); }
void CBaseEntity::StartBlocked( CBaseEntity *pOther ) { return EntityKinds::dispatch< ^^CBaseEntity::StartBlocked_Impl >( this, m_kind, pOther ); }
void CBaseEntity::EndBlocked() { return EntityKinds::dispatch< ^^CBaseEntity::EndBlocked_Impl >( this, m_kind ); }
void CBaseEntity::MoveDone() { return EntityKinds::dispatch< ^^CBaseEntity::MoveDone_Impl >( this, m_kind ); }
void CBaseEntity::DrawDebugGeometryOverlays() { return EntityKinds::dispatch< ^^CBaseEntity::DrawDebugGeometryOverlays_Impl >( this, m_kind ); }
void CBaseEntity::SetModel( const char *szModelName ) { return EntityKinds::dispatch< ^^CBaseEntity::SetModel_Impl >( this, m_kind, szModelName ); }
bool CBaseEntity::TestCollision( const Ray_t& ray, unsigned int mask, trace_t& trace ) { return EntityKinds::dispatch< ^^CBaseEntity::TestCollision_Impl >( this, m_kind, ray, mask, trace ); }
bool CBaseEntity::TestHitboxes( const Ray_t &ray, unsigned int fContentsMask, trace_t& tr ) { return EntityKinds::dispatch< ^^CBaseEntity::TestHitboxes_Impl >( this, m_kind, ray, fContentsMask, tr ); }
void CBaseEntity::ComputeWorldSpaceSurroundingBox( Vector *pWorldMins, Vector *pWorldMaxs ) { return EntityKinds::dispatch< ^^CBaseEntity::ComputeWorldSpaceSurroundingBox_Impl >( this, m_kind, pWorldMins, pWorldMaxs ); }
bool CBaseEntity::ShouldCollide( int collisionGroup, int contentsMask ) const { return EntityKinds::dispatch< ^^CBaseEntity::ShouldCollide_Impl >( this, m_kind, collisionGroup, contentsMask ); }
void CBaseEntity::VPhysicsCollision( int index, gamevcollisionevent_t *pEvent ) { return EntityKinds::dispatch< ^^CBaseEntity::VPhysicsCollision_Impl >( this, m_kind, index, pEvent ); }
void CBaseEntity::VPhysicsUpdate( IPhysicsObject *pPhysics ) { return EntityKinds::dispatch< ^^CBaseEntity::VPhysicsUpdate_Impl >( this, m_kind, pPhysics ); }
void CBaseEntity::VPhysicsShadowUpdate( IPhysicsObject *pPhysics ) { return EntityKinds::dispatch< ^^CBaseEntity::VPhysicsShadowUpdate_Impl >( this, m_kind, pPhysics ); }
void CBaseEntity::VPhysicsShadowCollision( int index, gamevcollisionevent_t *pEvent ) { return EntityKinds::dispatch< ^^CBaseEntity::VPhysicsShadowCollision_Impl >( this, m_kind, index, pEvent ); }
int CBaseEntity::VPhysicsGetObjectList( IPhysicsObject **pList, int listMax ) { return EntityKinds::dispatch< ^^CBaseEntity::VPhysicsGetObjectList_Impl >( this, m_kind, pList, listMax ); }
void CBaseEntity::VPhysicsFriction( IPhysicsObject *pObject, float energy, int surfaceProps, int surfacePropsHit ) { return EntityKinds::dispatch< ^^CBaseEntity::VPhysicsFriction_Impl >( this, m_kind, pObject, energy, surfaceProps, surfacePropsHit ); }
void CBaseEntity::VPhysicsDestroyObject() { return EntityKinds::dispatch< ^^CBaseEntity::VPhysicsDestroyObject_Impl >( this, m_kind ); }
bool CBaseEntity::ForceVPhysicsCollide( CBaseEntity *pEntity ) { return EntityKinds::dispatch< ^^CBaseEntity::ForceVPhysicsCollide_Impl >( this, m_kind, pEntity ); }
unsigned int CBaseEntity::PhysicsSolidMaskForEntity() const { return EntityKinds::dispatch< ^^CBaseEntity::PhysicsSolidMaskForEntity_Impl >( this, m_kind ); }
void CBaseEntity::PhysicsSimulate() { return EntityKinds::dispatch< ^^CBaseEntity::PhysicsSimulate_Impl >( this, m_kind ); }
void CBaseEntity::PhysicsTouchTriggers( const Vector *pPrevAbsOrigin ) { return EntityKinds::dispatch< ^^CBaseEntity::PhysicsTouchTriggers_Impl >( this, m_kind, pPrevAbsOrigin ); }
bool CBaseEntity::PhysicsSplash( const Vector &centerPoint, const Vector &normal, float rawSpeed, float scaledSpeed ) { return EntityKinds::dispatch< ^^CBaseEntity::PhysicsSplash_Impl >( this, m_kind, centerPoint, normal, rawSpeed, scaledSpeed ); }
void CBaseEntity::ResolveFlyCollisionCustom( trace_t &trace, Vector &vecVelocity ) { return EntityKinds::dispatch< ^^CBaseEntity::ResolveFlyCollisionCustom_Impl >( this, m_kind, trace, vecVelocity ); }
CBasePlayer * CBaseEntity::HasPhysicsAttacker( float dt ) { return EntityKinds::dispatch< ^^CBaseEntity::HasPhysicsAttacker_Impl >( this, m_kind, dt ); }
bool CBaseEntity::ShouldSavePhysics() { return EntityKinds::dispatch< ^^CBaseEntity::ShouldSavePhysics_Impl >( this, m_kind ); }
void CBaseEntity::Teleport( const Vector *newPosition, const QAngle *newAngles, const Vector *newVelocity, bool bUseSlowHighAccuracyContacts ) { return EntityKinds::dispatch< ^^CBaseEntity::Teleport_Impl >( this, m_kind, newPosition, newAngles, newVelocity, bUseSlowHighAccuracyContacts ); }
void CBaseEntity::ModifyOrAppendCriteria( AI_CriteriaSet& set ) { return EntityKinds::dispatch< ^^CBaseEntity::ModifyOrAppendCriteria_Impl >( this, m_kind, set ); }
ResponseRules::IResponseSystem * CBaseEntity::GetResponseSystem() { return EntityKinds::dispatch< ^^CBaseEntity::GetResponseSystem_Impl >( this, m_kind ); }
const char * CBaseEntity::GetTracerType() { return EntityKinds::dispatch< ^^CBaseEntity::GetTracerType_Impl >( this, m_kind ); }
CBaseEntity * CBaseEntity::GetEnemy() { return EntityKinds::dispatch_overload< ^^CBaseEntity, "GetEnemy", CBaseEntity *() >( this, m_kind ); }
CBaseEntity * CBaseEntity::GetEnemy() const { return EntityKinds::dispatch_overload< ^^CBaseEntity, "GetEnemy", CBaseEntity *() const >( this, m_kind ); }
void CBaseEntity::DispatchResponse( const char *conceptName ) { return EntityKinds::dispatch< ^^CBaseEntity::DispatchResponse_Impl >( this, m_kind, conceptName ); }
void CBaseEntity::ChangeTeam( int iTeamNum ) { return EntityKinds::dispatch< ^^CBaseEntity::ChangeTeam_Impl >( this, m_kind, iTeamNum ); }
int CBaseEntity::BloodColor() { return EntityKinds::dispatch< ^^CBaseEntity::BloodColor_Impl >( this, m_kind ); }
CBaseEntity * CBaseEntity::Respawn() { return EntityKinds::dispatch< ^^CBaseEntity::Respawn_Impl >( this, m_kind ); }
void CBaseEntity::PostConstructor( const char *szClassname ) { return EntityKinds::dispatch< ^^CBaseEntity::PostConstructor_Impl >( this, m_kind, szClassname ); }
bool CBaseEntity::PassesDamageFilter( const CTakeDamageInfo &info ) { return EntityKinds::dispatch< ^^CBaseEntity::PassesDamageFilter_Impl >( this, m_kind, info ); }
void CBaseEntity::NotifySystemEvent( CBaseEntity *pNotify, notify_system_event_t eventType, const notify_system_event_params_t &params ) { return EntityKinds::dispatch< ^^CBaseEntity::NotifySystemEvent_Impl >( this, m_kind, pNotify, eventType, params ); }
void CBaseEntity::MakeTracer( const Vector &vecTracerSrc, const trace_t &tr, int iTracerType ) { return EntityKinds::dispatch< ^^CBaseEntity::MakeTracer_Impl >( this, m_kind, vecTracerSrc, tr, iTracerType ); }
Vector CBaseEntity::GetSmoothedVelocity() { return EntityKinds::dispatch< ^^CBaseEntity::GetSmoothedVelocity_Impl >( this, m_kind ); }
float CBaseEntity::GetDamage() { return EntityKinds::dispatch< ^^CBaseEntity::GetDamage_Impl >( this, m_kind ); }
Vector CBaseEntity::EyePosition() { return EntityKinds::dispatch< ^^CBaseEntity::EyePosition_Impl >( this, m_kind ); }
void CBaseEntity::Event_KilledOther( CBaseEntity *pVictim, const CTakeDamageInfo &info ) { return EntityKinds::dispatch< ^^CBaseEntity::Event_KilledOther_Impl >( this, m_kind, pVictim, info ); }
void CBaseEntity::DoImpactEffect( trace_t &tr, int nDamageType ) { return EntityKinds::dispatch< ^^CBaseEntity::DoImpactEffect_Impl >( this, m_kind, tr, nDamageType ); }
Vector CBaseEntity::BodyTarget( const Vector &posSrc, bool bNoisy ) { return EntityKinds::dispatch< ^^CBaseEntity::BodyTarget_Impl >( this, m_kind, posSrc, bNoisy ); }
void CBaseEntity::SetParent( CBaseEntity* pNewParent, int iAttachment ) { return EntityKinds::dispatch< ^^CBaseEntity::SetParent_Impl >( this, m_kind, pNewParent, iAttachment ); }
int CBaseEntity::RequiredEdictIndex() { return EntityKinds::dispatch< ^^CBaseEntity::RequiredEdictIndex_Impl >( this, m_kind ); }
CStudioHdr* CBaseEntity::OnNewModel() { return EntityKinds::dispatch< ^^CBaseEntity::OnNewModel_Impl >( this, m_kind ); }
void CBaseEntity::OnEntityEvent( EntityEvent_t event, void *pEventData ) { return EntityKinds::dispatch< ^^CBaseEntity::OnEntityEvent_Impl >( this, m_kind, event, pEventData ); }
bool CBaseEntity::OnControls( CBaseEntity *pControls ) { return EntityKinds::dispatch< ^^CBaseEntity::OnControls_Impl >( this, m_kind, pControls ); }
bool CBaseEntity::IsViewable() { return EntityKinds::dispatch< ^^CBaseEntity::IsViewable_Impl >( this, m_kind ); }
bool CBaseEntity::IsTriggered( CBaseEntity *pActivator ) { return EntityKinds::dispatch< ^^CBaseEntity::IsTriggered_Impl >( this, m_kind, pActivator ); }
bool CBaseEntity::IsNetClient() const { return EntityKinds::dispatch< ^^CBaseEntity::IsNetClient_Impl >( this, m_kind ); }
bool CBaseEntity::IsMoving() { return EntityKinds::dispatch< ^^CBaseEntity::IsMoving_Impl >( this, m_kind ); }
void CBaseEntity::ImpactTrace( trace_t *pTrace, int iDamageType, const char *pCustomImpactName ) { return EntityKinds::dispatch< ^^CBaseEntity::ImpactTrace_Impl >( this, m_kind, pTrace, iDamageType, pCustomImpactName ); }
void CBaseEntity::GetGroundVelocityToApply( Vector &vecGroundVel ) { return EntityKinds::dispatch< ^^CBaseEntity::GetGroundVelocityToApply_Impl >( this, m_kind, vecGroundVel ); }
float CBaseEntity::GetDelay() { return EntityKinds::dispatch< ^^CBaseEntity::GetDelay_Impl >( this, m_kind ); }
bool CBaseEntity::FVisible( CBaseEntity *pEntity, int traceMask, CBaseEntity **ppBlocker ) { return EntityKinds::dispatch_overload< ^^CBaseEntity, "FVisible", bool( CBaseEntity *pEntity, int traceMask, CBaseEntity **ppBlocker ) >( this, m_kind, pEntity, traceMask, ppBlocker ); }
bool CBaseEntity::FVisible( const Vector &vecTarget, int traceMask, CBaseEntity **ppBlocker ) { return EntityKinds::dispatch_overload< ^^CBaseEntity, "FVisible", bool( const Vector &vecTarget, int traceMask, CBaseEntity **ppBlocker ) >( this, m_kind, vecTarget, traceMask, ppBlocker ); }
void CBaseEntity::DecalTrace( trace_t *pTrace, char const *decalName ) { return EntityKinds::dispatch< ^^CBaseEntity::DecalTrace_Impl >( this, m_kind, pTrace, decalName ); }
const Vector& CBaseEntity::WorldSpaceCenter() const { return EntityKinds::dispatch< ^^CBaseEntity::WorldSpaceCenter_Impl >( this, m_kind ); }
void CBaseEntity::SetHealth( int amt ) { return EntityKinds::dispatch< ^^CBaseEntity::SetHealth_Impl >( this, m_kind, amt ); }
void CBaseEntity::SetDamage( float flDamage ) { return EntityKinds::dispatch< ^^CBaseEntity::SetDamage_Impl >( this, m_kind, flDamage ); }
bool CBaseEntity::SUB_AllowedToFade() { return EntityKinds::dispatch< ^^CBaseEntity::SUB_AllowedToFade_Impl >( this, m_kind ); }
void CBaseEntity::RunVScripts() { return EntityKinds::dispatch< ^^CBaseEntity::RunVScripts_Impl >( this, m_kind ); }
void CBaseEntity::PostClientActive() { return EntityKinds::dispatch< ^^CBaseEntity::PostClientActive_Impl >( this, m_kind ); }
CBaseCombatWeapon * CBaseEntity::MyCombatWeaponPointer() { return EntityKinds::dispatch< ^^CBaseEntity::MyCombatWeaponPointer_Impl >( this, m_kind ); }
CBaseCombatCharacter * CBaseEntity::MyCombatCharacterPointer() { return EntityKinds::dispatch< ^^CBaseEntity::MyCombatCharacterPointer_Impl >( this, m_kind ); }
const QAngle & CBaseEntity::LocalEyeAngles() { return EntityKinds::dispatch< ^^CBaseEntity::LocalEyeAngles_Impl >( this, m_kind ); }
bool CBaseEntity::IsPlayer() const { return EntityKinds::dispatch< ^^CBaseEntity::IsPlayer_Impl >( this, m_kind ); }
bool CBaseEntity::IsLockedByMaster() { return EntityKinds::dispatch< ^^CBaseEntity::IsLockedByMaster_Impl >( this, m_kind ); }
bool CBaseEntity::IsBaseTrain() const { return EntityKinds::dispatch< ^^CBaseEntity::IsBaseTrain_Impl >( this, m_kind ); }
bool CBaseEntity::IsBaseCombatWeapon() const { return EntityKinds::dispatch< ^^CBaseEntity::IsBaseCombatWeapon_Impl >( this, m_kind ); }
void CBaseEntity::GetVelocity( Vector *vVelocity, AngularImpulse *vAngVelocity ) { return EntityKinds::dispatch< ^^CBaseEntity::GetVelocity_Impl >( this, m_kind, vVelocity, vAngVelocity ); }
Vector CBaseEntity::GetStepOrigin() const { return EntityKinds::dispatch< ^^CBaseEntity::GetStepOrigin_Impl >( this, m_kind ); }
QAngle CBaseEntity::GetStepAngles() const { return EntityKinds::dispatch< ^^CBaseEntity::GetStepAngles_Impl >( this, m_kind ); }
const char * CBaseEntity::GetPlayerName() const { return EntityKinds::dispatch< ^^CBaseEntity::GetPlayerName_Impl >( this, m_kind ); }
CBaseAnimatingOverlay * CBaseEntity::GetBaseAnimatingOverlay() { return EntityKinds::dispatch< ^^CBaseEntity::GetBaseAnimatingOverlay_Impl >( this, m_kind ); }
CBaseAnimating* CBaseEntity::GetBaseAnimating() { return EntityKinds::dispatch< ^^CBaseEntity::GetBaseAnimating_Impl >( this, m_kind ); }
float CBaseEntity::GetAutoAimRadius() { return EntityKinds::dispatch< ^^CBaseEntity::GetAutoAimRadius_Impl >( this, m_kind ); }
const QAngle & CBaseEntity::EyeAngles() { return EntityKinds::dispatch< ^^CBaseEntity::EyeAngles_Impl >( this, m_kind ); }
char const * CBaseEntity::DamageDecal( int bitsDamageType, int gameMaterial ) { return EntityKinds::dispatch< ^^CBaseEntity::DamageDecal_Impl >( this, m_kind, bitsDamageType, gameMaterial ); }
void CBaseEntity::Splash() { return EntityKinds::dispatch< ^^CBaseEntity::Splash_Impl >( this, m_kind ); }
int CBaseCombatWeapon::GetWeaponID() const { return EntityKinds::dispatch< ^^CBaseCombatWeapon::GetWeaponID_Impl >( this, m_kind ); }
const CEconItemView* CBaseCombatWeapon::GetEconItemView() const { return EntityKinds::dispatch_overload< ^^CBaseCombatWeapon, "GetEconItemView", const CEconItemView*() const >( this, m_kind ); }
CEconItemView* CBaseCombatWeapon::GetEconItemView() { return EntityKinds::dispatch_overload< ^^CBaseCombatWeapon, "GetEconItemView", CEconItemView*() >( this, m_kind ); }
uint64 CBaseCombatWeapon::GetOriginalOwnerXuid() const { return EntityKinds::dispatch< ^^CBaseCombatWeapon::GetOriginalOwnerXuid_Impl >( this, m_kind ); }
void CBaseCombatWeapon::SetOriginalOwnerXuid( uint32 a0, uint32 a1 ) { return EntityKinds::dispatch< ^^CBaseCombatWeapon::SetOriginalOwnerXuid_Impl >( this, m_kind, a0, a1 ); }
bool CBaseCombatWeapon::IsPredicted() const { return EntityKinds::dispatch< ^^CBaseCombatWeapon::IsPredicted_Impl >( this, m_kind ); }
void CBaseCombatWeapon::Drop( const Vector &vecVelocity ) { return EntityKinds::dispatch< ^^CBaseCombatWeapon::Drop_Impl >( this, m_kind, vecVelocity ); }
int CBaseCombatWeapon::UpdateClientData( CBasePlayer *pPlayer ) { return EntityKinds::dispatch< ^^CBaseCombatWeapon::UpdateClientData_Impl >( this, m_kind, pPlayer ); }
bool CBaseCombatWeapon::CanBeSelected() { return EntityKinds::dispatch< ^^CBaseCombatWeapon::CanBeSelected_Impl >( this, m_kind ); }
void CBaseCombatWeapon::DefaultTouch( CBaseEntity *pOther ) { return EntityKinds::dispatch< ^^CBaseCombatWeapon::DefaultTouch_Impl >( this, m_kind, pOther ); }
bool CBaseCombatWeapon::SendWeaponAnim( int iActivity ) { return EntityKinds::dispatch< ^^CBaseCombatWeapon::SendWeaponAnim_Impl >( this, m_kind, iActivity ); }
void CBaseCombatWeapon::SendViewModelAnim( int nSequence ) { return EntityKinds::dispatch< ^^CBaseCombatWeapon::SendViewModelAnim_Impl >( this, m_kind, nSequence ); }
bool CBaseCombatWeapon::HasPrimaryAmmo() { return EntityKinds::dispatch< ^^CBaseCombatWeapon::HasPrimaryAmmo_Impl >( this, m_kind ); }
bool CBaseCombatWeapon::DefaultDeploy( char *szViewModel, char *szWeaponModel, int iActivity, char *szAnimExt ) { return EntityKinds::dispatch< ^^CBaseCombatWeapon::DefaultDeploy_Impl >( this, m_kind, szViewModel, szWeaponModel, iActivity, szAnimExt ); }
bool CBaseCombatWeapon::CanDeploy() { return EntityKinds::dispatch< ^^CBaseCombatWeapon::CanDeploy_Impl >( this, m_kind ); }
bool CBaseCombatWeapon::Deploy() { return EntityKinds::dispatch< ^^CBaseCombatWeapon::Deploy_Impl >( this, m_kind ); }
bool CBaseCombatWeapon::Holster( CBaseCombatWeapon *pSwitchingTo ) { return EntityKinds::dispatch< ^^CBaseCombatWeapon::Holster_Impl >( this, m_kind, pSwitchingTo ); }
void CBaseCombatWeapon::ItemPreFrame() { return EntityKinds::dispatch< ^^CBaseCombatWeapon::ItemPreFrame_Impl >( this, m_kind ); }
void CBaseCombatWeapon::ItemPostFrame() { return EntityKinds::dispatch< ^^CBaseCombatWeapon::ItemPostFrame_Impl >( this, m_kind ); }
void CBaseCombatWeapon::ItemBusyFrame() { return EntityKinds::dispatch< ^^CBaseCombatWeapon::ItemBusyFrame_Impl >( this, m_kind ); }
void CBaseCombatWeapon::WeaponIdle() { return EntityKinds::dispatch< ^^CBaseCombatWeapon::WeaponIdle_Impl >( this, m_kind ); }
bool CBaseCombatWeapon::IsZoomed() const { return EntityKinds::dispatch< ^^CBaseCombatWeapon::IsZoomed_Impl >( this, m_kind ); }
bool CBaseCombatWeapon::Reload() { return EntityKinds::dispatch< ^^CBaseCombatWeapon::Reload_Impl >( this, m_kind ); }
void CBaseCombatWeapon::PrimaryAttack() { return EntityKinds::dispatch< ^^CBaseCombatWeapon::PrimaryAttack_Impl >( this, m_kind ); }
void CBaseCombatWeapon::SecondaryAttack() { return EntityKinds::dispatch< ^^CBaseCombatWeapon::SecondaryAttack_Impl >( this, m_kind ); }
float CBaseCombatWeapon::GetDefaultAnimSpeed() { return EntityKinds::dispatch< ^^CBaseCombatWeapon::GetDefaultAnimSpeed_Impl >( this, m_kind ); }
const Vector& CBaseCombatWeapon::GetBulletSpread() { return EntityKinds::dispatch_overload< ^^CBaseCombatWeapon, "GetBulletSpread", const Vector&() >( this, m_kind ); }
Vector CBaseCombatWeapon::GetBulletSpread( WeaponProficiency_t proficiency ) { return EntityKinds::dispatch_overload< ^^CBaseCombatWeapon, "GetBulletSpread", Vector( WeaponProficiency_t proficiency ) >( this, m_kind, proficiency ); }
void CBaseCombatWeapon::OnPickedUp( CBaseCombatCharacter *pNewOwner ) { return EntityKinds::dispatch< ^^CBaseCombatWeapon::OnPickedUp_Impl >( this, m_kind, pNewOwner ); }
void CBaseCombatWeapon::AddViewmodelBob( CBaseViewModel *viewmodel, Vector &origin, QAngle &angles ) { return EntityKinds::dispatch< ^^CBaseCombatWeapon::AddViewmodelBob_Impl >( this, m_kind, viewmodel, origin, angles ); }
float CBaseCombatWeapon::CalcViewmodelBob() { return EntityKinds::dispatch< ^^CBaseCombatWeapon::CalcViewmodelBob_Impl >( this, m_kind ); }
void CBaseCombatWeapon::GetControlPanelInfo( int nPanelIndex, const char *&pPanelName ) { return EntityKinds::dispatch< ^^CBaseCombatWeapon::GetControlPanelInfo_Impl >( this, m_kind, nPanelIndex, pPanelName ); }
const char * CBaseCombatWeapon::GetViewModel( int viewmodelindex ) const { return EntityKinds::dispatch< ^^CBaseCombatWeapon::GetViewModel_Impl >( this, m_kind, viewmodelindex ); }
const char * CBaseCombatWeapon::GetWorldModel() const { return EntityKinds::dispatch< ^^CBaseCombatWeapon::GetWorldModel_Impl >( this, m_kind ); }
bool CBaseCombatWeapon::AllowsAutoSwitchFrom() const { return EntityKinds::dispatch< ^^CBaseCombatWeapon::AllowsAutoSwitchFrom_Impl >( this, m_kind ); }
char const * CBaseCombatWeapon::GetName() const { return EntityKinds::dispatch< ^^CBaseCombatWeapon::GetName_Impl >( this, m_kind ); }
char const * CBaseCombatWeapon::GetShootSound( int iIndex ) const { return EntityKinds::dispatch< ^^CBaseCombatWeapon::GetShootSound_Impl >( this, m_kind, iIndex ); }
const unsigned char * CBaseCombatWeapon::GetEncryptionKey() { return EntityKinds::dispatch< ^^CBaseCombatWeapon::GetEncryptionKey_Impl >( this, m_kind ); }
void CBaseCombatWeapon::Materialize() { return EntityKinds::dispatch< ^^CBaseCombatWeapon::Materialize_Impl >( this, m_kind ); }
void CBaseCombatWeapon::CheckRespawn() { return EntityKinds::dispatch< ^^CBaseCombatWeapon::CheckRespawn_Impl >( this, m_kind ); }
int CBaseCombatWeapon::CapabilitiesGet() { return EntityKinds::dispatch< ^^CBaseCombatWeapon::CapabilitiesGet_Impl >( this, m_kind ); }
void CBaseCombatWeapon::Operator_HandleAnimEvent( animevent_t *pEvent, CBaseCombatCharacter *pOperator ) { return EntityKinds::dispatch< ^^CBaseCombatWeapon::Operator_HandleAnimEvent_Impl >( this, m_kind, pEvent, pOperator ); }
void CBaseAnimating::StudioFrameAdvance() { return EntityKinds::dispatch< ^^CBaseAnimating::StudioFrameAdvance_Impl >( this, m_kind ); }
float CBaseAnimating::GetLayerSequenceCycleRate( CAnimationLayer *pLayer, int iSequence ) { return EntityKinds::dispatch< ^^CBaseAnimating::GetLayerSequenceCycleRate_Impl >( this, m_kind, pLayer, iSequence ); }
bool CBaseAnimating::IsRagdoll() { return EntityKinds::dispatch< ^^CBaseAnimating::IsRagdoll_Impl >( this, m_kind ); }
void CBaseAnimating::GetSkeleton( CStudioHdr *pStudioHdr, BoneVector pos[], BoneQuaternionAligned q[], int boneMask ) { return EntityKinds::dispatch< ^^CBaseAnimating::GetSkeleton_Impl >( this, m_kind, pStudioHdr, pos, q, boneMask ); }
void CBaseAnimating::SetupBones( matrix3x4a_t *pBoneToWorld, int boneMask ) { return EntityKinds::dispatch< ^^CBaseAnimating::SetupBones_Impl >( this, m_kind, pBoneToWorld, boneMask ); }
void CBaseAnimating::DispatchAnimEvents( CBaseAnimating *eventHandler ) { return EntityKinds::dispatch< ^^CBaseAnimating::DispatchAnimEvents_Impl >( this, m_kind, eventHandler ); }
void CBaseAnimating::HandleAnimEvent( animevent_t *pEvent ) { return EntityKinds::dispatch< ^^CBaseAnimating::HandleAnimEvent_Impl >( this, m_kind, pEvent ); }
bool CBaseAnimating::IsViewModel() const { return EntityKinds::dispatch< ^^CBaseAnimating::IsViewModel_Impl >( this, m_kind ); }
void CBaseAnimating::Ignite( float flFlameLifetime, bool bNPCOnly, float flSize, bool bCalledByLevelDesigner ) { return EntityKinds::dispatch< ^^CBaseAnimating::Ignite_Impl >( this, m_kind, flFlameLifetime, bNPCOnly, flSize, bCalledByLevelDesigner ); }
void CBaseAnimating::Freeze( float flFreezeAmount, CBaseEntity *pFreezer, Ray_t *pFreezeRay ) { return EntityKinds::dispatch< ^^CBaseAnimating::Freeze_Impl >( this, m_kind, flFreezeAmount, pFreezer, pFreezeRay ); }
void CBaseAnimating::SetLightingOriginRelative( CBaseEntity *pLightingOriginRelative ) { return EntityKinds::dispatch< ^^CBaseAnimating::SetLightingOriginRelative_Impl >( this, m_kind, pLightingOriginRelative ); }
bool CBaseAnimatingOverlay::UpdateDispatchLayer( CAnimationLayer *pLayer, CStudioHdr *pWeaponStudioHdr, int iSequence ) { return EntityKinds::dispatch< ^^CBaseAnimatingOverlay::UpdateDispatchLayer_Impl >( this, m_kind, pLayer, pWeaponStudioHdr, iSequence ); }
void CBaseFlex::ProcessSceneEvents() { return EntityKinds::dispatch< ^^CBaseFlex::ProcessSceneEvents_Impl >( this, m_kind ); }
const impactdamagetable_t & CBaseCombatCharacter::GetPhysicsImpactDamageTable() { return EntityKinds::dispatch< ^^CBaseCombatCharacter::GetPhysicsImpactDamageTable_Impl >( this, m_kind ); }
QAngle CBaseCombatCharacter::BodyAngles() { return EntityKinds::dispatch< ^^CBaseCombatCharacter::BodyAngles_Impl >( this, m_kind ); }
bool CBaseCombatCharacter::Weapon_CanUse( CBaseCombatWeapon *pWeapon ) { return EntityKinds::dispatch< ^^CBaseCombatCharacter::Weapon_CanUse_Impl >( this, m_kind, pWeapon ); }
void CBaseCombatCharacter::Weapon_Equip( CBaseCombatWeapon *pWeapon ) { return EntityKinds::dispatch< ^^CBaseCombatCharacter::Weapon_Equip_Impl >( this, m_kind, pWeapon ); }
void CBaseCombatCharacter::Weapon_Drop( CBaseCombatWeapon *pWeapon, const Vector *pvecTarget, const Vector *pVelocity ) { return EntityKinds::dispatch< ^^CBaseCombatCharacter::Weapon_Drop_Impl >( this, m_kind, pWeapon, pvecTarget, pVelocity ); }
bool CBaseCombatCharacter::Weapon_Switch( CBaseCombatWeapon *pWeapon, int viewmodelindex ) { return EntityKinds::dispatch< ^^CBaseCombatCharacter::Weapon_Switch_Impl >( this, m_kind, pWeapon, viewmodelindex ); }
Vector CBaseCombatCharacter::Weapon_ShootPosition() { return EntityKinds::dispatch< ^^CBaseCombatCharacter::Weapon_ShootPosition_Impl >( this, m_kind ); }
bool CBaseCombatCharacter::Weapon_CanSwitchTo( CBaseCombatWeapon *pWeapon ) { return EntityKinds::dispatch< ^^CBaseCombatCharacter::Weapon_CanSwitchTo_Impl >( this, m_kind, pWeapon ); }
bool CBaseCombatCharacter::ShouldPickupItemSilently( CBaseCombatCharacter *pNewOwner ) { return EntityKinds::dispatch< ^^CBaseCombatCharacter::ShouldPickupItemSilently_Impl >( this, m_kind, pNewOwner ); }
bool CBaseCombatCharacter::RemovePlayerItem( CBaseCombatWeapon *pItem ) { return EntityKinds::dispatch< ^^CBaseCombatCharacter::RemovePlayerItem_Impl >( this, m_kind, pItem ); }
int CBaseCombatCharacter::OnTakeDamage_Alive( const CTakeDamageInfo &info ) { return EntityKinds::dispatch< ^^CBaseCombatCharacter::OnTakeDamage_Alive_Impl >( this, m_kind, info ); }
void CBaseCombatCharacter::Event_Dying() { return EntityKinds::dispatch< ^^CBaseCombatCharacter::Event_Dying_Impl >( this, m_kind ); }
void CBaseCombatCharacter::PushawayTouch( CBaseEntity *pOther ) { return EntityKinds::dispatch< ^^CBaseCombatCharacter::PushawayTouch_Impl >( this, m_kind, pOther ); }
void CBaseCombatCharacter::DoMuzzleFlash() { return EntityKinds::dispatch< ^^CBaseCombatCharacter::DoMuzzleFlash_Impl >( this, m_kind ); }
CNavArea * CBaseCombatCharacter::GetLastKnownArea() const { return EntityKinds::dispatch< ^^CBaseCombatCharacter::GetLastKnownArea_Impl >( this, m_kind ); }
void CBasePlayer::Jump() { return EntityKinds::dispatch< ^^CBasePlayer::Jump_Impl >( this, m_kind ); }
bool CBasePlayer::IsRunning() const { return EntityKinds::dispatch< ^^CBasePlayer::IsRunning_Impl >( this, m_kind ); }
bool CBasePlayer::ClientCommand( const CCommand &args ) { return EntityKinds::dispatch< ^^CBasePlayer::ClientCommand_Impl >( this, m_kind, args ); }
bool CBasePlayer::BumpWeapon( CBaseCombatWeapon *pWeapon ) { return EntityKinds::dispatch< ^^CBasePlayer::BumpWeapon_Impl >( this, m_kind, pWeapon ); }
void CBasePlayer::ChangeTeam( int iTeamNum, bool bAutoTeam, bool bSilent ) { return EntityKinds::dispatch_overload< ^^CBasePlayer, "ChangeTeam", void( int, bool, bool ) >( this, m_kind, iTeamNum, bAutoTeam, bSilent ); }
bool CBasePlayer::CanSpeak() { return EntityKinds::dispatch< ^^CBasePlayer::CanSpeak_Impl >( this, m_kind ); }
bool CBasePlayer::IsBot() const { return EntityKinds::dispatch< ^^CBasePlayer::IsBot_Impl >( this, m_kind ); }
CMultiplayer_Expresser * CBasePlayer::GetExpresser() { return EntityKinds::dispatch< ^^CBasePlayer::GetExpresser_Impl >( this, m_kind ); }
bool CWeaponCSBase::ShouldRemoveOnRoundRestart() { return EntityKinds::dispatch< ^^CWeaponCSBase::ShouldRemoveOnRoundRestart_Impl >( this, m_kind ); }
bool CWeaponCSBase::IsRemoveable() { return EntityKinds::dispatch< ^^CWeaponCSBase::IsRemoveable_Impl >( this, m_kind ); }
int CWeaponCSBase::GetShotgunReloadState() { return EntityKinds::dispatch< ^^CWeaponCSBase::GetShotgunReloadState_Impl >( this, m_kind ); }
bool CWeaponCSBase::IsFullAuto() const { return EntityKinds::dispatch< ^^CWeaponCSBase::IsFullAuto_Impl >( this, m_kind ); }
int CWeaponCSBase::GetDamage() const { return EntityKinds::dispatch< ^^CWeaponCSBase::GetDamage_Impl >( this, m_kind ); }
float CWeaponCSBase::GetMaxSpeed() const { return EntityKinds::dispatch< ^^CWeaponCSBase::GetMaxSpeed_Impl >( this, m_kind ); }
CCSWeaponInfo const & CWeaponCSBase::GetCSWpnData() const { return EntityKinds::dispatch< ^^CWeaponCSBase::GetCSWpnData_Impl >( this, m_kind ); }
int CWeaponCSBase::GetCSZoomLevel() { return EntityKinds::dispatch< ^^CWeaponCSBase::GetCSZoomLevel_Impl >( this, m_kind ); }
CSWeaponID CWeaponCSBase::GetCSWeaponID() const { return EntityKinds::dispatch< ^^CWeaponCSBase::GetCSWeaponID_Impl >( this, m_kind ); }
bool CWeaponCSBase::HasZoom() { return EntityKinds::dispatch< ^^CWeaponCSBase::HasZoom_Impl >( this, m_kind ); }
void CWeaponCSBase::UpdateShieldState() { return EntityKinds::dispatch< ^^CWeaponCSBase::UpdateShieldState_Impl >( this, m_kind ); }
bool CWeaponCSBase::CanPrimaryAttack() { return EntityKinds::dispatch< ^^CWeaponCSBase::CanPrimaryAttack_Impl >( this, m_kind ); }
Activity CWeaponCSBase::GetDeployActivity() { return EntityKinds::dispatch< ^^CWeaponCSBase::GetDeployActivity_Impl >( this, m_kind ); }
void CWeaponCSBase::WeaponReset() { return EntityKinds::dispatch< ^^CWeaponCSBase::WeaponReset_Impl >( this, m_kind ); }
bool CWeaponCSBase::WeaponHasBurst() const { return EntityKinds::dispatch< ^^CWeaponCSBase::WeaponHasBurst_Impl >( this, m_kind ); }
float CWeaponCSBase::GetBurstModeTimeBetweenShots() { return EntityKinds::dispatch< ^^CWeaponCSBase::GetBurstModeTimeBetweenShots_Impl >( this, m_kind ); }
float CWeaponCSBase::GetBurstModeCycleTime() { return EntityKinds::dispatch< ^^CWeaponCSBase::GetBurstModeCycleTime_Impl >( this, m_kind ); }
float CWeaponCSBase::GetZoomedCycleTime() { return EntityKinds::dispatch< ^^CWeaponCSBase::GetZoomedCycleTime_Impl >( this, m_kind ); }
bool CWeaponCSBase::IsRevolver() const { return EntityKinds::dispatch< ^^CWeaponCSBase::IsRevolver_Impl >( this, m_kind ); }
void CCSPlayer::Blind( float holdTime, float fadeTime, float startingAlpha ) { return EntityKinds::dispatch< ^^CCSPlayer::Blind_Impl >( this, m_kind, holdTime, fadeTime, startingAlpha ); }
void CBaseMultiplayerPlayer::AwardAchievement( int iAchievement, int iCount ) { return EntityKinds::dispatch< ^^CBaseMultiplayerPlayer::AwardAchievement_Impl >( this, m_kind, iAchievement, iCount ); }
void CBaseFire::Enable( int state ) { return EntityKinds::dispatch< ^^CBaseFire::Enable_Impl >( this, m_kind, state ); }
bool CBaseVPhysicsTrigger::PassesTriggerFilters( CBaseEntity *pOther ) { return EntityKinds::dispatch< ^^CBaseVPhysicsTrigger::PassesTriggerFilters_Impl >( this, m_kind, pOther ); }
const char * CBeam::GetDecalName() { return EntityKinds::dispatch< ^^CBeam::GetDecalName_Impl >( this, m_kind ); }
bool CFuncAreaPortalBase::UpdateVisibility( const std::vector< Vector > &vecOrigins, float fovDistanceAdjustFactor, bool &bIsOpenOnClient ) { return EntityKinds::dispatch< ^^CFuncAreaPortalBase::UpdateVisibility_Impl >( this, m_kind, vecOrigins, fovDistanceAdjustFactor, bIsOpenOnClient ); }
const char * CInferno::GetParticleEffectName() { return EntityKinds::dispatch< ^^CInferno::GetParticleEffectName_Impl >( this, m_kind ); }
const char * CInferno::GetImpactParticleEffectName() { return EntityKinds::dispatch< ^^CInferno::GetImpactParticleEffectName_Impl >( this, m_kind ); }
void CRopeKeyframe::Init() { return EntityKinds::dispatch< ^^CRopeKeyframe::Init_Impl >( this, m_kind ); }
void CTeam::Init( const char *pName, int iNumber ) { return EntityKinds::dispatch< ^^CTeam::Init_Impl >( this, m_kind, pName, iNumber ); }
const char * CTeam::GetName() { return EntityKinds::dispatch< ^^CTeam::GetName_Impl >( this, m_kind ); }
void CTeam::UpdateClientData( CBasePlayer *pPlayer ) { return EntityKinds::dispatch< ^^CTeam::UpdateClientData_Impl >( this, m_kind, pPlayer ); }
void CTeam::AddPlayer( CBasePlayer *pPlayer ) { return EntityKinds::dispatch< ^^CTeam::AddPlayer_Impl >( this, m_kind, pPlayer ); }
void CTeam::RemovePlayer( CBasePlayer *pPlayer ) { return EntityKinds::dispatch< ^^CTeam::RemovePlayer_Impl >( this, m_kind, pPlayer ); }
void CBaseButton::Lock() { return EntityKinds::dispatch< ^^CBaseButton::Lock_Impl >( this, m_kind ); }
void CBaseButton::Unlock() { return EntityKinds::dispatch< ^^CBaseButton::Unlock_Impl >( this, m_kind ); }
void CBaseDoor::SetToggleState( int state ) { return EntityKinds::dispatch< ^^CBaseDoor::SetToggleState_Impl >( this, m_kind, state ); }
bool CBaseDoor::IsRotatingDoor() { return EntityKinds::dispatch< ^^CBaseDoor::IsRotatingDoor_Impl >( this, m_kind ); }
void CBaseGrenade::Explode( trace_t *pTrace, int bitsDamageType ) { return EntityKinds::dispatch< ^^CBaseGrenade::Explode_Impl >( this, m_kind, pTrace, bitsDamageType ); }
void CBaseGrenade::Detonate() { return EntityKinds::dispatch< ^^CBaseGrenade::Detonate_Impl >( this, m_kind ); }
void CBaseGrenade::BounceSound() { return EntityKinds::dispatch< ^^CBaseGrenade::BounceSound_Impl >( this, m_kind ); }
float CBaseGrenade::GetShakeAmplitude() { return EntityKinds::dispatch< ^^CBaseGrenade::GetShakeAmplitude_Impl >( this, m_kind ); }
const char * CBaseGrenade::GetParticleSystemName( int pointContents, surfacedata_t *pdata ) { return EntityKinds::dispatch< ^^CBaseGrenade::GetParticleSystemName_Impl >( this, m_kind, pointContents, pdata ); }
GrenadeType_t CBaseGrenade::GetGrenadeType() { return EntityKinds::dispatch< ^^CBaseGrenade::GetGrenadeType_Impl >( this, m_kind ); }
bool CBaseProp::IsAlive() { return EntityKinds::dispatch< ^^CBaseProp::IsAlive_Impl >( this, m_kind ); }
bool CBaseProp::OverridePropdata() { return EntityKinds::dispatch< ^^CBaseProp::OverridePropdata_Impl >( this, m_kind ); }
void CBaseTrigger::Enable() { return EntityKinds::dispatch< ^^CBaseTrigger::Enable_Impl >( this, m_kind ); }
void CBaseTrigger::Disable() { return EntityKinds::dispatch< ^^CBaseTrigger::Disable_Impl >( this, m_kind ); }
void CBaseTrigger::InputEnable( inputdata_t &inputdata ) { return EntityKinds::dispatch< ^^CBaseTrigger::InputEnable_Impl >( this, m_kind, inputdata ); }
void CBaseTrigger::InputDisable( inputdata_t &inputdata ) { return EntityKinds::dispatch< ^^CBaseTrigger::InputDisable_Impl >( this, m_kind, inputdata ); }
bool CBaseTrigger::PassesTriggerFilters( CBaseEntity *pOther ) { return EntityKinds::dispatch< ^^CBaseTrigger::PassesTriggerFilters_Impl >( this, m_kind, pOther ); }
void CBaseTrigger::OnEndTouchAll( CBaseEntity *pOther ) { return EntityKinds::dispatch< ^^CBaseTrigger::OnEndTouchAll_Impl >( this, m_kind, pOther ); }
void CBaseViewModel::CalcViewModelLag( Vector& origin, QAngle& angles, QAngle& original_angles ) { return EntityKinds::dispatch< ^^CBaseViewModel::CalcViewModelLag_Impl >( this, m_kind, origin, angles, original_angles ); }
void CBaseViewModel::CalcViewModelView( CBasePlayer *owner, const Vector& eyePosition, const QAngle& eyeAngles ) { return EntityKinds::dispatch< ^^CBaseViewModel::CalcViewModelView_Impl >( this, m_kind, owner, eyePosition, eyeAngles ); }
void CBaseViewModel::AddViewModelBob( CBasePlayer *owner, Vector& eyePosition, QAngle& eyeAngles ) { return EntityKinds::dispatch< ^^CBaseViewModel::AddViewModelBob_Impl >( this, m_kind, owner, eyePosition, eyeAngles ); }
void CItem::Materialize() { return EntityKinds::dispatch< ^^CItem::Materialize_Impl >( this, m_kind ); }
bool CItem::MyTouch( CBasePlayer *pPlayer ) { return EntityKinds::dispatch< ^^CItem::MyTouch_Impl >( this, m_kind, pPlayer ); }
void CPlantedC4::Init( CCSPlayer *pevOwner, Vector vecStart, QAngle vecAngles, bool bTrainingPlacedByPlayer ) { return EntityKinds::dispatch< ^^CPlantedC4::Init_Impl >( this, m_kind, pevOwner, vecStart, vecAngles, bTrainingPlacedByPlayer ); }
void CPlantedC4::Explode( trace_t *pTrace, int bitsDamageType ) { return EntityKinds::dispatch< ^^CPlantedC4::Explode_Impl >( this, m_kind, pTrace, bitsDamageType ); }
bool CRagdollProp::IsAlive() { return EntityKinds::dispatch< ^^CRagdollProp::IsAlive_Impl >( this, m_kind ); }
void CBaseCSGrenadeProjectile::OnBounced() { return EntityKinds::dispatch< ^^CBaseCSGrenadeProjectile::OnBounced_Impl >( this, m_kind ); }
bool CBaseFilter::PassesFilterImpl( CBaseEntity *pCaller, CBaseEntity *pEntity ) { return EntityKinds::dispatch< ^^CBaseFilter::PassesFilterImpl_Impl >( this, m_kind, pCaller, pEntity ); }
bool CBaseFilter::PassesDamageFilterImpl( const CTakeDamageInfo &info ) { return EntityKinds::dispatch< ^^CBaseFilter::PassesDamageFilterImpl_Impl >( this, m_kind, info ); }
IPhysicsObject * CBreakableProp::GetRootPhysicsObjectForBreak() { return EntityKinds::dispatch< ^^CBreakableProp::GetRootPhysicsObjectForBreak_Impl >( this, m_kind ); }
void CBaseCSGrenade::EmitGrenade( Vector vecSrc, QAngle vecAngles, Vector vecVel, AngularImpulse angImpulse, CBasePlayer *pPlayer, const CCSWeaponInfo& weaponInfo ) { return EntityKinds::dispatch< ^^CBaseCSGrenade::EmitGrenade_Impl >( this, m_kind, vecSrc, vecAngles, vecVel, angImpulse, pPlayer, weaponInfo ); }
bool CFlexCycler::IsAlive() { return EntityKinds::dispatch< ^^CFlexCycler::IsAlive_Impl >( this, m_kind ); }
void CMomentaryRotButton::Enable() { return EntityKinds::dispatch< ^^CMomentaryRotButton::Enable_Impl >( this, m_kind ); }
void CMomentaryRotButton::Disable() { return EntityKinds::dispatch< ^^CMomentaryRotButton::Disable_Impl >( this, m_kind ); }
bool CWeaponBaseItem::CanUseOnSelf( CCSPlayer *pPlayer ) { return EntityKinds::dispatch< ^^CWeaponBaseItem::CanUseOnSelf_Impl >( this, m_kind, pPlayer ); }
void CWeaponBaseItem::OnStartUse( CCSPlayer *pPlayer ) { return EntityKinds::dispatch< ^^CWeaponBaseItem::OnStartUse_Impl >( this, m_kind, pPlayer ); }
float CWeaponBaseItem::GetUseTimerDuration() { return EntityKinds::dispatch< ^^CWeaponBaseItem::GetUseTimerDuration_Impl >( this, m_kind ); }
void CWeaponBaseItem::CompleteUse( CCSPlayer *pPlayer ) { return EntityKinds::dispatch< ^^CWeaponBaseItem::CompleteUse_Impl >( this, m_kind, pPlayer ); }
bool CBasePropDoor::IsAbleToCloseAreaPortals() const { return EntityKinds::dispatch< ^^CBasePropDoor::IsAbleToCloseAreaPortals_Impl >( this, m_kind ); }
bool CBasePropDoor::DoorCanClose( bool bAutoClose ) { return EntityKinds::dispatch< ^^CBasePropDoor::DoorCanClose_Impl >( this, m_kind, bAutoClose ); }
float CBasePropDoor::GetOpenInterval() { return EntityKinds::dispatch< ^^CBasePropDoor::GetOpenInterval_Impl >( this, m_kind ); }
void CBasePropDoor::ComputeDoorExtent( Extent *extent, unsigned int extentType ) { return EntityKinds::dispatch< ^^CBasePropDoor::ComputeDoorExtent_Impl >( this, m_kind, extent, extentType ); }
void CBasePropDoor::OnDoorClosed() { return EntityKinds::dispatch< ^^CBasePropDoor::OnDoorClosed_Impl >( this, m_kind ); }
void CBasePropDoor::OnDoorOpened() { return EntityKinds::dispatch< ^^CBasePropDoor::OnDoorOpened_Impl >( this, m_kind ); }
void CBasePropDoor::BeginOpening( CBaseEntity *pOpenAwayFrom ) { return EntityKinds::dispatch< ^^CBasePropDoor::BeginOpening_Impl >( this, m_kind, pOpenAwayFrom ); }
void CBasePropDoor::BeginClosing() { return EntityKinds::dispatch< ^^CBasePropDoor::BeginClosing_Impl >( this, m_kind ); }
void CBasePropDoor::DoorStop() { return EntityKinds::dispatch< ^^CBasePropDoor::DoorStop_Impl >( this, m_kind ); }
void CBasePropDoor::DoorResume() { return EntityKinds::dispatch< ^^CBasePropDoor::DoorResume_Impl >( this, m_kind ); }
void CBasePropDoor::DoorTeleportToSpawnPosition() { return EntityKinds::dispatch< ^^CBasePropDoor::DoorTeleportToSpawnPosition_Impl >( this, m_kind ); }
void CBasePropDoor::Lock() { return EntityKinds::dispatch< ^^CBasePropDoor::Lock_Impl >( this, m_kind ); }
void CBasePropDoor::Unlock() { return EntityKinds::dispatch< ^^CBasePropDoor::Unlock_Impl >( this, m_kind ); }
bool CPhysicsCannister::IsAlive() { return EntityKinds::dispatch< ^^CPhysicsCannister::IsAlive_Impl >( this, m_kind ); }

namespace ksr::dmap
{
using namespace ::ks::reflect;

typedescription_t make_field( const FieldDesc &d, bool output )
{
	FieldDesc f = d;
	// eventFuncs is entityoutput.h's, and is_output is always false on the client.
	if ( output ) f.ops = eventFuncs;
	return MakeField( f );
}

} // namespace ksr::dmap

namespace ksr::net
{
using namespace ::ks::reflect;

SendProp make_prop( const PropDesc &d, std::span<const PropDesc> all )
{
	// Only some factories take a priority; the rest have no such parameter, so a priority asked
	// for on one of those kinds cannot be honoured and must not be silently dropped.
	const byte prio = d.priority < 0 ? SENDPROP_DEFAULT_PRIORITY : (byte)d.priority;
	switch ( d.kind )
	{
	case PropKind::Float:
		return SendPropFloat( d.name, d.offset, d.size, d.bits, d.flags, d.low, d.high,
		                      d.proxy ? d.proxy : SendProxy_FloatToFloat, prio );
	case PropKind::Time:
	case PropKind::ModelIndex:
	case PropKind::Bool:
	case PropKind::EHandle:
	case PropKind::StringT:
		if ( d.priority >= 0 )
		{
			Warning( "reflect: %s asks for priority %d but its SendProp factory takes none\n",
			         d.name, d.priority );
			std::exit( 70 );
		}
		break;
	}

	switch ( d.kind )
	{
	case PropKind::Time:
		return SendPropTime( d.name, d.offset, d.size );
	case PropKind::Vector:
		return SendPropVector( d.name, d.offset, d.size, d.bits, d.flags, d.low, d.high,
		                       d.proxy ? d.proxy : SendProxy_VectorToVector, prio );
	case PropKind::VectorXY:
		return SendPropVectorXY( d.name, d.offset, d.size, d.bits, d.flags, d.low, d.high,
		                         d.proxy ? d.proxy : SendProxy_VectorXYToVectorXY, prio );
	case PropKind::QAngles:
		return SendPropQAngles( d.name, d.offset, d.size, d.bits, d.flags,
		                        d.proxy ? d.proxy : SendProxy_QAngles, prio );
	case PropKind::Angle:
		return SendPropAngle( d.name, d.offset, d.size, d.bits, d.flags,
		                      d.proxy ? d.proxy : SendProxy_AngleToFloat, prio );
	case PropKind::Int:
		// SendPropInt picks a width-matched proxy when passed none, so the null is meaningful.
		return SendPropInt( d.name, d.offset, d.size, d.bits, d.flags, d.proxy, prio );
	case PropKind::ModelIndex:
		return SendPropModelIndex( d.name, d.offset, d.size );
	case PropKind::Bool:
		return SendPropBool( d.name, d.offset, d.size );
	case PropKind::EHandle:
		// SendPropEHandle's third parameter is `flags`, not `sizeofVar`, and every one of the
		// tree's call sites passes SENDINFO's three values positionally -- so the handle's
		// size lands in the flags and every ehandle prop carries a spurious SPROP_NOSCALE.
		// Reproduced to keep the tables byte-identical to the legacy macros; see the note in the header.
		return d.proxy ? SendPropEHandle( d.name, d.offset, d.size, kSizeofIgnore, d.proxy )
		               : SendPropEHandle( d.name, d.offset, d.size );
	case PropKind::String:
		return SendPropString( d.name, d.offset, d.size, d.flags,
		                       d.proxy ? d.proxy : SendProxy_StringToString, prio );
	case PropKind::StringT:
		return SendPropStringT( d.name, d.offset, d.size );
	case PropKind::Table:
		// Omitting the proxy means the factory's own default, which also carries
		// SPROP_PROXY_ALWAYS_YES; passing a null proxy explicitly would override both.
		return d.tableProxy
		    ? SendPropDataTable( d.name, d.offset, d.subtable(), d.tableProxy )
		    : SendPropDataTable( d.name, d.offset, d.subtable() );
	case PropKind::Array:
		// The element is a descriptor in the same array rather than something owned.
		return SendPropArray3( d.name, d.offset, d.stride, d.elements,
		                       make_prop( all[d.elem], all ) );
	case PropKind::ArrayInner:
		return InternalSendPropArray( d.elements, d.stride, d.name, d.lenProxy );
	case PropKind::UtlVector:
		return SendPropUtlVector( d.name, d.offset, d.size, d.vec, d.max,
		                          make_prop( all[d.elem], all ) );
	case PropKind::Exclude:
		return SendPropExclude( d.name, d.excludeProp );
	default:
		// Fail the way a table difference fails, rather than continuing into a null table.
		Warning( "reflect: make_prop reached an unhandled kind for %s\n", d.name );
		std::exit( 70 );
		return SendProp();
	}
}

} // namespace ksr::net

// the former virtuals of IBreakableWithPropData, dispatched over the entity kinds (entity_kinds.cppm)
auto IBreakableWithPropData::GetBasePropData(  ) -> string_t
{
	return BreakableKinds::dispatch< ^^IBreakableWithPropData::GetBasePropData_Impl >( this, m_mixinKind );
}

auto IBreakableWithPropData::GetBreakableCount(  ) -> int
{
	return BreakableKinds::dispatch< ^^IBreakableWithPropData::GetBreakableCount_Impl >( this, m_mixinKind );
}

auto IBreakableWithPropData::GetBreakableModel(  ) -> string_t
{
	return BreakableKinds::dispatch< ^^IBreakableWithPropData::GetBreakableModel_Impl >( this, m_mixinKind );
}

auto IBreakableWithPropData::GetBreakableSkin(  ) -> int
{
	return BreakableKinds::dispatch< ^^IBreakableWithPropData::GetBreakableSkin_Impl >( this, m_mixinKind );
}

auto IBreakableWithPropData::GetDmgModBullet(  ) -> float
{
	return BreakableKinds::dispatch< ^^IBreakableWithPropData::GetDmgModBullet_Impl >( this, m_mixinKind );
}

auto IBreakableWithPropData::GetDmgModClub(  ) -> float
{
	return BreakableKinds::dispatch< ^^IBreakableWithPropData::GetDmgModClub_Impl >( this, m_mixinKind );
}

auto IBreakableWithPropData::GetDmgModExplosive(  ) -> float
{
	return BreakableKinds::dispatch< ^^IBreakableWithPropData::GetDmgModExplosive_Impl >( this, m_mixinKind );
}

auto IBreakableWithPropData::GetDmgModFire(  ) -> float
{
	return BreakableKinds::dispatch< ^^IBreakableWithPropData::GetDmgModFire_Impl >( this, m_mixinKind );
}

auto IBreakableWithPropData::GetExplosiveDamage(  ) -> float
{
	return BreakableKinds::dispatch< ^^IBreakableWithPropData::GetExplosiveDamage_Impl >( this, m_mixinKind );
}

auto IBreakableWithPropData::GetExplosiveRadius(  ) -> float
{
	return BreakableKinds::dispatch< ^^IBreakableWithPropData::GetExplosiveRadius_Impl >( this, m_mixinKind );
}

auto IBreakableWithPropData::GetMaxBreakableSize(  ) -> int
{
	return BreakableKinds::dispatch< ^^IBreakableWithPropData::GetMaxBreakableSize_Impl >( this, m_mixinKind );
}

auto IBreakableWithPropData::GetMultiplayerBreakMode(  ) const -> mp_break_t
{
	return BreakableKinds::dispatch< ^^IBreakableWithPropData::GetMultiplayerBreakMode_Impl >( this, m_mixinKind );
}

auto IBreakableWithPropData::GetPhysicsDamageTable(  ) -> string_t
{
	return BreakableKinds::dispatch< ^^IBreakableWithPropData::GetPhysicsDamageTable_Impl >( this, m_mixinKind );
}

auto IBreakableWithPropData::GetPhysicsMode(  ) -> int
{
	return BreakableKinds::dispatch< ^^IBreakableWithPropData::GetPhysicsMode_Impl >( this, m_mixinKind );
}

auto IBreakableWithPropData::HasInteraction( propdata_interactions_t Interaction ) -> bool
{
	return BreakableKinds::dispatch< ^^IBreakableWithPropData::HasInteraction_Impl >( this, m_mixinKind, Interaction );
}

auto IBreakableWithPropData::SetBasePropData( string_t iszBase ) -> void
{
	return BreakableKinds::dispatch< ^^IBreakableWithPropData::SetBasePropData_Impl >( this, m_mixinKind, iszBase );
}

auto IBreakableWithPropData::SetBreakableCount( int iCount ) -> void
{
	return BreakableKinds::dispatch< ^^IBreakableWithPropData::SetBreakableCount_Impl >( this, m_mixinKind, iCount );
}

auto IBreakableWithPropData::SetBreakableModel( string_t iszModel ) -> void
{
	return BreakableKinds::dispatch< ^^IBreakableWithPropData::SetBreakableModel_Impl >( this, m_mixinKind, iszModel );
}

auto IBreakableWithPropData::SetBreakableSkin( int iSkin ) -> void
{
	return BreakableKinds::dispatch< ^^IBreakableWithPropData::SetBreakableSkin_Impl >( this, m_mixinKind, iSkin );
}

auto IBreakableWithPropData::SetDmgModBullet( float flDmgMod ) -> void
{
	return BreakableKinds::dispatch< ^^IBreakableWithPropData::SetDmgModBullet_Impl >( this, m_mixinKind, flDmgMod );
}

auto IBreakableWithPropData::SetDmgModClub( float flDmgMod ) -> void
{
	return BreakableKinds::dispatch< ^^IBreakableWithPropData::SetDmgModClub_Impl >( this, m_mixinKind, flDmgMod );
}

auto IBreakableWithPropData::SetDmgModExplosive( float flDmgMod ) -> void
{
	return BreakableKinds::dispatch< ^^IBreakableWithPropData::SetDmgModExplosive_Impl >( this, m_mixinKind, flDmgMod );
}

auto IBreakableWithPropData::SetExplosiveDamage( float flDamage ) -> void
{
	return BreakableKinds::dispatch< ^^IBreakableWithPropData::SetExplosiveDamage_Impl >( this, m_mixinKind, flDamage );
}

auto IBreakableWithPropData::SetExplosiveRadius( float flRadius ) -> void
{
	return BreakableKinds::dispatch< ^^IBreakableWithPropData::SetExplosiveRadius_Impl >( this, m_mixinKind, flRadius );
}

auto IBreakableWithPropData::SetInteraction( propdata_interactions_t Interaction ) -> void
{
	return BreakableKinds::dispatch< ^^IBreakableWithPropData::SetInteraction_Impl >( this, m_mixinKind, Interaction );
}

auto IBreakableWithPropData::SetMaxBreakableSize( int iSize ) -> void
{
	return BreakableKinds::dispatch< ^^IBreakableWithPropData::SetMaxBreakableSize_Impl >( this, m_mixinKind, iSize );
}

auto IBreakableWithPropData::SetMultiplayerBreakMode( mp_break_t mode ) -> void
{
	return BreakableKinds::dispatch< ^^IBreakableWithPropData::SetMultiplayerBreakMode_Impl >( this, m_mixinKind, mode );
}

auto IBreakableWithPropData::SetPhysicsDamageTable( string_t iszTableName ) -> void
{
	return BreakableKinds::dispatch< ^^IBreakableWithPropData::SetPhysicsDamageTable_Impl >( this, m_mixinKind, iszTableName );
}

auto IBreakableWithPropData::SetPhysicsMode( int iMode ) -> void
{
	return BreakableKinds::dispatch< ^^IBreakableWithPropData::SetPhysicsMode_Impl >( this, m_mixinKind, iMode );
}

auto IBreakableWithPropData::SetPropDataBlocksLOS( bool bBlocksLOS ) -> void
{
	return BreakableKinds::dispatch< ^^IBreakableWithPropData::SetPropDataBlocksLOS_Impl >( this, m_mixinKind, bBlocksLOS );
}

auto IBreakableWithPropData::SetPropDataIsAIWalkable( bool bBlocksLOS ) -> void
{
	return BreakableKinds::dispatch< ^^IBreakableWithPropData::SetPropDataIsAIWalkable_Impl >( this, m_mixinKind, bBlocksLOS );
}

// the former virtuals of IPlayerPickupVPhysics, dispatched over the entity kinds (entity_kinds.cppm)
auto IPlayerPickupVPhysics::ForcePhysgunOpen( CBasePlayer *pPlayer ) -> bool
{
	return PlayerPickupKinds::dispatch< ^^IPlayerPickupVPhysics::ForcePhysgunOpen_Impl >( this, m_mixinKind, pPlayer );
}

auto IPlayerPickupVPhysics::HasPreferredCarryAnglesForPlayer( CBasePlayer *pPlayer ) -> bool
{
	return PlayerPickupKinds::dispatch< ^^IPlayerPickupVPhysics::HasPreferredCarryAnglesForPlayer_Impl >( this, m_mixinKind, pPlayer );
}

auto IPlayerPickupVPhysics::OnAttemptPhysGunPickup( CBasePlayer *pPhysGunUser, PhysGunPickup_t reason ) -> bool
{
	return PlayerPickupKinds::dispatch< ^^IPlayerPickupVPhysics::OnAttemptPhysGunPickup_Impl >( this, m_mixinKind, pPhysGunUser, reason );
}

auto IPlayerPickupVPhysics::OnFailedPhysGunPickup( Vector vPhysgunPos ) -> CBaseEntity *
{
	return PlayerPickupKinds::dispatch< ^^IPlayerPickupVPhysics::OnFailedPhysGunPickup_Impl >( this, m_mixinKind, vPhysgunPos );
}

auto IPlayerPickupVPhysics::OnPhysGunDrop( CBasePlayer *pPhysGunUser, PhysGunDrop_t Reason ) -> void
{
	return PlayerPickupKinds::dispatch< ^^IPlayerPickupVPhysics::OnPhysGunDrop_Impl >( this, m_mixinKind, pPhysGunUser, Reason );
}

auto IPlayerPickupVPhysics::OnPhysGunPickup( CBasePlayer *pPhysGunUser, PhysGunPickup_t reason ) -> void
{
	return PlayerPickupKinds::dispatch< ^^IPlayerPickupVPhysics::OnPhysGunPickup_Impl >( this, m_mixinKind, pPhysGunUser, reason );
}

auto IPlayerPickupVPhysics::PhysGunLaunchAngularImpulse(  ) -> AngularImpulse
{
	return PlayerPickupKinds::dispatch< ^^IPlayerPickupVPhysics::PhysGunLaunchAngularImpulse_Impl >( this, m_mixinKind );
}

auto IPlayerPickupVPhysics::PhysGunLaunchVelocity( const Vector &vecForward, float flMass ) -> Vector
{
	return PlayerPickupKinds::dispatch< ^^IPlayerPickupVPhysics::PhysGunLaunchVelocity_Impl >( this, m_mixinKind, vecForward, flMass );
}

auto IPlayerPickupVPhysics::PreferredCarryAngles(  ) -> QAngle
{
	return PlayerPickupKinds::dispatch< ^^IPlayerPickupVPhysics::PreferredCarryAngles_Impl >( this, m_mixinKind );
}

auto IPlayerPickupVPhysics::ShouldPuntUseLaunchForces( PhysGunForce_t reason ) -> bool
{
	return PlayerPickupKinds::dispatch< ^^IPlayerPickupVPhysics::ShouldPuntUseLaunchForces_Impl >( this, m_mixinKind, reason );
}

// the former virtuals of IMultiplayerPhysics, dispatched over the entity kinds (entity_kinds.cppm)
auto IMultiplayerPhysics::GetMass(  ) -> float
{
	return MultiplayerPhysicsKinds::dispatch< ^^IMultiplayerPhysics::GetMass_Impl >( this, m_mixinKind );
}

auto IMultiplayerPhysics::GetMultiplayerPhysicsMode(  ) -> int
{
	return MultiplayerPhysicsKinds::dispatch< ^^IMultiplayerPhysics::GetMultiplayerPhysicsMode_Impl >( this, m_mixinKind );
}

auto IMultiplayerPhysics::IsAsleep(  ) -> bool
{
	return MultiplayerPhysicsKinds::dispatch< ^^IMultiplayerPhysics::IsAsleep_Impl >( this, m_mixinKind );
}

// the former virtuals of ICSPlayerAnimStateHelpers, dispatched over the entity kinds (entity_kinds.cppm)
auto ICSPlayerAnimStateHelpers::CSAnim_CanMove(  ) -> bool
{
	return AnimStateHelperKinds::dispatch< ^^ICSPlayerAnimStateHelpers::CSAnim_CanMove_Impl >( this, m_mixinKind );
}

auto ICSPlayerAnimStateHelpers::CSAnim_GetActiveWeapon(  ) -> CWeaponCSBase*
{
	return AnimStateHelperKinds::dispatch< ^^ICSPlayerAnimStateHelpers::CSAnim_GetActiveWeapon_Impl >( this, m_mixinKind );
}

// the former virtuals of IHasOwner, dispatched over the entity kinds (entity_kinds.cppm)
auto IHasOwner::GetOwnerViaInterface(  ) -> CBaseEntity *
{
	return HasOwnerKinds::dispatch< ^^IHasOwner::GetOwnerViaInterface_Impl >( this, m_mixinKind );
}

// the former virtuals of IPositionWatcher and IVPhysicsWatcher, dispatched over the entity kinds (entity_kinds.cppm)
void IPositionWatcher::NotifyPositionChanged( CBaseEntity *pEntity )
{
	return PositionWatcherKinds::dispatch< ^^IPositionWatcher::NotifyPositionChanged_Impl >( this, m_mixinKind, pEntity );
}

void IVPhysicsWatcher::NotifyVPhysicsStateChanged( IPhysicsObject *pPhysics, CBaseEntity *pEntity, bool bAwake )
{
	return VPhysicsWatcherKinds::dispatch< ^^IVPhysicsWatcher::NotifyVPhysicsStateChanged_Impl >( this, m_mixinKind, pPhysics, pEntity, bAwake );
}

// the former virtuals of IRotorWashShooter, dispatched over the entity kinds (entity_kinds.cppm)
auto IRotorWashShooter::DoWashPush( float flWashStartTime, const Vector &vecForce ) -> CBaseEntity *
{
	return RotorWashShooterKinds::dispatch< ^^IRotorWashShooter::DoWashPush_Impl >( this, m_mixinKind, flWashStartTime, vecForce );
}
